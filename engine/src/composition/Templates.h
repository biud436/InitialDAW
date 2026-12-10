/**
 * 곡 템플릿입니다.
 *
 * 편성, 믹서, 효과, 버스, 마스터, 템포와 박자만 갖춘 빈 곡입니다(templates/<id>.json).
 * 템플릿 파일은 tools/make-templates.py가 작성합니다.
 * 새 곡은 템플릿을 복사해 제목을 붙이고 metadata.template에 템플릿 id만 남깁니다.
 */
#pragma once

#include "core/Diagnostics.h"

#include <juce_core/juce_core.h>

#include <optional>
#include <string>
#include <vector>

namespace mr
{

struct SongTemplate
{
    /**
     * 확장자를 뺀 파일 이름
     */
    std::string id;

    /**
     * metadata.template.name
     */
    std::string name;
    std::string description;

    /**
     * 템플릿을 생성한 곡의 폴더 이름
     */
    std::string source;

    /**
     * 템플릿을 생성한 곡의 제목
     */
    std::string sourceTitle;
    int order = 0;
    juce::File file;
    double bpm = 120.0;
    int beatsPerBar = 4, beatUnit = 4;
    std::optional<double> targetLufs;
    bool loop = false;
    double loopStartBeat = 0.0, loopEndBeat = 0.0;
    std::vector<std::string> trackNames;
    std::vector<std::string> instruments;
};

/**
 * 템플릿 폴더를 반환합니다.
 *
 * MUSIC_RENDER_TEMPLATES 환경 변수의 폴더이고 없으면 저장소의 templates/입니다.
 */
juce::File defaultTemplateDirectory();

/**
 * 폴더의 템플릿을 order, id 순으로 반환합니다.
 *
 * 읽지 못하는 파일은 경고로 알리고 건너뜁니다.
 */
std::vector<SongTemplate> listTemplates (const juce::File& directory, Diagnostics& diagnostics);

/**
 * 새 곡의 JSON을 앱의 저장 형식으로 반환합니다.
 *
 * 템플릿의 설명은 삭제하고 metadata.template에 id만 남깁니다.
 */
std::string songFromTemplate (const SongTemplate& songTemplate, const std::string& title);

/**
 * 새 곡을 output에 저장합니다.
 *
 * 파일이 이미 있으면 곡 파일을 덮어쓰지 않고 Failure("io")를 던집니다.
 */
void createSongFromTemplate (const SongTemplate& songTemplate, const std::string& title, const juce::File& output);

} // namespace mr
