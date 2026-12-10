# JUCE 제거와 자체 프레임워크 (장기 계획, 2026-11-03 중단)

> 2026-11-03에 이 계획을 중단하고 JUCE를 계속 사용하기로 결정했습니다. JUCE를 대체하려고 JUCE 코드를 참고하면서 의도적으로 다르게 작성하는 것은 부적절하기 때문입니다.
> 2단계를 시작하면서 JUCE 소스를 읽어 동작을 똑같이 맞추고 코드는 다르게 작성하려 했습니다. 1단계에서 직접 구현한 FFT, 리버브, 표준 MIDI 파일, XML 쓰기, 오디오 파일 형식, 녹음기의 쓰기 스레드도 JUCE 구현에 맞춰 작성한 코드입니다.
> 하지만 저자는 이 코드를 그대로 두기로 했습니다. 실행 파일의 라이선스는 지금처럼 AGPLv3입니다.
> 2026-11-12에 저장소 코드의 라이선스도 MIT에서 AGPLv3로 변경했습니다. 아래 1절의 MIT 목표는 그 전의 목표입니다.
> 아래는 그때까지의 계획과 기록입니다.

> 작성일: 2026-10-25. JUCE를 제거하고 필요한 부분을 직접 개발하는 장기 계획입니다. 작업 브랜치는 `own-framework`이고 별도의 git worktree인 `../InitialDAW-own`에서 작업합니다.

## 1. 목표

- 엔진(`music-render`)과 앱이 JUCE 없이 빌드되고 지금과 같은 결과를 냅니다.
- 저장소의 코드와 실행 파일을 모두 MIT 라이선스로 배포하는 것이 목표입니다. 의존성은 BSD, zlib 같은 허용 라이선스만 사용합니다.
  JUCE 8의 모든 모듈은 AGPLv3 또는 상용 라이선스이고 근거는 `external/juce/LICENSE.md`에 있습니다. 그래서 JUCE 모듈이 하나라도 남아 있으면 이 목표를 이루지 못합니다.
- 지금의 기능과 테스트를 하나도 잃지 않습니다. 특히 창 없이 화면을 PNG로 그리는 테스트(`--snapshot`, `--edit-test`)는 새 화면 도구에서도 가장 먼저 갖춥니다.
  이 테스트가 없으면 화면 작업을 검증할 방법이 없습니다.

## 2. 원칙

1. 기준선과 같아야 다음 단계로 넘어갑니다. 0단계에서 지금 엔진의 결과를 기준선으로 저장합니다. 결과는 곡마다의 렌더링, 내보낸 파일, 검사 결과, 저장 형식, 화면 PNG입니다.
   각 단계의 결과는 기준선과 비트 단위로 같아야 합니다. 다를 수밖에 없는 곳은 차이를 측정해 이 문서에 이유와 함께 적습니다.
2. 엔진 단계는 main에 병합합니다. 1~4단계는 단계마다 기준선과 같은지 확인한 뒤 main에 병합합니다. 오래 갈라진 브랜치로 두지 않습니다.
   화면 도구 단계인 5~6단계만 이 브랜치에서 오래 진행하고 완료하면 병합합니다.
3. 교체하는 동안에도 앱은 계속 빌드되고 동작합니다. 엔진의 타입이 바뀌면 같은 커밋에서 앱의 사용처도 수정합니다.
4. macOS 시스템 프레임워크는 사용합니다. Accelerate(vDSP), AudioToolbox, CoreAudio, CoreMIDI, AppKit, CoreGraphics, CoreText, ImageIO는
   운영체제의 일부이므로 라이선스 부담이 없습니다. 플랫폼은 지금처럼 macOS 하나입니다.
5. 새 의존성은 허용 라이선스인 것만 사용하고 버전을 고정합니다. `build.sh`에서 태그나 커밋, 체크섬으로 고정하고 `THIRD-PARTY.md`와
   `tools/collect-licenses.sh`에 적습니다. 이는 지금 규칙과 같습니다. 저장소에 제3자 코드를 추가하지 않습니다.

## 3. JUCE를 사용하는 곳 (2026-10-25 소스 기준)

2026-10-25 소스에서 센 JUCE 사용량은 아래 표와 같습니다.

