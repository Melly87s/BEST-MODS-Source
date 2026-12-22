#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS Better UI HUD Information/HudLayout.h"
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <wchar.h>

typedef struct { const wchar_t *data; int count, capacity; } GameString;
typedef struct { float r, g, b, a; } Color;
typedef struct { float x, y; } Point;
typedef struct {
    Point body_ring, trunk;
    float radius, spacing, text_scale;
} VehicleHudLayout;
typedef struct { uintptr_t data; int count, capacity; } GameArray;
typedef struct { uintptr_t *slots; int count, capacity; } InventorySlots;
typedef struct { float engine, frame; } DamageAmounts;
typedef struct { float body, engine; } Condition;
typedef struct {
    uintptr_t vehicle;
    Condition previous;
    ULONGLONG body_hit_until, engine_hit_until;
} ConditionHistory;
typedef void (__fastcall *DrawHud)(uintptr_t);
typedef uintptr_t (__fastcall *GameObjectGetter)(uintptr_t);
typedef void (__fastcall *GameDrawText)(uintptr_t, const GameString *, const Color *,
                                        float, float, uintptr_t, float, bool);
typedef void (__fastcall *GameDrawLine)(uintptr_t, float, float, float, float, const Color *, float);

enum {
    LOCAL_PLAYER_RVA = 0x470c690,
    PLAYER_CONTROLLER_OFFSET = 0x30,
    CONTROLLER_HUD_OFFSET = 0x3f0,
    LOCAL_SURVIVOR_OFFSET = 0xb58,
    SURVIVOR_OCCUPANT_OFFSET = 0xbe0,
    OCCUPIED_VEHICLE_OFFSET = 0x1e0,
    OBJECT_CLASS_OFFSET = 0x10,
    OBJECT_OUTER_OFFSET = 0x20,
    HUD_OWNER_OFFSET = 0x360,
    HUD_CANVAS_OFFSET = 0x3a8,
    CANVAS_WIDTH_OFFSET = 0x40,
    CANVAS_HEIGHT_OFFSET = 0x44,
    DRAW_HUD_INDEX = 200,
    DRAW_HUD_RVA = 0x1d59d60,
    DRAW_TEXT_RVA = 0x1d5a690,
    DRAW_LINE_RVA = 0x1d59e30,
    GET_INVENTORY_COMPONENT_RVA = 0x4f70d0,
    COMPONENT_INVENTORY_OFFSET = 0xf8,
    INVENTORY_SLOTS_OFFSET = 0x200,
    VEHICLE_DAMAGE_OFFSET = 0x438,
    DAMAGE_LAYOUT_RVA = 0x85bae0,
    VEHICLE_DAMAGE_AMOUNTS_OFFSET = 0x150,
    LAYOUT_MAX_HEALTH_OFFSET = 0x30,
    ZONE_DAMAGE_OFFSET = 0x180,
    LAYOUT_ZONES_OFFSET = 0x108,
    LAYOUT_ZONE_BYTES = 0x40,
    ZONE_MAX_HEALTH_OFFSET = 0xc,
    RING_SEGMENTS = 32,
};

static uintptr_t game;
static INIT_ONCE wininet_once = INIT_ONCE_STATIC_INIT;
static HMODULE system_wininet;
static Point ring_points[RING_SEGMENTS + 1];
static ConditionHistory condition_history;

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

static uintptr_t occupied_vehicle(uintptr_t survivor)
{
    // The main menu can expose a sentinel instead of a survivor pointer.
    if (!readable(survivor, SURVIVOR_OCCUPANT_OFFSET + sizeof(uintptr_t))) return 0;
    uintptr_t occupant = pointer_at(survivor + SURVIVOR_OCCUPANT_OFFSET);
    if (!readable(occupant, OCCUPIED_VEHICLE_OFFSET + sizeof(uintptr_t)) ||
        pointer_at(occupant + OBJECT_OUTER_OFFSET) != survivor) return 0;
    uintptr_t vehicle = pointer_at(occupant + OCCUPIED_VEHICLE_OFFSET);
    if (!readable(vehicle, VEHICLE_DAMAGE_OFFSET + sizeof(uintptr_t)) ||
        !readable(pointer_at(vehicle + OBJECT_CLASS_OFFSET), sizeof(uintptr_t))) return 0;
    return vehicle;
}

static int used_slots(const InventorySlots *inventory)
{
    if (inventory->count < 1 || inventory->count > 4096 || inventory->capacity < inventory->count ||
        !readable((uintptr_t)inventory->slots, sizeof(uintptr_t) * (size_t)inventory->count)) return -1;
    int used = 0;
    for (int slot = 0; slot < inventory->count; ++slot) {
        used += inventory->slots[slot] != 0;
    }
    return used;
}

