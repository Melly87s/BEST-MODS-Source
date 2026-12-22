#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS Better UI HUD Information/HudLayout.h"
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include <wincrypt.h>
#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef struct { const wchar_t *data; int count, capacity; } GameString;
typedef struct { float r, g, b, a; } Color;
typedef struct { uint32_t id; uint64_t xp; } Survivor;
typedef struct { uint64_t level, next_total; } Progress;
typedef struct { uint64_t level; const wchar_t *name, *name_lt; } Rank;
typedef struct { uintptr_t data; int count, capacity; } GameArray;
typedef struct { uintptr_t object; uint8_t metadata[16]; } ObjectEntry;
typedef struct { uint32_t id, padding; uintptr_t actor; } VisualSurvivor;
typedef struct { float x, y; } Point;
typedef struct { float x, y, z; } Vector;
typedef struct { uint8_t colliding_only, padding[3]; Vector origin, extent; } ActorBounds;
typedef struct { Vector world; Point screen; uint8_t projected; } ScreenProjection;
typedef void (__fastcall *GameEvent)(uintptr_t, uintptr_t, void *);
typedef void (__fastcall *PostRender)(uintptr_t);
typedef float (__fastcall *GameTime)(uintptr_t);
typedef void (__fastcall *DrawLabel)(uintptr_t, const GameString *, const Color *,
                                    float, float, uintptr_t, float, bool);
typedef void (__fastcall *DrawGauge)(uintptr_t, const Color *, float, float, float, float);
typedef void (__fastcall *DrawStroke)(uintptr_t, float, float, float, float, const Color *, float);

enum {
    LOCAL_PLAYER_RVA = 0x470c690,
    PLAYER_CONTROLLER_OFFSET = 0x30,
    CONTROLLER_HUD_OFFSET = 0x3f0,
    CONTROLLER_SURVIVOR_OFFSET = 0xb58,
    PAWN_CHARACTER_COMPONENT_OFFSET = 0xba0,
    COMPONENT_CHARACTER_OFFSET = 0x190,
    CHARACTER_RECORD_ID_OFFSET = 0x368,
    WORLD_RVA = 0x4726808,
    OBJECT_TABLE_RVA = 0x46326b0,
    OBJECT_COUNT_RVA = 0x46326bc,
    COMMUNITY_MANAGER_CLASS_RVA = 0x455dbb8,
    COMMUNITY_MANAGER_CONTROLLER_OFFSET = 0x390,
    COMMUNITY_ARRANGED_SURVIVORS_OFFSET = 0x438,
    COMMUNITY_ACTIVE_OFFSET = 0x470,
    FRONTEND_SURVIVOR_ID_OFFSET = 0x3a0,
    ACTOR_FLAGS_OFFSET = 0xcc,
    ROSTER_LIMIT = 64,
    HUD_OWNER_OFFSET = 0x360,
    HUD_FLAGS_OFFSET = 0x368,
    HUD_CANVAS_OFFSET = 0x3a8,
    CANVAS_SIZE_OFFSET = 0x40,
    POST_RENDER_INDEX = 199,
    POST_RENDER_RVA = 0x1d6abe0,
    TEST_HUD_POST_RENDER_RVA = 0x41a150,
    GAME_TIME_RVA = 0x1dae4e0,
    DRAW_TEXT_RVA = 0x1d5a690,
    DRAW_RECT_RVA = 0x1d5a330,
    DRAW_LINE_RVA = 0x1d59e30,
    PROCESS_EVENT_RVA = 0x11ff660,
    NAME_ALIASES_RVA = 0x4629460,
    NAME_POOL_RVA = 0x4629dc8,
};

static uintptr_t game;
static Survivor *ledger;
static size_t count, capacity;
static SRWLOCK ledger_lock = SRWLOCK_INIT;
static bool dirty;
static wchar_t save_path[MAX_PATH], temp_path[MAX_PATH];
static INIT_ONCE gl_once = INIT_ONCE_STATIC_INIT;
static HMODULE system_gl;
typedef struct { uintptr_t manager, controller, actor_bounds, projection, stock_anchor; } CommunityBinding;
static CommunityBinding community;
static SRWLOCK community_lock = SRWLOCK_INIT;

_Static_assert(sizeof(ObjectEntry) == 24, "Steam object entry size");
_Static_assert(sizeof(VisualSurvivor) == 16, "Steam arranged survivor size");
_Static_assert(offsetof(ActorBounds, extent) == 0x10, "Steam actor bounds output offset");
_Static_assert(offsetof(ScreenProjection, projected) == 0x14, "Steam projection result offset");

