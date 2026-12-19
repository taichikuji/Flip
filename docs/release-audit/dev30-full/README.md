# dev30 70-core licensing review

This public branch contains the audit report, exact-image inventories, source-status table and checksums for the image attached to the existing `v0.0.1-dev.30` prerelease. It is an audit publication, not a v1 release approval.

The live release asset is `Flip-v90-dev30.img.xz`, SHA-256 `90ae8d370e5fba5d376cfae8c0501d15d98c3383f79352976aef24a661b315ee`; it contains 70 cores. The image and prerelease were not changed.

## Source archives not attached

Two source-input archives were prepared locally, with these SHA-256 values:

- `Flip-v90-v1-core-source-inputs.tar.gz`: `c4fa6498831a5341de2119ba2bf74ce6983ef00bbbe225e09abf4ef7390e2fac`
- `Flip-v90-dev30-system-source-archives.tar.gz`: `066b3dae5542495432e94275983f67ad663d31016f2efea97e8aff6a22823d84`

This GitHub connector can publish repository files but does not expose release-asset uploads. These tarballs are therefore **not downloadable from this branch or the prerelease yet**. They are partial source-input sets, not complete corresponding source for dev30 or a v1 candidate. The report lists the remaining source/config/relink gaps and recommends GPL-3.0-or-later for Flip-owned code, pending maintainer confirmation.

Do not treat this audit as approval to ship the 70-core image as v1. The report identifies 28 cores that need removal or rights clarification and requires a rebuilt, source-complete image plus physical V90 acceptance.
