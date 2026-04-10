# Manual QA Checklist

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
