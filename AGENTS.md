# Flip repository instructions

## Commits

- Use Conventional Commits in English: `type(scope): imperative summary` (for example, `fix(storage): preserve DATA on first boot`). Keep unrelated changes out of the commit.
- For maintainer-authorized changes, use `taichikuji <48720361+taichikuji@users.noreply.github.com>` for both author and committer. Set it per repository or per commit, never globally. Do not inherit the environment's default name or personal email, or add automatic tool attribution trailers. Preserve real contributor attribution.
- Inspect every outgoing commit with `git log --format=fuller origin/main..HEAD`. If the approved identity cannot be used, do not push with defaults. Never rewrite shared history to fix attribution without explicit approval.
