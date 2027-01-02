# Ascend FC project guidance

Read [`AFC-CONTEXT.yaml`](AFC-CONTEXT.yaml) as the starting guide before broad project research or implementation. Treat unanswered or proposed setup fields as unknown, not as facts, and inspect only the project context needed for the current task.

Preserve existing project records and assets. Distinguish proposals, drafts, reported status, decisions, and verified completion. Ask before recording an answer inferred from ordinary work, and require separate explicit authorization for external actions, publication, deletion, or other changes beyond the requested project work.

Use [`agent/intake/PROJECT_SETUP.md`](agent/intake/PROJECT_SETUP.md) as the setup question and decision register. Suggest concrete reusable project guidance at the end of a task and ask before creating it. Requests for reusable references, workflows, or skills apply to this project's setup unless the user explicitly asks for a global or cross-project artifact.

## Required finish workflow for every iteration

Unless explicitly instructed otherwise, commit and push every completed project change immediately to the current GitHub branch. This is standing authorization for code, assets, configuration, context, guidance and setup changes by Zion or Zander. Do not wait for a reminder or publish unrelated edits.

1. Review and stage only intended files and inspect the staged diff. Preserve unrelated edits.
2. From the project root run `python3 agent/finish.py "Imperative commit subject"` ([workflow](agent/finish.py)). This replaces a manual bump, commit and push. On Mac or Windows it increments [the test version](Config/AscendVersion.txt) once from HEAD, cleans and recompiles AscendFCEditor Development, checks the sole module and its embedded label, commits and pushes to origin, and verifies the remote. Keep the project editor closed during rebuilds. Set AFC_UE_ROOT for a nonstandard Unreal installation.
3. Fix failures and retry. A failed build retry reuses the staged bump. If only push failed, resolve the push and verify the same commit without another bump or force push. Rebuild if source changes.
4. Only report ready after a successful clean rebuild, no stale editor module or running old session, a clean checkout and matching GitHub tip. Report branch, commit and game version. The top-left HUD stays visible during Play; distinguish binary checks from visual verification. Preserve assets, saves and Git history.
