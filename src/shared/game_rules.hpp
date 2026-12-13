#pragma once

#include "game_data.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace game_data
{

// ---- geometry helpers ------------------------------------------------------

inline int squareIndex(int row, int column)
{
    return row * BoardSize + column;
}

inline bool inBounds(int row, int column)
{
    return row >= 0 && row < BoardSize && column >= 0 && column < BoardSize;
}

inline int chebyshev(int r1, int c1, int r2, int c2)
{
    const int dr = r1 > r2 ? r1 - r2 : r2 - r1;
    const int dc = c1 > c2 ? c1 - c2 : c2 - c1;
    return dr > dc ? dr : dc;
}

// The 2x4 rectangle of squares a player starts controlling: four on the
// player's edge column and four on the adjacent inward column.
inline std::array<std::pair<int, int>, 8> homeSquares(int playerNumber)
{
    const int column = playerNumber == 1 ? 0 : BoardSize - 1;
    const int adjacentColumn = playerNumber == 1 ? column + 1 : column - 1;
    constexpr int FirstMiddleRow = (BoardSize - 4) / 2;
    return {{{FirstMiddleRow, column},
             {FirstMiddleRow + 1, column},
             {FirstMiddleRow + 2, column},
             {FirstMiddleRow + 3, column},
             {FirstMiddleRow, adjacentColumn},
             {FirstMiddleRow + 1, adjacentColumn},
             {FirstMiddleRow + 2, adjacentColumn},
             {FirstMiddleRow + 3, adjacentColumn}}};
}

inline int absInt(int value)
{
    return value < 0 ? -value : value;
}

inline const Piece* findPieceAt(const std::vector<Piece>& pieces, int row, int column)
{
    for (const Piece& piece : pieces)
    {
        if (row >= piece.row && row < piece.row + piece.height &&
            column >= piece.column && column < piece.column + piece.width)
        {
            return &piece;
        }
    }
    return nullptr;
}

inline bool pieceFootprintInBounds(const Piece& piece, int row, int column)
{
    return row >= 0 && column >= 0 &&
        row + piece.height <= BoardSize && column + piece.width <= BoardSize;
}

inline bool pieceFootprintFree(
    const std::vector<Piece>& pieces, const Piece& piece, int row, int column)
{
    if (!pieceFootprintInBounds(piece, row, column)) return false;
    for (int r = row; r < row + piece.height; ++r)
        for (int c = column; c < column + piece.width; ++c)
        {
            const Piece* occupant = findPieceAt(pieces, r, c);
            if (occupant != nullptr && occupant != &piece &&
                (piece.id == 0 || occupant->id != piece.id)) return false;
        }
    return true;
}

inline bool pieceFootprintsOverlap(
    const Piece& first,
    int firstRow,
    int firstColumn,
    const Piece& second,
    int secondRow,
    int secondColumn)
{
    return firstRow < secondRow + second.height &&
        secondRow < firstRow + first.height &&
        firstColumn < secondColumn + second.width &&
        secondColumn < firstColumn + first.width;
}

// Intercept exchanges the two pieces' anchor squares while preserving each
// piece's own footprint. A swap is legal only when both resulting footprints
// fit on the board, do not overlap each other, and do not overlap a third
// piece. Authoritative board pieces have unique nonzero ids.
inline bool pieceFootprintsCanSwap(
    const std::vector<Piece>& pieces, const Piece& first, const Piece& second)
{
    if (first.id == second.id ||
        !pieceFootprintInBounds(first, second.row, second.column) ||
        !pieceFootprintInBounds(second, first.row, first.column) ||
        pieceFootprintsOverlap(
            first,
            second.row,
            second.column,
            second,
            first.row,
            first.column))
    {
        return false;
    }

    for (const Piece& other : pieces)
    {
        if (other.id == first.id || other.id == second.id)
        {
            continue;
        }
        if (pieceFootprintsOverlap(
                first,
                second.row,
                second.column,
                other,
                other.row,
                other.column) ||
            pieceFootprintsOverlap(
                second,
                first.row,
                first.column,
                other,
                other.row,
                other.column))
        {
            return false;
        }
    }
    return true;
}

inline bool cardFootprintFree(
    const std::vector<Piece>& pieces, const GameCard& card, int row, int column)
{
    Piece footprint;
    footprint.width = card.width;
    footprint.height = card.height;
    return pieceFootprintFree(pieces, footprint, row, column);
}

inline const Piece* findOtherPieceAt(
    const std::vector<Piece>& pieces, const Piece& piece, int row, int column)
{
    const Piece* occupant = findPieceAt(pieces, row, column);
    return occupant != nullptr && occupant != &piece &&
        (piece.id == 0 || occupant->id != piece.id) ? occupant : nullptr;
}

inline bool piecesAreAdjacent(const Piece& first, const Piece& second);

// Bind is a continuous enemy aura, not a timed status. It does not silence
// buttons or stationary attacks, and ends immediately when its source leaves.
inline bool pieceMovementBound(const std::vector<Piece>& pieces, const Piece& target)
{
    return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& source) {
        return source.id != target.id && source.owner != target.owner &&
            source.health > 0 && hasKeyword(source.passives, "bind") &&
            piecesAreAdjacent(source, target);
    });
}

inline bool slowAllowsMove(const Piece& piece, int toRow, int toColumn)
{
    return piece.slowTurnsRemaining <= 0 || (!piece.movedThisTurn &&
        chebyshev(piece.row, piece.column, toRow, toColumn) <= 1);
}

// Shared rules used by both the authoritative server and the client (for
// highlighting reachable squares). The server remains the source of truth.
inline bool hasLegalMoveGeometry(
    const std::vector<Piece>& pieces,
    const Piece& piece,
    int toRow,
    int toColumn,
    bool allowOccupiedDestination)
{
    if (piece.sleepTurnsRemaining > 0 || piece.rootedTurnsRemaining > 0 || pieceMovementBound(pieces, piece) || !slowAllowsMove(piece, toRow, toColumn) || !pieceFootprintInBounds(piece, toRow, toColumn) ||
        (!allowOccupiedDestination && !pieceFootprintFree(pieces, piece, toRow, toColumn)))
    {
        return false;
    }

    const int dr = toRow - piece.row;
    const int dc = toColumn - piece.column;
    if (dr == 0 && dc == 0)
    {
        return false;
    }

    const MovePattern pattern = static_cast<MovePattern>(piece.movePattern);
    if (pattern == MovePattern::None)
    {
        return false;
    }

    if (pattern == MovePattern::Jump)
    {
        const int adr = absInt(dr);
        const int adc = absInt(dc);
        return (adr == 1 && adc == 2) || (adr == 2 && adc == 1);
    }

    const bool straight = (dr == 0 || dc == 0);
    const bool diagonal = (absInt(dr) == absInt(dc));
    if (pattern == MovePattern::Ortho && !straight)
    {
        return false;
    }
    if (pattern == MovePattern::Diag && !diagonal)
    {
        return false;
    }
    if (pattern == MovePattern::Omni && !(straight || diagonal))
    {
        return false;
    }

    const int steps = absInt(dr) > absInt(dc) ? absInt(dr) : absInt(dc);
    if (steps > piece.moveRange)
    {
        return false;
    }

    const int stepR = (dr > 0) - (dr < 0);
    const int stepC = (dc > 0) - (dc < 0);
    int currentRow = piece.row + stepR;
    int currentColumn = piece.column + stepC;
    while (currentRow != toRow || currentColumn != toColumn)
    {
        if (findPieceAt(pieces, currentRow, currentColumn) != nullptr)
        {
            return false;
        }
        currentRow += stepR;
        currentColumn += stepC;
    }
    return true;
}

inline bool isLegalMove(const std::vector<Piece>& pieces, const Piece& piece, int toRow, int toColumn)
{
    return hasLegalMoveGeometry(pieces, piece, toRow, toColumn, false);
}

inline bool isLegalAttackingMove(
    const std::vector<Piece>& pieces,
    const Piece& piece,
    int toRow,
    int toColumn)
{
    const Piece* target = findPieceAt(pieces, toRow, toColumn);
    return piece.attackingMove && target != nullptr && target->owner != piece.owner &&
        hasLegalMoveGeometry(pieces, piece, toRow, toColumn, true);
}

inline std::pair<int, int> attackingMoveFallbackSquare(const Piece& piece, int targetRow, int targetColumn)
{
    if (static_cast<MovePattern>(piece.movePattern) == MovePattern::Jump)
    {
        return {piece.row, piece.column};
    }

    const int stepR = (targetRow > piece.row) - (targetRow < piece.row);
    const int stepC = (targetColumn > piece.column) - (targetColumn < piece.column);
    return {targetRow - stepR, targetColumn - stepC};
}

inline bool isLegalAttack(const Piece& attacker, const Piece& target)
{
    if (target.owner == attacker.owner || attacker.attack <= 0)
    {
        return false;
    }
    const int rowGap = std::max(
        0,
        std::max(target.row - (attacker.row + attacker.height - 1),
                 attacker.row - (target.row + target.height - 1)));
    const int columnGap = std::max(
        0,
        std::max(target.column - (attacker.column + attacker.width - 1),
                 attacker.column - (target.column + target.width - 1)));
    return std::max(rowGap, columnGap) <= attacker.attackRange;
}

struct ActionResolution
{
    ActionKind kind = ActionKind::Slide;
    bool legal = false;
    bool moves = false;
    bool attacks = false;
    int actionIndex = -1;
    int nextState = 0;
    int targetId = 0;
    std::vector<int> targetIds;
    int damage = 0;
    int heal = 0;
    int statusTurns = 0;
    int slow = 0;
    int cooldownTurns = 0;
    int control = 0;
    int push = 0;
    bool pull = false;
    bool lifedrain = false;
    bool purify = false;
    bool roots = false;
    int repeat = 0;
    int stagingRow = 0;
    int stagingColumn = 0;
};

inline void addActionTarget(ActionResolution& action, const Piece& target)
{
    if (std::find(action.targetIds.begin(), action.targetIds.end(), target.id) == action.targetIds.end())
    {
        action.targetIds.push_back(target.id);
        if (action.targetId == 0)
        {
            action.targetId = target.id;
        }
    }
}

