/** @file Small symbols for the PC menus. Drawn at the size of each row. */
#include "theme.hpp"
#include <objidl.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>

namespace pc::theme {
using namespace Gdiplus;
void icon(Sheet& s,const std::wstring& name,float x,float y,float size){
    auto& g=s.graphics();
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    g.ScaleTransform(size/40,size/40);
    GraphicsPath path;
    const auto line=[&](std::initializer_list<PointF> points){
        path.StartFigure();
        path.AddLines(points.begin(),int(points.size()));
    };
    const auto round=[&](int cx,int cy,int r){path.AddEllipse(cx-r,cy-r,r*2,r*2);};
    if(name==L"Continue")line({{-12,-18},{17,0},{-12,18},{-12,-18}});
    else if(name==L"Music"){
        line({{-6,10},{-6,-12},{15,-18},{15,5}});
        line({{-6,-6},{15,-12}});
        path.AddEllipse(-17,6,11,9);path.AddEllipse(4,1,11,9);
    }else if(name==L"Effects and voices"||name==L"Sound delay"||name==L"Sound output"||name==L"Modern"||name==L"Keep sharing"){
        line({{-18,-6},{-11,-6},{-3,-14},{-3,14},{-11,6},{-18,6},{-18,-6}});
        for(int r:{10,17}){path.StartFigure();path.AddArc(-r,-r,r*2,r*2,-48,96);}
    }else if(name==L"Standard"){
        line({{-14,-6},{-7,-6},{1,-14},{1,14},{-7,6},{-14,6},{-14,-6}});
        path.StartFigure();path.AddArc(-6,-10,20,20,-48,96);
    }else if(name==L"Exclusive"||name==L"Use exclusive"){
        path.AddArc(-15,-16,30,30,180,180);
        for(int a:{-18,11})path.AddRectangle(Rect(a,-1,7,15));
    }else if(name==L"Picture"||name==L"Sharpness"||name==L"Full screen"||name==L"Beside the picture"||name==L"Wide picture"||name==L"Picture delay"){
        path.AddRectangle(Rect(-18,-14,36,24));
        line({{0,10},{0,16}});line({{-9,16},{9,16}});
        if(name==L"Beside the picture"){line({{-9,-14},{-9,10}});line({{9,-14},{9,10}});}
        if(name==L"Wide picture"){line({{-12,-2},{12,-2}});line({{-8,-6},{-12,-2},{-8,2}});line({{8,-6},{12,-2},{8,2}});}
    }else if(name==L"HD artwork"||name==L"Artwork"||name==L"Song jackets"){
        path.AddRectangle(Rect(-17,-15,34,30));round(-6,-6,3);line({{-17,11},{-5,1},{1,6},{8,-3},{17,7}});
    }else if(name==L"Song lettering"){
        line({{-15,14},{-4,-15},{7,14}});line({{-11,4},{3,4}});line({{11,14},{17,14}});line({{14,14},{14,-4}});
    }else if(name==L"Navigators"||name==L"Avatar icons"){
        round(0,-7,8);path.StartFigure();path.AddArc(-15,5,30,26,180,180);
    }else if(name==L"Menu graphics"){
        path.AddRectangle(Rect(-17,-15,34,8));path.AddRectangle(Rect(-17,-2,14,17));line({{4,0},{17,0}});line({{4,7},{17,7}});line({{4,14},{13,14}});
    }else if(name==L"Player titles"){
        path.AddRectangle(Rect(-18,-10,36,20));line({{-11,-3},{11,-3}});line({{-11,4},{5,4}});
    }else if(name==L"Texture memory"){
        path.AddRectangle(Rect(-12,-12,24,24));
        for(float a:{-6.f,0.f,6.f}){line({{a,-12},{a,-18}});line({{a,12},{a,18}});line({{-12,a},{-18,a}});line({{12,a},{18,a}});}
    }else if(name==L"Quick start"||name==L"Smooth motion"||name==L"Faster display"){
        for(float a:{-17.f,0.f})line({{a,-14},{a+17,0},{a,14},{a,-14}});
    }else if(name==L"Timing"||name==L"Measure"){
        round(0,3,15);line({{-5,-18},{5,-18}});line({{0,-18},{0,-9}});line({{0,3},{7,-4}});
    }else if(name==L"Variable refresh"){
        path.AddRectangle(Rect(-18,-14,36,24));
        line({{0,10},{0,16}});line({{-9,16},{9,16}});line({{-11,-2},{-5,-8},{1,4},{11,-6}});
    }else if(name==L"Countdowns"){
        round(0,0,16);line({{0,-10},{0,0},{8,4}});
    }else if(name==L"Pause when I leave"){
        for(int a:{-12,5})path.AddRectangle(Rect(a,-15,7,30));
    }else if(name==L"Mission messages"){
        line({{-17,-14},{17,-14},{17,9},{1,9},{-9,17},{-9,9},{-17,9},{-17,-14}});
        line({{0,-8},{0,-2}});round(0,4,1);
    }else if(name==L"Controllers"||name==L"Like the arcade"){
        line({{-18,9},{-14,-10},{-9,-13},{9,-13},{14,-10},{18,9},{14,13},{6,5},{-6,5},{-14,13},{-18,9}});
        line({{-11,-4},{-4,-4}});line({{-7.5f,-7.5f},{-7.5f,-.5f}});round(6,-2,1);round(10,-6,1);
    }else if(name==L"Restart"||name==L"Reload the pack"||name==L"Begin the course again"){
        path.AddArc(-15,-15,30,30,5,302);line({{0,-10},{11,-10},{11,-20}});
    }else if(name==L"Back to the song list"||name==L"Courses"||name==L"Records"){
        for(float a:{-12.f,0.f,12.f}){line({{-6,a},{16,a}});line({{-16,a},{-14,a}});}
    }else if(name==L"Find a song"||name==L"Choose another song"){
        round(-4,-4,12);line({{5,5},{17,17}});
    }else if(name==L"Locked songs"||name==L"Unlock the song"){
        round(-9,0,8);line({{-1,0},{18,0},{18,8}});line({{11,0},{11,7}});
    }else if(name==L"Quit the game"||name==L"Stop the course"||name==L"Delete it"||name==L"Take it out"){
        path.AddArc(-15,-15,30,30,-55,290);line({{0,-18},{0,-2}});
    }else if(name==L"Star"||name==L"Missions")
        line({{0,-18},{6,-6},{18,-5},{9,4},{11,17},{0,11},{-11,17},{-9,4},{-18,-5},{-6,-6},{0,-18}});
    else if(name==L"Crown")line({{-17,-11},{-9,-2},{0,-16},{9,-2},{17,-11},{13,13},{-13,13},{-17,-11}});
    else if(name==L"Options"){
        round(0,0,6);round(0,0,14);
        for(int i=0;i<8;++i){
            Matrix turn;turn.Rotate(45);
            path.Transform(&turn);line({{0,-14},{0,-18}});
        }
    }else if(name==L"Link Play"||name==L"Recorded friends"||name==L"Your room"){
        for(int a:{-9,9}){round(a,-7,6);path.StartFigure();path.AddArc(a-10,4,20,22,180,180);}
    }else if(name==L"Host a room"||name==L"Host at home"){
        line({{-16,2},{0,-15},{16,2}});line({{-11,-2},{-11,15},{11,15},{11,-2}});line({{0,2},{0,10}});line({{-4,6},{4,6}});
    }else if(name==L"Join a room"){
        line({{-2,-15},{14,-15},{14,15},{-2,15}});line({{-17,0},{5,0}});line({{-2,-7},{5,0},{-2,7}});
    }else if(name==L"Host over the internet"||name==L"My internet address"){
        round(0,0,17);path.AddEllipse(-8,-17,16,34);line({{-17,0},{17,0}});
    }else if(name==L"Copy the invitation"||name==L"Copied. Send it to your friends"||name==L"Paste the invitation"){
        path.AddRectangle(Rect(-15,-10,20,26));line({{-6,-10},{-6,-17},{14,-17},{14,9},{5,9}});
    }else if(name==L"Ready"||name==L"Not ready yet"||name==L"Play it now"){
        round(0,0,17);
        if(name==L"Not ready yet")line({{-7,0},{7,0}});else line({{-8,0},{-2,7},{9,-6}});
    }else if(name==L"Add a song"||name==L"Choose the song"){
        line({{-12,9},{-12,-11},{5,-16},{5,3}});path.AddEllipse(-20,5,8,8);path.AddEllipse(-3,-1,8,8);line({{13,4},{13,18}});line({{6,11},{20,11}});
    }else if(name==L"Others can add songs"){
        path.AddRectangle(Rect(-13,-3,26,19));path.StartFigure();path.AddArc(-8,-17,16,22,180,180);
    }else if(name==L"Next song"){
        line({{-15,-13},{3,0},{-15,13},{-15,-13}});line({{11,-13},{11,13}});
    }else if(name==L"Stickers and chat"||name==L"Chat"||name==L"Discord status"||name==L"Discord covers"){
        line({{-17,-14},{17,-14},{17,9},{1,9},{-9,17},{-9,9},{-17,9},{-17,-14}});for(int a:{-8,0,8})round(a,-2,1);
    }else if(name==L"Call a test friend"){
        round(-4,-7,7);path.StartFigure();path.AddArc(-16,4,24,22,180,180);line({{14,-14},{14,0}});line({{7,-7},{21,-7}});
    }else if(name==L"Practice"||name==L"Practice this part"||name==L"Lead-in"){
        path.AddArc(-15,-15,30,30,-60,300);line({{0,-9},{0,0},{7,5}});
    }else if(name==L"Leave the match"||name==L"Leave the room"||name==L"Remove"){
        path.AddArc(-15,-15,30,30,-55,290);line({{0,-18},{0,-2}});
    }else if(name==L"Friends' view"||name==L"Match layout"){
        for(int a:{-18,1})path.AddRectangle(Rect(a,-15,17,30));
    }else if(name==L"Friends' sharpness"){
        path.AddRectangle(Rect(-18,-14,36,24));line({{0,10},{0,16}});line({{-9,16},{9,16}});
    }else if(name==L"Record my plays"||name==L"Recordings"){
        round(0,0,16);round(0,0,7);
    }else if(name==L"Watch my last play"||name==L"Play with recordings"){
        round(0,0,17);line({{-5,-8},{9,0},{-5,8},{-5,-8}});
    }else if(name==L"Move up"||name==L"Move down"){
        const float a=name==L"Move up"?-1.f:1.f;
        line({{-15,7*a},{0,-8*a},{15,7*a}});
    }else{
        line({{-7,-17},{-17,-8},{-7,1}});line({{-17,-8},{7,-8}});
        path.AddArc(-3,-8,20,20,-90,180);line({{7,12},{-9,12}});
    }
    for(int i=0;i<2;++i){
        Pen pen(Color(i?0xffff8200:0xfffce6f8),i?3.f:5.f);
        pen.SetLineJoin(LineJoinRound);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawPath(&pen,&path);
    }
    g.Restore(state);
}
void booster(Sheet& s,float x,float y,bool button,bool horizontal){
    auto& g=s.graphics();
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    const auto disc=[&](int r,int cy,unsigned a,unsigned b){
        LinearGradientBrush brush(Point(0,cy-r-1),Point(0,cy+r+1),Color(a),Color(b));
        g.FillEllipse(&brush,-r,cy-r,r*2,r*2);
    };
    if(button)g.ScaleTransform(1.22f,.76f);
    disc(26,0,0xfffd6ce5,0xff4092fb);disc(23,0,0xff39394a,0xff090914);
    disc(20,0,0xffffffff,0xff778095);disc(17,0,0xff191928,0xff060609);
    disc(13,button?-9:0,0xff606071,0xff171722);disc(10,button?-11:0,0xffffffff,0xffc0bcce);
    if(horizontal)g.RotateTransform(90);
    for(int i=0;i<(button?1:2);++i){
        const float edge=button?-31.f:-24.f;
        PointF arrow[]={{-8,edge-9},{8,edge-9},{0,edge+1}};
        SolidBrush color(Color(button?0xff56ff15:0xffff00bf));
        g.FillPolygon(&color,arrow,3);
        g.RotateTransform(180);
    }
    g.Restore(state);
}
}
