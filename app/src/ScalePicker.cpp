#include "ScalePicker.h"

#include "Theme.h"

#include <algorithm>
#include <bit>

namespace daw
{

namespace
{

juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

constexpr int panelWidth = 1180;
constexpr int pad = 18;
constexpr int titleHeight = 24;
constexpr int chipHeight = 36;
constexpr int sectionGap = 14;
constexpr int headerHeight = 26;
constexpr int groupGap = 12;
constexpr int columnGap = 14;
constexpr int columnCount = 5;
constexpr int bottomHeight = 78;
constexpr int optionHeight = 30;

const std::pair<mr::ScaleDirection, const char*> directions[] { { mr::ScaleDirection::up, "오르기" },
                                                                { mr::ScaleDirection::down, "내리기" },
                                                                { mr::ScaleDirection::upDown, "오르고 내리기" } };

std::vector<const mr::ScaleType*> scalesIn (const std::string& group)
{
    std::vector<const mr::ScaleType*> out;
    for (const auto& s : mr::scaleTypes())
        if (s.group == group)
            out.push_back (&s);
    return out;
}

int groupHeight (const std::string& group, int rowHeight) { return headerHeight + (int) scalesIn (group).size() * rowHeight; }

int columnHeight (const std::vector<std::string>& groups, int rowHeight)
{
    int h = 0;
    for (size_t i = 0; i < groups.size(); ++i)
        h += groupHeight (groups[i], rowHeight) + (i > 0 ? groupGap : 0);
    return h;
}

// 묶음을 차례를 지켜 열에 나눈다: 가장 높은 열이 가장 낮게 (같으면 열이 많은 쪽)
std::vector<std::vector<std::string>> splitColumns (const std::vector<std::string>& groups, int columns, int rowHeight)
{
    const int n = (int) groups.size();
    std::vector<std::vector<std::string>> best;
    int bestHeight = 1 << 30;
    for (unsigned cuts = 0; cuts < (1u << std::max (0, n - 1)); ++cuts)
    {
        if (std::popcount (cuts) > columns - 1)
            continue;
        std::vector<std::vector<std::string>> split (1);
        for (int g = 0; g < n; ++g)
        {
            if (g > 0 && (cuts & (1u << (g - 1))) != 0)
                split.emplace_back();
            split.back().push_back (groups[(size_t) g]);
        }
        int height = 0;
        for (const auto& c : split)
            height = std::max (height, columnHeight (c, rowHeight));
        if (height < bestHeight || (height == bestHeight && split.size() > best.size()))
        {
            bestHeight = height;
            best = std::move (split);
        }
    }
    return best;
}

juce::String noteName (int pitch) { return juce::String (mr::pitchClassName (pitch)) + juce::String (pitch / 12 - 1); }

} // namespace

ScalePicker::ScalePicker (Mode mode, int rootPitch, std::shared_ptr<HarmonyOptions> options, juce::String title, juce::String hint)
    : mode_ (mode), root_ (mode == Mode::snap ? ((rootPitch % 12) + 12) % 12 : std::clamp (rootPitch, 0, 127)),
      options_ (options != nullptr ? std::move (options) : std::make_shared<HarmonyOptions>()), title_ (std::move (title)), hint_ (std::move (hint))
{
    preview_ = mr::findScaleType (options_->scale) != nullptr ? options_->scale : std::string ("major");
    layoutColumns();
}

void ScalePicker::layoutColumns()
{
    std::vector<std::string> groups;
    for (const auto& g : mr::scaleGroups())
        if (! scalesIn (g).empty())
            groups.push_back (g);
    columns_.clear();
    for (auto& c : splitColumns (groups, columnCount, rowHeight_))
        columns_.push_back ({ std::move (c) });
    int tallest = 0;
    for (const auto& c : columns_)
        tallest = std::max (tallest, columnHeight (c.groups, rowHeight_));
    setSize (panelWidth, pad + titleHeight + 10 + chipHeight + sectionGap * 2 + tallest + sectionGap * 2 + bottomHeight + pad);
    resized();
}

void ScalePicker::fitHeight (int maxHeight)
{
    for (rowHeight_ = 36; rowHeight_ > 32; --rowHeight_)
    {
        layoutColumns();
        if (getHeight() <= maxHeight)
            return;
    }
    layoutColumns();
}

void ScalePicker::setSongKey (std::optional<mr::KeySignature> key)
{
    songKey_ = key;
    repaint();
}

bool ScalePicker::isSongKey (const mr::ScaleType& s) const
{
    return songKey_ && mr::tonicPitchClass (*songKey_) == rootClass() && s.id == (songKey_->minor ? "minor" : "major");
}

juce::Rectangle<int> ScalePicker::area (Part part, int value, const std::string& scaleId) const
{
    for (const auto& t : targets_)
        if (t.part == part && (part == Part::scale ? (t.scale != nullptr && t.scale->id == scaleId) : t.value == value))
            return t.bounds;
    return {};
}

void ScalePicker::preview (const std::string& scaleId)
{
    if (mr::findScaleType (scaleId) != nullptr && preview_ != scaleId)
    {
        preview_ = scaleId;
        repaint();
    }
}

void ScalePicker::resized()
{
    targets_.clear();
    headers_.clear();
    const int w = getWidth();
    int y = pad;
    titleArea_ = { pad, y, w - pad * 2, titleHeight };
    y += titleHeight + 10;

    // 근음 열둘 (넣기는 시작 옥타브까지)
    rootLabel_ = { pad, y, 46, chipHeight };
    int x = pad + 50;
    for (int pc = 0; pc < 12; ++pc)
    {
        targets_.push_back ({ Part::root, pc, nullptr, { x, y, 50, chipHeight } });
        x += 56;
    }
    if (mode_ == Mode::insert)
    {
        x += 26;
        octaveLabel_ = { x, y, 84, chipHeight };
        x += 88;
        targets_.push_back ({ Part::octaveDown, 0, nullptr, { x, y, 36, chipHeight } });
        x += 40;
        octaveValue_ = { x, y, 56, chipHeight };
        x += 60;
        targets_.push_back ({ Part::octaveUp, 0, nullptr, { x, y, 36, chipHeight } });
    }
    y += chipHeight + sectionGap * 2;

    // 묶음별 열
    const int columnWidth = (w - pad * 2 - columnGap * (columnCount - 1)) / columnCount;
    int tallest = 0;
    for (size_t c = 0; c < columns_.size(); ++c)
    {
        const int cx = pad + (int) c * (columnWidth + columnGap);
        int cy = y;
        for (size_t g = 0; g < columns_[c].groups.size(); ++g)
        {
            if (g > 0)
                cy += groupGap;
            const auto& group = columns_[c].groups[g];
            headers_.push_back ({ scaleGroupLabel (group), { cx, cy, columnWidth, headerHeight } });
            cy += headerHeight;
            for (const auto* s : scalesIn (group))
            {
                targets_.push_back ({ Part::scale, 0, s, { cx, cy, columnWidth, rowHeight_ } });
                cy += rowHeight_;
            }
        }
        tallest = std::max (tallest, cy - y);
    }
    y += tallest + sectionGap * 2;

    // 아래: 가리킨 음계의 건반과 넣기 설정
    const int optionsWidth = 40 + 3 * 6 + 70 + 70 + 116;
    const int optionsX = w - pad - optionsWidth;
    previewArea_ = { pad, y, (mode_ == Mode::insert ? optionsX - 24 : w - pad) - pad, bottomHeight };
    if (mode_ == Mode::insert)
    {
        directionLabel_ = { optionsX, y + 4, 40, optionHeight };
        int ox = optionsX + 46;
        const int widths[] { 70, 70, 116 };
        for (int i = 0; i < 3; ++i)
        {
            targets_.push_back ({ Part::direction, i, nullptr, { ox, y + 4, widths[i], optionHeight } });
            ox += widths[i] + 6;
        }
        const int y2 = y + 4 + optionHeight + 10;
        octavesLabel_ = { optionsX, y2, 40, optionHeight };
        // 방향 줄과 같은 너비를 셋으로 나눈다
        const int rowWidth = ox - 6 - (optionsX + 46);
        for (int n = 1; n <= 3; ++n)
        {
            const int left = optionsX + 46 + (rowWidth + 6) * (n - 1) / 3;
            const int right = optionsX + 46 + (rowWidth + 6) * n / 3 - 6;
            targets_.push_back ({ Part::octaves, n, nullptr, { left, y2, right - left, optionHeight } });
        }
    }
}

int ScalePicker::targetAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < targets_.size(); ++i)
        if (targets_[i].bounds.contains (p))
            return (int) i;
    return -1;
}

