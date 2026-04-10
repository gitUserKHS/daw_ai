# MAGDA 사용 설명서 (한국어)

## 문서 목적

이 문서는 현재 저장소에 포함된 MAGDA 기반 빌드를 실제로 실행하고,
기본 작업과 Web Copilot 기능을 바로 사용할 수 있게 정리한 입문용 설명서다.

대상은 다음과 같다.

- 처음 MAGDA를 실행하는 사용자
- Arrangement / Session / Mix 화면 구성이 헷갈리는 사용자
- ChatGPT 웹과 왕복하는 Web Copilot, Piano Roll, Drum Grid workflow를 바로 쓰고 싶은 사용자

## 실행

빌드가 끝났다면 실행 파일은 보통 아래 위치에 생성된다.

```text
<build-dir>\magda\daw\magda_daw_app_artefacts\Debug\MAGDA.exe
```

현재 로컬 빌드 예시는 아래 경로다.

```text
C:\magda_build_x64\magda\daw\magda_daw_app_artefacts\Debug\MAGDA.exe
```

실행 후에는 하단 footer에서 `Arrangement`, `Session`, `Mix` 뷰를 전환할 수 있다.

## 화면 구성

### Arrangement

- 가장 기본이 되는 타임라인 화면이다.
- 일반적인 DAW처럼 트랙과 클립을 시간축 기준으로 편집한다.
- 처음에는 이 화면에서 시작하는 편이 가장 편하다.

### Session

- 클립 런처 중심 화면이다.
- 행과 열로 배치된 clip slot을 개별 또는 scene 단위로 실행할 수 있다.
- 비선형 아이디어 스케치나 라이브 퍼포먼스 흐름에 가깝다.

### Mix

- 믹서 화면이다.
- 페이더, pan, mute, solo, send, I/O 라우팅을 조정하는 용도다.

### 패널

- 왼쪽: `Inspector`, `AI Chat`
- 오른쪽: `Plugin Browser`, `Sample Browser`, `Web Copilot`
- 하단: 선택한 clip이나 editor에 따라 Piano Roll, Drum Grid 등 컨텍스트 편집기가 열린다.

## 가장 쉬운 시작 순서

1. `Arrangement` 뷰에서 프로젝트를 연다.
2. 트랙을 선택하고 audio clip 또는 MIDI clip을 만든다.
3. MIDI clip을 더블클릭해 `Piano Roll`을 연다.
4. 필요하면 오른쪽 `Web Copilot` 패널이나 각 editor의 `Copy Brief` / `Copy Prompt` 버튼으로 ChatGPT 웹과 왕복한다.
5. 결과가 좋으면 `Paste Web` 또는 `Apply`로 반영한다.
6. 전체 밸런스 확인은 `Mix`, 클립 실행 실험은 `Session`에서 한다.

## Web Copilot 패널

`Web Copilot`은 프로젝트 요약을 복사하고, ChatGPT가 돌려준 구조화 결과를 다시 MAGDA에 붙여 넣는 중심 패널이다.

### 주요 버튼

- `Copy Brief`
- `Copy Prompt`
- `Copy Prompt + Brief`
- `Detect Format`
- `Validate`
- `Apply`

### 주요 brief 종류

- `Music Brief`
- `Analysis Brief`
- `Selection Brief`

### 기본 사용 흐름

1. 오른쪽에서 `Web Copilot` 패널을 연다.
2. brief 종류를 고른다.
3. scope를 선택한다.
   예: `Entire Project`, `Current Selection`, `Selected Tracks`, `Selected Clips`, `Selected Bars`
4. 필요하면 goal 문장을 입력한다.
5. `Copy Brief` 또는 `Copy Prompt + Brief`를 눌러 ChatGPT 웹에 붙인다.
6. ChatGPT 응답에서 `MAGDA_COMPACT_V1`, `MAGDA_IMPORT_JSON_V1`, 또는 raw DSL 결과를 복사한다.
7. MAGDA의 import 영역에 붙인다.
8. `Detect Format` -> `Validate` -> `Apply` 순서로 반영한다.

### 알아둘 점

- 클립보드는 설정을 바꿀 때 자동으로 덮어써지지 않는다.
- 실제 복사는 `Copy Brief`, `Copy Prompt`, `Copy Prompt + Brief`를 눌렀을 때만 발생한다.
- 파괴적 변경이 포함된 payload는 안전 장치가 걸릴 수 있다.

## Piano Roll 웹 workflow

