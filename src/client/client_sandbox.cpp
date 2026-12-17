#include "client_sandbox.hpp"
#include "../shared/game_rules.hpp"
#include "../shared/board_marker_rules.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace bayou::client
{

game_data::ActionResolution firstLegalCardAction(
    const std::vector<game_data::Piece>& visible,
    const std::array<std::uint8_t, game_data::BoardSquares>& holes,
    const game_data::Piece& actor, int row, int column,
    int scriptedIndex, const std::vector<game_data::Piece>* protectionBoard)
{
    const int required = actor.repeatActionIndex >= 0 ? actor.repeatActionIndex : scriptedIndex;
    if (required >= 0)
        return game_data::resolvePieceAction(visible, holes, actor, row, column, false, required, protectionBoard);

    // The selected card lists current-stance actions in their original order.
    // Resolve one index at a time so impact scoring cannot reorder legal rows.
    for (std::size_t i = 0; i < actor.actions.size(); ++i)
    {
        if (actor.actions[i].state != actor.actionState) continue;
        auto action = game_data::resolvePieceAction(
            visible, holes, actor, row, column, false, static_cast<int>(i), protectionBoard);
        if (action.legal) return action;
    }
    return {};
}

namespace
{
game_data::GameCard cardFromDestroyedPiece(const game_data::Piece& piece)
{
    game_data::GameCard card;
    card.title = piece.name;
    card.type = piece.isHero ? "Hero" : "Unit";
    card.traits = piece.traits;
    card.keywords = piece.keywords;
    card.passives = piece.passives;
    card.imagePath = piece.imagePath;
    card.walkAnimPath = piece.walkAnimPath;
    card.idleAnimPath = piece.idleAnimPath;
    card.attackAnimPath = piece.attackAnimPath;
    card.damagedAnimPath = piece.damagedAnimPath;
    card.killedAnimPath = piece.killedAnimPath;
    card.fidgetAnimPath = piece.fidgetAnimPath;
    card.tokenPath = piece.tokenPath;
    card.state1TokenPath = piece.state1TokenPath;
    card.pieceBaseBluePath = piece.pieceBaseBluePath;
    card.pieceBaseRedPath = piece.pieceBaseRedPath;
    card.walkAnimFrames = piece.walkAnimFrames;
    card.idleAnimFrames = piece.idleAnimFrames;
    card.attackAnimFrames = piece.attackAnimFrames;
    card.damagedAnimFrames = piece.damagedAnimFrames;
    card.killedAnimFrames = piece.killedAnimFrames;
    card.fidgetAnimFrames = piece.fidgetAnimFrames;
    card.health = piece.maxHealth;
    card.width = piece.width;
    card.height = piece.height;
    card.attack = piece.attack;
    card.power = piece.power;
    card.abilityRange = piece.abilityRange;
    card.abilityStrength = piece.abilityStrength;
    card.abilityDuration = piece.abilityDuration;
    card.healRange = piece.healRange;
    card.healFilter = piece.healFilter;
    card.shriekRange = piece.shriekRange;
    card.shriekDamage = piece.shriekDamage;
    card.silenceTurns = piece.silenceTurns;
    card.attackRange = piece.attackRange;
    card.movePattern = piece.movePattern;
    card.moveRange = piece.moveRange;
    card.attackingMove = piece.attackingMove;
    card.canControl = piece.canControl;
    card.actions = piece.actions;
    card.activatedAbility=piece.activatedAbility;
    card.sacrificeAbility=piece.sacrificeAbility;
    card.ability = piece.ability;
    card.commandRestriction = piece.commandRestriction;
    card.sacrifice = piece.sacrifice;
    card.summonTitle = piece.summonTitle;
    card.tracesMarkerName = piece.tracesMarkerName;
    card.tracesMarker = piece.tracesMarker;
    card.rebirthTitle = piece.rebirthTitle;
    card.abilityLabels = piece.abilityLabels;
    card.abilityUses = piece.abilityUses;
    card.chrysalisUsed = piece.chrysalisUsed;
    card.raisedFromGraveyard = piece.raisedFromGraveyard;
    return card;
}
}

const game_data::Piece* pieceByIdInSnapshot(const game_data::Snapshot& snapshot, int id)
{
    for (const game_data::Piece& piece : snapshot.pieces)
    {
        if (piece.id == id)
        {
            return &piece;
        }
    }
    return nullptr;
}

game_data::Piece* pieceByIdInSnapshotMutable(game_data::Snapshot& snapshot, int id)
{
    for (game_data::Piece& piece : snapshot.pieces)
    {
        if (piece.id == id)
        {
            return &piece;
        }
    }
    return nullptr;
}

const game_data::Piece* pieceAtInSnapshot(const game_data::Snapshot& snapshot, int row, int column)
{
    return game_data::findPieceAt(snapshot.pieces, row, column);
}

void removePieceFromSnapshot(game_data::Snapshot& snapshot, int id)
{
    snapshot.pieces.erase(
        std::remove_if(snapshot.pieces.begin(), snapshot.pieces.end(), [id](const game_data::Piece& piece) {
            return piece.id == id;
        }),
        snapshot.pieces.end());
    snapshot.enchantments.erase(
        std::remove_if(
            snapshot.enchantments.begin(),
            snapshot.enchantments.end(),
            [id](const game_data::Enchantment& enchantment) {
                return enchantment.target ==
                        static_cast<std::uint8_t>(game_data::EnchantmentTarget::Piece) &&
                    enchantment.targetPieceId == id;
            }),
        snapshot.enchantments.end());
}

PieceDestructionResult destroyPieceInSnapshot(
    game_data::Snapshot& snapshot,
    int& nextPieceId,
    int id,
    const game_data::GameCard* rebirthCard,
    const game_data::GameCard* infestationCard,
    const game_data::GameCard* originalCard)
{
    PieceDestructionResult result;
    game_data::Piece* found = pieceByIdInSnapshotMutable(snapshot, id);
    if (found == nullptr)
    {
        return result;
    }

    if (game_data::reviveUndyingPiece(*found))
    {
        result.revived = true;
        return result;
    }
    const game_data::Piece original = *found;
    const bool canEvacuate = game_data::pieceHasEvacuateSupport(snapshot.pieces, original);
    const bool chrysalisEligible = !original.isHero && !original.chrysalisUsed &&
        game_data::hasKeyword(original.passives, "chrysalis");
    snapshot.pieces.erase(
        std::remove_if(
            snapshot.pieces.begin(),
            snapshot.pieces.end(),
            [id](const game_data::Piece& piece) { return piece.id == id; }),
        snapshot.pieces.end());

    const bool hasValidInfestation = !original.isHero &&
        original.infestationOwner >= 1 && original.infestationOwner <= 2 &&
        infestationCard != nullptr && infestationCard->type == "Unit";
    const bool hasValidRebirth = rebirthCard != nullptr &&
        (rebirthCard->type == "Unit" || rebirthCard->type == "Hero") &&
        !hasValidInfestation;
    const game_data::GameCard* replacementCard = hasValidInfestation
        ? infestationCard
        : (hasValidRebirth ? rebirthCard : nullptr);
    const bool replacementIsInfestation = hasValidInfestation;

    int replacementPieceId = 0;
    if (replacementCard != nullptr &&
        game_data::cardFootprintFree(
            snapshot.pieces,
            *replacementCard,
            original.row,
            original.column))
    {
        spawnSandboxPiece(
            snapshot,
            nextPieceId,
            replacementIsInfestation ? original.infestationOwner : original.owner,
            *replacementCard,
            original.row,
            original.column,
            !replacementIsInfestation && replacementCard->type == "Hero");
        snapshot.pieces.back().hasActed = true;
        replacementPieceId = snapshot.pieces.back().id;
    }

    if (replacementPieceId != 0)
    {
        for (game_data::Enchantment& enchantment : snapshot.enchantments)
        {
            if (enchantment.target ==
                    static_cast<std::uint8_t>(game_data::EnchantmentTarget::Piece) &&
                enchantment.targetPieceId == id)
            {
                enchantment.targetPieceId = replacementPieceId;
                enchantment.targetRow = original.row;
                enchantment.targetColumn = original.column;
            }
        }
    }
    else
    {
        snapshot.enchantments.erase(
            std::remove_if(
                snapshot.enchantments.begin(),
                snapshot.enchantments.end(),
                [id](const game_data::Enchantment& enchantment) {
                    return enchantment.target ==
                            static_cast<std::uint8_t>(game_data::EnchantmentTarget::Piece) &&
                        enchantment.targetPieceId == id;
                }),
            snapshot.enchantments.end());
    }

    if (snapshot.commandingPieceId == id)
    {
        snapshot.commandingPieceId = 0;
    }
    if (snapshot.relentlessPieceId == id)
    {
        snapshot.relentlessPieceId = 0;
    }
    result.replacementSpawned = replacementPieceId != 0;
    result.wasInfestation = replacementIsInfestation && result.replacementSpawned;
    result.wasRebirth = !replacementIsInfestation && result.replacementSpawned;
    if (!result.replacementSpawned && !original.isHero)
    {
        game_data::GameCard destroyedCard = originalCard != nullptr && originalCard->type == "Unit"
            ? *originalCard : cardFromDestroyedPiece(original);
        destroyedCard.chrysalisUsed = original.chrysalisUsed;
        destroyedCard.raisedFromGraveyard = original.raisedFromGraveyard;
        if (original.raisedFromGraveyard)
        {
            destroyedCard.cost = 0;
            destroyedCard.health = 1;
            snapshot.exiled.push_back(std::move(destroyedCard));
        }
        else if (canEvacuate && game_data::pieceOriginalOwner(original) == snapshot.yourPlayer &&
                 static_cast<int>(snapshot.hand.size()) < game_data::MaxHandSize)
        {
            snapshot.hand.push_back(std::move(destroyedCard));
        }
        else if (chrysalisEligible)
        {
            destroyedCard.chrysalisUsed = true;
            snapshot.husks.push_back({game_data::pieceOriginalOwner(original), original.row, original.column, std::move(destroyedCard)});
        }
        else
        {
            snapshot.graveyard.push_back(std::move(destroyedCard));
        }
    }
    return result;
}

int controlledCountInSnapshot(const game_data::Snapshot& snapshot, int playerNumber)
{
    return static_cast<int>(std::count(
        snapshot.control.begin(),
        snapshot.control.end(),
        static_cast<std::uint8_t>(playerNumber)));
}

int heroesAliveInSnapshot(const game_data::Snapshot& snapshot, int playerNumber)
{
    return static_cast<int>(std::count_if(
        snapshot.pieces.begin(),
        snapshot.pieces.end(),
        [playerNumber](const game_data::Piece& piece) {
            return piece.owner == playerNumber && piece.isHero;
        }));
}

void refreshSandboxPlayerSnapshots(game_data::Snapshot& snapshot)
{
    snapshot.players[0].resources = 999;
    snapshot.players[0].controlledSquares = controlledCountInSnapshot(snapshot, 1);
    snapshot.players[0].handCount = static_cast<int>(snapshot.hand.size());
    snapshot.players[0].heroesToPlace = 0;
    snapshot.players[0].heroesAlive = heroesAliveInSnapshot(snapshot, 1);
    snapshot.players[0].drawPileCount = 0;

    snapshot.players[1].resources = 0;
    snapshot.players[1].controlledSquares = controlledCountInSnapshot(snapshot, 2);
    snapshot.players[1].handCount = 0;
    snapshot.players[1].heroesToPlace = 0;
    snapshot.players[1].heroesAlive = heroesAliveInSnapshot(snapshot, 2);
    snapshot.players[1].drawPileCount = 0;
}

void recomputeSandboxControl(game_data::Snapshot& snapshot)
{
    snapshot.control = game_data::recomputeBoardControl(snapshot.control, snapshot.pieces);
}

void spawnSandboxPiece(
    game_data::Snapshot& snapshot,
    int& nextPieceId,
    int owner,
    const game_data::GameCard& card,
    int row,
    int column,
    bool isHero)
{
    game_data::Piece piece;
    piece.id = nextPieceId++;
    piece.owner = owner;
    piece.row = row;
    piece.column = column;
    game_data::populatePieceFromCard(piece, card, isHero);
    piece.hasActed = false;
    snapshot.pieces.push_back(std::move(piece));
    game_data::applyMarkerEntry(snapshot.boardMarkers, snapshot.pieces, snapshot.pieces.back(), -1, -1);
}

game_data::GameCard makeStoryTomCard()
{
    game_data::GameCard card;
    card.title = "Tinkering Tom";
    card.type = "Hero";
    card.traits = {"corrupt"};
    card.imagePath = "cards/tinkering-tom.png";
    card.tokenPath = "characters/tinkeringTom.png";
    card.walkAnimPath = "animations/tinkeringTom-walk.png";
    card.pieceBaseBluePath = "characters/bases/piece-base-blue.png";
    card.pieceBaseRedPath = "characters/bases/piece-base-red.png";
    card.walkAnimFrames = 81;
    card.health = 1;
    card.attack = 0;
    card.attackRange = 1;
    card.movePattern = static_cast<std::uint8_t>(game_data::MovePattern::Omni);
    card.moveRange = 1;
    card.canControl = false;

    game_data::ActionProfile moveAction;
    moveAction.name = "Careful Step";
    moveAction.pattern = static_cast<std::uint8_t>(game_data::MovePattern::Omni);
    moveAction.minRange = 1;
    moveAction.maxRange = 1;
    moveAction.canMove = true;
    moveAction.canAttack = false;
    card.actions.push_back(moveAction);
    return card;
}

} // namespace bayou::client
