#include "TestFramework.h"
#include "TestUtil.h"

#include "instruments/SfzInstrument.h"
#include "io/AudioFile.h"
#include "rendering/EventBuilder.h"
#include "rendering/OfflineRenderer.h"

using namespace mr;

namespace
{

juce::File fixture (const std::string& rel) { return mrtest::sourceDir().getChildFile ("tests/fixtures/" + rel); }

juce::File registryFile (const std::string& name, const std::string& body)
{
    auto f = mrtest::outputDir().getChildFile (name);
    f.replaceWithText (juce::String::fromUTF8 (("{ \"instruments\": { " + body + " } }").c_str()));
    return f;
}

Composition composition (const std::string& json)
{
    auto r = mrtest::parse (json);
    if (! r.composition)
        for (const auto& e : r.diagnostics.errors)
            std::fprintf (stderr, "    parse error %s: %s\n", e.path.c_str(), e.message.c_str());
    return *r.composition;
}

juce::AudioBuffer<float> render (const Composition& c, const std::string& out, std::optional<juce::File> registry = std::nullopt)
{
    RenderOptions o;
    o.useDefaultRegistry = false;
    if (registry)
        o.registries = { *registry };
    o.bitDepth = 32;
    o.output = mrtest::outputDir().getChildFile (out);
    renderComposition (c, o);
    return readAudioFile (o.output).buffer;
}

float magnitude (const juce::AudioBuffer<float>& b, double fromSec, double toSec, int channel = 0)
{
    const int from = (int) (fromSec * 48000), count = (int) ((toSec - fromSec) * 48000);
    if (from < 0 || count <= 0 || from + count > b.getNumSamples())
    {
        mrtest::check (false, "measurement window inside the buffer", __FILE__, __LINE__,
                       std::to_string (fromSec) + ".." + std::to_string (toSec) + " s of " + std::to_string (b.getNumSamples() / 48000.0));
        return 0.0f;
    }
    return b.getMagnitude (channel, from, count);
}

double frequency (const juce::AudioBuffer<float>& b, double fromSec, double toSec)
{
    const int from = (int) (fromSec * 48000), to = (int) (toSec * 48000);
    int crossings = 0, first = -1, last = -1;
    for (int i = from + 1; i < to; ++i)
        if (b.getSample (0, i - 1) < 0.0f && b.getSample (0, i) >= 0.0f)
        {
            if (first < 0) first = i;
            last = i;
            ++crossings;
        }
    return crossings > 1 ? (crossings - 1) * 48000.0 / (last - first) : 0.0;
}

const char* toneJson = R"({ "tempo": 60, "render": { "tailSeconds": 0.2 },
  "tracks": [ { "name": "T", "instrument": "INSTR", AUTOMATION
    "notes": [ { "pitch": "A4", "startBeat": 0, "durationBeat": 4, "velocity": 127 } ] } ] })";

Composition tone (const std::string& instrument, const std::string& automation)
{
    std::string j = toneJson;
    j.replace (j.find ("INSTR"), 5, instrument);
    j.replace (j.find ("AUTOMATION"), 10, automation.empty() ? std::string {} : automation + ",");
    return composition (j);
}

} // namespace

TEST (native_cc11_shapes_the_synth)
{
    const auto b = render (tone ("synth.sine", R"("cc11": [ { "beat": 0, "value": 127 }, { "beat": 4, "value": 0 } ])"), "cc11_native.wav");
    // 2초(값 63.5)에서 20ms 창으로 측정합니다. 넓은 창의 최댓값은 창 앞쪽의 큰 값을 잡기 때문입니다.
    const float early = magnitude (b, 0.01, 0.03), mid = magnitude (b, 1.99, 2.01), late = magnitude (b, 3.8, 3.95);
    CHECK (early > 0.2f);
    CHECK_NEAR (mid / early, 0.25, 0.02);   // 신스는 익스프레션을 제곱해 적용합니다.
    CHECK (late < early * 0.01f);
}

TEST (engine_controllers_apply_gain_and_pan)
{
    const auto plain = render (tone ("synth.sine", {}), "ctl_plain.wav");
    const float ref = magnitude (plain, 1.9, 2.1);
    const auto reg = registryFile ("ctl_registry.json", R"("eng": { "type": "synth", "preset": "sine", "controllers": { "cc11": "engine" } })");
    const auto b = render (tone ("eng", R"("cc11": [ { "beat": 0, "value": 127 }, { "beat": 4, "value": 0 } ])"), "cc11_engine.wav", reg);
    CHECK_NEAR (magnitude (b, 1.98, 2.02) / ref, 0.25, 0.02);

    // cc7은 어느 악기든 엔진의 볼륨입니다.
    const auto vol = render (tone ("synth.sine", R"("cc7": [ { "beat": 0, "value": 64 } ])"), "cc7.wav");
    CHECK_NEAR (magnitude (vol, 1.0, 2.0) / ref, (64.0 / 127.0) * (64.0 / 127.0), 0.01);

    // cc10은 엔진의 밸런스이고 0이면 왼쪽 끝입니다.
    const auto pan = render (tone ("synth.sine", R"("cc10": [ { "beat": 0, "value": 0 } ])"), "cc10.wav");
    CHECK (magnitude (pan, 1.0, 2.0, 1) < 1.0e-6f);
    CHECK_NEAR (magnitude (pan, 1.0, 2.0, 0) / ref, 1.0, 0.01);
}

