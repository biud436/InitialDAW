#!/usr/bin/env python3
"""
Versilian Community Sample Library(VCSL)의 녹음으로 InitialDAW의 SFZ를 작성합니다.

레지스트리의 이름은 harpsichord, recorder-soprano, recorder-alto, recorder-tenor, recorder-bass, mbira, balafon, ocarina, ocarina-small, hand-percussion,
pipe-organ, pipe-organ-pedal, renaissance-organ입니다.

내려받는 곳은 https://github.com/sgossner/VCSL이고 라이선스는 Versilian Studios의 CC0 1.0입니다.
커밋 하나로 고정합니다 (tools/vcsl-manifest.json의 commit).
파일마다 git의 blob 해시(SHA-1)와 크기를 비교합니다.
내려받는 파일은 아래 악기의 WAV 515개(545MB)입니다.
  - 이탈리아 하프시코드 (스톱 하나, 단3도마다 녹음, 놓는 소리)
  - 소프라노, 알토, 테너, 베이스 리코더 (지속음, 비브라토 지속음, 스타카토)
  - 음비라 (짐바브웨의 냐마로파 조율)
  - 발라폰 (말렛 셋, 벨로시티 세 층)
  - 오카리나 둘
  - 손 타악기 (콩가 셋, 프레임 드럼 둘, 통나무 북, 셰이커 둘, 아고고, 클라베스, 카바사)
  - 파이프 오르간 (손건반과 페달, 큰 소리와 여린 소리)
  - 르네상스 오르간

이 도구가 처리하는 일은 아래와 같습니다.
  - 없는 파일을 `external/vcsl/` 아래에 저장소와 같은 경로로 내려받습니다.
  - tools/vcsl-notes.json의 표로 SFZ `external/vcsl/InitialDAW/<악기>.sfz`를 작성합니다. 내용이 같으면 파일을 변경하지 않습니다.
    표는 --measure가 측정한 값이고 녹음마다 울리는 건반, 조율의 어긋남(센트), 크기가 들어 있습니다.

SFZ가 처리하는 일은 아래와 같습니다.
  - 건반마다 가장 가까운 녹음을 조옮김해 사용합니다 (이웃 녹음의 가운데에서 나눕니다).
    음높이는 녹음마다 tune으로 맞추고 크기는 녹음마다 같은 값으로 맞춥니다.
  - 하프시코드: 셈여림이 없는 건반 악기라서 벨로시티가 크기를 6 dB만 변경합니다. 건반을 놓으면 놓는 소리(댐퍼)가 납니다.
    건반 범위는 녹음의 가장 낮은 음에서 가장 높은 음의 두 반음 위까지입니다.
  - 리코더: 벨로시티가 크기를 변경합니다 (12 dB). 아티큘레이션은 sustain(곧은 소리), vibrato(소프라노에는 없음), staccato입니다.
    건반 범위는 녹음의 범위에서 두 반음 밖까지입니다.
  - 음비라, 발라폰: 음표 길이와 관계없이 녹음의 끝까지 울립니다.
    같은 음의 녹음이 둘이면 하나만 사용하므로 칠 때마다 같은 소리입니다.
    배음이 고르지 않아 음높이는 파일 이름의 음 근처에서 가장 센 스펙트럼 피크로 측정합니다. 울리는 음은 파일 이름의 음보다 한 옥타브 위입니다.
    녹음은 악기의 전통 조율이고 그 조율을 평균율 건반에 맞춥니다.
    발라폰은 벨로시티가 녹음 층(vl1~vl3)을 선택하고 건반마다 가장 센 층의 크기를 맞춥니다. 층 사이의 차이는 녹음 그대로 둡니다.
  - 오르간: 벨로시티가 크기를 거의 변경하지 않습니다 (3 dB).
    여러 파이프가 옥타브로 겹쳐 울리므로 음높이는 파일 이름의 음 근처에서 측정합니다.
    측정하는 음은 손건반이 한 옥타브 위이고 큰 페달은 이름 그대로입니다.
    녹음은 6~12초 뒤 끝납니다 (루프 없음).
  - 손 타악기(hand-percussion): 소리마다 건반 하나를 둡니다 (KIT의 표).
    가장 센 녹음의 피크를 -6 dBFS에 맞추고 층 사이의 차이는 녹음 그대로 둡니다.

사용법:
  tools/make-vcsl-sfz.py external/vcsl             # build.sh --samples가 호출합니다
  tools/make-vcsl-sfz.py external/vcsl --measure   # tools/vcsl-notes.json을 다시 측정합니다 (numpy)
"""
import argparse
import hashlib
import json
import math
import os
import re
import struct
import sys
import subprocess
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
MANIFEST = os.path.join(HERE, "vcsl-manifest.json")
NOTES = os.path.join(HERE, "vcsl-notes.json")
RAW = "https://raw.githubusercontent.com/sgossner/VCSL/{commit}/{path}"
# 녹음마다 맞추는 크기(머리 0.05~0.45초 RMS)
#
# sfizz가 11.51 dB 줄이는 크기는 volume으로 되돌립니다.
TARGET_DB = -20.0
SFIZZ_DB = 11.51

