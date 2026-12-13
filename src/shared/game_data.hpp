#pragma once

#include <SFML/Network.hpp>

#include "card_data.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

// Shared tactical-game model used by both the game server (authoritative) and
// the client (rendering / input). Everything here is header-only inline code so
// the two executables stay in sync without an extra module.
namespace game_data
{
constexpr int BoardSize = 8;
constexpr int BoardSquares = BoardSize * BoardSize;

// Deck-building constraints.
constexpr int DeckCardCount = 20;   // non-hero cards
constexpr int MaxCardCopies = 2;
constexpr int MaxHeroCopies = 1;
constexpr const char* DeckLimitField = "Deck Limit";
constexpr const char* AbilityRangeField = "ability range";
constexpr const char* AbilityStrengthField = "ability strength";
constexpr const char* AbilityDurationField = "ability duration";
constexpr const char* HealRangeField = "heal range";
constexpr const char* HealFilterField = "heal filter";
constexpr const char* HealingAuraField = "healing aura";
constexpr const char* CounterstrikeField = "Counterstrike";
constexpr const char* ShriekRangeField = "shriek range";
constexpr const char* ShriekDamageField = "shriek damage";
constexpr const char* SilenceTurnsField = "silenceTurns";
inline int normalizedSilenceTurns(int turns) { return std::max(1, turns); }
constexpr int MinHeroes = 1;
constexpr int MaxHeroes = 4;
constexpr int HeroCostLimit = 100;
constexpr int DamageDisabledTurns = 1;
constexpr std::array<const char*, 9> CardTraitLabels = {
    "Corrupt",
    "Fey",
    "Civilized",
    "Wild",
    "Honorable",
    "Arcane",
    "Mechanical",
    "Undead",
    "Ancient"};

inline std::string normalizedTrait(std::string value)
{
    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
    return value;
}

inline std::string normalizedAbility(std::string value)
{
    const auto notWhitespace = [](unsigned char character) {
        return !std::isspace(character);
    };
    value.erase(
        value.begin(),
        std::find_if(value.begin(), value.end(), notWhitespace));
    value.erase(
        std::find_if(value.rbegin(), value.rend(), notWhitespace).base(),
        value.end());
    return normalizedTrait(std::move(value));
}

inline bool hasKeyword(const std::vector<std::string>& keywords, const std::string& keyword)
{
    const std::string normalizedKeyword = normalizedTrait(keyword);
    return std::any_of(
        keywords.begin(),
        keywords.end(),
        [&](const std::string& candidate) {
            return normalizedTrait(candidate) == normalizedKeyword;
        });
}

inline std::string cardRarity(const card_data::Card& card)
{
    for (const card_data::KeyStringPair& item : card.stringValues)
    {
        if (item.key == "rarity")
        {
            if (item.value == "uncommon" || item.value == "rare" || item.value == "legendary" ||
                item.value == "token" || item.value == "starter")
            {
                return item.value;
            }
            break;
        }
    }
    return "common";
}

inline bool isTokenCard(const card_data::Card& card)
{
    return cardRarity(card) == "token";
}

// Starter-rarity cards are handed out with the starter decks instead of being
// sold as random shop cards.
inline bool isStarterCard(const card_data::Card& card)
{
    return cardRarity(card) == "starter";
}

// Card attribute lookups against the flexible key/value card model.
inline int cardInt(const card_data::Card& card, const std::string& key, int fallback = 0)
{
    for (const card_data::KeyIntPair& item : card.integerValues)
    {
        if (item.key == key)
        {
            return item.value;
        }
    }
    return fallback;
}

inline int cardDeckLimit(const card_data::Card& card)
{
    // "deckLimit" was accepted while this field was being introduced. Keep
    // reading it so older card data does not silently lose its limit.
    int limit = cardInt(card, DeckLimitField, -1);
    if (limit < 0)
    {
        limit = cardInt(
            card,
            "deckLimit",
            card.type == "Hero" ? MaxHeroCopies : MaxCardCopies);
    }
    return std::max(0, limit);
}

inline bool isSupportedSpellEffectName(std::string_view effect)
{
    return effect == "resources" || effect == "steam" ||
        effect == "damage" || effect == "heal";
}

inline std::optional<std::string> deckRulesError(const std::vector<card_data::Card>& cards)
{
    int cardCount = 0;
    int heroCount = 0;
    int heroCost = 0;
    std::unordered_map<std::string, int> used;

    for (const card_data::Card& card : cards)
    {
        if (card.title.empty())
        {
            return "Deck contains a card with no title";
        }
        if (isTokenCard(card))
        {
            return "Token card cannot be in a deck: " + card.title;
        }
        std::string spellEffect;
        if (card.type == "Spell")
        {
            const auto effect = std::find_if(
                card.stringValues.begin(), card.stringValues.end(),
                [](const card_data::KeyStringPair& value) {
                    return value.key == "effect";
                });
            if (effect != card.stringValues.end())
            {
                spellEffect = effect->value;
            }
        }
        if (card.type == "Spell" &&
            !isSupportedSpellEffectName(spellEffect))
        {
            return "Spell has no defined game effect and cannot be in a deck: " +
                card.title;
        }

        const bool isHero = card.type == "Hero";
        const int count = ++used[card.title];
        const int copyLimit = cardDeckLimit(card);
        if (count > copyLimit)
        {
            return "Deck can contain at most " + std::to_string(copyLimit) + " " +
                (isHero ? "copy of hero " : "copies of card ") + card.title;
        }

        if (isHero)
        {
            ++heroCount;
            for (const card_data::KeyIntPair& value : card.integerValues)
            {
                if (value.key == "heroCost")
                {
                    heroCost += value.value;
                    break;
                }
            }
        }
        else
        {
            ++cardCount;
        }
    }

    if (cardCount != DeckCardCount)
    {
        return "Deck must contain exactly " + std::to_string(DeckCardCount) + " non-hero cards";
    }
    if (heroCount < MinHeroes || heroCount > MaxHeroes)
    {
        return "Deck must contain " + std::to_string(MinHeroes) + "-" +
            std::to_string(MaxHeroes) + " heroes";
    }
    if (heroCost > HeroCostLimit)
    {
        return "Hero cost exceeds limit " + std::to_string(HeroCostLimit);
    }

    return std::nullopt;
}

// Hand / resource tuning.
constexpr int StartingHandSize = 4;
constexpr int MaxHandSize = 4;
constexpr int DrawCardResourceCost = 50;
constexpr int MaxDiscardsPerTurn = 1;

enum class Phase : std::uint8_t
{
    HeroPlacement,
    Playing,
    GameOver
};

enum class MovePattern : std::uint8_t
{
    None = 0,
    Ortho = 1,  // rook-like, straight lines
    Diag = 2,   // bishop-like, diagonals
    Omni = 3,   // king/queen-like, all eight directions
    Jump = 4,   // knight-like, fixed L offsets
    Horizontal = 5,
    Vertical = 6
};

enum class ActionKind : std::uint8_t
{
    Slide = 0,
    Ranged = 1,
    Hop = 2,
    Teleport = 3,
    Tunnel = 4,
    Capture = 5,
    RallyStep = 6,
    AssaultStep = 7
};

struct ActionProfile
{
    std::string name;
    std::uint8_t kind = static_cast<std::uint8_t>(ActionKind::Slide);
    std::uint8_t pattern = static_cast<std::uint8_t>(MovePattern::Omni);
    int state = 0;
    int nextState = card_data::DefaultNextState;
    int minRange = 1;
    int maxRange = 1;
    int damage = 0;
    int heal = 0;
    int statusTurns = 0;
    int cooldownTurns = 0;
    int control = 0;
    int repeat = 0;
    bool canMove = true;
    bool canAttack = false;
    bool passThrough = false;
    bool lineOfSight = false;
    int push = 0;
    std::vector<std::string> targetFilter;
    std::string infest;
    bool pull = false;
    bool lifedrain = false;
    int slow = 0;
};

inline int actionNextState(const ActionProfile& action)
{
    return action.nextState == card_data::DefaultNextState ? action.state : action.nextState;
}

inline std::uint8_t parseMovePattern(const std::string& value)
{
    if (value == "ortho")
    {
        return static_cast<std::uint8_t>(MovePattern::Ortho);
    }
    if (value == "diag")
    {
        return static_cast<std::uint8_t>(MovePattern::Diag);
    }
    if (value == "jump")
    {
        return static_cast<std::uint8_t>(MovePattern::Jump);
    }
    if (value == "horizontal")
    {
        return static_cast<std::uint8_t>(MovePattern::Horizontal);
    }
    if (value == "vertical")
    {
        return static_cast<std::uint8_t>(MovePattern::Vertical);
    }
    if (value == "none")
    {
        return static_cast<std::uint8_t>(MovePattern::None);
    }
    return static_cast<std::uint8_t>(MovePattern::Omni);
}

inline std::string movePatternName(std::uint8_t pattern)
{
    switch (static_cast<MovePattern>(pattern))
    {
        case MovePattern::Ortho: return "Orthogonal";
        case MovePattern::Diag: return "Diagonal";
        case MovePattern::Omni: return "Any direction";
        case MovePattern::Jump: return "Knight jump";
        case MovePattern::Horizontal: return "Horizontal";
        case MovePattern::Vertical: return "Vertical";
        default: return "Stationary";
    }
}

inline const std::string* findCardString(const card_data::Card& card, const std::string& key)
{
    for (const card_data::KeyStringPair& item : card.stringValues)
    {
        if (item.key == key)
        {
            return &item.value;
        }
    }
    return nullptr;
}

inline std::string cardStr(const card_data::Card& card, const std::string& key, const std::string& fallback = "")
{
    const std::string* value = findCardString(card, key);
    return value ? *value : fallback;
}

inline std::vector<std::string> cardList(const card_data::Card& card, const std::string& key)
{
    for (const card_data::KeyStringList& item : card.stringLists)
    {
        if (item.key == key)
        {
            return item.values;
        }
    }
    return {};
}

inline std::uint8_t parseActionKind(const std::string& value)
{
    if (value == "ranged")
    {
        return static_cast<std::uint8_t>(ActionKind::Ranged);
    }
    if (value == "hop")
    {
        return static_cast<std::uint8_t>(ActionKind::Hop);
    }
    if (value == "teleport")
    {
        return static_cast<std::uint8_t>(ActionKind::Teleport);
    }
    if (value == "rally step")
    {
        return static_cast<std::uint8_t>(ActionKind::RallyStep);
    }
    if (value == "assault step")
    {
        return static_cast<std::uint8_t>(ActionKind::AssaultStep);
    }
    if (value == "tunnel")
    {
        return static_cast<std::uint8_t>(ActionKind::Tunnel);
    }
    if (value == "capture")
    {
        return static_cast<std::uint8_t>(ActionKind::Capture);
    }
    return static_cast<std::uint8_t>(ActionKind::Slide);
}

inline bool actionLooksLikeAttackingMove(const card_data::Action& action)
{
    return action.state == 0 && action.canMove && action.canAttack;
}

inline bool isHeroCard(const card_data::Card& card)
{
    return card.type == "Hero";
}

inline bool isUnitCard(const card_data::Card& card)
{
    return card.type == "Unit";
}

inline bool isEnchantmentCard(const card_data::Card& card)
{
    return card.type == "Enchantment";
}

// A playable card resolved from a card definition into the values the game uses.
struct GameCard
{
    std::string title;
    std::string type;      // "Unit", "Spell", "Enchantment", or "Hero"
    std::vector<std::string> traits;
    std::vector<std::string> keywords;
    std::vector<std::string> passives;
    std::string tracesMarkerName;
    std::optional<marker_data::Definition> tracesMarker;
    std::string imagePath;
    std::string walkAnimPath;
    std::string idleAnimPath;
    std::string attackAnimPath;
    std::string damagedAnimPath;
    std::string killedAnimPath;
    std::string fidgetAnimPath;
    std::string tokenPath;
    std::string state1TokenPath;
    std::string pieceBaseBluePath;
    std::string pieceBaseRedPath;
    int walkAnimFrames = 4;
    int idleAnimFrames = 4;
    int attackAnimFrames = 1;
    int damagedAnimFrames = 1;
    int killedAnimFrames = 1;
    int fidgetAnimFrames = 1;
    int cost = 1;          // resource cost (units / spells)
    int heroCost = 0;      // hero-cost budget contribution (heroes)
    int health = 1;
    int width = 1;
    int height = 1;
    int attack = 0;
    int attackRange = 0;
    std::uint8_t movePattern = static_cast<std::uint8_t>(MovePattern::None);
    int moveRange = 0;
    bool attackingMove = false;
    std::string effect = "none";  // spell/enchantment modifier: damage, heal, resources, resourceDrain
    std::string target = "none";  // spells: enemy/ally/none; enchantments: player/square/piece
    int power = 0;                // unit damage bonus, or spell/enchantment magnitude
    int tax = 0;                  // passive resources taken from the opponent each owner's turn
    int gatherResources = 0;      // passive resources gained at the start of each owner's turn
    int healingAura = 0;          // health restored to every adjacent piece at the owner's turn end
    int counterstrike = 0;        // damage returned to an adjacent enemy attacker
    std::optional<int> abilityRange, abilityStrength, abilityDuration;
    int healRange = 1;
    std::optional<std::vector<std::string>> healFilter;
    int shriekRange = 1;
    int shriekDamage = 0;
    int silenceTurns = 1;
    bool canControl = true;
    int growTurns = 0;
    int transformTurns = 0;
    std::string transformInto;
    std::vector<ActionProfile> actions;
    std::optional<ability_data::Definition> activatedAbility;
    std::optional<ability_data::Definition> sacrificeAbility;
    std::string ability; // legacy packet projection
    std::optional<std::string> commandRestriction;
    std::string sacrifice;
    std::string summonTitle;
    std::string rebirthTitle;
    std::vector<std::string> abilityLabels;
    int abilityUses = 0;
    // Raise Undead creates a one-health, zero-cost copy. Preserve that origin
    // through hand/deck movement so its next death goes to exile instead of
    // returning to the graveyard.
    bool chrysalisUsed = false; // persists with this card copy for the match
    bool raisedFromGraveyard = false;
};

template <typename T> inline int activatedRange(const T& v, const char* abilityOverride = nullptr)
{
    const std::string ability = abilityOverride ? abilityOverride : v.ability;
    if (v.activatedAbility && (!abilityOverride || v.activatedAbility->kind == abilityOverride)) return v.activatedAbility->range.value_or(v.activatedAbility->kind=="silence"?BoardSize-1:1);
    if (v.abilityRange) return std::max(0, *v.abilityRange);
    if (ability == "area heal") return v.healRange;
    if (ability == "shriek") return v.shriekRange;
    // Legacy Silence was global; preserve it until catalog migration is explicit.
    if (ability == "silence") return BoardSize - 1;
    return 1;
}
template <typename T> inline int activatedStrength(const T& v, const char* abilityOverride = nullptr)
{
    const std::string ability = abilityOverride ? abilityOverride : v.ability;
    if (v.activatedAbility && (!abilityOverride || v.activatedAbility->kind == abilityOverride)) return v.activatedAbility->strength.value_or(v.activatedAbility->kind=="shriek"?0:1);
    return std::max(0, v.abilityStrength.value_or(ability == "shriek" ? v.shriekDamage : 1));
}
template <typename T> inline int activatedDuration(const T& v, const char* abilityOverride = nullptr)
{
    const std::string ability = abilityOverride ? abilityOverride : v.ability;
    if (v.activatedAbility && (!abilityOverride || v.activatedAbility->kind == abilityOverride)) return v.activatedAbility->duration.value_or(1);
    return std::max(1, v.abilityDuration.value_or(ability == "silence" ? v.silenceTurns : 1));
}

// Compatibility input is converted once into a self-contained definition.
// The legacy projections remain for older wire formats and authored fixtures.
template <typename T>
inline std::optional<ability_data::Definition> legacyAbilityDefinition(const T& value, bool sacrifice = false)
{
    ability_data::Definition definition;
    definition.kind = normalizedAbility(sacrifice ? value.sacrifice : value.ability);
    if (!ability_data::supportedKind(definition.kind)) return std::nullopt;
    definition.range = value.abilityRange.value_or(definition.kind == "area heal" ? value.healRange :
        definition.kind == "shriek" ? value.shriekRange : definition.kind == "silence" ? BoardSize-1 : 1);
    definition.strength = value.abilityStrength.value_or(definition.kind == "shriek" ? value.shriekDamage : 1);
    definition.duration = value.abilityDuration.value_or(definition.kind == "silence" ? value.silenceTurns : 1);
    definition.targetFilter = value.healFilter;
    definition.commandRestriction = value.commandRestriction;
    definition.summonTitle = value.summonTitle;
    definition.initialUses = std::max(-1, value.abilityUses);
    int count = std::max(1, static_cast<int>(value.abilityLabels.size()));
    if (definition.kind == "transform" || definition.kind == "dematerialize") {
        count=1;
        for (const auto& action : value.actions) count = std::max({count, action.state+1, actionNextState(action)+1});
    }
    for (int i=0; i<count; ++i)
        definition.states.push_back({i, (i+1)%count,
            value.abilityLabels.empty() ? std::string() : value.abilityLabels[i%value.abilityLabels.size()]});
    return definition;
}

template <typename T>
inline std::optional<ability_data::Definition> abilityDefinition(const T& value, bool sacrifice = false)
{
    const auto& definition = sacrifice ? value.sacrificeAbility : value.activatedAbility;
    return definition ? definition : legacyAbilityDefinition(value, sacrifice);
}

template <typename T>
inline std::string abilityKind(const T& value, bool sacrifice = false)
{
    const auto& definition = sacrifice ? value.sacrificeAbility : value.activatedAbility;
    return definition ? definition->kind : normalizedAbility(sacrifice ? value.sacrifice : value.ability);
}

template <typename T>
inline void applyAbilityDefinition(T& value, const ability_data::Definition& definition)
{
    value.activatedAbility = definition;
    value.ability = definition.kind;
    value.abilityRange = definition.range;
    value.abilityStrength = definition.strength;
    value.abilityDuration = definition.duration;
    value.healRange = definition.range.value_or(1);
    value.shriekRange = definition.range.value_or(1);
    value.shriekDamage = definition.strength.value_or(0);
    value.silenceTurns = definition.duration.value_or(1);
    value.healFilter = definition.targetFilter;
    value.commandRestriction = definition.commandRestriction;
    if (definition.kind == "summon" && !hasKeyword(value.passives,"trail")) value.summonTitle = definition.summonTitle;
    value.abilityLabels.clear();
    int count=0; for (const auto& state : definition.states) count=std::max(count,state.state+1);
    if (std::any_of(definition.states.begin(),definition.states.end(),[](const auto& state) { return !state.label.empty(); })) {
        value.abilityLabels.resize(count);
        for (const auto& state : definition.states) value.abilityLabels[state.state]=state.label;
    }
}

inline GameCard toGameCard(const card_data::Card& card)
{
    GameCard g;
    g.title = card.title;
    g.type = card.type;
    g.traits = card.traits;
    g.keywords = card.keywords;
    g.passives = card.passives;
    g.tracesMarkerName = card.tracesMarkerName;
    g.tracesMarker = card.tracesMarker;
    g.imagePath = card.imagePath;
    g.walkAnimPath = cardStr(card, "WalkAnim");
    g.idleAnimPath = cardStr(card, "IdleAnim");
    g.attackAnimPath = cardStr(card, "AttackAnim");
    g.damagedAnimPath = cardStr(card, "DamagedAnim");
    g.killedAnimPath = cardStr(card, "KilledAnim");
    g.fidgetAnimPath = cardStr(card, "FidgetAnim");
    g.tokenPath = cardStr(card, "Token");
    g.state1TokenPath = cardStr(card, "State1Token");
    g.pieceBaseBluePath = cardStr(card, "PieceBaseBlue");
    g.pieceBaseRedPath = cardStr(card, "PieceBaseRed");
    g.walkAnimFrames = std::max(1, cardInt(card, "WalkAnimFrames", 4));
    g.idleAnimFrames = std::max(1, cardInt(card, "IdleAnimFrames", g.walkAnimFrames));
    g.attackAnimFrames = std::max(1, cardInt(card, "AttackAnimFrames", 1));
    g.damagedAnimFrames = std::max(1, cardInt(card, "DamagedAnimFrames", 1));
    g.killedAnimFrames = std::max(1, cardInt(card, "KilledAnimFrames", 1));
    g.fidgetAnimFrames = std::max(1, cardInt(card, "FidgetAnimFrames", 1));
    g.cost = cardInt(card, "cost", 1);
    g.heroCost = cardInt(card, "heroCost", 0);
    g.health = cardInt(card, "health", 1);
    g.width = std::clamp(cardInt(card, "width", 1), 1, BoardSize);
    g.height = std::clamp(cardInt(card, "height", 1), 1, BoardSize);
    g.effect = cardStr(card, "effect", "none");
    g.target = cardStr(card, "target", "none");
    g.power = cardInt(card, "Power", cardInt(card, "power", 0));
    g.tax = std::max(0, cardInt(card, "Tax", cardInt(card, "tax", 0)));
    g.gatherResources = std::max(0, cardInt(card, "gatherResources", 0));
    g.healingAura = std::max(0, cardInt(card, HealingAuraField, 0));
    g.counterstrike = std::max(0, cardInt(card, CounterstrikeField, 0));
    g.healRange = std::clamp(cardInt(card, HealRangeField, 1), 0, BoardSize - 1);
    for (const auto& list : card.stringLists)
        if (list.key == HealFilterField) {
            g.healFilter = list.values;
            for (auto& trait : *g.healFilter) trait = normalizedAbility(trait);
            break;
        }
    g.shriekRange = std::max(0, cardInt(card, ShriekRangeField, cardInt(card, "shriekRange", 1)));
    g.shriekDamage = std::max(0, cardInt(card, ShriekDamageField, cardInt(card, "shriekDamage", 0)));
    g.silenceTurns = normalizedSilenceTurns(cardInt(card, SilenceTurnsField, 1));
    for (const auto& field : card.integerValues) {
        if (field.key == AbilityRangeField) g.abilityRange = std::max(0, field.value);
        if (field.key == AbilityStrengthField) g.abilityStrength = std::max(0, field.value);
        if (field.key == AbilityDurationField) g.abilityDuration = std::max(1, field.value);
    }
    g.canControl = cardInt(card, "canControl", 1) != 0;
    g.growTurns = cardInt(card, "growTurns", 0);
    g.transformTurns = std::max(0, cardInt(card, "transformTurns", 0));
    g.transformInto = cardStr(card, "transformInto");
    g.ability = normalizedAbility(cardStr(card, "ability"));
    if (const std::string* restriction = findCardString(card, "CommandRestriction"))
        g.commandRestriction = normalizedAbility(*restriction);
    g.sacrifice = normalizedAbility(cardStr(card, "Sacrifice", cardStr(card, "sacrifice")));
    if (!card.abilityReferencesExplicit && (g.title == "Maggie Mudroot" || g.title == "Old Mangletooth"))
    {
        g.ability = "raise undead";
    }
    g.summonTitle = cardStr(card, "summon");
    if (g.summonTitle.empty())
    {
        g.summonTitle = cardStr(card, "summonUnit");
    }
    g.rebirthTitle = cardStr(card, "rebirth");
    g.abilityLabels = cardList(card, "abilityLabels");
    g.abilityUses = cardInt(card, "abilityUses", 0);

    for (std::size_t i = 0; i < card.actions.size(); ++i)
    {
        const card_data::Action& definition = card.actions[i];
        ActionProfile action;
        action.name = i < card.actionDisplayNames.size() && !card.actionDisplayNames[i].empty()
            ? card.actionDisplayNames[i]
            : definition.name;
        action.state = definition.state;
        action.nextState = card_data::actionNextState(definition);
        action.kind = parseActionKind(definition.kind);
        action.pattern = parseMovePattern(definition.pattern);
        action.minRange = definition.minRange;
        action.maxRange = definition.maxRange;
        action.damage = std::max(0, definition.damage);
        action.heal = std::max(0, definition.heal);
        action.canMove = definition.canMove;
        action.canAttack = definition.canAttack;
        action.passThrough = definition.passThrough;
        action.lineOfSight = definition.lineOfSight;
        action.statusTurns = definition.statusTurns;
        action.cooldownTurns = definition.cooldownTurns;
        action.control = std::max(0, definition.control);
        action.repeat = std::max(0, definition.repeat);
        action.push = std::max(0, definition.push);
        action.targetFilter = definition.targetFilter;
        action.infest = definition.infest;
        action.pull = definition.pull;
        action.lifedrain = definition.lifedrain;
        action.slow = std::max(0, definition.slow);
        g.actions.push_back(action);
        if (actionLooksLikeAttackingMove(definition))
        {
            g.attackingMove = true;
        }
    }
    if (g.actions.empty() && (g.type == "Unit" || g.type == "Hero"))
    {
        const std::uint8_t legacyPattern = parseMovePattern(cardStr(card, "movement", "omni"));
        const int legacyMove = cardInt(card, "move", 1);
        const int legacyAttack = cardInt(card, "attack", 0);
        const int legacyRange = cardInt(card, "range", 1);
        if (legacyMove > 0)
        {
            ActionProfile moveAction;
            moveAction.name = g.title + " Move";
            moveAction.pattern = legacyPattern;
            moveAction.maxRange = legacyMove;
            moveAction.damage = 0;
            moveAction.canMove = true;
            moveAction.canAttack = false;
            g.actions.push_back(moveAction);
        }
        if (legacyAttack > 0)
        {
            ActionProfile attackAction;
            attackAction.name = g.title + " Attack";
            attackAction.kind = static_cast<std::uint8_t>(ActionKind::Ranged);
            attackAction.pattern = static_cast<std::uint8_t>(MovePattern::Omni);
            attackAction.maxRange = std::max(1, legacyRange);
            attackAction.damage = legacyAttack;
            attackAction.canMove = false;
            attackAction.canAttack = true;
            attackAction.lineOfSight = true;
            g.actions.push_back(attackAction);
        }
    }

    bool foundMoveAction = false;
    bool foundAttackAction = false;
    for (const ActionProfile& action : g.actions)
    {
        if (!foundMoveAction && action.canMove)
        {
            g.movePattern = action.pattern;
            g.moveRange = action.maxRange;
            foundMoveAction = true;
        }
        if (action.canAttack && (!foundAttackAction || action.damage > g.attack))
        {
            g.attack = action.damage;
            g.attackRange = action.maxRange;
            foundAttackAction = true;
        }
    }
    if (card.abilityReferencesExplicit) {
        if (!card.activatedAbility && ability_data::supportedKind(g.ability)) g.ability.clear();
        if (!card.sacrificeAbility && ability_data::supportedKind(g.sacrifice)) g.sacrifice.clear();
    }
    g.activatedAbility = card.activatedAbility;
    g.sacrificeAbility = card.sacrificeAbility;
    if (g.activatedAbility) { applyAbilityDefinition(g, *g.activatedAbility); g.abilityUses=g.activatedAbility->initialUses; }
    if (g.sacrificeAbility) g.sacrifice=g.sacrificeAbility->kind;
    return g;
}

// Keep old card databases playable while the displayed/gameplay name is
// Resources. New cards should use effect=resources.
inline bool isResourcesEffect(const GameCard& card)
{
    return card.effect == "resources" || card.effect == "steam";
}

// Spell resolution is intentionally a closed set. A catalog row with a Spell
// type but no implemented effect must remain unplayable instead of charging
// its cost and silently doing nothing.
inline bool isSupportedSpellEffect(const GameCard& card)
{
    return isSupportedSpellEffectName(card.effect);
}

inline bool isEnchantmentCard(const GameCard& card)
{
    return card.type == "Enchantment";
}

enum class EnchantmentTarget : std::uint8_t
{
    Player,
    Square,
    Piece
};

// A card-created attachment. It remains in the match until its attached piece
// leaves play (player and square attachments last for the rest of the match).
// Keeping the modifier name and magnitude data-driven makes it possible to add
// more modifier hooks without changing the card or snapshot format again.
struct Enchantment
{
    int id = 0;
    int owner = 0;
    std::string title;
    std::string imagePath;
    std::string effect;
    int power = 0;
    std::uint8_t target = static_cast<std::uint8_t>(EnchantmentTarget::Player);
    int targetPlayer = 0;
    int targetRow = -1;
    int targetColumn = -1;
    int targetPieceId = 0;
};

inline int pieceEnchantmentDamageBonus(
    const std::vector<Enchantment>& enchantments,
    int pieceId)
{
    int bonus = 0;
    for (const Enchantment& enchantment : enchantments)
    {
        if (enchantment.target == static_cast<std::uint8_t>(EnchantmentTarget::Piece) &&
            enchantment.targetPieceId == pieceId && enchantment.effect == "damage")
        {
            bonus += enchantment.power;
        }
    }
    return std::max(0, bonus);
}

inline int squareEnchantmentResourceBonus(
    const std::vector<Enchantment>& enchantments,
    const std::array<std::uint8_t, BoardSquares>& control,
    int playerNumber)
{
    int bonus = 0;
    for (const Enchantment& enchantment : enchantments)
    {
        if (enchantment.target != static_cast<std::uint8_t>(EnchantmentTarget::Square) ||
            enchantment.effect != "resources" ||
            enchantment.targetRow < 0 || enchantment.targetRow >= BoardSize ||
            enchantment.targetColumn < 0 || enchantment.targetColumn >= BoardSize)
        {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(
            enchantment.targetRow * BoardSize + enchantment.targetColumn);
        if (control[index] == playerNumber)
        {
            bonus += enchantment.power;
        }
    }
    return std::max(0, bonus);
}

inline int playerEnchantmentResourceDrain(
    const std::vector<Enchantment>& enchantments,
    int playerNumber)
{
    int drain = 0;
    for (const Enchantment& enchantment : enchantments)
    {
        if (enchantment.target == static_cast<std::uint8_t>(EnchantmentTarget::Player) &&
            enchantment.targetPlayer == playerNumber && enchantment.effect == "resourceDrain")
        {
            drain += enchantment.power;
        }
    }
    return std::max(0, drain);
}

// A unit / hero standing on the board.
struct Piece
{
    int id = 0;
    int owner = 0;  // 1 or 2
    int originalOwner = 0; // nonzero while temporarily controlled by another player
    int row = 0;
    int column = 0;
    std::string name;
    std::vector<std::string> traits;
    std::vector<std::string> keywords;
    std::vector<std::string> passives;
    std::string tracesMarkerName;
    std::optional<marker_data::Definition> tracesMarker;
    std::string imagePath;
    std::string walkAnimPath;
    std::string idleAnimPath;
    std::string attackAnimPath;
    std::string damagedAnimPath;
    std::string killedAnimPath;
    std::string fidgetAnimPath;
    std::string tokenPath;
    std::string state1TokenPath;
    std::string pieceBaseBluePath;
    std::string pieceBaseRedPath;
    int walkAnimFrames = 4;
    int idleAnimFrames = 4;
    int attackAnimFrames = 1;
    int damagedAnimFrames = 1;
    int killedAnimFrames = 1;
    int fidgetAnimFrames = 1;
    int maxHealth = 1;
    int health = 1;
    int tax = 0;
    int gatherResources = 0;
    int healingAura = 0;
    int counterstrike = 0;
    std::optional<int> abilityRange, abilityStrength, abilityDuration;
    int healRange = 1;
    std::optional<std::vector<std::string>> healFilter;
    int shriekRange = 1;
    int shriekDamage = 0;
    int silenceTurns = 1;
    int weakenedPower = 0; // permanent, removable negative Power status; stacks
    bool powerIncludesModifiers = false; // view snapshots already contain effective Power
    // Negative Silence status; suppresses activated buttons, never passive effects.
    int silencedTurnsRemaining = 0;
    int silencedExpiryPlayer = 0; // affected enemy-player turn-end clock
    // View-only facts include effects of concealed sources without revealing them.
    bool abilitySilenced = false;
    bool healingBlocked = false;
    int power = 0;
    int width = 1;
    int height = 1;
    int attack = 0;
    int attackRange = 1;
    std::uint8_t movePattern = static_cast<std::uint8_t>(MovePattern::Omni);
    int moveRange = 1;
    bool attackingMove = false;
    bool canControl = true;
    int growTurnsRemaining = 0;
    int transformTurnsRemaining = -1; // -1 disables the timer; 0 awaits a valid replacement
    std::string transformInto;
    int disabledTurns = 0;
    int sleepTurnsRemaining = 0;
    int rootedTurnsRemaining = 0; // ticks at the end of the affected owner's turn
    int slowTurnsRemaining = 0;
    bool movedThisTurn = false;
    int controlTurnsRemaining = 0;
    std::string infestationTitle;
    int infestationOwner = 0;
    std::vector<ActionProfile> actions;
    int actionState = 0;
    int repeatActionIndex = -1;
    int repeatActionState = 0;
    int repeatActionUses = 0;
    std::optional<ability_data::Definition> activatedAbility;
    std::optional<ability_data::Definition> sacrificeAbility;
    std::string ability; // legacy packet projection
    std::optional<std::string> commandRestriction;
    std::string sacrifice;
    bool sacrificePending = false;
    std::string summonTitle;
    std::string rebirthTitle;
    std::vector<std::string> abilityLabels;
    int abilityUses = 0;
    bool hidden = false;
    bool isHero = false;
    bool hasActed = false;
    bool interceptUsedThisTurn = false;
    bool dashRescueUsedThisRound = false;
    bool chrysalisUsed = false; // persists with this card copy for the match
    bool raisedFromGraveyard = false;
    int sacrificeAbilityUses = 0;
    bool undyingUsed = false; // lifetime of this board piece, never carried by a card
};

// Power augments each damage event, never healing or a non-damaging effect.
inline int damageWithPower(int damage, int power)
{
    if (damage <= 0) return 0;
    return static_cast<int>(std::clamp<std::int64_t>(
        static_cast<std::int64_t>(damage) + power, 0, std::numeric_limits<int>::max()));
}

inline bool pieceUsesState1Token(const Piece& piece)
{
    return piece.actionState == 1 && !piece.state1TokenPath.empty();
}

inline const std::string& pieceTokenPathForState(const Piece& piece)
{
    return pieceUsesState1Token(piece) ? piece.state1TokenPath : piece.tokenPath;
}

inline void populatePieceFromCard(Piece& piece, const GameCard& card, bool isHero)
{
    piece.name = card.title;
    piece.traits = card.traits;
    piece.keywords = card.keywords;
    piece.passives = card.passives;
    piece.tracesMarkerName = card.tracesMarkerName;
    piece.tracesMarker = card.tracesMarker;
    piece.imagePath = card.imagePath;
    piece.walkAnimPath = card.walkAnimPath;
    piece.idleAnimPath = card.idleAnimPath;
    piece.attackAnimPath = card.attackAnimPath;
    piece.damagedAnimPath = card.damagedAnimPath;
    piece.killedAnimPath = card.killedAnimPath;
    piece.fidgetAnimPath = card.fidgetAnimPath;
    piece.tokenPath = card.tokenPath;
    piece.state1TokenPath = card.state1TokenPath;
    piece.pieceBaseBluePath = card.pieceBaseBluePath;
    piece.pieceBaseRedPath = card.pieceBaseRedPath;
    piece.walkAnimFrames = card.walkAnimFrames;
    piece.idleAnimFrames = card.idleAnimFrames;
    piece.attackAnimFrames = card.attackAnimFrames;
    piece.damagedAnimFrames = card.damagedAnimFrames;
    piece.killedAnimFrames = card.killedAnimFrames;
    piece.fidgetAnimFrames = card.fidgetAnimFrames;
    piece.maxHealth = card.health;
    piece.health = card.health;
    piece.tax = card.tax;
    piece.gatherResources = card.gatherResources;
    piece.healingAura = card.healingAura;
    piece.counterstrike = card.counterstrike;
    piece.abilityRange = card.abilityRange;
    piece.abilityStrength = card.abilityStrength;
    piece.abilityDuration = card.abilityDuration;
    piece.healRange = card.healRange;
    piece.healFilter = card.healFilter;
    piece.shriekRange = std::max(0, card.shriekRange);
    piece.shriekDamage = std::max(0, card.shriekDamage);
    piece.silenceTurns = normalizedSilenceTurns(card.abilityDuration.value_or(card.silenceTurns));

    piece.weakenedPower = 0; piece.powerIncludesModifiers = false;
    piece.silencedTurnsRemaining = piece.silencedExpiryPlayer = 0;
    piece.abilitySilenced = false;
    piece.healingBlocked = false;
    piece.power = std::max(0, card.power);
    piece.width = card.width;
    piece.height = card.height;
    piece.attack = card.attack;
    piece.attackRange = card.attackRange;
    piece.movePattern = card.movePattern;
    piece.moveRange = card.moveRange;
    piece.attackingMove = card.attackingMove;
    piece.canControl = card.canControl;
    piece.growTurnsRemaining = card.growTurns;
    piece.transformTurnsRemaining = card.transformTurns > 0 ? card.transformTurns : -1;
    piece.transformInto = card.transformInto;
    piece.actions = card.actions;
    piece.activatedAbility = card.activatedAbility;
    piece.sacrificeAbility = card.sacrificeAbility;
    piece.sacrificeAbilityUses = card.sacrificeAbility ? card.sacrificeAbility->initialUses : card.abilityUses;
    piece.ability = card.activatedAbility ? card.activatedAbility->kind : normalizedAbility(card.ability);
    piece.commandRestriction = card.commandRestriction;
    piece.sacrifice = card.sacrificeAbility ? card.sacrificeAbility->kind : normalizedAbility(card.sacrifice);
    piece.sacrificePending = false;
    piece.summonTitle = card.summonTitle;
    piece.rebirthTitle = card.rebirthTitle;
    piece.abilityLabels = card.abilityLabels;
    piece.abilityUses = card.activatedAbility ? card.activatedAbility->initialUses : card.abilityUses;
    piece.undyingUsed = false;
    piece.chrysalisUsed = card.chrysalisUsed;
    piece.raisedFromGraveyard = card.raisedFromGraveyard;
    piece.isHero = isHero;
}

inline int disabledTurnsForDamage(int damage, int statusTurns)
{
    return std::max(statusTurns, damage > 0 ? DamageDisabledTurns : 0);
}

inline void applyDamageStatus(Piece& target, int damage, int statusTurns)
{
    if (damage > 0)
    {
        target.sleepTurnsRemaining = std::max(target.sleepTurnsRemaining, 1);
    }
    target.disabledTurns = std::max(target.disabledTurns, disabledTurnsForDamage(damage, statusTurns));
}

inline void applyActionDamage(Piece& target, int damage, int statusTurns)
{
    const int positiveDamage = std::max(0, damage);
    target.health -= positiveDamage;
    applyDamageStatus(target, positiveDamage, statusTurns);
}

inline int pieceOriginalOwner(const Piece& piece)
{
    return piece.originalOwner != 0 ? piece.originalOwner : piece.owner;
}

// Heroes are never controllable; only rank-and-file pieces can change sides.
inline void applyPieceControl(Piece& target, int controllingPlayer, int turns)
{
    const int positiveTurns = std::max(0, turns);
    if (positiveTurns <= 0 || target.isHero || target.owner == controllingPlayer)
    {
        return;
    }

    const int stableOriginalOwner = pieceOriginalOwner(target);
    if (controllingPlayer == stableOriginalOwner)
    {
        // The printed owner has taken the piece back from a temporary
        // controller. That is a restoration, not another temporary layer.
        target.owner = stableOriginalOwner;
        target.originalOwner = 0;
        target.controlTurnsRemaining = 0;
        return;
    }

    target.originalOwner = stableOriginalOwner;
    target.owner = controllingPlayer;
    target.controlTurnsRemaining = positiveTurns;
}

// Control duration counts only later turns belonging to the controlling player.
// The final count is allowed to remain visible through that last controlled turn;
// the original owner regains control when their following turn starts.
inline void updatePieceControlAtTurnStart(std::vector<Piece>& pieces, int playerNumber)
{
    for (Piece& piece : pieces)
    {
        if (piece.owner == playerNumber && piece.controlTurnsRemaining > 0)
        {
            --piece.controlTurnsRemaining;
        }
    }

    for (Piece& piece : pieces)
    {
        if (piece.controlTurnsRemaining == 0 && piece.originalOwner == playerNumber)
        {
            piece.owner = piece.originalOwner;
            piece.originalOwner = 0;
        }
    }
}

// Applies the per-piece timing changes that occur when its owner's turn starts.
// Keeping this shared also lets the client preview a piece's next turn without
// mutating the authoritative snapshot.
inline void beginPieceTurn(Piece& piece)
{
    piece.hasActed = false;
    piece.interceptUsedThisTurn = false;
    piece.dashRescueUsedThisRound = false;
    piece.movedThisTurn = false;
    if (piece.growTurnsRemaining > 0)
    {
        --piece.growTurnsRemaining;
        piece.hasActed = piece.growTurnsRemaining > 0;
    }
    if (piece.disabledTurns > 0)
    {
        --piece.disabledTurns;
        piece.hasActed = true;
    }
}

// Movement statuses apply through the end of the affected piece's own turn.
inline void endPieceTurn(Piece& piece)
{
    if (piece.sleepTurnsRemaining > 0) --piece.sleepTurnsRemaining;
    if (piece.rootedTurnsRemaining > 0) --piece.rootedTurnsRemaining;
    if (piece.slowTurnsRemaining > 0) --piece.slowTurnsRemaining;
}

// Returns the Unit card traits not supplied by any friendly hero.
// Traits are requirements only when initially playing a Unit. Spells and
// Heroes do not require a matching hero trait.
inline std::vector<std::string> missingHeroTraits(
    const std::vector<Piece>& pieces,
    int playerNumber,
    const GameCard& card)
{
    std::vector<std::string> missing;
    if (card.type != "Unit")
    {
        return missing;
    }

    for (const std::string& required : card.traits)
    {
        bool supplied = false;
        for (const Piece& piece : pieces)
        {
            if (piece.owner == playerNumber && piece.isHero &&
                std::any_of(
                    piece.traits.begin(),
                    piece.traits.end(),
                    [&](const std::string& suppliedTrait) {
                        return normalizedTrait(suppliedTrait) == normalizedTrait(required);
                    }))
            {
                supplied = true;
                break;
            }
        }
        if (!supplied && std::find(missing.begin(), missing.end(), required) == missing.end())
        {
            missing.push_back(required);
        }
    }
    return missing;
}

inline bool heroTraitsAllowCard(
    const std::vector<Piece>& pieces,
    int playerNumber,
    const GameCard& card)
{
    return missingHeroTraits(pieces, playerNumber, card).empty();
}

// Per-player summary visible to both players.
struct PlayerSnapshot
{
    int resources = 0;
    int controlledSquares = 0;
    int handCount = 0;
    int heroesToPlace = 0;
    int heroesAlive = 0;
    int drawPileCount = 0;
    int discardsThisTurn = 0;
    bool pieceActionUsedThisTurn = false;
    std::int64_t clockRemainingMs = 0;
};

// A nonblocking, public marker. Its card is held here, not in a playable zone.
struct PendingHusk
{
    int owner = 0;
    int row = 0;
    int column = 0;
    GameCard card;
};

enum class TrapEffect { Damage };
struct Trap
{
    int owner;
    int row;
    int column;
    int strength;
    TrapEffect effect = TrapEffect::Damage;
};

// The full view of the game tailored to one recipient (their hand is included,
// the opponent's hand is conveyed only as a count).
struct BoardMarker
{
    int owner = 0;
    int row = 0;
    int column = 0;
    marker_data::Definition definition;
};
constexpr std::uint32_t MaxBoardMarkers = 4096;

struct Snapshot
{
    std::uint8_t phase = static_cast<std::uint8_t>(Phase::HeroPlacement);
    int activePlayer = 1;
    int yourPlayer = 1;
    int winner = 0;  // 0 = none
    int commandingPieceId = 0;  // nonzero while Command is waiting for an adjacent friendly action
    int relentlessPieceId = 0;  // nonzero while a killing Relentless piece may act again
    bool timersEnabled = false;
    std::int64_t turnRemainingMs = 0;
    std::array<PlayerSnapshot, 2> players{};
    std::array<std::uint8_t, BoardSquares> control{};  // 0 neutral, 1, 2
    std::array<std::uint8_t, BoardSquares> holes{};
    std::vector<Piece> pieces;
    std::vector<PendingHusk> husks;
    std::vector<Trap> traps; // Only this recipient's traps.
    std::vector<BoardMarker> boardMarkers; // Public; hidden Blight uses the separate trap channel.
    std::vector<Enchantment> enchantments;
    std::vector<GameCard> hand;  // recipient's hand
    std::vector<GameCard> foresightChoices;  // recipient's pending Foresight options
    std::vector<GameCard> graveyard;  // destroyed Unit cards that have not been raised
    std::vector<GameCard> exiled;  // raised Unit cards destroyed a second time
    std::vector<GameCard> raiseUndeadChoices;  // recipient's pending graveyard choice
    bool swapChoicePending = false;  // recipient must select a card from their hand
    std::string status;
};

// ---- serialization helpers -------------------------------------------------

// SHR1 is advertised in JoinGame. TRF1 is advertised with SHR1 in SubmitDeck
// (or JoinConquestBattle), whose trailers pre-transformation servers ignore.
constexpr std::uint32_t ShriekSnapshotCapability = 0x53485231;
constexpr std::uint32_t TransformSnapshotCapability = 0x54524631;
constexpr std::uint32_t CommandRestrictionSnapshotCapability = 0x434d4431; // CMD1
constexpr std::uint32_t SlowSnapshotCapability = 0x534c5731; // SLW1
constexpr std::uint32_t AreaHealSnapshotCapability = 0x48454131; // HEA1
constexpr std::uint32_t AbilityParametersCapability = 0x41425031; // ABP1
constexpr std::uint32_t SilenceSnapshotCapability = 0x53494c31; // SIL1
constexpr std::uint32_t BoardMarkerArtCapability = 0x424d4131; // BMA1, negotiated marker art
constexpr std::uint32_t BoardMarkerSnapshotCapability = 0x424d5231; // BMR1
constexpr std::uint32_t DashRescueSnapshotCapability = 0x44525331; // DRS1
constexpr std::uint32_t PassivesSnapshotCapability = 0x50415331; // PAS1
constexpr std::uint32_t RootedSnapshotCapability = 0x52555431; // RUT1
constexpr std::uint32_t TrapSnapshotCapability = 0x54525031; // TRP1
constexpr std::uint32_t AbilityObjectsSnapshotCapability = 0x41424f31; // ABO1
constexpr std::uint32_t UndyingSnapshotCapability = 0x554e4431; // UND1
constexpr std::uint32_t ChrysalisSnapshotCapability = 0x43485231; // CHR1

// Ready responses can advertise extensions without changing the join requests
// that older servers parse strictly. An absent advertisement uses the legacy format.
inline bool offersCommandRestrictionSnapshots(sf::Packet& ready, bool* slow = nullptr, bool* chrysalis = nullptr, bool* areaHeal = nullptr, bool* silence = nullptr, bool* parameters = nullptr, bool* undying = nullptr, bool* objects = nullptr, bool* traps = nullptr, bool* rooted = nullptr, bool* passives = nullptr, bool* dashRescue = nullptr, bool* boardMarkers = nullptr, bool* markerArt = nullptr)
{
    std::uint32_t marker = 0;
    if (slow) *slow = false;
    if (chrysalis) *chrysalis = false;
    if (areaHeal) *areaHeal = false;
    if (silence) *silence = false;
    if (parameters) *parameters = false;
    if (undying) *undying = false;
    if (objects) *objects = false;
    if (traps) *traps = false;
    if (rooted) *rooted = false;
    if (passives) *passives = false;
    if (dashRescue) *dashRescue = false;
    if (boardMarkers) *boardMarkers = false;
    if (markerArt) *markerArt = false;
    if (ready.endOfPacket() || !(ready >> marker) || marker != CommandRestrictionSnapshotCapability)
        return false;
    if (slow && !ready.endOfPacket())
        *slow = (ready >> marker) && marker == SlowSnapshotCapability;
    if (chrysalis && slow && *slow && !ready.endOfPacket())
        *chrysalis = (ready >> marker) && marker == ChrysalisSnapshotCapability;
    if (areaHeal && chrysalis && *chrysalis && !ready.endOfPacket())
        *areaHeal = (ready >> marker) && marker == AreaHealSnapshotCapability;
    if (silence && areaHeal && *areaHeal && !ready.endOfPacket())
        *silence = (ready >> marker) && marker == SilenceSnapshotCapability;
    if (parameters && silence && *silence && !ready.endOfPacket())
        *parameters = (ready >> marker) && marker == AbilityParametersCapability;
    if (undying && parameters && *parameters && !ready.endOfPacket())
        *undying = (ready >> marker) && marker == UndyingSnapshotCapability;
    if (objects && undying && *undying && !ready.endOfPacket())
        *objects = (ready >> marker) && marker == AbilityObjectsSnapshotCapability;
    if (traps && objects && *objects && !ready.endOfPacket())
        *traps = (ready >> marker) && marker == TrapSnapshotCapability;
    if (rooted && traps && *traps && !ready.endOfPacket())
        *rooted = (ready >> marker) && marker == RootedSnapshotCapability;
    if (passives && rooted && *rooted && !ready.endOfPacket())
        *passives = (ready >> marker) && marker == PassivesSnapshotCapability;
    if (dashRescue && passives && *passives && !ready.endOfPacket())
        *dashRescue = (ready >> marker) && marker == DashRescueSnapshotCapability;
    if (boardMarkers && dashRescue && *dashRescue && !ready.endOfPacket())
        *boardMarkers = (ready >> marker) && marker == BoardMarkerSnapshotCapability;
    if (markerArt && boardMarkers && *boardMarkers && !ready.endOfPacket())
        *markerArt = (ready >> marker) && marker == BoardMarkerArtCapability;
    return true;
}

// Older clients opt in to CMD1 with an empty payload.
inline bool readSlowSnapshotOptIn(sf::Packet& packet, bool& slow, bool* chrysalis = nullptr, bool* areaHeal = nullptr, bool* silence = nullptr, bool* parameters = nullptr, bool* undying = nullptr, bool* objects = nullptr, bool* traps = nullptr, bool* rooted = nullptr, bool* passives = nullptr, bool* dashRescue = nullptr, bool* boardMarkers = nullptr, bool* markerArt = nullptr)
{
    slow = false;
    if (chrysalis) *chrysalis = false;
    if (areaHeal) *areaHeal = false;
    if (silence) *silence = false;
    if (parameters) *parameters = false;
    if (undying) *undying = false;
    if (objects) *objects = false;
    if (traps) *traps = false;
    if (rooted) *rooted = false;
    if (passives) *passives = false;
    if (dashRescue) *dashRescue = false;
    if (boardMarkers) *boardMarkers = false;
    if (markerArt) *markerArt = false;
    if (packet.endOfPacket()) return true;
    std::uint32_t marker = 0;
    slow = (packet >> marker) && marker == SlowSnapshotCapability;
    if (!slow) return false;
    if (packet.endOfPacket()) return true;
    if (!chrysalis) return false;
    *chrysalis = (packet >> marker) && marker == ChrysalisSnapshotCapability;
    if (!*chrysalis) return false;
    if (packet.endOfPacket()) return true;
    if (!areaHeal) return false;
    *areaHeal = (packet >> marker) && marker == AreaHealSnapshotCapability;
    if (!*areaHeal) return false;
    if (packet.endOfPacket()) return true;
    if (!silence) return false;
    *silence = (packet >> marker) && marker == SilenceSnapshotCapability;
    if (!*silence) return false;
    if (packet.endOfPacket()) return true;
    if (!parameters) return false;
    *parameters = (packet >> marker) && marker == AbilityParametersCapability;
    if (!*parameters) return false;
    if (packet.endOfPacket()) return true;
    if (!undying) return false;
    *undying = (packet >> marker) && marker == UndyingSnapshotCapability;
    if (!*undying) return false;
    if (packet.endOfPacket()) return true;
    if (!objects) return false;
    *objects = (packet >> marker) && marker == AbilityObjectsSnapshotCapability;
    if (!*objects) return false;
    if (packet.endOfPacket()) return true;
    if (!traps) return false;
    *traps = (packet >> marker) && marker == TrapSnapshotCapability;
    if (!*traps) return false;
    if (packet.endOfPacket()) return true;
    if (!rooted || !(*rooted = (packet >> marker) && marker == RootedSnapshotCapability)) return false;
    if (packet.endOfPacket()) return true;
    if (!passives || !(*passives = (packet >> marker) && marker == PassivesSnapshotCapability)) return false;
    if (packet.endOfPacket()) return true;
    if (!dashRescue || !(*dashRescue = (packet >> marker) && marker == DashRescueSnapshotCapability)) return false;
    if (packet.endOfPacket()) return true;
    if (!boardMarkers || !(*boardMarkers = (packet >> marker) && marker == BoardMarkerSnapshotCapability)) return false;
    if (packet.endOfPacket()) return true;
    return markerArt && (*markerArt = (packet >> marker) && marker == BoardMarkerArtCapability && packet.endOfPacket());
}

template <typename T>
inline void writeAreaHealFields(sf::Packet& packet, const T& value)
{
    packet << std::clamp(value.abilityRange.value_or(value.healRange), 0, BoardSize-1) << value.healFilter.has_value();
    if (value.healFilter) card_data::writeStringVector(packet, *value.healFilter);
}

template <typename T>
inline bool readAreaHealFields(sf::Packet& packet, T& value)
{
    bool present = false;
    if (!(packet >> value.healRange >> present) || value.healRange < 0 || value.healRange >= BoardSize) return false;
    value.healFilter.reset();
    return !present || card_data::readStringVector(packet, value.healFilter.emplace());
}

template <typename T> inline void writeAbilityParameters(sf::Packet& packet, const T& value)
{
    for (const auto* field : {&value.abilityRange, &value.abilityStrength, &value.abilityDuration}) {
        packet << field->has_value();
        if (*field) packet << **field;
    }
}
template <typename T> inline bool readAbilityParameters(sf::Packet& packet, T& value)
{
    for (auto* field : {&value.abilityRange, &value.abilityStrength, &value.abilityDuration}) {
        bool present = false; field->reset();
        if (!(packet >> present)) return false;
        if (present) { int number = 0; if (!(packet >> number) || number < 0) return false; *field = number; }
    }
    return !value.abilityDuration || *value.abilityDuration > 0;
}
inline void writeWeakenStatus(sf::Packet& packet, const Piece& piece)
{ packet << piece.weakenedPower << piece.powerIncludesModifiers; }
inline bool readWeakenStatus(sf::Packet& packet, Piece& piece)
{ return (packet >> piece.weakenedPower >> piece.powerIncludesModifiers) && piece.weakenedPower >= 0; }

inline void writeCommandRestriction(sf::Packet& packet, const std::optional<std::string>& restriction)
{
    packet << restriction.has_value();
    if (restriction) packet << *restriction;
}

inline bool readCommandRestriction(sf::Packet& packet, std::optional<std::string>& restriction)
{
    bool present = false;
    if (!(packet >> present)) return false;
    restriction.reset();
    return !present || (packet >> restriction.emplace());
}

inline bool readShriekSnapshotCapability(sf::Packet& packet, bool& supported, bool* transforms = nullptr)
{
    supported = false;
    if (transforms) *transforms = false;
    if (!packet) return false;
    if (packet.endOfPacket()) return true;
    std::uint32_t capability = 0;
    packet >> capability;
    if (!packet || capability != ShriekSnapshotCapability) return false;
    supported = true;
    if (packet.endOfPacket()) return true;
    if (!transforms) return false;
    packet >> capability;
    if (!packet || capability != TransformSnapshotCapability || !packet.endOfPacket()) return false;
    *transforms = true;
    return true;
}


template <typename CardOrPiece>
inline void writeShriekFields(sf::Packet& packet, const CardOrPiece& value)
{
    packet << std::max(0, value.abilityRange.value_or(value.shriekRange)) << std::max(0, value.abilityStrength.value_or(value.shriekDamage));
}

template <typename CardOrPiece>
inline bool readShriekFields(sf::Packet& packet, CardOrPiece& value)
{
    packet >> value.shriekRange >> value.shriekDamage;
    value.shriekRange = std::max(0, value.shriekRange);
    value.shriekDamage = std::max(0, value.shriekDamage);
    return static_cast<bool>(packet);
}

// Keep the existing wire layout for older clients. Removed field slots are inert;
// only the surviving Silence duration and status/view facts have runtime meaning.
inline void writeCardAuraFields(sf::Packet& packet, const GameCard& card)
{
    packet << std::int32_t{1} << normalizedSilenceTurns(card.abilityDuration.value_or(card.silenceTurns));
}

inline bool readCardAuraFields(sf::Packet& packet, GameCard& card)
{
    std::int32_t reservedRange = 0;
    packet >> reservedRange >> card.silenceTurns;
    if (!packet) return false;
    card.silenceTurns = normalizedSilenceTurns(card.abilityDuration.value_or(card.silenceTurns));
    return true;
}

inline void writePieceAuraFields(sf::Packet& packet, const Piece& piece)
{
    packet << std::int32_t{1} << normalizedSilenceTurns(piece.abilityDuration.value_or(piece.silenceTurns))
           << std::int32_t{0} << std::int32_t{0}
           << piece.abilitySilenced << piece.healingBlocked;
}

inline bool readPieceAuraFields(sf::Packet& packet, Piece& piece)
{
    std::int32_t reservedRange = 0, reservedTurns = 0, reservedPlayer = 0;
    packet >> reservedRange >> piece.silenceTurns >> reservedTurns >> reservedPlayer
           >> piece.abilitySilenced >> piece.healingBlocked;
    if (!packet) return false;
    piece.silenceTurns = normalizedSilenceTurns(piece.silenceTurns);
    return true;
}

inline void writeSilenceFields(sf::Packet& packet, const Piece& piece)
{
    packet << piece.silencedTurnsRemaining << piece.silencedExpiryPlayer;
}

inline bool readSilenceFields(sf::Packet& packet, Piece& piece)
{
    return (packet >> piece.silencedTurnsRemaining >> piece.silencedExpiryPlayer) &&
        piece.silencedTurnsRemaining >= 0 && piece.silencedExpiryPlayer >= 0 &&
        piece.silencedExpiryPlayer <= 2 &&
        ((piece.silencedTurnsRemaining == 0) == (piece.silencedExpiryPlayer == 0));
}

inline void writeTransformFields(sf::Packet& packet, const GameCard& card)
{
    packet << card.transformTurns << card.transformInto;
}

inline void writeTransformFields(sf::Packet& packet, const Piece& piece)
{
    packet << piece.transformTurnsRemaining << piece.transformInto;
}

inline bool readTransformFields(sf::Packet& packet, GameCard& card)
{
    packet >> card.transformTurns >> card.transformInto;
    return packet && card.transformTurns >= 0;
}

inline bool readTransformFields(sf::Packet& packet, Piece& piece)
{
    packet >> piece.transformTurnsRemaining >> piece.transformInto;
    return packet && piece.transformTurnsRemaining >= -1;
}

inline void writeActionSlows(sf::Packet& packet, const std::vector<ActionProfile>& actions)
{
    for (const auto& action : actions) packet << action.slow;
}

inline bool readActionSlows(sf::Packet& packet, std::vector<ActionProfile>& actions)
{
    for (auto& action : actions)
        if (!(packet >> action.slow) || action.slow < 0) return false;
    return true;
}

inline void writeSlowFields(sf::Packet& packet, const Piece& piece)
{
    packet << piece.slowTurnsRemaining << piece.movedThisTurn;
    writeActionSlows(packet, piece.actions);
}

inline bool readSlowFields(sf::Packet& packet, Piece& piece)
{
    return (packet >> piece.slowTurnsRemaining >> piece.movedThisTurn) &&
        piece.slowTurnsRemaining >= 0 && readActionSlows(packet, piece.actions);
}

template <typename T>
inline void writeAbilityObjects(sf::Packet& packet, const T& value, bool trapObjects = true)
{
    const auto write = [&](const std::optional<ability_data::Definition>& object) {
        if (!trapObjects && object && (object->kind == "corrupt the ground" || object->kind == "blast"))
            packet << false; // ABO1 readers reject unknown object kinds.
        else
            ability_data::writeOptional(packet,object);
    };
    write(value.activatedAbility);
    write(value.sacrificeAbility);
}

template <typename T>
inline bool readAbilityObjects(sf::Packet& packet, T& value)
{
    return ability_data::readOptional(packet,value.activatedAbility) &&
        ability_data::readOptional(packet,value.sacrificeAbility);
}

template <typename T> inline void writePassiveLists(sf::Packet& packet, const T& value, bool includeTraces = false)
{
    card_data::writeStringVector(packet,value.keywords);
    if (includeTraces || !hasKeyword(value.passives,"traces")) {
        card_data::writeStringVector(packet,value.passives);
    } else {
        auto legacy = value.passives;
        std::erase_if(legacy, [](const auto& p) { return card_data::passiveKey(p) == "traces"; });
        card_data::writeStringVector(packet,legacy);
    }
}
template <typename T> inline bool readPassiveLists(sf::Packet& packet, T& value)
{
    if (!card_data::readStringVector(packet,value.keywords) || !card_data::readStringVector(packet,value.passives))
        return false;
    card_data::normalizeRescuePassives(value.passives);
    return true;
}

template <typename T>
inline void writeTraceMarker(sf::Packet& packet, const T& value, bool art = false)
{
    packet << static_cast<std::uint8_t>(value.tracesMarker.has_value());
    if (value.tracesMarker) marker_data::write(packet, *value.tracesMarker,art);
}

template <typename T>
inline bool readTraceMarker(sf::Packet& packet, T& value, bool art = false)
{
    std::uint8_t present = 0;
    if (!(packet >> present) || present > 1) return false;
    value.tracesMarkerName.clear();
    value.tracesMarker.reset();
    if (present) {
        marker_data::Definition definition;
        if (!marker_data::read(packet, definition,art)) return false;
        value.tracesMarkerName = definition.name;
        value.tracesMarker = std::move(definition);
    }
    return (present != 0) == hasKeyword(value.passives,"traces");
}

inline void writeGameCard(sf::Packet& packet, const GameCard& card, bool auraFields = true, bool areaHealFields = true, bool parameterFields = true, bool objectFields = true, bool trapObjects = true, bool passiveFields = true, bool boardMarkerFields = true, bool markerArt = true)
{
    packet << card.title << card.type;
    card_data::writeStringVector(packet, card.traits);
    card_data::writeStringVector(packet, card_data::legacyPassiveKeywords(card.keywords, card.passives));
    packet << card.imagePath << card.walkAnimPath << card.idleAnimPath
           << card.attackAnimPath << card.damagedAnimPath << card.killedAnimPath << card.fidgetAnimPath << card.tokenPath
           << card.state1TokenPath
           << card.pieceBaseBluePath << card.pieceBaseRedPath
           << card.walkAnimFrames << card.idleAnimFrames
           << card.attackAnimFrames << card.damagedAnimFrames << card.killedAnimFrames << card.fidgetAnimFrames
           << card.cost << card.heroCost
           << card.health << card.width << card.height << card.attack << card.attackRange
           << card.movePattern << card.moveRange << card.attackingMove
           << card.effect << card.target << card.power
           << card.canControl << card.growTurns << card.tax << card.gatherResources
           << card.healingAura << card.counterstrike;
    packet << static_cast<std::uint32_t>(card.actions.size());
    for (const ActionProfile& action : card.actions)
    {
        packet << action.name << action.kind << action.pattern << action.state << actionNextState(action) << action.minRange << action.maxRange
               << action.damage << action.heal << action.statusTurns << action.cooldownTurns << action.control
               << action.repeat << action.canMove << action.canAttack << action.passThrough << action.lineOfSight << action.push;
        card_data::writeStringVector(packet, action.targetFilter);
        packet << action.infest << action.pull << action.lifedrain;
    }
    packet << card.ability << card.sacrifice << card.summonTitle << card.rebirthTitle;
    card_data::writeStringVector(packet, card.abilityLabels);
    packet << card.abilityUses << card.raisedFromGraveyard;
    if (auraFields)
    {
        writeCardAuraFields(packet, card);
        writeShriekFields(packet, card);
        writeTransformFields(packet, card);
        writeCommandRestriction(packet, card.commandRestriction);
        writeActionSlows(packet, card.actions);
        packet << card.chrysalisUsed;
        if (areaHealFields) {
            writeAreaHealFields(packet, card);
            if (parameterFields) { packet << AbilityParametersCapability; writeAbilityParameters(packet, card);
                if (objectFields) { packet << AbilityObjectsSnapshotCapability; writeAbilityObjects(packet,card,trapObjects);
                    if (passiveFields) {
                        const bool includeTraces = boardMarkerFields && card.tracesMarker.has_value();
                        packet << PassivesSnapshotCapability; writePassiveLists(packet,card,includeTraces);
                        if (includeTraces) { packet << (markerArt && !card.tracesMarker->imagePath.empty() ? BoardMarkerArtCapability : BoardMarkerSnapshotCapability); writeTraceMarker(packet,card,markerArt && !card.tracesMarker->imagePath.empty()); }
                    }
                }
            }
        }
    }
}

inline bool readGameCard(sf::Packet& packet, GameCard& card, bool auraFields = true)
{
    card.activatedAbility.reset(); card.sacrificeAbility.reset();
    packet >> card.title >> card.type;
    if (!packet || !card_data::readStringVector(packet, card.traits) ||
        !card_data::readStringVector(packet, card.keywords))
    {
        return false;
    }
    card.passives.clear();
    card.tracesMarkerName.clear(); card.tracesMarker.reset();
    card_data::splitLegacyPassives(card.keywords, card.passives);
    packet >> card.imagePath >> card.walkAnimPath >> card.idleAnimPath
           >> card.attackAnimPath >> card.damagedAnimPath >> card.killedAnimPath >> card.fidgetAnimPath >> card.tokenPath
           >> card.state1TokenPath
           >> card.pieceBaseBluePath >> card.pieceBaseRedPath
           >> card.walkAnimFrames >> card.idleAnimFrames
           >> card.attackAnimFrames >> card.damagedAnimFrames >> card.killedAnimFrames >> card.fidgetAnimFrames
           >> card.cost >> card.heroCost
           >> card.health >> card.width >> card.height >> card.attack >> card.attackRange
           >> card.movePattern >> card.moveRange >> card.attackingMove
           >> card.effect >> card.target >> card.power
           >> card.canControl >> card.growTurns >> card.tax >> card.gatherResources
           >> card.healingAura >> card.counterstrike;
    std::uint32_t actionCount = 0;
    packet >> actionCount;
    card.actions.clear();
    card.actions.reserve(actionCount);
    for (std::uint32_t i = 0; i < actionCount; ++i)
    {
        ActionProfile action;
        packet >> action.name >> action.kind >> action.pattern >> action.state >> action.nextState >> action.minRange >> action.maxRange
               >> action.damage >> action.heal >> action.statusTurns >> action.cooldownTurns >> action.control
               >> action.repeat >> action.canMove >> action.canAttack >> action.passThrough >> action.lineOfSight >> action.push;
        if (!packet || !card_data::readStringVector(packet, action.targetFilter))
        {
            return false;
        }
        packet >> action.infest >> action.pull >> action.lifedrain;
        if (!packet)
        {
            return false;
        }
        card.actions.push_back(action);
    }
    packet >> card.ability >> card.sacrifice >> card.summonTitle >> card.rebirthTitle;
    if (!packet || !card_data::readStringVector(packet, card.abilityLabels))
    {
        return false;
    }
    packet >> card.abilityUses >> card.raisedFromGraveyard;
    card.chrysalisUsed = false;
    card.transformTurns = 0;
    card.transformInto.clear();
    card.commandRestriction.reset();
    card.abilityRange.reset(); card.abilityStrength.reset(); card.abilityDuration.reset();
    card.healRange = 1;
    card.healFilter.reset();
    card.shriekRange = 1;
    card.shriekDamage = 0;
    card.silenceTurns = 1;
    if (!packet || !auraFields || packet.endOfPacket()) return static_cast<bool>(packet);
    if (!readCardAuraFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    if (!readShriekFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    if (!readTransformFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    if (!readCommandRestriction(packet, card.commandRestriction)) return false;
    if (packet.endOfPacket()) return true;
    if (!readActionSlows(packet, card.actions)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> card.chrysalisUsed)) return false;
    if (packet.endOfPacket()) return true;
    if (!readAreaHealFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    std::uint32_t parameterMarker = 0;
    if (!(packet >> parameterMarker) || parameterMarker != AbilityParametersCapability || !readAbilityParameters(packet,card)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> parameterMarker) || parameterMarker != AbilityObjectsSnapshotCapability || !readAbilityObjects(packet,card)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> parameterMarker) || parameterMarker != PassivesSnapshotCapability || !readPassiveLists(packet,card)) return false;
    if (packet.endOfPacket()) return !hasKeyword(card.passives,"traces");
    return (packet >> parameterMarker) && (parameterMarker == BoardMarkerSnapshotCapability || parameterMarker == BoardMarkerArtCapability) &&
        readTraceMarker(packet,card,parameterMarker == BoardMarkerArtCapability) && packet.endOfPacket();
}

inline void writePiece(sf::Packet& packet, const Piece& piece, bool auraFields = true, bool dashRescueFields = true, bool boardMarkerFields = true, bool markerArt = true)
{
    packet << piece.id << piece.owner << piece.originalOwner << piece.row << piece.column << piece.name;
    card_data::writeStringVector(packet, piece.traits);
    card_data::writeStringVector(packet, card_data::legacyPassiveKeywords(piece.keywords, piece.passives));
    packet << piece.imagePath << piece.walkAnimPath << piece.idleAnimPath
           << piece.attackAnimPath << piece.damagedAnimPath << piece.killedAnimPath << piece.fidgetAnimPath << piece.tokenPath
           << piece.state1TokenPath
           << piece.pieceBaseBluePath << piece.pieceBaseRedPath
           << piece.walkAnimFrames << piece.idleAnimFrames
           << piece.attackAnimFrames << piece.damagedAnimFrames << piece.killedAnimFrames << piece.fidgetAnimFrames
           << piece.maxHealth << piece.health << piece.tax << piece.gatherResources
           << piece.healingAura << piece.counterstrike << piece.power
           << piece.width << piece.height << piece.attack << piece.attackRange
           << piece.movePattern << piece.moveRange << piece.attackingMove
           << piece.canControl << piece.growTurnsRemaining << piece.disabledTurns << piece.sleepTurnsRemaining
            << piece.actionState << piece.repeatActionIndex << piece.repeatActionState << piece.repeatActionUses
            << piece.ability << piece.sacrifice << piece.sacrificePending << piece.summonTitle << piece.rebirthTitle << piece.abilityUses << piece.hidden
            << piece.isHero << piece.hasActed << piece.controlTurnsRemaining
            << piece.infestationTitle << piece.infestationOwner << piece.interceptUsedThisTurn
            << piece.raisedFromGraveyard;
    packet << static_cast<std::uint32_t>(piece.actions.size());
    for (const ActionProfile& action : piece.actions)
    {
        packet << action.name << action.kind << action.pattern << action.state << actionNextState(action) << action.minRange << action.maxRange
               << action.damage << action.heal << action.statusTurns << action.cooldownTurns << action.control
               << action.repeat << action.canMove << action.canAttack << action.passThrough << action.lineOfSight << action.push;
        card_data::writeStringVector(packet, action.targetFilter);
        packet << action.infest << action.pull << action.lifedrain;
    }
    card_data::writeStringVector(packet, piece.abilityLabels);
    if (auraFields)
    {
        writePieceAuraFields(packet, piece);
        writeShriekFields(packet, piece);
        writeTransformFields(packet, piece);
        writeCommandRestriction(packet, piece.commandRestriction);
        writeSlowFields(packet, piece);
        packet << piece.chrysalisUsed;
        writeAreaHealFields(packet, piece);
        writeSilenceFields(packet, piece);
        packet << AbilityParametersCapability; writeAbilityParameters(packet, piece); writeWeakenStatus(packet, piece);
        packet << UndyingSnapshotCapability << piece.undyingUsed;
        packet << AbilityObjectsSnapshotCapability; writeAbilityObjects(packet,piece); packet << piece.sacrificeAbilityUses;
        const bool includeTraces = dashRescueFields && boardMarkerFields && piece.tracesMarker.has_value();
        packet << PassivesSnapshotCapability; writePassiveLists(packet,piece,includeTraces);
        if (dashRescueFields) {
            packet << DashRescueSnapshotCapability << static_cast<std::uint8_t>(piece.dashRescueUsedThisRound);
            if (includeTraces) { packet << (markerArt && !piece.tracesMarker->imagePath.empty() ? BoardMarkerArtCapability : BoardMarkerSnapshotCapability); writeTraceMarker(packet,piece,markerArt && !piece.tracesMarker->imagePath.empty()); }
        }
    }
}

inline bool readPiece(sf::Packet& packet, Piece& piece, bool auraFields = true)
{
    piece.chrysalisUsed = false;
    piece.undyingUsed = false;
    piece.dashRescueUsedThisRound = false;
    piece.activatedAbility.reset(); piece.sacrificeAbility.reset(); piece.sacrificeAbilityUses=0;
    packet >> piece.id >> piece.owner >> piece.originalOwner >> piece.row >> piece.column >> piece.name;
    if (!packet || !card_data::readStringVector(packet, piece.traits) ||
        !card_data::readStringVector(packet, piece.keywords))
    {
        return false;
    }
    piece.passives.clear();
    piece.tracesMarkerName.clear(); piece.tracesMarker.reset();
    card_data::splitLegacyPassives(piece.keywords, piece.passives);
    packet >> piece.imagePath >> piece.walkAnimPath >> piece.idleAnimPath
           >> piece.attackAnimPath >> piece.damagedAnimPath >> piece.killedAnimPath >> piece.fidgetAnimPath >> piece.tokenPath
           >> piece.state1TokenPath
           >> piece.pieceBaseBluePath >> piece.pieceBaseRedPath
           >> piece.walkAnimFrames >> piece.idleAnimFrames
           >> piece.attackAnimFrames >> piece.damagedAnimFrames >> piece.killedAnimFrames >> piece.fidgetAnimFrames
           >> piece.maxHealth >> piece.health >> piece.tax >> piece.gatherResources
           >> piece.healingAura >> piece.counterstrike >> piece.power
           >> piece.width >> piece.height >> piece.attack >> piece.attackRange
           >> piece.movePattern >> piece.moveRange >> piece.attackingMove
           >> piece.canControl >> piece.growTurnsRemaining >> piece.disabledTurns >> piece.sleepTurnsRemaining
           >> piece.actionState >> piece.repeatActionIndex >> piece.repeatActionState >> piece.repeatActionUses
           >> piece.ability >> piece.sacrifice >> piece.sacrificePending >> piece.summonTitle >> piece.rebirthTitle >> piece.abilityUses >> piece.hidden
           >> piece.isHero >> piece.hasActed >> piece.controlTurnsRemaining
           >> piece.infestationTitle >> piece.infestationOwner >> piece.interceptUsedThisTurn
           >> piece.raisedFromGraveyard;
    std::uint32_t actionCount = 0;
    packet >> actionCount;
    piece.actions.clear();
    piece.actions.reserve(actionCount);
    for (std::uint32_t i = 0; i < actionCount; ++i)
    {
        ActionProfile action;
        packet >> action.name >> action.kind >> action.pattern >> action.state >> action.nextState >> action.minRange >> action.maxRange
               >> action.damage >> action.heal >> action.statusTurns >> action.cooldownTurns >> action.control
               >> action.repeat >> action.canMove >> action.canAttack >> action.passThrough >> action.lineOfSight >> action.push;
        if (!packet || !card_data::readStringVector(packet, action.targetFilter))
        {
            return false;
        }
        packet >> action.infest >> action.pull >> action.lifedrain;
        if (!packet)
        {
            return false;
        }
        piece.actions.push_back(action);
    }
    piece.transformTurnsRemaining = -1;
    piece.transformInto.clear();
    piece.commandRestriction.reset();
    piece.slowTurnsRemaining = 0;
    piece.movedThisTurn = false;
    piece.healRange = 1;
    piece.healFilter.reset();
    piece.shriekRange = 1;
    piece.shriekDamage = 0;
    piece.silenceTurns = 1;
    piece.abilityRange.reset(); piece.abilityStrength.reset(); piece.abilityDuration.reset();
    piece.weakenedPower = 0; piece.powerIncludesModifiers = false;
    piece.silencedTurnsRemaining = piece.silencedExpiryPlayer = 0;
    piece.abilitySilenced = piece.healingBlocked = false;
    if (!packet || !card_data::readStringVector(packet, piece.abilityLabels)) return false;
    if (!auraFields || packet.endOfPacket()) return true;
    if (!readPieceAuraFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!readShriekFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!readTransformFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!readCommandRestriction(packet, piece.commandRestriction)) return false;
    if (packet.endOfPacket()) return true;
    if (!readSlowFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> piece.chrysalisUsed)) return false;
    if (packet.endOfPacket()) return true;
    if (!readAreaHealFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!readSilenceFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    std::uint32_t parameterMarker = 0;
    if (!(packet >> parameterMarker) || parameterMarker != AbilityParametersCapability ||
        !readAbilityParameters(packet, piece) || !readWeakenStatus(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> parameterMarker) || parameterMarker != UndyingSnapshotCapability || !(packet >> piece.undyingUsed)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> parameterMarker) || parameterMarker != AbilityObjectsSnapshotCapability ||
        !readAbilityObjects(packet,piece) || !(packet >> piece.sacrificeAbilityUses) || piece.sacrificeAbilityUses < -1) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> parameterMarker) || parameterMarker != PassivesSnapshotCapability || !readPassiveLists(packet,piece))
        return false;
    if (packet.endOfPacket()) return true;
    std::uint8_t used = 0;
    if (!(packet >> parameterMarker >> used) || parameterMarker != DashRescueSnapshotCapability ||
        used > 1) return false;
    piece.dashRescueUsedThisRound = used != 0;
    if (packet.endOfPacket()) return !hasKeyword(piece.passives,"traces");
    return (packet >> parameterMarker) && (parameterMarker == BoardMarkerSnapshotCapability || parameterMarker == BoardMarkerArtCapability) &&
        readTraceMarker(packet,piece,parameterMarker == BoardMarkerArtCapability) && packet.endOfPacket();
}

