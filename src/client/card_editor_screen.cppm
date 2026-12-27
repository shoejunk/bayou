module;

#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include "tls_socket.hpp"
#include <fmt/core.h>

#include "card_editor_assets.hpp"
#include "client_card_text.hpp"
#include "client_string.hpp"
#include "client_textures.hpp"
#include "client_ui.hpp"

#include "../shared/card_data.hpp"
#include "../shared/game_data.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <stdexcept>
#include <filesystem>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

export module card_editor_screen;

import client_controls;
import inputbox;
import network;

// Module linkage rather than an anonymous namespace: the exported class below
// defines its members inline, so importers instantiate code that references
// these helpers. Internal-linkage entities are not visible there.
using bayou::client::lowerKey;
using bayou::client::trim;
using bayou::client::elideToWidth;
using bayou::client::cardCostLabel;
using bayou::client::cardLibraryMeta;
using bayou::client::cardRarityColor;
using bayou::client::cardRarityLabel;
using bayou::client::cardStatLabel;
using bayou::client::card_editor_assets::assetRelativeImagePath;
using bayou::client::card_editor_assets::normalizeCardImagePath;
using bayou::client::card_editor_assets::resolveAssetImagePath;
using bayou::client::card_editor_assets::setAssetRoot;

constexpr float EditorWidth = 1280.0f;
constexpr float EditorHeight = 760.0f;
constexpr float ListPanelX = 24.0f;
constexpr float ListPanelY = 100.0f;
constexpr float ListPanelWidth = 276.0f;
constexpr float PanelHeight = 640.0f;
constexpr float EditorPanelX = 318.0f;
constexpr float EditorPanelY = 100.0f;
constexpr float EditorPanelWidth = 520.0f;
constexpr float PreviewPanelX = 856.0f;
constexpr float PreviewPanelY = 100.0f;
constexpr float PreviewPanelWidth = 400.0f;
constexpr float ActionEditorPanelWidth = PreviewPanelX + PreviewPanelWidth - EditorPanelX;
constexpr float CardListRowStartY = 214.0f;
constexpr float ListRowHeight = 56.0f;
constexpr std::size_t VisibleCardRows = 7;
constexpr std::size_t VisibleActionRows = 7;
constexpr std::size_t VisibleActionDropdownRows = 5;
constexpr std::size_t VisibleTargetFilterRows = 10;
// Action rows carry both a name and a kind/pattern line. Forty-two logical
// pixels keeps the metadata wholly inside its row instead of colliding with
// the next separator or the owning field.
constexpr float ActionDropdownRowHeight = 42.0f;
// Single-line kinds fit the whole list between the Kind and Push rows.
constexpr float ActionKindDropdownRowHeight = 36.0f;
constexpr std::size_t VisibleRarityDropdownRows = 6;
// Leave space for the active field's outline whether the list opens above
// or below it. Six rarity rows still cover the same set of form controls.
constexpr float ArrayDropdownGap = 8.0f;
constexpr float ActionReferenceHeadingHeight = 23.0f;
constexpr float RarityDropdownRowHeight = 33.0f;
constexpr float TargetFilterTop = 244.0f;
constexpr float TargetFilterRowHeight = 36.0f;
constexpr float InfestFieldTop = 650.0f;

constexpr std::array<const char*, 6> CardRarityOptions = {
    "common", "uncommon", "rare", "legendary", "token", "starter"};
constexpr std::array<const char*, 8> ActionKindOptions = {
    "slide", "ranged", "hop", "teleport", "tunnel", "capture", "rally step", "assault step"};

const sf::Color Ink(232, 240, 244);
const sf::Color Muted(166, 183, 191);
const sf::Color Panel(7, 14, 18, 248);
const sf::Color PanelAlt(15, 25, 30, 248);
const sf::Color Accent(202, 220, 226);
const sf::Color AccentDark(49, 65, 72);
const sf::Color Violet(113, 78, 145);
const sf::Color VioletBright(205, 174, 235);
const sf::Color Warn(213, 102, 79);
const sf::Color Line(78, 96, 104);

bool isDeckLimitField(const std::string& key)
{
    return key == game_data::DeckLimitField || key == "deckLimit";
}

int defaultDeckLimit(const std::string& type)
{
    return type == "Hero" ? game_data::MaxHeroCopies : game_data::MaxCardCopies;
}

void sortCardLibrary(std::vector<card_data::Card>& cards)
{
    std::sort(cards.begin(), cards.end(), [](const card_data::Card& left, const card_data::Card& right) {
        const bool leftHero = game_data::isHeroCard(left);
        const bool rightHero = game_data::isHeroCard(right);
        if (leftHero != rightHero)
        {
            return leftHero;
        }

        const std::string leftTitle = lowerKey(left.title);
        const std::string rightTitle = lowerKey(right.title);
        if (leftTitle != rightTitle)
        {
            return leftTitle < rightTitle;
        }
        return left.title < right.title;
    });
}

void drawText(sf::RenderWindow& window, sf::Font& font, const std::string& value, unsigned int size, sf::Vector2f position, sf::Color color)
{
    size = std::max(size, 12u);
    sf::Text text(font, value, size);
    text.setFillColor(color);
    text.setPosition(position);
    bayou::client::drawCrispText(window, text);
}

std::vector<std::string> wrapText(sf::Font& font, const std::string& value, unsigned int size, float maxWidth)
{
    std::vector<std::string> lines;
    std::string line;
    std::string word;

    auto appendWord = [&]() {
        if (word.empty())
        {
            return;
        }
        const std::string candidate = line.empty() ? word : line + " " + word;
        sf::Text text(font, candidate, size);
        if (!line.empty() && text.getLocalBounds().size.x > maxWidth)
        {
            lines.push_back(line);
            line = word;
        }
        else
        {
            line = candidate;
        }
        word.clear();
    };

    for (char ch : value)
    {
        if (ch == '\n')
        {
            appendWord();
            lines.push_back(line);
            line.clear();
        }
        else if (std::isspace(static_cast<unsigned char>(ch)) != 0)
        {
            appendWord();
        }
        else
        {
            word += ch;
        }
    }
    appendWord();
    if (!line.empty())
    {
        lines.push_back(line);
    }
    if (lines.empty())
    {
        lines.push_back("");
    }
    return lines;
}

void drawText(
    sf::RenderWindow& window,
    sf::Font& font,
    const std::string& value,
    unsigned int size,
    sf::Vector2f position,
    sf::Color color,
    float maxWidth)
{
    size = std::max(size, 12u);
    drawText(window, font, elideToWidth(font, value, size, maxWidth), size, position, color);
}

void drawRoundedPanel(sf::RenderWindow& window, const sf::Vector2f& position, const sf::Vector2f& size, sf::Color fill, sf::Color outline = Line)
{
    // The global compositor supplies the painted Gloomthorn backdrop. These
    // surfaces should read as calm forged-steel workspaces, not stacked lines.
    bayou::client::drawMaterialPlate(
        window,
        position,
        size,
        bayou::client::PlateStyle{
            .fill = fill,
            .frame = outline,
            .cut = 12.0f,
            .state = bayou::client::PlateState::Normal,
            .sheen = 0.30f,
            .rivets = false,
            .brackets = false,
            .recessed = false,
            .focused = false,
            .focusKeyline = true,
            .focusPhase = 0.0f});
}

void drawWorkspaceHeader(
    sf::RenderWindow& window,
    sf::Font& font,
    sf::Vector2f panelPosition,
    float panelWidth,
    const std::string& title,
    const std::string& context)
{
    const sf::Vector2f headerPosition = panelPosition + sf::Vector2f(9.0f, 8.0f);
    const sf::Vector2f headerSize = {panelWidth - 18.0f, 32.0f};
    bayou::client::drawMaterialPlate(
        window,
        headerPosition,
        headerSize,
        bayou::client::PlateStyle{
            .fill = sf::Color(13, 23, 29, 250),
            .frame = sf::Color(80, 101, 112, 220),
            .cut = 7.0f,
            .state = bayou::client::PlateState::Normal,
            .sheen = 0.36f,
            .rivets = false,
            .brackets = false,
            .recessed = false,
            .focused = false,
            .focusKeyline = false,
            .focusPhase = 0.0f});

    sf::RectangleShape violetKey({3.0f, 20.0f});
    violetKey.setPosition(headerPosition + sf::Vector2f(10.0f, 6.0f));
    violetKey.setFillColor(VioletBright);
    window.draw(violetKey);
    drawText(window, font, title, 20, headerPosition + sf::Vector2f(22.0f, 3.0f), Ink);

    if (!context.empty())
    {
        sf::Text contextText(font, elideToWidth(font, context, 14, panelWidth * 0.46f), 14);
        contextText.setFillColor(Muted);
        const float right = headerPosition.x + headerSize.x - 14.0f;
        contextText.setPosition({right - contextText.getLocalBounds().size.x, headerPosition.y + 8.0f});
        bayou::client::drawCrispText(window, contextText);
    }
}

void drawFieldCaption(
    sf::RenderWindow& window,
    sf::Font& font,
    const std::string& label,
    const InputBox& field)
{
    drawText(window, font, label, 14,
        field.bounds().position + sf::Vector2f(2.0f, -22.0f), Accent);
}

enum class EditorButtonRole
{
    Secondary,
    Primary,
    Destructive,
};

EditorButtonRole editorButtonRole(const std::string& label)
{
    if (label == "Save" || label == "Save Card" || label == "Save Action")
    {
        return EditorButtonRole::Primary;
    }
    if (label == "Delete" || label == "Discard" || label == "X")
    {
        return EditorButtonRole::Destructive;
    }
    return EditorButtonRole::Secondary;
}

void drawCroppedPreviewArt(
    sf::RenderWindow& window,
    sf::Texture& texture,
    sf::FloatRect target,
    float verticalBias = 0.24f)
{
    const sf::Vector2u imageSize = texture.getSize();
    if (imageSize.x == 0 || imageSize.y == 0 || target.size.x <= 0.0f || target.size.y <= 0.0f)
    {
        return;
    }

    const float targetAspect = target.size.x / target.size.y;
    const float imageWidth = static_cast<float>(imageSize.x);
    const float imageHeight = static_cast<float>(imageSize.y);
    float cropWidth = imageWidth;
    float cropHeight = cropWidth / targetAspect;
    if (cropHeight > imageHeight)
    {
        cropHeight = imageHeight;
        cropWidth = cropHeight * targetAspect;
    }

    const float left = (imageWidth - cropWidth) * 0.5f;
    const float top = (imageHeight - cropHeight) * std::clamp(verticalBias, 0.0f, 1.0f);
    bayou::client::drawTextureRectContain(
        window,
        texture,
        sf::IntRect(
            {static_cast<int>(left), static_cast<int>(top)},
            {std::max(1, static_cast<int>(cropWidth)), std::max(1, static_cast<int>(cropHeight))}),
        target);
}

class EditorButton
{
public:
    EditorButton() = default;

    EditorButton(sf::Font& font, std::string label, sf::Vector2f position, sf::Vector2f size, sf::Color color)
        : shape(size), base(color), role(editorButtonRole(label))
    {
        if (role == EditorButtonRole::Primary)
        {
            base = sf::Color(61, 38, 82, 248);
        }
        else if (role == EditorButtonRole::Destructive)
        {
            base = sf::Color(82, 39, 43, 246);
        }
        text.emplace(font, label, 18);
        shape.setPosition(position);
        shape.setFillColor(base);
        shape.setOutlineThickness(2.0f);
        shape.setOutlineColor(sf::Color(112, 132, 141));
        text->setFillColor(Ink);
        bayou::client::centerButtonText(*text, {position.x + size.x / 2.0f, position.y + size.y / 2.0f});
    }

    bool contains(sf::Vector2f point) const
    {
        return enabled && shape.getGlobalBounds().contains(point);
    }

    sf::FloatRect bounds() const
    {
        return shape.getGlobalBounds();
    }

    bool clicked(sf::Vector2f point) const
    {
        const bool hit = contains(point);
        if (hit) bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        return hit;
    }

    void setPosition(sf::Vector2f position)
    {
        shape.setPosition(position);
        if (text)
        {
            bayou::client::centerButtonText(
                *text,
                {position.x + shape.getSize().x / 2.0f, position.y + shape.getSize().y / 2.0f});
        }
    }

    void setEnabled(bool value)
    {
        enabled = value;
        isHovered = false;
        shape.setFillColor(enabled ? base : sf::Color(47, 53, 54, 220));
        if (text)
        {
            text->setFillColor(enabled ? Ink : sf::Color(123, 129, 128));
        }
    }

    void update(sf::Vector2f mouse)
    {
        if (!enabled)
        {
            return;
        }
        const bool hovered = contains(mouse);
        shape.setFillColor(hovered
            ? sf::Color(std::min(base.r + 22, 255), std::min(base.g + 22, 255), std::min(base.b + 22, 255), base.a)
            : base);
        isHovered = hovered;
    }

    void draw(sf::RenderWindow& window) const
    {
        const auto hit = bounds();
        bayou::client::observeUiHoverRect(hit.position.x, hit.position.y,
            hit.size.x, hit.size.y, enabled && isHovered);
        bayou::client::PlateStyle style;
        style.fill = shape.getFillColor();
        style.frame = !enabled
            ? sf::Color(77, 83, 83)
            : role == EditorButtonRole::Primary
                ? (isHovered ? sf::Color(230, 205, 250) : VioletBright)
                : role == EditorButtonRole::Destructive
                    ? (isHovered ? sf::Color(242, 140, 123) : Warn)
                    : (isHovered ? Accent : sf::Color(112, 132, 141));
        style.cut = std::clamp(shape.getSize().y * 0.20f, 5.0f, 10.0f);
        style.state = !enabled
            ? bayou::client::PlateState::Disabled
            : isHovered ? bayou::client::PlateState::Hover : bayou::client::PlateState::Normal;
        style.sheen = enabled ? (role == EditorButtonRole::Primary ? 0.82f : isHovered ? 0.68f : 0.34f) : 0.12f;
        style.rivets = false;
        style.brackets = false;
        style.recessed = !enabled;
        bayou::client::drawMaterialPlate(window, shape.getPosition(), shape.getSize(), style);
        if (enabled && (role == EditorButtonRole::Primary || isHovered))
        {
            bayou::client::drawRadialGlow(
                window,
                shape.getPosition() + shape.getSize() * 0.5f,
                std::max(shape.getSize().x, shape.getSize().y) * 0.62f,
                role == EditorButtonRole::Primary
                    ? sf::Color(174, 118, 220, isHovered ? 46 : 28)
                    : sf::Color(170, 200, 215, 20));
        }
        bayou::client::drawCrispText(window, *text);
    }

private:
    // drawCrispText temporarily adjusts rasterization state even though drawing
    // does not change the logical button, so the cached glyph object is mutable.
    mutable std::optional<sf::Text> text;
    sf::RectangleShape shape;
    sf::Color base = AccentDark;
    EditorButtonRole role = EditorButtonRole::Secondary;
    bool isHovered = false;
    bool enabled = true;
};

std::string joinStrings(const std::vector<std::string>& values, const std::string& separator)
{
    std::string result;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (i > 0)
        {
            result += separator;
        }
        result += values[i];
    }
    return result;
}

std::string uniqueCopyName(const std::string& sourceName, const std::set<std::string>& existingNames)
{
    for (int suffix = 1;; ++suffix)
    {
        const std::string candidate = fmt::format("{} ({})", sourceName, suffix);
        if (!existingNames.contains(candidate))
        {
            return candidate;
        }
    }
}

export struct CardEditorEndpoint
{
    std::string host = "127.0.0.1";
    unsigned short port = 55004;
};

#include "activated_ability_editor.inl"
#include "board_marker_editor.inl"

export class CardEditorScreen
{
public:
    explicit CardEditorScreen(
        sf::Font& screenFont,
        CardEditorEndpoint screenEndpoint = {},
        std::filesystem::path assetRoot = "assets")
        : font(screenFont)
        , endpoint(std::move(screenEndpoint))
        , abilityEditor(screenFont,endpoint)
        , markerEditor(screenFont,endpoint)
        // drawTitlePlaque widens itself to its label and adds authored thorn
        // finials past both ends, so the left-anchored editor plaque needs a
        // little extra clearance before the first tab.
        , editorTabs({EditorTabX, 14.0f}, {EditorTabWidth, 44.0f}, {"Cards", "Actions", "Abilities", "Board\nMarkers"}, screenFont)
    {
        setAssetRoot(std::move(assetRoot));
        buildControls();
    }

    void setEndpoint(CardEditorEndpoint screenEndpoint)
    {
        endpoint = std::move(screenEndpoint);
        abilityEditor.setEndpoint(endpoint);
        markerEditor.setEndpoint(endpoint);
    }

    void open()
    {
        unsavedChangesPopupVisible = false;
        pendingTransition = PendingTransition::None;
        pendingSelectionName.clear();
        unsavedChangesError.clear();
        loadCards();
        loadActions();
    }

    // Offline review support. Without a card server the editor opens with an
    // empty library and a blank form, which shows none of the layout that
    // matters. This loads a fabricated library and selects a card so the form,
    // its field groups, and the preview are all populated.
    void applyCaptureState(const std::string& key, const std::vector<card_data::Card>& library)
    {
        closeActionDropdown();
        serverSupportsAbilityObjects=false;
        serverSupportsPassives=true;
        serverSupportsMarkers=true;
        selectedCard.reset();
        selectedAction.reset();
        cardSearchField.setValue("");
        actionSearchField.setValue("");
        actions.clear();
        applyActionSearchFilter();
        actionListOffset = 0;
        editorScroll = 0.0f;
        unsavedChangesPopupVisible = false;
        instructionsVisible = false;
        pendingTransition = PendingTransition::None;
        pendingSelectionName.clear();
        unsavedChangesError.clear();
        editorMode = EditorMode::Cards;
        editorTabs.setActive(0);

        cards = library;
        sortCardLibrary(cards);
        applyCardSearchFilter();
        listOffset = 0;

        if (key == "card-editor")
        {
            createNewCard();
            return;
        }

        if (key == "card-editor-board-markers" || key == "card-editor-board-markers-delete")
        {
            markerEditor.capture(key == "card-editor-board-markers-delete");
            editorMode = EditorMode::BoardMarkers;
            editorTabs.setActive(3);
            return;
        }
        if (key.starts_with("card-editor-abilities"))
        {
            abilityEditor.capture(key);
            editorMode = EditorMode::Abilities;
            editorTabs.setActive(2);
            return;
        }

        const bool populatedCardState =
            key == "card-editor-loaded" || key == "card-editor-passives" || key == "card-editor-traces" || key == "card-editor-ability-reference" || key == "card-editor-instructions" ||
            key == "card-editor-instructions-middle" ||
            key == "card-editor-unsaved" || key == "card-editor-rarity-dropdown" ||
            key == "card-editor-action-dropdown";
        if (populatedCardState && !cards.empty())
        {
            // Prefer a unit: it carries the fullest set of stat and text fields.
            const auto unit = std::find_if(cards.begin(), cards.end(),
                [](const card_data::Card& card) { return card.type == "Unit"; });
            auto chosen=unit==cards.end()?cards.begin():unit;
            if (key == "card-editor-traces")
            {
                markerEditor.capture();
                chosen->traits={"Fey"};
                chosen->keywords.clear();
                chosen->passives={"Traces"};
                chosen->tracesMarkerName=markerEditor.library().front().name;
                chosen->tracesMarker=markerEditor.library().front();
            }
            selectCard(static_cast<std::size_t>(chosen-cards.begin()));
            setStatus("Loaded from card server", Muted);
        }

        if (key == "card-editor-passives" && selectedCard)
        {
            traitFields = {makeCompactField("Fey", {392.0f, 32.0f})};
            keywordFields = {makeCompactField("Undying", {392.0f, 32.0f})};
            passiveFields = {makeCompactField("Undying", {392.0f, 32.0f})};
            rebuildFocusOrder();
            rememberCardForm();
        }

        if (key=="card-editor-ability-reference")
        {
            serverSupportsAbilityObjects=true;
            cardAbilityReferenceField.setValue("Repair the Pattern");
            sacrificeAbilityReferenceField.setValue("");
            rebuildFocusOrder();rememberCardForm();
        }

        const bool needsActionLibrary =
            key == "card-editor-actions" || key == "card-editor-actions-filtered" ||
            key == "card-editor-actions-empty" || key == "card-editor-action-dropdown" ||
            key == "card-editor-action-kind-dropdown";
        if (needsActionLibrary)
        {
            card_data::Action strike;
            strike.name = "Thorn Lash";
            strike.kind = "ranged";
            strike.pattern = "none";
            strike.minRange = 1;
            strike.maxRange = 3;
            strike.damage = 2;
            strike.canMove = false;
            strike.canAttack = true;
            strike.lineOfSight = true;
            strike.targetFilter = {"Mechanical"};

            card_data::Action pull;
            pull.name = "Briar Snare";
            pull.kind = "ranged";
            pull.pattern = "none";
            pull.minRange = 2;
            pull.maxRange = 4;
            pull.damage = 1;
            pull.canMove = false;
            pull.canAttack = true;
            pull.pull = true;

            actions = {std::move(strike), std::move(pull)};
            applyActionSearchFilter();
        }

        if (key == "card-editor-actions" || key == "card-editor-actions-filtered" ||
            key == "card-editor-actions-empty" || key == "card-editor-action-kind-dropdown")
        {
            editorMode = EditorMode::Actions;
            editorTabs.setActive(1);
            actionListOffset = 0;
            selectAction(0);
            setStatus("Loaded from card server", Muted);
            if (key == "card-editor-actions-filtered" || key == "card-editor-actions-empty")
            {
                actionSearchField.setValue(key == "card-editor-actions-filtered" ? "briar" : "no match");
                applyActionSearchFilter();
                if (!visibleActionIndices.empty()) selectAction(visibleActionIndices.front());
                activateField(&actionSearchField);
            }
            if (key == "card-editor-action-kind-dropdown")
            {
                activateField(&actionKindField);
                openActionKindDropdown();
            }
        }
        else if (key == "card-editor-rarity-dropdown")
        {
            const auto rarity = std::find_if(
                stringKeyFields.begin(),
                stringKeyFields.end(),
                [](const InputBox& field) { return trim(field.getValue()) == "rarity"; });
            if (rarity != stringKeyFields.end())
            {
                const std::size_t index =
                    static_cast<std::size_t>(rarity - stringKeyFields.begin());
                layoutArrayControls();
                activateField(&stringValueFields[index]);
                ensureActiveFieldVisible();
                openRarityDropdown(index);
            }
        }
        else if (key == "card-editor-action-dropdown")
        {
            if (!actionRefFields.empty())
            {
                layoutArrayControls();
                activateField(&actionRefFields.front());
                ensureActiveFieldVisible();
                openActionDropdown(0, false);
            }
        }
        else if (key == "card-editor-instructions" || key == "card-editor-instructions-middle")
        {
            instructionsVisible = true;
            ensureInstructionLayout();
            instructionScroll = key == "card-editor-instructions-middle" ? instructionMaxScroll() * 0.5f : 0.0f;
        }
        else if (key == "card-editor-unsaved" && selectedCard)
        {
            titleField.setValue(titleField.getValue() + " Revised");
            pendingTransition = PendingTransition::CloseScreen;
            unsavedChangesPopupVisible = true;
            for (InputBox* field : focusOrder)
            {
                field->setActive(false);
            }
        }
    }

