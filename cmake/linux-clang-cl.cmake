# Builds Windows DLLs from Linux: clang-cl and lld-link against a Windows SDK downloaded by xwin.
if(DEFINED ENV{SKYRIM_TOOLCHAIN})
    set(SKYRIM_TOOLCHAIN "$ENV{SKYRIM_TOOLCHAIN}")
else()
    get_filename_component(SKYRIM_TOOLCHAIN "${CMAKE_CURRENT_LIST_DIR}/../../toolchain" ABSOLUTE)
endif()

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

find_program(CMAKE_C_COMPILER clang-cl REQUIRED)
find_program(CMAKE_CXX_COMPILER clang-cl REQUIRED)
find_program(CMAKE_LINKER lld-link HINTS "${SKYRIM_TOOLCHAIN}/bin" REQUIRED)
find_program(CMAKE_AR llvm-lib REQUIRED)
find_program(CMAKE_RC_COMPILER llvm-rc REQUIRED)
find_program(CMAKE_MT llvm-mt REQUIRED)

set(_sysroot "${SKYRIM_TOOLCHAIN}/sysroot")
set(CMAKE_C_FLAGS_INIT "--target=x86_64-pc-windows-msvc /winsysroot${_sysroot}")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT} /EHsc")
foreach(_kind EXE SHARED MODULE)
    set(CMAKE_${_kind}_LINKER_FLAGS_INIT "/winsysroot:${_sysroot}")
endforeach()

# The sysroot has no debug C++ runtime, and the game uses the release one.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
