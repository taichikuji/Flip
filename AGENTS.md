# Flip repository instructions

## Commits

- Use Conventional Commits in English: `type(scope): imperative summary`. Keep unrelated changes out of the commit. Preserve real contributor attribution; do not add automatic tool attribution.
- For maintainer-authorized changes, use the GitHub-generated noreply address for `taichikuji` as both author and committer. Set Git identity per repository or per commit, never globally. Inspect outgoing local commits before pushing. In GitHub, verify that both roles are linked to `taichikuji`. The display name does not need to match the handle. Never rewrite shared history without explicit approval.

## Privacy

- Use public handles where attribution is needed. Keep personal contact details, account identifiers, local paths that identify people, and secrets out of public code, documentation, screenshots, example logs, and release assets. Check changed files and release contents before publishing. Preserve upstream license notices.

## Authorized pushes and releases

- When the maintainer asks you to push or publish, missing local Git credentials are not a reason to stop. Use the authenticated GitHub connector where it supports the action, or the signed-in GitHub browser for release creation and asset uploads. Verify the resulting commit or tag and any uploaded asset in GitHub. Report a blocker only after checking the available authorized routes. Do not push, tag, or publish beyond what the maintainer requested.
- Compare bundled cores and firmware against the last published release by checksum. If the bundle is unchanged, carry the prior release decision forward and test what changed; do not reopen the same discussion or silently drop cores. If the bundle changed, verify and describe the exact difference before raising any new blocker. Keep private test fixtures, personal ROM dumps, and personal BIOS files out of releases.