static bool readable(uintptr_t address, size_t size)
{
    MEMORY_BASIC_INFORMATION region;
    if (address < 65536 || !VirtualQuery((void *)address, &region, sizeof(region))) return false;
    if (region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    size_t offset = address - (uintptr_t)region.BaseAddress;
    return offset <= region.RegionSize && size <= region.RegionSize - offset;
}

static uintptr_t pointer_at(uintptr_t address)
{
    return readable(address, sizeof(uintptr_t)) ? *(const uintptr_t *)address : 0;
}

static uintptr_t local_controller(void)
{
    return pointer_at(pointer_at(game + LOCAL_PLAYER_RVA) + PLAYER_CONTROLLER_OFFSET);
}

static uint32_t character_id(uintptr_t character)
{
    if (!readable(character, CHARACTER_RECORD_ID_OFFSET + sizeof(uint32_t))) return 0;
    uint32_t id = *(const uint32_t *)(character + CHARACTER_RECORD_ID_OFFSET);
    return id == UINT32_MAX ? 0 : id;
}

static uint32_t current_survivor(uintptr_t controller)
{
    uintptr_t pawn = pointer_at(controller + CONTROLLER_SURVIVOR_OFFSET);
    if (!readable(pawn, PAWN_CHARACTER_COMPONENT_OFFSET + sizeof(uintptr_t))) return 0;
    uintptr_t component = pointer_at(pawn + PAWN_CHARACTER_COMPONENT_OFFSET);
    return character_id(pointer_at(component + COMPONENT_CHARACTER_OFFSET));
}

static bool copy_live(uintptr_t address, void *result, size_t size)
{
    return address >= 65536 && ReadProcessMemory(GetCurrentProcess(), (const void *)address, result, size, NULL);
}

static uintptr_t copy_live_pointer(uintptr_t address)
{
    uintptr_t result = 0;
    return copy_live(address, &result, sizeof(result)) ? result : 0;
}

static bool object_named(uintptr_t object, const char *expected)
{
    int32_t index;
    if (!copy_live(object + 0x18, &index, sizeof(index))) return false;
    if (index >= 0 && index < 0x1000 &&
        !copy_live(game + NAME_ALIASES_RVA + (size_t)index * 4, &index, sizeof(index))) return false;
    uintptr_t pool = copy_live_pointer(game + NAME_POOL_RVA);
    char name[64];
    size_t length = strlen(expected) + 1;
    return pool && index >= 0 && length <= sizeof(name) &&
        copy_live(pool + (uint32_t)index + 8, name, length) && !memcmp(name, expected, length);
}

static uintptr_t find_member(uintptr_t type, const char *name)
{
    for (int depth = 0; type && depth < 16; ++depth, type = copy_live_pointer(type + 0x30)) {
        uintptr_t field = copy_live_pointer(type + 0x38);
        for (int i = 0; field && i < 2048; ++i, field = copy_live_pointer(field + 0x28)) {
            if (object_named(field, name)) return field;
        }
    }
    return 0;
}

static bool field_at(uintptr_t function, const char *name, uint32_t expected)
{
    uintptr_t field = find_member(function, name);
    uint32_t offset;
    return field && copy_live(field + 0x50, &offset, sizeof(offset)) && offset == expected;
}

static void publish_community(CommunityBinding binding)
{
    AcquireSRWLockExclusive(&community_lock);
    community = binding;
    ReleaseSRWLockExclusive(&community_lock);
}

static CommunityBinding community_snapshot(void)
{
    AcquireSRWLockShared(&community_lock);
    CommunityBinding result = community;
    ReleaseSRWLockShared(&community_lock);
    return result;
}

static void find_community_manager(void)
{
    static uintptr_t last_world, last_controller, bound_type;
    static int cursor;
    static unsigned inactive_ticks;
    uintptr_t world = copy_live_pointer(game + WORLD_RVA);
    uintptr_t pc = copy_live_pointer(copy_live_pointer(game + LOCAL_PLAYER_RVA) + PLAYER_CONTROLLER_OFFSET);
    if (world != last_world || pc != last_controller) {
        publish_community((CommunityBinding){0});
        cursor = 0;
        last_world = world;
        last_controller = pc;
        bound_type = 0;
        inactive_ticks = 0;
    }
    if (!world || !pc) return;
    CommunityBinding current = community_snapshot();
    if (current.manager && copy_live_pointer(current.manager + 0x10) == bound_type) {
        if (copy_live_pointer(current.manager + COMMUNITY_MANAGER_CONTROLLER_OFFSET) == pc) {
            inactive_ticks = 0;
            return;
        }
        if (++inactive_ticks < 12) return;
        inactive_ticks = 0;
    } else if (current.manager) {
        publish_community((CommunityBinding){0});
    }
    uintptr_t manager_class = copy_live_pointer(game + COMMUNITY_MANAGER_CLASS_RVA);
    uintptr_t objects = copy_live_pointer(game + OBJECT_TABLE_RVA);
    int total = 0;
    if (!manager_class || !objects || !copy_live(game + OBJECT_COUNT_RVA, &total, sizeof(total)) ||
        total <= 0 || total > 2000000) return;
    if (cursor >= total) cursor = 0;
    ObjectEntry entries[256];
    int end = cursor + 32768;
    if (end > total) end = total;
    while (cursor < end) {
        int batch = end - cursor;
        if (batch > (int)_countof(entries)) batch = _countof(entries);
        bool copied = copy_live(objects + (size_t)cursor * sizeof(*entries), entries, (size_t)batch * sizeof(*entries));
        cursor += batch;
        if (!copied) continue;
        for (int i = 0; i < batch; ++i) {
            uintptr_t actor = entries[i].object;
            if (actor < 65536 || copy_live_pointer(actor + COMMUNITY_MANAGER_CONTROLLER_OFFSET) != pc) continue;
            uintptr_t type = copy_live_pointer(actor + 0x10);
            if (copy_live_pointer(type + 0x30) != manager_class || !object_named(type, "CommunityScreenManager_C")) continue;
            uintptr_t bounds = find_member(type, "GetActorBounds");
            uintptr_t projection = find_member(copy_live_pointer(pc + 0x10), "ProjectWorldLocationToScreen");
            uintptr_t stock_anchor = find_member(type, "GetSurvivorUIAnchorPoints");
            if (!field_at(bounds, "Origin", offsetof(ActorBounds, origin)) ||
                !field_at(bounds, "BoxExtent", offsetof(ActorBounds, extent))) bounds = 0;
            if (!field_at(projection, "WorldLocation", offsetof(ScreenProjection, world)) ||
                !field_at(projection, "ScreenLocation", offsetof(ScreenProjection, screen)) ||
                !field_at(projection, "ReturnValue", offsetof(ScreenProjection, projected))) projection = 0;
            if (!field_at(stock_anchor, "ArrangedSurvivorIndex", 0) ||
                !field_at(stock_anchor, "FootAnchorPointScreenSpace", 4) ||
                !field_at(stock_anchor, "OverheadAnchorPointScreenSpace", 12)) stock_anchor = 0;
            bound_type = type;
            publish_community((CommunityBinding){actor, pc, bounds, projection, stock_anchor});
            return;
        }
    }
}

static bool community_is_open(CommunityBinding binding, uintptr_t controller)
{
    uint8_t active;
    return binding.manager && binding.controller == controller &&
        pointer_at(binding.manager + COMMUNITY_MANAGER_CONTROLLER_OFFSET) == controller &&
        copy_live(binding.manager + COMMUNITY_ACTIVE_OFFSET, &active, sizeof(active)) && (active & 1);
}

static bool stock_post_render(uintptr_t handler)
{
    // TestHUD_C uses a jump thunk to the same stock PostRender implementation.
    return handler == game + POST_RENDER_RVA || handler == game + TEST_HUD_POST_RENDER_RVA;
}

static __uint128_t total_for_level(uint64_t level)
{
    __uint128_t steps = level;
    // Reaching level N costs 100 times N XP on that step.
    return steps * (steps + 1) * 50;
}

static Progress progress_for(uint64_t xp)
{
    uint64_t low = 0, high = xp / 100 + 1;
    while (high - low > 1) {
        uint64_t middle = low + (high - low) / 2;
        if (total_for_level(middle) <= xp) low = middle;
        else high = middle;
    }
    __uint128_t next = total_for_level(low + 1);
    return (Progress){low, next > UINT64_MAX ? UINT64_MAX : (uint64_t)next};
}

static const wchar_t *rank_for(uint64_t level)
{
    static const Rank ranks[] = {
        {0, L"Rookie", L"Naujokas"}, {1, L"Scavenger", L"Rinkėjas"},
        {2, L"Scout", L"Žvalgas"}, {3, L"Lone Wolf", L"Vienišas vilkas"},
        {4, L"Trailblazer", L"Kelio pradininkas"}, {5, L"Ranger", L"Reindžeris"},
        {8, L"Veteran", L"Veteranas"}, {12, L"Warden", L"Sargas"},
        {16, L"Ironclad", L"Geležinis"}, {20, L"Lionheart", L"Liūtaširdis"},
        {25, L"Vanguard", L"Avangardas"}, {32, L"Dreadnought", L"Neįveikiamasis"},
        {40, L"Legend", L"Legenda"}, {50, L"Last Light", L"Paskutinė šviesa"},
        {65, L"Ashborne", L"Gimęs iš pelenų"}, {80, L"Apex", L"Viršūnė"},
        {100, L"Immortal", L"Nemirtingasis"},
    };
    for (size_t i = _countof(ranks) - 1; i > 0; --i) {
        if (level >= ranks[i].level) return BM_TEXT(ranks[i].name, ranks[i].name_lt);
    }
    return BM_TEXT(ranks[0].name, ranks[0].name_lt);
}

// Called before the HUD hook is installed or while the caller holds ledger_lock.
static Survivor *entry_for(uint32_t id)
{
    for (size_t i = 0; i < count; ++i) {
        if (ledger[i].id == id) return &ledger[i];
    }
    if (count == capacity) {
        size_t next = capacity ? capacity * 2 : 16;
        Survivor *expanded = realloc(ledger, next * sizeof(*ledger));
        if (!expanded) return NULL;
        ledger = expanded;
        capacity = next;
    }
    ledger[count] = (Survivor){id, 0};
    return &ledger[count++];
}

static const BYTE save_tag[] = {'S','L','E','X','P',1,0,0};
enum { RECORD_BYTES = 12, MAX_SAVE_BYTES = 32 * 1024 * 1024 };

static bool write_progress(const Survivor *records, size_t size)
{
    if (size > (MAX_SAVE_BYTES - 4096) / RECORD_BYTES) return false;
    DWORD length = (DWORD)(sizeof(save_tag) + size * RECORD_BYTES);
    BYTE *payload = malloc(length);
    if (!payload) return false;
    memcpy(payload, save_tag, sizeof(save_tag));
    for (size_t i = 0; i < size; ++i) {
        BYTE *row = payload + sizeof(save_tag) + i * RECORD_BYTES;
        memcpy(row, &records[i].id, sizeof(records[i].id));
        memcpy(row + sizeof(records[i].id), &records[i].xp, sizeof(records[i].xp));
    }
    DATA_BLOB input = {length, payload}, sealed = {0};
    bool ok = CryptProtectData(&input, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &sealed);
    free(payload);
    if (!ok) return false;

    HANDLE file = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, NULL);
    ok = false;
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        ok = WriteFile(file, sealed.pbData, sealed.cbData, &written, NULL) &&
             written == sealed.cbData && FlushFileBuffers(file);
        if (!CloseHandle(file)) ok = false;
        if (ok) ok = MoveFileExW(temp_path, save_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        if (!ok) DeleteFileW(temp_path);
    }
    LocalFree(sealed.pbData);
    return ok;
}

