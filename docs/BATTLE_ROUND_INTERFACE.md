# 战斗回合接口说明（Battle Round Interface v1）

> **r94**　[资产安装、动画映射、帧序列契约和验收](R94_RUNTIME_ART.md)。145 名默认角色已安装战斗骨架、头像、半身图和立绘。原版粒子效果待烘焙。下文旧版单图限制已更新。
> **r93**　app/web/js/app.js 按顺序为每次手牌移动显示一张“移动”牌，app/web/css/style.css 显示起止位置。点击任意已选行动即撤销全部移动和出牌，恢复选择前手牌及 AP，忽略在途旧预览。提交后不能撤销。移动仍仅提交 operType=1，不生成额外技能。app/tools/local_ui_regression.py 增加混合队列及在途撤销用例。独立 Release 窗口已验证从两个槽分别撤销、预览途中撤销、连续移动两次后提交进入下一回合。

> **r91 · 2026-12-29**　[扩展目录、模板和验收记录](ADDONS_R91.md)。启动扫描 app/data/addons。当前 145 名角色中 37 保留专用规则，128 名支持部分直伤，16 名仅展示。已验证 37 和槲寄生混编进入训练场第二回合。下方单人限制为 r90 历史记录。

> **2026-12-29 · r90**　[10805 交接、证据与文件清单](R90_EVIDENCE.md)。下文 r89 的工厂缺失说明仅适用于历史版本。无夹具 local_start 已支持单人 37 对河盗。local_preview 新增 draft.canSubmit，剩余 AP 未用完且有手牌时提交返回 AP_REMAINING。其他编队未开放。
>
> Debug、Release 引擎测试通过，11 组原面板种子和 1 组高生命 8 回合夹具。Debug 桌面回归 75 项通过，含无夹具首轮结束及伤害分类。日志见 work/r90-final-Debug.log、work/r90-final-Release.log 和 work/r90-ui.log。构建请串行执行，曾因重复构建 Release 占用同一 obj 而失败。

- 状态：**v1.0 已实现并接入运行界面（2026-12-29，Round 3 引擎/CLI/测试；Round 4 宿主/前端 + 结算展示；Round 5 逐回合注入 + opers 意图；Round 6 RoundRequest 缓存 + 自动化回归；Round 7 客户端卡片规则投影/AP 门控/当前手牌下标校验；Round 8 MoveCard 界面重排 + 混合 opers 缓存；Round 9 Move/Play 时间顺序混排 + 撤回重放；Round 10 任意落点拖拽 MoveCard；Round 11 回放效果白名单扩展；Round 12 手牌删除/替换/合牌效果；Round 13 Buff 字典 5/6/7；Round 14 exPoint 状态/效果 111/UI 激情点；Round 15 多牌覆盖/整手替换 85/154；Round 16 Blockade 动态位置规则；Round 17 发牌 59/60 与版本门控；Round 18 万能牌 58/96 与最大 HP 108；Round 19 MoveUniversal(3) 与万能牌升级；Round 20 升级后本地规则投影与后续操作；Round 21 原版空处理器 no-op；Round 22 Buff 删除别名 56 与本源伤害 130/131；Round 23 别名 196/197、直接 HP 235 与 Guard 236；Round 24 追加伤害 267/268/282、整手替换 274/276 与加牌 320；Round 25 手牌覆盖 170 与按索引删除 270；Round 26 absorbHurtParam 普通护盾扣除；Round 27 团队分摊护盾（Buff actInfo 1125）；Round 28 发牌/删牌/Buff 更新别名；Round 29 BFSG 删牌/整手别名/韧性设置与累加；Round 30 职业、临时牌标记与可升级 ID；Round 31 储存激情/极化等级/回合偏移/额外职业弱点；Round 32 Common 激情上限与唯一技能费用；Round 33 powerInfo 上限/数值/刷新；Round 34 手牌能量/Buff 更新别名/indicator 计数；Round 35 indicator 增清与 buffActInfo 更新；Round 36 韧性重置/手牌插入/counter/实体状态；Round 37 牌数加减/设置与 fightParams 累加；Round 38 默认加牌/Rouge 数据/PaTaScore/终结技信息；Round 39 实体位置/助理 Boss CD/卡牌热度；Round 40 召唤物/队伍能量/战斗任务；Round 41 QTE/线索区域；Round 42 进度/音乐/发射器能量/手牌轮换；Round 43 助理 Boss/实体移除/生存生命/设备区；Round 44 设备技能索引/启停与物品技能；Round 45 实体 upsert/发射器实体/子实体；Round 46 重发牌/嵌套步骤/字段回合；Round 47 怪物切换与 372 MySide 修正；Round 48 清单 API；Round 49 244 特性设置；Round 50 桌面验证与截图复核；Round 51 337 FightData 快照；Round 52 actType 5 换波队列；Round 53 actType 4 CHANGEHERO；Round 54 endDungeon 结算投影；Round 55 FightData 字段与字典实体保真；Round 56 listType 与可选单实体保留；Round 57 目标候选与 toId 校验；Round 58 Buff 费用特性投影；Round 59 PlayCard param2/param3/cardParam1；Round 60 每步操作后自动合牌；Round 61 队伍池与 Boss 扩展字段；Round 62 PaTa 运行计数与 265 字段保持；Round 63 customData 全类型解码；Round 64 敌方 indicator 与 Rouge2 relic 字典；Round 65 work-layer 333/334/335；Round 66 术阵 work 层 138/139/140/340；Round 67 heatScale 晶体 358 与 qteTotal 388；Round 68 纯表现 work-only 效果；Round 69 BFSG 标志 158/161；Round 70 回合偏移 318；Round 71 UI 回合偏移端到端验证；Round 72 通知契约绑定 241；Round 73 追加纯表现效果；Round 74 effects kind 分类；Round 75 客户端表现 339；Round 76 骰子界面 353；Round 77 Guard HUD 显示；Round 78 heroSpAttributes；Round 79 skillInfos；Round 80 power）** — 若需调整约定请直接指出。
- 适用工程：`Reverse1999Local`（`app/`）；引擎侧实现：`app/src/engine/include/re1999/battle_replay.hpp` + `src/battle_replay.cpp`；CLI：`re1999_cli replay`；测试：`app/src/tests/main.cpp::TestBattleReplay / TestBattleCardOperValidation`；合成示例：`app/examples/battle-replay.example.json`（数值仅示意协议，不是原版游戏结果）。
- 本文件定义“本地引擎 ↔ 权威战斗逻辑”的**唯一数据接口**：本地产出操作意图（`RoundRequest`），权威侧返回回合结果包（`RoundPacket`），引擎按原版客户端的落账规则**确定性回放**并产出状态（`BattleState`）与事件（`events`）。**接口与引擎不计算任何伤害/AI/胜负公式，也不生成随机数**；这些数值只能来自 `RoundPacket`。
- 证据来源：`work/battle-analysis/lua-src/`（客户端 4.0.0 / 170 反编译 Lua）+ `work/battle-analysis/notes-client-protocol.md` + `work/battle-analysis/notes-client-card-rules.md`。字段名优先沿用原版 `FightRoundData / FightStepData / FightActEffectData / FightHurtInfoData / FightCardInfoData`，数值枚举沿用 `FightEnum.lua`。我们的 JSON 是原 protobuf 消息的**规范化投影**，不保证与二进制 wire 格式逐字节兼容。

## 0. 接口总览（五组接口，各自职责）

| 组 | 名称 / format | 方向 | 状态 | 说明文档 |
|---|---|---|---|---|
| A | 角色接口 `re1999-character` v0.1（敌我双方） | 内容生产 → 引擎 | 已实现 | `docs/INTERFACE_CHANGES.md` §2 |
| B | 关卡接口 `re1999-stage` v0.1 | 内容生产 → 引擎 | 已实现 | `docs/INTERFACE_CHANGES.md` §3 |
| C | 资源导入接口 Resource Pack v0.1（`resource-pack.json`） | 资源生产 → 导入工具 → 引擎/前端 | 已实现 | `docs/INTERFACE_CHANGES.md` §4、`app/tools/resource_pack.py` |
| D | **战斗回合接口**（本文件）：`re1999-battle-round-request` / `re1999-battle-round` / `re1999-battle-replay` / `re1999-battle-state` | 引擎 ↔ 权威逻辑（服务器或本地回放包） | **v1.0 已实现（引擎 + CLI + 测试 + 界面接入）** | 本文件 |
| E | 引擎↔界面（`catalog` / `battle_preview` / `battle_state`）与 CLI 控制（命名管道 `ui ...`） | 引擎/宿主 ↔ Web/CLI | `catalog`/`battle_preview`/`ui`/`battle_state` 均已实现（Round 4 起 `battle_state` 由窗口宿主在 `ui replay` 时推送并驱动界面） | `docs/INTERFACE_CHANGES.md` §5、本文 §8.1 |

> 边界：A/B/C 只描述“静态内容”；D 只描述“一盘战斗怎么驱动”；E 只描述“界面怎么拿到状态”。任何一层都不得从技能描述文本推导公式或补造服务器数值。

## 1. 通用约定

1. 编码：UTF-8 JSON；整数字段必须为 JSON 整数（不接受浮点/字符串数字，除原版本身为字符串的 ID，如 `targetId` 用作手牌下标、`uid` 等）。
2. 包络：每个独立文件/消息带 `format` + `schemaVersion`（本文件均为 `"1.0"`）。`rounds[]` 中的回合对象不带包络（见 §5）。
3. 标识符：
   - 实体 ID（`entityId`）：`BattlePreviewMessage` 生成，我方 `ally-1…ally-N`（按编队顺序），敌方 `enemy-1…enemy-monsterMax`（`frontlinePreview=true` 的前沿槽）。**v1 的引擎战斗状态只包含这些前沿实体**；`enemy-4/5` 属后场配置槽，不在状态中。
   - 卡牌拥有者 `CardInfo.uid`：实体 ID；特殊卡允许原版侧 ID `"0"`（MySide）与 `"-99999"`（EnemySide）。
   - 技能 ID、实体 ID 等必须与已加载内容/角色表一致；未知 ID 视为错误（见 §7 错误码）。
4. **Fail-closed**：应用一个回合包前先做完整结构与引用校验。出现未知/不支持且会影响状态的效果类型、字段缺失、未知实体等 → **整个回合包拒绝、状态不变**，返回错误列表。不会“跳过未知效果继续跑”。
5. 与原版的严格程度差异（有意为之，便于离线回放暴露问题）：
   - 原版 `getTarEntityMO` 找不到 `targetId` 时直接 `return`；本接口改为 `UNKNOWN_ENTITY` 错误。
   - 原版 `exPointInfo` 找不到 `uid` 时静默忽略；本接口 `UNKNOWN_ENTITY` 错误。
   - 其余已列出的“客户端本来就会忽略”的分支（如 `teamType ≠ MySide` 的手牌效果、不存在的 `handCard[cardIndex]`（效果 75））仍按原版跳过，并记入 `skipped[]`。
6. 安全上限（超过即 `LIMIT_EXCEEDED`）：回合数 ≤ 64；`fightStep`+`nextRoundBeginStep` 每回合 ≤ 2048 步；每步 `actEffect` ≤ 1024 个；实体 ≤ 64；整数范围 int64；字符串 ≤ 4096 字节。
7. 仅用于调试/展示的字段（例如 `damage`、`hurtEffect`、步骤的 `fromId/toId/actId`）原样记入 `events`，不参与 HP 计算。

## 2. 接口 D1：操作意图请求 `RoundRequest`（引擎 → 权威）

```json
{
  "format": "re1999-battle-round-request",
  "schemaVersion": "1.0",
  "stageId": "stage.10805",
  "party": ["character.37"],
  "round": 1,
  "opers": [
    { "operType": 2, "param1": 1, "toId": "enemy-2" },
    { "operType": 2, "param1": 1, "toId": "enemy-2" }
  ],
  "devicesOpers": []
}
```

| 字段 | 类型 | 必填 | 语义（对应原版） |
|---|---|---|---|
| `format` / `schemaVersion` | string | 是 | `re1999-battle-round-request` / `1.0` |
| `stageId` / `party` / `round` | string / string[] / int | 是 | 本回合所属关卡、编队、回合号（从 1 开始，须与引擎状态 `round` 一致） |
| `opers[]` | object[] | 是（可空数组） | 仅含 `FightRpc.insertOp` 会写入的字段（见 `notes-client-card-rules.md` §6） |
| `opers[].operType` | int | 是 | `1=MoveCard`、`2=PlayCard`、`3=MoveUniversal`、`4=AssistBoss`、`6=PlayerFinisherSkill`、`7=BloodPool`（v1 本地仅产生 1/2/3，其余预留） |
| `opers[].param1` | int | 是 | 必写：操作相关的手牌下标（1 起）或技能 ID |
| `opers[].toId` | string | 否 | PlayCard 等目标实体 ID |
| `opers[].param2` / `param3` | int | 否 | MoveCard 的 toIndex；MoveUniversal 的目标牌下标；PlayCard 的弃牌下标/覆盖技能 ID |
| `opers[].cardParam1` | string | 否 | 形如 `"skillId#entityUid"` 的记录式选择 |
| `devicesOpers[]` | object[] | 否 | 预留（设备区操作；v1 引擎不产生、权威可忽略） |

- 不包含：`skillId`、`belongToEntityId`、`costActPoint`、`cardData/cardInfoMO`、`moveToIndex`（原版 `insertOp` 同样不发送）。
- **本地手牌下标语义（Round 7 修正）**：`PlayCard.param1` / `MoveCard.param1,param2` / `MoveUniversal.param1,param2` 是“按顺序应用此前本地操作后的当前手牌”位置（1 起），不是原始 `BattleState.hand` 下标。原版 `FightViewHandCard` 在记录 `playCard(from,…)` 后立即 `table.remove(cards, from)`（L911-931），`FightCardModel:tryGettingHandCardsByOps` 也顺序重放 `MoveCard` 重排、`PlayCard` 移除与 `MoveUniversal` 移动/合牌（L339-415）。因此上方示例中两张牌先后出牌应使用 `(1,1)`；旧版界面发送的 `(1,2)` 会在第一张移除后越界。`MoveCard(1)` 会先重排当前手牌，后续 `PlayCard` 引用重排后的位置。`MoveUniversal(3)`：`param1` 为万能牌当前下标，`param2` 为目标牌当前下标（移动落点等于目标下标；`moveToIndex` 不上线）；成功时万能牌消失、目标牌升级一级成为幸存牌，随后执行普通相邻合牌；不消耗 AP/`extraMoveAct`。
- 语义：按序尝试的意图列表；本地客户端规则会校验 AP/费用/可出牌性/当前下标（见 §8.2 Round 7）；谁行动、结果如何仍由权威决定。`SimulateDissolveCard(-99)`/`Rouge2Music(-100)` 不会出现在请求中（由 `BuildBeginRoundOperations` 过滤）。
- 权威端（或人工编写回放时）可忽略本请求；`RoundPacket` 才是状态变化的唯一来源。

## 3. 接口 D2：回合结果包 `RoundPacket`（权威 → 引擎）

```json
{
  "format": "re1999-battle-round",
  "schemaVersion": "1.0",
  "curRound": 1,
  "fightVersion": 4,
  "actPoint": 3,
  "moveNum": 0,
  "extraMoveAct": 0,
  "isFinish": false,
  "fightResult": null,
  "fightStep": [ /* FightStep[] */ ],
  "nextRoundBeginStep": [ /* FightStep[] */ ],
  "exPointInfo": [ { "uid": "enemy-2", "currentHp": 0 } ],
  "aiUseCards": [ /* CardInfo[]，敌方意图展示用 */ ],
  "heroSpAttributes": [ { "uid": "ally-1", "attribute": { "revive": 1, "heal": 20 } } ],
  "skillInfos": [ { "skillId": 7001, "cd": 2, "needPower": 3, "type": 4 } ],
  "power": 12,
  "beforeCards1": [ /* CardInfo[]，可选：发牌前手牌 */ ],
  "teamACards1": [ /* CardInfo[]，可选：第 1 组发到的手牌 */ ],
  "beforeCards2": [ /* CardInfo[]，可选：第 2 组发牌前手牌 */ ],
  "teamACards2": [ /* CardInfo[]，可选：第 2 组发到的手牌 */ ]
}
```

### 3.1 顶层字段

| 字段 | 类型 | 必填 | 语义 / 原版对应 |
|---|---|---|---|
| `format` / `schemaVersion` | string | 是 | `re1999-battle-round` / `1.0` |
| `curRound` | int | 是 | 本包对应的回合号（从 1 起）。必须等于引擎当前 `state.round`，否则 `ROUND_OUT_OF_ORDER`。应用成功后：`isFinish=false` → `state.round=curRound+1`；`isFinish=true` → 保持 `curRound`，`phase="finished"` |
| `fightVersion` | int | 否，默认 4 | 对应 `FightModel._version = fightData.version or 0`。用于原版版本分支：<br>① `cardChangeIsMySide`：`fightVersion ≥ 1` 时手牌类效果要求 `teamType==1`（MySide），否则跳过；`< 1` 时不检查。<br>② 部分手牌效果（75/133/149/152 等）之后：`< 4` 追加 `combineCardList`，`≥ 4` 不合并。<br>③ 自动发牌：`< 4` 且 `isFinish=false` 才在末尾自动分发第 1 组；`≥ 4` 无自动分发，必须由步骤内 `59/60` 显式发牌。 |
| `actPoint` | int | 否 | 下一出牌阶段的行动点（`round.actPoint` → `operationDataMgr.actPoint`, `FightCalculateDataMgr.afterPlayRoundData` L39-41）。缺省则保持上一值（初始 0） |
| `moveNum` | int | 否 | 对应 `round.moveNum` → `operationDataMgr.moveNum`（L43-45） |
| `extraMoveAct` | int | 否，默认 0 | 规范化并入本包：对应原版 `cardInfoPush.extraMoveAct`（`FightOperationDataMgr.dealCardInfoPush` L25-28；每轮开始重置 0，`-1` 表示无限移动）。缺省按 0 |
| `isFinish` | bool | 是 | 对应 `round.isFinish`：`true` 进入 finished，等待/携带 `fightResult`；引擎**不**根据 HP 或 `maxRound` 自行判定 |
| `fightResult` | int? | 否 | 仅在 `isFinish=true` 时有意义：`1=Succ, 0=Fail, -1=Abort, 2=OutOfRoundFail`（`FightEnum.FightResult`）。`isFinish=false` 且给出非 null → `RESULT_WITHOUT_FINISH` 错误。`isFinish=true` 且为 null → 状态 `fightResult=null`（结果待权威推送；UI 不得自行编造） |
| `fightStep[]` | FightStep[] | 是（可空） | 主事件序列；应用顺序：先 `fightStep` 全部，再 `nextRoundBeginStep` 全部，再 `exPointInfo`（`FightDataMgr.dealRoundData` L75-79） |
| `nextRoundBeginStep[]` | FightStep[] | 否 | 回合末/下回合开始步骤，同上 |
| `exPointInfo[]` | `{uid:string,currentHp:int,exPoint?:int}` | 否 | **结算后**快照：按 `uid` 设置 `currentHp`（`setHp` 夹值）；若提供 `exPoint` 则同时 `setExPoint(exPoint)`（L2246-2259；缺省不改变当前 exPoint；`powerInfos` 仍未使用） |
| `aiUseCards[]` | CardInfo[] | 否 | 敌方意图牌，原样存入状态供 UI 展示（`FightRoundData.lua` L93-104）；不执行、不推断效果 |
| `heroSpAttributes[]` | `{uid:string|int,attribute:object}[]` | 否 | 对应 `FightModel:updateSpAttributeMo`（L587-605）：每条按 uid 新建/取得 `HeroSpAttributeMO` 并 `init(uid, attribute)`，只复制 24 个 MO 字段（revive/heal/absorb/defenseIgnore/clutch/finalAddDmg/finalDropDmg/normalSkillRate/playAddRate/playDropRate/dizzyResistances/sleepResistances/petrifiedResistances/frozenResistances/disarmResistances/forbidResistances/sealResistances/cantGetExskillResistances/delExPointResistances/stressUpResistances/controlResilience/delExPointResilience/stressUpResilience/charmResistances）；其余 4 个构造函数字段（reboundDmg/extraDmg/reuseDmg/bigSkillRate）不进入 MO。空数组保持旧 map；非空条目覆盖同 uid 的字段（缺失字段变 null/移除）；在 `fightStep` 之前应用。BattleState 输出排序 `heroSpAttributes[]`。 |
| `skillInfos[]` | `{skillId:int,cd?:int,needPower?:int,type?:int}[]` | 否 | 对应 `FightPlayerSkillInfoData` 与 `FightModel:_updatePlayerSkillInfo`（L648-666）：数组非空时清空 `_clothSkillList/_clothSkillDict` 并按输入顺序重建 `{skillId,cd,needPower,type}`（缺失可选字段保持 nil）；空数组保留旧列表。`skillId` 必填整数；cd/needPower/type 若出现须整数。在 `fightStep` 之前应用；BattleState 输出 `clothSkillInfos[]`。 |
| `power` | int | 否 | 对应 `FightModel:updateFightRound` L574：`self.power = roundData.power`；出现且非 null 时更新、缺失/null 保持旧值。事件 `power-set{before,after}`；BattleState 顶层输出 `power`。 |
| `beforeCards1[]` / `teamACards1[]` | CardInfo[] | 否 | 第 1 组发牌缓存（`FightRoundData` L113-123、`cacheDistributeCard` L44-45）。`59 DEALCARD1` 在步骤顺序内读取：`hand = beforeCards1`，追加 `teamACards1`，再执行 `CombineAdjacentCards`。`fightVersion<4 && isFinish=false` 且任一字段出现（非 null 数组）时，还在全部步骤与 `exPointInfo` 之后自动分发第 1 组一次（`FightWorkPlayShow` L35-40 → `FightWorkDistributeCard`）。`fightVersion>=4` 时顶层出现本身不触发自动分发 |
| `beforeCards2[]` / `teamACards2[]` | CardInfo[] | 否 | 第 2 组发牌缓存，仅由 `60 DEALCARD2` 在步骤顺序内读取；不参与 `version<4` 的末尾自动分发 |
| `redealCards[]` | CardInfo[][] | 否 | **Round 46 传输扩展**：映射独立 `RedealCardInfoPush` 的 `handCardMgr.cacheRedealCard` 队列（`FightHandCardDataMgr` L50-52）；每个子数组是一个待重发牌组，包内按数组顺序追加到队尾，`54 REDEALCARD` 每次从队首弹出一个。每张牌按 §3.4 CardInfo 校验 |
| `waveFights[]` | FightData[] | 否 | **Round 52 传输扩展**：映射独立 `FightWavePush`（`FightRpc:onReceiveFightWavePush` L379-387 → `FightDataHelper.cacheFightWavePush` L53-61 → `FightCacheFightDataMgr.cache` FIFO）。每项按 `ValidateFightSnapshot` 校验后追加到 `BattleRuntime.waveFightQueue` 队尾；`actType=5 CHANGEWAVE` 每次从队首取出并调用 `updateFightData`（不复原 `curRound/param18`）。队列跨回合持久，BattleState 输出 `waveQueueCount` |
| `endDungeon` | object | 否 | **Round 54 传输扩展**：规范化原版 `EndDungeonPush`，仅在 `isFinish=true` 的结束包接受；校验后归一化到 `BattleRuntime.endDungeon` 并随 BattleState 输出。字段见 §3.6；非结束包携带报 `SETTLEMENT_WITHOUT_FINISH` |
| `useCardList[]` 等 | — | 否 | 原版字段，v1 **不使用**；接受并记入 `ignoredFields[]`，不影响状态。出现**未知字段**同样记入 `ignoredFields[]`（向前兼容） |

### 3.2 `FightStep`

| 字段 | 类型 | 必填 | 语义 |
|---|---|---|---|
| `actType` | int | 是 | `FightEnum.ActType`：`1=SKILL`、`3=EFFECT`、`6=DEVICE` → 顺序执行 `actEffect[]`；`2=BUFF` → 原版直接忽略（记入 `skipped[]`）；`4=CHANGEHERO` → `playChangeHero`（位置交换、按 107 entity 替换、from 移入普通列表、to 移出活动列表但保留字典）；`5=CHANGEWAVE` → 从 `waveFightQueue` 队首取出并应用 `updateFightData`（空队列为审计 no-op） |
| `fromId` / `toId` | string/int | 否 | `actType=4` 时作为实体 ID（`fromId` 缺失/查不到则不改变状态，`toId=0` 跳过位置交换）；其余步骤仅日志与 events 展示 |
| `actId` | int | 否 | 技能/动作 ID（仅展示） |
| `actEffect[]` | ActEffect[] | actType 1/3/6 必填 | **1/3/6**：按序校验并执行全部效果；**4**：可省略，只读取 `effectType=107` 且带 `entity` 的项做替换（其他 effectType 原版忽略，不校验）；**2/5**：不读取 |

### 3.3 `ActEffect`

| 字段 | 类型 | 必填 | 语义 |
|---|---|---|---|
| `effectType` | int | 是 | `FightEnum.EffectType`，v1 支持集合见 §3.5；其余 → `UNSUPPORTED_EFFECT` |
| `targetId` | string | 目标类效果（2/3/4/9/25/38/40/41）必填；效果 75 也必填 | 目标实体 ID（对应 `actEffectData.targetId` → `getTarEntityMO` = `getEntityById(targetId)`）；效果 75 例外：它被 `tonumber(targetId)` 当作 **1 起手牌下标**（十进制字符串），不是实体 ID |
| `effectNum` | int64 | 否，默认 0 | 数值：治疗量/护盾/扣血量/第 75 号的手牌新技能 ID/第 77 号的 extraMoveAct/第 377 号的手牌下标等 |
| `effectNum1` | int | 否，默认 0 | 仅效果 377 使用：`areaType`，v1 只支持 `0`（普通手牌区）；非 0 → `UNSUPPORTED_EFFECT_PAYLOAD` |
| `teamType` | int | 条件必填（75/149/377 且 `fightVersion≥1`） | `1=MySide`（应用），`2=EnemySide`（按原版 `cardChangeIsMySide` 跳过并记入 `skipped[]`）；其他值 `INVALID_FIELD` |
| `entity` | object | 效果 75 必填 `{id}`；实体类效果见 §3.5 Round 45 | 效果 75 只读 `entity.id`；67/86/125/171/238/260/316/280/293 使用完整 entity 载荷（必填 uid/teamType/attr.hp/currentHp） |
| `cardInfo` | CardInfo | 效果 149/377 必填 | 新增/替换的牌（见 §3.4） |
| `hurtInfo` | HurtInfo | 否 | 伤害/韧性数值包；效果 2/3 无 `hurtInfo` 时无 HP 变化；效果 4/38/40/41 可带 `hurtInfo` 追加落账（见 §3.5） |
| 其他原版字段（`reserveStr`、`buff`、`cardInfoList`、`buffActId`、`fightTasks`、`jsonParam` 等） | — | 否 | v1 通常不使用并记入 `ignoredFields[]`（若该字段属于不支持的效果载荷则报 `UNSUPPORTED_EFFECT_PAYLOAD`）；**`reserveStr` 在效果 133/155 中按 `#` 分隔的 1 起手牌下标解析** |

`HurtInfo`（`FightHurtInfoData.lua` L25-53）：

| 字段 | 类型 | 必填 | 语义（`processHurtInfo` L48-127） |
|---|---|---|---|
| `damage` | int64 | 否，默认 0 | 服务器给出的伤害数值；**仅展示/日志，不参与 HP 计算** |
| `reduceHp` | int64 | 否，默认 0 | HP 增量（原版：`setHp(currentHp + hurtInfo.reduceHp)`；伤害为负数）。`setHp` 夹到 `[0, maxHp]` |
| `toughnessValue` | int64 | 否，默认 0 | `entity.toughnessValue -= toughnessValue` |
| `toughnessPoint` | int64 | 否，默认 0 | `entity.toughnessPoint -= toughnessPoint` |
| `broken` | int/bool | 否，默认 0 | 非 0/true → `entity.isBroken = true`（原版 `entityMO.isBroken = hurtInfo.broken`） |
| `absorbHurtParam` | string | 否 | 非空时按原版先 `cjson.decode` 为对象，并支持两张 map：① `reduceShieldBuffMap`（`buff#offset|buff#offset`）逐项把 offset 累加到 `reduceShield`，并对目标 `shieldValue` **直接相减、不夹值**；② `reduceTeamShareShieldBuffMap`（`buffUid#offset|...`）按 `buffDict`（引擎 `BattleRuntime.buffDict` + `buffOwners`，effect 5 注册/effect 6 注销；effect 56 保留注册表对象）找到 Buff 对象，在所有 `actInfo[].actId==1125` 的整数 `param` 首项上直接减去 offset，并把 offset 累加到 `reduceTeamShareShield`；修改后若 owner 仍存活则回写其 `entity.buffs`；缺失/非整数项跳过。空串/无字段不改变状态；非法 JSON/对象、字段类型或 offset 报 `INVALID_HURT_ABSORB_PARAM`；非字符串报 `INVALID_FIELD`。`damage` 仍不参与 HP 计算 |
| `hurtEffect` | int | 否，默认 0 | 原版 `hurtEffect` 原值；`critical` 由它推导（`hurtEffect ∈ {3,131,268}`，对应 CRIT/ORIGINCRIT/ADDITIONALDAMAGECRIT），不参与 HP 计算 |
| `critical` | bool/int | 否 | 兼容输入/展示字段；输出恒按 `hurtEffect` 重新推导为 bool（不信任输入值） |
| `damageFromType` | int | 否，默认 0 | 原版来源分类：0 NONE / 1 Skill / 2 SkillEffect / 3 Buff / 4 Additional / 5 AbsorbHurt / 6 ShareHurt；仅保留/输出 |
| `fromUid` | string/int | 否 | 来源实体 ID（原版可选字段；缺失/null 输出 null）；仅保留/输出 |
| `skillId` / `effectId` / `configEffect` / `buffActId` | int | 否，默认 0 | 来源技能/效果/配置/Buff 行为标识；仅保留/输出 |
| `buffUid` | string/int | 否 | Buff 归属标识；仅保留/输出 |
| `hurtMergeFlag` | bool/int | 否，默认 0 | 输出归一化为整数 0/1；仅保留/输出，不改变落账次数 |
| `careerRestraint` / `assassinate` / `immunityFromType` | int | 否，默认 0 | 原版归因/展示字段；仅保留/输出 |

以上归因字段在伤害类效果（`2/3/130/131/267/268/282`）事件的顶层输出；附带 `hurtInfo` 的治疗等事件在 `hurt` 子对象中输出同一组字段，不改变 `processHurtInfo` 的 HP/韧性/护盾计算。`reduceShield`/`reduceTeamShareShield` 为客户端落账派生字段，不取自输入。

### 3.4 `CardInfo`（规范化手牌/意图牌；`FightCardInfoData.lua`）

| 字段 | 类型 | 必填 | 语义 |
|---|---|---|---|
| `uid` | string | 是 | 拥有者：实体 ID，或特殊侧 `"0"`/`"-99999"`。其它 → `UNKNOWN_ENTITY` |
| `skillId` | int | 是 | 技能 ID；普通牌必须是已加载角色 `skills[]` 中存在的主动/至终仪式技能，否则 `INVALID_CARD_SKILL`；另允许原版万能牌 ID `30000001`/`30000002`（无角色技能行，Round 18）。费用/合牌时普通牌按规则表条目处理；万能牌 `moveCost=0` 且不可与任何牌合牌 |
| `cardType` | int | 否，默认 0 | `FightEnum.CardType`（`0=NONE,1=ROUGE_SP,2=SUPPORT_NORMAL,3=SUPPORT_EX,5=USE_ACT_POINT,6=SKILL3,7=DEVICE`） |
| `energy` | int64 | 否，默认 0 | 合并时累加 |
| `enchants` | `[{ "enchantId": int }]` | 否 | 只读 `enchantId`（`FightEnum.EnchantedType`：10001 Frozen / 10005 Blockade / 10010 Lorenz 等）；其它键记入 ignored |
| `extraInfos` | `[{ "key": int }]` | 否 | 只读 `key`（`FightCardExtraInfoData.ExtraKey`：4 NotMove / 5 NotUse / 8 NotUseActPoint 等） |
| `unnamedLocked` | bool | 否，默认 false | 规范化自原版 `cardDataes[key=Unnamed].jsonValue.lock`；等价表示手牌“未命名锁” |
| `heroId`、`status`、`targetUid`、`cardEffect`、`heatId`、`areaRedOrBlue`、`musicNote`、`cardDataes` 等 | — | 否 | v1 不使用，记入 ignored |

### 3.5 支持的效果类型与精确行为（v1 白名单；当前共 298 个类型：181 个处理器（153 个非空 playEffectN 处理器 + 13 个有状态 work 层处理器 138/139/140/158/161/241/318/333/334/335/340/358/388 + 15 个纯表现 work-only 处理器 198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001）+ 117 个当前按空处理器 no-op；原版 277 个 playEffectN 全部覆盖）

> 所有效果在 `actType ∈ {1,3,6}` 的步内按 `actEffect[]` 顺序执行；`actType=2` 跳过；`actType=4` 执行独立的 `playChangeHero`（不走 `playActEffectData`）；`actType=5` 在步序内消费 `waveFightQueue`（无 `actEffect` 语义）。数值直接取自包内字段，**没有任何公式**。`setHp(x)` 一律夹到 `[0, maxHp]`（`FightEntityMO:defaultSetHp` L708-726 语义）。

