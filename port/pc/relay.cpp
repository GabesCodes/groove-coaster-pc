/**
 * @file
 * The relay inside the host's game, see `relay.hpp`. A small WebSocket server (RFC 6455) for one room.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include "relay.hpp"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>

namespace pc {
namespace {
/** A connection. */
struct Client {
    SOCKET s;                      ///< Its socket.
    std::string in,                ///< Bytes that were not understood yet.
        out,                       ///< Bytes that are still to be sent.
        part;                      ///< The beginning of a message that comes in pieces.
    bool open=false,               ///< It is a WebSocket now.
        ends=false;                ///< It is closed once #out is sent.
    int seat=-1,                   ///< The player's seat.
        whole=0;                   ///< Kind of the message that #part belongs to.
    ULONGLONG came=GetTickCount64(), ///< When it was accepted.
        heard=came,                ///< When something came last.
        filled=came;               ///< When #allowance and #bytes were filled last.
    double allowance=400,          ///< So many messages it may still send now. Nobody needs more than 20 a second.
        bytes=2u<<20;              ///< So many bytes. A whole play is a quarter of a million at most.
};
/** A seat. */
struct Seat {
    std::string key;               ///< The player's secret number. Empty for a free one.
    Client* client=nullptr;        ///< His connection. NULL while it is lost.
    ULONGLONG lost=0;              ///< Since when it is.
};
/** Base64 of some bytes. */
std::string base64(const unsigned char* data,size_t size){
    static const char letters[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for(size_t i=0;i<size;i+=3){
        const unsigned v=unsigned(data[i])<<16|(i+1<size?unsigned(data[i+1])<<8:0)|(i+2<size?data[i+2]:0);
        for(int k=0;k<4;++k)out+=i+size_t(k)<=size?letters[v>>(18-6*k)&63]:'=';
    }
    return out;
}
/** What a WebSocket server has to answer to a key, so that both know they mean the same thing. */
std::string answerTo(const std::string& key){
    const auto text=key+"258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    unsigned char hash[20]{};
    BCRYPT_ALG_HANDLE sha=nullptr;
    if(BCryptOpenAlgorithmProvider(&sha,BCRYPT_SHA1_ALGORITHM,nullptr,0)<0)return {};
    BCRYPT_HASH_HANDLE h=nullptr;
    if(BCryptCreateHash(sha,&h,nullptr,0,nullptr,0,0)>=0){
        BCryptHashData(h,reinterpret_cast<PUCHAR>(const_cast<char*>(text.data())),ULONG(text.size()),0);
        BCryptFinishHash(h,hash,sizeof hash,0);
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(sha,0);
    return base64(hash,sizeof hash);
}
/** The value of a line of the request, without regard to capitals in its name. */
std::string header(const std::string& all,const char* name){
    const size_t length=strlen(name);
    for(size_t at=all.find("\r\n");at!=all.npos;at=all.find("\r\n",at+2)){
        if(_strnicmp(all.c_str()+at+2,name,length)||all[at+2+length]!=':')continue;
        const auto end=all.find("\r\n",at+2);
        auto from=at+3+length;
        while(from<end&&all[from]==' ')++from;
        return all.substr(from,end-from);
    }
    return {};
}
/** A value of the address, `name=value`. */
std::string query(const std::string& path,const std::string& name){
    for(size_t at=path.find('?');at!=path.npos;at=path.find('&',at+1))
        if(!path.compare(at+1,name.size()+1,name+"="))return path.substr(at+2+name.size(),path.find('&',at+1)-at-2-name.size());
    return {};
}
/** Has a socket never wait. */
void neverWait(SOCKET s){u_long on=1;ioctlsocket(s,FIONBIO,&on);}
}
struct Relay::Room {
    std::string code;              ///< The code.
    SOCKET door=INVALID_SOCKET,    ///< Takes connections.
        ear=INVALID_SOCKET;        ///< Hears who looks for the code.
    int port=0;                    ///< See Relay::port().
    std::vector<std::unique_ptr<Client>> clients; ///< The connections.
    Seat seats[kSeats];            ///< The seats. The host has the first.
    std::atomic<bool> quit=false;  ///< The thread shall end.
    std::thread thread;            ///< It.
    std::mutex lock;               ///< For #lines.
    std::vector<std::string> lines;///< See Relay::notes().

    /** A line for the log. */
    void say(std::string line){const std::lock_guard hold(lock);if(lines.size()<200)lines.push_back(std::move(line));}
    /** Sends a frame of a WebSocket. A server does not mask. */
    void frame(Client& c,int kind,const std::string& data){
        if(c.ends)return;
        c.out+=char(0x80|kind);
        if(data.size()<126)c.out+=char(data.size());
        else{c.out+=char(126);c.out+=char(data.size()>>8);c.out+=char(data.size()&255);}
        c.out+=data;
        // Somebody who takes nothing any more must not fill the memory. He can come back and gets everything again.
        if(c.out.size()>2u<<20){say("Relay: seat "+std::to_string(c.seat)+" takes nothing");c.out.clear();c.ends=true;}
    }
    /** Sends a message to all others who are connected. */
    void others(const Client& from,const std::string& data){for(auto& s:seats)if(s.client&&s.client!=&from)frame(*s.client,2,data);}
    /** Refuses a request. */
    void refuse(Client& c,int status){
        c.out+="HTTP/1.1 "+std::to_string(status)+" No\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        c.ends=true;
    }
    /** Somebody wants to come in. */
    void greet(Client& c,const std::string& all){
        const auto line=all.substr(0,all.find("\r\n"));
        const auto from=line.find(' '),to=line.find(' ',from==line.npos?from:from+1);
        const auto key=header(all,"Sec-WebSocket-Key");
        if(line.compare(0,4,"GET ")||to==line.npos||key.empty()){refuse(c,400);return;}
        const auto path=line.substr(from+1,to-from-1),who=query(path,"key");
        if(path.compare(0,4,"/v1/")||who.size()<16||who.size()>64){refuse(c,400);return;}
        if(path.substr(4,path.find('?')-4)!=code){refuse(c,404);return;}
        int seat=-1;
        for(int n=0;n<kSeats;++n)if(seats[n].key==who)seat=n;          // he comes back
        if(seat<0&&query(path,"host")=="1"){
            if(!seats[0].key.empty()){refuse(c,409);return;}
            seat=0;
        }else if(seat<0){
            if(seats[0].key.empty()){refuse(c,404);return;}
            for(int n=kSeats;n-->1;)if(seats[n].key.empty())seat=n;
            if(seat<0){refuse(c,423);return;}
        }
        auto& s=seats[seat];
        if(s.client){s.client->seat=-1;s.client->ends=true;s.client->out.clear();} // his old connection, which only looks alive
        s={who,&c,0};
        c.out+="HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: "+answerTo(key)+"\r\n\r\n";
        c.open=true;c.seat=seat;
        int there=0;
        for(int n=0;n<kSeats;++n)if(seats[n].client)there|=1<<n;
        frame(c,2,std::string("W")+char(seat)+char(there));
        others(c,std::string("J")+char(seat));
        say("Relay: seat "+std::to_string(seat)+" is there");
    }
    /** Frees a seat for good. */
    void free(int seat){
        seats[seat]={};
        for(auto& s:seats)if(s.client)frame(*s.client,2,std::string("G")+char(seat));
        say("Relay: seat "+std::to_string(seat)+" is free");
    }
    /** A connection has ended, whatever the reason. */
    void lost(Client& c){
        if(c.seat<0)return;
        const int seat=std::exchange(c.seat,-1);
        seats[seat].client=nullptr;seats[seat].lost=GetTickCount64();
        for(auto& s:seats)if(s.client)frame(*s.client,2,std::string("L")+char(seat));
        say("Relay: seat "+std::to_string(seat)+" is lost");
    }
    /** Whether a connection may send this too. Everything counts, so that nobody keeps the thread busy with nothing. */
    bool allowed(Client& c,size_t size){
        const auto now=GetTickCount64();
        const auto passed=double(now-c.filled);
        c.allowance=std::min(400.,c.allowance+passed*.1);
        c.bytes=std::min(double(2u<<20),c.bytes+passed*100);
        c.filled=now;
        c.allowance-=1;c.bytes-=double(size);
        if(c.allowance>=0&&c.bytes>=0)return true;
        say("Relay: seat "+std::to_string(c.seat)+" sends too much");
        c.ends=true;
        return false;
    }
    /** A message has arrived. */
    void message(Client& c,int kind,const std::string& data){
        if(kind==1){if(data=="ping")frame(c,1,"pong");return;}
        if(kind!=2||data.empty())return;
        const std::string head=std::string("M")+char(c.seat);
        if(data[0]=='A')others(c,head+data.substr(1));
        else if(data[0]=='T'&&data.size()>1&&unsigned(data[1])<unsigned(kSeats)){
            if(auto* to=seats[size_t(data[1])].client)frame(*to,2,head+data.substr(2));
        }else if(data[0]=='X'){
            const int seat=std::exchange(c.seat,-1);
            c.ends=true;
            if(seat>=0)free(seat);
        }
    }
    /** Takes frames apart. False when they make no sense. */
    bool take(Client& c){
        while(!c.ends){
            if(!c.open){
                const auto end=c.in.find("\r\n\r\n");
                if(end==c.in.npos)return c.in.size()<8192;
                const auto all=c.in.substr(0,end+2);
                c.in.erase(0,end+4);
                greet(c,all);
                continue;
            }
            if(c.in.size()<2)return true;
            const auto at=[&](size_t i){return unsigned(static_cast<unsigned char>(c.in[i]));};
            const bool last=at(0)&0x80;
            const int kind=int(at(0)&15);
            size_t size=at(1)&127,head=2;
            if(!(at(1)&0x80)||(at(0)&0x70))return false;               // a player's frames are masked
            if(size==127)return false;
            if(size==126){if(c.in.size()<4)return true;size=at(2)<<8|at(3);head=4;}
            if(size>size_t(kMessageMost)+2)return false;
            if(c.in.size()<head+4+size)return true;
            std::string data=c.in.substr(head+4,size);
            for(size_t i=0;i<size;++i)data[i]=char(data[i]^c.in[head+(i&3)]);
            c.in.erase(0,head+4+size);
            if(!allowed(c,head+4+size))return true;
            if(kind==8){c.ends=true;frame(c,8,"");return true;}
            if(kind>7&&(!last||size>125))return false;
            if(kind==9){frame(c,10,data);continue;}
            if(kind==10)continue;
            if(kind)c.whole=kind;
            if(!last||!kind){
                c.part+=data;
                if(c.part.size()>size_t(kMessageMost)+2)return false;
                if(!last)continue;
                data.swap(c.part);c.part.clear();
            }
            message(c,c.whole,data);
        }
        return true;
    }
    /** The thread. */
    void run(){
        std::vector<WSAPOLLFD> all;
        std::vector<char> buffer(65536);
        while(!quit){
            all.clear();
            all.push_back({door,POLLRDNORM,0});
            if(ear!=INVALID_SOCKET)all.push_back({ear,POLLRDNORM,0});
            const size_t first=all.size();
            for(auto& c:clients)all.push_back({c->s,SHORT(POLLRDNORM|(c->out.empty()?0:POLLWRNORM)),0});
            WSAPoll(all.data(),ULONG(all.size()),100);
            const auto now=GetTickCount64();
            for(size_t i=0;i+first<all.size();++i){
                auto& c=*clients[i];
                const auto what=all[i+first].revents;
                bool good=true;
                if(what&(POLLRDNORM|POLLHUP|POLLERR)){
                    const int got=recv(c.s,buffer.data(),int(buffer.size()),0);
                    if(got>0&&c.ends){}                // he is on his way out: nobody reads what he still says, and it does not keep him here
                    else if(got>0){c.heard=now;c.in.append(buffer.data(),size_t(got));good=take(c);}
                    else good=got<0&&WSAGetLastError()==WSAEWOULDBLOCK;
                }
                if(good&&!c.ends&&(now-c.heard>kSilent||(!c.open&&now-c.came>kGreeting)))good=false;
                if(!good){c.out.clear();c.ends=true;}
            }
            for(int n=0;n<kSeats;++n)if(!seats[n].key.empty()&&!seats[n].client&&now-seats[n].lost>kSeatKept)free(n);
            for(auto& c:clients){
                if(c->ends)lost(*c);
                if(c->out.empty())continue;
                const int sent=::send(c->s,c->out.data(),int(std::min<size_t>(c->out.size(),1u<<20)),0);
                if(sent>0)c->out.erase(0,size_t(sent));
                else if(WSAGetLastError()!=WSAEWOULDBLOCK){c->out.clear();c->ends=true;lost(*c);}
            }
            std::erase_if(clients,[&](auto& c){
                if(!c->ends||(!c->out.empty()&&now-c->heard<2000))return false;
                closesocket(c->s);
                return true;
            });
            if(all[0].revents&POLLRDNORM)if(const SOCKET s=accept(door,nullptr,nullptr);s!=INVALID_SOCKET){
                // Whoever only connects and says nothing, as those do who search the internet for open doors, must not keep friends out:
                // the oldest of them makes room for a new one.
                Client* oldest=nullptr;
                int silent=0;
                for(auto& c:clients)if(!c->open){++silent;if(!oldest||c->came<oldest->came)oldest=c.get();}
                if(silent>=kStrangers){
                    closesocket(oldest->s);
                    std::erase_if(clients,[&](auto& c){return c.get()==oldest;});
                }
                neverWait(s);
                const int on=1;
                setsockopt(s,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&on),sizeof on);
                clients.push_back(std::make_unique<Client>());
                clients.back()->s=s;
            }
            if(ear!=INVALID_SOCKET&&all[1].revents&POLLRDNORM){
                sockaddr_in from{};
                int size=sizeof from;
                const int got=recvfrom(ear,buffer.data(),200,0,reinterpret_cast<sockaddr*>(&from),&size);
                if(got>0&&std::string(buffer.data(),size_t(got))=="GC4MAX-LINK? 1 "+code){
                    const auto answer="GC4MAX-LINK! 1 "+code+" "+std::to_string(port);
                    sendto(ear,answer.data(),int(answer.size()),0,reinterpret_cast<const sockaddr*>(&from),size);
                }
            }
        }
        for(auto& c:clients)closesocket(c->s);
        clients.clear();
        closesocket(door);
        if(ear!=INVALID_SOCKET)closesocket(ear);
    }
};
Relay::Relay()=default;
Relay::~Relay(){
    if(!room)return;
    room->quit=true;
    if(room->thread.joinable())room->thread.join();                    // a tenth of a second at most
}
namespace {
/** Opens a door for connections. A port of 0 lets Windows choose one. */
SOCKET openDoor(bool here,bool internet,int& port){
    // For the internet one that takes both kinds of addresses.
    const SOCKET s=socket(internet?AF_INET6:AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(s==INVALID_SOCKET)return s;
    const int on=1;
    const DWORD off=0;
    setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&on),sizeof on); // no other program may take the port over
    sockaddr_storage at{};
    int size;
    if(internet){
        auto& six=reinterpret_cast<sockaddr_in6&>(at);
        six.sin6_family=AF_INET6;six.sin6_port=htons(u_short(port));
        // Only this computer, but with an address of the other kind, because the player's own game uses that.
        if(here)InetPtonA(AF_INET6,"::ffff:127.0.0.1",&six.sin6_addr);
        setsockopt(s,IPPROTO_IPV6,IPV6_V6ONLY,reinterpret_cast<const char*>(&off),sizeof off);
        size=sizeof six;
    }else{
        auto& four=reinterpret_cast<sockaddr_in&>(at);
        four.sin_family=AF_INET;four.sin_port=htons(u_short(port));
        four.sin_addr.s_addr=htonl(here?INADDR_LOOPBACK:INADDR_ANY);
        size=sizeof four;
    }
    if(bind(s,reinterpret_cast<const sockaddr*>(&at),size)||listen(s,16)||getsockname(s,reinterpret_cast<sockaddr*>(&at),&size)){closesocket(s);return INVALID_SOCKET;}
    port=ntohs(internet?reinterpret_cast<sockaddr_in6&>(at).sin6_port:reinterpret_cast<sockaddr_in&>(at).sin_port);
    neverWait(s);
    return s;
}
}
bool Relay::openInternet(const std::string& code,const std::string& host,bool here,int port){
    WSADATA d;
    if(WSAStartup(MAKEWORD(2,2),&d))return false;
    auto r=std::make_shared<Room>();
    r->code=code;
    r->seats[0].key=host;r->seats[0].lost=GetTickCount64();
    // The next ports too, for a second game on this computer.
    for(int n=0;n<4&&r->door==INVALID_SOCKET;++n){r->port=port+n;r->door=openDoor(here,true,r->port);}
    for(int n=0;n<4&&r->door==INVALID_SOCKET;++n){r->port=port+n;r->door=openDoor(here,false,r->port);} // Windows without IPv6
    if(r->door==INVALID_SOCKET)return false;
    room=r;
    r->thread=std::thread([r]{r->run();});
    return true;
}
bool Relay::open(const std::string& code,const std::string& host,bool here,int look){
    WSADATA d;
    if(WSAStartup(MAKEWORD(2,2),&d))return false;
    auto r=std::make_shared<Room>();
    r->code=code;
    r->seats[0].key=host;r->seats[0].lost=GetTickCount64();             // his own game connects in a moment
    r->door=openDoor(here,false,r->port);
    if(r->door==INVALID_SOCKET)return false;
    sockaddr_in at{};
    at.sin_family=AF_INET;
    at.sin_addr.s_addr=htonl(here?INADDR_LOOPBACK:INADDR_ANY);
    r->ear=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(r->ear!=INVALID_SOCKET){
        const int on=1;                                                // two games on one computer can both listen
        setsockopt(r->ear,SOL_SOCKET,SO_REUSEADDR,reinterpret_cast<const char*>(&on),sizeof on);
        at.sin_port=htons(u_short(look));
        if(bind(r->ear,reinterpret_cast<const sockaddr*>(&at),sizeof at)){
            closesocket(r->ear);r->ear=INVALID_SOCKET;
        }else neverWait(r->ear);
    }
    if(r->ear==INVALID_SOCKET){closesocket(r->door);return false;}     // nobody could find the room
    room=r;
    r->thread=std::thread([r]{r->run();});
    return true;
}
int Relay::port()const{return room?room->port:0;}
std::vector<std::string> Relay::notes(){
    if(!room)return {};
    const std::lock_guard hold(room->lock);
    return std::exchange(room->lines,{});
}
}
