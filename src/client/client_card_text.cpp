#include "client_card_text.hpp"

#include <algorithm>

namespace bayou::client
{
namespace
{
std::string actionTypeName(const game_data::ActionProfile& action)
{
    const game_data::ActionKind kind = static_cast<game_data::ActionKind>(action.kind);
    const bool ranged = kind == game_data::ActionKind::Ranged;
    const bool healing = action.heal > 0 && action.damage == 0;
    if (ranged)
    {
        if (card_data::actionHasPurify(action.targetFilter) && action.heal==0 && action.damage==0)
            return "Ranged Purify";
        return healing ? "Ranged Heal" : "Ranged Attack";
    }
    if (kind == game_data::ActionKind::Capture)
    {
        return "Capture";
    }
    if (kind == game_data::ActionKind::Hop)
    {
        return action.canAttack ? "Hop Attack" : "Hop";
    }
    if (kind == game_data::ActionKind::Teleport)
    {
        return "Teleport";
    }
    if (kind == game_data::ActionKind::RallyStep)
    {
        return "Rally Step";
    }
    if (kind == game_data::ActionKind::AssaultStep)
    {
        return "Assault Step";
    }
    if (kind == game_data::ActionKind::Tunnel)
    {
        return "Tunnel";
    }
    if (action.canMove)
    {
        if (healing)
        {
            return "Heal Move";
        }
        if (action.damage > 0 || action.canAttack)
        {
            return "Attack Move";
        }
        return "Move";
    }
    return healing ? "Heal" : "Attack";
}

std::string actionMoveIconPath(const game_data::ActionProfile& action)
{
    if (static_cast<game_data::ActionKind>(action.kind) == game_data::ActionKind::RallyStep ||
        static_cast<game_data::ActionKind>(action.kind) == game_data::ActionKind::AssaultStep)
    {
        return "ui/move.png";
    }
    if (static_cast<game_data::ActionKind>(action.kind) == game_data::ActionKind::Hop)
    {
        return "ui/hopping-move.png";
    }
    switch (static_cast<game_data::MovePattern>(action.pattern))
    {
        case game_data::MovePattern::Ortho: return "ui/ortho-move.png";
        case game_data::MovePattern::Diag: return "ui/diagonal-move.png";
        case game_data::MovePattern::Omni: return "ui/omni-move.png";
        case game_data::MovePattern::Jump: return "ui/l-shaped-move.png";
        default: return "ui/move.png";
    }
}

std::string actionMoveTooltipTitle(const game_data::ActionProfile& action)
{
    switch (static_cast<game_data::ActionKind>(action.kind))
    {
        case game_data::ActionKind::Hop: return "Hop";
        case game_data::ActionKind::Teleport: return "Teleport";
        case game_data::ActionKind::RallyStep: return "Rally Step";
        case game_data::ActionKind::AssaultStep: return "Assault Step";
        case game_data::ActionKind::Tunnel: return "Tunnel";
        default: return game_data::movePatternName(action.pattern);
    }
}

std::string actionMoveTooltipText(const game_data::ActionProfile& action)
{
    switch (static_cast<game_data::ActionKind>(action.kind))
    {
        case game_data::ActionKind::Hop:
            return "Jumps over an adjacent piece and lands two squares away.";
        case game_data::ActionKind::Teleport:
            return "Moves directly to any empty square.";
        case game_data::ActionKind::RallyStep:
            return "Teleports to an empty square within the listed minimum and maximum range, adjacent to another friendly unit. Diagonals count.";
        case game_data::ActionKind::AssaultStep:
            return "Teleports to an empty square within the listed minimum and maximum range, adjacent to an enemy unit. Diagonals count.";
        case game_data::ActionKind::Tunnel:
            return "Moves directly from one hole to another.";
        default: break;
    }

    switch (static_cast<game_data::MovePattern>(action.pattern))
    {
        case game_data::MovePattern::Ortho:
            return "This action reaches in straight horizontal or vertical lines.";
        case game_data::MovePattern::Diag:
            return "This action reaches along diagonal lines.";
        case game_data::MovePattern::Omni:
            return "This action reaches in straight or diagonal lines.";
        case game_data::MovePattern::Jump:
            return "This action reaches in an L shape and can jump over pieces.";
        case game_data::MovePattern::Horizontal:
            return "This action reaches horizontally to the left or right.";
        case game_data::MovePattern::Vertical:
            return "This action reaches vertically up or down.";
        default:
            return "This action can reach any square within its listed range.";
    }
}

std::string actionRangeText(const game_data::ActionProfile& action)
{
    return action.minRange > 1
        ? std::to_string(action.minRange) + "-" + std::to_string(action.maxRange)
        : std::to_string(action.maxRange);
}

bool isHiddenCardDetailKey(const std::string& key)
{
    return key == "Deck Limit" || key == "deckLimit" || key == "cost" || key == "heroCost" || key == "health" || key == "attack" || key == "Tax" || key == "tax" ||
        key == "range" || key == "move" || key == "attackingMove" || key == "power" || key == "Power" ||
        key == "transformTurns" || key == "canControl" || key == "growTurns" || key == "abilityUses" || key == "gatherResources" ||
        key == "ability" || key == "Sacrifice" || key == "sacrifice" || key == "summon" || key == "summonUnit" || key == "abilityLabels" ||
        key == game_data::HealingAuraField || key == game_data::CounterstrikeField ||
        key == game_data::SilenceTurnsField ||
        key == "WalkAnimFrames" || key == "IdleAnimFrames" ||
        key == "AttackAnimFrames" || key == "DamagedAnimFrames" || key == "KilledAnimFrames" ||
        key == "transformInto" || key == "rarity" || key == "effect" || key == "target" || key == "rebirth" ||
        key == "movement" || key == "WalkAnim" || key == "IdleAnim" ||
        key == "AttackAnim" || key == "DamagedAnim" || key == "KilledAnim" || key == "Token" ||
        key == "State1Token" ||
        key == "PieceBaseBlue" || key == "PieceBaseRed" || key == "PieceArtStyle" ||
        key == "detail" || key == "Detail";
}

bool actionStateReachable(
    const std::vector<game_data::ActionProfile>& actions,
    std::string_view ability,
    int startState,
    int targetState)
{
    if (startState == targetState)
    {
        return true;
    }
    int stateCount = std::max(startState, targetState) + 1;
    for (const game_data::ActionProfile& action : actions)
    {
        stateCount = std::max(stateCount, action.state + 1);
        stateCount = std::max(stateCount, game_data::actionNextState(action) + 1);
    }
    const std::string normalized = game_data::normalizedAbility(std::string(ability));
    if ((normalized == "transform" || normalized == "dematerialize") &&
        targetState >= 0 && targetState < stateCount)
    {
        return true;
    }
    if (startState < 0 || startState >= stateCount ||
        targetState < 0 || targetState >= stateCount)
    {
        return false;
    }

    std::vector<bool> reached(static_cast<std::size_t>(stateCount), false);
    reached[static_cast<std::size_t>(startState)] = true;
    bool changed = true;
    while (changed)
    {
        changed = false;
        for (const game_data::ActionProfile& action : actions)
        {
            if (action.state < 0 || action.state >= stateCount ||
                !reached[static_cast<std::size_t>(action.state)])
            {
                continue;
            }
            const int nextState = game_data::actionNextState(action);
            if (nextState >= 0 && nextState < stateCount &&
                !reached[static_cast<std::size_t>(nextState)])
            {
                reached[static_cast<std::size_t>(nextState)] = true;
                changed = true;
            }
        }
    }
    return reached[static_cast<std::size_t>(targetState)];
}

std::string actionStateLabel(const game_data::GameCard& card, int state)
{
    if (card.ability == "dematerialize")
    {
        return state == 0 ? "Materialized" : "Hidden";
    }
    if (card.ability == "transform" && card.abilityLabels.size() >= 2 &&
        card.abilityLabels[0] == "Raise Gun" &&
        card.abilityLabels[1] == "Lower Gun")
    {
        return state == 0 ? "Gun lowered" : "Gun raised";
    }
    return "State " + std::to_string(state);
}

} // namespace

std::string cardRarity(const card_data::Card& card)
{
    return game_data::cardRarity(card);
}

std::string cardRarityLabel(const card_data::Card& card)
{
    const std::string rarity = cardRarity(card);
    if (rarity == "token")
    {
        return "Token";
    }
    if (rarity == "starter")
    {
        return "Starter";
    }
    if (rarity == "legendary")
    {
        return "Legendary";
    }
    if (rarity == "uncommon")
    {
        return "Uncommon";
    }
    if (rarity == "rare")
    {
        return "Rare";
    }
    return "Common";
}

sf::Color cardRarityColor(const card_data::Card& card)
{
    const std::string rarity = cardRarity(card);
    if (rarity == "token")
    {
        return sf::Color(143, 220, 205);
    }
    if (rarity == "starter")
    {
        return sf::Color(168, 208, 150);
    }
    if (rarity == "legendary")
    {
        return sf::Color(248, 214, 112);
    }
    if (rarity == "uncommon")
    {
        return sf::Color(113, 211, 145);
    }
    if (rarity == "rare")
    {
        return sf::Color(151, 192, 255);
    }
    return sf::Color(190, 198, 214);
}

std::string cardCostLabel(const card_data::Card& card)
{
    if (game_data::isHeroCard(card))
    {
        return "Hero cost: " + std::to_string(game_data::cardInt(card, "heroCost", 0));
    }
    return "Cost: " + std::to_string(game_data::cardInt(card, "cost", 0)) + " Resources";
}

std::string cardStatLabel(const card_data::Card& card)
{
    const game_data::GameCard gameCard = game_data::toGameCard(card);
    if (card.type == "Unit" || game_data::isHeroCard(card))
    {
        return "Health: " + std::to_string(gameCard.health);
    }

    return "Power: " + std::to_string(gameCard.power) +
        "  Effect: " + gameCard.effect;
}

std::string cardLibraryMeta(const card_data::Card& card)
{
    std::string result = card.type + " / " + cardRarityLabel(card);
    if (game_data::isHeroCard(card))
    {
        result += " / Hero " + std::to_string(game_data::cardInt(card, "heroCost", 0));
    }
    else
    {
        result += " / " + std::to_string(game_data::cardInt(card, "cost", 0)) + " res";
        if (card.type == "Unit")
        {
            result += " / HP " + std::to_string(game_data::cardInt(card, "health", 1));
        }
    }
    return result;
}

std::string joinStrings(const std::vector<std::string>& values, const std::string& separator)
{
    std::string result;
    for (const std::string& value : values)
    {
        if (!result.empty())
        {
            result += separator;
        }
        result += value;
    }
    return result;
}

ActionDescription actionDescription(const game_data::ActionProfile& action, std::size_t index)
{
    ActionDescription description;
    description.name = action.name.empty()
        ? "Action " + std::to_string(index + 1)
        : action.name;
    description.type = actionTypeName(action);
    description.moveIconPath = actionMoveIconPath(action);
    description.moveTooltipTitle = actionMoveTooltipTitle(action);
    description.moveTooltipText = actionMoveTooltipText(action);
    description.range = actionRangeText(action);
    description.damage = std::max(0, action.damage);
    description.heal = std::max(0, action.heal);
    description.stun = std::max(0, action.statusTurns);
    description.slow = std::max(0, action.slow);
    description.cooldown = std::max(0, action.cooldownTurns);
    description.control = std::max(0, action.control);
    description.repeat = std::max(0, action.repeat);
    description.push = std::max(0, action.push);
    description.passThrough = action.passThrough;
    description.clearPath =
        static_cast<game_data::ActionKind>(action.kind) == game_data::ActionKind::Ranged;
    description.pull = action.pull;
    description.lifedrain = action.lifedrain;
    description.roots = card_data::actionAppliesRooted(action.targetFilter);
    description.purify = card_data::actionHasPurify(action.targetFilter);
    description.targetFilter.reserve(action.targetFilter.size());
    for (const std::string& filter : action.targetFilter)
    {
        if (filter == card_data::PurifyActionFlag || filter == card_data::RootedActionFlag) continue;
        description.targetFilter.push_back(
            game_data::normalizedTrait(filter) == "construct"
                ? "Mechanical"
                 : filter);
    }
    description.infest = action.infest;
    return description;
}

DetailRow actionDetailRow(
    const game_data::ActionProfile& action,
    std::size_t index,
    sf::Color color)
{
    return {"", color, actionDescription(action, index)};
}

DetailRows deckEditorCardDetails(const card_data::Card& card)
{
    DetailRows details;
    const game_data::GameCard gameCard = game_data::toGameCard(card);
    const bool hero = game_data::isHeroCard(card);
    const bool unit = card.type == "Unit" || hero;

    if (hero)
    {
        details.push_back({"Rarity: " + cardRarityLabel(card), cardRarityColor(card)});
        details.push_back({"Hero cost: " + std::to_string(game_data::cardInt(card, "heroCost", 0)),
                           sf::Color(248, 214, 112)});
    }
    else
    {
        details.push_back({"Rarity: " + cardRarityLabel(card), cardRarityColor(card)});
        details.push_back({"Cost: " + std::to_string(game_data::cardInt(card, "cost", 0)) + " Resources",
                           sf::Color(150, 210, 235)});
    }
    details.push_back({"Deck limit: " + std::to_string(game_data::cardDeckLimit(card)),
                       sf::Color(248, 214, 112)});

    if (unit)
    {
        if (!card.traits.empty())
        {
            details.push_back({"Traits: " + joinStrings(card.traits, ", "),
                               sf::Color(248, 214, 112)});
        }
        if (!card.keywords.empty())
        {
            details.push_back({"Keywords: " + joinStrings(card.keywords, ", "),
                               sf::Color(146, 206, 226)});
        }
        if (!card.passives.empty())
        {
            details.push_back({"Passives: " + joinStrings(card.passives, ", "), sf::Color(195, 167, 235)});
        }
        if (game_data::hasKeyword(card.passives, "berserk"))
            details.push_back({"Berserk - Gain 1 Power while below full Health.", sf::Color(195, 167, 235)});
        if (game_data::hasKeyword(card.passives, "dive attack"))
            details.push_back({"Dive Attack - Moving attacks deal 1 extra damage from at least two squares away.", sf::Color(195, 167, 235)});
        if (game_data::hasKeyword(card.passives, "timber"))
            details.push_back({"Timber - Deal 1 extra damage to Ancient or Plant targets.", sf::Color(195, 167, 235)});
        if (game_data::hasKeyword(card.passives, "bind"))
        {
            details.push_back({"Bind: adjacent enemies cannot move, including to another adjacent square. Diagonals count. Stationary attacks and abilities remain usable. Defeating the binder permits normal advance if no other Bind remains. External Push and Pull can free a bound unit.",
                               sf::Color(146, 206, 226)});
        }
        if (game_data::hasKeyword(card.passives, "rot aura"))
        {
            details.push_back({"Rot Aura: adjacent enemies cannot regain Health from any source, including Lifedrain. Diagonals count. Ends when this unit leaves play or is no longer adjacent.",
                               sf::Color(146, 206, 226)});
        }
        if (game_data::hasKeyword(card.passives, "bristle"))
        {
            details.push_back({"Bristle: deal 1 damage back when attacked by a non-ranged enemy attack, even if this unit is defeated. Power does not increase this damage.",
                               sf::Color(146, 206, 226)});
        }
        if (game_data::hasKeyword(card.passives, "swarm"))
        {
            details.push_back({"Swarm: +1 Power for each adjacent unit with the same name, on either side. Diagonals count; each large unit counts once. The bonus lasts only while adjacent.",
                               sf::Color(146, 206, 226)});
        }
        details.push_back({"Health: " + std::to_string(gameCard.health), sf::Color(224, 210, 176)});
        if (!hero)
        {
            details.push_back({
                "Deployment: place on a controlled footprint that appears empty. If it contains only opposing hidden pieces, the attempt spends this card and its Resources, creates no Unit, and materializes each piece Disabled for its next owner-turn activation.",
                sf::Color(210, 216, 228)});
        }
        if (gameCard.power > 0)
        {
            details.push_back({"Power: +" + std::to_string(gameCard.power) +
                " to damage dealt (attacks, Counterstrike, and push collisions)",
                sf::Color(248, 214, 112)});
        }
        if (gameCard.tax > 0)
        {
            details.push_back({"Tax: " + std::to_string(gameCard.tax) + " Resources",
                               sf::Color(248, 214, 112)});
        }
        if (gameCard.gatherResources > 0)
        {
            details.push_back({"Gather: +" + std::to_string(gameCard.gatherResources) + " Resources each turn",
                               sf::Color(143, 220, 205)});
        }
        if (gameCard.healingAura > 0)
        {
            details.push_back({"Healing aura: +" + std::to_string(gameCard.healingAura) +
                                   " Health to every other adjacent piece, friend or foe, at owner's turn end",
                               sf::Color(143, 220, 205)});
        }
        if (gameCard.counterstrike > 0)
        {
            details.push_back({"Counterstrike: deal " + std::to_string(game_data::damageWithPower(gameCard.counterstrike, gameCard.power)) +
                                   " damage back when attacked by an adjacent enemy (including diagonals)",
                               sf::Color(224, 210, 176)});
        }
        if (gameCard.transformTurns > 0)
        {
            details.push_back({"Transforms into " + gameCard.transformInto + " after " +
                std::to_string(gameCard.transformTurns) + " controlling-player turn starts",
                sf::Color(210, 180, 105)});
        }
        if (game_data::hasKeyword(gameCard.passives, "rescue"))
            details.push_back({"Rescue: once per round, moves another adjacent ally out of an incoming attack to the first legal empty square clockwise. Stays ready if no square is available.", sf::Color(195, 167, 235)});
        if (game_data::hasKeyword(gameCard.passives, "undying"))
            details.push_back({"Undying: the first time this unit would be defeated, revive it on the board with 1 Health. Once per board lifetime.", sf::Color(190, 214, 154)});
        if (game_data::hasKeyword(gameCard.passives, "chrysalis"))
        {
            details.push_back({gameCard.chrysalisUsed
                ? "Chrysalis: already used this game."
                : "Chrysalis: once per game, leave a Husk on defeat. Any unit occupying it destroys it; return next turn at 1 Health if empty.",
                sf::Color(190, 214, 154)});
        }
        if (!gameCard.rebirthTitle.empty())
        {
            details.push_back({"Rebirth: " + gameCard.rebirthTitle,
                               sf::Color(194, 150, 235)});
        }
        for (bool sacrifice : {false, true})
        {
            const auto abilityCard=game_data::activatedAbilitySource(gameCard,sacrifice);
            const std::string ability = game_data::abilityKind(abilityCard,sacrifice);
            if (ability.empty()) continue;
            std::string abilityText;
            if (ability == "summon")
            {
                abilityText = abilityCard.summonTitle.empty()
                    ? "Ability unavailable: Summon has no Unit defined on this live card"
                    : "Ability: Summon " + abilityCard.summonTitle +
                        " into the square directly in front. If an opposing hidden piece occupies it, the ability is spent, creates no Unit, and materializes that piece Disabled for its next owner-turn activation";
            }
            else if (ability == "dig")
            {
                abilityText = "Ability: Dig a hole on this piece's square";
            }
            else if (ability == "power boost")
            {
                abilityText = "Ability: Power Boost. Give every friendly unit within " + std::to_string(game_data::activatedRange(gameCard, ability.c_str())) + " squares +" + std::to_string(game_data::activatedStrength(gameCard, ability.c_str())) + " Power. Includes diagonals; excludes this unit. Power stacks";
            }
            else if (ability == "corrupt the ground")
            {
                abilityText = "Ability: Corrupt the Ground. Place a Blight in the empty square directly in front. "
                    "It is visible only to its owner and deals " +
                    std::to_string(game_data::activatedStrength(abilityCard, ability.c_str())) +
                    " damage once when an enemy crosses or lands on it. Enemy jumpers trigger it only on landing; "
                    "flyers and friendly units ignore it. A hidden enemy in front is revealed instead, spending the action";
            }
            else if (ability == "blast")
            {
                abilityText = "Ability: Blast. Deal " + std::to_string(game_data::activatedStrength(abilityCard)) +
                    " damage to every other piece within " + std::to_string(game_data::activatedRange(abilityCard)) +
                    " square(s), including allies and hidden pieces. Bodyguards protect as usual";
            }
            else if (ability == "shriek")
            {
                abilityText = "Ability: Shriek. Reveal all hidden units within " + std::to_string(game_data::activatedRange(gameCard, ability.c_str())) +
                    " squares, friend or foe, including this unit if hidden. Includes diagonals and full footprints; revealing alone does not Disable. " +
                    (game_data::activatedStrength(gameCard, ability.c_str()) > 0 ? "Deal " + std::to_string(game_data::activatedStrength(gameCard, ability.c_str())) +
                        " damage to each revealed unit (Bodyguard protection applies)" : "Deals no damage");
            }
            else if (ability == "area heal")
            {
                abilityText = "Ability: Area Heal. Restore " + std::to_string(game_data::activatedStrength(gameCard, ability.c_str())) + " Health to each friendly unit within " +
                    std::to_string(game_data::activatedRange(gameCard, ability.c_str())) + " squares, including this unit. Includes diagonals; each unit heals once";
                if (abilityCard.healFilter) {
                    abilityText += ". Eligible traits or keywords (any): ";
                    if (abilityCard.healFilter->empty()) abilityText += "none";
                    for (std::size_t i = 0; i < abilityCard.healFilter->size(); ++i) {
                        if (i) abilityText += " or ";
                        abilityText += (*abilityCard.healFilter)[i];
                    }
                }
                abilityText += ". Cannot exceed maximum Health; healing prevention applies";
            }
            else if (ability == "weaken") {
                abilityText = "Ability: Weaken. Give each enemy within " + std::to_string(game_data::activatedRange(gameCard, ability.c_str())) +
                    " squares a permanent -" + std::to_string(game_data::activatedStrength(gameCard, ability.c_str())) +
                    " Power negative status. Repeated uses stack; total damage cannot fall below zero";
            }
            else if (ability == "silence")
            {
                abilityText = "Ability: Silence. Current enemies within " + std::to_string(game_data::activatedRange(gameCard, ability.c_str())) + " squares lose activated abilities for " +
                    std::to_string(game_data::activatedDuration(gameCard, ability.c_str())) + " enemy turn(s). A removable negative status; movement, attacks and passives are unaffected";
            }
            else if (ability == "command")
            {
                abilityText = "Ability: Command a ready friendly piece within " + std::to_string(game_data::activatedRange(gameCard, ability.c_str())) + " squares";
                if (abilityCard.commandRestriction && abilityCard.commandRestriction->empty())
                    abilityText = "Ability: Command has no eligible targets (CommandRestriction is blank)";
                else
                    abilityText += game_data::commandTargetQualifier(abilityCard.commandRestriction);
            }
            else if (ability == "raise undead")
            {
                abilityText = "Ability: Raise Undead. Choose any Undead Unit in the graveyard and add it to your hand for free at 1 Health. If it is destroyed again, exile it";
            }
            else if (ability == "swap")
            {
                abilityText = "Ability: Swap. Requires a card in hand. Choose a hand card to discard to the bottom of your deck, then draw up to 2 cards, limited by hand space";
            }
            else if (ability == "dematerialize")
            {
                abilityText = "Ability: cycle between materialized and hidden action states";
            }
            else if (ability == "transform")
            {
                abilityText = "Ability: cycle to the next action state";
            }
            else
            {
                abilityText = "Ability: " + ability;
            }
            if (sacrifice)
            {
                abilityText.replace(0, 7, "Sacrifice");
                abilityText += ". After the effect resolves, this unit is killed";
            }
            details.push_back({
                std::move(abilityText),
                ability == "summon" && abilityCard.summonTitle.empty()
                    ? sf::Color(225, 170, 150)
                    : sf::Color(210, 216, 228)});
        }
        if (gameCard.raisedFromGraveyard)
        {
            details.push_back({
                "Raised: costs 0 Resources, has 1 Health, and is exiled when destroyed",
                sf::Color(194, 150, 235)});
        }
        if (gameCard.actions.empty())
        {
            details.push_back({"Actions: none", sf::Color(225, 170, 150)});
        }
        const bool usesActionStates = std::any_of(
            gameCard.actions.begin(), gameCard.actions.end(),
            [](const game_data::ActionProfile& action) {
                return action.state != 0 ||
                    game_data::actionNextState(action) != action.state;
            });
        const bool hasReachableAction = std::any_of(
            gameCard.actions.begin(), gameCard.actions.end(),
            [&](const game_data::ActionProfile& action) {
                return actionStateReachable(
                    gameCard.actions, gameCard.ability, 0, action.state);
            });
        if (!gameCard.actions.empty() && !hasReachableAction)
        {
            details.push_back({
                "UNUSABLE ACTION DEFINITION: this card deploys in State 0, but no action state is reachable.",
                sf::Color(242, 126, 112)});
        }
        else if (usesActionStates)
        {
            details.push_back({
                "Deploys in " + actionStateLabel(gameCard, 0) +
                    ". Action rows below show when each profile is reachable.",
                sf::Color(210, 216, 228)});
        }
        for (std::size_t i = 0; i < gameCard.actions.size(); ++i)
        {
            const game_data::ActionProfile& action = gameCard.actions[i];
            if (usesActionStates)
            {
                const bool reachable = actionStateReachable(
                    gameCard.actions, gameCard.ability, 0, action.state);
                const int nextState = game_data::actionNextState(action);
                details.push_back({
                    std::string(reachable ? "AVAILABLE IN " :
                        "UNREACHABLE IN THIS CARD DEFINITION - requires ") +
                        actionStateLabel(gameCard, action.state) +
                        (nextState == action.state
                            ? "; remains in this state"
                            : "; after use: " + actionStateLabel(gameCard, nextState)),
                    reachable
                        ? sf::Color(225, 188, 120)
                        : sf::Color(242, 126, 112)});
            }
            game_data::ActionProfile poweredAction = action;
            poweredAction.damage = game_data::damageWithPower(action.damage, gameCard.power);
            details.push_back(actionDetailRow(poweredAction, i));
        }
    }
    else
    {
        const bool unsupportedSpell =
            gameCard.type == "Spell" && !game_data::isSupportedSpellEffect(gameCard);
        if (unsupportedSpell)
        {
            details.push_back({
                "UNAVAILABLE: this Spell has no defined game effect, cannot be played, and is not legal in a deck.",
                sf::Color(242, 126, 112)});
        }
        else
        {
            const std::string effect = game_data::cardStr(card, "effect", "none");
            details.push_back({"Effect: " + (effect == "steam" ? "resources" : effect),
                               sf::Color(224, 210, 176)});
            details.push_back({"Power: " + std::to_string(game_data::cardInt(card, "power", 0)),
                               sf::Color(224, 210, 176)});
            details.push_back({"Target: " + game_data::cardStr(card, "target", "none"),
                               sf::Color(143, 220, 205)});
        }
    }

    for (const card_data::KeyIntPair& item : card.integerValues)
    {
        if (!isHiddenCardDetailKey(item.key))
        {
            details.push_back({item.key + ": " + std::to_string(item.value), sf::Color(190, 198, 214)});
        }
    }
    for (const card_data::KeyStringPair& item : card.stringValues)
    {
        if (!isHiddenCardDetailKey(item.key))
        {
            details.push_back({item.key + ": " + item.value, sf::Color(190, 198, 214)});
        }
    }
    for (const card_data::KeyStringList& item : card.stringLists)
    {
        if (!isHiddenCardDetailKey(item.key))
        {
            details.push_back({item.key + ": " + joinStrings(item.values, ", "), sf::Color(190, 198, 214)});
        }
    }

    return details;
}

} // namespace bayou::client