TEST (pitch_bend_and_sustain_pedal_reach_the_instrument)
{
    const auto bent = render (tone ("synth.sine", R"("pitchBend": [ { "beat": 0, "value": 1.0 } ])"), "bend.wav");
    CHECK_NEAR (frequency (bent, 0.5, 3.5), 440.0 * std::pow (2.0, 2.0 / 12.0), 1.0);

    const char* pedal = R"({ "tempo": 60, "render": { "tailSeconds": 0.5 },
      "tracks": [ { "name": "P", "instrument": "synth.piano", PEDAL
        "notes": [ { "pitch": "C4", "startBeat": 0, "durationBeat": 0.5, "velocity": 100 } ] } ] })";
    std::string withPedal = pedal, without = pedal;
    withPedal.replace (withPedal.find ("PEDAL"), 5, R"("cc64": [ { "beat": 0, "value": 127, "curve": "step" }, { "beat": 3, "value": 0 } ],)");
    without.replace (without.find ("PEDAL"), 5, "");
    const auto held = render (composition (withPedal), "pedal_down.wav");
    const auto free = render (composition (without), "pedal_up.wav");
    // 페달을 떼는 3박까지가 곡이고 꼬리 0.5초를 더해 3.5초입니다.
    CHECK_EQ (held.getNumSamples(), 168000);
    CHECK_EQ (free.getNumSamples(), 48000);
    CHECK (magnitude (held, 0.7, 0.95) > 20.0f * magnitude (free, 0.7, 0.95));
    CHECK (magnitude (held, 1.5, 2.5) > 1.0e-3f);
}

TEST (engine_dynamics_controls_gain_and_brightness)
{
    const auto reg = registryFile ("dyn_registry.json", R"("dyn": { "type": "synth", "preset": "strings",
        "controllers": { "cc1": "engine" }, "dynamics": { "gainDb": [-20, 0], "brightnessHz": [400, 18000] } })");
    const auto soft = render (tone ("dyn", R"("cc1": [ { "beat": 0, "value": 0 } ])"), "dyn_soft.wav", reg);
    const auto loud = render (tone ("dyn", R"("cc1": [ { "beat": 0, "value": 127 } ])"), "dyn_loud.wav", reg);
    const float ratio = magnitude (soft, 1.0, 3.0) / magnitude (loud, 1.0, 3.0);
    CHECK (ratio < 0.1f);   // -20 dB에 밝기 필터가 더 줄입니다.
    CHECK (ratio > 0.01f);
    // 밝기: 1차 차분의 에너지 비로 측정하면 여린 쪽은 고역이 훨씬 적습니다.
    auto brightness = [] (const juce::AudioBuffer<float>& b)
    {
        double e = 0.0, d = 0.0;
        for (int i = 48000; i < 144000; ++i)
        {
            const double x = b.getSample (0, i), dx = x - b.getSample (0, i - 1);
            e += x * x;
            d += dx * dx;
        }
        return d / e;
    };
    CHECK (brightness (soft) < 0.5 * brightness (loud));
}

TEST (keyswitches_are_sent_only_when_the_articulation_changes)
{
    const auto reg = registryFile ("ks_registry.json", R"("ks": { "type": "synth", "preset": "sine",
        "articulations": { "sustain": { "keyswitch": 24 }, "staccato": { "keyswitch": 25, "lengthFactor": 0.5 },
                           "marcato": { "program": 5, "cc": { "cc32": 3 }, "velocityOffset": 10 } } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    REQUIRE (d.ok());
    const auto* def = r.find ("ks");
    REQUIRE (def != nullptr);
    CHECK_EQ (def->profile.defaultArticulation, std::string ("sustain"));

    auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "K", "instrument": "ks", "notes": [
        { "pitch": 60, "startBeat": 0, "durationBeat": 1, "velocity": 80 },
        { "pitch": 62, "startBeat": 1, "durationBeat": 1, "velocity": 80 },
        { "pitch": 64, "startBeat": 2, "durationBeat": 1, "velocity": 80, "articulation": "staccato" },
        { "pitch": 65, "startBeat": 3, "durationBeat": 1, "velocity": 80, "articulation": "staccato" },
        { "pitch": 67, "startBeat": 4, "durationBeat": 1, "velocity": 80, "articulation": "marcato" },
        { "pitch": 69, "startBeat": 5, "durationBeat": 1, "velocity": 80, "articulation": "sustain" } ] } ] })");
    const TempoMap tempo (c.tempo);
    PerformanceContext pctx { tempo, 4.0, "K", 0, &def->profile, {} };
    const auto performed = perform (c.tracks[0].notes, ResolvedPerformance {}, pctx);
    CHECK_NEAR (performed[2].endSec - performed[2].startSec, 0.25, 1e-9);   // 스타카토는 절반 길이입니다.
    CHECK_EQ (performed[4].velocity, 90);
    const auto events = buildTrackEvents (performed, { tempo, 48000.0, *def, c.tracks[0] });

    std::vector<std::pair<int64_t, int>> keyswitches;
    int programs = 0, cc32 = 0;
    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& m = events[i].message;
        if (m.isNoteOn() && (m.getNoteNumber() == 24 || m.getNoteNumber() == 25))
        {
            keyswitches.push_back ({ events[i].sample, m.getNoteNumber() });
            // 키스위치 바로 뒤에 같은 샘플의 음표가 옵니다.
            REQUIRE (i + 1 < events.size());
            CHECK (events[i + 1].message.isNoteOn() && events[i + 1].sample == events[i].sample);
        }
        programs += m.isProgramChange() && m.getProgramChangeNumber() == 5 ? 1 : 0;
        cc32 += m.isController() && m.getControllerNumber() == 32 ? 1 : 0;
    }
    REQUIRE (keyswitches.size() == 3);   // sustain, staccato, sustain입니다. marcato는 키스위치가 없습니다.
    CHECK (keyswitches[0] == std::make_pair ((int64_t) 0, 24));
    CHECK (keyswitches[1] == std::make_pair ((int64_t) 48000, 25));
    CHECK (keyswitches[2] == std::make_pair ((int64_t) 120000, 24));
    CHECK_EQ (programs, 1);
    CHECK_EQ (cc32, 1);
}

