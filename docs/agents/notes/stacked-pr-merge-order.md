# Stacked PRs: retarget before deleting the base

When merging stacked PRs, run `gh pr edit <next> --base main` **before** `gh pr merge <n> --merge --delete-branch`.
GitHub did not retarget the next PR by itself: deleting PR #1's branch closed PR #2 (2 Oct 2026). Recovery: push the
old head sha back to the branch name, `gh pr reopen`, `gh pr edit --base main`, then delete the branch again.

**Why:** a PR whose base branch is deleted is closed and can't be reopened until the base exists again.

**How to apply:** every stacked-PR merge in this repo (merge commits, not squash).
