# 主线逻辑算法交接（Round 88 / 2026-12-29）

## 1. 交接定位

- 本文件面向接手 **本地战斗主体逻辑** 的 agent；范围是卡牌/行动规划、效果落账、Buff/Debuff 状态接口、`local::World`/`Rules`/`Session` 与伤害/治疗/护盾事件接口。
- 基线：仓库提交 `82daf1f16d786cc976f89382a1797bfd2707c690` + 本机 Round 88 工作树（含 M1/M2 数据适配、统计核心、LocalMatch、hurtInfo 归因、LocalRulesBase 等未提交增量）。
- 当前**不是完成态**：原版 A–F 研究已交付，但客户端不包含伤害/治疗/暴击/护盾数值公式、发牌/仪式生成算法、敌方 AI、实例/替补优先级的完整求解；这些边界见 §4。主体逻辑需要在这些边界上继续补全。
- 附加功能（美术显示、统计、结算展示、UI 宿主等）不需要等待主线完成，接口见 §3、§5；其它 agent 可以并行推进。
- 本交接包快照：`work/Reverse1999-Mainline-Handoff-r88.zip`；SHA-256 见同目录 `.sha256` sidecar（不写入包内，避免循环哈希）。

## 2. 主线与附加功能边界

### 2.1 主线文件（主体逻辑）

| 文件 | 职责 | 当前状态 |
|---|---|---|
| `app/src/engine/include/re1999/engine.hpp`、`src/engine.cpp` | 角色/关卡接口定义、`ContentCatalog`、`CharacterDef`/`StageDef`、`MaxPartySize`、`Engine::Load` | 已实现；`Engine::Load` 同时包含接口美术登记/校验（附加资源边界，不影响 `local_world` 对 `ContentCatalog` 的使用） |
| `app/src/engine/include/re1999/battle_rules.hpp`、`src/battle_rules.cpp` | 客户端卡牌前端规则：费用、移动、相邻合牌、万能牌升级、可出/可移、`opers` 序列化、`CardRuleTableFromCharacterJson` | 已实现；不含伤害/AI/结算 |
| `app/src/engine/include/re1999/battle_replay.hpp`、`src/battle_replay.cpp` | 权威 `RoundPacket` 校验、确定性回放、效果/状态落账、`BattleState`、事件输出、`BattleCardRules`/`GetTargetCandidates` | 已实现 298 类型/181 处理器/117 no-op；仍存在 work/no-op 审计债（见 §4） |
| `app/src/engine/include/re1999/battle_session.hpp`、`src/battle_session.cpp` | `World`、`Rules`、`Session`、阶段调度、敌方预告、控制取消、替补/全灭、`Amount`、`PlanCards` | 已实现；`Begin/EnemyChoices/Resolve/End` 由具体 `Rules` 填充 |
| `app/src/engine/include/re1999/local_world.hpp`、`src/local_world.cpp` | 正式 `ContentCatalog` → `local::World` + 双方 `CardRuleTable`；`roleNum`/`enemySlots` 决定总人数，`playerMax`/`monsterMax` 决定在场容量 | 已实现；不读原始文件、不读美术资源 |
| `app/src/engine/include/re1999/local_rules.hpp`、`src/local_rules.cpp` | `LocalRulesBase`：已确认客户端 `Plan`、硬控 `Controlled`、MySide `Targets` | 部分实现；`Begin/EnemyChoices/Resolve/End` 故意纯虚 |
| `app/src/tests/battle_session_tests.cpp` | 独立合成 Session/LocalRules/LocalMatch 规则测试 | 可独立运行；不依赖原始数据 |
| `app/src/tests/main.cpp` 中回放/卡牌/规则测试段 | `RoundPacket`、卡牌规则、效果、World 数据适配回归 | 需要本机 `app/data`/`app/resources`（包外提供） |

### 2.2 附加功能（主线不需要完成，可并行）

