/**
 * 곡의 구조를 변경하는 편집의 순수 함수입니다.
 *
 * 트랙 목록, 마커, 시간 범위를 편집합니다.
 * 모든 함수는 곡 JSON 트리(root)를 입력받아 수정한 깊은 사본을 반환합니다.
 * 원래 객체의 다른 필드(주석, 가사, 모르는 키)는 그대로 남습니다.
 */
#pragma once

#include "composition/Composition.h"

#include <juce_core/juce_core.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mr
{

// ---- 트랙 목록 ----

/**
 * 겹치지 않는 트랙 이름을 반환합니다.
 *
 * base가 비어 있으면 그대로 반환하고 아니면 "base 2", "base 3" 가운데 처음 비어 있는 이름을 반환합니다.
 * base 끝의 번호는 떼고 셉니다.
 */
std::string uniqueTrackName (const juce::var& root, const std::string& base);
juce::var newTrackJson (const std::string& name, const std::string& instrument);

/**
 * index 위치에 트랙을 삽입합니다.
 *
 * index가 트랙 수와 같으면 맨 뒤에 추가합니다.
 * 이름이 겹치면 uniqueTrackName으로 새 이름을 붙입니다.
 */
juce::var withTrackInserted (const juce::var& root, size_t index, const juce::var& track);

/**
 * index 위치의 트랙을 삭제합니다.
 *
 * 삭제한 트랙을 키로 사용하던 컴프레서의 sidechain을 해제하고 해제한 수를 clearedSidechains에 기록합니다.
 */
juce::var withTrackRemoved (const juce::var& root, size_t index, int* clearedSidechains = nullptr);

/**
 * 트랙의 사본을 바로 아래에 삽입합니다.
 *
 * 사본의 이름은 uniqueTrackName으로 붙입니다.
 */
juce::var withTrackDuplicated (const juce::var& root, size_t index);

/**
 * 트랙 이름을 변경합니다.
 *
 * 트랙, 버스, 마스터에서 컴프레서의 sidechain이 이전 이름을 가리키면 새 이름으로 변경합니다.
 */
juce::var withTrackRenamed (const juce::var& root, size_t index, const std::string& name);
juce::var withTrackMoved (const juce::var& root, size_t from, size_t to);

/**
 * 트랙의 color("#rrggbb")를 설정합니다.
 *
 * colour가 비어 있으면 color를 삭제합니다.
 */
juce::var withTrackColour (const juce::var& root, size_t index, const std::string& colour);

// ---- 마커 (최상위 markers: [{ "beat", "name" }], 박 오름차순) ----

// 아래 함수는 새 markers 값을 반환하고 마커가 없으면 void를 반환합니다.
// 편집한 마커의 새 번호를 index에 기록합니다. 삭제에서는 index를 사용하지 않습니다.
juce::var withMarkerAdded (const juce::var& root, double beat, const std::string& name, size_t* index = nullptr);
juce::var withMarkerMoved (const juce::var& root, size_t marker, double beat, size_t* index = nullptr);
juce::var withMarkerRenamed (const juce::var& root, size_t marker, const std::string& name);
juce::var withMarkerRemoved (const juce::var& root, size_t marker);

// ---- 시간 범위 ----

/**
 * 오토메이션 하나에서 [from, to) 범위를 잘라 냅니다.
 *
 * 포인트의 박은 그대로 두고 범위 밖의 값을 유지합니다.
 * 결과의 0박이 범위의 처음입니다.
 */
AutomationLane sliceLane (const AutomationLane& lane, double from, double to);

/**
 * 오토메이션의 [from, to)를 content로 교체합니다.
 *
 * content는 길이가 length이고 처음이 0박입니다.
 * 뒤쪽은 length - (to - from)만큼 밉니다.
 * content가 비어 있으면 그 위치는 앞뒤 값을 연결합니다.
 */
AutomationLane replaceLaneSpan (const AutomationLane& lane, double from, double to, const AutomationLane& content, double length);

/**
 * 트랙 하나에서 복사한 범위의 내용입니다.
 *
 * 음표 객체(시작은 범위 처음부터의 박), 오디오 클립(범위 안의 부분), 오토메이션을 담습니다.
 * 오토메이션의 키는 "cc1", "pitchBend"(컨트롤러), "effects/<번호>:<종류>/<파라미터>"(효과 파라미터), "sends/<버스>"(센드 크기)입니다.
 */
struct ClipTrack
{
    juce::Array<juce::var> notes;
    juce::Array<juce::var> clips;
    std::map<std::string, AutomationLane> lanes;
};

struct ArrangeClip
{
    double lengthBeats = 0.0;

    /**
     * 선택한 트랙의 순서대로 담은 내용
     */
    std::vector<ClipTrack> tracks;
    bool empty() const noexcept { return tracks.empty() || lengthBeats <= 0.0; }
    size_t noteCount() const noexcept;
};

// 아래 함수는 오디오 클립을 범위 경계에서 분할하고 파일 안의 시작 위치를 이동합니다.
// 길이가 적히지 않은 클립은 songFolder로 파일 길이를 읽고 songFolder가 비어 있으면 끝이 없는 클립으로 간주합니다.

/**
 * 트랙들의 [from, to) 범위를 복사합니다.
 *
 * 그 안에서 시작한 음표, 클립의 그 부분, 오토메이션을 담습니다.
 * 음표의 끝은 to에서 자릅니다.
 */
ArrangeClip copyRange (const juce::var& root, const std::vector<size_t>& tracks, double from, double to, const juce::File& songFolder = {});

/**
 * 트랙들의 [from, to) 내용을 삭제합니다.
 *
 * 그 안에서 시작한 음표, 클립의 그 부분, 오토메이션의 포인트를 삭제하고 앞뒤 값은 유지합니다.
 * 앞에서 들어오는 음표는 from에서 자릅니다.
 */
juce::var withRangeCleared (const juce::var& root, const std::vector<size_t>& tracks, double from, double to, const juce::File& songFolder = {});

/**
 * clip을 firstTrack부터 차례로 at 위치에 붙여넣습니다.
 *
 * 그 위치의 내용은 삭제하고 삽입합니다.
 * 트랙이 모자라면 남는 내용은 버립니다.
 * 효과 파라미터 오토메이션은 같은 번호에 같은 종류의 효과가 있을 때만 붙여넣고 센드는 같은 버스로 가는 센드가 있을 때만 붙여넣습니다.
 */
juce::var withClipPasted (const juce::var& root, const ArrangeClip& clip, size_t firstTrack, double at, const juce::File& songFolder = {});

/**
 * 곡 전체의 at 위치에 length 박을 삽입합니다.
 *
 * 음표, 클립, 오토메이션(트랙, 버스, 마스터), 템포, 마커, 반복 구간, render.endBeat를 이동합니다.
 */
juce::var withTimeInserted (const juce::var& root, double at, double length, const juce::File& songFolder = {});

/**
 * 곡 전체에서 [from, to)를 삭제하고 뒤쪽을 당깁니다.
 */
juce::var withTimeDeleted (const juce::var& root, double from, double to, const juce::File& songFolder = {});

// ---- 구간 (마커에서 다음 마커까지, 마지막 구간은 곡의 끝까지) ----

struct Section
{
    std::string name;

    /**
     * 시작과 끝 박
     */
    double start = 0.0, end = 0.0;

    /**
     * markers의 번호
     */
    size_t marker = 0;
};

/**
 * 곡의 끝 박을 반환합니다.
 *
 * render.endBeat가 있으면 그 값을 반환하고 없으면 가장 늦은 음표와 클립의 끝을 마디선으로 올린 박을 반환합니다.
 */
double songEndBeat (const juce::var& root, const juce::File& songFolder = {});

/**
 * 곡의 구간 목록을 반환합니다.
 *
 * 길이가 0인 구간은 제외합니다.
 */
std::vector<Section> sectionsOf (const juce::var& root, const juce::File& songFolder = {});

/**
 * 원래 곡의 박 범위 spans를 차례로 0박부터 이어 붙이고 tailFrom 뒤를 그 뒤에 둔 곡을 반환합니다.
 *
 * 음표, 클립, 오토메이션(트랙, 버스, 마스터), 템포, 박자 변경, 조 변경, 마커가 범위를 따라갑니다.
 * 범위마다 그 처음의 박자, 조, 템포를 다시 설정합니다.
 * 반복 구간과 render.endBeat는 들어 있던 범위를 따라가고 빠진 범위에 있던 반복 구간은 삭제합니다.
 * 범위 경계에 걸친 음표는 끝에서 자릅니다.
 */
juce::var withSpansArranged (const juce::var& root, const std::vector<std::pair<double, double>>& spans, double tailFrom,
                             const juce::File& songFolder = {});
// 아래 세 함수는 구간을 before번째 구간 앞으로 이동하거나 바로 뒤에 복제하거나 삭제합니다. before가 구간 수와 같으면 맨 뒤로 이동합니다.
// 구간의 경계가 마디선이 아니거나 번호가 틀리면 void를 반환하고 error에 이유를 기록합니다.
juce::var withSectionMoved (const juce::var& root, size_t section, size_t before, std::string* error = nullptr, const juce::File& songFolder = {});
juce::var withSectionDuplicated (const juce::var& root, size_t section, std::string* error = nullptr, const juce::File& songFolder = {});
juce::var withSectionDeleted (const juce::var& root, size_t section, std::string* error = nullptr, const juce::File& songFolder = {});

/**
 * 트랙 템플릿 { "name", "track", "instrument"? }을 생성합니다.
 *
 * track은 소리와 처리(악기, 아티큘레이션, 조옮김, synth, plugin, mixer, effects, sends, output, color, performance)만 남긴 사본입니다.
 * 음표, 클립, 컨트롤러 오토메이션, 믹서와 효과와 센드의 오토메이션, 폴더는 제외합니다.
 * 곡 안에서 정의한 악기이면 그 정의를 instrument에 담고 상대 경로의 file은 songFolder 기준의 절대 경로로 변환합니다.
 */
juce::var trackTemplateOf (const juce::var& root, size_t track, const std::string& name, const juce::File& songFolder = {});

/**
 * 템플릿으로 index 위치에 새 트랙을 삽입합니다.
 *
 * 새 트랙의 이름은 비어 있는 이름입니다.
 * 곡에 없는 버스로 가는 센드와 출력, 곡에 없는 트랙을 키로 사용하는 사이드체인은 제외하고 그 수를 dropped에 기록합니다.
 * 곡에 없는 악기 정의는 곡의 instruments에 추가합니다.
 * templ이 템플릿이 아니면 void를 반환합니다.
 */
juce::var withTrackFromTemplate (const juce::var& root, size_t index, const juce::var& templ, int* dropped = nullptr);

/**
 * 기본 트랙 템플릿 목록(id와 템플릿)을 반환합니다.
 *
 * 보컬, 드럼 세트, 그랜드 피아노, 베이스 기타, 신스 리드, 신스 패드, 현악 합주가 있습니다.
 */
const std::vector<std::pair<std::string, juce::var>>& factoryTrackTemplates();

/**
 * 곡의 템포를 오디오 클립의 연주에 맞춥니다.
 *
 * beats(파일의 초, 오름차순)의 첫 박을 마디 머리에 두고 박마다 템포 포인트를 두어 곡의 박이 연주의 박에 놓이게 합니다.
 * 첫 박 앞은 첫 간격의 템포입니다.
 * 클립은 타임 스트레치하지 않으므로 sourceBpm, stretch, warp를 삭제하고 첫 박이 마디 머리에 오도록 이동합니다.
 * 그 마디는 클립의 현재 위치에 가까운 마디이고 곡의 처음보다 앞이면 뒤의 마디입니다.
 * 다른 트랙의 음표와 오토메이션은 박 위치에 남습니다.
 * 박이 셋보다 적으면 void를 반환합니다.
 */
juce::var withTempoFollowingClip (const juce::var& root, size_t track, size_t clip, const std::vector<double>& beats, const MeterMap& meters);

// ---- 오토메이션 키 ----

/**
 * 트랙의 모든 오토메이션을 반환합니다.
 *
 * 키는 "cc1", "pitchBend"(컨트롤러), "mixer/gainDb", "mixer/pan"(페이더와 밸런스), "sends/<버스>"(센드 크기), "effects/<번호>:<종류>/<파라미터>"(효과 파라미터)입니다.
 */
std::map<std::string, AutomationLane> trackAutomationLanes (const juce::var& track);

/**
 * key의 오토메이션을 교체한 트랙의 깊은 사본을 반환합니다.
 *
 * 빈 오토메이션이면 삭제합니다.
 * key가 가리키는 센드나 효과가 없으면 트랙을 그대로 반환합니다.
 */
juce::var withTrackAutomation (const juce::var& track, const std::string& key, const AutomationLane& lane);

/**
 * 파싱한 트랙에서 key의 오토메이션을 반환합니다.
 *
 * 없으면 빈 오토메이션을 반환합니다.
 */
AutomationLane automationLaneOf (const TrackSpec& track, const std::string& key);

/**
 * 두 트리의 최상위 속성 가운데 바뀐 속성을 반환합니다.
 *
 * 변경을 편집 하나로 반영할 때 사용합니다.
 */
std::vector<juce::Identifier> changedProperties (const juce::var& before, const juce::var& after);

} // namespace mr
