# InitialDAW: 음악 엔진(engine/)과 그 위의 DAW 앱(app/)
#
# ./build.sh가 의존 소스를 내려받고 설정, 빌드, 테스트를 실행합니다.
# JUCE 8과 sfizz는 external/에 내려받아 사용하고 커밋하지 않습니다.

cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(InitialDAW VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)   # 엔진의 영상(AVFoundation)과 앱의 컴퓨터 키보드 입력
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(MUSIC_RENDER_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/juce" CACHE PATH "JUCE 8 source tree")
if(NOT EXISTS "${MUSIC_RENDER_JUCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "JUCE not found at ${MUSIC_RENDER_JUCE_DIR}. Run ./build.sh (it clones JUCE 8.0.10) or pass -DMUSIC_RENDER_JUCE_DIR=<path>.")
endif()
add_subdirectory("${MUSIC_RENDER_JUCE_DIR}" juce EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# sfizz(SFZ 샘플러, BSD-2-Clause)입니다. external/sfizz에 내려받아 정적 라이브러리로 포함합니다.
# ---------------------------------------------------------------------------
option(MUSIC_RENDER_WITH_SFIZZ "Build SFZ support with sfizz" ON)
set(MUSIC_RENDER_SFIZZ_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/sfizz" CACHE PATH "sfizz source tree")
if(MUSIC_RENDER_WITH_SFIZZ)
  if(NOT EXISTS "${MUSIC_RENDER_SFIZZ_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "sfizz not found at ${MUSIC_RENDER_SFIZZ_DIR}. Run ./build.sh or configure with -DMUSIC_RENDER_WITH_SFIZZ=OFF.")
  endif()
  foreach(opt SFIZZ_JACK SFIZZ_RENDER SFIZZ_SHARED SFIZZ_TESTS SFIZZ_DEMOS SFIZZ_DEVTOOLS SFIZZ_BENCHMARKS ENABLE_LTO SFIZZ_USE_SNDFILE SFIZZ_GIT_SUBMODULE_CHECK)
    set(${opt} OFF CACHE BOOL "" FORCE)
  endforeach()
  # sfizz에 딸린 atomic_queue는 새 clang이 기본 오류로 막는 문법을 사용합니다.
  # 그래서 sfizz 디렉터리에서만 이 오류를 끕니다.
  include(CheckCXXCompilerFlag)
  check_cxx_compiler_flag(-Wno-missing-template-arg-list-after-template-kw MUSIC_RENDER_HAS_TEMPLATE_KW_FLAG)
  set(MUSIC_RENDER_SAVED_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  if(MUSIC_RENDER_HAS_TEMPLATE_KW_FLAG)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-missing-template-arg-list-after-template-kw")
  endif()
  add_subdirectory("${MUSIC_RENDER_SFIZZ_DIR}" sfizz EXCLUDE_FROM_ALL)
  set(CMAKE_CXX_FLAGS "${MUSIC_RENDER_SAVED_CXX_FLAGS}")
endif()

# ---------------------------------------------------------------------------
# LAME(MP3 인코더, LGPL-2.0)입니다. ./build.sh가 external/lame/install에 정적 라이브러리로 빌드합니다.
# 라이브러리가 없으면 MP3 내보내기를 끕니다.
# ---------------------------------------------------------------------------
set(MUSIC_RENDER_LAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/lame/install" CACHE PATH "LAME install prefix")
if(EXISTS "${MUSIC_RENDER_LAME_DIR}/lib/libmp3lame.a" AND EXISTS "${MUSIC_RENDER_LAME_DIR}/include/lame/lame.h")
  add_library(music_render_lame STATIC IMPORTED)
  set_target_properties(music_render_lame PROPERTIES
    IMPORTED_LOCATION "${MUSIC_RENDER_LAME_DIR}/lib/libmp3lame.a"
    INTERFACE_INCLUDE_DIRECTORIES "${MUSIC_RENDER_LAME_DIR}/include")
else()
  message(STATUS "LAME not found at ${MUSIC_RENDER_LAME_DIR}: MP3 export is disabled (./build.sh builds it)")
endif()

enable_testing()
add_subdirectory(engine)

# Music IR(tools/musicir): 생성 스크립트가 곡 JSON 옆에 저장하는 의미 계층과 조회, 검사 명령줄
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME music_ir COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/musicir/tests/test_music_ir.py"
           "$<TARGET_FILE:music-render>")
  # 테스트에 사용하는 곡(songs/)이 없는 사본에서는 건너뜁니다.
  set_tests_properties(music_ir PROPERTIES SKIP_RETURN_CODE 77)
endif()

option(INITIALDAW_BUILD_APP "Build the DAW application" ON)
if(INITIALDAW_BUILD_APP AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app/CMakeLists.txt")
  add_subdirectory(app)
endif()
