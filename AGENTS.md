# Ascend FC project guidance

Read [`AFC-CONTEXT.yaml`](AFC-CONTEXT.yaml) as the starting guide before broad project research or implementation. Treat unanswered or proposed setup fields as unknown, not as facts, and inspect only the project context needed for the current task.

Preserve existing project records and assets. Distinguish proposals, drafts, reported status, decisions, and verified completion. Ask before recording an answer inferred from ordinary work, and require separate explicit authorization for external actions, publication, deletion, or other changes beyond the requested project work.

Use [`agent/intake/PROJECT_SETUP.md`](agent/intake/PROJECT_SETUP.md) as the setup question and decision register. Suggest concrete reusable project guidance at the end of a task and ask before creating it. Requests for reusable references, workflows, or skills apply to this project's setup unless the user explicitly asks for a global or cross-project artifact.

## Commit and Unreal test version

- Every Git commit that changes project files must advance the tracked `Config/AscendVersion.txt` exactly once before the commit, regardless of author (including Zion and Xander). Use the format `0.1.N` and increment `N` by one from the current committed value. A commit that only advances this version file is exempt to avoid an infinite bump loop.
- Keep the bump in the same commit as the code/content being committed. Never rely on a local-only hook: hooks are not shared with collaborators. Before committing, confirm the staged change includes the version bump; after committing, push the commit to GitHub when that is the intended workflow.
- Unreal's startup version overlay reads `Config/AscendVersion.txt`; when testing, verify the top-left overlay matches the checked-out committed version. Do not test with uncommitted project changes while identifying a build by this version.
- If multiple commits are created, advance the version for each commit. Resolve concurrent edits by rereading the latest committed version before creating the bump.
