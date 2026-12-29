#pragma once

#include "../shared/game_data.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace bayou::client
{
// Only convert time to a frame number once we know the actual texture size.
// A separately updated asset pack can be newer than both client and catalog.
struct AnimationStrip
{
    int frames;
    int width;
    bool square;

    int frameAt(float progress) const
    {
        return std::min(frames - 1, static_cast<int>(std::clamp(progress, 0.f, 1.f) * frames));
    }
};

inline AnimationStrip animationStrip(unsigned int width, unsigned int height, int declaredFrames)
{
    if (height && width && width % height == 0)
        return {static_cast<int>(width / height), static_cast<int>(height), true};
    // Custom rectangular cells retain the count provided by the card author.
    const int frames = std::max(1, declaredFrames);
    return {frames, static_cast<int>(width / frames), false};
}

struct AnimationEntry
{
    std::string_view path;
    int frames;
};

inline constexpr AnimationEntry UnitAnimations[] = {
#include "unit_animation_frames.inc"
};

inline int packagedFrameCount(std::string_view path)
{
    const auto found = std::lower_bound(
        std::begin(UnitAnimations), std::end(UnitAnimations), path,
        [](const AnimationEntry& entry, std::string_view key) { return entry.path < key; });
    return found != std::end(UnitAnimations) && found->path == path ? found->frames : 0;
}

// The Sharpshooter's gun is a persistent stance. Its fire animation
// starts and ends raised. Only the transform action crosses this boundary.
inline constexpr std::string_view SharpshooterAimed = "characters/goblinSharpshooter_aim.png";
inline constexpr auto RaiseGunSheet = "animations/goblinSharpshooter-aim.png";
inline constexpr auto LowerGunSheet = "animations/goblinSharpshooter-lowerWeapon.png";

inline const char* weaponTransition(const game_data::Piece& before, const game_data::Piece& after)
{
    if (before.state1TokenPath != SharpshooterAimed || after.state1TokenPath != SharpshooterAimed ||
        game_data::pieceUsesState1Token(before) == game_data::pieceUsesState1Token(after)) return nullptr;
    return game_data::pieceUsesState1Token(after) ? RaiseGunSheet : LowerGunSheet;
}

inline constexpr auto AlchemistFlask = "animations/blackthornAlchemist-attack.png";
inline constexpr auto AlchemistHex = "animations/blackthornAlchemist-attack01.png";
inline constexpr auto AlchemistHeal = "animations/blackthornAlchemist-attack02.png";
inline constexpr auto ForemanChop = "animations/blackthornForeman-attack01.png";
inline constexpr auto ForemanLongChop = "animations/blackthornForeman-attack02.png";

inline std::string attackSheetFor(const game_data::Piece& actor, const game_data::Piece& target)
{
    const auto distance = game_data::pieceDistance(actor, target);
    // Only vary these default strips. An explicit replacement from the card
    // editor keeps its own art. Pick once, before either piece is displaced.
    if (actor.attackAnimPath == AlchemistFlask)
    {
        if (actor.owner == target.owner) return AlchemistHeal;
        if (distance == 1) return AlchemistHex;
    }
    if (actor.attackAnimPath == ForemanChop && distance > 1) return ForemanLongChop;
    return actor.attackAnimPath;
}

// Cards and board pieces carry the same six animation fields. Apply this
// locally after deserialization, preserving custom art and the wire format.
template<class Unit>
void bindUnitAnimations(Unit& unit)
{
    std::string_view stem = unit.tokenPath;
    if (stem.starts_with("characters/") && stem.ends_with(".png"))
    {
        stem.remove_prefix(11);
        stem.remove_suffix(4);
        if (stem == "vaelthorn") stem = "vaelorin";
    }
    else
    {
        stem = {};
    }
    const auto bind = [&](std::string& path, int& frames, const char* suffix) {
        if (path.empty() || path == unit.tokenPath)
        {
            // Several old definitions explicitly reuse the static token
            // while others omit the field. Only fill a real packaged slot.
            if (!stem.empty())
            {
                std::string candidate = "animations/";
                candidate.append(stem).append(suffix);
                if (const int count = packagedFrameCount(candidate))
                {
                    path = std::move(candidate);
                    frames = count;
                    return;
                }
            }
            frames = 1;
        }
        else if (const int count = packagedFrameCount(path))
        {
            frames = count;
        }
    };
    bind(unit.walkAnimPath, unit.walkAnimFrames, "-walk.png");
    bind(unit.idleAnimPath, unit.idleAnimFrames, "-idle.png");
    bind(unit.attackAnimPath, unit.attackAnimFrames, "-attack.png");
    bind(unit.damagedAnimPath, unit.damagedAnimFrames, "-damaged.png");
    bind(unit.killedAnimPath, unit.killedAnimFrames, "-killed.png");
    bind(unit.fidgetAnimPath, unit.fidgetAnimFrames, "-fidget.png");
}

inline game_data::GameCard clientGameCard(const card_data::Card& card)
{
    auto result = game_data::toGameCard(card);
    bindUnitAnimations(result);
    return result;
}

inline void bindSnapshotAnimations(game_data::Snapshot& snapshot)
{
    for (auto& piece : snapshot.pieces) bindUnitAnimations(piece);
    for (auto& husk : snapshot.husks) bindUnitAnimations(husk.card);
    for (auto* cards : {&snapshot.hand, &snapshot.foresightChoices, &snapshot.graveyard,
                        &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (auto& card : *cards) bindUnitAnimations(card);
}

struct AnimatedAttack
{
    int actorId = 0;
    const game_data::Piece* target = nullptr; // In the previous snapshot, even on a kill.
    bool friendly = false;
};

// Server and Story snapshots describe the result, not a clip. Require both
// a legal visible target and a change, so clock refreshes never replay a hit.
inline AnimatedAttack animationForAttack(
    const game_data::Snapshot& before, const game_data::Snapshot& after)
{
    const auto updated = [&](int id) -> const game_data::Piece* {
        const auto it = std::find_if(after.pieces.begin(), after.pieces.end(),
            [id](const auto& p) { return p.id == id; });
        return it == after.pieces.end() ? nullptr : &*it;
    };
    std::string_view status = after.status;
    // Command prepends the commander's name to the acting unit's usual message.
    constexpr std::string_view command = " commanded ";
    if (const auto pos = status.find(command); pos != std::string_view::npos)
        status.remove_prefix(pos + command.size());
    for (const auto& actor : before.pieces)
    {
        if (actor.name.empty() || !status.starts_with(actor.name)) continue;
        const auto verb = status.substr(actor.name.size());
        if (!verb.starts_with(" hit ") && !verb.starts_with(" healed ") &&
            !verb.starts_with(" purified ") && !verb.starts_with(" rooted ")) continue;
        const auto* next = updated(actor.id);
        if (!next || (actor.hidden && actor.owner != before.yourPlayer)) continue;
        const bool used = (!actor.hasActed && next->hasActed) ||
            after.relentlessPieceId == actor.id || next->repeatActionIndex != actor.repeatActionIndex ||
            next->repeatActionUses != actor.repeatActionUses ||
            next->row != actor.row || next->column != actor.column ||
            next->actionState != actor.actionState || next->disabledTurns != actor.disabledTurns;
        if (!used) continue;

        for (const auto& target : before.pieces)
        {
            if (target.id == actor.id || (target.hidden && target.owner != before.yourPlayer)) continue;
            const auto* result = updated(target.id);
            if (result && result->health == target.health && result->owner == target.owner &&
                result->row == target.row && result->column == target.column &&
                result->disabledTurns == target.disabledTurns &&
                result->slowTurnsRemaining == target.slowTurnsRemaining &&
                result->rootedTurnsRemaining == target.rootedTurnsRemaining &&
                result->silencedTurnsRemaining == target.silencedTurnsRemaining &&
                result->infestationTitle == target.infestationTitle &&
                result->healingBlocked == target.healingBlocked &&
                result->controlTurnsRemaining == target.controlTurnsRemaining) continue;
            const auto action = game_data::resolvePieceAction(
                before.pieces, before.holes, actor, target.row, target.column);
            if (action.legal && action.attacks && (action.targetId == target.id ||
                std::find(action.targetIds.begin(), action.targetIds.end(), target.id) != action.targetIds.end()))
                return {actor.id, &target, actor.owner == target.owner};
        }
    }
    return {};
}
} // namespace bayou::client
