#include "client_combat_effects.hpp"
#include "client_board_layout.hpp"

#include <algorithm>
#include <cmath>

namespace bayou::client
{
namespace
{
constexpr float Contact = UnitContactSeconds / AttackAnimationDurationSeconds;

float ease(float start, float end, float time)
{
    const float t = std::clamp((time - start) / (end - start), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

bool melee(const AttackArt* art)
{
    if (!art) return true;
    switch (art->strike)
    {
        case Strike::Cut:
        case Strike::Chop:
        case Strike::Thrust:
        case Strike::Claw:
        case Strike::Bite:
        case Strike::Crush:
        case Strike::Saw:
            return true;
        default:
            return false;
    }
}

sf::Vector2f direction(float radians)
{
    return {std::cos(radians), std::sin(radians)};
}

sf::Color fade(sf::Color color, float opacity)
{
    color.a = static_cast<std::uint8_t>(255.f * std::clamp(opacity, 0.f, 1.f));
    return color;
}

// A tapered stroke with a bright core. All highlights for a hit are batched
// and drawn after both ranks of actors, so a nearer unit cannot hide a hit.
struct Highlights
{
    sf::VertexArray vertices{sf::PrimitiveType::Triangles};

    void ray(sf::Vector2f start, sf::Vector2f end, float width, sf::Color color, float power)
    {
        const auto axis = end - start;
        if (axis.lengthSquared() < .01f || power < .01f) return;
        const auto center = start + axis * .65f;
        const auto side = axis.perpendicular().normalized() * width;
        for (float sign : {-1.f, 1.f})
        {
            vertices.append({start, fade(color, 0.f)});
            vertices.append({center + sign * side, fade(color, .72f * power)});
            vertices.append({center, fade(sf::Color::White, power)});
            vertices.append({center, fade(sf::Color::White, power)});
            vertices.append({center + sign * side, fade(color, .72f * power)});
            vertices.append({end, fade(color, .15f * power)});
        }
    }

    void bloom(sf::Vector2f point, float radius, sf::Color color, float power)
    {
        for (int i = 0; i < 16; ++i)
        {
            vertices.append({point, fade(color, power)});
            vertices.append({point + direction(i * Pi / 8.f) * radius, fade(color, 0.f)});
            vertices.append({point + direction((i + 1) * Pi / 8.f) * radius, fade(color, 0.f)});
        }
    }

    void sparkPath(sf::Vector2f start, sf::Vector2f end, float width, sf::Color color, float power)
    {
        const auto delta = end - start;
        if (delta.lengthSquared() < .01f) return;
        const auto edge = delta.perpendicular().normalized() * width;
        const auto a = fade(color, .68f * power);
        const auto b = fade(sf::Color::White, .84f * power);
        vertices.append({start - edge, a});
        vertices.append({start + edge, a});
        vertices.append({end, b});
        vertices.append({end - edge, a});
        vertices.append({end + edge, a});
        vertices.append({start, b});
    }
};
} // namespace

sf::Vector2f attackOffset(const AttackArt* art, sf::Vector2f toward, float time, float scale)
{
    const float distance = toward.length();
    if (distance < .01f) return {};
    const auto axis = toward / distance;
    const float windup = ease(0.f, .21f, time) - ease(.21f, Contact, time);
    const float strike = ease(.22f, Contact, time) - ease(.51f, .97f, time);
    if (!melee(art))
    {
        const bool recoil = art->strike == Strike::Powder || art->strike == Strike::Arrow;
        return (axis * (recoil ? -3.f : 2.f) * strike - sf::Vector2f{0, 2.f} * windup) * scale;
    }
    const float stride = std::min(18.f * scale, distance * .32f);
    const float echo = art && art->echo > 0
        ? ease(art->echo - .1f, art->echo, time) - ease(art->echo, .97f, time) : 0;
    return axis * stride * (strike - .20f * windup + .24f * echo)
        - sf::Vector2f{0, 3.5f * scale * (ease(.2f, .34f, time) - ease(.34f, .5f, time))};
}

void drawCombatEffect(sf::RenderTarget& target, const CombatEffect& effect)
{
    const auto [art, origin, hit, scale, t, friendly] = effect;
    const auto rgb = friendly ? 0x77ffb6u : art ? art->color : 0xffc579u;
    const sf::Color color((rgb << 8) | 255u);
    Highlights light;
    const auto travel = hit - origin;
    if (t > .20f && t < .56f && travel.lengthSquared() > 1.f &&
        (!melee(art) || travel.length() > 90.f * scale))
    {
        // Lead the target with the tip. The tail retracts after contact.
        const auto head = origin + travel * ease(.20f, Contact, t);
        const auto tail = origin + travel * ease(.25f, .56f, t);
        const float power = 1.f - ease(Contact, .56f, t);
        const auto axis = travel.normalized();
        const auto normal = axis.perpendicular();
        if (art && art->strike == Strike::Shock && !friendly)
        {
            sf::Vector2f last = origin;
            for (int i = 1; i <= 11; ++i)
            {
                const float along = i / 11.f;
                const float kink = std::sin(i * 8.4f + t * 24.f) * 6.f * scale * std::sin(along * Pi);
                const auto point = origin + (head - origin) * along + normal * kink;
                light.sparkPath(last, point, 1.17f * scale, color, power);
                if (i == 5 || i == 8)
                    light.ray(point, point + (axis * 13.f - normal * kink * 2.f) * scale,
                              .8f * scale, color, power * .73f);
                last = point;
            }
        }
        else if (art && art->strike == Strike::Arrow)
        {
            light.ray(tail, head, 1.5f * scale, color, power);
            const auto shaft = axis * std::min(22.f * scale, (head - origin).length());
            light.sparkPath(head - shaft, head, .8f * scale, color, power);
            for (float side : {-1.f, 1.f})
                light.sparkPath(head - shaft * .30f + normal * (side * 3.f * scale),
                                head, .94f * scale, color, power);
        }
        else
        {
            const bool narrow = art && art->strike == Strike::Powder;
            light.ray(tail, head, (narrow ? 1.4f : 2.9f) * scale, color, power);
            light.bloom(head, (narrow ? 4.f : 7.f) * scale, color, .82f * power);
        }
    }

    const auto impact = [&](float start, float end, float size) {
        if (t < start || t >= end) return;
        const float age = (t - start) / (end - start);
        const float power = 1.f - ease(.08f, 1.f, age);
        const float radius = scale * size;
        light.bloom(hit, radius * (14.f + 7.f * age), color, .55f * power * power);
        for (int i = 0; i < 9; ++i)
        {
            const float extent = (i % 2 ? 19.f : 30.f) * radius;
            if (friendly)
            {
                // A restorative cast lifts motes instead of scattering shards.
                const auto p = hit + sf::Vector2f{std::sin(i * 4.3f + age) * 17.f,
                    std::cos(i * 2.5f) * 10.f + 8.f - age * 32.f} * radius;
                light.ray(p + sf::Vector2f{0, 6.f} * radius, p - sf::Vector2f{0, 5.f} * radius,
                          radius * 1.8f, color, power);
            }
            else
            {
                const auto axis = direction(i * 2.f * Pi / 9.f + .12f * (i % 3) + .33f);
                const float reach = .38f + .75f * (1.f - (1.f - age) * (1.f - age));
                const auto drift = sf::Vector2f{0, age * age * 9.f} * radius;
                const auto endPoint = hit + drift + axis * reach * extent;
                light.ray(endPoint - axis * (.46f - .32f * age) * extent, endPoint,
                          radius * (i % 2 ? 1.2f : 2.1f), color, .86f * power);
            }
        }
    };
    impact(Contact, .89f, 1.f);
    if (art && art->echo > 0) impact(art->echo, 1.f, .62f);
    if (light.vertices.getVertexCount() > 0)
        target.draw(light.vertices, sf::BlendAdd);
}
} // namespace bayou::client
