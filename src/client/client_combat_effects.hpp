#pragma once

#include "client_attack_art.hpp"
#include <SFML/Graphics.hpp>

namespace bayou::client
{
struct CombatEffect
{
    const AttackArt* art;
    sf::Vector2f origin;
    sf::Vector2f target;
    float depth;
    float progress;
    bool friendly;
};

// Displace only the actor. The footplate and badge stay on their tile.
sf::Vector2f attackOffset(const AttackArt* art, sf::Vector2f toward, float time, float scale);
void drawCombatEffect(sf::RenderTarget& target, const CombatEffect& effect);
} // namespace bayou::client
