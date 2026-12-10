#include "TestFramework.h"
#include "TestUtil.h"

#include "midi/MidiExport.h"
#include "midi/MidiImport.h"
#include "notation/MusicXml.h"
#include "notation/Notation.h"

using namespace mr;

namespace
{

Composition song (const std::string& notes, const std::string& extra = {}, const std::string& instrument = "synth.pluck")
{
    auto r = mrtest::parse (R"({ "tempo": 120, "timeSignature": [4, 4])" + extra + R"(, "tracks": [ { "name": "Lead", "instrument": ")" + instrument
                            + R"(", "notes": [ )" + notes + " ] } ] }");
    if (! r.composition)
        for (const auto& e : r.diagnostics.errors)
            std::fprintf (stderr, "    parse error %s: %s\n", e.path.c_str(), e.message.c_str());
    REQUIRE (r.composition.has_value());
    return *r.composition;
}

std::string n (int pitch, double start, double length, int velocity = 80)
{
    return "{ \"pitch\": " + std::to_string (pitch) + ", \"startBeat\": " + juce::String (start).toStdString() + ", \"durationBeat\": "
           + juce::String (length).toStdString() + ", \"velocity\": " + std::to_string (velocity) + " }";
}

std::string pitches (const NotatedEvent& e)
{
    std::string s;
    for (const auto& p : e.pitches)
        s += (s.empty() ? "" : " ") + spellingName (p.spelling);
    return e.rest ? "rest" : s;
}

} // namespace

TEST (key_names_and_spelling)
{
    for (int f = -7; f <= 7; ++f)
        for (const bool minor : { false, true })
        {
            const KeySignature k { f, minor };
            const auto back = parseKeyName (keyName (k));
            CHECK (back.has_value() && *back == k);
        }
    CHECK (keyName ({ -5, true }) == "Bb minor");
    CHECK (keyName ({ 6, false }) == "F# major");
    CHECK (! parseKeyName ("H major").has_value());
    CHECK (! parseKeyName ("G# major").has_value());   // 샵이 여덟입니다.
    CHECK_EQ (parseKeyName ("C")->fifths, 0);
    // 철자를 확인합니다.
    const KeySignature bbMinor { -5, true }, eMajor { 4, false }, cMajor {}, dMinor { -1, true };
    CHECK (spellingName (spellPitch (61, bbMinor)) == "Db4");
    CHECK (spellingName (spellPitch (69, bbMinor)) == "A4");    // 이끎음입니다.
    CHECK (spellingName (spellPitch (66, bbMinor)) == "Gb4");
    CHECK (spellingName (spellPitch (68, eMajor)) == "G#4");
    CHECK (spellingName (spellPitch (63, eMajor)) == "D#4");
    CHECK (spellingName (spellPitch (70, cMajor)) == "Bb4");
    CHECK (spellingName (spellPitch (66, cMajor)) == "F#4");
    CHECK (spellingName (spellPitch (61, dMinor)) == "C#4");    // 이끎음입니다.
    CHECK (spellingName (spellPitch (71, dMinor)) == "B4");     // 올린 6도입니다.
    CHECK (spellingName (spellPitch (72, { 7, false })) == "B#4");   // C# 장조의 B#입니다.
    // 추정: C major 스케일과 A harmonic minor 스케일을 확인합니다.
    std::vector<double> major (12, 0.0), minor (12, 0.0);
    for (const int pc : { 0, 2, 4, 5, 7, 9, 11 })
        major[(size_t) pc] = 1.0;
    major[0] = major[7] = major[4] = 3.0;
    for (const int pc : { 9, 11, 0, 2, 4, 5, 8 })
        minor[(size_t) pc] = 1.0;
    minor[9] = minor[4] = minor[0] = 3.0;
    CHECK (estimateKey (major) == KeySignature {});
    CHECK (estimateKey (minor) == (KeySignature { 0, true }));
}

