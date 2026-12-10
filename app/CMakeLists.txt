# DAW 앱입니다. 엔진의 핵심 라이브러리(music_render_core)를 링크합니다.
# JUCE 모듈은 그 라이브러리에 한 번만 컴파일되어 있습니다.

juce_add_gui_app(InitialDAW
  PRODUCT_NAME "InitialDAW"
  COMPANY_NAME "InitialDAW"
  BUNDLE_ID "com.biud436.initialdaw"
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "오디오 트랙에 녹음할 때 마이크나 오디오 인터페이스의 오디오 입력을 사용합니다."
  VERSION "${PROJECT_VERSION}")

target_sources(InitialDAW PRIVATE
  src/Main.cpp
  src/Theme.cpp
  src/Project.cpp
  src/AudioEngine.cpp
  src/MidiInputs.cpp
  src/MidiLearn.cpp
  src/Grooves.cpp
  src/TransportBar.cpp
  src/ToolStrip.cpp
  src/ArrangementPanel.cpp
  src/HarmonyMenu.cpp
  src/HarmonyPicker.cpp
  src/PianoRollPanel.cpp
  src/PianoRollAudio.cpp
  src/ScorePanel.cpp
  src/TypingKeyboard.cpp
  src/MixerText.cpp
  src/AutomationTargets.cpp
  src/MixerPanel.cpp
  src/AnalyzerPanel.cpp
  src/EffectEditor.cpp
  src/SynthPanel.cpp
  src/InstrumentWindow.cpp
  src/Bouncer.cpp
  src/Exporter.cpp
  src/ExportDialog.cpp
  src/NewSongDialog.cpp
  src/VideoView.cpp
  src/MainComponent.cpp
  src/MainComponentVideo.cpp)

if(APPLE)
  target_sources(InitialDAW PRIVATE src/NativeKeys.mm)   # 컴퓨터 키보드 연주의 키 입력을 JUCE보다 먼저 수신합니다.
  target_sources(InitialDAW PRIVATE src/NativePrint.mm)  # PDFKit의 인쇄 창으로 악보를 인쇄합니다.
  target_link_libraries(InitialDAW PRIVATE "-framework PDFKit")
endif()

# 악보 보기의 SMuFL 글꼴입니다. ./build.sh가 external/bravura에 내려받습니다.
# 글꼴이 없으면 악보 보기가 글꼴이 없다고 알립니다.
set(INITIALDAW_BRAVURA "${CMAKE_SOURCE_DIR}/external/bravura/Bravura.otf")
if(EXISTS "${INITIALDAW_BRAVURA}")
  juce_add_binary_data(InitialDAWFonts NAMESPACE InitialDAWFonts SOURCES "${INITIALDAW_BRAVURA}")
  target_link_libraries(InitialDAW PRIVATE InitialDAWFonts)
  target_compile_definitions(InitialDAW PRIVATE INITIALDAW_HAS_BRAVURA=1)
endif()

target_include_directories(InitialDAW PRIVATE src)
target_compile_definitions(InitialDAW PRIVATE
  INITIALDAW_VERSION="${PROJECT_VERSION}")
target_link_libraries(InitialDAW PRIVATE music_render_core)

# 화면 테스트: 예제 곡을 열어 창 없이 PNG로 그립니다.
# 앱이 실행되고 곡을 읽고 화면을 그리는지 확인합니다.
add_test(NAME app_snapshot
         COMMAND InitialDAW --snapshot "${CMAKE_BINARY_DIR}/app-snapshot.png" --size 1280x800 --track 1
                 "${CMAKE_SOURCE_DIR}/engine/examples/orchestral_demo.json")

# 믹서 화면 테스트: 믹서와 효과 파라미터 영역을 그립니다.
# 실시간 재생기를 장치 없이 실행해 미터를 채웁니다.
add_test(NAME app_mixer_snapshot
         COMMAND InitialDAW --snapshot "${CMAKE_BINARY_DIR}/app-mixer-snapshot.png" --size 1280x800 --track 0 --at 4 --effect master:0
                 "${CMAKE_SOURCE_DIR}/engine/examples/orchestral_demo.json")

