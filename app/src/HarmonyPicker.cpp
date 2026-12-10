#include "HarmonyPicker.h"

#include "Theme.h"

#include <algorithm>
#include <bit>

namespace daw
{

namespace
{

juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

constexpr int pad = 18;
constexpr int titleHeight = 26;
constexpr int chipHeight = 36;
constexpr int sectionGap = 14;
constexpr int headerHeight = 26;
constexpr int groupGap = 12;
constexpr int columnGap = 14;
constexpr int bottomHeight = 78;
constexpr int optionHeight = 30;
constexpr int optionLabelWidth = 70;
constexpr int minRowHeight = 32;

const std::pair<mr::ScaleDirection, const char*> directions[] { { mr::ScaleDirection::up, "오르기" },
                                                                { mr::ScaleDirection::down, "내리기" },
                                                                { mr::ScaleDirection::upDown, "오르고 내리기" } };
const char* inversions[] { "기본형", "첫째", "둘째", "셋째" };
const char* inversionNames[] { "기본형", "첫째 자리바꿈", "둘째 자리바꿈", "셋째 자리바꿈" };

/**
 * 화음 길이의 이름
 *
 * HarmonyOptions::ChordLength의 순서를 따릅니다.
 */
const char* lengths[] { "격자 한 칸", "한 박", "두 박", "한 마디" };

juce::String noteName (int pitch) { return juce::String (mr::pitchClassName (pitch)) + juce::String (pitch / 12 - 1); }

/**
 * 한 줄의 건반을 그립니다.
 *
 * firstC부터 octaves 옥타브를 그립니다.
 * on에 든 음은 파란색으로 칠하고 켜진 건반에는 음이름을 적습니다.
 * 근음의 음이름은 노란색입니다.
 */
void drawKeyboard (juce::Graphics& g, juce::Point<int> topLeft, int height, int whiteWidth, int firstC, int octaves,
                   const std::vector<int>& on, int rootClass)
{
    auto lit = [&] (int p) { return std::find (on.begin(), on.end(), p) != on.end(); };
    auto colour = [&] (int p, bool black)
    {
        if (lit (p) && ((p % 12) + 12) % 12 == rootClass)
            return black ? colours::playhead.darker (0.15f) : colours::playhead;
        if (lit (p))
            return black ? colours::accent.darker (0.25f) : colours::accent;
        return black ? colours::blackKey : colours::whiteKey;
    };
    const int whites[] { 0, 2, 4, 5, 7, 9, 11 };
    const std::pair<int, int> blacks[] { { 1, 0 }, { 3, 1 }, { 6, 3 }, { 8, 4 }, { 10, 5 } };
    const int blackWidth = std::max (8, whiteWidth * 5 / 8), blackHeight = height * 6 / 10;
    const float whiteFont = std::min (11.5f, (float) whiteWidth * 0.48f);
    for (int o = 0; o < octaves; ++o)
        for (int k = 0; k < 7; ++k)
        {
            const int p = firstC + o * 12 + whites[k];
            const juce::Rectangle<int> key (topLeft.x + (o * 7 + k) * whiteWidth, topLeft.y, whiteWidth - 2, height);
            g.setColour (colour (p, false));
            g.fillRoundedRectangle (key.toFloat(), 3.0f);
            if (lit (p))
            {
                g.setColour (juce::Colours::black);
                g.setFont (uiFont (whiteFont, true));
                g.drawText (juce::String (mr::pitchClassName (p)), key.withTrimmedTop (height - 18), juce::Justification::centred);
            }
        }
    for (int o = 0; o < octaves; ++o)
        for (const auto& [pc, left] : blacks)
        {
            const int p = firstC + o * 12 + pc;
            const juce::Rectangle<int> key (topLeft.x + (o * 7 + left + 1) * whiteWidth - 1 - blackWidth / 2, topLeft.y, blackWidth, blackHeight);
            g.setColour (colours::panel);
            g.fillRoundedRectangle (key.expanded (1).toFloat(), 3.0f);
            g.setColour (colour (p, true));
            g.fillRoundedRectangle (key.toFloat(), 3.0f);
            if (lit (p) && blackWidth >= 14)
            {
                g.setColour (juce::Colours::black);
                g.setFont (uiFont (9.5f, true));
                g.drawText (juce::String (mr::pitchClassName (p)), key.withTrimmedTop (blackHeight - 15), juce::Justification::centred);
            }
        }
}

} // namespace

HarmonyPicker::HarmonyPicker (Mode mode, int rootPitch, std::shared_ptr<HarmonyOptions> options, juce::String title, juce::String hint)
    : mode_ (mode), root_ (mode == Mode::snapScale ? ((rootPitch % 12) + 12) % 12 : std::clamp (rootPitch, 0, 127)),
      options_ (options != nullptr ? std::move (options) : std::make_shared<HarmonyOptions>()), title_ (std::move (title)), hint_ (std::move (hint))
{
    if (chords())
    {
        for (const auto& g : mr::chordGroups())
            for (const auto& c : mr::chordTypes())
                if (c.group == g)
                    items_.push_back ({ c.id, g, nullptr, &c });
        columnCount_ = 6;
        panelWidth_ = 1300;
        rowHeight_ = 34;
        preview_ = mr::findChordType (options_->chord) != nullptr ? options_->chord : std::string ("maj");
    }
    else
    {
        for (const auto& g : mr::scaleGroups())
            for (const auto& s : mr::scaleTypes())
                if (s.group == g)
                    items_.push_back ({ s.id, g, &s, nullptr });
        preview_ = mr::findScaleType (options_->scale) != nullptr ? options_->scale : std::string ("major");
    }
    for (const auto& item : items_)
        if (groups_.empty() || groups_.back() != item.group)
            groups_.push_back (item.group);
    layoutColumns();
}

void HarmonyPicker::setSongKey (std::optional<mr::KeySignature> key)
{
    songKey_ = key;
    repaint();
}

const HarmonyPicker::Item* HarmonyPicker::findItem (const std::string& id) const
{
    for (const auto& item : items_)
        if (item.id == id)
            return &item;
    return nullptr;
}

bool HarmonyPicker::isSongKey (const Item& item) const
{
    return item.scale != nullptr && songKey_ && mr::tonicPitchClass (*songKey_) == rootClass()
           && item.id == (songKey_->minor ? "minor" : "major");
}

std::vector<int> HarmonyPicker::itemPitches (const Item& item) const
{
    if (item.chord != nullptr)
        return mr::chordPitches (root_, *item.chord, options_->inversion);
    std::vector<int> pitches;
    for (const int i : item.scale->intervals)
        pitches.push_back (rootClass() + i);
    return pitches;
}

juce::String HarmonyPicker::itemTitle (const Item& item) const
{
    if (item.chord != nullptr)
        return juce::String::fromUTF8 (mr::chordSymbol (root_, *item.chord).c_str());
    return juce::String (item.scale->name);
}

juce::String HarmonyPicker::itemLongName (const Item& item) const
{
    if (item.chord != nullptr)
        return itemTitle (item) + ", " + chordLabel (item.id);
    return juce::String (mr::pitchClassName (root_)) + " " + juce::String (item.scale->name);
}

int HarmonyPicker::groupHeight (const std::string& group) const
{
    const auto n = std::count_if (items_.begin(), items_.end(), [&] (const Item& i) { return i.group == group; });
    return headerHeight + (int) n * rowHeight_;
}

int HarmonyPicker::columnHeight (const std::vector<std::string>& groups) const
{
    int h = 0;
    for (size_t i = 0; i < groups.size(); ++i)
        h += groupHeight (groups[i]) + (i > 0 ? groupGap : 0);
    return h;
}

void HarmonyPicker::layoutColumns()
{
    // 묶음의 순서를 유지하며 열에 나눕니다. 가장 높은 열의 높이가 가장 낮은 배치를 고르고 같으면 열이 많은 배치를 고릅니다.
    const int n = (int) groups_.size();
    int bestHeight = 1 << 30;
    columns_.clear();
    for (unsigned cuts = 0; cuts < (1u << std::max (0, n - 1)); ++cuts)
    {
        if (std::popcount (cuts) > columnCount_ - 1)
            continue;
        std::vector<std::vector<std::string>> split (1);
        for (int g = 0; g < n; ++g)
        {
            if (g > 0 && (cuts & (1u << (g - 1))) != 0)
                split.emplace_back();
            split.back().push_back (groups_[(size_t) g]);
        }
        int height = 0;
        for (const auto& c : split)
            height = std::max (height, columnHeight (c));
        if (height < bestHeight || (height == bestHeight && split.size() > columns_.size()))
        {
            bestHeight = height;
            columns_ = std::move (split);
        }
    }
    setSize (panelWidth_, pad + titleHeight + 10 + chipHeight + sectionGap * 2 + bestHeight + sectionGap * 2 + bottomHeight + pad);
    resized();
}

void HarmonyPicker::fitHeight (int maxHeight)
{
    while (getHeight() > maxHeight && rowHeight_ > minRowHeight)
    {
        --rowHeight_;
        layoutColumns();
    }
}

juce::Rectangle<int> HarmonyPicker::area (Part part, int value, const std::string& id) const
{
    for (const auto& t : targets_)
        if (t.part == part && (part == Part::item ? (t.item != nullptr && t.item->id == id) : t.value == value))
            return t.bounds;
    return {};
}

juce::Rectangle<int> HarmonyPicker::dragArea() const
{
    return titleArea_.withRight (area (Part::close).getX() - 8);
}

void HarmonyPicker::preview (const std::string& id)
{
    if (findItem (id) != nullptr && preview_ != id)
    {
        preview_ = id;
        repaint();
    }
}

void HarmonyPicker::resized()
{
    targets_.clear();
    headers_.clear();
    const int w = getWidth();
    int y = pad;
    titleArea_ = { pad, y, w - pad * 2, titleHeight };
    targets_.push_back ({ Part::close, 0, nullptr, { w - pad - 32, y - 2, 32, titleHeight + 4 }, juce::String::charToString (0x00d7) });
    y += titleHeight + 10;

    // 근음 12개를 놓습니다. 삽입 패널에는 시작 옥타브도 놓습니다.
    rootLabel_ = { pad, y, 46, chipHeight };
    int x = pad + 50;
    for (int pc = 0; pc < 12; ++pc)
    {
        targets_.push_back ({ Part::root, pc, nullptr, { x, y, 50, chipHeight }, juce::String (mr::pitchClassName (pc)) });
        x += 56;
    }
    if (inserts())
    {
        x += 26;
        octaveLabel_ = { x, y, 84, chipHeight };
        x += 88;
        targets_.push_back ({ Part::octaveDown, 0, nullptr, { x, y, 36, chipHeight }, "-" });
        x += 40;
        octaveValue_ = { x, y, 56, chipHeight };
        x += 60;
        targets_.push_back ({ Part::octaveUp, 0, nullptr, { x, y, 36, chipHeight }, "+" });
    }
    y += chipHeight + sectionGap * 2;

    // 묶음별 열을 놓습니다.
    const int columnWidth = (w - pad * 2 - columnGap * (columnCount_ - 1)) / columnCount_;
    int tallest = 0;
    for (size_t c = 0; c < columns_.size(); ++c)
    {
        const int cx = pad + (int) c * (columnWidth + columnGap);
        int cy = y;
        for (size_t g = 0; g < columns_[c].size(); ++g)
        {
            if (g > 0)
                cy += groupGap;
            const auto& group = columns_[c][g];
            headers_.push_back ({ chords() ? chordGroupLabel (group) : scaleGroupLabel (group), { cx, cy, columnWidth, headerHeight } });
            cy += headerHeight;
            for (const auto& item : items_)
                if (item.group == group)
                {
                    targets_.push_back ({ Part::item, 0, &item, { cx, cy, columnWidth, rowHeight_ } });
                    cy += rowHeight_;
                }
        }
        tallest = std::max (tallest, cy - y);
    }
    y += tallest + sectionGap * 2;

    // 아래에는 가리킨 항목의 건반과 삽입 설정을 놓습니다. 칩은 줄마다 같은 너비로 나눕니다.
    const int rowWidth = chords() ? 400 : 320;
    const int optionsX = w - pad - optionLabelWidth - rowWidth;
    previewArea_ = { pad, y, (inserts() ? optionsX - 24 : w - pad) - pad, bottomHeight };
    if (inserts())
    {
        auto addRow = [&] (Part part, int top, std::vector<std::pair<int, juce::String>> chips)
        {
            const int n = (int) chips.size();
            for (int i = 0; i < n; ++i)
            {
                const int left = optionsX + optionLabelWidth + (rowWidth + 6) * i / n;
                const int right = optionsX + optionLabelWidth + (rowWidth + 6) * (i + 1) / n - 6;
                targets_.push_back ({ part, chips[(size_t) i].first, nullptr, { left, top, right - left, optionHeight }, chips[(size_t) i].second });
            }
        };
        option1Label_ = { optionsX, y + 4, optionLabelWidth, optionHeight };
        option2Label_ = { optionsX, y + 4 + optionHeight + 10, optionLabelWidth, optionHeight };
        if (chords())
        {
            addRow (Part::option1, option1Label_.getY(), { { 0, u8 (inversions[0]) }, { 1, u8 (inversions[1]) }, { 2, u8 (inversions[2]) }, { 3, u8 (inversions[3]) } });
            addRow (Part::option2, option2Label_.getY(), { { 0, u8 (lengths[0]) }, { 1, u8 (lengths[1]) }, { 2, u8 (lengths[2]) }, { 3, u8 (lengths[3]) } });
        }
        else
        {
            addRow (Part::option1, option1Label_.getY(), { { 0, u8 (directions[0].second) }, { 1, u8 (directions[1].second) }, { 2, u8 (directions[2].second) } });
            addRow (Part::option2, option2Label_.getY(), { { 1, u8 ("1 옥타브") }, { 2, u8 ("2 옥타브") }, { 3, u8 ("3 옥타브") } });
        }
    }
}

int HarmonyPicker::targetAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < targets_.size(); ++i)
        if (targets_[i].bounds.contains (p))
            return (int) i;
    return -1;
}

