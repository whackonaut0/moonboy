# Apollo Editor. Linked against the console's own core, so the palettes and the PNG loader are the real ones
# rather than a second implementation that drifts. SDL2 is found the same way the emulator finds it.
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

add_library(microui STATIC ${CMAKE_SOURCE_DIR}/third_party/microui/microui.c)
target_include_directories(microui PUBLIC ${CMAKE_SOURCE_DIR}/third_party/microui
  ${CMAKE_SOURCE_DIR}/host)

add_executable(apollo apollo.c tabs.c engine.c mu_sdl.c)
target_compile_definitions(apollo PRIVATE SDL_MAIN_HANDLED)
target_include_directories(apollo PRIVATE
  ${CMAKE_SOURCE_DIR}/core
  ${CMAKE_SOURCE_DIR}/third_party/stb
  ${CMAKE_SOURCE_DIR}/third_party/microui
  ${CMAKE_SOURCE_DIR}/host)
target_link_libraries(apollo PRIVATE mb_host microui SDL2::SDL2)
if(NOT MSVC)
  target_compile_options(apollo PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(MB_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME apollo_budget COMMAND ${CMAKE_SOURCE_DIR}/tools/check_apollo_budget.sh $<TARGET_FILE:apollo>)
  add_test(NAME apollo_autotile COMMAND ${CMAKE_SOURCE_DIR}/tools/check_autotile.sh $<TARGET_FILE:apollo>)
  add_test(NAME apollo_engine_current COMMAND ${CMAKE_SOURCE_DIR}/tools/check_engine_current.sh)
  if(TARGET moonboy-emu)
    add_test(NAME apollo_export_runs COMMAND ${CMAKE_SOURCE_DIR}/tools/check_apollo_export.sh
             $<TARGET_FILE:apollo> $<TARGET_FILE:moonboy-emu>)
  endif()
endif()
