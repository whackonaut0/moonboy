# Cross-compile the Windows emulator from Linux/macOS using Zig as the C compiler (pip install ziglang).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER   ${CMAKE_CURRENT_LIST_DIR}/zigcc-windows-x86_64.sh)
set(CMAKE_AR           ${CMAKE_CURRENT_LIST_DIR}/zigar.sh)
set(CMAKE_RANLIB       ${CMAKE_CURRENT_LIST_DIR}/zigranlib.sh)
set(CMAKE_C_COMPILER_WORKS TRUE)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
