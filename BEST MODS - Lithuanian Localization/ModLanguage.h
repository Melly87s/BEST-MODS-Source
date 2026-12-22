#ifndef BEST_MODS_LANGUAGE_H
#define BEST_MODS_LANGUAGE_H

#include <windows.h>
#include <wchar.h>

static BOOL CALLBACK best_mods_detect_language(PINIT_ONCE once, PVOID parameter, PVOID *result)
{
    (void)once;
    (void)parameter;
    static int lithuanian;
    static const wchar_t suffix[] = L"\\StateOfDecay2\\Saved\\Paks\\BEST MODS - Lithuanian Localization_P.pak";
    wchar_t path[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", path, _countof(path));
    if (length && length <= _countof(path) - _countof(suffix)) {
        wcscpy(path + length, suffix);
        DWORD attributes = GetFileAttributesW(path);
        lithuanian = attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
    }
    *result = &lithuanian;
    return TRUE;
}

static int best_mods_is_lithuanian(void)
{
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    PVOID result = NULL;
    return InitOnceExecuteOnce(&once, best_mods_detect_language, NULL, &result) && *(const int *)result;
}

#define BM_TEXT(english, lithuanian) (best_mods_is_lithuanian() ? (lithuanian) : (english))

#endif
