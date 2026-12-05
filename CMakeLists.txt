cmake_minimum_required(VERSION 3.16)
project(muonic VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GECKO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/gecko")
set(GECKO_INCLUDE_DIR "${GECKO_DIR}/include")
set(GECKO_BIN_DIR "${GECKO_DIR}/bin")

if(NOT EXISTS "${GECKO_BIN_DIR}/libxul.so")
    message(FATAL_ERROR "Gecko runtime not found! Run ./scripts/fetch-gecko.sh first.")
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
pkg_check_modules(NSPR REQUIRED nspr)  # <--- NUEVA LÍNEA

add_executable(muonic
    src/main.cpp
    src/window.cpp
)

target_compile_definitions(muonic PRIVATE
    MOZILLA_CLIENT
    MOZILLA_INTERNAL_API
    HAVE_64BIT_BUILD
    XP_UNIX
    MOZ_WIDGET_GTK
)

target_compile_options(muonic PRIVATE
    -fno-rtti
    -fno-exceptions
)

target_include_directories(muonic PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${GECKO_INCLUDE_DIR}
    ${GECKO_INCLUDE_DIR}/nspr
    ${GTK3_INCLUDE_DIRS}
    ${NSPR_INCLUDE_DIRS}               # <--- NUEVA LÍNEA: Usa las cabeceras del sistema
)

target_link_directories(muonic PRIVATE
    ${GECKO_BIN_DIR}
    ${GTK3_LIBRARY_DIRS}
)

target_link_libraries(muonic PRIVATE
    ${GTK3_LIBRARIES}
    xul
    mozglue
    nspr4
    plc4
    plds4
)

set_target_properties(muonic PROPERTIES
    BUILD_RPATH "${GECKO_BIN_DIR}"
    INSTALL_RPATH "$ORIGIN/../vendor/gecko/bin"
)
