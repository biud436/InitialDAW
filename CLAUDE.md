# InitialDAW

InitialDAW는 음악 엔진(`engine/`, music-render)과 그 엔진 위에서 동작하는 DAW 앱(`app/`)입니다. 언어와 주요 라이브러리는 C++20, JUCE 8, sfizz입니다.

- 오디오 생성 모델을 추가하지 않으므로 소리는 라이선스가 분명한 샘플과 엔진의 내장 신스에서만 나옵니다.
  음표는 사람이 확인하고 수정할 수 있는 Composition JSON으로 남습니다.
- 개인의 작업 지침은 커밋하지 않는 `CLAUDE.local.md`에 둡니다. 곡 작업과 일하는 방식이 여기에 해당합니다.

한국어 작성 규칙(`AGENTS.md`)과 용어집(`docs/glossary.md`)은 이 저장소에서 작성하는 모든 한국어에 적용합니다. Claude Code는 아래 두 줄로 이 파일들을 함께 읽습니다.

@AGENTS.md
@docs/glossary.md

## 로드맵과 진행 상황 (필독)

- 작업을 시작하기 전에 반드시 `docs/plans/index.md`를 읽습니다. 이 문서에는 단계 표와 진행 상황 표가 있습니다.
- 작업이 끝나면 단계 문서의 체크리스트와 `docs/plans/index.md`의 진행 상황 표를 갱신합니다.
- 구현은 자율 검증 루프로 진행합니다 (index.md 4절). `./build.sh`로 직접 빌드하고 테스트를 실행해 통과할 때까지 반복합니다.
  테스트를 약하게 수정해 통과시키는 것은 금지합니다. 같은 실패가 세 번 반복되면 작업을 멈추고 알립니다.
- 화면은 `--snapshot`으로 창 없이 PNG를 그려 확인합니다. 재생 경로는 `--self-test`와 `music-render realtime`으로 테스트합니다. `--self-test`는 -60 dB로 재생합니다.
  앱 창을 띄웠다 닫는 테스트는 하지 않습니다.

## 폴더

저장소의 주요 폴더와 파일은 아래 표와 같습니다.

| 폴더 | 내용 |
| --- | --- |
| `engine/src/` | composition(모델, 파서, 편집 문서 `Document`, 편집 함수 `NoteEdits`, 트랙 목록과 마커와 시간 범위 편집 `Arrange`, 화음과 스케일 표 `Harmony`, 곡 템플릿 `Templates`), performance(휴머나이즈, 스윙), instruments(레지스트리, SFZ, 내장 신스, 오디오 클립 재생 `AudioClips`), rendering(트랙 체인, 오프라인 렌더러, 바운스 `Bounce`), notation(조와 철자 `Key`, 악보 모델 `Notation`, `MusicXml`), realtime(실시간 재생기: 반복 재생, 메트로놈, 카운트인, 워커 풀, 오디오 입력 녹음 `AudioTakeRecorder`), timing(템포 맵, 박자 맵 `MeterMap`), mixer, analysis(오프라인 측정, 실시간 `LoudnessMeter`, 렌더링 중의 스템 측정 `MixMeasure`, 녹음의 오디오 음표와 피치 편집 곡선 `NoteSegments`, 두 손의 연주 가능성 검사 `Playability`), dsp(vDSP의 FFT와 직접 합성곱 `Fft`, 알고리즘 리버브 `Freeverb`, sinc 리샘플 `Resample`, 녹음의 노이즈, 험, 클릭을 줄이는 노이즈 제거 `Restore`), io(오디오 파일 형식 `Codecs`: WAV, AIFF, libFLAC, libvorbis, AudioToolbox의 MP3, MusicXML의 `XmlWriter`, 쪽마다 그림 하나인 `Pdf`), effects(효과: EQ, 컴프레서, 멀티밴드 컴프레서, 트랜지언트, 디에서, 레이턴시 없는 컨볼루션 리버브, 딜레이, 모듈레이션, 게이트, 피치 시프터 등, 파라미터 오토메이션과 실시간 곡 위치 기록 `Automation`), midi(표준 MIDI 파일 `Smf`, MIDI 내보내기와 가져오기 `MidiImport`, 녹음기 `MidiRecorder`), media(영상 `Video`: AVFoundation의 Objective-C++, 정보, 프레임, 순차 디코딩, 소리, 장면 전환, 영상에 음악 입히기, 테스트 영상, 타임코드 `Timecode`), cli |
| `engine/tests/` | 단위 테스트 `test_*.cpp`와 그 테스트가 사용하는 작은 TEST 프레임워크, 명령줄 엔드투엔드 테스트 `e2e_cli.py` |
| `engine/instruments/registry.json` | 악기 정의: SFZ 파일, 아티큘레이션, 다이내믹스, 대체 악기 |
| `engine/schemas/composition.schema.json` | Composition JSON 스키마 |
| `engine/examples/` | 테스트가 사용하는 작은 예제 곡 |
| `app/src/` | 앱: `Project`(문서, 실행 취소, 저장), `PianoRollPanel`(편집, 음표의 가사 표시, 드럼 보기, 음표 다듬기, 다른 트랙 함께 보기와 편집, 조의 줄, 오디오 트랙의 오디오 음표 편집은 `PianoRollAudio`), `ScorePanel`(악보 보기, Bravura 글꼴, 쪽으로 나눠 그리는 `printTrack`, PDF와 인쇄는 `MainComponent::exportScorePdf`, `NativePrint`), `AnalyzerPanel`(믹서의 마스터 분석: 스펙트럼과 라우드니스), `MixerPanel`(채널 스트립), `EffectEditor`(효과 파라미터), `MixerText`(이름, 값 표기, 페이더 눈금), `InstrumentWindow`(플러그인 악기 패널, 상태 저장), `SynthPanel`(내장 신스 패널), `Exporter`(내보내기 작업, 백그라운드 스레드), `Bouncer`(트랙 바운스, 백그라운드 스레드), `ExportDialog`(내보내기 대화상자), `NewSongDialog`(템플릿에서 새 곡 생성), `HarmonyMenu`(화음과 스케일의 한국어, 영어 이름과 삽입 설정), `HarmonyPicker`(코드 넣기, 스케일 넣기, 음계에 맞추기의 선택 패널: 근음과 화음 66개나 스케일 54개를 한 화면에 표시, 가리킨 항목의 건반, 드래그해 이동하는 떠 있는 창 `PickerWindow`), `MidiInputs`(MIDI 입력 장치, 수신한 순간의 재생 샘플), `ArrangementPanel`(트랙 머리 메뉴, 이름 칸, 드래그 이동, 마커 띠, 레인의 범위 선택), `TransportBar`(녹음, 반복, 메트로놈 버튼), `ToolStrip`(트랜스포트 아래의 도구 줄: 자주 사용하는 명령의 아이콘 버튼, 명령의 상태에 따른 버튼 표시), `AudioEngine`, `MainComponent`(명령, 메뉴, 파일 감시, 녹음 흐름, 트랙과 마커와 구간 편집, MIDI 가져오기, 자동 저장, 영상 명령은 `MainComponentVideo`), `VideoView`(영상 레인의 섬네일 캐시, 영상 창) |
| `templates/` | 새 곡의 장르 템플릿 13개가 있습니다. 템플릿은 음표가 없는 곡 JSON입니다. `tools/make-templates.py`가 곡에서 생성하므로 손으로 수정하지 않습니다. |
| `AGENTS.md` | 한국어 작성 규칙 |
| `docs/glossary.md` | 용어집 |
| `docs/manual.md`, `docs/manual.ko.md` | 사용 설명서: 앱, 명령줄 엔진, Music IR의 모든 기능, 단축키, 명령 |
| `docs/plans/` | 계획과 진행 상황: 엔진, D1~D32 단계, Music IR, 다음 단계 D33~D48(`next-stages.md`) |
| `tools/` | `measure-onsets.py`(아티큘레이션마다 늦게 들리는 시간을 측정하는 표), `music-ir.py`와 `musicir/`(Music IR: 생성 스크립트 도우미, 조회, 수정 범위 검사, 테스트), `placement-spec.py`(손으로 찍는 배치 명세를 곡 JSON과 IR에서 생성: 마디.박.틱, 무늬, 북 격자, 오토메이션, 자체 검증), `mix-report.py`(렌더링의 `--measure` 결과를 표로 정리), `collect-licenses.sh`(릴리스용 라이선스 문서 수집), `calibrate-keys.py`(건반마다 음량을 측정하는 보정표), `make-loop.py`(렌더링 결과에서 게임용 반복 파일 자르기), `make-templates.py`(곡에서 새 곡 템플릿 생성), `make-cello-sfz.py`(Karoryfer 첼로 샘플 옆에 우리 SFZ 작성, build.sh가 호출), `make-iowa-strings-sfz.py`(Iowa 독주 바이올린과 첼로 녹음을 내려받아 WAV로 변환하고 SFZ 작성), `make-salamander-sfz.py`(Accurate-Salamander 피아노를 내려받아 SFZ 작성), `make-vcsl-sfz.py`(VCSL의 하프시코드, 바로크 리코더, 음비라, 발라폰, 오카리나, 손 타악기, 오르간을 내려받아 SFZ 작성, 표는 `vcsl-manifest.json`, `vcsl-notes.json`), `surge-patch-state.py`(Surge XT 패치를 트랙의 plugin.state로 변환), `nks-patch-state.py`(NKS 프리셋 `.nksf`의 플러그인 상태를 트랙의 plugin.state로 변환) |
| `external/` | JUCE, sfizz, LAME, Signalsmith Stretch와 Linear, 악보 글꼴 Bravura, libFLAC, libogg, libvorbis, 샘플 라이브러리, 국악기 녹음(`external/gugak`), 플러그인이 있습니다. 국악기의 SFZ는 `tools/make-gugak-sfz.py`가 작성합니다. `build.sh`가 이 폴더의 내용을 내려받습니다. 이 폴더는 커밋하지 않습니다. |
| `build/` | 빌드 결과와 렌더링한 곡(`build/songs/`)이 저장됩니다. 이 폴더는 커밋하지 않습니다. |

