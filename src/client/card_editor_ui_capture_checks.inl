    // Offline regressions use the same SFML events as the interactive editor.
    bool runCaptureInteractionChecks(
        sf::RenderWindow& window,
        const std::vector<card_data::Card>& library,
        std::string& failure)
    {
        failure.clear();
        const auto check = [&](bool condition, const char* message) {
            if (!condition) failure = message;
            return condition;
        };
        const auto pixelAt = [&](float x, float y) {
            return window.mapCoordsToPixel({x, y}, makeEditorView(window));
        };
        const auto click = [&](float x, float y) {
            const sf::Vector2i pixel = pixelAt(x, y);
            handleEvent(sf::Event{sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pixel}}, window);
            handleEvent(sf::Event{sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, pixel}}, window);
        };
        const auto clickTab = [&](EditorMode mode) {
            click(EditorTabX+(static_cast<float>(mode)+0.5f)*EditorTabWidth,35.0f);
        };
        const auto key = [&](sf::Keyboard::Key code) {
            sf::Event::KeyPressed event{};
            event.code = code;
            handleEvent(sf::Event{event}, window);
        };
        const auto type = [&](const std::string& value) {
            for (unsigned char ch : value)
                handleEvent(sf::Event{sf::Event::TextEntered{ch}}, window);
        };
        const auto wheel = [&](float delta, sf::Mouse::Wheel axis = sf::Mouse::Wheel::Vertical) {
            handleEvent(sf::Event{sf::Event::MouseWheelScrolled{axis, delta, pixelAt(150.0f, 300.0f)}}, window);
        };

        const auto clickListRow = [&](sf::FloatRect bounds, float pitch, std::size_t row) {
            click(bounds.position.x + bounds.size.x * 0.5f,
                  bounds.position.y + (static_cast<float>(row) + 0.5f) * pitch);
        };
        applyCaptureState("card-editor-rarity-dropdown", library);
        if (!check(openRarityDropdownIndex.has_value(), "Missing rarity dropdown.")) return false;
        const auto rarityField = *openRarityDropdownIndex;
        for (std::size_t row = 0; row < CardRarityOptions.size(); ++row)
        {
            openRarityDropdown(rarityField);
            const auto menu = rarityDropdownLayout();
            if (!check(menu && menu->visibleRows == CardRarityOptions.size(),
                       "The rarity list must show all options in the test card.")) return false;
            clickListRow(menu->bounds, RarityDropdownRowHeight, row);
            if (!check(!openRarityDropdownIndex && stringValueFields[rarityField].getValue() == CardRarityOptions[row],
                       "Clicking the rarity list must select the visible row.")) return false;
        }

        // A scrolled field and its remove control must appear and disappear together.
        const auto& rarity = stringValueFields[rarityField];
        const auto moveRow = [&](float centerY) {
            editorScroll += rarity.bounds().getCenter().y - centerY;
            layoutArrayControls();
        };
        // Compact inputs are 32 high. Their hit bounds also include an outline.
        constexpr float halfRow = 16.0f;
        for (const float centerY : {ArrayViewportTop + halfRow, ArrayViewportBottom - halfRow})
        {
            moveRow(centerY);
            const auto field = rarity.bounds();
            const auto remove = removeStringButtons[rarityField].bounds();
            if (!check(isVisibleInArrayViewport(field) && isVisibleInArrayViewport(remove) &&
                       dynamicFieldAt(field.getCenter()) == &rarity,
                       "The first and last complete rows must show an editable field with their remove button."))
                return false;
        }
        moveRow(ArrayViewportBottom - halfRow + 1.0f);
        const auto hidden = removeStringButtons[rarityField].bounds();
        if (!check(!isVisibleInArrayViewport(rarity.bounds()) && !isVisibleInArrayViewport(hidden),
                   "A partial row must hide its remove button.")) return false;
        const auto beforeClick = stringValueFields.size();
        click(hidden.getCenter().x, hidden.getCenter().y);
        if (!check(beforeClick == stringValueFields.size(),
                   "A click on a hidden remove button must leave the card intact.")) return false;
        const float beforeWheel = editorScroll;
        handleEvent(sf::Event{sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 1.0f,
            pixelAt(ArrayTrackX + 2.5f, ArrayViewportTop + 20.0f)}}, window);
        if (!check(editorScroll < beforeWheel,
                   "The wheel over the scroll indicator must move the card form.")) return false;

        applyCaptureState("card-editor-action-dropdown", library);
        const auto matches = filteredActionIndices();
        if (!check(openActionDropdownIndex && !matches.empty(), "Missing action references.")) return false;
        const auto referenceField = *openActionDropdownIndex;
        for (std::size_t row = 0; row < std::min(matches.size(), VisibleActionDropdownRows); ++row)
        {
            openActionDropdown(referenceField, false);
            const auto menu = actionDropdownLayout();
            if (!check(menu && row < menu->visibleRows && menu->firstRow + row < matches.size(),
                       "Missing action list row.")) return false;
            const auto expected = actions[matches[menu->firstRow + row]].name;
            clickListRow(menu->bounds, ActionDropdownRowHeight, row);
            if (!check(!openActionDropdownIndex && actionRefFields[referenceField].getValue() == expected,
                       "Clicking the action list must select the visible reference.")) return false;
        }

        applyCaptureState("card-editor-actions", library);
        layoutActionFields();
        const auto clickField = [&](InputBox& field) {
            const auto bounds = field.bounds();
            click(bounds.position.x + bounds.size.x * 0.5f,
                  bounds.position.y + bounds.size.y * 0.5f);
        };
        const auto originalKind = actionKindField.getValue();
        for (std::size_t index = 0; index < ActionKindOptions.size(); ++index)
        {
            clickField(actionKindField);
            const auto menu = actionKindDropdownLayout();
            if (!check(menu && menu->visibleRows == ActionKindOptions.size(),
                       "All action kinds should be visible together.")) return false;
            // Click the side that used to expose the underlying switches.
            click(menu->bounds.position.x + menu->bounds.size.x - 12.0f,
                  menu->bounds.position.y + (static_cast<float>(index) + 0.5f) * ActionKindDropdownRowHeight);
            if (!check(!actionKindDropdownOpen && actionKindField.getValue() == ActionKindOptions[index],
                       "A click near the right edge must select the displayed action kind.")) return false;
        }
        actionKindField.setValue(originalKind);
        if (!check(!hasUnsavedChanges(), "Dropdown input must leave the covered fields untouched.")) return false;
        // A long inactive value shows its beginning. Focusing the field must
        // hit that visible prefix even when the previous caret was at the end.
        const std::string originalActionName = actionNameField.getValue();
        const std::string longName(64, 'W');
        actionNameField.setValue(longName);
        clickField(actionSlowField);
        render(window);
        const auto nameBounds = actionNameField.bounds();
        click(nameBounds.position.x + 6.0f, nameBounds.position.y + nameBounds.size.y * 0.5f);
        type("A");
        if (!check(actionNameField.getValue() == "A" + longName,
                   "Clicking the start of an abbreviated field must edit its first character.")) return false;
        key(sf::Keyboard::Key::End);
        type("Z");
        if (!check(actionNameField.getValue() == "A" + longName + "Z",
                   "An abbreviated field must retain its entire editable value.")) return false;
        const std::string pasted = "Thorn\r\nLash\t2";
        actionNameField.setValue(pasted);
        render(window);
        if (!check(actionNameField.getValue() == pasted &&
                   elideToWidth(font, pasted, 16, 250.0f) == "Thorn  Lash 2",
                   "Single-line labels must keep pasted line breaks inside the field without changing the data."))
            return false;
        actionNameField.setValue(originalActionName);
        const auto originalSlow = actionSlowField.getValue();
        clickField(actionSlowField);
        key(sf::Keyboard::Key::End);
        type("2");
        if (!check(actionSlowField.isActive() && actionFromForm().slow == std::stoi(originalSlow + "2") &&
                   hasUnsavedChanges(), "Slow must accept a typed duration and mark the action as changed.")) return false;
        key(sf::Keyboard::Key::Backspace);
        if (!check(actionSlowField.getValue() == originalSlow && !hasUnsavedChanges(),
                   "Restoring the Slow duration must restore the clean form.")) return false;
        const std::array<std::pair<InputBox*, bool card_data::Action::*>, 6> flags = {{
            {&actionCanMoveField, &card_data::Action::canMove},
            {&actionCanAttackField, &card_data::Action::canAttack},
            {&actionPassThroughField, &card_data::Action::passThrough},
            {&actionLineOfSightField, &card_data::Action::lineOfSight},
            {&actionPullField, &card_data::Action::pull},
            {&actionLifedrainField, &card_data::Action::lifedrain}}};
        for (const auto& [field, member] : flags)
        {
            const bool initial = actionFromForm().*member;
            clickField(*field);
            if (!check(field->isToggle() && actionFromForm().*member != initial && hasUnsavedChanges(),
                       "Clicking any action flag must flip its saved value and mark the form dirty.")) return false;
            clickField(*field);
            if (!check(actionFromForm().*member == initial && !hasUnsavedChanges(),
                       "A second click on the focused switch must flip exactly once and restore the clean form.")) return false;
            type("01garbage ");
            key(sf::Keyboard::Key::Backspace);
            key(sf::Keyboard::Key::Delete);
            if (!check(actionFromForm().*member == initial && !hasUnsavedChanges(),
                       "Typing and deletion must never edit a toggle.")) return false;
            key(sf::Keyboard::Key::Space);
            if (!check(actionFromForm().*member != initial, "Space must flip the focused toggle.")) return false;
            key(sf::Keyboard::Key::Enter);
            if (!check(actionFromForm().*member == initial && !hasUnsavedChanges() &&
                       status == "Loaded from card server", "Enter must flip a toggle without saving to the server.")) return false;
        }
        clickField(actionCanMoveField);
        key(sf::Keyboard::Key::Tab);
        if (!check(actionCanAttackField.isActive(), "Tab must move focus between switches.")) return false;
        clickTab(EditorMode::Actions); // Current tab must not discard edits.
        clickTab(EditorMode::Cards);
        if (!check(unsavedChangesPopupVisible, "Toggled flags must participate in the unsaved-changes prompt.")) return false;

        card_data::Card flagCard;
        flagCard.title = "Toggle check";
        flagCard.type = "Unit";
        flagCard.integerValues = {{"canControl", 2}, {"cost", 1}};
        applyCaptureState("card-editor-loaded", {flagCard});
        activateField(&intValueFields[0]);
        ensureActiveFieldVisible();
        if (!check(intValueFields[0].isToggle() && intValueFields[0].isOn() &&
                   intValueFields[0].getValue() == "2" && !intValueFields[1].isToggle() && !hasUnsavedChanges(),
                   "Only known flag keys become toggles; loading preserves legacy nonzero flag values.")) return false;
        clickField(intValueFields[0]);
        if (!check(game_data::cardInt(cardFromForm(), "canControl", -1) == 0 && hasUnsavedChanges(),
                   "The card flag must serialize Off as zero.")) return false;
        key(sf::Keyboard::Key::Space);
        if (!check(game_data::cardInt(cardFromForm(), "canControl", -1) == 1,
                   "The card flag must serialize On as one.")) return false;
        activateField(&intKeyFields[0]);
        key(sf::Keyboard::Key::End);
        type("Count");
        if (!check(!intValueFields[0].isToggle(), "Renaming a flag key must restore a numeric field.")) return false;
        for (int i = 0; i < 5; ++i) key(sf::Keyboard::Key::Backspace);
        if (!check(intValueFields[0].isToggle(), "Typing a known flag key must immediately show a toggle.")) return false;
        restoreCurrentForm();

        card_data::Card tagCard;
        tagCard.title = "Separate list check";
        tagCard.type = "Unit";
        tagCard.traits = {"Fey"};
        tagCard.keywords = {"Undying", "plant"};
        tagCard.passives = {"Undying"};
        applyCaptureState("card-editor-loaded", {tagCard});
        const auto clickButton = [&](EditorButton& button) {
            const auto bounds = button.bounds();
            click(bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y * 0.5f);
        };
        const auto tagForm = cardFromForm();
        if (!check(tagForm.traits == tagCard.traits && tagForm.keywords == tagCard.keywords &&
                   tagForm.passives == tagCard.passives && !hasUnsavedChanges(),
                   "Traits, Keywords and Passives must load and save independently.")) return false;
        activateField(&passiveFields.front());
        ensureActiveFieldVisible();
        clickButton(removePassiveButtons.front());
        if (!check(cardFromForm().passives.empty() && cardFromForm().keywords == tagCard.keywords &&
                   hasUnsavedChanges(), "Removing an identically named Passive must leave the Keyword.")) return false;
        clickButton(addPassiveButton);
        type("Undying");
        if (!check(cardFromForm().passives == tagCard.passives && cardFromForm().keywords == tagCard.keywords &&
                   !hasUnsavedChanges(), "Re-adding the Passive must restore the clean form.")) return false;

        applyCaptureState("card-editor-board-markers", library);
        if (!check(markerEditor.library().size()==2 && !markerEditor.hasUnsavedChanges(),
                   "Board Markers must load reusable definitions as a clean form.")) return false;
        click(420.0f,265.0f);
        if (!check(markerEditor.hasUnsavedChanges(), "Changing marker eligibility must dirty the form.")) return false;
        markerEditor.restore();
        if (!check(!markerEditor.hasUnsavedChanges(), "Restoring a marker must discard local changes.")) return false;
        applyCaptureState("card-editor-traces", library);
        if (!check(cardFromForm().tracesMarkerName=="Clover" && !hasUnsavedChanges(),
                   "A Traces card must retain its selected marker.")) return false;
        layoutArrayControls();
        clickButton(tracesMarkerButton);
        if (!check(cardFromForm().tracesMarkerName=="Briar" && hasUnsavedChanges(),
                   "Choosing another reusable marker must change only the Traces assignment.")) return false;
        clickButton(tracesMarkerButton);
        if (!check(cardFromForm().tracesMarkerName=="Clover" && !hasUnsavedChanges(),
                   "Choosing the original marker must restore the clean form.")) return false;

        applyCaptureState("card-editor-actions", library);
        for (int i = 0; i < 20; ++i)
        {
            card_data::Action action;
            action.name = fmt::format("{} {}", i % 2 == 0 ? "Needle" : "Other", i);
            actions.push_back(action);
        }
        applyActionSearchFilter();
        click(100.0f, 180.0f);
        type("  nEeDlE  ");
        if (!check(visibleActionIndices.size() == 10 && actionListOffset == 0 &&
                   !hasUnsavedChanges(), "Action search must trim, ignore case, and leave the form clean.")) return false;
        key(sf::Keyboard::Key::Enter);
        if (!check(status == "Loaded from card server", "Enter in action search must not save to the server.")) return false;
        wheel(-1.0f);
        if (!check(actionListOffset == 1, "Filtered action list must scroll.")) return false;
        click(110.0f, CardListRowStartY + 20.0f);
        if (!check(selectedAction && actions[*selectedAction].name == "Needle 2" &&
                   actionNameField.getValue() == "Needle 2", "Click must select the filtered row's underlying action.")) return false;
        scrollActionList(100);
        if (!check(actionListOffset == 3, "Filtered list must clamp at its last page.")) return false;
        click(110.0f, CardListRowStartY + 6.0f * ListRowHeight + 20.0f);
        if (!check(selectedAction && actions[*selectedAction].name == "Needle 18",
                   "Last filtered row must select the last match.")) return false;
        click(100.0f, 180.0f);
        key(sf::Keyboard::Key::End);
        type("missing");
        wheel(-1.0f);
        if (!check(visibleActionIndices.empty() && actionListOffset == 0 &&
                   !actionIndexAt({110.0f, CardListRowStartY + 20.0f}),
                   "An empty filter result must have no clickable rows or scroll offset.")) return false;
        // Clear through the ordinary text-event path.
        for (int i = 0; i < 30; ++i) key(sf::Keyboard::Key::Backspace);
        if (!check(visibleActionIndices.size() == actions.size(), "Clearing search must restore every action.")) return false;
        type("needle");
        clickTab(EditorMode::Cards);
        if (!check(editorMode == EditorMode::Cards && cardSearchField.getValue().empty(),
                   "Card and action filters must be independent.")) return false;
        clickTab(EditorMode::Actions);
        if (!check(editorMode == EditorMode::Actions && visibleActionIndices.size() == 10,
                   "Action filter must survive tab changes.")) return false;

        click(1030.0f, 40.0f);
        if (!check(instructionsVisible, "Instructions button must open the guide.")) return false;
        key(sf::Keyboard::Key::End); // Must work even before the first render.
        if (!check(instructionScroll == instructionMaxScroll() && instructionScroll > 0.0f,
                   "End must reach the actual bottom before rendering.")) return false;
        const auto* cachedLines = instructionLines.data();
        const std::size_t lineCount = instructionLines.size();
        key(sf::Keyboard::Key::Home);
        wheel(-0.25f);
        if (!check(instructionScroll == 16.0f, "Fractional wheel input must retain its magnitude.")) return false;
        wheel(0.0f);
        wheel(-1.0f, sf::Mouse::Wheel::Horizontal);
        if (!check(instructionScroll == 16.0f, "Zero and horizontal wheel input must not move the guide.")) return false;
        key(sf::Keyboard::Key::PageDown);
        if (!check(instructionScroll == 496.0f, "Page Down must advance one page.")) return false;
        key(sf::Keyboard::Key::PageUp);
        if (!check(instructionScroll == 16.0f, "Page Up must return one page.")) return false;
        wheel(10000.0f);
        if (!check(instructionScroll == 0.0f, "Guide must clamp at the top.")) return false;
        wheel(-10000.0f);
        if (!check(instructionScroll == instructionMaxScroll(), "Guide must clamp at the bottom.")) return false;
        if (!check(instructionLines.data() == cachedLines && instructionLines.size() == lineCount,
                   "Scrolling must reuse the instruction layout.")) return false;
        key(sf::Keyboard::Key::Escape);
        if (!check(!instructionsVisible && editorMode == EditorMode::Actions &&
                   actionSearchField.getValue() == "needle", "Escape must restore the filtered editor.")) return false;

        applyCaptureState("card-editor-actions",library);
        abilityEditor.capture();
        click(650.0f,36.0f);
        if (!check(editorMode==EditorMode::Abilities,"Third tab must open reusable activated abilities.")) return false;
        if (!abilityEditor.runCaptureChecks(window,failure)) return false;
        click(550.0f,36.0f);
        if (!check(editorMode==EditorMode::Actions,"Ability tab must return to the Actions editor without losing navigation.")) return false;

        applyCaptureState("card-editor-ability-reference",library);
        layoutArrayControls();
        if (!check(cardFromForm().activatedAbility && cardFromForm().activatedAbility->kind=="area heal",
                   "Known ability references must resolve their complete definition for the card preview.")) return false;
        clickField(cardAbilityReferenceField);key(sf::Keyboard::Key::End);type("X");
        if (!check(cardFromForm().activatedAbilityName=="Repair the PatternX" && hasUnsavedChanges(),
                   "Ability references must edit a dedicated card assignment and mark the card dirty.")) return false;
        restoreCurrentForm();
        if (!check(cardFromForm().activatedAbilityName.empty(),"Discard must restore the card's original ability assignment.")) return false;
        applyCaptureState("card-editor-actions",library);

        // Measure guide rendering with/without repeated layout at the same
        // scroll positions. Excludes display/vsync and is not an FPS claim.
        instructionsVisible = true;
        render(window); // Warm glyph and panel resources before measuring.
        const auto measure = [&](bool rebuild) {
            sf::Clock timer;
            for (int frame = 0; frame < 12; ++frame)
            {
                if (rebuild) instructionLines.clear();
                instructionScroll = instructionMaxScroll() * static_cast<float>(frame) / 11.0f;
                render(window);
            }
            return timer.getElapsedTime().asSeconds() * 1000.0f / 12.0f;
        };
        const float repeatedLayoutMs = measure(true);
        const float cachedLayoutMs = measure(false);
        fmt::println("[Card editor guide render CPU] repeated layout: {:.2f} ms/frame; cached layout: {:.2f} ms/frame",
                     repeatedLayoutMs, cachedLayoutMs);
        // Leave a useful screenshot at the bottom of the guide.
        instructionScroll = instructionMaxScroll();
        return true;
    }
