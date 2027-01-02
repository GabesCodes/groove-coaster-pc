// The window of the editor. This file is a part of the class App, see `app.hpp`. Places are points of the window: one pixel at 100 % scaling.
// A library is at the left, the picture of the game in the middle, what belongs to the selection at the right, and the timeline with its tracks at the bottom.

// ---- Parts
bool modal=false;                      ///< A question or a list is open, so nothing else reacts.
/** A place outside of which nothing is drawn and nothing reacts: a list that scrolls. */
struct Clip {float x=-1e6f,y=-1e6f,w=3e6f,h=3e6f;} clip;
bool hot(float x,float y,float w,float h)const{return !modal&&busy.empty()&&(holds?held.x==x&&held.y==y&&held.w==w:mx>=x&&my>=y&&mx<x+w&&my<y+h&&mx>=clip.x&&my>=clip.y&&mx<clip.x+clip.w&&my<clip.y+clip.h);}
/** Registers a place that reacts. */
Target& target(float x,float y,float w,float h,std::function<void()> click,const std::wstring& tip={},const std::wstring& name={}){
    static Target none;
    if(modal||!busy.empty()||x+w<clip.x||x>clip.x+clip.w||y+h<clip.y||y>clip.y+clip.h){none=Target{};return none;}
    Target t{};
    t.x=x;t.y=y;t.w=w;t.h=h;t.click=std::move(click);t.tip=tip;t.name=name.empty()?tip:name;
    t.cx=clip.x;t.cy=clip.y;t.cw=clip.w;t.ch=clip.h;
    targets.push_back(std::move(t));
    return targets.back();
}
/** Small text in one line. */
void say_(const std::wstring& t,float x,float y,float w,float h=20,unsigned c=ui::text,float size=12.5f,int weight=400,Align a=LEFT){p.text(t,x,y,w,h,size,c,weight,a);}
/** A caption over a control. */
void caption(const std::wstring& t,float x,float y,float w){p.text(t,x,y,w,16,11.5f,ui::dim,400);}
/** What a control looks like under the pointer. */
unsigned face(float x,float y,float w,float h,bool on=false)const{const bool over=hot(x,y,w,h);return on?ui::accentDim:over?holds?ui::line:ui::hover:ui::control;}
struct Press {std::string icon;bool primary=false,on=false,off=false,plain=false;std::wstring tip;};
/** A button. */
void button(float x,float y,float w,float h,const std::wstring& name,std::function<void()> go,const Press& q={}){
    const bool over=!q.off&&hot(x,y,w,h);
    if(q.primary&&!q.off)p.rounded(x,y,w,h,5,over?0xffff6ba8:ui::accent);
    else if(!q.plain||over||q.on)p.rounded(x,y,w,h,5,q.off?ui::panel:face(x,y,w,h,q.on),q.plain?0:q.on?ui::accent:ui::line);
    const unsigned ink=q.off?ui::faint_:q.primary?0xffffffff:q.on?0xffffffff:ui::text;
    float at=x,room=w;
    if(!q.icon.empty()){
        const float s=std::min(16.f,h-8),tw=name.empty()?0:p.widthOf(name,12.5f,q.primary?600:400)+7,left=name.empty()?x+(w-s)/2:x+std::max(8.f,(w-s-tw)/2);
        p.icon(q.icon,left,y+(h-s)/2,s,ink);at=left+s+7;room=x+w-at-4;
    }
    if(!name.empty())p.text(name,at,y,room,h-1,12.5f,ink,q.primary?600:400,q.icon.empty()?MIDDLE:LEFT);
    auto& t=target(x,y,w,h,q.off?std::function<void()>{}:std::move(go),q.tip,name.empty()?q.tip:name);
    t.cursor=IDC_ARROW;
}
/** A list that opens. `items` is only asked when it does. */
void dropdown(float x,float y,float w,const std::wstring& value,std::function<std::vector<Menu::Item>()> items,const std::wstring& name,bool off=false,unsigned tint=0){
    const float h=26;
    p.rounded(x,y,w,h,5,off?ui::panel:face(x,y,w,h),ui::line);
    float at=x+10;
    if(tint){p.rounded(at,y+8,10,10,2,tint);at+=17;}
    p.text(value,at,y,x+w-at-22,h-1,12.5f,off?ui::faint_:ui::text,400);
    p.icon("down",x+w-20,y+8,10,off?ui::faint_:ui::dim);
    auto& t=target(x,y,w,h,off?std::function<void()>{}:[this,x,y,w,items]{openMenu(x,y+28,w,items());},{},name);
    t.cursor=IDC_ARROW;
}
/** A list for one of several values. */
template<class N,class F> void chooser(float x,float y,float w,const std::wstring& name,int count,int now,N nameOf,F set,bool off=false,int first=0){
    dropdown(x,y,w,nameOf(now),[=,this]{std::vector<Menu::Item> m;for(int i=first;i<count;++i)m.push_back({"",nameOf(i),[=]{set(i);},i==now});return m;},name,off);
}
/** A few values side by side. */
template<class F> void segments(float x,float y,float w,std::initializer_list<const wchar_t*> names,int now,F set,const std::wstring& name={}){
    const float h=26,each=w/float(names.size());
    p.rounded(x,y,w,h,5,ui::control,ui::line);
    int i=0;
    for(auto* n:names){
        const float a=x+each*float(i);
        if(i==now)p.rounded(a+2,y+2,each-4,h-4,4,ui::accentDim,ui::accent);
        else if(hot(a,y,each,h))p.rounded(a+2,y+2,each-4,h-4,4,ui::hover);
        p.text(n,a,y,each,h-1,12.5f,i==now?0xffffffff:ui::dim,i==now?600:400,MIDDLE);
        target(a,y,each,h,[set,i]{set(i);},{},name.empty()?std::wstring(n):name+L": "+n).cursor=IDC_ARROW;
        ++i;
    }
}
/** A box that is ticked or not. */
void tick(float x,float y,float w,const std::wstring& name,bool on,std::function<void()> go,bool off=false,const std::wstring& tip={}){
    const bool over=!off&&hot(x,y,w,22);
    p.rounded(x,y+3,16,16,4,on?ui::accent:over?ui::hover:ui::control,on?ui::accent:ui::line);
    if(on)p.icon("check",x+2,y+5,12,0xffffffff);
    p.text(name,x+24,y,w-24,21,12.5f,off?ui::faint_:ui::text,400);
    target(x,y,w,22,off?std::function<void()>{}:std::move(go),tip,name).cursor=IDC_ARROW;
}
/** A field for text. */
void entry(const std::string& id,float x,float y,float w,const std::wstring& value,std::function<bool(const std::wstring&)> done,const std::wstring& hint={},const std::wstring& tip={}){
    const float h=26,size=12.5f,pad=9;
    const bool on=field.id==id;
    p.rounded(x,y,w,h,5,ui::field,on?(field.wrong?ui::warn:ui::accent):hot(x,y,w,h)?ui::faint_:ui::line,on?1.5f:1);
    const auto& t=on?field.text:value;
    const auto wide_=[&](const std::wstring& s){return p.widthOf(s,size,400);};
    p.t->PushAxisAlignedClip(D2D1::RectF(std::max(x+3,clip.x),std::max(y,clip.y),std::min(x+w-3,clip.x+clip.w),std::min(y+h,clip.y+clip.h)),D2D1_ANTIALIAS_MODE_ALIASED);
    float push=0;
    if(on){
        const float caret=wide_(t.substr(0,field.caret));
        push=std::max(0.f,caret-(w-2*pad-3));
        if(field.mark!=field.caret){const float a=wide_(t.substr(0,std::min(field.mark,field.caret))),b=wide_(t.substr(0,std::max(field.mark,field.caret)));p.box(x+pad+a-push,y+4,b-a,h-8,ui::accentDim);}
        if(GetTickCount64()/530%2==0)p.box(x+pad+caret-push,y+5,1.3f,h-10,ui::text);
    }
    if(t.empty()&&!hint.empty())p.text(hint,x+pad,y,w-2*pad,h-1,size,ui::faint_,400);
    p.text(t,x+pad-push,y,on?4000.f:w-2*pad,h-1,size,ui::text,400);
    p.t->PopAxisAlignedClip();
    auto& q=target(x,y,w,h,{},tip,wide(id));
    q.cursor=IDC_IBEAM;
    q.down=[=,this](float px,float){
        if(field.id!=id){if(!commitField())return;field={id,value,0,0,done};field.caret=value.size();}
        else{size_t at=0;while(at<field.text.size()&&p.widthOf(field.text.substr(0,at+1),size,400)-p.widthOf(field.text.substr(at,1),size,400)/2<px-x-pad+push)++at;field.caret=at;if(!shift)field.mark=at;}
        again=true;};
}
/** A list that scrolls: clips, and remembers how far it can go. Close it with end(). */
struct Roll {float at=0,most=0;};
struct Zone {float x,y,w,h;Roll* roll;};
std::vector<Zone> zones;               ///< The lists of this picture, for the wheel.
std::vector<Clip> clips;
Roll* rolling=nullptr;float rollTop=0,rollHigh=0,rollX=0;
float begin(Roll& r,float x,float y,float w,float h){
    clips.push_back(clip);
    clip={x,y,w,h};
    p.t->PushAxisAlignedClip(D2D1::RectF(x,y,x+w,y+h),D2D1_ANTIALIAS_MODE_ALIASED);
    zones.push_back({x,y,w,h,&r});
    r.at=std::clamp(r.at,0.f,std::max(0.f,r.most));
    rolling=&r;rollTop=y;rollHigh=h;rollX=x+w;
    return y-r.at;
}
/** `bottom` is where its contents end, as they were drawn. */
void end(float bottom){
    p.t->PopAxisAlignedClip();
    clip=clips.back();clips.pop_back();
    auto& r=*rolling;
    r.most=std::max(0.f,bottom+r.at-rollTop-rollHigh);
    if(r.most>0){
        const float all=r.most+rollHigh,size=std::max(28.f,rollHigh*rollHigh/all),x=rollX-7,y=rollTop+(rollHigh-size)*std::min(1.f,r.at/r.most);
        p.rounded(x,y+2,4,size-4,2,hot(x-4,rollTop,12,rollHigh)?ui::dim:ui::line);
        auto& t=target(x-4,rollTop,12,rollHigh,{});
        t.cursor=IDC_ARROW;
        t.down=[this,&r,top=rollTop,high=rollHigh,size](float,float py){r.at=std::clamp((py-top-size/2)/(high-size),0.f,1.f)*r.most;again=true;};t.move=t.down;
    }
}
/** Opens a list below a place. */
void openMenu(float x,float y,float w,std::vector<Menu::Item> items){
    float h=10;
    for(auto& i:items)h+=i.text.empty()?9:26;
    for(auto& i:items)w=std::max(w,(i.icon.empty()?0:26)+p.widthOf(i.text,12.5f,400)+p.widthOf(i.keys,11.5f,400)+72);
    menu={std::min(x,wideNow-w-6),y+h>highNow-6?std::max(6.f,highNow-h-6):y,w,std::move(items),h};again=true;
}

// ---- What is where
float wideNow=1600,highNow=900;        ///< Size of the window in points.
static constexpr float kBar_=32,kHead=126; ///< Height of the menu, and width of the names of the tracks.
float leftWide=372,rightWide=300,lowHigh=268; ///< Sizes of the panels, which can be dragged.
enum Tab {TAB_NOTES,TAB_SCENES,TAB_ARCADE,TAB_OBJECTS,TAB_EFFECTS,TABS};
enum Side {SIDE_PICKED,SIDE_SONG,SIDE_CHECKS,SIDES};
int side=SIDE_SONG;                    ///< The list at the right.
Roll rolls[TABS],sideRolls[SIDES];
int effect=-1;                         ///< The chosen effect, or -1.
std::wstring search[TABS];             ///< What is looked for in the lists.
int groupOf[TABS]{-1,-1,-1,-1,-1};     ///< The group that is shown, -1 for all.
/** The background of a panel, and a line to drag its size. */
void splitter(float x,float y,float w,float h,bool upright,float* size,float least,float most,float sign){
    const bool over=hot(x,y,w,h);
    if(over||(holds&&held.x==x&&held.w==w&&held.h==h))p.box(x+(upright?w/2-1:0),y+(upright?0:h/2-1),upright?2:w,upright?h:2,ui::accent);
    auto& t=target(x,y,w,h,{});
    t.cursor=upright?IDC_SIZEWE:IDC_SIZENS;
    t.down=[this,size](float px,float py){dragFrom=*size;dragX=px;dragY=py;};
    t.move=[=,this](float px,float py){*size=std::clamp(dragFrom+sign*(upright?px-dragX:py-dragY),least,most);again=true;};
}
float dragFrom=0,dragX=0,dragY=0;
void drawPage(){
    targets.clear();zones.clear();clip={};clips.clear();
    modal=!menu.items.empty()||!dialog.buttons.empty();
    if(shots.size()>600){shots.clear();booth.again();}
    p.box(0,0,wideNow,highNow,ui::back);
    if(page==START){startPage();overlays();return;}
    const float top=kBar_,low=highNow-lowHigh;
    leftWide=std::min(leftWide,wideNow*.4f);rightWide=std::min(rightWide,wideNow*.35f);
    p.box(0,top,leftWide,low-top,ui::panel);p.box(wideNow-rightWide,top,rightWide,low-top,ui::panel);
    library(0,top,leftWide,low-top);
    viewer(leftWide,top,wideNow-leftWide-rightWide,low-top);
    inspector(wideNow-rightWide,top,rightWide,low-top);
    timeline(0,low,wideNow,lowHigh);
    p.line(leftWide,top,leftWide,low,ui::edge);p.line(wideNow-rightWide,top,wideNow-rightWide,low,ui::edge);p.line(0,low,wideNow,low,ui::edge);
    splitter(leftWide-3,top,6,low-top,true,&leftWide,300,640,1);
    splitter(wideNow-rightWide-3,top,6,low-top,true,&rightWide,260,460,-1);
    splitter(0,low-3,wideNow,6,false,&lowHigh,230,highNow*.62f,-1);
    menuBar();
    overlays();
}

