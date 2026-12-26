# The browser that draws the pages: a 64-bit program of its own, next to the game. tools/get_cef.ps1 gets what it is made of.
cmake_minimum_required(VERSION 3.25)
set(CMAKE_CONFIGURATION_TYPES Release)
project(BlurCefBrowser LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The browser must be built for 64-bit (x64). Use build.ps1.")
endif()
set(CEF_ROOT "" CACHE PATH "The folder of the Chromium Embedded Framework, minimal distribution for windows64")
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} cef_wrapper)
add_logical_target(cef_library "${CEF_LIB_RELEASE}" "${CEF_LIB_RELEASE}")

# CEF's own little program (bootstrap.exe) starts it all and locks the pages in. It loads the DLL that is called like itself.
add_library(BlurCef SHARED
    App.cpp
    Files.cpp
    Link.cpp
    Main.cpp
    Page.cpp
    Shade.cpp
    ../src/Pipe.cpp
    ../src/SharedBoard.cpp)
set_library_target_properties(BlurCef)
target_compile_options(BlurCef PRIVATE /utf-8)
target_include_directories(BlurCef PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../src")
target_link_libraries(BlurCef cef_library libcef_dll_wrapper ${CEF_STANDARD_LIBS})
