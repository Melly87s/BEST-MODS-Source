#include "Reticle.h"

#include <math.h>

static const ReticleColor outline = {.02f, .02f, .02f, .88f};
static const ReticleColor neutral = {.97f, .97f, .95f, 1.f};
static const ReticleColor in_range = {.45f, .93f, .60f, 1.f};
static const ReticleColor out_of_range = {1.f, .24f, .22f, 1.f};

static ReticleColor target_color(const ReticleState *state)
{
    if (!state->target_hit || !isfinite(state->target_distance) ||
        state->target_distance <= 0 ||
        !isfinite(state->effective_range) || state->effective_range <= 0) {
        return neutral;
    }
    if (state->target_distance > state->effective_range) {
        return out_of_range;
    }
    return state->target_reachable ? in_range : neutral;
}

unsigned reticle_bolt_mark_index(float distance, float range)
{
    if (distance <= range / 3) return 0;
    return distance <= range * (2.f / 3) ? 1 : 2;
}

static ReticlePoint offset(ReticlePoint point, float x, float y)
{
    return (ReticlePoint){point.x + x, point.y + y};
}

static void dot(ReticleLine line, void *hud, ReticlePoint center,
                float scale, ReticleColor color, bool highlight)
{
    float extra = highlight ? .75f * scale : 0;
    line(hud, offset(center, -1.5f * scale, 0), offset(center, 1.5f * scale, 0),
         outline, 5.f * scale + extra);
    line(hud, offset(center, -1.0f * scale - extra, 0),
         offset(center, 1.0f * scale + extra, 0), color, 3.f * scale + 2 * extra);
}

static void pellet_ring(ReticleLine line, void *hud, ReticlePoint center,
                        float radius, float thickness, ReticleColor color)
{
    // Step around a 32-segment ring with a fixed rotation. The radius is already
    // projected by the game's own spread calculation.
    const float step_cos = .9807852804f;
    const float step_sin = .1950903220f;
    float x = radius;
    float y = 0;
    ReticlePoint from = offset(center, x, y);
    for (int segment = 0; segment < 32; ++segment) {
        float next_x = x * step_cos - y * step_sin;
        float next_y = y * step_cos + x * step_sin;
        ReticlePoint to = segment == 31 ? offset(center, radius, 0)
                                        : offset(center, next_x, next_y);
        line(hud, from, to, color, thickness);
        from = to;
        x = next_x;
        y = next_y;
    }
}

static void bolt_mark(ReticleLine line, void *hud, ReticlePoint impact,
                      float half_width, float scale, ReticleColor color, bool center_gap)
{
    ReticlePoint left = offset(impact, -half_width, 0);
    ReticlePoint right = offset(impact, half_width, 0);
    if (center_gap) {
        ReticlePoint inner_left = offset(impact, -4 * scale, 0);
        ReticlePoint inner_right = offset(impact, 4 * scale, 0);
        line(hud, left, inner_left, outline, 3.25f * scale);
        line(hud, inner_right, right, outline, 3.25f * scale);
        line(hud, left, inner_left, color, 1.5f * scale);
        line(hud, inner_right, right, color, 1.5f * scale);
        return;
    }
    line(hud, left, right, outline, 3.25f * scale);
    line(hud, left, right, color, 1.5f * scale);
}

void draw_precision_reticle(const ReticleState *state, ReticleLine line, void *hud)
{
    if (!state || !line || !isfinite(state->center.x) || !isfinite(state->center.y) ||
        !isfinite(state->scale) || state->scale <= 0) {
        return;
    }
    float scale = state->scale;
    ReticleColor color = target_color(state);
    if (state->style == RETICLE_SHOTGUN &&
        isfinite(state->spread_radius_pixels) && state->spread_radius_pixels >= 4 * scale) {
        pellet_ring(line, hud, state->center, state->spread_radius_pixels, 3 * scale, outline);
        pellet_ring(line, hud, state->center, state->spread_radius_pixels, 1.25f * scale, color);
    }
    if (state->style == RETICLE_CROSSBOW && state->bolt_mark_count) {
        unsigned count = state->bolt_mark_count;
        if (count > RETICLE_BOLT_MARKS) count = RETICLE_BOLT_MARKS;
        for (unsigned i = 0; i < count; ++i) {
            const ReticleBoltMark *mark = &state->bolt_marks[i];
            bool active = i == state->active_bolt_mark;
            ReticleColor tint = active ? color : neutral;
            if (!active) tint.alpha = .72f;
            bool center_gap = fabsf(mark->impact.y - state->center.y) < 4 * scale;
            bolt_mark(line, hud, mark->impact, (10.f - 2.f * i) * scale, scale,
                      tint, center_gap);
        }
    }
    dot(line, hud, state->center, scale, color, color.red == out_of_range.red);
}
