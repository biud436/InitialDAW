#include "ToolStrip.h"

#include "Theme.h"

namespace daw
{

namespace
{

constexpr float iconBox = 16.0f;
constexpr int iconOnlyWidth = 34;
constexpr int groupGap = 14;
constexpr int itemGap = 4;

/**
 * 16 x 16 칸의 아이콘을 그립니다.
 *
 * 선과 채우기는 ink 색을 사용합니다.
 */
void drawIcon (juce::Graphics& g, ToolStrip::Icon icon, juce::Rectangle<float> box, juce::Colour ink)
{
    using Icon = ToolStrip::Icon;
    const float x = box.getX(), y = box.getY(), u = box.getWidth() / 16.0f;
    auto at = [x, y, u] (float px, float py) { return juce::Point<float> (x + px * u, y + py * u); };
    const juce::PathStrokeType stroke (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path line, fill;
    auto arrowHead = [&fill, &at] (float tipX, float tipY, float dx, float dy)
    {
        // (dx, dy) 쪽을 가리키는 세모를 그립니다.
        const float size = 3.2f;
        fill.addTriangle (at (tipX, tipY), at (tipX - dx * size - dy * size * 0.8f, tipY - dy * size + dx * size * 0.8f),
                          at (tipX - dx * size + dy * size * 0.8f, tipY - dy * size - dx * size * 0.8f));
    };
    switch (icon)
    {
        case Icon::newSong:   // 종이와 더하기 기호를 그립니다.
            line.addRoundedRectangle (x + 3 * u, y + 1.5f * u, 10 * u, 13 * u, 1.5f);
            line.startNewSubPath (at (8, 5.5f));  line.lineTo (at (8, 10.5f));
            line.startNewSubPath (at (5.5f, 8));  line.lineTo (at (10.5f, 8));
            break;
        case Icon::open:   // 폴더를 그립니다.
            line.startNewSubPath (at (1.5f, 13));
            line.lineTo (at (1.5f, 3.5f));  line.lineTo (at (6, 3.5f));  line.lineTo (at (7.5f, 5.5f));
            line.lineTo (at (14.5f, 5.5f));  line.lineTo (at (14.5f, 13));
            line.closeSubPath();
            break;
        case Icon::save:   // 받침으로 내려가는 화살표를 그립니다.
            line.startNewSubPath (at (8, 1.5f));  line.lineTo (at (8, 9));
            arrowHead (8, 10.5f, 0, 1);
            line.startNewSubPath (at (2, 10.5f));  line.lineTo (at (2, 14));  line.lineTo (at (14, 14));  line.lineTo (at (14, 10.5f));
            break;
        case Icon::exportAudio:   // 받침에서 올라가는 화살표를 그립니다.
            line.startNewSubPath (at (8, 10.5f));  line.lineTo (at (8, 3.5f));
            arrowHead (8, 1.5f, 0, -1);
            line.startNewSubPath (at (2, 10.5f));  line.lineTo (at (2, 14));  line.lineTo (at (14, 14));  line.lineTo (at (14, 10.5f));
            break;
        case Icon::undo:
        case Icon::redo:
        {
            // 돌아가는 화살표를 그립니다. 다시 실행은 좌우를 뒤집습니다.
            const bool redo = icon == Icon::redo;
            auto m = [redo] (float px) { return redo ? 16.0f - px : px; };
            line.startNewSubPath (at (m (4), 6));
            line.lineTo (at (m (9.5f), 6));
            line.cubicTo (at (m (15), 6), at (m (15), 13), at (m (9.5f), 13));
            line.lineTo (at (m (5), 13));
            arrowHead (m (1.5f), 6, redo ? 1.0f : -1.0f, 0);
            break;
        }
        case Icon::addTrack:   // 트랙의 줄 셋과 더하기 기호를 그립니다.
            line.startNewSubPath (at (1.5f, 3.5f));  line.lineTo (at (14.5f, 3.5f));
            line.startNewSubPath (at (1.5f, 8));  line.lineTo (at (8, 8));
            line.startNewSubPath (at (1.5f, 12.5f));  line.lineTo (at (8, 12.5f));
            line.startNewSubPath (at (12, 7.5f));  line.lineTo (at (12, 13.5f));
            line.startNewSubPath (at (9, 10.5f));  line.lineTo (at (15, 10.5f));
            break;
        case Icon::importAudio:   // 파형을 그립니다.
        {
            const float heights[] = { 2.0f, 5.0f, 3.0f, 6.5f, 4.0f, 2.5f, 1.0f };
            for (int i = 0; i < 7; ++i)
            {
                const float px = 2.0f + (float) i * 2.0f;
                line.startNewSubPath (at (px, 8 - heights[i]));
                line.lineTo (at (px, 8 + heights[i]));
            }
            break;
        }
        case Icon::marker:   // 깃발을 그립니다.
            line.startNewSubPath (at (4, 1.5f));  line.lineTo (at (4, 14.5f));
            fill.addTriangle (at (4, 2), at (13.5f, 5), at (4, 8.5f));
            break;
        case Icon::mixer:   // 페이더 셋을 그립니다.
            for (int i = 0; i < 3; ++i)
            {
                const float px = 3.5f + (float) i * 4.5f;
                const float knob = i == 0 ? 10.0f : i == 1 ? 5.0f : 8.0f;
                line.startNewSubPath (at (px, 2));  line.lineTo (at (px, 14));
                fill.addRoundedRectangle (x + (px - 1.6f) * u, y + (knob - 1.2f) * u, 3.2f * u, 2.4f * u, 1.0f);
            }
            break;
        case Icon::score:   // 이은 8분음표 둘을 그립니다.
            fill.addEllipse (x + 1.5f * u, y + 10.5f * u, 4.5f * u, 3.5f * u);
            fill.addEllipse (x + 9 * u, y + 9 * u, 4.5f * u, 3.5f * u);
            line.startNewSubPath (at (5.6f, 12));  line.lineTo (at (5.6f, 3.5f));  line.lineTo (at (13.1f, 2));  line.lineTo (at (13.1f, 10.5f));
            line.startNewSubPath (at (5.6f, 5.5f));  line.lineTo (at (13.1f, 4));
            break;
        case Icon::instrument:   // 건반을 그립니다.
            line.addRoundedRectangle (x + 1.5f * u, y + 3 * u, 13 * u, 10 * u, 1.5f);
            line.startNewSubPath (at (5.8f, 9));  line.lineTo (at (5.8f, 13));
            line.startNewSubPath (at (10.2f, 9));  line.lineTo (at (10.2f, 13));
            fill.addRectangle (x + 4.6f * u, y + 3 * u, 2.4f * u, 5.5f * u);
            fill.addRectangle (x + 9 * u, y + 3 * u, 2.4f * u, 5.5f * u);
            break;
        case Icon::quantize:   // 격자의 줄 넷과 그 줄에 맞춘 음표 둘을 그립니다.
            for (int i = 0; i < 4; ++i)
            {
                const float px = 2.0f + (float) i * 4.0f;
                line.startNewSubPath (at (px, 2));  line.lineTo (at (px, 14));
            }
            fill.addRectangle (x + 2 * u, y + 4.5f * u, 4 * u, 2.6f * u);
            fill.addRectangle (x + 10 * u, y + 9 * u, 4 * u, 2.6f * u);
            break;
        case Icon::stepInput:   // 한 칸씩 나아가는 음표 셋을 그립니다.
            fill.addRectangle (x + 1.5f * u, y + 10.5f * u, 4 * u, 2.8f * u);
            fill.addRectangle (x + 6 * u, y + 6.6f * u, 4 * u, 2.8f * u);
            fill.addRectangle (x + 10.5f * u, y + 2.7f * u, 4 * u, 2.8f * u);
            break;
        case Icon::monitor:   // 헤드폰을 그립니다.
            line.startNewSubPath (at (2.5f, 11));
            line.cubicTo (at (2.5f, 0.5f), at (13.5f, 0.5f), at (13.5f, 11));
            fill.addRoundedRectangle (x + 1.5f * u, y + 9 * u, 3.4f * u, 5.5f * u, 1.2f);
            fill.addRoundedRectangle (x + 11.1f * u, y + 9 * u, 3.4f * u, 5.5f * u, 1.2f);
            break;
    }
    g.setColour (ink);
    g.strokePath (line, stroke);
    g.fillPath (fill);
}

} // namespace

class ToolStrip::Item final : public juce::Button
{
public:
    Item (juce::ApplicationCommandManager& commands, juce::CommandID command, Icon icon, const juce::String& label, int group)
        : juce::Button (label), commands_ (commands), command_ (command), icon_ (icon), group_ (group)
    {
        setWantsKeyboardFocus (false);   // 눌러도 키보드 포커스를 가져가지 않습니다.
        onClick = [this] { commands_.invokeDirectly (command_, true); };
    }

