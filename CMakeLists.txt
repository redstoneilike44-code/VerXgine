cmake_minimum_required(VERSION 3.21)
project(VerXgine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg Multimedia Test)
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

# Everything except main(), so the GUI test can drive the real widgets.
qt_add_library(verxgine_ui STATIC
    src/uci/engineconfig.h src/uci/engineconfig.cpp
    src/uci/uciengine.h src/uci/uciengine.cpp
    src/game/timecontrol.h src/game/timecontrol.cpp
    src/game/gamecontroller.h src/game/gamecontroller.cpp
    src/ui/theme.h src/ui/theme.cpp
    src/ui/boardwidget.h src/ui/boardwidget.cpp
    src/ui/movelistwidget.h src/ui/movelistwidget.cpp
    src/ui/evalbar.h src/ui/evalbar.cpp
    src/ui/engineoutputwidget.h src/ui/engineoutputwidget.cpp
    src/ui/enginedebugwidget.h src/ui/enginedebugwidget.cpp
    src/ui/searchtreewidget.h src/ui/searchtreewidget.cpp
    src/ui/pieceset.h src/ui/pieceset.cpp
    src/game/analyzer.h src/game/analyzer.cpp
    src/game/match.h src/game/match.cpp
    src/ui/matchdialog.h src/ui/matchdialog.cpp
    src/ui/matchwidget.h src/ui/matchwidget.cpp
    src/ui/boardtheme.h src/ui/boardtheme.cpp
    src/uci/searchtree.h src/uci/searchtree.cpp
    src/audio/soundsynth.h src/audio/soundsynth.cpp
    src/audio/soundplayer.h src/audio/soundplayer.cpp
    src/ui/newgamedialog.h src/ui/newgamedialog.cpp
    src/ui/enginemanagerdialog.h src/ui/enginemanagerdialog.cpp
    src/ui/mainwindow.h src/ui/mainwindow.cpp
)
qt_add_resources(verxgine_ui "assets"
    PREFIX "/"
    FILES
        verxgine_logo.png
        resources/pieces/cburnett/wK.svg resources/pieces/cburnett/wQ.svg resources/pieces/cburnett/wR.svg resources/pieces/cburnett/wB.svg
        resources/pieces/cburnett/wN.svg resources/pieces/cburnett/wP.svg resources/pieces/cburnett/bK.svg resources/pieces/cburnett/bQ.svg
        resources/pieces/cburnett/bR.svg resources/pieces/cburnett/bB.svg resources/pieces/cburnett/bN.svg resources/pieces/cburnett/bP.svg
        resources/pieces/chessnut/wK.svg resources/pieces/chessnut/wQ.svg resources/pieces/chessnut/wR.svg resources/pieces/chessnut/wB.svg
        resources/pieces/chessnut/wN.svg resources/pieces/chessnut/wP.svg resources/pieces/chessnut/bK.svg resources/pieces/chessnut/bQ.svg
        resources/pieces/chessnut/bR.svg resources/pieces/chessnut/bB.svg resources/pieces/chessnut/bN.svg resources/pieces/chessnut/bP.svg
        resources/pieces/fantasy/wK.svg resources/pieces/fantasy/wQ.svg resources/pieces/fantasy/wR.svg resources/pieces/fantasy/wB.svg
        resources/pieces/fantasy/wN.svg resources/pieces/fantasy/wP.svg resources/pieces/fantasy/bK.svg resources/pieces/fantasy/bQ.svg
        resources/pieces/fantasy/bR.svg resources/pieces/fantasy/bB.svg resources/pieces/fantasy/bN.svg resources/pieces/fantasy/bP.svg
        resources/pieces/spatial/wK.svg resources/pieces/spatial/wQ.svg resources/pieces/spatial/wR.svg resources/pieces/spatial/wB.svg
        resources/pieces/spatial/wN.svg resources/pieces/spatial/wP.svg resources/pieces/spatial/bK.svg resources/pieces/spatial/bQ.svg
        resources/pieces/spatial/bR.svg resources/pieces/spatial/bB.svg resources/pieces/spatial/bN.svg resources/pieces/spatial/bP.svg
        resources/pieces/celtic/wK.svg resources/pieces/celtic/wQ.svg resources/pieces/celtic/wR.svg resources/pieces/celtic/wB.svg
        resources/pieces/celtic/wN.svg resources/pieces/celtic/wP.svg resources/pieces/celtic/bK.svg resources/pieces/celtic/bQ.svg
        resources/pieces/celtic/bR.svg resources/pieces/celtic/bB.svg resources/pieces/celtic/bN.svg resources/pieces/celtic/bP.svg
        resources/pieces/shapes/wK.svg resources/pieces/shapes/wQ.svg resources/pieces/shapes/wR.svg resources/pieces/shapes/wB.svg
        resources/pieces/shapes/wN.svg resources/pieces/shapes/wP.svg resources/pieces/shapes/bK.svg resources/pieces/shapes/bQ.svg
        resources/pieces/shapes/bR.svg resources/pieces/shapes/bB.svg resources/pieces/shapes/bN.svg resources/pieces/shapes/bP.svg
        resources/ui/arrow-down.svg resources/ui/arrow-up.svg
        resources/sounds/move.wav resources/sounds/capture.wav resources/sounds/check.wav
        resources/sounds/castle.wav resources/sounds/game-win.wav resources/sounds/game-loss.wav
        resources/sounds/game-draw.wav
)
target_link_libraries(verxgine_ui PUBLIC verxgine_chess Qt6::Widgets Qt6::Svg Qt6::Multimedia)
target_compile_options(verxgine_ui PRIVATE -Wall -Wextra)
target_compile_definitions(verxgine_ui PUBLIC PROJECT_VERSION="${PROJECT_VERSION}")