// ---- The menu
void menuBar(){
    p.box(0,0,wideNow,kBar_,ui::bar);p.line(0,kBar_-.5f,wideNow,kBar_-.5f,ui::edge);
    p.rounded(11,9,14,14,4,ui::accent);p.icon("song",13,11,10,0xffffffff);
    using Items=std::vector<Menu::Item>;
    const auto item=[](const wchar_t* text,const wchar_t* keys,std::function<void()> go,bool on=false){Menu::Item i;i.text=text;i.keys=keys;i.go=std::move(go);i.on=on;return i;};
    const Menu::Item gap{};
    const std::pair<const wchar_t*,std::function<Items()>> menus[]={
        {L"File",[=,this]{return Items{item(L"New song from music...",L"Ctrl+N",[this]{chooseMusic();}),item(L"Open...",L"Ctrl+O",[this]{chooseSong();}),item(L"Recent songs",L"",[this]{home();}),gap,item(L"Save",L"Ctrl+S",[this]{save();}),item(L"Save a file to share...",L"",[this]{if(ready())share();}),item(L"Put into the game",L"",[this]{if(ready())intoGame();}),gap,item(L"Close the song",L"",[this]{home();})};}},
        {L"Edit",[=,this]{return Items{item(L"Undo",L"Ctrl+Z",[this]{step(true);}),item(L"Redo",L"Ctrl+Y",[this]{step(false);}),gap,item(L"Cut",L"Ctrl+X",[this]{key2('X');}),item(L"Copy",L"Ctrl+C",[this]{key2('C');}),item(L"Paste at the playhead",L"Ctrl+V",[this]{key2('V');}),item(L"Delete",L"Del",[this]{removePicked();}),gap,item(L"Select all notes",L"Ctrl+A",[this]{turn(NOTES);for(auto& n:notes())chosen.insert(n.at);})};}},
        {L"Notes",[=,this]{return Items{item(L"Draft from the music",L"",[this]{turn(NOTES);draftNotes();}),item(L"Make the easier levels",L"",[this]{turn(NOTES);makeEasier();}),item(L"Record with the keyboard",L"R",[this]{turn(NOTES);startRecording();}),gap,item(L"Mirror left and right",L"M",[this]{mirror();}),item(L"Hear a click for every note",L"",[this]{noteSounds=!noteSounds;refreshClicks();},noteSounds)};}},
        {L"Stage",[=,this]{return Items{item(L"New stage: sceneries",L"",[this]{newStage(STYLE_SCENES);}),item(L"New stage: out of the arcade",L"",[this]{newStage(STYLE_ARCADE);}),item(L"New stage: a mix of both",L"",[this]{newStage(STYLE_MIX);}),gap,item(L"Effects for the whole song",L"",[this]{newMoments();}),item(L"Remove all effects",L"",[this]{change([&]{song.moments.clear();});effect=-1;}),gap,item(L"Split the section at the playhead",L"Ctrl+K",[this]{splitHere();}),item(L"Join with the next section",L"",[this]{join();})};}},
        {L"View",[=,this]{return Items{item(L"Show the whole song",L"Ctrl+0",[this]{fitAll();}),item(L"Closer",L"Ctrl++",[this]{zoomBy(1.4f,-1);}),item(L"Wider",L"Ctrl+-",[this]{zoomBy(1/1.4f,-1);}),gap,item(L"Metronome",L"",[this]{metronome=!metronome;refreshClicks();},metronome),gap,item(L"Interface 90 %",L"",[this]{setZoom(.9f);},uiZoom<.95f),item(L"Interface 100 %",L"",[this]{setZoom(1);},uiZoom>.95f&&uiZoom<1.05f),item(L"Interface 115 %",L"",[this]{setZoom(1.15f);},uiZoom>1.05f&&uiZoom<1.2f),item(L"Interface 130 %",L"",[this]{setZoom(1.3f);},uiZoom>1.2f)};}},
        {L"Help",[=,this]{return Items{item(L"First steps",L"F1",[this]{help();}),item(L"Keys",L"",[this]{keysHelp();}),gap,item(L"Connect an AI (MCP)...",L"",[this]{agentHelp();}),item(L"Let AI programs in",L"",[this]{agents=!agents;keepView();},agents)};}}};
    float x=36;
    for(auto& [name,items]:menus){
        const float w=p.widthOf(name,12.5f,400)+18;
        const bool open_=!menu.items.empty()&&menu.x==x&&menu.y<kBar_+4;
        if(hot(x,4,w,24)||open_)p.rounded(x,4,w,24,4,ui::hover);
        p.text(name,x,4,w,23,12.5f,ui::text,400,MIDDLE);
        target(x,4,w,24,[this,x,items]{openMenu(x,kBar_,210,items());},{},name).cursor=IDC_ARROW;
        x+=w;
    }
    const float right=wideNow-12;
    button(right-104,4,104,24,trial?L"Playing...":L"Test play",[this]{testPlay();},{.icon="play",.primary=true,.off=trial!=nullptr,.tip=L"Play this difficulty in the game, from the playhead on (F5)"});
    button(right-218,4,106,24,dirty?L"Save":L"Saved",[this]{save();},{.icon=dirty?"save":"check",.plain=!dirty,.tip=L"Save the song (Ctrl+S)"});
    for(int i=0;i<2;++i)button(right-282+30.f*float(i),4,28,24,L"",[this,i]{step(i==0);},{.icon=i?"redo":"undo",.off=(i?future:past).empty(),.plain=true,.tip=i?L"Redo (Ctrl+Y)":L"Undo (Ctrl+Z)"});
    if(agentAt&&GetTickCount64()-agentAt<120000){p.dot(x+16,16,4,ui::good);p.text(L"AI connected",x+26,4,90,23,11.5f,ui::dim,400);target(x+6,4,110,24,[this]{agentHelp();},L"An AI program works in this window. Ctrl+Z takes its changes back").cursor=IDC_ARROW;x+=116;}
    const float a=x+10,w=right-300-a;
    if(w>120){const auto t=(song.title.empty()?std::wstring(L"Untitled"):wide(song.title))+(song.artist.empty()?L"":L"  \x2013  "+wide(song.artist))+(dirty?L"  \x2022":L"");p.text(t,a,4,w,23,12.5f,ui::dim,400,MIDDLE);}
}
bool ready(){const auto l=lacks();if(l.empty())return true;side=SIDE_CHECKS;tell(L"Not ready yet",l[0]);return false;}
void key2(int k){ctrl=true;key(k,true,false);ctrl=false;}
float uiZoom=1;                        ///< Larger or smaller than Windows wants it.
void setZoom(float z){uiZoom=z;keepView();}
/** Keeps how the window is set. */
void keepView(){std::ofstream(game.folder/"editor-view.ini")<<"zoom="<<uiZoom<<"\nagents="<<agents<<"\n";again=true;}
/** Reads it again. */
void readView(){std::ifstream in(game.folder/"editor-view.ini");for(std::string l;std::getline(in,l);){if(l.rfind("zoom=",0)==0)uiZoom=std::clamp(float(atof(l.c_str()+5)),.8f,1.6f);if(l.rfind("agents=",0)==0)agents=l[7]!='0';}}
/** Puts text where Ctrl+V finds it. */
void copyText(const std::wstring& s){
    if(!OpenClipboard(window))return;
    EmptyClipboard();
    if(const auto g=GlobalAlloc(GMEM_MOVEABLE,(s.size()+1)*2)){std::memcpy(GlobalLock(g),s.c_str(),(s.size()+1)*2);GlobalUnlock(g);SetClipboardData(CF_UNICODETEXT,g);}
    CloseClipboard();
    say(L"Copied.");
}
void agentHelp(){
    const auto exe=(game.folder/"Editor.exe").wstring();
    std::wstring twice;
    for(wchar_t c:exe){twice+=c;if(c==L'\\')twice+=c;}
    dialog={L"Connect an AI",L"An AI program that speaks MCP can work in this window with you: it reads the song, writes notes, builds the stage and looks at it in the game. You see every change, and Ctrl+Z takes it back. Only programs on this computer can connect.\n\nClaude Code: copy the command and run it in a terminal.\n\nClaude Desktop and others: copy the entry and put it into the program's list of MCP servers.",
        {{L"Copy the command",[this,exe]{copyText(L"claude mcp add --scope user groove-coaster-editor -- \""+exe+L"\" --mcp");}},{L"Copy the entry",[this,twice]{copyText(L"{\n  \"mcpServers\": {\n    \"groove-coaster-editor\": {\n      \"command\": \""+twice+L"\",\n      \"args\": [\"--mcp\"]\n    }\n  }\n}\n");}},{L"Close",[]{}}}};
    again=true;
}
void help(){tell(L"First steps",L"1.  Open a music file. The editor finds the tempo and the first beat. Play it with the metronome: the clicks have to fall on the beat.\n\n2.  Notes: choose Hard in the timeline, then \"Draft from the music\". Change what you like, and let the editor make the easier levels.\n\n3.  Stage: \"New stage\" in the menu gives every section a look. Click on a section in the timeline, then on a scene at the left to change it.\n\n4.  Effects: drop them on the effects track where the music hits.\n\n5.  Test play, then put the song into the game.");}
void keysHelp(){tell(L"Keys",L"Space  play and pause          Home, End  beginning and end\nLeft, Right  one step              Up, Down  four bars\n1 to 9, 0  kinds of notes        Del  remove\nR  record        M  mirror       F5  test play\nCtrl+Wheel  zoom the timeline    Wheel  move it\nShift+drag on the ruler  repeat a part\nCtrl+K  split the section");}

