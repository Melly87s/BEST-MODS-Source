#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include "RewardGroups.h"

enum {
    NAME_POOL = 0x4629dc8, NAME_ALIASES = 0x4629460,
    SKILL_DEFINITION = 0x80, SKILL_CAP = 0xa0, CHARACTER_ID = 0x368,
    EXPERIENCE_TABLE = 0x2c8, XP_REQUIREMENTS = 0x28,
    ADD_SKILL_BENEFITS = 0x488160, GET_SKILL_RECORD = 0x1ad120,
    CHARACTER_TRAITS = 0x5d8, TRAIT_RESOURCE = 0xd0, TRAIT_BUFFS = 0x68,
    TRAIT_DISPLAY_NAME = 0x20, TEXT_DISPLAY_STRING = 0x28,
};

typedef struct { uint64_t id; uint8_t rank; uint8_t padding[3]; float xp; uint64_t trait; } Record;
typedef struct { const wchar_t *text; int count, capacity; } GameString;
typedef struct { uintptr_t data; int count, capacity; } GameArray;
typedef struct { uint32_t name, number; uint8_t scope; uint8_t padding[7]; } TraitBuff;
typedef struct {
    const char *name;
    unsigned group;
    uint32_t daily_number;
    const wchar_t *daily_text;
    unsigned free_sprint_rank;
    const wchar_t *rolls[7][ROLL_POOL_SIZE];
    const wchar_t *ranges[ROLL_POOL_SIZE];
} RewardPreview;
#include "RewardPreviews.h"

typedef void (__fastcall *AppendSkillBenefits)(uintptr_t, const GameString *, uintptr_t);
typedef void (__fastcall *AddBenefitText)(uintptr_t, const GameString *, const GameString *, const GameString *);
typedef void (__fastcall *BuildSkillLines)(uintptr_t, uintptr_t, const GameString *, const Record *, uintptr_t);
typedef const Record *(__fastcall *GetSkillRecord)(uintptr_t);

static uintptr_t game;
static AppendSkillBenefits stock_append_benefits;
static BuildSkillLines stock_personal_lines, stock_community_lines;
_Static_assert(sizeof(Record) == 24, "Steam CharacterSkillRecord stride");

void install_skill_rolls(uintptr_t game);
void install_weapon_mastery(uintptr_t game);
unsigned earned_perk(uint32_t survivor, unsigned group, unsigned slot, uint32_t generation);
uint32_t skill_roll_generation(uintptr_t actor, uint32_t survivor, unsigned group);
bool suppress_base_rewards(unsigned group, uint32_t generation);
bool rolls_daily_resource(uint32_t survivor, unsigned group);
bool set_stock_tooltip(bool enabled);
bool has_daily_award(uintptr_t actor, uint32_t number);
bool daily_award_is_replaced(uintptr_t actor, uintptr_t definition);
void *install_start_hook(void *target, const uint8_t *prologue, size_t size, void *handler);

static bool copy(uintptr_t address, void *to, size_t size)
{
    return address >= 65536 && ReadProcessMemory(GetCurrentProcess(), (void *)address, to, size, NULL);
}

static uintptr_t pointer(uintptr_t address)
{
    uintptr_t value = 0;
    return copy(address, &value, sizeof(value)) ? value : 0;
}

bool rpg_game_name(uint32_t index, char out[46])
{
    if (index < 0x1000 && !copy(game + NAME_ALIASES + index * 4u, &index, sizeof(index))) return false;
    uintptr_t pool = pointer(game + NAME_POOL);
    return pool && index < INT32_MAX && copy(pool + index + 8, out, 46) && memchr(out, 0, 46);
}

static GameString text_argument(const wchar_t *text)
{
    int size = (int)wcslen(text) + 1;
    return (GameString){text, size, size};
}

