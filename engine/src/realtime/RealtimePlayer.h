/**
 * 실시간 재생기입니다.
 *
 * 오프라인 렌더러와 같은 트랙 체인(buildTrackChain)을 오디오 콜백의 블록마다 실행합니다.
 * 오프라인 렌더러와 다른 점은 세 가지입니다.
 * 버스와 마스터 효과는 블록 단위로 처리하고 레이턴시를 되돌리지 않습니다.
 * 목표 LUFS 대신 모니터 게인을 사용합니다.
 * 곡 끝의 페이드아웃을 하지 않습니다.
 * 그 밖의 신호(악기, 표현 단계, 트랙 효과, 페이더, 센드)는 오프라인과 같습니다.
 *
 * 생성은 메시지 스레드에서 하고 플러그인 악기가 없으면 어느 스레드에서나 합니다.
 * process()는 오디오 스레드에서만 호출합니다.
 * 재생, 정지, 위치 이동, 뮤트, 솔로, 모니터 게인은 어느 스레드에서나 원자 변수로 요청합니다.
 * apply(), updateTrack(), collectRetired(), audition*()은 한 스레드(보통 메시지 스레드)에서만 호출합니다.
 * 새 내용과 효과 체인은 그 스레드에서 생성하고 오디오 스레드가 다음 블록 처음에 교체합니다.
 * 이전 내용은 collectRetired()가 삭제합니다.
 */
#pragma once

#include "analysis/LoudnessMeter.h"

#include "composition/Composition.h"
#include "core/Diagnostics.h"
#include "core/Handoff.h"
#include "effects/Effects.h"
#include "mixer/Mixer.h"
#include "rendering/TrackChain.h"
#include "timing/TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

class Registry;
class WorkerPool;

struct PlayerOptions
{
    double sampleRate = 48000.0;

    /**
     * process()가 한 번에 처리하는 최대 샘플 수
     *
     * 넘으면 나눠 처리합니다.
     */
    int blockSize = 512;

    /**
     * 기본 레지스트리 뒤에 읽는 레지스트리
     */
    std::vector<juce::File> registries;
    bool useDefaultRegistry = true;
    std::optional<uint64_t> seed;
    juce::File pluginCache;

    /**
     * 트랙과 버스를 나눠 처리할 워커 스레드 수
     *
     * -1이면 코어 수에 맞추고 0이면 오디오 스레드 혼자 처리합니다.
     */
    int threads = -1;

    /**
     * 클립을 백그라운드 스레드에서 준비할지 여부
     *
     * 앱은 오디오 클립을 편집할 때 타임 스트레치와 음높이 렌더링을 백그라운드 스레드에서 합니다.
     * 준비하는 동안은 이전 소리를 재생합니다.
     * 오프라인 렌더링과 테스트는 바로 교체합니다.
     */
    bool prepareClipsInBackground = false;

    /**
     * 재생 버퍼 길이(초)
     *
     * 0보다 크면 재생기의 백그라운드 스레드가 재생 중에 이만큼 앞서 소리를 렌더링해 두고 process()는 꺼내기만 합니다.
     * 플러그인 악기나 메모리 부족으로 한 블록이 오래 걸려도 소리가 끊기지 않습니다.
     * 대신 편집과 음표 미리 듣기가 그만큼 늦게 들립니다.
     */
    double aheadSeconds = 0.0;
};

struct StereoPeak
{
    float left = 0.0f;
    float right = 0.0f;
};

struct PlayerTrackInfo
{
    std::string name;

    /**
     * 곡에 적힌 악기 이름
     */
    std::string instrument;

    /**
     * 실제로 사용한 레지스트리 이름
     */
    std::string resolved;

    /**
     * 악기 설명(sfz:violins 등)
     */
    std::string description;
    size_t notes = 0;
    int latencySamples = 0;
};

class RealtimePlayer
{
public:
    /**
     * 진행 콜백
     *
     * done/total은 악기를 생성한 트랙 수입니다.
     * 재생기 생성이 실패하면 Failure를 던집니다.
     */
    using Progress = std::function<void (size_t done, size_t total, const std::string& trackName)>;

