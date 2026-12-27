module;

#include <SFML/Graphics.hpp>
#include <SFML/Window/Clipboard.hpp>

#include "../client/client_ui.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <utility>

export module inputbox;

export struct InputBoxStyle
{
    sf::Color fieldFill = sf::Color(8, 13, 14, 235);
    sf::Color inactiveOutline = sf::Color(78, 96, 104);
    sf::Color activeOutline = sf::Color(202, 220, 226);
    sf::Color labelColor = sf::Color(246, 232, 200);
    sf::Color textColor = sf::Color(246, 238, 218);
    sf::Color selectionColor = sf::Color(104, 76, 134, 170);
    sf::Color cursorColor = sf::Color(212, 231, 236);
    float outlineThickness = 2.0f;
    unsigned int labelSize = 18;
    unsigned int textSize = 20;
    // Reserve room for the outer focus ring, including below capitals with tails.
    sf::Vector2f labelOffset = {0.0f, -27.0f};
    float textInset = 10.0f;
    sf::Vector2f cursorSize = {1.5f, 24.0f};
    float selectionHeight = 24.0f;
    float horizontalPadding = 20.0f;
    sf::Color errorOutline = sf::Color(196, 72, 58);
    sf::Color placeholderColor = bayou::client::palette::InkFaint;
    // Field labels read as tracked small caps; a sentence-case label beside a
    // sentence-case value gives the eye nothing to separate them by.
    bool trackedCapsLabel = true;
};

export struct InputBox
{
    std::string content;
    bool active = false;
    bool isPassword = false;

    InputBox() = default;

    InputBox(const sf::Vector2f& position, const sf::Vector2f& size, const std::string& labelText, sf::Font& font, bool password = false)
    {
        initialize(font, labelText, position, size, clientStyle(), password);
    }

    InputBox(sf::Font& font, std::string labelText, sf::Vector2f position, sf::Vector2f size)
    {
        initialize(font, std::move(labelText), position, size, editorStyle(), false);
    }

    static InputBoxStyle clientStyle()
    {
        return {};
    }

    static InputBoxStyle editorStyle()
    {
        InputBoxStyle style;
        style.fieldFill = sf::Color(8, 15, 16, 242);
        style.inactiveOutline = sf::Color(72, 90, 98);
        style.activeOutline = sf::Color(202, 220, 226);
        style.labelColor = sf::Color(190, 205, 209);
        style.textColor = sf::Color(244, 234, 208);
        style.selectionColor = sf::Color(104, 76, 134, 170);
        style.cursorColor = sf::Color(212, 231, 236);
        style.outlineThickness = 1.0f;
        style.labelSize = 15;
        style.textSize = 18;
        style.labelOffset = {0.0f, -22.0f};
        style.textInset = 12.0f;
        style.cursorSize = {1.5f, 22.0f};
        style.selectionHeight = 22.0f;
        style.horizontalPadding = 24.0f;
        return style;
    }

    void initialize(sf::Font& font, const std::string& labelText, sf::Vector2f position, sf::Vector2f size, InputBoxStyle nextStyle, bool password = false)
    {
        style = nextStyle;
        isPassword = password;
        label.emplace(font, labelText, style.labelSize);
        text.emplace(font, "", style.textSize);

        shape.setPosition(position);
        shape.setSize(size);
        shape.setFillColor(style.fieldFill);
        shape.setOutlineThickness(style.outlineThickness);
        shape.setOutlineColor(style.inactiveOutline);

        label->setFillColor(style.labelColor);
        label->setPosition(position + style.labelOffset);

        text->setFillColor(style.textColor);
        alignTextBaseline();
        text->setPosition({textLeftEdge(), centerY()});
        refreshText();
    }

    void update(const sf::Vector2f& mousePos)
    {
        if (bayou::client::uiLeftButtonDown())
        {
            setActive(contains(mousePos));
        }
    }

    bool contains(const sf::Vector2f& point) const
    {
        return shape.getGlobalBounds().contains(point);
    }

    sf::FloatRect bounds() const
    {
        return shape.getGlobalBounds();
    }

    void setPosition(sf::Vector2f position)
    {
        shape.setPosition(position);
        if (label)
        {
            label->setPosition(position + style.labelOffset);
        }
        if (text)
        {
            text->setPosition({textLeftEdge(), centerY()});
        }
    }

    void setSize(sf::Vector2f size)
    {
        shape.setSize(size);
        if (text)
        {
            text->setPosition({textLeftEdge(), centerY()});
        }
        refreshText();
    }

