    // A small chamfered plate, the shape the rest of the game's chrome uses.
    auto drawCutPlate = [&](sf::Vector2f position,
                            sf::Vector2f size,
                            float cut,
                            sf::Color fill,
                            sf::Color outline,
                            float outlineThickness = 1.0f) {
        const float chamfer = std::min({cut, size.x * 0.5f, size.y * 0.5f});
        sf::ConvexShape plate(8);
        plate.setPoint(0, {position.x + chamfer, position.y});
        plate.setPoint(1, {position.x + size.x - chamfer, position.y});
        plate.setPoint(2, {position.x + size.x, position.y + chamfer});
        plate.setPoint(3, {position.x + size.x, position.y + size.y - chamfer});
        plate.setPoint(4, {position.x + size.x - chamfer, position.y + size.y});
        plate.setPoint(5, {position.x + chamfer, position.y + size.y});
        plate.setPoint(6, {position.x, position.y + size.y - chamfer});
        plate.setPoint(7, {position.x, position.y + chamfer});
        plate.setFillColor(fill);
        plate.setOutlineThickness(outlineThickness);
        plate.setOutlineColor(outline);
        window.draw(plate);
    };

    // Stand-in for a piece whose token art is missing. A framed cameo standing on
    // the plinth reads as deliberate; the flat owner-coloured circle it replaces
    // read as an unfinished asset.
    auto drawPieceCameo = [&](sf::Vector2f anchor,
                              float scale,
                              int owner,
                              const std::string& imagePath,
                              sf::Color tint) {
        const float width = 46.0f * scale;
        const float height = 56.0f * scale;
        const sf::Vector2f position{
            anchor.x - width * 0.5f,
            anchor.y + PieceStandOffset * scale - height - 4.0f * scale};

        drawCutPlate(
            position,
            {width, height},
            7.0f * scale,
            withAlpha(ownerColorDeep(owner), tint.a),
            withAlpha(BoardBrass, tint.a),
            1.6f);
        if (sf::Texture* art = cardArtTexture(imagePath))
        {
            drawContainSprite(
                window,
                *art,
                {{position.x + 3.5f * scale, position.y + 3.5f * scale},
                 {width - 7.0f * scale, height - 7.0f * scale}},
                tint);
        }
        else
        {
            // No art at all: an engraved arcane sigil rather than a blank plate.
            const sf::Vector2f center{anchor.x, position.y + height * 0.5f};
            drawEllipseOutline(
                window, center, width * 0.24f, width * 0.24f, 1.6f,
                withAlpha(BoardArcane, tint.a));
            drawEllipseOutline(
                window, center, width * 0.12f, width * 0.12f, 1.2f,
                withAlpha(BoardBrassBright, static_cast<int>(tint.a * 0.7f)));
        }
        drawCutPlate(
            {position.x + 2.0f * scale, position.y + 2.0f * scale},
            {width - 4.0f * scale, height - 4.0f * scale},
            5.0f * scale,
            sf::Color::Transparent,
            withAlpha(BoardBrassBright, static_cast<int>(tint.a * 0.5f)),
            1.0f);
    };

    // A hand card. Laid out like a physical card — art window on top, name band,
    // then stat pips — rather than the stack of debug lines ("HP 8", "Actions 2")
    // over a 30px thumbnail that it replaces.
    auto drawGameCardFace = [&](sf::Vector2f position,
                               const game_data::GameCard& card,
                               bool selected,
                               bool affordable,
                               float readableWidth,
                               unsigned int minimumNameSize = 0) {
        const float width = HandCardWidth;
        const float height = HandCardHeight;
        const sf::Color frame = selected
            ? BoardBrassBright
            : (affordable ? BoardBrass : sf::Color(92, 76, 58));
        const sf::Color artTint = affordable ? sf::Color::White : sf::Color(122, 118, 116);
        const sf::Color inkColor = affordable ? BoardParchment : BoardParchmentMuted;

        if (selected)
        {
            // Lifted card: a warm bloom behind it reads as "picked up".
            drawCutPlate(
                {position.x - 3.0f, position.y - 3.0f},
                {width + 6.0f, height + 6.0f},
                9.0f,
                withAlpha(BoardBrassBright, 46),
                withAlpha(BoardBrassBright, 170),
                1.4f);
        }
        drawCutPlate(
            {position.x + 2.0f, position.y + 3.0f},
            {width, height},
            7.0f,
            sf::Color(0, 0, 0, 150),
            sf::Color::Transparent,
            0.0f);
        drawCutPlate(
            position,
            {width, height},
            7.0f,
            selected ? sf::Color(42, 32, 20, 246) : sf::Color(16, 22, 23, 244),
            frame,
            1.6f);

        // Art window fills the upper half, framed and seated in a recess.
        const sf::Vector2f artPosition{position.x + 5.0f, position.y + 5.0f};
        const sf::Vector2f artSize{width - 10.0f, height * 0.51f};
        drawCutPlate(artPosition, artSize, 4.0f, sf::Color(6, 10, 11), sf::Color(52, 40, 26), 1.0f);
        if (sf::Texture* art = cardArtTexture(card.imagePath))
        {
            drawCoverSprite(
                window, *art, {{artPosition.x + 1.0f, artPosition.y + 1.0f},
                               {artSize.x - 2.0f, artSize.y - 2.0f}}, artTint);
        }
        // Gradient scrim along the art's lower edge, so the name band never sits
        // on a bright patch of illustration.
        sf::VertexArray scrim(sf::PrimitiveType::TriangleFan, 4);
        const float scrimTop = artPosition.y + artSize.y * 0.25f;
        const float scrimBottom = artPosition.y + artSize.y - 1.0f;
        scrim[0] = {{artPosition.x + 1.0f, scrimTop}, sf::Color(6, 10, 11, 0)};
        scrim[1] = {{artPosition.x + artSize.x - 1.0f, scrimTop}, sf::Color(6, 10, 11, 0)};
        scrim[2] = {{artPosition.x + artSize.x - 1.0f, scrimBottom}, sf::Color(6, 10, 11, 226)};
        scrim[3] = {{artPosition.x + 1.0f, scrimBottom}, sf::Color(6, 10, 11, 226)};
        window.draw(scrim);

        // Name band across the art's foot. Wrapped over two lines rather than
        // elided, so a card is identifiable without hovering it.
        readableWidth = std::clamp(readableWidth, 38.0f, width);
        const unsigned int nameSize = std::max(
            minimumNameSize, readableWidth < width ? 9U : 10U);
        const float nameWidth = readableWidth - 16.0f;
        const std::vector<std::string> nameLines =
            wrapText(font, card.title, nameSize, nameWidth);
        const std::size_t shownLines = std::min<std::size_t>(2, nameLines.size());
        // Reserve both outlines and a gap between lines, including when
        // descenders round out to an extra pixel at 720p.
        const float lineHeight = static_cast<float>(nameSize) + 5.0f;
        const float lastLineCenter = scrimBottom - 1.0f - lineHeight * 0.5f;
        for (std::size_t line = 0; line < shownLines; ++line)
        {
            const bool truncated = line + 1 == shownLines && nameLines.size() > shownLines;
            const std::string value = nameLines[line] + (truncated ? "..." : "");
            // A single word can extend past the wrap width. Fit small overruns
            // inside the art before shortening the name of a selectable card.
            sf::Text nameText(font, elideToWidth(font, value, nameSize, nameWidth * 1.18f), nameSize);
            nameText.setFillColor(inkColor);
            nameText.setOutlineThickness(0.9f);
            nameText.setOutlineColor(sf::Color(0, 0, 0, 225));
            const float nameInk = nameText.getLocalBounds().size.x;
            if (nameInk > nameWidth) nameText.setScale({nameWidth / nameInk, 1.0f});
            centerText(nameText,
                {position.x + readableWidth * 0.5f,
                 lastLineCenter - lineHeight * static_cast<float>(shownLines - 1 - line)});
            drawCrispText(window, nameText);
        }

        drawSeparatorRule(
            window, {position.x + 7.0f, artPosition.y + artSize.y + 4.0f}, width - 14.0f);

        // Stat pip: card health for bodies, an effect line for spells.
        const float statY = artPosition.y + artSize.y + 9.0f;
        const auto drawStatPip = [&](sf::Vector2f pipPosition,
                                     float pipWidth,
                                     const std::string& glyph,
                                     const std::string& value,
                                     sf::Color accent) {
            drawCutPlate(
                pipPosition,
                {pipWidth, 17.0f},
                5.0f,
                sf::Color(8, 13, 14, 232),
                withAlpha(accent, affordable ? 200 : 130),
                1.0f);
            if (!glyph.empty())
            {
                sf::Text glyphText(font, glyph, 10);
                glyphText.setFillColor(withAlpha(accent, affordable ? 244 : 205));
                centerText(glyphText, {pipPosition.x + 13.0f, pipPosition.y + 8.5f});
                drawCrispText(window, glyphText);
            }
            sf::Text valueText(font, value, 12);
            const float maxWidth = glyph.empty() ? pipWidth - 8.0f : pipWidth - 28.0f;
            while (valueText.getCharacterSize() > 9 && valueText.getLocalBounds().size.x > maxWidth)
            {
                valueText.setCharacterSize(valueText.getCharacterSize() - 1);
            }
            if (valueText.getLocalBounds().size.x > maxWidth)
            {
                valueText.setScale({maxWidth / valueText.getLocalBounds().size.x, 1.0f});
            }
            valueText.setFillColor(inkColor);
            centerText(valueText, {pipPosition.x + pipWidth * (glyph.empty() ? 0.5f : 0.66f),
                                   pipPosition.y + 8.5f});
            drawCrispText(window, valueText);
        };

        if (card.type == "Unit" || card.type == "Hero")
        {
            drawStatPip(
                {position.x + 7.0f, statY}, width - 14.0f, "HP", std::to_string(card.health),
                sf::Color(132, 198, 122));
        }
        else
        {
            std::string effectLabel;
            if (card.effect == "damage")
            {
                effectLabel = "Deal " + std::to_string(card.power);
            }
            else if (card.effect == "heal")
            {
                effectLabel = "Heal " + std::to_string(card.power);
            }
            else if (game_data::isResourcesEffect(card))
            {
                effectLabel = "+" + std::to_string(card.power) + " Resources";
            }
            else if (card.effect == "resourceDrain")
            {
                effectLabel = "Drain " + std::to_string(card.power);
            }
            if (!effectLabel.empty())
            {
                drawStatPip(
                    {position.x + 7.0f, statY}, width - 14.0f, "",
                    effectLabel, sf::Color(186, 138, 234));
            }
        }

        // Type footer.
        const std::string type = card.type == "Hero" ? "HERO" : card.type;
        sf::Text typeText(font, type, 10);
        if (typeText.getLocalBounds().size.x > width - 12.0f)
        {
            typeText.setCharacterSize(9);
            typeText.setString(elideToWidth(font, type, 9, width - 12.0f));
        }
        typeText.setFillColor(withAlpha(BoardParchmentMuted, affordable ? 250 : 215));
        centerText(typeText, {position.x + width * 0.5f, position.y + height - 8.0f});
        drawCrispText(window, typeText);

        // Inset the gem so it clears adjacent cards and the keyboard focus ring.
        const int displayedCost = card.type == "Hero" ? card.heroCost : card.cost;
        const sf::Vector2f gemCenter{position.x + 10.0f, position.y + 9.0f};
        sf::CircleShape gemShadow(12.0f, 20);
        gemShadow.setOrigin({12.0f, 12.0f});
        gemShadow.setPosition({gemCenter.x + 1.0f, gemCenter.y + 1.5f});
        gemShadow.setFillColor(sf::Color(0, 0, 0, 160));
        window.draw(gemShadow);
        sf::CircleShape gem(11.0f, 20);
        gem.setOrigin({11.0f, 11.0f});
        gem.setPosition(gemCenter);
        gem.setFillColor(affordable ? sf::Color(38, 62, 74, 250) : sf::Color(46, 38, 34, 250));
        gem.setOutlineThickness(1.6f);
        gem.setOutlineColor(affordable ? BoardBrassBright : sf::Color(104, 84, 62));
        window.draw(gem);
        sf::Text costText(font, std::to_string(displayedCost), 13);
        costText.setFillColor(inkColor);
        costText.setOutlineThickness(1.0f);
        if (costText.getLocalBounds().size.x > 18.0f)
        {
            costText.setScale({18.0f / costText.getLocalBounds().size.x, 1.0f});
        }
        centerText(costText, gemCenter);
        drawCrispText(window, costText);

        if (!affordable)
        {
            // Unplayable cards take a cool scrim, so affordability reads without
            // having to compare the gem against the resources figure.
            drawCutPlate(
                position, {width, height}, 7.0f, sf::Color(8, 14, 20, 40),
                sf::Color::Transparent, 0.0f);
        }
    };

    auto appendNamedPassiveRuleDescriptions = [&](DetailRows& descriptions,
                                             const std::vector<std::string>& passives,
                                             const std::string& summonTitle,
                                             const std::optional<marker_data::Definition>& traces) {
        const sf::Color keywordColor(146, 206, 226);
        if (game_data::hasKeyword(passives, "traces") && traces)
        {
            const std::string eligible = traces->eligibility == marker_data::Eligibility::Friendly ? "friendly piece"
                : traces->eligibility == marker_data::Eligibility::Enemy ? "enemy piece" : "piece";
            const std::string strength = std::to_string(traces->strength);
            const std::string effect = traces->effect == marker_data::Effect::Heal
                ? "heals for " + strength + " Health (even if no Health is restored)"
                : "deals " + strength + " damage";
            descriptions.push_back({"Traces: after surviving a regular move, leave " + traces->name +
                " on this unit's starting square. The first " + eligible + " to enter consumes the public marker, which " +
                effect + ".", keywordColor});
        }
        if (game_data::hasKeyword(passives, "bind"))
            descriptions.push_back({"Bind - Adjacent enemies cannot move away. They can still use stationary attacks or abilities.", keywordColor});
        if (game_data::hasKeyword(passives, "bristle"))
            descriptions.push_back({"Bristle - Return 1 damage when hit by a non-ranged attack, even if defeated.", keywordColor});
        if (game_data::hasKeyword(passives, "berserk"))
            descriptions.push_back({"Berserk - Gain 1 Power while below full Health.", keywordColor});
        if (game_data::hasKeyword(passives, "dive attack"))
            descriptions.push_back({"Dive Attack - Moving attacks deal 1 extra damage from at least two squares away.", keywordColor});
        if (game_data::hasKeyword(passives, "timber"))
            descriptions.push_back({"Timber - Deal 1 extra damage to Ancient or Plant targets.", keywordColor});
        if (game_data::hasKeyword(passives, "swarm"))
        {
            descriptions.push_back({
                "Swarm: +1 Power for each adjacent unit with the same name, on either side. Diagonals count; each large unit counts once. The bonus lasts only while adjacent.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "relentless"))
        {
            descriptions.push_back({
                "Relentless: after this piece destroys a piece, only it may take one immediate extra action. Card plays, draws, discards, other pieces, and other abilities wait; another destruction can chain, or End Turn may stop the chain.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "shelter"))
        {
            descriptions.push_back({
                "Shelter: friendly pieces occupying a square immediately behind this piece cannot be attacked by enemy pieces. Behind is toward its owner's home edge and spans its full rear edge for large pieces. Spells and friendly healing are unaffected.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "bodyguard"))
        {
            descriptions.push_back({
                "Bodyguard: positive damage aimed at an adjacent friendly non-Bodyguard is redirected among all adjacent friendly Bodyguards and split as evenly as possible. Each Bodyguard assigned damage also takes that action's Disable; zero-damage Disable, Push, Pull, Infest, and Control still affect the originally selected unit. Indivisible leftover damage is assigned randomly. Bodyguard resolves before Intercept.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "intercept"))
        {
            descriptions.push_back({
                "Intercept: when a positive-damage enemy piece attack targets an adjacent friendly piece, this piece automatically swaps in and takes that attack if it has not intercepted since its last owner-turn start. If several legal Interceptors qualify, one is chosen uniformly at random. Both full footprints must exchange legally; otherwise the original target is hit. Acting, Disable, Sleep, and Growth do not prevent Intercept. It cannot protect a Bodyguard or another Intercept, and zero-damage attacks and spells do not trigger it.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "rescue"))
            descriptions.push_back({"Rescue: once per round, when another adjacent ally is attacked, move that ally to the first empty legal adjacent square clockwise around this unit, starting after its current square. The attack misses if the ally leaves the attacked square. No legal square means the rescue stays ready.", keywordColor});
        if (game_data::hasKeyword(passives, "undying"))
            descriptions.push_back({"Undying: the first time this unit would be defeated, revive it on the board with 1 Health. Once per board lifetime; keeps its identity, attachments and conditions. This is not a kill.", keywordColor});
        if (game_data::hasKeyword(passives, "chrysalis"))
        {
            descriptions.push_back({
                "Chrysalis: once per card per game, defeat leaves a nonblocking Husk. Enemy occupation crushes it. At your next turn, return with 1 Health only if its footprint is empty. Replacement, exile and Evacuate rules resolve first.",
                sf::Color(190, 214, 154)});
        }
        if (game_data::hasKeyword(passives, "evacuate"))
        {
            descriptions.push_back({
                "Evacuate: when an adjacent friendly Unit is killed, return its base card to its owner's hand if there is room. Includes diagonals. Does not save this piece itself or Heroes. Rebirth, infestation, and raised-Undead exile resolve first.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "trail"))
        {
            descriptions.push_back({
                summonTitle.empty()
                    ? "Trail unavailable: this live card does not name the Unit its Trail would create."
                    : "Trail: after this piece moves, create " + summonTitle +
                        " where it started. The new Unit cannot act until its owner's next turn.",
                summonTitle.empty() ? sf::Color(225, 170, 150) : keywordColor});
        }
        if (game_data::hasKeyword(passives, "foresight"))
        {
            descriptions.push_back({
                "Foresight: every paid 50-Resource draw reveals up to one plus the number of your Foresight pieces, limited by the cards left in your deck. Keep one; put the rest on the bottom. Choosing completes that same paid draw; it is not a second command.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "reveal"))
        {
            descriptions.push_back({
                "Reveal: at the end of this piece's owner's turn, every adjacent enemy in Dematerialize state 1 returns directly to visible state 0. This passive reveal does not apply Disable.",
                keywordColor});
        }
        if (game_data::hasKeyword(passives, "dematerialize"))
        {
            descriptions.push_back({
                "Dematerialize: while in a nonzero action state, opponents cannot see this piece and it exerts no square control. Movement, Push, Pull, Unit deployment, or Summon collisions materialize it and make it Disabled for its next owner-turn activation; Reveal returns state 1 directly to state 0 without applying Disable.",
                keywordColor});
        }
    };

    auto appendAbilityRuleDescription = [&](DetailRows& descriptions,
                                            const auto& original,
                                            int state,
                                            bool sacrifice = false) {
        const auto source=game_data::activatedAbilitySource(original,sacrifice);
        const std::string ability = game_data::abilityKind(source,sacrifice);
        if (ability.empty())
        {
            return;
        }
        std::string label = "Use Ability";
        const auto& labels = source.abilityLabels;
        if (!labels.empty())
        {
            label = labels[static_cast<std::size_t>(
                std::max(0, state) % static_cast<int>(labels.size()))];
        }
        else if (ability == "weaken") label = "Weaken";
        else if (ability == "area heal") label = "Area Heal";
        else if (ability == "silence") label = "Silence";
        else if (ability == "blast") label = "Blast";
        else if (ability == "shriek") label = "Shriek";
        else if (ability == "dig") label = "Dig";
        else if (ability == "summon") label = "Summon";
        else if (ability == "command") label = "Command";
        else if (ability == "power boost") label = "Power Boost";
        else if (ability == "transform") label = "Transform";
        else if (ability == "dematerialize")
            label = state == 0 ? "Dematerialize" : "Materialize";

        std::string rule;
        sf::Color color(210, 216, 228);
        if (ability == "dig")
        {
            rule = "marks this piece's square as a hole; Tunnel actions travel between marked holes";
        }
        else if (ability == "summon")
        {
            if (source.summonTitle.empty())
            {
                descriptions.push_back({
                    std::string(sacrifice ? "Sacrifice" : "Ability") + " unavailable: this live card names Summon but defines no Unit to create.",
                    sf::Color(225, 170, 150)});
                return;
            }
            rule = "creates " + source.summonTitle +
                " in the square directly in front (right for Player 1, left for Player 2); the new Unit cannot act until its owner's next turn. If an opposing hidden piece is there, Summon instead spends this action, creates no Unit, and materializes that piece Disabled for its next owner-turn activation";
        }
        else if (ability == "silence")
        {
            rule = "applies removable negative Silence to living enemies within " + std::to_string(game_data::activatedRange(source, ability.c_str())) + " squares for " +
                std::to_string(game_data::activatedDuration(source, ability.c_str())) + " affected-enemy turns; blocks activated abilities only, not attacks, movement or passives. Later entrants are unaffected";
        }
        else if (ability == "corrupt the ground")
        {
            if (labels.empty()) label = "Corrupt the Ground";
            rule = "places a Blight in the empty square directly in front, visible only to its owner. Deals " +
                std::to_string(game_data::activatedStrength(source, ability.c_str())) +
                " damage once when an enemy crosses or lands on it. Jumpers trigger it only on landing. "
                "Flyers and friendly units ignore it. If a hidden enemy occupies the square, the ability reveals it instead and spends the action";
        }
        else if (ability == "blast")
        {
            rule = "deals " + std::to_string(game_data::activatedStrength(source)) +
                " damage to every other piece within " + std::to_string(game_data::activatedRange(source)) +
                " square(s), including allies and hidden pieces. Bodyguards protect as usual";
        }
        else if (ability == "shriek")
        {
            rule = "reveals all hidden units within " + std::to_string(game_data::activatedRange(source, ability.c_str())) +
                " squares, friend or foe, including this unit if hidden; includes diagonals and full footprints. Revealing alone does not Disable. " +
                (game_data::activatedStrength(source, ability.c_str()) > 0 ? "Deals " + std::to_string(game_data::activatedStrength(source, ability.c_str())) +
                    " damage to each revealed unit (Bodyguard protection applies)" : "Deals no damage");
        }
        else if (ability == "weaken") {
            rule = "gives enemies within " + std::to_string(game_data::activatedRange(source, ability.c_str())) + " squares a permanent stacking -" + std::to_string(game_data::activatedStrength(source, ability.c_str())) + " Power negative status; final damage cannot be below zero";
        }
        else if (ability == "area heal") {
            const int range = game_data::activatedRange(source);
            rule = "restores " + std::to_string(game_data::activatedStrength(source)) + " Health to ";
            rule += range == 0 ? "this unit" : "friendly units within " + std::to_string(range) + " squares, including this unit";
            if (source.healFilter)
                rule += source.healFilter->empty() ? ". No eligible targets" :
                    ". Requires one of " + joinStrings(*source.healFilter, ", ");
        }
        else if (ability == "power boost")
        {
            rule = "gives friendlies within " + std::to_string(game_data::activatedRange(source, ability.c_str())) + " squares +" + std::to_string(game_data::activatedStrength(source, ability.c_str())) + " Power; excludes this unit. Power stacks";
        }
        else if (ability == "command")
        {
            if (source.commandRestriction && source.commandRestriction->empty())
                rule = "has no eligible targets (CommandRestriction is blank)";
            else
                rule = "spends this piece's action, then lets one ready friendly piece within " + std::to_string(game_data::activatedRange(source, ability.c_str())) + " squares" +
                    game_data::commandTargetQualifier(source.commandRestriction) +
                    " act immediately. Card plays, draws, and discards wait until it resolves. End Turn may decline it. The turn's normal piece action remains available afterward";
        }
        else if (ability == "transform")
        {
            rule = "cycles this piece to its next action state";
        }
        else if (ability == "dematerialize")
        {
            rule = "cycles action state; every nonzero state is hidden from the opponent and exerts no control";
        }
        else
        {
            rule = "uses this card's live ability";
        }
        std::string uses;
        if (ability == "dig")
        {
            uses = source.abilityUses < 0
                ? " Uses are unlimited."
                : " Uses remaining: " + std::to_string(std::max(0, source.abilityUses)) + ".";
        }
        descriptions.push_back({
            std::string(sacrifice ? "Sacrifice - " : "Ability - ") + label + ": " + rule +
                ". This counts as a piece action." + uses +
                (sacrifice ? " After the effect resolves, this unit is killed." : ""),
            color});
    };

    auto appendPassiveRuleDescriptions = [&](DetailRows& descriptions,
                                             int tax,
                                             int gatherResources,
                                             int healingAura,
                                             int counterstrike,
                                             bool canControl,
                                             int growTurns,
                                             const std::string& rebirthTitle,
                                             int transformTurns,
                                             const std::string& transformInto) {
        if (tax > 0)
        {
            descriptions.push_back({
                "Tax: at the start of this piece's owner's turn, transfer up to " +
                    std::to_string(tax) + " Resources from the opponent.",
                sf::Color(190, 198, 214)});
        }
        if (gatherResources > 0)
        {
            descriptions.push_back({
                "Gather: gain " + std::to_string(gatherResources) +
                    " Resources at the start of this piece's owner's turn.",
                sf::Color(190, 198, 214)});
        }
        if (healingAura > 0)
        {
            descriptions.push_back({
                "Healing aura: restore " + std::to_string(healingAura) +
                    " health to every other adjacent piece at this piece's owner's turn end, regardless of side.",
                sf::Color(190, 198, 214)});
        }
        if (counterstrike > 0)
        {
            descriptions.push_back({
                "Counterstrike: deal " + std::to_string(counterstrike) +
                    " damage back when attacked by an adjacent enemy, including diagonals.",
                sf::Color(190, 198, 214)});
        }
        if (!canControl)
        {
            descriptions.push_back({
                "No control: this piece neither controls its occupied squares nor influences adjacent territory.",
                sf::Color(225, 170, 150)});
        }
        if (growTurns > 0)
        {
            descriptions.push_back({
                "Growth: enters play unable to act for " + std::to_string(growTurns) +
                    " turn(s), then becomes ready at the start of its following turn.",
                sf::Color(210, 180, 105)});
        }
        if (transformTurns >= 0 && !transformInto.empty())
        {
            descriptions.push_back({
                "Transforms into " + transformInto + " after " + std::to_string(transformTurns) +
                    " more controlling-player turn starts. A blocked larger form waits until it fits.",
                sf::Color(210, 180, 105)});
        }
        if (!rebirthTitle.empty())
        {
            descriptions.push_back({
                "Rebirth: when destroyed, this piece is replaced on the same square by " +
                    rebirthTitle +
                    " for its original side and cannot act until its next turn. A successful Rebirth is not a kill, stops attack movement before its square, and carries attachments to the replacement.",
                sf::Color(194, 150, 235)});
        }
    };

    const auto actionStateReachable = [](
                                          const std::vector<game_data::ActionProfile>& actions,
                                          std::string_view ability,
                                          int startState,
                                          int targetState) {
        if (startState == targetState)
        {
            return true;
        }
        int stateCount = std::max(startState, targetState) + 1;
        for (const game_data::ActionProfile& action : actions)
        {
            stateCount = std::max(stateCount, action.state + 1);
            stateCount = std::max(
                stateCount, game_data::actionNextState(action) + 1);
        }
        const std::string normalized = game_data::normalizedAbility(
            std::string(ability));
        if ((normalized == "transform" || normalized == "dematerialize") &&
            targetState >= 0 && targetState < stateCount)
        {
            return true;
        }

        std::vector<bool> reached(static_cast<std::size_t>(stateCount), false);
        if (startState < 0 || startState >= stateCount ||
            targetState < 0 || targetState >= stateCount)
        {
            return false;
        }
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
        return static_cast<bool>(
            reached[static_cast<std::size_t>(targetState)]);
    };

    auto piecePopupActionDescriptions = [&](const game_data::Piece& piece) {
        DetailRows descriptions;
        const int power = sandboxMode
            ? game_data::effectivePiecePower(gameSnapshot.pieces, piece) : piece.power;
        if (power > 0)
        {
            descriptions.push_back({"Power: +" + std::to_string(power) +
                " to damage dealt (attacks, Counterstrike, and push collisions)",
                sf::Color(248, 214, 112)});
        }
        if (piece.growTurnsRemaining > 0)
        {
            descriptions.push_back({"Growing: " + std::to_string(piece.growTurnsRemaining) + " turns",
                                    sf::Color(210, 180, 105)});
        }
        if (piece.disabledTurns > 0)
        {
            descriptions.push_back({"Disabled: " + std::to_string(piece.disabledTurns) + " turns",
                                    sf::Color(225, 130, 110)});
        }
        if (piece.weakenedPower > 0)
            descriptions.push_back({"Weakened (negative): -" + std::to_string(piece.weakenedPower) + " Power, permanent", sf::Color(225, 130, 110)});
        if (piece.silencedTurnsRemaining > 0)
        {
            descriptions.push_back({"Silence (negative): " + std::to_string(piece.silencedTurnsRemaining) +
                " affected-enemy turn(s) remaining - activated abilities only", sf::Color(225, 130, 110)});
        }
        if (piece.slowTurnsRemaining > 0)
        {
            descriptions.push_back({"Slowed: " + std::to_string(piece.slowTurnsRemaining) +
                " turn(s) - can move at most one square per turn using its normal moves", sf::Color(120, 190, 230)});
        }
        if (piece.sleepTurnsRemaining > 0)
        {
            descriptions.push_back({"Sleeping: " + std::to_string(piece.sleepTurnsRemaining) +
                                        " owner turn(s) - regular actions and activated abilities are blocked",
                                    sf::Color(120, 190, 230)});
        }
        if (piece.rootedTurnsRemaining > 0)
            descriptions.push_back({"Rooted: regular actions blocked; activated abilities still available", sf::Color(150, 205, 130)});
        if (piece.originalOwner != 0)
        {
            descriptions.push_back({piece.controlTurnsRemaining > 0
                                        ? "Under control: " +
                                              std::to_string(piece.controlTurnsRemaining) + " turns"
                                        : "Under control: final turn",
                                    ownerColor(piece.owner)});
        }
        if (!piece.infestationTitle.empty())
        {
            descriptions.push_back({"Infested: " + piece.infestationTitle,
                                    sf::Color(194, 150, 235)});
        }
        appendAbilityRuleDescription(descriptions, piece, piece.actionState);
        appendAbilityRuleDescription(descriptions, piece, piece.actionState, true);
        appendNamedPassiveRuleDescriptions(descriptions, piece.passives, piece.summonTitle, piece.tracesMarker);
        appendPassiveRuleDescriptions(
            descriptions, piece.tax, piece.gatherResources, piece.healingAura, game_data::damageWithPower(piece.counterstrike, power),
            piece.canControl, piece.growTurnsRemaining, piece.rebirthTitle,
            piece.transformTurnsRemaining, piece.transformInto);
        if (game_data::hasKeyword(piece.passives, "rescue") && piece.dashRescueUsedThisRound)
            descriptions.push_back({"Rescue: already used this round.", sf::Color(190, 198, 214)});
        if (game_data::hasKeyword(piece.passives, "undying") && piece.undyingUsed)
            descriptions.push_back({"Undying: already used by this unit.", sf::Color(190, 198, 214)});
        if (game_data::hasKeyword(piece.passives, "chrysalis") && piece.chrysalisUsed)
            descriptions.push_back({"Chrysalis: already used this game.", sf::Color(190, 198, 214)});
        for (const game_data::Enchantment& enchantment : gameSnapshot.enchantments)
        {
            if (enchantment.target == static_cast<std::uint8_t>(game_data::EnchantmentTarget::Piece) &&
                enchantment.targetPieceId == piece.id)
            {
                descriptions.push_back({
                    "Enchanted: " + enchantment.title + " (+" +
                        std::to_string(enchantment.power) + " " + enchantment.effect + ")",
                    sf::Color(223, 164, 255)});
            }
        }
        if (piece.actions.empty())
        {
            descriptions.push_back({"Actions: none", sf::Color(225, 170, 150)});
        }
        const bool usesActionStates = std::any_of(
            piece.actions.begin(), piece.actions.end(),
            [](const game_data::ActionProfile& action) {
                return action.state != 0 ||
                    game_data::actionNextState(action) != action.state;
            });
        const auto stateName = [&](int state) {
            const std::string ability = game_data::normalizedAbility(piece.ability);
            if (ability == "dematerialize")
            {
                return state == 0
                    ? std::string("Materialized")
                    : std::string("Hidden");
            }
            if (ability == "transform" &&
                piece.abilityLabels.size() >= 2 &&
                piece.abilityLabels[0] == "Raise Gun" &&
                piece.abilityLabels[1] == "Lower Gun")
            {
                return state == 0
                    ? std::string("Gun lowered")
                    : std::string("Gun raised");
            }
            return "State " + std::to_string(state);
        };
        std::vector<std::size_t> displayOrder;
        displayOrder.reserve(piece.actions.size());
        for (std::size_t i = 0; i < piece.actions.size(); ++i)
        {
            if (piece.actions[i].state == piece.actionState)
            {
                displayOrder.push_back(i);
            }
        }
        for (std::size_t i = 0; i < piece.actions.size(); ++i)
        {
            if (piece.actions[i].state != piece.actionState)
            {
                displayOrder.push_back(i);
            }
        }
        for (std::size_t i : displayOrder)
        {
            const game_data::ActionProfile& action = piece.actions[i];
            if (usesActionStates)
            {
                const bool reachable = actionStateReachable(
                    piece.actions, piece.ability, piece.actionState, action.state);
                std::string stateRule = action.state == piece.actionState
                    ? "AVAILABLE NOW - "
                    : reachable
                        ? "INACTIVE - requires "
                        : "UNREACHABLE IN THIS CARD DEFINITION - requires ";
                stateRule += stateName(action.state);
                const int nextState = game_data::actionNextState(action);
                stateRule += nextState == action.state
                    ? "; remains in this state"
                    : "; after use: " + stateName(nextState);
                descriptions.push_back({
                    std::move(stateRule),
                    action.state == piece.actionState
                        ? sf::Color(136, 226, 190)
                        : reachable
                            ? sf::Color(225, 188, 120)
                            : sf::Color(242, 126, 112)});
            }
            game_data::ActionProfile poweredAction = action;
            poweredAction.damage = game_data::damageWithPower(action.damage, power);
            descriptions.push_back(actionDetailRow(
                poweredAction,
                i,
                action.state == piece.actionState
                    ? sf::Color(143, 220, 205)
                    : sf::Color(190, 198, 214)));
        }
        return descriptions;
    };

    auto cardPlayDescription = [&](const game_data::GameCard& card) {
        if (card.type == "Hero")
        {
            return std::string("Play: hero placement");
        }
        if (card.type == "Unit")
        {
            return "Play: " + std::to_string(card.cost) + " Resources, controlled empty square";
        }
        if (card.type == "Enchantment")
        {
            return "Play: " + std::to_string(card.cost) + " Resources, attach to " + card.target;
        }
        if (card.type == "Spell" && !game_data::isSupportedSpellEffect(card))
        {
            return std::string(
                "Unavailable: this Spell has no defined game effect and cannot be played.");
        }
        if (card.effect == "damage")
        {
            return "Play: " + std::to_string(card.cost) + " Resources, deal " +
                std::to_string(card.power) + " damage";
        }
        if (card.effect == "heal")
        {
            return "Play: " + std::to_string(card.cost) + " Resources, restore " +
                std::to_string(card.power) + " health";
        }
        if (game_data::isResourcesEffect(card))
        {
            return "Play: " + std::to_string(card.cost) + " Resources, gain " +
                std::to_string(card.power) + " Resources";
        }
        return std::string("Play: ") + std::to_string(card.cost) + " Resources";
    };

    auto cardPopupActionDescriptions = [&](const game_data::GameCard& card) {
        DetailRows descriptions;
        const bool unsupportedSpell =
            card.type == "Spell" && !game_data::isSupportedSpellEffect(card);
        descriptions.push_back({
            cardPlayDescription(card),
            unsupportedSpell
                ? sf::Color(242, 126, 112)
                : sf::Color(210, 216, 228)});
        if (card.type == "Unit" || card.type == "Hero")
        {
            if (card.type == "Unit")
            {
                descriptions.push_back({
                    "Deployment collision: if an apparently empty controlled footprint contains only opposing hidden pieces, the card and Resources are spent, no Unit appears, and every hidden blocker materializes Disabled for its next owner-turn activation.",
                    sf::Color(210, 216, 228)});
            }
            if (card.type == "Unit" && !card.traits.empty())
            {
                descriptions.push_back({
                    "Deploy traits: living friendly Heroes must collectively supply every Trait - " +
                        joinStrings(card.traits, ", ") + ".",
                    sf::Color(248, 214, 112)});
            }
            if (card.width > 1 || card.height > 1)
            {
                descriptions.push_back({
                    "Footprint: every square of this " + std::to_string(card.width) +
                        "x" + std::to_string(card.height) +
                        " piece must satisfy placement, movement, occupancy, and control rules. Range, adjacency, and a clear ranged path use the nearest squares of both footprints. Movement checks the full footprint at every step; an attacking landing affects every legal enemy footprint it overlaps.",
                    sf::Color(248, 214, 112)});
            }
            if (card.power > 0)
            {
                descriptions.push_back({"Power: +" + std::to_string(card.power) +
                    " to damage dealt (attacks, Counterstrike, and push collisions)",
                    sf::Color(248, 214, 112)});
            }
            appendAbilityRuleDescription(descriptions, card, 0);
            appendAbilityRuleDescription(descriptions, card, 0, true);
            appendNamedPassiveRuleDescriptions(descriptions, card.passives, card.summonTitle, card.tracesMarker);
            appendPassiveRuleDescriptions(
                descriptions, card.tax, card.gatherResources, card.healingAura, game_data::damageWithPower(card.counterstrike, card.power),
                card.canControl, card.growTurns, card.rebirthTitle,
                card.transformTurns > 0 ? card.transformTurns : -1, card.transformInto);
            if (card.actions.empty())
            {
                descriptions.push_back({"Actions: none", sf::Color(225, 170, 150)});
            }
            const bool usesActionStates = std::any_of(
                card.actions.begin(), card.actions.end(),
                [](const game_data::ActionProfile& action) {
                    return action.state != 0 ||
                        game_data::actionNextState(action) != action.state;
                });
            const auto stateName = [&](int state) {
                const std::string ability = game_data::normalizedAbility(card.ability);
                if (ability == "dematerialize")
                {
                    return state == 0
                        ? std::string("Materialized")
                        : std::string("Hidden");
                }
                if (ability == "transform" && card.abilityLabels.size() >= 2 &&
                    card.abilityLabels[0] == "Raise Gun" &&
                    card.abilityLabels[1] == "Lower Gun")
                {
                    return state == 0
                        ? std::string("Gun lowered")
                        : std::string("Gun raised");
                }
                return "State " + std::to_string(state);
            };
            if (usesActionStates)
            {
                descriptions.push_back({
                    "Deploys in " + stateName(0) + ". Actions below state when they are available.",
                    sf::Color(210, 216, 228)});
            }
            for (std::size_t i = 0; i < card.actions.size(); ++i)
            {
                const game_data::ActionProfile& action = card.actions[i];
                if (usesActionStates)
                {
                    const int nextState = game_data::actionNextState(action);
                    const bool reachable = actionStateReachable(
                        card.actions, card.ability, 0, action.state);
                    descriptions.push_back({
                        std::string(reachable ? "AVAILABLE IN " :
                            "UNREACHABLE IN THIS CARD DEFINITION - requires ") +
                            stateName(action.state) +
                            (nextState == action.state
                                ? "; remains in this state"
                                : "; after use: " + stateName(nextState)),
                        !reachable
                            ? sf::Color(242, 126, 112)
                            : action.state == 0
                            ? sf::Color(136, 226, 190)
                            : sf::Color(190, 198, 214)});
                }
                game_data::ActionProfile poweredAction = action;
                poweredAction.damage = game_data::damageWithPower(action.damage, card.power);
                descriptions.push_back(actionDetailRow(poweredAction, i));
            }
        }
        return descriptions;
    };

    auto popupMaxScroll = [&](const DetailRows& descriptions) {
        return std::max(0.0f, layoutDetailRows(descriptions, PiecePopupTextWidth).height -
                               PiecePopupScrollHeight);
    };

    // A caption under one of the bottom-bar slots.
    auto drawSlotCaption = [&](float centerX, float y, const std::string& caption, sf::Color color) {
        sf::Text text(font, caption, 10);
        text.setStyle(sf::Text::Bold);
        text.setLetterSpacing(1.05f);
        text.setFillColor(color);
        centerText(text, {centerX, y});
        drawCrispText(window, text);
    };

    // The deck is the paid-draw button. Keep the count, action, exact price and
    // disabled reason legible without requiring a tooltip.
    auto drawDrawPile = [&](int remaining, bool available, bool hovered, const std::string& caption) {
        const float centerX = GameDeckPileX + GamePileWidth * 0.5f;
        const float lift = available && hovered ? 3.0f : 0.0f;
        const sf::Color accent = available
            ? (hovered ? BoardBrassBright : BoardBrass)
            : BoardBrassDim;
        const int layers = remaining <= 0 ? 1 : std::min(3, 1 + remaining / 8);
        for (int i = layers - 1; i >= 0; --i)
        {
            const float offset = static_cast<float>(i) * 2.2f;
            const bool top = i == 0;
            drawCutPlate(
                {GameDeckPileX - offset, GamePileY - offset - lift},
                {GamePileWidth, GamePileFaceHeight},
                6.0f,
                remaining > 0 ? sf::Color(18, 25, 30, 246) : sf::Color(18, 20, 21, 210),
                remaining > 0 ? (top ? accent : BoardBrassDim) : sf::Color(72, 62, 50),
                top ? (hovered && available ? 2.2f : 1.5f) : 1.0f);
        }

        const float faceY = GamePileY - lift;
        sf::Text count(font, std::to_string(std::max(0, remaining)) + " LEFT", 10);
        count.setLetterSpacing(1.1f);
        count.setFillColor(withAlpha(BoardParchmentMuted, remaining > 0 ? 220 : 150));
        centerText(count, {centerX, faceY + 13.0f});
        drawCrispText(window, count);

        sf::Text drawLabel(font, "DRAW", 12);
        drawLabel.setLetterSpacing(1.25f);
        drawLabel.setFillColor(available ? BoardParchment : withAlpha(BoardParchmentMuted, 170));
        centerText(drawLabel, {centerX, faceY + 34.0f});
        drawCrispText(window, drawLabel);

        sf::Text cost(font, std::to_string(game_data::DrawCardResourceCost), 22);
        cost.setStyle(sf::Text::Bold);
        cost.setFillColor(available ? accent : withAlpha(BoardParchmentMuted, 160));
        cost.setOutlineThickness(1.0f);
        cost.setOutlineColor(sf::Color(0, 0, 0, 210));
        centerText(cost, {centerX, faceY + 57.0f});
        drawCrispText(window, cost);

        sf::Text resourceLabel(font, "RESOURCES", 10);
        resourceLabel.setLetterSpacing(1.05f);
        resourceLabel.setFillColor(withAlpha(BoardParchmentMuted, available ? 220 : 145));
        centerText(resourceLabel, {centerX, faceY + 76.0f});
        drawCrispText(window, resourceLabel);

        drawSlotCaption(
            centerX, GamePileY + GamePileHeight - 5.0f, caption,
            available ? withAlpha(BoardBrassBright, 240) : withAlpha(BoardParchmentMuted, 180));
    };

    // The discard slot, which doubles as the drop target for pitching a card.
    auto drawDiscardTrashCan = [&](bool available, bool draggingCard, bool hovered) {
        const float centerX = TrashCanX + TrashCanWidth * 0.5f;
        const sf::Color accent = !available
            ? sf::Color(150, 82, 72)
            : (hovered ? BoardBrassBright : BoardBrass);

        if (draggingCard)
        {
            drawCutPlate(
                {TrashCanX - 4.0f, TrashCanY - 4.0f},
                {TrashCanWidth + 8.0f, TrashCanHeight - 14.0f + 8.0f},
                9.0f,
                withAlpha(accent, hovered ? 88 : 40),
                withAlpha(accent, hovered ? 240 : 160),
                hovered ? 2.0f : 1.2f);
        }
        drawCutPlate(
            {TrashCanX, TrashCanY},
            {TrashCanWidth, TrashCanHeight - 14.0f},
            6.0f,
            sf::Color(14, 19, 20, 240),
            available ? accent : sf::Color(78, 66, 56),
            1.5f);

        if (sf::Texture* trashCan = textures.load("ui/trash-can.png"))
        {
            const sf::Color iconTint = available
                ? (draggingCard && hovered ? sf::Color::White : sf::Color(226, 216, 198))
                : sf::Color(112, 104, 96, 190);
            drawContainSprite(
                window,
                *trashCan,
                {{TrashCanX + 12.0f, TrashCanY + 3.0f},
                 {TrashCanWidth - 24.0f, TrashCanHeight - 20.0f}},
                iconTint);
        }

        drawSlotCaption(
            centerX,
            TrashCanY + TrashCanHeight - 5.0f,
            "DISCARD",
            available
                ? (draggingCard ? withAlpha(accent, 255) : withAlpha(BoardParchment, 244))
                : withAlpha(sf::Color(174, 143, 126), 220));
    };

    auto drawPiecePopup = [&]() {
        if (!inspectedPieceId && !inspectedHandIndex)
        {
            return;
        }
        clearUiHoverTargets();

        const game_data::Piece* piece = nullptr;
        const game_data::GameCard* card = nullptr;
        if (inspectedHandIndex)
        {
            if (*inspectedHandIndex >= gameSnapshot.hand.size())
            {
                inspectedHandIndex.reset();
                inspectedPieceScroll = 0.0f;
                return;
            }
            card = &gameSnapshot.hand[*inspectedHandIndex];
        }
        else if (inspectedPieceId)
        {
            piece = gamePieceById(*inspectedPieceId);
            if (!piece)
            {
                inspectedPieceId.reset();
                inspectedPieceScroll = 0.0f;
                return;
            }
        }

        if (!piece && !card)
        {
            return;
        }
        const DetailRows actionDescriptions =
            piece ? piecePopupActionDescriptions(*piece) : cardPopupActionDescriptions(*card);

        sf::RectangleShape overlay({ui_canvas::Width, ui_canvas::Height});
        overlay.setPosition({ui_canvas::Left, 0.0f});
        overlay.setFillColor(sf::Color(0, 0, 0, 150));
        window.draw(overlay);

        // The panel is sized to its detail list instead of using a fixed height,
        // which used to leave a large empty well under short entries. Clamping to
        // the constant keeps the scroll maths in the event handler in agreement.
        const float popupContentHeight = layoutDetailRows(actionDescriptions, PiecePopupTextWidth).height;
        const float popupScrollHeight =
            std::clamp(popupContentHeight, 74.0f, PiecePopupScrollHeight);
        const float popupHeight =
            (PiecePopupScrollY - PiecePopupY) + popupScrollHeight + 62.0f;
        const float popupButtonY = PiecePopupY + popupHeight - 54.0f;
        closePiecePopupButton.setPosition({PiecePopupX + 358.0f, popupButtonY});
        discardCardButton.setPosition({PiecePopupX + 22.0f, popupButtonY});

        piecePopupBounds.size.y = popupHeight;
        drawPanel(window, piecePopupBounds.position, piecePopupBounds.size);

        // ---- Header: portrait, name, owner, stat chips, trait tags ------------
        const int inspectedOwner = piece ? piece->owner : gameSnapshot.yourPlayer;
        const std::string inspectedType = piece
            ? (piece->isHero ? std::string("Hero") : std::string("Unit"))
            : card->type;

        const sf::Vector2f portraitPosition{PiecePopupX + 22.0f, PiecePopupY + 20.0f};
        const sf::Vector2f portraitSize{112.0f, 130.0f};
        drawBeveledPlate(
            window,
            portraitPosition,
            portraitSize,
            withAlpha(ownerColorDeep(inspectedOwner), 246),
            BoardBrass,
            false,
            8.0f);
        if (sf::Texture* art = cardArtTexture(piece ? piece->imagePath : card->imagePath))
        {
            drawCoverSprite(
                window,
                *art,
                {{portraitPosition.x + 6.0f, portraitPosition.y + 6.0f},
                 {portraitSize.x - 12.0f, portraitSize.y - 12.0f}});
        }
        else if (piece)
        {
            drawPieceVisual(
                pieceTokenPath(*piece),
                pieceWalkAnimPath(*piece),
                "",
                pieceBasePath(*piece),
                piece->owner == 2,
                piece->walkAnimFrames,
                1,
                {portraitPosition.x + portraitSize.x * 0.5f,
                 portraitPosition.y + portraitSize.y - 10.0f},
                1.05f,
                sf::Color::White,
                -1,
                -1);
        }
        drawCutPlate(
            {portraitPosition.x + 4.0f, portraitPosition.y + 4.0f},
            {portraitSize.x - 8.0f, portraitSize.y - 8.0f},
            6.0f,
            sf::Color::Transparent,
            withAlpha(BoardBrassBright, 90),
            1.0f);

        const float headerX = portraitPosition.x + portraitSize.x + 18.0f;
        const float headerWidth = PiecePopupX + PiecePopupWidth - 24.0f - headerX;

        sf::Text nameText(
            font,
            elideToWidth(font, piece ? piece->name : card->title, 23, headerWidth),
            23);
        nameText.setFillColor(BoardParchment);
        nameText.setPosition({headerX, PiecePopupY + 20.0f});
        drawCrispText(window, nameText);

        // Type and allegiance on one muted line, replacing the "Type: Unit" label
        // that was printed in a raw off-palette blue.
        sf::Text subtitle(
            font,
            inspectedType + std::string(piece
                // ASCII only: sf::Text reads std::string as Latin-1, so a UTF-8
                // separator would render as mojibake.
                ? (piece->owner == gameSnapshot.yourPlayer ? " / Yours" : " / Enemy")
                : " / In hand"),
            12);
        subtitle.setLetterSpacing(1.1f);
        subtitle.setFillColor(withAlpha(ownerColorBright(inspectedOwner), 230));
        subtitle.setPosition({headerX + 1.0f, PiecePopupY + 48.0f});
        drawCrispText(window, subtitle);

        // Stat chips: the numbers a player checks first, as figures rather than
        // sentences.
        const auto drawPopupStat = [&](sf::Vector2f chipPosition,
                                      float chipWidth,
                                      const std::string& caption,
                                      const std::string& value,
                                      sf::Color accent) {
            drawCutPlate(
                chipPosition,
                {chipWidth, 42.0f},
                6.0f,
                sf::Color(8, 13, 14, 232),
                withAlpha(accent, 190),
                1.2f);
            sf::Text captionText(font, caption, 11);
            captionText.setLetterSpacing(1.1f);
            while (captionText.getCharacterSize() > 9 &&
                   captionText.getLocalBounds().size.x > chipWidth - 12.0f)
                captionText.setCharacterSize(captionText.getCharacterSize() - 1);
            captionText.setFillColor(BoardParchmentMuted);
            centerText(captionText, {chipPosition.x + chipWidth * 0.5f, chipPosition.y + 10.0f});
            drawCrispText(window, captionText);
            sf::Text valueText(font, value, 17);
            while (valueText.getCharacterSize() > 12 &&
                   valueText.getLocalBounds().size.x > chipWidth - 12.0f)
                valueText.setCharacterSize(valueText.getCharacterSize() - 1);
            valueText.setString(elideToWidth(font, value, valueText.getCharacterSize(), chipWidth - 12.0f));
            valueText.setFillColor(accent);
            centerText(valueText, {chipPosition.x + chipWidth * 0.5f, chipPosition.y + 28.0f});
            drawCrispText(window, valueText);
        };

        struct PopupStat
        {
            std::string caption;
            std::string value;
            sf::Color accent;
        };
        std::vector<PopupStat> stats;
        if (piece)
        {
            stats.push_back({
                "HEALTH",
                std::to_string(piece->health) + "/" + std::to_string(piece->maxHealth),
                sf::Color(146, 210, 136)});
            if (piece->attack > 0)
            {
                stats.push_back({"ATTACK", std::to_string(
                    game_data::damageWithPower(piece->attack, sandboxMode
                        ? game_data::effectivePiecePower(gameSnapshot.pieces, *piece) : piece->power)), sf::Color(226, 132, 108)});
            }
            if (piece->tax > 0)
            {
                stats.push_back({"TAX", std::to_string(piece->tax), BoardBrassBright});
            }
            if (piece->gatherResources > 0)
            {
                stats.push_back({
                    "GATHER", "+" + std::to_string(piece->gatherResources), BoardBrassBright});
            }
            if (piece->healingAura > 0)
            {
                stats.push_back({
                    "AURA", "+" + std::to_string(piece->healingAura), BoardBrassBright});
            }
        }
        else
        {
            stats.push_back({
                card->type == "Hero" ? "HERO COST" : "RESOURCES",
                std::to_string(card->type == "Hero" ? card->heroCost : card->cost),
                BoardBrassBright});
            if (card->type == "Unit" || card->type == "Hero")
            {
                stats.push_back({
                    "HEALTH", std::to_string(card->health), sf::Color(146, 210, 136)});
                if (card->tax > 0)
                {
                    stats.push_back({"TAX", std::to_string(card->tax), BoardBrassBright});
                }
                if (card->gatherResources > 0)
                {
                    stats.push_back({
                        "GATHER", "+" + std::to_string(card->gatherResources), BoardBrassBright});
                }
                if (card->healingAura > 0)
                {
                    stats.push_back({"AURA", "+" + std::to_string(card->healingAura), BoardBrassBright});
                }
            }
            else
            {
                stats.push_back({
                    "POWER", std::to_string(card->power), sf::Color(186, 138, 234)});
                stats.push_back({
                    "TARGET", card->target, withAlpha(BoardParchmentMuted, 240)});
            }
        }
        if (!stats.empty())
        {
            const std::size_t shown = std::min<std::size_t>(4, stats.size());
            const float chipGap = 6.0f;
            const float chipWidth =
                (headerWidth - chipGap * static_cast<float>(shown - 1)) / static_cast<float>(shown);
            for (std::size_t i = 0; i < shown; ++i)
            {
                drawPopupStat(
                    {headerX + (chipWidth + chipGap) * static_cast<float>(i), PiecePopupY + 68.0f},
                    chipWidth,
                    stats[i].caption,
                    stats[i].value,
                    stats[i].accent);
            }
        }

        // Traits and keywords as tag pills, not a comma-joined label line.
        const std::vector<std::string>& traits = piece ? piece->traits : card->traits;
        const std::vector<std::string>& keywords = piece ? piece->keywords : card->keywords;
        const std::vector<std::string>& passives = piece ? piece->passives : card->passives;
        {
            float tagX = headerX;
            float tagY = PiecePopupY + 118.0f;
            const auto drawTag = [&](const std::string& label, sf::Color accent) {
                sf::Text tagText(font, elideToWidth(font, label, 10, headerWidth - 16.0f), 10);
                const float tagWidth = tagText.getLocalBounds().size.x + 16.0f;
                if (tagX + tagWidth > headerX + headerWidth)
                {
                    tagX = headerX;
                    tagY += 22.0f;
                }
                if (tagY > PiecePopupY + 140.0f)
                {
                    return;
                }
                drawCutPlate(
                    {tagX, tagY}, {tagWidth, 18.0f}, 5.0f,
                    withAlpha(accent, 44), withAlpha(accent, 190), 1.0f);
                tagText.setFillColor(withAlpha(accent, 246));
                centerText(tagText, {tagX + tagWidth * 0.5f, tagY + 9.0f});
                drawCrispText(window, tagText);
                tagX += tagWidth + 5.0f;
            };
            for (const std::string& trait : traits)
            {
                drawTag(trait, BoardBrassBright);
            }
            for (const std::string& keyword : keywords)
            {
                drawTag(keyword, sf::Color(146, 206, 226));
            }
            for (const std::string& passive : passives)
            {
                drawTag(passive, sf::Color(195, 167, 235));
            }
        }

        const float maxScroll = std::max(0.0f, popupContentHeight - popupScrollHeight);
        inspectedPieceScroll = std::clamp(inspectedPieceScroll, 0.0f, maxScroll);

        sf::Text detailHeading(font, piece ? "DETAILS" : "ACTIONS", 13);
        detailHeading.setLetterSpacing(1.3f);
        detailHeading.setFillColor(withAlpha(BoardParchmentMuted, 240));
        detailHeading.setPosition({PiecePopupTextX, PiecePopupActionHeadingY});
        drawCrispText(window, detailHeading);
        float detailSeparatorRight = PiecePopupTextX + PiecePopupTextWidth;
        if (maxScroll > 0.0f)
        {
            sf::Text scrollHint(font, "SCROLL: WHEEL OR UP / DOWN", 11);
            scrollHint.setFillColor(withAlpha(sf::Color(143, 220, 205), 230));
            const float hintLeft = PiecePopupTextX + PiecePopupTextWidth -
                scrollHint.getLocalBounds().size.x;
            scrollHint.setPosition({hintLeft,
                                    PiecePopupActionHeadingY + 2.0f});
            drawCrispText(window, scrollHint);
            detailSeparatorRight = hintLeft - 12.0f;
        }
        const float detailSeparatorLeft = PiecePopupTextX + 70.0f;
        drawSeparatorRule(
            window,
            {detailSeparatorLeft, PiecePopupActionHeadingY + 9.0f},
            std::max(0.0f, detailSeparatorRight - detailSeparatorLeft),
            false);

        drawBeveledPlate(
            window,
            {PiecePopupTextX, PiecePopupScrollY},
            {PiecePopupTextWidth, popupScrollHeight},
            sf::Color(8, 14, 15, 132),
            sf::Color(96, 66, 35, 150),
            false,
            7.0f);

        std::optional<DetailTooltip> detailTooltip;
        const sf::View previousView = window.getView();
        const float actionViewportY = PiecePopupScrollY + PiecePopupScrollTextYInset;
        const float actionViewportHeight = popupScrollHeight - PiecePopupScrollTextYInset * 2.0f;
        sf::View actionView(sf::FloatRect(
            {PiecePopupTextX, actionViewportY + inspectedPieceScroll},
            {PiecePopupTextWidth, actionViewportHeight}));
        // Map the popup's logical rectangle through the active fixed canvas.
        // Hard-coded 800x600 fractions shift the child viewport left now that
        // the 16:9 view includes logical side gutters.
        const sf::FloatRect baseViewport = previousView.getViewport();
        const sf::Vector2f baseViewSize = previousView.getSize();
        const sf::Vector2f baseViewTopLeft =
            previousView.getCenter() - baseViewSize * 0.5f;
        const sf::Vector2f popupViewportPosition{
            (PiecePopupTextX - baseViewTopLeft.x) / baseViewSize.x,
            (actionViewportY - baseViewTopLeft.y) / baseViewSize.y};
        const sf::Vector2f popupViewportSize{
            PiecePopupTextWidth / baseViewSize.x,
            actionViewportHeight / baseViewSize.y};
        actionView.setViewport(sf::FloatRect(
            {baseViewport.position.x + baseViewport.size.x * popupViewportPosition.x,
             baseViewport.position.y + baseViewport.size.y * popupViewportPosition.y},
            {baseViewport.size.x * popupViewportSize.x,
             baseViewport.size.y * popupViewportSize.y}));
        window.setView(actionView);

        std::optional<sf::Vector2f> detailPointer;
        const sf::Vector2f pointer = collectionPointer();
        if (isInsideRect(
                pointer,
                PiecePopupTextX,
                actionViewportY,
                PiecePopupTextWidth,
                actionViewportHeight))
        {
            detailPointer = pointer + sf::Vector2f(0.0f, inspectedPieceScroll);
        }
        detailTooltip = layoutDetailRows(actionDescriptions, PiecePopupTextWidth,
            DetailViewport{{PiecePopupTextX, PiecePopupScrollY}, detailPointer}).hoveredTooltip;
        if (captureRequest && captureValidationScreen == "game-popup-modifiers" &&
            (!detailTooltip || detailTooltip->title != "Push"))
            failCaptureValidation("The right-hand modifier did not expose its tooltip.");
        if (captureRequest && captureValidationScreen == "game-popup-infest-tooltip" &&
            (!detailTooltip || detailTooltip->title != "Infest"))
            failCaptureValidation("The scrolled modifier did not expose its tooltip.");

        window.setView(previousView);

        if (maxScroll > 0.0f)
        {
            const float trackX = PiecePopupX + PiecePopupWidth - 22.0f;
            sf::RectangleShape track({4.0f, popupScrollHeight - 12.0f});
            track.setPosition({trackX, PiecePopupScrollY + 6.0f});
            track.setFillColor(sf::Color(73, 96, 98, 170));
            window.draw(track);

            const float thumbHeight = std::max(
                28.0f,
                track.getSize().y * (popupScrollHeight / (popupScrollHeight + maxScroll)));
            const float thumbY = track.getPosition().y +
                (track.getSize().y - thumbHeight) * (inspectedPieceScroll / maxScroll);
            sf::RectangleShape thumb({4.0f, thumbHeight});
            thumb.setPosition({trackX, thumbY});
            thumb.setFillColor(sf::Color(143, 220, 205, 230));
            window.draw(thumb);
        }

        if (canDiscardInspectedHandCard())
        {
            discardCardButton.draw(window);
        }
        closePiecePopupButton.draw(window);
        if (storyMode && piece)
        {
            drawText(window, font, "Close, then drag a unit to a lit square or target.",
                     13, {PiecePopupX + 22.0f, popupButtonY + 11.0f},
                     BoardParchmentMuted, 312.0f);
        }
        drawDetailTooltip(detailTooltip);
    };

    auto drawForesightChoices = [&]() {
        const std::vector<game_data::GameCard>& choices = pendingCardChoices();
        if (choices.empty())
        {
            foresightChoiceRowOffset = 0;
            return;
        }

        sf::RectangleShape overlay({ui_canvas::Width, ui_canvas::Height});
        overlay.setPosition({ui_canvas::Left, 0.0f});
        overlay.setFillColor(sf::Color(5, 8, 9, 196));
        window.draw(overlay);

        const CardChoiceLayout layout(choices.size());
        drawBeveledPlate(
            window,
            layout.panel.position,
            layout.panel.size,
            sf::Color(14, 24, 24, 250),
            BoardBrassBright,
            true,
            14.0f);

        const bool raisingUndead = choosingRaiseUndead();
        const bool swapping = gameSnapshot.swapChoicePending;
        sf::Text title(font, swapping ? "SWAP" : raisingUndead ? "RAISE UNDEAD" : "FORESIGHT", 23);
        title.setLetterSpacing(1.8f);
        title.setFillColor(BoardBrassBright);
        centerText(title, {BoardCenterX, layout.panel.position.y + 28.0f});
        drawCrispText(window, title);
        // A scripted Story choice may require one exact revealed card. Derive
        // that requirement from the active step and only advertise it when the
        // authored card is actually present. Ordinary Foresight stays truthful,
        // while malformed Story data fails closed.
        std::string requiredStoryCard;
        if (!swapping && !raisingUndead && storyMode && storyStage == StoryStage::Objective &&
            storyMissionStep >= 0)
        {
            const StoryMission& mission = activeStoryMission();
            if (storyMissionStep < static_cast<int>(mission.script.size()))
            {
                const StoryScriptAction& step =
                    mission.script[static_cast<std::size_t>(storyMissionStep)];
                const bool cardIsPresent = !step.cardTitle.empty() &&
                    std::any_of(
                        choices.begin(),
                        choices.end(),
                        [&](const game_data::GameCard& card) {
                            return card.title == step.cardTitle;
                        });
                if (step.kind == StoryActionKind::ChooseForesight &&
                    step.owner == gameSnapshot.yourPlayer && cardIsPresent)
                {
                    requiredStoryCard = step.cardTitle;
                }
            }
        }

        const bool showingStoryCorrection = !swapping && !raisingUndead && storyMode &&
            storyStage == StoryStage::Objective && !storyCorrection.empty();
        const std::string guidance = swapping
            ? "Discard a card from your hand to the bottom of your deck.\nThen draw up to 2 cards, limited by hand space."
            : raisingUndead
            ? "Return an Undead Unit to your hand for free with 1 Health. Its next death exiles it."
            : showingStoryCorrection
            ? "TRY AGAIN: " + storyCorrection
            : !requiredStoryCard.empty()
                ? "STORY STEP: " + requiredStoryCard +
                    " is required.\nKeep the card marked REQUIRED. The other goes to the bottom."
                : "Your 50-Resource draw triggered Foresight.\nChoose one card. The rest go to the bottom of your deck.";
        const float guidanceWidth = layout.panel.size.x - 56.0f;
        unsigned int guidanceSize = 14;
        auto lines = wrapText(font, guidance, guidanceSize, guidanceWidth);
        while (lines.size() > 3 && guidanceSize > 11)
        {
            lines = wrapText(font, guidance, --guidanceSize, guidanceWidth);
        }
        if (showingStoryCorrection)
        {
            drawBeveledPlate(window,
                layout.panel.position + sf::Vector2f{16.0f, 45.0f},
                {layout.panel.size.x - 32.0f, 50.0f},
                sf::Color(54, 24, 22, 252), sf::Color(233, 128, 106), true, 8.0f);
        }
        const float lineHeight = static_cast<float>(guidanceSize) + 2.0f;
        float lineY = layout.panel.position.y + 70.0f -
            (static_cast<float>(lines.size()) - 1.0f) * lineHeight * 0.5f;
        for (const auto& line : lines)
        {
            drawCenteredText(window, font, line, guidanceSize, {BoardCenterX, lineY},
                             showingStoryCorrection ? sf::Color(255, 224, 210) : BoardParchment);
            lineY += lineHeight;
        }

        const std::size_t totalRows = layout.totalRows;
        clampListOffset(foresightChoiceRowOffset, totalRows, ForesightVisibleRows);
        const std::size_t visibleRows = std::min(
            ForesightVisibleRows, totalRows - foresightChoiceRowOffset);
        for (std::size_t visibleRow = 0; visibleRow < visibleRows; ++visibleRow)
        {
            const std::size_t row = foresightChoiceRowOffset + visibleRow;
            const std::size_t rowStart = row * ForesightChoiceColumns;
            const std::size_t rowCards = std::min(
                ForesightChoiceColumns, choices.size() - rowStart);
            for (std::size_t column = 0; column < rowCards; ++column)
            {
                const std::size_t index = rowStart + column;
                const sf::Vector2f position = layout.position(visibleRow, rowCards, column);
                const float x = position.x;
                const float y = position.y;
                const bool requiredChoice = !requiredStoryCard.empty() &&
                    choices[index].title == requiredStoryCard;
                drawGameCardFace(
                    {x, y},
                    choices[index],
                    requiredChoice,
                    true,
                    HandCardWidth,
                    12);
                drawCutPlate(
                    {x, y + HandCardHeight + 4.0f},
                    {HandCardWidth, 25.0f},
                    5.0f,
                    requiredChoice ? sf::Color(25, 66, 58, 248)
                                   : sf::Color(8, 14, 15, 238),
                    requiredChoice ? sf::Color(110, 244, 205)
                                   : withAlpha(BoardBrassBright, 190),
                    requiredChoice ? 2.0f : 1.0f);
                sf::Text choose(
                    font,
                    swapping ? "DISCARD" : requiredChoice ? "REQUIRED" : "CHOOSE",
                    requiredChoice ? 10 : 11);
                choose.setStyle(sf::Text::Bold);
                choose.setLetterSpacing(requiredChoice ? 0.45f : 0.8f);
                choose.setFillColor(
                    requiredChoice ? sf::Color(154, 255, 222) : BoardBrassBright);
                centerText(
                    choose,
                    {x + HandCardWidth * 0.5f, y + HandCardHeight + 16.0f});
                drawCrispText(window, choose);
            }
        }
        if (totalRows > ForesightVisibleRows)
        {
            sf::Text scrollHint(font, "SCROLL   |   ROWS " + std::to_string(foresightChoiceRowOffset + 1) +
                "-" + std::to_string(foresightChoiceRowOffset + visibleRows) + " OF " + std::to_string(totalRows), 12);
            scrollHint.setLetterSpacing(1.0f);
            scrollHint.setFillColor(BoardParchmentMuted);
            centerText(scrollHint, {BoardCenterX, layout.panel.position.y + layout.panel.size.y - 15.0f});
            drawCrispText(window, scrollHint);
        }
    };

    // Measure the visible art once per sheet. Ignore transparent padding when
    // centering markers and include every idle/walk frame in Story hover bounds.
    std::unordered_map<std::string, sf::IntRect> visibleFrameCache;
    const auto visibleFrameBounds = [&](const std::string& path, const sf::Texture& texture,
                                        unsigned int frameCount) {
        const std::string key = path + ":" + std::to_string(frameCount);
        if (const auto it = visibleFrameCache.find(key); it != visibleFrameCache.end())
            return it->second;
        const auto size = texture.getSize();
        const unsigned int frameWidth = size.x / frameCount;
        const sf::Image pixels = texture.copyToImage();
        const auto* rgba = pixels.getPixelsPtr();
        unsigned int left = frameWidth, top = size.y, right = 0, bottom = 0;
        for (unsigned int y = 0; y < size.y; y += 2)
            for (unsigned int x = 0; x < frameWidth * frameCount; x += 2)
                if (rgba[(static_cast<std::size_t>(y) * size.x + x) * 4 + 3] > 32)
                {
                    const unsigned int frameX = x % frameWidth;
                    left = std::min(left, frameX); right = std::max(right, frameX);
                    top = std::min(top, y); bottom = std::max(bottom, y);
                }
        sf::IntRect visible{{0, 0}, {static_cast<int>(frameWidth), static_cast<int>(size.y)}};
        if (left <= right && top <= bottom)
            visible = {{static_cast<int>(left), static_cast<int>(top)},
                {static_cast<int>(std::min(right + 2, frameWidth) - left),
                 static_cast<int>(std::min(bottom + 2, size.y) - top)}};
        return visibleFrameCache.emplace(key, visible).first->second;
    };

    struct HealthBadge
    {
        sf::Vector2f center;
        float scale;
        int health;
        int owner;
        bool dimmed;
        bool hero;
    };

    #include "story_board_dialogue.inl"

    auto drawGame = [&](const game_data::Snapshot* sceneSnapshot = nullptr, bool showPreviewHealth = false) {
        const auto& boardSnapshot = sceneSnapshot ? *sceneSnapshot : gameSnapshot;
        const bool drawStoryMode = !sceneSnapshot && storyMode;
        const bool storyResultAction = !sceneSnapshot && storyResultVisible();
        const auto drawnBoardCellMetrics = [&](int row, int column) {
            return boardCellMetricsForViewer(row, column, boardSnapshot.yourPlayer);
        };
        storyVisibleDetailsPieceId.reset();
        if (!haveSnapshot && !sceneSnapshot)
        {
            drawBeveledPlate(window, {BoardCenterX - 174.0f, 267.0f}, {348.0f, 66.0f},
                             withAlpha(BoardPlate, 235), BoardBrass, true, 10.0f);
            drawCenteredText(window, font, sandboxMode ? "Loading sandbox..." : "Connecting to match...",
                             24, {BoardCenterX, 300.0f}, BoardBrassBright);
            leaveGameButton.draw(window);
            return;
        }

        const int me = boardSnapshot.yourPlayer;
        const int sandboxPlayer = sandboxMode ? sandboxPlacementPlayer : me;
        const game_data::Phase phase = static_cast<game_data::Phase>(boardSnapshot.phase);
        if (!sceneSnapshot && !sandboxMode && !drawStoryMode && !conquestBattleMode)
        {
            leaveGameButton.setLabel(
                phase == game_data::Phase::GameOver ? "Leave" : "Resign");
        }
        const game_data::Piece* selectedPiece = !sceneSnapshot && selectedPieceId ? gamePieceById(*selectedPieceId) : nullptr;
        const game_data::Piece* draggedPiece =
            !sceneSnapshot && gameDragKind == GameDragKind::Piece && draggingPieceId ? gamePieceById(*draggingPieceId) : nullptr;
        const game_data::Piece* actingPiece = draggedPiece ? draggedPiece : selectedPiece;
        const bool previewingNextTurn = actingPiece && !sandboxMode &&
            actingPiece->owner != boardSnapshot.activePlayer;
        std::optional<game_data::Piece> nextTurnPiece;
        std::vector<game_data::Piece> previewPieces;
        if (previewingNextTurn)
        {
            previewPieces = boardSnapshot.pieces;
            for (auto& piece : previewPieces)
                if (piece.owner == actingPiece->owner) game_data::beginPieceTurn(piece);
            game_data::advanceTimedTransformations(previewPieces, actingPiece->owner,
                [&](const std::string& title) -> std::optional<game_data::GameCard> {
                    if (drawStoryMode) return resolvedStoryCardNamed(title);
                    const auto card = std::find_if(allCardLibrary.begin(), allCardLibrary.end(),
                        [&](const auto& definition) { return definition.title == title; });
                    if (card == allCardLibrary.end()) return std::nullopt;
                    return game_data::toGameCard(*card);
                });
            const auto preview = std::find_if(previewPieces.begin(), previewPieces.end(),
                [&](const auto& piece) { return piece.id == actingPiece->id; });
            if (preview != previewPieces.end()) nextTurnPiece = *preview;
        }
        const game_data::Piece* highlightedPiece = nextTurnPiece ? &*nextTurnPiece : actingPiece;
        const std::optional<std::pair<int, int>> draggedPieceSquare = [&]()
            -> std::optional<std::pair<int, int>> {
            if (!gameDragActive || !draggedPiece) return std::nullopt;
            const auto hovered = squareAtPixel(gameDragCurrentPos);
            if (!hovered) return std::nullopt;
            return std::pair<int, int>{
                hovered->first - gameDragPieceRowOffset,
                hovered->second - gameDragPieceColumnOffset};
        }();
        bool draggedPieceDropValid = false;
        if (draggedPiece && draggedPieceSquare)
        {
            const auto [row, column] = *draggedPieceSquare;
            const auto visible = game_data::piecesVisibleTo(boardSnapshot.pieces, draggedPiece->owner);
            const auto action = firstLegalCardAction(
                visible, boardSnapshot.holes, *draggedPiece, row, column,
                scriptedDragIndex(*draggedPiece, row, column), &boardSnapshot.pieces);
            draggedPieceDropValid = phase == game_data::Phase::Playing &&
                (sandboxMode || boardSnapshot.activePlayer == me) &&
                pieceCanTakeGameAction(*draggedPiece) &&
                action.legal;
        }
        const std::optional<std::size_t> actingHandIndex =
            sceneSnapshot ? std::nullopt :
            gameDragKind == GameDragKind::HandCard && draggingHandIndex ? draggingHandIndex : selectedHandIndex;
        const game_data::GameCard* draggedHandCard =
            !sceneSnapshot && gameDragActive && gameDragKind == GameDragKind::HandCard && draggingHandIndex &&
                *draggingHandIndex < boardSnapshot.hand.size()
            ? &boardSnapshot.hand[*draggingHandIndex]
            : nullptr;
        const bool draggingBoardCard = draggedHandCard &&
            ((draggedHandCard->type == "Unit" || draggedHandCard->type == "Hero") ||
             (draggedHandCard->type == "Enchantment" && draggedHandCard->target != "player"));
        const std::optional<std::pair<int, int>> draggedHandSquare =
            draggingBoardCard ? squareAtPixel(gameDragCurrentPos) : std::nullopt;
        bool draggedHandDropValid = false;
        auto cardFootprintCanDeploy = [&](const game_data::GameCard& card, int row, int column, bool starting) {
            if (row < 0 || column < 0 || row + card.height > game_data::BoardSize ||
                column + card.width > game_data::BoardSize)
            {
                return false;
            }
            for (int r = row; r < row + card.height; ++r)
            {
                for (int c = column; c < column + card.width; ++c)
                {
                    if (gamePieceAt(r, c))
                    {
                        return false;
                    }
                    if (starting)
                    {
                        const auto home = game_data::homeSquares(me);
                        if (std::find(home.begin(), home.end(), std::pair<int, int>{r, c}) == home.end())
                        {
                            return false;
                        }
                    }
                    else if (boardSnapshot.control[static_cast<std::size_t>(game_data::squareIndex(r, c))] != sandboxPlayer)
                    {
                        return false;
                    }
                }
            }
            return true;
        };
        if (draggedHandCard && draggedHandSquare)
        {
            const auto [row, column] = *draggedHandSquare;
            if (phase == game_data::Phase::HeroPlacement && draggedHandCard->type == "Hero")
            {
                draggedHandDropValid = cardFootprintCanDeploy(*draggedHandCard, row, column, true);
            }
            else if (phase == game_data::Phase::Playing &&
                     (draggedHandCard->type == "Unit" || (sandboxMode && draggedHandCard->type == "Hero")))
            {
                draggedHandDropValid = boardSnapshot.relentlessPieceId == 0 &&
                    (sandboxMode || boardSnapshot.activePlayer == me) &&
                    (sandboxMode || draggedHandCard->cost <= boardSnapshot.players[static_cast<std::size_t>(me - 1)].resources) &&
                    (sandboxMode || game_data::heroTraitsAllowCard(boardSnapshot.pieces, me, *draggedHandCard)) &&
                    cardFootprintCanDeploy(*draggedHandCard, row, column, false);
            }
            else if (phase == game_data::Phase::Playing &&
                     draggedHandCard->type == "Enchantment")
            {
                const game_data::Piece* occupant = gamePieceAt(row, column);
                const bool validTarget =
                    (draggedHandCard->target == "square" &&
                     boardSnapshot.holes[static_cast<std::size_t>(game_data::squareIndex(row, column))] == 0) ||
                    (draggedHandCard->target == "piece" && occupant != nullptr);
                draggedHandDropValid = validTarget && boardSnapshot.relentlessPieceId == 0 &&
                    (sandboxMode || boardSnapshot.activePlayer == me) &&
                    (sandboxMode || draggedHandCard->cost <=
                        boardSnapshot.players[static_cast<std::size_t>(me - 1)].resources);
            }
        }

        // Precompute highlight masks for the current selection.
        std::array<int, game_data::BoardSquares> highlight{};  // 0 none,1 move,2 attack,3 place,4 spell
        auto highlightFootprint = [&](int row, int column, int width, int height, int value) {
            for (int r = row; r < row + height && r < game_data::BoardSize; ++r)
                for (int c = column; c < column + width && c < game_data::BoardSize; ++c)
                    if (r >= 0 && c >= 0)
                        highlight[static_cast<std::size_t>(game_data::squareIndex(r, c))] = value;
        };
        if (phase == game_data::Phase::HeroPlacement &&
            boardSnapshot.players[static_cast<std::size_t>(me - 1)].heroesToPlace > 0)
        {
            const game_data::GameCard* selectedHero = actingHandIndex && *actingHandIndex < boardSnapshot.hand.size()
                ? &boardSnapshot.hand[*actingHandIndex]
                : nullptr;
            if (selectedHero && selectedHero->type == "Hero")
            {
                for (int r = 0; r < game_data::BoardSize; ++r)
                    for (int c = 0; c < game_data::BoardSize; ++c)
                        if (cardFootprintCanDeploy(*selectedHero, r, c, true))
                            highlightFootprint(r, c, selectedHero->width, selectedHero->height, 3);
            }
            else
            {
                for (const auto& [r, c] : game_data::homeSquares(me))
                    if (!gamePieceAt(r, c))
                        highlight[static_cast<std::size_t>(game_data::squareIndex(r, c))] = 3;
            }
        }
        else if (phase == game_data::Phase::Playing)
        {
            const bool pieceCanHighlight = highlightedPiece &&
                ((previewingNextTurn && !highlightedPiece->hasActed) ||
                 (!previewingNextTurn &&
                  pieceCanTakeTurnAction(*highlightedPiece, boardSnapshot.activePlayer)));
            if (pieceCanHighlight && highlightedPiece->sleepTurnsRemaining == 0 &&
                highlightedPiece->rootedTurnsRemaining == 0)
            {
                // Highlight against the acting piece's view of the board:
                // dematerialized enemies read as open squares (never as
                // attack targets), so nothing betrays where they hide.
                const std::vector<game_data::Piece> visiblePieces =
                    game_data::piecesVisibleTo(previewingNextTurn ? previewPieces : boardSnapshot.pieces, highlightedPiece->owner);
                for (int r = 0; r < game_data::BoardSize; ++r)
                {
                    for (int c = 0; c < game_data::BoardSize; ++c)
                    {
                        const std::size_t idx = static_cast<std::size_t>(game_data::squareIndex(r, c));
                        const auto action = firstLegalCardAction(
                            visiblePieces, boardSnapshot.holes, *highlightedPiece, r, c,
                            scriptedDragIndex(*highlightedPiece, r, c));
                        if (action.legal)
                        {
                            // Healing, control, and non-damaging status actions
                            // still use the authoritative attack-target path, but
                            // need their own visual language from damage attacks.
                            const int highlightValue = action.attacks
                                ? ((action.heal > 0 || action.control > 0 || action.damage == 0) ? 4 : 2)
                                : 1;
                            if (action.moves)
                            {
                                highlightFootprint(
                                    r, c, highlightedPiece->width, highlightedPiece->height,
                                    highlightValue);
                            }
                            else
                            {
                                highlight[idx] = highlightValue;
                            }
                        }
                        if (!action.attacks && !game_data::findPieceAt(visiblePieces, r, c))
                        {
                            game_data::Piece square;
                            square.row = r;
                            square.column = c;
                            for (std::size_t i = 0; i < highlightedPiece->actions.size(); ++i)
                            {
                                const auto& weapon = highlightedPiece->actions[i];
                                if (!weapon.canAttack || weapon.state != highlightedPiece->actionState ||
                                    (highlightedPiece->repeatActionIndex >= 0 &&
                                     static_cast<int>(i) != highlightedPiece->repeatActionIndex))
                                    continue;
                                const auto kind = static_cast<game_data::ActionKind>(weapon.kind);
                                bool reaches = false;
                                if (kind == game_data::ActionKind::Ranged)
                                    reaches = game_data::rangedActionReachesTarget(
                                        visiblePieces, *highlightedPiece, square, weapon);
                                else if ((kind == game_data::ActionKind::Capture ||
                                          (kind == game_data::ActionKind::Slide && !weapon.canMove)) &&
                                         (!weapon.canMove || (highlightedPiece->sleepTurnsRemaining == 0 &&
                                          game_data::slowAllowsMove(*highlightedPiece, r, c))))
                                    reaches = game_data::actionPatternMatches(weapon.pattern,
                                        r - highlightedPiece->row, c - highlightedPiece->column,
                                        weapon.minRange, weapon.maxRange) &&
                                        (static_cast<game_data::MovePattern>(weapon.pattern) == game_data::MovePattern::Jump ||
                                         game_data::actionPathClear(visiblePieces, *highlightedPiece, r, c, weapon.passThrough)) &&
                                        (!weapon.canMove || game_data::pieceFootprintFree(visiblePieces, *highlightedPiece, r, c));
                                if (reaches)
                                {
                                    highlight[idx] = weapon.damage > 0 && weapon.control == 0 ? 2 : 4;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            else if (!previewingNextTurn && (sandboxMode || boardSnapshot.activePlayer == me) &&
                     boardSnapshot.relentlessPieceId == 0 &&
                     actingHandIndex && *actingHandIndex < boardSnapshot.hand.size())
            {
                const game_data::GameCard& card = boardSnapshot.hand[*actingHandIndex];
                if (sandboxMode || game_data::heroTraitsAllowCard(boardSnapshot.pieces, me, card))
                {
                    for (int r = 0; r < game_data::BoardSize; ++r)
                    {
                        for (int c = 0; c < game_data::BoardSize; ++c)
                        {
                            const std::size_t idx = static_cast<std::size_t>(game_data::squareIndex(r, c));
                            const game_data::Piece* occupant = gamePieceAt(r, c);
                            if (card.type == "Unit" || (sandboxMode && card.type == "Hero"))
                            {
                                if (cardFootprintCanDeploy(card, r, c, false))
                                {
                                    highlightFootprint(r, c, card.width, card.height, 3);
                                }
                            }
                            else if (card.type == "Spell" && card.effect == "damage" &&
                                     occupant && occupant->owner != sandboxPlayer)
                            {
                                highlight[idx] = 2;
                            }
                            else if (card.type == "Spell" && card.effect == "heal" &&
                                     occupant && occupant->owner == sandboxPlayer)
                            {
                                highlight[idx] = 4;
                            }
                            else if (card.type == "Enchantment" && card.target == "square" &&
                                     boardSnapshot.holes[idx] == 0)
                            {
                                highlight[idx] = 4;
                            }
                            else if (card.type == "Enchantment" && card.target == "piece" && occupant)
                            {
                                highlight[idx] = 4;
                            }
                        }
                    }
                }
            }
        }
        if (captureRequest && captureValidationScreen == "game-selected" &&
            (highlight[game_data::squareIndex(3, 3)] != 1 ||
             highlight[game_data::squareIndex(4, 4)] != 2 ||
             highlight[game_data::squareIndex(5, 5)] != 2 ||
             highlight[game_data::squareIndex(2, 3)] != 0))
        {
            failCaptureValidation("Bog Spearman must preview the adjacent thrust and both empty Hooked Spear ranges.");
        }
        if (drawStoryMode && storyTargetRow >= 0 && storyTargetColumn >= 0 &&
            game_data::inBounds(storyTargetRow, storyTargetColumn))
        {
            const std::size_t targetIndex =
                static_cast<std::size_t>(game_data::squareIndex(storyTargetRow, storyTargetColumn));
            bool restrictToAuthoredTarget = false;
            bool requiredActorSelected = false;
            if (storyStage == StoryStage::Objective)
            {
                const StoryMission& activeMission =
                    storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
                if (storyMissionStep >= 0 &&
                    storyMissionStep < static_cast<int>(activeMission.script.size()))
                {
                    const StoryScriptAction& step =
                        activeMission.script[static_cast<std::size_t>(storyMissionStep)];
                    restrictToAuthoredTarget =
                        step.kind == StoryActionKind::Move || step.kind == StoryActionKind::Attack;
                    requiredActorSelected = step.actorRole.empty() ||
                        (highlightedPiece &&
                         highlightedPiece->id == storyPieceIdForRole(step.actorRole));
                }
            }
            if (restrictToAuthoredTarget)
            {
                const int normalActionMarker =
                    requiredActorSelected ? highlight[targetIndex] : 0;
                std::fill(highlight.begin(), highlight.end(), 0);
                highlight[targetIndex] = normalActionMarker;
            }
            else
            {
                highlight[targetIndex] = 5;
            }
        }

        const std::array<sf::Vector2f, 4> boardTop = {
            boardEdgePoint(0, 0),
            boardEdgePoint(0, game_data::BoardSize),
            boardEdgePoint(game_data::BoardSize, game_data::BoardSize),
            boardEdgePoint(game_data::BoardSize, 0)};

        // Shrinks a quad toward its centroid, for the inset markers that keep the
        // stone visible underneath a range highlight.
        const auto insetQuad = [](std::array<sf::Vector2f, 4> corners, float factor) {
            sf::Vector2f centroid{0.0f, 0.0f};
            for (const sf::Vector2f& corner : corners)
            {
                centroid += corner;
            }
            centroid /= 4.0f;
            for (sf::Vector2f& corner : corners)
            {
                corner = centroid + (corner - centroid) * factor;
            }
            return corners;
        };

        // A band running along one edge of the board, offset outward along that
        // edge's normal. The ends overshoot by the band width so neighbouring
        // bands overlap into a mitred corner.
        const auto edgeBand = [](sf::Vector2f from, sf::Vector2f to, float thickness) {
            const sf::Vector2f delta = to - from;
            const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
            if (length < 0.001f)
            {
                return std::array<sf::Vector2f, 4>{from, to, to, from};
            }
            const sf::Vector2f along = delta / length;
            const sf::Vector2f outward{along.y, -along.x};
            const sf::Vector2f start = from - along * thickness;
            const sf::Vector2f end = to + along * thickness;
            return std::array<sf::Vector2f, 4>{
                start, end, end + outward * thickness, start + outward * thickness};
        };

        const auto forEachBoardEdge = [&](float thickness, const auto& body) {
            for (std::size_t i = 0; i < boardTop.size(); ++i)
            {
                body(edgeBand(boardTop[i], boardTop[(i + 1) % boardTop.size()], thickness));
            }
        };

        // The board's own shadow on the swamp floor, so it reads as an object
        // resting in the scene rather than a rectangle pasted over the backdrop.
        for (int i = 0; i < 4; ++i)
        {
            const float spread = 6.0f + static_cast<float>(i) * 7.0f;
            drawQuad(
                offsetQuad(boardTop, {spread * 0.45f, spread}),
                sf::Color(0, 0, 0, static_cast<std::uint8_t>(64 - i * 13)));
        }

        const sf::Vector2f topLeft = boardTop[0];
        const sf::Vector2f topRight = boardTop[1];
        const sf::Vector2f bottomRight = boardTop[2];
        const sf::Vector2f bottomLeft = boardTop[3];

        // Slab sides. Gradients read as a thick stone edge; flat fills read as
        // three coloured strips.
        drawGradientQuad(
            window,
            {topRight, {topRight.x + 5.0f, topRight.y + BoardThickness * 0.42f},
             {bottomRight.x + 11.0f, bottomRight.y + BoardThickness}, bottomRight},
            sf::Color(16, 26, 27, 246),
            sf::Color(6, 11, 12, 246));
        drawGradientQuad(
            window,
            {topLeft, {topLeft.x - 5.0f, topLeft.y + BoardThickness * 0.42f},
             {bottomLeft.x - 11.0f, bottomLeft.y + BoardThickness}, bottomLeft},
            sf::Color(14, 23, 24, 246),
            sf::Color(5, 10, 11, 246));
        drawGradientQuad(
            window,
            {bottomLeft, bottomRight, {bottomRight.x + 11.0f, bottomRight.y + BoardThickness},
             {bottomLeft.x - 11.0f, bottomLeft.y + BoardThickness}},
            shadeColor(BoardBrass, 0.62f),
            sf::Color(24, 15, 9, 250));

        // Dark ground under the tiles, so grout gaps read as depth.
        drawQuad(boardTop, sf::Color(7, 11, 12, 250));

        // ---- Playing surface ------------------------------------------------
        for (int screenRow = 0; screenRow < game_data::BoardSize; ++screenRow)
        {
            const int row = rowForScreenRow(screenRow, me);
            for (int column = 0; column < game_data::BoardSize; ++column)
            {
                const std::size_t idx = static_cast<std::size_t>(game_data::squareIndex(row, column));
                const BoardCellMetrics metrics = drawnBoardCellMetrics(row, column);

                // Two stone tones, then a vignette that keeps the middle of the
                // board the brightest thing on screen, then a slight lift toward
                // the near edge for the viewer-side light.
                const bool paleStone = (row + column) % 2 == 0;
                const sf::Color stone = paleStone ? BoardStoneLight : BoardStoneDark;
                const float acrossBoard =
                    (static_cast<float>(column) + 0.5f) / static_cast<float>(game_data::BoardSize)
                        * 2.0f - 1.0f;
                const float intoBoard =
                    (static_cast<float>(screenRow) + 0.5f) / static_cast<float>(game_data::BoardSize)
                        * 2.0f - 1.0f;
                const float vignette = 1.0f - 0.22f * std::min(
                    1.0f, acrossBoard * acrossBoard * 0.9f + intoBoard * intoBoard * 0.5f);
                const float depth =
                    static_cast<float>(screenRow) / static_cast<float>(game_data::BoardSize - 1);
                const float lift = 0.88f + 0.22f * depth;
                drawGradientQuad(
                    window,
                    metrics.corners,
                    shadeColor(stone, vignette * lift * 0.88f),
                    shadeColor(stone, vignette * lift * 1.10f));

                // Territory is a wash plus an edge, not a paint-bucket fill: the
                // stone has to keep showing through or the board reads as two
                // blocks of colour.
                const int controller = boardSnapshot.control[idx];
                if (controller != 0)
                {
                    const sf::Color tint = ownerTint(controller);
                    drawGradientQuad(
                        window,
                        metrics.corners,
                        withAlpha(tint, static_cast<int>(tint.a * 0.72f)),
                        tint);
                    const std::array<sf::Vector2f, 4> rim = insetQuad(metrics.corners, 0.9f);
                    const bool playerTerritory = controller == 1 || controller == 2;
                    const float rimThickness = playerTerritory ? 1.25f : 1.0f;
                    const int rimAlpha = playerTerritory ? 156 : 74;
                    for (std::size_t i = 0; i < rim.size(); ++i)
                    {
                        drawEdgeLine(
                            window,
                            rim[i],
                            rim[(i + 1) % rim.size()],
                            rimThickness,
                            withAlpha(ownerColor(controller), rimAlpha));
                    }
                }

                if (boardSnapshot.holes[idx] != 0)
                {
                    // A collapsed square: a dark shaft with a lit near lip.
                    const sf::Vector2f anchor = boardCellAnchor(metrics);
                    const sf::Vector2f mouth{anchor.x, anchor.y - 6.0f * metrics.depthScale};
                    drawSoftEllipse(
                        window,
                        mouth,
                        18.0f * metrics.depthScale,
                        8.0f * metrics.depthScale,
                        sf::Color(0, 0, 0, 235),
                        5);
                    drawEllipseOutline(
                        window,
                        {mouth.x, mouth.y + 1.6f * metrics.depthScale},
                        13.0f * metrics.depthScale,
                        5.4f * metrics.depthScale,
                        1.2f,
                        sf::Color(96, 74, 46, 170));
                }
            }
        }

        // A restrained authored material pass keeps the board from reading as
        // a flat shader grid. It is intentionally low-opacity: the tactical
        // cell tones, territory washes, and state markers remain the source of
        // truth for gameplay readability.
        if (boardSurfaceTexture)
        {
            const sf::Vector2u textureSize = boardSurfaceTexture->getSize();
            if (textureSize.x > 0 && textureSize.y > 0)
            {
                sf::VertexArray surface(sf::PrimitiveType::TriangleFan, 4);
                const sf::Vector2f textureExtent{
                    static_cast<float>(textureSize.x), static_cast<float>(textureSize.y)};
                for (std::size_t i = 0; i < boardTop.size(); ++i)
                {
                    surface[i].position = boardTop[i];
                    surface[i].color = sf::Color(255, 255, 255, 66);
                }
                surface[0].texCoords = {0.0f, 0.0f};
                surface[1].texCoords = {textureExtent.x, 0.0f};
                surface[2].texCoords = textureExtent;
                surface[3].texCoords = {0.0f, textureExtent.y};

                sf::RenderStates states;
                states.texture = boardSurfaceTexture;
                window.draw(surface, states);
            }
        }

        // ---- Grout ----------------------------------------------------------
        // Drawn in one pass over the whole grid rather than as per-cell outlines,
        // so every joint is one consistent dark seam with a lit upper lip instead
        // of the doubled bright hairline an outlined quad leaves behind.
        for (int screenEdge = 0; screenEdge <= game_data::BoardSize; ++screenEdge)
        {
            const float depth =
                static_cast<float>(screenEdge) / static_cast<float>(game_data::BoardSize);
            const float weight = 0.9f + 1.5f * depth;
            const sf::Vector2f left = boardEdgePoint(screenEdge, 0);
            const sf::Vector2f right = boardEdgePoint(screenEdge, game_data::BoardSize);
            drawEdgeLine(window, left, right, weight, withAlpha(BoardGrout, 225));
            drawEdgeLine(
                window,
                {left.x, left.y - weight * 0.7f},
                {right.x, right.y - weight * 0.7f},
                std::max(0.6f, weight * 0.45f),
                sf::Color(126, 138, 128, 40));
        }
        for (int columnEdge = 0; columnEdge <= game_data::BoardSize; ++columnEdge)
        {
            for (int screenEdge = 0; screenEdge < game_data::BoardSize; ++screenEdge)
            {
                // Row spacing is non-linear, so a column seam has to be walked
                // segment by segment rather than drawn as one straight line.
                const float depth =
                    static_cast<float>(screenEdge) / static_cast<float>(game_data::BoardSize);
                drawEdgeLine(
                    window,
                    boardEdgePoint(screenEdge, columnEdge),
                    boardEdgePoint(screenEdge + 1, columnEdge),
                    0.9f + 1.3f * depth,
                    withAlpha(BoardGrout, 215));
            }
        }

        // ---- Range indicators and drop previews ------------------------------
        for (int screenRow = 0; screenRow < game_data::BoardSize; ++screenRow)
        {
            const int row = rowForScreenRow(screenRow, me);
            for (int column = 0; column < game_data::BoardSize; ++column)
            {
                const std::size_t idx = static_cast<std::size_t>(game_data::squareIndex(row, column));
                const BoardCellMetrics metrics = drawnBoardCellMetrics(row, column);

                if (highlight[idx] != 0 && highlight[idx] != 5)
                {
                    const sf::Color colors[] = {
                        sf::Color::Transparent, sf::Color(126, 214, 178), sf::Color(226, 108, 88),
                        BoardBrassBright, sf::Color(186, 138, 234)};
                    const sf::Color color = colors[highlight[idx]];
                    const auto face = insetQuad(metrics.corners, 0.92f);
                    drawGradientQuad(window, face, withAlpha(color, 58), withAlpha(color, 90));
                    for (std::size_t i = 0; i < face.size(); ++i)
                    {
                        drawEdgeLine(window, face[i], face[(i + 1) % face.size()],
                            1.5f, withAlpha(color, 215));
                    }
                }

                if (drawStoryMode && row == storyTargetRow && column == storyTargetColumn)
                {
                    // Objective marker: a pulsing brass target ring set into the
                    // square, rather than the flat rectangle it replaces.
                    const sf::Vector2f anchor = boardCellAnchor(metrics);
                    const float pulse = 0.5f + 0.5f * std::sin(animationTime * 3.2f);
                    const sf::Vector2f center{anchor.x, anchor.y - 6.0f * metrics.depthScale};
                    const std::array<sf::Vector2f, 4> face = insetQuad(metrics.corners, 0.8f);
                    drawGradientQuad(
                        window, face, withAlpha(BoardBrassBright, 30),
                        withAlpha(BoardBrassBright, 58));
                    for (std::size_t i = 0; i < face.size(); ++i)
                    {
                        drawEdgeLine(
                            window, face[i], face[(i + 1) % face.size()], 1.4f,
                            withAlpha(BoardBrassBright, 190));
                    }
                    drawSoftEllipse(
                        window,
                        center,
                        (15.0f + 3.0f * pulse) * metrics.depthScale,
                        (6.5f + 1.4f * pulse) * metrics.depthScale,
                        withAlpha(BoardBrassBright, static_cast<int>(96.0f + 54.0f * pulse)),
                        5);
                    drawEllipseOutline(
                        window,
                        center,
                        (13.0f + 2.4f * pulse) * metrics.depthScale,
                        (5.6f + 1.1f * pulse) * metrics.depthScale,
                        1.6f,
                        withAlpha(BoardBrassBright, 240));
                    drawEllipseOutline(
                        window,
                        center,
                        6.0f * metrics.depthScale,
                        2.6f * metrics.depthScale,
                        1.3f,
                        withAlpha(BoardBrassBright, 210));
                }

                const bool hoveringHandDrop = draggedHandSquare && draggedHandCard &&
                    row >= draggedHandSquare->first &&
                    row < draggedHandSquare->first + draggedHandCard->height &&
                    column >= draggedHandSquare->second &&
                    column < draggedHandSquare->second + draggedHandCard->width;
                const bool hoveringPieceDrop = draggedPieceSquare && draggedPiece &&
                    row >= draggedPieceSquare->first &&
                    row < draggedPieceSquare->first + draggedPiece->height &&
                    column >= draggedPieceSquare->second &&
                    column < draggedPieceSquare->second + draggedPiece->width;
                if (hoveringHandDrop || hoveringPieceDrop)
                {
                    const bool valid = hoveringHandDrop ? draggedHandDropValid : draggedPieceDropValid;
                    const sf::Color accent = valid
                        ? sf::Color(132, 232, 186)
                        : sf::Color(232, 104, 92);
                    drawGradientQuad(
                        window,
                        metrics.corners,
                        withAlpha(accent, 52),
                        withAlpha(accent, 88));
                    for (std::size_t i = 0; i < metrics.corners.size(); ++i)
                    {
                        drawEdgeLine(
                            window,
                            metrics.corners[i],
                            metrics.corners[(i + 1) % metrics.corners.size()],
                            2.4f,
                            withAlpha(accent, 246));
                    }
                }
            }
        }

        // The cursor belongs to the floor. Drawing the outline after the
        // figures put a gold stripe across the unit and its health badge.
        if (drawStoryMode && storyKeyboardNavigationActive &&
            storyGameKeyboardFocus == StoryGameKeyboardFocus::Board &&
            storyStage == StoryStage::Objective &&
            !resignConfirmPopupVisible && !inspectedPieceId && !inspectedHandIndex &&
            storyPopupPanels.empty() && pendingCardChoices().empty())
        {
            const auto cell = drawnBoardCellMetrics(storyBoardKeyboardCursor.row, storyBoardKeyboardCursor.column);
            drawQuad(insetQuad(cell.corners, 0.91f), sf::Color(28, 232, 204, 34),
                     3.0f, sf::Color(255, 224, 118, 244));
        }

        // ---- Board frame -----------------------------------------------------
        // Drawn over the outermost tiles so the brass reads as a rim capping the
        // slab. Bands overlap at the corners, which mitres them.
        forEachBoardEdge(3.0f, [&](const std::array<sf::Vector2f, 4>& band) {
            drawQuad(offsetQuad(band, {2.0f, 3.0f}), sf::Color(0, 0, 0, 120));
        });
        forEachBoardEdge(9.0f, [&](const std::array<sf::Vector2f, 4>& band) {
            drawGradientQuad(window, band, shadeColor(BoardBrass, 1.02f), BoardBrassDim);
        });
        forEachBoardEdge(2.0f, [&](const std::array<sf::Vector2f, 4>& band) {
            drawGradientQuad(
                window, band, withAlpha(BoardBrassBright, 168), withAlpha(BoardBrassBright, 44));
        });
        for (std::size_t i = 0; i < boardTop.size(); ++i)
        {
            // Outer keeper line, and a rivet at each mitre.
            const sf::Vector2f from = boardTop[i];
            const sf::Vector2f to = boardTop[(i + 1) % boardTop.size()];
            const sf::Vector2f delta = to - from;
            const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
            if (length > 0.001f)
            {
                const sf::Vector2f outward{delta.y / length, -delta.x / length};
                drawEdgeLine(
                    window,
                    from + outward * 9.0f,
                    to + outward * 9.0f,
                    1.2f,
                    withAlpha(palette::SteelDeep, 220));
            }
            drawStud(window, from, 2.6f, withAlpha(palette::SteelBright, 220));
        }

        // Pieces.
        std::vector<const game_data::Piece*> pieceDrawOrder;
        pieceDrawOrder.reserve(boardSnapshot.pieces.size());
        for (const game_data::Piece& piece : boardSnapshot.pieces)
        {
            if (gameDragActive && draggedPiece && piece.id == draggedPiece->id)
            {
                continue;
            }
            pieceDrawOrder.push_back(&piece);
        }
        std::sort(pieceDrawOrder.begin(), pieceDrawOrder.end(), [&](const game_data::Piece* a, const game_data::Piece* b) {
            const BoardCellMetrics aCell = drawnBoardCellMetrics(a->row, a->column);
            const BoardCellMetrics bCell = drawnBoardCellMetrics(b->row, b->column);
            if (aCell.screenRow != bCell.screenRow)
            {
                return aCell.screenRow < bCell.screenRow;
            }
            return a->column < b->column;
        });

        int requiredStoryActorId = 0;
        int requiredStoryTargetId = 0;
        std::vector<int> requiredStorySurvivorIds;
        if (drawStoryMode && storyStage == StoryStage::Objective)
        {
            const StoryMission& activeMission =
                storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
            requiredStorySurvivorIds.reserve(
                activeMission.requiredSurvivorRoles.size());
            for (std::string_view role : activeMission.requiredSurvivorRoles)
            {
                const int survivorId = storyPieceIdForRole(role);
                if (survivorId != 0)
                {
                    requiredStorySurvivorIds.push_back(survivorId);
                }
            }
            if (storyMissionStep >= 0 &&
                storyMissionStep < static_cast<int>(activeMission.script.size()))
            {
                const StoryScriptAction& currentStep =
                    activeMission.script[static_cast<std::size_t>(storyMissionStep)];
                if (!currentStep.actorRole.empty())
                {
                    requiredStoryActorId = storyPieceIdForRole(currentStep.actorRole);
                }
                if (!currentStep.targetRole.empty())
                {
                    requiredStoryTargetId = storyPieceIdForRole(currentStep.targetRole);
                }
                else if (!currentStep.effectRole.empty())
                {
                    requiredStoryTargetId = storyPieceIdForRole(currentStep.effectRole);
                }
            }
            else if (activeMission.objectiveSpec.kind == StoryObjectiveKind::DefeatRole &&
                     !activeMission.objectiveSpec.targetRole.empty())
            {
                requiredStoryTargetId =
                    storyPieceIdForRole(activeMission.objectiveSpec.targetRole);
            }
        }

        // Draw numbers above all the bases. During a lunge or a crossing move,
        // an adjacent piece can briefly share the very same badge position.
        std::vector<HealthBadge> healthBadges;
        healthBadges.reserve(pieceDrawOrder.size() + pieceKilledAnimations.size());
        const auto queueHealth = [&](sf::Vector2f center, float scale, const game_data::Piece& piece,
                                     int health, bool dimmed) {
            const auto available = [&](sf::Vector2f candidate) {
                return candidate.y < GameBottomBarY - 14.0f &&
                    std::none_of(healthBadges.begin(), healthBadges.end(), [&](const HealthBadge& other) {
                        const float gap = std::clamp(9.0f * other.scale, 8.0f, 11.0f) +
                            std::clamp(9.0f * scale, 8.0f, 11.0f) + 2.0f;
                        return (candidate - other.center).lengthSquared() < gap * gap;
                    });
            };
            if (!available(center))
            {
                const float inward = piece.owner == 1 ? 24.0f : -24.0f;
                for (const sf::Vector2f offset : {sf::Vector2f{inward, 0.0f}, {0.0f, -26.0f},
                                                  {-inward, 0.0f}, {inward, -26.0f}, {0.0f, 26.0f}})
                {
                    if (available(center + offset))
                    {
                        center += offset;
                        break;
                    }
                }
            }
            healthBadges.push_back({center, scale, health, piece.owner, dimmed, piece.isHero});
        };
        const auto paintHealth = [&]() {
            for (const HealthBadge& badge : healthBadges)
            {
                drawPieceHealthBadge(window, badge.center, badge.scale, badge.health, badge.owner,
                                     badge.dimmed, font, badge.hero);
            }
        };
        const auto drawPieceLayer = [&](bool foregroundOnly) {
        for (const game_data::Piece* piecePtr : pieceDrawOrder)
        {
            const game_data::Piece& piece = *piecePtr;
            BoardCellMetrics cell = drawnBoardCellMetrics(piece.row, piece.column);
            sf::Vector2f anchor = boardFootprintAnchor(
                piece.row, piece.column, piece.width, piece.height, boardSnapshot.yourPlayer);
            sf::Vector2f baseCenter = boardFootprintCenter(
                piece.row, piece.column, piece.width, piece.height, boardSnapshot.yourPlayer);
            sf::Vector2f healthBadgeCenter = boardFootprintHealthBadgeCenter(
                piece.row,
                piece.column,
                piece.width,
                piece.height,
                boardSnapshot.yourPlayer,
                piece.owner);
            float pieceScale = cell.depthScale;
            bool isMoving = false;
            float walkAnimationElapsed = 0.0f;
            float attackAnimationProgress = -1.0f;
            std::optional<sf::Vector2f> attackImpactAnchor;
            if (const auto animation = pieceMoveAnimations.find(piece.id); animation != pieceMoveAnimations.end())
            {
                walkAnimationElapsed = std::max(0.0f, animationTime - animation->second.startTime);
                const float progress = std::min(walkAnimationElapsed / animation->second.duration, 1.0f);
                if (progress < 1.0f)
                {
                    isMoving = true;
                    const BoardCellMetrics startCell = boardCellMetricsForViewer(
                        animation->second.fromRow, animation->second.fromColumn, boardSnapshot.yourPlayer);
                    const BoardCellMetrics endCell = boardCellMetricsForViewer(
                        animation->second.toRow, animation->second.toColumn, boardSnapshot.yourPlayer);
                    const sf::Vector2f start = boardFootprintAnchor(
                        animation->second.fromRow, animation->second.fromColumn,
                        piece.width, piece.height, boardSnapshot.yourPlayer);
                    const sf::Vector2f end = boardFootprintAnchor(
                        animation->second.toRow, animation->second.toColumn,
                        piece.width, piece.height, boardSnapshot.yourPlayer);
                    const sf::Vector2f startBaseCenter = boardFootprintCenter(
                        animation->second.fromRow,
                        animation->second.fromColumn,
                        piece.width,
                        piece.height,
                        boardSnapshot.yourPlayer);
                    const sf::Vector2f endBaseCenter = boardFootprintCenter(
                        animation->second.toRow,
                        animation->second.toColumn,
                        piece.width,
                        piece.height,
                        boardSnapshot.yourPlayer);
                    const sf::Vector2f startHealthBadgeCenter =
                        boardFootprintHealthBadgeCenter(
                            animation->second.fromRow,
                            animation->second.fromColumn,
                            piece.width,
                            piece.height,
                            boardSnapshot.yourPlayer,
                            piece.owner);
                    const sf::Vector2f endHealthBadgeCenter =
                        boardFootprintHealthBadgeCenter(
                            animation->second.toRow,
                            animation->second.toColumn,
                            piece.width,
                            piece.height,
                            boardSnapshot.yourPlayer,
                            piece.owner);
                    anchor = {
                        start.x + (end.x - start.x) * progress,
                        start.y + (end.y - start.y) * progress};
                    baseCenter = {
                        startBaseCenter.x + (endBaseCenter.x - startBaseCenter.x) * progress,
                        startBaseCenter.y + (endBaseCenter.y - startBaseCenter.y) * progress};
                    healthBadgeCenter = {
                        startHealthBadgeCenter.x +
                            (endHealthBadgeCenter.x - startHealthBadgeCenter.x) * progress,
                        startHealthBadgeCenter.y +
                            (endHealthBadgeCenter.y - startHealthBadgeCenter.y) * progress};
                    pieceScale = startCell.depthScale + (endCell.depthScale - startCell.depthScale) * progress;
                }
                else
                {
                    pieceMoveAnimations.erase(piece.id);
                }
            }

            if (const auto animation = pieceAttackAnimations.find(piece.id); animation != pieceAttackAnimations.end())
            {
                const float attackElapsed = std::max(0.0f, animationTime - animation->second.startTime);
                const float progress = std::min(attackElapsed / animation->second.duration, 1.0f);
                if (progress < 1.0f)
                {
                    const BoardCellMetrics targetCell = boardCellMetricsForViewer(
                        animation->second.targetRow,
                        animation->second.targetColumn,
                        boardSnapshot.yourPlayer);
                    const sf::Vector2f targetAnchor = boardCellAnchor(targetCell);
                    attackImpactAnchor = targetAnchor;
                    attackAnimationProgress = progress;

                    const float dx = targetAnchor.x - anchor.x;
                    const float dy = targetAnchor.y - anchor.y;
                    const float distance = std::sqrt(dx * dx + dy * dy);
                    if (distance > 0.001f)
                    {
                        const float lunge = std::sin(progress * Pi) * AttackLungePixels * pieceScale;
                        const float shake = std::sin(progress * Pi * 6.0f) *
                            AttackShakePixels * pieceScale * (1.0f - progress);
                        const sf::Vector2f lungeOffset{
                            dx / distance * lunge,
                            dy / distance * lunge + shake};
                        anchor += lungeOffset;
                        baseCenter += lungeOffset;
                        healthBadgeCenter += lungeOffset;
                        pieceScale *= 1.0f + 0.045f * std::sin(progress * Pi);
                    }
                }
                else
                {
                    pieceAttackAnimations.erase(piece.id);
                }
            }

            const bool pieceUnavailable =
                ((piece.hasActed ||
                  (boardSnapshot.relentlessPieceId != 0 && piece.id != boardSnapshot.relentlessPieceId) ||
                  (boardSnapshot.players[static_cast<std::size_t>(
                       std::clamp(boardSnapshot.activePlayer, 1, 2) - 1)]
                       .pieceActionUsedThisTurn &&
                   boardSnapshot.relentlessPieceId == 0 &&
                   boardSnapshot.commandingPieceId == 0 &&
                   piece.repeatActionIndex < 0)) &&
                 piece.owner == boardSnapshot.activePlayer) || piece.disabledTurns > 0;

            const std::string& walkPath = pieceWalkAnimPath(piece);
            const std::string& tokenPath = pieceTokenPath(piece);
            const bool usesState1Token = game_data::pieceUsesState1Token(piece);
            sf::Color pieceTint = pieceUnavailable
                ? sf::Color(150, 150, 150, 215)
                : sf::Color::White;
            if (piece.hidden)
            {
                // Dematerialized: only its owner is sent this piece, so make
                // the hidden state obvious — a pulsing glow and a ghostly body.
                const float pulse = 0.5f + 0.5f * std::sin(animationTime * 3.2f);
                const float glowRadius = (17.0f + 4.0f * pulse) * pieceScale;
                sf::CircleShape glow(glowRadius);
                glow.setOrigin({glowRadius, glowRadius});
                glow.setScale({1.35f, 0.62f});
                glow.setPosition({anchor.x, anchor.y - 4.0f * pieceScale});
                glow.setFillColor(sf::Color(
                    140, 222, 255,
                    static_cast<std::uint8_t>(58.0f + 52.0f * pulse)));
                window.draw(glow);
                pieceTint.a = 132;
            }
            int walkFrame = -1;
            int idleFrame = -1;
            const std::string* reactionPath = nullptr;
            int reactionFrames = 1;
            int reactionFrame = -1;
            if (isMoving)
            {
                const int walkFrameCount = std::max(1, piece.walkAnimFrames);
                const float loopProgress =
                    std::fmod(walkAnimationElapsed, WalkAnimationLoopSeconds) /
                    WalkAnimationLoopSeconds;
                walkFrame = std::min(
                    static_cast<int>(loopProgress * static_cast<float>(walkFrameCount)),
                    walkFrameCount - 1);
            }
            else if (!usesState1Token && !piece.idleAnimPath.empty())
            {
                const int idleFrameCount = std::max(1, piece.idleAnimFrames);
                const float loopProgress =
                    std::fmod(animationTime, WalkAnimationLoopSeconds) /
                    WalkAnimationLoopSeconds;
                idleFrame = std::min(
                    static_cast<int>(loopProgress * static_cast<float>(idleFrameCount)),
                    idleFrameCount - 1);
            }
            if (attackAnimationProgress >= 0.0f && !piece.attackAnimPath.empty())
            {
                reactionPath = &piece.attackAnimPath;
                reactionFrames = std::max(1, piece.attackAnimFrames);
                reactionFrame = std::min(
                    static_cast<int>(attackAnimationProgress * static_cast<float>(reactionFrames)),
                    reactionFrames - 1);
            }
            else if (const auto animation = pieceDamagedAnimations.find(piece.id);
                     animation != pieceDamagedAnimations.end())
            {
                const float elapsed = std::max(0.0f, animationTime - animation->second.startTime);
                const float progress = std::min(elapsed / animation->second.duration, 1.0f);
                if (progress < 1.0f && !piece.damagedAnimPath.empty())
                {
                    reactionPath = &piece.damagedAnimPath;
                    reactionFrames = std::max(1, piece.damagedAnimFrames);
                    reactionFrame = std::min(
                        static_cast<int>(progress * static_cast<float>(reactionFrames)),
                        reactionFrames - 1);
                }
                else
                {
                    pieceDamagedAnimations.erase(piece.id);
                }
            }
            else if (!isMoving && !usesState1Token)
            {
                const auto animation = pieceFidgetAnimations.find(piece.id);
                if (EnableFidgetAnimations &&
                    animation != pieceFidgetAnimations.end() &&
                    animation->second.playing && !piece.fidgetAnimPath.empty())
                {
                    const float elapsed = std::max(0.0f, animationTime - animation->second.startTime);
                    const float progress = std::min(elapsed / FidgetAnimationDurationSeconds, 1.0f);
                    if (progress < 1.0f)
                    {
                        reactionPath = &piece.fidgetAnimPath;
                        reactionFrames = std::max(1, piece.fidgetAnimFrames);
                        reactionFrame = std::min(
                            static_cast<int>(progress * static_cast<float>(reactionFrames)),
                            reactionFrames - 1);
                    }
                }
            }
            if (!foregroundOnly)
            {
                // Plinth and contact shadow first, so the piece stands on the board
                // instead of reading as a cut-out laid over it.
                drawPieceBase(
                    window,
                    baseCenter,
                    pieceScale,
                    piece.owner,
                    pieceUnavailable,
                    static_cast<float>(piece.width),
                    static_cast<float>(piece.height),
                    pieceBaseArtworkFor(piece.owner, piece.width, piece.height),
                    rarityGemArtworkFor(piece.name));

                const float footprintWidth = std::max(1.0f, static_cast<float>(piece.width));
                const float footprintHeight = std::max(1.0f, static_cast<float>(piece.height));

                const bool pieceIsSelected = selectedPieceId && *selectedPieceId == piece.id;
                const bool pieceIsRequiredStoryActor =
                    requiredStoryActorId != 0 && requiredStoryActorId == piece.id;
                const bool pieceIsRequiredStoryTarget =
                    requiredStoryTargetId != 0 && requiredStoryTargetId == piece.id;
                const bool pieceIsRequiredStorySurvivor =
                    std::find(
                        requiredStorySurvivorIds.begin(),
                        requiredStorySurvivorIds.end(),
                        piece.id) != requiredStorySurvivorIds.end();
                if (pieceIsRequiredStorySurvivor)
                {
                    const float pulse = 0.5f + 0.5f * std::sin(animationTime * 3.8f);
                    drawPieceSelectionRing(
                        window,
                        baseCenter,
                        pieceScale * 1.18f,
                        pulse,
                        sf::Color(255, 214, 104),
                        footprintWidth,
                        footprintHeight);
                }
                if (pieceIsRequiredStoryActor)
                {
                    const float pulse = 0.5f + 0.5f * std::sin(animationTime * 4.6f);
                    drawPieceSelectionRing(
                        window,
                        baseCenter,
                        pieceScale * 1.14f,
                        pulse,
                        sf::Color(255, 214, 104),
                        footprintWidth,
                        footprintHeight);
                }
                else if (pieceIsRequiredStoryTarget)
                {
                    const float pulse = 0.5f + 0.5f * std::sin(animationTime * 4.2f);
                    drawPieceSelectionRing(
                        window,
                        baseCenter,
                        pieceScale * 1.10f,
                        pulse,
                        sf::Color(238, 116, 94),
                        footprintWidth,
                        footprintHeight);
                }
                else if (pieceIsSelected)
                {
                    const float pulse = 0.5f + 0.5f * std::sin(animationTime * 3.4f);
                    drawPieceSelectionRing(
                        window,
                        baseCenter,
                        pieceScale,
                        pulse,
                        BoardBrassBright,
                        footprintWidth,
                        footprintHeight);
                }
                else if (highlightedPiece && highlightedPiece->id == piece.id)
                {
                    drawPieceSelectionRing(
                        window,
                        baseCenter,
                        pieceScale,
                        0.35f,
                        withAlpha(BoardBrassBright, 170),
                        footprintWidth,
                        footprintHeight);
                }
            }

            bool drewPiece = drawPieceVisual(
                tokenPath,
                reactionPath ? *reactionPath : walkPath,
                usesState1Token ? "" : piece.idleAnimPath,
                pieceBasePath(piece),
                piece.owner == 2,
                reactionPath ? reactionFrames : piece.walkAnimFrames,
                piece.idleAnimFrames,
                anchor,
                pieceScale,
                pieceTint,
                reactionPath ? reactionFrame : walkFrame,
                reactionPath ? -1 : idleFrame,
                piece.width,
                piece.height);
            if (!drewPiece)
            {
                sf::Color cameoTint = pieceUnavailable
                    ? sf::Color(150, 146, 140)
                    : sf::Color::White;
                cameoTint.a = pieceTint.a;
                drawPieceCameo(anchor, pieceScale, piece.owner, piece.imagePath, cameoTint);
                drewPiece = true;
            }
            if (!foregroundOnly && attackImpactAnchor &&
                attackAnimationProgress >= 0.22f && attackAnimationProgress <= 0.78f)
            {
                const float flashProgress = (attackAnimationProgress - 0.22f) / 0.56f;
                const float flash = std::sin(flashProgress * Pi);
                const float radius = (10.0f + 11.0f * flash) * pieceScale;
                const auto alpha = static_cast<std::uint8_t>(std::clamp(210.0f * flash, 0.0f, 210.0f));
                sf::CircleShape ring(radius);
                ring.setPosition({attackImpactAnchor->x - radius, attackImpactAnchor->y - radius});
                ring.setFillColor(sf::Color::Transparent);
                ring.setOutlineThickness(std::max(2.0f, 3.0f * pieceScale));
                ring.setOutlineColor(sf::Color(255, 228, 126, alpha));
                window.draw(ring);

                const sf::Vector2f slashSize{
                    std::max(18.0f, radius * 1.45f),
                    std::max(2.0f, 4.0f * pieceScale)};
                sf::RectangleShape slashA(slashSize);
                slashA.setOrigin({slashSize.x * 0.5f, slashSize.y * 0.5f});
                slashA.setPosition(*attackImpactAnchor);
                slashA.setRotation(sf::degrees(45.0f));
                slashA.setFillColor(sf::Color(255, 246, 188, alpha));
                window.draw(slashA);

                sf::RectangleShape slashB(slashSize);
                slashB.setOrigin({slashSize.x * 0.5f, slashSize.y * 0.5f});
                slashB.setPosition(*attackImpactAnchor);
                slashB.setRotation(sf::degrees(-45.0f));
                slashB.setFillColor(sf::Color(255, 202, 102, alpha));
                window.draw(slashB);
            }
            if (!foregroundOnly && (!sceneSnapshot || showPreviewHealth))
            {
                queueHealth(healthBadgeCenter, pieceScale, piece, piece.health, pieceUnavailable);
            }

            if (!foregroundOnly && piece.originalOwner != 0)
            {
                // Held piece: keep the violet badge opposite the health badge.
                const float chipHeight = std::clamp(16.0f * pieceScale, 13.0f, 22.0f);
                const float chipWidth = std::clamp(31.0f * pieceScale, 25.0f, 44.0f);
                const float radius = std::clamp(8.0f * pieceScale, 7.0f, 11.0f);
                const sf::Vector2f center{
                    anchor.x + (piece.owner == 1 ? 1.0f : -1.0f) *
                        (chipWidth * 0.5f - radius * 0.2f),
                    anchor.y - chipHeight * 0.34f - radius * 0.32f};
                sf::CircleShape badge(radius, 18);
                badge.setOrigin({radius, radius});
                badge.setPosition(center);
                badge.setFillColor(sf::Color(58, 30, 78, 244));
                badge.setOutlineThickness(1.3f);
                badge.setOutlineColor(withAlpha(sf::Color(206, 162, 240), 240));
                window.draw(badge);
                sf::Text turns(
                    font,
                    piece.controlTurnsRemaining > 0
                        ? std::to_string(piece.controlTurnsRemaining)
                        : std::string("F"),
                    static_cast<unsigned int>(std::clamp(11.0f * pieceScale, 9.0f, 14.0f)));
                turns.setFillColor(BoardParchment);
                centerText(turns, center);
                drawCrispText(window, turns);
            }


        }
        };
        drawPieceLayer(false);
        if (sceneSnapshot || (drawStoryMode && !storyPopupPanels.empty()))
        {
            paintHealth();
            if (sceneSnapshot) return;
            const bool docked = drawStorySpeechBubble(storyPopupPanels[storyPopupPage],
                boardSnapshot.pieces, boardSnapshot.yourPlayer, true, healthBadges);
            drawStoryDialogueFooter(docked);
            return;
        }


        for (auto animation = pieceKilledAnimations.begin(); animation != pieceKilledAnimations.end();)
        {
            const float elapsed = std::max(0.0f, animationTime - animation->startTime);
            const float progress = std::min(elapsed / animation->duration, 1.0f);
            if (progress >= 1.0f)
            {
                animation = pieceKilledAnimations.erase(animation);
                continue;
            }

            const game_data::Piece& killedPiece = animation->piece;
            const BoardCellMetrics cell = drawnBoardCellMetrics(killedPiece.row, killedPiece.column);
            sf::Vector2f anchor = boardFootprintAnchor(
                killedPiece.row,
                killedPiece.column,
                killedPiece.width,
                killedPiece.height,
                boardSnapshot.yourPlayer);
            const sf::Vector2f baseCenter = boardFootprintCenter(
                killedPiece.row,
                killedPiece.column,
                killedPiece.width,
                killedPiece.height,
                boardSnapshot.yourPlayer);
            const sf::Vector2f healthBadgeCenter = boardFootprintHealthBadgeCenter(
                killedPiece.row,
                killedPiece.column,
                killedPiece.width,
                killedPiece.height,
                boardSnapshot.yourPlayer,
                killedPiece.owner);
            const int killedFrameCount = std::max(1, killedPiece.killedAnimFrames);
            const int killedFrame = std::min(
                static_cast<int>(progress * static_cast<float>(killedFrameCount)),
                killedFrameCount - 1);
            sf::Color tint = sf::Color::White;
            tint.a = static_cast<std::uint8_t>(std::clamp(255.0f * (1.0f - progress * 0.35f), 0.0f, 255.0f));
            // The plinth fades out with the piece standing on it.
            drawPieceBase(
                window,
                baseCenter,
                cell.depthScale * (1.0f - progress * 0.2f),
                killedPiece.owner,
                true,
                static_cast<float>(killedPiece.width),
                static_cast<float>(killedPiece.height),
                pieceBaseArtworkFor(killedPiece.owner, killedPiece.width, killedPiece.height),
                rarityGemArtworkFor(killedPiece.name));
            const bool drewKilledPiece = drawPieceVisual(
                pieceTokenPath(killedPiece),
                killedPiece.killedAnimPath,
                "",
                pieceBasePath(killedPiece),
                killedPiece.owner == 2,
                killedPiece.killedAnimFrames,
                1,
                anchor,
                cell.depthScale,
                tint,
                killedFrame,
                -1,
                killedPiece.width,
                killedPiece.height);
            if (!drewKilledPiece)
            {
                if (sf::Texture* art = cardArtTexture(killedPiece.imagePath))
                {
                    drawContainSprite(window, *art, pieceTargetRect(
                        anchor, cell.depthScale, false, killedPiece.width, killedPiece.height), tint);
                }
            }
            queueHealth(healthBadgeCenter, cell.depthScale * (1.0f - progress * 0.2f), killedPiece, 0, true);
            ++animation;
        }

        // An enemy piece that just dematerialized blinks in place for a few
        // seconds, then is not drawn at all — wherever it moves stays secret.
        for (auto ghost = dematerializeGhosts.begin(); ghost != dematerializeGhosts.end();)
        {
            const float elapsed = animationTime - ghost->startTime;
            if (elapsed >= DematerializeBlinkSeconds)
            {
                ghost = dematerializeGhosts.erase(ghost);
                continue;
            }
            const bool blinkOn =
                std::fmod(elapsed, DematerializeBlinkPeriodSeconds) <
                DematerializeBlinkPeriodSeconds * 0.6f;
            if (blinkOn)
            {
                const game_data::Piece& ghostPiece = ghost->piece;
                const BoardCellMetrics cell = drawnBoardCellMetrics(ghostPiece.row, ghostPiece.column);
                sf::Vector2f anchor = boardFootprintAnchor(
                    ghostPiece.row,
                    ghostPiece.column,
                    ghostPiece.width,
                    ghostPiece.height,
                    boardSnapshot.yourPlayer);
                const float scale = cell.depthScale;
                const auto alpha = static_cast<std::uint8_t>(
                    std::clamp(220.0f * (1.0f - elapsed / DematerializeBlinkSeconds), 0.0f, 220.0f));
                const sf::Color tint(255, 255, 255, alpha);
                bool drewGhost = drawPieceVisual(
                    pieceTokenPath(ghostPiece),
                    pieceWalkAnimPath(ghostPiece),
                    "",
                    pieceBasePath(ghostPiece),
                    ghostPiece.owner == 2,
                    ghostPiece.walkAnimFrames,
                    1,
                    anchor,
                    scale,
                    tint,
                    -1,
                    -1,
                    ghostPiece.width,
                    ghostPiece.height);
                if (!drewGhost)
                {
                    drawPieceCameo(anchor, scale, ghostPiece.owner, ghostPiece.imagePath, tint);
                }
            }
            ++ghost;
        }

        // Several cards can enchant a square and the unit on it. Group their
        // badges at the current location of the target, including after a move.
        struct SquareEffects
        {
            const game_data::Enchantment* firstHex = nullptr;
            unsigned hexes = 0;
            unsigned traces = 0;
            unsigned traceSlot = 0;
            bool husk = false;
            bool blight = false;
        };
        std::array<SquareEffects, game_data::BoardSquares> effects{};
        std::string hoveredHexes;
        for (const auto& enchantment : boardSnapshot.enchantments)
        {
            const auto target = static_cast<game_data::EnchantmentTarget>(enchantment.target);
            if (target == game_data::EnchantmentTarget::Player) continue;
            int row = enchantment.targetRow, column = enchantment.targetColumn;
            const bool onPiece = target == game_data::EnchantmentTarget::Piece;
            if (onPiece)
            {
                const auto* unit = pieceByIdInSnapshot(boardSnapshot, enchantment.targetPieceId);
                if (!unit) continue;
                row = unit->row;
                column = unit->column;
            }
            if (!game_data::inBounds(row, column)) continue;
            auto& cellEffects = effects[game_data::squareIndex(row, column)];
            if (!cellEffects.firstHex) cellEffects.firstHex = &enchantment;
            ++cellEffects.hexes;
            if (!gameDragActive && pointInConvex(currentPointer, drawnBoardCellMetrics(row, column).corners))
            {
                if (!hoveredHexes.empty()) hoveredHexes += "  |  ";
                hoveredHexes += onPiece ? "Unit: " : "Square: ";
                hoveredHexes += enchantment.title + " +" + std::to_string(enchantment.power) +
                    " " + enchantment.effect;
            }
        }
        for (const auto& marker : boardSnapshot.boardMarkers)
            if (game_data::inBounds(marker.row, marker.column))
                ++effects[game_data::squareIndex(marker.row, marker.column)].traces;
        for (const auto& trap : boardSnapshot.traps)
            if (trap.owner == me && game_data::inBounds(trap.row, trap.column))
                effects[game_data::squareIndex(trap.row, trap.column)].blight = true;

        // In a shared square the upper corners hold Hexes and Traces. Keep
        // the lower corners clear for health, a Blight or a pending Husk.
        std::vector<sf::FloatRect> occupiedLabels;
        enum class MarkerCorner { TopLeft, TopRight, BottomRight, BottomLeft };
        const auto cornerTag = [&](const BoardCellMetrics& cell, MarkerCorner at,
                                   const std::string& name, sf::Color edge,
                                   sf::Texture* icon = nullptr, const std::string& path = "") {
            const bool right = at == MarkerCorner::TopRight || at == MarkerCorner::BottomRight;
            const bool bottom = at == MarkerCorner::BottomLeft || at == MarkerCorner::BottomRight;
            // The Trace corner keeps the seed placeholder when an image is missing.
            const bool seed = at == MarkerCorner::TopRight && !icon;
            const float height = std::clamp(cell.height - 23.0f, 13.0f, 18.0f);
            const float half = (cell.corners[1].x - cell.corners[0].x) * 0.5f;
            const float iconWidth = icon ? height : seed ? 9.0f : 0.0f;
            const float maxWidth = half - 5.0f;
            sf::Text tag(font, elideToWidth(font, name, 11, maxWidth - iconWidth + 3.0f), 11);
            const float ink = tag.getLocalBounds().size.x;
            const float width = name.empty() ? height :
                std::clamp(iconWidth + ink + 8.0f, height, maxWidth);
            const auto corner = cell.corners[static_cast<std::size_t>(at)];
            const sf::Vector2f pos = corner + sf::Vector2f{
                right ? -width - 3.0f : 3.0f, bottom ? -height - 2.5f : 2.5f};
            occupiedLabels.push_back({pos, {width, height}});
            drawCutPlate(pos, {width, height}, 3.0f, BoardPlate, edge, 1.0f);
            if (icon)
            {
                const auto art = visibleFrameBounds(path, *icon, 1);
                drawTextureRectContain(window, *icon, art,
                    {pos + sf::Vector2f{1.0f, 1.0f}, {height - 2.0f, height - 2.0f}});
            }
            else if (seed)
            {
                sf::CircleShape dot(2.5f);
                dot.setPosition(pos + sf::Vector2f{3.0f, height * 0.5f - 2.5f});
                dot.setFillColor(sf::Color(255, 224, 119));
                dot.setOutlineThickness(1.5f);
                dot.setOutlineColor(sf::Color(39, 105, 80));
                window.draw(dot);
            }
            if (name.empty()) return;
            const float space = width - iconWidth - 3.0f;
            tag.setFillColor(edge);
            if (ink > space) tag.setScale({space / ink, 1.0f});
            centerText(tag, pos + sf::Vector2f{(iconWidth + width) * 0.5f, height * 0.5f});
            drawCrispText(window, tag);
        };

        // Keep each marker's label inside its own square, even at the far edge.
        const auto markerLabel = [&](const BoardCellMetrics& cell, const std::string& label,
                                     float offset, bool above, sf::Color color) {
            const float width = cell.corners[1].x - cell.corners[0].x - 8.0f;
            sf::Text text(font, elideToWidth(font, label, 11, width), 11);
            text.setFillColor(color);
            text.setOutlineColor(sf::Color(8, 14, 15, 234));
            text.setOutlineThickness(1.0f);
            const float room = std::max(0.0f, (width - text.getLocalBounds().size.x) * 0.5f);
            centerText(text, {cell.center.x + std::clamp(offset, -room, room),
                              cell.center.y + (above ? -1.0f : 1.0f) * (cell.height * 0.5f - 8.0f)});
            drawCrispText(window, text);
        };

        // Chrysalis is a passive: a visible marker, never a draggable unit or button.
        for (const game_data::PendingHusk& husk : boardSnapshot.husks)
        {
            if (!game_data::inBounds(husk.row, husk.column)) continue;
            const BoardCellMetrics cell = drawnBoardCellMetrics(husk.row, husk.column);
            auto& notes = effects[game_data::squareIndex(husk.row, husk.column)];
            notes.husk = true;
            if (notes.hexes || notes.traces || notes.blight)
            {
                cornerTag(cell, MarkerCorner::BottomRight, "Husk", sf::Color(229, 231, 177));
                continue;
            }
            const sf::Vector2f center = boardFootprintCenter(
                husk.row, husk.column, husk.card.width, husk.card.height, boardSnapshot.yourPlayer);
            const float radius = std::min(14.0f, (cell.height - 18.0f) * 0.5f);
            sf::CircleShape shell(radius);
            shell.setOrigin({radius, radius});
            shell.setScale({0.75f, 1.0f});
            shell.setPosition({center.x, center.y - 7.0f});
            shell.setFillColor(sf::Color(99, 111, 56, 235));
            shell.setOutlineThickness(2.0f);
            shell.setOutlineColor(husk.owner == boardSnapshot.yourPlayer
                ? sf::Color(133, 202, 235) : sf::Color(235, 133, 133));
            window.draw(shell);
            drawCenteredText(window, font, "Husk", 11,
                             {center.x, center.y + cell.height * 0.5f - 8.0f}, sf::Color(229, 231, 177));
        }

        // A Blight is a noninteractive, owner-visible board marker.
        for (const game_data::Trap& trap : boardSnapshot.traps)
        {
            if (trap.owner != boardSnapshot.yourPlayer || !game_data::inBounds(trap.row, trap.column)) continue;
            const BoardCellMetrics cell = drawnBoardCellMetrics(trap.row, trap.column);
            const auto& notes = effects[game_data::squareIndex(trap.row, trap.column)];
            const auto* unit = game_data::findPieceAt(boardSnapshot.pieces, trap.row, trap.column);
            if (notes.hexes || notes.husk || unit)
            {
                cornerTag(cell, unit && unit->owner == 1 ? MarkerCorner::BottomRight : MarkerCorner::BottomLeft,
                    game_data::trapObjectName(trap.effect), sf::Color(239, 188, 242));
                continue;
            }
            sf::CircleShape mark(8.0f, 4);
            mark.setOrigin({8.0f, 8.0f});
            mark.setPosition({cell.center.x - 16.0f, cell.center.y - 7.0f});
            mark.setFillColor(sf::Color(108, 46, 112, 235));
            mark.setOutlineThickness(2.0f);
            mark.setOutlineColor(sf::Color(232, 160, 235));
            window.draw(mark);
            markerLabel(cell, game_data::trapObjectName(trap.effect), -16.0f, false, sf::Color(239, 188, 242));
        }

        // Reserve the same side for public Traces whether or not a private
        // Blight exists. Several Traces can occupy one square. Stack two tags
        // within that square and provide the names in the ribbon on hover.
        std::string hoveredTraces;
        for (const game_data::BoardMarker& marker : boardSnapshot.boardMarkers)
        {
            if (!game_data::inBounds(marker.row, marker.column)) continue;
            const BoardCellMetrics cell = drawnBoardCellMetrics(marker.row, marker.column);
            const auto square = game_data::squareIndex(marker.row, marker.column);
            auto& notes = effects[square];
            const unsigned slot = notes.traceSlot++;
            const sf::Color ownerEdge = marker.owner == me
                ? sf::Color(157, 222, 250) : sf::Color(255, 183, 164);
            if (!gameDragActive && pointInConvex(currentPointer, cell.corners))
            {
                if (!hoveredTraces.empty()) hoveredTraces += "  |  ";
                hoveredTraces += (marker.owner == me ? "Your " : "Enemy ") + marker.definition.name;
            }
            if (notes.husk || game_data::findPieceAt(boardSnapshot.pieces, marker.row, marker.column) ||
                (notes.hexes && notes.traces == 1))
            {
                if (slot) continue;
                sf::Texture* icon = marker.definition.imagePath.empty()
                    ? nullptr : textures.load(marker.definition.imagePath);
                const std::string label = notes.traces == 1
                    ? (icon ? "" : marker.definition.name)
                    : (icon ? "+" + std::to_string(notes.traces - 1) : "T" + std::to_string(notes.traces));
                cornerTag(cell, MarkerCorner::TopRight, label, ownerEdge, icon, marker.definition.imagePath);
                continue;
            }
            if (notes.traces > 1)
            {
                if (slot > 1) continue;
                const bool more = slot == 1 && notes.traces > 2;
                const float width = (cell.corners[1].x - cell.corners[0].x) * 0.5f - 4.0f;
                const float height = std::min(17.0f, (cell.height - 8.0f) * 0.5f);
                const sf::Vector2f center = cell.center + sf::Vector2f{
                    width * 0.5f + 1.0f, (height + 3.0f) * (slot ? 0.5f : -0.5f)};
                const std::string label = more ? "+" + std::to_string(notes.traces - 1)
                                               : marker.definition.name;
                drawCutPlate(center - sf::Vector2f{width, height} * 0.5f, {width, height},
                             3.0f, BoardPlate, more ? BoardBrass : ownerEdge, 1.0f);
                sf::Text tag(font, elideToWidth(font, label, 11, width + 6.0f), 11);
                tag.setFillColor(more ? BoardParchment : ownerEdge);
                if (tag.getLocalBounds().size.x > width - 3.0f)
                    tag.setScale({(width - 3.0f) / tag.getLocalBounds().size.x, 1.0f});
                centerText(tag, center);
                drawCrispText(window, tag);
                continue;
            }
            const sf::Vector2f center = cell.center + sf::Vector2f{14.0f, 6.0f};
            sf::Texture* markerArt = marker.definition.imagePath.empty()
                ? nullptr : textures.load(marker.definition.imagePath);
            const float markerRadius = markerArt ? std::min(16.0f, (cell.height - 17.0f) * 0.5f) : 9.0f;
            sf::CircleShape petals(markerRadius, 8);
            petals.setOrigin({markerRadius, markerRadius});
            petals.setPosition(center);
            petals.setFillColor(markerArt ? sf::Color(14, 27, 24, 235) : sf::Color(39, 105, 80, 245));
            petals.setOutlineThickness(2.0f);
            petals.setOutlineColor(ownerEdge);
            window.draw(petals);
            if (markerArt)
            {
                const auto art = visibleFrameBounds(marker.definition.imagePath, *markerArt, 1);
                const sf::Vector2f radius{markerRadius, markerRadius};
                drawTextureRectContain(window, *markerArt, art, {center - radius, radius * 2.0f});
            }
            else
            {
                sf::CircleShape seed(3.0f);
                seed.setOrigin({3.0f, 3.0f});
                seed.setPosition(center);
                seed.setFillColor(sf::Color(255, 224, 119));
                window.draw(seed);
            }
            markerLabel(cell, marker.definition.name, 14.0f, true, sf::Color(212, 255, 197));
        }

        for (int square = 0; square < game_data::BoardSquares; ++square)
        {
            const auto& notes = effects[square];
            if (!notes.firstHex) continue;
            const int row = square / game_data::BoardSize;
            const int column = square % game_data::BoardSize;
            const auto cell = drawnBoardCellMetrics(row, column);
            const auto& path = notes.firstHex->imagePath;
            sf::Texture* icon = notes.hexes == 1 && !path.empty() ? cardArtTexture(path) : nullptr;
            const std::string label = notes.hexes > 1 ? "x" + std::to_string(notes.hexes) : "E";
            const sf::Color edge(223, 164, 255);
            if (notes.traces || notes.husk || notes.blight ||
                game_data::findPieceAt(boardSnapshot.pieces, row, column))
            {
                cornerTag(cell, MarkerCorner::TopLeft, icon ? "" : label, edge, icon, path);
                continue;
            }
            // A square-only enchantment belongs inside that square, even
            // on the shallow far rank and along the top edge of the board.
            const sf::Vector2f radius{11.0f, 11.0f};
            const sf::Vector2f center = cell.center;
            sf::CircleShape badge(radius.x);
            badge.setPosition(center - radius);
            badge.setFillColor(sf::Color(94, 47, 128, 230));
            badge.setOutlineThickness(2.0f);
            badge.setOutlineColor(edge);
            window.draw(badge);
            occupiedLabels.push_back({center - radius, radius * 2.0f});
            if (icon)
                drawContainSprite(window, *icon, {center - sf::Vector2f{8.0f, 8.0f}, {16.0f, 16.0f}});
            else
                drawCenteredText(window, font, label, 12, center, sf::Color::White);
        }

        // Compact game readout. Player ownership is always laid out from left
        // to right so both players' state is easy to compare at a glance.
        const game_data::PlayerSnapshot& mine = boardSnapshot.players[static_cast<std::size_t>(me - 1)];
        const game_data::PlayerSnapshot& playerOne = boardSnapshot.players[0];
        const game_data::PlayerSnapshot& playerTwo = boardSnapshot.players[1];
        const int activePlayer = std::clamp(boardSnapshot.activePlayer, 1, 2);
        const bool mirewatchStory =
            drawStoryMode && storyCampaign == StoryCampaign::Mirewatch;
        const bool seelieStory =
            drawStoryMode && storyCampaign == StoryCampaign::Seelie;
        const std::string activePlayerName = drawStoryMode
            ? (activePlayer == 1
                ? (mirewatchStory
                    ? "Mirewatch Resistance"
                    : seelieStory ? "Seelie Court" : "Blackthorn Company")
                : (mirewatchStory
                    ? "Blackthorn Company"
                    : seelieStory ? "Hostile Force" : "Mirewatch Resistance"))
            : (sandboxMode
            ? "Player " + std::to_string(activePlayer)
            : (activePlayer == me ? loggedInUsername : "Opponent"));

        auto timerText = [](std::int64_t milliseconds) {
            const std::int64_t totalSeconds =
                (std::max<std::int64_t>(0, milliseconds) + 999) / 1000;
            const auto twoDigits = [](std::int64_t value) {
                return (value < 10 ? "0" : "") + std::to_string(value);
            };
            const std::int64_t days = totalSeconds / (24 * 60 * 60);
            const std::int64_t hours = (totalSeconds / (60 * 60)) % 24;
            const std::int64_t minutes = totalSeconds / 60;
            const std::int64_t seconds = totalSeconds % 60;
            if (days > 0)
            {
                return std::to_string(days) + "d " + twoDigits(hours) + ":" +
                    twoDigits(minutes % 60) + ":" + twoDigits(seconds);
            }
            if (hours > 0)
            {
                return std::to_string(hours) + ":" + twoDigits(minutes % 60) +
                    ":" + twoDigits(seconds);
            }
            return std::to_string(minutes) + ":" +
                twoDigits(seconds);
        };
        // Display-only interpolation between authoritative server snapshots.
        // Turn transitions, clock deductions, and timeout wins remain entirely
        // server-side; no locally projected value is sent back with an action.
        const std::int64_t snapshotAgeMs = gameSnapshotReceivedAt ==
                std::chrono::steady_clock::time_point{}
            ? 0
            : std::chrono::duration_cast<std::chrono::milliseconds>(
                  matchClockNow() - gameSnapshotReceivedAt).count();
        const auto liveTimer = [&](std::int64_t remainingMs, bool ticking) {
            return std::max<std::int64_t>(
                0,
                remainingMs - (ticking && !drawStoryMode ? snapshotAgeMs : 0));
        };
        // ---- Owner banners ---------------------------------------------------
        // The side gutters are deliberately compact. Put the identity and player
        // clock on the first row, then give Resources, Lands, and enchantments
        // separate columns below it so the long Resources caption cannot run into
        // another readout.
        const auto playerDisplayName = [&](int playerNumber) {
            if (drawStoryMode)
            {
                return playerNumber == 1
                    ? (mirewatchStory
                        ? std::string("Mirewatch")
                        : seelieStory ? std::string("Seelie") : std::string("Blackthorn"))
                    : (mirewatchStory
                        ? std::string("Blackthorn")
                        : seelieStory ? std::string("Hostiles") : std::string("Mirewatch"));
            }
            if (sandboxMode)
            {
                return "Player " + std::to_string(playerNumber);
            }
            return playerNumber == me ? loggedInUsername : std::string("Opponent");
        };

        // A labelled figure: a high-contrast caption over a large live number.
        // These are the only always-visible economy/progress readouts in the
        // compact 800x600 story layout, so keep them readable at native size.
        const bool compactGameHud = usesCompactGameHud(window);
        const auto drawBannerFigure = [&](sf::Vector2f center,
                                          const std::string& caption,
                                          const std::string& value,
                                          sf::Color valueColor) {
            sf::Text captionText(font, caption, 10);
            captionText.setFillColor(BoardParchment);
            centerText(captionText, {center.x, center.y - (compactGameHud ? 7.0f : 10.0f)});
            drawCrispText(window, captionText);

            sf::Text valueText(font, value, compactGameHud ? 15 : 18);
            valueText.setStyle(sf::Text::Bold);
            valueText.setFillColor(valueColor);
            valueText.setOutlineThickness(0.8f);
            valueText.setOutlineColor(sf::Color(0, 0, 0, 170));
            centerText(valueText, {center.x, center.y + (compactGameHud ? 7.0f : 9.0f)});
            drawCrispText(window, valueText);
        };

        const auto authoritativeStoryEnemyProgress = [&](const StoryMission& mission) {
            if (!storyEngine)
            {
                return StoryEnemyProgress{};
            }
            return storyDefeatAllEnemiesProgress(
                mission, storyRolePieceIds, storyEngine->boardPieces());
        };
        bool storyEconomyIntroduced = !drawStoryMode;
        if (drawStoryMode && storyMissionIndex >= 0 &&
            storyMissionIndex < static_cast<int>(storyMissions(storyCampaign).size()))
        {
            const auto& campaignMissions = storyMissions(storyCampaign);
            const StoryMission& currentMission =
                campaignMissions[static_cast<std::size_t>(storyMissionIndex)];
            storyEconomyIntroduced = currentMission.script.empty();
            for (int index = 0; index <= storyMissionIndex && !storyEconomyIntroduced; ++index)
            {
                const StoryMission& lesson = campaignMissions[static_cast<std::size_t>(index)];
                storyEconomyIntroduced = std::any_of(
                    lesson.masteryRules.begin(), lesson.masteryRules.end(),
                    [](std::string_view rule) {
                        return rule.find("resource") != std::string::npos ||
                            rule.find("control") != std::string::npos ||
                            rule.find("deployment-cost") != std::string::npos ||
                            rule.find("draw-cost") != std::string::npos;
                    });
            }
        }
        const auto drawPlayerBanner = [&](int playerNumber,
                                          const game_data::PlayerSnapshot& player) {
            const float x = gamePlayerBannerX(window, playerNumber);
            const float bannerHeight = gamePlayerBannerHeight(window);
            const bool isActive = playerNumber == activePlayer &&
                phase != game_data::Phase::GameOver;
            const sf::Color accent = ownerColor(playerNumber);

            const bool enchantmentTarget = draggedHandCard &&
                draggedHandCard->type == "Enchantment" && draggedHandCard->target == "player";
            const bool hoveredForEnchantment = enchantmentTarget &&
                playerReadoutAtPixel(gameDragCurrentPos) == std::optional<int>(playerNumber);

            if (isActive)
            {
                // The side to move gets an outer bloom rather than a colour swap,
                // so turn ownership is obvious without recolouring the type.
                drawCutPlate(
                    {x - 3.0f, GameTopBarY - 3.0f},
                    {GamePlayerBannerWidth + 6.0f, bannerHeight + 6.0f},
                    11.0f,
                    withAlpha(accent, 40),
                    withAlpha(accent, 150),
                    1.4f);
            }
            drawBeveledPlate(
                window,
                {x, GameTopBarY},
                {GamePlayerBannerWidth, bannerHeight},
                withAlpha(ownerColorDeep(playerNumber), 236),
                hoveredForEnchantment ? sf::Color(223, 164, 255)
                                      : (isActive ? BoardBrassBright : BoardBrass),
                isActive,
                9.0f);
            if (enchantmentTarget)
            {
                drawCutPlate(
                    {x + 3.0f, GameTopBarY + 3.0f},
                    {GamePlayerBannerWidth - 6.0f, bannerHeight - 6.0f},
                    7.0f,
                    withAlpha(BoardArcane, hoveredForEnchantment ? 96 : 44),
                    withAlpha(sf::Color(223, 164, 255), hoveredForEnchantment ? 235 : 150),
                    hoveredForEnchantment ? 1.8f : 1.0f);
            }

            const int enchantmentCount = static_cast<int>(std::count_if(
                boardSnapshot.enchantments.begin(),
                boardSnapshot.enchantments.end(),
                [&](const game_data::Enchantment& enchantment) {
                    return enchantment.target ==
                            static_cast<std::uint8_t>(game_data::EnchantmentTarget::Player) &&
                        enchantment.targetPlayer == playerNumber;
                }));

            // Resources are unbounded only in the free sandbox. Story missions use
            // the ordinary economy and control rules, so those values must stay
            // visible whenever a lesson or open objective asks the player to use them.
            const std::string resources =
                sandboxMode && !drawStoryMode ? std::string("Free") : std::to_string(player.resources);
            const std::string control = std::to_string(player.controlledSquares);
            const std::string storyUnits = std::to_string(std::count_if(
                boardSnapshot.pieces.begin(), boardSnapshot.pieces.end(),
                [&](const game_data::Piece& piece) { return piece.owner == playerNumber; }));

            {
                const int figureCount = drawStoryMode
                    ? (storyEconomyIntroduced ? 3 : 1)
                    : (enchantmentCount > 0 ? 3 : 2);
                // The Resources caption needs more room than Units or Hex.
                constexpr std::array<float, 3> threeColumns{39.0f, 101.0f, 151.0f};
                const float figureY = GameTopBarY + (compactGameHud ? 36.0f : 66.0f);
                std::size_t slot = 0;
                const auto nextFigureCenter = [&]() {
                    const float center = figureCount == 3 ? threeColumns[slot]
                        : figureCount == 2 ? (slot == 0 ? 52.0f : 130.0f)
                                           : GamePlayerBannerWidth * 0.5f;
                    ++slot;
                    return sf::Vector2f{x + center, figureY};
                };
                if (drawStoryMode)
                {
                    if (storyEconomyIntroduced)
                    {
                        drawBannerFigure(
                            nextFigureCenter(), "RESOURCES", resources, BoardBrassBright);
                        drawBannerFigure(
                            nextFigureCenter(), "CONTROL", control,
                            withAlpha(ownerColorBright(playerNumber), 255));
                    }
                    drawBannerFigure(
                        nextFigureCenter(), "UNITS", storyUnits,
                        withAlpha(ownerColorBright(playerNumber), 255));
                }
                else
                {
                    drawBannerFigure(nextFigureCenter(), "RESOURCES", resources, BoardBrassBright);
                    drawBannerFigure(
                        nextFigureCenter(), "CONTROL", control,
                        withAlpha(ownerColorBright(playerNumber), 255));
                    if (enchantmentCount > 0)
                    {
                        drawBannerFigure(
                            nextFigureCenter(), "HEX", std::to_string(enchantmentCount),
                            sf::Color(206, 162, 240));
                    }
                }
            }

            const std::int64_t clockMs = liveTimer(
                player.clockRemainingMs,
                phase == game_data::Phase::Playing && playerNumber == boardSnapshot.activePlayer);
            const bool clockPaused = drawStoryMode && storyClockPausedForReading &&
                playerNumber == boardSnapshot.activePlayer;
            sf::Text clockText(font, clockPaused ? std::string("PAUSED") : timerText(clockMs), 13);
            const float clockWidth = clockText.getLocalBounds().size.x;
            const float nameInset = compactGameHud ? 10.0f : 16.0f;
            const float textLeft = x + nameInset;
            const float textWidth = GamePlayerBannerWidth - 2.0f * nameInset -
                (compactGameHud && boardSnapshot.timersEnabled ? clockWidth + 8.0f : 0.0f);
            std::string displayName = playerDisplayName(playerNumber);
            if (drawStoryMode && playerNumber == me)
            {
                displayName += " (YOU)";
            }
            sf::Text nameText(
                font,
                elideToWidth(font, displayName, compactGameHud ? 13 : 14, textWidth),
                compactGameHud ? 13 : 14);
            nameText.setFillColor(isActive ? BoardParchment : withAlpha(BoardParchmentMuted, 226));
            nameText.setPosition({textLeft, GameTopBarY + (compactGameHud ? 5.0f : 10.0f)});
            drawCrispText(window, nameText);

            if (boardSnapshot.timersEnabled)
            {
                clockText.setFillColor(!clockPaused && clockMs <= 30'000
                    ? sf::Color(233, 128, 106)
                    : withAlpha(BoardParchmentMuted, 232));
                clockText.setPosition(compactGameHud
                    ? sf::Vector2f{x + GamePlayerBannerWidth - nameInset - clockWidth, GameTopBarY + 5.0f}
                    : sf::Vector2f{textLeft, GameTopBarY + 32.0f});
                drawCrispText(window, clockText);
            }
        };

        drawPlayerBanner(1, playerOne);
        drawPlayerBanner(2, playerTwo);
        paintHealth();

        for (auto effect = floatingNumberEffects.begin(); effect != floatingNumberEffects.end();)
        {
            const float elapsed = animationTime - effect->startTime;
            const float progress = std::clamp(elapsed / effect->duration, 0.0f, 1.0f);
            if (progress >= 1.0f)
            {
                effect = floatingNumberEffects.erase(effect);
                continue;
            }

            // Position in the current layout, even when resized mid-animation.
            // The wide HUD has a turn plaque immediately below the banner.
            const bool gain = effect->value > 0;
            const bool resource = effect->player != 0;
            sf::Vector2f center;
            if (resource)
            {
                const float x = gamePlayerBannerX(window, effect->player);
                if (compactGameHud)
                {
                    const float inset = gain ? 30.0f : 80.0f;
                    center = {x + (effect->player == 1 ? inset : GamePlayerBannerWidth - inset),
                              BoardOriginY - 9.0f - 11.0f * progress};
                }
                else
                {
                    center = {x + (gain ? 107.0f : 151.0f), GameTopBarY + 41.0f - 4.0f * progress};
                }
            }
            else
            {
                center = boardFootprintAnchor(effect->row, effect->column, 1, 1, boardSnapshot.yourPlayer);
                center.y -= 14.0f + 22.0f * progress;
            }
            sf::Text amount(font, (gain ? "+" : "") + std::to_string(effect->value), resource ? 15 : 18);
            const auto alpha = static_cast<std::uint8_t>(255.0f * (1.0f - progress));
            amount.setFillColor(gain ? sf::Color(146, 232, 166, alpha) : sf::Color(255, 136, 112, alpha));
            amount.setOutlineColor(sf::Color(10, 14, 16, alpha));
            amount.setOutlineThickness(1.4f);
            const float width = amount.getLocalBounds().size.x;
            if (width > 40.0f) amount.setScale({40.0f / width, 1.0f});
            if (!resource)
            {
                // Leave room for a second effect (for instance, damage and
                // healing on the same square) as well as occupied ranks.
                const sf::Vector2f size = amount.getGlobalBounds().size + sf::Vector2f{4.0f, 4.0f};
                for (const sf::Vector2f offset : {sf::Vector2f{}, {0.0f, -size.y}, {size.x, 0.0f},
                                                 {-size.x, 0.0f}, {0.0f, size.y},
                                                 {size.x, -size.y}, {-size.x, -size.y}})
                {
                    const sf::Vector2f candidate = center + offset;
                    const sf::FloatRect bounds(candidate - size * 0.5f, size);
                    if (bounds.position.y > BoardArtTop && bounds.position.y + size.y < GameBottomBarY &&
                        std::none_of(occupiedLabels.begin(), occupiedLabels.end(), [&](const sf::FloatRect& prior) {
                            return bounds.findIntersection(prior).has_value();
                        }) &&
                        std::none_of(healthBadges.begin(), healthBadges.end(), [&](const HealthBadge& badge) {
                            return std::abs(candidate.y - badge.center.y) < size.y * 0.5f + 12.0f &&
                                std::abs(candidate.x - badge.center.x) < size.x * 0.5f + 12.0f;
                        }))
                    {
                        center = candidate;
                        break;
                    }
                }
                occupiedLabels.emplace_back(center - size * 0.5f, size);
            }
            centerText(amount, center);
            drawCrispText(window, amount);
            ++effect;
        }

        // ---- Active turn readout ---------------------------------------------
        {
            const bool myTurn = sandboxMode || activePlayer == me;
            std::string storyTurnLabel = myTurn ? "YOUR TUTORIAL TURN" : "WATCH OPPONENT";
            if (drawStoryMode && myTurn && phase == game_data::Phase::Playing &&
                storyMissionIndex >= 0 &&
                storyMissionIndex < static_cast<int>(storyMissions(storyCampaign).size()))
            {
                const StoryMission& mission =
                    storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
                if (mission.script.empty())
                {
                    storyTurnLabel = "YOUR TURN";
                }
                const bool automaticPlayerPass =
                    storyMissionStep >= 0 &&
                    storyMissionStep < static_cast<int>(mission.script.size()) &&
                    mission.script[static_cast<std::size_t>(storyMissionStep)].owner == me &&
                    storyScriptActionAutoResolves(
                        mission,
                        mission.script[static_cast<std::size_t>(storyMissionStep)]);
                if (automaticPlayerPass)
                {
                    storyTurnLabel = "AUTO-RESOLVING PASS";
                }
                else if (!mission.autoResolvePlayerEndTurns)
                {
                    int totalPlayerTurns = 0;
                    int currentPlayerTurn = 0;
                    int previousOwner = 0;
                    for (int i = 0; i < static_cast<int>(mission.script.size()); ++i)
                    {
                        const int owner = mission.script[static_cast<std::size_t>(i)].owner;
                        if (owner == me && previousOwner != me)
                        {
                            ++totalPlayerTurns;
                            if (i <= storyMissionStep)
                            {
                                currentPlayerTurn = totalPlayerTurns;
                            }
                        }
                        previousOwner = owner;
                    }
                    if (totalPlayerTurns > 1 && currentPlayerTurn > 0)
                    {
                        storyTurnLabel = "YOUR TURN " + std::to_string(currentPlayerTurn) +
                            " OF " + std::to_string(totalPlayerTurns);
                    }
                }
            }
            const std::string turnLabel = storyResultAction || phase == game_data::Phase::GameOver
                ? std::string("MATCH OVER")
                : (phase == game_data::Phase::HeroPlacement
                    ? std::string("DEPLOY YOUR HEROES")
                    : (drawStoryMode ? storyTurnLabel
                                 : (myTurn ? std::string("YOUR TURN")
                                           : std::string("OPPONENT'S TURN"))));
            const int turnPlayer = activePlayer == 2 ? 2 : 1;
            const float turnX = compactGameHud
                ? BoardCenterX - GameTurnPlaqueWidth * 0.5f
                : gamePlayerBannerX(window, turnPlayer);
            const float turnY = compactGameHud ? GameTopBarY : GameTurnPlaqueY;
            const sf::Color accent = storyResultAction || phase == game_data::Phase::GameOver
                ? BoardBrass
                : ownerColor(turnPlayer);

            drawBeveledPlate(
                window,
                {turnX, turnY},
                {GameTurnPlaqueWidth, compactGameHud ? GameCompactTurnPlaqueHeight : GameTurnPlaqueHeight},
                withAlpha(BoardPlate, 238),
                accent,
                true,
                12.0f);

            const bool showTurnClock =
                !storyResultAction && boardSnapshot.timersEnabled && phase != game_data::Phase::GameOver;
            const bool inlineClock = compactGameHud && showTurnClock;
            const float clockSpace = inlineClock ? 53.0f : 0.0f;
            const float turnWidth = GameTurnPlaqueWidth - 18.0f - clockSpace;
            sf::Text label(font, turnLabel, 11);
            if (label.getLocalBounds().size.x > turnWidth)
            {
                label.setScale({turnWidth / label.getLocalBounds().size.x, 1.0f});
            }
            label.setFillColor(BoardParchment);
            label.setOutlineThickness(1.0f);
            label.setOutlineColor(sf::Color(0, 0, 0, 190));
            const sf::Vector2f turnLabelCenter{
                turnX + (GameTurnPlaqueWidth - clockSpace) * 0.5f,
                turnY + (compactGameHud ? (showTurnClock ? 13.0f : 16.0f) : (showTurnClock ? 14.0f : 24.0f))};
            centerText(label, turnLabelCenter);
            drawCrispText(window, label);

            // The turn clock is meaningless once the match is decided, so the
            // plaque drops the drain row rather than freezing a stale figure.
            if (showTurnClock)
            {
                const std::int64_t liveTurnRemainingMs = liveTimer(
                    boardSnapshot.turnRemainingMs,
                    phase == game_data::Phase::Playing ||
                        phase == game_data::Phase::HeroPlacement);
                const bool clockPaused = drawStoryMode && storyClockPausedForReading;
                const bool urgent = !clockPaused && liveTurnRemainingMs <= 30'000;

                // A drain bar beside the figure, so time pressure is felt rather
                // than only read off a clock string.
                sf::Text turnClock(
                    font,
                    clockPaused ? std::string("PAUSED") : timerText(liveTurnRemainingMs),
                    13);
                turnClock.setFillColor(urgent
                    ? sf::Color(240, 152, 132)
                    : withAlpha(BoardParchmentMuted, 240));
                const float trackX = turnX + 10.0f;
                const float trackWidth = GameTurnPlaqueWidth - 20.0f;
                const float rowY = turnY + (compactGameHud ? 24.0f : 41.0f);

                centerText(turnClock, compactGameHud
                    ? sf::Vector2f{turnX + GameTurnPlaqueWidth - 36.0f, turnY + 13.0f}
                    : sf::Vector2f{turnX + GameTurnPlaqueWidth * 0.5f, turnY + 29.0f});
                drawCrispText(window, turnClock);

                sf::RectangleShape track({trackWidth, 4.0f});
                track.setPosition({trackX, rowY - 2.0f});
                track.setFillColor(sf::Color(0, 0, 0, 200));
                window.draw(track);
                const float fraction = std::clamp(
                    static_cast<float>(liveTurnRemainingMs) / 60'000.0f, 0.0f, 1.0f);
                sf::RectangleShape fill({std::max(1.0f, trackWidth * fraction), 4.0f});
                fill.setPosition({trackX, rowY - 2.0f});
                fill.setFillColor(urgent ? sf::Color(233, 128, 106) : BoardBrass);
                window.draw(fill);
                drawEdgeLine(
                    window,
                    {trackX, rowY - 2.5f},
                    {trackX + trackWidth, rowY - 2.5f},
                    1.0f,
                    withAlpha(BoardBrassDim, 220));
            }
        }

        const sf::Vector2f ribbonSize = compactGameHud
            ? sf::Vector2f{GameCompactStoryRestartButtonX + GameCompactStoryButtonWidth -
                           GameCompactStoryExitButtonX, GameCompactRibbonHeight}
            : sf::Vector2f{600.0f, 42.0f};
        const sf::Vector2f ribbonPosition{
            BoardCenterX - ribbonSize.x * 0.5f, compactGameHud ? GameCompactRibbonY : 18.0f};
        const bool showClockWarning = !storyResultAction && displayedClockWarning &&
            matchClockNow() < displayedClockWarning->visibleUntil;
        if (showClockWarning)
        {
            const bool myClock = displayedClockWarning->playerNumber == me;
            const std::int64_t thresholdSeconds = displayedClockWarning->thresholdMs / 1000;
            const std::string timeLabel = thresholdSeconds >= 60
                ? std::to_string(thresholdSeconds / 60) +
                    (thresholdSeconds == 60 ? " minute" : " minutes")
                : std::to_string(thresholdSeconds) + " seconds";
            const std::string warningText =
                (myClock ? "Your clock" : "Opponent's clock") +
                std::string(": ") + timeLabel + " remaining";
            const float pulse = 0.5f + 0.5f * std::sin(animationTime * 9.0f);
            const auto accentRed = static_cast<std::uint8_t>(235.0f + pulse * 20.0f);
            const auto accentGreen = static_cast<std::uint8_t>(92.0f + pulse * 45.0f);
            const sf::Color accent(accentRed, accentGreen, 72);
            drawBeveledPlate(
                window,
                ribbonPosition,
                ribbonSize,
                sf::Color(52, 14, 12, 242),
                accent,
                true,
                8.0f);
            sf::Text clockWarningText(font, warningText, compactGameHud ? 13 : 16);
            clockWarningText.setFillColor(sf::Color(255, 238, 212));
            centerText(
                clockWarningText,
                {BoardCenterX, ribbonPosition.y + ribbonSize.y * 0.5f});
            drawCrispText(window, clockWarningText);
        }

        // Keep the figures clear. Only the hovered or selected unit gets a
        // detail card; permanent guidance is carried by the floor markers.
        if (drawStoryMode && storyStage == StoryStage::Objective &&
            !inspectedPieceId && !inspectedHandIndex && !gameDragActive)
        {
            const game_data::Piece* details = selectedPiece;
            if (!storyKeyboardNavigationActive)
            {
                // Walk nearest figures first. The character's body is a hover
                // target as well as its board square.
                const game_data::Piece* hovered = nullptr;
                for (auto it = pieceDrawOrder.rbegin(); it != pieceDrawOrder.rend(); ++it)
                    if (storyPieceArtBounds(**it, me).contains(currentPointer))
                    { hovered = *it; break; }
                if (!hovered) hovered = gamePieceAtPixel(currentPointer);
                if (hovered) details = hovered;
            }
            if (details)
            {
                storyVisibleDetailsPieceId = details->id;
                const bool mustSurvive = std::find(requiredStorySurvivorIds.begin(),
                    requiredStorySurvivorIds.end(), details->id) != requiredStorySurvivorIds.end();
                std::string status = "Health " + std::to_string(details->health) + "/" +
                    std::to_string(details->maxHealth);
                if (mustSurvive) status += "  |  Must survive";
                const std::string role = details->id == requiredStoryActorId ? "ACT NEXT" :
                    details->id == requiredStoryTargetId ? "TARGET" : "";
                const auto card = storyOverlaySpace(boardSnapshot.pieces, details->id, me, healthBadges, true)
                    .place({232.0f, role.empty() ? 56.0f : 75.0f}).bounds;
                drawBeveledPlate(window, card.position, card.size, sf::Color(14, 24, 25, 246),
                    mustSurvive ? BoardBrassBright : BoardBrassDim, false, 7.0f);
                drawText(window, font, elideToWidth(font, details->name, 14, 208.0f), 14,
                    card.position + sf::Vector2f{12.0f, 9.0f}, BoardParchment, 208.0f);
                drawText(window, font, status, 12, card.position + sf::Vector2f{12.0f, 32.0f},
                    mustSurvive ? BoardBrassBright : BoardParchmentMuted, 208.0f);
                if (!role.empty()) drawText(window, font, role, 11,
                    card.position + sf::Vector2f{12.0f, 53.0f}, BoardBrassBright, 208.0f);
            }
            if ((captureValidationScreen == "story-ui-board-unfocused" ||
                 captureValidationScreen == "story-ui-board-deselected") && storyVisibleDetailsPieceId)
                failCaptureValidation("Unfocused tutorial board shows a unit detail card.");
            if ((captureValidationScreen == "story-ui-board-hover" ||
                 captureValidationScreen == "story-ui-board-selected") &&
                storyVisibleDetailsPieceId != storyPieceIdForRole("reed"))
                failCaptureValidation("Focused tutorial unit does not show its own detail card.");
        }

        // ---- Command bar ------------------------------------------------------
        // A rail carrying resources, the piles, the hand and the turn actions. The
        // whole region used to be unstyled screen, with the buttons running off
        // the bottom edge.
        {
            const sf::Vector2f barPosition{14.0f, GameBottomBarY};
            const sf::Vector2f barSize{772.0f, GameBottomBarHeight};
            drawCutPlate(
                barPosition, barSize, 14.0f, sf::Color(10, 15, 16, 236), BoardBrassDim, 1.6f);
        }

        // Story corrections share the instruction panel. A multi-card hand
        // leaves only a narrow column there, so use the command ribbon instead.
        // The card-choice dialog renders its own correction.
        const bool showCorrection = drawStoryMode && storyStage == StoryStage::Objective &&
            !storyCorrection.empty() && pendingCardChoices().empty() && !gameDragActive;
        const bool correctionInRibbon = showCorrection && boardSnapshot.hand.size() > 1 &&
            wrapText(font, storyCorrection, 14, HandStartX - 12.0f - GameBottomLeftX - 20.0f).size() > 4;

        // The command ribbon explains the exact visual grammar currently on the
        // board. It is presentation-only: selection, legal-square calculation,
        // and all action submission remain the existing game-state paths above.
        const auto drawCommandIntent = [&]() {
            std::string title;
            std::string instruction;
            sf::Color accent = BoardBrassBright;

            const bool hasMove = std::find(highlight.begin(), highlight.end(), 1) != highlight.end();
            const bool hasAttack = std::find(highlight.begin(), highlight.end(), 2) != highlight.end();
            const bool hasEffect = std::find(highlight.begin(), highlight.end(), 4) != highlight.end();
            const bool hasDeploy = std::find(highlight.begin(), highlight.end(), 3) != highlight.end();

            if (highlightedPiece && (hasMove || hasAttack || hasEffect))
            {
                // Highlights cover all legal actions, not just the first
                // profile (for example Reed's Step AND Bow).
                title = highlightedPiece->name;
                if (hasAttack && hasMove)
                {
                    instruction = "DRAG: TEAL TO MOVE | RED TO ATTACK";
                    accent = sf::Color(226, 132, 108);
                }
                else if (hasAttack)
                {
                    instruction = "DRAG ONTO A RED TARGET TO ATTACK";
                    accent = sf::Color(226, 132, 108);
                }
                else if (hasEffect)
                {
                    instruction = "DRAG ONTO A VIOLET TARGET FOR AN EFFECT";
                    accent = sf::Color(186, 138, 234);
                }
                else
                {
                    instruction = "DRAG TO A TEAL SQUARE TO MOVE";
                    accent = sf::Color(126, 214, 178);
                }
            }
            else if (actingHandIndex && *actingHandIndex < boardSnapshot.hand.size() &&
                     (hasAttack || hasEffect || hasDeploy))
            {
                const game_data::GameCard& card = boardSnapshot.hand[*actingHandIndex];
                title = card.title;
                if (hasAttack)
                {
                    instruction = "DRAG ONTO A RED TARGET TO ATTACK";
                    accent = sf::Color(226, 132, 108);
                }
                else if (hasEffect)
                {
                    instruction = "DRAG ONTO A VIOLET TARGET FOR AN EFFECT";
                    accent = sf::Color(186, 138, 234);
                }
                else
                {
                    instruction = "DEPLOY ON A LIT SQUARE";
                }
            }

            const bool showEffects = title.empty() && !correctionInRibbon &&
                (!hoveredTraces.empty() || !hoveredHexes.empty());
            const bool statusRibbon = correctionInRibbon || showEffects ||
                (!drawStoryMode && title.empty() && !boardSnapshot.status.empty());
            if (showEffects)
            {
                title = hoveredHexes.empty() ? "TRACES" : hoveredTraces.empty() ? "HEXES" : "EFFECTS";
                instruction = hoveredTraces;
                if (!hoveredTraces.empty() && !hoveredHexes.empty()) instruction += "  |  ";
                instruction += hoveredHexes;
            }
            else if (statusRibbon)
            {
                title = correctionInRibbon ? "RETRY" : "STATUS";
                instruction = correctionInRibbon ? storyCorrection : boardSnapshot.status;
                const std::string normalizedStatus = game_data::normalizedAbility(instruction);
                if (correctionInRibbon || normalizedStatus.find("cannot") != std::string::npos ||
                    normalizedStatus.find("must") != std::string::npos ||
                    normalizedStatus.find("need") != std::string::npos ||
                    normalizedStatus.find("invalid") != std::string::npos ||
                    normalizedStatus.find("not enough") != std::string::npos ||
                    normalizedStatus.find("unavailable") != std::string::npos)
                {
                    accent = sf::Color(238, 116, 94);
                }
            }
            if (title.empty())
            {
                return;
            }

            drawCutPlate(
                ribbonPosition,
                ribbonSize,
                6.0f,
                sf::Color(7, 13, 14, 238),
                withAlpha(accent, 210),
                1.2f);
            const float separatorX = ribbonPosition.x +
                (statusRibbon ? (compactGameHud ? 66.0f : 82.0f) : (compactGameHud ? 136.0f : 170.0f));
            const float titleWidth = separatorX - ribbonPosition.x - 20.0f;
            const unsigned int size = compactGameHud ? 11 : 13;
            const float centerY = ribbonPosition.y + ribbonSize.y * 0.5f;
            sf::Text titleText(font, elideToWidth(font, title, size, titleWidth), size);
            titleText.setFillColor(BoardParchment);
            centerText(titleText, {ribbonPosition.x + (titleWidth + 20.0f) * 0.5f, centerY});
            drawCrispText(window, titleText);
            drawEdgeLine(
                window,
                {separatorX, ribbonPosition.y + 4.0f},
                {separatorX, ribbonPosition.y + ribbonSize.y - 4.0f},
                1.0f,
                withAlpha(accent, 180));
            const float instructionWidth = ribbonSize.x - (separatorX - ribbonPosition.x) - 20.0f;
            if (statusRibbon && sf::Text(font, instruction, size).getLocalBounds().size.x > instructionWidth)
            {
                const unsigned int lineSize = compactGameHud ? 10u : 12u;
                auto lines = wrapText(font, instruction, lineSize, instructionWidth);
                // Keep a target and its effect on the same line when the
                // ribbon can break between whole items.
                if (showEffects && lines.size() == 2)
                {
                    constexpr std::string_view divider = "  |  ";
                    float best = instructionWidth;
                    for (auto i = instruction.find(divider); i != std::string::npos;
                         i = instruction.find(divider, i + divider.size()))
                    {
                        auto top = instruction.substr(0, i);
                        auto bottom = instruction.substr(i + divider.size());
                        const float width = std::max(sf::Text(font, top, lineSize).getLocalBounds().size.x,
                            sf::Text(font, bottom, lineSize).getLocalBounds().size.x);
                        if (width <= best)
                        {
                            best = width;
                            lines = {std::move(top), std::move(bottom)};
                        }
                    }
                }
                const float dy = compactGameHud ? 7.0f : 8.0f;
                const float textCenterX = separatorX + 10.0f + instructionWidth * 0.5f;
                drawCenteredText(window, font, elideToWidth(font, lines.front(), lineSize, instructionWidth), lineSize,
                                 {textCenterX, centerY - (lines.size() > 1 ? dy : 0.0f)}, accent);
                if (lines.size() > 1)
                {
                    const std::string last = lines[1] + (lines.size() > 2 ? "..." : "");
                    drawCenteredText(window, font, elideToWidth(font, last, lineSize, instructionWidth),
                                     lineSize, {textCenterX, centerY + dy}, accent);
                }
                return;
            }
            sf::Text instructionText(font, elideToWidth(font, instruction, size, instructionWidth), size);
            instructionText.setFillColor(accent);
            centerText(instructionText, {separatorX + 10.0f + instructionWidth * 0.5f, centerY});
            drawCrispText(window, instructionText);
        };
        if (!showClockWarning && !storyResultAction) drawCommandIntent();

        // Story Mode teaches the same deck, draw, and discard actions as an
        // ordinary match. Keep their real controls visible; the authored-step
        // validator still rejects actions that are not the current lesson.
        const bool preserveStoryPiles = drawStoryMode && !storyResultAction && boardSnapshot.hand.empty() &&
            phase == game_data::Phase::Playing && mine.drawPileCount > 0;
        const bool showHand = !storyResultAction && !boardSnapshot.hand.empty();
        const bool showPiles = !drawStoryMode || showHand || preserveStoryPiles;
        if (phase == game_data::Phase::Playing && showPiles)
        {
            const bool canDraw = playerCanDrawCard();
            std::string drawCaption = "WAIT";
            if (mine.drawPileCount <= 0)
            {
                drawCaption = "EMPTY";
            }
            else if (static_cast<int>(boardSnapshot.hand.size()) >= game_data::MaxHandSize)
            {
                drawCaption = "HAND FULL";
            }
            else if (!boardSnapshot.foresightChoices.empty() ||
                     !boardSnapshot.raiseUndeadChoices.empty() || boardSnapshot.swapChoicePending)
            {
                drawCaption = "CHOOSE CARD";
            }
            else if (boardSnapshot.activePlayer == me &&
                     mine.resources < game_data::DrawCardResourceCost)
            {
                drawCaption = "NEED 50";
            }
            else if (canDraw)
            {
                drawCaption = "CLICK DECK";
            }
            const bool draggingHandCard = gameDragActive && gameDragKind == GameDragKind::HandCard &&
                draggingHandIndex.has_value();
            const bool draggingHandOverTrash =
                draggingHandCard && isDiscardTrashCanAtPixel(gameDragCurrentPos);
            if (stackedStoryPiles())
            {
                const auto compactPile = [&](sf::FloatRect bounds, const std::string& label,
                                             const std::string& detail, bool available, bool active) {
                    const sf::Color edge = active ? BoardBrassBright : available ? BoardBrass : BoardBrassDim;
                    drawCutPlate(bounds.position, bounds.size, 6.0f, BoardPlate, edge, active ? 2.0f : 1.2f);
                    const float x = bounds.position.x + bounds.size.x * 0.5f;
                    drawCenteredText(window, font, label, 11, {x, bounds.position.y + 15.0f},
                                     available ? BoardParchment : BoardParchmentMuted);
                    drawCenteredText(window, font, detail, 10, {x, bounds.position.y + 31.0f}, BoardBrassBright);
                };
                compactPile(drawPileBounds(), "DRAW " + std::to_string(game_data::DrawCardResourceCost),
                            std::to_string(mine.drawPileCount) + " LEFT", canDraw, canDraw && isDrawPileAtPixel(currentPointer));
                const bool canDiscard = playerCanDiscardThisTurn();
                compactPile(discardPileBounds(), "DISCARD", !canDiscard ? "WAIT" : draggingHandCard ? "DROP" : "DRAG",
                            canDiscard, canDiscard && draggingHandOverTrash);
            }
            else
            {
                drawDrawPile(mine.drawPileCount, canDraw, isDrawPileAtPixel(currentPointer), drawCaption);
                drawDiscardTrashCan(playerCanDiscardThisTurn(), draggingHandCard, draggingHandOverTrash);
            }
        }

        const bool abilityAvailable = !storyResultAction && phase == game_data::Phase::Playing &&
            (sandboxMode || boardSnapshot.activePlayer == me) && selectedPiece &&
            pieceCanTakeGameAction(*selectedPiece) &&
            game_data::pieceAbilityAvailable(boardSnapshot, *selectedPiece);

        const bool sacrificeAvailable = !storyResultAction && phase == game_data::Phase::Playing &&
            (sandboxMode || boardSnapshot.activePlayer == me) && selectedPiece &&
            pieceCanTakeGameAction(*selectedPiece) &&
            game_data::pieceAbilityAvailable(boardSnapshot, *selectedPiece, true);
        const bool bothAbilities = abilityAvailable && sacrificeAvailable;
        const float abilityWidth = bothAbilities
            ? (GameAbilityButtonWidth - GameActionButtonGap) * 0.5f : GameAbilityButtonWidth;
        abilityButton.setSize({abilityWidth, GameActionButtonHeight});
        sacrificeButton.setSize({abilityWidth, GameActionButtonHeight});
        sacrificeButton.setPosition({GameActionButtonX +
            (bothAbilities ? abilityWidth + GameActionButtonGap : 0.0f), GameAbilityButtonY});
        abilityButton.setEnabled(abilityAvailable);
        sacrificeButton.setEnabled(sacrificeAvailable);

        if (!abilityAvailable && !sacrificeAvailable && !drawStoryMode)
        {
            // The opponent's hand size was not surfaced anywhere before, and it
            // keeps the ability slot from reading as a hole in the bar.
            drawCutPlate(
                {GameActionButtonX, GameAbilityButtonY},
                {GameActionButtonWidth, GameActionButtonHeight},
                7.0f,
                sf::Color(13, 19, 20, 226),
                withAlpha(BoardBrassDim, 220),
                1.2f);
            sf::Text caption(font, "OPPONENT'S HAND", 10);
            caption.setLetterSpacing(1.15f);
            caption.setFillColor(BoardParchmentMuted);
            caption.setPosition({GameActionButtonX + 12.0f, GameAbilityButtonY + 6.0f});
            drawCrispText(window, caption);
            sf::Text count(
                font,
                std::to_string(boardSnapshot.players[me == 1 ? 1 : 0].handCount),
                14);
            count.setFillColor(BoardParchment);
            centerText(
                count,
                {GameActionButtonX + GameActionButtonWidth - 18.0f,
                 GameAbilityButtonY + GameActionButtonHeight * 0.5f});
            drawCrispText(window, count);
        }

        if ((phase == game_data::Phase::Playing &&
             (sandboxMode || boardSnapshot.activePlayer == me)) || storyResultAction)
        {
            if (phase == game_data::Phase::Playing && abilityAvailable)
            {
                abilityButton.setLabel(game_data::pieceAbilityLabel(*selectedPiece));
                abilityButton.draw(window);
            }
            if (sacrificeAvailable)
            {
                sacrificeButton.setLabel(bothAbilities ? "Sacrifice"
                    : game_data::pieceAbilityLabel(*selectedPiece, true));
                sacrificeButton.draw(window);
            }
            bool endTurnAvailable = true;
            bool automaticStoryStep = false;
            if (drawStoryMode)
            {
                const StoryMission& mission =
                    storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
                endTurnAvailable = storyStage != StoryStage::Objective ||
                    (mission.script.empty() && storyPopupPanels.empty());
                if (!mission.script.empty() &&
                    storyStage == StoryStage::Objective && storyPopupPanels.empty() &&
                    storyMissionStep >= 0 &&
                    storyMissionStep < static_cast<int>(mission.script.size()))
                {
                    const StoryScriptAction& step =
                        mission.script[static_cast<std::size_t>(storyMissionStep)];
                    automaticStoryStep =
                        storyScriptActionAutoResolves(mission, step);
                    endTurnAvailable =
                        storyScriptActionRequiresPlayerInput(mission, step) &&
                        step.kind == StoryActionKind::EndTurn;
                }
                endTurnButton.setEnabled(endTurnAvailable);
                if (storyStage == StoryStage::Complete)
                {
                    endTurnButton.setLabel(
                        storyMissionIndex + 1 <
                                static_cast<int>(storyMissions(storyCampaign).size())
                            ? "Continue Story"
                            : "Finish Story");
                }
                else if (storyStage == StoryStage::Failed)
                {
                    endTurnButton.setLabel("Retry Mission");
                }
                else
                {
                    endTurnButton.setLabel(
                        automaticStoryStep
                            ? "Auto Resolving"
                            : endTurnAvailable ? "End Turn" : "Finish Step First");
                }
            }
            else
            {
                endTurnButton.setEnabled(true);
            }

            // Use legal actions, not the range overlay: an empty weapon square
            // can show reach without giving the player an action to take.
            const auto hasTurnOption = [&]() {
                if (!pendingCardChoices().empty() || playerCanDrawCard() || playerCanDiscardThisTurn())
                    return true;
                const bool repeating = std::any_of(boardSnapshot.pieces.begin(), boardSnapshot.pieces.end(),
                    [&](const auto& piece) { return piece.owner == me && piece.repeatActionIndex >= 0; });
                for (const auto& piece : boardSnapshot.pieces)
                {
                    if (piece.owner != me || !pieceCanTakeTurnAction(piece, me) ||
                        (repeating && piece.repeatActionIndex < 0))
                        continue;
                    if (!repeating && (game_data::pieceAbilityAvailable(boardSnapshot, piece) ||
                                       game_data::pieceAbilityAvailable(boardSnapshot, piece, true)))
                        return true;
                    for (int r = 0; r < game_data::BoardSize; ++r)
                        for (int c = 0; c < game_data::BoardSize; ++c)
                            if (game_data::resolvePieceAction(boardSnapshot.pieces, boardSnapshot.holes,
                                    piece, r, c, false, piece.repeatActionIndex).legal)
                                return true;
                }
                if (repeating || boardSnapshot.relentlessPieceId || boardSnapshot.commandingPieceId)
                    return false;
                for (const auto& card : boardSnapshot.hand)
                {
                    if (card.cost > boardSnapshot.players[me - 1].resources ||
                        !game_data::heroTraitsAllowCard(boardSnapshot.pieces, me, card))
                        continue;
                    if (card.type == "Spell")
                    {
                        if (game_data::isResourcesEffect(card)) return true;
                        for (const auto& target : boardSnapshot.pieces)
                            if ((card.effect == "damage" && target.owner != me) ||
                                (card.effect == "heal" && target.owner == me)) return true;
                    }
                    else if (card.type == "Enchantment")
                    {
                        if ((card.target == "player" && card.effect == "resourceDrain") ||
                            (card.target == "piece" && card.effect == "damage" && !boardSnapshot.pieces.empty()) ||
                            (card.target == "square" && card.effect == "resources" &&
                             std::find(boardSnapshot.holes.begin(), boardSnapshot.holes.end(), 0) != boardSnapshot.holes.end()))
                            return true;
                    }
                    else if (card.type == "Unit")
                    {
                        for (int r = 0; r < game_data::BoardSize; ++r)
                            for (int c = 0; c < game_data::BoardSize; ++c)
                                if (cardFootprintCanDeploy(card, r, c, false)) return true;
                    }
                }
                return false;
            };
            float endTurnPulse = 0.0f;
            if (!drawStoryMode || endTurnAvailable)
            {
                const bool guidedEndTurn = drawStoryMode &&
                    !storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)].script.empty();
                const bool flash = !sandboxMode && !sceneSnapshot && !storyResultAction &&
                    phase == game_data::Phase::Playing && (guidedEndTurn || !hasTurnOption());
                if (captureRequest && captureValidationScreen == "game-no-options" && !flash)
                    failCaptureValidation("End Turn did not flash after all options were exhausted.");
                if (captureRequest && captureValidationScreen == "game-selected" && flash)
                    failCaptureValidation("End Turn flashed while the player could act.");
                endTurnPulse = flash ? (0.55f + 0.45f * std::sin(animationTime * 4.0f)) : 0.0f;
                drawCutPlate(
                    {GameActionButtonX - 4.0f, GameActionButtonY - 4.0f},
                    {GameActionButtonWidth + 8.0f, GamePrimaryButtonHeight + 8.0f},
                    11.0f,
                    withAlpha(BoardBrassBright, static_cast<int>(34 + 160 * endTurnPulse)),
                    withAlpha(BoardBrassBright, static_cast<int>(255 * endTurnPulse)),
                    3.9f * endTurnPulse);
            }
            if (sandboxMode && !drawStoryMode)
            {
                sandboxPlayerButton.draw(window);
                sandboxAdvanceTurnButton.draw(window);
            }
            else
            {
                endTurnButton.draw(window);
                if (endTurnPulse > 0.0f)
                {
                    const sf::Color amber(255, 203, 106);
                    drawCutPlate(endTurnButton.shape.getPosition() + sf::Vector2f{2.f, 2.f},
                        endTurnButton.shape.getSize() - sf::Vector2f{4.f, 4.f}, 8.f,
                        withAlpha(amber, static_cast<int>(54 * endTurnPulse)),
                        withAlpha(amber, static_cast<int>(235 * endTurnPulse)), 2.f);
                }
            }
        }
        leaveGameButton.draw(window);
        if (drawStoryMode)
        {
            storyRestartButton.draw(window);
            if (!compactGameHud)
            {
                const StoryMission& mission =
                    storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
                const std::string survivorNames = storyRequiredSurvivorNames(mission);
                const sf::Vector2f goalPosition{GamePlayerBannerLeftX + 1.0f, 238.0f};
                // The board widens toward the bottom. Keep the entire goal
                // panel in the gutter, including its bevel and drop shadow.
                const sf::Vector2f goalSize{BoardOriginX - 15.0f - goalPosition.x, 218.0f};
                drawBeveledPlate(
                    window,
                    goalPosition,
                    goalSize,
                    withAlpha(BoardPlate, 242),
                    withAlpha(ownerColorBright(me), 190),
                    false,
                    8.0f);
                drawText(
                    window,
                    font,
                    "MISSION GOAL",
                    12,
                    goalPosition + sf::Vector2f(12.0f, 12.0f),
                    BoardBrassBright,
                    goalSize.x - 24.0f);
                drawSeparatorRule(
                    window,
                    goalPosition + sf::Vector2f(12.0f, 34.0f),
                    goalSize.x - 24.0f,
                    false);
                const int totalGuidedSteps =
                    storyGuidedPlayerActionCount(mission);
                int completedGuidedSteps = 0;
                for (std::size_t index = 0; index < mission.script.size(); ++index)
                {
                    if (!storyScriptActionRequiresPlayerInput(
                            mission, mission.script[index]))
                    {
                        continue;
                    }
                    if (static_cast<int>(index) < storyMissionStep)
                    {
                        ++completedGuidedSteps;
                    }
                }
                std::string objectiveProgress;
                if (mission.standardMatch)
                {
                    if (static_cast<game_data::Phase>(boardSnapshot.phase) ==
                        game_data::Phase::HeroPlacement)
                    {
                        objectiveProgress = "PLACE HEROES - " +
                            std::to_string(mine.heroesToPlace) + " LEFT";
                    }
                    else
                    {
                        const auto& opponent = boardSnapshot.players[
                            static_cast<std::size_t>((me == 1 ? 2 : 1) - 1)];
                        objectiveProgress = "ENEMY HEROES " +
                            std::to_string(opponent.heroesAlive);
                    }
                }
                else if (!mission.script.empty())
                {
                    objectiveProgress = "DONE " + std::to_string(completedGuidedSteps) +
                        " OF " + std::to_string(totalGuidedSteps);
                }
                else if (mission.objectiveSpec.kind == StoryObjectiveKind::ControlSquares)
                {
                    objectiveProgress = "CONTROL " +
                        std::to_string(mine.controlledSquares) + " OF " +
                        std::to_string(mission.objectiveSpec.amount);
                }
                else if (mission.objectiveSpec.kind == StoryObjectiveKind::DefeatAllEnemies)
                {
                    objectiveProgress = "ENEMIES LEFT " + std::to_string(
                        authoritativeStoryEnemyProgress(mission).remaining);
                }
                else
                {
                    objectiveProgress = "OPEN OBJECTIVE";
                }
                drawText(
                    window,
                    font,
                    objectiveProgress,
                    10,
                    goalPosition + sf::Vector2f(12.0f, 43.0f),
                    withAlpha(ownerColorBright(me), 235),
                    goalSize.x - 24.0f);
                float objectiveY = goalPosition.y + 64.0f;
                if (!survivorNames.empty())
                {
                    objectiveY = drawWrappedText(
                        window,
                        font,
                        "MUST SURVIVE: " + survivorNames,
                        10,
                        {goalPosition.x + 12.0f, objectiveY},
                        sf::Color(255, 214, 104),
                        goalSize.x - 24.0f,
                        2.0f) + 4.0f;
                }
                const unsigned int objectiveTextSize =
                    survivorNames.empty() ? 12u : 11u;
                constexpr float objectiveLineGap = 3.0f;
                const float objectiveTextWidth = goalSize.x - 24.0f;
                const float goalTextLimit =
                    goalPosition.y + goalSize.y - 8.0f;
                std::string sideObjective(mission.objective);
                const auto objectiveFits = [&](const std::string& text) {
                    return objectiveY +
                            static_cast<float>(wrapText(
                                font, text, objectiveTextSize,
                                objectiveTextWidth).size()) *
                                (static_cast<float>(objectiveTextSize) +
                                 objectiveLineGap) <=
                        goalTextLimit;
                };
                if (!objectiveFits(sideObjective))
                {
                    if (mission.standardMatch)
                    {
                        sideObjective =
                            static_cast<game_data::Phase>(boardSnapshot.phase) ==
                                game_data::Phase::HeroPlacement
                            ? "Place every Hero."
                            : "Win the ordinary match.";
                    }
                    else if (!mission.script.empty())
                    {
                        sideObjective = "Complete every required action.";
                    }
                    else
                    {
                        switch (mission.objectiveSpec.kind)
                        {
                        case StoryObjectiveKind::DefeatAllEnemies:
                            sideObjective = "Defeat every enemy.";
                            break;
                        case StoryObjectiveKind::DefeatRole:
                            sideObjective = "Defeat the marked enemy.";
                            break;
                        case StoryObjectiveKind::ReachSquare:
                            sideObjective = "Reach the glowing square.";
                            break;
                        case StoryObjectiveKind::DeployCard:
                            sideObjective = "Deploy the required card.";
                            break;
                        case StoryObjectiveKind::ControlSquares:
                            sideObjective = "Control " +
                                std::to_string(mission.objectiveSpec.amount) +
                                " squares.";
                            break;
                        case StoryObjectiveKind::Legacy:
                        case StoryObjectiveKind::StoryOnly:
                        case StoryObjectiveKind::Scripted:
                            sideObjective = "Complete the mission.";
                            break;
                        }
                    }
                }
                const float objectiveBottom = drawWrappedText(
                    window,
                    font,
                    sideObjective,
                    objectiveTextSize,
                    {goalPosition.x + 12.0f, objectiveY},
                    BoardParchmentMuted,
                    objectiveTextWidth,
                    objectiveLineGap);
                if (captureRequest &&
                    objectiveBottom > goalTextLimit)
                {
                    failCaptureValidation(
                        "Capture layout error: mission goal text exceeds its panel.");
                }
            }
        }

        if (drawStoryMode)
        {
            const StoryMission& mission =
                storyMissions(storyCampaign)[static_cast<std::size_t>(storyMissionIndex)];
            const bool openObjective = mission.script.empty() &&
                storyStage == StoryStage::Objective;
            const auto controlInstructions = [](int controlled, int required) {
                return "Control " + std::to_string(controlled) + "/" +
                    std::to_string(required) +
                    ". Teal is yours; red is enemy. Visible units own their square "
                    "and influence all 8 neighbors. Higher influence wins an empty "
                    "square; a tie keeps its owner. Move or defeat units to change it.";
            };
            std::string stepHeading = "MISSION GOAL";
            std::string stepBody = std::string(mission.objective);
            if (openObjective && mission.standardMatch)
            {
                if (static_cast<game_data::Phase>(boardSnapshot.phase) ==
                    game_data::Phase::HeroPlacement)
                {
                    stepHeading = "PLACE YOUR HEROES";
                    stepBody =
                        "Place all your Heroes in the lit home zone. Each needs empty squares. You have two minutes to place them all.";
                }
                else
                {
                    const auto& opponent = boardSnapshot.players[
                        static_cast<std::size_t>((me == 1 ? 2 : 1) - 1)];
                    stepHeading = "WIN THE ORDINARY MATCH";
                    stepBody = "Destroy all " +
                        std::to_string(opponent.heroesAlive) +
                        " remaining enemy Heroes, or win if the opponent's 15-minute match clock expires. You lose if your Heroes fall or your own clock reaches zero.";
                }
            }
            else if (openObjective &&
                mission.objectiveSpec.kind == StoryObjectiveKind::ControlSquares)
            {
                stepHeading = "TAKE CONTROL";
                stepBody = controlInstructions(
                    boardSnapshot.players[static_cast<std::size_t>(me - 1)]
                        .controlledSquares,
                    mission.objectiveSpec.amount);
            }
            else if (openObjective &&
                     mission.objectiveSpec.kind == StoryObjectiveKind::DefeatAllEnemies)
            {
                stepHeading = "BREAK THROUGH";
                stepBody = "Drag a unit to a lit square to move, or onto an enemy to attack. Then End Turn. " +
                    std::to_string(authoritativeStoryEnemyProgress(mission).remaining) +
                    " enemies remain.";
            }
            int stepNumber = 1;
            const int totalGuidedSteps =
                storyGuidedPlayerActionCount(mission);
            bool currentStepRequiresPlayerInput = true;
            bool currentStepIsAutomaticPass = false;
            if (!mission.script.empty() && storyMissionStep >= 0 &&
                storyMissionStep < static_cast<int>(mission.script.size()))
            {
                const StoryScriptAction& scriptedStep =
                    mission.script[static_cast<std::size_t>(storyMissionStep)];
                stepHeading = scriptedStep.heading.empty()
                    ? std::string(mission.lesson)
                    : std::string(scriptedStep.heading);
                stepBody = scriptedStep.instruction.empty()
                    ? std::string(mission.objective)
                    : std::string(scriptedStep.instruction);
                currentStepRequiresPlayerInput =
                    storyScriptActionRequiresPlayerInput(mission, scriptedStep);
                currentStepIsAutomaticPass =
                    storyScriptActionAutoResolves(mission, scriptedStep) &&
                    scriptedStep.kind == StoryActionKind::EndTurn;
                stepNumber = storyGuidedPlayerActionNumber(
                    mission, storyMissionStep);
            }
            sf::Color stepAccent = BoardBrassBright;
            if (storyStage == StoryStage::Complete)
            {
                stepHeading = "Mission Complete";
                stepBody = storyMissionIndex + 1 <
                        static_cast<int>(storyMissions(storyCampaign).size())
                    ? "The next mission is ready."
                    : "You reached the end of this campaign.";
                stepAccent = sf::Color(146, 232, 166);
            }
            else if (storyStage == StoryStage::Failed)
            {
                stepHeading = "Mission Failed";
                stepBody = !boardSnapshot.status.empty()
                    ? boardSnapshot.status
                    : "Try again. Check the mission goal before your first move.";
                stepAccent = sf::Color(233, 128, 106);
            }
            if (storyResultAction && compactGameHud)
                stepHeading += " - " + std::string(mission.title);

            const bool correctionInPlaque = showCorrection && !correctionInRibbon;
            if (correctionInPlaque) stepAccent = sf::Color(233, 128, 106);
            const bool singleStoryHandCard = showHand && boardSnapshot.hand.size() == 1;
            const bool compactStoryPlaque = showHand || preserveStoryPiles;
            const sf::Vector2f plaquePosition{
                preserveStoryPiles ? HandStartX
                    : singleStoryHandCard ? HandStartX + HandCardWidth + 16.0f
                                          : GameBottomLeftX,
                GameBottomBarY + 4.0f};
            const float plaqueRight = showHand && boardSnapshot.hand.size() > 1
                ? HandStartX - 12.0f : GameActionButtonX - 12.0f;
            const sf::Vector2f plaqueSize{
                plaqueRight - plaquePosition.x,
                GameBottomBarHeight - (storyKeyboardNavigationActive ? 24.0f : 12.0f)};
            drawBeveledPlate(
                window,
                plaquePosition,
                plaqueSize,
                correctionInPlaque ? sf::Color(43, 22, 21) : BoardPlate,
                stepAccent,
                true,
                12.0f);

            // Put the caption in the header. The medallion sits alongside
            // the body, leaving enough room for the full caption inside the bevel.
            const sf::Vector2f medallion{
                plaquePosition.x + 32.0f, plaquePosition.y + plaqueSize.y * 0.5f + 10.0f};
            const std::string stepProgress = storyStage == StoryStage::Complete
                    ? std::string("OK")
                    : storyStage == StoryStage::Failed
                        ? std::string("!")
                        : openObjective
                            ? std::string("LIVE")
                        : !currentStepRequiresPlayerInput
                            ? std::string("AUTO")
                            : std::to_string(stepNumber) + "/" +
                                std::to_string(std::max(1, totalGuidedSteps));
            const float storyBodyTextX =
                plaquePosition.x + (compactStoryPlaque ? 10.0f : 62.0f);
            float storyHeadingTextX = storyBodyTextX;
            if (!compactStoryPlaque)
            {
                drawEllipseOutline(
                    window, medallion, 23.0f, 23.0f, 1.4f,
                    withAlpha(stepAccent, 150));
                sf::CircleShape medallionFace(19.0f, 32);
                medallionFace.setOrigin({19.0f, 19.0f});
                medallionFace.setPosition(medallion);
                medallionFace.setFillColor(sf::Color(22, 30, 28, 246));
                medallionFace.setOutlineThickness(1.6f);
                medallionFace.setOutlineColor(withAlpha(stepAccent, 235));
                window.draw(medallionFace);
                sf::Text stepLabel(
                    font,
                    correctionInPlaque ? std::string("TRY AGAIN") : storyStage == StoryStage::Objective
                        ? (openObjective
                            ? std::string("OPEN OBJECTIVE")
                            : currentStepRequiresPlayerInput
                                ? std::string("NEXT ACTION")
                                : currentStepIsAutomaticPass
                                    ? std::string("AUTO PASS")
                                : std::string("OPPONENT"))
                        : std::string("STATUS"),
                    11);
                stepLabel.setFillColor(stepAccent);
                const float captionWidth = stepLabel.getLocalBounds().size.x + 14.0f;
                const sf::Vector2f captionPosition = plaquePosition + sf::Vector2f{12.0f, 8.0f};
                storyHeadingTextX = captionPosition.x + captionWidth + 10.0f;
                drawCutPlate(captionPosition, {captionWidth, 18.0f}, 4.0f,
                             sf::Color(32, 44, 44), sf::Color::Transparent, 0.0f);
                centerText(stepLabel, {captionPosition.x + captionWidth * 0.5f, captionPosition.y + 9.0f});
                drawCrispText(window, stepLabel);
                unsigned int stepProgressSize =
                    storyStage == StoryStage::Objective ? 14u : 17u;
                sf::Text stepText(font, stepProgress, stepProgressSize);
                while (stepProgressSize > 10u &&
                       stepText.getLocalBounds().size.x > 32.0f)
                {
                    stepText.setCharacterSize(--stepProgressSize);
                }
                stepText.setFillColor(stepAccent);
                centerText(stepText, medallion);
                drawCrispText(window, stepText);
            }
            else
            {
                drawCutPlate(
                    {plaquePosition.x + plaqueSize.x - 47.0f,
                     plaquePosition.y + 7.0f},
                    {37.0f, 17.0f},
                    4.0f,
                    sf::Color(22, 30, 28, 246),
                    withAlpha(stepAccent, 235),
                    1.0f);
                drawCenteredText(
                    window,
                    font,
                    stepProgress,
                    10,
                    {plaquePosition.x + plaqueSize.x - 28.5f,
                     plaquePosition.y + 15.5f},
                    stepAccent);
            }

            if (showHand)
            {
                const auto storySquareName = [](int row, int column) {
                    if (!game_data::inBounds(row, column))
                    {
                        return std::string("the glowing square");
                    }
                    return std::string(1, static_cast<char>('A' + column)) +
                        std::to_string(row + 1);
                };
                switch (mission.objectiveSpec.kind)
                {
                case StoryObjectiveKind::DeployCard:
                    stepHeading = "DEPLOY CARD";
                    stepBody = "Play " +
                        (mission.objectiveSpec.cardTitle.empty()
                            ? std::string("the highlighted card")
                            : std::string(mission.objectiveSpec.cardTitle)) +
                        " on glowing " +
                        storySquareName(
                            mission.objectiveSpec.targetRow,
                            mission.objectiveSpec.targetColumn) +
                        ".";
                    break;
                case StoryObjectiveKind::ReachSquare:
                    stepHeading = "REACH THE SQUARE";
                    stepBody = "Move the marked unit to glowing " +
                        storySquareName(
                            mission.objectiveSpec.targetRow,
                            mission.objectiveSpec.targetColumn) +
                        ".";
                    break;
                case StoryObjectiveKind::ControlSquares:
                    stepHeading = "TAKE CONTROL";
                    stepBody = controlInstructions(
                        mine.controlledSquares, mission.objectiveSpec.amount);
                    break;
                case StoryObjectiveKind::DefeatRole:
                    stepHeading = "DEFEAT THE TARGET";
                    stepBody = "Defeat the marked enemy.";
                    break;
                case StoryObjectiveKind::DefeatAllEnemies:
                    if (mission.standardMatch)
                    {
                        if (static_cast<game_data::Phase>(boardSnapshot.phase) ==
                            game_data::Phase::HeroPlacement)
                        {
                            stepHeading = "PLACE HEROES - 2:00";
                            stepBody =
                                "Select and place both Heroes on lit squares before the shared 2:00 deadline.";
                        }
                        else
                        {
                            const auto& opponent = boardSnapshot.players[
                                static_cast<std::size_t>((me == 1 ? 2 : 1) - 1)];
                            stepHeading = "WIN THE MATCH";
                            stepBody = "Defeat " +
                                std::to_string(opponent.heroesAlive) +
                                " enemy Heroes or outlast their clock. Double-click or use I to inspect.";
                        }
                    }
                    else
                    {
                        stepHeading = "BREAK THROUGH";
                        stepBody = "Drag a unit to a lit square to move, or onto an enemy to attack. Then End Turn. " +
                            std::to_string(authoritativeStoryEnemyProgress(mission).remaining) +
                            " enemies remain.";
                    }
                    break;
                case StoryObjectiveKind::Scripted:
                    break;
                case StoryObjectiveKind::StoryOnly:
                case StoryObjectiveKind::Legacy:
                    stepHeading = "MISSION GOAL";
                    stepBody = std::string(mission.objective);
                    break;
                }
            }
            const bool openCombat = openObjective && !mission.standardMatch &&
                (mission.objectiveSpec.kind == StoryObjectiveKind::DefeatAllEnemies ||
                 mission.objectiveSpec.kind == StoryObjectiveKind::DefeatRole);
            if (openCombat)
            {
                if (boardSnapshot.activePlayer != me)
                {
                    stepHeading = "HOLD THE LINE";
                    stepBody = "Wait for the enemy to finish its turn.";
                }
                else if (boardSnapshot.relentlessPieceId != 0)
                {
                    stepHeading = "KEEP GOING";
                    stepBody = "This unit can act again. Choose another lit target or use End Turn.";
                }
                else if (mine.pieceActionUsedThisTurn && boardSnapshot.hand.empty())
                {
                    stepHeading = "END YOUR TURN";
                    stepBody = "Choose End Turn. You can move or attack again on your next turn.";
                }
                else
                {
                    stepHeading = mission.objectiveSpec.kind == StoryObjectiveKind::DefeatRole
                        ? "DEFEAT THE TARGET" : "BREAK THROUGH";
                    stepBody = storyKeyboardNavigationActive
                        ? "Press Enter to select a unit. Choose a lit target with the arrows and press Enter again. Then use End Turn. "
                        : "Drag a unit to a lit square to move, or onto a lit enemy to attack. Release, then End Turn. ";
                    stepBody += mission.objectiveSpec.kind == StoryObjectiveKind::DefeatAllEnemies
                        ? std::to_string(authoritativeStoryEnemyProgress(mission).remaining) + " enemies remain."
                        : "Defeat the marked enemy.";
                }
            }
            if (correctionInPlaque)
            {
                if (compactStoryPlaque) stepHeading = "TRY AGAIN";
                stepBody = storyCorrection;
            }
            const float bodyWidth = std::max(
                40.0f,
                plaqueRight - (compactStoryPlaque ? 10.0f : 16.0f) - storyBodyTextX);
            unsigned int headingSize = compactStoryPlaque ? 14u : 18u;
            sf::Text heading(font, stepHeading, headingSize);
            heading.setLetterSpacing(1.1f);
            const float headingWidth = std::max(
                40.0f,
                plaquePosition.x + plaqueSize.x -
                    (compactStoryPlaque ? 53.0f : 16.0f) - storyHeadingTextX);
            while (headingSize > 10u &&
                   heading.getLocalBounds().size.x > headingWidth)
            {
                heading.setCharacterSize(--headingSize);
            }
            heading.setFillColor(BoardParchment);
            if (heading.getLocalBounds().size.x > headingWidth)
            {
                heading.setScale({headingWidth / heading.getLocalBounds().size.x, 1.0f});
            }
            centerText(heading, {storyHeadingTextX + heading.getGlobalBounds().size.x * 0.5f,
                                 plaquePosition.y + (compactStoryPlaque ? 15.5f : 17.0f)});
            drawCrispText(window, heading);
            unsigned int bodySize = compactGameHud ? 16u : 14u;
            const float bodyY = plaquePosition.y + (compactStoryPlaque ? 26.0f : 28.0f);
            const float bodyHeight = plaquePosition.y + plaqueSize.y - 6.0f - bodyY;
            auto lines = wrapText(font, stepBody, bodySize, bodyWidth, TextWrap::Paragraph);
            // Leave at least a pixel between lines even for the densest guided
            // instructions. Use the spare height for leading on shorter steps.
            const auto minimumHeight = [&]() {
                return static_cast<float>(lines.size()) * (static_cast<float>(bodySize) + 1.0f);
            };
            while (bodySize > 13u && minimumHeight() > bodyHeight)
            {
                lines = wrapText(font, stepBody, --bodySize, bodyWidth, TextWrap::Paragraph);
            }
            if (minimumHeight() > bodyHeight + 0.5f)
            {
                if (captureRequest)
                {
                    failCaptureValidation("Capture layout error: Story instruction exceeds its reserved text bounds.");
                }
                // An unusually long runtime failure message must not cover the keyboard hints.
                lines.resize(static_cast<std::size_t>(bodyHeight / (static_cast<float>(bodySize) + 1.0f)));
                if (!lines.empty())
                {
                    lines.back() = elideToWidth(font, lines.back() + "...", bodySize, bodyWidth);
                }
            }
            const float linePitch = lines.size() > 1
                ? std::min(static_cast<float>(bodySize) + 3.0f,
                           (bodyHeight - bodySize) / static_cast<float>(lines.size() - 1))
                : 0.0f;
            for (std::size_t i = 0; i < lines.size(); ++i)
            {
                drawText(window, font, lines[i], bodySize,
                         {storyBodyTextX, bodyY + linePitch * static_cast<float>(i)},
                         correctionInPlaque ? sf::Color(255, 224, 210) : withAlpha(BoardParchmentMuted, 240));
            }
        }

        // ---- Hand -------------------------------------------------------------
        if (!drawStoryMode || showHand)
        {
            clampListOffset(gameHandOffset, boardSnapshot.hand.size(), VisibleGameHandCards);
            const std::size_t lastHandCard =
                std::min(boardSnapshot.hand.size(), gameHandOffset + VisibleGameHandCards);
            const std::size_t visibleHandCards = lastHandCard - gameHandOffset;
            std::optional<std::size_t> hoveredHandCard =
                gameDragActive ? std::nullopt : handCardAtPixel(currentPointer);
            if (!gameDragActive && drawStoryMode && storyKeyboardNavigationActive &&
                storyGameKeyboardFocus == StoryGameKeyboardFocus::Hand)
            {
                hoveredHandCard = storyKeyboardHandIndex;
            }
            const auto drawHandCard = [&](std::size_t i, bool hovered) {
                const std::size_t visibleIndex = i - gameHandOffset;
                const float x = gameHandCardX(visibleIndex, visibleHandCards);
                const game_data::GameCard& card = boardSnapshot.hand[i];
                const bool affordable = phase == game_data::Phase::HeroPlacement ||
                    (boardSnapshot.relentlessPieceId == 0 &&
                     (sandboxMode || card.cost <= mine.resources) &&
                     (sandboxMode || boardSnapshot.activePlayer == me) &&
                     phase == game_data::Phase::Playing &&
                     (sandboxMode || game_data::heroTraitsAllowCard(boardSnapshot.pieces, me, card)));
                drawGameCardFace(
                    {x, HandY - (hovered ? HandHoverLift : 0.0f)},
                    card,
                    selectedHandIndex && *selectedHandIndex == i,
                    affordable,
                    hovered || visibleIndex + 1 == visibleHandCards
                        ? HandCardWidth
                        : gameHandCardPitch(visibleHandCards));
            };
            for (std::size_t i = gameHandOffset; i < lastHandCard; ++i)
            {
                if (!hoveredHandCard || *hoveredHandCard != i)
                {
                    drawHandCard(i, false);
                }
            }
            if (hoveredHandCard && *hoveredHandCard >= gameHandOffset &&
                *hoveredHandCard < lastHandCard)
            {
                drawHandCard(*hoveredHandCard, true);
            }

            if (boardSnapshot.hand.empty())
            {
                sf::Text emptyHand(font, "No cards in hand", 13);
                emptyHand.setFillColor(withAlpha(BoardParchmentMuted, 168));
                centerText(
                    emptyHand,
                    {HandStartX + (HandRightX - HandStartX) * 0.5f,
                     HandY + HandCardHeight * 0.5f});
                drawCrispText(window, emptyHand);
            }
            else if (boardSnapshot.hand.size() > VisibleGameHandCards)
            {
                // Overflow chevrons instead of the "Cards 1-5/6" debug readout.
                const float handRight =
                    gameHandCardX(visibleHandCards - 1, visibleHandCards) +
                    HandCardWidth;
                const float arrowY = HandY + HandCardHeight * 0.5f;
                const auto drawChevron = [&](float centerX, bool pointsLeft, bool enabled) {
                    const sf::Color accent = enabled
                        ? withAlpha(BoardBrassBright, 236)
                        : withAlpha(BoardBrassDim, 150);
                    const float reach = pointsLeft ? -4.5f : 4.5f;
                    drawEdgeLine(
                        window, {centerX - reach, arrowY - 7.0f}, {centerX + reach, arrowY}, 2.2f,
                        accent);
                    drawEdgeLine(
                        window, {centerX - reach, arrowY + 7.0f}, {centerX + reach, arrowY}, 2.2f,
                        accent);
                };
                const float overflowX = handRight + (stackedStoryPiles() ? 12.0f : 30.0f);
                drawChevron(HandStartX - 8.0f, true, gameHandOffset > 0);
                drawChevron(overflowX, false, lastHandCard < boardSnapshot.hand.size());

                const std::size_t hidden = boardSnapshot.hand.size() - (lastHandCard - gameHandOffset);
                if (hidden > 0)
                {
                    sf::Text more(font, stackedStoryPiles() ? "+" + std::to_string(hidden)
                                                         : std::to_string(hidden) + " MORE", 10);
                    more.setFillColor(withAlpha(BoardParchmentMuted, 226));
                    centerText(more, {overflowX, arrowY + 18.0f});
                    drawCrispText(window, more);
                }
            }
        }

        if (gameDragActive)
        {
            if (gameDragKind == GameDragKind::HandCard && draggingHandIndex &&
                *draggingHandIndex < boardSnapshot.hand.size())
            {
                const game_data::GameCard& draggedCard = boardSnapshot.hand[*draggingHandIndex];
                const bool draggingHandOverTrash =
                    canDiscardHandCard(*draggingHandIndex) && isDiscardTrashCanAtPixel(gameDragCurrentPos);
                if ((draggedCard.type == "Unit" || draggedCard.type == "Hero") && !draggingHandOverTrash)
                {
                    sf::Vector2f anchor = gameDragCurrentPos;
                    sf::Vector2f baseCenter = gameDragCurrentPos;
                    sf::Vector2f healthBadgeCenter{
                        gameDragCurrentPos.x + (sandboxPlayer == 1 ? -34.0f : 34.0f) *
                            static_cast<float>(std::max(1, draggedCard.width)),
                        gameDragCurrentPos.y + 18.0f * static_cast<float>(std::max(1, draggedCard.height))};
                    float scale = 1.0f;
                    if (draggedHandSquare)
                    {
                        const BoardCellMetrics metrics =
                            drawnBoardCellMetrics(draggedHandSquare->first, draggedHandSquare->second);
                        anchor = boardFootprintAnchor(
                            draggedHandSquare->first,
                            draggedHandSquare->second,
                            draggedCard.width,
                            draggedCard.height,
                            boardSnapshot.yourPlayer);
                        baseCenter = boardFootprintCenter(
                            draggedHandSquare->first,
                            draggedHandSquare->second,
                            draggedCard.width,
                            draggedCard.height,
                            boardSnapshot.yourPlayer);
                        healthBadgeCenter = boardFootprintHealthBadgeCenter(
                            draggedHandSquare->first,
                            draggedHandSquare->second,
                            draggedCard.width,
                            draggedCard.height,
                            boardSnapshot.yourPlayer,
                            sandboxPlayer);
                        scale = metrics.depthScale;
                    }
                    drawCardPiecePreview(
                        draggedCard,
                        sandboxPlayer,
                        anchor,
                        baseCenter,
                        healthBadgeCenter,
                        scale,
                        draggedHandDropValid);
                }
                else
                {
                    const bool affordable = boardSnapshot.relentlessPieceId == 0 &&
                        (sandboxMode || draggedCard.cost <= mine.resources) &&
                        (sandboxMode || boardSnapshot.activePlayer == me) && phase == game_data::Phase::Playing &&
                        (sandboxMode || game_data::heroTraitsAllowCard(boardSnapshot.pieces, me, draggedCard));
                    drawGameCardFace(
                        {gameDragCurrentPos.x - HandCardWidth / 2.0f,
                         gameDragCurrentPos.y - HandCardHeight / 2.0f},
                        draggedCard,
                        true,
                        affordable,
                        HandCardWidth);
                }
            }
            else if (gameDragKind == GameDragKind::Piece && draggedPiece)
            {
                sf::Vector2f anchor = gameDragCurrentPos;
                sf::Vector2f baseCenter = gameDragCurrentPos;
                sf::Vector2f healthBadgeCenter{
                    gameDragCurrentPos.x + (draggedPiece->owner == 1 ? -34.0f : 34.0f) *
                        static_cast<float>(std::max(1, draggedPiece->width)),
                    gameDragCurrentPos.y + 18.0f * static_cast<float>(std::max(1, draggedPiece->height))};
                float scale = 1.0f;
                if (draggedPieceSquare)
                {
                    const BoardCellMetrics metrics =
                        drawnBoardCellMetrics(draggedPieceSquare->first, draggedPieceSquare->second);
                    anchor = boardFootprintAnchor(
                        draggedPieceSquare->first,
                        draggedPieceSquare->second,
                        draggedPiece->width,
                        draggedPiece->height,
                        boardSnapshot.yourPlayer);
                    baseCenter = boardFootprintCenter(
                        draggedPieceSquare->first,
                        draggedPieceSquare->second,
                        draggedPiece->width,
                        draggedPiece->height,
                        boardSnapshot.yourPlayer);
                    healthBadgeCenter = boardFootprintHealthBadgeCenter(
                        draggedPieceSquare->first,
                        draggedPieceSquare->second,
                        draggedPiece->width,
                        draggedPiece->height,
                        boardSnapshot.yourPlayer,
                        draggedPiece->owner);
                    scale = metrics.depthScale;
                }
                const sf::Color tint = draggedPieceDropValid
                    ? sf::Color(255, 255, 255, 220)
                    : sf::Color(220, 120, 110, 190);
                drawPieceBase(
                    window,
                    baseCenter,
                    scale,
                    draggedPiece->owner,
                    false,
                    static_cast<float>(draggedPiece->width),
                    static_cast<float>(draggedPiece->height),
                    pieceBaseArtworkFor(
                        draggedPiece->owner,
                        draggedPiece->width,
                        draggedPiece->height),
                    rarityGemArtworkFor(draggedPiece->name));
                drawPieceSelectionRing(
                    window,
                    baseCenter,
                    scale,
                    0.7f,
                    draggedPieceDropValid ? BoardBrassBright : sf::Color(232, 104, 92),
                    static_cast<float>(draggedPiece->width),
                    static_cast<float>(draggedPiece->height));
                const bool drewPiece = drawPieceVisual(
                    pieceTokenPath(*draggedPiece),
                    pieceWalkAnimPath(*draggedPiece),
                    "",
                    pieceBasePath(*draggedPiece),
                    draggedPiece->owner == 2,
                    draggedPiece->walkAnimFrames,
                    1,
                    anchor,
                    scale,
                    tint,
                    -1,
                    -1,
                    draggedPiece->width,
                    draggedPiece->height);
                if (!drewPiece)
                {
                    drawPieceCameo(
                        anchor, scale, draggedPiece->owner, draggedPiece->imagePath, tint);
                }

                drawPieceHealthBadge(
                    window,
                    healthBadgeCenter,
                    scale,
                    draggedPiece->health,
                    draggedPiece->owner,
                    false,
                    font,
                    draggedPiece->isHero);
            }
        }

        if (drawStoryMode)
        {
            if (storyResultAction || pendingCardChoices().empty())
            {
                drawPiecePopup();
            }
            else
            {
                drawForesightChoices();
            }
            return;
        }

        // Game-over banner.
        if (phase == game_data::Phase::GameOver)
        {
            const bool victory = boardSnapshot.winner == me;
            const sf::Color accent = victory ? sf::Color(146, 232, 166) : sf::Color(233, 128, 106);
            const sf::Color accentDeep = victory ? sf::Color(28, 74, 44) : sf::Color(84, 32, 24);

            // Dim the battlefield so the result reads as a modal.
            sf::RectangleShape overlay({ui_canvas::Width, ui_canvas::Height});
            overlay.setPosition({ui_canvas::Left, 0.0f});
            overlay.setFillColor(sf::Color(5, 8, 9, 196));
            window.draw(overlay);

            // Halo in the result colour. Three discrete circles left visible
            // banding rings, so this stacks many faint layers instead.
            drawSoftEllipse(window, {400.0f, 262.0f}, 108.0f, 96.0f, withAlpha(accent, 34), 16);

            // The campaign already has its own result and return prompt.
            // Coin totals fit the value column. Status messages need the full
            // width, including any explanation sent with a failed result.
            std::string reward = conquestBattleMode ? std::string{} : gameRewardText;
            static constexpr std::string_view RewardPrefix = "Reward:";
            if (reward.starts_with(RewardPrefix))
            {
                reward.erase(0, RewardPrefix.size());
                reward.erase(0, reward.find_first_not_of(' '));
            }
            const bool failure = gameResultReceived && !gameResultSuccess;
            const float panelWidth = failure && !reward.empty() ? 380.0f : 296.0f;
            const float messageWidth = panelWidth - 52.0f;
            std::vector<std::string> rewardLines;
            if (reward.find('\n') != std::string::npos ||
                sf::Text(font, reward, 16).getLocalBounds().size.x > 150.0f)
            {
                rewardLines = wrapText(font, reward, 14, messageWidth);
                if (rewardLines.size() > 4)
                {
                    rewardLines.resize(4);
                    rewardLines.back() += "...";
                }
            }
            const float extraHeight = rewardLines.empty()
                ? 0.0f : 18.0f * static_cast<float>(rewardLines.size() - 1);
            const sf::Vector2f panelPosition{400.0f - panelWidth * 0.5f, 186.0f};
            const sf::Vector2f panelSize{panelWidth, 176.0f + extraHeight};
            drawPanel(window, panelPosition, panelSize);

            // Header plate straddles the panel's top edge and carries the result color.
            drawBeveledPlate(
                window,
                {278.0f, 162.0f},
                {244.0f, 56.0f},
                victory ? sf::Color(17, 34, 24, 250) : sf::Color(38, 19, 16, 250),
                accent,
                true,
                14.0f);

            const std::string result = victory ? "VICTORY" : "DEFEAT";
            sf::Text titleShadow(font, result, 32);
            titleShadow.setLetterSpacing(1.5f);
            titleShadow.setFillColor(sf::Color(0, 0, 0, 200));
            centerText(titleShadow, {401.5f, 192.0f});
            drawCrispText(window, titleShadow);
            sf::Text titleText(font, result, 32);
            titleText.setLetterSpacing(1.5f);
            titleText.setFillColor(accent);
            titleText.setOutlineThickness(1.5f);
            titleText.setOutlineColor(accentDeep);
            centerText(titleText, {400.0f, 190.0f});
            drawCrispText(window, titleText);

            drawSeparatorRule(window, {310.0f, 236.0f}, 180.0f);

            // Result figures, laid out as labelled rows rather than a stack of
            // loose centred sentences with dead space between them.
            const auto drawResultRow = [&](float y,
                                           const std::string& caption,
                                           const std::string& value,
                                           sf::Color valueColor) {
                sf::Text captionText(font, caption, 11);
                captionText.setLetterSpacing(1.2f);
                captionText.setFillColor(BoardParchmentMuted);
                captionText.setPosition({panelPosition.x + 26.0f, y - 2.0f});
                drawCrispText(window, captionText);

                sf::Text valueText(font, value, 16);
                valueText.setFillColor(valueColor);
                sf::FloatRect bounds = valueText.getLocalBounds();
                valueText.setPosition({
                    panelPosition.x + panelSize.x - 26.0f - (bounds.position.x + bounds.size.x),
                    y - 5.0f});
                drawCrispText(window, valueText);
            };

            const float resultY = reward.empty() ? 266.0f : 254.0f;
            if (conquestBattleMode)
            {
                drawResultRow(resultY, "CAMPAIGN", "Battle resolved", BoardParchment);
            }
            else if (gameResultReceived && gameResultSuccess)
            {
                drawResultRow(
                    resultY,
                    "RATING",
                    std::string(gameRatingChange >= 0 ? "+" : "") + std::to_string(gameRatingChange),
                    gameRatingChange >= 0 ? sf::Color(146, 232, 166) : sf::Color(233, 128, 106));
            }
            else
            {
                drawResultRow(
                    resultY,
                    "RATING",
                    gameResultReceived ? "Unavailable" : "Pending...",
                    withAlpha(BoardParchmentMuted, 226));
            }
            if (!rewardLines.empty())
            {
                float y = 288.0f;
                for (const auto& line : rewardLines)
                {
                    drawCenteredText(window, font, elideToWidth(font, line, 14, messageWidth),
                        14, {400.0f, y}, failure ? palette::DangerBright : BoardBrassBright);
                    y += 18.0f;
                }
            }
            else if (!reward.empty())
            {
                drawResultRow(282.0f, "REWARD", reward, BoardBrassBright);
            }

            drawSeparatorRule(window, {310.0f, 312.0f + extraHeight}, 180.0f);

            const std::string returnAction = conquestBattleMode
                ? "Press Map to return to the campaign."
                : ((sandboxMode || phase == game_data::Phase::GameOver)
                    ? "Press Leave to return."
                    : "Press Resign to return.");
            sf::Text hintLine(font, returnAction, 12);
            hintLine.setFillColor(withAlpha(BoardParchmentMuted, 200));
            centerText(hintLine, {400.0f, 336.0f + extraHeight});
            drawCrispText(window, hintLine);

            // Keep the exit action bright above the dimmed battlefield.
            leaveGameButton.draw(window);
        }

        if (boardSnapshot.foresightChoices.empty() &&
            boardSnapshot.raiseUndeadChoices.empty() && !boardSnapshot.swapChoicePending)

        {
            drawPiecePopup();
        }
        else
        {
            drawForesightChoices();
        }
    };