static bool read_progress(HANDLE file)
{
    LARGE_INTEGER length;
    if (!GetFileSizeEx(file, &length) || length.QuadPart <= 0 || length.QuadPart > MAX_SAVE_BYTES) return false;
    DWORD size = (DWORD)length.QuadPart;
    BYTE *bytes = malloc(size);
    if (!bytes) return false;
    DWORD got;
    DATA_BLOB sealed = {size, bytes}, payload = {0};
    bool ok = ReadFile(file, bytes, size, &got, NULL) && got == size &&
        CryptUnprotectData(&sealed, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &payload);
    free(bytes);
    if (!ok) return false;

    ok = payload.cbData >= sizeof(save_tag) &&
         (payload.cbData - sizeof(save_tag)) % RECORD_BYTES == 0 &&
         memcmp(payload.pbData, save_tag, sizeof(save_tag)) == 0;
    for (size_t i = sizeof(save_tag); ok && i < payload.cbData; i += RECORD_BYTES) {
        uint32_t id;
        uint64_t xp;
        memcpy(&id, payload.pbData + i, sizeof(id));
        memcpy(&xp, payload.pbData + i + sizeof(id), sizeof(xp));
        Survivor *entry = id && id != UINT32_MAX ? entry_for(id) : NULL;
        ok = entry != NULL;
        if (entry) entry->xp = xp;
    }
    LocalFree(payload.pbData);
    return ok;
}

