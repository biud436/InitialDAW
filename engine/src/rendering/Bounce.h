/**
 * 트랙 하나를 그 트랙 체인의 소리로 오디오 파일에 바운스합니다.
 *
 * 준비 단계와 실행 단계를 나눕니다.
 * 플러그인 악기는 준비 단계에서 메시지 스레드로 생성합니다.
 */
#pragma once

#include "composition/Composition.h"
#include "rendering/OfflineRenderer.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

namespace mr
{

struct BounceOptions
{
    double sampleRate = 48000.0;
    int bitDepth = 24;

    /**
     * 페이더 뒤에서 바운스하는지 여부
     *
     * true이면 페이더와 밸런스(오토메이션 포함)까지 적용합니다.
     * false이면 악기와 트랙 효과까지만 적용합니다.
     */
    bool postFader = false;
    const std::atomic<bool>* cancel = nullptr;
    std::atomic<float>* progress = nullptr;
    juce::File pluginCache;
    bool useDefaultRegistry = true;
};

struct BounceResult
{
    /**
     * 소리가 없는지 여부
     *
     * true이면 파일을 저장하지 않았습니다.
     */
    bool silent = false;
    juce::File file;

    /**
     * 소리가 시작되는 마디의 첫 박
     */
    double startBeat = 0.0;
    double lengthSeconds = 0.0;
    double peakDb = -1.0e9;
    std::vector<Diagnostic> warnings;
};

/**
 * 바운스에 사용하는 곡을 반환합니다.
 *
 * track과 그 트랙의 사이드체인 키 트랙만 울리고 솔로 설정은 삭제합니다.
 * 버스와 마스터의 효과와 목표 LUFS는 제거합니다.
 */
Composition bounceComposition (const Composition& composition, size_t track);

class BounceRender
{
public:
    /**
     * 바운스를 준비하고 악기를 생성합니다.
     */
    BounceRender (const Composition& composition, size_t track, const BounceOptions& options);
    ~BounceRender();
    BounceRender (const BounceRender&) = delete;
    BounceRender& operator= (const BounceRender&) = delete;

    /**
     * output에 24비트 WAV를 저장합니다.
     *
     * output이 이미 있으면 실패합니다.
     * 소리의 앞은 소리가 시작되는 마디의 첫 박에서 자르고 끝은 마지막 소리 뒤 0.1초에서 자릅니다.
     */
    BounceResult run (const juce::File& output);

private:
    Composition composition_;
    std::string trackName_;
    BounceOptions options_;
    juce::File stemsDir_;
    std::unique_ptr<OfflineRender> render_;
};

} // namespace mr
