/** @file
 * Preferences pages and shared navigation. */
#pragma once
namespace launch {
void View::overview(){
    const int selected=activePreset();
    label(L"Play preset",38,188,250,44,20,text,true);
    auto usual=defaults;
    usual["card.use"]=options["card.use"];
    if(selected<0)label(options==usual?L"Game defaults":L"Custom settings",640,188,168,44,15,accent,false,true);
    button(L"Get updates",820,192,140,34,getUpdates);
    const Text names[]={L"Arcade",L"Classic",L"PC Enhanced"};
    const Text details[]={L"Original picture and countdowns",L"Portrait with PC conveniences",L"Widescreen and smooth motion"};
    for(int i=0;i<3;++i){
        const int x=40+i*311;
        bool hot=target(x,238,298,79,[i]{applyOptions(presets[i]);});
        box(x,238,298,79,selected==i?0x403149:hot?0x302c3c:panel,7,selected==i||hot?accent:edge);
        Pen outline(color(selected==i?accent:muted),1.6f);
        if(i==0){
            const Point cabinet[]={{x+19,294},{x+19,283},{x+23,278},{x+23,265},{x+20,265},{x+20,259},
                {x+43,259},{x+43,265},{x+40,265},{x+40,278},{x+44,283},{x+44,294},{x+19,294}};
            g.DrawLines(&outline,cabinet,INT(std::size(cabinet)));
            g.DrawLine(&outline,x+23,265,x+40,265);g.DrawLine(&outline,x+23,278,x+40,278);
            g.DrawLine(&outline,x+19,283,x+44,283);
        }else{
            int half=i==1?10:16;
            g.DrawRectangle(&outline,x+31-half,i==1?260:266,2*half,i==1?27:21);
            g.DrawLine(&outline,x+31,287,x+31,293);g.DrawLine(&outline,x+23,293,x+39,293);
        }
        label(names[i],x+57,247,207,29,19,text,true);
        label(details[i],x+57,275,238,29,14,muted);
        if(selected==i)icon(0xe73e,x+260,249,30,27,18,accent);
    }
    label(L"Game files",38,337,300,40,20,text,true);
    const Text folders[]={L"4.71 Base",L"4.74 Update",L"Switch Songs"};
    const Text hints[]={L"Choose the 4.71 folder containing data",L"Choose the update folder containing stage and model",
        L"Choose the Switch songs folder containing pack.ini"};
    for(int i=0;i<FOLDERS;++i){
        const int y=380+i*45,h=38;
        const auto which=DataFolder(i);
        auto path=paths[folderKeys[i]].wstring();
        bool ready=i==FOLDER_BASE?baseOK:i==FOLDER_UPDATE?updateOK:switchOK;
        label(folders[i],40,y,122,h,17,text,true);
        label(i?L"Optional":L"Required",160,y,88,h,14,muted);
        int w=i&&!path.empty()?664:710;
        bool hot=target(250,y,w,h,[which]{browse(which);});
        box(250,y,w,h,hot?panel:field,5,hot?accent:edge);
        icon(ready?0xe73e:path.empty()&&i?0xe710:0xe7ba,257,y,34,h,17,ready?good:i&&path.empty()?muted:warn);
        if(!ready&&!path.empty())path=L"Check folder   ·   "+path;
        if(path.empty())path=hints[i];
        label(path,299,y,w-96,h,16,ready?text:muted);
        icon(0xe838,250+w-43,y,40,h,18,hot?accent:text);
        if(w<710)button(L"×",923,y,37,h,[which]{browse(which,true);},false,20);
    }
    box(40,521,920,1,edge);
    label(L"Audio output",38,537,280,44,20,text,true);
    segments(481,540,482,41,{L"Standard",L"Modern",L"Exclusive"},options["sound.way"],[](int i){setOption("sound.way",i);});
}
void View::picture(){
    label(L"Sharpness",40,197,250,42,18,text,true);
    segments(480,200,483,38,{L"Arcade",L"Sharp",L"Sharper"},options["picture.scale"]-1,[](int i){setOption("picture.scale",i+1);});
    option(246,L"Full screen",L"Also available in game with F11.","window.full");
    option(292,L"Wide picture",L"Extend menus and song scenery across wide displays.","picture.wide");
    bool wide=options["picture.wide"]!=0;
    option(338,L"Song and records on sides",wide?L"Turn off Wide picture to use side panels.":L"Show song information beside the portrait view.","window.sides",!wide);
    option(384,L"Faster display",L"Lower display latency. Applies at launch.","picture.modern");
    option(430,L"Smooth motion",L"Render at the monitor rate. Judging stays at 60 Hz.","picture.smooth");
    const bool sync=options["picture.modern"]&&!options["picture.smooth"];
    option(476,L"Variable refresh",sync?L"For G-Sync or FreeSync monitors.":L"Needs Faster display on and Smooth motion off.","picture.waits",sync);
    box(40,532,920,1,edge);
    label(L"HD artwork",40,543,220,44,17,text,true);
    label(L"Optional menu textures and cache size",334,543,410,44,15,muted);
    button(L"Artwork settings  ›",769,548,191,37,[]{navigate(5);});
}
void View::artwork(){
    button(L"‹  Picture",40,200,112,36,[]{navigate(1);});
    label(L"HD artwork",169,196,230,44,20,text,true);
    const char* keys[]={"jackets","typography","navigators","avatars","menus","titles"};
    const Text titles[]={L"Song jackets",L"Song lettering",L"Navigators",L"Avatar icons",L"Menu graphics",L"Player titles"};
    int mode=options["hd.mode"];
    segments(480,200,483,38,{L"Original",L"Enhanced",L"Custom"},mode,[](int i){
        Values edits{{"hd.mode",i}};
        // A choice that the player has made before is there again. The first time, what was on until now stays on.
        constexpr const char* kinds[]={"jackets","typography","navigators","avatars","menus","titles"};
        if(i==2&&options["hd.mode"]!=2&&std::none_of(std::begin(kinds),std::end(kinds),[](auto* k){return written.contains(std::string("hd.")+k);}))
            for(const auto& k:kinds)
                edits[std::string("hd.")+k]=options["hd.mode"]==1;
        applyOptions(edits);
    });
    label(L"Enhanced uses all installed categories. Choose Custom to select them individually.",40,247,920,34,15,muted);
    for(int i=0;i<6;++i){
        int x=40+(i%2)*480,y=295+(i/2)*59;
        std::error_code e;
        const bool installed=fs::is_regular_file(folder/L"HD"/keys[i]/L"index.tsv",e);
        auto key=std::string("hd.")+keys[i];
        label(titles[i],x,y,210,40,17,text,true);
        if(!installed)label(L"Not installed",x+275,y,158,40,15,muted);
        else toggle(x+380,y+7,mode==1||(mode==2&&options[key]),[key]{setOption(key,!options[key]);},mode==2);
    }
    box(40,478,920,1,edge);
    label(L"Texture memory",40,493,300,44,17,text,true);
    static constexpr int sizes[]={0,128,256,512};
    int at=int(std::find(sizes,sizes+4,options["hd.cache"])-sizes);
    segments(416,495,547,38,{L"Automatic",L"128 MB",L"256 MB",L"512 MB"},at,[](int i){setOption("hd.cache",sizes[i]);});
    label(L"Optional artwork is read from the HD folder beside Play.exe at launch.",40,550,920,35,15,muted);
}
void View::audio(){
    label(L"Audio output",40,199,315,44,20,text,true);
    const int way=std::clamp(options["sound.way"],0,2);
    segments(480,201,483,40,{L"Standard",L"Modern",L"Exclusive"},way,[](int i){setOption("sound.way",i);});
    label(way==0?L"Original audio path. This has the highest delay.":way==1?L"Lower delay while still hearing other apps.":L"Lowest delay. Other apps may be silent while playing.",40,249,915,31,16,muted);
    const Text names[]={L"Music",L"Effects and voices",L"Sound delay",L"Picture delay"};
    const std::string keys[]={"volume.music","volume.effects","delay.sound","delay.picture"};
    for(int i=0;i<4;++i){
        int y=297+i*53+(i>=2?43:0);
        auto key=keys[i];
        label(names[i],40,y,350,38,17,text,true);
        meter(420,y+4,540,std::clamp(options[key],0,i<2?100:300),0,i<2?100:300,i<2?5:1,i<2?L"%":L" ms",[key](int n){setOption(key,n);});
    }
    box(40,404,920,1,edge);
    label(L"Timing",40,410,250,37,20,accent,true);
    label(L"After changing audio or display modes, use F1 → Timing in game to measure again.",40,553,925,35,15,muted);
}
void View::gameplay(){
    label(L"Menus and play",40,196,420,44,21,text,true);
    option(238,L"Return to last song",L"Open the song list where you left it.","list.open");
    option(277,L"Countdowns",L"Use arcade menu timers outside Free Play.","menu.limits");
    option(316,L"Pause when I leave",L"Pause a song when switching to another app.","song.away");
    option(355,L"Link Play",L"Play with friends over the internet or at home. F7 in the song list.","link.menu");
    option(394,L"Discord status",L"Show friends on Discord which song you play.","discord.status");
    const bool status=options["discord.status"]!=0;
    option(433,L"Discord covers",status?L"Shows the song's cover. Title and artist go to MusicBrainz.":L"Needs Discord status on. Title and artist go to MusicBrainz.","discord.covers",status);
    option(472,L"Mission messages",L"Show completed missions after a song.","missions.notices");
    label(L"Practice lead-in",40,511,250,42,17,text,true);
    label(L"Beats that the game plays before your part.",334,511,300,42,15,muted);
    segments(640,513,323,38,{L"2",L"4",L"8",L"16"},std::clamp(options["practice.lead"],0,3),[](int i){setOption("practice.lead",i);});
    box(40,558,920,1,edge);
    label(L"Quick Start uses your existing card. Create one in game first. Rewards still appear as usual.",40,564,921,36,16,muted);
}
void View::draw(){
    targets.clear();
    g.Clear(color(bg));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    if(banner)g.DrawImage(banner.get(),0,0,Width,129);
    else label(L"Groove Coaster 4MAX    /    PC Definitive Edition",40,0,840,129,28,text,true);
    for(int i=0;i<2;++i){
        int x=932+34*i;
        if(target(x,0,34,34,[i]{if(i)PostMessageW(window,WM_CLOSE,0,0);else ShowWindow(window,SW_MINIMIZE);})||!banner){
            box(x,0,34,34,i?0xb73259:edge);
            icon(i?0xe8bb:0xe921,x,0,34,34,14,text);
        }
    }
    const Text names[]={L"Overview",L"Picture",L"Audio",L"Gameplay",L"Songs",L"Controls"};
    const wchar_t symbols[]={0xe80f,0xeb9f,0xe767,0xe7fc,0xe8d6,0xe765};
    constexpr int tabs=int(std::size(Tabs));
    box(0,129,Width,51,field);
    box(0,179,Width,1,edge);
    for(int i=0;i<tabs;++i){
        const int x=i*Width/tabs,w=(i+1)*Width/tabs-x,to=Tabs[i];
        bool chosen=to==tabOf(page),enabled=!controlsOnly||to==4;
        if(enabled&&target(x,129,w,50,[to]{navigate(to);}))box(x,129,w,49,panel);
        DWORD c=enabled?(chosen?text:muted):0x666371;
        icon(symbols[i],x+22,129,32,50,19,c);
        label(names[i],x+60,129,w-62,50,17,c,chosen);
        if(chosen)box(x+16,177,w-32,3,accent);
    }
    switch(page){
    case 0:overview();break;
    case 1:picture();break;
    case 2:audio();break;
    case 3:gameplay();break;
    case 4:controls();break;
    case 5:artwork();break;
    case 6:updates();break;
    case 7:songs();break;
    case 8:icCards();break;
    }
    box(0,603,Width,83,field);
    box(0,603,Width,1,edge);
    if(controlsOnly){
        label(L"Controller changes apply the next time the game starts.",40,610,630,69,17,muted);
        button(L"Done",758,620,202,49,[]{PostMessageW(window,WM_CLOSE,0,0);},true,19);
    }else{
        toggle(40,631,options["start.quick"]!=0,[]{setOption("start.quick",!options["start.quick"]);});
        label(L"Quick Start",108,617,351,28,18,text,true);
        const auto& card=chosenCard();
        label(card.made?L"Use IC card and open Free Play song select":L"Create an IC card in game first, then start at Free Play song select.",108,645,426,26,14,muted);
        const bool hot=target(546,619,192,51,[]{readCards();navigate(8);});
        box(546,619,192,51,hot?0x393344:panel,5,hot||page==8?accent:edge);
        label(L"IC card",560,621,150,23,13,muted);
        label(cardName(card),560,641,146,25,17,text,true);
        label(L"›",708,619,24,51,20,hot?accent:muted,false,true);
        button(baseOK?L"▶    Play":L"Set up 4.71",752,619,208,51,play,true,20);
    }
    if(focus>=0&&focus<int(targets.size())){
        Pen ring(color(accent),1.5f);
        auto rect=targets[focus].area;rect.Inflate(-1.f,-1.f);
        g.DrawRectangle(&ring,rect);
    }
}
}
