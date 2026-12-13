#pragma once

#include "../shared/game_data.hpp"

namespace bayou::client
{

void preferExactDragPattern(const std::vector<game_data::Piece>& pieces, const game_data::Piece& actor,
                            int row, int column, std::vector<int>& choices);
const game_data::Piece* pieceByIdInSnapshot(const game_data::Snapshot& snapshot, int id);
game_data::Piece* pieceByIdInSnapshotMutable(game_data::Snapshot& snapshot, int id);
const game_data::Piece* pieceAtInSnapshot(const game_data::Snapshot& snapshot, int row, int column);
void removePieceFromSnapshot(game_data::Snapshot& snapshot, int id);
struct PieceDestructionResult
{
    bool revived = false;
    bool replacementSpawned = false;
    bool wasRebirth = false;
    bool wasInfestation = false;
};
PieceDestructionResult destroyPieceInSnapshot(
    game_data::Snapshot& snapshot,
    int& nextPieceId,
    int id,
    const game_data::GameCard* rebirthCard,
    const game_data::GameCard* infestationCard,
    const game_data::GameCard* originalCard = nullptr);
int controlledCountInSnapshot(const game_data::Snapshot& snapshot, int playerNumber);
int heroesAliveInSnapshot(const game_data::Snapshot& snapshot, int playerNumber);
void refreshSandboxPlayerSnapshots(game_data::Snapshot& snapshot);
void recomputeSandboxControl(game_data::Snapshot& snapshot);
void spawnSandboxPiece(
    game_data::Snapshot& snapshot,
    int& nextPieceId,
    int owner,
    const game_data::GameCard& card,
    int row,
    int column,
    bool isHero);
game_data::GameCard makeStoryTomCard();

} // namespace bayou::client
