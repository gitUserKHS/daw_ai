# daw_ai

## Documentation

- Korean user manual: `docs/USER_MANUAL_KO.md`

개인용으로 키우는 **AI 협업형 DAW 프로젝트**야.
기본 베이스는 MAGDA fork 스냅샷이고, 목표는 **FL Studio처럼 빠르게 아이디어를 찍고 배치하면서도 ChatGPT 웹과 협업할 수 있는 작곡 워크벤치**를 만드는 거야.

## 지금 들어가 있는 핵심 기능

- **Web Copilot 패널**
  - `Music Brief / Analysis Brief / Selection Brief / Full Project JSON` export
  - prompt template generator
  - `MAGDA_COMPACT_V1`, `MAGDA_IMPORT_JSON_V1`, raw DSL import
  - validate / preview / safe apply 흐름
- **Step Sequencer Web Bridge**
  - 현재 303-style step sequencer 패턴을 `MAGDA_STEP_PATTERN_BRIEF_V1`로 복사
  - ChatGPT 웹용 strict prompt 복사
  - ChatGPT가 돌려준 `MAGDA_STEP_PATTERN_V1` JSON을 클립보드에서 바로 읽어 패턴 적용
- **Piano Roll Web Bridge**
  - 현재 MIDI clip을 `MAGDA_MIDI_CLIP_BRIEF_V1`로 복사
  - melody variation / counter melody / chord support / bass rewrite prompt 복사
  - ChatGPT가 돌려준 `MAGDA_MIDI_CLIP_V1` JSON을 현재 clip에 replace / append 적용
- **Drum Grid Web Bridge**
  - 현재 Drum Grid MIDI clip + pad context를 `MAGDA_DRUM_PATTERN_BRIEF_V1`로 복사
  - new beat / variation / fill / hats prompt 복사
  - ChatGPT가 돌려준 `MAGDA_DRUM_PATTERN_V1` JSON을 현재 drum clip에 적용
- **개인용 워크플로우 문서화**
  - review memo
  - project status / next steps
  - manual QA / AI workflow notes

## repo 구조

- `docs/`
  현재 상태, 다음 우선순위, 수동 QA, AI 워크플로우 문서
- `magda_core_web_copilot_mvp/magda-core-main/`
  실제 MAGDA 기반 코드베이스
- `review.md`
  ChatGPT 웹 기준 리뷰 메모

## 현재 추천 사용 흐름

### 1) Arrange / clip 기반 작업
1. MAGDA에서 selection 또는 프로젝트 brief 복사
2. ChatGPT 웹에 붙여넣고 prompt 생성/변형 요청
3. `MAGDA_COMPACT_V1` 또는 `MAGDA_IMPORT_JSON_V1` 결과를 다시 MAGDA에 붙여넣기
4. preview 확인 후 apply

### 2) Step sequencer 패턴 작업
1. Step Sequencer UI에서 prompt 문장 입력
2. `Copy Brief` 또는 `Copy Prompt` 버튼으로 ChatGPT 웹으로 보낼 텍스트 준비
3. 웹에서 `MAGDA_STEP_PATTERN_V1` JSON 받기
4. `Paste Web`으로 클립보드 내용 적용

### 3) Piano roll 멜로디/베이스 작업
1. Piano Roll에서 clip 선택
2. 상단 WEB strip에서 preset과 goal 입력
3. `Copy Brief` 또는 `Copy Prompt`로 ChatGPT 웹 전송
4. 웹에서 `MAGDA_MIDI_CLIP_V1` JSON 받기
5. `Paste Web`으로 현재 clip replace / append 적용

### 4) Drum Grid 비트 작업
1. Drum Grid clip 선택
2. 상단 WEB strip에서 preset과 goal 입력
3. `Copy Brief` 또는 `Copy Prompt`로 ChatGPT 웹 전송
4. 웹에서 `MAGDA_DRUM_PATTERN_V1` JSON 받기
5. `Paste Web`으로 현재 drum clip 적용

## 다음 큰 방향

- arrangement section / playlist helper 추가
- pattern browser / pattern A-B compare / import history 강화
- chord panel / melody helper / bass helper를 더 촘촘하게 분리
- buildable full checkout 기준으로 실제 빌드/테스트 루프 돌리기
