/**
 * 실시간 입력(MIDI 장치, 컴퓨터 키보드)을 박 단위로 입력받아 음표와 컨트롤러 오토메이션을 생성합니다.
 *
 * 자체 스레드가 없고 앱이 메시지 스레드에서 호출합니다.
 * 노트 온과 노트 오프는 박으로 입력받고 녹음을 끝낼 때 퀀타이즈와 펀치를 적용합니다.
 */
#pragma once

#include "composition/Composition.h"

#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace mr
{

struct RecordOptions
{
    /**
     * 퀀타이즈 격자
     *
     * 음표의 시작을 이 격자로 퀀타이즈하고 길이는 그대로 둡니다.
     */
    std::optional<double> quantizeGrid;

    /**
     * 펀치 범위 [시작, 끝)
     *
     * 이 박 범위에서 시작한 음표만 남깁니다.
     */
    std::optional<std::pair<double, double>> punch;

    /**
     * 반복 끝 박
     *
     * 반복 재생 중 되돌아간 뒤에 뗀 음표는 이 박에서 끝납니다.
     */
    std::optional<double> loopEndBeat;

    /**
     * 컨트롤러 녹음 여부
     *
     * true이면 컨트롤러와 피치 벤드를 오토메이션 포인트로 남깁니다.
     */
    bool controllers = true;
    int channel = 1;
};

struct RecordedTake
{
    /**
     * 녹음한 음표(시작 순서)
     */
    std::vector<Note> notes;

    /**
     * 컨트롤러 번호마다 녹음한 포인트
     *
     * 기존 오토메이션에는 mergeLanePoints로 추가합니다.
     */
    std::map<int, AutomationLane> lanes;
};

class MidiRecorder
{
public:
    void start (const RecordOptions& options, double startBeat);
    bool recording() const noexcept { return recording_; }
    double startBeat() const noexcept { return startBeat_; }

    /**
     * 음 켜짐을 기록합니다.
     *
     * 같은 음을 누른 채 다시 누르면 앞 음표를 그 박에서 끝냅니다.
     * 뗀 박이 누른 박보다 앞이면 반복이 되돌아간 것이므로 반복 끝에서 끝냅니다.
     */
    void noteOn (double beat, int pitch, int velocity);
    void noteOff (double beat, int pitch);

    /**
     * 컨트롤러 값을 기록합니다.
     *
     * CC는 0..127이고 피치 벤드(kPitchBend)는 -1..1입니다.
     * 바로 앞 포인트와 같은 값은 기록하지 않습니다.
     * 같은 박의 포인트는 새 값으로 교체합니다.
     * 페달(64)은 step으로 기록합니다.
     */
    void controller (double beat, int controller, double value);

    /**
     * 화면에 표시할 음표를 반환합니다.
     *
     * 끝난 음표와 nowBeat까지 누르고 있는 음표를 반환합니다.
     */
    std::vector<Note> notesSoFar (double nowBeat) const;
    size_t noteCount() const noexcept { return notes_.size() + held_.size(); }
    bool empty() const noexcept { return notes_.empty() && held_.empty() && lanes_.empty(); }

    /**
     * 녹음을 끝내고 결과를 반환합니다.
     *
     * 누르고 있는 음표는 endBeat에서 끝냅니다.
     * 퀀타이즈와 펀치를 적용합니다.
     */
    RecordedTake finish (double endBeat);
    void cancel();

private:
    struct Held
    {
        double start = 0.0;
        int velocity = 100;
    };

    Note closedNote (int pitch, const Held& held, double endBeat) const;

    RecordOptions options_;
    bool recording_ = false;
    double startBeat_ = 0.0;
    std::vector<Note> notes_;
    std::map<int, Held> held_;
    std::map<int, AutomationLane> lanes_;
};

/**
 * 오토메이션에 포인트를 추가합니다.
 *
 * 같은 박의 포인트는 새 포인트로 교체하고 박 순서로 정렬합니다.
 */
void mergeLanePoints (AutomationLane& lane, const std::vector<AutomationPoint>& points);

} // namespace mr