void HarmonyPicker::mouseMove (const juce::MouseEvent& e)
{
    const int hit = targetAt (e.getPosition());
    setMouseCursor (hit >= 0 ? juce::MouseCursor::PointingHandCursor
                    : dragArea().contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    if (hit >= 0 && targets_[(size_t) hit].part == Part::item)
        preview (targets_[(size_t) hit].item->id);
    if (hit != hovered_)
    {
        hovered_ = hit;
        repaint();
    }
}

void HarmonyPicker::mouseExit (const juce::MouseEvent&)
{
    if (hovered_ >= 0)
    {
        hovered_ = -1;
        repaint();
    }
}

void HarmonyPicker::mouseDown (const juce::MouseEvent& e)
{
    pressed_ = targetAt (e.getPosition());
    dragging_ = nullptr;
    if (pressed_ < 0)
        if (auto* window = findParentComponentOfClass<PickerWindow>())
        {
            // 빈 곳을 드래그하면 창이 이동합니다.
            dragging_ = window;
            dragger_.startDraggingComponent (window, e.getEventRelativeTo (window));
        }
    repaint();
}

void HarmonyPicker::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging_ != nullptr)
        dragger_.dragComponent (dragging_, e.getEventRelativeTo (dragging_), nullptr);
}

void HarmonyPicker::mouseUp (const juce::MouseEvent& e)
{
    if (std::exchange (dragging_, nullptr) != nullptr)
        return;
    const int hit = targetAt (e.getPosition());
    const int pressed = std::exchange (pressed_, -1);
    repaint();
    if (hit >= 0 && hit == pressed)
        activate (targets_[(size_t) hit]);
}

