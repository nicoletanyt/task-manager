cmake_minimum_required(VERSION 3.23)

project(main)

add_subdirectory(external/ftxui)

add_executable(main src/main.cpp)

target_sources(main PRIVATE
    src/calendar.cpp
    src/timeline.cpp
    src/process.cpp
    src/google.cpp
    src/googlesync.cpp
    src/tasks.cpp
    src/dump.cpp
    src/shared.cpp
    src/notification.cpp
    src/date.cpp
    src/theme.cpp
    src/statusbar.cpp
)

# for nlohmann/json.hpp
target_include_directories(main SYSTEM PRIVATE external)

target_link_libraries(main
  PRIVATE ftxui::screen
  PRIVATE ftxui::dom
  PRIVATE ftxui::component
)
