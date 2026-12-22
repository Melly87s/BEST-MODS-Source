#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <bcrypt.h>

enum { FIRST_REWARD = 0x7000 };
#include "RewardGroups.h"
enum { FIRST_DAILY = 0x6000, RESOURCE_COUNT = 5 };
enum { SKILL_DEFINITION = 0x80, SPECIALIZATION_OF = 0x2d0 };
typedef struct { uint32_t index, number; } GameName;
typedef struct { GameName *names; int32_t count, capacity; } GameNameArray;
typedef struct { uintptr_t data; int32_t count, capacity; } Array;
typedef struct { uint64_t id; uint8_t rank; uint8_t padding[15]; } SkillRecord;
typedef GameNameArray *(__fastcall *ReadBuffNames)(uintptr_t, GameNameArray *, unsigned char);
typedef void (__fastcall *RefreshSkill)(uintptr_t);
typedef void *(__fastcall *ReadSkillBuffs)(uintptr_t, void *, unsigned char);
typedef uintptr_t (__fastcall *GameClass)(uintptr_t);
typedef uintptr_t (__fastcall *GetTypedOuter)(uintptr_t, uintptr_t);
typedef int (__fastcall *CountCommunityBuffs)(uintptr_t);
typedef bool (__fastcall *UnlearnSpecialization)(uintptr_t, uintptr_t);

void *install_start_hook(void *target, const uint8_t *prologue, size_t size, void *handler);
bool rpg_game_name(uint32_t index, char out[46]);
unsigned retraining_family(unsigned group);
uint32_t retraining_generation(uint64_t community, uint32_t survivor, unsigned family);
bool record_retraining(uint64_t community, uint32_t survivor, unsigned family, uint32_t generation);
static uintptr_t game;
static DWORD roll_context = TLS_OUT_OF_INDEXES;
static DWORD tooltip_context = TLS_OUT_OF_INDEXES;
static DWORD retraining_context = TLS_OUT_OF_INDEXES;
static ReadBuffNames stock_personal_names, stock_community_names;
static RefreshSkill stock_refresh_personal, stock_refresh_community;
static ReadSkillBuffs stock_personal_preview, stock_community_preview, stock_community_display;
static CountCommunityBuffs stock_community_count;
static UnlearnSpecialization stock_unlearn;
static void __fastcall refresh_personal(uintptr_t skill);
static void __fastcall refresh_community(uintptr_t skill);

enum { BASE_SKILL_GROUP = 36, FIRST_SPECIALIZATION_GROUP = 40, LAST_SPECIALIZATION_GROUP = 65 };
typedef struct { uintptr_t actor; unsigned family; uint32_t generation; } PendingRetraining;

static bool read_memory(uintptr_t address, void *value, size_t size)
{
    return address >= 65536 && ReadProcessMemory(GetCurrentProcess(), (const void *)address, value, size, NULL);
}

static uintptr_t pointer_at(uintptr_t address)
{
    uintptr_t value = 0;
    read_memory(address, &value, sizeof(value));
    return value;
}

static void install_pocket_limit(void)
{
    // CharacterRecord pocket capacity loads the base count and then clamps
    // the combined pocket stat to the configured maximum. Use six as the
    // maximum while keeping the base, modifiers and stock clamp intact.
    static const uint8_t stock[] = {0x8b,0x86,0x74,0x01,0x00,0x00};
    static const uint8_t six[] = {0xb8,0x06,0x00,0x00,0x00,0x90};
    void *target = (void *)(game + 0x1d4c63);
    uint8_t code[sizeof(stock)];
    DWORD protection;
    if (!read_memory((uintptr_t)target, code, sizeof(code)) ||
        memcmp(code, stock, sizeof(stock)) ||
        !VirtualProtect(target, sizeof(six), PAGE_EXECUTE_READWRITE, &protection)) return;
    memcpy(target, six, sizeof(six));
    FlushInstructionCache(GetCurrentProcess(), target, sizeof(six));
    VirtualProtect(target, sizeof(six), protection, &protection);
}

static int daily_resource(uint32_t number)
{
    unsigned id = number - FIRST_DAILY;
    return id / 64 < RESOURCE_COUNT && id % 64 < PROFESSION_GROUPS ? (int)(id / 64) : -1;
}

bool rolls_daily_resource(uint32_t survivor, unsigned group);