| 위치 | 줄 수 | JUCE를 사용하는 파일 | 사용 횟수 |
|---|---|---|---|
| `engine/src` | 24,489 | 96개 중 63개 | 1,651 |
| `app/src` | 24,412 | 52개 전부 | 4,108 |
| `engine/tests` | | 31개 중 27개 | 약 370 |

엔진의 분야별 사용처와 대체 방법은 아래 표와 같습니다.

| 분야 | 사용하는 곳 | JUCE 타입 (횟수) | 대체 |
|---|---|---|---|
| JSON 트리 | composition(576), cli(275), effects, midi | `var` 605, `DynamicObject` 86, `Array` 74, `JSON` 25, `Identifier` 22 | 자체 `mr::Json`. 키 순서를 유지하는 객체이고 값 의미론을 따릅니다. 파서와 저장 형식(`writeJson`)은 지금 출력과 바이트 단위로 같아야 합니다 |
| 문자열, 파일 | 거의 전부 | `String` 255, `File` 205, `StringArray`, `MemoryBlock`, 스트림 | UTF-8 `std::string`, `std::filesystem::path`, 작은 파일 도우미 함수 |
| 오디오 버퍼 | effects, rendering, instruments, realtime | `AudioBuffer` 122, `FloatVectorOperations`, `Decibels` | 자체 `mr::AudioBuffer`. 채널 포인터 배열이고 외부 메모리를 가리키는 모드가 있습니다 |
| MIDI | rendering, midi, realtime, instruments | `MidiMessage` 44, `MidiBuffer` 11, `MidiMessageSequence`, `MidiFile` | 자체 MIDI 이벤트와 표준 MIDI 파일 읽기, 쓰기 |
| FFT | analysis, effects | `dsp::FFT` | Accelerate vDSP. JUCE도 macOS에서는 vDSP를 사용하므로 같은 결과를 기대합니다 |
| 리버브 | effects | `juce::Reverb` | Freeverb 계열의 같은 알고리즘을 직접 구현합니다. 연산 순서까지 같게 해 비트 단위로 맞춥니다 |
| 오디오 파일 | io, instruments(AudioClips), realtime(녹음) | `AudioFormatManager`, 읽기와 쓰기, `ThreadedWriter` | WAV, AIFF는 직접 구현합니다. FLAC은 libFLAC, Ogg는 libogg와 libvorbis를 사용합니다. 모두 BSD 라이선스이고 JUCE에 들어 있던 판과 같은 판입니다. MP3 디코딩은 AudioToolbox 또는 CC0 라이선스의 minimp3를 사용합니다 |
| MusicXML | notation | `XmlElement` | XML 출력을 직접 작성 |
| 플러그인 호스팅 | plugins, realtime, instruments | `AudioPluginInstance`, `PluginDescription`, `AudioPluginFormatManager`, `AudioPlayHead`, 메시지 스레드 | VST3 SDK로 직접 호스팅하고 SDK는 3.8부터 MIT 라이선스입니다. AU는 AudioToolbox를 사용합니다. 곡에 저장된 기존 `plugin.state`는 JUCE의 상태 형식이므로 이 형식을 읽고 저장해야 합니다 |
| 그 밖 | 곳곳 | `Random`, `MathConstants`, `jlimit`, `roundToInt`, `ScopedJuceInitialiser` | 표준 라이브러리와 작은 도우미 함수 |

앱은 화면, 오디오 장치, MIDI 입력, 화면 밖 그리기, 플러그인 편집기 창에서 JUCE를 사용합니다.
화면에서는 `Component` 112회, `Graphics` 107회, `PopupMenu` 117회, `Slider` 57회와 마우스와 키 이벤트, 파일 대화상자, 창을 사용합니다.
오디오 장치는 `AudioDeviceManager`, MIDI 입력은 `MidiInput`이고 화면 밖 그리기는 스냅샷에 사용합니다.

## 4. 단계

단계별 내용과 검증 기준은 아래 표와 같습니다.