TEST (articulation_delays_move_their_notes_and_the_keyswitch_follows)
{
    // 악기 정의에서 long은 250 ms, short는 50 ms 당깁니다. 트랙이 short를 덮어쓰고 트랙 지연을 더합니다.
    const auto reg = registryFile ("delay_registry.json", R"("dl": { "type": "synth", "preset": "sine",
        "articulations": { "long": { "keyswitch": 24, "delayMs": -250 }, "short": { "keyswitch": 25, "delayMs": -50 } } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    REQUIRE (d.ok());
    const auto* def = r.find ("dl");
    REQUIRE (def != nullptr);
    CHECK_EQ (def->profile.articulations.at ("long").delayMs, -250.0);

    auto onsets = [&] (const std::string& trackExtra)
    {
        auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "K", "instrument": "dl", )" + trackExtra + R"( "notes": [
            { "pitch": 60, "startBeat": 2, "durationBeat": 0.5, "velocity": 80, "articulation": "short" },
            { "pitch": 62, "startBeat": 2.25, "durationBeat": 1, "velocity": 80, "articulation": "long" } ] } ] })");
        const TempoMap tempo (c.tempo);
        PerformanceContext pctx { tempo, 4.0, "K", 0, &def->profile, {} };
        const auto performed = perform (c.tracks[0].notes, ResolvedPerformance {}, pctx);
        const auto events = buildTrackEvents (performed, { tempo, 48000.0, *def, c.tracks[0] });
        std::map<int, int64_t> on, off;
        std::vector<int> order;   // 노트 온의 순서(키스위치 포함)입니다.
        for (const auto& e : events)
        {
            if (e.message.isNoteOn())
            {
                on.emplace (e.message.getNoteNumber(), e.sample);
                order.push_back (e.message.getNoteNumber());
            }
            else if (e.message.isNoteOff())
                off[e.message.getNoteNumber()] = e.sample;
        }
        return std::make_tuple (on, off, order);
    };
    {
        auto [on, off, order] = onsets ("");
        CHECK_EQ (on[60], (int64_t) (1.0 * 48000 - 0.05 * 48000));     // 1.0초의 short가 50 ms 먼저 켜집니다.
        CHECK_EQ (on[62], (int64_t) (1.125 * 48000 - 0.25 * 48000));   // 1.125초의 long이 250 ms 먼저 켜지고 short보다 앞입니다.
        CHECK_EQ (off[62] - on[62], (int64_t) (0.5 * 48000));         // 길이는 그대로입니다.
        // 이동한 순서로 키스위치를 보냅니다. 순서는 long(24) 62, short(25) 60입니다.
        CHECK (order == std::vector<int> ({ 24, 62, 25, 60 }));
    }
    {
        auto [on, off, order] = onsets (R"("delayMs": -20, "articulationDelayMs": { "short": -100 },)");
        CHECK_EQ (on[60], (int64_t) (1.0 * 48000 - 0.12 * 48000));     // 트랙이 덮어쓴 short -100과 트랙 지연 -20입니다.
        CHECK_EQ (on[62], (int64_t) (1.125 * 48000 - 0.27 * 48000));
    }
    {
        // 건반마다의 표: 60은 표의 값이고 62는 표에 없으므로 가장 가까운 건반(63)의 값입니다.
        auto [on, off, order] = onsets (R"("articulationDelayMs": { "short": { "60": -10, "63": -40 }, "long": { "50": -100, "70": -300 } },)");
        CHECK_EQ (on[60], (int64_t) (1.0 * 48000 - 0.01 * 48000));
        CHECK_EQ (on[62], (int64_t) (1.125 * 48000 - 0.3 * 48000));     // long의 62는 거리 12 대 8로 70이 더 가깝습니다.
        CHECK_EQ (off[60] - on[60], (int64_t) (0.25 * 48000));          // 길이는 그대로입니다.
    }
    {
        // 건반 번호가 아닌 키는 오류입니다.
        const auto bad = mrtest::parse (R"({ "tempo": 120, "tracks": [ { "name": "K", "instrument": "dl",
            "articulationDelayMs": { "short": { "C4": -10 } }, "notes": [] } ] })");
        CHECK (! bad.diagnostics.ok());
    }
    // 악기에 없는 아티큘레이션 이름은 경고합니다.
    auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "K", "instrument": "dl", "articulationDelayMs": { "legato": -100 },
        "notes": [ { "pitch": 60, "startBeat": 0, "durationBeat": 1, "velocity": 80 } ] } ] })");
    Diagnostics check;
    checkTrackAgainstInstrument (c.tracks[0], *def, check);
    CHECK (check.ok() && ! check.warnings.empty());
}

