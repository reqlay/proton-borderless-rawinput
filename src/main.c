/*
 * borderless-rawinput: a 32-bit Win32 helper DLL for Proton/Wine games.
 *
 * Two jobs, both done with plain Win32 calls (no input hooks):
 *   1. Turn the game's window into borderless fullscreen by stripping its
 *      frame and sizing it to the monitor. Wine's winewayland driver infers
 *      fullscreen from a window that covers the monitor and sets the Wayland
 *      toplevel fullscreen, so the compositor shows it borderless.
 *   2. Hide and clip the cursor while the game is foreground. Under
 *      winewayland that triggers a pointer lock + relative mode, which feeds
 *      unaccelerated raw deltas into the Win32 cursor itself, so games that
 *      read GetCursorPos get raw input natively.
 *
 * Self-initializes from DllMain, so it works as a proxy DLL (version.dll /
 * dsound.dll) or loaded by an injector.
 */

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

static FILE *logf;
static BOOL borderless_enabled = TRUE;
static BOOL cursor_enabled = TRUE;
static BOOL debug_enabled = FALSE;

/* Verbose focus/freeze diagnostics, enabled with BLRI_DEBUG=1. */
#define DBG(...) do { if (debug_enabled) log_msg(__VA_ARGS__); } while (0)

/* Apply borderless only after the window stops changing, so the helper does
 * not fight the game's own init-time resize sequence (BO1 livelocks on it). */
#define STABLE_TICKS 5

#ifdef BLRI_PROXY
void proxy_init(void);
#endif

static void log_init(void)
{
    static const char name[] = "borderless_rawinput.log";
    char path[MAX_PATH];
    DWORD len = GetTempPathA(MAX_PATH, path);
    if (len && len + sizeof(name) <= MAX_PATH)
    {
        lstrcatA(path, name);
        logf = fopen(path, "a");
    }
}

void log_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("BLRI: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    if (logf)
    {
        va_start(ap, fmt);
        vfprintf(logf, fmt, ap);
        fputc('\n', logf);
        fflush(logf);
        va_end(ap);
    }
}

static void read_config(void)
{
    char buf[16];
    if (GetEnvironmentVariableA("BLRI_BORDERLESS", buf, sizeof(buf)) && buf[0] == '0')
        borderless_enabled = FALSE;
    if (GetEnvironmentVariableA("BLRI_CURSOR", buf, sizeof(buf)) && buf[0] == '0')
        cursor_enabled = FALSE;
    if (GetEnvironmentVariableA("BLRI_DEBUG", buf, sizeof(buf)) && buf[0] == '1')
        debug_enabled = TRUE;
}

static DWORD window_pid(HWND hwnd)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    return pid;
}

struct find_ctx
{
    DWORD pid;
    HWND best;
    LONG best_area;
};

static BOOL CALLBACK enum_proc(HWND hwnd, LPARAM lp)
{
    struct find_ctx *ctx = (struct find_ctx *)lp;
    if (window_pid(hwnd) != ctx->pid || !IsWindowVisible(hwnd))
        return TRUE;
    if (GetWindowLongW(hwnd, GWL_STYLE) & WS_CHILD)
        return TRUE;
    /* MessageBoxes and standard dialogs use class #32770; treating one as the
     * main window would stretch BO1's safe-mode prompt to fullscreen. */
    char class[16];
    if (GetClassNameA(hwnd, class, sizeof(class)) && !lstrcmpA(class, "#32770"))
        return TRUE;
    RECT r;
    GetWindowRect(hwnd, &r);
    LONG area = (r.right - r.left) * (r.bottom - r.top);
    if (area > ctx->best_area)
    {
        ctx->best = hwnd;
        ctx->best_area = area;
    }
    return TRUE;
}

static HWND find_main_window(DWORD pid)
{
    struct find_ctx ctx = {pid, NULL, 0};
    EnumWindows(enum_proc, (LPARAM)&ctx);
    return ctx.best;
}

static BOOL monitor_rect(HWND hwnd, RECT *out)
{
    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi))
        return FALSE;
    *out = mi.rcMonitor;
    return TRUE;
}

static BOOL needs_borderless(HWND hwnd)
{
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if (style & (WS_CAPTION | WS_THICKFRAME))
        return TRUE;
    if (!(style & WS_POPUP))
        return TRUE;
    RECT mon, cur;
    if (!monitor_rect(hwnd, &mon))
        return FALSE;
    GetWindowRect(hwnd, &cur);
    return !EqualRect(&cur, &mon);
}