## 빌드와 테스트

```bash
./build.sh                    # JUCE 8.0.10, sfizz(고정 커밋), LAME 4.0(SHA-256 고정, MP3 인코더), Bravura 1.482(SHA-256 고정, 악보 글꼴), libFLAC 1.4.3, libogg 1.3.5, libvorbis 1.3.7(SHA-256 고정)을 내려받아 빌드하고 CTest(music_ir, unit, cli, app_snapshot, app_score_snapshot, app_score_pdf, app_mixer_snapshot, app_synth_snapshot, app_plugin, app_plugin_effect, app_export, app_new, app_edit)를 실행합니다.
./build.sh --samples          # 샘플 라이브러리(VSCO 2 CE, Sonatina Symphonic Orchestra, FreePats, Karoryfer 첼로, Iowa 바이올린과 첼로, Accurate-Salamander 피아노, VCSL의 하프시코드, 리코더, 음비라, 발라폰, 오카리나, 손 타악기, 오르간)도 내려받습니다.
./build.sh --gugak            # 국악기 녹음도 내려받습니다. 국립국악원 사이트의 사용 목적 양식 값은 내려받는 사람이 GUGAK_USE_TYPE, GUGAK_USE_PURPOSE, GUGAK_AFFILIATION으로 지정합니다. 값이 없으면 입력을 요청합니다.
./build.sh --plugins          # 무료 VSTi Dexed 1.0.1과 Surge XT 1.3.4(SHA-256 고정)를 external/plugins에 내려받습니다.
APP=build/app/InitialDAW_artefacts/Release/InitialDAW.app/Contents/MacOS/InitialDAW
$APP --snapshot out.png --size 1440x900 --track 3 --at 40 --bars 9-16 --lane cc1 song.json   # 창 없이 화면을 PNG로 저장합니다.
$APP --snapshot out.png --size 1440x900 --track 13 --at 75 --effect 13:0 song.json   # 믹서와 효과 파라미터 영역을 PNG로 저장합니다 (--mixer, --effect master:0).
$APP --self-test --at 60 song.json      # 오디오 장치를 열고 정지 상태에서 누른 음표와 컴퓨터 키보드 연주가 들리는지 확인합니다. -60 dB로 3초 재생, 두 박 범위 재생, MIDI 입력 경로의 녹음도 테스트합니다.
$APP --edit-test song.json              # 편집 경로와 피아노 롤, 믹서의 마우스 동작, 녹음기 결과 삽입, 눈금자의 반복 구간 드래그를 창 없이 테스트합니다.
$APP --plugin-test <플러그인.vst3>      # 악기 패널을 창 없이 테스트합니다. 변경한 소리가 곡에 저장되고 실행 취소로 되돌아오는지 확인합니다.
$APP --plugin-effect-test <효과.vst3>   # 효과 슬롯의 플러그인 창을 창 없이 테스트합니다. 변경한 소리가 효과의 state에 저장되고 같은 플러그인에 반영되는지 확인합니다.
$APP --snapshot out.png --instrument 8 song.json   # 8번 트랙의 내장 신스 패널을 PNG로 저장합니다.
$APP --snapshot out.png --track 0 --score song.json   # 0번 트랙의 악보 보기를 PNG로 저장합니다.
$APP --score-pdf out.pdf --track 0 song.json         # 악보를 A4 쪽의 PDF로 저장합니다. --all-tracks는 트랙마다 새 쪽에서 시작합니다. 파일 > 악보 PDF 내보내기와 같은 경로입니다.
$APP --snapshot out.png --export song.json         # 내보내기 대화상자를 PNG로 저장합니다.
$APP --snapshot out.png --new --track 4            # 다섯째 템플릿을 선택한 새 곡 대화상자를 PNG로 저장합니다.
$APP --snapshot out.png --track 0 --companions 1,+3 song.json   # 피아노 롤에 1번 트랙을 흐리게 표시하고 3번 트랙을 함께 편집하는 트랙으로 지정합니다.
$APP --snapshot out.png --track 0 --harmony-picker chord --pick m7 song.json   # 화음 선택 패널을 PNG로 저장합니다. scale은 스케일 넣기, snap은 음계에 맞추기 패널입니다.
$APP --snapshot out.png --track 0 --score --split 0.2 --at 100 song.json   # 트랙 보기의 높이를 창 높이의 0.2로 지정합니다. 분할 막대를 드래그한 것과 같고 범위는 0.15~0.85입니다.
$APP --snapshot out.png --video-window --at 5 song.json   # 곡의 5초에 보이는 프레임으로 영상 창을 PNG로 저장합니다. --export-video를 지정하면 영상 형식의 내보내기 대화상자를 저장합니다.
$APP --new-test [--png out.png]                    # 새 곡 대화상자의 만들기 버튼으로 곡을 생성해 여는지, 기존 파일을 덮어쓰지 않는지 테스트합니다.
build/engine/music-render new orchestral-battle --output songs/<곡>/<곡>.json --title "제목"   # 템플릿에서 새 곡을 생성합니다. 템플릿 목록은 music-render templates로 확인합니다.
$APP --export-test <플러그인.vst3> [--png 끝난화면.png]   # 대화상자의 내보내기를 창 없이 테스트합니다. 엔진 렌더링과 바이트까지 같은지 확인하고 반복, 마디 범위, 정지, 플러그인 곡도 테스트합니다.
build/engine/music-render export-musicxml song.json --output song.musicxml    # 악보를 MusicXML로 내보냅니다. MuseScore 같은 프로그램이 이 파일을 읽습니다.
build/engine/music-render playable song.json [--span 14]    # 두 손으로 칠 수 없는 자리를 찾습니다. 트랙 하나를 손 하나로 간주하고 scorePart로 묶인 트랙을 함께 검사합니다.
build/engine/music-render sampler bell.wav --output samples/bell.sfz [--root C4] [--one-shot]   # 소리 하나로 SFZ 악기를 생성합니다. 음높이를 측정해 맞춥니다.
build/engine/music-render transcribe hum.wav --output melody.json --bpm 96   # 부르거나 연주한 단선율을 음표로 변환합니다. 앱에서는 클립 메뉴에 있습니다.
build/engine/music-render tempo loop.wav; build/engine/music-render slice loop.wav --output kit.sfz   # 루프의 템포를 측정하고 어택마다 조각으로 자릅니다. 앱에서는 클립 메뉴에 있습니다.
build/engine/music-render arrange song.json quantize-audio Drums --grid 1/16 [--mode slice]   # 오디오 트랙의 어택을 퀀타이즈하고 결과를 워프 마커로 저장합니다. unwarp은 워프 마커를 삭제합니다.
build/engine/music-render arrange song.json tune Vocal --key "A minor" [--speed 30]   # 오디오 트랙 클립에 피치 보정을 적용합니다. untune은 피치 보정을 삭제합니다.
build/engine/music-render notes take.wav; build/engine/music-render arrange song.json pitch-edit Vocal --note 3 --to E4 [--flatten 100] [--vibrato 0]   # 녹음의 오디오 음표 목록을 출력하고 오디오 음표 하나의 음높이를 변경합니다. 앱에서는 피아노 롤에서 편집합니다.
$APP --snapshot out.png --track 0 --audio-note 0:2 song.json   # 오디오 트랙의 오디오 음표를 PNG로 저장합니다. 0번 클립의 셋째 오디오 음표를 선택한 상태로 그립니다.
build/engine/music-render arrange song.json reverse Vocal --clip 2; build/engine/music-render arrange song.json crossfade Vocal --ms 20   # 클립을 거꾸로 재생하고 이웃 클립 사이에 크로스페이드를 적용합니다. fade는 페이드 길이와 모양을 지정합니다.
build/engine/music-render restore take.wav --output clean.wav --noise 12 --hum auto --declick; build/engine/music-render arrange song.json restore Vocal --clip 1   # 노이즈 제거로 노이즈, 험, 클릭을 줄입니다. unrestore는 노이즈 제거를 삭제합니다.
build/engine/music-render groove list; build/engine/music-render arrange song.json groove Hat --groove swing-16-58   # 그루브 목록을 출력하고 그루브를 적용합니다. extract, extract-audio는 그루브를 추출합니다.
build/engine/music-render beats take.wav; build/engine/music-render arrange song.json follow-tempo Drums   # 메트로놈 없이 연주한 녹음의 박을 찾고 곡 템포를 그 연주에 맞춥니다.
build/engine/music-render arrange song.json add-track --template vocal   # 트랙 템플릿으로 트랙을 추가합니다 (track-template list, track-template save).
build/engine/music-render render song.json --output song.ogg --loop    # 형식은 확장자(.wav .flac .ogg .mp3)로 결정합니다. 다른 옵션은 --loop, --bars 17-32 --fade 2, --quality입니다.
build/engine/music-render import-midi sketch.mid --output songs/<곡>/<곡>.json   # MIDI 파일을 새 곡으로 변환합니다. 트랙, 템포, 박자, 마커, 가사, 오토메이션을 가져옵니다.
build/engine/music-render arrange song.json insert-bars --at 17 --count 4     # delete-bars, duplicate, copy, clear, add-track, rename-track, move-track, add-marker ...
build/engine/music-render arrange song.json move-section 후렴 --before 벌스     # duplicate-section, delete-section도 있습니다. 구간은 마커에서 다음 마커까지입니다.
build/engine/music-render realtime song.json --from 60 --seconds 15     # 실시간 부하를 측정합니다.
build/engine/music-render render song.json --output scored.mp4 [--video promo.mp4] [--video-offset 2] [--video-sound mix]   # 음악을 영상에 입힙니다. 화면은 변경하지 않습니다.
build/engine/music-render video-info promo.mp4; build/engine/music-render video-scenes promo.mp4 --song song.json   # 영상 정보와 장면 전환을 출력합니다 (video-frame, video-audio, video-pattern).
```

