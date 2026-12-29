#pragma once

// Offline in-betweening for painted poses. All filtering (including sampling
// transparent edges) is in premultiplied RGBA. Work on ONE square at a time.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace motion
{
constexpr float pi = 3.14159265f;
inline float unit(float x) { return std::clamp(x, 0.f, 1.f); }
inline float smooth(float x) { x = unit(x); return x * x * (3.f - 2.f * x); }
inline float ramp(float a, float b, float x) { return smooth((x - a) / (b - a)); }
inline float square(float x) { return x * x; }
template<class T> T mix(T a, T b, float f) { return a + (b - a) * f; }

struct Vec
{
    float x = 0, y = 0;
    Vec operator+(Vec b) const { return {x+b.x, y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x, y-b.y}; }
    Vec operator*(float f) const { return {x*f, y*f}; }
    float length2() const { return x*x + y*y; }
};

struct Pixel
{
    float r = 0, g = 0, b = 0, a = 0;
    Pixel operator+(Pixel p) const { return {r+p.r, g+p.g, b+p.b, a+p.a}; }
    Pixel operator-(Pixel p) const { return {r-p.r, g-p.g, b-p.b, a-p.a}; }
    Pixel operator*(float f) const { return {r*f,g*f,b*f,a*f}; }
    float lum() const { return .27f*r + .59f*g + .14f*b; }
    void over(Pixel p) { *this = p + (*this)*(1-p.a); }
};

template<class T> struct Grid
{
    int n;
    std::vector<T> data;

    explicit Grid(int side) : n(side), data(side*side) {}
    const T& operator()(int x, int y) const { return data[y*n+x]; }
    T& operator()(int x, int y) { return data[y*n+x]; }
    const T& at(int x, int y) const
    {
        return (*this)(std::clamp(x,0,n-1),std::clamp(y,0,n-1));
    }
    T sample(float x, float y) const
    {
        x = std::clamp(x, 0.f, float(n-1));
        y = std::clamp(y, 0.f, float(n-1));
        int i = std::min(int(x),n-2), j = std::min(int(y),n-2);
        return mix(mix((*this)(i,j),(*this)(i+1,j),x-i),
                   mix((*this)(i,j+1),(*this)(i+1,j+1),x-i), y-j);
    }
};

using Frame = Grid<Pixel>;
inline Pixel read(const Frame& f, float x, float y)
{
    if (x < 0 || y < 0 || x > f.n-1 || y > f.n-1) return {};
    return f.sample(x,y);
}

inline Frame half(const Frame& f)
{
    Frame result((f.n+1)/2);
    for (int y = 0; y < result.n; ++y)
        for (int x = 0; x < result.n; ++x)
            result(x,y) = (f.at(2*x,2*y)+f.at(2*x+1,2*y)+
                           f.at(2*x,2*y+1)+f.at(2*x+1,2*y+1))*.25f;
    return result;
}

inline float distance(Pixel a, Pixel b)
{
    Pixel d = a-b;
    return std::abs(d.a) + .62f*(std::abs(d.r)+std::abs(d.g)+std::abs(d.b));
}

// Measure how far the pose travelled. Small distances are still allocated
// time, so a planted foot or a held anticipation pose is not dropped.
inline float travel(const Frame& a, const Frame& b)
{
    double change = 0, weight = 0;
    for (int i=0; i<int(a.data.size()); i+=3)
    {
        Pixel p=a.data[i], q=b.data[i];
        weight += std::max(p.a,q.a);
        change += distance(p,q);
    }
    return float(change/std::max(weight,1.));
}

// Estimate local correspondence on an overlapping grid. Solve broad motion
// first, then refine limbs and weapons. Neighbour and parent penalties keep
// isolated features from locking onto unrelated details in similar colours.
class Flow
{
    static constexpr int step = 3;
    Grid<Vec> field;
public:
    Vec operator()(float x, float y) const { return field.sample(x/step, y/step); }
    Flow(const Frame& src, const Frame& dst) : field((src.n+step-1)/step+1)
    {
        Grid<Vec> prior(field.n);
        if (src.n>28)
        {
            Flow parent(half(src),half(dst));
            for (int j=0; j<field.n; ++j)
                for (int i=0; i<field.n; ++i)
                    prior(i,j) = parent(i*1.5f-.25f, j*1.5f-.25f)*2;
        }
        field = prior;
        for (int pass : {1,-1})
        {
            for (int row=0; row<field.n; ++row)
                for (int col=0; col<field.n; ++col)
                {
                    const int i = pass==1 ? col : field.n-1-col;
                    const int j = pass==1 ? row : field.n-1-row;
                    const int x = i*step, y = j*step;
                    std::array<Pixel,25> patch;
                    float mass=0;
                    int k=0;
                    for (int v=-4; v<=4; v+=2)
                        for (int u=-4; u<=4; u+=2)
                        {
                            Pixel p = src.at(x+u,y+v);
                            patch[k++] = p;
                            mass+=p.a;
                        }
                    if (mass < .03f) continue;
                    const Vec base = prior(i,j);
                    const Vec left = field.at(i-pass,j);
                    const Vec up = field.at(i,j-pass);
                    const auto cost = [&](int dx, int dy) {
                        Vec d{float(dx),float(dy)};
                        float error = (d-base).length2()*(src.n>28?.063f:.012f)
                            + .036f*(std::min(25.f,(d-left).length2())+std::min(25.f,(d-up).length2()));
                        int index=0;
                        for (int v=-4; v<=4; v+=2)
                            for (int u=-4; u<=4; u+=2)
                                error += std::min(1.25f, distance(patch[index++],dst.at(x+u+dx,y+v+dy)));
                        return error;
                    };
                    int bx=0, by=0;
                    float best=1e6f;
                    const auto test = [&](int dx, int dy) {
                        const float e = cost(dx,dy);
                        if (e < best) { best=e; bx=dx; by=dy; }
                    };
                    for (Vec p : {field(i,j), left, up, base, Vec{}})
                        test(int(std::round(p.x)),int(std::round(p.y)));
                    const int cx=bx, cy=by;
                    const int r = pass<0 ? 1 : src.n>28 ? 2 : 4;
                    for (int v=-r; v<=r; ++v)
                        for (int u=-r; u<=r; ++u)
                            if (u || v) test(cx+u,cy+v);
                    const auto sub = [best](float a, float b) {
                        return std::clamp(.5f*(a-b)/std::max(.01f,a+b-2*best),-.5f,.5f);
                    };
                    field(i,j) = {bx+sub(cost(bx-1,by),cost(bx+1,by)),
                                  by+sub(cost(bx,by-1),cost(bx,by+1))};
                }
        }
        auto filtered=field;
        for (int j=0; j<field.n; ++j)
            for (int i=0; i<field.n; ++i)
            {
                Vec sum{};
                float total=0;
                for (int v=-1; v<=1; ++v)
                    for (int u=-1; u<=1; ++u)
                    {
                        Vec d=field.at(i+u,j+v);
                        float w=1.f/(1.f+.11f*(d-field(i,j)).length2());
                        sum=sum+d*w;
                        total+=w;
                    }
                filtered(i,j)=sum*(1.f/total);
            }
        field=std::move(filtered);
    }
};

// Project correspondences from both poses into the *time of the new frame*.
// Splat vectors, not pixels. This preserves fine texture and a single edge
// even when the source poses overlap or a limb passes in front of the body.
struct Between
{
    Flow forward, backward;
    Between(const Frame& a, const Frame& b) : forward(a,b), backward(b,a) {}

    Frame sample(const Frame& a, const Frame& b, float t) const
    {
        const int n=a.n;
        Grid<Vec> vectors(n/2+2);
        Grid<float> weights(vectors.n);
        const auto project = [&](const Frame& src, const Frame& dst,
                                 const Flow& f, const Flow& rev, float time, float sign) {
            for (int y=0; y<n; ++y)
                for (int x=0; x<n; ++x)
                {
                    Pixel p=src(x,y);
                    if (p.a<.01f) continue;
                    Vec d=f(float(x),float(y));
                    float sx=x+d.x, sy=y+d.y;
                    float mismatch=distance(p,read(dst,sx,sy));
                    float consistency=(d+rev(sx,sy)).length2();
                    float confidence=p.a*(1.12f-time)/
                        (1+2.f*mismatch+.06f*std::min(100.f,consistency));
                    float tx=(x+d.x*time)*.5f, ty=(y+d.y*time)*.5f;
                    int xx=int(tx), yy=int(ty);
                    if (tx<0 || ty<0 || xx>=vectors.n-1 || yy>=vectors.n-1) continue;
                    for (int j=0; j<2; ++j)
                        for (int i=0; i<2; ++i)
                        {
                            float w=confidence*(1-std::abs(xx+i-tx))*(1-std::abs(yy+j-ty));
                            auto& v=vectors(xx+i,yy+j);
                            v=v+d*(w*sign);
                            weights(xx+i,yy+j)+=w;
                        }
                }
        };
        project(a,b,forward,backward,t,1);
        project(b,a,backward,forward,1-t,-1);
        // Spread the measured motion across nearby uncovered background.
        // An abrupt vector change at an outline would resample it twice.
        for (int repeat=0; repeat<4; ++repeat)
        {
            auto oldV=vectors;
            auto oldW=weights;
            for (int y=0; y<vectors.n; ++y)
                for (int x=0; x<vectors.n; ++x)
                {
                    Vec sum{};
                    float total=0;
                    for (int j=-1; j<=1; ++j)
                        for (int i=-1; i<=1; ++i)
                        {
                            float w=float((i?1:2)*(j?1:2))*.0625f;
                            sum=sum+oldV.at(x+i,y+j)*w;
                            total+=oldW.at(x+i,y+j)*w;
                        }
                    vectors(x,y)=sum;
                    weights(x,y)=total;
                }
        }
        Grid<Vec> field(vectors.n);
        for (int y=0; y<vectors.n; ++y)
            for (int x=0; x<vectors.n; ++x)
            {
                const float mass=weights(x,y);
                field(x,y)=vectors(x,y)*(1.f/(.001f+mass));
            }
        // Limit local strain. A motion field that folds over itself gives
        // duplicate hooves on the unicorn and cuts thin spear shafts.
        for (int pass : {1,-1,1,-1})
            for (int j=1; j<field.n; ++j)
                for (int i=1; i<field.n; ++i)
                {
                    int x=pass>0 ? i : field.n-1-i, y=pass>0 ? j : field.n-1-j;
                    auto& d=field(x,y);
                    for (Vec other : {field(x-pass,y),field(x,y-pass)})
                    {
                        Vec diff=d-other;
                        float m=diff.length2();
                        if (m>1.96f) d=d-diff*(.5f-.7f/std::sqrt(m));
                    }
                }
        Frame out(n);
        for (int y=0; y<n; ++y)
            for (int x=0; x<n; ++x)
            {
                const Vec d=field.sample(x*.5f,y*.5f);
                const Pixel p=read(a,x-t*d.x,y-t*d.y);
                const Pixel q=read(b,x+(1-t)*d.x,y+(1-t)*d.y);
                // Trust the nearer drawing at disocclusions instead of
                // leaving two translucent hands or a second weapon.
                const float conflict=std::min(p.a,q.a)<.01f ? 1.f : ramp(.10f,.68f,distance(p,q));
                const float k=mix(smooth(t),ramp(.455f,.505f,t),conflict);
                out(x,y)=mix(p,q,k);
            }
        return out;
    }
};
} // namespace motion
