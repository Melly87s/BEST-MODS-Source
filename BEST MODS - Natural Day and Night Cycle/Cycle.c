#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS Better UI HUD Information/HudLayout.h"
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const wchar_t config_name[] = L"BEST MODS - Natural Day and Night Cycle.ini";
static const wchar_t log_name[] = L"BEST MODS - Natural Day and Night Cycle.log";
static const float units_per_day = 2400.0f;

typedef void (*TickComponent)(void *, float, uint32_t, void *);
static TickComponent original_tick;
static double day_seconds;
static double night_seconds;
static wchar_t log_path[MAX_PATH];
static unsigned char *game_base;
static wchar_t settings_path[MAX_PATH];
typedef void (__fastcall *HudDraw)(uintptr_t);
typedef struct { const wchar_t *data; int count, capacity; } HudString;
typedef struct { float r,g,b,a; } HudColor;
typedef void (__fastcall *HudText)(uintptr_t, const HudString *, const HudColor *, float,float,uintptr_t,float,int);
typedef void (__fastcall *HudRect)(uintptr_t, const HudColor *,float,float,float,float);
static struct { uintptr_t table; HudDraw next; } menu_hooks[8];
static volatile LONG menu_hook_count;
static volatile LONG menu_open;
static double menu_minutes[2];
static unsigned menu_selection;
static int menu_error;
static SHORT last_menu_keys[6];
static const int menu_keys[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_ESCAPE};

static uintptr_t menu_pointer(uintptr_t address);

static int save_menu_minutes(void)
{
    wchar_t value[2][32], prior[32];
    const wchar_t *day=L"DayMinutes", *night=L"NightMinutes";
    GetPrivateProfileStringW(L"Cycle",day,L"",prior,_countof(prior),settings_path);
    for(unsigned i=0;i<2;++i) swprintf(value[i],_countof(value[i]),L"%.3f",menu_minutes[i]);
    if(!WritePrivateProfileStringW(L"Cycle",day,value[0],settings_path)) return 0;
    if(!WritePrivateProfileStringW(L"Cycle",night,value[1],settings_path)){
        WritePrivateProfileStringW(L"Cycle",day,*prior?prior:NULL,settings_path);
        return 0;
    }
    day_seconds=menu_minutes[0]*60.;
    night_seconds=menu_minutes[1]*60.;
    return 1;
}

static void menu_label(uintptr_t hud,const wchar_t *line,const HudColor *color,float x,float y,float scale)
{
    int length=(int)wcslen(line)+1;
    HudString text={line,length,length};
    ((HudText)(game_base+0x1d5a690))(hud,&text,color,x,y,0,scale,0);
}

enum {
    object_class_offset = 0x10,
    object_name_offset = 0x18,
    object_outer_offset = 0x20,
    visual_curve_offset = 0xf8,
    day_length_offset = 0x118,
    game_time_offset = 0x11c,
    daytime_start_offset = 0x124,
    daytime_end_offset = 0x128,
};

static void log_status(const char *message)
{
    FILE *file = _wfopen(log_path, L"a");
    if (file) {
        fprintf(file, "%s\n", message);
        fclose(file);
    }
}

static double read_minutes(const wchar_t *path, const wchar_t *key, double fallback)
{
    wchar_t value[64];
    DWORD length = GetPrivateProfileStringW(L"Cycle", key, L"", value, 64, path);
    wchar_t *end;
    double minutes = wcstod(value, &end);
    if (length == 63 || end == value || *end || !isfinite(minutes) ||
        minutes < 1.0 || minutes > 720.0) {
        return fallback;
    }
    return minutes;
}

