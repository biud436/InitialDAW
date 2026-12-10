#!/usr/bin/env python3
"""
악기가 음을 켠 뒤 그 음이 들리기까지 걸리는 시간을 아티큘레이션마다 측정합니다.

측정값은 트랙 지연과 아티큘레이션 지연을 결정할 때 사용합니다.
같은 선율(D단조 4분음표 열둘, 100 BPM, 이어 붙인 음)을 박에 그대로 적어 렌더링합니다.
음마다 박에서 얼마나 늦게 들리는지 측정해 가운데 값을 출력합니다.
- 이어지는 소리(음 안에서 크기가 유지되는 소리): `music-render notes`로 받아 적은 음의 시작입니다.
  앞 음의 꼬리가 남는 것까지 포함한 값이므로 선율 안에서 늦게 들리는 시간입니다.
  같은 선율을 바로 울리는 사인파로 렌더링해 측정한 시간을 뺍니다. 이 시간은 받아 적기 자체가 늦는 시간입니다.
- 금방 잦아드는 소리: 크기 곡선(5 ms 창)이 그 음의 피크 절반에 닿는 시점입니다.
  금방 잦아드는 소리는 아티큘레이션 이름에 short, pizz, stacc, spicc가 든 소리입니다.
  이름이 없으면 음 안의 피크가 처음 0.3초 안에 있고 0.5초에 6 dB 넘게 작아지는 소리입니다.
  이어 붙인 긴 음은 앞 음의 꼬리 때문에 크기 곡선으로 나눌 수 없습니다.
  받아 적기는 빨리 사라지는 높은 음에서 틀립니다 (BBC 바이올린 피치카토 D5: 받아 적기 230 ms, 크기 곡선 9 ms).
선율은 악기의 음역 안에 들도록 옥타브 단위로 조옮김합니다.

  tools/measure-onsets.py bbc-so-discover --nks ".../BBCSO_Discover_Strings_Violins_1.nksf" --articulations long short pizzicato tremolo \
      --low 55 --high 98 --output engine/instruments/calibration/bbc-delays.json --key Strings_Violins_1
  tools/measure-onsets.py grand-piano                                    # 플러그인이 아닌 악기

--output이 있으면 그 JSON의 "presets"에 --key(없으면 악기 이름)로 항목을 추가합니다.
항목에는 아티큘레이션마다 늦게 들리는 시간과 권장 지연이 들어갑니다. 권장 지연은 그 시간의 부호를 바꾼 값입니다.

--per-key는 금방 잦아드는 아티큘레이션을 건반마다 따로 울립니다 (--low ~ --high, 1초 간격).
그리고 피크의 --threshold dB(기본 -9)에 닿는 시점을 측정해 건반마다의 권장 지연을 "keys"로 추가합니다.
이 값은 트랙의 articulationDelayMs에 { "short": { "36": -13, ... } } 형태로 적습니다.
녹음 구역마다 소리가 올라오는 시점이 크게 다른 악기가 있습니다 (BBC Discover의 짧은 활: 첼로 13~127 ms).
이런 악기를 한 값으로 맞추면 리프가 박 주변으로 흩어집니다.
피크의 절반(-6 dB)은 귀가 박으로 듣는 어택보다 이릅니다.
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MR = os.path.join(REPO, "build", "engine", "music-render")
PHRASE = [(0, 1, 62), (1, 1, 64), (2, 1, 65), (3, 1, 67), (4, 2, 69), (6, 1, 67), (7, 1, 65), (8, 1, 64), (9, 1, 62), (10, 1, 61), (11, 1, 64), (12, 4, 62)]
BEAT = 0.6           # 100 BPM
# 처음의 빈 자리(초)
LEAD = 0.5
# 아티큘레이션 사이의 간격(초)
GAP = 2.0
NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    k = NAMES[name[0]] + (1 if "#" in name else -1 if "b" in name[1:2] else 0)
    return k + 12 * (int(name.lstrip("ABCDEFG#b")) + 1)


def shift_for(low, high):
    """
    선율(C#4~A4)을 음역 [low, high]의 가운데 쪽으로 조옮김하는 옥타브 수를 반환합니다.
    """
    best, score = 0, None
    for k in range(-4, 4):
        lo, hi = 61 + 12 * k, 69 + 12 * k
        if lo < low or hi > high:
            continue
        s = abs((lo + hi) / 2 - (low + high) / 2)
        if score is None or s < score:
            best, score = 12 * k, s
    return best


def song(instrument, articulations, shift, state, definition=None):
    notes, starts = [], []
    span = (16 * BEAT + GAP) / BEAT
    for i, art in enumerate(articulations):
        base = (LEAD / BEAT) + i * span
        starts.append(LEAD + i * (16 * BEAT + GAP))
        for t, d, p in PHRASE:
            n = {"pitch": p + shift, "startBeat": round(base + t, 6), "durationBeat": d, "velocity": 100}
            if art:
                n["articulation"] = art
            notes.append(n)
    track = {"name": "M", "instrument": instrument, "notes": notes, "cc11": [{"beat": 0, "value": 127}],
             "performance": {"timingHumanizeMs": 0, "velocityHumanize": 0, "noteLengthHumanize": 0}}
    if any(articulations):                                                # 악기 정의의 아티큘레이션 지연을 끄고 측정합니다. 지연을 켜 두면 남은 차이만 측정됩니다.
        track["articulationDelayMs"] = {a: 0 for a in articulations if a}
    if state:
        track["plugin"] = {"state": state}
    c = {"title": "onsets", "tempo": 100, "timeSignature": [4, 4], "render": {"tailSeconds": 2},
         "performance": {"humanizeSeed": 1, "timingHumanizeMs": 0, "velocityHumanize": 0}, "tracks": [track]}
    if definition:
        c["instruments"] = {instrument: definition}
    return c, starts


def heard_lags(wav, starts, shift):
    out = json.loads(subprocess.run([MR, "notes", wav], capture_output=True, text=True, check=True).stdout).get("notes", [])
    result = []
    for s0 in starts:
        lags = []
        for t, d, p in PHRASE:
            s = s0 + t * BEAT
            cands = [h for h in out if midi(h["pitch"]) == p + shift and -0.3 < h["startSeconds"] - s < 0.9]
            if cands:
                lags.append(round((min(cands, key=lambda h: abs(h["startSeconds"] - s))["startSeconds"] - s) * 1000))
        lags.sort()
        result.append({"medianMs": lags[len(lags) // 2] if lags else None, "lowMs": lags[len(lags) // 4] if lags else None,
                       "highMs": lags[3 * len(lags) // 4] if lags else None, "found": len(lags)})
    return result


def envelope_onsets(wav, starts):
    """
    음마다 (피크 절반에 닿는 ms, 잦아드는 소리 여부)를 측정합니다.
    """
    import struct
    import numpy as np
    data = open(wav, "rb").read()
    i, ch, sr, x = 12, 2, 48000, None
    while i < len(data):
        cid, size = data[i:i + 4], struct.unpack("<I", data[i + 4:i + 8])[0]
        if cid == b"fmt ":
            ch, sr = struct.unpack("<HI", data[i + 10:i + 16])
        if cid == b"data":
            x = np.frombuffer(data[i + 8:i + 8 + size], dtype=np.float32).reshape(-1, ch).mean(axis=1)
            break
        i += 8 + size + (size & 1)
    w = int(0.005 * sr)
    env = np.sqrt(np.convolve(x * x, np.ones(w) / w, mode="same")) + 1e-12
    result = []
    for s0 in starts:
        t50, decays = [], 0
        for t, d, p in PHRASE:
            a, b = int((s0 + t * BEAT) * sr), int((s0 + t * BEAT + 0.55) * sr)
            seg = env[a:b]
            peak_at = int(np.argmax(seg))
            t50.append(int(np.argmax(seg >= 0.5 * seg[peak_at])) / sr * 1000)
            decays += peak_at < 0.3 * sr and seg[int(0.5 * sr)] < 0.5 * seg[peak_at]
        t50.sort()
        result.append({"medianMs": round(t50[len(t50) // 2]), "lowMs": round(t50[len(t50) // 4]), "highMs": round(t50[3 * len(t50) // 4]),
                       "decaying": decays >= len(PHRASE) * 2 // 3})
    return result


def per_key(instrument, art, low, high, state, threshold, folder):
    """
    건반마다 따로 울린 짧은 음이 피크의 threshold dB에 닿는 시점을 측정합니다.

    시점은 음을 켠 뒤의 ms입니다.
    """
    import struct
    import numpy as np
    notes = [{"pitch": p, "startBeat": 2.0 + 2.0 * k, "durationBeat": 0.4, "velocity": 88, "articulation": art} for k, p in enumerate(range(low, high + 1))]
    track = {"name": "K", "instrument": instrument, "notes": notes, "articulationDelayMs": {art: 0},
             "performance": {"timingHumanizeMs": 0, "velocityHumanize": 0, "noteLengthHumanize": 0}}
    if state:
        track["plugin"] = {"state": state}
    wav = render({"title": "keys", "tempo": 120, "timeSignature": [4, 4], "render": {"tailSeconds": 1}, "tracks": [track]}, folder, "keys_" + art)
    data = open(wav, "rb").read()
    i, ch, sr, x = 12, 2, 48000, None
    while i < len(data):
        cid, size = data[i:i + 4], struct.unpack("<I", data[i + 4:i + 8])[0]
        if cid == b"fmt ":
            ch, sr = struct.unpack("<HI", data[i + 10:i + 16])
        if cid == b"data":
            x = np.frombuffer(data[i + 8:i + 8 + size], dtype=np.float32).reshape(-1, ch).mean(axis=1).astype(np.float64)
            break
        i += 8 + size + (size & 1)
    w = int(0.003 * sr)
    env = np.sqrt(np.convolve(x * x, np.ones(w) / w, "same")) + 1e-12
    out = {}
    for k, p in enumerate(range(low, high + 1)):
        a = int((2.0 + 2.0 * k) * 0.5 * sr)
        seg = env[a:a + int(0.4 * sr)]
        if len(seg) < 100 or seg.max() < 1e-4:
            continue                                                       # 소리가 없는 건반입니다.
        out[str(p)] = round(float(np.argmax(seg >= seg.max() * 10 ** (threshold / 20)) / sr * 1000), 1)
    return out


def render(c, folder, name):
    path = os.path.join(folder, name + ".json")
    with open(path, "w") as f:
        json.dump(c, f)
    wav = os.path.join(folder, name + ".wav")
    subprocess.run([MR, "render", path, "--output", wav, "--bit-depth", "32", "--quiet"], capture_output=True, text=True, check=True)
    return wav


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("instrument", help="레지스트리의 악기 이름")
    ap.add_argument("--nks", help="플러그인 악기: 이 NKS 프리셋(.nksf)으로 트랙의 plugin.state를 생성 (tools/nks-patch-state.py)")
    ap.add_argument("--articulations", nargs="*", default=[""], help="측정할 아티큘레이션 (없으면 기본)")
    ap.add_argument("--low", type=int, default=48, help="음역의 가장 낮은 건반")
    ap.add_argument("--high", type=int, default=84, help="음역의 가장 높은 건반")
    ap.add_argument("--output", help="결과를 추가할 JSON")
    ap.add_argument("--key", help="--output에 사용할 이름 (없으면 악기 이름)")
    ap.add_argument("--per-key", action="store_true", help="금방 잦아드는 아티큘레이션을 건반마다 측정해 keys로 추가")
    ap.add_argument("--threshold", type=float, default=-9.0, help="--per-key가 측정하는 피크 아래의 dB")
    args = ap.parse_args()

    state = None
    if args.nks:
        state = subprocess.run([sys.executable, "-I", os.path.join(REPO, "tools", "nks-patch-state.py"), args.nks],
                               capture_output=True, text=True, check=True).stdout.strip()
    shift = shift_for(args.low, args.high)
    with tempfile.TemporaryDirectory() as folder:
        ref_song, ref_starts = song("ref", [""], 0, None, {"type": "synth", "preset": "sine"})
        bias = heard_lags(render(ref_song, folder, "ref"), ref_starts, 0)[0]["medianMs"] or 0
        c, starts = song(args.instrument, args.articulations, shift, state)
        wav = render(c, folder, "m")
        lags = heard_lags(wav, starts, shift)
        envs = envelope_onsets(wav, starts)
        keyed = {}
        if args.per_key:
            for art in args.articulations:
                if art and any(k in art.lower() for k in ("short", "pizz", "stacc", "spicc")):
                    keyed[art] = per_key(args.instrument, art, args.low, args.high, state, args.threshold, folder)
    rows = {}
    for art, r, e in zip(args.articulations, lags, envs):
        detached = any(k in (art or "").lower() for k in ("short", "pizz", "stacc", "spicc")) if art else e["decaying"]
        if detached:
            med, quart, how = e["medianMs"], [e["lowMs"], e["highMs"]], "envelope"
        else:
            med = None if r["medianMs"] is None else r["medianMs"] - bias
            quart = [None if r["lowMs"] is None else r["lowMs"] - bias, None if r["highMs"] is None else r["highMs"] - bias]
            how = "pitch"
        rows[art or "default"] = {"heardMs": med, "quartilesMs": quart, "measuredBy": how, "found": r["found"],
                                  "delayMs": None if med is None else -med}
        if keyed.get(art):
            rows[art]["keys"] = {k: -v for k, v in keyed[art].items()}
            rows[art]["keysThresholdDb"] = args.threshold
            v = sorted(keyed[art].values())
            print(f"  건반마다 ({len(v)}): {v[0]}~{v[-1]} ms, 가운데 값 {v[len(v) // 2]} ms (피크의 {args.threshold:g} dB)")
        print(f"{args.key or args.instrument} {art or 'default'}: 늦게 들리는 시간 {med} ms (사분위 {quart}, {'크기 곡선' if how == 'envelope' else '받아 적기'}), 음 {r['found']}/12")
    if args.output:
        table = json.load(open(args.output)) if os.path.exists(args.output) else {
            "instrument": args.instrument, "method": "tools/measure-onsets.py: 이어 붙인 4분음표 열둘 (100 BPM) 의 받아 적은 시작, 사인파 기준을 뺐다", "presets": {}}
        entry = {"articulations": rows, "shiftSemitones": shift}
        if args.nks:
            entry["nks"] = os.path.basename(args.nks)
        table["presets"][args.key or args.instrument] = entry
        with open(args.output, "w") as f:
            json.dump(table, f, ensure_ascii=False, indent=1)
            f.write("\n")


if __name__ == "__main__":
    main()