// The schema-11 KingHealConstruct2 action predates "Mechanical" becoming the
// canonical card taxonomy and still stores its target filter as "construct".
// Treat that legacy filter spelling as Mechanical without creating the reverse
// alias: an arbitrary Construct keyword does not make a non-Mechanical target
// repairable.
inline std::string canonicalActionTargetFilter(std::string value)
{
    value = normalizedTrait(std::move(value));
    return value == "construct" ? "mechanical" : value;
}

inline bool pieceHasTraitOrKeyword(const Piece& piece, const std::string& value)
{
    return hasKeyword(piece.traits, value) || hasKeyword(piece.keywords, value) || hasKeyword(piece.passives, value);
}

inline bool pieceMatchesActionTargetFilter(const Piece& target, const std::string& required)
{
    return pieceHasTraitOrKeyword(target, canonicalActionTargetFilter(required));
}

// Each side faces away from its home column. Shelter covers only the one-column
// strip touching the provider's rear edge, across its full height. Occupying any
// square in that strip protects the entire friendly piece.
inline bool pieceIsSheltered(const std::vector<Piece>& pieces, const Piece& target)
{
    return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& provider) {
        if (provider.id == target.id || provider.owner != target.owner ||
            provider.health <= 0 || !hasKeyword(provider.passives, "shelter"))
        {
            return false;
        }
        const int rearColumn = provider.owner == 1
            ? provider.column - 1 : provider.column + provider.width;
        return rearColumn >= target.column && rearColumn < target.column + target.width &&
            target.row < provider.row + provider.height &&
            provider.row < target.row + target.height;
    });
}

inline bool actionCanTarget(
    const std::vector<Piece>& pieces,
    const Piece& piece,
    const Piece& target,
    int damage,
    int heal,
    int control,
    const std::vector<std::string>& targetFilter)
{
    const bool matchesFilter = std::all_of(
        targetFilter.begin(),
        targetFilter.end(),
        [&](const std::string& required) {
            return required == card_data::PurifyActionFlag || required == card_data::RootedActionFlag || pieceMatchesActionTargetFilter(target, required);
        });
    if (!matchesFilter || target.health <= 0)
    {
        return false;
    }
    if (target.owner == piece.owner)
    {
        if (card_data::actionAppliesRooted(targetFilter)) return false;
        return card_data::actionHasPurify(targetFilter) ||
            (heal > 0 && target.health < target.maxHealth);
    }
    if (card_data::actionHasPurify(targetFilter)) return false;
    if (pieceIsSheltered(pieces, target))
    {
        return false;
    }
    // Heroes can never be taken over, so a controlling action has no legal
    // enemy hero target at all.
    if (control > 0 && target.isHero)
    {
        return false;
    }
    return damage > 0 || (damage == 0 && heal == 0);
}

inline std::vector<const Piece*> piecesOverlappingFootprint(
    const std::vector<Piece>& pieces, const Piece& mover, int row, int column)
{
    std::vector<const Piece*> overlaps;
    for (int r = row; r < row + mover.height; ++r)
        for (int c = column; c < column + mover.width; ++c)
            if (const Piece* occupant = findOtherPieceAt(pieces, mover, r, c);
                occupant && std::find(overlaps.begin(), overlaps.end(), occupant) == overlaps.end())
                overlaps.push_back(occupant);
    return overlaps;
}

inline bool actionPatternMatches(
    std::uint8_t patternValue,
    int deltaRow,
    int deltaColumn,
    int minRange,
    int maxRange)
{
    if (deltaRow == 0 && deltaColumn == 0)
    {
        return false;
    }

    const int absoluteRow = absInt(deltaRow);
    const int absoluteColumn = absInt(deltaColumn);
    const int distance = absoluteRow > absoluteColumn ? absoluteRow : absoluteColumn;
    if (distance < minRange || distance > maxRange)
    {
        return false;
    }

    const MovePattern pattern = static_cast<MovePattern>(patternValue);
    if (pattern == MovePattern::None)
    {
        return true;
    }
    if (pattern == MovePattern::Jump)
    {
        return (absoluteRow == 1 && absoluteColumn == 2) ||
               (absoluteRow == 2 && absoluteColumn == 1);
    }

    const bool straight = deltaRow == 0 || deltaColumn == 0;
    const bool diagonal = absoluteRow == absoluteColumn;
    if (pattern == MovePattern::Ortho)
    {
        return straight;
    }
    if (pattern == MovePattern::Diag)
    {
        return diagonal;
    }
    if (pattern == MovePattern::Horizontal)
    {
        return deltaRow == 0;
    }
    if (pattern == MovePattern::Vertical)
    {
        return deltaColumn == 0;
    }
    return straight || diagonal;
}

inline bool actionPathClear(
    const std::vector<Piece>& pieces,
    const Piece& piece,
    int toRow,
    int toColumn,
    bool passThrough)
{
    if (passThrough)
    {
        return true;
    }

    const int deltaRow = toRow - piece.row;
    const int deltaColumn = toColumn - piece.column;
    const bool straight = deltaRow == 0 || deltaColumn == 0;
    const bool diagonal = absInt(deltaRow) == absInt(deltaColumn);
    if (!straight && !diagonal)
    {
        return true;
    }

    const int stepRow = (deltaRow > 0) - (deltaRow < 0);
    const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
    int row = piece.row + stepRow;
    int column = piece.column + stepColumn;
    while (row != toRow || column != toColumn)
    {
        for (int footprintRow = row; footprintRow < row + piece.height; ++footprintRow)
            for (int footprintColumn = column; footprintColumn < column + piece.width; ++footprintColumn)
                if (findOtherPieceAt(pieces, piece, footprintRow, footprintColumn) != nullptr)
                    return false;
        row += stepRow;
        column += stepColumn;
    }
    return true;
}

inline bool rangedActionReachesTarget(
    const std::vector<Piece>& pieces,
    const Piece& attacker,
    const Piece& target,
    const ActionProfile& action)
{
    const int rowGap = std::max(
        0,
        std::max(target.row - (attacker.row + attacker.height - 1),
                 attacker.row - (target.row + target.height - 1)));
    const int columnGap = std::max(
        0,
        std::max(target.column - (attacker.column + attacker.width - 1),
                 attacker.column - (target.column + target.width - 1)));
    const int closestDistance = std::max(rowGap, columnGap);
    if (closestDistance < action.minRange || closestDistance > action.maxRange)
        return false;

    for (int attackerRow = attacker.row; attackerRow < attacker.row + attacker.height; ++attackerRow)
        for (int attackerColumn = attacker.column; attackerColumn < attacker.column + attacker.width; ++attackerColumn)
            for (int targetRow = target.row; targetRow < target.row + target.height; ++targetRow)
                for (int targetColumn = target.column; targetColumn < target.column + target.width; ++targetColumn)
                {
                    const int deltaRow = targetRow - attackerRow;
                    const int deltaColumn = targetColumn - attackerColumn;
                    if (std::max(absInt(deltaRow), absInt(deltaColumn)) != closestDistance)
                        continue;
                    if (!actionPatternMatches(
                            action.pattern, deltaRow, deltaColumn, closestDistance, closestDistance))
                        continue;

                    const bool straight = deltaRow == 0 || deltaColumn == 0;
                    const bool diagonal = absInt(deltaRow) == absInt(deltaColumn);
                    if (!straight && !diagonal)
                        return true;

                    const int stepRow = (deltaRow > 0) - (deltaRow < 0);
                    const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
                    int row = attackerRow + stepRow;
                    int column = attackerColumn + stepColumn;
                    bool clear = true;
                    while (row != targetRow || column != targetColumn)
                    {
                        const Piece* blocker = findPieceAt(pieces, row, column);
                        if (blocker && blocker->id != attacker.id && blocker->id != target.id)
                        {
                            clear = false;
                            break;
                        }
                        row += stepRow;
                        column += stepColumn;
                    }
                    if (clear)
                        return true;
                }
    return false;
}

inline bool piecesAreAdjacent(const Piece& first, const Piece& second)
{
    const int rowGap = std::max(
        0,
        std::max(second.row - (first.row + first.height - 1),
                 first.row - (second.row + second.height - 1)));
    const int columnGap = std::max(
        0,
        std::max(second.column - (first.column + first.width - 1),
                 first.column - (second.column + second.width - 1)));
    return std::max(rowGap, columnGap) == 1;
}

inline constexpr const char* RescuePassive = "Rescue";

// Forced placement, not an action: no action/readiness changes to the rescued
// piece, no movement-path check, and no inspection of square-bound effects.
inline bool tryDashRescue(std::vector<Piece>& pieces, int targetId)
{
    const auto target = std::find_if(pieces.begin(), pieces.end(),
        [targetId](const Piece& p) { return p.id == targetId && p.health > 0; });
    if (target == pieces.end()) return false;
    // When more than one rescuer qualifies, use the lowest board id that
    // actually has a valid destination. Selection never consumes readiness.
    std::vector<Piece*> rescuers;
    for (auto& p : pieces)
        if (p.id != targetId && p.owner == target->owner && p.health > 0 &&
            !p.dashRescueUsedThisRound && hasKeyword(p.passives, RescuePassive) &&
            piecesAreAdjacent(p, *target)) rescuers.push_back(&p);
    std::sort(rescuers.begin(), rescuers.end(),
        [](const Piece* a, const Piece* b) { return a->id < b->id; });
    for (Piece* p : rescuers)
    {
        const int top=p->row-1, left=p->column-1;
        const int bottom=p->row+p->height, right=p->column+p->width;
        std::vector<std::pair<int,int>> ring;
        for (int c=left;c<right;++c) ring.emplace_back(top,c);
        for (int r=top;r<bottom;++r) ring.emplace_back(r,right);
        for (int c=right;c>left;--c) ring.emplace_back(bottom,c);
        for (int r=bottom;r>top;--r) ring.emplace_back(r,left);
        const auto slot=std::find_if(ring.begin(),ring.end(),[&](const auto& spot) {
            return spot.first>=target->row && spot.first<target->row+target->height &&
                spot.second>=target->column && spot.second<target->column+target->width;
        });
        if (slot==ring.end()) continue;
        const auto start=static_cast<std::size_t>(slot-ring.begin());
        for (std::size_t i=1;i<ring.size();++i)
        {
            const auto [r,c]=ring[(start+i)%ring.size()];
            // Preserve the offset from the touched ring square for a larger
            // ally. Validate the complete translated footprint.
            const int row=target->row+r-slot->first, column=target->column+c-slot->second;
            if (!pieceFootprintFree(pieces,*target,row,column)) continue;
            target->row=row;
            target->column=column;
            p->dashRescueUsedThisRound=true;
            return true;
        }
    }
    return false;
}

