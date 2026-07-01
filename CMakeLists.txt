cmake_minimum_required(VERSION 3.20)
project(DroneApp)

# 1. Use C++20 for modern math features
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 2. Configure Python 3.10
set(Python3_ROOT_DIR "C:/Python")
find_package(Python3 3.10 EXACT COMPONENTS Interpreter Development REQUIRED)

# 3. Include Directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories("C:/SDL3-3.4.0/x86_64-w64-mingw32/include")
include_directories(${Python3_INCLUDE_DIRS})

# 4. Library Directories
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/lib)
link_directories("C:/SDL3-3.4.0/x86_64-w64-mingw32/lib")

# 5. Create the Executive
add_executable(DroneApp
    src/main.cpp
    src/python_manager.cpp
    src/render_engine.cpp
    src/sdl_engine.cpp
    src/sdl_controller.cpp
    src/hud_renderer.cpp
)

# 6. Link Libraries
# ADDED: SDL3_image to the link list
target_link_libraries(DroneApp PRIVATE 
    SDL3 
    SDL3_image 
    ${Python3_LIBRARIES}
)

# 7. Post-Build: Copy DLLs to the build folder
# Copy SDL3.dll
# Fix: Wrap the destination in quotes "$<...>"
add_custom_command(TARGET DroneApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "C:/SDL3-3.4.0/x86_64-w64-mingw32/bin/SDL3.dll"
    "$<TARGET_FILE_DIR:DroneApp>"
)

add_custom_command(TARGET DroneApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "C:/SDL3-3.4.0/x86_64-w64-mingw32/bin/SDL3_image.dll"
    "$<TARGET_FILE_DIR:DroneApp>"
)

add_custom_command(TARGET DroneApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "C:/Python/python310.dll"
    "$<TARGET_FILE_DIR:DroneApp>"
)

# Add this to your CMakeLists.txt
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")