- 창을 띄울 때는 절대 경로를 사용합니다: `open -a "$PWD/build/app/InitialDAW_artefacts/Release/InitialDAW.app" <곡.json>`.
  실행 중인 앱에 파일을 넘기면 앱은 열려 있는 창에서 그 파일을 엽니다. 저장하지 않은 편집이 있으면 앱이 저장 여부를 묻습니다.

## 설계 원칙

- 곡의 형식은 Composition JSON 하나입니다. 앱의 편집, 생성 스크립트, 에이전트가 모두 같은 파일을 사용합니다. 모르는 필드를 삭제해도 된다고 가정하지 않고 보존합니다.
- 앱의 편집은 엔진의 `CompositionDocument`가 보관하는 JSON 트리를 수정하고 다시 파싱합니다. 저장(`writeJson`)은 원래의 모르는 필드, 주석, 키 순서를 유지하고
  음표 하나를 한 줄에 기록합니다. 편집은 재생기의 악기 프로필로 검사한 뒤 실행 취소 기록에 추가합니다.
- 믹서의 페이더, 밸런스, 뮤트, 솔로, 센드, 효과도 곡 JSON에 저장됩니다. 실행 취소를 포함한 모든 편집은 `RealtimePlayer::apply`로 재생에 반영합니다.
  템포, 트랙과 버스 목록, 트랙 효과의 레이턴시, 사이드체인처럼 교체할 수 없는 변경이면 재생기를 다시 생성합니다. 효과를 교체하면 앞 효과의 상태를 이어받습니다.