# 악기 목록
#
# 항목은 (SFZ 이름, 저장소의 폴더, {아티큘레이션: 하위 폴더}, 놓는 소리의 하위 폴더, 벨로시티의 크기 폭 (%), 놓는 시간 (초))입니다.
INSTRUMENTS = [
    ("harpsichord", "Chordophones/Zithers/Harpsichord, Italian", {"sustain": "Sustains/stop1"}, "Releases/stop1", 25, 0.25),
    ("recorder-soprano", "Aerophones/Edge-blown Aerophones/Baroque Soprano Recorder", {"sustain": "Sustain", "staccato": "Staccato"}, None, 55, 0.12),
    ("recorder-alto", "Aerophones/Edge-blown Aerophones/Baroque Alto Recorder", {"sustain": "Sustain", "vibrato": "SusVib", "staccato": "Staccato"}, None, 55, 0.12),
    ("recorder-tenor", "Aerophones/Edge-blown Aerophones/Baroque Tenor Recorder", {"sustain": "Sustain", "vibrato": "SusVib", "staccato": "Staccato"}, None, 55, 0.12),
    ("recorder-bass", "Aerophones/Edge-blown Aerophones/Baroque Bass Recorder", {"sustain": "Sustain", "vibrato": "SusVib", "staccato": "Staccato"}, None, 55, 0.12),
    ("mbira", "Idiophones/Plucked Idiophones/Mbira dzaVadzimu Nyamaropa, Zimbabwe, Low B", {"sustain": ""}, None, 60, 0.5),
    ("balafon", "Idiophones/Struck Idiophones/Balafon", {"sustain": "Traditional Mallet", "hard": "Hard Mallet", "soft": "Soft Mallet"}, None, 45, 0.5),
    ("ocarina", "Aerophones/Edge-blown Aerophones/Ocarina, Typical", {"sustain": "Sustains/Sus", "vibrato": "Sustains/SusVib"}, None, 55, 0.12),
    ("pipe-organ", "Aerophones/Edge-blown Aerophones/Pipe Organ", {"sustain": "Loud", "quiet": "Quiet"}, None, 15, 0.3),
    ("pipe-organ-pedal", "Aerophones/Edge-blown Aerophones/Pipe Organ", {"sustain": "Loud Pedal", "quiet": "Quiet Pedal"}, None, 15, 0.3),
    ("renaissance-organ", "Aerophones/Edge-blown Aerophones/Renaissance Organ", {"sustain": "Full"}, None, 15, 0.3),
    ("ocarina-small", "Aerophones/Edge-blown Aerophones/Ocarina, Small", {"sustain": "Sustain", "staccato": "Staccato"}, None, 55, 0.12),
]
# 음표 길이와 관계없이 끝까지 울리는 악기
RING = {"mbira", "balafon"}
# 음높이를 파일 이름의 음 근처에서 측정하는 악기
#
# 배음이 고르지 않거나 여러 파이프가 겹쳐 울리는 악기입니다.
LABELLED = RING | {"pipe-organ", "pipe-organ-pedal", "renaissance-organ"}
# 파일 이름의 음에서 울리는 음까지의 반음
#
# 기본은 12이고 큰 페달은 16 피트라서 이름 그대로입니다.
LABEL_SHIFT = {("pipe-organ-pedal", "sustain"): 0}

