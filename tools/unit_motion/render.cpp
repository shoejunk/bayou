// Offline renderer for the one-row sprite sheets used by SteamTactics.
#include "tracks.hpp"

#include <atomic>
#include <iostream>
#include <mutex>
#include <thread>

namespace motion
{
// Add a little reflected light to the midtones that disappear at board
// scale. Work only inside coverage, keeping pure shadows and highlights.
void polish(Frame& frame)
{
    for (int y=1; y<frame.n-1; ++y)
        for (int x=1; x<frame.n-1; ++x)
        {
            Pixel& p=frame(x,y);
            if (p.a<=0) continue;
            float l=p.lum()/p.a;
            float gain=1+.24f*square(1-l);
            p.r=std::min(p.a,p.r*gain);
            p.g=std::min(p.a,p.g*gain);
            p.b=std::min(p.a,p.b*gain);
        }
}

// Resolve sampling softness before adding glints and trails. Work from
// unmodified neighbours inside this pose. A pale semi-transparent rim
// may borrow the colour of an adjacent solid pixel, never its coverage.
void finishPose(Frame& frame)
{
    const Frame source=frame;
    for (int y=1; y<frame.n-1; ++y)
        for (int x=1; x<frame.n-1; ++x)
        {
            auto& p=frame(x,y);
            if (p.a<.005f) continue;
            Pixel center{};
            int count=0;
            for (auto q : {source(x-1,y),source(x+1,y),source(x,y-1),source(x,y+1)})
            {
                if (q.a<.965f) continue;
                center=center+q;
                ++count;
            }
            if (!count) continue;
            center=center*(p.a/center.a);
            if (p.a>.99f && count==4)
            {
                // Bounded luminance detail keeps eyes and costume edges
                // readable without sharpening the transparent silhouette.
                float contrast=std::clamp((p.lum()-center.lum())*.32f,-.042f,.042f);
                p.r=std::clamp(p.r+contrast,0.f,p.a);
                p.g=std::clamp(p.g+contrast,0.f,p.a);
                p.b=std::clamp(p.b+contrast,0.f,p.a);
            }
            else if (p.a<.965f)
            {
                float neutral=1-ramp(.12f,.31f,(std::max({p.r,p.g,p.b})-std::min({p.r,p.g,p.b}))/p.a);
                float pale=ramp(.06f,.24f,(p.lum()-center.lum())/p.a);
                float opacity=p.a;
                p=mix(p,center,.84f*neutral*pale*(1-ramp(.62f,.965f,p.a)));
                p.a=opacity;
            }
        }
}

void bake(const fs::path& source, const fs::path& destination, const std::string& name)
{
    const auto split=name.find("-lower-weapon")!=std::string::npos
        ? name.find("-lower-weapon") : name.rfind('-');
    const std::string unitName=split==std::string::npos ? "gloomFairy" : name.substr(0,split);
    const auto action=split==std::string::npos ? "walk" : name.substr(split+1);
    const bool loop=action=="walk" || action=="idle";
    auto poses=keysFor(source,name,unitName,action);
    for (auto& pose : poses) polish(pose);
    const auto art=bayou::client::attackArt(name);
    if (action.starts_with("attack") && !art) throw std::runtime_error("Missing contact data");
    const bool flight=isOneOf(unitName,{"caltheriel","sunSprite","hushkeeper","dukeLanternwing",
        "mourningLight","gloomFairy","princeVesper","nettleStarbright_mounted","archduchessVespara"});
    const bool step=poses.size()==1 && action=="walk";
    const bool fairy=unitName=="sunSprite";
    Track track(poses,loop);
    int count=std::min(loop?30:24,8192/poses.front().n);
    for (;;)
    {
        Frames out;
        for (int f=0; f<count; ++f)
        {
            const float t=float(f)/(loop?count:count-1);
            const float phase=2*pi*t;
            Vec offset{};
            Frame pose=art ? track.pose(attackPose(*art,float(poses.size()-1),t)) :
                track.play(action=="damaged" ? 1-square(1-t)*(.68f+.32f*(1-t)) :
                           action=="killed" ? mix(t,smooth(t),.42f) : t);
            if (loop)
            {
                if (flight) offset.y=std::sin(phase*2)*(action=="walk"?4.f:2.f);
                if (step) offset={2.f*std::sin(phase),-8.f*square(std::sin(phase))};
                if (name=="hiddenCamp-walk" || name=="resistanceCache-walk")
                    offset={1.7f*std::sin(phase),-3.5f*square(std::sin(phase))};
                if (name=="fairyCircle-walk") offset.y=-7.5f*square(std::sin(phase*.5f));
                if (unitName=="echoLantern" && action=="walk") offset.y=-9.f*square(std::sin(phase));
            }
            if (action=="damaged")
            {
                float recoil=ramp(0,.18f,t)*(1-ramp(.18f,.62f,t))-.2f*square(std::sin(pi*ramp(.53f,1,t)));
                offset={-7*recoil,-2*recoil};
            }
            if (art && (art->strike==Strike::Arrow || art->strike==Strike::Powder))
                offset.x=-6*ramp(Contact-.04f,Contact+.04f,t)*(1-ramp(Contact+.06f,.74f,t));
            if (action=="killed" && fairy) offset.y=45*t*t;
            finishPose(pose);
            Stage stage;
            stage.image=placed(pose,Canvas,offset);
            if (art) attack(stage,*art,t);
            if (loop) locomotion(stage,name,t,flight,step);
            if (action=="damaged") damage(stage,t);
            if (action=="killed") death(stage,t,poses.size()==1 || fairy,fairy);
            out.push_back(std::move(stage.image));
        }
        const int fit=8192/cellSize(out);
        if (fit>=count)
        {
            save(destination/(name+".png"),out);
            return;
        }
        count=fit;
    }
}

} // namespace motion