- 효과 파라미터와 센드 레벨의 오토메이션은 효과 객체의 `"automation": {"<파라미터>": [포인트]}`와 센드의 `automation.levelDb`에 저장됩니다.
  페이더와 밸런스의 오토메이션은 트랙, 버스, 마스터의 믹서 객체에 있는 `automation.gainDb`, `automation.pan`에 저장됩니다.
  오토메이션 하나를 가리키는 키(`cc1`, `mixer/gainDb`, `sends/<버스>`, `effects/<번호>:<종류>/<파라미터>`)는 엔진의 `trackAutomationLanes`, `withTrackAutomation`과 앱의 `AutomationTargets`가 함께 사용합니다.
  오토메이션 포인트의 형식은 컨트롤러 오토메이션과 같습니다. 효과에서는 파라미터 표에서 `automatable`인 파라미터만 오토메이션을 지원합니다.
  오토메이션은 곡 위치의 32 샘플 격자에서 읽는 상태 없는 함수(`SampleLane`)입니다. `ducker`도 곡 위치만의 함수입니다.
  효과는 `setPosition`으로 자신이 출력하는 소리의 곡 위치를 전달받습니다. 이 위치는 앞 효과와 자신의 레이턴시를 뺀 위치입니다. 효과의 오토메이션은 곡 길이를 늘이지 않습니다.
- 실시간 재생기는 처리한 샘플 수인 시계와 곡 위치의 기록(`SongTimeline`)을 남깁니다. 그래서 트랙 정렬, 효과의 레이턴시, 버스, 마스터, 센드 때문에 늦어진 신호는
  시계를 늦어진 만큼 거슬러 올라가 자기 곡 위치를 읽습니다. 정지한 동안과 카운트인 동안에는 오토메이션, 덕킹, 표현 단계를 그 위치의 값으로 고정합니다 (`BlockPosition.held`).
  위치가 끊긴 블록에서는 위치를 따르는 효과(`followsPosition`)만 블록을 나눠 처리합니다. 새 효과가 위치를 사용하면 `followsPosition`을 켜고 `forEachGridStep`, `gridFraction`을 따릅니다.
- 사이드체인 키는 컴프레서 위치의 소리에 맞춥니다 (`EffectChain::alignSidechains`, `alignTrackSidechains`). 트랙 사이에서는 키 트랙의 정렬 전 신호를 늦춥니다.
  키가 더 늦으면 컴프레서 앞에서 소리를 늦추고 트랙의 레이턴시가 늘어납니다. 버스와 마스터에서는 정렬된 트랙 신호를 앞 효과의 레이턴시만큼 늦춥니다.
- 플러그인 효과는 효과 객체 `{ "type": "plugin", "format", "plugin", "name", "state", "program", "parameters" }`입니다 (`plugins/PluginEffect`).
  플러그인은 메시지 스레드에서 생성하고 곡의 박과 템포를 플레이헤드로 전달합니다. 설정만 바뀐 편집은 `apply`가 같은 플러그인에 반영하므로 열린 창이 계속 그 플러그인을 표시합니다.
  그 밖의 변경은 체인을 교체하므로 새 플러그인이 생성됩니다. 재생기는 효과 슬롯의 플러그인을 메시지 스레드 쪽 표(`effectPlugin`)로 제공합니다.
  그래서 메시지 스레드는 오디오 스레드의 체인을 읽지 않습니다.
- `PluginHost::load`는 곡과 레지스트리가 가리키는 VST3 가운데 설치된 플러그인 폴더, `external/plugins`, `MUSIC_RENDER_PLUGIN_PATH`, 플러그인 캐시 안에 있는 것만 불러옵니다.
  허용 여부는 `pluginLocationAllowed`가 링크와 `..`을 푼 실제 경로로 비교합니다. 명령줄 인자와 테스트가 직접 지정한 플러그인은 `allowLocation`으로 허용합니다.
  곡 폴더에 함께 들어 있는 플러그인이 곡을 열 때 실행되면 안 됩니다.
- 내보내기는 엔진의 `OfflineRender`를 사용합니다. `OfflineRender`는 생성 단계와 실행 단계를 나눕니다. 생성 단계에서는 악기와 트랙 체인, 버스와 마스터 효과 체인을 준비합니다.
  플러그인은 메시지 스레드에서 생성합니다. 실행 단계는 백그라운드 스레드에서 진행합니다. 파일 형식별 저장은 엔진의 `writeAudioFile`이 담당합니다.
  `writeAudioFile`은 WAV의 smpl, Ogg와 FLAC의 Vorbis 주석을 기록하고 MP3는 LAME으로 인코딩합니다. 앱의 내보내기 결과는 `renderComposition`의 결과와 바이트까지 같아야 합니다 (`--export-test`).
- 녹음도 엔진이 처리합니다. `RealtimePlayer`의 반복 재생은 끝 샘플에서 되돌아갈 때 울리는 음표를 끄고 컨트롤러를 다시 보냅니다.
  메트로놈은 리미터와 모니터 게인 뒤에 들어가고 내보내기에는 포함되지 않습니다. 카운트인과 `auditionController`도 엔진에 있습니다.
  `MidiRecorder`는 박 단위의 음표와 오토메이션 포인트를 기록하고 퀀타이즈, 펀치, 반복 끝을 처리합니다.
  앱은 MIDI 장치(`MidiInputs`)와 수신한 순간의 재생 샘플 추정(`AudioEngine::estimatedPosition`)만 담당합니다. 녹음 한 번은 `humanize: false`인 편집 하나입니다.
  반복 구간은 곡 JSON의 `metadata.loop` 하나입니다. 눈금자에서 ⌥ 드래그로 편집합니다.
- 실시간 재생기는 버스 효과의 레이턴시도 맞춥니다. 트랙의 직접 신호는 가장 긴 버스 레이턴시만큼 늦추고 버스 신호는 그 차이만큼 늦춥니다.
  그래서 트랙의 직접 신호와 버스 신호가 마스터에서 만납니다. 마스터는 그만큼 늦은 곡 위치를 읽고 이 시간은 출력 레이턴시에 포함됩니다.
  버스 효과의 레이턴시가 바뀌면 재생기를 다시 생성합니다.
- 재생 버퍼(`PlayerOptions::aheadSeconds`)의 길이는 앱에서 0.2초입니다. 재생기의 백그라운드 스레드가 내부 블록마다 `renderDirect`로 렌더링한 소리를 링 버퍼에 쌓고
  `process()`는 꺼내기만 합니다. apply, updateTrack, 미리 듣기, 트랜스포트처럼 재생기에 넘기는 변경은 백그라운드 스레드가 다음 블록에서 반영합니다.
  `position()`, `isPlaying()`, `playingRange()`는 들리는 소리를 따릅니다. 이 함수들이 반환하는 값은 꺼낸 블록의 곡 위치입니다.
  정지와 위치 이동은 세대 번호를 올려 쌓인 블록을 버리고 64 샘플에 걸쳐 소리를 연결합니다.
  입력을 사용하는 녹음과 입력 모니터링에서는 `setRenderAhead(false)`로 오디오 스레드가 소리를 다시 렌더링합니다. 오디오 스레드는 다음 콜백에서 들린 위치부터 렌더링합니다.