    void setRightContentInset(float inset)
    {
        rightContentInset = std::max(0.0f, inset);
        refreshText();
    }

    // Marks the field as failing validation. Cleared as soon as the player edits
    // it, so an error never outlives the mistake that caused it.
    void setError(bool next)
    {
        errored = next;
    }

    bool hasError() const { return errored; }

    // Ghost text shown while the field is empty and unfocused.
    void setPlaceholder(std::string text)
    {
        placeholder = std::move(text);
    }

    void setActive(bool next)
    {
        if (next && !active) bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        active = next;
        cursorTimer = 0.0f;
        showCursor = true;
        draggingSelection = false;
        shape.setOutlineColor(active ? style.activeOutline : style.inactiveOutline);
        clampCaret();
        refreshText();
    }

    bool isActive() const
    {
        return active;
    }

    // Reuses the form's layout and focus order while presenting a binary
    // switch instead of editable text. Values retain the wire format 0/1.
    void setToggleMode(bool enabled) { toggleMode = enabled; }
    bool isToggle() const { return toggleMode; }
    bool isOn() const
    {
        try { return std::stoi(content) != 0; }
        catch (...) { return false; }
    }
    void toggle()
    {
        if (toggleMode)
        {
            setValue(isOn() ? "0" : "1");
            errored = false;
            bayou::client::emitUiSound(bayou::client::UiSound::Tap);
        }
    }

    void beginMouseSelection(sf::Vector2f mouse, bool extendSelection)
    {
        if (!active || toggleMode)
        {
            return;
        }

        // Focus may have just scrolled to the old caret. Hit-test the prefix
        // the player actually clicked before resuming normal caret scrolling.
        if (drawnPrefix && text)
        {
            displayStart = 0;
            text->setString(displayString(0, *drawnPrefix));
            drawnPrefix.reset();
        }
        setCaretFromMouse(mouse, extendSelection);
        draggingSelection = true;
    }

    void handleEvent(const sf::Event& event, const sf::RenderWindow& window)
    {
        if (toggleMode)
        {
            // Mouse activation belongs to the owning form after hit testing:
            // handling it here too would flip an already-focused switch twice.
            if (active)
            {
                if (const auto* key = event.getIf<sf::Event::KeyPressed>();
                    key && !key->control && !key->alt &&
                    (key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::Enter))
                {
                    toggle();
                }
            }
            return;
        }
        if (const auto* released = event.getIf<sf::Event::MouseButtonReleased>();
            released && released->button == sf::Mouse::Button::Left)
        {
            draggingSelection = false;
        }

        if (!active)
        {
            return;
        }

        if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>();
            pressed && pressed->button == sf::Mouse::Button::Left)
        {
            const sf::Vector2f mouse = window.mapPixelToCoords(pressed->position);
            if (contains(mouse))
            {
                beginMouseSelection(mouse, bayou::client::uiShiftDown());
            }
            return;
        }

        if (const auto* moved = event.getIf<sf::Event::MouseMoved>(); moved && draggingSelection)
        {
            setCaretFromMouse(window.mapPixelToCoords(moved->position), true);
            return;
        }

        if (const auto* keyEvent = event.getIf<sf::Event::KeyPressed>())
        {
            handleKey(*keyEvent);
            return;
        }

