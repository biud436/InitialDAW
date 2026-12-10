#include "instruments/LegatoLanes.h"

#include <algorithm>
#include <cmath>

namespace mr
{

float LaneGains::at (size_t lane, int64_t sample) const
{
    if (lane >= lanes.size() || lanes[lane].empty())
        return 1.0f;
    const auto& p = lanes[lane];
    if (sample <= p.front().first)
        return sample < p.front().first ? 1.0f : p.front().second;
    const auto it = std::upper_bound (p.begin(), p.end(), sample, [] (int64_t s, const auto& q) { return s < q.first; });
    if (it == p.end())
        return p.back().second;
    const auto& a = *(it - 1);
    const auto& b = *it;
    if (b.first == a.first)
        return b.second;
    return a.second + (b.second - a.second) * (float) ((double) (sample - a.first) / (double) (b.first - a.first));
}

void LaneGains::ramp (size_t lane, int64_t from, int64_t to, float target)
{
    if (lanes.size() <= lane)
        lanes.resize (lane + 1);
    const float start = at (lane, from);
    auto& p = lanes[lane];
    while (! p.empty() && p.back().first >= from)
        p.pop_back();
    p.push_back ({ from, start });
    // 등전력 곡선이므로 음높이가 다른 두 소리를 전환할 때 합한 음량이 고릅니다. 오르면 sin, 내리면 cos 모양을 선분 여덟 개로 근사합니다.
    constexpr int segments = 8;
    if (to - from >= segments)
        for (int k = 1; k < segments; ++k)
        {
            const double x = (double) k / segments;
            const double shape = target > start ? std::sin (x * juce::MathConstants<double>::halfPi) : 1.0 - std::cos (x * juce::MathConstants<double>::halfPi);
            p.push_back ({ from + (to - from) * k / segments, start + (target - start) * (float) shape });
        }
    p.push_back ({ std::max (from, to), target });
}

void LaneGains::shift (int64_t delta)
{
    for (auto& p : lanes)
        for (auto& q : p)
            q.first = std::max<int64_t> (0, q.first + delta);
}

LegatoLanes::LegatoLanes (std::vector<std::unique_ptr<Instrument>> lanes, int maxBlockSize) : lanes_ (std::move (lanes)), midi_ (lanes_.size())
{
    jassert (! lanes_.empty());
    scratch_.setSize (2, maxBlockSize);
    for (auto& m : midi_)
        m.ensureSize (1024);
}

void LegatoLanes::prepare (double sampleRate, int maxBlockSize)
{
    for (auto& lane : lanes_)
        lane->prepare (sampleRate, maxBlockSize);
    scratch_.setSize (2, maxBlockSize);
    for (auto& m : midi_)
        m.ensureSize (1024);
}

void LegatoLanes::render (juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi, int64_t blockStart)
{
    for (auto& m : midi_)
        m.clear();
    for (const auto meta : midi)
    {
        auto m = meta.getMessage();
        const int channel = m.getChannel();
        if (channel > 0)
            m.setChannel (1);
        if (m.isNoteOnOrOff())
        {
            const size_t lane = channel >= 1 && (size_t) channel <= lanes_.size() ? (size_t) channel - 1 : 0;
            midi_[lane].addEvent (m, meta.samplePosition);
        }
        else
            for (auto& lm : midi_)
                lm.addEvent (m, meta.samplePosition);
    }

    const int64_t outputStart = blockStart - latencySamples();   // 악기에서 나온 소리의 곡 위치입니다.
    for (size_t i = 0; i < lanes_.size(); ++i)
    {
        auto& target = i == 0 ? buffer : scratch_;
        lanes_[i]->render (target, numSamples, midi_[i], blockStart);
        if (gains_ != nullptr && playing_ && i < gains_->lanes.size() && ! gains_->lanes[i].empty())
        {
            const float g0 = gains_->at (i, outputStart), g1 = gains_->at (i, outputStart + numSamples - 1);
            const auto& points = gains_->lanes[i];
            const bool flat = g0 == g1
                              && std::none_of (points.begin(), points.end(), [&] (const auto& q) { return q.first > outputStart && q.first < outputStart + numSamples; });
            if (flat)
                target.applyGain (0, numSamples, g0);
            else
                for (int s = 0; s < numSamples; ++s)
                {
                    const float g = gains_->at (i, outputStart + s);
                    target.setSample (0, s, target.getSample (0, s) * g);
                    target.setSample (1, s, target.getSample (1, s) * g);
                }
        }
        if (i > 0)
            for (int ch = 0; ch < 2; ++ch)
                buffer.addFrom (ch, 0, scratch_, ch, 0, numSamples);
    }
}

int LegatoLanes::latencySamples() const
{
    int latency = 0;
    for (const auto& lane : lanes_)
        latency = std::max (latency, lane->latencySamples());
    return latency;
}

std::string LegatoLanes::description() const
{
    return lanes_.front()->description() + " x" + std::to_string (lanes_.size());
}

std::vector<juce::AudioPluginInstance*> LegatoLanes::plugins()
{
    std::vector<juce::AudioPluginInstance*> list;
    for (auto& lane : lanes_)
        if (auto* p = lane->plugin())
            list.push_back (p);
    return list;
}

bool LegatoLanes::setSynthParameters (const std::map<std::string, double>& values)
{
    bool all = true;
    for (auto& lane : lanes_)
        all = lane->setSynthParameters (values) && all;
    return all;
}

void LegatoLanes::setTransportPlaying (bool playing)
{
    playing_ = playing;
    for (auto& lane : lanes_)
        lane->setTransportPlaying (playing);
}

} // namespace mr