    int group() const noexcept { return group_; }
    int fullWidth() const { return 10 + (int) iconBox + 6 + juce::roundToInt (uiFont (12.5f).getStringWidthFloat (getName())) + 10; }
    void setShowsLabel (bool shows) { showsLabel_ = shows; }

    void refresh()
    {
        juce::ApplicationCommandInfo info (command_);
        const bool known = commands_.getTargetForCommand (command_, info) != nullptr;
        setEnabled (known && (info.flags & juce::ApplicationCommandInfo::isDisabled) == 0);
        const bool on = known && (info.flags & juce::ApplicationCommandInfo::isTicked) != 0;
        auto tip = getName();
        if (info.description.isNotEmpty())
            tip << ": " << info.description;
        if (! info.defaultKeypresses.isEmpty())
            tip << " (" << info.defaultKeypresses.getReference (0).getTextDescriptionWithIcons() << ")";
        setTooltip (tip);
        if (on != on_)
        {
            on_ = on;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f, 4.0f);
        auto fill = on_ ? colours::accent : colours::panelRaised;
        if (! isEnabled())
            fill = colours::panel;
        else if (down)
            fill = fill.brighter (0.2f);
        else if (highlighted)
            fill = fill.brighter (0.1f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (colours::outline);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        const auto ink = ! isEnabled() ? colours::textFaint : on_ ? juce::Colours::black : colours::text;
        auto inner = r;
        juce::Rectangle<float> box;
        if (showsLabel_)
        {
            inner.removeFromLeft (10.0f);
            box = inner.removeFromLeft (iconBox).withSizeKeepingCentre (iconBox, iconBox);
            inner.removeFromLeft (6.0f);
        }
        else
            box = inner.withSizeKeepingCentre (iconBox, iconBox);
        drawIcon (g, icon_, box, ink);
        if (showsLabel_)
        {
            g.setColour (ink);
            g.setFont (uiFont (12.5f));
            g.drawText (getName(), inner, juce::Justification::centredLeft, false);
        }
    }

private:
    juce::ApplicationCommandManager& commands_;
    juce::CommandID command_;
    Icon icon_;
    int group_;
    bool on_ = false;
    bool showsLabel_ = true;
};

ToolStrip::ToolStrip (juce::ApplicationCommandManager& commands) : commands_ (commands)
{
    commands_.addListener (this);
}

ToolStrip::~ToolStrip()
{
    commands_.removeListener (this);
}

void ToolStrip::add (juce::CommandID command, Icon icon, const juce::String& label, int group)
{
    auto item = std::make_unique<Item> (commands_, command, icon, label, group);
    addAndMakeVisible (*item);
    item->refresh();
    items_.push_back (std::move (item));
    resized();
}

void ToolStrip::refresh()
{
    for (auto& item : items_)
        item->refresh();
}

void ToolStrip::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRect (getLocalBounds());
    g.setColour (colours::outline);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

void ToolStrip::resized()
{
    // 이름까지 다 들어가지 않으면 아이콘만 놓습니다.
    auto widthWith = [this] (bool labels)
    {
        int total = 0;
        for (size_t i = 0; i < items_.size(); ++i)
        {
            if (i > 0)
                total += items_[i]->group() != items_[i - 1]->group() ? groupGap : itemGap;
            total += labels ? items_[i]->fullWidth() : iconOnlyWidth;
        }
        return total;
    };
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromBottom (1);
    const bool labels = widthWith (true) <= r.getWidth();
    for (size_t i = 0; i < items_.size(); ++i)
    {
        if (i > 0)
            r.removeFromLeft (items_[i]->group() != items_[i - 1]->group() ? groupGap : itemGap);
        items_[i]->setShowsLabel (labels);
        items_[i]->setBounds (r.removeFromLeft (labels ? items_[i]->fullWidth() : iconOnlyWidth));
    }
}

} // namespace daw