        if (const auto* textEvent = event.getIf<sf::Event::TextEntered>())
        {
            handleText(*textEvent);
        }
    }

    void handleText(sf::Event::TextEntered textEvent)
    {
        if (!active || toggleMode)
        {
            return;
        }

        const char c = static_cast<char>(textEvent.unicode);
        if (c >= 32 && c < 127)
        {
            // Editing the field is the player acting on the error, so the error
            // state goes away with the first keystroke.
            errored = false;
            replaceSelection(std::string(1, c));
            resetCursorBlink();
            refreshText();
        }
    }

    void updateCursor(float deltaTime)
    {
        if (!active)
        {
            return;
        }

        cursorTimer += deltaTime;
        if (cursorTimer >= 0.5f)
        {
            cursorTimer = 0.0f;
            showCursor = !showCursor;
        }
    }

    void draw(sf::RenderWindow& window) const
    {
        drawnPrefix.reset();
        const auto hitBounds = bounds();
        const bool hovered = hitBounds.contains(bayou::client::uiPointerPosition(window));
        bayou::client::observeUiHoverRect(hitBounds.position.x, hitBounds.position.y,
            hitBounds.size.x, hitBounds.size.y, hovered);
        if (label)
        {
            sf::Text drawnLabel = *label;
            if (style.trackedCapsLabel)
            {
                std::string upper = drawnLabel.getString().toAnsiString();
                for (char& character : upper)
                {
                    character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
                }
                drawnLabel.setString(upper);
                drawnLabel.setCharacterSize(std::max(9u, style.labelSize - 5u));
                drawnLabel.setLetterSpacing(1.75f);
                drawnLabel.setFillColor(
                    errored ? bayou::client::palette::DangerBright
                            : (active ? sf::Color(218, 232, 236) : sf::Color(154, 169, 174)));
                // Keep the baseline where the caller placed it despite the
                // smaller size, so existing layouts do not shift.
                drawnLabel.setPosition(
                    label->getPosition() + sf::Vector2f(0.0f, static_cast<float>(style.labelSize) * 0.28f));
            }
            bayou::client::drawCrispText(window, drawnLabel);
        }

        if (toggleMode && text)
        {
            bayou::client::drawToggleSwitch(window, text->getFont(),
                {shape.getPosition(), shape.getSize()}, isOn(), hovered, active);
            return;
        }

        drawFieldFrame(window);
        drawSelection(window);

        if (text)
        {
            if (content.empty() && !active && !placeholder.empty())
            {
                sf::Text ghost = *text;
                ghost.setString(placeholder);
                ghost.setFillColor(style.placeholderColor);
                ghost.setStyle(sf::Text::Italic);
                bayou::client::drawCrispText(window, ghost);
            }
            else
            {
                sf::Text drawnText = *text;
                if (!active && !isPassword && visibleLength() < content.size())
                {
                    std::string prefix = displayString(0, visibleLength());
                    drawnText.setString(prefix + "...");
                    while (!prefix.empty() && drawnText.getLocalBounds().size.x > maxTextWidth())
                    {
                        prefix.pop_back();
                        drawnText.setString(prefix + "...");
                    }
                    drawnPrefix = prefix.size();
                }
                bayou::client::drawCrispText(window, drawnText);
            }
        }

        if (active && showCursor)
        {
            sf::RectangleShape cursor(style.cursorSize);
            cursor.setPosition({caretX(), centerY() - style.cursorSize.y * 0.5f});
            cursor.setFillColor(style.cursorColor);
            window.draw(cursor);
        }
    }

    const std::string& getContent() const { return content; }
    const std::string& getValue() const { return content; }

    void setPasswordMode(bool password)
    {
        if (isPassword == password)
        {
            return;
        }
        isPassword = password;
        if (text)
        {
            alignTextBaseline();
        }
        refreshText();
    }

    void setContent(const std::string& value)
    {
        setValue(value);
    }

    void setValue(const std::string& value)
    {
        content = value;
        caretIndex = content.size();
        selectionAnchor = caretIndex;
        displayStart = 0;
        refreshText();
    }

    void clear()
    {
        content.clear();
        caretIndex = 0;
        selectionAnchor = 0;
        displayStart = 0;
        refreshText();
    }

