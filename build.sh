#!/usr/bin/env bash
# InitialDAW를 설정하고 빌드한 뒤 테스트를 실행합니다.
#
#   ./build.sh              # 빌드와 테스트
#   ./build.sh --no-test    # 빌드만
#   ./build.sh --fetch      # 의존 소스(JUCE, sfizz, LAME, 악보 글꼴 Bravura, Signalsmith Stretch, FLAC, Ogg Vorbis)만 내려받습니다
#   ./build.sh --samples    # VSCO 2 CE, Sonatina Symphonic Orchestra 일부, FreePats, Karoryfer 첼로, Iowa 바이올린과 첼로도 내려받습니다
#   ./build.sh --gugak      # 국악기 녹음(국립국악원, 대금)도 내려받습니다. 국립국악원 사이트가 요구하는 사용 목적은 내려받는 사람이 지정합니다
#                           # (GUGAK_USE_TYPE, GUGAK_USE_PURPOSE, GUGAK_AFFILIATION, 없으면 입력받습니다)
#   ./build.sh --plugins    # 무료 VSTi Dexed와 Surge XT도 내려받습니다 (macOS, external/plugins/dexed, external/plugins/surge-xt)
#
# 결과는 build/app/InitialDAW_artefacts/Release/InitialDAW.app(DAW)과 build/engine/music-render(명령줄 엔진)입니다.
# JUCE 8.0.10과 sfizz가 external/에 없으면 내려받습니다.
# MP3 내보내기에 사용하는 LAME 4.0(LGPL-2.0)은 소스를 내려받아 SHA-256을 확인하고 external/lame/install에 정적 라이브러리로 빌드합니다.
# 앱의 악보 보기에 사용하는 SMuFL 글꼴 Bravura(SIL OFL 1.1)는 릴리스 파일을 내려받아 SHA-256을 확인하고 앱에 포함합니다.
# 오디오 클립의 타임 스트레치와 피치 시프트는 Signalsmith Stretch와 그 FFT인 Signalsmith Linear를 사용합니다.
# 둘 다 MIT이고 헤더 파일만 있으며 고정한 커밋으로 내려받습니다.
# FLAC과 Ogg Vorbis의 읽기와 쓰기는 libFLAC 1.4.3, libogg 1.3.5, libvorbis 1.3.7(모두 BSD)을 사용합니다.
# 이 라이브러리는 릴리스 tar.xz를 내려받아 SHA-256을 확인하고 CMake가 정적 라이브러리로 빌드합니다.
# 샘플 악기는 --samples로 내려받습니다.
#   - VSCO 2 CE(CC0, 현악, 피아노, 타악기, 일부 목관, 약 2.8GB)
#   - Sonatina Symphonic Orchestra(CC Sampling Plus 1.0, 현악, 합창, 호른, 트롬본, 오보에, 플루트, 클라리넷, 첼레스타, 그랜드 피아노, 약 560MB)
#   - FreePats 스페인 클래식 기타(CC0, 나일론 기타, 샘플 5.2MB), 드럼 세트 MuldjordKit(CC BY 4.0, 약 320MB), 일렉트릭 베이스(CC0, 12MB)
#   - 클린과 재즈 일렉트릭 기타(CC0, 약 400MB), 테너 색소폰(CC0, 32MB), Karoryfer x bigcat 독주 첼로(CC0, zip 133MB)
#   - University of Iowa 독주 바이올린과 첼로(제한 없이 사용해도 되는 녹음, arco 35파일 244MB와 41파일 221MB)
#   - Accurate-Salamander 그랜드 피아노(CC-BY 3.0, FLAC 785MB)
#   - Versilian Community Sample Library의 이탈리아 하프시코드, 바로크 리코더 넷, 음비라, 발라폰, 오카리나 둘, 손 타악기, 오르간 둘(CC0, 커밋 고정, WAV 515개 545MB)
# 첼로와 바이올린은 InitialDAW의 SFZ로 연주합니다.
# tools/make-cello-sfz.py와 tools/make-iowa-strings-sfz.py가 샘플 옆에 SFZ를 작성합니다.
# 빌드마다 다시 작성하고 내용이 같으면 그대로 둡니다.
# 플러그인은 --plugins로 내려받습니다.
#   - Dexed 1.0.1(GPL-3.0, DX7 FM 신스, VST3와 AU)
#   - Surge XT 1.3.4(GPL-3.0, 하이브리드 신스). 공장 패치와 웨이브테이블 SurgeXTData는 플러그인 zip과 같은 버전의 소스 tar.gz에서 가져옵니다
# 플러그인은 앱과 링크하지 않고 실행 중에 불러옵니다.
# CMake 3.22 이상이 필요합니다. PATH의 cmake가 낮은 버전이면 ~/Library/Python/*/bin/cmake(pip install --user cmake)를 찾습니다.
set -euo pipefail