inline bool dashRescueAttackStillHits(const Piece& relocated, const Piece& attacker,
    const ActionResolution& action, int toRow, int toColumn, int destinationRow, int destinationColumn)
{
    if (relocated.health <= 0) return false;
    if (action.kind == ActionKind::Hop)
    {
        toRow = attacker.row + (destinationRow-attacker.row)/2;
        toColumn = attacker.column + (destinationColumn-attacker.column)/2;
    }
    else if (action.moves && (action.kind == ActionKind::Slide || action.kind == ActionKind::Capture))
    {
        return pieceFootprintsOverlap(relocated, relocated.row, relocated.column,
                                      attacker, destinationRow, destinationColumn);
    }
    return toRow >= relocated.row && toRow < relocated.row+relocated.height &&
           toColumn >= relocated.column && toColumn < relocated.column+relocated.width;
}

// Chebyshev distance between the closest occupied squares of full footprints.
inline int pieceDistance(const Piece& first, const Piece& second)
{
    const int rowGap = std::max(0, std::max(second.row - (first.row + first.height - 1),
        first.row - (second.row + second.height - 1)));
    const int columnGap = std::max(0, std::max(second.column - (first.column + first.width - 1),
        first.column - (second.column + second.width - 1)));
    return std::max(rowGap, columnGap);
}

inline bool pieceHealingBlocked(const std::vector<Piece>& pieces, const Piece& target)
{
    return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& source) {
        return source.id != target.id && source.owner != target.owner && source.health > 0 &&
            hasKeyword(source.passives, "rot aura") && piecesAreAdjacent(source, target);
    });
}

// Silence is a removable negative status affecting activated buttons only.
inline void clearSilence(Piece& target)
{
    target.silencedTurnsRemaining = 0;
    target.silencedExpiryPlayer = 0;
}

inline bool pieceActivatedAbilitiesSilenced(const std::vector<Piece>&, const Piece& target)
{
    return target.silencedTurnsRemaining > 0;
}

inline void applySilence(std::vector<Piece>& pieces, const Piece& source)
{
    const int duration = activatedDuration(source, "silence");
    for (Piece& target : pieces)
    {
        if (target.health <= 0 || target.owner == source.owner || pieceDistance(source, target) > activatedRange(source, "silence")) continue;
        // Refresh, never add durations or shorten a stronger existing status.
        target.silencedTurnsRemaining = std::max(target.silencedTurnsRemaining, duration);
        target.silencedExpiryPlayer = target.owner;
    }
}

// Tick after a full affected-enemy turn, independently of the caster and actions.
inline void updateSilenceAtTurnEnd(std::vector<Piece>& pieces, int playerNumber)
{
    for (Piece& target : pieces)
        if (target.silencedExpiryPlayer == playerNumber && target.silencedTurnsRemaining > 0)
            if (--target.silencedTurnsRemaining == 0) clearSilence(target);
}

// The shared gate covers action, spell, aura and Lifedrain healing. Healing is
// never resurrection; status handling is independent of whether Health rises.
inline void applyActionHealing(const std::vector<Piece>& pieces, Piece& target, int heal, int statusTurns)
{
    if (target.health > 0 && !pieceHealingBlocked(pieces, target))
        target.health = static_cast<int>(std::min<std::int64_t>(target.maxHealth,
            static_cast<std::int64_t>(target.health) + std::max(0, heal)));
    applyDamageStatus(target, 0, statusTurns);
}

// Purify removes only the explicit unit debuffs. In particular, it cannot
// change readiness already spent this turn, ownership, or an enemy aura.
inline void applyPurify(Piece& target)
{
    if (target.health <= 0) return;
    target.disabledTurns = 0;
    target.sleepTurnsRemaining = 0;
    target.rootedTurnsRemaining = 0;
    target.slowTurnsRemaining = 0;
    clearSilence(target);
    target.abilitySilenced = false;
    target.weakenedPower = 0;
}

inline bool pieceCanReceiveAreaHeal(const Piece& source, const Piece& target)
{
    if (target.health <= 0 || source.owner != target.owner ||
        pieceDistance(source, target) > activatedRange(source, "area heal")) return false;
    const auto& filter=source.activatedAbility?source.activatedAbility->targetFilter:source.healFilter;
    if (!filter) return true;
    return std::any_of(filter->begin(), filter->end(),
        [&](const std::string& trait) { return hasKeyword(target.traits, trait) || hasKeyword(target.keywords, trait) || hasKeyword(target.passives, trait); });
}

inline void applyAreaHeal(std::vector<Piece>& pieces, const Piece& source)
{
    for (Piece& target : pieces)
        if (pieceCanReceiveAreaHeal(source, target)) applyActionHealing(pieces, target, activatedStrength(source, "area heal"), 0);
}


// Recompute view-only facts only on a complete board (before hidden redaction).
inline void refreshAuraIndicators(std::vector<Piece>& pieces)
{
    for (Piece& piece : pieces) piece.abilitySilenced = piece.healingBlocked = false;
    std::vector<std::pair<bool, bool>> indicators;
    indicators.reserve(pieces.size());
    for (const Piece& piece : pieces)
        indicators.emplace_back(pieceActivatedAbilitiesSilenced(pieces, piece), pieceHealingBlocked(pieces, piece));
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        pieces[i].abilitySilenced = indicators[i].first;
        pieces[i].healingBlocked = indicators[i].second;
    }
}

