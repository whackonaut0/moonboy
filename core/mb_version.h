/* The build's own name.
 *
 * The root CMakeLists defines these from the VERSION file. Not every build goes through it - the
 * Android app has its own CMakeLists under android/app/jni - so there is a fallback here rather than
 * a compile error in a build nobody ran this week. A binary that says "dev" was built outside the
 * normal path and should not be handed to anyone as a release. */
#ifndef MOONBOY_VERSION_H
#define MOONBOY_VERSION_H
#ifndef MB_VERSION
#define MB_VERSION "0.0.0-dev"
#endif
#ifndef MB_BUILD_DATE
#define MB_BUILD_DATE "unknown"
#endif
#endif