// ---- The library at the left
void library(float x,float y,float w,float h){
    static constexpr const wchar_t* names[]={L"Notes",L"Scenes",L"Arcade",L"Objects",L"Effects"};
    const float each=w/float(TABS);
    p.box(x,y,w,32,ui::back);
    for(int i=0;i<TABS;++i){
        const float a=x+each*float(i);
        const bool on=tab==i;
        if(on){p.box(a,y,each,32,ui::panel);p.box(a,y,each,2,ui::accent);}
        p.text(names[i],a,y,each,32,12.5f,on?ui::text:hot(a,y,each,32)?ui::text:ui::dim,on?600:400,MIDDLE);
        target(a,y,each,32,[this,i]{openTab(i);},{},names[i]).cursor=IDC_ARROW;
    }
    const float in=x+14,room=w-28,top=y+44,high=h-44;
    switch(tab){
    case TAB_NOTES:notesTab(in,top,room,high);break;
    case TAB_SCENES:scenesTab(in,top,room,high);break;
    case TAB_ARCADE:arcadeTab(in,top,room,high);break;
    case TAB_OBJECTS:objectsTab(in,top,room,high);break;
    default:effectsTab(in,top,room,high);
    }
}
int tab=TAB_SCENES;
void openTab(int i){commitField();tab=i;page=i==TAB_NOTES?NOTES:STAGE;if(i!=TAB_NOTES)chosen.clear();if(recording)stopRecording();refreshClicks();again=true;}
void searchBox(int i,float x,float y,float w,const std::wstring& hint){
    const std::string id="search"+std::to_string(i);
    entry(id,x,y,w,search[i],[this,i](const std::wstring& t){search[i]=t;rolls[i].at=0;return true;},hint);
    if(field.id==id&&field.text!=search[i]){search[i]=field.text;rolls[i].at=0;}
}
static bool finds(const std::wstring& t,const std::wstring& what){if(what.empty())return true;return StrStrIW(t.c_str(),what.c_str())!=nullptr;}
/** A picture out of the booth, or a place for it. */
void shot(const std::string& key,float x,float y,float w,float h,float cut=.13f){
    if(y>clip.y+clip.h+200||y+h<clip.y-200)return;
    auto& b=shots[key];
    if(!b){if(const auto i=booth.take(key))b=p.bitmap(i.Get());if(!b)booth.ask(key);}
    if(b&&y<clip.y+clip.h&&y+h>clip.y){
        const auto s=b->GetSize();
        const float high=std::min(s.height,s.width*h/w),from=key[0]=='o'?0:std::min(s.height-high,s.height*cut);
        p.t->DrawBitmap(b.Get(),{x,y,x+w,y+h},1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(0,from,s.width,from+high));
    }else if(!b){p.box(x,y,w,h,ui::field);p.icon(key[0]=='o'?"spark":"image",x+w/2-9,y+h/2-9,18,ui::line);}
}
std::map<std::string,ComPtr<ID2D1Bitmap>> shots; ///< Small pictures on the graphics card.
/** A card with a picture and a name. */
bool card(const std::string& key,const std::wstring& name,float x,float y,float w,float h,bool on,std::function<void()> go,const std::wstring& tip={}){
    const bool over=hot(x,y,w,h+22);
    shot(key,x,y,w,h);
    p.frame(x+.5f,y+.5f,w-1,h-1,on?ui::accent:over?ui::dim:ui::line,on?2.f:1.f);
    p.text(name,x,y+h+1,w,20,11.5f,on?ui::text:over?ui::text:ui::dim,on?600:400,MIDDLE);
    target(x,y,w,h+22,std::move(go),tip,name);
    return over;
}
void heading(const std::wstring& t,float x,float y,float w,const std::wstring& more={}){p.text(t,x,y,w,18,11.5f,ui::dim,600);if(!more.empty())p.text(more,x,y,w,18,11.5f,ui::faint_,400,RIGHT);}
void notesTab(float x,float y,float w,float h){
    float q=begin(rolls[TAB_NOTES],x-14,y,w+28,h)+2;
    heading(L"KIND OF NOTE",x,q,w,L"keys 1 to 0");q+=22;
    const float each=(w-8)/2;
    for(int i=0;i<int(std::size(kTools));++i){
        const auto& t=kTools[i];
        const float a=x+(i%2)*(each+8),b=q+34.f*float(i/2);
        const bool on=tool==i;
        p.rounded(a,b,each,30,5,face(a,b,each,30,on),on?ui::accent:ui::line);
        p.icon(t.kind=='S'?kSlideIcons[slideDir]:t.kind=='V'?kHoldIcons[holdDir]:t.kind=='D'?kDualIcons[dualDir]:t.icon,a+9,b+6,18,t.kind=='S'&&slideDir>=3&&slideDir<=6?0xff3fb4ff:0);
        p.text(t.name,a+36,b,each-54,29,12.5f,on?0xffffffff:ui::text,on?600:400);
        target(a,b,each,30,[this,i]{tool=i;if(!chosen.empty())retool();},t.tip,t.name).cursor=IDC_ARROW;
        if(t.kind=='S'||t.kind=='D'||t.kind=='V'){p.icon("down",a+each-19,b+10,10,ui::dim);target(a+each-26,b,26,30,[this,i,a,b,each]{tool=i;directionMenu(a+each-26,b+30);},L"Direction",std::wstring(t.name)+L" direction").cursor=IDC_ARROW;}
    }
    q+=34*5+8;
    caption(L"Snap to",x,q,w);q+=18;
    chooser(x,q,w,L"Snap",int(std::size(kGrids)),grid,[](int i){return std::wstring(kGrids[i].name)+L" notes";},[this](int i){grid=i;});q+=40;
    heading(L"LET THE EDITOR HELP",x,q,w);q+=22;
    button(x,q,w,30,L"Draft from the music",[this]{draftNotes();},{.icon="draft",.tip=L"The editor listens to the music and proposes notes for "+wide(kLevelNames[level])});q+=36;
    button(x,q,w,30,L"Make the easier levels",[this]{makeEasier();},{.icon="levels",.off=!level,.tip=L"Makes the difficulties below this one out of its notes"});q+=36;
    button(x,q,w,30,recording?L"Stop recording":L"Record with the keyboard",[this]{if(recording)play(false);else startRecording();},{.icon="record",.on=recording,.tip=L"Play the song and tap the notes (R)"});q+=44;
    heading(L"CHOSEN NOTES",x,q,w,chosen.empty()?L"none":std::to_wstring(chosen.size()));q+=22;
    const float third=(w-12)/3;
    button(x,q,third,28,L"Mirror",[this]{mirror();},{.off=song.notes[level].empty(),.tip=L"Left becomes right: the chosen notes, or all (M)"});
    button(x+third+6,q,third,28,L"Copy",[this]{copyChosen();},{.off=chosen.empty(),.tip=L"Ctrl+C"});
    button(x+2*third+12,q,third,28,L"Delete",[this]{removeChosen();},{.off=chosen.empty(),.tip=L"Del"});q+=40;
    {const auto l=p.layout(L"Click on the line of the timeline to place a note. Drag a frame beside the line to choose several. Right click removes one.",w,80,12.5f,400,false,LEFT,true);l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);p.t->DrawTextLayout({x,q},l.Get(),p.plain(ui::faint_));}
    end(q+60);
}
void scenesTab(float x,float y,float w,float h){
    searchBox(TAB_SCENES,x,y,w-150,L"Search scenes");
    button(x+w-142,y,142,26,L"New stage",[this,x,w,y]{openMenu(x+w-142,y+28,220,{{"",L"Sceneries",[this]{newStage(STYLE_SCENES);}},{"",L"Out of the arcade",[this]{newStage(STYLE_ARCADE);}},{"",L"A mix of both",[this]{newStage(STYLE_MIX);}}});},{.icon="draft",.tip=L"Gives every section of the song a look. Press again for another one"});
    if(stageKept(x,y+40,w))return;
    float q=begin(rolls[TAB_SCENES],x-14,y+36,w+28,h-36)+4;
    const auto& now=song.sections[size_t(sectionA)];
    const int cols=std::max(2,int((w+10)/112));
    const float each=(w-10.f*float(cols-1))/float(cols),high=each*1.22f;
    std::vector<const char*> groups;
    for(int i=0;i<kSceneCount;++i)if(std::none_of(groups.begin(),groups.end(),[&](auto* g){return !strcmp(g,sceneGroup(i));}))groups.push_back(sceneGroup(i));
    for(auto* g:groups){
        int k=0;
        float top=0;
        for(int i=0;i<kSceneCount;++i){
            if(strcmp(g,sceneGroup(i))||!(finds(wide(sceneName(i)),search[TAB_SCENES])||finds(wide(g),search[TAB_SCENES])))continue;
            if(!k){auto t=wide(g);for(auto& c:t)c=wchar_t(towupper(c));heading(t,x,q,w);q+=22;top=q;}
            card("s:"+std::to_string(i),wide(sceneName(i)),x+(each+10)*float(k%cols),top+(high+30)*float(k/cols),each,high,now.from.empty()&&now.scene==i,[this,i]{edit([i](Section& s){s.scene=i;s.from.clear();});});
            ++k;
        }
        if(k)q=top+(high+30)*float((k-1)/cols+1)+4;
    }
    end(q);
}
/** A song that brings its own stage: says so. */
bool stageKept(float x,float y,float w){
    if(!song.keeps())return false;
    const auto l=p.layout(L"This song brings its own stage. It stays exactly as it is, and your notes ride on it.\n\nYou can also make a new one with the editor. Undo brings the old one back.",w,140,12.5f,400,false,LEFT,true);
    l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);p.t->DrawTextLayout({x,y+6},l.Get(),p.plain(ui::dim));
    button(x,y+112,w,30,L"Make a new stage",[this]{newStage(STYLE_SCENES);},{.icon="draft",.primary=true});
    return true;
}
int takeOf=0;                          ///< Which of its passages is shown for each song.
void arcadeTab(float x,float y,float w,float h){
    searchBox(TAB_ARCADE,x,y,w-150,L"Search songs");
    dropdown(x+w-142,y,142,groupOf[TAB_ARCADE]<0?L"All":wide(kGroups[groupOf[TAB_ARCADE]]),[this]{std::vector<Menu::Item> m{{"",L"All",[this]{groupOf[TAB_ARCADE]=-1;rolls[TAB_ARCADE].at=0;},groupOf[TAB_ARCADE]<0}};for(int g=0;g<18;++g)m.push_back({"",wide(kGroups[g]),[this,g]{groupOf[TAB_ARCADE]=g;rolls[TAB_ARCADE].at=0;},groupOf[TAB_ARCADE]==g});return m;},L"Kind of stage");
    if(stageKept(x,y+40,w))return;
    say_(L"Passage",x,y+34,60,24,ui::dim);
    segments(x+58,y+33,120,{L"1",L"2",L"3"},takeOf,[this](int i){takeOf=i;},L"Passage");
    button(x+w-142,y+33,142,26,L"Surprise me",[this]{std::mt19937 d{unsigned(GetTickCount64())};const auto& a=kArcade[d()%size_t(kArcadeCount)];const int take=a.takes[d()%3];edit([&](Section& s){s.from=a.chart;s.take=take;});say(L"Out of \""+wide(a.title)+L"\"");},{.icon="variation",.tip=L"Any stage of the arcade"});
    float q=begin(rolls[TAB_ARCADE],x-14,y+66,w+28,h-66)+4;
    const auto& now=song.sections[size_t(sectionA)];
    const int cols=std::max(2,int((w+10)/112));
    const float each=(w-10.f*float(cols-1))/float(cols),high=each*1.3f,step_=high+32;
    int k=0;
    for(int i=0;i<kArcadeCount;++i){
        const auto& a=kArcade[i];
        if(groupOf[TAB_ARCADE]>=0&&!(a.groups>>groupOf[TAB_ARCADE]&1))continue;
        if(!search[TAB_ARCADE].empty()&&!finds(wide(a.title),search[TAB_ARCADE])&&!finds(wide(a.chart),search[TAB_ARCADE]))continue;
        const float cx=x+(each+10)*float(k%cols),cy=q+step_*float(k/cols);
        ++k;
        if(cy>y+h+step_||cy+step_<y)continue;
        const int take=a.takes[takeOf];
        card("a:"+std::string(a.chart)+":"+std::to_string(take),wide(a.title),cx,cy,each,high,now.from==a.chart,[this,i,take]{edit([&](Section& s){s.from=kArcade[i].chart;s.take=take;});},wide(a.title)+L", "+std::to_wstring(a.tempo)+L" BPM");
    }
    if(!k)say_(L"Nothing found.",x,q+10,w,20,ui::faint_);
    end(q+step_*float((k+cols-1)/cols));
}
void objectsTab(float x,float y,float w,float h){
    searchBox(TAB_OBJECTS,x,y,w-150,L"Search objects");
    dropdown(x+w-142,y,142,groupOf[TAB_OBJECTS]<0?L"All":wide(kGroups[groupOf[TAB_OBJECTS]]),[this]{std::vector<Menu::Item> m{{"",L"All",[this]{groupOf[TAB_OBJECTS]=-1;},groupOf[TAB_OBJECTS]<0}};for(int g=0;g<int(std::size(kGroups));++g)m.push_back({"",wide(kGroups[g]),[this,g]{groupOf[TAB_OBJECTS]=g;rolls[TAB_OBJECTS].at=0;},groupOf[TAB_OBJECTS]==g});return m;},L"Kind of object");
    if(stageKept(x,y+40,w))return;
    const bool forEffect=effect>=0&&effect<int(song.moments.size())&&showsObject(song.moments[size_t(effect)].kind);
    say_(forEffect?L"Click: the chosen effect shows this object.":L"Click: adds it to the chosen section.",x,y+32,w,20,ui::dim);
    float q=begin(rolls[TAB_OBJECTS],x-14,y+56,w+28,h-56)+4;
    const int cols=std::max(3,int((w+8)/84));
    const float each=(w-8.f*float(cols-1))/float(cols);
    for(int g=0;g<int(std::size(kGroups));++g){
        if(groupOf[TAB_OBJECTS]>=0&&groupOf[TAB_OBJECTS]!=g)continue;
        int k=0;
        float top=0;
        for(auto& o:kObjects){
            if(o.group!=g||!(finds(wide(o.name),search[TAB_OBJECTS])||finds(wide(kGroups[g]),search[TAB_OBJECTS])))continue;
            if(!k){auto t=wide(kGroups[g]);for(auto& c:t)c=wchar_t(towupper(c));heading(t,x,q,w);q+=22;top=q;}
            const float cx=x+(each+8)*float(k%cols),cy=top+(each+28)*float(k/cols);
            ++k;
            if(cy>y+h+each||cy+each+28<y)continue;
            const std::string name=o.name;
            const bool on=forEffect&&song.moments[size_t(effect)].object==name;
            card("o:"+name,wide(name),cx,cy,each,each,on,[this,name,forEffect]{
                if(forEffect){change([&]{song.moments[size_t(effect)].object=name;});return;}
                if(song.sections[size_t(sectionA)].extra.size()>=12){say(L"A section can have twelve objects.");return;}
                edit([&](Section& s){Layer l;l.object=name;const auto& q_=kObjects[findObject(name)];l.way=usualWay(q_);if(s.extra.size()<12)s.extra.push_back(l);});
                side=SIDE_PICKED;effect=-1;layerOpen=int(song.sections[size_t(sectionA)].extra.size())-1;reveal=true;},wide(name));
        }
        if(k)q=top+(each+28)*float((k-1)/cols+1)+4;
    }
    end(q);
}
int effectTool=Moment::LIGHT;          ///< The kind that a click on the track adds.
static const wchar_t* aboutMoment(int k){
    static constexpr const wchar_t* t[Moment::KINDS]={L"The background lights up",L"Everything goes dark",L"Objects fly apart",L"Rings go outwards",L"Rays turn behind everything",L"Lines rush by",L"It strikes",L"The camera shakes",L"The camera jumps closer",L"The camera turns once",L"The world turns grey, a clock appears",L"The picture cracks",L"One object slams in, very large",L"Objects rain down",L"Objects in a circle",L"Your words",L"Objects one after the other"};
    return t[std::clamp(k,0,Moment::KINDS-1)];
}
static unsigned tintOf(int k){static constexpr unsigned c[]={0xffffe08a,0xff7a7f92,0xffff8a5c,0xff66d9e8,0xffffc14d,0xff9bb8ff,0xffc9b6ff,0xfff78fb3,0xff7ee0a1,0xff6fc3ff,0xffb9bdca,0xffdfe7f2,0xffff5c9a,0xffff9ec7,0xffffd166,0xffffffff,0xffff7a59};return c[std::clamp(k,0,int(std::size(c))-1)];}
void effectsTab(float x,float y,float w,float h){
    button(x,y,w,28,L"Effects for the whole song",[this]{newMoments();},{.icon="draft",.tip=L"Puts effects where the music hits. Press again for others"});
    if(stageKept(x,y+40,w))return;
    say_(L"Click: adds it at the playhead.",x,y+34,w,20,ui::dim);
    float q=begin(rolls[TAB_EFFECTS],x-14,y+58,w+28,h-58)+2;
    for(int k=0;k<Moment::KINDS;++k){
        const bool on=effectTool==k;
        p.rounded(x,q,w,40,5,face(x,q,w,40,on),on?ui::accent:ui::line);
        p.rounded(x+10,q+12,16,16,4,tintOf(k));
        p.text(wide(kMoments[k]),x+38,q+3,w-46,19,12.5f,ui::text,600);p.text(aboutMoment(k),x+38,q+20,w-46,17,11.5f,on?ui::text:ui::dim,400);
        target(x,q,w,40,[this,k]{effectTool=k;addMoment(onGrid(head));},{},wide(kMoments[k])).cursor=IDC_ARROW;
        q+=45;
    }
    end(q);
}
/** Adds an effect of the chosen kind. */
void addMoment(int at){
    Moment m;
    m.kind=effectTool;m.at=at;
    m.len=m.kind==Moment::RAIN?8*kBeat:m.kind==Moment::TEXT||m.kind==Moment::RAYS||m.kind==Moment::RING||m.kind==Moment::BARRAGE?3*kBeat:m.kind==Moment::LIGHT||m.kind==Moment::SHAKE||m.kind==Moment::PUNCH?kBeat:2*kBeat;
    if(m.kind==Moment::TEXT)m.object="YOUR TEXT";
    change([&]{song.moments.push_back(m);sortMoments();});
    for(size_t i=0;i<song.moments.size();++i)if(song.moments[i]==m)effect=int(i);
    side=SIDE_PICKED;chosen.clear();
    if(!player.playing())go(song.seconds(m.at+std::min(m.len/2,kBeat/2)));
}
void sortMoments(){std::stable_sort(song.moments.begin(),song.moments.end(),[](auto& a,auto& b){return a.at<b.at;});}
unsigned stageSeed=1,momentSeed=1;         ///< Numbers of the last proposals.
void newStage(int style){
    change([&]{song.kept=nullptr;song.sections=planStage(song,parts,++stageSeed,style);});
    sectionA=sectionB=sectionAt(song,int(head/song.bar()+1e-6));effect=-1;
    say(L"A new stage. Press again for another one, or undo.");
}
void newMoments(){
    if(song.keeps()){say(L"This song brings its own stage.");return;}
    const auto make=[this]{change([&]{song.moments=planMoments(song,slots,parts,++momentSeed);});effect=-1;say(std::to_wstring(song.moments.size())+L" effects. Press again for others, or undo.");};
    if(song.moments.empty()||momentSeed>1)make();
    else{dialog={L"Replace your effects?",L"The editor puts new ones where the music hits. Undo brings yours back.",{{L"Replace",make},{L"Cancel",[]{}}}};again=true;}
}

