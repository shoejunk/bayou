    const auto storyPieceArtBounds = [&](const game_data::Piece& piece, int viewer) {
        auto cell = boardCellMetricsForViewer(piece.row, piece.column, viewer);
        sf::Vector2f anchor = boardFootprintAnchor(
            piece.row, piece.column, piece.width, piece.height, viewer);
        float depth = cell.depthScale;
        if (const auto move = pieceMoveAnimations.find(piece.id); move != pieceMoveAnimations.end())
        {
            const float t = std::clamp((animationTime - move->second.startTime) / move->second.duration, 0.0f, 1.0f);
            const auto from = boardFootprintAnchor(move->second.fromRow, move->second.fromColumn,
                piece.width, piece.height, viewer);
            const auto fromCell = boardCellMetricsForViewer(move->second.fromRow, move->second.fromColumn, viewer);
            anchor = from + (anchor - from) * t;
            depth = fromCell.depthScale + (depth - fromCell.depthScale) * t;
        }
        const auto& tokenPath = game_data::pieceTokenPathForState(piece);
        const auto target = pieceVisualTarget(tokenPath, anchor, depth,
            piece.owner == 2, piece.width, piece.height);
        const auto visibleBounds = [&](const std::string& path, int frames,
                                        bool animated) -> std::optional<sf::FloatRect> {
            if (path.empty()) return std::nullopt;
            sf::Texture* texture = animated ? walkAnimTexture(path) : textures.load(path);
            if (!texture) return std::nullopt;
            const auto dimensions = texture->getSize();
            const unsigned int declaredFrameCount =
                static_cast<unsigned int>(std::max(1, frames));
            const bool hasSquareCells = animated && dimensions.y > 0 &&
                dimensions.x % dimensions.y == 0;
            const unsigned int frameCount = hasSquareCells
                ? std::max(1u, dimensions.x / dimensions.y)
                : declaredFrameCount;
            const unsigned int frameWidth = hasSquareCells
                ? dimensions.y
                : dimensions.x / frameCount;
            if (frameWidth == 0 || dimensions.y == 0) return std::nullopt;
            const bool usesLogicalFrameSize = hasSquareCells &&
                static_cast<float>(dimensions.y) > AnimationLogicalFrameSize;
            const float sourceWidth = usesLogicalFrameSize
                ? AnimationLogicalFrameSize
                : static_cast<float>(frameWidth);
            const float sourceHeight = usesLogicalFrameSize
                ? AnimationLogicalFrameSize
                : static_cast<float>(dimensions.y);
            const float scale = std::min(
                target.size.x / sourceWidth,
                target.size.y / sourceHeight);
            const sf::Vector2f fitted{frameWidth * scale, dimensions.y * scale};
            const auto visible = visibleFrameBounds(path, *texture, frameCount);
            const float x = piece.owner == 2
                ? static_cast<float>(frameWidth) - visible.position.x - visible.size.x
                : static_cast<float>(visible.position.x);
            return sf::FloatRect{target.position + (target.size - fitted) * 0.5f +
                sf::Vector2f{x * scale - 4.0f, visible.position.y * scale - 4.0f},
                {visible.size.x * scale + 8.0f, visible.size.y * scale + 8.0f}};
        };
        auto bounds = visibleBounds(tokenPath, 1, false);
        const auto include = [&](const std::optional<sf::FloatRect>& other) {
            if (!other) return;
            if (!bounds) { bounds = other; return; }
            const sf::Vector2f topLeft{std::min(bounds->position.x, other->position.x),
                std::min(bounds->position.y, other->position.y)};
            const sf::Vector2f bottomRight{
                std::max(bounds->position.x + bounds->size.x, other->position.x + other->size.x),
                std::max(bounds->position.y + bounds->size.y, other->position.y + other->size.y)};
            bounds = sf::FloatRect{topLeft, bottomRight - topLeft};
        };
        if (!game_data::pieceUsesState1Token(piece))
            include(visibleBounds(piece.idleAnimPath, piece.idleAnimFrames, true));
        if (pieceMoveAnimations.contains(piece.id))
            include(visibleBounds(pieceWalkAnimPath(piece), piece.walkAnimFrames, true));
        return bounds.value_or(target);
    };

    // Keep the speaker visible and try alternate line breaks before covering
    // another figure. Measure the artwork once for all candidate bubble widths.
    struct StoryOverlaySpace
    {
        struct Obstacle { sf::FloatRect bounds; float weight; bool base = false; };
        sf::FloatRect safe;
        sf::Vector2f anchor{400.0f, 228.0f};
        std::vector<Obstacle> obstacles;

        // Prefer an entirely open space. If only a plinth is in the way,
        // try a different width at the same type size before accepting it.
        enum class Clearance { Occupied, BaseOnly, Open };

        struct Placement
        {
            sf::FloatRect bounds;
            float score = std::numeric_limits<float>::max();
            Clearance clearance = Clearance::Occupied;

            bool betterThan(const Placement& other) const
            {
                return clearance != other.clearance
                    ? clearance > other.clearance : score < other.score;
            }
        };

        Placement place(sf::Vector2f size) const
        {
            Placement best;
            if (size.x > safe.size.x || size.y > safe.size.y) return best;
            const auto limit = safe.position + safe.size - size;
            std::vector<float> xs{safe.position.x, limit.x, anchor.x - size.x * 0.5f,
                anchor.x + 40.0f, anchor.x - size.x - 40.0f};
            std::vector<float> ys{safe.position.y, limit.y,
                anchor.y - size.y - 22.0f, anchor.y + 42.0f};
            for (const auto& obstacle : obstacles)
            {
                const auto& rect = obstacle.bounds;
                xs.push_back(rect.position.x - size.x - 4.0f);
                xs.push_back(rect.position.x + rect.size.x + 4.0f);
                ys.push_back(rect.position.y - size.y - 4.0f);
                ys.push_back(rect.position.y + rect.size.y + 4.0f);
            }
            const auto constrain = [](std::vector<float>& positions, float low, float high) {
                for (auto& p : positions) p = std::clamp(p, low, high);
                std::sort(positions.begin(), positions.end());
                positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
            };
            constrain(xs, safe.position.x, limit.x);
            constrain(ys, safe.position.y, limit.y);
            for (float x : xs) for (float y : ys)
            {
                const auto offset = sf::Vector2f{x, y} + size * 0.5f - anchor;
                Placement candidate{{{x, y}, size},
                    std::abs(offset.x) + std::abs(offset.y), Clearance::Open};
                for (const auto& [rect, weight, base] : obstacles)
                {
                    if (!candidate.betterThan(best)) break;
                    if (const auto overlap = candidate.bounds.findIntersection(rect))
                    {
                        candidate.score += overlap->size.x * overlap->size.y * weight;
                        candidate.clearance = std::min(candidate.clearance,
                            base ? Clearance::BaseOnly : Clearance::Occupied);
                    }
                }
                if (candidate.betterThan(best)) best = candidate;
            }
            return best;
        }
    };

    const auto storyOverlaySpace = [&](std::span<const game_data::Piece> pieces,
                                       std::optional<int> speakerId, int viewer,
                                       std::span<const HealthBadge> badges, bool detail = false) {
        // Dialogue hides the two player banners and can use the side margins.
        // Hover details leave both banners and the clock accessible.
        const float inset = detail ? (usesCompactGameHud(window) ? 20.0f : 64.0f)
            : 20.0f - (window.getView().getSize().x - ui_canvas::LegacyWidth) * 0.5f;
        StoryOverlaySpace space;
        space.safe = {{inset, 76.0f}, {800.0f - 2.0f * inset, 378.0f}};
        // In play a badge can be partway through a move, lunging or offset
        // to clear another unit. The briefing preview has only fixed pieces.
        const auto protectHealth = [&](sf::Vector2f center) {
            space.obstacles.push_back({{center - sf::Vector2f{15.0f, 18.0f}, {30.0f, 33.0f}}, 18.0f});
        };
        for (const auto& badge : badges) protectHealth(badge.center);
        for (const auto& piece : pieces)
        {
            const auto bounds = storyPieceArtBounds(piece, viewer);
            space.obstacles.push_back({bounds, speakerId == piece.id ? 100.0f : 10.0f});
            if (!detail && !pieceMoveAnimations.contains(piece.id))
            {
                // The painted plinth fills the width and about three quarters
                // of the height of the square base texture.
                const auto center = boardFootprintCenter(
                    piece.row, piece.column, piece.width, piece.height, viewer);
                const float side = PieceBaseArtworkCanvasWidth *
                    boardCellMetricsForViewer(piece.row, piece.column, viewer).depthScale;
                const sf::Vector2f size{side * piece.width, 0.75f * side * piece.height};
                space.obstacles.push_back({{center - size * 0.5f, size}, 0.2f, true});
            }
            if (badges.empty())
                protectHealth(boardFootprintHealthBadgeCenter(
                    piece.row, piece.column, piece.width, piece.height, viewer, piece.owner));
            else if (const auto attack = pieceAttackAnimations.find(piece.id);
                     attack != pieceAttackAnimations.end())
            {
                const auto& effect = attack->second;
                const auto impact = boardCellAnchor(boardCellMetricsForViewer(
                    effect.targetRow, effect.targetColumn, viewer));
                space.obstacles.push_back({{impact - sf::Vector2f{30.0f, 30.0f},
                                            {60.0f, 60.0f}}, 10.0f});
            }
            if (speakerId == piece.id)
                space.anchor = {bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + 18.0f};
        }
        if ((detail || !badges.empty()) && game_data::inBounds(storyTargetRow, storyTargetColumn))
        {
            const auto cell = boardCellMetricsForViewer(storyTargetRow, storyTargetColumn, viewer);
            space.obstacles.push_back({{{cell.corners[3].x, cell.corners[0].y},
                {cell.corners[2].x - cell.corners[3].x, cell.height}}, 18.0f});
        }
        return space;
    };

    const auto drawStorySpeechBubble = [&](const StoryPanel& panel,
                                           std::span<const game_data::Piece> pieces,
                                           int viewer, bool inGame = false,
                                           std::span<const HealthBadge> badges = {}) {
        const std::optional<int> speakerId = storySpeakingPiece(panel, pieces);
        const auto speaker = std::find_if(pieces.begin(), pieces.end(),
            [&](const auto& piece) { return speakerId == piece.id; });
        std::string portraitPath(panel.artPath);
        if (speaker != pieces.end() && !(portraitPath.starts_with("cards/") ||
            portraitPath.starts_with("characters/"))) portraitPath = speaker->imagePath;
        // A guide heading or narrator never borrows the face in its artwork.
        const bool portrait = !portraitPath.empty() && storyPanelHasCharacterSpeaker(panel) &&
            (portraitPath.starts_with("cards/") || portraitPath.starts_with("characters/"));
        const auto space = storyOverlaySpace(pieces, speakerId, viewer, badges);
        const std::string body(panel.text);
        unsigned int bodySize = 17;
        float headerHeight = portrait ? 62.0f : 43.0f;
        const auto textHeight = [&](float width, unsigned int size) {
            return static_cast<float>(wrapText(font, body, size, width - 36.0f, TextWrap::Paragraph).size()) *
                (static_cast<float>(size) + 4.0f);
        };
        StoryOverlaySpace::Placement best;
        using Clearance = StoryOverlaySpace::Clearance;
        const bool canDock = inGame && !portrait && !speakerId;
        for (const unsigned int size : {17u, 16u, 15u})
        {
            for (const float width : {354.0f, 306.0f, 406.0f, 266.0f, 474.0f,
                                      234.0f, 554.0f, 226.0f, 202.0f, 710.0f})
            {
                const auto fit = space.place({width, headerHeight + textHeight(width, size) + 14.0f});
                if (fit.betterThan(best))
                {
                    best = fit;
                    bodySize = size;
                }
                if (best.clearance == Clearance::Open) break;
            }
            if (best.clearance != Clearance::Occupied || canDock) break;
        }

        // A full practice board can have no gap at all. In that case use the
        // empty command bar for narration and leave the whole position readable.
        bool docked = false;
        if (best.clearance != Clearance::Open && canDock)
        {
            for (const unsigned int size : {17u, 16u, 15u})
            {
                if (textHeight(578.0f, size) > 63.0f) continue;
                docked = true;
                best.bounds = {{20.0f, 467.0f}, {578.0f, 103.0f}};
                headerHeight = 30.0f;
                bodySize = size;
                break;
            }
        }
        storySpeechBubbleBounds = best.bounds;
        const auto size = storySpeechBubbleBounds.size;
        const float bodyWidth = size.x - 36.0f;
        const auto position = storySpeechBubbleBounds.position;
        const sf::Color paper(245, 237, 216);
        const sf::Color edge(88, 71, 46);
        if (speaker != pieces.end())
        {
            const auto art = storyPieceArtBounds(*speaker, viewer);
            const sf::Vector2f center = position + size * 0.5f;
            const sf::Vector2f artCenter = art.position + art.size * 0.5f;
            sf::Vector2f tip{artCenter.x, center.y < artCenter.y ? art.position.y - 4.0f :
                art.position.y + art.size.y + 4.0f};
            if (center.x < art.position.x || center.x > art.position.x + art.size.x)
                tip = {center.x < artCenter.x ? art.position.x - 4.0f : art.position.x + art.size.x + 4.0f,
                    std::clamp(center.y, art.position.y, art.position.y + art.size.y)};
            sf::Vector2f base{std::clamp(tip.x, position.x + 18.0f, position.x + size.x - 18.0f),
                tip.y < center.y ? position.y + 2.0f : position.y + size.y - 2.0f};
            sf::Vector2f across{11.0f, 0.0f};
            if (tip.x < position.x || tip.x > position.x + size.x)
            {
                base = {tip.x < position.x ? position.x + 2.0f : position.x + size.x - 2.0f,
                    std::clamp(tip.y, position.y + 18.0f, position.y + size.y - 18.0f)};
                across = {0.0f, 11.0f};
            }
            const sf::Vector2f direction = tip - base;
            const float distance = std::sqrt(direction.x * direction.x + direction.y * direction.y);
            // A long leader can run through intervening pieces and target
            // squares. The portrait and selection ring still identify the
            // speaker when there is no clear path for a short pointer.
            const sf::Vector2f end = distance > 36.0f ? base + direction * (26.0f / distance) : tip;
            const sf::Vector2f left{std::min(base.x - across.x, tip.x), std::min(base.y - across.y, tip.y)};
            const sf::Vector2f right{std::max(base.x + across.x, tip.x), std::max(base.y + across.y, tip.y)};
            const sf::FloatRect path{left, right - left};
            if (distance > 5.0f && distance <= 72.0f &&
                std::none_of(space.obstacles.begin(), space.obstacles.end(),
                    [&](const auto& o) { return !o.base && path.findIntersection(o.bounds); }))
            {
                sf::ConvexShape tail(3);
                tail.setPoint(0, base - across); tail.setPoint(1, end); tail.setPoint(2, base + across);
                tail.setFillColor(paper); tail.setOutlineColor(edge); tail.setOutlineThickness(1.5f);
                window.draw(tail);
            }
            drawPieceSelectionRing(window, boardFootprintCenter(speaker->row, speaker->column,
                speaker->width, speaker->height, viewer),
                boardCellMetricsForViewer(speaker->row, speaker->column, viewer).depthScale,
                0.4f, BoardBrassBright, static_cast<float>(speaker->width),
                static_cast<float>(speaker->height));
        }
        // Soft corners and a quiet outline replace the large ornamental modal.
        sf::ConvexShape bubble(24);
        constexpr float radius = 13.0f;
        for (int corner = 0; corner < 4; ++corner)
        {
            const sf::Vector2f center = position + sf::Vector2f{
                corner == 0 || corner == 3 ? radius : size.x - radius,
                corner < 2 ? radius : size.y - radius};
            for (int step = 0; step < 6; ++step)
            {
                const float angle = (-180.0f + static_cast<float>(corner) * 90.0f +
                    static_cast<float>(step) * 18.0f) * Pi / 180.0f;
                bubble.setPoint(static_cast<std::size_t>(corner * 6 + step),
                    center + sf::Vector2f{std::cos(angle) * radius, std::sin(angle) * radius});
            }
        }
        bubble.setFillColor(sf::Color(0, 0, 0, 65)); bubble.move({3.0f, 4.0f}); window.draw(bubble);
        bubble.move({-3.0f, -4.0f}); bubble.setFillColor(paper);
        bubble.setOutlineColor(edge); bubble.setOutlineThickness(1.5f); window.draw(bubble);
        if (portrait)
            drawStorySpeakerPortraitInset("dialogue", portraitPath,
                position + sf::Vector2f{37.0f, 31.0f}, 25.0f);
        drawText(window, font, std::string(panel.speaker), 16,
            position + sf::Vector2f{portrait ? 72.0f : 18.0f, portrait ? 23.0f : docked ? 9.0f : 15.0f},
            sf::Color(103, 68, 29), portrait ? size.x - 90.0f : bodyWidth);
        if (docked && storyPopupPanels.size() > 1)
            drawCenteredText(window, font, std::to_string(storyPopupPage + 1) + " of " +
                std::to_string(storyPopupPanels.size()), 12, position + sf::Vector2f{534.0f, 18.0f}, edge);
        const auto lines = wrapText(font, body, bodySize, bodyWidth, TextWrap::Paragraph);
        float textBottom = position.y + headerHeight;
        for (const auto& line : lines)
        {
            drawText(window, font, line, bodySize, {position.x + 18.0f, textBottom}, sf::Color(33, 33, 29));
            textBottom += static_cast<float>(bodySize) + 4.0f;
        }
        if (captureRequest && (textBottom > position.y + size.y - 7.0f ||
            position.y + size.y > (docked ? 570.5f : 454.5f)))
            failCaptureValidation("Story speech bubble text exceeds its board-safe bounds.");
        if (captureRequest && !docked && best.clearance == Clearance::Occupied)
            failCaptureValidation("Story dialogue obscures a unit, health badge, or target square.");
        if (captureRequest && std::any_of(badges.begin(), badges.end(), [&](const HealthBadge& badge) {
                const sf::Vector2f inset{11.0f, 11.0f};
                return storySpeechBubbleBounds.findIntersection(
                    sf::FloatRect{badge.center - inset, inset * 2.0f}).has_value();
            }))
            failCaptureValidation("Story speech bubble covers a visible health badge.");
        return docked;
    };

    const auto drawStoryDialogueFooter = [&](bool docked) {
        const bool paged = storyPopupPanels.size() > 1;
        const bool finishing = storyCompleteAfterPopup && storyPopupPage + 1 >= storyPopupPanels.size();
        // With a single page, there is no Previous button or page navigation.
        // Keep the shortcut next to the action and leave the space under it clear.
        const std::string hint = std::string(paged ? "Click the bubble" : "Click the bubble or press Enter") +
            (finishing ? " to finish the mission." : " to continue.");
        if (!docked)
        {
            drawBeveledPlate(window, {18.0f, 514.0f}, {764.0f, paged ? 80.0f : 66.0f},
                sf::Color(12, 21, 21, 248), BoardBrassDim, false, 8.0f);
            drawText(window, font, hint, paged ? 14 : 16,
                {38.0f, paged ? 534.0f : 537.0f}, BoardParchment, paged ? 390.0f : 550.0f);
            if (paged)
                drawText(window, font, std::to_string(storyPopupPage + 1) + " of " +
                    std::to_string(storyPopupPanels.size()), 12,
                    {38.0f, 557.0f}, BoardParchmentMuted, 200.0f);
        }
        storyPopupPreviousButton.setPosition(docked ? sf::Vector2f{616.0f, 474.0f}
                                                    : sf::Vector2f{454.0f, 527.0f});
        storyPopupPreviousButton.setSize({146.0f, 40.0f});
        storyPopupContinueButton.setPosition({616.0f, 527.0f});
        storyPopupContinueButton.setSize({146.0f, 40.0f});
        storyPopupContinueButton.setLabel(finishing ? "Finish Mission" : "Continue");
        storyPopupContinueButton.setLabelSize(15);
        storyPopupPreviousButton.setLabelSize(15);
        if (storyPopupPage > 0) storyPopupPreviousButton.draw(window, animationTime);
        storyPopupContinueButton.draw(window, animationTime);
        if (paged)
            drawCenteredText(window, font,
                "LEFT/RIGHT: PAGE  |  TAB: BUTTON  |  ENTER: ACTIVATE", 12,
                {400.0f, 585.0f}, BoardParchmentMuted);
        else if (docked)
            drawCenteredText(window, font, hint, 14, {400.0f, 585.0f}, BoardParchment);
    };

    const StoryMission* cachedStorySceneMission = nullptr;
    std::size_t cachedStorySceneLibrarySize = 0;
    game_data::Snapshot storyScenePreview;
    const auto prepareStoryScenePreview = [&](const StoryMission& mission) {
        const std::size_t librarySize = allCardLibrary.size() + cardLibrary.size();
        if (cachedStorySceneMission == &mission && cachedStorySceneLibrarySize == librarySize) return;
        std::vector<game_data::GameCard> cards;
        for (std::string_view title : packagedStoryCardTitles())
            if (auto card = resolvedStoryCardNamed(title)) cards.push_back(std::move(*card));
        storyScenePreview = storyDialoguePreview(mission, cards);
        cachedStorySceneMission = &mission;
        cachedStorySceneLibrarySize = librarySize;
    };
