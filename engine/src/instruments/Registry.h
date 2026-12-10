/**
 * 악기 레지스트리입니다.
 *
 * 곡은 "instrument": "piano"처럼 이름만 적고 그 이름을 어떤 악기로 연주할지는 레지스트리에서 결정합니다.
 */
#pragma once

#include "timing/MeterMap.h"

#include "core/Diagnostics.h"
#include "instruments/Instrument.h"
#include "instruments/Profile.h"
#include "plugins/PluginHost.h"

#include <juce_core/juce_core.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace mr
{

struct InstrumentDef
{
    std::string name;

    /**
     * 종류(synth, vst3, au, sfz)
     */
    std::string type;

    /**
     * 프리셋(synth)
     */
    std::string preset;

    /**
     * 기본 SFZ 파일(sfz)
     *
     * 아티큘레이션마다 file을 따로 지정할 수도 있습니다.
     */
    juce::File file;

    /**
     * 모든 <region>에 덧붙일 옵코드(sfz)
     *
     * 예: "ampeg_attack_oncc102=0.45"
     */
    std::string sfzRegionOpcodes;

    /**
     * 플러그인
     *
     * vst3는 레지스트리 파일 기준의 .vst3 경로이고 au는 JUCE 식별자("AudioUnit:Synths/aumu,dls ,appl")입니다.
     */
    std::string plugin;

    /**
     * 한 파일에 플러그인이 여럿일 때 선택하는 이름
     *
     * plugin이 비어 있으면 캐시에서 이름으로 찾습니다.
     */
    std::string pluginName;
    PluginSettings pluginSettings;

    /**
     * 플러그인을 생성하기 전에 설정하는 환경 변수(vst3, au)
     *
     * 값은 레지스트리 기준 경로이고 이미 있는 변수는 그대로 둡니다.
     */
    std::map<std::string, juce::File> environment;

    /**
     * 플러그인이 샘플을 모두 읽기까지의 실제 시간(vst3, au)
     *
     * 상태를 적용한 뒤 플러그인이 백그라운드에서 샘플을 읽는 시간입니다.
     * 오프라인 렌더링이 그만큼 기다립니다.
     */
    double loadSeconds = 0.0;

    /**
     * 프리셋 위에 덮어쓰는 값(synth)
     */
    std::map<std::string, double> synthParameters;
    InstrumentProfile profile;
    double gainDb = 0.0;
    int transpose = 0;

    /**
     * 악기에 보내는 건반의 변환표(조옮김한 뒤의 건반 -> 악기의 건반)
     *
     * 드럼 세트를 GM 배치로 연주할 때 사용합니다.
     */
    std::map<int, int> keymap;

    /**
     * 건반의 이름(곡의 건반 -> "킥")
     *
     * 드럼과 타악기를 피아노 롤에 표시할 때 사용합니다.
     */
    std::map<int, std::string> keyNames;

    /**
     * 생성할 수 없을 때 대신 사용할 악기 이름
     */
    std::string fallback;
    std::string description;

    /**
     * 레지스트리 파일
     *
     * 비어 있으면 내장 악기입니다.
     */
    juce::File registryFile;

    /**
     * 진단용 경로("<파일>:$.instruments.<이름>")
     */
    std::string path;
};

class Registry
{
public:
    /**
     * 내장 synth.<preset> 악기들을 담은 레지스트리를 생성합니다.
     */
    Registry();

    void addFile (const juce::File& file, Diagnostics& diagnostics);

    /**
     * 곡 안의 악기 정의(이름에서 정의로)를 추가합니다.
     *
     * 상대 경로는 곡 파일의 폴더 기준입니다.
     */
    void addInline (const juce::var& table, const juce::File& songFile, const std::string& path, Diagnostics& diagnostics);
    const InstrumentDef* find (const std::string& name) const;
    std::vector<std::string> names() const;
    const std::map<std::string, InstrumentDef>& all() const noexcept { return defs_; }
    const std::vector<juce::File>& files() const noexcept { return files_; }

private:
    void addRoot (const juce::var& root, const juce::File& file, const std::string& rootPath, Diagnostics& diagnostics);

    std::map<std::string, InstrumentDef> defs_;
    std::vector<juce::File> files_;
};

/**
 * 기본 레지스트리 파일을 반환합니다.
 *
 * MUSIC_RENDER_REGISTRY 환경 변수의 파일이고 없으면 빌드에 고정된 engine/instruments/registry.json입니다.
 */
juce::File defaultRegistryFile();

class TempoMap;

struct InstrumentContext
{
    double sampleRate = 48000.0;
    int blockSize = 512;
    uint64_t seed = 0;

    /**
     * 플러그인의 플레이헤드가 사용하는 템포 맵
     */
    const TempoMap* tempo = nullptr;
    int beatsPerBar = 4;
    int beatUnit = 4;

    /**
     * 박자가 바뀌는 곡의 플레이헤드가 사용하는 박자 맵
     */
    std::shared_ptr<const MeterMap> meters;

    /**
     * 플러그인 캐시
     *
     * 비어 있으면 defaultPluginCache()를 사용합니다.
     */
    juce::File pluginCache;

    /**
     * 이 트랙에서 오토메이션이 있는 컨트롤러
     *
     * sfz 층 크로스페이드가 사용합니다.
     */
    std::vector<int> automated;

    /**
     * 트랙의 플러그인 설정
     *
     * 레지스트리 설정 뒤에 적용합니다.
     */
    const PluginSettings* trackPlugin = nullptr;

    /**
     * 트랙의 내장 신스 값
     *
     * 레지스트리 값 뒤에 적용합니다.
     */
    const std::map<std::string, double>* trackSynth = nullptr;
    std::string trackPluginPath;

    /**
     * 실시간 재생 여부
     *
     * true이면 샘플 읽기를 기다리지 않고 플러그인을 실시간 모드로 둡니다.
     */
    bool realtime = false;

    /**
     * 오디오 트랙의 클립
     */
    const std::vector<AudioClip>* trackClips = nullptr;

    /**
     * 클립 파일의 상대 경로 기준 폴더
     */
    juce::File songFolder;

    /**
     * 생성하면서 알릴 경고(읽지 못한 클립 파일)
     */
    std::vector<std::string>* warnings = nullptr;
};

/**
 * 레지스트리의 경로를 파일로 변환합니다.
 *
 * "${VAR}"와 "${VAR:-기본값}"을 환경 변수로 치환하고 상대 경로는 base 기준으로 해석합니다.
 */
juce::File resolveRegistryPath (const std::string& path, const juce::File& base);

struct CreatedInstrument
{
    std::unique_ptr<Instrument> instrument;

    /**
     * 실제로 생성한 악기 정의
     *
     * 대체되었으면 대체 악기의 정의입니다.
     */
    const InstrumentDef* def = nullptr;

    /**
     * 대체 사유 같은 알림
     */
    std::vector<std::string> notes;
};

/**
 * 레지스트리의 악기 name을 생성합니다.
 *
 * 실패하면 Failure("instrument", ...)를 던집니다.
 */
CreatedInstrument createInstrument (const Registry& registry, const std::string& name, const InstrumentContext& context);

} // namespace mr
