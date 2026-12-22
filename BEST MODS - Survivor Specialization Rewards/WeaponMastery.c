#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../BEST MODS - Lithuanian Localization/ModLanguage.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

typedef enum {
    PISTOLS, AUTOMATICS, RIFLES, SHOTGUNS, LAUNCHERS, CROSSBOWS,
    BLUNT, BLADED, HEAVY_MELEE, FAMILY_COUNT
} WeaponFamily;
typedef struct { uint32_t survivor; uint32_t xp[FAMILY_COUNT]; } MasteryRecord;
typedef struct { const wchar_t *data; int count, capacity; } GameString;
typedef struct { float r,g,b,a; } Color;
typedef bool (__fastcall *ConsumeAmmo)(uintptr_t, uintptr_t, int);
typedef void (__fastcall *MeleeUse)(uintptr_t, uintptr_t, bool, int);
typedef void (__fastcall *ReadStat)(uintptr_t, uintptr_t, float *);
typedef uintptr_t (__fastcall *GetEquipped)(uintptr_t);
typedef void (__fastcall *HudPostRender)(uintptr_t);
typedef void (__fastcall *HudRect)(uintptr_t,const Color *,float,float,float,float);
typedef void (__fastcall *HudText)(uintptr_t,const GameString *,const Color *,float,float,uintptr_t,float,bool);

static const wchar_t *const family_name[] = {
    L"Pistols", L"Automatics", L"Rifles / Snipers", L"Shotguns", L"Launchers", L"Crossbows",
    L"Blunt", L"Bladed", L"Heavy melee",
};
static const wchar_t *const family_name_lt[] = {
    L"Pistoletai", L"Automatai", L"Šautuvai / snaip.", L"Lygiavamzdžiai", L"Svaidytuvai", L"Arbaletai",
    L"Buki", L"Ašmeniniai", L"Sunkūs artimieji",
};
static const uint32_t rank_xp[] = {10, 30, 65, 115, 185, 280, 400};
static const uint8_t ammo_prologue[] = {0x40,0x53,0x57,0x41,0x56,0x48,0x83,0xec,0x50,0x48,0x8b,0xd9};
static const uint8_t melee_prologue[] = {0x48,0x89,0x5c,0x24,0x20,0x57,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0xa0,0,0,0};
static const uint8_t stat_prologue[] = {0x48,0x8b,0x42,0x20,0x45,0x33,0xc9,0x48,0x85,0xc0,0x41,0x0f,0x95,0xc1};
static const uint8_t hud_prologue[] = {0x40,0x55,0x57,0x48,0x8d,0x6c,0x24,0xb1,0x48,0x81,0xec,0xc8,0,0,0};
static uintptr_t game;
static ConsumeAmmo original_ammo;
static MeleeUse original_melee;
static ReadStat original_reload, original_sway, original_spread_min, original_spread_max;
static HudPostRender original_hud;
static SRWLOCK lock=SRWLOCK_INIT;
static MasteryRecord saved[2048];
static unsigned used;
static unsigned generation, persisted;
static wchar_t path[MAX_PATH], temporary[MAX_PATH];

void *install_start_hook(void *, const uint8_t *, size_t, void *);

static bool read_game(uintptr_t address, void *to, size_t size)
{
    return address>=65536 && ReadProcessMemory(GetCurrentProcess(),(const void *)address,to,size,NULL);
}

static uintptr_t pointer(uintptr_t address)
{
    uintptr_t result=0;
    return read_game(address,&result,sizeof(result))?result:0;
}

static uintptr_t pawn(void)
{
    return pointer(pointer(pointer(game+0x470c690)+0x30)+0xb58);
}

static uint32_t survivor_id(uintptr_t actor)
{
    uint32_t id=0;
    uintptr_t character=pointer(pointer(actor+0xba0)+0x190);
    if(!read_game(character+0x368,&id,sizeof(id)) || id==UINT32_MAX) return 0;
    return id;
}

static WeaponFamily family_of(uintptr_t item)
{
    uint8_t type=0;
    uintptr_t definition=pointer(pointer(item+0x68)+0x100);
    if(!read_game(definition+0x3f9,&type,1)) return FAMILY_COUNT;
    switch(type) {
    case 1: return RIFLES;
    case 2: case 3: return PISTOLS;
    case 4: case 5: return AUTOMATICS;
    case 6: case 7: return SHOTGUNS;
    case 8: return LAUNCHERS;
    case 9: return CROSSBOWS;
    default: return FAMILY_COUNT;
    }
}

static MasteryRecord *find_record(uint32_t id)
{
    for(unsigned i=0;i<used;i++)
        if(saved[i].survivor==id) return &saved[i];
    return NULL;
}

static unsigned rank_for(uint32_t xp)
{
    unsigned rank=0;
    while(rank<_countof(rank_xp) && xp>=rank_xp[rank]) rank++;
    return rank;
}

static unsigned reload_percent(WeaponFamily family,unsigned rank)
{
    if(!rank) return 0;
    unsigned floor=family==CROSSBOWS?50:25;
    return floor+(floor*(rank-1)+3)/6;
}