| 附加域 | 位置 | 与主线边界 |
|---|---|---|
| 美术/Spine/VFX/BGM/布局 | `app/web/`、`app/resources/`、`app/data/*` 的美术/资源部分、`docs/BATTLE_LAYOUT_REFERENCE.md` | 消费 `catalog`/`battle_preview`/`BattleState` 与角色/关卡资源；不改变战斗规则 |
| Win32/WebView2 宿主、控制管道、UI 回归 | `app/src/win_host/`、`app/src/cli/`、`app/tools/ui_regression.py` | 通过 JSON/命令管道适配，不是伤害/AI 算法；local 模式待具体 `Rules` 完成后接入 |
| 统计消费者/未来独立统计窗口 | `app/src/engine/include/re1999/battle_statistics.hpp`、`src/battle_statistics.cpp`、`local_match.*` 的统计集成 | 只消费成功 `Result.events` 的 `Amount`；按 `(matchId,revision,eventIndex)` 去重；不推断伤害公式；可与主线并行测试 |
| 结算展示/奖励 UI | `app/web/` 结算浮层、`endDungeon` 的展示消费；`battle_replay` 中的 `endDungeon` 规范化字段 | `EndDungeonPush` 是可选协议投影；奖励发放/星级 UI 属附加；主线只保留/传递字段 |
| 内容/美术导入与校验工具 | `app/tools/interface_art.py`、`resource_pack.py`、`build_initial_content.py` 等 | 生成/校验接口；不是战斗算法；可独立维护 |
| 原版研究归档 | `work/battle-analysis/research-*.md`、原始资源整理工具 | 只提供证据/待裁定清单；不要求主线 agent 重新解包 |
| `RoundRequest`/权威请求缓存 | `app/src/engine/round_request.*`、宿主管道 | 权威意图边界/适配；本地 `Session` 直接接收 `opers` 与 `Rules`，不依赖请求缓存 |

`LocalMatch` 是便利集成层（Session + Statistics + JSON 投影），不是主线必须依赖的核心；主体逻辑可直接使用 `World`、`Rules`、`Session`。`BattleStatistics` 与独立窗口同样不需要在主线结束时完成。

## 3. 已落地的主线能力与接口

### 3.1 数据适配

- `local::BuildWorldFromContent(content, stageId, partyIds)` 返回 `{ok, code, message, world, cards}`。
- 10805：`roleNum=4`、`playerMax=3`、`monsterMax=3`、`enemySlots` 5 个。我方前 3 名为 `normal`，第 4 名 `sub`；敌方前 3 个槽位 `normal`，后 2 个 `sub`；后备均为 `inList=true,isSub=true,position=0`。
- `World` 字段：`battle.stageId/round=1/maxRound/entities`、`limit=maxRound`、`allyCapacity=playerMax`、`enemyCapacity=monsterMax`、`mechanics`、`random`。
- `WorldBuildResult.cards` 已汇总双方技能的 `CardRuleTable`，供 `PlanCards`/规则使用。

### 3.2 卡牌与行动

- `CardRuleTable`/`CardRuleTableFromCharacterJson` 提供技能费用与 `isBigSkill`、`targetLimit`、`logicTarget`、升级链。
- `ValidateCardOpers`/`EvaluateBattleCardRules`/`PlanCards` 模拟 Move/Play/MoveUniversal、当前手牌下标、费用/AP、自动合牌；`PlanCards` 把 PlayCard 转为 `Action`，`Action.ultimate` 由 `isBigSkill` 推导。
- `Session` 已实现 Start→Select→Allies→Enemies→End 阶段、敌方可选行动追加（1024 上限保护）、锁队、受击/控制取消、行动后补位/全灭检查、每步提交后 revision、失败回滚。
- `Session` 不推断伤害/AP/发牌；这些必须由具体 `Rules` 调用 `Begin/EnemyChoices/Resolve/End` 提供。

### 3.3 有效果回放与伤害/Buff 接口

