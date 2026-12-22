#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

enum { TRAINABLE_SKILLS = 4, MAX_RETRAININGS = 4096 };
typedef struct {
    uint64_t community;
    uint32_t survivor;
    uint32_t family;
    uint32_t generation;
    uint32_t reserved;
} Retraining;
_Static_assert(sizeof(Retraining) == 24, "Persistent retraining record");

static const char header[] = "BMRPG-RESPEC-1";
static wchar_t state_path[MAX_PATH];
static Retraining entries[MAX_RETRAININGS];
static unsigned entry_count;
static bool can_save;
static INIT_ONCE initialized = INIT_ONCE_STATIC_INIT;
static SRWLOCK lock = SRWLOCK_INIT;

unsigned retraining_family(unsigned group)
{
    if (group >= 36 && group <= 39) return group - 36;
    if (group == 40 || (group >= 47 && group <= 54)) return 1;
    if (group >= 41 && group <= 46) return 0;
    if (group >= 55 && group <= 60) return 2;
    if (group >= 61 && group <= 65) return 3;
    return TRAINABLE_SKILLS;
}

static BOOL CALLBACK load_retraining(PINIT_ONCE once, PVOID unused, PVOID *context)
{
    (void)once; (void)unused; (void)context;
    DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", state_path, MAX_PATH);
    static const wchar_t suffix[] = L"\\StateOfDecay2\\Saved\\BEST MODS RPG Retraining.bin";
    if (!size || size + _countof(suffix) + 4 >= MAX_PATH) return TRUE;
    wcscpy(state_path + size, suffix);

    HANDLE file = CreateFileW(state_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        can_save = GetLastError() == ERROR_FILE_NOT_FOUND;
        return TRUE;
    }
    LARGE_INTEGER length;
    DWORD read;
    char marker[sizeof(header)];
    if (GetFileSizeEx(file, &length) && length.QuadPart >= sizeof(header) &&
        length.QuadPart <= sizeof(header) + sizeof(entries) &&
        (length.QuadPart - sizeof(header)) % sizeof(Retraining) == 0 &&
        ReadFile(file, marker, sizeof(marker), &read, NULL) &&
        read == sizeof(marker) && !memcmp(marker, header, sizeof(header))) {
        DWORD bytes = (DWORD)(length.QuadPart - sizeof(header));
        if (ReadFile(file, entries, bytes, &read, NULL) && read == bytes) {
            entry_count = bytes / sizeof(Retraining);
            can_save = true;
        }
    }
    CloseHandle(file);
    return TRUE;
}

static unsigned find_retraining(uint64_t community, uint32_t survivor, unsigned family)
{
    for (unsigned i = 0; i < entry_count; ++i)
        if (entries[i].community == community && entries[i].survivor == survivor &&
            entries[i].family == family) return i;
    return entry_count;
}

uint32_t retraining_generation(uint64_t community, uint32_t survivor, unsigned family)
{
    if (!community || !survivor || survivor == UINT32_MAX || family >= TRAINABLE_SKILLS) return 0;
    InitOnceExecuteOnce(&initialized, load_retraining, NULL, NULL);
    AcquireSRWLockShared(&lock);
    unsigned index = find_retraining(community, survivor, family);
    uint32_t generation = index < entry_count ? entries[index].generation : 0;
    ReleaseSRWLockShared(&lock);
    return generation;
}

static bool save_retraining(void)
{
    wchar_t temporary[MAX_PATH];
    wcscpy(temporary, state_path);
    wcscat(temporary, L".tmp");
    HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD wrote, bytes = entry_count * sizeof(Retraining);
    bool saved = WriteFile(file, header, sizeof(header), &wrote, NULL) && wrote == sizeof(header) &&
        WriteFile(file, entries, bytes, &wrote, NULL) && wrote == bytes && FlushFileBuffers(file);
    CloseHandle(file);
    if (saved && MoveFileExW(temporary, state_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temporary);
    return false;
}

bool record_retraining(uint64_t community, uint32_t survivor, unsigned family, uint32_t generation)
{
    if (!community || !survivor || survivor == UINT32_MAX || family >= TRAINABLE_SKILLS || !generation)
        return false;
    InitOnceExecuteOnce(&initialized, load_retraining, NULL, NULL);
    AcquireSRWLockExclusive(&lock);
    unsigned index = find_retraining(community, survivor, family);
    unsigned old_count = entry_count;
    bool saved = false;
    if (can_save && index < MAX_RETRAININGS) {
        Retraining original = entries[index];
        if (index == entry_count) ++entry_count;
        entries[index] = (Retraining){community, survivor, family, generation, 0};
        saved = save_retraining();
        if (!saved) {
            entries[index] = original;
            entry_count = old_count;
        }
    }
    ReleaseSRWLockExclusive(&lock);
    return saved;
}
