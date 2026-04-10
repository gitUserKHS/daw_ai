# Review Memo

## Source
- Repository: current workspace root
- PR / commit range: `86e8e89a50d285911105dca11012934305893314`
- Issue: N/A
- Reviewer: `gpt-5.4` (Codex subagent, ChatGPT-web review role)
- Date: 2026-04-10

## Goal
Assess whether the packaged Web Copilot MVP snapshot on `main` is ready to merge or release with the current clipboard, prompt-preview, and import-parser behavior changes.

## Acceptance criteria
- Clipboard contents change only on explicit copy actions, not on panel open, project change, or selection change.
- Prompt preview stays aligned with the currently selected brief, scope, and goal so the visible prompt matches the outbound workflow.
- Import parsing reliably finds the executable MAGDA payload inside ChatGPT-style mixed output, including explanatory prose and multiple fenced blocks.
- Relevant regression coverage is actually executed in a buildable checkout, or equivalent verification evidence is attached.

## Design assessment
The direction is correct: separating preview refresh from clipboard copy is the right UX fix, and the parser changes are sensible for real ChatGPT output patterns. The main remaining gap is verification in a runnable environment.

## REQUIRED changes
1. Fix prompt preview so it actually reflects the selected brief content and current scope or goal.
   - Reason: preview that omits the brief does not reflect the outbound workflow and hides the effect of brief-source and scope changes.
   - Affected files or subsystems: `WebCopilotPanelContent`
   - Risk if skipped: users may trust a misleading preview and send or apply the wrong content.
2. Obtain real verification from a complete checkout before calling this ready.
   - Reason: the current packaged snapshot cannot configure tests because required `third_party` contents are missing.
   - Affected files or subsystems: build and test environment
   - Risk if skipped: parser and import-path changes remain unverified before release.

## RECOMMENDED changes
1. Add a short manual QA note for the Web Copilot panel covering clipboard non-overwrite, scope or goal refresh, and preview or apply flow.
   - Reason: low-effort coverage for the UI behavior this patch changes.
   - Expected payoff: faster regression checks while the build environment is incomplete.
2. Extend parser regressions to cover a valid JSON or DSL payload in a later fenced block.
   - Reason: this is a likely real-world model output shape.
   - Expected payoff: better coverage for mixed-output ChatGPT responses.

## Missing tests
- [ ] UI manual regression for opening the panel or changing selection without overwriting clipboard
- [ ] UI manual regression for prompt preview updating when scope, goal, or brief source changes
- [ ] Executed parser regressions in a complete checkout with submodules and dependencies present
- [ ] Mixed-output test case for later JSON or DSL fenced payloads

## Risk notes
- Rollout risk: Medium. Clipboard behavior is safer, but parser or import behavior still affects executable project changes.
- Backward compatibility: Low externally, medium in workflow terms because preview trust matters.
- Security / privacy: Low direct security risk; clipboard overwrites are a privacy and UX concern and should remain explicitly user-triggered.
- Migration / data risk: Medium-low. Import apply can create, modify, or delete project content, so parser mis-detection remains the main concern.

## Rollback plan
Revert the Web Copilot panel and parser changes together, or disable the Web Copilot panel in the packaged snapshot until the preview-sync fix and runnable verification are complete.

## Merge recommendation
- Status: Needs changes
- Notes: Not ready as-is without a prompt-preview fix and runnable verification.

## Codex follow-up
- Prompt preview was updated locally to show the current prompt plus the selected brief, so scope, goal, and brief-source changes now affect the visible preview.
- Prompt copy actions now update the clipboard only and keep the preview aligned with current settings.
- Parser regression coverage was extended locally for later fenced JSON and DSL payloads.
- Runnable verification is still blocked in this packaged workspace because `third_party/tracktion_engine` is incomplete and `juce_add_module` cannot be resolved during CMake configure.