static VehicleHudLayout vehicle_hud_layout(int width, int height)
{
    float gauge_scale = fminf((float)height, width * .85f)*bm_hud_zoom(BM_HUD_VEHICLE);
    float radius = gauge_scale * .0105f;
    float spacing = radius * 2.6f;
    float x = width * .018f;
    float y = height * .0255f;
    // Leave the entire stock vehicle title and the rows below it free.
    return (VehicleHudLayout){
        {x + radius * 1.1f, y},
        {x + spacing * 2.f, y - gauge_scale * .0105f},
        radius, spacing, gauge_scale / 850.f
    };
}

static float unit_ratio(float value)
{
    return fminf(fmaxf(value, 0.f), 1.f);
}

static float health_from_damage(float damage, float maximum)
{
    if (!isfinite(damage) || !isfinite(maximum) || maximum <= 0.f) return NAN;
    return unit_ratio(1.f - damage / maximum);
}

static float panel_health(uintptr_t layout, uintptr_t damage)
{
    if (!readable(layout + LAYOUT_ZONES_OFFSET, sizeof(GameArray)) ||
        !readable(damage + ZONE_DAMAGE_OFFSET, sizeof(GameArray))) return 1.f;
    const GameArray layout_zones = *(const GameArray *)(layout + LAYOUT_ZONES_OFFSET);
    const GameArray zone_damage = *(const GameArray *)(damage + ZONE_DAMAGE_OFFSET);
    int count = layout_zones.count;
    if (count <= 0 || count > 64 || zone_damage.count != count ||
        layout_zones.capacity < count || zone_damage.capacity < count ||
        !readable(layout_zones.data, (size_t)count * LAYOUT_ZONE_BYTES) ||
        !readable(zone_damage.data, (size_t)count * sizeof(float))) return 1.f;
    float total = 0.f, intact = 0.f;
    for (int i = 0; i < count; ++i) {
        float limit = *(const float *)(layout_zones.data + i * LAYOUT_ZONE_BYTES + ZONE_MAX_HEALTH_OFFSET);
        float wear = ((const float *)zone_damage.data)[i];
        if (!isfinite(limit) || limit <= 0.f || !isfinite(wear)) continue;
        total += limit;
        intact += limit * unit_ratio(1.f - wear / limit);
    }
    return total > 0.f ? unit_ratio(intact / total) : 1.f;
}

static Condition read_condition(uintptr_t vehicle, uintptr_t damage)
{
    uintptr_t layout = ((GameObjectGetter)(game + DAMAGE_LAYOUT_RVA))(vehicle);
    if (!readable(damage + VEHICLE_DAMAGE_AMOUNTS_OFFSET, sizeof(DamageAmounts)) ||
        !readable(layout + LAYOUT_MAX_HEALTH_OFFSET, sizeof(DamageAmounts))) return (Condition){NAN, NAN};
    // These fields are updated by the game's damage setters, including during driving.
    const DamageAmounts wear = *(const DamageAmounts *)(damage + VEHICLE_DAMAGE_AMOUNTS_OFFSET);
    const DamageAmounts limits = *(const DamageAmounts *)(layout + LAYOUT_MAX_HEALTH_OFFSET);
    return (Condition){health_from_damage(wear.frame, limits.frame) * panel_health(layout, damage),
                       health_from_damage(wear.engine, limits.engine)};
}

static void record_condition(ConditionHistory *history, uintptr_t vehicle, Condition current, ULONGLONG now)
{
    if (history->vehicle != vehicle) {
        *history = (ConditionHistory){vehicle, current, 0, 0};
        return;
    }
    if (current.body + .00001f < history->previous.body) history->body_hit_until = now + 900;
    if (current.engine + .00001f < history->previous.engine) history->engine_hit_until = now + 900;
    history->previous = current;
}

static float hit_glow(ULONGLONG until, ULONGLONG now)
{
    return until > now ? (float)(until - now) / 900.f : 0.f;
}

static Color condition_color(float remaining)
{
    if (remaining < .15f) return (Color){.90f, .12f, .06f, 1.f};
    if (remaining < .30f) return (Color){.97f, .73f, .09f, 1.f};
    return (Color){.26f, .76f, .20f, 1.f};
}

