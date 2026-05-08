# BUGS.md — maj 麻将引擎已知问题清单

> 本文件用于追踪代码评审中发现的问题，按严重程度分级。修复时请在条目标题前加 `~~`、附 commit/PR 链接。
>
> - **生成时间**：2026-05-08
> - **评审范围**：working tree（含未提交修改）
> - **验证方式**：`uv run pytest tests/ -q`（26/26 通过）+ `mahjong_tests`（71/71 通过）+ 端到端随机对局压测

## 状态总览

| 级别 | 总数 | 已修复 | 待修 | 说明 |
|---|---|---|---|---|
| CRITICAL | 5 | **5** (C-1 ～ C-5) | **0** | 引擎在真实对局中无法正确进行/收敛——已全部修复 |
| HIGH | 7 | **6** (H-1 ～ H-3, H-5 ～ H-7) | **1** | 仅 H-4（双家荣和）待修 |
| MEDIUM | 10 | 0 | 10 | RL 训练正确性、工程实践、文档/CI 漂移 |
| LOW | 6 | 0 | 6 | 风格、防御式编程、易混淆命名 |

### 已修复

| ID | 标题 | Commit | 回归测试 |
|---|---|---|---|
| C-1 | 开放手永远无法和牌 | `a8f780a` | `tests/cpp/test_hand.cpp::IsAgariWithOpenMelds*`、`tests/python/test_open_hand_win.py::test_open_hand_can_win` |
| C-2 | `Hand::is_tenpai` 不感知副露 | `a8f780a` | `tests/cpp/test_hand.cpp::IsTenpaiWithOpenMeldsTrue`、`tests/python/test_open_hand_win.py::test_open_hand_can_reach_tenpai` |
| C-3 | `do_draw` 在引发流局后破坏 phase | `2a581a6` | `tests/python/test_state_machine.py::test_phase_never_stays_at_round_start_after_step` |
| C-4 | `generate_call_actions` 在空墙时双调用 `start_round` | `2a581a6` | `tests/python/test_state_machine.py::test_round_starts_exactly_once_per_round_transition` |
| C-5 | `Wall::set_tiles` 不校验排列合法性 | `6ccb459` | `tests/python/test_wall_validation.py`（7 用例） |
| H-1 | 海底/河底同条件，错置一番 | `0a38b7b` | `tests/cpp/test_yaku.cpp::HaiteiHouteiMutuallyExclusive` |
| H-2 | yaku.h 中 RuleConfig 重载只有声明 | `86e22d4` | 编译保护（删除悬空声明） |
| H-3 | Ron 重复赋值 + 隐藏的"立直棒池被双扣"漏点 | `0a38b7b` | `tests/python/test_score_conservation.py::test_total_score_conserves_across_full_hanchan` |
| H-6 | 平和符数没有特判 | `86e22d4` | `tests/jsonl/scores.jsonl` 新增 3 条 pinfu 用例 + 修正 5 条原 pinfu-tsumo 案例 |
| H-5 | 振听：同巡 + 立直 + 自家河 + 开放手（C-2） | `0729006` | `tests/cpp/test_game.cpp::SameTurnFuritenAfterPass`、`RiichiFuritenPersistsAfterOwnDraw`；`tests/python/test_furiten_same_turn_riichi.py` |
| H-7 | `calculate_hand_score` 用 `seat_wind==0` 隐式判庄，语义歧义 | `5686734` | `tests/python/test_calculate_hand_score_dealer.py`（3 用例） |

---

## CRITICAL

### ~~C-1. 开放手（吃/碰/杠后）永远无法和牌~~ — **已修复 (commit a8f780a)**

- **位置**：`src/hand.cpp:245`、`src/game.cpp:1119-1149`
- **现象**：`Hand::is_agari()` 第一行 `if (total() != 14) return false;`，但 `Player::hand` 只持有闭手张数。一名吃过一次的玩家闭手仅 10 张，加上听牌中那张也只有 11–12 张，永远 ≠ 14。`Game::can_tsumo` / `Game::can_ron` 都依赖 `is_agari()`，于是开放手永远不被允许和牌。
- **实测（修复前）**：100 局随机对局开放手和牌 0 次（总和牌 1 次）；50 局开放手听牌 0 次。
- **修复方案**：`Hand` 新增 `is_agari(int open_melds)` / `decompose(int open_melds)` 重载，按"闭手张数 14-3N + 副露 N"判定；`Game::can_tsumo` / `can_ron` / `end_round_win` / `find_best_yaku` 一律传入 `players_[i].melds.size()`。
- **回归测试**：`tests/cpp/test_hand.cpp::IsAgariWithOpenMelds*` + `tests/python/test_open_hand_win.py::test_open_hand_can_win`。