inline ActionResolution resolvePieceAction(
    const std::vector<Piece>& pieces,
    const std::array<std::uint8_t, BoardSquares>& holes,
    const Piece& piece,
    int toRow,
    int toColumn,
    bool attackingMovesOnly = false,
    int requiredActionIndex = -1,
    const std::vector<Piece>* shelterBoard = nullptr)
{
    ActionResolution best;
    const std::vector<Piece>& protectionPieces = shelterBoard != nullptr ? *shelterBoard : pieces;
    if (requiredActionIndex < -1 ||
        requiredActionIndex >= static_cast<int>(piece.actions.size()) ||
        !inBounds(toRow, toColumn) || piece.growTurnsRemaining > 0 || piece.disabledTurns > 0 ||
        piece.sleepTurnsRemaining > 0 || piece.rootedTurnsRemaining > 0)
    {
        return best;
    }

    const Piece* destination = findOtherPieceAt(pieces, piece, toRow, toColumn);
    const int deltaRow = toRow - piece.row;
    const int deltaColumn = toColumn - piece.column;

    for (std::size_t index = 0; index < piece.actions.size(); ++index)
    {
        if (requiredActionIndex >= 0 && static_cast<int>(index) != requiredActionIndex)
        {
            continue;
        }
        const ActionProfile& action = piece.actions[index];
        if (action.state != piece.actionState)
        {
            continue;
        }
        const ActionKind kind = static_cast<ActionKind>(action.kind);

        ActionResolution candidate;
        candidate.kind = kind;
        candidate.actionIndex = static_cast<int>(index);
        candidate.nextState = actionNextState(action);
        candidate.damage = action.damage;
        candidate.heal = action.heal;
        candidate.statusTurns = action.statusTurns;
        candidate.slow = action.slow;
        candidate.cooldownTurns = action.cooldownTurns;
        candidate.control = action.control;
        candidate.push = action.push;
        candidate.pull = action.pull && kind == ActionKind::Ranged;
        candidate.lifedrain = action.lifedrain;
        candidate.roots = card_data::actionAppliesRooted(action.targetFilter);
        candidate.purify = card_data::actionHasPurify(action.targetFilter);
        candidate.repeat = action.repeat;
        candidate.stagingRow = piece.row;
        candidate.stagingColumn = piece.column;

        if (kind == ActionKind::Teleport)
        {
            if (action.canMove && destination == nullptr && (deltaRow != 0 || deltaColumn != 0))
            {
                candidate.legal = true;
                candidate.moves = true;
            }
        }
        else if (kind == ActionKind::RallyStep || kind == ActionKind::AssaultStep)
        {
            const int distance = chebyshev(piece.row, piece.column, toRow, toColumn);
            if (action.canMove && distance > 0 &&
                distance >= action.minRange && distance <= action.maxRange &&
                pieceFootprintFree(pieces, piece, toRow, toColumn))
            {
                Piece landing;
                landing.row = toRow;
                landing.column = toColumn;
                landing.width = piece.width;
                landing.height = piece.height;
                candidate.legal = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& neighbor) {
                    const bool friendly = neighbor.owner == piece.owner;
                    return neighbor.id != piece.id && friendly == (kind == ActionKind::RallyStep) &&
                        neighbor.health > 0 && piecesAreAdjacent(landing, neighbor);
                });
                candidate.moves = candidate.legal;
            }
        }
        else if (kind == ActionKind::Tunnel)
        {
            const std::size_t fromIndex = static_cast<std::size_t>(squareIndex(piece.row, piece.column));
            const std::size_t toIndex = static_cast<std::size_t>(squareIndex(toRow, toColumn));
            if (action.canMove && destination == nullptr && holes[fromIndex] != 0 && holes[toIndex] != 0 &&
                (deltaRow != 0 || deltaColumn != 0))
            {
                candidate.legal = true;
                candidate.moves = true;
            }
        }
        else if (kind == ActionKind::Hop)
        {
            const int absoluteRow = absInt(deltaRow);
            const int absoluteColumn = absInt(deltaColumn);
            const bool hopGeometry =
                (absoluteRow == 2 && deltaColumn == 0) ||
                (absoluteColumn == 2 && deltaRow == 0) ||
                (absoluteRow == 2 && absoluteColumn == 2);
            if (action.canMove && destination == nullptr && hopGeometry)
            {
                const Piece* pivot = findPieceAt(
                    pieces,
                    piece.row + deltaRow / 2,
                    piece.column + deltaColumn / 2);
                if (pivot != nullptr)
                {
                    candidate.legal = true;
                    candidate.moves = true;
                    if (action.canAttack &&
                        actionCanTarget(
                            protectionPieces, piece, *pivot, action.damage, action.heal, action.control,
                            action.targetFilter))
                    {
                        candidate.attacks = true;
                        addActionTarget(candidate, *pivot);
                    }
                }
            }
        }
        else if (kind == ActionKind::Ranged)
        {
            if (action.canAttack && destination != nullptr &&
                actionCanTarget(
                    protectionPieces, piece, *destination, action.damage, action.heal, action.control,
                    action.targetFilter) &&
                rangedActionReachesTarget(pieces, piece, *destination, action))
            {
                candidate.legal = true;
                candidate.attacks = true;
                addActionTarget(candidate, *destination);
            }
        }
        else if (kind == ActionKind::Capture)
        {
            if (!action.canMove || !action.canAttack ||
                !actionPatternMatches(
                    action.pattern,
                    deltaRow,
                    deltaColumn,
                    action.minRange,
                    action.maxRange))
            {
                continue;
            }

            const bool jumping = static_cast<MovePattern>(action.pattern) == MovePattern::Jump;
            if (!jumping && !actionPathClear(pieces, piece, toRow, toColumn, action.passThrough))
            {
                continue;
            }

            const std::vector<const Piece*> footprintTargets =
                piecesOverlappingFootprint(pieces, piece, toRow, toColumn);
            if (footprintTargets.empty() || std::any_of(
                    footprintTargets.begin(), footprintTargets.end(),
                    [&](const Piece* target) {
                        return !actionCanTarget(
                            protectionPieces, piece, *target, action.damage, action.heal, action.control,
                            action.targetFilter);
                    }))
            {
                continue;
            }

            candidate.legal = true;
            candidate.moves = true;
            candidate.attacks = true;
            for (const Piece* target : footprintTargets)
                addActionTarget(candidate, *target);
            if (!jumping)
            {
                const int stepRow = (deltaRow > 0) - (deltaRow < 0);
                const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
                candidate.stagingRow = toRow - stepRow;
                candidate.stagingColumn = toColumn - stepColumn;
            }
        }
        else
        {
            if (!actionPatternMatches(
                    action.pattern,
                    deltaRow,
                    deltaColumn,
                    action.minRange,
                    action.maxRange))
            {
                continue;
            }

            const bool jumping = static_cast<MovePattern>(action.pattern) == MovePattern::Jump;
            if (!jumping && !actionPathClear(pieces, piece, toRow, toColumn, action.passThrough))
            {
                continue;
            }

            const std::vector<const Piece*> footprintTargets = action.canMove
                ? piecesOverlappingFootprint(pieces, piece, toRow, toColumn)
                : std::vector<const Piece*>{};
            const bool invalidTargetOverlap = std::any_of(
                footprintTargets.begin(), footprintTargets.end(),
                [&](const Piece* target) {
                    return !actionCanTarget(
                        protectionPieces, piece, *target, action.damage, action.heal, action.control,
                        action.targetFilter);
                });
            if (!invalidTargetOverlap && action.canAttack && !footprintTargets.empty())
            {
                for (const Piece* target : footprintTargets)
                    addActionTarget(candidate, *target);
                candidate.legal = !candidate.targetIds.empty();
                candidate.attacks = candidate.legal;
                candidate.moves = action.canMove;
                if (candidate.moves && !jumping)
                {
                    const int stepRow = (deltaRow > 0) - (deltaRow < 0);
                    const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
                    candidate.stagingRow = toRow - stepRow;
                    candidate.stagingColumn = toColumn - stepColumn;
                }
            }
            else if (destination == nullptr && action.canMove)
            {
                candidate.legal = true;
                candidate.moves = true;
            }
            else if (!invalidTargetOverlap && destination != nullptr && action.canAttack &&
                     actionCanTarget(
                         protectionPieces, piece, *destination, action.damage, action.heal, action.control,
                         action.targetFilter))
            {
                candidate.legal = true;
                candidate.attacks = true;
                candidate.moves = action.canMove;
                addActionTarget(candidate, *destination);
                if (candidate.moves && !jumping)
                {
                    const int stepRow = (deltaRow > 0) - (deltaRow < 0);
                    const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
                    candidate.stagingRow = toRow - stepRow;
                    candidate.stagingColumn = toColumn - stepColumn;
                }
            }
        }

        if (candidate.legal && candidate.moves && !candidate.attacks &&
            !pieceFootprintFree(pieces, piece, toRow, toColumn))
        {
            candidate.legal = false;
        }
        if (candidate.legal && candidate.moves && pieceMovementBound(protectionPieces, piece))
        {
            // A bound unit may strike its adjacent binder without moving first.
            // Advancing is conditional: the executor rechecks Bind after combat,
            // including interception, surviving sources and multiple binders.
            const bool strikesBinder = candidate.attacks &&
                (kind == ActionKind::Slide || kind == ActionKind::Capture) &&
                candidate.stagingRow == piece.row && candidate.stagingColumn == piece.column &&
                std::any_of(protectionPieces.begin(), protectionPieces.end(), [&](const Piece& source) {
                    return source.owner != piece.owner && source.health > 0 &&
                        hasKeyword(source.passives, "bind") && piecesAreAdjacent(source, piece) &&
                        std::find(candidate.targetIds.begin(), candidate.targetIds.end(), source.id) != candidate.targetIds.end();
                });
            if (!strikesBinder) candidate.legal = false;
        }
        if (!candidate.legal || (candidate.moves && !slowAllowsMove(piece, toRow, toColumn)) ||
            (attackingMovesOnly && !(candidate.moves && candidate.attacks)))
        {
            continue;
        }

        // Evaluate conditional hits before movement, using the intended target.
        // Each printed attack gets at most one point from each passive.
        if (candidate.attacks && candidate.damage > 0 && destination && destination->owner != piece.owner)
        {
            if (candidate.moves && pieceDistance(piece, *destination) >= 2 &&
                hasKeyword(piece.passives, "dive attack"))
                candidate.damage = damageWithPower(candidate.damage, 1);
            if (hasKeyword(piece.passives, "timber") &&
                (hasKeyword(destination->traits, "ancient") || hasKeyword(destination->keywords, "plant")))
                candidate.damage = damageWithPower(candidate.damage, 1);
        }

        const int candidateImpact = candidate.attacks
            ? std::max(candidate.damage, candidate.heal) + candidate.statusTurns + (candidate.slow > 0 ? 1 : 0) + candidate.control + candidate.push +
                (candidate.pull ? 1 : 0)
            : 0;
        const int bestImpact = best.attacks
            ? std::max(best.damage, best.heal) + best.statusTurns + (best.slow > 0 ? 1 : 0) + best.control + best.push +
                (best.pull ? 1 : 0)
            : 0;
        if (!best.legal || candidateImpact > bestImpact)
        {
            best = candidate;
        }
    }

    return best;
}

inline bool isLegalPieceMove(
    const std::vector<Piece>& pieces,
    const std::array<std::uint8_t, BoardSquares>& holes,
    const Piece& piece,
    int toRow,
    int toColumn)
{
    const ActionResolution action = resolvePieceAction(pieces, holes, piece, toRow, toColumn);
    return action.legal && action.moves;
}

inline bool isLegalPieceAttack(
    const std::vector<Piece>& pieces,
    const std::array<std::uint8_t, BoardSquares>& holes,
    const Piece& piece,
    int toRow,
    int toColumn)
{
    const ActionResolution action = resolvePieceAction(pieces, holes, piece, toRow, toColumn);
    return action.legal && action.attacks;
}

// ---- dematerialized (hidden) piece handling --------------------------------

// Turns a revealed dematerialized piece spends stunned.
constexpr int HiddenRevealStunTurns = 1;

// Dematerialized pieces exert no control: the shared control map would
// otherwise betray a hidden piece's position as territory flips to its owner.
inline bool pieceExertsControl(const Piece& piece)
{
    return piece.canControl && !piece.hidden;
}

// Recomputes whole-board control from information that is allowed to affect
// the public board. A hidden occupant is treated exactly like an empty square:
// it neither claims nor freezes the square beneath it. Adjacent influence is
// counted once per piece, not once per covered cell of a large footprint.
inline std::array<std::uint8_t, BoardSquares> recomputeBoardControl(
    const std::array<std::uint8_t, BoardSquares>& current,
    const std::vector<Piece>& pieces)
{
    std::array<std::uint8_t, BoardSquares> next = current;
    for (int row = 0; row < BoardSize; ++row)
    {
        for (int column = 0; column < BoardSize; ++column)
        {
            const std::size_t index = static_cast<std::size_t>(squareIndex(row, column));
            const Piece* occupant = findPieceAt(pieces, row, column);
            if (occupant != nullptr && pieceExertsControl(*occupant))
            {
                next[index] = static_cast<std::uint8_t>(occupant->owner);
                continue;
            }

            int influence1 = 0;
            int influence2 = 0;
            std::vector<int> countedPieceIds;
            for (int dr = -1; dr <= 1; ++dr)
            {
                for (int dc = -1; dc <= 1; ++dc)
                {
                    if ((dr == 0 && dc == 0) || !inBounds(row + dr, column + dc))
                    {
                        continue;
                    }
                    const Piece* neighbor = findPieceAt(pieces, row + dr, column + dc);
                    if (neighbor == nullptr || !pieceExertsControl(*neighbor) ||
                        std::find(
                            countedPieceIds.begin(), countedPieceIds.end(), neighbor->id) !=
                            countedPieceIds.end())
                    {
                        continue;
                    }
                    countedPieceIds.push_back(neighbor->id);
                    if (neighbor->owner == 1)
                    {
                        ++influence1;
                    }
                    else if (neighbor->owner == 2)
                    {
                        ++influence2;
                    }
                }
            }

            if (influence1 > influence2)
            {
                next[index] = 1;
            }
            else if (influence2 > influence1)
            {
                next[index] = 2;
            }
            // A tie retains the current controller.
        }
    }
    return next;
}

