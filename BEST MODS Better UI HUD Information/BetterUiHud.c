#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "HudLayout.h"
#include "AccessControls.h"

typedef struct { const wchar_t *text; int count, capacity; } GameString;
typedef struct { float r,g,b,a; } Color;
typedef struct { float x,y; } Point;
typedef struct { uintptr_t data; int count, capacity; } Array;
typedef void (__fastcall *HudDraw)(uintptr_t);
typedef void (__fastcall *GameDrawText)(uintptr_t,const GameString *,const Color *,float,float,uintptr_t,float,bool);
typedef void (__fastcall *GameTextSize)(uintptr_t,const GameString *,float *,float *,uintptr_t,float);
typedef void *(__fastcall *CanvasTileInit)(void *,const Point *,uintptr_t,const Point *,const Color *);
typedef void (__fastcall *CanvasDrawItem)(uintptr_t,void *);
typedef uintptr_t (__fastcall *GameLoadObject)(uintptr_t,uintptr_t,const wchar_t *,
    const wchar_t *,uint32_t,uintptr_t,bool);
typedef void (__fastcall *DrawRectangle)(uintptr_t,const Color *,float,float,float,float);
typedef float (__fastcall *GetFloat)(uintptr_t);
typedef float (__fastcall *GetStat)(uintptr_t,unsigned char);
typedef float (__fastcall *GetDuration)(uintptr_t,float);
typedef int (__fastcall *GetInt)(uintptr_t);
typedef bool (__fastcall *GetBool)(uintptr_t);
typedef void (__fastcall *ReadHealthEffects)(uintptr_t,float *,float *,float *,uint8_t *);
typedef void (__fastcall *ReadStaminaEffects)(uintptr_t,float *,float *,float *,float *,
                                              float *,float *,float *,uint8_t *);
typedef uintptr_t (__fastcall *GameObjectGetter)(uintptr_t);
typedef bool (__fastcall *GetFeature)(uintptr_t,unsigned char);
typedef Array *(__fastcall *GetOutpostNames)(uintptr_t,Array *);
typedef void (__fastcall *FreeGameMemory)(void *);

enum { AMMO, FOOD, FUEL, INFLUENCE, MATERIALS, MEDS, PARTS, PRESTIGE, RESOURCE_COUNT };
enum {
    SURVIVORS_ICON=RESOURCE_COUNT, LABOR_ICON, BEDS_ICON, MORALE_ICON, NOISE_ICON,
    OUTPOSTS_ICON, POWER_ICON, ICON_COUNT
};
static const struct { unsigned index; const wchar_t *name; bool capped; } resource_rows[] = {
    {FOOD,L"Food",true}, {MEDS,L"Meds",true}, {AMMO,L"Ammo",true},
    {MATERIALS,L"Mats",true}, {FUEL,L"Fuel",true}, {PARTS,L"Parts",false},
    {INFLUENCE,L"Influence",false}, {PRESTIGE,L"Prestige",false},
};
static const wchar_t *const icon_names[ICON_COUNT]={
    [FOOD]=L"resource_food", [MEDS]=L"resource_meds", [AMMO]=L"resource_ammo",
    [MATERIALS]=L"resource_materials", [FUEL]=L"resource_fuel", [PARTS]=L"resource_parts",
    [INFLUENCE]=L"resource_influence", [PRESTIGE]=L"dlc2_summon_prestige_trader_fills",
    [SURVIVORS_ICON]=L"locate_survivors", [LABOR_ICON]=L"labor", [BEDS_ICON]=L"bedding",
    [MORALE_ICON]=L"morale_bonus", [NOISE_ICON]=L"noise", [OUTPOSTS_ICON]=L"outpost_limit",
    [POWER_ICON]=L"power",
};
static const Color base_icon_colors[ICON_COUNT]={
    [FOOD]={1.f,.59f,.19f,1.f}, [MEDS]={1.f,.36f,.42f,1.f},
    [AMMO]={1.f,.83f,.27f,1.f}, [MATERIALS]={.37f,.72f,1.f,1.f},
    [FUEL]={.37f,.88f,.55f,1.f}, [PARTS]={.78f,.83f,.88f,1.f},
    [INFLUENCE]={1.f,.74f,.29f,1.f}, [PRESTIGE]={.77f,.54f,1.f,1.f},
    [SURVIVORS_ICON]={.38f,.82f,.84f,1.f}, [LABOR_ICON]={.99f,.66f,.31f,1.f},
    [BEDS_ICON]={.54f,.70f,1.f,1.f}, [OUTPOSTS_ICON]={.95f,.76f,.43f,1.f},
    [POWER_ICON]={1.f,.82f,.28f,1.f},
};
typedef struct { float amount, capacity, daily; bool valid; } Resource;
typedef struct {
    uintptr_t component;
    ULONGLONG sampled;
    Resource resources[RESOURCE_COUNT];
    int survivors, labor, beds, effects, outposts;
    float morale, noise, threat, outpost_limit;
    float noise_fraction, threat_fraction;
    wchar_t outpost_name[8][40];
    unsigned names;
} BaseInfo;
typedef struct { uintptr_t character; float progress, time, eta; } Exposure;
typedef struct {
    float current, maximum, peak;
} Vital;
typedef struct {
    uintptr_t character, record_data;
    ULONGLONG sampled;
    Vital health, stamina;
    float health_other, health_injury, trauma;
    float stamina_other, fatigue, hunger, stamina_injury, sleep_loss;
    float painkiller_withdrawal, stimulant_withdrawal;
    uint8_t painkiller_effect, stimulant_effect;
    bool fatigued, injured, starving, low_health, low_stamina;
} SurvivorStatus;

static uintptr_t game;
static HudDraw original_draw;
static BaseInfo base_info;
static Exposure exposure;
static SurvivorStatus survivor_status;
static BestHudLayout layout={.drag=-1,.resize=-1};
#include "CleanScreen.h"

static bool base_visible=true;
static bool legacy_base_scale;
static float conditions_width,conditions_height;
static const float min_text_zoom=.68f;
static ULONGLONG layout_frame;
static const Color card={.019f,.024f,.024f,.89f};
static const Color white={.96f,.93f,.85f,1.f}, gold={.95f,.76f,.43f,1.f};
static const Color green={.52f,.86f,.62f,1.f}, coral={1.f,.52f,.40f,1.f};
static const Color yellow={1.f,.82f,.34f,1.f}, red={1.f,.31f,.27f,1.f};
static const Color muted={.68f,.73f,.69f,1.f}, shadow={.01f,.01f,.01f,.94f};

void *install_start_hook(void *,const uint8_t *,size_t,void *);

static bool copy(uintptr_t address,void *out,size_t size)
{
    return address>=65536 && ReadProcessMemory(GetCurrentProcess(),(const void *)address,out,size,NULL);
}

static uintptr_t pointer(uintptr_t address)
{
    uintptr_t value=0;
    return copy(address,&value,sizeof(value))?value:0;
}

static float number(uintptr_t address)
{
    float value;
    return copy(address,&value,sizeof(value)) && isfinite(value)?value:NAN;
}

static int array_count(uintptr_t address,int maximum)
{
    Array array;
    if(!copy(address,&array,sizeof(array)) || array.count<0 ||
       array.count>maximum || array.count>array.capacity) return -1;
    return array.count;
}

