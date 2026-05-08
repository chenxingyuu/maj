#include "hand.h"
#include <algorithm>
#include <cstring>

// 手牌相关的算法实现：向听数计算、听牌枚数、和牌分解等。
namespace mahjong {

Hand::Hand() {
    tiles_.fill(0);
}

void Hand::add(int t) { tiles_[t] += 1; }
void Hand::remove(int t) { tiles_[t] -= 1; }
void Hand::clear() { tiles_.fill(0); }

int Hand::total() const {
    int s = 0;
    for (int i = 0; i < kNumTileTypes; i++) s += tiles_[i];
    return s;
}

std::string Hand::to_string() const {
    std::string s;
    bool first = true;
    for (int t = 0; t < kNumTileTypes; ++t) {
        for (int c = 0; c < tiles_[t]; ++c) {
            if (!first) s.push_back(' ');
            first = false;
            s += tile_type_to_string(t);
        }
    }
    return s;
}

// -------- Shanten calculation --------

int Hand::shanten() const {
    int best = shanten_regular();
    int c = shanten_chiitoitsu();
    if (c < best) best = c;
    int k = shanten_kokushi();
    if (k < best) best = k;
    return best;
}

// 在已有若干副露（chi/pon/kan）时的向听数。
int Hand::shanten_with_open_melds(int open_melds) const {
    // 有副露时，仅按一般型（4 面子 + 1 将）计算向听数。
    // open_melds 视为已经完成的面子，且总面子数不超过 4。
    if (open_melds < 0) {
        open_melds = 0;
    }
    int max_mentsu = 4;
    int start_mentsu = open_melds;
    if (start_mentsu > max_mentsu) {
        start_mentsu = max_mentsu;
    }

    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    int best = 8;
    scan_regular_with_limit(0, start_mentsu, 0, false, max_mentsu, best);
    return best;
}

// 递归搜索一般型向听数的核心函数。
// 无将时须为将牌保留 1 个「位」，故 eff 上限为 4-mentsu，否则会误把「3 面子+2 塔子」判成 0 向听。
void Hand::scan_regular(int pos, int mentsu, int partial, bool has_jantai, int& best) const {
    int max_eff = 5 - mentsu;
    int max_eff_no_jantai = max_eff > 0 ? max_eff - 1 : 0;  // 无将时最多 (4-mentsu) 个塔子有效
    int eff = has_jantai ? std::min(partial + 1, max_eff) : std::min(partial, max_eff_no_jantai);
    int s = 8 - 2 * mentsu - eff;
    if (s < best) best = s;
    if (best <= -1) return;

    while (pos < kNumTileTypes && work_[pos] == 0) pos += 1;
    if (pos >= kNumTileTypes) return;

    // Koutsu
    if (work_[pos] >= 3) {
        work_[pos] -= 3;
        scan_regular(pos, mentsu + 1, partial, has_jantai, best);
        work_[pos] += 3;
    }

    // Shuntsu
    if (is_suit(pos) && pos % 9 <= 6 && work_[pos + 1] >= 1 && work_[pos + 2] >= 1) {
        work_[pos] -= 1; work_[pos + 1] -= 1; work_[pos + 2] -= 1;
        scan_regular(pos, mentsu + 1, partial, has_jantai, best);
        work_[pos] += 1; work_[pos + 1] += 1; work_[pos + 2] += 1;
    }

    // Jantai
    if (!has_jantai && work_[pos] >= 2) {
        work_[pos] -= 2;
        scan_regular(pos, mentsu, partial, true, best);
        work_[pos] += 2;
    }

    // Toitsu (partial)
    if (work_[pos] >= 2) {
        work_[pos] -= 2;
        scan_regular(pos, mentsu, partial + 1, has_jantai, best);
        work_[pos] += 2;
    }

    // Adjacent tatsu
    if (is_suit(pos) && pos % 9 <= 7 && work_[pos + 1] >= 1) {
        work_[pos] -= 1; work_[pos + 1] -= 1;
        scan_regular(pos, mentsu, partial + 1, has_jantai, best);
        work_[pos] += 1; work_[pos + 1] += 1;
    }

    // Kanchan tatsu
    if (is_suit(pos) && pos % 9 <= 6 && work_[pos + 2] >= 1) {
        work_[pos] -= 1; work_[pos + 2] -= 1;
        scan_regular(pos, mentsu, partial + 1, has_jantai, best);
        work_[pos] += 1; work_[pos + 2] += 1;
    }

    // Skip
    scan_regular(pos + 1, mentsu, partial, has_jantai, best);
}

// 带最大面子数限制的一般型向听搜索，用于有副露时。
void Hand::scan_regular_with_limit(int pos, int mentsu, int partial,
                                   bool has_jantai, int max_mentsu,
                                   int& best) const {
    int max_eff = 5 - mentsu;
    int max_eff_no_jantai = max_eff > 0 ? max_eff - 1 : 0;
    int eff = has_jantai ? std::min(partial + 1, max_eff) : std::min(partial, max_eff_no_jantai);
    int s = 8 - 2 * mentsu - eff;
    // 对于有副露的一般型，仅在已经有将牌时才允许返回 -1（和牌）。
    // 若尚未确定将牌（has_jantai == false），即使形如「4 面子 + 1 塔子」，
    // 也应视为 0 向听的听牌形，而非和牌。
    if (!has_jantai && s < 0) {
        s = 0;
    }
    if (s < best) {
        best = s;
    }
    if (best <= -1) {
        return;
    }

    while (pos < kNumTileTypes && work_[pos] == 0) {
        pos += 1;
    }
    if (pos >= kNumTileTypes) {
        return;
    }

    // 若已达到最大面子数，则不再从闭手中取新的完整面子。
    bool can_add_mentsu = mentsu < max_mentsu;

    // Koutsu
    if (can_add_mentsu && work_[pos] >= 3) {
        work_[pos] -= 3;
        scan_regular_with_limit(pos, mentsu + 1, partial, has_jantai, max_mentsu, best);
        work_[pos] += 3;
    }

    // Shuntsu
    if (can_add_mentsu &&
        is_suit(pos) && pos % 9 <= 6 &&
        work_[pos + 1] >= 1 && work_[pos + 2] >= 1) {
        work_[pos] -= 1;
        work_[pos + 1] -= 1;
        work_[pos + 2] -= 1;
        scan_regular_with_limit(pos, mentsu + 1, partial, has_jantai, max_mentsu, best);
        work_[pos] += 1;
        work_[pos + 1] += 1;
        work_[pos + 2] += 1;
    }

    // Jantai
    if (!has_jantai && work_[pos] >= 2) {
        work_[pos] -= 2;
        scan_regular_with_limit(pos, mentsu, partial, true, max_mentsu, best);
        work_[pos] += 2;
    }

    // Toitsu (partial)
    if (work_[pos] >= 2) {
        work_[pos] -= 2;
        scan_regular_with_limit(pos, mentsu, partial + 1, has_jantai, max_mentsu, best);
        work_[pos] += 2;
    }

    // Adjacent tatsu
    if (is_suit(pos) && pos % 9 <= 7 && work_[pos + 1] >= 1) {
        work_[pos] -= 1;
        work_[pos + 1] -= 1;
        scan_regular_with_limit(pos, mentsu, partial + 1, has_jantai, max_mentsu, best);
        work_[pos] += 1;
        work_[pos + 1] += 1;
    }

    // Kanchan tatsu
    if (is_suit(pos) && pos % 9 <= 6 && work_[pos + 2] >= 1) {
        work_[pos] -= 1;
        work_[pos + 2] -= 1;
        scan_regular_with_limit(pos, mentsu, partial + 1, has_jantai, max_mentsu, best);
        work_[pos] += 1;
        work_[pos + 2] += 1;
    }

    // Skip
    scan_regular_with_limit(pos + 1, mentsu, partial, has_jantai, max_mentsu, best);
}

// 仅按一般型（4 面子 + 1 将牌）计算向听数。
int Hand::shanten_regular() const {
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    int best = 8;
    scan_regular(0, 0, 0, false, best);
    return best;
}

// 七对子向听数。
int Hand::shanten_chiitoitsu() const {
    int pairs = 0;
    int kinds = 0;
    for (int i = 0; i < kNumTileTypes; i++) {
        if (tiles_[i] >= 1) kinds += 1;
        if (tiles_[i] >= 2) pairs += 1;
    }
    if (kinds < 7) return 6 - pairs + (7 - kinds);
    return 6 - pairs;
}

// 国士无双向听数。
int Hand::shanten_kokushi() const {
    int unique = 0;
    bool has_pair = false;
    for (int i = 0; i < kNumYaochuu; i++) {
        int t = kYaochuuTypes[i];
        if (tiles_[t] >= 1) unique += 1;
        if (tiles_[t] >= 2) has_pair = true;
    }
    return 13 - unique - (has_pair ? 1 : 0);
}

// 是否已经和牌（精确判断，会枚举 4 面子 + 1 将 / 七对子 / 国士无双）。
bool Hand::is_agari() const {
    if (total() != 14) return false;
    // 特殊形态：国士无双 / 七对子。
    if (shanten_kokushi() == -1) return true;
    if (shanten_chiitoitsu() == -1) return true;
    // 一般形态：存在至少一种 4 面子 + 1 将 的完整分解。
    return is_agari_regular_with_open(0);
}

// 副露感知的和牌判定。
// open_melds==0 时回落到无副露版本；open_melds>0 时仅检查一般型（4-N 闭面子 + 1 将牌）。
bool Hand::is_agari(int open_melds) const {
    if (open_melds <= 0) return is_agari();
    if (open_melds > 4) return false;
    // 副露 N 时，闭手必须正好是 14 - 3N 张才可能成立。
    int expected_total = 14 - 3 * open_melds;
    if (total() != expected_total) return false;
    return is_agari_regular_with_open(open_melds);
}

// 判断在给定副露数 open_melds 下，当前闭手是否能组成一般型 4 面子 + 1 将。
bool Hand::is_agari_regular_with_open(int open_melds) const {
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    return can_form_regular_with_open(0, 0, false, open_melds);
}

// 判断在给定副露数 open_melds 下，当前闭手是否能组成一般型 4 面子 + 1 将。
bool Hand::can_form_regular_with_open(int pos, int mentsu,
                                      bool has_jantai, int open_melds) const {
    while (pos < kNumTileTypes && work_[pos] == 0) pos += 1;
    if (pos >= kNumTileTypes) {
        return has_jantai && (mentsu + open_melds == 4);
    }

    // 尝试将牌。
    if (!has_jantai && work_[pos] >= 2) {
        work_[pos] -= 2;
        if (can_form_regular_with_open(pos, mentsu, true, open_melds)) {
            work_[pos] += 2;
            return true;
        }
        work_[pos] += 2;
    }

    // 尝试刻子。
    if (work_[pos] >= 3) {
        work_[pos] -= 3;
        if (can_form_regular_with_open(pos, mentsu + 1, has_jantai, open_melds)) {
            work_[pos] += 3;
            return true;
        }
        work_[pos] += 3;
    }

    // 尝试顺子。
    if (is_suit(pos) && pos % 9 <= 6 &&
        work_[pos + 1] >= 1 && work_[pos + 2] >= 1) {
        work_[pos] -= 1; work_[pos + 1] -= 1; work_[pos + 2] -= 1;
        if (can_form_regular_with_open(pos, mentsu + 1, has_jantai, open_melds)) {
            work_[pos] += 1; work_[pos + 1] += 1; work_[pos + 2] += 1;
            return true;
        }
        work_[pos] += 1; work_[pos + 1] += 1; work_[pos + 2] += 1;
    }

    // 无法从该位置构成任何完整组，失败。
    return false;
}

// 当前闭手（未指定副露）的全部听牌种类。
std::vector<int> Hand::waiting_tiles() const {
    std::vector<int> waits;
    if (shanten() != 0) return waits;
    for (int t = 0; t < kNumTileTypes; t++) {
        if (tiles_[t] >= 4) continue;
        std::array<int, kNumTileTypes> tmp = tiles_;
        tmp[t] += 1;
        Hand h;
        for (int i = 0; i < kNumTileTypes; i++) {
            for (int j = 0; j < tmp[i]; j++) h.add(i);
        }
        if (h.is_agari()) waits.push_back(t);
    }
    return waits;
}

// 在给定副露数的前提下的听牌种类。
std::vector<int> Hand::waiting_tiles_with_open_melds(int open_melds) const {
    std::vector<int> waits;
    // 先确认当前在给定副露数下确实是听牌状态。
    if (shanten_with_open_melds(open_melds) != 0) return waits;
    for (int t = 0; t < kNumTileTypes; t++) {
        if (tiles_[t] >= 4) continue;
        std::array<int, kNumTileTypes> tmp = tiles_;
        tmp[t] += 1;
        Hand h;
        for (int i = 0; i < kNumTileTypes; i++) {
            for (int j = 0; j < tmp[i]; j++) h.add(i);
        }
        // 对于每一张候选牌，判断在相同副露数下是否已经一般型和牌。
        if (h.is_agari_regular_with_open(open_melds)) waits.push_back(t);
    }
    return waits;
}

// -------- Win hand decomposition --------

// 递归枚举所有和牌分解（4 面子 + 1 将牌）。
// 注意：内部仅按「闭手剩余张数全部消耗 + 已有将牌」终止，对面子数无显式上限——
// 外层 `decompose()` / `decompose(int)` 通过预算闭手张数（14 - 3N）来保证终止状态正好是
// 4 面子 + 1 将牌（含 N 个副露视为已成立的面子）。
void Hand::find_decompositions(int pos, std::vector<WinGroup>& current,
                               bool has_jantai,
                               std::vector<WinDecomposition>& results) const {
    while (pos < kNumTileTypes && work_[pos] == 0) pos += 1;
    if (pos >= kNumTileTypes) {
        if (has_jantai) {
            results.push_back({current});
        }
        return;
    }

    // Jantai
    if (!has_jantai && work_[pos] >= 2) {
        work_[pos] -= 2;
        current.push_back({WinGroup::Jantai, pos});
        find_decompositions(pos, current, true, results);
        current.pop_back();
        work_[pos] += 2;
    }

    // Koutsu
    if (work_[pos] >= 3) {
        work_[pos] -= 3;
        current.push_back({WinGroup::Koutsu, pos});
        find_decompositions(pos, current, has_jantai, results);
        current.pop_back();
        work_[pos] += 3;
    }

    // Shuntsu
    if (is_suit(pos) && pos % 9 <= 6 && work_[pos + 1] >= 1 && work_[pos + 2] >= 1) {
        work_[pos] -= 1; work_[pos + 1] -= 1; work_[pos + 2] -= 1;
        current.push_back({WinGroup::Shuntsu, pos});
        find_decompositions(pos, current, has_jantai, results);
        current.pop_back();
        work_[pos] += 1; work_[pos + 1] += 1; work_[pos + 2] += 1;
    }

    // If nothing extracted, this tile can't form any group -> invalid decomposition
    // (no skip branch, because for a winning hand every tile must be in a group)
}

// 将 14 张和牌分解成若干种「4 面子 + 1 将牌」的结构。
std::vector<WinDecomposition> Hand::decompose() const {
    if (total() != 14) return {};
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    std::vector<WinGroup> current;
    std::vector<WinDecomposition> results;
    find_decompositions(0, current, false, results);
    return results;
}

// 闭手 14-3N 张 + N 副露时的「(4-N) 面子 + 1 将牌」分解集合。
// open_melds==0 时回落到 `decompose()`。
std::vector<WinDecomposition> Hand::decompose(int open_melds) const {
    if (open_melds <= 0) return decompose();
    if (open_melds > 4) return {};
    int expected_total = 14 - 3 * open_melds;
    if (total() != expected_total) return {};

    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    std::vector<WinGroup> current;
    std::vector<WinDecomposition> results;
    // 复用同一个递归：因为闭手张数恰好是「(4-N) 面子 + 1 将牌」所需，
    // find_decompositions 必然在消耗光所有张时停止，自然给出 (4-N) 面子。
    find_decompositions(0, current, false, results);
    return results;
}

} // namespace mahjong
