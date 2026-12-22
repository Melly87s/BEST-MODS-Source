#include <tlhelp32.h>
static const wchar_t *names[ROWS]={
 L"Notifications",L"Help tips",L"Subtitles",L"Other game HUD",L"Minimap",L"BEST MODS HUD",
 L"Base Info",L"Survivor Status",L"Analog In-Game Clock",L"Survivor Playtime, MMORPG XP and Leveling",
 L"Vehicle Capacity and Damage Indicators",L"Precision Dot Crosshair",L"Natural Day and Night Cycle",L"Follower Commands",L"RPG / Weapon Mastery",
 L"All HUD",L"Sprint toggle",L"Search toggle",L"Show all HUD",L"Better UI HUD Information",
 L"Survivor Specialization Rewards",L"Lithuanian Localization",L"Better Home Light with electricity",
 L"Wide LED Flashlight",L"No HUD Collection",L"Cybertruck",L"Survivor Supply Expeditions",L"Smarter NPC"
};
static const wchar_t *lt_names[]={
 L"Pranešimai",L"Patarimai",L"Subtitrai",L"Kiti žaidimo HUD elementai",L"Mini žemėlapis",L"BEST MODS HUD",
 L"Bazės duomenys",L"Išgyvenusiojo būklė"
};
static const wchar_t *markers[ROWS]={
 [CLOCK]=L"BEST MODS - Analog Clock.ini",[XP]=L"BEST MODS - Survivor Experience",
 [VEHICLE]=L"TRUNK %d/%d",[DOT]=L"BEST MODS - Precision Dot Crosshair.log",
 [CYCLE]=L"BEST MODS - Natural Day and Night Cycle.ini",[PARTY]=L"BEST MODS - Follower Commands",
 [MASTERY]=L"BEST MODS Weapon Mastery.bin",[RPG]=L"BEST MODS RPG Benefits",[SUPPLY]=L"BEST MODS - Survivor Supply Expeditions",
 [TRUCK]=L"BEST MODS - Cybertruck",[SMART]=L"BEST MODS - Smarter NPC"
};
static bool vehicle_pak;
static void find_mods(void){
    // Scan read-only strings of local game modules on initialization only.
    wchar_t exe[MAX_PATH];
    DWORD length=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!length || length>=MAX_PATH) return;
    wchar_t *filename=wcsrchr(exe,L'\\');
    if(!filename) return;
    HANDLE list=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,GetCurrentProcessId());
    MODULEENTRY32W m={.dwSize=sizeof(m)};
    if(list!=INVALID_HANDLE_VALUE){
        for(BOOL ok=Module32FirstW(list,&m);ok;ok=Module32NextW(list,&m)){
            uintptr_t start=(uintptr_t)m.modBaseAddr;
            if(start==game ||
               _wcsnicmp(exe,m.szExePath,filename-exe+1) || m.modBaseSize>16000000) continue;
            if((uintptr_t)find_mods>=start && (uintptr_t)find_mods<start+m.modBaseSize) continue;
            IMAGE_DOS_HEADER dos;
            IMAGE_NT_HEADERS64 nt;
            if(!copy(start,&dos,sizeof(dos)) || !copy(start+dos.e_lfanew,&nt,sizeof(nt))) continue;
            for(unsigned j=0;j<nt.FileHeader.NumberOfSections;j++){
                IMAGE_SECTION_HEADER sec;
                if(!copy(start+dos.e_lfanew+sizeof(nt)+j*sizeof(sec),&sec,sizeof(sec)) ||
                   memcmp(sec.Name,".rdata",6) || sec.Misc.VirtualSize>4000000) continue;
                size_t bytes=sec.Misc.VirtualSize;
                wchar_t *data=malloc(bytes);
                if(data && copy(start+sec.VirtualAddress,data,bytes)){
                    for(unsigned id=0;id<ROWS;id++){
                        if(!markers[id]) continue;
                        size_t size=wcslen(markers[id])*2;
                        for(size_t n=0;n+size<=bytes;n+=2)
                            if(data[n/2]==markers[id][0] && !memcmp(data+n/2,markers[id],size)){
                                installed[id]=true;
                                sources[id]=(ModuleRange){start,start+m.modBaseSize};
                                break;
                            }
                    }
                }
                free(data);
            }
        }
        CloseHandle(list);
    }
    installed[INFO]=true;
    wchar_t root[MAX_PATH],path[MAX_PATH+128];
    length=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(length && length<MAX_PATH){
        const unsigned paks[]={RPG,LANGUAGE,LIGHT,FLASH,TRUCK,SUPPLY,SMART,VEHICLE};
        for(unsigned n=0;n<_countof(paks);n++){
            unsigned id=paks[n];
            swprintf(path,_countof(path),L"%ls\\StateOfDecay2\\Saved\\Paks\\BEST MODS - %ls_P.pak",root,names[id]);
            bool present=GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
            if(id==VEHICLE) vehicle_pak=present;
            else installed[id]|=present;
            wcscat(path,L".bestmods-disabled");
            disabled[id]=!installed[id] && GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
        }
        if(length+60<MAX_PATH){
            swprintf(settings,MAX_PATH,L"%ls\\StateOfDecay2\\Saved\\BEST MODS Accessibility.ini",root);
            hidden=GetPrivateProfileIntW(L"HUD",L"HiddenMask",0,settings)&(BIT(ALL+1)-1);
        }
    }
    installed[COLLECTION]=installed[CLOCK]&&installed[XP]&&installed[VEHICLE]&&installed[DOT]&&installed[CYCLE];
    menu_initialized=true;
}
static void save_hud(void){
    wchar_t value[24];
    swprintf(value,_countof(value),L"%u",hidden);
    if(settings[0]) WritePrivateProfileStringW(L"HUD",L"HiddenMask",value,settings);
}
static bool available(unsigned id){
    if(id==MAP) return map_ready;
    if(id==SPRINT || id==LOOT) return bm_access_state(id==SPRINT)>=0;
    if(id>=CLOCK && id<=MASTERY) return installed[id] && submit_item;
    return id<INFO;
}
static void choose(unsigned id){
    if(!available(id)) return;
    if(id==SPRINT || id==LOOT){bm_access_toggle(id==SPRINT);return;}
    if(id==RESET) hidden=0;
    else {
        hidden^=BIT(id);
        if(id!=ALL) hidden&=~BIT(ALL);
        if(id>=BASE && id<=MASTERY) hidden&=~BIT(MODS);
    }
    save_hud();
    if(id==ALL || id==RESET) menu_open=false;
}
static bool menu_message(HWND window,UINT msg,WPARAM key,LPARAM details){
    static bool captured[256];
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_NCDESTROY){
        menu_open=false; memset(captured,0,sizeof(captured));return false;
    }
    if(msg==WM_KEYUP && key<256 && captured[key]){captured[key]=false;return true;}
    if(msg!=WM_KEYDOWN || key>=256 || window!=GetForegroundWindow()) return false;
    if(key==VK_F5){
        if(!menu_initialized || GetAsyncKeyState(VK_MENU)<0 || GetAsyncKeyState(VK_CONTROL)<0 ||
           (!menu_open && GetTickCount64()-layout_frame>500)) return false;
    } else if(!menu_open || (key!=VK_ESCAPE && key!=VK_UP && key!=VK_DOWN && key!=VK_LEFT &&
                              key!=VK_RIGHT && key!=VK_RETURN)) return false;
    captured[key]=true;
    if(details&(1L<<30)) return true;
    if(key==VK_F5){
        menu_open=!menu_open;
        if(menu_open){tab=selected=0;}
    } else if(key==VK_ESCAPE) menu_open=false;
    else if(key==VK_LEFT || key==VK_RIGHT){tab=(tab+(key==VK_LEFT?2:1))%3;selected=0;}
    else if(key==VK_DOWN || key==VK_UP) selected=(selected+(key==VK_UP?lengths[tab]-1:1))%lengths[tab];
    else choose(tabs[tab][selected]);
    return true;
}