bool HarmonyPicker::optionOn (const Target& t) const
{
    if (t.part == Part::option1)
        return chords() ? options_->inversion == t.value : options_->direction == directions[t.value].first;
    if (t.part == Part::option2)
        return chords() ? (int) options_->chordLength == t.value : options_->octaves == t.value;
    return false;
}

void HarmonyPicker::activate (const Target& t)
{
    switch (t.part)
    {
        case Part::root:
            root_ = mode_ == Mode::snapScale ? t.value : (root_ / 12) * 12 + t.value;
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
        case Part::option1:
            if (chords())
                options_->inversion = t.value;
            else
                options_->direction = directions[t.value].first;
            break;
        case Part::option2:
            if (chords())
                options_->chordLength = (HarmonyOptions::ChordLength) t.value;
            else
                options_->octaves = t.value;
            break;
        case Part::close:
            if (auto* window = findParentComponentOfClass<PickerWindow>())
                window->dismiss();
            return;
        case Part::item:
        {
            (chords() ? options_->chord : options_->scale) = t.item->id;
            preview_ = t.item->id;
            const auto id = t.item->id;
            const int root = root_;
            juce::Component::SafePointer<HarmonyPicker> safe (this);
            if (onChoose)
                onChoose (root, id);
            if (safe != nullptr)
                if (auto* window = safe->findParentComponentOfClass<PickerWindow>())
                    window->dismiss();
            return;
        }
    }
    repaint();
}