# 손 타악기 키트
#
# 건반마다 (저장소의 폴더, 파일 이름의 머리)를 둡니다.
# 벨로시티 층은 이름의 _vN, 라운드 로빈은 _rrN입니다.
KIT_NAME = "hand-percussion"
KIT = {
    36: ("Membranophones/Struck Membranophones/Conga", "Tumba_HitN_"), 37: ("Membranophones/Struck Membranophones/Conga", "Tumba_HitFM_"),
    38: ("Membranophones/Struck Membranophones/Conga", "Conga_HitN_"), 39: ("Membranophones/Struck Membranophones/Conga", "Conga_HitFM_"),
    40: ("Membranophones/Struck Membranophones/Conga", "Quinto_HitN_"), 41: ("Membranophones/Struck Membranophones/Conga", "Quinto_HitFM1_"),
    43: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumL_Hit_"), 44: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumL_HitMuted_"),
    45: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumL_Hand_"),
    47: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumS_Hit_"), 48: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumS_HitMuted_"),
    49: ("Membranophones/Struck Membranophones/Frame Drum", "HDrumS_Hand_"),
    50: ("Idiophones/Struck Idiophones/Slit Drum", "LogDrumLo_"), 52: ("Idiophones/Struck Idiophones/Slit Drum", "LogDrumHi_"),
    54: ("Idiophones/Struck Idiophones/Shaker, Large", "LShaker_Hit_"), 55: ("Idiophones/Struck Idiophones/Shaker, Large", "LShaker_Shake1D_"),
    56: ("Idiophones/Struck Idiophones/Shaker, Large", "LShaker_Shake1U_"),
    57: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerDouble_Down_"), 58: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerDouble_Up_"),
    59: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerHighFaster_Down_"), 60: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerHighFaster_Up_"),
    61: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerLowFaster_Down_"), 62: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_ShakerLowFaster_Up_"),
    63: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_Shaker_Roll_Fast_"), 64: ("Idiophones/Struck Idiophones/Shaker, Small", "Mid_Shaker_Slap_"),
    65: ("Idiophones/Struck Idiophones/Agogo Bells", "Agogo_Low_"), 66: ("Idiophones/Struck Idiophones/Agogo Bells", "Agogo_High_"),
    67: ("Idiophones/Struck Idiophones/Claves", "Claves1_Hit_"), 68: ("Idiophones/Struck Idiophones/Claves", "Claves2_Hit_"),
    69: ("Idiophones/Struck Idiophones/Cabasa", "Cabasa1_Hit_"), 70: ("Idiophones/Struck Idiophones/Cabasa", "Cabasa1_Rub_"),
}
KIT_PEAK_DB = -6.0


def layer_of(path):
    """
    파일 이름의 벨로시티 층(_vlN, _vN)을 반환합니다.

    벨로시티 층이 없으면 0을 반환합니다.
    """
    m = re.search(r"_vl?(\d)(?:_|\.)", os.path.basename(path))
    return int(m.group(1)) if m else 0


def blob_sha(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def fetch(root, manifest):
    got = 0
    for f in manifest["files"]:
        dest = os.path.join(root, f["path"])
        if os.path.exists(dest) and os.path.getsize(dest) == f["size"]:
            continue
        url = RAW.format(commit=manifest["commit"], path=urllib.parse.quote(f["path"]))
        data = subprocess.run(["curl", "-fsSL", "--retry", "3", url], check=True, capture_output=True).stdout
        if blob_sha(data) != f["blob"]:
            raise SystemExit(f"해시가 다릅니다: {f['path']}")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest + ".part", "wb") as out:
            out.write(data)
        os.replace(dest + ".part", dest)
        got += 1
    return got