static uintptr_t free_sprint_trait(uintptr_t owner)
{
    GameArray traits;
    uintptr_t instances[32];
    if (!copy(owner + CHARACTER_TRAITS, &traits, sizeof(traits)) ||
        traits.count <= 0 || (size_t)traits.count > _countof(instances) ||
        traits.capacity < traits.count ||
        !copy(traits.data, instances, traits.count * sizeof(*instances))) return 0;
    for (int i = 0; i < traits.count; ++i) {
        uintptr_t resource = pointer(instances[i] + TRAIT_RESOURCE);
        GameArray buffs;
        TraitBuff entries[32];
        if (!resource || !copy(resource + TRAIT_BUFFS, &buffs, sizeof(buffs)) ||
            buffs.count <= 0 || (size_t)buffs.count > _countof(entries) ||
            buffs.capacity < buffs.count ||
            !copy(buffs.data, entries, buffs.count * sizeof(*entries))) continue;
        for (int j = 0; j < buffs.count; ++j) {
            char key[46];
            if (!entries[j].number && rpg_game_name(entries[j].name, key) &&
                (!_stricmp(key, "hl_trait_sprintfree") ||
                 !_stricmp(key, "skill_cardio_marathon_perk2"))) return resource;
        }
    }
    return 0;
}

static void add_tooltip_html(uintptr_t screen, const GameString *skill_name, const wchar_t *html)
{
    GameString method = text_argument(L"ApiSkillsAddBenefit");
    GameString line = text_argument(html);
    ((AddBenefitText)(game + ADD_SKILL_BENEFITS))(screen, &method, skill_name, &line);
}