### ~~C-2. `Hand::is_tenpai` 不感知副露~~ — **已修复 (commit a8f780a)**

- **位置**：`src/hand.h:59`、`src/hand.cpp:303`
- **现象**：`is_tenpai()` 调 `shanten() == 0`，而 `shanten()` 仅遍历闭手。带来三个连锁后果：
  1. `Player.is_tenpai()`（pybind 暴露）对开放手永远返回 false
  2. 荒牌流局的"听牌罚分"对开放手玩家始终按"不听"处理
  3. `is_furiten` 第一行就放行（见 H-5 / C-2 的依赖路径）
- **修复方案**：`Hand` 新增 `is_tenpai(int open_melds)` / `waiting_tiles(int open_melds)` 重载；`Game::is_furiten`、`end_round_draw`（听牌罚分）、`bindings.cpp` 中 `Player.is_tenpai/waiting_tiles` 全部改走副露感知版本。
- **回归测试**：`tests/cpp/test_hand.cpp::IsTenpaiWithOpenMeldsTrue` + `tests/python/test_open_hand_win.py::test_open_hand_can_reach_tenpai`。

### ~~C-3. `do_draw` 在引发流局后破坏 phase~~ — **已修复 (commit ce864c5+)**

- **位置**：`src/game.cpp:154-173`
- **现象**：

  ```cpp
  if (tid < 0) {
      auto result = end_round_draw(DrawReason::Exhaustive);
      phase_ = result.game_over ? Phase::GAME_OVER : Phase::ROUND_START;  // 错误
      return;
  }
  ```

  `end_round_draw` 内部已经 `advance_round + start_round → do_draw(dealer)`，把 `phase_` 设回 `AFTER_DRAW`。这一行又强行改回 `ROUND_START`，导致下一局开始时 `legal_actions_` 已就绪但 `phase()` 返回 `ROUND_START`，外部读到不一致状态。
- **修复方案**：删去 `do_draw` 内对 `phase_` 的 post-end_round_draw 覆写，统一由 `end_round_*` 负责 phase。当前所有 `do_draw` 调用方都已 pre-check `wall_.is_empty()`，所以这是潜在 latent bug，但 invariant 测试现在能保护。
- **回归测试**：`tests/python/test_state_machine.py::test_phase_never_stays_at_round_start_after_step`。

### ~~C-4. `start_round` 双重调用导致重新洗牌~~ — **已修复 (commit ce864c5+)**

- **位置**：`src/game.cpp:473-491`
- **现象**：

  ```cpp
  if (legal_actions_.size() == 1 && legal_actions_[0].type == ActionType::Pass) {
      int next = (discarding_player + 1) % 4;
      if (wall_.is_empty()) {
          auto result = end_round_draw(DrawReason::Exhaustive);
          if (result.game_over) {
              phase_ = Phase::GAME_OVER;
          } else {
              start_round();        // <-- end_round_draw 已经调过 start_round
          }
          return;
      }
      do_draw(next);
  }
  ```

  二次 `start_round()` 会再次 `Wall().shuffle()` 并重新发牌，**额外消费一次 RNG**。
- **实测（修复前）**：随机 seed=0 跑到 step=91 即触发，单次「局结束」对应 2 次 `start_round`。
- **修复方案**：直接删去多余的 `start_round()`；统一由 `end_round_*` 负责。新增 `Game::round_start_count()` 探针 + `tests/python/test_state_machine.py::test_round_starts_exactly_once_per_round_transition` 作为回归。

### ~~C-5. `Wall::set_tiles` 实质未做合法性校验~~ — **已修复**

- **位置**：`src/wall.cpp:14-30`
- **现象**：注释承诺校验 `[0, 136)` 排列，实际只 `std::sort` 了一份拷贝就拷回 `tiles_`，**没有与 `iota(0..135)` 比较**。重复 / 越界都能静默通过。
- **修复方案**：在已经排序的副本上逐位与 `i` 比对，任一位置不等就抛 `std::invalid_argument`（同时覆盖重复、越界两类错误）。
- **回归测试**：`tests/python/test_wall_validation.py` 7 个用例覆盖：合法排列接收、长度过短/过长、重复元素、负数、越界高值、随机 shuffle 排列。

