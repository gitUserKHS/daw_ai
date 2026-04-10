# AI Workflow: ChatGPT review + Codex execution

## Goal
Use ChatGPT web to think broadly and Codex to act locally. This workflow separates design review, diff critique, and edge-case discovery from repository-aware implementation and verification.

## Roles

### ChatGPT web
Use for:
- issue framing and acceptance criteria
- design review
- diff review
- identifying edge cases, rollback risks, and missing tests
- producing a short markdown review memo

### Codex
Use for:
- reading and editing code in the repo
- debugging and root-cause analysis
- running build, test, lint, and migration commands
- implementing required changes
- preparing the final patch or PR updates

## Model and surface note
When ChatGPT needs GitHub access inside ChatGPT, use a model or surface that supports Apps/Connectors for that session. Use the Pro model for deep reasoning tasks that do not depend on Apps/Connectors.

## Preferred source of truth
Git and the active PR are canonical. Review memos guide the work but do not override the actual repository state.

## Standard loop
1. Create or locate a branch/PR.
2. Ask ChatGPT to review the issue, PR, or repo context.
3. Save the output as `review.md` or `design.md`.
4. Give Codex the repo context plus the memo.
5. Codex plans, implements, validates, and summarizes.
6. Optional: ask ChatGPT for a second-pass review of the updated PR.
7. Merge only after human acceptance.

## What ChatGPT should output
The review memo should include:
- Goal
- Acceptance criteria
- Design assessment
- REQUIRED changes
- RECOMMENDED changes
- Risk notes
- Missing tests
- Rollback notes
- Merge recommendation

Use explicit `REQUIRED` and `RECOMMENDED` labels so Codex can separate must-fix items from optional follow-ups.

## What Codex must do when it receives a review memo
- Read the memo completely before editing.
- Reconcile memo guidance with the actual repo.
- If the memo conflicts with code reality, explain the mismatch instead of forcing the memo blindly.
- Keep changes scoped to the required items first.
- Validate the change with concrete commands.
- Report evidence, not just conclusions.

## Artifact conventions
Preferred:
- PR link or commit range
- markdown memo (`review.md`, `design.md`)
- checklists and screenshots only as supplemental context

Fallback:
- zip package containing memo, diff excerpts, and screenshots

Avoid using zip as the only source of truth when a PR or branch is available.

## Review loop options

### GitHub-native
- Use `@codex review` on PRs for automated review.
- Use `@codex <task>` for follow-up cloud tasks such as fixing CI failures.

### Local or IDE-driven
- Use `/plan` for ambiguous or multi-step tasks.
- Use a `PLANS.md` file for long-running work.
- If a cloud task produced the patch, apply it locally with `codex apply TASK_ID` and continue testing there.
- Use the review pane or local diff inspection before staging or committing.

## Suggested directory layout
```text
AGENTS.md
docs/AI_WORKFLOW.md
docs/templates/chatgpt_review_memo.template.md
docs/templates/codex_task_handoff.template.md
docs/templates/PLANS.template.md
```

## Handoff examples

### Minimal human-to-ChatGPT request
```text
Review PR #123. Produce a markdown memo with REQUIRED vs RECOMMENDED changes,
missing tests, rollout risks, and a merge recommendation.
```

### Minimal human-to-Codex request
```text
Implement the REQUIRED items from `review.md`. Keep scope minimal. Discover and
run the relevant verification commands in the repo. Summarize files changed,
commands run, results, and remaining risks.
```

## When to use a zip
Use a zip only when:
- PR access is unavailable
- you need to pass a frozen offline review package
- the review spans multiple generated artifacts that are easier to archive together

Even then, include the PR number, branch name, or commit range in the zip metadata or memo.

## Security notes
- Never place secrets in prompts, docs, fixtures, or commits.
- Treat PII exposure, auth regressions, and unsafe migrations as stop-ship issues.

## References
- OpenAI Developers: Custom instructions with AGENTS.md
- OpenAI Developers: Best practices
- OpenAI Developers: Workflows
- OpenAI Developers: Use Codex in GitHub
- OpenAI Developers: Codex CLI reference
- OpenAI Help: Connecting GitHub to ChatGPT
- OpenAI Help: GPT-5.3 and GPT-5.4 in ChatGPT