    RealtimePlayer (const Composition& composition, const PlayerOptions& options, const Progress& progress = {});
    ~RealtimePlayer();

    // ---- 오디오 스레드 ----
    /**
     * out의 채널 1, 2에 스테레오를 출력합니다.
     *
     * 채널이 하나이면 왼쪽만 출력하고 셋 이상이면 나머지 채널은 비웁니다.
     */
    void process (float* const* out, int numChannels, int numSamples);

    /**
     * 입력과 함께 처리합니다.
     *
     * 입력 모니터링 트랙이 있으면 입력(앞 두 채널, 하나이면 양쪽에)을 그 트랙의 악기 위치에 더합니다.
     * 재생 버퍼가 켜져 있으면 입력을 사용하지 않습니다.
     */
    void process (float* const* out, int numChannels, int numSamples, const float* const* in, int numInputs);

    /**
     * 재생 버퍼(aheadSeconds)에 쌓인 샘플 수를 반환합니다.
     *
     * 오디오 스레드에서 읽습니다.
     */
    int aheadSamples() const noexcept;

    /**
     * 입력 모니터링 트랙을 설정합니다.
     *
     * 그 트랙(번호, -1이면 끄기)이 입력 소리를 트랙 체인(효과, 페이더, 센드)으로 출력합니다.
     * 어느 스레드에서나 호출합니다.
     */
    void setInputMonitor (int track) noexcept { inputMonitor_.store (track); }
    int inputMonitor() const noexcept { return inputMonitor_.load(); }

    // ---- 아무 스레드 ----
    void play();
    void stop();

    /**
     * from에서 재생해 to 샘플에서 정확히 멈춥니다.
     *
     * 위치는 to에 남습니다.
     * play, stop, seek는 이 끝을 해제합니다.
     */
    void playRange (int64_t from, int64_t to);

    /**
     * playRange로 재생 중인지 반환합니다.
     *
     * 재생 버퍼가 켜져 있으면 들리는 소리를 기준으로 합니다.
     * 백그라운드 스레드가 끝에 먼저 닿아도 쌓인 소리를 모두 꺼낼 때까지 재생 중입니다.
     */
    bool playingRange() const noexcept;
    bool isPlaying() const noexcept;

    /**
     * 백그라운드 스레드가 편집한 클립을 아직 준비하고 있는지 반환합니다(prepareClipsInBackground).
     */
    bool clipsPending() const;

    /**
     * 재생 위치를 이동합니다.
     *
     * 다음 블록에서 이동합니다.
     */
    void seek (int64_t sample);
    void seekSeconds (double seconds) { seek ((int64_t) std::llround (seconds * sampleRate_)); }

    /**
     * 지금 들리는 곡 위치를 반환합니다.
     *
     * 재생 버퍼가 켜져 있으면 버퍼에서 꺼낸 위치이고 아니면 소리를 렌더링하는 위치와 같습니다.
     */
    int64_t position() const noexcept { return aheadOwner_.load() != aheadDirect ? heard_.load() : position_.load(); }

    /**
     * 곡 위치의 소리가 출력에 나오기까지의 샘플 수를 반환합니다.
     *
     * 트랙 정렬과 마스터 효과의 레이턴시를 합한 값입니다.
     * 녹음한 입력을 제자리에 놓을 때 이 값을 뺍니다.
     */
    int outputLatencySamples() const noexcept { return outputLatency_.load(); }
    double positionSeconds() const noexcept { return (double) position() / sampleRate_; }
    int64_t length() const noexcept { return length_.load(); }
    double lengthSeconds() const noexcept { return (double) length_.load() / sampleRate_; }
    double sampleRate() const noexcept { return sampleRate_; }
    int blockSize() const noexcept { return blockSize_; }

    size_t trackCount() const noexcept { return tracks_.size(); }
    size_t busCount() const noexcept { return buses_.size(); }
    const PlayerTrackInfo& trackInfo (size_t index) const { return infos_.at (index); }