REPO="$(cd "$(dirname "$0")" && pwd)"
BUILD="$REPO/build"
JUCE_TAG="8.0.10"
SFIZZ_COMMIT="f5c6e29f23b8057867c08e88f5f6ac6738baa30b"   # 실행 파일을 빌드한 소스를 정확히 가리킬 수 있도록 고정합니다 (THIRD-PARTY.md).
GUITAR_COMMIT="6f4eb1b092acc88f5448cea1a0001bd07b971af8"   # freepats/spanish-classical-guitar v1.0.0
# FreePats 저장소 목록
#
# 항목은 이름, 태그, 그 태그의 커밋입니다.
FREEPATS_REPOS=(
  "muldjordkit 2020-10-18 a8a3f96e3f1a88c84c90b18d0be182488b677672"
  "electric-bass-YR 2019-09-30 8dcb7ea9116f417273ef8c030d15e7b3aa654301"
  "electric-guitar-FSBS-clean 2026-08-07 192cf0d9bf2c4ba6ead8e3524ba3f78818e4fe91"
  "electric-guitar-FSBS-jazz 2026-08-07 9a5430a220725ee26f272f62de1381de8da982ed"
)
SAX_FILE="TenorSaxophone-SFZ+FLAC-20200717.tar.gz"
SAX_SHA256="ce3bac2d54ac964fc4b4d54cd20cc62135c9ccbedcf5954cd7e1046ad2a31066"   # freepats.zenvoid.org의 Reed/TenorSaxophone 릴리스
CELLO_VERSION="1.001"
CELLO_SHA256="f340e2afc161de70b0484cda964f2e17e5b0c1e271fc18ade6a21bd0cc3c5e22"   # sfzinstruments/karoryfer-bigcat.cello 릴리스 zip (132,605,500 바이트)
LAME_VERSION="4.0"
LAME_SHA256="3df5124d5ad3a98312ffd7ba6a9b36230e4f8a3e66d3ce0f425e336c32d216eb"   # SourceForge 릴리스 tar.gz (Homebrew의 값과 비교해 확인)
BRAVURA_VERSION="1.482"
BRAVURA_SHA256="cdf0f893ee1fdb64b7f6713d71ee0dcfc349c0ac01429a8e451b01a9e79f5f3b"       # steinbergmedia/bravura 릴리스의 Bravura.otf (889,228 바이트)
BRAVURA_OFL_SHA256="c24929be7028026a65ee8894da1e3c36d2a4ccce0548d9ba8ba64509f46319ee"   # 같은 릴리스의 OFL.txt
STRETCH_TAG="1.4.0"
STRETCH_COMMIT="a670068d9aeb64913331d5cc29337b19a457a7df"   # Signalsmith-Audio/signalsmith-stretch (2026-09-25)
LINEAR_TAG="0.6.4"
LINEAR_COMMIT="de55e6a50ffcf6f8f43f649692d94691c7025151"    # Signalsmith-Audio/linear, Stretch 1.4.0이 고정한 버전
FLAC_VERSION="1.4.3"
FLAC_SHA256="6c58e69cd22348f441b861092b825e591d0b822e106de6eb0ee4d05d27205b70"     # github.com/xiph/flac 릴리스의 flac-1.4.3.tar.xz
OGG_VERSION="1.3.5"
OGG_SHA256="c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705"      # downloads.xiph.org의 libogg-1.3.5.tar.xz
VORBIS_VERSION="1.3.7"
VORBIS_SHA256="b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b"   # downloads.xiph.org의 libvorbis-1.3.7.tar.xz
DEXED_VERSION="1.0.1"
DEXED_SHA256="4269448bc1312424cafd29aff615d891bc5905ebfc54b42ce70c56b9b10dc401"   # 릴리스의 artifact_md5sum.txt와 비교해 확인한 macOS zip
SURGE_VERSION="1.3.4"
SURGE_SHA256="37d8d809693adc86587b7bc75a2384fc4e905f259aa9b9a21777749d36fbf8aa"        # surge-xt-macos-1.3.4-pluginsonly.zip
SURGE_DATA_SHA256="38545c4bf290dd96acce587924b9aed62662ffbff33cea1fe907339b5ab15810"   # surge 저장소 release_xt_1.3.4의 tar.gz (공장 패치와 웨이브테이블)
RUN_TESTS=1
FETCH_ONLY=0
FETCH_SAMPLES=0
FETCH_PLUGINS=0
FETCH_GUGAK=0
for a in "$@"; do
  case "$a" in
    --no-test) RUN_TESTS=0 ;;
    --fetch) FETCH_ONLY=1 ;;
    --samples) FETCH_SAMPLES=1 ;;
    --plugins) FETCH_PLUGINS=1 ;;
    --gugak) FETCH_GUGAK=1 ;;
    *) echo "알 수 없는 인자: $a" >&2; exit 2 ;;
  esac