static bool migrate_legacy_progress(const wchar_t *path)
{
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    FILE *file = _wfopen(path, L"r");
    if (!file) return false;
    char line[96];
    bool ok = true;
    while (fgets(line, sizeof(line), file)) {
        uint32_t id;
        uint64_t xp;
        char extra;
        if (sscanf(line, "%" SCNu32 " %" SCNu64 " %c", &id, &xp, &extra) != 2 || !id ||
            id == UINT32_MAX) continue;
        Survivor *entry = entry_for(id);
        if (!entry) {
            ok = false;
            break;
        }
        entry->xp = xp;
    }
    ok = ok && !ferror(file);
    if (fclose(file)) ok = false;
    if (!ok || !write_progress(ledger, count)) return false;

    // The protected copy is durable before retiring the plaintext record.
    wchar_t backup[MAX_PATH];
    if (SetFileAttributesW(path, (attributes & ~FILE_ATTRIBUTE_NORMAL) | FILE_ATTRIBUTE_HIDDEN) &&
        swprintf(backup, _countof(backup), L"%ls.legacy", path) >= 0) {
        MoveFileExW(path, backup, MOVEFILE_WRITE_THROUGH);
    }
    return true;
}

static bool initialize_progress_at(const wchar_t *local)
{
    wchar_t legacy[MAX_PATH];
    if (swprintf(save_path, _countof(save_path), L"%ls\\StateOfDecay2\\Saved\\SurvivorLifeProgress.dat", local) < 0 ||
        swprintf(temp_path, _countof(temp_path), L"%ls.%lu.tmp", save_path, GetCurrentProcessId()) < 0 ||
        swprintf(legacy, _countof(legacy), L"%ls\\StateOfDecay2\\Saved\\BEST MODS - Survivor Experience.tsv", local) < 0) return false;

    HANDLE file = CreateFileW(save_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        return (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) && migrate_legacy_progress(legacy);
    }
    bool ok = read_progress(file);
    CloseHandle(file);
    DWORD attributes = GetFileAttributesW(save_path);
    if (ok && attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_HIDDEN)) {
        SetFileAttributesW(save_path, (attributes & ~FILE_ATTRIBUTE_NORMAL) | FILE_ATTRIBUTE_HIDDEN);
    }
    return ok;
}

static bool initialize_save(void)
{
    wchar_t local[MAX_PATH];
    DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", local, _countof(local));
    return size && size < _countof(local) && initialize_progress_at(local);
}

static void save_checkpoint(void)
{
    AcquireSRWLockExclusive(&ledger_lock);
    if (!dirty) {
        ReleaseSRWLockExclusive(&ledger_lock);
        return;
    }
    size_t size = count;
    Survivor *snapshot = malloc(size * sizeof(*snapshot));
    if (snapshot) {
        memcpy(snapshot, ledger, size * sizeof(*snapshot));
        dirty = false;
    }
    ReleaseSRWLockExclusive(&ledger_lock);
    if (!snapshot) return;

    bool ok = write_progress(snapshot, size);
    if (!ok) {
        AcquireSRWLockExclusive(&ledger_lock);
        dirty = true;
        ReleaseSRWLockExclusive(&ledger_lock);
    }
    free(snapshot);
}

static uint64_t award_xp(uint32_t id, float world_seconds, bool focused)
{
    static uint32_t previous_id;
    static float previous_seconds;
    static double earned;
    float elapsed = world_seconds - previous_seconds;
    if (id && id == previous_id && elapsed > 0.f && elapsed <= .5f && focused) {
        earned += elapsed;
    } else if (!id || id != previous_id || elapsed < 0.f) {
        earned = 0;
    }
    previous_id = id;
    previous_seconds = world_seconds;
    if (!id) return 0;

    AcquireSRWLockExclusive(&ledger_lock);
    Survivor *entry = entry_for(id);
    if (entry && earned >= 1.0) {
        earned -= 1.0;
        if (entry->xp < UINT64_MAX) {
            ++entry->xp;
            dirty = true;
        }
    }
    uint64_t result = entry ? entry->xp : 0;
    ReleaseSRWLockExclusive(&ledger_lock);
    return result;
}

static uint64_t recorded_xp(uint32_t id)
{
    uint64_t result = 0;
    AcquireSRWLockShared(&ledger_lock);
    for (size_t i = 0; i < count; ++i) {
        if (ledger[i].id == id) {
            result = ledger[i].xp;
            break;
        }
    }
    ReleaseSRWLockShared(&ledger_lock);
    return result;
}

static int format_play_time(wchar_t *text, size_t size, uint64_t seconds)
{
    return swprintf(text, size, BM_TEXT(L"TIME PLAYED %02lluh %02llum %02llus",L"ŽAISTA %02llu val. %02llu min. %02llu sek."),
                    (unsigned long long)(seconds / 3600),
                    (unsigned long long)(seconds / 60 % 60),
                    (unsigned long long)(seconds % 60));
}