    /**
     * 마지막 블록에서 그 트랙의 악기가 소리를 내는 데 걸린 시간(초)을 반환합니다.
     *
     * 부하를 측정하는 명령줄이 읽습니다.
     */
    double trackRenderSeconds (size_t index) const;
    void setTrackMute (size_t index, bool mute);
    void setTrackSolo (size_t index, bool solo);
    bool trackMute (size_t index) const;
    bool trackSolo (size_t index) const;

    /**
     * 마지막으로 읽은 뒤의 최고값을 반환하고 0으로 되돌립니다.
     *
     * 미터에 사용합니다.
     * 트랙과 버스는 페이더 뒤, 마스터는 모니터 게인 뒤의 값입니다.
     */
    StereoPeak takeTrackPeaks (size_t index);

    /**
     * 좌우 가운데 큰 쪽의 최고값을 반환합니다.
     */
    float takeTrackPeak (size_t index);
    StereoPeak takeBusPeaks (size_t index);
    StereoPeak takeMasterPeaks();

    /**
     * 마스터의 라우드니스 미터(리미터 뒤, 메트로놈 앞)를 반환합니다.
     *
     * 측정을 다시 시작하려면 requestReset을 호출합니다.
     */
    LoudnessMeter& loudness() noexcept { return loudness_; }

    /**
     * 마스터의 가장 최근 소리(좌우 평균) count 샘플을 dest에 복사합니다.
     *
     * 스펙트럼에 사용합니다.
     * count는 16384까지이고 복사한 샘플 수를 반환합니다.
     */
    int copyMasterSamples (float* dest, int count) const noexcept;
    float takeMasterPeak (int channel);

    void setMonitorGainDb (double db);

    /**
     * 재생 버퍼(PlayerOptions::aheadSeconds)를 켜고 끕니다.
     *
     * 녹음과 입력 모니터링은 재생 버퍼를 끄고 오디오 스레드가 바로 소리를 렌더링합니다.
     * 변경은 다음 콜백에서 적용합니다.
     * 재생 중에 끄면 쌓아 둔 소리를 버리고 들린 위치에서 이어 갑니다.
     * 어느 스레드에서나 호출합니다.
     */
    void setRenderAhead (bool on);

    /**
     * 지금 백그라운드 스레드가 소리를 렌더링하는지 반환합니다.
     */
    bool renderAhead() const noexcept;

    /**
     * 재생 중에 재생 버퍼가 비어 무음을 낸 샘플 수를 반환합니다.
     *
     * 백그라운드 스레드가 따라오지 못한 경우입니다.
     * dropouts()는 그 횟수를 반환합니다.
     */
    int64_t dropoutSamples() const noexcept;
    int dropouts() const noexcept;

    /**
     * 트랙의 음표와 컨트롤러 오토메이션을 교체합니다.
     *
     * 악기와 효과는 그대로 둡니다.
     * 새 내용은 이 스레드에서 생성하고 오디오 스레드가 다음 블록 처음에 교체합니다.
     * 교체할 때 그 트랙의 울리는 음을 끄고 컨트롤러를 지금 위치의 값으로 다시 보냅니다.
     * 트랙이 악기 프로필과 맞지 않으면 Failure를 던지고 아무것도 변경하지 않습니다.
     */
    void updateTrack (size_t index, const TrackSpec& track);

    /**
     * 편집한 곡을 재생에 반영합니다.
     *
     * 재생기를 생성한 곡이나 마지막으로 반영한 곡과 비교해 바뀐 부분만 교체합니다.
     * 교체하는 부분은 음표와 오토메이션(updateTrack과 같습니다), 페이더와 밸런스, 뮤트와 솔로, 센드, 트랙과 버스와 마스터의 효과입니다.
     * 재생 중이면 페이더와 센드의 변화를 블록 하나에 걸쳐 연결합니다.
     * 효과 체인은 앞 체인의 상태를 이어받습니다.
     * 트랙의 플러그인 설정(state, program, parameters)이 바뀌었으면 그 플러그인에 적용하고 지금 값과 같은 설정은 적용하지 않습니다.
     * 플러그인이 있는 곡이면 메시지 스레드에서 호출합니다.
     * 다음 항목이 바뀌었으면 아무것도 변경하지 않고 false를 반환하고 재생기를 다시 생성해야 합니다.
     * 템포, 박자, 곡 전체의 연주 처리, 트랙과 버스의 목록과 이름, 악기와 악기 정의, 트랙 효과의 레이턴시나 사이드체인 연결, 목표 LUFS의 유무입니다.
     * 생성하다 실패하면 Failure를 던지고 아무것도 변경하지 않습니다.
     */
    bool apply (const Composition& edited);

