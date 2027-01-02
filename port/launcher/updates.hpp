/** @file
 * "Get updates": asks GitHub for the newest release, downloads it, and puts it in place of this build.
 *
 * Nothing is asked before the player presses the button. While the repository is private, GitHub answers only people
 * who may see it. Then GitHub's own program `gh` is asked instead, if the player has it and is signed in. The launcher
 * never sees or keeps a password or key. */
#pragma once
namespace launch {
/** Where an update stands. */
enum class Update {
    none,                              ///< Nobody has asked yet.
    asking,                            ///< GitHub is being asked.
    newest,                            ///< This build is the newest.
    found,                             ///< There is a newer one.
    loading,                           ///< It is being downloaded and checked.
    loaded,                            ///< It lies unpacked in `update-new`.
    failed,                            ///< Something did not work, see News::problem.
    done                               ///< This launcher was just started by the update.
};
/** What is known about the newest release. */
struct News {
    Update step=Update::none;          ///< Where the update stands.
    int build=0;                       ///< Number of the newest build.
    std::string notes,                 ///< What is new, as it was written on GitHub.
        date,                          ///< Day of the release, `2026-12-27`.
        address,                       ///< Address of the ZIP for everybody.
        id,                            ///< Number of the ZIP at GitHub, for `gh`.
        hash;                          ///< Its SHA-256 by GitHub.
    size_t size=0,                     ///< Size of the ZIP.
        have=0;                        ///< How much of it is here.
    bool program=false;                ///< The answer came through `gh`.
    Text problem;                      ///< Why it failed.
};
constexpr UINT WM_NEWS=WM_APP+7;       ///< Sent to the window when News has changed.
constexpr UINT WM_PICTURE=WM_APP+8;    ///< Sent by tests that want a picture of the window.
std::mutex newsLock;                   ///< Protects News, #online and #helper.
News news;                             ///< What the page shows.
std::thread worker;                    ///< Asks and downloads.
HINTERNET online=nullptr;              ///< The connection in use, so that closing the launcher can end it.
HANDLE helper=nullptr;                 ///< The `gh` that is running, for the same.
bool stopping=false,                   ///< The launcher is closing.
    restart=false;                     ///< The new launcher is to be started at the end.
/** A copy of what is known, for drawing.
 * @return The news. */
News latest(){std::lock_guard l(newsLock);return news;}
/** Changes what is known and has the page drawn again.
 * @param change  Makes the changes. */
void tell(const std::function<void(News&)>& change){
    {std::lock_guard l(newsLock);change(news);}
    PostMessageW(window,WM_NEWS,0,0);
}
/** Stops the worker when the launcher is closing. */
void checkStopping(){std::lock_guard l(newsLock);if(stopping)throw Broken{L"Stopped."};}
/** For tests only: a stand-in for GitHub on this very computer.
 * @return Its address from `GC4MAX_UPDATE_TEST`, or an empty text. Nothing but `http://127.0.0.1:<port>` counts. */
Text testServer(){
    wchar_t s[64]{};
    const auto n=GetEnvironmentVariableW(L"GC4MAX_UPDATE_TEST",s,64);
    const Text start=L"http://127.0.0.1:",all=n<64?s:L"";
    if(!all.starts_with(start)||all.size()==start.size()||all.find_first_not_of(L"0123456789",start.size())!=all.npos)return {};
    return all;
}
/** Asks a server.
 * @param address  The whole address.
 * @param most     Most bytes that are taken.
 * @param got      Is told how many bytes are here, now and then.
 * @param status   Gets the number of the answer, such as 200.
 * @return What the server sent. */
std::string fetch(const Text& address,size_t most,const std::function<void(size_t)>& got,DWORD& status){
    /** A handle that can also be closed by stopUpdate(). */
    struct Line {
        HINTERNET session=nullptr,     ///< The program's side.
            server=nullptr;            ///< The server's side.
        ~Line(){
            HINTERNET mine;
            {std::lock_guard l(newsLock);mine=std::exchange(online,nullptr);}
            for(auto h:{mine,server,session})if(h)WinHttpCloseHandle(h);
        }
    } line;
    const auto fail=[]{
        checkStopping();
        throw Broken{L"GitHub could not be reached. Check the internet connection and try again."};
    };
    wchar_t host[256]{},path[4096]{};
    URL_COMPONENTS url{sizeof url};
    url.lpszHostName=host;url.dwHostNameLength=256;
    url.lpszUrlPath=path;url.dwUrlPathLength=4096;
    if(!WinHttpCrackUrl(address.c_str(),0,0,&url))fail();
    const bool safe=url.nScheme==INTERNET_SCHEME_HTTPS;
    if(!safe&&testServer().empty())fail();
    line.session=WinHttpOpen(L"GC4MAX-PC-Launcher",safe?WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY:WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0);
    if(!line.session)fail();
    WinHttpSetTimeouts(line.session,10000,10000,15000,20000);
    line.server=WinHttpConnect(line.session,host,url.nPort,0);
    if(!line.server)fail();
    const auto request=WinHttpOpenRequest(line.server,L"GET",path,nullptr,nullptr,nullptr,safe?WINHTTP_FLAG_SECURE:0);
    if(!request)fail();
    {std::lock_guard l(newsLock);online=request;}
    checkStopping();
    if(!WinHttpSendRequest(request,L"Accept: application/vnd.github+json, application/octet-stream\r\n",DWORD(-1),nullptr,0,0,0)||
       !WinHttpReceiveResponse(request,nullptr))fail();
    DWORD size=sizeof status;
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr))fail();
    std::string out;
    std::vector<char> part(1<<16);
    for(DWORD n=1;n;){
        checkStopping();
        if(!WinHttpReadData(request,part.data(),DWORD(part.size()),&n))fail();
        if(out.size()+n>most)throw Broken{L"GitHub sent more than it announced."};
        out.append(part.data(),n);
        got(out.size());
    }
    return out;
}
/** Looks for GitHub's program for the command line, only where installers put it and in the folders of PATH.
 * @return Its file, or an empty path. */
