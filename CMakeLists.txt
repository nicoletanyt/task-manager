cmake_minimum_required(VERSION 3.23)

project(main)

# without a build type, nothing is optimised
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

add_subdirectory(external/ftxui)

add_executable(main src/main.cpp)
target_compile_features(main PRIVATE cxx_std_20)
target_compile_options(main PRIVATE -Wall -Wextra)

target_sources(main PRIVATE
    src/calendar.cpp
    src/timeline.cpp
    src/process.cpp
    src/file.cpp
    src/google.cpp
    src/googlesync.cpp
    src/tasks.cpp
    src/dump.cpp
    src/shared.cpp
    src/notification.cpp
    src/date.cpp
    src/theme.cpp
    src/textprompt.cpp
    src/statusbar.cpp
)

# for nlohmann/json.hpp
target_include_directories(main SYSTEM PRIVATE external)

target_link_libraries(main
  PRIVATE ftxui::screen
  PRIVATE ftxui::dom
  PRIVATE ftxui::component
)