- 트랙 지연(`delayMs`)은 그 트랙의 MIDI 이벤트(`buildTrackEvents`)와 엔진이 처리하는 오토메이션(`ExpressionStage`)을 같은 시간만큼 이동합니다.
  효과와 믹서의 오토메이션, 오디오 클립은 이동하지 않습니다.
  아티큘레이션 지연은 악기 정의의 `articulations.<이름>.delayMs`이고 트랙의 `articulationDelayMs`가 이 값을 덮어씁니다.
  트랙의 값은 한 값이거나 건반마다의 표(`ArticulationDelay`)입니다. 아티큘레이션 지연은 그 아티큘레이션의 음표만 시작과 끝을 함께 이동하고 오토메이션은 그대로 둡니다.
  이동한 음표를 시작 순서로 다시 정렬한 뒤 키스위치를 결정합니다.
  아티큘레이션 지연과 레가토 레인이 앞당겨 켠 음표는 들려야 하는 샘플을 `ScheduledEvent::due`에 기록합니다. 곡의 0보다 앞인 이벤트는 0 샘플에 배치합니다.
  이 배치는 오프라인 렌더링이 첫 블록에 보내는 순서와 같습니다.
  실시간 재생기는 재생을 시작하거나 위치를 이동한 블록에서 그 위치 앞에서 켰지만 아직 울려야 하는 음표를 다시 켭니다 (`chaseTrack`). 이때 `TrackContent::maxLead`만큼 거슬러 올라가 확인합니다.
  위치를 이동하면 채널마다 마지막 키스위치를 다시 보냅니다 (`resyncTrack`).
- 플러그인 악기에는 채널마다 컨트롤러, 피치 벤드, 애프터터치의 첫 값을 이웃 값 뒤에 한 샘플 늦게 보냅니다 (`PluginInstrument::render`). 뱅크, 데이터 입력, RPN, NRPN, 채널 모드는 제외합니다.
  BBC SO Discover는 컨트롤러마다 처음 수신한 값을 반영하지 않습니다. 그래서 한 번 설정하고 변경하지 않는 CC1이 오프라인과 실시간 모두에서 끝까지 기본값으로 남아 11 dB 차이가 났습니다.
- 레가토 레인(트랙의 `legato`)은 같은 악기를 레인 수만큼 생성합니다 (`instruments/LegatoLanes`). 이어진 긴 음표는 MIDI 채널로 레인에 나눕니다.
  레인의 음량(`LaneGains`)은 `buildTrackEvents`가 결정한 곡 위치만의 포인트 목록입니다. 레인을 사용하는 트랙은 채널 1의 음표만 사용합니다.
  플러그인을 다루는 코드는 `plugin()` 대신 `plugins()`로 모든 레인에 반영합니다.
- 재생과 내보내기는 같은 트랙 체인(`buildTrackChain`)을 지납니다. 실시간 결과가 오프라인 렌더링과 같은지 확인하는 테스트(`test_realtime.cpp`)를 깨지 않습니다.
  편집한 트랙은 `RealtimePlayer::updateTrack`으로 악기를 다시 읽지 않고 교체합니다. 교체한 결과도 새로 생성한 재생기와 샘플 단위로 같아야 합니다.
- 엔진에 없는 기능을 앱에서 흉내 내지 않습니다. 엔진을 먼저 확장하고 앱을 그 위에 올립니다.
- 오디오 스레드에서는 메모리 할당, 잠금 대기, 파일 입출력을 하지 않습니다. 재생기와 트랙 내용은 메시지 스레드에서 생성해 교체합니다.
- 내장 신스의 소리는 트랙의 `"synth": {...}`에 저장되고 이 객체에는 프리셋과 다른 값만 기록합니다. 플러그인 악기의 소리는 트랙의 `plugin.state`에 표준 base64로 저장됩니다.
  악기 패널의 편집기는 플러그인을 가진 재생기보다 먼저 삭제합니다. 앱은 `mr::HostSession`을 가장 마지막에 닫습니다.
  스냅샷과 테스트는 최근 파일, 장치 같은 앱 설정을 저장하지 않습니다. `--self-test`도 마찬가지입니다.
- 곡의 구조 편집은 엔진의 `composition/Arrange`에 있는 순수 함수입니다. 이 함수는 곡 JSON 트리를 입력받아 수정한 사본을 반환합니다.
  구조 편집에는 트랙 추가, 삭제, 복제, 이름, 순서, 색, 마커, 여러 트랙의 범위 복사와 붙여넣기, 시간 삽입과 삭제가 있습니다.
  앱은 바뀐 최상위 속성만 편집 하나로 반영합니다 (`Project::editRoot`). 명령줄의 `arrange`도 같은 함수를 사용합니다.
  트랙 이름은 사이드체인 키입니다. 그래서 트랙 이름을 변경하면 컴프레서의 `sidechain`이 새 이름을 따라갑니다. 트랙을 삭제하면 그 사이드체인 키를 해제합니다.
  붙여넣기는 대상 위치의 내용을 삭제하고 삽입하는 덮어쓰기입니다.
  오토메이션은 범위 양 끝의 값을 포인트로 추가한 뒤 잘라 이동합니다. 그래서 범위 밖의 값이 바뀌지 않습니다. 시간 삽입과 삭제는 템포 포인트, 마커, 반복 구간, `render.endBeat`까지 이동합니다.
  마커는 최상위 `markers`(`[{ "beat", "name" }]`)이고 소리에 사용하지 않습니다. 트랙 색은 트랙의 `color`("#rrggbb")입니다.
  구간의 이동, 복제, 삭제는 `withSpansArranged` 하나가 처리합니다. 구간은 마커에서 다음 마커까지입니다. `withSpansArranged`는 원래 곡의 박 범위들을 이어 붙입니다.
  이때 구간마다 박자, 조, 템포를 다시 설정합니다. 자르면서 생긴 오토메이션 포인트 가운데 소리를 변경하지 않는 포인트만 삭제합니다. 시간 삽입과 삭제를 조합해 구간을 이동하지 않습니다.
- 오디오 트랙의 내용은 악기가 `audio`인 트랙의 클립(`clips`)입니다. `audio`는 레지스트리의 내장 악기입니다. 클립의 위치는 박 단위입니다.
  클립의 길이와 파일 안의 시작 위치는 초 단위이고 템포에 따라 늘어나지 않습니다. 파일 경로는 곡 폴더 기준입니다. 앱은 곡 폴더 밖의 파일을 `audio/`에 복사합니다.
  클립 재생기(`instruments/AudioClips`)는 곡 위치만의 함수이고 정지하면 소리를 내지 않습니다 (`Instrument::setTransportPlaying`).
  파일은 메시지 스레드에서 읽어 렌더링 샘플레이트로 변환한 뒤 캐시합니다. 클립 편집은 `RealtimePlayer::apply`가 `setClips`로 교체합니다. 편곡 함수는 클립을 경계에서 분할합니다.
- 오디오 클립의 타임 스트레치와 피치 시프트(`sourceBpm`, `stretch`, `pitchSemitones`)는 클립을 준비할 때 Signalsmith Stretch로 클립 전체를 한 번 렌더링합니다.
  이 처리는 `AudioClips.cpp`의 `renderStretched`가 담당합니다. 난수 시드는 고정하고 결과는 캐시합니다.
  곡의 초와 파일의 초를 변환하는 코드는 모두 `clipSourceAt`, `clipSongSecondsAt`을 사용합니다. offsetSeconds와 lengthSeconds는 파일의 초입니다.