TEST (articulation_and_controller_validation)
{
    const auto reg = registryFile ("art_registry.json", R"("ks": { "type": "synth", "preset": "sine",
        "articulations": { "sustain": { "keyswitch": 24 }, "staccato": { "keyswitch": 25 } } },
        "bad": { "type": "synth", "preset": "sine", "controllers": { "cc64": "engine" } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    CHECK (mrtest::hasError (d, reg.getFullPathName().toStdString() + ":$.instruments.bad.controllers.cc64", "cannot process"));

    auto c = composition (R"({ "tempo": 120, "tracks": [
        { "name": "A", "instrument": "ks", "notes": [ { "pitch": 60, "startBeat": 0, "durationBeat": 1, "velocity": 80, "articulation": "stacato" } ] },
        { "name": "B", "instrument": "synth.sine", "articulation": "pizzicato", "notes": [] } ] })");
    Diagnostics t;
    checkTrackAgainstInstrument (c.tracks[0], *r.find ("ks"), t);
    checkTrackAgainstInstrument (c.tracks[1], *r.find ("synth.sine"), t);
    bool suggested = false;
    for (const auto& e : t.errors)
        suggested = suggested || (e.path == "$.tracks[0].notes[0].articulation" && e.hint.find ("staccato") != std::string::npos);
    CHECK (suggested);
    CHECK (mrtest::hasError (t, "$.tracks[1].articulation", "has no articulations"));
}

