# Shared by the check scripts. Source it, then wrap any path handed to a native binary in winpath.
#
# On the Windows CI runner the scripts run under MSYS2 but moonboy-emu and apollo2 are native
# Windows programs. MSYS gives mktemp a path like /tmp/tmp.XYZ, which a native program resolves
# against the current drive as C:\tmp\tmp.XYZ - a directory that does not exist. fopen fails, the
# file is never written, and the test fails complaining the file is missing rather than saying the
# path was never understood. cart_brings_its_own_sound had been failing this way on every Windows
# build since before 0.20.0.
#
# cygpath exists only under MSYS/Cygwin, so on Linux and macOS this is a no-op.
winpath() {
  if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi
}