---

## HIGH

### ~~H-1. `is_haitei` 与 `is_houtei` 同条件设置~~ — **已修复 (commit 0a38b7b)**

- **位置**：`src/game.cpp:1355-1358`、`src/yaku.cpp:490-492 / 651-653`
- **现象**：

  ```cpp
  ctx.is_haitei = wall_.is_empty() || wall_.remaining() == 0;
  ctx.is_houtei = ctx.is_haitei;
  ```

  海底摸月 = 自摸最后一张；河底捞鱼 = 荣和最后一张打出。当前在最后一巡的任意和牌都会**同时获得海底 + 河底两个役**（多 1 番）。
- **修复方案**：
  - `build_win_context` 按 `win_type` 拆分两条 flag：`is_haitei = wall_empty && win_type==Tsumo`，`is_houtei = wall_empty && win_type==Ron`。
  - `yaku.cpp` 在加役前再做一次 win_type 防御性 guard，即便上游 ctx 错置也不会双计。
- **回归测试**：`tests/cpp/test_yaku.cpp::HaiteiHouteiMutuallyExclusive`——同时把两个 flag 置 true，按 win_type 验证只计入一个。

### ~~H-2. yaku 的 RuleConfig 重载只有声明、没有实现~~ — **已修复 (commit 86e22d4)**

- **位置**：`src/yaku.h:107-115`
- **现象**：声明了 `evaluate_yaku/_chiitoitsu_/_kokushi_` 的 `const RuleConfig&` 重载，但 `yaku.cpp` 通篇只实现了不带 config 的版本。任何外部调用都会 link error；目前没人调用，所以隐蔽。
- **决策**：审查 `RuleConfig` 全部字段，发现没有任何"yaku 时刻才生效"的字段（`allow_*_yakuman`/`enable_*_draw` 等都在 score / game 层使用），说明这些重载从一开始就是**伪扩展点**。直接删除悬空声明，`yaku.h` 也同步去掉 `#include "rule_config.h"`。日后若真要做 config-aware 役判定（开放食断、加役开关之类），再补完整实现把 config 贯穿。
- **回归保护**：删除后 72/72 C++ + 36/36 Python 测试通过；编译器自身充当回归测试——任何残留调用立即 link error。

### ~~H-3. `end_round_win` 重复赋值，疑似合并残留~~ — **已修复 (commit 0a38b7b)**

- **位置**：`src/game.cpp:1448-1457`
- **表面现象**：重复给 `score_changes[winner]` 赋同值，第二行注释却说 "loser"。
- **隐藏的真实漏点**：`score.total_points` 包含 `riichi_bonus = riichi_sticks_ * deposit`（赢家应从池中拿到的部分），原代码却让点炮者承担整个 `total_points`：

  ```cpp
  sr.round_result.score_changes[loser] = -score.total_points;  // 含 riichi_bonus, 错!
  ```

  立直棒在宣告时已从立直玩家自身扣除入池，再让点炮者付一份相当于把 `riichi_bonus` 从场上抽走。**实测**：跑 80 个 seed 的完整对局，每出现一次"立直后被 ron"事件，四家终局总分就少 1000 点（80 个 seed 中 7 个出现漂移）。
- **修复方案**：
  - 删除重复行；
  - 点炮者只承担 `score.total_points - riichi_bonus`，对应"基础点 *4 + 本场费"。立直池由赢家从牌池接收并清零。
- **回归测试**：`tests/python/test_score_conservation.py::test_total_score_conserves_across_full_hanchan`——80 个 seed 跑到对局结束，断言 `sum(scores) + riichi_pot == 100000`。修复前 7 个 seed 漂移，修复后 0。

### H-4. 双家荣和（Double Ron）未支持

- **位置**：`src/game.cpp:415-432`
- **现象**：`generate_call_actions` 中如果有多个 Ron 候选，只挑离打牌者最近的那个（head-bump 取头跳），不支持"二家和了同时支付"。
- **修复方向**：增加 `RuleConfig.enable_double_ron` 开关，并在 `end_round_win` 中支持多名 winner 同时结算。

