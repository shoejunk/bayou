#pragma once

#include "sheets.hpp"
#include "../../src/client/client_attack_art.hpp"

namespace motion
{
using bayou::client::Strike;
using bayou::client::AttackArt;
constexpr float Contact=10.f/23.f; // 11th drawing / 24, at 175 ms
constexpr int Canvas=448;
constexpr float Pad=(Canvas-256)*.5f;

inline Vec direction(float degrees)
{
    return {std::cos(degrees*pi/180),std::sin(degrees*pi/180)};
}

inline float noise(unsigned key)
{
    key=(key^61u)^(key>>16);
    key=(key+(key<<3))^((key+(key<<3))>>4);
    key*=0x27d4eb2du;
    return float((key^(key>>15))&65535)/65535;
}

inline Pixel rgb(unsigned value)
{
    return {float(value>>16)/255,float((value>>8)&255)/255,float(value&255)/255,1};
}

constexpr Pixel White{1,1,1,1};
enum Paint { Sweep, Rake, Hit, Flare, Lightning, Comet, Wisp, Glass,
             Sun, Leaves, Vine, Threads, Clock, Fire, Stones, Star };

// Pre-filter the painted shapes before sampling small sparks and thin arcs.
inline const Frame& brush(Paint id, float width)
{
    static const auto brushes=[] {
        std::array<Frames,16> levels;
        auto art=atlas("tools/unit_motion/effects.png");
        for (int i=0; i<16; ++i)
        {
            auto& stack=levels[i];
            stack.push_back(std::move(art[i]));
            while (stack.back().n>12) stack.push_back(half(stack.back()));
        }
        return levels;
    }();
    for (const auto& level : brushes[id])
        if (level.n<width*2.f) return level;
    return brushes[id].back();
}

// All drawing is done at asset resolution, independently from client FPS.
struct Stage
{
    Frame image{Canvas};

    template<class F> void region(Vec center, float r, F fn)
    {
        center=center+Vec{Pad,Pad};
        int l=std::max(0,int(center.x-r)), top=std::max(0,int(center.y-r));
        int right=std::min(Canvas,int(center.x+r+1)), bot=std::min(Canvas,int(center.y+r+1));
        for (int y=top; y<bot; ++y)
            for (int x=l; x<right; ++x)
            {
                // Let travelling trails leave the character cell smoothly.
                // Do not sacrifice poses or crop wings to fit sparse sparks.
                const float edge=std::max(std::abs(x-(Canvas-1)*.5f),std::abs(y-(Canvas-1)*.5f));
                if (edge>=167) continue;
                const Pixel before=image(x,y);
                fn(image(x,y),Vec{x-center.x,y-center.y});
                if (edge>139) image(x,y)=mix(before,image(x,y),ramp(167,139,edge));
            }
    }

    void glow(Vec center, float radius, Pixel color, float amount)
    {
        if (amount<.002f || radius<1) return;
        region(center,radius,[=](Pixel& p, Vec d) {
            float k=unit(1.f-d.length2()/square(radius));
            p.over(color*(unit(amount)*k*k*k));
        });
    }

    // A tapered antialiased stroke, with the bright end at 'to'.
    void streak(Vec from, Vec to, float radius, Pixel color, float opacity)
    {
        Vec line=to-from;
        if (opacity<.002f || radius<=0 || line.length2()<.1f) return;
        region((from+to)*.5f, std::sqrt(line.length2())*.5f+radius+1, [&](Pixel& p, Vec pos) {
            float t=unit((pos.x*line.x+pos.y*line.y)/line.length2()+.5f);
            float dist=std::sqrt((pos-line*(t-.5f)).length2());
            p.over(color*(unit(radius*t+.65f-dist)*opacity*t));
        });
    }

    void paint(Paint id, Vec center, float w, float h, float angle, float alpha,
               Pixel color=White, float tint=0)
    {
        if (alpha<.003f || std::abs(w)<1 || h<1) return;
        Vec axis=direction(angle);
        const Frame& src=brush(id,std::max(std::abs(w),h));
        region(center,std::sqrt(w*w+h*h)*.5f,[&](Pixel& p, Vec d) {
            float u=(d.x*axis.x+d.y*axis.y)/w+.5f;
            float v=(d.y*axis.x-d.x*axis.y)/h+.5f;
            if (u<=0 || v<=0 || u>=1 || v>=1) return;
            Pixel ink=src.sample(u*(src.n-1),v*(src.n-1));
            if (ink.a<.002f) return;
            if (tint>0)
            {
                float value=ink.lum()/ink.a;
                Pixel dyed=mix(color*std::min(1.f,value*1.75f),White,ramp(.73f,1.f,value)*.9f);
                dyed.a=1;
                ink=mix(ink,dyed*ink.a,tint);
            }
            p.over(ink*unit(alpha));
        });
    }

    // The flash lights only the painted figure. It does not inflate the
    // silhouette, turn shadows opaque or colour empty space around it.
    void light(Vec center, float radius, Pixel color, float power)
    {
        if (power<=0) return;
        region(center,radius,[=](Pixel& p, Vec d) {
            if (p.a<=0) return;
            float f=power*square(unit(1-d.length2()/square(radius)));
            p.r+=f*color.r*(p.a-p.r);
            p.g+=f*color.g*(p.a-p.g);
            p.b+=f*color.b*(p.a-p.b);
        });
    }

