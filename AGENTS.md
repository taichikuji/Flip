# Flip repository instructions

## Commits

- Use Conventional Commits in English: `type(scope): imperative summary`. Keep unrelated changes out of the commit. Preserve real contributor attribution; do not add automatic tool attribution.
- For maintainer-authorized changes, use the GitHub-generated noreply address for `taichikuji` as both author and committer. Set Git identity per repository or per commit, never globally. Inspect outgoing local commits before pushing. In GitHub, verify that both roles are linked to `taichikuji`. The display name does not need to match the handle. Never rewrite shared history without explicit approval.

## Privacy

- Use public handles where attribution is needed. Keep personal contact details, account identifiers, local paths that identify people, and secrets out of public code, documentation, screenshots, example logs, and release assets. Check changed files and release contents before publishing. Preserve upstream license notices.

## Authorized pushes and releases

- When the maintainer asks you to push or publish, missing local Git credentials are not a reason to stop. Use the authenticated GitHub connector where it supports the action, or the signed-in GitHub browser for release creation and asset uploads. Verify the resulting commit or tag and any uploaded asset in GitHub. Report a blocker only after checking the available authorized routes. Do not push, tag, or publish beyond what the maintainer requested.
## Potential blockers

1. Investigate potential blockers yourself. Check the exact file, build or
   release, and compare it with the last published version when relevant.
2. If you cannot confirm a blocker, say what you checked and what remains
   unknown, then continue with the authorized action. Do not turn missing
   evidence into a veto, ask the maintainer to repeat your investigation,
   or silently drop a component.
3. If concrete evidence later shows a problem, identify the affected item
   and fix or remove only that item as authorized. Otherwise leave it in
   place. Earlier decisions carry forward for unchanged components; actual
   restrictions still apply.

## Project and documentation

- Target the original Powkiddy V90. The installed image works offline;
  users should not have to download runtime files. User-supplied ROMs and
  BIOS files are the normal exceptions. Never ship private test fixtures,
  personal ROM dumps or personal BIOS files. Preserve upstream notices.
- Publish requested development images as GitHub prereleases and stable
  versions as normal GitHub releases. Do not substitute a direct attachment
  or a smaller build for the requested image.
- Keep one source of truth per topic. Start from the documentation map in
  [README.md](README.md). Put open work in [checklist.md](checklist.md),
  commands in the relevant guide, and measured results in [TESTING.md](docs/TESTING.md)
  or the linked experiment. Label results by build and distinguish hardware
  observations from host or QEMU tests. Historical notes are not release gates.
