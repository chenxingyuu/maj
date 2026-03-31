include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(mahjong_tests
    test_tile.cpp
    test_hand.cpp
    test_yaku.cpp
    test_score.cpp
    test_game.cpp
    test_rule_config.cpp
)
target_link_libraries(mahjong_tests PRIVATE mahjong_core GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(mahjong_tests)
