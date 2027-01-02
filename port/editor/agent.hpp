/**
 * @file
 * What an AI program can do in the editor, see `mcp.hpp`. Every change goes the same way as one with the mouse: it can be seen, and undone with Ctrl+Z.
 */
#pragma once
#include "app.hpp"
namespace editor {
/** Does the calls, one after the other, between two pictures of the window. */
class Agent {
    App& a;                            ///< The editor.
    Door door;
    Paint sheet;                       ///< Draws pictures for the answers. The one of the window keeps its own things.
    std::function<std::optional<std::string>()> waits; ///< Asked again and again until a call is done that takes a while.
    bool begun=false;
    // ---- Answers
    static std::string done(const std::string& text){return "\"content\":[{\"type\":\"text\",\"text\":"+quoted(text)+"}]";}
    static std::string failed(const std::string& why){return done(why)+",\"isError\":true";}
    static std::string with(const std::string& text,const std::string& jpeg){
        static constexpr char letters[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string o;
        for(size_t i=0;i<jpeg.size();i+=3){
            const auto at=[&](size_t k){return k<jpeg.size()?unsigned(static_cast<unsigned char>(jpeg[k])):0u;};
            const unsigned v=at(i)<<16|at(i+1)<<8|at(i+2);
            o+=letters[v>>18];o+=letters[v>>12&63];o+=i+1<jpeg.size()?letters[v>>6&63]:'=';o+=i+2<jpeg.size()?letters[v&63]:'=';
        }
        return "\"content\":[{\"type\":\"text\",\"text\":"+quoted(text)+"},{\"type\":\"image\",\"mimeType\":\"image/jpeg\",\"data\":\""+o+"\"}]";
    }
    // ---- Words of a call
    static bool has(const Json& j,const char* k){return j.fields.contains(k)&&j[k].value!="null";}
    static bool yes(const Json& j,const char* k){return j[k].value=="true";}
    static double number(const Json& j,const char* k,double least,double most){
        const auto& t=j[k].value;
        double x=0;
        const auto r=std::from_chars(t.data(),t.data()+t.size(),x);
        if(t.empty()||r.ec!=std::errc{}||r.ptr!=t.data()+t.size()||!(x>=least&&x<=most))throw Trouble{std::string(k)+" has to be a number from "+num(least)+" to "+num(most)+"."};
        return x;
    }
    static int whole(const Json& j,const char* k,int least,int most){const double x=number(j,k,least,most);if(x!=std::floor(x))throw Trouble{std::string(k)+" has to be a whole number."};return int(x);}
    static std::string lower(std::string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
    /** The number of a name in a list. */
    template<class L> static int choice(const Json& j,const char* k,const L& names){
        const auto want=lower(j[k].value);
        std::string all;
        int i=0;
        for(auto* n:names){const auto t=plainText(n);if(lower(t)==want)return i;all+=(i++?", ":"")+t;}
        throw Trouble{"\""+j[k].value+"\" is no "+k+". There are: "+all+"."};
    }
    static int level(const Json& j,const char* k="difficulty"){return choice(j,k,kLevelNames);}
    int bar(const Json& j,const char* k)const{const int b=whole(j,k,1,5000);if(b>a.song.bars())throw Trouble{"The song has "+std::to_string(a.song.bars())+" bars."};return b-1;}
    std::pair<int,int> bars(const Json& j)const{const int f=has(j,"from_bar")?bar(j,"from_bar"):0,t=has(j,"to_bar")?std::min(whole(j,"to_bar",1,5000),a.song.bars())-1:a.song.bars()-1;if(t<f)throw Trouble{"to_bar comes before from_bar."};return {f,t};}
    static std::string objectOf(const std::string& name){
        for(auto& o:kObjects)if(lower(o.name)==lower(name))return o.name;
        std::string near_;
        int n=0;
        for(auto& o:kObjects)if(lower(o.name).find(lower(name))!=std::string::npos&&n++<12)near_+=(near_.empty()?"":", ")+std::string(o.name);
        throw Trouble{"There is no object \""+name+"\"."+(near_.empty()?" See search_library.":" Similar: "+near_+".")};
    }
    static const ArcadeStage& arcadeOf(const std::string& name){
        const ArcadeStage* found=nullptr;
        std::string all;
        int n=0;
        for(auto& s:kArcade)if(s.chart==name||lower(s.title)==lower(name))return s;
        for(auto& s:kArcade)if(lower(s.title).find(lower(name))!=std::string::npos&&++n<=10){found=&s;all+=(all.empty()?"":", ")+std::string(s.title)+" ("+s.chart+")";}
        if(n==1)return *found;
        throw Trouble{"There is no arcade song \""+name+"\"."+(n?" Similar: "+all+".":" See search_library.")};
    }
    // ---- What is there, as text
    static std::string place(int at){return "{\"bar\":"+num(at/kBar+1)+",\"beat\":"+num(1+double(at%kBar)/kBeat);}
    static std::string sectionText(const Section& s){
        std::string o="{\"bar\":"+num(s.bar+1)+",\"name\":"+quoted(s.name);
        if(s.from.empty())o+=",\"scene\":"+quoted(sceneName(s.scene))+",\"camera\":"+quoted(kCameras[s.camera])+",\"track\":"+quoted(kMoves[s.move])+",\"energy\":"+quoted(plainText(kEnergies[s.energy]))+",\"variation\":"+num(s.seed);
        else{const auto* t=arcadeStage(s.from);o+=",\"arcade\":"+quoted(t?t->title:s.from)+",\"arcade_bar\":"+num(s.take+1)+",\"arcade_colors\":"+(s.tinted?"\"Mine\"":"\"Original\"");}
        o+=",\"colors\":"+quoted(kPalettes[s.palette])+",\"begins\":"+quoted(kEnters[s.enter])+",\"pattern\":"+quoted(plainText(kPatterns[s.pattern+1]));
        if(!s.extra.empty()){
            o+=",\"objects\":[";
            for(size_t i=0;i<s.extra.size();++i){const auto& l=s.extra[i];o+=(i?",":"")+std::string("{\"object\":")+quoted(l.object)+",\"where\":"+quoted(kWays[l.way])+",\"size\":"+quoted(plainText(kSizes[l.size]))+",\"amount\":"+quoted(plainText(kAmounts[l.amount]))+",\"color\":"+quoted(plainText(kRoles[l.color]))+",\"motion\":"+quoted(plainText(kMotions[l.motion]))+",\"drawn\":"+quoted(plainText(kDrawn[l.lines]))+"}";}
            o+="]";
        }
        return o+"}";
    }
    static std::string effectText(const Moment& m){
        auto o=place(m.at)+",\"kind\":"+quoted(kMoments[m.kind])+",\"beats\":"+num(double(m.len)/kBeat)+",\"color\":"+quoted(plainText(kRoles[m.color]))+",\"strength\":"+quoted(plainText(kPowers[m.power]));
        if(!m.object.empty())o+=(m.kind==Moment::TEXT?",\"text\":":",\"object\":")+quoted(m.object);
        return o+"}";
    }
    std::string problemsText(int d,int from=0,int to=100000)const{
        std::string o;
        int n=0;
        for(auto& q:a.problems[d])if(q.at/kBar>=from&&q.at/kBar<=to&&++n<=25)o+=(o.empty()?"":"\n")+std::string(q.stops?"- ":"- hint: ")+"bar "+num(q.at/kBar+1)+", place "+num(q.at%kBar)+": "+q.why;
        return o+(n>25?"\n- and "+std::to_string(n-25)+" more":"");
    }
    std::string overview()const{
        const auto& s=a.song;
        std::string o="{\"title\":"+quoted(s.title)+",\"artist\":"+quoted(s.artist)+",\"made_by\":"+quoted(s.charter)+",\"file\":"+quoted(utf8(a.file.wstring()))+",\"unsaved_changes\":"+(a.dirty?"true":"false");
        o+=",\"tempo\":"+num(s.tempo)+",\"first_beat_ms\":"+num(std::round(s.first*1000))+",\"bars\":"+num(s.bars())+",\"seconds_of_a_bar\":"+num(s.bar())+",\"bars_before_music\":"+num(s.lead)+",\"music_is_heard_from_seconds\":"+num(std::max(0.,s.shift()+s.sound))+",\"end_seconds\":"+num(s.end)+",\"fade_seconds\":"+num(s.fade)+",\"preview_seconds\":["+num(s.from)+","+num(s.to)+"],\"volume\":"+num(s.volume)+",\"has_cover\":"+(a.sound.cover.empty()?"false":"true");
        o+=",\"playhead_bar\":"+num(std::floor(s.place(a.head)/kBar+1e-6)+1)+",\"parts_of_the_music\":[";
        for(size_t i=0;i<a.parts.size();++i)o+=(i?",":"")+std::string("{\"bar\":")+num(a.parts[i].bar+1)+",\"energy\":"+num(std::round(a.parts[i].energy*100)/100)+(a.parts[i].kind==Found::CHORUS?",\"seems\":\"chorus\"":a.parts[i].kind==Found::INTRO?",\"seems\":\"intro\"":"")+"}";
        o+="],\"difficulties\":[";
        for(int d=0;d<4;++d)o+=(d?",":"")+std::string("{\"name\":")+quoted(kLevelNames[d])+",\"level\":"+num(levelOf(s,d))+",\"notes\":"+num(countNotes(s.notes[d]))+",\"notes_a_second\":"+num(std::round(density(s,d)*100)/100)+",\"problems\":"+num(double(a.problems[d].size()))+"}";
        o+="],\"missing_for_the_game\":[";
        const auto l=a.lacks();
        for(size_t i=0;i<l.size();++i)o+=(i?",":"")+quoted(utf8(l[i]));
        o+="],";
        if(s.keeps())o+="\"stage\":\"The song brings a stage of its own that was not made with the editor. It stays as it is.\"";
        else{
            o+="\"sections\":[";
            for(size_t i=0;i<s.sections.size();++i)o+=(i?",":"")+sectionText(s.sections[i]);
            o+="],\"effects\":[";
            for(size_t i=0;i<s.moments.size();++i)o+=(i?",":"")+effectText(s.moments[i]);
            o+="]";
        }
        o+="}";
        for(int d=0;d<4;++d)if(const auto p=problemsText(d);!p.empty())o+="\n\n"+std::string(kLevelNames[d])+":\n"+p;
        return o;
    }
    std::string notesOf(int d,int from,int to)const{
        std::string o;
        for(int b=from;b<=to;++b){
            o+=(b>from?"\n":"")+std::to_string(b+1)+":";
            std::vector<Note> in;
            for(auto n:a.song.notes[d])if(n.at/kBar==b){n.at%=kBar;in.push_back(n);}
            if(!in.empty())o+=" "+notesText(in);
        }
        return o;
    }
    // ---- Changes
    /** Says to the person what was done. */
    std::string tell(const std::string& what){a.say(L"AI: "+wide(what));return done(what);}
    void mayChangeStage(const Json& j){
        if(!a.song.keeps())return;
        if(!yes(j,"replace_own_stage"))throw Trouble{"This song brings a stage that was not made with the editor, and it would be replaced. Ask the person, then use replace_own_stage. edit_section and set_effects do not work with such a stage."};
    }
    static void lookOf(const Json& j,Section& s){
        if(has(j,"name"))s.name=j["name"].value.substr(0,40);
        if(has(j,"scene")){
            int n=-1;
            for(int i=0;i<kSceneCount;++i)if(lower(sceneName(i))==lower(j["scene"].value))n=i;
            if(n<0)throw Trouble{"There is no scene \""+j["scene"].value+"\". See search_library."};
            s.scene=n;s.from.clear();
        }
        if(has(j,"arcade")){const auto& q=arcadeOf(j["arcade"].value);if(s.from!=q.chart)s.take=q.takes[0];s.from=q.chart;}
        if(has(j,"arcade_bar"))s.take=whole(j,"arcade_bar",1,2000)-1;
        if(has(j,"arcade_colors"))s.tinted=choice(j,"arcade_colors",std::array{"Original","Mine"});
        if(has(j,"colors"))s.palette=choice(j,"colors",kPalettes);
        if(has(j,"energy"))s.energy=choice(j,"energy",kEnergies);
        if(has(j,"camera"))s.camera=choice(j,"camera",kCameras);
        if(has(j,"track"))s.move=choice(j,"track",kMoves);
        if(has(j,"pattern"))s.pattern=choice(j,"pattern",kPatterns)-1;
        if(has(j,"begins"))s.enter=choice(j,"begins",kEnters);
        if(has(j,"variation"))s.seed=unsigned(number(j,"variation",0,4294967295.));
        if(has(j,"objects")){
            if(j["objects"].items.size()>12)throw Trouble{"A section can have twelve objects."};
            s.extra.clear();
            for(auto& q:j["objects"].items){
                Layer l;
                l.object=objectOf(q["object"].value);
                l.way=usualWay(kObjects[findObject(l.object)]);
                if(has(q,"where"))l.way=choice(q,"where",kWays);
                if(has(q,"size"))l.size=choice(q,"size",kSizes);
                if(has(q,"amount"))l.amount=choice(q,"amount",kAmounts);
                if(has(q,"color"))l.color=choice(q,"color",kRoles);
                if(has(q,"motion"))l.motion=choice(q,"motion",kMotions);
                if(has(q,"drawn"))l.lines=choice(q,"drawn",kDrawn);
                s.extra.push_back(l);
            }
        }
    }
    std::string setNotes(const Json& j){
        const int d=level(j);
        std::map<int,std::vector<Note>> now;
        const auto& text=j["notes"].value;
        for(size_t at=0;at<text.size();){
            const auto e=std::min(text.find('\n',at),text.size());
            auto line=text.substr(at,e-at);
            at=e+1;
            while(!line.empty()&&std::strchr("\r \t",line.back()))line.pop_back();
            if(line.empty())continue;
            int from=0,to=0,n=0;
            if(sscanf_s(line.c_str()," %d - %d :%n",&from,&to,&n)!=2||!n){n=0;if(sscanf_s(line.c_str()," %d :%n",&from,&n)!=1||!n)throw Trouble{"This line does not begin with a bar and a colon: "+line.substr(0,80)};to=from;}
            if(from<1||to<from||to>a.song.bars())throw Trouble{"Bars "+std::to_string(from)+" to "+std::to_string(to)+" are not in the song. It has "+std::to_string(a.song.bars())+"."};
            std::vector<Note> in;
            std::set<int> used;
            for(size_t p=size_t(n);p<line.size();){
                if(line[p]==' '||line[p]=='\t'){++p;continue;}
                const auto f=std::min(line.find_first_of(" \t",p),line.size());
                const auto word=line.substr(p,f-p);
                p=f;
                const auto one=textNotes(word);
                const auto k=one.empty()?'?':one[0].kind;
                if(one.size()!=1||one[0].at>=kBar||notesText(one)!=word)throw Trouble{"Bar "+std::to_string(from)+": \""+word+"\" is no note"+(one.size()==1&&one[0].at>=kBar?", places go from 0 to 191 in each bar":isLong(k)?", "+std::string(1,k)+" needs a length from 6 to "+std::to_string(kHeld)+(k=='V'?" and a direction":""):k=='S'||k=='D'?", it needs a direction such as /2":"")+". Nothing was changed."};
                if(k=='D'&&one[0].dir>2)throw Trouble{"A dual slide has the directions 0, 1 and 2. Nothing was changed."};
                if(!used.insert(one[0].at).second)throw Trouble{"Bar "+std::to_string(from)+" has two notes at place "+std::to_string(one[0].at)+". Nothing was changed."};
                in.push_back(one[0]);
            }
            for(int b=from;b<=to;++b)now[b-1]=in;
        }
        if(now.empty())throw Trouble{"There are no lines."};
        a.change([&]{
            auto& all=a.song.notes[d];
            std::erase_if(all,[&](auto& x){return now.contains(x.at/kBar);});
            for(auto& [b,in]:now)for(auto x:in){x.at+=b*kBar;all.push_back(x);}
            sortNotes(all);
        });
        show(d);
        const int from=now.begin()->first,to=now.rbegin()->first;
        a.go(a.song.seconds(from*kBar));a.scrollTo(from*kBar);
        const auto p=problemsText(d,from-1,to+1);
        tell(std::string("Notes of ")+kLevelNames[d]+", bars "+std::to_string(from+1)+" to "+std::to_string(to+1));
        return done(std::to_string(countNotes(a.song.notes[d]))+" notes in "+kLevelNames[d]+", "+num(std::round(density(a.song,d)*100)/100)+" a second."+(p.empty()?" Everything here can be played.":"\n"+p));
    }
    /** The person sees the difficulty that is worked on. */
    void show(int d){a.level=d;a.chosen.clear();a.effect=-1;a.refreshClicks();a.again=true;}
    /** A file that an AI program names. Never one on another computer: Windows would tell that computer who the person is, just by looking. */
    static fs::path onThisComputer(const std::string& name){
        const fs::path f(wide(name));
        const auto& w=f.native();
        if(w.size()<3||w[1]!=L':'||(w[2]!=L'\\'&&w[2]!=L'/')||GetDriveTypeW((w.substr(0,2)+L"\\").c_str())==DRIVE_REMOTE)throw Trouble{"Only files on this computer can be opened, with their whole path, such as C:\\Music\\song.mp3."};
        return f;
    }
    std::string setSong(const Json& j){
        auto s=a.song;
        const auto was=s;
        if(has(j,"title"))s.title=fitting(j["title"].value);
        if(has(j,"artist"))s.artist=fitting(j["artist"].value);
        if(has(j,"made_by"))s.charter=fitting(j["made_by"].value);
        if(has(j,"volume"))s.volume=whole(j,"volume",5,100);
        if(has(j,"tempo")){s.tempo=std::round(number(j,"tempo",40,400)*1000)/1000;s.settle();}
        if(has(j,"first_beat_ms")){s.first=number(j,"first_beat_ms",-5000,600000)/1000;if(s.shift()<-.5||s.shift()+s.sound<.8)s.settle();}
        if(s.tempo!=was.tempo||s.first!=was.first)s.follow(was);
        if(has(j,"bars_before_music")){const int by=whole(j,"bars_before_music",0,60)-s.lead;if(by&&!s.canLead(by))throw Trouble{"There have to be at least 0.8 seconds before the music, and the song cannot be longer than 7 minutes."};const auto before=s;s.lead+=by;s.follow(before);}
        const double most=std::min(double(custom::kLongest)-5,double(a.sound.file.size()/2)/kRate+s.shift()+.01);
        if(has(j,"end_seconds"))s.end=number(j,"end_seconds",10,most);
        if(has(j,"fade_seconds"))s.fade=number(j,"fade_seconds",0,30);
        if(has(j,"preview_from_seconds")){s.from=number(j,"preview_from_seconds",0,s.end-3);s.to=std::min(s.end,std::max(s.to,s.from+3));}
        if(has(j,"preview_to_seconds"))s.to=number(j,"preview_to_seconds",s.from+2.5,s.end+.01);
        for(int d=0;d<4;++d)if(has(j["levels"],kLevelNames[d]))s.level[d]=whole(j["levels"],kLevelNames[d],0,15);
        if(has(j,"cover_file")){
            a.coverFrom(onThisComputer(j["cover_file"].value));
            if(!a.dialog.buttons.empty()){a.dialog={};throw Trouble{"The cover cannot be read. Nothing was changed."};}
            s.art=a.song.art;
        }
        a.change([&]{a.song=s;});
        a.side=App::SIDE_SONG;
        return tell("The song's data was changed.");
    }
    std::string setSections(const Json& j){
        mayChangeStage(j);
        std::vector<Section> all;
        for(auto& q:j["sections"].items){
            Section s;
            s.bar=bar(q,"bar");s.seed=unsigned(all.size())*7919u+1u;s.palette=int(all.size()*5+2)%kPaletteCount;s.name="Section "+std::to_string(all.size()+1);
            if(all.empty()?s.bar!=0:s.bar<=all.back().bar)throw Trouble{all.empty()?"The first section has to begin at bar 1.":"The sections have to be in order, and no two can begin at the same bar."};
            lookOf(q,s);
            all.push_back(s);
        }
        if(all.empty())throw Trouble{"There has to be at least one section."};
        a.change([&]{a.song.kept=nullptr;a.song.sections=all;});
        a.sectionA=a.sectionB=0;a.effect=-1;a.side=App::SIDE_PICKED;a.under();
        return tell(std::to_string(all.size())+" sections. Check them with look.");
    }
    std::string editSection(const Json& j){
        if(a.song.keeps())mayChangeStage(Json{});
        const int b=bar(j,"bar"),n=sectionAt(a.song,b);
        auto s=a.song.sections[size_t(n)];
        lookOf(j,s);
        a.change([&]{a.song.sections[size_t(n)]=s;});
        a.sectionA=a.sectionB=n;a.effect=-1;a.chosen.clear();a.side=App::SIDE_PICKED;
        a.go(s.bar*a.song.bar()+std::min(a.song.bar(),(sectionEnd(a.song,size_t(n))-s.bar)*a.song.bar()/2));a.scrollTo(s.bar*kBar);
        tell("The section \""+s.name+"\" was changed.");
        return done(sectionText(s));
    }
    std::string setEffects(const Json& j){
        if(a.song.keeps())mayChangeStage(Json{});
        const auto [from,to]=bars(j);
        std::vector<Moment> in;
        for(auto& q:j["effects"].items){
            Moment m;
            const int b=bar(q,"bar");
            if(b<from||b>to)throw Trouble{"An effect at bar "+std::to_string(b+1)+" is outside of from_bar and to_bar."};
            m.at=b*kBar+std::min(kBar-1,int(std::lround((number(q,"beat",1,4.9999)-1)*kBeat)));
            m.kind=choice(q,"kind",kMoments);
            if(has(q,"beats"))m.len=std::max(6,int(std::lround(number(q,"beats",.125,64)*kBeat)));
            if(has(q,"color"))m.color=choice(q,"color",kRoles);
            if(has(q,"strength"))m.power=choice(q,"strength",kPowers);
            if(showsObject(m.kind)&&has(q,"object"))m.object=objectOf(q["object"].value);
            if(m.kind==Moment::TEXT){m.object=q["text"].value.substr(0,60);if(m.object.empty())throw Trouble{"The effect Text needs a text."};}
            in.push_back(m);
        }
        if(a.song.moments.size()+in.size()>600)throw Trouble{"A song can have 600 effects."};
        a.change([&]{std::erase_if(a.song.moments,[&](auto& m){return m.at/kBar>=from&&m.at/kBar<=to;});a.song.moments.insert(a.song.moments.end(),in.begin(),in.end());a.sortMoments();});
        a.effect=-1;a.scrollTo(from*kBar);
        return tell(std::to_string(in.size())+" effects in bars "+std::to_string(from+1)+" to "+std::to_string(to+1)+", "+std::to_string(a.song.moments.size())+" in the whole song.");
    }
    // ---- Files
    /** Waits for the work in the background, and says what came of it. */
    void after(std::function<std::string()> then){
        waits=[this,then]()->std::optional<std::string>{
            if(!a.busy.empty())return {};
            if(!a.jobTrouble.empty()){const auto why=std::exchange(a.jobTrouble,{});a.dialog={};return failed(why);}
            return then();
        };
    }
    void openFile(const Json& j){
        const auto f=onThisComputer(j["file"].value);
        std::error_code e;
        auto ending=lower(utf8(f.extension().wstring()));
        if(!f.is_absolute()||!fs::is_regular_file(f,e))throw Trouble{"There is no such file: "+j["file"].value};
        static constexpr const char* kinds[]={".gcsong",".mp3",".wav",".flac",".m4a",".aac",".wma",".opus",".ogg"};
        if(std::none_of(std::begin(kinds),std::end(kinds),[&](auto* k){return ending==k;}))throw Trouble{"The editor opens .gcsong and music files."};
        if(a.open&&a.dirty&&!yes(j,"discard_changes"))throw Trouble{"The song that is open has changes that were not saved. Save it, or ask the person whether they can be thrown away."};
        a.openAny(f,true);
        after([this]{a.backup=!a.file.empty();return done(overview());});
    }
    void intoGame(const Json& j){
        const auto l=a.lacks();
        if(!l.empty()){std::string o="The song is not ready:";for(auto& x:l)o+="\n- "+utf8(x);throw Trouble{o};}
        a.intoGame();
        if(!a.dialog.buttons.empty()){
            const auto q=std::exchange(a.dialog,{});
            if(!yes(j,"replace"))throw Trouble{"An older version of this song is in the game. Ask the person, then use replace."};
            q.buttons.front().second();
        }
        after([]{return done("It is in the game now. The song list shows it the next time that the game starts.");});
    }
    // ---- Pictures
    std::string jpegOf(IWICBitmapSource* from){
        auto& images=a.p.images;
        ComPtr<IStream> out;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> bag;ComPtr<IWICFormatConverter> plain;
        UINT w=0,h=0;
        from->GetSize(&w,&h);
        WICPixelFormatGUID f=GUID_WICPixelFormat24bppBGR;
        PROPBAG2 name{};
        name.pstrName=const_cast<LPOLESTR>(L"ImageQuality");
        VARIANT v;VariantInit(&v);v.vt=VT_R4;v.fltVal=.85f;
        if(FAILED(images->CreateFormatConverter(&plain))||FAILED(plain->Initialize(from,f,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&out))||FAILED(images->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder))||
           FAILED(encoder->Initialize(out.Get(),WICBitmapEncoderNoCache))||FAILED(encoder->CreateNewFrame(&frame,&bag))||FAILED(bag->Write(1,&name,&v))||FAILED(frame->Initialize(bag.Get()))||FAILED(frame->SetSize(w,h))||FAILED(frame->SetPixelFormat(&f))||FAILED(frame->WriteSource(plain.Get(),nullptr))||FAILED(frame->Commit())||FAILED(encoder->Commit()))throw Trouble{"The picture could not be made."};
        HGLOBAL g=nullptr;
        STATSTG about{};
        if(FAILED(GetHGlobalFromStream(out.Get(),&g))||FAILED(out->Stat(&about,STATFLAG_NONAME)))throw Trouble{"The picture could not be made."};
        std::string s(static_cast<const char*>(GlobalLock(g)),size_t(about.cbSize.QuadPart));
        GlobalUnlock(g);
        return s;
    }
    /** Pictures with their names, side by side. Those that are missing stay empty. */
    std::string sheetOf(const std::vector<std::pair<std::string,ComPtr<IWICBitmapSource>>>& all,int cols,float w,float h,float label){
        cols=std::min(cols,int(all.size()));
        const int rows=int((all.size()+size_t(cols)-1)/size_t(cols));
        ComPtr<IWICBitmap> b;ComPtr<ID2D1RenderTarget> t;
        if(!sheet.images)sheet.begin();
        if(FAILED(a.p.images->CreateBitmap(UINT(float(cols)*(w+4)),UINT(float(rows)*(h+label)),GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&b))||FAILED(sheet.shapes()->CreateWicBitmapRenderTarget(b.Get(),D2D1::RenderTargetProperties(),&t)))throw Trouble{"The picture could not be made."};
        t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        sheet.use(t.Get());
        t->BeginDraw();
        t->Clear(D2D1::ColorF(0x101114));
        for(size_t i=0;i<all.size();++i){
            const float x=float(int(i)%cols)*(w+4),y=float(int(i)/cols)*(h+label);
            if(all[i].second)sheet.picture(sheet.bitmap(all[i].second.Get()).Get(),x,y+label,w,h);
            sheet.text(wide(all[i].first),x+4,y,w-6,label,13,0xffffffff,600);
        }
        t->EndDraw();
        sheet.use(nullptr);
        return jpegOf(b.Get());
    }
    void look(const Json& j){
        struct Shot {std::string name;double at;};
        auto want=std::make_shared<std::vector<Shot>>();
        for(auto& q:j["places"].items){const int b=bar(q,"bar");const double beat=has(q,"beat")?number(q,"beat",1,4.9999):1;want->push_back({"Bar "+std::to_string(b+1)+(beat>1?", beat "+num(beat):""),a.song.seconds(b*kBar+(beat-1)*kBeat)});}
        if(want->empty()||want->size()>12)throw Trouble{"places needs 1 to 12 places."};
        if(has(j,"difficulty"))show(level(j));
        if(a.player.playing())a.play(false);
        auto got=std::make_shared<std::vector<std::pair<std::string,ComPtr<IWICBitmapSource>>>>();
        const auto began=GetTickCount64();
        a.peek=(*want)[0].at;
        waits=[this,want,got,began]()->std::optional<std::string>{
            const auto& now=(*want)[got->size()];
            a.peek=now.at;
            if(!a.live.shows(now.at)){
                const auto why=a.live.says();
                if(GetTickCount64()-began<60000&&(why.empty()||!a.live.broken()))return {};
                a.peek.reset();
                return failed("The game shows no picture. "+why);
            }
            ComPtr<IWICBitmap> b;
            const UINT w=custom::kLiveWide,h=custom::kLiveHigh;
            if(SUCCEEDED(a.p.images->CreateBitmapFromMemory(w,h,GUID_WICPixelFormat32bppBGR,w*4,w*h*4,reinterpret_cast<BYTE*>(const_cast<unsigned*>(a.live.picture())),&b)))got->push_back({now.name+"  "+utf8(clockText(now.at)),b});
            else got->push_back({now.name,nullptr});
            if(got->size()<want->size())return {};
            a.peek.reset();a.again=true;
            const bool one=got->size()==1;
            std::string text="What the game draws in "+std::string(kLevelNames[a.level])+":";
            for(auto& g:*got)text+=" "+g.first+".";
            return with(text,one?sheetOf(*got,1,540,960,24):sheetOf(*got,got->size()>6?6:int(got->size()),270,480,22));
        };
    }
    void search(const Json& j){
        const int kind=choice(j,"kind",std::array{"Scenes","Arcade","Objects"});
        const auto query=lower(j["query"].value);
        const auto fits=[&](const std::string& s){return query.empty()||lower(s).find(query)!=std::string::npos;};
        std::vector<std::pair<std::string,std::string>> all;           // a line, and the key of its picture
        if(kind==0){for(int i=0;i<kSceneCount;++i)if(fits(sceneName(i))||fits(sceneGroup(i)))all.push_back({std::string(sceneName(i))+" ("+sceneGroup(i)+")","s:"+std::to_string(i)});}
        else if(kind==2){for(auto& o:kObjects)if(fits(o.name)||fits(kGroups[o.group]))all.push_back({std::string(o.name)+" ("+kGroups[o.group]+")","o:"+std::string(o.name)});}
        else for(auto& q:kArcade){
            bool group=false;
            std::string seen;
            for(int g=0;g<int(std::size(kGroups));++g)if(q.groups>>g&1){group|=fits(kGroups[g]);seen+=(seen.empty()?"":", ")+std::string(kGroups[g]);}
            if(fits(q.title)||fits(q.chart)||group)all.push_back({std::string(q.title)+" | "+q.chart+" | "+std::to_string(q.tempo)+" BPM | good bars "+std::to_string(q.takes[0]+1)+", "+std::to_string(q.takes[1]+1)+", "+std::to_string(q.takes[2]+1)+" | "+seen,"a:"+std::string(q.chart)+":"+std::to_string(q.takes[0])});
        }
        const size_t skip=has(j,"skip")?size_t(whole(j,"skip",0,2000)):0,most=kind==1?60:300;
        std::string text=std::to_string(all.size())+" found.";
        for(size_t i=skip;i<all.size()&&i<skip+most;++i)text+="\n"+all[i].first;
        if(all.size()>skip+most)text+="\nThere are more: use skip "+std::to_string(skip+most)+", or a query.";
        if(!yes(j,"picture")||all.size()<=skip){waits=[text]{return std::optional(done(text));};return;}
        auto want=std::make_shared<std::vector<std::pair<std::string,std::string>>>(all.begin()+ptrdiff_t(skip),all.begin()+ptrdiff_t(std::min(all.size(),skip+24)));
        for(auto& w:*want)if(!a.booth.has(w.second))a.booth.ask(w.second);
        const auto began=GetTickCount64();
        waits=[this,want,began,text,kind]()->std::optional<std::string>{
            const bool there=std::all_of(want->begin(),want->end(),[&](auto& w){return a.booth.has(w.second);});
            if(!there&&a.booth.allowed&&a.game.missing().empty()&&GetTickCount64()-began<90000)return {};
            std::vector<std::pair<std::string,ComPtr<IWICBitmapSource>>> got;
            for(auto& w:*want){ComPtr<IWICFormatConverter> c;a.booth.read(w.second,c);got.push_back({w.first.substr(0,std::min(w.first.find(" | "),w.first.rfind(" ("))),c});}
            return with(text,kind==2?sheetOf(got,8,150,150,20):sheetOf(got,8,150,190,20));
        };
    }
    // ---- One call
    std::string run(const std::string& name,const Json& j){
        if(name=="list_songs"){
            std::string o="[";
            for(auto& r:a.recent)o+=(o.size()>1?",":"")+std::string("{\"title\":")+quoted(utf8(r.title))+",\"artist\":"+quoted(utf8(r.artist))+",\"file\":"+quoted(utf8(r.file.wstring()))+"}";
            return done(o+"]");
        }
        if(name=="open_song"){openFile(j);return {};}
        if(name=="search_library"){search(j);return {};}
        if(!a.open)return failed("No song is open in the editor. Use open_song with a song or a music file, or list_songs.");
        if(name=="get_song")return done(overview());
        if(name=="save_song"){a.save();after([this]{return done("Saved: "+utf8(a.file.wstring()));});return {};}
        if(name=="put_into_game"){intoGame(j);return {};}
        if(name=="set_song")return setSong(j);
        if(name=="hear"){
            const auto [from,to]=bars(j);
            if(to-from>=64)throw Trouble{"64 bars at most."};
            float top[3]{1e-6f,1e-6f,1e-6f};
            for(int k=0;k<3;++k){std::vector<float> v;for(auto& s:a.slots)v.push_back(k==0?s.hit:k==1?s.low:s.high);if(v.empty())break;const auto at=v.begin()+ptrdiff_t(v.size()*98/100);std::nth_element(v.begin(),at,v.end());top[k]=std::max(top[k],*at);}
            std::string o="Sixteenths of each bar, a space between the beats. Energy 0 to 1 is that of the part of the song.";
            for(int b=from;b<=to;++b){
                o+="\n"+std::to_string(b+1)+":";
                for(int k=0;k<3;++k){
                    o+=k==0?" hit":k==1?" | low":" | high";
                    for(int i=0;i<16;++i){const size_t n=size_t(b*16+i);const float v=n<a.slots.size()?(k==0?a.slots[n].hit:k==1?a.slots[n].low:a.slots[n].high)/top[k]:0;o+=(i%4?"":" ");o+=char('0'+std::clamp(int(v*9+.5f),0,9));}
                }
                o+=" | energy "+num(std::round(energyAt(a.parts,b)*100)/100);
            }
            return done(o);
        }
        if(name=="get_notes"){const auto [from,to]=bars(j);return done(notesOf(level(j),from,to));}
        if(name=="set_notes")return setNotes(j);
        if(name=="draft_notes"){const int d=level(j);show(d);a.change([&]{a.song.notes[d]=draft(a.song,a.slots,a.parts,d,a.draftSeed++);});return tell(std::to_string(countNotes(a.song.notes[d]))+" notes were drafted for "+kLevelNames[d]+".");}
        if(name=="make_easier"){
            const int d=level(j,"from");
            if(!d)throw Trouble{"Simple is the easiest one."};
            if(!countNotes(a.song.notes[d]))throw Trouble{std::string(kLevelNames[d])+" has no notes."};
            a.change([&]{for(int k=d-1;k>=0;--k)a.song.notes[k]=easier(a.song,a.slots,a.parts,a.song.notes[k+1],k);});
            return tell(std::string("The levels below ")+kLevelNames[d]+" were made: "+std::to_string(countNotes(a.song.notes[0]))+" notes in Simple"+(d>1?", "+std::to_string(countNotes(a.song.notes[1]))+" in Normal":"")+(d>2?", "+std::to_string(countNotes(a.song.notes[2]))+" in Hard":"")+".");
        }
        if(name=="set_sections")return setSections(j);
        if(name=="edit_section")return editSection(j);
        if(name=="set_effects")return setEffects(j);
        if(name=="propose_stage"){
            mayChangeStage(j);
            const int style=choice(j,"style",std::array{"Scenes","Arcade","Mix"});
            const bool effects=yes(j,"effects");
            a.change([&]{a.song.kept=nullptr;a.song.sections=planStage(a.song,a.parts,++a.stageSeed,style);if(effects)a.song.moments=planMoments(a.song,a.slots,a.parts,++a.momentSeed);});
            a.sectionA=a.sectionB=0;a.effect=-1;a.under();
            tell("A new stage.");
            std::string o="[";
            for(auto& s:a.song.sections)o+=(o.size()>1?",\n":"")+sectionText(s);
            return done(o+"]\n"+std::to_string(a.song.moments.size())+" effects.");
        }
        if(name=="look"){look(j);return {};}
        if(name=="play"){
            if(a.player.playing())a.play(false);
            if(has(j,"from_bar")){const int b=bar(j,"from_bar");a.go(a.song.seconds(b*kBar));a.scrollTo(b*kBar);}
            if(yes(j,"playing"))a.play(true);
            return done(yes(j,"playing")?"It plays.":"It is quiet.");
        }
        if(name=="undo"){
            const int n=has(j,"steps")?whole(j,"steps",1,50):1;
            const bool back=!yes(j,"redo");
            int did=0;
            while(did<n&&!(back?a.past:a.future).empty()){a.step(back);++did;}
            return tell(std::to_string(did)+(did==1?" change was ":" changes were ")+(back?"taken back.":"brought back."));
        }
        return failed("Unknown tool: "+name);
    }
public:
    explicit Agent(App& app):a(app){}
    void begin(){door.begin(a.game.folder,a.window,App::WM_AGENT);begun=true;}
    void end(){if(begun)door.end();}
    /** Does what can be done just now. */
    void step(){
        if(!begun)return;
        if(waits){
            std::optional<std::string> o;
            try{o=waits();}catch(const Trouble& t){o=failed(t.why);a.peek.reset();}
            if(o){waits={};door.answer(std::move(*o));}
            return;
        }
        if(a.holds||!a.busy.empty())return;                            // the person is doing something, or the editor
        std::string text;
        if(!door.take(text))return;
        std::string o;
        try{
            const auto j=JsonReader(text).read();
            if(!a.agents)o=failed("The person has switched this off in the editor: Help, \"Let AI programs in\".");
            else if(!a.dialog.buttons.empty())o=failed("The editor asks the person something first: "+utf8(a.dialog.title)+" They have to answer it in the window.");
            else if(a.recording)o=failed("The person is recording notes just now.");
            else{a.agentAt=GetTickCount64();a.again=true;o=run(j["params"]["name"].value,j["params"]["arguments"]);}
        }catch(const Trouble& t){waits={};o=failed(t.why);}
        catch(const BadJson&){o=failed("This is not JSON.");}
        catch(const std::exception& e){waits={};o=failed(e.what());}
        if(!waits)door.answer(std::move(o));
    }
};
}
