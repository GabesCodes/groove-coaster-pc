/** @file
 * Reads the ZIP of a release and the answers of GitHub. Both come from outside, so nothing in them is trusted. */
#pragma once
namespace launch {
/** Thrown with a sentence for the player when something from outside is not as it should be. */
struct Broken {
    std::wstring why;                  ///< What the player is told.
};
/** A value of JSON. Numbers, `true`, `false` and `null` stay as they are written. */
struct Json {
    std::string value;                 ///< Text of a string or of a plain value.
    std::map<std::string,Json> fields; ///< Members of an object.
    std::vector<Json> items;           ///< Items of a list.
    /** Gets a member.
     * @param key  Its name.
     * @return The member, or an empty value. */
    const Json& operator[](const std::string& key) const {
        static const Json none;
        const auto at=fields.find(key);
        return at==fields.end()?none:at->second;
    }
};
/** Reads JSON. */
class JsonReader {
    const std::string& s;              ///< The text.
    size_t at=0;                       ///< Next character.
    /** Stops, because the text is not JSON. */
    [[noreturn]] static void fail(){throw Broken{L"GitHub sent an answer that the launcher does not understand."};}
    /** Passes over white space.
     * @return The next character. */
    char next(){
        while(at<s.size()&&std::strchr(" \t\r\n",s[at])&&s[at])++at;
        if(at>=s.size())fail();
        return s[at];
    }
    /** Reads four hexadecimal digits.
     * @return Their value. */
    unsigned four(){
        unsigned n=0;
        if(at+4>s.size())fail();
        const auto r=std::from_chars(s.data()+at,s.data()+at+4,n,16);
        if(r.ec!=std::errc{}||r.ptr!=s.data()+at+4)fail();
        at+=4;return n;
    }
    /** Reads a string.
     * @return Its text in UTF-8. */
    std::string string(){
        std::string out;
        if(next()!='"')fail();
        for(++at;;){
            if(at>=s.size())fail();
            const char c=s[at++];
            if(c=='"')return out;
            if(c!='\\'){out+=c;continue;}
            if(at>=s.size())fail();
            const char e=s[at++];
            if(e=='u'){
                std::wstring w(1,wchar_t(four()));
                if(w[0]>=0xd800&&w[0]<0xdc00&&s.compare(at,2,"\\u")==0){at+=2;w+=wchar_t(four());}
                out+=utf8(w);
            }else if(const char* p=std::strchr("n\nt\tr\rb\bf\f",e);p&&std::strchr("ntrbf",e))out+=p[1];
            else out+=e;
        }
    }
public:
    /** Begins at the start of a text.
     * @param source  The text. It has to stay as long as the reader. */
    explicit JsonReader(const std::string& source):s(source){}
    /** Reads one value with everything in it.
     * @param depth  How many values are around it.
     * @return The value. */
    Json read(int depth=0){
        Json out;
        if(depth>40)fail();
        const char c=next();
        if(c=='"'){out.value=string();return out;}
        if(c=='{'||c=='['){
            const char end=c=='{'?'}':']';
            ++at;
            if(next()==end){++at;return out;}
            for(;;){
                if(c=='{'){
                    next();
                    auto key=string();
                    if(next()!=':')fail();
                    ++at;
                    out.fields[key]=read(depth+1);
                }else out.items.push_back(read(depth+1));
                const char d=next();
                ++at;
                if(d==end)return out;
                if(d!=',')fail();
            }
        }
        const auto end=std::min(s.find_first_of(",]} \t\r\n",at),s.size());
        out.value=s.substr(at,end-at);
        if(out.value.empty())fail();
        at=end;return out;
    }
};
/** Unpacks "deflate", the usual way of a ZIP, as RFC 1951 describes it. */
class Inflater {
    const unsigned char* in;           ///< The packed bytes.
    size_t size,                       ///< How many there are.
        at=0;                          ///< The next one.
    unsigned bits=0;                   ///< Bits that were taken from the bytes and not used yet.
    int count=0;                       ///< How many those are.
    size_t most;                       ///< Size of the unpacked file. More than that is a fault.
    std::string out;                   ///< What was unpacked so far.
    /** Codes of one table, in the canonical order. */
    struct Codes {
        unsigned short counts[16]{},   ///< How many codes have each length.
            symbols[288]{};            ///< The symbols in the order of their codes.
        /** Makes the table.
         * @param lengths  Length of the code of each symbol, 0 for none.
         * @param n        How many symbols there are. */
        Codes(const unsigned char* lengths,int n){
            unsigned short first[16]{};
            for(int i=0;i<n;++i)++counts[lengths[i]];
            counts[0]=0;
            int left=1;
            for(int i=1;i<16;++i){left=left*2-counts[i];if(left<0)fail();}
            for(int i=1;i<15;++i)first[i+1]=static_cast<unsigned short>(first[i]+counts[i]);
            for(int i=0;i<n;++i)if(lengths[i])symbols[first[lengths[i]]++]=static_cast<unsigned short>(i);
        }
    };
    /** Stops, because the file is damaged. */
    [[noreturn]] static void fail(){throw Broken{L"The downloaded file is damaged."};}
    /** Takes bits.
     * @param n  How many, up to 16.
     * @return Their value, the first one lowest. */
    unsigned take(int n){
        while(count<n){
            if(at>=size)fail();
            bits|=unsigned(in[at++])<<count;count+=8;
        }
        const unsigned v=bits&((1u<<n)-1);
        bits>>=n;count-=n;return v;
    }
    /** Takes one symbol.
     * @param codes  The table.
     * @return The symbol. */
    int symbol(const Codes& codes){
        int code=0,first=0,index=0;
        for(int i=1;i<16;++i){
            code|=int(take(1));
            const int n=codes.counts[i];
            if(code-n<first)return codes.symbols[index+code-first];
            index+=n;first=(first+n)<<1;code<<=1;
        }
        fail();
    }
    /** Adds a byte.
     * @param c  The byte. */
    void put(char c){if(out.size()>=most)fail();out+=c;}
    /** Unpacks one block with codes.
     * @param letters    Table of bytes and lengths.
     * @param distances  Table of distances. */
    void block(const Codes& letters,const Codes& distances){
        static constexpr unsigned short base[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},
            reach[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static constexpr unsigned char more[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},
            further[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        for(;;){
            int s=symbol(letters);
            if(s<256){put(char(s));continue;}
            if(s==256)return;
            if((s-=257)>=29)fail();
            const int length=base[s]+int(take(more[s]));
            const int d=symbol(distances);
            if(d>=30)fail();
            const size_t back=reach[d]+take(further[d]);
            if(back>out.size())fail();
            for(int i=0;i<length;++i)put(out[out.size()-back]);
        }
    }
public:
    /** Begins with a packed file.
     * @param data      The packed bytes.
     * @param packed    How many there are.
     * @param unpacked  How many the file has. */
    Inflater(const char* data,size_t packed,size_t unpacked)
        :in(reinterpret_cast<const unsigned char*>(data)),size(packed),most(unpacked){}
    /** Unpacks everything.
     * @return The file. */
    std::string run(){
        out.reserve(most);
        for(bool last=false;!last;){
            last=take(1)!=0;
            const unsigned kind=take(2);
            if(kind==0){
                bits=0;count=0;
                if(at+4>size)fail();
                const unsigned n=in[at]|in[at+1]<<8,check=in[at+2]|in[at+3]<<8;
                at+=4;
                if((n^check)!=0xffff||at+n>size)fail();
                for(unsigned i=0;i<n;++i)put(char(in[at++]));
            }else if(kind==1){
                unsigned char l[320];
                for(int i=0;i<288;++i)l[i]=i<144?8:i<256?9:i<280?7:8;
                for(int i=288;i<320;++i)l[i]=5;
                block(Codes(l,288),Codes(l+288,30));
            }else if(kind==2){
                static constexpr unsigned char order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                const int letters=int(take(5))+257,distances=int(take(5))+1,n=int(take(4))+4;
                if(letters>286||distances>30)fail();
                unsigned char l[320]{};
                for(int i=0;i<n;++i)l[order[i]]=static_cast<unsigned char>(take(3));
                const Codes lengths(l,19);
                std::fill(std::begin(l),std::end(l),static_cast<unsigned char>(0));
                for(int i=0;i<letters+distances;){
                    const int s=symbol(lengths);
                    if(s<16){l[i++]=static_cast<unsigned char>(s);continue;}
                    if(s==16&&!i)fail();
                    const unsigned char v=s==16?l[i-1]:static_cast<unsigned char>(0);
                    int again=s==16?3+int(take(2)):s==17?3+int(take(3)):11+int(take(7));
                    if(i+again>letters+distances)fail();
                    while(again--)l[i++]=v;
                }
                if(!l[256])fail();
                block(Codes(l,letters),Codes(l+letters,distances));
            }else fail();
        }
        if(out.size()!=most)fail();
        return std::move(out);
    }
};
/** Whether a name from a ZIP may become a file below the game's folder. Only plain names, with `/` between them.
 * @param s  The name without the folder of the package.
 * @return False for everything that could end anywhere else. */
bool plainName(const std::string& s){
    if(s.empty()||s.size()>150||s.front()=='/'||s.back()=='/')return false;
    for(unsigned char c:s)if(c<32||c>126||std::strchr("\\:*?\"<>|",c))return false;
    std::string part;
    for(size_t i=0;i<=s.size();++i){
        if(i<s.size()&&s[i]!='/'){part+=s[i];continue;}
        if(part.empty()||part.front()==' '||part.back()=='.'||part.back()==' ')return false;
        part.clear();
    }
    return true;
}
/** Unpacks the ZIP of a build.
 * @param zip  The whole file.
 * @return Its files by name, without the folder that is around all of them. */
std::map<std::string,std::string> unpack(const std::string& zip){
    const auto fail=[]{throw Broken{L"The downloaded file is damaged."};};
    const auto number=[&](size_t at,int n){
        size_t v=0;
        if(at>zip.size()||zip.size()-at<size_t(n))fail();
        for(int i=n;i--;)v=v<<8|static_cast<unsigned char>(zip[at+size_t(i)]);
        return v;
    };
    const auto end=zip.rfind("PK\5\6");
    if(end==zip.npos)fail();
    const size_t entries=number(end+10,2);
    size_t at=number(end+16,4),all=0;
    std::map<std::string,std::string> out;
    if(!entries||entries>200)fail();
    for(size_t i=0;i<entries;++i){
        if(number(at,4)!=0x02014b50)fail();
        const size_t way=number(at+10,2),check=number(at+16,4),packed=number(at+20,4),size=number(at+24,4),
            length=number(at+28,2),local=number(at+42,4),flags=number(at+8,2);
        if(at+46+length>zip.size()||flags&1||(way!=0&&way!=8)||size>100u<<20||(all+=size)>200u<<20)fail();
        auto file=zip.substr(at+46,length);
        at+=46+length+number(at+30,2)+number(at+32,2);
        if(file.ends_with('/'))continue;
        const auto slash=file.find('/');
        if(slash==file.npos)fail();
        file.erase(0,slash+1);
        if(!plainName(file)||number(local,4)!=0x04034b50)fail();
        const size_t data=local+30+number(local+26,2)+number(local+28,2);
        if(data>zip.size()||packed>zip.size()-data||(!way&&packed!=size))fail();
        auto bytes=way?Inflater(zip.data()+data,packed,size).run():zip.substr(data,size);
        unsigned crc=~0u;
        for(unsigned char c:bytes){crc^=c;for(int b=8;b--;)crc=crc>>1^(crc&1?0xedb88320u:0u);}
        if(size_t(~crc)!=check||!out.emplace(file,std::move(bytes)).second)fail();
    }
    return out;
}
}
