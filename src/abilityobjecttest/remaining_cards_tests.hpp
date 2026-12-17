#pragma once

#include "../gameserver/game_engine.hpp"
#include "../shared/card_database.hpp"
#include "../client/client_sandbox.hpp"
#include <stdexcept>

template<typename Check>
void testRemainingCards(Check check, const std::vector<card_data::Card>& catalog)
{
    using namespace game_data;
    auto card = [&](const std::string& name) {
        const auto it = std::find_if(catalog.begin(), catalog.end(), [&](const auto& c) { return c.title == name; });
        if (it == catalog.end()) throw std::runtime_error("Missing catalog card " + name);
        sf::Packet packet;
        card_data::writeCard(packet, *it, true, true, true, true, true);
        card_data::Card decoded;
        if (!card_data::readCard(packet, decoded, true, true, true, true, true, true, true, true,
                                true, true, true) || !packet.endOfPacket())
            throw std::runtime_error("Invalid native catalog packet for " + name);
        return toGameCard(decoded);
    };

    const char* roster[] = {
        "Heartwood Sister", "Thorn Griffin", "Quinberry Lark", "Lady Mirrorglace",
        "Sylvan Enchantress", "Sylvan Champion", "Marrowind", "Glimmer Stag", "Sun Sprite",
        "Mossy Giant", "Fairy Ring", "Heartwood", "Thaeron Baelstone", "Ashenfang",
        "Blackthorn Debt Collector", "Blackthorn Alchemist", "Blackthorn Foreman",
        "Blackthorn Lumberjack", "Grove Sister", "Mog", "Grask", "Goblin Ambusher",
        "Braun Stonefist", "Goblin Sharpshooter", "Victor Greyshard", "Fizzlewick Gearwright",
        "Lumber Automaton", "Clockwork Guardian", "Gearjaw", "Remy Croche",
        "Camp Physician", "Blackthorn Engineer", "Black Powder Keg", "Gilded Cage"
    };
    static_assert(std::size(roster) == 34);
    GameCard dummy;
    dummy.title = "Training partner";
    dummy.type = "Unit";
    dummy.health = 8;
    dummy.traits = {"Mechanical"};
    std::array<std::uint8_t, BoardSquares> holes{};
    for (const auto title : roster)
    {
        const auto unit = card(title);
        const auto expect = [&](bool ok, const char* message) {
            check(ok, (unit.title + " - " + message).c_str());
        };
        expect(!unit.activatedAbility || !unit.sacrificeAbility, "at most one button");
        expect(!unit.actions.empty(), "has printed actions");
        GameEngine engine(219, catalog);
        expect(engine.loadScenario({{1, unit, 3, 3, unit.type == "Hero"}, {1, dummy, 2, 3, false},
                                    {2, dummy, 4, 3, false}, {2, dummy, 7, 7, false}},
                                   {}, {}, 0, 0, 1, title, false), "scenario loads");
        auto board = engine.boardPieces();
        board.resize(2);
        board[1].health = 2;
        std::vector<bool> reachable(unit.actions.size());
        bool followsCardOrder = true;
        // The profiles in this set are symmetric. Cover every distance,
        // both states and each type of destination, including a large enemy.
        for (int state : {0, 1})
        for (int owner : {0, 1, 2, 3})
        for (int dr = 0; dr < BoardSize; ++dr)
        for (int dc = 0; dc < BoardSize; ++dc)
        {
            if (dr == 0 && dc == 0) continue;
            board[0].row = board[0].column = 0;
            setPieceActionState(board[0], state);
            board[1].owner = std::min(owner, 2);
            board[1].width = board[1].height = owner == 3 ? 2 : 1;
            board[1].row = owner == 3 ? std::max(0, dr - 1) : dr;
            board[1].column = owner == 3 ? std::max(0, dc - 1) : dc;
            if (board[1].row == 0 && board[1].column == 0) continue;
            const auto pieces = owner ? board : std::vector<Piece>{board.front()};
            int firstLegal = -1;
            for (int i = 0; i < static_cast<int>(unit.actions.size()); ++i)
            {
                if (!resolvePieceAction(pieces, holes, pieces[0], dr, dc, false, i).legal) continue;
                firstLegal = i;
                break;
            }
            const auto selected = bayou::client::firstLegalCardAction(pieces, holes, pieces[0], dr, dc);
            followsCardOrder &= selected.legal == (firstLegal >= 0) && selected.actionIndex == firstLegal;
            if (selected.legal) reachable.at(selected.actionIndex) = true;
        }
        expect(followsCardOrder, "every drag uses the first legal action in card order");
        expect(std::all_of(reachable.begin(), reachable.end(), [](bool b) { return b; }),
               "every printed action can be reached");
        if (!unit.activatedAbility && !unit.sacrificeAbility) continue;
        const bool sacrifice = unit.sacrificeAbility.has_value();
        const auto kind = abilityKind(unit, sacrifice);
        expect(kind != "command" && kind != "swap" && kind != "raise undead", "no follow-up choice");
        const int actor = engine.boardPieces()[0].id;
        const_cast<Piece&>(engine.boardPieces()[1]).health = 2;
        if (unit.health > 1) const_cast<Piece&>(engine.boardPieces()[0]).health = 1;
        expect(engine.useAbility(1, actor, sacrifice), "one button press accepted");
        const auto& result = engine.boardPieces();
        expect(engine.commandingPiece() == 0 && engine.playerState(1).pieceActionUsedThisTurn,
               "resolves immediately and spends action");
        if (kind == "blast")
            expect(result.size() == 2 && result[0].health == 6 &&
                   result[0].owner == 2 && result[1].health == 8, "blast sacrifices source and hits both sides");
        else if (kind == "summon")
            expect(result.size() == 5 && result.back().name == unit.summonTitle &&
                   result.back().column == 4 && result.back().hasActed, "summons ahead exhausted");
        else if (kind == "power boost")
            expect(result[0].power == 0 && result[1].power == 1 && result[2].power == 0, "Rally only boosts allies");
        else if (kind == "area heal")
            expect(result[1].health == (unit.title == "Lumber Automaton" ? 2 : 3) &&
                   result[0].health == (unit.title == "Lumber Automaton" ? 2 : 1), "repair respects radius");
        else if (kind == "silence")
            expect(result[2].silencedTurnsRemaining == 1 && result[3].silencedTurnsRemaining == 0, "local Silence");
        else if (kind == "weaken")
            expect(result[2].weakenedPower == 1 && result[1].weakenedPower == 0, "local Weaken");
        else if (kind == "corrupt the ground")
            expect(engine.snapshotFor(1).traps.size() == 1 && engine.snapshotFor(2).traps.empty(), "private Blight");
        else if (kind == "transform" || kind == "dematerialize")
            expect(result[0].actionState == 1 && result[0].hidden == (kind == "dematerialize"), "state changes immediately");
        else expect(false, "unverified button kind");
    }

    check(abilityKind(card("Prince Vesper")) == "command", "Vesper keeps shared Command");
    {
        GameEngine engine(44, catalog);
        auto guard = dummy;
        guard.passives = {"Bodyguard"};
        const auto keg = card("Black Powder Keg");
        check(engine.loadScenario({{1, keg, 3, 3, false}, {1, dummy, 3, 2, false},
                                   {2, dummy, 3, 4, false}, {2, guard, 3, 5, false}},
                                  {}, {}, 0, 0, 1, "Blast", false), "Blast protection setup");
        auto board = engine.boardPieces();
        board[1].hidden = true;
        board[1].height = 2;
        std::mt19937 rng(44);
        const auto hits = applyBlast(board, activatedAbilitySource(board.front(), true), rng);
        check(hits.size() == 2 && board[1].health == 6, "Blast hits a hidden ally once across its footprint");
        check(board[2].health == 8 && board[3].health == 6, "Bodyguard outside Blast can shield a neighbor");
    }
    for (const auto title : {"Thorn Griffin", "Blackthorn Lumberjack", "Mog"})
    {
        const auto unit = card(title);
        GameEngine engine(32, {});
        engine.loadScenario({{1, unit, 2, 2, false}, {2, dummy, 2, 3, false}}, {}, {}, 0, 0, 1, title, false);
        auto board = engine.boardPieces();
        auto damage = [&]() {
            auto action = resolvePieceAction(board, holes, board[0], 2, board[1].column);
            return action.legal ? damageWithPower(action.damage, effectivePiecePower(board, board[0])) : -1;
        };
        const int base = unit.actions[0].damage;
        check(damage() == base, "ordinary hit retains base damage");
        if (unit.title == "Thorn Griffin") board[1].column = 4;
        else if (unit.title == "Blackthorn Lumberjack")
        {
            board[1].keywords = {"plant"};
            check(damage() == base + 1, "Timber applies to Plant");
            board[1].traits = {"ancient"};
        }
        else --board[0].health;
        check(damage() == base + 1, "conditional bonus applies exactly once");
    }
}
