#include "rendering/EventBuilder.h"

#include "instruments/SfzInstrument.h"
#include "instruments/SimpleSynth.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace mr
{

std::string resolveArticulation (const std::string& noteArticulation, const TrackSpec& track, const InstrumentProfile& profile)
{
    if (! noteArticulation.empty())
        return noteArticulation;
    if (! track.articulation.empty())
        return track.articulation;
    return profile.defaultArticulation;
}

void checkTrackAgainstInstrument (const TrackSpec& t, const InstrumentDef& def, Diagnostics& d)
{
    const auto& p = def.profile;
    std::vector<std::string> names;
    for (const auto& [n, a] : p.articulations)
        names.push_back (n);

    auto check = [&] (const std::string& art, const std::string& path)
    {
        if (art.empty())
            return;
        if (p.articulations.empty())
        {
            d.error (path, "instrument '" + def.name + "' has no articulations", "define them in the instrument registry");
            return;
        }
        if (p.articulations.count (art) == 0)
        {
            const auto s = closestMatch (art, names);
            d.error (path, "instrument '" + def.name + "' has no articulation '" + art + "'",
                     s.empty() ? "available: " + juce::StringArray ([&] { juce::StringArray a; for (auto& n : names) a.add (n); return a; }()).joinIntoString (", ").toStdString()
                               : "did you mean '" + s + "'?");
        }
        else if (def.type == "sfz" && def.file == juce::File() && p.articulations.at (art).file == juce::File())
            d.error (path, "articulation '" + art + "' has no SFZ file and the instrument has no default file");
    };
    check (t.articulation, t.path + ".articulation");
    for (size_t i = 0; i < t.notes.size(); ++i)
        check (t.notes[i].articulation, t.path + ".notes[" + std::to_string (i) + "].articulation");
    if (def.type == "sfz" && def.file == juce::File() && t.articulation.empty() && p.defaultArticulation.empty())
        d.error (t.path, "instrument '" + def.name + "' needs an articulation (it has no default file)");

    // 내장 신스의 값은 그 프리셋의 엔진이 사용하는 값만 소리를 변경합니다. 북의 tune은 패드에, bendRange는 pluck에 사용하지 않습니다.
    if (def.type == "synth" && ! t.synth.empty())
    {
        const auto params = synthParameters (def.preset);
        std::string list;
        for (const auto& p : params)
            list += (list.empty() ? "" : ", ") + p.key;
        if (! params.empty())
            for (const auto& [key, value] : t.synth)
                if (std::none_of (params.begin(), params.end(), [&key] (const ParameterInfo& p) { return p.key == key; }))
                    d.warning (t.path + ".synth." + key, "'" + key + "' has no effect on " + def.name, "it takes: " + list);
    }

    for (const auto& [name, ms] : t.articulationDelayMs)
        if (p.articulations.find (name) == p.articulations.end())
            d.warning (t.path + ".articulationDelayMs." + name, "instrument '" + def.name + "' has no articulation '" + name + "'");

    for (const auto& [id, lane] : t.automation)
    {
        if (id >= 128)
            continue;
        const auto mode = p.modeFor (id, def.type);
        if (mode == ControllerMode::ignore)
            d.warning (t.path + "." + controllerName (id), "instrument '" + def.name + "' ignores " + controllerName (id));
        if ((mode == ControllerMode::engine || mode == ControllerMode::both) && ! engineCanHandle (id, p))
            d.error (t.path + "." + controllerName (id), "the engine cannot process " + controllerName (id));
    }
}

int legatoLanes (const TrackSpec& track, const InstrumentDef& def)
{
    if (! track.legato.enabled())
        return 0;
    if (def.type != "vst3" && def.type != "au" && def.type != "synth")
        return 0;
    if (std::any_of (track.notes.begin(), track.notes.end(), [] (const Note& n) { return n.channel != 1; }))
        return 0;
    return track.legato.lanes;
}

namespace
{

/**
 * 레가토 연결의 계획입니다.
 *
 * 음마다 레인과 켜고 끄는 시각을 담고 레인마다의 게인은 따로 계산합니다.
 * 초는 트랙 지연을 적용하기 전의 곡 시간입니다.
 */
struct LegatoPlan
{
    std::vector<int> lane;
    std::vector<double> on, off, heard;

    /**
     * 연결한 앞 음
     *
     * 없으면 -1입니다.
     */
    std::vector<int> joinedFrom;
};

struct LaneRamp
{
    size_t lane;
    double from, to;
    float target;
};

LegatoPlan planLegato (const std::vector<PerformedNote>& notes, const std::vector<double>& delays, int lanes, const LegatoSettings& settings,
                       const InstrumentProfile& profile, std::vector<LaneRamp>& ramps)
{
    const size_t count = notes.size();
    const double fade = settings.fadeMs / 1000.0, pre = settings.preMs / 1000.0, gap = settings.gapMs / 1000.0;
    constexpr double sameTime = 0.04;    // 같은 시각으로 간주하는 차이입니다. 화음과 휴머나이즈로 흔들린 시작과 끝에 사용합니다.
    constexpr double guard = 0.3;        // 레인을 다시 열기 전에 끝난 음의 꼬리가 잦아드는 시간입니다.
    constexpr double edge = 0.005;       // 새로 치는 음의 레인을 열거나 쉬는 레인을 닫는 시간입니다.

    std::set<std::string> joinable (settings.articulations.begin(), settings.articulations.end());
    if (joinable.empty() && ! profile.defaultArticulation.empty())
        joinable.insert (profile.defaultArticulation);
    auto canJoin = [&] (const PerformedNote& n) { return joinable.empty() || joinable.count (n.articulation) > 0; };

    LegatoPlan plan;
    plan.lane.assign (count, 0);
    plan.joinedFrom.assign (count, -1);
    plan.on.resize (count);
    plan.off.resize (count);
    plan.heard.assign (count, -1.0);
    for (size_t i = 0; i < count; ++i)
    {
        plan.on[i] = notes[i].startSec + delays[i];
        plan.off[i] = notes[i].endSec + delays[i];
    }

    std::vector<size_t> order (count);
    for (size_t i = 0; i < count; ++i)
        order[i] = i;
    std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return notes[a].startSec < notes[b].startSec; });

    // 앞 음을 짝짓습니다. 끝이 이 음의 시작 주변 gap 안이고 음높이가 다른 음 가운데 음높이가 가장 가까운 음을 선택합니다.
    // 같은 음높이의 음이 그 위치에서 끝나면 다시 치는 음이므로 연결하지 않습니다.
    std::vector<int> successor (count, -1);
    for (const size_t n : order)
    {
        const auto& note = notes[n];
        if (! canJoin (note) || note.endSec - note.startSec <= fade)
            continue;
        int best = -1;
        bool repeated = false;
        for (size_t p = 0; p < count; ++p)
        {
            const auto& prev = notes[p];
            if (p == n || prev.startSec >= note.startSec - fade || std::abs (prev.endSec - note.startSec) > gap)
                continue;
            if (prev.pitch == note.pitch)
            {
                repeated = true;
                continue;
            }
            if (! canJoin (prev) || successor[p] >= 0)
                continue;
            if (best < 0 || std::abs (prev.pitch - note.pitch) < std::abs (notes[(size_t) best].pitch - note.pitch))
                best = (int) p;
        }
        if (best >= 0 && ! repeated)
        {
            plan.joinedFrom[n] = best;
            successor[(size_t) best] = (int) n;
        }
    }

    // 레인의 상태입니다. 배정한 음, 가장 늦은 음 끔, 게인이 0으로 닫혔는지를 기록합니다.
    std::vector<std::vector<size_t>> members ((size_t) lanes);
    std::vector<double> lastOff ((size_t) lanes, -1.0e9);
    std::vector<bool> closed ((size_t) lanes, false);
    std::vector<double> closeEnd ((size_t) lanes, -1.0e9);   // 닫는 전환이 끝나는 시각입니다. 그 앞에 연 머리는 닫는 게인에 덮입니다.
    std::vector<double> silentUntil ((size_t) lanes, -1.0e9);  // 미리 켠 음이 기다리는 레인이 열리기 시작하는 시각입니다.
    auto soundingAt = [&] (size_t lane, double at)
    {
        std::vector<size_t> out;
        for (const size_t m : members[lane])
            if (plan.off[m] > at)
                out.push_back (m);
        return out;
    };
    auto place = [&] (size_t n, size_t lane)
    {
        plan.lane[n] = (int) lane;
        members[lane].push_back (n);
        lastOff[lane] = std::max (lastOff[lane], plan.off[n]);
    };
    auto placeHead = [&] (size_t n)
    {
        // 새로 치는 음의 레인을 선택합니다.
        // 같이 시작하는 음이 있으면 그 레인을 사용합니다. 새로 치는 음끼리는 같이 끝나는 화음이고 연결된 음이면 그 음이 열리는 레인입니다.
        // 그렇지 않으면 꼬리가 가장 먼저 잦아든 쉬는 레인을 사용하고 그런 레인도 없으면 노트 온 상태인 음표가 가장 적은 레인을 사용합니다.
        // 닫는 중인 레인은 피합니다.
        const double on = plan.on[n];
        int lane = -1;
        for (int l = 0; l < lanes && lane < 0; ++l)
            for (const size_t m : members[(size_t) l])
            {
                if (std::abs (notes[m].startSec - notes[n].startSec) >= sameTime)
                    continue;
                const bool joinedMate = plan.joinedFrom[m] >= 0;
                if (joinedMate || (std::abs (notes[m].endSec - notes[n].endSec) < sameTime && std::abs (plan.on[m] - on) < sameTime))
                {
                    lane = l;
                    if (joinedMate)
                        plan.heard[n] = plan.heard[m];
                    break;
                }
            }
        auto settled = [&] (int l) { return closeEnd[(size_t) l] <= on - edge; };
        auto open = [&] (int l) { return settled (l) && silentUntil[(size_t) l] <= on; };
        if (lane < 0)
        {
            double earliest = 1.0e18;
            for (int l = 0; l < lanes; ++l)
                if (open (l) && soundingAt ((size_t) l, on).empty() && lastOff[(size_t) l] < earliest)
                {
                    earliest = lastOff[(size_t) l];
                    lane = l;
                }
        }
        for (int pass = 0; pass < 3 && lane < 0; ++pass)
        {
            size_t fewest = SIZE_MAX;
            for (int l = 0; l < lanes; ++l)
                if (pass == 2 || (pass == 1 ? settled (l) : open (l)))
                    if (const auto s = soundingAt ((size_t) l, on).size(); s < fewest)
                    {
                        fewest = s;
                        lane = l;
                    }
        }
        if (silentUntil[(size_t) lane] > on && plan.heard[n] < 0)
            plan.heard[n] = silentUntil[(size_t) lane];
        if (closed[(size_t) lane])
        {
            // 닫는 전환이 아직 끝나지 않았으면 끝난 뒤에 엽니다.
            const double at = std::max (on, closeEnd[(size_t) lane] + edge);
            ramps.push_back ({ (size_t) lane, at - edge, at, 1.0f });
            closed[(size_t) lane] = false;
        }
        place (n, (size_t) lane);
    };

    for (const size_t n : order)
    {
        const int p = plan.joinedFrom[n];
        if (p < 0)
        {
            placeHead (n);
            continue;
        }
        const size_t from = (size_t) plan.lane[(size_t) p];
        const double t = notes[n].startSec;   // 들리는 시각입니다.
        const double fadeStart = t - fade * 0.5, fadeEnd = t + fade * 0.5;
        const double latestOn = std::min (plan.on[n], fadeStart - 0.01);
        const double wantOn = std::min (plan.on[n] - pre, latestOn);

        // 앞 음의 레인을 닫을 수 있는지 판단합니다. 전환 뒤에도 울리는 음이 모두 지금 끝나는 음이어야 합니다.
        // 붙든 공통음이 같은 레인에 있어 닫지 못하면 앞 음만 박까지 늘입니다.
        bool canClose = true;
        for (const size_t m : soundingAt (from, fadeStart))
            if (std::abs (notes[m].endSec - notes[(size_t) p].endSec) > gap)
                canClose = false;

        // 다음 음의 레인을 선택합니다.
        // 화음이면 같은 전환에서 이미 연 레인을 사용하고 아니면 제때 켤 수 있는 레인 가운데 가장 일찍 켤 수 있는 레인을 사용합니다.
        // 닫힌 레인은 꼬리가 들리지 않으므로 앞 음이 끝난 뒤 곧 켭니다. 다만 여는 시각까지 꼬리가 잦아들어야 합니다.
        // 열린 레인은 꼬리가 잦아든 뒤에 닫고 켭니다.
        int lane = -1;
        double on = wantOn;
        bool chord = false;
        for (int l = 0; l < lanes && lane < 0; ++l)
            if ((size_t) l != from)
                for (const size_t m : members[(size_t) l])
                    if (plan.joinedFrom[m] >= 0 && std::abs (notes[m].startSec - t) < sameTime && std::abs (notes[m].endSec - notes[n].endSec) < sameTime
                        && std::abs (plan.heard[m] - fadeStart) < sameTime)
                    {
                        lane = l;
                        on = plan.on[m];
                        chord = true;
                    }
        if (lane < 0)
        {
            double earliest = 1.0e18;
            for (int l = 0; l < lanes; ++l)
            {
                if ((size_t) l == from)
                    continue;
                const double last = lastOff[(size_t) l];
                const double ready = closed[(size_t) l] ? last : last + guard;
                if (last + guard <= fadeStart && ready <= latestOn && ready < earliest)
                {
                    earliest = ready;
                    lane = l;
                }
            }
            if (lane >= 0)
                on = std::max (wantOn, earliest);
        }
        if (lane < 0)
        {
            plan.joinedFrom[n] = -1;
            successor[(size_t) p] = -1;
            placeHead (n);
            continue;
        }

        if (canClose)
        {
            // 앞 음은 전환이 끝날 때까지 울리고 그 레인은 전환하는 동안 닫힙니다.
            for (const size_t m : soundingAt (from, fadeStart))
                plan.off[m] = std::max (plan.off[m], fadeEnd);
            plan.off[(size_t) p] = std::max (plan.off[(size_t) p], fadeEnd);
            lastOff[from] = std::max (lastOff[from], fadeEnd);
            ramps.push_back ({ from, fadeStart, fadeEnd, 0.0f });
            closed[from] = true;
            closeEnd[from] = fadeEnd;
        }
        else
        {
            plan.off[(size_t) p] = std::max (plan.off[(size_t) p], t);
            lastOff[from] = std::max (lastOff[from], t);
        }

        // 다음 음은 닫힌 레인에서 켜고 전환하는 동안 레인을 엽니다.
        if (! chord)
        {
            if (! closed[(size_t) lane])
                ramps.push_back ({ (size_t) lane, on - edge, on, 0.0f });
            ramps.push_back ({ (size_t) lane, fadeStart, fadeEnd, 1.0f });
            closed[(size_t) lane] = false;
            silentUntil[(size_t) lane] = fadeStart;
        }
        plan.on[n] = on;
        plan.heard[n] = fadeStart;
        place (n, (size_t) lane);
    }
    return plan;
}

} // namespace

