# Addendum to the editor naming record — the final name is Moon Studio

**Record updated 2026-12-19 (UTC), Round 27. Pass 2b is complete.**

Editor context (2026-12-22 UTC): Moon Studio is retired as the product plan; the Director's editor
family and roadmap are in `docs/EDITORS.md`. The `moonstudio/` tree keeps its name and builds.

**Update (2026-12-26 UTC, Round 34 Order 1):** the old first-pass editor target
`moonstudio_legacy` was retired under the Director's Option B ruling (`docs/LEGACY_ENGINE_MEMO.md`).
The product target `moonstudio` is unchanged.

## What was decided

The Round 20 addendum (2026-12-18, UTC) considered **"Moon Studio"** as a candidate name for the
editor. On 2026-12-19 (UTC) the Director ruled: the editor is **Moon Studio**, all former names
are renamed, and only "Moon Studio" remains. The ruling supersedes the earlier naming boundary;
Pass 2b did the full sweep.

## What the sweep changed

- Product name everywhere: window title, splash, tooltips, generated headers, export banners,
  docs, generated PDFs and handoff pages.
- Source tree: folder `moonstudio/`, target `moonstudio` (output `Moon Studio.exe` on Windows,
  `moon-studio` on Linux), old first-pass editor target `moonstudio_legacy`, library
  `moonstudio_ui`, all symbols and tools, and option `MB_BUILD_MOONSTUDIO`.
- Format: extension `.moonstudio`, sidecar beside it, and the world/room header `moonstudio|1`.
- Legacy compatibility: the loaders accept pre-rename project paths and the old header, marked
  with `/* legacy compat ... */` comments; one test opens and exports such a file.
- Historical text in the docs and CHANGELOG was rewritten so the tree contains no old name.

No option from the Round 18 memo remains open. `docs/EDITOR_NAMING_MEMO.md` holds the record.
