# Kasumi for the Wii U: the shared code in source/ plus the Wii U's side of
# platform.h in source/wiiu/, with the Vita's screens (one screen, the same
# size). Needs devkitPro's wiiu-dev and the transport built once by
# tools/build-transport-wiiu.sh and tools/build-aecm-wiiu.sh. Build with
# tools/build-wiiu.sh.
cmake_minimum_required(VERSION 3.16)
project(Kasumi C CXX)

if(NOT WIIU)
  message(FATAL_ERROR "Configure with devkitPro's powerpc-eabi-cmake (tools/build-wiiu.sh does).")
endif()

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

# The version comes from the Makefile, so every console always matches.
file(STRINGS "${ROOT}/Makefile" VERSION_LINES REGEX "^VERSION_(MAJOR|MINOR|MICRO|SUFFIX) :=")
foreach(line ${VERSION_LINES})
  string(REGEX MATCH "^VERSION_([A-Z]+) :=[ ]*(.*)$" _ "${line}")
  set(VERSION_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
endforeach()
set(APP_VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_MICRO}${VERSION_SUFFIX}")

file(GLOB SHARED_SOURCES CONFIGURE_DEPENDS "${ROOT}/source/*.c")
list(FILTER SHARED_SOURCES EXCLUDE REGEX "webrtc_peer\\.c$")
file(GLOB WIIU_SOURCES CONFIGURE_DEPENDS "${ROOT}/source/wiiu/*.c" "${ROOT}/source/wiiu/*.cpp")

# Art, sounds and the CA bundle are linked in as they are, exposing
# _binary_NAME_start / _end like the 3DS build's.
set(EMBED_OBJECTS "")
function(embed folder file)
  string(REPLACE "/" "_" flat "${file}")
  set(out "${CMAKE_CURRENT_BINARY_DIR}/embed/${flat}.o")
  add_custom_command(OUTPUT "${out}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/embed"
    COMMAND "${DEVKITPRO}/devkitPPC/bin/powerpc-eabi-ld" -r -b binary -o "${out}" "${file}"
    # Read-only data, or it would land in the writable segment.
    COMMAND "${DEVKITPRO}/devkitPPC/bin/powerpc-eabi-objcopy"
      --rename-section .data=.rodata.embed,alloc,load,readonly,data,contents --set-section-alignment .data=16 "${out}"
    WORKING_DIRECTORY "${folder}"
    DEPENDS "${folder}/${file}")
  set(EMBED_OBJECTS ${EMBED_OBJECTS} "${out}" PARENT_SCOPE)
endfunction()
file(GLOB GFX RELATIVE "${ROOT}/gfx" "${ROOT}/gfx/*.png")
foreach(file ${GFX})
  embed("${ROOT}/gfx" "${file}")
endforeach()
file(GLOB SOUNDS RELATIVE "${ROOT}/audio" "${ROOT}/audio/*.opus")
foreach(file ${SOUNDS})
  embed("${ROOT}/audio" "${file}")
endforeach()
embed("${ROOT}" "romfs/cacert.pem")
set_source_files_properties(${EMBED_OBJECTS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)

file(GLOB JANSSON_SOURCES "${ROOT}/vendor/jansson/src/*.c")
add_library(jansson_wiiu STATIC ${JANSSON_SOURCES})
target_compile_options(jansson_wiiu PRIVATE -O2 -g)
target_compile_definitions(jansson_wiiu PRIVATE HAVE_CONFIG_H=1)
target_include_directories(jansson_wiiu PUBLIC "${ROOT}/vendor/jansson/src")

# random.c hashes with the portlibs' mbedTLS (curl's), so it must see those
# headers and not the transport's.
add_library(random_wiiu OBJECT "${ROOT}/source/wiiu/random.c")
list(FILTER WIIU_SOURCES EXCLUDE REGEX "random\\.c$")
target_include_directories(random_wiiu PRIVATE "${ROOT}/include" "${DEVKITPRO}/portlibs/wiiu/include")

add_executable(Kasumi ${SHARED_SOURCES} ${WIIU_SOURCES} "${ROOT}/source/vita/screens.c"
  $<TARGET_OBJECTS:random_wiiu> ${EMBED_OBJECTS})
foreach(target Kasumi random_wiiu)
  target_compile_options(${target} PRIVATE -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare)
endforeach()
# The .rpx format has no thread-local storage; stb_image only keeps its error
# text and two unused switches there.
target_compile_definitions(Kasumi PRIVATE APP_VERSION="${APP_VERSION}" STBI_NO_THREAD_LOCALS)
target_include_directories(Kasumi BEFORE PRIVATE
  "${ROOT}/vendor/jansson/src"
  "${ROOT}/include"
  "${ROOT}/vendor/libpeer/src"
  "${ROOT}/vendor/mbedtls/include"
  "${ROOT}/vendor/libsrtp/include"
  "${ROOT}/build-transport-wiiu/include")
target_include_directories(Kasumi PRIVATE
  "${DEVKITPRO}/portlibs/wiiu/include"
  "${DEVKITPRO}/portlibs/ppc/include"
  "${DEVKITPRO}/portlibs/ppc/include/freetype2")
target_link_directories(Kasumi PRIVATE
  "${ROOT}/build-transport-wiiu/dist"
  "${ROOT}/build-aecm-wiiu")
target_link_options(Kasumi PRIVATE -Wl,--gc-sections)
# kasumi_mbedcrypto comes before curl's own copy: see build-transport-wiiu.sh.
target_link_libraries(Kasumi
  -Wl,--start-group
  jansson_wiiu peer srtp2 onow_mbedtls onow_mbedx509 onow_mbedcrypto aecm
  kasumi_mbedcrypto curl mbedtls mbedx509 brotlidec brotlicommon opus
  freetype harfbuzz png bz2 z
  -Wl,--end-group
  stdc++ m)

wut_create_rpx(Kasumi)
wut_create_wuhb(Kasumi
  NAME "Kasumi"
  SHORTNAME "Kasumi"
  AUTHOR "p0mpurin"
  ICON "${ROOT}/vita/sce_sys/icon0.png")
