/**
 * @file
 * The port on the router, see `router.hpp`.
 *
 * 1. A question to everybody on the network, for a device that is an "InternetGatewayDevice" (SSDP). The answer has the address of a
 *    description. It counts only when it lies on the device that has answered.
 * 2. The description, XML, names the place for orders to the service "WANIPConnection" or "WANPPPConnection".
 * 3. There the port is ordered, with SOAP: `AddPortMapping`, `GetExternalIPAddress`, and in the end `DeletePortMapping`.
 *
 * Only a few names are looked for in the XML. Whatever a device sends, no more than 256 KB of it are read.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <winhttp.h>
#include "router.hpp"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace pc {
namespace {
constexpr int kLease=3600,         ///< Seconds for which the router keeps the port open.
    kAgain=1200;                   ///< Seconds until it is asked again.
/** Text between two others, from a place on. Empty when they are not there. */
std::string between(const std::string& all,const std::string& from,const std::string& to,size_t at=0){
    const auto a=all.find(from,at);
    if(a==all.npos)return {};
    const auto b=all.find(to,a+from.size());
    return b==all.npos?"":all.substr(a+from.size(),b-a-from.size());
}
/** Letters of a plain address. */
std::wstring wide(const std::string& s){return {s.begin(),s.end()};}
/** An address in the usual form. */
std::string text(const IN_ADDR& a){char out[40]{};InetNtopA(AF_INET,&a,out,sizeof out);return out;}
/** A request to a device in the own network. The status, 0 without an answer. */
int request(const std::string& host,int port,const std::string& path,const std::string& action,const std::string& body,std::string& answer){
    answer.clear();
    int status=0;
    const HINTERNET session=WinHttpOpen(L"GC4MAX-Link/1",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session)return 0;
    WinHttpSetTimeouts(session,3000,3000,3000,4000);
    DWORD never=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;                  // a device must not send the game elsewhere
    WinHttpSetOption(session,WINHTTP_OPTION_REDIRECT_POLICY,&never,sizeof never);
    const HINTERNET connection=WinHttpConnect(session,wide(host).c_str(),INTERNET_PORT(port),0);
    const HINTERNET r=connection?WinHttpOpenRequest(connection,body.empty()?L"GET":L"POST",wide(path).c_str(),nullptr,WINHTTP_NO_REFERER,
                                                    WINHTTP_DEFAULT_ACCEPT_TYPES,0):nullptr;
    const auto head=body.empty()?std::wstring():L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \""+wide(action)+L"\"\r\n";
    if(r&&WinHttpSendRequest(r,head.empty()?WINHTTP_NO_ADDITIONAL_HEADERS:head.c_str(),DWORD(-1),body.empty()?nullptr:const_cast<char*>(body.data()),
                             DWORD(body.size()),DWORD(body.size()),0)&&WinHttpReceiveResponse(r,nullptr)){
        DWORD code=0,size=sizeof code;
        WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&size,WINHTTP_NO_HEADER_INDEX);
        status=int(code);
        char part[8192];
        for(DWORD got=0;answer.size()<256*1024&&WinHttpReadData(r,part,sizeof part,&got)&&got;)answer.append(part,got);
    }
    for(const auto h:{r,connection,session})if(h)WinHttpCloseHandle(h);
    return status;
}
/** Where a router takes orders. */
struct Desk {
    std::string host,              ///< Its address.
        path,                      ///< The place there.
        service,                   ///< Name of the service.
        me;                        ///< This computer's address in the same network.
    int port=0;                    ///< The port of the desk.
};
/** Gives an order. The status, 0 without an answer, and the number of an error in `error`. */
int order(const Desk& d,const std::string& what,const std::string& values,std::string& answer,int& error){
    const auto body="<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:"+what+" xmlns:u=\""+d.service+"\">"+values+"</u:"+what+"></s:Body></s:Envelope>\r\n";
    const int status=request(d.host,d.port,d.path,d.service+"#"+what,body,answer);
    error=status==200?0:atoi(between(answer,"<errorCode>","</errorCode>").c_str());
    return status;
}
/** `<name>value</name>`. */
std::string value(const char* name,const std::string& v){return "<"+std::string(name)+">"+v+"</"+name+">";}
/** Reads the description of a device. */
bool readDesk(const std::string& place,const std::string& from,Desk& d){
    if(place.compare(0,7,"http://"))return false;
    const auto slash=place.find('/',7);
    const auto host=place.substr(7,slash==place.npos?place.npos:slash-7);
    const auto colon=host.find(':');
    d.host=host.substr(0,colon);
    d.port=colon==host.npos?80:atoi(host.c_str()+colon+1);
    if(d.host!=from||d.port<1||d.port>65535)return false;
    std::string all;
    if(request(d.host,d.port,slash==place.npos?"/":place.substr(slash),"","",all)!=200)return false;
    for(size_t at=all.find("<service>");at!=all.npos;at=all.find("<service>",at+1)){
        const auto part=all.substr(at,all.find("</service>",at)-at);
        d.service=between(part,"<serviceType>","</serviceType>");
        if(d.service.find(":WANIPConnection:")==d.service.npos&&d.service.find(":WANPPPConnection:")==d.service.npos)continue;
        if(d.service.size()>100||d.service.find_first_of("<>&\"\r\n")!=d.service.npos)continue;
        d.path=between(part,"<controlURL>","</controlURL>");
        if(!d.path.compare(0,7,"http://"))d.path=d.path.find('/',7)==d.path.npos?"/":d.path.substr(d.path.find('/',7));
        if(d.path.empty()||d.path[0]!='/')d.path="/"+d.path;
        if(d.path.size()<500&&d.path.find_first_of(" \r\n")==d.path.npos)return true;
    }
    return false;
}
/** This computer's address on the way to another one. */
std::string mySide(const std::string& to){
    const SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    sockaddr_in at{};
    at.sin_family=AF_INET;at.sin_port=htons(9);
    InetPtonA(AF_INET,to.c_str(),&at.sin_addr);
    int size=sizeof at;
    std::string out;
    if(s!=INVALID_SOCKET&&!connect(s,reinterpret_cast<const sockaddr*>(&at),sizeof at)&&!getsockname(s,reinterpret_cast<sockaddr*>(&at),&size))out=text(at.sin_addr);
    if(s!=INVALID_SOCKET)closesocket(s);
    return out;
}
/** Asks the network for a router. */
bool findDesk(const std::string& ask,const std::atomic<bool>& quit,Desk& d){
    sockaddr_in to{};
    to.sin_family=AF_INET;to.sin_port=htons(1900);
    InetPtonA(AF_INET,"239.255.255.250",&to.sin_addr);
    std::vector<std::string> from=homeAddresses();
    if(!ask.empty()){
        const auto colon=ask.find(':');
        InetPtonA(AF_INET,ask.substr(0,colon).c_str(),&to.sin_addr);
        to.sin_port=htons(u_short(colon==ask.npos?1900:atoi(ask.c_str()+colon+1)));
        from={"127.0.0.1"};
    }
    std::vector<WSAPOLLFD> all;
    for(const auto& own:from){     // from every network, the general way out only reaches one
        const SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(s==INVALID_SOCKET)continue;
        sockaddr_in at{};
        at.sin_family=AF_INET;
        InetPtonA(AF_INET,own.c_str(),&at.sin_addr);
        if(bind(s,reinterpret_cast<const sockaddr*>(&at),sizeof at)){closesocket(s);continue;}
        setsockopt(s,IPPROTO_IP,IP_MULTICAST_IF,reinterpret_cast<const char*>(&at.sin_addr),sizeof at.sin_addr);
        all.push_back({s,POLLRDNORM,0});
    }
    bool good=false;
    std::vector<std::string> known;
    for(int tries=0;tries<3&&!good&&!quit&&!all.empty();++tries){
        for(auto& p:all)for(const char* what:{"urn:schemas-upnp-org:device:InternetGatewayDevice:1","urn:schemas-upnp-org:device:InternetGatewayDevice:2"}){
            const auto q="M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: "+std::string(what)+"\r\n\r\n";
            sendto(p.fd,q.data(),int(q.size()),0,reinterpret_cast<const sockaddr*>(&to),sizeof to);
        }
        for(const auto until=GetTickCount64()+1500;GetTickCount64()<until&&!good&&!quit;){
            if(WSAPoll(all.data(),ULONG(all.size()),100)<1)continue;
            for(auto& p:all){
                if(!(p.revents&POLLRDNORM)||good)continue;
                char data[2048];
                sockaddr_in who{};
                int size=sizeof who;
                const int got=recvfrom(p.fd,data,sizeof data,0,reinterpret_cast<sockaddr*>(&who),&size);
                if(got<=0)continue;
                std::string answer(data,size_t(got)),low=answer;
                for(auto& c:low)c=char(tolower(static_cast<unsigned char>(c)));
                const auto at=low.find("\r\nlocation:");
                if(at==low.npos||low.find("internetgatewaydevice")==low.npos)continue;
                auto place=answer.substr(at+11,answer.find("\r\n",at+11)-at-11);
                place.erase(0,place.find_first_not_of(' '));
                if(std::find(known.begin(),known.end(),place)!=known.end()||known.size()>20)continue;
                known.push_back(place);
                good=readDesk(place,text(who.sin_addr),d);
            }
        }
    }
    for(auto& p:all)closesocket(p.fd);
    if(good)d.me=mySide(d.host);
    return good&&!d.me.empty();
}
/** Calls something for every address of this computer in a network that works. */
template<class F> void eachAddress(int family,F what){
    ULONG size=65536;
    std::vector<char> room(size);
    auto* a=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(room.data());
    if(GetAdaptersAddresses(ULONG(family),GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER|GAA_FLAG_INCLUDE_GATEWAYS,nullptr,a,&size)!=NO_ERROR)return;
    for(;a;a=a->Next)if(a->OperStatus==IfOperStatusUp&&a->IfType!=IF_TYPE_SOFTWARE_LOOPBACK)
        for(auto* u=a->FirstUnicastAddress;u;u=u->Next)what(*u,a->FirstGatewayAddress!=nullptr);
}
}
struct Router::Work {
    int inside=0,                  ///< The port on this computer.
        old=0;                     ///< See Router::sweep(). 0 for usual work.
    std::atomic<bool> endless=false, ///< See Router::forever().
        shut=true;                 ///< Nothing is open on the router.
    std::string ask;               ///< See Router::open().
    std::atomic<int> state=ROUTER_ASKS, ///< See Router::state().
        outside=0;                 ///< The port on the router.
    std::atomic<bool> quit=false;  ///< The thread shall end.
    std::mutex lock;               ///< For everything below.
    std::condition_variable wake,  ///< #quit has changed.
        done;                      ///< #over has.
    bool over=false;               ///< The thread has nothing more to do.
    std::string address;           ///< See Router::address().
    std::vector<std::string> lines;///< See Router::notes().