TEST (score_measures_values_and_ties)
{
    // C4 4분, E4 8분, F#4 점4분(박을 넘어 8분 + 4분 붙임줄), 둘째 마디 처음부터 셋째 마디로 넘는 온음표입니다.
    const auto c = song (n (60, 0, 1) + ", " + n (64, 1, 0.5) + ", " + n (66, 1.5, 1.5) + ", " + n (67, 6, 4), R"(, "key": "C major")");
    const auto score = buildScore (c);
    REQUIRE (score.parts.size() == 1);
    const auto& part = score.parts[0];
    CHECK_EQ (part.measures.size(), (size_t) 3);
    CHECK (part.clefs.size() == 1 && part.clefs[0] == Clef::treble);
    const auto& m1 = part.measures[0].staves[0];
    REQUIRE (m1.size() == 5);
    CHECK (m1[0].type == "quarter" && pitches (m1[0]) == "C4");
    CHECK (m1[1].type == "eighth" && pitches (m1[1]) == "E4");
    CHECK (m1[2].type == "eighth" && pitches (m1[2]) == "F#4" && m1[2].pitches[0].tieStart && ! m1[2].pitches[0].tieStop);
    CHECK (m1[3].type == "quarter" && m1[3].pitches[0].tieStop && ! m1[3].pitches[0].tieStart);
    CHECK (m1[2].pitches[0].accidental == std::optional<int> (1) && ! m1[3].pitches[0].accidental);
    CHECK (m1[4].rest && m1[4].type == "quarter");
    // 둘째 마디는 반쉼표와 반음표(붙임줄 시작)이고 셋째 마디는 반음표(붙임줄 끝)와 반쉼표입니다.
    const auto& m2 = part.measures[1].staves[0];
    REQUIRE (m2.size() == 2);
    CHECK (m2[0].rest && m2[0].type == "half");
    CHECK (m2[1].type == "half" && m2[1].pitches[0].tieStart);
    const auto& m3 = part.measures[2].staves[0];
    CHECK (m3[0].type == "half" && m3[0].pitches[0].tieStop && ! m3[0].pitches[0].tieStart);
    CHECK (part.measures[0].timeChanged && part.measures[0].keyChanged && ! part.measures[1].timeChanged);
    CHECK (part.measures[0].tempo.size() == 1 && part.measures[0].tempo[0].bpm == 120.0);
}

TEST (score_triplets_rests_accidentals_and_chords)
{
    // 셋잇단 8분 셋, 4분 화음 C E G, 빈 둘째 마디, 셋째 마디 F#, F#, F(제자리표)입니다.
    const auto c = song (n (60, 0, 1.0 / 3) + ", " + n (62, 1.0 / 3, 1.0 / 3) + ", " + n (64, 2.0 / 3, 1.0 / 3) + ", " + n (60, 1, 1) + ", "
                         + n (64, 1, 1) + ", " + n (67, 1, 1) + ", " + n (66, 8, 1) + ", " + n (66, 9, 1) + ", " + n (65, 10, 1), R"(, "key": "C major")");
    const auto score = buildScore (c);
    const auto& m1 = score.parts[0].measures[0].staves[0];
    REQUIRE (m1.size() >= 5);
    CHECK (m1[0].triplet && m1[0].type == "eighth" && m1[0].tupletStart && ! m1[0].tupletStop);
    CHECK (m1[2].triplet && m1[2].tupletStop);
    CHECK_EQ (m1[0].duration, 8);
    CHECK (pitches (m1[3]) == "C4 E4 G4" && m1[3].type == "quarter" && ! m1[3].triplet);
    const auto& m2 = score.parts[0].measures[1].staves[0];
    CHECK (m2.size() == 1 && m2[0].measureRest && m2[0].duration == 96);
    const auto& m3 = score.parts[0].measures[2].staves[0];
    CHECK (m3[0].pitches[0].accidental == std::optional<int> (1));
    CHECK (! m3[1].pitches[0].accidental);
    CHECK (m3[2].pitches[0].accidental == std::optional<int> (0));
}