static void add_xp(uintptr_t actor,WeaponFamily family,unsigned amount)
{
    if(!actor || actor!=pawn() || family>=FAMILY_COUNT) return;
    uint32_t id=survivor_id(actor);
    if(!id) return;
    AcquireSRWLockExclusive(&lock);
    MasteryRecord *progress=find_record(id);
    if(!progress && used<_countof(saved)) {
        progress=&saved[used++];
        progress->survivor=id;
    }
    if(progress && progress->xp[family]<=UINT32_MAX-amount) {
        progress->xp[family]+=amount;
        generation++;
    }
    ReleaseSRWLockExclusive(&lock);
}

static bool __fastcall award_shot(uintptr_t item,uintptr_t actor,int rounds)
{
    bool consumed=original_ammo(item,actor,rounds);
    if(consumed && actor && actor==pawn() && rounds>=1 && rounds<=32)
        add_xp(actor,family_of(item),(unsigned)rounds);
    return consumed;
}

static void __fastcall award_melee_hit(uintptr_t item,uintptr_t actor,bool finisher,int modifier)
{
    uint8_t type;
    if(actor && actor==pawn() && read_game(pointer(item+0xf8)+0x110,&type,1) && type<3)
        add_xp(actor,(WeaponFamily)(BLUNT+type),1);
    original_melee(item,actor,finisher,modifier);
}

static unsigned equipped_rank(uintptr_t stats,WeaponFamily *family)
{
    uintptr_t actor=pawn();
    if(!pointer(actor+0xbc0)) return 0;
    uintptr_t equipped=((GetEquipped)(game+0x4f6d40))(actor);
    uintptr_t weapon=pointer(equipped+0x70);
    if(!weapon || pointer(weapon+0x28)!=stats) return 0;
    *family=family_of(equipped);
    if(*family>=FAMILY_COUNT) return 0;
    uint32_t id=survivor_id(actor);
    AcquireSRWLockShared(&lock);
    MasteryRecord *progress=find_record(id);
    unsigned rank=progress?rank_for(progress->xp[*family]):0;
    ReleaseSRWLockShared(&lock);
    return rank;
}

static void __fastcall read_reload(uintptr_t stats,uintptr_t frame,float *out)
{
    original_reload(stats,frame,out);
    WeaponFamily family=FAMILY_COUNT;
    unsigned rank=equipped_rank(stats,&family);
    if(rank && out && isfinite(*out) && *out>0)
        *out/=(1.f+reload_percent(family,rank)/100.f);
}

static void accuracy(ReadStat stock,uintptr_t stats,uintptr_t frame,float *out)
{
    stock(stats,frame,out);
    WeaponFamily family=FAMILY_COUNT;
    unsigned rank=equipped_rank(stats,&family);
    if(rank && out && isfinite(*out) && *out>0) *out*=1.f-.025f*rank;
}

static void __fastcall read_sway(uintptr_t stats,uintptr_t frame,float *out)
{ accuracy(original_sway,stats,frame,out); }
static void __fastcall read_spread_min(uintptr_t stats,uintptr_t frame,float *out)
{ accuracy(original_spread_min,stats,frame,out); }
static void __fastcall read_spread_max(uintptr_t stats,uintptr_t frame,float *out)
{ accuracy(original_spread_max,stats,frame,out); }

static void draw_label(uintptr_t hud,const wchar_t *value,const Color *color,float x,float y,float scale)
{
    int length=(int)wcslen(value)+1;
    GameString text={value,length,length};
    const Color shadow={0.f,0.f,0.f,.93f};
    HudText draw=(HudText)(game+0x1d5a690);
    draw(hud,&text,&shadow,x+1.1f*scale,y+1.2f*scale,0,scale,false);
    draw(hud,&text,color,x+.65f*scale,y,0,scale,false);
    draw(hud,&text,color,x,y,0,scale,false);
}