    /** A line for the log. */
    void say(std::string line){const std::lock_guard hold(lock);if(lines.size()<50)lines.push_back(std::move(line));}
    /** Orders the port. */
    bool add(const Desk& d,int port,int& error){
        std::string answer;
        for(const int lease:{kLease,0}){                               // some routers only know "for ever"
            const int status=order(d,"AddPortMapping",value("NewRemoteHost","")+value("NewExternalPort",std::to_string(port))+value("NewProtocol","TCP")+
                value("NewInternalPort",std::to_string(inside))+value("NewInternalClient",d.me)+value("NewEnabled","1")+
                value("NewPortMappingDescription","Groove Coaster 4MAX")+value("NewLeaseDuration",std::to_string(lease)),answer,error);
            if(status==200){endless=!lease;shut=false;return true;}
            if(error!=725)return false;
        }
        return false;
    }
    /** Whether a port belongs to this game on this computer, as far as the router says. */
    bool ours(const Desk& d,int port){
        std::string answer;
        int error=0;
        return order(d,"GetSpecificPortMappingEntry",value("NewRemoteHost","")+value("NewExternalPort",std::to_string(port))+value("NewProtocol","TCP"),answer,error)==200&&
            between(answer,"<NewInternalClient>","</NewInternalClient>")==d.me&&between(answer,"<NewPortMappingDescription>","</NewPortMappingDescription>")=="Groove Coaster 4MAX";
    }
    /** Gives it back. */
    void remove(const Desk& d,int port){
        std::string answer;
        int error=0;
        const int status=order(d,"DeletePortMapping",value("NewRemoteHost","")+value("NewExternalPort",std::to_string(port))+value("NewProtocol","TCP"),answer,error);
        if(status==200||error==714)shut=true;                          // 714: there is none
        say(status==200?"Router: port "+std::to_string(port)+" is closed again":"Router: it does not close port "+std::to_string(port)+", error "+std::to_string(error));
    }
    /** Everything, on the thread. */
    void run(){
        Desk d;
        if(!findDesk(ask,quit,d)){
            if(!quit){say("Router: none answers");state=ROUTER_SILENT;}
            return;
        }
        if(old){
            if(ours(d,old))remove(d,old);
            state=ROUTER_CLOSED;   // what is not ours any more is somebody else's
            return;
        }
        std::string answer;
        int error=0;
        order(d,"GetExternalIPAddress","",answer,error);
        auto own=between(answer,"<NewExternalIPAddress>","</NewExternalIPAddress>");
        if(!isPublic(own)){say("Router: it has no address of its own on the internet");state=ROUTER_SHARED;return;}
        int port=0;
        // The same port as inside if that is free: it is easier to explain. 718 says that it belongs to another computer.
        for(int n=0;n<8&&!port&&!quit;++n){
            if(add(d,inside+n,error))port=inside+n;
            else{
                if(!error&&ours(d,inside+n))remove(d,inside+n);        // it has done it, but its answer came too late
                if(error!=718)break;
            }
        }
        if(!port){if(!quit){say("Router: it does not open a port, error "+std::to_string(error));state=ROUTER_REFUSES;}return;}
        {const std::lock_guard hold(lock);address=own;}
        outside=port;
        say("Router: port "+std::to_string(port)+" is open");
        state=ROUTER_OPEN;
        for(;;){
            {
                std::unique_lock hold(lock);
                wake.wait_for(hold,std::chrono::seconds(kAgain),[&]{return quit.load();});
            }
            if(quit)break;
            if(!add(d,port,error))say("Router: it does not keep the port open, error "+std::to_string(error));
        }
        remove(d,port);
    }
};
Router::Router()=default;
Router::~Router(){close();}
void Router::open(int port,const std::string& ask){
    close();
    WSADATA d;
    WSAStartup(MAKEWORD(2,2),&d);
    work=std::make_shared<Work>();
    work->inside=port;work->ask=ask;
    std::thread([w=work]{
        w->run();
        {const std::lock_guard hold(w->lock);w->over=true;}
        w->done.notify_all();
    }).detach();
}
void Router::sweep(int port,const std::string& ask){
    close();
    WSADATA d;
    WSAStartup(MAKEWORD(2,2),&d);
    work=std::make_shared<Work>();
    work->old=port;work->ask=ask;
    std::thread([w=work]{
        w->run();
        {const std::lock_guard hold(w->lock);w->over=true;}
        w->done.notify_all();
    }).detach();
}
bool Router::forever()const{return work&&work->state==ROUTER_OPEN&&work->endless;}
bool Router::close(){
    if(!work)return true;
    std::unique_lock hold(work->lock);
    work->quit=true;
    work->wake.notify_all();
    work->done.wait_for(hold,std::chrono::milliseconds(1500),[&]{return work->over;});
    const bool shut=work->over&&work->shut;
    hold.unlock();
    work.reset();
    return shut;
}
RouterState Router::state()const{return work?RouterState(work->state.load()):ROUTER_SILENT;}
std::string Router::address()const{if(!work)return {};const std::lock_guard hold(work->lock);return work->address;}
int Router::port()const{return work?work->outside.load():0;}
std::vector<std::string> Router::notes(){
    if(!work)return {};
    const std::lock_guard hold(work->lock);
    return std::exchange(work->lines,{});
}
std::vector<std::string> homeAddresses(){
    std::vector<std::string> first,rest;
    eachAddress(AF_INET,[&](const IP_ADAPTER_UNICAST_ADDRESS& u,bool wayOut){
        const auto a=text(reinterpret_cast<const sockaddr_in*>(u.Address.lpSockaddr)->sin_addr);
        if(a.compare(0,4,"127.")&&a.compare(0,8,"169.254."))(wayOut?first:rest).push_back(a);
    });
    first.insert(first.end(),rest.begin(),rest.end());
    if(first.size()>4)first.resize(4);
    return first;
}
std::string ownSix(){
    std::string best;
    ULONG longest=0;
    eachAddress(AF_INET6,[&](const IP_ADAPTER_UNICAST_ADDRESS& u,bool wayOut){
        const auto& a=reinterpret_cast<const sockaddr_in6*>(u.Address.lpSockaddr)->sin6_addr;
        if(!wayOut||(a.u.Byte[0]&0xe0)!=0x20||u.DadState!=IpDadStatePreferred||u.PreferredLifetime<=longest)return;
        char out[64]{};
        InetNtopA(AF_INET6,&a,out,sizeof out);
        best=out;longest=u.PreferredLifetime;                          // the one that stays longest
    });
    return best;
}
bool isPublic(const std::string& address){
    IN_ADDR a;
    if(InetPtonA(AF_INET,address.c_str(),&a)!=1)return false;
    const unsigned n=ntohl(a.s_addr),b=n>>24;
    return b&&b!=10&&b!=127&&b<224&&n>>20!=0xac1&&n>>16!=0xc0a8&&n>>16!=0xa9fe&&n>>22!=0x64400000u>>22;
}
}