- MIDI 배우기(`MidiLearn`)는 앱 설정 `midiLearn`에 저장되고 채널을 순서 번호로 가리킵니다. 연결된 컨트롤러는 슬라이더의 `onDragStart`, 값 설정, `onDragEnd`를 호출합니다.
  그래서 컨트롤러 입력은 손으로 드래그할 때와 같은 경로를 따릅니다. 컨트롤러 입력이 0.4초 동안 없으면 `onDragEnd`를 호출합니다.
  JSON을 `juce::JSON::parse (...)`로 읽어 배열을 사용할 때는 값을 먼저 변수에 저장합니다. 임시 값의 배열을 가리키면 그 배열이 사라집니다.
- 그루브(`composition/Groove`)는 격자 칸마다의 타이밍 차이와 벨로시티 배율입니다. 그루브의 주기는 곡의 0박에서 시작합니다.
  그루브를 적용한 결과는 음표나 워프 마커로 곡에 기록됩니다. 재생할 때는 그루브를 적용하지 않습니다.
  내 그루브는 앱 데이터 폴더의 `InitialDAW/Grooves/`에 저장됩니다. 테스트는 `PianoRollPanel::grooveFolder`를 테스트 폴더로 변경합니다.
- 트랙 템플릿은 트랙 JSON 사본에서 음표, 클립, 오토메이션을 제거한 것입니다 (`trackTemplateOf`, `withTrackFromTemplate`).
  내 템플릿은 앱 데이터 폴더의 `InitialDAW/TrackTemplates/`에 저장됩니다. 테스트는 `MainComponent::trackTemplateFolder`를 테스트 폴더로 변경합니다.
- 효과의 기본 프리셋은 엔진의 표(`effects/Presets`)에 있습니다. 프리셋의 표시 이름은 앱의 `presetName`이 제공합니다. 프리셋 적용은 `withPreset`이 처리하고 값을 곡에 기록합니다.
  사용자 프리셋과 효과 체인은 앱 데이터 폴더의 `InitialDAW/Presets/`에 저장됩니다. 테스트는 `MixerPanel::presetFolder`를 테스트 폴더로 변경합니다.
- VCA(`vcas`, 채널의 `vca`)는 곡을 읽을 때 `resolveVcas`가 채널 `MixerSettings`의 `vcaDb`, `vcaMute`, `vcaLane`으로 풀어 둡니다.
  게인은 `totalGainDb()`로, 뮤트는 `muted()`로 읽습니다. 채널 자신의 `gainDb`, `mute`는 편집과 저장에 사용하는 값입니다.
  앱이 미리 듣기로 VCA를 변경하면 `resolveVcas`를 다시 호출합니다.
- 오토메이션 기록(⌥A)은 터치 방식입니다. 믹서 스트립은 재생 중에 드래그하는 동안 (박, 값)을 모읍니다. `MixerPanel::commitWrittenLane`은 모은 값으로 편집 하나를 생성합니다.
- 리버브의 컨볼루션은 레이턴시가 없습니다. IR의 첫 분할 512 샘플은 직접 계산하고 나머지 분할은 한 분할 앞의 입력으로 FFT가 미리 계산합니다.
  레이턴시가 있는 효과는 곡 앞의 위치에서 소리를 내지 않습니다. 곡 앞의 위치는 정렬했을 때 곡의 0보다 앞인 위치입니다.
  오프라인 렌더링은 곡 앞의 샘플을 버리지만 실시간 재생에서는 버스의 IIR 같은 뒤의 효과가 그 샘플을 처리해 상태가 달라집니다.
  분석 프레임의 격자가 있는 효과는 입력의 곡 위치가 처음 0에 닿을 때 시작합니다. 피치 시프터(`pitch`)가 여기에 해당합니다.
  실시간 재생의 버스는 트랙 정렬 시간만큼 곡 앞의 무음을 먼저 입력받습니다.
  Signalsmith Stretch에는 늘 64 샘플 크기의 조각으로 입력을 넘깁니다. Signalsmith Stretch는 넘긴 조각마다 무음을 판정하므로 블록 크기가 다르면 소리가 달라집니다.
- 대역을 나누는 효과(`multiband`, `deesser`)는 4차 링크위츠-라일리 필터인 `Crossover`를 사용합니다. `stereo`의 `monoBelowHz`는 8차입니다.
  `monoBelowHz`는 분할 주파수의 1.3 옥타브 아래에서 좌우 차이가 -60 dB입니다. 세 대역으로 나눌 때는 낮은 대역을 둘째 분할의 올패스에 통과시켜야 다시 합친 크기가 평평합니다.
- 모듈레이션 효과(chorus, flanger, phaser, tremolo)의 LFO 위상은 곡 위치만의 함수입니다 (`rateHz`나 템포 맵의 `rateBeats`, `PositionLfo`). 빠르기 파라미터는 오토메이션을 지원하지 않습니다.
- 음높이 측정은 `analysis/PitchTrack` 하나가 담당합니다 (YIN, FFT 상관). 멜로디 받아 적기와 퀵 샘플러가 이 코드를 함께 사용합니다. 받아 적은 음표에는 `"humanize": false`가 붙습니다.
- sfizz는 모노와 스테레오 샘플 모두 11.51 dB 작게 재생합니다. 전체 음량 -7.35 dB와 팬 법칙 때문입니다.
  앱이 작성하는 SFZ는 `volume=11.51`로 녹음의 음량을 유지합니다. 퀵 샘플러와 조각 SFZ가 여기에 해당합니다.
  sfizz는 미리 읽은 데이터에서 나중에 읽은 데이터로 전환할 때 한 샘플 밀립니다. 그래서 파형을 샘플 단위로 비교하는 테스트는 칸마다 -1~1 샘플을 허용합니다.
- 퀵 샘플러(`instruments/QuickSampler`)는 소리 하나를 SFZ 리전 하나로 작성합니다. 앱은 곡 폴더의 `samples/`에 SFZ를 저장하고 곡 안의 악기 정의(`sampler.<이름>`)와 트랙을 편집 하나로 추가합니다.
  앱에서 루트 JSON을 수정할 때는 `project_.documentRoot().clone()`에 작성합니다. `documentRoot()`는 현재 문서 자체이므로 직접 수정하면 실행 취소의 이전 상태가 바뀝니다.
- 워프 마커(클립의 `warp`, `[{ "seconds", "beat" }]`)의 박은 차이만 의미가 있습니다. 곡의 박은 `startBeat + beat - warpBeatAt (offsetSeconds)`입니다.
  그래서 앞 자르기와 분할은 워프 마커를 수정하지 않습니다. 워프 마커를 수정하는 코드는 엔진의 `withWarpMarkerAdded`, `withWarpMarkerMoved`, `withWarpMarkerRemoved`, `quantizedWarp`를 사용합니다.
  이 함수들은 클립 머리의 박이 바뀌면 `startBeat`를 이동합니다. `warpMode: slice`는 워프 마커의 10 ms 앞마다 잘라 타임 스트레치 없이 재생합니다 (`renderSliced`).
  `warpMode: slice`는 타악기에 사용합니다. 워프 마커와 고정 `stretch`는 함께 사용하지 않습니다.
- 피치 보정(클립의 `pitchCorrection`)은 클립 렌더링(`renderStretched`)이 `pitchCorrectionCurve`로 256 샘플마다 음높이를 변경합니다.
  피치 보정은 Signalsmith의 출력 레이턴시만큼 뒤의 파일 위치에서 음높이를 읽습니다. 같은 위치를 읽으면 비브라토가 커집니다.
  포먼트를 유지할 때는 측정한 기본 주파수를 `setFormantBase`로 전달합니다. Signalsmith가 스스로 측정하게 두면 음높이가 되돌아갑니다.
