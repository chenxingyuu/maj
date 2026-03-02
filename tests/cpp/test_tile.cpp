#include <gtest/gtest.h>
#include "tile.h"

using namespace mahjong;

TEST(TileTest, TileTypeFromId) {
    EXPECT_EQ(tile_type(0), 0);
    EXPECT_EQ(tile_type(3), 0);
    EXPECT_EQ(tile_type(4), 1);
    EXPECT_EQ(tile_type(135), 33);
}

TEST(TileTest, TileIndex) {
    EXPECT_EQ(tile_index(0), 0);
    EXPECT_EQ(tile_index(1), 1);
    EXPECT_EQ(tile_index(5), 1);
}

TEST(TileTest, MakeTileId) {
    EXPECT_EQ(make_tile_id(0, 0), 0);
    EXPECT_EQ(make_tile_id(1, 2), 6);
    EXPECT_EQ(make_tile_id(33, 3), 135);
}

TEST(TileTest, SuitChecks) {
    EXPECT_TRUE(is_man(0));
    EXPECT_TRUE(is_man(8));
    EXPECT_FALSE(is_man(9));
    EXPECT_TRUE(is_pin(9));
    EXPECT_TRUE(is_pin(17));
    EXPECT_TRUE(is_sou(18));
    EXPECT_TRUE(is_sou(26));
    EXPECT_TRUE(is_suit(0));
    EXPECT_TRUE(is_suit(26));
    EXPECT_FALSE(is_suit(27));
}

TEST(TileTest, HonorChecks) {
    EXPECT_TRUE(is_wind(kEast));
    EXPECT_TRUE(is_wind(kNorth));
    EXPECT_FALSE(is_wind(kHaku));
    EXPECT_TRUE(is_dragon(kHaku));
    EXPECT_TRUE(is_dragon(kChun));
    EXPECT_TRUE(is_honor(kEast));
    EXPECT_TRUE(is_honor(kChun));
    EXPECT_FALSE(is_honor(0));
}

TEST(TileTest, TerminalChecks) {
    EXPECT_TRUE(is_terminal(0));  // 1m
    EXPECT_TRUE(is_terminal(8));  // 9m
    EXPECT_FALSE(is_terminal(4)); // 5m
    EXPECT_TRUE(is_terminal(9));  // 1p
    EXPECT_TRUE(is_terminal(26)); // 9s
    EXPECT_FALSE(is_terminal(kEast)); // not terminal
}

TEST(TileTest, YaochuuhaiChecks) {
    EXPECT_TRUE(is_yaochuuhai(0));     // 1m
    EXPECT_TRUE(is_yaochuuhai(8));     // 9m
    EXPECT_TRUE(is_yaochuuhai(kEast)); // East
    EXPECT_TRUE(is_yaochuuhai(kChun)); // Chun
    EXPECT_FALSE(is_yaochuuhai(4));    // 5m
}

TEST(TileTest, RedDora) {
    EXPECT_TRUE(is_red_dora(16));   // 5m index 0
    EXPECT_FALSE(is_red_dora(17));  // 5m index 1
    EXPECT_TRUE(is_red_dora(52));   // 5p index 0
    EXPECT_TRUE(is_red_dora(88));   // 5s index 0
    EXPECT_FALSE(is_red_dora(0));   // 1m
}

TEST(TileTest, DoraFromIndicator) {
    EXPECT_EQ(dora_from_indicator(0), 1);  // 1m -> 2m
    EXPECT_EQ(dora_from_indicator(8), 0);  // 9m -> 1m
    EXPECT_EQ(dora_from_indicator(kEast), kSouth);
    EXPECT_EQ(dora_from_indicator(kNorth), kEast);
    EXPECT_EQ(dora_from_indicator(kHaku), kHatsu);
    EXPECT_EQ(dora_from_indicator(kChun), kHaku);
}

TEST(TileTest, GreenTiles) {
    EXPECT_TRUE(is_green_tile(19));   // 2s
    EXPECT_TRUE(is_green_tile(20));   // 3s
    EXPECT_TRUE(is_green_tile(21));   // 4s
    EXPECT_TRUE(is_green_tile(23));   // 6s
    EXPECT_TRUE(is_green_tile(25));   // 8s
    EXPECT_TRUE(is_green_tile(kHatsu));
    EXPECT_FALSE(is_green_tile(22));  // 5s
    EXPECT_FALSE(is_green_tile(24));  // 7s
}

TEST(TileTest, TileToString) {
    EXPECT_EQ(tile_type_to_string(0), "1m");
    EXPECT_EQ(tile_type_to_string(kChun), "Ch");
    EXPECT_EQ(tile_to_string(16), "5mr");  // red 5m
    EXPECT_EQ(tile_to_string(17), "5m");
}