TEST (score_meter_and_key_changes_and_grand_staff)
{
    // 3/4로 바뀐 셋째 마디, 셋째 마디의 E 장조, 건반 악기의 큰보표를 확인합니다.
    const auto c = song (n (48, 0, 1) + ", " + n (72, 0, 1) + ", " + n (50, 4, 1) + ", " + n (74, 4, 1) + ", " + n (68, 8, 3) + ", " + n (40, 8, 3),
                         R"(, "key": "C minor", "meterChanges": [ { "beat": 8, "timeSignature": [3, 4] } ], "keyChanges": [ { "beat": 8, "key": "E major" } ])",
                         "synth.piano");
    const auto score = buildScore (c);
    const auto& part = score.parts[0];
    CHECK (! score.keyEstimated && score.key == (KeySignature { -3, true }));
    REQUIRE (part.measures.size() == 3);
    CHECK (part.clefs.size() == 2 && part.clefs[1] == Clef::bass);
    CHECK (part.measures[2].timeChanged && part.measures[2].beatsPerBar == 3 && part.measures[2].length == 72);
    CHECK (part.measures[2].keyChanged && part.measures[2].key == (KeySignature { 4, false }));
    CHECK (pitches (part.measures[0].staves[1][0]) == "C3" && pitches (part.measures[0].staves[0][0]) == "C5");
    CHECK (pitches (part.measures[2].staves[0][0]) == "G#4" && ! part.measures[2].staves[0][0].pitches[0].accidental);   // 조표의 G#입니다.
    CHECK (part.measures[2].staves[0][0].type == "half" && part.measures[2].staves[0][0].dots == 1);
    // 조가 C 단조인 첫 마디의 Ab는 조표에 있습니다.
    const auto c2 = song (n (68, 0, 1), R"(, "key": "C minor")");
    CHECK (pitches (buildScore (c2).parts[0].measures[0].staves[0][0]) == "Ab4");
}

TEST (score_part_groups_tracks_as_staves)
{
    // scorePart가 같은 두 트랙은 한 파트의 두 보표이고 가운데 C를 넘는 음도 자기 트랙의 보표에 남습니다.
    auto r = mrtest::parse (R"({ "tempo": 120, "timeSignature": [4, 4], "tracks": [
        { "name": "Right", "instrument": "synth.piano", "scorePart": "Piano", "notes": [ )" + n (72, 0, 2) + ", " + n (55, 2, 2) + R"( ] },
        { "name": "Solo", "instrument": "synth.pluck", "notes": [ )" + n (67, 0, 4) + R"( ] },
        { "name": "Left", "instrument": "synth.piano", "scorePart": "Piano", "notes": [ )" + n (36, 0, 2) + ", " + n (64, 2, 2) + R"( ] } ] })");
    REQUIRE (r.composition.has_value());
    const auto score = buildScore (*r.composition);
    REQUIRE (score.parts.size() == 2);
    const auto& piano = score.parts[0];
    CHECK (piano.name == "Piano" && piano.track == 0 && score.parts[1].name == "Solo");
    REQUIRE (piano.clefs.size() == 2);
    CHECK (piano.clefs[0] == Clef::treble && piano.clefs[1] == Clef::bass);
    CHECK (pitches (piano.measures[0].staves[0][0]) == "C5" && pitches (piano.measures[0].staves[0][1]) == "G3");
    CHECK (pitches (piano.measures[0].staves[1][0]) == "C2" && pitches (piano.measures[0].staves[1][1]) == "E4");
    // 묶인 트랙 가운데 하나만 선택해도 묶음 전체가 한 파트입니다.
    ScoreOptions one;
    one.tracks = { 2 };
    const auto picked = buildScore (*r.composition, one);
    CHECK (picked.parts.size() == 1 && picked.parts[0].clefs.size() == 2 && picked.parts[0].name == "Piano");
    CHECK (musicXml (score).find ("<staves>2</staves>") != std::string::npos);
}

