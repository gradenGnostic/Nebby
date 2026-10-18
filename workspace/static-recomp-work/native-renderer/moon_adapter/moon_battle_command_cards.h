#pragma once
#include "battle_command_layout.h"
#include "imgui.h"
#include <array>
#include <string>
#include <cmath>

namespace MoonCommandCards {
inline ImU32 rgba(int r,int g,int b,int a=255){return IM_COL32(r,g,b,a);}
inline void outlined_text(ImDrawList&d,ImFont*font,float size,ImVec2 at,const char*text){
    const float stroke=std::max(1.f,size*.065f);
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)if(x||y)
        d.AddText(font,size,{at.x+x*stroke,at.y+y*stroke},rgba(20,21,30),text);
    d.AddText(font,size,at,rgba(255,254,244),text);
}
inline void icon(ImDrawList&d,unsigned id,ImVec2 c,float h){
    const float s=h*.34f;
    auto p=[&](float x,float y){return ImVec2(c.x+x*s,c.y+y*s);};
    const ImU32 ink=id==0?rgba(255,226,93):id==1?rgba(148,255,137):id==2?rgba(255,235,124):rgba(226,253,255);
    if(id==0){
        d.PathLineTo(p(0,1));
        d.PathBezierCubicCurveTo(p(-1.05f,1),p(-1.1f,.05f),p(-.67f,-.55f));
        d.PathBezierCubicCurveTo(p(-.68f,-.12f),p(-.38f,.08f),p(-.34f,-.28f));
        d.PathBezierCubicCurveTo(p(-.3f,-.76f),p(.12f,-.8f),p(.13f,-1.12f));
        d.PathBezierCubicCurveTo(p(.85f,-.68f),p(.35f,-.04f),p(.66f,.04f));
        d.PathBezierCubicCurveTo(p(.85f,.08f),p(.91f,-.12f),p(.9f,-.35f));
        d.PathBezierCubicCurveTo(p(1.4f,.38f),p(.8f,1),p(0,1));
        d.PathFillConcave(ink);
        d.PathLineTo(p(0,.93f));
        d.PathBezierCubicCurveTo(p(-.5f,.85f),p(-.4f,.42f),p(-.1f,.14f));
        d.PathBezierCubicCurveTo(p(-.12f,.55f),p(.3f,.4f),p(.2f,.07f));
        d.PathBezierCubicCurveTo(p(.85f,.66f),p(.45f,.98f),p(0,.93f));
        d.PathFillConcave(rgba(255,101,49));
    }else if(id==1){
        d.AddCircleFilled(c,s,ink,40);d.AddLine(p(-.95f,0),p(.95f,0),rgba(0,116,51),h*.10f);
        d.AddCircleFilled(c,s*.42f,rgba(0,116,51),32);d.AddCircleFilled(c,s*.24f,ink,24);
    }else if(id==2){
        d.AddRect(p(-.32f,-.95f),p(.32f,-.37f),ink,s*.15f,0,s*.19f);
        d.AddRectFilled(p(-.79f,-.55f),p(.79f,.94f),ink,s*.25f);
        d.AddLine(p(-.7f,-.16f),p(.7f,-.16f),rgba(127,74,3),s*.10f);
        d.AddRectFilled(p(-.11f,-.25f),p(.11f,.32f),rgba(128,75,4),s*.05f);
    }else{
        d.AddCircleFilled(p(.28f,-.85f),s*.28f,ink,28);
        const float t=s*.25f;
        d.AddLine(p(.04f,-.37f),p(-.35f,.16f),ink,t);d.AddLine(p(-.35f,.16f),p(.2f,.36f),ink,t);
        d.AddLine(p(.2f,.36f),p(-.05f,.95f),ink,t);d.AddLine(p(-.35f,.16f),p(-.87f,.85f),ink,t);
        d.AddLine(p(-.03f,-.33f),p(.53f,.03f),ink,t);d.AddLine(p(.53f,.03f),p(.88f,-.28f),ink,t);
        d.AddLine(p(-.03f,-.33f),p(-.5f,-.61f),ink,t);d.AddLine(p(-.5f,-.61f),p(-.88f,-.17f),ink,t);
    }
}
inline void Draw(ImDrawList&d,ImFont*font,float x,float y,float width,float height,
                 const std::array<std::string,4>&labels,int selected,int hovered){
    const ImU32 base[]={rgba(218,17,65),rgba(0,168,55),rgba(216,158,0),rgba(0,149,226)};
    const ImU32 dark[]={rgba(106,8,46),rgba(0,75,35),rgba(122,72,0),rgba(0,66,141)};
    for(unsigned id=0;id<4;id++){
        const auto r=battle_command_rect(id);
        ImVec2 a{x+r.x*width,y+r.y*height},b{a.x+r.w*width,a.y+r.h*height};
        const float h=b.y-a.y,round=h*.43f;
        d.AddRectFilled({a.x-2,a.y+1},{b.x+2,b.y+4},rgba(13,20,33,210),round+3);
        d.AddRectFilled(a,b,rgba(255,245,224),round);
        d.AddRectFilled({a.x+2,a.y+2},{b.x-2,b.y-2},dark[id],round-1);
        d.AddRectFilled({a.x+4,a.y+4},{b.x-4,b.y-4},base[id],round-3);
        d.AddRectFilled({a.x+5,a.y+5},{b.x-5,a.y+h*.43f},rgba(255,255,255,id==unsigned(hovered)?90:55),round-4,ImDrawFlags_RoundCornersTop);
        d.AddRectFilled({a.x+5,a.y+h*.61f},{b.x-5,b.y-5},rgba(0,0,0,35),round-4,ImDrawFlags_RoundCornersBottom);
        const ImVec2 center{a.x+h*.57f,a.y+h*.51f};
        d.AddCircleFilled(center,h*.43f,rgba(0,0,0,35),48);
        d.AddCircle(center,h*.41f,rgba(255,255,255,95),48,h*.025f);
        icon(d,id,center,h);
        float textSize=h*.47f;
        const float available=b.x-center.x-h*.7f;
        const ImVec2 measured=font->CalcTextSizeA(textSize,10000,0,labels[id].c_str());
        if(measured.x>available)textSize*=available/measured.x;
        const auto size=font->CalcTextSizeA(textSize,10000,0,labels[id].c_str());
        outlined_text(d,font,textSize,{b.x-h*.20f-size.x,a.y+(h-size.y)*.5f-h*.015f},labels[id].c_str());
        if(int(id)==selected){
            ImVec2 t0{a.x-h*.20f,a.y+h*.24f},t1{a.x+h*.085f,a.y+h*.5f},t2{a.x-h*.20f,a.y+h*.76f};
            d.AddTriangleFilled(t0,t1,t2,rgba(255,255,255));d.AddTriangle(t0,t1,t2,rgba(24,20,32),h*.06f);
        }
    }
}
}
