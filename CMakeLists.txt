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

add_executable(muonic
    src/main.cpp
    src/mozglue_stubs.cpp  # <--- AÑADIR ESTO
)

target_compile_definitions(muonic PRIVATE
    XPCOM_GLUE
    HAVE_64BIT_BUILD
    XP_UNIX
)

target_compile_options(muonic PRIVATE
    -fno-rtti
    -fno-exceptions
)

target_include_directories(muonic PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${GECKO_INCLUDE_DIR}
    ${GECKO_INCLUDE_DIR}/nspr
)

target_link_libraries(muonic PRIVATE
    ${CMAKE_DL_LIBS} 
)

target_link_options(muonic PRIVATE
    "-Wl,--disable-new-dtags"
)

set_target_properties(muonic PROPERTIES
    BUILD_RPATH "${GECKO_BIN_DIR}"
    INSTALL_RPATH "$ORIGIN/../vendor/gecko/bin"
    ENABLE_EXPORTS ON   # <--- ESTA ES LA LÍNEA NUEVA
)