static int read_visual_survivors(uintptr_t manager, VisualSurvivor *results)
{
    GameArray roster;
    if (!copy_live(manager + COMMUNITY_ARRANGED_SURVIVORS_OFFSET, &roster, sizeof(roster)) ||
        roster.count <= 0 || roster.count > roster.capacity) return 0;
    int limit = roster.count < ROSTER_LIMIT ? roster.count : ROSTER_LIMIT;
    return copy_live(roster.data, results, (size_t)limit * sizeof(*results)) ? limit : 0;
}

static bool is_visual_survivor(VisualSurvivor survivor)
{
    uint32_t id;
    uint8_t flags;
    return survivor.id && survivor.id != UINT32_MAX &&
        copy_live(survivor.actor + FRONTEND_SURVIVOR_ID_OFFSET, &id, sizeof(id)) && id == survivor.id &&
        copy_live(survivor.actor + ACTOR_FLAGS_OFFSET, &flags, sizeof(flags)) && !(flags & 1);
}

static void draw_label(uintptr_t hud, const wchar_t *label, const Color *color,
                       float x, float y, float scale, bool bold)
{
    int count_with_null = (int)wcslen(label) + 1;
    GameString text = {label, count_with_null, count_with_null};
    const Color shadow = {.014f, .015f, .012f, .96f};
    DrawLabel draw = (DrawLabel)(game + DRAW_TEXT_RVA);
    draw(hud, &text, &shadow, x+1.f, y+1.f, 0, scale, false);
    if (bold) draw(hud, &text, color, x + fmaxf(.55f, scale * .65f), y, 0, scale, false);
    draw(hud, &text, color, x, y, 0, scale, false);
}

typedef void (*BadgeStroke)(void *, Point, Point, Color, float);

static const wchar_t *const crest_names[] = {
    L"Bronze", L"Silver", L"Gold", L"Platinum", L"Diamond", L"Emerald", L"Master", L"Top"
};
static const wchar_t *const crest_names_lt[] = {
    L"Bronza", L"Sidabras", L"Auksas", L"Platina", L"Deimantas", L"Smaragdas", L"Meistras", L"Viršūnė"
};

static uint64_t crest_family(uint64_t level)
{
    uint64_t tier = level / 10;
    return tier ? (tier - 1) / 5 : 0;
}

static float crest_scale(uint64_t family)
{
    return .63f + .018f * (float)(family < 20 ? family : 20);
}

static float badge_above_center(uint64_t level)
{
    uint64_t family = crest_family(level);
    return crest_scale(family) * (family == 0 ? 9.4f : family < 7 ? 13.4f : 15.3f);
}

static float badge_below_center(uint64_t level)
{
    float crest = crest_scale(crest_family(level));
    return level < 10 ? 9.4f * crest : 15.1f * fmaxf(.82f, crest);
}

static int format_crest_name(wchar_t *text, size_t size, uint64_t level)
{
    uint64_t family = crest_family(level);
    if (family < _countof(crest_names))
        return swprintf(text, size, L"%ls", BM_TEXT(crest_names[family],crest_names_lt[family]));
    return swprintf(text, size, BM_TEXT(L"Space %" PRIu64,L"Kosmosas %" PRIu64), family - _countof(crest_names) + 1);
}

static void rank_crest(BadgeStroke stroke, void *context, uint64_t family)
{
    static const Color metals[] = {
        {.82f,.53f,.34f,1.f}, {.76f,.83f,.89f,1.f}, {.99f,.79f,.40f,1.f},
        {.55f,.86f,.88f,1.f}, {.58f,.74f,1.f,1.f}, {.48f,.91f,.68f,1.f},
        {.80f,.58f,.99f,1.f}, {1.f,.89f,.63f,1.f}
    };
    static const Color nebulae[] = {
        {.51f,.83f,1.f,1.f}, {.86f,.65f,1.f,1.f}, {1.f,.62f,.74f,1.f},
        {.56f,.96f,.85f,1.f}, {1.f,.78f,.57f,1.f}, {.75f,.75f,1.f,1.f}
    };
    static const Point sides[][4] = {
        {{-6,-5},{-7,0},{-5,5},{0,8}},
        {{-8,-4},{-7,2},{-4,7},{0,10}},
        {{-5,-7},{-8,-1},{-6,4},{0,9}},
        {{-7,-6},{-8,1},{-3,5},{0,9}},
    };
    static const Point crowns[] = {{0,-8},{0,-10},{0,-12},{0,-9}};
    static const Point cores[][5] = {
        {{0,-4},{3,0},{0,4},{-3,0},{0,-4}},
        {{-3,2},{0,-4},{3,2},{0,1},{-3,2}},
        {{-3,-2},{0,2},{3,-2},{3,0},{0,4}},
        {{-2,-4},{2,-4},{3,1},{0,4},{-3,1}},
    };
    const Color shadow = {.046f,.047f,.052f,1.f};
    const Color ivory = {.99f,.95f,.81f,1.f};
    bool space = family >= _countof(metals);
    Color metal = space ? nebulae[(family - _countof(metals) + family / 16) % _countof(nebulae)]
                        : metals[family];
    unsigned shield = (unsigned)(family & 15);
    unsigned sigil = (unsigned)((family ^ (family >> 4)) & 15);
    unsigned wings = (unsigned)((family ^ (family >> 4) ^ (family >> 8)) & 15);
    unsigned leaves = family < 8 ? (unsigned)family : 8;
    const Point *profile = sides[shield & 3];
    Point crown = crowns[shield >> 2];
    for (int side = -1; side <= 1; side += 2) {
        Point from = crown;
        for (size_t edge = 0; edge < 4; ++edge) {
            Point to = {profile[edge].x * side, profile[edge].y};
            stroke(context, from, to, shadow, 2.7f);
            stroke(context, from, to, metal, 1.55f);
            from = to;
        }
        for (unsigned leaf = 0; leaf < leaves; ++leaf) {
            float spread = 8.9f + leaf * .70f;
            float lift = leaf * 1.08f;
            float rise = .65f + (wings & 3) * .36f;
            Point stem = {side * (6.f + leaf * .52f), 5.f - lift};
            Point tip = {side * spread, 5.f - lift - rise};
            stroke(context, stem, tip, metal, 1.05f);
            if (family >= 4) {
                stroke(context, tip, (Point){stem.x + side * .8f, stem.y - 1.6f}, metal, .75f);
            }
        }
    }
    const Point *core = cores[sigil & 3];
    float tilt = ((float)(sigil >> 2) - 1.5f) * .20f;
    for (size_t i = 1; i < 5; ++i) {
        Point from = {core[i-1].x + core[i-1].y * tilt, core[i-1].y};
        Point to = {core[i].x + core[i].y * tilt, core[i].y};
        stroke(context, from, to, ivory, 1.15f);
    }
    if (family >= 7) {
        float peak = crown.y - 1.1f;
        stroke(context, (Point){-3.5f,peak + 1.f}, (Point){0,peak - 1.7f}, ivory, 1.f);
        stroke(context, (Point){0,peak - 1.7f}, (Point){3.5f,peak + 1.f}, ivory, 1.f);
    }
    if (space) {
        unsigned phase = (unsigned)(wings >> 2);
        float tilt = 2.4f + phase * .5f;
        stroke(context, (Point){-13.5f,tilt}, (Point){-9.5f,tilt + 1.6f}, ivory, .75f);
        stroke(context, (Point){-9.5f,tilt + 1.6f}, (Point){3.2f,0}, metal, .75f);
        stroke(context, (Point){3.2f,0}, (Point){13.4f,-tilt - 2.f}, metal, .75f);
        unsigned sparks = 2 + (unsigned)((family - 8) / 4 < 4 ? (family - 8) / 4 : 4);
        for (unsigned i = 0; i < sparks; ++i) {
            float x = (i % 2 ? 1.f : -1.f) * (8.2f + (i / 2) * 2.5f);
            float y = -9.4f + (i / 2) * 1.9f;
            stroke(context, (Point){x,y - .85f}, (Point){x,y + .85f}, ivory, .85f);
            stroke(context, (Point){x - .85f,y}, (Point){x + .85f,y}, ivory, .85f);
        }
    }
    // Preserve distinct crests at arbitrarily high levels within the XP counter.
    uint64_t rivets = family >> 12;
    for (unsigned i = 0; rivets; ++i, rivets >>= 1) {
        if (!(rivets & 1)) continue;
        float x = ((float)(i % 8) - 3.5f) * 2.65f;
        float y = i < 8 ? -14.3f : 10.f;
        stroke(context, (Point){x,y}, (Point){x,y + 1.0f}, ivory, .9f);
    }
}

