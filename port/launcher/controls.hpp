/** @file
 * Native launcher view of the shared mapper session. */
#pragma once
namespace {
void redrawStick(size_t){launch::refresh();}
void showStatus(){launch::refresh();}
void compare(){launch::refresh();}
void showMapping(){launch::refresh();}
void showControllers(){launch::refresh();}
void showAll(){launch::refresh();}
}
namespace launch {
/** Native keyboard-accessible menu under a clicked field. */
int chooseItem(int x,int y,const std::vector<Text>& items,int current=-1){
    HMENU menu=CreatePopupMenu();
    for(int i=0;i<int(items.size());++i){
        Text literal;
        for(auto ch:items[i]){literal+=ch;if(ch=='&')literal+=ch;}
        AppendMenuW(menu,MF_STRING|(current==i?MF_CHECKED:0),UINT_PTR(i+1),literal.c_str());
    }
    POINT at{LONG(x*scale),LONG(y*scale)};
    ClientToScreen(window,&at);
    int picked=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,at.x,at.y,0,window,nullptr);
    DestroyMenu(menu);
    return picked-1;
}
/** Open an existing profile. Switching profiles counts as an edit until Save or Play. */
void selectProfile(){
    auto items=profiles->names();
    if(!profiles->has(profile))items.push_back(profile);
    int n=chooseItem(116,226,items,int(std::find(items.begin(),items.end(),profile)-items.begin()));
    if(n>=0&&profile!=items[n]&&leave()&&profiles->has(items[n])){load(items[n]);touched=true;}
}
/** Currently available controller names in the order DirectInput uses. */
std::vector<Text> deviceNames(){
    std::vector<Text> names{L"Keyboard only"};
    for(const auto& pad:pads.all)names.push_back(std::to_wstring(names.size())+L"  ·  "+pad.name);
    return names;
}
/** Set the controller of one booster. */
void selectDevice(int side,int x){
    auto& b=mapping[side];
    const auto choices=deviceNames();
    int n=chooseItem(x,312,choices,b.keys.device);
    if(n<0||n>count())return;
    b.keys.device=n;
    const auto* c=controller(side);
    b.name=c?c->name:L"";b.type=c?c->type:L"";b.id=c?c->id:L"";
    change();
}
bool extras=false;                 ///< The page shows the shortcuts, not the boosters.
void View::shortcutRows(){
    using namespace shortcuts;
    static const Set usual=standard();
    label(L"Shortcuts",40,234,268,36,19,text,true);
    label(L"One button, or several controls held together. For controllers with few buttons.",168,236,790,34,15,muted);
    for(int a=0;a<ACTIONS;++a){
        const int y=276+27*a;
        const auto& now=mapping.shortcuts[size_t(a)];
        const bool changed=now!=usual[size_t(a)],songs=a==MENU||a==RESTART;
        label(mapper::kActionNames[a],40,y,196,24,15);
        label(mapper::kActionKeys[a],236,y,40,24,14,muted,false,true);
        const bool mine=chord.active()&&chord.what()==a;
        button(mine?L"Press it now…":mapper::chordName(now,mapping,pads.all),284,y,420,23,[a]{askShortcut(a);},mine,14);
        button(L"×",710,y,26,23,[a]{setShortcut(a,{});},false,15);
        if(changed&&!usual[size_t(a)].empty())button(L"Default",744,y,74,23,[a]{setShortcut(a,usual[size_t(a)]);},false,14);
        else label(a==STOP?L"Hold for a second":now.empty()?L"":onlyBoosters(now)?L"In menus":songs?a==MENU?L"In menus and songs":L"In songs":L"In menus",
            752,y,208,24,14,muted);
    }
}
void View::controls(){
    label(L"Profile",39,189,80,36,16,text,true);
    button(profile+L"   ▾",116,191,270,34,selectProfile);
    button(L"•••",396,191,48,34,[]{
        switch(chooseItem(396,226,{L"New profile…",L"Copy profile…",L"Rename…",L"Delete…"})){
        case 0:makeProfile(false);break;
        case 1:makeProfile(true);break;
        case 2:renameProfile();break;
        case 3:removeProfile();break;
        }
    });
    segments(462,191,336,34,{L"Boosters",L"Shortcuts"},extras,[](int i){stopAsking();extras=i!=0;showStatus();});
    if(asking()&&!(chord.active()&&lastStep))button(chord.active()?L"Cancel":L"Cancel setup",812,191,148,34,[]{stopAsking();showStatus();},true);
    else button(touched?L"Save changes":L"Save profile",812,191,148,34,[]{if(save())message=L"Profile saved. These controls apply at launch.";},touched);
    if(extras)shortcutRows();
    else box(500,241,1,303,edge);
    for(int side=0;side<2&&!extras;++side){
        const int x=40+side*485;
        auto& k=mapping[side].keys;
        auto* pad=controller(side);
        const bool xbox=pad&&pad->xinput;
        label(side?L"Right booster":L"Left booster",x,234,268,36,19,text,true);
        button(L"Guided setup",x+298,237,137,30,[side]{ask(side,Want::button,true);});
        Text device=pad||!k.device?deviceNames()[k.device]:std::to_wstring(k.device)+L"  ·  Not connected";
        button(device+L"    ▾",x,276,435,32,[side,x]{selectDevice(side,x);});
        const unsigned bits=lit[side];
        Pen ring(color(muted),1.f);
        int cx=x+164,cy=346;
        g.DrawEllipse(&ring,cx-22,cy-22,44,44);
        dot(cx+int(std::clamp(stick[side].x,-1000L,1000L)*14/1000),
            cy+int(std::clamp(stick[side].y,-1000L,1000L)*14/1000),8,bits&15?accent:muted);
        for(int j=0;j<4;++j){
            int dx=j==2?-31:j==3?31:0,dy=j==0?-30:j==1?30:0;
            label(Text(1,L"▲▼◀▶"[j]),cx+dx-10,cy+dy-9,20,18,11,bits&(1<<j)?accent:muted,false,true);
        }
        dot(cx+103,cy,21,bits&16?accent:edge);
        g.DrawEllipse(&ring,cx+82,cy-21,42,42);
        if(!k.device){                     // the keyboard, a key in each line
            const Text names[]={L"Hit key",L"Up",L"Down",L"Left",L"Right"};
            const size_t at[]={4,0,1,2,3};
            const Want wants[]={Want::button,Want::up,Want::down,Want::left,Want::right};
            for(int i=0;i<5;++i){
                const int y=384+27*i;
                const size_t n=at[i];
                label(names[i],x,y,123,24,14);
                button(mapper::keyName(k.keyboard[n]),x+123,y,280,23,[side,want=wants[i]]{ask(side,want,false);},false,14);
                button(L"×",x+409,y,26,23,[side,n]{clearKey(side,n);},false,15);
            }
            label(L"These keys also work beside a controller.",x,519,435,30,14,muted);
            continue;
        }
        const Text labels[]={L"Hit button",L"Horizontal",L"Vertical",L"D-pad",L"Directions"};
        const Text values[]={mapper::buttonName(k.buttons[4],xbox),mapper::axisName(k.axisX,k.flipX),
                             mapper::axisName(k.axisY,k.flipY),k.hat?L"Direction pad "+std::to_wstring(k.hat):L"None"};
        for(int i=0;i<5;++i){
            int y=384+27*i;
            label(labels[i],x,y,123,24,14);
            if(i<4)button(values[i],x+123,y,280,23,[side,i]{ask(side,Want(i),false);},false,14);
            else for(int j=0;j<4;++j){
                Text val=Text(1,L"↑↓←→"[j])+L" "+(k.buttons[j]?std::to_wstring(k.buttons[j]):L"–");
                button(val,x+123+j*71,y,67,23,[side,j]{ask(side,Want(int(Want::up)+j),false);},false,14);
            }
            button(L"×",x+409,y,26,23,[side,i]{clear(side,Want(i));},false,15);
        }
        label(L"Threshold",x,519,120,30,14);
        meter(x+123,519,312,(k.threshold+5)/10,0,100,1,L"%",[side](int n){
            mapping[side].keys.threshold=std::max(1,n*10);change();
        });
    }
    auto note=asking()?question():message;
    if(note.empty())note=mapper::conflict(mapping,pads.all);
    if(note.empty())note=mapper::shortcutConflict(mapping,pads.all);
    const int total=count();
    const Text state=total?std::to_wstring(total)+(total==1?L" controller connected":L" controllers connected"):L"No controller connected";
    if(note.empty()&&extras)note=state+L".  Esc and F1 to F7 always work too. The boosters alone only count in menus, never in a song.";
    if(note.empty())note=state+L".  Select a binding, then press a control.    Keyboard    ·    "+mapper::keyNames(mapping[0].keys)+
        L"    /    "+mapper::keyNames(mapping[1].keys);
    auto split=note.find(L'\n');
    label(note.substr(0,split),38,555,925,split==Text::npos?40:21,14,asking()?accent:muted);
    if(split!=Text::npos)label(note.substr(split+1),38,576,925,21,14,warn);
}
}
