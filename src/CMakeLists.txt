# Everything but the plugin's start, so that the tests can use it too.
add_library(blur_cef STATIC
    AddOn.cpp
    Browser.cpp
    CarData.cpp
    CarScreens.cpp
    Direct3d.cpp
    Electrics.cpp
    GameCheck.cpp
    GameWindow.cpp
    Glow.cpp
    Guard.cpp
    Log.cpp
    Map.cpp
    PageFiles.cpp
    Pipe.cpp
    Pointer.cpp
    RaceMap.cpp
    Screen.cpp
    Settings.cpp
    SharedBoard.cpp
    Stream.cpp
    Tiles.cpp
    Windows.cpp)
target_link_libraries(blur_cef PUBLIC project_options minhook user32 gdi32 ws2_32)

add_library(BlurCef MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurCef PRIVATE blur_cef)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurCef PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
set_source_files_properties(plugin.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/BlurCef.json")
set_target_properties(BlurCef PROPERTIES SUFFIX ".asi")