Piano Roll에서는 현재 MIDI clip을 ChatGPT에 보내고, 수정된 note/chord 결과를 다시 가져올 수 있다.

### 언제 쓰면 좋은가

- 멜로디 변주
- 카운터 멜로디 생성
- 코드 보강
- 베이스 라인 재작성

### 사용 순서

1. MIDI clip을 선택해 Piano Roll을 연다.
2. 상단 WEB strip에서 preset을 고른다.
3. 필요하면 goal 문장을 입력한다.
4. `Copy Brief` 또는 `Copy Prompt`를 누른다.
5. ChatGPT 웹에서 결과를 생성한다.
6. `MAGDA_MIDI_CLIP_V1` JSON을 복사한다.
7. MAGDA로 돌아와 `Paste Web`을 누른다.

### 결과 형식

- brief export: `MAGDA_MIDI_CLIP_BRIEF_V1`
- import payload: `MAGDA_MIDI_CLIP_V1`

### 참고

- `mode: replace`면 현재 clip 내용을 교체한다.
- `mode: append`면 기존 note를 유지하면서 뒤에 추가할 수 있다.

## Drum Grid 웹 workflow

Drum Grid에서는 현재 drum clip과 pad context를 ChatGPT에 보내고, 비트 패턴을 다시 가져올 수 있다.

### 언제 쓰면 좋은가

- 새 드럼 비트 초안
- 기존 groove variation
- fill 생성
- 하이햇 패턴 보강

### 사용 순서

1. Drum Grid clip을 연다.
2. 상단 WEB strip에서 preset을 고른다.
3. 필요하면 goal 문장을 입력한다.
4. `Copy Brief` 또는 `Copy Prompt`를 누른다.
5. ChatGPT 웹에서 결과를 생성한다.
6. `MAGDA_DRUM_PATTERN_V1` JSON을 복사한다.
7. MAGDA로 돌아와 `Paste Web`을 누른다.

### 결과 형식

- brief export: `MAGDA_DRUM_PATTERN_BRIEF_V1`
- import payload: `MAGDA_DRUM_PATTERN_V1`

## Step Sequencer 웹 workflow

Step Sequencer에서도 비슷한 방식으로 ChatGPT 왕복이 가능하다.

### 사용 순서

1. Step Sequencer가 들어 있는 트랙을 연다.
2. prompt 또는 preset을 정한다.
3. `Copy Brief` 또는 `Copy Prompt`를 누른다.
4. ChatGPT 웹에서 `MAGDA_STEP_PATTERN_V1` 결과를 생성한다.
5. `Paste Web`으로 적용한다.

## 처음 10분 권장 루트

1. `Arrangement`에서 프로젝트를 열거나 새로 만든다.
2. MIDI clip 하나를 만든다.
3. Piano Roll을 열고 `Copy Prompt`로 짧은 멜로디 변주를 요청한다.
4. 결과를 `Paste Web`으로 반영한다.
5. Drum Grid clip이 있다면 같은 방식으로 fill 또는 variation을 만든다.
6. 오른쪽 `Web Copilot`에서 `Selection Brief`를 복사해 전체 수정 아이디어를 받아본다.
7. 마지막에 `Mix`에서 볼륨과 pan만 간단히 정리한다.

## 자주 막히는 지점

### 붙여 넣었는데 적용이 안 될 때

- 먼저 `Detect Format`을 눌러 형식을 확인한다.
- 그다음 `Validate`를 눌러 경고나 오류를 본다.
- payload가 fenced block 안에 있거나 설명문 뒤에 따라오는 경우도 있으니, 가능한 한 구조화 블록만 복사하는 편이 안전하다.

### 예상과 다른 범위가 export될 때

- 현재 selection 상태를 다시 확인한다.
- Web Copilot의 scope 설정이 `Entire Project`인지 `Current Selection`인지 확인한다.

### 클립보드가 자동으로 안 바뀌는 것 같을 때

- 정상이다.
- 설정 변경만으로는 클립보드가 바뀌지 않는다.
- 복사는 `Copy Brief`, `Copy Prompt`, `Copy Prompt + Brief`를 눌렀을 때만 수행된다.

## 관련 문서

- [MANUAL_QA.md](./MANUAL_QA.md)
- [PIANO_ROLL_WEB_WORKFLOW.md](./PIANO_ROLL_WEB_WORKFLOW.md)
- [DRUM_GRID_WEB_WORKFLOW.md](./DRUM_GRID_WEB_WORKFLOW.md)
- [AI_WORKFLOW.md](./AI_WORKFLOW.md)