done

if [ ! -f "$REPO/external/juce/CMakeLists.txt" ]; then
  echo "[InitialDAW] JUCE ${JUCE_TAG}을 external/juce에 내려받습니다"
  git clone --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git "$REPO/external/juce"
fi
if [ ! -f "$REPO/external/sfizz/CMakeLists.txt" ]; then
  echo "[InitialDAW] sfizz($SFIZZ_COMMIT)를 external/sfizz에 내려받습니다 (하위 모듈 포함)"
  git init -q "$REPO/external/sfizz"
  git -C "$REPO/external/sfizz" remote add origin https://github.com/sfztools/sfizz.git
  git -C "$REPO/external/sfizz" fetch -q --depth 1 origin "$SFIZZ_COMMIT"
  git -C "$REPO/external/sfizz" checkout -q FETCH_HEAD
  git -C "$REPO/external/sfizz" submodule update -q --init --recursive --depth 1
elif [ "$(git -C "$REPO/external/sfizz" rev-parse HEAD 2>/dev/null)" != "$SFIZZ_COMMIT" ]; then
  echo "[InitialDAW] 경고: external/sfizz가 고정한 커밋($SFIZZ_COMMIT)이 아닙니다. 삭제하고 다시 내려받으면 맞춰집니다" >&2
fi
LAME="$REPO/external/lame"
if [ ! -f "$LAME/src/configure" ]; then
  echo "[InitialDAW] LAME ${LAME_VERSION}을 external/lame에 내려받습니다"
  mkdir -p "$LAME"
  tarball="$LAME/lame-$LAME_VERSION.tar.gz"
  if [ ! -f "$tarball" ]; then
    curl -fL --retry 3 -o "$tarball.part" "https://downloads.sourceforge.net/project/lame/lame/$LAME_VERSION/lame-$LAME_VERSION.tar.gz"
    mv "$tarball.part" "$tarball"
  fi
  if ! echo "$LAME_SHA256  $tarball" | shasum -a 256 -c - >/dev/null; then
    echo "[InitialDAW] LAME tar.gz의 SHA-256이 일치하지 않습니다: $tarball (삭제하고 다시 내려받으십시오)" >&2
    exit 1
  fi
  rm -rf "$LAME/src"
  mkdir -p "$LAME/src"
  tar -xzf "$tarball" -C "$LAME/src" --strip-components 1
fi
BRAVURA="$REPO/external/bravura"
mkdir -p "$BRAVURA"
for f in Bravura.otf OFL.txt; do
  if [ ! -f "$BRAVURA/$f" ]; then
    echo "[InitialDAW] 악보 글꼴 Bravura ${BRAVURA_VERSION}의 ${f}를 external/bravura에 내려받습니다"
    curl -fL --retry 3 -o "$BRAVURA/$f.part" "https://github.com/steinbergmedia/bravura/releases/download/bravura-$BRAVURA_VERSION/$f"
    mv "$BRAVURA/$f.part" "$BRAVURA/$f"
  fi
done
if ! printf '%s  %s\n%s  %s\n' "$BRAVURA_SHA256" "$BRAVURA/Bravura.otf" "$BRAVURA_OFL_SHA256" "$BRAVURA/OFL.txt" | shasum -a 256 -c - >/dev/null; then
  echo "[InitialDAW] Bravura 파일의 SHA-256이 일치하지 않습니다: $BRAVURA (삭제하고 다시 내려받으십시오)" >&2
  exit 1