fs::path findHelper(){
    std::vector<fs::path> places;
    const auto variable=[](const wchar_t* n){
        Text s(32768,0);
        s.resize(std::min<size_t>(GetEnvironmentVariableW(n,s.data(),DWORD(s.size())),s.size()));
        return s;
    };
    for(auto* n:{L"ProgramW6432",L"ProgramFiles"})if(auto s=variable(n);!s.empty())places.push_back(fs::path(s)/L"GitHub CLI");
    std::wstringstream all(variable(L"PATH"));
    for(Text s;std::getline(all,s,L';');)if(fs::path(s).is_absolute())places.push_back(s);
    std::error_code e;
    for(auto& p:places)if(fs::is_regular_file(p/L"gh.exe",e))return p/L"gh.exe";
    return {};
}
/** Asks GitHub through `gh`, with the sign-in that the player gave to it.
 * @param what  What to ask, as `gh api` wants it.
 * @param raw   Whether to ask for the file itself and not for its description.
 * @param most  Most bytes that are taken.
 * @param got   Is told how many bytes are here, now and then.
 * @param out   Gets the answer.
 * @return False if there is no `gh`, if nobody is signed in, or if GitHub refuses. */
bool askHelper(const Text& what,bool raw,size_t most,const std::function<void(size_t)>& got,std::string& out){
    const auto program=findHelper();
    if(program.empty())return false;
    SECURITY_ATTRIBUTES share{sizeof share,nullptr,TRUE};
    HANDLE from=nullptr,to=nullptr;
    if(!CreatePipe(&from,&to,&share,1<<16))return false;
    SetHandleInformation(from,HANDLE_FLAG_INHERIT,0);
    const HANDLE nothing=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&share,OPEN_EXISTING,0,nullptr);
    STARTUPINFOW start{sizeof start};
    start.dwFlags=STARTF_USESTDHANDLES;start.hStdInput=nothing;start.hStdOutput=to;start.hStdError=nothing;
    SetEnvironmentVariableW(L"GH_PROMPT_DISABLED",L"1");
    Text line=L"\""+program.wstring()+L"\" api --hostname github.com "+(raw?L"-H \"Accept: application/octet-stream\" ":L"")+what;
    PROCESS_INFORMATION p{};
    const bool started=CreateProcessW(program.c_str(),line.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&start,&p)!=0;
    CloseHandle(to);CloseHandle(nothing);
    if(!started){CloseHandle(from);return false;}
    CloseHandle(p.hThread);
    {std::lock_guard l(newsLock);helper=p.hProcess;if(stopping)TerminateProcess(helper,1);}
    std::vector<char> part(1<<16);
    out.clear();
    for(DWORD n=0;ReadFile(from,part.data(),DWORD(part.size()),&n,nullptr)&&n;){
        out.append(part.data(),n);
        if(out.size()>most){TerminateProcess(p.hProcess,1);break;}
        got(out.size());
    }
    CloseHandle(from);
    WaitForSingleObject(p.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(p.hProcess,&code);
    {std::lock_guard l(newsLock);helper=nullptr;}
    CloseHandle(p.hProcess);
    checkStopping();
    return code==0&&out.size()<=most;
}
/** Asks which release is the newest. Runs in the worker.
 * @return What is known now. */