// ---- The picture of the game
bool pictureGood=false;                ///< #picture has the last picture.
void viewer(float x,float y,float w,float h){
    const float low=46,room=h-low-14,high=std::min(room,(w-20)*16/9),wide_=high*9/16,px=x+(w-wide_)/2,py=y+8+(room-high)/2;
    p.box(px-1,py-1,wide_+2,high+2,0xff000000);
    if(const auto* pixels=live.picture()){
        if(!picture){pictureGood=false;p.t->CreateBitmap({custom::kLiveWide,custom::kLiveHigh},D2D1::BitmapProperties({DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE}),&picture);}
        if(picture){if(live.seen!=live.count()||!pictureGood){live.seen=live.count();pictureGood=true;picture->CopyFromMemory(nullptr,pixels,custom::kLiveWide*4);}p.t->DrawBitmap(picture.Get(),{px,py,px+wide_,py+high},1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);}
        if(!live.current()&&!player.playing()){p.rounded(px+wide_/2-58,py+high-30,116,22,11,0xd0101116);p.text(L"Updating...",px+wide_/2-58,py+high-30,116,21,11.5f,ui::text,400,MIDDLE);}
    }else{p.icon("game",px+wide_/2-20,py+high/2-44,40,ui::faint_);const auto l=p.layout(wide(live.says()),wide_-40,80,12.5f,400,false,MIDDLE,true);p.t->DrawTextLayout({px+20,py+high/2},l.Get(),p.plain(ui::dim));}
    p.frame(px-.5f,py-.5f,wide_+1,high+1,ui::line);
    const float b=y+h-low+6,c=x+w/2;
    button(c-62,b,34,30,L"",[this]{go(0);scrollAt=0;},{.icon="beginning",.plain=true,.tip=L"To the beginning (Home)"});
    button(c-24,b,48,30,L"",[this]{play(!player.playing());},{.icon=player.playing()?"pause":"play",.primary=true,.tip=L"Play and pause (Space)"});
    button(c+28,b,34,30,L"",[this]{toggleLoop();},{.icon="loop",.on=loops,.plain=true,.tip=L"Repeat: this section, or what you mark with Shift on the ruler"});
    p.digits(clockText(head),c-172,b,100,30,15,ui::text,RIGHT);
    const int bar=int(song.place(head)/kBar+1e-6);
    p.text(L"Bar "+std::to_wstring(bar+1)+L"  \x00b7  beat "+std::to_wstring(int(song.place(head)/kBeat+1e-6)%4+1),c-172,b-1,0,0,11.5f,ui::dim,400);
    p.text(L"Bar "+std::to_wstring(bar+1),c+70,b,54,29,12.5f,ui::dim,400);
    static constexpr double v[]={.5,.75,1};
    if(w>430)for(int i=0;i<3;++i){const float a=c+122+38.f*float(i);p.text(i==0?L"50%":i==1?L"75%":L"100%",a,b,36,29,11.5f,speed==v[i]?ui::accent:hot(a,b,36,30)?ui::text:ui::dim,speed==v[i]?600:400,MIDDLE);target(a,b,36,30,[this,i]{speed=v[i];player.speed=speed;},L"Speed of the music, only here",i==0?L"50%":i==1?L"75%":L"100%");}
    if(w>520)button(x+14,b,110,30,L"Metronome",[this]{metronome=!metronome;refreshClicks();},{.icon="metronome",.on=metronome,.plain=true,.tip=L"Clicks on every beat"});
}
void toggleLoop(){
    loops=!loops;
    if(loops&&loopTo<=loopFrom){const int n=sectionAt(song,int(head/song.bar()));loopFrom=song.sections.empty()?0:song.sections[size_t(n)].bar*song.bar();loopTo=song.sections.empty()?song.end:std::min(song.end,sectionEnd(song,size_t(n))*song.bar());}
    if(!loops){loopFrom=loopTo=0;}
    applyLoop();again=true;
}