> 覆盖自检：`re1999::battle::ListSupportedEffects()` 返回按 effectType 排序的 `{effectType, emptyHandler, kind}` 清单；`re1999_cli effects` 输出同一清单及 `supportedCount/handlerCount/noopCount`（当前 298/181/117 = 原版 277 个 `playEffectN` 的 153 个非空处理器 + 7 个由 work 层接管的空函数 138/139/140/158/161/358/388 + 117 个当前按 no-op 接受 + 6 个仅 work 层有状态类型 241/318/333/334/335/340 + 15 个仅 work 层纯表现类型 198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001）。C++ 测试锁定该计数及 107/162/212/244/333/334/335/337 均已支持，断言 138/139/140/158/161/241/318/340/358/388 为非空处理器且 15 个纯表现类型计入处理器；原版 `FightCalculateDataMgr.lua` 的 277 个 `playEffectN` 全部有覆盖。`emptyHandler` 仅表示回放器当前按空处理器处理，不证明原版 work 层无状态变化。另自 Round 74 起，`EffectSupportInfo.kind` 与 CLI 行 `kind`/`kindCounts` 提供四类机器可读分类：`playEffect`（153）、`workState`（13）、`workPresentation`（15）、`noop`（117）；该分类是回放器实现类别，不等同于原版机制完整性证明。