typedef struct { BadgeStroke stroke; void *context; float scale; } ScaledBadge;

static void scale_badge_stroke(void *context, Point from, Point to, Color color, float width)
{
    const ScaledBadge *badge = context;
    float s = badge->scale;
    badge->stroke(badge->context, (Point){from.x * s,from.y * s},
                  (Point){to.x * s,to.y * s}, color, width * s);
}

static void badge_shape(BadgeStroke stroke, void *context, uint64_t level)
{
    uint64_t tier = level / 10;
    uint64_t family = crest_family(level);
    unsigned stars = tier ? 1 + (unsigned)((tier - 1) % 5) : 0;
    float scale = crest_scale(family);
    ScaledBadge badge = {stroke, context, scale};
    rank_crest(scale_badge_stroke, &badge, family);
    ScaledBadge star_badge = {stroke, context, fmaxf(.82f, scale)};
    const Color gold = {1.f,.84f,.47f,1.f};
    static const Point star[] = {{0,-1.9f},{.42f,-.60f},{1.8f,-.60f},
        {.68f,.22f},{1.1f,1.55f},{0,.72f},{-1.1f,1.55f},
        {-.68f,.22f},{-1.8f,-.60f},{-.42f,-.60f},{0,-1.9f}};
    for (unsigned i = 0; i < stars; ++i) {
        float x = ((float)i - ((float)stars - 1.f) * .5f) * 4.6f;
        float y = 13.f;
        for (size_t edge = 1; edge < _countof(star); ++edge) {
            Point from = {star[edge-1].x + x, star[edge-1].y + y};
            Point to = {star[edge].x + x, star[edge].y + y};
            scale_badge_stroke(&star_badge, from, to, gold, .95f);
        }
    }
}

typedef struct { uintptr_t hud; float x, y, scale; } BadgeContext;

static void hud_badge_stroke(void *context, Point from, Point to, Color color, float width)
{
    const BadgeContext *badge = context;
    DrawStroke stroke = (DrawStroke)(game + DRAW_LINE_RVA);
    stroke(badge->hud, badge->x + from.x * badge->scale, badge->y + from.y * badge->scale,
           badge->x + to.x * badge->scale, badge->y + to.y * badge->scale,
           &color, width * badge->scale);
}

static void draw_named_badge(uintptr_t hud, float center_x, float center_y, float scale,
                             float icon_size, uint64_t level)
{
    BadgeContext badge = {hud, center_x, center_y, icon_size * scale};
    badge_shape(hud_badge_stroke, &badge, level);
    wchar_t name[32];
    int count = format_crest_name(name, _countof(name), level);
    if (count <= 0) return;

    // Estimate text width in the stock HUD font to center the caption under the crest.
    float width = 0.f;
    for (int i = 0; i < count; ++i) {
        const wchar_t glyph = name[i];
        if (glyph == L' ' || glyph == L'i' || glyph == L'l' || glyph == L't' || glyph == L'r') width += 4.f;
        else if (glyph == L'm' || glyph == L'M' || glyph == L'w') width += 10.f;
        else width += 7.5f;
    }
    float text_scale = fminf(.73f * scale, 47.f * scale / width);
    const Color caption = {.98f, .86f, .64f, 1.f};
    draw_label(hud, name, &caption, center_x - width * text_scale * .5f,
               center_y + badge_below_center(level) * badge.scale + 2.f * scale, text_scale, true);
}

