# Flip repository instructions

## Commits

- Use Conventional Commits in English: `type(scope): imperative summary`. Keep unrelated changes out of the commit. Preserve real contributor attribution; do not add automatic tool attribution.
- For maintainer-authorized changes, use the GitHub-generated noreply address for `taichikuji` as both author and committer. Set Git identity per repository or per commit, never globally. Inspect outgoing local commits before pushing. In GitHub, verify that both roles are linked to `taichikuji`. The display name does not need to match the handle. Never rewrite shared history without explicit approval.

## Privacy

- Use public handles where attribution is needed. Keep personal contact details, account identifiers, local paths that identify people, and secrets out of public code, documentation, screenshots, example logs, and release assets. Check changed files and release contents before publishing. Preserve upstream license notices.

## Authorized pushes and releases

- When the maintainer asks you to push or publish, missing local Git credentials are not a reason to stop. Use the authenticated GitHub connector where it supports the action, or the signed-in GitHub browser for release creation and asset uploads. Verify the resulting commit or tag and any uploaded asset in GitHub. Report a blocker only after checking the available authorized routes. Do not push, tag, or publish beyond what the maintainer requested.
## Project and documentation

- Target the original Powkiddy V90. The installed image works offline;
  users should not have to download runtime files. User-supplied ROMs and
  BIOS files are the normal exceptions. Never ship private test fixtures,
  personal ROM dumps or personal BIOS files. Preserve upstream notices.
- **Canonical core bundle:** the 68 cores in `v1.0.0` are the maintainer-reviewed
  baseline. XRick and REminiscence are intentionally excluded from public images.
  For Flip-only changes, extract the 68 cores, metadata and notices from the
  checksum-verified v1.0.0 image and compare every core hash against the
  [stable binary manifest](docs/release-audit/v1.0.0/Flip-v90-v1.0.0.img.binaries).
  Do not rebuild, replace or reopen the completed review of unchanged cores.
  A different hash is a core change: discard it unless explicitly requested.
  If concrete new evidence changes an earlier decision, ask the maintainer
  before changing the bundle. Keep upstream source access and notices intact.
- Publish requested development images as GitHub prereleases and stable
  versions as normal GitHub releases. Do not substitute a direct attachment
  or a smaller build for the requested image. A temporary hardware-test
  prerelease does not require the physical tests it is intended to enable.
  Do not turn optional experiments or historical results into release gates.
- Keep one source of truth per topic. Start from the documentation map in
  [README.md](README.md). Put open work in [checklist.md](checklist.md),
  commands in the relevant guide, and measured results in [TESTING.md](docs/TESTING.md)
  or the linked experiment. Label results by build and distinguish hardware
  observations from host or QEMU tests. Historical notes are not release gates.