// ---- What belongs to the selection
void inspector(float x,float y,float w,float h){
    static constexpr const wchar_t* names[]={L"Inspector",L"Song",L"Checks"};
    const float each=w/float(SIDES);
    p.box(x,y,w,32,ui::back);
    const bool bad=!lacks().empty();
    for(int i=0;i<SIDES;++i){
        const float a=x+each*float(i);
        if(side==i){p.box(a,y,each,32,ui::panel);p.box(a,y,each,2,ui::accent);}
        p.text(names[i],a,y,each,32,12.5f,side==i||hot(a,y,each,32)?ui::text:ui::dim,side==i?600:400,MIDDLE);
        if(i==SIDE_CHECKS)p.dot(a+each/2+28,y+12,3,bad?ui::warn:ui::good);
        target(a,y,each,32,[this,i]{commitField();side=i;},{},names[i]).cursor=IDC_ARROW;
    }
    auto& r=sideRolls[side];
    const float q=begin(r,x,y+33,w,h-33)+12;
    const float bottom=side==SIDE_SONG?songSide(x+14,q,w-28):side==SIDE_CHECKS?checksSide(x+14,q,w-28):!chosen.empty()?notesSide(x+14,q,w-28):effect>=0&&effect<int(song.moments.size())?effectSide(x+14,q,w-28):sectionSide(x+14,q,w-28);
    end(bottom+16);
}
/** The colors of palettes as small fields. */
template<class F> float swatches(float x,float y,float w,int now,F set){
    const int cols=8;
    const float each=(w-4.f*(cols-1))/cols;
    for(int i=0;i<kPaletteCount;++i){
        const float a=x+(each+4)*float(i%cols),b=y+30.f*float(i/cols);
        const auto& c=kColors[i];
        p.rounded(a,b,each,26,4,0xff000000|c.top);p.box(a+3,b+14,each/3-2,9,0xff000000|c.main);p.box(a+each/3+1,b+14,each/3-2,9,0xff000000|c.light);p.box(a+2*each/3-1,b+14,each/3-2,9,0xff000000|c.other);
        p.rounded(a,b,each,26,4,0,now==i?0xffffffff:hot(a,b,each,26)?ui::dim:ui::line,now==i?2.f:1.f);
        target(a,b,each,26,[set,i]{set(i);},wide(kPalettes[i]));
    }
    return y+30.f*float((kPaletteCount+cols-1)/cols);
}
float sectionSide(float x,float y,float w){
    if(song.keeps()){say_(L"Nothing to set: the song brings its own stage.",x,y,w,20,ui::dim);return y+20;}
    auto& s=song.sections[size_t(sectionA)];
    const float half=(w-10)/2;
    entry("section",x,y,w,sectionA==sectionB?wide(s.name):std::to_wstring(sectionB-sectionA+1)+L" sections",[this](const std::wstring& t){if(t.empty())return false;change([&]{for(int i=sectionA;i<=sectionB;++i)song.sections[size_t(i)].name=utf8(t.substr(0,40));});return true;},L"",L"Name of the section, only for you");
    y+=30;
    const int last=sectionEnd(song,size_t(sectionB));
    say_(L"Bars "+std::to_wstring(s.bar+1)+L" to "+std::to_wstring(last)+L"   \x00b7   "+clockText(s.bar*song.bar(),false)+L" to "+clockText(std::min(song.end,last*song.bar()),false),x,y,w,18,ui::faint_,11.5f);y+=26;
    // the scenery
    const auto* a=s.from.empty()?nullptr:arcadeStage(s.from);
    shot(a?"a:"+s.from+":"+std::to_string(s.take):"s:"+std::to_string(s.scene),x,y,64,82);p.frame(x+.5f,y+.5f,63,81,ui::line);
    p.text(a?wide(a->title):s.from.empty()?wide(sceneName(s.scene)):wide(s.from),x+76,y,w-76,20,13.5f,ui::text,600);
    p.text(!s.from.empty()?L"Out of the arcade":wide(sceneGroup(s.scene)),x+76,y+19,w-76,17,11.5f,ui::dim,400);
    button(x+76,y+50,86,26,L"Change",[this]{openTab(song.sections[size_t(sectionA)].from.empty()?TAB_SCENES:TAB_ARCADE);},{});
    button(x+166,y+50,w-166,26,L"Shuffle",[this]{edit([](Section& q){q.seed=q.seed*69069u+1u;});},{.off=!s.from.empty(),.tip=L"The same scenery, placed in another way"});
    y+=96;
    if(!s.from.empty()){
        caption(L"Begins at its bar",x,y,half);caption(L"Colors",x+half+10,y,half);y+=17;
        entry("take",x,y,half-60,std::to_wstring(s.take+1),[this](const std::wstring& t){const int v=_wtoi(t.c_str())-1;if(v<0||v>1999)return false;edit([v](Section& q){q.take=v;});return true;});
        button(x+half-56,y,26,26,L"",[this]{edit([](Section& q){q.take=std::max(0,q.take-1);});},{.icon="minus",.tip=L"A bar earlier"});button(x+half-28,y,26,26,L"",[this]{edit([](Section& q){++q.take;});},{.icon="plus",.tip=L"A bar later"});
        segments(x+half+10,y,half,{L"Original",L"Mine"},s.tinted,[this](int i){edit([i](Section& q){q.tinted=i;});},L"Colors");y+=38;
    }
    if(s.from.empty()||s.tinted){caption(L"Colors: "+wide(kPalettes[s.palette]),x,y,w);y+=18;y=swatches(x,y,w,s.palette,[this](int i){edit([i](Section& q){q.palette=i;});})+10;}
    caption(L"How it begins",x,y,half);caption(L"Moving pattern",x+half+10,y,half);y+=17;
    chooser(x,y,half,L"How it begins",ENTERS,s.enter,[](int i){return wide(kEnters[i]);},[this](int i){edit([i](Section& q){q.enter=i;});if(song.sections[size_t(sectionA)].bar)go(song.sections[size_t(sectionA)].bar*song.bar()+.15);},sectionA==0);
    chooser(x+half+10,y,half,L"Moving pattern",8,s.pattern,[](int i){return std::wstring(kPatterns[i+1]);},[this](int i){edit([i](Section& q){q.pattern=i;});},false,-1);y+=38;
    const bool own=s.from.empty();
    caption(L"Camera",x,y,half);caption(L"Track",x+half+10,y,half);y+=17;
    chooser(x,y,half,L"Camera",kCameraCount,s.camera,[own](int i){return own?wide(kCameras[i]):L"From the arcade";},[this](int i){edit([i](Section& q){q.camera=i;});},!own);
    chooser(x+half+10,y,half,L"Track",kMoveCount,s.move,[own](int i){return own?wide(kMoves[i]):L"From the arcade";},[this](int i){edit([i](Section& q){q.move=i;});},!own);y+=38;
    if(own){caption(L"Energy",x,y,w);y+=17;segments(x,y,w,{L"Calm",L"Normal",L"Wild"},s.energy,[this](int i){edit([i](Section& q){q.energy=i;});},L"Energy");y+=40;}
    p.line(x,y,x+w,y,ui::edge);y+=10;
    heading(L"ADDED OBJECTS",x,y,w-80);button(x+w-70,y-4,70,24,L"Add",[this]{effect=-1;openTab(TAB_OBJECTS);},{.icon="plus",.plain=true,.tip=L"Choose one in the library"});y+=26;
    if(s.extra.empty()){say_(L"Any object of the game can join in.",x,y,w,20,ui::faint_);y+=24;}
    for(size_t i=0;i<s.extra.size();++i){
        const auto& l=s.extra[i];
        const bool open_=layerOpen==int(i);
        const float high=open_?172.f:34.f;
        p.rounded(x,y,w,high,5,ui::control,ui::line);
        shot("o:"+l.object,x+5,y+5,24,24);
        p.text(wide(l.object),x+38,y,w-110,33,12.5f,ui::text,open_?600:400);
        target(x,y,w-34,34,[this,i]{layerOpen=layerOpen==int(i)?-1:int(i);reveal=true;},{},wide(l.object)).cursor=IDC_ARROW;
        p.icon("down",x+w-52,y+12,10,ui::dim);
        button(x+w-32,y+4,26,26,L"",[this,i]{edit([i](Section& q){if(i<q.extra.size())q.extra.erase(q.extra.begin()+ptrdiff_t(i));});layerOpen=-1;},{.icon="delete",.plain=true,.tip=L"Remove "+wide(l.object)});
        if(open_){
            const float in=x+8,room=w-16,h2=(room-8)/2;
            const auto set=[this,i](auto f){edit([&](Section& q){if(i<q.extra.size())f(q.extra[i]);});};
            float q=y+38;
            chooser(in,q,h2,L"Where",WAYS,l.way,[](int k){return wide(kWays[k]);},[=](int k){set([k](Layer& z){z.way=k;});});
            chooser(in+h2+8,q,h2,L"Motion",5,l.motion,[](int k){return std::wstring(kMotions[k]);},[=](int k){set([k](Layer& z){z.motion=k;});});q+=32;
            chooser(in,q,h2,L"Size",5,l.size,[](int k){return std::wstring(kSizes[k]);},[=](int k){set([k](Layer& z){z.size=k;});});
            chooser(in+h2+8,q,h2,L"Amount",3,l.amount,[](int k){return std::wstring(kAmounts[k]);},[=](int k){set([k](Layer& z){z.amount=k;});});q+=32;
            chooser(in,q,h2,L"Drawn as",4,l.lines,[](int k){return std::wstring(kDrawn[k]);},[=](int k){set([k](Layer& z){z.lines=k;});});
            roles(in+h2+8,q,h2,l.color,s.palette,[=](int k){set([k](Layer& z){z.color=k;});});q+=32;
            button(in,q,h2,26,L"Duplicate",[this,i]{edit([i](Section& z){if(i<z.extra.size()&&z.extra.size()<12)z.extra.insert(z.extra.begin()+ptrdiff_t(i),z.extra[i]);});},{});
        }
        y+=high+6;
        if(open_&&std::exchange(reveal,false))if(const float over=y+8-clip.y-clip.h;over>0){sideRolls[SIDE_PICKED].at+=over;sideRolls[SIDE_PICKED].most+=over;again=true;}
    }
    return y;
}
bool reveal=false;                     ///< The list has to move so that the open one is seen.
int layerOpen=-1;                      ///< The added object whose settings are shown.
/** The six roles of colors. */
template<class F> void roles(float x,float y,float w,int now,int palette,F set){
    const auto& c=kColors[std::clamp(palette,0,kPaletteCount-1)];
    const unsigned show[]={c.main,c.light,c.other,mix(c.main,0,.6),0xffffff,0xffa060};
    const float each=(w-20)/6;
    for(int i=0;i<6;++i){
        const float a=x+(each+4)*float(i);
        p.rounded(a,y+2,each,22,4,0xff000000|show[i]);
        if(i==5){p.box(a+each*.33f,y+2,each*.34f,22,0xff80f0a0);p.box(a+each*.66f,y+2,each*.3f,22,0xff70c8ff);}
        p.rounded(a,y+2,each,22,4,0,now==i?0xffffffff:hot(a,y+2,each,22)?ui::dim:ui::line,now==i?2.f:1.f);
        target(a,y+2,each,22,[set,i]{set(i);},kRoles[i]);
    }
}
/** Changes the chosen effect. */
template<class F> void editMoment(F f){
    if(effect<0||effect>=int(song.moments.size()))return;
    change([&]{f(song.moments[size_t(effect)]);});
    const auto m=song.moments[size_t(effect)];
    change([&]{sortMoments();});
    for(size_t i=0;i<song.moments.size();++i)if(song.moments[i]==m)effect=int(i);
    const double t=song.seconds(m.at+std::min(m.len/2,kBeat/2));
    if(!player.playing()&&std::abs(head-t)>song.seconds(m.len))go(t);
}
float effectSide(float x,float y,float w){
    const auto m=song.moments[size_t(effect)];
    const float half=(w-10)/2;
    p.rounded(x,y+2,16,16,4,tintOf(m.kind));
    p.text(wide(kMoments[m.kind]),x+26,y-1,w-60,22,14,ui::text,600);
    button(x+w-28,y-3,28,26,L"",[this]{removePicked();},{.icon="delete",.plain=true,.tip=L"Remove this effect (Del)"});y+=24;
    say_(L"Bar "+std::to_wstring(m.at/kBar+1)+L", beat "+std::to_wstring(m.at%kBar/kBeat+1)+L"   \x00b7   "+clockText(song.seconds(m.at)),x,y,w,18,ui::faint_,11.5f);y+=28;
    caption(L"Kind",x,y,w);y+=17;
    chooser(x,y,w,L"Kind",Moment::KINDS,m.kind,[](int i){return wide(kMoments[i]);},[this](int i){editMoment([i](Moment& q){q.kind=i;if(i==Moment::TEXT&&(q.object.empty()||findObject(q.object)>=0))q.object="YOUR TEXT";else if(i!=Moment::TEXT&&findObject(q.object)<0)q.object.clear();});});y+=40;
    if(m.kind==Moment::TEXT){
        caption(L"Words",x,y,w);y+=17;
        entry("words",x,y,w,wide(m.object),[this](const std::wstring& t){const auto u=utf8(t.substr(0,60));editMoment([&](Moment& q){q.object=u;});return true;},L"Your text",L"A to Z, numbers, and \x30b4 \x30aa \x30e9 \x30e0 \x30c0. | begins a new line");y+=30;
        button(x,y,half,24,L"\x30b4\x30b4\x30b4\x30b4",[this]{editMoment([](Moment& q){q.object="\xe3\x82\xb4\xe3\x82\xb4\xe3\x82\xb4\xe3\x82\xb4";});},{.plain=true,.tip=L"Menacing"});button(x+half+10,y,half,24,L"\x30aa\x30e9\x30aa\x30e9",[this]{editMoment([](Moment& q){q.object="\xe3\x82\xaa\xe3\x83\xa9\xe3\x82\xaa\xe3\x83\xa9";});},{.plain=true,.tip=L"Ora ora"});y+=34;
    }
    if(showsObject(m.kind)){
        caption(L"Object",x,y,w);y+=17;
        const auto name=m.object.empty()?std::string(m.kind==Moment::BARRAGE?"Fist with thumb":m.kind==Moment::RAIN?"Cherry petal":"Star"):m.object;
        shot("o:"+name,x,y,44,44);p.frame(x+.5f,y+.5f,43,43,ui::line);p.text(wide(name),x+54,y,w-130,43,12.5f,ui::text,400);
        button(x+w-76,y+9,76,26,L"Choose",[this]{openTab(TAB_OBJECTS);},{});y+=56;
    }
    if(m.kind!=Moment::DARK&&m.kind!=Moment::STOP&&m.kind!=Moment::SHAKE&&m.kind!=Moment::PUNCH){caption(L"Color",x,y,w);y+=17;roles(x,y,w,m.color,song.sections[size_t(sectionAt(song,m.at/kBar))].palette,[this](int i){editMoment([i](Moment& q){q.color=i;});});y+=38;}
    caption(L"Strength",x,y,w);y+=17;
    segments(x,y,w,{L"Soft",L"Normal",L"Strong"},m.power,[this](int i){editMoment([i](Moment& q){q.power=i;});},L"Strength");y+=40;
    caption(L"Length in beats",x,y,half);y+=17;
    wchar_t b[20];swprintf_s(b,L"%g",double(m.len)/kBeat);
    entry("length",x,y,half-10,b,[this](const std::wstring& t){const double v=_wtof(t.c_str());if(v<.125||v>64)return false;editMoment([v](Moment& q){q.len=int(std::lround(v*kBeat));});return true;});
    button(x+half,y,(half)/2-2,26,L"\x00f7 2",[this]{editMoment([](Moment& q){q.len=std::max(12,q.len/2);});},{.tip=L"Half as long"});button(x+half+half/2+2,y,half/2-2,26,L"\x00d7 2",[this]{editMoment([](Moment& q){q.len=std::min(64*kBeat,q.len*2);});},{.tip=L"Twice as long"});y+=42;
    if(m.kind==Moment::ROLL){say_(L"Slides turn with the camera here.",x,y,w,20,ui::warn);y+=24;}
    button(x,y,w,28,L"Duplicate after it",[this]{auto q=song.moments[size_t(effect)];q.at+=std::max(q.len,kBeat);change([&]{song.moments.push_back(q);sortMoments();});for(size_t i=0;i<song.moments.size();++i)if(song.moments[i]==q)effect=int(i);},{.icon="copy"});
    return y+34;
}
float notesSide(float x,float y,float w){
    const float half=(w-10)/2;
    p.text(std::to_wstring(chosen.size())+(chosen.size()==1?L" note":L" notes")+L" in "+wide(kLevelNames[level]),x,y-1,w,22,14,ui::text,600);y+=30;
    const Note* n=noteAt(*chosen.begin());
    if(!n)return y;
    say_(L"Bar "+std::to_wstring(n->at/kBar+1)+L", beat "+std::to_wstring(n->at%kBar/kBeat+1)+L"   \x00b7   "+clockText(song.seconds(n->at)),x,y-6,w,18,ui::faint_,11.5f);y+=20;
    caption(L"Kind",x,y,w);y+=17;
    int k=0;
    for(int i=0;i<int(std::size(kTools));++i)if(kTools[i].kind==n->kind)k=i;
    chooser(x,y,w,L"Kind",int(std::size(kTools)),k,[](int i){return std::wstring(kTools[i].name);},[this](int i){tool=i;retool();});y+=38;
    if(n->kind=='S'||n->kind=='V'||n->kind=='D'){caption(L"Direction",x,y,w);y+=17;dropdown(x,y,w,n->kind=='D'?(n->dir==0?L"Apart":n->dir==1?L"Together":L"Both up"):kDirections[n->dir&7],[this,k]{tool=k;directionMenu(mx,my);return std::exchange(menu,{}).items;},L"Direction");y+=38;}
    if(n->kind=='o'||n->kind=='x'){tick(x,y,w,L"Flies in from the side",n->fly,[this,on=!n->fly]{change([&]{for(auto& q:notes())if(chosen.contains(q.at)&&(q.kind=='o'||q.kind=='x'))q.fly=on;});});y+=32;}
    button(x,y,half,28,L"Mirror",[this]{mirror();},{});button(x+half+10,y,half,28,L"Delete",[this]{removeChosen();},{});
    return y+34;
}
float songSide(float x,float y,float w){
    const float half=(w-10)/2;
    const bool over=hot(x,y,104,104);
    if(!cover&&!sound.cover.empty())if(const auto i=p.read(sound.cover.data(),sound.cover.size(),400))cover=p.bitmap(i.Get());
    if(cover)p.picture(cover.Get(),x,y,104,104);else{p.box(x,y,104,104,ui::field);p.icon("image",x+38,y+30,28,ui::faint_);p.text(L"No cover",x,y+62,104,20,11.5f,ui::faint_,400,MIDDLE);}
    p.frame(x+.5f,y+.5f,103,103,over?ui::dim:ui::line);
    target(x,y,104,104,[this]{chooseCover();},L"Choose a picture, or drop one on the window",L"Cover");
    const auto word=[this](std::string Song::*m){return [this,m](const std::wstring& t){change([&]{song.*m=utf8(t.substr(0,90));});return true;};};
    const float rx=x+116,rw=w-116;
    caption(L"Title",rx,y,rw);entry("title",rx,y+16,rw,wide(song.title),word(&Song::title),L"Name of the song");
    caption(L"Artist",rx,y+52,rw);entry("artist",rx,y+68,rw,wide(song.artist),word(&Song::artist),L"Who made the music");y+=116;
    caption(L"Made by",x,y,w);y+=17;
    entry("charter",x,y,w,wide(song.charter),word(&Song::charter),L"Your name");y+=42;
    p.line(x,y,x+w,y,ui::edge);y+=10;
    heading(L"TEMPO",x,y,w);y+=22;
    const auto setTempo=[this](double t){if(t<40||t>400)return false;change([&]{const auto was=song;song.tempo=std::round(t*1000)/1000;song.settle();song.follow(was);});return true;};
    wchar_t b[60];
    swprintf_s(b,L"%g",song.tempo);
    caption(L"Beats a minute",x,y,half);caption(L"First beat, ms in the file",x+half+10,y,half);y+=17;
    entry("tempo",x,y,half,b,[=](const std::wstring& t){wchar_t* e=nullptr;const double v=wcstod(t.c_str(),&e);return e!=t.c_str()&&setTempo(v);});
    swprintf_s(b,L"%.0f",song.first*1000);
    const auto setFirst=[this](double ms){if(ms<-5000||ms>600000)return false;change([&]{const auto was=song;song.first=ms/1000;if(song.shift()<-.5||song.shift()+song.sound<.8)song.settle();song.follow(was);});return true;};
    entry("first",x+half+10,y,half,b,[=](const std::wstring& t){wchar_t* e=nullptr;const double v=wcstod(t.c_str(),&e);return e!=t.c_str()&&setFirst(v);});y+=32;
    const float q=(w-18)/4;
    button(x,y,q,26,L"\x00f7 2",[=,this]{setTempo(song.tempo/2);},{.tip=L"Half the tempo"});button(x+q+6,y,q,26,L"\x00d7 2",[=,this]{setTempo(song.tempo*2);},{.tip=L"Double the tempo"});
    button(x+2*(q+6),y,2*q+6,26,tapTimes.size()>1?tapText():L"Tap the beat",[this]{tapTempo();},{.icon="tap",.tip=L"Play the music and click here on every beat, at least eight times (T)"});y+=32;
    button(x,y,q,26,L"\x2212" L"10 ms",[=,this]{setFirst(song.first*1000-10);},{});button(x+q+6,y,q,26,L"+10 ms",[=,this]{setFirst(song.first*1000+10);},{});
    button(x+2*(q+6),y,q,26,L"\x2212" L"1 beat",[=,this]{setFirst(song.first*1000-60000/song.tempo);},{.tip=L"The bar begins a beat earlier"});button(x+3*(q+6),y,q,26,L"+1 beat",[=,this]{setFirst(song.first*1000+60000/song.tempo);},{.tip=L"The bar begins a beat later"});y+=36;
    wave(x,y,w,64);y+=72;
    say_(L"Play with the metronome: clicks have to fall on the beat.",x,y,w,18,ui::faint_,11.5f);y+=30;
    p.line(x,y,x+w,y,ui::edge);y+=10;
    heading(L"LENGTH AND SOUND",x,y,w);y+=22;
    caption(L"Music begins at",x,y,half);caption(L"Song ends at",x+half+10,y,half);y+=17;
    p.text(clockText(std::max(0.,song.shift()+song.sound)),x,y,half-66,26,12.5f,ui::text,400);
    for(int more:{-1,1})button(more<0?x+half-62:x+half-30,y,30,26,L"",[=,this]{change([&]{const auto was=song;song.lead+=more;song.follow(was);});},{.icon=more<0?"minus":"plus",.off=!song.canLead(more),.tip=more<0?L"A bar of silence less before the music. Everything moves along":L"A bar of silence more before the music, when a song begins too suddenly. Everything moves along"});
    entry("end",x+half+10,y,half,clockText(song.end),[this](const std::wstring& s){const double v=readClock(s);if(v<10||v>std::min(double(custom::kLongest)-5,double(sound.file.size()/2)/kRate+song.shift()+.01))return false;change([&]{song.end=v;});return true;});y+=38;
    caption(L"Fades out over",x,y,half);caption(L"Volume "+std::to_wstring(song.volume)+L" %",x+half+10,y,half);y+=17;
    swprintf_s(b,L"%.1f s",song.fade);
    entry("fade",x,y,half,b,[this](const std::wstring& s){const double v=readClock(s);if(v<0||v>30)return false;change([&]{song.fade=v;});return true;});
    slide(x+half+10,y,half,float(song.volume)/100,[this](float v){song.volume=std::clamp(int(v*100+.5f),5,100);});y+=38;
    caption(L"Preview in the song list",x,y,w);y+=17;
    const float third=(w-20)/3;
    entry("from",x,y,third,clockText(song.from),[this](const std::wstring& s){const double v=readClock(s);if(v<0||v>song.end-3)return false;change([&]{song.from=v;song.to=std::min(song.end,std::max(song.to,v+3));});return true;});
    entry("to",x+third+10,y,third,clockText(song.to),[this](const std::wstring& s){const double v=readClock(s);if(v<song.from+2.5||v>song.end+.01)return false;change([&]{song.to=v;});return true;});
    button(x+2*third+20,y,third,26,stopAt>0?L"Stop":L"Listen",[this]{if(stopAt>0){play(false);return;}go(song.from);play(true);stopAt=song.to;},{.icon=stopAt>0?"pause":"play"});
    return y+30;
}
/** A value between 0 and 1. */
template<class F> void slide(float x,float y,float w,float v,F set){
    p.rounded(x,y+11,w,4,2,ui::line);p.rounded(x,y+11,w*v,4,2,ui::accent);p.dot(x+w*v,y+13,hot(x-6,y,w+12,26)?7.f:6.f,0xffffffff);
    auto& t=target(x-6,y,w+12,26,{});
    const auto f=[=,this](float px,float){set(std::clamp((px-x)/w,0.f,1.f));again=true;};
    t.down=[=,this](float px,float py){keep();f(px,py);};t.move=f;t.up=[this]{if(song==past.back())past.pop_back();else changed();};
}
/** The music around the playhead, close, with its beats: it can be dragged under them. */
void wave(float x,float y,float w,float h){
    p.rounded(x,y,w,h,4,ui::field,ui::line);
    const double span=2.4,from=head-span*.35,beat=60/song.tempo;
    const auto at=[&](double s){return x+float((s-from)/span)*w;};
    p.t->PushAxisAlignedClip(D2D1::RectF(x+1,std::max(y+1,clip.y),x+w-1,std::min(y+h-1,clip.y+clip.h)),D2D1_ANTIALIAS_MODE_ALIASED);
    for(float q=x;q<x+w;q+=2){const double s=from+(q-x)/w*span;const float z=std::max(.6f,std::min(1.f,loud(s,s+span/w*2)*1.05f)*(h*.42f));p.box(q,y+h/2-z,1.4f,2*z,ui::wave);}
    for(long long k=(long long)std::ceil(from/beat-1e-6);k*beat<from+span;++k){const bool bar=((k%4)+4)%4==0;p.line(at(k*beat),y,at(k*beat),y+h,bar?ui::accent:0x66ffffff,bar?1.6f:1.f);}
    p.box(at(head)-.75f,y,1.5f,h,ui::head);
    p.t->PopAxisAlignedClip();
    auto& t=target(x,y,w,h,{},L"Drag the music until its peaks sit on the lines",L"wave");
    t.cursor=IDC_SIZEWE;
    t.down=[this](float px,float){dragX=px;dragFirst=song.first;keep();};
    t.move=[=,this](float px,float){song.first=dragFirst-double(px-dragX)/w*span;again=true;};
    t.up=[this]{if(song==past.back()){past.pop_back();return;}if(song.shift()<-.5||song.shift()+song.sound<.8)song.settle();song.follow(past.back());changed();};
}
double dragFirst=0;
std::vector<double> tapTimes;          ///< Moments of the song at which the beat was tapped.
ULONGLONG tapLast=0;
std::wstring tapText()const{wchar_t b[40];const double t=tapTimes.size()>1?60*double(tapTimes.size()-1)/(tapTimes.back()-tapTimes.front()):0;swprintf_s(b,L"%.1f",t);return b;}
void tapTempo(){
    if(!player.playing())play(true);
    const double t=player.now();
    if(GetTickCount64()-tapLast>2500||(!tapTimes.empty()&&t<=tapTimes.back()))tapTimes.clear();
    tapLast=GetTickCount64();tapTimes.push_back(t);again=true;
    if(tapTimes.size()<8)return;
    const double rough=60*double(tapTimes.size()-1)/(tapTimes.back()-tapTimes.front());
    // the exact value is the nearest one that the music itself has
    std::vector<float> v(sound.heard.beat.size());
    for(size_t i=0;i<v.size();++i)v[i]=sound.heard.beat[i]+sound.heard.low[i];
    const double looks=double(kRate)/kHop;
    double best=rough,most=-1;
    for(double q=rough*.97;q<=rough*1.03;q+=.02)if(const double r=std::abs(pull(v,q/60/looks));r>most){most=r;best=q;}
    for(double d=.01;d>.0005;d/=2)for(double e:{-d,d})if(const double r=std::abs(pull(v,(best+e)/60/looks));r>most){most=r;best+=e;}
    if(std::abs(best-std::round(best))<.04)best=std::round(best);
    if(std::abs(best-song.tempo)>.0005)change([&]{
        const auto was=song;
        const double near_=song.first;
        song.tempo=std::round(best*1000)/1000;
        const double beat=60/song.tempo;
        double f=findPhase(sound.heard,song.tempo);
        f+=std::round((near_-f)/beat)*beat;if(f<0)f+=beat;
        song.first=f;song.settle();song.follow(was);});
}
float checksSide(float x,float y,float w){
    struct Row {std::wstring name,text;bool good;std::function<void()> show;};
    std::vector<Row> rows;
    rows.push_back({L"Title and artist",song.title.empty()?L"The song needs a title.":song.artist.empty()?L"Nobody is named as the artist.":L"Both are there.",!song.title.empty(),[this]{side=SIDE_SONG;}});
    rows.push_back({L"Cover",sound.cover.empty()?L"It works without, but looks nicer with one.":L"It is there.",true,[this]{side=SIDE_SONG;}});
    for(int d=0;d<4;++d){
        const int n=countNotes(song.notes[d]),bad=int(std::count_if(problems[d].begin(),problems[d].end(),[](auto& q){return q.stops;}));
        if(d==3&&!n)continue;
        const auto first=problems[d].empty()?-1:problems[d][0].at;
        rows.push_back({wide(kLevelNames[d])+L", level "+std::to_wstring(levelOf(song,d)),!n?L"No notes yet. Simple, Normal and Hard are needed.":bad?wide(std::find_if(problems[d].begin(),problems[d].end(),[](auto& q){return q.stops;})->why):!problems[d].empty()?wide(problems[d][0].why):std::to_wstring(n)+L" notes, everything can be played.",n&&!bad,[this,d,first]{level=d;openTab(TAB_NOTES);side=SIDE_CHECKS;if(first>=0){chosen={first};go(song.seconds(first));scrollTo(first);}}});
    }
    for(auto& r:rows){
        const auto l=p.layout(r.text,w-36,60,12.f,400,false,LEFT,true);
        DWRITE_TEXT_METRICS m{};if(l)l->GetMetrics(&m);
        const float h=34+m.height;
        if(hot(x-6,y-4,w+12,h-2))p.rounded(x-6,y-4,w+12,h-2,5,ui::control);
        p.icon(r.good?"passed":"warning",x,y+2,18);
        p.text(r.name,x+30,y-1,w-30,20,12.5f,ui::text,600);
        l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);p.t->DrawTextLayout({x+30,y+18},l.Get(),p.plain(ui::dim));
        target(x-6,y-4,w+12,h-2,r.show,{},r.name);
        y+=h+4;
    }
    y+=6;p.line(x,y,x+w,y,ui::edge);y+=14;
    const auto l=lacks();
    button(x,y,w,32,L"Put into the game",[this]{if(ready())intoGame();},{.icon="game",.primary=l.empty(),.off=!l.empty(),.tip=l.empty()?L"Then it is in the song list of Play.exe":l[0]});y+=38;
    button(x,y,w,30,L"Save a file to share...",[this]{if(ready())share();},{.icon="save",.off=!l.empty()});
    return y+34;
}