fi
# tar.xz를 내려받아 확인하고 <폴더>/src에 압축을 풉니다.
#
# 사용법은 fetch_tarball <폴더> <URL> <SHA-256>입니다.
fetch_tarball() {
  local dir="$1" url="$2" sum="$3"
  local tarball="$dir/$(basename "$url")"
  if [ ! -f "$dir/src/.unpacked-$sum" ]; then
    echo "[InitialDAW] $(basename "$url")을 ${dir}에 내려받습니다"
    mkdir -p "$dir"
    if [ ! -f "$tarball" ]; then
      curl -fL --retry 3 -o "$tarball.part" "$url"
      mv "$tarball.part" "$tarball"
    fi
    if ! echo "$sum  $tarball" | shasum -a 256 -c - >/dev/null; then
      echo "[InitialDAW] $(basename "$url")의 SHA-256이 일치하지 않습니다: $tarball (삭제하고 다시 내려받으십시오)" >&2
      exit 1
    fi
    rm -rf "$dir/src"
    mkdir -p "$dir/src"
    tar -xJf "$tarball" -C "$dir/src" --strip-components 1
    touch "$dir/src/.unpacked-$sum"
  fi
}
fetch_tarball "$REPO/external/flac" "https://github.com/xiph/flac/releases/download/$FLAC_VERSION/flac-$FLAC_VERSION.tar.xz" "$FLAC_SHA256"
fetch_tarball "$REPO/external/libogg" "https://downloads.xiph.org/releases/ogg/libogg-$OGG_VERSION.tar.xz" "$OGG_SHA256"
fetch_tarball "$REPO/external/libvorbis" "https://downloads.xiph.org/releases/vorbis/libvorbis-$VORBIS_VERSION.tar.xz" "$VORBIS_SHA256"
# 태그로 저장소를 내려받고 고정한 커밋인지 확인합니다.
#
# 사용법은 fetch_tag <폴더> <URL> <태그> <커밋>입니다.
fetch_tag() {
  local dir="$1" url="$2" tag="$3" commit="$4"
  if [ ! -d "$dir/.git" ]; then
    echo "[InitialDAW] $url($tag)을 ${dir}에 내려받습니다"
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" "$url" "$dir"
  fi
  if [ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]; then
    echo "[InitialDAW] ${dir}가 고정한 커밋($commit)이 아닙니다 (삭제하고 다시 내려받으십시오)" >&2
    exit 1
  fi
}
fetch_tag "$REPO/external/signalsmith-stretch" https://github.com/Signalsmith-Audio/signalsmith-stretch.git "$STRETCH_TAG" "$STRETCH_COMMIT"
fetch_tag "$REPO/external/signalsmith-linear" https://github.com/Signalsmith-Audio/linear.git "$LINEAR_TAG" "$LINEAR_COMMIT"
# 샘플 저장소에서 필요한 폴더만 내려받습니다.
#
# 이미 내려받았으면 폴더 목록만 맞춥니다. 목록이 늘면 새 폴더가 들어옵니다.
# 사용법은 fetch_sparse <폴더> <URL> <브랜치> <경로...>입니다.
fetch_sparse() {
  local dir="$1" url="$2" branch="$3"
  shift 3
  if [ ! -d "$dir/.git" ]; then
    git clone --filter=blob:none --no-checkout --depth 1 --branch "$branch" "$url" "$dir"
    git -C "$dir" sparse-checkout init --no-cone
    git -C "$dir" sparse-checkout set --no-cone "$@"
    git -C "$dir" checkout -q "$branch"
  else
    git -C "$dir" sparse-checkout set --no-cone "$@"
  fi
}
# Karoryfer x bigcat 첼로(CC0) 릴리스 zip을 내려받아 체크섬을 확인하고 external/karoryfer에 압축을 풉니다.
#
# 같은 버전이 이미 풀려 있으면 내려받지 않습니다.
fetch_karoryfer_cello() {
  local dir="$REPO/external/karoryfer" zip="Karoryfer_Bigcat_cello.v$CELLO_VERSION.zip"
  [ "$(cat "$dir/Karoryfer_Bigcat_cello/.initialdaw-version" 2>/dev/null)" = "$CELLO_VERSION" ] && return 0
  mkdir -p "$dir"
  if [ ! -f "$dir/$zip" ]; then
    curl -fL --retry 3 -o "$dir/$zip.part" "https://github.com/sfzinstruments/karoryfer-bigcat.cello/releases/download/v$CELLO_VERSION/$zip"
    mv "$dir/$zip.part" "$dir/$zip"
  fi
  if ! echo "$CELLO_SHA256  $dir/$zip" | shasum -a 256 -c - >/dev/null; then
    echo "[InitialDAW] ${zip}의 SHA-256이 일치하지 않습니다" >&2
    rm -f "$dir/$zip"
    exit 1
  fi
  rm -rf "$dir/Karoryfer_Bigcat_cello"
  unzip -q "$dir/$zip" -d "$dir"
  echo "$CELLO_VERSION" > "$dir/Karoryfer_Bigcat_cello/.initialdaw-version"
}
if [ "$FETCH_SAMPLES" = 1 ]; then
  echo "[InitialDAW] VSCO 2 CE(SFZ 브랜치)의 현악, 피아노, 타악기, 목관을 external/vsco2-ce에 내려받습니다"
  fetch_sparse "$REPO/external/vsco2-ce" https://github.com/sgossner/VSCO-2-CE.git SFZ \
    '/*.sfz' '/LICENSE' '/README.md' '/Strings/' '/Keys/Upright Piano/' '/Keys/Upright Nr1/' '/Percussion/' \
    '/Woodwinds/Flute/' '/Woodwinds/Oboe/' '/Woodwinds/Clarinet/'
  echo "[InitialDAW] Sonatina Symphonic Orchestra의 현악, 합창, 호른, 트롬본, 오보에, 플루트, 잉글리시 호른, 클라리넷, 첼레스타, 비브라폰, 그랜드 피아노를 external/sso에 내려받습니다"
  SSO='/Sonatina Symphonic Orchestra'
  fetch_sparse "$REPO/external/sso" https://github.com/peastman/sso.git master \
    '/LICENSE' '/README.md' "$SSO/Chorus - Performance/" "$SSO/Brass - Performance/" "$SSO/Woodwinds - Performance/" \
    "$SSO/Percussion/Celeste.sfz" "$SSO/Samples/Chorus/" "$SSO/Samples-looped/Chorus/" "$SSO/Samples/Horn/" \
    "$SSO/Samples-looped/Horn/" "$SSO/Samples/Horns/" "$SSO/Samples-looped/Horns/" "$SSO/Samples/Trombones/" \
    "$SSO/Samples-looped/Trombones/" "$SSO/Samples/Oboe/" \
    "$SSO/Samples-looped/Oboe/" "$SSO/Samples/Flute/" "$SSO/Samples-looped/Flute/" "$SSO/Samples/Cor Anglais/" "$SSO/Samples-looped/Cor Anglais/" "$SSO/Samples/Clarinet/" \
    "$SSO/Samples-looped/Clarinet/" "$SSO/Samples/Celeste/" "$SSO/Strings - Performance/" \
    "$SSO/Samples/1st Violins/" "$SSO/Samples-looped/1st Violins/" "$SSO/Samples/2nd Violins/" "$SSO/Samples-looped/2nd Violins/" \
    "$SSO/Samples/Violas/" "$SSO/Samples-looped/Violas/" "$SSO/Samples/Celli/" "$SSO/Samples-looped/Celli/" \
    "$SSO/Samples/Basses/" "$SSO/Samples-looped/Basses/" "$SSO/Samples/Cello/" "$SSO/Samples-looped/Cello/" \
    "$SSO/Samples/Violin/" "$SSO/Samples-looped/Violin/" "$SSO/Percussion/Vibraphone.sfz" "$SSO/Samples/Vibraphone/" \
    "$SSO/Grand Piano/" "$SSO/Samples/Grand Piano/"
  echo "[InitialDAW] FreePats 스페인 클래식 기타를 external/freepats/spanish-classical-guitar에 내려받습니다"
  GUITAR="$REPO/external/freepats/spanish-classical-guitar"
  if [ ! -d "$GUITAR/.git" ]; then
    mkdir -p "$REPO/external/freepats"
    git -c advice.detachedHead=false clone -q --depth 1 --branch v1.0.0 https://github.com/freepats/spanish-classical-guitar.git "$GUITAR"
  fi
  if [ "$(git -C "$GUITAR" rev-parse HEAD)" != "$GUITAR_COMMIT" ]; then
    echo "[InitialDAW] 경고: external/freepats/spanish-classical-guitar가 고정한 커밋($GUITAR_COMMIT)이 아닙니다" >&2
  fi
  echo "[InitialDAW] FreePats 드럼 세트, 일렉트릭 베이스, 일렉트릭 기타 둘, 테너 색소폰을 external/freepats에 내려받습니다"
  for spec in "${FREEPATS_REPOS[@]}"; do
    read -r name tag commit <<< "$spec"
    dir="$REPO/external/freepats/$name"
    if [ ! -d "$dir/.git" ]; then
      git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" "https://github.com/freepats/$name.git" "$dir"
    fi
    if [ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]; then
      echo "[InitialDAW] 경고: external/freepats/${name}이 고정한 커밋($commit)이 아닙니다" >&2
    fi
  done
  SAX="$REPO/external/freepats/tenor-saxophone"
  if [ ! -f "$SAX/TenorSaxophone-SFZ+FLAC-20200717/TenorSaxophone-20200717.sfz" ]; then
    mkdir -p "$SAX"
    curl -fL --retry 3 -o "$SAX/$SAX_FILE.part" "https://freepats.zenvoid.org/Reed/TenorSaxophone/$SAX_FILE"
    mv "$SAX/$SAX_FILE.part" "$SAX/$SAX_FILE"
    if ! echo "$SAX_SHA256  $SAX/$SAX_FILE" | shasum -a 256 -c - >/dev/null; then
      echo "[InitialDAW] ${SAX_FILE}의 SHA-256이 일치하지 않습니다" >&2
      rm -f "$SAX/$SAX_FILE"
      exit 1
    fi
    tar -xzf "$SAX/$SAX_FILE" -C "$SAX"
  fi
  echo "[InitialDAW] Karoryfer x bigcat 첼로를 external/karoryfer에 내려받습니다"
  fetch_karoryfer_cello
  echo "[InitialDAW] University of Iowa 독주 바이올린과 첼로를 external/iowa에 내려받습니다 (파일마다 SHA-256 고정, 465MB)"
  mkdir -p "$REPO/external/iowa"
  echo "[InitialDAW] Accurate-Salamander 그랜드 피아노를 external/salamander에 내려받습니다 (SHA-256 고정, 785MB)"
  python3 -I "$REPO/tools/make-salamander-sfz.py" "$REPO/external/salamander"
  echo "[InitialDAW] Versilian Community Sample Library의 하프시코드, 리코더, 음비라, 발라폰, 오카리나, 손 타악기, 오르간을 external/vcsl에 내려받습니다 (커밋과 파일마다 해시 고정, 545MB)"
  mkdir -p "$REPO/external/vcsl"