TEST (score_performance_marks)
{
    // 앞꾸밈음, 굴린 화음, 스타카토(페달 없이), 페달(밟기, 갈아 밟기, 떼기), 셈여림(바뀐 마디에만)을 확인합니다.
    auto r = mrtest::parse (R"({ "tempo": 120, "timeSignature": [4, 4], "tracks": [ { "name": "Piano", "instrument": "synth.pluck",
        "automation": { "cc64": [ { "beat": 0, "value": 0, "curve": "step" }, { "beat": 8, "value": 110, "curve": "step" }, { "beat": 11.97, "value": 0, "curve": "step" },
                                  { "beat": 12.08, "value": 110, "curve": "step" }, { "beat": 15, "value": 0, "curve": "step" } ] },
        "notes": [ )" + n (71, 0.91, 0.08, 40) + ", " + n (72, 1, 1, 44) + ", " + n (60, 2, 2, 44) + ", " + n (64, 2.045, 2, 44) + ", " + n (67, 2.09, 2, 44)
                            + ", " + n (72, 4, 0.25, 44) + ", " + n (74, 4.5, 0.25, 44) + ", " + n (76, 5, 3, 44)
                            + ", " + n (72, 8, 0.25, 90) + ", " + n (74, 8.5, 3.5, 90) + ", " + n (76, 12, 4, 90) + R"( ] } ] })");
    REQUIRE (r.composition.has_value());
    const auto score = buildScore (*r.composition);
    const auto& m = score.parts[0].measures;
    REQUIRE (m.size() == 4);
    const auto& first = m[0].staves[0];
    REQUIRE (first.size() == 3);
    CHECK (first[0].rest && first[0].type == "quarter");
    CHECK (pitches (first[1]) == "C5" && first[1].type == "quarter" && first[1].grace.size() == 1 && spellingName (first[1].grace[0].spelling) == "B4");
    CHECK (pitches (first[2]) == "C4 E4 G4" && first[2].arpeggio && ! first[1].arpeggio);
    // 페달 없는 둘째 마디의 끊은 8분음표는 점이 찍힌 8분음표이고 페달을 밟은 셋째 마디의 같은 음은 그대로입니다.
    CHECK (m[1].staves[0][0].staccato && m[1].staves[0][0].type == "eighth" && m[1].staves[0][1].staccato && ! m[1].staves[0][2].staccato);
    CHECK (! m[2].staves[0][0].staccato);
    auto kinds = [] (const NotatedMeasure& measure)
    {
        std::string s;
        for (const auto& d : measure.directions)
            s += (s.empty() ? "" : " ") + d.kind + (d.text.empty() ? "" : ":" + d.text) + "@" + std::to_string (d.offset);
        return s;
    };
    CHECK (kinds (m[0]) == "dynamic:p@24");
    CHECK (kinds (m[1]).empty());
    CHECK (kinds (m[2]) == "pedal-start@0 dynamic:f@0");
    CHECK (kinds (m[3]) == "pedal-change@0 pedal-stop@72");
    const auto xml = musicXml (score);
    CHECK (xml.find ("<grace slash=\"yes\"/>") != std::string::npos && xml.find ("<arpeggiate/>") != std::string::npos);
    CHECK (xml.find ("<staccato/>") != std::string::npos && xml.find ("<pedal type=\"change\" line=\"yes\"/>") != std::string::npos);
    CHECK (xml.find ("<dynamics><f/></dynamics>") != std::string::npos || xml.find ("<f/>") != std::string::npos);
}

TEST (musicxml_document)
{
    const auto c = song (n (60, 0, 1.0 / 3) + ", " + n (62, 1.0 / 3, 1.0 / 3) + ", " + n (64, 2.0 / 3, 1.0 / 3) + ", " + n (66, 1, 2) + ", " + n (67, 3, 2),
                         R"(, "title": "시험", "key": "G major", "markers": [ { "beat": 0, "name": "A" } ])");
    const auto text = musicXml (buildScore (c));
    const auto xml = juce::parseXML (juce::String::fromUTF8 (text.c_str()));
    REQUIRE (xml != nullptr);
    CHECK (xml->getTagName() == "score-partwise" && xml->getStringAttribute ("version") == "4.0");
    CHECK (juce::String::fromUTF8 (text.c_str()).contains ("<!DOCTYPE score-partwise"));
    const auto* part = xml->getChildByName ("part");
    REQUIRE (part != nullptr);
    CHECK_EQ (part->getNumChildElements(), 2);   // 붙임줄로 넘는 음이 있어 두 마디입니다.
    const auto* m1 = part->getChildByName ("measure");
    CHECK (m1->getChildByName ("attributes")->getChildByName ("divisions")->getAllSubText() == "24");
    CHECK (m1->getChildByName ("attributes")->getChildByName ("key")->getChildByName ("fifths")->getAllSubText() == "1");
    int notes = 0, triplets = 0, ties = 0, durations = 0;
    for (auto* note : m1->getChildWithTagNameIterator ("note"))
    {
        ++notes;
        durations += note->getChildByName ("chord") == nullptr ? note->getChildByName ("duration")->getAllSubText().getIntValue() : 0;
        triplets += note->getChildByName ("time-modification") != nullptr ? 1 : 0;
        for (auto* tie : note->getChildWithTagNameIterator ("tie"))
            ties += tie->getStringAttribute ("type") == "start" ? 1 : 0;
    }
    CHECK_EQ (durations, 96);   // 마디를 채웁니다.
    CHECK_EQ (triplets, 3);
    CHECK_EQ (ties, 1);         // G4가 다음 마디로 이어집니다.
    CHECK (juce::String::fromUTF8 (text.c_str()).contains ("<rehearsal>A</rehearsal>"));
    CHECK (juce::String::fromUTF8 (text.c_str()).contains ("<per-minute>120</per-minute>"));
}