qt_add_executable(verxgine src/main.cpp)
target_link_libraries(verxgine PRIVATE verxgine_ui)
target_compile_options(verxgine PRIVATE -Wall -Wextra)

# Rules tests (perft, SAN, FEN, game end, PGN): run with ./build/verxgine_tests or ctest.
enable_testing()
add_executable(verxgine_tests tests/rules_test.cpp)
target_link_libraries(verxgine_tests PRIVATE verxgine_chess)
target_compile_options(verxgine_tests PRIVATE -Wall -Wextra)
add_test(NAME rules COMMAND verxgine_tests)

# GUI tests: clicks and drags on the real board widget (runs offscreen).
qt_add_executable(verxgine_guitest tests/gui_test.cpp)
target_link_libraries(verxgine_guitest PRIVATE verxgine_ui Qt6::Test)
add_test(NAME gui COMMAND verxgine_guitest -platform offscreen)

# Engine tests: UCI parsing, clocks, engine store, games against real and fake engines.
qt_add_executable(verxgine_enginetest tests/engine_test.cpp)
target_link_libraries(verxgine_enginetest PRIVATE verxgine_ui Qt6::Test)
add_test(NAME engines COMMAND verxgine_enginetest -platform offscreen)

# For your own user, without root: "cmake --build build --target install-launcher"
# runs install.sh, which puts a "verxgine" command in ~/.local/bin (running the
# binary built here), a launcher entry and the icon in ~/.local/share.
add_custom_target(install-launcher
    COMMAND "${CMAKE_SOURCE_DIR}/install.sh" --build-dir "${CMAKE_BINARY_DIR}"
    DEPENDS verxgine
    VERBATIM
    USES_TERMINAL
    COMMENT "Installing the VerXgine launcher for this user")

# System or package install (copies the binary): binary, launcher entry and icon. The desktop file name matches
# QGuiApplication::setDesktopFileName("verxgine"), so the window gets the icon.
include(GNUInstallDirs)
install(TARGETS verxgine RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/verxgine.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES verxgine_logo.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
        RENAME verxgine.png)