fi
# 국악기 녹음은 --gugak으로만 내려받습니다.
# 국립국악원 사이트가 내려받을 때마다 요구하는 사용 목적 양식은 내려받는 사람이 지정합니다.
GUGAK_FORM=()
if [ "$FETCH_GUGAK" = 1 ]; then
  echo "[InitialDAW] 국악기(가야금, 해금, 대금, 장구, 아쟁, 징) 녹음을 external/gugak에 내려받습니다 (파일마다 SHA-256 고정, 약 490MB)"
  echo "[InitialDAW] 국립국악원 「국악기 디지털 음원」(공공누리 제1유형)은 내려받을 때마다 사용 목적 양식을 요구합니다. 입력한 값을 파일마다 그대로 전송합니다."
  if [ -z "${GUGAK_USE_TYPE:-}" ] && [ -t 0 ]; then read -r -p "  상업용도 구분 (상업용 / 비상업용): " GUGAK_USE_TYPE; fi
  if [ -z "${GUGAK_USE_PURPOSE:-}" ] && [ -t 0 ]; then read -r -p "  사용용도 (예: 음악 제작): " GUGAK_USE_PURPOSE; fi
  if [ -z "${GUGAK_AFFILIATION:-}" ] && [ -t 0 ]; then read -r -p "  소속 (예: 개인, 회사 이름): " GUGAK_AFFILIATION; fi
  if [ -z "${GUGAK_USE_TYPE:-}" ] || [ -z "${GUGAK_USE_PURPOSE:-}" ] || [ -z "${GUGAK_AFFILIATION:-}" ]; then
    echo "[InitialDAW] 사용 목적 세 값(GUGAK_USE_TYPE, GUGAK_USE_PURPOSE, GUGAK_AFFILIATION)이 없어 국악기 녹음을 내려받지 않습니다" >&2
    exit 2
  fi
  GUGAK_FORM=(--use-type "$GUGAK_USE_TYPE" --use-purpose "$GUGAK_USE_PURPOSE" --affiliation "$GUGAK_AFFILIATION")
  mkdir -p "$REPO/external/gugak"
