/*
 * Proxy exports for the dsound.dll / version.dll hijack variants.
 *
 * PE forwarders to the builtin (e.g. "DSOUND.DirectSoundCreate") do not work
 * under Wine: the forwarder target resolves to this proxy itself, since it is
 * the loaded module named dsound.dll, and the builtin never loads. Instead
 * each export is a naked trampoline into the builtin, resolved at load time
 * through its full system32 path, which bypasses the native/builtin load
 * order. In a 32-bit process WOW64 redirects system32 to the 32-bit builtin.
 */

#include <windows.h>

void log_msg(const char *fmt, ...);

/* i386 C symbols carry a leading underscore in asm operands; x86-64 has
 * none and needs a RIP-relative operand. */
#if defined(__x86_64__)
#define JMP_SLOT(name) __asm__ ("jmp *p_" #name "(%rip)")
#elif defined(__i386__)
#define JMP_SLOT(name) __asm__ ("jmp *_p_" #name)
#else
#error "proxy trampolines support only i386 and x86-64"
#endif

#define PROXY_FUNC(name)                                     \
    static void *p_##name __attribute__((used));             \
    __declspec(naked) void proxy_##name(void)                \
    {                                                        \
        JMP_SLOT(name);                                      \
    }

struct proxy_func
{
    const char *name;
    void **slot;
};

static void resolve(const WCHAR *path, const struct proxy_func *funcs, size_t count)
{
    HMODULE mod = LoadLibraryW(path);
    if (!mod)
    {
        log_msg("proxy: failed to load builtin err=%lu", GetLastError());
        return;
    }
    for (size_t i = 0; i < count; i++)
    {
        *funcs[i].slot = (void *)GetProcAddress(mod, funcs[i].name);
        if (!*funcs[i].slot)
            log_msg("proxy: builtin missing %s", funcs[i].name);
    }
}

#ifdef BLRI_PROXY_DSOUND

PROXY_FUNC(DirectSoundCreate)
PROXY_FUNC(DirectSoundEnumerateA)
PROXY_FUNC(DirectSoundEnumerateW)
PROXY_FUNC(DirectSoundCaptureCreate)
PROXY_FUNC(DirectSoundCaptureEnumerateA)
PROXY_FUNC(DirectSoundCaptureEnumerateW)
PROXY_FUNC(GetDeviceID)
PROXY_FUNC(DirectSoundFullDuplexCreate)
PROXY_FUNC(DirectSoundCreate8)
PROXY_FUNC(DirectSoundCaptureCreate8)
PROXY_FUNC(DllCanUnloadNow)
PROXY_FUNC(DllGetClassObject)
PROXY_FUNC(DllRegisterServer)
PROXY_FUNC(DllUnregisterServer)

static const struct proxy_func dsound_funcs[] = {
    {"DirectSoundCreate",            &p_DirectSoundCreate},
    {"DirectSoundEnumerateA",        &p_DirectSoundEnumerateA},
    {"DirectSoundEnumerateW",        &p_DirectSoundEnumerateW},
    {"DirectSoundCaptureCreate",     &p_DirectSoundCaptureCreate},
    {"DirectSoundCaptureEnumerateA", &p_DirectSoundCaptureEnumerateA},
    {"DirectSoundCaptureEnumerateW", &p_DirectSoundCaptureEnumerateW},
    {"GetDeviceID",                  &p_GetDeviceID},
    {"DirectSoundFullDuplexCreate",  &p_DirectSoundFullDuplexCreate},
    {"DirectSoundCreate8",           &p_DirectSoundCreate8},
    {"DirectSoundCaptureCreate8",    &p_DirectSoundCaptureCreate8},
    {"DllCanUnloadNow",              &p_DllCanUnloadNow},
    {"DllGetClassObject",            &p_DllGetClassObject},
    {"DllRegisterServer",            &p_DllRegisterServer},
    {"DllUnregisterServer",          &p_DllUnregisterServer},
};

#endif

#ifdef BLRI_PROXY_VERSION

PROXY_FUNC(GetFileVersionInfoA)
PROXY_FUNC(GetFileVersionInfoByHandle)
PROXY_FUNC(GetFileVersionInfoExA)
PROXY_FUNC(GetFileVersionInfoExW)
PROXY_FUNC(GetFileVersionInfoSizeA)
PROXY_FUNC(GetFileVersionInfoSizeExA)
PROXY_FUNC(GetFileVersionInfoSizeExW)
PROXY_FUNC(GetFileVersionInfoSizeW)
PROXY_FUNC(GetFileVersionInfoW)
PROXY_FUNC(VerFindFileA)
PROXY_FUNC(VerFindFileW)
PROXY_FUNC(VerInstallFileA)
PROXY_FUNC(VerInstallFileW)
PROXY_FUNC(VerLanguageNameA)
PROXY_FUNC(VerLanguageNameW)
PROXY_FUNC(VerQueryValueA)
PROXY_FUNC(VerQueryValueW)

static const struct proxy_func version_funcs[] = {
    {"GetFileVersionInfoA",         &p_GetFileVersionInfoA},
    {"GetFileVersionInfoByHandle",  &p_GetFileVersionInfoByHandle},
    {"GetFileVersionInfoExA",       &p_GetFileVersionInfoExA},
    {"GetFileVersionInfoExW",       &p_GetFileVersionInfoExW},
    {"GetFileVersionInfoSizeA",     &p_GetFileVersionInfoSizeA},
    {"GetFileVersionInfoSizeExA",   &p_GetFileVersionInfoSizeExA},
    {"GetFileVersionInfoSizeExW",   &p_GetFileVersionInfoSizeExW},
    {"GetFileVersionInfoSizeW",     &p_GetFileVersionInfoSizeW},
    {"GetFileVersionInfoW",         &p_GetFileVersionInfoW},
    {"VerFindFileA",                &p_VerFindFileA},
    {"VerFindFileW",                &p_VerFindFileW},
    {"VerInstallFileA",             &p_VerInstallFileA},
    {"VerInstallFileW",             &p_VerInstallFileW},
    {"VerLanguageNameA",            &p_VerLanguageNameA},
    {"VerLanguageNameW",            &p_VerLanguageNameW},
    {"VerQueryValueA",              &p_VerQueryValueA},
    {"VerQueryValueW",              &p_VerQueryValueW},
};

#endif

void proxy_init(void)
{
#ifdef BLRI_PROXY_DSOUND
    resolve(L"C:\\windows\\system32\\dsound.dll", dsound_funcs,
            sizeof(dsound_funcs) / sizeof(dsound_funcs[0]));
#endif
#ifdef BLRI_PROXY_VERSION
    resolve(L"C:\\windows\\system32\\version.dll", version_funcs,
            sizeof(version_funcs) / sizeof(version_funcs[0]));
#endif
}
