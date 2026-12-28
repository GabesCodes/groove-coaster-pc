/**
 * @file
 * Uses `port/pc/seal.cpp` and `port/pc/router.cpp` for `test_seal.py`. Reads orders from its input, a line each, and answers with a line
 * each. Bytes are hexadecimal, `-` stands for none.
 */
#include "../../port/pc/seal.hpp"
#include "../../port/pc/router.hpp"
#include <chrono>
#include <iostream>
#include <random>
#include <sstream>
#include <thread>
namespace {
/** Bytes from their digits. */
std::string bytes(const std::string& hex){
    std::string out;
    if(hex!="-")for(size_t i=0;i+1<hex.size();i+=2)out+=char(std::stoi(hex.substr(i,2),nullptr,16));
    return out;
}
/** Digits of some bytes. */
template<class T> std::string digits(const T& all){
    std::string out;
    for(const auto c:all){out+="0123456789abcdef"[(unsigned char)(c)>>4];out+="0123456789abcdef"[(unsigned char)(c)&15];}
    return out.empty()?"-":out;
}
/** A message from its digits. */
pc::Seal::Bytes message(const std::string& hex){const auto b=bytes(hex);return {b.begin(),b.end()};}
/** Sealed messages and invitations with changes. None may open. */
int damage(int rounds){
    std::mt19937 dice(471);
    int faults=0;
    const auto secret=pc::randomBytes(pc::kSecretSize);
    for(int n=0;n<rounds;++n){
        pc::Seal a,b;
        a.begin(secret);b.begin(secret);
        const pc::Seal::Bytes plain(dice()%80,std::uint8_t(dice()));
        const int from=int(dice()%4),to=dice()%2?-1:int(dice()%4);
        const auto good=a.close(from,to,plain);
        pc::Seal::Bytes out;
        auto bad=good;
        switch(dice()%4){
        case 0:bad[dice()%bad.size()]^=std::uint8_t(1<<dice()%8);break;
        case 1:bad.resize(dice()%bad.size());break;
        case 2:bad.push_back(std::uint8_t(dice()));break;
        default:for(auto& c:bad)c=std::uint8_t(dice());
        }
        const int me=to<0?(from+1)&3:to;
        if(b.open(from,me,bad,out)){++faults;}
        faults+=b.open(from^1,me,good,out);                            // from another seat
        if(to>=0)faults+=b.open(from,me^1,good,out);                   // for another seat
        faults+=!b.open(from,me,good,out)||out!=plain;                 // and what was tried before does not harm the real one
        faults+=b.open(from,me,good,out);                              // twice
        pc::Invitation v{secret,{{"203.0.113.5",47147},{"192.168.1.20",47147},{"2001:db8::7",4000},{"my-home.example",50000}}};
        v.places.resize(1+dice()%4);
        auto text=pc::writeInvitation(v);
        const auto back=pc::readInvitation("Join me: "+text+" !");
        if(back.secret!=v.secret||back.places!=v.places){++faults;}
        const size_t at=6+dice()%(text.size()-6);
        const char other=pc::kSealLetters[dice()%32];
        if(text[at]!=other){text[at]=other;const auto w=pc::readInvitation(text);if(!w.secret.empty()&&(w.secret!=v.secret||w.places!=v.places)){++faults;}}
        std::string noise="GC4MAX";
        for(size_t k=dice()%300;k-->0;)noise+=char(dice()%5?pc::kSealLetters[dice()%32]:dice());
        if(!pc::readInvitation(noise).secret.empty()){++faults;}
    }
    return faults;
}
}
/** Answers until the input ends. */
int main(){
    std::string line;
    pc::Seal seal;
    pc::Router router;
    while(std::getline(std::cin,line)){
        std::istringstream in(line);
        std::string what,a,b;
        in>>what;
        if(what=="begin"){in>>a;seal.begin(bytes(a));std::cout<<(seal.on()?seal.room():"off");}
        else if(what=="close"){int from,to;in>>from>>to>>a;std::cout<<digits(seal.close(from,to,message(a)));}
        else if(what=="open"){
            int from,me;
            in>>from>>me>>a;
            pc::Seal::Bytes plain;
            std::cout<<(seal.open(from,me,message(a),plain)?digits(plain):"no");
        }else if(what=="write"){
            pc::Invitation v;
            in>>a;v.secret=bytes(a);
            int port;
            while(in>>a>>port)v.places.push_back({a,port});
            std::cout<<pc::writeInvitation(v);
        }else if(what=="read"){
            const auto v=pc::readInvitation(line.substr(5));
            std::cout<<(v.secret.empty()?"none":digits(v.secret));
            for(auto& p:v.places)std::cout<<' '<<p.host<<' '<<p.port;
        }else if(what=="public"){in>>a;std::cout<<pc::isPublic(a);}
        else if(what=="damage"){int n;in>>n;std::cout<<damage(n);}
        else if(what=="router"){int port;in>>port>>a;router.open(port,a);std::cout<<"asks";}
        else if(what=="state"){
            for(int n=0;n<200&&router.state()==pc::ROUTER_ASKS;++n)std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::cout<<int(router.state())<<' '<<(router.address().empty()?"-":router.address())<<' '<<router.port();
        }else if(what=="shut"){router.close();std::cout<<"closed";}
        else if(what=="home"){std::cout<<pc::homeAddresses().size()<<(pc::ownSix().empty()?" no":" yes");}
        std::cout<<std::endl;
    }
}
