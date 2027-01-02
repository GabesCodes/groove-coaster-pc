/** @file
 * Shared pc.ini preferences. Only edited keys are merged into the latest file. */
#pragma once
namespace launch {
using Text=std::wstring;
using Values=std::map<std::string,int>;
/** Defaults match the PC menu and the game's first run. Missing keys stay missing. */
const Values defaults{
    {"picture.scale",1},{"picture.smooth",0},{"picture.wide",0},{"window.sides",1},{"window.full",0},
    {"picture.modern",0},{"picture.waits",0},{"hd.mode",0},{"hd.cache",0},{"sound.way",0},
    {"delay.sound",0},{"delay.picture",0},{"volume.music",100},{"volume.effects",100},
    {"card.use",0},{"start.quick",0},{"list.open",1},{"menu.limits",0},{"song.away",0},{"missions.notices",1},{"link.menu",1},{"discord.status",0},{"discord.covers",0},
    {"practice.lead",1},
    {"hd.jackets",0},{"hd.typography",0},{"hd.navigators",0},{"hd.avatars",0},{"hd.menus",0},{"hd.titles",0}
};
/** Presets leave personal calibration, controls, card, launch destination and volumes alone. */
const Values presets[]={
    {{"picture.scale",1},{"picture.smooth",0},{"picture.wide",0},{"window.sides",0},{"window.full",1},
     {"picture.modern",0},{"picture.waits",0},{"hd.mode",0},{"menu.limits",1},{"song.away",0},{"list.open",0},{"sound.way",0}},
    {{"picture.scale",2},{"picture.smooth",0},{"picture.wide",0},{"window.sides",1},{"window.full",1},
     {"picture.modern",1},{"picture.waits",0},{"hd.mode",0},{"menu.limits",0},{"song.away",1},{"list.open",1},{"sound.way",1}},
    {{"picture.scale",3},{"picture.smooth",1},{"picture.wide",1},{"window.sides",1},{"window.full",1},
     {"picture.modern",1},{"picture.waits",0},{"hd.mode",1},{"menu.limits",0},{"song.away",1},{"list.open",1},{"sound.way",1}}
};
Values options;                    ///< Values used on screen.
std::set<std::string> written;     ///< Options that pc.ini has, whatever their value is.
Settings paths;                    ///< Paths and version acknowledgement from game-data.ini.
bool baseOK=false,updateOK=false,  ///< Results of checking required folders.
    switchOK=false;                ///< The same for the folder with the Switch songs.
/** The folders of the game data. */
enum DataFolder {FOLDER_BASE,FOLDER_UPDATE,FOLDER_SWITCH,FOLDERS};
/** Their names in game-data.ini. */
constexpr const char* folderKeys[FOLDERS]={"game471","diff474","switch"};
bool controlsOnly=false;           ///< Opened from a running game.
Text arguments;                    ///< Arguments forwarded to the game.
/** The PC profile belonging to this build. */
fs::path profileDir(){return folder/L"test-profile";}
/** Reads or updates the plain UTF-8 file. Preserve unknown options, comments and ordering. */
bool preferences(Values changes={}){
    const bool writing=!changes.empty();
    const auto path=profileDir()/L"pc.ini";
    std::error_code error;
    if(writing){
        fs::create_directories(profileDir(),error);
        if(error)return false;
    }
    std::ifstream input(path);
    if(!input&&(fs::exists(path,error)||error))return false;
    // After a power cut there can be nothing in it. The game takes its copy then, and so the launcher has to go on from that one too.
    if(input){
        bool any=false;
        for(std::string l;!any&&std::getline(input,l);)any=l.find('=')!=l.npos&&l[0]!='#';
        if(!any&&fs::exists(fs::path(path).concat(L".bak"),error)){input.close();input.open(fs::path(path).concat(L".bak"));if(!input)return false;}
        input.clear();
        input.seekg(0);
    }
    Values next=defaults;
    std::set<std::string> there;
    std::string result,line;
    while(std::getline(input,line)){
        const auto at=line.find('=');
        const auto key=line.substr(0,at);
        if(at!=line.npos&&defaults.contains(key)){
            there.insert(key);
            if(changes.contains(key))continue;
            const auto val=line.substr(at+1);
            int n=0;
            auto parsed=std::from_chars(val.data(),val.data()+val.size(),n);
            if(parsed.ec==std::errc{}&&parsed.ptr==val.data()+val.size())next[key]=n;
        }
        result+=line+"\n";
    }
    if(input.bad())return false;
    input.close();
    if(writing){
        if(result.empty())result="# Settings of the PC edition.\n";
        for(auto& [key,v]:changes){
            next[key]=v;
            there.insert(key);
            result+=key+"="+std::to_string(v)+"\n";
        }
        auto part=fs::path(path).concat(L".launcher.tmp");
        std::ofstream out(part);
        out<<result;
        out.close();
        if(!out||!MoveFileExW(part.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return false;
    }
    options=next;
    written=std::move(there);
    return true;
}
/** Displays a launcher error. */
void errorBox(const Text& why){MessageBoxW(window,why.c_str(),name,MB_ICONERROR);}
/** Save in one operation, even for a preset. */
void applyOptions(Values values){
    if(!preferences(values))errorBox(L"Could not save test-profile\\pc.ini. Extract the ZIP to a writable folder and try again.");
}
/** Save an individual option and clear incompatible refresh requests. */
void setOption(const std::string& key,int value){
    Values edits{{key,value}};
    if((key=="picture.smooth"&&value)||(key=="picture.modern"&&!value))edits["picture.waits"]=0;
    if(key=="sound.way"&&value==2&&MessageBoxW(window,
        L"Exclusive output can silence other apps while the game is active. Use it?",name,MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
    applyOptions(edits);
}
/** Which preset the actual settings match, including changes made in game. */
int activePreset(){
    for(int i=0;i<3;++i){
        bool match=true;
        for(auto& [key,v]:presets[i])if(options.at(key)!=v)match=false;
        if(match)return i;
    }
    return -1;
}
/** The update root contains both folders, outside data. */
bool hasUpdate(const fs::path& path){
    std::error_code e;
    return !path.empty()&&fs::is_directory(path/L"stage",e)&&fs::is_directory(path/L"model",e);
}
/** Whether a folder looks like one with the Switch songs. The game looks closer, see port/pc/pack.cpp. */
bool hasSwitch(const fs::path& path){
    std::error_code e;
    return !path.empty()&&fs::is_regular_file(path/L"pack.ini",e)&&fs::is_regular_file(path/L"boot"/L"stage_param.dat",e)&&
        fs::is_directory(path/L"stage",e)&&fs::is_directory(path/L"model",e);
}
/** Refresh indicators when a drive is connected or a folder has moved. */
void checkPaths(){
    baseOK=!paths["game471"].empty()&&missing(paths["game471"]).empty();
    updateOK=hasUpdate(paths["diff474"]);
    switchOK=hasSwitch(paths["switch"]);
}
/** Persist a folder choice without losing a known good path on failure. */
bool changePaths(Settings next){
    if(!saveFolders(folder/L"game-data.ini",next)){
        errorBox(L"Could not save game-data.ini. Extract the ZIP to a writable folder first.");
        return false;
    }
    paths=std::move(next);
    checkPaths();
    return true;
}
/** Native Windows folder picker. Never writes in either data directory. */
void browse(DataFolder which,bool remove=false){
    static constexpr const wchar_t* captions[FOLDERS]={L"4.71 folder containing data",L"4.74 update folder containing stage and model",
        L"Switch songs folder containing pack.ini"};
    auto selected=remove?fs::path{}:choose(captions[which]);
    if(selected.empty()&&!remove)return;
    if(!remove&&which==FOLDER_UPDATE&&!hasUpdate(selected)){errorBox(L"Select the 4.74 update folder containing both stage and model.");return;}
    if(!remove&&which==FOLDER_SWITCH&&!hasSwitch(selected)){
        errorBox(L"Select the Switch songs folder containing pack.ini.");return;
    }
    if(which==FOLDER_BASE){
        if(selected.filename()==L"data"&&missing(selected.parent_path()).empty())selected=selected.parent_path();
        const auto gone=missing(selected);
        if(!gone.empty()){errorBox(L"Choose the folder containing the 4.71 data folder. Missing files or folders\n"+list(gone));return;}
    }
    auto next=paths;
    next[folderKeys[which]]=selected;
    if(which==FOLDER_BASE)next.erase("accepted");
    changePaths(next);
}
/** Check versions again immediately before creating the game. Keep the previous warning and explicit choice. */
void play(){
    if(profileInUse(profileDir())){errorBox(L"The game is already running.");return;}
    checkPaths();
    if(!baseOK){browse(FOLDER_BASE);return;}
    if(!paths["diff474"].empty()&&!updateOK&&MessageBoxW(window,
        L"The update folder is unavailable. Play with 4.71 only this time?",name,MB_YESNO|MB_ICONWARNING)!=IDYES)return;
    if(!paths["switch"].empty()&&!switchOK&&MessageBoxW(window,
        L"The folder with the Switch songs is unavailable. Play without them this time?\n\nTheir scores are kept.",name,MB_YESNO|MB_ICONWARNING)!=IDYES)return;
    if(const auto odd=different(paths["game471"]);!odd.empty()&&paths["accepted"]!=paths["game471"]){
        if(MessageBoxW(window,(L"These files differ from the 4.71 files this build was checked with:\n"+list(odd)+L"\n\nPlay anyway?").c_str(),
                       name,MB_OKCANCEL|MB_ICONWARNING)!=IDOK)return;
        auto next=paths;
        next["accepted"]=paths["game471"];
        if(!changePaths(next))return;
    }
    if(listener.active()){errorBox(L"Finish or cancel controller setup before playing.");return;}
    if(touched&&!save())return;
    std::error_code e;
    const auto game=folder/L"gc471_pc.exe";
    if(!fs::is_regular_file(game,e)){errorBox(L"Keep gc471_pc.exe beside Play.exe. Extract the entire ZIP first.");return;}
    fs::create_directories(profileDir(),e);
    if(e){errorBox(L"Cannot create test-profile. Choose a writable folder.");return;}
    if(!SetEnvironmentVariableW(L"GC471_GAME_DIR",paths["game471"].c_str())||
       !SetEnvironmentVariableW(L"GC474_DIFF_DIR",updateOK?paths["diff474"].c_str():nullptr)||
       !SetEnvironmentVariableW(L"GC_SWITCH_DIR",switchOK?paths["switch"].c_str():nullptr)){
        errorBox(L"Could not pass the data folders to the game.");return;
    }
    Text command=L"\""+game.wstring()+L"\" --profile \""+profileDir().wstring()+L"\" "+arguments;
    STARTUPINFOW start{sizeof start};
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(game.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&start,&process)){
        errorBox(L"The game could not start.\n"+reason(GetLastError()));return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    DestroyWindow(window);
}
}
