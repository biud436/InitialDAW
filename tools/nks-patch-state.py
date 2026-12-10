#!/usr/bin/env python3
"""
NKS 프리셋(.nksf)에서 플러그인 상태를 꺼내 곡 트랙의 plugin.state로 변환합니다.

NKS 파일은 RIFF 'NIKS'입니다.
그 안의 PCHK 청크가 그 프리셋을 불러온 플러그인의 상태입니다 (앞 4바이트는 버전 번호).
JUCE로 개발한 플러그인(예: Spitfire Audio의 BBC Symphony Orchestra)은 같은 상태를 VST3 컴포넌트 상태로 입력받습니다.
그래서 surge-patch-state.py처럼 호스트의 VST3 상태로 감싸 표준 base64로 출력합니다.
다른 플러그인은 렌더링해서 그 패치를 불러왔는지 확인합니다.

사용법:
  tools/nks-patch-state.py --list <폴더>               # 폴더 안의 .nksf와 프리셋 이름
  tools/nks-patch-state.py <파일.nksf>                 # plugin.state의 base64
  tools/nks-patch-state.py <파일.nksf> --output state.txt
"""
import argparse
import base64
import importlib.util
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("surge_patch_state", os.path.join(HERE, "surge-patch-state.py"))
_surge = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_surge)


def chunks(path):
    """
    RIFF 'NIKS'의 청크를 {이름: 몸통}으로 반환합니다.
    """
    data = open(path, "rb").read()
    if data[:4] != b"RIFF" or data[8:12] != b"NIKS":
        raise SystemExit(f"{path}: NKS 프리셋(RIFF NIKS)이 아닙니다")
    out, i = {}, 12
    while i + 8 <= len(data):
        cid, size = data[i:i + 4].decode("latin-1"), struct.unpack("<I", data[i + 4:i + 8])[0]
        out[cid] = data[i + 8:i + 8 + size]
        i += 8 + size + (size & 1)
    return out


def plugin_chunk(path):
    c = chunks(path)
    if "PCHK" not in c or len(c["PCHK"]) <= 4:
        raise SystemExit(f"{path}: 플러그인 상태(PCHK)가 없습니다")
    return c["PCHK"][4:]


def preset_name(path):
    c = chunks(path)
    m = re.search(rb'<META [^>]*name="([^"]+)"', c.get("PCHK", b""))
    if m:
        return m.group(1).decode("utf-8", "replace")
    m = re.search(rb"name.([ -~]{2,80}?)\xa6vendor", c.get("NISI", b""))
    return m.group(1).decode("utf-8", "replace") if m else ""


def main():
    ap = argparse.ArgumentParser(description="NKS 프리셋에서 트랙의 plugin.state를 생성합니다")
    ap.add_argument("path", help=".nksf 파일 (--list이면 폴더)")
    ap.add_argument("--list", action="store_true", help="폴더 안의 .nksf와 프리셋 이름을 출력")
    ap.add_argument("--output", help="base64를 저장할 파일 (없으면 표준 출력)")
    a = ap.parse_args()
    if a.list:
        for root, _, files in sorted(os.walk(a.path)):
            for f in sorted(files):
                if f.lower().endswith(".nksf"):
                    p = os.path.join(root, f)
                    print(f"{os.path.relpath(p, a.path)}\t{preset_name(p)}")
        return
    state = base64.b64encode(_surge.host_state(plugin_chunk(a.path))).decode("ascii")
    if a.output:
        with open(a.output, "w") as f:
            f.write(state + "\n")
    else:
        print(state)


if __name__ == "__main__":
    sys.exit(main())
