cmake_minimum_required(VERSION 3.15)
project(black_window LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

add_executable(black_window src/main.cpp external/stb_image.cpp)

# include bundled external headers (stb_image)
target_include_directories(black_window PRIVATE ${CMAKE_SOURCE_DIR}/external)

# Try to find a config-mode GLFW first (vcpkg or package config)
find_package(glfw3 CONFIG)

if (glfw3_FOUND)
  target_link_libraries(black_window PRIVATE glfw)
else()
  # Fallback: link to a library named "glfw" (system-installed) if available
  target_link_libraries(black_window PRIVATE glfw)
endif()

if (WIN32)
  target_link_libraries(black_window PRIVATE glfw glew32 opengl32)
endif()
