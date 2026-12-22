cmake_minimum_required(VERSION 3.16)
# Re-run CMake when VERSION changes. Without this the version is baked in at configure time and
# never revisited, so bumping VERSION and rebuilding produced a binary that still announced the old
# number - in its window title, its --version line and its status bar.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/VERSION)
file(READ ${CMAKE_SOURCE_DIR}/VERSION MB_VERSION_RAW)
string(STRIP "${MB_VERSION_RAW}" MB_VERSION)
project(moonboy VERSION ${MB_VERSION} LANGUAGES C)

# Every binary says which build it is, so a zip on a desktop is never a mystery.
string(TIMESTAMP MB_BUILD_DATE "%Y-%m-%d" UTC)
add_compile_definitions(MB_VERSION="${MB_VERSION}" MB_BUILD_DATE="${MB_BUILD_DATE}")
message(STATUS "Moonboy ${MB_VERSION}  (${MB_BUILD_DATE})")
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(MB_BUILD_EMU   "Build the SDL2 emulator"        ON)
option(MB_BUILD_TESTS "Build the core test-suite"      ON)
option(MB_SANITIZE    "Build with ASan + UBSan (Linux/macOS)" OFF)

# ---- Lua 5.4.8 (vendored, 32-bit int/float so every platform computes identically) ----
file(GLOB LUA_SRC ${CMAKE_SOURCE_DIR}/third_party/lua-5.4.8/*.c)
add_library(mb_lua STATIC ${LUA_SRC})
target_include_directories(mb_lua PUBLIC ${CMAKE_SOURCE_DIR}/third_party/lua-5.4.8)
target_compile_options(mb_lua PRIVATE -w)

# ---- portable core (also compiled into the ESP32 firmware) ----
add_library(mb_core STATIC
  core/mb_core.c core/mb_gfx.c core/mb_palettes.c core/mb_fonts.c core/mb_audio.c core/mb_soundbank.c core/mb_bankblob.c core/mb_cart.c core/mb_lua.c)
target_include_directories(mb_core PUBLIC core)
target_link_libraries(mb_core PUBLIC mb_lua)
if(NOT MSVC)
  target_compile_options(mb_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
  target_link_libraries(mb_core PUBLIC m)
endif()

# ---- host tools (packer; not part of the firmware) ----
add_library(mb_host STATIC host/mb_pack.c host/mb_sound.c)
target_include_directories(mb_host PUBLIC host core ${CMAKE_SOURCE_DIR}/third_party/stb)
target_link_libraries(mb_host PUBLIC mb_core)
if(NOT MSVC)
  target_compile_options(mb_host PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# The sanitiser build reports leaks from SDL and the video drivers that are theirs, not ours; a
# suppression file keeps what is left meaningful. See tools/lsan.supp.
if(MB_SANITIZE AND NOT MSVC)
  set(MB_LSAN_ENV "LSAN_OPTIONS=suppressions=${CMAKE_SOURCE_DIR}/tools/lsan.supp")
endif()
if(MB_SANITIZE AND NOT MSVC)
  foreach(t mb_lua mb_core mb_host)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  endforeach()
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- firmware helpers that have no hardware dependency (compiled here only so they can be tested on a PC) ----
add_library(mb_fw_pure STATIC firmware/main/mb_fw_pure.c)
target_include_directories(mb_fw_pure PUBLIC firmware/main core)
target_link_libraries(mb_fw_pure PUBLIC mb_core)
if(NOT MSVC)
  target_compile_options(mb_fw_pure PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(MB_BUILD_TESTS)
  enable_testing()
  add_executable(mb_tests tests/test_core.c)
  target_link_libraries(mb_tests PRIVATE mb_host)
  add_test(NAME core COMMAND mb_tests)
  add_executable(mb_fw_tests tests/test_fw_pure.c)
  target_link_libraries(mb_fw_tests PRIVATE mb_fw_pure)
  add_test(NAME firmware_helpers COMMAND mb_fw_tests)
  # Trimming a cart's soundfont on export: canonical bytes against an independently generated
  # fixture, plus the wholesale-replacement semantics (keeping instrument numbers, no console leak).
  add_executable(mb_banktrim_tests tests/test_banktrim.c)
  target_link_libraries(mb_banktrim_tests PRIVATE mb_host)
  add_test(NAME bank_trim COMMAND mb_banktrim_tests
           ${CMAKE_SOURCE_DIR}/data/soundfonts/default.mbsf ${CMAKE_SOURCE_DIR}/tests/trim_inst4.mbsf)

  # A soundfont a cart carries, generated from the console's own bank definition by the same tool a
  # game developer uses, and read back by the same code the console uses. The point is that the
  # writer and the reader agree: they are in different languages and a field that moved by one byte
  # in one of them is silent until a note plays out of somebody else's memory.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/test.mbsf
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_soundbank.py build
              ${CMAKE_SOURCE_DIR}/data/soundbank --blob ${CMAKE_BINARY_DIR}/test.mbsf
      DEPENDS ${CMAKE_SOURCE_DIR}/data/soundbank/bank.txt ${CMAKE_SOURCE_DIR}/tools/make_soundbank.py
      COMMENT "Packing a soundfont for the cart-soundfont test")
    add_custom_target(test_soundfont DEPENDS ${CMAKE_BINARY_DIR}/test.mbsf)
    add_executable(mb_bankblob_tests tests/test_bankblob.c)
    target_link_libraries(mb_bankblob_tests PRIVATE mb_host)
    add_dependencies(mb_bankblob_tests test_soundfont)
    add_test(NAME cart_soundfont COMMAND mb_bankblob_tests ${CMAKE_BINARY_DIR}/test.mbsf)
  endif()
endif()

if(MB_BUILD_EMU)
  add_subdirectory(emu)
endif()

option(MB_BUILD_MOONSTUDIO "Build the Moon Studio editor" ON)
if(MB_BUILD_MOONSTUDIO)
  add_subdirectory(moonstudio)
if(MB_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING AND TARGET moonboy-emu)
  add_test(NAME bank_pitch COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_bank_pitch.sh $<TARGET_FILE:moonboy-emu>)
  # The cart you look at on hardware day: every page drawn, every voice sounding, soundfont in step
  # with the script that makes it.
  add_test(NAME diag_cart COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_diag_cart.sh $<TARGET_FILE:moonboy-emu>)
  # The firmware embeds these carts, so a stale copy means the board runs old code. check_system_cart
  # existed for a year and was wired to nothing, which is how three of them drifted unnoticed.
  add_test(NAME system_cart COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_system_cart.sh $<TARGET_FILE:moonboy-emu>)
  add_test(NAME firmware_carts COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_firmware_carts.sh $<TARGET_FILE:moonboy-emu>)
  add_test(NAME version_matches COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_version.sh)
  # Use the interpreter CMake found rather than a bare `python3` name: on a shell without a
  # python3 alias (Windows without the Store stub, or a PATH that only has `python`) the check
  # failed for being unable to launch Python, not for the page drifting.
  if(Python3_Interpreter_FOUND)
    add_test(NAME bringup_onepage COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_bringup_onepage.py --check)
    add_test(NAME build_guide_check COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_build_guide.py --check)
  else()
    add_test(NAME bringup_onepage COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/make_bringup_onepage.py --check)
    add_test(NAME build_guide_check COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/make_build_guide.py --check)
  endif()
  # A doc that points at a missing file is worse than one that says nothing.
  add_test(NAME doc_paths COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_doc_paths.sh)
  # The beginner's example must export AND run - exporting alone hid a frame-one crash.
  if(TARGET moonstudio)
    add_test(NAME example_cart COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_example_cart.sh $<TARGET_FILE:moonstudio> $<TARGET_FILE:moonboy-emu>)
    # The day-one sample suite - slope, storm, hello, dots, tiles, coroutine, cover - run headless so
    # they cannot silently rot. hello is exported by the editor first, then the cart is run.
    add_test(NAME sample_carts COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_examples.sh $<TARGET_FILE:moonboy-emu> $<TARGET_FILE:moonstudio>)
  endif()
  # The launcher with zero, one, two and many games, a corrupt cart, and a cart that fails to start.
  add_test(NAME launcher_edges COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_launcher_edges.sh $<TARGET_FILE:moonboy-emu> ${CMAKE_SOURCE_DIR}/system)
  if(Python3_Interpreter_FOUND)
    add_test(NAME topdown_trace COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_topdown_trace.py
             --emu $<TARGET_FILE:moonboy-emu>)
    if(TARGET moonstudio)
      add_test(NAME runtime_platformer COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check_platformer.py
               --emu $<TARGET_FILE:moonboy-emu> --moonstudio $<TARGET_FILE:moonstudio>)
    endif()
  else()
    add_test(NAME topdown_trace COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_topdown_trace.py
             --emu $<TARGET_FILE:moonboy-emu>)
    if(TARGET moonstudio)
      add_test(NAME runtime_platformer COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/check_platformer.py
               --emu $<TARGET_FILE:moonboy-emu> --moonstudio $<TARGET_FILE:moonstudio>)
    endif()
  endif()
endif()
endif()

# the sanitiser build needs the third-party leak suppressions; harmless otherwise
if(MB_LSAN_ENV)
  set_tests_properties(core firmware_helpers bank_trim bank_pitch diag_cart system_cart firmware_carts PROPERTIES ENVIRONMENT "${MB_LSAN_ENV}")
endif()