# 악보 보기 화면 테스트: 선택한 트랙의 악보를 그립니다.
# 악보 모델, 줄 나누기, Bravura 글꼴을 확인합니다.
add_test(NAME app_score_snapshot
         COMMAND InitialDAW --snapshot "${CMAKE_BINARY_DIR}/app-score-snapshot.png" --size 1280x800 --track 0 --score
                 "${CMAKE_SOURCE_DIR}/engine/examples/orchestral_demo.json")

# 악보 PDF 테스트: 모든 트랙을 A4 쪽으로 저장하고 트랙마다 새 쪽에서 시작합니다.
add_test(NAME app_score_pdf
         COMMAND InitialDAW --score-pdf "${CMAKE_BINARY_DIR}/app-score.pdf" --all-tracks "${CMAKE_SOURCE_DIR}/engine/examples/orchestral_demo.json")
set_tests_properties(app_score_pdf PROPERTIES PASS_REGULAR_EXPRESSION "score pdf: .*, pages [1-9][0-9]*, measures [1-9]")

# 신스 패널 화면 테스트: 내장 신스 트랙의 패널을 창 없이 그립니다.
add_test(NAME app_synth_snapshot
         COMMAND InitialDAW --snapshot "${CMAKE_BINARY_DIR}/app-synth-snapshot.png" --instrument 1
                 "${CMAKE_SOURCE_DIR}/engine/examples/dexed_demo.json")

# 악기 패널 테스트: 테스트용 신스(VST3)를 곡 안의 악기 정의로 사용합니다.
# 패널의 슬라이더로 변경한 소리가 곡에 기록되고 실행 취소로 되돌아가는지 확인합니다.
if(TARGET MusicRenderTestSynth_VST3)
  add_dependencies(InitialDAW MusicRenderTestSynth_VST3)
  add_test(NAME app_plugin
           COMMAND InitialDAW --plugin-test "$<TARGET_BUNDLE_DIR:MusicRenderTestSynth_VST3>")
endif()

# 플러그인 효과 테스트: 테스트용 효과(VST3)를 트랙과 버스의 효과 슬롯에 둡니다.
# 창의 파라미터로 변경한 소리가 효과의 state에 기록되고 실행 취소로 되돌아가는지 확인합니다.
if(TARGET MusicRenderTestEffect_VST3)
  add_dependencies(InitialDAW MusicRenderTestEffect_VST3)
  add_test(NAME app_plugin_effect
           COMMAND InitialDAW --plugin-effect-test "$<TARGET_BUNDLE_DIR:MusicRenderTestEffect_VST3>")
endif()

# 내보내기 테스트: 창 없이 대화상자의 내보내기가 엔진의 렌더링과 바이트까지 같은지 확인합니다.
# 반복 구간, 마디 범위, 정지, 플러그인 악기도 확인합니다.
if(TARGET MusicRenderTestSynth_VST3)
  add_test(NAME app_export
           COMMAND InitialDAW --export-test "$<TARGET_BUNDLE_DIR:MusicRenderTestSynth_VST3>" --png "${CMAKE_BINARY_DIR}/app-export-snapshot.png")
else()
  add_test(NAME app_export COMMAND InitialDAW --export-test --png "${CMAKE_BINARY_DIR}/app-export-snapshot.png")
endif()

# 새 곡 테스트: 창 없이 템플릿 목록과 대화상자의 만들기로 곡을 생성해 여는지 확인합니다.
# 기존 파일을 덮어쓰지 않는지도 확인합니다.
add_test(NAME app_new COMMAND InitialDAW --new-test --png "${CMAKE_BINARY_DIR}/app-new-snapshot.png")

# 편집 테스트: 예제 곡의 사본을 편집하고 실행 취소와 다시 실행을 확인합니다.
# 저장한 파일을 다시 읽어 확인합니다.
add_test(NAME app_edit
         COMMAND InitialDAW --edit-test "${CMAKE_SOURCE_DIR}/engine/examples/orchestral_demo.json")