- `BattleRuntime` 保存实体 HP/护盾/Guard、Buff 字典 `buffs`、`buffDict`/`buffOwners`、手牌、计数器、资源与大量原版状态字段。
- `ApplyRoundPacket` 按 `fightStep/actEffect` 确定性回放；效果 5/6/7 维护 Buff 字典，效果 2/3/130/131/267/268/282 仅按 `hurtInfo.reduceHp`/`absorbHurtParam` 落账，不计算伤害公式。
- `hurtInfo` 事件现在保留 `hurtEffect/critical/damageFromType/fromUid/skillId/effectId/configEffect/buffActId/buffUid/hurtMergeFlag/careerRestraint/assassinate/immunityFromType`；`critical` 由 `hurtEffect∈{3,131,268}` 推导，供真实回包诊断与后续统计归因。
- `local::Amount` 是本地 Rules 向统计/演示层报告伤害/治疗的唯一推荐结构：
  `{kind, source, recipient, category, gross, absorbed, excess}`；
  `gross` 包含吸收与溢出，只计一次；`Amount::Emit` 校验非负和分量约束。
- `local::LocalRulesBase` 已实现 `Plan`/硬控 `Controlled`/MySide `Targets`；其中 `Seal` 非终极、`Disarm`/`Forbid`、敌方 `Targets` 明确抛错，避免猜测。
- `LocalMatch`/`BattleStatistics` 已准备统计消费者；本地 Rules 只需在成功 `Resolve` 中 emit `Amount`，不要在回调中直接改统计/UI。

## 4. 主线未决与阻塞（接手 agent 必须知道）

以下不是实现遗漏，而是 A–F 证据确认的**客户端缺失/待裁定边界**：

1. **伤害/治疗/护盾/暴击数值（B）**：客户端只消费服务器的 `hurtInfo.reduceHp/damage/absorbHurtParam`、`HEAL effectNum` 等，没有攻防/倍率/暴击/取整/顺序公式。`research-B.md` 给出 37 的 `damageRate=1400`、条件本源 `#400`、河盗 150%/250% 等配置证据和 S1–S9 最小样本；需要公式规格、服务端实现或真实回包，不能在主线里硬编码临时数值。
2. **初始/连续 AP（A）**：客户端只读服务器 `actPoint`；用户口述“我方每角色 1 AP、连续行动额外 1 AP”已记录，但敌方 AP、上限、生效/失效时点和连续行动挂载仍未完全裁定。`LocalRulesBase` 未写 `Begin`。
3. **发牌/牌池/仪式生成（C）**：首轮/后续发牌数量、牌池、手牌上限、随机与洗牌、仪式卡生成/占槽/消耗/失效均由服务器决定；客户端只落账 `beforeCards/teamACards` 与效果 59/60/233 等。用户口述“随机发牌、相邻同卡合到最高三级、合牌+1 激情、移动 1AP+1 激情”是产品规则线索，但仍需明确成可执行规则。
4. **敌方 AI/预告（D）**：原版 `aiUseCards`/`entityAiUseCards` 是服务器快照，客户端无 AI 权重/选择/排序。已裁定的本地规则是“优先合法仪式，否则随机合法牌；目标死亡后重选合法目标”，但 AP、合法候选、目标/嘲讽/费用策略仍需实现决策。
5. **实例/槽位/替补优先级（E）**：真实 `uid`/normal/sub 列表来自服务器 proto；`roleNum` 原版语义、多人同时死亡仅一名替补的优先级、替补当回合行动权、复活顺序没有客户端规则。当前本地按用户口径以 `roleNum` 总编队、`playerMax` 在场、`monsterMax` 敌方在场，另需明确多人死亡等边界。
6. **4.2.0 新分支（A–F 补充）**：4.2 Lua 新增 `FirstActFree`、`NotCompose`/`NOT_COMPOSE_UNIVERSAL` 合牌限制、`FightHealInfoData`（healHp/realHealHp/fromUid/reason）等；4.2 全量 `skill_config`/`skill_effect_config` 与敌方 2220xxx/231030193 数据行未重抽。是否纳入本地规则需明确版本目标。
7. **本地 Rules 尚未完成的方法**：`Begin`（初始 AP/补牌/开始效果）、`EnemyChoices`（敌方候选/合法目标/消耗）、`Resolve`（伤害/治疗/护盾/暴击/Buff/Debuff/控制触发与分段）、`End`（回合结束/持续效果/资源刷新）。`LocalRulesBase` 只提供可确认的 Plan/Controlled/Targets。
8. **效果审计债**：回放支持 298 类型，但 117 个 no-op 中仍有 24 个有 work 映射（如 15/61/87/106/132/148/159/160/269/362/364/379/380 及 11 个 `FightBuffTriggerEffect`）；306 的 LY work 语义、15 个 work-only 类型仍需补/裁定（见 `ENGINEERING_LOG.md` §6.2）。
9. **无真实 10805 权威/实战样本**：合成夹具与测试 Script 不能证明原版结果；所有结论须标注证据等级。