    /**
     * 오디오 스레드가 내려놓은 이전 내용을 삭제합니다.
     *
     * apply와 updateTrack도 호출합니다.
     */
    void collectRetired();

    /**
     * 음 하나를 바로 미리 듣습니다(피아노 롤의 건반과 음표).
     *
     * 다음 블록 처음에 그 트랙의 악기로 보내고 멈춰 있어도 울립니다.
     * 재생과 같은 조옮김, 아티큘레이션(SFZ 파일의 채널, CC), 벨로시티 보정을 사용합니다.
     * 소리는 그 트랙의 표현 단계, 효과, 페이더, 센드를 지납니다.
     * 키스위치와 프로그램 체인지 아티큘레이션은 보내지 않습니다. 재생이 기억하는 악기 상태가 어긋나기 때문입니다.
     * CC 아티큘레이션은 음을 뗄 때 지금 위치의 컨트롤러 값으로 되돌립니다.
     * pitch는 곡의 음높이(조옮김 전)이고 뗄 때도 같은 값을 전달합니다.
     */
    void auditionNoteOn (size_t track, int pitch, int velocity, const std::string& articulation = {}, int channel = 1);
    void auditionNoteOff (size_t track, int pitch);
    void auditionAllOff();

    /**
     * 컨트롤러를 바로 보냅니다(MIDI 입력의 페달, 모듈레이션).
     *
     * 값은 0..127이고 kPitchBend는 0..16383입니다.
     * 위치를 이동하면 곡의 값으로 돌아갑니다.
     */
    void auditionController (size_t track, int controller, int value, int channel = 1);

    // ---- 반복 재생, 메트로놈, 카운트인 (아무 스레드) ----
    /**
     * 반복 구간(샘플)을 설정합니다.
     *
     * 반복이 켜져 있으면 끝 샘플에 닿을 때 시작 샘플로 돌아갑니다.
     * 돌아갈 때 울리는 음을 끄고 컨트롤러를 그 위치의 값으로 다시 보냅니다.
     * 끝이 시작보다 크지 않으면 반복 구간을 해제합니다.
     */
    void setLoopRange (int64_t startSample, int64_t endSample);
    void setLooping (bool on) { looping_.store (on); }
    bool looping() const noexcept { return looping_.load(); }
    bool hasLoopRange() const noexcept { return loopEnd_.load() > loopStart_.load(); }
    int64_t loopStart() const noexcept { return loopStart_.load(); }
    int64_t loopEnd() const noexcept { return loopEnd_.load(); }

    /**
     * 메트로놈을 켜고 끕니다.
     *
     * 재생 중 박마다 짧은 소리(마디 첫 박은 높은 소리)를 모니터 게인과 리미터 뒤에 더합니다.
     * 내보내기에는 들어가지 않습니다.
     */
    void setMetronome (bool on) { metronome_.store (on); }
    bool metronome() const noexcept { return metronome_.load(); }
    void setMetronomeGainDb (double db) { metronomeGainDb_.store (std::clamp (db, -40.0, 12.0)); }
    double metronomeGainDb() const noexcept { return metronomeGainDb_.load(); }

    /**
     * 지금 위치 앞의 bars 마디 동안 메트로놈만 울린 뒤(카운트인) 재생을 시작합니다.
     *
     * 0이면 play()와 같습니다.
     * 카운트인 동안 isPlaying()은 false이고 위치는 그대로입니다.
     * stop()과 seek()은 카운트인을 취소합니다.
     */
    void playWithCountIn (int bars);
    bool countingIn() const noexcept { return countInLeft_.load() > 0; }

    /**
     * 트랙의 악기가 플러그인이면 그 인스턴스를 반환합니다.
     *
     * 편집기 창과 상태 읽기에 사용하고 메시지 스레드에서 사용합니다.
     * 인스턴스는 재생기와 함께 사라집니다.
     */
    juce::AudioPluginInstance* pluginInstance (size_t track) const;

