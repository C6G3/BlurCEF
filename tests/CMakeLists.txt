add_executable(browser_test BrowserMain.cpp)
target_link_libraries(browser_test PRIVATE blur_cef winmm)

add_executable(windows_test WindowsMain.cpp)
target_link_libraries(windows_test PRIVATE blur_cef winmm d3d9)

add_executable(stream_test StreamMain.cpp)
target_link_libraries(stream_test PRIVATE blur_cef winmm)

add_executable(map_test MapMain.cpp)
target_link_libraries(map_test PRIVATE blur_cef winmm)

# Not a test: takes a picture of a page over one of the game.
add_executable(page_picture PictureMain.cpp)
target_link_libraries(page_picture PRIVATE blur_cef winmm d3d9)
