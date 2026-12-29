#include "client_textures.hpp"

#include "client_config.hpp"
#include "client_ui.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>

namespace bayou::client
{

namespace
{
sf::Image decodeAnimation(const std::string& path)
{
    sf::Image image;
    const auto file = resolveAssetPath(path);
    if (file) (void)image.loadFromFile(*file);
    return image;
}
} // namespace

sf::Texture* AnimationStore::store(const std::string& key, const sf::Image& image)
{
    const auto size = image.getSize();
    const auto cost = static_cast<std::size_t>(size.x) * size.y * 4u;
    constexpr std::size_t budget = 256u * 1024u * 1024u;
    while (!sheets.empty() && (bytes + cost > budget || sheets.size() >= 128))
    {
        const auto oldest = std::min_element(sheets.begin(), sheets.end(),
            [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
        bytes -= oldest->second.bytes;
        sheets.erase(oldest);
    }
    auto texture = std::make_unique<sf::Texture>();
    if (cost == 0 || !texture->loadFromImage(image))
    {
        sheets.emplace(key, Entry{nullptr, 0, ++serial});
        return nullptr;
    }
    texture->setSmooth(true);
    bytes += cost;
    return sheets.emplace(key, Entry{std::move(texture), cost, ++serial}).first->second.texture.get();
}

sf::Texture* AnimationStore::load(const std::string& path)
{
    if (path.empty()) return nullptr;
    if (auto found = sheets.find(path); found != sheets.end())
    {
        found->second.used = ++serial;
        return found->second.texture.get();
    }
    // An immediate action may beat the prefetch. Decode a different key
    // directly rather than blocking on unrelated work.
    if (pending.valid() && decoding == path) return store(path, pending.get());
    return store(path, decodeAnimation(path));
}

void AnimationStore::resetQueue()
{
    queue.clear();
    requested.clear();
}

void AnimationStore::preload(const std::string& path)
{
    // Queue at most one pass over a match's art. Repeated snapshots must
    // never bring an evicted animation straight back into the cache.
    if (!path.empty() && requested.insert(path).second && !sheets.contains(path))
        queue.push_back(path);
}

void AnimationStore::update()
{
    // Decode PNGs off-thread, but perform at most one upload per frame on
    // the render thread with the window's OpenGL context.
    if (pending.valid())
    {
        if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        auto image = pending.get();
        if (requested.contains(decoding)) store(decoding, image);
    }
    while (!queue.empty())
    {
        decoding = std::move(queue.front());
        queue.pop_front();
        if (sheets.contains(decoding)) continue;
        pending = std::async(std::launch::async, decodeAnimation, decoding);
        break;
    }
}

sf::Texture* TextureStore::load(const std::string& assetPath)
{
    const std::string key = assetRelativePath(assetPath);
    if (key.empty())
    {
        return nullptr;
    }

    if (const auto found = cache.find(key); found != cache.end())
    {
        return found->second.get();
    }

    const std::optional<std::filesystem::path> resolvedPath = resolveAssetPath(key);
    auto texture = std::make_shared<sf::Texture>();
    if (!resolvedPath || !texture->loadFromFile(*resolvedPath))
    {
        cache.emplace(key, nullptr);
        return nullptr;
    }

    texture->setSmooth(true);
    sf::Texture* loaded = texture.get();
    cache.emplace(key, std::move(texture));
    return loaded;
}

void drawCoverSprite(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::FloatRect target,
    sf::Color color)
{
    sf::Sprite sprite(texture);
    const sf::Vector2u imageSize = texture.getSize();
    if (imageSize.x == 0 || imageSize.y == 0 ||
        target.size.x <= 0.0f || target.size.y <= 0.0f)
    {
        return;
    }

    const float sourceAspect =
        static_cast<float>(imageSize.x) / static_cast<float>(imageSize.y);
    const float targetAspect = target.size.x / target.size.y;
    sf::Vector2i cropPosition{0, 0};
    sf::Vector2i cropSize{
        static_cast<int>(imageSize.x), static_cast<int>(imageSize.y)};
    if (sourceAspect > targetAspect)
    {
        cropSize.x = std::max(1, static_cast<int>(
            std::lround(static_cast<float>(imageSize.y) * targetAspect)));
        cropPosition.x = (static_cast<int>(imageSize.x) - cropSize.x) / 2;
    }
    else
    {
        cropSize.y = std::max(1, static_cast<int>(
            std::lround(static_cast<float>(imageSize.x) / targetAspect)));
        cropPosition.y = (static_cast<int>(imageSize.y) - cropSize.y) / 2;
    }
    sprite.setTextureRect({cropPosition, cropSize});
    sprite.setScale({
        target.size.x / static_cast<float>(cropSize.x),
        target.size.y / static_cast<float>(cropSize.y)});
    sprite.setColor(color);
    sprite.setPosition(target.position);
    window.draw(sprite);
}

void drawContainSprite(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::FloatRect target,
    sf::Color color,
    bool flipX)
{
    sf::Sprite sprite(texture);
    const sf::Vector2u imageSize = texture.getSize();
    if (imageSize.x == 0 || imageSize.y == 0 || target.size.x <= 0.0f || target.size.y <= 0.0f)
    {
        return;
    }

    const float sourceWidth = static_cast<float>(imageSize.x);
    const float sourceHeight = static_cast<float>(imageSize.y);
    const float scale = std::min(target.size.x / static_cast<float>(imageSize.x),
                                 target.size.y / static_cast<float>(imageSize.y));
    sprite.setScale({flipX ? -scale : scale, scale});
    sprite.setColor(color);
    sprite.setPosition({
        target.position.x + (target.size.x + (flipX ? sourceWidth * scale : -sourceWidth * scale)) * 0.5f,
        target.position.y + (target.size.y - sourceHeight * scale) * 0.5f});
    window.draw(sprite);
}

void drawTextureRectContain(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::IntRect textureRect,
    sf::FloatRect target,
    sf::Color color,
    bool flipX)
{
    sf::Sprite sprite(texture);
    if (texture.getSize().x == 0 || texture.getSize().y == 0 ||
        textureRect.size.x <= 0 || textureRect.size.y <= 0 ||
        target.size.x <= 0.0f || target.size.y <= 0.0f)
    {
        return;
    }

    sprite.setTextureRect(textureRect);
    const float sourceWidth = static_cast<float>(textureRect.size.x);
    const float sourceHeight = static_cast<float>(textureRect.size.y);
    const float scale = std::min(target.size.x / sourceWidth, target.size.y / sourceHeight);
    sprite.setScale({flipX ? -scale : scale, scale});
    sprite.setColor(color);
    sprite.setPosition({
        target.position.x + (target.size.x + (flipX ? sourceWidth * scale : -sourceWidth * scale)) * 0.5f,
        target.position.y + (target.size.y - sourceHeight * scale) * 0.5f});
    window.draw(sprite);
}

namespace
{

// Deterministic scatter. A real RNG would make every captured frame differ and
// every mote pop in at the origin on the first frame; hashing the index instead
// gives a stable, well-spread field that is already correct at t = 0.
float hashUnit(unsigned int seed)
{
    seed = seed * 1664525u + 1013904223u;
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    return static_cast<float>(seed & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
}

void runFullWindowView(sf::RenderWindow& window, const std::function<void(sf::Vector2f)>& body)
{
    const sf::View logicalView = window.getView();
    const sf::Vector2u windowSize = window.getSize();
    const sf::FloatRect viewport = logicalView.getViewport();
    const sf::Vector2f contentSize{
        static_cast<float>(std::max(windowSize.x, 1u)) * viewport.size.x,
        static_cast<float>(std::max(windowSize.y, 1u)) * viewport.size.y};
    sf::View contentView(sf::FloatRect({0.0f, 0.0f}, contentSize));
    contentView.setViewport(viewport);
    window.setView(contentView);
    body(contentSize);
    window.setView(logicalView);
}

} // namespace

void drawVignette(sf::RenderWindow& window, float strength)
{
    runFullWindowView(window, [&](sf::Vector2f fullSize) {
        // Four edge gradients rather than a radial texture: darkening the frame
        // is what stops a full-bleed backdrop from competing with the UI, and
        // the corners double up naturally where the bands overlap.
        const auto band = static_cast<std::uint8_t>(
            std::clamp(std::lround(150.0f * strength), 0L, 255L));
        const sf::Color dark(0, 0, 0, band);
        const sf::Color clear(0, 0, 0, 0);

        const float vertical = fullSize.y * 0.30f;
        const float horizontal = fullSize.x * 0.24f;

        auto gradient = [&](sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d,
                            sf::Color edge) {
            sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
            quad[0] = {a, edge};
            quad[1] = {b, edge};
            quad[2] = {c, clear};
            quad[3] = {d, clear};
            window.draw(quad);
        };

        gradient({0.0f, 0.0f}, {fullSize.x, 0.0f}, {0.0f, vertical}, {fullSize.x, vertical}, dark);
        gradient(
            {0.0f, fullSize.y},
            {fullSize.x, fullSize.y},
            {0.0f, fullSize.y - vertical},
            {fullSize.x, fullSize.y - vertical},
            dark);
        gradient({0.0f, 0.0f}, {0.0f, fullSize.y}, {horizontal, 0.0f}, {horizontal, fullSize.y}, dark);
        gradient(
            {fullSize.x, 0.0f},
            {fullSize.x, fullSize.y},
            {fullSize.x - horizontal, 0.0f},
            {fullSize.x - horizontal, fullSize.y},
            dark);
    });
}

void drawAmbientMotes(
    sf::RenderWindow& window,
    float timeSeconds,
    int count,
    sf::Color color,
    float scale)
{
    if (count <= 0)
    {
        return;
    }

    runFullWindowView(window, [&](sf::Vector2f fullSize) {
        for (int i = 0; i < count; ++i)
        {
            const auto seed = static_cast<unsigned int>(i);
            const float baseX = hashUnit(seed * 3u + 1u);
            const float baseY = hashUnit(seed * 7u + 13u);
            const float speed = 0.010f + hashUnit(seed * 11u + 29u) * 0.028f;
            const float sway = hashUnit(seed * 17u + 41u);
            const float radius = (1.4f + hashUnit(seed * 23u + 53u) * 3.1f) * scale;

            // Drift upward and wrap; the sway keeps the columns from marching.
            float y = baseY - timeSeconds * speed;
            y -= std::floor(y);
            const float x = baseX + std::sin(timeSeconds * (0.32f + sway * 0.5f) + sway * 6.28f) * 0.012f;

            const sf::Vector2f center{
                (x - std::floor(x)) * fullSize.x,
                y * fullSize.y};

            // Twinkle so the field has life even in a still frame.
            const float twinkle =
                0.45f + 0.55f * (0.5f + 0.5f * std::sin(timeSeconds * (1.1f + sway * 1.7f) + sway * 9.4f));
            const auto coreAlpha =
                static_cast<std::uint8_t>(std::clamp(std::lround(color.a * twinkle), 0L, 255L));

            sf::Color halo = color;
            halo.a = static_cast<std::uint8_t>(coreAlpha / 5);
            drawRadialGlow(window, center, radius * 4.2f, halo, 12);

            sf::CircleShape mote(radius, 10);
            mote.setOrigin({radius, radius});
            mote.setPosition(center);
            mote.setFillColor(sf::Color(color.r, color.g, color.b, coreAlpha));
            window.draw(mote);
        }
    });
}

void drawBackdrop(
    sf::RenderWindow& window,
    sf::Texture* backdropTexture,
    std::uint8_t washAlpha,
    float vignetteStrength,
    bool preserveSource)
{
    // The interface owns a fixed 16:9 canvas. Render the art only through that
    // canvas' viewport so non-16:9 windows retain clean pillarbox/letterbox bars
    // instead of leaking the backdrop and ambient effects into them.
    const sf::View logicalView = window.getView();
    const sf::Vector2u windowSize = window.getSize();
    const sf::FloatRect viewport = logicalView.getViewport();
    const sf::Vector2f contentSize{
        static_cast<float>(std::max(windowSize.x, 1u)) * viewport.size.x,
        static_cast<float>(std::max(windowSize.y, 1u)) * viewport.size.y};
    sf::View contentView(sf::FloatRect({0.0f, 0.0f}, contentSize));
    contentView.setViewport(viewport);
    window.setView(contentView);

    if (backdropTexture)
    {
        drawCoverSprite(window, *backdropTexture, {{0.0f, 0.0f}, contentSize});
    }
    else
    {
        sf::RectangleShape fallback(contentSize);
        fallback.setFillColor(sf::Color(9, 17, 19));
        window.draw(fallback);
    }

    if (!preserveSource)
    {
    // Keep the supplied artwork intact in the middle of the frame. The grade
    // is a transparent two-stop film wash: darker at the top for title chrome,
    // lighter through the centre so the example background still reads, and a
    // deeper teal-black at the bottom where dense menus tend to land.
    const auto topAlpha = static_cast<std::uint8_t>(
        std::clamp(std::lround(static_cast<float>(washAlpha) * 0.86f), 0L, 255L));
    const auto bottomAlpha = static_cast<std::uint8_t>(
        std::clamp(std::lround(static_cast<float>(washAlpha) * 0.58f), 0L, 255L));
    sf::VertexArray wash(sf::PrimitiveType::TriangleStrip, 4);
    wash[0] = {{0.0f, 0.0f}, sf::Color(3, 8, 10, topAlpha)};
    wash[1] = {{contentSize.x, 0.0f}, sf::Color(3, 8, 10, topAlpha)};
    wash[2] = {{0.0f, contentSize.y}, sf::Color(3, 8, 10, bottomAlpha)};
    wash[3] = {{contentSize.x, contentSize.y}, sf::Color(3, 8, 10, bottomAlpha)};
    window.draw(wash);

    const float shadeHeight = contentSize.y * 0.18f;
    const auto bottomShadeAlpha = static_cast<std::uint8_t>(
        std::clamp(std::lround(108.0f * (0.55f + vignetteStrength * 0.35f)), 0L, 255L));
    sf::VertexArray bottomShade(sf::PrimitiveType::TriangleStrip, 4);
    bottomShade[0] = {{0.0f, contentSize.y - shadeHeight}, sf::Color(2, 5, 6, 0)};
    bottomShade[1] = {{contentSize.x, contentSize.y - shadeHeight}, sf::Color(2, 5, 6, 0)};
    bottomShade[2] = {{0.0f, contentSize.y}, sf::Color(2, 5, 6, bottomShadeAlpha)};
    bottomShade[3] = {{contentSize.x, contentSize.y}, sf::Color(2, 5, 6, bottomShadeAlpha)};
    window.draw(bottomShade);
    }

    window.setView(logicalView);

    // Every screen wants the edges pulled down: without it a full-bleed
    // backdrop fights the interface for attention at the frame's corners.
    if (!preserveSource)
    {
        drawVignette(window, vignetteStrength);
    }
}

} // namespace bayou::client
