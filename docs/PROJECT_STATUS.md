# Project Status

## 이번 스냅샷에서 반영한 것

- MAGDA 기반 `Web Copilot` 패널을 개인용 워크플로우 기준으로 더 확장했다.
- 프로젝트 brief export / prompt generator / structured import / preview / safe apply 흐름을 한 패널 안에서 끝낼 수 있게 정리했다.
- export 범위를 `Entire Project / Current Selection / Selected Tracks / Selected Clips / Selected Bars`로 선택할 수 있게 했다.
- prompt preview가 현재 brief / scope / goal을 그대로 반영하도록 유지했다.
- `MAGDA_IMPORT_JSON_V1` import parser를 구현해서 compact IR뿐 아니라 JSON도 검증·미리보기·적용 가능한 경로를 추가했다.
- import preview에 타깃 트랙, 생성 수량, 경고, overwrite 가능성 등을 더 자세히 보여주게 했다.
- `MAGDA_COMPACT_V1` 예시 문법과 실제 parser 사이의 간극을 줄이기 위해 키워드 기반 compact syntax를 유지했다.
- later fenced JSON / DSL / compact payload 상황을 테스트 코드로 더 정확히 반영했다.

## 아직 남은 큰 일

- `third_party/tracktion_engine`, `third_party/juce-llm`, `third_party/llama.cpp`가 비어 있어서 이 환경에서는 전체 빌드 검증을 끝내지 못했다.
- 실제 FL Studio식 패턴 워크플로우(패턴 브라우저, 채널랙 감성 UX, 빠른 패턴 복제/배치)는 아직 본격 구현 전이다.
- 역할별 에이전트 slice와 pattern helper, step sequencer 연동 강화는 다음 단계다.
