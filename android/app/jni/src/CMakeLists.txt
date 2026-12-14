cmake_minimum_required(VERSION 3.10)
project(MOONBOY_APP C)

# repo root = android/app/jni/src/../../../..
get_filename_component(MB_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)

# the APK says which build it is, the same way every other binary does
file(READ ${MB_ROOT}/VERSION MB_VERSION_RAW)
string(STRIP "${MB_VERSION_RAW}" MB_VERSION)
string(TIMESTAMP MB_BUILD_DATE "%Y-%m-%d" UTC)
add_compile_definitions(MB_VERSION="${MB_VERSION}" MB_BUILD_DATE="${MB_BUILD_DATE}")

file(GLOB LUA_SRC ${MB_ROOT}/third_party/lua-5.4.8/*.c)
add_library(main SHARED
  ${LUA_SRC}
  ${MB_ROOT}/core/mb_core.c ${MB_ROOT}/core/mb_gfx.c ${MB_ROOT}/core/mb_palettes.c ${MB_ROOT}/core/mb_fonts.c ${MB_ROOT}/core/mb_audio.c ${MB_ROOT}/core/mb_soundbank.c ${MB_ROOT}/core/mb_bankblob.c
  ${MB_ROOT}/core/mb_cart.c ${MB_ROOT}/core/mb_lua.c
  ${MB_ROOT}/host/mb_pack.c
  ${MB_ROOT}/host/mb_sound.c
  ${MB_ROOT}/emu/main.c
  ${MB_ROOT}/emu/dpad_data.c)
target_include_directories(main PRIVATE ${MB_ROOT}/core ${MB_ROOT}/host ${MB_ROOT}/third_party/lua-5.4.8 ${MB_ROOT}/third_party/stb)
target_compile_options(main PRIVATE -w)
find_library(SDL2_LIB SDL2)
target_link_libraries(main SDL2 m log)
