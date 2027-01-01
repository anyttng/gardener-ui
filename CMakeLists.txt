cmake_minimum_required(VERSION 3.25)

project(GardenerUI VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(COMMONLIB_PREBUILT ON CACHE BOOL "Link the published CommonLibSSE-NG library instead of compiling it")

include(FetchContent)
FetchContent_Declare(
    CommonLibSSE
    GIT_REPOSITORY https://github.com/alandtse/CommonLibSSE-NG.git
    GIT_TAG v22.8.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(CommonLibSSE)

add_commonlibsse_plugin(
    GardenerUI
    NAME "GardenerUI"
    AUTHOR "Anyttng"
    USE_ADDRESS_LIBRARY
    SOURCES src/Plugin.cpp src/GameFile.cpp src/Theme.cpp src/Text.cpp src/Choices.cpp src/KeyArt.cpp src/ScriptFunction.cpp src/Planter.cpp src/Menu.cpp src/ItemPicture.cpp src/Canvas.cpp src/DdsTexture.cpp src/Png.cpp
)
target_precompile_headers(GardenerUI PRIVATE src/PCH.h)
# The logs and errors name source files; without this they would carry the folders of the machine that built them.
target_compile_options(GardenerUI PRIVATE "/clang:-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")
target_compile_definitions(GardenerUI PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

# `cmake --install build --prefix <mod folder>` lays the mod out as the game's Data folder.
install(TARGETS GardenerUI RUNTIME DESTINATION SKSE/Plugins)
install(DIRECTORY package/ DESTINATION .)