    /**
     * 효과 슬롯의 플러그인을 반환합니다.
     *
     * 메시지 스레드에서 호출합니다.
     * owner는 "track:<번호>", "bus:<번호>", "master"입니다.
     * 플러그인 효과가 아니면 nullptr을 반환합니다.
     * 체인을 교체하면 새 플러그인이 되고 설정만 바뀐 편집은 같은 플러그인에 적용합니다.
     */
    std::shared_ptr<juce::AudioPluginInstance> effectPlugin (const std::string& owner, size_t effect) const;
    double monitorGainDb() const noexcept { return monitorGainDb_.load(); }

    const std::vector<Diagnostic>& warnings() const noexcept { return warnings_; }
    const Composition& composition() const noexcept { return composition_; }
    const TempoMap& tempo() const noexcept { return tempo_; }

private:
    struct Track;
    struct Bus;
    struct MasterEffects;
    struct Fader;
    struct SendRouting;

    struct LiveEvent
    {
        size_t track = 0;

        /**
         * 지금 위치의 컨트롤러 값을 다시 보내는지 여부
         */
        bool resync = false;
        juce::MidiMessage message;
    };

    struct HeldNote
    {
        int channel = 1;
        int pitch = 60;

        /**
         * 아티큘레이션 CC를 보냈는지 여부
         */
        bool controllers = false;
    };

    struct Ahead;

    /**
     * 블록으로 나눠 processChunk를 호출합니다.
     */
    void renderDirect (float* const* out, int numChannels, int numSamples);

    /**
     * 오디오 스레드에서 재생 버퍼의 소리를 꺼냅니다.
     */
    void pullAhead (float* const* out, int numChannels, int numSamples);

    /**
     * 재생 버퍼의 백그라운드 스레드 루프입니다.
     */
    void aheadLoop();
    void wakeAhead() noexcept;
    void processChunk (float* const* out, int numChannels, int offset, int n);

    /**
     * 트랙을 악기에서 페이더 뒤까지 처리합니다.
     *
     * 합치기는 하지 않고 워커 스레드에서도 호출합니다.
     */
    void renderTrack (size_t index);
    void renderBus (size_t index);
    void applySeek (int64_t target);

    /**
     * 페이더를 적용합니다.
     *
     * clock은 정렬된 신호의 시계이고 오토메이션을 읽는 곡 위치를 찾는 데 사용합니다.
     */
    void applyFader (juce::AudioBuffer<float>& buffer, int n, Fader& fader, int64_t clock) const;
    void mixSends (Track& t, int n);
    std::unique_ptr<SendRouting> makeRouting (const std::vector<SendSpec>& sends) const;

    /**
     * 울리는 음을 모두 끄고 서스테인 페달을 뗍니다.
     *
     * 다음 블록 처음에 보냅니다.
     */
    void releaseAll();
    void releaseTrack (Track& t);

    /**
     * 커서를 이동하고 그 앞의 마지막 컨트롤러 값을 다시 보냅니다.
     */
    void resyncTrack (Track& t, int64_t target);

    /**
     * 재생하는 블록 처음에 앞당겨 켠 음을 다시 켭니다.
     *
     * 오디오 쪽에서 호출합니다.
     */
    void chaseTrack (Track& t, int64_t pos);

    /**
     * 교체할 내용이 있으면 교체합니다.
     *
     * 오디오 스레드에서 호출합니다.
     */
    void takeUpdates (int64_t pos);
    void updateLength();
    void pushLive (const LiveEvent& event);

    /**
     * 미리 들을 음을 트랙의 다음 블록에 추가합니다.
     *
     * 오디오 스레드에서 호출합니다.
     */
    void takeLiveEvents();

    struct Click
    {
        /**
         * 클릭 축의 샘플
         *
         * 재생 중에는 곡 샘플이고 카운트인 중에는 카운트인 시작부터 센 샘플입니다.
         */
        int64_t start = 0;
        bool accent = false;
        bool active = false;
    };
    void addClick (int64_t start, bool accent);

