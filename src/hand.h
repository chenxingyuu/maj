#pragma once
#include "tile.h"
#include <array>
#include <vector>

// 手牌的表示与分析：包括向听数计算、听牌枚数、和牌分解等。
namespace mahjong {

// 和牌分解中的一个面子/将牌：
// - Shuntsu: 顺子（三张连续的数牌）
// - Koutsu : 刻子（三张相同的牌）
// - Jantai : 将牌（一对）
struct WinGroup {
    enum Type : uint8_t { Shuntsu, Koutsu, Jantai };
    Type type;
    // 该组的基准牌种类：
    // - 顺子：最小的一张牌的牌种类 ID
    // - 刻子/将牌：牌的牌种类 ID
    int tile_type;
};

// 一种完整的和牌分解（14 张牌被拆成 4 面子 + 1 将牌）。
struct WinDecomposition {
    std::vector<WinGroup> groups;
};

class Hand {
public:
    Hand();

    void add(int tile_type_id);
    void remove(int tile_type_id);
    void clear();

    // 指定牌种类当前在手中的张数。
    int count(int tile_type_id) const { return tiles_[tile_type_id]; }
    // 手牌总张数。
    int total() const;

    // 以可读字符串形式展示当前手牌（按 tile_type 从小到大展开）。
    std::string to_string() const;

    const std::array<int, kNumTileTypes>& tiles() const { return tiles_; }

    // 综合三种形态（一般型 / 七对子 / 国士无双）的最小向听数。
    int shanten() const;
    // 仅按一般型（4 面子 + 1 将牌）计算向听数。
    int shanten_regular() const;
    // 七对子向听数。
    int shanten_chiitoitsu() const;
    // 国士无双向听数。
    int shanten_kokushi() const;

    // 在已有若干副露（chi/pon/kan）时的向听数。
    // open_melds: 已经固定在桌面上的完整面子数。
    int shanten_with_open_melds(int open_melds) const;

    // 是否听牌 / 是否已经和牌。
    bool is_tenpai() const { return shanten() == 0; }
    // 是否已经和牌（精确判断，会枚举 4 面子 + 1 将 / 七对子 / 国士无双）。
    bool is_agari() const;

    // 当前闭手（未指定副露）的全部听牌种类。
    std::vector<int> waiting_tiles() const;
    // 在给定副露数的前提下的听牌种类。
    std::vector<int> waiting_tiles_with_open_melds(int open_melds) const;

    // 将 14 张和牌分解成若干种「4 面子 + 1 将牌」的结构。
    std::vector<WinDecomposition> decompose() const;

private:
    std::array<int, kNumTileTypes> tiles_{};

    // 递归搜索一般型向听数的核心函数。
    // pos      : 当前处理到的牌种类索引。
    // mentsu   : 已经完成的面子数。
    // partial  : 塔子/对子等「未完成面子」数量。
    // has_jantai: 是否已经选定将牌。
    // best     : 目前为止找到的最小向听数。
    void scan_regular(int pos, int mentsu, int partial, bool has_jantai, int& best) const;
    // 带有最大面子数限制的一般型向听搜索函数，用于已有副露时的计算。
    // max_mentsu: 总面子数上限（通常为 4，用于 4 面子 + 1 将）。
    void scan_regular_with_limit(int pos, int mentsu, int partial,
                                 bool has_jantai, int max_mentsu,
                                 int& best) const;
    // 递归枚举所有和牌分解（4 面子 + 1 将牌）。
    void find_decompositions(int pos, std::vector<WinGroup>& current,
                             bool has_jantai, std::vector<WinDecomposition>& results) const;

    // 判断在给定副露数 open_melds 下，当前闭手是否能组成一般型 4 面子 + 1 将。
    bool is_agari_regular_with_open(int open_melds) const;
    bool can_form_regular_with_open(int pos, int mentsu,
                                    bool has_jantai, int open_melds) const;

    // 工作数组：用于向听/分解计算时暂存牌张，避免修改原始手牌。
    mutable std::array<int, kNumTileTypes> work_{};
};

} // namespace mahjong