// ---- The timeline
double scrollAt=0;                     ///< Place at its left edge, in parts of a beat.
float unit=0;                          ///< Points for a part of a beat, 0 before anything was drawn.
float laneX=0,laneW=1,noteY=0,noteH=1; ///< Where the tracks and the one of the notes are.
float X(double at)const{return laneX+float((at-scrollAt)*unit);}
double placeUnder(float x)const{return scrollAt+(x-laneX)/unit;}
int snapTo(double w)const{const int g=kGrids[grid].step;return std::max(0,int(std::lround(w/g))*g);}
void fitAll(){unit=laneW/float(std::max(1,song.bars()*kBar));scrollAt=0;again=true;}
void zoomBy(float by,float x){const double at=x<0?song.place(head):placeUnder(x);const float px=x<0?laneX+laneW/2:x;unit=std::clamp(unit*by,laneW/float(std::max(1,song.bars()*kBar)),3.6f);scrollAt=at-(px-laneX)/unit;holdScroll();again=true;}
void holdScroll(){scrollAt=std::clamp(scrollAt,0.,std::max(0.,song.bars()*double(kBar)-laneW/unit));}
/** Moves the timeline so that a place is seen. */
void scrollTo(int at){const double w=laneW/unit;if(at<scrollAt||at>scrollAt+w*.92){scrollAt=at-w*.12;holdScroll();}}
void timeline(float x,float y,float w,float h){
    p.box(x,y,w,h,ui::back);
    laneX=x+kHead;laneW=w-kHead-10;
    if(unit<=0)unit=.2f;
    unit=std::max(unit,laneW/float(song.bars()*kBar));
    holdScroll();
    const float ruler=24,waveH=38,sections=34,effects=38,low=24;
    const float y1=y+ruler,y2=y1+waveH,y3=y2+sections,y4=y3+effects,y5=y+h-low;
    noteY=y4;noteH=y5-y4;
    // names of the tracks
    p.box(x,y,kHead,h-low,ui::panel);
    const auto name=[&](const wchar_t* t,float a,float b){p.text(t,x+14,a,kHead-20,b,12,ui::dim,600);p.line(x,a+b,x+w,a+b,ui::edge);};
    name(L"Music",y1,waveH);name(L"Sections",y2,sections);name(L"Effects",y3,effects);
    p.line(x,y1,x+w,y1,ui::edge);
    p.text(L"Notes",x+14,y4+4,60,20,12,ui::dim,600);
    for(int d=0;d<4;++d){
        const float a=x+10+27.f*float(d),b=y4+26;
        const bool on=level==d;
        p.rounded(a,b,25,22,4,on?color::levels[d]:hot(a,b,25,22)?ui::hover:ui::control,on?0:ui::line);
        static constexpr const wchar_t* s[]={L"S",L"N",L"H",L"E"};
        p.text(s[d],a,b,25,21,12,on?0xff15161a:color::levels[d],700,MIDDLE);
        target(a,b,25,22,[this,d]{if(recording)stopRecording();level=d;chosen.clear();refreshClicks();if(tab!=TAB_NOTES)openTab(TAB_NOTES);},wide(kLevelNames[d])+L": "+std::to_wstring(countNotes(song.notes[d]))+L" notes",wide(kLevelNames[d])).cursor=IDC_ARROW;
    }
    if(noteH>74){p.text(wide(kLevelNames[level])+L", level",x+12,y4+52,80,18,11.5f,ui::dim,400);dropdownSmall(x+86,y4+52);if(noteH>94)p.text(std::to_wstring(countNotes(song.notes[level]))+L" notes",x+12,y4+70,100,18,11.5f,ui::faint_,400);}
    p.line(laneX,y,laneX,y+h-low,ui::edge);
    clips.push_back(clip);clip={laneX,y,laneW+10,h-low};
    p.t->PushAxisAlignedClip(D2D1::RectF(laneX,y,laneX+laneW+10,y+h-low),D2D1_ANTIALIAS_MODE_ALIASED);
    const double a0=scrollAt,a1=scrollAt+laneW/unit;
    const int bars=song.bars(),step=unit*kBar>54?1:unit*kBar>27?2:unit*kBar>13?4:8;
    if(loopTo>loopFrom){const float a=X(song.place(loopFrom)),b=X(song.place(loopTo));p.box(a,y,b-a,h-low,faint(ui::accent,loops?.10:.05));p.box(a,y+ruler-3,b-a,3,ui::accent);}
    for(int b=int(a0/kBar);b<=std::min(bars,int(a1/kBar)+1);++b){
        const float q=X(b*kBar);
        const bool named=b%step==0;
        if(named){p.line(q,y+10,q,y5,faint(0xffffffff,.13));if(b<bars)p.text(std::to_wstring(b+1),q+4,y+2,40,18,11,ui::dim,400);}
        else p.line(q,y+17,q,y5,faint(0xffffffff,.06));
        if(unit*kBeat>13)for(int k=1;k<4;++k)p.line(X(b*kBar+k*kBeat),y4,X(b*kBar+k*kBeat),y5,faint(0xffffffff,.055));
    }
    // the ruler and the music: where to go
    {
        auto& t=target(laneX,y,laneW,ruler+waveH,{},L"Click to go there. Shift and drag: a part to repeat",L"ruler");
        t.cursor=IDC_ARROW;
        if(shift||looping){
            t.down=[this](float px,float){looping=true;anchor=std::floor(placeUnder(px)/kBar)*kBar;loopFrom=loopTo=0;loops=true;};
            t.move=[this](float px,float){const double q=placeUnder(px);loopFrom=std::max(0.,song.seconds(std::min(anchor,std::floor(q/kBar)*kBar)));loopTo=std::min(song.end,song.seconds(std::max(anchor,std::ceil(q/kBar)*kBar)));again=true;};
            t.up=[this]{looping=false;if(loopTo<=loopFrom)loops=false;applyLoop();};
        }else{t.down=[this](float px,float){go(song.seconds(placeUnder(px)));};t.move=t.down;}
        t.right=[this]{loops=false;loopFrom=loopTo=0;applyLoop();};
    }
    const float waveY=y1+waveH/2;
    for(float q=std::max(laneX,X(0));q<std::min(laneX+laneW,X(bars*kBar));q+=2.4f){const double s=song.seconds(placeUnder(q));const float z=std::max(.5f,std::min(1.f,loud(s,s+song.seconds(2.4/unit)))*(waveH*.44f));p.box(q,waveY-z,1.6f,2*z,ui::wave);}
    sectionTrack(y2,sections);
    effectTrack(y3,effects);
    noteTrack(y4,noteH);
    {
        const float q=X(song.place(head));
        p.box(q-.75f,y+4,1.5f,h-low-4,recording?ui::warn:ui::head);p.fill(p.shape({{q-6,y+2},{q+6,y+2},{q+6,y+9},{q,y+15},{q-6,y+9}}).Get(),recording?ui::warn:ui::head);
    }
    p.t->PopAxisAlignedClip();
    clip=clips.back();clips.pop_back();
    // the whole song, and which part of it is seen
    const float ox=laneX,ow=laneW,oy=y5+5,oh=low-10;
    p.rounded(ox,oy,ow,oh,3,ui::field);
    const double all=double(bars)*kBar;
    for(size_t i=0;i<song.sections.size();++i){const float a=ox+float(song.sections[i].bar*kBar/all)*ow,b=ox+float(std::min(all,double(sectionEnd(song,i)*kBar))/all)*ow;p.box(a,oy,b-a-1,oh,faint(sectionColor(song.sections[i]),.28));}
    const float va=ox+float(scrollAt/all)*ow,vw=float(std::min(1.,laneW/unit/all))*ow;
    p.rounded(va,oy-2,vw,oh+4,3,faint(0xffffffff,hot(ox,oy-4,ow,oh+8)?.16:.10),ui::dim);
    p.box(ox+float(song.place(head)/all)*ow-.75f,oy-2,1.5f,oh+4,ui::head);
    auto& t=target(ox,oy-4,ow,oh+8,{},{},L"overview");
    t.cursor=IDC_ARROW;
    t.down=[=,this](float px,float){dragX=px;dragFrom=float(scrollAt);if(px<va||px>va+vw){scrollAt=(px-ox)/ow*all-laneW/unit/2;holdScroll();dragFrom=float(scrollAt);}};
    t.move=[=,this](float px,float){scrollAt=dragFrom+(px-dragX)/ow*all;holdScroll();again=true;};
    button(x+10,y5+2,24,20,L"",[this]{zoomBy(1/1.4f,-1);},{.icon="minus",.plain=true,.tip=L"Wider (Ctrl+Wheel)"});button(x+36,y5+2,24,20,L"",[this]{zoomBy(1.4f,-1);},{.icon="plus",.plain=true,.tip=L"Closer (Ctrl+Wheel)"});
    button(x+64,y5+2,50,20,L"Fit",[this]{fitAll();},{.plain=true,.tip=L"Show the whole song (Ctrl+0)"});
}
void dropdownSmall(float x,float y){
    const bool over=hot(x,y,30,18);
    p.rounded(x,y,30,18,3,over?ui::hover:ui::control,ui::line);p.text(std::to_wstring(levelOf(song,level)),x,y,30,17,11.5f,ui::text,600,MIDDLE);
    target(x,y,30,18,[this,x,y]{const int d=level;std::vector<Menu::Item> m{{"",L"By the notes: "+std::to_wstring(guessLevel(song,d)),[this,d]{change([&]{song.level[d]=0;});},song.level[d]==0}};const int now=levelOf(song,d);for(int l=std::max(1,now-3);l<=std::min(15,now+3);++l)m.push_back({"",L"Level "+std::to_wstring(l),[this,d,l]{change([&]{song.level[d]=l;});},song.level[d]==l});openMenu(x,y+20,170,m);},L"Change the level, 1 to 15",L"Level").cursor=IDC_ARROW;
}
bool looping=false;double anchor=0;    ///< A part is being marked, and where that began.
void sectionTrack(float y,float h){
    if(song.keeps()){const float a=X(0),b=X(song.bars()*kBar);p.rounded(a+1,y+4,b-a-2,h-8,4,ui::control,ui::line);p.text(L"The stage that came with the song",std::max(a,laneX)+10,y+4,300,h-9,12,ui::dim,400);return;}
    for(size_t i=0;i<song.sections.size();++i){
        const auto& s=song.sections[i];
        const float a=X(s.bar*kBar),b=X(sectionEnd(song,i)*kBar);
        if(b<laneX||a>laneX+laneW)continue;
        const auto c=sectionColor(s);
        const bool on=int(i)>=sectionA&&int(i)<=sectionB&&effect<0&&chosen.empty();
        p.rounded(a+1,y+4,b-a-2,h-8,4,mixed(0xff1d1e24,c,on?.42:hot(a,y,b-a,h)?.3:.2),on?0xffffffff:faint(c,.5),on?1.6f:1);
        const float ta=std::max(a,laneX)+10,tw=b-ta-8;
        if(tw>24){const auto what=s.from.empty()?wide(sceneName(s.scene)):L"Arcade: "+(arcadeStage(s.from)?wide(arcadeStage(s.from)->title):wide(s.from));p.text(wide(s.name),ta,y+4,tw,h-9,12,ui::text,600);const float nw=p.widthOf(wide(s.name),12,600)+10;if(tw-nw>50)p.text(what,ta+nw,y+4,tw-nw,h-9,11.5f,ui::dim,400);}
        if(s.enter&&i)p.icon("spark",a-5,y+h/2-5,10,0xffffffff);
        auto& t=target(a,y,b-a,h,[this,i]{effect=-1;chosen.clear();if(shift){sectionA=std::min(sectionA,int(i));sectionB=std::max(sectionB,int(i));}else{sectionA=sectionB=int(i);const double f=song.sections[i].bar*song.bar(),l=sectionEnd(song,i)*song.bar();if(!player.playing()&&(head<f||head>=l))go(f+std::min(song.bar(),(l-f)/2));}side=SIDE_PICKED;if(tab==TAB_NOTES||tab==TAB_EFFECTS)openTab(song.sections[i].from.empty()?TAB_SCENES:TAB_ARCADE);},{},wide(s.name));
        t.cursor=IDC_ARROW;
        t.right=[this,i]{effect=-1;chosen.clear();sectionA=sectionB=int(i);side=SIDE_PICKED;const int cut=std::clamp(int(std::lround(placeUnder(mx)/kBar)),song.sections[i].bar+1,std::max(song.sections[i].bar+1,sectionEnd(song,i)-1));
            openMenu(mx,my,200,{{"",L"Split here",[this,cut]{splitAt(cut);}},{"",L"Join with the next one",[this]{join();}},{},{"",L"Copy the look",[this,i]{lookCopied=song.sections[i];}},{"",L"Paste the look",[this]{if(lookCopied)edit([this](Section& q){const auto bar=q.bar;const auto name=q.name;q=*lookCopied;q.bar=bar;q.name=name;});}},{},{"",L"Repeat it",[this,i]{loops=true;loopFrom=song.sections[i].bar*song.bar();loopTo=std::min(song.end,sectionEnd(song,i)*song.bar());applyLoop();}}});};
    }
    for(size_t i=1;i<song.sections.size();++i){
        const float q=X(song.sections[i].bar*kBar);
        if(hot(q-4,y,8,h))p.box(q-1.5f,y+2,3,h-4,ui::accent);
        auto& t=target(q-4,y,8,h,{},{},L"border");
        t.cursor=IDC_SIZEWE;
        t.down=[this](float,float){keep();};
        t.move=[=,this](float px,float){const int b=std::clamp(int(std::lround(placeUnder(px)/kBar)),song.sections[i-1].bar+1,(i+1<song.sections.size()?song.sections[i+1].bar:song.bars())-1);song.sections[i].bar=b;again=true;};
        t.up=[this]{if(song==past.back())past.pop_back();else changed();};
    }
}
std::optional<Section> lookCopied;     ///< What a section looks like, to give it to others.
std::optional<Moment> effectCopied;
static unsigned mixed(unsigned a,unsigned b,double t){return 0xff000000|mix(a&0xffffff,b&0xffffff,t);}
void effectTrack(float y,float h){
    if(song.keeps())return;
    auto& empty=target(laneX,y,laneW,h,{},{},L"effects");
    empty.cursor=IDC_ARROW;
    const bool armed=tab==TAB_EFFECTS;
    empty.down=[this,armed](float px,float){if(armed&&placeUnder(px)<song.bars()*kBar)addMoment(snapTo(placeUnder(px)));else{effect=-1;}};
    for(size_t i=0;i<song.moments.size();++i){
        const auto& m=song.moments[i];
        const float a=X(m.at),b=std::max(a+14,X(m.at+m.len));
        if(b<laneX||a>laneX+laneW)continue;
        // those that overlap lie in two rows
        int row=0;
        for(size_t k=i;k--&&song.moments[k].at>m.at-kBar*2;)if(X(song.moments[k].at+song.moments[k].len)>a+1||X(song.moments[k].at)+14>a+1){row=1-rowOf[k%rowOf.size()];break;}
        rowOf[i%rowOf.size()]=row;
        const float top=y+3+float(row)*(h-6)/2,high=(h-8)/2;
        const bool on=effect==int(i);
        p.rounded(a,top,b-a-1,high,3,faint(tintOf(m.kind),on?1:.72),on?0xffffffff:0,1.6f);
        if(b-a>34)p.text(m.kind==Moment::TEXT?wide(m.object):wide(kMoments[m.kind]),a+5,top-1,b-a-8,high,10.5f,0xff15161a,600);
        auto& t=target(a,top,b-a-1,high,{},wide(kMoments[m.kind])+(m.object.empty()?L"":L": "+wide(m.object)),L"effect "+std::to_wstring(i));
        t.cursor=IDC_ARROW;
        t.down=[this,i](float px,float){effect=int(i);chosen.clear();side=SIDE_PICKED;dragX=px;dragAt=song.moments[i].at;dragLen=song.moments[i].len;moved=false;grabbed=-2;};
        const bool tail=mx>b-8&&b-a>22;
        if(tail)t.cursor=IDC_SIZEWE;
        t.move=[this,tail](float px,float){
            if(grabbed!=-2||effect<0||effect>=int(song.moments.size()))return;
            if(!moved){if(std::abs(px-dragX)<4)return;keep();moved=true;dragTail=tail;}
            auto& z=song.moments[size_t(effect)];
            if(dragTail)z.len=std::clamp(snapTo(dragAt+dragLen+(px-dragX)/unit)-z.at,12,64*kBeat);else z.at=snapTo(dragAt+(px-dragX)/unit);
            again=true;};
        t.up=[this]{grabbed=-1;if(moved){moved=false;const auto z=song.moments[size_t(effect)];sortMoments();for(size_t k=0;k<song.moments.size();++k)if(song.moments[k]==z)effect=int(k);if(song==past.back())past.pop_back();else changed();}else if(effect>=0&&effect<int(song.moments.size())&&!player.playing()){const auto& z=song.moments[size_t(effect)];go(song.seconds(z.at+std::min(z.len/2,kBeat/2)));}};
        t.right=[this,i]{effect=int(i);removePicked();};
    }
    if(armed&&!modal&&!holds&&hot(laneX,y,laneW,h)&&std::none_of(song.moments.begin(),song.moments.end(),[&](auto& m){return mx>=X(m.at)&&mx<std::max(X(m.at)+14,X(m.at+m.len));})){const float a=X(snapTo(placeUnder(mx)));p.rounded(a,y+3,std::max(40.f,float(kBeat)*unit),(h-8)/2,3,faint(tintOf(effectTool),.35),tintOf(effectTool));}
    if(song.moments.empty()&&!armed)p.text(L"No effects yet",std::max(X(0),laneX)+10,y,200,h,12,ui::faint_,400);
}
std::array<int,64> rowOf{};            ///< Row of the last effects, while they are drawn.
int dragAt=0,dragLen=0;bool dragTail=false;
/** Removes what is chosen: notes, or the effect. */
void removePicked(){
    if(!chosen.empty()){removeChosen();return;}
    if(effect>=0&&effect<int(song.moments.size())){change([&]{song.moments.erase(song.moments.begin()+effect);});effect=-1;}
}
// ---- Notes in the timeline
const char* iconOf(const Note& n)const{return n.kind=='S'?kSlideIcons[n.dir&7]:n.kind=='V'?kHoldIcons[n.dir&7]:n.kind=='D'?kDualIcons[std::min(n.dir,2)]:[&]{for(auto& t:kTools)if(t.kind==n.kind)return t.icon;return "hit";}();}
static unsigned barColor(char k){return k=='H'?0xffffdf70:k=='C'?0xffff993d:k=='V'?0xffc697ff:k=='W'?0xff9bff94:0xff76dbff;}
void drawNote(const Note& n,float x,float y,float size,double opacity=1){
    p.dot(x,y,size*.5f,faint(ui::back,opacity));
    p.icon(iconOf(n),x-size/2,y-size/2,size,n.kind=='S'&&(n.dir>=3&&n.dir<=6)?0xff3fb4ff:0,opacity);
}
Note placing{};bool places=false;      ///< A note is being placed.
int grabbed=-1,grabAt=0;bool moved=false,sizing=false; ///< A note is being moved, or its end.
float bandX=0,bandY=0;bool band=false; ///< Notes are being chosen with a frame.
static constexpr float kNear=15;       ///< So close to the line a click places a note. Farther away the mouse draws a frame.
void noteTrack(float y,float h){
    const float m=y+h/2;
    const int g=kGrids[grid].step,bars=song.bars();
    const auto& all=song.notes[level];
    p.box(laneX,y,laneW+10,h,ui::lane);
    p.line(std::max(laneX,X(0)),m,std::min(laneX+laneW,X(bars*kBar)),m,faint(0xffffffff,.35),1);
    if(g*unit>7)for(int a=std::max(0,int(scrollAt/g)*g);a<=std::min(double(bars*kBar),scrollAt+laneW/unit);a+=g)p.dot(X(a),m,a%kBeat?1.2f:1.8f,faint(0xffffffff,.4));
    auto& empty=target(laneX,y,laneW,h,{},{},L"notes");
    empty.cursor=IDC_CROSS;
    const auto seen=[&](double at){const float q=X(at);return q>laneX-30&&q<laneX+laneW+30;};
    const auto tail=[&](const Note& n,double o){const float a=X(n.at),b=X(n.at+n.len);const auto c=barColor(n.kind);p.rounded(a,m-5,b-a,10,3,faint(mixed(0xff14151a,c,.45),o),faint(c,o),1.2f);p.dot(b,m,5,faint(ui::back,o));p.ring(b,m,5,faint(c,o),1.8f);};
    for(auto& n:all)if(n.len&&X(n.at+n.len)>laneX&&X(n.at)<laneX+laneW)tail(n,1);
    for(size_t i=0;i<all.size();++i){
        const auto& n=all[i];
        if(n.len&&seen(n.at+n.len)){
            const float ex=X(n.at+n.len);
            auto& q=target(ex-7,m-11,14,22,{},L"Drag: longer or shorter",L"tail "+std::to_wstring(n.at));
            q.cursor=IDC_SIZEWE;q.down=[this,a=n.at](float,float){if(recording)return;keep();grabbed=a;sizing=true;};
            q.move=[this,g](float px,float){if(auto* z=noteAt(grabbed);z&&sizing){z->len=std::clamp(int(std::lround((placeUnder(px)-z->at)/g))*g,std::max(g,12),kHeld);again=true;}};q.up=[this]{endGrab();};
        }
        if(!seen(n.at))continue;
        const float x=X(n.at);
        int apart=4*kBar;
        if(i)apart=std::min(apart,n.at-all[i-1].at);
        if(i+1<all.size())apart=std::min(apart,all[i+1].at-n.at);
        const float size=std::clamp(float(apart)*unit*.98f,7.f,24.f);
        const bool on=chosen.contains(n.at);
        if(on)p.rounded(x-size/2-4,m-size/2-4,size+8,size+8,5,ui::accentDim,ui::accent,1.6f);
        drawNote(n,x,m,size);
        if(n.fly)p.line(x-size/2-5,m-size/2-3,x-size/2+1,m-size/2+2,ui::dim,1.4f);
        if(hot(x-size/2-1,m-14,size+2,28)&&!on)p.ring(x,m,size/2+3,ui::text,1.2f);
        auto& t=target(x-size/2-1,m-14,size+2,28,{},{},L"note "+std::to_wstring(n.at));
        t.down=[this,a=n.at](float,float){if(recording)return;effect=-1;if(tab!=TAB_NOTES)openTab(TAB_NOTES);side=SIDE_PICKED;if(ctrl){if(!chosen.erase(a))chosen.insert(a);grabbed=-1;}else{if(!chosen.contains(a))chosen={a};grabbed=grabAt=a;moved=sizing=false;}dragged=chosen;again=true;};
        t.move=[this](float px,float){
            if(grabbed<0)return;
            const int to=snapTo(placeUnder(px)),by=to-grabbed;
            if(!by||chosen.empty()||*chosen.begin()+by<0)return;
            if(!moved){keep();moved=true;}
            std::set<int> now;
            const auto base=past.back().notes[level];                   // from where they were at first
            std::vector<Note> keepers,movers;
            const int all_=to-grabAt;
            for(auto& z:base)(dragged.contains(z.at)?movers:keepers).push_back(z);
            for(auto& z:movers){z.at+=all_;now.insert(z.at);}
            std::erase_if(keepers,[&](auto& z){return now.contains(z.at);});
            keepers.insert(keepers.end(),movers.begin(),movers.end());
            song.notes[level]=std::move(keepers);sortNotes(song.notes[level]);
            chosen=now;grabbed=to;again=true;
        };
        t.up=[this]{endGrab();};
        t.right=[this,a=n.at]{change([&]{std::erase_if(notes(),[&](auto& z){return z.at==a;});});chosen.erase(a);};
    }
    const double under=placeUnder(mx);
    const auto mark=[&](const Note& n,double o){if(n.len)tail(n,o);drawNote(n,X(n.at),m,24,o);};
    if(places)mark(placing,1);
    else if(!recording&&!holds&&hot(laneX,y,laneW,h)&&under>=0&&std::abs(my-m)<kNear){const int a=snapTo(under);if(a<bars*kBar&&!noteAt(a))mark(make(a),.5);}
    empty.down=[this,m](float px,float py){
        if(recording)return;
        effect=-1;
        if(tab!=TAB_NOTES)openTab(TAB_NOTES);
        const int a=snapTo(placeUnder(px));
        if(std::abs(py-m)<kNear&&a<song.bars()*kBar){places=true;placing=make(a);if(isLong(placing.kind))placing.len=std::max(kGrids[grid].step,12);chosen.clear();}
        else{band=true;bandX=px;bandY=py;if(!ctrl)chosen.clear();}
        again=true;
    };
    empty.move=[this,m](float px,float py){
        if(places&&isLong(placing.kind))placing.len=std::clamp(snapTo(placeUnder(px))-placing.at,std::max(kGrids[grid].step,12),kHeld);
        if(places&&placing.kind=='S'){const float dx=px-X(placing.at),dy=m-py;if(std::hypot(dx,dy)>26)placing.dir=int(std::lround(std::atan2(dy,dx)/.7853982f)+8)&7;} // pull it into a direction
        if(band){chosen.clear();const double a=placeUnder(std::min(px,bandX)),b=placeUnder(std::max(px,bandX));if(std::min(py,bandY)<m+12&&std::max(py,bandY)>m-12)for(auto& n:notes())if(n.at>=a&&n.at<=b)chosen.insert(n.at);if(!chosen.empty())side=SIDE_PICKED;}
        again=true;
    };
    empty.up=[this]{
        if(places){places=false;const auto n=placing;change([&]{std::erase_if(notes(),[&](auto& z){return z.at==n.at;});notes().push_back(n);});if(n.kind=='S')slideDir=n.dir;if(!player.playing())go(song.seconds(n.at));}
        band=false;again=true;
    };
    empty.right=[this]{chosen.clear();};
    for(auto& q:problems[level])if(seen(q.at)){const float x=X(q.at);p.icon("warning",x-7,m-34,14,0,q.stops?1:.55);target(x-9,m-36,18,18,[this,a=q.at]{chosen={a};side=SIDE_PICKED;},wide(q.why));}
    if(band&&holds){const float a=std::min(mx,bandX),b=std::min(my,bandY);p.box(a,b,std::abs(mx-bandX),std::abs(my-bandY),faint(ui::accent,.16));p.frame(a,b,std::abs(mx-bandX),std::abs(my-bandY),ui::accent);}
    if(all.empty()&&!recording)p.text(L"Click on the line to place a note, or begin with a draft from the music (Notes, at the left).",std::max(X(0),laneX)+14,m-36,laneW-30,20,12,ui::faint_,400);
}
std::set<int> dragged;                 ///< Notes that were chosen when the dragging began.
Note make(int at)const{const char k=kTools[tool].kind;return {at,isLong(k)?kBeat:0,k,k=='S'?slideDir:k=='V'?holdDir:k=='D'?dualDir:0};}
void endGrab(){
    if(grabbed>=0&&(moved||sizing)){if(song==past.back())past.pop_back();else changed();}
    else if(grabbed>=0&&!player.playing())go(song.seconds(grabbed));
    grabbed=-1;moved=sizing=false;again=true;
}
/** Gives the chosen notes the kind of the tool. */
void retool(){
    const char k=kTools[tool].kind;
    change([&]{for(auto& n:notes())if(chosen.contains(n.at)){n.kind=k;n.dir=k=='S'?slideDir:k=='V'?holdDir:k=='D'?dualDir:0;n.len=isLong(k)?std::max(n.len,kBeat):0;n.fly=false;}});
}
void directionMenu(float x,float y){
    std::vector<Menu::Item> m;
    const char k=kTools[tool].kind;
    if(k=='D')for(int i=0;i<3;++i)m.push_back({kDualIcons[i],i==0?L"Apart":i==1?L"Together":L"Both up",[this,i]{dualDir=i;if(!chosen.empty())retool();},dualDir==i});
    else for(int i=0;i<8;i+=k=='V'?2:1)m.push_back({k=='V'?kHoldIcons[i]:kSlideIcons[i],kDirections[i],[this,i,k]{(k=='V'?holdDir:slideDir)=i;if(!chosen.empty())retool();},(k=='V'?holdDir:slideDir)==i,k=='S'&&i>=3&&i<=6?0xff3fb4ff:0});
    openMenu(x,y,160,m);
}
// ---- Sections
/** Changes the chosen sections, and shows one of them. */
template<class F> void edit(F f){
    change([&]{for(int i=sectionA;i<=sectionB;++i)f(song.sections[size_t(i)]);});
    const double a=song.sections[size_t(sectionA)].bar*song.bar(),b=sectionEnd(song,size_t(sectionB))*song.bar();
    if(!player.playing()&&(head<a||head>=b))go(a+std::min(song.bar(),(b-a)/2));
}
void splitHere(){if(song.keeps())return;const int b=int(std::lround(head/song.bar()));splitAt(b);}
void splitAt(int bar){if(bar<1||bar>=song.bars())return;change([&]{const int n=sectionAt(song,bar);if(song.sections[size_t(n)].bar==bar)return;auto s=song.sections[size_t(n)];s.bar=bar;s.seed=s.seed*69069u+7u;s.enter=FLOW;if(!s.from.empty())s.take+=bar-song.sections[size_t(n)].bar;song.sections.insert(song.sections.begin()+n+1,s);sectionA=sectionB=n+1;});}
void join(){change([&]{const int a=sectionA,b=sectionB>sectionA?sectionB:std::min(sectionA+1,int(song.sections.size())-1);if(a==b){if(a){song.sections.erase(song.sections.begin()+a);sectionA=sectionB=a-1;}return;}song.sections.erase(song.sections.begin()+a+1,song.sections.begin()+b+1);sectionB=sectionA;});}

