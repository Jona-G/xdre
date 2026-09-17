cmake_minimum_required(VERSION 3.13)
project(XDRE_Heretic VERSION 3.0.0)

set(CMAKE_CXX_STANDARD 17)

# 1. Build DSDA-Doom as a static backend library
add_subdirectory(src/prboom-plus)

# 2. Find XDRE GUI Dependencies
find_package(wxWidgets REQUIRED COMPONENTS core base adv)
find_package(SDL2 REQUIRED)

# 3. Gather all XDRE C++ and C source files
file(GLOB XDRE_SOURCES "src/*.cpp" "src/*.c")

# 4. Create the final XDRE Executable
add_executable(xdre ${XDRE_SOURCES})

# 5. Link XDRE to DSDA-Doom, wxWidgets, and SDL2
target_include_directories(xdre PRIVATE src src/prboom-plus/src src/prboom-plus/build-config ${wxWidgets_INCLUDE_DIRS} ${CMAKE_BINARY_DIR})
target_compile_definitions(xdre PRIVATE "PACKAGE_STRING=\"XDRE Heretic\"")
target_link_libraries(xdre PRIVATE dsda-doom ${wxWidgets_LIBRARIES} SDL2::SDL2main SDL2::SDL2)