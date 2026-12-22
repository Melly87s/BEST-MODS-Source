#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS Better UI HUD Information/HudLayout.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "Reticle.h"

typedef struct { float x, y, z; } Vector;
typedef struct { void *data; int32_t count, capacity; } Array;
typedef void (*Event)(uintptr_t, uintptr_t, void *);
typedef uintptr_t (*ActiveItem)(uintptr_t);
typedef float (*SpreadPixels)(uintptr_t, uintptr_t, uintptr_t, float);
typedef uintptr_t (*StaticClass)(void);

typedef struct {
    uintptr_t table;
    uintptr_t draw;
    uint32_t draw_name_index;
    uintptr_t draw_line;
    Event previous;
} HudBinding;

typedef struct { uintptr_t hud, draw_line; } DrawContext;

typedef struct {
    uintptr_t function;
    unsigned world, start, end, filter, ignore, out_hit, result, distance, actor, component, radius;
    unsigned hit_size, impact_point;
    bool ready;
} TraceBinding;

typedef struct { float distance; uintptr_t actor; Vector point; bool has_point; } TraceHit;
typedef enum { TRACE_VISIBLE, TRACE_CHARACTER, TRACE_MESH } TraceKind;

enum {
    item_resource_offset = 0x138,
    resource_weapon_type_offset = 0x2c1,
    effective_projectile_count_offset = 0x15c,
    effective_range_offset = 0x278,
    effective_projectile_name_offset = 0x328
};

typedef struct {
    uintptr_t pawn_class, camera_class;
    uintptr_t aiming, location, rotation, fov, pawn_location;
    uintptr_t projection;
    unsigned project_world, project_screen, project_relative, project_result;
    uintptr_t system_default;
    TraceBinding visibility_trace, character_trace, nearby_trace, bullet_trace;
} GameFunctions;

static uintptr_t game;
static HudBinding bindings[8];
static volatile LONG binding_count;
static GameFunctions calls;
static INIT_ONCE winhttp_once = INIT_ONCE_STATIC_INIT;
static HMODULE real_winhttp;
static wchar_t log_file[MAX_PATH];

