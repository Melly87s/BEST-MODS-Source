#define WIN32_LEAN_AND_MEAN
#include "AccessControls.h"
#include <string.h>

enum {
    KEY_STATE_IMPORT = 0x31823f8,
    LEFT_SHIFT_POLL_RETURN = 0x114923e,
    SEARCH_AUDIO_START = 0x20d720,
    CONTAINER_SEARCH_STATE = 0x404,
    CONTAINER_UNSEARCHED = 3,
    SEARCH_START_GRACE_MS = 240,
    SEARCH_TIMEOUT_MS = 20000,
};

typedef SHORT (WINAPI *KeyState)(int);
typedef void (__fastcall *SearchAudio)(uintptr_t,uintptr_t);
void *install_start_hook(void *,const uint8_t *,size_t,void *);

static uintptr_t game, survivor, container;
static KeyState original_key_state;
static SearchAudio original_search_audio;
static HWND input_window;
static WNDPROC original_window_proc;
static wchar_t settings_path[MAX_PATH];
static ULONGLONG last_frame, search_start, search_release_at;
static LPARAM sprint_press, search_press;
static volatile LONG sprint_latched;
static bool ready, sprint_enabled, search_enabled, on_foot, search_armed;
static bool eat_sprint_up, eat_search_up;

static bool read_value(uintptr_t address, void *out, size_t size)
{
    return address >= 65536 && ReadProcessMemory(GetCurrentProcess(),(void *)address,out,size,NULL);
}

static bool controls_active(HWND window)
{
    CURSORINFO cursor={.cbSize=sizeof(cursor)};
    return on_foot && window==input_window && window==GetForegroundWindow() &&
        GetTickCount64()-last_frame<250 &&
        GetAsyncKeyState(VK_MENU)>=0 &&
        GetCursorInfo(&cursor) && !(cursor.flags & CURSOR_SHOWING);
}

static void release_key(WPARAM key, LPARAM press)
{
    if(input_window && original_window_proc)
        CallWindowProcW(original_window_proc,input_window,WM_KEYUP,key,
                        (press & 0x01ff0000) | 0xc0000001);
}

static void end_sprint(void)
{
    if(InterlockedExchange(&sprint_latched,0)) release_key(VK_SHIFT,sprint_press);
}

static void end_search(void)
{
    bool deferred=search_release_at!=0;
    search_release_at=0;
    search_armed=false;
    container=0;
    if(deferred) release_key('E',search_press);
}

static SHORT WINAPI key_state(int key)
{
    SHORT state=original_key_state(key);
    if(key==VK_LSHIFT && (uintptr_t)__builtin_return_address(0)==game+LEFT_SHIFT_POLL_RETURN &&
       InterlockedCompareExchange(&sprint_latched,0,0))
        return state | (SHORT)0x8000;
    return state;
}

static void __fastcall search_audio(uintptr_t target, uintptr_t searching_survivor)
{
    int state=0;
    if(search_armed && searching_survivor==survivor &&
       GetWindowThreadProcessId(input_window,NULL)==GetCurrentThreadId() &&
       GetTickCount64()-search_start<SEARCH_TIMEOUT_MS &&
       read_value(target+CONTAINER_SEARCH_STATE,&state,sizeof(state)) &&
       state==CONTAINER_UNSEARCHED) container=target;
    original_search_audio(target,searching_survivor);
}

void bm_access_initialize(uintptr_t image)
{
    game=image;
    static const uint8_t shift_poll[]={0xff,0x15,0xba,0x91,0x03,0x02,0x66,0x85,0xc7};
    static const uint8_t search_entry[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,
                                         0x48,0x8b,0xf9,0x48,0x8b,0xda};
    KeyState *slot=(void *)(game+KEY_STATE_IMPORT);
    if(!memcmp((const void *)(game+LEFT_SHIFT_POLL_RETURN-6),shift_poll,sizeof(shift_poll)) && *slot==GetKeyState) {
        DWORD protection;
        if(VirtualProtect(slot,sizeof(*slot),PAGE_READWRITE,&protection)) {
            original_key_state=*slot;
            InterlockedExchangePointer((void *volatile *)slot,key_state);
            VirtualProtect(slot,sizeof(*slot),protection,&protection);
        }
    }
    original_search_audio=install_start_hook((void *)(game+SEARCH_AUDIO_START),search_entry,
                                              sizeof(search_entry),search_audio);
}