static void draw_ring_segment(uintptr_t hud, GameDrawLine line, Point center, float radius,
                              Point from, Point to, const Color *color)
{
    line(hud, center.x + from.x * radius, center.y + from.y * radius,
         center.x + to.x * radius, center.y + to.y * radius, color, radius * .19f);
}

static void draw_condition_ring(uintptr_t hud, Point center, float radius, float remaining, float glow,
                                const float icon[][4], unsigned icon_lines)
{
    if (!isfinite(remaining)) return;
    remaining = unit_ratio(remaining);
    const Color track = {.09f + .64f * glow, .10f + .26f * glow, .09f, .95f};
    const Color fill = condition_color(remaining);
    const Color ivory = {.94f, .90f - .39f * glow, .76f - .58f * glow, 1.f};
    GameDrawLine line = (GameDrawLine)(game + DRAW_LINE_RVA);
    float filled = remaining * RING_SEGMENTS;
    for (int i = 0; i < RING_SEGMENTS; ++i) {
        Point from = ring_points[i], to = ring_points[i + 1];
        if (filled > i && filled < i + 1) {
            float angle = remaining * 6.28318530718f;
            Point split = {sinf(angle), -cosf(angle)};
            draw_ring_segment(hud, line, center, radius, from, split, &fill);
            draw_ring_segment(hud, line, center, radius, split, to, &track);
        } else {
            draw_ring_segment(hud, line, center, radius, from, to, filled >= i + 1 ? &fill : &track);
        }
    }
    for (unsigned i = 0; i < icon_lines; ++i) {
        line(hud, center.x + icon[i][0] * radius, center.y + icon[i][1] * radius,
             center.x + icon[i][2] * radius, center.y + icon[i][3] * radius, &ivory, radius * .12f);
    }
}

static void draw_condition(uintptr_t hud, uintptr_t vehicle, Point center, float radius, float spacing)
{
    static const float car[][4] = {
        {-.62f,.22f,-.62f,-.04f}, {-.62f,-.04f,-.33f,-.1f}, {-.33f,-.1f,-.17f,-.38f},
        {-.17f,-.38f,.24f,-.38f}, {.24f,-.38f,.47f,-.1f}, {.47f,-.1f,.62f,-.04f},
        {.62f,-.04f,.62f,.22f}, {.62f,.22f,-.62f,.22f},
        {-.38f,.22f,-.38f,.4f}, {.38f,.22f,.38f,.4f},
    };
    static const float engine[][4] = {
        {-.52f,-.21f,-.17f,-.21f}, {-.17f,-.21f,-.17f,-.38f}, {-.17f,-.38f,.23f,-.38f},
        {.23f,-.38f,.23f,-.21f}, {.23f,-.21f,.49f,-.21f}, {.49f,-.21f,.49f,.36f},
        {.49f,.36f,-.11f,.36f}, {-.11f,.36f,-.52f,.14f}, {-.52f,.14f,-.52f,-.21f},
        {-.66f,-.14f,-.66f,.23f}, {-.66f,.04f,-.52f,.04f}, {.49f,.08f,.65f,.08f},
    };
    uintptr_t damage = pointer_at(vehicle + VEHICLE_DAMAGE_OFFSET);
    if (!damage || pointer_at(damage + OBJECT_OUTER_OFFSET) != vehicle) return;
    Condition current = read_condition(vehicle, damage);
    ULONGLONG now = GetTickCount64();
    record_condition(&condition_history, vehicle, current, now);
    draw_condition_ring(hud, center, radius, current.body, hit_glow(condition_history.body_hit_until, now),
                        car, _countof(car));
    center.x += spacing;
    draw_condition_ring(hud, center, radius, current.engine, hit_glow(condition_history.engine_hit_until, now),
                        engine, _countof(engine));
}

