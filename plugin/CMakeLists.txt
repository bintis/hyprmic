cmake_minimum_required(VERSION 3.27)

project(hyprmic VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET
    hyprland
    wayland-server
)

find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

set(PROTOCOL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/protocols")
set(GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GENERATED_DIR}")

function(hyprmic_protocol STEM XML_NAME)
    set(XML "${PROTOCOL_DIR}/${XML_NAME}")
    set(CODE "${GENERATED_DIR}/${STEM}-protocol.c")
    set(HEADER "${GENERATED_DIR}/${STEM}-server-protocol.h")

    add_custom_command(
        OUTPUT "${CODE}" "${HEADER}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${XML}" "${CODE}"
        COMMAND "${WAYLAND_SCANNER}" server-header "${XML}" "${HEADER}"
        DEPENDS "${XML}"
        VERBATIM
    )

    set(HYPRMIC_PROTOCOL_SOURCES
        ${HYPRMIC_PROTOCOL_SOURCES}
        "${CODE}"
        PARENT_SCOPE
    )
endfunction()

hyprmic_protocol(cosmic-overlap-notify-unstable-v1 cosmic-overlap-notify-unstable-v1.xml)
hyprmic_protocol(cosmic-toplevel-info-unstable-v1 cosmic-toplevel-info-unstable-v1.xml)
hyprmic_protocol(cosmic-toplevel-management-unstable-v1 cosmic-toplevel-management-unstable-v1.xml)
hyprmic_protocol(cosmic-image-capture-source-unstable-v1 cosmic-image-capture-source-unstable-v1.xml)
# The toplevel XML retains deprecated references to zcosmic_workspace_handle_v1.
# Generate its interface metadata so the extension protocol links even though
# Hyprmic publishes zcosmic_workspace_manager_v2 instead.
hyprmic_protocol(cosmic-workspace-unstable-v1 cosmic-workspace-unstable-v1.xml)
hyprmic_protocol(cosmic-workspace-unstable-v2 cosmic-workspace-unstable-v2.xml)
hyprmic_protocol(cosmic-corner-radius-unstable-v1 cosmic-corner-radius-unstable-v1.xml)

add_library(hyprmic SHARED
    src/main.cpp
    src/CosmicInputSettings.cpp
    src/protocols/ProtocolUtils.cpp
    src/protocols/CosmicOverlap.cpp
    src/protocols/CosmicToplevel.cpp
    src/protocols/CosmicWorkspaceCapture.cpp
    src/protocols/CosmicWorkspace.cpp
    src/protocols/CosmicCornerRadius.cpp
    ${HYPRMIC_PROTOCOL_SOURCES}
)

set_target_properties(hyprmic PROPERTIES
    PREFIX ""
    OUTPUT_NAME "hyprmic"
)

target_include_directories(hyprmic PRIVATE
    "${GENERATED_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_options(hyprmic PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
    -Wno-missing-field-initializers
    -fno-lto
)

target_link_options(hyprmic PRIVATE -fno-lto)
target_link_libraries(hyprmic PRIVATE rt PkgConfig::DEPS)

include(GNUInstallDirs)
install(TARGETS hyprmic LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/hyprland")