typedef struct { uintptr_t actor; uint32_t number; } DailyAward;

static bool is_specialized(uintptr_t definition, const uintptr_t *instances, int count)
{
    for (int i = 0; i < count; ++i) {
        uintptr_t current = pointer_at(instances[i] + SKILL_DEFINITION);
        if (current && pointer_at(current + SPECIALIZATION_OF) == definition) return true;
    }
    return false;
}

bool daily_award_is_replaced(uintptr_t actor, uintptr_t definition)
{
    Array skills;
    uintptr_t instances[32];
    return definition && read_memory(actor + 0x5c0, &skills, sizeof(skills)) &&
           skills.count > 0 && (size_t)skills.count <= _countof(instances) &&
           skills.capacity >= skills.count &&
           read_memory(skills.data, instances, skills.count * sizeof(*instances)) &&
           is_specialized(definition, instances, skills.count);
}

static DailyAward find_daily_award(uintptr_t actor, int resource)
{
    uintptr_t enclave = pointer_at(actor + 0xe28);
    Array members;
    uint8_t player = 0;
    if (!enclave || !read_memory(enclave + 0xaf8, &player, sizeof(player)) || !player ||
        !read_memory(enclave + 0x398, &members, sizeof(members)) ||
        members.count <= 0 || members.count > 64 || members.capacity < members.count) return (DailyAward){0};
    uintptr_t roster[64];
    if (!read_memory(members.data, roster, members.count * sizeof(*roster))) return (DailyAward){0};
    for (int i = 0; i < members.count; ++i) {
        Array records, skills;
        uint32_t survivor;
        if (!roster[i] || pointer_at(roster[i] + 0xe28) != enclave ||
            !read_memory(roster[i] + 0x368, &survivor, sizeof(survivor)) || !survivor || survivor == UINT32_MAX ||
            !read_memory(roster[i] + 0x450, &records, sizeof(records)) ||
            !read_memory(roster[i] + 0x5c0, &skills, sizeof(skills)) ||
            records.count < 1 || records.count > 32 || records.capacity < records.count ||
            skills.count < 1 || skills.count > 32 || skills.capacity < skills.count) continue;
        SkillRecord earned[32];
        uintptr_t instances[32];
        if (!read_memory(records.data, earned, records.count * sizeof(*earned)) ||
            !read_memory(skills.data, instances, skills.count * sizeof(*instances))) continue;
        for (int j = 0; j < skills.count; ++j) {
            uintptr_t definition = pointer_at(instances[j] + SKILL_DEFINITION);
            uint64_t id;
            if (!definition || !read_memory(definition + 0x30, &id, sizeof(id))) continue;
            for (int k = 0; k < records.count; ++k) {
                if (earned[k].id != id || earned[k].rank != 7) continue;
                Array buffs;
                GameName names[64];
                if (!read_memory(definition + 0x248 + 7 * sizeof(Array), &buffs, sizeof(buffs)) ||
                    buffs.count < 1 || buffs.count > 64 || buffs.capacity < buffs.count ||
                    !read_memory(buffs.data, names, buffs.count * sizeof(*names))) break;
                for (int n = 0; n < buffs.count; ++n)
                    if (daily_resource(names[n].number) == resource &&
                        rolls_daily_resource(survivor, (names[n].number - FIRST_DAILY) % 64) &&
                        !is_specialized(definition, instances, skills.count))
                        return (DailyAward){roster[i], names[n].number};
                break;
            }
        }
    }
    return (DailyAward){0};
}

bool has_daily_award(uintptr_t actor, uint32_t number)
{
    int resource = daily_resource(number);
    if (!actor || resource < 0) return false;
    DailyAward award = find_daily_award(actor, resource);
    return award.actor == actor && award.number == number;
}

static uint32_t find_daily_number(uintptr_t array_address)
{
    Array array;
    GameName names[64];
    if (!read_memory(array_address, &array, sizeof(array)) || array.count < 1 ||
        array.count > 64 || array.capacity < array.count ||
        !read_memory(array.data, names, array.count * sizeof(*names))) return 0;
    for (int i = 0; i < array.count; ++i)
        if (daily_resource(names[i].number) >= 0) return names[i].number;
    return 0;
}

static uint32_t mix(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352d;
    value ^= value >> 15;
    value *= 0x846ca68b;
    return value ^ (value >> 16);
}

