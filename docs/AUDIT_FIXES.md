# Player experience and build reliability

One issue owner and one reviewer. Give a reviewer a pinned revision, a short reproduction and an observed result. The reference game and the portable checkout can differ in installed assets. Do not label either a playable candidate on the strength of content checks.

## First changes

- Pending menu, mission, lesson and campaign travel draws a status message on the outgoing HUD. Check that the frame is visible before a blocking load, including restart and resume. This does not measure readiness or shorten loading.

- The first tour ends with review and restart choices. Its counter is a position, never a grade. A skip breakdown needs authoritative data distinguishing a skipped page from a demonstration or a repeated visit.
- Menu descriptions avoid development filenames. The developer footer is opt-in with `-SimDevHints`. Long menus now accept the wheel over the list, clickable paging buttons and Page Up or Page Down. Existing selection shortcuts are unchanged.
- At 1280 × 720 the tutorial list shows eight of eleven entries. In a development build with automation tests enabled, run with `-game -windowed -RenderOffscreen -ResX=1280 -ResY=720 -SimMenuTest=<local-output-folder> -SimMenuPick=paging`. The test sends simulated input through the player controller, uses the HUD's actual row bounds and exits without opening a lesson. Expect `Menu paging passed` and the scroll positions 0, 3, 0, 1, 0, 3, 0. Check real pointer delivery separately.
- In the Windows development build the introductory tour displayed its loading message. The help columns and final line fit at 720p. A virtual shadow map warning still overlapped the guide. No campaign resume test was run in this pass.
- The key guide measures two columns and wraps text before drawing. Test at 1280×720, 1920×1080 and 2560×1440 with long view names and Cyrillic. Confirm the right column, final line and neighbouring overlays stay legible.
- Run `bash tools/verify-portable.sh` for offline catalogue, ending, fixture and citation checks. This does not run gameplay or load art.
- Run `python tools/check_player_build.py --installed --log <local-log>` on the reference installation. The strict art check intentionally reports even absent optional packages. A matching package header says nothing about cooking or licensing. Log timings are diagnostic only. They measure the gap from LoadMap completion to the first positive simulation event. A null gap means no such event was observed. Never equate this with time to accepted input.

## Release work remaining

| Order | Work | Evidence to close |
|---|---|---|
| 1 | Select a single campaign lineage, reconcile stacked changes and publish a versioned playing guide | Candidate revision and binary hashes, tested import manifest and updated menu and save descriptions |
| 2 | Save continuity with isolated profiles | Compare a continuous run with a full quit and Continue at the evening save. Check journal, clock, role and duplicate entries. Preserve the original profile. |
| 3 | Loading and restart feedback | Record three launches and three restarts including resume, click to input, peak commit, frame percentiles and failures. Show a truthful stage immediately and clear it on success or error. |
| 4 | Rendering and scenery | Reproduce shadow queue and material warnings, profile each change, check a cooked build. Compare field edge, canopy grid, cabin readability and placeholder art at matched settings. |
| 5 | Help, lessons and accessibility | Check normal, skipped and repeated steps, physical wheel input, wrong-view recovery, menu return and resizing. Test keyboard navigation, subtitle size, contrast, remapping and separate sound levels with a new player. |
| 6 | Dialogue and historical presentation | Listen to flagged English lines, compare subtitles, speaker identity and pacing against recordings. Check story context, dates, translated hints, signage, credits and provenance. |
| 7 | Build distribution | Review plugin startup errors and dependencies. Check linked art ownership, storage, manifests, attribution, clean installs, offline fallback and packaged startup. Never clean shared directories through junctions. |
| 8 | Longer validation | Separate simulation and UI changes. Compare helper reports by case, validate disconnect and reconnect in isolated sessions, and observe a complete human playthrough. |

## Second machine

Use a clean Git worktree at the same revision. Set `GIT_LFS_SKIP_SMUDGE=1` for checkout if local media are unnecessary. Run the portable script from that worktree and compare its revision with the reference before interpreting the result. Report the OS, architecture, revision, command result and exclusions. A streamed Windows session runs on Windows. Keep personal saves, host paths, private notes and local logs outside the repository.
