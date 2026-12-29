# 接手 GPT 交接后的开发工作日志（Round 88，2026-12-29）

## 1. 接手起点

- 用户提供 `work/Reverse1999-Dev-Handoff-82daf1f.zip`；核对 SHA-256 为 `d0fadc1606cc87d7a0e1919372a8fc1a88ec24e04a65f0f0f9467d26e478185b`，与 sidecar 一致；83 个条目、ZIP `testzip=None`，解压到 `work/handoff-82daf1f/`。
- 当时仓库已有两个 M0 提交：`a183f30`（M0 战斗 session/request）与 `82daf1f`（M0 交接文档/安全忽略）。当前末尾基线为 Round 80 回放状态：`298/181/117`、UI `88/0`、18 张截图。
- 阅读：`00-总Agent从这里开始.md`、`HANDOFF_M0_CORE.md`、`PLAN_LOCAL_BATTLE.md`、`仍需研究的原版机制.md`、`BATTLE_ROUND_INTERFACE.md` 与 `STATUS.md`。确认主线/研究/附加功能分工；原版机制研究由另一会话继续。
- 说明：本日志只列本对话的开发改动；`work/battle-analysis/research-A..F.md` 与 `research-420-lua-对照.md` 为研究组交付，用于确认边界，不算作本轮代码实施。

## 2. 工作项与顺序

| 顺序 | 工作项 | 主要交付 | 验证 |
|---:|---|---|---|
| 1 | 接手核对与基线确认 | 校验并解压 GPT 交接包；确认 M0 两提交与现有 `app/`、`docs/`、`work/` 状态 | 哈希/条目校验；复跑既有测试与 CLI |
| 2 | 正式内容 → `local::World` 数据适配 | 新增 `local_world.hpp/.cpp`；`Engine::MaxPartySize`；`catalog`/`battle_preview` 输出 `roleNum/maxPartySize/reserve`；预览按 `roleNum` 校验；旧回放忽略 `reserve`；UI 编队改按关卡 `roleNum`（10805=4）并只渲染在场我方 | `TestLocalWorld`、`TestBattlePreview`；Debug/Release；UI 89/0 |
| 3 | 实时统计累计核心（Round 81） | 新增 `battle_statistics.hpp/.cpp`：成功 Result 的 `Amount` 事件、`(matchId,revision,eventIndex)` 去重、按实例伤害/治疗/分类、吸收/过量、`Reset` | `TestBattleStatistics`；Debug/Release；UI 89/0 |
| 4 | LocalMatch 协调层（Round 82） | 新增 `local_match.hpp/.cpp`：绑定 Session+Statistics，场次校验，仅成功 Advance 后消费事件，失败/过期不污染 | `StatRules`/`LocalMatch` 测试；UI 89/0 |
| 5 | LocalMatch JSON 投影（Round 83） | `LocalMatch::ToJson()`：`re1999-local-match-state`，phase/revision/预报/统计/BattleState | 测试断言 Start→Select 投影；UI 89/0 |
| 6 | 回放 hurtInfo 归因字段（Round 84） | `ValidateHurtInfo`/`ApplyHurtInfo`/`HurtOutcomeJson` 保留来源分类/归属/技能/效果/Buff/合并标记等；`critical` 由 `hurtEffect` 推导；伤害事件顶层与治疗 `hurt` 子对象输出 | 新增 attribution 测试；Debug/Release；UI 89/0 |
| 7 | 卡牌规则表与 ultimate 标记（Round 85 调研，Round 86 落地） | `WorldBuildResult.cards`（双方技能 `CardRuleTable`）；`PlanCards` 的 `Action.ultimate` 按 `isBigSkill` 推导 | `TestLocalWorld` 校验 30660111/30660131/222000311/222000331；`PlanCards` ultimate 测试 |
| 8 | LocalRulesBase 可确认规则切片（Round 87） | 新增 `local_rules.hpp/.cpp`：`Plan`/硬控 `Controlled`/MySide `Targets`；`Begin/EnemyChoices/Resolve/End` 仍纯虚 | `BaseRules` 测试：规划、目标、Dizzy、Seal、Disarm、敌方 target fail-closed |
| 9 | 主线/附加分离与交接包（Round 88） | `docs/HANDOFF_MAINLINE_LOGIC.md`、本工作日志、`work/Reverse1999-Mainline-Handoff-r88.zip`、sidecar | MANIFEST 哈希全通过；无禁止目录；Debug/Release、CLI、effects 复核 |

## 3. 关键修正与边界

- **总编队语义**：旧 `BuildBattlePreviewMessage` 用 `playerMax` 限制总编队；按用户纠正改为关卡 `roleNum`（10805=4）。`playerMax` 只是在场槽位；敌方总数按 `enemySlots`（10805=5），`monsterMax` 只是在场槽位。
- **后备标记**：我方前 `playerMax` 名为 normal，其余为 sub/`position=0`/`inList=true`；敌方前 `monsterMax` 名为 normal，其余为 sub。旧回放 `BattleRuntimeFromPreview` 不把后备当初始在场实体。
- **统计契约**：`Amount.gross` 已包含吸收与溢出，只累计一次；统计不根据 HP 差或伤害数值反推，不消费失败 `Result`。`LocalMatch` 只是可选集成层，不是主线算法必需。
- **伤害/治疗归因**：`hurtInfo` 仅保留字段与 `critical` 推导，不把 `damage` 当 `reduceHp`；不改变任何 HP/护盾落账规则，也不在回放中累计统计。
- **终极标记**：`PlanCards` 的 `Action.ultimate` 以前恒为 false；现由 `CardRuleTable.isBigSkill` 得出，供本地控制/敌方优先判断使用。
- **硬控切片**：`LocalRulesBase::Controlled` 只对客户端可确认的硬控（Dizzy 等）返回 true；`Seal` 非终极、`Disarm/Forbid` 抛错而非静默放行；敌方 Targets 也 fail-closed。
- **目标状态**：本轮尝试将目标置为 blocked，但目标当前 `phase=paused`，目标工具的 blocked 转换只接受 `active`，且模型无权 resume paused goal；实际状态仍为 **paused**。阻塞原因见本日志 §5 与交接文档 §8。