static void apply_borderless(HWND hwnd)
{
    RECT mon;
    if (!monitor_rect(hwnd, &mon))
        return;
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    LONG want = (style & ~(WS_CAPTION | WS_THICKFRAME)) | WS_POPUP | WS_VISIBLE;
    if (style != want)
        SetWindowLongW(hwnd, GWL_STYLE, want);
    DBG("setwindowpos enter t=%lu hwnd=%p", GetTickCount(), (void *)hwnd);
    SetWindowPos(hwnd, HWND_TOP, mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                 SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    DBG("setwindowpos exit t=%lu", GetTickCount());
    log_msg("borderless applied to hwnd=%p (%ldx%ld)", (void *)hwnd, mon.right - mon.left, mon.bottom - mon.top);
}

/* Idempotent: only decrements the show counter when the cursor is showing,
 * so calling it every loop does not drive the counter unboundedly negative. */
static void hide_cursor(void)
{
    CURSORINFO ci;
    ci.cbSize = sizeof(ci);
    if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING))
        ShowCursor(FALSE);
}

static void show_cursor(void)
{
    for (int i = 0; i < 32; i++)
    {
        CURSORINFO ci;
        ci.cbSize = sizeof(ci);
        if (!GetCursorInfo(&ci) || (ci.flags & CURSOR_SHOWING))
            break;
        ShowCursor(TRUE);
    }
}

static void release_cursor(void)
{
    show_cursor();
    ClipCursor(NULL);
}

static void clip_to_client(HWND hwnd)
{
    RECT client;
    GetClientRect(hwnd, &client);
    POINT origin = {client.left, client.top};
    ClientToScreen(hwnd, &origin);
    RECT clip = {origin.x, origin.y, origin.x + client.right, origin.y + client.bottom};
    /* Re-asserting an unchanged clip still triggers winewayland confine and
     * cursor-surface work, so skip ClipCursor when the clip already matches. */
    RECT cur;
    if (GetClipCursor(&cur) && EqualRect(&cur, &clip))
        return;
    ClipCursor(&clip);
}

__attribute__((noreturn)) static DWORD WINAPI worker(LPVOID arg)
{
    (void)arg;
    DWORD pid = GetCurrentProcessId();
    log_msg("worker started pid=%lu borderless=%d cursor=%d", pid, borderless_enabled, cursor_enabled);

    HWND hwnd = NULL;
    BOOL focused = FALSE;
    LONG last_style = 0;
    RECT last_rect = {0, 0, 0, 0};
    int stable_ticks = 0;
    for (;;)
    {
        Sleep(100);

        DBG("tick t=%lu hwnd=%p", GetTickCount(), (void *)hwnd);
        HWND found = find_main_window(pid);
        if (found != hwnd)
        {
            if (focused && cursor_enabled)
                release_cursor();
            hwnd = found;
            focused = FALSE;
            last_style = 0;
            stable_ticks = 0;
            if (hwnd)
                log_msg("main window hwnd=%p", (void *)hwnd);
        }
        if (!hwnd)
            continue;

        if (borderless_enabled && !IsIconic(hwnd))
        {
            LONG style = GetWindowLongW(hwnd, GWL_STYLE);
            RECT cur;
            GetWindowRect(hwnd, &cur);
            if (style != last_style || !EqualRect(&cur, &last_rect))
            {
                last_style = style;
                last_rect = cur;
                stable_ticks = 0;
            }
            else if (stable_ticks < STABLE_TICKS)
                stable_ticks++;

            if (stable_ticks >= STABLE_TICKS && needs_borderless(hwnd))
            {
                log_msg("drift: style=%08lx rect=(%ld,%ld)-(%ld,%ld)",
                        style, cur.left, cur.top, cur.right, cur.bottom);
                apply_borderless(hwnd);
            }
        }

        BOOL fg = GetForegroundWindow() == hwnd;
        if (fg != focused)
            DBG("focus %s t=%lu hwnd=%p iconic=%d fg=%p", fg ? "gain" : "loss",
                GetTickCount(), (void *)hwnd, IsIconic(hwnd), (void *)GetForegroundWindow());
        if (fg && IsIconic(hwnd))
        {
            DBG("restore enter t=%lu hwnd=%p", GetTickCount(), (void *)hwnd);
            ShowWindow(hwnd, SW_RESTORE);
            DBG("restore exit t=%lu", GetTickCount());
        }
        if (cursor_enabled)
        {
            if (fg)
            {
                DBG("cursor lock t=%lu", GetTickCount());
                hide_cursor();
                clip_to_client(hwnd);
            }
            else if (focused)
            {
                DBG("cursor unlock t=%lu", GetTickCount());
                release_cursor();
            }
        }
        focused = fg;
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(inst);
        // The worker runs until process exit, so FreeLibrary must never unmap its code
        HMODULE self;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCWSTR)DllMain, &self);
        log_init();
        read_config();
#ifdef BLRI_PROXY
        proxy_init();
#endif
        log_msg("attached pid=%lu", GetCurrentProcessId());
        HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        // Pinned, so this runs only at process exit, after the worker thread is gone
        release_cursor();
        log_msg("detached");
    }
    return TRUE;
}
