/**
 * @file
 * Letters for texts in a stage. The game has no alphabet among its models, so each letter is made of a few strokes, and each stroke is a stretched square.
 */
#pragma once
#include <map>
#include <string>
#include <vector>
namespace editor {
/** A stroke in a field that is 4 wide and 6 high, from the lower left. */
struct Stroke {double x0,y0,x1,y1;};
/** The strokes of a letter. Small letters are the same as large ones. Nothing for one that is not known. */
inline const std::vector<Stroke>& strokesOf(char32_t c){
    // four digits for each stroke: where it begins, and where it ends
    static const std::map<char32_t,const char*> shapes{
        {U'A',"0026 2640 1232"},{U'B',"0006 0636 3645 4533 0333 3342 4230 3000"},{U'C',"4535 3616 1605 0501 0110 1030 3041"},{U'D',"0006 0626 2644 4442 4220 2000"},{U'E',"4606 0600 0040 0333"},{U'F',"4606 0600 0333"},{U'G',"4636 3616 1604 0402 0210 1040 4043 4323"},
        {U'H',"0006 4046 0343"},{U'I',"2026 1636 1030"},{U'J',"4641 4130 3010 1001"},{U'K',"0006 4603 0340"},{U'L',"0600 0040"},{U'M',"0006 0623 2346 4640"},{U'N',"0006 0640 4046"},{U'O',"1636 3645 4541 4130 3010 1001 0105 0516"},{U'P',"0006 0636 3645 4544 4433 3303"},
        {U'Q',"1636 3645 4541 4130 3010 1001 0105 0516 2240"},{U'R',"0006 0636 3645 4544 4433 3303 2340"},{U'S',"4536 3616 1605 0504 0413 1333 3342 4241 4130 3010 1001"},{U'T',"0646 2026"},{U'U',"0601 0110 1030 3041 4146"},{U'V',"0620 2046"},{U'W',"0610 1023 2330 3046"},{U'X',"0046 0640"},{U'Y',"0623 2346 2320"},{U'Z',"0646 4600 0040"},
        {U'0',"1636 3645 4541 4130 3010 1001 0105 0516 1135"},{U'1',"0426 2620 1030"},{U'2',"0516 1636 3645 4544 4400 0040"},{U'3',"0646 4623 2333 3342 4230 3010 1001"},{U'4',"3036 3602 0242"},{U'5',"4606 0603 0333 3342 4230 3000"},{U'6',"4616 1604 0401 0110 1030 3041 4142 4233 3303"},{U'7',"0646 4610"},
        {U'8',"1636 3645 4544 4433 3313 1304 0405 0516 3342 4241 4130 3010 1001 0102 0213"},{U'9',"0030 3042 4245 4536 3616 1605 0504 0413 1343"},{U'!',"2622 2120"},{U'?',"0516 1636 3645 4544 4422 2120"},{U'.',"2120"},{U',',"2110"},{U'-',"1333"},{U'+',"1333 2224"},{U'\'',"2624"},{U':',"2524 2221"},{U'/',"0046"},{U'&',"4015 1526 2635 3502 0210 1020 2042"},{U'=',"0444 0242"},
        {U'\x30B4',"0535 3530 0030 4646 4545"},{U'\x30AA',"0444 2620 2401"},{U'\x30E9',"0636 0444 4441 4110"},{U'\x30E0',"2602 0241 3342"},{U'\x30C0',"1602 0535 3510 1432 4645"},{U'\x30C9',"1610 1432 3645 4655"},{U'\x30BF',"1602 0535 3510 1432"},{U'\x30A2',"0646 4623 2510"},{U'\x30FC',"0343"},{U'\x30C3',"0413 2423 4410"},
        {U'\x30B8',"0516 0314 1042 4645"},{U'\x30E7',"0434 3430 0232 0030"}};
    static const std::map<char32_t,std::vector<Stroke>> all=[]{
        std::map<char32_t,std::vector<Stroke>> out;
        for(auto& [c,t]:shapes)for(const char* p=t;*p;p+=p[4]?5:4)out[c].push_back({double(p[0]-'0'),double(p[1]-'0'),double(p[2]-'0'),double(p[3]-'0')});
        out[U'\x30B4'][3]={4.1,6.5,4.5,5.6};out[U'\x30B4'][4]={4.9,6.8,5.3,5.9};                // the two small strokes of a voiced sound
        out[U'\x30C0'].back()={4.1,6.6,4.5,5.7};out[U'\x30C0'].push_back({4.9,6.9,5.3,6});
        return out;
    }();
    static const std::vector<Stroke> none;
    if(c>=U'a'&&c<=U'z')c-=32;
    const auto it=all.find(c);
    return it==all.end()?none:it->second;
}
/** The letters of a text. */
inline std::u32string lettersOf(const std::string& t){
    std::u32string o;
    for(size_t i=0;i<t.size();){
        const auto b=static_cast<unsigned char>(t[i]);
        const int n=b<0x80?1:b<0xe0?2:b<0xf0?3:4;
        char32_t c=n==1?b:b&(0xff>>(n+1));
        for(int k=1;k<n&&i+size_t(k)<t.size();++k)c=c<<6|(static_cast<unsigned char>(t[i+size_t(k)])&63);
        o+=c;i+=size_t(n);
    }
    return o;
}
}