TEST (midi_carries_key_signatures)
{
    const auto c = song (n (60, 0, 1) + ", " + n (62, 8, 1), R"(, "key": "Bb minor", "keyChanges": [ { "beat": 4, "key": "D major" } ])");
    const auto file = mrtest::outputDir().getChildFile ("keys.mid");
    exportMidi (c, file, false, std::nullopt);
    MidiImportReport report;
    MidiImportOptions options;
    const auto root = importMidi (file, options, report);
    CHECK (root["key"].toString() == "Bb minor");
    CHECK (root["keyChanges"].size() == 1 && (double) root["keyChanges"][0]["beat"] == 4.0 && root["keyChanges"][0]["key"].toString() == "D major");
}

TEST (score_reads_detached_notes_to_the_next_start)
{
    // 12/8의 끊어 쓴 8분음표(0.4박), 한 박 뒤에 다음 음이 오는 0.84박(4분음표), 마지막 4분음표 뒤의 실제 쉼표입니다.
    auto c = song (n (60, 0, 0.4) + ", " + n (62, 0.5, 0.4) + ", " + n (64, 1, 0.4) + ", " + n (65, 1.5, 0.84) + ", " + n (67, 2.5, 0.4) + ", "
                   + n (69, 3, 1), R"(, "key": "C major")");
    c.beatsPerBar = 12;
    c.beatUnit = 8;
    const auto score = buildScore (c);
    const auto& m1 = score.parts[0].measures[0].staves[0];
    REQUIRE (m1.size() >= 7);
    CHECK (m1[0].type == "eighth" && m1[1].type == "eighth" && m1[2].type == "eighth" && ! m1[0].rest && ! m1[1].rest);
    CHECK (m1[3].type == "quarter" && m1[3].dots == 0 && pitches (m1[3]) == "F4");
    CHECK (m1[4].type == "eighth" && pitches (m1[4]) == "G4");
    CHECK (m1[5].type == "quarter" && pitches (m1[5]) == "A4");
    CHECK (m1[6].rest);   // 그 뒤의 쉼표는 남습니다.
}

TEST (score_gathers_strummed_chords)
{
    // 줄마다 0.02박씩 늦게 친 화음(끝도 조금씩 다릅니다)과 그 뒤 8분음표 둘입니다.
    const auto c = song (n (55, 0, 0.98) + ", " + n (59, 0.02, 0.96) + ", " + n (62, 0.04, 0.95) + ", " + n (67, 0.06, 0.94) + ", " + n (67, 1, 0.5)
                         + ", " + n (69, 1.5, 0.5), R"(, "key": "G major")");
    const auto score = buildScore (c);
    const auto& m1 = score.parts[0].measures[0].staves[0];
    REQUIRE (m1.size() >= 3);
    CHECK (pitches (m1[0]) == "G3 B3 D4 G4" && m1[0].type == "quarter" && ! m1[0].triplet);
    for (const auto& p : m1[0].pitches)
        CHECK (! p.tieStart && ! p.tieStop);
    CHECK (m1[1].type == "eighth" && pitches (m1[1]) == "G4" && m1[2].type == "eighth");
}

TEST (key_at_a_beat_and_its_scale)
{
    const auto c = song (n (60, 0, 1), R"(, "key": "C minor", "keyChanges": [ { "beat": 8, "key": "E major" } ])");
    CHECK (keyAt (c, 0.0) == (KeySignature { -3, true }));
    CHECK (keyAt (c, 7.99) == (KeySignature { -3, true }));
    CHECK (keyAt (c, 8.0) == (KeySignature { 4, false }));
    CHECK (! keyAt (song (n (60, 0, 1)), 4.0).has_value());   // 적히지 않은 조는 추정하지 않습니다.
    // C 단조는 C D Eb F G Ab Bb이고 E 장조는 E F# G# A B C# D#입니다.
    const KeySignature cMinor { -3, true }, eMajor { 4, false };
    std::string inC, inE;
    for (int p = 60; p < 72; ++p)
    {
        inC += inKeyScale (cMinor, p) ? "1" : "0";
        inE += inKeyScale (eMajor, p) ? "1" : "0";
    }
    CHECK_EQ (inC, std::string ("101101011010"));
    CHECK_EQ (inE, std::string ("010110101101"));
    CHECK (inKeyScale (cMinor, 36) && inKeyScale (cMinor, 0) && ! inKeyScale (cMinor, 1));
}
