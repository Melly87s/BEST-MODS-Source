#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS Better UI HUD Information/HudLayout.h"
#include <d3d11.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <wchar.h>
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"

typedef unsigned char byte;
typedef struct { float x,y; } Vec2;
typedef struct { float r,g,b,a; } Color;
typedef struct { wchar_t *data; int count, capacity; } FString;
typedef enum { PROFILE_AUTO, PROFILE_STANDARD, PROFILE_TRUMBULL, PROFILE_VALKYRIE } VisualProfile;
typedef struct { float sunrise, daytime, evening, night; } PhaseTimes;
typedef enum { PHASE_NIGHT, PHASE_SUNRISE, PHASE_DAY, PHASE_EVENING } LightPhase;
typedef struct { const wchar_t *label, *label_lt; Color color; } PhaseStyle;
typedef void (__fastcall *ProcessEvent)(void*,void*,void*);
typedef HRESULT (WINAPI *CreateDeviceProc)(IDXGIAdapter*,D3D_DRIVER_TYPE,HMODULE,UINT,const D3D_FEATURE_LEVEL*,UINT,UINT,ID3D11Device**,D3D_FEATURE_LEVEL*,ID3D11DeviceContext**);
static HMODULE this_module, real_module;
static CreateDeviceProc create_device;
static INIT_ONCE real_once=INIT_ONCE_STATIC_INIT;
static uintptr_t game_base, names;
static ProcessEvent original_event;
static void *draw_line_fn,*draw_text_fn,*draw_polygon_fn,*font;
static int canvas_offset;
static wchar_t log_path[MAX_PATH],settings_path[MAX_PATH];
static LONG draw_logged;
static uintptr_t clock_controller;
static volatile LONG visual_profile = PROFILE_STANDARD;
static const PhaseTimes phase_times[] = {
    [PROFILE_STANDARD] = {5.5f, 6.0f, 18.5f, 19.0f},
    [PROFILE_TRUMBULL] = {6.0f, 6.5f, 18.5f, 19.0f},
    [PROFILE_VALKYRIE] = {4.0f, 5.5f, 18.0f, 19.0f},
};
static PhaseTimes display_phase_times(VisualProfile profile) {
    PhaseTimes times=phase_times[profile];
    // Show the gradual lighting transitions before the stock night blend.
    times.sunrise-=1.0f;
    times.evening-=1.0f;
    return times;
}
static float center_fraction=.18f, diameter_fraction=.09f;
static int bottom_margin=10;
static int drawing;
static const Color white={.94f,.94f,.89f,1}, silver={.67f,.72f,.77f,1};
static const PhaseStyle phase_styles[] = {
    [PHASE_NIGHT]   = {L"NIGHT",   L"NAKTIS",   {.18f,.43f,.95f,1}},
    [PHASE_SUNRISE] = {L"SUNRISE", L"SAULĖTEKIS", {.99f,.46f,.23f,1}},
    [PHASE_DAY]     = {L"DAY",     L"DIENA",    {.98f,.77f,.20f,1}},
    [PHASE_EVENING] = {L"EVENING", L"VAKARAS",  {.40f,.40f,.40f,1}},
};