### ~~H-5. 振听只实现了"自家舍牌振听"~~ — **已修复 (commit 0729006)（同巡 + 立直 + 自家河 + 开放手）**

- **位置**：`src/player.h`（`furiten_same_turn` / `furiten_riichi_ron`）、`src/game.cpp`（`handle_pass`、`do_draw`、`is_furiten`）、`src/player.cpp`（`reset_for_round`）
- **历史现象**：
  - 开放手：`is_tenpai` 不感知副露导致不振听 — **已随 C-2 修复**。
  - **同巡振聴**：可荣和且未处于振听时却 Pass，至下次自摸前仍应不可荣和 — **此前未实现**。
  - **立直振聴**：立直后对河见送，本局内不可荣和（仅可自摸）— **此前未实现**。
- **修复方案**：
  - `Player::furiten_same_turn`：在 `handle_pass` 中当 `phase==AFTER_DISCARD` 且 `can_ron && !is_furiten`（即荣和曾出现在合法动作中）且未立直时置位；在 `do_draw` 为该家摸入山牌后置 `false`。
  - `Player::furiten_riichi_ron`：同上但 `riichi==true` 时置位；**仅**在 `reset_for_round` 清除（本局持续）。
  - `is_furiten`：在自家河振听检查之前，若上述任一为真则直接振听。
- **回归测试**：`tests/cpp/test_game.cpp`（同巡：见送后振听 → P2 再摸牌后解除；立直：见送后摸牌仍荣和不可）；`tests/python/test_furiten_same_turn_riichi.py`（脚本化牌山 + 见送断言）。

### ~~H-6. 平和符数没有特判~~ — **已修复 (commit 86e22d4)**

- **位置**：`src/score.cpp::calculate_score`（pinfu 覆写分支）
- **现象**：注释承诺了 "pinfu tsumo = 20fu, pinfu ron = 30fu"，实现没做。平和自摸（门清+全顺+两面+将牌非役牌）：底符 20 + 自摸 +2 = 22 → 进位到 30。**正确应为 20 符**。
- **修复方案**：在 `calculate_score` 计算完 fu 后扫一次 `yaku_result.eval.yakus`，若发现 Pinfu 就按 `win_type` 强制覆写：`Tsumo → 20`，`Ron → 30`。
- **回归测试**：`tests/jsonl/scores.jsonl` 新增 3 条 pinfu 案例（子家 pinfu 自摸/荣和、庄家 pinfu 自摸），同时修正 5 条原本受此 bug 污染的旧 case（`expected_fu` 30 → 20，total_points 也按新 fu 重算）。

### ~~H-7. `bindings.cpp::calculate_hand_score` 用 `seat_wind == 0` 判庄~~ — **已修复 (commit 5686734)**

- **位置**：`src/bindings.cpp::calculate_hand_score`
- **现象**：`is_dealer = (seat_wind == 0)`。引擎内部 `seat_wind ∈ {0..3}`（0=东=庄）是自洽的，但 Python 调用方对该字段语义存在歧义——「自风=东风牌种」与「席位=东家」两种解读对应完全不同的点棒系数（庄家 6× / 子家 4×）。
- **修复方案**：
  - 函数签名新增可选 `is_dealer: Optional[bool]`。`None` 时按 `seat_wind == 0` 推导（旧调用者无感知）；显式给值则以参数为准。
  - docstring 明确 `seat_wind / round_wind` 是席位序号 0..3，不是「自风牌种」。
- **回归测试**：`tests/python/test_calculate_hand_score_dealer.py`：默认推导（庄家点数 > 子家）+ 显式 `is_dealer=False` 覆盖 `seat_wind=0` + 显式 `is_dealer=True` 覆盖 `seat_wind=1`，三组结果交叉验证一致。

---

## MEDIUM

### M-1. RL 奖励归错玩家

- **位置**：`mahjong/env.py:169-189`
- **现象**：`round_over` 之后用 `current_player()` 取奖励：

  ```python
  if result.round_over:
      cp = self._game.current_player()
      reward = float(changes[cp]) / 1000.0
  ```

  但 `end_round_*` 已经 `advance_round + start_round`，`current_player_` 已推进到下一局庄家。reward 被记到**新一局庄家**头上而不是本步执行动作的玩家。`game_over` 分支同问题。