| effectType | 名称（FightEnum） | 行为（逐行对应 Lua 处理器） |
|---:|---|---|
| 5 | `BUFFADD` | 需 `targetId` 实体与 `buff` 对象（含 `uid`）；若 `entity.buffDic[uid]` 不存在则写入该 Buff（`FightBuffInfoData.New` 化），否则 no-op（`FightCalculateDataMgr:playEffect5` L160-176；`FightEntityMO:addBuff` L341-350） |
| 6 | `BUFFDEL` | 需 `targetId` 与 `buff.uid`；若实体 Buff 字典存在该 uid 则删除，否则 no-op（L178-195；`delBuff` L352-358） |
| 7 | `BUFFUPDATE` | 需 `targetId` 与 `buff.uid`；若存在则用新 buff 覆盖/合并（`FightDataUtil.coverData(buff, existing)` L31-86）；不存在则 no-op（L197-211；`updateBuff` L360-364） |
| 54 | `REDEALCARD` | 无目标/队伍；取 `redealCardQueue` 队首（空则 nil）：有牌时用其整表覆盖手牌（coverData），然后 `CombineAdjacentCards`；队列空时仅合牌；事件 `hand-redeal`（mode=redeal/combine-only、redealCount、handSizeBefore/After、queueBefore/After）（L402-409；`FightHandCardDataMgr` L50-56；`FightDataUtil.coverData` L31-86） |
| 56 | `BUFFDELNOEFFECT` | 需 `targetId` 与 `buff.uid`；执行 `entityMO:delBuff(buff.uid)`（L413-427；`delBuff` L352-358），与效果 6 共用 Buff 字典删除语义，事件 `kind="buff-del"`（`effectType=56` 区分） |
| 2 | `DAMAGE` | `getTarEntityMO(targetId)` → 若有 `hurtInfo` 则执行 `processHurtInfo`：`toughnessValue -= hurtInfo.toughnessValue`；`toughnessPoint -= hurtInfo.toughnessPoint`；`broken` 非 0 → `isBroken=true`；`setHp(currentHp + reduceHp)`。无 `hurtInfo` → 无变化（记录事件） |
| 3 | `CRIT` | 同 2（`playEffect3` 与 `playEffect2` 同实现） |
| 4 | `HEAL` | `setHp(currentHp + effectNum)`；若带 `hurtInfo` 再执行 `processHurtInfo`（`playEffect4` L149-158） |
| 9 | `DEAD` | `dead = true`（`entityMO:setDead()` → `status = Dead`；`addDeadUid(targetId)`）。不检查 HP 是否已为 0 |
| 12 | `BLOODLUST` | `setHp(currentHp + effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（`playEffect12` L228-237） |
| 18 | `DAMAGEEXTRA` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L254-263） |
| 25 | `SHIELD` | `shieldValue = effectNum`（`playEffect25` → `entityMO:setShield(effectNum)`） |
| 38 | `BEATBACK` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L329-338） |
| 40 | `AVERAGELIFE` | `setHp(effectNum)`（绝对设值，夹值）；若带 `hurtInfo` 执行 `processHurtInfo`（L343-352） |
| 41 | `SHIELDCHANGE` | `setHp(currentHp + effectNum)`；`shieldValue = 0`；若带 `hurtInfo` 执行 `processHurtInfo`（L354-364） |
| 57 | `HEALCRIT` | `setHp(currentHp + effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L429-438） |
| 58 | `UNIVERSALCARD` | 需 `teamType`（`cardChangeIsMySide`）；`effectNum` 必须为万能牌 ID `30000001`/`30000002`；向手牌末尾插入 `uid="0"`、`skillId=effectNum` 的新牌（其余字段取 `FightCardInfoData.New` 默认值：`cardType=0, energy=0, enchants=[], extraInfos=[]`）；不检查/不触发合牌（L440-452） |
| 59 | `DEALCARD1` | 无效果载荷，不要求 `teamType`；读取本包顶层第 1 组缓存并分发：`hand = beforeCards1` → 追加 `teamACards1` → `CombineAdjacentCards`（`playEffect59` L454-456；`FightHandCardDataMgr:distribute` L58-65）。在步骤序列中的当前位置立即生效；缺省数组按空处理 |
| 60 | `DEALCARD2` | 同 59，但读取第 2 组 `beforeCards2/teamACards2`（`playEffect60` L458-460）；同样立即合牌，且不要求 `teamType` |
| 62 | `SHIELDDEL` | `shieldValue = 0`（`playEffect62` L465-473） |
| 67 | `MONSTERCHANGE` | 可选 `entity` 载荷（缺省/null no-op），按 uid upsert；version>=1 team 取 `entity.teamType`，version<1 按 `setEffectEntitySide`（targetId `0`→ally、`-99999`→enemy、否则目标实体 team）覆盖；事件 `entity-upsert`（L487-497；`FightEntityMO:init` L50-138；`FightEntityDataMgr:refreshEntityByEntityMO` L362-379） |
| 75 | `CARDLEVELCHANGE` | 需 `teamType`（按版本规则）；`entity.id` 实体需存在；`cardIndex = targetId`（十进制字符串，1 起）；`hand[cardIndex].uid = entity.id`，`.skillId = effectNum`；`hand[cardIndex]` 不存在 → 跳过并记入 `skipped[]`（原版 L520-557 显式 guard）；`fightVersion<4` 后再 `CombineAdjacentCards` |
| 77 | `EXTRAMOVEACT` | `state.operate.extraMoveAct = effectNum`（L562-564） |
| 78 | `SPCARDADD` | 需 `teamType`（`cardChangeIsMySide`）；`effectNum` 为 skillId；向手牌末尾追加 `uid="0"`、`skillId=effectNum` 的默认牌，其余字段取默认值；不自动合牌；事件 `hand-add-default-card`（L566-579） |
| 85 | `CARDEFFECTCHANGE` | 需 `teamType`；`reserveStr` 为 `#` 分隔的 1 起手牌下标；`cardInfoList[i]` 依次覆盖 `hand[reserveStr[i]]`（`FightDataUtil.coverData`，不存在的手牌跳过）；**不合牌**（L598-613） |
| 86 | `SUMMON` | 同 67 的 entity upsert/侧别规则；事件 `entity-upsert`（L615-634） |
| 91 | `EXPOINTMAXADD` | 需 `targetId`；仅 `exPointType==Common(0)` 时 `expointMaxAdd += effectNum`，否则跳过并记 `SKIPPED_NON_COMMON_EXPOINT`；事件 `ex-point-max-add`（L648-664） |
| 96 | `CLEARUNIVERSALCARD` | 需 `teamType`；从手牌中删除所有 `skillId` 为 `30000001`/`30000002` 的牌；`fightVersion<4` 时追加 `CombineAdjacentCards`（L678-698） |
| 97 | `CHANGECAREER` | 需 `targetId`；`entity.career = effectNum`，事件 `career-change`；`BattleState.entities[].career` 输出当前值（L700-708） |
| 107 | `CHANGEHERO` | 可选 `entity` 载荷（缺省/null no-op）；version>=1 要求 `entity.uid` 已存在，先把 `targetId`（非 `0`/`-99999`）的 `position` 设为旧实体 position 且 `isSub=true`，再用 entity upsert 新实体并置 `isSub=false`；version<1 按 setEffectEntitySide 覆盖 side 并保留原 isSub；若 entity.teamType==MySide 且有 deviceAreaInfo，则对 MySide 执行 372 设备区设置；事件沿用 `monster-change` 名称（targetMovedToSub/replaced/deviceAreaInitialized）（L737-793；`FightHelper.setEffectEntitySide` L1871-1895） |
| 108 | `MAXHPCHANGE` | 需 `targetId` 实体；`target.maxHp = effectNum`（直接写 `entityMO.attrMO.hp`，不夹值、不立即修改/夹取 `currentHp`、不处理 `hurtInfo`）；后续 `setHp` 的夹值使用新 `maxHp`（L794-802） |
| 109 | `CURRENTHPCHANGE` | `setHp(effectNum)`（绝对值，夹值）；若带 `hurtInfo` 执行 `processHurtInfo`（L804-813） |
| 110 | `KILL` | `setHp(0)`；若带 `hurtInfo` 执行 `processHurtInfo`（L815-824）。**不设置 dead 标志**（死亡仍由效果 9 负责） |
| 111 | `EXPOINTCHANGE` | `setExPoint(getExPoint() + effectNum)`（`playEffect111` L826-838；`effectNum` 缺省按 0，exPoint 不做上下限夹值） |
| 113 | `EXSKILLPOINTCHANGE` | 需 `targetId`；仅 `exPointType==Common(0)` 时 `exSkillPointChange += effectNum`（`changeServerUniqueCost`），否则跳过并记 `SKIPPED_NON_COMMON_EXPOINT`；事件 `ex-skill-point-change`（L843-855） |
| 117 | `INDICATORCHANGE` | `targetId` 为十进制 indicator id 字符串；`configEffect=60016` 增加（id 4/6/168 累加，其他 id 直接设为 effectNum），`configEffect=60017` 清除；事件 `indicator-change`；`indicatorDict`/BattleState `indicators[]`（L866-889） |
| 125 | `MULTIHPCHANGE` | 同 67 的 entity upsert（version>=1 teamType，version<1 setEffectEntitySide 覆盖）；事件 `entity-upsert`（L912-928） |
| 127 | `POWERMAXADD` | 需 `targetId`；`configEffect` 为 powerId，`effectNum` 为偏移；仅当 `powerInfos[powerId]` 存在时 `max += effectNum`，否则 no-op；事件 `power-max-add`（L933-946；`changePowerMax` L777-781） |
| 128 | `POWERCHANGE` | 需 `targetId`；`configEffect` 为 powerId，`effectNum` 为偏移；仅当 `powerInfos[powerId]` 存在时 `num += effectNum`，否则 no-op；事件 `power-change`（L948-963） |
| 130 | `ORIGINDAMAGE` | 需 `targetId` 实体；仅调用 `processHurtInfo(actEffectData)`（L968-976）。无 `hurtInfo` 则不改 HP；`effectNum` 不直接参与 HP 计算；事件 `kind="origin-damage"` |
| 131 | `ORIGINCRIT` | 同 130（L978-986）；事件 `kind="origin-crit"` |
| 133 | `CARDREMOVE` | 需 `teamType`（`cardChangeIsMySide`）；`reserveStr` 为 `#` 分隔的 1 起下标，存在的下标对应手牌删除；`fightVersion<4` 时追加 `CombineAdjacentCards`（L991-1024） |
| 134 | `SUMMONEDADD` | 需 `targetId`；可选 `summoned` 对象（缺省/null no-op），对象需 `uid`（字符串/整数）、`summonedId`、`level` 整数，可选 `fromUid`；按 `FightEntitySummonedInfo:addData` 以 uid 写入目标 `summoned`（保留 summonedId/level/uid/fromUid），事件 `summoned-add`（L1026-1040；`FightEntitySummonedInfo.lua` L21-61） |
| 135 | `SUMMONEDDELETE` | 需 `targetId` 与 `reserveId`（字符串/整数）；若目标 `summoned` 存在该 uid 则删除，否则 no-op，事件 `summoned-del`（L1042-1056；`FightEntitySummonedInfo.lua` L63-79） |
| 136 | `SUMMONEDLEVELUP` | 需 `targetId`、`reserveId` 与整数 `effectNum`；若目标 `summoned` 存在该 uid 则 `level += effectNum`，否则 no-op，事件 `summoned-level-up`（L1058-1073） |
| 138 | `MAGICCIRCLEADD` | **work 层**（`playEffect138` 为空但 `EffectType2FlowOrWork` 映射 `FightWorkMagicCircleAdd`）：需 `magicCircle` 对象；无条件 `refreshData`，用 incoming 的六个字段整体覆盖（magicCircleId/round/createUid/electricLevel/electricProgress/maxElectricProgress），缺失字段清空；事件 `magic-circle-add{applied:true,magicCircleId,magicCircle}`（`FightWorkMagicCircleAdd` L7-39；`FightMagicCircleInfo:refreshData` L11-18） |
| 139 | `MAGICCIRCLEDELETE` | **work 层**（`playEffect139` 为空但映射 `FightWorkMagicCircleDelete`）：需整数或数字字符串 `reserveId`；仅当当前 `magicCircleId` 等于目标 id 时清空该 id，保留其它字段；事件 `magic-circle-delete{deleted,magicCircleId,magicCircle}`（`FightWorkMagicCircleDelete` L7-39；`deleteData` L20-26） |
| 140 | `MAGICCIRCLEUPDATE` | **work 层**（`playEffect140` 为空但映射 `FightWorkMagicCircleUpdate`）：需 `magicCircle` 对象；仅当当前 id 与 incoming id 相等（均缺失也视为相等）时 `refreshData` 六字段覆盖；否则不改状态并记 `reason:"id-mismatch"`；事件 `magic-circle-update{applied,...}`（`FightWorkMagicCircleUpdate` L7-36） |
| 141 | `CHANGETOTEMPCARD` | 需 `teamType`（`version>=1`）；`reserveStr` 为 `#` 分隔的 1 起手牌下标；把有效下标的 `tempCard=true`；不自动合牌（L1087-1103）；`CardInfo.tempCard` 输出，合牌结果 `tempCard=false` |
| 149 | `ADDHANDCARD` | 需 `teamType`；`hand.push_back(CardInfo)`（`FightCardInfoData` 化后 `table.insert(handCard, cardData)`）；`fightVersion<4` 后再 `CombineAdjacentCards`（L1126-1141） |
| 152 | `REMOVEENTITYCARDS` | 需 `teamType`；删除所有 `hand[].uid == targetId` 的牌（`targetId` 为拥有者 ID，不要求实体存在）；`fightVersion<4` 时追加合牌（L1149-1169） |
| 153 | `CARDSCOMPOSE` | 直接执行 `CombineAdjacentCards`（不依赖 teamType/版本；L1171-1175） |
| 154 | `CARDSPUSH` | 用 `cardInfoList` 生成的新手牌列表整体替换当前手牌（`FightDataUtil.coverData(newCards, handCard)`），不要求 teamType、不自动合牌；空数组清空手牌（L1177-1182） |
| 155 | `CARDREMOVE2` | 需 `teamType`；与 133 相同的 `reserveStr` 下标删除，但**不合牌**（L1184-1211） |
| 156 | `BFSGCONVERTCARD` | 需 `teamType`；`effectNum` 为 1 起手牌下标，越界时跳过（`SKIPPED_HAND_INDEX_MISSING`）；用 `CardInfo` 覆盖该手牌（L1213-1224） |
| 157 | `BFSGUSECARD` | 需 `teamType=1`（仅 `fightVersion>=1` 检查，同卡牌效果版本分支）；`effectNum` 为 1 起手牌下标，存在则删除该牌，越界 no-op；**不自动合牌**（L1227-1241） |
| 158 | `BFSGSKILLEND` | **work 层**（`playEffect158` 为空但映射 `FightWorkBFSGSkillEnd`）：无 payload 状态；将 `FightModel.forceParallelSkill=false` 并将 `FightWorkBFSGSkillStart.BeiFangShaoGeUniqueSkill=false`；事件 `bfsg-skill-end{forceParallelSkill:false,bfsgUniqueSkillActive:false}`（`FightWorkBFSGSkillEnd` L7-13）。原版同时派发 `SetHandCardVisible false,true` UI 事件，回放器不驱动 UI。 |
| 161 | `BFSGSKILLSTART` | **work 层**（`playEffect161` 为空但映射 `FightWorkBFSGSkillStart`）：无 payload 状态；将 `forceParallelSkill=true` 与 `bfsgUniqueSkillActive=true`；事件 `bfsg-skill-start{forceParallelSkill:true,bfsgUniqueSkillActive:true}`（`FightWorkBFSGSkillStart` L7-13）。原版同时隐藏手牌 UI，回放器不驱动 UI。 |
| 162 | `FIGHTSTEP` | 需 `fightStep` 对象；`playStepData`：actType 1/3/6 递归执行其 `actEffect[]`，actType 2 no-op，actType 4 递归执行 `playChangeHero`，actType 5 在嵌套步序内消费 `waveFightQueue`（4/5 可无 actEffect）；162 内再嵌 162 报 `UNSUPPORTED_NESTED_STEP`；事件 `nested-step`（actType/effectCount，无 actEffect 的 4/5 为 0）（L1255-1262；`playStepData` L2366-2378；`FightEnum.ActType` L135-142） |
| 167 | `STORAGEINJURY` | 需 `targetId` 与 `buff`；`entityMO:updateBuff(buff)` 与 7 相同（存在才覆盖，owner 匹配时同步 `buffDict`），事件 `buff-update`（L1275-1290） |
| 170 | `CARDACONVERTCARDB` | 与 156 相同：需 `teamType`；`effectNum` 为 1 起手牌下标，越界时跳过（`SKIPPED_HAND_INDEX_MISSING`）；用 `CardInfo` 覆盖该手牌（L1297-1309）；不自动合牌 |
| 171 | `HEROUPGRADE` | 需 `targetId` 实体存在；可选 `entity` upsert（target 仅用于存在性/legacy side，实际按 entity.uid upsert）；version<1 按 setEffectEntitySide 覆盖；事件 `entity-upsert`（L1311-1334） |
| 174 | `NOTIFYUPGRADEHERO` | 需 `targetId`；把 `effectNum` 加入 `entity.canUpgradeIds`（原版 `canUpgradeIds[id]=id`），事件 `notify-upgrade-hero`；`BattleState.entities[].canUpgradeIds` 输出排序数组（L1342-1350） |
| 188 | `ROUGEPOWERLIMITCHANGE` | 无目标；`rougeMagicLimit += effectNum`（`ExIndexForRouge.MagicLimit=3`），事件 `rouge-ex-change`（field=magicLimit）；BattleState `rougeExData.magicLimit`（L1368-1373） |
| 189 | `ROUGEPOWERCHANGE` | 无目标；`rougeMagic += effectNum`（`ExIndexForRouge.Magic=2`），事件 `rouge-ex-change`（field=magic）；BattleState `rougeExData.magic`（L1374-1379） |
| 190 | `ROUGECOINCHANGE` | 无目标；`rougeCoin += effectNum`（`ExIndexForRouge.Coin=1`），事件 `rouge-ex-change`（field=coin）；BattleState `rougeExData.coin`（L1380-1385） |
| 191 | `ROUGESPCARDADD` | 同 78：需 `teamType`；向手牌末尾追加 `uid="0"`、`skillId=effectNum` 的默认牌，不自动合牌；事件 `hand-add-default-card`（L1386-1399） |
| 192 | `DAMAGEFROMABSORB` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1400-1409） |
| 193 | `DAMAGEFROMLOSTHP` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1411-1420） |
| 195 | `INJURYBANKHEAL` | `setHp(currentHp + effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1422-1431） |
| 196 | `MASTERCARDREMOVE` | 同 133：需 `teamType`；`reserveStr` 为 `#` 分隔的 1 起下标删除；`fightVersion<4` 时追加 `CombineAdjacentCards`（L1433-1466） |
| 197 | `MASTERADDHANDCARD` | 同 149：需 `teamType`；`hand.push_back(CardInfo)`；`fightVersion<4` 时追加 `CombineAdjacentCards`（L1468-1483） |
| 202 | `ENCHANTBURNDAMAGE` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1485-1494） |
| 206 | `MOVE` | 无目标要求；`reserveStr` 按 `|` 分段、每段 `entityId#position`，`position` 缺省/非数字按 1（`tonumber(...) or 1`）；存在的实体 `entity.position=position`，未知实体跳过；事件 `entity-position-change`（L1496-1512） |
| 207 | `MOVEFRONT` | 先对可选 `targetId` 的实体设 `position=effectNum`，再按 206 的 `reserveStr` 规则批量设置；目标/列表实体不存在则跳过；`effectNum` 必填整数；事件 `entity-position-change`（L1513-1536） |
| 208 | `MOVEBACK` | 同 207（L1537-1560）：可选 target 先设 `position=effectNum`，再应用 `reserveStr` 列表 |
| 212 | `CHANGEROUND` | 无目标；每包开始时 `fieldCurRound=curRound`，本效果 `fieldCurRound += 1`，所有实体 `subCd=0`；事件 `field-round-advance`（before/after/entitiesReset）；BattleState 顶层 `fieldCurRound` 与 `entities[].subCd`（L1561-1569；`FightFieldDataMgr.curRound` L18；`FightEntityMO.subCd` L121） |
| 214 | `EXPOINTOVERFLOWBANK` | 需 `targetId`；`entity.storedExPoint += effectNum`；若带 `buff` 则同 7 执行 `updateBuff`（存在才覆盖，不新增注册，owner 匹配时同步 buffDict），事件 `ex-point-overflow-bank`（L1570-1581） |
| 228 | `SHIELDVALUECHANGE` | `shieldValue = effectNum`（`playEffect228` L1583-1591） |
| 233 | `ENTERFIGHTDEAL` | 与 59 相同：不要求 teamType，读取本包 `beforeCards1/teamACards1`，覆盖手牌→追加→`CombineAdjacentCards`（L1593-1595，直接调用 `distribute`）；事件 `hand-distribute`，group=1、automatic=false |
| 234 | `LAYERHALOSYNC` | 需 `targetId` 与 `buff`；与 7 相同执行 `updateBuff`（覆盖现有条目），L1597-1611；不新增 `buffDict` 注册，仅当 owner 匹配时同步已有快照 |
| 235 | `SUBHEROLIFECHANGE` | 需 `targetId`；`currentHp = currentHp + effectNum` 直接赋值，**不夹值**、不改 `maxHp`、不处理 `hurtInfo`（L1613-1621）；事件 `kind="sub-hero-hp-change"` |
| 236 | `GUARDCHANGE` | 需 `targetId`；`guard = guard + effectNum`（L1623-1631），不夹值；事件 `kind="guard-change"`；`BattleState.entities[].guard` 输出当前值 |
| 238 | `ENTITYSYNC` | 可选 entity upsert（team 按 entity.teamType，无 legacy side 覆盖），事件 `entity-upsert`（L1633-1638） |
| 241 | `NOTIFIYHEROCONTRACT` | **work 层**（无 `playEffect241`，映射 `FightWorkNotifyBindContract` L7-11）：`targetId` 可选（字符串/整数，缺失/null 表示清空 entityId）；`reserveStr` 必填字符串，按 `#` 分割并保留空段（等价 `FightStrUtil.split(tostring, "#")`）；写入 `FightModel.notifyEntityId/canContractList`，事件 `notify-contract-bind{entityId,candidateUids}`；BattleState 顶层输出 `notifyContract{entityId,candidateUids}`（未设置时 null，不由 FightData 快照重置）。 |
| 244 | `SPEXPOINTMAXADD` | 需 `targetId` 实体；仅当某个 Buff 的规范化 `featureTypes[]` 含 `"SpExPointMaxAdd"`（等价 `hasBuffFeature(BuffType_SpExPointMaxAdd)`；无此元数据按无特性）且 `exPointType==0(Common)` 时生效；`reserveStr` 为 `maxAdd#uniqueCost` 整数对，直接设 `expointMaxAdd=maxAdd`、`exSkillPointChange=uniqueCost`；事件 `ex-point-max-set`；否则 no-op（L1640-1666；`FightEntityMO:hasBuffFeature` L650-664；`changeExpointMaxAdd` L505-513；`changeServerUniqueCost` L529-535） |
| 247 | `CARDDECKGENERATE` | 无目标；按 `cardInfoList` 数组长度 `deckNum += len`（缺失按 0），事件 `deck-num-change`（delta/before/after）（L1667-1672） |
| 248 | `CARDDECKDELETE` | 同 247，`deckNum -= len`（L1674-1679） |
| 251 | `PROGRESSCHANGE` | 无目标；`buffActId` 非 0 时找 `progressDict[id]` 并 `value += effectNum`（缺失 no-op），`buffActId=0` 时 `progress += effectNum`；`effectNum` 必填整数；事件 `progress-change`（mode=entry/total）（L1681-1697；`FightProgressInfoData` L7-17） |
| 252 | `ASSISTBOSSSKILLCD` | 无目标；`effectNum` 必填整数，设置 `paTaCurrCd`（`FightPaTaDataMgr:setCurrCD`，L1699-1702）；事件 `assist-boss-skill-cd`；BattleState 顶层输出 `paTaCurrCd`（未设置时 null） |
| 253 | `DAMAGESHAREHP` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1703-1712） |
| 256 | `PROGRESSMAXCHANGE` | 无目标；`buffActId` 非 0 时用 `{id,max=effectNum,value=0,showId=effectNum1,skillId=tonumber(reserveStr)}` 覆盖该进度条目（缺失创建），事件 `progress-init`；`buffActId=0` 时 `progressMax += effectNum`、`fightParams[1]=tonumber(reserveStr)`（空串移除键）、`fightParams[2]=effectNum1`，事件 `progress-max-change`（L1714-1740；`FightParamData` L10/22） |
| 258 | `ZXQREMOVECARD` | 需 `teamType=1`（MySide，**所有版本**显式检查）；`effectNum` 为 1 起手牌下标，存在则删除该牌，不存在则 no-op；**不自动合牌**（L1742-1754） |
| 260 | `ASSISTBOSSCHANGE` | 同 238 的 entity upsert（team 按 entity.teamType），事件 `entity-upsert`（L1756-1761） |
| 263 | `DEADLYPOISONORIGINDAMAGE` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1763-1772） |
| 264 | `DEADLYPOISONORIGINCRIT` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L1774-1783） |
| 265 | `ASSISTBOSSSKILLCHANGE` | 无目标；可选 `assistBossInfo` 对象（缺省/null no-op），需整数 `currCd`、原版 `cdCfg`（兼容旧夹具 `cfgCd`）、`formId` 与 `skills` 数组（skillId/powerLow 整数，needPower/powerHigh 可选整数）；按 `powerLow` 升序保存/更新 `paTaBossInfo{currCd,cdCfg,cfgCd,formId,skills}`，同步 `paTaCurrCd=currCd`。原版 `switchBossSkill` **只**更新这四项，不覆盖 `roundUseLimit/exceedUseFree/params/type`、不重置 `preUsePower/preCostCd/useCardCount`；事件 `assist-boss-skill-change`（L1785-1788；`FightPaTaDataMgr` L35-58；`FightAssistBossSkillInfoMo` L7-12） |
| 267 | `ADDITIONALDAMAGE` | 需 `targetId`；仅 `processHurtInfo`（L1789-1797）；事件 `kind="additional-damage"`；`effectNum` 不直接改 HP |
| 268 | `ADDITIONALDAMAGECRIT` | 需 `targetId`；仅 `processHurtInfo`（L1799-1807）；事件 `kind="additional-damage-crit"` |
| 270 | `ACT174USECARD` | 不要求 `teamType`；`reserveStr` 为 `#` 分隔的 1 起手牌下标，按原版逆序删除存在下标对应的手牌（L1812-1821）；任何版本都不自动合牌 |
| 271 | `CHANGESHIELD` | `shieldValue += effectNum`（`playEffect271` L1823-1831） |
| 272 | `TOWERSCORECHANGE` | 无目标；`indicatorDict[165] += effectNum`（`FightEnum.IndicatorId.PaTaScore=165`），事件 `indicator-change`（mode=add, indicatorId=165）；BattleState `indicators[]`（L1833-1848） |
| 273 | `ACT174MONSTERAICARD` | 无目标；`cardInfoList` 为对象数组，按 `FightClientPlayCardData` 为每项添加 1 起 `index`，整表替换 `act174EnemyCards[]`；事件 `act174-enemy-cards-set`（L1849-1851；`FightPlayCardDataMgr` L13-15；`FightCardDataHelper.newPlayCardList` L913-921） |
| 274 | `AFTERREDEALCARD` | 用 `cardInfoList` 整手替换当前手牌（`newCardList` + `coverData`，L1853-1858）；不要求 teamType、不自动合牌 |
| 275 | `TEAMENERGYCHANGE` | 无目标；`effectNum` 为 side（仅 1 MySide / 2 EnemySide 生效，其他值 no-op），`effectNum1` 为增量，累加 `asfdMySideEnergy`/`asfdEnemySideEnergy`；事件 `team-energy-change`（L1860-1864；`FightASFDDataMgr:changeEnergy` L45-59） |
| 276 | `ALLOCATECARDENERGY` | 同 274：用 `cardInfoList` 整手替换当前手牌（L1866-1871）；不自动合牌 |
| 277 | `EMITTERENERGYCHANGE` | 无目标；`effectNum` 为 side（仅 1/2），`effectNum1` 为增量；仅对应 `asfdEmitterMySideEnergy`/`asfdEmitterEnemySideEnergy` 已有值（非 null）时累加，缺失 no-op；事件 `emitter-energy-change`（L1873-1877；`FightASFDDataMgr` L77-93；`FightASFDEmitterInfoMO` L7-14） |
| 280 | `EMITTERCREATE` | 需 `emitterInfo` 对象（energy 整数，缺省 0）与 `entity` 对象；upsert entity，按 team 设置 `asfdEmitterMySideEnergy`/`asfdEmitterEnemySideEnergy` 与 `asfdEmitterEntityId[1/2]`；事件 `emitter-entity-set`（L1879-1897） |
| 282 | `SHAREHURT` | 需 `targetId`；仅 `processHurtInfo`（L1899-1907）；事件 `kind="share-hurt"` |
| 283 | `PLAYERFINISHERSKILLCHANGE` | 无目标；可选 `playerFinisherInfo` 对象，按 `coverData` 语义用新对象覆盖旧值（缺省/null 清除）；事件 `player-finisher-info`；BattleState 顶层 `playerFinisherInfo` 输出对象或 null（L1909-1911；`FightDataUtil.coverData` L31-86） |
| 287 | `EMITTERREMOVE` | `effectNum` 为 side（1/2）；若 `asfdEmitterEntityId[side]` 存在，按该 id 从 entities 移除实体并清除 emitter id 与对应可选 energy；事件 `emitter-entity-remove`（L1913-1920） |
| 291 | `SIMPLEPOLARIZATIONLEVEL` | 无目标；`state.simplePolarizationLevel = effectNum`，事件 `simple-polarization-level`；BattleState 顶层输出 `simplePolarizationLevel`（L1925-1927） |
| 293 | `CALLMONSTERTOSUB` | 需 `teamType=1/2` 与 `entity` 对象；按 teamType 确定 team，upsert entity 并置 `isSub=true`（originSubList 投影）；事件 `entity-summon-sub`（L1929-1945） |
| 295 | `POWERINFOCHANGE` | 需 `targetId` 与 `powerInfo:{powerId,num,max}`；按 powerId 整项替换 `powerInfos[powerId]`（`FightPowerInfoData.New` + coverData），事件 `power-info-change`（L1950-1962；`refreshPowerInfo` L757-761） |
| 306 | `REDORBLUECOUNTCHANGE` | 需 `targetId` 与 `buff`；与 7 相同执行 `updateBuff`（L1964-1978） |
| 308 | `CARDHEATINIT` | 需 `teamType=1/2` 与 `cardHeatValue{id,upperLimit,lowerLimit,value,changeValue}`（id 必填整数，其余可缺省为 0）；写入 `cardHeat[teamType][id]` 整项，事件 `card-heat-init`（before/after 为对象或 null）；BattleState 顶层排序 `cardHeat[]`（L1980-1986） |
| 309 | `CARDHEATVALUECHANGE` | 需 `teamType=1/2`、`effectNum`（热度 id）、`effectNum1`（delta）整数；仅当该 team/id 条目存在时 `value += delta`，不存在 no-op；事件 `card-heat-change`（L1987-1998） |
| 310 | `CARDDECKNUM` | 无目标；`deckNum = effectNum`，事件 `deck-num-set`（L1999-2003） |
| 314 | `ENCHANTDEPRESSEDDAMAGE` | `setHp(currentHp - effectNum)`；若带 `hurtInfo` 执行 `processHurtInfo`（L2005-2014） |
| 316 | `SAVEFIGHTRECORDUPDATE` | 同 238 的 entity upsert（team 按 entity.teamType），事件 `entity-upsert`（L2016-2024） |
| 318 | `ROUNDOFFSET` | **work 层**（无 `playEffect318`，映射 `FightWorkRoundOffset` L7-15）：需整数 `effectNum`；先取 `getMaxRound() = maxRound - roundOffset`，设 `maxRound = srcMaxRound + offset`，再 `setRoundOffset(offset)`；因此有效上限 `maxRound - roundOffset` 保持不变，只有原始 maxRound/roundOffset 重编号。事件 `round-offset{maxRoundBefore,roundOffsetBefore,effectiveMaxBefore,maxRoundAfter,roundOffsetAfter,effectiveMaxAfter}`；BattleState 顶层输出 `roundOffset` 与 `maxRoundEffective`（`maxRound - roundOffset`）。FightData 快照更新原始 `maxRound` 时 `roundOffset` 保持（对应 `FightModel:updateData` 不改 roundOffset）。 |
| 320 | `ADDSPHANDCARD` | 需 `teamType`；追加 `cardInfo` 到手牌末尾（L2027-2036）；**任何版本都不自动合牌**，事件 `hand-add` |
| 322 | `CLEARMONSTERSUB` | 需 `teamType=1/2` 与 `reserveStr`（`#` 分隔 uid）；按顺序对每个 uid 删除首个 `isSub && team` 匹配的实体（缺失跳过）；事件 `sub-entity-remove`（removedUids/removedCount/entityCount）（L2038-2057） |
| 323 | `FIGHTTASKUPDATE` | 无目标；`fightTasks` 为对象数组（每项需整数 `taskId`，可选整数 `status` 与数组 `values`）；按 `FightTaskData` 字段（taskId/status/values）整项覆盖 `tasks[taskId]`，事件 `fight-task-update`（taskIds/taskCountAfter）；BattleState 顶层排序 `fightTasks[]`（L2059-2068；`FightTaskData.lua` L7-15） |
| 325 | `REMOVEMONSTERSUB` | 需 `targetId` 字符串；从 `entities` 中移除匹配 `entityId` 的实体，不存在时 no-op；事件 `entity-remove`（removed/entityCountBefore/After）；不触发死亡/掉落（L2070-2072） |
| 326 | `ADDCARDRECORDBYROUND` | 需 `targetId` 与 `buff`；与 7 相同执行 `updateBuff`（L2074-2088） |
| 330 | `FIGHTPARAMCHANGE` | 无目标；`reserveStr` 为 `id#offset|id#offset`，`fightParams[id] += offset`（默认 0），事件 `fight-param-change`（同 `GameUtil.splitString2`；L2090-2105） |
| 333 | `BLOODPOOLMAXCREATE` | **work-layer**（无 `playEffect333`）：`effectNum` 为 teamType 1/2，`effectNum1` 为增量，`configEffect=0` BloodPool / `1` HeatScale；team 不存在时以零初始化后 `max += delta`；事件 `blood-pool-max-create` / `heat-scale-max-create`（`FightWorkCreateBloodPool333` L7-43；`FightTeamDataMgr:checkBloodPoolExist/checkHeatScaleExist` L57-75） |
| 334 | `BLOODPOOLMAXCHANGE` | **work-layer**（无 `playEffect334`）：同 333 参数解析，对现有或新建的 pool/heatScale `max += effectNum1`；事件 `blood-pool-max-change` / `heat-scale-max-change`（`FightWorkBloodPoolMaxChange334` L7-43） |
| 335 | `BLOODPOOLVALUECHANGE` | **work-layer**（无 `playEffect335`）：同 333 参数解析，对 pool/heatScale `value += effectNum1`，不改变 max/crystal；事件 `blood-pool-value-change` / `heat-scale-value-change`（`FightWorkBloodPoolValueChange335` L7-43） |
| 337 | `NEWCHANGEWAVE` | 可选 `fight` 对象（缺省/null 为 no-op）；必填 `attacker/defender`、`isFinish`、`progress/progressMax`、`param[]`、`progressList[]`。按 `updateFightData` 重建活动实体列表（playerEntity/entitys/subEntitys/spEntitys/spFightEntities + attacker 的 assistBoss/emitter/vorpalith；`subEntitys` 置 `isSub=true`），未出现在新列表的旧实体保留为字典实体（`inList=false`；可选单实体 playerEntity/assistBoss/emitter/vorpalith 按 `listType` 在对应字段缺省时保留活动）；更新 `cardHeat/itemSkillInfos/deviceArea(重算 show)/qteInfo/clueArea/rouge2 音乐`、`isFinish/progress/progressMax/param/progressDic/fightTaskBox/customData(全类型按 FightCustomData 规则解码保存；type4 hero2Health→survivalHeroHealth)/attacker indicators/playerFinisherInfo/assistBossInfo/双方 energy 与 emitterInfo.energy`；更新 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`；**保存并恢复 `fieldCurRound` 与 `param[18]`**，手牌与 `fightVersion` 不变；事件 `fight-snapshot-update`（L2107-2117；`FightDataMgr:updateFightData` L59-61；各管理器 `updateData`：`FightEntityDataMgr` L419-456、`FightFieldDataMgr` L15-37、`FightTeamDataMgr` L31-55、`FightQTEDataMgr` L11-21、`FightPaTaDataMgr` L15-33、`FightASFDDataMgr` L10-25、`FightRouge2MusicDataMgr` L18-24）。`assistBossInfo.cdCfg` 为原版字段（兼容旧夹具 `cfgCd`），缺 `musicInfo` 保留旧音乐。 |
| 338 | `CHANGECARDENERGY` | 无 teamType；`reserveStr` 为 `index#delta|index#delta`，对存在的手牌 `energy += delta`；不自动合牌，事件 `card-energy-change`（L2118-2138） |
| 340 | `MAGICCIRCLEUPGRADE` | **work 层**（无 `playEffect340`，映射 `FightWorkMagicCircleUpgrade340`）：需 `magicCircle` 对象；无条件 `refreshData` 六字段覆盖，即使当前无术阵或 id 不同；事件 `magic-circle-upgrade{applied:true,...}`（`FightWorkMagicCircleUpgrade340` L7-15） |
| 345 | `SURVIVALHEALTHCHANGE` | 无目标；`effectNum1` 为 modelId，`effectNum` 为增量；仅当 `customData[Survival].hero2Health[modelId]` 已存在时 `value += effectNum`，否则 no-op；事件 `survival-health-change`（L2399-2419） |
| 349 | `BUFFUPDATE` 别名 | 需 `targetId` 与 `buff`；与 7 相同执行 `updateBuff`（L2140-2154） |
| 350 | `BUFFACTINFOUPDATE` | 需 `targetId`（实体）、`reserveId`（Buff uid 字符串/整数）与 `buffActInfo`（actId/param/strParam）；在 target.buffs 找到 Buff，按 actId 查找 actInfo（actId=1131 需 `strParam` 首段相同）；找到则整项覆盖，否则追加；owner 匹配时同步 buffDict；事件 `buff-actinfo-update`（L2156-2214） |
| 354 | `TOWERDEEPCHANGE` | 无目标；`indicatorDict[166] += effectNum`（`FightEnum.IndicatorId.TowerDeep=166`），事件 `indicator-change`；BattleState 顶层 `indicators[]` 输出（L2421-2435） |
| 356 | `ADDMAXROUND` | 无目标；`state.maxRoundOffset += effectNum`，事件 `max-round-offset`；BattleState 顶层输出 `maxRoundOffset`（L2455-2457） |
| 358 | `CRYSTALSELECT` | **work 层**（`playEffect358` 为空但映射 `FightWorkCrystalSelect358`）：需整数 `teamType` 1/2 与整数 `effectNum`；仅对已存在的该队 heatScale 执行 `setCrystal(effectNum)` 直接覆盖 crystal，不夹值、不改 max/value、不创建缺失 heatScale；事件 `heat-scale-crystal-select{applied,teamType,crystal,crystalBefore,crystalAfter,reason?}`（`FightWorkCrystalSelect358` L7-20；`FightDataHeatScale:setCrystal` L21-23）。原版同时写 PlayerModel 简单属性并发送 RPC，回放器不建模该客户端资料/网络写入。 |
| 359 | `CRYSTALADDCARD` | 同 `playEffect149`（L2440-2442 直接调用） |
| 360 | `ROUGE2MUSICCARDCHANGE` | 同 `playEffect154`（L2444-2446 直接调用）：用 `cardInfoList` 整手替换当前手牌，不要求 teamType、不自动合牌 |
| 361 | `ROUGE2MUSICBALLCHANGE` | 需 `teamType=1/2` 与 `rouge2MusicInfo` 对象（整数 `queueMax`、`musicNotes` 数组、可选 `type2SkillIdStr` 字符串与 `type2SkillId` 对象）；写入该队 `rouge2Music` 并把 queueMax/musicNotes 同步到全局 `rouge2QueueMax`/`rouge2ServerMusicNotes`；事件 `rouge2-music-change`（L2448-2453；`FightRouge2MusicInfo` L24-40；`FightRouge2MusicDataMgr` L26-42） |
| 363 | `INDICATORDIFFCHANGE` | `targetId` 为十进制指标 id 字符串（非实体）；`indicatorDict[id] += effectNum`，事件 `indicator-change`；BattleState `indicators[]` 输出（L2462-2477） |
| 368 | `EXTCAREERWEAK` | 需 `targetId`；`reserveStr` 为逗号分隔整数列表（可空，空串清空）；整表替换 `entity.weakCareers`，事件 `career-weak-set`；BattleState `entities[].weakCareers` 输出数组（L2495-2509） |
| 369 | `TOUGHNESSRECOVER` | 需 `targetId`；`reserveStr` 为 `toughnessPoint,toughnessValue` 两个整数；直接设置 `toughnessPoint`/`toughnessValue` 并把 `isBroken=false`（L2511-2522） |
| 370 | `TOUGHNESSCHANGE` | 需 `targetId`；`reserveStr` 为 `toughnessPoint,toughnessValue` 两个整数；分别累加到 `toughnessPoint`/`toughnessValue`（L2524-2534） |
| 371 | `BUFFERFLYADDHANDCARD` | 同 `playEffect149`（L2485-2487 直接调用） |
| 372 | `INITDEVICE` | 无队伍参数；`playEffect372` 调 `setDeviceArea(deviceAreaInfo)` 未传 side，**固定 MySide(1)** 并忽略顶层 teamType；`deviceAreaInfo` 对象（devices/clientDeviceList/powers/clientPowerList/showPowerList 可为数组）；保存设备区并按 `powers + clientPowerList` 重算 `showPowerList`（按 id 求和、`powerType=3`）；事件 `device-area-set`（teamType=1）（L2489-2493；`FightTeamDataMgr:setDeviceArea` L90-99；`FightDeviceAreaInfoData` L7-59） |
| 373 | `DEVICESKILLINDEX` | `teamType=1/2` 且设备区存在；`targetId` 为设备 uid，`effectNum` 为技能索引；分别在 `devices` 与 `clientDeviceList` 中找首个 uid 匹配的设备，设 `index=effectNum`、`clientIndex=effectNum`；事件 `device-skill-index`（serverUpdated/clientUpdated）（L2536-2559；`FightDeviceInfoData:actEffectSetIndex` L49-52） |
| 374 | `DEVICEPOWERCHANGE` | `teamType=1/2` 且设备区已存在；`reserveStr` 为 `id#value|...` 整数对，更新 `powers` 同 id 的 `power`，缺 id 追加 `{id,power,powerType=1}`；每次变化后重算 `showPowerList`；事件 `device-power-change`（L2561-2572；`FightDeviceAreaInfoData:changePower` L108-137、`_changeOnePowerValueByShow` L159-176） |
| 375 | `TOUGHNESSRESET` | 需 `targetId`；`reserveStr` 为空时 `toughnessPoint=toughnessValue=0、isBroken=false`；非空时第 1 段为 `point,value`，第 3 段等于 `"1"` 时 `isBroken=true` 否则 false（L2628-2646）；事件 `toughness-reset` |
| 376 | `MOVECARD` | 无目标；`effectNum`/`effectNum1` 为 1 起 start/end；start<end 将区间左旋、start>end 右旋（等价原版逐项移动），相同/越界 no-op；事件 `hand-rotate`（L2574-2597） |
| 377 | `UPDATECARDDATA` | 需 `teamType`；`effectNum1`（areaType）必须为 0；`cardIndex = effectNum`（1 起，必须在 `1..hand.size()`，否则 `HAND_INDEX_OUT_OF_RANGE`）；`hand[cardIndex] = CardInfo`（L2598-2612） |
| 378 | `INSERTHANDCARD` | 需 `teamType`（version≥1）与 `cardInfo`；`effectNum` 为 1 起插入位置（1..hand.size()+1）；插入后不自动合牌，越界记 `SKIPPED_INSERT_INDEX_MISSING`；事件 `hand-insert`（L2613-2623） |
| 381 | `COUNTERCHANGE` | 无目标；`effectNum` 为 counterId，`reserveStr` 为字符串值；`counterDict[id]=value`，事件 `counter-change`；BattleState 顶层 `counters[]`（L2651-2656） |
| 382 | `DEVICEPOWERCLEAR` | `teamType=1/2` 且设备区已存在；将 `powers` 与 `clientPowerList` 的 `power` 全置 0 并重算 `showPowerList`；事件 `device-power-clear`（clearedCount）（L2658-2669；`clearPower` L96-106） |
| 383 | `DEVICESTOP` | `teamType` 0/缺省→1；设备区存在时，`effectNum` 非 0 对 `devices` 中 targetId 匹配的设备按 skillId 找首个匹配技能置 `isStop=true`；`effectNum=0` 对该设备所有技能组的所有技能重置 `isStop=false`；事件 `device-stop-change`（mode/stop/restart；matchedDevices/changedSkills）（L2671-2689；`FightDeviceAreaInfoData:stopSkill` L307-313、`restartDeviceAttr` L39-45；`FightDeviceInfoData` L54-72） |
| 384 | `QTEPLUGINCREATE` | `teamType` 0/缺省按 1，1/2 有效；可选 `qteInfo` 对象（缺省/null no-op），需整数 `max` 与整数数组 `energies`，可选整数 `threshold/status/realMax`；按 `FightQTEInfoData:updateByInfo` 替换对应队伍 QTE（energies 清空后复制，status 缺省 Normal=0）；status=2 置 `qteEnteredSecondStage=true`，status=1 清除为 false；事件 `qte-info-update`（L2712-2714；`updateQteInfo` L2691-2710；`FightQTEDataMgr` L45-60；`FightQTEInfoData` L26-44） |
| 385 | `QTEPLUGINMAXCHANGE` | 同 384（L2716-2718，调用同一 `updateQteInfo`） |
| 386 | `QTEPLUGINUPDATE` | 同 384（L2720-2722，调用同一 `updateQteInfo`） |
| 387 | `QTEROUNDCHANGE` | 同 384（L2724-2726，调用同一 `updateQteInfo`） |
| 388 | `QTETOTALDAMAGEUPDATE` | **work 层**（`playEffect388` 为空但映射 `FightWorkQTETotalDamageUpdate388`）：需整数 `effectNum`；直接 `qteDataMgr:setQteTotal(effectNum)` 覆盖顶层 `qteTotal`，不影响 qteInfo；事件 `qte-total-damage-update{qteTotal}`；BattleState 顶层输出 `qteTotal`（`FightWorkQTETotalDamageUpdate388` L7-11；`FightQTEDataMgr:setQteTotal` L63-65）。 |
| 389 | `ENTITYSTATUSUPDATE` | 需 `targetId`；`entity.status = effectNum`，并令 `dead = (effectNum==2)`（`FightEnum.EntityStatus`: 0 Normal/1 Dying/2 Dead）；事件 `entity-status-update`；效果 9 DEAD 同步 status=2（L2731-2739） |
| 390 | `CLUEADD` | `teamType` 0/缺省按 1，1/2 有效；可选 `cluePosition` 对象（缺省/null no-op），`position` 整数（缺省 0），`clues` 数组；每个 clue 的 uid/entityUid 为字符串/整数、clueId 为整数（缺省 0）；按 team/position 新增或更新同 uid 的 clue；事件 `clue-add`（L2760-2762；`updateClueInfo` L2741-2758；`FightClueAreaInfoData` L53-63；`FightCluePositionData` L36-50） |
| 391 | `CLUEDEL` | 同 390 的 teamType/cluePosition 解析；仅当该 team/position 已存在时，按每个 clue 的 uid 删除（缺失 uid/position 跳过），事件 `clue-remove`（L2764-2766；`FightClueAreaInfoData` L65-79；`FightCluePositionData` L52-60） |
| 1002 | `UPDATEITEMPLAYERSKILL` | `teamType=1/2`；`reserveStr` 为 `skillId#count#cd` 整数串；在队伍 `itemSkillInfos` 中找首个 `skillId` 匹配项，覆盖 `count/cd`；无匹配/无该队数据 no-op；事件 `item-skill-update`（L2216-2238；`FightItemPlayerSkillInfoData` L7-12） |

**Round 45 实体载荷约定（67/86/125/171/238/260/316/280/293）：** `entity` 对象必填 `uid`（非空字符串/整数）、`teamType`（1/2）、`attr.hp`（整数）与 `currentHp`（整数）。已建模的可选字段：`characterId`（否则取 `modelId`）、`exPoint`、`shieldValue`、`guard`、`career`、`storedExPoint`、`exPointType`、`expointMaxAdd`、`exSkillPointChange`、`status`、`position`、`toughnessValue`、`toughnessPoint`、`weakCareers[]`、`buffs[]`、`powerInfos[]`、`SummonedList[]`、`dead/isBroken/isSub`。`buffs` 按 canonical uid 存 `EntityRuntime.buffs`，`powerInfos` 按 powerId 存，`SummonedList` 按 uid 存；不重建技能/装备/天赋，也不更新全局 `buffOwners/buffDict`。upsert 以 `entityId` 为键：已存在则原位替换，否则追加。

说明与边界：
- **不修改** `maxHp`、攻击、防御、暴击、Buff 等（不在 v1 范围；出现对应效果类型会 fail-closed）。
- 治疗/护盾后的上限、Buff 影响、反伤、追击、被动触发等均**不**在引擎内推导；权威应在 `RoundPacket` 中直接给出全部 `fightStep`（包含这些触发产生的效果）。
- Round 26/27 实现 `processHurtInfo` 的护盾吸收：① `reduceShieldBuffMap` 按 `|` 和 `#` 解析 offset，累加 `reduceShield` 并直接扣减目标 `shieldValue`（可实现负值，不夹值，和原版 L91-93 一致）；② `reduceTeamShareShieldBuffMap` 按 `buffDict`（引擎 `BattleRuntime.buffDict` + `buffOwners`）找到 Buff 对象，在所有 `actId==1125` 的 `param` 首项上减去 offset，并累加 `reduceTeamShareShield`；修改后若 owner 仍存活则回写其 `entity.buffs`。`absorbHurtParam` 非空即标记 `analysed=true`。effect 5 写入/覆盖注册表、effect 6 清除注册表；effect 56 只删除实体 Buff，不删注册表对象（沿用原版 `playEffect6` 才清 `buffDict` 的行为）；缺失 Buff/actInfo/param 或非整数项静默跳过（原版 `if buff`/`if data.actId`/`if value` 路径）。
- Round 11 新增的 HP/护盾效果只照抄原版处理器的直接运算；不推导 Buff、反伤、暴击公式或其他被动触发。`effectType=110` 只把 HP 设为 0，不替代 `DEAD(9)`；`359/371` 与 `149` 完全相同地解析 `cardInfo`。
- Round 12 的 133/152/153/155/156 只操作已由权威包提供的手牌；`reserveStr` 中的越界下标按原版忽略，156 的越界下标按原版跳过；`teamType=EnemySide` 的手牌效果按 `cardChangeIsMySide` 跳过。
- Round 13 的 Buff 以**原始 JSON 对象字典**保存在 `EntityRuntime.buffs` 并按 `buff.uid` 规范化键（字符串/整数）；`updateBuff` 在全字段替换模型下等价于覆盖条目。原版 `_dealBuffFeature` 对 `_playCardAddExpoint/_moveCardAddExpoint/_combineCardAddExpoint` 的重算、Buff 行为/属性/技能开关与 UI Buff 图标**未建模**；Buff 字典仅记录权威包给出的事实，不由此推导伤害/AI/费用。
- Round 15 的 85/154 使用 `cardInfoList` 逐项 `ParseCardInfo` 校验；85 要求列表长度 ≥ `reserveStr` 下标数，越界手牌按原版跳过；154 为空列表时手牌为空；两者都不追加合牌。
- Round 17 的 59/60 在 `fightStep` 与 `nextRoundBeginStep` 内均按效果顺序执行，使用本包顶层对应组缓存（缺失数组按空数组处理），每次分发都合牌。`fightVersion>=4` 不再末尾自动分发；`fightVersion<4 && isFinish=false` 仅在 `beforeCards1/teamACards1` 任一存在时自动分发第 1 组（事件 `phase="handDistribute"`、`automatic=true`）；第 2 组不会自动分发。v1 约定：v<4 自动路径若第 1 组的两个字段均缺省则保持手牌不变（原版 proto repeated 字段默认空表；此处保留旧包兼容行为）。
- Round 18 的 58/96 依赖原版 `FightEnum.UniversalCard1/2 = 30000001/30000002`：`ParseCardInfo` 对普通技能仍要求规则表可出，仅对这两个万能牌 ID 放行；`CanCombineCards` 对万能牌恒为 false，`MoveActCost` 为 0。58 生成 `uid="0"` 的新牌且不自动合牌；96 删除全部万能牌，`fightVersion<4` 时合牌。界面因 `MoveUniversal(3)`/万能牌拖拽合牌尚未实现，强制禁用万能牌的 PlayCard/MoveCard 并提示“万能牌拖拽/合牌（MoveUniversal 3）尚未实现”，CLI `ui card` 同样拒绝。108 直接替换 `maxHp`，不立即夹 `currentHp`；在后续 `setHp` 前可能出现 `currentHp > maxHp`，与 `playEffect108` + `defaultSetHp` 的行为一致。
- Round 19 实现 `MoveUniversal(3)`：`SkillRuleInfo.skillLevel` 来自角色 `skills[].rank`；`CanCombineWithUniversalCard` 对应 `FightCardDataHelper.canCombineWithUniversal`（目标非 SKILL3/特殊侧/Lorenz 附魔/万能牌、有下一级；Universal1 仅 rank1，Universal2 仅 rank1/2）。`BattleCardRuleEntry.universalTargets` 投影该万能牌可升级的原始 1 起手牌下标；界面保留万能牌的拖拽能力但阻止普通点击出牌，拖到目标后记录 `{kind:"move-universal",cardId,targetCardId}`，净手牌效果为移除万能牌。`ValidateCardOpers` 按 `FightCardModel:tryGettingHandCardsByOps` 模拟移动/升级/后续合牌，错误码包括 `CARD_NOT_UNIVERSAL`、`UNIVERSAL_COMBINE_NOT_ALLOWED`。**UI 局部边界**：由于尚未在本地投影升级后技能的名称/规则，界面在记录一次 MoveUniversal 后阻止继续操作，仅允许提交当前前缀（引擎/宿主校验本身支持其后的 PlayCard/MoveCard）；等待权威回包后才恢复。CLI 新增 `ui move-universal <universalCardId> <targetCardId>`。
- Round 20 补齐 Round 19 的 UI 局部边界：`BattleCardRules.hand[]` 进一步输出 `skillLevel/nextSkillId/universalEligible` 与 `upgrades[]`（后续每一级的 `skillId/skillLevel/nextSkillId/playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/universalEligible`）。前端 `rebuildAuthUiFromActions()` 从 `baseCards` 克隆，使用升级链更新目标牌名/描述/品阶/动画提示与规则；万能牌目标判断改为按目标**当前** `skillLevel/universalEligible/upgrades` 动态计算（U1 仅 rank1，U2 可 rank1/2），从而支持同一回合连续 U1→U2 升级、升级后继续 `PlayCard`/`MoveCard`，不再在一次 MoveUniversal 后锁定。仅 `isCardOpEnd`/AP 门控照常生效；仍不能普通点击万能牌。
- Round 22 新增 3 个非空处理器：`56 BUFFDELNOEFFECT` 使用 `targetId + buff.uid` 调用 `delBuff`，与 6 共用 Buff 字典删除语义（事件 `kind="buff-del"`，以 `effectType=56` 区分）；`130 ORIGINDAMAGE` / `131 ORIGINCRIT` 仅对目标调用 `processHurtInfo`（`reduceHp`、韧性、`broken` 取自 `hurtInfo`；无 `hurtInfo` 时不变并记 `SKIPPED_NO_TARGET_HP_CHANGE`，`effectNum` 不作为直接 HP 变化），事件 `origin-damage`/`origin-crit`。状态处理器 46→**49**，总支持 173。
- Round 23 新增 4 个非空处理器：`196 MASTERCARDREMOVE` 复用 133 的 `reserveStr` 下标删除与 `fightVersion<4` 合牌；`197 MASTERADDHANDCARD` 复用 149 的 `cardInfo` 追加与版本合牌；`235 SUBHEROLIFECHANGE` 直接 `currentHp += effectNum`（不夹值、不处理 hurtInfo、不改 maxHp，事件 `sub-hero-hp-change`）；`236 GUARDCHANGE` 直接 `guard += effectNum`（事件 `guard-change`，BattleState 新增 `entities[].guard`，初始 0）。状态处理器 49→**53**，总支持 177。
- Round 24 新增 6 个非空处理器：`267 ADDITIONALDAMAGE` / `268 ADDITIONALDAMAGECRIT` / `282 SHAREHURT` 仅对目标调用 `processHurtInfo`，事件分别为 `additional-damage` / `additional-damage-crit` / `share-hurt`（无 hurtInfo 时不变并跳过）；`274 AFTERREDEALCARD` / `276 ALLOCATECARDENERGY` 用 `cardInfoList` 整手替换，**不自动合牌**（任何版本）；`320 ADDSPHANDCARD` 需 teamType，向手牌追加 `cardInfo`，**任何版本都不自动合牌**。状态处理器 53→**59**，总支持 **183**。
- Round 25 新增 2 个非空处理器：`170 CARDACONVERTCARDB` 与 156 相同（`cardChangeIsMySide` + `effectNum` 手牌下标 + `cardInfo` 覆盖，越界跳过，不合牌）；`270 ACT174USECARD` 不检查 `teamType`，按 `reserveStr` 的 `#` 下标逆序删除存在的手牌，任何版本都不自动合牌（事件复用 `hand-remove`，不写 `handSizeAfterCombine`）。状态处理器 59→**61**，总支持 **185**。
- Round 28 新增 5 个非空处理器：`233 ENTERFIGHTDEAL` 与 59 相同（读 `beforeCards1/teamACards1` 并合牌）；`258 ZXQREMOVECARD` 仅 MySide，按 `effectNum` 删除单张手牌、不自动合牌；`234 LAYERHALOSYNC` / `306 REDORBLUECOUNTCHANGE` / `326 ADDCARDRECORDBYROUND` 均与 7 相同执行 `updateBuff`（不新增 `buffDict` 注册，仅同步已有 owner 快照）。状态处理器 61→**66**，总支持 **190**。
- Round 29 新增 4 个非空处理器：`157 BFSGUSECARD` 与 258 类似但 teamType 仅在 version≥1 要求 MySide，按 `effectNum` 删除单张且不自动合牌；`360 ROUGE2MUSICCARDCHANGE` 同 154 用 `cardInfoList` 整手替换；`369 TOUGHNESSRECOVER` 用 `reserveStr` 的两个整数设置 `toughnessPoint/toughnessValue` 并清除 `isBroken`；`370 TOUGHNESSCHANGE` 将两个整数累加到 `toughnessPoint/toughnessValue`。状态处理器 66→**70**，总支持 **194**。
- Round 30 新增 3 个非空处理器：`97 CHANGECAREER` 直接设置目标 `career=effectNum`；`141 CHANGETOTEMPCARD` 需 teamType（version≥1）并按 `reserveStr` 的 `#` 下标把有效手牌标为 `tempCard=true`、不合牌；`174 NOTIFYUPGRADEHERO` 把 `effectNum` 加入目标 `canUpgradeIds` 集合。`CardState` 新增 `tempCard`（`CardInfo` 可带 bool/int，输出到 BattleState，合牌后清零）；`EntityRuntime` 新增 `career`（预览从角色 `identity.career` 初始化）与 `canUpgradeIds`（BattleState 输出数组）。状态处理器 70→**73**，总支持 **197**。
- Round 31 新增 4 个非空处理器：`214 EXPOINTOVERFLOWBANK` 给目标 `storedExPoint += effectNum`，若带 buff 则同 7 覆盖现有条目；`291 SIMPLEPOLARIZATIONLEVEL` 设 `state.simplePolarizationLevel=effectNum`；`356 ADDMAXROUND` `state.maxRoundOffset += effectNum`；`368 EXTCAREERWEAK` 将 `reserveStr` 逗号整数列表整表替换目标 `weakCareers`（空串清空）。BattleState 新增顶层 `simplePolarizationLevel/maxRoundOffset` 与实体 `storedExPoint/weakCareers[]`。状态处理器 73→**77**，总支持 **201**。
- Round 32 新增 2 个非空处理器：`91 EXPOINTMAXADD` 与 `113 EXSKILLPOINTCHANGE` 均要求 target 且仅 `exPointType==Common(0)` 生效，分别累加 `expointMaxAdd` 与 `exSkillPointChange`；非 Common 时跳过并记 `SKIPPED_NON_COMMON_EXPOINT`。`EntityRuntime` 新增 `exPointType`（默认 0，预览 actor 可带入）、`expointMaxAdd`、`exSkillPointChange`，BattleState 输出三字段。状态处理器 77→**79**，总支持 **203**。
- Round 33 新增 3 个非空处理器：`127 POWERMAXADD`（powerId=configEffect，存在则 `max += effectNum`）、`128 POWERCHANGE`（存在则 `num += effectNum`）、`295 POWERINFOCHANGE`（payload `powerInfo` 按 powerId 整项替换 `{powerId,num,max}`）。`EntityRuntime` 新增 `powerInfos` 映射，预览 actor 可带 `powerInfos[]` 初始化，BattleState `entities[].powerInfos[]` 按 powerId 排序输出。状态处理器 79→**82**，总支持 **206**。
- Round 34 新增 4 个非空处理器：`338 CHANGECARDENERGY` 按 `reserveStr` 的 `index#delta|...` 修改存在手牌的 `energy`（不合牌）；`349` 与 7 相同的 `updateBuff`；`354 TOWERDEEPCHANGE` 对 `indicatorDict[166] += effectNum`；`363 INDICATORDIFFCHANGE` 将 `targetId` 解析为十进制指标 id 并累加 `effectNum`。BattleState 顶层新增排序 `indicators[]`（`{id,num}`）。状态处理器 82→**86**，总支持 **210**。
- Round 35 新增 2 个非空处理器：`117 INDICATORCHANGE`（`configEffect=60016` 增加/设值，id 4/6/168 累加，其他 id 设为 effectNum；60017 清除；事件 `indicator-change`）；`350 BUFFACTINFOUPDATE`（按 `reserveId` 在 target 的 Buff 找 `buffDict`，按 `buffActInfo.actId` 查找/追加 actInfo，actId 1131 需 `strParam` 首段相同；owner 匹配时同步 buffDict）。状态处理器 86→**88**，总支持 **212**。
- Round 36 新增 4 个非空处理器：`375 TOUGHNESSRESET`（空串清 0/false；否则 `point,value|...|flag` 设置两项与 `isBroken=(第三段=="1")`）；`378 INSERTHANDCARD`（teamType+cardInfo，`effectNum` 1 起位置插入、不合牌）；`381 COUNTERCHANGE`（`counterDict[effectNum]=reserveStr`）；`389 ENTITYSTATUSUPDATE`（`status=effectNum`、`dead=(effectNum==2)`；9 DEAD 同步 status=2）。新增 `EntityRuntime.status`、`BattleRuntime.counterDict` 与 BattleState `entities[].status`/顶层 `counters[]`。状态处理器 88→**92**，总支持 **216**。
- Round 37 新增 4 个非空处理器：`247 CARDDECKGENERATE` / `248 CARDDECKDELETE` 按 `cardInfoList` 数组长度加/减 `deckNum`；`310 CARDDECKNUM` 设 `deckNum=effectNum`；`330 FIGHTPARAMCHANGE` 按 `id#offset|...` 累加 `fightParams`。BattleState 顶层新增 `deckNum` 与排序 `fightParams[]`（`{id,value}`）。状态处理器 92→**96**，总支持 **220**。
- Round 38 新增 6 个非空处理器：`78 SPCARDADD` / `191 ROUGESPCARDADD` 追加 `uid="0"`、`skillId=effectNum` 的默认牌（不合牌）；`188/189/190` 分别累加 `rougeMagicLimit/rougeMagic/rougeCoin`；`272 TOWERSCORECHANGE` 累加 `indicatorDict[165]`；`283 PLAYERFINISHERSKILLCHANGE` 按新对象覆盖 `playerFinisherInfo`（缺省/null 清除）。BattleState 顶层新增 `rougeExData{coin,magic,magicLimit}` 与 `playerFinisherInfo`（对象或 null）。状态处理器 96→**102**，总支持 **226**。
- Round 38 的 78/191 在原版没有合牌调用，引擎保持不自动合牌；188/189/190 只改三个 Rouge 数值，不解析 `exTeamStr` 的 SupportHeroSkill（索引 4）；272 只写 PaTaScore 指标，不触发塔层/胜负；283 只保存权威包给出的对象，不推导终结技可用性/回合限制。
- Round 39 新增 6 个非空处理器：`206 MOVE` / `207 MOVEFRONT` / `208 MOVEBACK` 修改 `EntityRuntime.position`（列表 `entityId#position`，位置非数字按 1，未知实体跳过；207/208 先改可选 target）；`252 ASSISTBOSSSKILLCD` 设置 `paTaCurrCd`；`308 CARDHEATINIT` / `309 CARDHEATVALUECHANGE` 维护 `cardHeat[teamType][id]`。BattleState 实体新增 `position`，顶层新增 `paTaCurrCd` 与排序 `cardHeat[]`。状态处理器 102→**108**，总支持 **232**。
- Round 39 的位置与热度仅作为权威事件状态记录：不改变站场队列/敌我顺序，不由此推导攻击目标、伤害或 AI；`cardHeat` 不推导抽牌/费用/技能；`paTaCurrCd` 不自动递减或触发 Boss 技能。
- Round 40 新增 6 个非空处理器：`134/135/136` 维护实体的 `summoned` 字典（134 按 uid 写入、135 删除、136 加 level；不依赖召唤物配置，不计算 stanceId/stanceIndex）；`167 STORAGEINJURY` 复用 7 的 `updateBuff` 语义；`275 TEAMENERGYCHANGE` 只接受 side 1/2 并累加队伍 ASFD 能量（其他 side no-op）；`323 FIGHTTASKUPDATE` 按 taskId 用 `{taskId,status,values}` 覆盖 `fightTasks`。BattleState 实体新增 `summoned[]`，顶层新增 `asfdEnergy{mySide,enemySide}` 与排序 `fightTasks[]`。状态处理器 108→**114**，总支持 **238**。
- Round 40 的召唤物/能量/任务只记录权威事件给出的状态：不推导召唤物配置、站姿位置、技能；队伍能量不参与技能求解；fightTasks 不驱动额外战斗/AI。
- Round 41 新增 6 个非空处理器：`384/385/386/387` 均调用 `updateQteInfo`，将 `qteInfo{max,energies,threshold,status,realMax}` 写入对应队伍 QTE 状态；`status=2(QTE_SECOND)` 置 `qteEnteredSecondStage=true`，`status=1(QTE_FIRST)` 清除为 false；`390/391` 按 `teamType→position→clue uid` 维护线索表（390 新增/更新，391 删除；缺失位置/uid 跳过）。BattleState 顶层新增排序 `qteInfo[]`、`qteEnteredSecondStage` 与 `clueArea[]`。状态处理器 114→**120**，总支持 **244**。
- Round 41 的 QTE/线索只保存权威包给出的状态：QTE 不播动画、不推导技能；线索不参与伤害/胜负；`qteInfo` 缺省/no-op 保留原值，`cluePosition` 缺省/no-op 保留原值。
- Round 42 新增 6 个非空处理器：`251 PROGRESSCHANGE` / `256 PROGRESSMAXCHANGE` 维护 `progress/progressMax/progressDict` 并写入 `fightParams[1/2]`；`273 ACT174MONSTERAICARD` 保存带 index 的敌方 174 卡列表；`277 EMITTERENERGYCHANGE` 仅对已存在 emitter 能量按 side 1/2 累加；`361 ROUGE2MUSICBALLCHANGE` 保存队伍/全局音乐信息；`376 MOVECARD` 对子区间左/右轮换。BattleState 顶层新增 `progress/progressMax/progressDict[]`、`act174EnemyCards[]`、`rouge2Music[]/rouge2QueueMax/rouge2ServerMusicNotes[]`、`asfdEmitterEnergy{mySide,enemySide}`。状态处理器 120→**126**，总支持 **250**。
- Round 42 的进度/音乐/发射器状态仅记录权威包给出的事实：不推导进度技能、音乐技能或 QTE 伤害；`277` 在 emitter 信息缺失时保持 no-op；`376` 仅改变手牌顺序，不触发合牌。
- Round 43 新增 6 个非空处理器：`265 ASSISTBOSSSKILLCHANGE` 按 powerLow 排序保存助战 Boss 技能并同步 paTaCurrCd；`325 REMOVEMONSTERSUB` 从 entities 移除 targetId 匹配实体；`345 SURVIVALHEALTHCHANGE` 仅对已存在生存 hero2Health[modelId] 累加；`372 INITDEVICE` 保存设备区并按 powers+clientPowerList 重算 showPowerList；`374 DEVICEPOWERCHANGE` 更新/追加 server power 后重算 showPowerList；`382 DEVICEPOWERCLEAR` 把 server/client power 全置 0 后重算 showPowerList。BattleState 顶层新增 `paTaBossInfo`、`deviceArea[]`、`survivalHeroHealth[]`。状态处理器 126→**132**，总支持 **256**。
- Round 43 的助理 Boss、生存生命、设备功率仅记录权威包给出的状态；`325` 移除空实体不影响后续未知实体校验；`345` 缺少已存在条目时 no-op；设备 `showPowerList` 只做按 id 求和重算，不触发设备技能/费用。
- Round 44 新增 3 个非空处理器：`373 DEVICESKILLINDEX` 只在 devices/clientDeviceList 的首个 uid 匹配设备上设 index/clientIndex；`383 DEVICESTOP` 非 0 skillId 对每个匹配设备停止首个同 skillId 技能，0 时重置该设备全部技能 isStop=false；`1002 UPDATEITEMPLAYERSKILL` 只更新队伍 itemSkillInfos 中首个同 skillId 的 count/cd。状态处理器 132→**135**，总支持 **259**。
- Round 44 的设备/物品技能仅更新既有设备区/队伍条目，不创建新设备或物品技能；缺失队伍/设备/技能时 no-op；不触发技能释放/费用/冷却推进。
- Round 45 新增 11 个非空处理器：`67/86/125/171/238/260/316` 对 entity 载荷做 upsert（67/86/125/171 在 version<1 时按 setEffectEntitySide 规则确定侧别；238/260/316 仅按 entity.teamType）；`280 EMITTERCREATE` upsert emitter entity 并设置 side 能量/实体 id；`287 EMITTERREMOVE` 按 side 移除 emitter entity 并清空能量/id；`293 CALLMONSTERTOSUB` upsert 并标记 `isSub=true`；`322 CLEARMONSTERSUB` 按 reserveStr 的 `#` uid 删除同 team 的 sub entity。BattleState 实体新增 `isSub`，顶层新增 `asfdEmitterEntity{mySide,enemySide}`。状态处理器 135→**146**，总支持 **270**。
- Round 45 的实体载荷只映射引擎已有字段；技能表、装备、等级/天赋、Buff 特性重算不建模；`280/287` 只维护 `asfdEmitterEntityId` 与对应能量，不创建额外 AI/表现；`322` 仅删除 `isSub=true` 的实体，普通实体保留。
- Round 46 新增 3 个非空处理器：`54 REDEALCARD` 从 `redealCardQueue` 队首取牌组覆盖手牌后合牌（队列空仅合牌；顶层 `redealCards` 扩展用于缓存独立 RedealCardInfoPush）；`162 FIGHTSTEP` 以 actType 1/3/6 递归执行嵌套 `actEffect[]`（actType 2 no-op；嵌套 162 拒绝）；`212 CHANGEROUND` 在每包开始载入 `fieldCurRound=curRound` 后 +1 并把所有实体 `subCd=0`。新增 BattleState 顶层 `fieldCurRound`、`redealQueueCount` 与实体 `subCd`。**此前累计计数少计 1，现修正：Round 45 后实际为 147 个处理器 / 271 个类型；Round 46 后为 150 个处理器 / 274 个类型。**
- Round 46 的 `54` 使用可选传输扩展 `redealCards`（原版为独立 RedealCardInfoPush，不是 FightRoundData 字段），未提供时仅执行合牌；`162` 只支持一层嵌套，当轮 actType 4/5 报错（Round 52/53 已分别支持 5 与 4）；`212` 的 `fieldCurRound` 与包序 `state.round` 独立，不改变下一包 curRound 校验。
- Round 47 新增 1 个非空处理器 `107 MONSTERCHANGE`：version>=1 先用旧 entity（按 payload uid）把 targetId 移入 sub（position=旧 position、isSub=true），再用 payload upsert 并置 isSub=false；version<1 用 setEffectEntitySide 覆盖 side 并保留 isSub；entity.teamType==MySide 且带 deviceAreaInfo 时对 MySide 执行 372 设备区初始化。同时**修正 372 语义**：playEffect372 的 setDeviceArea 未传 side，固定写 MySide(1)，忽略顶层 teamType；Round 47 测试覆盖该行为。状态处理器 150→**151**，总支持 **275**。
- Round 47 边界：107 在 version>=1 时要求 entity.uid 已存在（否则 `UNKNOWN_ENTITY`）；targetId 不存在或为 `0`/`-99999` 时只替换 change 实体不移动 sub；372 现有调用方传入 teamType=2 也会写 MySide。
- Round 49 新增 `244 SPEXPOINTMAXADD`：target 存在、Buff 具有 `SpExPointMaxAdd` 特性且 `exPointType==0(Common)` 时，按 `reserveStr="maxAdd#uniqueCost"` 直接把 `expointMaxAdd`/`exSkillPointChange` 设为目标值；事件 `ex-point-max-set`。特性通过 Buff JSON 的可选 `featureTypes[]` 规范化元数据判断（原始 `FightBuffInfoData` 无此字段；由上游按原版 buff_act 配置生成）。状态处理器 151→**152**，总支持 **276**，仅剩 `337`。
- Round 49 边界：无 `featureTypes` 元数据时按无特性处理（244 no-op）；非 Common 也 no-op；`reserveStr` 必须恰为两个整数格；不重新计算 `getMaxExPoint()` 或技能费用。
- Round 51 新增 `337 NEWCHANGEWAVE`：`fight` 缺省/null 时 no-op；否则先整体校验快照（实体载荷、队伍字段、`isFinish`、`progress/progressMax`、`param[]`、`progressList[]` 等），任一错误原子拒绝。应用顺序对应原版：实体列表重建→队伍数据（cardHeat/itemSkill/device/QTE/clue/music）→字段/参数/进度/任务/customData/indicators/终结技/助理 Boss/ASFD；最后恢复 `fieldCurRound` 与 `fightParams[18]`（原值不存在则删除）。状态处理器 152→**153**，总支持 **277**；原版 277 个 `playEffectN` 已全部覆盖（153 个非空处理器 + 124 个显式空处理器 no-op）。
- Round 51 边界（Round 55/56/61 更新）：337 更新 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`（`fightVersion` 仍为 FightModel._version，不随快照变）；实体列表重建时旧实体若不在新活动列表则转为 `inList=false` 的字典实体，不再直接丢弃；Round 56 按 listType 保留缺省可选单实体；Round 61 新增双方 `bloodPool{value,max}`、`heatScale{value,max,crystal}`（字段存在才覆盖，缺省保留旧值）与 `assistBossInfo.roundUseLimit/exceedUseFree/params/type`。Round 62 起，337/换波的 `updateData` 在 attacker.assistBossInfo 存在时重置 `paTaPreUsePower/paTaPreCostCd/paTaUseCardCount=0` 并输出 BattleState `paTaRuntime{preUsePower,preCostCd,useCardCount}`；effect 265 不重置/不覆盖这些配置。Round 63 起，`customData` 全类型按 `FightCustomData` 规则保存：type 1/3/4/5/6/7/8/9/10 的 data 字符串 JSON 解码，type 2 及其它保留原始字符串；Bad JSON 按类型报 INVALID_FIELD；type4 的 hero2Health 仍单独投影 survivalHeroHealth，其余字段只保存不解释。Round 64 新增：`BuildEnemyIndicators` 对应的 defender indicators 保存为 `enemyIndicatorDict` 并输出 BattleState `enemyIndicators[]`；type7 customData 的 `buffId2CheckRelicMap` 字符串解码为 `rouge2BuffId2RelicDict` 输出，非法内嵌 JSON 报 INVALID_FIELD。
- Round 52 新增 `actType=5 CHANGEWAVE`：映射 `FightRpc:onReceiveFightWavePush` 的独立缓存（`FightCacheFightDataMgr.cache` FIFO）。顶层可选 `waveFights[]` 在步骤前按数组顺序追加到持久 `waveFightQueue`；`actType=5` 从队首取出并执行与 337 相同的 `updateFightData` 快照映射，但**不回写** `fieldCurRound/param18`，快照内 `curRound`/`param` 直接生效。空队列为该步骤的审计 no-op（事件 `wave-change{consumed:false}`）；成功消费事件 `wave-change{consumed:true,queueBefore,queueAfter,entityCount,isFinish,fieldCurRound,progress,progressMax}`。队列可跨回合保留，BattleState 顶层新增 `waveQueueCount`。`actType=5` 不读取 `actEffect`，效果 162 可嵌套该步骤（嵌套事件 effectCount=0）。其余边界与 337 的快照字段子集相同；包末尾仍由 RoundPacket 的 `isFinish/fightResult/actPoint/moveNum` 覆盖相应字段，`state.round` 仍由包序推进。
- Round 52 边界：当轮 `actType=4 CHANGEHERO` 尚未实现（Round 53 已实现）；`waveFights[]` 是传输归一化扩展（原版为独立 `FightWavePush` 推送，不是 `FightRoundData` 字段），每个元素按与 337 相同的 `ValidateFightSnapshot` 完整校验，任一失败整包拒绝且不入队。
- Round 55 更新 `FightData` 快照：`ValidateFightSnapshot` 新增校验 `version/maxRound/curRound/curWave/battleId/episodeId/fightActType`（可选整数）、`isRecord`（bool）、`lastChangeHeroUid`（string/int）、`magicCircle`（可选 object/null：magicCircleId/round/electricLevel/electricProgress/maxElectricProgress 整数，createUid string/int）。`ApplyFightSnapshot` 保留未出现在新活动列表的旧实体为 `inList=false` 字典项；更新上述字段到 `BattleRuntime`；`BattleStateToJson` 输出 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`。界面结算回合上限优先读取 BattleState `maxRound`（预览初始化来自 stage.maxRound）。`fieldCurRound`/`param18` 仍按 337 恢复，`fightVersion` 不变。
- Round 56 新增 `EntityRuntime.listType`（`player/normal/sub/sp/spFight/assistBoss/emitter/vorpalith/none`）并输出到 BattleState `entities[].listType`：快照重建时 normal/sub/sp/spFight 旧列表总是被替换（未列入者→字典 inactive）；可选单实体 playerEntity/assistBoss/emitter/vorpalith 只在快照对应字段存在时替换，字段缺省/null 时旧实体保持 `inList=true` 与原 listType。若可选字段提供同 uid 新实体则替换并保留 listType；若提供不同 uid 则旧实体变字典 inactive。107/293/CHANGEHERO 的列表变更同步维护 `listType`（sub→`sub`，normal→`normal`，新字典实体→`none`，CHANGEHERO from→`normal`）。Round56 测试新增 `ally-player`(player)+`ally-boss`(assistBoss)：快照省略两字段时均保持活动，随后提供同 uid assistBoss 快照时替换数据、仍保留 playerEntity，总实体向量 8、BattleState 活动 entities 4。
- Round 53 新增 `actType=4 CHANGEHERO`：按 `playChangeHero`（L2270-2330）执行。若 `fromId` 实体不存在则事件 `hero-change{changed:false,reason:"from-missing"}` 且不改状态；`toId` 存在且不等于 `"0"` 时先把 `to.position` 写回 `from.position`、再把 `to.position=-1`；仅处理 `actEffect[]` 中 `effectType=107` 且带 `entity` 的项（version≥1 按 entity.teamType，version<1 走 setEffectEntitySide），通过 `replaceEntityMO` 语义按 uid upsert；随后把 `toId` 从所属活动列表移除但保留在实体字典、把 `fromId` 从原 sub 列表移除并插入普通列表（`isSub=false,inList=true`）。新增 `EntityRuntime.inList` 区分字典条目与活动列表；BattleState `entities[]` 只输出 `inList=true` 的实体，`getById`/目标查找仍可解析字典内非活动实体。支持实体 uid 替换；如果 107 entity.uid 是全新 uid，它只进入字典（`inList=false`）。事件 `hero-change`（fromId/toId/changed/fromFound/targetFound/targetWasInList/fromWasSub/fromWasInList/fromTeam/positionMoved/replacements/replacedIds/activeEntityCount）。actType 4 的其他 effectType 原版忽略；`actType=4` 的 `actEffect` 可省略，效果 162 可嵌套 4（nested event effectCount=0）。
- Round 53 边界：列表只有“普通/sub”投影；原版 `getOriginListById` 可识别更多 listType，换人后实体 team 与旧 side 列表不一致的特殊数据未建模。非活动实体仍可被 `FindEntity`/目标校验命中（对应 entityDataDic），但不在 BattleState `entities[]` 展示，也不参与 UI 渲染。缺失/非法 `fromId`/`toId` 的验证按可选字段（string/int）处理；from 查不到为 no-op。
- Round 54 新增 `RoundPacket.endDungeon`（可选，仅 `isFinish=true`）：依据 `FightResultModel:onEndDungeonPush`，校验并归一化 `chapterId/episodeId/playerExp/star/firstPass`、`firstBonus/normalBonus/advencedBonus/additionBonus/timeFirstBonus`、`dropBonus[{type,bonus}]`、`updateDungeonRecord/canUpdateDungeonRecord/oldRecordRound/newRecordRound`、`assistUserId/assistNickname/totalRound/extraStr` 并写入 `BattleRuntime.endDungeon`，BattleState 原样输出（缺省 null）。每个 bonus 必填整数 `materilType/materilId/quantity`。界面结算浮层在 `endDungeon` 非 null 时显示星级/首通/经验/记录/协助/分组奖励，app_state 提供 `battleHasEndDungeon/battleSettlementEpisodeId/battleSettlementStar/battleSettlementBonusCount`；非结束包携带 `endDungeon` 报 `SETTLEMENT_WITHOUT_FINISH`，坏奖励字段原子拒绝。
- Round 54 边界：v1 只规范化并展示 `EndDungeonPush` 原始事实；不实现原版 `_addExp` 将 Exp 奖励累加到 playerExp、按 Faith/Exp 过滤、按 bonusTag/稀有度/类型排序、`isEnterUseFreeLimit` 的 normalBonus 拆分、活动类型 dropBonus 重排、BossRush 的 extraStr 特殊处理。奖励列表顺序保持原数组顺序；`endDungeon` 与关卡静态 `rewards` 无推导关系，不从 `stage.rewards` 生成或补发。
- `playEffect75/149/377` 后的自动合牌使用“全局合牌规则表”（所有已加载角色 `skills[]` 的 `skillId → {nextSkillId,isBigSkill}` 合并；同技能同拥有者才可合）。
- 状态中 `toughnessValue/toughnessPoint` 初始为 0（当前内容接口未导入韧性初值），仅按 `hurtInfo` 的增量变化；`isBroken` 初始 false。
- 实体 `guard` 初始 0；仅由效果 236 直接增减，不夹值；Round 77 起 actor HUD 在 Guard 非 0 时于数字末尾显示 `· G<guard>`，tooltip 追加 `Guard <guard>`（BattleState/CLI 仍输出原值）。

#### 纯表现 work-only 效果（Round 68/73/75/76，15 个）

`198 FIGHTCOUNTER`、`222 RESISTANCES`、`246 GUARDBREAK`、`249 DELCARDANDDAMAGE`、`279 CARDDECKCLEAR`、`339 CLIENTEFFECT`、`341 NUODIKARANDOMATTACK`、`342 NUODIKATEAMATTACK`、`344 GETSECRETKEY`、`351 REALDAMAGEKILL`、`352 BUFFDELREASON`、`353 RANDOMDICEUSESKILL`、`367 EMITTEREXTRADEMAGE`、`1000 EZIOBIGSKILLDAMAGE`、`1001 EZIOBIGSKILLORIGINDAMAGE`。这些类型没有 `playEffectN`，原版 work 的 `onStart` 仅调用 `onDone(true)`、显示 float/特效/音频或派发纯 UI/客户端事件（279 仅牌库按钮 CardClear 动画，339 仅客户端 UI 事件/表现视图，353 仅打开骰子视图并设置 `tempMgr.douQuQuDice`，该标志仅被 `FightDiceView` 读取），不修改战斗数据模型；1000/1001 的静态 helper 并非 `onStart` 调用。引擎将其纳入支持集合，验证只要求 `effectType` 为整数，额外 payload 记入 `ignoredFields[]`，应用时产生 `{kind:"presentation",presentationOnly:true,effectType,phase,step,effect}` 事件且 BattleState 不变。带 timeline、随机或 used-card 模型的 work（如 336/343/349、159/160 等）不在此集合，仍按既有 no-op 或 fail-closed 处理。

#### 当前按空处理器 no-op 的集合（Round 21；Round 69 后 117 个）

以下 effectType 在 `FightCalculateDataMgr.lua` 中均有显式空 `playEffectN`，但原版 `FightStepBuilder.EffectType2FlowOrWork` 可能把它们映射到 work 层（当前仍有 15/61/87 等 work 映射待逐项审计）。当前 117 个仅表示回放器尚未建模其 work 层状态而暂按 no-op 接受，**不等同于原版客户端一定无状态变化**；138/139/140 已因术阵 work 层、158/161 因 BFSG 标志、358 因 heatScale 晶体、388 因 qteTotal 实装而移出本集合。引擎对暂按 no-op 的效果仅要求 `effectType` 为整数，不读取 payload，额外字段记入 `ignoredFields[]`，应用时产生 `{kind:"noop",emptyHandler:true,effectType,phase,step,effect}` 事件且不改状态。当前 181 个非 no-op = 153 个非空 `playEffectN` 处理器 + 13 个有状态 work 层处理器（138/139/140/158/161/241/318/333/334/335/340/358/388）+ 15 个纯表现 work-only 处理器（198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001）。没有对应函数的未知 effectType 仍报 `UNSUPPORTED_EFFECT`。

```text
8, 13, 14, 15, 16, 17, 19, 20, 21, 22, 23, 24, 26, 27, 28, 29, 30, 31,
32, 33, 34, 35, 36, 37, 39, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52,
53, 55, 61, 63, 64, 65, 66, 68, 69, 70, 71, 72, 73, 74, 76, 79, 80, 81,
82, 83, 84, 87, 88, 89, 90, 92, 93, 94, 95, 98, 99, 100, 101, 102, 103,
104, 105, 106, 112, 114, 115, 116, 118, 119, 120, 121, 122, 123, 124,
126, 129, 132, 137, 142, 143, 144, 145, 146, 147, 148,
150, 151, 159, 160, 163, 164, 165, 166, 168, 169, 172, 173,
269, 289, 294, 355, 362, 364, 366, 379, 380
```

### 3.6 `endDungeon`（EndDungeonPush 规范化投影；Round 54）

`RoundPacket.endDungeon` 是可选对象，仅允许与 `isFinish=true` 同包出现；缺失/null 表示权威未提供结算数据（BattleState 输出 `endDungeon:null`，界面保留通用提示）。字段依据 `FightResultModel:onEndDungeonPush`（L7-41）与各奖励初始化函数（L43-147、L239-248）：

| 字段 | 类型 | 缺省 | 说明 |
|---|---|---|---|
| `chapterId` / `episodeId` | int | 0 | 结算所属章节/关卡；原版直接取 msg |
| `playerExp` | int | 0 | 服务器给出的玩家经验；原版还会把各奖励中 `MaterialEnum.Exp` 的 quantity 累加，v1 不重算、保留原值 |
| `star` | int | 0 | 结算星数 |
| `firstPass` | bool | false | 是否首通 |
| `firstBonus[]` / `normalBonus[]` / `advencedBonus[]` / `additionBonus[]` / `timeFirstBonus[]` | Bonus[] | [] | 原版 EndDungeonPush 各奖励列表；**字段名 `advencedBonus` 为原版拼写**。v1 保留原数组顺序，不排序、不合并、不按 MaterialType 过滤 |
| `dropBonus[]` | `{type:int, bonus:Bonus[]}` | [] | 原版 `dropBonus`（Act155/158、Act153、Act217、Normal2Simple 等类型由客户端另行拆分；v1 保留原始 type+bonus） |
| `updateDungeonRecord` / `canUpdateDungeonRecord` | bool | false | 是否更新/可更新通关记录 |
| `oldRecordRound` / `newRecordRound` | int | 0 | 旧/新通关回合数 |
| `assistUserId` | string/int/null | null | 协助者 ID（原样） |
| `assistNickname` / `extraStr` | string | "" | 协助者昵称、附加串；`extraStr` 原版对 BossRush 有额外处理，v1 仅保存 |
| `totalRound` | int | 0 | 总回合数 |

`Bonus = {materilType:int, materilId:int, quantity:int}`，三项均为必填整数。`endDungeon` 任一字段/奖励格式非法时整包原子拒绝；不接受未知奖励数组结构。原版 `_addExp`、按 Faith/Exp 过滤、按 bonusTag/稀有度/类型排序、`isEnterUseFreeLimit` 的 normalBonus 拆分、BossRush/活动额外奖励等未建模；`endDungeon` 只记录权威给出的结算事实，不推导/补发奖励，也不写回关卡静态奖励表。

### 3.7 卡牌目标候选与 `opers.toId`（Round 57）

- `SkillRuleInfo` 从角色技能 `effect` 对象读取 `targetLimit`（`FightEnum.TargetLimit`: 0=None / 1=EnemySide / 2=MySide）、`logicTarget` 字符串，并扫描 `behavior1..9` 是否以 `60032#` 开头（`hasBehavior60032`）。
- `GetTargetCandidates(state, cardRules, skillId, fromId)` 对应 `FightHelper.getTargetLimits`（L503-562）与 `FightSkillTargetView`（L41-63）：
  - `targetLimit=2` 取 MySide（ally），其它（包括缺失技能 fallback）取 EnemySide；`targetLimit=0` 返回空；
  - 只取 `inList=true`、非 sub、非 assistBoss 的实体（实体字典中非活动实体不参与）；
  - `logicTarget=="3"` 从结果中移除 `fromId`（施法者自己）；
  - `logicTarget=="1"` 且技能含 `behavior60032#`：原版按 skillGroup1/2 长度过滤，引擎实体未建模该字段，返回空（fail-closed）；
  - 若实体的规范化 Buff `featureTypes[]` 含 `CantSelect` 或 `CantSelectEx`，剔除。
- `EvaluateBattleCardRules` 为 `cardRules.hand[].targetCandidates` 与每个 `upgrades[].targetCandidates` 输出候选 ID 数组；升级链使用升级后的 skillId。
- `ValidateCardOpers`：PlayCard 提供非空 `toId` 时必须在当前技能候选列表中，否则报 `TARGET_NOT_ALLOWED`；空 `toId` 允许（原版 `getTarget` 可用 `curSelectEntityId`/默认候选补全）。
- 界面：选牌按当前牌候选列表自动选合法目标（当前目标不合法时取候选首个，无候选则 toId 省略）；HUD 可点击任意活动 actor，若已有出牌动作则点击目标必须属于最近一张已选牌候选，否则报错拒绝；每个 PlayCard 动作记录独立 `targetEntityId`，提交时各 op 写自己的 `toId`；MySide 必杀自动选 ally 而非默认敌方。
- 边界：`getSideEntitys` 本就不排除 dead，因此候选列表也不按 dead 过滤；原版 `entityType==3` 过滤和特定章节（RoleDuDuGu 等）过滤未建模；CantSelect 依赖 Buff `featureTypes[]` 规范化元数据；60032 需要实体 skillGroup 数据，当前 fail-closed。

### 3.8 卡牌费用 Buff 特性投影（Round 58）

- 原版 `FightCardDataHelper.playActCost`（L517/L541/L591 等处）在基础费用分支后查 `entityMo:hasBuffFeature(FightEnum.BuffFeature.SkillNoUseActPoint)`、`BuffType_BigSkillNoUseActPoint`、`BuffType_NotBigSkillNoUseActPoint`：技能带对应 feature 时 `costPoint=0`（大技能只看 big 开关，非大技能只看 non-big 开关；技能表缺失时 big/non-big 开关不参与）。
- `CostContext` 由 owner 实体的 Buff JSON 规范化 `featureTypes[]` 投影：
  - `SkillNoUseActPoint` → `skillNoUseActPoint=true`；
  - `BigSkillNoUseActPoint` → `bigSkillNoUseActPoint=true`；
  - `NotBigSkillNoUseActPoint` → `notBigSkillNoUseActPoint=true`。
- `EvaluateBattleCardRules` 对每张手牌按 `card.uid` 找 owner 实体并计算该牌的 `playCost`；升级链条目沿用同一 owner 的 CostContext 但按升级后技能的 `isBigSkill` 判定；`ValidateCardOpers` 在每次 PlayCard 模拟时用当前牌的 owner CostContext 计算费用。
- 边界：`featureTypes[]` 是上游按原版 Buff Act 配置生成的规范化元数据；没有该元数据按无特性（费用不减免）。`FightBuffHelper.simulateBuffList` 的临时 AddBuff 模拟与出牌可用性 `canUseCardSkill` 仍未建模；`MakePlayCardOperation` 直接调用者仍可显式传 CostContext。

### 3.9 PlayCard 扩展载荷 `param2/param3/cardParam1`（Round 59）

- 原版 `FightViewHandCard:buildPlayHandCardFlow`（L869-913）在创建操作前，若 `param3` 非 0 则把 `cardInfoMO.skillId=param3`；随后 `FightCardModel:tryGettingHandCardsByOps`（L339-418）对 PlayCard 先 `table.remove(cards, param1)`，若 `param2` 存在则再 `table.remove(cards, param2)` 并在丢弃后跑 `getCombineIndexOnce` 合牌循环；`cardParam1` 只在 `FightViewPlayCard`（L439-441）转成 LorenzRecordSkillId 记录元数据。
- Round 59 `ValidateCardOpers`：
  - `param2`（可选非负整数）：按 param1 移除后的当前手牌 1 起下标；>0 时校验并移除该牌，再执行 `CombineAdjacentCards`；`0` 作为界面未选择弃牌的哨兵（不弃牌）；越界/类型错报 `HAND_INDEX_OUT_OF_RANGE`/`INVALID_FIELD`。
  - `param3`（可选非负整数）：非 0 时构造 `playedCard=hand[param1]` 并把 `skillId` 覆盖为 param3，再以覆盖后的技能执行 `CanPlayCard`、目标候选校验与 `PlayActCost`；未知技能报 `INVALID_CARD_SKILL`；原始手牌在操作后被移除。
  - `cardParam1`（可选字符串）：写入 `Operation.cardParam1` 透传；不影响费用/目标/手牌。格式按原版 `<skillId>#<entityUid>`（引擎仅校验为字符串，不解释 Lorenz 记录）。
- 边界：原版 `tryGettingHandCardsByOps` 在每次操作后都会调用合牌，当前实现只在 PlayCard 带正 param2 弃牌时追加相邻合牌（不改变既有 MoveCard/普通 PlayCard 的索引语义）；UI 仍不生成 param2/param3/cardParam1 载荷，当前由 CLI/宿主校验接口支持；`FightBuffHelper.simulateBuffList` 与 `FightBuffHelper.simulateSkillehavior` 未建模。

### 3.10 每次本地卡牌操作后的自动合牌（Round 60）

- 原版 `FightCardModel:tryGettingHandCardsByOps`（L339-418）在 MoveCard / PlayCard / MoveUniversal 每个分支末尾都会执行 `getCombineIndexOnce(cards, ...)` 的相邻合牌循环；普通合牌条件由 `FightCardDataHelper.canCombineCard`（同技能、同 owner、非万能/特殊/Lorenz、非 big（SKILL3 例外）、`nextSkillId != 0`）决定。
- Round 60 `ValidateCardOpers`：MoveCard 重排后、PlayCard（含可选 param2 弃牌）后、MoveUniversal 已更新目标后，均调用 `CombineAdjacentCards(hand, cardRules)`；`CardOperValidation.finalHand` 输出所有本地操作及自动合牌后的手牌，供测试/宿主读取。
- 界面 `rebuildAuthUiFromActions` 新增 `combineAdjacentAuthHand(hand, byId)`：每个 MoveCard / PlayCard / MoveUniversal 分支后按相邻同 uid/skill、非万能且 `rule.upgrades[0]` 存在的牌合并；目标 `energy += 被合并牌.energy`、`tempCard=false`、`applyUniversalUpgrade` 更新名/品阶/规则；合牌结果继续影响后续动作的当前手牌下标。
- 边界：JS 合牌条件使用 cardRules 提供的 `skillId/uid/nextSkillId/upgrades`，未读取实体技能表做 big/SKILL3/Lorenz 二次判断（这些已由 cardRules 的 upgrades/nextSkillId 投影）；UI 不生成带 param2/param3/cardParam1 的载荷；parser 仍拒绝未知 MoveCard payload。

## 4. 接口 D3：状态 `BattleState`（引擎 → CLI/界面）

初始状态来自 `BuildBattlePreviewMessage(stageId, party)` 的旧回放路径：实体 = `party[]` 中 `reserve!=true` 者（`team="ally"`）+ `enemies[]` 中 `frontlinePreview=true` 者；`currentHp=hp=maxHp`（预览里 `hp==maxHp`）；`exPoint=0, dead=false, shieldValue=0, guard=0, toughness*=0, isBroken=false`；`hand=[]`（预览阶段手牌仅为界面卡面演示，不是服务器手牌）；`operate.actPoint=0, moveNum=0, extraMoveAct=0`；`round=1`；`phase="operate"`。预览里的 `reserve=true` 我方后备不会进入这一旧回放初始状态；本地模式改用 `local::World`（见 §M1）。

```json
{
  "format": "re1999-battle-state",
  "schemaVersion": "1.0",
  "stageId": "stage.10805",
  "round": 2,
  "phase": "operate",
  "fightVersion": 4,
  "entities": [
    { "entityId": "ally-1", "characterId": "character.37", "team": "ally",
      "maxHp": 4380, "currentHp": 4380, "exPoint": 3, "shieldValue": 0, "guard": 0, "dead": false,
      "toughnessValue": 0, "toughnessPoint": 0, "isBroken": false, "buffs": [] },
    { "entityId": "enemy-1", "characterId": "enemy.180201", "team": "enemy",
      "maxHp": 11654, "currentHp": 11654, "exPoint": 0, "shieldValue": 0, "guard": 0, "dead": false,
      "toughnessValue": 0, "toughnessPoint": 0, "isBroken": false, "buffs": [] }
  ],
  "hand": [ /* CardInfo[] */ ],
  "operate": { "actPoint": 3, "moveNum": 0, "extraMoveAct": 0 },
  "power": 12,
  "aiUseCards": [ /* CardInfo[] */ ],
  "heroSpAttributes": [ { "uid": "ally-1", "attribute": { "revive": 1, "heal": 20 } } ],
  "clothSkillInfos": [ { "skillId": 7001, "cd": 2, "needPower": 3, "type": 4 } ],
  "isFinish": false,
  "fightResult": null
}
```

| 字段 | 语义 |
|---|---|
| `round` | **当前待操作回合号**（初始 1；成功应用未结束的 `curRound=n` 包后变 `n+1`；结束时保持 `curRound`） |
| `phase` | `"operate"`（可继续下一回合）/`"finished"`（`isFinish=true` 已到达） |
| `entities[]` | 顺序：我方（按编队）→ 前沿敌方（按槽位）；`currentHp` 通常由 setHp 夹在 `[0,maxHp]`，但效果 235 可直接加减且不夹值；`exPoint` 来自 `exPointInfo.exPoint` 与效果 111（不夹值）；`guard` 初始 0，由效果 236 直接累加（不夹值）；`dead` 仅由效果 9 置位；`buffs[]` 为效果 5/6/7/56 维护的原始 Buff 字典条目（按规范化 uid 排序） |
| `hand[]` | 由 `beforeCards1/teamACards1` 分发、`75/149/377` 修改、以及相邻合牌后的结果；`CardInfo` 字段同 §3.4（已知字段规范化输出） |
| `operate` | 供下一回合操作/卡片前端规则使用的 `actPoint / moveNum / extraMoveAct`（全部来自包内字段/效果 77） |
| `power` | FightModel.power：由顶层 `power` 更新（缺失保持旧值），供 cloth skill/UI 费用展示；不自行推导（Round 80） |
| `simplePolarizationLevel` / `maxRoundOffset` | 原版 TempMgr/FieldMgr 的简单投影：效果 291 直接设值、效果 356 累加，不参与结果/胜负推断 |
| `aiUseCards[]` | 包内 `aiUseCards` 原样保留（规范化 CardInfo），仅展示 |
| `heroSpAttributes[]` | 按 uid 排序的 SP 属性模型：每条 `{uid, attribute}`，attribute 仅含 HeroSpAttributeMO 复制的 24 个整数/缺省字段；由顶层 `heroSpAttributes` 更新，空数组不改变旧 map（Round 78） |
| `clothSkillInfos[]` | 按输入顺序保存的 cloth skill 模型（`skillId/cd/needPower/type`）；由顶层 `skillInfos` 非空数组整体替换，空数组保持旧列表（Round 79） |
| `isFinish` / `fightResult` | 来自包内 `isFinish` 与 `fightResult`（或回放文件 `endFight.fightResult`）；引擎不推断 |

**`events[]`（回放输出，用于 CLI 审计与后续 UI 演出；不属于 `BattleState` 持久字段）**：

```json
{ "seq": 1, "round": 1, "step": 0, "effectType": 2, "targetId": "enemy-2",
  "hpBefore": 11654, "hpAfter": 6654, "damage": 5000, "reduceHp": -5000 }
```

- 每个被处理的 effect 生成一条（含 `king`：`damage/crit/heal/dead/shield/set-hp/hand-level-change/hand-add/hand-replace/extra-move/…`），包含 `before/after` 便于核对；被原版规则跳过的记入 `skipped[]`（`{path, code, message}`）。
- `warnings[]` 仅用于不影响确定性的提示（如 `ignoredFields[]` 汇总）。

## 5. 接口 D4：多回合回放文件 `BattleReplay`（CLI/测试输入）

```json
{
  "format": "re1999-battle-replay",
  "schemaVersion": "1.0",
  "stageId": "stage.10805",
  "party": ["character.37"],
  "rounds": [
    { "curRound": 1, "fightVersion": 4, "actPoint": 3, "moveNum": 0, "extraMoveAct": 0,
      "isFinish": true, "fightStep": [], "nextRoundBeginStep": [], "exPointInfo": [] }
  ],
  "endFight": { "fightResult": 1 }
}
```

- `rounds[]` 元素 = 去掉 `format/schemaVersion` 包络的 `RoundPacket`（其余字段同 §3）。应用顺序即数组顺序；`curRound` 必须依次为 1,2,3…（允许跳号？**不允许**，`ROUND_OUT_OF_ORDER`）。
- `endFight.fightResult`（可选）：等价于原版 `EndFightPush.record.fightResult`，在全部回合应用后写入状态。**仅当 `rounds[]` 中存在 `isFinish=true` 的回合包时才允许出现**；否则整份回放被拒绝（`RESULT_WITHOUT_FINISH`）。
- 该文件用于：① 单元测试中的合成协议夹具（明确标注“合成夹具”，不能当作原版游戏结果）；② 将来从抓包/服务端导出的权威回合存档。

## 6. 引擎 C++ API（已实现，头文件 `re1999/battle_replay.hpp`）

```cpp
namespace re1999::battle {

struct ReplayIssue { std::string code; std::string path; std::string message; };

struct EntityRuntime {
    std::string entityId, characterId, team;
    std::int64_t maxHp = 0, currentHp = 0, exPoint = 0, shieldValue = 0, guard = 0;
    std::int64_t toughnessValue = 0, toughnessPoint = 0;
    bool dead = false, isBroken = false;
};

struct BattleRuntime {                    // 见 §4 BattleState
    std::string stageId;
    int round = 1;
    int fightVersion = 4;
    bool isFinish = false;
    std::optional<int> fightResult;
    std::vector<EntityRuntime> entities;
    std::vector<CardState> hand;          // §3.4（battle_rules.hpp 的 CardState）
    int actPoint = 0, moveNum = 0, extraMoveAct = 0;
    std::vector<CardState> aiUseCards;
};

struct ReplayResult {
    bool ok = false;
    std::vector<ReplayIssue> errors;      // 任一 error => 状态未改
    std::vector<ReplayIssue> skipped;     // 原版规则跳过/未使用字段
    std::vector<std::string> ignoredFields; // 被忽略的原版/扩展字段路径
    std::vector<Json> events;             // 已应用效果日志
    Json state;                           // BattleState JSON（成功时）
};

struct UniversalUpgradeRule {
    int skillId = 0, skillLevel = 0, nextSkillId = 0;
    int playCost = 0, moveCost = 0;
    bool canPlay = false, canPlayAtEdge = false, requiresEdge = false;
    bool canMove = false, universalEligible = false;
};
struct BattleCardRuleEntry {
    int playCost = 0, moveCost = 0;
    bool canPlay = false, canPlayAtEdge = false, requiresEdge = false;
    bool canMove = false, canCombineWithNext = false;
    std::vector<int> universalTargets; // universal card only: 1-based original hand indexes
    int skillLevel = 0, nextSkillId = 0;
    bool universalEligible = false;
    std::vector<UniversalUpgradeRule> upgrades; // next levels of this card state
};
struct BattleCardRules {
    std::int64_t actPoint = 0, moveNum = 0, extraMoveAct = 0;
    bool allPlayCardsCantUse = false, isCardOpEnd = false;
    std::vector<BattleCardRuleEntry> hand;
};
struct CardOperValidation {
    bool ok = false;
    std::vector<ReplayIssue> errors;
    std::int64_t playCost = 0, moveCount = 0, effectiveCost = 0;
};

// 由 BuildBattlePreviewMessage 的 JSON 构建初始状态（前沿实体规则见 §4）。
BattleRuntime BattleRuntimeFromPreview(const Json& previewMessage);

// 输出 §4 BattleState JSON。
Json BattleStateToJson(const BattleRuntime& state);

// 客户端卡片前端规则的只读投影（每张手牌费用/可出/可移/可合、基线 isCardOpEnd）。
BattleCardRules EvaluateBattleCardRules(const BattleRuntime& state, const CardRuleTable& cardRules);
Json BattleCardRulesToJson(const BattleCardRules& rules);

// 校验 RoundRequest.opers：按原版顺序模拟 MoveCard 重排 / PlayCard 移除 /
// MoveUniversal 移动+升级+合牌、当前 1 起下标、canPlay/canMove、费用与 AP；
// 失败不产生任何权威结果。
CardOperValidation ValidateCardOpers(const BattleRuntime& state, const CardRuleTable& cardRules,
                                    const Json& opers);

// 应用单个回合包（先完整校验再落账；失败不改 state）。cardRules 为全局合牌表。
// endFightResult：可选，等价于 EndFightPush.record.fightResult，仅在该包 isFinish=true 时生效。
ReplayResult ApplyRoundPacket(BattleRuntime& state, const Json& roundPacket,
                              const CardRuleTable& cardRules,
                              std::optional<int> endFightResult = std::nullopt);

// 便捷：按 §5 回放整个文件（返回最终状态 + 累积 events/skipped/errors）。
ReplayResult ReplayBattleFile(const Json& battlePreviewMessage, const Json& replayFile,
                              const CardRuleTable& cardRules, BattleRuntime* finalState = nullptr);
}
```

- 说明：`CardState` 复用 `re1999::battle::battle_rules.hpp`；`CardRuleTable` 由各角色定义 `CardRuleTableFromCharacterJson` 逐项 `Add` 合并成全局表。
- 所有校验在落账前完成（两遍：validate → apply），保证“失败不改状态”。
- 实现补充：`SkillRuleInfo` 增加 `playable`（group 为 active_1/active_2/unique）用于手牌载荷 `INVALID_CARD_SKILL` 校验；`events[]` 每条含 `seq/phase/step/effect/effectType/kind/targetId/hpBefore/hpAfter/...`，`ReplayBattleFile` 聚合后重新连续编号。

## 7. 错误码 / 跳过码（v1）

| 错误码（errors，导致整包拒绝、状态不变） | 触发条件 |
|---|---|
| `INVALID_FORMAT` / `SCHEMA_VERSION_UNSUPPORTED` | 包络/版本不符 |
| `INVALID_FIELD` / `MISSING_FIELD` | 类型错误、必填缺失、枚举非法 |
| `ROUND_OUT_OF_ORDER` | `curRound != state.round` |
| `ROUND_AFTER_FINISH` | 已 finished 后再来回合包 |
| `RESULT_WITHOUT_FINISH` | `isFinish=false` 时提供 `fightResult`（或 `endFight` 先于结束） |
| `SETTLEMENT_WITHOUT_FINISH` | `isFinish=false` 的包携带 `endDungeon` |
| `RESULT_VALUE_INVALID` | `fightResult` 不在 `{1,0,-1,2}` |
| `UNKNOWN_ENTITY` | `targetId` / `entity.id` / `CardInfo.uid`（除 `"0"`、`"-99999"`）/ `exPointInfo.uid` 不在当前实体表 |
| `UNSUPPORTED_EFFECT` | `effectType` 不在 §3.5 白名单 |
| `UNSUPPORTED_EFFECT_PAYLOAD` | 如 377 的 `effectNum1 != 0`，或携带 v1 未支持且会影响状态的载荷（Buff、`cardInfoList` 重写等） |
| `INVALID_HURT_ABSORB_PARAM` | `absorbHurtParam` 不是合法 JSON 对象，或其中的 map/offset 类型或格式非法 |
| `UNSUPPORTED_ACT_TYPE` | 未知 `actType`（1/3/6 效果、2 跳过、4 CHANGEHERO、5 CHANGEWAVE 已支持） |
| `HAND_INDEX_OUT_OF_RANGE` | 效果 377 的 `effectNum` 不在 `1..hand.size()` |
| `TARGET_NOT_ALLOWED` | `ValidateCardOpers` 的 PlayCard `toId` 不在该技能的客户端目标候选列表 |
| `LIMIT_EXCEEDED` | §1.6 的规模上限 |
| `INVALID_CARD_SKILL` | `CARDLEVELCHANGE`(75) 的 `effectNum` 或 `CardInfo.skillId`（149/377）不是已加载角色定义中的已知可出技能（防止把 0/任意值写进手牌） |
| `REPLAY_FORMAT_ERROR` | 仅 `BattleReplay` 文件：`rounds` 非数组、`endFight` 提前等 |

| 跳过码（skipped；不报错，状态按原版规则“不执行该效果”） | 触发条件 |
|---|---|
| `SKIPPED_OTHER_SIDE_HAND_EFFECT` | 75/149/377 的 `teamType == 2`（EnemySide）且 `fightVersion ≥ 1` |
| `SKIPPED_HAND_INDEX_MISSING` | 效果 75 的 `handCard[cardIndex]` 不存在（原版显式 return） |
| `SKIPPED_BUFF_STEP` | `actType == 2`（BUFF 步） |
| `SKIPPED_NO_TARGET_HP_CHANGE` | 效果 2/3 无 `hurtInfo`（原版 processHurtInfo 直接 return） |
| `IGNORED_FIELD` | 未使用的原版/扩展字段（记入 `ignoredFields[]`，不计入 skipped） |

## 8. CLI（已实现）

```bat
:: 回放一个 BattleReplay 文件；成功输出 BattleState（+可选 events）；失败输出 errors 并退出 3
re1999_cli replay --replay FILE [--app-root PATH] [--with-events] [--out FILE]

:: 已有：cards / preview / catalog / validate / ui ...
```

- `replay` 的实现步骤：`Engine::Load` → 由 `stageId/party` 调 `BuildBattlePreviewMessage`（复用已校验的关卡/编队/角色）→ `BattleRuntimeFromPreview` → 逐回合 `ApplyRoundPacket` → 输出 `{ ok, state, errors, skipped, ignoredFields, events? }`（`events` 仅在 `--with-events` 时输出，避免过大）。
- 退出码：0 成功；3 回放被拒绝（含 errors）；4 无法加载应用根/IO 错误。

## 8.1 宿主 / 界面接入（已实现，Round 4）

- **宿主管道命令** `{"command":"replay_file","replay":{ ...BattleReplay... }}`：
  - 宿主（`re1999_win.exe`）在收到页面 `battle_preview_request` 时保存预览 JSON 与 `BattleRuntimeFromPreview(preview)`；该转换只纳入在场单位（忽略 `reserve=true` 的我方后备与 `frontlinePreview=false` 的敌方）。`replay_file` 用该预览 + 全局合牌表调用 `ReplayBattleFile(preview, replay, rules, &finalRuntime)`（总是从头回放；`stageId/party` 必须与当前预览一致，否则 `INVALID_FIELD`）。完整后备名单只由 `local::World` 消费。
  - 成功：更新宿主 `BattleRuntime`，向页面 `PostWebMessageAsJson` 发送 `battle_state` 消息，并向管道返回 `{ok:true, state, events, skipped, ignoredFields, posted}`。
  - 失败：宿主运行态不变，仍向页面发送 `battle_state{ok:false, state:{}, errors:[...]}`（页面只提示不改变界面状态），管道返回 `{ok:false, error:"replay rejected", errors:[...]}`。
- **页面消息** `battle_state`（protocol 1）：
  ```json
  { "protocol": 1, "type": "battle_state", "ok": true,
    "state": { /* BattleState §4 */ }, "events": [ /* §4 events */ ],
    "skipped": [ { "code": "...", "path": "...", "message": "..." } ],
    "ignoredFields": [ "$.power" ] }
  ```
  `ok:false` 时带 `errors[]`，`state` 为空对象。
- **界面行为**（`app/web/js/app.js` 的 `onBattleState` / `applyBattleStateHud` / `applyBattleStateChrome`）：
  - 收到 `ok:true`：进入“权威回放模式”——`state.battleState=state`；头顶 HUD 的 HP 条宽度/数字/`dead` 置灰、护盾文本（`hp +N盾`，来自 `shieldValue`）按 `BattleState.entities`（按 `entityId` 匹配）更新；左上回合号显示 `state.round`；槽位清空；底部手牌改用 `BattleState.hand` 渲染（`CardInfo.skillId → 角色技能接口` 取名称/品阶/分组/动作提示；每张牌 `data-card-id="auth-<index>"` 对应 `hand[]` 的 0 起下标；重复技能也各自成卡）。**Round 5 起**：权威手牌可选入槽、可撤回，提交后生成 `opers[]` 意图并锁定等待 RoundPacket（详见 §8.2）；槽下状态条显示“权威回放 · 回合 n”或“战斗结束 · 胜利/失败/中止/回合耗尽·失败/结果待权威给出”。
  - **Round 57 目标选择**：权威模式下选牌时按 `cardRules.hand[].targetCandidates`（升级后按 `upgrades[].targetCandidates`）自动选择合法目标；无候选（TargetLimit.None）时省略 toId。HUD 可点击任意活动 actor，若已有出牌动作则仅允许该牌候选内的目标；每个 PlayCard 动作独立保存 `targetEntityId`，提交时逐 op 写 `toId`。旧的全局 target 仅用于下一张尚未选牌的预选。
  - `state.isFinish=true`：显示结算浮层 `#battle-result`（标题=结果映射，`ROUND n / maxRound`，展示统计“我方未死亡 x/y · 敌方未死亡 x/y · 手牌 n 张”）。**Round 54**：若 BattleState `endDungeon` 非 null，`#result-settlement` 显示 EndDungeonPush 投影（chapter/episode、star、firstPass、playerExp、totalRound、记录更新、协助/extraStr、first/normal/advenced/addition/timeFirst 与 dropBonus 分组奖励，每项 `materilType:materilId ×quantity`），并在 note 注明未从关卡静态表推导奖励；`endDungeon` 为 null 时保留通用初版提示。按钮：`返回编队` / `关卡选择 →`；点击分别调用 `enterFormationScreen()/enterStageScreen()`。
  - 收到**新** `battle_preview`（重新 `start-battle`）或离开战斗（`enterStageScreen/enterFormationScreen`）时清空 `battleState` 并隐藏结算浮层，回到“选牌→槽位→提交（等待权威逻辑）”界面演示。
  - 页面快照字段（供 `ui state`/`ui replay` 断言）：`battleStateLoaded / battleStateRound / battleStatePhase / battleStateIsFinish / battleStateFightResult / battleStateHandCount`，Round 54 新增 `battleHasEndDungeon / battleSettlementEpisodeId / battleSettlementStar / battleSettlementBonusCount`；`battlePhase` 在有权威状态时取 `BattleState.phase`（`operate`/`finished`），否则为预览的 `awaiting-battle-logic`。`lastAction` 成功为 `battle_state:<round>:<phase>`，失败为 `battle_state:error`。
  - 权威回放模式下通过控制通道调用 `ui card / uncard / submit` 会被 JS 拒绝（`error: authoritative battle state active; ... demo is disabled`）；再次 `ui start-battle` 会等待新的预览消息（`battlePhase` 回到 `awaiting-battle-logic`）。
- **CLI**：`re1999_cli ui replay <replayFile>` —— 读文件 → 管道 `replay_file` → 成功后再 `WaitForUiState` 等待页面 `lastAction` 以 `battle_state:` 开头且 `battleStateRound/Phase` 与响应 `state` 一致，打印页面快照；失败（响应 `ok:false`）打印宿主错误 JSON 并退出 3。前置：应用已经 `ui start-battle` 处于战斗页（宿主才有活动预览）。
- 验证截图（`%TEMP%`）：`re1999-replay-round1.png`（未结束：回合 2/20、enemy-2 HP 6654/57.1%、底部仅 2 张权威手牌、提交禁用）、`re1999-replay-finished.png` / `re1999-replay-finished-final.png`（结算浮层“胜利 / ROUND 2 / 20 / 我方未死亡 1/1 · 敌方未死亡 2/3 · 手牌 2 张”）。

## 8.2 逐回合注入与 opers 意图（已实现，Round 5；Round 6/7/8/9/10 扩展）

- **宿主管道** `{"command":"replay_round","packet":{ ...RoundPacket... }}`：对宿主当前持有的持久 `BattleRuntime` 调用 `ApplyRoundPacket`（逐回合追加，不再整局重放）。
  - 成功：提交运行态并推送 `battle_state`（同 §8.1），管道响应 `{ok:true,state,events,skipped,ignoredFields,posted}`。
  - 失败（如 `curRound` 不匹配、未知效果）：运行态不变，推送 `battle_state{ok:false,…errors}`，响应 `ok:false`；若尚未有活动预览 → `ok:false, error:"no active battle preview; run ui start-battle first"`。
  - `replay_file`（整局从头回放）与 `replay_round`（在当前运行态追加一回合）并存；重新 `ui start-battle` 会把运行态重置为预览初始态。
- **CLI**：`re1999_cli ui replay-round <roundPacketFile>` —— 读 RoundPacket JSON → 管道 `replay_round` → 失败退出 3；成功等待页面 `lastAction` 以 `battle_state:` 开头且 `battleStateRound/Phase` 与宿主响应一致，打印页面快照退出 0。
- **权威回放模式下的界面意图生成**（`BattleState.hand` → `opers`）：
  - `BattleState.hand` 作为可选手牌（`auth-<index>`，`index` 为 `hand[]` 的 0 起下标，仅作稳定卡 ID）；点击入出牌槽（沿用 `playerMax=3` 的槽位，仍不播动作），点击已选槽位可撤回；同一张牌不可重复入槽。
  - **客户端卡片规则（Round 7；Round 16 动态位置；Round 19 万能牌目标；Round 20 升级链）**：宿主在成功的 `battle_state` 消息中附带 `cardRules`（`BattleCardRulesToJson(EvaluateBattleCardRules(BattleRuntime, globalRules))`）：`actPoint/moveNum/extraMoveAct/allPlayCardsCantUse/isCardOpEnd` 与 `hand[]` 每张牌的 `index(1起)/playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/canCombineWithNext/universalTargets`。`universalTargets` 仅对万能牌非空，列出可升级目标的原始 1 起手牌下标；每张牌另含 `skillLevel/nextSkillId/universalEligible` 以及 `upgrades[]`（从当前技能的下一级起，逐级给出 `skillId/skillLevel/nextSkillId/playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/universalEligible`），供前端在本地万能牌升级后继续投影该牌规则。界面不直接信任初始 `canPlay` 的位置结果，而由 `ruleCanPlayNow(card)` 基于当前本地手牌计算：`edge = (index==0 || index==handSize-1)`，`canPlay = canPlayAtEdge && (!requiresEdge || edge)`（`canPlayAtEdge` 来自 `CanPlayCard(card,0,2)`，`requiresEdge` 来自 Blockade 附魔）。因此 Blockade 牌重排/出牌后位置变化时，禁用状态会即时刷新。界面仍按原版 `FightViewHandCardItem` 门控：当 `actPoint <= 已选 PlayCard 费用和` 时禁用剩余手牌；从槽位撤回后重新计算并恢复可选。提示条显示 `AP n · 已选费用 m`。管道 `{"command":"card_rules"}` / CLI `re1999_cli ui card-rules` 读取同一规则投影（无活动预览时退出 3）。
  - **MoveCard 界面重排（Round 8；Round 9 支持与 PlayCard 混排）**：权威模式下悬停任意仍在手牌的牌显示 ◀/▶ 按钮；仅当未提交、`canMove=true`、未到当前手牌边界、当前手牌仍有可出牌、`actPoint > 已选 PlayCard 费用和`、当前/加入本次移动后总费用不超过 AP 时可用（`moveBlockReason`）。每次一步移动在本地动作日志记录 `{kind:"move",cardId,direction}`；`cardId` 仅本地用于计费。付费移动按 `extraMoveAct` 计入“已选费用”（前 `extraMoveAct` 次免费，`-1` 无限）；AP 用尽时剩余手牌/移动按钮禁用，但仍可提交已有意图。提示条显示 `AP n · 已选费用 m（移动 x）` 与 `MoveCard` 计数；允许只提交 MoveCard（无 PlayCard）。
    - **动作日志与混排（Round 9）**：`battleUi.actions` 按用户操作的时间顺序记录 `{kind:"move",cardId,direction}` 与 `{kind:"play",cardId}`。`rebuildAuthUiFromActions()` 从原始 `BattleState.hand` 重放动作：MoveCard 重排当前手牌，PlayCard 移除当前下标并记下该步的 1 起下标；产出当前 `handOrder`、出牌槽、每步线字段 `localOpers`（Move+Play 时间顺序）与 `moveOps`。因此可在出牌之后再移动、再出牌，所有 `param1/param2` 都按当时当前手牌重算。
    - **撤回与重放**：点击任意已填出牌槽会删除对应 Play 动作并重放剩余动作（撤回中间出牌会重算后续 Move/Play 的下标）；不再有效的旧动作会被压缩丢弃。原版 `FightCardModel:tryGettingHandCardsByOps` 正是按 ops 顺序重放该语义。
    - **任意落点拖拽（Round 10；Round 19 万能牌）**：每张在手牌 `.hand-card-wrap` 在权威模式可 `draggable`；`dragstart` 记录源卡，`dragover` 经 `moveToBlockReason` 门控并给目标加 `.drop-target` 描边，`drop` 追加 `{kind:"move",cardId,targetCardId}`。重放时 `to = 当前手牌中 targetCardId 的位置`（即把源卡移动到目标当前槽位），线字段为 `{operType:1,param1:from,param2:to}`；例如 `[A,B,C]` 把 A 拖到 C 得到 `[B,C,A]`、`MoveCard(1->3)`。相邻 ◀/▶ 保留；拖拽与按钮共用 `commonMoveBlockReason`（未提交/可移动/当前有可出牌/边界或目标有效/AP 与移动费用）。撤回较早 Play 后，拖拽动作按目标卡当前位置重算，目标卡已不在手牌时丢弃。**Round 19 万能牌**：万能牌按钮保留 `draggable` 且不设 `disabled`（点击由 `authCardBlockReason`/`selectBattleCard` 拒绝：“万能牌不能作为普通牌出牌”），仅允许拖到 `universalTargets` 包含的目标原始下标；拖拽源为万能牌时动作日志记录 `{kind:"move-universal",cardId,targetCardId}`，净手牌为移除该万能牌，线字段 `{operType:3,param1:from,param2:target}`。Round 20 起，前端按目标牌**当前** `skillLevel/universalEligible/upgrades` 动态判断下一次万能牌是否可升级，并在动作重放中把目标牌名/描述/品阶/动画提示与规则更新为升级链的下一项；因此可在同一回合连续升级（U1→U2）并继续 `PlayCard`/`MoveCard`，不再在一次 MoveUniversal 后锁定。相邻 ◀/▶ 对万能牌始终禁用。
    - **CLI**：`re1999_cli ui move-card <cardId> <-1|1>`（control `move_card{cardId,dir}`）与界面按钮共用 `moveBattleCard`；成功等待 `lastAction=card:move:<cardId>:<dir>`。**Round 19** 新增 `re1999_cli ui move-universal <universalCardId> <targetCardId>`（control `move_universal{cardId,targetCardId}`），与拖拽共用 `moveBattleCardTo`；成功等待 `lastAction=card:move-universal:<cardId>:<targetCardId>`。`app_state` 包含 `battleHandOrder[]`（应用当前本地 Move/Play/MoveUniversal 后的在手牌 ID 顺序）、`battleMoveOps[]`（只记 MoveCard 线字段）、`battleEffectiveCost`（已选 PlayCard + 付费移动费用）；`battleHand[]` 按当前 `handOrder` 返回在手未出卡。
  - **目标**：默认取第一个未死亡敌方实体；点击敌方 HUD（`.actor-hud.enemy`，`.targeted` 高亮）可改选 `toId`。
  - **提交**：按 `localOpers` 的动作时间顺序生成线字段 `opers`（MoveCard 原样输出 `param1/param2`；MoveUniversal 输出 `operType:3,param1,param2`，不带 `toId/moveToIndex`；PlayCard 写 `param1` + 当前 `toId`，仅 `insertOp` 会发送的字段）：例如先出牌、再移动、再出牌得到 `[Play(1), Move(1->2), Play(1)]` 这类混排；两张牌连续出牌仍为 `(1,1)`，不是旧版 `(1,2)`。写入页面状态 `battleOpers`，`battleSubmitted=true`，`lastAction="submit:<n>:opers-ready"`，横幅“等待权威回合包 / OPERS SUBMITTED · AWAITING ROUNDPACKET”，状态条“已提交 n 条 opers · 等待权威回包”。**不计算/不应用任何结果**。
  - 提交后锁定：选牌/取回均抛 `error:opers already submitted; waiting for authoritative round packet`（槽位与 `battleOpers` 不变）；收到下一个 `battle_state` 后清空 `battleOpers`、解除锁定并按新 `BattleState.hand` 重建手牌，目标重新取第一个未死亡敌方。
  - `app_state` 新增：`battleOpers`（数组）、`battleTargetEntityId`（string/null）。
  - **`opers` 上报宿主（Round 6）**：提交时页面还发送 web→host 消息 `{protocol:1, type:"battle_round_request", stageId, round, opers}`；宿主规范化并缓存为 `{format:"re1999-battle-round-request", schemaVersion:"1.0", stageId, party:[角色ID…取自当前预览], round, opers, devicesOpers:[]}`（仅保留 `operType/param1/toId/param2/param3/cardParam1` 线字段）。管道命令 `{"command":"round_request"}` / CLI `re1999_cli ui round-request` 读取缓存：`{ok, hasRequest, request}`（无缓存时 CLI 退出 3）。新 `battle_preview` 或成功应用权威回合包（`replay_file`/`replay_round`）后缓存清空。**该缓存目前不发送给任何真实权威服务**，仅作为 RoundRequest 意图的可读出口；权威侧可按 §2 语义消费并以 `RoundPacket` 回复（测试中即 `ui replay-round`）。
  - **宿主规则校验（Round 7；Round 19 万能牌）**：`battle_round_request` 在缓存前调用 `ValidateCardOpers(BattleRuntime, globalRules, opers)`；该项按原版顺序模拟 `MoveCard` 重排、`PlayCard` 移除、`MoveUniversal` 移动/升级/后续合牌，检查当前下标、`canPlayCard/canMoveCard/canCombineWithUniversal`、`playCost/moveCost`（MoveUniversal 费用 0）、免费移动次数与 AP 预算。支持 `MoveCard(1)`/`PlayCard(2)`/`MoveUniversal(3)`；其他操作与未建模载荷 fail-closed。相关卡片校验错误码：`CARD_NOT_UNIVERSAL`（3 的 param1 不是万能牌）、`UNIVERSAL_COMBINE_NOT_ALLOWED`（目标等级/类型/附魔/大技能等不满足原版规则）、`HAND_INDEX_OUT_OF_RANGE`、`UNSUPPORTED_OPER_PAYLOAD`、`ROUND_ALREADY_ENDED`、`ACT_POINT_EXHAUSTED`。失败发送 `host_error{code:"ROUND_REQUEST_CARD_RULE_VIOLATION", message:"…(CODE @ $.opers[i]…)"}` 且不缓存/不清除既有 RoundRequest；`round` 与当前 `BattleRuntime.round` 不一致 → `ROUND_REQUEST_ROUND_MISMATCH`。页面收到这两类错误时撤销提交锁、恢复可编辑（保留入槽选择）。
  - 验证（合成夹具）：`ui start-battle` → `ui replay-round round1`（round 2/operate，hand=2，`cardRules.actPoint=3`）→ `ui card auth-0`、`ui card auth-1` → 点击 enemy-2 HUD → `ui submit` → `battleOpers=[{operType:2,param1:1,toId:"enemy-2"},{operType:2,param1:1,toId:"enemy-2"}]`、`battleSubmitted=true`、`lastAction=submit:2:opers-ready`；`ui round-request` → `hasRequest:true`、`request.format="re1999-battle-round-request"`、`round:2`、`party:["character.37"]`、`opers` 同上；向宿主直接发送旧的 `(1,2)` opers → `ROUND_REQUEST_CARD_RULE_VIOLATION`/`HAND_INDEX_OUT_OF_RANGE` 且 `ui round-request` 无缓存；提交后点击槽位/手牌被拒且状态不变；`ui replay-round round2` → `round=2, phase=finished, fightResult=1, battleOpers=[], battleSubmitted=false`、HUD enemy-2 `0 dead`、`#battle-result` “胜利”、`ui round-request` → `hasRequest:false`（缓存已清空）；新预览后直接 `ui replay-round round2` → 退出 3、`ROUND_OUT_OF_ORDER`、运行态/界面保持未开始（`battleStateLoaded=false`）；随后 round1/round2 依次成功。另用合成 `actPoint=1` 包验证 `ui card-rules`（AP=1、两张均 `playCost=1/canPlay=true`）、选第一张后第二张 `disabled`（“行动点不足”）、点击无效、撤回后恢复。
  - **MoveCard / 混排 / 拖拽 / Blockade / 万能牌验证（Round 8/9/10/16/18，合成牌包）**：round1 变体 `teamACards1=[30660121,30660111,30660112]`、`actPoint=3`、`extraMoveAct=0` → 界面悬停首牌（`auth-0`）显示 ◀/▶，左边界禁用/右可用；点击 ▶ 后 `battleHand=["auth-1","auth-0","auth-2"]`、`battleMoveOps=[{operType:1,param1:1,param2:2}]`，提示条显示 `AP 3 · 已选费用 1（移动 1）`；选 `auth-1`、`auth-0` 后剩余 `auth-2` 因费用 3/AP3 被禁用；提交得到 `opers=[{operType:1,param1:1,param2:2},{operType:2,param1:1,toId:"enemy-1"},{operType:2,param1:1,toId:"enemy-1"}]` 且宿主缓存；另以 CLI `ui move-card auth-0 1` 重复同一重排，验证仅 `MoveCard` 的 RoundRequest（`submit:1:opers-ready`）可被宿主接受。**Round 9 混排/撤回**：`auth-0` 出牌后，把剩余手牌中的 `auth-1` 右移（`battleMoveOps` 记录的 Move 仍是 1->2），再选 `auth-2`；点击第 1 槽撤回 `auth-0` 后重放，`battleMoveOps` 重算为 2->3、`battleHand=["auth-0","auth-1"]`、槽位 `["auth-2",null,null]`；再选 `auth-0` 并提交，生成为 `[MoveCard(2->3), PlayCard(2), PlayCard(1)]` 且宿主缓存接受。**Round 10 拖拽**：通过 CDP 派发真实 `DragEvent`：`dragstart(auth-0)` → `dragover(auth-2)` 被接受并加 `.drop-target`（截图 `08a-drag-target.png`），`drop` 后 `battleHand=["auth-1","auth-2","auth-0"]`、`battleMoveOps=[{operType:1,param1:1,param2:3}]`；仅提交该 MoveCard 得到 `submit:1:opers-ready` 且宿主缓存接受。**Round 16 Blockade**：三牌包 `[30660121, 30660111(Blockade 10005), 30660112]` 中 `cardRules.hand[1]` 返回 `requiresEdge=true,canPlayAtEdge=true,canPlay=false`；界面中 `auth-1` 初始 disabled，`ui move-card auth-1 -1` 后手牌 `["auth-1","auth-0","auth-2"]` 且 `auth-1` 按钮即时 enabled（截图 `09-blockade-edge.png`）。**Round 18 万能牌**：合成包 `teamACards1=[30660111,30000001]` + 58(30000002) 后 `battleStateHandCount=3`；`cardRules.hand[1/2]` 的 `moveCost=0`、`canCombineWithNext=false`、`universalTargets=[1]`；DOM `auth-1/auth-2` 标为 `rule-blocked + drag-only` 且 title 含“万能牌”（不设 disabled 以保留拖拽），`auth-0` 仍可用；CLI `ui card auth-1` 被拒（截图 `10-universal-cards.png`）。**Round 19 万能牌拖拽**：CDP 真实 DragEvent `dragstart(auth-1)` → `dragover(auth-0)` 被接受并高亮 `.drop-target`（截图 `11-universal-combine-target.png`）；`drop` 后本地手牌 `["auth-0","auth-2"]`、`lastAction=card:move-universal:auth-1:auth-0`；提交生成 `battleOpers=[{operType:3,param1:2,param2:1}]`、`lastAction=submit:1:opers-ready`，宿主缓存 `hasRequest:true` 且 opers 一致（截图 `12-universal-move-opers.png`）；另以新预览执行 CLI `ui move-universal auth-1 auth-0` 验证命令与 `battleHand` 压缩成功。**Round 20 升级链**：CLI `ui move-universal auth-1 auth-0` 后目标卡片 title 变为技能 30660112；再 `ui move-universal auth-2 auth-0` 升级到 30660113 且手牌只剩 `auth-0`；随后 `ui card auth-0` 成功入槽，提交 `battleOpers=[{operType:3,param1:2,param2:1},{operType:3,param1:2,param2:1},{operType:2,param1:1,toId:"enemy-1"}]`，宿主缓存接受（截图 `13-universal-chain-opers.png`）。以上全流程已固化为 `app/tools/ui_regression.py`（**79 项断言**，CLI + CDP：点击 HUD/移动按钮、DragEvent、读取 Spine rigs、截图；输出 **16 张截图**：`01-preview.png`、`01b-ap1-card-blocked.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`、`06a-move-buttons.png`、`06-move-opers.png`、`07-interleaved-opers.png`、`08a-drag-target.png`、`08-drag-opers.png`、`09-blockade-edge.png`、`10-universal-cards.png`、`11-universal-combine-target.png`、`12-universal-move-opers.png`、`13-universal-chain-opers.png`）。

## 9. 完整示例（**合成协议夹具，数值仅示意，不是原版游戏结果**）

`replay` 文件（`stage.10805`，队伍 `character.37`）：

```json
{
  "format": "re1999-battle-replay",
  "schemaVersion": "1.0",
  "stageId": "stage.10805",
  "party": ["character.37"],
  "rounds": [
    {
      "curRound": 1,
      "fightVersion": 4,
      "actPoint": 3,
      "moveNum": 0,
      "extraMoveAct": 0,
      "isFinish": false,
      "fightStep": [
        {
          "actType": 1, "fromId": "ally-1", "toId": "enemy-2", "actId": 30660111,
          "actEffect": [
            { "targetId": "enemy-2", "effectType": 2, "effectNum": 0,
              "hurtInfo": { "damage": 5000, "reduceHp": -5000, "toughnessValue": 0, "toughnessPoint": 0, "broken": 0 } }
          ]
        },
        {
          "actType": 3, "fromId": "enemy-1", "toId": "ally-1", "actId": 0,
          "actEffect": [
            { "targetId": "ally-1", "effectType": 2, "effectNum": 0,
              "hurtInfo": { "damage": 1200, "reduceHp": -1200 } }
          ]
        },
        {
          "actType": 3, "fromId": "ally-1", "toId": "enemy-2", "actId": 0,
          "actEffect": [ { "targetId": "enemy-2", "effectType": 9, "effectNum": 0 } ]
        },
        {
          "actType": 3, "actEffect": [ { "effectType": 59 } ]
        }
      ],
      "nextRoundBeginStep": [],
      "exPointInfo": [],
      "aiUseCards": [ { "uid": "enemy-1", "skillId": 222000311, "cardType": 0 } ],
      "beforeCards1": [],
      "teamACards1": [
        { "uid": "ally-1", "skillId": 30660111, "cardType": 0 },
        { "uid": "ally-1", "skillId": 30660111, "cardType": 0 },
        { "uid": "ally-1", "skillId": 30660121, "cardType": 0 }
      ]
    }
  ]
}
```

应用后（`round=2`, `phase="operate"`, `isFinish=false`）的关键状态：

```json
{
  "round": 2, "phase": "operate", "fightVersion": 4, "isFinish": false, "fightResult": null,
  "entities": [
    { "entityId": "ally-1", "currentHp": 3180, "maxHp": 4380, "dead": false, "shieldValue": 0 },
    { "entityId": "enemy-1", "currentHp": 11654, "maxHp": 11654, "dead": false, "shieldValue": 0 },
    { "entityId": "enemy-2", "currentHp": 6654, "maxHp": 11654, "dead": true, "shieldValue": 0 },
    { "entityId": "enemy-3", "currentHp": 11654, "maxHp": 11654, "dead": false, "shieldValue": 0 }
  ],
  "hand": [
    { "uid": "ally-1", "skillId": 30660112, "cardType": 0 },
    { "uid": "ally-1", "skillId": 30660121, "cardType": 0 }
  ],
  "operate": { "actPoint": 3, "moveNum": 0, "extraMoveAct": 0 }
}
```

- 手牌：示例为 `fightVersion=4`，由 `fightStep` 末尾的显式 `59 DEALCARD1` 分发 `beforeCards1/teamACards1`；3 张经 `CombineAdjacentCards` 后前两张 `30660111` 合并为 `30660112`（右合并结果），得到 2 张。`version>=4` 不会因顶层字段存在而自动分发。
- 示例故意没有 `endFight`：本回合 `isFinish=false`，回放文件若此时给出 `endFight` 会被整份拒绝（`RESULT_WITHOUT_FINISH`）；要测试结局，需再追加一个 `curRound=2, isFinish=true, fightResult=1` 的回合包（或在回合包里给 `fightResult`）。
- 数值（5000/1200 等）为合成夹具，用来展示字段与落账；真实回放必须来自权威回包。

## 10. 与原版协议/源码的对应与差异

| 本接口 | 原版来源 | 备注 |
|---|---|---|
| `RoundRequest.opers[]` | `BeginRoundRequest.opers[]`（`FightRpc.insertOp`） | 字段子集一致；不含 `devicesOpers` 详细语义 |
| `opers[].operType=3`（MoveUniversal） | `FightOperationItemData:moveUniversalCard` L33-42；`FightRpc:insertOp` L160-187；`FightCardModel:tryGettingHandCardsByOps` L374-415；`FightCardDataHelper.canCombineWithUniversal` L234-284 | 线字段仅 `operType,param1,param2`；`param1` 万能牌、`param2` 目标牌当前下标；目标升级一级后继续普通相邻合牌；费用 0 |
| `RoundPacket.fightStep[]` | `FightRoundData.fightStep`（proto 可能为 `fightStepBytes` 压缩，客户端解码为 `fightStep`） | 本接口直接给解压后的 JSON 数组 |
| `RoundPacket.nextRoundBeginStep[]` / `exPointInfo[]` | 同名字段 | `exPointInfo` 取 `uid/currentHp` 与可选 `exPoint`；`powerInfos` 仍未使用 |
| `actPoint/moveNum/isFinish` | 同名字段 | `extraMoveAct` 由原版 `cardInfoPush` 并入规范化 |
| `fightVersion` | `FightModel._version = fightData.version or 0` | 默认 4（现代版本分支） |
| `FightStep.actType/fromId/toId/actId/actEffect[]` | `FightStepData` | 直接沿用 |
| `ActEffect.effectType/targetId/effectNum/hurtInfo/entity.id/cardInfo/teamType/effectNum1` | `FightActEffectData`（`teamType`、`effectNum1` 来自同对象） | `cardInfo` 规范化为 CardInfo 字段 |
| `HurtInfo.damage/reduceHp/toughnessValue/toughnessPoint/broken/absorbHurtParam` | `FightHurtInfoData`；`processHurtInfo` L48-127 | `reduceShieldBuffMap` 与 `reduceTeamShareShieldBuffMap` 均已实现：前者直接扣盾不夹值；后者修改 Buff `actInfo` 1125 的 `param[1]` 并累加 `reduceTeamShareShield` |
| `CardInfo.uid/skillId/cardType/energy/enchants/enchantId/extraInfos/key/unnamedLocked` | `FightCardInfoData` / `FightCardEnchantData` / `FightCardExtraInfoData` / `cardDataes` | `unnamedLocked` 是规范化字段（原为 `cardDataes[Unnamed].jsonValue.lock`） |
| 效果 2/3/4/9/25/38/40/41/56/58/75/77/96/108/130/131/149/196/197/235/236/267/268/274/276/282/320/377 等行为 | `FightCalculateDataMgr.playEffectN` / `processHurtInfo` | 见 §3.5 行号；58/96 使用万能牌 ID，108 写 `attrMO.hp`，56 复用 `delBuff`，130/131/267/268/282 仅 `processHurtInfo`，196/197 别名 133/149，274/276 同 154，320 追加不合牌，235/236 直接改 currentHp/guard |
| 效果 170 / 270 | `FightCalculateDataMgr:playEffect170` L1297-1309 / `playEffect270` L1812-1821 | 170 同 156 的 teamType + 手牌覆盖；270 不检查 teamType，按 reserveStr 下标逆序删除；二者均不自动合牌 |
| 效果 233 / 258 / 234 / 306 / 326 | `FightCalculateDataMgr:playEffect233` L1593-1595 / `playEffect258` L1742-1754 / `playEffect234` L1597-1611 / `playEffect306` L1964-1978 / `playEffect326` L2074-2088 | 233 同 59 的 `distribute`；258 仅 MySide，按 `effectNum` 删除单张且不合牌；234/306/326 均调用 `updateBuff`，同 7 |
| 效果 157 / 360 / 369 / 370 | `FightCalculateDataMgr:playEffect157` L1227-1241 / `playEffect360` L2444-2446 / `playEffect369` L2511-2522 / `playEffect370` L2524-2534 | 157 同 258 但按版本检查 teamType、不合牌；360 直接调用 154 整手替换；369 设置两项韧性并清 broken；370 累加两项韧性 |
| 效果 97 / 141 / 174 | `FightCalculateDataMgr:playEffect97` L700-708 / `playEffect141` L1087-1103 / `playEffect174` L1342-1350 | 97 设 `career=effectNum`；141 按 `reserveStr` 标 `tempCard=true`；174 把 `effectNum` 加入 `canUpgradeIds`；三者均为状态字段赋值 |
| 效果 214 / 291 / 356 / 368 | `FightCalculateDataMgr:playEffect214` L1570-1581 / `playEffect291` L1925-1927 / `playEffect356` L2455-2457 / `playEffect368` L2495-2509 | 214 加 `storedExPoint` 并可选 `updateBuff`；291 设 `simplePolarizationLevel`；356 加 `maxRoundOffset`；368 逗号整数列表整表替换 `weakCareers` |
| 效果 91 / 113 | `FightCalculateDataMgr:playEffect91` L648-664 / `playEffect113` L843-855；`FightEntityMO:changeExpointMaxAdd` L505-513 / `changeServerUniqueCost` L529-535 | 两者仅 `exPointType==Common(0)` 生效，分别累加 `expointMaxAdd`/`exSkillPointChange`；非 Common 跳过 |
| 效果 127 / 128 / 295 | `FightCalculateDataMgr:playEffect127` L933-946 / `playEffect128` L948-963 / `playEffect295` L1950-1962；`FightEntityMO:changePowerMax` L777-781 / `refreshPowerInfo` L757-761 | 127/128 按 `configEffect` 找 `powerInfos[powerId]` 改 max/num，不存在 no-op；295 用 `powerInfo{powerId,num,max}` 整项替换 |
| 效果 338 / 349 / 354 / 363 | `FightCalculateDataMgr:playEffect338` L2118-2138 / `playEffect349` L2140-2154 / `playEffect354` L2421-2435 / `playEffect363` L2462-2477 | 338 按 `index#delta|...` 改手牌 energy；349 同 7 updateBuff；354 加 indicator 166；363 按数字 targetId 加 indicatorDict |
| 效果 117 / 350 | `FightCalculateDataMgr:playEffect117` L866-889 / `playEffect350` L2156-2214；`FightWorkIndicatorChange.ConfigEffect` 60016/60017 | 117 增/清 indicatorDict；350 在目标 Buff 的 actInfo 中按 actId（1131 加 strParam 首段）更新或追加 `buffActInfo` |
| 效果 375 / 378 / 381 / 389 | `FightCalculateDataMgr:playEffect375` L2628-2646 / `playEffect378` L2613-2623 / `playEffect381` L2651-2656 / `playEffect389` L2731-2739；`FightEntityMO:setStatus` L1429-1431 | 375 重置韧性；378 按位置插入手牌；381 设 counter；389 设实体 status 并同步 dead |
| 效果 247 / 248 / 310 / 330 | `FightCalculateDataMgr:playEffect247` L1667-1672 / `playEffect248` L1674-1679 / `playEffect310` L1999-2003 / `playEffect330` L2090-2105 | 247/248 按 cardInfoList 长度 ±deckNum；310 设 deckNum；330 按 id#offset 累加 fightParams |
| 效果 78 / 191 | `FightCalculateDataMgr:playEffect78` L566-579 / `playEffect191` L1386-1399 | 两者均追加 `uid="0"`、`skillId=effectNum` 的默认牌，不自动合牌（同 58 的构造，但不限制万能牌 ID） |
| 效果 188 / 189 / 190 | `FightCalculateDataMgr:playEffect188` L1368-1373 / `playEffect189` L1374-1379 / `playEffect190` L1380-1385；`FightEnum.ExIndexForRouge` L1070-1075 | 分别累加 exTeamStr 索引 3/2/1（MagicLimit/Magic/Coin），对应 BattleState `rougeExData.magicLimit/magic/coin` |
| 效果 272 / 283 | `FightCalculateDataMgr:playEffect272` L1833-1848 / `playEffect283` L1909-1911；`FightDataUtil.coverData` L31-86 | 272 累加 `indicatorDict[165]`（PaTaScore）；283 以 incoming 对象覆盖 `playerFinisherInfo`（null 清除） |
| 效果 206 / 207 / 208 | `FightCalculateDataMgr:playEffect206` L1496-1512 / `playEffect207` L1513-1536 / `playEffect208` L1537-1560；`FightEntityMO:init` L50-63 | 206 按 reserveStr 设置实体 position；207/208 先设可选 target 的 position，再按同一列表设置；未知实体跳过 |
| 效果 134 / 135 / 136 | `FightCalculateDataMgr:playEffect134` L1026-1040 / `playEffect135` L1042-1056 / `playEffect136` L1058-1073；`FightEntitySummonedInfo` L21-79 | 134 按 uid 写入 summoned（四字段）；135 删除 uid；136 对已有 uid 加 level；缺失跳过；不计算配置 stanceId/stanceIndex |
| 效果 167 / 275 / 323 | `FightCalculateDataMgr:playEffect167` L1275-1290 / `playEffect275` L1860-1864 / `playEffect323` L2059-2068；`FightASFDDataMgr:changeEnergy` L45-59；`FightTaskData.lua` L7-15 | 167 同 7 updateBuff；275 按 side 1/2 累加队伍能量（其他 side 忽略）；323 按 taskId 覆盖 taskId/status/values |
| 效果 384 / 385 / 386 / 387 / 390 / 391 | `FightCalculateDataMgr:playEffect384` L2712-2714 / `playEffect385` L2716-2718 / `playEffect386` L2720-2722 / `playEffect387` L2724-2726 / `playEffect390` L2760-2762 / `playEffect391` L2764-2766；`updateQteInfo` L2691-2710；`updateClueInfo` L2741-2758 | 四个 QTE 效果共用 `FightQTEDataMgr:updateQteInfo` + `FightQTEInfoData:updateByInfo`，按 status 维护第二段标记；线索按 team/position/uid 增删（`FightClueAreaInfoData` L53-79、`FightCluePositionData` L36-60） |
| 效果 251 / 256 | `FightCalculateDataMgr:playEffect251` L1681-1697 / `playEffect256` L1714-1740；`FightProgressInfoData` L7-17；`FightParamData` L10/22 | 251 对 progressDict 或 progress 累加；256 用 `{id,max,value=0,showId,skillId}` 覆盖条目，或改 progressMax 并设 `fightParams[1/2]`（ProgressSkill/ProgressId） |
| 效果 273 / 277 / 361 / 376 | `FightCalculateDataMgr:playEffect273` L1849-1851 / `playEffect277` L1873-1877 / `playEffect361` L2448-2453 / `playEffect376` L2574-2597；`FightPlayCardDataMgr` L13-15；`FightCardDataHelper.newPlayCardList` L913-921；`FightASFDDataMgr` L77-93；`FightRouge2MusicInfo` L24-40；`FightRouge2MusicDataMgr` L26-42 | 273 保存带 index 的敌方 174 卡；277 仅对已有 emitter 能量按 side 累加；361 更新队伍/全局音乐信息；376 左/右轮换手牌子区间 |
| 效果 265 / 325 / 345 | `FightCalculateDataMgr:playEffect265` L1785-1788 / `playEffect325` L2070-2072 / `playEffect345` L2399-2419；`FightPaTaDataMgr:switchBossSkill` L35-58；`FightAssistBossSkillInfoMo` L7-12 | 265 按 powerLow 排序保存 Boss 技能并同步 currCd，只更新 currCd/cdCfg/formId/skills；325 移除 targetId 对应实体；345 仅对已存在生存 hero2Health 模型累加；337/换波在 assistBossInfo 存在时重置 preUsePower/preCostCd/useCardCount |
| 效果 372 / 374 / 382 | `FightCalculateDataMgr:playEffect372` L2489-2493 / `playEffect374` L2561-2572 / `playEffect382` L2658-2669；`FightTeamDataMgr:setDeviceArea` L90-99；`FightDeviceAreaInfoData` L7-59、L96-137、L159-176 | 372 保存设备区并重算 showPowerList；374 改/加 server power 后重算；382 清 server/client power 后重算 |
| 效果 373 / 383 / 1002 | `FightCalculateDataMgr:playEffect373` L2536-2559 / `playEffect383` L2671-2689 / `playEffect1002` L2216-2238；`FightDeviceInfoData` L49-72；`FightDeviceAreaInfoData` L39-45、L307-313；`FightItemPlayerSkillInfoData` L7-12 | 373 在 server/client 首位匹配设备设 index/clientIndex；383 停止首个同 skillId 或重置全部 isStop；1002 更新首个同 skillId 物品技能的 count/cd |
| 效果 67 / 86 / 125 / 171 / 238 / 260 / 316 | `FightCalculateDataMgr:playEffect67` L487-497 / `playEffect86` L615-634 / `playEffect125` L912-928 / `playEffect171` L1311-1334 / `playEffect238` L1633-1638 / `playEffect260` L1756-1761 / `playEffect316` L2016-2024；`FightEntityMO:init` L50-138；`FightEntityDataMgr:refreshEntityByEntityMO` L362-379；`FightHelper.setEffectEntitySide` L1871-1895 | 由 entity 载荷构建 EntityRuntime 并 upsert；67/86/125/171 在 version<1 按 targetId/目标实体覆盖 side；其余按 entity.teamType |
| 效果 280 / 287 / 293 / 322 | `FightCalculateDataMgr:playEffect280` L1879-1897 / `playEffect287` L1913-1920 / `playEffect293` L1929-1945 / `playEffect322` L2038-2057；`FightASFDDataMgr` L27-107；`FightEntityDataMgr` L354-379 | 280 创建 emitter entity 并设 side 能量/id；287 移除 emitter entity 并清状态；293 添加 `isSub=true` 实体；322 按 uid 删除同 team 的 sub entity |
| 效果 54 / 162 / 212 | `FightCalculateDataMgr:playEffect54` L402-409 / `playEffect162` L1255-1262 / `playEffect212` L1561-1569；`FightHandCardDataMgr:cacheRedealCard/getRedealCard` L50-56；`playStepData` L2366-2378；`FightEnum.ActType` L135-142；`FightFieldDataMgr.curRound` L18；`FightEntityMO.subCd` L121 | 54 弹队首重发牌并合牌/空队列仅合牌；162 按 actType 1/3/6 递归执行嵌套效果，2 no-op，4 换人，5 消费 `waveFightQueue`（嵌套 162 拒绝）；212 fieldCurRound+1 并清所有 subCd |
| 步骤 actType 5 / `waveFights[]` | `FightCalculateDataMgr:playStepData` L2366-2378 / `playChangeWave` L2261-2268；`FightCacheFightDataMgr:cacheFightWavePush/getAndRemove` L12-19；`FightDataHelper:cacheFightWavePush` L53-61；`FightRpc:onReceiveFightWavePush` L379-387 | `playChangeWave` 从 FIFO 取一条 FightData（空则不变）→ `updateFightData`；传输扩展 `waveFights[]` 归一化独立 FightWavePush；不复原 fieldCurRound/param18，事件 wave-change |
| 步骤 actType 4 / `inList` | `FightCalculateDataMgr:playStepData` L2366-2378 / `playChangeHero` L2270-2330；`FightEntityDataMgr:getOriginListById` L215-232 / `getOriginSubList` L203-205 / `getOriginNormalList` L199-201 / `replaceEntityMO` L358-379 | to.position→from.position、to=-1；actEffect 107 entity 按 version 规则 upsert；to 移出活动列表保留字典；from 从 sub 移除并插入 normal；事件 hero-change |
| 结算 `endDungeon` | `FightResultModel:onEndDungeonPush` L7-41；`_initCommonDropBonus` L43-98；`_initFirstBonus` L100-105；`_initAdditionBonus` L107-112；`_initTimeFirstBonus` L114-119；`_initNormalBonus` L121-147；`_addMaterialDatasToList` L239-248；`_addExp` L214-220 | 规范化 chapterId/episodeId/playerExp/star/firstPass、五类 bonus 列表、dropBonus、记录更新字段、协助者/extraStr/totalRound；保留原始顺序，不做 Exp/Faith 过滤/排序/拆分 |
| 目标候选 `targetCandidates` / `toId` | `FightHelper.getTargetLimits` L503-562；`FightSkillTargetView` L41-63；`FightOperationItemData:getTarget` L174-186；`FightHelper.getSideEntitys` L342-355 | 按 targetLimit 选 side，logicTarget 3 去自己，CantSelect/CantSelectEx 过滤，behavior60032 fail-closed；cardRules 输出每张牌/升级链候选；ValidateCardOpers 校验非空 toId |
| 效果 107 | `FightCalculateDataMgr:playEffect107` L737-793；`FightHelper.setEffectEntitySide` L1871-1895；`FightEntityDataMgr:refreshEntityByEntityMO` L362-379 | version>=1 旧实体/移动 target 到 sub/upsert 新实体/置 normal；version<1 side 覆盖；MySide 时调用 372 设备区初始化 |
| 效果 244 | `FightCalculateDataMgr:playEffect244` L1640-1666；`FightEntityMO:hasBuffFeature` L650-664；`changeExpointMaxAdd` L505-513；`changeServerUniqueCost` L529-535 | 仅 Common 且 Buff 规范化 featureTypes 含 SpExPointMaxAdd 时，将 expointMaxAdd/exSkillPointChange 设为 reserveStr 的 maxAdd/uniqueCost |
| 效果 337 | `FightCalculateDataMgr:playEffect337` L2107-2117；`FightDataMgr:updateFightData` L59-61；`FightEntityDataMgr:updateData` L419-456；`FightFieldDataMgr:updateData` L15-37；`FightTeamDataMgr:updateData` L31-55；`FightQTEDataMgr:updateData` L11-21；`FightPaTaDataMgr:updateData` L15-33；`FightASFDDataMgr:updateData` L10-25；`FightRouge2MusicDataMgr:updateData` L18-24 | 保存 `fieldCurRound`/`param[18]`→按快照更新已建模的实体/队伍/场地/助理 Boss/ASFD/音乐状态→恢复两保存值；手牌与 `fightVersion` 不变 |
| 效果 252 / 308 / 309 | `FightCalculateDataMgr:playEffect252` L1699-1702 / `playEffect308` L1980-1986 / `playEffect309` L1987-1998；`FightPaTaDataMgr:setCurrCD` L76-78；`FightDataCardHeatValue` L7-13 | 252 设 `paTaCurrCd`；308/309 维护 team cardHeat 值，309 只对已有 id 累加 value，缺失 skip |
| 117 个当前按空处理器 no-op 的效果 | `FightCalculateDataMgr.lua` 对应空 `playEffectN`；`playActEffectData` L2380-2386 动态分派；其中部分仍有 work 层映射待审计 | 当前回放器不改状态，事件 `kind:"noop", emptyHandler:true`；未知 effect 无函数仍报 `UNSUPPORTED_EFFECT` |
| 8 个纯表现 work-only 效果 | `FightStepBuilder.ActEffectWorkCls` 映射 198/341/342/344/352/367/1000/1001；无 `playEffectN` | 原版 work `onStart` 仅空操作/float/UI 事件，无战斗数据变化；接受并产生 `kind:"presentation", presentationOnly:true`，不改 BattleState |
| 效果 59/60 发牌 + 相邻合牌 | `FightCalculateDataMgr:playEffect59/60`（L454-460）、`FightHandCardDataMgr:distribute`（L58-65） | 在步骤顺序内立即执行；59 用第 1 组，60 用第 2 组 |
| `version<4` 末尾自动发牌 | `FightWorkPlayShow`（L35-40）、`FightWorkDistributeCard` | 仅未结束时自动分发第 1 组；`version>=4` 无自动发牌，第 2 组从不自动分发 |
| `fightResult` 枚举 | `FightRecordMO` / `FightEnum.FightResult` | `EndFightPush.record.fightResult` 对应 `endFight` |
| 错误/跳过策略 | — | 比原版更严格（见 §1.5），有意为之 |

## 11. 实现采用的约定（原“待确认事项”；已按此实现，如与预期不同请指出）

1. `RoundPacket.curRound` 必填且严格 `state.round` 递增；`state.round` 语义为“当前待操作回合号”（初始 1，应用未结束的第 n 回合后变 n+1）。—— 与原版 UI “回合 n/20” 的展示一致（B 站录像 `回合:6/20` 出现在第六回合出牌阶段）。
2. `extraMoveAct` 并入 `RoundPacket`（原版来自 `cardInfoPush`），默认 0。
3. 顶层 `beforeCards1/teamACards1` 与 `beforeCards2/teamACards2` 是两组可选发牌缓存；`version>=4` 必须由步骤内 59/60 显式分发，`version<4 && !isFinish` 还会在末尾自动分发第 1 组（第 2 组不自动）。`aiUseCards` 只展示/不执行。
4. 手牌类效果在 `fightVersion>=1` 时必须给 `teamType=1`；`teamType=2` 按原版跳过；其他值报错。
5. `reduceHp` 符号约定沿用原版：`currentHp + reduceHp`（伤害为负）。
6. 错误策略 fail-closed（未知 effect/actType、未知实体、非法 `absorbHurtParam` JSON/字段/offset 都拒绝整包）。
7. v1 白名单效果类型以 §3.5 为准（当前 298 个，含 `337 NEWCHANGEWAVE`、work 层 `138/139/140/158/161/241/318/333/334/335/340/358/388` 与纯表现 work-only `198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001`）；遇到其它未知 effectType 报错，随后续 work 层审计扩展。
8. CLI：`re1999_cli replay --replay FILE [--with-events] [--out FILE]`；`re1999_cli effects` 输出支持清单与计数（无需加载 app root）。
9. `BattleState` 的 `events[]` 作为回放输出的一部分（不写入持久状态）；界面如何消费（实时动画/仅状态刷新）留待 UI 集成时定义（预留 E 组消息 `battle_state`）。

## 12. 变更记录

- 2026-12-29（Round 2 开头）：初版 v1.0 提案（本文件）。
- 2026-12-29（Round 3）：按本提案实现并通过 Debug/Release 测试——`re1999::battle::BattleRuntimeFromPreview / BattleStateToJson / ApplyRoundPacket / ReplayBattleFile`、`re1999_cli replay`、`TestBattleReplay`（覆盖 12 个效果、手牌效果/版本分支、回合顺序/结束/结果、fail-closed 原子性、回放聚合）；新增合成夹具 `app/examples/battle-replay.example.json`。CLI 验证：示例回放退出 0（round 2 / phase finished / fightResult 1 / 5 events），错误 `curRound` 回放退出 3 且 `state={}`、`errors[0].code=ROUND_OUT_OF_ORDER`。**UI 尚未消费该回放（`battle_state` 消息未接入）。**
- 2026-12-29（Round 4）：接入运行界面——宿主 `replay_file` 管道命令 + `battle_state` 消息（`win_host/main.cpp` 保存预览与 `BattleRuntime`、合并全局合牌表、调用 `ReplayBattleFile(..., &finalRuntime)`、`PostToUi`）；`ReplayBattleFile` 增加可选 `BattleRuntime* finalState`；前端 `onBattleState` 驱动 HUD HP/死亡置灰/护盾文本、回合、权威手牌（`BattleState.hand`，点击仅播 Spine 动作）、提交禁用与状态条；`isFinish` 显示通用初版结算浮层（结果映射/统计/返回按钮）；离开战斗或新预览清空权威状态；CLI `ui replay <file>`；快照新增 `battleState*` 字段且 `battlePhase` 回放后反映权威 phase。实测：`ui start-battle` → `ui card` 预览仍可用；`ui replay` 仅第 1 回合 → `battleStateRound=2, phase=operate, hand=2, HUD enemy-2 6654/57.1%`；完整示例 → `finished/结果=1/结算浮层“胜利”`；坏回放退出 3 且 UI 状态保持 finished 不变；结算按钮“关卡选择”返回 `screen=stage`。**仍为合成夹具回放，非原版真实回合包；关卡专属结算/奖励尚未实现。**
- 2026-12-29（维护者追加 / Round 5）：动作时机修正（选牌不播动作；提交后/回放 events 驱动动作；受击用 `art.animations.hit`）；特效位 `#battle-effect-layer` + `skills[].effectAssets` 预留（当前无 VFX 资料 → 留空）。Round 5 新增：宿主 `replay_round` 持久逐回合注入 + CLI `ui replay-round <file>`；权威回放模式下 `BattleState.hand` 可选入槽、点击敌方 HUD 选目标、提交生成 `opers[]`（`{operType:2,param1:handIndex+1,toId}`）并锁定等待回包；`app_state` 新增 `battleOpers / battleTargetEntityId`。实测见 §8.2。
- 2026-12-29（Round 6）：页面提交 opers 后通过 `battle_round_request` 上报宿主，宿主缓存规范化 `RoundRequest`（`round_request` 管道 / CLI `ui round-request` 读取，新预览或权威回合包应用后清空）；新增自动化 UI 回归 `app/tools/ui_regression.py`（自启/自清理宿主、CLI + CDP、28 项断言、5 张截图）并通过。
- 2026-12-29（Round 7）：修复 `PlayCard.param1` 的本地手牌下标语义——按原版 `FightViewHandCard`/`FightCardModel:tryGettingHandCardsByOps` 顺序应用 `MoveCard` 重排、`PlayCard` 移除，两张牌应为 `(1,1)` 而非旧版 `(1,2)`；新增引擎 `EvaluateBattleCardRules/BattleCardRulesToJson/ValidateCardOpers`（`TestBattleCardOperValidation`），宿主在 `battle_state.cardRules` 下发每张牌费用/可出性并新增 `card_rules` 管道/`ui card-rules`；界面按 AP/`canPlay` 禁用不可选手牌、提示 AP·已选费用、撤回时恢复；宿主缓存前校验 opers（旧 `(1,2)` → `ROUND_REQUEST_CARD_RULE_VIOLATION/HAND_INDEX_OUT_OF_RANGE`，不缓存），错误时撤销提交锁；UI 回归扩展为 **39 项、6 张截图**（新增 AP=1 禁用/撤回、宿主旧下标拒绝）。Debug/Release 构建与 `re1999_tests.exe` 通过。
- 2026-12-29（Round 8）：界面接入 `MoveCard` 相邻重排——悬停手牌显示 ◀/▶（边界/未选牌/可移动/AP/基线 `isCardOpEnd` 门控），`handOrder` 与 `moveOps` 记录本地重排；付费移动按 `extraMoveAct` 计入 AP/提示，可只提交 MoveCard；提交顺序为 MoveCard 再 PlayCard（当前手牌下标），宿主用 `ValidateCardOpers` 接受混合 opers。新增 CLI `ui move-card <cardId> <-1|1>`；`app_state` 新增 `battleHandOrder/battleMoveOps/battleEffectiveCost`，`battleHand` 按当前手牌顺序返回。回归新增合成三牌包、悬停按钮截图、重排后选牌/AP 门控、`MoveCard+PlayCard` 缓存、CLI 重排、move-only RoundRequest，共 **51 项、8 张截图**；Debug/Release 构建与测试通过。
- 2026-12-29（Round 9）：界面改为时间顺序动作日志 `actions`（move/play）并由 `rebuildAuthUiFromActions` 从原始 `BattleState.hand` 重放：MoveCard 重排当前手牌、PlayCard 移除当前下标；`localOpers` 按时间顺序生成线字段，支持 `Play → Move → Play` 混排，点击任意出牌槽撤回后重放剩余动作并重算下标（不合法旧动作压缩丢弃）。移动按钮不再要求“先重排后选牌”，只按当前手牌/`canMove`/边界/AP/剩余可出牌门控；`battleHandOrder` 变为当前在手牌顺序。回归新增 `Play → Move → Play`、撤回后 Move 由 1->2 重算为 2->3、重新出牌提交 `[Move(2->3),Play(2),Play(1)]` 与宿主缓存，共 **58 项、9 张截图**。
- 2026-12-29（Round 10）：界面增加 `draggable` 手牌与 HTML5 DragEvent 拖拽落点：`dragstart` 记录源卡、`dragover` 用 `moveToBlockReason` 门控并高亮 `.drop-target`、`drop` 追加 `{kind:"move",cardId,targetCardId}`；重放按当前手牌中目标位置生成 `MoveCard(from,to)`（`[A,B,C]` 把 A 拖到 C → `[B,C,A]`、`MoveCard(1->3)`），与相邻 ◀/▶、动作日志混排/撤回重放共用同一状态机。回归新增 CDP 真实 DragEvent、落点高亮截图、拖拽后 `MoveCard(1->3)` 仅移动提交与宿主缓存，共 **62 项、11 张截图**，全部通过。
- 2026-12-29（Round 11）：回放效果白名单从 12 扩至 30 个类型：新增 HP 加减（12/18/57/192/193/195/202/253/263/264/314）、HP 绝对设置/清零（109/110）、护盾设值/清零/加值（62/228/271）以及 359/371 复用 149 加牌语义；全部逐行对应 `FightCalculateDataMgr`，`hurtInfo` 处理与 `setHp` 夹值沿用既有实现。新增单包测试覆盖整条 HP/护盾链、手牌别名、事件数量与 `effect=110` 不置 dead；Debug/Release 构建与测试、62 项 UI 回归均通过。`Buff(5/6/7)` 等仍 fail-closed。
- 2026-12-29（Round 12）：回放效果白名单再增 5 个手牌效果——`133 CARDREMOVE`（`reserveStr` 删除，`fightVersion<4` 合牌）、`152 REMOVEENTITYCARDS`（按拥有者清牌，可合牌）、`153 CARDSCOMPOSE`（直接合牌）、`155 CARDREMOVE2`（删除不合牌）、`156 BFSGCONVERTCARD`（替换指定手牌）；`reserveStr` 只在 133/155 被识别，其他效果仍记入 ignoredFields。新增多回合测试覆盖 133 删除+合牌、152/149/153 混合、155/156、teamType=2 跳过；Debug/Release 构建与测试、62 项 UI 回归均通过。白名单共 **35** 个类型。
- 2026-12-29（Round 13）：新增 Buff 字典效果 `5 BUFFADD` / `6 BUFFDEL` / `7 BUFFUPDATE`——按 target 与 `buff.uid` 维护 `EntityRuntime.buffs`（add 仅在 uid 不存在时写入、update 存在才覆盖、del 存在才删除），`BattleState.entities[].buffs[]` 输出原始 Buff 条目；白名单共 **38** 个类型。新增测试覆盖重复 add、update 覆盖字段、delete/no-op、missing update、BattleState buffs[] 与 missing buff 载荷拒绝；Debug/Release 构建与测试、62 项 UI 回归均通过。`_dealBuffFeature`/Buff 行为/属性开关仍未建模。
- 2026-12-29（Round 14）：新增实体 `exPoint` 状态（BattleState `entities[].exPoint`）；`exPointInfo[]` 支持可选 `exPoint` 快照（缺省保持原值）；效果白名单新增 `111 EXPOINTCHANGE`（`getExPoint() + effectNum`，不夹值；白名单共 **39** 个类型）。UI HUD 的 5 个菱形按权威 `exPoint` 点亮（`0..5+` 截为 5 个）。回归夹具 `p1` 加 `exPointInfo ally-1 exPoint=3` 并新增 HUD pips=3 检查，共 **63 项、0 failed、11 张截图**；Debug/Release 构建与测试通过。
- 2026-12-29（Round 15）：效果白名单再增 2 个手牌效果（共 **41**）：`85 CARDEFFECTCHANGE`（teamType + `reserveStr` 下标 + `cardInfoList` 逐项覆盖，不合牌）与 `154 CARDSPUSH`（`cardInfoList` 整手替换，不要求 teamType/不自动合牌，空数组清空手牌）；`cardInfoList` 仅对 85/154 从通用不支持载荷中排除并逐项 `ParseCardInfo`。新增测试覆盖 85 多牌覆盖、154 整手替换（含 A,A 不合牌）、空列表清空、事件 kind `hand-replace-many/hand-replace-all` 与 85 列表长度不足拒绝；Debug/Release 构建/测试与 63 项 UI 回归均通过。
- 2026-12-29（Round 16）：`BattleCardRules.hand[]` 增加 `canPlayAtEdge`（`CanPlayCard(card,0,2)`）与 `requiresEdge`（Blockade 附魔），`BattleCardRulesToJson` / host `cardRules` 输出；UI 新增 `ruleCanPlayNow(card)` 按当前 `handOrder` 的 `index/size` 动态计算 `canPlay = canPlayAtEdge && (!requiresEdge || edge)`，用于选牌/移动门控与提示，从而修复 Blockade 在重排/出牌后仍用初始 `canPlay` 的问题。引擎测试覆盖中间 Blockade 不可出、MoveCard 到首位后可出；UI 回归新增三牌 Blockade 包（`cardRules` 字段校验、中间禁用→移到首格启用），共 **65 项、0 failed、12 张截图**。Debug/Release 构建与测试通过。
- 2026-12-29（Round 17）：新增显式发牌效果 `59 DEALCARD1` 与 `60 DEALCARD2`（白名单共 **43** 类型）：在步骤顺序内分别读取顶层 `beforeCards1/teamACards1`、`beforeCards2/teamACards2` 缓存，执行“覆盖当前手牌→追加→`CombineAdjacentCards`”，不要求 `teamType`。顶层新增并校验 `beforeCards2/teamACards2`。移除 `version>=4` 的末尾自动分发；仅 `version<4 && isFinish=false` 且第 1 组字段存在时末尾自动分发第 1 组并记 `automatic=true`。`app/examples/battle-replay.example.json` 第 1 回合改为显式 59。新增测试覆盖 59 在后续 149 前合牌、v4 顶层字段不自动分发、60 组隔离与 `nextRoundBeginStep`、空数组清空、v3 自动发牌仅第 1 组、v3 结束包不自动发牌、第 2 组校验；Debug/Release 测试与 65 项 UI 回归通过。
- 2026-12-29（Round 18）：白名单新增 `58 UNIVERSALCARD`、`96 CLEARUNIVERSALCARD`、`108 MAXHPCHANGE`（共 **46** 类型）。`ParseCardInfo` 放行原版万能牌 ID `30000001`/`30000002`（普通牌仍须在规则表中可出）；58 在 `teamType` 为 MySide 时向手牌追加 `uid="0"`、`skillId=effectNum` 的默认 CardInfo（不合牌）；96 删除全部万能牌，`fightVersion<4` 时合牌；108 直接设置目标 `maxHp`，不改当前 HP、不处理 `hurtInfo`，后续 `setHp` 按新上限夹值。`cardRules` 对万能牌投影 `moveCost=0/canCombineWithNext=false`；前端在 `MoveUniversal(3)`/万能牌拖拽合牌实现前强制禁用万能牌并提示原因，CLI 选牌同样拒绝。新增引擎测试覆盖 108 的 maxHp/currentHp 分离与后续夹值、58 万能牌生成与默认字段、96 的 v4 不合牌/v3 合牌、teamType=2 跳过、无效 ID/缺 effectNum 拒绝及规则投影；UI 回归新增正常牌+两张万能牌夹具（禁用与 CLI 拒绝），共 **69 项、0 failed、13 张截图**。Debug/Release 构建与测试通过。
- 2026-12-29（Round 19）：实现 `MoveUniversal(3)` 与万能牌升级。`SkillRuleInfo.skillLevel` 读取 `skills[].rank`；新增 `CanCombineWithUniversalCard` / `CombineUniversalIntoCard`（Universal1 仅 rank1，Universal2 可 rank1/2；目标须非万能/非 SKILL3/非特殊侧/无 Lorenz/有下一级）。`BattleCardRuleEntry.universalTargets` 投影可升级目标的原始 1 起手牌下标。`ValidateCardOpers` 支持 1/2/3：按原版移动万能牌、升级目标、继续普通相邻合牌；新增错误码 `CARD_NOT_UNIVERSAL`、`UNIVERSAL_COMBINE_NOT_ALLOWED`；费用与 `moveCount` 不计 MoveUniversal。前端保留万能牌拖拽（`drag-only`，非 disabled），点击仍拒绝；目标校验使用 `universalTargets`；记录 MoveUniversal 后因未投影升级后卡名/规则而阻止后续本地动作，仅允许提交当前前缀（引擎/宿主仍支持后续 PlayCard/MoveCard）。新增 CLI `ui move-universal`。UI 回归新增正常牌+两张万能牌上的真实 DragEvent、`MoveUniversal(2->1)` 提交与宿主缓存、CLI 命令，共 **74 项、0 failed、15 张截图**。Debug/Release 构建与测试通过。
- 2026-12-29（Round 20）：补齐升级后本地投影与后续操作。`BattleCardRuleEntry` 新增 `skillLevel/nextSkillId/universalEligible` 与 `upgrades[]`（逐级技能与规则），由 `BattleCardRulesToJson`/宿主 `cardRules` 输出。前端新增 `baseCards` 快照、`cloneAuthCard`、`applyUniversalUpgrade`；`rebuildAuthUiFromActions` 在 MoveUniversal 后更新目标牌的 `skillId/name/group/rank/description/anim` 与 `playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/universalEligible/upgrades`，并按目标当前规则动态判断下一张万能牌，允许连续 U1→U2 升级后再 `PlayCard`/`MoveCard`；不再锁定后续本地操作。新增 UI 回归链：CLI 两次 MoveUniversal 升级同一目标到 30660113、选牌入槽、提交 `[MoveUniversal(2->1),MoveUniversal(2->1),PlayCard(1)]` 且宿主缓存接受；共 **79 项、0 failed、16 张截图**。Debug/Release 构建与测试通过。
- 2026-12-29（Round 21）：新增 **124 个原版空处理器 no-op effectType**（46 个状态/发牌处理器不变，支持总数 **170**）。这些 effect 在 `FightCalculateDataMgr.lua` 中对应显式空 `playEffectN`，`playActEffectData` 动态分派后不改变任何计算状态。引擎 `IsNoopEffect` 用排序数组二分匹配；验证阶段在记录 ignored fields 后直接接受（不读取 payload/hurtInfo），应用阶段产生 `{kind:"noop",emptyHandler:true,effectType,...}` 事件且状态不变；未声明 effectType（无函数）仍报 `UNSUPPORTED_EFFECT`。新增 C++ 测试一次包覆盖全部 124 个 no-op（事件/状态不变）、known no-op 携带 payload/hurtInfo 被忽略、未知 9999 仍被拒绝；旧 fail-closed 测试的 effect 8 改为 9999（原版 effect 8 现按空处理器接受）。UI 回归保持 79 项、16 张截图。
- 2026-12-29（Round 22）：新增 `56 BUFFDELNOEFFECT`（`FightCalculateDataMgr.playEffect56` L413-427，复用 Buff 字典 `delBuff(uid)`，事件 `buff-del`）、`130 ORIGINDAMAGE` / `131 ORIGINCRIT`（L968-986，仅 `processHurtInfo`，事件 `origin-damage`/`origin-crit`；无 hurtInfo 不改 HP 并记跳过）。`IsBuffEffect` 纳入 56；`IsTargetEffect`/校验/应用纳入 130/131。状态处理器 46→49，支持总数 **173**。新增测试覆盖 56 删除/缺失 uid、130 的 hurtInfo（HP/韧性/broken，忽略 effectNum 直接改 HP）、131、无 hurtInfo 跳过；Debug/Release 测试与 79 项 UI 回归保持通过。
- 2026-12-29（Round 23）：新增 `196 MASTERCARDREMOVE`（L1433-1466，复用 133 的 reserveStr 删除/版本合牌）、`197 MASTERADDHANDCARD`（L1468-1483，复用 149 的 cardInfo 追加/版本合牌）、`235 SUBHEROLIFECHANGE`（L1613-1621，直接 `currentHp += effectNum`，不夹值、不读 hurtInfo、不改 maxHp，事件 `sub-hero-hp-change`）、`236 GUARDCHANGE`（L1623-1631，直接 `guard += effectNum`，事件 `guard-change`；`EntityRuntime` 与 BattleState JSON 新增 `guard`，初始 0）。状态处理器 49→**53**，支持总数 **177**（含 124 个 no-op）。新增测试覆盖 196/197 v4/v3 行为、235 可低于 0 可超过 maxHp 且忽略 hurtInfo、236 累加与 JSON guard；Debug/Release 测试、79 项 UI 回归保持通过。
- 2026-12-29（Round 24）：新增 `267 ADDITIONALDAMAGE` / `268 ADDITIONALDAMAGECRIT` / `282 SHAREHURT`（仅 `processHurtInfo`，事件 `additional-damage/additional-damage-crit/share-hurt`）；`274 AFTERREDEALCARD` / `276 ALLOCATECARDENERGY`（`cardInfoList` 整手替换，同 154 语义，任何版本不合牌）；`320 ADDSPHANDCARD`（teamType + `cardInfo` 追加，任何版本不合牌）。`IsHandEffect` 纳入 320；`IsTargetEffect`/验证/应用纳入 267/268/282；`cardInfoList` 载荷校验放行 274/276。状态处理器 53→**59**，支持总数 **183**。新增测试覆盖 267/268/282 的 HP/韧性与事件、274/276 在 version3 下仍不合牌、320 在 version3 下追加同阶牌不合牌；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 25）：新增 `170 CARDACONVERTCARDB`（L1297-1309，与 156 相同的 teamType + `effectNum` 手牌下标 + `cardInfo` 覆盖、越界跳过、不自动合牌）与 `270 ACT174USECARD`（L1812-1821，不要求 teamType，按 `reserveStr` 的 `#` 下标逆序删除手牌，任何版本不合牌）。`IsHandEffect` 纳入 170；`IsSupportedEffect`/验证/应用纳入 270，事件复用 `hand-remove`。新增测试覆盖 170 在 version3 下覆盖手牌 2 且保持 `[A,A]` 不合牌、越界下标跳过，以及 270 对 4 张手牌删除 `2#4` 后变为 2 张且不合牌；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 26）：实现 `hurtInfo.absorbHurtParam` 的普通护盾吸收：解析内嵌 JSON，`reduceShieldBuffMap` 以 `|`/`#` 拆项，offset 累加到 `reduceShield` 并直接扣减目标 `shieldValue`（不夹值，允许负值），`absorbAnalysed` 进入事件/`hurt` 输出；无 map 的合法对象仅标记 analysed 不改变状态。非法 JSON/字段/offset 报 `INVALID_HURT_ABSORB_PARAM`；`reduceTeamShareShieldBuffMap` 非空仍报 `UNSUPPORTED_HURT_ABSORB_TEAM_SHARE`（Buff actInfo 1125 未建模）。新增测试覆盖 40 盾扣 25 到 15、空 map 不变、盾不足时减为负值、非法 JSON 与团队分摊拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 27）：实现 `hurtInfo.absorbHurtParam.reduceTeamShareShieldBuffMap`：引擎新增 `BattleRuntime::buffOwners` 与 `buffDict` 作为 `FightCalculateDataMgr.buffDict` 投影；effect 5 写入注册表（`uid→owner entity` + Buff 对象）、effect 6 清除、effect 56 仅删实体 Buff 但保留注册表对象（对应原版 `delBuff` 不清 `buffDict`），effect 7 在 owner 匹配时同步对象。解析 `buffUid#offset`（无 `#` 默认 0），按 canonical uid 找到 Buff 对象，遍历所有 `actInfo[].actId==1125` 的整数 `param` 首项直接减 offset，并累计 `reduceTeamShareShield`；修改后若 owner 实体仍存活，回写其 `entity.buffs`（缺失 Buff/actInfo/param 或非整数跳过，对应原版 nil/if 分支）。事件与 `hurt` 输出新增 `reduceTeamShareShield`。删除了 `UNSUPPORTED_HURT_ABSORB_TEAM_SHARE`。新增测试覆盖 Buff 5 注册 owner、两个 1125 actInfo param 30/10 各减 12 得 18/-2、其他 actId 不变、缺失 uid 忽略、`reduceTeamShareShield=24`；effect 56 删除实体 Buff 后注册表对象仍可吸收（18→15、-2→-5、两个 1125 项各计一次 sum=6），effect 6 清除后再次吸收为 no-op；Debug/Release 测试与 79 项 UI 回归保持通过。
- 2026-12-29（Round 28）：新增 5 个非空处理器：`233 ENTERFIGHTDEAL`（L1593-1595，同 59 的 `distribute(beforeCards1,teamACards1)`，不需 teamType）；`258 ZXQREMOVECARD`（L1742-1754，无论版本显式要求 teamType=MySide，`effectNum` 单下标存在则删除、不存在 no-op、不自动合牌）；`234 LAYERHALOSYNC`（L1597-1611）、`306 REDORBLUECOUNTCHANGE`（L1964-1978）、`326 ADDCARDRECORDBYROUND`（L2074-2088）均同 7 执行 `updateBuff`，仅在已有 owner 匹配时同步 buffDict 快照。状态处理器 61→**66**，总支持 **190**。新增测试覆盖 233 发牌合牌、258 v3 删单牌不合牌/teamType=EnemySide 跳过、234/306/326 连续更新 live buff 与 buffDict 计数到 4；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 29）：新增 4 个非空处理器：`157 BFSGUSECARD`（L1227-1241，version≥1 时同 `cardChangeIsMySide` 要求 teamType=MySide；`effectNum` 单下标删除、不合牌）；`360 ROUGE2MUSICCARDCHANGE`（L2444-2446，直接调用 `playEffect154` 用 `cardInfoList` 整手替换）；`369 TOUGHNESSRECOVER`（L2511-2522，`reserveStr="toughnessPoint,toughnessValue"` 设置两项并置 `isBroken=false`）；`370 TOUGHNESSCHANGE`（L2524-2534，同格式把两项累加到 `toughnessPoint/toughnessValue`）。157/258 同时补上校验阶段的版本化 teamType 检查；369/370 要求 reserveStr 正好两个整数，否则 `INVALID_FIELD` 原子拒绝。状态处理器 66→**70**，总支持 **194**。新增测试覆盖 157 v3 删牌不合牌/敌方跳过、360 整手替换不合牌、369 破韧恢复/370 累加及非法 reserveStr 拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 30）：新增 3 个非空处理器：`97 CHANGECAREER`（L700-708，`entity.career=effectNum`）、`141 CHANGETOTEMPCARD`（L1087-1103，teamType version≥1，按 `reserveStr` 的 `#` 下标把有效手牌标 `tempCard=true`，不合牌）、`174 NOTIFYUPGRADEHERO`（L1342-1350，`canUpgradeIds[effectNum]=effectNum`，集合输出排序数组）。`CardState` 增加 `tempCard`（`CardInfo.tempCard` 接受 bool/int，BattleState 输出；`CombineCards`/`CombineUniversalIntoCard` 清零）；`EntityRuntime` 增加 `career`（预览 actor 从角色 `identity.career` 带入）与 `canUpgradeIds`；事件为 `career-change` / `hand-temp-mark` / `notify-upgrade-hero`。状态处理器 70→**73**，总支持 **197**。新增测试覆盖 141 标记/合牌清零、97 与 174 状态及 JSON 输出；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 31）：新增 4 个非空处理器：`214 EXPOINTOVERFLOWBANK`（L1570-1581，target 的 `storedExPoint += effectNum`，可选 `buff` 同 7 调用 `updateBuff`/owner 匹配时同步 buffDict）、`291 SIMPLEPOLARIZATIONLEVEL`（L1925-1927，state.simplePolarizationLevel=effectNum）、`356 ADDMAXROUND`（L2455-2457，state.maxRoundOffset += effectNum）、`368 EXTCAREERWEAK`（L2495-2509，comma 整数列表替换弱点的 `weakCareers`，空串清空）。新增 `storedExPoint/weakCareers/simplePolarizationLevel/maxRoundOffset` 字段及 BattleState 输出，事件 `ex-point-overflow-bank/simple-polarization-level/max-round-offset/career-weak-set`；214 的 buff 载荷在验证阶段允许并校验，368 reserveStr 需全为整数，291/356 effectNum 若给出必须为整数。状态处理器 73→**77**，总支持 **201**。新增测试覆盖四项效果、buff 更新同步与 JSON 输出；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 32）：新增 2 个非空处理器：`91 EXPOINTMAXADD`（L648-664，target，仅 exPointType==0 时 `expointMaxAdd += effectNum`）与 `113 EXSKILLPOINTCHANGE`（L843-855，target，仅 Common 时 `exSkillPointChange += effectNum`）；非 Common 跳过并记 `SKIPPED_NON_COMMON_EXPOINT`。`EntityRuntime` 新增 `exPointType`（默认 0，预览 actor 可带）、`expointMaxAdd`、`exSkillPointChange`，BattleState 输出三字段；事件 `ex-point-max-add`/`ex-skill-point-change`。状态处理器 77→**79**，总支持 **203**。新增测试覆盖 Common 下 91(+2)/113(-1) 与 `exPointType=1` 后两者跳过；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 33）：新增 3 个非空处理器：`127 POWERMAXADD`（L933-946，target，`configEffect` 为 powerId，存在则 `max += effectNum`）、`128 POWERCHANGE`（L948-963，同理改 num）、`295 POWERINFOCHANGE`（L1950-1962，payload `powerInfo` 按 powerId 整项替换）。`EntityRuntime` 新增 `powerInfos`（map<powerId,{powerId,num,max}>），预览 actor 若有 `powerInfos[]` 则初始化，BattleState `entities[].powerInfos[]` 排序输出；事件 `power-max-add/power-change/power-info-change`。291/356 的 effectNum 与 295 的 powerInfo 验证保持 fail-closed。状态处理器 79→**82**，总支持 **206**。新增测试覆盖已有 powerId1（num2/max10）经 127(+5)/128(+3) 得 max15/num5、295 新增 powerId2(7/9)、JSON 输出与缺少 powerInfo 的原子拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 34）：新增 4 个非空处理器：`338 CHANGECARDENERGY`（L2118-2138，reserveStr `index#delta|...` 修改存在手牌 energy、不合牌）、`349`（L2140-2154，同 7 updateBuff）、`354 TOWERDEEPCHANGE`（L2421-2435，`indicatorDict[166] += effectNum`）、`363 INDICATORDIFFCHANGE`（L2462-2477，`targetId` 十进制指标 id，`indicatorDict[id] += effectNum`）。`BattleRuntime` 新增 `indicatorDict`，BattleState 顶层排序输出 `indicators[]`；事件 `card-energy-change/indicator-change`。338 reserveStr 非法格式原子拒绝；363 targetId 必须为十进制整数；354/363 的 effectNum 若给出必须为整数。状态处理器 82→**86**，总支持 **210**。新增测试覆盖能量 1#3/2#-1、非法保留、349 Buff 与 buffDict 同步、354/363 indicator 聚合及 JSON；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 35）：新增 2 个非空处理器：`117 INDICATORCHANGE`（L866-889，`configEffect=60016` 增加/设值（id 4/6/168 累加，其他 id 设值），60017 清除，事件 `indicator-change`）与 `350 BUFFACTINFOUPDATE`（L2156-2214，target + reserveId 在 target.buffs 找 Buff；按 buffActInfo.actId 找 actInfo，1131 需 strParam 首段相同；命中整项覆盖，否则追加；owner 匹配时同步 buffDict；事件 `buff-actinfo-update`）。350 允许并校验 `buffActInfo` 载荷；117 校验 targetId 为十进制 id。状态处理器 86→**88**，总支持 **212**。新增测试覆盖 indicator 168 累加 5+7=12、id10 设值后清除、350 更新 1131/1200、追加 1300/1131 不同 attr 及 buffDict 同步；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 36）：新增 4 个非空处理器：`375 TOUGHNESSRESET`（L2628-2646，空串清 0/false；非空 `point,value|...|flag` 设置两项与 `isBroken=(第三段=="1")`）、`378 INSERTHANDCARD`（L2613-2623，teamType+cardInfo，1 起位置插入、不合牌，越界记 `SKIPPED_INSERT_INDEX_MISSING`）、`381 COUNTERCHANGE`（L2651-2656，counterDict[id]=reserveStr）、`389 ENTITYSTATUSUPDATE`（L2731-2739，status=effectNum、dead=(status==2)；效果 9 同步 status=2）。新增 `EntityRuntime.status`、`BattleRuntime.counterDict` 及 BattleState `status`/`counters[]`。状态处理器 88→**92**，总支持 **216**。新增测试覆盖 375 三种 reset、378 插入 A,A 不合牌、381 覆盖 abc→def、389 状态 2/0 与 dead 同步；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 37）：新增 4 个非空处理器：`247 CARDDECKGENERATE` / `248 CARDDECKDELETE`（L1667-1679，按 cardInfoList 长度 ±deckNum）、`310 CARDDECKNUM`（L1999-2003，deckNum=effectNum）、`330 FIGHTPARAMCHANGE`（L2090-2105，`id#offset|...` 累加 fightParams）。`BattleRuntime` 新增 `deckNum`/`fightParams`，BattleState 顶层输出 `deckNum` 与排序 `fightParams[]`；事件 `deck-num-change/deck-num-set/fight-param-change`。330 reserveStr 非法格式原子拒绝；247/248 cardInfoList 须为数组（缺省按长度 0）；310 effectNum 必填整数。状态处理器 92→**96**，总支持 **220**。新增测试覆盖 deck 3→1→7、fightParams 5#3/7#-2/5#4 得 5:7、7:-2、JSON 排序及非法 330 拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 38）：新增 6 个非空处理器：`78 SPCARDADD` / `191 ROUGESPCARDADD`（L566-579 / L1386-1399，teamType+effectNum 追加 `uid="0"` 默认牌，不合牌，事件 `hand-add-default-card`）；`188 ROUGEPOWERLIMITCHANGE` / `189 ROUGEPOWERCHANGE` / `190 ROUGECOINCHANGE`（L1368-1385，分别累加 `rougeMagicLimit/rougeMagic/rougeCoin`，事件 `rouge-ex-change`）；`272 TOWERSCORECHANGE`（L1833-1848，`indicatorDict[165] += effectNum`，事件 `indicator-change`）；`283 PLAYERFINISHERSKILLCHANGE`（L1909-1911，覆盖 `playerFinisherInfo` 对象，null 清除，事件 `player-finisher-info`）。新增 `BattleRuntime.rougeCoin/rougeMagic/rougeMagicLimit` 与可选 `playerFinisherInfo`，BattleState 顶层输出 `rougeExData{coin,magic,magicLimit}` 与 `playerFinisherInfo`。状态处理器 96→**102**，总支持 **226**。新增测试覆盖 78/191 默认牌、缺 effectNum 原子拒绝、188-190 累加、272 indicator 165 聚合、283 对象覆盖/键清除/null 清除与非法对象拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 39）：新增 6 个非空处理器：`206 MOVE` / `207 MOVEFRONT` / `208 MOVEBACK`（L1496-1560，reserveStr 按 `|` 分段、每段 `entityId#position`，position 缺省/非数字按 1，未知实体跳过；207/208 先设可选 target 的 position=effectNum，事件 `entity-position-change`）；`252 ASSISTBOSSSKILLCD`（L1699-1702，设置 `paTaCurrCd`，事件 `assist-boss-skill-cd`）；`308 CARDHEATINIT`（L1980-1986，`cardHeatValue{id,upperLimit,lowerLimit,value,changeValue}` 整项写入 `cardHeat[teamType][id]`，事件 `card-heat-init`）；`309 CARDHEATVALUECHANGE`（L1987-1998，已有 team/id 的 value 加 effectNum1，缺失 skip，事件 `card-heat-change`）。新增 `EntityRuntime.position`、`BattleRuntime.paTaCurrCd` 与 `cardHeat`，BattleState 输出实体 position、顶层 paTaCurrCd（number/null）和排序 `cardHeat[]`。状态处理器 102→**108**，总支持 **232**。新增测试覆盖位置 target/列表/默认 1/未知实体跳过、207 缺 effectNum 拒绝、252、308/309 排序与已有条目更新、非法 cardHeatValue 原子拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 40）：新增 6 个非空处理器：`134 SUMMONEDADD` / `135 SUMMONEDDELETE` / `136 SUMMONEDLEVELUP`（L1026-1073；134 按 uid 写入 summoned 的四字段，135 删除，136 对已有 uid 加 level，缺失跳过；事件 `summoned-add/summoned-del/summoned-level-up`）；`167 STORAGEINJURY`（L1275-1290，同 7 的 `updateBuff`）；`275 TEAMENERGYCHANGE`（L1860-1864，side=effectNum 仅 1/2 时累加 mySide/enemySide 能量，增量为 effectNum1，事件 `team-energy-change`）；`323 FIGHTTASKUPDATE`（L2059-2068，fightTasks 数组按 taskId 覆盖 `{taskId,status,values}`，事件 `fight-task-update`）。新增实体 `summoned` 字典、顶层 `asfdEnergy{mySide,enemySide}` 与排序 `fightTasks[]`，BattleState 输出实体 `summoned[]`。状态处理器 108→**114**，总支持 **238**。新增测试覆盖 134 新增/替换、136 level +2、135 删除/缺失跳过、167 Buff 更新与 buffDict 同步、275 side 1/2 与无效 side 忽略、323 按 taskId 更新与 JSON 排序、缺字段原子拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 41）：新增 6 个非空处理器：`384 QTEPLUGINCREATE` / `385 QTEPLUGINMAXCHANGE` / `386 QTEPLUGINUPDATE` / `387 QTEROUNDCHANGE`（L2712-2726，均调用 updateQteInfo；teamType 0/缺省→1；qteInfo=max/energies/threshold/status/realMax，缺省/null no-op；status=2 置 enteredSecondStage=true，status=1 清除；事件 `qte-info-update`）；`390 CLUEADD` / `391 CLUEDEL`（L2760-2766，cluePosition 按 team/position/uid 增删，缺失位置/uid 跳过；事件 `clue-add/clue-remove`）。新增顶层排序 `qteInfo[]`、`qteEnteredSecondStage` 与 `clueArea[]`。状态处理器 114→**120**，总支持 **244**。新增测试覆盖 QTE 连续更新/默认 teamType/第二段标记/字段替换、非整数 energies 拒绝、线索新增/同 uid 更新/删除/缺失跳过、排序与非整数 position 拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 42）：新增 6 个非空处理器：`251 PROGRESSCHANGE`（L1681-1697，buffActId 非 0 对 progressDict 条目累加、为 0 对 progress 累加，缺失条目 no-op）；`256 PROGRESSMAXCHANGE`（L1714-1740，buffActId 非 0 写 `{id,max,value=0,showId,skillId}`，为 0 时 progressMax += effectNum 并设 `fightParams[ProgressSkill=1/ProgressId=2]`）；`273 ACT174MONSTERAICARD`（L1849-1851，cardInfoList 每项加 1 起 index 保存）；`277 EMITTERENERGYCHANGE`（L1873-1877，仅已有 emitter 能量按 side 1/2 加 effectNum1）；`361 ROUGE2MUSICBALLCHANGE`（L2448-2453，队伍 rouge2MusicInfo 与全局 queueMax/musicNotes）；`376 MOVECARD`（L2574-2597，手牌 start/end 区间左/右轮换）。新增 `progress/progressMax/progressDict`、`act174EnemyCards`、`rouge2MusicByTeam/rouge2QueueMax/rouge2ServerMusicNotes`、`asfdEmitterMyEnergy/EnemyEnergy` 与对应 BattleState 输出。状态处理器 120→**126**，总支持 **250**。新增测试覆盖进度初始化/更新/空 reserveStr/缺 id 跳过、273 列表 index/清空、277 无 emitter no-op 与存在时累加、361 全局/队伍音乐、376 左/右轮换、非法载荷原子拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 43）：新增 6 个非空处理器：`265 ASSISTBOSSSKILLCHANGE`（L1785-1788，assistBossInfo 必填 currCd/cfgCd/formId 与 skills，按 powerLow 稳定排序并同步 paTaCurrCd）；`325 REMOVEMONSTERSUB`（L2070-2072，移除 targetId 匹配实体，不存在 no-op）；`345 SURVIVALHEALTHCHANGE`（L2399-2419，仅已存在 hero2Health[modelId] 累加）；`372 INITDEVICE`（L2489-2493，保存 deviceAreaInfo 并按 powers+clientPowerList 重算 showPowerList）；`374 DEVICEPOWERCHANGE`（L2561-2572，更新/追加 server power 并重算 show）；`382 DEVICEPOWERCLEAR`（L2658-2669，清 powers/clientPowerList 并重算 show）。新增 BattleState `paTaBossInfo`、`deviceArea[]`、`survivalHeroHealth[]`。状态处理器 126→**132**，总支持 **256**。新增测试覆盖 Boss 技能排序与 currCd 同步、移除 entity/不存在、生存生命累加/缺模型 no-op、设备区初始化/功率更新/追加/清零/show 重算与非法 reserveStr；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 44）：新增 3 个非空处理器：`373 DEVICESKILLINDEX`（L2536-2559，teamType 1/2，在 devices/clientDeviceList 首个 uid 匹配设备上设 index/clientIndex，事件 `device-skill-index`）；`383 DEVICESTOP`（L2671-2689，teamType 0→1，skillId 非 0 停止 devices 中每个匹配设备的首个同 skillId 技能，0 重置该设备全部技能 isStop=false，事件 `device-stop-change`）；`1002 UPDATEITEMPLAYERSKILL`（L2216-2238，teamType 1/2，reserveStr `skillId#count#cd` 更新首个匹配物品技能的 count/cd，缺失 no-op，事件 `item-skill-update`）。新增顶层 `itemSkillInfos[]`，设备区继续复用 deviceArea。状态处理器 132→**135**，总支持 **259**。新增测试覆盖 372 设备种子、373 server/client index、383 stop/restart、1002 首个匹配更新、缺队伍/设备/技能 no-op、非法 reserveStr 原子拒绝；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 45）：新增 11 个非空处理器。EntityFromInfoPayload 映射 `uid/teamType/attr.hp/currentHp` 等已建模字段，并按 entityId upsert（已存在原位替换否则追加）；`67/86/125/171/238/260/316` 使用 entity 载荷（67/86/125/171 在 version<1 按 setEffectEntitySide 规则覆盖 side；其余按 entity.teamType），事件 `entity-upsert`；`280 EMITTERCREATE` upsert emitter entity 并写 side energy/entity id；`287 EMITTERREMOVE` 按 side 移除 entity 并清空 energy/id；`293 CALLMONSTERTOSUB` upsert 并标记 isSub；`322 CLEARMONSTERSUB` 按 `#` uid 删除同 team 的 sub entity。新增 EntityRuntime.isSub、BattleState entities[].isSub 与顶层 asfdEmitterEntity{mySide,enemySide}。状态处理器 135→**146**，总支持 **270**。新增测试覆盖 7 类 entity upsert（新增/替换/无重复/字段保留）、version<1 side 覆盖、实体缺 attr.hp 原子拒绝、280/287 发射器实体与能量、293/322 子实体添加/删除；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 46）：新增 3 个非空处理器：`54 REDEALCARD`（L402-409，从 redealCardQueue 弹队首并覆盖手牌，再 CombineAdjacentCards；队列空仅合牌；顶层 `redealCards` 扩展缓存 RedealCardInfoPush 队列）；`162 FIGHTSTEP`（L1255-1262，playStepData：actType 1/3/6 递归执行嵌套 actEffect，actType 2 no-op，4/5 报 UNSUPPORTED_STEP，嵌套 162 报 UNSUPPORTED_NESTED_STEP）；`212 CHANGEROUND`（L1561-1569，每包 fieldCurRound=curRound 后 +1，所有实体 subCd=0）。新增顶层 `fieldCurRound`、`redealQueueCount` 与实体 `subCd`。**同时修正历史累计计数少计 1：Round 45 后实际 147 个处理器 / 271 个类型；Round 46 后 150 个处理器 / 274 个类型**。新增测试覆盖重发牌 FIFO/覆盖合牌/空队列合牌、嵌套步骤 1/3/6 与 actType2 no-op、嵌套 162 拒绝、fieldCurRound+1/subCd 清零；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 47）：新增 `107 CHANGEHERO`（L737-793）：version>=1 要求 entity.uid 已在实体表，先把 targetId 的 position 设为旧实体 position 并 isSub=true，再 upsert payload 实体并 isSub=false；version<1 按 targetId `0`/`-99999`/目标实体覆盖 side 并保留 isSub；entity.teamType==MySide 且有 deviceAreaInfo 时对 MySide 执行 372 设备区初始化（L789-791）。修正 372：playEffect372 调 setDeviceArea 未传 side，固定写 MySide(1) 并忽略 teamType。状态处理器 150→**151**，总支持 **275**（剩余 244/337）。新增测试覆盖 107 替换/移入 sub/设备区初始化、version<1 side 覆盖、version>=1 缺失 uid 拒绝、372 teamType=2 仍写 MySide；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 48）：新增 `EffectSupportInfo`/`ListSupportedEffects()` 与 `re1999_cli effects`（supportedCount/handlerCount/noopCount 清单，当前 275/151/124 时；详见 INTERFACE_CHANGES）。无效果行为变更。
- 2026-12-29（Round 49）：新增 `244 SPEXPOINTMAXADD`（L1640-1666）：target 存在、Buff 的规范化 `featureTypes[]` 含 `SpExPointMaxAdd` 且 `exPointType==0(Common)` 时，按 `reserveStr=maxAdd#uniqueCost` 直接设置 `expointMaxAdd`/`exSkillPointChange`，事件 `ex-point-max-set`；否则 no-op。支持 `reserveStr` 两整数格、缺失 target/功能不满足时保持状态；`EntityHasBuffFeature` 读取 Buff JSON `featureTypes[]`（原版由 buff_act 配置推导的规范化元数据）。状态处理器 151→**152**，总支持 **276**，仅剩 337。新增测试覆盖 effect5 写入 featureTypes 后 244 生效、无特性/非 Common no-op、覆盖已有值、非法 reserveStr 原子拒绝；`effects` CLI/测试更新为 276/152/124；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 51）：新增 `337 NEWCHANGEWAVE`（L2107-2117）：校验并应用可选的嵌套 `fight` 快照（缺省/null no-op）。重建实体（含 `subEntitys` 的 isSub 与 attacker 的 assistBoss/emitter/vorpalith），更新 `cardHeat/itemSkillInfos/deviceArea/qteInfo/clueArea` 与音乐、`isFinish/progress/progressMax/fightParams/progressDic/fightTasks/customData(type4)/indicators/playerFinisherInfo/assistBossInfo/energy/emitterInfo`；保存后恢复 `fieldCurRound` 与 `fightParams[18]`，手牌与 `fightVersion` 不变，事件 `fight-snapshot-update`。原版 `assistBossInfo` 使用 `cdCfg`，本实现同时接受旧夹具 `cfgCd`；快照缺 `musicInfo` 保留旧音乐。新增测试覆盖完整快照替换、实体 isSub、手牌/fieldCurRound/param18 保持、各管理器状态与排序、type4 生存生命、无 payload no-op、缺 attacker/defender 原子拒绝、缺 musicInfo 保留旧队列；白名单测试更新为 **277/153/124**。至此原版 277 个 `playEffectN`（153 个非空处理器 + 124 个显式空处理器 no-op）全部覆盖；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 52）：新增步骤 `actType=5 CHANGEWAVE`（`playStepData` L2366-2378 → `playChangeWave` L2261-2268）：顶层可选 `waveFights[]`（独立 FightWavePush 的传输归一化扩展）按 `ValidateFightSnapshot` 校验后追加到持久 `waveFightQueue`；步骤执行时 FIFO 取队首并调用与 337 相同的 `updateFightData` 映射，但快照 `curRound/param` 直接生效、不复原 `fieldCurRound`/`param18`；空队列审计 no-op，事件 `wave-change{consumed,queueBefore,queueAfter,entityCount,isFinish,fieldCurRound,progress,progressMax}`。`actType=5` 不读取 `actEffect`；效果 162 可嵌套 5（nested step effectCount=0）。BattleState 新增 `waveQueueCount`；队列跨回合持久。`actType=4 CHANGEHERO` 仍未实现。新增测试覆盖两波 FIFO、跨回合队列、空队列 no-op、非法 snapshot 原子拒绝、嵌套 162→5；Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 53）：新增步骤 `actType=4 CHANGEHERO`（`playStepData` L2366-2378 → `playChangeHero` L2270-2330）。`fromId` 缺失/查不到时事件 `hero-change{changed:false,reason:"from-missing"}` 且不改状态；to 存在且非 `"0"` 时交换位置（from=to.position，to=-1）；只处理 `actEffect[]` 中 `effectType=107` 且带 entity 的项，version≥1 按 teamType、version<1 走 setEffectEntitySide 后按 uid upsert/replace；随后 to 从活动列表移除但保留字典（`to.position=-1`），from 从 sub 移除并置普通（`isSub=false,inList=true`）。新增 `EntityRuntime.inList`；BattleState 只输出活动列表实体，`FindEntity` 仍可解析字典实体。支持实体 uid 替换与全新 uid 只进字典；事件 `hero-change` 记录位置/列表/替换结果。actType 4 的其他 effectType 原版忽略；actEffect 可省略；effect 162 可嵌套 4。更新验证：from missing 不执行 107；位置/子→普通/原地替换/新 uid/嵌套 162→4 均有测试。Debug/Release 测试与 79 项 UI 回归通过。
- 2026-12-29（Round 54）：新增 `RoundPacket.endDungeon`（仅 `isFinish=true` 接受；非结束报 `SETTLEMENT_WITHOUT_FINISH`），按 `FightResultModel:onEndDungeonPush` 校验并归一化章节/关卡/经验/星数/首通、五类 bonus 列表、dropBonus、记录更新、协助者、extraStr、totalRound；`Bonus` 必填 `materilType/materilId/quantity` 整数。`BattleRuntime.endDungeon` 可选，BattleState 输出 `endDungeon`（缺省 null）。界面结算浮层新增 `#result-settlement`：显示 EndDungeonPush 字段与分组奖励，app_state 新增结算摘要；无 endDungeon 保持通用提示。测试覆盖归一化、非结束包拒绝、坏奖励拒绝、无结算 null 与 UI 3 项断言；UI 回归 **82 passed, 0 failed**。仍未实现原版 Exp/Faith 过滤/排序/拆分/奖励补发。
- 2026-12-29（Round 55）：补强 337/换波 FightData 快照保真。`ValidateFightSnapshot` 校验 `version/maxRound/curRound/curWave/battleId/episodeId/fightActType`（可选 int）、`isRecord`（bool）、`lastChangeHeroUid`（string/int）及 `magicCircle` 对象字段（magicCircleId/round/electricLevel/electricProgress/maxElectricProgress）。`ApplyFightSnapshot` 重建活动列表时，将不在新列表中的旧实体保留为 `inList=false` 字典实体（不再直接丢弃）；更新 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`。BattleState 输出这些字段；`BattleRuntimeFromPreview` 从 stage.maxRound 初始化 maxRound；UI 结算回合上限优先用 BattleState.maxRound。`fieldCurRound/param18` 仍按 337 恢复，`fightVersion` 不变；可选单实体缺省时按 listType 保留旧活动列表、bloodPool/heatScale 等仍未建模。更新 Round51/52 测试断言（旧实体变字典实体，entities 总数为字典+活动，BattleState entities 仍只输出活动），快照后旧实体可 FindEntity 且 inList=false。Debug 测试通过。
- 2026-12-29（Round 56）：`EntityRuntime` 新增 `listType` 并在 BattleState `entities[]` 输出。FightData 快照重建实体时，normal/sub/sp/spFight 列表总是替换；playerEntity/assistBoss/emitter/vorpalith 等可选单实体仅在快照对应字段提供时替换，缺省/null 时保留旧活动实体及其 listType。107/293/CHANGEHERO 的列表变更同步维护 listType（sub/normal/none）。新增测试：手动放入 `ally-player`(player) 与 `ally-boss`(assistBoss)，快照省略两字段时两者仍 active；再提供同 uid assistBoss 快照时替换其 currentHp 且保留 playerEntity；总实体向量 8，BattleState 活动 entities 4。Debug/Release 测试、82 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 57）：新增目标候选规则 `GetTargetCandidates`（`targetLimit` 0/1/2、`logicTarget=="3"` 排除施法者、`CantSelect/CantSelectEx` 过滤、排除 sub/assistBoss/非活动；`logicTarget=="1"` 的 behavior60032 因缺 skillGroup 数据返回空/fail-closed）。`SkillRuleInfo` 从技能 `effect` 解析 targetLimit/logicTarget/behavior1..9；`CardRuleTableFromCharacterJson` 填充；`EvaluateBattleCardRules` 输出 `hand[].targetCandidates` 与 `upgrades[].targetCandidates`；`ValidateCardOpers` 对非空 PlayCard.toId 校验候选，否则 `TARGET_NOT_ALLOWED`。UI 选牌自动选择合法目标（MySide 必杀自动选 ally-1）、HUD 点击可切换合法目标、每个 PlayCard 动作保存独立 targetEntityId 并在提交时逐 op 写 toId；升级链使用 upgrade.targetCandidates。新增 C++ 测试覆盖 EnemySide/MySide/None/logicTarget3/behavior60032/CantSelect/目标校验，UI 回归新增 MySide 必杀自动目标断言与 cardRules 候选检查，总数 **83 passed, 0 failed**；Debug/Release 测试、CLI/effects/接口美术与 diff 检查通过。
- 2026-12-29（Round 58）：新增 `CostContextForCard`，从 owner 实体 Buff JSON 的规范化 `featureTypes[]` 投影 `SkillNoUseActPoint/BigSkillNoUseActPoint/NotBigSkillNoUseActPoint`；`EvaluateBattleCardRules` 对每张手牌和升级链条目按 owner 计算 `PlayActCost`，`ValidateCardOpers` 用当前牌的 owner CostContext 计算费用。新增 C++ 测试覆盖 SkillNoUseActPoint 小技能费用 1→0 且 AP=1 校验通过/playCost=0、BigSkillNoUseActPoint 仅必杀 0、NotBigSkillNoUseActPoint 仅小技能 0。Debug/Release 测试、83 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 59）：`ValidateCardOpers` 支持 PlayCard 扩展载荷：`param2` 为 param1 移除后的 1 起弃牌下标（>0 时移除并执行相邻合牌，0 作为 UI 无弃牌哨兵，越界/类型错拒绝）；`param3` 非 0 覆盖 playedCard.skillId 后用于 CanPlayCard/目标候选/PlayActCost（未知技能 INVALID_CARD_SKILL）；`cardParam1` 为字符串写入 Operation.cardParam1 透传。新增 C++ 测试覆盖弃牌使后续手牌前移（SKILL3 0 费区分）、越界拒绝、param3 费用改变、未知覆盖技能拒绝、param2=0 哨兵。UI 仍不生成这些载荷；普通 Move/Play 的相邻合牌时机边界保持既有实现。Debug/Release 测试、83 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 60）：补齐 `tryGettingHandCardsByOps` 的每步自动合牌。`ValidateCardOpers` 在 MoveCard/PlayCard（含弃牌）/MoveUniversal 后均调用 CombineAdjacentCards；`CardOperValidation.finalHand` 输出最终手牌。UI `rebuildAuthUiFromActions` 新增 combineAdjacentAuthHand，在 move/play/move-universal 后合并相邻同 uid/skill 且 rule.upgrades[0] 存在的牌，累加 energy、tempCard=false、applyUniversalUpgrade 更新规则，使后续当前手牌下标与校验器一致。新增 C++ 测试（MoveCard 3→1 得 [A2,B]；PlayCard 移除后剩 [A1,A1] 合并为 A2）与 UI 回归夹具（154 写入 [A1,B,A1]，MoveCard auth-2 -1 后 battleHand=[auth-0,auth-1] 且 auth-0 升级为 30660112）。UI 回归增至 **84 passed, 0 failed**；C++ 测试通过。
- 2026-12-29（Round 61）：337/换波快照新增队伍 `bloodPool{value,max}` 与 `heatScale{value,max,crystal}`（Validate/Apply：字段为对象时更新对应 team，缺省/null 保留旧值；BattleState 输出 `bloodPool[]/heatScale[]`）；`assistBossInfo` 新增校验并保留 `roundUseLimit/exceedUseFree/type`（整数）与 `params`（原样 JSON），（Round 62 修正：效果 265 只更新 currCd/cdCfg/formId/skills，不写这些扩展字段）。新增测试：Round51 快照设置 attacker pool3/7、heat2/6/crystal4 与 Boss 扩展字段；Round61 专门快照省略 pool/heat 时保留旧值。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 62）：修正效果 265 以严格匹配 `switchBossSkill`：仅更新 currCd/cdCfg/formId/skills，保留既有 roundUseLimit/exceedUseFree/params/type，不重置运行计数。337/换波 `updateData` 在 attacker.assistBossInfo 存在时重置 `paTaPreUsePower/paTaPreCostCd/paTaUseCardCount=0`；BattleState 新增 `paTaRuntime{preUsePower,preCostCd,useCardCount}`。新增测试：Round51 预置计数 4/2/3 后 337 快照归零；Round62 预置 paTaBossInfo 扩展字段/计数后 effect265 只改 currCd/cd/form/skills 并保持 counters 与 params/roundUseLimit/type。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 63）：337/换波 `customData` 全类型按 `FightCustomData` 规则保存：type 1/3/4/5/6/7/8/9/10 的 data 字符串 JSON 解码，type 2 及其它保留原始字符串；`BattleRuntime.customDataByType` 保存解码值，BattleState 输出 `customData[{type,data}]`；type4 的 `hero2Health` 继续投影 survivalHeroHealth。Validate 要求 data 为字符串，JSON 类型解析失败报 INVALID_FIELD 并原子拒绝。新增测试：Round51 customData type1/2/4/7 解码与输出断言；Round63 专门验证 type1 坏 JSON 原子拒绝。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 64）：补齐 `FightFieldDataMgr:buildEnemyIndicators`：defender.indicators 保存为 `enemyIndicatorDict`，BattleState 输出 `enemyIndicators[{id,num}]`（Round51 的 defender 166:2 已断言）。type7 Rouge2 customData 的 `buffId2CheckRelicMap` 非空字符串解析为 `rouge2BuffId2RelicDict` 并在 BattleState 输出；Validate 对 type7 内嵌 map 必须为字符串且为有效 JSON，否则 INVALID_FIELD 原子拒绝。Round63 测试增加坏内嵌 JSON 原子拒绝断言；Round51 type7 data 增加 buffId2CheckRelicMap 并断言解析结果。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 65）：新增三个 work-layer 效果 `333 BLOODPOOLMAXCREATE`、`334 BLOODPOOLMAXCHANGE`、`335 BLOODPOOLVALUECHANGE`（`FightStepBuilder.EffectType2FlowOrWork` L148-150；无 `playEffect333/334/335`）。`configEffect` 0=BloodPool、1=HeatScale（缺省按 0；其它值不改状态并输出 `blood-pool-config-noop`）；`effectNum` 必填 teamType 1/2；`effectNum1` 为整数增量（缺省 0）。team 不存在时建零值状态；333/334 仅 `max += effectNum1`，335 仅 `value += effectNum1`，不改 max/crystal（`FightDataBloodPool` L12-18、`FightDataHeatScale` L13-19）。支持集合变为 **280 类型 / 156 处理器 / 124 no-op**，仍覆盖原版 277 个 `playEffectN`。新增测试覆盖 BloodPool/HeatScale 的创建、上限与数值变化、未知 `configEffect=9` no-op 及 teamType=3 原子拒绝。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 66）：审计发现 138/139/140 的 `playEffectN` 为空但 `FightStepBuilder.ActEffectWorkCls` 分别映射 `FightWorkMagicCircleAdd/Delete/Update`，此前按 no-op 会漏掉术阵状态；340 无 `playEffectN`，映射 `FightWorkMagicCircleUpgrade340`。新增/修复这四个 work 层处理器：`magicCircle` 对象校验六字段；138/340 无条件以 `refreshData` 六字段覆盖（缺失字段清空）；140 仅当前 id 与 incoming id 相等时覆盖，否则 `applied=false, reason="id-mismatch"`；139 需 `reserveId` 整数/数字字符串，命中当前 id 时仅清空 `magicCircleId` 并保留其它字段。事件 `magic-circle-add/delete/update/upgrade`；139 的 `reserveId`/`magicCircle` 字段校验失败整包原子拒绝。138/139/140 从 no-op 集合移出，340 新增；支持集合变为 **281 类型 / 160 处理器 / 121 暂按 no-op**（153 非空 playEffectN + 7 work 层 + 121 暂按 no-op；原版 277 个 playEffectN 仍全部覆盖）。新增测试覆盖完整覆盖、同 id 更新、不同 id 拒绝、删除保留字段、340 无条件覆盖、BattleState 投影及非法字段/缺对象/非法 reserveId 原子拒绝。审计记录：剩余 121 个中仍有带 work 映射的 effectType 待逐项核实。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 67）：新增两个由空 `playEffectN` 接管的 work 层状态处理器。`358 CRYSTALSELECT`（`FightWorkCrystalSelect358` L7-20）需整数 `teamType` 1/2 与整数 `effectNum`；对已存在该队 heatScale 执行 `setCrystal(effectNum)` 直接覆盖 crystal，不夹值、不改 max/value、不创建缺失 heatScale；缺失时事件 `applied=false,reason="heat-scale-missing"`；事件 `heat-scale-crystal-select`。原版同步写 PlayerModel 简单属性并发送 RPC，回放器不建模客户端资料/网络写入。`388 QTETOTALDAMAGEUPDATE`（`FightWorkQTETotalDamageUpdate388` L7-11）需整数 `effectNum`，直接覆盖 `qteDataMgr.qteTotal`，不改 qteInfo；BattleState 新增顶层 `qteTotal`，事件 `qte-total-damage-update`。两项从 no-op 集合移出（121→119）；支持集合仍为 **281 类型 / 162 处理器 / 119 当前按 no-op**（153 非空 playEffectN + 9 work 层处理器 + 119 暂按 no-op）。新增测试覆盖 heatScale 晶体覆盖、缺失队伍不创建、qteTotal 更新与 BattleState 投影，以及缺 effectNum/非法 teamType 原子拒绝。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 68）：新增 8 个纯表现 work-only 支持：`198 FIGHTCOUNTER`、`341 NUODIKARANDOMATTACK`、`342 NUODIKATEAMATTACK`、`344 GETSECRETKEY`、`352 BUFFDELREASON`、`367 EMITTEREXTRADEMAGE`、`1000 EZIOBIGSKILLDAMAGE`、`1001 EZIOBIGSKILLORIGINDAMAGE`。这些类型无 `playEffectN`，原版 work `onStart` 仅空操作/float/UI 事件；引擎接受并产生 `{kind:"presentation",presentationOnly:true}` 事件，不改变 BattleState，额外字段记 `ignoredFields[]`。支持集合变为 **289 类型 / 170 处理器 / 119 当前按 no-op**（153 非空 playEffectN + 9 有状态 work 层 + 8 纯表现 work-only + 119 暂按 no-op；原版 277 个 playEffectN 仍全部覆盖）。新增测试一次包覆盖 8 个类型：事件均为 presentation/presentationOnly、实体/手牌/qteTotal/magicCircle 不变；白名单锁定 289/170/119 与 8 个 presentation 处理器。带 timeline/随机/used-card 的 work 不纳入本集合。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 69）：新增两个 work 层持久流程状态处理器。`161 BFSGSKILLSTART`（`FightWorkBFSGSkillStart` L7-13）设置 `FightModel.forceParallelSkill=true` 与 `BeiFangShaoGeUniqueSkill=true`；`158 BFSGSKILLEND`（`FightWorkBFSGSkillEnd` L7-13）将两者置 false；原版同时派发手牌可见性 UI 事件，回放器不驱动 UI。`BattleRuntime` 新增 `forceParallelSkill/bfsgUniqueSkillActive`，BattleState 顶层输出；事件 `bfsg-skill-start/end`；状态不由 FightData 快照重置。两项从 no-op 集合移出（119→117）；支持集合仍为 **289 类型 / 172 处理器 / 117 当前按 no-op**（153 非空 playEffectN + 11 有状态 work 层处理器 + 8 纯表现 work-only + 117 暂按 no-op）。新增测试：单包 161→158→161 按顺序翻转标志并断言事件/状态，跨回合 158 清除，BattleState 输出正确。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 70）：新增 work-only `318 ROUNDOFFSET`（`FightWorkRoundOffset` L7-15；无 `playEffect318`）。需整数 `effectNum`；按 `srcMaxRound=getMaxRound()=maxRound-roundOffset`、`maxRound=srcMaxRound+offset`、`setRoundOffset(offset)` 更新，故有效上限 `maxRound-roundOffset` 保持不变，只重编号原始 maxRound/offset。`BattleRuntime` 新增 `roundOffset`（默认0，独立于 `FieldMgr.maxRoundOffset`）；BattleState 输出 `roundOffset` 与 `maxRoundEffective`；`maxRound` 仍输出 FightModel 原始值。FightData 快照只更新原始 `maxRound`、不重置 `roundOffset`。事件 `round-offset`。UI 的回合上限显示与结算 `ROUND x / max` 优先使用 `maxRoundEffective`，缺失时回退 `maxRound`/stage.maxRound。新增测试：首包 offset=3、次包 offset=1 均保持有效上限不变且原始值/事件字段正确；缺 effectNum 原子拒绝。支持集合变为 **290 类型 / 173 处理器 / 117 当前按 no-op**（277 playEffectN 的 153 非空 + 7 work 接管空函数 + 117 no-op，另加 5 个 work-only 有状态类型 318/333/334/335/340 与 8 个纯表现 work-only）。Debug/Release 测试、84 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 71）：补齐 318 的 UI 端到端自动化验证（无引擎效果计数变化，仍 290/173/117）。`__re1999Test.getState()` 新增 `battleStateMaxRound/battleStateRoundOffset/battleStateMaxRoundEffective`；`ui_regression.py` 在既有流程末尾追加含 `318 effectNum=7` 的合成回放包，断言宿主/页面状态 `maxRound=base+7`、`roundOffset=7`、`maxRoundEffective=base`，且 HUD `#battle-round-max` 仍显示 `base`（证明 UI 使用有效上限而非重编号后的原始 maxRound），并保存 `14-round-offset.png`。UI 回归增至 **86 passed, 0 failed**、17 张截图；C++ Debug/Release、CLI 与接口美术检查保持通过。
- 2026-12-29（Round 72）：新增 work-only `241 NOTIFIYHEROCONTRACT`（`FightWorkNotifyBindContract` L7-11；无 `playEffect241`）。`targetId` 可选字符串/整数（缺失/null 清空 entityId）；`reserveStr` 必填字符串，按 `#` 分割并保留空段；写入 `FightModel.notifyEntityId/canContractList`；BattleState 新增 `notifyContract{entityId,candidateUids}`（未设置 null，不由 FightData 快照重置）；事件 `notify-contract-bind`。支持集合变为 **291 类型 / 174 处理器 / 117 当前按 no-op**（153 非空 playEffectN + 13 有状态 work 层处理器 + 8 纯表现 work-only + 117 暂按 no-op；277 playEffectN 中另有 7 个 work 接管空函数）。新增测试：241 绑定 `ally-1#ally-2#` 得到 3 个候选（含末尾空串）、无 targetId + 空 reserveStr 清空且得到 `[""]`、缺 reserveStr/非法 targetId 原子拒绝。Debug/Release 测试、86 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 73）：新增 5 个纯表现 work-only 支持：`222 RESISTANCES`（`FightWorkTriggerResistance` 仅 hang 特效）、`246 GUARDBREAK`（仅 buff_podun 特效/音频）、`249 DELCARDANDDAMAGE`（仅全局特效/音频）、`279 CARDDECKCLEAR`（仅派发 CardClear，`FightViewMgr:_onCardClear` 只播牌库按钮动画）、`351 REALDAMAGEKILL`（仅击杀特效/音频/等待）。它们均无 `playEffectN`、不改战斗数据模型；引擎按既有 presentation-only 分支接受并产生 `{kind:"presentation",presentationOnly:true}` 事件。支持集合变为 **296 类型 / 179 处理器 / 117 当前按 no-op**（153 非空 playEffectN + 13 有状态 work 层 + 13 纯表现 work-only + 117 暂按 no-op；原版 277 个 playEffectN 仍全部覆盖）。新增测试一次包覆盖 222/246/249/279/351，断言 5 条 presentation 事件且实体/手牌/qteTotal/magicCircle 不变；白名单锁定 296/179/117 与 13 个 presentation 处理器。Debug/Release 测试、86 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 74）：`EffectSupportInfo` 新增 `std::string kind`，`ListSupportedEffects()` 通过 `EffectKind()` 输出四类：`playEffect`（非空/由 playEffectN 实现）、`workState`（13 个 work 层有状态处理器：138/139/140/158/161/241/318/333/334/335/340/358/388）、`workPresentation`（13 个纯表现 work-only）、`noop`（117 个暂按空处理器接受）。CLI `effects` 每行新增 `kind`，顶层新增 `kindCounts{playEffect:153,workState:13,workPresentation:13,noop:117}`；`emptyHandler` 与总计数保持不变（296/179/117）。新增测试锁定四类计数与分类一致性。无新效果行为、无 UI 变更。
- 2026-12-29（Round 75）：新增 `339 CLIENTEFFECT` 为纯表现 work-only（`FightWorkClientEffect339` L7-98：`effectNum` 选择 clientEffect1..5，仅派发 DoomsdayClock/Vorpalith/Rouge2 扫描等 UI 事件、打开 LorentzCardCopyView 表现视图；`playEffect339` 不存在，不改战斗数据）。引擎按 presentation-only 分支接受，事件 `kind:"presentation",presentationOnly:true`，BattleState 不变。支持集合变为 **297 类型 / 180 处理器 / 117 当前按 no-op**；kindCounts 为 playEffect153/workState13/workPresentation14/noop117。新增测试：339 effectNum=5 targetId ally-1 被接受且实体 HP/手牌/magicCircle 不变；白名单锁定 297/180/117、153/13/14/117 与 14 个 presentation 处理器。剩余未支持 work-only 审计清单（16）：183/184（roundTempData UI）、215/218/219/220/224/304（usedCards UI 流程）、230（stress 队列消费依赖 timeline/config）、307/311（LY 派生状态/触发）、336/343/1003（timeline）、353（dice UI/temp flag）、999（config-driven trigger action）；均暂缓。Debug/Release 测试、86 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 76）：新增 `353 RANDOMDICEUSESKILL` 为纯表现 work-only（`FightWorkRandomDiceUseSkill353` 继承 `FightWorkEffectDice`，构造函数仅置 `tempMgr.douQuQuDice=true`，随后打开骰子视图等待 `OnDiceEnd`；该标志仅被 `FightDiceView` 读取）。引擎按 presentation-only 分支接受，事件 `kind:"presentation",presentationOnly:true`，BattleState 不变。支持集合变为 **298 类型 / 181 处理器 / 117 当前按 no-op**；kindCounts=playEffect153/workState13/workPresentation15/noop117。新增测试：353 被接受且实体 HP/手牌/magicCircle 不变；白名单锁定 298/181/117 与 153/13/15/117。剩余未支持 work-only 审计清单（15）：183/184、215/218/219/220/224/304、230、307/311、336/343/1003、999；其中 353 已纳入。Debug/Release 测试、86 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 77）：将 BattleState 已存在的 `entities[].guard` 接入 actor HUD：`applyBattleStateHud` 读取 `entity.guard`，非 0 时在 `.hp-num` 末尾追加 ` · G<guard>`（负值原样显示），tooltip 追加 `Guard <guard>`；不改引擎/CLI/effect 支持计数（仍 298/181/117、kindCounts 153/13/15/117）。`ui_regression.py` 新增合成包（example round0 末尾追加 `effectType=236,targetId=enemy-1,effectNum=7`），断言 enemy-1 HUD 数字含 `G7`、tooltip 含 `Guard 7`，保存 `15-guard-hud.png`。UI 回归增至 **88 passed, 0 failed**、18 张截图。
- 2026-12-29（Round 78）：新增 RoundPacket 顶层 `heroSpAttributes[]` 建模（`FightRoundData` L145-149；`FightModel:updateSpAttributeMo` L587-605；`HeroSpAttributeMO:init` L7-33）。Validate 要求数组条目为对象、`uid` 为字符串/整数、`attribute` 为对象，28 个构造字段若出现须为整数；Apply 在 fightStep 前对每个 uid 覆盖保存 `HeroSpAttributeMO` 实际复制的 24 个字段（reboundDmg/extraDmg/reuseDmg/bigSkillRate 不进入 MO），空数组不改旧状态；BattleState 输出按 uid 排序的 `heroSpAttributes[{uid,attribute}]`；事件 `hero-sp-attribute-update`。新增测试：24 字段归一化并丢弃 4 个非 MO 字段、同 uid 覆盖缺失字段清除、空数组保持、非整数属性/缺 attribute 原子拒绝。支持计数不变（298/181/117；kindCounts 153/13/15/117）。Debug/Release 测试、88 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 79）：新增 RoundPacket 顶层 `skillInfos[]`（`FightPlayerSkillInfoData` L7-12；`FightModel:_updatePlayerSkillInfo` L648-666）。Validate：可选数组，条目需对象、`skillId` 整数必填，`cd/needPower/type` 若出现须整数；Apply 在 fightStep 前，非空数组清空并重建 `clothSkillInfos`（按输入顺序，仅保留出现字段），空数组保持旧列表；事件 `cloth-skill-info-update{count}`；BattleState 输出 `clothSkillInfos[]`。新增测试：两技能按序写入、空数组保持、非空单条整体替换并省略缺省可选字段、非整数 cd/缺 skillId 原子拒绝。支持计数不变（298/181/117；kindCounts 153/13/15/117）。Debug/Release 测试、88 项 UI 回归与 CLI/effects/接口美术检查通过。
- 2026-12-29（Round 80）：新增 RoundPacket 顶层可选 `power`（`FightRoundData` L106；`FightModel:updateFightRound` L574 `self.power = roundData.power`）。Validate 出现且非 null 时须整数；Apply 在 fightStep 前出现时更新 `BattleRuntime.power`、缺失/null 保持旧值；事件 `power-set{before,after}`；BattleState 顶层输出 `power`。旧“未知顶层字段”测试改用 `unknownTopLevel`。新增测试：power=12 更新、缺省保持、后续 power=5 覆盖、非整数原子拒绝。支持计数不变（298/181/117；kindCounts 153/13/15/117）。Debug/Release 测试、88 项 UI 回归与 CLI/effects/接口美术检查通过。

## M0 请求约束与本地分支

宿主 battle_round_request 要求 stageId 和整数 round 与当前战斗一致。opers 中省略未提供的可选字段，明确指定的数字 toId 转十进制文本核对候选，不再放行任意整数。错误目标、错误类型、跨关卡、跨回合和重复提交不覆盖缓存。成功切换预览或应用回放才重置。外部回放继续使用 isFinish。独立本地 Session 只在引擎内提供，不增加现有管道命令，见 [交接](HANDOFF_M0_CORE.md)。

## M1 正式数据到 local::World（2026-12-29）

- `re1999/battle_session.hpp` 的 `local::World` 由独立适配器 `re1999/local_world.hpp/.cpp` 从 `ContentCatalog` 构建：`BuildWorldFromContent(content, stageId, partyIds)` 返回 `{ok, code, message, world}`。
- 我方总编队人数由关卡 `battle.roleNum` 决定（10805 为 4；接口同时派生 `maxPartySize` 供 UI 使用），`playerMax=3` 仅表示在场槽位；party 前 `playerMax` 名为 `listType="normal"`、position 从 1 起，其余为 `listType="sub"`、`isSub=true`、`position=0`、`inList=true`。
- 敌方总人数由 `enemyTeam.slots` 数量决定（10805 为 5），`monsterMax=3` 仅表示在场槽位；前 `monsterMax` 个按配置槽位排序后为 normal，其余为 sub 后备；全部进入 `World.battle.entities`。
- `battle.stageId`、`battle.round=1`、有效 `limit=maxRound`、`allyCapacity=playerMax`、`enemyCapacity=monsterMax`；不变量由 `local::Session` 构造继续校验。缺失/重复/非我方成员、超过 roleNum、非法 maxHp 均返回明确错误码，不构建半成品 World。
- 预览 JSON 增加 `stage.roleNum/maxPartySize`、party 成员 `reserve`、enemy 成员 `reserve`；`BuildBattlePreviewMessage` 的上限从 `playerMax` 改为 `roleNum`。旧 `BattleRuntimeFromPreview` 继续只取在场单位，避免把后备误当参战实体；本地模式不复用该预览转换。

## r89 本地模式独立接口

新增 LocalMatch::Handle，见 [本地协议](LOCAL_PROTOCOL_R89.md) 和 [附加功能分工](HANDOFF_EXTENSIONS_R89.md)。不更改 RoundPacket。宿主接线尚待实现。