| 단계 | 내용 | 검증 기준 | 병합 대상 |
|---|---|---|---|
| 0 | 기준선과 도구: 곡마다의 렌더링 해시, 내보낸 파일, 검사 결과, 저장 형식 왕복, 화면 PNG를 저장하고 비교하는 도구. 렌더링의 결정성 확인 | 같은 커밋으로 두 번 생성한 기준선이 같음 | main |
| 1 | 엔진의 말단 교체: FFT, 리버브, 오디오 파일 형식, MIDI 파일, MusicXML, base64 | 모든 곡의 렌더링과 내보낸 파일이 기준선과 같음 | main |
| 2 | 엔진의 기초 타입 교체: `mr::Json`, 문자열, 경로, 오디오 버퍼, MIDI 이벤트. 앱의 사용처도 함께 교체 | 렌더링, 저장 형식 왕복, `validate` 출력, 명령줄 테스트, 앱 테스트가 모두 같음 | main |
| 3 | 플러그인 호스팅 직접 구현: VST3, AU, 별도 프로세스 검사, JUCE 상태 형식 호환, 테스트용 플러그인을 VST3 SDK로 다시 작성 | 테스트 플러그인과 Dexed 곡의 렌더링이 같음. 실제 플러그인 창은 저자가 확인 | main |
| 4 | 앱의 오디오와 MIDI 입출력: CoreAudio, CoreMIDI | `--self-test` 통과, 레이턴시와 끊김을 측정해 기록. 실제 장치는 저자가 확인 | main |
| 5 | 화면 도구 직접 개발: AppKit 창 위에 CoreGraphics와 CoreText로 그리는 부품 모음. 화면 밖 PNG 그리기, 고해상도, 한국어 입력(NSTextInputClient). 메뉴와 파일 대화상자는 시스템 것을 사용 | 부품마다 PNG 스냅샷 테스트 | 이 브랜치 |
| 6 | 패널 이전: 트랙 보기, 피아노 롤, 믹서, 효과 편집기, 신스 패널, 악보 보기, 대화상자. 이전하는 동안 JUCE 앱과 새 앱을 함께 빌드 | `--edit-test`의 모든 항목, 스냅샷, 저자의 사용 확인 | 완료 후 main |
| 7 | JUCE 제거: `build.sh`, CMake, `THIRD-PARTY.md`, `LICENSES/AGPL-3.0.txt`, README 정리 | JUCE 없이 처음부터 빌드하고 모든 테스트 통과 | main |

1~4단계가 끝나면 `music-render`는 JUCE 없이 빌드됩니다. 화면 단계에서 멈추더라도 엔진은 MIT 라이선스만으로 배포 가능합니다.

## 5. 0단계: 기준선

저장 위치는 커밋하지 않는 `build/baseline/`입니다. 기준선을 생성한 엔진 바이너리도 함께 보관합니다. 그래서 해시가 다른 곡이 나오면 그 곡만
이전 바이너리로 다시 렌더링해 차이를 측정합니다. 렌더링 파일 전체를 보관하지 않는 이유는 디스크 공간입니다.
2026-10-25에 남은 공간은 17GB였고 곡 38개를 32비트로 보관하면 약 2.6GB입니다.

기준선에 포함하는 항목은 아래와 같습니다.

- 곡마다: 대상은 `songs/`, `engine/examples/`, `templates/`의 곡입니다. `validate` 출력, 32비트 부동소수점 WAV 렌더링의 해시와 길이, 피크, RMS를 저장합니다.
  `export-midi`와 `export-musicxml`의 해시, 저장 형식 왕복 JSON의 해시도 저장합니다. 저장 형식 왕복 JSON은 읽어서 다시 저장한 JSON입니다.
- 내보내기 형식마다: WAV 16/24/32, FLAC, Ogg, MP3, 반복 구간, 스템으로 짧은 곡 하나를 내보낸 파일의 해시
- 앱 화면: 지금 CTest가 그리는 스냅샷과 README 스크린샷 명령의 PNG 해시
- 테스트 수: 단위 테스트, 명령줄 테스트, `--edit-test`의 통과 항목 수

