    auto drawDeckEditorCardPopup = [&]() {
        if (!inspectedDeckEditorCardTitle)
        {
            return;
        }
        clearUiHoverTargets();

        const card_data::Card* card = cardByTitle(*inspectedDeckEditorCardTitle);
        if (!card)
        {
            card = cardInAllLibraryByTitle(*inspectedDeckEditorCardTitle);
        }
        if (!card)
        {
            inspectedDeckEditorCardTitle.reset();
            inspectedDeckEditorCardScroll = 0.0f;
            return;
        }

        const auto layout = layoutDeckCardPopup(*card);
        const DetailRows& details = layout.details;
        const bool hero = game_data::isHeroCard(*card);

        sf::RectangleShape overlay({ui_canvas::Width, ui_canvas::Height});
        overlay.setPosition({ui_canvas::Left, 0.0f});
        overlay.setFillColor(sf::Color(0, 0, 0, 186));
        window.draw(overlay);

        drawPanel(window, {CardPopupX, CardPopupY}, {CardPopupWidth, CardPopupHeight});

        // The card as an object, not a list of fields with a thumbnail beside it.
        drawCardFace(
            collectionUi,
            {{CardPopupFaceX, CardPopupFaceY}, {CardPopupFaceWidth, CardPopupFaceHeight}},
            *card,
            cardRarityLabel(*card),
            cardRarityColor(*card),
            std::string());

        // Right column with the rarity and ownership badges.
        sf::Font& rarityFont = gloomthornFontLoaded ? gloomthornFont : font;
        const auto heading = cardRarityLabel(*card) + (hero ? " Hero" : " " + card->type);
        sf::Text rarity(rarityFont, elideToWidth(rarityFont, heading, 19, CardPopupStatsWidth), 19);
        rarity.setPosition({CardPopupStatsX, CardPopupFaceY + 4.0f});
        rarity.setFillColor(cardRarityColor(*card));
        drawCrispText(window, rarity);
        drawInnerRule(collectionUi, {CardPopupStatsX, CardPopupBadgesY - 12.0f}, CardPopupStatsWidth);

        const int limit = game_data::cardDeckLimit(*card);
        const int inDeck = deckCopies(card->title);
        const auto statBadge = [&](sf::Vector2f position, const std::string& label,
                                   const std::string& value, sf::Color color) {
            drawBeveledPlate(
                window,
                position,
                {84.0f, 38.0f},
                sf::Color(12, 17, 18, 240),
                withAlpha(color, 190),
                false,
                5.0f);
            drawCenteredText(window, font, label, 10, position + sf::Vector2f(42.0f, 10.0f), palette::InkMuted);
            drawCenteredText(window, font, elideToWidth(font, value, 15, 68.0f), 15,
                position + sf::Vector2f(42.0f, 26.0f), color);
        };
        statBadge({CardPopupStatsX, CardPopupBadgesY}, "OWNED",
                  std::to_string(ownedCopies(card->title)), palette::BrassPale);
        statBadge({CardPopupStatsX + 92.0f, CardPopupBadgesY}, "IN DECK",
                  std::to_string(inDeck) + " / " + std::to_string(limit),
                  inDeck >= limit ? palette::BrassPale : palette::Muted);

        if (!layout.traits.chips.empty())
        {
            drawCaption(collectionUi, {CardPopupStatsX, CardPopupTraitsY}, "TRAITS");
            drawTraitChips(collectionUi, {CardPopupStatsX, CardPopupTraitsY + 17.0f}, layout.traits);
        }
        if (!layout.keywords.empty())
        {
            drawCaption(collectionUi, {CardPopupStatsX, layout.keywordsY}, "KEYWORDS");
            drawText(window, font, layout.keywords, 12, {CardPopupStatsX, layout.keywordsY + 15.0f}, palette::Muted);
        }
        if (!layout.passives.empty())
        {
            drawCaption(collectionUi, {CardPopupStatsX, layout.passivesY}, "PASSIVES");
            drawText(window, font, layout.passives, 12,
                {CardPopupStatsX, layout.passivesY + 15.0f}, sf::Color(195, 167, 235));
        }
        if (!layout.rules.empty())
        {
            drawCaption(collectionUi, {CardPopupStatsX, layout.rulesY}, "RULES");
            float y = layout.rulesY + 15.0f;
            for (const auto& line : layout.rules)
            {
                drawText(window, font, line, 12, {CardPopupStatsX, y}, palette::Ink, CardPopupStatsWidth);
                y += 15.0f;
            }
        }

        const float maxScroll = deckEditorAbilityMaxScroll(details);
        inspectedDeckEditorCardScroll = std::clamp(inspectedDeckEditorCardScroll, 0.0f, maxScroll);

        drawCaption(collectionUi, {CardPopupAbilitiesX, CardPopupAbilitiesY - 16.0f}, "ABILITIES & DETAILS");
        if (maxScroll > 0.0f)
        {
            sf::Text hint(font, "SCROLL: WHEEL OR UP / DOWN", 11);
            hint.setFillColor(palette::SteelBright);
            hint.setPosition({CardPopupAbilitiesX + CardPopupAbilitiesWidth - hint.getLocalBounds().size.x,
                              CardPopupAbilitiesY - 16.0f});
            drawCrispText(window, hint);
        }
        drawBeveledPlate(
            window,
            {CardPopupAbilitiesX, CardPopupAbilitiesY},
            {CardPopupAbilitiesWidth, CardPopupAbilitiesHeight},
            sf::Color(8, 14, 15, 168),
            sf::Color(67, 84, 92, 170),
            false,
            6.0f);

        std::optional<DetailTooltip> detailTooltip;
        if (details.empty())
        {
            drawText(window, font, "This card has no activated abilities.", 12,
                     {CardPopupAbilitiesX + 20.0f, CardPopupAbilitiesY + 14.0f},
                     palette::MutedDim, CardPopupAbilitiesWidth - 40.0f);
        }
        else
        {
            // The old clip view built its viewport as a fraction of the whole
            // window, but the logical view is letterboxed inside that window, so
            // every row landed outside the box it was meant to be clipped to.
            // Composing with the base viewport puts it back, and keeping the view
            // rect anchored at the abilities box lets the shared ability renderer
            // draw into this larger viewport at 1:1 with no horizontal squeeze.
            const sf::View previousView = window.getView();
            const sf::FloatRect baseViewport = previousView.getViewport();
            const sf::Vector2f baseSize = previousView.getSize();
            const sf::Vector2f baseTopLeft = previousView.getCenter() - baseSize * 0.5f;

            sf::View abilityView(sf::FloatRect(
                {CardPopupAbilitiesX, CardPopupAbilitiesY + inspectedDeckEditorCardScroll},
                {CardPopupAbilitiesWidth, CardPopupAbilitiesHeight}));
            abilityView.setViewport(sf::FloatRect(
                {baseViewport.position.x +
                     (CardPopupAbilitiesX - baseTopLeft.x) / baseSize.x * baseViewport.size.x,
                 baseViewport.position.y +
                     (CardPopupAbilitiesY - baseTopLeft.y) / baseSize.y * baseViewport.size.y},
                {CardPopupAbilitiesWidth / baseSize.x * baseViewport.size.x,
                 CardPopupAbilitiesHeight / baseSize.y * baseViewport.size.y}));
            window.setView(abilityView);

            std::optional<sf::Vector2f> detailPointer;
            const sf::Vector2f pointer = collectionPointer();
            if (isInsideRect(
                    pointer,
                    CardPopupAbilitiesX,
                    CardPopupAbilitiesY,
                    CardPopupAbilitiesWidth,
                    CardPopupAbilitiesHeight))
            {
                detailPointer = pointer + sf::Vector2f(0.0f, inspectedDeckEditorCardScroll);
            }
            detailTooltip = layoutDetailRows(details, CardPopupAbilitiesWidth,
                DetailViewport{{CardPopupAbilitiesX, CardPopupAbilitiesY}, detailPointer, 6.0f}).hoveredTooltip;

            window.setView(previousView);
        }

        if (maxScroll > 0.0f)
        {
            const float trackX = CardPopupAbilitiesX + CardPopupAbilitiesWidth - 8.0f;
            sf::RectangleShape track({3.0f, CardPopupAbilitiesHeight - 12.0f});
            track.setPosition({trackX, CardPopupAbilitiesY + 6.0f});
            track.setFillColor(sf::Color(0, 0, 0, 170));
            window.draw(track);

            const float thumbHeight = std::max(
                20.0f,
                track.getSize().y * (CardPopupAbilitiesHeight / (CardPopupAbilitiesHeight + maxScroll)));
            sf::RectangleShape thumb({3.0f, thumbHeight});
            thumb.setPosition({
                trackX,
                track.getPosition().y +
                    (track.getSize().y - thumbHeight) * (inspectedDeckEditorCardScroll / maxScroll)});
            thumb.setFillColor(sf::Color(147, 174, 184, 225));
            window.draw(thumb);
        }

        closeDeckCardPopupButton.draw(window);
        if (captureRequest && captureValidationScreen == "deck-editor-popup-tooltip" &&
            (!detailTooltip || detailTooltip->title != "Ranged path"))
            failCaptureValidation("The deck inspector did not expose its modifier tooltip.");
        drawDetailTooltip(detailTooltip);
    };