fi
# 내려받은 첼로 샘플 옆에 InitialDAW의 SFZ를 작성합니다. 루프 지점, 조율, 크기 보정은 tools/make-cello-sfz.py의 표를 사용합니다.
if [ -d "$REPO/external/karoryfer/Karoryfer_Bigcat_cello/Samples/sus" ]; then
  python3 -I "$REPO/tools/make-cello-sfz.py" "$REPO/external/karoryfer/Karoryfer_Bigcat_cello"
fi
# Accurate-Salamander 옆에 InitialDAW의 SFZ를 작성합니다. 기본값은 놓는 소리와 페달 공명을 켠 값입니다.
if [ -f "$REPO/external/salamander/sfz_live/Accurate-SalamanderGrandPiano_flat.Recommended.sfz" ]; then
  python3 -I "$REPO/tools/make-salamander-sfz.py" "$REPO/external/salamander"
fi
# VCSL의 녹음 옆에 InitialDAW의 SFZ를 작성합니다. 없는 녹음은 내려받습니다. 건반, 조율, 크기는 tools/vcsl-notes.json의 표를 사용합니다.
if [ -d "$REPO/external/vcsl" ]; then
  python3 -I "$REPO/tools/make-vcsl-sfz.py" "$REPO/external/vcsl"
fi
# Iowa 바이올린과 첼로 녹음 옆에 InitialDAW의 SFZ를 작성합니다. 없는 녹음은 내려받아 WAV로 변환합니다. 음의 위치, 조율, 크기, 루프는 tools/make-iowa-strings-sfz.py의 표를 사용합니다.
if [ -d "$REPO/external/iowa" ]; then
  python3 -I "$REPO/tools/make-iowa-strings-sfz.py" "$REPO/external/iowa"
