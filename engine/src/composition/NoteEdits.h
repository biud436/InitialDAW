/**
 * 음표 편집의 순수 함수입니다.
 *
 * 음표 목록과 선택한 음표의 번호(오름차순)를 입력받아 새 목록과 새 선택을 반환합니다.
 * 시작은 0 아래로, 음높이는 0..127 밖으로, 벨로시티는 1..127 밖으로 나가지 않습니다.
 */
#pragma once

#include "composition/Document.h"

#include <cstdint>
#include <vector>

namespace mr
{

using NoteSelection = std::vector<size_t>;

struct NoteEditResult
{
    std::vector<EditNote> notes;
    NoteSelection selection;
};

/**
 * 선택한 음표 전체를 같은 양만큼 이동합니다.
 *
 * 허용 범위를 넘으면 넘지 않는 데까지만 이동합니다.
 */
NoteEditResult moveNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, double deltaBeats, int deltaPitch);

/**
 * 원본은 그대로 두고 이동한 사본을 추가합니다.
 *
 * 새 선택은 사본입니다.
 */
NoteEditResult copyNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, double deltaBeats, int deltaPitch);

/**
 * 길이에 deltaBeats를 더합니다.
 *
 * 길이는 minLength 아래로 내려가지 않습니다.
 */
NoteEditResult resizeNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, double deltaBeats, double minLength);
NoteEditResult setVelocity (const std::vector<EditNote>& notes, const NoteSelection& selection, int velocity);

/**
 * 선택한 음표의 아티큘레이션을 설정합니다.
 *
 * 빈 문자열은 트랙의 기본값입니다.
 */
NoteEditResult setArticulation (const std::vector<EditNote>& notes, const NoteSelection& selection, const std::string& articulation);
NoteEditResult offsetVelocity (const std::vector<EditNote>& notes, const NoteSelection& selection, int delta);

/**
 * 시작을 가장 가까운 격자로 퀀타이즈합니다.
 *
 * 길이는 그대로 둡니다.
 * 선택이 비어 있으면 모든 음표에 적용합니다.
 */
NoteEditResult quantizeNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, double grid);
NoteEditResult deleteNotes (const std::vector<EditNote>& notes, const NoteSelection& selection);

// ---- 음표 다듬기 (선택이 비면 모든 음표) ----

struct QuantizeOptions
{
    double grid = 0.25;

    /**
     * 강도(0..1)
     *
     * 격자까지의 거리 가운데 끌어오는 비율입니다.
     */
    double strength = 1.0;

    /**
     * 스윙(0..1)
     *
     * 둘째 격자 칸을 늦춥니다.
     * 1이면 셋잇단의 위치(grid/3)입니다.
     */
    double swing = 0.0;

    /**
     * 끝도 퀀타이즈하는지 여부
     *
     * 길이는 격자 하나보다 짧아지지 않습니다.
     */
    bool ends = false;
};
NoteEditResult quantizeNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, const QuantizeOptions& options);

/**
 * 선택한 음표의 벨로시티를 평균을 중심으로 factor배 합니다.
 *
 * 1보다 크면 폭을 넓히고 작으면 좁힙니다.
 */
NoteEditResult scaleVelocities (const std::vector<EditNote>& notes, const NoteSelection& selection, double factor);

/**
 * 벨로시티를 시간 순서로 from에서 to까지 고르게 변경합니다.
 *
 * 같은 시작의 음표는 같은 값입니다.
 */
NoteEditResult rampVelocities (const std::vector<EditNote>& notes, const NoteSelection& selection, int from, int to);

/**
 * 결정적인 휴머나이즈를 적용합니다.
 *
 * 벨로시티는 ±velocity, 시작은 ±beats만큼 흔듭니다.
 * seed가 같으면 같은 결과입니다.
 */
NoteEditResult humanizeNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, int velocity, double beats, uint64_t seed);

/**
 * 다음 음표의 시작까지 길이를 맞춥니다.
 *
 * 다음 음표는 더 늦게 시작하는 선택한 음표입니다.
 * 마지막에 시작하는 음표들은 그대로 둡니다.
 */
NoteEditResult legatoNotes (const std::vector<EditNote>& notes, const NoteSelection& selection);
NoteEditResult setLengths (const std::vector<EditNote>& notes, const NoteSelection& selection, double length);

/**
 * 스케일 밖의 음표를 가까운 스케일 음으로 이동합니다.
 *
 * 거리가 같으면 아래로 이동합니다.
 * intervals는 root에서 한 옥타브 안의 반음 간격입니다.
 */
NoteEditResult snapToScale (const std::vector<EditNote>& notes, const NoteSelection& selection, int root, const std::vector<int>& intervals);

/**
 * 역행입니다.
 *
 * 선택한 음표들이 차지한 시간 [처음, 끝) 안에서 순서를 거꾸로 배치합니다.
 */
NoteEditResult retrogradeNotes (const std::vector<EditNote>& notes, const NoteSelection& selection);

/**
 * 반행입니다.
 *
 * 가장 이른 음표의 음높이를 축으로 뒤집습니다.
 * 가장 이른 음표가 여럿이면 낮은 음표를 축으로 사용합니다.
 */
NoteEditResult invertNotes (const std::vector<EditNote>& notes, const NoteSelection& selection);

// ---- 화음 펼치기 (같은 시작의 음표가 둘 넘으면 화음, 홑음은 그대로) ----

enum class ArpeggioOrder { up, down, upDown };

/**
 * 화음을 아르페지오로 펼칩니다.
 *
 * 화음의 길이(가장 긴 음표) 동안 step 박마다 음표 하나씩 order의 순서로 반복합니다.
 * 음표마다의 벨로시티와 아티큘레이션을 유지합니다.
 * 새 선택은 새 음표와 홑음입니다.
 */
NoteEditResult arpeggiateNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, ArpeggioOrder order, double step);

/**
 * 화음의 음표를 낮은 음부터 spread 박씩 늦춥니다.
 *
 * upward가 거짓이면 높은 음부터 늦춥니다.
 * 끝은 그대로 둡니다.
 */
NoteEditResult strumNotes (const std::vector<EditNote>& notes, const NoteSelection& selection, double spread, bool upward);

/**
 * 새 음표를 시작 순서에 맞는 위치에 삽입합니다.
 *
 * 새 선택은 새 음표입니다.
 */
NoteEditResult addNotes (const std::vector<EditNote>& notes, const std::vector<Note>& added);

/**
 * clip의 가장 이른 음표가 atBeat에 오도록 이동해 붙여넣습니다.
 */
NoteEditResult pasteNotes (const std::vector<EditNote>& notes, const std::vector<Note>& clip, double atBeat);

/**
 * 박 [beat0, beat1)과 음높이 [pitchLow, pitchHigh]에 걸치는 음표를 반환합니다.
 */
NoteSelection notesInRange (const std::vector<EditNote>& notes, double beat0, double beat1, int pitchLow, int pitchHigh);
std::vector<Note> selectedNotes (const std::vector<EditNote>& notes, const NoteSelection& selection);

} // namespace mr