// The board as one player sees it: opposing dematerialized pieces are absent.
inline std::vector<Piece> piecesVisibleTo(const std::vector<Piece>& pieces, int playerNumber)
{
    std::vector<Piece> visible;
    visible.reserve(pieces.size());
    for (const Piece& piece : pieces)
    {
        if (!piece.hidden || piece.owner == playerNumber)
        {
            visible.push_back(piece);
        }
    }
    return visible;
}

// A piece action resolved against the acting player's view of the board, then
// adjusted for any hidden enemy piece it would actually run into:
//  - an attacking move that reaches the hidden piece strikes it instead,
//  - any other movement halts short of it without dealing damage,
//  - a hop whose landing square is occupied fails entirely (no pivot damage).
// In every collision all hidden pieces overlapped by the mover's footprint at
// the first collision anchor are identified so the caller can materialize and
// stun them.
struct PieceActionOutcome
{
    ActionResolution action;
    int destinationRow = 0;
    int destinationColumn = 0;
    std::vector<int> revealedPieceIds;
};

inline PieceActionOutcome resolvePieceActionThroughHidden(
    const std::vector<Piece>& pieces,
    const std::array<std::uint8_t, BoardSquares>& holes,
    const Piece& piece,
    int toRow,
    int toColumn,
    int requiredActionIndex = -1)
{
    PieceActionOutcome outcome;
    outcome.destinationRow = toRow;
    outcome.destinationColumn = toColumn;

    const std::vector<Piece> visible = piecesVisibleTo(pieces, piece.owner);
    // Hidden pieces still supply passive protection; only path/occupancy checks
    // use the filtered board. This also preserves harmless hops over allies.
    outcome.action = resolvePieceAction(
        visible, holes, piece, toRow, toColumn, false, requiredActionIndex, &pieces);
    if (!outcome.action.legal || !outcome.action.moves)
    {
        return outcome;
    }

    auto hiddenEnemiesOverlappingFootprint = [&](int anchorRow, int anchorColumn) {
        std::vector<const Piece*> hidden;
        for (int row = anchorRow; row < anchorRow + piece.height; ++row)
        {
            for (int column = anchorColumn; column < anchorColumn + piece.width; ++column)
            {
                const Piece* occupant = findOtherPieceAt(pieces, piece, row, column);
                if (occupant == nullptr || !occupant->hidden ||
                    occupant->owner == piece.owner ||
                    std::find(hidden.begin(), hidden.end(), occupant) != hidden.end())
                {
                    continue;
                }
                hidden.push_back(occupant);
            }
        }
        return hidden;
    };

    const ActionProfile& profile =
        piece.actions[static_cast<std::size_t>(outcome.action.actionIndex)];
    const ActionKind kind = static_cast<ActionKind>(profile.kind);
    const bool jumping = static_cast<MovePattern>(profile.pattern) == MovePattern::Jump;
    const bool walksPath = (kind == ActionKind::Slide || kind == ActionKind::Capture) &&
        !jumping && !profile.passThrough;

    std::vector<const Piece*> hiddenBlockers;
    int collisionRow = toRow;
    int collisionColumn = toColumn;
    int stopRow = piece.row;
    int stopColumn = piece.column;
    if (walksPath)
    {
        const int deltaRow = toRow - piece.row;
        const int deltaColumn = toColumn - piece.column;
        const int stepRow = (deltaRow > 0) - (deltaRow < 0);
        const int stepColumn = (deltaColumn > 0) - (deltaColumn < 0);
        int row = piece.row;
        int column = piece.column;
        while (row != toRow || column != toColumn)
        {
            row += stepRow;
            column += stepColumn;
            hiddenBlockers = hiddenEnemiesOverlappingFootprint(row, column);
            if (!hiddenBlockers.empty())
            {
                collisionRow = row;
                collisionColumn = column;
                break;
            }
            stopRow = row;
            stopColumn = column;
        }
    }
    else
    {
        // Jumps, hops, teleports, tunnels, and pass-through moves only collide
        // at the destination footprint; a failed one leaves the piece in place.
        hiddenBlockers = hiddenEnemiesOverlappingFootprint(toRow, toColumn);
    }

    if (hiddenBlockers.empty())
    {
        return outcome;
    }

    for (const Piece* hiddenBlocker : hiddenBlockers)
    {
        outcome.revealedPieceIds.push_back(hiddenBlocker->id);
    }

    // Re-resolve at the first mover anchor whose footprint collides. Resolving
    // at a hidden unit's own anchor can overshoot a multi-square mover beyond
    // the square the player chose. Normal footprint targeting then includes
    // every hidden enemy overlapped at this anchor.
    const ActionResolution strike = resolvePieceAction(
        pieces, holes, piece, collisionRow, collisionColumn, true, requiredActionIndex);
    const auto strikeIncludes = [&](int pieceId) {
        if (!strike.targetIds.empty())
        {
            return std::find(strike.targetIds.begin(), strike.targetIds.end(), pieceId) !=
                strike.targetIds.end();
        }
        return strike.targetId == pieceId;
    };
    if (strike.legal && strike.attacks && strike.moves &&
        std::all_of(
            outcome.revealedPieceIds.begin(),
            outcome.revealedPieceIds.end(),
            strikeIncludes))
    {
        outcome.action = strike;
        outcome.destinationRow = collisionRow;
        outcome.destinationColumn = collisionColumn;
        return outcome;
    }

    // Otherwise the mover bumps into it harmlessly and stops short.
    outcome.action.attacks = false;
    outcome.action.targetId = 0;
    outcome.action.targetIds.clear();
    outcome.action.damage = 0;
    outcome.action.heal = 0;
    outcome.action.push = 0;
    outcome.action.statusTurns = 0;
    outcome.action.slow = 0;
    outcome.action.moves = stopRow != piece.row || stopColumn != piece.column;
    outcome.destinationRow = stopRow;
    outcome.destinationColumn = stopColumn;
    return outcome;
}

inline bool pieceHasDematerialize(const Piece& piece)
{
    return abilityKind(piece) == "dematerialize" ||
        abilityKind(piece,true) == "dematerialize" ||
        hasKeyword(piece.passives, "dematerialize");
}

// Applies every gameplay side effect associated with entering an action state.
// In particular, dematerialize uses state zero as materialized and every other
// state as hidden, regardless of whether the transition came from an ability or
// an action's nextState.
inline void setPieceActionState(Piece& piece, int state)
{
    piece.actionState = state;
    piece.hidden = pieceHasDematerialize(piece) && state != 0;
}

template <typename T>
inline T activatedAbilitySource(const T& piece, bool sacrifice = false)
{
    T source=piece;
    if (const auto definition=abilityDefinition(piece,sacrifice)) {
        applyAbilityDefinition(source,*definition);
        if(sacrifice)source.sacrifice=definition->kind;
        if(definition->kind=="summon")source.summonTitle=definition->summonTitle;
        if constexpr(requires {piece.sacrificeAbilityUses;}) {
            if(sacrifice && piece.sacrificeAbility)source.abilityUses=piece.sacrificeAbilityUses;
        } else source.abilityUses=definition->initialUses;
    }
    return source;
}

inline void advanceActivatedAbilityState(Piece& piece, bool sacrifice = false)
{
    const auto definition=abilityDefinition(piece,sacrifice);
    if (!definition || definition->states.empty()) return;
    const auto state=std::find_if(definition->states.begin(),definition->states.end(),
        [&](const auto& item) { return item.state==piece.actionState; });
    const auto initial=std::find_if(definition->states.begin(),definition->states.end(),
        [](const auto& item) { return item.state==0; });
    if (state!=definition->states.end()) setPieceActionState(piece,state->nextState);
    else if (initial!=definition->states.end()) setPieceActionState(piece,initial->nextState);
}

inline int& remainingAbilityUses(Piece& piece, bool sacrifice)
{
    return sacrifice && piece.sacrificeAbility ? piece.sacrificeAbilityUses : piece.abilityUses;
}

// Materializes a piece that was struck or bumped into while dematerialized and
// stuns it. Damage-based status (if any) is applied separately by the attack.
inline void materializeRevealedPiece(Piece& piece)
{
    setPieceActionState(piece, 0);
    applyDamageStatus(piece, 0, HiddenRevealStunTurns);
}

inline std::string pieceAbilityLabel(const Piece& piece, bool sacrifice = false)
{
    const std::string ability = abilityKind(piece,sacrifice);
    const std::string prefix = sacrifice ? "Sacrifice: " : "";
    if (ability.empty())
    {
        return "";
    }
    const auto& definition=sacrifice?piece.sacrificeAbility:piece.activatedAbility;
    if (definition)
        for (const auto& state:definition->states)
            if (state.state==piece.actionState && !state.label.empty()) return prefix+state.label;
    if (!piece.abilityLabels.empty())
    {
        const std::size_t index = static_cast<std::size_t>(
            piece.actionState % static_cast<int>(piece.abilityLabels.size()));
        if (!piece.abilityLabels[index].empty()) return prefix + piece.abilityLabels[index];
    }
    if (ability == "power boost")
    {
        return prefix + "Power Boost";
    }
    if (ability == "weaken") return prefix + "Weaken";
    if (ability == "corrupt the ground") return prefix + "Corrupt the Ground";
    if (ability == "area heal") return prefix + "Area Heal";
    if (ability == "blast") return prefix + "Blast";
    if (ability == "shriek") return prefix + "Shriek";
    if (ability == "silence") return prefix + "Silence";
    if (ability == "dig")
    {
        return prefix + "Dig";
    }
    if (ability == "summon")
    {
        return prefix + "Summon";
    }
    if (ability == "command")
    {
        return prefix + "Command";
    }
    if (ability == "raise undead")
    {
        return prefix + "Raise Undead";
    }
    if (ability == "swap")
    {
        return prefix + "Swap";
    }
    if (ability == "transform")
    {
        return prefix + "Transform";
    }
    if (ability == "dematerialize")
    {
        return prefix + (piece.actionState == 0 ? "Dematerialize" : "Materialize");
    }
    return prefix + "Use Ability";
}

inline bool pieceHasTrailAbility(const Piece& piece)
{
    return hasKeyword(piece.passives, "trail") && !piece.summonTitle.empty();
}