News askNewest(){
    News n;
    const Text test=testServer(),place=Text(L"repos/")+UpdateRepository+L"/releases/latest";
    DWORD status=0;
    auto answer=fetch((test.empty()?Text(L"https://api.github.com"):test)+L"/"+place,4<<20,[](size_t){},status);
    // GitHub says "not found" about a private repository. The limit of questions without a sign-in is 403 or 429.
    if(status!=200){
        if(test.empty()&&askHelper(place,false,4<<20,[](size_t){},answer))n.program=true;
        else if(status==404)throw Broken{L"No update can be seen from here. The page of the PC version is private, or it has no release yet."};
        else if(status==403||status==429)throw Broken{L"GitHub answers only so many questions an hour. Try again later."};
        else throw Broken{L"GitHub could not answer (error "+std::to_wstring(status)+L"). Try again later."};
    }
    Json release;
    try{release=JsonReader(answer).read();}
    catch(const BadJson&){throw Broken{L"GitHub sent an answer that the launcher does not understand."};}
    const auto number=[](const std::string& s){
        size_t v=0;
        const auto r=std::from_chars(s.data(),s.data()+s.size(),v);
        return r.ec==std::errc{}&&r.ptr==s.data()+s.size()?v:size_t(0);
    };
    const auto& tag=release["tag_name"].value;
    n.build=tag.starts_with("pc-")&&tag.size()<9?int(number(tag.substr(3))):0;
    if(!n.build)throw Broken{L"The newest release on GitHub is not a build of the PC version."};
    n.notes=release["body"].value;
    n.date=release["published_at"].value.substr(0,10);
    n.step=n.build>BuildNumber?Update::found:Update::newest;
    if(n.step==Update::newest)return n;
    const auto file="GC-4MAX-PC-Definitive-Edition-"+std::to_string(n.build)+".zip";
    for(auto& a:release["assets"].items){
        if(a["name"].value!=file)continue;
        n.size=number(a["size"].value);
        n.id=a["id"].value;
        n.address=a["browser_download_url"].value;
        if(a["digest"].value.starts_with("sha256:"))n.hash=a["digest"].value.substr(7);
    }
    const auto from=utf8(test.empty()?Text(L"https://github.com"):test)+"/"+utf8(UpdateRepository)+"/releases/download/";
    if(!n.size||n.size>200u<<20||n.hash.size()!=64||!number(n.id)||!n.address.starts_with(from))
        throw Broken{L"Build "+std::to_wstring(n.build)+L" is on GitHub, but its download is not complete. Try again later."};
    return n;
}
/** Files that belong to the player. An update adds them when they are missing and never changes them.
 * @param file  Name in the package, in small letters.
 * @return Whether it is one of them. */
bool playersOwn(const std::string& file){return file=="controls.ini"||file.starts_with("control-profiles/");}
/** Changes a name to small letters, as Windows compares names.
 * @param s  The name.
 * @return The same in small letters. */