## 5. 接手实现建议

1. 优先实现一个具体 `LocalRules`（可继承 `LocalRulesBase`）：
   - `Plan` 继承 `PlanCards`；
   - `Controlled`/`Targets` 继承或扩展，但敌方 `Targets`/未确认控制继续 fail-closed；
   - 先以用户裁定和 A–F 证据实现 `Begin`/`EnemyChoices`，再补 `Resolve`/`End`。
2. `Resolve` 每次只推进一段并在段间重新检查控制；只修改传入 `World` 和 `Events`，不直接改阶段/回合号/isFinish。
3. 未实现的技能/机制抛出带角色、技能、机制名的异常；`Session::Advance` 会以一次 Advance 为界回滚。
4. 伤害/治疗/护盾优先用 `Amount::Emit` 表达（`source/recipient/category/gross/absorbed/excess`）；持续伤害来源填施加者，反伤来源填本次受击的反伤持有者；不要在 Rules 中累计统计。
5. 测试用 `battle_session_tests.cpp` + `TestBattleStatistics` 的合成场景增补；真实 10805 结果只在取得权威回合流后做 golden 对照，不用合成夹具宣称原版正确。
6. 版本选择：4.0/4.1 与 4.2 的差异（FirstActFree/NotCompose/HealInfo）需要明确支持范围；先完成 10805 当前基线再扩展。

## 6. 不需要主线完成的附加功能

其它 agent 可在主线未完成时并行：

- 角色/敌人 Spine、手牌图集、VFX、BGM、背景与布局；
- WebView2 宿主、命名管道、关卡选择/编队/预览 UI、目标选择交互；
- `BattleStatistics` 独立窗口、逐实例统计刷新、重开清零（可从合成 `Amount` 事件开发，当前 `LocalMatch::ToJson` 已可导出统计）；
- 结算浮层、EndDungeonPush 展示与奖励排版（`endDungeon` 字段由回放/协议保留，奖励语义不要求主线公式）；
- 资源导入/校验工具与 UI 回归脚本。

这些附加域不得反向要求主线写临时伤害/AI/发牌公式；主线完成后通过 `BattleState`/`events`/`Amount`/`endDungeon`/`BattleStatistics::ToJson` 对接即可。

## 7. 验证基线（Round 88 前）

- Debug/Release 构建和 `re1999_tests.exe` 通过。
- CLI `validate`/`replay` 退出 0；`effects` 保持 `298/181/117`（`kindCounts 153/13/15/117`）。
- UI 回归 `89 passed, 0 failed`，18 张截图。
- `interface_art.py` 通过；`git diff --check` 退出 0；无残留 `re1999_win`/`re1999_tests` 进程。
- 主线目前只完成数据适配、回放/状态、Session 调度、统计接口、LocalRulesBase 的客户端可确认切片；**不是完整本地战斗规则完成态**。

## 8. 阻塞原因与目标状态

同一阻塞条件已连续多轮存在：A–F 证据明确显示伤害/治疗/护盾/暴击公式、初始/连续 AP、发牌/仪式算法、敌方 AI、真实实例/替补优先级等核心求解不在客户端代码中，且没有真实 10805 权威回合流或用户裁定的完整本地规则。继续编写生产 `Rules` 会违反“未确认公式不得用临时数值替代”的要求。因此本轮完成主线/附加边界与交接包后尝试把目标置为 blocked；但当前目标 `phase=paused`，目标工具的 blocked 转换只接受 active，且模型无权 resume paused goal，目标实际停在 **paused**。待取得公式/规则裁定或真实样本、并由用户恢复目标后继续；恢复后可将本节作为 blocked_reason 再执行状态转换。