std::vector<ScheduledEvent> buildTrackEvents (const std::vector<PerformedNote>& notes, const EventBuildContext& ctx)
{
    std::vector<ScheduledEvent> events;
    size_t order = 0;
    const auto& def = ctx.instrument;
    const auto& profile = def.profile;
    const double sr = ctx.sampleRate;
    auto toSample = [sr] (double seconds) { return (int64_t) std::llround (seconds * sr); };
    auto push = [&] (int64_t sample, int priority, const juce::MidiMessage& m) { events.push_back ({ sample, priority, order++, m }); };

    // ---- 음과 아티큘레이션 ----
    // 아티큘레이션 지연은 음의 시작과 끝을 함께 이동합니다. 트랙의 articulationDelayMs가 악기 정의를 덮어씁니다.
    // 키스위치는 이동한 순서로 결정합니다.
    std::vector<double> delays (notes.size(), 0.0);
    bool anyShift = false;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        double ms = 0.0;
        if (auto it = ctx.track.articulationDelayMs.find (n.articulation); it != ctx.track.articulationDelayMs.end())
            ms = it->second.at (n.pitch);
        else if (auto a = profile.articulations.find (n.articulation); a != profile.articulations.end())
            ms = a->second.delayMs;
        delays[i] = ms / 1000.0;
        anyShift = anyShift || ms != 0.0;
    }
    // 레가토 레인에서는 연결한 음을 쉬는 레인에서 미리 켜고 앞 음은 전환이 끝날 때까지 둡니다. 채널은 레인 + 1입니다.
    const int lanes = legatoLanes (ctx.track, def);
    LegatoPlan plan;
    std::vector<LaneRamp> ramps;
    if (lanes > 0)
        plan = planLegato (notes, delays, lanes, ctx.track.legato, profile, ramps);
    struct Placed
    {
        PerformedNote note;
        double heard = -1.0;
        double due = -1.0;   // 앞당겨 켰으면 들려야 하는 시각입니다.
    };
    std::vector<Placed> shifted;
    shifted.reserve (notes.size());
    for (size_t i = 0; i < notes.size(); ++i)
    {
        Placed p { notes[i], -1.0, -1.0 };
        if (lanes > 0)
        {
            p.note.startSec = plan.on[i];
            p.note.endSec = plan.off[i];
            p.note.channel = plan.lane[i] + 1;
            p.heard = plan.heard[i];
        }
        else
        {
            p.note.startSec += delays[i];
            p.note.endSec += delays[i];
        }
        if (const double due = p.heard >= 0.0 ? p.heard : notes[i].startSec; due > p.note.startSec)
            p.due = due;
        shifted.push_back (p);
    }
    if (anyShift || lanes > 0)
        std::stable_sort (shifted.begin(), shifted.end(), [] (const Placed& a, const Placed& b) { return a.note.startSec < b.note.startSec; });
    std::map<int, std::string> currentKeyswitch;   // 레인마다 하나이고 레인이 없으면 하나입니다.
    std::string currentProgram, currentCcs;
    for (const auto& placed : shifted)
    {
        const auto& n = placed.note;
        const int64_t on = toSample (n.startSec);
        const int64_t off = std::max (on + 1, toSample (n.endSec));
        int channel = n.channel;
        auto& keyswitch = currentKeyswitch[lanes > 0 ? channel : 0];
        const ArticulationDef* art = nullptr;
        if (! n.articulation.empty())
            if (auto it = profile.articulations.find (n.articulation); it != profile.articulations.end())
                art = &it->second;
        if (art != nullptr)
        {
            if (art->keyswitch && keyswitch != art->name)
            {
                push (on, 2, juce::MidiMessage::noteOn (channel, *art->keyswitch, (juce::uint8) art->keyswitchVelocity));
                push (on + std::max<int64_t> (1, toSample (0.001)), 1, juce::MidiMessage::noteOff (channel, *art->keyswitch));
                keyswitch = art->name;
            }
            if (art->program && currentProgram != art->name)
            {
                push (on, 0, juce::MidiMessage::programChange (channel, *art->program));
                currentProgram = art->name;
            }
            if (! art->ccs.empty() && currentCcs != art->name)
            {
                for (const auto& [cc, value] : art->ccs)
                    push (on, 0, juce::MidiMessage::controllerEvent (channel, cc, value));
                currentCcs = art->name;
            }
            if (def.type == "sfz")
                if (int ch = sfzChannelFor (def, art->name); ch > 0)
                    channel = ch;
        }
        push (on, 3, juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) n.velocity));
        if (placed.heard >= 0.0)
            events.back().heard = toSample (placed.heard);
        if (placed.due >= 0.0)
            events.back().due = toSample (placed.due);
        push (off, 1, juce::MidiMessage::noteOff (channel, n.pitch));
    }
    if (lanes > 0 && ctx.laneGains != nullptr)
    {
        ctx.laneGains->lanes.assign ((size_t) lanes, {});
        std::stable_sort (ramps.begin(), ramps.end(), [] (const LaneRamp& a, const LaneRamp& b) { return a.from < b.from; });
        for (const auto& r : ramps)
            ctx.laneGains->ramp (r.lane, std::max<int64_t> (0, toSample (r.from)), std::max<int64_t> (0, toSample (r.to)), r.target);
    }

    // ---- 악기로 보내는 컨트롤러 오토메이션 ----
    for (const auto& [id, lane] : ctx.track.automation)
    {
        if (lane.empty())
            continue;
        if (id < 128)
        {
            const auto mode = profile.modeFor (id, def.type);
            if (mode != ControllerMode::native && mode != ControllerMode::both)
                continue;
        }
        // 일정한 간격의 위치와 오토메이션이 꺾이는 포인트에서 읽습니다.
        std::set<int64_t> samples;
        const double first = ctx.tempo.secondsAt (lane.points.front().beat);
        const double last = ctx.tempo.secondsAt (lane.points.back().beat);
        samples.insert (0);
        for (const auto& p : lane.points)
            samples.insert (toSample (ctx.tempo.secondsAt (p.beat)));
        const double step = ctx.controlIntervalMs / 1000.0;
        for (double t = first; t <= last + step * 0.5; t += step)
            samples.insert (toSample (t));

        int lastValue = -1;
        for (int64_t s : samples)
        {
            const double value = lane.valueAt (ctx.tempo.beatAt ((double) s / sr));
            int quantised = 0;
            juce::MidiMessage m;
            if (id == kPitchBend)
            {
                quantised = std::clamp ((int) std::lround ((value + 1.0) * 8191.5), 0, 16383);
                m = juce::MidiMessage::pitchWheel (1, quantised);
            }
            else if (id == kAftertouch)
            {
                quantised = std::clamp ((int) std::lround (value), 0, 127);
                m = juce::MidiMessage::channelPressureChange (1, quantised);
            }
            else
            {
                quantised = std::clamp ((int) std::lround (value), 0, 127);
                m = juce::MidiMessage::controllerEvent (1, id, quantised);
            }
            if (quantised != lastValue)
            {
                push (s, 0, m);
                lastValue = quantised;
            }
        }
    }

    // 트랙 지연만큼 모든 이벤트를 이동합니다. 곡의 처음보다 앞으로 간 이벤트는 처음에 둡니다.
    if (const int64_t delay = toSample (ctx.track.delayMs / 1000.0); delay != 0)
    {
        for (auto& e : events)
        {
            e.sample = std::max<int64_t> (0, e.sample + delay);
            if (e.heard >= 0)
                e.heard = std::max<int64_t> (0, e.heard + delay);
            if (e.due >= 0)
                e.due = std::max<int64_t> (0, e.due + delay);
        }
        if (ctx.laneGains != nullptr)
            ctx.laneGains->shift (delay);
    }

    std::sort (events.begin(), events.end(), [] (const ScheduledEvent& a, const ScheduledEvent& b)
    {
        if (a.sample != b.sample) return a.sample < b.sample;
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.order < b.order;
    });
    // 곡의 처음보다 앞으로 당긴 이벤트는 처음에 둡니다. 순서는 유지하고 오프라인 렌더링이 첫 블록에 보내는 순서와 같습니다.
    for (auto& e : events)
    {
        if (e.sample >= 0)
            break;
        e.sample = 0;
    }
    return events;
}

} // namespace mr
