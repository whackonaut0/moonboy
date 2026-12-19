# Shared by the check scripts. Source it, then wrap any path handed to a native binary in winpath.
#
# On the Windows CI runner the scripts run in an MSYS2 shell but moonboy-emu and moonstudio are native
# Windows programs. MSYS gives mktemp a path like /tmp/tmp.XYZ; a native program resolves that
# against the current drive as C:\tmp\tmp.XYZ, which does not exist, so fopen fails, the file is
# never written, and the test reports it missing without saying why. cart_brings_its_own_sound had
# been failing this way on every Windows build since before 0.20.0.
#
# Two ways to translate, because the first is not always installed: cygpath, and then the MSYS
# shell's own `pwd -W`, which prints the Windows spelling of a directory. On Linux and macOS
# neither exists and this is a no-op, which is why MSYSTEM is checked first - on a normal system
# there is nothing to translate and nothing to go wrong.
winpath() {
  case "$1" in
    /*) ;;                       # only absolute MSYS paths need translating
    *) printf '%s' "$1"; return ;;
  esac
  [ -n "$MSYSTEM" ] || { printf '%s' "$1"; return ; }
  if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; return; fi
  # No cygpath: ask the shell for the Windows spelling of the deepest directory that exists, then
  # put the rest of the path back on.
  _wp_dir="$1" _wp_rest=""
  while [ -n "$_wp_dir" ] && [ ! -d "$_wp_dir" ]; do
    _wp_rest="/$(basename "$_wp_dir")$_wp_rest"
    _wp_dir="$(dirname "$_wp_dir")"
    [ "$_wp_dir" = "/" ] && break
  done
  if [ -d "$_wp_dir" ] && _wp_win="$(cd "$_wp_dir" 2>/dev/null && pwd -W 2>/dev/null)" && [ -n "$_wp_win" ]; then
    printf '%s%s' "$_wp_win" "$_wp_rest"
  else
    printf '%s' "$1"
  fi
}

# Say which way it went, once per script, so a failing CI log diagnoses itself instead of needing
# somebody to guess from the other side of the world.
winpath_report() {
  [ -n "$MSYSTEM" ] || return 0
  if command -v cygpath >/dev/null 2>&1; then echo "paths: MSYS2 ($MSYSTEM), translating with cygpath"
  else echo "paths: MSYS2 ($MSYSTEM), no cygpath - translating with pwd -W"; fi
}