static const wchar_t *lithuanian_reward(const wchar_t *text, wchar_t *buffer, size_t capacity)
{
    static const struct { const wchar_t *en, *lt; } names[] = {
        {L"Chemistry XP Gain", L"chemijos patirties"},
        {L"Climb Stamina Cost", L"ištvermės sąnaudų lipant"},
        {L"Computers XP Gain", L"kompiuterijos patirties"},
        {L"Cooking XP Gain", L"maisto gaminimo patirties"},
        {L"Craftsmanship XP Gain", L"amatų patirties"},
        {L"Dodge Stamina Cost", L"ištvermės sąnaudų išsisukant"},
        {L"Enemy Sight Range", L"priešų matymo nuotolio"},
        {L"Fatigue Severity", L"nuovargio stiprumo"},
        {L"Finisher Stamina Cost", L"ištvermės sąnaudų pribaigiant"},
        {L"Fuel Efficiency", L"degalų taupumo"},
        {L"Gardening XP Gain", L"sodininkystės patirties"},
        {L"Grapple Stamina Cost", L"ištvermės sąnaudų sugriebiant"},
        {L"Gun Noise", L"šaunamojo ginklo triukšmo"},
        {L"Heavy Carrying Capacity", L"sunkios naštos ribos"},
        {L"Infection Resistance", L"atsparumo infekcijai"},
        {L"Injury Recovery Rate", L"žaizdų gijimo greičio"},
        {L"Light Carrying Capacity", L"lengvos naštos ribos"},
        {L"Max Health", L"didžiausios sveikatos"},
        {L"Max Stamina", L"didžiausios ištvermės"},
        {L"Mechanics XP Gain", L"mechanikos patirties"},
        {L"Medicine XP Gain", L"medicinos patirties"},
        {L"Melee Stamina Cost", L"ištvermės sąnaudų artimoje kovoje"},
        {L"Melee Weapon Durability", L"artimojo ginklo patvarumo"},
        {L"Ranged Weapon Durability", L"tolimojo ginklo patvarumo"},
        {L"Search Crash Chance", L"triukšmo tikimybės apieškant"},
        {L"Search Speed", L"apieškojimo greičio"},
        {L"Shooting XP Gain", L"šaudymo patirties"},
        {L"Sprint Stamina Cost", L"ištvermės sąnaudų sprintuojant"},
        {L"Stamina on Melee Kill", L"ištvermės nukovus artimoje kovoje"},
        {L"Trauma Recovery Rate", L"traumų gijimo greičio"},
        {L"Trauma Severity", L"traumų sunkumo"},
        {L"Utilities XP Gain", L"inžinerinių sistemų patirties"},
        {L"Vehicle Impact Resistance", L"transporto atsparumo smūgiams"},
        {L"Vehicle Noise Reduction", L"transporto triukšmo slopinimo"},
        {L"Enemy Detection Range", L"priešų aptikimo nuotolio"},
        {L"Ammo Cost", L"šaudmenų sąnaudų"},
        {L"Ammo Rucksack Yield", L"šaudmenų iš nešulio"},
        {L"Ammo Storage", L"šaudmenų saugyklos talpos"},
        {L"Facility Action Speed", L"patalpų veiksmų greičio"},
        {L"Facility Build Speed", L"patalpų statybos greičio"},
        {L"Facility Upgrade Speed", L"patalpų tobulinimo greičio"},
        {L"Food Consumed per Survivor", L"maisto sąnaudų vienam išgyvenusiajam"},
        {L"Food Cost", L"maisto sąnaudų"},
        {L"Food Production", L"maisto gamybos"},
        {L"Food Rucksack Yield", L"maisto iš nešulio"},
        {L"Food Storage", L"maisto saugyklos talpos"},
        {L"Fuel Cost", L"degalų sąnaudų"},
        {L"Fuel Storage", L"degalų saugyklos talpos"},
        {L"Garden Action Speed", L"daržo darbų greičio"},
        {L"Infirmary Action Speed", L"lazareto veiksmų greičio"},
        {L"Influence Gain", L"gaunamos įtakos"},
        {L"Kitchen Action Speed", L"virtuvės darbų greičio"},
        {L"Materials Cost", L"medžiagų sąnaudų"},
        {L"Materials Rucksack Yield", L"medžiagų iš nešulio"},
        {L"Materials Storage", L"medžiagų saugyklos talpos"},
        {L"Meds Cost", L"vaistų sąnaudų"},
        {L"Meds Rucksack Yield", L"vaistų iš nešulio"},
        {L"Meds Storage", L"vaistų saugyklos talpos"},
        {L"Parts Cost", L"dalių sąnaudų"},
        {L"Parts per Day", L"dalių per dieną"},
        {L"Radio Cooldown", L"laukimo tarp radijo iškvietimų"},
        {L"Radio Facility Action Speed", L"radijo patalpos veiksmų greičio"},
        {L"Salvage Yield", L"dalių išardant daiktus"},
        {L"Utility Action Speed", L"inžinerinių sistemų veiksmų greičio"},
        {L"Workshop Action Speed", L"dirbtuvių darbų greičio"},
        {L"Ammo per Day", L"šaudmenų per dieną"},
        {L"Food per Day", L"maisto per dieną"},
        {L"Fuel per Day", L"degalų per dieną"},
        {L"Materials per Day", L"medžiagų per dieną"},
        {L"Meds per Day", L"vaistų per dieną"},
    };
    if (!best_mods_is_lithuanian() || !text) return text;
    const wchar_t *value = text, *prefix = L"";
    static const wchar_t community[] = L"Community: ", stars[] = L"7 stars: ";
    if (!wcsncmp(value,community,_countof(community)-1)) {
        value += _countof(community)-1;
        prefix = L"Bendruomenė: ";
    } else if (!wcsncmp(value,stars,_countof(stars)-1)) {
        value += _countof(stars)-1;
        prefix = L"7 žvaigždės: ";
    }
    const wchar_t *label = wcschr(value,L' ');
    if (!label) return text;
    if (!wcsncmp(label,L" m ",3)) label += 2;
    for (size_t i=0;i<_countof(names);i++) {
        if (wcscmp(label+1,names[i].en)) continue;
        int written=swprintf(buffer,capacity,L"%ls%.*ls %ls",prefix,(int)(label-value),value,names[i].lt);
        return written>0 && (size_t)written<capacity ? buffer : text;
    }
    return text;
}

static void add_tooltip_line(uintptr_t screen, const GameString *skill_name,
                             const wchar_t *value, const wchar_t *range)
{
    // The stock benefit movie renders its strings through htmlText.
    wchar_t colored[256];
    int written = range
        ? swprintf(colored, _countof(colored),
                   L"<font color=\"#66B7FF\">%ls</font> <font color=\"#AAB1B8\">%ls</font>", value, range)
        : swprintf(colored, _countof(colored), L"<font color=\"#66B7FF\">%ls</font>", value);
    if (written < 0 || (size_t)written >= _countof(colored)) return;
    add_tooltip_html(screen, skill_name, colored);
}