std::string lowered(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
/** Writes a file and makes sure that it is on the disk.
 * @param file   The file. Its folder is made.
 * @param bytes  Its content. */
void writeFile(const fs::path& file,const std::string& bytes){
    std::error_code e;
    fs::create_directories(file.parent_path(),e);
    // The new files take the place of the old ones in a moment. After a power cut only what has reached the disk is there.
    const HANDLE out=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    bool fine=out!=INVALID_HANDLE_VALUE;
    for(size_t at=0;fine&&at<bytes.size();){
        DWORD done=0;
        fine=WriteFile(out,bytes.data()+at,DWORD(std::min<size_t>(bytes.size()-at,16u<<20)),&done,nullptr)&&done;
        at+=done;
    }
    fine=fine&&FlushFileBuffers(out);
    if(out!=INVALID_HANDLE_VALUE)fine=CloseHandle(out)&&fine;
    if(!fine)throw Broken{L"The update could not be saved beside Play.exe. Check free space, and that the folder can be written to."};
}
/** Downloads the release, checks it, and unpacks it into `update-new`. Runs in the worker.
 * @param n  The release. */
void downloadBuild(const News& n){
    const auto got=[](size_t have){tell([=](News& x){x.have=have;});};
    std::string zip;
    if(n.program){
        if(!askHelper(Text(L"repos/")+UpdateRepository+L"/releases/assets/"+wide(n.id),true,n.size,got,zip))
            throw Broken{L"The download did not work. Try again."};
    }else{
        DWORD status=0;
        zip=fetch(wide(n.address),n.size,got,status);
        if(status!=200)throw Broken{L"The download did not work (error "+std::to_wstring(status)+L"). Try again."};
    }
    unsigned char hash[32]{};
    std::string digits;
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,PUCHAR(zip.data()),ULONG(zip.size()),hash,32)<0)throw Broken{L"The download could not be checked."};
    for(auto h:hash){char b[3];sprintf_s(b,"%02x",h);digits+=b;}
    if(zip.size()!=n.size||digits!=n.hash)throw Broken{L"The download is not complete or was changed on the way. Nothing was updated. Try again."};
    const auto files=unpack(zip);
    for(auto* program:{"Play.exe","gc471_pc.exe"})
        if(const auto at=files.find(program);at==files.end()||!at->second.starts_with("MZ"))throw Broken{L"The release has no complete game in it. Nothing was updated."};
    const auto place=folder/L"update-new";
    std::error_code e;
    fs::remove_all(place,e);
    for(auto& [file,bytes]:files){
        const auto low=lowered(file);
        if(low.starts_with("test-profile/")||low.starts_with("hd/")||low.starts_with("previous-build/")||low.starts_with("update-new/")||
            low.starts_with("customsongs/")||low.starts_with("mysongs/")||low.starts_with("stagecache/")||low=="game-data.ini"||low=="editor.ini")
            throw Broken{L"The release contains files that belong to players. Nothing was updated."};
        checkStopping();
        writeFile(place/wide(file),bytes);
    }
}
/** Starts the worker, unless it is still busy.
 * @param first  What the page shows meanwhile.
 * @param job    What to do. It returns the news afterwards. */
void work(Update first,std::function<News()> job){
    if(const auto step=latest().step;step==Update::asking||step==Update::loading)return;
    if(worker.joinable())worker.join();
    tell([=](News& n){n.step=first;n.have=0;n.problem.clear();});
    worker=std::thread([job]{
        try{const auto n=job();tell([&](News& x){x=n;});}
        catch(const Broken& b){tell([&](News& x){x.step=Update::failed;x.problem=b.why;});}
        catch(const std::exception&){tell([](News& x){x.step=Update::failed;x.problem=L"The update did not work. Nothing was changed.";});}
    });
}
/** Opens the page and asks GitHub. */
void getUpdates(){
    navigate(6);
    work(Update::asking,askNewest);
}
/** Downloads the newer build. */
void downloadUpdate(){
    auto n=latest();
    if(n.step!=Update::found)return;
    work(Update::loading,[n]()mutable{downloadBuild(n);n.step=Update::loaded;return n;});
}
/** Ends whatever the worker is doing, when the launcher closes. */
void stopUpdate(){
    {
        std::lock_guard l(newsLock);
        stopping=true;
        if(const auto h=std::exchange(online,nullptr))WinHttpCloseHandle(h);
        if(helper)TerminateProcess(helper,1);
    }
    if(worker.joinable())worker.join();
    std::error_code e;
    if(!restart)fs::remove_all(folder/L"update-new",e);
}
/** Whether a program of this folder is running. Its file cannot be opened for writing then.
 * @param program  Name of its file.
 * @return Whether it is. */