static unsigned skill_roll_choice(uint32_t survivor, unsigned group, unsigned slot, uint32_t generation)
{
    unsigned count = group < PROFESSION_GROUPS ? 9 : 7;
    unsigned choices[9] = {0,1,2,3,4,5,6,7,8};
    uint32_t state = mix(survivor ^ ((group + 1u) * 0x9e3779b9u) ^ generation);
    for (unsigned i = 0; i <= slot; ++i) {
        state = mix(state + 0x9e3779b9u);
        unsigned random = i + state % (count - i);
        unsigned swap = choices[random];
        choices[random] = choices[i];
        choices[i] = swap;
    }
    unsigned effect = choices[slot];
    uint32_t strength = mix(state ^ survivor ^ 0x6d2b79f5u ^ generation);
    if (group >= PROFESSION_GROUPS || effect < 3) return effect * 3 + strength % 3;
    return 9 + (effect - 3) * 2 + strength % 2;
}

static unsigned capstone_roll(uint32_t survivor, unsigned group)
{
    return mix(survivor ^ ((group+1u)*0x85ebca6bu) ^ 0x27d4eb2fu) % 3u;
}

bool rolls_daily_resource(uint32_t survivor, unsigned group)
{
    return group < PROFESSION_GROUPS && capstone_roll(survivor, group) == 0;
}

unsigned earned_perk(uint32_t survivor, unsigned group, unsigned slot, uint32_t generation)
{
    if (group < PROFESSION_GROUPS && slot == 6) {
        unsigned outcome=capstone_roll(survivor, group);
        if (!outcome) return ROLL_POOL_SIZE;
        slot+=outcome-1;
    }
    return skill_roll_choice(survivor, group, slot, generation);
}

static uint64_t community_identity(uintptr_t actor)
{
    uintptr_t main_player = pointer_at(game + 0x470c690);
    uintptr_t controller = pointer_at(main_player + 0x30);
    uintptr_t community = pointer_at(controller + 0xb60);
    uintptr_t enclave = pointer_at(actor + 0xe28);
    uint64_t created = 0;
    // A community's creation date is carried across saves and map changes.
    if (enclave && community && enclave == pointer_at(community + 0x1170) &&
        pointer_at(pointer_at(actor + 0x360) + 0x110))
        read_memory(community + 0x1380, &created, sizeof(created));
    return created > UINT64_C(600000000000000000) && created < UINT64_C(4000000000000000000) ? created : 0;
}

uint32_t skill_roll_generation(uintptr_t actor, uint32_t survivor, unsigned group)
{
    if (!actor || group < BASE_SKILL_GROUP || group > LAST_SPECIALIZATION_GROUP ||
        retraining_context == TLS_OUT_OF_INDEXES) return 0;
    unsigned family = retraining_family(group);
    const PendingRetraining *pending = TlsGetValue(retraining_context);
    if (pending && pending->actor == actor && pending->family == family)
        return pending->generation;
    return retraining_generation(community_identity(actor), survivor, family);
}

bool suppress_base_rewards(unsigned group, uint32_t generation)
{
    return generation && group >= BASE_SKILL_GROUP && group < FIRST_SPECIALIZATION_GROUP;
}

