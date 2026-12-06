cmake_minimum_required(VERSION 3.21)
project(VerXgine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)
qt_standard_project_setup()

# The rules module has no Qt dependency, so the perft test and the GUI share it.
add_library(verxgine_chess STATIC
    src/chess/types.h
    src/chess/position.h src/chess/position.cpp src/chess/movegen.cpp
    src/chess/san.h src/chess/san.cpp
    src/chess/game.h src/chess/game.cpp
    src/chess/pgn.h src/chess/pgn.cpp
)
target_include_directories(verxgine_chess PUBLIC src)
target_compile_options(verxgine_chess PRIVATE -Wall -Wextra)

qt_add_executable(verxgine
    src/main.cpp
    src/ui/theme.h src/ui/theme.cpp
    src/ui/boardwidget.h src/ui/boardwidget.cpp
    src/ui/mainwindow.h src/ui/mainwindow.cpp
)
qt_add_resources(verxgine "assets"
    PREFIX "/"
    FILES
        verxgine_logo.png
        resources/pieces/wK.svg resources/pieces/wQ.svg resources/pieces/wR.svg
        resources/pieces/wB.svg resources/pieces/wN.svg resources/pieces/wP.svg
        resources/pieces/bK.svg resources/pieces/bQ.svg resources/pieces/bR.svg
        resources/pieces/bB.svg resources/pieces/bN.svg resources/pieces/bP.svg
)
target_link_libraries(verxgine PRIVATE verxgine_chess Qt6::Widgets Qt6::Svg)
target_compile_options(verxgine PRIVATE -Wall -Wextra)
target_compile_definitions(verxgine PRIVATE PROJECT_VERSION="${PROJECT_VERSION}")

# Rules tests (perft, SAN, FEN, game end, PGN): run with ./build/verxgine_tests or ctest.
enable_testing()
add_executable(verxgine_tests tests/rules_test.cpp)
target_link_libraries(verxgine_tests PRIVATE verxgine_chess)
target_compile_options(verxgine_tests PRIVATE -Wall -Wextra)
add_test(NAME rules COMMAND verxgine_tests)
