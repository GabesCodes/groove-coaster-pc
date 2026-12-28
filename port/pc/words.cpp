/**
 * @file
 * Draws small texts over a song, see `words.hpp`.
 */
#include "words.hpp"
#include <cmath>
#include <map>
#include <tuple>

namespace pc {
namespace {
/** The picture of a word. They are kept until the program ends: showSprite() knows a picture by its place in memory. */
Sprite& pictureOf(const std::wstring& text,float size,unsigned color){
    static std::map<std::tuple<std::wstring,float,unsigned>,Sprite> all;
    auto& s=all[{text,size,color}];
    if(s.dots.empty()){
        static Sheet ruler(8,8);
        Sheet sheet(std::ceil(ruler.widthOf(text,size,true))+6,std::ceil(size*1.5f)+2,2);  // twice as fine, for larger pictures
        sheet.clear();
        sheet.write(text,3,1,size,color,SIDE_LEFT,true);
        s.width=sheet.across();s.height=sheet.down();
        s.dots.assign(sheet.pixels(),sheet.pixels()+size_t(s.width)*size_t(s.height));
    }
    return s;
}
}
void showWord(const std::wstring& text,float x,float middle,float size,unsigned color,Side side,float alpha){
    if(flow::noPicture||text.empty())return;
    const auto& s=pictureOf(text,size,color);
    const float w=float(s.width)/2,h=float(s.height)/2;
    showSprite(&s,side==SIDE_LEFT?x+w/2-3:side==SIDE_RIGHT?x-w/2+3:x,middle,w,h,alpha);
}
void showNumber(const std::wstring& text,float x,float middle,float size,unsigned color,Side side){
    if(flow::noPicture)return;
    const auto wide=[&](wchar_t c){return size*(c>=L'0'&&c<=L'9'?.56f:.3f);};
    float all=0;
    for(const wchar_t c:text)all+=wide(c);
    if(side!=SIDE_LEFT)x-=side==SIDE_RIGHT?all:all/2;
    for(const wchar_t c:text){
        showWord(std::wstring(1,c),x+wide(c)/2,middle,size,color,SIDE_MIDDLE);
        x+=wide(c);
    }
}
std::wstring clockText(float ms){
    const int s=std::max(0,int(ms/1000));
    return std::to_wstring(s/60)+(s%60<10?L":0":L":")+std::to_wstring(s%60);
}
}
