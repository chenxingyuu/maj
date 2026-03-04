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

// -------- Shanten calculation --------

int Hand::shanten() const {
    int best = shanten_regular();
    int c = shanten_chiitoitsu();
    if (c < best) best = c;
    int k = shanten_kokushi();
    if (k < best) best = k;
    return best;
}

int Hand::shanten_with_open_melds(int open_melds) const {
    // For open hands, chiitoitsu/kokushi are not valid patterns,
    // so we only consider regular hand structure but start with
    // the given number of already-completed melds.
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    int best = 8;
    int mentsu = open_melds;
    if (mentsu > 4) {
        mentsu = 4;
    }
    scan_regular(0, mentsu, 0, false, best);
    return best;
}

void Hand::scan_regular(int pos, int mentsu, int partial, bool has_jantai, int& best) const {
    int jp = has_jantai ? 1 : 0;
    int eff = std::min(partial + jp, 5 - mentsu);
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

int Hand::shanten_regular() const {
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    int best = 8;
    scan_regular(0, 0, 0, false, best);
    return best;
}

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
        if (h.shanten() == -1) {
            waits.push_back(t);
        }
    }
    return waits;
}

std::vector<int> Hand::waiting_tiles_with_open_melds(int open_melds) const {
    std::vector<int> waits;
    if (shanten_with_open_melds(open_melds) != 0) return waits;
    for (int t = 0; t < kNumTileTypes; t++) {
        if (tiles_[t] >= 4) continue;
        std::array<int, kNumTileTypes> tmp = tiles_;
        tmp[t] += 1;
        Hand h;
        for (int i = 0; i < kNumTileTypes; i++) {
            for (int j = 0; j < tmp[i]; j++) h.add(i);
        }
        if (h.shanten_with_open_melds(open_melds) == -1) {
            waits.push_back(t);
        }
    }
    return waits;
}

// -------- Win hand decomposition --------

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

std::vector<WinDecomposition> Hand::decompose() const {
    if (total() != 14) return {};
    std::copy(tiles_.begin(), tiles_.end(), work_.begin());
    std::vector<WinGroup> current;
    std::vector<WinDecomposition> results;
    find_decompositions(0, current, false, results);
    return results;
}

} // namespace mahjong
