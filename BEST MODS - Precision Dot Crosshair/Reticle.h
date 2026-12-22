#ifndef BEST_MODS_RETICLE_H
#define BEST_MODS_RETICLE_H

#include <stdbool.h>

typedef enum {
    RETICLE_DOT,
    RETICLE_SHOTGUN,
    RETICLE_CROSSBOW
} ReticleStyle;

typedef struct {
    float x;
    float y;
} ReticlePoint;

typedef struct {
    float red;
    float green;
    float blue;
    float alpha;
} ReticleColor;

enum { RETICLE_BOLT_MARKS = 3 };

typedef struct {
    ReticlePoint impact;
    float distance;
} ReticleBoltMark;

typedef struct {
    ReticleStyle style;
    ReticlePoint center;
    float scale;
    bool target_hit;
    bool target_reachable;
    float target_distance;
    float effective_range;
    float spread_radius_pixels;
    unsigned bolt_mark_count;
    unsigned active_bolt_mark;
    ReticleBoltMark bolt_marks[RETICLE_BOLT_MARKS];
} ReticleState;

typedef void (*ReticleLine)(void *hud, ReticlePoint from, ReticlePoint to,
                            ReticleColor color, float thickness);

void draw_precision_reticle(const ReticleState *state, ReticleLine line, void *hud);
unsigned reticle_bolt_mark_index(float distance, float range);

#endif