static void load_settings(void)
{
    static const wchar_t suffix[]=L"\\StateOfDecay2\\Saved\\BEST MODS Accessibility.ini";
    DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",settings_path,_countof(settings_path));
    if(length && length+_countof(suffix)<=_countof(settings_path)) {
        memcpy(settings_path+length,suffix,sizeof(suffix));
        sprint_enabled=original_key_state &&
            GetPrivateProfileIntW(L"Controls",L"SprintToggle",0,settings_path)!=0;
        search_enabled=original_search_audio &&
            GetPrivateProfileIntW(L"Controls",L"LootToggle",0,settings_path)!=0;
    } else {
        settings_path[0]=0;
    }
    ready=true;
}

void bm_access_frame(HWND window, WNDPROC original, uintptr_t actor, bool can_move)
{
    if(!window || !original) return;
    if(input_window && (input_window!=window || survivor!=actor)) {
        end_sprint();
        end_search();
    }
    input_window=window;
    original_window_proc=original;
    survivor=actor;
    on_foot=can_move;
    last_frame=GetTickCount64();
    if(!ready && controls_active(window)) load_settings();
    if(!controls_active(window)) {
        end_sprint();
        end_search();
        return;
    }
    if(search_release_at) {
        int state=0;
        if(last_frame-search_start>=SEARCH_TIMEOUT_MS ||
           (container && (!read_value(container+CONTAINER_SEARCH_STATE,&state,sizeof(state)) ||
                          state!=CONTAINER_UNSEARCHED)) ||
           (!container && last_frame>=search_release_at)) end_search();
    }
}

static bool left_shift(WPARAM key, LPARAM details)
{
    return key==VK_LSHIFT || (key==VK_SHIFT &&
        MapVirtualKeyW((UINT)((details>>16)&0xff),MAPVK_VSC_TO_VK_EX)==VK_LSHIFT);
}

bool bm_access_message(HWND window, UINT message, WPARAM key, LPARAM details)
{
    if(!ready || window!=input_window) return false;
    if(message==WM_KILLFOCUS || message==WM_CANCELMODE || message==WM_NCDESTROY ||
       (message==WM_ACTIVATEAPP && !key)) {
        end_sprint();
        end_search();
        eat_sprint_up=eat_search_up=false;
        return false;
    }
    bool down=message==WM_KEYDOWN, up=message==WM_KEYUP;
    bool repeat=(details & 0x40000000)!=0;
    bool shift=(down || up) && left_shift(key,details);
    if(up && shift && eat_sprint_up) { eat_sprint_up=false; return true; }
    if(up && key=='E' && eat_search_up) { eat_search_up=false; return true; }
    if(!controls_active(window)) {
        end_sprint();
        end_search();
        return false;
    }
    if(down && (key==VK_ESCAPE || key==VK_TAB || key=='M' || key=='I' || key=='O' || key=='B')) {
        end_sprint();
        end_search();
    }
    if(GetAsyncKeyState(VK_CONTROL)<0 || GetAsyncKeyState(VK_MENU)<0) return false;
    if(sprint_enabled && shift && !search_armed) {
        if(down && !repeat) {
            if(InterlockedCompareExchange(&sprint_latched,0,0)) {
                end_sprint();
                eat_sprint_up=true;
                return true;
            }
            sprint_press=details;
            InterlockedExchange(&sprint_latched,1);
        } else if(InterlockedCompareExchange(&sprint_latched,0,0) || eat_sprint_up) {
            return true;
        }
    }
    if(search_enabled && key=='E') {
        if(down && !repeat) {
            if(search_release_at) {
                end_search();
                eat_search_up=true;
                return true;
            }
            end_sprint();
            search_armed=true;
            search_press=details;
            search_start=GetTickCount64();
        } else if(up && search_armed) {
            ULONGLONG now=GetTickCount64(), grace=search_start+SEARCH_START_GRACE_MS;
            if(container || now<grace) {
                search_release_at=now<grace?grace:now;
                return true;
            }
            end_search();
        } else if(down && eat_search_up) {
            return true;
        }
    }
    return false;
}

int bm_access_state(bool sprint)
{
    if(!ready || (sprint?!original_key_state:!original_search_audio)) return -1;
    return sprint?sprint_enabled:search_enabled;
}

void bm_access_toggle(bool sprint)
{
    if(bm_access_state(sprint)<0) return;
    bool *enabled=sprint?&sprint_enabled:&search_enabled;
    *enabled=!*enabled;
    if(sprint) end_sprint(); else end_search();
    if(settings_path[0])
        WritePrivateProfileStringW(L"Controls",sprint?L"SprintToggle":L"LootToggle",
                                   *enabled?L"1":L"0",settings_path);
}
