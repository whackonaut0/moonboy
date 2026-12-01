cmake_minimum_required(VERSION 3.10)
project(MOONBOY_ANDROID C)

# SDL 2.30.9 sources (fetched by tools/android_prepare.sh into app/jni/SDL)
add_subdirectory(SDL)

# the emulator + portable core
add_subdirectory(src)