// ---- Before a song is open
Roll startRoll;
void startPage(){
    const float w=std::min(980.f,wideNow-80),x=(wideNow-w)/2;
    p.box(0,0,wideNow,3,ui::accent);
    p.rounded(x,56,34,34,9,ui::accent);p.icon("song",x+8,64,18,0xffffffff);
    p.text(L"Song editor",x+46,48,400,30,22,ui::text,600);p.text(L"for Groove Coaster",x+46,74,400,20,12.5f,ui::dim,400);
    const float top=124,lw=300;
    const bool over=hot(x,top,lw,150);
    p.rounded(x,top,lw,150,10,over?ui::control:ui::panel,over?ui::accent:ui::line,over?1.6f:1);
    p.icon("plus",x+lw/2-14,top+34,28,ui::accent);p.text(L"New song",x,top+72,lw,26,16,ui::text,600,MIDDLE);p.text(L"Choose or drop a music file",x,top+98,lw,20,12.5f,ui::dim,400,MIDDLE);
    target(x,top,lw,150,[this]{chooseMusic();},L"MP3, WAV, FLAC, M4A, WMA or Opus",L"New song");
    button(x,top+162,lw,32,L"Open a song...",[this]{chooseSong();},{.icon="open"});
    const auto l=p.layout(L"The editor listens to the music and finds its tempo, its beat and its sections. It can draft the notes and a stage for you, and everything can be changed.\n\nNothing of your game files is ever changed.",lw,200,12.5f,400,false,LEFT,true);
    l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);p.t->DrawTextLayout({x,top+214},l.Get(),p.plain(ui::dim));
    const float rx=x+lw+40,rw=w-lw-40;
    heading(L"YOUR SONGS",rx,top-4,rw);
    float q=begin(startRoll,rx,top+20,rw,highNow-top-60);
    if(recent.empty())p.text(L"Songs that you make appear here.",rx,q+8,rw,22,12.5f,ui::faint_,400);
    for(size_t i=0;i<recent.size();++i){
        auto& r=recent[i];
        const bool on=hot(rx,q,rw-12,64);
        p.rounded(rx,q,rw-12,64,7,on?ui::control:ui::panel,on?ui::dim:ui::line);
        if(r.cover&&!r.shown)r.shown=p.bitmap(r.cover.Get());
        if(r.shown)p.picture(r.shown.Get(),rx+8,q+8,48,48);else{p.box(rx+8,q+8,48,48,ui::field);p.icon("song",rx+23,q+23,18,ui::faint_);}
        p.text(r.title,rx+70,q+11,rw-270,22,14,ui::text,600);p.text(r.artist,rx+70,q+33,rw-270,18,12,ui::dim,400);
        for(int d=0;d<4;++d)p.text(r.levels[d]?std::to_wstring(r.levels[d]):L"\x2013",rx+rw-176+38.f*float(d),q,34,63,14,r.levels[d]?color::levels[d]:ui::faint_,600,MIDDLE);
        target(rx,q,rw-12,64,[this,i]{openAny(recent[i].file);},r.file.filename().wstring(),r.title);
        q+=72;
    }
    end(q);
}