static void add_trait_sprint_line(uintptr_t screen, const GameString *skill_name, uintptr_t resource)
{
    uintptr_t text_data = pointer(resource + TRAIT_DISPLAY_NAME);
    GameString display;
    wchar_t trait[72];
    const wchar_t *source = BM_TEXT(L"Character trait",L"Charakterio bruožas");
    if (copy(text_data + TEXT_DISPLAY_STRING, &display, sizeof(display)) &&
        display.count > 1 && (size_t)display.count <= _countof(trait) &&
        display.capacity >= display.count &&
        copy((uintptr_t)display.text, trait, display.count * sizeof(*trait)) &&
        trait[display.count - 1] == L'\0' && !wcspbrk(trait, L"<>&"))
        source = trait;
    wchar_t line[160];
    int length = swprintf(line, _countof(line),
                          BM_TEXT(L"<font color=\"#C799FF\">Free Sprint While Traveling Light (Trait: %ls)</font>",
                                  L"<font color=\"#C799FF\">Sprintas be ištvermės sąnaudų su lengva našta (bruožas: %ls)</font>"),
                          source);
    if (length > 0 && (size_t)length < _countof(line))
        add_tooltip_html(screen, skill_name, line);
}

static void __fastcall personal_lines(uintptr_t screen, uintptr_t context, const GameString *name,
                                      const Record *record, uintptr_t skill)
{
    bool previous = set_stock_tooltip(true);
    stock_personal_lines(screen, context, name, record, skill);
    set_stock_tooltip(previous);
}

static void __fastcall community_lines(uintptr_t screen, uintptr_t context, const GameString *name,
                                       const Record *record, uintptr_t skill)
{
    bool previous = set_stock_tooltip(true);
    stock_community_lines(screen, context, name, record, skill);
    set_stock_tooltip(previous);
}

static void __fastcall append_hover_progress(uintptr_t screen, const GameString *skill_name, uintptr_t skill)
{
    stock_append_benefits(screen, skill_name, skill);
    if (!skill || !skill_name || !skill_name->text || skill_name->count < 2) return;
    const Record *live_record = ((GetSkillRecord)(game + GET_SKILL_RECORD))(skill);
    Record record;
    uint8_t skill_cap;
    if (!copy((uintptr_t)live_record, &record, sizeof(record)) || record.rank > 7 ||
        !copy(skill + SKILL_CAP, &skill_cap, sizeof(skill_cap)) || skill_cap > 7) return;
    uintptr_t owner = pointer(skill + 0x20);
    uint32_t survivor;
    char name[46];
    if (!owner || !copy(owner + CHARACTER_ID, &survivor, sizeof(survivor)) ||
        !survivor || survivor == UINT32_MAX || !rpg_game_name((uint32_t)record.id, name)) return;

    const RewardPreview *table = NULL;
    for (size_t i = 0; i < _countof(reward_previews); ++i)
        if (_stricmp(name, reward_previews[i].name) == 0) {
            table = &reward_previews[i];
            break;
        }
    uintptr_t definition = pointer(skill + SKILL_DEFINITION);
    wchar_t line[160], reward[128];
    if (table) {
        uint32_t generation = skill_roll_generation(owner, survivor, table->group);
        if (suppress_base_rewards(table->group, generation)) return;
        if (table->free_sprint_rank && record.rank >= table->free_sprint_rank)
            add_tooltip_html(screen, skill_name,
                             BM_TEXT(L"<font color=\"#C799FF\">Free Sprint While Traveling Light</font>",
                                     L"<font color=\"#C799FF\">Sprintas be ištvermės sąnaudų su lengva našta</font>"));
        if (!_stricmp(name, "Cardio") || !_strnicmp(name, "Cardio_", 7)) {
            uintptr_t trait = free_sprint_trait(owner);
            if (trait) add_trait_sprint_line(screen, skill_name, trait);
        }
        add_tooltip_line(screen, skill_name, BM_TEXT(L"-----BEST MODS RPG Benefits-----",L"-----BEST MODS RPG premijos-----"), NULL);
        for (unsigned slot = 0; slot < record.rank; ++slot) {
            unsigned option = earned_perk(survivor, table->group, slot, generation);
            if (option < ROLL_POOL_SIZE)
                add_tooltip_line(screen, skill_name, lithuanian_reward(table->rolls[record.rank - 1][option],reward,_countof(reward)),
                                 table->ranges[option]);
        }
        if (record.rank == 7 && table->daily_number && rolls_daily_resource(survivor, table->group)) {
            const wchar_t *daily=lithuanian_reward(table->daily_text,reward,_countof(reward));
            if (has_daily_award(owner, table->daily_number))
                add_tooltip_line(screen, skill_name, daily, NULL);
            else {
                const wchar_t *status = daily_award_is_replaced(owner, definition)
                    ? BM_TEXT(L"Superseded by specialization",L"Pakeista specializacijos") : BM_TEXT(L"Inactive",L"Neaktyvu");
                swprintf(line, _countof(line), L"%ls (%ls)", daily, status);
                add_tooltip_line(screen, skill_name, line, NULL);
            }
        }
    }
    if (record.rank >= skill_cap || record.rank == 7) {
        if (skill_cap || record.rank)
            add_tooltip_line(screen, skill_name, BM_TEXT(L"&gt;&gt; MAX RANK &lt;&lt;",L"&gt;&gt; AUKŠČIAUSIAS RANGAS &lt;&lt;"), NULL);
        return;
    }
    if (table)
        add_tooltip_line(screen, skill_name, BM_TEXT(L"Next star: +1 random perk",L"Kita žvaigždė: +1 atsitiktinė premija"), NULL);
    uint32_t threshold;
    uintptr_t curve = pointer(definition + EXPERIENCE_TABLE);
    if (!curve || !isfinite(record.xp) || !copy(curve + XP_REQUIREMENTS + 4 * (record.rank + 1),
                                               &threshold, sizeof(threshold)) || !threshold) return;
    double current = fmax(0.0, record.xp);
    if (current >= threshold)
        swprintf(line, _countof(line), BM_TEXT(L"0 XP left (rank-up threshold met)",L"Liko 0 XP (rango slenkstis pasiektas)"));
    else
        swprintf(line, _countof(line), BM_TEXT(L"%.7g XP left (%.7g/%u)",L"Liko %.7g XP (%.7g/%u)"), threshold - current, current, threshold);
    add_tooltip_line(screen, skill_name, line, NULL);
}

