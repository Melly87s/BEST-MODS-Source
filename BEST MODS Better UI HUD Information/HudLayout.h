#ifndef BEST_MODS_HUD_LAYOUT_H
#define BEST_MODS_HUD_LAYOUT_H

#include <windows.h>
#include <stdbool.h>
#include <math.h>

#define BM_HUD_LAYOUT_PROPERTY L"BEST MODS HUD Layout v1"
#define BM_HUD_RESIZE_PROPERTY L"BEST MODS HUD Layout v2"

enum {
    BM_HUD_BASE, BM_HUD_CONDITIONS, BM_HUD_INFECTION, BM_HUD_CLOCK,
    BM_HUD_EXPERIENCE, BM_HUD_VEHICLE, BM_HUD_CYCLE, BM_HUD_MASTERY, BM_HUD_COUNT
};

typedef struct {
    float x,y,w,h,dx,dy;
    ULONGLONG updated;
} BestHudPanel;

typedef struct {
    HWND window;
    WNDPROC previous_proc;
    int width,height,drag;
    bool hidden,editing;
    float cursor_x,cursor_y,grab_x,grab_y;
    ULONGLONG last_raw;
    BestHudPanel panels[BM_HUD_COUNT];
    float zoom[BM_HUD_COUNT];
    float base_width,base_height;
    int resize,resize_side_x,resize_side_y;
    float resize_anchor_x,resize_anchor_y,resize_x,resize_y,resize_w,resize_h,resize_zoom;
    ULONGLONG last_wheel;
} BestHudLayout;

static inline BestHudLayout *bm_hud_layout(void)
{
    static HWND game_window;
    BestHudLayout *layout=game_window?(BestHudLayout *)GetPropW(game_window,BM_HUD_LAYOUT_PROPERTY):NULL;
    if(layout) return layout;
    HWND window=GetActiveWindow();
    if(!window) window=GetForegroundWindow();
    DWORD pid=0;
    GetWindowThreadProcessId(window,&pid);
    if(pid!=GetCurrentProcessId()) return NULL;
    layout=(BestHudLayout *)GetPropW(window,BM_HUD_LAYOUT_PROPERTY);
    if(layout) game_window=window;
    return layout;
}

static inline bool bm_hud_hidden(void)
{
    BestHudLayout *layout=bm_hud_layout();
    return layout && layout->hidden;
}

static inline BestHudLayout *bm_hud_resize_layout(void)
{
    BestHudLayout *layout=bm_hud_layout();
    return layout?(BestHudLayout *)GetPropW(layout->window,BM_HUD_RESIZE_PROPERTY):NULL;
}

static inline float bm_hud_zoom(unsigned id)
{
    BestHudLayout *layout=bm_hud_resize_layout();
    return layout && layout->zoom[id]>0.f?layout->zoom[id]:1.f;
}

static inline float bm_hud_clamp(float number,float max)
{
    return fminf(fmaxf(number,0.f),fmaxf(max,0.f));
}

// Coordinates and shifts use the current game viewport, not desktop pixels.
static inline void bm_hud_place(unsigned id,int width,int height,float w,float h,float *x,float *y)
{
    BestHudLayout *layout=bm_hud_layout();
    if(!layout) return;
    BestHudPanel *panel=&layout->panels[id];
    if(layout->editing && layout->drag==(int)id) {
        panel->dx=(bm_hud_clamp(layout->cursor_x-layout->grab_x,width-w)-*x)/width;
        panel->dy=(bm_hud_clamp(layout->cursor_y-layout->grab_y,height-h)-*y)/height;
    }
    BestHudLayout *resize=bm_hud_resize_layout();
    if(resize && resize->editing && resize->resize==(int)id) {
        float left=resize->resize_anchor_x-(resize->resize_side_x<0?w:0.f);
        float top=resize->resize_anchor_y-(resize->resize_side_y<0?h:0.f);
        panel->dx=(bm_hud_clamp(left,width-w)-*x)/width;
        panel->dy=(bm_hud_clamp(top,height-h)-*y)/height;
    }
    if(panel->dx!=0.f || panel->dy!=0.f) {
        *x=bm_hud_clamp(*x+panel->dx*width,width-w);
        *y=bm_hud_clamp(*y+panel->dy*height,height-h);
    }
    panel->x=*x;
    panel->y=*y;
    panel->w=w;
    panel->h=h;
    panel->updated=GetTickCount64();
}

#endif
