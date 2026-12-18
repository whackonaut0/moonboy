# Options memo — the Moonside Editor executable name and the rename boundary

**For the Director. Sent at the top of Round 18, before any rename work. Nothing in this memo has been built.**

## The question

Order 2 (Round 18) says the user-facing executable is renamed from the Apollo-era name to
Moonside Editor, and that the exact naming (for example `Moonside.exe` vs `MoonsideEditor.exe` vs
lowercase `moonside`, per platform) and the exact rename boundary come back as a memo first. What
should the shipped binary be called on each platform, and where does the rename stop?

The current state: the editor builds as `apollo2` (`apollo2.exe` on Windows), but the package
scripts copy it to `Apollo.exe` on Windows and `apollo2` on Linux — so the shipped name today is
`Apollo.exe`, which already contradicts the name the Director ruled on 2026-12-16. The window
title already says "Moonside Editor".

## The options

1. **`Moonside Editor.exe` (Windows) and `moonside-editor` (Linux).** The executable carries the
   product name exactly as it is written in the title bar, the manual and the desktop. The space
   is normal for Windows applications; Linux names never take spaces, so the Linux file is the
   lower-case hyphen form. The desktop entry still shows "Moonside Editor".
2. **`Moonside.exe` (Windows) and `moonside` (Linux).** Short to type and to quote in scripts.
   It drops the word "Editor" from the binary, so a folder holding `Moonboy` files and a
   `Moonside` executable does not itself say which is the editor and which is the console family.
3. **`MoonsideEditor.exe` (Windows) and `moonside-editor` (Linux).** No space anywhere, so shell
   commands never need quotes. It is not the name the Director ruled or that the docs print; the
   CamelCase form would have to be taught.

## Recommendation

**Option 1.** The Director's ruling names the product "Moonside Editor". A first-time creator who
opens the download folder should see that exact name. The quoting cost is paid once, in the
packaging scripts and tests, by the implementer — it is not a cost the creator ever meets.

## The rename boundary proposed

**Changes (user-facing only):**
- The executable file name on each platform: `Moonside Editor.exe` / `moonside-editor`. In CMake,
  the target stays `apollo2` and gets `OUTPUT_NAME` set; no source file is renamed.
- Packaging scripts and bundle readme (`tools/package_all.sh`, `tools/package_windows.sh`,
  `tools/bundle_readme.txt`), shortcuts and `.desktop` entries where present.
- Documentation that names the executable (README, MANUAL, NEWCOMER, BUILD, DAY_ONE_CARD,
  handoff pages, and the PDFs generated from them).
- Scripts, tests and CI that call the built binary.

**Stays frozen until a separate Pass 2b order:**
- The source folder `apollo/`, the CMake target name `apollo2`, all C symbols and file names
  (`apollo2.c`, `apollo_export`, `apollo_ui`), `engine2.lua` / `engine2_data.c`.
- File formats and their extensions (`.moon`, `.moon.world`, `.apollo`, `-art/`, `-cart/`), unit
  and environment variable names, and anything inside saved projects.
- The old first-pass editor target `apollo` — it is not the product and is not renamed here.

## Cost of deciding wrong

If the Director picks another option, the change is a mechanical rename of one output name and the
same short list of user-facing references; no format, source identifier or project changes either
way, so nothing a creator made can break. The cost is one extra sweep of docs and packaging tests
by the implementer, and a second name for the same program in the meantime. Not deciding leaves
`Apollo.exe` shipping under the Moonside Editor name, which the docs already contradict.

---

**Addendum 2026-12-18 (UTC):** the Director is considering "Moon Studio" as the eventual
user-facing editor name. See `docs/LEDGER_NAMING_ADDENDUM.md` for the assessment. Awaiting
Director ruling; nothing renamed.