결정성: 2026-10-25에 「붉은 별」을 같은 바이너리로 연달아 두 번 렌더링했더니 해시가 달랐습니다. 다른 샘플은 2,228만 개 가운데 33만 개였고 17.6~77초 사이의 34곳에 있었습니다.
가장 큰 차이는 -150.5 dBFS입니다. 오프라인 렌더러는 트랙을 고정된 순서로 처리합니다. 그래서 원인은 sfizz가 샘플을 백그라운드에서 읽어 오는 시점입니다.
이 문제는 D8 계획 5절의 경쟁 상태와 원인이 같고 그때는 부하가 클 때 음이 끊겼습니다. sfizz 소스를 수정할지는 아직 저자가 결정할 일입니다.
그래서 기준선 도구는 렌더링 파일을 보관하고 해시가 다르면 샘플 차이를 측정합니다. 차이가 -90 dBFS 아래면 같다고 판단합니다.
같은 기준 바이너리로 다시 렌더링해도 「늦은 편지」는 -97.2 dBFS, 「세 목소리」 「한숨」 트리오판은 -119.7 dBFS까지 달랐습니다.
차이가 곡 전체에 퍼지는 이유는 목표 LUFS 맞춤이 곡 전체의 게인을 조금 변경하기 때문입니다. 곡 렌더링 비교는 대략적인 확인이고 정밀한 확인은 `test_parity.cpp`의 비교 테스트가 맡습니다.

비교 테스트(`engine/tests/test_parity.cpp`)는 JUCE가 아직 빌드에 들어 있는 동안 새 구현과 JUCE 구현에 같은 입력을 전달합니다. 그리고 결과가 비트나 바이트 단위로 같은지 확인합니다.
JUCE를 제거한 뒤에는 이 테스트가 사용하던 기대값을 파일로 남겨 비교합니다.
음이 끊기는 경우는 차이가 훨씬 커서 렌더링 비교의 허용치에 걸립니다. 기준선을 생성하는 동안 부하가 높았던 곡이 비교에서 문제가 되면 그 곡의 기준선만 다시 생성합니다.
명령은 `tools/baseline.py make --only <곡>`입니다.

사용법은 아래와 같습니다.

```bash
tools/baseline.py make                 # 기준선 생성 (곡 64개, 한 코어로 두 시간 남짓)
tools/baseline.py check                # 지금 빌드를 기준선과 비교
tools/baseline.py check --only red-star
tools/baseline.py diff songs/red-star/red_star.json   # 기준 엔진과 지금 엔진의 샘플 차이
```

## 6. 위험과 저자 확인이 필요한 것

예상한 위험과 대응은 아래 표와 같습니다.

| 위험 | 대응 |
|---|---|
| JSON 파서의 숫자 해석이 JUCE와 미세하게 다르면 렌더링이 달라집니다 | 모든 곡과 테스트 JSON을 두 파서로 읽어 값을 비교하는 차등 테스트를 먼저 작성합니다 |
| `juce::var`는 객체를 참조로 공유하고 `mr::Json`은 값으로 복사합니다. 공유에 의존하던 코드가 있으면 동작이 바뀝니다 | 교체하기 전에 `var` 객체를 수정하는 곳을 모두 찾아 목록을 작성하고 하나씩 확인합니다 |
| 기존 곡에 저장된 플러그인 상태는 JUCE가 생성한 형식입니다 | JUCE의 VST3, AU 상태 형식을 읽고 같은 형식으로 저장하는 변환기를 작성합니다. `engine/examples/dexed_demo.json`으로 확인합니다 |
| 플러그인 호스팅은 플러그인마다 예외가 많습니다 | Dexed와 테스트 플러그인으로 자동 테스트를 하고 저자가 가진 플러그인으로 직접 확인합니다 |
| 오디오 장치의 레이턴시, 끊김, 장치 변경 | 자동 테스트로 콜백 시간과 끊김 횟수를 측정합니다. 실제 장치는 저자가 확인합니다 |
| 트랙 이름, 마커, 가사의 한국어 입력 | 화면 도구의 첫 부품에 NSTextInputClient를 포함하고 입력 중인 글자를 그리는 스냅샷 테스트를 작성합니다. 실제 입력은 저자가 확인합니다 |
| 화면을 이전하는 동안 main에 새 기능이 들어가면 두 브랜치가 갈라집니다 | 5~6단계 동안에는 main의 새 기능을 줄이고 이 브랜치에 main을 자주 병합합니다 |
| 디스크 공간 | 기준선은 해시와 요약만 보관합니다 |

## 7. 진행

### 0단계 체크리스트

