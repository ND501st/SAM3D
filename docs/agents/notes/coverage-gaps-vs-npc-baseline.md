# helper_coverage: a new gap may be the NPC row improving

When `helper_coverage` shows new gaps after a crew behaviour change, compare each mission's rows with the committed
report (`git show HEAD:docs/crew/generated/helper_coverage.md`), not only the Gaps list. A gap means "the player row is
worse than the NPC row", and the NPC row moves too. In the emission-regime work (Oct 2026) two raids gained gaps only
because the NPC crew started launching where it never had before; no player seat did worse than at HEAD.

**Why:** chasing those as regressions wastes hours; the real regressions are the rows where the player got worse.

**How to apply:** for each new gap, check the player row against HEAD's player row first, and trace
(`helper_coverage data - 900 <mission>:<seat> --trace --debrief`) only the seats that got worse.
