# 0661. Only a person merges to `main`

- **Status** Accepted 2026-12-29, the user's rule: "Make it a pull request on GitHub, from now on only human can press
  merge to main."
- **Supersedes** the first half of [ADR 0019](0019-agents-push-main-and-update-workshop.md), agents pushing `main`. Its
  second half stays: agents update the project's Workshop items.
- **Scope** Every agent, every branch, any size of change. AGENTS.md rule 5.

## Context

Since 28 October agents were allowed to push `main` themselves once the tests passed. The RTX package on the Workshop
follows `main`, so such a push went out to every subscriber, whether or not a person had looked at the change.

## Decision

1. **A change goes to GitHub as a pull request.** The agent works on a branch of its own, pushes that branch and opens the
   pull request. Its text says what changes for the player, what was tested and what was not.
2. **A person merges it.** An agent never pushes `main`, never merges a pull request and never turns on auto-merge, also
   not with green tests, for a document or for a correction of its own.
3. **The merge is the release.** A merge on GitHub starts nothing by itself. Afterwards an agent brings the main checkout up
   to date (`git merge --ff-only origin/main`), and its hook uploads the package.
4. **Tags and force pushes still need asking.** A branch for a pull request no longer does.

## Consequences

- What reaches players has been seen by a person first.
- A pull request is public from its first push, its branch and its large files too. The rules on names, paths and content
  (AGENTS.md rules 6, 7 and 10) hold before the push, not before the merge.
- A correction that players wait for waits for a person as well.
