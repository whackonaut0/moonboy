#!/bin/sh
# Every repo path named in README.md or docs/*.md must exist.
#
# Written after a clean checkout showed README telling a newcomer to run
# `moonboy-emu sdk/carts/hello` - the first command after the build, naming a cart that has never
# existed. A doc that points at a missing file is worse than one that says nothing, because the
# reader assumes they have done something wrong.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
bad=0
# Only paths under directories we own, so prose like "path/to/cart-folder" is not mistaken for one.
for f in README.md CONSTITUTION.md docs/*.md handoff/*.md; do
  [ -f "$f" ] || continue
  grep -oE '(^|[^A-Za-z0-9_/.-])(sdk|tools|docs|hardware|data|core|firmware|emu|moonstudio|host|assets)/[A-Za-z0-9_./-]+' "$f" \
  | sed -E 's/^[^A-Za-z]//; s/[.,:;)]*$//' | sort -u | while read -r p; do
      # A path ending in a directory name is fine if the directory exists.
      [ -e "$p" ] && continue
      # Paths the reader creates by running the very command they appear in.
      case "$p" in data/soundbank_mine*) continue ;; esac
      echo "$f: names $p, which does not exist" >&2
      echo x >> /tmp/.doc_path_bad.$$
    done
done
if [ -f "/tmp/.doc_path_bad.$$" ]; then
  bad=$(wc -l < "/tmp/.doc_path_bad.$$"); rm -f "/tmp/.doc_path_bad.$$"
  echo "$bad broken path(s) named in the docs" >&2
  exit 1
fi
echo "every repo path named in the docs exists"
