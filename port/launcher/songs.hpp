/** @file
 * The page of custom songs: which ones there are, what is wrong with one, adding and removing. The same code as in the game checks them. */
#pragma once
#include <set>
#include <shellapi.h>
namespace launch {
constexpr UINT WM_SONGS=WM_APP+9;      ///< Sent to the window when the songs were read.
/** A file in the folder of custom songs. */
struct OwnSong {
    fs::path file;                     ///< The file.
    Text title,                        ///< Its title, or the name of the file.
        artist,                        ///< Its artist.
        fault;                         ///< Why the game leaves it out. Empty for a good one.
    std::string id;                    ///< The song's own id.
    int levels[4]{};                   ///< Levels, 0 for none.
    double length=0;                   ///< Seconds.
    std::shared_ptr<Bitmap> cover;     ///< Small cover, or NULL.
};
std::mutex songsLock;                  ///< Guards what follows.
std::vector<OwnSong> ownSongs;         ///< What the page shows.
bool songsReading=false;               ///< A thread is reading them.
int songsTurn=0;                       ///< Number of the last reading. Older ones are dropped.
int songsTop=0;                        ///< First line that is seen.
constexpr int SongLines=6;             ///< Lines of the page.
constexpr DWORD LevelColors[]={0x66d3ff,0xffdf66,0xff8a62,0xc59bff}; ///< Simple to Extra, as in the game.
/** The folder of custom songs. */
fs::path songsDir(){return folder/L"CustomSongs";}
/** The names of all models of the game, in small letters. Empty without the game's folders. */
std::set<std::string> modelNames(const Settings& from){
    std::set<std::string> out;
    const auto add=[&](const char* which,const wchar_t* below){
        const auto it=from.find(which);
        std::error_code e;
        if(it!=from.end()&&!it->second.empty())for(auto& f:fs::directory_iterator(it->second/below,e)){
            auto s=utf8(f.path().filename().wstring());
            for(char& c:s)if(c>='A'&&c<='Z')c=char(c+32);
            out.insert(std::move(s));
        }
    };
    add("game471",L"data/model");add("diff474",L"model");
    return out;
}
/** Makes a small cover from the bytes of a picture, or NULL. */
std::shared_ptr<Bitmap> smallCover(const std::string& bytes){
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()),UINT(bytes.size())));
    if(!stream)return {};
    Bitmap image(stream.Get());
    const UINT w=image.GetWidth(),h=image.GetHeight();
    if(!w||!h||w>8192||h>8192)return {};
    auto out=std::make_shared<Bitmap>(96,96,PixelFormat32bppPARGB);
    Graphics draw(out.get());
    draw.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    const int side=int(std::min(w,h));
    draw.DrawImage(&image,Rect(0,0,96,96),(int(w)-side)/2,(int(h)-side)/2,side,side,UnitPixel);
    return out;
}
/** Reads and checks a song like the game does, and its music too. Never throws: what is wrong stands in OwnSong::fault. */
OwnSong lookInto(const fs::path& file,const std::set<std::string>& models){
    OwnSong s;
    s.file=file;
    s.title=file.stem().wstring();
    try{
        custom::Package p(file);
        const auto a=custom::about(p);
        s.title=wide(a.title);s.artist=wide(a.artist);s.id=a.id;
        for(const char* c:{"cover.png","cover.jpg"})if(!s.cover&&p.has(c))s.cover=smallCover(p.read(c,20u<<20));
        const auto music=std::find_if(std::begin(custom::kMusic),std::end(custom::kMusic),[&](auto* n){return p.has(n);});
        if(music==std::end(custom::kMusic))custom::refuse("the music is missing");
        custom::lookAtMusic(*music,custom::bytesOf(p.read(*music,100u<<20)));
        const auto there=[&](std::string n){
            for(char& c:n)if(c>='A'&&c<='Z')c=char(c+32);
            return models.empty()||models.contains(n);
        };
        for(int i=0;i<4;++i){
            if(!p.has(std::string(custom::kLevels[i])+".dat")){if(i<3)custom::refuse(std::string(custom::kLevels[i])+": the chart is missing");continue;}
            if(!a.levels[i])custom::refuse(std::string("song.json has no level for: ")+custom::kLevels[i]);
            s.length=std::max(s.length,custom::level(p,i,there).found.duration);
            s.levels[i]=a.levels[i];
        }
    }catch(const custom::Refused& r){s.fault=wide(r.why);}
    catch(const std::exception&){s.fault=L"the file cannot be read";}
    if(!s.fault.empty())s.fault[0]=wchar_t(towupper(s.fault[0]));
    return s;
}
/** What lookInto() has found in a file, for as long as the file stays as it is. */
struct SeenSong {
    std::uintmax_t size;               ///< Its size then.
    fs::file_time_type time;           ///< When it was changed last.
    size_t models;                     ///< How many models of the game were known.
    OwnSong song;                      ///< What was found.
};
std::mutex seenLock;                   ///< Guards #seenSongs.
std::map<fs::path,SeenSong> seenSongs; ///< By file.
/** The same as lookInto(), but remembers what it found as long as the file stays as it is. From any thread. */
OwnSong lookAt(const fs::path& file,const std::set<std::string>& models){
    std::error_code e,f;
    const auto size=fs::file_size(file,e);
    const auto time=fs::last_write_time(file,f);
    if(!e&&!f){std::lock_guard l(seenLock);if(const auto it=seenSongs.find(file);it!=seenSongs.end()&&it->second.size==size&&it->second.time==time&&it->second.models==models.size())return it->second.song;}
    auto s=lookInto(file,models);
    if(!e&&!f){std::lock_guard l(seenLock);if(seenSongs.size()>3000)seenSongs.clear();seenSongs.insert_or_assign(file,SeenSong{size,time,models.size(),s});}
    return s;
}
/** Reads the folder again, in a thread of its own. */
void readSongs(){
    int turn;
    {std::lock_guard l(songsLock);turn=++songsTurn;songsReading=true;}
    std::thread([turn,from=paths,dir=songsDir()]{
        std::vector<fs::path> files;
        std::error_code e;
        for(auto& f:fs::directory_iterator(dir,e))if(_wcsicmp(f.path().extension().c_str(),L".gcsong")==0&&f.is_regular_file(e)&&files.size()<2000)files.push_back(f.path());
        std::sort(files.begin(),files.end());
        std::vector<OwnSong> out;
        if(!files.empty()){
            const auto models=modelNames(from);
            std::set<std::string> ids;
            for(auto& f:files){
                {std::lock_guard l(songsLock);if(turn!=songsTurn)return;}
                auto s=lookAt(f,models);
                if(s.fault.empty()&&!ids.insert(s.id).second)s.fault=L"The same song is there twice";
                out.push_back(std::move(s));
            }
        }
        std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.fault.empty()!=b.fault.empty()?!a.fault.empty():_wcsicmp(a.title.c_str(),b.title.c_str())<0;});
        {
            std::lock_guard l(songsLock);
            if(turn!=songsTurn)return;
            ownSongs=std::move(out);songsReading=false;
        }
        PostMessageW(window,WM_SONGS,0,0);
    }).detach();
}
/** Lets go of all covers, before GDI+ ends. */
void forgetSongs(){std::scoped_lock l(songsLock,seenLock);++songsTurn;ownSongs.clear();seenSongs.clear();}
/** Scrolls the list. */
void scrollSongs(int by){
    std::lock_guard l(songsLock);
    songsTop=std::clamp(songsTop+by,0,std::max(0,int(ownSongs.size())-SongLines));
}
/** Puts songs into the folder after checking them. Says what was wrong with the others. */
void addSongs(const std::vector<fs::path>& files){
    Text problems;
    const auto models=modelNames(paths);
    std::error_code e;
    fs::create_directories(songsDir(),e);
    std::map<std::string,fs::path> there;
    {std::lock_guard l(songsLock);for(auto& s:ownSongs)if(!s.id.empty())there[s.id]=s.file;}
    for(auto& f:files){
        const auto say=[&](const Text& why){problems+=L"\n    "+f.filename().wstring()+L"\n        "+why;};
        if(_wcsicmp(f.extension().c_str(),L".gcsong")!=0){say(L"This is no song file (.gcsong).");continue;}
        if(fs::equivalent(f.parent_path(),songsDir(),e))continue;
        const auto s=lookAt(f,models);
        if(!s.fault.empty()){say(s.fault);continue;}
        auto to=songsDir()/f.filename();
        if(const auto it=there.find(s.id);it!=there.end()){
            if(MessageBoxW(window,(L"\""+s.title+L"\" is already there. Replace it with this file? Your scores stay, unless the notes have changed.").c_str(),name,MB_OKCANCEL|MB_ICONQUESTION)!=IDOK)continue;
            to=it->second;
        }else for(int n=2;fs::exists(to,e);++n)to=songsDir()/(f.stem().wstring()+L" ("+std::to_wstring(n)+L").gcsong");
        const auto part=fs::path(to).concat(L".tmp");
        if(!CopyFileW(f.c_str(),part.c_str(),FALSE)||!MoveFileExW(part.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING)){
            say(L"It could not be copied. Close the game first, and check the folder.");
            DeleteFileW(part.c_str());
            continue;
        }
        there[s.id]=to;
    }
    if(!problems.empty())errorBox(L"These files were not added:\n"+problems);
    readSongs();
}
/** Asks for song files. */
void chooseSongs(){
    ComPtr<IFileOpenDialog> d;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return;
    DWORD flags=0;
    const COMDLG_FILTERSPEC kind{L"Songs (*.gcsong)",L"*.gcsong"};
    d->GetOptions(&flags);d->SetOptions(flags|FOS_ALLOWMULTISELECT|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST);
    d->SetFileTypes(1,&kind);d->SetTitle(L"Add songs");
    ComPtr<IShellItemArray> items;
    DWORD n=0;
    if(FAILED(d->Show(window))||FAILED(d->GetResults(&items))||FAILED(items->GetCount(&n)))return;
    std::vector<fs::path> files;
    for(DWORD i=0;i<n;++i){
        ComPtr<IShellItem> item;
        PWSTR path=nullptr;
        if(SUCCEEDED(items->GetItemAt(i,&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){files.emplace_back(path);CoTaskMemFree(path);}
    }
    addSongs(files);
}
/** Files were dropped on the window. */
void dropped(HDROP drop){
    std::vector<fs::path> files;
    const UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
    for(UINT i=0;i<n&&i<2000;++i){
        Text s(DragQueryFileW(drop,i,nullptr,0)+1,0);
        s.resize(DragQueryFileW(drop,i,s.data(),UINT(s.size())));
        files.emplace_back(s);
    }
    DragFinish(drop);
    if(controlsOnly||files.empty())return;
    navigate(7);
    addSongs(files);
}
/** Moves a song to the recycle bin after a question. */
void removeSong(const fs::path& file,const Text& song){
    if(MessageBoxW(window,(L"Remove \""+song+L"\"? The file goes to the recycle bin. Its scores stay, in case it comes back.").c_str(),name,MB_OKCANCEL|MB_ICONQUESTION)!=IDOK)return;
    auto both=file.wstring();
    both.append(2,0);
    SHFILEOPSTRUCTW work{};
    work.hwnd=window;work.wFunc=FO_DELETE;work.pFrom=both.c_str();work.fFlags=FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_SILENT|FOF_NOERRORUI;
    if(SHFileOperationW(&work)||work.fAnyOperationsAborted)errorBox(L"The song could not be removed. Close the game first.");
    readSongs();
}
/** Shows the folder in Windows. */
void openSongsDir(){
    std::error_code e;
    fs::create_directories(songsDir(),e);
    ShellExecuteW(window,L"open",songsDir().c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
/** Starts the editor, which lies beside this program. */
void openEditor(const fs::path& song={}){
    const auto editor=folder/L"Editor.exe";
    ShellExecuteW(window,L"open",editor.c_str(),song.empty()?nullptr:(L"\""+song.wstring()+L"\"").c_str(),folder.c_str(),SW_SHOWNORMAL);
}
void View::songs(){
    std::lock_guard l(songsLock);
    std::error_code e;
    const bool editor=fs::is_regular_file(folder/L"Editor.exe",e);
    const int n=int(ownSongs.size());
    songsTop=std::clamp(songsTop,0,std::max(0,n-SongLines));
    label(L"Custom songs",40,196,200,44,20,text,true);
    if(n)label(std::to_wstring(n)+(n==1?L" song":L" songs"),185,197,160,44,15,muted);
    button(L"Open folder",editor?474:644,200,140,37,openSongsDir);
    if(editor)button(L"Make a song",624,200,160,37,[]{openEditor();});
    button(L"Add songs…",800,200,160,37,chooseSongs,true,16);
    if(!n){
        box(40,258,920,270,field,8,edge);
        icon(0xe8d6,40,304,920,56,40,muted);
        label(songsReading?L"Looking through the songs…":L"No custom songs yet",40,374,920,36,19,text,true,true);
        if(!songsReading)label(L"Drop song files (.gcsong) here, or choose \"Add songs\".",40,410,920,30,15,muted,false,true);
    }
    for(int i=0;i<SongLines&&songsTop+i<n;++i){
        const auto& s=ownSongs[size_t(songsTop+i)];
        const int y=250+i*50;
        const bool fine=s.fault.empty();
        box(40,y,908,45,field,5,fine?edge:0x7a5a46);
        if(s.cover)g.DrawImage(s.cover.get(),45,y+4,37,37);else icon(fine?0xe8d6:0xe7ba,45,y,37,45,18,fine?muted:warn);
        label(s.title,94,y+2,fine?450:330,24,16,text,true);
        label(s.artist.empty()?s.file.filename().wstring():s.artist,94,y+23,fine?450:330,20,13,muted);
        if(fine){
            for(int d=0;d<4;++d)if(s.levels[d]){
                box(566+d*52,y+10,44,25,panel,4,LevelColors[d]);
                label(std::to_wstring(s.levels[d]),566+d*52,y+10,44,25,15,LevelColors[d],true,true);
            }
            wchar_t time[16];swprintf_s(time,L"%d:%02d",int(s.length)/60,int(s.length)%60);
            label(time,786,y,54,45,14,muted);
        }else{
            icon(0xe7ba,430,y,30,45,16,warn);
            paragraph(s.fault,462,y+2,378,41,13,warn,true);
        }
        if(editor)button(L"Edit",842,y+8,54,29,[f=s.file]{openEditor(f);},false,13);
        button(L"×",903,y+8,37,29,[f=s.file,t=s.title]{removeSong(f,t);},false,18);
    }
    if(n>SongLines){
        constexpr int high=SongLines*50-5;
        const int bar=std::max(30,high*SongLines/n);
        box(954,250,6,high,field,3);
        box(954,250+(high-bar)*songsTop/(n-SongLines),6,bar,accent,3);
    }
    label(L"They have a folder of their own in the song list. They have their own scores, unlock nothing, and add nothing to missions, trophies or coins.",40,556,920,34,14,muted);
}
}
