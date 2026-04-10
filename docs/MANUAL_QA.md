# Manual QA Checklist

User guide (Korean): `docs/USER_MANUAL_KO.md`

## Web Copilot panel

### Clipboard safety
- Open the Web Copilot panel.
- Change brief type, prompt type, scope, goal, and current selection.
- Confirm the system clipboard does **not** change until `Copy Brief`, `Copy Prompt`, or `Copy Prompt + Brief` is clicked.

### Export preview sync
- Change scope between `Entire Project`, `Current Selection`, `Selected Tracks`, `Selected Clips`, and `Selected Bars`.
- Change the goal hint text.
- Confirm the export preview updates immediately.
- Confirm the prompt preview also updates and includes the current brief content.

### Import detect / validate / apply
- Paste a valid `MAGDA_COMPACT_V1` block.
- Click `Detect Format`, then `Validate`.
- Confirm preview shows format, target tracks, counts, actions, and warnings.
- Click `Apply` and confirm results appear.

### JSON import
- Paste a valid `MAGDA_IMPORT_JSON_V1` payload.
- Confirm `Detect Format` reports JSON.
- Confirm `Validate` succeeds and preview shows converted actions.
- Test `Overwrite overlapping clips` on a clip range that already contains material.

### Destructive apply guard
- Paste `MAGDA_DSL_V1` or a payload that includes destructive actions.
- Confirm apply is blocked unless `Allow destructive apply` is enabled.

## Step Sequencer web bridge

### Copy Brief / Copy Prompt
- Open a track with a Step Sequencer.
- Enter a short intent in the prompt field.
- Click `Copy Brief` and confirm the clipboard contains `MAGDA_STEP_PATTERN_BRIEF_V1` JSON.
- Change the web preset and click `Copy Prompt`.
- Confirm the clipboard now contains a prompt that mentions `MAGDA_STEP_PATTERN_V1` and the current step count.

### Paste Web
- Put a valid `MAGDA_STEP_PATTERN_V1` JSON payload on the clipboard.
- Click `Paste Web`.
- Confirm the pattern updates in the sequencer and the result display shows the imported description.
- Repeat with a shorter steps array and confirm the import still works while showing a warning-style message.

## Piano Roll web bridge

### Copy Brief / Copy Prompt
- Open a MIDI clip in Piano Roll.
- Choose a preset such as `Melody Variation` or `Counter Melody`.
- Click `Copy Brief` and confirm the clipboard contains `MAGDA_MIDI_CLIP_BRIEF_V1` JSON.
- Click `Copy Prompt` and confirm the clipboard now contains a prompt that mentions `MAGDA_MIDI_CLIP_V1`.

### Paste Web
- Put a valid `MAGDA_MIDI_CLIP_V1` JSON payload on the clipboard.
- Click `Paste Web`.
- Confirm notes and optional chord annotations appear in the current clip.
- Repeat with `mode: append` and confirm existing notes remain.

## Drum Grid web bridge

### Copy Brief / Copy Prompt
- Open a Drum Grid MIDI clip.
- Choose a preset such as `Variation` or `Transition Fill`.
- Click `Copy Brief` and confirm the clipboard contains `MAGDA_DRUM_PATTERN_BRIEF_V1` JSON.
- Click `Copy Prompt` and confirm the clipboard now contains a prompt that mentions `MAGDA_DRUM_PATTERN_V1`.

### Paste Web
- Put a valid `MAGDA_DRUM_PATTERN_V1` JSON payload on the clipboard.
- Click `Paste Web`.
- Confirm drum hits update in the current clip.
- Repeat with prose + fenced markdown + later fenced JSON to confirm mixed-output robustness.