static bool overhead_anchor(CommunityBinding binding, uintptr_t actor, Point *anchor)
{
    GameEvent call = (GameEvent)(game + PROCESS_EVENT_RVA);
    ActorBounds bounds = {0};
    call(actor, binding.actor_bounds, &bounds);
    if (!(bounds.extent.z > 0.f && bounds.extent.z < 500.f) ||
        !isfinite(bounds.origin.x) || !isfinite(bounds.origin.y) || !isfinite(bounds.origin.z)) return false;
    ScreenProjection projection = {.world = bounds.origin};
    projection.world.z += bounds.extent.z + 4.f;
    call(binding.controller, binding.projection, &projection);
    if (!projection.projected || !isfinite(projection.screen.x) || !isfinite(projection.screen.y)) return false;
    *anchor = projection.screen;
    return true;
}

static bool stock_overhead_anchor(CommunityBinding binding, int index, int width, int height, Point *anchor)
{
    struct { int index; Point foot, head; } params = {.index = index};
    ((GameEvent)(game + PROCESS_EVENT_RVA))(binding.manager, binding.stock_anchor, &params);
    if (!isfinite(params.head.x) || !isfinite(params.head.y) ||
        !isfinite(params.foot.y) || params.foot.y <= params.head.y) return false;
    if (fabsf(params.head.x) <= 1.f && fabsf(params.foot.y) <= 1.f) {
        params.head.x *= width;
        params.head.y *= height;
        params.foot.y *= height;
    }
    // The stock overhead point is above the name and condition icons.
    // Place the panel lower in the gap above the model.
    params.head.y += (params.foot.y - params.head.y) * .18f;
    *anchor = params.head;
    return true;
}

static void draw_community(uintptr_t hud, CommunityBinding binding, int width, int height)
{
    bool can_project = binding.actor_bounds && binding.projection;
    if (!can_project && !binding.stock_anchor) return;
    VisualSurvivor members[ROSTER_LIMIT];
    int size = read_visual_survivors(binding.manager, members);
    const Color surface = {.025f, .033f, .037f, .9f};
    const Color ivory = {.95f, .91f, .77f, 1.f};
    const Color secondary = {.78f, .81f, .78f, 1.f};
    DrawGauge gauge = (DrawGauge)(game + DRAW_RECT_RVA);
    float scale = fminf(height / 1050.f, width / 1450.f);
    float panel_width = 181.f * scale;
    float panel_height = 35.f * scale;
    for (int i = 0; i < size; ++i) {
        VisualSurvivor member = members[i];
        Point anchor;
        if (!is_visual_survivor(member)) continue;
        bool found = can_project && overhead_anchor(binding, member.actor, &anchor);
        if (!found && binding.stock_anchor) found = stock_overhead_anchor(binding, i, width, height, &anchor);
        if (!found) continue;
        float left = anchor.x - panel_width * .5f;
        // Bounds include space above the rendered model. Use that gap for the card.
        float top = anchor.y + 32.f * scale - panel_height;
        if (left < 0.f || left + panel_width > width || top < height * .05f || anchor.y >= height) continue;
        uint64_t xp = recorded_xp(member.id);
        uint64_t level = progress_for(xp).level;
        wchar_t heading[64], time[80];
        int length = swprintf(heading, _countof(heading), BM_TEXT(L"LVL %llu   %ls",L"%llu LYG.   %ls"),
                              (unsigned long long)level, rank_for(level));
        int time_length = format_play_time(time, _countof(time), xp);
        if (length <= 0 || time_length <= 0) continue;
        float title_scale = fminf(scale, 122.f * scale / (7.f * length));
        float time_scale = fminf(.8f * scale, 122.f * scale / (7.2f * time_length));
        float text_x = left + 52.f * scale;
        gauge(hud, &surface, left, top, panel_width, panel_height);
        float upper = badge_above_center(level);
        float badge_size = fminf(2.1f, 22.f / (upper + badge_below_center(level)));
        float badge_y = top + (2.f + upper * badge_size) * scale;
        draw_named_badge(hud, left + 25.f * scale, badge_y, scale, badge_size, level);
        draw_label(hud, heading, &ivory, text_x, top + 5.f * scale, title_scale, true);
        draw_label(hud, time, &secondary, text_x, top + 19.f * scale, time_scale, false);
    }
}

