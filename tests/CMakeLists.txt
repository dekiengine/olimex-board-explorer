# The parts of the demo that need neither the engine nor a screen, tested on a PC:
#   cmake -S tests -B generated/tests -G Ninja && cmake --build generated/tests && ctest --test-dir generated/tests
cmake_minimum_required(VERSION 3.20)
project(BoardExplorerTests CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(googletest GIT_REPOSITORY https://github.com/google/googletest.git GIT_TAG v1.15.2)
set(INSTALL_GTEST OFF)
FetchContent_MakeAvailable(googletest)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_executable(BoardExplorerTests
    BoardDataTests.cpp
    LayoutTests.cpp
    Lz4Tests.cpp
    MapCameraTests.cpp
    MapViewTests.cpp
    SelectionTests.cpp
    WirePathsTests.cpp
    ${SRC}/Layout.cpp
    ${SRC}/Selection.cpp
    ${SRC}/data/BoardData.cpp
    ${SRC}/data/BoardWires.cpp
    ${SRC}/data/Topics.cpp
    ${SRC}/map/Lz4.cpp
    ${SRC}/map/MapCamera.cpp
    ${SRC}/map/MapView.cpp
    ${SRC}/map/WirePaths.cpp
    ${SRC}/ui/CompactPanel.cpp
    ${SRC}/ui/TextLines.cpp)
target_include_directories(BoardExplorerTests PRIVATE ${SRC})
target_compile_options(BoardExplorerTests PRIVATE -Wall -Wextra)
target_link_libraries(BoardExplorerTests PRIVATE GTest::gtest_main)

enable_testing()
include(GoogleTest)
gtest_discover_tests(BoardExplorerTests)
