/** @file
 * The player's IC cards. The first one lies beside pc.ini, where it always was. Others have a folder of their own, `cards/<number>`. The game
 * makes the card itself when its folder has none: it asks for a name then. See port/pc/store.hpp. */
#pragma once
namespace launch {
/** An IC card. */
struct Card {
    int number;                    ///< 0 for the first one.
    bool made;                     ///< The game has written it. Else it asks for a name at the next start.
    Text name,                     ///< The player's name on it.
        used;                      ///< Day of its last change, such as 2026-12-31.
    bool earns;                    ///< Its songs have to be earned.
    int keys,                      ///< Keys that it has.
        opened;                    ///< Songs that keys have opened.
};
std::vector<Card> cards;           ///< As they were when readCards() looked.
constexpr int kCards=6;            ///< So many have room on the page.
/** The folder of a card.
 * @param n Its number. */
fs::path cardPath(int n){return n?profileDir()/L"cards"/std::to_wstring(n):profileDir();}
/** Settings of a card, by name.
 * @param n Number of the card.
 * @return What is in its card.ini. */
std::map<std::string,std::string> cardSettings(int n){
    std::map<std::string,std::string> out;
    std::ifstream in(cardPath(n)/L"card.ini");
    for(std::string line;std::getline(in,line);){
        while(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto at=line.find('=');
        if(line.empty()||line[0]=='#'||at==line.npos)continue;
        out[line.substr(0,at)]=line.substr(at+1);
    }
    return out;
}
/** Changes one setting of a card and keeps the others.
 * @param n Number of the card.
 * @param key Its name.
 * @param value Its value.
 * @return Whether it was written. */
bool setOfCard(int n,const std::string& key,const std::string& value){
    std::error_code e;
    const auto file=cardPath(n)/L"card.ini",part=cardPath(n)/L"card.ini.tmp";
    fs::create_directories(cardPath(n),e);
    if(!fs::exists(file,e)?bool(e):!std::ifstream(file))return false;  // it is there but cannot be read
    auto all=cardSettings(n);
    all[key]=value;
    std::ofstream out(part);
    out<<"# What belongs to this card alone. The game and Play.exe write this file.\n";
    for(auto& [k,v]:all)out<<k<<'='<<v<<'\n';
    out.close();
    return out&&MoveFileExW(part.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
}
/** Reads what the page shows about a card.
 * @param n Its number. */
Card readCard(int n){
    Card c{n,false,L"",L"",false,0,0};
    const auto file=cardPath(n)/L"arcade.sav";
    // The mark of port/flow/saves.cpp, then CardData: its number with 17 characters, and the name with 33.
    char head[8+17+33]{};
    std::ifstream in(file,std::ios::binary);
    if(in.read(head,sizeof head)&&!memcmp(head,"GCARC001",8)){
        c.made=true;
        head[sizeof head-1]=0;
        c.name=wide(head+25);
        WIN32_FILE_ATTRIBUTE_DATA about{};
        SYSTEMTIME utc{},t{};
        if(GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&about)&&FileTimeToSystemTime(&about.ftLastWriteTime,&utc)&&
            SystemTimeToTzSpecificLocalTime(nullptr,&utc,&t)){
            wchar_t day[16];
            swprintf_s(day,L"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);
            c.used=day;
        }
    }
    // A damaged card is no empty place: the game puts the newest copy back.
    std::error_code e;
    if(!c.made&&fs::file_size(file,e)>0&&!e){c.made=true;c.name=L"Needs repair";}
    auto s=cardSettings(n);
    c.earns=atoi(s["card.earn"].c_str())!=0;
    c.keys=std::max(0,atoi(s["card.keys"].c_str()));
    std::istringstream open(s["card.open"]);
    for(int song;open>>song;)++c.opened;
    return c;
}
/** Looks for all cards. The chosen one is there even when somebody has deleted its folder, because the game would make it again. */
void readCards(){
    std::vector<int> found{0};
    std::error_code e;
    for(fs::directory_iterator at(profileDir()/L"cards",e),end;!e&&at!=end;at.increment(e)){
        const auto sub=at->path().filename().wstring();
        if(sub.empty()||sub.size()>3||sub[0]==L'0'||sub.find_first_not_of(L"0123456789")!=sub.npos||!at->is_directory(e))continue;
        found.push_back(std::stoi(sub));
    }
    int& use=options["card.use"];
    if(use<0||use>999)use=0;
    if(std::find(found.begin(),found.end(),use)==found.end())found.push_back(use);
    std::sort(found.begin(),found.end());
    cards.clear();
    for(int n:found)cards.push_back(readCard(n));
}
/** The chosen card. */
const Card& chosenCard(){
    for(auto& c:cards)if(c.number==options["card.use"])return c;
    return cards.at(0);
}
/** What the player reads as its name.
 * @param c The card. */
Text cardName(const Card& c){return !c.made?L"New card":c.name.empty()?L"No name":c.name;}
/** Chooses a card for the next start.
 * @param n Its number. */
void useCard(int n){setOption("card.use",n);readCards();}
/** Chooses an empty card, so that the game asks for a name and makes it. One that is still empty is taken first. */
void addCard(){
    readCards();
    for(auto& c:cards)if(!c.made){useCard(c.number);return;}
    if(int(cards.size())>=kCards){errorBox(L"There is room for six cards. Remove one first.");return;}
    std::error_code e;
    int n=1;
    while(fs::exists(cardPath(n),e))++n;
    if(!setOfCard(n,"card.earn","0")){errorBox(L"Could not make a folder in test-profile\\cards. Check folder permissions.");return;}
    useCard(n);
}
/** Whether the songs of a card are all open or have to be earned. What it has earned stays in any case.
 * @param n Its number.
 * @param earns Whether they have to be earned. */
void setEarns(int n,bool earns){
    if(profileInUse(profileDir())){errorBox(L"The game is still running. Close it first.");return;}
    if(!setOfCard(n,"card.earn",earns?"1":"0"))errorBox(L"Could not save card.ini. Check folder permissions.");
    readCards();
}
/** Asks, then moves a card with everything that belongs to it to the Recycle Bin. Never the first one, which shares its folder with the
 * settings.
 * @param n Its number. */
void removeCard(int n){
    if(n<1)return;
    const auto c=readCard(n);
    if(profileInUse(profileDir())){errorBox(L"The game is still running. Close it first.");return;}
    std::error_code none;
    const bool copies=!fs::is_empty(cardPath(n)/L"card-copies",none);
    if((c.made||(copies&&!none))&&MessageBoxW(window,(L"Move the card \""+cardName(c)+L"\" with all of its scores to the Recycle Bin?").c_str(),name,
        MB_OKCANCEL|MB_ICONWARNING|MB_DEFBUTTON2)!=IDOK)return;
    auto from=cardPath(n).wstring();
    from.append(2,L'\0');                                              // a list of paths, which ends with an empty one
    SHFILEOPSTRUCTW work{window,FO_DELETE,from.c_str(),nullptr,FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_WANTNUKEWARNING|FOF_SILENT,FALSE,nullptr,nullptr};
    const int failed=SHFileOperationW(&work);
    std::error_code e;
    if(!work.fAnyOperationsAborted&&(failed||fs::exists(cardPath(n),e)))errorBox(L"Could not remove the card. Is one of its files open?");
    if(!fs::exists(cardPath(n),e)&&options["card.use"]==n)setOption("card.use",0);
    readCards();
}
void View::icCards(){
    button(L"‹  Overview",40,200,122,36,[]{navigate(0);});
    label(L"IC cards",179,196,230,44,20,text,true);
    button(L"New card",820,200,140,36,addCard);
    label(L"Choose the card to play with. Each one has its own scores, favorites, missions and coins.",40,241,920,32,15,muted);
    int y=280;
    for(size_t i=0;i<cards.size()&&i<size_t(kCards);++i,y+=46){
        const auto& c=cards[i];
        const int n=c.number;
        const bool on=n==options["card.use"];
        const bool hot=target(40,y,488,40,[n]{useCard(n);});
        box(40,y,488,40,on?0x403149:hot?0x302c3c:panel,6,on||hot?accent:edge);
        icon(on?0xe73e:0xe8c7,48,y,34,40,17,on?accent:muted);
        label(cardName(c),88,y,182,40,17,text,true);
        const auto some=[](int many,const wchar_t* what){return std::to_wstring(many)+what+(many==1?L"":L"s");};
        label(!c.made?Text(L"The game asks for a name"):c.earns?some(c.keys,L" key")+L"   ·   "+some(c.opened,L" song")+L" unlocked":L"Last used "+c.used,
            274,y,248,40,15,muted);
        segments(540,y+1,374,38,{L"Everything open",L"Earn songs"},c.earns,[n](int to){setEarns(n,to==1);});
        if(n)button(L"×",923,y+1,37,38,[n]{removeCard(n);},false,20);
    }
    label(L"Earn songs: 49 songs are locked. Every three finished songs give a key for one. Rank S opens Extra and levels above 10.",40,561,921,36,15,muted);
}
}