static void label(uintptr_t hud,const wchar_t *text,const Color *color,float x,float y,float scale)
{
    int length=(int)wcslen(text)+1;
    GameString string={text,length,length};
    GameDrawText draw=(GameDrawText)(game+0x1d5a690);
    float weight=fmaxf(.65f,scale*.9f);
    draw(hud,&string,&shadow,x-1,y,0,scale,false);
    draw(hud,&string,&shadow,x+1+weight,y+1,0,scale,false);
    draw(hud,&string,color,x,y,0,scale,false);
    draw(hud,&string,color,x+weight,y,0,scale,false);
}

static float text_width(uintptr_t hud,const wchar_t *text,float *line_height)
{
    int length=(int)wcslen(text)+1;
    GameString string={text,length,length};
    float width=0.f,height=0.f;
    ((GameTextSize)(game+0x1d658d0))(hud,&string,&width,&height,0,1.f);
    if(line_height && isfinite(height) && height>*line_height) *line_height=height;
    return isfinite(width) && width>0.f?width:(length-1)*7.5f;
}

static void rect(uintptr_t hud,const Color *color,float x,float y,float width,float height)
{
    ((DrawRectangle)(game+0x1d5a330))(hud,color,x,y,width,height);
}

#include "HudMenu.h"
static int panel_at(float x,float y);

static bool text_panel(int id)
{
    return id==BM_HUD_BASE || id==BM_HUD_CONDITIONS;
}

