# Recommended Next Steps

## 1. 빌드 가능한 풀 체크아웃 확보

가장 먼저 해야 할 일:
- git submodule 포함 전체 체크아웃 확보
- `make setup`
- `make debug`
- `make test`

이 단계가 끝나야 panel / parser / import flow를 실제 런타임에서 검증할 수 있다.

## 2. FL 스타일 상위 워크플로우 강화

지금은 Step Sequencer / Piano Roll / Drum Grid 각각에 web bridge가 들어간 상태다.
다음은 그 위에 얹는 상위 UX다.

추천 우선순위:
- arrangement section / playlist helper
- pattern browser / pattern A-B compare
- import history / clip version snapshot
- drum-first project template / starter kits
- channel rack / pattern lane 감성 UI

## 3. Agent slices

작게 나눠 붙이기:
- chord continuation
- bassline generator
- melody variation scorer
- arrangement gap analyzer
- plugin chain suggester
- mix notes / automation hint assistant

## 4. Import polish

이번 단계에서 JSON import는 step / piano / drum까지 구현됐으니, 다음은 품질 다듬기다.
- overwrite diff 미리보기 개선
- import history / undo-friendly apply log
- JSON schema example preset 추가
- task별 prompt preset 저장
- "apply to new clip" / "apply to duplicate" 옵션