int main(int argc, char** argv)
{
    using namespace motion;
    if (argc<3)
    {
        std::cerr << "Usage: unitmotion source-keys output-directory [name-filter ...]\n";
        return 1;
    }
    fs::path source(argv[1]), destination(argv[2]);
    fs::create_directories(destination);
    if (fs::equivalent(source,destination))
        throw std::invalid_argument("Render into a separate directory, never over source keys");
    std::vector<std::string> names;
    for (const auto& file : fs::directory_iterator(source))
        if (file.path().extension()==".png") names.push_back(file.path().stem().string());
    addMissingTracks(names);
    std::sort(names.begin(),names.end());
    if (std::adjacent_find(names.begin(),names.end())!=names.end())
        throw std::invalid_argument("Duplicate sheet name. Use the original keys as input.");
    if (argc>3)
        std::erase_if(names,[&](const std::string& name) {
            for (int i=3; i<argc; ++i)
                if (name.find(argv[i])!=std::string::npos) return false;
            return true;
        });
    if (names.empty()) return 1;
    std::atomic<size_t> next=0;
    std::atomic<int> errors=0;
    std::mutex log;
    const auto render=[&] {
        for (;;)
        {
            auto i=next++;
            if (i>=names.size()) return;
            try
            {
                bake(source,destination,names[i]);
                std::lock_guard lock(log);
                std::cout << i+1 << "/" << names.size() << "  " << names[i] << std::endl;
            }
            catch (const std::exception& e)
            {
                ++errors;
                std::lock_guard lock(log);
                std::cerr << names[i] << ": " << e.what() << std::endl;
            }
        }
    };
    std::vector<std::jthread> workers;
    for (unsigned i=0; i<std::clamp(std::thread::hardware_concurrency()/2,1u,8u); ++i)
        workers.emplace_back(render);
    workers.clear();
    return errors ? 1 : 0;
}