static void layout_storage(bool write)
{
    wchar_t file[MAX_PATH];
    static const wchar_t suffix[]=L"\\StateOfDecay2\\Saved\\BEST MODS HUD Layout.dat";
    DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",file,_countof(file));
    if(!length || length+_countof(suffix)>_countof(file)) return;
    memcpy(file+length,suffix,sizeof(suffix));
    struct {
        float offsets[BM_HUD_COUNT][2];
        float zoom[BM_HUD_COUNT],base_width,base_height,conditions_width,conditions_height;
    } saved={0};
    HANDLE handle=CreateFileW(file,write?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ,NULL,
        write?CREATE_ALWAYS:OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(handle==INVALID_HANDLE_VALUE) return;
    DWORD size=0;
    if(write) {
        for(unsigned i=0;i<BM_HUD_COUNT;i++) {
            saved.offsets[i][0]=layout.panels[i].dx;
            saved.offsets[i][1]=layout.panels[i].dy;
            saved.zoom[i]=layout.zoom[i];
        }
        saved.base_width=layout.base_width;
        saved.base_height=layout.base_height;
        saved.conditions_width=conditions_width;
        saved.conditions_height=conditions_height;
        WriteFile(handle,&saved,sizeof(saved),&size,NULL);
    } else if(ReadFile(handle,&saved,sizeof(saved),&size,NULL) &&
              (size==sizeof(saved.offsets) || size==sizeof(saved)-2*sizeof(float) || size==sizeof(saved))) {
        for(unsigned i=0;i<BM_HUD_COUNT;i++) {
            if(isfinite(saved.offsets[i][0]) && fabsf(saved.offsets[i][0])<=1.f)
                layout.panels[i].dx=saved.offsets[i][0];
            if(isfinite(saved.offsets[i][1]) && fabsf(saved.offsets[i][1])<=1.f)
                layout.panels[i].dy=saved.offsets[i][1];
            if(saved.zoom[i]>=.60f && saved.zoom[i]<=1.50f) layout.zoom[i]=saved.zoom[i];
        }
        if(saved.base_width>=.025f && saved.base_width<=.99f) layout.base_width=saved.base_width;
        if(saved.conditions_width>=.025f && saved.conditions_width<=.99f) conditions_width=saved.conditions_width;
        if(saved.base_height>=.025f && saved.base_height<=.99f) {
            layout.base_height=saved.base_height;
            legacy_base_scale=size!=sizeof(saved);
        }
        if(saved.conditions_height>=.025f && saved.conditions_height<=.99f) conditions_height=saved.conditions_height;
    }
    CloseHandle(handle);
}

static void zoom_panel(short wheel)
{
    int id=panel_at(layout.cursor_x,layout.cursor_y);
    if(id<0 || layout.resize>=0 || layout.drag>=0 || !wheel) return;
    float previous=layout.zoom[id]>0.f?layout.zoom[id]:1.f;
    layout.zoom[id]=fminf(1.50f,fmaxf(text_panel(id)?min_text_zoom:.60f,previous+wheel*(.10f/WHEEL_DELTA)));
    layout_storage(true);
}

static LRESULT CALLBACK layout_window(HWND window,UINT message,WPARAM wparam,LPARAM lparam)
{
    if(menu_message(window,message,wparam,lparam)) return 0;
    if(bm_access_message(window,message,wparam,lparam)) return 0;
    if(layout.editing && GetForegroundWindow()==window &&
       (GetAsyncKeyState(VK_MENU)&0x8000) && GetTickCount64()-layout_frame<250) {
        if(message==WM_INPUT) {
            RAWINPUT input;
            UINT bytes=sizeof(input);
            if(GetRawInputData((HRAWINPUT)lparam,RID_INPUT,&input,&bytes,sizeof(RAWINPUTHEADER))==(UINT)sizeof(input) &&
               input.header.dwType==RIM_TYPEMOUSE) {
                if(!(input.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)) {
                    layout.cursor_x=bm_hud_clamp(layout.cursor_x+input.data.mouse.lLastX,layout.width-1.f);
                    layout.cursor_y=bm_hud_clamp(layout.cursor_y+input.data.mouse.lLastY,layout.height-1.f);
                    layout.last_raw=GetTickCount64();
                }
                if(input.data.mouse.usButtonFlags&RI_MOUSE_WHEEL) {
                    zoom_panel((short)input.data.mouse.usButtonData);
                    layout.last_wheel=GetTickCount64();
                }
                return DefWindowProcW(window,message,wparam,lparam);
            }
        } else if(message>=WM_MOUSEFIRST && message<=WM_MOUSELAST) {
            if(message==WM_MOUSEWHEEL && GetTickCount64()-layout.last_wheel>35)
                zoom_panel((short)HIWORD(wparam));
            if(message==WM_MOUSEMOVE && GetTickCount64()-layout.last_raw>100) {
                RECT client;
                if(GetClientRect(window,&client) && client.right && client.bottom) {
                    layout.cursor_x=bm_hud_clamp((short)LOWORD(lparam)*(float)layout.width/client.right,layout.width-1.f);
                    layout.cursor_y=bm_hud_clamp((short)HIWORD(lparam)*(float)layout.height/client.bottom,layout.height-1.f);
                }
            }
            return 0;
        }
    }
    return CallWindowProcW(layout.previous_proc,window,message,wparam,lparam);
}

static int panel_at(float x,float y)
{
    ULONGLONG now=GetTickCount64();
    int candidate=-1;
    float area=INFINITY;
    for(unsigned i=0;i<BM_HUD_COUNT;i++) {
        const BestHudPanel *panel=&layout.panels[i];
        if(!panel->updated || now-panel->updated>250 || x<panel->x || x>panel->x+panel->w ||
           y<panel->y || y>panel->y+panel->h || panel->w*panel->h>=area) continue;
        area=panel->w*panel->h;
        candidate=(int)i;
    }
    return candidate;
}

static bool grip(int id,const BestHudPanel *panel,int *side_x,int *side_y)
{
    float x=layout.cursor_x-panel->x,y=layout.cursor_y-panel->y;
    *side_x=x<panel->w*.5f?-1:1;
    *side_y=y<panel->h*.5f?-1:1;
    float edge=fminf(x,panel->w-x);
    if(text_panel(id)) {
        if(edge>fminf(12.f,panel->w*.2f)) *side_x=0;
        if(fminf(y,panel->h-y)>fminf(12.f,panel->h*.2f)) *side_y=0;
        return *side_x || *side_y;
    }
    return edge<=15.f && fminf(y,panel->h-y)<=15.f;
}

static void update_resize(void)
{
    float w=layout.resize_w+layout.resize_side_x*(layout.cursor_x-layout.resize_x);
    float h=layout.resize_h+layout.resize_side_y*(layout.cursor_y-layout.resize_y);
    if(text_panel(layout.resize)) {
        float *width=layout.resize==BM_HUD_BASE?&layout.base_width:&conditions_width;
        float *height=layout.resize==BM_HUD_BASE?&layout.base_height:&conditions_height;
        if(layout.resize_side_x) {
            *width=fminf(.98f,fmaxf(.025f,w/layout.width));
            if(!layout.resize_side_y) *height=0.f;
        }
        if(layout.resize_side_y) *height=fminf(.98f,fmaxf(.025f,h/layout.height));
    } else {
        float horizontal=w/layout.resize_w,vertical=h/layout.resize_h;
        float ratio=fabsf(horizontal-1.f)>fabsf(vertical-1.f)?horizontal:vertical;
        layout.zoom[layout.resize]=fminf(1.50f,fmaxf(.60f,layout.resize_zoom*ratio));
    }
}

static void update_layout(int width,int height)
{
    static bool loaded,last_left;
    HWND foreground=GetForegroundWindow();
    DWORD pid=0;
    DWORD thread=GetWindowThreadProcessId(foreground,&pid);
    bool focused=pid==GetCurrentProcessId() && thread==GetCurrentThreadId();
    if(focused && (!layout.window || !IsWindow(layout.window))) {
        if(!SetPropW(foreground,BM_HUD_LAYOUT_PROPERTY,&layout)) return;
        if(!SetPropW(foreground,BM_HUD_RESIZE_PROPERTY,&layout)) {
            RemovePropW(foreground,BM_HUD_LAYOUT_PROPERTY);
            return;
        }
        layout.previous_proc=(WNDPROC)SetWindowLongPtrW(foreground,GWLP_WNDPROC,(LONG_PTR)layout_window);
        if(!layout.previous_proc) {
            RemovePropW(foreground,BM_HUD_LAYOUT_PROPERTY);
            RemovePropW(foreground,BM_HUD_RESIZE_PROPERTY);
            return;
        }
        layout.window=foreground;
        if(!loaded) { layout_storage(false); loaded=true; }
    }
    focused=focused && foreground==layout.window;
    bool left=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
    bool editing=focused && !menu_open && !layout.hidden && (GetAsyncKeyState(VK_MENU)&0x8000);
    layout.width=width;
    layout.height=height;
    if(editing && !layout.editing) {
        POINT cursor;
        RECT client;
        if(GetCursorPos(&cursor) && ScreenToClient(foreground,&cursor) &&
           GetClientRect(foreground,&client) && client.right && client.bottom) {
            layout.cursor_x=bm_hud_clamp(cursor.x*(float)width/client.right,width-1.f);
            layout.cursor_y=bm_hud_clamp(cursor.y*(float)height/client.bottom,height-1.f);
        }
    }
    if(layout.resize>=0 && editing && left) update_resize();
    if((layout.drag>=0 || layout.resize>=0) && (!editing || !left)) {
        layout_storage(true);
        layout.drag=-1;
        layout.resize=-1;
    }
    if(editing && left && !last_left) {
        int selected=panel_at(layout.cursor_x,layout.cursor_y);
        if(selected>=0) {
            const BestHudPanel *panel=&layout.panels[selected];
            if(grip(selected,panel,&layout.resize_side_x,&layout.resize_side_y)) {
                layout.resize=selected;
                layout.resize_anchor_x=panel->x+(layout.resize_side_x<0?panel->w:0.f);
                layout.resize_anchor_y=panel->y+(layout.resize_side_y<0?panel->h:0.f);
                layout.resize_x=layout.cursor_x;
                layout.resize_y=layout.cursor_y;
                layout.resize_w=panel->w;
                layout.resize_h=panel->h;
                layout.resize_zoom=bm_hud_zoom((unsigned)selected);
            } else {
                layout.drag=selected;
                layout.grab_x=layout.cursor_x-panel->x;
                layout.grab_y=layout.cursor_y-panel->y;
            }
        }
    }
    last_left=left;
    layout.editing=editing;
    layout_frame=GetTickCount64();
}

static void draw_layout_cursor(uintptr_t hud)
{
    if(!layout.editing) return;
    int selected=layout.resize>=0?layout.resize:
        (layout.drag>=0?layout.drag:panel_at(layout.cursor_x,layout.cursor_y));
    for(int id=0;id<BM_HUD_COUNT;id++) {
        const BestHudPanel *p=&layout.panels[id];
        if(id!=selected && id!=BM_HUD_INFECTION && !text_panel(id)) continue;
        if(!p->updated || GetTickCount64()-p->updated>250 || (id==BM_HUD_BASE && !base_visible)) continue;
        const Color *edge=id==selected?&gold:&muted;
        rect(hud,edge,p->x,p->y,p->w,1.f);
        rect(hud,edge,p->x,p->y+p->h, p->w,1.f);
        rect(hud,edge,p->x,p->y,1.f,p->h);
        rect(hud,edge,p->x+p->w,p->y,1.f,p->h);
        if(text_panel(id)) {
            rect(hud,edge,p->x,p->y+p->h*.5f-7.f,5.f,14.f);
            rect(hud,edge,p->x+p->w-5.f,p->y+p->h*.5f-7.f,5.f,14.f);
            rect(hud,edge,p->x+p->w*.5f-7.f,p->y,14.f,5.f);
            rect(hud,edge,p->x+p->w*.5f-7.f,p->y+p->h-5.f,14.f,5.f);
            continue;
        }
        if(id!=selected) continue;
        for(unsigned corner=0;corner<4;corner++)
            rect(hud,&gold,p->x+(corner&1?p->w-6.f:0.f),p->y+(corner&2?p->h-6.f:0.f),6.f,6.f);
    }
    rect(hud,&shadow,layout.cursor_x-6,layout.cursor_y-1,13,3);
    rect(hud,&shadow,layout.cursor_x-1,layout.cursor_y-6,3,13);
    rect(hud,&white,layout.cursor_x-5,layout.cursor_y,11,1);
    rect(hud,&white,layout.cursor_x,layout.cursor_y-5,1,11);
}

static int rounded(float amount)
{
    return isfinite(amount) && fabsf(amount)<1000000.f?(int)lroundf(amount):0;
}

static const wchar_t *outpost_label(const wchar_t *name)
{
    static const struct { const wchar_t *part, *label; } types[]={
        {L"ResourceOutpost_Ammo_",L"Ammo"}, {L"ResourceOutpost_Food_",L"Food"},
        {L"ResourceOutpost_Fuel_",L"Fuel"}, {L"ResourceOutpost_Materials_",L"Materials"},
        {L"ResourceOutpost_Meds_",L"Meds"}, {L"AmmoPress",L"Ammo press"},
        {L"PowerOutpost",L"Power"}, {L"UtilityPower",L"Power"}, {L"PowerUtility",L"Power"},
        {L"PowerTransformers",L"Power"}, {L"PowerSubstation",L"Power"},
        {L"WaterOutpost",L"Water"}, {L"UtilityWater",L"Water"}, {L"WaterUtility",L"Water"},
        {L"SignalBooster",L"Signal booster"}, {L"Artillery",L"Artillery"},
        {L"Landmark",L"Landmark"},
    };
    if(_wcsicmp(name,L"Power")==0 || _wcsicmp(name,L"Power Transformers")==0) return L"Power";
    if(_wcsicmp(name,L"Water")==0) return L"Water";
    for(unsigned i=0;i<_countof(types);i++)
        if(wcsstr(name,types[i].part)) return types[i].label;
    return L"Other";
}

static const wchar_t *base_label(const wchar_t *name)
{
    static const struct { const wchar_t *en, *lt; } names[] = {
        {L"Food", L"Maistas"}, {L"Meds", L"Vaistai"}, {L"Ammo", L"Šaudmenys"},
        {L"Mats", L"Medžiagos"}, {L"Materials", L"Medžiagos"}, {L"Fuel", L"Degalai"},
        {L"Parts", L"Dalys"}, {L"Influence", L"Įtaka"}, {L"Prestige", L"Prestižas"},
        {L"Ammo press", L"Šovinių presas"}, {L"Power", L"Elektra"}, {L"Water", L"Vanduo"},
        {L"Signal booster", L"Signalo stiprintuvas"}, {L"Artillery", L"Artilerija"},
        {L"Landmark", L"Svarbi vieta"}, {L"Other", L"Kita"},
    };
    if (best_mods_is_lithuanian())
        for (size_t i=0;i<_countof(names);i++)
            if (wcscmp(name,names[i].en)==0) return names[i].lt;
    return name;
}

static void sample_risk(uintptr_t hud)
{
    // Match Base Management's separate Noise and Siege Threat meter scales.
    uintptr_t state=((GameObjectGetter)(game+0x1d30f30))(hud);
    uintptr_t actual_class=pointer(state+0x10);
    uintptr_t expected_class=((GameObjectGetter)(game+0xa1fe30))(game+0x31c94b8);
    int index=-1, maximum=-1;
    if(!actual_class || !expected_class ||
       !copy(expected_class+0x90,&index,sizeof(index)) ||
       !copy(actual_class+0x90,&maximum,sizeof(maximum)) ||
       index<0 || index>maximum || index>128 ||
       pointer(pointer(actual_class+0x88)+(uintptr_t)index*8)!=expected_class+0x88)
        return;

    uintptr_t get_noise_cap=pointer(pointer(state)+0x7a8);
    if(get_noise_cap>=game+0x1000 && get_noise_cap<game+0x3100000) {
        float cap=((GetFloat)get_noise_cap)(state);
        if(isfinite(cap) && cap>0.f) {
            if(!((GetFeature)(game+0x3e5c20))(hud,0x1b)) base_info.noise+=base_info.threat;
            base_info.noise_fraction=base_info.noise/cap;
        }
    }

    uintptr_t manager=((GameObjectGetter)(game+0x2db9d0))(hud);
    if(pointer(manager+0x2b8) && array_count(manager+0x2b8,64)>0) {
        float cap=((GetFloat)(game+0x2dbe60))(manager);
        if(isfinite(cap)) base_info.threat_fraction=base_info.threat/fmaxf(1.f,cap);
    }
}

static const Color *risk_color(float value,float low,float high)
{
    if(!isfinite(value)) return &white;
    return value<low?&green:value<high?&yellow:&coral;
}

static void sample_base(uintptr_t hud,uintptr_t community)
{
    ULONGLONG now=GetTickCount64();
    if(base_info.component==community && now-base_info.sampled<1000) return;
    base_info=(BaseInfo){.component=community,.sampled=now,.survivors=-1,.effects=-1,.outposts=-1,
                         .noise_fraction=NAN,.threat_fraction=NAN};
    uintptr_t enclave=pointer(community+0x1170), facilities=pointer(community+0x1258);
    uintptr_t benefits=pointer(community+0x11e0);
    if(!facilities || !enclave || !pointer(community+0x1260)) return;
    int count=array_count(community+0x1160,32);
    uintptr_t resources[32];
    if(count<1 || !copy(pointer(community+0x1160),resources,count*sizeof(resources[0]))) return;
    GetFloat capacity=(GetFloat)(game+0x27ee30);
    GetFloat daily=(GetFloat)(game+0x27ce90);
    for(int i=0;i<count;i++) {
        uintptr_t object=resources[i];
        uint8_t type;
        if(!copy(object+0x48,&type,1) || type>=RESOURCE_COUNT ||
           pointer(object+0xe8)!=community || !pointer(object+0x108)) continue;
        float amount;
        if(type==PARTS) {
            // Parts are an inventory item. Use the game's resource getter,
            // which the stock community UI calls through the resource vtable.
            uintptr_t supply=pointer(pointer(object)+0x1e0);
            if(supply<game+0x1000 || supply>=game+0x3100000) continue;
            amount=((GetFloat)supply)(object);
        } else amount=number(object+0xf8);
        if(!isfinite(amount) || fabsf(amount)>1000000.f) continue;
        float storage=(type==PARTS || type==PRESTIGE || type==INFLUENCE)?NAN:capacity(object);
        float change=daily(object);
        base_info.resources[type]=(Resource){amount,storage,change,true};
    }
    GetStat stat=(GetStat)(game+0x27c360);
    base_info.survivors=array_count(enclave+0x398,64);
    base_info.labor=rounded(stat(community,48)-stat(community,49));
    base_info.beds=rounded(stat(community,46)-stat(community,47));
    base_info.outpost_limit=stat(community,50);
    base_info.noise=stat(community,76);
    base_info.threat=stat(community,227);
    base_info.morale=((GetFloat)(game+0x27ab40))(community);
    sample_risk(hud);
    base_info.effects=array_count(benefits+0x90,128);
    base_info.outposts=((GetInt)(game+0x468090))(facilities);
    if(base_info.outposts>0 && base_info.outposts<=16) {
        Array out={0};
        ((GetOutpostNames)(game+0x27d6f0))(community,&out);
        FreeGameMemory release=(FreeGameMemory)(game+0x10ab810);
        GameString names[16];
        if(out.count>0 && out.count<=16 && out.capacity>=out.count &&
           copy(out.data,names,out.count*sizeof(names[0]))) {
            for(int i=0;i<out.count;i++) {
                wchar_t internal_name[160]={0};
                if(base_info.names<_countof(base_info.outpost_name) && names[i].count>1 &&
                   names[i].capacity>=names[i].count &&
                   copy((uintptr_t)names[i].text,internal_name,
                        sizeof(wchar_t)*(size_t)min(names[i].count,159))) {
                    wcscpy(base_info.outpost_name[base_info.names++],outpost_label(internal_name));
                }
                if(names[i].text) release((void *)names[i].text);
            }
        }
        if(out.data) release((void *)out.data);
    }
}

typedef struct {
    uintptr_t texture;
    int index;
    ULONGLONG retry_at;
} ResourceIcon;

static uintptr_t base_icon(unsigned type,bool *loaded_this_frame)
{
    static ResourceIcon icons[ICON_COUNT];
    static uintptr_t texture_class;
    ResourceIcon *icon=&icons[type];
    int object_count=0;
    uintptr_t objects=pointer(game+0x46326b0);
    if(!objects || !copy(game+0x46326bc,&object_count,sizeof(object_count))) return 0;

    struct { uintptr_t object; uint32_t flags; } item;
    if(icon->texture && icon->index>=0 && icon->index<object_count &&
       copy(objects+(uintptr_t)icon->index*24,&item,sizeof(item)) &&
       item.object==icon->texture && !(item.flags&0x30000000u) &&
       pointer(icon->texture+0x10)==texture_class)
        return pointer(icon->texture+0x70)?icon->texture:0;

    ULONGLONG now=GetTickCount64();
    if(*loaded_this_frame || now<icon->retry_at) return 0;
    *loaded_this_frame=true;
    icon->retry_at=now+5000;
    if(!texture_class)
        texture_class=((GameObjectGetter)(game+0x243ed60))(game+0x31b6858);
    if(!texture_class) return 0;
    wchar_t path[192];
    const wchar_t *suffix=icon_names[type];
    const wchar_t *folder=type==PRESTIGE?L"common_radio_options":L"common_facility_actions";
    const wchar_t *prefix=type==PRESTIGE?L"icon_radio_command_":L"icon_facility_action_";
    swprintf(path,_countof(path),
        L"/game/art/ui/common_art_assets/%ls/%ls%ls.%ls%ls",folder,prefix,suffix,prefix,suffix);
    uintptr_t texture=((GameLoadObject)(game+0x1206e80))(texture_class,0,path,NULL,0,0,true);
    if(!texture || !copy(texture+0x0c,&icon->index,sizeof(icon->index))) return 0;
    icon->texture=texture;
    return pointer(texture+0x70)?texture:0;
}

static void daily_text(wchar_t *text,size_t size,float daily)
{
    if(!isfinite(daily) || fabsf(daily)>=10000.f) wcscpy(text,L"[?]");
    else if(fabsf(daily)<.05f) wcscpy(text,L"[0]");
    else if(fabsf(daily-roundf(daily))<.05f) swprintf(text,size,L"[%+.0f]",daily);
    else swprintf(text,size,L"[%+.1f]",daily);
}

static void draw_resource_icon(uintptr_t hud,uintptr_t texture,float x,float y,float size,const Color *ink)
{
    uintptr_t canvas=pointer(hud+0x3a8);
    uintptr_t render_texture=pointer(texture+0x70);
    if(!canvas || !render_texture) return;
    // The game's runtime font path uses this simple-element blend mode to
    // color the texture's alpha mask even when its source RGB is black.
    enum { ALPHA_ONLY_BLEND=11 };
    _Alignas(16) struct {
        uint8_t prefix[0x14];
        uint32_t blend_mode;
        uint8_t fields[0x68];
    } tile;
    Point position={x,y},extent={size,size};
    ((CanvasTileInit)(game+0x20753e0))(&tile,&position,render_texture,&extent,ink);
    tile.blend_mode=ALPHA_ONLY_BLEND;
    ((CanvasDrawItem)(game+0x2086c60))(canvas,&tile);
}

static void draw_base_icon(uintptr_t hud,uintptr_t texture,float x,float y,float size,const Color *ink)
{
    draw_resource_icon(hud,texture,x+1.f,y+1.f,size,&shadow);
    draw_resource_icon(hud,texture,x,y,size,ink);
}

typedef struct {
    const wchar_t *name;
    wchar_t value[64];
    unsigned icon;
    const Color *ink;
    float name_width;
} BaseDetail;

static size_t flow_columns(size_t count,float width,float available,float step,float padding,
                           size_t row_limit)
{
    float fits=fmaxf(1.f,floorf((width-padding)/step));
    float allowed=fmaxf(1.f,floorf((available-padding)/step));
    size_t needed=(count+row_limit-1)/row_limit;
    return (size_t)fminf(fmaxf(1.f,(float)count),fminf(allowed,fmaxf(fits,(float)needed)));
}

static float legacy_grid_zoom(size_t count,float viewport_w,float viewport_h,float heading_w,float column_w,
                              float line_step,float zoom,float panel_w,float panel_h)
{
    const float gap=13.f;
    float scale=.98f*viewport_h/1080.f*zoom;
    float width_limit=viewport_w*(panel_w>0.f?panel_w:.36f);
    float height_limit=viewport_h*(panel_h>0.f?panel_h:.62f);
    size_t columns=1;
    if(panel_w>0.f && count)
        columns=(size_t)fminf((float)count,fmaxf(1.f,floorf((width_limit/scale-20.f+gap)/(column_w+gap))));
    size_t rows=(count+columns-1)/columns;
    float content_w=fmaxf(heading_w,columns*column_w+(columns-1)*gap)+20.f;
    float content_h=(rows+2.35f)*line_step+16.f;
    return fminf(zoom,fminf(width_limit/content_w,height_limit/content_h)*1080.f/(.98f*viewport_h));
}

static void draw_base_details(uintptr_t hud,int width,int height,bool *loaded_this_frame)
{
    static BaseDetail rows[RESOURCE_COUNT+8+_countof(base_info.outpost_name)];
    static size_t count;
    static ULONGLONG sampled;
    static uintptr_t community;
    static float line_height,heading_width,hint_width,column_width,value_offset,compact_width;
    const float icon_width=13.f, name_offset=17.f, column_gap=6.f;
    const float hint_scale=.74f;
    const wchar_t *heading=BM_TEXT(L"BASE INFO",L"BAZĖS DUOMENYS");
    const wchar_t *hint=BM_TEXT(L"F5 HUD & controls",L"F5 HUD ir valdymas");
    if(sampled!=base_info.sampled || community!=base_info.component) {
        count=0;
        if(isfinite(base_info.morale)) {
            int morale=rounded(base_info.morale);
            BaseDetail *row=&rows[count++];
            *row=(BaseDetail){.name=BM_TEXT(L"Community Morale",L"Bendruomenės nuotaika"),
                .icon=MORALE_ICON,.ink=morale>0?&green:morale<0?&coral:&white};
            swprintf(row->value,_countof(row->value),L"%+d",morale);
        }
        for(unsigned i=0;i<_countof(resource_rows);i++) {
            const unsigned type=resource_rows[i].index;
            Resource item=base_info.resources[type];
            if(!item.valid) continue;
            BaseDetail *row=&rows[count++];
            *row=(BaseDetail){.name=base_label(resource_rows[i].name),.icon=type,
                .ink=item.daily>.05f?&green:item.daily<-.05f?&coral:&white};
            wchar_t daily[20];
            daily_text(daily,_countof(daily),item.daily);
            int amount=rounded(item.amount);
            if(resource_rows[i].capped && isfinite(item.capacity) && item.capacity>0.f)
                swprintf(row->value,_countof(row->value),L"%d/%d %ls",amount,rounded(item.capacity),daily);
            else if(resource_rows[i].capped)
                swprintf(row->value,_countof(row->value),L"%d/? %ls",amount,daily);
            else swprintf(row->value,_countof(row->value),L"%d %ls",amount,daily);
        }

        struct {
            const wchar_t *name;
            unsigned icon;
            int value;
            const Color *ink;
            bool available;
        } stats[]={
            {BM_TEXT(L"Population",L"Gyventojai"),SURVIVORS_ICON,base_info.survivors,&white,base_info.survivors>=0},
            {BM_TEXT(L"Labor",L"Darbo jėga"),LABOR_ICON,base_info.labor,&white,true},
            {BM_TEXT(L"Free Beds",L"Laisvos lovos"),BEDS_ICON,base_info.beds,&white,true},
            {BM_TEXT(L"Noise",L"Triukšmas"),NOISE_ICON,rounded(base_info.noise),risk_color(base_info.noise_fraction,.30f,.70f),true},
            {BM_TEXT(L"Siege",L"Apgultis"),ICON_COUNT,rounded(base_info.threat),risk_color(base_info.threat_fraction,.33f,.66f),true},
            {BM_TEXT(L"Enclave Effects",L"Enklavų poveikis"),ICON_COUNT,base_info.effects,&white,base_info.effects>=0},
        };
        for(unsigned i=0;i<_countof(stats);i++) {
            if(!stats[i].available) continue;
            BaseDetail *row=&rows[count++];
            *row=(BaseDetail){.name=stats[i].name,.icon=stats[i].icon,.ink=stats[i].ink};
            swprintf(row->value,_countof(row->value),L"%d",stats[i].value);
        }
        if(base_info.outposts>=0) {
            BaseDetail *row=&rows[count++];
            *row=(BaseDetail){.name=BM_TEXT(L"Outposts",L"Postai"),.icon=OUTPOSTS_ICON,.ink=&gold};
            swprintf(row->value,_countof(row->value),L"%d/%d",base_info.outposts,rounded(base_info.outpost_limit));
            for(unsigned i=0;i<base_info.names;i++) {
                const wchar_t *name=base_info.outpost_name[i];
                unsigned icon=ICON_COUNT;
                for(unsigned j=0;j<_countof(resource_rows);j++)
                    if(wcscmp(name,resource_rows[j].name)==0) icon=resource_rows[j].index;
                if(wcscmp(name,L"Materials")==0) icon=MATERIALS;
                if(wcscmp(name,L"Power")==0) icon=POWER_ICON;
                rows[count++]=(BaseDetail){.name=base_label(name),.icon=icon,.ink=&muted};
            }
        }
        line_height=13.f;
        heading_width=text_width(hud,heading,&line_height);
        hint_width=text_width(hud,hint,&line_height)*hint_scale;
        float widest_name=0.f,widest_value=0.f;
        compact_width=0.f;
        for(size_t i=0;i<count;i++) {
            rows[i].name_width=text_width(hud,rows[i].name,&line_height);
            widest_name=fmaxf(widest_name,rows[i].name_width);
            float value_width=rows[i].value[0]?text_width(hud,rows[i].value,&line_height):0.f;
            widest_value=fmaxf(widest_value,value_width);
            compact_width=fmaxf(compact_width,name_offset+rows[i].name_width+
                                (value_width>0.f?column_gap+value_width:0.f));
        }
        value_offset=name_offset+widest_name+column_gap;
        column_width=value_offset+widest_value;
        sampled=base_info.sampled;
        community=base_info.component;
    }

    const float line_step=fmaxf(line_height,icon_width)+2.f;
    float zoom=bm_hud_zoom(BM_HUD_BASE);
    if(legacy_base_scale) {
        zoom=fmaxf(min_text_zoom,legacy_grid_zoom(count,width,height,fmaxf(heading_width,hint_width),
            column_width,line_step,zoom,layout.base_width,layout.base_height));
        layout.zoom[BM_HUD_BASE]=zoom;
        legacy_base_scale=false;
        layout.base_height=0.f;
        layout_storage(true);
    }
    float scale=.98f*height/1080.f*fmaxf(min_text_zoom,zoom);
    const float padding=20.f;
    const float gap=13.f, step=column_width+gap;
    float min_units=fmaxf(fmaxf(heading_width,hint_width),compact_width)+padding;
    float natural=fmaxf(fmaxf(heading_width,hint_width),column_width)+padding;
    float width_units=fminf(width/scale,fmaxf(min_units,layout.base_width>0.f?width*layout.base_width/scale:natural));
    float requested_height=height*layout.base_height/scale;
    const float hint_lines=2.2f;
    size_t row_limit=layout.base_height>0.f?
        (size_t)fmaxf(1.f,floorf((requested_height-16.f)/line_step-hint_lines)):count+1;
    size_t columns=flow_columns(count,width_units,width/scale,step,padding-gap,row_limit);
    if(columns>1) width_units=fmaxf(width_units,columns*step+padding-gap);
    bool compact=width_units<column_width+padding;

    size_t rows_per_column=(count+columns-1)/columns;
    float header_lines=hint_lines;
    float box_w=width_units*scale;
    float box_h=fmaxf(requested_height,(rows_per_column+header_lines)*line_step+16.f)*scale;
    float right_margin=fminf(fmaxf(10.f,height*.014f),width-box_w);
    float x=width-right_margin-box_w,y=fmaxf(0.f,fminf(height*.29f,height-box_h));
    bm_hud_place(BM_HUD_BASE,width,height,box_w,box_h,&x,&y);
    if(layout.editing) rect(hud,&card,x,y,box_w,box_h);
    x+=10.f*scale;
    y+=8.f*scale;
    label(hud,heading,&gold,x,y,scale);
    label(hud,hint,&muted,x,y+line_step*scale,hint_scale*scale);
    y+=header_lines*line_step*scale;

    float column_step=(column_width+gap)*scale;
    for(size_t i=0;i<count;i++) {
        float row_x=x+(i/rows_per_column)*column_step;
        float row_y=y+(i%rows_per_column)*line_step*scale;
        const BaseDetail *row=&rows[i];
        uintptr_t texture=row->icon<ICON_COUNT?base_icon(row->icon,loaded_this_frame):0;
        const Color *tint=row->icon<ICON_COUNT && base_icon_colors[row->icon].a>0.f?
            &base_icon_colors[row->icon]:row->ink;
        if(texture) {
            draw_base_icon(hud,texture,row_x,row_y+(line_height-icon_width)*.5f*scale,icon_width*scale,tint);
        } else {
            rect(hud,tint,row_x+6.f*scale,row_y+line_height*.48f*scale,3.f*scale,3.f*scale);
        }
        label(hud,row->name,row->value[0]?&white:&muted,row_x+name_offset*scale,row_y,scale);
        if(row->value[0]) {
            float value_x=compact?name_offset+row->name_width+column_gap:value_offset;
            label(hud,row->value,row->ink,row_x+value_x*scale,row_y,scale);
        }
    }
}

static void draw_base(uintptr_t hud,uintptr_t community,int width,int height)
{
    if(!base_visible) return;

    sample_base(hud,community);
    if(!base_info.resources[FOOD].valid) return;
    bool loaded_this_frame=false;
    draw_base_details(hud,width,height,&loaded_this_frame);
}

static void sample_conditions(uintptr_t character,uintptr_t record_data)
{
    ULONGLONG ticks=GetTickCount64();
    if(survivor_status.character==character && survivor_status.record_data==record_data &&
       ticks-survivor_status.sampled<200) return;
    SurvivorStatus status={.character=character,.record_data=record_data,.sampled=ticks};
    if(record_data) {
        status.health=(Vital){number(character+0x470),
            ((GetFloat)(game+0x1d6620))(character),((GetFloat)(game+0x1d66f0))(character)};
        status.stamina=(Vital){number(character+0x474),
            ((GetFloat)(game+0x1d8640))(character),((GetFloat)(game+0x1d87c0))(character)};
        // Stock CharacterRecord getters used by the health and stamina flyouts.
        ((ReadHealthEffects)(game+0x1d6550))(character,&status.health_other,
            &status.health_injury,&status.trauma,&status.painkiller_effect);
        ((ReadStaminaEffects)(game+0x1d82a0))(character,&status.stamina_other,
            &status.fatigue,&status.hunger,&status.stamina_injury,&status.sleep_loss,
            &status.painkiller_withdrawal,&status.stimulant_withdrawal,&status.stimulant_effect);
        status.fatigued=((GetBool)(game+0x1da330))(character);
        status.injured=((GetBool)(game+0x1da180))(character);
        status.starving=((GetBool)(game+0x1da790))(character);
        status.low_health=((GetBool)(game+0x1d9180))(character);
        status.low_stamina=((GetBool)(game+0x1d9190))(character);
    }
    survivor_status=status;
}

typedef struct {
    const wchar_t *title;
    float points;
    const Color *active;
} ConditionEffect;

static void vital_text(wchar_t *text,size_t capacity,const wchar_t *name,Vital vital)
{
    if(!isfinite(vital.current) || !isfinite(vital.maximum) ||
       !isfinite(vital.peak) || vital.maximum<=0.f) {
        text[0]=0;
        return;
    }
    if(fabsf(vital.peak-vital.maximum)>=.5f)
        swprintf(text,capacity,BM_TEXT(L"%ls %.0f / %.0f  (peak %.0f)",L"%ls %.0f / %.0f  (riba %.0f)"),
            name,vital.current,vital.maximum,vital.peak);
    else swprintf(text,capacity,L"%ls %.0f / %.0f",name,vital.current,vital.maximum);
}

static void draw_conditions(uintptr_t hud,uintptr_t actor,int width,int height)
{
    uintptr_t character=pointer(pointer(actor+0xba0)+0x190);
    uintptr_t encumbrance=pointer(actor+0xbb8);
    if(!character) {
        survivor_status=(SurvivorStatus){0};
        return;
    }
    float base_scale=fmaxf(.64f,height/1080.f);
    float scale=base_scale*fmaxf(min_text_zoom,bm_hud_zoom(BM_HUD_CONDITIONS)), x=height*.008f;
    uintptr_t record=((GameObjectGetter)(game+0x1a5e20))(character);
    uintptr_t record_data=pointer(pointer(record+0x48)+0x100);
    sample_conditions(character,record_data);
    const SurvivorStatus *status=&survivor_status;
    float sickness=number(character+0x480);
    float maximum=number(actor+0xc3c);
    const bool plagued=((GetBool)(game+0x1d5210))(character);
    const bool infected=!plagued && sickness>0.f && maximum>0.f && isfinite(maximum);
    const wchar_t *fatigue=status->fatigued?BM_TEXT(L"Fatigued",L"Pavargęs"):
        BM_TEXT(L"Rested",L"Pailsėjęs");
    const wchar_t *injury=status->injured?BM_TEXT(L"Injured",L"Sužeistas"):
        BM_TEXT(L"No injury",L"Be sužeidimų");
    if(status->trauma>.1f)
        injury=status->injured?BM_TEXT(L"Injured + Trauma",L"Sužeistas ir traumuotas"):
            BM_TEXT(L"Trauma",L"Trauma");
    if(!record_data) {
        fatigue=BM_TEXT(L"Fatigue: pending",L"Nuovargis: laukiama");
        injury=BM_TEXT(L"Injury: pending",L"Sužeidimai: laukiama");
    }

    // Positive losses returned by the stock flyouts become negative HUD deltas.
    const ConditionEffect effects[]={
        {BM_TEXT(L"Injury HP",L"Sužeidimai (HP)"),-status->health_injury,NULL},
        {BM_TEXT(L"Trauma HP",L"Trauma (HP)"),-status->trauma,NULL},
        {BM_TEXT(L"Other HP effect",L"Kitas HP poveikis"),-status->health_other,NULL},
        {BM_TEXT(L"Painkiller active",L"Veikia nuskausminamieji"),0.f,status->painkiller_effect?&green:NULL},
        {BM_TEXT(L"Fatigue stamina",L"Nuovargis"),-status->fatigue,NULL},
        {status->starving?BM_TEXT(L"Starving",L"Badauja"):BM_TEXT(L"Hunger",L"Alkis"),
            -status->hunger,status->starving?&coral:NULL},
        {BM_TEXT(L"Injury stamina",L"Sužeidimai (ištvermė)"),-status->stamina_injury,NULL},
        {BM_TEXT(L"Sleep deprivation",L"Miego trūkumas"),-status->sleep_loss,NULL},
        {BM_TEXT(L"Painkiller withdrawal",L"Nuskausminamųjų atoveiksmis"),-status->painkiller_withdrawal,NULL},
        {BM_TEXT(L"Stimulant withdrawal",L"Stimuliantų atoveiksmis"),-status->stimulant_withdrawal,NULL},
        {BM_TEXT(L"Other stamina effect",L"Kitas ištvermės poveikis"),-status->stamina_other,NULL},
        {BM_TEXT(L"Stimulant active",L"Veikia stimuliantas"),0.f,status->stimulant_effect?&green:NULL},
    };
    typedef struct { const wchar_t *text; const Color *ink; float size; } StatusLine;
    StatusLine lines[_countof(effects)+6];
    wchar_t hp[64],stamina[64],infection[48],load_text[64],effect_text[_countof(effects)][80];
    vital_text(hp,_countof(hp),L"HP",status->health);
    vital_text(stamina,_countof(stamina),BM_TEXT(L"Stamina",L"Ištvermė"),status->stamina);
    size_t line_count=0;
    if(hp[0]) lines[line_count++]=(StatusLine){hp,status->low_health?&coral:&white,.92f};
    lines[line_count++]=(StatusLine){injury,status->injured || status->trauma>.1f?&coral:&muted,.84f};
    if(stamina[0]) lines[line_count++]=(StatusLine){stamina,status->low_stamina?&coral:&white,.92f};
    lines[line_count++]=(StatusLine){fatigue,status->fatigued?&gold:&muted,.84f};
    for(unsigned i=0;i<_countof(effects);i++) {
        const ConditionEffect *effect=&effects[i];
        bool numeric=isfinite(effect->points) && fabsf(effect->points)>=.05f && fabsf(effect->points)<10000.f;
        if(!numeric && !effect->active) continue;
        if(numeric) swprintf(effect_text[i],_countof(effect_text[i]),L"%+.1f  %ls",effect->points,effect->title);
        lines[line_count++]=(StatusLine){numeric?effect_text[i]:effect->title,
            numeric?(effect->points<0.f?&coral:&green):effect->active,.80f};
    }

    if(plagued || infected) {
        if(plagued) swprintf(infection,_countof(infection),L"%ls",BM_TEXT(L"Blood Plague",L"Kraujo maras"));
        else swprintf(infection,_countof(infection),BM_TEXT(L"Infection %.0f%%",L"Infekcija %.0f%%"),
            100.f*fminf(sickness/maximum,1.f));
        lines[line_count++]=(StatusLine){infection,&coral,.84f};
    }
    uint8_t encumbered=3;
    bool show_load=copy(encumbrance+0x110,&encumbered,1) && encumbered<=2;
    if(show_load) {
        static const wchar_t *const load_en[]={L"Light",L"Medium",L"Heavy"};
        static const wchar_t *const load_lt[]={L"Lengva",L"Vidutinė",L"Sunki"};
        const wchar_t *const *load=BM_TEXT(load_en,load_lt);
        static const Color *const colors[]={&green,&yellow,&red};
        swprintf(load_text,_countof(load_text),L"%ls  %ls",BM_TEXT(L"Traveling load",L"Nešamas svoris"),load[encumbered]);
        lines[line_count++]=(StatusLine){load_text,colors[encumbered],.84f};
    }
    const wchar_t *heading=BM_TEXT(L"SURVIVOR STATUS",L"VEIKĖJO BŪKLĖ");
    static ULONGLONG measured;
    static float widest,heading_width,status_line_height;
    static unsigned flags;
    unsigned measure_flags=(plagued?1u:0u)|(infected?2u:0u)|(4u<<(show_load?encumbered:3));
    if(measured!=status->sampled || measure_flags!=flags) {
        status_line_height=16.f;
        widest=0.f;
        heading_width=text_width(hud,heading,&status_line_height)*.91f;
        for(size_t i=0;i<line_count;i++) {
            const wchar_t *text=infected && lines[i].text==infection?
                BM_TEXT(L"Infection 100%",L"Infekcija 100%"):lines[i].text;
            widest=fmaxf(widest,text_width(hud,text,&status_line_height)*lines[i].size);
        }
        measured=status->sampled;
        flags=measure_flags;
    }
    const float padding=16.f, gap=13.f, step=widest+gap;
    float requested_height=height*conditions_height/scale;
    float width_units=fminf(width/scale,fmaxf(fmaxf(widest,heading_width)+padding,
        conditions_width>0.f?width*conditions_width/scale:226.f));
    float line_step=status_line_height+1.f;
    size_t row_limit=conditions_height>0.f?
        (size_t)fmaxf(1.f,floorf((requested_height-26.f)/line_step)):line_count+1;
    size_t columns=conditions_width>0.f || conditions_height>0.f?
        flow_columns(line_count,width_units,width/scale,step,padding-gap,row_limit):1;
    if(columns>1) width_units=fmaxf(width_units,columns*step+padding-gap);
    size_t rows=(line_count+columns-1)/columns;
    float box_w=width_units*scale,box_h=fmaxf(requested_height,26.f+rows*line_step)*scale;
    float y=bm_hud_clamp(height*.62f-box_h,height-box_h);
    bm_hud_place(BM_HUD_CONDITIONS,width,height,box_w,box_h,&x,&y);
    if(layout.editing) rect(hud,&card,x,y,box_w,box_h);
    x+=8.f*scale;
    y+=5.f*scale;
    label(hud,heading,&white,x,y,.91f*scale);
    y+=19.f*scale;
    for(size_t i=0;i<line_count;i++)
        label(hud,lines[i].text,lines[i].ink,x+(i/rows)*step*scale,
              y+(i%rows)*line_step*scale,lines[i].size*scale);
    float remaining=NAN;
    const wchar_t *timer=BM_TEXT(L"Infection",L"Infekcija");
    if(plagued) {
        timer=BM_TEXT(L"Blood Plague",L"Kraujo maras");
        remaining=((GetDuration)(game+0x1d4890))(character,0.f);
        exposure=(Exposure){0};
    } else if(infected) {
        float progress=fminf(sickness/maximum,1.f);
        float now=((GetFloat)(game+0x1dae4e0))(hud);
        if(exposure.character!=character || now<exposure.time)
            exposure=(Exposure){character,progress,now,NAN};
        if(now-exposure.time>=.75f) {
            float gain=progress-exposure.progress;
            // Infection from individual hits has no fixed deadline. Estimate only
            // during increasing exposure and clear the estimate when it stops.
            float eta=gain>.0005f?(1.f-progress)*(now-exposure.time)/gain:NAN;
            exposure=(Exposure){character,progress,now,eta};
        }
        remaining=exposure.eta;
        if(!isfinite(remaining)) return;
    } else {
        exposure=(Exposure){0};
        return;
    }
    if(!isfinite(remaining) || remaining<0.f || remaining>86400.f) return;
    int seconds=(int)ceilf(remaining);
    wchar_t time[80];
    swprintf(time,_countof(time),L"%ls   %d:%02d",timer,seconds/60,seconds%60);
    float timer_x=height*.047f+31*base_scale,timer_y=height*.644f;
    float timer_scale=base_scale*bm_hud_zoom(BM_HUD_INFECTION);
    bm_hud_place(BM_HUD_INFECTION,width,height,175.f*timer_scale,21.f*timer_scale,&timer_x,&timer_y);
    label(hud,time,plagued?&coral:&gold,timer_x,timer_y,.92f*timer_scale);
}

static void __fastcall draw(uintptr_t hud)
{
    uintptr_t pc=pointer(pointer(game+0x470c690)+0x30);
    // Some companion PostRender callbacks run after this draw returns.
    // Keep only their source filter active on this thread until the next HUD.
    masked_canvas=0;
    filter=0;
    if(pc && pointer(hud+0x360)==pc && pointer(pointer(pc+0xb58)+0xba0)){
        if(!menu_initialized) find_mods();
        layout.hidden=off(ALL)||off(MODS);
        base_visible=!off(BASE);
        set_visibility(hud,pointer(game+0x4726808),(MakeName)(game+0x1135d10),
                       (HideHud)(game+0x82de80),(UnhideHud)(game+0x84b910));
        filter=off(ALL)?BIT(ALL):off(MODS)?COMPANIONS:hidden&COMPANIONS;
        if(filter) masked_canvas=pointer(pointer(hud+0x3a8)+0x248);
    }
    original_draw(hud);
    if(filter&BIT(ALL)) filter=COMPANIONS;
    if(!pc || pointer(hud+0x360)!=pc) return;
    uint8_t flags;
    if(!copy(hud+0x368,&flags,1) || (flags&6)!=2) {
        bm_access_frame(layout.window,layout.previous_proc,0,false);
        return;
    }
    uintptr_t actor=pointer(pc+0xb58),community=pointer(pc+0xb60);
    if(!pointer(actor+0xba0)) {
        bm_access_frame(layout.window,layout.previous_proc,0,false);
        return;
    }
    int viewport[2];
    if(!copy(pointer(hud+0x3a8)+0x40,viewport,sizeof(viewport)) ||
       viewport[0]<640 || viewport[1]<400) return;
    update_layout(viewport[0],viewport[1]);
    uintptr_t occupant=pointer(actor+0xbe0);
    bool in_vehicle=occupant && pointer(occupant+0x20)==actor && pointer(occupant+0x1e0);
    bm_access_frame(layout.window,layout.previous_proc,actor,!in_vehicle);
    drawing_menu_or_panels=true;
    if(!layout.hidden){
        if(community) draw_base(hud,community,viewport[0],viewport[1]);
        if(allowed(STATUS)) draw_conditions(hud,actor,viewport[0],viewport[1]);
        draw_layout_cursor(hud);
    }
    if(menu_open) draw_menu(hud,viewport[0],viewport[1]);
    drawing_menu_or_panels=false;
}

static bool supported(uintptr_t image)
{
    const IMAGE_DOS_HEADER *dos=(const void *)image;
    const IMAGE_NT_HEADERS64 *pe=(const void *)(image+dos->e_lfanew);
    return pe->FileHeader.TimeDateStamp==0x673c7aca && pe->OptionalHeader.SizeOfImage==0x4bb1000;
}

BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID reserved)
{
    (void)reserved;
    if(reason!=DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(module);
    wchar_t path[MAX_PATH];
    DWORD length=GetModuleFileNameW(NULL,path,_countof(path));
    const wchar_t *name=length && length<_countof(path)?wcsrchr(path,L'\\'):NULL;
    if(!name || _wcsicmp(name+1,L"StateOfDecay2-Win64-Shipping.exe")) return TRUE;
    game=(uintptr_t)GetModuleHandleW(NULL);
    if(!supported(game)) return TRUE;
    static const uint8_t prologue[]={0x40,0x53,0x48,0x83,0xec,0x60,0x48,0x8b,0xd9,0x48,0x81,0xc1,0xd8,0x03,0,0};
    original_draw=install_start_hook((void *)(game+0x1d59d60),prologue,sizeof(prologue),draw);
    if(original_draw) {
        static const uint8_t canvas_entry[]={0x40,0x53,0x48,0x81,0xec,0xa0,0,0,0,0x8b,0x42,0x10,0x48,0x8b,0xd9};
        submit_item=install_start_hook((void *)(game+0x2086830),canvas_entry,sizeof(canvas_entry),submit_visible);
        install_map();
        bm_access_initialize(game);
    }
    return TRUE;
}

