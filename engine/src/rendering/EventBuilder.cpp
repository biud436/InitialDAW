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

    // 내장 신스의 값은 그 프리셋의 엔진이 쓰는 것만 소리를 바꾼다 (북의 tune 은 패드에, bendRange 는 pluck 에 쓰이지 않는다)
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

// 레가토 잇기의 계획: 음마다 레인, 켜고 끄는 때, 레인마다의 게인 (초는 트랙 지연 앞의 곡 시간)
struct LegatoPlan
{
    std::vector<int> lane;
    std::vector<double> on, off, heard;
    std::vector<int> joinedFrom;   // 이은 앞 음 (없으면 -1)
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
    constexpr double sameTime = 0.04;    // 같은 때로 보는 차이 (화음, 휴머나이즈로 흔들린 시작과 끝)
    constexpr double guard = 0.3;        // 끝난 음의 꼬리가 잦아드는 시간 (그 레인을 다시 열기 전에)
    constexpr double edge = 0.005;       // 레인을 머리를 치는 음에 열거나 쉬는 레인을 닫는 시간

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

    // 앞 음 짝짓기: 끝이 이 음의 시작 둘레 gap 안이고 높이가 다른 음 가운데 가장 가까운 높이
    // (같은 높이의 음이 그 자리에서 끝나면 다시 치는 음이라 잇지 않는다)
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

    // 레인의 상태: 넣은 음, 가장 늦은 음 끔, 게인이 0 으로 닫혔는가
    std::vector<std::vector<size_t>> members ((size_t) lanes);
    std::vector<double> lastOff ((size_t) lanes, -1.0e9);
    std::vector<bool> closed ((size_t) lanes, false);
    std::vector<double> closeEnd ((size_t) lanes, -1.0e9);   // 닫는 바꾸기가 끝나는 때 (그 앞에 연 머리는 닫는 게인에 덮인다)
    std::vector<double> silentUntil ((size_t) lanes, -1.0e9);  // 미리 켠 음이 기다리는 레인이 열리기 시작하는 때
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
        // 머리를 치는 음: 같이 시작하는 음이 있는 레인 (머리끼리는 같이 끝나는 화음, 이어진 음이면 그 음이 열리는 레인),
        // 아니면 꼬리가 가장 먼저 잦아든 쉬는 레인, 아니면 켜진 음이 가장 적은 레인. 닫는 중인 레인은 피한다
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
            // 닫는 바꾸기가 아직 끝나지 않았으면 끝난 뒤에 연다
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
        const double t = notes[n].startSec;   // 들리는 박
        const double fadeStart = t - fade * 0.5, fadeEnd = t + fade * 0.5;
        const double latestOn = std::min (plan.on[n], fadeStart - 0.01);
        const double wantOn = std::min (plan.on[n] - pre, latestOn);

        // 앞 음의 레인을 닫을 수 있는가: 바꾸기 뒤에도 울리는 음이 모두 지금 끝나는 음이어야 한다.
        // 닫지 못하면 (붙든 공통음이 같은 레인에 있다) 앞 음만 박까지 늘여 놓는다
        bool canClose = true;
        for (const size_t m : soundingAt (from, fadeStart))
            if (std::abs (notes[m].endSec - notes[(size_t) p].endSec) > gap)
                canClose = false;

        // 다음 음의 레인: 같은 바꾸기에서 이미 연 레인 (화음), 아니면 제때 켤 수 있는 레인 가운데 가장 일찍 켤 수 있는 레인.
        // 닫힌 레인은 꼬리가 들리지 않아 앞 음이 끝난 뒤 곧 켜되 여는 때까지 꼬리가 잦아들어야 하고,
        // 열린 레인은 꼬리가 잦아든 뒤에 닫고 켠다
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
            // 앞 음은 바꾸기 끝까지 울리고 그 레인은 바꾸기 동안 닫힌다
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

        // 다음 음은 닫힌 레인에서 켜고 바꾸기 동안 연다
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
    // 아티큘레이션마다의 지연: 음의 시작과 끝을 함께 옮긴다 (트랙의 articulationDelayMs 가 악기 정의를 덮는다). 옮긴 순서로 키스위치를 정한다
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
    // 레가토 레인: 이은 음은 쉬는 레인에서 미리 켜고, 앞 음은 바꾸기 끝까지 둔다 (채널 = 레인 + 1)
    const int lanes = legatoLanes (ctx.track, def);
    LegatoPlan plan;
    std::vector<LaneRamp> ramps;
    if (lanes > 0)
        plan = planLegato (notes, delays, lanes, ctx.track.legato, profile, ramps);
    struct Placed
    {
        PerformedNote note;
        double heard = -1.0;
        double due = -1.0;   // 앞당겨 켰으면 들려야 하는 때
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
    std::map<int, std::string> currentKeyswitch;   // 레인마다 (레인이 없으면 하나)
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

    // ---- 악기로 보내는 컨트롤러 곡선 ----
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
        // 정해진 간격의 점과 곡선의 꺾이는 점에서 읽는다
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

    // 트랙 지연: 모든 이벤트를 같은 만큼 옮긴다 (곡의 처음보다 앞은 처음에)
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
    // 곡의 처음보다 앞으로 당긴 이벤트는 처음에 둔다 (순서는 그대로, 오프라인 렌더가 첫 블록에 보내는 차례와 같다)
    for (auto& e : events)
    {
        if (e.sample >= 0)
            break;
        e.sample = 0;
    }
    return events;
}

} // namespace mr