TEST (sfz_routes_articulation_files_and_crossfades_layers)
{
    if (! sfzAvailable())
    {
        std::fprintf (stderr, "    skip: built without sfizz\n");
        return;
    }
    const auto reg = registryFile ("sfz_registry.json",
        R"("tone": { "type": "sfz", "file": ")" + fixture ("sfz/sine.sfz").getFullPathName().toStdString() + R"(",
             "articulations": { "sustain": {}, "high": { "file": ")" + fixture ("sfz/octave.sfz").getFullPathName().toStdString() + R"(" } } },
           "layered": { "type": "sfz", "file": ")" + fixture ("sfz/layers.sfz").getFullPathName().toStdString() + R"(",
             "dynamics": { "layers": [ 40, 110 ], "gainDb": [0, 0] } })");

    const auto routed = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "S", "instrument": "tone", "notes": [
        { "pitch": "A4", "startBeat": 0, "durationBeat": 1, "velocity": 100 },
        { "pitch": "A4", "startBeat": 1.5, "durationBeat": 1, "velocity": 100, "articulation": "high" } ] } ] })"), "sfz_routed.wav", reg);
    CHECK_NEAR (frequency (routed, 0.2, 0.9), 440.0, 1.5);
    CHECK_NEAR (frequency (routed, 1.7, 2.4), 880.0, 3.0);

    // 다이내믹스 오토메이션이 없으면 벨로시티가 층을 선택합니다.
    const auto byVelocity = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "L", "instrument": "layered", "notes": [
        { "pitch": "A4", "startBeat": 0, "durationBeat": 1, "velocity": 30 },
        { "pitch": "A4", "startBeat": 1.5, "durationBeat": 1, "velocity": 120 } ] } ] })"), "sfz_velocity.wav", reg);
    CHECK_NEAR (frequency (byVelocity, 0.2, 0.9), 440.0, 1.5);
    CHECK_NEAR (frequency (byVelocity, 1.7, 2.4), 440.0 * std::pow (2.0, 7.0 / 12.0), 2.5);

    // CC1 오토메이션이 있으면 두 층을 함께 울리고 CC1로 크로스페이드합니다.
    const auto faded = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "L", "instrument": "layered",
        "cc1": [ { "beat": 0, "value": 0 }, { "beat": 1, "value": 0 }, { "beat": 3, "value": 127 } ],
        "notes": [ { "pitch": "A4", "startBeat": 0, "durationBeat": 4, "velocity": 64 } ] } ] })"), "sfz_crossfade.wav", reg);
    CHECK_NEAR (frequency (faded, 0.2, 0.9), 440.0, 1.5);
    CHECK_NEAR (frequency (faded, 3.2, 3.9), 440.0 * std::pow (2.0, 7.0 / 12.0), 2.5);

    // 결정성을 확인합니다.
    const auto again = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "L", "instrument": "layered",
        "cc1": [ { "beat": 0, "value": 0 }, { "beat": 1, "value": 0 }, { "beat": 3, "value": 127 } ],
        "notes": [ { "pitch": "A4", "startBeat": 0, "durationBeat": 4, "velocity": 64 } ] } ] })"), "sfz_crossfade2.wav", reg);
    double maxDiff = 0.0;
    for (int i = 0; i < faded.getNumSamples(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (faded.getSample (0, i) - again.getSample (0, i)));
    CHECK (maxDiff == 0.0);

    // 리전 옵코드: CC102가 어택 시간을 늘리고 아티큘레이션이 CC102를 보냅니다.
    const auto soft = registryFile ("sfz_opcodes.json",
        R"("soft": { "type": "sfz", "file": ")" + fixture ("sfz/sine.sfz").getFullPathName().toStdString() + R"(",
             "sfzRegionOpcodes": "ampeg_attack_oncc102=1.0",
             "articulations": { "sustain": { "cc": { "cc102": 0 } }, "legato": { "cc": { "cc102": 127 } } } })");
    const auto attacks = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "S", "instrument": "soft", "notes": [
        { "pitch": "A4", "startBeat": 0, "durationBeat": 2, "velocity": 100, "articulation": "sustain" },
        { "pitch": "A4", "startBeat": 3, "durationBeat": 2, "velocity": 100, "articulation": "legato" } ] } ] })"), "sfz_attack.wav", soft);
    CHECK (magnitude (attacks, 0.05, 0.15) > 0.5f * magnitude (attacks, 1.0, 1.5));     // 어택 1ms: 처음부터 큽니다.
    CHECK (magnitude (attacks, 3.05, 3.15) < 0.25f * magnitude (attacks, 4.2, 4.7));    // 어택 1초: 천천히 커집니다.

    // #include로 들어오는 리전에도 옵코드가 붙습니다.
    const auto incl = registryFile ("sfz_include.json",
        R"("incl": { "type": "sfz", "file": ")" + fixture ("sfz/included.sfz").getFullPathName().toStdString() + R"(", "sfzRegionOpcodes": "ampeg_attack=1.0" })");
    const auto included = render (composition (R"({ "tempo": 60, "render": { "tailSeconds": 0.2 }, "tracks": [ { "name": "I", "instrument": "incl", "notes": [
        { "pitch": "A4", "startBeat": 0, "durationBeat": 2, "velocity": 100 } ] } ] })"), "sfz_include.wav", incl);
    CHECK (magnitude (included, 1.2, 1.7) > 0.01f);
    CHECK (magnitude (included, 0.05, 0.15) < 0.25f * magnitude (included, 1.2, 1.7));

    // 없는 SFZ 파일은 instrument 오류입니다.
    const auto missing = registryFile ("sfz_missing.json", R"("ghost": { "type": "sfz", "file": "nowhere/ghost.sfz" })");
    bool threw = false;
    try { render (tone ("ghost", {}), "sfz_missing.wav", missing); }
    catch (const Failure& f) { threw = std::string (f.what()).find ("SFZ file not found") != std::string::npos; }
    CHECK (threw);
}

TEST (vsco_strings_render_when_the_samples_are_present)
{
    const auto vsco = mrtest::sourceDir().getChildFile ("../external/vsco2-ce/ViolinEnsSusVib.sfz");
    if (! sfzAvailable() || ! vsco.existsAsFile())
    {
        std::fprintf (stderr, "    skip: VSCO 2 CE samples not present (./build.sh --samples)\n");
        return;
    }
    RenderOptions o;
    o.bitDepth = 32;
    o.output = mrtest::outputDir().getChildFile ("vsco_violins.wav");
    auto c = composition (R"({ "tempo": 72, "render": { "tailSeconds": 1 }, "tracks": [ { "name": "Vln", "instrument": "violins",
        "cc1": [ { "beat": 0, "value": 30 }, { "beat": 4, "value": 110 } ],
        "notes": [ { "pitch": "E4", "startBeat": 0, "durationBeat": 4, "velocity": 70 }, { "pitch": "B4", "startBeat": 0, "durationBeat": 4, "velocity": 70 } ] } ] })");
    const auto report = renderComposition (c, o);
    CHECK_EQ (report.tracks[0].description, std::string ("sfz:violins"));
    CHECK (report.stats.peakDb > -40.0);
    // 크레셴도: 끝이 처음보다 큽니다.
    const auto b = readAudioFile (o.output).buffer;
    CHECK (b.getRMSLevel (0, (int) (2.6 * 48000), 24000) > 2.0f * b.getRMSLevel (0, (int) (0.4 * 48000), 24000));
}