static void __fastcall xp_post_render(uintptr_t hud)
{
    ((PostRender)(game + POST_RENDER_RVA))(hud);
    uintptr_t pc = local_controller();
    if (!pc || pointer_at(hud + HUD_OWNER_OFFSET) != pc) return;
    uintptr_t canvas = pointer_at(hud + HUD_CANVAS_OFFSET);
    if (!readable(canvas + CANVAS_SIZE_OFFSET, 2 * sizeof(int))) return;
    const int *viewport = (const int *)(canvas + CANVAS_SIZE_OFFSET);
    int width = viewport[0], height = viewport[1];
    if (width < 320 || height < 240) return;
    CommunityBinding binding = community_snapshot();
    if (community_is_open(binding, pc)) {
        award_xp(0, 0.f, false);
        if(!bm_hud_hidden()) draw_community(hud, binding, width, height);
        return;
    }
    uint32_t id = 0;
    float seconds = 0.f;
    if (readable(hud + HUD_FLAGS_OFFSET, 1) && (*(const unsigned char *)(hud + HUD_FLAGS_OFFSET) & 6) == 2) {
        id = current_survivor(pc);
        if (id) seconds = ((GameTime)(game + GAME_TIME_RVA))(hud);
    }
    if (!isfinite(seconds) || seconds <= 0.f) id = 0;
    DWORD foreground_pid = 0;
    if (id) GetWindowThreadProcessId(GetForegroundWindow(), &foreground_pid);
    uint64_t xp = award_xp(id, seconds, foreground_pid == GetCurrentProcessId());
    if (!id || bm_hud_hidden()) return;
    Progress progress = progress_for(xp);

    wchar_t rank_label[96], xp_label[72], time_label[80];
    int rank_length = swprintf(rank_label, _countof(rank_label), BM_TEXT(L"LVL %llu   %ls",L"%llu LYG.   %ls"),
                               (unsigned long long)progress.level, rank_for(progress.level));
    int xp_length = swprintf(xp_label, _countof(xp_label), L"XP %llu/%llu",
                             (unsigned long long)xp, (unsigned long long)progress.next_total);
    if (rank_length < 0 || xp_length < 0 || format_play_time(time_label, _countof(time_label), xp) < 0) return;
    const Color shadow = {.014f, .015f, .012f, .96f};
    const Color ivory = {.95f, .91f, .77f, 1.f};
    const Color gold = {.91f, .67f, .18f, 1.f};
    float scale = fmaxf(.7f, height / 1050.f)*bm_hud_zoom(BM_HUD_EXPERIENCE);
    float x = fmaxf(width * .043f, 76.f * scale);
    float y = fminf(height * .924f, height - 66.f * scale);
    float left=x-72.f*scale,top=y-12.f*scale;
    bm_hud_place(BM_HUD_EXPERIENCE,width,height,280.f*scale,77.f*scale,&left,&top);
    x=left+72.f*scale;
    y=top+12.f*scale;
    float badge_x=x-38.f*scale;
    float bar_width = 146.f * scale;
    DrawGauge gauge = (DrawGauge)(game + DRAW_RECT_RVA);
    float upper = badge_above_center(progress.level);
    float badge_size = fminf(5.55f, 66.f / (upper + badge_below_center(progress.level)));
    // Leave room for wide, late-game crests and the five-star row.
    float crest = crest_scale(crest_family(progress.level));
    float half_width = crest * (crest_family(progress.level) == 0 ? 8.6f : 15.f);
    if (progress.level >= 10) half_width = fmaxf(half_width, 11.5f * fmaxf(.82f, crest));
    badge_size = fminf(badge_size, 32.f / half_width);
    float badge_y = y + (upper * badge_size - 12.f) * scale;
    draw_named_badge(hud, badge_x, badge_y, scale, badge_size, progress.level);
    draw_label(hud, rank_label, &ivory, x, y, scale, true);
    float xp_y = y + 16.f * scale;
    draw_label(hud, xp_label, &ivory, x, xp_y, scale, false);
    gauge(hud, &shadow, x, xp_y + 17.f * scale, bar_width, 3.f * scale);
    if (xp) gauge(hud, &gold, x, xp_y + 17.f * scale,
                              bar_width * (float)((double)xp / (double)progress.next_total),
                              3.f * scale);
    draw_label(hud, time_label, &ivory, x, xp_y + 23.f * scale, scale * .92f, false);
}

static DWORD WINAPI install_experience(void *unused)
{
    (void)unused;
    game = (uintptr_t)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (const void *)game;
    const IMAGE_NT_HEADERS64 *nt = (const void *)(game + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != 0x673c7aca || nt->OptionalHeader.SizeOfImage != 0x4bb1000) return 0;
    HANDLE active = CreateMutexW(NULL, FALSE, L"Local\\BEST MODS - Survivor Experience");
    if (!active) return 0;
    if (GetLastError() == ERROR_ALREADY_EXISTS || !initialize_save()) {
        CloseHandle(active);
        return 0;
    }
    unsigned tick = 0;
    for (;;) {
        find_community_manager();
        uintptr_t hud = pointer_at(local_controller() + CONTROLLER_HUD_OFFSET);
        uintptr_t table = pointer_at(hud);
        uintptr_t slot = table + POST_RENDER_INDEX * sizeof(void *);
        uintptr_t stock = pointer_at(slot);
        DWORD protection;
        if (stock_post_render(stock) &&
            VirtualProtect((void *)slot, sizeof(void *), PAGE_READWRITE, &protection)) {
            InterlockedCompareExchangePointer((void *volatile *)slot, (void *)xp_post_render, (void *)stock);
            VirtualProtect((void *)slot, sizeof(void *), protection, &protection);
        }
        if (++tick == 20) {
            save_checkpoint();
            tick = 0;
        }
        Sleep(250);
    }
}

static BOOL CALLBACK load_system_gl(PINIT_ONCE once, PVOID parameter, PVOID *context)
{
    (void)once;
    (void)parameter;
    (void)context;
    wchar_t path[MAX_PATH];
    const wchar_t file[] = L"\\opengl32.dll";
    UINT size = GetSystemDirectoryW(path, MAX_PATH);
    if (size && size + _countof(file) <= MAX_PATH) {
        wcscpy(path + size, file);
        system_gl = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    return TRUE;
}

FARPROC resolve_opengl32_export(const char *name)
{
    InitOnceExecuteOnce(&gl_once, load_system_gl, NULL, NULL);
    return system_gl ? GetProcAddress(system_gl, name) : NULL;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)module;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
        wchar_t *leaf = length && length < MAX_PATH ? wcsrchr(path, L'\\') : NULL;
        if (leaf && !_wcsicmp(leaf + 1, L"StateOfDecay2-Win64-Shipping.exe")) {
            HANDLE thread = CreateThread(NULL, 0, install_experience, NULL, 0, NULL);
            if (thread) CloseHandle(thread);
        }
    }
    return TRUE;
}