inline void writeEnchantment(sf::Packet& packet, const Enchantment& enchantment)
{
    packet << enchantment.id << enchantment.owner << enchantment.title
           << enchantment.imagePath << enchantment.effect << enchantment.power
           << enchantment.target << enchantment.targetPlayer
           << enchantment.targetRow << enchantment.targetColumn << enchantment.targetPieceId;
}

inline bool readEnchantment(sf::Packet& packet, Enchantment& enchantment)
{
    packet >> enchantment.id >> enchantment.owner >> enchantment.title
           >> enchantment.imagePath >> enchantment.effect >> enchantment.power
           >> enchantment.target >> enchantment.targetPlayer
           >> enchantment.targetRow >> enchantment.targetColumn >> enchantment.targetPieceId;
    return static_cast<bool>(packet);
}

inline void writePlayerSnapshot(sf::Packet& packet, const PlayerSnapshot& player)
{
    packet << player.resources << player.controlledSquares << player.handCount
           << player.heroesToPlace << player.heroesAlive << player.drawPileCount
           << player.discardsThisTurn << player.pieceActionUsedThisTurn
           << player.clockRemainingMs;
}

inline bool readPlayerSnapshot(sf::Packet& packet, PlayerSnapshot& player)
{
    packet >> player.resources >> player.controlledSquares >> player.handCount
           >> player.heroesToPlace >> player.heroesAlive >> player.drawPileCount
           >> player.discardsThisTurn >> player.pieceActionUsedThisTurn
           >> player.clockRemainingMs;
    return static_cast<bool>(packet);
}