void HarmonyPicker::paintChip (juce::Graphics& g, const Target& t, bool on, float fontHeight) const
{
    const int index = (int) (&t - targets_.data());
    const bool enabled = ! ((t.part == Part::octaveDown && root_ < 12) || (t.part == Part::octaveUp && root_ + 12 > 127));
    auto r = t.bounds.toFloat().reduced (0.5f);
    auto fill = on ? colours::accent : t.part == Part::close ? colours::panel : colours::panelRaised;
    if (enabled && index == pressed_)
        fill = fill.brighter (0.18f);
    else if (enabled && index == hovered_)
        fill = (t.part == Part::close ? colours::panelRaised : fill).brighter (0.09f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    if (t.part != Part::close)
    {
        g.setColour (on ? colours::accent.brighter (0.25f) : index == hovered_ && enabled ? colours::barLine.brighter (0.3f) : colours::outline);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
    g.setColour (on ? juce::Colours::black : enabled ? colours::text : colours::textFaint);
    g.setFont (uiFont (fontHeight, true));
    g.drawText (t.text, t.bounds, juce::Justification::centred);
}

void HarmonyPicker::paintItemRow (juce::Graphics& g, const Target& t, int index) const
{
    const auto& item = *t.item;
    const bool chosen = item.id == (chords() ? options_->chord : options_->scale);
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
    const int top = r.getY() + std::max (0, (r.getHeight() - 33) / 2);
    auto firstLine = text.withHeight (19).withY (top);
    const auto secondLine = text.withHeight (15).withY (top + 18);
    juce::StringArray notes;
    for (const int p : itemPitches (item))
        notes.add (juce::String (mr::pitchClassName (p)));
    const auto dim = hot ? colours::text.withAlpha (0.85f) : colours::textDim;

    if (item.chord != nullptr)
    {
        // 첫 줄은 화음 기호와 자리바꿈을 적용한 실제 음이고 둘째 줄은 한국어 이름입니다.
        const auto symbolFont = uiFont (15.5f, true);
        const auto symbol = itemTitle (item);
        const int symbolWidth = std::min (firstLine.getWidth() / 2, (int) std::ceil (juce::GlyphArrangement::getStringWidth (symbolFont, symbol)));
        g.setFont (symbolFont);
        g.setColour (colours::text);
        g.drawFittedText (symbol, firstLine.removeFromLeft (symbolWidth), juce::Justification::centredLeft, 1, 0.8f);
        firstLine.removeFromLeft (10);
        g.setFont (uiFont (13.0f));
        g.setColour (dim);
        g.drawFittedText (notes.joinIntoString (" "), firstLine, juce::Justification::centredLeft, 1, 0.75f);
        g.setFont (uiFont (12.5f));
        g.drawFittedText (chordLabel (item.id), secondLine, juce::Justification::centredLeft, 1, 0.8f);
        return;
    }

    juce::String tag;
    if (isSongKey (item))
        tag = u8 ("곡의 조");
    const auto nameFont = uiFont (15.0f, chosen);
    if (tag.isNotEmpty())
    {
        g.setFont (uiFont (11.5f, true));
        const int tw = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag)) + 10;
        auto tagArea = firstLine.removeFromRight (tw).withSizeKeepingCentre (tw, 16);
        g.setColour (colours::marker.withAlpha (0.18f));
        g.fillRoundedRectangle (tagArea.toFloat(), 3.0f);
        g.setColour (colours::marker);
        g.drawText (tag, tagArea, juce::Justification::centred);
        firstLine.removeFromRight (4);
    }
    // 이름이 다 들어가지 않으면 괄호 안의 다른 이름을 생략합니다. 전체 이름은 아래 건반 옆에 표시됩니다.
    auto name = itemTitle (item);
    if (juce::GlyphArrangement::getStringWidth (nameFont, name) > (float) firstLine.getWidth() && name.contains (" ("))
        name = name.upToFirstOccurrenceOf (" (", false, false);
    g.setFont (nameFont);
    g.setColour (colours::text);
    g.drawFittedText (name, firstLine, juce::Justification::centredLeft, 1, 0.85f);
    g.setFont (uiFont (13.0f));
    g.setColour (dim);
    g.drawFittedText (notes.joinIntoString (" "), secondLine, juce::Justification::centredLeft, 1, 0.8f);
}