- [x] 작업 폴더 `../InitialDAW-own`과 빌드. `external/`은 main의 폴더를 링크했습니다. CTest 12개가 통과합니다
- [x] 기준선 도구 `tools/baseline.py`의 생성, 비교, 샘플 차이
- [x] 저장 형식 왕복 명령 `music-render format`과 명령줄 테스트
- [x] 렌더링 결정성 확인: 같은 바이너리로도 결과가 다릅니다. 「붉은 별」은 -150 dBFS, 「늦은 편지」는 -97.2 dBFS입니다. 비교는 -90 dBFS 허용치를 사용하고 정밀한 확인은 비교 테스트가 맡습니다
- [x] 기준선 저장: 곡 64개, 렌더링 2,278초, 2.7GB. 같은 엔진으로 네 곡을 다시 렌더링하자 둘은 해시까지 같았고 둘은 -132.5, -144.5 dBFS 차이였습니다

### 1단계 체크리스트

- [x] FFT: `dsp/Fft`는 vDSP를 사용하고 JUCE vDSP 엔진과 주파수 빈 배치와 배율이 같습니다. 컨볼루션 리버브, 어택 감지, 음높이 측정이 이 FFT를 사용합니다. 비교 테스트에서 길이 2~32768의 정방향, 역방향, 크기 결과가 비트 단위로 같습니다. 컨볼루션 리버브를 사용하는 곡 45개의 렌더링이 해시까지 같습니다
- [x] 알고리즘 리버브: `dsp/Freeverb`는 같은 상수, 같은 0.01초 선형 변화, 같은 연산 순서를 사용합니다. 비교 테스트에서 44.1, 48, 96 kHz와 여러 블록 크기, 파라미터 값으로 결과가 비트 단위로 같습니다. 이 리버브를 사용하는 곡은 없습니다
- [x] 표준 MIDI 파일: `midi/Smf`는 같은 시각 이벤트의 삽입 순서, 같은 음이 겹칠 때의 노트 오프 삽입, 러닝 스테이터스를 JUCE와 같게 처리합니다. 읽을 때는 같은 시각의 노트 오프를 노트 온보다 앞에 둡니다. 비교 테스트와 곡 64개의 `export-midi` 결과가 바이트 단위로 같습니다
- [x] MusicXML: `io/XmlWriter`는 공백 두 개 들여쓰기, 문자 실체 참조와 숫자 참조, 짝수 쪽 반올림의 템포를 사용합니다. 곡 64개의 `export-musicxml` 결과가 바이트 단위로 같습니다
- [x] 오디오 파일 쓰기: `io/Codecs`. WAV는 RIFF, 52바이트 JUNK, fmt, smpl, data 순서로 기록합니다. 정수 샘플은 `round(INT_MAX × x)`를 오른쪽으로 시프트한 값입니다. FLAC은 libFLAC 1.4.3에서 압축 수준 5를 지정한 뒤 loose mid-side를 켜고 STREAMINFO를 끝에 다시 기록합니다. Ogg는 libogg 1.3.5와 libvorbis 1.3.7을 사용합니다. Ogg 입력은 정수로 변환했다가 2^-31을 곱한 값이고 4096개 값을 채널 수로 나눈 프레임 단위로 넘깁니다. 비교 테스트에서 모노와 스테레오, 모든 비트 깊이, Ogg 품질 0, 6, 10이 JUCE와 바이트 단위로 같습니다. Ogg는 스트림 번호와 CRC를 제외하고 비교합니다. 기준선의 내보내기 12가지도 바이트 단위로 같습니다
- [x] 오디오 파일 읽기: WAV와 AIFF를 읽고 FLAC은 libFLAC, Ogg는 vorbisfile, MP3와 그 밖의 형식은 AudioToolbox로 읽습니다. WAV, FLAC, Ogg를 읽은 float 값이 JUCE와 비트 단위로 같습니다
- [x] 녹음기: JUCE의 쓰기 스레드 대신 잠금 없는 링 버퍼와 쓰기 스레드를 사용합니다
- [x] 엔진 소스(`engine/src`)에서 `juce_dsp`, `juce_audio_formats`를 사용하지 않습니다. 앱이 아직 사용하므로 `music_render_core`의 링크에는 남아 있습니다. 5~7단계에서 제거합니다