bool runs(const wchar_t* program){
    for(int i=0;;++i){
        const auto h=CreateFileW((folder/program).c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);return false;}
        const auto why=GetLastError();
        if(why==ERROR_FILE_NOT_FOUND)return false;
        // A program that checks new files for viruses can hold it for a moment, too.
        if(i==10)return why==ERROR_SHARING_VIOLATION||why==ERROR_USER_MAPPED_FILE;
        Sleep(100);
    }
}
/** Puts the files of `update-new` in place. The build before stays in `previous-build`. Play.exe comes last, because the
 * number of the build is in it: a computer that stops in the middle leaves a launcher that offers the update again. If
 * a file cannot be replaced, all go back.
 * @return Why it did not work, or an empty text. */
Text install(){
    const auto from=folder/L"update-new",old=folder/L"previous-build";
    if(runs(L"gc471_pc.exe"))return L"The game is still running. Close it, then choose Try again.";
    if(runs(L"Editor.exe"))return L"The song editor is still open, or an AI program uses it. Close both, then choose Try again.";
    std::vector<fs::path> files;
    std::error_code e;
    for(fs::recursive_directory_iterator i(from,e),end;!e&&i!=end;i.increment(e))
        if(i->is_regular_file())files.push_back(i->path().lexically_relative(from));
    if(e||files.empty())return L"The downloaded files are gone. Choose Try again.";
    std::stable_partition(files.begin(),files.end(),[](const fs::path& p){return p!=L"Play.exe";});
    /** A file that was replaced. */
    struct Change {
        fs::path file;                 ///< Its name in the folder.
        bool before;                   ///< Whether there was one before.
    };
    std::vector<Change> changes;
    DWORD error=0;
    for(auto& file:files){
        const auto to=folder/file,keep=old/file;
        const bool before=fs::exists(to,e);
        if(before&&playersOwn(lowered(utf8(file.generic_wstring()))))continue;
        fs::create_directories(to.parent_path(),e);
        fs::create_directories(keep.parent_path(),e);
        if(before){
            // A program that is running cannot be replaced, but it can be moved.
            const bool kept=file==L"Play.exe"?MoveFileExW(to.c_str(),keep.c_str(),MOVEFILE_REPLACE_EXISTING)!=0
                                             :CopyFileW(to.c_str(),keep.c_str(),FALSE)!=0;
            if(!kept){error=GetLastError();break;}
        }
        changes.push_back({file,before});
        if(!MoveFileExW((from/file).c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){error=GetLastError();break;}
    }
    if(!error){fs::remove_all(from,e);return {};}
    bool back=true;
    for(auto i=changes.rbegin();i!=changes.rend();++i){
        const auto to=folder/i->file,keep=old/i->file;
        if(!i->before)fs::remove(to,e);
        else if(i->file==L"Play.exe")back&=MoveFileExW(keep.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING)!=0;
        else back&=CopyFileW(keep.c_str(),to.c_str(),FALSE)!=0;
    }
    return back?L"A file could not be replaced, so this build stays as it was. "+reason(error)
               :L"A file could not be replaced. Copy the files of the folder previous-build beside Play.exe. "+reason(error);
}
/** Called when the news has changed. Installs a build as soon as it is there, and starts its launcher. */
void newsChanged(){
    if(latest().step==Update::loaded){
        // Changes to the controls that are not saved would be lost.
        if(!leave()){tell([](News& n){n.step=Update::found;});return;}
        if(auto why=install();!why.empty())tell([&](News& n){n.step=Update::failed;n.problem=why;});
        else{restart=true;DestroyWindow(window);return;}
    }
    refresh();
}
/** Starts the launcher of the new build, after this one has given up its place. */
void startAgain(){
    SetEnvironmentVariableW(L"GC4MAX_UPDATED_FROM",std::to_wstring(BuildNumber).c_str());
    const auto program=folder/L"Play.exe";
    Text line=L"\""+program.wstring()+L"\" "+arguments;
    STARTUPINFOW start{sizeof start};
    PROCESS_INFORMATION p{};
    if(CreateProcessW(program.c_str(),line.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&start,&p)){CloseHandle(p.hThread);CloseHandle(p.hProcess);}
    else MessageBoxW(nullptr,L"The update is in place. Start Play.exe again.",name,MB_ICONINFORMATION);
}
/** Shows the page of updates when this launcher was started by one. */
void afterUpdate(){
    wchar_t s[16]{};
    if(!GetEnvironmentVariableW(L"GC4MAX_UPDATED_FROM",s,16))return;
    SetEnvironmentVariableW(L"GC4MAX_UPDATED_FROM",nullptr);
    news.step=Update::done;
    page=6;
}
/** Makes the text of a release readable without its marks for headings, lists and bold letters.
 * @param notes  The text from GitHub.
 * @return The same as plain lines. */
Text plainNotes(const std::string& notes){
    std::istringstream in(notes);
    std::string line,out;
    while(std::getline(in,line)){
        while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
        if(line.starts_with("![")||line.starts_with("|")||line.starts_with("<"))continue;
        const auto mark=line.find_first_not_of('#');
        if(mark&&mark!=line.npos&&line[mark]==' ')line.erase(0,mark+1);
        if(line.starts_with("- ")||line.starts_with("* "))line="\xe2\x80\xa2  "+line.substr(2);
        std::erase(line,'`');
        for(size_t at;(at=line.find("**"))!=line.npos;)line.erase(at,2);
        if(line.empty()&&(out.empty()||out.ends_with("\n\n")))continue;
        out+=line+"\n";
    }
    return wide(out);
}
void View::updates(){
    const auto n=latest();
    const auto build=[](int i){return L"Build "+std::to_wstring(i);};
    const bool busy=n.step==Update::asking||n.step==Update::loading||n.step==Update::loaded;
    const bool newer=n.build>BuildNumber&&n.step!=Update::asking;
    button(L"‹  Overview",40,200,120,36,[]{navigate(0);});
    label(L"Updates",177,196,230,44,20,text,true);
    label(L"Installed   "+build(BuildNumber),800,196,160,44,16,muted,false,true);
    Text line;
    DWORD tone=text;
    switch(n.step){
    case Update::none:line=L"Ask GitHub whether there is a newer build.";break;
    case Update::asking:line=L"Asking GitHub…";break;
    case Update::newest:line=L"You have the newest build.";tone=good;break;
    case Update::found:line=build(n.build)+L" is ready to download"+(n.date.empty()?L"":L"   ·   "+wide(n.date));tone=accent;break;
    case Update::loading:line=L"Downloading "+build(n.build)+L"   ·   "+std::to_wstring(n.size?n.have*100/n.size:0)+L"%";tone=accent;break;
    case Update::loaded:line=L"Installing "+build(n.build)+L"…";tone=accent;break;
    case Update::failed:line=n.problem;tone=warn;break;
    case Update::done:line=L"Updated. This is "+build(BuildNumber)+L".";tone=good;break;
    }
    box(40,250,920,66,panel,7,edge);
    paragraph(line,60,250,busy?880:660,66,17,tone,true);
    if(!busy){
        if(n.step==Update::found)button(L"Update now",752,263,190,40,downloadUpdate,true,17);
        else button(n.step==Update::failed?L"Try again":L"Check again",752,263,190,40,getUpdates,false,16);
    }
    if(n.step==Update::loading&&n.size){
        box(60,304,880,4,edge);
        box(60,304,int(880*n.have/n.size),4,accent);
    }
    if(newer&&!n.notes.empty()){
        label(L"What is new",40,328,300,36,17,text,true);
        paragraph(plainNotes(n.notes),40,366,920,176,15,muted);
    }
    label(L"Your card, records, settings, controls, HD artwork and game files stay as they are.",40,552,920,24,14,muted);
    label(L"The build before is kept in the folder previous-build.",40,574,920,24,14,muted);
}
}