    bool handleEvent(const sf::Event& event, sf::RenderWindow& window)
    {
        const sf::View previousView = window.getView();
        window.setView(makeEditorView(window));

        bool shouldClose = false;
        if (instructionsVisible)
        {
            ensureInstructionLayout();
            if (const auto* keyEvent = event.getIf<sf::Event::KeyPressed>())
            {
                if (keyEvent->code == sf::Keyboard::Key::Escape)
                {
                    instructionsVisible = false;
                }
                else if (keyEvent->code == sf::Keyboard::Key::PageDown)
                {
                    scrollInstructions(480.0f);
                }
                else if (keyEvent->code == sf::Keyboard::Key::PageUp)
                {
                    scrollInstructions(-480.0f);
                }
                else if (keyEvent->code == sf::Keyboard::Key::Home)
                {
                    instructionScroll = 0.0f;
                }
                else if (keyEvent->code == sf::Keyboard::Key::End)
                {
                    instructionScroll = instructionMaxScroll();
                }
            }

            if (const auto* mousePressed = event.getIf<sf::Event::MouseButtonPressed>())
            {
                const sf::Vector2f mouse = window.mapPixelToCoords(mousePressed->position);
                if (mousePressed->button == sf::Mouse::Button::Left && instructionsBackButton.clicked(mouse))
                {
                    instructionsVisible = false;
                }
            }

            if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
            {
                if (wheel->wheel == sf::Mouse::Wheel::Vertical)
                {
                    scrollInstructions(-wheel->delta * 64.0f);
                }
            }

            window.setView(previousView);
            return false;
        }

        if (unsavedChangesPopupVisible)
        {
            bool shouldClose = false;
            if (const auto* keyEvent = event.getIf<sf::Event::KeyPressed>())
            {
                if (keyEvent->code == sf::Keyboard::Key::Escape)
                {
                    keepEditing();
                }
                else if (keyEvent->code == sf::Keyboard::Key::Enter)
                {
                    shouldClose = saveAndContinue();
                }
            }
            if (const auto* mousePressed = event.getIf<sf::Event::MouseButtonPressed>())
            {
                const sf::Vector2f mouse = window.mapPixelToCoords(mousePressed->position);
                if (mousePressed->button == sf::Mouse::Button::Left)
                {
                    if (saveChangesButton.clicked(mouse))
                    {
                        shouldClose = saveAndContinue();
                    }
                    else if (discardChangesButton.clicked(mouse))
                    {
                        shouldClose = discardAndContinue();
                    }
                    else if (keepEditingButton.clicked(mouse))
                    {
                        keepEditing();
                    }
                }
            }
            window.setView(previousView);
            return shouldClose;
        }

        if (editorMode==EditorMode::Abilities || editorMode==EditorMode::BoardMarkers)
        {
            const bool markerMode=editorMode==EditorMode::BoardMarkers;
            const bool modal=markerMode?markerEditor.hasModal():abilityEditor.hasModal();
            if (!modal)
                if (const auto* key=event.getIf<sf::Event::KeyPressed>();key && key->code==sf::Keyboard::Key::Escape)
                {const bool close=requestTransition(PendingTransition::CloseScreen);window.setView(previousView);return close;}
            if (!modal)
                if (const auto* click=event.getIf<sf::Event::MouseButtonPressed>(); click && click->button==sf::Mouse::Button::Left && window.mapPixelToCoords(click->position).y<80)
                { const bool close=handleClick(window.mapPixelToCoords(click->position));window.setView(previousView);return close; }
            if (markerMode) markerEditor.event(event,window);
            else abilityEditor.event(event,window);
            window.setView(previousView);
            return false;
        }

        std::string previousCardSearch;
        const std::string previousActionSearch = actionSearchField.getValue();
        std::optional<std::size_t> activeActionReference;
        std::optional<std::size_t> activeRarityValueIndex;
        std::string previousActionReferenceValue;
        if (!focusOrder.empty())
        {
            previousCardSearch = cardSearchField.getValue();
            const std::string previousImagePath = imageField.getValue();
            if (editorMode == EditorMode::Cards)
            {
                activeActionReference = actionReferenceIndex(focusOrder[focusIndex]);
                if (activeActionReference)
                {
                    previousActionReferenceValue = actionRefFields[*activeActionReference].getValue();
                }
                activeRarityValueIndex = rarityValueIndex(focusOrder[focusIndex]);
            }
            if (!activeRarityValueIndex)
            {
                focusOrder[focusIndex]->handleEvent(event, window);
            }
            if (imageField.isActive() && imageField.getValue() != previousImagePath)
            {
                loadPreviewImage();
            }
            if (activeActionReference &&
                actionRefFields[*activeActionReference].getValue() != previousActionReferenceValue)
            {
                openActionDropdown(*activeActionReference, true);
            }
            if (editorMode == EditorMode::Cards && cardSearchField.getValue() != previousCardSearch)
            {
                applyCardSearchFilter();
            }
            if (editorMode == EditorMode::Actions && actionSearchField.getValue() != previousActionSearch)
            {
                applyActionSearchFilter();
            }
            updateIntegerToggleModes();
        }

        if (const auto* keyEvent = event.getIf<sf::Event::KeyPressed>())
        {
            bool handledDropdownKey = false;
            if (editorMode == EditorMode::Actions && actionKindDropdownOpen)
            {
                if (keyEvent->code == sf::Keyboard::Key::Escape)
                {
                    closeActionKindDropdown();
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Up ||
                         keyEvent->code == sf::Keyboard::Key::Down)
                {
                    moveActionKindDropdownSelection(keyEvent->code == sf::Keyboard::Key::Down ? 1 : -1);
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Enter)
                {
                    chooseActionKindDropdownItem(actionKindDropdownSelection);
                    handledDropdownKey = true;
                }
            }
            else if (editorMode == EditorMode::Cards && activeRarityValueIndex)
            {
                if (keyEvent->code == sf::Keyboard::Key::Escape && openRarityDropdownIndex)
                {
                    closeRarityDropdown();
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Up ||
                         keyEvent->code == sf::Keyboard::Key::Down)
                {
                    if (!openRarityDropdownIndex)
                    {
                        openRarityDropdown(*activeRarityValueIndex);
                    }
                    moveRarityDropdownSelection(keyEvent->code == sf::Keyboard::Key::Down ? 1 : -1);
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Enter)
                {
                    if (!openRarityDropdownIndex)
                    {
                        openRarityDropdown(*activeRarityValueIndex);
                    }
                    else
                    {
                        chooseRarityDropdownItem(rarityDropdownSelection);
                    }
                    handledDropdownKey = true;
                }
            }
            else if (editorMode == EditorMode::Cards && activeActionReference)
            {
                if (keyEvent->code == sf::Keyboard::Key::Escape && openActionDropdownIndex)
                {
                    closeActionDropdown();
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Up ||
                         keyEvent->code == sf::Keyboard::Key::Down)
                {
                    if (!openActionDropdownIndex)
                    {
                        openActionDropdown(*activeActionReference, false);
                    }
                    moveActionDropdownSelection(keyEvent->code == sf::Keyboard::Key::Down ? 1 : -1);
                    handledDropdownKey = true;
                }
                else if (keyEvent->code == sf::Keyboard::Key::Enter && openActionDropdownIndex)
                {
                    chooseActionDropdownItem(actionDropdownSelection);
                    handledDropdownKey = true;
                }
            }

            if (!handledDropdownKey && keyEvent->code == sf::Keyboard::Key::Escape)
            {
                shouldClose = requestTransition(PendingTransition::CloseScreen);
            }
            else if (!handledDropdownKey && keyEvent->code == sf::Keyboard::Key::Tab)
            {
                moveFocus(keyEvent->shift ? -1 : 1);
                ensureActiveFieldVisible();
            }
            else if (!handledDropdownKey && keyEvent->code == sf::Keyboard::Key::Enter &&
                     !(!focusOrder.empty() && focusOrder[focusIndex]->isActive() && focusOrder[focusIndex]->isToggle()) &&
                     !(editorMode == EditorMode::Cards && cardSearchField.isActive()) &&
                     !(editorMode == EditorMode::Actions && actionSearchField.isActive()))
            {
                if (editorMode == EditorMode::Cards)
                {
                    if (hasUnsavedCardChanges())
                    {
                        saveCurrentCard();
                    }
                }
                else
                {
                    saveCurrentAction();
                }
            }
        }

        if (const auto* mousePressed = event.getIf<sf::Event::MouseButtonPressed>())
        {
            const sf::Vector2f mouse = window.mapPixelToCoords(mousePressed->position);
            if (mousePressed->button == sf::Mouse::Button::Left)
            {
                shouldClose = handleClick(mouse) || shouldClose;
            }
        }

        if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
        {
            const sf::Vector2f mouse = window.mapPixelToCoords(wheel->position);
            const std::optional<RarityDropdownLayout> rarityLayout = rarityDropdownLayout();
            const std::optional<ActionDropdownLayout> dropdownLayout = actionDropdownLayout();
            const std::optional<ActionKindDropdownLayout> actionKindLayout = actionKindDropdownLayout();
            if (editorMode == EditorMode::Cards && rarityLayout && rarityLayout->bounds.contains(mouse))
            {
                moveRarityDropdownSelection(wheel->delta < 0.0f ? 1 : -1);
            }
            else if (editorMode == EditorMode::Cards && dropdownLayout && dropdownLayout->bounds.contains(mouse))
            {
                moveActionDropdownSelection(wheel->delta < 0.0f ? 1 : -1);
            }
            else if (editorMode == EditorMode::Actions && actionKindLayout && actionKindLayout->bounds.contains(mouse))
            {
                moveActionKindDropdownSelection(wheel->delta < 0.0f ? 1 : -1);
            }
            else if (isInListPanel(mouse))
            {
                if (editorMode == EditorMode::Cards)
                {
                    scrollCardList(wheel->delta < 0.0f ? 1 : -1);
                }
                else
                {
                    scrollActionList(wheel->delta < 0.0f ? 1 : -1);
                }
            }
            else if (editorMode == EditorMode::Cards && isInArrayViewport(mouse))
            {
                scrollEditorForm(wheel->delta < 0.0f ? 1 : -1);
            }
            else if (editorMode == EditorMode::Actions && isInActionTargetFilterViewport(mouse))
            {
                scrollActionTargetFilters(wheel->delta < 0.0f ? 1 : -1);
            }
        }

        window.setView(previousView);
        return shouldClose;
    }

    void update(sf::RenderWindow& window, float deltaTime)
    {
        layoutArrayControls();
        const sf::View previousView = window.getView();
        window.setView(makeEditorView(window));
        const sf::Vector2f mouse = bayou::client::uiPointerPosition(window);
        window.setView(previousView);

        backButton.update(mouse);
        instructionsButton.update(mouse);
        instructionsBackButton.update(mouse);
        if (instructionsVisible)
        {
            return;
        }
        if (unsavedChangesPopupVisible)
        {
            saveChangesButton.update(mouse);
            discardChangesButton.update(mouse);
            keepEditingButton.update(mouse);
            return;
        }
        newButton.update(mouse);
        refreshButton.update(mouse);
        const bool hasSavedSelection = editorMode == EditorMode::Cards
            ? selectedCard && *selectedCard < cards.size()
            : selectedAction && *selectedAction < actions.size();
        if (editorMode == EditorMode::Cards)
        {
            copyButton.setEnabled(hasSavedSelection);
        }
        else
        {
            copyActionButton.setEnabled(hasSavedSelection);
        }
        deleteButton.setEnabled(hasSavedSelection);
        copyButton.update(mouse);
        copyActionButton.update(mouse);
        saveButton.setEnabled(hasUnsavedCardChanges());
        saveButton.update(mouse);
        saveActionButton.update(mouse);
        if (editorMode==EditorMode::BoardMarkers) {markerEditor.update(mouse,deltaTime);return;}
        if (editorMode==EditorMode::Abilities) {abilityEditor.update(mouse,deltaTime);return;}
        deleteButton.update(mouse);
        editorTabs.update(mouse);
        if (editorMode == EditorMode::Actions)
        {
            hoveredCard.reset();
            hoveredAction = actionIndexAt(mouse);
            hoveredRarityDropdownItem.reset();
            hoveredActionDropdownItem.reset();
            hoveredActionKindDropdownItem.reset();
            hoveredActionLink.reset();
            layoutActionFields();
            hoveredActionKindDropdownItem = actionKindDropdownItemAt(mouse);
            addActionTargetFilterButton.update(mouse);
            for (EditorButton& button : removeActionTargetFilterButtons)
            {
                button.update(mouse);
            }
            if (!focusOrder.empty() && focusIndex < focusOrder.size())
            {
                focusOrder[focusIndex]->updateCursor(deltaTime);
            }
            return;
        }
        hoveredAction.reset();
        hoveredCard = cardIndexAt(mouse);
        hoveredRarityDropdownItem = rarityDropdownItemAt(mouse);
        hoveredActionDropdownItem = actionDropdownItemAt(mouse);
        hoveredActionLink.reset();
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            if (isVisibleInArrayViewport(actionRefFields[i].bounds()) && linkedActionIndex(i) &&
                actionLinkButtonBounds(i).contains(mouse))
            {
                hoveredActionLink = i;
                break;
            }
        }
        addTraitButton.update(mouse);
        addKeywordButton.update(mouse);
        addPassiveButton.update(mouse);
        addIntegerButton.update(mouse);
        addStringButton.update(mouse);
        addListButton.update(mouse);
        addActionRefButton.update(mouse);
        for (EditorButton& button : removeTraitButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : removeKeywordButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : removePassiveButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : removeIntegerButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : removeStringButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : removeListButtons)
        {
            button.update(mouse);
        }
        for (EditorButton& button : addListValueButtons)
        {
            button.update(mouse);
        }
        for (std::vector<EditorButton>& buttons : removeListValueButtons)
        {
            for (EditorButton& button : buttons)
            {
                button.update(mouse);
            }
        }
        for (EditorButton& button : removeActionRefButtons)
        {
            button.update(mouse);
        }
        if (!focusOrder.empty() && focusIndex < focusOrder.size())
        {
            focusOrder[focusIndex]->updateCursor(deltaTime);
        }
    }

    void render(sf::RenderWindow& window)
    {
        const int surface = static_cast<int>(editorMode) | (instructionsVisible ? 2 : 0) |
            (unsavedChangesPopupVisible ? 4 : 0);
        if (surface != lastAudioSurface && lastAudioSurface >= 0)
            bayou::client::emitUiSound(surface < lastAudioSurface
                ? bayou::client::UiSound::Close : bayou::client::UiSound::Open);
        lastAudioSurface = surface;
        const sf::View previousView = window.getView();
        window.setView(makeEditorView(window));
        // The main compositor owns the supplied Gloomthorn reference backdrop.
        // Do not paint an opaque editor-sized rectangle over it; the editor's
        // mounted panels provide the local contrast it needs.
        drawHeader(window);
        if (instructionsVisible)
        {
            drawInstructions(window);
        }
        else
        {
            if (editorMode==EditorMode::Abilities) abilityEditor.draw(window);
            else if (editorMode==EditorMode::BoardMarkers) markerEditor.draw(window);
            else drawListPanel(window);
            if (editorMode == EditorMode::Cards)
            {
                drawEditorPanel(window);
                drawPreviewPanel(window);
            }
            else
            {
                if (editorMode==EditorMode::Actions) drawActionEditorPanel(window);
            }
            if (unsavedChangesPopupVisible)
            {
                drawUnsavedChangesPopup(window);
            }
        }
        window.setView(previousView);
    }

#include "card_editor_ui_capture_checks.inl"

