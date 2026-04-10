# Recommended Next Steps

## 1. 빌드 가능한 풀 체크아웃 확보

가장 먼저 해야 할 일:
- git submodule 포함 전체 체크아웃 확보
- `make setup`
- `make debug`
- `make test`

이 단계가 끝나야 panel / parser / import flow를 실제 런타임에서 검증할 수 있다.

## 2. FL 스타일 작곡 UX 강화

추천 우선순위:
- pattern preset
- drum-first project template
- channel rack / pattern lane 감성 UI
- section marker / arrangement helper
- step sequencer와 Web Copilot 연결 강화

## 3. Agent slices

작게 나눠 붙이기:
- chord continuation
- bassline generator
- melody variation
- arrangement gap analyzer
- plugin chain suggester

## 4. Import polish

이번 단계에서 JSON import는 구현됐으니, 다음은 품질 다듬기다.
- overwrite diff 미리보기 개선
- import history / undo-friendly apply log
- JSON schema example preset 추가
- track role별 prompt preset 저장
