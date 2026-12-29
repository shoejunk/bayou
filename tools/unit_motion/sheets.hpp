#pragma once

#include "motion.hpp"

#include <SFML/Graphics/Image.hpp>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

namespace motion
{
namespace fs = std::filesystem;
using Frames = std::vector<Frame>;

inline Frame tile(const sf::Image& image, int left, int top, int side)
{
    Frame out(side);
    const int width=image.getSize().x;
    for (int y=0; y<side; ++y)
        for (int x=0; x<side; ++x)
        {
            const auto* p=image.getPixelsPtr()+4*((top+y)*width+left+x);
            const float a=p[3]/255.f;
            out(x,y)={p[0]*a/255,p[1]*a/255,p[2]*a/255,a};
        }
    return out;
}

inline Frames strip(const fs::path& path)
{
    sf::Image source(path);
    const int w=source.getSize().x, h=source.getSize().y;
    if (h<1 || w%h) throw std::runtime_error("Expected square cells in "+path.string());
    Frames frames;
    for (int x=0; x<w; x+=h)
        frames.push_back(tile(source,x,0,h));
    return frames;
}

inline Frames atlas(const fs::path& path)
{
    sf::Image source(path);
    if (source.getSize().x != source.getSize().y || source.getSize().x < 4)
        throw std::runtime_error("Expected a square 4x4 atlas in "+path.string());
    // The 1254 px sources have two trailing pixels of transparent margin.
    const int side=source.getSize().x/4;
    Frames frames;
    for (int i=0; i<16; ++i)
    {
        Frame f=tile(source,(i%4)*side,(i/4)*side,side);
        // Ignore faint haze at tile boundaries. A tapered margin is
        // preferable to a hard line where the neighbouring tile begins.
        for (int y=0; y<side; ++y)
            for (int x=0; x<side; ++x)
            {
                auto& p=f(x,y);
                float margin=float(std::min({x,y,side-1-x,side-1-y}));
                p=p*(ramp(1,14,margin)*ramp(.012f,.09f,p.a));
            }
        frames.push_back(std::move(f));
    }
    return frames;
}

// Surface coordinates use the original 256px token registration even when
// wings, extended weapons and particles need a larger transparent square.
inline Frame placed(const Frame& src, int size, Vec offset={}, float scale=1)
{
    Frame result(size);
    for (int y=0; y<size; ++y)
        for (int x=0; x<size; ++x)
        {
            float sx=(x-(size-1)*.5f-offset.x)/scale+(src.n-1)*.5f;
            float sy=(y-(size-1)*.5f-offset.y)/scale+(src.n-1)*.5f;
            result(x,y)=read(src,sx,sy);
        }
    return result;
}

inline int cellSize(const Frames& poses)
{
    int radius=128;
    for (const auto& f : poses)
        for (int y=0; y<f.n; ++y)
            for (int x=0; x<f.n; ++x)
                if (f(x,y).a>=.5f/255)
                    radius=std::max({radius, f.n/2-x+2, f.n/2-y+2, x-f.n/2+3, y-f.n/2+3});
    return radius*2;
}

inline void save(const fs::path& path, const Frames& poses)
{
    int side=cellSize(poses), w=side*int(poses.size());
    if (side>poses.front().n) throw std::runtime_error("Canvas edge reached: "+path.string());
    if (w>8192) throw std::runtime_error("Oversize strip: "+path.string()+" "+std::to_string(w));
    std::vector<std::uint8_t> pixels(size_t(w)*side*4);
    const auto byte=[](float c) { return static_cast<std::uint8_t>(unit(c)*255+.5f); };
    int start=0;
    for (const auto& f : poses)
    {
        const int pad=(f.n-side)/2;
        for (int y=0; y<side; ++y)
            for (int x=0; x<side; ++x)
            {
                Pixel p=f(x+pad,y+pad);
                auto* out=pixels.data()+4*(y*w+start+x);
                out[3]=byte(p.a);
                if (out[3])
                {
                    out[0]=byte(p.r/p.a);
                    out[1]=byte(p.g/p.a);
                    out[2]=byte(p.b/p.a);
                }
            }
        start+=side;
    }
    sf::Image image({unsigned(w),unsigned(side)},pixels.data());
    if (!image.saveToFile(path)) throw std::runtime_error("Failed writing "+path.string());
}

// Resample in order. Allocate a little more of the timeline to big changes
// in pose. For loops include the closing interval, never repeat frame zero.
class Track
{
    const Frames& poses;
    std::vector<float> time{0};
    int cached=-1;
    std::unique_ptr<Between> between;
public:
    Track(const Frames& source, bool loop) : poses(source)
    {
        const int n=int(poses.size());
        float motion=0;
        for (int i=0; i<n-(loop?0:1); ++i)
        {
            const float delta=travel(poses[i],poses[(i+1)%n]);
            float span=std::clamp(std::sqrt(.16f+delta),.45f,1.3f);
            if (loop && i==n-1 && n>1)
            {
                // Some strips end partway through a stride. Give the
                // transition back to the first foot plant room to finish.
                const float typical=motion/(n-1);
                if (delta<.04f) span=.14f;
                else if (delta>1.35f*typical)
                    span*=std::clamp(delta/std::max(.01f,typical),1.4f,2.1f);
            }
            motion+=delta;
            time.push_back(time.back()+span);
        }
    }

    Frame pose(float index)
    {
        index=std::clamp(index,0.f,float(time.size()-1));
        const int a=int(index)%poses.size(), b=(a+1)%poses.size();
        const float t=index-int(index);
        if (t<.035f || a==b) return poses[a];
        if (t>.965f) return poses[b];
        if (cached!=a)
        {
            between=std::make_unique<Between>(poses[a],poses[b]);
            cached=a;
        }
        return between->sample(poses[a],poses[b],t);
    }

    Frame play(float t)
    {
        if (time.size()==1) return poses[0];
        float target=unit(t)*time.back();
        int i=std::clamp(int(std::upper_bound(time.begin(),time.end(),target)-time.begin())-1,
                         0, int(time.size())-2);
        return pose(i+(target-time[i])/(time[i+1]-time[i]));
    }
};
} // namespace motion
