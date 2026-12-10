/**
 * JUCE로 VST3와 AU 플러그인을 호스팅합니다.
 *
 * 검색, 메타데이터 캐시, 파라미터와 상태, 오프라인 렌더링용 악기를 다룹니다.
 */
#pragma once

#include "core/Diagnostics.h"
#include "instruments/Instrument.h"
#include "plugins/PluginSettings.h"
#include "timing/MeterMap.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

class TempoMap;

struct PluginHostContext
{
    double sampleRate = 48000.0;
    int blockSize = 512;
    const TempoMap* tempo = nullptr;
    int beatsPerBar = 4;
    int beatUnit = 4;

    /**
     * 실시간 모드 여부
     *
     * false이면 플러그인을 오프라인(non-realtime) 모드로 준비합니다.
     */
    bool realtime = false;

    /**
     * 박자 맵
     *
     * 있으면 마디와 박자를 이 맵에 따라 알립니다.
     */
    std::shared_ptr<const MeterMap> meters;
};

class PluginHost
{
public:
    static PluginHost& get();

    /**
     * 플러그인을 검색합니다.
     *
     * format은 "vst3" 또는 "au"입니다.
     * paths가 비어 있으면 그 형식의 기본 위치에서 검색합니다.
     */
    std::vector<juce::PluginDescription> scan (const std::string& format, const std::vector<std::string>& paths,
                                               std::vector<Diagnostic>& problems);

    std::unique_ptr<juce::AudioPluginInstance> load (const std::string& format, const std::string& fileOrIdentifier,
                                                     const std::string& nameFilter, double sampleRate, int blockSize,
                                                     juce::PluginDescription& chosen, std::string& error);

    bool supports (const std::string& format) const;

    /**
     * 사용자가 직접 지정한 플러그인의 위치를 허용합니다.
     *
     * 명령줄 인자와 테스트가 지정한 파일이나 폴더에 사용합니다.
     * 허용한 플러그인은 설치된 플러그인 폴더 밖에 있어도 불러옵니다.
     */
    void allowLocation (const std::string& path);

private:
    PluginHost();
    juce::AudioPluginFormat* formatFor (const std::string& format) const;

    bool locationAllowed (const juce::File& plugin) const;
    juce::AudioPluginFormatManager manager_;

    /**
     * allowLocation으로 허용한 실제 경로
     */
    std::vector<std::string> allowed_;
};

/**
 * 곡과 레지스트리가 가리키는 VST3를 불러와도 되는지 판단합니다.
 *
 * 아래 위치 안에 있거나 cache에 있는 플러그인만 허용합니다.
 * - 설치된 플러그인 폴더(VST3의 기본 검색 위치, /Library/Audio/Plug-Ins, ~/Library/Audio/Plug-Ins)
 * - external/plugins (MUSIC_RENDER_PLUGINS)
 * - MUSIC_RENDER_PLUGIN_PATH의 폴더(콜론으로 구분)
 *
 * 곡 폴더에 딸려 온 플러그인이 곡을 열 때 실행되지 않게 합니다.
 * 링크와 ..을 해석한 실제 경로로 비교합니다.
 */
bool pluginLocationAllowed (const juce::File& plugin, const juce::File& cache);

juce::var describeEntry (const juce::PluginDescription& d);
juce::var describeInstance (juce::AudioPluginInstance& instance, const juce::PluginDescription& d);

/**
 * 상태, 프로그램, 파라미터 순으로 플러그인에 적용합니다.
 *
 * 적은 파라미터가 상태를 덮어씁니다.
 * 발견한 문제는 problems에 추가합니다.
 * onlyChanges이면 현재 값과 같은 것은 다시 적용하지 않습니다.
 * 상태는 바이트가 같을 때, 파라미터는 정규화 값이 같을 때 같다고 간주합니다.
 */
void applyPluginSettings (juce::AudioPluginInstance& instance, const PluginSettings& settings,
                          const std::string& path, std::vector<Diagnostic>& problems, bool onlyChanges = false);

/**
 * 설정을 적용하지 않고 문제만 찾습니다.
 *
 * 없는 파라미터, 범위 밖의 프로그램, base64가 아닌 상태를 찾습니다.
 */
void checkPluginSettings (juce::AudioPluginInstance& instance, const PluginSettings& settings,
                          const std::string& path, std::vector<Diagnostic>& problems);

/**
 * 플러그인의 현재 상태를 base64로 반환합니다.
 */
std::string pluginStateBase64 (juce::AudioPluginInstance& instance);

/**
 * 플러그인 악기를 생성합니다.
 *
 * settings(레지스트리 항목)를 적용한 다음 extra(트랙의 설정)를 적용합니다.
 */
std::unique_ptr<Instrument> makePluginInstrument (const std::string& format, const std::string& fileOrIdentifier,
                                                  const std::string& nameFilter, const PluginSettings& settings,
                                                  const PluginHostContext& context, const std::string& path, std::string& error,
                                                  const PluginSettings* extra = nullptr, const std::string& extraPath = {});

/**
 * plugins scan이 사용하는 메타데이터 캐시 파일을 반환합니다.
 *
 * 기본값은 ~/.cache/music-render/plugins.json입니다.
 */
juce::File defaultPluginCache();
void writePluginCache (const juce::File& file, const std::vector<juce::PluginDescription>& plugins);
std::optional<juce::PluginDescription> findCachedPlugin (const juce::File& cache, const std::string& format, const std::string& name);

/**
 * 플러그인을 사용하는 동안 유지해야 하는 JUCE 런타임(메시지 스레드)과 플러그인 호스트입니다.
 *
 * main의 지역 변수로 둡니다.
 * 정적 변수로 두면 프로세스가 끝날 때 JUCE의 다른 정적 객체보다 늦게 정리되어 프로세스가 비정상 종료합니다.
 */
class HostSession
{
public:
    HostSession();
    ~HostSession();
    HostSession (const HostSession&) = delete;
    HostSession& operator= (const HostSession&) = delete;

    static bool active();
};

} // namespace mr
