#include "notation/Notation.h"

#include "timing/TempoMap.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace mr
{

namespace
{

constexpr int Q = divisionsPerQuarter;

enum class Window { straight16, straight32, triplet };

struct QNote
{
    int pitch = 60;

    /**
     * 시작과 끝(곡 처음부터의 divisions)
     */
    int start = 0, end = 0;
    int velocity = 0;
    std::string lyric;

    /**
     * 앞꾸밈음의 음높이
     */
    std::vector<int> grace;
    bool rolled = false, staccato = false;
};

struct MeasureFrame
{
    double startBeat = 0.0;
    int start = 0, length = 0;   // divisions
    int beatsPerBar = 4, beatUnit = 4;
};

struct Value
{
    int duration;
    const char* type;
    int dots;
    bool triplet;
};

/**
 * 음가 목록(긴 음가부터)
 */
constexpr Value values[] = { { 144, "whole", 1, false }, { 96, "whole", 0, false }, { 72, "half", 1, false }, { 48, "half", 0, false },
                             { 36, "quarter", 1, false }, { 24, "quarter", 0, false }, { 18, "eighth", 1, false }, { 16, "quarter", 0, true },
                             { 12, "eighth", 0, false }, { 9, "16th", 1, false }, { 8, "eighth", 0, true }, { 6, "16th", 0, false },
                             { 4, "16th", 0, true }, { 3, "32nd", 0, false } };

int beatLength (int beatsPerBar, int beatUnit)
{
    if (beatUnit == 8 && beatsPerBar % 3 == 0)
        return 36;   // 3/8, 6/8, 9/8, 12/8은 점4분음표가 한 박입니다.
    return std::max (3, 4 * Q / beatUnit);
}

double gridOf (Window w) { return w == Window::triplet ? 1.0 / 6.0 : w == Window::straight32 ? 0.125 : 0.25; }

double distanceToGrid (double offset, double grid) { return std::abs (offset - std::round (offset / grid) * grid); }

/**
 * GM 드럼 건반의 타악기 보표 위치와 음표 머리입니다.
 *
 * 위치는 5선의 글자와 옥타브로 나타냅니다.
 */
struct DrumPlace
{
    int step, octave;
    const char* head;
};

DrumPlace drumPlace (int pitch)
{
    switch (pitch)
    {
        case 35: case 36: return { 3, 4, "" };          // 킥: F4
        case 37: return { 0, 5, "x" };                   // 사이드 스틱
        case 38: case 40: return { 0, 5, "" };           // 스네어: C5
        case 39: return { 0, 5, "x" };                   // 클랩
        case 41: return { 4, 4, "" };                    // 낮은 플로어 탐: G4
        case 43: return { 5, 4, "" };                    // 플로어 탐: A4
        case 45: case 47: return { 1, 5, "" };           // 낮은 탐: D5
        case 48: case 50: return { 2, 5, "" };           // 높은 탐: E5
        case 42: return { 4, 5, "x" };                   // 닫힌 하이햇: G5
        case 44: return { 2, 4, "x" };                   // 페달 하이햇: D4
        case 46: return { 4, 5, "circle-x" };            // 열린 하이햇
        case 49: case 57: return { 5, 5, "x" };          // 크래시: A5
        case 51: case 59: return { 3, 5, "x" };          // 라이드: F5
        case 53: return { 3, 5, "diamond" };             // 라이드 벨
        case 52: case 55: return { 6, 5, "x" };          // 차이나, 스플래시: B5
        default: return { 6, 4, "" };                    // 그 밖의 건반: B4
    }
}

} // namespace

bool isGrandStaffInstrument (const std::string& name)
{
    static const std::set<std::string> keys { "grand-piano", "salamander-piano", "piano", "harp", "celeste", "synth.piano", "synth.ep", "synth.poly-keys", "dexed" };
    return keys.count (name) > 0;
}

KeySignature scoreKey (const Composition& c, const std::vector<size_t>& tracks, bool* estimated)
{
    if (estimated != nullptr)
        *estimated = ! c.key.has_value();
    if (c.key)
        return *c.key;
    std::vector<double> weights (12, 0.0);
    double end = 0.0;
    for (const size_t t : tracks)
        if (t < c.tracks.size())
            for (const auto& n : c.tracks[t].notes)
            {
                weights[(size_t) (((n.pitch + c.tracks[t].transpose) % 12 + 12) % 12)] += n.durationBeat;
                end = std::max (end, n.startBeat + n.durationBeat);
            }
    auto key = estimateKey (weights);
    // 나란한조는 구성음이 같아 표만으로 구분하기 어렵습니다.
    // 그래서 곡 끝에 울리는 가장 낮은 음이 나란한조의 으뜸음이면 나란한조를 선택합니다.
    int bass = 1000;
    for (const size_t t : tracks)
        if (t < c.tracks.size())
            for (const auto& n : c.tracks[t].notes)
                if (n.startBeat + n.durationBeat >= end - 1.0)
                    bass = std::min (bass, n.pitch + c.tracks[t].transpose);
    if (bass < 1000)
    {
        const auto other = relativeKey (key);
        const int pc = ((bass % 12) + 12) % 12;
        if (pc == tonicPitchClass (other) && pc != tonicPitchClass (key))
            key = other;
    }
    return key;
}

Score buildScore (const Composition& c, const ScoreOptions& options)
{
    Score score;
    score.title = c.title;
    std::vector<size_t> chosen = options.tracks;
    if (chosen.empty())
        for (size_t i = 0; i < c.tracks.size(); ++i)
            if (c.tracks[i].instrument != "audio" && ! c.tracks[i].notes.empty())
                chosen.push_back (i);
    auto isPercussion = [&] (const TrackSpec& t) { return options.percussion ? options.percussion (t) : false; };
    // 한 파트로 묶인 트랙들을 곡의 순서로 반환합니다. scorePart가 같고 음표가 있는 트랙이 한 파트입니다.
    // 묶이지 않은 트랙은 그 트랙 하나만 반환합니다.
    auto groupOf = [&] (size_t t)
    {
        std::vector<size_t> group;
        if (t >= c.tracks.size())
            return group;
        const auto& name = c.tracks[t].scorePart;
        if (! name.empty() && ! isPercussion (c.tracks[t]))
            for (size_t i = 0; i < c.tracks.size(); ++i)
                if (c.tracks[i].scorePart == name && c.tracks[i].instrument != "audio" && ! isPercussion (c.tracks[i]) && ! c.tracks[i].notes.empty())
                    group.push_back (i);
        if (group.size() < 2)
            group = { t };
        return group;
    };
    // 조는 곡 전체의 조입니다. 선택한 트랙 대신 타악기와 오디오를 뺀 모든 트랙의 음표로 결정합니다.
    std::vector<size_t> pitched;
    for (size_t t = 0; t < c.tracks.size(); ++t)
        if (c.tracks[t].instrument != "audio" && ! isPercussion (c.tracks[t]))
            pitched.push_back (t);
    score.key = scoreKey (c, pitched, &score.keyEstimated);

    // 마디를 계산합니다.
    const auto meters = c.meters();
    double end = options.endBeat.value_or (0.0);
    if (! options.endBeat)
        for (const size_t t : chosen)
            for (const size_t g : groupOf (t))
                for (const auto& n : c.tracks[g].notes)
                    end = std::max (end, n.startBeat + n.durationBeat);
    std::vector<MeasureFrame> frames;
    for (int bar = 0;; ++bar)
    {
        const double start = meters.barStart (bar);
        if (bar > 0 && start >= end - 1.0e-9)
            break;
        const auto& seg = meters.segmentAt (start);
        MeasureFrame f;
        f.startBeat = start;
        f.start = (int) std::llround (start * Q);
        f.length = (int) std::llround (seg.barBeats() * Q);
        f.beatsPerBar = seg.beatsPerBar;
        f.beatUnit = seg.beatUnit;
        frames.push_back (f);
        if (frames.size() > 20000)
            break;
    }
    auto measureOfBeat = [&frames] (double beat)
    {
        size_t lo = 0;
        for (size_t hi = frames.size(); hi - lo > 1;)
        {
            const size_t mid = (lo + hi) / 2;
            if (frames[mid].startBeat <= beat + 1.0e-9)
                lo = mid;
            else
                hi = mid;
        }
        return lo;
    };
    const int scoreEnd = frames.back().start + frames.back().length;

    // 마디마다의 조를 계산합니다.
    auto keyAt = [&] (double beat)
    {
        KeySignature k = score.key;
        for (const auto& change : c.keyChanges)
            if (change.beat <= beat + 1.0e-9)
                k = change.key;
        return k;
    };

    const TempoMap tempoMap (c.tempo);
    std::set<size_t> emitted;
    for (const size_t t : chosen)
    {
        if (t >= c.tracks.size())
            continue;
        const auto& track = c.tracks[t];
        const auto group = groupOf (t);
        if (group.size() > 1 && ! emitted.insert (group.front()).second)
            continue;
        NotatedPart part;
        part.name = group.size() > 1 ? track.scorePart : track.name;
        part.instrument = c.tracks[group.front()].instrument;
        part.track = group.front();
        part.percussion = isPercussion (track);
        auto clefFor = [] (const std::vector<const Note*>& notes, int transpose)
        {
            double sum = 0.0, weight = 0.0;
            for (const auto* n : notes)
            {
                sum += (n->pitch + transpose) * n->durationBeat;
                weight += n->durationBeat;
            }
            return weight > 0.0 && sum / weight < 57.0 ? Clef::bass : Clef::treble;
        };
        std::vector<std::vector<const Note*>> staffNotes;
        std::vector<int> staffTranspose;
        std::vector<size_t> staffTrack;
        if (group.size() > 1)
        {
            // 묶인 트랙은 트랙마다 보표 하나를 사용합니다. 두 손은 음높이가 아니라 트랙으로 구분합니다.
            for (const size_t g : group)
            {
                staffNotes.emplace_back();
                for (const auto& n : c.tracks[g].notes)
                    staffNotes.back().push_back (&n);
                staffTranspose.push_back (c.tracks[g].transpose);
                staffTrack.push_back (g);
                part.clefs.push_back (clefFor (staffNotes.back(), c.tracks[g].transpose));
            }
        }
        else
        {
            // 건반 악기이고 음이 가운데 C의 위아래에 고루 있으면 큰보표를 사용합니다.
            // 선율만 있는 피아노 트랙은 보표 하나를 사용합니다.
            bool grand = ! part.percussion && (options.grandStaff ? options.grandStaff (track) : isGrandStaffInstrument (track.instrument));
            if (grand && ! options.grandStaff)
            {
                size_t low = 0;
                for (const auto& n : track.notes)
                    low += n.pitch + track.transpose < 60 ? 1 : 0;
                const size_t total = track.notes.size();
                grand = total > 0 && low * 10 >= total && (total - low) * 10 >= total;
            }
            staffNotes.resize (grand ? 2 : 1);
            staffTranspose.assign (staffNotes.size(), track.transpose);
            staffTrack.assign (staffNotes.size(), t);
            for (const auto& n : track.notes)
                staffNotes[grand && n.pitch + track.transpose < 60 ? 1 : 0].push_back (&n);
            if (part.percussion)
                part.clefs = { Clef::percussion };
            else if (grand)
                part.clefs = { Clef::treble, Clef::bass };
            else
                part.clefs = { clefFor (staffNotes[0], track.transpose) };
        }

        constexpr double pedalThreshold = 40.0;   // 반 페달부터 음을 유지합니다.
        auto pedalLane = [&] (size_t staff) -> const AutomationLane*
        {
            const auto& lanes = c.tracks[staffTrack[staff]].automation;
            const auto it = lanes.find (64);
            return it != lanes.end() && ! it->second.empty() ? &it->second : nullptr;
        };
        auto pedalDown = [&] (size_t staff, double beat)
        {
            const auto* lane = pedalLane (staff);
            return lane != nullptr && lane->valueAt (beat) >= pedalThreshold;
        };

        part.measures.resize (frames.size());
        for (size_t m = 0; m < frames.size(); ++m)
        {
            auto& nm = part.measures[m];
            nm.number = (int) m + 1;
            nm.startBeat = frames[m].startBeat;
            nm.length = frames[m].length;
            nm.beatsPerBar = frames[m].beatsPerBar;
            nm.beatUnit = frames[m].beatUnit;
            nm.timeChanged = m == 0 || frames[m].beatsPerBar != frames[m - 1].beatsPerBar || frames[m].beatUnit != frames[m - 1].beatUnit;
            nm.key = keyAt (frames[m].startBeat);
            nm.keyChanged = m == 0 || nm.key != part.measures[m - 1].key;
            nm.staves.resize (staffNotes.size());
            const double mEnd = frames[m].startBeat + frames[m].length / (double) Q;
            for (const auto& marker : c.markers)
                if (marker.beat >= frames[m].startBeat - 1.0e-9 && marker.beat < mEnd - 1.0e-9)
                    nm.markers.push_back (marker.name);
        }
        double lastShown = 0.0;
        for (size_t i = 0; i < c.tempo.size(); ++i)
        {
            const size_t m = measureOfBeat (c.tempo[i].beat);
            if (m >= part.measures.size()
                || ! (i == 0 || std::abs (c.tempo[i].bpm - tempoMap.bpmAt (c.tempo[i].beat - 1.0e-6)) > 1.0e-6 || c.tempo[i - 1].ramp))
                continue;
            TempoMark mark { (int) std::llround ((c.tempo[i].beat - frames[m].startBeat) * Q), c.tempo[i].bpm, false };
            const bool measureHasMark = std::any_of (part.measures[m].tempo.begin(), part.measures[m].tempo.end(), [] (const TempoMark& t) { return t.shown; });
            mark.shown = i == 0 || (! measureHasMark && std::abs (mark.bpm - lastShown) >= 0.05 * lastShown);
            if (mark.shown)
                lastShown = mark.bpm;
            part.measures[m].tempo.push_back (mark);
        }

        for (size_t staff = 0; staff < staffNotes.size(); ++staff)
        {
            // 펼쳐 친 화음(스트럼)을 찾습니다.
            // 앞 음과 0.05박 안에 이어 시작한 음은 묶음 전체가 0.2박 안이면 묶음의 첫 시작으로 간주합니다.
            std::vector<const Note*> byStart (staffNotes[staff].begin(), staffNotes[staff].end());
            std::stable_sort (byStart.begin(), byStart.end(), [] (const Note* x, const Note* y) { return x->startBeat < y->startBeat; });
            // 본 음보다 0.15박 안에서 앞선 아주 짧은 음은 앞꾸밈음으로 간주합니다. 앞꾸밈음은 음가 없이 본 음에 붙습니다.
            std::map<const Note*, std::vector<int>> graces;
            {
                std::vector<const Note*> kept;
                std::vector<const Note*> pending;
                for (size_t i = 0; i < byStart.size(); ++i)
                {
                    const auto* n = byStart[i];
                    const Note* main = nullptr;
                    if (n->durationBeat <= 0.12)
                        for (size_t j = i + 1; j < byStart.size() && byStart[j]->startBeat - n->startBeat <= 0.15; ++j)
                            if (byStart[j]->durationBeat > 0.12 && byStart[j]->startBeat - n->startBeat > 0.03)
                            {
                                main = byStart[j];
                                break;
                            }
                    if (main != nullptr)
                        graces[main].push_back (n->pitch + staffTranspose[staff]);
                    else
                        kept.push_back (n);
                }
                byStart = kept;
                staffNotes[staff] = kept;
            }
            std::set<const Note*> rolled, staccato;
            std::map<const Note*, double> begins, clusterEnds;
            {
                double head = -1.0, previous = -1.0;
                std::vector<const Note*> cluster;
                auto close = [&]
                {
                    // 묶음에서 거의 같은 끝(0.06박 안)은 가장 늦은 끝으로 맞춥니다.
                    if (cluster.size() >= 2 && cluster.back()->startBeat - cluster.front()->startBeat >= 0.04)
                        rolled.insert (cluster.begin(), cluster.end());
                    std::vector<std::pair<double, const Note*>> ends;
                    for (const auto* n : cluster)
                        ends.push_back ({ n->startBeat + n->durationBeat, n });
                    std::sort (ends.begin(), ends.end(), [] (const auto& x, const auto& y) { return x.first < y.first; });
                    for (size_t k = 0; k < ends.size();)
                    {
                        size_t j = k;
                        while (j + 1 < ends.size() && ends[j + 1].first - ends[j].first < 0.06)
                            ++j;
                        for (size_t q = k; q < j; ++q)
                            clusterEnds[ends[q].second] = ends[j].first;
                        k = j + 1;
                    }
                    cluster.clear();
                };
                for (const auto* n : byStart)
                {
                    if (head < 0.0 || n->startBeat - previous > 0.05 || n->startBeat - head > 0.2)
                    {
                        close();
                        head = n->startBeat;
                    }
                    begins[n] = head;
                    previous = n->startBeat;
                    cluster.push_back (n);
                }
                close();
            }
            // 끊어 적은 음의 끝을 다음 시작까지 늘입니다.
            // 다음 시작과의 틈이 16분음표보다 작고 두 시작 사이의 30%보다 작을 때 적용합니다.
            std::vector<double> starts;
            for (const auto* n : staffNotes[staff])
                starts.push_back (begins[n]);
            std::sort (starts.begin(), starts.end());
            std::map<const Note*, double> ends;
            for (const auto* n : staffNotes[staff])
            {
                double end = clusterEnds.count (n) > 0 ? clusterEnds[n] : n->startBeat + n->durationBeat;
                const auto next = std::upper_bound (starts.begin(), starts.end(), begins[n] + 1.0e-6);
                if (next != starts.end() && end < *next)
                {
                    const double gap = *next - end, span = *next - begins[n];
                    if (gap < 0.25 - 1.0e-9 && gap < 0.3 * span)
                        end = *next;
                    else if (! part.percussion && span <= 1.0 + 1.0e-9 && end - begins[n] <= 0.65 * span && ! pedalDown (staff, begins[n] + 0.02))
                    {
                        // 페달 없이 다음 음까지의 절반 남짓만 울린 음은 스타카토입니다. 온 음가로 적고 스타카토 점을 찍습니다.
                        end = *next;
                        staccato.insert (n);
                    }
                }
                ends[n] = end;
            }
            // 4분음표 칸마다 격자를 선택합니다.
            std::map<std::pair<size_t, int>, std::vector<double>> offsets;
            auto place = [&] (double beat, size_t& m, int& w, double& offset)
            {
                m = measureOfBeat (beat);
                const double rel = beat - frames[m].startBeat;
                w = (int) std::floor (rel + 1.0e-9);
                offset = rel - w;
            };
            // 격자는 음의 시작으로 선택합니다. 끊어 친 음의 끝은 신뢰하기 어렵기 때문입니다.
            // 음의 끝은 그 칸의 격자로 퀀타이즈합니다.
            for (const auto* n : staffNotes[staff])
            {
                size_t m;
                int w;
                double o;
                place (begins[n], m, w, o);
                offsets[{ m, w }].push_back (o);
            }
            std::map<std::pair<size_t, int>, Window> windows;
            for (const auto& [key, list] : offsets)
            {
                const double windowLength = std::min (1.0, frames[key.first].length / (double) Q - key.second);
                double straight = 0.0, triplet = 0.0;
                bool fine = false;
                for (const double o : list)
                {
                    straight += distanceToGrid (o, 0.25);
                    triplet += distanceToGrid (o, 1.0 / 6.0);
                    fine = fine || distanceToGrid (o, 0.25) > 0.0626;
                }
                // 셋잇단은 곧은 격자보다 뚜렷이 잘 맞을 때만 선택합니다.
                // 조금씩 어긋난 펼친 화음은 곧은 격자의 한 위치로 모읍니다.
                windows[key] = windowLength >= 1.0 - 1.0e-9 && triplet + 1.0e-9 < straight * 0.6 ? Window::triplet
                             : fine ? Window::straight32 : Window::straight16;
            }
            auto windowAt = [&windows] (size_t m, int w)
            {
                const auto it = windows.find ({ m, w });
                return it == windows.end() ? Window::straight16 : it->second;
            };
            auto quantize = [&] (double beat)
            {
                size_t m;
                int w;
                double o;
                place (beat, m, w, o);
                const double g = gridOf (windowAt (m, w));
                return (int) std::llround ((frames[m].startBeat + w + std::round (o / g) * g) * Q);
            };
            std::vector<QNote> notes;
            for (const auto* n : staffNotes[staff])
            {
                QNote q;
                q.pitch = n->pitch + staffTranspose[staff];
                q.start = std::min (quantize (begins[n]), scoreEnd - 3);
                q.end = std::min (quantize (ends[n]), scoreEnd);
                if (q.end <= q.start)
                {
                    size_t m;
                    int w;
                    double o;
                    place (begins[n], m, w, o);
                    const auto win = windowAt (m, w);
                    q.end = std::min (scoreEnd, q.start + (win == Window::triplet ? 4 : win == Window::straight32 ? 3 : 6));
                }
                q.velocity = n->velocity;
                q.lyric = n->lyric;
                if (const auto g = graces.find (n); g != graces.end())
                    q.grace = g->second;
                q.rolled = rolled.count (n) > 0;
                q.staccato = staccato.count (n) > 0;
                notes.push_back (q);
            }

            // 음의 시작과 끝, 마디선을 경계로 모읍니다.
            std::set<int> cuts;
            for (const auto& f : frames)
                cuts.insert (f.start);
            cuts.insert (scoreEnd);
            for (const auto& q : notes)
            {
                cuts.insert (q.start);
                cuts.insert (q.end);
            }
            const std::vector<int> bounds (cuts.begin(), cuts.end());
            for (size_t k = 0; k + 1 < bounds.size(); ++k)
            {
                const int a = bounds[k], b = bounds[k + 1];
                if (a >= scoreEnd)
                    break;
                const size_t m = measureOfBeat (a / (double) Q);
                const auto& frame = frames[m];
                // 이 사이에 울리는 음을 음높이마다 하나씩 모읍니다.
                std::map<int, const QNote*> sounding;
                for (const auto& q : notes)
                    if (q.start <= a && a < q.end)
                    {
                        auto& slot = sounding[q.pitch];
                        if (slot == nullptr || q.start == a)
                            slot = &q;
                    }
                // 음가 단위로 나눕니다.
                const int beatLen = beatLength (frame.beatsPerBar, frame.beatUnit);
                auto isTriplet = [&] (int pos) { return windowAt (m, pos / Q) == Window::triplet && (pos / Q + 1) * Q <= frame.length; };
                auto allowed = [&] (int pos, const Value& v)
                {
                    if (pos + v.duration > frame.length)
                        return false;
                    if (v.triplet)
                    {
                        const int ws = (pos / Q) * Q;
                        return isTriplet (pos) && pos + v.duration <= ws + Q && (pos - ws) % (v.duration == 16 ? 8 : v.duration) == 0;
                    }
                    if (v.duration >= beatLen)
                    {
                        if (pos % beatLen != 0)
                            return false;
                    }
                    else if (pos / beatLen != (pos + v.duration - 1) / beatLen)
                        return false;   // 박 경계를 넘지 않습니다.
                    for (int w = pos / Q; w <= (pos + v.duration - 1) / Q; ++w)
                        if (isTriplet (w * Q) && (pos > w * Q || pos + v.duration < std::min ((w + 1) * Q, frame.length)))
                            return false;   // 셋잇단 칸은 칸 전체로만 덮습니다.
                    return true;
                };
                std::vector<NotatedEvent> pieces;
                for (int pos = a - frame.start, stop = b - frame.start; pos < stop;)
                {
                    const Value* chosenValue = nullptr;
                    for (const auto& v : values)
                        if (v.duration <= stop - pos && allowed (pos, v))
                        {
                            chosenValue = &v;
                            break;
                        }
                    NotatedEvent e;
                    e.start = pos;
                    if (chosenValue != nullptr)
                    {
                        e.duration = chosenValue->duration;
                        e.type = chosenValue->type;
                        e.dots = chosenValue->dots;
                        e.triplet = chosenValue->triplet;
                    }
                    else
                    {
                        e.duration = std::min (stop - pos, isTriplet (pos) ? 4 : 3);
                        e.type = isTriplet (pos) ? "16th" : "32nd";
                        e.triplet = isTriplet (pos);
                    }
                    pieces.push_back (e);
                    pos += e.duration;
                }
                const Spelling dummy;
                for (size_t p = 0; p < pieces.size(); ++p)
                {
                    auto& e = pieces[p];
                    e.rest = sounding.empty();
                    for (const auto& [pitch, q] : sounding)
                    {
                        NotatedPitch np;
                        np.pitch = pitch;
                        const bool attack = q->start == a;
                        np.tieStop = p > 0 || ! attack;
                        np.tieStart = p + 1 < pieces.size() || q->end > b;
                        if (part.percussion)
                        {
                            const auto d = drumPlace (pitch);
                            np.displayStep = d.step;
                            np.displayOctave = d.octave;
                            np.notehead = d.head;
                            np.spelling = dummy;
                        }
                        else
                            np.spelling = spellPitch (pitch, part.measures[m].key);
                        if (p == 0 && attack)
                        {
                            e.arpeggio = e.arpeggio || q->rolled;
                            e.staccato = e.staccato || (q->staccato && pieces.size() == 1);
                            for (const int g : q->grace)
                            {
                                NotatedPitch gp;
                                gp.pitch = g;
                                gp.spelling = spellPitch (g, part.measures[m].key);
                                e.grace.push_back (gp);
                            }
                            e.velocity = std::max (e.velocity, q->velocity);
                            if (e.lyric.empty() && ! q->lyric.empty())
                                e.lyric = q->lyric;
                        }
                        e.pitches.push_back (np);
                    }
                    part.measures[m].staves[staff].push_back (e);
                }
            }

            // 마디마다 마디 전체 쉼표, 셋잇단 묶음, 임시표를 결정합니다.
            for (auto& measure : part.measures)
            {
                auto& events = measure.staves[staff];
                if (events.empty())
                {
                    NotatedEvent rest;
                    rest.rest = true;
                    rest.duration = measure.length;
                    events.push_back (rest);
                }
                if (events.size() == 1 && events[0].rest)
                {
                    events[0].measureRest = true;
                    events[0].type = "whole";
                    events[0].dots = 0;
                    events[0].triplet = false;
                    events[0].duration = measure.length;
                }
                for (size_t i = 0; i < events.size(); ++i)
                    if (events[i].triplet)
                    {
                        const int w = events[i].start / Q;
                        events[i].tupletStart = i == 0 || ! events[i - 1].triplet || events[i - 1].start / Q != w;
                        events[i].tupletStop = i + 1 == events.size() || ! events[i + 1].triplet || events[i + 1].start / Q != w;
                    }
                if (part.percussion)
                    continue;
                std::map<std::pair<int, int>, int> state;   // (글자, 옥타브) -> 현재의 변화
                for (auto& e : events)
                    for (auto& p : e.pitches)
                    {
                        if (p.tieStop)
                            continue;
                        const auto key = std::make_pair (p.spelling.step, p.spelling.octave);
                        const auto it = state.find (key);
                        const int current = it != state.end() ? it->second : keyAlter (measure.key, p.spelling.step);
                        if (p.spelling.alter != current)
                            p.accidental = p.spelling.alter;
                        state[key] = p.spelling.alter;
                    }
            }
        }
        if (! part.percussion)
        {
            auto direction = [&] (double beat, const char* kind, const std::string& text)
            {
                const size_t m = measureOfBeat (beat);
                Direction d;
                d.offset = std::clamp ((int) std::llround ((beat - frames[m].startBeat) * 4.0) * (Q / 4), 0, frames[m].length - 1);
                d.kind = kind;
                d.text = text;
                part.measures[m].directions.push_back (d);
            };
            // 페달은 묶인 트랙 가운데 CC64 오토메이션이 있는 첫 트랙에서 읽습니다.
            // 뗀 뒤 0.3박 안에 다시 밟으면 페달을 교체해 밟은 것으로 간주합니다.
            for (size_t staff = 0; staff < staffNotes.size(); ++staff)
                if (const auto* lane = pedalLane (staff))
                {
                    const double last = frames.back().startBeat + frames.back().length / (double) Q;
                    bool down = false;
                    double liftedAt = -1.0;
                    for (const auto& point : lane->points)
                    {
                        if (point.beat >= last - 1.0e-9)
                            break;
                        const bool now = point.value >= pedalThreshold;
                        if (now == down)
                            continue;
                        if (now)
                        {
                            if (liftedAt >= 0.0 && point.beat - liftedAt <= 0.3)
                                direction (point.beat, "pedal-change", {});
                            else
                            {
                                if (liftedAt >= 0.0)
                                    direction (liftedAt, "pedal-stop", {});
                                direction (point.beat, "pedal-start", {});
                            }
                            liftedAt = -1.0;
                        }
                        else
                            liftedAt = point.beat;
                        down = now;
                    }
                    if (liftedAt >= 0.0)
                        direction (liftedAt, "pedal-stop", {});
                    else if (down)
                        direction (last - 0.25, "pedal-stop", {});
                    break;
                }
            // 셈여림은 마디마다 친 음의 벨로시티 평균으로 결정합니다. 맨 위 보표에 음이 있으면 그 음만 사용합니다.
            // 한 마디만 튄 셈여림은 적지 않습니다.
            auto levelOf = [] (double v) { return v < 36 ? 0 : v < 50 ? 1 : v < 64 ? 2 : v < 80 ? 3 : v < 96 ? 4 : 5; };
            static const char* const names[] = { "pp", "p", "mp", "mf", "f", "ff" };
            std::vector<int> level (part.measures.size(), -1);
            std::vector<int> firstOffset (part.measures.size(), 0);
            for (size_t m = 0; m < part.measures.size(); ++m)
                for (const auto& events : part.measures[m].staves)
                {
                    double sum = 0.0;
                    int count = 0, first = -1;
                    for (const auto& e : events)
                        if (e.velocity > 0)
                        {
                            sum += e.velocity;
                            ++count;
                            first = first < 0 ? e.start : first;
                        }
                    if (count > 0)
                    {
                        level[m] = levelOf (sum / count);
                        firstOffset[m] = first;
                        break;
                    }
                }
            int current = -1;
            for (size_t m = 0; m < level.size(); ++m)
            {
                if (level[m] < 0 || level[m] == current)
                    continue;
                size_t next = m + 1;
                while (next < level.size() && level[next] < 0)
                    ++next;
                if (current >= 0 && next < level.size() && level[next] == current)
                    continue;
                current = level[m];
                Direction d;
                d.offset = firstOffset[m];
                d.kind = "dynamic";
                d.text = names[current];
                part.measures[m].directions.push_back (d);
            }
            for (auto& measure : part.measures)
                std::stable_sort (measure.directions.begin(), measure.directions.end(), [] (const Direction& x, const Direction& y) { return x.offset < y.offset; });
        }
        score.parts.push_back (std::move (part));
    }
    return score;
}

} // namespace mr