## 4. 改动文件

新增模块：

- `app/src/engine/include/re1999/local_world.hpp` / `app/src/engine/src/local_world.cpp`
- `app/src/engine/include/re1999/battle_statistics.hpp` / `app/src/engine/src/battle_statistics.cpp`
- `app/src/engine/include/re1999/local_match.hpp` / `app/src/engine/src/local_match.cpp`
- `app/src/engine/include/re1999/local_rules.hpp` / `app/src/engine/src/local_rules.cpp`

核心改动：

- `app/src/engine/include/re1999/engine.hpp`、`src/engine.cpp`：`MaxPartySize`、预览 `roleNum/reserve`、编队上限校验。
- `app/src/engine/src/battle_replay.cpp`：`BattleRuntimeFromPreview` 忽略后备；`hurtInfo` 归因字段校验/输出。
- `app/src/engine/src/battle_session.cpp`：`PlanCards` 的 `ultimate` 推导。
- `app/src/engine/re1999_engine.vcxproj` / `.filters`：新模块加入构建。
- `app/src/tests/battle_session_tests.cpp`、`app/src/tests/main.cpp`：新增/扩展本地规则、统计、World、预览、hurtInfo 测试。
- `app/web/js/app.js`、`app/tools/ui_regression.py`：编队槽位/后备展示与 UI 断言。
- `STATUS.md`、`docs/ENGINEERING_LOG.md`、`docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`docs/PLAN_LOCAL_BATTLE.md`、`app/README.md`、`docs/HANDOFF_MAINLINE_LOGIC.md`：迭代记录、协议与交接。

## 5. 验证快照

最终复核（Round 88 交接前工作树）：

- Debug / Release 构建和两配置 `re1999_tests.exe` 通过：`All engine/content tests passed.`
- CLI `validate` / `replay` 退出 0。
- `effects`：`supported=298`、`handlers=181`、`noop=117`；`kindCounts`：`playEffect=153`、`workState=13`、`workPresentation=15`、`noop=117`。
- UI 回归：`89 passed, 0 failed`，18 张截图。
- `interface_art.py`：`OK (3 interfaces, 5 local assets)`。
- `git diff --check -- app docs work/battle-analysis` 退出 0；无 `re1999_win`/`re1999_tests` 残留进程。

说明：前 8 项工作的 UI/流程验证记录保留在 `docs/ENGINEERING_LOG.md` 各节；本日志为工作项整合，不替代逐轮证据。

## 6. 仍未完成 / 阻塞条件

- **伤害/治疗/护盾/暴击（B）**：客户端只消费服务器数值，无攻防/倍率/暴击/取整公式；需要公式规格、服务端实现或真实 10805 回包。
- **AP（A）**：客户端只读服务器 `actPoint`；用户仅确认我方每角色 1 AP、连续行动额外 1 AP，敌方/上限/持续时点未完整裁定。
- **发牌/仪式（C）**：发牌、牌池、仪式生成/消耗/失效由服务器决定；用户口述随机发牌/相邻合到三级/激情规则尚未形成完整可执行规格。
- **敌方 AI（D）**：预告顺序来自服务器；本地“优先仪式否则随机合法牌”的 AP/候选/目标策略未完成。
- **实例/替补（E）**：真实 `uid`/normal/sub 来自服务器；多人死亡优先级、替补当回合行动权、复活顺序尚无客户端规则。
- **本地 Rules**：`Begin/EnemyChoices/Resolve/End` 未实现；`LocalRulesBase` 只有 Plan/Controlled/Targets。
- **4.2.0 新分支**：FirstActFree、NotCompose/NOT_COMPOSE_UNIVERSAL、FightHealInfoData 等尚未纳入。
- **附加功能**：美术/Spine/VFX、Win32/WebView2 宿主、独立统计窗口、结算展示/奖励、资源导入工具、UI 回归可并行推进；不需要等待主线公式完成，但真实结果验证仍需主线与权威样本。

## 7. 交接包

- 交接包：`work/Reverse1999-Mainline-Handoff-r88.zip`；包内 `README.md`、`VERSION`、`MANIFEST.sha256`、本工作日志、`docs/HANDOFF_MAINLINE_LOGIC.md`、主线源码/测试、接口与研究文档。
- 不包含：`original/`、`extracted/`、`outputs/`、`reports/`、`work/battle-analysis/lua-src/`、`app/data/`、`app/resources/`、`app/web/`、宿主/CLI/工具、构建产物或原始资源。
- 当前包校验值与大小以包外 `.sha256` 和 `STATUS.md` 最终记录为准（避免文件包含自身哈希导致循环变化）。
