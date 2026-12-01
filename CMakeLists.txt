cmake_minimum_required(VERSION 3.20)
project(Talvi VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>)   # русские строки в исходниках
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # без vcredist
endif()

# SDL и Dear ImGui скачиваются сами; для локальной сборки можно указать готовые папки.
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.22 GIT_SHALLOW TRUE)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.92.9b GIT_SHALLOW TRUE SOURCE_SUBDIR none)
FetchContent_MakeAvailable(SDL3 imgui)

add_library(talvi_core STATIC src/core.c)
target_include_directories(talvi_core PUBLIC src)

add_library(talvi_ui STATIC
  src/app.cpp src/bot.cpp src/gfx.cpp src/theme.cpp
  src/ui_auth.cpp src/ui_sidebar.cpp src/ui_chat.cpp src/ui_overlays.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(talvi_ui PUBLIC src ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(talvi_ui PUBLIC IMGUI_USE_WCHAR32 IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS)
target_link_libraries(talvi_ui PUBLIC talvi_core SDL3::SDL3-static)

add_executable(Talvi WIN32 src/main.cpp)
target_link_libraries(Talvi PRIVATE talvi_ui)
if(WIN32)
  target_sources(Talvi PRIVATE res/talvi.rc)
endif()

# шрифты и значок кладём рядом с программой
add_custom_command(TARGET Talvi POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/fonts $<TARGET_FILE_DIR:Talvi>/fonts
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/res/icon.bmp $<TARGET_FILE_DIR:Talvi>/icon.bmp)

option(TALVI_TESTS "Собирать проверки" ON)
if(TALVI_TESTS)
  enable_testing()
  add_executable(test_core tests/test_core.c)
  target_link_libraries(test_core PRIVATE talvi_core)
  add_test(NAME core COMMAND test_core)
  add_executable(test_ui tests/test_ui.cpp)
  target_link_libraries(test_ui PRIVATE talvi_ui)
  add_test(NAME ui COMMAND test_ui ${CMAKE_SOURCE_DIR}/ ${CMAKE_BINARY_DIR}/ui-test/)
  set_tests_properties(ui PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
endif()