private:
    sf::RectangleShape shape;
    std::optional<sf::Text> label;
    std::optional<sf::Text> text;
    InputBoxStyle style;
    float cursorTimer = 0.0f;
    bool showCursor = true;
    std::size_t caretIndex = 0;
    std::size_t selectionAnchor = 0;
    std::size_t displayStart = 0;
    mutable std::optional<std::size_t> drawnPrefix;
    bool draggingSelection = false;
    float rightContentInset = 0.0f;
    bool errored = false;
    bool toggleMode = false;
    std::string placeholder;

    float centerY() const
    {
        return shape.getPosition().y + shape.getSize().y * 0.5f;
    }

    void alignTextBaseline()
    {
        // Use a stable ascender and descender so typing never moves the line.
        // Masked passwords have only the much shorter asterisk glyph.
        const sf::Text sample(text->getFont(), isPassword ? "*" : "Ag", style.textSize);
        const auto ink = sample.getLocalBounds();
        text->setOrigin({0.0f, ink.position.y + ink.size.y * 0.5f});
    }

    static sf::ConvexShape cutRect(sf::Vector2f position, sf::Vector2f size, float cut)
    {
        cut = std::max(0.0f, std::min(cut, std::min(size.x, size.y) * 0.45f));
        sf::ConvexShape shape(8);
        shape.setPoint(0, {position.x + cut, position.y});
        shape.setPoint(1, {position.x + size.x - cut, position.y});
        shape.setPoint(2, {position.x + size.x, position.y + cut});
        shape.setPoint(3, {position.x + size.x, position.y + size.y - cut});
        shape.setPoint(4, {position.x + size.x - cut, position.y + size.y});
        shape.setPoint(5, {position.x + cut, position.y + size.y});
        shape.setPoint(6, {position.x, position.y + size.y - cut});
        shape.setPoint(7, {position.x, position.y + cut});
        return shape;
    }

    void drawFieldFrame(sf::RenderWindow& window) const
    {
        const sf::Vector2f position = shape.getPosition();
        const sf::Vector2f size = shape.getSize();
        const float cut = std::clamp(size.y * 0.16f, 3.0f, 7.0f);

        // A text field is a well cut into the panel, not a plate sitting on it.
        // The shared inset renderer supplies the top-edge shadow that sells it.
        bayou::client::drawInsetSlot(
            window,
            position,
            size,
            cut,
            style.fieldFill,
            active ? style.activeOutline : style.inactiveOutline,
            active,
            errored);

        sf::RectangleShape topGlow({std::max(0.0f, size.x - 18.0f), 1.0f});
        topGlow.setPosition({position.x + 9.0f, position.y + 3.0f});
        topGlow.setFillColor(sf::Color(221, 239, 244, active ? 95 : 42));
        window.draw(topGlow);

        // The caret alone is a weak focus cue on a dark field, and it is invisible
        // to anyone navigating by keyboard before they type.
        if (active)
        {
            // Match the ring to the state: a steel focus halo over a red error
            // frame mixes into salmon and reads as neither.
            bayou::client::drawFocusRing(
                window,
                position,
                size,
                cut,
                0.0f,
                errored ? style.errorOutline : bayou::client::palette::BrassPale);
        }
    }

    void resetCursorBlink()
    {
        cursorTimer = 0.0f;
        showCursor = true;
    }

    void clampCaret()
    {
        caretIndex = std::min(caretIndex, content.size());
        selectionAnchor = std::min(selectionAnchor, content.size());
        displayStart = std::min(displayStart, content.size());
    }

    bool hasSelection() const
    {
        return caretIndex != selectionAnchor;
    }

    std::pair<std::size_t, std::size_t> selectionRange() const
    {
        return std::minmax(caretIndex, selectionAnchor);
    }

    void clearSelection()
    {
        selectionAnchor = caretIndex;
    }

    void eraseSelection()
    {
        if (!hasSelection())
        {
            return;
        }

        const auto [first, last] = selectionRange();
        content.erase(first, last - first);
        caretIndex = first;
        selectionAnchor = caretIndex;
    }

    void replaceSelection(const std::string& replacement)
    {
        eraseSelection();
        content.insert(caretIndex, replacement);
        caretIndex += replacement.size();
        selectionAnchor = caretIndex;
    }

    void refreshText()
    {
        clampCaret();
        if (!text)
        {
            return;
        }

        if (active || isPassword)
            keepCaretVisible();
        else
            displayStart = 0;
        std::string display = displayString(displayStart, content.size());
        text->setString(display);
        while (!display.empty() && text->getLocalBounds().size.x > maxTextWidth())
        {
            display.pop_back();
            text->setString(display);
        }
    }

    void keepCaretVisible()
    {
        displayStart = std::min(displayStart, caretIndex);
        // Pull earlier characters back in after a deletion or resize.
        while (displayStart > 0)
        {
            text->setString(displayString(displayStart - 1, caretIndex));
            if (text->getLocalBounds().size.x > maxTextWidth()) break;
            --displayStart;
        }
        while (displayStart < caretIndex)
        {
            text->setString(displayString(displayStart, caretIndex));
            if (text->getLocalBounds().size.x <= maxTextWidth())
            {
                break;
            }
            ++displayStart;
        }
    }

    float maxTextWidth() const
    {
        return std::max(1.0f, textRightEdge() - textLeftEdge());
    }

    std::string displayString(std::size_t first, std::size_t last) const
    {
        return isPassword ? std::string(last - first, '*')
                          : bayou::client::singleLineText(content.substr(first, last - first));
    }

    std::size_t visibleLength() const
    {
        return text ? static_cast<std::size_t>(text->getString().getSize()) : 0;
    }

    float characterX(std::size_t index) const
    {
        if (!text)
        {
            return textLeftEdge();
        }

        const std::size_t visibleIndex = std::clamp(index, displayStart, displayStart + visibleLength()) - displayStart;
        return text->findCharacterPos(visibleIndex).x;
    }

    float caretX() const
    {
        return std::clamp(characterX(caretIndex), textLeftEdge(), textRightEdge());
    }

    float textLeftEdge() const
    {
        return shape.getPosition().x + style.textInset;
    }

    float textRightEdge() const
    {
        const float fallbackRightPadding = std::max(0.0f, style.horizontalPadding - style.textInset);
        return shape.getPosition().x + shape.getSize().x - fallbackRightPadding - rightContentInset;
    }

    std::size_t indexFromMouseX(float x) const
    {
        if (!text)
        {
            return caretIndex;
        }

        const std::size_t length = visibleLength();
        if (length == 0 || x <= text->findCharacterPos(0).x)
        {
            return displayStart;
        }

        for (std::size_t i = 0; i < length; ++i)
        {
            const float left = text->findCharacterPos(i).x;
            const float right = text->findCharacterPos(i + 1).x;
            if (x < (left + right) * 0.5f)
            {
                return displayStart + i;
            }
        }

        return std::min(displayStart + length, content.size());
    }

    void setCaretFromMouse(sf::Vector2f mouse, bool extendSelection)
    {
        caretIndex = indexFromMouseX(mouse.x);
        if (!extendSelection)
        {
            selectionAnchor = caretIndex;
        }
        resetCursorBlink();
        refreshText();
    }

    void handleKey(const sf::Event::KeyPressed& keyEvent)
    {
        if (keyEvent.control)
        {
            if (keyEvent.code == sf::Keyboard::Key::A)
            {
                selectionAnchor = 0;
                caretIndex = content.size();
            }
            else if (keyEvent.code == sf::Keyboard::Key::C && hasSelection())
            {
                const auto [first, last] = selectionRange();
                sf::Clipboard::setString(content.substr(first, last - first));
            }
            else if (keyEvent.code == sf::Keyboard::Key::X && hasSelection())
            {
                const auto [first, last] = selectionRange();
                sf::Clipboard::setString(content.substr(first, last - first));
                eraseSelection();
            }
            else if (keyEvent.code == sf::Keyboard::Key::V)
            {
                replaceSelection(sf::Clipboard::getString().toAnsiString());
            }
            resetCursorBlink();
            refreshText();
            return;
        }

        if (keyEvent.code == sf::Keyboard::Key::Left)
        {
            if (!keyEvent.shift && hasSelection())
            {
                caretIndex = selectionRange().first;
            }
            else if (caretIndex > 0)
            {
                --caretIndex;
            }
            if (!keyEvent.shift)
            {
                clearSelection();
            }
        }
        else if (keyEvent.code == sf::Keyboard::Key::Right)
        {
            if (!keyEvent.shift && hasSelection())
            {
                caretIndex = selectionRange().second;
            }
            else if (caretIndex < content.size())
            {
                ++caretIndex;
            }
            if (!keyEvent.shift)
            {
                clearSelection();
            }
        }
        else if (keyEvent.code == sf::Keyboard::Key::Home)
        {
            caretIndex = 0;
            if (!keyEvent.shift)
            {
                clearSelection();
            }
        }
        else if (keyEvent.code == sf::Keyboard::Key::End)
        {
            caretIndex = content.size();
            if (!keyEvent.shift)
            {
                clearSelection();
            }
        }
        else if (keyEvent.code == sf::Keyboard::Key::Backspace)
        {
            errored = false;
            if (hasSelection())
            {
                eraseSelection();
            }
            else if (caretIndex > 0)
            {
                content.erase(caretIndex - 1, 1);
                --caretIndex;
                clearSelection();
            }
        }
        else if (keyEvent.code == sf::Keyboard::Key::Delete)
        {
            if (hasSelection())
            {
                eraseSelection();
            }
            else if (caretIndex < content.size())
            {
                content.erase(caretIndex, 1);
                clearSelection();
            }
        }

        resetCursorBlink();
        refreshText();
    }

    void drawSelection(sf::RenderWindow& window) const
    {
        if (!active || !hasSelection() || !text)
        {
            return;
        }

        const auto [selectionFirst, selectionLast] = selectionRange();
        const std::size_t visibleFirst = std::max(selectionFirst, displayStart);
        const std::size_t visibleLast = std::min(selectionLast, displayStart + visibleLength());
        if (visibleFirst >= visibleLast)
        {
            return;
        }

        const float x1 = characterX(visibleFirst);
        const float x2 = characterX(visibleLast);
        sf::RectangleShape selection({std::max(1.0f, x2 - x1), style.selectionHeight});
        selection.setPosition({x1, centerY() - style.selectionHeight * 0.5f});
        selection.setFillColor(style.selectionColor);
        window.draw(selection);
    }
};