    void sparks(Vec origin, Pixel color, float t, float size, int number,
                float angle=0, float fan=360, float gravity=35)
    {
        if (t<=0 || t>=1) return;
        for (int i=0; i<number; ++i)
        {
            unsigned seed=i*23+unsigned(size*3);
            Vec ray=direction(angle+(noise(seed)-.5f)*fan);
            float age=unit(t*(1.f+.5f*noise(seed+1)));
            float opacity=(1-ramp(.36f,1,age))*ramp(0,.09f,age);
            float distance=size*(.26f+noise(seed+2)*.74f);
            const auto point=[&](float u) {
                return origin+ray*(distance*u*(1.5f-.5f*u))+Vec{0,gravity*u*u};
            };
            Vec tip=point(age);
            streak(point(std::max(0.f,age-.21f)),tip,1.3f+noise(seed+3)*1.9f,
                   mix(color,White,.31f),opacity);
            if (!(i%3))
                paint(Star,tip,9,12,age*70,opacity,color,.75f);
        }
    }
};

inline void release(Stage& stage, const AttackArt& art, Vec origin, float t, float strength)
{
    if (t<=-.23f || t>=.54f) return;
    const float s=art.size*strength;
    const Pixel color=rgb(art.color);
    const Vec axis=direction(art.angle), cross{-axis.y,axis.x};
    const float wind=ramp(-.23f,0,t)*(1-ramp(-.03f,.055f,t));
    const float flash=ramp(-.07f,0,t)*(1-ramp(.02f,.19f,t));
    const float tail=ramp(-.07f,.01f,t)*(1-ramp(.05f,.36f,t));
    const float lead=ramp(-.16f,.13f,t);
    const float flight=ramp(-.035f,.32f,t);
    const float burst=unit(t/.5f);
    const auto kind=art.strike;
    const bool steel=kind==Strike::Cut || kind==Strike::Chop || kind==Strike::Thrust ||
        kind==Strike::Crush || kind==Strike::Claw || kind==Strike::Bite || kind==Strike::Saw;
    stage.light(origin,s*1.21f,color,(wind*.16f+flash*.34f)*strength);
    stage.glow(origin,s*.46f,color,(flash*.37f+wind*(steel?.08f:.22f))*strength);
    if (!steel)
    {
        const float r=s*(.13f+.21f*wind);
        stage.paint(Star,origin,r,r,.0f,wind*.88f,color,.65f);
    }
    switch (kind)
    {
    case Strike::Cut:
    case Strike::Chop:
    case Strike::Thorn:
    {
        const float l=origin.x<100 ? -1.f : 1.f;
        const float sweep=ramp(-.17f,-.025f,t)*(1-ramp(.045f,.21f,t));
        Vec center=origin+Vec{-l*.16f*s,(lead-.56f)*s*.45f};
        float angle=art.angle+l*(lead-.62f)*(kind==Strike::Cut?135.f:110.f);
        if (kind==Strike::Cut) angle+=l*28;
        if (kind==Strike::Thorn)
            stage.paint(Vine,center,-l*s,s,angle,sweep);
        else
        {
            stage.paint(Sweep,center,-l*s*.83f,s*1.12f,angle,sweep*.97f,color,.8f);
            stage.paint(Sweep,center+Vec{l*s*.077f,0},-l*s*.97f,s*1.17f,
                        angle-l*16,sweep*.33f,color,1);
        }
        stage.paint(Hit,origin,s*.44f,s*.44f,art.angle,flash*.87f,color,.68f);
        stage.sparks(origin,color,burst,s*.69f,12,l>0?27.f:153.f,192);
        break;
    }
    case Strike::Thrust:
    case Strike::Arrow:
    {
        const bool arrow=kind==Strike::Arrow;
        Vec tip=origin+axis*(s*(arrow?1.08f:.49f)*flight);
        float k=arrow?1.f:.7f;
        stage.streak(tip-axis*(s*.92f),tip,4*k,color,tail);
        stage.streak(tip-axis*(s*.74f),tip,1.8f,White,tail);
        for (float side : {-1.f,1.f})
        {
            stage.streak(tip-axis*(s*.73f)+cross*(side*10),tip-axis*(s*.14f)+cross*(side*5),
                         1.2f,color,tail);
            if (arrow)
                stage.streak(tip-axis*13+cross*(side*5),tip,2.8f,White,tail);
        }
        stage.paint(Star,origin,s*.64f,s*.5f,art.angle,flash,color,.87f);
        stage.sparks(origin,color,burst,s*.53f,8,art.angle,120,15);
        break;
    }
    case Strike::Claw:
        stage.paint(Rake,origin+cross*((lead-.52f)*s*.51f),-s*.94f,s,art.angle,
                    ramp(-.14f,0,t)*(1-ramp(.06f,.31f,t)),color,.87f);
        stage.sparks(origin,color,burst,s*.66f,11,50,175);
        break;
    case Strike::Bite:
        for (float side : {-1.f,1.f})
            stage.paint(Rake,origin+cross*(side*s*(.07f+.25f*(1-lead))),
                        side*s*.64f,s*.53f,art.angle+side*17,
                        ramp(-.1f,0,t)*(1-ramp(.01f,.16f,t))*.78f,color,.83f);
        stage.paint(Hit,origin,s*.54f,s*.54f,art.angle,flash,color,.8f);
        stage.sparks(origin,color,burst,s*.68f,14,art.angle,260);
        break;
    case Strike::Saw:
        stage.paint(Clock,origin,s,s,900*t,tail*.9f,color,.37f);
        stage.paint(Star,origin,s*.74f,s*.74f,420*t,flash*.78f);
        stage.sparks(origin,color,burst,s*.96f,21,85,210,48);
        break;
    case Strike::Crush:
    case Strike::Blast:
    {
        const float r=s*(.62f+.58f*flight);
        if (kind==Strike::Blast)
            stage.paint(Fire,origin+Vec{0,-s*.25f*flight},r*.92f,r,60*t,tail*.73f);
        else
            stage.paint(Stones,origin+Vec{0,.09f*s},r,r*.85f,art.angle,tail*.92f);
        stage.paint(Hit,origin,r*.94f,r*.94f,art.angle,flash,color,.42f);
        stage.sparks(origin,color,burst,s*.89f,18,-60,235,73);
        break;
    }
    case Strike::Powder:
        stage.paint(Flare,origin+axis*(s*.39f),s,s*.78f,art.angle,flash);
        stage.paint(Star,origin,s*.5f,s*.5f,22,flash*.96f);
        stage.sparks(origin,color,burst,s*1.08f,14,art.angle,46);
        break;
    case Strike::Bolt:
    case Strike::Shock:
    case Strike::Venom:
    {
        const bool shock=kind==Strike::Shock;
        float r=s*(.39f+.55f*lead);
        Vec center=origin+axis*(s*((shock?.27f:.19f)+flight*.58f));
        if (kind==Strike::Venom) center.y-=s*.18f*std::sin(pi*flight);
        stage.paint(shock?Lightning:Comet,center,r,r*(shock?.62f:.55f),
                    art.angle+(shock?std::sin(t*76)*7:0),tail,color,.93f);
        stage.paint(Star,origin,s*.57f,s*.57f,art.angle,flash,color,.65f);
        stage.sparks(origin,color,burst,s*.82f,12,art.angle,110,kind==Strike::Venom?68.f:12.f);
        break;
    }
    case Strike::Spirit:
    case Strike::Flame:
    {
        const float r=s*(.27f+.58f*lead);
        Vec point=origin+axis*(s*.55f*flight)-Vec{0,flight*s*.22f};
        stage.paint(kind==Strike::Spirit?Wisp:Fire,point,r,r,art.angle-15-45*flight,
                    wind*.66f+tail*.93f,color,.69f);
        stage.sparks(origin,color,burst,s*.83f,14,-53,214,-15);
        break;
    }
    case Strike::Shatter:
    case Strike::Web:
    case Strike::Gear:
    case Strike::Solar:
    case Strike::Nature:
    case Strike::Mend:
    {
        Paint id=kind==Strike::Shatter?Glass:kind==Strike::Web?Threads:
                 kind==Strike::Gear?Clock:kind==Strike::Solar?Sun:Leaves;
        float r=s*(.25f+.48f*lead+.46f*flight);
        Vec center=origin;
        if (id==Threads) center=center+axis*(s*.32f*flight);
        if (id==Leaves) center.y-=s*.19f*flight;
        float power=ramp(-.21f,-.005f,t)*(1-ramp(.05f,.36f,t));
        stage.paint(id,center,r,r,art.angle+(id==Threads?12.f:147.f)*t,
                    power*.89f,color,id==Leaves?.35f:.76f);
        stage.paint(Star,origin,r*.77f,r*.77f,art.angle-60*t,flash*.94f);
        if (kind==Strike::Mend)
        {
            for (int i=0; i<6; ++i)
            {
                float phase=i*2*pi/6.f+burst*3;
                Vec pos=origin+Vec{std::cos(phase)*s*.49f,(std::sin(phase)*.2f-burst*.56f)*s};
                stage.paint(Star,pos,16,23,0,std::sin(pi*burst),color,.77f);
            }
        }
        else stage.sparks(origin,color,burst,s*.73f,13,0,360,10);
        break;
    }
    case Strike::Chime:
        for (int i=0; i<3; ++i)
        {
            float u=unit((t+.075f-i*.059f)/.34f);
            float h=s*(.26f+.95f*u);
            Vec pos=origin+axis*(s*.67f*u);
            stage.paint(Sweep,pos,-h*.46f,h,art.angle,std::sin(u*pi)*.89f,color,.96f);
        }
        stage.paint(Star,origin,s*.61f,s*.61f,36,flash,color,.83f);
        stage.sparks(origin,color,burst,s*.79f,9,art.angle,180,-19);
        break;
    }
}
} // namespace motion
