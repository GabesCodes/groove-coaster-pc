/**
 * @file
 * The connection to a relay, see `wire.hpp`. Uses what Windows has, WinHTTP.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include "relay.hpp"
#include "wire.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>

namespace pc {
namespace {
constexpr DWORD kPing=2000,        ///< ms between two signs of life.
    kDead=8000;                    ///< After so many ms without an answer the connection counts as lost.
/** Asks everybody on the network for a code. False when nobody answers in time. */
bool findRelay(const WirePlace& where,const std::string& code,const std::atomic<bool>& quit,WirePlace& found){
    const SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(s==INVALID_SOCKET)return false;
    const int on=1;
    setsockopt(s,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<const char*>(&on),sizeof on);
    // This computer, and the broadcast address of every network that it belongs to. The general one only reaches one of them.
    std::vector<ULONG> all{htonl(INADDR_LOOPBACK)};
    if(!where.here){
        all.push_back(INADDR_BROADCAST);
        ULONG size=32768;
        std::vector<char> room(size);
        auto* a=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(room.data());
        if(GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER,nullptr,a,&size)==NO_ERROR)
            for(;a;a=a->Next)if(a->OperStatus==IfOperStatusUp)for(auto* u=a->FirstUnicastAddress;u;u=u->Next){
                const ULONG own=ntohl(reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr);
                if(u->OnLinkPrefixLength>0&&u->OnLinkPrefixLength<31)all.push_back(htonl(own|(0xffffffffu>>u->OnLinkPrefixLength)));
            }
    }
    const auto ask="GC4MAX-LINK? 1 "+code,answer="GC4MAX-LINK! 1 "+code+" ";
    bool good=false;
    for(int tries=0;tries<8&&!good&&!quit;++tries){
        for(const ULONG to:all){
            sockaddr_in at{};
            at.sin_family=AF_INET;at.sin_port=htons(u_short(where.look));at.sin_addr.s_addr=to;
            sendto(s,ask.data(),int(ask.size()),0,reinterpret_cast<const sockaddr*>(&at),sizeof at);
        }
        for(const ULONGLONG until=GetTickCount64()+400;GetTickCount64()<until&&!good;){
            WSAPOLLFD p{s,POLLRDNORM,0};
            if(WSAPoll(&p,1,50)<1||!(p.revents&POLLRDNORM))continue;
            char text[200];
            sockaddr_in from{};
            int size=sizeof from;
            const int got=recvfrom(s,text,sizeof text,0,reinterpret_cast<sockaddr*>(&from),&size);
            if(got<=int(answer.size())||std::string(text,answer.size())!=answer)continue;
            const int port=atoi(std::string(text+answer.size(),size_t(got)-answer.size()).c_str());
            if(port<1||port>65535)continue;
            wchar_t name[40]{};
            InetNtopW(AF_INET,&from.sin_addr,name,40);
            found={name,port,false,0,false};
            good=true;
        }
    }
    closesocket(s);
    return good;
}
}
std::string secret(size_t size,const char* letters){
    std::vector<unsigned char> dice(size);
    BCryptGenRandom(nullptr,dice.data(),ULONG(size),BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    std::string out;
    for(const auto d:dice)out+=letters[d%strlen(letters)];
    return out;
}
WirePlace readPlace(const std::string& address){
    const bool secure=address.starts_with("wss://");
    if(!secure&&!address.starts_with("ws://"))return {};
    auto rest=address.substr(secure?6:5);
    rest=rest.substr(0,rest.find('/'));
    const auto colon=rest.find(':');
    const int port=colon==rest.npos?secure?443:80:atoi(rest.c_str()+colon+1);
    rest=rest.substr(0,colon);
    if(rest.empty()||port<1||port>65535)return {};
    return {std::wstring(rest.begin(),rest.end()),port,secure,0,false};
}
struct Wire::Line {
    std::vector<WirePlace> places; ///< Where the relay may be.
    WirePlace place;               ///< Where it is.
    std::string code,              ///< Code of the room.
        key;                       ///< The player's secret number.
    bool host=false;               ///< He has opened the room.
    std::atomic<bool> quit=false;  ///< The threads shall end.
    std::atomic<int> state=WIRE_LOOKS, ///< See Wire::state().
        end=END_NONE;              ///< See Wire::end().
    std::mutex lock;               ///< For everything below.
    std::condition_variable wake,  ///< There is something to send, or #quit.
        done;                      ///< #left has changed.
    HINTERNET session=nullptr,     ///< WinHTTP's objects. NULL while there are none.
        connection=nullptr,        ///< See #session.
        request=nullptr,           ///< See #session.
        socket=nullptr;            ///< The WebSocket.
    bool left=false;               ///< The relay knows that the player leaves, or cannot be told.
    std::deque<std::vector<std::uint8_t>> out; ///< To be sent.
    std::vector<std::vector<std::uint8_t>> in; ///< See Wire::take().
    size_t held=0;                 ///< Bytes in #in.
    std::vector<std::string> lines;///< See Wire::notes().

    /** A line for the log. */
    void say(std::string text){const std::lock_guard hold(lock);if(lines.size()<200)lines.push_back(std::move(text));}
    /** Closes WinHTTP's objects. Whoever waits in one of them gets an error. */
    void drop(){
        HINTERNET all[4];
        {
            const std::lock_guard hold(lock);
            all[0]=std::exchange(socket,nullptr);all[1]=std::exchange(request,nullptr);
            all[2]=std::exchange(connection,nullptr);all[3]=std::exchange(session,nullptr);
            out.clear();
        }
        for(const auto h:all)if(h)WinHttpCloseHandle(h);
    }
    /** Keeps an object, unless the threads shall end. */
    bool keep(HINTERNET Line::*where,HINTERNET h){
        if(!h)return false;
        const std::lock_guard hold(lock);
        if(quit){WinHttpCloseHandle(h);return false;}
        this->*where=h;
        return true;
    }
    /** Connects once. 0 for success, the relay's number when it refuses, else -1. */
    int connect(){
        // A player's proxy only matters on the way to the internet.
        if(!keep(&Line::session,WinHttpOpen(L"GC4MAX-Link/1",place.secure?WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY:WINHTTP_ACCESS_TYPE_NO_PROXY,
                                            WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)))return -1;
        WinHttpSetTimeouts(session,5000,5000,5000,int(kDead));
        if(!keep(&Line::connection,WinHttpConnect(session,(place.host.find(L':')==place.host.npos?place.host:L"["+place.host+L"]").c_str(),INTERNET_PORT(place.port),0)))return -1;
        const auto path="/v1/"+code+"?key="+key+(host?"&host=1":"");
        if(!keep(&Line::request,WinHttpOpenRequest(connection,L"GET",std::wstring(path.begin(),path.end()).c_str(),nullptr,WINHTTP_NO_REFERER,
                                                   WINHTTP_DEFAULT_ACCEPT_TYPES,place.secure?WINHTTP_FLAG_SECURE:0)))return -1;
        if(!WinHttpSetOption(request,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)||
           !WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(request,nullptr))return -1;
        DWORD status=0,size=sizeof status;
        if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))return -1;
        if(status!=HTTP_STATUS_SWITCH_PROTOCOLS)return int(status);
        if(!keep(&Line::socket,WinHttpWebSocketCompleteUpgrade(request,0)))return -1;
        return 0;
    }
    /**
     * Connects to the first of #places that has the room, and keeps that as #place. All are knocked at together: some belong to networks
     * that this computer is not in, and only time shows that.
     * @return As connect(). When none has the room, the best answer.
     */
    int search(){
        struct Knock {size_t at;SOCKET s;};
        std::vector<Knock> all;
        for(size_t n=0;n<places.size()&&!quit;++n){
            ADDRINFOW hint{};
            hint.ai_socktype=SOCK_STREAM;
            ADDRINFOW* found=nullptr;
            if(GetAddrInfoW(places[n].host.c_str(),std::to_wstring(places[n].port).c_str(),&hint,&found))continue;
            const SOCKET s=::socket(found->ai_family,SOCK_STREAM,IPPROTO_TCP);
            u_long on=1;
            if(s!=INVALID_SOCKET&&!ioctlsocket(s,FIONBIO,&on)&&(!::connect(s,found->ai_addr,int(found->ai_addrlen))||WSAGetLastError()==WSAEWOULDBLOCK))all.push_back({n,s});
            else if(s!=INVALID_SOCKET)closesocket(s);
            FreeAddrInfoW(found);
        }
        int best=-1;
        for(const auto until=GetTickCount64()+6000;!all.empty()&&GetTickCount64()<until&&!quit;){
            std::vector<WSAPOLLFD> p;
            for(auto& k:all)p.push_back({k.s,POLLWRNORM,0});
            if(WSAPoll(p.data(),ULONG(p.size()),100)<1)continue;
            for(size_t i=p.size();i-->0;){
                if(!p[i].revents)continue;
                const bool there=p[i].revents&POLLWRNORM&&!(p[i].revents&(POLLERR|POLLHUP));
                closesocket(all[i].s);
                const size_t n=all[i].at;
                all.erase(all.begin()+ptrdiff_t(i));
                if(!there)continue;
                place=places[n];
                const int answer=connect();
                if(!answer){for(auto& k:all)closesocket(k.s);return 0;}
                drop();
                best=std::max(best,answer);
            }
        }
        for(auto& k:all)closesocket(k.s);
        return best;
    }
    /** Listens until the connection ends. */
    void listen(){
        std::vector<std::uint8_t> room(32768),whole;
        while(!quit){
            HINTERNET s;
            {const std::lock_guard hold(lock);s=socket;}
            if(!s)return;
            DWORD got=0;
            WINHTTP_WEB_SOCKET_BUFFER_TYPE kind{};
            if(const DWORD e=WinHttpWebSocketReceive(s,room.data(),DWORD(room.size()),&got,&kind)){
                if(!quit)say("Link: the connection is lost, "+std::to_string(e));
                return;
            }
            if(kind==WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE){if(!quit)say("Link: the relay has closed the connection");return;}
            if(kind==WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE||kind==WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE)continue; // "pong"
            whole.insert(whole.end(),room.begin(),room.begin()+ptrdiff_t(got));
            if(whole.size()>size_t(kMessageMost)*2)return;             // the relay passes on nothing that is longer
            if(kind!=WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)continue;
            const std::lock_guard hold(lock);
            held+=whole.size();
            in.push_back(std::exchange(whole,{}));
            if(in.size()>20000||held>32u<<20)return;                                 // the game does not take them, or somebody floods it
        }
    }
    /** The first thread: connects, listens, and connects again. */
    void run(){
        int tries=0;
        ULONGLONG lost=0;
        bool been=false;
        const bool looks=place.host.empty();
        while(!quit){
            int answer=-1;
            if(looks&&!been&&!findRelay(place,code,quit,place)){finish(END_NO_ROOM);return;}
            if(quit)break;
            answer=been||looks||places.size()<2?connect():search();
            if(!answer){
                been=true;tries=0;
                state=WIRE_OPEN;
                wake.notify_all();
                listen();
                lost=GetTickCount64();
            }
            drop();
            if(quit)break;
            if(answer==404||answer==409||answer==423){finish(been?END_LOST:answer==404?END_NO_ROOM:answer==409?END_TAKEN:END_FULL);return;}
            if(answer>0){say("Link: the relay answers "+std::to_string(answer));finish(END_NO_RELAY);return;}
            if(been)state=WIRE_LOST;
            if(been?GetTickCount64()-lost>kSeatKept:++tries>=3){finish(been?END_LOST:END_NO_RELAY);return;}
            // At once the first time, then with growing pauses.
            std::unique_lock hold(lock);
            wake.wait_for(hold,std::chrono::milliseconds(been&&!answer?50:1000),[&]{return quit.load();});
        }
    }
    /** There will be no connection any more. */
    void finish(WireEnd why){end=why;state=WIRE_OFF;}
    /** The second thread: sends. */
    void speak(){
        ULONGLONG pinged=0;
        std::unique_lock hold(lock);
        for(;;){
            wake.wait_for(hold,std::chrono::milliseconds(100),[&]{return quit||(socket&&!out.empty());});
            const auto s=socket;
            const bool over=quit;
            if(s&&state==WIRE_OPEN){
                auto all=std::exchange(out,{});
                hold.unlock();
                if(GetTickCount64()-pinged>=kPing){pinged=GetTickCount64();WinHttpWebSocketSend(s,WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,const_cast<char*>("ping"),4);}
                for(auto& m:all)if(WinHttpWebSocketSend(s,WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,m.data(),DWORD(m.size())))break; // the other thread notices
                if(over){char bye='X';WinHttpWebSocketSend(s,WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,&bye,1);}
                hold.lock();
            }
            if(over)break;
        }
        left=true;
        hold.unlock();
        done.notify_all();
        drop();
    }
};
Wire::Wire()=default;
Wire::~Wire(){close();}
void Wire::open(const std::vector<WirePlace>& places,const std::string& code,bool host,const std::string& key){
    close();
    WSADATA d;
    WSAStartup(MAKEWORD(2,2),&d);
    if(places.empty())return;
    line=std::make_shared<Line>();
    line->places=places;line->place=places[0];line->code=code;line->host=host;
    line->key=key;
    std::thread([l=line]{l->run();}).detach();
    std::thread([l=line]{l->speak();}).detach();
}
void Wire::close(){
    if(!line)return;
    {
        std::unique_lock hold(line->lock);
        line->quit=true;
        line->wake.notify_all();
        line->done.wait_for(hold,std::chrono::milliseconds(250),[&]{return line->left;});
    }
    line->drop();                  // also when the relay takes nothing any more
    line.reset();
}
void Wire::send(std::vector<std::uint8_t> message){
    if(!line||line->state!=WIRE_OPEN)return;
    const std::lock_guard hold(line->lock);
    if(line->out.size()<5000)line->out.push_back(std::move(message));
    line->wake.notify_all();
}
std::vector<std::vector<std::uint8_t>> Wire::take(){
    if(!line)return {};
    const std::lock_guard hold(line->lock);
    line->held=0;
    return std::exchange(line->in,{});
}
WireState Wire::state()const{return line?WireState(line->state.load()):WIRE_OFF;}
WireEnd Wire::end()const{return line?WireEnd(line->end.load()):END_NONE;}
std::vector<std::string> Wire::notes(){
    if(!line)return {};
    const std::lock_guard hold(line->lock);
    return std::exchange(line->lines,{});
}
}
