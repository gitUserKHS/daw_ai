# Piano Roll Web Workflow

## 목적

Piano Roll에서 선택한 MIDI clip을 ChatGPT 웹으로 보내고,
멜로디 변형 / 카운터 멜로디 / 코드 보강 / 베이스 재작성 결과를 다시 현재 clip에 적용한다.

## Export 포맷

- `MAGDA_MIDI_CLIP_BRIEF_V1`

포함 정보:
- clip id / track id / name
- length_beats / length_bars / start_bar
- note_count / chord_count / density / pitch_classes
- notes[] / chords[]
- goal

## Import 포맷

- `MAGDA_MIDI_CLIP_V1`

기본 shape:

```json
{
  "format": "MAGDA_MIDI_CLIP_V1",
  "description": "short label",
  "mode": "replace",
  "notes": [
    {"note": 60, "beat": 0, "len": 1, "velocity": 100}
  ],
  "chords": [
    {"symbol": "Dm7", "beat": 0, "len": 4}
  ]
}
```

## UI 흐름

1. Piano Roll에서 clip 선택
2. 상단 WEB strip에서 preset 선택
3. 필요하면 goal 입력
4. `Copy Brief` 또는 `Copy Prompt`
5. ChatGPT 웹에서 JSON 생성
6. `Paste Web`으로 현재 clip에 적용

## preset 예시

- Melody Variation
- Counter Melody
- Harmonize / Chord Support
- Bassline Rewrite
- Humanized Phrase
- Follow User Prompt
