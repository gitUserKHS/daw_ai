# daw_ai

개인용 **FL Studio with AI agent** 목표를 위해, MAGDA 기반 위에 `Web Copilot` 워크플로우를 얹은 커스텀 작업 저장소다.

이 스냅샷의 핵심은 다음이다.

- MAGDA 소스 스냅샷 포함
- ChatGPT Plus 웹 협업용 `Web Copilot` 패널 추가
- 프로젝트 brief export / prompt template / structured import / safe apply 흐름 추가
- `MAGDA_IMPORT_JSON_V1`과 `MAGDA_COMPACT_V1` 둘 다 preview / apply 가능한 import 경로 포함
- `MAGDA_COMPACT_V1`의 문서 친화적 키워드 문법(`BAR`, `LEN`, `BEAT`, `VEL`, `@Track`) 지원
- 개인용 AI DAW 로드맵과 수동 QA 체크리스트 포함

## 현재 목표

1. **Phase 1**: ChatGPT 웹 협업형 개인용 AI DAW를 안정화한다.
2. **Phase 2**: FL Studio처럼 패턴 중심 작곡 흐름을 강화한다.
3. **Phase 3**: 역할별 소형 에이전트(코드, 베이스, 멜로디, 변주, 편곡 분석)를 붙인다.
4. **Phase 4**: 필요할 때만 앱 내 API/로컬 모델을 선택적으로 통합한다.

## 주요 경로

- `magda_core_web_copilot_mvp/magda-core-main/` — 실제 DAW 코드베이스
- `review.md` — 이전 리뷰 메모
- `MAGDA_Web_Copilot_개발명세서.pdf` — 기능 명세서
- `docs/PROJECT_STATUS.md` — 이번 스냅샷에서 한 일과 남은 일
- `docs/RECOMMENDED_NEXT_STEPS.md` — 다음 개발 우선순위
- `docs/MANUAL_QA.md` — Web Copilot 수동 확인 체크리스트

## 메모

이 저장소는 **개인용 실사용**을 우선한다.
즉, 완전 자동 내장 AI보다 **수동 복붙 + 구조화 import/export + preview** 중심으로 안전하게 굴리는 방향을 기본값으로 둔다.
