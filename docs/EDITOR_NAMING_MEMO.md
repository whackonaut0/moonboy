# Naming record — the Moon Studio executable name and the rename boundary

**Record updated 2026-12-19 (UTC), Round 27. This file replaces the former options memo.**

Editor context (2026-12-22 UTC): Moon Studio is retired as the product plan; the Director's editor
family and roadmap are in `docs/EDITORS.md`. The naming record below is kept as history; the
`moonstudio/` tree and its name are unchanged.

**Update (2026-12-26 UTC, Round 34 Order 1):** the old first-pass editor target
`moonstudio_legacy` was retired under the Director's Option B ruling (`docs/LEGACY_ENGINE_MEMO.md`).
The product target `moonstudio` is unchanged.

## The ruling

On 2026-12-19 (UTC) the Director ruled that the editor is named **Moon Studio** and nothing else.
In his words: "all of those names have been renamed to 'Moon Studio' I want everything changed to
reflect this. I want NO trace of [the former names] anywhere. only 'Moon Studio'."

The previous options memo (Round 18) asked what the shipped executable should be called and where
the rename should stop. That question is closed: Pass 2b is the full sweep. No option remains open.

## What the rename covers

- Product name: **Moon Studio** in the window title, splash, --version line, tooltips, status bar,
  generated project headers, export banners, README, MANUAL and every doc and PDF.
- Shipped binaries: `Moon Studio.exe` on Windows and `moon-studio` on Linux. The CMake target is
  `moonstudio` and sets `OUTPUT_NAME` to those names.
- Source tree: folder `moonstudio/`, source `moonstudio.c`, old first-pass editor
  `moonstudio_legacy.c` with target `moonstudio_legacy`, library `moonstudio_ui`, option
  `MB_BUILD_MOONSTUDIO`, all C symbols, scripts and tools.
- File format: project extension `.moonstudio`, world sidecar beside it (`.moonstudio.world`),
  and the world/room header `moonstudio|1`.
- Legacy compatibility: the loaders still open projects made before the rename, including the
  old extension and old header. Those literals sit beside
  `/* legacy compat: pre-rename ... */` comments in the code, and the one test that builds such a
  file is `tools/check_moonstudio_legacy_compat.sh`.
- Historical text in the docs, handoff pages and CHANGELOG was rewritten with the tree, so the
  tree contains no old name.