static const wchar_t *row_name(unsigned id){
    if(best_mods_is_lithuanian()){
        if(id<_countof(lt_names)) return lt_names[id];
        if(id==ALL) return L"Visas HUD";
        if(id==RESET) return L"Rodyti visą HUD";
        if(id==SPRINT) return L"Bėgimas vienu paspaudimu";
        if(id==LOOT) return L"Apieškojimas vienu paspaudimu";
    }
    return names[id];
}
static const wchar_t *status_text(unsigned id,const Color **ink){
    *ink=&muted;
    if(id==RESET){*ink=&gold;return BM_TEXT(L"Restore",L"Atkurti");}
    if(id==VEHICLE && vehicle_pak && !installed[id]) return BM_TEXT(L"PAK only",L"Tik PAK");
    if(disabled[id]) return BM_TEXT(L"Disabled",L"Išjungta");
    if(((id>=CLOCK && id<=MASTERY)||id>=INFO) && !installed[id]) return BM_TEXT(L"Not installed",L"Neįdiegta");
    if(id==COLLECTION || id==INFO || id==RPG) return BM_TEXT(L"Installed",L"Įdiegta");
    if(id>=INFO) return BM_TEXT(L"No HUD",L"Be HUD");
    if(!available(id)) return BM_TEXT(L"Unavailable",L"Nepasiekiama");
    bool on=id==SPRINT || id==LOOT ? bm_access_state(id==SPRINT)>0 : !off(id);
    *ink=on?&green:&coral;
    if((id==ALL && on && hidden) || (id==MODS && on && (hidden&(COMPANIONS|BIT(BASE)|BIT(STATUS))))){*ink=&gold;return BM_TEXT(L"Custom",L"Pasirinkta");}
    return on?BM_TEXT(L"ON",L"ĮJ."):BM_TEXT(L"OFF",L"IŠJ.");
}
static void fit_label(uintptr_t hud,const wchar_t *s,const Color *ink,float x,float y,float scale,float width){
    float size=fminf(scale,width/fmaxf(1.f,text_width(hud,s,NULL)));
    label(hud,s,ink,x,y,size);
}
static void draw_menu(uintptr_t hud,int w,int h){
    float s=fminf(w/760.f,h/632.f),x=(w-706*s)*.5f,y=(h-584*s)*.5f;
    const Color backing={.012f,.02f,.022f,.98f}, highlight={.16f,.12f,.055f,.99f};
    rect(hud,&backing,x,y,706*s,584*s);
    rect(hud,&gold,x,y,706*s,3*s);
    label(hud,L"BEST MODS",&gold,x+22*s,y+17*s,1.35f*s);
    label(hud,BM_TEXT(L"HUD & CONTROLS",L"HUD IR VALDYMAS"),&white,x+222*s,y+19*s,1.15f*s);
    const wchar_t *titles[]={BM_TEXT(L"GAME",L"ŽAIDIMAS"),L"BEST MODS HUD",BM_TEXT(L"OTHER MODS",L"KITI MODAI")};
    for(unsigned i=0;i<3;i++){
        label(hud,titles[i],tab==i?&gold:&muted,x+(24+224*i)*s,y+64*s,1.f*s);
        if(tab==i) rect(hud,&gold,x+(22+224*i)*s,y+92*s,204*s,2*s);
    }
    for(unsigned i=0;i<lengths[tab];i++){
        unsigned id=tabs[tab][i]; float top=y+(105+40*i)*s;
        if(i==selected){
            rect(hud,&highlight,x+12*s,top,682*s,38*s);
            rect(hud,&gold,x+12*s,top,4*s,38*s);
        }
        const Color *ink;
        const wchar_t *state=status_text(id,&ink);
        fit_label(hud,row_name(id),i==selected?&gold:&white,x+26*s,top+8*s,1.07f*s,475*s);
        fit_label(hud,state,ink,x+518*s,top+8*s,1.05f*s,162*s);
    }
    const wchar_t *note=off(ALL)?BM_TEXT(L"All HUD is off. Your individual settings are saved.",L"Visas HUD paslėptas. Atskiros parinktys išsaugotos."):
        tab==2?BM_TEXT(L"Installation status only. This menu does not uninstall mods.",L"Rodoma diegimo būsena. Čia modų pašalinti negalima."):
        tab==1 && off(MODS)?BM_TEXT(L"BEST MODS HUD is off. Changing a row enables the group.",L"BEST MODS HUD paslėptas. Keičiant eilutę grupė įjungiama."):
        tab==1?BM_TEXT(L"These switches affect the display only.",L"Jungikliai keičia tik rodymą ekrane."):
        BM_TEXT(L"All HUD keeps your choices. Show all HUD clears the filters.",L"Visas HUD išsaugo parinktis. Rodyti visą HUD panaikina filtrus.");
    fit_label(hud,note,&muted,x+24*s,y+511*s,.91f*s,658*s);
    fit_label(hud,BM_TEXT(L"Left / Right   Tabs      Up / Down   Select      Enter   Change      F5   Close",
        L"Kairė / dešinė   Skiltys     Aukštyn / žemyn   Rinktis     Enter   Keisti     F5   Uždaryti"),
        &gold,x+24*s,y+548*s,.9f*s,658*s);
}