    /**
     * [pos, pos+n)의 박에 클릭을 배치합니다.
     *
     * 오디오 스레드에서 호출합니다.
     */
    void scheduleBeatClicks (int64_t pos, int n);
    void scheduleCountInClicks (int64_t elapsed, int n);

    /**
     * 클릭을 master_에 더합니다.
     */
    void renderClicks (int64_t axisPos, int n);
    void clearClicks();

    Composition composition_;
    TempoMap tempo_;

    /**
     * 메트로놈과 카운트인의 마디를 계산하는 박자 맵
     */
    MeterMap meters_;
    double sampleRate_ = 48000.0;
    int blockSize_ = 512;
    std::atomic<int64_t> length_ { 0 };
    int maxLatency_ = 0;

    /**
     * 가장 긴 버스 효과 레이턴시
     *
     * 트랙의 직접 신호는 이 값만큼, 버스는 이 값과의 차이만큼 늦춰 마스터에서 만나게 합니다.
     */
    int maxBusLatency_ = 0;
    DelayLine directAlign_;

    /**
     * 트랙 직접 신호의 합(마스터 앞)
     */
    juce::AudioBuffer<float> direct_;
    struct MasterKey { std::string source; DelayLine align; juce::AudioBuffer<float> signal; };

    /**
     * 마스터 컴프레서의 키
     *
     * 버스 레이턴시만큼 늦춘 트랙 신호입니다.
     */
    std::vector<std::unique_ptr<MasterKey>> masterKeys_;
    void prepareMasterKeys (const EffectChain& chain);

    /**
     * 효과 슬롯의 플러그인 표
     *
     * 메시지 스레드만 읽습니다.
     */
    std::map<std::string, std::vector<std::shared_ptr<juce::AudioPluginInstance>>> effectPlugins_;
    void notePlugins (const std::string& owner, EffectChain& chain);

    /**
     * 플러그인 효과의 설정을 지금 플러그인에 적용합니다.
     *
     * 지금 값과 다른 설정만 적용합니다.
     */
    void applyEffectPluginSettings (const std::string& owner, const std::vector<EffectSpec>& effects, std::vector<Diagnostic>& warnings);
    std::atomic<int> outputLatency_ { 0 };
    static int masterLatency (const MasterEffects& m);
    TrackChainOptions chainOptions_;

    /**
     * 트랙마다 마지막 음의 끝(초)
     */
    std::vector<double> lastNoteEnd_;

    /**
     * 레지스트리
     *
     * 악기 정의(def)를 가리키는 포인터가 유효하도록 함께 보관합니다.
     */
    std::unique_ptr<Registry> registry_;
    std::vector<std::unique_ptr<Track>> tracks_;
    std::vector<std::unique_ptr<Bus>> buses_;

    /**
     * 합치는 순서
     *
     * 사이드체인 키 트랙이 먼저 옵니다.
     */
    std::vector<size_t> order_;

    /**
     * 함께 처리해도 되는 트랙 묶음
     *
     * 키 트랙의 묶음이 먼저 옵니다.
     */
    std::vector<std::vector<size_t>> levels_;
    std::unique_ptr<WorkerPool> pool_;
    const std::vector<size_t>* currentLevel_ = nullptr;
    int64_t chunkPos_ = 0;

    /**
     * 이 블록의 첫 샘플의 시계
     */
    int64_t chunkClock_ = 0;
    int chunkN_ = 0;

    /**
     * 콜백 안에서 이 조각의 위치
     *
     * 입력을 읽을 때 사용합니다.
     */
    int chunkOffset_ = 0;

    /**
     * 이 콜백의 입력
     *
     * process 안에서만 유효합니다.
     */
    const float* const* input_ = nullptr;
    int numInputs_ = 0;
    std::atomic<int> inputMonitor_ { -1 };
    bool chunkPlaying_ = false, chunkAnySolo_ = false;
    std::map<std::string, size_t> trackIndex_;
    std::map<std::string, size_t> busIndex_;

