cmake_minimum_required(VERSION 3.20)
project(rubix LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Emit compile_commands.json so clangd resolves raylib headers in the editor.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Locate raylib 5.5 (Homebrew on Apple Silicon installs to /opt/homebrew).
find_package(raylib 5.5 QUIET)
if(NOT raylib_FOUND)
  find_library(RAYLIB_LIB raylib REQUIRED HINTS /opt/homebrew/lib /usr/local/lib)
  find_path(RAYLIB_INCLUDE raylib.h REQUIRED HINTS /opt/homebrew/include /usr/local/include)
endif()

file(GLOB SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
add_executable(rubix ${SOURCES})

if(raylib_FOUND)
  target_link_libraries(rubix PRIVATE raylib)
else()
  target_include_directories(rubix PRIVATE ${RAYLIB_INCLUDE})
  target_link_libraries(rubix PRIVATE ${RAYLIB_LIB})
endif()

# macOS needs these frameworks when linking against raylib.
if(APPLE)
  target_link_libraries(rubix PRIVATE
        "-framework Cocoa"
        "-framework IOKit"
        "-framework CoreVideo"
        "-framework OpenGL")
endif()

target_compile_options(rubix PRIVATE -Wall -Wextra)