static uint32_t rerolled_generation(uint32_t previous, uint32_t survivor, unsigned family)
{
    uint32_t random;
    if (BCryptGenRandom(NULL, (PUCHAR)&random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        random = mix(previous + survivor + 0x9e3779b9u);
    for (unsigned attempt = 0; attempt < 128; ++attempt, ++random) {
        if (!random || random == previous) continue;
        bool different = true;
        for (unsigned group = FIRST_SPECIALIZATION_GROUP; group <= LAST_SPECIALIZATION_GROUP; ++group)
            if (retraining_family(group) == family &&
                skill_roll_choice(survivor, group, 0, previous) == skill_roll_choice(survivor, group, 0, random)) {
                different = false;
                break;
            }
        if (different) return random;
    }
    return random && random != previous ? random : (previous == 1 ? 2 : 1);
}

static unsigned base_skill_family(uintptr_t skill)
{
    uintptr_t definition = pointer_at(skill + SKILL_DEFINITION);
    uint32_t id;
    char name[46];
    if (!definition || !read_memory(definition + 0x30, &id, sizeof(id)) || !rpg_game_name(id, name))
        return 4;
    static const char *const names[] = {"Cardio", "Wits", "Fighting", "Shooting"};
    for (unsigned i = 0; i < _countof(names); ++i)
        if (!_stricmp(name, names[i])) return i;
    return 4;
}

static bool __fastcall unlearn_specialization(uintptr_t actor, uintptr_t skill)
{
    unsigned family = base_skill_family(skill);
    uint64_t community = family < 4 ? community_identity(actor) : 0;
    uint32_t survivor;
    if (!community || !read_memory(actor + 0x368, &survivor, sizeof(survivor)) ||
        !survivor || survivor == UINT32_MAX || retraining_context == TLS_OUT_OF_INDEXES)
        return stock_unlearn(actor, skill);

    uint32_t previous = retraining_generation(community, survivor, family);
    PendingRetraining pending = {actor, family, rerolled_generation(previous, survivor, family)};
    void *outer = TlsGetValue(retraining_context);
    TlsSetValue(retraining_context, &pending);
    bool removed = stock_unlearn(actor, skill);
    bool saved = removed && record_retraining(community, survivor, family, pending.generation);
    TlsSetValue(retraining_context, outer);
    if (removed && !saved) {
        // Restore the legacy selection if the new rolls could not be persisted.
        refresh_personal(skill);
        refresh_community(skill);
    }
    return removed;
}

bool set_stock_tooltip(bool enabled)
{
    if (tooltip_context == TLS_OUT_OF_INDEXES) return false;
    bool previous = TlsGetValue(tooltip_context) != NULL;
    TlsSetValue(tooltip_context, enabled ? (void *)(uintptr_t)1 : NULL);
    return previous;
}

static void filter_rewards(GameNameArray *array)
{
    if (!array->names || array->count <= 0 || array->count > 4096) return;
    uintptr_t actor = (uintptr_t)TlsGetValue(roll_context);
    uint32_t survivor = 0;
    read_memory(actor + 0x368, &survivor, sizeof(survivor));
    bool stock_only = tooltip_context != TLS_OUT_OF_INDEXES && TlsGetValue(tooltip_context) != NULL;
    int kept = 0;
    unsigned last_group = REWARD_GROUPS;
    uint32_t generation = 0;
    for (int i = 0; i < array->count; ++i) {
        GameName name = array->names[i];
        if (daily_resource(name.number) >= 0 && (stock_only || !has_daily_award(actor, name.number))) continue;
        unsigned marker = name.number - FIRST_REWARD;
        unsigned group = marker >> 8;
        unsigned rank = (marker & 255u) >> 5;
        unsigned item = marker & 31u;
        if (group < REWARD_GROUPS && rank >= 1 && rank <= 7 && item < ROLL_POOL_SIZE) {
            if (stock_only) continue;
            if (group != last_group) {
                last_group = group;
                generation = skill_roll_generation(actor, survivor, group);
            }
            if (suppress_base_rewards(group, generation)) continue;
            bool selected = false;
            for (unsigned slot = 0; slot < rank; ++slot)
                selected |= earned_perk(survivor, group, slot, generation) == item;
            if (!selected) continue;
        }
        array->names[kept++] = name;
    }
    array->count = kept;
}

static GameNameArray *__fastcall personal_names(uintptr_t definition, GameNameArray *out, unsigned char rank)
{
    GameNameArray *names = stock_personal_names(definition, out, rank);
    filter_rewards(names);
    return names;
}

static GameNameArray *__fastcall community_names(uintptr_t definition, GameNameArray *out, unsigned char rank)
{
    GameNameArray *names = stock_community_names(definition, out, rank);
    filter_rewards(names);
    return names;
}

static void *set_survivor(uintptr_t skill)
{
    uintptr_t type = ((GameClass)(game + 0xa33310))(game + 0x31c94b8);
    uintptr_t actor = ((GetTypedOuter)(game + 0x11fad30))(skill, type);
    uint32_t id = actor ? *(uint32_t *)(actor + 0x368) : 0;
    void *previous = TlsGetValue(roll_context);
    if (id && id != UINT32_MAX) TlsSetValue(roll_context, (void *)actor);
    return previous;
}

static void __fastcall refresh_personal(uintptr_t skill)
{
    void *previous = set_survivor(skill);
    stock_refresh_personal(skill);
    TlsSetValue(roll_context, previous);
}

static void __fastcall refresh_community(uintptr_t skill)
{
    void *previous = set_survivor(skill);
    stock_refresh_community(skill);
    TlsSetValue(roll_context, previous);
}

static int __fastcall community_count(uintptr_t provider)
{
    uintptr_t skill = pointer_at(provider + 8);
    uintptr_t definition = pointer_at(skill + SKILL_DEFINITION);
    uint8_t cached_rank = 0;
    if (definition && read_memory(skill + 0x78, &cached_rank, sizeof(cached_rank)) && cached_rank == 7) {
        uint32_t daily = find_daily_number(definition + 0x248 + 7 * sizeof(Array));
        if (daily) {
            uintptr_t actor = pointer_at(skill + 0x20);
            bool awarded = has_daily_award(actor, daily);
            bool cached = find_daily_number(skill + 0x58) == daily;
            if (awarded != cached) refresh_community(skill);
        }
    }
    return stock_community_count(provider);
}

static void *__fastcall read_preview(ReadSkillBuffs original, uintptr_t skill, void *out, unsigned char rank)
{
    void *previous = set_survivor(skill);
    void *result = original(skill, out, rank);
    TlsSetValue(roll_context, previous);
    return result;
}

static void *__fastcall personal_preview(uintptr_t skill, void *out, unsigned char rank)
{
    return read_preview(stock_personal_preview, skill, out, rank);
}

static void *__fastcall community_preview(uintptr_t skill, void *out, unsigned char rank)
{
    return read_preview(stock_community_preview, skill, out, rank);
}

static void *__fastcall community_display(uintptr_t skill, void *out, unsigned char rank)
{
    return read_preview(stock_community_display, skill, out, rank);
}

void install_skill_rolls(uintptr_t image)
{
    static const uint8_t name_prologue[] = {
        0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x10, 0x48,0x89,0x74,0x24,0x18,
    };
    static const uint8_t refresh_prologue[] = {
        0x48,0x89,0x6c,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x57,0x48,0x83,0xec,0x30,
    };
    static const uint8_t preview_prologue[] = {
        0x48,0x89,0x5c,0x24,0x10, 0x48,0x89,0x7c,0x24,0x18, 0x4c,0x89,0x74,0x24,0x20,
    };
    static const uint8_t community_prologue[] = {
        0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x74,0x24,0x10, 0x57,0x48,0x83,0xec,0x40,
    };
    static const uint8_t count_prologue[] = {
        0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x59,0x08,0x48,0x8b,0xcb,
    };
    game = image;
    install_pocket_limit();
    roll_context = TlsAlloc();
    if (roll_context == TLS_OUT_OF_INDEXES) return;
    tooltip_context = TlsAlloc();
    stock_personal_names = install_start_hook((void *)(game + 0x1a9f70), name_prologue,
                                              sizeof(name_prologue), personal_names);
    stock_community_names = install_start_hook((void *)(game + 0x1aa050), name_prologue,
                                               sizeof(name_prologue), community_names);
    stock_refresh_personal = install_start_hook((void *)(game + 0x1a05f0), refresh_prologue,
                                                sizeof(refresh_prologue), refresh_personal);
    stock_refresh_community = install_start_hook((void *)(game + 0x1a06a0), refresh_prologue,
                                                 sizeof(refresh_prologue), refresh_community);
    stock_personal_preview = install_start_hook((void *)(game + 0x1a93f0), preview_prologue,
                                                sizeof(preview_prologue), personal_preview);
    stock_community_preview = install_start_hook((void *)(game + 0x1a94f0), community_prologue,
                                                 sizeof(community_prologue), community_preview);
    stock_community_display = install_start_hook((void *)(game + 0x1a9580), preview_prologue,
                                                 sizeof(preview_prologue), community_display);
    stock_community_count = install_start_hook((void *)(game + 0x1a7540), count_prologue,
                                               sizeof(count_prologue), community_count);
    static const uint8_t unlearn_prologue[] = {
        0x48,0x89,0x74,0x24,0x10, 0x57, 0x48,0x83,0xec,0x40, 0x48,0x8b,0xf9,
    };
    retraining_context = TlsAlloc();
    if (retraining_context != TLS_OUT_OF_INDEXES)
        stock_unlearn = install_start_hook((void *)(game + 0x1e6e10), unlearn_prologue,
                                          sizeof(unlearn_prologue), unlearn_specialization);
}
