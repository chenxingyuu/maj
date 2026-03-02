set(MAHJONG_SOURCES
    tile.cpp
    meld.cpp
    hand.cpp
    wall.cpp
    player.cpp
    action.cpp
    yaku.cpp
    score.cpp
    game.cpp
)

add_library(mahjong_core STATIC ${MAHJONG_SOURCES})
target_include_directories(mahjong_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(BUILD_PYTHON)
    find_package(pybind11 CONFIG QUIET)
    if(NOT pybind11_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            pybind11
            GIT_REPOSITORY https://github.com/pybind/pybind11.git
            GIT_TAG v2.13.6
        )
        FetchContent_MakeAvailable(pybind11)
    endif()

    pybind11_add_module(mahjong_cpp bindings.cpp)
    target_link_libraries(mahjong_cpp PRIVATE mahjong_core)
endif()