private:
    enum class EditorMode
    {
        Cards,
        Actions,
        Abilities,
        BoardMarkers
    };

    static constexpr float EditorTabX = 366.0f;
    static constexpr float EditorTabWidth = 97.0f;

    enum class PendingTransition
    {
        None,
        CloseScreen,
        ShowCards,
        ShowActions,
        ShowAbilities,
        ShowBoardMarkers,
        NewCard,
        NewAction,
        RefreshCards,
        RefreshActions,
        SelectCard,
        SelectAction
    };

    struct CardListResult
    {
        bool success = false;
        std::string message;
        std::vector<card_data::Card> cards;
        bool includesAbilities = false;
        bool includesPassives = false;
        bool includesMarkers = false;
    };

    struct CommandResult
    {
        bool success = false;
        std::string message;
    };

    struct ActionListResult
    {
        bool success = false;
        std::string message;
        std::vector<card_data::Action> actions;
    };

    struct StringListEditor
    {
        InputBox keyField;
        std::vector<InputBox> valueFields;
    };

    struct ActionDropdownLayout
    {
        sf::FloatRect bounds;
        std::size_t firstRow = 0;
        std::size_t visibleRows = 0;
    };

    struct RarityDropdownLayout
    {
        sf::FloatRect bounds;
        std::size_t firstRow = 0;
        std::size_t visibleRows = 0;
    };

    struct ActionKindDropdownLayout
    {
        sf::FloatRect bounds;
        std::size_t firstRow = 0;
        std::size_t visibleRows = 0;
    };

    static constexpr float ArrayViewportTop = 372.0f;
    static constexpr float ArrayViewportBottom = 676.0f;
    static constexpr float ArrayViewportHeight = ArrayViewportBottom - ArrayViewportTop;
    static constexpr float ArrayRowHeight = 32.0f;
    static constexpr float ArrayFramePadding = 8.0f;
    static constexpr float ArrayTrackX = EditorPanelX + EditorPanelWidth - 14.0f;

    sf::Font& font;
    CardEditorEndpoint endpoint;
    ActivatedAbilityEditor abilityEditor;
    BoardMarkerEditor markerEditor;
    EditorMode editorMode = EditorMode::Cards;
    int lastAudioSurface = -1;
    std::vector<card_data::Card> cards;
    std::vector<std::size_t> visibleCardIndices;
    std::optional<std::size_t> selectedCard;
    std::optional<std::size_t> hoveredCard;
    std::size_t listOffset = 0;
    std::vector<card_data::Action> actions;
    std::vector<std::size_t> visibleActionIndices;
    std::optional<std::size_t> selectedAction;
    std::optional<std::size_t> hoveredAction;
    std::size_t actionListOffset = 0;
    std::size_t actionTargetFilterOffset = 0;
    std::string status = "Ready";
    sf::Color statusColor = Muted;
    std::vector<InputBox*> focusOrder;
    std::size_t focusIndex = 0;
    float editorScroll = 0.0f;
    float editorContentHeight = 0.0f;
    struct ArraySectionLabel
    {
        std::string label;
        sf::Vector2f position;
        float ruleEnd = 756.0f;
    };
    std::vector<ArraySectionLabel> arraySectionLabels;
    sf::Texture previewTexture;
    bool hasPreviewImage = false;
    std::string previewMessage = "Enter an asset path";
    sf::Color previewMessageColor = Muted;
    bool instructionsVisible = false;
    float instructionScroll = 0.0f;
    float instructionContentHeight = 0.0f;
    struct InstructionLine
    {
        std::string text;
        sf::Vector2f position;
        sf::Color color;
        unsigned int size;
        bool section = false;
    };
    std::vector<InstructionLine> instructionLines;
    bool unsavedChangesPopupVisible = false;
    PendingTransition pendingTransition = PendingTransition::None;
    std::string pendingSelectionName;
    std::string unsavedChangesError;
    std::string savedCardForm;
    std::string savedActionForm;

    InputBox titleField;
    InputBox imageField;
    InputBox typeField;
    InputBox cardSearchField;
    InputBox actionSearchField;
    std::vector<InputBox> traitFields;
    std::vector<InputBox> keywordFields;
    std::vector<InputBox> passiveFields;
    std::vector<InputBox> intKeyFields;
    std::vector<InputBox> intValueFields;
    std::vector<InputBox> stringKeyFields;
    std::vector<InputBox> stringValueFields;
    std::vector<StringListEditor> listEditors;
    std::vector<InputBox> actionDisplayNameFields;
    std::vector<InputBox> actionRefFields;
    std::optional<std::size_t> openRarityDropdownIndex;
    std::size_t rarityDropdownOffset = 0;
    std::size_t rarityDropdownSelection = 0;
    std::optional<std::size_t> hoveredRarityDropdownItem;
    std::optional<std::size_t> openActionDropdownIndex;
    std::size_t actionDropdownOffset = 0;
    std::size_t actionDropdownSelection = 0;
    bool actionDropdownFiltering = false;
    std::optional<std::size_t> hoveredActionDropdownItem;
    bool actionKindDropdownOpen = false;
    std::size_t actionKindDropdownOffset = 0;
    std::size_t actionKindDropdownSelection = 0;
    std::optional<std::size_t> hoveredActionKindDropdownItem;
    std::optional<std::size_t> hoveredActionLink;
    sf::Texture actionLinkTexture;
    bool hasActionLinkTexture = false;
    InputBox actionNameField;
    InputBox actionStateField;
    InputBox actionNextStateField;
    InputBox actionKindField;
    InputBox actionPatternField;
    InputBox actionMinRangeField;
    InputBox actionMaxRangeField;
    InputBox actionDamageField;
    InputBox actionHealField;
    InputBox actionCanMoveField;
    InputBox actionCanAttackField;
    InputBox actionPassThroughField;
    InputBox actionLineOfSightField;
    bool serverSupportsSlow = false;
    bool serverSupportsAbilityObjects = false;
    bool serverSupportsPassives = false;
    bool serverSupportsMarkers = false;
    std::string tracesMarkerName;
    EditorButton tracesMarkerButton;
    InputBox cardAbilityReferenceField;
    InputBox sacrificeAbilityReferenceField;
    InputBox actionStatusTurnsField;
    InputBox actionSlowField;
    InputBox actionCooldownTurnsField;
    InputBox actionPushField;
    InputBox actionControlField;
    InputBox actionRepeatField;
    InputBox actionPullField;
    InputBox actionLifedrainField;
    InputBox actionPurifyField;
    InputBox actionRootedField;
    InputBox actionInfestField;
    std::vector<InputBox> actionTargetFilterFields;
    EditorButton backButton;
    EditorButton instructionsButton;
    EditorButton instructionsBackButton;
    EditorButton newButton;
    EditorButton refreshButton;
    EditorButton copyButton;
    EditorButton copyActionButton;
    EditorButton saveButton;
    EditorButton saveActionButton;
    EditorButton deleteButton;
    TabStrip editorTabs;
    EditorButton addTraitButton;
    EditorButton addKeywordButton;
    EditorButton addPassiveButton;
    EditorButton addIntegerButton;
    EditorButton addStringButton;
    EditorButton addListButton;
    EditorButton addActionRefButton;
    EditorButton addActionTargetFilterButton;
    EditorButton saveChangesButton;
    EditorButton discardChangesButton;
    EditorButton keepEditingButton;
    std::vector<EditorButton> removeTraitButtons;
    std::vector<EditorButton> removeKeywordButtons;
    std::vector<EditorButton> removePassiveButtons;
    std::vector<EditorButton> removeIntegerButtons;
    std::vector<EditorButton> removeStringButtons;
    std::vector<EditorButton> removeListButtons;
    std::vector<EditorButton> addListValueButtons;
    std::vector<std::vector<EditorButton>> removeListValueButtons;
    std::vector<EditorButton> removeActionRefButtons;
    std::vector<EditorButton> removeActionTargetFilterButtons;

    sf::View makeEditorView(const sf::RenderWindow& window) const
    {
        const sf::Vector2u windowSize = window.getSize();
        sf::FloatRect viewport({0.0f, 0.0f}, {1.0f, 1.0f});
        if (windowSize.x > 0 && windowSize.y > 0)
        {
            const float windowAspect = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);
            // Fit the authored editor itself. Empty side gutters cost text
            // resolution on narrow windows and mislead the header ornament fit.
            const float editorAspect = EditorWidth / EditorHeight;
            if (windowAspect > editorAspect)
            {
                viewport.size.x = editorAspect / windowAspect;
                viewport.position.x = (1.0f - viewport.size.x) * 0.5f;
            }
            else if (windowAspect < editorAspect)
            {
                viewport.size.y = windowAspect / editorAspect;
                viewport.position.y = (1.0f - viewport.size.y) * 0.5f;
            }
        }

        sf::View view(sf::FloatRect({0.0f, 0.0f}, {EditorWidth, EditorHeight}));
        view.setViewport(viewport);
        return view;
    }

    std::string endpointText() const
    {
        return fmt::format("{}:{}", endpoint.host, endpoint.port);
    }

    bool connectToServer(bayou::tls::Socket& socket) const
    {
        const std::optional<sf::IpAddress> address = sf::IpAddress::resolve(endpoint.host);
        if (!address)
        {
            return false;
        }
        socket.setServerName(endpoint.host);
        return socket.connect(*address, endpoint.port) == sf::Socket::Status::Done;
    }

    CardListResult fetchCardsFromServer() const
    {
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }

        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::CardListRequest) << card_data::CardListSchemaVersion;
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send card list request"};
        }

        sf::Packet response;
        if (socket.receive(response) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "No response from card server"};
        }

        std::uint8_t responseType = 0;
        bool success = false;
        std::string message;
        response >> responseType >> success >> message;
        if (!response || static_cast<network::MessageType>(responseType) != network::MessageType::CardListResponse)
        {
            socket.disconnect();
            return {false, "Unexpected card list response"};
        }

        if (!success)
        {
            socket.disconnect();
            return {false, message};
        }

        std::uint32_t count = 0;
        bool legacyFormat = false;
        bool actionIncludesNextState = false;
        bool actionIncludesControl = false;
        bool actionIncludesRepeat = false;
        bool actionIncludesInfest = false;
        bool actionIncludesPull = false;
        bool actionIncludesLifedrain = false;
        bool actionIncludesSlow = false;
        bool includesAbilities = false;
        bool includesPassives = false;
        bool includesMarkers = false;
        bool includesMarkerArt = false;
        if (!card_data::readCardListHeader(
                response,
                count,
                legacyFormat,
                &actionIncludesNextState,
                &actionIncludesControl,
                &actionIncludesRepeat,
                &actionIncludesInfest,
                &actionIncludesPull,
                &actionIncludesLifedrain,
                &actionIncludesSlow, &includesAbilities, &includesPassives, &includesMarkers, &includesMarkerArt))
        {
            socket.disconnect();
            return {false, "Unsupported card list payload"};
        }

        std::vector<card_data::Card> loadedCards;
        loadedCards.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            card_data::Card card;
            if (!card_data::readListedCard(
                    response,
                    card,
                    legacyFormat,
                    actionIncludesNextState,
                    actionIncludesControl,
                    actionIncludesRepeat,
                    actionIncludesInfest,
                    actionIncludesPull,
                    actionIncludesLifedrain,
                    actionIncludesSlow, includesAbilities, includesPassives, includesMarkers, includesMarkerArt))
            {
                socket.disconnect();
                return {false, "Invalid card list payload"};
            }
            normalizeCardImagePath(card);
            loadedCards.push_back(card);
        }

        socket.disconnect();
        return {success, message, std::move(loadedCards), includesAbilities, includesPassives, includesMarkers};
    }

    ActionListResult fetchActionsFromServer()
    {
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }

        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::ActionListRequest) << card_data::CardListSchemaVersion;
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send action list request"};
        }

        sf::Packet response;
        if (socket.receive(response) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "No response from card server"};
        }

        std::uint8_t responseType = 0;
        bool success = false;
        std::string message;
        std::uint32_t count = 0;
        response >> responseType >> success >> message;
        bool unversioned = false;
        if (!response || static_cast<network::MessageType>(responseType) != network::MessageType::ActionListResponse ||
            !card_data::readCardListHeader(response, count, unversioned, nullptr, nullptr, nullptr, nullptr,
                nullptr, nullptr, &serverSupportsSlow))
        {
            socket.disconnect();
            return {false, "Unexpected action list response"};
        }

        std::vector<card_data::Action> loadedActions;
        loadedActions.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            card_data::Action action;
            if (!card_data::readCatalogAction(response, action, serverSupportsSlow))
            {
                socket.disconnect();
                return {false, "Invalid action list payload"};
            }
            loadedActions.push_back(action);
        }
        socket.disconnect();
        return {success, message, std::move(loadedActions)};
    }

    CommandResult readCommandResponse(bayou::tls::Socket& socket, network::MessageType expectedResponseType, const std::string& action) const
    {
        sf::Packet response;
        if (socket.receive(response) != sf::Socket::Status::Done)
        {
            return {false, fmt::format("No response from card server while {}", action)};
        }

        std::uint8_t responseType = 0;
        bool success = false;
        std::string message;
        response >> responseType >> success >> message;
        if (!response || static_cast<network::MessageType>(responseType) != expectedResponseType)
        {
            return {false, fmt::format("Unexpected card server response while {}", action)};
        }
        return {success, message};
    }

    CommandResult saveCardToServer(const card_data::Card& inputCard) const
    {
        if (!serverSupportsPassives)
            return {false, "Card editing requires a card server that supports separate Passives (schema 15)."};
        if (game_data::hasKeyword(inputCard.passives, "traces"))
        {
            if (!serverSupportsMarkers) return {false, "Traces requires a board marker-capable card server."};
            if (inputCard.tracesMarkerName.empty()) return {false, "Choose a saved board marker for Traces before saving."};
        }
        card_data::Card card = inputCard;
        normalizeCardImagePath(card);

        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }

        sf::Packet request;
        request << static_cast<std::uint8_t>(serverSupportsMarkers ? network::MessageType::CardUpsertWithMarkersRequest : network::MessageType::CardUpsertWithPassivesRequest);
        card_data::writeCard(request, card, false, true, true, serverSupportsMarkers);
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send card save request"};
        }

        CommandResult result = readCommandResponse(socket, network::MessageType::CardUpsertResponse, "saving card");
        socket.disconnect();
        return result;
    }

    CommandResult updateCardOnServer(const std::string& originalTitle, const card_data::Card& inputCard) const
    {
        if (!serverSupportsPassives)
            return {false, "Card editing requires a card server that supports separate Passives (schema 15)."};
        if (game_data::hasKeyword(inputCard.passives, "traces"))
        {
            if (!serverSupportsMarkers) return {false, "Traces requires a board marker-capable card server."};
            if (inputCard.tracesMarkerName.empty()) return {false, "Choose a saved board marker for Traces before saving."};
        }
        card_data::Card card = inputCard;
        normalizeCardImagePath(card);

        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }

        sf::Packet request;
        request << static_cast<std::uint8_t>(serverSupportsMarkers ? network::MessageType::CardUpdateWithMarkersRequest : network::MessageType::CardUpdateWithPassivesRequest);
        request << originalTitle;
        card_data::writeCard(request, card, false, true, true, serverSupportsMarkers);
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send card update request"};
        }

        CommandResult result = readCommandResponse(socket, network::MessageType::CardUpdateResponse, "updating card");
        socket.disconnect();
        return result;
    }

    CommandResult deleteCardFromServer(const std::string& title) const
    {
        if (!serverSupportsPassives)
            return {false, "Card editing requires a card server that supports separate Passives (schema 15)."};
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }

        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::CardDeleteRequest);
        request << title;
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send card delete request"};
        }

        CommandResult result = readCommandResponse(socket, network::MessageType::CardDeleteResponse, "deleting card");
        socket.disconnect();
        return result;
    }

    CommandResult saveActionToServer(const card_data::Action& action) const
    {
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }
        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::ActionUpsertRequest);
        if (action.slow > 0 && !serverSupportsSlow)
            return {false, "This card server does not support Slow yet"};
        card_data::writeAction(request, action, serverSupportsSlow);
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send action save request"};
        }
        CommandResult result = readCommandResponse(socket, network::MessageType::ActionUpsertResponse, "saving action");
        socket.disconnect();
        return result;
    }

    CommandResult updateActionOnServer(const std::string& originalName, const card_data::Action& action) const
    {
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }
        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::ActionUpdateRequest) << originalName;
        if (action.slow > 0 && !serverSupportsSlow)
            return {false, "This card server does not support Slow yet"};
        card_data::writeAction(request, action, serverSupportsSlow);
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send action update request"};
        }
        CommandResult result = readCommandResponse(socket, network::MessageType::ActionUpdateResponse, "updating action");
        socket.disconnect();
        return result;
    }

    CommandResult deleteActionFromServer(const std::string& name) const
    {
        bayou::tls::Socket socket;
        if (!connectToServer(socket))
        {
            return {false, "Failed to connect to card server " + endpointText()};
        }
        sf::Packet request;
        request << static_cast<std::uint8_t>(network::MessageType::ActionDeleteRequest) << name;
        if (socket.send(request) != sf::Socket::Status::Done)
        {
            socket.disconnect();
            return {false, "Failed to send action delete request"};
        }
        CommandResult result = readCommandResponse(socket, network::MessageType::ActionDeleteResponse, "deleting action");
        socket.disconnect();
        return result;
    }

    void buildControls()
    {
        cardAbilityReferenceField=makeCompactField("",{470,32});
        sacrificeAbilityReferenceField=makeCompactField("",{470,32});
        backButton = EditorButton(font, "Back", {1124.0f, 22.0f}, {112.0f, 38.0f}, sf::Color(28, 39, 44));
        instructionsButton = EditorButton(font, "Instructions", {970.0f, 22.0f}, {142.0f, 38.0f}, AccentDark);
        instructionsBackButton = EditorButton(font, "Back to Editor", {1060.0f, 22.0f}, {176.0f, 38.0f}, AccentDark);
        editorTabs.setActive(static_cast<std::size_t>(editorMode));
        newButton = EditorButton(font, "New", {42.0f, 690.0f}, {96.0f, 42.0f}, sf::Color(28, 39, 44));
        refreshButton = EditorButton(font, "Refresh", {150.0f, 690.0f}, {120.0f, 42.0f}, sf::Color(28, 39, 44));
        copyButton = EditorButton(font, "Copy Card", {42.0f, 642.0f}, {228.0f, 38.0f}, AccentDark);
        copyActionButton = EditorButton(font, "Copy Action", {42.0f, 642.0f}, {228.0f, 38.0f}, AccentDark);
        saveButton = EditorButton(font, "Save Card", {660.0f, 690.0f}, {156.0f, 42.0f}, AccentDark);
        saveButton.setEnabled(false);
        saveActionButton = EditorButton(font, "Save Action", {660.0f, 690.0f}, {156.0f, 42.0f}, AccentDark);
        deleteButton = EditorButton(font, "Delete", {528.0f, 690.0f}, {120.0f, 42.0f}, Warn);
        addTraitButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addKeywordButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        tracesMarkerButton = EditorButton(font, "Choose marker", {340.0f, 372.0f}, {392.0f, 32.0f}, AccentDark);
        addPassiveButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addIntegerButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addStringButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addListButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addActionRefButton = EditorButton(font, "+", {778.0f, 372.0f}, {32.0f, 28.0f}, AccentDark);
        addActionTargetFilterButton = EditorButton(font, "+", {1184.0f, 160.0f}, {32.0f, 28.0f}, AccentDark);
        saveChangesButton = EditorButton(font, "Save", {414.0f, 412.0f}, {136.0f, 42.0f}, AccentDark);
        discardChangesButton = EditorButton(font, "Discard", {572.0f, 412.0f}, {136.0f, 42.0f}, Warn);
        keepEditingButton = EditorButton(font, "Keep Editing", {730.0f, 412.0f}, {154.0f, 42.0f}, sf::Color(28, 39, 44));
        // These fields have their own captions. Leave the built-in labels empty.
        titleField = InputBox(font, "", {340.0f, 168.0f}, {470.0f, 38.0f});
        imageField = InputBox(font, "", {340.0f, 238.0f}, {470.0f, 38.0f});
        typeField = InputBox(font, "", {340.0f, 308.0f}, {470.0f, 38.0f});
        cardSearchField = InputBox(font, "", {42.0f, 166.0f}, {230.0f, 36.0f});
        cardSearchField.setPlaceholder("Filter by title");
        actionSearchField = InputBox(font, "", {42.0f, 166.0f}, {230.0f, 36.0f});
        actionSearchField.setPlaceholder("Filter by title");
        actionNameField = InputBox(font, "", {340.0f, 166.0f}, {470.0f, 34.0f});
        actionStateField = makeCompactField("0", {210.0f, 32.0f});
        actionNextStateField = makeCompactField("0", {210.0f, 32.0f});
        actionKindField = makeCompactField("slide", {210.0f, 32.0f});
        actionKindField.setRightContentInset(28.0f);
        actionPatternField = makeCompactField("omni", {210.0f, 32.0f});
        actionMinRangeField = makeCompactField("1", {210.0f, 32.0f});
        actionMaxRangeField = makeCompactField("1", {210.0f, 32.0f});
        actionDamageField = makeCompactField("0", {210.0f, 32.0f});
        actionHealField = makeCompactField("0", {100.0f, 32.0f});
        actionLifedrainField = makeCompactField("0", {100.0f, 32.0f});
        actionPurifyField = makeCompactField("0", {100.0f, 32.0f});
        actionRootedField = makeCompactField("0", {100.0f, 32.0f});
        actionCanMoveField = makeCompactField("1", {140.0f, 32.0f});
        actionCanAttackField = makeCompactField("0", {210.0f, 32.0f});
        actionPassThroughField = makeCompactField("0", {140.0f, 32.0f});
        actionLineOfSightField = makeCompactField("0", {210.0f, 32.0f});
        actionStatusTurnsField = makeCompactField("0", {110.0f, 32.0f});
        actionSlowField = makeCompactField("0", {100.0f, 32.0f});
        actionCooldownTurnsField = makeCompactField("0", {210.0f, 32.0f});
        actionPushField = makeCompactField("0", {110.0f, 32.0f});
        actionControlField = makeCompactField("0", {110.0f, 32.0f});
        actionRepeatField = makeCompactField("0", {110.0f, 32.0f});
        actionPullField = makeCompactField("0", {110.0f, 32.0f});
        actionInfestField = makeCompactField("", {294.0f, 32.0f});
        for (InputBox* field : {&actionCanMoveField, &actionCanAttackField,
                 &actionPassThroughField, &actionLineOfSightField, &actionPullField,
                 &actionLifedrainField, &actionPurifyField, &actionRootedField})
        {
            field->setToggleMode(true);
        }
        if (const std::optional<std::filesystem::path> path = resolveAssetImagePath("ui/action-link.png"))
        {
            hasActionLinkTexture = actionLinkTexture.loadFromFile(*path);
            actionLinkTexture.setSmooth(true);
        }
        rebuildFocusOrder();
        activateField(&titleField);
    }

    InputBox makeCompactField(const std::string& value, sf::Vector2f size)
    {
        InputBox field(font, "", {0.0f, 0.0f}, size);
        field.setValue(value);
        return field;
    }

    void updateIntegerToggleModes()
    {
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            // Match the actual, case-sensitive gameplay key, never the value:
            // a numeric count of 0 or 1 must remain a numeric input.
            intValueFields[i].setToggleMode(trim(intKeyFields[i].getValue()) == "canControl");
        }
    }

    InputBox makeActionReferenceField(const std::string& value)
    {
        // Leave room for the outline, link and remove controls on the same row.
        InputBox field = makeCompactField(value, {202.0f, ArrayRowHeight});
        field.setRightContentInset(28.0f);
        return field;
    }

    InputBox makeActionDisplayNameField(const std::string& value)
    {
        return makeCompactField(value, {176.0f, 32.0f});
    }

    EditorButton makeMiniButton(const std::string& label, sf::Color color)
    {
        return EditorButton(font, label, {0.0f, 0.0f}, {32.0f, 28.0f}, color);
    }

    void loadArrayFields(const card_data::Card& card)
    {
        traitFields.clear();
        keywordFields.clear();
        tracesMarkerName.clear();
        passiveFields.clear();
        intKeyFields.clear();
        intValueFields.clear();
        stringKeyFields.clear();
        stringValueFields.clear();
        listEditors.clear();
        actionDisplayNameFields.clear();
        actionRefFields.clear();

        for (const std::string& trait : card.traits)
        {
            traitFields.push_back(makeCompactField(trait, {392.0f, 32.0f}));
        }
        for (const std::string& keyword : card.keywords)
        {
            keywordFields.push_back(makeCompactField(keyword, {392.0f, 32.0f}));
        }
        tracesMarkerName=card.tracesMarkerName;
        for (const std::string& passive : card.passives)
        {
            passiveFields.push_back(makeCompactField(passive, {392.0f, 32.0f}));
        }
        for (const card_data::KeyIntPair& item : card.integerValues)
        {
            intKeyFields.push_back(makeCompactField(item.key, {182.0f, 32.0f}));
            intValueFields.push_back(makeCompactField(std::to_string(item.value), {210.0f, 32.0f}));
        }
        updateIntegerToggleModes();
        if (std::none_of(card.integerValues.begin(), card.integerValues.end(), [](const card_data::KeyIntPair& item) {
                return isDeckLimitField(item.key);
            }))
        {
            intKeyFields.push_back(makeCompactField(game_data::DeckLimitField, {182.0f, 32.0f}));
            intValueFields.push_back(makeCompactField(std::to_string(defaultDeckLimit(card.type)), {210.0f, 32.0f}));
        }
        for (const card_data::KeyStringPair& item : card.stringValues)
        {
            stringKeyFields.push_back(makeCompactField(item.key, {182.0f, 32.0f}));
            stringValueFields.push_back(makeCompactField(item.value, {210.0f, 32.0f}));
        }
        for (const card_data::KeyStringList& item : card.stringLists)
        {
            if (lowerKey(item.key) == "actions")
            {
                continue;
            }
            StringListEditor editor;
            editor.keyField = makeCompactField(item.key, {210.0f, 32.0f});
            for (const std::string& value : item.values)
            {
                editor.valueFields.push_back(makeCompactField(value, {366.0f, 32.0f}));
            }
            listEditors.push_back(std::move(editor));
        }
        for (std::size_t i = 0; i < card.actionNames.size(); ++i)
        {
            const std::string& actionName = card.actionNames[i];
            const std::string displayName = i < card.actionDisplayNames.size() &&
                    !card.actionDisplayNames[i].empty()
                ? card.actionDisplayNames[i]
                : actionName;
            actionDisplayNameFields.push_back(makeActionDisplayNameField(displayName));
            actionRefFields.push_back(makeActionReferenceField(actionName));
        }
    }

    void rebuildFocusOrder()
    {
        focusOrder.clear();
        if (editorMode == EditorMode::Actions)
        {
            focusOrder = {
                &actionSearchField,
                &actionNameField,
                &actionStateField,
                &actionNextStateField,
                &actionPatternField,
                &actionMinRangeField,
                &actionMaxRangeField,
                &actionDamageField,
                &actionHealField,
                &actionCanMoveField,
                &actionCanAttackField,
                &actionPassThroughField,
                &actionLineOfSightField,
                &actionStatusTurnsField,
                &actionSlowField,
                &actionCooldownTurnsField,
                &actionPushField,
                &actionControlField,
                &actionRepeatField,
                &actionPullField,
                &actionLifedrainField,
                &actionRootedField, &actionPurifyField,
                &actionInfestField,
            };
            for (InputBox& field : actionTargetFilterFields)
            {
                focusOrder.push_back(&field);
            }
            focusIndex = std::min(focusIndex, focusOrder.size() - 1);
            return;
        }
        focusOrder.push_back(&cardSearchField);
        focusOrder.push_back(&titleField);
        focusOrder.push_back(&imageField);
        focusOrder.push_back(&typeField);
        if (serverSupportsAbilityObjects) {focusOrder.push_back(&cardAbilityReferenceField);focusOrder.push_back(&sacrificeAbilityReferenceField);}
        for (InputBox& field : traitFields)
        {
            focusOrder.push_back(&field);
        }
        for (InputBox& field : keywordFields)
        {
            focusOrder.push_back(&field);
        }
        for (InputBox& field : passiveFields)
        {
            focusOrder.push_back(&field);
        }
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            focusOrder.push_back(&intKeyFields[i]);
            focusOrder.push_back(&intValueFields[i]);
        }
        for (std::size_t i = 0; i < stringKeyFields.size() && i < stringValueFields.size(); ++i)
        {
            focusOrder.push_back(&stringKeyFields[i]);
            focusOrder.push_back(&stringValueFields[i]);
        }
        for (StringListEditor& editor : listEditors)
        {
            focusOrder.push_back(&editor.keyField);
            for (InputBox& field : editor.valueFields)
            {
                focusOrder.push_back(&field);
            }
        }
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            if (i < actionDisplayNameFields.size())
            {
                focusOrder.push_back(&actionDisplayNameFields[i]);
            }
            focusOrder.push_back(&actionRefFields[i]);
        }
        focusIndex = std::min(focusIndex, focusOrder.empty() ? 0 : focusOrder.size() - 1);
    }

    void activateField(InputBox* target)
    {
        if (focusOrder.empty())
        {
            return;
        }

        if (target != &cardSearchField)
        {
            cardSearchField.setActive(false);
        }
        if (target != &actionSearchField)
        {
            actionSearchField.setActive(false);
        }
        for (std::size_t i = 0; i < focusOrder.size(); ++i)
        {
            const bool active = focusOrder[i] == target;
            focusOrder[i]->setActive(active);
            if (active)
            {
                focusIndex = i;
            }
        }
    }

    bool isRarityField(std::size_t index) const
    {
        return index < stringKeyFields.size() && index < stringValueFields.size() &&
            trim(stringKeyFields[index].getValue()) == "rarity";
    }

    std::optional<std::size_t> rarityValueIndex(const InputBox* field) const
    {
        for (std::size_t i = 0; i < stringValueFields.size(); ++i)
        {
            if (&stringValueFields[i] == field && isRarityField(i))
            {
                return i;
            }
        }
        return std::nullopt;
    }

    std::optional<std::size_t> actionReferenceIndex(const InputBox* field) const
    {
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            if (&actionRefFields[i] == field)
            {
                return i;
            }
        }
        return std::nullopt;
    }

    std::optional<std::size_t> linkedActionIndex(std::size_t referenceIndex) const
    {
        if (referenceIndex >= actionRefFields.size())
        {
            return std::nullopt;
        }
        const std::string name = trim(actionRefFields[referenceIndex].getValue());
        const auto found = std::find_if(actions.begin(), actions.end(), [&](const card_data::Action& action) {
            return action.name == name;
        });
        if (found == actions.end())
        {
            return std::nullopt;
        }
        return static_cast<std::size_t>(found - actions.begin());
    }

    std::vector<std::size_t> filteredActionIndices() const
    {
        std::vector<std::size_t> matches;
        if (!openActionDropdownIndex || *openActionDropdownIndex >= actionRefFields.size())
        {
            return matches;
        }

        const std::string query = lowerKey(trim(actionRefFields[*openActionDropdownIndex].getValue()));
        for (std::size_t i = 0; i < actions.size(); ++i)
        {
            if (!actionDropdownFiltering || query.empty() || lowerKey(actions[i].name).find(query) != std::string::npos)
            {
                matches.push_back(i);
            }
        }
        return matches;
    }

    std::optional<ActionDropdownLayout> actionDropdownLayout() const
    {
        if (!openActionDropdownIndex || *openActionDropdownIndex >= actionRefFields.size())
        {
            return std::nullopt;
        }
        const sf::FloatRect fieldBounds = actionRefFields[*openActionDropdownIndex].bounds();
        if (!isVisibleInArrayViewport(fieldBounds))
        {
            return std::nullopt;
        }

        const std::vector<std::size_t> matches = filteredActionIndices();
        const std::size_t desiredRows = std::max<std::size_t>(
            1,
            std::min<std::size_t>(VisibleActionDropdownRows, matches.size()));
        // The first reference has a column heading immediately above it.
        // Keep the whole heading visible when the menu has to open upwards.
        const float aboveGap = ArrayDropdownGap +
            (*openActionDropdownIndex == 0 ? ActionReferenceHeadingHeight : 0.0f);
        const float belowSpace = std::max(
            0.0f,
            ArrayViewportBottom - (fieldBounds.position.y + fieldBounds.size.y + ArrayDropdownGap));
        const float aboveSpace = std::max(
            0.0f,
            fieldBounds.position.y - ArrayViewportTop - aboveGap);
        const std::size_t belowRows = static_cast<std::size_t>(belowSpace / ActionDropdownRowHeight);
        const std::size_t aboveRows = static_cast<std::size_t>(aboveSpace / ActionDropdownRowHeight);
        const bool placeBelow = belowRows >= desiredRows || belowRows >= aboveRows;
        const std::size_t availableRows = placeBelow ? belowRows : aboveRows;
        if (availableRows == 0)
        {
            return std::nullopt;
        }

        ActionDropdownLayout layout;
        layout.visibleRows = std::min(desiredRows, availableRows);
        const std::size_t maximumOffset = matches.size() > layout.visibleRows
            ? matches.size() - layout.visibleRows
            : 0;
        layout.firstRow = std::min(actionDropdownOffset, maximumOffset);
        const float height = static_cast<float>(layout.visibleRows) * ActionDropdownRowHeight;
        const float y = placeBelow
            ? fieldBounds.position.y + fieldBounds.size.y + ArrayDropdownGap
            : fieldBounds.position.y - height - aboveGap;
        layout.bounds = sf::FloatRect({fieldBounds.position.x, y}, {fieldBounds.size.x, height});
        return layout;
    }

    void closeActionDropdown()
    {
        if (openActionDropdownIndex) bayou::client::emitUiSound(bayou::client::UiSound::Close);
        closeRarityDropdown();
        closeActionKindDropdown();
        openActionDropdownIndex.reset();
        actionDropdownOffset = 0;
        actionDropdownSelection = 0;
        actionDropdownFiltering = false;
        hoveredActionDropdownItem.reset();
    }

    void ensureActionDropdownSelectionVisible()
    {
        const std::vector<std::size_t> matches = filteredActionIndices();
        if (matches.empty())
        {
            actionDropdownSelection = 0;
            actionDropdownOffset = 0;
            return;
        }
        actionDropdownSelection = std::min(actionDropdownSelection, matches.size() - 1);
        const std::optional<ActionDropdownLayout> layout = actionDropdownLayout();
        if (!layout)
        {
            return;
        }
        if (actionDropdownSelection < actionDropdownOffset)
        {
            actionDropdownOffset = actionDropdownSelection;
        }
        else if (actionDropdownSelection >= actionDropdownOffset + layout->visibleRows)
        {
            actionDropdownOffset = actionDropdownSelection - layout->visibleRows + 1;
        }
    }

    void openActionDropdown(std::size_t referenceIndex, bool filterByCurrentValue)
    {
        closeRarityDropdown();
        if (referenceIndex >= actionRefFields.size())
        {
            closeActionDropdown();
            return;
        }
        openActionDropdownIndex = referenceIndex;
        bayou::client::emitUiSound(bayou::client::UiSound::Open);
        actionDropdownFiltering = filterByCurrentValue;
        actionDropdownOffset = 0;
        actionDropdownSelection = 0;
        if (!filterByCurrentValue)
        {
            if (const std::optional<std::size_t> linkedIndex = linkedActionIndex(referenceIndex))
            {
                const std::vector<std::size_t> matches = filteredActionIndices();
                const auto found = std::find(matches.begin(), matches.end(), *linkedIndex);
                if (found != matches.end())
                {
                    actionDropdownSelection = static_cast<std::size_t>(found - matches.begin());
                }
            }
        }
        ensureActionDropdownSelectionVisible();
    }

    void moveActionDropdownSelection(int delta)
    {
        const std::vector<std::size_t> matches = filteredActionIndices();
        if (matches.empty())
        {
            return;
        }
        const int next = std::clamp(
            static_cast<int>(actionDropdownSelection) + delta,
            0,
            static_cast<int>(matches.size()) - 1);
        actionDropdownSelection = static_cast<std::size_t>(next);
        ensureActionDropdownSelectionVisible();
    }

    void chooseActionDropdownItem(std::size_t filteredIndex)
    {
        const std::vector<std::size_t> matches = filteredActionIndices();
        if (!openActionDropdownIndex || *openActionDropdownIndex >= actionRefFields.size() ||
            filteredIndex >= matches.size())
        {
            return;
        }
        const std::size_t referenceIndex = *openActionDropdownIndex;
        bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        const std::string& actionName = actions[matches[filteredIndex]].name;
        actionRefFields[referenceIndex].setValue(actionName);
        if (referenceIndex < actionDisplayNameFields.size() &&
            trim(actionDisplayNameFields[referenceIndex].getValue()).empty())
        {
            actionDisplayNameFields[referenceIndex].setValue(actionName);
        }
        closeActionDropdown();
    }

    std::optional<std::size_t> actionDropdownItemAt(sf::Vector2f mouse) const
    {
        const std::optional<ActionDropdownLayout> layout = actionDropdownLayout();
        if (!layout || !layout->bounds.contains(mouse))
        {
            return std::nullopt;
        }
        const std::vector<std::size_t> matches = filteredActionIndices();
        if (matches.empty())
        {
            return std::nullopt;
        }
        const std::size_t row = static_cast<std::size_t>(
            (mouse.y - layout->bounds.position.y) / ActionDropdownRowHeight);
        const std::size_t filteredIndex = layout->firstRow + row;
        if (row >= layout->visibleRows || filteredIndex >= matches.size())
        {
            return std::nullopt;
        }
        return filteredIndex;
    }

    std::optional<ActionKindDropdownLayout> actionKindDropdownLayout() const
    {
        if (!actionKindDropdownOpen)
        {
            return std::nullopt;
        }

        const sf::FloatRect fieldBounds = actionKindField.bounds();
        const std::size_t desiredRows = ActionKindOptions.size();
        const float dropdownTop = EditorPanelY + 52.0f;
        const float dropdownBottom = EditorPanelY + PanelHeight - 68.0f;
        const float belowSpace = std::max(
            0.0f,
            dropdownBottom - (fieldBounds.position.y + fieldBounds.size.y + 2.0f));
        const float aboveSpace = std::max(
            0.0f,
            fieldBounds.position.y - dropdownTop - 2.0f);
        const std::size_t belowRows = static_cast<std::size_t>(belowSpace / ActionKindDropdownRowHeight);
        const std::size_t aboveRows = static_cast<std::size_t>(aboveSpace / ActionKindDropdownRowHeight);
        const bool placeBelow = belowRows >= desiredRows || belowRows >= aboveRows;
        const std::size_t availableRows = placeBelow ? belowRows : aboveRows;
        if (availableRows == 0)
        {
            return std::nullopt;
        }

        ActionKindDropdownLayout layout;
        layout.visibleRows = std::min(desiredRows, availableRows);
        const std::size_t maximumOffset = ActionKindOptions.size() > layout.visibleRows
            ? ActionKindOptions.size() - layout.visibleRows
            : 0;
        layout.firstRow = std::min(actionKindDropdownOffset, maximumOffset);
        const float height = static_cast<float>(layout.visibleRows) * ActionKindDropdownRowHeight;
        const float y = placeBelow
            ? fieldBounds.position.y + fieldBounds.size.y + 2.0f
            : fieldBounds.position.y - height - 2.0f;
        // The groups of two switches are wider than the field above them.
        // Cover the whole left column so half a switch never shows through.
        const float width = std::max(fieldBounds.size.x,
            actionPatternField.bounds().position.x - fieldBounds.position.x - 5.0f);
        layout.bounds = sf::FloatRect({fieldBounds.position.x, y}, {width, height});
        return layout;
    }

    void closeActionKindDropdown()
    {
        if (actionKindDropdownOpen) bayou::client::emitUiSound(bayou::client::UiSound::Close);
        actionKindDropdownOpen = false;
        actionKindDropdownOffset = 0;
        actionKindDropdownSelection = 0;
        hoveredActionKindDropdownItem.reset();
    }

    void ensureActionKindDropdownSelectionVisible()
    {
        if (!actionKindDropdownOpen)
        {
            return;
        }
        const std::optional<ActionKindDropdownLayout> layout = actionKindDropdownLayout();
        if (!layout)
        {
            return;
        }
        actionKindDropdownSelection = std::min(
            actionKindDropdownSelection, ActionKindOptions.size() - 1);
        if (actionKindDropdownSelection < actionKindDropdownOffset)
        {
            actionKindDropdownOffset = actionKindDropdownSelection;
        }
        else if (actionKindDropdownSelection >= actionKindDropdownOffset + layout->visibleRows)
        {
            actionKindDropdownOffset = actionKindDropdownSelection - layout->visibleRows + 1;
        }
    }

    void openActionKindDropdown()
    {
        closeActionDropdown();
        actionKindDropdownOpen = true;
        bayou::client::emitUiSound(bayou::client::UiSound::Open);
        actionKindDropdownOffset = 0;
        actionKindDropdownSelection = 0;
        const std::string currentValue = lowerKey(trim(actionKindField.getValue()));
        for (std::size_t i = 0; i < ActionKindOptions.size(); ++i)
        {
            if (currentValue == ActionKindOptions[i])
            {
                actionKindDropdownSelection = i;
                break;
            }
        }
        ensureActionKindDropdownSelectionVisible();
    }

    void moveActionKindDropdownSelection(int delta)
    {
        if (!actionKindDropdownOpen)
        {
            return;
        }
        actionKindDropdownSelection = static_cast<std::size_t>(std::clamp(
            static_cast<int>(actionKindDropdownSelection) + delta,
            0,
            static_cast<int>(ActionKindOptions.size()) - 1));
        ensureActionKindDropdownSelectionVisible();
    }

    void chooseActionKindDropdownItem(std::size_t optionIndex)
    {
        if (!actionKindDropdownOpen || optionIndex >= ActionKindOptions.size())
        {
            return;
        }
        actionKindField.setValue(ActionKindOptions[optionIndex]);
        bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        closeActionKindDropdown();
    }

    std::optional<std::size_t> actionKindDropdownItemAt(sf::Vector2f mouse) const
    {
        const std::optional<ActionKindDropdownLayout> layout = actionKindDropdownLayout();
        if (!layout || !layout->bounds.contains(mouse))
        {
            return std::nullopt;
        }
        const std::size_t row = static_cast<std::size_t>(
            (mouse.y - layout->bounds.position.y) / ActionKindDropdownRowHeight);
        const std::size_t optionIndex = layout->firstRow + row;
        if (row >= layout->visibleRows || optionIndex >= ActionKindOptions.size())
        {
            return std::nullopt;
        }
        return optionIndex;
    }

    std::optional<RarityDropdownLayout> rarityDropdownLayout() const
    {
        if (!openRarityDropdownIndex || !isRarityField(*openRarityDropdownIndex))
        {
            return std::nullopt;
        }
        const sf::FloatRect fieldBounds = stringValueFields[*openRarityDropdownIndex].bounds();
        if (!isVisibleInArrayViewport(fieldBounds))
        {
            return std::nullopt;
        }

        const std::size_t desiredRows = std::min<std::size_t>(
            VisibleRarityDropdownRows, CardRarityOptions.size());
        const float belowSpace = std::max(
            0.0f,
            ArrayViewportBottom - (fieldBounds.position.y + fieldBounds.size.y + ArrayDropdownGap));
        const float aboveSpace = std::max(
            0.0f,
            fieldBounds.position.y - ArrayViewportTop - ArrayDropdownGap);
        const std::size_t belowRows = static_cast<std::size_t>(belowSpace / RarityDropdownRowHeight);
        const std::size_t aboveRows = static_cast<std::size_t>(aboveSpace / RarityDropdownRowHeight);
        const bool placeBelow = belowRows >= desiredRows || belowRows >= aboveRows;
        const std::size_t availableRows = placeBelow ? belowRows : aboveRows;
        if (availableRows == 0)
        {
            return std::nullopt;
        }

        RarityDropdownLayout layout;
        layout.visibleRows = std::min(desiredRows, availableRows);
        const std::size_t maximumOffset = CardRarityOptions.size() > layout.visibleRows
            ? CardRarityOptions.size() - layout.visibleRows
            : 0;
        layout.firstRow = std::min(rarityDropdownOffset, maximumOffset);
        const float height = static_cast<float>(layout.visibleRows) * RarityDropdownRowHeight;
        const float y = placeBelow
            ? fieldBounds.position.y + fieldBounds.size.y + ArrayDropdownGap
            : fieldBounds.position.y - height - ArrayDropdownGap;
        layout.bounds = sf::FloatRect({fieldBounds.position.x, y}, {fieldBounds.size.x, height});
        return layout;
    }

    void closeRarityDropdown()
    {
        if (openRarityDropdownIndex) bayou::client::emitUiSound(bayou::client::UiSound::Close);
        openRarityDropdownIndex.reset();
        rarityDropdownOffset = 0;
        rarityDropdownSelection = 0;
        hoveredRarityDropdownItem.reset();
    }

    void ensureRarityDropdownSelectionVisible()
    {
        if (!openRarityDropdownIndex || !isRarityField(*openRarityDropdownIndex))
        {
            return;
        }
        const std::optional<RarityDropdownLayout> layout = rarityDropdownLayout();
        if (!layout)
        {
            return;
        }
        rarityDropdownSelection = std::min(
            rarityDropdownSelection, CardRarityOptions.size() - 1);
        if (rarityDropdownSelection < rarityDropdownOffset)
        {
            rarityDropdownOffset = rarityDropdownSelection;
        }
        else if (rarityDropdownSelection >= rarityDropdownOffset + layout->visibleRows)
        {
            rarityDropdownOffset = rarityDropdownSelection - layout->visibleRows + 1;
        }
    }

    void openRarityDropdown(std::size_t valueIndex)
    {
        closeActionDropdown();
        if (!isRarityField(valueIndex))
        {
            closeRarityDropdown();
            return;
        }
        closeRarityDropdown();
        openRarityDropdownIndex = valueIndex;
        bayou::client::emitUiSound(bayou::client::UiSound::Open);
        const std::string currentValue = lowerKey(trim(stringValueFields[valueIndex].getValue()));
        for (std::size_t i = 0; i < CardRarityOptions.size(); ++i)
        {
            if (currentValue == CardRarityOptions[i])
            {
                rarityDropdownSelection = i;
                break;
            }
        }
        ensureRarityDropdownSelectionVisible();
    }

    void moveRarityDropdownSelection(int delta)
    {
        if (!openRarityDropdownIndex || !isRarityField(*openRarityDropdownIndex))
        {
            return;
        }
        rarityDropdownSelection = static_cast<std::size_t>(std::clamp(
            static_cast<int>(rarityDropdownSelection) + delta,
            0,
            static_cast<int>(CardRarityOptions.size()) - 1));
        ensureRarityDropdownSelectionVisible();
    }

    void chooseRarityDropdownItem(std::size_t optionIndex)
    {
        if (!openRarityDropdownIndex || !isRarityField(*openRarityDropdownIndex) ||
            optionIndex >= CardRarityOptions.size())
        {
            return;
        }
        stringValueFields[*openRarityDropdownIndex].setValue(CardRarityOptions[optionIndex]);
        bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        closeRarityDropdown();
    }

    std::optional<std::size_t> rarityDropdownItemAt(sf::Vector2f mouse) const
    {
        const std::optional<RarityDropdownLayout> layout = rarityDropdownLayout();
        if (!layout || !layout->bounds.contains(mouse))
        {
            return std::nullopt;
        }
        const std::size_t row = static_cast<std::size_t>(
            (mouse.y - layout->bounds.position.y) / RarityDropdownRowHeight);
        const std::size_t optionIndex = layout->firstRow + row;
        if (row >= layout->visibleRows || optionIndex >= CardRarityOptions.size())
        {
            return std::nullopt;
        }
        return optionIndex;
    }

    sf::FloatRect actionLinkButtonBounds(std::size_t referenceIndex) const
    {
        const sf::FloatRect fieldBounds = actionRefFields[referenceIndex].bounds();
        constexpr sf::Vector2f size{32.0f, 28.0f};
        return sf::FloatRect(
            {fieldBounds.position.x + fieldBounds.size.x + 9.0f, fieldBounds.getCenter().y - size.y * 0.5f},
            size);
    }

    static void appendSnapshotValue(std::string& snapshot, const std::string& value)
    {
        snapshot += std::to_string(value.size());
        snapshot += ':';
        snapshot += value;
        snapshot += ';';
    }

    std::string cardFormSnapshot() const
    {
        std::string snapshot;
        auto appendFields = [&](const std::vector<InputBox>& fields) {
            appendSnapshotValue(snapshot, std::to_string(fields.size()));
            for (const InputBox& field : fields)
            {
                appendSnapshotValue(snapshot, field.getValue());
            }
        };

        appendSnapshotValue(snapshot, titleField.getValue());
        appendSnapshotValue(snapshot, imageField.getValue());
        appendSnapshotValue(snapshot, typeField.getValue());
        appendSnapshotValue(snapshot, cardAbilityReferenceField.getValue());
        appendSnapshotValue(snapshot, sacrificeAbilityReferenceField.getValue());
        appendFields(traitFields);
        appendFields(keywordFields);
        appendFields(passiveFields);
        appendSnapshotValue(snapshot, tracesMarkerName);
        appendFields(intKeyFields);
        appendFields(intValueFields);
        appendFields(stringKeyFields);
        appendFields(stringValueFields);
        appendSnapshotValue(snapshot, std::to_string(listEditors.size()));
        for (const StringListEditor& editor : listEditors)
        {
            appendSnapshotValue(snapshot, editor.keyField.getValue());
            appendFields(editor.valueFields);
        }
        appendFields(actionDisplayNameFields);
        appendFields(actionRefFields);
        return snapshot;
    }

    std::string actionFormSnapshot() const
    {
        std::string snapshot;
        const std::vector<const InputBox*> fields = {
            &actionNameField,
            &actionStateField,
            &actionNextStateField,
            &actionKindField,
            &actionPatternField,
            &actionMinRangeField,
            &actionMaxRangeField,
            &actionDamageField,
            &actionHealField,
            &actionCanMoveField,
            &actionCanAttackField,
            &actionPassThroughField,
            &actionLineOfSightField,
            &actionStatusTurnsField,
            &actionSlowField,
            &actionCooldownTurnsField,
            &actionPushField,
            &actionControlField,
            &actionRepeatField,
            &actionPullField,
            &actionLifedrainField,
            &actionRootedField, &actionPurifyField,
            &actionInfestField,
        };
        for (const InputBox* field : fields)
        {
            appendSnapshotValue(snapshot, field->getValue());
        }
        appendSnapshotValue(snapshot, std::to_string(actionTargetFilterFields.size()));
        for (const InputBox& field : actionTargetFilterFields)
        {
            appendSnapshotValue(snapshot, field.getValue());
        }
        return snapshot;
    }

    void rememberCardForm()
    {
        savedCardForm = cardFormSnapshot();
    }

    void rememberActionForm()
    {
        savedActionForm = actionFormSnapshot();
    }

    bool hasUnsavedCardChanges() const
    {
        return cardFormSnapshot() != savedCardForm;
    }

    bool hasUnsavedChanges() const
    {
        if (editorMode==EditorMode::BoardMarkers) return markerEditor.hasUnsavedChanges();
        if (editorMode==EditorMode::Abilities) return abilityEditor.hasUnsavedChanges();
        return editorMode == EditorMode::Cards
            ? hasUnsavedCardChanges()
            : actionFormSnapshot() != savedActionForm;
    }

    void restoreCurrentForm()
    {
        if (editorMode==EditorMode::BoardMarkers) {markerEditor.restore();return;}
        if (editorMode==EditorMode::Abilities) {abilityEditor.restore();return;}
        if (editorMode == EditorMode::Cards)
        {
            if (selectedCard && *selectedCard < cards.size())
            {
                selectCard(*selectedCard);
            }
            else
            {
                createNewCard();
            }
        }
        else if (selectedAction && *selectedAction < actions.size())
        {
            selectAction(*selectedAction);
        }
        else
        {
            createNewAction();
        }
    }

    void setEditorMode(EditorMode mode)
    {
        closeActionDropdown();
        editorMode = mode;
        if (mode==EditorMode::Cards)
        {
            const bool abilitiesChanged=abilityEditor.consumeLibraryChanges();
            const bool markersChanged=markerEditor.consumeLibraryChanges();
            if (abilitiesChanged || markersChanged) loadCards();
        }
        editorTabs.setActive(static_cast<std::size_t>(editorMode));
        rebuildFocusOrder();
        if (editorMode==EditorMode::BoardMarkers) {markerEditor.ensureLoaded();return;}
        if (editorMode==EditorMode::Abilities) {abilityEditor.ensureLoaded();return;}
        if (editorMode == EditorMode::Cards)
        {
            activateField(&titleField);
            setStatus(fmt::format("{} cards", cards.size()), Muted);
        }
        else
        {
            activateField(&actionNameField);
            setStatus(fmt::format("{} actions", actions.size()), Muted);
        }
    }

    bool executePendingTransition()
    {
        const PendingTransition transition = pendingTransition;
        const std::string selectionName = pendingSelectionName;
        pendingTransition = PendingTransition::None;
        pendingSelectionName.clear();

        switch (transition)
        {
        case PendingTransition::CloseScreen:
            return true;
        case PendingTransition::ShowCards:
            setEditorMode(EditorMode::Cards);
            break;
        case PendingTransition::ShowBoardMarkers:
            setEditorMode(EditorMode::BoardMarkers);
            break;
        case PendingTransition::ShowAbilities:
            setEditorMode(EditorMode::Abilities);
            break;
        case PendingTransition::ShowActions:
            setEditorMode(EditorMode::Actions);
            break;
        case PendingTransition::NewCard:
            createNewCard();
            break;
        case PendingTransition::NewAction:
            createNewAction();
            break;
        case PendingTransition::RefreshCards:
            loadCards();
            break;
        case PendingTransition::RefreshActions:
            loadActions();
            break;
        case PendingTransition::SelectCard:
        {
            const auto found = std::find_if(cards.begin(), cards.end(), [&](const card_data::Card& card) {
                return card.title == selectionName;
            });
            if (found != cards.end())
            {
                selectCard(static_cast<std::size_t>(found - cards.begin()));
            }
            else
            {
                setStatus("That card is no longer available", Warn);
            }
            break;
        }
        case PendingTransition::SelectAction:
        {
            const auto found = std::find_if(actions.begin(), actions.end(), [&](const card_data::Action& action) {
                return action.name == selectionName;
            });
            if (found != actions.end())
            {
                setEditorMode(EditorMode::Actions);
                selectAction(static_cast<std::size_t>(found - actions.begin()));
            }
            else
            {
                setStatus("That action is no longer available", Warn);
            }
            break;
        }
        case PendingTransition::None:
            break;
        }
        return false;
    }

    bool requestTransition(PendingTransition transition, std::string selectionName = {})
    {
        bayou::client::emitUiSound(bayou::client::UiSound::Paper);
        pendingTransition = transition;
        pendingSelectionName = std::move(selectionName);
        if (!hasUnsavedChanges())
        {
            return executePendingTransition();
        }

        unsavedChangesPopupVisible = true;
        unsavedChangesError.clear();
        for (InputBox* field : focusOrder)
        {
            field->setActive(false);
        }
        return false;
    }

    bool saveAndContinue()
    {
        const bool saved = editorMode == EditorMode::Cards
            ? saveCurrentCard()
            : editorMode==EditorMode::BoardMarkers ? markerEditor.save()
            : editorMode==EditorMode::Abilities ? abilityEditor.save() : saveCurrentAction();
        if (!saved)
        {
            unsavedChangesError = editorMode==EditorMode::BoardMarkers ? markerEditor.message()
                : editorMode==EditorMode::Abilities?abilityEditor.message():status;
            return false;
        }
        unsavedChangesPopupVisible = false;
        unsavedChangesError.clear();
        return executePendingTransition();
    }

    bool discardAndContinue()
    {
        restoreCurrentForm();
        unsavedChangesPopupVisible = false;
        unsavedChangesError.clear();
        return executePendingTransition();
    }

    void keepEditing()
    {
        unsavedChangesPopupVisible = false;
        pendingTransition = PendingTransition::None;
        pendingSelectionName.clear();
        unsavedChangesError.clear();
        if (!focusOrder.empty())
        {
            activateField(focusOrder[std::min(focusIndex, focusOrder.size() - 1)]);
        }
    }

    void applyCardSearchFilter()
    {
        visibleCardIndices.clear();
        const std::string searchTerm = lowerKey(trim(cardSearchField.getValue()));
        for (std::size_t i = 0; i < cards.size(); ++i)
        {
            if (searchTerm.empty() || lowerKey(cards[i].title).find(searchTerm) != std::string::npos)
            {
                visibleCardIndices.push_back(i);
            }
        }
        listOffset = 0;
        hoveredCard.reset();
    }

    void applyActionSearchFilter()
    {
        visibleActionIndices.clear();
        const std::string searchTerm = lowerKey(trim(actionSearchField.getValue()));
        for (std::size_t i = 0; i < actions.size(); ++i)
        {
            if (searchTerm.empty() || lowerKey(actions[i].name).find(searchTerm) != std::string::npos)
            {
                visibleActionIndices.push_back(i);
            }
        }
        actionListOffset = 0;
        hoveredAction.reset();
    }

    void loadCards()
    {
        const CardListResult result = fetchCardsFromServer();
        serverSupportsAbilityObjects=result.success && result.includesAbilities;
        serverSupportsPassives=result.success && result.includesPassives;
        serverSupportsMarkers=result.success && result.includesMarkers;
        if(serverSupportsAbilityObjects)abilityEditor.refreshLibrary();
        if (!result.success)
        {
            cards.clear();
            applyCardSearchFilter();
            selectedCard.reset();
            listOffset = 0;
            setStatus(result.message, Warn);
            return;
        }

        cards = result.cards;
        sortCardLibrary(cards);
        applyCardSearchFilter();
        listOffset = 0;
        if (!cards.empty())
        {
            selectCard(0);
        }
        else
        {
            createNewCard();
        }
        setStatus(fmt::format("Loaded {} card{}", cards.size(), cards.size() == 1 ? "" : "s"), Muted);
    }

    void loadActions()
    {
        const ActionListResult result = fetchActionsFromServer();
        if (!result.success)
        {
            actions.clear();
            applyActionSearchFilter();
            selectedAction.reset();
            actionListOffset = 0;
            setStatus(result.message, Warn);
            return;
        }
        actions = result.actions;
        applyActionSearchFilter();
        actionListOffset = 0;
        if (!actions.empty())
        {
            selectAction(0);
        }
        else
        {
            createNewAction();
        }
        if (editorMode == EditorMode::Actions)
        {
            setStatus(fmt::format("Loaded {} action{}", actions.size(), actions.size() == 1 ? "" : "s"), Muted);
        }
    }

    static int formInt(const InputBox& field, int fallback)
    {
        try
        {
            return std::stoi(trim(field.getValue()));
        }
        catch (...)
        {
            return fallback;
        }
    }

    static bool formBool(const InputBox& field)
    {
        const std::string value = lowerKey(trim(field.getValue()));
        return value == "1" || value == "true" || value == "yes";
    }

    card_data::Action actionFromForm() const
    {
        card_data::Action action;
        action.name = trim(actionNameField.getValue());
        action.state = formInt(actionStateField, 0);
        action.nextState = formInt(actionNextStateField, action.state);
        action.kind = lowerKey(trim(actionKindField.getValue()));
        action.pattern = lowerKey(trim(actionPatternField.getValue()));
        action.minRange = formInt(actionMinRangeField, 1);
        action.maxRange = formInt(actionMaxRangeField, 1);
        action.damage = std::max(0, formInt(actionDamageField, 0));
        action.heal = std::max(0, formInt(actionHealField, 0));
        action.canMove = formBool(actionCanMoveField);
        action.canAttack = formBool(actionCanAttackField);
        action.passThrough = formBool(actionPassThroughField);
        action.lineOfSight = formBool(actionLineOfSightField);
        action.statusTurns = formInt(actionStatusTurnsField, 0);
        action.slow = std::max(0, formInt(actionSlowField, 0));
        action.cooldownTurns = formInt(actionCooldownTurnsField, 0);
        action.push = std::max(0, formInt(actionPushField, 0));
        action.control = std::max(0, formInt(actionControlField, 0));
        action.repeat = std::max(0, formInt(actionRepeatField, 0));
        action.infest = trim(actionInfestField.getValue());
        action.pull = formBool(actionPullField);
        action.lifedrain = formBool(actionLifedrainField);
        if (formBool(actionRootedField)) action.targetFilter.push_back(card_data::RootedActionFlag);
        if (formBool(actionPurifyField)) action.targetFilter.push_back(card_data::PurifyActionFlag);
        for (const InputBox& field : actionTargetFilterFields)
        {
            const std::string value = trim(field.getValue());
            if (!value.empty())
            {
                if (value != card_data::PurifyActionFlag && value != card_data::RootedActionFlag) action.targetFilter.push_back(value);
            }
        }
        return action;
    }

    void createNewAction()
    {
        closeActionDropdown();
        selectedAction.reset();
        actionNameField.setValue("");
        actionStateField.setValue("0");
        actionNextStateField.setValue("0");
        actionKindField.setValue("slide");
        actionPatternField.setValue("omni");
        actionMinRangeField.setValue("1");
        actionMaxRangeField.setValue("1");
        actionDamageField.setValue("0");
        actionHealField.setValue("0");
        actionCanMoveField.setValue("1");
        actionCanAttackField.setValue("0");
        actionPassThroughField.setValue("0");
        actionLineOfSightField.setValue("0");
        actionStatusTurnsField.setValue("0");
        actionSlowField.setValue("0");
        actionCooldownTurnsField.setValue("0");
        actionPushField.setValue("0");
        actionControlField.setValue("0");
        actionRepeatField.setValue("0");
        actionPullField.setValue("0");
        actionLifedrainField.setValue("0");
        actionPurifyField.setValue("0");
        actionRootedField.setValue("0");
        actionInfestField.setValue("");
        actionTargetFilterFields.clear();
        actionTargetFilterOffset = 0;
        removeActionTargetFilterButtons.clear();
        rebuildFocusOrder();
        activateField(&actionNameField);
        rememberActionForm();
        setStatus("Draft action", Muted);
    }

    void selectAction(std::size_t index)
    {
        if (index >= actions.size())
        {
            return;
        }
        closeActionDropdown();
        selectedAction = index;
        ensureActionVisible(index);
        const card_data::Action& action = actions[index];
        actionNameField.setValue(action.name);
        actionStateField.setValue(std::to_string(action.state));
        actionNextStateField.setValue(std::to_string(card_data::actionNextState(action)));
        actionKindField.setValue(action.kind);
        actionPatternField.setValue(action.pattern);
        actionMinRangeField.setValue(std::to_string(action.minRange));
        actionMaxRangeField.setValue(std::to_string(action.maxRange));
        actionDamageField.setValue(std::to_string(action.damage));
        actionHealField.setValue(std::to_string(action.heal));
        actionCanMoveField.setValue(action.canMove ? "1" : "0");
        actionCanAttackField.setValue(action.canAttack ? "1" : "0");
        actionPassThroughField.setValue(action.passThrough ? "1" : "0");
        actionLineOfSightField.setValue(action.lineOfSight ? "1" : "0");
        actionStatusTurnsField.setValue(std::to_string(action.statusTurns));
        actionSlowField.setValue(std::to_string(action.slow));
        actionCooldownTurnsField.setValue(std::to_string(action.cooldownTurns));
        actionPushField.setValue(std::to_string(action.push));
        actionControlField.setValue(std::to_string(action.control));
        actionRepeatField.setValue(std::to_string(action.repeat));
        actionPullField.setValue(action.pull ? "1" : "0");
        actionLifedrainField.setValue(action.lifedrain ? "1" : "0");
        actionPurifyField.setValue(card_data::actionHasPurify(action.targetFilter) ? "1" : "0");
        actionRootedField.setValue(card_data::actionAppliesRooted(action.targetFilter) ? "1" : "0");
        actionInfestField.setValue(action.infest);
        actionTargetFilterFields.clear();
        for (const std::string& value : action.targetFilter)
        {
            if (value != card_data::PurifyActionFlag && value != card_data::RootedActionFlag)
                actionTargetFilterFields.push_back(makeCompactField(value, {294.0f, 32.0f}));
        }
        actionTargetFilterOffset = 0;
        rebuildFocusOrder();
        activateField(&actionNameField);
        rememberActionForm();
    }

    std::optional<std::string> selectedActionName() const
    {
        if (!selectedAction || *selectedAction >= actions.size())
        {
            return std::nullopt;
        }
        return actions[*selectedAction].name;
    }

    bool saveCurrentAction()
    {
        const card_data::Action action = actionFromForm();
        if (action.name.empty())
        {
            setStatus("Action name is required before saving", Warn);
            return false;
        }
        const std::optional<std::string> originalName = selectedActionName();
        const CommandResult result = originalName
            ? updateActionOnServer(*originalName, action)
            : saveActionToServer(action);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return false;
        }
        rememberActionForm();
        const ActionListResult listResult = fetchActionsFromServer();
        if (listResult.success)
        {
            actions = listResult.actions;
            applyActionSearchFilter();
            const auto found = std::find_if(actions.begin(), actions.end(), [&](const card_data::Action& item) {
                return item.name == action.name;
            });
            if (found != actions.end())
            {
                selectAction(static_cast<std::size_t>(found - actions.begin()));
            }
        }
        loadCards();
        setStatus("Saved action", Accent);
        return true;
    }

    void copyCurrentAction()
    {
        card_data::Action action = actionFromForm();
        if (action.name.empty())
        {
            setStatus("Action name is required before copying", Warn);
            return;
        }

        const ActionListResult currentActions = fetchActionsFromServer();
        if (!currentActions.success)
        {
            setStatus(currentActions.message, Warn);
            return;
        }

        std::set<std::string> existingNames;
        for (const card_data::Action& existingAction : currentActions.actions)
        {
            existingNames.insert(existingAction.name);
        }
        action.name = uniqueCopyName(action.name, existingNames);

        const CommandResult result = saveActionToServer(action);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return;
        }

        const ActionListResult listResult = fetchActionsFromServer();
        if (!listResult.success)
        {
            setStatus(listResult.message, Warn);
            return;
        }

        actions = listResult.actions;
        applyActionSearchFilter();
        const auto found = std::find_if(actions.begin(), actions.end(), [&](const card_data::Action& item) {
            return item.name == action.name;
        });
        if (found != actions.end())
        {
            selectAction(static_cast<std::size_t>(found - actions.begin()));
        }
        setStatus(fmt::format("Copied action as {}", action.name), Accent);
    }

    void deleteCurrentAction()
    {
        const std::optional<std::string> name = selectedActionName();
        if (!name)
        {
            setStatus("Select a saved action before deleting", Warn);
            return;
        }
        const CommandResult result = deleteActionFromServer(*name);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return;
        }
        const std::size_t deletedIndex = *selectedAction;
        const ActionListResult listResult = fetchActionsFromServer();
        if (!listResult.success)
        {
            setStatus(listResult.message, Warn);
            return;
        }
        actions = listResult.actions;
        applyActionSearchFilter();
        if (actions.empty())
        {
            createNewAction();
        }
        else
        {
            selectAction(std::min(deletedIndex, actions.size() - 1));
        }
        setStatus("Deleted action", Accent);
    }

    void createNewCard()
    {
        closeActionDropdown();
        selectedCard.reset();
        titleField.setValue("");
        imageField.setValue("");
        cardAbilityReferenceField.setValue("");sacrificeAbilityReferenceField.setValue("");
        typeField.setValue("Unit");
        traitFields.clear();
        keywordFields.clear();
        tracesMarkerName.clear();
        passiveFields.clear();
        intKeyFields.clear();
        intValueFields.clear();
        intKeyFields.push_back(makeCompactField(game_data::DeckLimitField, {182.0f, 32.0f}));
        intValueFields.push_back(makeCompactField(std::to_string(defaultDeckLimit("Unit")), {210.0f, 32.0f}));
        stringKeyFields.clear();
        stringValueFields.clear();
        listEditors.clear();
        actionDisplayNameFields.clear();
        actionRefFields.clear();
        editorScroll = 0.0f;
        rebuildFocusOrder();
        activateField(&titleField);
        hasPreviewImage = false;
        previewMessage = "Enter an asset path";
        previewMessageColor = Muted;
        rememberCardForm();
        setStatus("Draft card", Muted);
    }

    void selectCard(std::size_t index)
    {
        if (index >= cards.size())
        {
            return;
        }

        closeActionDropdown();

        selectedCard = index;
        ensureCardVisible(index);
        const card_data::Card& card = cards[index];
        titleField.setValue(card.title);
        imageField.setValue(assetRelativeImagePath(card.imagePath));
        typeField.setValue(card.type);
        cardAbilityReferenceField.setValue(card.activatedAbilityName);
        sacrificeAbilityReferenceField.setValue(card.sacrificeAbilityName);
        loadArrayFields(card);
        editorScroll = 0.0f;
        rebuildFocusOrder();
        loadPreviewImage();
        rememberCardForm();
    }

    card_data::Card cardFromForm() const
    {
        card_data::Card card;
        card.title = trim(titleField.getValue());
        card.type = trim(typeField.getValue());
        card.imagePath = assetRelativeImagePath(imageField.getValue());
        card.activatedAbilityName=trim(cardAbilityReferenceField.getValue());
        card.sacrificeAbilityName=trim(sacrificeAbilityReferenceField.getValue());
        card.abilityReferencesExplicit=serverSupportsAbilityObjects;
        const auto definitionNamed=[&](const std::string& name) -> std::optional<ability_data::Definition> {
            if(name.empty())return std::nullopt;
            if(auto definition=abilityEditor.definitionNamed(name))return definition;
            for(const auto& existing:cards) {
                if(existing.activatedAbilityName==name && existing.activatedAbility)return existing.activatedAbility;
                if(existing.sacrificeAbilityName==name && existing.sacrificeAbility)return existing.sacrificeAbility;
            }
            return std::nullopt;
        };
        card.activatedAbility=definitionNamed(card.activatedAbilityName);
        card.sacrificeAbility=definitionNamed(card.sacrificeAbilityName);
        for (const InputBox& field : traitFields)
        {
            const std::string value = trim(field.getValue());
            if (!value.empty())
            {
                card.traits.push_back(value);
            }
        }
        for (const InputBox& field : keywordFields)
        {
            const std::string value = trim(field.getValue());
            if (!value.empty())
            {
                card.keywords.push_back(value);
            }
        }
        if (formHasTraces()) card.tracesMarkerName=tracesMarkerName;
        for (const InputBox& field : passiveFields)
        {
            const std::string value = trim(field.getValue());
            if (!value.empty())
            {
                card.passives.push_back(value);
            }
        }
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            const std::string key = trim(intKeyFields[i].getValue());
            if (key.empty())
            {
                continue;
            }
            try
            {
                card.integerValues.push_back({key, std::stoi(trim(intValueFields[i].getValue()))});
            }
            catch (const std::exception&)
            {
            }
        }
        if (std::none_of(card.integerValues.begin(), card.integerValues.end(), [](const card_data::KeyIntPair& item) {
                return isDeckLimitField(item.key);
            }))
        {
            card.integerValues.push_back({game_data::DeckLimitField, defaultDeckLimit(card.type)});
        }
        for (std::size_t i = 0; i < stringKeyFields.size() && i < stringValueFields.size(); ++i)
        {
            const std::string key = trim(stringKeyFields[i].getValue());
            if (!key.empty())
            {
                card.stringValues.push_back({key, trim(stringValueFields[i].getValue())});
            }
        }
        for (const StringListEditor& editor : listEditors)
        {
            card_data::KeyStringList item;
            item.key = trim(editor.keyField.getValue());
            if (item.key.empty() || lowerKey(item.key) == "actions")
            {
                continue;
            }
            for (const InputBox& field : editor.valueFields)
            {
                const std::string value = trim(field.getValue());
                if (!value.empty())
                {
                    item.values.push_back(value);
                }
            }
            card.stringLists.push_back(item);
        }
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            const std::string actionName = trim(actionRefFields[i].getValue());
            if (!actionName.empty())
            {
                card.actionNames.push_back(actionName);
                const std::string displayName = i < actionDisplayNameFields.size()
                    ? trim(actionDisplayNameFields[i].getValue())
                    : std::string();
                card.actionDisplayNames.push_back(displayName.empty() ? actionName : displayName);
            }
        }
        return card;
    }

    bool saveCurrentCard()
    {
        card_data::Card card = cardFromForm();
        if (card.title.empty())
        {
            setStatus("Title is required before saving", Warn);
            return false;
        }
        if (!card.imagePath.empty() && !resolveAssetImagePath(card.imagePath))
        {
            setStatus("Image path must stay inside assets", Warn);
            return false;
        }
        imageField.setValue(card.imagePath);

        const std::optional<std::string> originalTitle = selectedCardTitle();
        const CommandResult result = originalTitle ? updateCardOnServer(*originalTitle, card) : saveCardToServer(card);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return false;
        }

        setStatus("Saved card", Accent);
        loadPreviewImage();
        const CardListResult listResult = fetchCardsFromServer();
        if (listResult.success)
        {
            cards = listResult.cards;
            sortCardLibrary(cards);
            applyCardSearchFilter();
            const auto found = std::find_if(cards.begin(), cards.end(), [&](const card_data::Card& item) {
                return item.title == card.title;
            });
            if (found != cards.end())
            {
                selectedCard = static_cast<std::size_t>(found - cards.begin());
                ensureCardVisible(*selectedCard);
            }
        }
        rememberCardForm();
        return true;
    }

    void copyCurrentCard()
    {
        card_data::Card card = cardFromForm();
        if (card.title.empty())
        {
            setStatus("Title is required before copying", Warn);
            return;
        }
        if (!card.imagePath.empty() && !resolveAssetImagePath(card.imagePath))
        {
            setStatus("Image path must stay inside assets", Warn);
            return;
        }

        const CardListResult currentCards = fetchCardsFromServer();
        if (!currentCards.success)
        {
            setStatus(currentCards.message, Warn);
            return;
        }

        std::set<std::string> existingTitles;
        for (const card_data::Card& existingCard : currentCards.cards)
        {
            existingTitles.insert(existingCard.title);
        }
        card.title = uniqueCopyName(card.title, existingTitles);
        imageField.setValue(card.imagePath);

        const CommandResult result = saveCardToServer(card);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return;
        }

        const CardListResult listResult = fetchCardsFromServer();
        if (!listResult.success)
        {
            setStatus(listResult.message, Warn);
            return;
        }

        cards = listResult.cards;
        sortCardLibrary(cards);
        applyCardSearchFilter();
        const auto found = std::find_if(cards.begin(), cards.end(), [&](const card_data::Card& item) {
            return item.title == card.title;
        });
        if (found != cards.end())
        {
            selectCard(static_cast<std::size_t>(found - cards.begin()));
        }
        setStatus(fmt::format("Copied card as {}", card.title), Accent);
    }

    void deleteCurrentCard()
    {
        const std::optional<std::string> title = selectedCardTitle();
        if (!title)
        {
            setStatus("Select a saved card before deleting", Warn);
            return;
        }

        const CommandResult result = deleteCardFromServer(*title);
        if (!result.success)
        {
            setStatus(result.message, Warn);
            return;
        }

        const std::size_t deletedIndex = *selectedCard;
        const CardListResult listResult = fetchCardsFromServer();
        if (!listResult.success)
        {
            cards.clear();
            applyCardSearchFilter();
            selectedCard.reset();
            createNewCard();
            setStatus(listResult.message, Warn);
            return;
        }

        cards = listResult.cards;
        sortCardLibrary(cards);
        applyCardSearchFilter();
        if (cards.empty())
        {
            listOffset = 0;
            createNewCard();
        }
        else
        {
            selectCard(std::min(deletedIndex, cards.size() - 1));
        }
        setStatus("Deleted card", Accent);
    }

    std::optional<std::string> selectedCardTitle() const
    {
        if (!selectedCard || *selectedCard >= cards.size())
        {
            return std::nullopt;
        }
        return cards[*selectedCard].title;
    }

    void ensureCardVisible(std::size_t index)
    {
        const auto visible = std::find(visibleCardIndices.begin(), visibleCardIndices.end(), index);
        if (visible == visibleCardIndices.end())
        {
            return;
        }
        const std::size_t visibleIndex = static_cast<std::size_t>(visible - visibleCardIndices.begin());
        if (visibleIndex < listOffset)
        {
            listOffset = visibleIndex;
        }
        else if (visibleIndex >= listOffset + VisibleCardRows)
        {
            listOffset = visibleIndex - VisibleCardRows + 1;
        }
    }

    void scrollCardList(int rows)
    {
        if (visibleCardIndices.size() <= VisibleCardRows)
        {
            listOffset = 0;
            return;
        }
        const int maxOffset = static_cast<int>(visibleCardIndices.size() - VisibleCardRows);
        const int next = std::clamp(static_cast<int>(listOffset) + rows, 0, maxOffset);
        if (listOffset != static_cast<std::size_t>(next))
            bayou::client::emitUiSound(bayou::client::UiSound::Slider);
        listOffset = static_cast<std::size_t>(next);
    }

    void ensureActionVisible(std::size_t index)
    {
        const auto visible = std::find(visibleActionIndices.begin(), visibleActionIndices.end(), index);
        if (visible == visibleActionIndices.end())
        {
            return;
        }
        const std::size_t visibleIndex = static_cast<std::size_t>(visible - visibleActionIndices.begin());
        if (visibleIndex < actionListOffset)
        {
            actionListOffset = visibleIndex;
        }
        else if (visibleIndex >= actionListOffset + VisibleActionRows)
        {
            actionListOffset = visibleIndex - VisibleActionRows + 1;
        }
    }

    void scrollActionList(int rows)
    {
        const auto previous = actionListOffset;
        if (visibleActionIndices.size() <= VisibleActionRows)
        {
            actionListOffset = 0;
            return;
        }
        const int maxOffset = static_cast<int>(visibleActionIndices.size() - VisibleActionRows);
        actionListOffset = static_cast<std::size_t>(
            std::clamp(static_cast<int>(actionListOffset) + rows, 0, maxOffset));
        if (actionListOffset != previous) bayou::client::emitUiSound(bayou::client::UiSound::Slider);
    }

    bool isInActionTargetFilterViewport(sf::Vector2f point) const
    {
        return point.x >= 864.0f && point.x <= 1232.0f &&
            point.y >= TargetFilterTop &&
            point.y <= TargetFilterTop + TargetFilterRowHeight * VisibleTargetFilterRows;
    }

    bool isActionTargetFilterVisible(std::size_t index) const
    {
        return index >= actionTargetFilterOffset &&
            index < actionTargetFilterOffset + VisibleTargetFilterRows;
    }

    void clampActionTargetFilterOffset()
    {
        const std::size_t maxOffset = actionTargetFilterFields.size() > VisibleTargetFilterRows
            ? actionTargetFilterFields.size() - VisibleTargetFilterRows
            : 0;
        actionTargetFilterOffset = std::min(actionTargetFilterOffset, maxOffset);
    }

    void scrollActionTargetFilters(int rows)
    {
        clampActionTargetFilterOffset();
        const int maxOffset = static_cast<int>(
            actionTargetFilterFields.size() > VisibleTargetFilterRows
                ? actionTargetFilterFields.size() - VisibleTargetFilterRows
                : 0);
        actionTargetFilterOffset = static_cast<std::size_t>(std::clamp(
            static_cast<int>(actionTargetFilterOffset) + rows, 0, maxOffset));
        layoutActionTargetFilterControls();
    }

    void ensureActionTargetFilterVisible(std::size_t index)
    {
        if (index < actionTargetFilterOffset)
        {
            actionTargetFilterOffset = index;
        }
        else if (index >= actionTargetFilterOffset + VisibleTargetFilterRows)
        {
            actionTargetFilterOffset = index - VisibleTargetFilterRows + 1;
        }
        clampActionTargetFilterOffset();
        layoutActionTargetFilterControls();
    }

    std::optional<std::size_t> actionTargetFilterIndex(const InputBox* field) const
    {
        for (std::size_t i = 0; i < actionTargetFilterFields.size(); ++i)
        {
            if (&actionTargetFilterFields[i] == field)
            {
                return i;
            }
        }
        return std::nullopt;
    }

    void layoutActionTargetFilterControls()
    {
        clampActionTargetFilterOffset();
        removeActionTargetFilterButtons.clear();
        for (std::size_t i = 0; i < actionTargetFilterFields.size(); ++i)
        {
            const float y = TargetFilterTop +
                (static_cast<float>(i) - static_cast<float>(actionTargetFilterOffset)) *
                    TargetFilterRowHeight;
            actionTargetFilterFields[i].setPosition({870.0f, y});
            if (isActionTargetFilterVisible(i))
            {
                removeActionTargetFilterButtons.emplace_back(
                    font, "x", sf::Vector2f{1184.0f, y + 2.0f}, sf::Vector2f{32.0f, 28.0f}, Warn);
            }
        }
    }

    bool isInArrayViewport(sf::Vector2f point) const
    {
        return point.x >= 330.0f && point.x <= ArrayTrackX + 7.0f &&
            point.y >= ArrayViewportTop - ArrayFramePadding && point.y <= ArrayViewportBottom + ArrayFramePadding;
    }

    bool isVisibleInArrayViewport(const sf::FloatRect& bounds) const
    {
        // The field and its add or remove button have different outline widths.
        // Test the row they share so scrolling never exposes a button by itself.
        const float top = bounds.getCenter().y - ArrayRowHeight * 0.5f;
        return top >= ArrayViewportTop && top + ArrayRowHeight <= ArrayViewportBottom;
    }

    void clampEditorScroll()
    {
        const float maxScroll = std::max(0.0f, editorContentHeight - ArrayViewportHeight);
        editorScroll = std::clamp(editorScroll, 0.0f, maxScroll);
    }

    void scrollEditorForm(int rows)
    {
        layoutArrayControls();
        editorScroll += static_cast<float>(rows) * 42.0f;
        clampEditorScroll();
        layoutArrayControls();
    }

    static bool isTracesLabel(const std::string& value)
    {
        constexpr std::string_view passive="traces";
        std::size_t begin=0, end=value.size();
        while (begin<end && std::isspace(static_cast<unsigned char>(value[begin]))) ++begin;
        while (begin<end && std::isspace(static_cast<unsigned char>(value[end-1]))) --end;
        if (end-begin!=passive.size()) return false;
        for (std::size_t i=0;i<passive.size();++i)
            if (std::tolower(static_cast<unsigned char>(value[begin+i]))!=passive[i]) return false;
        return true;
    }

    bool formHasTraces() const
    {
        for (const InputBox& field : passiveFields)
            if (isTracesLabel(field.getValue())) return true;
        return false;
    }

    void cycleTracesMarker()
    {
        if (!serverSupportsMarkers) {setStatus("This server does not support Board Markers.", Warn);return;}
        markerEditor.ensureLoaded();
        const auto& library=markerEditor.library();
        if (library.empty()) {setStatus("Save a definition on the Board Markers tab first.", Warn);return;}
        const auto current=std::find_if(library.begin(),library.end(),[&](const auto& d){return d.name==tracesMarkerName;});
        const auto next=current==library.end()?library.begin():current+1;
        tracesMarkerName=(next==library.end()?library.begin():next)->name;
    }

    void layoutArrayControls()
    {
        arraySectionLabels.clear();
        removeTraitButtons.clear();
        removeKeywordButtons.clear();
        removePassiveButtons.clear();
        removeIntegerButtons.clear();
        removeStringButtons.clear();
        removeListButtons.clear();
        addListValueButtons.clear();
        removeListValueButtons.clear();
        removeActionRefButtons.clear();

        float y = ArrayViewportTop - editorScroll;
        auto addSection = [&](const std::string& heading, EditorButton& addButton) {
            addButton.setPosition({778.0f, y + 2.0f});
            if (isVisibleInArrayViewport(addButton.bounds()))
                arraySectionLabels.push_back({heading, {340.0f, y}});
            // Leave a gap between the add button and the first remove button.
            y += 34.0f;
        };

        if (serverSupportsAbilityObjects)
        {
            arraySectionLabels.push_back({"Ability reference",{340,y}});y+=30;
            cardAbilityReferenceField.setPosition({340,y});y+=44;
            arraySectionLabels.push_back({"Sacrifice reference",{340,y}});y+=30;
            sacrificeAbilityReferenceField.setPosition({340,y});y+=48;
        }
        addSection("Traits", addTraitButton);
        if (traitFields.empty())
        {
            arraySectionLabels.push_back({"No traits", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (InputBox& field : traitFields)
        {
            field.setPosition({340.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removeTraitButtons.push_back(std::move(button));
            y += 40.0f;
        }
        y += 8.0f;

        addSection("Keywords", addKeywordButton);
        if (keywordFields.empty())
        {
            arraySectionLabels.push_back({"No keywords", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (InputBox& field : keywordFields)
        {
            field.setPosition({340.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removeKeywordButtons.push_back(std::move(button));
            y += 40.0f;
        }
        y += 8.0f;
        addSection("Passives", addPassiveButton);
        if (passiveFields.empty())
        {
            arraySectionLabels.push_back({"No passives", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (InputBox& field : passiveFields)
        {
            field.setPosition({340.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removePassiveButtons.push_back(std::move(button));
            y += 40.0f;
        }
        y += 12.0f;

        if (formHasTraces())
        {
            arraySectionLabels.push_back({"Traces marker", {340.0f,y}});
            const std::string value=tracesMarkerName.empty()?"Choose a saved marker":tracesMarkerName;
            tracesMarkerButton=EditorButton(font, elideToWidth(font,value,15,374), {340.0f,y+25}, {392.0f,32.0f}, AccentDark);
            y+=66.0f;
        }

        addSection("Integer Fields", addIntegerButton);
        if (intKeyFields.empty())
        {
            arraySectionLabels.push_back({"No integer fields", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            intKeyFields[i].setPosition({340.0f, y});
            intValueFields[i].setPosition({532.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removeIntegerButtons.push_back(std::move(button));
            y += 40.0f;
        }
        y += 12.0f;

        addSection("String Fields", addStringButton);
        if (stringKeyFields.empty())
        {
            arraySectionLabels.push_back({"No string fields", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (std::size_t i = 0; i < stringKeyFields.size() && i < stringValueFields.size(); ++i)
        {
            stringKeyFields[i].setPosition({340.0f, y});
            stringValueFields[i].setPosition({532.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removeStringButtons.push_back(std::move(button));
            y += 40.0f;
        }
        y += 12.0f;

        addSection("String Lists", addListButton);
        if (listEditors.empty())
        {
            arraySectionLabels.push_back({"No string lists", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        for (StringListEditor& editor : listEditors)
        {
            editor.keyField.setPosition({340.0f, y});
            EditorButton addValue = makeMiniButton("+", AccentDark);
            addValue.setPosition({560.0f, y + 2.0f});
            addListValueButtons.push_back(std::move(addValue));
            EditorButton removeList = makeMiniButton("X", Warn);
            removeList.setPosition({778.0f, y + 2.0f});
            removeListButtons.push_back(std::move(removeList));
            y += 40.0f;

            std::vector<EditorButton> valueButtons;
            if (editor.valueFields.empty())
            {
                arraySectionLabels.push_back({"No values", {368.0f, y + 6.0f}});
                y += 34.0f;
            }
            for (InputBox& field : editor.valueFields)
            {
                field.setPosition({368.0f, y});
                EditorButton removeValue = makeMiniButton("X", Warn);
                removeValue.setPosition({778.0f, y + 2.0f});
                valueButtons.push_back(std::move(removeValue));
                y += 38.0f;
            }
            removeListValueButtons.push_back(std::move(valueButtons));
            y += 8.0f;
        }
        y += 12.0f;

        addSection("Actions", addActionRefButton);
        if (actionRefFields.empty())
        {
            arraySectionLabels.push_back({"No action references", {354.0f, y + 6.0f}});
            y += 34.0f;
        }
        else
        {
            arraySectionLabels.push_back({"Action name", {340.0f, y}, 516.0f});
            arraySectionLabels.push_back({"Reusable action", {526.0f, y}});
            y += ActionReferenceHeadingHeight;
        }
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            if (i < actionDisplayNameFields.size())
            {
                actionDisplayNameFields[i].setPosition({340.0f, y});
            }
            actionRefFields[i].setPosition({526.0f, y});
            EditorButton button = makeMiniButton("X", Warn);
            button.setPosition({778.0f, y + 2.0f});
            removeActionRefButtons.push_back(std::move(button));
            y += 40.0f;
        }

        editorContentHeight = y - (ArrayViewportTop - editorScroll);
        const float maxScroll = std::max(0.0f, editorContentHeight - ArrayViewportHeight);
        const float clampedScroll = std::clamp(editorScroll, 0.0f, maxScroll);
        if (clampedScroll != editorScroll)
        {
            editorScroll = clampedScroll;
            layoutArrayControls();
        }
    }

    void loadPreviewImage()
    {
        const std::string value = trim(imageField.getValue());
        if (value.empty())
        {
            previewTexture = sf::Texture();
            hasPreviewImage = false;
            previewMessage = "Enter an asset path";
            previewMessageColor = Muted;
            return;
        }

        const std::optional<std::filesystem::path> path = resolveAssetImagePath(value);
        if (!path)
        {
            previewTexture = sf::Texture();
            hasPreviewImage = false;
            previewMessage = "Asset path rejected";
            previewMessageColor = Warn;
            return;
        }
        if (!previewTexture.loadFromFile(*path))
        {
            previewTexture = sf::Texture();
            hasPreviewImage = false;
            previewMessage = "Image not found in assets";
            previewMessageColor = Warn;
            return;
        }

        previewTexture.setSmooth(true);
        hasPreviewImage = true;
        previewMessage.clear();
    }

    void addTrait()
    {
        traitFields.push_back(makeCompactField("", {392.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&traitFields.back());
        ensureActiveFieldVisible();
    }

    void addKeyword()
    {
        keywordFields.push_back(makeCompactField("", {392.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&keywordFields.back());
        ensureActiveFieldVisible();
    }
    void addPassive()
    {
        passiveFields.push_back(makeCompactField("", {392.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&passiveFields.back());
        ensureActiveFieldVisible();
    }

    void addIntegerField()
    {
        intKeyFields.push_back(makeCompactField("", {182.0f, 32.0f}));
        intValueFields.push_back(makeCompactField("0", {210.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&intKeyFields.back());
        ensureActiveFieldVisible();
    }

    void addStringField()
    {
        stringKeyFields.push_back(makeCompactField("", {182.0f, 32.0f}));
        stringValueFields.push_back(makeCompactField("", {210.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&stringKeyFields.back());
        ensureActiveFieldVisible();
    }

    void addStringList()
    {
        StringListEditor editor;
        editor.keyField = makeCompactField("", {210.0f, 32.0f});
        editor.valueFields.push_back(makeCompactField("", {366.0f, 32.0f}));
        listEditors.push_back(std::move(editor));
        rebuildFocusOrder();
        activateField(&listEditors.back().keyField);
        ensureActiveFieldVisible();
    }

    void addStringListValue(std::size_t listIndex)
    {
        if (listIndex >= listEditors.size())
        {
            return;
        }
        listEditors[listIndex].valueFields.push_back(makeCompactField("", {366.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&listEditors[listIndex].valueFields.back());
        ensureActiveFieldVisible();
    }

    void addActionReference()
    {
        actionDisplayNameFields.push_back(makeActionDisplayNameField(""));
        actionRefFields.push_back(makeActionReferenceField(""));
        rebuildFocusOrder();
        activateField(&actionRefFields.back());
        ensureActiveFieldVisible();
        openActionDropdown(actionRefFields.size() - 1, false);
    }

    void addActionTargetFilter()
    {
        actionTargetFilterFields.push_back(makeCompactField("", {294.0f, 32.0f}));
        rebuildFocusOrder();
        activateField(&actionTargetFilterFields.back());
        ensureActionTargetFilterVisible(actionTargetFilterFields.size() - 1);
    }

    void removeTrait(std::size_t index)
    {
        if (index < traitFields.size())
        {
            traitFields.erase(traitFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeKeyword(std::size_t index)
    {
        if (index < keywordFields.size())
        {
            keywordFields.erase(keywordFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }
    void removePassive(std::size_t index)
    {
        if (index < passiveFields.size())
        {
            passiveFields.erase(passiveFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeIntegerField(std::size_t index)
    {
        if (index < intKeyFields.size() && index < intValueFields.size())
        {
            intKeyFields.erase(intKeyFields.begin() + static_cast<std::ptrdiff_t>(index));
            intValueFields.erase(intValueFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeStringField(std::size_t index)
    {
        if (index < stringKeyFields.size() && index < stringValueFields.size())
        {
            closeRarityDropdown();
            stringKeyFields.erase(stringKeyFields.begin() + static_cast<std::ptrdiff_t>(index));
            stringValueFields.erase(stringValueFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeStringList(std::size_t index)
    {
        if (index < listEditors.size())
        {
            listEditors.erase(listEditors.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeStringListValue(std::size_t listIndex, std::size_t valueIndex)
    {
        if (listIndex < listEditors.size() && valueIndex < listEditors[listIndex].valueFields.size())
        {
            listEditors[listIndex].valueFields.erase(listEditors[listIndex].valueFields.begin() + static_cast<std::ptrdiff_t>(valueIndex));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeActionReference(std::size_t index)
    {
        if (index < actionRefFields.size())
        {
            closeActionDropdown();
            if (index < actionDisplayNameFields.size())
            {
                actionDisplayNameFields.erase(
                    actionDisplayNameFields.begin() + static_cast<std::ptrdiff_t>(index));
            }
            actionRefFields.erase(actionRefFields.begin() + static_cast<std::ptrdiff_t>(index));
            rebuildFocusOrder();
            activateField(&titleField);
        }
    }

    void removeActionTargetFilter(std::size_t index)
    {
        if (index < actionTargetFilterFields.size())
        {
            actionTargetFilterFields.erase(
                actionTargetFilterFields.begin() + static_cast<std::ptrdiff_t>(index));
            clampActionTargetFilterOffset();
            rebuildFocusOrder();
            activateField(&actionNameField);
            layoutActionTargetFilterControls();
        }
    }

    void ensureActiveFieldVisible()
    {
        if (focusOrder.empty())
        {
            return;
        }

        if (editorMode == EditorMode::Actions)
        {
            if (const std::optional<std::size_t> filterIndex =
                    actionTargetFilterIndex(focusOrder[focusIndex]))
            {
                ensureActionTargetFilterVisible(*filterIndex);
            }
            return;
        }

        layoutArrayControls();
        const sf::FloatRect bounds = focusOrder[focusIndex]->bounds();
        if (focusOrder[focusIndex] == &titleField || focusOrder[focusIndex] == &imageField || focusOrder[focusIndex] == &typeField)
        {
            return;
        }
        if (bounds.position.y < ArrayViewportTop)
        {
            editorScroll -= ArrayViewportTop - bounds.position.y;
        }
        else if (bounds.position.y + bounds.size.y > ArrayViewportBottom)
        {
            editorScroll += bounds.position.y + bounds.size.y - ArrayViewportBottom;
        }
        clampEditorScroll();
        layoutArrayControls();
    }

    InputBox* dynamicFieldAt(sf::Vector2f mouse)
    {
        if (serverSupportsAbilityObjects)
            for (auto* field:{&cardAbilityReferenceField,&sacrificeAbilityReferenceField})
                if (isVisibleInArrayViewport(field->bounds()) && field->contains(mouse)) return field;

        if (!isInArrayViewport(mouse))
        {
            return nullptr;
        }
        for (InputBox& field : traitFields)
        {
            if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
            {
                return &field;
            }
        }
        for (InputBox& field : keywordFields)
        {
            if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
            {
                return &field;
            }
        }
        for (InputBox& field : passiveFields)
        {
            if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
            {
                return &field;
            }
        }
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            if (isVisibleInArrayViewport(intKeyFields[i].bounds()) && intKeyFields[i].contains(mouse))
            {
                return &intKeyFields[i];
            }
            if (isVisibleInArrayViewport(intValueFields[i].bounds()) && intValueFields[i].contains(mouse))
            {
                return &intValueFields[i];
            }
        }
        for (std::size_t i = 0; i < stringKeyFields.size() && i < stringValueFields.size(); ++i)
        {
            if (isVisibleInArrayViewport(stringKeyFields[i].bounds()) && stringKeyFields[i].contains(mouse))
            {
                return &stringKeyFields[i];
            }
            if (isVisibleInArrayViewport(stringValueFields[i].bounds()) && stringValueFields[i].contains(mouse))
            {
                return &stringValueFields[i];
            }
        }
        for (StringListEditor& editor : listEditors)
        {
            if (isVisibleInArrayViewport(editor.keyField.bounds()) && editor.keyField.contains(mouse))
            {
                return &editor.keyField;
            }
            for (InputBox& field : editor.valueFields)
            {
                if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
                {
                    return &field;
                }
            }
        }
        for (InputBox& field : actionDisplayNameFields)
        {
            if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
            {
                return &field;
            }
        }
        for (InputBox& field : actionRefFields)
        {
            if (isVisibleInArrayViewport(field.bounds()) && field.contains(mouse))
            {
                return &field;
            }
        }
        return nullptr;
    }

    void moveFocus(int delta)
    {
        closeActionDropdown();
        focusOrder[focusIndex]->setActive(false);
        focusIndex = static_cast<std::size_t>((static_cast<int>(focusIndex) + delta + static_cast<int>(focusOrder.size())) % static_cast<int>(focusOrder.size()));
        focusOrder[focusIndex]->setActive(true);
        if (editorMode == EditorMode::Cards)
        {
            if (const std::optional<std::size_t> referenceIndex = actionReferenceIndex(focusOrder[focusIndex]))
            {
                openActionDropdown(*referenceIndex, false);
            }
        }
    }

    bool handleClick(sf::Vector2f mouse)
    {
        if (editorMode == EditorMode::Cards)
        {
            layoutArrayControls();
            if (const std::optional<std::size_t> dropdownItem = rarityDropdownItemAt(mouse))
            {
                chooseRarityDropdownItem(*dropdownItem);
                return false;
            }
            if (const std::optional<RarityDropdownLayout> layout = rarityDropdownLayout();
                layout && layout->bounds.contains(mouse))
            {
                return false;
            }
            if (const std::optional<std::size_t> dropdownItem = actionDropdownItemAt(mouse))
            {
                chooseActionDropdownItem(*dropdownItem);
                return false;
            }
            if (const std::optional<ActionDropdownLayout> layout = actionDropdownLayout();
                layout && layout->bounds.contains(mouse))
            {
                return false;
            }
            for (std::size_t i = 0; i < actionRefFields.size(); ++i)
            {
                if (!isVisibleInArrayViewport(actionRefFields[i].bounds()) || !linkedActionIndex(i) ||
                    !actionLinkButtonBounds(i).contains(mouse))
                {
                    continue;
                }
                const std::string actionName = actions[*linkedActionIndex(i)].name;
                closeActionDropdown();
                return requestTransition(PendingTransition::SelectAction, actionName);
            }
        }

        if (instructionsButton.clicked(mouse))
        {
            instructionsVisible = true;
            instructionScroll = 0.0f;
            for (InputBox* field : focusOrder)
            {
                field->setActive(false);
            }
            return false;
        }
        if (backButton.clicked(mouse))
        {
            return requestTransition(PendingTransition::CloseScreen);
        }
        if (const std::optional<std::size_t> tabIndex = editorTabs.clickedIndex(mouse))
        {
            const EditorMode requestedMode = static_cast<EditorMode>(*tabIndex);
            if (requestedMode == editorMode)
            {
                return false;
            }
            closeActionDropdown();
            return requestTransition(requestedMode == EditorMode::Cards
                ? PendingTransition::ShowCards
                : requestedMode==EditorMode::BoardMarkers ? PendingTransition::ShowBoardMarkers
                : requestedMode==EditorMode::Abilities ? PendingTransition::ShowAbilities : PendingTransition::ShowActions);
        }
        if (newButton.clicked(mouse))
        {
            return requestTransition(editorMode == EditorMode::Cards
                ? PendingTransition::NewCard
                : PendingTransition::NewAction);
        }
        if (refreshButton.clicked(mouse))
        {
            return requestTransition(editorMode == EditorMode::Cards
                ? PendingTransition::RefreshCards
                : PendingTransition::RefreshActions);
        }
        if ((editorMode == EditorMode::Cards && copyButton.clicked(mouse)) ||
            (editorMode == EditorMode::Actions && copyActionButton.clicked(mouse)))
        {
            if (editorMode == EditorMode::Cards)
            {
                copyCurrentCard();
            }
            else
            {
                copyCurrentAction();
            }
            return false;
        }
        if ((editorMode == EditorMode::Cards && saveButton.clicked(mouse)) ||
            (editorMode == EditorMode::Actions && saveActionButton.clicked(mouse)))
        {
            if (editorMode == EditorMode::Cards)
            {
                saveCurrentCard();
            }
            else
            {
                saveCurrentAction();
            }
            return false;
        }
        if (deleteButton.clicked(mouse))
        {
            if (editorMode == EditorMode::Cards)
            {
                deleteCurrentCard();
            }
            else
            {
                deleteCurrentAction();
            }
            return false;
        }
        if (editorMode == EditorMode::Actions)
        {
            layoutActionFields();
            if (const std::optional<std::size_t> dropdownItem = actionKindDropdownItemAt(mouse))
            {
                chooseActionKindDropdownItem(*dropdownItem);
                return false;
            }
            if (const std::optional<ActionKindDropdownLayout> layout = actionKindDropdownLayout();
                layout && layout->bounds.contains(mouse))
            {
                return false;
            }
            if (actionKindField.contains(mouse))
            {
                for (InputBox* field : focusOrder)
                {
                    field->setActive(false);
                }
                openActionKindDropdown();
                return false;
            }
            if (addActionTargetFilterButton.clicked(mouse))
            {
                addActionTargetFilter();
                return false;
            }
            for (std::size_t i = 0; i < removeActionTargetFilterButtons.size(); ++i)
            {
                if (removeActionTargetFilterButtons[i].clicked(mouse))
                {
                    removeActionTargetFilter(actionTargetFilterOffset + i);
                    return false;
                }
            }
            const std::optional<std::size_t> actionIndex = actionIndexAt(mouse);
            if (actionIndex)
            {
                if (selectedAction && *selectedAction == *actionIndex)
                {
                    return false;
                }
                return requestTransition(PendingTransition::SelectAction, actions[*actionIndex].name);
            }
            for (InputBox* field : focusOrder)
            {
                if (const std::optional<std::size_t> filterIndex = actionTargetFilterIndex(field);
                    filterIndex && !isActionTargetFilterVisible(*filterIndex))
                {
                    continue;
                }
                if (field->contains(mouse))
                {
                    activateField(field);
                    if (field->isToggle())
                    {
                        field->toggle();
                        return false;
                    }
                    field->beginMouseSelection(mouse, bayou::client::uiShiftDown());
                    return false;
                }
            }
            return false;
        }
        if (isInArrayViewport(mouse))
        {
            if (isVisibleInArrayViewport(addTraitButton.bounds()) && addTraitButton.clicked(mouse))
            {
                addTrait();
                return false;
            }
            if (isVisibleInArrayViewport(addKeywordButton.bounds()) && addKeywordButton.clicked(mouse))
            {
                addKeyword();
                return false;
            }
            if (formHasTraces() && isVisibleInArrayViewport(tracesMarkerButton.bounds()) && tracesMarkerButton.clicked(mouse))
            {
                cycleTracesMarker();
                return false;
            }
            if (isVisibleInArrayViewport(addPassiveButton.bounds()) && addPassiveButton.clicked(mouse))
            {
                addPassive();
                return false;
            }
            if (isVisibleInArrayViewport(addIntegerButton.bounds()) && addIntegerButton.clicked(mouse))
            {
                addIntegerField();
                return false;
            }
            if (isVisibleInArrayViewport(addStringButton.bounds()) && addStringButton.clicked(mouse))
            {
                addStringField();
                return false;
            }
            if (isVisibleInArrayViewport(addListButton.bounds()) && addListButton.clicked(mouse))
            {
                addStringList();
                return false;
            }
            if (isVisibleInArrayViewport(addActionRefButton.bounds()) && addActionRefButton.clicked(mouse))
            {
                addActionReference();
                return false;
            }
            for (std::size_t i = 0; i < removeTraitButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeTraitButtons[i].bounds()) && removeTraitButtons[i].clicked(mouse))
                {
                    removeTrait(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < removeKeywordButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeKeywordButtons[i].bounds()) && removeKeywordButtons[i].clicked(mouse))
                {
                    removeKeyword(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < removePassiveButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removePassiveButtons[i].bounds()) && removePassiveButtons[i].clicked(mouse))
                {
                    removePassive(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < removeIntegerButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeIntegerButtons[i].bounds()) && removeIntegerButtons[i].clicked(mouse))
                {
                    removeIntegerField(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < removeStringButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeStringButtons[i].bounds()) && removeStringButtons[i].clicked(mouse))
                {
                    removeStringField(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < addListValueButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(addListValueButtons[i].bounds()) && addListValueButtons[i].clicked(mouse))
                {
                    addStringListValue(i);
                    return false;
                }
            }
            for (std::size_t i = 0; i < removeListButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeListButtons[i].bounds()) && removeListButtons[i].clicked(mouse))
                {
                    removeStringList(i);
                    return false;
                }
            }
            for (std::size_t listIndex = 0; listIndex < removeListValueButtons.size(); ++listIndex)
            {
                for (std::size_t valueIndex = 0; valueIndex < removeListValueButtons[listIndex].size(); ++valueIndex)
                {
                    EditorButton& button = removeListValueButtons[listIndex][valueIndex];
                    if (isVisibleInArrayViewport(button.bounds()) && button.contains(mouse))
                    {
                        removeStringListValue(listIndex, valueIndex);
                        return false;
                    }
                }
            }
            for (std::size_t i = 0; i < removeActionRefButtons.size(); ++i)
            {
                if (isVisibleInArrayViewport(removeActionRefButtons[i].bounds()) && removeActionRefButtons[i].clicked(mouse))
                {
                    removeActionReference(i);
                    return false;
                }
            }
            if (InputBox* field = dynamicFieldAt(mouse))
            {
                activateField(field);
                if (field->isToggle())
                {
                    closeActionDropdown();
                    field->toggle();
                    return false;
                }
                if (const std::optional<std::size_t> rarityIndex = rarityValueIndex(field))
                {
                    openRarityDropdown(*rarityIndex);
                    return false;
                }
                field->beginMouseSelection(mouse, bayou::client::uiShiftDown());
                if (const std::optional<std::size_t> referenceIndex = actionReferenceIndex(field))
                {
                    openActionDropdown(*referenceIndex, false);
                }
                else
                {
                    closeActionDropdown();
                }
                return false;
            }
        }

        if (cardSearchField.contains(mouse))
        {
            closeActionDropdown();
            activateField(&cardSearchField);
            cardSearchField.beginMouseSelection(mouse, bayou::client::uiShiftDown());
            return false;
        }

        const std::optional<std::size_t> listIndex = cardIndexAt(mouse);
        if (listIndex)
        {
            if (selectedCard && *selectedCard == *listIndex)
            {
                return false;
            }
            return requestTransition(PendingTransition::SelectCard, cards[*listIndex].title);
        }
        if (titleField.contains(mouse))
        {
            closeActionDropdown();
            activateField(&titleField);
            titleField.beginMouseSelection(mouse, bayou::client::uiShiftDown());
            return false;
        }
        if (imageField.contains(mouse))
        {
            closeActionDropdown();
            activateField(&imageField);
            imageField.beginMouseSelection(mouse, bayou::client::uiShiftDown());
            return false;
        }
        if (typeField.contains(mouse))
        {
            closeActionDropdown();
            activateField(&typeField);
            typeField.beginMouseSelection(mouse, bayou::client::uiShiftDown());
            return false;
        }
        for (InputBox* field : focusOrder)
        {
            field->setActive(false);
        }
        closeActionDropdown();
        return false;
    }

    std::optional<std::size_t> actionIndexAt(sf::Vector2f mouse) const
    {
        if (mouse.x < 42.0f || mouse.x > 272.0f || mouse.y < CardListRowStartY)
        {
            return std::nullopt;
        }
        const std::size_t visibleIndex = static_cast<std::size_t>((mouse.y - CardListRowStartY) / ListRowHeight);
        const std::size_t index = actionListOffset + visibleIndex;
        if (visibleIndex < VisibleActionRows && index < visibleActionIndices.size())
        {
            return visibleActionIndices[index];
        }
        return std::nullopt;
    }

    std::optional<std::size_t> cardIndexAt(sf::Vector2f mouse) const
    {
        if (mouse.x < 42.0f || mouse.x > 272.0f || mouse.y < CardListRowStartY)
        {
            return std::nullopt;
        }
        const std::size_t visibleIndex = static_cast<std::size_t>((mouse.y - CardListRowStartY) / ListRowHeight);
        const std::size_t index = listOffset + visibleIndex;
        if (visibleIndex < VisibleCardRows && index < visibleCardIndices.size())
        {
            return visibleCardIndices[index];
        }
        return std::nullopt;
    }

    bool isInListPanel(sf::Vector2f mouse) const
    {
        return mouse.x >= ListPanelX && mouse.x <= ListPanelX + ListPanelWidth &&
            mouse.y >= ListPanelY && mouse.y <= ListPanelY + PanelHeight;
    }

    void drawHeader(sf::RenderWindow& window)
    {
        sf::RectangleShape bar({EditorWidth, 80.0f});
        bar.setFillColor(sf::Color(4, 9, 13, 248));
        window.draw(bar);
        sf::RectangleShape lowerRail({EditorWidth, 2.0f});
        lowerRail.setPosition({0.0f, 77.0f});
        lowerRail.setFillColor(sf::Color(Violet.r, Violet.g, Violet.b, 190));
        window.draw(lowerRail);
        bayou::client::drawTitlePlaque(window, font, "Card Editor", {181.0f, 38.0f}, {252.0f, 48.0f});
        if (instructionsVisible)
        {
            drawText(window, font, "Card creation reference", 15, {356.0f, 31.0f}, Muted, 500.0f);
            instructionsBackButton.draw(window);
        }
        else
        {
            // Elided into 214px this read "Card server game.gloomthorn....".
            // Which server is being edited matters on an operator tool, so it
            // gets a caption and the full address, right-aligned to the button
            // group rather than truncated mid-host.
            // Right-aligned to the same edge as the address below it. At a fixed
            // left edge the caption ran under the Actions tab and read "SERVER".
            sf::Text caption(font, "CARD SERVER", 14);
            caption.setFillColor(Accent);
            caption.setPosition({952.0f - caption.getLocalBounds().size.x, 19.0f});
            bayou::client::drawCrispText(window, caption);

            sf::Text address(font, endpointText(), 14);
            address.setFillColor(Muted);
            const float addressWidth = 952.0f - (EditorTabX + 4.0f * EditorTabWidth + 8.0f);
            if (address.getLocalBounds().size.x > addressWidth)
            {
                address.setScale({addressWidth / address.getLocalBounds().size.x, 1.0f});
            }
            address.setPosition({952.0f - address.getGlobalBounds().size.x, 39.0f});
            bayou::client::drawCrispText(window, address);
            editorTabs.draw(window);
            sf::RectangleShape activeTabKey({EditorTabWidth-16.0f, 3.0f});
            activeTabKey.setPosition({EditorTabX + 8.0f + static_cast<float>(editorMode)*EditorTabWidth, 62.0f});
            activeTabKey.setFillColor(VioletBright);
            window.draw(activeTabKey);
            instructionsButton.draw(window);
            backButton.draw(window);
        }
    }

    void drawUnsavedChangesPopup(sf::RenderWindow& window)
    {
        bayou::client::clearUiHoverTargets();
        sf::RectangleShape shade({EditorWidth, EditorHeight});
        shade.setFillColor(sf::Color(0, 0, 0, 170));
        window.draw(shade);

        drawRoundedPanel(
            window,
            {382.0f, 236.0f},
            {520.0f, 244.0f},
            sf::Color(12, 20, 21, 252),
            Accent);
        drawText(window, font, "Unsaved Changes", 28, {414.0f, 266.0f}, Accent);
        drawText(
            window,
            font,
            editorMode == EditorMode::Cards
                ? "This card has changes that have not been saved."
                : "This action has changes that have not been saved.",
            17,
            {414.0f, 316.0f},
            Ink);
        drawText(window, font, "Save or discard them before continuing.", 16, {414.0f, 346.0f}, Muted);
        if (!unsavedChangesError.empty())
        {
            drawText(window, font, unsavedChangesError, 14, {414.0f, 378.0f}, Warn, 456.0f);
        }
        saveChangesButton.draw(window);
        discardChangesButton.draw(window);
        keepEditingButton.draw(window);
    }

    float instructionMaxScroll() const
    {
        return std::max(0.0f, instructionContentHeight - 552.0f);
    }

    void scrollInstructions(float delta)
    {
        instructionScroll = std::clamp(instructionScroll + delta, 0.0f, instructionMaxScroll());
    }

    float addInstructionParagraph(
        const std::string& value,
        float y,
        sf::Color color = Ink,
        unsigned int size = 16,
        float indent = 0.0f)
    {
        const float lineHeight = static_cast<float>(size) + 6.0f;
        for (const std::string& line : wrapText(font, value, size, 1080.0f - indent))
        {
            instructionLines.push_back({line, {68.0f + indent, y}, color, size});
            y += lineHeight;
        }
        return y;
    }

    float addInstructionSection(const std::string& title, float y)
    {
        instructionLines.push_back({title, {50.0f, y}, Accent, 22, true});
        return y + 44.0f;
    }

    float addInstructionBullet(const std::string& value, float y, sf::Color color = Ink)
    {
        instructionLines.push_back({"-", {68.0f, y}, Accent, 17});
        return addInstructionParagraph(value, y, color, 16, 22.0f) + 5.0f;
    }

    void ensureInstructionLayout()
    {
        if (!instructionLines.empty())
        {
            return;
        }
        // The guide's text, font, and logical width stay fixed for this screen.
        // Do not measure thousands of words again on every scrolling frame.
        float y = 164.0f;
        y = addInstructionSection("1. Card identity", y);
        y = addInstructionBullet("Title: the unique card name. Renaming an existing card updates that card; duplicate titles are not valid.", y);
        y = addInstructionBullet("Type: enter exactly Hero, Unit, Spell, or Enchantment. Type matching is case-sensitive.", y);
        y = addInstructionBullet("Image Path: a path under the assets folder, such as cards/clockworkGuardian.png. Do not include an absolute path or use .. to leave the assets folder.", y);
        y = addInstructionBullet("Board art: Token selects the shared resting image and WalkAnim selects its horizontal walking sprite sheet; WalkAnimFrames gives the frame count. Optional State1Token replaces the resting image while the piece is in state 1. IdleAnimFrames, AttackAnimFrames, DamagedAnimFrames, and KilledAnimFrames configure their matching sheets. PieceBaseBlue and PieceBaseRed select the team-colored bases drawn beneath that art. IdleAnim loops while placed pieces are not moving; AttackAnim, DamagedAnim, and KilledAnim play as one-shot combat sheets. Optional FidgetAnim with FidgetAnimFrames plays occasionally while the piece is stationary.", y);
        y += 12.0f;

        y = addInstructionSection("2. Card types", y);
        y = addInstructionBullet("Hero: selected during deck building and placed on one of the player's eight starting squares before play. Use heroCost instead of cost. A deck has 1-4 Heroes and a total Hero cost limit of 100. Losing every Hero loses the game.", y, sf::Color(248, 214, 112));
        y = addInstructionBullet("Unit: goes into the 20-card main deck. It costs Resources to play and deploys to an empty square the player controls. A newly deployed Unit cannot move or attack until its owner's next turn.", y, sf::Color(150, 210, 235));
        y = addInstructionBullet("Spell: goes into the main deck, costs Resources, resolves immediately, and leaves the hand. Spells do not use health, actions, or WalkAnim.", y, sf::Color(205, 175, 235));
        y = addInstructionBullet("Enchantment: goes into the main deck and attaches permanently to a player, square, or piece. Use target=player with effect=resourceDrain, target=square with effect=resources, or target=piece with effect=damage; power is the modifier amount.", y, sf::Color(194, 150, 235));
        y += 12.0f;

        y = addInstructionSection("3. Integer Fields (key = whole number)", y);
        y = addInstructionBullet("Deck Limit: maximum number of copies of this card allowed in one deck. Use 1 for the default Hero limit and 2 for the default non-Hero limit; cards without the field retain those defaults.", y, sf::Color(248, 214, 112));
        y = addInstructionBullet("cost: Resources paid to play a Unit, Spell, or Enchantment. Default: 1.", y);
        y = addInstructionBullet("heroCost: deck-building Hero budget. Use only on Heroes. Default: 0.", y);
        y = addInstructionBullet("health: starting and maximum hit points for a Hero or Unit. Default: 1.", y);
        y = addInstructionBullet("width and height: board squares occupied by a Hero or Unit. Both default to 1 and are clamped to 1-8.", y);
        y = addInstructionBullet("canControl: switch Off for pieces that do not claim their occupied square or influence adjacent territory. Default: On.", y);
        y = addInstructionBullet("transformTurns: positive number of controlling-player turn starts until transformation, counted from deployment. Zero or an omitted field disables the timer. Acting, damage, Disable and Silence do not reset it.", y);
        y = addInstructionBullet("transformInto: exact Unit title used when transformTurns reaches zero. The form receives printed health and abilities while retaining identity, ownership, attached enchantments and ongoing status effects. Invalid targets or blocked larger footprints wait at zero and retry on a later controlling-player turn.", y);
        y = addInstructionBullet("growTurns: owner turns a newly summoned piece must wait before it can act. Default: 0.", y);
        y = addInstructionBullet("abilityUses: remaining uses of Dig. Default 0 disables Dig; a positive value is consumed per use, and -1 allows unlimited uses. Other abilities do not consume this field.", y);
        y = addInstructionBullet("gatherResources: passive Resources gained at the start of each owner's turn. It does not remove Resources from the opponent. Default: 0.", y);
        y = addInstructionBullet("healing aura: optional health restored to every other adjacent Hero or Unit, friendly or enemy, at the end of this piece's owner's turn. Diagonals count. Default: 0.", y);
        y = addInstructionBullet("ability range: shared activated-ability radius, including diagonals; default 1. Legacy Silence remains global until an explicit range is supplied.", y);
        y = addInstructionBullet("ability strength: shared magnitude (heal amount, Power boost, Weaken penalty, Shriek damage). Default 1 except legacy Shriek reveal-only default 0. ability duration: turns for duration-based abilities; default 1. Canonical fields override legacy fields.", y);
        y = addInstructionBullet("Weaken: set ability=weaken. Applies a permanent stacking negative Power status to living enemies within ability range, of ability strength magnitude. Positive and negative Power sum before final damage floors at zero.", y);
        y = addInstructionBullet("shriek range: Shriek radius between nearest footprint squares, including diagonals. Default: 1. Zero affects only the caster if hidden; negative values become zero. shriekRange is also accepted.", y);
        y = addInstructionBullet("shriek damage: damage to each hidden unit revealed by Shriek. Default: 0 (reveal only); negative values become zero. Bodyguard protection applies. shriekDamage is also accepted.", y);
        y = addInstructionBullet("Counterstrike: optional integer damage returned when an adjacent enemy attacks this piece. Diagonals count; movement attacks use their strike position. Triggers even on a killing blow. Bodyguard can redirect the damage; it does not trigger Intercept or another Counterstrike. Default: 0.", y);
        y = addInstructionBullet("power: spell or enchantment amount, or starting Power for a Hero or Unit. Power (capital P) is also accepted and takes precedence. Default: 0.", y);
        y = addInstructionBullet("Tax: optional passive Resources taken from the opponent (up to this amount) and gained by the owning player at the start of each owner's turn. Default: 0.", y);
        y += 12.0f;

        y = addInstructionSection("4. Actions", y);
        y = addInstructionParagraph("On/off flags use switches. Click anywhere on a switch to change it, or use Tab to focus it and press Space or Enter. Numeric amounts remain editable fields.", y, Muted);
        y = addInstructionParagraph("Reusable activated abilities live in the Abilities tab. Save a named definition there, then put its name in a card's Ability reference or optional Sacrifice reference. Editing a shared definition changes every assigned card; copying it creates an independent definition. Ranges, strength, duration, Heal filter, Command restriction, Summon card, initial Dig uses, button labels and state transitions belong to that definition. Blank numeric settings keep the ability's established defaults. * means unrestricted for Heal filter and Command restriction; an empty value matches nothing. Transform and Dematerialize states use the unit's existing action states and need a return transition, such as 0 to 1 and 1 to 0. Current state and remaining uses stay on each unit.", y, Muted);
        y = addInstructionParagraph("Create reusable actions in the Actions tab, then add them in the card's Actions section. Card name is flavor text shown for that card; Reusable action chooses the shared logic. Click or focus the reusable-action field to open the list; typing filters it. The chain-link button opens that action in the Actions tab.", y, Muted);
        y += 5.0f;
        y = addInstructionBullet("Pattern ortho, diag, omni, horizontal, or vertical moves along that board geometry up to the action's maximum range.", y);
        y = addInstructionBullet("Pattern jump uses the fixed knight-style L shape. Pattern none is used for ranged, teleport, rally step, assault step, and tunnel actions that do not need slide geometry.", y);
        y = addInstructionBullet("Kinds: slide follows Pattern; ranged affects a target without moving; teleport moves to an empty square within range and ignores blockers; capture moves while attacking. Hop moves exactly two squares straight or diagonally over a piece into an empty square, and can affect the jumped piece when Can attack and its target rules allow. Tunnel requires holes at both the starting and destination squares.", y);
        y = addInstructionBullet("Status turns applies Disable to the target; any positive damage already applies at least 1 turn of Disable. Cooldown turns disables the acting piece after the action. These counters consume the affected piece's later owner turns; 1 prevents acting on its next owner turn. Positive damage also makes the target Sleep, preventing movement until the end of the affected owner's turn.", y);
        y = addInstructionBullet("Repeat is the number of extra uses of this same action during the turn (1 means two uses total). The piece stays in the action's original State until repeats finish, then changes to Next state. End Turn may end the sequence early; cooldown or other Disable can prevent further uses.", y);
        y = addInstructionBullet("Rally Step: enable Can move and choose kind rally step to teleport to an empty destination within Minimum and Maximum range, next to another friendly unit. Diagonals and large footprints count for adjacency. Intervening pieces and Pattern do not restrict this movement; it cannot attack.", y);
        y = addInstructionBullet("Assault Step: works like Rally Step, but the empty destination must be next to an enemy unit instead of a friendly unit. Enable Can move and choose kind assault step; it cannot attack.", y);
        y = addInstructionBullet("Can move lets the action target an empty destination. With Can attack enabled, positive Damage targets and hurts enemies, while positive Heal targets and restores friendlies up to maximum health. Damage and Heal must not be negative.", y);
        y = addInstructionBullet("Target filter entries restrict attacks, healing, and status effects. A target must match every listed string across its Traits, Keywords, and Passives; an empty filter accepts any otherwise-valid target. The legacy schema-11 value construct means Mechanical and is shown to players as Mechanical.", y);
        y = addInstructionBullet("Push moves each surviving enemy target up to that many squares directly away from the attack's staging square. Blocked push distance becomes 1 extra damage per prevented square.", y);
        y = addInstructionBullet("Slow: number of the attacked unit's turns in which it may move at most one square total. Only its existing adjacent moves are legal; Hop alone cannot move. Stationary attacks keep their range. Reapplying Slow keeps the longer remaining duration. Default: 0.", y);
        y = addInstructionBullet("Lifedrain: heals the acting unit for damage this action deals, capped at maximum health. Includes Power, Bodyguard/Intercept redirection, overkill, and push collisions. Attack healing resolves before Counterstrike; it cannot revive a defeated unit. Default: Off.", y);
        y = addInstructionBullet("Pull on a ranged attack draws each surviving enemy target toward the attacker until it is adjacent. The pull flag is ignored on other action kinds.", y);
        y = addInstructionBullet("Control temporarily changes an attacked enemy non-Hero piece to the attacking player for that many later turns of the attacking player. The attack turn is not counted; the original controller regains it on their following turn.", y);
        y = addInstructionBullet("Minimum and Maximum range apply to slide, capture, ranged, teleport, rally step, and assault step actions. Hop uses its fixed two-square geometry and Tunnel uses connected holes instead.", y);
        y = addInstructionParagraph("For blocking slide and capture actions, every square along the path must be empty. Pass-through ignores slide/capture blockers. Ranged actions enforce blocker checks along straight and diagonal lines; the serialized lineOfSight flag is informational and adds no separate game rule.", y + 5.0f, sf::Color(198, 210, 224));
        y += 10.0f;
        y = addInstructionParagraph("A capture action is both movement and attack, but can only target an enemy-occupied square. If it destroys the enemy, the mover occupies the enemy's square; otherwise it falls back according to that action's movement geometry.", y, sf::Color(225, 170, 150));
        y += 17.0f;

        y = addInstructionSection("5. Spell / Enchantment String Fields", y);
        y = addInstructionBullet("effect=damage with target=enemy: subtract power from an enemy Hero or Unit. If health reaches 0, that piece is destroyed.", y);
        y = addInstructionBullet("effect=heal with target=ally: restore power health to a friendly Hero or Unit, up to its maximum health.", y);
        y = addInstructionBullet("effect=resources with target=none: immediately add power Resources to the player. No board target is required. Legacy effect=steam is also accepted.", y);
        y = addInstructionParagraph("Use the lowercase values exactly. Spells resolve targeting from effect; their target string documents intent. Enchantments require the matching target/effect pair listed above.", y + 5.0f, Muted);
        y += 17.0f;

        y = addInstructionSection("6. Rarity, Traits, Keywords, Passives, and String Lists", y);
        y = addInstructionBullet("Rarity: add a String Field named rarity and choose common, uncommon, rare, legendary, token, or starter from the dropdown. Missing or unknown values count as common. Token cards cannot appear in collections or decks. Starter cards never appear as random shop cards; players get them from the four starter decks. Random shop buckets have weights 70 common (including uncommon), 25 rare, and 5 legendary. Empty buckets are skipped and the remaining weights are renormalized; cards within each bucket are equally likely.", y);
        y = addInstructionBullet("Traits: unit cards require living friendly heroes with matching traits when played. Heroes and spells do not require matching traits. The deck editor can filter by the nine supported traits.", y);
        y = addInstructionBullet("Dive Attack adds 1 damage to moving attacks from at least two squares away. Timber adds 1 damage against Ancient or Plant targets. Berserk gives 1 extra Power while wounded. Blast hits all other pieces within Range for Strength damage, including allies. Assign Blast as a sacrifice to consume the source.", y);
        y = addInstructionBullet("Keywords are inert labels such as plant and mounted. Passives are implemented card behaviors. Relentless lets a piece act again immediately whenever it destroys another piece. Bodyguard redirects positive damage from an adjacent friendly non-Bodyguard among all eligible Bodyguards; they split it evenly and randomly receive indivisible leftover points. Each Bodyguard assigned damage also takes that action's Disable, while zero-damage Disable, Push, Pull, Infest, and Control stay on the originally selected unit. Intercept can trigger once between that piece's owner-turn starts even after acting or while Disabled, Sleeping, or Growing: the adjacent protector and attacked ally swap only when both full footprints can exchange legally, then the protector takes the piece attack. Bodyguard takes priority. Trail passively creates the Unit named by the summon string field where this piece started whenever it moves. On every paid draw, Foresight reveals up to one plus the number of owned Foresight pieces, limited by the cards left in the deck, lets the player keep one, and puts the rest on the bottom.", y);
        y = addInstructionBullet("ability: transform, dematerialize, dig, summon, command, raise undead, Swap, Power Boost, shriek, silence, or area heal. Transform-style abilities switch action states; dig creates a tunnel hole; summon creates the unit named by the summon string field in the space in front; command lets one ready adjacent friendly piece take any normal action without ending the turn; raise undead chooses an Undead Unit from the graveyard for a free 1-Health card that is exiled on its next death.", y);
        y = addInstructionBullet("Dematerialize: set ability=dematerialize and define an action in State 1 (or a Next state of 1) so the ability can cycle between visible State 0 and hidden State 1. Nonzero states hide the piece from the opponent. Bumping into or striking a hidden piece materializes and disables it for 1 turn. The Dematerialize passive also enables hiding through action state changes.", y);
        y = addInstructionBullet("Rescue: add to Passives. Currently assigned only to mounted Nettle Starbright. Once per round, when another adjacent ally is attacked, move it to the first empty legal square clockwise around this unit, starting after its current square. The attack still targets the original square. Without a legal landing square, the rescue stays ready.", y);
        y = addInstructionBullet("Traces: define a reusable marker on the Board Markers tab, then add Traces to the card's Passives and choose a saved marker in its Traces selector. Eligibility is relative to the marker owner. Strength specifies the amount of healing or damage.", y);
        y = addInstructionBullet("Reveal: add reveal to Passives. At the end of its owner's turn, adjacent enemy Dematerialize pieces in State 1 return to State 0 without the collision stun. Diagonals and large footprints count.", y);
        y = addInstructionBullet("Undying: add Undying to Passives. The first time a Unit would be defeated, it remains on the board with 1 Health. Once per board lifetime, preserving identity, attachments, readiness and conditions. Prevents the defeat before Infest, Rebirth, exile, Evacuate or Chrysalis. This is a passive, not an activated ability.", y);
        y = addInstructionBullet("Chrysalis: add Chrysalis to Passives. Once per card copy per game, defeat leaves a nonblocking Husk. Any unit, friendly or enemy, occupying its footprint destroys it. At the original owner's next turn, return at 1 Health if empty, otherwise discard. Existing Infest/Rebirth, raised-card exile and successful Evacuate take precedence. This is passive, not an action or activated ability.", y);
        y = addInstructionBullet("Evacuate: add evacuate to Passives. When another adjacent friendly Unit dies, return its base card to its original owner's hand if there is room. Heroes are excluded and the bearer cannot evacuate itself. Rebirth/Infest replacements take priority; raised Undead are exiled instead, and a full hand sends the card to the graveyard.", y);
        y = addInstructionBullet("Swap requires a card in hand. Choose a hand card to discard to the bottom of the deck, then draw up to 2 cards, limited by hand space. This does not spend Resources or the normal discard allowance.", y);
        y = addInstructionBullet("Power Boost: gives every other adjacent friendly unit +1 Power, including diagonals and large footprints. Power stacks and remains on the unit while in play. Power adds to damage from attacks, Counterstrike, and push collisions, but not healing. Set the power (or Power) Integer Field on a Unit or Hero for starting Power. Also supported by Sacrifice; the boost happens before the source dies.", y);
        y = addInstructionBullet("Rot Aura: add rot aura to Passives. Adjacent enemies cannot regain Health through actions, spells, healing auras or Lifedrain. Includes diagonals and large footprints. It is passive and works while the living bearer remains adjacent, even while Disabled or Silenced.", y);
        y = addInstructionBullet("CommandRestriction limits Command to ready adjacent allies with the specified trait or keyword. For example, mechanical matches the Mechanical trait or keyword. Omit the field to allow any ready adjacent ally.", y);
        y = addInstructionBullet("Corrupt the Ground: create a reusable activated ability of kind corrupt the ground with explicit Strength. Places a single-use Blight directly in front. Enemy ground units trigger it when crossing or landing; enemy jumpers only on landing; flyers and friendly units ignore it. A hidden enemy in front is revealed instead, spending the action.", y);
        y = addInstructionBullet("Shriek: set ability=shriek. Reveals all hidden units within shriek range, including allies and a hidden caster, by returning them to State 0. Revealing alone does not Disable. If shriek damage is greater than zero, deals that damage to each revealed unit with normal damage Disable. Visible units are not selected. Uses the normal ability button and costs a piece action.", y);
        y = addInstructionBullet("Silence: set ability to silence. All living enemies currently on the board receive a removable negative status blocking activated ability and Sacrifice buttons, not movement, attacks or passives. Optional silenceTurns defaults to 1; it counts affected-enemy turn ends. Newly deployed enemies are unaffected. The status survives caster removal and refreshes without stacking.", y);
        y = addInstructionBullet("Swarm: add swarm to Passives for +1 Power per adjacent living unit with exactly the same name, regardless of owner. Diagonals and large footprints count; each neighbor counts once and need not have Swarm. This bonus updates as units move or die and stacks with permanent Power.", y);
        y = addInstructionBullet("Sacrifice: accepts every ability value and creates a separate button. Uses the same abilityUses, abilityLabels, summon and action-state fields. After the effect (including a card choice or commanded action) resolves, the unit is killed using normal death rules. An invalid use does not sacrifice it.", y);
        y = addInstructionBullet("summon: exact Unit card title created by the active summon ability or passive Trail keyword. Player 1's active summon goes to the right and Player 2's to the left; Trail summons into the moving piece's former position. Summoned units cannot act until their owner's next turn.", y);
        y = addInstructionBullet("Shelter: friendly pieces on the squares immediately behind this piece cannot be attacked by enemy pieces. Behind points toward the owner's home edge, covers only the adjacent column, and spans the full rear edge of a multi-square piece. Spells and friendly healing are unaffected.", y);
        y = addInstructionBullet("rebirth: exact Unit or Hero card title that replaces this piece when it is destroyed. The replacement is a new piece using that card's stats, art, and animations; all piece enchantments move to it. A successful rebirth does not count as a kill, does not trigger Relentless, and stops attacking movement before its square.", y);
        y = addInstructionBullet("infest: exact Unit card title that replaces an attacked enemy Unit when it is destroyed. The replacement appears in the destroyed Unit's square under the player who applied the infestation; a later infestation overrides the earlier one. Heroes cannot be infested.", y);
        y = addInstructionBullet("Cards store ordered references to reusable action objects plus a separate display name for each reference, so the same logic can have different fantasy names on different cards.", y);
        y = addInstructionBullet("An action is available in its state and changes the piece to nextState after use. nextState defaults to the action's state, so ordinary actions keep the piece unchanged.", y);
        y = addInstructionBullet("abilityLabels is an ordered String List containing the button label for each action state.", y);
        y = addInstructionBullet("Other String Lists are free-form named lists shown in card details.", y);
        y = addInstructionBullet("Unknown Integer or String Fields are stored and displayed, but they do not change gameplay unless code is added to read them.", y);
        y += 12.0f;

        y = addInstructionSection("7. Turn and board rules that affect balance", y);
        y = addInstructionBullet("A player may play any number of affordable cards, but normally only one piece may move or attack each turn. Repeat actions, Relentless, and Command provide their listed exceptions. Only End Turn passes play to the opponent.", y);
        y = addInstructionBullet("A piece with canControl=1 controls its occupied square and influences adjacent territory. Pieces with canControl=0 and hidden Dematerialize pieces do neither. Ties keep the current controller.", y);
        y = addInstructionBullet("At the start of a turn, the player gains 1 Resource per controlled square, gains each piece's gatherResources amount, Tax pieces collect Resources from the opponent, and refreshes their pieces. Drawing costs 50 Resources: click the deck while below the 4-card hand limit. Foresight reveals its choices on every paid draw.", y);
        y = addInstructionBullet("A normal discard sends one hand card to the bottom of the deck, at most once per turn. Swap has its own discard and draw flow. Destroyed Units normally enter the graveyard; destroyed Heroes do not.", y);
        y = addInstructionBullet("Attacks use the selected action's kind, range, pattern, and blocker behavior. Straight or diagonal Ranged actions require a clear line.", y);
        y += 12.0f;

        y = addInstructionSection("8. Complete examples", y);
        y = addInstructionParagraph("Unit example - Type: Unit | Integer Fields: cost=40; health=12 | String Fields: rarity=rare; WalkAnim=animations/clockworkGuardian-walk.png | Actions: a saved slide/ortho action with Can move=1", y, sf::Color(150, 210, 235));
        y += 10.0f;
        y = addInstructionParagraph("Hero example - Type: Hero | Integer Fields: heroCost=50; health=16 | String Fields: rarity=rare; Actions: saved slide/diag and capture/omni actions", y, sf::Color(248, 214, 112));
        y += 10.0f;
        y = addInstructionParagraph("Spell example - Type: Spell | Integer Fields: cost=20; power=6 | String Fields: effect=heal; target=ally; rarity=common", y, sf::Color(205, 175, 235));
        y = addInstructionParagraph("Enchantment example - Type: Enchantment | Integer Fields: cost=15; power=5 | String Fields: effect=resourceDrain; target=player; rarity=common", y, sf::Color(194, 150, 235));
        y += 22.0f;

        y = addInstructionSection("9. Using the editor safely", y);
        y = addInstructionBullet("Use the + button beside each section to add a field and the - button beside a row to remove it. Empty keys, empty traits, empty keywords, empty passives, and empty list values are not saved.", y);
        y = addInstructionBullet("Enter whole numbers for Integer Fields. Blank, non-numeric, or out-of-range card values are omitted, so the game uses the field default. Action fields use their own defaults; Damage, Heal, Push, Control, and Repeat are clamped to non-negative values.", y);
        y = addInstructionBullet("Both library tabs have a case-insensitive title filter. Tab and Shift+Tab move between fields. Enter saves unless a library search field is active. The mouse wheel scrolls the field list when the pointer is over it.", y);
        y = addInstructionBullet("Save Card creates a draft or updates the selected card. Delete removes the selected saved card. If you navigate away with edits, choose Save or Discard in the unsaved-changes prompt.", y);
        y = addInstructionBullet("Check the Preview panel before saving. It shows the stored values, but only the recognized keys documented above affect the game.", y);
        y += 22.0f;

        instructionContentHeight = y - 158.0f;
    }

    void drawInstructions(sf::RenderWindow& window)
    {
        ensureInstructionLayout();
        drawRoundedPanel(window, {24.0f, 100.0f}, {1232.0f, 640.0f}, Panel);
        drawText(window, font, "How to Make a Card", 28, {50.0f, 116.0f}, Ink);
        drawText(window, font, "Wheel / Page Up / Page Down: scroll. Home / End: jump. Escape: back.", 14, {650.0f, 124.0f}, Muted, 548.0f);

        // Clip the existing view so partially visible lines scroll smoothly
        // beneath the fixed heading and above the bottom of the panel.
        const sf::View previousView = window.getView();
        const sf::FloatRect viewport = previousView.getViewport();
        sf::View contentView = previousView;
        contentView.setScissor(sf::FloatRect(
            {viewport.position.x, viewport.position.y + viewport.size.y * 158.0f / EditorHeight},
            {viewport.size.x, viewport.size.y * 552.0f / EditorHeight}));
        window.setView(contentView);
        const auto first = std::lower_bound(instructionLines.begin(), instructionLines.end(),
            instructionScroll + 158.0f - 40.0f,
            [](const InstructionLine& line, float y) { return line.position.y < y; });
        for (auto it = first; it != instructionLines.end(); ++it)
        {
            const float y = it->position.y - instructionScroll;
            if (y >= 710.0f) break;
            drawText(window, font, it->text, it->size, {it->position.x, y}, it->color);
            if (it->section)
            {
                sf::RectangleShape line({1146.0f, 1.0f});
                line.setPosition({50.0f, y + 32.0f});
                line.setFillColor(Line);
                window.draw(line);
            }
        }
        window.setView(previousView);
        if (instructionMaxScroll() > 0.0f)
        {
            const float trackTop = 158.0f;
            const float trackHeight = 548.0f;
            sf::RectangleShape track({5.0f, trackHeight});
            track.setPosition({1224.0f, trackTop});
            track.setFillColor(sf::Color(49, 57, 70));
            window.draw(track);

            const float thumbHeight = std::max(42.0f, trackHeight * 552.0f / instructionContentHeight);
            const float thumbY = trackTop + (trackHeight - thumbHeight) * instructionScroll / instructionMaxScroll();
            sf::RectangleShape thumb({5.0f, thumbHeight});
            thumb.setPosition({1224.0f, thumbY});
            thumb.setFillColor(Accent);
            window.draw(thumb);
        }
    }

    void drawListPanel(sf::RenderWindow& window)
    {
        drawRoundedPanel(window, {ListPanelX, ListPanelY}, {ListPanelWidth, PanelHeight}, Panel);
        if (editorMode == EditorMode::Actions)
        {
            drawWorkspaceHeader(
                window,
                font,
                {ListPanelX, ListPanelY},
                ListPanelWidth,
                "Library",
                trim(actionSearchField.getValue()).empty()
                    ? fmt::format("{} actions", actions.size())
                    : fmt::format("{} of {} actions", visibleActionIndices.size(), actions.size()));
            actionSearchField.draw(window);
            drawFieldCaption(window, font, "FILTER ACTIONS", actionSearchField);
            if (actions.empty())
            {
                drawText(window, font, "No saved actions", 18, {66.0f, 254.0f}, Ink, 186.0f);
                drawText(window, font, "Use New to make", 13, {66.0f, 286.0f}, Muted);
                drawText(window, font, "a reusable action.", 13, {66.0f, 304.0f}, Muted);
            }
            else if (visibleActionIndices.empty())
            {
                drawText(window, font, "No matching actions", 18, {66.0f, 254.0f}, Ink, 186.0f);
                drawText(window, font, "Try a different search.", 13, {66.0f, 286.0f}, Muted, 186.0f);
            }
            const std::size_t lastVisible = std::min(visibleActionIndices.size(), actionListOffset + VisibleActionRows);
            for (std::size_t i = actionListOffset; i < lastVisible; ++i)
            {
                const std::size_t actionIndex = visibleActionIndices[i];
                const float y = CardListRowStartY + static_cast<float>(i - actionListOffset) * ListRowHeight;
                const bool selected = selectedAction && *selectedAction == actionIndex;
                const bool hovered = hoveredAction && *hoveredAction == actionIndex;
                bayou::client::observeUiHoverRect(42.0f, y, 230.0f, 48.0f, hovered);
                bayou::client::drawBeveledPlate(
                    window,
                    {42.0f, y},
                    {230.0f, 48.0f},
                    selected ? sf::Color(38, 31, 49, 238) : hovered ? sf::Color(34, 42, 39, 246) : PanelAlt,
                    selected ? Accent : hovered ? sf::Color(137, 159, 168) : sf::Color(49, 65, 72),
                    selected || hovered,
                    6.0f);
                drawText(window, font, actions[actionIndex].name, 16, {54.0f, y + 7.0f}, Ink, 198.0f);
                drawText(window, font, actions[actionIndex].kind + " / " + actions[actionIndex].pattern, 13, {54.0f, y + 29.0f}, Muted, 198.0f);
            }
            if (visibleActionIndices.size() > VisibleActionRows)
            {
                drawText(window, font, fmt::format("{}-{} of {}  mouse wheel", actionListOffset + 1, lastVisible, visibleActionIndices.size()), 14, {46.0f, 610.0f}, Muted, 220.0f);
            }
            copyActionButton.draw(window);
            newButton.draw(window);
            refreshButton.draw(window);
            return;
        }

        const std::size_t visibleCardCount = visibleCardIndices.size();
        const bool hasCardSearch = !trim(cardSearchField.getValue()).empty();
        const std::string cardCount = !hasCardSearch
            ? fmt::format("{} cards", cards.size())
            : fmt::format("{} of {} cards", visibleCardCount, cards.size());
        drawWorkspaceHeader(
            window,
            font,
            {ListPanelX, ListPanelY},
            ListPanelWidth,
            "Library",
            cardCount);
        cardSearchField.draw(window);
        drawFieldCaption(window, font, "FILTER CARDS", cardSearchField);
        if (cards.empty())
        {
            drawText(window, font, "No cards loaded", 18, {66.0f, 254.0f}, Ink, 186.0f);
            drawText(window, font, "Use New to make a draft,", 13, {66.0f, 286.0f}, Muted);
            drawText(window, font, "or Refresh to retry.", 13, {66.0f, 304.0f}, Muted);
        }
        else if (visibleCardIndices.empty())
        {
            drawText(window, font, "No matching cards", 18, {66.0f, 254.0f}, Ink, 186.0f);
            drawText(window, font, "Try a different search.", 13, {66.0f, 286.0f}, Muted, 186.0f);
        }

        const std::size_t lastVisible = std::min(visibleCardIndices.size(), listOffset + VisibleCardRows);
        for (std::size_t i = listOffset; i < lastVisible; ++i)
        {
            const std::size_t cardIndex = visibleCardIndices[i];
            const float y = CardListRowStartY + static_cast<float>(i - listOffset) * ListRowHeight;
            const bool selected = selectedCard && *selectedCard == cardIndex;
            const bool hovered = hoveredCard && *hoveredCard == cardIndex;
            bayou::client::observeUiHoverRect(42.0f, y, 230.0f, 48.0f, hovered);
            bayou::client::drawBeveledPlate(
                window,
                {42.0f, y},
                {230.0f, 48.0f},
                selected ? sf::Color(38, 31, 49, 238) : hovered ? sf::Color(34, 42, 39, 246) : PanelAlt,
                selected ? Accent : hovered ? sf::Color(137, 159, 168) : sf::Color(49, 65, 72),
                selected || hovered,
                6.0f);
            bayou::client::drawStud(window, {54.0f, y + 24.0f}, 4.0f, cardRarityColor(cards[cardIndex]));
            drawText(window, font, cards[cardIndex].title, 16, {66.0f, y + 6.0f}, Ink, 186.0f);
            drawText(window, font, cardLibraryMeta(cards[cardIndex]), 14, {66.0f, y + 27.0f}, cardRarityColor(cards[cardIndex]), 196.0f);
        }
        if (visibleCardIndices.size() > VisibleCardRows)
        {
            drawText(window, font, fmt::format("{}-{} of {}  mouse wheel", listOffset + 1, lastVisible, visibleCardIndices.size()), 14, {46.0f, 610.0f}, Muted, 220.0f);
        }
        copyButton.draw(window);
        newButton.draw(window);
        refreshButton.draw(window);
    }

    void drawEditorPanel(sf::RenderWindow& window)
    {
        drawRoundedPanel(window, {EditorPanelX, EditorPanelY}, {EditorPanelWidth, PanelHeight}, Panel);
        drawWorkspaceHeader(
            window,
            font,
            {EditorPanelX, EditorPanelY},
            EditorPanelWidth,
            "Edit Card",
            "TAB: NEXT   ENTER: SAVE");
        titleField.draw(window);
        imageField.draw(window);
        typeField.draw(window);
        drawFieldCaption(window, font, "TITLE", titleField);
        drawFieldCaption(window, font, "IMAGE PATH", imageField);
        drawFieldCaption(window, font, "CARD TYPE", typeField);
        drawArrayEditor(window);
        deleteButton.draw(window);
        saveButton.draw(window);
        drawText(window, font, status, 16, {340.0f, 702.0f}, statusColor, 174.0f);
    }

    void drawActionReferenceField(sf::RenderWindow& window, std::size_t referenceIndex)
    {
        InputBox& field = actionRefFields[referenceIndex];
        if (!isVisibleInArrayViewport(field.bounds()))
        {
            return;
        }
        field.draw(window);
        const sf::FloatRect bounds = field.bounds();
        const float centerX = bounds.position.x + bounds.size.x - 15.0f;
        const float centerY = bounds.position.y + bounds.size.y * 0.5f + 1.0f;
        sf::ConvexShape arrow(3);
        arrow.setPoint(0, {centerX - 5.0f, centerY - 3.0f});
        arrow.setPoint(1, {centerX + 5.0f, centerY - 3.0f});
        arrow.setPoint(2, {centerX, centerY + 3.0f});
        arrow.setFillColor(openActionDropdownIndex && *openActionDropdownIndex == referenceIndex
            ? Accent
            : Muted);
        window.draw(arrow);
    }

    void drawRarityValueField(sf::RenderWindow& window, std::size_t valueIndex)
    {
        InputBox& field = stringValueFields[valueIndex];
        if (!isVisibleInArrayViewport(field.bounds()))
        {
            return;
        }
        field.draw(window);
        if (!isRarityField(valueIndex))
        {
            return;
        }

        const sf::FloatRect bounds = field.bounds();
        const float centerX = bounds.position.x + bounds.size.x - 15.0f;
        const float centerY = bounds.position.y + bounds.size.y * 0.5f + 1.0f;
        sf::ConvexShape arrow(3);
        arrow.setPoint(0, {centerX - 5.0f, centerY - 3.0f});
        arrow.setPoint(1, {centerX + 5.0f, centerY - 3.0f});
        arrow.setPoint(2, {centerX, centerY + 3.0f});
        arrow.setFillColor(openRarityDropdownIndex && *openRarityDropdownIndex == valueIndex
            ? Accent
            : Muted);
        window.draw(arrow);
    }

    void drawActionKindValueField(sf::RenderWindow& window)
    {
        actionKindField.draw(window);
        const sf::FloatRect bounds = actionKindField.bounds();
        const float centerX = bounds.position.x + bounds.size.x - 15.0f;
        const float centerY = bounds.position.y + bounds.size.y * 0.5f + 1.0f;
        sf::ConvexShape arrow(3);
        arrow.setPoint(0, {centerX - 5.0f, centerY - 3.0f});
        arrow.setPoint(1, {centerX + 5.0f, centerY - 3.0f});
        arrow.setPoint(2, {centerX, centerY + 3.0f});
        arrow.setFillColor(actionKindDropdownOpen ? Accent : Muted);
        window.draw(arrow);
    }

    void drawActionLinkButton(sf::RenderWindow& window, std::size_t referenceIndex)
    {
        if (!isVisibleInArrayViewport(actionRefFields[referenceIndex].bounds()))
        {
            return;
        }
        const bool enabled = linkedActionIndex(referenceIndex).has_value();
        const bool hovered = enabled && hoveredActionLink && *hoveredActionLink == referenceIndex;
        const sf::FloatRect bounds = actionLinkButtonBounds(referenceIndex);
        bayou::client::drawBeveledPlate(
            window,
            bounds.position,
            bounds.size,
            enabled
            ? (hovered ? sf::Color(67, 84, 92) : AccentDark)
                : sf::Color(41, 45, 45, 220),
            enabled
            ? (hovered ? sf::Color(202, 220, 226) : sf::Color(112, 132, 141))
                : sf::Color(77, 83, 83),
            hovered,
            5.0f);
        if (!hasActionLinkTexture)
        {
            return;
        }

        sf::Sprite sprite(actionLinkTexture);
        const sf::Vector2u textureSize = actionLinkTexture.getSize();
        const float scale = std::min(
            22.0f / static_cast<float>(textureSize.x),
            22.0f / static_cast<float>(textureSize.y));
        sprite.setScale({scale, scale});
        const sf::Vector2f spriteSize(
            static_cast<float>(textureSize.x) * scale,
            static_cast<float>(textureSize.y) * scale);
        sprite.setPosition({
            bounds.position.x + (bounds.size.x - spriteSize.x) * 0.5f,
            bounds.position.y + (bounds.size.y - spriteSize.y) * 0.5f});
        if (!enabled)
        {
            sprite.setColor(sf::Color(112, 112, 106, 105));
        }
        window.draw(sprite);
    }

    void drawActionDropdown(sf::RenderWindow& window)
    {
        const std::optional<ActionDropdownLayout> layout = actionDropdownLayout();
        if (!layout)
        {
            return;
        }
        bayou::client::clearUiHoverTargets();
        if (hoveredActionDropdownItem)
            bayou::client::observeUiHover(0xD0000000ULL + *hoveredActionDropdownItem, true);
        bayou::client::drawMaterialPlate(
            window,
            layout->bounds.position,
            layout->bounds.size,
            bayou::client::PlateStyle{
                .fill = sf::Color(7, 13, 14, 252),
                .frame = sf::Color(136, 158, 168, 245),
                .cut = 6.0f,
                .state = bayou::client::PlateState::Normal,
                .sheen = 0.32f,
                .rivets = false,
                .brackets = false,
                .recessed = false,
                .focused = false,
                .focusKeyline = false,
                .focusPhase = 0.0f});

        const std::vector<std::size_t> matches = filteredActionIndices();
        if (matches.empty())
        {
            drawText(
                window,
                font,
                actions.empty() ? "No saved actions" : "No matching actions",
                15,
                {layout->bounds.position.x + 12.0f, layout->bounds.position.y + 7.0f},
                Muted);
            return;
        }

        for (std::size_t row = 0; row < layout->visibleRows; ++row)
        {
            const std::size_t filteredIndex = layout->firstRow + row;
            if (filteredIndex >= matches.size())
            {
                break;
            }
            const float y = layout->bounds.position.y + static_cast<float>(row) * ActionDropdownRowHeight;
            const bool highlighted = filteredIndex == actionDropdownSelection ||
                (hoveredActionDropdownItem && *hoveredActionDropdownItem == filteredIndex);
            if (highlighted)
            {
                bayou::client::drawMaterialPlate(
                    window,
                    {layout->bounds.position.x + 3.0f, y + 2.0f},
                    {layout->bounds.size.x - 6.0f, ActionDropdownRowHeight - 4.0f},
                    bayou::client::PlateStyle{
                        .fill = sf::Color(38, 31, 49, 248),
                        .frame = sf::Color(126, 88, 165, 210),
                        .cut = 4.0f,
                        .state = bayou::client::PlateState::Normal,
                        .sheen = 0.24f,
                        .rivets = false,
                        .brackets = false,
                        .recessed = false,
                        .focused = false,
                        .focusKeyline = false,
                        .focusPhase = 0.0f});
            }
            const card_data::Action& action = actions[matches[filteredIndex]];
            drawText(
                window,
                font,
                action.name,
                14,
                {layout->bounds.position.x + 11.0f, y + 5.0f},
                Ink,
                layout->bounds.size.x - 20.0f);
            drawText(
                window,
                font,
                action.kind + " / " + action.pattern,
                11,
                {layout->bounds.position.x + 11.0f, y + 24.0f},
                Muted,
                layout->bounds.size.x - 20.0f);
            if (row + 1 < layout->visibleRows)
            {
                sf::RectangleShape separator({layout->bounds.size.x - 8.0f, 1.0f});
                separator.setPosition({layout->bounds.position.x + 4.0f, y + ActionDropdownRowHeight - 1.0f});
        separator.setFillColor(sf::Color(49, 65, 72));
                window.draw(separator);
            }
        }

        if (matches.size() > layout->visibleRows)
        {
            const float trackHeight = layout->bounds.size.y - 8.0f;
            const float thumbHeight = std::max(
                12.0f,
                trackHeight * static_cast<float>(layout->visibleRows) / static_cast<float>(matches.size()));
            const std::size_t maximumOffset = matches.size() - layout->visibleRows;
            const float thumbY = layout->bounds.position.y + 4.0f +
                (trackHeight - thumbHeight) * static_cast<float>(layout->firstRow) /
                    static_cast<float>(maximumOffset);
            sf::RectangleShape thumb({3.0f, thumbHeight});
            thumb.setPosition({layout->bounds.position.x + layout->bounds.size.x - 6.0f, thumbY});
            thumb.setFillColor(Accent);
            window.draw(thumb);
        }
    }

    void drawRarityDropdown(sf::RenderWindow& window)
    {
        const std::optional<RarityDropdownLayout> layout = rarityDropdownLayout();
        if (!layout)
        {
            return;
        }
        bayou::client::clearUiHoverTargets();
        if (hoveredRarityDropdownItem)
            bayou::client::observeUiHover(0xD1000000ULL + *hoveredRarityDropdownItem, true);

        bayou::client::drawMaterialPlate(
            window,
            layout->bounds.position,
            layout->bounds.size,
            bayou::client::PlateStyle{
                .fill = sf::Color(7, 13, 14, 252),
                .frame = sf::Color(136, 158, 168, 245),
                .cut = 6.0f,
                .state = bayou::client::PlateState::Normal,
                .sheen = 0.32f,
                .rivets = false,
                .brackets = false,
                .recessed = false,
                .focused = false,
                .focusKeyline = false,
                .focusPhase = 0.0f});

        for (std::size_t row = 0; row < layout->visibleRows; ++row)
        {
            const std::size_t optionIndex = layout->firstRow + row;
            if (optionIndex >= CardRarityOptions.size())
            {
                break;
            }
            const float y = layout->bounds.position.y + static_cast<float>(row) * RarityDropdownRowHeight;
            const bool highlighted = optionIndex == rarityDropdownSelection ||
                (hoveredRarityDropdownItem && *hoveredRarityDropdownItem == optionIndex);
            if (highlighted)
            {
                bayou::client::drawMaterialPlate(
                    window,
                    {layout->bounds.position.x + 3.0f, y + 2.0f},
                    {layout->bounds.size.x - 6.0f, RarityDropdownRowHeight - 4.0f},
                    bayou::client::PlateStyle{
                        .fill = sf::Color(38, 31, 49, 248),
                        .frame = sf::Color(126, 88, 165, 210),
                        .cut = 4.0f,
                        .state = bayou::client::PlateState::Normal,
                        .sheen = 0.24f,
                        .rivets = false,
                        .brackets = false,
                        .recessed = false,
                        .focused = false,
                        .focusKeyline = false,
                        .focusPhase = 0.0f});
            }
            drawText(
                window,
                font,
                CardRarityOptions[optionIndex],
                15,
                {layout->bounds.position.x + 10.0f, y + 8.0f},
                Ink,
                layout->bounds.size.x - 20.0f);
            if (row + 1 < layout->visibleRows)
            {
                sf::RectangleShape separator({layout->bounds.size.x - 8.0f, 1.0f});
                separator.setPosition({layout->bounds.position.x + 4.0f, y + RarityDropdownRowHeight - 1.0f});
                separator.setFillColor(sf::Color(49, 65, 72));
                window.draw(separator);
            }
        }

        if (CardRarityOptions.size() > layout->visibleRows)
        {
            const float trackHeight = layout->bounds.size.y - 8.0f;
            const float thumbHeight = std::max(
                12.0f,
                trackHeight * static_cast<float>(layout->visibleRows) /
                    static_cast<float>(CardRarityOptions.size()));
            const std::size_t maximumOffset = CardRarityOptions.size() - layout->visibleRows;
            const float thumbY = layout->bounds.position.y + 4.0f +
                (trackHeight - thumbHeight) * static_cast<float>(layout->firstRow) /
                    static_cast<float>(maximumOffset);
            sf::RectangleShape thumb({3.0f, thumbHeight});
            thumb.setPosition({layout->bounds.position.x + layout->bounds.size.x - 6.0f, thumbY});
            thumb.setFillColor(Accent);
            window.draw(thumb);
        }
    }

    void drawActionKindDropdown(sf::RenderWindow& window)
    {
        const std::optional<ActionKindDropdownLayout> layout = actionKindDropdownLayout();
        if (!layout)
        {
            return;
        }
        bayou::client::clearUiHoverTargets();
        if (hoveredActionKindDropdownItem)
            bayou::client::observeUiHover(0xD2000000ULL + *hoveredActionKindDropdownItem, true);

        bayou::client::drawMaterialPlate(
            window,
            layout->bounds.position,
            layout->bounds.size,
            bayou::client::PlateStyle{
                .fill = sf::Color(7, 13, 14, 252),
                .frame = sf::Color(136, 158, 168, 245),
                .cut = 6.0f,
                .state = bayou::client::PlateState::Normal,
                .sheen = 0.32f,
                .rivets = false,
                .brackets = false,
                .recessed = false,
                .focused = false,
                .focusKeyline = false,
                .focusPhase = 0.0f});

        for (std::size_t row = 0; row < layout->visibleRows; ++row)
        {
            const std::size_t optionIndex = layout->firstRow + row;
            if (optionIndex >= ActionKindOptions.size())
            {
                break;
            }
            const float y = layout->bounds.position.y + static_cast<float>(row) * ActionKindDropdownRowHeight;
            const bool highlighted = optionIndex == actionKindDropdownSelection ||
                (hoveredActionKindDropdownItem && *hoveredActionKindDropdownItem == optionIndex);
            if (highlighted)
            {
                bayou::client::drawMaterialPlate(
                    window,
                    {layout->bounds.position.x + 3.0f, y + 2.0f},
                    {layout->bounds.size.x - 6.0f, ActionKindDropdownRowHeight - 4.0f},
                    bayou::client::PlateStyle{
                        .fill = sf::Color(38, 31, 49, 248),
                        .frame = sf::Color(126, 88, 165, 210),
                        .cut = 4.0f,
                        .state = bayou::client::PlateState::Normal,
                        .sheen = 0.24f,
                        .rivets = false,
                        .brackets = false,
                        .recessed = false,
                        .focused = false,
                        .focusKeyline = false,
                        .focusPhase = 0.0f});
            }
            drawText(
                window,
                font,
                ActionKindOptions[optionIndex],
                16,
                {layout->bounds.position.x + 11.0f, y + 8.0f},
                Ink,
                layout->bounds.size.x - 20.0f);
            if (row + 1 < layout->visibleRows)
            {
                sf::RectangleShape separator({layout->bounds.size.x - 8.0f, 1.0f});
                separator.setPosition({layout->bounds.position.x + 4.0f, y + ActionKindDropdownRowHeight - 1.0f});
                separator.setFillColor(sf::Color(49, 65, 72));
                window.draw(separator);
            }
        }

        if (ActionKindOptions.size() > layout->visibleRows)
        {
            const float trackHeight = layout->bounds.size.y - 8.0f;
            const float thumbHeight = std::max(
                12.0f,
                trackHeight * static_cast<float>(layout->visibleRows) /
                    static_cast<float>(ActionKindOptions.size()));
            const std::size_t maximumOffset = ActionKindOptions.size() - layout->visibleRows;
            const float thumbY = layout->bounds.position.y + 4.0f +
                (trackHeight - thumbHeight) * static_cast<float>(layout->firstRow) /
                    static_cast<float>(maximumOffset);
            sf::RectangleShape thumb({3.0f, thumbHeight});
            thumb.setPosition({layout->bounds.position.x + layout->bounds.size.x - 6.0f, thumbY});
            thumb.setFillColor(Accent);
            window.draw(thumb);
        }
    }

    static void drawFormScrollTrack(sf::RenderWindow& window, sf::Vector2f position,
                                    float height, float contentHeight, float offset, float minThumb)
    {
        if (contentHeight <= height) return;
        sf::RectangleShape track({5.0f, height});
        track.setPosition(position);
        track.setFillColor(sf::Color(49, 57, 70));
        window.draw(track);

        const float thumbHeight = std::max(minThumb, height * height / contentHeight);
        const float travel = (height - thumbHeight) * offset / (contentHeight - height);
        sf::RectangleShape thumb({5.0f, thumbHeight});
        thumb.setPosition({position.x, position.y + travel});
        thumb.setFillColor(Accent);
        window.draw(thumb);
    }

    void drawArrayEditor(sf::RenderWindow& window)
    {
        layoutArrayControls();
        // The focus ring extends beyond the field bounds at either scroll limit.
        sf::RectangleShape viewport({470.0f + 2.0f * ArrayFramePadding,
                                     ArrayViewportHeight + 2.0f * ArrayFramePadding});
        viewport.setPosition({340.0f - ArrayFramePadding, ArrayViewportTop - ArrayFramePadding});
        viewport.setFillColor(sf::Color(8, 18, 20, 246));
        viewport.setOutlineThickness(1.0f);
        viewport.setOutlineColor(Line);
        window.draw(viewport);
        drawFormScrollTrack(window, {ArrayTrackX, ArrayViewportTop}, ArrayViewportHeight,
                            editorContentHeight, editorScroll, ArrayRowHeight);

        for (const auto& [label, position, ruleEnd] : arraySectionLabels)
        {
            if (position.y >= ArrayViewportTop && position.y <= ArrayViewportBottom - 16.0f)
            {
                const bool emptyLabel = label.rfind("No ", 0) == 0;
                if (!emptyLabel)
                {
                    sf::RectangleShape key({3.0f, 17.0f});
                    key.setPosition({position.x, position.y + 1.0f});
                    key.setFillColor(VioletBright);
                    window.draw(key);
                    sf::RectangleShape rule({ruleEnd - position.x - 146.0f, 1.0f});
                    rule.setPosition({position.x + 146.0f, position.y + 10.0f});
                    rule.setFillColor(sf::Color(Line.r, Line.g, Line.b, 150));
                    window.draw(rule);
                    drawText(window, font, label, 15, position + sf::Vector2f(10.0f, 0.0f), Accent, 132.0f);
                }
                else
                {
                    drawText(window, font, label, 14, position, Muted, 320.0f);
                }
            }
        }

        drawVisibleButton(window, addTraitButton);
        drawVisibleButton(window, addKeywordButton);
        drawVisibleButton(window, addPassiveButton);
        if (formHasTraces()) drawVisibleButton(window,tracesMarkerButton);
        drawVisibleButton(window, addIntegerButton);
        drawVisibleButton(window, addStringButton);
        drawVisibleButton(window, addListButton);
        drawVisibleButton(window, addActionRefButton);
        if (serverSupportsAbilityObjects) {drawVisibleField(window,cardAbilityReferenceField);drawVisibleField(window,sacrificeAbilityReferenceField);}
        for (InputBox& field : traitFields)
        {
            drawVisibleField(window, field);
        }
        for (InputBox& field : keywordFields)
        {
            drawVisibleField(window, field);
        }
        for (InputBox& field : passiveFields)
        {
            drawVisibleField(window, field);
        }
        for (std::size_t i = 0; i < intKeyFields.size() && i < intValueFields.size(); ++i)
        {
            drawVisibleField(window, intKeyFields[i]);
            drawVisibleField(window, intValueFields[i]);
        }
        for (std::size_t i = 0; i < stringKeyFields.size() && i < stringValueFields.size(); ++i)
        {
            drawVisibleField(window, stringKeyFields[i]);
            drawRarityValueField(window, i);
        }
        for (StringListEditor& editor : listEditors)
        {
            drawVisibleField(window, editor.keyField);
            for (InputBox& field : editor.valueFields)
            {
                drawVisibleField(window, field);
            }
        }
        for (InputBox& field : actionDisplayNameFields)
        {
            drawVisibleField(window, field);
        }
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            drawActionReferenceField(window, i);
        }
        for (EditorButton& button : removeTraitButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : removeKeywordButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : removePassiveButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : removeIntegerButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : removeStringButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : removeListButtons)
        {
            drawVisibleButton(window, button);
        }
        for (EditorButton& button : addListValueButtons)
        {
            drawVisibleButton(window, button);
        }
        for (std::vector<EditorButton>& buttons : removeListValueButtons)
        {
            for (EditorButton& button : buttons)
            {
                drawVisibleButton(window, button);
            }
        }
        for (EditorButton& button : removeActionRefButtons)
        {
            drawVisibleButton(window, button);
        }
        for (std::size_t i = 0; i < actionRefFields.size(); ++i)
        {
            drawActionLinkButton(window, i);
        }
        drawActionDropdown(window);
        drawRarityDropdown(window);
    }

    void layoutActionFields()
    {
        actionStateField.setPosition({340.0f, 232.0f});
        actionNextStateField.setPosition({600.0f, 232.0f});
        actionKindField.setPosition({340.0f, 290.0f});
        actionPatternField.setPosition({600.0f, 290.0f});
        actionMinRangeField.setPosition({340.0f, 348.0f});
        actionMaxRangeField.setPosition({600.0f, 348.0f});
        actionDamageField.setPosition({340.0f, 406.0f});
        actionPurifyField.setPosition({490.0f, 464.0f});
        actionRootedField.setPosition({490.0f, 522.0f});
        actionHealField.setPosition({600.0f, 406.0f});
        actionLifedrainField.setPosition({710.0f, 406.0f});
        actionCanMoveField.setPosition({340.0f, 464.0f});
        actionCanAttackField.setPosition({600.0f, 464.0f});
        actionPassThroughField.setPosition({340.0f, 522.0f});
        actionLineOfSightField.setPosition({600.0f, 522.0f});
        actionStatusTurnsField.setPosition({340.0f, 580.0f});
        actionSlowField.setPosition({460.0f, 580.0f});
        actionCooldownTurnsField.setPosition({600.0f, 580.0f});
        actionPushField.setPosition({340.0f, 638.0f});
        actionControlField.setPosition({460.0f, 638.0f});
        actionRepeatField.setPosition({580.0f, 638.0f});
        actionPullField.setPosition({700.0f, 638.0f});
        actionInfestField.setPosition({870.0f, InfestFieldTop});
        layoutActionTargetFilterControls();
    }

    void drawActionEditorPanel(sf::RenderWindow& window)
    {
        drawRoundedPanel(window, {EditorPanelX, EditorPanelY}, {ActionEditorPanelWidth, PanelHeight}, Panel);
        drawWorkspaceHeader(
            window,
            font,
            {EditorPanelX, EditorPanelY},
            ActionEditorPanelWidth,
            "Edit Action",
            "CLICK SWITCHES TO TURN ON / OFF");
        actionNameField.draw(window);
        drawFieldCaption(window, font, "ACTION NAME", actionNameField);
        layoutActionFields();
        const std::vector<std::pair<std::string, sf::Vector2f>> labels = {
            {"State", {340.0f, 208.0f}},
            {"Next state", {600.0f, 208.0f}},
            {"Kind", {340.0f, 266.0f}},
            {"Pattern", {600.0f, 266.0f}},
            {"Minimum range", {340.0f, 324.0f}},
            {"Maximum range", {600.0f, 324.0f}},
            {"Damage", {340.0f, 382.0f}},
            {"Heal", {600.0f, 382.0f}},
            {"Lifedrain", {710.0f, 382.0f}},
            {"Can move", {340.0f, 440.0f}},
            {"Purify", {490.0f, 440.0f}},
            {"Rooted", {490.0f, 498.0f}},
            {"Can attack", {600.0f, 440.0f}},
            {"Pass through", {340.0f, 498.0f}},
            {"Line of sight", {600.0f, 498.0f}},
            {"Status turns", {340.0f, 556.0f}},
            {"Slow", {460.0f, 556.0f}},
            {"Cooldown turns", {600.0f, 556.0f}},
            {"Push", {340.0f, 614.0f}},
            {"Control", {460.0f, 614.0f}},
            {"Repeat", {580.0f, 614.0f}},
            {"Pull", {700.0f, 614.0f}},
        };
        for (const auto& [label, position] : labels)
        {
            drawText(window, font, label, 14, position + sf::Vector2f(0.0f, 2.0f), Muted);
        }
        for (InputBox* field : focusOrder)
        {
            if (field != &actionSearchField && field != &actionNameField && field != &actionKindField && !actionTargetFilterIndex(field))
            {
                field->draw(window);
            }
        }
        drawActionKindValueField(window);

        sf::RectangleShape divider({2.0f, 524.0f});
        divider.setPosition({846.0f, 152.0f});
        divider.setFillColor(sf::Color(Line.r, Line.g, Line.b, 190));
        window.draw(divider);

        bayou::client::drawMaterialPlate(
            window,
            {858.0f, 154.0f},
            {374.0f, 40.0f},
            bayou::client::PlateStyle{
                .fill = sf::Color(15, 24, 31, 248),
                .frame = sf::Color(80, 101, 112, 210),
                .cut = 6.0f,
                .state = bayou::client::PlateState::Normal,
                .sheen = 0.34f,
                .rivets = false,
                .brackets = false,
                .recessed = false,
                .focused = false,
                .focusKeyline = false,
                .focusPhase = 0.0f});
        sf::RectangleShape targetKey({3.0f, 22.0f});
        targetKey.setPosition({870.0f, 163.0f});
        targetKey.setFillColor(VioletBright);
        window.draw(targetKey);
        drawText(window, font, "Target Filter", 20, {882.0f, 161.0f}, Ink);
        drawText(window, font, "Every entry must match a Trait or Keyword.", 14, {870.0f, 198.0f}, Muted);
        drawText(window, font, "Legacy construct means Mechanical.", 14, {870.0f, 216.0f}, Muted);
        addActionTargetFilterButton.draw(window);

        sf::RectangleShape targetFilterArea(
            {368.0f, TargetFilterRowHeight * VisibleTargetFilterRows + 8.0f});
        targetFilterArea.setPosition({864.0f, TargetFilterTop - 4.0f});
        targetFilterArea.setFillColor(sf::Color(8, 18, 20, 246));
        targetFilterArea.setOutlineThickness(1.0f);
        targetFilterArea.setOutlineColor(Line);
        window.draw(targetFilterArea);
        if (actionTargetFilterFields.empty())
        {
            drawText(window, font, "Any target", 16, {870.0f, TargetFilterTop + 6.0f}, Ink, 294.0f);
        }
        for (std::size_t i = actionTargetFilterOffset;
             i < actionTargetFilterFields.size() &&
                 i < actionTargetFilterOffset + VisibleTargetFilterRows;
             ++i)
        {
            actionTargetFilterFields[i].draw(window);
        }
        for (EditorButton& button : removeActionTargetFilterButtons)
        {
            button.draw(window);
        }
        if (actionTargetFilterFields.size() > VisibleTargetFilterRows)
        {
            const std::size_t lastVisible = std::min(
                actionTargetFilterFields.size(),
                actionTargetFilterOffset + VisibleTargetFilterRows);
            drawText(
                window,
                font,
                fmt::format("{}-{} of {}  mouse wheel", actionTargetFilterOffset + 1,
                            lastVisible, actionTargetFilterFields.size()),
                12,
                {870.0f, TargetFilterTop + TargetFilterRowHeight * VisibleTargetFilterRows + 7.0f},
                Muted,
                306.0f);

            drawFormScrollTrack(window, {1224.0f, TargetFilterTop},
                                TargetFilterRowHeight * VisibleTargetFilterRows,
                                TargetFilterRowHeight * static_cast<float>(actionTargetFilterFields.size()),
                                TargetFilterRowHeight * static_cast<float>(actionTargetFilterOffset),
                                TargetFilterRowHeight);
        }
        drawText(window, font, "Infest unit", 14, {870.0f, InfestFieldTop - 24.0f}, Muted);
        actionInfestField.draw(window);
        drawActionKindDropdown(window);
        deleteButton.draw(window);
        saveActionButton.draw(window);
        drawText(window, font, status, 16, {340.0f, 702.0f}, statusColor, 174.0f);
    }

    void drawVisibleField(sf::RenderWindow& window, InputBox& field)
    {
        if (isVisibleInArrayViewport(field.bounds()))
        {
            field.draw(window);
        }
    }

    void drawVisibleButton(sf::RenderWindow& window, EditorButton& button)
    {
        if (isVisibleInArrayViewport(button.bounds()))
        {
            button.draw(window);
        }
    }

    void drawPreviewPanel(sf::RenderWindow& window)
    {
        drawRoundedPanel(window, {PreviewPanelX, PreviewPanelY}, {PreviewPanelWidth, PanelHeight}, Panel);
        drawWorkspaceHeader(
            window,
            font,
            {PreviewPanelX, PreviewPanelY},
            PreviewPanelWidth,
            "Card Preview",
            "LIVE RENDER");
        const card_data::Card card = cardFromForm();
        const sf::Color rarityColor = cardRarityColor(card);
        const bool creature = card.type == "Unit" || game_data::isHeroCard(card);
        const game_data::GameCard gameCard = game_data::toGameCard(card);

        drawRoundedPanel(window, {928.0f, 154.0f}, {250.0f, 322.0f}, sf::Color(27, 39, 38), rarityColor);
        const sf::FloatRect art{{940.0f, 200.0f}, {226.0f, 130.0f}};
        drawRoundedPanel(window, art.position, art.size, sf::Color(7, 16, 18), Line);
        if (hasPreviewImage)
        {
            drawCroppedPreviewArt(window, previewTexture, art);
        }
        else
        {
            bayou::client::drawCenteredText(window, font, "NO IMAGE", 18, {1053.0f, 244.0f}, previewMessageColor);
            bayou::client::drawCenteredText(window, font, elideToWidth(font, previewMessage, 12, 206.0f),
                12, {1053.0f, 275.0f}, previewMessageColor);
        }

        bayou::client::drawBeveledPlate(
            window,
            {940.0f, 164.0f},
            {92.0f, 26.0f},
            sf::Color(18, 24, 24, 244),
            rarityColor,
            true,
            5.0f);
        bayou::client::drawCenteredText(window, font, cardRarityLabel(card), 13, {986.0f, 177.0f}, rarityColor);
        bayou::client::drawBeveledPlate(
            window,
            {1040.0f, 164.0f},
            {126.0f, 26.0f},
            sf::Color(18, 24, 24, 244),
            game_data::isHeroCard(card) ? sf::Color(248, 214, 112) : sf::Color(150, 210, 235),
            false,
            5.0f);
        bayou::client::drawCenteredText(window, font, elideToWidth(font, cardCostLabel(card), 12, 112.0f),
            12, {1103.0f, 177.0f}, Ink);

        bayou::client::drawCenteredText(
            window,
            font,
            elideToWidth(font, card.title.empty() ? "Untitled Card" : card.title, 22, 210.0f),
            22,
            {1053.0f, 352.0f},
            Ink);
        bayou::client::drawCenteredText(window, font, elideToWidth(font, card.type, 15, 210.0f),
            15, {1053.0f, 378.0f}, rarityColor);
        const std::vector<std::string> statLines = wrapText(font, cardStatLabel(card), 14, 210.0f);
        const std::size_t visibleStatLines = std::min<std::size_t>(statLines.size(), 3);
        const float firstStatY = 414.0f - static_cast<float>(visibleStatLines - 1) * 8.0f;
        for (std::size_t i = 0; i < visibleStatLines; ++i)
        {
            const std::string line = i + 1 == visibleStatLines && statLines.size() > visibleStatLines
                ? elideToWidth(font, statLines[i], 14, 210.0f)
                : statLines[i];
            bayou::client::drawCenteredText(
                window,
                font,
                line,
                14,
                {1053.0f, firstStatY + static_cast<float>(i) * 16.0f},
                sf::Color(224, 210, 176));
        }
        const float statRuleY = 443.0f;
        bayou::client::drawSeparatorRule(window, {958.0f, statRuleY}, 190.0f, false);
        bayou::client::drawCenteredText(
            window,
            font,
            "Deck limit: " + std::to_string(game_data::cardDeckLimit(card)),
            14,
            {1053.0f, statRuleY + 20.0f},
            sf::Color(248, 214, 112));

        bayou::client::drawMaterialPlate(
            window,
            {874.0f, 488.0f},
            {344.0f, 34.0f},
            bayou::client::PlateStyle{
                .fill = sf::Color(14, 23, 29, 248),
                .frame = sf::Color(80, 101, 112, 190),
                .cut = 5.0f,
                .state = bayou::client::PlateState::Normal,
                .sheen = 0.30f,
                .rivets = false,
                .brackets = false,
                .recessed = false,
                .focused = false,
                .focusKeyline = false,
                .focusPhase = 0.0f});
        sf::RectangleShape detailsKey({3.0f, 18.0f});
        detailsKey.setPosition({884.0f, 496.0f});
        detailsKey.setFillColor(VioletBright);
        window.draw(detailsKey);
        drawText(window, font, "CARD DETAILS", 17, {895.0f, 493.0f}, Ink);

        const auto drawStatBadge = [&](float x, const std::string& label, const std::string& value, sf::Color color) {
            bayou::client::drawBeveledPlate(
                window,
                {x, 530.0f},
                {78.0f, 42.0f},
                sf::Color(10, 17, 18, 244),
                sf::Color(color.r, color.g, color.b, 190),
                false,
                5.0f);
            bayou::client::drawCenteredText(window, font, label, 12, {x + 39.0f, 542.0f}, Muted);
            bayou::client::drawCenteredText(window, font, elideToWidth(font, value, 14, 68.0f),
                14, {x + 39.0f, 560.0f}, color);
        };

        const int cost = game_data::isHeroCard(card)
            ? game_data::cardInt(card, "heroCost", 0)
            : game_data::cardInt(card, "cost", 0);
        drawStatBadge(882.0f, game_data::isHeroCard(card) ? "HERO COST" : "COST", std::to_string(cost),
                      game_data::isHeroCard(card) ? sf::Color(248, 214, 112) : sf::Color(150, 210, 235));
        drawStatBadge(968.0f, creature ? "HEALTH" : "POWER",
                      std::to_string(creature ? gameCard.health : gameCard.power),
                      creature ? sf::Color(224, 210, 176) : sf::Color(205, 175, 235));
        if (!creature)
        {
            drawStatBadge(1054.0f, "EFFECT", gameCard.effect, sf::Color(205, 175, 235));
        }
        drawStatBadge(creature ? 1054.0f : 1140.0f, "DECK LIMIT", std::to_string(game_data::cardDeckLimit(card)),
                      sf::Color(248, 214, 112));

        // Keep the footer inside the live preview even while editing long lists.
        auto drawTagSection = [&](const std::string& label, const std::vector<std::string>& values, float y) {
            drawText(window, font, label, 14, {882.0f, y + 1.0f}, Muted);
            const std::string text = values.empty() ? "None" : joinStrings(values, ", ");
            const auto lines = wrapText(font, text, 14, 248.0f);
            for (std::size_t i = 0; i < lines.size() && i < 2; ++i)
            {
                drawText(window, font, lines[i] + (i == 1 && lines.size() > 2 ? "..." : ""), 14,
                    {970.0f, y + static_cast<float>(i) * 17.0f}, values.empty() ? Muted : Ink, 248.0f);
            }
        };

        drawTagSection("TRAITS", card.traits, 582.0f);
        drawTagSection("KEYWORDS", card.keywords, 620.0f);
        auto displayedPassives = card.passives;
        if (!card.tracesMarkerName.empty())
        {
            for (auto& label : displayedPassives)
            {
                if (!isTracesLabel(label)) continue;
                label += ": " + card.tracesMarkerName;
                break;
            }
        }
        drawTagSection("PASSIVES", displayedPassives, 658.0f);
        if (creature)
        {
            drawTagSection("ACTIONS", {std::to_string(card.actionNames.size())}, 696.0f);
        }
        else
        {
            drawTagSection("EFFECT", {gameCard.effect}, 696.0f);
        }
    }

    void setStatus(const std::string& message, sf::Color color)
    {
        if (status != message) bayou::client::emitUiStatus(message, color != Warn);
        status = message;
        statusColor = color;
    }
};
