# Shared project notes

Durable lessons for every agent working on SAM3D (Claude Code, Codex and others), one lesson per file. Read the list
before starting work; add a note when a lesson will help future work, and link it here.

Rules: project knowledge only. This repository is public, so no machine, account, path or other private setup details.
Status belongs in `docs/HANDOFF.md` and `docs/DEVELOPMENT_ROADMAP.md`, rules for every task in `AGENTS.md`.

| Note | Lesson |
|---|---|
| [worktree-storage.md](worktree-storage.md) | Check ignored files, sparse paths, local art and saved campaigns before retiring a checkout |
| [report-clocks.md](report-clocks.md) | Check observation, transmission, arrival and expiry at the actual receiving seat |
| [air-motion-replay.md](air-motion-replay.md) | Compare the same seed with motion enabled and disabled, then check launch and loss endpoints against aircraft tracks |
| [stacked-pr-merge-order.md](stacked-pr-merge-order.md) | Retarget the next stacked PR to `main` before deleting a merged base branch |
| [header-check-before-full-build.md](header-check-before-full-build.md) | Build `simcore_header_check` first after header edits |
| [coverage-gaps-vs-npc-baseline.md](coverage-gaps-vs-npc-baseline.md) | A new `helper_coverage` gap may be the NPC row improving; compare with HEAD's rows |
| [written-sources-over-game-art.md](written-sources-over-game-art.md) | Settle written-source vs game-material conflicts for the written source; note both |
| [capture-evidence.md](capture-evidence.md) | Check the accepted photos and compare lighting changes in matched views |
| [cold-war-period-not-modern.md](cold-war-period-not-modern.md) | Tactics, weapons and C2 as of 1985; later wars only as flagged hindsight |
| [play-art.md](play-art.md) | Check local imports and compiled crew variants in the running checkout |
| [fleet-geometry-review.md](fleet-geometry-review.md) | Check likeness separately from load, shading and motion |
| [field-ground.md](field-ground.md) | Check crew and kit against rendered ground on a slope during an actual halt |
| [flight-weapon-handoff.md](flight-weapon-handoff.md) | Preserve the flight equipment decision across replay, played raids and recorder checks |
| [campaign-stock-replay.md](campaign-stock-replay.md) | Record depot withdrawals once, at the campaign boundary, and replay with the saved theatre |
| [air-picture-motion.md](air-picture-motion.md) | Keep the velocity baseline independent of the latest display fix when merging several sensors |
| [clutter-ring-lighting.md](clutter-ring-lighting.md) | Measure the indirect lighting cost of transient grass and reeds |
| [ground-order-clock.md](ground-order-clock.md) | Check vehicle continuity at hour boundaries and replay histories in their original mode |
