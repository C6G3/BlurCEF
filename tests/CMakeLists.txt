add_executable(browser_test BrowserMain.cpp)
target_link_libraries(browser_test PRIVATE blur_cef winmm)

add_executable(windows_test WindowsMain.cpp)
target_link_libraries(windows_test PRIVATE blur_cef winmm d3d9)

add_executable(stream_test StreamMain.cpp)
target_link_libraries(stream_test PRIVATE blur_cef winmm)

add_executable(map_test MapMain.cpp)
target_link_libraries(map_test PRIVATE blur_cef winmm)

add_executable(files_test FilesMain.cpp)
target_link_libraries(files_test PRIVATE blur_cef winmm)
target_compile_definitions(files_test PRIVATE ADDONS="$<TARGET_FILE:fake_BlurAddOns>" FIRST_SETTINGS="${PROJECT_SOURCE_DIR}/src/BlurCef.json")
# Another plugin that this one asks for the files of add-ons.
add_library(fake_BlurAddOns MODULE FakeAddOns.cpp)
target_link_libraries(fake_BlurAddOns PRIVATE project_options)
set_target_properties(fake_BlurAddOns PROPERTIES OUTPUT_NAME BlurAddOns SUFFIX .asi)
add_dependencies(files_test fake_BlurAddOns)

# Not a test: takes a picture of a page over one of the game.
add_executable(page_picture PictureMain.cpp)
target_link_libraries(page_picture PRIVATE blur_cef winmm d3d9)