    /**
     * 이번 블록에서 페이더와 센드의 변화를 연결하는지 여부
     *
     * 앞 블록이 재생 중이었을 때 true입니다.
     */
    bool chunkRamp_ = false;
    juce::AudioBuffer<float> silence_;
    std::vector<PlayerTrackInfo> infos_;
    std::vector<Diagnostic> warnings_;

    // 시계(처리한 샘플 수)와 곡 위치의 기록입니다. 늦어진 신호의 오토메이션과 덕킹이 되돌아간 뒤와 멈춘 동안에도 자기 곡 위치를 읽습니다.
    int64_t clock_ = 0;
    SongTimeline timeline_;

    std::unique_ptr<Fader> masterFader_;

    /**
     * 마스터 효과
     *
     * 목표 LUFS가 있으면 끝의 리미터는 모니터 게인 뒤에 둡니다.
     */
    std::unique_ptr<MasterEffects> masterEffects_;
    std::unique_ptr<Handoff<MasterEffects>> nextMasterEffects_;
    juce::AudioBuffer<float> master_;

    juce::AbstractFifo liveFifo_ { 1024 };
    std::vector<LiveEvent> liveEvents_ = std::vector<LiveEvent> (1024);

    /**
     * 누르고 있는 음(트랙, 곡의 음높이)
     *
     * 메시지 스레드에서 사용합니다.
     */
    std::map<std::pair<size_t, int>, HeldNote> held_;

    std::atomic<bool> playing_ { false };
    std::atomic<int64_t> position_ { 0 };
    std::atomic<int64_t> seekRequest_ { -1 };

    /**
     * playRange의 끝
     *
     * 없으면 -1입니다.
     */
    std::atomic<int64_t> stopAt_ { -1 };
    std::atomic<int64_t> loopStart_ { 0 }, loopEnd_ { 0 };
    std::atomic<bool> looping_ { false };
    std::atomic<bool> metronome_ { false };
    std::atomic<double> metronomeGainDb_ { -6.0 };

    /**
     * 남은 카운트인 샘플
     *
     * 0이면 카운트인 중이 아닙니다.
     */
    std::atomic<int64_t> countInLeft_ { 0 };

    // 아래 값은 playWithCountIn이 기록하고 카운트인 동안 오디오 스레드가 읽습니다.
    int64_t countInTotal_ = 0;

    /**
     * 카운트인 시작부터 센 클릭 위치(샘플)
     */
    std::array<int64_t, 64> countInClickAt_ {};
    std::array<bool, 64> countInAccent_ {};
    int countInClicks_ = 0;
    std::array<Click, 8> clicks_ {};
    std::atomic<double> monitorGainDb_ { 0.0 };
    std::atomic<float> masterPeak_[2];
    LoudnessMeter loudness_;
    static constexpr int tapSize = 32768;

    /**
     * 마스터 소리의 링 버퍼(좌우 평균)
     */
    std::unique_ptr<float[]> tap_;
    std::atomic<uint32_t> tapWrite_ { 0 };
    bool wasPlaying_ = false;
    float monitorGain_ = 1.0f;

    /**
     * 재생 버퍼의 소리를 렌더링하는 주체
     *
     * 오디오 스레드, 백그라운드 스레드, 백그라운드 스레드가 반환한 상태 가운데 하나입니다.
     * 반환한 상태는 다음 콜백에서 오디오 스레드가 전달받습니다.
     */
    static constexpr int aheadDirect = 0, aheadRunning = 1, aheadReturned = 2;
    std::atomic<int> aheadOwner_ { aheadDirect };

    /**
     * 재생 버퍼에서 꺼낸 곡 위치
     */
    std::atomic<int64_t> heard_ { 0 };

    /**
     * 마지막으로 꺼낸 블록의 상태
     *
     * 세대 << 2 | 범위 재생 << 1 | 위치 이동 여부입니다.
     * 세대가 바뀌면 낡은 값입니다.
     */
    std::atomic<uint64_t> heardState_ { 0 };
    bool heardMoving (bool range = false) const noexcept;

    /**
     * 재생 버퍼
     *
     * 소멸자가 백그라운드 스레드를 먼저 멈춥니다.
     */
    std::unique_ptr<Ahead> ahead_;
};

} // namespace mr