- **后果**：RL 训练目标完全失真。
- **修复方向**：用 `result.round_result.winner / loser`（或保存动作执行前的 current_player）来归奖励。

### M-2. CI 中两个 workflow 共用同一脚本但语义将冲突

- **位置**：`scripts/validate-repo.sh`（未提交修改）、`.github/workflows/harness-quality-gates.yml`、`.github/workflows/validate-repo.yml`（未提交）
- **现象**：未提交版本把 `validate-repo.sh` 从"harness 文件清单校验"改成"docs-sync 门"。但已提交的 `harness-quality-gates.yml` 仍调用同一个脚本期望它做 harness 校验。提交修改后两条 workflow 跑同一脚本但语义不同，且新版会因任何无文档变更的 PR 而 FAIL，破坏 harness-quality-gates。
- **修复方向**：拆成 `scripts/harness-surface-check.sh` 与 `scripts/docs-sync-gate.sh`；两条 workflow 各自调用自己的脚本。

### M-3. `validate-repo.sh` 隐式依赖 `rg`

- **位置**：`scripts/validate-repo.sh`
- **现象**：用 `rg` 搜 `[docs-skip:...]` 以及过滤路径。GitHub Ubuntu runner 默认没装 ripgrep，CI 会因 `rg: command not found` 报错。本地装了 ECC 的人不会发现。
- **修复方向**：改用 `grep -E`，或在 workflow 加 `sudo apt-get install -y ripgrep`。

### M-4. 动作 ID 偏移与注释不一致

- **位置**：`mahjong/env.py:12-31`
- **现象**：文件顶端注释 "122-155: 立直 + 打出牌种 0-33"，下方常量 `RIICHI_OFFSET=123` 范围实际为 123–156；PON 区间 55–88（34 个）但注释写"21 种"。
- **修复方向**：以常量为准重写注释；或把 RIICHI 起点改成 122 并相应让出 1 个槽位。

### M-5. `score.cpp::calculate_score` 传 `Hand()` 占位

- **位置**：`src/score.cpp:156-158`
- **现象**：

  ```cpp
  sr.fu = calculate_fu(yaku_result.eval.yakus.empty() ? Hand() : Hand(), // placeholder
                       yaku_result.decomposition, ctx, yaku_result.wait_type);
  ```

  `calculate_fu` 内部根本不读 hand 参数，三元两边都是 `Hand()`。死参数 + 死分支。
- **修复方向**：删除 `calculate_fu` 的 `Hand` 形参；调用处一并清理。

### M-6. CLAUDE.md 的构建命令与现实不符

- **位置**：`CLAUDE.md:7-10`
- **现象**：写"`uv run python setup.py build_ext --inplace`"，但仓库无 `setup.py`，构建实际是 scikit-build-core + `make build`（产出 `build/src/mahjong_cpp*.so` 复制到根目录）。
- **修复方向**：更新文档为：

  ```bash
  make build              # CMake + 复制 .so 到仓库根
  uv pip install -e .     # scikit-build-core 安装
  ```

### M-7. `tile.h` 三元牌符号与注释不一致

- **位置**：`src/tile.h:32-34`
- **现象**：

  ```cpp
  constexpr int kHaku = 31;  // 發
  constexpr int kHatsu = 32; // 白
  constexpr int kChun = 33;  // 中
  ```

  变量名 `Haku`（白）= 31，注释却写"發"；`Hatsu`（發）= 32，注释却写"白"。
- **判别**：从 `dora_from_indicator` 的 31→32→33→31 旋转和 `is_green_tile(t == kHatsu)` 反推，**值是对的，注释是错的**。
- **修复方向**：把注释改回 `kHaku=31 // 白`、`kHatsu=32 // 發`。

### M-8. `dist/` 不在 .gitignore；`.so` 长期留在仓库根

- **位置**：`.gitignore`、`Makefile:25`
- **现象**：`Makefile` build 后 `cp build/src/mahjong_cpp*.so .`，根目录长期持有 ABI 版本绑定的 `.so`（995 KB）。换 Python 版本（如 3.13）会与已有 `build_py313/` 不一致。`dist/` 目录也未被 ignore。
- **修复方向**：`.gitignore` 增加 `dist/`；考虑改让 `make build` 不复制 `.so`，由 `pip install -e .` 负责。

