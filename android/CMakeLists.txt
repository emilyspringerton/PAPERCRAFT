# PAPERCRAFT's native client for Android: the same C client the desktop builds, compiled with the NDK. Same recipe as
# SHANKPIT/android-og (SDL2 + gl4es), without the parts that game needs and this one does not (SDL_ttf, bundled data files).
cmake_minimum_required(VERSION 3.22)
project(papercraft C)

get_filename_component(ROOT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(DEPS ${CMAKE_CURRENT_LIST_DIR}/third_party)
if(NOT EXISTS ${DEPS}/SDL2/CMakeLists.txt)
    message(FATAL_ERROR "run android/scripts/fetch_deps.sh first")
endif()

set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${DEPS}/SDL2 SDL2 EXCLUDE_FROM_ALL)

set(NOX11 ON CACHE BOOL "" FORCE)
set(USE_ANDROID_LOG ON CACHE BOOL "" FORCE)
set(STATICLIB OFF CACHE BOOL "" FORCE)
# gl4es must start AFTER there is a GL context (platform_android.c calls initialize_gl4es()); this also exports that symbol.
add_compile_definitions(NO_INIT_CONSTRUCTOR)
add_subdirectory(${DEPS}/gl4es gl4es EXCLUDE_FROM_ALL)
# it names its library libGL.so.1 and writes it into its own tree; Android only packages lib*.so
set_target_properties(GL PROPERTIES SUFFIX ".so" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")

execute_process(COMMAND bash ${ROOT}/scripts/client-src.sh OUTPUT_VARIABLE SRC OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE RC)
if(NOT RC EQUAL 0)
    message(FATAL_ERROR "scripts/client-src.sh failed")
endif()
string(REPLACE "\n" ";" SRC "${SRC}")
list(TRANSFORM SRC PREPEND ${ROOT}/)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ROOT}/scripts/client-src.sh)

add_library(main SHARED ${SRC} ${ROOT}/apps/client/src/platform_android.c ${ROOT}/apps/client/src/glu_android.c)
target_include_directories(main PRIVATE ${ROOT} ${ROOT}/packages/common ${ROOT}/packages/simulation ${DEPS}/inc ${DEPS}/gl4es/include)
target_compile_definitions(main PRIVATE PC_SERVER_EMBED)   # the client hosts its own games
target_compile_options(main PRIVATE -O2 -Wall -fno-strict-aliasing)
target_link_options(main PRIVATE -Wl,--no-undefined)
target_link_libraries(main PRIVATE SDL2 GL m log android)
