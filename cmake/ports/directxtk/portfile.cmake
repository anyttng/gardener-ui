vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO microsoft/DirectXTK
    REF oct2025
    SHA512 3be2fce3c3a34a22b7bdfda914ca45930c5b979bb467530b8cbb510c0f58485056c285ff86ddaecbc5aac95ae67f0b92c4e1dd8261cee4a87cf3e7056329ac28
)

file(INSTALL "${SOURCE_PATH}/Inc/" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
file(WRITE "${CURRENT_PACKAGES_DIR}/share/directxtk/directxtk-config.cmake" [[
if(NOT TARGET Microsoft::DirectXTK)
    add_library(Microsoft::DirectXTK INTERFACE IMPORTED GLOBAL)
    target_include_directories(Microsoft::DirectXTK INTERFACE "${CMAKE_CURRENT_LIST_DIR}/../../include")
endif()
]])
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
