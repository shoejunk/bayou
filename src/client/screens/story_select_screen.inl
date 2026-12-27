    auto drawStorySelect = [&]() {
        storyBlackthornButton.setFocused(
            storyKeyboardNavigationActive && !storySpoilerConfirmationVisible &&
            storySelectKeyboardFocus == 0);
        storyMirewatchButton.setFocused(
            storyKeyboardNavigationActive && !storySpoilerConfirmationVisible &&
            storySelectKeyboardFocus == 1);
        storySeelieButton.setFocused(
            storyKeyboardNavigationActive && !storySpoilerConfirmationVisible &&
            storySelectKeyboardFocus == 2);
        storySelectBackButton.setFocused(
            storyKeyboardNavigationActive && !storySpoilerConfirmationVisible &&
            storySelectKeyboardFocus == 3);
        drawTitlePlaque(window, font, "Choose a Story", {400.0f, 50.0f}, {430.0f, 56.0f});
        drawCenteredText(
            window,
            font,
            "New here? Start with Mirewatch. Each story saves your progress. Contains injury, war, and death.",
            type::Caption,
            {400.0f, 94.0f},
            palette::InkMuted);

        const auto drawCampaign = [&](StoryCampaign campaign,
                                      sf::Vector2f position,
                                      sf::Color accent,
                                      std::string_view artPath,
                                      std::string_view summary,
                                      Button& button) {
            constexpr sf::Vector2f panelSize{224.0f, 410.0f};
            drawBeveledPlate(
                window,
                position,
                panelSize,
                sf::Color(20, 29, 29, 246),
                campaign == StoryCampaign::Mirewatch ? palette::SteelBright : palette::Steel,
                campaign == StoryCampaign::Mirewatch,
                8.0f);

            if (sf::Texture* art = textures.load(std::string(artPath)))
            {
                drawContainSprite(
                    window,
                    *art,
                    {{position.x + 16.0f, position.y + 16.0f}, {192.0f, 112.0f}});
            }

            // Keep the illustration clear while giving all story copy a stable,
            // high-contrast surface over the shared menu backdrop.
            sf::RectangleShape storyBody({200.0f, 222.0f});
            storyBody.setPosition(position + sf::Vector2f(12.0f, 132.0f));
            storyBody.setFillColor(sf::Color(8, 14, 17, 252));
            window.draw(storyBody);

            drawWrappedText(
                window,
                gloomthornFontLoaded ? gloomthornFont : font,
                campaign == StoryCampaign::Mirewatch
                    ? "Mirewatch" : std::string(storyCampaignName(campaign)),
                23,
                position + sf::Vector2f(18.0f, 140.0f),
                palette::Ink,
                188.0f,
                4.0f);
            drawWrappedText(
                window,
                font,
                std::string(summary),
                14,
                position + sf::Vector2f(18.0f, 213.0f),
                sf::Color(220, 225, 216),
                188.0f,
                4.0f);
            if (campaign == StoryCampaign::Mirewatch)
            {
                drawBeveledPlate(
                    window,
                    position + sf::Vector2f(18.0f, 180.0f),
                    {188.0f, 25.0f},
                    sf::Color(18, 54, 45, 248),
                    accent,
                    true,
                    6.0f);
                drawCenteredText(
                    window,
                    font,
                    "START HERE - RECOMMENDED",
                    11,
                    position + sf::Vector2f(112.0f, 192.5f),
                    sf::Color(225, 255, 238));
            }
            else
            {
                const std::string pathLabel = campaign == StoryCampaign::Seelie
                    ? "SEQUEL - STORY SPOILERS"
                    : "THE SAME RESCUE";
                drawText(
                    window,
                    font,
                    pathLabel,
                    11,
                    position + sf::Vector2f(18.0f, 184.0f),
                    sf::Color(184, 194, 190),
                    188.0f);
            }

            drawSeparatorRule(
                window,
                {position.x + 18.0f, position.y + 300.0f},
                panelSize.x - 40.0f,
                false);

            const int completed = storyCampaignProgress[storyProgressIndex(campaign)];
            const int missionCount = static_cast<int>(storyMissions(campaign).size());
            const std::string progress = completed >= storyNarrativeEntryCount(campaign)
                ? "Story ending reached"
                : completed == 0
                    ? (campaign == StoryCampaign::Mirewatch
                        ? "First battle ready"
                        : campaign == StoryCampaign::Seelie
                            ? "Free the captive"
                            : "First mission ready")
                    : "Entry " + std::to_string(completed + 1) + " ready";
            drawText(
                window,
                font,
                progress,
                type::Body,
                position + sf::Vector2f(18.0f, 311.0f),
                accent,
                panelSize.x - 44.0f);
            drawText(
                window,
                font,
                std::to_string(completed) + " / " + std::to_string(missionCount) + " entries reached",
                type::Caption,
                position + sf::Vector2f(18.0f, 334.0f),
                sf::Color(184, 194, 190),
                panelSize.x - 44.0f);

            button.setLabel(campaign == StoryCampaign::Blackthorn
                ? "Play Blackthorn"
                : campaign == StoryCampaign::Mirewatch
                    ? "Play Mirewatch"
                    : "Play Seelie");
            button.draw(window, animationTime);
        };

        drawCampaign(
            StoryCampaign::Blackthorn,
            {32.0f, 112.0f},
            sf::Color(207, 151, 69),
            "cards/Mog.png",
            "Mog guards the people Reed came to free. Play her side of the rescue.",
            storyBlackthornButton);
        drawCampaign(
            StoryCampaign::Mirewatch,
            {288.0f, 112.0f},
            sf::Color(103, 188, 153),
            "cards/reedBaelstone.png",
            "Play as Reed. Escape the gators, find the missing workers, and lead them out of Blackthorn's camp.",
            storyMirewatchButton);
        drawCampaign(
            StoryCampaign::Seelie,
            {544.0f, 112.0f},
            sf::Color(160, 139, 224),
            "cards/princeVesper.png",
            "Help Vesper free Caltheriel from a cage of light. Then help a city fight back.",
            storySeelieButton);

        storySelectBackButton.draw(window, animationTime);
        if (messageText.getString().isEmpty())
        {
            drawKeyboardHintBar(window, font, "ARROWS/TAB: MOVE  |  ENTER: CHOOSE  |  ESC: BACK",
                {466.0f, 557.0f}, 352.0f);
        }
        else
        {
            drawMenuNotice({466.0f, 557.0f}, 540.0f);
        }

        if (storySpoilerConfirmationVisible)
        {
            storySpoilerMirewatchButton.setFocused(
                storyKeyboardNavigationActive && storySpoilerKeyboardFocus == 0);
            storySpoilerContinueButton.setFocused(
                storyKeyboardNavigationActive && storySpoilerKeyboardFocus == 1);

            sf::RectangleShape overlay({ui_canvas::Width, ui_canvas::Height});
            overlay.setPosition({ui_canvas::Left, 0.0f});
            overlay.setFillColor(sf::Color(0, 0, 0, 190));
            window.draw(overlay);
            drawPanel(window, {174.0f, 154.0f}, {452.0f, 304.0f});
            drawCenteredText(
                window,
                font,
                "Seelie Spoiler Warning",
                28,
                {400.0f, 196.0f},
                sf::Color(248, 224, 172));
            drawWrappedText(
                window,
                font,
                "Seelie starts after Mirewatch. It reveals how that story ends.",
                17,
                {210.0f, 232.0f},
                sf::Color(236, 226, 203),
                380.0f,
                5.0f);
            drawWrappedText(
                window,
                font,
                "Play Mirewatch first to follow the story from the start, or begin Seelie now.",
                15,
                {210.0f, 304.0f},
                sf::Color(190, 198, 214),
                380.0f,
                4.0f);
            storySpoilerMirewatchButton.draw(window, animationTime);
            storySpoilerContinueButton.draw(window, animationTime);
            drawKeyboardHintBar(
                window,
                font,
                "TAB/ARROWS: CHOOSE  |  ENTER: CONFIRM  |  ESC: MIREWATCH",
                {400.0f, 440.0f},
                400.0f);
        }
    };