// Swarm is derived from the current board, never stored as a permanent boost.
// Either owner's same-name neighbors count once each, including large pieces.
inline int pieceSwarmPower(const std::vector<Piece>& pieces, const Piece& piece)
{
    if (!hasKeyword(piece.passives, "swarm")) return 0;
    return static_cast<int>(std::count_if(pieces.begin(), pieces.end(), [&](const Piece& neighbor) {
        return neighbor.id != piece.id && neighbor.health > 0 &&
            neighbor.name == piece.name && piecesAreAdjacent(piece, neighbor);
    }));
}

inline int effectivePiecePower(const std::vector<Piece>& pieces, const Piece& piece)
{
    if (piece.powerIncludesModifiers) return piece.power;
    return static_cast<int>(std::clamp<std::int64_t>(
        static_cast<std::int64_t>(piece.power) + pieceSwarmPower(pieces, piece) +
            (piece.health < piece.maxHealth && hasKeyword(piece.passives, "berserk") ? 1 : 0) -
            piece.weakenedPower,
        std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
}

inline bool pieceCanReceivePowerBoost(const Piece& source, const Piece& target)
{
    return source.id != target.id && source.owner == target.owner && target.health > 0 &&
        pieceDistance(source, target) <= activatedRange(source);
}

inline void applyPowerBoost(std::vector<Piece>& pieces, const Piece& source)
{
    for (Piece& target : pieces)
    {
        if (pieceCanReceivePowerBoost(source, target))
        {
            target.power = static_cast<int>(std::clamp<std::int64_t>(static_cast<std::int64_t>(target.power) + activatedStrength(source), std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
        }
    }
}

inline void clearWeaken(Piece& target) { target.weakenedPower = 0; }
inline bool pieceCanReceiveWeaken(const Piece& source, const Piece& target)
{
    return target.health > 0 && target.owner != source.owner &&
        pieceDistance(source, target) <= activatedRange(source);
}
inline void applyWeaken(std::vector<Piece>& pieces, const Piece& source)
{
    const int strength = activatedStrength(source);
    for (Piece& target : pieces) if (pieceCanReceiveWeaken(source, target))
        target.weakenedPower = static_cast<int>(std::min<std::int64_t>(
            std::numeric_limits<int>::max(), static_cast<std::int64_t>(target.weakenedPower) + strength));
}

// Check before removing the casualty or spawning a death replacement. Only
// living allies can evacuate it; the casualty cannot evacuate itself.
inline bool pieceHasEvacuateSupport(const std::vector<Piece>& pieces, const Piece& casualty)
{
    return !casualty.isHero && std::any_of(
        pieces.begin(), pieces.end(), [&](const Piece& candidate) {
            return candidate.id != casualty.id && candidate.owner == casualty.owner &&
                candidate.health > 0 && hasKeyword(candidate.passives, "evacuate") &&
                piecesAreAdjacent(candidate, casualty);
        });
}

struct PullResult
{
    int movedSquares = 0;
    std::vector<int> revealedPieceIds;
};

// Pulls a surviving target toward the attacker until their footprints are
// adjacent. The target follows the nearest eight-way direction and stops
// early if another piece blocks that route.
inline PullResult applyActionPull(
    std::vector<Piece>& pieces,
    int targetId,
    int attackerId,
    const std::function<void()>& onDisplacement = {})
{
    PullResult result;
    const auto attackerIt = std::find_if(
        pieces.begin(),
        pieces.end(),
        [attackerId](const Piece& piece) { return piece.id == attackerId; });
    const auto targetIt = std::find_if(
        pieces.begin(),
        pieces.end(),
        [targetId](const Piece& piece) { return piece.id == targetId; });
    if (attackerIt == pieces.end() || targetIt == pieces.end() || attackerIt == targetIt)
    {
        return result;
    }

    const Piece& attacker = *attackerIt;
    Piece& target = *targetIt;
    while (target.health > 0 && !piecesAreAdjacent(attacker, target))
    {
        const int nearestAttackerRow = std::clamp(
            target.row, attacker.row, attacker.row + attacker.height - 1);
        const int nearestAttackerColumn = std::clamp(
            target.column, attacker.column, attacker.column + attacker.width - 1);
        const int nearestTargetRow = std::clamp(
            nearestAttackerRow, target.row, target.row + target.height - 1);
        const int nearestTargetColumn = std::clamp(
            nearestAttackerColumn, target.column, target.column + target.width - 1);
        const int stepRow = (nearestAttackerRow > nearestTargetRow) -
            (nearestAttackerRow < nearestTargetRow);
        const int stepColumn = (nearestAttackerColumn > nearestTargetColumn) -
            (nearestAttackerColumn < nearestTargetColumn);
        if (stepRow == 0 && stepColumn == 0)
        {
            break;
        }

        const int nextRow = target.row + stepRow;
        const int nextColumn = target.column + stepColumn;
        if (!pieceFootprintFree(pieces, target, nextRow, nextColumn))
        {
            for (const Piece* blocker :
                 piecesOverlappingFootprint(pieces, target, nextRow, nextColumn))
            {
                if (blocker->hidden &&
                    std::find(
                        result.revealedPieceIds.begin(),
                        result.revealedPieceIds.end(),
                        blocker->id) == result.revealedPieceIds.end())
                {
                    result.revealedPieceIds.push_back(blocker->id);
                }
            }
            break;
        }
        target.row = nextRow;
        target.column = nextColumn;
        if (onDisplacement) onDisplacement();
        ++result.movedSquares;
    }
    return result;
}

// Reveal is a passive keyword: at the end of its owner's turn, every adjacent
// enemy dematerialize piece in state one is forced back to materialized state
// zero. This is a direct state change, so it does not apply the stun used when
// a hidden piece is discovered by movement or an attack.
inline void applyRevealKeywords(std::vector<Piece>& pieces, int owner)
{
    for (const Piece& revealer : pieces)
    {
        if (revealer.owner != owner || !hasKeyword(revealer.passives, "reveal"))
        {
            continue;
        }

        for (Piece& target : pieces)
        {
            if (target.id == revealer.id || target.owner == owner ||
                target.actionState != 1 || !pieceHasDematerialize(target) ||
                !piecesAreAdjacent(revealer, target))
            {
                continue;
            }
            setPieceActionState(target, 0);
        }
    }
}

// Healing aura affects every other piece adjacent to an aura-bearing piece at
// the end of that piece's current owner's turn. The footprint-aware adjacency
// check includes all eight directions for 1x1 pieces and the perimeter of
// larger pieces.
inline void applyHealingAuras(std::vector<Piece>& pieces, int owner)
{
    for (const Piece& aura : pieces)
    {
        if (aura.owner != owner || aura.healingAura <= 0)
        {
            continue;
        }

        for (Piece& target : pieces)
        {
            if (target.id != aura.id && piecesAreAdjacent(aura, target))
            {
                applyActionHealing(pieces, target, aura.healingAura, 0);
            }
        }
    }
}

struct PushResult
{
    int movedSquares = 0;
    int preventedSquares = 0;
    int collisionDamage = 0;
    std::vector<int> revealedPieceIds;
};

// Pushes a surviving enemy directly away from the attack's staging square.
// Each axis is reduced to -1, 0, or 1, selecting one of the eight board
// directions. For large pieces, the target square closest to staging is used.
// Knight offsets therefore push diagonally, toward the nearest eight-way
// approximation of the L-shaped attack vector.
inline PushResult applyActionPush(
    std::vector<Piece>& pieces,
    int targetId,
    int stagingRow,
    int stagingColumn,
    int distance,
    int sourcePower = 0,
    const std::function<void()>& onDisplacement = {})
{
    PushResult result;
    const int requestedSquares = std::max(0, distance);
    if (requestedSquares == 0)
    {
        return result;
    }

    const auto targetIt = std::find_if(
        pieces.begin(),
        pieces.end(),
        [targetId](const Piece& piece) { return piece.id == targetId; });
    if (targetIt == pieces.end())
    {
        return result;
    }

    Piece& target = *targetIt;
    const int nearestTargetRow = std::clamp(
        stagingRow, target.row, target.row + target.height - 1);
    const int nearestTargetColumn = std::clamp(
        stagingColumn, target.column, target.column + target.width - 1);
    const int stepRow = (nearestTargetRow > stagingRow) - (nearestTargetRow < stagingRow);
    const int stepColumn =
        (nearestTargetColumn > stagingColumn) - (nearestTargetColumn < stagingColumn);

    if (stepRow == 0 && stepColumn == 0)
    {
        result.preventedSquares = requestedSquares;
        result.collisionDamage = damageWithPower(result.preventedSquares, sourcePower);
        applyActionDamage(target, result.collisionDamage, 0);
        return result;
    }

    while (target.health > 0 && result.movedSquares < requestedSquares)
    {
        const int nextRow = target.row + stepRow;
        const int nextColumn = target.column + stepColumn;
        if (!pieceFootprintFree(pieces, target, nextRow, nextColumn))
        {
            for (const Piece* blocker :
                 piecesOverlappingFootprint(pieces, target, nextRow, nextColumn))
            {
                if (blocker->hidden &&
                    std::find(
                        result.revealedPieceIds.begin(),
                        result.revealedPieceIds.end(),
                        blocker->id) == result.revealedPieceIds.end())
                {
                    result.revealedPieceIds.push_back(blocker->id);
                }
            }
            break;
        }
        target.row = nextRow;
        target.column = nextColumn;
        if (onDisplacement) onDisplacement();
        ++result.movedSquares;
    }

    if (target.health <= 0) return result; // Trap interruption is not a push collision.
    result.preventedSquares = requestedSquares - result.movedSquares;
    if (result.preventedSquares > 0)
    {
        result.collisionDamage = damageWithPower(result.preventedSquares, sourcePower);
        applyActionDamage(target, result.collisionDamage, 0);
    }
    return result;
}

struct DamageAssignment
{
    int pieceId = 0;
    int damage = 0;
};

struct DamageResolution
{
    std::vector<DamageAssignment> assignments;
    // Bodyguard changes assignments only, leaving this as the selected target
    // so Push, Pull, Infest, and Control stay there. Intercept swaps pieces and
    // changes this id because the Interceptor takes the whole attack.
    int effectiveTargetId = 0;
    bool intercepted = false;
};

// Applies damage using the protection priority shared by the authoritative
// server and local client sandbox. Bodyguard redirection takes precedence over
// Intercept. Intercept is opt-in here because it applies to enemy piece
// attacks, not to damage spells.
template <typename RandomEngine>
inline DamageResolution resolveDamageWithBodyguardsAndIntercepts(
    std::vector<Piece>& pieces,
    int targetId,
    int damage,
    int statusTurns,
    RandomEngine& randomEngine,
    bool allowIntercept,
    const std::function<void()>& onDisplacement = {})
{
    DamageResolution result;
    result.effectiveTargetId = targetId;
    const auto targetIt = std::find_if(
        pieces.begin(),
        pieces.end(),
        [targetId](const Piece& piece) { return piece.id == targetId; });
    if (targetIt == pieces.end())
    {
        return result;
    }

    const Piece& target = *targetIt;
    if (damage > 0 && !hasKeyword(targetIt->passives, "bodyguard"))
    {
        std::vector<int> bodyguardIds;
        for (const Piece& candidate : pieces)
        {
            if (candidate.id != target.id && candidate.owner == target.owner && candidate.health > 0 &&
                hasKeyword(candidate.passives, "bodyguard") &&
                piecesAreAdjacent(target, candidate))
            {
                bodyguardIds.push_back(candidate.id);
            }
        }

        if (!bodyguardIds.empty())
        {
            const int baseDamage = damage / static_cast<int>(bodyguardIds.size());
            const int remainder = damage % static_cast<int>(bodyguardIds.size());
            if (remainder > 0)
            {
                std::shuffle(bodyguardIds.begin(), bodyguardIds.end(), randomEngine);
            }
            for (std::size_t index = 0; index < bodyguardIds.size(); ++index)
            {
                const int assignedDamage = baseDamage +
                    (static_cast<int>(index) < remainder ? 1 : 0);
                if (assignedDamage > 0)
                {
                    result.assignments.push_back({bodyguardIds[index], assignedDamage});
                }
            }
        }
        else if (allowIntercept &&
                 !hasKeyword(target.passives, "intercept"))
        {
            std::vector<int> interceptIds;
            for (const Piece& candidate : pieces)
            {
                if (candidate.id != target.id && candidate.owner == target.owner &&
                    !candidate.interceptUsedThisTurn &&
                    hasKeyword(candidate.passives, "intercept") &&
                    piecesAreAdjacent(target, candidate) &&
                    pieceFootprintsCanSwap(pieces, target, candidate))
                {
                    interceptIds.push_back(candidate.id);
                }
            }

            if (!interceptIds.empty())
            {
                std::uniform_int_distribution<std::size_t> distribution(
                    0, interceptIds.size() - 1);
                const int interceptId = interceptIds[distribution(randomEngine)];
                Piece* interceptor = nullptr;
                for (Piece& candidate : pieces)
                {
                    if (candidate.id == interceptId)
                    {
                        interceptor = &candidate;
                        break;
                    }
                }
                if (interceptor != nullptr)
                {
                    const int targetRow = target.row;
                    const int targetColumn = target.column;
                    targetIt->row = interceptor->row;
                    targetIt->column = interceptor->column;
                    interceptor->row = targetRow;
                    interceptor->column = targetColumn;
                    if (onDisplacement) onDisplacement();
                    interceptor->interceptUsedThisTurn = true;
                    result.effectiveTargetId = interceptor->id;
                    result.intercepted = true;
                }
            }
        }
    }

    if (result.assignments.empty())
    {
        result.assignments.push_back({result.effectiveTargetId, damage});
    }

    // A physical swap may trigger a trap before the incoming attack lands.
    // Do not strike or credit lifedrain for a piece already killed by that trap.
    std::erase_if(result.assignments,[&](const DamageAssignment& assignment) {
        const auto recipient=std::find_if(pieces.begin(),pieces.end(),[&](const Piece& p){return p.id==assignment.pieceId;});
        return recipient==pieces.end() || recipient->health<=0;
    });    for (const DamageAssignment& assignment : result.assignments)
    {
        const auto recipient = std::find_if(
            pieces.begin(),
            pieces.end(),
            [&](const Piece& piece) { return piece.id == assignment.pieceId; });
        if (recipient != pieces.end())
        {
            applyActionDamage(*recipient, assignment.damage, statusTurns);
        }
    }
    return result;
}

// Damage spells retain Bodyguard redirection but do not trigger Intercept.
template <typename RandomEngine>
inline std::vector<DamageAssignment> applyDamageWithBodyguards(
    std::vector<Piece>& pieces,
    int targetId,
    int damage,
    int statusTurns,
    RandomEngine& randomEngine)
{
    return resolveDamageWithBodyguardsAndIntercepts(
               pieces, targetId, damage, statusTurns, randomEngine, false)
        .assignments;
}

// Blast hits both sides once per footprint. As with Shriek, resolve all
// damage before processing deaths so replacements cannot be hit as well.
template <typename RandomEngine>
inline std::vector<DamageAssignment> applyBlast(
    std::vector<Piece>& pieces, const Piece& source, RandomEngine& randomEngine)
{
    const int range = activatedRange(source, "blast");
    const int damage = activatedStrength(source, "blast");
    std::vector<DamageAssignment> assignments;
    for (const auto& target : pieces)
    {
        if (target.id == source.id || target.health <= 0 || pieceDistance(source, target) > range)
            continue;
        const auto hits = applyDamageWithBodyguards(pieces, target.id, damage, 0, randomEngine);
        assignments.insert(assignments.end(), hits.begin(), hits.end());
    }
    return assignments;
}

// Select all living hidden pieces before revealing or dealing damage. Either
// side (including a hidden caster) counts; use nearest footprint squares.
// Revealing this way does not apply the collision stun. Damage follows spell
// protection rules, without attack-only Intercept or Counterstrike effects.
template <typename RandomEngine>
inline std::vector<DamageAssignment> applyShriek(
    std::vector<Piece>& pieces, const Piece& source, RandomEngine& randomEngine)
{
    const int range = activatedRange(source, "shriek");
    const int damage = activatedStrength(source, "shriek");
    std::vector<int> targetIds;
    for (Piece& target : pieces)
    {
        if (target.health > 0 && target.hidden && pieceDistance(source, target) <= range)
        {
            targetIds.push_back(target.id);
            setPieceActionState(target, 0);
        }
    }
    std::vector<DamageAssignment> assignments;
    if (damage > 0)
    {
        for (int targetId : targetIds)
        {
            // A hidden Bodyguard may already have died protecting another
            // target. Do not damage its corpse again (or overflow its health).
            const auto target = std::find_if(pieces.begin(), pieces.end(),
                [targetId](const Piece& piece) { return piece.id == targetId; });
            if (target == pieces.end() || target->health <= 0) continue;
            const auto damageAssignments = applyDamageWithBodyguards(
                pieces, targetId, damage, 0, randomEngine);
            assignments.insert(assignments.end(), damageAssignments.begin(), damageAssignments.end());
        }
    }
    return assignments;
}

// Damage includes overkill, matching applyActionDamage. Never revive a casualty.
inline void applyActionLifedrain(std::vector<Piece>& pieces, int attackerId, int damage,
    int strikeRow = -1, int strikeColumn = -1)
{
    const auto attacker = std::find_if(pieces.begin(), pieces.end(),
        [attackerId](const Piece& piece) { return piece.id == attackerId; });
    if (attacker != pieces.end() && attacker->health > 0 && damage > 0)
    {
        // Moving attacks resolve at their strike position, before the engine
        // commits movement. Spatial healing restrictions must use that square.
        const int originRow = attacker->row;
        const int originColumn = attacker->column;
        if (inBounds(strikeRow, strikeColumn))
        {
            attacker->row = strikeRow;
            attacker->column = strikeColumn;
        }
        applyActionHealing(pieces, *attacker, std::min(damage,
            std::max(0, attacker->maxHealth - attacker->health)), 0);
        attacker->row = originRow;
        attacker->column = originColumn;
    }
}

struct PieceAttackDamageResolution
{
    DamageResolution attack;
    std::vector<DamageAssignment> counterstrike;
    std::vector<DamageAssignment> bristle;
};

// Resolve retaliation before removing casualties, so even a lethal hit triggers
// Counterstrike and Bristle. Intercept changes the attacked unit; Bodyguard only redirects
// damage. Retaliation uses normal Bodyguard protection but is not another attack.
template <typename RandomEngine>
inline PieceAttackDamageResolution resolvePieceAttackDamage(
    std::vector<Piece>& pieces,
    int attackerId,
    int targetId,
    int damage,
    int statusTurns,
    int stagingRow,
    int stagingColumn,
    RandomEngine& randomEngine,
    bool lifedrain = false,
    ActionKind attackKind = ActionKind::Slide,
    int slow = 0,
    const std::function<void()>& onDisplacement = {})
{
    PieceAttackDamageResolution result;
    result.attack = resolveDamageWithBodyguardsAndIntercepts(
        pieces, targetId, damage, statusTurns, randomEngine, true, onDisplacement);
    // Heal from each actual damage assignment before Counterstrike, including
    // redirected damage. Retaliation itself never grants Lifedrain healing.
    if (lifedrain)
    {
        for (const DamageAssignment& assignment : result.attack.assignments)
        {
            applyActionLifedrain(pieces, attackerId, assignment.damage, stagingRow, stagingColumn);
        }
    }
    const auto attacker = std::find_if(pieces.begin(), pieces.end(),
        [attackerId](const Piece& piece) { return piece.id == attackerId; });
    const auto defender = std::find_if(pieces.begin(), pieces.end(),
        [&](const Piece& piece) { return piece.id == result.attack.effectiveTargetId; });
    if (attacker == pieces.end() || defender == pieces.end() ||
        attacker->owner == defender->owner || result.attack.assignments.empty())
    {
        return result;
    }
    defender->slowTurnsRemaining = std::max(defender->slowTurnsRemaining, slow);
    Piece strikingPiece = *attacker;
    strikingPiece.row = stagingRow;
    strikingPiece.column = stagingColumn;
    // The action staging anchor is one square short of the destination; a
    // multi-square mover can already touch/overlap its target at that anchor.
    const bool movingContact =
        (stagingRow != attacker->row || stagingColumn != attacker->column) &&
        pieceFootprintsOverlap(strikingPiece, stagingRow, stagingColumn,
            *defender, defender->row, defender->column);
    const bool counterstrike = defender->counterstrike > 0 &&
        (piecesAreAdjacent(strikingPiece, *defender) || movingContact);
    const bool bristle = attackKind != ActionKind::Ranged &&
        hasKeyword(defender->passives, "bristle");
    if (counterstrike || bristle)
    {
        // Protection is also measured at the strike position. This resolver
        // only changes damage/status; it never inserts or removes pieces.
        const int originRow = attacker->row;
        const int originColumn = attacker->column;
        attacker->row = stagingRow;
        attacker->column = stagingColumn;
        if (counterstrike)
        {
            result.counterstrike = applyDamageWithBodyguards(
                pieces, attackerId, damageWithPower(defender->counterstrike, effectivePiecePower(pieces, *defender)), 0, randomEngine);
        }
        if (bristle)
        {
            // Bristle is fixed damage, independent of Power or attack distance.
            result.bristle = applyDamageWithBodyguards(pieces, attackerId, 1, 0, randomEngine);
        }
        attacker->row = originRow;
        attacker->column = originColumn;
    }
    return result;
}

inline bool pieceCanReceiveCommand(const Piece& commander, const Piece& target)
{
    const Piece source=activatedAbilitySource(commander,commander.sacrificePending && abilityKind(commander,true)=="command");
    return commander.id != target.id && commander.owner == target.owner &&
        !target.hasActed && target.growTurnsRemaining <= 0 && target.disabledTurns <= 0 &&
        pieceDistance(commander, target) <= activatedRange(source) &&
        (!source.commandRestriction ||
         (!source.commandRestriction->empty() && pieceHasTraitOrKeyword(target, *source.commandRestriction)));
}

inline std::string commandTargetQualifier(const std::optional<std::string>& restriction)
{
    return restriction ? " with the " + *restriction + " trait or keyword" : "";
}

inline std::string commandTargetQualifier(const Piece& commander)
{
    const auto source=activatedAbilitySource(commander,commander.sacrificePending && abilityKind(commander,true)=="command");
    return commandTargetQualifier(source.commandRestriction);
}

inline std::pair<int, int> summonDestination(const Piece& piece)
{
    return {piece.row, piece.column + (piece.owner == 1 ? 1 : -1)};
}

inline bool pieceSummonDestinationFree(const std::vector<Piece>& pieces, const Piece& piece)
{
    const auto [row, column] = summonDestination(piece);
    return inBounds(row, column) && findPieceAt(pieces, row, column) == nullptr;
}

inline bool pieceAbilityAvailable(const Piece& piece, bool sacrifice = false)
{
    const std::string ability = abilityKind(piece,sacrifice);
    if (piece.sacrificePending || ability.empty() || piece.growTurnsRemaining > 0 || piece.disabledTurns > 0 ||
        piece.sleepTurnsRemaining > 0)
    {
        return false;
    }
    if (ability == "dig")
    {
        return (sacrifice && piece.sacrificeAbility ? piece.sacrificeAbilityUses : piece.abilityUses) != 0;
    }
    if (ability == "summon")
    {
        const auto definition=abilityDefinition(piece,sacrifice);
        return definition && !definition->summonTitle.empty();
    }
    return ability == "transform" || ability == "dematerialize" || ability == "command" ||
        ability == "raise undead" || ability == "swap" || ability == "power boost" ||
        ability == "blast" || ability == "silence" || ability == "shriek" || ability == "area heal" || ability == "weaken" || ability == "corrupt the ground";
}

inline bool pieceAbilityAvailable(const std::vector<Piece>& pieces, const Piece& piece, bool sacrifice = false)
{
    if (!pieceAbilityAvailable(piece, sacrifice) || pieceActivatedAbilitiesSilenced(pieces, piece))
    {
        return false;
    }
    const std::string ability = abilityKind(piece,sacrifice);
    const Piece source=activatedAbilitySource(piece,sacrifice);
    if (ability == "summon")
    {
        return pieceSummonDestinationFree(pieces, source);
    }
    if (ability == "corrupt the ground")
    {
        const auto definition=abilityDefinition(piece,sacrifice);
        return definition && definition->strength && *definition->strength >= 0 &&
            pieceSummonDestinationFree(pieces,source);
    }
    if (ability == "power boost")
    {
        return std::any_of(pieces.begin(), pieces.end(),
            [&](const Piece& target) { return pieceCanReceivePowerBoost(source, target); });
    }
    if (ability == "command")
    {
        return std::any_of(
            pieces.begin(),
            pieces.end(),
            [&](const Piece& target) { return pieceCanReceiveCommand(source, target); });
    }
    return true;
}

inline bool pieceAbilityAvailable(const Snapshot& snapshot, const Piece& piece, bool sacrifice = false)
{
    if (piece.abilitySilenced || !pieceAbilityAvailable(snapshot.pieces, piece, sacrifice))
    {
        return false;
    }
    if (snapshot.swapChoicePending)
    {
        return false;
    }
    if (abilityKind(piece,sacrifice) == "swap")
    {
        return !snapshot.hand.empty() && snapshot.foresightChoices.empty() &&
            snapshot.raiseUndeadChoices.empty();
    }
    if (abilityKind(piece,sacrifice) != "raise undead")
    {
        return true;
    }
    return static_cast<int>(snapshot.hand.size()) < MaxHandSize &&
        snapshot.raiseUndeadChoices.empty() &&
        std::any_of(
            snapshot.graveyard.begin(),
            snapshot.graveyard.end(),
            [](const GameCard& card) {
                return card.type == "Unit" && hasKeyword(card.traits, "undead");
            });
}

// Undying prevents defeat before any replacement or off-board death handling.
// Keep identity, ownership, attachments, readiness and conditions on the same piece.
inline bool reviveUndyingPiece(Piece& piece)
{
    if (piece.isHero || piece.undyingUsed || !hasKeyword(piece.passives, "undying")) return false;
    piece.undyingUsed = true;
    piece.health = 1;
    piece.sacrificePending = false;
    return true;
}

// Each living piece advances once per controlling-player turn. A blocked
// larger form waits at zero and retries on a later turn without losing the piece.
template <typename CardLookup>
inline void advanceTimedTransformations(std::vector<Piece>& pieces, int playerNumber, CardLookup lookup)
{
    for (Piece& piece : pieces)
    {
        if (piece.owner != playerNumber || piece.health <= 0 || piece.transformTurnsRemaining < 0)
            continue;
        if (piece.transformTurnsRemaining > 0) --piece.transformTurnsRemaining;
        if (piece.transformTurnsRemaining != 0 || piece.transformInto.empty()) continue;

        const auto card = lookup(piece.transformInto);
        if (!card || card->type != "Unit") continue;
        Piece replacement = piece;
        populatePieceFromCard(replacement, *card, piece.isHero);
        if (!pieceFootprintFree(pieces, replacement, piece.row, piece.column)) continue;

        // Keep identity, ownership, attachments and ongoing status effects.
        // The new form starts with its printed health, actions and timer.
        replacement.undyingUsed = piece.undyingUsed;
        replacement.chrysalisUsed = piece.chrysalisUsed;
        replacement.raisedFromGraveyard = piece.raisedFromGraveyard;
        replacement.rootedTurnsRemaining = piece.rootedTurnsRemaining;
        replacement.silencedTurnsRemaining = piece.silencedTurnsRemaining;
        replacement.silencedExpiryPlayer = piece.silencedExpiryPlayer;
        replacement.actionState = 0;
        replacement.hidden = false;
        replacement.repeatActionIndex = -1;
        replacement.repeatActionState = replacement.repeatActionUses = 0;
        replacement.hasActed = piece.hasActed || replacement.growTurnsRemaining > 0;
        piece = std::move(replacement);
    }
}

// Chrysalis markers never occupy board squares. Any living occupant crushes a
// marker permanently, including attack landings and forced movement.
inline bool huskOverlapsPiece(const PendingHusk& husk, const Piece& piece)
{
    return piece.health > 0 && piece.row < husk.row + husk.card.height &&
        piece.row + piece.height > husk.row && piece.column < husk.column + husk.card.width &&
        piece.column + piece.width > husk.column;
}

inline void discardHuskCard(const PendingHusk& husk,
                            std::vector<GameCard>& graveyard, std::vector<GameCard>& exiled)
{
    (husk.card.raisedFromGraveyard ? exiled : graveyard).push_back(husk.card);
}

inline void crushOccupiedHusks(const std::vector<Piece>& pieces, std::vector<PendingHusk>& husks,
                               std::vector<GameCard>& graveyard, std::vector<GameCard>& exiled)
{
    for (auto it = husks.begin(); it != husks.end();)
    {
        const bool crushed = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& piece) {
            return huskOverlapsPiece(*it, piece);
        });
        if (crushed)
        {
            discardHuskCard(*it, graveyard, exiled);
            it = husks.erase(it);
        }
        else ++it;
    }
}

inline void resolveHusksAtTurnStart(std::vector<Piece>& pieces, std::vector<PendingHusk>& husks,
                                   std::vector<GameCard>& graveyard, std::vector<GameCard>& exiled,
                                   int& nextPieceId, int playerNumber)
{
    crushOccupiedHusks(pieces, husks, graveyard, exiled);
    for (auto it = husks.begin(); it != husks.end();)
    {
        if (it->owner != playerNumber) { ++it; continue; }
        if (cardFootprintFree(pieces, it->card, it->row, it->column))
        {
            Piece returned;
            returned.id = nextPieceId++;
            returned.owner = it->owner;
            returned.row = it->row;
            returned.column = it->column;
            populatePieceFromCard(returned, it->card, false);
            returned.health = 1;
            returned.chrysalisUsed = true;
            returned.hasActed = false;
            pieces.push_back(std::move(returned));
        }
        else discardHuskCard(*it, graveyard, exiled); // one chance, not an indefinite retry
        it = husks.erase(it);
    }
}

} // namespace game_data
