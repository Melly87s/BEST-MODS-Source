#ifndef BEST_MODS_SCREEN_H
#define BEST_MODS_SCREEN_H
#include <stdint.h>
#include <stdbool.h>

// Bit positions are persisted. The first four match the game's HideHud parameters.
enum { NOTICE, TIPS, SUBS, OTHER, MAP, MODS, BASE, STATUS, CLOCK, XP, VEHICLE,
       DOT, CYCLE, PARTY, MASTERY, ALL, SPRINT, LOOT, RESET, INFO, RPG, LANGUAGE, LIGHT,
       FLASH, COLLECTION, TRUCK, SUPPLY, SMART, ROWS };
#define BIT(n) (1u<<(n))
static unsigned hidden;
static bool menu_open,menu_initialized,map_ready;
static unsigned tab,selected;
static const unsigned tabs[][10]={
    {ALL,MAP,SUBS,NOTICE,TIPS,OTHER,MODS,SPRINT,LOOT,RESET},
    {BASE,STATUS,CLOCK,XP,VEHICLE,DOT,CYCLE,PARTY,MASTERY},
    {INFO,RPG,LANGUAGE,LIGHT,FLASH,COLLECTION,TRUCK,SUPPLY,SMART}
};
static const unsigned lengths[]={10,9,9};
static bool off(unsigned id){return (hidden&BIT(id))!=0;}
static bool allowed(unsigned id){return !off(ALL) && !off(MODS) && !off(id);}
static wchar_t settings[MAX_PATH];
static bool installed[ROWS],disabled[ROWS];
typedef struct {uintptr_t start,end;} ModuleRange;
static ModuleRange sources[ROWS];
static bool is_source(uintptr_t address,unsigned id){
    return address>=sources[id].start && address<sources[id].end;
}
static CanvasDrawItem submit_item;
static _Thread_local uintptr_t masked_canvas;
static _Thread_local unsigned filter;
static _Thread_local bool drawing_menu_or_panels;
#define COMPANIONS ((BIT(MASTERY+1)-1)&~(BIT(CLOCK)-1))

// Only inspect callers while filtering individual modules on this HUD canvas.
// Stop at the nearest companion so chained dispatchers keep their own settings.
static bool suppressed(void){
    if(filter&BIT(ALL)) return true;
    void *frames[12];
    USHORT count=CaptureStackBackTrace(0,12,frames,NULL);
    for(unsigned i=0;i<count;i++)
        for(unsigned id=CLOCK;id<=MASTERY;id++)
            if(is_source((uintptr_t)frames[i],id)) return (filter&BIT(id))!=0;
    return false;
}
static void __fastcall submit_visible(uintptr_t canvas,void *item){
    if(!drawing_menu_or_panels && masked_canvas && canvas==masked_canvas && suppressed()) return;
    submit_item(canvas,item);
}

// Each request is owned by this mod. The engine merges it with other hide requests.
typedef uint64_t *(__fastcall *MakeName)(uint64_t *,const char *,int);
typedef void (__fastcall *HideHud)(uintptr_t,uint64_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef void (__fastcall *UnhideHud)(uintptr_t,uint64_t,bool);
static uint64_t request_key;
static uintptr_t active_world,active_hud;
static unsigned applied;
static void set_visibility(uintptr_t hud,uintptr_t world,MakeName make_name,HideHud hide,UnhideHud restore)
{
    if(!world || !hud) return;
    unsigned mask=off(ALL)?15:hidden&15;
    if(active_world==world && active_hud==hud && mask==applied) return;
    if(mask && !request_key) make_name(&request_key,"BestModsCleanScreen",1);
    if(request_key && applied) restore(hud,request_key,false);
    if(mask && request_key) hide(hud,request_key,mask&1,(mask>>1)&1,(mask>>2)&1,(mask>>3)&1);
    applied=mask;
    active_hud=hud;
    active_world=world;
}

// Reproduce the verified GetShowMinimap getter without modifying game preferences.
static bool __fastcall show_map(uintptr_t context){
    if(off(ALL)||off(MAP)) return false;
    uintptr_t owner=((GameObjectGetter)(game+0x409f20))(context);
    if(!owner) return false;
    uintptr_t prefs=((GameObjectGetter)(game+0x40c360))(owner);
    return *(const uint8_t *)(prefs+0xa7)!=0;
}
static void install_map(void){
    // Both calls are RIP-relative. Replace this complete getter, never relocate it.
    static const uint8_t expected[]={0x48,0x83,0xec,0x28,0xe8,0x17,0x94,0xd6,0xff,
      0x48,0x8b,0xc8,0xe8,0x4f,0xb8,0xd6,0xff,0x0f,0xb6,0x80,0xa7,0,0,0,0x48,0x83,0xc4,0x28,0xc3};
    uint8_t *entry=(uint8_t *)(game+0x6a0b00);
    if(memcmp(entry,expected,sizeof(expected))) return;
    uint8_t jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
    uintptr_t target=(uintptr_t)show_map;
    memcpy(jump+2,&target,8);
    DWORD previous;
    if(!VirtualProtect(entry,sizeof(jump),PAGE_EXECUTE_READWRITE,&previous)) return;
    memcpy(entry,jump,sizeof(jump));
    FlushInstructionCache(GetCurrentProcess(),entry,sizeof(jump));
    VirtualProtect(entry,sizeof(jump),previous,&previous);
    map_ready=true;
}
#endif
