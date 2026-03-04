#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include "game.h"
#include "hand.h"

namespace py = pybind11;
using namespace mahjong;

// Python 绑定模块：
// - 暴露 C++ 的核心类型（Action/Player/Game 等）
// - 提供便于强化学习使用的观测接口（手牌数组、听牌等）
PYBIND11_MODULE(mahjong_cpp, m) {
    m.doc() = "Japanese Mahjong engine for reinforcement learning";

    // Enums
    py::enum_<ActionType>(m, "ActionType")
        .value("Discard", ActionType::Discard)
        .value("Chi", ActionType::Chi)
        .value("Pon", ActionType::Pon)
        .value("Ankan", ActionType::Ankan)
        .value("Minkan", ActionType::Minkan)
        .value("Kakan", ActionType::Kakan)
        .value("Riichi", ActionType::Riichi)
        .value("Tsumo", ActionType::Tsumo)
        .value("Ron", ActionType::Ron)
        .value("Pass", ActionType::Pass)
        .value("Kyushukyuhai", ActionType::Kyushukyuhai)
        .export_values();

    py::enum_<Phase>(m, "Phase")
        .value("GAME_OVER", Phase::GAME_OVER)
        .value("ROUND_START", Phase::ROUND_START)
        .value("AFTER_DRAW", Phase::AFTER_DRAW)
        .value("AFTER_CHI_PON", Phase::AFTER_CHI_PON)
        .value("AFTER_DISCARD", Phase::AFTER_DISCARD)
        .value("AFTER_ANKAN", Phase::AFTER_ANKAN)
        .value("AFTER_KAKAN", Phase::AFTER_KAKAN)
        .export_values();

    py::enum_<MeldType>(m, "MeldType")
        .value("Chi", MeldType::Chi)
        .value("Pon", MeldType::Pon)
        .value("Minkan", MeldType::Minkan)
        .value("Ankan", MeldType::Ankan)
        .value("Kakan", MeldType::Kakan)
        .export_values();

    // Action
    py::class_<Action>(m, "Action")
        .def(py::init<>())
        .def_readwrite("type", &Action::type)
        .def_readwrite("tile", &Action::tile)
        .def_readwrite("target", &Action::target)
        .def("__repr__", [](const Action& a) { return action_to_string(a); });

    // Meld
    py::class_<Meld>(m, "Meld")
        .def(py::init<>())
        .def_readonly("type", &Meld::type)
        .def_readonly("tile_count", &Meld::tile_count)
        .def_readonly("from_who", &Meld::from_who)
        .def("is_open", &Meld::is_open)
        .def("is_kan", &Meld::is_kan)
        .def("first_tile_type", &Meld::first_tile_type)
        .def("get_tiles", [](const Meld& m) {
            std::vector<int> v;
            for (int i = 0; i < m.tile_count; i++) v.push_back(m.tiles[i]);
            return v;
        });

    // Player
    py::class_<Player>(m, "Player")
        .def_readonly("score", &Player::score)
        .def_readonly("seat_wind", &Player::seat_wind)
        .def_readonly("riichi", &Player::riichi)
        .def_readonly("double_riichi", &Player::double_riichi)
        .def_readonly("melds", &Player::melds)
        .def_readonly("discards", &Player::discards)
        .def("is_menzen", &Player::is_menzen)
        .def("drawn_tile", &Player::drawn_tile)
        .def("is_tenpai", [](const Player& p) {
            return p.hand.is_tenpai();
        })
        .def("waiting_tiles", [](const Player& p) {
            return p.hand.waiting_tiles();
        })
        .def("get_hand_tiles", [](const Player& p) {
            return p.hand_tiles;
        })
        .def("get_hand_counts", [](const Player& p) -> py::array_t<int> {
            py::array_t<int> arr(kNumTileTypes);
            auto buf = arr.mutable_unchecked<1>();
            for (int i = 0; i < kNumTileTypes; i++) {
                buf(i) = p.hand.count(i);
            }
            return arr;
        });

    // YakuResult
    py::class_<YakuResult>(m, "YakuResult")
        .def_readonly("name", &YakuResult::name)
        .def_readonly("han", &YakuResult::han)
        .def_readonly("is_yakuman", &YakuResult::is_yakuman);

    // RoundResult
    py::class_<RoundResult>(m, "RoundResult")
        .def_readonly("is_draw", &RoundResult::is_draw)
        .def_readonly("draw_type", &RoundResult::draw_type)
        .def_readonly("winners", &RoundResult::winners)
        .def_readonly("losers", &RoundResult::losers)
        .def_readonly("dealer_repeat", &RoundResult::dealer_repeat)
        .def_readonly("han", &RoundResult::han)
        .def_readonly("fu", &RoundResult::fu)
        .def_readonly("base_points", &RoundResult::base_points)
        .def_readonly("total_points", &RoundResult::total_points)
        .def_readonly("is_yakuman", &RoundResult::is_yakuman)
        .def_readonly("yakuman_count", &RoundResult::yakuman_count)
        .def_readonly("limit_name", &RoundResult::limit_name)
        .def_readonly("yakus", &RoundResult::yakus)
        .def_readonly("is_tsumo", &RoundResult::is_tsumo)
        .def_readonly("winner", &RoundResult::winner)
        .def_readonly("loser", &RoundResult::loser)
        .def("get_score_changes", [](const RoundResult& r) -> py::array_t<int> {
            py::array_t<int> arr(4);
            auto buf = arr.mutable_unchecked<1>();
            for (int i = 0; i < 4; i++) buf(i) = r.score_changes[i];
            return arr;
        });

    // StepResult
    py::class_<StepResult>(m, "StepResult")
        .def_readonly("round_over", &StepResult::round_over)
        .def_readonly("game_over", &StepResult::game_over)
        .def_readonly("round_result", &StepResult::round_result);

    // Game
    py::class_<Game>(m, "Game")
        .def(py::init<>())
        .def(py::init<uint64_t>())
        .def("reset", &Game::reset)
        .def("reset_with_wall", &Game::reset_with_wall,
             py::arg("tiles"),
             R"pbdoc(
重置整场对局并使用完全自定义的牌山。

参数
------
tiles: List[int] / numpy.ndarray[int]
    长度必须为 NUM_TILES (136)，内容必须是 0..135 的一个排列，
    即每张物理牌恰好出现一次。牌山与王牌的布局遵循引擎默认规则：
    - 可摸牌山: tiles[0..121]
    - 王牌:     tiles[122..135]
        - 表 Dora 指示牌: tiles[130], 128, 126, 124, 122
        - 里 Dora 指示牌: tiles[131], 129, 127, 125, 123
        - 岭上牌:         tiles[135], 134, 133, 132
)pbdoc")
        .def("step", &Game::step)
        .def("current_player", &Game::current_player)
        .def("phase", &Game::phase)
        .def("is_game_over", &Game::is_game_over)
        .def("round_wind", &Game::round_wind)
        .def("round_number", &Game::round_number)
        .def("honba", &Game::honba)
        .def("riichi_sticks", &Game::riichi_sticks)
        .def("dealer", &Game::dealer)
        .def("turn_count", &Game::turn_count)
        .def("last_discard", &Game::last_discard)
        .def("last_discard_player", &Game::last_discard_player)
        .def("legal_actions", &Game::legal_actions, py::return_value_policy::reference_internal)
        .def("get_scores", [](const Game& g) -> py::array_t<int> {
            auto scores = g.get_scores();
            py::array_t<int> arr(4);
            auto buf = arr.mutable_unchecked<1>();
            for (int i = 0; i < 4; i++) buf(i) = scores[i];
            return arr;
        })
        .def("get_player", [](const Game& g, int idx) -> const Player& {
            return g.players()[idx];
        }, py::return_value_policy::reference_internal)
        .def("get_wall_remaining", [](const Game& g) {
            return g.wall().remaining();
        })
        .def("get_dora_indicators", [](const Game& g) {
            std::vector<int> doras;
            for (int i = 0; i < g.wall().dora_count(); i++) {
                doras.push_back(g.wall().dora_indicator(i));
            }
            return doras;
        })
        .def("ron_waiting_tiles", &Game::ron_waiting_tiles);

    // Tile utility functions
    m.def("tile_type", &tile_type);
    m.def("tile_index", &tile_index);
    m.def("tile_to_string", &tile_to_string);
    m.def("tile_type_to_string", &tile_type_to_string);
    m.def("is_red_dora", &is_red_dora);
    m.def("dora_from_indicator", &dora_from_indicator);

    // Hand analysis helper: given per-tile counts and open melds,
    // return (shanten, waiting_tiles) for regular / mixed hand.
    m.def("analyze_hand", [](py::array_t<int> counts, int open_melds) {
        auto buf = counts.unchecked<1>();
        if (buf.shape(0) != kNumTileTypes) {
            throw std::runtime_error("counts array must have length NUM_TILE_TYPES");
        }
        Hand h;
        for (int i = 0; i < kNumTileTypes; i++) {
            int c = buf(i);
            for (int j = 0; j < c; j++) {
                h.add(i);
            }
        }
        int shanten_value;
        std::vector<int> waits;
        if (open_melds <= 0) {
            shanten_value = h.shanten();
            waits = h.waiting_tiles();
        } else {
            shanten_value = h.shanten_with_open_melds(open_melds);
            waits = h.waiting_tiles_with_open_melds(open_melds);
        }
        return py::make_tuple(shanten_value, waits);
    });

    // Constants
    m.attr("NUM_TILE_TYPES") = kNumTileTypes;
    m.attr("NUM_TILES") = kNumTiles;
}