- 피치 편집(클립의 `pitchEdits`)의 형식은 `[{ "seconds", "lengthSeconds", "semitones", "flatten", "vibrato" }]`이고 시간은 파일의 초입니다.
  클립 렌더링은 피치 보정 곡선 위에 `pitchEditCurve`를 합산합니다. 편집한 오디오 음표 안에서는 피치 편집이 피치 보정보다 우선합니다.
  반음 이동은 경계 앞뒤 10 ms에 걸쳐 연결합니다. 펴기와 비브라토는 오디오 음표 안의 처음과 끝 20 ms에 걸쳐 연결합니다.
  음높이의 흔들림은 `splitPitch`가 0.2초 이동 평균을 두 번 적용해 느린 성분과 빠른 성분(비브라토)으로 나눕니다.
  오디오 음표의 머리와 꼬리에서 넘어오는 음높이는 제외합니다. 넘어오는 음높이는 가운데 음높이와 반음의 반 넘게 다른 프레임입니다.
  오디오 음표는 받아 적기의 분할 결과(`noteSegments`)이고 파일마다 한 번 계산합니다 (`fileNoteSegments`).
  클립의 오디오 음표 번호는 파일 전체의 오디오 음표 가운데 클립 범위에 있는 것의 번호입니다 (`segmentRange`). 그래서 앱과 명령줄의 번호가 같습니다.
  앱의 재생기는 수정한 클립을 백그라운드 스레드에서 준비합니다 (`PlayerOptions::prepareClipsInBackground`). 준비하는 동안에는 이전 소리를 재생합니다.
  테스트는 `clipsPending`을 기다립니다. Signalsmith의 피치 시프트는 녹음에 따라 0~5 센트 어긋납니다.
- 클립의 `reverse`는 파일 전체를 거꾸로 돌린 소리입니다. 클립의 시작, 길이, 워프, 피치 편집, 게인 곡선에 적은 파일의 초는 모두 거꾸로 돌린 파일의 초이고 파일 끝에서 셉니다.
  그래서 클립의 초를 세는 코드는 뒤집기 여부를 알 필요가 없습니다. 소리를 제공하는 코드만 뒤집기 여부를 알고 있으면 됩니다.
  재생은 `loadClipAudio (..., reversed)`를, 파형 피크는 `clipPeaks (file, reversed)`를 사용합니다.
  어택, 템포, 받아 적기, 오디오 음표, 샘플러처럼 클립의 소리를 측정하는 코드는 `clipSourceFile`을 읽습니다.
  뒤집은 클립의 `clipSourceFile`은 임시 폴더에 있는 거꾸로 돌린 사본입니다. 뒤집기를 켜고 끄는 편집은 `withClipReversed`입니다.
  클립의 `gainCurve`는 파일의 초 단위로 적은 데시벨 곡선이고 재생기는 32 샘플마다 읽습니다. 페이드 모양은 `fadeInShape`, `fadeOutShape`이고 `fadeGain`이 계산합니다.
  크로스페이드는 `crossfadedClips`가 데이터만 수정합니다. 같은 소리가 이어지면 사인 제곱 곡선을, 그렇지 않으면 등전력 곡선을 사용합니다.
  겹친 클립을 합산하는 재생 규칙은 변경하지 않습니다.
- 클립의 노이즈 제거(`restore`)는 녹음의 노이즈, 험, 클릭을 줄입니다. `dsp/Restore`는 클립을 준비할 때 파일의 소리에 노이즈 제거를 한 번 적용하고 `clipAudio`가 결과를 캐시합니다.
  노이즈 제거를 적용하는 소리는 뒤집기를 반영하고 렌더링 샘플레이트로 변환한 소리입니다.
  재생, 타임 스트레치, 슬라이스 방식, 음높이 측정은 모두 `clipAudio`를 사용하고 캐시 키에 `restoreKey`를 붙입니다.
  어택, 템포, 받아 적기처럼 소리를 측정하는 코드는 원래 소리를 읽습니다.
  험의 주파수 범위는 공칭값 ±0.3 Hz이고 녹음 내내 고르게 울릴 때만 험으로 판단합니다. 음악의 낮은 음을 험으로 간주하지 않기 위해서입니다.
  자동 노이즈 지문은 녹음에 조용한 부분이 없으면 사용하지 않습니다.
- 클립의 `muted`는 선택하지 않은 테이크를 나타냅니다. 뮤트한 클립은 재생과 렌더링에서 빠집니다.
  반복 녹음은 반복마다의 테이크(`AudioTake::passes`)를 한 파일에 기록하고 반복마다 클립을 생성합니다.
  테이크 선택(`useTake`)은 겹친 클립을 경계에서 분할하고 뮤트를 변경하는 편집 하나입니다.
- 트랙의 `output`은 버스 이름입니다. 트랙은 페이더 뒤의 소리를 마스터 대신 이 버스로 보냅니다. 이 기능은 서브그룹이고 오프라인 렌더링과 실시간 재생에 모두 적용됩니다.
  `output`이 바뀌면 재생기를 다시 생성합니다. `folder`는 화면에서 트랙을 묶어 보여 주기만 합니다.
  버스 이름을 변경하거나 버스를 삭제하는 코드는 센드와 출력을 함께 수정합니다.
- 바운스는 엔진의 `rendering/Bounce`와 앱의 `Bouncer`(`BounceJob`, `withBounce`)가 처리합니다.
  `bounceComposition`은 바운스할 트랙과 사이드체인 키만 울리고 버스와 마스터 효과를 뺍니다. 이때 오프라인 렌더링의 `stemTracks`와 `stemsPreFader`를 사용합니다.
  바운스한 오디오 트랙을 추가한 곡은 원래 곡과 24비트 안에서 같아야 합니다 (`test_bounce.cpp`).
- 음표 다듬기는 엔진의 `NoteEdits` 함수이고 피아노 롤의 `toolsMenu`가 호출합니다.
  음표 다듬기에는 퀀타이즈의 강도와 스윙, 벨로시티, 휴머나이즈, 레가토, 스케일, 화음 펼치기, 역행, 반행이 있습니다.
  재생할 때 음표를 생성하는 아르페지에이터 같은 MIDI 효과는 두지 않습니다. 펼친 음표는 곡에 기록되어 사람이 직접 확인합니다.
- 피아노 롤의 여러 트랙 편집은 트랙마다 `NoteEdits` 함수를 호출하고 바뀐 트랙을 `Project::edit` 하나(`commitTracks`)로 반영합니다.
  선택한 음표는 보이는 트랙의 `selection_`과 함께 편집하는 트랙마다의 `others_`에 저장됩니다.
  선택한 음표를 수정하는 새 명령은 `editSelection`이나 `applyTool`을 거쳐 여러 트랙에 적용되게 합니다.
- 피아노 롤의 세로축은 줄 맵입니다 (`virtualOf`, `pitchOfVirtual`). 피아노 보기의 줄은 음높이이고 드럼 보기의 줄은 이름 있는 건반과 사용한 건반입니다.
  세로 위치를 다루는 새 코드는 `pitchY`, `pitchAt`, `movedPitch`를 사용하고 음높이에 값을 직접 더하지 않습니다.
  스텝 입력은 `MainComponent::stepNote`이고 컴퓨터 키보드와 MIDI 입력이 호출합니다.