// ---- Over everything
void overlays(){
    if(!menu.items.empty()){
        float h=10;
        for(auto& i:menu.items)h+=i.text.empty()?9:26;
        p.rounded(menu.x+2,menu.y+4,menu.w,h,7,0x66000000);p.rounded(menu.x,menu.y,menu.w,h,7,0xff26282f,ui::line);
        float y=menu.y+5;
        for(size_t i=0;i<menu.items.size();++i){
            const auto& m=menu.items[i];
            if(m.text.empty()){p.line(menu.x+10,y+4.5f,menu.x+menu.w-10,y+4.5f,ui::line);y+=9;continue;}
            const bool over=mx>=menu.x&&mx<menu.x+menu.w&&my>=y&&my<y+26;
            if(over)p.rounded(menu.x+5,y,menu.w-10,26,4,ui::accentDim);
            float x=menu.x+12;
            if(m.on)p.icon("check",x,y+7,12,ui::accent);
            x+=20;
            if(!m.icon.empty()){p.icon(m.icon,x,y+4,18,m.tint);x+=26;}
            p.text(m.text,x,y,menu.x+menu.w-x-12,25,12.5f,ui::text,400);
            if(!m.keys.empty())p.text(m.keys,menu.x+20,y,menu.w-34,25,11.5f,ui::faint_,400,RIGHT);
            Target t{};t.x=menu.x;t.y=y;t.w=menu.w;t.h=26;t.name=m.text;t.cursor=IDC_ARROW;t.click=[this,go=m.go]{menu={};if(go)go();};targets.push_back(std::move(t));
            y+=26;
        }
    }
    if(!dialog.buttons.empty()){
        p.box(0,0,wideNow,highNow,0x99000000);
        const auto l=p.layout(dialog.text,460,600,13,400,false,LEFT,true);
        DWRITE_TEXT_METRICS m{};if(l){l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);l->GetMetrics(&m);}
        const float h=128+m.height,w=520,x=(wideNow-w)/2,y=(highNow-h)/2;
        p.rounded(x,y+6,w,h,12,0x66000000);p.rounded(x,y,w,h,10,0xff22242a,ui::line);
        p.text(dialog.title,x+28,y+18,w-56,28,16,ui::text,600);p.t->DrawTextLayout({x+28,y+56},l.Get(),p.plain(ui::dim));
        float bx=x+w-28;
        for(size_t i=dialog.buttons.size();i--;){
            const size_t k=dialog.buttons.size()-1-i;
            const float bw=std::max(92.f,p.widthOf(dialog.buttons[k].first,12.5f,600)+32);
            bx-=bw;
            const float by=y+h-50;
            const bool over=mx>=bx&&mx<bx+bw&&my>=by&&my<by+32;
            p.rounded(bx,by,bw,32,6,k?over?ui::hover:ui::control:over?0xffff6ba8:ui::accent,k?ui::line:0);
            p.text(dialog.buttons[k].first,bx,by,bw,31,12.5f,0xffffffff,k?400:600,MIDDLE);
            Target t{};t.x=bx;t.y=by;t.w=bw;t.h=32;t.name=dialog.buttons[k].first;t.click=[this,go=dialog.buttons[k].second]{dialog={};go();};targets.push_back(std::move(t));
            bx-=10;
        }
    }
    if(!busy.empty()){
        p.box(0,0,wideNow,highNow,0x88000000);
        const float w=p.widthOf(busy,13,400)+92,x=(wideNow-w)/2,y=highNow/2-28;
        p.rounded(x,y,w,56,10,0xff22242a,ui::line);
        const float a=float(GetTickCount64()%1200)/1200*6.2831853f;
        for(int i=0;i<8;++i)p.dot(x+32+10*std::cos(a+float(i)*.785f),y+28+10*std::sin(a+float(i)*.785f),2.2f,faint(ui::accent,.15+.1*i));
        p.text(busy,x+60,y,w-70,55,13,ui::text,400);
    }
    if(!notice.empty()&&GetTickCount64()<noticeUntil){
        const float w=std::min(wideNow-60,p.widthOf(notice,12.5f,400)+36),x=(wideNow-w)/2,y=highNow-(page==START?60:lowHigh+92);
        p.rounded(x,y,w,32,16,0xf0303239,ui::line);p.text(notice,x+18,y,w-36,31,12.5f,ui::text,400,MIDDLE);
    }
    // the name of what the pointer rests on
    if(!modal&&busy.empty()&&!holds&&restedSince&&GetTickCount64()-restedSince>550)for(size_t i=targets.size();i--;)if(targets[i].has(mx,my)){
        if(targets[i].tip.empty())break;
        const auto l=p.layout(targets[i].tip,300,200,12,400,false,LEFT,true);
        DWRITE_TEXT_METRICS m{};if(l)l->GetMetrics(&m);
        const float w=m.width+18,h=m.height+12,x=std::clamp(mx+12,4.f,wideNow-w-4),y=my+22+h>highNow?my-h-8:my+22;
        p.rounded(x,y,w,h,5,0xff3a3d46,ui::line);p.text(targets[i].tip,x+9,y+5,m.width+6,m.height+2,12,ui::text,400,LEFT,false,true);
        break;
    }
}