TEST (legato_lanes_alternate_joined_notes_and_crossfade_at_the_beat)
{
    // long은 200 ms 먼저 켭니다. 레가토 레인은 둘이고 전환은 80 ms이며 다음 음표를 100 ms 더 먼저 켭니다.
    const auto reg = registryFile ("legato_registry.json", R"("lg": { "type": "synth", "preset": "sine",
        "articulations": { "long": { "keyswitch": 24, "delayMs": -200 }, "short": { "keyswitch": 25 } } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    REQUIRE (d.ok());
    const auto* def = r.find ("lg");
    REQUIRE (def != nullptr);

    const std::string notes = R"("notes": [
        { "pitch": 60, "startBeat": 2, "durationBeat": 1, "velocity": 80 },
        { "pitch": 64, "startBeat": 3, "durationBeat": 1, "velocity": 80 },
        { "pitch": 64, "startBeat": 4, "durationBeat": 1, "velocity": 80 },
        { "pitch": 67, "startBeat": 6, "durationBeat": 1, "velocity": 80 },
        { "pitch": 65, "startBeat": 7, "durationBeat": 1, "velocity": 80, "articulation": "short" } ])";
    auto build = [&] (const std::string& legato, LaneGains& gains)
    {
        auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", )" + legato + notes + R"( } ] })");
        const TempoMap tempo (c.tempo);
        PerformanceContext pctx { tempo, 4.0, "L", 0, &def->profile, {} };
        const auto performed = perform (c.tracks[0].notes, ResolvedPerformance {}, pctx);
        EventBuildContext ectx { tempo, 48000.0, *def, c.tracks[0] };
        ectx.laneGains = &gains;
        return std::make_pair (c, buildTrackEvents (performed, ectx));
    };
    struct Seen { int channel; int64_t on = -1, off = -1, heard = -1; };
    auto collect = [] (const std::vector<ScheduledEvent>& events)
    {
        std::vector<Seen> seen;   // 시작 순서이고 키스위치는 제외합니다.
        std::vector<std::pair<int, int64_t>> keyswitches;
        for (const auto& e : events)
        {
            const int key = e.message.getNoteNumber();
            if (e.message.isNoteOn() && (key == 24 || key == 25))
                keyswitches.push_back ({ e.message.getChannel(), e.sample });
            else if (e.message.isNoteOn())
                seen.push_back ({ e.message.getChannel(), e.sample, -1, e.heard });
            else if (e.message.isNoteOff() && key != 24 && key != 25)
                for (auto& s : seen)
                    if (s.off < 0 && s.channel == e.message.getChannel())
                    {
                        s.off = e.sample;
                        break;
                    }
        }
        return std::make_pair (seen, keyswitches);
    };
    auto sec = [] (double s) { return (int64_t) std::llround (s * 48000.0); };

    LaneGains gains;
    auto [c, events] = build (R"("legato": { "lanes": 2, "fadeMs": 80, "preMs": 100 },)", gains);
    CHECK_EQ (c.tracks[0].legato.lanes, 2);
    CHECK_EQ (legatoLanes (c.tracks[0], *def), 2);
    auto [seen, keyswitches] = collect (events);
    REQUIRE (seen.size() == 5);
    // 60: 레인 1의 1.0초 음표를 200 ms 먼저 켜고 64와의 전환 끝(1.54초)까지 울립니다.
    CHECK_EQ (seen[0].channel, 1);
    CHECK_EQ (seen[0].on, sec (0.8));
    CHECK_EQ (seen[0].off, sec (1.54));
    // 64: 연결한 음표는 레인 2에서 300 ms 먼저(1.2초) 켜고 전환 머리(1.46초)부터 들립니다.
    CHECK_EQ (seen[1].channel, 2);
    CHECK_EQ (seen[1].on, sec (1.2));
    CHECK_EQ (seen[1].heard, sec (1.46));
    CHECK (std::abs (seen[1].off - sec (1.8)) <= sec (0.002));   // 같은 음높이로 다시 칠 음표 앞에서 연주 처리가 길이를 조금 줄입니다.
    // 같은 음높이로 다시 치는 64는 연결하지 않고 꼬리가 먼저 잦아든 레인 1에서 머리를 칩니다.
    CHECK_EQ (seen[2].channel, 1);
    CHECK_EQ (seen[2].on, sec (1.8));
    CHECK_EQ (seen[2].heard, (int64_t) -1);
    // 쉼 뒤의 67과 연결하지 않는 아티큘레이션의 65도 머리를 칩니다.
    CHECK_EQ (seen[3].heard, (int64_t) -1);
    CHECK_EQ (seen[4].heard, (int64_t) -1);
    // 키스위치는 레인마다 따로 셉니다.
    CHECK (std::count_if (keyswitches.begin(), keyswitches.end(), [] (const auto& k) { return k.first == 2; }) >= 1);
    CHECK_EQ (keyswitches[0].first, 1);
    CHECK_EQ (keyswitches[0].second, sec (0.8));

    // 레인 게인: 1.5초를 가운데로 80 ms에 걸쳐 등전력으로 전환하고 레인 1은 다시 치는 음표에서 엽니다.
    REQUIRE (gains.lanes.size() == 2);
    CHECK_NEAR (gains.at (0, sec (1.3)), 1.0, 1e-6);
    CHECK_NEAR (gains.at (1, sec (1.3)), 0.0, 1e-6);
    CHECK_NEAR (gains.at (0, sec (1.5)), std::sqrt (0.5), 1e-3);
    CHECK_NEAR (gains.at (1, sec (1.5)), std::sqrt (0.5), 1e-3);
    for (double t = 1.46; t <= 1.54; t += 0.005)
    {
        const double a = gains.at (0, sec (t)), b = gains.at (1, sec (t));
        CHECK_NEAR (a * a + b * b, 1.0, 0.02);
    }
    CHECK_NEAR (gains.at (0, sec (1.6)), 0.0, 1e-6);
    CHECK_NEAR (gains.at (1, sec (1.6)), 1.0, 1e-6);
    CHECK_NEAR (gains.at (0, sec (1.9)), 1.0, 1e-6);

    // 끄면 모두 채널 1이고 게인이 없습니다.
    LaneGains none;
    auto [plainSong, plainEvents] = build ("", none);
    CHECK_EQ (legatoLanes (plainSong.tracks[0], *def), 0);
    for (const auto& e : plainEvents)
        CHECK_EQ (e.message.getChannel(), 1);
    CHECK (none.empty());

    // 사용법: true는 레인 둘이고 레인은 2..4이며 모르는 필드는 경고합니다.
    CHECK_EQ (composition (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", "legato": true, "notes": [] } ] })").tracks[0].legato.lanes, 2);
    CHECK (! mrtest::parse (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", "legato": { "lanes": 5 }, "notes": [] } ] })").diagnostics.ok());
    CHECK (! mrtest::parse (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", "legato": 2, "notes": [] } ] })").diagnostics.ok());
    const auto typo = mrtest::parse (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", "legato": { "fade": 50 }, "notes": [] } ] })");
    CHECK (mrtest::hasWarning (typo.diagnostics, "$.tracks[0].legato.fade", "fadeMs"));
    // 채널을 따로 사용하는 트랙은 레인을 생성하지 않습니다.
    CHECK_EQ (legatoLanes (composition (R"({ "tempo": 120, "tracks": [ { "name": "L", "instrument": "lg", "legato": true,
        "notes": [ { "pitch": 60, "startBeat": 0, "durationBeat": 1, "velocity": 80, "channel": 2 } ] } ] })").tracks[0], *def), 0);
}

