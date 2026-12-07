#include "HarmonyMenu.h"

#include <map>

namespace daw
{

namespace
{

juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

const std::map<std::string, const char*>& chordNames()
{
    static const std::map<std::string, const char*> names {
        { "maj", "장3화음" }, { "m", "단3화음" }, { "dim", "감3화음" }, { "aug", "증3화음" },
        { "sus2", "2도 걸림화음" }, { "sus4", "4도 걸림화음" }, { "b5", "장3화음, 5음 내림" }, { "5", "파워 코드 (근음, 5도, 옥타브)" },
        { "6", "장6화음" }, { "m6", "단6화음" }, { "6/9", "6/9 화음" }, { "m6/9", "단 6/9 화음" },
        { "maj7", "장7화음" }, { "7", "딸림7화음" }, { "m7", "단7화음" }, { "m(maj7)", "단장7화음" }, { "m7b5", "반감7화음" },
        { "dim7", "감7화음" }, { "7#5", "증7화음" }, { "maj7#5", "증장7화음" }, { "7b5", "딸림7화음, 5음 내림" },
        { "maj7b5", "장7화음, 5음 내림" }, { "dim(maj7)", "감장7화음" }, { "7sus4", "딸림7화음, 4도 걸림" },
        { "7sus2", "딸림7화음, 2도 걸림" }, { "maj7sus4", "장7화음, 4도 걸림" },
        { "add9", "장3화음 + 9" }, { "m(add9)", "단3화음 + 9" }, { "add11", "장3화음 + 11" }, { "m(add11)", "단3화음 + 11" },
        { "add#11", "장3화음 + #11" },
        { "9", "딸림9화음" }, { "maj9", "장9화음" }, { "m9", "단9화음" }, { "m(maj9)", "단장9화음" }, { "9sus4", "딸림9화음, 4도 걸림" },
        { "m9b5", "반감9화음" },
        { "11", "딸림11화음" }, { "maj11", "장11화음" }, { "m11", "단11화음" }, { "m11b5", "반감11화음" },
        { "7#11", "딸림7화음 + #11" }, { "9#11", "딸림9화음 + #11" }, { "maj7#11", "장7화음 + #11 (리디아)" }, { "maj9#11", "장9화음 + #11" },
        { "13", "딸림13화음" }, { "maj13", "장13화음" }, { "m13", "단13화음" }, { "13sus4", "딸림13화음, 4도 걸림" },
        { "13#11", "딸림13화음 + #11" }, { "maj13#11", "장13화음 + #11" },
        { "7b9", "딸림7화음 + b9" }, { "7#9", "딸림7화음 + #9" }, { "7b13", "딸림7화음 + b13" }, { "7b9b13", "딸림7화음 + b9, b13" },
        { "7#9b13", "딸림7화음 + #9, b13" }, { "7#5#9", "증7화음 + #9" }, { "7b5b9", "딸림7화음, 5음 내림 + b9" },
        { "7b5#9", "딸림7화음, 5음 내림 + #9" }, { "13b9", "딸림13화음 + b9" }, { "7alt", "변화 딸림화음 (3, b7, b9, #9, b13)" },
        { "It+6", "이탈리아 6화음" }, { "Fr+6", "프랑스 6화음" }, { "Ger+6", "독일 6화음" },
        { "quartal", "4도 쌓기 (세 음)" }, { "quartal4", "4도 쌓기 (네 음)" },
    };
    return names;
}

juce::String lookup (const std::map<std::string, const char*>& names, const std::string& id)
{
    const auto it = names.find (id);
    return it != names.end() ? u8 (it->second) : juce::String();
}

} // namespace

juce::String chordGroupLabel (const std::string& group)
{
    static const std::map<std::string, const char*> names {
        { "triad", "3화음" }, { "sixth", "6화음" }, { "seventh", "7화음" }, { "added", "부가음 화음" }, { "ninth", "9화음" },
        { "eleventh", "11화음" }, { "thirteenth", "13화음" }, { "altered", "변화 딸림화음" }, { "other", "증6화음과 4도 쌓기" },
    };
    return lookup (names, group);
}

juce::String scaleGroupLabel (const std::string& group) { return juce::String (mr::scaleGroupName (group)); }

juce::String chordLabel (const std::string& id) { return lookup (chordNames(), id); }
juce::String scaleLabel (const std::string& id)
{
    const auto* scale = mr::findScaleType (id);
    return scale != nullptr ? juce::String (scale->name) : juce::String();
}

juce::StringArray missingHarmonyLabels()
{
    juce::StringArray missing;
    for (const auto& g : mr::chordGroups())
        if (chordGroupLabel (g).isEmpty())
            missing.add ("chord group " + juce::String (g));
    for (const auto& g : mr::scaleGroups())
        if (scaleGroupLabel (g).isEmpty())
            missing.add ("scale group " + juce::String (g));
    for (const auto& c : mr::chordTypes())
        if (chordLabel (c.id).isEmpty())
            missing.add ("chord " + juce::String (c.id));
    for (const auto& s : mr::scaleTypes())
        if (scaleLabel (s.id).isEmpty())
            missing.add ("scale " + juce::String (s.id));
    return missing;
}

} // namespace daw