void HarmonyPicker::paintPreview (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto* item = findItem (preview_);
    if (item == nullptr)
        return;
    const auto pitches = itemPitches (*item);
    if (pitches.empty())
        return;

    // 건반은 스케일이면 C에서 B까지 한 옥타브이고 화음이면 실제 음이 들어가는 옥타브 전체입니다.
    int firstC = 0, octaves = 1, whiteWidth = 30;
    std::vector<int> on;
    if (item->chord != nullptr)
    {
        firstC = pitches.front() / 12 * 12;
        octaves = std::clamp (pitches.back() / 12 - pitches.front() / 12 + 1, 1, 3);
        whiteWidth = std::min (30, 330 / (7 * octaves));
        on = pitches;
    }
    else
        for (const int p : pitches)
            on.push_back (p % 12);
    const int keysHeight = area.getHeight() - 6;
    drawKeyboard (g, { area.getX(), area.getY() + 3 }, keysHeight, whiteWidth, firstC, octaves, on, rootClass());

    auto text = area.withTrimmedLeft (7 * octaves * whiteWidth + 18);
    g.setColour (colours::text);
    g.setFont (uiFont (17.0f, true));
    g.drawFittedText (itemLongName (*item), text.removeFromTop (26), juce::Justification::centredLeft, 1, 0.8f);
    juce::StringArray notes, steps;
    juce::String detail;
    if (item->chord != nullptr)
    {
        for (const int p : pitches)
            notes.add (noteName (p));
        for (const int i : item->chord->intervals)
            steps.add (juce::String (i));
        detail = u8 ("근음에서 반음 ") + steps.joinIntoString (" ") + u8 (", ") + u8 (inversionNames[std::clamp (options_->inversion, 0, 3)])
                 + u8 (", 길이 ") + u8 (lengths[std::clamp ((int) options_->chordLength, 0, 3)]);
    }
    else
    {
        const auto& intervals = item->scale->intervals;
        for (size_t i = 0; i < intervals.size(); ++i)
        {
            notes.add (juce::String (mr::pitchClassName (root_ + intervals[i])));
            const int next = i + 1 < intervals.size() ? intervals[i + 1] : 12;
            steps.add (juce::String (next - intervals[i]));
        }
        detail = u8 ("반음 간격 ") + steps.joinIntoString (" ") + u8 (", 음 ") + juce::String ((int) intervals.size()) + u8 ("개");
        if (inserts())
            detail << u8 (", ") << noteName (root_) << u8 ("부터");
    }
    g.setFont (uiFont (15.0f));
    g.drawFittedText (notes.joinIntoString ("  "), text.removeFromTop (24), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (colours::textDim);
    g.setFont (uiFont (13.0f));
    g.drawFittedText (detail, text.removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
}

void HarmonyPicker::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    // 제목 줄에는 드래그 위치를 나타내는 점, 제목, 설명을 그립니다.
    g.setColour (colours::textFaint);
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 2; ++col)
            g.fillEllipse ((float) (titleArea_.getX() + col * 6), (float) (titleArea_.getCentreY() - 7 + row * 6), 3.0f, 3.0f);
    auto title = titleArea_.withTrimmedLeft (20).withRight (area (Part::close).getX() - 12);
    g.setColour (colours::text);
    g.setFont (uiFont (18.0f, true));
    g.drawText (title_, title, juce::Justification::centredLeft);
    if (hint_.isNotEmpty())
    {
        g.setColour (colours::textDim);
        g.setFont (uiFont (13.5f));
        g.drawText (hint_, title, juce::Justification::centredRight);
    }

    g.setColour (colours::textDim);
    g.setFont (uiFont (14.0f, true));
    g.drawText (u8 ("근음"), rootLabel_, juce::Justification::centredLeft);
    if (inserts())
    {
        g.drawText (u8 ("시작 옥타브"), octaveLabel_, juce::Justification::centredLeft);
        g.drawText (chords() ? u8 ("자리바꿈") : u8 ("방향"), option1Label_, juce::Justification::centredLeft);
        g.drawText (chords() ? u8 ("길이") : u8 ("범위"), option2Label_, juce::Justification::centredLeft);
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
                paintChip (g, t, t.value == rootClass(), 16.0f);
                if (songKey_ && mr::tonicPitchClass (*songKey_) == t.value)
                {
                    // 곡의 조의 으뜸음을 표시합니다.
                    g.setColour (t.value == rootClass() ? juce::Colours::black : colours::marker);
                    g.fillEllipse ((float) t.bounds.getCentreX() - 2.5f, (float) t.bounds.getBottom() - 8.0f, 5.0f, 5.0f);
                }
                break;
            case Part::octaveDown:
            case Part::octaveUp: paintChip (g, t, false, 18.0f); break;
            case Part::close: paintChip (g, t, false, 20.0f); break;
            case Part::option1:
            case Part::option2: paintChip (g, t, optionOn (t), 14.0f); break;
            case Part::item: paintItemRow (g, t, (int) i); break;
        }
    }
    paintPreview (g, previewArea_);
}

