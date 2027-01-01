# Entry point for the preset: finds the toolchain folder, then hands over to vcpkg.
if(DEFINED ENV{SKYRIM_TOOLCHAIN})
    set(_toolchain "$ENV{SKYRIM_TOOLCHAIN}")
else()
    get_filename_component(_toolchain "${CMAKE_CURRENT_LIST_DIR}/../../toolchain" ABSOLUTE)
endif()

set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/linux-clang-cl.cmake")
include("${_toolchain}/vcpkg/scripts/buildsystems/vcpkg.cmake")