static void __fastcall draw_mastery(uintptr_t hud)
{
    original_hud(hud);
    uintptr_t pc=pointer(pointer(game+0x470c690)+0x30);
    if(!pc || pointer(hud+0x360)!=pc) return;
    uintptr_t ui=pointer(pc+0x9b0);
    uint8_t open_mode=0;
    uintptr_t character=pointer(ui+0x3a0);
    if(!character || !read_game(ui+0x251,&open_mode,1) || open_mode!=4) return;
    uint32_t id=0;
    int viewport[2];
    if(!read_game(character+0x368,&id,sizeof(id)) || !id || id==UINT32_MAX ||
       !read_game(pointer(hud+0x3a8)+0x40,viewport,sizeof(viewport)) ||
       viewport[0]<640 || viewport[1]<400) return;
    uint32_t xp[FAMILY_COUNT]={0};
    AcquireSRWLockShared(&lock);
    MasteryRecord *progress=find_record(id);
    if(progress) memcpy(xp,progress->xp,sizeof(xp));
    ReleaseSRWLockShared(&lock);
    const Color panel={.06f,.043f,.03f,.94f}, accent={.98f,.75f,.40f,1.f};
    const Color text={.96f,.90f,.77f,1.f}, track={.23f,.19f,.15f,1.f};
    float s=fminf(viewport[1]/1080.f,viewport[0]/1500.f);
    float width=350.f*s,x=viewport[0]*.785f-width,y=viewport[1]*.524f;
    HudRect rect=(HudRect)(game+0x1d5a330);
    rect(hud,&panel,x,y,width,232*s);
    rect(hud,&accent,x,y,2*s,232*s);
    draw_label(hud,BM_TEXT(L"WEAPON MASTERY",L"GINKLŲ MEISTRIŠKUMAS"),&accent,x+12*s,y+8*s,1.10f*s);
    for(unsigned i=0;i<FAMILY_COUNT;i++) {
        wchar_t line[80];
        unsigned level=rank_for(xp[i]);
        float row=y+(40+i*20)*s;
        draw_label(hud,BM_TEXT(family_name[i],family_name_lt[i]),&text,x+12*s,row,.85f*s);
        if(level==_countof(rank_xp)) wcscpy(line,BM_TEXT(L"MAX",L"MAKS."));
        else swprintf(line,_countof(line),L"%u / %u XP",xp[i],rank_xp[level]);
        draw_label(hud,line,&text,x+143*s,row,.85f*s);
        uint32_t floor=level?rank_xp[level-1]:0;
        float ratio=level==_countof(rank_xp)?1.f:(float)(xp[i]-floor)/(rank_xp[level]-floor);
        rect(hud,&track,x+264*s,row+7*s,70*s,3*s);
        if(ratio>0) rect(hud,&accent,x+264*s,row+7*s,70*s*ratio,3*s);
    }
}

static DWORD WINAPI persist_xp(void *unused)
{
    (void)unused;
    static MasteryRecord snapshot[_countof(saved)];
    for(;;) {
        Sleep(700);
        AcquireSRWLockShared(&lock);
        unsigned revision=generation;
        unsigned count=used;
        if(revision!=persisted) memcpy(snapshot,saved,count*sizeof(snapshot[0]));
        ReleaseSRWLockShared(&lock);
        if(revision==persisted) continue;
        FILE *file=_wfopen(temporary,L"wb");
        if(!file) continue;
        bool ok=fwrite("BMXP2\0\0\0",1,8,file)==8 &&
                fwrite(snapshot,sizeof(snapshot[0]),count,file)==count;
        ok=fclose(file)==0 && ok;
        if(ok && MoveFileExW(temporary,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) persisted=revision;
    }
}

void install_weapon_mastery(uintptr_t image)
{
    game=image;
    wchar_t relative[]=L"\\StateOfDecay2\\Saved\\BEST MODS Weapon Mastery.bin";
    DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",path,_countof(path));
    if(!length || length+wcslen(relative)+5>=_countof(path)) return;
    wcscat(path,relative);
    wcscpy(temporary,path);
    wcscat(temporary,L".tmp");
    FILE *file=_wfopen(path,L"rb");
    if(file) {
        char header[8];
        if(fread(header,1,sizeof(header),file)==sizeof(header) && !memcmp(header,"BMXP2\0\0\0",8))
            used=(unsigned)fread(saved,sizeof(saved[0]),_countof(saved),file);
        fclose(file);
    }
    struct { unsigned address; const uint8_t *code; size_t length; } sites[]={
        {0x518110,ammo_prologue,sizeof(ammo_prologue)}, {0xac7700,stat_prologue,sizeof(stat_prologue)},
        {0x51d879,melee_prologue,sizeof(melee_prologue)},
        {0xacb7e0,stat_prologue,sizeof(stat_prologue)}, {0xacb800,stat_prologue,sizeof(stat_prologue)},
        {0xacc9c0,stat_prologue,sizeof(stat_prologue)},
    };
    for(unsigned i=0;i<_countof(sites);i++)
        if(memcmp((const void *)(game+sites[i].address),sites[i].code,sites[i].length)) return;
    original_ammo=install_start_hook((void *)(game+0x518110),ammo_prologue,sizeof(ammo_prologue),award_shot);
    if(!original_ammo) return;
    original_melee=install_start_hook((void *)(game+0x51d879),melee_prologue,sizeof(melee_prologue),award_melee_hit);
    original_reload=install_start_hook((void *)(game+0xac7700),stat_prologue,sizeof(stat_prologue),read_reload);
    original_spread_max=install_start_hook((void *)(game+0xacb7e0),stat_prologue,sizeof(stat_prologue),read_spread_max);
    original_spread_min=install_start_hook((void *)(game+0xacb800),stat_prologue,sizeof(stat_prologue),read_spread_min);
    original_sway=install_start_hook((void *)(game+0xacc9c0),stat_prologue,sizeof(stat_prologue),read_sway);
    original_hud=install_start_hook((void *)(game+0x1d6abe0),hud_prologue,sizeof(hud_prologue),draw_mastery);
    HANDLE worker=CreateThread(NULL,0,persist_xp,NULL,0,NULL);
    if(worker) CloseHandle(worker);
}