fi
# 국악기 녹음 옆에 InitialDAW의 SFZ를 작성합니다. 없는 녹음은 내려받습니다. 뜯음과 음의 위치, 조율, 크기는 tools/make-gugak-sfz.py의 표를 사용합니다.
if [ -d "$REPO/external/gugak" ]; then
  rc=0
  python3 -I "$REPO/tools/make-gugak-sfz.py" "$REPO/external/gugak" ${GUGAK_FORM[@]+"${GUGAK_FORM[@]}"} || rc=$?
  if [ "$rc" = 3 ]; then
    echo "[InitialDAW] 국악기 SFZ를 작성하지 않고 빌드를 계속합니다 (국악기는 대체 악기로 연주합니다)" >&2
  elif [ "$rc" != 0 ]; then
    exit "$rc"
  fi
fi
# 릴리스 zip을 내려받아 체크섬을 확인하고 압축을 풉니다.
#
# 이미 풀려 있으면 내려받지 않습니다.
fetch_dexed() {
  local dir="$REPO/external/plugins/dexed" zip="$REPO/external/plugins/Dexed-$DEXED_VERSION-macOS.zip"
  [ -d "$dir/Dexed.vst3" ] && return 0
  mkdir -p "$REPO/external/plugins"
  if [ ! -f "$zip" ]; then
    curl -fL --retry 3 -o "$zip.part" "https://github.com/asb2m10/dexed/releases/download/v$DEXED_VERSION/Dexed-$DEXED_VERSION-macOS.zip"
    mv "$zip.part" "$zip"
  fi
  if ! echo "$DEXED_SHA256  $zip" | shasum -a 256 -c - >/dev/null; then
    echo "[InitialDAW] Dexed zip의 SHA-256이 일치하지 않습니다: $zip (삭제하고 다시 내려받으십시오)" >&2
    exit 1
  fi
  rm -rf "$dir"
  unzip -q "$zip" -d "$dir"
}
# Surge XT 플러그인 zip과 공장 데이터를 내려받아 체크섬을 확인하고 external/plugins/surge-xt에 압축을 풉니다.
#
# 공장 데이터는 소스 tar.gz의 resources/data입니다.
# 플러그인은 레지스트리의 environment가 지정하는 SURGE_DATA_HOME으로 데이터를 찾습니다.
fetch_surge() {
  local dir="$REPO/external/plugins/surge-xt" zip="$REPO/external/plugins/surge-xt-macos-$SURGE_VERSION-pluginsonly.zip"
  local tgz="$REPO/external/plugins/surge-release_xt_$SURGE_VERSION.tar.gz"
  [ -d "$dir/Surge XT.vst3" ] && [ -f "$dir/SurgeXTData/configuration.xml" ] && return 0
  mkdir -p "$REPO/external/plugins"
  [ -f "$zip" ] || { curl -fL --retry 3 -o "$zip.part" "https://github.com/surge-synthesizer/releases-xt/releases/download/$SURGE_VERSION/surge-xt-macos-$SURGE_VERSION-pluginsonly.zip" && mv "$zip.part" "$zip"; }
  [ -f "$tgz" ] || { curl -fL --retry 3 -o "$tgz.part" "https://github.com/surge-synthesizer/surge/archive/refs/tags/release_xt_$SURGE_VERSION.tar.gz" && mv "$tgz.part" "$tgz"; }
  if ! echo "$SURGE_SHA256  $zip" | shasum -a 256 -c - >/dev/null || ! echo "$SURGE_DATA_SHA256  $tgz" | shasum -a 256 -c - >/dev/null; then
    echo "[InitialDAW] Surge XT의 SHA-256이 일치하지 않습니다: $zip 또는 $tgz (삭제하고 다시 내려받으십시오)" >&2
    exit 1
  fi
  rm -rf "$dir" && mkdir -p "$dir/tmp"
  unzip -q "$zip" -d "$dir"
  tar -xzf "$tgz" -C "$dir/tmp" "surge-release_xt_$SURGE_VERSION/resources/data" "surge-release_xt_$SURGE_VERSION/LICENSE"
  mv "$dir/tmp/surge-release_xt_$SURGE_VERSION/resources/data" "$dir/SurgeXTData"
  mv "$dir/tmp/surge-release_xt_$SURGE_VERSION/LICENSE" "$dir/LICENSE"
  rm -rf "$dir/tmp"
}
if [ "$FETCH_PLUGINS" = 1 ]; then
  if [ "$(uname)" = "Darwin" ]; then
    echo "[InitialDAW] Dexed ${DEXED_VERSION}을 external/plugins/dexed에 내려받습니다"
    fetch_dexed
    echo "[InitialDAW] Surge XT ${SURGE_VERSION}을 external/plugins/surge-xt에 내려받습니다 (플러그인 187MB, 공장 데이터를 담은 소스 279MB)"
    fetch_surge
  else
    echo "[InitialDAW] --plugins는 현재 macOS에서만 내려받습니다" >&2
  fi