def read_wav(path):
    """
    WAV를 읽어 (샘플레이트, 채널마다의 float 목록을 담은 numpy 배열)을 반환합니다.

    PCM 16, 24, 32 비트와 float 32를 읽습니다.
    """
    import numpy as np
    data = open(path, "rb").read()
    pos, fmt, body = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], struct.unpack("<I", data[pos + 4:pos + 8])[0]
        if cid == b"fmt ":
            fmt = struct.unpack("<HHIIHH", data[pos + 8:pos + 24])
        elif cid == b"data":
            body = data[pos + 8:pos + 8 + size]
        pos += 8 + size + (size & 1)
    tag, ch, sr, _, _, bits = fmt
    if bits == 16:
        x = np.frombuffer(body[:len(body) // 2 * 2], dtype="<i2") / 32768.0
    elif bits == 24:
        a = np.frombuffer(body[:len(body) // 3 * 3], dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((a[:, 0] | (a[:, 1] << 8) | (a[:, 2] << 16)) - ((a[:, 2] & 0x80) << 17)) / 8388608.0
    elif bits == 32 and tag == 3:
        x = np.frombuffer(body[:len(body) // 4 * 4], dtype="<f4").astype(float)
    else:
        x = np.frombuffer(body[:len(body) // 4 * 4], dtype="<i4") / 2147483648.0
    return sr, x[:len(x) // ch * ch].reshape(-1, ch)


def measure_file(path):
    """
    녹음 하나를 측정합니다.

    울리는 음높이(MIDI, 소수), 머리의 크기(dB), 소리가 시작하는 시점(초)을 반환합니다.
    """
    import numpy as np
    sr, x = read_wav(path)
    mono = x.mean(axis=1)
    env = np.abs(mono)
    peak = float(env.max()) or 1e-9
    start = int(np.argmax(env > peak * 0.1))
    seg = x[start + int(0.05 * sr):start + int(0.45 * sr)]
    level = 10 * math.log10(float((seg ** 2).mean()) + 1e-12)
    win = mono[start + int(0.08 * sr):start + int(0.08 * sr) + int(0.25 * sr)]
    if len(win) < int(0.1 * sr):
        win = mono[start:start + int(0.12 * sr)]
    win = win - win.mean()
    n = len(win)
    spec = np.fft.rfft(win, 2 * n)
    acf = np.fft.irfft(spec * np.conj(spec))[:n]
    energy = np.cumsum(win ** 2)
    lags = np.arange(1, n // 2)
    diff = energy[n - 1 - lags] + (energy[-1] - energy[lags - 1]) - 2 * acf[lags]          # YIN의 차이 함수입니다.
    cmnd = diff * lags / np.maximum(1e-12, np.cumsum(diff))
    lo, hi = int(sr / 2800), int(sr / 38)
    cand = [k for k in range(lo, min(hi, len(cmnd) - 1)) if cmnd[k] < 0.15 and cmnd[k] <= cmnd[k - 1] and cmnd[k] <= cmnd[k + 1]]
    k = cand[0] if cand else lo + int(np.argmin(cmnd[lo:hi]))
    a, b0, c = cmnd[k - 1], cmnd[k], cmnd[k + 1]
    lag = lags[k] + (0.5 * (a - c) / (a - 2 * b0 + c) if abs(a - 2 * b0 + c) > 1e-12 else 0.0)
    return 69 + 12 * math.log2(sr / lag / 440.0), level, start / sr


def measure_labelled(path, shift=12):
    """
    파일 이름의 음에서 shift 반음 위 근처의 가장 센 피크를 찾습니다.

    찾는 범위는 ±150센트입니다.
    (건반, 센트)를 반환합니다.
    """
    import numpy as np
    m = re.search(r"_([A-G]#?)(-?\d)[_.]", os.path.basename(path))
    nominal = "C C# D D# E F F# G G# A A# B".split().index(m.group(1)) + 12 * (int(m.group(2)) + 1) + shift
    sr, x = read_wav(path)
    mono = x.mean(axis=1)
    start = int(np.argmax(np.abs(mono) > np.abs(mono).max() * 0.1))
    win = mono[start + int(0.03 * sr):start + int(0.63 * sr)]
    size = 1 << 18
    spec = np.abs(np.fft.rfft(win * np.hanning(len(win)), size))
    lo, hi = (int(440 * 2 ** ((nominal + d - 69) / 12) * size / sr) for d in (-1.5, 1.5))
    k = lo + int(np.argmax(spec[lo:hi + 1]))
    a, b0, c = (math.log(spec[i] + 1e-12) for i in (k - 1, k, k + 1))
    peak = (k + (0.5 * (a - c) / (a - 2 * b0 + c) if abs(a - 2 * b0 + c) > 1e-12 else 0.0)) * sr / size
    midi = 69 + 12 * math.log2(peak / 440.0)
    key = nominal if abs(midi - nominal) <= 0.6 else int(round(midi))
    return key, round((midi - key) * 100, 1)


def measure(root, manifest):
    table = {}
    for name, folder, arts, rel, _, _ in INSTRUMENTS:
        subs = dict(arts)
        if rel:
            subs["release"] = rel
        for art, sub in subs.items():
            rows = []
            for f in manifest["files"]:
                prefix = folder + "/" + (sub + "/" if sub else "")
                if not f["path"].startswith(prefix) or "/" in f["path"][len(prefix):]:
                    continue
                midi, level, start = measure_file(os.path.join(root, f["path"]))
                row = {"file": f["path"], "key": int(round(midi)), "cents": round((midi - round(midi)) * 100, 1), "db": round(level, 1), "start": round(start, 4)}
                if name in LABELLED:
                    row["key"], row["cents"] = measure_labelled(os.path.join(root, f["path"]), LABEL_SHIFT.get((name, art), 12))
                    if name not in RING and abs(row["cents"]) > 15:      # 오르간은 조율되어 있으므로 낮은 음에서 흔들린 값은 버립니다.
                        row["cents"] = 0.0
                if layer_of(f["path"]):
                    row["layer"] = layer_of(f["path"])
                rows.append(row)
            for r in rows:                                           # 벨로시티 층은 가장 센 층의 조율을 함께 사용합니다.
                tops = [q for q in rows if q["key"] == r["key"] and q.get("layer", 0) == max(x.get("layer", 0) for x in rows if x["key"] == r["key"])]
                if r.get("layer") and tops:
                    r["cents"] = tops[0]["cents"]
            if art == "release":                                     # 놓는 소리는 음높이가 없으므로 같은 이름의 지속음 건반을 사용합니다.
                keys = {os.path.basename(r["file"]).split("_")[-2]: r["key"] for r in table[name]["sustain"]}
                for r in rows:
                    r["key"] = keys.get(os.path.basename(r["file"]).split("_")[-2], r["key"])
                    r["cents"] = 0.0
            rows.sort(key=lambda r: (r["key"], r["file"]))
            table.setdefault(name, {})[art] = rows
            print(name, art, [(r["key"], r["cents"], r["db"]) for r in rows])
    kit = []
    for key, (folder, head) in sorted(KIT.items()):
        for f in manifest["files"]:
            if f["path"].startswith(folder + "/" + head):
                import numpy as np
                _, x = read_wav(os.path.join(root, f["path"]))
                kit.append({"file": f["path"], "key": key, "layer": layer_of(f["path"]), "peak": round(20 * math.log10(float(np.abs(x).max()) + 1e-9), 1)})
    table[KIT_NAME] = {"kit": kit}
    print(KIT_NAME, [(r["key"], r["layer"], r["peak"]) for r in kit])
    with open(NOTES, "w", encoding="utf-8") as out:
        json.dump(table, out, ensure_ascii=False, indent=1)
        out.write("\n")


def vel_range(index, count):
    """
    벨로시티 층마다 벨로시티 범위를 반환합니다.

    층이 하나이면 빈 문자열을 반환합니다.
    """
    if count < 2:
        return ""
    edges = [0] + [round(127 * (i + 1) / count) + (13 if i + 1 < count else 0) for i in range(count)]
    return f" lovel={edges[index] + 1} hivel={edges[index + 1]}"


def kit_sfz(rows):
    text = [f"// {KIT_NAME}: VCSL (Versilian Studios, CC0 1.0)의 녹음입니다. tools/make-vcsl-sfz.py가 생성한 파일이므로 손으로 수정하지 않습니다.",
            "<global> amp_veltrack=60 ampeg_attack=0.001 ampeg_release=0.3 loop_mode=one_shot", "<group>"]
    for key in sorted({r["key"] for r in rows}):
        at_key = [r for r in rows if r["key"] == key]
        layers = sorted({r["layer"] for r in at_key})
        volume = min(30.0, KIT_PEAK_DB - max(r["peak"] for r in at_key)) + SFIZZ_DB
        for r in at_key:
            same = [q for q in at_key if q["layer"] == r["layer"]]
            rr = f" seq_length={len(same)} seq_position={same.index(r) + 1}" if len(same) > 1 else ""
            text.append(f"<region> sample=../{r['file']} key={key} volume={volume:.1f}{rr}{vel_range(layers.index(r['layer']), len(layers))}")
    return text


def regions(rows, low_pad, high_pad, extra="", single=False):
    """
    건반마다 가장 가까운 녹음의 리전을 작성합니다.

    같은 건반의 녹음이 여럿이면 라운드 로빈으로 둡니다.
    single이면 첫 녹음만 사용합니다.
    """
    keys = sorted({r["key"] for r in rows})
    lines = []
    for i, key in enumerate(keys):
        lo = keys[0] - low_pad if i == 0 else (keys[i - 1] + key) // 2 + 1
        hi = keys[-1] + high_pad if i == len(keys) - 1 else (key + keys[i + 1]) // 2
        at_key = [r for r in rows if r["key"] == key]
        if single:
            at_key = [r for i, r in enumerate(at_key) if r.get("layer", 0) not in [q.get("layer", 0) for q in at_key[:i]]]
        layers = sorted({r.get("layer", 0) for r in at_key})
        top = max(r["db"] for r in at_key if r.get("layer", 0) == layers[-1])
        for r in at_key:
            same = [q for q in at_key if q.get("layer", 0) == r.get("layer", 0)]
            j = same.index(r)
            rr = f" seq_length={len(same)} seq_position={j + 1}" if len(same) > 1 else ""
            rr += vel_range(layers.index(r.get("layer", 0)), len(layers))
            volume = max(-12.0, min(30.0, TARGET_DB - (top if len(layers) > 1 else r["db"]))) + SFIZZ_DB
            offset = f" offset={int(max(0.0, r['start'] - 0.004) * 44100)}" if r.get("start", 0) > 0.01 else ""
            lines.append(f"<region> sample=../{r['file']} lokey={lo} hikey={hi} pitch_keycenter={key} tune={int(round(-r['cents']))} "
                         f"volume={volume:.1f}{rr}{offset}{extra}")
    return lines


def write_sfz(root, table):
    out_dir = os.path.join(root, "InitialDAW")
    os.makedirs(out_dir, exist_ok=True)
    written = []
    for name, folder, arts, rel, veltrack, release in INSTRUMENTS:
        for art in arts:
            rows = table[name][art]
            pad = 0 if name == "harpsichord" else 2
            text = [f"// {name} ({art}): VCSL (Versilian Studios, CC0 1.0)의 녹음입니다. tools/make-vcsl-sfz.py가 생성한 파일이므로 손으로 수정하지 않습니다.",
                    f"<global> amp_veltrack={veltrack} ampeg_attack=0.002 ampeg_release={release if art != 'staccato' else 0.2}"
                    + (" loop_mode=one_shot" if art == "staccato" or name in RING else ""),
                    "<group>"]
            text += regions(rows, pad, 2, single=name in RING)
            if rel and art == "sustain":
                text += ["<group> trigger=release ampeg_attack=0.001 ampeg_release=0.3 amp_veltrack=0 rt_decay=4"]
                text += regions(table[name]["release"], pad, 2, extra="")
                text = [t.replace("volume=", "volume=") for t in text]
            path = os.path.join(out_dir, name + ("" if art == "sustain" else "-" + art) + ".sfz")
            body = "\n".join(text) + "\n"
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != body:
                with open(path, "w", encoding="utf-8") as out:
                    out.write(body)
                written.append(os.path.basename(path))
    path = os.path.join(out_dir, KIT_NAME + ".sfz")
    body = "\n".join(kit_sfz(table[KIT_NAME]["kit"])) + "\n"
    if not os.path.exists(path) or open(path, encoding="utf-8").read() != body:
        with open(path, "w", encoding="utf-8") as out:
            out.write(body)
        written.append(os.path.basename(path))
    return written


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("root")
    ap.add_argument("--measure", action="store_true")
    args = ap.parse_args()
    manifest = json.load(open(MANIFEST, encoding="utf-8"))
    got = fetch(args.root, manifest)
    if got:
        print(f"[InitialDAW] VCSL 녹음 {got}개를 {args.root}에 내려받았습니다")
    if args.measure:
        measure(args.root, manifest)
    table = json.load(open(NOTES, encoding="utf-8"))
    written = write_sfz(args.root, table)
    if written:
        print("[InitialDAW] VCSL의 SFZ를 저장했습니다:", ", ".join(written))


if __name__ == "__main__":
    sys.exit(main())
