# AGENTS.md

## Purpose
This repository uses a split workflow:
- ChatGPT web handles requirement clarification, design review, diff review, edge-case analysis, and test planning.
- Codex handles implementation, debugging, validation, and final patch shaping inside the repository.

## Source of truth order
1. Current repository state (branch + working tree)
2. Active pull request / commit range / issue
3. User task prompt
4. Review memo or design note from ChatGPT
5. Zip bundle (fallback only)

If these conflict, follow the highest available source and explain the mismatch in your summary.

## Working rules
- Read all provided context before editing code.
- For complex or ambiguous work, plan before coding.
- Keep scope tight. Avoid opportunistic refactors unless they are required to complete the task safely.
- Prefer PR links, commit ranges, and markdown review docs over screenshots or zip-only workflows.
- Do not invent build, test, lint, or migration commands. Discover them from the repository (`package.json`, `pyproject.toml`, `Makefile`, `justfile`, `README`, CI config, etc.) and report what you found.
- Never commit or print secrets, tokens, or PII.
- If behavior, API shape, config, or developer workflow changes, update docs or PR notes in the same task.

## Required handoff inputs
Expect one or more of:
- PR link or commit range
- issue link
- review memo (`review.md`)
- design note (`design.md`)
- test checklist
- risk register
- zip fallback

Read these before coding. If a memo marks something as REQUIRED, treat it as in-scope unless repository reality makes it impossible or unsafe.

## Execution loop
1. Restate the goal briefly and identify the likely files or subsystems.
2. For non-trivial work, produce a short plan before editing.
3. Implement the smallest high-confidence change set that satisfies the goal.
4. Run the narrowest relevant verification first, then broader checks as needed.
5. Summarize:
   - files changed
   - commands run
   - results or failures
   - remaining risks
   - suggested follow-ups

## Definition of done
A task is not done until:
- requested behavior is implemented or the bug is fixed
- relevant tests pass, or blocked/unrun tests are explicitly called out
- no new lint, type, or build failures are introduced by the change
- user-visible or workflow-visible changes have corresponding docs or notes
- the final summary includes concrete verification evidence

## Review guidelines
Treat the following as high-priority findings:
- auth/authz regressions
- security vulnerabilities or secret leakage
- PII logging
- data corruption or migration risk
- missing tests for changed behavior
- CI failures or broken developer workflows
- public API or UX changes without docs

## File map
- Workflow details: `docs/AI_WORKFLOW.md`
- Review memo template: `docs/templates/chatgpt_review_memo.template.md`
- Codex task handoff template: `docs/templates/codex_task_handoff.template.md`
- Execution-plan template: `docs/templates/PLANS.template.md`
