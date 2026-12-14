# The portable Moonboy core + Lua 5.4.8, compiled for the ESP32. Same source files as the desktop emulator uses.
set(MB_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../..")
file(GLOB LUA_SRC "${MB_ROOT}/third_party/lua-5.4.8/*.c")
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac)\\.c$")
set(CORE_SRC
    "${MB_ROOT}/core/mb_core.c" "${MB_ROOT}/core/mb_gfx.c" "${MB_ROOT}/core/mb_palettes.c" "${MB_ROOT}/core/mb_fonts.c"
    "${MB_ROOT}/core/mb_audio.c" "${MB_ROOT}/core/mb_soundbank.c" "${MB_ROOT}/core/mb_bankblob.c" "${MB_ROOT}/core/mb_cart.c" "${MB_ROOT}/core/mb_lua.c")
idf_component_register(
    SRCS ${CORE_SRC} ${LUA_SRC}
    INCLUDE_DIRS "${MB_ROOT}/core" "${MB_ROOT}/third_party/lua-5.4.8"
)
set_source_files_properties(${LUA_SRC} PROPERTIES COMPILE_OPTIONS "-w")
