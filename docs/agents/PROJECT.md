# SAM3D project guide

## Starting a task

Read the root [shared instructions](../../AGENTS.md), then the first section of [the handoff](../HANDOFF.md). Use [the roadmap](../DEVELOPMENT_ROADMAP.md) for current scope. The dated history in the handoff describes earlier builds. Check the actual branch and working files before treating a historical entry as current.

| Question | Primary record |
|---|---|
| Which decisions have been adopted? | [Briefing](../BRIEFING_2026-10.md) and subsequent decisions in the relevant roadmap section |
| What is implemented? | [Architecture](../ARCHITECTURE.md), the current source and the branch diff |
| Where is the evidence? | [Source register](../SOURCES.md) and [research](../research/) |
| What lessons carry forward? | [Shared notes](notes/README.md) |
| Where is the editor guidance? | [Unreal](../../unreal/README.md) and [interior handoff](../INTERIOR_HANDOFF.md) |

## Working together

By default Claude handles project history, design continuity and editor work. Codex handles repository tooling, documentation, integration and independent review. Either agent can review the other. The owner can change assignments at any time.

Use git worktree list --porcelain to locate every registered checkout, including new ones. Inspect the other checkout with git -C PATH status --short and git -C PATH diff. Check untracked files separately. Ask the current writer for a handoff before editing a busy checkout. Do not reset, clean, switch or stage someone else's work. Branch names alone do not include uncommitted work.

Record the task owner, branch, changed paths, decisions, checks actually performed, blockers and next action at handoff. Keep durable decisions with their source and date. Keep personal notes, raw transcripts, local reference files and machine paths out of Git.