TEST (legato_lanes_join_moving_voices_while_a_common_tone_holds)
{
    const auto reg = registryFile ("legato_held_registry.json", R"("lg": { "type": "synth", "preset": "sine",
        "articulations": { "long": { "delayMs": -200 } } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    REQUIRE (d.ok());
    const auto* def = r.find ("lg");
    auto plan = [&] (const std::string& legato, const std::string& notes, LaneGains& gains)
    {
        auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "P", "instrument": "lg", "legato": )" + legato + R"(, "notes": [ )" + notes + " ] } ] }");
        const TempoMap tempo (c.tempo);
        PerformanceContext pctx { tempo, 4.0, "P", 0, &def->profile, {} };
        const auto performed = perform (c.tracks[0].notes, ResolvedPerformance {}, pctx);
        EventBuildContext ectx { tempo, 48000.0, *def, c.tracks[0] };
        ectx.laneGains = &gains;
        struct Seen { int channel = 0; int64_t on = 0, off = 0, heard = -1; };
        std::map<int, Seen> seen;
        for (const auto& e : buildTrackEvents (performed, ectx))
        {
            auto& s = seen[e.message.getNoteNumber()];
            if (e.message.isNoteOn())
            {
                s.channel = e.message.getChannel();
                s.on = e.sample;
                s.heard = e.heard;
            }
            else if (e.message.isNoteOff())
                s.off = e.sample;
        }
        return seen;
    };
    auto sec = [] (double s) { return (int64_t) std::llround (s * 48000.0); };
    auto note = [] (int pitch, double start, double length)
    {
        return R"({ "pitch": )" + std::to_string (pitch) + R"(, "startBeat": )" + std::to_string (start) + R"(, "durationBeat": )" + std::to_string (length)
               + R"(, "velocity": 80 })";
    };

    // 패드: C4를 유지한 채 E4 G4가 F4 A4로(1.5초) 이동하고 이어서 셋이 함께 B3 D4 G4로(2.5초) 이동합니다.
    LaneGains gains;
    auto seen = plan (R"({ "lanes": 3, "fadeMs": 80, "preMs": 100 })",
                      note (60, 2, 3) + "," + note (64, 2, 1) + "," + note (67, 2, 1) + "," + note (65, 3, 2) + "," + note (69, 3, 2) + ","
                          + note (59, 5, 1) + "," + note (62, 5, 1) + "," + note (67, 5, 1),
                      gains);
    CHECK (seen[60].channel != seen[64].channel);     // 끝이 다른 머리는 다른 레인입니다.
    CHECK_EQ (seen[64].channel, seen[67].channel);    // 함께 시작해 함께 끝나는 화음은 한 레인입니다.
    CHECK_EQ (seen[65].channel, seen[69].channel);    // 함께 움직이는 성부는 새 레인 하나에서 울립니다.
    CHECK (seen[65].channel != seen[60].channel && seen[65].channel != seen[64].channel);
    CHECK_EQ (seen[65].heard, sec (1.46));
    CHECK_NEAR (gains.at ((size_t) seen[64].channel - 1, sec (1.6)), 0.0, 1e-6);
    CHECK_NEAR (gains.at ((size_t) seen[60].channel - 1, sec (1.6)), 1.0, 1e-6);   // 유지한 C4의 레인은 그대로입니다.
    CHECK (seen[59].heard > 0 && seen[62].heard > 0);
    CHECK_EQ (seen[59].channel, seen[62].channel);
    CHECK_NEAR (gains.at ((size_t) seen[59].channel - 1, sec (2.6)), 1.0, 1e-6);

    // 레인이 모자라 G4가 유지한 C3과 한 레인에 놓이면 그 레인을 닫지 않고 G4만 박까지 늘입니다.
    LaneGains shared;
    seen = plan (R"({ "lanes": 2, "fadeMs": 80, "preMs": 100 })",
                 note (48, 2, 4) + "," + note (64, 2, 1) + "," + note (67, 2, 2) + "," + note (65, 3, 0.25) + "," + note (69, 4, 2), shared);
    CHECK_EQ (seen[67].channel, seen[48].channel);
    CHECK (seen[69].channel != seen[67].channel);
    CHECK_EQ (seen[69].heard, sec (1.96));
    CHECK_EQ (seen[67].off, sec (2.0));
    CHECK_NEAR (shared.at ((size_t) seen[48].channel - 1, sec (2.1)), 1.0, 1e-6);
}

