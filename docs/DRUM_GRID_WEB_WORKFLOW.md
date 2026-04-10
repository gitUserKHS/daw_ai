# Drum Grid Web Workflow

## 목적

Drum Grid clip과 현재 kit context를 ChatGPT 웹으로 보내고,
새 비트 / 변주 / sparse groove / fill / hats 아이디어를 다시 현재 drum clip에 적용한다.

## Export 포맷

- `MAGDA_DRUM_PATTERN_BRIEF_V1`

포함 정보:
- clip id / track id / name
- length_beats / step_resolution / note_count
- pads[] with note/name/current hits
- goal

## Import 포맷

- `MAGDA_DRUM_PATTERN_V1`

기본 shape:

```json
{
  "format": "MAGDA_DRUM_PATTERN_V1",
  "description": "short label",
  "mode": "replace",
  "step_resolution": 0.25,
  "pads": [
    {"name": "Kick", "note": 36, "hits": [0, 4, 8, 12], "velocity": 110, "length_beats": 0.25}
  ]
}
```

## UI 흐름

1. Drum Grid clip 선택
2. 상단 WEB strip에서 preset 선택
3. 필요하면 goal 입력
4. `Copy Brief` 또는 `Copy Prompt`
5. ChatGPT 웹에서 JSON 생성
6. `Paste Web`으로 현재 drum clip에 적용

## preset 예시

- New Beat
- Variation
- Sparse Groove
- Transition Fill
- Interesting Hats
- Follow User Prompt
