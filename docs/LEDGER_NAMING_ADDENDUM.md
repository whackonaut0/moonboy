# Addendum to the editor naming memo — "Moon Studio"

**For the Director. Sent 2026-12-18 (UTC), Round 20 Order 3. Nothing is renamed. Pass 2 identifiers
stay frozen.**
This is one addendum to `docs/EDITOR_NAMING_MEMO.md` (the Round 18 options memo on the executable
name and the rename boundary); the existing options and their recommendation are not changed.

## The question

The Director is considering **"Moon Studio"** as the eventual user-facing editor name. Should the
shipped name be Moon Studio instead of the options already in the naming memo, and what does that
touch?

The current state is unchanged from the naming memo: the executable builds as `apollo2`
(`apollo2.exe` on Windows), the packaging scripts copy it to `Apollo.exe` on Windows and `apollo2`
on Linux, the window title says "Moonside Editor", and the 2026-12-16 ruling named the product
Moonside Editor.

## How Moon Studio compares

1. **`Moonside Editor.exe` / `moonside-editor`** (existing Option 1, recommended in the naming
   memo). Already ruled on 2026-12-16 and already used in the title, splash, tooltips and docs,
   including the generated PDFs. Carries the category word "Editor". The Linux name is the
   lower-case hyphen form; desktop entry shows "Moonside Editor".
2. **`Moonside.exe` / `moonside`** (existing Option 2). Short, but drops "Editor" and "Moonside"
   does not share the console family word "Moonboy" as clearly as Moon Studio.
3. **`MoonsideEditor.exe` / `moonside-editor`** (existing Option 3). No space, but the CamelCase
   form is not what the docs print and would have to be taught.
4. **`Moon Studio.exe` / `moon-studio`** (new, Director's suggestion). Spaces are normal for
   Windows application names and Linux names take the lower-case hyphen form, the same convention
   as Option 1. It pairs "Moon" with the console family name Moonboy and names the tool as a place
   to make things rather than as an editor window. **Collision check inside the repo:** a search of
   the tracked text for "Moon Studio", "moon-studio" and "moonstudio" finds no existing use, and no
   path uses it. External name or trademark collisions were not checked.

## What a rename to Moon Studio touches (user-facing level only)

If ruled, the work is the same Pass 1 sweep described in the naming memo:

- The executable file name on each platform: `Moon Studio.exe` / `moon-studio`. In CMake the target
  stays `apollo2` and gets `OUTPUT_NAME`; no source file is renamed.
- Packaging scripts and bundle readme (`tools/package_all.sh`, `tools/package_windows.sh`,
  `tools/bundle_readme.txt`), shortcuts and `.desktop` entries where present.
- Documentation that names the editor (README, MANUAL, NEWCOMER, BUILD, DAY_ONE_CARD, handoff
  pages, and the PDFs generated from them).
- Scripts, tests and CI that call the built binary.

**Stays frozen until a separate Pass 2b order:** the source folder `apollo/`, CMake target `apollo2`,
all C symbols and file names (`apollo2.c`, `apollo_export`, `apollo_ui`), `engine2.lua` /
`engine2_data.c`; file formats and extensions (`.moon`, `.moon.world`, `.apollo`, `-art/`,
`-cart/`), unit and environment variable names, and anything inside saved projects. No rename is
done in this round.

## Recommendation

**Option 4 — Moon Studio** (`Moon Studio.exe` / `moon-studio`), if the Director wants a new product
name now. It reads as a place where games are made, matches the console's "Moonboy" family word,
and has no collision inside the repo; the rename touches only user-facing names and costs the same
single sweep as the pending Pass 1 rename. This supersedes the 2026-12-16 "Moonside Editor" name
ruling, so the Director should rule explicitly. If the Director prefers no second name change,
Option 1 remains valid and is already implemented; neither choice changes any file format,
identifier or creator project.

## Cost of deciding wrong

Choosing Moon Studio and then changing again costs one more mechanical sweep of user-facing names,
docs and PDFs; no project, save file or cart breaks. Choosing to stay with Moonside Editor when the
Director wanted Moon Studio leaves the docs and packaging under the old ruling, with the same
one-sweep cost now or later. Not deciding leaves `Apollo.exe` shipping under whichever product name
is chosen. No option changes the frozen Pass 2 identifiers.