TEST (legato_lanes_keep_a_voice_that_enters_with_a_joined_voice_audible)
{
    const auto reg = registryFile ("legato_enter_registry.json", R"("lg": { "type": "synth", "preset": "sine",
        "articulations": { "long": { "delayMs": -200 } } })");
    Registry r;
    Diagnostics d;
    r.addFile (reg, d);
    REQUIRE (d.ok());
    const auto* def = r.find ("lg");
    // F4 E4 D4 C4로 이어지는 선율(C4는 첫 레인을 닫으며 둘째 레인에서 열립니다)에 C4와 함께 12 ms 늦게 G3이 새로 들어오고 쉼 뒤에 A3이 옵니다.
    auto c = composition (R"({ "tempo": 120, "tracks": [ { "name": "P", "instrument": "lg", "legato": { "lanes": 2, "fadeMs": 80, "preMs": 100 }, "notes": [
        { "pitch": 65, "startBeat": 2, "durationBeat": 2, "velocity": 80 },
        { "pitch": 64, "startBeat": 4, "durationBeat": 2, "velocity": 80 },
        { "pitch": 62, "startBeat": 6, "durationBeat": 2, "velocity": 80 },
        { "pitch": 60, "startBeat": 8, "durationBeat": 2, "velocity": 80 },
        { "pitch": 55, "startBeat": 8.024, "durationBeat": 1.976, "velocity": 80 },
        { "pitch": 57, "startBeat": 10.5, "durationBeat": 1.5, "velocity": 80 } ] } ] })");
    const TempoMap tempo (c.tempo);
    PerformanceContext pctx { tempo, 4.0, "P", 0, &def->profile, {} };
    const auto performed = perform (c.tracks[0].notes, ResolvedPerformance {}, pctx);
    LaneGains gains;
    EventBuildContext ectx { tempo, 48000.0, *def, c.tracks[0] };
    ectx.laneGains = &gains;
    std::map<int, std::pair<int, int64_t>> heard;   // 건반에서 (레인, 들리기 시작하는 샘플)로의 표입니다.
    std::map<int, int64_t> off;
    for (const auto& e : buildTrackEvents (performed, ectx))
    {
        if (e.message.isNoteOn())
            heard[e.message.getNoteNumber()] = { e.message.getChannel() - 1, e.heard >= 0 ? e.heard : e.sample };
        else if (e.message.isNoteOff())
            off[e.message.getNoteNumber()] = e.sample;
    }
    REQUIRE (heard.size() == 6);
    CHECK_EQ (heard[60].first, 1);                 // 이어진 선율이 첫 레인을 닫는 위치입니다.
    for (const auto& [key, h] : heard)
    {
        // 들리기 시작한 뒤 0.1초부터 끝나기 0.1초 앞까지 그 레인이 열려 있습니다.
        for (int64_t s = h.second + 4800; s < off[key] - 4800; s += 480)
            if (gains.at ((size_t) h.first, s) < 0.99f)
            {
                CHECK_EQ (std::string ("muted ") + std::to_string (key), std::string ());
                break;
            }
    }
    CHECK_EQ (heard[55].first, heard[60].first);   // 함께 들어오는 새 성부는 이어진 음표가 열리는 레인에 놓입니다.
}