fi
[ "$FETCH_ONLY" = 1 ] && exit 0

# LAME은 인코더 라이브러리만 정적으로 빌드하고 실행 파일과 디코더는 제외합니다.
# CMake가 install/lib/libmp3lame.a를 찾으면 링크합니다.
if [ ! -f "$LAME/install/lib/libmp3lame.a" ]; then
  echo "[InitialDAW] LAME ${LAME_VERSION}을 빌드합니다"
  lame_cflags="-O2"
  [ "$(uname)" = "Darwin" ] && lame_cflags="$lame_cflags -mmacosx-version-min=11.0"
  (cd "$LAME/src" && CFLAGS="$lame_cflags" ./configure -q --prefix="$LAME/install" --disable-shared --enable-static \
     --disable-frontend --disable-decoder --disable-dependency-tracking >/dev/null \
   && make -s -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)" >/dev/null && make -s install >/dev/null)
fi

version_ok() {
  local v; v="$("$1" --version 2>/dev/null | head -1 | awk '{print $3}')"
  python3 -c "import sys; v=tuple(int(x) for x in '$v'.split('.')[:2]); sys.exit(0 if v >= (3,22) else 1)" 2>/dev/null
}
CMAKE=""
for c in cmake "$HOME"/Library/Python/*/bin/cmake /opt/homebrew/bin/cmake /usr/local/bin/cmake; do
  if command -v "$c" >/dev/null 2>&1 && version_ok "$c"; then CMAKE="$c"; break; fi
done
if [ -z "$CMAKE" ]; then
  echo "CMake 3.22 이상이 필요합니다 (python3 -m pip install --user 'cmake<4' 또는 brew upgrade cmake)" >&2
  exit 2
fi

"$CMAKE" -S "$REPO" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >/dev/null
"$CMAKE" --build "$BUILD" -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)"
echo "[InitialDAW] 엔진: $BUILD/engine/music-render"
[ -d "$BUILD/app/InitialDAW_artefacts/Release/InitialDAW.app" ] && echo "[InitialDAW] 앱: $BUILD/app/InitialDAW_artefacts/Release/InitialDAW.app"

if [ "$RUN_TESTS" = 1 ]; then
  CTEST="$(dirname "$CMAKE")/ctest"
  [ -x "$CTEST" ] || CTEST=ctest
  (cd "$BUILD" && "$CTEST" --output-on-failure)
fi