static int readable(const void *address, size_t size)
{
    MEMORY_BASIC_INFORMATION info;
    uintptr_t start = (uintptr_t)address;
    return start >= 65536 && VirtualQuery(address, &info, sizeof(info)) &&
        info.State == MEM_COMMIT && !(info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
        start + size >= start && start + size <= (uintptr_t)info.BaseAddress + info.RegionSize;
}

static uintptr_t menu_pointer(uintptr_t address)
{
    return readable((void *)address,sizeof(uintptr_t))?*(uintptr_t *)address:0;
}

static void __fastcall draw_cycle_menu(uintptr_t hud)
{
    uintptr_t table=menu_pointer(hud);
    LONG count=InterlockedCompareExchange(&menu_hook_count,0,0);
    for(LONG i=0;i<count;++i){
        if(menu_hooks[i].table==table){menu_hooks[i].next(hud); break;}
    }
    if(!InterlockedCompareExchange(&menu_open,0,0)) return;
    if(bm_hud_hidden()) return;
    uintptr_t pc=menu_pointer(menu_pointer((uintptr_t)game_base+0x470c690)+0x30);
    if(!pc || menu_pointer(pc+0x3f0)!=hud) return;
    uintptr_t canvas=menu_pointer(hud+0x3a8);
    if(!readable((void *)(canvas+0x40),2*sizeof(int))) return;
    const int *size=(const int *)(canvas+0x40);
    if(size[0]<320 || size[1]<240) return;

    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if(pid!=GetCurrentProcessId()) return;
    for(unsigned i=0;i<_countof(menu_keys);++i){
        SHORT state=GetAsyncKeyState(menu_keys[i])&0x8000;
        int pressed=state && !last_menu_keys[i];
        last_menu_keys[i]=state;
        if(!pressed) continue;
        switch(i){
            case 0: case 1: menu_selection=1-menu_selection; break;
            case 2: menu_minutes[menu_selection]=fmax(1.,menu_minutes[menu_selection]-1.); break;
            case 3: menu_minutes[menu_selection]=fmin(720.,menu_minutes[menu_selection]+1.); break;
            case 4: menu_error=!save_menu_minutes(); if(!menu_error) InterlockedExchange(&menu_open,0); break;
            case 5: InterlockedExchange(&menu_open,0); break;
        }
    }
    if(!InterlockedCompareExchange(&menu_open,0,0)) return;
    const HudColor panel={.034f,.049f,.060f,.98f}, edge={.17f,.74f,.70f,1.f};
    const HudColor accent={.10f,.27f,.29f,1.f}, text={.92f,.94f,.92f,1.f};
    const HudColor muted={.62f,.72f,.76f,1.f}, warning={.96f,.58f,.35f,1.f};
    float s=fminf(size[0]/780.f,size[1]/610.f)*bm_hud_zoom(BM_HUD_CYCLE);
    float x=size[0]*.5f-202.f*s, y=size[1]*.5f-98.f*s;
    bm_hud_place(BM_HUD_CYCLE,size[0],size[1],404.f*s,196.f*s,&x,&y);
    HudRect rect=(HudRect)(game_base+0x1d5a330);
    rect(hud,&panel,x,y,404*s,196*s);
    rect(hud,&edge,x,y,404*s,2*s);
    menu_label(hud,L"BEST MODS Settings", &edge,x+19*s,y+15*s,1.18f*s);
    for(unsigned i=0;i<2;++i){
        float row=y+(52+39*i)*s;
        if(i==menu_selection) rect(hud,&accent,x+12*s,row-3*s,380*s,32*s);
        wchar_t value[36];
        swprintf(value,_countof(value),L"%.3f min",menu_minutes[i]);
        menu_label(hud,i?BM_TEXT(L"Night length",L"Nakties trukmė"):
                         BM_TEXT(L"Day length",L"Dienos trukmė"),&text,x+22*s,row,s);
        menu_label(hud,value,&text,x+270*s,row,s);
    }
    menu_label(hud,menu_error?BM_TEXT(L"Could not save settings.",L"Nepavyko išsaugoti nustatymų."):
        BM_TEXT(L"Arrows adjust    Enter applies    Esc cancels",L"Rodyklės keičia    Enter išsaugo    Esc atšaukia"),
               menu_error?&warning:&muted,x+19*s,y+156*s,.78f*s);
}

static int install_menu_draw(uintptr_t hud)
{
    uintptr_t table=menu_pointer(hud);
    void *volatile *slot=(void *volatile *)(table+200*sizeof(void *));
    void *next=(void *)menu_pointer((uintptr_t)slot);
    if(!next) return 0;
    LONG count=InterlockedCompareExchange(&menu_hook_count,0,0);
    if(next==(void *)draw_cycle_menu){
        for(LONG i=0;i<count;++i) if(menu_hooks[i].table==table) return 1;
        return 0;
    }
    if(count>=(LONG)_countof(menu_hooks)) return 0;
    DWORD protection;
    if(!VirtualProtect((void *)slot,sizeof(*slot),PAGE_READWRITE,&protection)) return 0;
    menu_hooks[count].table=table;
    menu_hooks[count].next=(HudDraw)next;
    InterlockedExchange(&menu_hook_count,count+1);
    int installed=InterlockedCompareExchangePointer(slot,(void *)draw_cycle_menu,next)==next;
    if(!installed) InterlockedExchange(&menu_hook_count,count);
    VirtualProtect((void *)slot,sizeof(*slot),protection,&protection);
    return installed;
}

static const char *object_name(const unsigned char *object)
{
    if (!readable(object, object_name_offset + sizeof(int32_t))) return "";
    int32_t index = *(const int32_t *)(object + object_name_offset);
    if (index >= 0 && index < 0x1000) {
        index = *(const int32_t *)(game_base + 0x4629460 + (size_t)index * 4);
    }
    uintptr_t names = *(const uintptr_t *)(game_base + 0x4629dc8);
    if (!names || index < 0) return "";
    const char *name = (const char *)(names + (uint32_t)index + 8);
    return readable(name, 64) ? name : "";
}

static int is_daybreak_component(const unsigned char *component)
{
    const unsigned char *owner = *(const unsigned char *const *)(component + object_outer_offset);
    if (!readable(owner, object_class_offset + sizeof(void *))) return 0;
    const unsigned char *type = *(const unsigned char *const *)(owner + object_class_offset);
    const char *name = object_name(type);
    return !strcmp(name, "DaybreakGameState_BP_C") || !strcmp(name, "DaybreakGameState");
}

// Map game time to elapsed seconds since midnight, then advance through
// dawn, dusk and midnight even when a frame crosses a phase boundary.
static double advance(double time, double delta, double dawn, double dusk,
                      double day, double night)
{
    double day_rate = (dusk - dawn) / day;
    double night_rate = (units_per_day - dusk + dawn) / night;
    double dawn_seconds = dawn / night_rate;
    double dusk_seconds = dawn_seconds + day;
    double elapsed;
    if (time < dawn) {
        elapsed = time / night_rate;
    } else if (time < dusk) {
        elapsed = dawn_seconds + (time - dawn) / day_rate;
    } else {
        elapsed = dusk_seconds + (time - dusk) / night_rate;
    }
    double next = fmod(elapsed + delta, day + night);
    double next_time;
    if (next < dawn_seconds) {
        next_time = next * night_rate;
    } else if (next < dusk_seconds) {
        next_time = dawn + (next - dawn_seconds) * day_rate;
    } else {
        next_time = dusk + (next - dusk_seconds) * night_rate;
    }
    return next_time - time + (next_time < time ? units_per_day : 0.0);
}

static void cycle_tick(void *self, float delta, uint32_t tick_type, void *tick_fn)
{
    unsigned char *component = self;
    float *day_length = (float *)(component + day_length_offset);
    float time = *(float *)(component + game_time_offset);
    float dawn = *(float *)(component + daytime_start_offset);
    float dusk = *(float *)(component + daytime_end_offset);
    float length = *day_length;
    if (!(isfinite(length) && delta > 0 && isfinite(delta) &&
          time >= 0 && time <= units_per_day &&
          dawn >= 0 && dusk > dawn && dusk < units_per_day)) {
        original_tick(self, delta, tick_type, tick_fn);
        return;
    }

    // A Daybreak game state disables clock advancement and maps its scripted
    // sunrise through a separate curve. Give only its own tick a running clock
    // and the identity visual mapping so it can display an entire cycle.
    static const void *last_scripted_component;
    static const void *last_scripted_owner;
    static int scripted_daybreak;
    int daybreak = 0;
    if (length <= 0) {
        const void *owner = *(void **)(component + object_outer_offset);
        if (component != last_scripted_component || owner != last_scripted_owner) {
            last_scripted_component = component;
            last_scripted_owner = owner;
            scripted_daybreak = is_daybreak_component(component);
        }
        daybreak = scripted_daybreak;
        if (!daybreak) {
            original_tick(self, delta, tick_type, tick_fn);
            return;
        }
    }

    // The native tick advances 40 units per delta second divided by DayLength.
    // It still owns events, the day/night flag, visual time and replication.
    double step = advance(time, delta, dawn, dusk, day_seconds, night_seconds);
    if (daybreak) {
        void **visual_curve = (void **)(component + visual_curve_offset);
        void *original_curve = *visual_curve;
        *day_length = 1.0f;
        *visual_curve = NULL;
        original_tick(self, (float)(step / 40.0), tick_type, tick_fn);
        *visual_curve = original_curve;
        *day_length = length;
        return;
    }
    original_tick(self, (float)(step * length / 40.0), tick_type, tick_fn);
}

static DWORD WINAPI initialize(LPVOID module)
{
    wchar_t config[MAX_PATH];
    DWORD size = GetModuleFileNameW(module, config, MAX_PATH);
    if (!size || size == MAX_PATH) return 0;
    wchar_t *leaf = wcsrchr(config, L'\\');
    if (!leaf || (leaf - config) + 1 + _countof(config_name) >= MAX_PATH) return 0;
    size_t folder_length = (size_t)(leaf - config) + 1;
    wmemcpy(log_path, config, folder_length);
    wcscpy(log_path + folder_length, log_name);
    wcscpy(config + folder_length, config_name);
    wcscpy(settings_path,config);

    unsigned char *game = (void *)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (void *)game;
    const IMAGE_NT_HEADERS64 *nt = (void *)(game + dos->e_lfanew);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.TimeDateStamp != 0x673c7aca ||
        nt->OptionalHeader.SizeOfImage != 0x4bb1000) {
        log_status("Cycle hook unavailable. This Steam executable build is unsupported.");
        return 0;
    }

    day_seconds = read_minutes(config, L"DayMinutes", 40.0) * 60.0;
    night_seconds = read_minutes(config, L"NightMinutes", 20.0) * 60.0;
    game_base = game;
    void **slot = (void **)(game + 0x34616d8);
    original_tick = (TickComponent)(game + 0x725ba0);
    if (*slot != (void *)original_tick) {
        log_status("Cycle hook unavailable. The time component vtable slot had an unexpected value.");
        return 0;
    }
    DWORD old_protection;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old_protection)) {
        log_status("Cycle hook unavailable. The time component vtable could not be updated.");
        return 0;
    }
    void *previous = InterlockedCompareExchangePointer(slot, (void *)cycle_tick, (void *)original_tick);
    DWORD ignored;
    VirtualProtect(slot, sizeof(*slot), old_protection, &ignored);
    if (previous != (void *)original_tick) {
        log_status("Cycle hook unavailable. Another mod changed the time component vtable.");
        return 0;
    }
    char status[160];
    snprintf(status, sizeof(status), "Cycle v1.2.0 loaded. Day %.3f min, night %.3f min.",
             day_seconds / 60.0, night_seconds / 60.0);
    log_status(status);
    int held=0;
    for(;;){
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        int down=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
        if(pid==GetCurrentProcessId() && down && !held){
            if(InterlockedCompareExchange(&menu_open,0,0)) InterlockedExchange(&menu_open,0);
            else{
                uintptr_t pc=menu_pointer(menu_pointer((uintptr_t)game_base+0x470c690)+0x30);
                uintptr_t hud=menu_pointer(pc+0x3f0);
                if(hud && install_menu_draw(hud)){
                    menu_minutes[0]=read_minutes(settings_path,L"DayMinutes",40.);
                    menu_minutes[1]=read_minutes(settings_path,L"NightMinutes",20.);
                    menu_selection=0;
                    menu_error=0;
                    for(unsigned i=0;i<_countof(menu_keys);++i) last_menu_keys[i]=GetAsyncKeyState(menu_keys[i])&0x8000;
                    InterlockedExchange(&menu_open,1);
                }
            }
        }
        held=down;
        Sleep(30);
    }
}