static DWORD WINAPI load_optional_hud(void *unused)
{
    (void)unused;
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
    wchar_t *leaf = length && length < MAX_PATH ? wcsrchr(path, L'\\') : NULL;
    static const wchar_t filename[] = L"BEST MODS Better UI HUD Information.dll";
    if(leaf && (size_t)(leaf - path) + _countof(filename) < MAX_PATH) {
        wcscpy(leaf + 1, filename);
        LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
        const wchar_t *leaf = length && length < MAX_PATH ? wcsrchr(path, L'\\') : NULL;
        if (!leaf || _wcsicmp(leaf + 1, L"StateOfDecay2-Win64-Shipping.exe")) return TRUE;
        uintptr_t image = (uintptr_t)GetModuleHandleW(NULL);
        const IMAGE_DOS_HEADER *dos = (const void *)image;
        const IMAGE_NT_HEADERS64 *pe = (const void *)(image + dos->e_lfanew);
        if (pe->FileHeader.TimeDateStamp != 0x673c7aca || pe->OptionalHeader.SizeOfImage != 0x4bb1000)
            return TRUE;
        game = image;
        DisableThreadLibraryCalls(module);
        install_skill_rolls(game);
        static const uint8_t tooltip_prologue[] = {
            0x48,0x8b,0xc4,0x53,0x48,0x83,0xec,0x60,0x48,0x89,0x68,0x08,
        };
        static const uint8_t lines_prologue[] = {
            0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,
        };
        stock_personal_lines = install_start_hook((void *)(game + 0x6fb1c0),
            lines_prologue, sizeof(lines_prologue), personal_lines);
        stock_community_lines = install_start_hook((void *)(game + 0x6fb6c0),
            lines_prologue, sizeof(lines_prologue), community_lines);
        stock_append_benefits = install_start_hook((void *)(game + 0x6fad90),
            tooltip_prologue, sizeof(tooltip_prologue), append_hover_progress);
        install_weapon_mastery(game);
        HANDLE worker = CreateThread(NULL, 0, load_optional_hud, NULL, 0, NULL);
        if(worker) CloseHandle(worker);
    }
    return TRUE;
}
