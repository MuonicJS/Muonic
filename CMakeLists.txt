cmake_minimum_required(VERSION 3.16)
project(muonic VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Paths to the downloaded Gecko runtime
set(GECKO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/gecko")
set(GECKO_INCLUDE_DIR "${GECKO_DIR}/include")
set(GECKO_BIN_DIR "${GECKO_DIR}/bin")

if(NOT EXISTS "${GECKO_BIN_DIR}/libxul.so")
    message(FATAL_ERROR "Gecko runtime not found! Run ./scripts/fetch-gecko.sh first.")
endif()

# Find GTK3 for native Linux windowing
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

add_executable(muonic
    src/main.cpp
    src/window.cpp
)

target_include_directories(muonic PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${GECKO_INCLUDE_DIR}
    ${GTK3_INCLUDE_DIRS}
)

target_link_directories(muonic PRIVATE
    ${GECKO_BIN_DIR}
    ${GTK3_LIBRARY_DIRS}
)

# Link against GTK3 and Gecko's core libraries
target_link_libraries(muonic PRIVATE
    ${GTK3_LIBRARIES}
    xul
    mozglue
    nspr4
    plc4
    plds4
)

# Set RPATH so the executable finds libxul.so next to it or in vendor/gecko/bin
set_target_properties(muonic PROPERTIES
    BUILD_RPATH "${GECKO_BIN_DIR}"
    INSTALL_RPATH "$ORIGIN/gecko/bin"
)