static void __fastcall draw_trunk_hud(uintptr_t hud)
{
    ((DrawHud)(game + DRAW_HUD_RVA))(hud);

    uintptr_t pc = local_controller();
    if (!pc || pointer_at(hud + HUD_OWNER_OFFSET) != pc) return;
    uintptr_t vehicle = occupied_vehicle(pointer_at(pc + LOCAL_SURVIVOR_OFFSET));
    if (!vehicle) {
        condition_history.vehicle = 0;
        return;
    }
    uintptr_t canvas = pointer_at(hud + HUD_CANVAS_OFFSET);
    if (!readable(canvas + CANVAS_WIDTH_OFFSET, 2 * sizeof(int))) return;
    int width = *(const int *)(canvas + CANVAS_WIDTH_OFFSET);
    int height = *(const int *)(canvas + CANVAS_HEIGHT_OFFSET);
    if (width < 320 || height < 240) return;
    if (bm_hud_hidden()) {
        condition_history.vehicle = 0;
        return;
    }
    VehicleHudLayout layout = vehicle_hud_layout(width, height);
    float left=layout.body_ring.x-layout.radius,top=layout.body_ring.y-layout.radius;
    float moved_left=left,moved_top=top;
    bm_hud_place(BM_HUD_VEHICLE,width,height,layout.trunk.x-left+115.f*layout.text_scale,
        fmaxf(2.f*layout.radius,layout.trunk.y-top+22.f*layout.text_scale),&moved_left,&moved_top);
    layout.body_ring.x+=moved_left-left;
    layout.body_ring.y+=moved_top-top;
    layout.trunk.x+=moved_left-left;
    layout.trunk.y+=moved_top-top;
    draw_condition(hud, vehicle, layout.body_ring, layout.radius, layout.spacing);

    uintptr_t component = ((GameObjectGetter)(game + GET_INVENTORY_COMPONENT_RVA))(vehicle);
    uintptr_t inventory = pointer_at(component + COMPONENT_INVENTORY_OFFSET);
    uintptr_t slots = inventory + INVENTORY_SLOTS_OFFSET;
    if (!readable(slots, sizeof(InventorySlots))) return;
    InventorySlots snapshot = *(const InventorySlots *)slots;
    int used = used_slots(&snapshot);
    if (used < 0) return;

    wchar_t label[48];
    int length = swprintf(label, _countof(label), BM_TEXT(L"TRUNK %d/%d",L"BAGAŽINĖ %d/%d"), used, snapshot.count);
    if (length < 0) return;
    GameString text = {label, length + 1, length + 1};
    float x = layout.trunk.x, y = layout.trunk.y;
    const Color shadow = {.015f, .015f, .015f, .95f};
    const Color ink = {.88f, .94f, .79f, 1.f};
    GameDrawText draw = (GameDrawText)(game + DRAW_TEXT_RVA);
    draw(hud, &text, &shadow, x + 2.f, y + 2.f, 0, layout.text_scale, false);
    draw(hud, &text, &ink, x + .65f * layout.text_scale, y, 0, layout.text_scale, false);
    draw(hud, &text, &ink, x, y, 0, layout.text_scale, false);
}

static DWORD WINAPI install_hud(void *unused)
{
    (void)unused;
    game = (uintptr_t)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (const void *)game;
    const IMAGE_NT_HEADERS64 *nt = (const void *)(game + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != 0x673c7aca || nt->OptionalHeader.SizeOfImage != 0x4bb1000) {
        return 0;
    }
    for (int i = 0; i <= RING_SEGMENTS; ++i) {
        float angle = i * (6.28318530718f / RING_SEGMENTS);
        ring_points[i] = (Point){sinf(angle), -cosf(angle)};
    }

    for (;;) {
        uintptr_t hud = pointer_at(local_controller() + CONTROLLER_HUD_OFFSET);
        uintptr_t table = pointer_at(hud);
        uintptr_t slot = table + DRAW_HUD_INDEX * sizeof(void *);
        void *stock = (void *)(game + DRAW_HUD_RVA);
        DWORD protection;
        // Keep the ProcessEvent slot used by the clock and reticle intact.
        if (pointer_at(slot) == (uintptr_t)stock &&
            VirtualProtect((void *)slot, sizeof(void *), PAGE_READWRITE, &protection)) {
            InterlockedCompareExchangePointer((void *volatile *)slot, (void *)draw_trunk_hud, stock);
            VirtualProtect((void *)slot, sizeof(void *), protection, &protection);
        }
        Sleep(500);
    }
}

static BOOL CALLBACK load_system_wininet(PINIT_ONCE once, PVOID parameter, PVOID *context)
{
    (void)once;
    (void)parameter;
    (void)context;
    wchar_t path[MAX_PATH];
    const wchar_t file[] = L"\\wininet.dll";
    UINT size = GetSystemDirectoryW(path, MAX_PATH);
    if (size && size + _countof(file) <= MAX_PATH) {
        wcscpy(path + size, file);
        system_wininet = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    return TRUE;
}

FARPROC resolve_wininet_export(const char *name)
{
    InitOnceExecuteOnce(&wininet_once, load_system_wininet, NULL, NULL);
    return system_wininet ? GetProcAddress(system_wininet, name) : NULL;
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
            HANDLE thread = CreateThread(NULL, 0, install_hud, NULL, 0, NULL);
            if (thread) CloseHandle(thread);
        }
    }
    return TRUE;
}
