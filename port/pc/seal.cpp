/**
 * @file
 * Encryption and invitations, see `seal.hpp`. Uses the encryption that Windows has.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include "seal.hpp"
#include <algorithm>
#include <cstring>

namespace pc {
namespace {
constexpr char kHead[]="GC4MAX";   ///< Beginning of an invitation, and part of what GCM proves.
constexpr size_t kSum=4,          ///< Bytes at the end of an invitation that show damage.
    kSalt=16,         ///< Bytes of a salt.
    kProof=16,                     ///< Bytes of GCM's proof.
    kFront=kSalt+8+1;              ///< Bytes in front of the encrypted message.
constexpr size_t kPlacesMost=8,    ///< Addresses in an invitation.
    kSalts=256;                    ///< Salts that are remembered. A player has one for each room that he enters.
/** HMAC-SHA256. Empty when it fails. */
std::string mac(const std::string& key,const std::string& data){
    std::string out(32,0);
    if(BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE,PUCHAR(key.data()),ULONG(key.size()),PUCHAR(data.data()),ULONG(data.size()),PUCHAR(out.data()),32)<0)return {};
    return out;
}
/** The first #kSum bytes of SHA-256. */
std::string sum(const std::string& data){
    std::string out(32,0);
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,PUCHAR(data.data()),ULONG(data.size()),PUCHAR(out.data()),32)<0)return {};
    return out.substr(0,kSum);
}
/** Encrypts or decrypts. The proof is written or compared. */
bool gcm(bool encrypts,const std::string& key,std::uint64_t number,const std::string& also,const std::uint8_t* in,size_t size,std::uint8_t* out,std::uint8_t* proof){
    BCRYPT_KEY_HANDLE h=nullptr;
    if(key.size()!=32||BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE,&h,nullptr,0,PUCHAR(key.data()),32,0)<0)return false;
    UCHAR nonce[12]{};
    for(int i=0;i<8;++i)nonce[4+i]=UCHAR(number>>(56-8*i));
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce=nonce;info.cbNonce=sizeof nonce;
    info.pbAuthData=PUCHAR(also.data());info.cbAuthData=ULONG(also.size());
    info.pbTag=proof;info.cbTag=ULONG(kProof);
    ULONG done=0;
    // Without a buffer for the result Windows only tells its size, and says that all is well without looking at the proof.
    UCHAR nothing=0;
    if(!size){in=&nothing;out=&nothing;}
    const auto result=encrypts?BCryptEncrypt(h,PUCHAR(in),ULONG(size),&info,nullptr,0,out,ULONG(size),&done,0):
        BCryptDecrypt(h,PUCHAR(in),ULONG(size),&info,nullptr,0,out,ULONG(size),&done,0);
    BCryptDestroyKey(h);
    return result>=0&&done==size;
}
/** What is proven beside the message. */
std::string around(int from,int to){return std::string(kHead)+char(from)+char(to);}
}
std::string randomBytes(size_t size){
    std::string out(size,0);
    // Without random numbers nothing here is secret, so there is nothing to go on with.
    if(BCryptGenRandom(nullptr,PUCHAR(out.data()),ULONG(size),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)abort();
    return out;
}
void Seal::begin(const std::string& secret){
    key.clear();name.clear();seen.clear();salt.clear();count=0;
    if(secret.size()!=kSecretSize)return;
    key=mac(secret,"GC4MAX seal 1");
    salt=randomBytes(kSalt);
    const auto id=mac(secret,"GC4MAX room 1").substr(0,16);
    for(const unsigned char c:id){name+="0123456789abcdef"[c>>4];name+="0123456789abcdef"[c&15];}
}
Seal::Bytes Seal::close(int from,int to,const Bytes& plain){
    const int who=to<0?255:to;
    Bytes out(kFront+plain.size()+kProof);
    memcpy(out.data(),salt.data(),kSalt);
    ++count;
    for(int i=0;i<8;++i)out[kSalt+size_t(i)]=std::uint8_t(count>>(56-8*i));
    out[kFront-1]=std::uint8_t(who);
    if(!gcm(true,mac(key,salt),count,around(from,who),plain.data(),plain.size(),out.data()+kFront,out.data()+kFront+plain.size()))return {};
    return out;
}
bool Seal::open(int from,int me,const Bytes& sealed,Bytes& plain){
    if(sealed.size()<kFront+kProof)return false;
    const std::string his(sealed.begin(),sealed.begin()+kSalt);
    std::uint64_t number=0;
    for(size_t i=0;i<8;++i)number=number<<8|sealed[kSalt+i];
    const int who=sealed[kFront-1];
    if((who!=255&&who!=me)||his==salt)return false;
    const auto known=seen.find(his);
    if(known==seen.end()?!number||seen.size()>=kSalts:number<=known->second)return false;
    const size_t size=sealed.size()-kFront-kProof;
    plain.resize(size);
    std::uint8_t proof[kProof];
    memcpy(proof,sealed.data()+kFront+size,kProof);
    if(!gcm(false,mac(key,his),number,around(from,who),sealed.data()+kFront,size,plain.data(),proof)){plain.clear();return false;}
    seen[his]=number;              // only now: nobody else can move it
    return true;
}
std::string writeInvitation(const Invitation& v){
    std::string all=char(1)+v.secret;
    std::string list;
    int many=0;
    for(const auto& p:v.places){
        if(many==int(kPlacesMost))break;
        IN_ADDR four;
        IN6_ADDR six;
        if(InetPtonA(AF_INET,p.host.c_str(),&four)==1)list+=char(4)+std::string(reinterpret_cast<const char*>(&four),4);
        else if(InetPtonA(AF_INET6,p.host.c_str(),&six)==1)list+=char(6)+std::string(reinterpret_cast<const char*>(&six),16);
        else if(!p.host.empty()&&p.host.size()<=100)list+=char(128+p.host.size())+p.host;
        else continue;
        list+=char(p.port>>8);list+=char(p.port&255);
        ++many;
    }
    all+=char(many)+list;
    all+=sum(all);
    std::string out=kHead;
    unsigned bits=0;
    int there=0;
    for(const unsigned char c:all){
        bits=bits<<8|c;there+=8;
        while(there>=5){there-=5;out+=kSealLetters[bits>>there&31];}
    }
    if(there)out+=kSealLetters[bits<<(5-there)&31];
    return out;
}
Invitation readInvitation(const std::string& text){
    std::string up=text;
    for(auto& c:up)if(c>='a'&&c<='z')c=char(c-32);
    // The word may also stand in a sentence before the invitation itself.
    for(size_t at=up.find(kHead);at!=up.npos;at=up.find(kHead,at+1)){
        std::string all;
        unsigned bits=0;
        int there=0;
        for(size_t i=at+strlen(kHead);i<up.size()&&all.size()<1200;++i){
            const char* place=up[i]?strchr(kSealLetters,up[i]):nullptr;
            if(!place)break;
            bits=bits<<5|unsigned(place-kSealLetters);there+=5;
            if(there>=8){there-=8;all+=char(bits>>there&255);}
        }
        if(all.size()<1+kSecretSize+1+kSum||all[0]!=1)continue;
        const auto body=all.substr(0,all.size()-kSum);
        if(sum(body)!=all.substr(body.size()))continue;
        Invitation v;
        size_t i=1+kSecretSize;
        bool good=true;
        const int many=static_cast<unsigned char>(body[i++]);
        for(int n=0;n<many&&good;++n){
            const int kind=i<body.size()?static_cast<unsigned char>(body[i++]):0;
            const size_t size=kind==4?4:kind==6?16:kind>128&&kind<=228?size_t(kind-128):0;
            good=size&&i+size+2<=body.size();
            if(!good)break;
            Address a;
            char name[64]{};
            if(kind>128)a.host=body.substr(i,size);
            else{InetNtopA(kind==4?AF_INET:AF_INET6,body.data()+i,name,sizeof name);a.host=name;}
            // Only what names are made of. It goes into a request.
            good=std::all_of(a.host.begin(),a.host.end(),[](char c){return isalnum(static_cast<unsigned char>(c))||c=='.'||c=='-'||c==':';});
            a.port=static_cast<unsigned char>(body[i+size])<<8|static_cast<unsigned char>(body[i+size+1]);
            good=good&&a.port;
            i+=size+2;
            v.places.push_back(std::move(a));
        }
        if(!good||i!=body.size()||many>int(kPlacesMost)||v.places.empty())continue;
        v.secret=body.substr(1,kSecretSize);
        return v;
    }
    return {};
}
}