static INIT_ONCE load_winmm_once = INIT_ONCE_STATIC_INIT;
static HMODULE system_winmm;

static BOOL CALLBACK load_system_winmm(PINIT_ONCE once, PVOID param, PVOID *context)
{
    (void)once;
    (void)param;
    (void)context;
    wchar_t path[MAX_PATH];
    UINT size = GetSystemDirectoryW(path, MAX_PATH);
    if (size && size < MAX_PATH - _countof(L"\\winmm.dll")) {
        wcscpy(path + size, L"\\winmm.dll");
        system_winmm = LoadLibraryW(path);
    }
    return TRUE;
}

FARPROC resolve_winmm_export(const char *name)
{
    InitOnceExecuteOnce(&load_winmm_once, load_system_winmm, NULL, NULL);
    if (system_winmm) {
        FARPROC proc = GetProcAddress(system_winmm, name);
        if (proc) return proc;
    }
    SetLastError(ERROR_PROC_NOT_FOUND);
    return NULL;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t host[MAX_PATH];
        DWORD length = GetModuleFileNameW(NULL, host, MAX_PATH);
        if (length && length < MAX_PATH) {
            const wchar_t *leaf = wcsrchr(host, L'\\');
            if (leaf && !_wcsicmp(leaf + 1, L"StateOfDecay2-Win64-Shipping.exe")) {
                HANDLE thread = CreateThread(NULL, 0, initialize, instance, 0, NULL);
                if (thread) CloseHandle(thread);
            }
        }
    }
    return TRUE;
}
