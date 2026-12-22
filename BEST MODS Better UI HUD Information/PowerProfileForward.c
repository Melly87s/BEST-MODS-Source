#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <powrprof.h>

static INIT_ONCE system_library_once = INIT_ONCE_STATIC_INIT;
static HMODULE system_library;

static BOOL CALLBACK load_system_library(PINIT_ONCE once, PVOID parameter, PVOID *context)
{
    (void)once;
    (void)parameter;
    (void)context;
    wchar_t path[MAX_PATH];
    static const wchar_t filename[] = L"\\powrprof.dll";
    UINT length = GetSystemDirectoryW(path, ARRAYSIZE(path));
    if (!length || length + ARRAYSIZE(filename) > ARRAYSIZE(path)) return FALSE;
    CopyMemory(path + length, filename, sizeof(filename));
    system_library = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return system_library != NULL;
}

static FARPROC system_export(const char *name)
{
    if (!InitOnceExecuteOnce(&system_library_once, load_system_library, NULL, NULL)) return NULL;
    return GetProcAddress(system_library, name);
}

#define FORWARD(type, name, parameters, arguments, failure) \
    type WINAPI Best##name parameters { \
        typedef type (WINAPI *Function) parameters; \
        Function function = (Function)system_export(#name); \
        return function ? function arguments : failure; \
    }

FORWARD(LONG, CallNtPowerInformation,
        (POWER_INFORMATION_LEVEL level, PVOID input, ULONG input_size, PVOID output, ULONG output_size),
        (level, input, input_size, output, output_size), (LONG)0xc0000002u)
FORWARD(BOOLEAN, GetPwrCapabilities, (PSYSTEM_POWER_CAPABILITIES capabilities), (capabilities), FALSE)
FORWARD(BOOLEAN, IsPwrShutdownAllowed, (void), (), FALSE)
FORWARD(BOOLEAN, SetSuspendState, (BOOLEAN hibernate, BOOLEAN force, BOOLEAN disable_wake),
        (hibernate, force, disable_wake), FALSE)
FORWARD(POWER_PLATFORM_ROLE, PowerDeterminePlatformRole, (void), (), PlatformRoleUnspecified)
FORWARD(DWORD, PowerReadACValueIndex,
        (HKEY root, const GUID *scheme, const GUID *group, const GUID *setting, LPDWORD value),
        (root, scheme, group, setting, value), ERROR_PROC_NOT_FOUND)
FORWARD(DWORD, PowerReadDCValueIndex,
        (HKEY root, const GUID *scheme, const GUID *group, const GUID *setting, LPDWORD value),
        (root, scheme, group, setting, value), ERROR_PROC_NOT_FOUND)
