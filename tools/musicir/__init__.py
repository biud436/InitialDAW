"""
Music IR 파일(<곡>.ir.json)을 기록하고 조회합니다.

IR 파일에는 곡의 구간, 화성, 트랙의 역할, 주제, 의존, 음표를 생성한 코드 자리가 들어 있습니다.
생성 스크립트는 start, trace, save를 호출합니다.
에이전트와 사람은 tools/music-ir.py로 IR을 조회하고 검사합니다.
"""
from .record import Song, save, start, trace  # noqa: F401