static int readable(uintptr_t address,size_t size) {
    MEMORY_BASIC_INFORMATION info;
    if(address<65536 || !VirtualQuery((void*)address,&info,sizeof(info))) return 0;
    if(info.State!=MEM_COMMIT || (info.Protect&(PAGE_NOACCESS|PAGE_GUARD))) return 0;
    return address+size>=address && address+size<=(uintptr_t)info.BaseAddress+info.RegionSize;
}
static uintptr_t pointer(uintptr_t address) {
    return readable(address,8)?*(uintptr_t*)address:0;
}
static int integer(uintptr_t address) {
    return readable(address,4)?*(int*)address:0;
}
static float number(uintptr_t address) {
    return readable(address,4)?*(float*)address:NAN;
}
static void log_message(const char *message) {
    FILE *file=_wfopen(log_path,L"a");
    if(file) { fprintf(file,"%s\n",message);fclose(file); }
}
static const char *object_name(uintptr_t object) {
    int offset=integer(object+0x18);
    if(offset<0) return "";
    if(offset<0x1000) offset=integer(game_base+0x4629460+(unsigned)offset*4);
    uintptr_t at=names+(unsigned)offset+8;
    if(!readable(at,128)) return "";
    return (const char*)at;
}
static uintptr_t field(uintptr_t type,const char *name) {
    for(int parent=0;type && parent<40;parent++,type=pointer(type+0x30)) {
        uintptr_t child=pointer(type+0x38);
        for(int count=0;child && count<4096;count++,child=pointer(child+0x28)) {
            if(!strncmp(object_name(child),name,128)) return child;
        }
    }
    return 0;
}
static int property(uintptr_t object,const char *name) {
    uintptr_t found=field(pointer(object+0x10),name);
    return found?integer(found+0x50):0;
}
static uintptr_t controller(void) {
    uintptr_t local=pointer(game_base+0x470c690);
    return pointer(local+0x30);
}
static uintptr_t time_component(uintptr_t pc) {
    uintptr_t community=pointer(pc+0xb60);
    return pointer(community+0x1a0);
}
static VisualProfile profile_for(const char *name) {
    char lower[128];
    size_t size=strnlen(name,sizeof(lower)-1);
    for(size_t i=0;i<size;i++) {
        char c=name[i];
        lower[i]=c>='A'&&c<='Z'?(char)(c-'A'+'a'):c;
    }
    lower[size]=0;
    if(strstr(lower,"valk")||strstr(lower,"faustite")) return PROFILE_VALKYRIE;
    if(strstr(lower,"heartland")||strstr(lower,"trumbull")||
       strstr(lower,"danburite")||strstr(lower,"daybreak")) return PROFILE_TRUMBULL;
    if(strstr(lower,"amethyst")||strstr(lower,"basalt")||strstr(lower,"copper"))
        return PROFILE_STANDARD;
    return PROFILE_AUTO;
}
static VisualProfile profile_from_outer_chain(uintptr_t object) {
    for(int depth=0;object && depth<12;depth++,object=pointer(object+0x20)) {
        VisualProfile profile=profile_for(object_name(object));
        if(profile!=PROFILE_AUTO) return profile;
    }
    return PROFILE_AUTO;
}
static VisualProfile configured_profile(uintptr_t pc) {
    wchar_t setting[32];
    GetPrivateProfileStringW(L"Clock",L"VisualProfile",L"Auto",setting,32,settings_path);
    if(!_wcsicmp(setting,L"Standard")) return PROFILE_STANDARD;
    if(!_wcsicmp(setting,L"Trumbull")) return PROFILE_TRUMBULL;
    if(!_wcsicmp(setting,L"Valkyrie")) return PROFILE_VALKYRIE;

    uintptr_t time=time_component(pc);
    VisualProfile profile=profile_from_outer_chain(pc);
    if(profile==PROFILE_AUTO) profile=profile_from_outer_chain(time);
    if(profile==PROFILE_AUTO) {
        uintptr_t owner=pointer(time+0x20);
        profile=profile_for(object_name(pointer(owner+0x10)));
    }
    return profile!=PROFILE_AUTO?profile:PROFILE_STANDARD;
}
static LightPhase phase_at(PhaseTimes times,float hours) {
    if(hours<times.sunrise||hours>=times.night) return PHASE_NIGHT;
    if(hours<times.daytime) return PHASE_SUNRISE;
    if(hours<times.evening) return PHASE_DAY;
    return PHASE_EVENING;
}
static void invoke(void *object,void *function,void *params) {
    if(object && function) ((ProcessEvent)(game_base+0x11ff660))(object,function,params);
}
static void line(void *hud,float x1,float y1,float x2,float y2,Color color,float thickness) {
    struct { float x1,y1,x2,y2; Color color;float thickness; } args={x1,y1,x2,y2,color,thickness};
    invoke(hud,draw_line_fn,&args);
}
static void text(void *hud,const wchar_t *value,float x,float y,Color color,float scale) {
    struct { FString value; Color color;float x,y;void *font;float scale;byte scaled;byte padding[3]; } args;
    memset(&args,0,sizeof(args));
    args.value.data=(wchar_t*)value;
    args.value.count=args.value.capacity=(int)wcslen(value)+1;
    args.color=color;args.x=x;args.y=y;args.font=font;args.scale=scale;
    invoke(hud,draw_text_fn,&args);
}
static Vec2 radial(float cx,float cy,float r,float angle) {
    double radians=angle*3.141592653589793/180.;
    Vec2 p={cx+r*(float)sin(radians),cy-r*(float)cos(radians)};
    return p;
}
static float dial_angle(float hours) {
    return hours*15.f;
}
static void phase_arc(void *hud,float cx,float cy,float r,float start,float end,LightPhase phase,float width) {
    Color color=phase_styles[phase].color;
    Vec2 a=radial(cx,cy,r,dial_angle(start));
    while(start<end) {
        start=fminf(start+.5f,end);
        Vec2 b=radial(cx,cy,r,dial_angle(start));
        line(hud,a.x,a.y,b.x,b.y,color,width);
        a=b;
    }
}
static void draw_phase_ring(void *hud,float cx,float cy,float r,PhaseTimes phase,float width) {
    phase_arc(hud,cx,cy,r,0,phase.sunrise,PHASE_NIGHT,width);
    phase_arc(hud,cx,cy,r,phase.sunrise,phase.daytime,PHASE_SUNRISE,width);
    phase_arc(hud,cx,cy,r,phase.daytime,phase.evening,PHASE_DAY,width);
    phase_arc(hud,cx,cy,r,phase.evening,phase.night,PHASE_EVENING,width);
    phase_arc(hud,cx,cy,r,phase.night,24,PHASE_NIGHT,width);
}
static void centered_text(void *hud,const wchar_t *value,float cx,float y,Color color,float scale) {
    /* The engine SmallFont has an approximately seven-pixel average glyph width. */
    text(hud,value,cx-(float)wcslen(value)*3.5f*scale,y,color,scale);
}
static void render_clock(void *hud,int width,int height) {
    if(bm_hud_hidden()) return;
    uintptr_t pc=controller();
    if(!pc || pc!=clock_controller) return;
    uintptr_t time=time_component(pc);
    float hours=number(time+0x11c)/100.f;
    float visual_hours=number(time+0x120)/100.f;
    if(!isfinite(hours)||hours<0||hours>=24) hours=visual_hours;
    if(!isfinite(visual_hours)||visual_hours<0||visual_hours>=24) visual_hours=hours;
    if(!isfinite(hours) || hours<0 || hours>=24 || width<320 || height<240) return;
    const PhaseTimes phase=display_phase_times(InterlockedCompareExchange(&visual_profile,0,0));
    const PhaseStyle *style=&phase_styles[phase_at(phase,visual_hours)];
    uintptr_t canvas=pointer((uintptr_t)hud+canvas_offset);
    if(!canvas) return;
    float diameter=fmaxf(48,height*diameter_fraction)*bm_hud_zoom(BM_HUD_CLOCK),r=diameter*.5f;
    float cx=width*center_fraction;
    float cy=height-bottom_margin-35-r;
    float x=cx-r,y=cy-r-20.f;
    bm_hud_place(BM_HUD_CLOCK,width,height,diameter,diameter+48.f,&x,&y);
    cx=x+r;
    cy=y+r+20.f;
    if(draw_polygon_fn) {
        struct { void *texture;Vec2 center,radius;int sides;Color color; } args;
        memset(&args,0,sizeof(args));
        args.center=(Vec2){cx,cy};args.radius=(Vec2){r-2,r-2};args.sides=64;
        args.color=(Color){.025f,.035f,.045f,.86f};
        invoke((void*)canvas,draw_polygon_fn,&args);
    }
    float ring_width=fmaxf(2,diameter*.025f);
    draw_phase_ring(hud,cx,cy,r,phase,ring_width);
    for(int i=0;i<24;i++) {
        float angle=dial_angle((float)i);
        float inner=i%6==0?.84f:.89f;
        Vec2 a=radial(cx,cy,r*inner,angle),b=radial(cx,cy,r*.93f,angle);
        line(hud,a.x,a.y,b.x,b.y,white,1);
    }
    float font_scale=fmaxf(.62f,diameter/110.f);
    centered_text(hud,L"00",cx,cy-r*.78f,white,font_scale);
    centered_text(hud,L"06",cx+r*.65f,cy-5*font_scale,white,font_scale);
    centered_text(hud,L"12",cx,cy+r*.50f,white,font_scale);
    centered_text(hud,L"18",cx-r*.65f,cy-5*font_scale,white,font_scale);
    Vec2 hour=radial(cx,cy,r*.43f,dial_angle(hours)),minute=radial(cx,cy,r*.67f,(hours-floorf(hours))*360);
    line(hud,cx,cy,hour.x,hour.y,white,fmaxf(2,diameter*.032f));
    line(hud,cx,cy,minute.x,minute.y,silver,fmaxf(1.5f,diameter*.023f));
    float visual_angle=dial_angle(visual_hours);
    Vec2 marker_in=radial(cx,cy,r-ring_width,visual_angle);
    Vec2 marker_out=radial(cx,cy,r+ring_width,visual_angle);
    line(hud,marker_in.x,marker_in.y,marker_out.x,marker_out.y,white,2);
    int minutes=((int)(hours*60))%1440;
    wchar_t digital[16];
    swprintf(digital,16,L"%02d:%02d",minutes/60,minutes%60);
    float digital_scale=fmaxf(1.0f,diameter/68.f);
    centered_text(hud,digital,cx,cy+r+3,white,digital_scale);
    centered_text(hud,BM_TEXT(style->label,style->label_lt),cx,cy-r-18,style->color,1.0f);
    if(InterlockedCompareExchange(&draw_logged,1,0)==0) {
        char message[160];
        snprintf(message,sizeof(message),"Clock rendered in HUD. Game time %.4f, visual time %.4f, viewport %d x %d.",hours,visual_hours,width,height);
        log_message(message);
    }
}
static void __fastcall hud_event(void *object,void *function,void *params) {
    original_event(object,function,params);
    if(drawing || !params || strcmp(object_name((uintptr_t)function),"ReceiveDrawHUD")) return;
    int width=((int*)params)[0],height=((int*)params)[1];
    drawing=1;
    render_clock(object,width,height);
    drawing=0;
}
static DWORD WINAPI initialize_clock(void *unused) {
    (void)unused;
    game_base=(uintptr_t)GetModuleHandleW(NULL);
    if((unsigned)integer(game_base+0xe8)!=0xd54624b7) {
        log_message("Unsupported executable. Expected final Steam build 16535856.");
        return 0;
    }
    uintptr_t last_table=0;
    VisualProfile logged_profile=PROFILE_AUTO;
    for(;;) {
        names=pointer(game_base+0x4629dc8);
        uintptr_t pc=controller();
        uintptr_t player_class=pointer(pc+0x10);
        int is_game_controller=0;
        for(int parent=0;player_class && parent<30;parent++,player_class=pointer(player_class+0x30)) {
            if(!strcmp(object_name(player_class),"DaytonPlayerController")) { is_game_controller=1;break; }
        }
        if(is_game_controller) {
            VisualProfile profile=configured_profile(pc);
            InterlockedExchange(&visual_profile,profile);
            if(logged_profile!=profile) {
                char message[128];
                const PhaseTimes phase=display_phase_times(profile);
                snprintf(message,sizeof(message),"Visual profile %d. Dawn %.2f, day %.2f, dusk %.2f, night %.2f.",
                    profile,phase.sunrise,phase.daytime,phase.evening,phase.night);
                log_message(message);
                logged_profile=profile;
            }
        }
        clock_controller=is_game_controller?pc:0;
        int hud_offset=property(pc,"MyHUD");
        uintptr_t hud=hud_offset?pointer(pc+hud_offset):0;
        uintptr_t table=pointer(hud);
        if(hud && table && names && table!=last_table) {
            uintptr_t klass=pointer(hud+0x10);
            uintptr_t line_fn=field(klass,"DrawLine"),text_fn=field(klass,"DrawText");
            int canvas=property(hud,"Canvas");
            uintptr_t engine=pointer(game_base+0x4724520);
            uintptr_t canvas_property=field(klass,"Canvas");
            uintptr_t canvas_class=pointer(canvas_property+0x78);
            uintptr_t polygon_fn=field(canvas_class,"K2_DrawPolygon");
            int font_offset=property(engine,"SmallFont");
            uintptr_t small_font=font_offset?pointer(engine+font_offset):0;
            uintptr_t old=pointer(table+53*8);
            if(line_fn && text_fn && canvas && small_font && old==game_base+0x1af19e0) {
                draw_line_fn=(void*)line_fn;draw_text_fn=(void*)text_fn;
                draw_polygon_fn=(void*)polygon_fn;canvas_offset=canvas;font=(void*)small_font;
                original_event=(ProcessEvent)old;
                DWORD protection;
                if(VirtualProtect((void*)(table+53*8),8,PAGE_READWRITE,&protection)) {
                    InterlockedExchangePointer((void*volatile*)(table+53*8),(void*)hud_event);
                    VirtualProtect((void*)(table+53*8),8,protection,&protection);
                    last_table=table;
                    log_message("Native HUD clock installed. Original HUD event dispatch preserved.");
                }
            } else if(old==(uintptr_t)hud_event) last_table=table;
        }
        center_fraction=GetPrivateProfileIntW(L"Clock",L"CenterXPermille",180,settings_path)/1000.f;
        diameter_fraction=GetPrivateProfileIntW(L"Clock",L"DiameterPermille",90,settings_path)/1000.f;
        bottom_margin=GetPrivateProfileIntW(L"Clock",L"BottomMarginPixels",10,settings_path);
        Sleep(1000);
    }
}
static BOOL CALLBACK load_real(PINIT_ONCE once,PVOID parameter,PVOID *context) {
    (void)once;(void)parameter;(void)context;
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path,MAX_PATH);
    wcscat(path,L"\\d3d11.dll");
    real_module=LoadLibraryW(path);
    if(real_module) create_device=(CreateDeviceProc)GetProcAddress(real_module,"D3D11CreateDevice");
    return TRUE;
}
__declspec(dllexport) HRESULT WINAPI BestModsCreateDevice(
    IDXGIAdapter *adapter,D3D_DRIVER_TYPE type,HMODULE software,UINT flags,
    const D3D_FEATURE_LEVEL *levels,UINT count,UINT sdk,ID3D11Device **device,
    D3D_FEATURE_LEVEL *feature,ID3D11DeviceContext **context) {
    InitOnceExecuteOnce(&real_once,load_real,NULL,NULL);
    if(!create_device) return E_FAIL;
    return create_device(adapter,type,software,flags,levels,count,sdk,device,feature,context);
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID reserved) {
    (void)reserved;
    if(reason==DLL_PROCESS_ATTACH) {
        this_module=module;
        GetModuleFileNameW(module,log_path,MAX_PATH);
        wchar_t *end=wcsrchr(log_path,L'\\');
        if(end) end[1]=0;
        wcscpy(settings_path,log_path);
        wcscat(log_path,L"BEST MODS - Analog Clock.log");
        wcscat(settings_path,L"BEST MODS - Analog Clock.ini");
        center_fraction=GetPrivateProfileIntW(L"Clock",L"CenterXPermille",180,settings_path)/1000.f;
        diameter_fraction=GetPrivateProfileIntW(L"Clock",L"DiameterPermille",90,settings_path)/1000.f;
        bottom_margin=GetPrivateProfileIntW(L"Clock",L"BottomMarginPixels",10,settings_path);
        log_message("BEST MODS native analog clock 1.0.7 loaded.");
        HANDLE worker=CreateThread(NULL,0,initialize_clock,NULL,0,NULL);
        if(worker) CloseHandle(worker);
    }
    return TRUE;
}