- `scorePart`가 같은 트랙들은 악보의 한 파트이고 트랙마다 보표 하나를 차지합니다. 피아노의 두 손이 이런 예입니다.
  연주 가능성 검사(`analysis/Playability`)도 트랙 하나를 손 하나로 간주합니다. `scorePart`와 연주 가능성 검사는 소리에 영향을 주지 않습니다.
- 악보의 연주 기호는 앞꾸밈음, 굴리는 화음, 스타카토, 페달, 셈여림입니다. `buildScore`는 연주 기호를 음표의 시작과 길이, 벨로시티, CC64 오토메이션에서 읽어 냅니다
  (`NotatedEvent::grace`, `arpeggio`, `staccato`, `NotatedMeasure::directions`). 연주 기호는 곡에 따로 기록하지 않습니다.
- 조는 곡의 `key`와 `keyChanges`이고 `keyChanges`는 마디 줄에서 조를 변경합니다. 조는 소리에 사용하지 않고 악보의 조표와 철자, MIDI 조표에만 사용합니다.
  조가 없으면 `scoreKey`가 추정합니다. 악보 모델(`buildScore`)은 MusicXML 내보내기와 앱의 악보 보기가 함께 사용합니다.
  악보 모델을 수정하면 모든 곡을 내보내 마디마다 보표의 길이 합이 마디 길이와 같은지 확인합니다.
- 박자는 처음 박자 `timeSignature`와 곡 중간의 `meterChanges`(`[{ "beat", "timeSignature" }]`)입니다. `meterChanges`의 박은 앞 박자의 마디 줄에 놓입니다.
  마디를 세는 코드는 모두 `Composition::meters()`(`timing/MeterMap`)를 사용합니다.
  `barBeats()`는 처음 박자의 마디 길이일 뿐이므로 새 코드에서 마디 번호를 셀 때 사용하지 않습니다.
- 자동 저장 파일은 앱 데이터 폴더(`~/Library/Application Support/InitialDAW/Autosave/`)에 기록합니다. 파일 감시와 생성 스크립트 때문에 곡 파일 옆에는 기록하지 않습니다.
  테스트(`persist=false`)는 자동 저장 파일을 기록하지 않습니다.
- 영상은 곡의 최상위 `video`(`{ "file", "offsetSeconds" }`)이고 소리에 사용하지 않습니다. `offsetSeconds`는 영상의 0초가 놓인 곡의 초입니다.
  영상은 초 단위로 흐르므로 편곡 함수는 `video`를 이동하지 않습니다. 영상 읽기와 쓰기는 엔진의 `media/Video`만 처리합니다.
  `media/Video`는 JUCE 대신 AVFoundation을 사용합니다. 프레임 레이트는 분수 `FrameRate`로 다룹니다. 예를 들어 29.97은 30000/1001입니다.
  프레임 번호는 `frameAtSeconds`로, 타임코드는 `timecodeAt`으로 계산합니다.
  영상에 음악을 입힐 때는 렌더러의 `RenderOptions::onAudio`로 최종 소리를 전달받습니다. `writeScoredVideo`는 영상 샘플을 그대로 복사합니다.
  압축 샘플의 시각은 미디어 시간축의 시각입니다. 그래서 비교할 때는 편집 목록을 적용한 시각(`videoSampleDigests`)을 사용합니다. mp4는 B 프레임의 지연을 편집 목록으로 감춥니다.
- 음표의 가사(`lyric`)는 그 음표에서 부르는 음절이고 `-`는 앞 음절을 이어 부르는 음표를 뜻합니다. 가사는 소리에 사용하지 않습니다.
  렌더링과 재생 결과는 가사 때문에 바뀌면 안 됩니다. `export-midi`만 가사를 음표 시작 위치의 가사 메타 이벤트(FF 05, UTF-8)로 기록합니다.
  편집은 가사를 원래 객체에 남기고 복사와 붙여넣기에서 가사도 함께 복사합니다.

## 라이선스 (2026-10-06 정리)

- 악보 글꼴 Bravura(SIL OFL 1.1)는 앱에 바이너리 데이터로 포함됩니다. 릴리스에는 `OFL.txt`를 함께 둡니다 (`tools/collect-licenses.sh`).
- 코드와 실행 파일의 라이선스는 AGPLv3(`LICENSE`, AGPL-3.0-only)입니다. 제3자 구성 요소 목록은 `THIRD-PARTY.md`에 있습니다.
- 저장소에 제3자 코드를 추가하지 않습니다. 새 의존성은 `build.sh`에서 태그나 커밋으로 고정해 내려받고 `THIRD-PARTY.md`와 `tools/collect-licenses.sh`에 함께 기록합니다.
- `external/`은 커밋하지 않습니다. 이 폴더에는 JUCE, sfizz, LAME, VSCO 2 CE, Sonatina Symphonic Orchestra, FreePats 기타, Karoryfer 첼로, Iowa 바이올린과 첼로, Accurate-Salamander 피아노,
  VCSL의 하프시코드, 리코더, 음비라, 발라폰, 오카리나, 손 타악기, 오르간, 플러그인이 있습니다.
- MP3 인코더 LAME 4.0은 LGPL-2.0 이상이고 실행 파일에 정적으로 링크합니다. 릴리스에는 LAME 소스(`external/lame/lame-4.0.tar.gz`)나 그 링크를 함께 둡니다 (`THIRD-PARTY.md`).
- Sonatina Symphonic Orchestra는 CC Sampling Plus 1.0입니다. 출처를 표기해야 하고 광고와 홍보에 사용하는 것은 금지됩니다. 그 샘플로 만든 곡 자체를 알리는 것만 허락됩니다.
- VSCO 2 CE, FreePats 스페인 클래식 기타, Karoryfer x bigcat 첼로는 CC0입니다. Versilian Community Sample Library의 하프시코드, 리코더, 음비라, 발라폰, 오카리나, 손 타악기, 오르간도 CC0입니다.
- University of Iowa의 바이올린과 첼로 녹음은 어떤 목적이든 제한 없이 사용해도 된다고 스튜디오가 밝히고 있습니다. 이 녹음의 출처는 밝혀 둡니다.
- Accurate-Salamander 피아노는 CC-BY 3.0이고 이 피아노를 사용한 곡에 출처를 밝힙니다.
- Surge XT는 GPL-3.0이고 Dexed처럼 실행 중에만 불러옵니다. Surge XT는 함께 배포하지 않습니다.
- 국악기 녹음(국립국악원, 공공누리 제1유형)은 그 녹음을 사용한 곡에 출처를 밝힙니다. 출처 문구는 `THIRD-PARTY.md`에 있습니다.
- 샘플과 곡은 릴리스에 포함하지 않습니다.

## 문서와 커밋

문서와 코드 주석의 작성 규칙은 [AGENTS.md](AGENTS.md)에 있고 용어는 [용어집](docs/glossary.md)을 따릅니다.

- 커밋 메시지는 영어로 작성하고 타입 접두사(feat:, fix:, docs:, test:, chore:)를 붙입니다.
- Claude와 함께 작성한 커밋에는 `Co-Authored-By` 줄을 남깁니다.
- push한 이력은 재작성하지 않습니다.
