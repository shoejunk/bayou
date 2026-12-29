#pragma once

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <deque>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace bayou::client
{

class TextureStore
{
public:
    sf::Texture* load(const std::string& assetPath);

private:
    std::unordered_map<std::string, std::shared_ptr<sf::Texture>> cache;
};

// Sheet pointers are used for one immediate draw only. Keep their lifetime
// separate from persistent UI textures, which can have long-lived sprites.
class AnimationStore
{
public:
    sf::Texture* load(const std::string& path);
    void resetQueue();
    void preload(const std::string& path);
    void update();

private:
    struct Entry
    {
        std::unique_ptr<sf::Texture> texture;
        std::size_t bytes;
        std::uint64_t used;
    };
    std::unordered_map<std::string, Entry> sheets;
    std::size_t bytes = 0;
    std::uint64_t serial = 0;
    std::deque<std::string> queue;
    std::unordered_set<std::string> requested;
    std::string decoding;
    std::future<sf::Image> pending;

    sf::Texture* store(const std::string& key, const sf::Image& image);
};

void drawCoverSprite(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::FloatRect target,
    sf::Color color = sf::Color::White);
void drawContainSprite(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::FloatRect target,
    sf::Color color = sf::Color::White,
    bool flipX = false);
void drawTextureRectContain(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::IntRect textureRect,
    sf::FloatRect target,
    sf::Color color = sf::Color::White,
    bool flipX = false);
void drawBackdrop(
    sf::RenderWindow& window,
    sf::Texture* backdropTexture,
    std::uint8_t washAlpha = 145,
    float vignetteStrength = 0.85f,
    bool preserveSource = false);
// Darkens the window edges so a full-bleed backdrop stops competing with the
// interface. Draw it after drawBackdrop and before any UI.
void drawVignette(sf::RenderWindow& window, float strength = 1.0f);
// Drifting arcane motes over the backdrop: the cheapest way to stop a static
// screen looking like a screenshot. Deterministic in `timeSeconds`, so a capture
// of the same moment always matches.
void drawAmbientMotes(
    sf::RenderWindow& window,
    float timeSeconds,
    int count = 34,
    sf::Color color = sf::Color(186, 142, 228, 150),
    float scale = 1.0f);

} // namespace bayou::client
