#pragma once

#include "effects.hpp"
#include <string_view>

namespace motion
{
using namespace std::literals;

inline bool isOneOf(std::string_view name, std::initializer_list<std::string_view> values)
{
    return std::find(values.begin(),values.end(),name)!=values.end();
}

inline void addMissingTracks(std::vector<std::string>& names)
{
    for (auto unit : {"blackPowderKeg"s,"blightling"s,"dukeLanternwing"s,"echoLantern"s,
                      "eyeblight"s,"fairyCircle"s,"gildedCage"s,"heartshoot"s,"heartwoodTree"s,
                      "hiddenCamp"s,"resistanceCache"s,
                      "hushkeeper"s,"mourningLight"s,"sunSprite"s})
        names.push_back(unit+"-walk");
    for (auto unit : {"blackPowderKeg"s,"echoLantern"s,"eyeblight"s,"fairyCircle"s,
                      "gildedCage"s,"heartwoodTree"s,"hiddenCamp"s,"resistanceCache"s,"sunSprite"s})
    {
        names.push_back(unit+"-damaged");
        names.push_back(unit+"-killed");
    }
    for (auto name : {"sunSprite-idle","sunSprite-attack","echoLantern-attack","resistanceCache-idle"})
        names.emplace_back(name);
}

// Register the new key drawings by the face, not the tips of the wings.
inline Frames sunSprite(std::string_view action)
{
    static const auto keys=[] {
        constexpr Vec head[]={{185,66},{497,66},{808,72},{1129,78},
                              {183,391},{494,387},{811,381},{1122,381},
                              {182,689},{494,690},{811,690},{1127,688},
                              {187,1007},{500,1008},{811,1012},{1127,1008}};
        auto sheet=atlas("tools/unit_motion/sun-poses.png");
        for (int i=0; i<16; ++i)
        {
            const auto center=Vec{(i%4+.5f)*313,(i/4+.5f)*313};
            auto reduced=half(sheet[i]);
            sheet[i]=placed(reduced,256,Vec{4,-3}+(center-head[i])*.333f,.666f);
        }
        return sheet;
    }();
    if (action=="attack")
    {
        Frames result{keys[0]};
        result.insert(result.end(),keys.begin()+8,keys.end());
        return result;
    }
    if (action=="damaged") return {keys[0],keys[2],keys[8],keys[9],keys[4],keys[6],keys[0]};
    if (action=="killed") return {keys[0],keys[8],keys[9],keys[3],keys[4]};
    return Frames(keys.begin(),keys.begin()+8);
}

// The original draw / shoot / lower strips were painted at different scales.
// Preserve the ground line when joining them and meet the actual token at
// the start and end of each playable stance change.
inline Frames weaponKeys(const fs::path& source, const std::string& unit, const std::string& action)
{
    auto keys=strip(source/(unit+"-"+action+".png"));
    const auto token=strip(fs::path("assets/characters")/(unit+".png")).front();
    const auto area=[](const Frame& image) {
        double sum=0;
        for (auto p : image.data) sum+=p.a;
        return float(sum);
    };
    const bool gun=unit=="goblinSharpshooter";
    const bool raising=action=="aim";
    const auto aim=gun ? strip("assets/characters/goblinSharpshooter_aim.png").front() : token;
    const float normal=area(token), ready=area(aim);
    for (int i=0; i<int(keys.size()); ++i)
    {
        float t=float(i)/(keys.size()-1);
        float target=mix(normal,ready,raising?t:1-t);
        float factor=std::clamp(std::sqrt(target/area(keys[i])),.83f,1.26f);
        float dx=gun ? (raising ? 8.f*t : 4.f*(1-t)) : 0;
        float feet=gun ? 230.f : 240.f;
        keys[i]=placed(keys[i],256,{dx,(feet-127.5f)*(1-factor)},factor);
    }
    if (raising) keys.front()=token;
    if (action.starts_with("lower")) keys.back()=token;
    if (gun) (raising ? keys.back() : keys.front())=aim;
    return keys;
}

// Some older spells were painted directly over the character as flat
// opaque white. Keep the contour and coloured detail. Only let light
// through the interior of a flare when it lies outside the figure.
inline void gradeSpell(Frames& keys, const AttackArt& art)
{
    const Pixel color=rgb(art.color);
    const auto& body=keys.front();
    for (int i=1; i<int(keys.size())-1; ++i)
    {
        auto& key=keys[i];
        const Frame src=key;
        const auto light=[](Pixel p) {
            if (p.a<.02f) return 0.f;
            return ramp(.67f,.96f,(p.lum()+std::min({p.r,p.g,p.b}))/(2*p.a));
        };
        for (int y=1; y<key.n-1; ++y)
            for (int x=1; x<key.n-1; ++x)
            {
                Pixel& p=key(x,y);
                const float mask=light(p);
                if (mask<=0) continue;
                const float inside=std::min({light(src.at(x-2,y)),light(src.at(x+2,y)),
                                             light(src.at(x,y-2)),light(src.at(x,y+2))});
                float solid=0;
                for (int dy : {-5,0,5})
                    for (int dx : {-5,0,5}) solid+=body.at(x+dx,y+dy).a;
                solid=ramp(0,4,solid);
                // Recover the pattern of a wing or a breastplate under the
                // light. The brightest point remains at the point of release.
                const auto& ref=body(x,y);
                const float relief=ref.lum()/std::max(.01f,ref.a);
                auto reflected=color*(.36f+.62f*relief);
                reflected.a=1;
                Vec d{x-(key.n-256)*.5f-art.x,y-(key.n-256)*.5f-art.y};
                const float core=1-ramp(0,square(art.size*.36f),d.length2());
                auto lightColor=mix(color,White,.09f+.26f*(1-inside)+.44f*core);
                lightColor=mix(lightColor,reflected,.64f*ref.a*inside*(1-.72f*core));
                const float coverage=mix(mix(.81f,.29f+.32f*core,inside),1.f,solid);
                p=mix(p,lightColor*(p.a*coverage),mask);
            }
    }
}

inline Frames keysFor(const fs::path& source, const std::string& name,
                      const std::string& unitName, const std::string& action)
{
    if (unitName=="sunSprite") return sunSprite(action);
    const auto path=source/(name+".png");
    if (!fs::exists(path))
    {
        if (action=="walk" && fs::exists(source/(unitName+"-idle.png")))
            return strip(source/(unitName+"-idle.png"));
        if (action=="walk" && isOneOf(unitName,{"blightling","heartshoot"}))
        {
            auto shoots=strip(source/(unitName+"-attack.png"));
            return {shoots[0],shoots[1],shoots[2],shoots[1],shoots[0],shoots[10],
                    shoots[11],shoots[0],shoots[1],shoots[0],shoots[10],shoots[11]};
        }
        if (name=="echoLantern-attack")
        {
            auto idle=strip(source/"echoLantern-idle.png");
            idle.erase(idle.begin()+12,idle.end());
            return idle;
        }
        auto token=strip(fs::path("assets/characters")/(unitName+".png"));
        // Above the mushrooms, the original token has a faint, detached
        // vertical line at the left edge. Do not animate that scan residue.
        if (unitName=="fairyCircle")
            for (int y=0; y<128; ++y)
                for (int x=0; x<14; ++x) token.front()(x,y)={};
        return token;
    }
    if (action=="aim" || action.starts_with("lower"))
        return weaponKeys(source,unitName,action);
    auto keys=name=="marrowind-attack" ? weaponKeys(source,unitName,action) : strip(path);
    if (action=="attack")
    {
        // Use the open-handed release for Mosswake. Three old flare frames
        // completely hid the staff and one of the creature's legs.
        if (unitName=="archivistMosswake")
            keys={keys[0],keys[1],keys[2],keys[3],keys[4],keys[1],keys[8],keys[9],keys[10],keys[11]};
        if (unitName=="joniPumpernickel") keys.erase(keys.begin()+3);
        if (unitName=="heartwoodSister")
            keys={keys[0],keys[1],keys[3],keys[4],keys[5],keys[6],keys[4],keys[3],keys[10],keys[11]};
        if (isOneOf(unitName,{"delphineNettle","nibsy","dukeLanternwing","heartwoodSister",
            "gildedCage","pipistrelVane","telosTheMerchant","theTockman","sisterHoneygrave"}))
            gradeSpell(keys,*bayou::client::attackArt(name));
    }
    if (name=="ashenfang-attack")
    {
        // The original opening two flashes cut back to a much earlier
        // arms-up pose. Gather the light at the chest, then raise and loose.
        return {keys[0],keys[5],keys[4],keys[6],keys[7],keys[8],keys[9],
                keys[10],keys[11],keys[0]};
    }
    if (name=="mourningLight-damaged")
    {
        // The old opaque white flare hides the entire wisp for three keys.
        return {keys[0],keys[1],keys[5],keys[6],keys[7],keys[8],keys[9],
                keys[10],keys[11],keys[0]};
    }
    if (action=="attack" && isOneOf(unitName,{"birdieTheWise","reedBaelstone","marrowind"}))
    {
        // A drawn bow is not a resting pose. Lead into the loose with the
        // actual arm-raise and follow it with the authored lowering motion.
        auto draw=weaponKeys(source,unitName,"aim");
        auto lower=weaponKeys(source,unitName,"lower-weapon");
        int loose=bayou::client::attackArt(name)->pose;
        Frames sequence;
        for (int i : {0,3,5,6,8,10}) sequence.push_back(draw.at(i));
        for (int i=loose-2; i<=loose+2; ++i) sequence.push_back(keys.at(i));
        for (int i : {1,3,5,7,9,11}) sequence.push_back(lower.at(i));
        return sequence;
    }
    if (name=="goblinSharpshooter-attack")
    {
        // This shot is usable ONLY with the weapon raised. Don't animate
        // into or out of the lowered stance while its gameplay state is aim.
        Frame aim=strip("assets/characters/goblinSharpshooter_aim.png").front();
        keys[0]=aim;
        keys[1]=aim;
        keys.erase(keys.begin()+7,keys.end());
        keys.push_back(aim);
    }
    if ((action.starts_with("attack") || action=="damaged" || action=="fidget") &&
        unitName!="blackPowderKeg" && travel(keys.back(),keys.front())>.20f)
        keys.push_back(keys.front());
    return keys;
}

// Time anticipation, a faster final stroke, a short hit stop and the
// recovery separately. Reserve the actual contact drawing, even for the
// six-frame fairy or an unusually late axe chop.
inline float attackPose(const AttackArt& art, float last, float t)
{
    const float key=art.strike==Strike::Arrow ? 8.f :
        art.sheet=="ashenfang-attack" ? 4.f : float(art.pose);
    if (t<Contact)
    {
        const float u=t/Contact;
        float approach=std::min(.87f,1.f-1.f/key);
        if (u<.77f) return key*approach*u/.77f;
        return mix(key*approach,key,(u-.77f)/.23f);
    }
    const float u=(t-Contact)/(1-Contact);
    return mix(key,last,.32f*u+.68f*smooth(u));
}

inline void attack(Stage& stage, const AttackArt& art, float t)
{
    Vec point{art.x,art.y};
    release(stage,art,point,t-Contact,1.f);
    if (art.echo>0)
        release(stage,art,point+Vec{-6,8},(t-art.echo)*1.59f,.68f);
}

inline void flicker(Stage& s, Vec center, float phase, Pixel light)
{
    s.light(center,49,light,.11f+.09f*std::sin(phase*3));
    s.glow(center,27,light,.19f+.095f*std::cos(phase*2));
    for (int i=0; i<5; ++i)
    {
        const float age=std::fmod(phase/(2*pi)+i*.20f,1.f);
        const Vec p=center+Vec{(noise(i+8)-.5f)*70+std::sin(age*8+i)*7,-age*58};
        const float a=square(std::sin(age*pi));
        s.glow(p,6,light,.56f*a);
        s.paint(Star,p,9,11,0,a,light,.75f);
    }
}

inline void locomotion(Stage& stage, std::string_view name, float t, bool airborne, bool step)
{
    const float phase=t*2*pi;
    if (name=="resistanceCache-idle")
        flicker(stage,{128,178},phase,rgb(0xc7ef6c));
    if (name=="hiddenCamp-idle")
        flicker(stage,{137,179},phase,rgb(0xffa54c));
    // Structures can be displaced. Carry their lights and leave a short
    // trail of embers, fireflies or mushroom spores at the old location.
    if (isOneOf(name,{"hiddenCamp-walk","resistanceCache-walk","fairyCircle-walk"}))
    {
        const bool camp=name=="hiddenCamp-walk", ring=name=="fairyCircle-walk";
        const auto hue=rgb(camp?0xff9a36:ring?0xffde76:0xb8ed67);
        const Vec fire=camp?Vec{137,179}:ring?Vec{124,178}:Vec{117,198};
        flicker(stage,fire,phase,hue);
        for (int i=0; i<11; ++i)
        {
            const float u=std::fmod(t*2+noise(191+i),1.f);
            const float a=square(std::sin(u*pi));
            const float sway=std::cos(phase+i*1.3f);
            Vec p=ring?Vec{127+103*sway,184+39*std::sin(phase+i*1.3f)-u*35}
                      :Vec{88-u*97,221+15*sway-(28+60*noise(i+16))*u};
            stage.streak(p+Vec{10,7},p,1.7f,hue,a*.8f);
            stage.paint(Star,p,9,15,u*40,a*.92f,hue,.82f);
        }
        return;
    }
    if (name=="echoLantern-idle")
        stage.paint(Star,{128,149},24,33,phase*58,.5f+.5f*std::cos(phase*3),rgb(0x88d5ff),.85f);
    if (airborne && name.ends_with("-walk"))
    {
        for (int i=0; i<4; ++i)
        {
            float u=std::fmod(t+i*.25f,1.f);
            float y=173+std::sin(i*3.75f+u*5)*14;
            Vec p{110-u*67,y};
            Pixel color=rgb(name=="sunSprite-walk"?0xffc836:0xace8f2);
            stage.streak(p-Vec{17,1},p,1.5f,color,.47f*std::sin(u*pi));
        }
    }
    if (step)
    {
        float u=std::fmod(t*2,1.f);
        stage.sparks({t<.5f?97.f:151.f,233},rgb(0xb8a475),u,49,7,-107,172,28);
    }
}

inline void damage(Stage& stage, float t)
{
    const float hit=ramp(0,.1f,t)*(1-ramp(.1f,.36f,t));
    stage.light({155,141},193,rgb(0xff9864),.55f*hit);
}

// A few flecks follow the fall. Objects without a drawn falling pose break
// apart along an irregular front instead of disappearing in one frame.
inline void death(Stage& s, float t, bool dissolve, bool fairy)
{
    const auto color=rgb(fairy?0xffce56:0xdeac6e);
    if (dissolve)
    {
        s.light({133,157},189,color,.41f*ramp(0,.09f,t)*(1-ramp(.09f,.35f,t)));
        float line=mix(0.f,295.f,ramp(.09f,1,t));
        for (int y=0; y<Canvas; ++y)
            for (int x=0; x<Canvas; ++x)
            {
                auto& p=s.image(x,y);
                if (p.a<=0) continue;
                float dist=(y-Pad)-line+std::sin(x*.19f)*6+noise(x/6+y/6*145)*25;
                if (dist<22)
                {
                    p=mix(p,color*p.a,ramp(22,4,dist));
                    p=p*ramp(0,13,dist);
                }
            }
    }
    else
        s.light({148,146},201,rgb(0xffb998),.36f*ramp(0,.075f,t)*(1-ramp(.08f,.26f,t)));
    for (int i=0; i<19; ++i)
    {
        float age=unit((t-(dissolve?.06f:.52f)-noise(5+i)*.21f)/(dissolve?.77f:.38f));
        if (age<=0 || age>=1) continue;
        float x=(noise(i*31+28)-.5f);
        Vec p{128.f+x*(95+110*age), (dissolve?125+96*noise(i+7):234)-age*(21+83*noise(i+9))};
        float a=std::sin(age*pi)*(dissolve?.97f:.61f);
        s.streak(p+Vec{-3*x,5},p,1.8f,color,a);
        if (dissolve && i%3==0) s.paint(Star,p,11,14,age*90,a,color,.8f);
    }
}
} // namespace motion