// Writes a complete snapshot payload (without the leading message-type byte).
inline void writeSnapshot(sf::Packet& packet, const Snapshot& source, bool auraFields = true,
                          bool shriekFields = true, bool transformFields = true, bool commandFields = true,
                          bool slowFields = true, bool chrysalisFields = true, bool areaHealFields = true, bool silenceFields = true, bool parameterFields = true, bool undyingFields = true, bool objectFields = true, bool trapFields = false, bool rootedFields = false, bool passiveFields = false, bool dashRescueFields = false, bool boardMarkerFields = false, bool markerArt = false)
{
    Snapshot legacy;
    const bool project = !rootedFields && std::any_of(source.pieces.begin(), source.pieces.end(), [](const Piece& p) {
        return p.rootedTurnsRemaining > 0 || p.sleepTurnsRemaining > 0;
    });
    if (project) {
        legacy = source;
        for (auto& p : legacy.pieces) {
            if (p.rootedTurnsRemaining <= 0 && p.sleepTurnsRemaining <= 0) continue;
            for (auto& a : p.actions) a.canMove = a.canAttack = false;
            p.moveRange = p.attackRange = p.attack = 0;
            if (p.sleepTurnsRemaining > 0) {
                p.abilitySilenced = true;
                p.ability.clear(); p.sacrifice.clear();
                p.activatedAbility.reset(); p.sacrificeAbility.reset();
            }
        }
    }
    const auto& snapshot = project ? legacy : source;
    packet << snapshot.phase << snapshot.activePlayer << snapshot.yourPlayer << snapshot.winner
           << snapshot.commandingPieceId << snapshot.relentlessPieceId
           << snapshot.timersEnabled << snapshot.turnRemainingMs;
    writePlayerSnapshot(packet, snapshot.players[0]);
    writePlayerSnapshot(packet, snapshot.players[1]);

    for (std::uint8_t control : snapshot.control)
    {
        packet << control;
    }
    for (std::uint8_t hole : snapshot.holes)
    {
        packet << hole;
    }

    packet << static_cast<std::uint32_t>(snapshot.pieces.size());
    for (const Piece& piece : snapshot.pieces)
    {
        writePiece(packet, piece, false);
    }

    packet << static_cast<std::uint32_t>(snapshot.enchantments.size());
    for (const Enchantment& enchantment : snapshot.enchantments)
    {
        writeEnchantment(packet, enchantment);
    }

    packet << static_cast<std::uint32_t>(snapshot.hand.size());
    for (const GameCard& card : snapshot.hand)
    {
        writeGameCard(packet, card, false);
    }

    packet << static_cast<std::uint32_t>(snapshot.foresightChoices.size());
    for (const GameCard& card : snapshot.foresightChoices)
    {
        writeGameCard(packet, card, false);
    }

    const auto writeCardZone = [&](const std::vector<GameCard>& cards) {
        packet << static_cast<std::uint32_t>(cards.size());
        for (const GameCard& card : cards)
        {
            writeGameCard(packet, card, false);
        }
    };
    writeCardZone(snapshot.graveyard);
    writeCardZone(snapshot.exiled);
    writeCardZone(snapshot.raiseUndeadChoices);
    packet << snapshot.swapChoicePending;

    packet << snapshot.status;
    if (auraFields)
    {
        packet << std::uint32_t{0x41555231}; // AUR1: optional, after the legacy payload
        for (const Piece& piece : snapshot.pieces) writePieceAuraFields(packet, piece);
        const auto writeZone = [&](const std::vector<GameCard>& cards) {
            for (const GameCard& card : cards) writeCardAuraFields(packet, card);
        };
        writeZone(snapshot.hand);
        writeZone(snapshot.foresightChoices);
        writeZone(snapshot.graveyard);
        writeZone(snapshot.exiled);
        writeZone(snapshot.raiseUndeadChoices);
        if (shriekFields)
        {
            packet << std::uint32_t{0x53485231}; // SHR1: optional Shriek configuration
            for (const Piece& piece : snapshot.pieces) writeShriekFields(packet, piece);
            for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                    &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                for (const GameCard& card : *zone) writeShriekFields(packet, card);
            if (transformFields)
            {
                packet << TransformSnapshotCapability;
                for (const Piece& piece : snapshot.pieces) writeTransformFields(packet, piece);
                for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                        &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                    for (const GameCard& card : *zone) writeTransformFields(packet, card);
                if (commandFields)
                {
                    packet << CommandRestrictionSnapshotCapability;
                    for (const Piece& piece : snapshot.pieces) writeCommandRestriction(packet, piece.commandRestriction);
                    for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                            &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                        for (const GameCard& card : *zone) writeCommandRestriction(packet, card.commandRestriction);
                    if (slowFields)
                    {
                        packet << SlowSnapshotCapability;
                        for (const Piece& piece : snapshot.pieces) writeSlowFields(packet, piece);
                        for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                                &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                            for (const GameCard& card : *zone) writeActionSlows(packet, card.actions);
                        if (chrysalisFields)
                        {
                            packet << ChrysalisSnapshotCapability;
                            for (const Piece& piece : snapshot.pieces) packet << piece.chrysalisUsed;
                            for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                                    &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                                for (const GameCard& card : *zone) packet << card.chrysalisUsed;
                            packet << static_cast<std::uint32_t>(snapshot.husks.size());
                            for (const PendingHusk& husk : snapshot.husks)
                            {
                                packet << husk.owner << husk.row << husk.column;
                                // A bounded nested packet keeps optional per-card fields unambiguous.
                                sf::Packet nested;
                                writeGameCard(nested, husk.card, true, areaHealFields, silenceFields && parameterFields, objectFields && undyingFields, trapFields, false);
                                packet << std::string(static_cast<const char*>(nested.getData()), nested.getDataSize());
                            }
                            if (areaHealFields) {
                                packet << AreaHealSnapshotCapability;
                                for (const Piece& piece : snapshot.pieces) writeAreaHealFields(packet, piece);
                                for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                                        &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                                    for (const GameCard& card : *zone) writeAreaHealFields(packet, card);
                                if (silenceFields) {
                                    packet << SilenceSnapshotCapability;
                                    for (const Piece& piece : snapshot.pieces) writeSilenceFields(packet, piece);
                                    if (parameterFields) {
                                        packet << AbilityParametersCapability;
                                        for (const Piece& piece : snapshot.pieces) { writeAbilityParameters(packet, piece); writeWeakenStatus(packet, piece); }
                                        for (const auto* zone : {&snapshot.hand, &snapshot.foresightChoices, &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
                                            for (const GameCard& card : *zone) writeAbilityParameters(packet, card);
                                        if (undyingFields) {
                                            packet << UndyingSnapshotCapability;
                                            for (const Piece& piece : snapshot.pieces) packet << piece.undyingUsed;
                                            if (objectFields) {
                                                packet << AbilityObjectsSnapshotCapability;
                                                for (const auto& piece : snapshot.pieces) { writeAbilityObjects(packet,piece,trapFields); packet << piece.sacrificeAbilityUses; }
                                                for (const auto* zone : {&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
                                                    for (const auto& card : *zone) writeAbilityObjects(packet,card,trapFields);
                                                if (trapFields) {
                                                    // Defend in depth: never serialize any opponent's armed trap.
                                                    const auto visible = [&](const Trap& trap) {
                                                        return trap.owner == snapshot.yourPlayer &&
                                                            trap.owner >= 1 && trap.owner <= 2;
                                                    };
                                                    packet << TrapSnapshotCapability << static_cast<std::uint32_t>(
                                                        std::count_if(snapshot.traps.begin(), snapshot.traps.end(), visible));
                                                    for (const Trap& trap : snapshot.traps) if (visible(trap))
                                                        packet << trap.owner << trap.row << trap.column << trap.strength
                                                               << static_cast<std::uint8_t>(trap.effect);
                                                    if (rootedFields) {
                                                        packet << RootedSnapshotCapability;
                                                        for (const auto& piece : snapshot.pieces) packet << piece.rootedTurnsRemaining;
                                                        if (passiveFields) {
                                                            packet << PassivesSnapshotCapability;
                                                            const bool includeTraces = dashRescueFields && boardMarkerFields;
                                                            for (const auto& piece : snapshot.pieces) writePassiveLists(packet,piece,includeTraces);
                                                            for (const auto* zone : {&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
                                                                for (const auto& card : *zone) writePassiveLists(packet,card,includeTraces);
                                                            for (const auto& husk : snapshot.husks) writePassiveLists(packet,husk.card,includeTraces);
                                                            if (dashRescueFields) {
                                                                packet << DashRescueSnapshotCapability;
                                                                for (const auto& piece : snapshot.pieces)
                                                                    packet << static_cast<std::uint8_t>(piece.dashRescueUsedThisRound);
                                                                if (boardMarkerFields) {
                                                                    packet << (markerArt ? BoardMarkerArtCapability : BoardMarkerSnapshotCapability) << static_cast<std::uint32_t>(snapshot.boardMarkers.size());
                                                                    for (const auto& m : snapshot.boardMarkers) {
                                                                        packet << m.owner << m.row << m.column;
                                                                        marker_data::write(packet,m.definition,markerArt);
                                                                    }
                                                                    for (const auto& piece : snapshot.pieces) writeTraceMarker(packet,piece,markerArt);
                                                                    for (const auto* zone : {&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
                                                                        for (const auto& card : *zone) writeTraceMarker(packet,card,markerArt);
                                                                    for (const auto& husk : snapshot.husks) writeTraceMarker(packet,husk.card,markerArt);
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

inline bool readSnapshot(sf::Packet& packet, Snapshot& snapshot, bool auraFields = true)
{
    snapshot.husks.clear();
    snapshot.traps.clear();
    snapshot.boardMarkers.clear();
    packet >> snapshot.phase >> snapshot.activePlayer >> snapshot.yourPlayer >> snapshot.winner
           >> snapshot.commandingPieceId >> snapshot.relentlessPieceId
           >> snapshot.timersEnabled >> snapshot.turnRemainingMs;
    if (!packet || !readPlayerSnapshot(packet, snapshot.players[0]) ||
        !readPlayerSnapshot(packet, snapshot.players[1]))
    {
        return false;
    }

    for (std::uint8_t& control : snapshot.control)
    {
        packet >> control;
        if (!packet)
        {
            return false;
        }
    }
    for (std::uint8_t& hole : snapshot.holes)
    {
        packet >> hole;
        if (!packet)
        {
            return false;
        }
    }

    std::uint32_t pieceCount = 0;
    packet >> pieceCount;
    if (!packet)
    {
        return false;
    }
    snapshot.pieces.clear();
    snapshot.pieces.reserve(pieceCount);
    for (std::uint32_t i = 0; i < pieceCount; ++i)
    {
        Piece piece;
        if (!readPiece(packet, piece, false))
        {
            return false;
        }
        snapshot.pieces.push_back(piece);
    }

    std::uint32_t enchantmentCount = 0;
    packet >> enchantmentCount;
    if (!packet || enchantmentCount > card_data::MaxSerializedItems)
    {
        return false;
    }
    snapshot.enchantments.clear();
    snapshot.enchantments.reserve(enchantmentCount);
    for (std::uint32_t i = 0; i < enchantmentCount; ++i)
    {
        Enchantment enchantment;
        if (!readEnchantment(packet, enchantment))
        {
            return false;
        }
        snapshot.enchantments.push_back(enchantment);
    }

    std::uint32_t handCount = 0;
    packet >> handCount;
    if (!packet)
    {
        return false;
    }
    snapshot.hand.clear();
    snapshot.hand.reserve(handCount);
    for (std::uint32_t i = 0; i < handCount; ++i)
    {
        GameCard card;
        if (!readGameCard(packet, card, false))
        {
            return false;
        }
        snapshot.hand.push_back(card);
    }

    std::uint32_t foresightChoiceCount = 0;
    packet >> foresightChoiceCount;
    if (!packet)
    {
        return false;
    }
    snapshot.foresightChoices.clear();
    snapshot.foresightChoices.reserve(foresightChoiceCount);
    for (std::uint32_t i = 0; i < foresightChoiceCount; ++i)
    {
        GameCard card;
        if (!readGameCard(packet, card, false))
        {
            return false;
        }
        snapshot.foresightChoices.push_back(card);
    }

    const auto readCardZone = [&](std::vector<GameCard>& cards) {
        std::uint32_t count = 0;
        packet >> count;
        if (!packet || count > card_data::MaxSerializedItems)
        {
            return false;
        }
        cards.clear();
        cards.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            GameCard card;
            if (!readGameCard(packet, card, false))
            {
                return false;
            }
            cards.push_back(std::move(card));
        }
        return true;
    };
    if (!readCardZone(snapshot.graveyard) ||
        !readCardZone(snapshot.exiled) ||
        !readCardZone(snapshot.raiseUndeadChoices))
    {
        return false;
    }
    packet >> snapshot.swapChoicePending >> snapshot.status;
    if (!packet || !auraFields || packet.endOfPacket()) return static_cast<bool>(packet);
    std::uint32_t marker = 0;
    packet >> marker;
    if (!packet || marker != 0x41555231) return false;
    for (Piece& piece : snapshot.pieces)
        if (!readPieceAuraFields(packet, piece)) return false;
    const auto readZone = [&](std::vector<GameCard>& cards) {
        for (GameCard& card : cards)
            if (!readCardAuraFields(packet, card)) return false;
        return true;
    };
    if (!readZone(snapshot.hand) || !readZone(snapshot.foresightChoices) ||
        !readZone(snapshot.graveyard) || !readZone(snapshot.exiled) ||
        !readZone(snapshot.raiseUndeadChoices)) return false;
    if (packet.endOfPacket()) return true;
    packet >> marker;
    if (!packet || marker != 0x53485231) return false;
    for (Piece& piece : snapshot.pieces)
        if (!readShriekFields(packet, piece)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone)
            if (!readShriekFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    packet >> marker;
    if (!packet || marker != TransformSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces)
        if (!readTransformFields(packet, piece)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone)
            if (!readTransformFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    packet >> marker;
    if (!packet || marker != CommandRestrictionSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces)
        if (!readCommandRestriction(packet, piece.commandRestriction)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone)
            if (!readCommandRestriction(packet, card.commandRestriction)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != SlowSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces)
        if (!readSlowFields(packet, piece)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone)
            if (!readActionSlows(packet, card.actions)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != ChrysalisSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces)
        if (!(packet >> piece.chrysalisUsed)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone)
            if (!(packet >> card.chrysalisUsed)) return false;
    std::uint32_t huskCount = 0;
    if (!(packet >> huskCount) || huskCount > card_data::MaxSerializedItems) return false;
    for (std::uint32_t i = 0; i < huskCount; ++i)
    {
        PendingHusk husk;
        std::string bytes;
        if (!(packet >> husk.owner >> husk.row >> husk.column >> bytes) ||
            husk.owner < 1 || husk.owner > 2 || husk.row < 0 || husk.column < 0 ||
            husk.row >= BoardSize || husk.column >= BoardSize || bytes.size() > 1024 * 1024) return false;
        sf::Packet nested;
        nested.append(bytes.data(), bytes.size());
        if (!readGameCard(nested, husk.card) || !nested.endOfPacket() ||
            husk.card.type != "Unit" || !husk.card.chrysalisUsed ||
            husk.card.width < 1 || husk.card.height < 1 ||
            husk.row + husk.card.height > BoardSize || husk.column + husk.card.width > BoardSize) return false;
        snapshot.husks.push_back(std::move(husk));
    }
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != AreaHealSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces) if (!readAreaHealFields(packet, piece)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices,
                       &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone) if (!readAreaHealFields(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != SilenceSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces) if (!readSilenceFields(packet, piece)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != AbilityParametersCapability) return false;
    for (Piece& piece : snapshot.pieces) if (!readAbilityParameters(packet, piece) || !readWeakenStatus(packet, piece)) return false;
    for (auto* zone : {&snapshot.hand, &snapshot.foresightChoices, &snapshot.graveyard, &snapshot.exiled, &snapshot.raiseUndeadChoices})
        for (GameCard& card : *zone) if (!readAbilityParameters(packet, card)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker != UndyingSnapshotCapability) return false;
    for (Piece& piece : snapshot.pieces) if (!(packet >> piece.undyingUsed)) return false;
    if (packet.endOfPacket()) return true;
    if (!(packet >> marker) || marker!=AbilityObjectsSnapshotCapability) return false;
    for (auto& piece:snapshot.pieces)
        if (!readAbilityObjects(packet,piece) || !(packet >> piece.sacrificeAbilityUses) || piece.sacrificeAbilityUses < -1) return false;
    for (auto* zone:{&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
        for (auto& card:*zone) if (!readAbilityObjects(packet,card)) return false;
    if (packet.endOfPacket()) return true;
    std::uint32_t trapCount = 0;
    if (!(packet >> marker >> trapCount) || marker != TrapSnapshotCapability || trapCount > BoardSquares)
        return false;
    std::array<bool, BoardSquares> occupied{};
    std::vector<Trap> traps;
    for (std::uint32_t i = 0; i < trapCount; ++i)
    {
        Trap trap{};
        std::uint8_t effect = 0;
        if (!(packet >> trap.owner >> trap.row >> trap.column >> trap.strength >> effect) ||
            trap.owner != snapshot.yourPlayer || trap.owner < 1 || trap.owner > 2 ||
            trap.row < 0 || trap.row >= BoardSize || trap.column < 0 || trap.column >= BoardSize ||
            trap.strength < 0 || effect != static_cast<std::uint8_t>(TrapEffect::Damage))
            return false;
        const auto square = static_cast<std::size_t>(trap.row * BoardSize + trap.column);
        if (occupied[square]) return false;
        occupied[square] = true;
        traps.push_back(trap);
    }
    if (!packet.endOfPacket()) {
        if (!(packet >> marker) || marker != RootedSnapshotCapability) return false;
        for (auto& piece : snapshot.pieces)
            if (!(packet >> piece.rootedTurnsRemaining) || piece.rootedTurnsRemaining < 0 || piece.rootedTurnsRemaining > 1) return false;
        if (!packet.endOfPacket()) {
            if (!(packet >> marker) || marker != PassivesSnapshotCapability) return false;
            for (auto& piece : snapshot.pieces) if (!readPassiveLists(packet,piece)) return false;
            for (auto* zone : {&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
                for (auto& card : *zone) if (!readPassiveLists(packet,card)) return false;
            for (auto& husk : snapshot.husks) if (!readPassiveLists(packet,husk.card)) return false;
            if (!packet.endOfPacket()) {
                if (!(packet >> marker) || marker != DashRescueSnapshotCapability) return false;
                for (auto& piece : snapshot.pieces) {
                    std::uint8_t used = 0;
                    if (!(packet >> used) || used > 1) return false;
                    piece.dashRescueUsedThisRound = used != 0;
                }
                if (!packet.endOfPacket()) {
                    std::uint32_t count = 0;
                    if (!(packet >> marker >> count) || (marker != BoardMarkerSnapshotCapability && marker != BoardMarkerArtCapability) || count > MaxBoardMarkers)
                        return false;
                    const bool markerArt = marker == BoardMarkerArtCapability;
                    std::set<std::tuple<int,int,std::string>> seen;
                    for (std::uint32_t i=0; i<count; ++i) {
                        BoardMarker m;
                        if (!(packet >> m.owner >> m.row >> m.column) || m.owner < 1 || m.owner > 2 ||
                            m.row < 0 || m.row >= BoardSize || m.column < 0 || m.column >= BoardSize || !marker_data::read(packet,m.definition,markerArt) ||
                            !seen.emplace(m.row,m.column,marker_data::nameKey(m.definition.name)).second) return false;
                        snapshot.boardMarkers.push_back(std::move(m));
                    }
                    for (auto& piece : snapshot.pieces) if (!readTraceMarker(packet,piece,markerArt)) return false;
                    for (auto* zone : {&snapshot.hand,&snapshot.foresightChoices,&snapshot.graveyard,&snapshot.exiled,&snapshot.raiseUndeadChoices})
                        for (auto& card : *zone) if (!readTraceMarker(packet,card,markerArt)) return false;
                    for (auto& husk : snapshot.husks) if (!readTraceMarker(packet,husk.card,markerArt)) return false;
                }
            }
        }
        if (!packet.endOfPacket()) return false;
    }
    snapshot.traps = std::move(traps);
    return true;
}
}

#include "game_rules.hpp"
