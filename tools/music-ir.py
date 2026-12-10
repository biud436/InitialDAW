#!/usr/bin/env python3
"""
곡의 Music IR을 조회하고 검사합니다.

수정할 범위를 지정하고 수정한 결과도 검사합니다.
조회는 곡 전체(overview), 구간(section), 트랙과 의존(tracks, deps), 실제 음표와 코드 자리(notes, source) 차례로 범위를 좁힙니다.
수정은 plan, 생성 스크립트 수정, verify, apply 차례로 진행합니다.
자세한 내용은 docs/plans/music-ir.md에 있습니다.

사용법:
  tools/music-ir.py overview glass-circuit
  tools/music-ir.py section rusted-wings "마지막 코러스"
  tools/music-ir.py deps rusted-wings --section final --track family:strings
  tools/music-ir.py source rusted-wings --section final --track vln
  tools/music-ir.py plan rusted-wings --sections final --tracks family:strings --protect role:main-melody,piano,harmony
  tools/music-ir.py verify rusted-wings
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from musicir.cli import main  # noqa: E402

sys.exit(main())
