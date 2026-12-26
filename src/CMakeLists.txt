# Everything but the plugin's start, so that the tests can use it too.
add_library(blur_cef STATIC
    AddOn.cpp
    Browser.cpp
    CarData.cpp
    CarScreens.cpp
    Direct3d.cpp
    GameCheck.cpp
    GameWindow.cpp
    Glow.cpp
    Guard.cpp
    Log.cpp
    Pipe.cpp
    Pointer.cpp
    Screen.cpp
    Settings.cpp
    SharedBoard.cpp
    Windows.cpp)
target_link_libraries(blur_cef PUBLIC project_options minhook user32 gdi32)

add_library(BlurCef MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurCef PRIVATE blur_cef)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurCef PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
set_target_properties(BlurCef PROPERTIES SUFFIX ".asi")