void ScalePicker::mouseMove (const juce::MouseEvent& e)
{
    const int hit = targetAt (e.getPosition());
    setMouseCursor (hit >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (hit >= 0 && targets_[(size_t) hit].part == Part::scale)
        preview (targets_[(size_t) hit].scale->id);
    if (hit != hovered_)
    {
        hovered_ = hit;
        repaint();
    }
}

void ScalePicker::mouseExit (const juce::MouseEvent&)
{
    if (hovered_ >= 0)
    {
        hovered_ = -1;
        repaint();
    }
}

void ScalePicker::mouseDown (const juce::MouseEvent& e)
{
    pressed_ = targetAt (e.getPosition());
    repaint();
}

void ScalePicker::mouseUp (const juce::MouseEvent& e)
{
    const int hit = targetAt (e.getPosition());
    const int pressed = std::exchange (pressed_, -1);
    repaint();
    if (hit >= 0 && hit == pressed)
        activate (targets_[(size_t) hit]);
}

void ScalePicker::activate (const Target& t)
{
    switch (t.part)
    {
        case Part::root:
            root_ = mode_ == Mode::snap ? t.value : (root_ / 12) * 12 + t.value;
            if (root_ > 127)
                root_ -= 12;
            break;
        case Part::octaveDown:
            if (root_ >= 12)
                root_ -= 12;
            break;
        case Part::octaveUp:
            if (root_ + 12 <= 127)
                root_ += 12;
            break;
        case Part::direction:
            options_->direction = directions[t.value].first;
            break;
        case Part::octaves:
            options_->octaves = t.value;
            break;
        case Part::scale:
        {
            options_->scale = t.scale->id;
            preview_ = t.scale->id;
            const auto scale = *t.scale;
            const int root = root_;
            juce::Component::SafePointer<ScalePicker> safe (this);
            if (onChoose)
                onChoose (root, scale);
            if (safe != nullptr)
                if (auto* box = safe->findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();
            return;
        }
    }
    repaint();
}

void ScalePicker::paintChip (juce::Graphics& g, const Target& t, const juce::String& text, bool on, float fontHeight) const
{
    const int index = (int) (&t - targets_.data());
    const bool enabled = ! ((t.part == Part::octaveDown && root_ < 12) || (t.part == Part::octaveUp && root_ + 12 > 127));
    auto r = t.bounds.toFloat().reduced (0.5f);
    auto fill = on ? colours::accent : colours::panelRaised;
    if (enabled && index == pressed_)
        fill = fill.brighter (0.18f);
    else if (enabled && index == hovered_)
        fill = fill.brighter (0.09f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? colours::accent.brighter (0.25f) : index == hovered_ && enabled ? colours::barLine.brighter (0.3f) : colours::outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (on ? juce::Colours::black : enabled ? colours::text : colours::textFaint);
    g.setFont (uiFont (fontHeight, true));
    g.drawText (text, t.bounds, juce::Justification::centred);
}

void ScalePicker::paintScaleRow (juce::Graphics& g, const Target& t, int index) const
{
    const auto& s = *t.scale;
    const bool chosen = s.id == options_->scale;
    const bool hot = index == hovered_ || index == pressed_;
    auto r = t.bounds.reduced (0, 1);
    if (hot)
    {
        g.setColour (colours::selection.withAlpha (index == pressed_ ? 0.55f : 0.32f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }
    else if (chosen)
    {
        g.setColour (colours::panelRaised);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }
    if (chosen)
    {
        g.setColour (colours::accent);
        g.fillRoundedRectangle (r.withWidth (3).toFloat(), 1.5f);
    }
    auto text = r.withTrimmedLeft (12).withTrimmedRight (6);
    juce::String tag;
    if (isSongKey (s))
        tag = u8 ("곡의 조");
    const auto nameFont = uiFont (15.0f, chosen);
    const int top = r.getY() + std::max (0, (r.getHeight() - 33) / 2);
    auto nameLine = text.withHeight (19).withY (top);
    if (tag.isNotEmpty())
    {
        g.setFont (uiFont (11.5f, true));
        const int tw = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag)) + 10;
        auto tagArea = nameLine.removeFromRight (tw).withSizeKeepingCentre (tw, 16);
        g.setColour (colours::marker.withAlpha (0.18f));
        g.fillRoundedRectangle (tagArea.toFloat(), 3.0f);
        g.setColour (colours::marker);
        g.drawText (tag, tagArea, juce::Justification::centred);
        nameLine.removeFromRight (4);
    }
    // 다 들어가지 않으면 괄호 안의 다른 이름을 뺀다 (아래 건반 옆에 온전한 이름이 보인다)
    juce::String name (s.name);
    if (juce::GlyphArrangement::getStringWidth (nameFont, name) > (float) nameLine.getWidth() && name.contains (" ("))
        name = name.upToFirstOccurrenceOf (" (", false, false);
    g.setFont (nameFont);
    g.setColour (colours::text);
    g.drawFittedText (name, nameLine, juce::Justification::centredLeft, 1, 0.85f);

    juce::StringArray notes;
    for (const int i : s.intervals)
        notes.add (juce::String (mr::pitchClassName (root_ + i)));
    g.setFont (uiFont (13.0f));
    g.setColour (hot ? colours::text.withAlpha (0.85f) : colours::textDim);
    g.drawFittedText (notes.joinIntoString (" "), text.withHeight (15).withY (top + 18), juce::Justification::centredLeft, 1, 0.8f);
}

void ScalePicker::paintPreview (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto* s = mr::findScaleType (preview_);
    if (s == nullptr)
        return;
    bool in[12] {};
    for (const int i : s->intervals)
        in[(rootClass() + i) % 12] = true;

    // 한 옥타브 건반 (C 에서 B): 음계의 음은 파랑, 근음은 노랑
    const int whiteWidth = 30, height = area.getHeight() - 6, blackWidth = 19, blackHeight = height * 6 / 10;
    const int kx = area.getX(), ky = area.getY() + 3;
    const int whites[] { 0, 2, 4, 5, 7, 9, 11 };
    auto keyColour = [&] (int pc, bool black)
    {
        if (pc == rootClass())
            return black ? colours::playhead.darker (0.15f) : colours::playhead;
        if (in[pc])
            return black ? colours::accent.darker (0.25f) : colours::accent;
        return black ? colours::blackKey : colours::whiteKey;
    };
    for (int k = 0; k < 7; ++k)
    {
        const juce::Rectangle<int> key (kx + k * whiteWidth, ky, whiteWidth - 2, height);
        g.setColour (keyColour (whites[k], false));
        g.fillRoundedRectangle (key.toFloat(), 3.0f);
        if (in[whites[k]])
        {
            g.setColour (juce::Colours::black);
            g.setFont (uiFont (11.5f, true));
            g.drawText (juce::String (mr::pitchClassName (whites[k])), key.withTrimmedTop (height - 18), juce::Justification::centred);
        }
    }
    const std::pair<int, int> blacks[] { { 1, 0 }, { 3, 1 }, { 6, 3 }, { 8, 4 }, { 10, 5 } };
    for (const auto& [pc, left] : blacks)
    {
        const juce::Rectangle<int> key (kx + (left + 1) * whiteWidth - 1 - blackWidth / 2, ky, blackWidth, blackHeight);
        g.setColour (colours::panel);
        g.fillRoundedRectangle (key.expanded (1).toFloat(), 3.0f);
        g.setColour (keyColour (pc, true));
        g.fillRoundedRectangle (key.toFloat(), 3.0f);
        if (in[pc])
        {
            g.setColour (juce::Colours::black);
            g.setFont (uiFont (9.5f, true));
            g.drawText (juce::String (mr::pitchClassName (pc)), key.withTrimmedTop (blackHeight - 15), juce::Justification::centred);
        }
    }

    auto text = area.withTrimmedLeft (7 * whiteWidth + 18);
    const auto root = juce::String (mr::pitchClassName (root_));
    g.setColour (colours::text);
    g.setFont (uiFont (17.0f, true));
    g.drawFittedText (root + " " + juce::String (s->name), text.removeFromTop (26), juce::Justification::centredLeft, 1, 0.8f);
    juce::StringArray notes, steps;
    for (size_t i = 0; i < s->intervals.size(); ++i)
    {
        notes.add (juce::String (mr::pitchClassName (root_ + s->intervals[i])));
        const int next = i + 1 < s->intervals.size() ? s->intervals[i + 1] : 12;
        steps.add (juce::String (next - s->intervals[i]));
    }
    g.setFont (uiFont (15.0f));
    g.drawFittedText (notes.joinIntoString ("  "), text.removeFromTop (24), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (colours::textDim);
    g.setFont (uiFont (13.0f));
    juce::String detail = u8 ("반음 간격 ") + steps.joinIntoString (" ") + u8 (", 음 ") + juce::String ((int) s->intervals.size()) + u8 ("개");
    if (mode_ == Mode::insert)
        detail << u8 (", ") << noteName (root_) << u8 (" 부터");
    g.drawFittedText (detail, text.removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
}

void ScalePicker::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    g.setColour (colours::text);
    g.setFont (uiFont (18.0f, true));
    g.drawText (title_, titleArea_, juce::Justification::centredLeft);
    if (hint_.isNotEmpty())
    {
        g.setColour (colours::textDim);
        g.setFont (uiFont (13.5f));
        g.drawText (hint_, titleArea_, juce::Justification::centredRight);
    }

    g.setColour (colours::textDim);
    g.setFont (uiFont (14.0f, true));
    g.drawText (u8 ("근음"), rootLabel_, juce::Justification::centredLeft);
    if (mode_ == Mode::insert)
    {
        g.drawText (u8 ("시작 옥타브"), octaveLabel_, juce::Justification::centredLeft);
        g.setColour (colours::text);
        g.setFont (uiFont (16.0f, true));
        g.drawText (noteName (root_), octaveValue_, juce::Justification::centred);
    }

    const int lineTop = rootLabel_.getBottom() + sectionGap;
    const int lineBottom = previewArea_.getY() - sectionGap;
    g.setColour (colours::outline);
    g.fillRect (pad, lineTop, getWidth() - pad * 2, 1);
    g.fillRect (pad, lineBottom, getWidth() - pad * 2, 1);

    for (const auto& [text, bounds] : headers_)
    {
        g.setColour (colours::accent.withAlpha (0.9f));
        g.setFont (uiFont (13.0f, true));
        g.drawText (text, bounds.withTrimmedBottom (6).withTrimmedLeft (2), juce::Justification::centredLeft);
        g.setColour (colours::outline);
        g.fillRect (bounds.getX(), bounds.getBottom() - 4, bounds.getWidth(), 1);
    }

    for (size_t i = 0; i < targets_.size(); ++i)
    {
        const auto& t = targets_[i];
        switch (t.part)
        {
            case Part::root:
            {
                paintChip (g, t, juce::String (mr::pitchClassName (t.value)), t.value == rootClass(), 16.0f);
                if (songKey_ && mr::tonicPitchClass (*songKey_) == t.value)
                {
                    // 곡의 조의 으뜸음
                    g.setColour (t.value == rootClass() ? juce::Colours::black : colours::marker);
                    g.fillEllipse ((float) t.bounds.getCentreX() - 2.5f, (float) t.bounds.getBottom() - 8.0f, 5.0f, 5.0f);
                }
                break;
            }
            case Part::octaveDown: paintChip (g, t, "-", false, 18.0f); break;
            case Part::octaveUp: paintChip (g, t, "+", false, 18.0f); break;
            case Part::direction: paintChip (g, t, u8 (directions[t.value].second), options_->direction == directions[t.value].first, 14.0f); break;
            case Part::octaves: paintChip (g, t, juce::String (t.value) + u8 (" 옥타브"), options_->octaves == t.value, 14.0f); break;
            case Part::scale: paintScaleRow (g, t, (int) i); break;
        }
    }

    if (mode_ == Mode::insert)
    {
        g.setColour (colours::textDim);
        g.setFont (uiFont (14.0f, true));
        g.drawText (u8 ("방향"), directionLabel_, juce::Justification::centredLeft);
        g.drawText (u8 ("범위"), octavesLabel_, juce::Justification::centredLeft);
    }
    paintPreview (g, previewArea_);
}

} // namespace daw