### M-9. 大量"为说而说"的中文注释，违反项目自身规则

- **位置**：`src/game.cpp`、`src/yaku.cpp` 等
- **现象**：CLAUDE.md 明确写"Do NOT add comments that just narrate what the code does"，但实际几乎每行都是 narrate-style 注释，例如：

  ```cpp
  int idx = 1;
  // 遍历碰动作的目标牌种。
  int count = 0;
  ```

  ```cpp
  // 移除手牌。
  p.remove_tile(tid);
  // 添加舍牌。
  p.discards.push_back(tid);
  ```

  稀释信号、增加 diff 噪声、且遮盖了真正需要解释的部分（H 类多数 bug 没有任何说明）。
- **修复方向**：系统性清扫，留下"why / 约束 / 性能权衡 / 规则差异"的注释，删除"重复 what"的注释。

### M-10. `ron_waiting_tiles` 在循环里重复调 `is_furiten`

- **位置**：`src/game.cpp:1338-1346`
- **现象**：

  ```cpp
  for (int t = 0; t < kNumTileTypes; ++t) {
      if (can_ron(player, t) && !is_furiten(player)) {  // is_furiten 不依赖 t
          waits.push_back(t);
      }
  }
  ```

  `is_furiten` 是 O(discards) 的，每张候选牌都重算一次。
- **修复方向**：提到循环外，或加 memoization。

---

## LOW

### L-1. `Hand::add/remove` 不做边界检查
- **位置**：`src/hand.cpp:12-13`
- **风险**：外部传错 `tile_type` 会越界写。
- **建议**：`assert(0 <= t && t < kNumTileTypes)` 或 `if` 守卫。

### L-2. `round_wind_` 与 `round_number_` 同时维护，存在漂移风险
- **位置**：`src/game.h:135-136`、`src/game.cpp:1579-1595`
- **建议**：让 `round_wind()` 直接 `return round_number_ / 4`，删掉成员。

### L-3. 天和判定使用 `turn_count_ <= 1`
- **位置**：`src/game.cpp:1372`
- **现象**：理论上应为 `== 1`（dealer 首摸后才有效）。`<=` 会让"未发牌就 tsumo"也算天和（不会发生，但语义松）。
- **建议**：改成 `== 1`。

### L-4. 两个 `is_red_dora` 语义重叠
- **位置**：`src/tile.h:83-86`（按 `tile_index == 0`）、`src/game.cpp:79-88`（按 `RuleConfig.num_red_*`）
- **建议**：文档说明两者关系；建议只保留 `Game::is_red_dora` 作为对外接口，`tile.h` 的版本改为 `is_default_red_dora` 或私有。

### L-5. `Action::Nuki` 在 `step()` switch 中 default 静默 break
- **位置**：`src/game.cpp:543-544`
- **现象**：调试时拿不到提示。
- **建议**：加 `assert(false && "Nuki not supported")` 或日志。

### L-6. `tests/python/test_env.py` 第 7 行 hardcode 绝对路径
- **位置**：`tests/python/test_env.py:7`
- **现象**：`sys.path.insert(0, "/Users/chenxingyu/work/chenxingyu/maj")`，CI 上路径不存在。
- **建议**：删除该行；依赖 `uv pip install -e .` 已注册的入口。

---

## 建议的修复顺序

1. **C-1 + C-2 + H-5** 一次性修复 `is_agari` / `is_tenpai` / `is_furiten` 的副露感知；同时新增"开放手吃 + 和牌"和"开放手振听"的端到端 jsonl 测试。
2. **C-3 + C-4** 重构 `do_draw` 与 `generate_call_actions` 在引发流局后的状态约定，确保 `end_round_*` 唯一负责 `advance_round + start_round + phase_`。
3. **C-5** 给 `Wall::set_tiles` 加真正的排列校验。
4. **H-1 + H-2 + H-6** 修正 haitei/houtei、补全 RuleConfig 重载实现、加平和符数特判。
5. **M-1** 修正 RL 奖励归属玩家。
6. **M-2 + M-3** 拆分 docs-sync 与 harness gate，不要让 CI 共用同一脚本。
7. **M-9** 系统性清理无用注释，恢复信噪比。
8. **L 类** 搭车清扫。

---

## 已修复

> 修复后请把对应条目从上面剪切到这里，附 commit hash 与修复说明。

（暂无）