// ---- 떠 있는 창 ----

PickerWindow::PickerWindow (std::unique_ptr<juce::Component> content) : content_ (std::move (content))
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    addAndMakeVisible (*content_);
    content_->setTopLeftPosition (1, 1);
    setSize (content_->getWidth() + 2, content_->getHeight() + 2);
}

void PickerWindow::show (std::unique_ptr<juce::Component> content, juce::Point<int> anchor)
{
    auto* window = new PickerWindow (std::move (content));
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (anchor);
    const auto screen = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1440, 900);
    // 누른 위치 바로 아래 가운데에 화면을 벗어나지 않게 놓습니다.
    auto bounds = window->getLocalBounds().withCentre ({ anchor.x, anchor.y + 16 + window->getHeight() / 2 });
    window->setBounds (bounds.constrainedWithin (screen));
    window->addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowHasDropShadow);
    window->setVisible (true);
    window->enterModalState (true, nullptr, true);
    window->startTimer (200);
}

void PickerWindow::dismiss()
{
    stopTimer();
    if (isCurrentlyModal (false))
        exitModalState (0);
}

void PickerWindow::paintOverChildren (juce::Graphics& g)
{
    g.setColour (colours::barLine);
    g.drawRect (getLocalBounds(), 1);
}

bool PickerWindow::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        dismiss();
        return true;
    }
    return false;
}

void PickerWindow::timerCallback()
{
    if (! juce::Process::isForegroundProcess())
        dismiss();
}

} // namespace daw
