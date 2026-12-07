find_package(SDL2 QUIET)
if(NOT TARGET SDL2::SDL2)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    add_library(SDL2::SDL2 ALIAS PkgConfig::SDL2)
  else()
    message(FATAL_ERROR "SDL2 not found. Install libsdl2-dev (Linux) or pass -DSDL2_DIR=... / -DCMAKE_PREFIX_PATH=...")
  endif()
endif()

add_executable(moonboy-emu main.c dpad_data.c)
if(MB_SANITIZE AND NOT MSVC)
  target_compile_options(moonboy-emu PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(moonboy-emu PRIVATE mb_host SDL2::SDL2)
if(WIN32)
  # SDL_MAIN_HANDLED is defined in main.c, so SDL2main is not needed.
endif()
if(NOT MSVC)
  target_compile_options(moonboy-emu PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(MB_BUILD_TESTS AND UNIX)
  add_test(NAME emu_views COMMAND moonboy-emu --check-views)
  add_test(NAME emu_screen_sizes COMMAND moonboy-emu --check-screen-sizes)
  add_test(NAME system_cart_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_system_cart.sh $<TARGET_FILE:moonboy-emu>)
  add_test(NAME soundbank_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_soundbank.sh)
  # Packing the home screen only proves it parses. This runs it: splash, cart list, every Settings row,
  # the credits app, a launch and the touch paths. A function deleted from main.lua shows up here.
  # The shell is drawn from numbers in millimetres, so nothing on screen catches two parts sitting on top
  # of each other. This does.
  add_test(NAME shell_dims_current COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_shell_layout_current.sh)
  add_test(NAME shell_layout COMMAND moonboy-emu --check-layout)
  add_test(NAME system_cart_runs COMMAND bash ${CMAKE_SOURCE_DIR}/tools/check_system_cart_runs.sh
           $<TARGET_FILE:moonboy-emu> ${CMAKE_SOURCE_DIR}/sdk/carts)
endif()

# the sanitiser build needs the third-party leak suppressions; harmless otherwise
if(MB_LSAN_ENV)
  set_tests_properties(emu_views system_cart_current soundbank_current shell_dims_current shell_layout system_cart_runs PROPERTIES ENVIRONMENT "${MB_LSAN_ENV}")
endif()