static bool readable(uintptr_t address, size_t length)
{
    MEMORY_BASIC_INFORMATION page;
    return address >= 65536 && VirtualQuery((void *)address, &page, sizeof(page)) &&
        page.State == MEM_COMMIT && !(page.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
        address + length >= address &&
        address + length <= (uintptr_t)page.BaseAddress + page.RegionSize;
}

static uintptr_t ptr(uintptr_t address)
{
    return readable(address, sizeof(uintptr_t)) ? *(uintptr_t *)address : 0;
}

static unsigned byte(uintptr_t address)
{
    return readable(address, 1) ? *(unsigned char *)address : 0;
}

static float scalar(uintptr_t address)
{
    return readable(address, sizeof(float)) ? *(float *)address : NAN;
}

static bool finite_vector(Vector v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static float distance_between(Vector from, Vector to)
{
    Vector delta = {to.x - from.x, to.y - from.y, to.z - from.z};
    return sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
}

static const char *name_at(uintptr_t slot, size_t limit)
{
    if (!readable(slot, sizeof(int32_t))) return "";
    int32_t index = *(int32_t *)slot;
    if (index >= 0 && index < 0x1000) {
        index = *(int32_t *)(game + 0x4629460 + (size_t)index * 4);
    }
    uintptr_t entry = ptr(game + 0x4629dc8) + (uint32_t)index + 8;
    return index >= 0 && readable(entry, limit) && memchr((const char *)entry, 0, limit)
        ? (const char *)entry : "";
}

static const char *name_of(uintptr_t object)
{
    return name_at(object + 0x18, 128);
}

static uintptr_t member(uintptr_t type, const char *name)
{
    for (int parents = 0; type && parents < 32; ++parents, type = ptr(type + 0x30)) {
        uintptr_t field = ptr(type + 0x38);
        for (int fields = 0; field && fields < 2048; ++fields, field = ptr(field + 0x28)) {
            if (strcmp(name_of(field), name) == 0) return field;
        }
    }
    return 0;
}

static unsigned offset(uintptr_t field)
{
    return readable(field + 0x50, sizeof(unsigned)) ? *(unsigned *)(field + 0x50) : UINT_MAX;
}

static int32_t integer(uintptr_t address, int32_t fallback)
{
    return readable(address, sizeof(int32_t)) ? *(int32_t *)address : fallback;
}

static void call(uintptr_t object, uintptr_t function, void *params)
{
    ((Event)(game + 0x11ff660))(object, function, params);
}

static void status(const char *message)
{
    FILE *file = _wfopen(log_file, L"a");
    if (file) {
        fprintf(file, "%s\n", message);
        fclose(file);
    }
}

static void hud_line(void *opaque, ReticlePoint from, ReticlePoint to,
                     ReticleColor color, float thickness)
{
    const DrawContext *context = opaque;
    struct { ReticlePoint from, to; ReticleColor color; float thickness; } params = {
        from, to, color, thickness
    };
    call(context->hud, context->draw_line, &params);
}

static TraceBinding trace_binding(uintptr_t type, const char *function,
                                  const char *filter, bool multi)
{
    TraceBinding trace = {0};
    trace.function = member(type, function);
    uintptr_t hit = member(trace.function, multi ? "OutHits" : "OutHit");
    uintptr_t element = multi ? ptr(hit + 0x78) : hit;
    uintptr_t hit_type = ptr(element + 0x78);
    trace.world = offset(member(trace.function, "WorldContextObject"));
    trace.start = offset(member(trace.function, "Start"));
    trace.end = offset(member(trace.function, "End"));
    trace.filter = offset(member(trace.function, filter));
    trace.ignore = offset(member(trace.function, "ActorsToIgnore"));
    trace.out_hit = offset(hit);
    trace.result = offset(member(trace.function, "ReturnValue"));
    trace.distance = offset(member(hit_type, "Distance"));
    trace.actor = offset(member(hit_type, "Actor"));
    trace.component = offset(member(hit_type, "Component"));
    trace.impact_point = offset(member(hit_type, "ImpactPoint"));
    trace.hit_size = (unsigned)integer(element + 0x34, 0);
    trace.radius = offset(member(trace.function, "Radius"));
    trace.ready = calls.system_default && trace.function &&
        trace.world < 384 && trace.start < 384 && trace.end < 384 &&
        trace.filter < 384 && trace.ignore < 384 && trace.out_hit < 384 &&
        trace.result < 384 && trace.hit_size > 32 && trace.hit_size <= 256 &&
        trace.out_hit + (multi ? sizeof(Array) : trace.hit_size) <= 512 &&
        trace.distance + sizeof(float) <= trace.hit_size &&
        trace.actor <= trace.hit_size - sizeof(uintptr_t);
    return trace;
}

static void bind_trace(void)
{
    uintptr_t type = ((StaticClass)(game + 0x2231f40))();
    calls.system_default = ptr(type + 0x100);
    calls.visibility_trace = trace_binding(type, "LineTraceSingle_NEW", "TraceChannel", false);
    calls.character_trace = trace_binding(type, "LineTraceSingleForObjects", "ObjectTypes", false);
    calls.nearby_trace = trace_binding(type, "SphereTraceSingleForObjects", "ObjectTypes", false);
    calls.bullet_trace = trace_binding(type, "LineTraceMulti_NEW", "TraceChannel", true);
    calls.nearby_trace.ready = calls.nearby_trace.ready && calls.nearby_trace.radius < 384;
}

static TraceHit read_hit(const TraceBinding *trace, const unsigned char *result,
                         float limit)
{
    TraceHit hit = {0};
    memcpy(&hit.distance, result + trace->distance, sizeof(hit.distance));
    if (!isfinite(hit.distance) || hit.distance <= 0 || hit.distance > limit) {
        return (TraceHit){0};
    }
    typedef uintptr_t (*ResolveWeak)(const void *);
    ResolveWeak resolve = (ResolveWeak)(game + 0x120f140);
    hit.actor = resolve(result + trace->actor);
    if (!hit.actor && trace->component <= trace->hit_size - sizeof(uintptr_t)) {
        uintptr_t component = resolve(result + trace->component);
        hit.actor = ptr(component + 0x20);
    }
    if (hit.actor && trace->impact_point <= trace->hit_size - sizeof(Vector)) {
        memcpy(&hit.point, result + trace->impact_point, sizeof(hit.point));
        hit.has_point = finite_vector(hit.point);
    }
    return hit;
}

static TraceHit trace_hit(const TraceBinding *trace, uintptr_t pawn, Vector origin,
                          Vector direction, float query_range, TraceKind kind)
{
    TraceHit hit = {0};
    if (!trace->ready) return hit;
    Vector end = {
        origin.x + direction.x * query_range,
        origin.y + direction.y * query_range,
        origin.z + direction.z * query_range
    };
    Array ignore = {&pawn, 1, 1};
    _Alignas(16) unsigned char params[512] = {0};
    memcpy(params + trace->world, &pawn, sizeof(pawn));
    memcpy(params + trace->start, &origin, sizeof(origin));
    memcpy(params + trace->end, &end, sizeof(end));
    memcpy(params + trace->ignore, &ignore, sizeof(ignore));
    // The stock object query table orders Pawn, PawnPhysics and DownPawn at
    // these indices. Visibility can pass through both pawn capsules and meshes.
    unsigned char pawn_types[] = {2, 7, 11};
    if (kind != TRACE_VISIBLE) {
        Array types = {pawn_types, _countof(pawn_types), _countof(pawn_types)};
        if (kind == TRACE_MESH) types = (Array){&pawn_types[1], 1, 1};
        memcpy(params + trace->filter, &types, sizeof(types));
    }
    if (trace->radius < 384) {
        const float selection_radius = 24.f;
        memcpy(params + trace->radius, &selection_radius, sizeof(selection_radius));
    }
    call(calls.system_default, trace->function, params);
    if (!params[trace->result]) return hit;
    return read_hit(trace, params + trace->out_hit, query_range);
}

static bool is_character(uintptr_t actor)
{
    uintptr_t type = ptr(actor + 0x10);
    static uintptr_t previous_type;
    static bool previous_result;
    if (type == previous_type) return previous_result;
    previous_type = type;
    previous_result = false;
    for (int parents = 0; type && parents < 32; ++parents, type = ptr(type + 0x30)) {
        const char *name = name_of(type);
        if (strcmp(name, "Character") == 0 || strcmp(name, "Pawn") == 0) {
            previous_result = true;
            break;
        }
    }
    return previous_result;
}

static TraceHit bullet_target(uintptr_t pawn, Vector from, Vector direction, float limit)
{
    const TraceBinding *trace = &calls.bullet_trace;
    TraceHit target = {0};
    if (!trace->ready || !(limit > 0)) return target;
    Vector end = {
        from.x + direction.x * limit, from.y + direction.y * limit, from.z + direction.z * limit
    };
    Array ignore = {&pawn, 1, 1};
    _Alignas(16) unsigned char params[512] = {0};
    memcpy(params + trace->world, &pawn, sizeof(pawn));
    memcpy(params + trace->start, &from, sizeof(from));
    memcpy(params + trace->end, &end, sizeof(end));
    memcpy(params + trace->ignore, &ignore, sizeof(ignore));
    // The installed collision profile maps TraceTypeQuery4 to BulletImpact.
    // Character meshes overlap this channel. Read the results even when the
    // engine returns false because the trace encountered no blocking surface.
    params[trace->filter] = 3;
    call(calls.system_default, trace->function, params);
    Array hits;
    memcpy(&hits, params + trace->out_hit, sizeof(hits));
    if (hits.data) {
        if (hits.count > 0 && hits.count <= hits.capacity && hits.count <= 1024) {
            const unsigned char *element = hits.data;
            for (int32_t i = 0; i < hits.count; ++i, element += trace->hit_size) {
                TraceHit hit = read_hit(trace, element, limit);
                if (hit.distance > 0 && is_character(hit.actor)) {
                    target = hit;
                    break;
                }
            }
        }
        // FHitResult contains value fields, names and weak pointers.
        typedef void (*GameFree)(void *);
        ((GameFree)(game + 0x10ab810))(hits.data);
    }
    return target;
}

static ReticleStyle weapon_style(uintptr_t item_default, uintptr_t stats)
{
    unsigned type = byte(item_default + item_resource_offset + resource_weapon_type_offset);
    if (type == 6 || type == 7) return RETICLE_SHOTGUN;
    if (type == 9) return RETICLE_CROSSBOW;
    // The resolved stats also identify modded weapons that fire several pellets.
    int32_t projectiles = integer(stats + effective_projectile_count_offset, 0);
    if (projectiles > 1 && projectiles <= 128) return RETICLE_SHOTGUN;
    return RETICLE_DOT;
}

typedef struct { float speed, gravity_scale, gravity_delay; } BoltSettings;

static bool bolt_unavailable(const char *message)
{
    static const char *last;
    if (last != message) {
        last = message;
        status(message);
    }
    return false;
}

static bool bolt_settings(uintptr_t stats, BoltSettings *bolt)
{
    const char *projectile = name_at(stats + effective_projectile_name_offset, 256);
    // Stock speed, gravity scale and gravity delay from the game's bolt settings
    // assets. Select via the equipped weapon's resolved projectile, not its name.
    static const struct { const char *path; BoltSettings settings; } profiles[] = {
        {"/lightbolts/",  {12000.f, .30f, .05f}},
        {"/mediumbolts/", {12000.f, .20f, .20f}},
        {"/heavybolts/",  {17000.f, .10f, .40f}}
    };
    for (unsigned i = 0; i < _countof(profiles); ++i) {
        if (strstr(projectile, profiles[i].path)) {
            *bolt = profiles[i].settings;
            return true;
        }
    }
    return bolt_unavailable("Bolt: the active projectile does not use a known stock bolt profile.");
}

static Vector bolt_point(const BoltSettings *bolt, Vector origin, Vector direction,
                         float distance)
{
    float fall_time = fmaxf(0, distance / bolt->speed - bolt->gravity_delay);
    return (Vector){
        origin.x + direction.x * distance,
        origin.y + direction.y * distance,
        origin.z + direction.z * distance -
            .5f * 980.f * bolt->gravity_scale * fall_time * fall_time
    };
}

static bool project_bolt(uintptr_t pc, const BoltSettings *bolt, Vector origin,
                         Vector direction, float distance, ReticlePoint *point)
{
    Vector predicted = bolt_point(bolt, origin, direction, distance);
    _Alignas(16) unsigned char params[64] = {0};
    memcpy(params + calls.project_world, &predicted, sizeof(predicted));
    if (calls.project_relative < sizeof(params)) params[calls.project_relative] = 1;
    call(pc, calls.projection, params);
    if (!params[calls.project_result]) return false;
    memcpy(point, params + calls.project_screen, sizeof(*point));
    return isfinite(point->x) && isfinite(point->y);
}

static unsigned estimate_bolt_marks(uintptr_t pc, const BoltSettings *bolt,
                                    Vector origin, Vector direction, float distance,
                                    const ReticleState *state, int width, int height,
                                    ReticleBoltMark marks[RETICLE_BOLT_MARKS],
                                    unsigned *active)
{
    if (!calls.projection) {
        bolt_unavailable("Bolt: world-to-screen projection was not found.");
        return 0;
    }
    const float range = state->effective_range;
    *active = reticle_bolt_mark_index(distance, range);
    for (unsigned i = 0; i < RETICLE_BOLT_MARKS; ++i) {
        float sample_distance = range * ((i + .5f) / RETICLE_BOLT_MARKS);
        if (i == *active && distance > 0) {
            sample_distance = fminf(distance, range);
        }
        ReticlePoint point;
        if (!project_bolt(pc, bolt, origin, direction, sample_distance, &point)) return 0;
        marks[i] = (ReticleBoltMark){point, sample_distance};
    }
    const float gap = 4 * state->scale;
    // Keep the selected mark on the predicted trajectory when separating
    // neighboring marks whose screen projections converge.
    for (unsigned i = *active; i > 0; --i) {
        marks[i - 1].impact.y = fminf(marks[i - 1].impact.y, marks[i].impact.y - gap);
    }
    for (unsigned i = *active + 1; i < RETICLE_BOLT_MARKS; ++i) {
        marks[i].impact.y = fmaxf(marks[i].impact.y, marks[i - 1].impact.y + gap);
    }
    for (unsigned i = 0; i < RETICLE_BOLT_MARKS; ++i) {
        ReticlePoint p = marks[i].impact;
        if (p.x < 0 || p.x >= width || p.y < 0 || p.y >= height) return 0;
    }
    return RETICLE_BOLT_MARKS;
}

static TraceHit predict_bolt_hit(uintptr_t pawn, const BoltSettings *bolt, Vector origin,
                                 Vector forward, float range)
{
    float distance_to_check = fminf(range, 50000.f);
    unsigned steps = (unsigned)fminf(8.f, fmaxf(1.f, ceilf(distance_to_check / 2000.f)));
    float step = distance_to_check / steps;
    Vector from = origin;
    for (unsigned i = 0; i < steps; ++i) {
        Vector to = bolt_point(bolt, origin, forward, (i + 1) * step);
        Vector delta = {to.x - from.x, to.y - from.y, to.z - from.z};
        float length = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        if (!(length > 0)) break;
        Vector direction = {delta.x / length, delta.y / length, delta.z / length};
        TraceHit obstruction = trace_hit(&calls.visibility_trace, pawn, from, direction,
                                         length, TRACE_VISIBLE);
        float limit = obstruction.distance > 0 ? obstruction.distance : length;
        TraceHit candidate = bullet_target(pawn, from, direction, limit);
        if (!candidate.actor) {
            candidate = trace_hit(&calls.character_trace, pawn, from, direction,
                                  limit, TRACE_MESH);
        }
        if (candidate.distance > 0 && is_character(candidate.actor)) {
            candidate.distance = i * step + step * candidate.distance / length;
            return candidate;
        }
        if (obstruction.distance > 0) break;
        from = to;
    }
    return (TraceHit){0};
}

static void render(DrawContext *context, int width, int height)
{
    if(bm_hud_hidden()) return;
    uintptr_t pc = ptr(ptr(game + 0x470c690) + 0x30);
    uintptr_t pawn = ptr(pc + 0xb58);
    uintptr_t equipment = ptr(pawn + 0xbc0);
    uintptr_t camera = ptr(pc + 0x3f8);
    if (!equipment || width < 320 || height < 200) return;
    uintptr_t active_slot = equipment + 0x1a8;
    uintptr_t items = ptr(equipment + 0x198);
    uintptr_t count_address = equipment + 0x1a0;
    if (!items || (int32_t)byte(active_slot) >= integer(count_address, 0)) return;

    uintptr_t pawn_class = ptr(pawn + 0x10);
    uintptr_t camera_class = ptr(camera + 0x10);
    if (pawn_class != calls.pawn_class || camera_class != calls.camera_class) {
        calls.pawn_class = pawn_class;
        calls.camera_class = camera_class;
        calls.aiming = member(pawn_class, "GetIsAiming");
        calls.location = member(camera_class, "GetCameraLocation");
        calls.pawn_location = member(pawn_class, "K2_GetActorLocation");
        calls.rotation = member(camera_class, "GetCameraRotation");
        calls.fov = member(camera_class, "GetFOVAngle");
        calls.projection = member(ptr(pc + 0x10), "ProjectWorldLocationToScreen");
        calls.project_world = offset(member(calls.projection, "WorldLocation"));
        calls.project_screen = offset(member(calls.projection, "ScreenLocation"));
        calls.project_relative = offset(member(calls.projection, "bPlayerViewportRelative"));
        calls.project_result = offset(member(calls.projection, "ReturnValue"));
        if (calls.project_world > 64 - sizeof(Vector) ||
            calls.project_screen > 64 - sizeof(ReticlePoint) || calls.project_result >= 64) {
            calls.projection = 0;
        }
        if (!calls.visibility_trace.function) bind_trace();
        char text[180];
        snprintf(text, sizeof(text),
                 "HUD bindings: aiming=%d camera=%d rotation=%d fov=%d visibility=%d targets=%d nearby=%d bullet=%d",
                 calls.aiming != 0, calls.location != 0, calls.rotation != 0,
                 calls.fov != 0, calls.visibility_trace.ready, calls.character_trace.ready,
                 calls.nearby_trace.ready, calls.bullet_trace.ready);
        status(text);
    }
    if (!calls.aiming) return;
    unsigned char aiming[32] = {0};
    call(pawn, calls.aiming, aiming);
    if (!aiming[0]) return;

    uintptr_t item = ((ActiveItem)(game + 0x4f6d40))(pawn);
    uintptr_t weapon = ptr(item + 0x70);
    uintptr_t stats = ptr(weapon + 0x28);
    uintptr_t item_default = ptr(ptr(item + 0x68) + 0x100);
    static bool logged_missing_stats;
    if (!stats) {
        if (!logged_missing_stats) {
            logged_missing_stats = true;
            status("Aim detected, but the active item has no weapon stats.");
        }
        return;
    }
    float range = scalar(stats + effective_range_offset);
    if (!isfinite(range) || range <= 0) return;

    ReticleState state = {
        .style = weapon_style(item_default, stats),
        .center = {width * .5f, height * .5f},
        .scale = fmaxf(1, height / 1080.f),
        .effective_range = range
    };
    float fov = 0;
    if (camera && calls.fov) call(camera, calls.fov, &fov);
    uintptr_t spread = ptr(pawn + 0xc18);
    if (spread && state.style == RETICLE_SHOTGUN && fov > 1 && fov < 175) {
        state.spread_radius_pixels = ((SpreadPixels)(game + 0x527d80))(item, pc, spread, fov);
    }

    static uintptr_t last_pawn, last_weapon;
    static ULONGLONG sample_at;
    static float distance;
    static bool hit, reachable;
    static unsigned bolt_mark_count, active_bolt_mark;
    static ReticleBoltMark marks[RETICLE_BOLT_MARKS];
    ULONGLONG now = GetTickCount64();
    ULONGLONG interval = state.style == RETICLE_CROSSBOW ? 80 : 50;
    if (pawn != last_pawn || weapon != last_weapon || now - sample_at >= interval) {
        last_pawn = pawn;
        last_weapon = weapon;
        sample_at = now;
        hit = false;
        reachable = false;
        bolt_mark_count = 0;
        distance = 0;
        if (camera && calls.location && calls.rotation) {
            Vector origin = {0}, rotation = {0};
            call(camera, calls.location, &origin);
            call(camera, calls.rotation, &rotation);
            float pitch = rotation.x * .01745329252f;
            float yaw = rotation.y * .01745329252f;
            Vector forward = {cosf(pitch) * cosf(yaw), cosf(pitch) * sinf(yaw), sinf(pitch)};
            float query_range = fminf(500000.f, fmaxf(50000.f, range * 2));
            TraceHit surface = trace_hit(&calls.visibility_trace, pawn, origin, forward,
                                         query_range, TRACE_VISIBLE);
            TraceHit target = surface;
            float limit = surface.distance > 0 ? surface.distance : query_range;
            if (!is_character(target.actor)) {
                // A target behind a visible obstruction does not justify a
                // range warning. Only test up to that obstruction.
                target = bullet_target(pawn, origin, forward, limit);
                if (!target.actor) {
                    target = trace_hit(&calls.character_trace, pawn, origin, forward, limit,
                                       TRACE_CHARACTER);
                }
            }
            reachable = target.distance > 0 && is_character(target.actor);
            // Allow the dot to acquire moving targets through the narrow sweep
            // when the exact aim ray slips past the character collision.
            if (!reachable) {
                target = trace_hit(&calls.nearby_trace, pawn, origin, forward, limit,
                                   TRACE_CHARACTER);
            }
            hit = target.distance > 0 && is_character(target.actor);
            if (state.style == RETICLE_DOT) reachable = hit;
            distance = hit ? target.distance : 0;
            if (state.style == RETICLE_CROSSBOW) {
                reachable = false;
                BoltSettings bolt;
                if (bolt_settings(stats, &bolt)) {
                    TraceHit impact = predict_bolt_hit(pawn, &bolt, origin, forward, range);
                    if (impact.distance > 0) {
                        hit = reachable = true;
                        distance = impact.distance;
                        target = impact;
                    }
                    // Surface-only readings should not select a distant
                    // background feature as the primary holdover mark.
                    bolt_mark_count = estimate_bolt_marks(pc, &bolt, origin, forward,
                        hit ? distance : 0, &state, width, height, marks, &active_bolt_mark);
                }
            }
            // Use the camera to pick the target, then measure from the player
            // to the collision point for comparison with the weapon's range.
            if (hit && target.has_point && calls.pawn_location) {
                Vector player = {NAN, NAN, NAN};
                call(pawn, calls.pawn_location, &player);
                if (finite_vector(player)) {
                    float player_distance = distance_between(player, target.point);
                    if (isfinite(player_distance) && player_distance > 0) distance = player_distance;
                }
            }
        }
    }
    state.target_hit = hit;
    state.target_reachable = reachable;
    state.target_distance = distance;
    state.bolt_mark_count = bolt_mark_count;
    state.active_bolt_mark = active_bolt_mark;
    memcpy(state.bolt_marks, marks, bolt_mark_count * sizeof(*marks));
    static unsigned logged_styles;
    unsigned feedback = !hit ? 0 : distance > range ? 3 : reachable ? 1 : 2;
    unsigned style_bucket = bolt_mark_count ? (unsigned)RETICLE_CROSSBOW + active_bolt_mark
                                           : (unsigned)state.style;
    unsigned flag = 1u << (style_bucket * 4 + feedback);
    if (!(logged_styles & flag)) {
        logged_styles |= flag;
        char text[192];
        const char *states[] = {"no_target", "reachable", "aim_miss", "out_of_range"};
        snprintf(text, sizeof(text), "Aimed weapon style=%d range_m=%.2f "
                 "target_distance_m=%.2f feedback=%s spread=%.2f bolt=%u active_mark=%u", state.style,
                 range / 100, distance / 100, states[feedback],
                 state.spread_radius_pixels, bolt_mark_count,
                 bolt_mark_count ? active_bolt_mark + 1 : 0);
        status(text);
    }
    draw_precision_reticle(&state, hud_line, context);
}

static const HudBinding *binding_for(uintptr_t table)
{
    LONG count = InterlockedCompareExchange(&binding_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (bindings[i].table == table) return &bindings[i];
    }
    return NULL;
}

static void reticle_event(uintptr_t object, uintptr_t function, void *params)
{
    const HudBinding *binding = binding_for(*(uintptr_t *)object);
    if (!binding) {
        ((Event)(game + 0x1af19e0))(object, function, params);
        return;
    }
    binding->previous(object, function, params);
    if (params && function &&
        (function == binding->draw || *(const uint32_t *)(function + 0x18) == binding->draw_name_index)) {
        const int *viewport = params;
        DrawContext context = {object, binding->draw_line};
        render(&context, viewport[0], viewport[1]);
    }
}

static DWORD WINAPI install_reticle(void *module)
{
    DWORD size = GetModuleFileNameW(module, log_file, MAX_PATH);
    wchar_t *leaf = wcsrchr(log_file, L'\\');
    const wchar_t file[] = L"BEST MODS - Precision Dot Crosshair.log";
    if (!size || size == MAX_PATH || !leaf || leaf - log_file + _countof(file) + 1 >= MAX_PATH) {
        return 0;
    }
    wcscpy(leaf + 1, file);
    game = (uintptr_t)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (void *)game;
    const IMAGE_NT_HEADERS64 *nt = (void *)(game + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != 0x673c7aca || nt->OptionalHeader.SizeOfImage != 0x4bb1000) {
        status("Unsupported Steam executable.");
        return 0;
    }
    status("Precision Dot Crosshair development module loaded.");
    uintptr_t previous_table = 0;
    unsigned stable = 0;
    for (;;) {
        uintptr_t pc = ptr(ptr(game + 0x470c690) + 0x30);
        unsigned hud_offset = offset(member(ptr(pc + 0x10), "MyHUD"));
        uintptr_t hud = hud_offset < 0x1000 ? ptr(pc + hud_offset) : 0;
        uintptr_t type = ptr(hud + 0x10);
        uintptr_t table = ptr(hud);
        if (table != previous_table) {
            stable = 0;
            previous_table = table;
        }
        LONG count = InterlockedCompareExchange(&binding_count, 0, 0);
        if (table && stable++ >= 4 && !binding_for(table) &&
            count < (LONG)_countof(bindings)) {
            uintptr_t draw = member(type, "ReceiveDrawHUD");
            uintptr_t line = member(type, "DrawLine");
            void **slot = (void **)(table + 53 * sizeof(void *));
            Event original = (Event)ptr((uintptr_t)slot);
            DWORD protection;
            if (draw && line && original && original != reticle_event &&
                VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &protection)) {
                bindings[count] = (HudBinding){
                    table, draw, (uint32_t)integer(draw + 0x18, -1), line, original
                };
                InterlockedIncrement(&binding_count);
                void *observed = InterlockedCompareExchangePointer(
                    (void *volatile *)slot, (void *)reticle_event, (void *)original);
                VirtualProtect(slot, sizeof(*slot), protection, &protection);
                if (observed == (void *)original) {
                    status("HUD draw callback installed.");
                } else {
                    InterlockedDecrement(&binding_count);
                }
            }
        }
        Sleep(500);
    }
}

static BOOL CALLBACK load_winhttp(PINIT_ONCE once, PVOID unused, PVOID *context)
{
    (void)once;
    (void)unused;
    (void)context;
    wchar_t path[MAX_PATH];
    const wchar_t file[] = L"\\winhttp.dll";
    UINT size = GetSystemDirectoryW(path, MAX_PATH);
    if (size && size + _countof(file) <= MAX_PATH) {
        wcscpy(path + size, file);
        real_winhttp = LoadLibraryW(path);
    }
    return TRUE;
}

FARPROC resolve_winhttp_export(const char *name)
{
    InitOnceExecuteOnce(&winhttp_once, load_winhttp, NULL, NULL);
    return real_winhttp ? GetProcAddress(real_winhttp, name) : NULL;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t host[MAX_PATH];
        DWORD size = GetModuleFileNameW(NULL, host, MAX_PATH);
        wchar_t *leaf = size && size < MAX_PATH ? wcsrchr(host, L'\\') : NULL;
        if (leaf && !_wcsicmp(leaf + 1, L"StateOfDecay2-Win64-Shipping.exe")) {
            HANDLE worker = CreateThread(NULL, 0, install_reticle, instance, 0, NULL);
            if (worker) CloseHandle(worker);
        }
    }
    return TRUE;
}
