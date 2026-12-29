# Windows 实现对话状态

- 角色：Windows 实现对话
- 更新时间：2026-12-29
- 当前状态：**初版可运行**——角色/关卡接口自带美术并启动加载（`art.resources`，`origin="interface"`）、引擎/CLI + Win32/WebView2 宿主 + 关卡选择/编队/战备预览；战斗页已按 Bilibili 实战录像重排，并已接入客户端卡片前端规则投影/AP 门控、权威回放（整局/逐回合注入）、当前手牌下标修正的 `opers` 意图、MoveCard 相邻按钮/任意落点拖拽、Move/Play 时间顺序混排、Blockade 动态位置规则、宿主 `RoundRequest` 缓存、万能牌生成/清空/最大 HP 变化、`MoveUniversal(3)` 万能牌拖拽升级及升级后的本地技能/规则投影；回放支持 298 个效果类型：181 个处理器（153 个非空 playEffectN 处理器 + 13 个有状态 work 层处理器 138/139/140/158/161/241/318/333/334/335/340/358/388 + 15 个纯表现 work-only 处理器 198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001）+ 117 个当前按空处理器 no-op（原版 277 个 `playEffectN` 全部覆盖；部分空函数的 work 映射仍待审计；`effects` 清单可核对），Round 52 支持步骤 `actType=5 CHANGEWAVE`（`waveFights[]` FIFO 队列、跨回合持久、BattleState `waveQueueCount`），Round 53 支持 `actType=4 CHANGEHERO`（位置交换、107 实体替换、`inList` 活动列表/字典区分、BattleState 仅输出活动实体；`UNSUPPORTED_ACT_TYPE` 仅未知值），Round 54 支持结束包可选 `endDungeon`（EndDungeonPush 规范化投影，BattleState 输出，结算浮层按服务器字段显示星级/首通/经验/记录/分组奖励；无数据保留通用提示），Round 55 补强 337/换波 FightData 快照保真（未进新活动列表的旧实体保留为 inList=false 字典项；新增 fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid 输出，UI 结算回合上限优先读 BattleState.maxRound），Round 56 新增 `EntityRuntime.listType` 与可选单实体保留（playerEntity/assistBoss/emitter/vorpalith 缺省时保留旧活动列表，normal/sub/sp/spFight 总重建；BattleState entities[] 输出 listType），Round 57 新增客户端目标候选（targetLimit/logicTarget/60032 fail-closed/CantSelect 过滤；cardRules 输出 targetCandidates；ValidateCardOpers 非空 toId 校验 TARGET_NOT_ALLOWED；UI 每张 PlayCard 独立记录目标并自动为 MySide 必杀选 ally），Round 58 新增卡牌费用 Buff 特性投影（CostContextForCard 从 owner Buff featureTypes 读取 SkillNoUseActPoint/BigSkillNoUseActPoint/NotBigSkillNoUseActPoint，EvaluateBattleCardRules 与 ValidateCardOpers 使用每张牌 owner context），Round 59 支持 PlayCard param2/param3/cardParam1（弃牌下标/技能覆盖/记录透传；UI 未生成），Round 60 在 ValidateCardOpers 与界面 rebuild 动作重放中补齐每次 MoveCard/PlayCard/MoveUniversal 后的相邻自动合牌（finalHand 输出、UI battleHand/升级同步），Round 61 补强 337/换波快照双方 bloodPool/heatScale 与 assistBossInfo 的 roundUseLimit/exceedUseFree/params/type（缺省保留旧 pool/heat；BattleState 输出 bloodPool[]/heatScale[]），Round 62 修正 265 仅更新 currCd/cdCfg/formId/skills、不覆盖 Boss 其他配置/计数，并在 337/换波 assistBossInfo 存在时重置 paTaPreUsePower/paTaPreCostCd/paTaUseCardCount 并输出 BattleState paTaRuntime，Round 63 支持 337/换波 customData 全类型（JSON 类型解码、type2/其它原字符串、BattleState customData[]、type4 hero2Health 投影 survivalHeroHealth），Round 64 新增 defender indicators→enemyIndicatorDict/BattleState enemyIndicators[] 与 type7 buffId2CheckRelicMap→rouge2BuffId2RelicDict（嵌套 JSON 非法原子拒绝），Round 65 新增 work-layer 333/334/335（BloodPool/HeatScale 创建、上限与数值变化，不改变 crystal），Round 66 修复术阵 work 层 138/139/140 并从 no-op 移出、新增 340（`refreshData` 六字段覆盖；139 仅清 magicCircleId 保留字段、140 仅同 id 更新），Round 67 新增 work 层 358/388（358 仅对已存在 heatScale 设置 crystal；388 覆盖 qteTotal 并输出 BattleState），Round 68 新增 8 个纯表现 work-only 支持（198/341/342/344/352/367/1000/1001，仅 presentation 事件、BattleState 不变），Round 69 新增 work 层 BFSG 标志 158/161（forceParallelSkill 与 bfsgUniqueSkillActive，BattleState 输出），Round 70 新增 work-only 318 ROUNDOFFSET（按 getMaxRound() 语义重编号 maxRound/roundOffset，BattleState 输出 roundOffset/maxRoundEffective，UI 上限优先显示有效值），Round 71 为 318 回合偏移补充 UI 端到端回归（86 项、17 张截图），Round 72 新增 work-only 241 NOTIFIYHEROCONTRACT（保存 notifyContract，targetId 可选、reserveStr 按 # 分割保留空段，BattleState 输出），Round 73 追加 222/246/249/279/351 为纯表现 work-only 支持（仅 presentation 事件），Round 74 为 `effects` 清单新增 kind/kindCounts 四类机器可读分类，Round 75 追加 339 CLIENTEFFECT 为纯表现 work-only（仅客户端 UI 事件/表现视图），Round 76 追加 353 RANDOMDICEUSESKILL 为纯表现 work-only（骰子视图/tempMgr.douQuQuDice 仅 UI 使用），Round 77 将 BattleState guard 接入 actor HUD（`· G<guard>` 与 tooltip），Round 78 新增 RoundPacket 顶层 heroSpAttributes→HeroSpAttributeMO 24 字段与 BattleState 投影，Round 79 新增 RoundPacket 顶层 skillInfos→BattleState clothSkillInfos 投影（非空整体替换/空数组保持），Round 80 新增 RoundPacket 顶层 power→BattleRuntime.power（出现更新、缺失保持、事件 power-set），Round 26/27 已实现 `absorbHurtParam` 的普通护盾与团队分摊护盾扣除（Buff `actInfo` 1125）。接口美术由三份接口 JSON 的 `art.resources` 声明，引擎启动时校验路径/字节数/SHA-256 并注册；`installed-packs.json` 当前 `packs` 为空。仍无原版权威战斗求解，回放数据为合成协议夹具。
- 核心边界未变：**没有权威战斗结算**。原版客户端不包含伤害/技能求解/AI/胜负公式（仅提交 `opers`，消费服务器 `round.fightStep[]/actEffect[]/hurtInfo/aiUseCards/isFinish`），本地不伪造伤害、扣血、敌方行动或回合推进；`battleLogic.status="not-supplied"`、`phase="awaiting-battle-logic"`、`round=1`。
- 顶层 `STATUS.md` 由统筹对话维护，本对话未修改。

## 2026-12-29 目标 Round 80：power 回合字段

### 依据
- `FightRoundData:onConstructor` L106 读取 `self.power = proto.power`；`FightModel:updateFightRound` L574（以及 `updateClothSkillRound` L630）设置 `self.power = roundData.power`。
- `FightModel.power` 被主角/装备技能 UI 读取用于 `needPower` 比较（`FightGlovesSkillViewMgr`、`FightViewClothSkill` 等）；客户端不据此计算战斗伤害。

### 完成项
1. **模型**：`BattleRuntime` 新增 `std::int64_t power=0`；不随 FightData 快照重置；RoundPacket 出现 `power`（非 null）时更新、缺失/null 保持旧值（采用本引擎可选字段一致策略，原版字段缺省可能为 nil）。
2. **验证/事件**：Validate 对非 null `power` 要求整数；Apply 在 fightStep 前更新并产生 `power-set{before,after}` 事件。
3. **输出**：BattleState 顶层新增 `power`。
4. **测试**：Round80 块验证 power=12 更新/事件、BattleState 输出、缺失保持、后续 power=5 覆盖、非整数 `"12"` 返回 INVALID_FIELD 原子拒绝；旧 unknown top-level 测试改用 `unknownTopLevel`。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **88 passed, 0 failed**，18 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=298 handlers=181 noop=117；kindCounts=playEffect153/workState13/workPresentation15/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 只保存 FightModel.power 数值，不参与技能求解/费用推导/战斗结果；cloth skill 的 needPower/type 仅保存不解释。
- 缺失/null power 保持旧值；不建模 `updateClothSkillRound` 的 `version<5` 操作点覆写分支（非本字段）。
- 引擎效果支持计数不变（298/181/117）；UI 回归保持 88/18。仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 79：skillInfos 回合字段

### 依据
- `FightRoundData:onConstructor` L107-111 读取 `proto.skillInfos` → `FightPlayerSkillInfoData.New`（skillId/cd/needPower/type）。
- `FightModel:updateFightRound` L576-578：`if #roundData.skillInfos > 0 then self:_updatePlayerSkillInfo(roundData.skillInfos) end`；空数组不调用、保留旧列表。
- `FightModel:_updatePlayerSkillInfo` L648-666：清空 `_clothSkillList/_clothSkillDict`，按输入顺序对每个 info 复制 `{skillId,cd,needPower,type}` 并插入列表；同步按 skillId 写 `_clothSkillDict`；最后派发 `OnClothSkillDataUpdate`。

### 完成项
1. **模型**：`BattleRuntime` 新增 `std::vector<Json> clothSkillInfos`（按输入顺序）。
2. **验证/应用**：RoundPacket 顶层 `skillInfos` 可选数组；条目须对象、`skillId` 整数必填，cd/needPower/type 若出现须整数；非空数组在 fightStep 前整体替换列表，只保留出现的字段；空数组保持旧列表；事件 `cloth-skill-info-update{count}`。
3. **输出**：BattleState 新增 `clothSkillInfos[]`（按原输入顺序）。
4. **测试**：Round79 块验证两技能按序写入与字段、BattleState 输出、空数组保持、非空单条整体替换并省略缺省可选字段、非整数 cd / 缺 skillId 原子拒绝。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **88 passed, 0 failed**，18 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=298 handlers=181 noop=117；kindCounts=playEffect153/workState13/workPresentation15/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 只保存 cloth skill 模型字段；不驱动主角技能 UI/使用流程，不解释 cd/needPower/type 的业务含义；`_clothSkillDict` 以列表按 skillId 可重建，不在 BattleState 单独输出。
- 字段不在 FightData 快照中，跨回合持久直到下一个非空 skillInfos 覆盖。
- 引擎效果支持计数不变（298/181/117）；UI 回归保持 88/18。仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 78：heroSpAttributes 回合字段

### 依据
- `FightRoundData:onConstructor`（L145-149）读取 `proto.heroSpAttributes`，每项 `FightHeroSpAttributeInfoData.New`（uid + attribute）；`FightModel:updateFightRound` L571 调 `updateSpAttributeMo(roundData.heroSpAttributes)`。
- `FightModel:updateSpAttributeMo` L587-605：数组为空直接 return（保留旧 map）；否则对每个 uid 取/建 `HeroSpAttributeMO`，`attrMo:init(uid, attribute)`；`HeroSpAttributeMO:init` L7-33 只复制 24 个字段（revive/heal/absorb/defenseIgnore/clutch/finalAddDmg/finalDropDmg/normalSkillRate/playAddRate/playDropRate/dizzyResistances/sleepResistances/petrifiedResistances/frozenResistances/disarmResistances/forbidResistances/sealResistances/cantGetExskillResistances/delExPointResistances/stressUpResistances/controlResilience/delExPointResilience/stressUpResilience/charmResistances）。
- `FightHeroSpAttributeData` 构造字段还含 reboundDmg/extraDmg/reuseDmg/bigSkillRate，但 `HeroSpAttributeMO:init` 不复制这 4 项；本轮验证 28 个字段的类型但只持久化 24 个 MO 字段。

### 完成项
1. **模型**：`BattleRuntime` 新增 `std::map<std::string, Json> heroSpAttributes`（uid→24 字段对象）；不在 FightData 快照中重置，空数组保持旧值。
2. **验证/应用**：Validate 接受可选数组；条目须为对象、uid 字符串/整数、attribute 对象；28 个构造字段若出现须为整数。Apply 在 fightStep 之前按 uid 覆盖 24 个 MO 字段（缺失变 nil），产生 `hero-sp-attribute-update` 事件。
3. **输出**：BattleState 新增按 uid 排序的 `heroSpAttributes[{uid,attribute}]`。
4. **测试**：Round78 块验证 24 字段归一化并丢弃 reboundDmg、同 uid 覆盖清除缺失字段、空数组保持、非整数属性/缺 attribute 原子拒绝。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **88 passed, 0 failed**，18 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=298 handlers=181 noop=117；kindCounts=playEffect153/workState13/workPresentation15/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 仅建模 SP 属性模型字段；不据此计算抗性/治疗/减伤/伤害公式，不驱动战斗结果；这些字段只供状态输出。
- `heroSpAttributes` 是 RoundPacket 顶层字段，不在 FightData 快照中；uid 不校验实体存在性（沿用 HeroSpAttributeMO 按 uid 建键）。
- 引擎效果支持计数不变（298/181/117）；UI 回归保持 88/18。仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 77：Guard HUD 显示

### 依据
- 引擎自 Round 23 起在 `EntityRuntime.guard`/BattleState `entities[].guard` 维护效果 236 的直接累加值，但前端 `applyBattleStateHud` 未读取 `guard`，用户只能在 CLI/JSON 看到。
- 原版效果 236 无夹值；HUD 应原样显示当前 guard（含负值），非 0 时显示，0 保持原界面。

### 完成项
1. **前端**：`applyBattleStateHud` 读取 `entity.guard`；非 0 时在 `.hp-num` 末尾追加 ` · G<guard>`（负值如 `G-3`），tooltip 追加 `Guard <guard>`；原 HP/护盾/激情点/死亡显示保持不变。
2. **UI 回归**：`ui_regression.py` 在 RoundOffset 场景后追加合成包（example round0 末尾追加 `effectType=236,targetId=enemy-1,effectNum=7`），断言 enemy-1 HUD 数字含 `G7`、tooltip 含 `Guard 7`，保存 `15-guard-hud.png`。
3. **计数**：引擎无变化（298 类型 / 181 处理器 / 117 no-op，kindCounts 153/13/15/117）；UI 回归 86→**88**，截图 17→**18**。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`（纠正“UI 未显示 Guard”旧陈述）、`docs/INTERFACE_CHANGES.md`、`app/README.md` 与本文件。

### 验证
- UI 回归：**88 passed, 0 failed**，18 张截图（Guard 两项断言通过）；
- C++ Debug/Release 测试通过；CLI `validate`/`replay`/`effects` 退出 0，effects=298/181/117、kindCounts=153/13/15/117；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮仅将已有 guard 数值显示到 HUD 数字/tooltip，不推导 guard 的伤害/格挡公式，不改变效果 236 的无夹值语义。
- BattleState/CLI 中的 guard 仍是唯一权威投影；UI 非 0 才追加文本，不新增独立 DOM 节点。
- 仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 76：骰子界面 353 RANDOMDICEUSESKILL

### 依据
- `FightStepBuilder` 将 353 映射到 `FightWorkRandomDiceUseSkill353`；无 `playEffect353`，此前 unsupported。
- `FightWorkRandomDiceUseSkill353` 继承 `FightWorkEffectDice`，`onConstructor` 只置 `FightDataHelper.tempMgr.douQuQuDice=true`；`FightWorkEffectDice:onStart` 打开 `FightDiceView`/`FightSeasonDiceView` 并等待 `OnDiceEnd`（L7-56）；不写战斗数据模型。
- `tempMgr.douQuQuDice` 仅被 `FightDiceView` 读取（L63/74/227/240）；`FightTempDataMgr` 初始为 nil；无其他战斗逻辑消费。

### 完成项
1. `IsPresentationOnlyEffect` 14→15，加入 353；沿用 presentation-only 验证/应用（整数 effectType、额外字段 ignoredFields、事件 `kind:"presentation",presentationOnly:true`、BattleState 不变）。
2. **计数**：支持 298 = 277 playEffectN（153 非空 + 7 work 接管空函数 + 117 暂按 no-op）+ 6 仅 work 有状态（241/318/333/334/335/340）+ 15 纯表现 work-only；handler 181 = 153 + 13 有状态 work + 15 纯表现；noop 117；kindCounts=153/13/15/117。
3. **测试**：Round76 块提交 353（effectNum=1,targetId=ally-1），断言 presentation 事件且实体 HP/手牌/magicCircle 不变；白名单锁定 298/181/117、kind 153/13/15/117、presentation 处理器 15。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`；CLI effects=298/181/117，kindCounts=153/13/15/117。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **86 passed, 0 failed**，17 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=298 handlers=181 noop=117；kindCounts=playEffect153/workState13/workPresentation15/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 只接受 353 的骰子界面表现，不驱动 FightDiceView/骰子选择流程，也不持久化 tempMgr 标志。
- 剩余未支持 work-only 审计（15）：183/184、215/218/219/220/224/304、230、307/311、336/343/1003、999；均暂缓。
- 仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 75：客户端表现 339 CLIENTEFFECT

### 依据
- `FightStepBuilder.ActEffectWorkCls` 将 339 映射到 `FightWorkClientEffect339`；无 `playEffect339`。
- `FightWorkClientEffect339` L7-98 按 `effectNum` 选择 `clientEffect1..5`：1/2 派发 DoomsdayClock 事件，3 派发 TriggerVorpalithSkill，4 派发 Rouge2_ScanMusic，5 打开 LorentzCardCopyView 并隐藏 UI；无任何对 FightModel/实体/队伍数据的写入。
- 剩余 16 个未支持 work-only 的审计分类：183/184（roundTempData UI）、215/218/219/220/224/304（usedCards UI 流程）、230（stress 队列消费依赖 timeline/config）、307/311（LY 派生状态/触发）、336/343/1003（timeline）、353（dice UI/temp flag）、999（config-driven trigger action）；本轮不纳入。

### 完成项
1. `IsPresentationOnlyEffect` 数组 13→14，加入 339；沿用 presentation-only 验证/应用（仅整数 effectType、额外字段 ignoredFields、事件 `kind:"presentation",presentationOnly:true`、BattleState 不变）。
2. **计数**：支持 297 = 277 playEffectN（153 非空 + 7 work 接管空函数 + 117 暂按 no-op）+ 6 仅 work 有状态（241/318/333/334/335/340）+ 14 纯表现 work-only；handler 180 = 153 + 13 有状态 work + 14 纯表现；noop 117；kindCounts=153/13/14/117。
3. **测试**：新增 Round75 块：`effectType=339, effectNum=5, targetId=ally-1` 被接受并产生 presentation 事件，实体 HP/手牌/magicCircle 不变；白名单更新为 297/180/117、kind 计数 153/13/14/117、presentation 处理器 14。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`；CLI effects=297/180/117，kindCounts=153/13/14/117。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **86 passed, 0 failed**，17 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=297 handlers=180 noop=117；kindCounts=playEffect153/workState13/workPresentation14/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮只接受 339 的客户端表现分发，不驱动 UI 视图/事件或隐藏界面；不改 BattleState。
- timeline/used-card/roundTempData/LY/stress/dice/config-trigger 类 work 仍未建模；剩余 117 个暂按 no-op 仍有审计债。
- 仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 74：effects 清单 kind 四分类

### 依据
- 当前 `ListSupportedEffects()` 只输出 `{effectType, emptyHandler}`；296 个支持效果中混合了 playEffect 处理器、work 层有状态处理器、纯表现 work-only 处理器与暂按 no-op 接受的效果，测试和审计只能依赖外部硬编码列表。
- 需要机器可读分类，减少后续 work 层审计时的计数漂移。

### 完成项
1. **引擎 API**：`EffectSupportInfo` 新增 `std::string kind`；`ListSupportedEffects()` 通过 `EffectKind()` 生成 `playEffect` / `workState` / `workPresentation` / `noop`。
2. **分类依据**：`IsNoopEffect`（117 个暂按空处理器）→ noop；`IsPresentationOnlyEffect`（13 个）→ workPresentation；新增 `IsWorkStateEffect`（13 个：138/139/140/158/161/241/318/333/334/335/340/358/388）→ workState；其余非空处理器 → playEffect（153 个）。
3. **CLI**：`effects` 每行新增 `kind`；顶层新增 `kindCounts{playEffect:153,workState:13,workPresentation:13,noop:117}`；`supportedCount=296`、`handlerCount=179`、`noopCount=117` 不变。
4. **测试**：白名单测试新增四类计数断言 153/13/13/117，并保留 296/179/117、排序唯一与重点 effectType 断言。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md` 与本文件。

### 验证
- Debug 构建与测试通过；CLI `effects` 输出 kindCounts 153/13/13/117。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **86 passed, 0 failed**，17 张截图；CLI `validate`/`replay`/`effects` 退出 0（supported=296 handlers=179 noop=117；kindCounts=playEffect153/workState13/workPresentation13/noop117）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `kind` 是回放器实现分类，不证明原版机制完整；`workState` 只表示对应 work 层状态已建模，`workPresentation` 仅接受状态中性的表现效果，`noop` 仍不代表原版一定无状态。
- 本轮无新 effectType/行为变化，支持总数保持 296/179/117；UI 回归应保持 86/17。
- 仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 73：追加纯表现 work-only 效果

### 依据
- `FightWorkTriggerResistance` L7-24（222 RESISTANCES）仅 addHangEffect/onDone；`FightWorkEffectGuardBreak` L7-23（246 GUARDBREAK）仅 buff_podun 特效/音频；`FightWorkDelCardAndDamage` L7-27（249 DELCARDANDDAMAGE）仅全局特效/音频；`FightWorkRealDamageKill` L7-55（351 REALDAMAGEKILL）仅击杀特效/音频/等待；均不修改战斗数据。
- `FightWorkCardClear` L7-9（279 CARDDECKCLEAR）只派发 `FightEvent.CardClear`；唯一监听 `FightViewMgr:_onCardClear` L760-762 仅播放牌库按钮 `delete` 动画，不改 `deckNum`/手牌/实体。
- 这 5 个 effectType 均无 `playEffectN` 且此前 unsupported；按 Round68 的 presentation-only 分类纳入。

### 完成项
1. `IsPresentationOnlyEffect` 数组 8→13，加入 222/246/249/279/351；验证/应用沿用既有 presentation 分支（仅要求整数 effectType，额外字段记 ignoredFields，事件 `kind:"presentation",presentationOnly:true`，BattleState 不变）。
2. **计数**：支持 296 = 277 playEffectN（153 非空 + 7 work 接管空函数 + 117 暂按 no-op）+ 6 仅 work 有状态（241/318/333/334/335/340）+ 13 纯表现 work-only；handler 179 = 153 + 13 有状态 work + 13 纯表现；noop 117。
3. **测试**：新增 Round73 独立块，一包依次提交 222/246/249/279/351（附 targetId/effectNum/reserveStr），断言 5 条 presentation 事件且实体 HP/数量、手牌、qteTotal、magicCircle 不变；白名单测试更新为 296/179/117，并统计 13 个 presentation 处理器均为非空。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **86 passed, 0 failed**，17 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 296 类型 / 179 处理器 / 117 no-op，222/246/249/279/351 均为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 仅接受这些状态中性的表现效果；不实现特效/音频/UI 动画本身，不驱动任何表现层。
- 带 timeline、随机、used-card 或 LY 状态的 work（336/339/343/349、159/160、307/311 等）仍不纳入；剩余 117 个暂按 no-op 仍有待审计项。
- 仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 72：通知契约绑定 241

### 依据
- `FightStepBuilder.ActEffectWorkCls` L110 将 `NOTIFIYHEROCONTRACT`（241）映射到 `FightWorkNotifyBindContract`；无 `playEffect241`，此前 unsupported。
- `FightWorkNotifyBindContract:onStart` L7-11：`entityList = FightStrUtil.instance:getSplitCache(actEffectData.reserveStr, "#")`，再 `FightModel.instance:setNotifyContractInfo(targetId, entityList)`。
- `FightModel:setNotifyContractInfo` L851-854 直接写 `notifyEntityId = entityId`、`canContractList = entityIdList`；`FightModel:updateData` 不更新这两个字段，FightData 快照不携带。
- `FightStrUtil.split` L10-31 按分隔符循环并以 `string.sub` 保留空段（尾随 `#` 会产生末尾空字符串；空字符串产生 `[""]`）；`getSplitCache` L68-85 缓存的也是该结果。

### 完成项
1. **模型**：`BattleRuntime` 新增 `std::optional<Json> notifyContract`，内容 `{entityId, candidateUids}`；初始未设置，337/换波快照不重置；BattleState 顶层输出 `notifyContract`（未设置 null）。
2. **效果 241**：`IsSupportedEffect` 纳入；Validate 要求 `reserveStr` 必填字符串、`targetId` 可选字符串/整数；Apply 按 `#` 分割保留空段（`a#`→["a",""]、空串→[""]），targetId 缺失/null 则 entityId=null，写入 `notifyContract`；事件 `notify-contract-bind{entityId,candidateUids}`。
3. **计数**：支持 291 = 277 playEffectN（153 非空 + 7 个 work 接管空函数 + 117 暂按 no-op）+ 6 个仅 work 有状态类型（241/318/333/334/335/340）+ 8 个纯表现 work-only；handler 174 = 153 + 13 有状态 work（138/139/140/158/161/241/318/333/334/335/340/358/388）+ 8 纯表现；noop 117。
4. **测试**：Round72 块验证 241 绑定 `ally-1#ally-2#` 得到 `["ally-1","ally-2",""]`、targetId/entityId 与 BattleState `notifyContract`；第二包无 targetId + 空 reserveStr 清空 entityId 并得到 `[""]`；缺 reserveStr（MISSING_FIELD）、targetId 数组（INVALID_FIELD）均原子拒绝。白名单更新为 291/174/117。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **86 passed, 0 failed**，17 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 291 类型 / 174 处理器 / 117 no-op，241 为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 241 只保存通知/契约目标模型；不驱动 UI 目标选择，不实现 RPC 清除路径（非 effect 流程）。
- split 保留空段是原版 `FightStrUtil.split` 的行为；未做 trim/去重/实体存在性过滤。
- 仍无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具；目标保持 active。

## 2026-12-29 目标 Round 71：318 回合偏移 UI 端到端验证

### 依据
- Round70 已实现 318 状态与 `maxRoundEffective` 的 UI 显示，但原 84 项 UI 回归未覆盖该路径；需要同时验证宿主/页面状态中的原始 maxRound、roundOffset、有效上限，以及 HUD 是否真正使用有效上限。
- `ui_regression.py` 通过 CLI 命名管道驱动回放，并通过 CDP 读取真实 WebView2 DOM；适合验证 UI 不使用重编号后的 raw maxRound。

### 完成项
1. **测试 API**：`app/web/js/app.js` 的 `__re1999Test.getState()` 新增 `battleStateMaxRound`、`battleStateRoundOffset`、`battleStateMaxRoundEffective`。
2. **UI 回归场景**：`app/tools/ui_regression.py` 在既有流程末尾构造含 `{"effectType":318,"effectNum":7}` 的合成回合包并 `replay-round`：
   - 记录起始 HUD `#battle-round-max`（base）；
   - 断言 `battleStateMaxRound=base+7`、`battleStateRoundOffset=7`、`battleStateMaxRoundEffective=base`；
   - 断言回放后 HUD 仍显示 base（证明优先使用有效上限）；
   - 保存 `14-round-offset.png`。
3. **计数**：引擎支持不变（**290 类型 / 173 处理器 / 117 no-op**），无新 effectType；UI 回归 84→**86**，截图 16→**17**。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md` 与本文件。

### 验证
- UI 回归：**86 passed, 0 failed**，17 张截图（含 318 场景）；
- C++ Debug/Release 测试通过；CLI `validate`/`replay`/`effects` 退出 0，effects=290/173/117；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮仅增加测试 API 字段与自动化回归，不改变引擎状态/效果计数，也不改变 UI 的回合当前值显示逻辑（`BattleState.round` 仍未按 `roundOffset` 改写）。
- 测试包为合成协议夹具，仍无真实 `stage.10805` 权威回合包/服务；目标保持 active。

## 2026-12-29 目标 Round 70：回合偏移 318

### 依据
- `FightStepBuilder.ActEffectWorkCls` L182 将 `ROUNDOFFSET`（318）映射到 `FightWorkRoundOffset`；无 `playEffect318`，work 直接修改 `FightModel.maxRound` 与 `roundOffset`。
- `FightWorkRoundOffset:onStart` L7-15：`srcMaxRound = FightModel:getMaxRound()`；`FightModel.maxRound = srcMaxRound + effectNum`；`setRoundOffset(effectNum)`；派发 RefreshUIRound。
- `FightModel:getMaxRound()` L112-114 返回 `maxRound - roundOffset`；`setRoundOffset` L116-119 直接赋值；`FightModel:updateData` L540 只设置 `self.maxRound = fightData.maxRound`，不改 `roundOffset`，所以有效上限随快照原始 maxRound 变化而 offset 保持。

### 完成项
1. **模型**：`BattleRuntime` 新增 `roundOffset`（默认 0，区别于既有 `maxRoundOffset`/FieldMgr）；BattleState 顶层新增 `roundOffset` 与 `maxRoundEffective = maxRound - roundOffset`；`maxRound` 仍输出原始值。
2. **效果 318**：`IsSupportedEffect` 纳入；Validate 要求整数 `effectNum`；Apply 按 `effectiveBefore = maxRound - roundOffset`、`maxRound = effectiveBefore + delta`、`roundOffset = delta` 更新；事件 `round-offset` 记录前后 maxRound/roundOffset/effectiveMax。有效上限保持不变。
3. **快照交互**：337/换波快照更新原始 `maxRound`，不清 `roundOffset`（对应 FightModel:updateData）；`maxRoundOffset`（356/FieldMgr）保持独立。
4. **UI**：`applyBattleState` 与结算回合上限优先使用 `bs.maxRoundEffective`，缺失回退 `bs.maxRound`/stage.maxRound；HUD `battleRoundMax` 同步使用有效值。
5. **测试**：Round70 独立块首包 offset=3、次包 offset=1，断言原始 maxRound 与 roundOffset 按原公式变化、有效上限不变、事件字段和 BattleState 三个字段正确；缺 effectNum 返回 MISSING_FIELD 且原子拒绝。白名单更新为 290/173/117。
6. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 290 类型 / 173 处理器 / 117 no-op，318 为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 只表现原始 `maxRound/roundOffset` 重编号与有效上限；`BattleState.round` 仍为协议下一回合号，未按 roundOffset 改写当前回合显示（原版 `getCurRoundId()` 另依赖 FightModel._curRoundId）。
- `roundOffset`（FightModel）与 `maxRoundOffset`（FightFieldDataMgr，效果 356）是两个独立字段，不合并。
- 318 为 work-only 有状态效果，不计入原版 277 个 playEffectN；仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 69：BFSG 技能起止标志 158/161

### 依据
- `FightStepBuilder.ActEffectWorkCls` L70/L74 将 `BFSGSKILLEND`（158）与 `BFSGSKILLSTART`（161）映射到 `FightWorkBFSGSkillEnd/Start`；两者 `playEffect158/161` 为空函数，但 work `onStart` 直接写状态，属于 no-op 集合的审计债。
- `FightWorkBFSGSkillStart:onStart`（L7-13）：`FightWorkBFSGSkillStart.BeiFangShaoGeUniqueSkill = 1`、`FightModel.forceParallelSkill = true`、派发 `SetHandCardVisible false`。
- `FightWorkBFSGSkillEnd:onStart`（L7-13）：将上述两个标志置 false，并派发 `SetHandCardVisible false,true`。
- `FightModel:onConstructor` L44 默认 `forceParallelSkill=false`；`FightModel:updateData` 不更新该字段，FightData 快照也不携带它，因此状态跨回合保持直到 158/161 切换。

### 完成项
1. **状态模型**：`BattleRuntime` 新增 `forceParallelSkill` 与 `bfsgUniqueSkillActive`（均默认 false）；BattleState 顶层输出两个布尔字段；337/换波快照不重置。
2. **支持分类**：从 `IsNoopEffect` 移除 158/161（119→117），`IsSupportedEffect` 纳入；Validate 只要求整数 effectType；Apply 按 effectType 设置两布尔并产生 `bfsg-skill-start`/`bfsg-skill-end` 事件（含 forceParallelSkill/bfsgUniqueSkillActive）。
3. **计数**：支持仍 289；handler 172 = 153 非空 playEffectN + 11 有状态 work 层（138/139/140/158/161/333/334/335/340/358/388）+ 8 纯表现 work-only；noop 117。
4. **测试**：Round69 独立块在同一包内执行 161→158→161，断言 3 条事件顺序和标志翻转，最终 BattleState 两字段均为 true；下一包 curRound=2 执行 158，断言事件为 bfgs-skill-end 且两字段均为 false。白名单更新 289/172/117 并断言 158/161 为非空。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 289 类型 / 172 处理器 / 117 no-op，158/161 均为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮只映射 `forceParallelSkill` 与 `bfsgUniqueSkillActive` 两个布尔状态；不改变引擎的确定性顺序执行，不实现原版 work 调度器的并行播放，也不驱动手牌可见性 UI。
- 两项仍属于原版空 `playEffectN` 由 work 接管的处理器；剩余 117 个暂按 no-op 的效果仍有待审计项。
- 仍无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具；目标保持 active。

## 2026-12-29 目标 Round 68：纯表现 work-only 效果

### 依据
- Round67 后剩余 26 个“空 `playEffectN` 但仍有 `ActEffectWorkCls` 映射”的效果审计结果：多数仅做表现/日志/场景事件/空操作，少数涉及 `FightPlayCardModel`（159/160）或 timeline（336/339/343/351 等）。本轮只纳入可证不修改战斗数据模型的保守子集。
- 纳入 8 个：`198 FIGHTCOUNTER`（`FightWorkFightCounter` L7-20 仅 float 文本）、`341 NUODIKARANDOMATTACK`/`342 NUODIKATEAMATTACK`/`367 EMITTEREXTRADEMAGE`（work `onStart` 仅 `onDone(true)`）、`344 GETSECRETKEY`（float/特效/音频，L7-40）、`352 BUFFDELREASON`（派发 `OnPushBuffDeleteReason`，L7-14）、`1000 EZIOBIGSKILLDAMAGE`/`1001 EZIOBIGSKILLORIGINDAMAGE`（`onStart` 仅 `onDone(true)`；静态 helper 不由 `onStart` 调用）。
- 这些 effectType 均无 `playEffectN`，客户端 `playUndefineEffect`（L2243-2244）为空；work `onStart` 不改 `FightModel/EntityData/TeamData` 等数据模型。

### 完成项
1. **分类**：新增 `IsPresentationOnlyEffect`（8 个类型，排序数组二分匹配）；`IsSupportedEffect` 纳入；`ValidateEffect` 对它们只要求整数 `effectType` 并跳过状态 payload 校验（额外字段仍由 `CollectIgnored` 记录）；`ApplyStepArray` 在 no-op 分支前输出 `{kind:"presentation",presentationOnly:true,effectType,phase,step,effect}`，不改状态。
2. **计数**：支持 289 = 277 个 `playEffectN`（153 非空 + 5 个 work 接管空函数 + 119 暂按 no-op）+ 4 个仅 work 有状态类型 333/334/335/340 + 8 个纯表现 work-only；handler 170 = 153 非空 + 9 有状态 work + 8 纯表现 work；noop 119。
3. **测试**：新增 Round68 独立块：一个包依次提交 198/341/342/344/352/367/1000/1001（带 targetId/effectNum/reserveStr 额外载荷），断言 8 条事件均为 `presentation`、`presentationOnly=true`、effectType 顺序正确，实体 HP/数量、手牌、qteTotal、magicCircle 均不变；白名单测试更新为 289/170/119，并统计 8 个 presentation 处理器均为非空。
4. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 289 类型 / 170 处理器 / 119 no-op，8 个纯表现 work-only 均为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮只接受 state-neutral 的 8 个 work-only 表现效果，不实现 float/音频/特效展示；`presentation` 事件仅记录“权威包包含该表现效果”，不驱动 UI 动画。
- 带 timeline、随机、used-card 流程的 work（336/339/343/349/351、159/160 等）不纳入；159/160 涉及回合内表现态或 UI 模型，仍按 no-op/未建模边界保留。剩余 119 个空 `playEffectN` 仍有待审计项。
- 原版 277 个 `playEffectN` 仍全部覆盖；仍无真实 `stage.10805` 权威回合包/服务，目标保持 active。

## 2026-12-29 目标 Round 67：heatScale 晶体 358 与 qteTotal 388

### 依据
- `FightStepBuilder.ActEffectWorkCls` 将 `CRYSTALSELECT`（358）映射到 `FightWorkCrystalSelect358`、`QTETOTALDAMAGEUPDATE`（388）映射到 `FightWorkQTETotalDamageUpdate388`。两者 `playEffect358/388` 为空函数，但 work 的 `onStart` 会修改状态，属于此前 no-op 集合的审计债。
- `FightWorkCrystalSelect358` L7-20：取 `actEffectData.teamType` 与 `effectNum`，`FightDataHelper.getHeatScale(teamType)` 返回已有 heatScale 后 `data:setCrystal(crystal)`；随后写 PlayerModel 简单属性并发送 RPC。`FightDataHeatScale:setCrystal` L21-23 仅 `self.crystal = value`，无夹值/联动；`getHeatScale` L85-89 不创建缺失队伍对象。
- `FightWorkQTETotalDamageUpdate388` L7-11：`FightDataHelper.qteDataMgr:setQteTotal(effectNum)`；`FightQTEDataMgr:setQteTotal` L63-65 直接赋值，`updateData` 只更新 my/enemy qteInfo，不重置 qteTotal。

### 完成项
1. **支持分类**：`IsNoopEffect` 121→119，移除 358/388；`IsSupportedEffect` 纳入两项；它们不再按 noop 早退。
2. **状态**
   - 358：Validate 要求 `teamType` 1/2、`effectNum` 为整数；应用仅对已存在队伍 heatScale 执行 `crystal=effectNum`，不夹值、不改 max/value、不创建缺失对象；事件 `heat-scale-crystal-select`，缺失时 `applied=false/reason="heat-scale-missing"`。PlayerModel 简单属性/RPC 不建模。
   - 388：Validate 要求整数 `effectNum`；应用直接覆盖 `BattleRuntime.qteTotal`；事件 `qte-total-damage-update{qteTotal}`。
   - `BattleRuntime` 新增 `qteTotal=0`，BattleState 顶层输出 `qteTotal`；337/换波快照不更新该字段（对应原版 `FightQTEDataMgr:updateData` 不触碰 qteTotal）。
3. **计数**：281 类型 / 162 处理器 / 119 当前按 no-op = 277 个 playEffectN（153 非空函数 + 5 个 work 接管空函数 138/139/140/358/388 + 119 暂按 no-op）+ 4 个仅 work 层类型 333/334/335/340；handler 162、noop 119。
4. **测试**：Round67 块先用 333(configEffect=1,team1) 建 heatScale max4，再 358 team1 crystal2、358 team2(缺失 heatScale) 不创建、388 qteTotal=12345；断言 heatScale {value0,max4,crystal2}、qteTotal=12345、事件字段与 BattleState `qteTotal`；缺 effectNum 的 388、teamType=3 的 358 均 MISSING_FIELD 原子拒绝。白名单测试更新为 281/162/119，并断言 358/388 非空。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 281 类型 / 162 处理器 / 119 no-op，358/388 均为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 358 仅建模战斗内 heatScale.crystal；PlayerModel 的 BLELastSelectedCrystal、RPC 发送不在确定性回放范围。358 不创建缺失 heatScale。
- 388 仅建模 qteTotal 数值；不推导 QTE 结算或伤害公式。337/换波快照保持 qteTotal 原值。
- 剩余 119 个空 `playEffectN` 仍包含带 work 映射的 15/61/87 等，需继续按 `FightStepBuilder` 审计；`emptyHandler` 不是“客户端无状态变化”的证明。
- 仍无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具；目标保持 active。

## 2026-12-29 目标 Round 66：术阵 work 层 138/139/140/340

### 依据
- `FightStepBuilder.ActEffectWorkCls` L59-62 将 `MAGICCIRCLEADD`（138）、`MAGICCIRCLEDELETE`（139）、`MAGICCIRCLEUPDATE`（140）、`MAGICCIRCLEUPGRADE`（340）分别映射到 `FightWorkMagicCircleAdd/Delete/Update/Upgrade340`。`playEffect138/139/140`（`FightCalculateDataMgr.lua` L1078-1084）虽为空函数，但 `FightEffectBase:start` 仍会执行 work 的 `onStart`；此前 138/139/140 被归入 no-op，会漏掉术阵状态。
- `FightMagicCircleInfo:refreshData`（L11-18）直接复制 incoming 的六个字段：`magicCircleId/round/createUid/electricLevel/electricProgress/maxElectricProgress`；缺失字段置 nil。`FightModel:getMagicCircleInfo`（L760-763）按需创建状态对象。
- `FightWorkMagicCircleAdd` L7-13 无条件 refreshData；`FightWorkMagicCircleUpdate` L11-15 仅 id 相等时 refreshData；`FightWorkMagicCircleDelete` L11-15 取 `tonumber(reserveId)`，命中后 `deleteData` L20-26 只清空 `magicCircleId`，其它字段保留；`FightWorkMagicCircleUpgrade340` L8-12 无条件 refreshData。

### 完成项
1. **支持分类**：`IsNoopEffect` 124→121，移除 138/139/140（空 `playEffectN` 但已有真实 work 处理器）；`IsSupportedEffect` 纳入 138/139/140/340；`CollectIgnored` 记录未消费载荷；验证 138/139/140/340 的 `magicCircle` 六字段及 139 的 `reserveId`（整数/数字字符串）。138/139/140/340 均不再按 no-op 早退。
2. **状态与投影**
   - 新增 `MagicCircleIdFromJson`、`ValidateMagicCircleInfoFields`、`NormalizeMagicCircleInfoForState`；复用快照 magicCircle 字段校验。
   - 138/340：无条件用 incoming 六字段覆盖 `BattleRuntime.magicCircle`（缺失字段消失）；140：仅当当前 id 与 incoming id 相等（均缺失视为相等）时覆盖，否则不改状态并记 `id-mismatch`；139：命中当前 id 时移除 `magicCircleId` 键并保留其它字段。
   - 事件 `magic-circle-add/delete/update/upgrade`，含 applied/deleted/reason/magicCircleId/magicCircle；BattleState 的 `magicCircle` 输出更新后的对象或 null。
3. **计数**：支持 281 = 原版 277 个 `playEffectN`（153 非空处理器 + 3 个 work 接管的空函数 138/139/140 + 121 个当前按 no-op 接受）+ 4 个仅 work 层类型 333/334/335/340；handler 160、noop 121。
4. **测试**：新增 Round66 独立块：138 全字段写入 → 140 同 id 仅保留传入字段（其余清除）→ 140 不同 id `applied=false/id-mismatch` → 139 字符串 `"12"` 删除后保留 electricProgress9 → 再次删除 `deleted=false` → 340 两次无条件覆盖（id22→id23）；断言 BattleState `magicCircle`；非法 magicCircleId、340 缺 magicCircle、同包 138+非法 139 reserveId 均原子拒绝。白名单测试更新为 281/160/121。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 281 类型 / 160 处理器 / 121 no-op，138/139/140/340 均为非空处理器）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮只补齐术阵 work 层 138/139/140/340；`emptyHandler` 仅表示当前回放器按空处理器接受，不证明原版 work 层无状态。剩余 121 个空 `playEffectN` 中仍有带 `ActEffectWorkCls` 映射的效果（如 15 ADDACT、61 ROUNDEND、87 SKILLWEIGHTSELECT 等），需继续按 `FightStepBuilder` 逐项审计。
- 138/140/340 按 `FightMagicCircleInfo:refreshData` 六字段整体覆盖，不做字段合并、不校验术阵配置表、不推导电力/进度公式；139 只清 id。
- 仍无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具；目标保持 active。

## 2026-12-29 目标 Round 65：work-layer 333/334/335（BloodPool / HeatScale）

### 依据
- 原版没有 `playEffect333/334/335`；`FightStepBuilder.EffectType2FlowOrWork` L148-150 将三者映射到 work 层：`FightWorkCreateBloodPool333`、`FightWorkBloodPoolMaxChange334`、`FightWorkBloodPoolValueChange335`。此前只覆盖 `FightCalculateDataMgr.lua` 的 277 个 `playEffectN`，不能据此声称覆盖客户端全部 effect。
- 三个 work 的 `onStart`（各文件 L7-43）按 `configEffect` 分支：0=BloodPool、1=HeatScale（`FightEnum.BloodPoolConfigEffect` L1393-1396）；其它值不进入分支、不改变状态。`effectNum` 为 teamType，`effectNum1` 为增量。
- `FightTeamDataMgr:checkBloodPoolExist/checkHeatScaleExist`（L57-75）在对应 team 尚无对象时创建默认零值；`FightDataBloodPool:changeMaxValue/changeValue`（L12-18）、`FightDataHeatScale:changeMaxValue/changeValue`（L13-19）分别只对 max/value 做加法，不夹取、不联动；crystal 仅在构造/setCrystal 变化。

### 完成项
1. **支持集合**：`IsSupportedEffect` 加入 333/334/335；`CollectIgnored` 放行 `configEffect`；Validate 校验 `configEffect`（可选整数）、`effectNum`（必填 teamType 1/2）、`effectNum1`（可选整数）。
2. **应用**
   - `configEffect=0` 取 `bloodPoolByTeam[teamType]`，`configEffect=1` 取 `heatScaleByTeam[teamType]`；缺省 map entry 创建零值对象（等价 check*Exist）。
   - 333/334：`max += effectNum1`；335：`value += effectNum1`，不改 max/crystal。
   - 未知 configEffect 输出 `blood-pool-config-noop`，不改状态；事件 kind 为 `blood-pool-max-create`/`blood-pool-max-change`/`blood-pool-value-change`/`heat-scale-max-create`/`heat-scale-max-change`/`heat-scale-value-change`，携带 teamType/configEffect/delta 与变化前后字段。
3. **计数**：支持 280 = 原版 277 个 `playEffectN`（153 非空处理器 + 124 no-op）+ 3 个 work-layer 类型；handler 156、noop 124。
4. **测试**：新增 Round65 独立块：team1 BloodPool 333(+5)/334(+3)/335(-2) → `{value=-2,max=8}`；team2 HeatScale 333(+4)/334(+2)/335(+3) → `{value=3,max=6,crystal=0}`；未知 configEffect=9 无状态变化；teamType=3 报 MISSING_FIELD 且原子拒绝。白名单测试更新为 280/156/124 并断言包含 333/334/335。
5. **文档**：同步 `docs/BATTLE_ROUND_INTERFACE.md`、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 与本文件。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 返回 280 类型 / 156 处理器 / 124 no-op，含 333/334/335）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 本轮只实现三个 work-layer 效果；其余仅由 work 层处理、无 `playEffectN` 的效果仍未覆盖（例如 336 ColdSaturday 等），后续按 `FightStepBuilder.EffectType2FlowOrWork` 差集推进。
- 三个 `change*` 方法均无夹值/联动；本实现不新增公式，也不据此推导伤害或胜负。
- 仍无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具；目标保持 active。

## 2026-12-29 目标 Round 64：敌方 indicator 与 Rouge2 relic 字典

### 依据
- `FightFieldDataMgr:buildEnemyIndicators`（L56-71）：从 `fightData.defender.indicators` 建 dic（inticatorId tonumber、num），coverData 到 `self.enemyIndicatorDict`；与 attacker.indicators→indicatorDict 分开。此前 Validate 校验了 defender indicators，但 Apply 只写 indicatorDict。
- `FightCustomData:updateRouge2Data`（L42-50）：读取 type7 的 `buffId2CheckRelicMap` 字符串，非空则 cjson.decode 为 `buffId2RelicDict`；`attrFinalVal`→`rouge2AttrParamDict` 需配置名映射。
- Round63 已保存 customDataByType[7] 的 attrFinalVal 与 buffId2CheckRelicMap 原字符串，但未派生 buffId2RelicDict。

### 完成项
1. **enemy indicators**
   - ApplyFightSnapshot 改为 lambda `loadIndicators(teamData, target)`：attacker→indicatorDict，defender→enemyIndicatorDict；BattleState 新增 `enemyIndicators[{id,num}]`（按 id 排序 map 输出）。
2. **Rouge2 relic dict**
   - BattleRuntime 新增 `std::optional<Json> rouge2BuffId2RelicDict`。
   - Validate：type7 decoded object 的 `buffId2CheckRelicMap` 若存在且非 null 必须是字符串；非空字符串必须能被 Json::parse，否则 INVALID_FIELD 原子拒绝。
   - Apply：每次快照清除后从 customDataByType[7] 的该字段解析保存；BattleState 输出 `rouge2BuffId2RelicDict`（缺省 null）。
3. **测试**
   - Round51 defender indicators 166:2 → enemyIndicatorDict[166]==2，snapshot enemyIndicators size1/id166/num2。
   - Round51 type7 data 增加 `"buffId2CheckRelicMap":"{\"101\":{\"202\":3}}"` → `rouge2BuffId2RelicDict[101][202]==3`，snapshot 输出相同。
   - Round63 追加 type7 `"buffId2CheckRelicMap":"not-json"` → 337 包 INVALID_FIELD，customDataByType/rouge2BuffId2RelicDict 未写入、实体不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 337边界/顶部/变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `attrFinalVal`→`rouge2AttrParamDict` 的配置名映射（lua_rouge2_relics_attr.configDict）尚未建模，attrFinalVal 原对象仍保存在 customDataByType[7]；本轮只派生 buffId2CheckRelicMap。
- enemyIndicatorDict 只记录 defender 快照的 indicators；不推导关卡机制或胜负。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 63：337/换波 `customData` 全类型解码

### 依据
- `FightCustomData:onConstructor`（L30-36）：遍历 proto `{type,data}`，`self[v.type] = data2Json[v.type] and cjson.decode(v.data) or v.data`；`data2Json` 为 {1,3,4,5,6,7,8,9,10}，type2（WeekwalkVer2）不在集合中，保留原字符串。
- `FightCustomData:updateRouge2Data`（L42-70）还会从 type7 的 `buffId2CheckRelicMap`/`attrFinalVal` 派生内部字典；本引擎未解释这些活动字段。
- Round63 前 `ApplyFightSnapshot` 只取 `customData` 中 type4 的 `hero2Health`，其它类型未保留。

### 完成项
1. **模型**
   - `BattleRuntime.customDataByType`（map<int,Json>）保存所有 customData 类型规范化值。
2. **验证/应用**
   - `IsJsonCustomDataType`：1/3/4/5/6/7/8/9/10。
   - `ValidateFightSnapshot`：customData entry 的 `type` 必填整数、`data` 必填字符串；JSON 类型尝试解析 data，失败报 INVALID_FIELD（整包原子拒绝）。
   - `ApplyFightSnapshot`：先清空 `customDataByType/survivalHeroHealth`；按 entry 顺序对 JSON 类型解析、其它保留字符串并写入 map；随后仅从 type4 的 `hero2Health` 映射到 survivalHeroHealth（数值转换失败忽略）。
   - `BattleStateToJson` 顶层新增 `customData[{type,data}]`（按 type 排序）。
3. **测试**
   - Round51 快照 customData 扩展为 type1 `{"act183":true}`、type2 `"raw-weekwalk"`、type4 hero2Health、type7 `{"attrFinalVal":{"1":2}}`；断言 `customDataByType` 四个类型/DECODED值、BattleState customData size4 且顺序1/2/4/7、type2保持字符串、type4 hero2Health 仍生成 survivalHeroHealth。
   - 新增 Round63 独立块：type1 data=`"not-json"`，ApplyRoundPacket 返回 INVALID_FIELD，customDataByType 空、实体不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 337行/边界/顶部/变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 只保存/解码 customData 事实；不实现 type7 Rouge2 的 `buffId2CheckRelicMap`/`attrFinalVal` 派生、不实现各活动 customData 的结构化效果。
- 仅 type4 `hero2Health` 继续投影 survivalHeroHealth；其它类型只输出到 BattleState customData[]，不推导规则。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 62：PaTa 运行计数与效果 265 字段保持修正

### 依据
- `FightPaTaDataMgr:updateData`（L15-33）：仅当 attacker.assistBossInfo 非 nil 时更新 currCd/cfgCd(cdCfg)/formId/roundUseLimit/exceedUseFree/params/type，**重置 preUsePower=0/preCostCd=0/useCardCount=0**，再 updateSkill。
- `FightPaTaDataMgr:switchBossSkill`（L35-45，效果265）：仅更新 currCd/cfgCd/formId 并 updateSkill；不写 roundUseLimit/exceedUseFree/params/type，不重置 preUsePower/preCostCd/useCardCount。Round61 曾经让265写扩展字段，属于偏离。
- `FightPaTaDataMgr` 运行计数用途：preUsePower/preCostCd/useCardCount 在 `useSkill` 中累加、`onCancelOperation` 中清零；BattleState 投影只记录当前值，不推导费用/冷却。

### 完成项
1. **修正 effect 265**
   - Validation 继续接受 cdCfg（兼容 cfgCd）与可选扩展字段。
   - Apply 只在已有 `paTaBossInfo` 上覆盖 currCd/cdCfg/cfgCd/formId/skills；若原本没有 paTaBossInfo，则以 roundUseLimit/exceedUseFree/type=0、params=null 为基底。保留 roundUseLimit/exceedUseFree/type/params 与全部计数。
2. **PaTa 计数**
   - `BattleRuntime` 新增 paTaPreUsePower/paTaPreCostCd/paTaUseCardCount，默认0。
   - `ApplyFightSnapshot`（337/换波）在 attacker.assistBossInfo 对象分支将三项重置0；assistBossInfo 缺失时仍按原版早退，计数与 Boss 状态保留。
   - `BattleStateToJson` 新增 `paTaRuntime{preUsePower,preCostCd,useCardCount}`。
3. **测试**
   - Round51 快照预置 paTaPreUsePower=4/preCostCd=2/useCardCount=3，执行337后断言三项均0。
   - 新增 Round62 块：预置 paTaBossInfo roundUseLimit=2/exceedUseFree=1/type=3/params[5] 与计数 5/2/1；effect265 payload 携 roundUseLimit=99/exceedUseFree=99/type=99/params[9]，断言只更新 currCd=4/cdCfg=7/formId=2/skills（20,10），roundUseLimit 等仍为旧值，计数仍5/2/1；BattleState paTaRuntime 输出一致。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 265 行、337边界/映射、顶部/变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步，并修正 Round61 对265的误述。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `preUsePower/preCostCd/useCardCount` 仅在快照 updateData 时重置，不建模 `useSkill/onCancelOperation` 的本地累加/清零（这些由 RoundPacket 事件或 UI 操作外部驱动）；`params` 原样保存不解释。
- 仍不建模 customData 其他类型；仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 61：337/换波快照的队伍池与助理 Boss 扩展字段

### 依据
- `FightTeamDataMgr:refreshTeamDataByProto`（L36-55）：`bloodPool`/`heatScale` 仅在 teamData 字段非 nil 时 `coverData`，缺省时旧值保留；`FightDataBloodPool`（L7-9）value/max；`FightDataHeatScale`（L7-11）value/max/crystal。
- `FightAssistBossInfoData`（L14-20）：currCd/cdCfg/formId/roundUseLimit/exceedUseFree/params/type；`FightPaTaDataMgr:updateData` 赋值并在每次更新重置 preUsePower/preCostCd/useCardCount=0、更新技能。
- 原版 `FightTeamDataMgr` 对 `cardHeat/.../qteInfo/clueArea` 无条件覆盖，但对 bloodPool/heatScale 是条件覆盖；Round 61 按该差异实现。

### 完成项
1. **模型/状态**
   - 新增 `BloodPoolState{value,max}`、`HeatScaleState{value,max,crystal}`；`BattleRuntime` 新增 `bloodPoolByTeam`、`heatScaleByTeam`（按 team 1/2）。
   - `BattleStateToJson` 顶层新增 `bloodPool[{teamType,value,max}]`、`heatScale[{teamType,value,max,crystal}]`。
2. **337/换波快照**
   - `ValidateFightSnapshot`：team `bloodPool/heatScale` 若为非 null 必须为 object，value/max(/crystal) 可选 int；assistBossInfo 新增可选 int `roundUseLimit/exceedUseFree/type`，params 原样接受。
   - `ApplyFightSnapshot`：仅在 team 字段为 object 时更新对应 pool/heat；缺省/null 保留旧值；`paTaBossInfo` 保存 roundUseLimit/exceedUseFree/type/params（params 缺省 null）。
   - 效果 265 同步：接受原版 `cdCfg`（兼容旧 `cfgCd`）并写 cdCfg/cfgCd、roundUseLimit/exceedUseFree/type/params；paTaCurrCd 仍取 currCd。
3. **测试**
   - Round51 快照：attacker bloodPool=3/7、heatScale=2/6/crystal4；defender bloodPool=0/4；Boss roundUseLimit=2/exceedUseFree=1/type=3/params[1,2]；断言 BattleRuntime map、paTaBossInfo 与 BattleState 数组。
   - Round61 专门块：首份快照有 attacker bloodPool/heatScale；第二份快照删掉两字段并更新 progress=4：断言 pool/heat 旧值保留、progress 更新。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 337 边界/顶部/变更记录，`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **84 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- PaTa 的 preUsePower/preCostCd/useCardCount 运行计数尚未建模；参数 params 原样保存但不解释。
- 仍不建模 customData 其他类型；337 其他边界（如 fightVersion 不随快照、未建模字段）保持既有说明。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 60：每次本地卡牌操作后的自动合牌

### 依据
- `FightCardModel:tryGettingHandCardsByOps`（L339-418）：MoveCard、PlayCard、MoveUniversal 每个分支末尾执行 `getCombineIndexOnce(cards, ...)` 的 while 合牌循环；普通条件由 `FightCardDataHelper.canCombineCard`（同技能/同 owner、非万能/特殊/Lorenz、非 big（SKILL3 例外）、`nextSkillId != 0`）决定，`combineTwoCard` 目标升级并累加 energy。
- 此前 `ValidateCardOpers` 仅在 PlayCard param2 弃牌分支调用 CombineAdjacentCards；界面 `rebuildAuthUiFromActions` 只在 MoveUniversal 通过 applyUniversalUpgrade 处理，不在普通 Move/Play 后合牌，导致存在相邻可合牌时 UI 后续当前手牌下标与校验器不一致。

### 完成项
1. **Engine**
   - `ValidateCardOpers`：MoveCard 重排后调用 `CombineAdjacentCards(hand, cardRules)`；PlayCard（含 param2 弃牌）后在分支末尾统一调用；MoveUniversal 已有调用。`CardOperValidation` 新增 `std::vector<CardState> finalHand`，成功时输出最终手牌（含自动合牌）。
   - 测试 Round60：
     - `[A1,B,A1]` MoveCard(3→1) 后 finalHand 为 `[A2,B]`（skillId 30660112/30660121，size 2）。
     - `[A1,A1,A1]` PlayCard(1) 后 finalHand 为单个 `[A2]`（30660112）。
2. **UI**
   - 新增 `combineAdjacentAuthHand(hand, byId)`：相邻同 uid/skill、非万能、`rule.upgrades[0]` 存在时，目标 energy 累加被合并牌、tempCard=false、`applyUniversalUpgrade(target)` 更新技能名/品阶/动画提示/规则并移除被合并牌；循环至无相邻组合。
   - `rebuildAuthUiFromActions` 的 move / play / move-universal 分支后调用该函数；后续动作按合并后的当前手牌重算下标，保持与 ValidateCardOpers 一致。
   - UI 回归新增夹具：effect154 写入 `[A1,B,A1]`，重放后用 `ui move-card auth-2 -1`，断言 `battleHand=["auth-0","auth-1"]` 且 auth-0 title 含“技能 30660112”；总数 84。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §3.10、顶部状态、Round60 变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-card-rules.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- UI 回归 **84 passed, 0 failed**，16 张截图；新增自动合牌断言通过。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- UI 合牌条件使用 cardRules 的 nextSkillId/upgrades 投影；JS 未读取实体技能表做 big/SKILL3/Lorenz 二次判断（依赖 cardRules 已投影的可升级链）。
- UI 仍不生成带 param2/param3/cardParam1 的载荷；原有普通 PlayCard 的当前手牌语义和万能牌升级链保持。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 59：PlayCard `param2/param3/cardParam1` 载荷

### 依据
- `FightViewHandCard:buildPlayHandCardFlow`（L869-913）：param3 非 0 时先覆盖 `cardInfoMO.skillId`，再创建 `FightBeginRoundOp:playCard(..., param2, param3, cardParam1)`；因而 param3 参与之后的 CanPlayCard、目标、费用。
- `FightCardModel:tryGettingHandCardsByOps`（L339-418）：PlayCard 先移除 `cards[param1]`，若 param2 存在则弃牌（移除 `cards[param2]`）并在 discard 分支执行 `getCombineIndexOnce` 合牌循环；`op.params` 未定义（nil ~= 0 为真），UI `FightCardDiscardAfterPlay` 仅在实际选择弃牌时写 op.param2，0 作为未选择哨兵。
- `FightViewPlayCard`（L439-441）：`cardParam1` 仅用于 LorenzRecordSkillDepend/Id 记录，不影响本地手牌/费用/目标模拟。

### 完成项
1. **ValidateCardOpers**
   - 允许 PlayCard 的 `param2`（非负整数）：0 为无弃牌哨兵；>0 时在 param1 移除后的当前手牌删除 `param2` 位置，并调用 CombineAdjacentCards；越界 HAND_INDEX_OUT_OF_RANGE，类型错 INVALID_FIELD。
   - 允许 `param3`（非负整数）：非 0 时复制 playedCard 并覆盖 skillId；若未知技能 INVALID_CARD_SKILL；之后 CanPlayCard、目标候选、PlayActCost 全部使用覆盖后技能，原 param1 位置手牌在操作后移除。
   - 允许 `cardParam1` 字符串：写入 Operation.cardParam1 透传；不参与费用/目标/手牌判定。格式按原版 `<skillId>#<entityUid>`，引擎仅校验字符串。
   - 旧“param2/param3/cardParam1 全部 UNSUPPORTED_OPER_PAYLOAD”的测试改为 param2 类型错误的 INVALID_FIELD 断言。
2. **测试（Round 59 块）**
   - 手牌 `[A,B(SKILL3 0费),C]`：PlayCard(1,param2=1) 后手牌变 `[C]`；再 PlayCard(1) 成功且总 playCost=2（若未弃牌 B 会留下且 cost=1，用于证明弃牌确实生效）。
   - 手牌 `[A]` + PlayCard param2=1：param1 移除后越界，报 HAND_INDEX_OUT_OF_RANGE。
   - ally-1 带 NotBigSkillNoUseActPoint：A 小技能 cost0；param3=30660131 覆盖为 big 必杀后 cost1，且 cardParam1 字符串被接受；param3=999999 报 INVALID_CARD_SKILL。
   - param2=0：不弃牌，后续 PlayCard(1) 仍可打出 0 费 SKILL3 B，总 playCost=1。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §3.9、顶部状态、Round59 变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-card-rules.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **83 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 原版 `tryGettingHandCardsByOps` 每次操作末尾都会合牌；本实现只在 PlayCard param2>0 弃牌分支调用 CombineAdjacentCards，普通 Move/Play 的合牌时机保持既有实现。
- UI 仍不生成 param2/param3/cardParam1，本轮只补齐 ValidateCardOpers/宿主校验；Lorenz 记录的实际使用、UI 弃牌选择器/变牌选择器未实现。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 58：卡牌费用 Buff 特性 CostContext 投影

### 依据
- `FightCardDataHelper.playActCost`（L105-128；Lua 对应 L517/L541/L591）：基础费用分支后按 `SkillNoUseActPoint`（小技能通用）、`BigSkillNoUseActPoint`（仅 `isBigSkill`）、`NotBigSkillNoUseActPoint`（仅非 big）将费用置 0；技能表缺失时 big/non-big 不参与。
- `FightEnum`：`BuffFeature.SkillNoUseActPoint="SkillNoUseActPoint"`、`BuffType_BigSkillNoUseActPoint="BigSkillNoUseActPoint"`、`BuffType_NotBigSkillNoUseActPoint="NotBigSkillNoUseActPoint"`。
- 现有引擎的 `EvaluateBattleCardRules` / `ValidateCardOpers` 使用空 `CostContext`，因此 Buff 减费特性未反映在 cardRules 的 playCost 和本机校验中。

### 完成项
1. **Engine**
   - 新增 `CostContextForCard(state, card)`：从 `state.entities` 中 `card.uid` 对应 owner 的 Buff 原始对象 `featureTypes[]` 投影三个 feature（`EntityHasBuffFeature`）；无 owner/无 featureTypes 全部 false。
   - `EvaluateBattleCardRules`：每张手牌按 owner 计算 `CostContext`，`PlayActCost` 使用该 context；升级链 `up.*.playCost` 沿用同一 owner context，但 `PlayActCost` 内按升级后技能的 `isBigSkill` 分支。
   - `ValidateCardOpers`：PlayCard 模拟创建 Operation 时传当前牌 owner context，因此 `playCost`/`effectiveCost`/AP 门控按 Buff 特性计算；MoveCard 费用不变。
2. **测试（Round 58 块）**
   - 给 ally-1 Buff `featureTypes=["SkillNoUseActPoint"]`，小技能 30660111 的 `playCost=0`；AP=1 时 `[{operType:2,param1:1}]` 校验 ok、`playCost=0`。
   - `BigSkillNoUseActPoint`：小技能 30660111 仍 1，必杀 30660131 为 0。
   - `NotBigSkillNoUseActPoint`：小技能为 0，必杀为 1。
   - Debug 测试通过；无 effectType 计数变化。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §3.8、顶部状态、Round58 变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-card-rules.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建/测试通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`；UI 回归 **83 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `FightBuffHelper.simulateBuffList`/`canUseCardSkill` 的临时 Buff 模拟仍未建模；费用特性依赖 Buff JSON 的 `featureTypes[]` 规范化元数据，缺失按无特性。
- 仅影响卡牌 `playCost`/`playCost` 累计与 AP 门控；不推导伤害、Buff 数值、技能目标或权威结果。仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 57：客户端目标候选与 PlayCard `toId` 校验

### 依据
- `FightHelper.getTargetLimits(side, skillId, fromId)`（L503-562）：MySide 调用时 oppo=EnemySide；`getSideEntitys(side,false)`（L342-355）取 entityDic 中同 side、非 NPC、非 assistBoss、非 act191Boss、非 sub 的实体。`TargetLimit`: 0=None（空）、1=EnemySide、2=MySide、其它 fallback=EnemySide。logicTarget=="3" 从列表剔除 fromId；logicTarget=="1" 遍历 behavior1..9，遇到 `60032#` 时按实体 skillGroup1/2 是否为空过滤。
- `FightSkillTargetView`（L41-63）在候选上再过滤 entityType==3、Buff feature CantSelect/CantSelectEx、RoleDuDuGu 章节例外。`FightOperationItemData:getTarget`（L174-186）优先用传入 targetEntityId，否则 curSelectEntityId/首个候选。

### 完成项
1. **Engine / rules**
   - `SkillRuleInfo` 新增 `targetLimit`、`logicTarget`、`hasBehavior60032`；`CardRuleTableFromCharacterJson` 从 skills[].effect 读取 targetLimit/logicTarget，并扫描 behavior1..9 的 `60032#`。
   - 新增 `GetTargetCandidates(state, cardRules, skillId, fromId)`：只取 `inList=true`、非 sub、非 assistBoss；targetLimit=2→ally，否则 enemy（含缺失技能 fallback）；targetLimit=0 返回空；logicTarget=="3" 剔除 fromId；Buff 规范化 `featureTypes[]` 含 CantSelect/CantSelectEx 时剔除；logicTarget=="1" 且 hasBehavior60032 因 EntityRuntime 未存 skillGroup1/2 返回空（fail-closed）。
   - `UniversalUpgradeRule`/`BattleCardRuleEntry` 新增 `targetCandidates`；`EvaluateBattleCardRules` 为当前 skillId 与每个升级链条目输出候选；`BattleCardRulesToJson` 输出 `hand[].targetCandidates`、`upgrades[].targetCandidates`。
   - `ValidateCardOpers` 对 PlayCard 的非空 toId 校验是否在当前技能候选列表，否则报 `TARGET_NOT_ALLOWED`；空 toId 允许。
2. **UI**
   - `targetCandidatesForCard`/`chooseTargetForCard`：选牌时若当前 target 不在候选则取候选首个，无候选返回 null（toId 省略）。
   - `selectBattleCard` 将 `{kind:"play",cardId,targetEntityId}` 写入动作日志；`rebuildAuthUiFromActions` 按当前牌（含升级后）候选重算每步 target，localOpers 每项携带自己的 `toId`。
   - `submitBattleActions` 改为每个 PlayCard op 写自己的 `op.toId`；全局 target 仅用于尚未选牌的预选。
   - HUD 点击从 `.actor-hud.enemy` 放宽为任意 `.actor-hud`；若已有出牌动作，则点击目标更新所有候选包含该目标的已选 PlayCard 动作，否则报错拒绝；`updateTargetHud` 可高亮 ally 目标。
   - `applyUniversalUpgrade` 同步 `targetCandidates` 从 upgrade 投影（升级后目标规则随之更新）。
3. **测试**
   - C++ Round57 块：30660111 EnemySide 候选为 enemy-1..3（不含 ally-1）；30660131 MySide 必杀候选为 ally-1；custom rule 验证 logicTarget=3 排除自己、targetLimit=0 空、60032 返回空；enemy-2 带 CantSelect featureTypes 被过滤；ValidateCardOpers 对合法 enemy-1 通过、对 ally-1 报 TARGET_NOT_ALLOWED；MySide 必杀接受 ally-1、拒绝 enemy-1。
   - 既有卡牌规则夹具补上 ally-1/enemy-2 实体（此前无实体但带 toId，目标规则会拒绝）；全套 C++ 测试通过。
   - `ui_regression.py`：AP=1 的 cardRules 检查新增 targetCandidates 断言；末尾新增 MySide 必杀 30660131 重放后选 auth-0 自动 target=ally-1 断言；UI 回归 **83 passed, 0 failed**。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §3.7、§8.1、错误表 TARGET_NOT_ALLOWED、§10 映射、Round57 变更记录；`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-card-rules.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- UI 回归 **83 passed, 0 failed**（首轮 2 项失败因 HUD 只更新最近一张牌，已改为更新所有候选含该目标的已选动作后通过）。
- Release 构建退出 0；Release `re1999_tests.exe`：`All engine/content tests passed.`。
- CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `getSideEntitys` 不过滤 dead，因此候选也不因 dead 排除；entityType==3、RoleDuDuGu 章节例外未建模。
- CantSelect/CantSelectEx 依赖 Buff JSON `featureTypes[]` 规范化元数据；缺失即按无特性（不排除）。
- behavior60032 需要 skillGroup1/2 数据，当前无字段故返回空候选 fail-closed；空 toId 仍允许，原版 getTarget 的优先级（targetEntityId→curSelectEntityId→首候选）未在引擎自动补全。
- 仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 56：`listType` 与快照可选单实体保留

### 依据
- `FightEntityDataMgr:updateData`（L419-456）：
  - `entitys/subEntitys/spEntitys/spFightEntities` 调 `initEntityListByProto`，每轮无条件清空并重建活动 side list；
  - `playerEntity`、attacker.`assistBoss`、`emitter`、`vorpalith` 仅在 proto 字段非 nil 时调 `initOneEntityListByProto`；字段缺省时旧活动列表保留。
- `getOriginListById` 只在活动列表中找实体；`getById` 读 entityDataDic，仍能查到非活动实体（Round55 已用 inList 建模）。

### 完成项
1. **模型**
   - `EntityRuntime` 新增 `std::string listType="normal"`：取值 `player/normal/sub/sp/spFight/assistBoss/emitter/vorpalith/none`。
   - `BattleStateToJson` 的 `entities[]` 输出 `listType`（仍只输出 `inList=true` 实体）。
2. **快照应用**
   - `ApplyFightSnapshot` 的 `appendEntity` 接收 listType；attacker/defender 按原版列表键映射：playerEntity→player，entitys→normal，subEntitys→sub，spEntitys→sp，spFightEntities→spFight，assistBoss→assistBoss，emitter→emitter，vorpalith→vorpalith；`sub` 同时 isSub=true。
   - 合并旧实体时新增 `optionalListPreserved(oldEntity)`：
     - 仅当旧实体 `inList=true` 且 listType 为 player/assistBoss/emitter/vorpalith，并且对应 team 的 proto 可选字段缺失/null 时，保持旧实体活动与原 listType；
     - 其它旧活动实体（normal/sub/sp/spFight 或提供的可选字段已出现但 uid 不同）转 `inList=false,isSub=false` 字典实体；
     - 新快照实体按当前 payload 覆盖同 uid 条目。
3. **其他列表维护**
   - 效果 107：target 移入 sub（`listType="sub",inList=true,isSub=true`），payload 进 normal（`listType="normal",inList=true`）；version<1 保留原 listType。
   - 效果 293：sub 实体 `listType="sub",inList=true`。
   - CHANGEHERO：已有 uid 替换时保留原 listType；全新 uid→listType="none",inList=false；from 最终→listType="normal",isSub=false,inList=true。
4. **测试（Round 56 块）**
   - initial 手动加入 `ally-player`(listType=player,inList=true) 与 `ally-boss`(listType=assistBoss,inList=true)。
   - 第一份 337 快照只列 attacker/defender 的普通 entitys（ally-snap/enemy-snap），省略 playerEntity/assistBoss：旧 normal ally-1/enemy1..3 转字典 inactive；player/assistBoss 仍 active；总实体向量 8、BattleState entities 4（ally-snap/enemy-snap/ally-player/ally-boss）。
   - 第二份快照提供同 uid assistBoss（HP 1500/current 1200）：assistBoss 仍 active、listType 仍 assistBoss、currentHp 更新；player 仍 active；ally-snap/enemy-snap 仍在快照 entitys 中继续 active；总实体仍 8。
   - Round51 337 断言新增活动实体 listType（ally-new=player、ally-sub=sub、enemy-new=normal）。
5. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 337 行/边界/Round56 说明/变更记录，`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步。

### 验证
- Debug 构建退出 0；`re1999_tests.exe`：`All engine/content tests passed.`。
- Release 构建与测试通过；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归：**82 passed, 0 failed**，16 张截图；CLI `validate`/`replay`/`effects` 退出 0（effects 仍 277/153/124）；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 其它效果对实体列表的增删仍按既有实现；本轮只在快照重建与 107/293/CHANGEHERO 中维护 listType。sp/spFight/player/assistBoss/emitter/vorpalith 在其它效果中的新增/移除未逐项建模。
- 可选单实体“字段存在但值非对象”由 ValidateFightSnapshot 按既有规则校验（非 null 必须是对象/实体载荷）；缺省与 null 都视为保留旧活动列表。
- 仍不建模 bloodPool/heatScale、assistBossInfo 的其余字段、customData 非 type4；仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 55：337/换波 FightData 字段与字典实体保真

### 依据
- `FightFieldDataMgr:updateData`（L15-37）更新 `version/fightActType/curRound/maxRound/curWave/battleId/magicCircle/isRecord/episodeId/lastChangeHeroUid`；`FightMagicCircleInfoData`（L7-14）字段为 magicCircleId/round/createUid/electricLevel/electricProgress/maxElectricProgress。
- `FightEntityDataMgr:updateData`（L419-456）按 proto 清空/重建活动 side list，但 `entityDataDic` 中的旧实体不会因未进入新列表而删除；`getById` 仍可查，`getOriginListById` 不再找到。`FightDataUtil.coverData` 对 nil 的 `magicCircle` 会赋 nil（清除）。
- 原版 `playEffect337` 只恢复 `fieldCurRound/param[18]`；其余 fieldMgr 字段按快照值保留。`fightVersion` 对应 FightModel._version，和 FightFieldDataMgr.version 是不同字段。

### 完成项
1. **实体模型/状态**
   - `BattleRuntime` 新增 `fieldVersion/maxRound/curWave/battleId/fightActType`（默认 Normal=1）/`isRecord/episodeId/lastChangeHeroUid(optional<string>)/magicCircle(optional<Json>)`。
   - `BattleRuntimeFromPreview` 用 `preview.stage.maxRound` 初始化 `maxRound`。
   - `BattleStateToJson` 新增输出 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`（magicCircle/lastChangeHeroUid 缺省 null）；既有 `fieldCurRound/progress/...` 不变。
2. **验证**
   - `ValidateFightSnapshot` 校验可选 int：version/maxRound/curRound/curWave/battleId/episodeId/fightActType；可选 bool：isRecord；lastChangeHeroUid 为 string/int；magicCircle 为 object/null，其中 magicCircleId/round/electricLevel/electricProgress/maxElectricProgress 可选 int、createUid string/int。
3. **应用**
   - `ApplyFightSnapshot` 重建活动 `nextEntities` 后，遍历旧 `work.entities`：id 未出现在新列表的旧实体保留为 `inList=false,isSub=false` 的字典实体（其数据原样保留）；`FindEntity` 返回字典实体，BattleState 跳过非活动实体。活动列表实体仍使用快照的新数据。
   - 更新上述 fieldMgr 字段：version→fieldVersion、maxRound、curWave、battleId、episodeId、isRecord、fightActType（缺失→1）、lastChangeHeroUid（缺失→null）、magicCircle（缺失→null）；337 仍保存/恢复 fieldCurRound 与 param18，换波仍按快照直接写 curRound。
   - `fightVersion` 保持不变（FightModel._version 语义）。
4. **界面**
   - `applyBattleStateChrome` 计算 `maxRound = bs.maxRound || state.battle?.stage?.maxRound || "?"`，resultSub/resultSummary 改用该值；其余结算/endDungeon 界面不变。
5. **测试**
   - Round51 快照测试新增 version/maxRound/curWave/battleId/fightActType/isRecord/episodeId/lastChangeHeroUid/magicCircle 输入与断言；快照后总实体向量 8（4 新活动 + 4 旧字典），`findEntity(ally-1/enemy-1)` 仍非空且 `inList=false`，BattleState entities 仍为 4，fieldCurRound=1/param18=99 保持。
   - Round52 换波测试更新为：Round1 总实体 6（4 旧字典+2 新活动），Round2 总实体 8（前 6 中 2 新波变字典+2 新活动），Round3 空队列不变；活动实体按当前快照重建；无效快照仍原子拒绝。
   - Debug 与 Release 构建均通过；两配置 `re1999_tests.exe`：`All engine/content tests passed.`。

### 验证
- Debug / Release 构建退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay`/`effects` 退出 0；effects 仍 277/153/124。
- UI 回归：**82 passed, 0 failed**，16 张截图；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 可选单实体（playerEntity/assistBoss/emitter/vorpalith）未出现在快照时，仍不能按原版 listType 保留其旧活动列表；本实现对未列入新列表的旧实体一律转 `inList=false` 字典项，权威包应提供完整活动列表。
- 仍不建模 `bloodPool/heatScale`、`assistBossInfo` 的 `roundUseLimit/exceedUseFree/params/type`、`customData` 仅 type4 `hero2Health`；这些未建模字段不因快照而更新。
- `fightVersion`（FightModel._version）不随快照变；`BattleState.fieldVersion` 才对应 FightFieldDataMgr.version。
- `fieldCurRound/param18` 的 337 恢复与换波直接写入保持原实现；`state.round` 仍由 RoundPacket 包序推进。仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 54：可选 `endDungeon` / EndDungeonPush 结算投影

### 依据
- 原版结算数据不来自关卡静态奖励表，而是服务器 `EndDungeonPush`。`FightResultModel:onEndDungeonPush`（L7-41）读取 `chapterId/episodeId/playerExp/star/firstPass`、五类 bonus 数组、`dropBonus`、记录更新字段、协助者/extraStr/totalRound。
- `FightResultModel._addMaterialDatasToList`（L239-248）与 `_addExp`（L214-220）读取每项 `materilType/materilId/quantity`；`_initCommonDropBonus`/`_initFirstBonus`/`_initNormalBonus`/`_initAdditionBonus`/`_initTimeFirstBonus` 做类型拆分、过滤与排序。
- 原版 `_addExp` 会把 Exp 奖励数量加到 playerExp、过滤 Faith/Exp、按 bonusTag/稀有度排序、`isEnterUseFreeLimit` 拆分 normalBonus、BossRush 特判；这些本轮未建模。

### 完成项
1. **引擎**
   - `BattleRuntime` 新增 `std::optional<Json> endDungeon`。
   - RoundPacket 可选顶层 `endDungeon`（加入 CollectIgnored 白名单）：仅在 `isFinish=true` 时接受，否则新增错误 `SETTLEMENT_WITHOUT_FINISH`；仅 `isFinish=true` 分支归一化写入 `work.endDungeon`，未提供时 reset 为 nullopt。
   - 新增 `ValidateEndDungeon`/`ValidateBonusItemArray`/`NormalizeBonusList`/`NormalizeEndDungeon`：
     - 标量字段要求正确类型（chapterId/episodeId/playerExp/star/oldRecordRound/newRecordRound/totalRound 整数；firstPass/updateDungeonRecord/canUpdateDungeonRecord 布尔；assistNickname/extraStr 字符串；assistUserId 为 string/int/null）。
     - `firstBonus/normalBonus/advencedBonus/additionBonus/timeFirstBonus`（原版 `advencedBonus` 拼写）与 `dropBonus[].bonus` 的每个 Bonus 必填 `materilType/materilId/quantity` 三个整数。
     - `dropBonus[]` 每项需对象、整数 type + 可选 bonus 数组。
     - 归一化补齐缺省字段 0/false/""/[]/null，保留奖励原始对象与数组顺序，不排序/不合并。
   - `BattleStateToJson` 顶层新增 `endDungeon`（对象或 null）。
2. **测试（Round 54 块）**
   - 结束包 + 合法 endDungeon：BattleState 输出星数 3/episode 10805/chapter108/playerExp 320，五类数组与 dropBonus 归一化、缺省 advenced/addition/timeFirst 为空，记录/协助/extraStr 字段生效，round 保持结束 curRound。
   - 非结束包携带 endDungeon：`SETTLEMENT_WITHOUT_FINISH`，状态不变且不入 endDungeon。
   - 奖励项 `quantity:"one"`：`INVALID_FIELD` 原子拒绝。
   - 结束包无 endDungeon：BattleState `endDungeon` 为 null。
3. **界面/协议夹具**
   - `app/web/index.html` 新增 `#result-settlement` 与 `#result-note`。
   - `app/web/js/app.js` 新增 `GENERIC_RESULT_NOTE`、`settlementBonusCount`、`renderEndDungeonSettlement`：
     - 结束且 BattleState.endDungeon 非 null：安全 DOM 渲染 EndDungeonPush 字段（EPISODE/CHAPTER、星数、首通、经验、总回合、记录更新、协助/extraStr）与 firstBonus/normalBonus/advencedBonus/additionBonus/timeFirstBonus/dropBonus 各分组，奖励条目显示 `materilType:materilId ×quantity`。
     - endDungeon 为 null 或非结束：隐藏 settlement 区块并恢复通用提示。
   - app_state 新增 `battleHasEndDungeon / battleSettlementEpisodeId / battleSettlementStar / battleSettlementBonusCount`。
   - `app/web/css/style.css` 增加 settlement 面板样式（限高滚动，不遮挡底部按钮/note）。
   - `app/examples/battle-replay.example.json` 第 2 回合加入合成 endDungeon（3 星/首通/320 经验/3 条奖励，数值仅示意）。
   - `app/tools/ui_regression.py` 新增 3 项断言：app_state 结算摘要、`#result-settlement` 奖励分组文本、`#result-note` 包含 EndDungeonPush；总数 **82**。
4. **文档/调查**
   - `docs/BATTLE_ROUND_INTERFACE.md`：§3.1 `endDungeon`、新增 §3.6 EndDungeonPush 投影字段/边界、§8.1 界面字段、错误表 `SETTLEMENT_WITHOUT_FINISH`、§10 映射、Round 54 变更记录。
   - 新增 `work/battle-analysis/notes-client-settlement.md`，记录 `FightResultModel` L7-41/43-248 的消费字段与未建模行为。
   - `docs/INTERFACE_CHANGES.md`、`app/README.md` 同步。

### 验证
- Debug 与 Release 构建退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI 示例回放：exit 0，`state.phase=finished`、`fightResult=1`、`endDungeon.episodeId=10805`、`star=3`、`firstBonus=1`；CLI `validate`/`effects` 退出 0，effects 仍 277/153/124。
- UI 回归：**82 passed, 0 failed**，16 张截图；已目视检查 `04-finished.png` 并保存证据到 `work/battle-analysis/screenshots/round54/04-finished-endDungeon.png`：结算框显示 EPISODE 10805/CHAPTER 108、3 星/首通/经验 320/回合记录 5→2、first/normal/dropBonus 分组与滚动区，底部 note/按钮可见。
- `interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0；最终无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- v1 只规范化/展示 EndDungeonPush 原始事实；不实现原版 `_addExp` 累加 Exp、Faith/Exp 过滤、bonusTag/稀有度/类型排序、normalBonus 拆分、活动 dropBonus 重排、BossRush extraStr 特殊逻辑。
- 不从关卡静态 `rewards` 表推导、生成或补发奖励；`endDungeon` 与 `stage.rewards` 无推导关系。无 endDungeon 时界面仍为通用初版提示。
- `endDungeon` 与 `isFinish=true` 同包；独立 `EndDungeonPush` 在真实协议中可能后到，当前以结束包携带的规范化负载为输入，仍需真实权威服务/抓包验证。
- 当前示例 endDungeon 为合成夹具，不代表原版服务器实际结算；仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 53：`actType=4 CHANGEHERO` 与活动列表/实体字典区分

### 依据
- 原版 `FightCalculateDataMgr:playStepData`（L2366-2378）：`actType=4` 调 `playChangeHero(fightStepData)`；不经过 `playActEffectData`。
- `playChangeHero`（L2270-2330）：to/from 按 ID 查找；from 不存在直接 return；to 存在且 `to.id ~= FightEntityScene.MySideId("0")` 时 `from.position=to.position`、`to.position=-1`。遍历 `actEffect`，只处理 `effectType == FightEnum.EffectType.CHANGEHERO(107)` 且带 entity 的项：version≥1 按 `entity.teamType`（`EntityFromInfoPayload`）替换；version<1 先 `setEffectEntitySide` 再替换。之后 `side=fromEntityMO.side`，把 to 从其所在活动列表移除、把 from 从该 side 的 sub 列表移除，再插入该 side 的 normal 列表。
- `FightEntityDataMgr:replaceEntityMO/refreshEntityByEntityMO`（L358-379）按 entity.uid 更新 `entityDataDic` 中已有对象（对象引用被列表共享）或创建新字典对象；列表成员不因替换自动改变。`getById` 读取字典，`getOriginListById` 才遍历活动列表。

### 完成项
1. **实体模型**
   - `EntityRuntime` 新增 `bool inList=true`：表示该实体在某个活动 side list 中。`FindEntity` 模拟 `getById`，仍返回字典内但 `inList=false` 的实体；`BattleStateToJson` 的 `entities[]` 只输出 `inList=true`，UI/回放显示不包含已退出活动列表的实体。
   - 107/337/实体 upsert 等旧路径默认保持 `inList=true`；322 删除 sub 时过滤 `isSub`，不会误删已退出列表的实体（换人时 to 的 isSub 被清为 false）。
2. **验证**
   - 新增 `ReadOptionalStepId`（string/int 转为实体 ID）与 `ValidateChangeHeroStep`：fromId/toId 可选且类型校验；actEffect 可省略，若存在必须为数组；仅对 `effectType=107` 的项校验 entity 载荷；其他 effectType 按原版忽略。
   - `ValidateStepArray` 不再拒绝 actType 4，转交 `ValidateChangeHeroStep`；actType 5 仍不读 actEffect；未知 actType（测试用 7）报 `UNSUPPORTED_ACT_TYPE`。
   - `ValidateEffect` 的 162 嵌套分支允许 actType 4，调用同一 `ValidateChangeHeroStep`；嵌套 162 仍拒绝。
3. **应用**
   - 新增 `ApplyChangeHeroStep`：
     - `fromId` 不存在：事件 `hero-change{changed:false,fromFound:false,reason:"from-missing",...}`，不执行 107、不改位置/列表。
     - to 存在且 `toId != "0"`：`from.position=to.position`、`to.position=-1`；to 缺失时不移动位置但仍执行后续列表步骤。
     - 对 actEffect 中 effectType 107 且带 entity 的项，按 version 解析 team 后 `EntityFromInfoPayload`；替换已有 uid 时保留原 `isSub/inList`（对应列表对象引用不换），再按 uid upsert。全新 uid 只进入字典（`inList=false`），不进入任何活动列表。
     - 若 to 原在活动列表：`to.inList=false,to.isSub=false`（保留字典，保留/覆盖后的 position）；最终 `from.inList=true,from.isSub=false`（移出 sub、插入 normal）。
     - 事件 `hero-change`：phase/step/fromId/toId/changed/fromFound/targetFound/targetWasInList/fromWasSub/fromWasInList/fromTeam/positionMoved/replacements/replacedIds/activeEntityCount；from 缺失带 reason="from-missing"。
   - `ApplyStepArray` 新增 actType 4 分支；`ApplyStepArray` 的 actType 5 不变。效果 162 的 apply 白名单纳入 actType 4；无 actEffect 时 outer nested event effectCount=0。
4. **测试（Round 53 块）**
   - from `ally-sub`(isSub,pos5) → to `ally-1`(pos2)，无 actEffect：ally-sub `inList=true,isSub=false,position=2`；ally-1 字典仍在但 `inList=false,position=-1,isSub=false`；entities 向量 5（字典）而 BattleState `entities[]` 4，JSON 不含 ally-1 含 ally-sub；事件 replacements=0/activeEntityCount=4。
   - 107 替换 ally-sub-r：HP 2000/current 1800/shield 50/position 4 生效，`inList=true,isSub=false`；to enemy-1 退出活动列表/position=-1；actEffect 中的未知 effectType 9999 被原版式忽略；事件 replacements=1/replacedIds。
   - 107 entity.uid 为新 `ally-ghost`：创建字典实体 `inList=false`，旧 from 仍正确进入普通列表，BattleState 不输出 ghost/to；验证全新 uid 路径。
   - fromId 缺失：changed=false/reason=from-missing，107 未执行、实体数不变、to 仍活动列表。
   - 外层 effect 162 → actType 4（无 actEffect）：产生 nestedFightStep 的 hero-change + nested-step{actType:4,effectCount:0}，to 退出活动列表。
   - 旧“actType 4 拒绝”断言改为未知 actType 7 报 `UNSUPPORTED_ACT_TYPE`。
5. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（顶部状态、§3.2、§3.3、162 行、Round53 说明/变更记录、错误表、§10 映射）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步；事件 kind 保持 `monster-change` 对旧兼容，但枚举名纠正为 CHANGEHERO。

### 验证
- Debug 与 Release 构建退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay --with-events`/`effects` 退出 0；effects 计数仍 supported=277 / handlers=153 / noop=124。
- UI 回归：**79 passed, 0 failed**，16 张截图；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0。
- 最终检查无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 活动列表仅投影 normal/sub 两类；原版 `getOriginListById` 能识别更多 listType，换人后实体 team 与旧 side 列表不一致的特殊数据不重排列表；权威包应提供一致 team。
- 字典内非活动实体可被 `FindEntity`/目标校验命中（对应 getById），但 BattleState 不输出、UI 不渲染；这不等于原版表现层的消失动画/重建流程。
- `actType=4` 的验证不检查 `fromId` 是否存在于当前实体表（原版运行到 playChangeHero 才查），from 缺失在应用阶段变 no-op；`toId` 缺失/`"0"` 均可。
- 337/换波快照重建实体会丢弃旧快照未包含的字典/非活动实体（既有边界）；仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 52：`actType=5 CHANGEWAVE` 与换波缓存队列

### 依据
- 原版 `FightCalculateDataMgr:playStepData`（L2366-2378）：`actType=5` 调 `playChangeWave()`；后者（L2261-2268）从 `cacheFightMgr:getAndRemove()` 取队首 FightData，若非 nil 调用 `dataMgr:updateFightData(fight)`。空队列不改状态。
- 队列来源为独立推送 `FightRpc:onReceiveFightWavePush`（L379-387）→ `FightDataHelper.cacheFightWavePush`（L53-61）；`FightCacheFightDataMgr`（L12-23）用 `table.insert`/`table.remove(cache,1)` 维护 FIFO，`cacheList` 另存全部历史。
- 337 的 `playEffect337` 保存/恢复 `fieldCurRound` 与 `param[18]`；`playChangeWave` 不保存，因此 `updateFightData` 写入的快照 `curRound/param` 直接留在字段状态中。

### 完成项
1. **引擎**
   - `BattleRuntime` 新增 `std::vector<Json> waveFightQueue`；持久跨回合。
   - RoundPacket 可选传输扩展 `waveFights[]`（归一化独立 FightWavePush，不是 FightRoundData 字段）：`ValidateRoundPacket` 用与 337 相同的 `ValidateFightSnapshot` 逐项校验，非法项使整包原子拒绝；`ApplyValidatedRound` 在步骤前按数组顺序追加到队尾。
   - `ApplyFightSnapshot(BattleRuntime&, const Json&, bool restoreSavedFields)`：337 传 true，保持保存/恢复 `fieldCurRound`/`param[18]`；actType 5 传 false，快照 `curRound` 写入 `fieldCurRound`，快照 `param[]`（含 key18）直接保留。
   - `ApplyStepArray` 新增 actType 5：从 `waveFightQueue` FIFO 取队首并应用上述映射；空队列为审计 no-op。无论是否消费都产生 `wave-change{consumed,queueBefore,queueAfter,entityCount,isFinish,fieldCurRound,progress,progressMax}`（无 `actEffect` 索引）。
   - `ValidateStepArray`：actType 5 不再要求 `actEffect[]`，且该项被原版忽略；`UNSUPPORTED_ACT_TYPE` 现在只覆盖 4 与未知值。效果 162 的嵌套验证/应用允许 actType 5（无 actEffect 时 effectCount=0），仍拒绝 actType 4 与嵌套 162。
   - BattleState 顶层新增 `waveQueueCount`，反映持久队列长度。
   - 纠正文档中的枚举名：107 为 `FightEnum.EffectType.CHANGEHERO`（此前误写 MONSTERCHANGE）；既有事件 kind `monster-change` 保持兼容不改。
2. **测试**
   - 新增 Round 52 块：
     - Round1 带 `waveFights=[A,B]` 与 `actType=5`：消费 A，queueBefore=2/queueAfter=1；实体替换为 wave-a，progress=22，param18=777，fieldCurRound=7（非 337 恢复），round→2，手牌不变，BattleState `waveQueueCount=1`。
     - Round2 不带 waveFights 再 actType 5：消费 B，queueBefore=1/queueAfter=0，progress=33，param18=888，fieldCurRound=8。
     - Round3 空队列 actType 5：consumed=false、queueBefore/After=0、状态不变；fieldCurRound 回到包级 3，round→4。
     - `waveFights=[{}]` 报 MISSING_FIELD，队列仍空、实体/round 不变（入队前原子拒绝）。
     - 外层 effect 162 嵌套 actType 5 且不带 actEffect：先产生 nestedFightStep 的 wave-change，再产生 nested-step{actType:5,effectCount:0}，progress=44、fieldCurRound=9、队列清空。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（顶部状态、§3.1 waveFights、§3.2 步骤、§3.3、162 行、Round52 说明与变更记录、错误表、§10 映射）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步；107 枚举名在相关文档纠正为 CHANGEHERO。

### 验证
- Debug 与 Release 构建退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay --with-events`/`effects` 退出 0；`effects` 仍为 supported=277 / handlers=153 / noop=124。
- UI 回归：**79 passed, 0 failed**，16 张截图；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0。
- 最终检查无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- `waveFights[]` 是传输归一化扩展，不是原版 FightRoundData 字段；真实接入时需由服务端独立 FightWavePush 或中继层按顺序填入。
- 快照映射边界与 337 相同：不更新 fightVersion/maxRound/curRound/curWave/battleId/magicCircle/isRecord/episodeId/lastChangeHeroUid/fightActType，不建模 bloodPool/heatScale/assistBossInfo 其余字段，customData 仅 type4；实体按快照集合重建。
- actType 5 步骤后，RoundPacket 末尾仍以包级 `isFinish/fightResult/actPoint/moveNum` 覆盖相应字段；`state.round` 由包序 `curRound` 推进。
- 当轮 `actType=4 CHANGEHERO` 尚未实现（Round 53 已实现）；仍无真实 `stage.10805` 权威包/服务，目标保持 active。

## 2026-12-29 目标 Round 51：`337 NEWCHANGEWAVE` 与 FightData 快照（总支持 277 类型）

### 依据
- 原版 `FightCalculateDataMgr:playEffect337`（L2107-2117）：保存 `fieldMgr.curRound` 与 `param[CUR_EXTRA_ROUND_FLAG=18]`，调用 `dataMgr:updateFightData(actEffectData.fight)`，随后恢复这两个值（原版未判空，参数为 nil 时 updateFightData 不改变状态）。
- 实际覆写 `updateData` 的管理器：`FightEntityDataMgr`（L419-456，按 attacker/defender 实体列表重建）、`FightFieldDataMgr`（L15-37）、`FightTeamDataMgr`（L31-55，cardHeat/itemSkill/device/QTE/clue/music）、`FightQTEDataMgr`（L11-21）、`FightPaTaDataMgr`（L15-33，attacker.assistBossInfo）、`FightASFDDataMgr`（L10-25，双方 energy/emitterInfo）、`FightRouge2MusicDataMgr`（L18-24，从 MySide musicInfo 同步全局 queueMax/musicNotes）；其余管理器继承空实现。
- 原版 `assistBossInfo` 字段为 `cdCfg`（`FightAssistBossInfoData` L14-20），且 `refreshTeamDataByProto` 仅在 `teamData.rouge2MusicInfo` 存在时覆盖音乐，因此缺 musicInfo 应保留旧值。

### 完成项
1. **引擎**
   - `IsSupportedEffect` 纳入 337；`CollectIgnored` 为 337 放行 `fight`。
   - 新增 `ValidateFightSnapshot`：`fight` 必须为对象；attacker/defender 必填且为对象；可选单实体（playerEntity/assistBoss/emitter/vorpalith）及列表（entitys/subEntitys/spEntitys/spFightEntities）逐项用 `ValidateEntityPayload` 校验；校验 team 的 energy/emitterInfo/cardHeat/itemSkillGroup/musicInfo(QTE)/deviceArea/isClueArea/assistBossInfo/playerFinisherInfo/indicators；顶层必填 `isFinish(boolean)`、`progress/progressMax(int)`、`param[{key,value}]`、`progressList[{id,max,value,showId}]`，可选 fightTaskBox/customData；所有错误在应用前收集，原子拒绝。
   - 新增 `ApplyFightSnapshot`：按 attacker→defender 重建扁平实体表（`subEntitys` 置 isSub=true、同 id 后写覆盖；attacker 另含 assistBoss/emitter/vorpalith，defender 含 emitter）；更新双方 cardHeat、itemSkillInfos、deviceArea（重算 showPowerList）、qteInfo、clueArea、musicInfo→rouge2MusicByTeam（缺失保留旧值）；更新 isFinish/progress/progressMax/fightParams（清空重建，恢复 param18）、progressDict、fightTasks、customData(type4 hero2Health→survivalHeroHealth)、attacker indicators/playerFinisherInfo/assistBossInfo（skills 按 powerLow 稳定排序）、双方 energy/emitterInfo.energy。
   - 337 应用前保存 fieldCurRound 与可选 param18，应用后恢复（不存在则删除）；手牌数组与 fightVersion 不变。缺 `fight`/null 为 no-op；有效快照事件 `fight-snapshot-update`（entityCount/isFinish/fieldCurRound/progress/progressMax）。
   - 337 的 `assistBossInfo` 校验原版 `cdCfg`（兼容旧夹具 `cfgCd`），输出同时带 `cdCfg`/`cfgCd`。
2. **测试**
   - 新增 Round 51 完整快照块：旧实体被替换，ally-sub isSub=true，normal=false；手牌保留且 fightVersion 仍 4；fieldCurRound 仍 1、param18 恢复 99；progress/progressMax、param(1/2)、progressDict(skillId)、fightTaskBox、survivalHeroHealth、indicator(165)、playerFinisherInfo、PaTa cdCfg=5/skills(10,20)、cardHeat、itemSkillInfos、music(team+global)、deviceArea show=5、QTE、clue、双方 energy/emitterInfo 全部按快照更新。
   - 337 缺 fight 为 no-op；缺 attacker/defender 报 MISSING_FIELD 且状态不变；缺 musicInfo 的快照不覆盖旧音乐队列。
   - 白名单测试更新为 **277 supported / 153 handler / 124 noop**、严格升序唯一、`has337=true`。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（顶部状态、§3.5 标题/自检/337 行/边界/no-op 计数、§10 映射、§11 白名单、变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md`、`docs/status/windows-implementation.md` 同步为 277/153/124。

### 验证
- Debug 与 Release 构建退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- `re1999_cli effects` 输出 `supported=277 handlers=153 noop=124 has337=True`；CLI `validate`/`replay --with-events` 退出 0。
- UI 回归：**79 passed, 0 failed**，16 张截图；`interface_art.py` 输出 `OK (3 interfaces, 5 local assets)`；`git diff --check -- app docs work/battle-analysis` 退出 0。
- 最终检查无 `re1999_win`/`re1999_tests` 残留进程。

### 边界
- 337 只更新已建模字段：不更新 fightVersion/maxRound/curRound/curWave/battleId/magicCircle/isRecord/episodeId/lastChangeHeroUid/fightActType；不建模 bloodPool/heatScale 及 assistBossInfo 的 roundUseLimit/exceedUseFree/params/type；customData 仅消费 type4 的 hero2Health。字段未建模时保留旧值或忽略。
- 实体按快照集合重建；原版按 listType 对缺省可选单实体（playerEntity/assistBoss/emitter/vorpalith）保留旧列表的细节未建模，权威包应提供完整实体列表。
- `fieldCurRound` 与 `fightParams[18]` 的恢复按原版 337 做保存/回写；`state.round` 与手牌不变。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示，目标保持 active。

## 2026-12-29 目标 Round 50：桌面/CUA 验证尝试与截图复核

### 结果
- 尝试通过 CUA 请求访问 `re1999_win` 做真实桌面交互；环境返回 `APP_ACCESS_TIMED_OUT`（访问审批未获用户响应），按 CUA 规则未重试、未绕过该应用权限。
- 采用非 CUA 的替代验证：重新运行现有 CDP 自动回归 `app/tools/ui_regression.py`（Debug 宿主 + CLI + CDP），结果 **79 passed, 0 failed**，16 张截图；同时直接查看关键截图确认渲染与状态。

### 截图复核（已复制到 `work/battle-analysis/screenshots/round50/`）
- `01-preview.png`：战备预览页；3 个河盗（11654 HP）+ 37（4380 HP）、3 个出牌槽、7 张手牌（三角正论/曲线映射/数与几何的王国）、页面显示“战备预览·未执行回合”、顶部“轮次:1/1 回合:1/20”。
- `04-finished.png`：结算浮层显示“胜利”“ROUND 2 / 20”“我方未死亡 1/1 · 敌方未死亡 2/3 · 手牌 2 张”，并明确标注通用初版结算、未计算奖励、合成协议夹具回放不代表原版结果；按钮“返回编队/关卡选择”可见。
- `13-universal-chain-opers.png`：万能牌连锁后提交 3 条操作意图；敌-2 HP 6654、我方 4380、目标高亮在敌-1（目标标记）；横幅“等待权威回合包 / OPERS SUBMITTED · AWAITING ROUNDPACKET”，状态条“已提交 3 条操作意图（opers），等待权威回合包”；卡牌已全部移出槽，Hand=0。

### 验证
- Debug 与 Release `re1999_tests.exe`：`All engine/content tests passed.`
- CLI `validate`/`replay`/`effects` 退出 0；`interface_art.py` OK (3 interfaces, 5 local assets)；`git diff --check` 退出 0。
- 自动 UI 回归：79 passed, 0 failed，16 张截图；无 `re1999_win`/`re1999_tests` 残留（由回归脚本清理）。
- 真实桌面鼠标/键盘层面的 CUA 交互仍未验证（权限超时）；CDP 自动交互和截图复核覆盖了现有界面流程。

### 边界
- 截图中的战斗为合成协议夹具回放，不是原版服务器实际战斗；结算为通用初版展示。
- CUA 权限问题不是界面失败，本轮没有修改 UI 代码。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，目标保持 active。

## 2026-12-29 目标 Round 49：`244 SPEXPOINTMAXADD` 与 Buff 特性元数据（总支持 276 类型）

### 依据
- `playEffect244`（`FightCalculateDataMgr.lua` L1640-1666）：target 存在；先用 `entityMO:hasBuffFeature(FightEnum.BuffType_SpExPointMaxAdd)` 判断（`FightEntityMO:hasBuffFeature` L650-664：遍历 buffDic → 按 buffId 取 featuresSplit → `lua_buff_act.configDict[actId].type == "SpExPointMaxAdd"`）；再要求 `exPointType == Common(0)`；`reserveStr` 以 `#` 拆为 `exPointMaxAdd` 与 `uniqueCost`；调用 `changeExpointMaxAdd(maxAdd-cur)` 与 `changeServerUniqueCost(uniqueCost-oldOffset)`（L505-513/L529-535，仅 Common 生效），最终等价于把 `expointMaxAdd`/`exSkillPointChange` 设为目标值。
- 工程内没有 buff_act 配置数据（仅有 schema 文件），因此无法从原始 buffId 现场计算 type；本轮用 Buff JSON 的可选规范化字段 `featureTypes[]` 承载由上游按配置生成的 type 字符串。

### 完成项
1. **引擎**：
   - 新增 `244` 到支持白名单；验证要求 target 存在、`reserveStr` 为 `maxAdd#uniqueCost` 两整数格。
   - 新增 `EntityHasBuffFeature(entity, feature)`：遍历实体 `buffs` 原始对象，若 `featureTypes[]` 含给定字符串则命中；无元数据按无特性处理。
   - 应用仅在 feature 命中且 `exPointType==0` 时把 `expointMaxAdd=maxAdd`、`exSkillPointChange=uniqueCost`，事件 `ex-point-max-set`（before/after 两字段）；否则 no-op。
2. **测试**：
   - effect5 给 ally-1 写 uid f1 + `featureTypes:["SpExPointMaxAdd"]`；244 `"4#2"` 生效（4/2），无特性的 enemy-1 `"7#3"` 不生效；事件 2 条（buff-add + ex-point-max-set）。
   - 第二次 244 `"5#3"` 覆盖为 5/3，beforeMaxAdd=4。
   - 手动把 ally-1.exPointType 设为 1 后 244 `"9#9"` 成功但 events 为空，值保持 5/3。
   - 非法 `"bad"` 报 `INVALID_FIELD` 且 5/3 不变。
   - `effects` 计数测试更新：276 supported / 152 handlers / 124 noop，包含 244、不含 337。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录、featureTypes 说明）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md`、`effects` 清单自检同步为 **152 个处理器 / 276 个类型**；仅剩 337。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- `re1999_cli effects` 输出 supported=276 / handlers=152 / noop=124；CLI `validate`/`replay` 退出 0。
- `interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- `featureTypes[]` 是 Buff JSON 的规范化扩展（原始 FightBuffInfoData 没有该字段）；没有该元数据时 244 按无特性 no-op；不重新计算 `getMaxExPoint()` 或技能费用。
- 244 仅处理 `exPointType==Common`；`reserveStr` 必须为两整数格；目标缺失/非法载荷 fail-closed。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 48：支持效果清单 API 与 `re1999_cli effects`

### 依据与目的
- 原版 `FightCalculateDataMgr.lua` 共 277 个 `playEffectN`；其中 124 个函数体为空（no-op）。此前手工维护文档/累计计数曾出现 1 个误差（Round 46 已修正），因此本轮提供机器可读清单与测试锁定，避免再次漂移。
- 当前 275 个支持类型 = 151 个实际处理器 + 124 个空处理器；剩余未实现 244（需 Buff Act 配置判定 `SpExPointMaxAdd`，工程内无该配置数据）与 337（需完整 `updateFightData` 嵌套快照，尚未建模）。

### 完成项
1. **引擎 API**：
   - `battle_replay.hpp` 新增 `EffectSupportInfo{effectType, emptyHandler}` 与 `ListSupportedEffects()`。
   - 实现遍历 0..1002，过滤 `IsSupportedEffect`，用 `IsNoopEffect` 标记 `emptyHandler`，结果按 effectType 严格升序且唯一。
2. **CLI**：
   - 新增 `re1999_cli effects`：不加载 app root，直接输出 `format:"re1999-effect-support"`、`supportedCount`、`handlerCount`、`noopCount` 与 `effects[{effectType,emptyHandler}]`；已加入 usage。
3. **测试**：
   - `TestBattleReplay` 末尾锁定 `supportedCount=275`、`handlerCount=151`、`noopCount=124`、严格排序唯一、包含 107/162/212 且不包含 244/337。
   - 实跑 `re1999_cli effects` 输出 supported=275 / handlers=151 / noop=124。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5 自检段、§11 第 8 条）、`app/README.md` CLI 章节、`docs/INTERFACE_CHANGES.md` 同步；无效果行为变更，计数保持 275/151/124。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- `re1999_cli effects` 退出 0，输出 supported=275 / handlers=151 / noop=124；CLI `validate`/`replay` 退出 0。
- `interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`；UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- `effects` 只读回放器白名单/空处理器标记，不执行效果、不检查内容/资源；`supportedCount` 包含 no-op。
- 244/337 仍未支持，遇到时回放器保持 fail-closed `UNSUPPORTED_EFFECT`。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 47：怪物切换与 372 MySide 修正（总支持 275 类型）

### 依据
- `playEffect107`（`FightCalculateDataMgr.lua` L737-793）：entity 非空；version>=1 取 `changeEntityMO=getEntityById(entity.id)`，side=changeEntityMO.side；若 target 实体存在且 targetId 非 `0`/`-99999`，把 target 的 position 设为 changeEntityMO.position（缺省 -1），从原 normal list 移除并插入 subList；随后把 change uid 从 subList 移除，按 entity 新建/替换实体并插入 normalList。version<1 仅新建实体 + setEffectEntitySide + replace；最后若 `entity.teamType == MySide` 调用 `playEffect372(actEffectData)`。
- `FightHelper.setEffectEntitySide`（L1871-1895）：version>=1 返回；version<1 按 targetId `0`→MySide、`-99999`→EnemySide、否则目标实体 side。
- `playEffect372`（L2489-2493）：`teamDataMgr:setDeviceArea(actEffectData.deviceAreaInfo)` 未传 side；`FightTeamDataMgr:setDeviceArea`（L90-99）默认 side=MySide。因此 372 **固定写 MySide(1)**，不读 teamType。Round 43 曾错误按 teamType 1/2 分派，本轮修正。

### 完成项
1. **状态/引擎**：
   - 新增 `107 CHANGEHERO`（当轮误记 MONSTERCHANGE）：
     - version>=1 要求 payload entity.uid 已存在（验证阶段报 `UNKNOWN_ENTITY`）；先取旧实体 position，将 targetId 对应实体（非场景侧 id）`position=旧 position` 且 `isSub=true`；再用 payload upsert 新实体并 `isSub=false`；事件 `monster-change`（entityId/targetId/targetMovedToSub/replaced/deviceAreaInitialized）。
     - version<1 通过 `ResolveEntityTeamForEffect` 按 targetId/目标实体覆盖 side，并保留既有实体的 isSub。
     - 当 payload entity.teamType==MySide 且带 `deviceAreaInfo` 对象时，对 MySide 执行设备区初始化与 showPowerList 重算。
   - 修正 `372`：始终写 `deviceArea[1]`，忽略顶层 teamType；验证不再因 teamType 非 0/1/2 报错。
2. **测试**：
   - 107(v4)：enemy-1 旧 position2、entity payload position3/hp1500/current1200，targetId enemy-2 → enemy-2 position2/isSub=true，enemy-1 position3/current1200/!isSub；第二个 107 以 ally-1 旧 position4 替换自身（hp1000/current900/position1），targetId enemy-3 → position4/isSub=true，并用 deviceAreaInfo 将 MySide 设备区 power4 写入 showPowerList；事件 2 条且 targetMovedToSub/replaced/deviceAreaInitialized 正确。
   - 107(v0)：targetId `0` 将 teamType2 的 enemy-1 side 覆盖为 ally。
   - 107(v4) entity.uid=ghost 报 `UNKNOWN_ENTITY`，实体数与状态不变。
   - 372 顶层 teamType=2 + powers 1:4 仍写 team1 且不写 team2，事件 teamType=1。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录 + 372 修正）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **151 个处理器 / 275 个类型**（剩余 244/337）。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 107 的 target move 只置 isSub=true；version>=1 要求旧实体存在；如果 targetId 不存在或为 `0`/`-99999` 仅替换 change 实体；旧实体 position 默认 0（非同 nil，原版 `or -1` 在此取 0）。
- 107 的 372 分支仅在 payload entity.teamType==MySide 且有 deviceAreaInfo 时触发；设备区忽略 teamType、固定 MySide。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 46：重发牌、嵌套步骤与字段回合（总支持 274 类型，含计数修正）

### 依据
- `playEffect54`（`FightCalculateDataMgr.lua` L402-409）：`handCardMgr:getRedealCard()` 取 `redealCard` 队首（`FightHandCardDataMgr` L50-56，cache 入队/队首弹出）；`FightDataUtil.coverData(dealCard, handCard)` 用牌组覆盖手牌后调用 `FightCardDataHelper.combineCardList`。空队列时 coverData(nil, hand) 不改手牌，仅合牌。
- `playEffect162`（L1255-1262）：`playStepData(actEffectData.fightStep)`；`playStepData`（L2366-2378）对 actType 1/3/6 遍历 `actEffect` 调用 playActEffectData，actType 2(BUFF) 无操作，actType 4/5 走未建模的 changeHero/changeWave。`FightEnum.ActType`（L135-142）。
- `playEffect212`（L1561-1569）：`fieldMgr.curRound = (fieldMgr.curRound or 1)+1`，并对 `getAllEntityMO()` 每个实体设 `subCd=0`；`FightFieldDataMgr.curRound`（L18）来自 fightData，`FightEntityMO.subCd`（L121）来自 entity info。
- 计数核对：`FightCalculateDataMgr.lua` 共 277 个 `playEffectN`；Round 45 后剩余 6 个未实现（54/107/162/212/244/337），因此此前 146 个处理器计数少计 1，实际为 147 个 / 271 个类型；Round 46 实现其中 3 个后为 150 个 / 274 个类型。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `redealCardQueue`（CardState 牌组 FIFO）与 `fieldCurRound`（默认 1）；`EntityRuntime` 新增 `subCd`（预览 actor/entity 载荷可带入）。
   - BattleState 顶层输出 `redealQueueCount`、`fieldCurRound`，实体输出 `subCd`。
   - 顶层 `redealCards`（CardInfo[][]）为 Round 46 传输扩展，每包开始时按顺序入队 `redealCardQueue`；每张牌经 ParseCardInfo 校验。
2. **引擎**：
   - `54`：无需目标/队伍；队列非空时弹队首并用该列表替换手牌，再 `CombineAdjacentCards`；队列空时仅合牌；事件 `hand-redeal`（mode/redealCount/handSizeBefore/After/queueBefore/After）。
   - `162`：要求 fightStep 对象与整数 actType；actType 2 no-op；actType 1/3/6 将嵌套步骤包装成数组递归调用 `ApplyStepArray`，事件 `nested-step`；actType 4/5 报 `UNSUPPORTED_STEP`；162 内再嵌套 162 报 `UNSUPPORTED_NESTED_STEP`。
   - `212`：每包开始时 `fieldCurRound=curRound`；效果内 `fieldCurRound += 1` 并把所有实体 `subCd=0`；事件 `field-round-advance`（before/after/entitiesReset）。
   - 验证补充：`redealCards` 必须为数组的数组，逐张解析 CardInfo；`162` 递归校验嵌套 actEffect（拒绝 162 内 162 与 actType 4/5）。
3. **测试**：
   - 54：packet 顶层 redealCards=[ [A,A], [B] ]；第一包 54 弹 [A,A] 覆盖手牌并合为 A2、队列余 1；第二包弹 [B] 覆盖手牌；第三包空队列仅合牌保持不变。
   - 162：外层 3 个 162 分别嵌套 actType1（9+236）、actType2（内部 9 应忽略）、actType3（25）；enemy-1 dead、enemy-2 alive、ally guard5/shield7；事件 6 条（含 wrapper）；嵌套 162 报 `UNSUPPORTED_NESTED_STEP` 原子拒绝。
   - 212：实体 subCd=9/4 → 全部 0；fieldCurRound 1→2，事件 entitiesReset=4，JSON 字段正确。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录 + 计数修正）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **150 个处理器 / 274 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- `54` 的 `redealCards` 是传输扩展（原版 RedealCardInfoPush 独立于 FightRoundData）；未提供时队列为空，仅执行合牌。
- `162` 只支持一层嵌套且 actType 1/3/6（2 no-op；4/5 与嵌套 162 fail-closed）。
- `212` 的 `fieldCurRound` 与包序 `state.round` 独立，不改变下一包 curRound 校验。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 45：实体 upsert、发射器实体与子实体（总支持 270 类型）

### 依据
- `FightActEffectData`（L26-28）把 `entity` 载荷转为 `FightEntityInfoData`；L8-117 字段映射。`FightEntityMO:init`（`FightEntityMO.lua` L50-138）构造实体：uid/modelId/position/exPoint/currentHp/attr/shield/guard/career/status/...；version>=1 的 side 取 `info.teamType == MySide ? MySide : EnemySide`，version<1 取传入 side。
- `FightEntityDataMgr:refreshEntityByEntityMO`（`FightEntityDataMgr.lua` L362-379）：按 `entityMO.id` 找或新建 entityDataDic，再 `copyEntityMO`；`addEntityMO` 与 `replaceEntityMO`（L354-360）均走该 upsert。
- 效果 67（L487-497）：entity 非空 → init + `setEffectEntitySide` + replace；86（L615-634）：entity 非空 → init，version>=1 add，else setEffectEntitySide + add；125（L912-928）：entity 非空 → init，version>=1 replace，else setEffectEntitySide + replace；171（L1311-1334）：target 存在且 entity 非空 → init/replace（version<1 setEffectEntitySide）；238（L1633-1638）、260（L1756-1761）、316（L2016-2024）：entity 非空 → init/replace，无 legacy side 覆盖。
- `FightHelper.setEffectEntitySide`（L1871-1895）：version>=1 直接返回；version<1 按 targetId `0`→MySide、`-99999`→EnemySide、否则目标实体 side。
- 280（L1879-1897）：`emitterInfo` 非空 → 构造 emitterInfo（energy）与 entity，add entity 到 side 的 ASFD 列表并 `setEmitterInfo(side,info)`；287（L1913-1920）：按 `effectNum` side 找 ASFD entity 并 remove；293（L1929-1945）：按 teamType 的 side 取 originSubList，构造 entity、add 并插入 subList；322（L2038-2057）：按 `reserveStr` 的 `#` uid，逐个从 teamType 的 originSubList 删除并清 entityDataDic。

### 完成项
1. **状态结构/序列化**：
   - 新增 `EntityFromInfoPayload`：映射 `uid→entityId`、`characterId`/`modelId→characterId`、`attr.hp→maxHp`、`currentHp`、`exPoint/shieldValue/guard/career/storedExPoint/exPointType/expointMaxAdd/exSkillPointChange/status/position/toughnessValue/toughnessPoint`、`weakCareers`、`buffs`（canonical uid）、`powerInfos`（powerId）、`SummonedList`（uid）、`dead/isBroken/isSub`；按 entityId upsert（存在原位替换，否则追加）。
   - `EntityRuntime` 新增 `isSub`（BattleState 实体输出）；`BattleRuntime` 新增 `asfdEmitterEntityId`（side→entity id），BattleState 顶层输出 `asfdEmitterEntity{mySide,enemySide}`。
2. **引擎**：
   - 67/86/125/171/238/260/316：entity 缺省/null no-op；校验 uid 非空字符串/整数、teamType 1/2、attr.hp 整数、currentHp 整数、可选字段类型；67/86/125/171 在 version<1 按 targetId/目标实体覆盖 side（0/-99999），其余按 entity.teamType；171 要求 targetId 存在；事件 `entity-upsert`（effectType/entityId/team/replaced/entityCount）。
   - 280：要求 emitterInfo 对象（energy 整数缺省 0）与 entity；upsert entity 后按 team 设对应可选 emitter energy 与 emitterEntityId[1/2]；事件 `emitter-entity-set`。
   - 287：effectNum side 1/2；若 emitterEntityId 存在则按 id 移除实体、清 emitter id 与该 side energy；事件 `emitter-entity-remove`。
   - 293：teamType 1/2 + entity；按 teamType 设定 team，upsert 并置 `isSub=true`；事件 `entity-summon-sub`。
   - 322：teamType 1/2 + reserveStr 字符串；按 `#` 顺序删除首个匹配 `entityId==uid && isSub && team` 的实体；事件 `sub-entity-remove`（removedUids/removedCount/entityCount）。
3. **测试**：
   - 完整 entity 载荷（含 buffs/powerInfos/SummonedList/weakCareers）经 86 新增 new-1、238 替换为 enemy(1200/700) 不重复、171 新增 new-2、67/125/260/316 新增 new-3..6；entities=10、字段保留；125 再替换 new-1 得 ally/1300/650；缺 attr.hp 的 67 报 `MISSING_FIELD` 原子拒绝。
   - fightVersion=0 的 67 以 targetId `0` 将 teamType2 的 legacy-1 side 覆盖为 ally。
   - 280 创建 emit-1/2（energy 9/4）并设 emitterEntityId；293 创建 sub-1/2；322 team1 删 sub-1；287 side1 删 emit-1 并清 energy/id；entities=6。第二包 322 team2 删 sub-2、287 side2 删 emit-2，entities=4、emitterEntityId 空、energy null。缺 entity 的 280 报 `MISSING_FIELD`。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **146 个处理器 / 270 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 实体载荷只映射引擎已有字段；技能表/装备/等级/天赋/Buff 特性重算不建模；解析出的 buffs/powerInfos/summoned 不回写全局 buffOwners/buffDict，也不触发技能构建。
- entity upsert 以 entityId 为键；version<1 仅有 67/86/125/171 执行 setEffectEntitySide 规则，238/260/316 仅用 entity.teamType。
- 280/287 仅维护 asfdEmitterEntityId 与可选 energy，不创建额外 AI/表现；322 只删除 `isSub=true` 的实体，普通实体不受影响。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 44：设备技能索引、启停与物品技能（总支持 259 类型）

### 依据
- `playEffect373`（`FightCalculateDataMgr.lua` L2536-2559）：teamType 直接查队伍 deviceArea；`targetId` 为设备 uid、`effectNum` 为索引；`getServerDeviceInfo(uid)` 与 `getClientDeviceInfo(uid)` 各取首个匹配，调用 `FightDeviceInfoData:actEffectSetIndex`（L49-52）设置 `index` 和 `clientIndex`。
- `playEffect383`（L2671-2689）：teamType 0 归一到 MySide；skillId=`effectNum`，非 0 时 `deviceArea:stopSkill(targetId,skillId)`，0 时 `restartDeviceAttr(targetId)`。`FightDeviceAreaInfoData.stopSkill`（L307-313）遍历 `devices`；`FightDeviceInfoData:stopSkill`（L60-72）遍历技能组/技能，命中首个 skillId 后 `setStop(true)` 并返回；`resetStopAttr`（L39-45、L54-58、`FightDeviceSkillInfoData` L14-16）把所有技能 `isStop=false`。
- `playEffect1002`（L2216-2238）：teamType 对应 `sideData.itemSkillInfos`；`reserveStr` 按 `#` 拆 skillId/count/cd；遍历首个 `data.skillId == skillId` 项，覆盖 count/cd 后 break。`FightItemPlayerSkillInfoData`（L7-12）字段 skillId/itemId/cd/count。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `itemSkillInfos`（team → `ItemSkillState{skillId,itemId,cd,count}` 数组，保持顺序）。
   - BattleState 顶层输出 `itemSkillInfos[]`（按 teamType 排序，`values[]` 保持数组顺序）。
2. **引擎**：
   - `373`：teamType 1/2；targetId 字符串、effectNum 整数；在 `devices`/`clientDeviceList` 分别找首个 uid 匹配设备并设 `index=effectNum`、`clientIndex=effectNum`；无设备区/设备时 no-op；事件 `device-skill-index`（serverUpdated/clientUpdated）。
   - `383`：teamType 0/缺省→1，1/2；targetId 字符串、effectNum 整数；非 0 对 devices 中每个 uid 匹配设备停止首个同 skillId 的技能（`isStop=true`）；0 重置该设备所有技能 `isStop=false`；事件 `device-stop-change`（mode/matchedDevices/changedSkills）。
   - `1002`：teamType 1/2；reserveStr 必须是 `skillId#count#cd` 整数串；在队伍 itemSkillInfos 中找首个 skillId 匹配项覆盖 count/cd；无匹配 no-op；事件 `item-skill-update`。
3. **测试**：
   - 372 种子设备 dev1：skills 组 101/102 与 201（初始 isStop=false,false,true）；373 将 devices/clientDeviceList 的 index/clientIndex 设为 2；383 skillId102 停止 1 项、skillId0 重置 3 项；1002 将 item[1][0]（skill 222000311）的 count/cd 从 1/2 更新为 5/7；事件 5 条，JSON deviceArea/itemSkillInfos 正确。
   - team2 无设备区的 373/383 与 1002 不匹配技能均 no-op（events 为空）；1002 `"1#2"` 报 `INVALID_FIELD` 且原值保持。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **135 个处理器 / 259 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 373/383 只修改已存在 deviceArea 的 index/isStop，不创建设备；383 只处理 server `devices`，不修改 clientDeviceList 的技能状态；不触发技能释放/费用。
- 1002 只更新已存在 itemSkillInfos 的首个同 skillId 项，不创建物品技能；`itemSkillInfos` 暂无初始化 handler，可通过调用方/外部状态填充。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 43：助理 Boss、实体移除、生存生命与设备区（总支持 256 类型）

### 依据
- `playEffect265`（`FightCalculateDataMgr.lua` L1785-1788）：`paTaMgr:switchBossSkill(assistBossInfo)`；`FightPaTaDataMgr.lua` L35-58 设 currCd/cfgCd/formId，清空 bossInfoList 后按 `FightAssistBossSkillInfoMo`（L7-12：skillId/needPower/powerLow/powerHigh）重建并按 powerLow 升序排序。
- `playEffect325`（L2070-2072）：`entityMgr:removeEntity(targetId)`。
- `playEffect345`（L2399-2419）：仅当 `customData[Survival].hero2Health` 与 `hero2Health[modelId]` 存在时，`value += effectNum`；modelId=`tostring(effectNum1)`，否则返回。
- `playEffect372`（L2489-2493）：`teamDataMgr:setDeviceArea(deviceAreaInfo)`（`FightTeamDataMgr.lua` L90-99）；`FightDeviceAreaInfoData` L7-59 构造 devices/clientDeviceList/powers/clientPowerList 并生成 showPowerList。
- `playEffect374`（L2561-2572）：`deviceArea:changePower(reserveStr)`；`FightDeviceAreaInfoData.lua` L108-137 解析 `id#value|...` 更新/追加 server powers（追加 `powerType=1`）；L159-176 重算 showPowerList（按 id 累加并排序，新增 `powerType=3`）。
- `playEffect382`（L2658-2669）：`deviceArea:clearPower()`；L96-106 把 clientPowerList 与 powers 的 power 置 0 后重算 showPowerList。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `paTaBossInfo`（可选，`{currCd,cfgCd,formId,skills}`）、`deviceArea`（team → 设备区对象）、`survivalHeroHealth`（modelId → value）。
   - BattleState 顶层输出 `paTaBossInfo`（对象/null）、`deviceArea[]`（按 team 排序）、`survivalHeroHealth[]`（按 modelId 排序）。
2. **引擎**：
   - `265`：assistBossInfo 缺省/null no-op；对象需 currCd/cfgCd/formId 整数与 skills 数组（skillId/powerLow 整数，needPower/powerHigh 可选整数）；按 powerLow 稳定排序，同步 `paTaCurrCd=currCd`，事件 `assist-boss-skill-change`。`252` 改 currCd 时同步 `paTaBossInfo.currCd`。
   - `325`：targetId 字符串；从 `entities` 移除匹配 `entityId` 的实体；不存在 removed=false；事件 `entity-remove`（entityCountBefore/After）。
   - `345`：effectNum/effectNum1 必填整数；仅 modelId 已存在于 survivalHeroHealth 时累加 effectNum，否则 no-op；事件 `survival-health-change`。
   - `372`：teamType 0/缺省→1；deviceAreaInfo 对象需各列表字段为数组（若存在）；复制设备区、补 powers/clientPowerList/showPowerList 数组、按 powers+clientPowerList 重算 showPowerList（按 id 求和、powerType=3）；事件 `device-area-set`。
   - `374`：teamType 1/2 且设备区已存在；reserveStr 整数对 `id#value|...`；更新匹配 server power，缺 id 追加 `{id,power,powerType=1}`，重算 showPowerList；事件 `device-power-change`（changes）。
   - `382`：teamType 1/2 且设备区已存在；powers/clientPowerList 每个对象 power=0，重算 showPowerList；事件 `device-power-clear`（clearedCount）。
3. **测试**：
   - 265 写入 skills（powerLow 8/2）→ 按 2/8 排序，252 改 CD=4 同步 paTaBossInfo；缺 currCd/cfgCd/formId 报 `MISSING_FIELD`。
   - 345 种子 model1001=500 → -100 得 400，model9999 不存在 no-op。
   - 325 移除 enemy-3 → entities=3、removed=true，再移除 missing → removed=false、计数不变。
   - 372 写入 powers 1:2/2:5 并重算 show；374 `1#3|3#7` 后 powers/show 为 1:5/2:5/3:7；382 清空后 powers/show 为 0、clearedCount=3；374 非法 `"bad"` 报 `INVALID_FIELD` 且状态不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **132 个处理器 / 256 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 助理 Boss 只记录技能列表/currCd 等状态，不触发技能释放；325 只移除 entities，不处理死亡/Buff/奖励副作用；345 需已有 hero2Health 条目（当前无初始化 handler），否则 no-op。
- 设备区只维护规范化 power 列表与 showPowerList 求和，不处理设备技能/费用/表现；372 的 devices/clientDeviceList 原样保存，不对设备字段做强校验。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 42：进度、敌方 174 卡、发射器能量、音乐与手牌轮换（总支持 250 类型）

### 依据
- `playEffect251`（`FightCalculateDataMgr.lua` L1681-1697）：`buffActId` 非 0 时对 `progressDic[id].value += effectNum`（缺失直接返回）；为 0 时 `fieldMgr.progress += effectNum`。`FightProgressInfoData`（L7-17）字段 id/max/value/showId/skillId。
- `playEffect256`（L1714-1740）：`buffActId` 非 0 时用 `{id,max=effectNum,value=0,showId=effectNum1,skillId=tonumber(reserveStr)}` 经 coverData 覆盖；为 0 时 `progressMax += effectNum`、`param[ProgressSkill=1]=tonumber(reserveStr)`、`param[ProgressId=2]=effectNum1`（`FightParamData.lua` L10/22）。
- `playEffect273`（L1849-1851）：`playCardMgr:setAct174EnemyCard(cardInfoList)`；`FightPlayCardDataMgr.lua` L13-15 → `FightCardDataHelper.newPlayCardList`（L913-921）→ `FightClientPlayCardData`（L7-9）为每项添加 1 起 index。
- `playEffect277`（L1873-1877）：`ASFDDataMgr:changeEmitterEnergy(effectNum,effectNum1)`；`FightASFDDataMgr.lua` L77-93 仅在对应 emitter info 存在时调 `changeEnergy`，`FightASFDEmitterInfoMO` L7-14 对 energy 累加。
- `playEffect361`（L2448-2453）：`getRouge2MusicInfo(teamType):updateInfo(rouge2MusicInfo)`（`FightRouge2MusicInfo.lua` L24-40：queueMax/musicNotes/type2SkillIdStr/type2SkillId）→ `FightRouge2MusicDataMgr.lua` L26-42 把 queueMax/musicNotes 同步到全局。
- `playEffect376`（L2574-2597）：start/end 为 1 起；start<end 取 temp=hand[start]，前移区间，再 hand[end]=temp（左旋）；start>end 取 temp=hand[end]，后移区间，再 hand[end]=temp（右旋）。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `progress/progressMax`、`progressDict`（ProgressState 五字段）、`act174EnemyCards`（带 index 的对象数组）、`rouge2MusicByTeam`、`rouge2QueueMax/rouge2ServerMusicNotes`、可选 `asfdEmitterMyEnergy/asfdEmitterEnemyEnergy`。
   - BattleState 顶层输出 `progress/progressMax/progressDict[]`、`act174EnemyCards[]`、`rouge2Music[]`、`rouge2QueueMax`、`rouge2ServerMusicNotes[]`、`asfdEmitterEnergy{mySide,enemySide}`。
2. **引擎**：
   - `251`：effectNum 整数；buffActId 非 0 时对存在条目 value 累加，缺失 no-op；为 0 时累加 progress；事件 `progress-change`（mode=entry/total）。
   - `256`：effectNum/effectNum1 整数；reserveStr 空或整数字符串；buffActId 非 0 覆盖条目（value=0），为 0 时更新 progressMax、写入 params[1/2]（空 reserveStr 移除 1）；事件 `progress-init`/`progress-max-change`。
   - `273`：cardInfoList 对象数组，复制每项并补 index 后整表保存；空数组清空；事件 `act174-enemy-cards-set`。
   - `277`：effectNum/effectNum1 整数；仅 side 1/2 且对应可选 emitter 能量有值时才累加，否则 no-op；事件 `emitter-energy-change`。
   - `361`：teamType 1/2；rouge2MusicInfo 需对象，queueMax 整数、musicNotes 对象数组，可选 type2SkillIdStr/type2SkillId；写入队伍信息并同步全局 queueMax/musicNotes；事件 `rouge2-music-change`。
   - `376`：effectNum/effectNum1 整数；有效范围内 start<end 左旋、start>end 右旋，相同/越界 no-op；事件 `hand-rotate`（rotated）。
3. **测试**：
   - 251/256：首次 init(10,show3,skill12345)→251 +4→覆盖 init(20,show9,空串)→251 +1，最终 max20/value1/show9/skillId null；251 buffActId0 +6 得 progress6；256 buffActId0 +5/num1=2/skill54321 得 progressMax5、fightParams[1]=54321/[2]=2；273 两卡 index1/2；事件 7 条；缺 progressId99 跳过；273 空数组清空；非数字 reserveStr 拒绝。
   - 361/376/277：361 team1 queueMax3/notes2 写入队伍与全局；376 对 [A,B,A] 1→3 得 [B,A,A]、3→1 还原；277 无 emitter 时 no-op，设置 10/-2 后 side1+5/side2-3 得 15/-5，side9 忽略，缺 effectNum1 拒绝。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **126 个处理器 / 250 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 进度/音乐/敌方 174 卡/发射器能量只保存权威包给出的状态，不推导技能/伤害/AI；256 的 `progressSkill` 仅从 reserveStr 数值串写入 `fightParams[1]`，空串移除该键。
- 277 只更新已存在的 emitter energy；当前默认 null（创建 emitter 的 280 等处理器尚未实现）。
- 376 只轮换手牌顺序，不触发合牌；越界索引在应用阶段 no-op（原版会访问越界）。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 41：QTE 与线索区域（总支持 244 类型）

### 依据
- `playEffect384/385/386/387`（`FightCalculateDataMgr.lua` L2712-2726）均调用 `updateQteInfo`（L2691-2710）：`teamType` 为 0 时归一到 `MySide=1`；`qteDataMgr:updateQteInfo(qteInfo, teamType)` → `FightQTEDataMgr.lua` L45-60 → `FightQTEInfoData:updateByInfo`（L26-44：max=info.max，energies 清空后复制，threshold 缺省 0，status 缺省 Normal=0，realMax=info.realMax）；随后 `qteInfo:getStatus()` 为 `QTE_SECOND=2` 时置 `enteredSecondStage=true`，为 `QTE_FIRST=1` 时清除（`FightEnum.lua` L1497-1501）。
- `playEffect390`（L2760-2762）与 `playEffect391`（L2764-2766）均调用 `updateClueInfo`（L2741-2758）：teamType 0 归一到 MySide；`cluePosition` 为空则返回；`FightTeamDataMgr:updateCluePosition`（L140-156）按 team 获取/创建 clueArea。`FightClueAreaInfoData:addClues/removeClues`（L53-79）按 `position` 查找/创建位置；`FightCluePositionData:addClue`（L36-50）同 uid 更新三字段否则追加，`removeClue`（L52-60）按 uid 删除；`FightClueData`（L7-21）字段 `uid/entityUid/clueId`，缺省 0。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `qteInfo`（team → `{max,energies,threshold,status,realMax}`）、`qteEnteredSecondStage`（默认 false）与 `clueArea`（team → position → canonical uid → `{uid,entityUid,clueId}`）。
   - BattleState 顶层输出排序 `qteInfo[]`（`{teamType,info}`）、`qteEnteredSecondStage`、`clueArea[]`（team → 排序 cluePositions → 排序 clues）。
2. **引擎**：
   - `384/385/386/387`：qteInfo 缺省/null no-op；对象必须含整数 max 与整数数组 energies，threshold/status/realMax 可选整数；teamType 0/缺省归一到 1、2 为敌方；整项替换队伍 QTE，status 2 置 true、1 置 false；事件 `qte-info-update`。
   - `390/391`：cluePosition 缺省/null no-op；对象 position 整数（缺省 0）、clues 数组；每个 clue 的 uid/entityUid 为字符串/整数、clueId 整数（缺省 0）；390 按 team/position 创建或更新同 uid 的 clue，391 仅在已存在 team/position 时按 uid 删除；事件 `clue-add`/`clue-remove`。
3. **测试**：
   - QTE：384/385/386 依次更新 team1/0→1/2，status 1→2→0，最终 team1 max20/energies[2]/threshold5/status2/realMax null、team2 max30、qteEnteredSecondStage=true；事件 3 条、字段与 JSON 正确。387 再更新 team1 status=1 → energies[2,2]/threshold6/realMax13 且标记清除。非法 energies 含字符串报 `INVALID_FIELD` 并保持原状态。
   - 线索：390 在 team1/position2 先新增 c1(uid字符串) 与 uid7(整数)，再更新 c1 clueId 99 并新增 c2；teamType0 写 position1，team2 写 position3；4 条事件，JSON clueArea 按 team/position 排序。391 删除 c1、缺失 uid 跳过、缺失 position no-op，最终 position2 只剩 c2 与 uid7、事件 changedCount=1；非整数 position 报 `INVALID_FIELD` 且状态不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **120 个处理器 / 244 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- QTE 仅记录权威 qteInfo 字段与第二段标记，不播动画、不推导 QTE 技能/伤害；`qteInfo` 缺省 no-op。
- 线索仅维护 team/position/uid 表，不触发线索玩法/胜负；`cluePosition` 缺省 no-op，391 不删除空 position 节点。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 40：召唤物、队伍能量与战斗任务（总支持 238 类型）

### 依据
- `playEffect134`（`FightCalculateDataMgr.lua` L1026-1040）：目标 `getSummonedInfo():addData(summoned)`；`FightEntitySummonedInfo:addData`（`FightEntitySummonedInfo.lua` L21-61）按 `info.uid` 写入 `{summonedId,level,uid,fromUid}`，其中 stanceId/stanceIndex 依赖召唤物配置表。
- `playEffect135`（L1042-1056）：`reserveId` 对应 uid，存在则 `removeData(uid)`；`playEffect136`（L1058-1073）存在则 `data.level += effectNum`。`removeData/getData` 见 L63-87。
- `playEffect167`（L1275-1290）：`entityMO:updateBuff(buff)`，与效果 7 相同。
- `playEffect275`（L1860-1864）：`ASFDDataMgr:changeEnergy(effectNum, effectNum1)`；`FightASFDDataMgr.lua` L45-59 仅对 `EntitySide.MySide=1`、`EnemySide=2` 累加 `mySideEnergy/enemySideEnergy`，其他 side 无操作。
- `playEffect323`（L2059-2068）：遍历 `fightTasks[]`，以 `taskId` 为键，`FightTaskData.New(v)`（`FightTaskData.lua` L7-15：taskId/status/values）经 `coverData` 覆盖 `tasks[taskId]`。

### 完成项
1. **状态结构/序列化**：
   - `EntityRuntime` 新增 `summoned`（canonical uid → 四字段对象），BattleState `entities[].summoned[]` 按 uid 排序输出。
   - `BattleRuntime` 新增 `asfdMySideEnergy/asfdEnemySideEnergy`（默认 0）与 `fightTasks`（taskId → `{taskId,status,values}`）；BattleState 顶层输出 `asfdEnergy{mySide,enemySide}` 与排序 `fightTasks[]`。
2. **引擎**：
   - 134：target + 可选 summoned 对象（缺省/null no-op）；uid 需字符串/整数，summonedId/level 整数，fromUid 可选字符串/整数；按 uid 写入四字段（重复 uid 覆盖），事件 `summoned-add`。
   - 135/136：target + reserveId（字符串/整数）；135 删除存在 uid，136 对存在 uid 加 effectNum（必填整数）；缺失 no-op，事件 `summoned-del`/`summoned-level-up`。
   - 167 纳入 `IsBuffEffect` 并复用 7 的 updateBuff 处理（存在才覆盖，owner 匹配同步 buffDict），事件 `buff-update`。
   - 275：effectNum/effectNum1 必填整数；仅 side 1/2 累加对应能量，其他 side 忽略；事件 `team-energy-change`。
   - 323：fightTasks 必填数组，每项对象需整数 taskId，status 可选整数、values 可选数组；按 taskId 覆盖 `{taskId,status,values}`，事件 `fight-task-update`。
3. **测试**：
   - 5+167：buff uid9100 count 1→2，buffDict count=2，167 事件为 buff-update。
   - 134：sum1 level2→level3（重复 uid 替换，replaced=false/true），136 +2→level5，sum2 level1；135 删除 sum1、第二次缺失 no-op，最终 summoned 只剩 sum2；JSON 排序正确；136 缺 reserveId 报 `MISSING_FIELD` 且状态不变。
   - 275：side1 +5、side2 -3、side9 无事件，最终 `asfdMySideEnergy=5/asfdEnemySideEnergy=-3`。
   - 323：首包 task2/task1 写入并按 id 排序，次包只更新 task2 的 status/values、task1 保持；缺 fightTasks 报 `MISSING_FIELD` 且状态不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **114 个处理器 / 238 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无残留进程。

### 边界
- 召唤物只保存权威事件四字段；不解析召唤物配置、不计算 stanceId/stanceIndex，也不触发召唤物技能/表现。
- ASFD 队伍能量仅累计事件增量，不参与技能求解或胜负；`fightTasks` 仅记录任务状态，不驱动额外战斗/AI。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 39：实体位置、助理 Boss CD 与卡牌热度（总支持 232 类型）

### 依据
- `playEffect206`（`FightCalculateDataMgr.lua` L1496-1512）：`reserveStr` 按 `|` 分段、每段 `entityId#position`，`position = tonumber(arr1[2]) or 1`，存在实体写入 `entity.position`，未知实体跳过。`FightEntityMO:init` L50-63 从 info.position 初始化。
- `playEffect207/208`（L1513-1560）：两者实现相同，先对可选 `targetId` 设置 `position=effectNum`，再按上述 reserveStr 规则处理列表。
- `playEffect252`（L1699-1702）：调用 `FightPaTaDataMgr:setCurrCD(effectNum)`，L76-78 写 `currCd = tonumber(cd)`。
- `playEffect308`（L1980-1986）：`cardHeatValue.id` 为键，`FightDataCardHeatValue.New`（`FightDataCardHeatValue.lua` L7-13：id/upperLimit/lowerLimit/value/changeValue）经 `coverData` 写入 `cardHeat.values[id]`。
- `playEffect309`（L1987-1998）：id=`effectNum`，delta=`effectNum1`；`values[id]` 缺失则返回，存在则 `data.value += delta`。

### 完成项
1. **状态结构/序列化**：
   - `EntityRuntime` 新增 `position=0`（预览 actor 可带 `position`），BattleState `entities[].position` 输出。
   - `BattleRuntime` 新增可选 `paTaCurrCd` 与 `cardHeat`（`teamType → id → {id,upperLimit,lowerLimit,value,changeValue}`）。
   - BattleState 顶层输出 `paTaCurrCd`（number/null）与排序 `cardHeat[]`（按 teamType、id 排序）。
2. **引擎**：
   - `206/207/208` 纳入白名单；`reserveStr` 解析按原版 `|` 分段、`#` 分 id/位置，位置缺省/非数字按 1；207/208 先改可选 target，未知实体跳过。事件 `entity-position-change`（changes 数组）。
   - `252` 要求整数 effectNum，设置 `paTaCurrCd`，事件 `assist-boss-skill-cd`。
   - `308` 要求 teamType 1/2 及 `cardHeatValue` 对象（id 必填整数，其余四字段可缺省为 0 或整数），整项写入并事件 `card-heat-init`（before/after 对象或 null）。
   - `309` 要求 teamType 1/2、effectNum/effectNum1 整数；仅 team/id 条目存在时 value 累加 delta，缺失 no-op，事件 `card-heat-change`。
3. **测试**：
   - 206 列表将 enemy-1/2/3 设为 2/3/1（`enemy-3#x` 按 1、missing 跳过）；207 将 target enemy-1 设 4、enemy-2 设 5；208 将 target enemy-3 设 6、enemy-1 无 `#` 设 1；最终 1/5/6，事件 changes 数 3/2/2，JSON position 一致。
   - 207 缺 effectNum 报 `MISSING_FIELD` 且位置不变。
   - 252 effectNum=3 → paTaCurrCd=3，事件与 JSON 正确。
   - 308/309：team1 写入 id2(8)/id1(4)，team2 写入 id1(5)；309 team1 id1 +3 得 7、team2 id1 -2 得 3、缺失 id99 无事件；5 条事件，JSON 按 team/id 排序。
   - 308 的 value 非整数字符串报 `INVALID_FIELD` 且已有值保持 7。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **108 个处理器 / 232 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- CLI `validate`/`replay` 退出 0；`interface_art.py` 返回 `OK (3 interfaces, 5 local assets)`。
- UI 回归 **79 passed, 0 failed**，16 张截图；`git diff --check` 退出 0；无 `re1999_win` 残留。

### 边界
- position 只是状态字段，不改变实体顺序/AI/攻击目标；未知实体按原版跳过。
- `paTaCurrCd` 不自动递减、不触发助理 Boss 技能；`cardHeat` 不推导抽牌/费用/技能。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 38：默认加牌、Rouge 队伍数据、PaTaScore 与终结技信息（总支持 226 类型）

### 依据
- `playEffect78`（`FightCalculateDataMgr.lua` L566-579）与 `playEffect191`（L1386-1399）：与 58 相同构造 `uid="0"`、`skillId=effectNum` 的 `CardInfo` 并 `table.insert` 到末尾，不调用合牌。
- `playEffect188/189/190`（L1368-1385）：通过 `getRougeExData/setRougeExData` 分别对 `FightEnum.ExIndexForRouge.MagicLimit=3`、`Magic=2`、`Coin=1` 加上 `effectNum`（`FightEnum.lua` L1070-1075）。
- `playEffect272`（L1833-1848）：`FightEnum.IndicatorId.PaTaScore=165`（`FightEnum.lua` L1004），`indicatorDict[id].num += effectNum`。
- `playEffect283`（L1909-1911）：`FightDataUtil.coverData(actEffectData.playerFinisherInfo, old)`（`FightDataUtil.lua` L31-86）用 incoming 对象替换；incoming 为 nil 时清空。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `rougeCoin/rougeMagic/rougeMagicLimit`（默认 0）与可选 `playerFinisherInfo`。
   - BattleState 顶层输出 `rougeExData{coin,magic,magicLimit}` 与 `playerFinisherInfo`（对象或 null）。
2. **引擎**：
   - `78/191` 纳入手牌效果与验证：version≥1 需 `teamType`，`effectNum` 必填整数；应用追加 `uid="0"`、`skillId=effectNum` 的默认牌且不合牌，事件 `hand-add-default-card`。
   - `188/189/190` 要求整数 `effectNum`，分别累加三个 Rouge 值，事件 `rouge-ex-change`（field=magicLimit/magic/coin，含 delta/before/after）。
   - `272` 要求整数 `effectNum`，累加 `indicatorDict[165]`，事件 `indicator-change`（indicatorId=165、mode=add）。
   - `283` 接受可选对象或 null：对象整项覆盖、null/缺省清除；非对象报 `INVALID_FIELD` 并原子拒绝；事件 `player-finisher-info`。
3. **测试**：
   - 78/191 连续追加两张默认牌，`uid="0"`、技能 ID 正确、不合牌；78 缺 effectNum 报 `MISSING_FIELD` 且手牌不变。
   - 依次执行 188+3、189+2、190+1、188-1，得 `rougeMagicLimit=2/rougeMagic=2/rougeCoin=1`。
   - 272 连续 +5/+3/-2 得 `indicatorDict[165]=6`，BattleState `indicators` 只含 165。
   - 283 首次写入对象（type/roundUseLimit/skills），第二次覆盖为 `{type:2,skills:[{id:202}]}` 且旧键移除，null 清除为 JSON null，数组载荷报 `INVALID_FIELD` 且状态不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **102 个处理器 / 226 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `rougeExData` 只建模 Coin/Magic/MagicLimit 三个索引，不解析 `exTeamStr` 的索引 4（SupportHeroSkill）或字符串格式；不驱动模式 UI/胜负。
- `272` 只写 PaTaScore 指标，不推导塔层玩法；`283` 只保存权威事件给出的对象，不计算终结技使用次数、可用性或回合限制。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 37：牌数加减/设置与 fightParams 累加（总支持 220 类型）

### 依据
- `FightFieldDataMgr:changeDeckNum(value)`（`FightFieldDataMgr.lua` L115-116）：`deckNum = deckNum + value`。
- `playEffect247`（`FightCalculateDataMgr.lua` L1667-1672）：`len = cardInfoList and #cardInfoList`，`changeDeckNum(len)`；`playEffect248`（L1674-1679）同但 `changeDeckNum(-len)`。
- `playEffect310`（L1999-2003）：`dirSetDeckNum(effectNum)`，即 `deckNum = effectNum`。
- `playEffect330`（L2090-2105）：`reserveStr` 经 `GameUtil.splitString2(reserveStr,true)` 拆成 `id#offset` 对；`fieldMgr.param[id] = (old or 0) + offset`。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `deckNum=0`、`fightParams`（id → value）；BattleState 顶层输出 `deckNum` 与按 id 排序的 `fightParams[]`（`{id,value}`）。
2. **引擎**：
   - `IsSupportedEffect` 纳入 `247/248/310/330`；247/248 仅在存在时校验 `cardInfoList` 为数组，按数组长度（缺省 0）加/减 `deckNum`，事件 `deck-num-change`（delta/before/after）。
   - 310 要求 effectNum 整数，设 `deckNum`，事件 `deck-num-set`。
   - 新增 `ParseInt64PairMap`，330 要求 `reserveStr` 为 `id#offset|...` 整数对，累加 `fightParams`，事件 `fight-param-change`（changes 含 id/delta/value），非法格式 `INVALID_FIELD` 原子拒绝。
3. **测试**：
   - 247 三个空对象 → deck+3；247 空数组 → +0；248 两个对象 → -2（deck=1）；310=7 → deck=7。
   - 330 "5#3|7#-2|5#4" → fightParams[5]=7、[7]=-2、changes 长度 3；BattleState deckNum=7、fightParams 两项按 5/7 排序。
   - 330 "#" → `INVALID_FIELD` 且状态不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **96 个处理器 / 220 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `deckNum`/`fightParams` 仅作为状态输出，不参与抽牌/洗牌/费用/胜负推导；247/248 只读取 cardInfoList 的数组长度，不解析卡牌字段（与原版 `#cardInfoList` 用法一致）。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 36：韧性重置、手牌插入、counter 与实体状态（总支持 216 类型）

### 依据
- `playEffect375`（`FightCalculateDataMgr.lua` L2628-2646）：target；`reserveStr` 为空时两项韧性=0、`isBroken=false`；非空时按 `|` 拆段，`isBroken = arr[3]=="1"`，`arr[1]` 再按 `,` 拆成 point/value，缺失默认 0。
- `playEffect378`（L2613-2623）：`cardChangeIsMySide` 通过后，用 `cardInfo` 构造 CardInfo，`table.insert(handCard, effectNum, cardData)` 插入指定 1 起位置；没有合牌调用。
- `playEffect381`（L2651-2656）：`counterMgr:setCounter(effectNum, reserveStr)`。
- `playEffect389`（L2731-2739）：target 的 `entityMo:setStatus(effectNum)`（`FightEntityMO:setStatus` L1429-1431 直接赋值；EntityStatus 0 Normal/1 Dying/2 Dead）。

### 完成项
1. **状态结构/序列化**：
   - `EntityRuntime` 新增 `status=0`（预览 actor 若有 status 则带入）；BattleState `entities[]` 输出 `status`。效果 9 DEAD 同时令 `status=2`。
   - `BattleRuntime` 新增 `counterDict`（counterId → string）；BattleState 顶层输出按 id 排序的 `counters[]`（`{id,value}`）。
2. **引擎**：
   - `IsTargetEffect`/验证目标组纳入 `375/389`；375 校验非空 reserveStr 第 1 段为两个整数，应用空串清零/false，否则设置两项与 `isBroken=(第三段=="1")`，事件 `toughness-reset`。
   - `IsHandEffect` 及 cardInfo 验证分支纳入 `378`；要求 `effectNum` 正整数，应用只在 `1..hand.size()+1` 插入，越界记 `SKIPPED_INSERT_INDEX_MISSING`，不自动合牌，事件 `hand-insert`。
   - `IsSupportedEffect` 纳入 `381`；验证 effectNum/ reserveStr 类型，应用 `counterDict[effectNum]=reserveStr`，事件 `counter-change`（before/after）。
   - 389 设 `status=effectNum` 且 `dead=(effectNum==2)`，事件 `entity-status-update`（before/after）。
3. **测试**：
   - 375：先破韧（point=-2/value=-4/broken=true）→ `"7,9|0"` 得 7/9/false → `"3,4|0|1"` 得 3/4/true → 空串归 0/0/false。
   - 378：手牌 `[A,B]` 插入 `cardInfo=A` 于 index2 → `[A,A,B]` 不合牌。
   - 381：id5 先 "abc" 后 "def" → counterDict[5]="def"，事件 before abc/after def；stateJson `counters=[{id:5,value:def}]`。
   - 389：enemy-1 status=2 时 dead=true、status=0 时 dead=false，BattleState status 同步。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **92 个处理器 / 216 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 375 只执行字段设置，不推导韧性上限/破韧触发；378 插入位置越界跳过（原版 table.insert 会报错）；381 counter 仅输出字符串 map；389 只同步 `status/dead`，不触发死亡/复活业务事件。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 35：indicator 增清与 buffActInfo 更新（总支持 212 类型）

### 依据
- `playEffect117`（`FightCalculateDataMgr.lua` L866-889）：`targetId` 经 `tonumber` 作为 indicatorId；`configEffect=60016`（AddIndicator）时若不存在条目先建 `{num=0,id}`，再对 id 4/6/168 执行 `num += effectNum`，其他 id 直接 `num = effectNum`；`configEffect=60017`（ClearIndicator）删除条目；其他 configEffect 不处理。
- `playEffect350`（L2156-2214）：target 的 `buffDic[reserveId]` 得 buff；`buffActInfo` 必须存在；在 `buff.actInfo` 中找 `actId == buffActInfo.actId` 的项（当 actId==1131 时还要求两者 `strParam` 的 `#` 首段相同），找到则 `coverData(buffActInfo, actInfoData)` 整项覆盖，否则 `table.insert(actInfo, copyData(buffActInfo))`。

### 完成项
1. **引擎**：
   - `IsSupportedEffect` 纳入 `117/350`；350 允许并校验 `buffActInfo` 载荷（actId 整数，param 可选整数数组，strParam 可选字符串），117 校验 targetId 为十进制 id、configEffect/effectNum 若给出为整数。
   - 117 分支：60016 按 id 4/6/168 累加、其他设值；60017 删除；事件 `indicator-change`（mode add/clear，before/after）。
   - 350 分支：target + reserveId 找 target.buffs 中 Buff；遍历 `actInfo` 找匹配（1131 比较 strParam 首段）；命中整项覆盖（updated=true），否则追加（appended=true）；owner 匹配时同步 `buffDict[key]`；事件 `buff-actinfo-update`（actInfoCount）。
2. **测试**：
   - 117：168 连续 +5/+7 → 12；id 10 先设 4 再设 2，最后 60017 清除；5 条事件及 after/mode 断言。
   - 350：buff uid 9003 初始含 1131(strParam "1#old",param1) 与 1200(param9)；随后更新 1131→"1#new"/2、1200→"y"/7、追加 1300、追加 1131("2#other")，最终 actInfo 4 项且 buffDict actInfo 同步 4 项；事件 updated/appended 标记正确。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **88 个处理器 / 212 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 350 只修改 target 自身的 `buffs` 与匹配 owner 的 `buffDict` 快照；若目标 Buff 无 `actInfo` 数组则跳过（原版会访问该字段，服务器正常 Buff 带 actInfo）。
- 117 的 Add/Clear 仅处理 60016/60017，其他 configEffect 不产生效果；indicator 仅状态输出，不驱动 UI/胜负。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 34：手牌能量、Buff 更新别名与 indicator 计数（总支持 210 类型）

### 依据
- `playEffect338`（`FightCalculateDataMgr.lua` L2118-2138）：`reserveStr` 经 `getSplitString2Cache(reserveStr,true)` 拆成 `index#changeValue` 列表（默认分隔 `|`/`#`）；对每个存在的 1 起手牌下标 `cardMo.energy += changeValue`；不绑定 teamType、不合牌。
- `playEffect349`（L2140-2154）：target + buff，`entityMO:updateBuff(buff)`，与 7 相同。
- `playEffect354`（L2421-2435）：`indicatorDict[FightEnum.IndicatorId.TowerDeep(166)].num += effectNum`（不存在时先建 `{num=0,id=166}`）。
- `playEffect363`（L2462-2477）：`targetId` 经 `tonumber` 作为 `indicatorDict` 的 id；条目不存在时建 `{num=0,id}`，然后 `num += effectNum`。

### 完成项
1. **状态结构/序列化**：
   - `BattleRuntime` 新增 `indicatorDict`（`indicatorId → num`）；BattleState 顶层新增按 id 排序的 `indicators[]`（`{id,num}`）。
2. **引擎**：
   - 新增 `ParseCardEnergyChanges`，要求 `index#delta|...` 每项为 1 起正整数 + 整数 delta；338 应用修改有效手牌 `energy`，事件 `card-energy-change`（changes/handSize），越界下标跳过、不合牌。
   - `IsBuffEffect` 纳入 `349`，应用复用 7 的 `updateBuff` 分支并在 owner 匹配时同步 `buffDict`；事件 `buff-update/effectType=349`。
   - `IsSupportedEffect` 纳入 `354/363`；354 直接累加 `indicatorDict[166]`；363 验证 `targetId` 为十进制指标 id，应用累加 `indicatorDict[id]`；两者事件均 `indicator-change`（indicatorId/before/after）。
3. **测试**：
   - 手牌 `[A,B]` + 338 `reserveStr="1#3|2#-1"` → energy 3/-1、事件 changes 长度 2；非法 `"1"` 报 `INVALID_FIELD` 且手牌 energy 不变。
   - Buff 5 uid 9002 count1 + 349 count2 → live buff 与 buffDict count=2、事件 buff-update effectType=349。
   - 354(+5) + 363 id4(+3,+2) → indicatorDict[166]=5、indicatorDict[4]=5、BattleState `indicators` 两项按 id 4/166 排序。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **86 个处理器 / 210 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 338 只修改 `CardState.energy`，不推导能量用途/费用；349 仅复用 updateBuff 的 raw 字段覆盖；indicator 仅状态输出，不驱动 UI 或胜负判断。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 33：powerInfo 上限/数值/刷新（总支持 206 类型）

### 依据
- `playEffect127`（`FightCalculateDataMgr.lua` L933-946）：target 存在、`configEffect` 为 powerId、`powerInfos[powerId]` 存在时 `changePowerMax(powerId, effectNum)`（`FightEntityMO` L777-781：`max += offset`）。
- `playEffect128`（L948-963）：target 存在且 `powerInfos[powerId]` 存在时 `powerData.num = old_num + effectNum`。
- `playEffect295`（L1950-1962）：target 存在且带 `powerInfo` 时 `refreshPowerInfo(powerInfo)`（`FightEntityMO` L757-761：`FightPowerInfoData.New(info)` 后 `coverData` 到 `_powerInfos[powerId]`；`FightPowerInfoData` 只有 `powerId/num/max`）。

### 完成项
1. **状态结构/序列化**：
   - 新增 `PowerInfoState{powerId,num,max}`；`EntityRuntime.powerInfos` 为 `powerId → PowerInfoState` 映射。
   - 预览 actor 若带 `powerInfos[]` 则解析初始化；BattleState `entities[].powerInfos[]` 按 powerId 排序输出 `{powerId,num,max}`。
2. **引擎**：
   - `IsTargetEffect`/验证目标组纳入 `127/128/295`；127/128 要求 `configEffect` 为整数，295 允许并校验 `powerInfo` 对象及其 `powerId/num/max` 三整数。
   - 应用：127 存在则 `max += effectNum`（事件 `power-max-add`），128 存在则 `num += effectNum`（事件 `power-change`），不存在时 no-op；295 按 powerId 整项替换并输出 before/after/null，事件 `power-info-change`。
3. **测试**：
   - 手动给 enemy-1 初始化 powerId 1（num=2,max=10）；一包中 127(+5)→max15、128(+3)→num5、295 powerId2(7/9) 新增 → 三条事件、JSON powerInfos 两项且排序正确。
   - 缺 `powerInfo` 的 295 报 `MISSING_FIELD`，整包拒绝、原 powerInfos 不变。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **82 个处理器 / 206 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `powerInfos` 仅建模 `FightPowerInfoData` 的 `powerId/num/max` 与直接更新；不建模 `powerInfo` 之外的强度/应激 UI 或费用推导。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 32：Common 激情上限与唯一技能费用（总支持 203 类型）

### 依据
- `playEffect91`（`FightCalculateDataMgr.lua` L648-664）：target 存在、`entityMO.exPointType == FightEnum.ExPointType.Common(0)`、无 `BuffType_SpExPointMaxAdd` 时 `changeExpointMaxAdd(effectNum)`；`FightEntityMO:changeExpointMaxAdd` L505-513 仅 Common 下执行 `expointMaxAdd = (expointMaxAdd or 0) + num`（本引擎不建模 Buff Feature 检查，按无该 Feature 处理）。
- `playEffect113`（L843-855）：target 存在且 `exPointType == Common(0)` 时 `changeServerUniqueCost(effectNum)`；`FightEntityMO:changeServerUniqueCost` L529-535 执行 `exSkillPointChange = getExpointCostOffsetNum() + num`。

### 完成项
1. **状态结构/序列化**：
   - `EntityRuntime` 新增 `exPointType=0`、`expointMaxAdd=0`、`exSkillPointChange=0`；预览 actor 若带同名字段则初始化。
   - BattleState `entities[]` 输出 `exPointType/expointMaxAdd/exSkillPointChange`。
2. **引擎**：
   - `IsTargetEffect`/验证目标组纳入 `91/113`；应用时若 `exPointType != 0` 则跳过并记 `SKIPPED_NON_COMMON_EXPOINT`，否则 91 累加 `expointMaxAdd`、113 累加 `exSkillPointChange`，事件分别为 `ex-point-max-add`/`ex-skill-point-change`（before/after）。
3. **测试**：
   - Common 下 91+2、113-1 → expointMaxAdd=2、exSkillPointChange=-1、两条事件与 BattleState JSON 均正确。
   - 手动将 enemy-1.exPointType=1 后再发 91+5/113+5 → 状态不变、events 为空、skipped 含 `SKIPPED_NON_COMMON_EXPOINT`。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **79 个处理器 / 203 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `expointMaxAdd`/`exSkillPointChange` 只作为状态输出，不重新计算 `getMaxExPoint()`/技能费用；不建模 `BuffType_SpExPointMaxAdd` 的提前返回条件（按不存在该 Buff Feature 处理）。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 31：储存激情、极化等级、回合偏移与额外职业弱点（总支持 201 类型）

### 依据
- `playEffect214`（`FightCalculateDataMgr.lua` L1570-1581）：取 target 后 `targetEntityMO:changeStoredExPoint(effectNum)`（`storedExPoint += offsetNum`，`FightEntityMO` L855-857）；若 `actEffectData.buff` 存在则 `entityMO:updateBuff(buff)`。
- `playEffect291`（L1925-1927）：`self.dataMgr.tempMgr.simplePolarizationLevel = actEffectData.effectNum`。
- `playEffect356`（L2455-2457）：`fieldMgr.maxRoundOffset = fieldMgr.maxRoundOffset + actEffectData.effectNum`。
- `playEffect368`（L2495-2509）：取 target，`reserveStr` 逗号拆为数字列表，`tabletool.clear(entityMO.weakCareers)` 后逐项插入。

### 完成项
1. **状态结构/序列化**：
   - `EntityRuntime` 新增 `storedExPoint=0`、`weakCareers[]`；BattleState `entities[]` 输出两项。
   - `BattleRuntime` 新增 `simplePolarizationLevel=0`、`maxRoundOffset=0`；BattleState 顶层输出。
2. **引擎**：
   - `IsTargetEffect`/验证目标组纳入 `214/368`；214 允许可选 `buff` 载荷并在验证阶段检查对象/uid/buffId；store 分支给 `storedExPoint += effectNum`，若 buff 存在则更新 target 现有 Buff（同 7，不新增注册，owner 匹配时同步 buffDict）；事件 `ex-point-overflow-bank`。
   - 368 验证 `reserveStr` 为逗号分隔整数列表（可空），应用整表替换 `weakCareers`，事件 `career-weak-set`（before/after 数组）。
   - `IsSupportedEffect` 纳入 `291/356`；应用分别设 `simplePolarizationLevel=effectNum`、累加 `maxRoundOffset += effectNum`，事件 `simple-polarization-level`/`max-round-offset`；effectNum 若提供必须为整数。
3. **测试**：
   - 一包中 291=3、356=2、368 `"1,2,3"`、效果 5 种 uid 9001 count=1、214 effectNum=7 带 buff count=2 → 状态/事件/BattleState JSON 检查；buff 与 buffDict count 均为 2。
   - 第二包 368 空串清空 weakCareers、214 无 buff +5 → storedExPoint 7→12。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§4/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **77 个处理器 / 201 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 这些字段仅作为 BattleState 状态输出：`storedExPoint` 不自动转入 exPoint，`maxRoundOffset` 不参与胜负/回合上限推断，`weakCareers` 不参与伤害计算，`simplePolarizationLevel` 不驱动 UI。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 30：职业、临时牌标记与可升级 ID（总支持 197 类型）

### 依据
- `playEffect97`（`FightCalculateDataMgr.lua` L700-708）：取 target 后执行 `entityMO.career = actEffectData.effectNum`。
- `playEffect141`（L1087-1103）：`cardChangeIsMySide` 通过后，`reserveStr` 经 `#` 拆为 1 起手牌下标，存在的 `handCard[v].tempCard = true`；没有合牌调用。
- `playEffect174`（L1342-1350）：取 target 后执行 `entityMO.canUpgradeIds[actEffectData.effectNum] = actEffectData.effectNum`。
- `FightCardModel.combineTwoCard` L496：合牌结果 `afterCombine.tempCard = false`。

### 完成项
1. **状态结构/序列化**：
   - `CardState` 新增 `tempCard=false`；`ParseCardInfo` 接受可选 `tempCard`（bool/int），`CardStateToJson` 输出；`CombineCards`/`CombineUniversalIntoCard` 均把结果 `tempCard=false`。
   - `EntityRuntime` 新增 `career=0` 与 `canUpgradeIds` 集合；`BattleState.entities[]` 输出 `career` 与排序后的 `canUpgradeIds[]`；预览 actor 若角色 `identity.career` 存在则带入初始 `career`。
2. **引擎**：
   - `IsTargetEffect`/验证目标组纳入 `97/174`；应用分支分别产生 `career-change`（before/after）与 `notify-upgrade-hero`（effectNum、added、canUpgradeIds 数组）。
   - `IsHandEffect`/验证纳入 `141`：`version>=1` 要求 `teamType`，`reserveStr` 必须为 `#` 分隔正整数；应用在通用 hand 检查后标记有效下标的 `tempCard=true`，事件 `hand-temp-mark`（markedIndexes/handSize），不合牌。
3. **测试**：
   - 154 种子 `[A,B,A]` + 141 `reserveStr="1#3"` → hand[0]/[2] tempCard=true、[1] false，事件 markedIndexes 长度 2，BattleState hand 输出 `tempCard`。
   - 154 种子 `[A,A]` + 141 "1#2" + 153 → 合为 `A2` 且 `tempCard=false`。
   - 97（career=5）+174（effectNum=3066）→ event/状态检查；BattleState JSON `entities[1].career=5`、`canUpgradeIds[0]=3066`。
4. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **73 个处理器 / 197 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `career`/`canUpgradeIds`/`tempCard` 仅作为 BattleState 状态字段输出；未据此实现属性克制、升级商店或 UI 展示/交互。预览的 `career` 只从角色 `identity.career` 读取，缺失时为 0。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 29：BFSG 删牌 / 整手替换别名 / 韧性设置与累加（总支持 194 类型）

### 依据
- `playEffect157`（`FightCalculateDataMgr.lua` L1227-1241）：`version>=1` 且 `teamType != MySide` 时返回；取 `hand[effectNum]` 存在则 `table.remove`，不调用合牌。
- `playEffect360`（L2444-2446）：直接 `self:playEffect154(actEffectData)`，即 `cardInfoList` 整手替换、不要求 teamType、不自动合牌。
- `playEffect369`（L2511-2522）：`reserveStr` 逗号拆为两项，`toughnessPoint=arr[1]`、`toughnessValue=arr[2]`、`isBroken=false`。
- `playEffect370`（L2524-2534）：同格式两项分别累加到 `toughnessPoint/toughnessValue`。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 新增 `ParseCommaInt64Pair`，要求 `reserveStr` 正好两个十进制整数（可为负）；格式错误在验证阶段报 `INVALID_FIELD`，整包原子拒绝。
   - `IsHandEffect` 纳入 `157`；验证 switch 为 `157/258` 增加版本化 `checkTeamType()`；应用在通用 hand teamType 检查后新增 157 分支：`effectNum` 1 起下标、存在删除、越界 no-op、事件 `hand-remove`、无 `handSizeAfterCombine`。
   - `IsSupportedEffect` 纳入 `360`；验证 `cardInfoList`/collect ignored 放行 360，应用复用 `154/274/276` 的整手替换分支（事件 `hand-replace-all`，不自动合牌）。
   - `IsTargetEffect` 纳入 `369/370`；验证解析 `reserveStr` 两整数；应用 369 设置 `toughnessPoint`/`toughnessValue` 并置 `isBroken=false`（事件 `toughness-recover`），370 分别累加两项（事件 `toughness-change`），事件均含 before/after 与 broken 状态。
2. **测试（`app/src/tests/main.cpp`）**：
   - 157：v3 `[A,B,A]`、teamType=1、effectNum=2 → `[A,A]` 保持不合牌；teamType=2 跳过并记 `SKIPPED_OTHER_SIDE_HAND_EFFECT`。
   - 360：v3 用 `[A,A,B]` 整手替换后保持 3 张不合牌。
   - 369/370：先以 hurtInfo 造成 `toughnessValue=-4/toughnessPoint=-2/isBroken=true`，369 `reserveStr="7,9"` → point=7/value=9/broken=false；370 `reserveStr="3,-2"` → point=10/value=7；非法 `reserveStr="1"` 报 `INVALID_FIELD` 且状态不变。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **70 个处理器 / 194 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 157 仅删除单张手牌，不建模 BFSG 上游出牌流程；360 仅复用 154 的整手替换，不建模 Rouge2 音乐卡数据；369/370 只改 `EntityRuntime` 的两项韧性与 `isBroken`，不推导韧性上限/UI 展示。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 28：发牌/删牌/Buff 更新别名（总支持 190 类型）

### 依据
- `playEffect233`（`FightCalculateDataMgr.lua` L1593-1595）直接调用 `distribute(beforeCards1, teamACards1)`，与 59 相同，不要求 teamType。
- `playEffect258`（L1742-1754）在 `teamType ~= MySide` 时返回（不依赖版本）；`effectNum` 为 1 起下标，存在则 `table.remove(handCard,index)`，不存在则 no-op；没有合牌调用。
- `playEffect234`（L1597-1611）、`playEffect306`（L1964-1978）、`playEffect326`（L2074-2088）均取 target + buff 并调用 `entityMO:updateBuff(buff)`，与 7 相同。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - `IsSupportedEffect` 纳入 `233`；`233` 复用 59 的 `ReadHandDistribution(beforeCards1/teamACards1)` + `DistributeHand` 路径（含覆盖→追加→相邻合牌），事件 `hand-distribute`、`group=1`、`automatic=false`。
   - `IsHandEffect` 纳入 `258`（version>=1 时要求 teamType）；应用在 270 后单列分支，**所有版本**均检查 teamType=1，否则记 `SKIPPED_OTHER_SIDE_HAND_EFFECT`；有效 1 起下标删除单牌、不自动合牌，越界 no-op，事件 `hand-remove`（无 `handSizeAfterCombine`）。
   - `IsBuffEffect` 纳入 `234/306/326`，验证要求 target + buff；应用复用 7 的 `updateBuff` 全字段覆盖分支，并在 owner 匹配时同步 `buffDict` 快照；不新增注册表项。
2. **测试（`app/src/tests/main.cpp`）**：
   - 233：`beforeCards1=[A,A]` → `[A2]`、事件 `effectType=233/group=1`。
   - 258：v3 种子 `[A,B,A]`，teamType=1、effectNum=2 → `[A,A]` 保持两张不合牌；teamType=2 跳过并记录跳过码。
   - 234/306/326：effect5 种子 uid `8001` count=1 后依次更新为 2/3/4，最终 live buff 与 `buffDict` 的 count 均为 4，3 条 `buff-update` 事件。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（§3.5/§10/§11/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 **66 个处理器 / 190 个类型**。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `233` 只读第 1 组 `beforeCards1/teamACards1`；`258` 只删除单张手牌且不建模 `ZXQ` 上游模式规则；`234/306/326` 仅复用 `updateBuff` 的 raw 字段覆盖，Buff Feature/exPoint/费用推导仍未建模。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 27：`reduceTeamShareShieldBuffMap` 团队分摊护盾

### 依据
- `FightCalculateDataMgr:processHurtInfo` L96-121：`reduceTeamShareShieldBuffMap` 按 `|` 拆项，每项 `buffUid#offset`；`getBuffMo(tab[1])` 查 `FightCalculateDataMgr.buffDict`；存在时遍历 `buff.actInfo`，对每个 `actId==1125` 且 `param[1]` 存在的项执行 `param[1] = value - offset`，并累加 `hurtInfo.reduceTeamShareShield`。
- `FightCalculateDataMgr.buffDict` 只在 `playEffect5` L173-175 注册（`buffDict[buff.uid] = entityMO.buffDic[buff.uid]`），在 `playEffect6` L191-192 清除；`playEffect56` 只调用 `delBuff`、不清除 `buffDict` 引用。

### 完成项
1. **引擎（`battle_replay.hpp/.cpp`）**：
   - `BattleRuntime` 新增 `buffOwners`（canonical uid → owner entityId）与 `buffDict`（canonical uid → Buff 对象快照）；effect 5 写入、effect 6 清除、effect 56 仅删实体 Buff 并保留注册表对象、effect 7 在 owner 匹配时同步对象。
   - `ParseAbsorbHurtParam` 解析 `reduceTeamShareShieldBuffMap` 为 `{buffUid,offset}` 列表（无 `#` 默认 0；非法 offset 报 `INVALID_HURT_ABSORB_PARAM`），移除 `UNSUPPORTED_HURT_ABSORB_TEAM_SHARE`。
   - `ApplyHurtInfo` 接收 `BattleRuntime&`，按 string/integer uid 查找 owner 并从 `buffDict` 取 Buff 对象，遍历所有 `actInfo[].actId==1125` 的整数 `param` 首项直接减 offset；修改后若 owner 实体仍存活则回写 `entity.buffs`；缺失 Buff/actInfo/param 或非整数项跳过（对应原版 nil/if 分支）。`HurtOutcome`/事件/`hurt` 输出新增 `reduceTeamShareShield`。
2. **测试（`app/src/tests/main.cpp`）**：
   - Buff 5 加 uid `7001` 到 ally-1，actInfo 含两个 1125（param 30/10）和一个 9999（param 5）→ `buffOwners["s:7001"]=="ally-1"`；team map `"7001#12|missing#5"` → 两个 param 变为 18/-2，其他 actId 保持 5，缺失 uid 忽略，`reduceTeamShareShield=24`、`reduceShield=0`。
   - Buff 56 删除实体 Buff 后，`buffDict` 对象仍在；再次吸收 `"7001#3"` → 两个 1125 项各减 3，param 15/-5、sum=6，但实体 `buffs` 为空（保留原版引用语义）；Buff 6 清除后再次吸收为 no-op。
   - 非法 team map offset → `INVALID_HURT_ABSORB_PARAM`。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（HurtInfo、说明、错误码/映射/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `buffDict`/`buffOwners` 只投影 `FightCalculateDataMgr` 的注册表：只在 effect 5 写入、effect 6 清除；预览初始 Buff 不自动进入注册表（与原版 `buffDict` 只由 playEffect5 写入一致）。Buff 7 仅当 owner 匹配时同步注册表对象。
- team map 只改 `actId==1125` 的整数 `param` 首项，不实现亚米护盾 UI 刷新/表现层；`damage` 仍仅展示不参与 HP 计算。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 26：`absorbHurtParam` 普通护盾扣除

### 依据
- `FightCalculateDataMgr:processHurtInfo`（`work/battle-analysis/lua-src/modules/logic/fight/model/data/FightCalculateDataMgr.lua` L74-122）：先按 `hurtInfo.reduceHp` 调 `setHp`、处理韧性/broken，随后 `hurtInfo.reduceShield = 0`；`absorbHurtParam` 非空时 `hurtInfo.analysed = true` 并 `cjson.decode`；`reduceShieldBuffMap` 按 `|` 拆项，每项 `buff#offset` 取 `tab[2] or 0`，把 offset 累加到 `reduceShield`，并执行 `entityMO.shieldValue = entityMO.shieldValue - offset`（直接减法、不夹值）。
- 同一函数 L96-121 的 `reduceTeamShareShieldBuffMap` 会按 `buffUid#offset` 查找 `buffDict`，修改 Buff `actInfo` 中 `actId==1125` 的 `param[1]` 并累加 `reduceTeamShareShield`；当前引擎没有该全局 `buffDict`/actInfo 数据模型，继续保持 fail-closed。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 新增 `ParseAbsorbHurtParam`：解析 `absorbHurtParam` 内嵌 JSON 对象；支持 `reduceShieldBuffMap` 的 `|`/`#` offset（无 `#` 时按原版默认 offset 0）；空串/空 map 不改变护盾；非字符串或非法 JSON/对象/字段/offset 报 `INVALID_HURT_ABSORB_PARAM`（非字符串为 `INVALID_FIELD`）；`reduceTeamShareShieldBuffMap` 非空报 `UNSUPPORTED_HURT_ABSORB_TEAM_SHARE`。
   - `HurtOutcome` 新增 `shieldBefore/shieldAfter/reduceShield/absorbAnalysed`，事件及 `hurt` 输出同步；`ApplyHurtInfo` 在 HP/韧性/broken 之后逐项累加 `reduceShield` 并直接扣减 `shieldValue`（不夹值、允许负值）。合法对象无 map 时只标记 `absorbAnalysed=true`，不改变护盾。
   - 未实现团队分摊护盾的 Buff `actInfo` 修改，遇到非空 `reduceTeamShareShieldBuffMap` 整包拒绝，避免静默忽略。
2. **测试（`app/src/tests/main.cpp`）**：
   - 40 盾 + `reduceHp=-10` + `reduceShieldBuffMap="buffA#15|buffB#10"` → HP 11644、盾 15、`reduceShield=25`、`absorbAnalysed=true`。
   - 合法对象无 map → 盾 15 不变、`reduceShield=0`；盾 15 再扣 20 → -5（不夹值）。
   - `absorbHurtParam:"not-json"` → `INVALID_HURT_ABSORB_PARAM`；`reduceTeamShareShieldBuffMap:"buff#5"` → `UNSUPPORTED_HURT_ABSORB_TEAM_SHARE`，均不改状态。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md`（HurtInfo、说明、错误码/映射/变更记录）、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- `reduceTeamShareShieldBuffMap`（Buff `actInfo` 1125 团队分摊护盾）仍 fail-closed；需要全局 buff 字典与 actInfo 数据模型后再实现。
- `damage` 仍仅展示不参与 HP 计算；`reduceHp` 的 HP 落账先于护盾扣除，与原版 `processHurtInfo` 顺序一致。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 维护者追加：接口美术自包含与启动加载

### 要求
- 维护者要求接口保存美术资源：创作新角色仍需要制作独立美术，不能复用原版资源；应用启动时也应从接口读取美术资源。

### 完成项
1. **接口 schema（`app/data/characters/*.json`、`app/data/stages/*.json`）**：
   - 角色 `art.resources` 与关卡顶层 `art.resources` 为**必填**；`root` 是 `resources/interfaces/...` 下的安全相对目录；`files[]` 给出本接口文件路径、字节数和 64 位小写 SHA-256；`assets[]` 使用 Spine/Image 资源描述并只引用本接口文件。
   - 角色 `art.battleAssetId`/`portraitAssetId`、关卡 `chapter.coverAssetId`/`scene.backgroundAssetId` 必须在本接口 `art.resources.assets` 中声明。新角色/新关卡必须携带自己的美术文件，不能只填写原版包或其他接口的 assetId。
2. **引擎启动加载（`app/src/engine`）**：
   - `ResolvedAsset` 新增 `sourceInterface`；`ResourceRegistry::AddInterfaceResources` 验证根目录位于 `resources/interfaces/`、**各接口根目录唯一且不相互嵌套（`INTERFACE_ART_ROOT_CONFLICT`）**、目录存在且非符号链接、`files` 非空/路径安全且唯一/文件存在/字节数匹配/SHA-256 实际匹配（Windows CNG/BCrypt，`bcrypt.lib`）、`assets` 非空/ID 与 usage 必填/字段完整/引用文件已声明/assetId 全局唯一。
   - `Engine::Load` 先读取 `installed-packs.json`（允许空列表），再逐个角色/关卡调用 `AddInterfaceResources`，注册 `origin="interface"`、`sourceInterface=<接口ID>`、`packVersion="0.1"`；缺少 `art.resources` 报 `INTERFACE_ART_MISSING`，路径/大小/哈希/引用不合格时拒绝加载并给出对应诊断。
   - `catalog.assets` 的 `ToWebJson` 输出 `origin`、`sourceInterface`，资源 URL/路径指向 `interfaces/...`，前端无需再依赖旧 Resource Pack 目录。
3. **迁移与工具**：
   - 现有 37、河盗、关卡 10805 的美术文件复制到 `app/resources/interfaces/characters/character_37/files/...`、`.../characters/enemy_180201/files/...`、`.../stages/stage_10805/files/...`，并内嵌到三份接口 JSON；`installed-packs.json` 的官方/派生条目已清空，旧 `art/`、`custom/` 包仅保留为迁移/暂存来源。
   - `app/tools/build_initial_content.py` 用 `interface_art_resources()` 复制文件并生成内嵌清单，重建内容不会丢失资源；新增 `app/tools/interface_art.py` 离线校验路径/大小/SHA-256/未声明文件/类型/assetId 归属。
   - 文档同步：`docs/INTERFACE_CHANGES.md`、`docs/RESOURCE_IMPORT_INTERFACE.md`、`docs/HANDOFF_INTERFACE_ART_CONTENT.md`、`docs/HANDOFF_WINDOWS.md`、`app/README.md`。

### 验证
- `python app\tools\interface_art.py`：`interface art: OK (3 interfaces, 5 local assets)`。
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`；C++ 测试验证 `sourceInterface`、缺少 `art.resources` 拒绝、SHA-256 不匹配拒绝、两个接口共用根目录拒绝。
- Debug `re1999_cli catalog`：5 个资产全部 `origin=interface`，`sourceInterface` 分别为 `character.37` / `enemy.180201` / `stage.10805`，路径均以 `interfaces/...` 开头。
- UI 回归在迁移后重跑：**79 passed, 0 failed**，16 张截图；Spine/图片从接口目录加载并正常渲染。

### 边界
- 启动校验确认资源清单、路径安全、引用完整性、文件大小与 SHA-256，不验证 Spine/PNG 的语义/视觉质量；离线 `interface_art.py` 另外检查未声明文件。
- 旧 Resource Pack 目录未删除，但不在 `installed-packs.json` 中注册，运行时不读取；`ResourceRegistry::Load` 仍支持以后显式安装包。
- 无 VFX 资源，特效位继续留空；无真实 `stage.10805` 权威回合包/服务。

## 2026-12-29 目标 Round 25：手牌覆盖 170 与按索引删除 270

### 依据
- `FightCalculateDataMgr:playEffect170`（`work/battle-analysis/lua-src/modules/logic/fight/model/data/FightCalculateDataMgr.lua` L1297-1309）与 `playEffect156` 相同：`cardChangeIsMySide` → `effectNum` 下标取牌 → `FightDataUtil.coverData(FightCardInfoData.New(cardInfo), cardData)`；不调用合牌。
- `playEffect270`（同文件 L1812-1821）：直接取手牌，`string.splitToNumber(reserveStr, "#")` 得到 1 起下标，按 `for i = #handCard, 1, -1` 逆序删除命中的牌；没有 `cardChangeIsMySide`，没有合牌。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - `IsHandEffect` 纳入 170（版本 ≥1 时要求 `teamType=1`）；验证复用 156 的 `effectNum` + `cardInfo` 解析，应用复用 `hand-replace` 分支（越界记 `SKIPPED_HAND_INDEX_MISSING`），不自动合牌。
   - `IsSupportedEffect` 纳入 270；验证允许 `reserveStr`，应用在 no-op 之后、一般手牌效果之前单独按 `#` 下标逆序删除，事件 `hand-remove`，不检查 `teamType`、不写 `handSizeAfterCombine`、任何版本不合牌。
2. **测试（`app/src/tests/main.cpp`）**：
   - 170：v3 种子 `[A,B]`，以 `cardInfo=A` 覆盖第 2 张 → `[A,A]` 不合牌，事件 `hand-replace`（`handIndex=2/skillIdAfter=A`）；越界 99 跳过并记 `SKIPPED_HAND_INDEX_MISSING`。
   - 270：v3 种子 `[A,B,A,B]` 后以 `reserveStr="2#4"` 删除 → `[A,A]` 不合牌，事件 `hand-remove`（before=4/after=2，无 `handSizeAfterCombine`）。
3. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §3.5/§10/§11/变更记录、`docs/INTERFACE_CHANGES.md`、`app/README.md`、`work/battle-analysis/notes-client-replay-effects.md` 同步为 61 个处理器 / 185 个类型。

### 验证
- Debug 与 Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，16 张截图（本轮无 UI 行为变更）。
- 结束已关闭 `re1999_win`，无残留。

### 边界
- 170 仅复用 156 的覆盖语义，不推导其具体变牌来源；270 只执行 `reserveStr` 删除，不推导其“使用卡”上游逻辑；两者仍无真实 `stage.10805` 权威回合包/服务。

## 2026-12-29 目标 Round 24：追加伤害 267/268/282、整手替换 274/276、加牌 320

### 依据
- `playEffect267` L1789-1797（ADDITIONALDAMAGE）、`playEffect268` L1799-1807（ADDITIONALDAMAGECRIT）、`playEffect282` L1899-1907（SHAREHURT）：均仅取目标并执行 `processHurtInfo(actEffectData)`，没有直接 HP 运算。
- `playEffect274` L1853-1858（AFTERREDEALCARD）、`playEffect276` L1866-1871（ALLOCATECARDENERGY）：`FightCardDataHelper.newCardList(cardInfoList)` 后 `FightDataUtil.coverData(newCards, handCard)` 整手替换；不要求 teamType、不调用合牌。
- `playEffect320` L2027-2036（ADDSPHANDCARD）：`cardChangeIsMySide` 后 `FightCardInfoData.New(cardInfo)` 插入尾部；没有 `combineCardList` 调用（任何版本都不自动合牌）。

### 完成项
1. **引擎**：
   - `IsTargetEffect`/目标验证组/目标应用分支纳入 267/268/282，与 2/3/130/131 共用 `ApplyHurtInfo`；事件 `additional-damage`、`additional-damage-crit`、`share-hurt`；无 hurtInfo 仍按组记录 `SKIPPED_NO_TARGET_HP_CHANGE`。
   - `274/276` 纳入支持集合、`cardInfoList` 载荷校验与应用替换分支（与 154 完全相同：整手替换、不合牌、无 teamType）。
   - `320` 纳入 `IsHandEffect`、cardInfo 校验组与应用追加分支；追加后 `version<4` 也不调用合牌（通过 `effectType != 320` 明确排除），事件 `hand-add` 不写 `handSizeAfterCombine`。
2. **测试**：
   - 267 effectNum=9999 + hurtInfo(-100, toughnessValue=3)、268 hurtInfo(-50)、282 hurtInfo(-25, toughnessPoint=1)：HP 11654→11479、韧性 -3/-1、事件 kind/effectType/顺序正确。
   - version3 下 274 替换为 `[A,A]` 保持 2 张不合牌；276 替换为 `[B,B,B]` 保持 3 张不合牌，事件 `hand-replace-all`。
   - version3 下种子 `[A,B,A]` + 320 追加 `A` → 手牌 4 张，末尾两张 A 不合并；事件 `hand-add` 无 `handSizeAfterCombine`。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5/§10/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，输出 16 张截图（本轮无 UI 行为变更）。
- 结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 267/268/282 仅走 `processHurtInfo`，`effectNum` 不直接改 HP；`damage` 不参与 HP 计算。
- 274/276 整手替换使用与 154 相同的 `cardInfoList` 校验（仅允许规则表可出技能/万能牌 ID），不建模其更具体的“洗牌/能量分配”前置状态。
- 320 仅按原版追加卡片且不合牌；不扩展主角牌专属数据模型。仍无真实 `stage.10805` 权威回合包/服务。

## 2026-12-29 目标 Round 23：别名 196/197、直接 HP 235 与 Guard 236

### 依据
- `FightCalculateDataMgr:playEffect196` L1433-1466 与 `playEffect133` 相同：`cardChangeIsMySide` → `reserveStr` 的 `#` 下标存在者删除 → `version<4` 执行 `combineCardList`。
- `playEffect197` L1468-1483 与 `playEffect149` 相同：`cardChangeIsMySide` → `FightCardInfoData.New(cardInfo)` 插入手牌尾部 → `version<4` 合牌。
- `playEffect235` L1613-1621：`entityMO.currentHp = entityMO.currentHp + actEffectData.effectNum`，直接赋值，不调用 setHp、不夹值、不改 maxHp、不处理 hurtInfo。
- `playEffect236` L1623-1631：`entityMO.guard = entityMO.guard + actEffectData.effectNum`；`FightEntityMO` 初始化 `self.guard = info.guard`（L120），预览初始无 guard 时按 0。

### 完成项
1. **引擎（`battle_replay.hpp/.cpp`）**：
   - `IsHandEffect` 纳入 196/197；196 复用 133/155 的 reserveStr 解析与 hand-remove 路径（仅与 133 相同地在 `fightVersion<4` 合牌）；197 复用 149/359/371 的 cardInfo 解析/追加路径（`fightVersion<4` 合牌）。
   - 235/236 纳入 `IsTargetEffect`、目标校验组与目标应用分支：235 输出 `sub-hero-hp-change`（`hpBefore/effectNum/hpAfter`），直接 `currentHp += effectNum`；236 输出 `guard-change`（`guardBefore/effectNum/guardAfter`），直接 `guard += effectNum`。
   - `EntityRuntime` 新增 `guard=0`，`BattleStateToJson` 的 `entities[]` 输出 `guard`；预览初始化默认 0。
2. **测试**：
   - 196：v4 种子 `[A,B,A,B]` + `reserveStr="2#4"` → `[A,A]` 不合牌；v3 同操作 → 合为 `A2`。
   - 197：v4 追加 `cardInfo` 不自动合牌；v3 追加同阶牌后合并升级。
   - 235：enemy-1 `11654 + (-12000) = -346`（不夹到 0、不处理附带 hurtInfo）；ally-1 `4380 + 500 = 4880`（超过 maxHp 4380，不夹值）；事件 before/after 正确。
   - 236：guard `0 + 10 - 3 = 7`，事件 before/after；BattleState JSON `entities[1].guard == 7`。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5 表/注记/§4 schema/§10/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，输出 16 张截图（本轮无 UI 行为变更）。
- 结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- `guard` 仅在 BattleState/CLI 状态中输出，界面尚未显示 Guard 数值、未据此推导伤害/格挡公式。
- 235 可直接产生 `currentHp < 0` 或 `> maxHp`；后续若调用 setHp 类效果，再按 `FightEntityMO.defaultSetHp` 夹值。该行为与 `playEffect235` 直接赋值一致，不额外修正。
- 196/197 只复用现有 133/149 手牌语义，不新增目标/主角专属数据模型；仍无真实 `stage.10805` 权威回合包/服务。

## 2026-12-29 目标 Round 22：BUFFDELNOEFFECT 56 与 ORIGINDAMAGE/ORIGINCRIT 130/131

### 依据
- `FightCalculateDataMgr:playEffect56` L413-427：取目标实体与 `actEffectData.buff`；有 buff 时 `entityMO:delBuff(buff.uid)`，与 `playEffect6` 使用同一 Buff 字典删除语义（`FightEntityMO:delBuff` L352-358 从 `buffDic` 删除）。
- `playEffect130` L968-976 / `playEffect131` L978-986：仅取目标并调用 `processHurtInfo(actEffectData)`；没有直接 HP 加减或 `dead` 逻辑。`processHurtInfo` 从 `hurtInfo.reduceHp/toughnessValue/toughnessPoint/broken` 落账，`damage` 仅展示；`hurtInfo` 缺失时不改变 HP（原版 `processHurtInfo` 提前 return）。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - `IsBuffEffect` 纳入 56；验证的 Buff 分支接受 `targetId` + `buff.uid`；应用分支中 `effectType==6 || effectType==56` 共用 `buff-del` 删除逻辑（存在删除、缺失 no-op；`effectType` 字段区分）。
   - `IsTargetEffect`、目标验证组与目标应用分支纳入 130/131；与 2/3 共用 `ApplyHurtInfo`，事件 `kind="origin-damage"` / `"origin-crit"`；无 `hurtInfo` 产生事件并记录 `SKIPPED_NO_TARGET_HP_CHANGE`，不改变 HP/韧性/破韧；`effectNum` 不直接改 HP。
2. **测试**：
   - 56：effect5 种子 buff b56 → effect56 删除（`buffs.empty()`、事件 `buff-del/removed=true`）；再删缺失 uid → `removed=false`。
   - 130：`effectNum=9999` + `hurtInfo{damage:100,reduceHp:-100,toughnessValue:7,toughnessPoint:2,broken:true}` → HP 11654→11554、韧性 -7/-2、isBroken=true、事件 `origin-damage` 含 before/after；`effectNum` 未直接加 HP。
   - 131：`hurtInfo.reduceHp=-200` → HP 11354、事件 `origin-crit`。
   - 130 无 hurtInfo：HP 不变、skipped 含 `SKIPPED_NO_TARGET_HP_CHANGE`。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5 表/注记/§10/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，输出 16 张截图（本轮无 UI 行为变更）。
- 结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 56 仅维护 `EntityRuntime.buffs` 原始字典删除，不建模 Buff 行为/属性/失去时触发。
- 130/131 仅执行现有 `processHurtInfo` 的 `reduceHp/toughness/broken`；`damage` 不做 HP 计算，`absorbHurtParam` 非空仍报 `UNSUPPORTED_HURT_ABSORB`。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 21：原版空处理器 no-op（124 个，总支持 170 类型）

### 依据
- `FightCalculateDataMgr:playActEffectData` L2380-2386 按 `actEffectData.effectType` 动态调用 `playEffectN`（不存在则 `playUndefineEffect`）。脚本枚举全部 `function FightCalculateDataMgr:playEffectN`：124 个函数体为空，客户端计算阶段明确不改变任何状态（不同于没有函数声明的未知 effect）。
- 原版空函数列表：8, 13-17, 19-24, 26-37, 39, 42-53, 55, 61, 63-66, 68-74, 76, 79-84, 87-90, 92-95, 98-106, 112, 114-116, 118-124, 126, 129, 132, 137-140, 142-148, 150, 151, 158-161, 163-166, 168, 169, 172, 173, 269, 289, 294, 355, 358, 362, 364, 366, 379, 380, 388（完整列表见 `BATTLE_ROUND_INTERFACE.md` §3.5 与 `notes-client-replay-effects.md`）。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 新增 `IsNoopEffect`，使用 `std::array<int,124>` 排序列表 + `std::binary_search`；`IsSupportedEffect` 纳入该集合。
   - `ValidateEffect`：确认 effectType 支持后，空处理器直接返回（不要求 target/teamType；不解析 payload/hurtInfo；额外字段仍记入 `ignoredFields[]`）。未知 effect 依旧 `UNSUPPORTED_EFFECT`。
   - `ApplyStepArray`：空处理器产生 `{kind:"noop",emptyHandler:true,effectType,phase,step,effect,...}` 事件并 `continue`，不改变实体/手牌/费用/回合结束状态。
2. **测试（`main.cpp`）**：
   - 单包依次放入全部 124 个 no-op effectType：`ok:true`、124 条 `kind="noop"/emptyHandler=true`、对应 effectType 顺序一致；实体 HP/手牌/实体数不变。
   - known no-op（61）携带 `buff`/`hurtInfo`/`cardInfoList`：接受为 noop，payload 不改变状态，HP/手牌不变。
   - 未知 effectType 9999 仍被 `UNSUPPORTED_EFFECT` 拒绝。
   - 更新旧 fail-closed 测试：effect 8（原版空处理器）不再作为错误；改用未知 9999 验证整包拒绝与原子回滚。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` 支持总数/§3.5 空处理器集合/§10 映射/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归保持 **79 passed, 0 failed**，输出 16 张截图（本轮无 UI 行为变更）。
- 结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 只把原版**显式空函数**纳入 no-op；其他未实现的非空处理器（如 54/56/67/78/86/91/97/107/113 等）仍保持 fail-closed（当前不支持）。
- 空处理器不读取 payload；若真实包在空效果上携带状态字段，按原版计算阶段忽略（不参与状态），记录 ignoredFields，不据此推导效果。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 20：万能牌升级后的本地规则投影与后续操作

### 依据
- Round 19 的 UI 只记录 MoveUniversal 后锁定后续动作，因为升级目标的技能名/费用/可出性/下一次万能牌资格未在本地投影；原版 `FightCardModel.tryGettingHandCardsByOps` 会在本地按动作顺序更新 `cards[combineIndex]` 的 skillId，后续 PlayCard/MoveCard/MoveUniversal 引用升级后的当前手牌。
- `FightCardModel.combineTwoCard` L493-513 的目标存活/升级语义、`FightCardDataHelper.canCombineWithUniversal` L234-284 的 rank 限制、`FightConfig:getSkillLv` L494-526 的 `skillRank` 来源与 Round 19 一致；Round 20 把这些规则扩展到可重放的逐级投影。

### 完成项
1. **宿主规则投影（`battle_replay.hpp/.cpp`）**：
   - 新增 `UniversalUpgradeRule`：逐级 `skillId/skillLevel/nextSkillId/playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/universalEligible`。
   - `BattleCardRuleEntry` 新增 `skillLevel/nextSkillId/universalEligible/upgrades[]`；`EvaluateBattleCardRules` 为每张牌沿 `nextSkillId` 链生成后续等级规则（最多 16 级保护循环），`BattleCardRulesToJson`/宿主 `cardRules` 输出。
   - `universalEligible` 用原版 `canCombineWithUniversal` 的等级无关条件（非万能/SKILL3/特殊侧/Lorenz/有下一级）判断；目标当前 rank 是否符合由 UI 结合源万能牌 ID 判断。
2. **前端本地重放（`app.js`）**：
   - `resetBattleUiFromState` 保存 `baseCards` 深拷贝；`rebuildAuthUiFromActions()` 每次从 `baseCards` 克隆并重放动作。
   - 新增 `applyUniversalUpgrade`：把目标牌的 `skillId/name/group/rank/description/anim/glyph` 与规则更新为 `upgrades[0]`，并把 `upgrades` 截为剩余链。
   - 新增 `canUniversalCombineNow`：优先按目标当前 `skillLevel/universalEligible/upgrades` 判断（U1→rank1；U2→rank1/2），旧宿主回退到静态 `universalTargets`。
   - 移除 Round 19 的 `universalLocked`/`hasPendingUniversalCombine` 限制；MoveUniversal 后可继续 MoveCard/PlayCard/MoveUniversal。撤回 Play 时仍从 base 重放整条动作日志并重算下标/升级。
3. **测试**：
   - C++：`EvaluateBattleCardRules` 的升级链测试——rank1 牌 `upgrades` 为 30660112(rank2, eligible) → 30660113(rank3, not eligible)，rank3 牌 upgrades 为空；JSON 输出 `skillLevel/upgrades`。
   - UI 回归在已有 `[A1,U1,U2]` 夹具上：`ui move-universal auth-1 auth-0` 后 title 显示技能 30660112；再 `ui move-universal auth-2 auth-0` 后只剩 `auth-0` 且 title 显示 30660113；`ui card auth-0` 成功；提交 `[MoveUniversal(2->1),MoveUniversal(2->1),PlayCard(1,toId=enemy-1)]`，宿主缓存接受；新增截图 `13-universal-chain-opers.png`。
4. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5 注记/§6/§8.2/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-card-rules.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 **79 passed, 0 failed**，输出 **16 张截图**；截图 13 显示升级后的 3 星（rank3）目标在出牌槽、提交 3 条 opers。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 升级后本地 `canCombineWithNext` 置 false，不随新邻牌动态重算（仅影响 tooltip；不参与选牌/移动/万能牌门控，宿主按提交的完整 opers 以原版规则独立校验）。
- `CombineUniversalIntoCard` 仍未建模 `enchantsAfterCombine`/Rouge2 musicNote；UI 还未生成弃牌/覆盖载荷（param2/param3/cardParam1）。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 19：MoveUniversal(3) 与万能牌升级

### 依据
- `FightOperationItemData:moveUniversalCard` L33-42 / `FightBeginRoundOp:moveUniversalCard` L36-44：`operType=3`，`param1=fromIndex`、`param2=toIndex`，本地 `moveToIndex=toIndex`、`costActPoint=0`；`FightRpc:insertOp` L160-187 只上线 `operType,param1,param2`，不带 `moveToIndex/skillId/belongToEntityId`。
- `FightCardModel:tryGettingHandCardsByOps` L374-415：检查 `param1/param2` 存在，`moveOnly(cards,param1,param2)`，随后只对该万能牌+`param2` 目标对执行 `combineTwoCard`，清除指定对后继续 `getCombineIndexOnce(cards)` 普通合牌；`MoveUniversal` 不设置 discard、不计费用。
- `FightCardDataHelper.canCombineWithUniversal` L234-284：目标非万能/非 SKILL3/非特殊侧/无不可合附魔；`getSkillLv(uid,skillId)` 后 Universal1 只允许 lv1，Universal2 允许 lv1/2；`getSkillNextLvId` 必须存在。`FightConfig:getSkillLv` L494-526 对普通技能返回 `skillRank`；`FightCardModel.combineTwoCard` L493-513 让目标牌存活、`skillId=nextSkillId`、`energy=两张卡之和`，并跳过非万能适用的 Buff 偏移。

### 完成项
1. **规则表（`battle_rules.hpp/.cpp`）**：
   - `SkillRuleInfo` 新增 `skillLevel`，`CardRuleTableFromCharacterJson` 读取 `skills[].rank`。
   - 新增 `CanCombineWithUniversalCard`（原版 canCombineWithUniversal 顺序）与 `CombineUniversalIntoCard`（目标存活/升级一级/累加 energy；附魔合并细节仍未建模）。
   - 新增 `MakeMoveUniversalOperation`（operType=3、param1/param2、costActPoint=0）。
2. **投影与校验（`battle_replay.hpp/.cpp`）**：
   - `BattleCardRuleEntry.universalTargets`（仅万能牌非空）列出可升级目标的原始 1 起手牌下标，通过 `cardRules` JSON 下发。
   - `ValidateCardOpers` 支持 1/2/3；MoveUniversal 校验源为万能牌、目标符合 rank/大技能/附魔等原版条件、下标与线字段；模拟 erase/insert 移动、指定对升级、继续 `CombineAdjacentCards`；不增加 `playCost/moveCount/effectiveCost`。
   - 新错误码 `CARD_NOT_UNIVERSAL`、`UNIVERSAL_COMBINE_NOT_ALLOWED`；保留 `HAND_INDEX_OUT_OF_RANGE`/`UNSUPPORTED_OPER_PAYLOAD`。
3. **前端/CLI（`app.js`、`style.css`、CLI）**：
   - 万能牌按钮改为 `rule-blocked + drag-only`、不设 `disabled`（保留原生拖拽），点击由 `selectBattleCard` 拒绝；相邻 ◀/▶ 仍禁用。
   - 万能牌拖拽按 `universalTargets` 校验目标；`drop` 记录 `{kind:"move-universal"}`，动作日志生成 `{operType:3,param1,param2}`，净手牌为移除万能牌；提交按钮在仅有 MoveUniversal 时也可用，提交映射输出 op3。
   - 记录一次 MoveUniversal 后，本地 UI 暂停后续操作并提示提交（因尚未本地投影升级后技能名称/规则）；引擎/宿主仍支持随后 PlayCard/MoveCard。
   - 新增 `handleControl move_universal` 与 CLI `ui move-universal <universalCardId> <targetCardId>`，等待 `lastAction=card:move-universal:<cardId>:<targetCardId>`。
4. **测试**：
   - 引擎：`skillLevel` 1/2/3；U1/U2 rank 条件；特殊侧/SKILL3/Lorenz 拒绝；目标升级+energy；单次/连续 U2 升级；第二张 U1 拒绝已升级 rank2；MoveUniversal 后 PlayCard 合法；费用 0；各种错误码；投影 `universalTargets` 与 JSON。
   - UI 回归：`universalTargets=[1]`、drag-only 非 disabled、CLI click 拒绝、CDP 真实 `dragstart→dragover→drop`、本地手牌压缩、`MoveUniversal(2->1)` 提交/宿主缓存、CLI `ui move-universal`；共 **74 项、0 failed、15 张截图**（新增 `11-universal-combine-target.png`、`12-universal-move-opers.png`）。
5. **文档**：`BATTLE_ROUND_INTERFACE.md` §2/§3.5 注记/§6/§8.2/§10/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-card-rules.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 **74 passed, 0 failed**，输出 **15 张截图**；截图确认目标高亮与提交后的 MoveUniversal op。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- UI 尚未在本地投影目标升级后的技能名/费用/可出性，因此记录一次 MoveUniversal 后不允许同回合后续本地操作，只能提交当前前缀；权威 RoundPacket 后恢复。引擎/宿主 `ValidateCardOpers` 已支持 MoveUniversal 后的 PlayCard/MoveCard 序列，但 UI 还不会生成。
- `CombineUniversalIntoCard` 只更新目标 skillId 与 energy；`enchantsAfterCombine`/Rouge2 musicNote 等附魔合并仍未建模（effect58 默认卡无附魔）。
- 仍无真实 `stage.10805` 权威回合包/服务；`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 18：万能牌 58/96 与最大 HP 108（白名单 46 类型）

### 依据
- `FightEnum.UniversalCard1/2 = 30000001/30000002`，`FightCalculateDataMgr:playEffect58` L440-452 在 `cardChangeIsMySide` 通过后插入 `cardProto.uid="0"`、`skillId=actEffectData.effectNum` 的 `FightCardInfoData.New`（默认 `cardType=0/energy=0/enchants={}/extraInfos={}`），不调用合牌；`playEffect96` L678-698 删除全部万能牌，仅 `version<4` 时 `combineCardList`。
- `FightCardDataHelper.canPlayCard` 不排除万能牌，`playActCost` 默认 1；`CanCombineCards` 对万能牌恒为 false，`moveActCost` 为 0。`FightCardDataHelper.canCombineWithUniversal`/`FightViewHandCard` 的 `MoveUniversal` 是独立拖拽合牌路径，本轮不建模。
- `FightCalculateDataMgr:playEffect108` L794-802 仅 `entityMO.attrMO.hp = actEffectData.effectNum`；`FightEntityMO:defaultSetHp` L716-726 在后续 `setHp` 时按 `attrMO.hp` 上限夹值。108 不立即改/夹 `currentHp`、不调用 `processHurtInfo`。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - `ParseCardInfo` 对万能牌 ID `30000001`/`30000002` 放行（不要求角色技能表行）；其他未知/不可出技能仍 `INVALID_CARD_SKILL`。
   - 白名单新增 `58 UNIVERSALCARD`、`96 CLEARUNIVERSALCARD`、`108 MAXHPCHANGE`（总数 **46**）；`58/96` 纳入手牌效果的 `teamType` 检查，`108` 纳入目标效果。
   - 58 验证 `effectNum` 必须为万能牌 ID；追加 `uid="0"`、`skillId=effectNum`、其余默认的 CardState，事件 `hand-add-universal`（`cardUid/skillId/handSizeBefore/After`）；不触发合牌。
   - 96 逆序删除所有万能牌，事件 `hand-clear-universal`（`removed/handSizeBefore/After`），`fightVersion<4` 追加合牌并写 `handSizeAfterCombine`。
   - 108 直接设 `target.maxHp=effectNum`，事件 `max-hp-change`（`maxHpBefore/After`、`hpBefore/After`）；不夹 maxHp、不改 currentHp、不处理 `hurtInfo`。
   - `EvaluateBattleCardRules` 对万能牌投影 `moveCost=0`、`canPlay=true`、`canCombineWithNext=false`（未改规则算法，仅此前无法进入手牌）。
2. **前端/CLI 防误操作（`app/web/js/app.js`）**：
   - 新增 `isUniversalHandCard`；`authCardBlockReason` 与 `commonMoveBlockReason` 对 30000001/30000002 返回“万能牌拖拽/合牌（MoveUniversal 3）尚未实现”，使按钮 disabled；`selectBattleCard` 同步抛错，CLI `ui card auth-1` 被拒绝。避免在未实现 `MoveUniversal(3)` 时误发 `PlayCard(2)`/`MoveCard(1)`。
3. **测试**：
   - 引擎新增 Round 18 块：108 设 maxHp=20000 且 currentHp 保持 11654（带 hurtInfo 也不处理）；随后 108=10000 + heal→currentHp 夹到 10000；108=30000 + 109=25000→25000；58 追加 uid `0`/skill 30000002/默认 cardType 0；规则投影 `moveCost=0`、`canCombineWithNext=false`；96 v4 删除两张万能牌后保留 A,A 不合牌；v3 自动发牌种子 A/U/A 后 96 删除并合并为 A2；teamType=2 跳过 58/96；58 非万能 ID/缺 effectNum 拒绝。
   - UI 回归新增合成包 `teamACards1=[30660111,30000001]` + 58(30000002)：手牌 3 张、`cardRules` 两张万能牌 `moveCost=0/canCombineWithNext=false`、DOM `auth-1/auth-2` disabled 且 title 含“万能牌”、`auth-0` 仍可选、CLI `ui card auth-1` 被拒；新增截图 `10-universal-cards.png`。
4. **文档**：`BATTLE_ROUND_INTERFACE.md` CardInfo/§3.5/§8.2/§10/11/变更记录、`INTERFACE_CHANGES.md`、`app/README.md`、`notes-client-replay-effects.md`、`notes-client-card-rules.md` 同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 **69 passed, 0 failed**，输出 **13 张截图**（含 `10-universal-cards.png`）；截图确认两张万能牌置灰、正常牌仍可用。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 未实现 `MoveUniversal(3)`、万能牌拖拽/相邻合牌及其 `FightCardModel:tryGettingHandCardsByOps` 分支；因此 UI/CLI 目前对万能牌正常出牌与 MoveCard 一律 fail-closed，仅作为引擎状态与展示存在。
- 108 不夹值、不立即修改 currentHp；若 maxHp 被设小，后续 `setHp` 才会按新上限夹值（与原版 `attrMO.hp` + `defaultSetHp` 一致）。HUD 的 HP 百分比读取 BattleState.maxHp，会自动反映新值，但当前尚未新增 108 的专门 UI 断言。
- 仍不支持 `96` 之外的复杂万能牌操作、Buff Feature/属性/费用推导、`absorbHurtParam` 等；仍无真实 `stage.10805` 权威回合包/服务，`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 17：显式发牌 59/60 与版本/结束门控（白名单 43 类型）

### 依据
- `FightDataMgr:dealRoundData` L75-79：`fightStep` → `nextRoundBeginStep` → `exPointInfo` 的计算顺序；`FightCalculateDataMgr:playEffect59/60` L454-460 在步骤中调用 `handCardMgr:distribute`，分别使用 `beforeCards1/teamACards1` 与 `beforeCards2/teamACards2`。
- `FightHandCardDataMgr:distribute` L58-65：先以 before 覆盖手牌，再追加 teamA，最后 `combineCardList`（与版本无关）。
- `FightWorkPlayShow` L35-40：仅 `not isFinish` 且 `version < 4` 时在回合演出末尾追加 `FightWorkDistributeCard`，其只分发第 1 组；`version >= 4` 无自动分发，依赖显式 59/60。`FightRoundData` L113-135 与 `cacheDistributeCard` L43-48 定义四组顶层缓存。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 白名单新增 `59 DEALCARD1`、`60 DEALCARD2`（总数 **43**）；不要求 `teamType` 或效果载荷。
   - 新增 `HandDistributionInput` / `DistributeHand`：按 `distribute` 语义覆盖→追加→`CombineAdjacentCards`；显式 59/60 在 `fightStep`/`nextRoundBeginStep` 的效果顺序内立即执行，事件 `kind="hand-distribute"` 带 `effectType/group/automatic=false/handSizeBefore/AfterMerge/After`。
   - 顶层新增并校验 `beforeCards2/teamACards2`（与第 1 组同规则 `ParseCardInfo`）；缺失数组在显式发牌时按空处理。
   - 自动分发改为仅 `version < 4 && isFinish=false` 且 `beforeCards1/teamACards1` 任一出现时执行第 1 组，事件 `phase="handDistribute"`、`group=1`、`automatic=true`；`version>=4` 或结束包不自动分发，第 2 组从不自动分发。
2. **合成示例**：`app/examples/battle-replay.example.json` 第 1 回合在末尾加入显式 59；CLI 回放得到 `hand=[30660112,30660121]`，事件顺序为 `damage → hand-distribute → damage → dead → hp-snapshot`（共 5 条）。`ui_regression.py` 从示例派生的 AP=1/移动/Blockade 包均继承该 59。
3. **测试**：
   - 新增 Round 17 块验证：v4 下 59 先合牌、后续 149 追加保留（防止末尾自动覆盖）；v4 顶层第 1 组无 59 不改变手牌且无事件；60 使用第 2 组并忽略第 1 组；60 在 `nextRoundBeginStep` 生效；显式 59 缺省数组清空手牌；v3 未结束自动分发第 1 组且仅第 1 组；v3 结束包不自动分发；非数组/未知 owner 的第 2 组字段被拒绝。
   - 原有 85/154、133/152/153/155/156、75/149/377 等种子包改为显式 59 或 v3 自动路径；示例内联测试同步。
4. **文档**：`BATTLE_ROUND_INTERFACE.md`（顶层字段、版本门控、§3.5、§9、§10/11、变更记录）、`INTERFACE_CHANGES.md`、`app/README.md` 已同步。

### 验证
- Debug / Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 **65 passed, 0 failed**，输出 12 张截图；结束已关闭宿主，无 `re1999_win` 残留。
- `re1999_cli replay --replay app/examples/battle-replay.example.json --with-events` 退出 0，最终 `hand=[30660112,30660121]`。

### 边界
- `version<4` 自动路径沿用 v1 兼容约定：第 1 组的两个字段都缺省时保持手牌不变（原版 proto repeated 字段默认空表）；显式 59/60 缺失对应组时按空表分发并清空手牌。若 v<4 包同时含显式 59 与第 1 组字段，计算阶段先执行显式发牌，末尾自动阶段再分发第 1 组（与原版“计算处理器 + 演出末尾 FightWorkDistributeCard”两阶段对应，本引擎聚合为最终状态）。
- 仍不支持 `108 MAXHPCHANGE`、`96 CLEARUNIVERSALCARD`、`MoveUniversal(3)`、Buff Feature/属性/费用推导、`absorbHurtParam`；仍无真实 `stage.10805` 权威回合包/服务，`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 16：Blockade 动态位置规则投影

### 背景
- Round 7 的 `cardRules.hand[].canPlay` 基于初始 `BattleState.hand` 计算；MoveCard/PlayCard 改变当前手牌顺序后，Blockade（10005，仅首/尾可出）的位置可能变化，界面仍用初始 `canPlay` 会错误禁用/放行。
- 原版 `CanPlayCard` 中只有 Blockade 依赖手牌位置/大小；其余条件（NotUse/Frozen/unnamedLocked）为静态。

### 完成项
1. **引擎（`battle_replay.hpp/.cpp`）**：
   - `BattleCardRuleEntry` 新增 `canPlayAtEdge`（`CanPlayCard(card,0,2)`，忽略 Blockade 位置）与 `requiresEdge`（`HasEnchant(card,kEnchantBlockade)`）；`BattleCardRulesToJson`/宿主 `cardRules` 输出。
   - `ValidateCardOpers` 原本按当前 hand 顺序调用 `CanPlayCard`，继续负责提交时最终校验。
2. **前端（`app/web/js/app.js`）**：
   - 新增 `ruleCanPlayNow(card)`：取当前 `ui.handOrder` 的 `index/size`，`edge = index==0 || index==size-1`，`canPlay = canPlayAtEdge && (!requiresEdge || edge)`；缺少新字段时回退 `rule.canPlay`。
   - `authCardBlockReason`、`moveBlockReason` 的“剩余有可出牌”检查与 tooltip 改用动态值；因此本地重排/出牌后 Blockade 禁用状态即时刷新。
3. **测试**：
   - 引擎：middle Blockade 的 `requiresEdge=true,canPlayAtEdge=true,canPlay=false`；直接 PlayCard 中间牌被 `CARD_NOT_PLAYABLE` 拒绝；`MoveCard(2->1)` 后 PlayCard(1) 可出。
   - UI 回归新增三牌 Blockade 包 `[30660121, 30660111(enchants 10005), 30660112]`:
     - `ui card-rules` 返回 `hand[1].requiresEdge=true,canPlayAtEdge=true,canPlay=false`；
     - DOM `auth-1` 初始 disabled；`ui move-card auth-1 -1` 后 `battleHand=["auth-1","auth-0","auth-2"]` 且 `auth-1` 即时 enabled；截图 `09-blockade-edge.png`。
   - 实测 **UI regression: 65 passed, 0 failed**；截图 12 张。
4. **文档**：`BATTLE_ROUND_INTERFACE.md` §6/§8.2/变更记录、`app/README.md`、`INTERFACE_CHANGES.md` 已同步 `canPlayAtEdge/requiresEdge` 与 65 项回归。

### 验证
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 65/0（原 63 项全部继续通过）；结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 仅 Blockade 位置依赖被动态化；其他可出性/费用/合牌仍按宿主投影（默认无 Buff 的 `CostContext`）。`canPlayAtEdge` 用 `CanPlayCard(card,0,2)` 计算，假设 handSize≥2 时的首格位置；对 1 张手牌仍为首/尾，行为一致。
- 仍无真实 `stage.10805` 权威回合包/服务；回放数据为合成协议夹具，`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 15：多牌覆盖/整手替换 85/154（白名单 41 类型）

### 依据
- `FightCalculateDataMgr:playEffect85` L598-613：需 `cardChangeIsMySide`；`indexs = string.splitToNumber(reserveStr,"#")`；`cardInfoList[i]` 逐项 `FightDataUtil.coverData(data, handCard[v])`，不调用合牌。
- `FightCalculateDataMgr:playEffect154` L1177-1182：`newCards = FightCardDataHelper.newCardList(cardInfoList); FightDataUtil.coverData(newCards, handCard)`，整手替换，不要求 teamType、不自动合牌。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 白名单新增 85/154（`IsHandEffect` 纳入 85，`IsSupportedEffect` 纳入 154；总数 41）。
   - `cardInfoList` 仅对 85/154 从通用“不支持载荷”中排除，并在 `CollectIgnored` 中作为已知字段；其他效果非空 `cardInfoList` 仍报 `UNSUPPORTED_EFFECT_PAYLOAD`。
   - 验证：85 需 teamType、`reserveStr` 合法 `#` 下标、`cardInfoList` 数组且长度≥下标数，逐项 `ParseCardInfo`；154 需 `cardInfoList` 数组并逐项 `ParseCardInfo`（空数组合法，清空手牌）。
   - 应用：85 遍历 reserveStr 下标，仅当 1..hand.size() 内才用对应 CardInfo 覆盖 slot，越界跳过；154 用解析出的 CardState 列表整体替换 hand；两者均不合牌。事件 kind：85=`hand-replace-many`（含 replaced/handSize）、154=`hand-replace-all`。
2. **测试（`TestBattleReplay`）**：
   - seed `[A,B,A]` → 85 `reserveStr="1#3"` + `[B,B]` → `[B,B,B]`；
   - 154 `[A,A,B]` → 保持 `A,A` 不合牌，hand 3；
   - 154 空数组 → hand 清空；
   - 85 `reserveStr="1#2"` 但 `cardInfoList` 仅 1 项 → `INVALID_FIELD` 拒绝；
   - 事件 `hand-replace-many` / `hand-replace-all` 检查。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5/变更记录（41 类型）、`app/README.md`、`INTERFACE_CHANGES.md`、`notes-client-replay-effects.md` 已同步。

### 验证
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归仍 **63 passed, 0 failed**（11 张截图；未改 UI/协议消息）。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 85 要求 `cardInfoList` 长度≥下标数（原版按索引取值假设成立；不足则本引擎 fail-closed）；85 尾部多余列表项按原版不处理；154/85 的 `coverData` 以 CardState 替换近似。
- 仍不支持 `96 CLEARUNIVERSALCARD`（需万能牌手牌）等其他手牌效果、`108 MAXHPCHANGE` 属性变化、Buff Feature/exPoint 费用推导；`absorbHurtParam` 非空仍 fail-closed。
- 仍无真实 `stage.10805` 权威回合包/服务；回放数据为合成协议夹具，`RoundRequest` 仅本地缓存，结算为通用初版展示。

## 2026-12-29 目标 Round 14：exPoint 状态、效果 111 与 UI 激情点

### 依据
- `FightEntityMO:init` L65 调用 `setExPoint(info.exPoint)`；`FightEntityMO:setExPoint` L501-503 直接赋值，无夹值；`getExPoint` L497-499 返回当前值。
- `FightCalculateDataMgr:playEffect111` L826-838：`old_num = getExPoint(); new_num = old_num + (offset or 0); setExPoint(new_num)`。
- `FightCalculateDataMgr:dealExPointInfo` L2246-2259：按 `uid` 找实体，`setHp(v.currentHp)`；非 debug 构建下 `setExPoint(v.exPoint)` 并 `setPowerInfos(v.powerInfos)`。本引擎将 `exPoint` 作为可选字段，缺省不覆盖原值，`powerInfos` 仍未使用。

### 完成项
1. **引擎（`battle_replay.hpp/.cpp`）**：
   - `EntityRuntime` 新增 `int64_t exPoint = 0`；`BattleStateToJson` 实体输出 `exPoint`；初始/预览为 0。
   - 效果白名单新增 `111 EXPOINTCHANGE`（`IsTargetEffect`，总数 39）：`target->exPoint += effectNum`，不夹值；事件 kind `ex-point`，含 `exPointBefore/exPointAfter/effectNum`。
   - `exPointInfo[]` 验证可选 `exPoint` 为整数；应用时若字段存在则 `entity.exPoint = exPoint`（无夹值），并在事件中记录 `exPointBefore/exPointSnapshot?/exPointAfter`；缺省保持原值。
2. **前端（`app/web/js/app.js`、`css/style.css`）**：
   - `applyBattleStateHud` 读取 `entity.exPoint`，将 5 个 `.pips i` 按 `index < exPoint` 加 `.lit`（>5 截为 5 个，负数按 0），tooltip 增加 `激情点 n/5`。
   - CSS `.actor-hud .pips i.lit` 金色高亮；预览初始态仍为空心菱形，等待权威状态点亮。
3. **回归（`app/tools/ui_regression.py`）**：
   - 合成 `p1` 增加 `exPointInfo:[{"uid":"ally-1","currentHp":4380,"exPoint":3}]`；replay-round 1 后新增检查：`.actor-hud.ally[data-entity-id="ally-1"] .pips i.lit` 数量 = 3。
   - 实测 **UI regression: 63 passed, 0 failed**（11 张截图；`02-opers-ready.png` 可见 37 的 3 枚金色激情点）。
4. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.1/§3.5/§4/§6/变更记录、`app/README.md`、`INTERFACE_CHANGES.md`、`notes-client-replay-effects.md` 已同步 39 类型与 exPoint 字段。

### 验证
- 新增引擎测试：效果 111 `+2` 再 `-1` 得 `enemy-1.exPoint=1`；`exPointInfo ally-1 exPoint=3` 得 3；`BattleStateToJson` 输出 exPoint；无 exPoint 的 `exPointInfo` 保持原值；`ex-point` 事件含 after=2。
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归 63/0（原 62 项全部继续通过）；结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 仅建模 exPoint 当前值与 111 增量/`exPointInfo.exPoint` 快照；未建模 `exPointMax/expointMaxAdd`（91/244）、`exSkillPointChange`（113）、`moveCardExPoint/playCardExPoint` 预览累积、`_dealBuffFeature` 的额外 exPoint 计数与 `powerInfos`。
- HUD 菱形只做 `min(5, exPoint)` 视觉点亮；不据此推导技能可用/伤害/AI；exPoint 超过 5 时 UI 仍只显示 5 个亮菱形，但 BattleState 保留完整数值。
- 仍无真实 `stage.10805` 权威回合包/服务；回放数据为合成协议夹具，`RoundRequest` 仅本地缓存；结算仍为通用初版展示。

## 2026-12-29 目标 Round 13：Buff 字典 5/6/7（白名单 38 类型）

### 依据
- `FightCalculateDataMgr.lua` L160-211 的 `playEffect5/6/7`；`FightEntityMO:addBuff/delBuff/updateBuff` L341-364；`FightDataUtil.coverData` L31-86。
- `addBuff` 仅在 `buffDic[uid]` 不存在时写入（`FightBuffInfoData.New` 化）；`delBuff` 存在才删除；`updateBuff` 仅对已有条目执行 `coverData(new, existing)`；三者后 `_dealBuffFeature` 会重算 exPoint 累加计数，但当前引擎不追踪 exPoint 累积。

### 完成项
1. **引擎（`battle_replay.hpp/.cpp`）**：
   - `EntityRuntime` 新增 `std::map<std::string, Json> buffs`；`BuffUidKey` 将字符串/整数 `buff.uid` 规范化为 `"s:…"/"i:…"` 键。
   - 白名单新增 `5 BUFFADD` / `6 BUFFDEL` / `7 BUFFUPDATE`（`IsBuffEffect`，总数 38）；`buff` 载荷仅对 5/6/7 从通用“不支持载荷”循环中排除，其他效果带非空 buff 仍报 `UNSUPPORTED_EFFECT_PAYLOAD`；`CollectIgnored` 对 5/6/7 将 `buff` 视为已知字段。
   - 验证：target 实体必需；`buff` 必须为对象且 `uid` 为字符串/整数；可选 `buffId` 若出现须整数。
   - 应用：5 仅当 uid 不存在写入原始 buff JSON（重复 add no-op）；6 删除存在条目；7 存在时以新 buff 覆盖条目；事件 kind `buff-add/buff-del/buff-update`，包含 targetId/buffUid/buffId?/buffCountBefore/After/added|removed|updated。
   - `BattleStateToJson` 的实体新增 `buffs[]`（按规范化 uid 排序的原始 buff 对象）。
2. **测试（`TestBattleReplay`）**：新增 buff 块：
   - 5 添加 b1（重复 add no-op）→ 7 将 b1 更新为 duration=3,count=2 → 5 添加 b2 → 6 删除 b1（重复 del no-op）→ 7 更新 b2 为 duration=4,count=3 → 7 更新不存在的 missing（no-op）。
   - 断言最终 `enemy-1.buffs` 仅 1 条（`s:b2`，count=3,duration=4）；`BattleStateToJson` 的 `entities[].buffs[]` 暴露 b2；事件 8 条（3 add / 2 del / 3 update）；缺失 `buff` 载荷的 5 被 `MISSING_FIELD` 拒绝且字典为空。
   - 既有“effect 5 unsupported”测试改用仍不支持的 `111 EXPOINTCHANGE`；原有 75/149/377、版本分支、`absorbHurtParam` fail-closed 等继续通过。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.5/§4/变更记录、`app/README.md`、`INTERFACE_CHANGES.md`、`notes-client-replay-effects.md` 已同步（38 类型、buffs[]、Buff 边界）。

### 验证
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归仍 **62 passed, 0 failed**（11 张截图；未改 UI/协议消息）。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 仅建模 Buff 字典事实（add/update/del）；`FightEntityMO:_dealBuffFeature` 的 `_playCardAddExpoint/_moveCardAddExpoint/_combineCardAddExpoint`、Buff Feature/技能费用开关、Buff 行为（伤害/属性/持续时间结算）、UI Buff 图标均未建模。
- `updateBuff` 以覆盖原始 JSON 条目近似 `coverData`；不对 buff 内部字段做业务解释；Buff 字典不参与 `CostContext` 或胜负/AI。
- 其他效果/actType、`absorbHurtParam` 非空、`maxHp`/属性变化仍 fail-closed；无真实 `stage.10805` 权威回合包/服务，回放数据为合成协议夹具。

## 2026-12-29 目标 Round 12：手牌删除/替换/合牌效果（白名单 35 类型）

### 依据
- `FightCalculateDataMgr.lua` 中以下手牌处理器只依赖现有手牌、teamType 与 `CombineAdjacentCards`，无需 Buff/属性状态，可按原版直接实现：
  - `133 CARDREMOVE`（L991-1024）：`reserveStr` 的 `#` 分隔 1 起下标，删除存在的手牌，`fightVersion<4` 后合牌；
  - `152 REMOVEENTITYCARDS`（L1149-1169）：删除 `hand[].uid == targetId` 的牌，`fightVersion<4` 后合牌；
  - `153 CARDSCOMPOSE`（L1171-1175）：直接 `CombineAdjacentCards`，无 teamType/版本门控；
  - `155 CARDREMOVE2`（L1184-1211）：同 133 的下标删除，但不合牌；
  - `156 BFSGCONVERTCARD`（L1213-1224）：替换 `hand[effectNum]`，越界时客户端跳过。

### 完成项
1. **引擎（`battle_replay.cpp`）**：
   - 新增 `ParseHashIndices`（`#` 分隔的正十进制下标；空字符串合法为空列表）；`IsHandEffect` 纳入 133/152/155/156 以复用 teamType 跳过逻辑，`IsSupportedEffect` 额外纳入无门控的 153。
   - `ValidateEffect`：`reserveStr` 仅在 133/155 作为已知字段解析（其他效果仍按未使用字段记入 `ignoredFields[]`，保持原测试）；133/155 校验 teamType 与下标格式；152 校验 teamType + targetId 为字符串（不要求实体存在）；156 校验 teamType + effectNum 整数 + cardInfo。
   - 应用：133/155 标注并删除有效下标（133 在 `version<4` 追加合牌）；152 按 owner uid 清牌并可选合牌；153 直接合牌；156 越界记 `SKIPPED_HAND_INDEX_MISSING`，否则用 CardInfo 替换手牌并记录 before/after。
   - 事件 kind：`hand-remove`（133/155）、`hand-remove-owner`（152）、`hand-compose`（153）、`hand-replace`（156）；保留 `handSizeBefore/After/AfterCombine`。
2. **测试（`TestBattleReplay`）**：新增多回合链：
   - Round 1 seed `A,B,A,B` → Round 2 `fightVersion=3` + 133 `reserveStr="2#4"` → 删除后 `[A,A]` 合为 `30660112`；
   - Round 3 seed `[ally A, special "0" A, ally B]` → Round 4 152(owner ally-1) 只剩 side A，再 149 加两张 ally A，153 合为 ally A2（hand 2）；
   - Round 5 155(`reserveStr="2"`) 删除 A2、156 用 ally B 替换 hand[1]（hand 1，skill 30660121）；
   - Round 6 133 `teamType=2` 跳过并记 `SKIPPED_OTHER_SIDE_HAND_EFFECT`。
   - 额外 CLI 离线回放同一多回合 JSON 验证 `ok:true`、末尾 skipped 记录正确。
3. **文档**：`BATTLE_ROUND_INTERFACE.md` §3.3/§3.5/变更记录、`app/README.md`、`INTERFACE_CHANGES.md`、`work/battle-analysis/notes-client-replay-effects.md` 已同步。

### 验证
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归仍 **62 passed, 0 failed**（11 张截图；本次未改界面/协议消息）。
- 回归结束已关闭宿主，无 `re1999_win` 残留。

### 边界
- 仍不支持 Buff 3 件套 `5/6/7`（需 Buff 字典/Feature 状态）、属性/最大 HP 变化、复杂手牌覆盖（85/154 等）、目标候选与 AI/胜负求解；未支持效果继续 fail-closed 原子回滚。
- `reserveStr` 的越界下标按原版忽略；156 越界跳过；133/155 空串不触发删除/合牌；152 不要求 targetId 是已知实体。
- 仍无真实 `stage.10805` 权威回合包/服务；回放数据为合成协议夹具，`RoundRequest` 仅本地缓存。

## 2026-12-29 目标 Round 11：回放效果白名单扩展（30 类型）

### 依据
- 原版 `FightCalculateDataMgr` 中一批处理器只做直接 HP/护盾运算（`setHp`/`setShield`/`processHurtInfo`），可在不新增 Buff/AI 状态的前提下逐行照抄。
- 本轮依据 `work/battle-analysis/lua-src/modules/logic/fight/model/data/FightCalculateDataMgr.lua` 的处理器实现；`setHp` 仍统一夹到 `[0,maxHp]`，`hurtInfo` 仍按既有 `processHurtInfo` 规则处理。

### 新增效果（18 个，白名单 12 → 30）
- HP 增加（`currentHp + effectNum` + 可选 hurtInfo）：`12 BLOODLUST`、`57 HEALCRIT`、`195 INJURYBANKHEAL`。
- HP 减少（`currentHp - effectNum` + 可选 hurtInfo）：`18 DAMAGEEXTRA`、`192 DAMAGEFROMABSORB`、`193 DAMAGEFROMLOSTHP`、`202 ENCHANTBURNDAMAGE`、`253 DAMAGESHAREHP`、`263 DEADLYPOISONORIGINDAMAGE`、`264 DEADLYPOISONORIGINCRIT`、`314 ENCHANTDEPRESSEDDAMAGE`。
- HP 绝对设置/清零：`109 CURRENTHPCHANGE`（`setHp(effectNum)` + hurtInfo）、`110 KILL`（`setHp(0)` + hurtInfo；**不设置 dead 标志**，死亡仍由 `9 DEAD` 负责）。
- 护盾：`62 SHIELDDEL`（`setShield(0)`）、`228 SHIELDVALUECHANGE`（`setShield(effectNum)`）、`271 CHANGESHIELD`（`shieldValue += effectNum`）。
- 手牌别名：`359 CRYSTALADDCARD`、`371 BUFFERFLYADDHANDCARD` 按原版直接调用 `playEffect149`，复用 `ADDHANDCARD` 解析/加入/版本合并逻辑。
- 代码：`battle_replay.cpp` 新增 `IsTargetEffect`/`IsHandEffect`/`IsSupportedEffect` 分类；`IsHandEffect` 纳入 359/371 以沿用 `cardChangeIsMySide` 的 teamType 版本门控；事件类型新增 `hp-add`/`hp-sub`/`shield-add`，既有事件 kind 不变。

### 测试
- `app/src/tests/main.cpp::TestBattleReplay` 新增扩展效果块：一个 `RoundPacket` 顺序覆盖上述 18 个效果，断言：
  - `enemy-1`：25→271→228→62 后护盾 0；
  - `enemy-3`：228(250)→271(+100) 后护盾 350；
  - `enemy-2`：109 设 5000 后 hurt -1000，再 18/192/193/202/253/263/264/314 递减、12(+400, hurt +50)/57(+300)/195(+200) 递增，最后 110 归 0 且 `dead=false`；
  - 359/371 各加入一张手牌（`30660111`/`30660121`），`hand.size=2`；
  - 事件计数 21，包含 `hp-add`/`hp-sub`/`shield-add`；`round=2`。
- Debug/Release 构建均退出 0；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- UI 回归仍 **62 passed, 0 failed**（11 张截图；回放/界面流程无回归）。

### 边界
- 仍不支持 Buff 类 `5/6/7`（`BUFFADD/BUFFDEL/BUFFUPDATE`）、Buff 开关/属性/最大值变化（如 108）、复杂手牌操作、目标候选与 AI 求解；未支持效果仍 fail-closed 且整包原子回滚。
- `110 KILL` 仅 `setHp(0)`，不置 dead；`absorbHurtParam` 非空仍 `UNSUPPORTED_HURT_ABSORB`；`maxHp`/属性不随效果改变。
- 仍无真实 `stage.10805` 权威回合包/服务；回放数据为合成协议夹具，`RoundRequest` 仅本地缓存。

## 2026-12-29 目标 Round 10：任意落点拖拽 MoveCard

### 完成项
1. **前端（`app/web/js/app.js`）**：
   - `renderBattleHand` 的 `.hand-card-wrap` 在权威模式加 `draggable="true"`；`state.dragCardId` 记录拖拽源。
   - `rebuildAuthUiFromActions` 支持 `{kind:"move",cardId,targetCardId}`：重放时取目标卡在当前手牌的位置作为 `to`（源卡移动到目标当前位置），生成 `{operType:1,param1:from+1,param2:to+1}`；撤回较早 Play 后按目标卡当前位置重算，目标卡不存在则动作压缩丢弃。
   - `commonMoveBlockReason` 抽离共同门控（未提交/规则已载入/基线或当前手牌可出牌/`canMove`/AP/移动后费用）；`moveBlockReason` 加边界；`moveToBlockReason` 加目标存在且非自身。
   - 新增 `moveBattleCardTo(cardId,targetCardId)`：校验 → push 目标动作 → `rebuildAuthUiFromActions` → 重渲染/日志/`lastAction=card:move-to:<cardId>:<targetCardId>`。
   - `dom.battleHand` 增加 `dragstart/dragover/dragleave/drop/dragend`：`dragover` 仅对允许的落点 `preventDefault()` 并高亮 `.drop-target`，`drop` 调 `moveBattleCardTo`；`clearHandDrag` 清理 `.dragging/.drop-target` 与 `dragCardId`。HTML5 DragEvent 与相邻 ◀/▶ 共用同一动作日志/规则门控。
2. **样式**：`.hand-card-wrap.dragging{opacity:.45}`、`.hand-card-wrap.drop-target{outline:2px dashed …}`。
3. **回归（`app/tools/ui_regression.py`）**：
   - 3 牌包上通过 CDP 派发真实 `DragEvent`：`dragstart(auth-0)` → `dragover(auth-2)` 返回 `defaultPrevented=true` 且目标加 `.drop-target`（截图 `08a-drag-target.png`）；`drop` 后 `battleHand=["auth-1","auth-2","auth-0"]`、`battleMoveOps=[{operType:1,param1:1,param2:3}]`（`MoveCard(1->3)`）。
   - 仅提交该 MoveCard → `battleOpers=[{operType:1,param1:1,param2:3}]`、`lastAction=submit:1:opers-ready`，宿主 `round_request` 缓存接受；截图 `08-drag-opers.png`。
   - 实测 **UI regression: 62 passed, 0 failed**；截图 11 张（新增 `08a-drag-target.png`、`08-drag-opers.png`；`%TEMP%\re1999-ui-regression-round10\`）。

### 验证
- 本轮只改 JS/CSS/回归脚本/文档，无 C++ 变化；Debug/Release `re1999_tests.exe` 均输出 `All engine/content tests passed.`。
- 回归实测 62/0（Round 9 的 58 项全部继续通过 + 4 项拖拽门控/落点/重排/MoveCard(1->3) 缓存）；结束自动关闭宿主，无残留。

### 边界
- 拖拽落点语义为“把源卡移动到目标卡当前所在槽位”（`[A,B,C]` 把 A 拖到 C → `[B,C,A]`）；未实现插入线/鼠标悬停实时位移动画，不支持跨区域/设备区拖拽。
- 仍无 `MoveUniversal(3)`、万能牌操作、弃牌/覆盖载荷、万能牌/附魔合并；`canPlay` 仍为初始 `BattleState.hand` 的规则投影（Blockade 位置敏感规则在 UI 重排后不重算，宿主按最终序列校验）。
- 仍无真实权威回合包/服务；`RoundRequest` 仅本地缓存，不发送网络；无伤害/AI/结果求解；结算为通用初版展示。

## 2026-12-29 目标 Round 9：Move/Play 时间顺序混排 + 撤回重放

### 背景
- Round 8 的界面强制“先重排后选牌”，与 Round 7 取证的原版 `FightCardModel:tryGettingHandCardsByOps` 顺序重放语义仍不一致：原版操作列表可以按任意时间顺序包含 MoveCard/PlayCard，后续下标都在当前手牌上解释。
- 本轮改为语义动作日志：记录用户操作本身（move/play），每次状态变化从原始 `BattleState.hand` 重放动作并派生线字段，从而支持 `Play → Move → Play` 混排，以及撤回任意出牌槽后的下标重算。

### 完成项
1. **前端（`app/web/js/app.js`）**：
   - `battleUi` 增加 `actions[]`（`{kind:"move",cardId,direction}` / `{kind:"play",cardId}`）与 `localOpers[]`；`resetBattleUiFromState`/`resetBattleUi` 初始化。
   - 新增 `rebuildAuthUiFromActions()`：从 `ui.all` 原始顺序开始重放 `actions`：move 对当前手牌做相邻交换并生成 `{operType:1,param1,param2}`；play 生成 `{operType:2,param1}` 后移除该牌；派生 `handOrder`（当前在手牌）、`slots`（按 Play 时间顺序的出牌槽）、`moveOps`（当前可见 Move 线字段）与 `localOpers`（时间顺序 Move/Play）。不再有效的旧动作会被压缩丢弃。
   - `selectBattleCard`（权威模式）：校验后 push `{kind:"play",cardId}` → `rebuildAuthUiFromActions()` → 渲染；日志显示当前手牌位置。
   - `moveBattleCard`：去掉“有牌入槽即禁止移动”的条件；push `{kind:"move",cardId,direction}` → 重放；按钮可在任意仍有可出牌且 AP 允许时使用（`moveBlockReason` 改为基于当前在手牌/AP/边界/`canMove`/`allPlayCardCantUse` 判断）。
   - `unselectBattleSlot`：权威模式删除对应 Play 动作后重放剩余动作；撤回较早的出牌会导致后续 Move/Play 下标重新计算（如 Move 1->2 重算为 2->3）。
   - `submitBattleActions`：权威模式直接按 `localOpers` 的时间顺序输出线字段（Move 原样、Play 加当前 `toId`）；两张连续出牌仍为 `(1,1)`，混排示例 `[Move(2->3),Play(2),Play(1)]`；支持仅 MoveCard。
   - `battleHandOrder` 快照语义更新为“应用当前本地 Move/Play 后的在手牌顺序”；`battleHand` 按此过滤。
2. **CLI/宿主/引擎**：无需新增 C++ 代码；CLI `ui move-card` 与既有 `ui card`/`ui uncard`/`ui submit` 共享同一权威模式动作链；宿主 `ValidateCardOpers` 已按顺序重放 MoveCard/PlayCard，可直接校验混排 opers。
3. **回归（`app/tools/ui_regression.py`）**：
   - 新增 Round 9 流程：进入三牌包（AP3、`extraMoveAct=0`）→ `auth-0` 先出牌（`battleHand=["auth-1","auth-2"]`）→ `auth-1` 右移（`battleMoveOps=[{1,1,2}]`，当前手牌 `["auth-2","auth-1"]`）→ `auth-2` 出牌（槽 `["auth-0","auth-2",null]`，剩 `auth-1`）→ 撤回槽 0（删除 `auth-0` 的 Play）→ 重放后槽 `["auth-2",null,null]`、手牌 `["auth-0","auth-1"]`、Move 重算为 `{1,2,3}` → 重选 `auth-0` → 提交 `[{operType:1,param1:2,param2:3},{operType:2,param1:2,toId:"enemy-1"},{operType:2,param1:1,toId:"enemy-1"}]` 且宿主 `round_request` 缓存一致；截图 `07-interleaved-opers.png`。
   - 实测 **UI regression: 58 passed, 0 failed**；截图 9 张：`01-preview.png`、`01b-ap1-card-blocked.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`、`06a-move-buttons.png`、`06-move-opers.png`、`07-interleaved-opers.png`（`%TEMP%\re1999-ui-regression-round9\`）。

### 验证
- `app\build.cmd Debug` / `Release` 已在 Round 8 后构建成功；本轮仅 JS/回归脚本/文档变化，沿用同一 Debug/Release 二进制；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`（C++ 规则校验覆盖混排所需的顺序重放）。
- 回归实测 58/0（Round 8 的 51 项全部继续通过 + 7 项混排/撤回重算/缓存）；结束自动关闭宿主，当前无 `re1999_win` 残留。

### 边界
- 仍只支持**相邻一步** MoveCard 按钮；任意位置一次拖拽 Move 未实现；`MoveUniversal(3)`、弃牌/覆盖载荷、万能牌/附魔合并未实现。
- `canPlay` 仍是基于初始 `BattleState.hand` 的宿主规则投影，位置敏感的 Blockade 在动作重放后 UI 不动态重算（宿主提交校验按最终序列）；当前内容无 Blockade。
- 仍无真实权威回合包/服务；`RoundRequest` 仅本地缓存；无伤害/AI/结果求解；结算为通用初版展示。

## 2026-12-29 目标 Round 8：`MoveCard` 界面重排与 Move+Play opers 闭环

### 依据与设计
- 沿用 Round 7 取证：`MoveCard.param1/param2` 是当前本地手牌 1 起下标，`FightCardModel:tryGettingHandCardsByOps` 顺序重放 `moveOnly(cards,from,to)`；`FightViewHandCard:_onDragEndFlowDone` L1847-1894 记录 MoveCard 并重排当前手牌；`FightViewHandCardItem._onDragBegin` L1230-1238 检查 AP/`canMoveCard`。
- 界面交互约束：**先重排、后选牌**（有牌在出牌槽时移动按钮禁用，先撤回再移动）；每次点击 ◀/▶ 记录一条一步 `MoveCard(from,to)`；提交时先发 `moveOps`，再按重排后的当前手牌生成 `PlayCard.param1`。原版允许 Move/Play 任意混排，本 UI 暂未开放混排，但所发送序列是原版合法顺序。

### 完成项
1. **前端（`app/web/js/app.js`、`css/style.css`）**：
   - `battleUi` 增加 `handOrder[]`（当前本地手牌 ID 顺序，含已入槽卡）与 `moveOps[]`（`{operType:1,param1,param2,cardId}`，cardId 仅本地计费）。
   - `visibleHandCards()` 按 `handOrder` 过滤已入槽卡并供手牌渲染/快照使用；`battleHand` 快照改为当前手牌顺序；新增 `battleHandOrder/battleMoveOps/battleEffectiveCost`。
   - 收到 `battle_state.cardRules` 后计算移动费用：`effectiveMoveCost()` 按 `extraMoveAct`（前 N 次免费、-1 无限）对 `moveOps` 计价；`totalEffectiveCost()` 合并 PlayCard/移动费用；`effectiveCostAfterMove()` 预测本次移动后的费用。
   - `moveBlockReason(card,dir)` 门控：权威模式、未提交、无已选牌、规则已载入、基线 `isCardOpEnd=false`、`canMove=true`、未到边界、`actPoint > selectedPlayCost`、当前总费用<AP、移动后费用≤AP；否则按钮 `disabled` 并给出 title 原因。
   - `moveBattleCard(cardId,dir)`：校验方向 ±1 与门控 → push MoveCard op → 在 `handOrder` 中交换相邻牌 → 重渲染手牌/刷新提示 → 记日志/`lastAction=card:move:<id>:<dir>`。
   - `renderBattleHand`：每张牌包在 `.hand-card-wrap` 中；权威模式在悬停/聚焦时显示 `.hand-move-tools`（两个 `.hand-move-btn` ◀/▶），边界/已选牌/AP 不足等由 `disabled` 体现；点击处理器优先识别 `.hand-move-btn` 并调用 `moveBattleCard`。
   - `authCardBlockReason` 把付费移动计入 AP（`total = 已选出牌费用 + effectiveMoveCost`，`total >= actPoint` 即禁用剩余牌/不能继续选）；`refreshBattleChrome` 提示 `AP n · 已选费用 m（移动 x）` 与 MoveCard 条数，有 MoveCard 时提交按钮也启用。
   - `submitBattleActions`：允许无 PlayCard 但存在 MoveCard 的提交；`opers = [...moveOps线字段, ...PlayCard（在 handOrder 副本上逐张取当前下标并移除）]`；日志/提示明确 MoveCard 先于 PlayCard；宿主校验与缓存沿用。
   - CSS：`.hand-card-wrap`/`.hand-move-tools`/`.hand-move-btn` 悬停/聚焦显示与禁用样式。
2. **CLI**：新增 `re1999_cli ui move-card <cardId> <-1|1>`（control `move_card{cardId,dir}`，等待 `lastAction=card:move:<cardId>:<dir>`）；PrintUsage 更新。
3. **回归（`app/tools/ui_regression.py`）**：
   - 新增合成三牌 `p_move`（`teamACards1=[30660121,30660111,30660112]`、`actPoint=3`、`extraMoveAct=0`）。
   - 通过 CDP 真实悬停 `auth-0`：`Input.dispatchMouseEvent(mouseMoved)` → 截图 `06a-move-buttons.png`；检查左边界按钮 disabled、右按钮 enabled；点击 ▶ → `battleHand=["auth-1","auth-0","auth-2"]`、`battleMoveOps=[{operType:1,param1:1,param2:2}]`，提示含 `AP 3`/`已选费用 1`/`MoveCard`。
   - 选 `auth-1`、`auth-0` → 剩 `auth-2` 因付费移动 1 + 两次出牌 2 = AP3 被禁用；提交得到 `[{operType:1,param1:1,param2:2},{operType:2,param1:1,toId:"enemy-1"},{operType:2,param1:1,toId:"enemy-1"}]`、`lastAction=submit:3:opers-ready`，宿主 `round_request` 缓存一致；截图 `06-move-opers.png`。
   - 之后重新进入 3 牌包，使用 CLI `ui move-card auth-0 1` 验证同一重排；提交仅 MoveCard（无 PlayCard）得到 `battleOpers=[{operType:1,param1:1,param2:2}]`、`lastAction=submit:1:opers-ready`，宿主缓存接受。
   - 实测 **UI regression: 51 passed, 0 failed**；截图 8 张：`01-preview.png`、`01b-ap1-card-blocked.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`、`06a-move-buttons.png`、`06-move-opers.png`（`%TEMP%\re1999-ui-regression-round8\`）。

### 验证
- `app\build.cmd Debug` → 退出 0；Debug `re1999_tests.exe` → `All engine/content tests passed.`。
- `app\build.cmd Release` → 退出 0；Release `re1999_tests.exe` → `All engine/content tests passed.`。
- 回归实测 51/0（含原有 39 项全通过）；回归结束时已关闭宿主，当前无 `re1999_win` 残留。

### 边界
- 界面只支持**相邻一步** MoveCard 按钮，不支持任意位置拖拽一次提交；Move/Play 混排未开放（必须先重排后选牌，有牌入槽时移动禁用）；`MoveUniversal(3)`/万能牌合并/弃牌/覆盖载荷未实现。
- `canPlay` 仍是宿主基于初始 `BattleState.hand` 计算的投影；对位置敏感的 Blockade 附魔在本地重排后 UI 不重新求值（当前内容无 Blockade；宿主 `ValidateCardOpers` 提交时会按重排后的手牌再校验）。
- 仍无真实权威回合包/服务；MoveCard/PlayCard 仅生成本地 `opers`，`RoundRequest` 只缓存不发送网络；无伤害/AI/结果求解；结算为通用初版展示。

## 2026-12-29 目标 Round 7：客户端卡片规则投影、AP 门控与当前手牌下标修复

### 关键取证与修复
- 原版 `PlayCard.param1` 引用“应用此前本地操作后的当前手牌”1 起下标，不是原始 `hand[]`：`FightViewHandCard:buildPlayHandCardFlow` L911-931 先 `newOperation():playCard(from,…)` 再 `table.remove(cards, from)`；`FightCardModel:tryGettingHandCardsByOps` L339-370 顺序重放 `MoveCard` 重排（`moveOnly(cards, param1, param2)`）与 `PlayCard` 移除（`table.remove(cards, param1)`）；`FightViewHandCard:_onDragEndFlowDone` L1847-1894 记录 MoveCard 并重排。
- AP 门控原版：`FightViewHandCardItem` L1062-1080（选牌）与 L1230-1238（拖动）要求 `CanPlayCard/CanMoveCard`，并在 `actPoint <= sum(PlayCard.costActPoint)` 时拒绝。
- 旧前端把两张权威手牌生成为 `(1,2)`，第一张移除后第二张下标越界；Round 7 修正为按当前手牌顺序生成，两张牌为 `(1,1)`。

### 完成项
1. **引擎（`re1999/battle_replay.hpp/.cpp`）**：
   - 新增 `BattleCardRules/BattleCardRuleEntry`、`EvaluateBattleCardRules`、`BattleCardRulesToJson`：按 `battle_rules` 原函数输出每张手牌的 `playCost/moveCost/canPlay/canMove/canCombineWithNext`、`allPlayCardsCantUse` 与基线 `isCardOpEnd`（空 ops）；默认 `CostContext`（无 Buff 开关）。
   - 新增 `CardOperValidation`、`ValidateCardOpers`：按原版顺序模拟 `MoveCard(1)` 重排、`PlayCard(2)` 移除与当前 1 起下标，检查 `canPlayCard/canMoveCard`、`playCost/moveCost`、`extraMoveAct` 免费移动、AP 预算与 `isCardOpEnd` 已触发后不得继续追加操作；仅支持 1/2，其他 operType/未建模载荷 fail-closed（`UNSUPPORTED_OPER_TYPE/UNSUPPORTED_OPER_PAYLOAD`）；错误码含 `HAND_INDEX_OUT_OF_RANGE/ROUND_ALREADY_ENDED/ACT_POINT_EXHAUSTED/CARD_NOT_PLAYABLE/CARD_NOT_MOVABLE/BATTLE_FINISHED`。
   - `IsCardOpEnd` 的 `actPoint/extraMoveAct` 参数扩为 `int64_t`（与 `BattleRuntime` 对齐）。
2. **测试（`app/src/tests/main.cpp::TestBattleCardOperValidation`）**：覆盖规则投影、AP=0/全部不可出、`(1,1)` 合法、旧 `(1,2)` 被 `HAND_INDEX_OUT_OF_RANGE` 拒绝、AP=1 第二张被拒、MoveCard 重排后下标、免费/付费移动、付费移动耗尽 AP、SKILL3 不可移、未支持 operType/载荷。
3. **宿主（`app/src/win_host/main.cpp`）**：
   - `replay_file`/`replay_round` 成功后向 `battle_state` 附带 `cardRules`（`EvaluateBattleCardRules(BattleRuntime, cardRules_)`）；失败不附带。
   - 管道新增 `card_rules`（`SetCardRulesHandler`/`HandleCardRulesQuery`）→ `{ok, hasBattleRuntime, cardRules}`；无预览返回 `hasBattleRuntime:false`。
   - `battle_round_request` 规范化后、缓存前调用 `ValidateCardOpers`；失败 `host_error{code:"ROUND_REQUEST_CARD_RULE_VIOLATION", message:"…(CODE @ path…)"}` 且不写缓存；`round` 与 `battleRuntime_.round` 不符返回 `ROUND_REQUEST_ROUND_MISMATCH`。旧 `(1,2)` 实测被拒且 `round_request` 无缓存。
4. **CLI**：新增 `re1999_cli ui card-rules`（管道 `card_rules`，打印 JSON；无活动预览退出 3）；PrintUsage 更新。
5. **前端（`app/web/js/app.js`、`css/style.css`）**：
   - `state.cardRules` 保存 `battle_state.cardRules`；`authoritativeHandCards` 为每张牌附 `rule`；`snapshotState` 新增 `battleCardRulesLoaded/battleActPoint/battlePlayableHandCount`。
   - `authCardBlockReason` 按 `canPlay` 与 `actPoint <= 已选 PlayCard 费用和`（另防 `已选费用+本牌费用>AP`）禁用不可选手牌；`renderBattleHand` 输出 `disabled`/`.rule-blocked` 与原因，CSS 置灰；`refreshBattleChrome` 提示 `AP n · 已选费用 m`；`selectBattleCard` 直接拒绝不可选的牌（控制命令报错）；撤回后重新计算并恢复。
   - `submitBattleActions` 在本地副本上逐张查找当前下标并移除，生成 `{operType:2,param1:currentIndex+1,toId}`（两张牌 `(1,1)`）；发送前清 `lastHostError`。
   - `host_error` 且 `state.battleUi.submitted` 且 code 以 `ROUND_REQUEST_` 开头时：撤销提交锁、清空 `lastOpers`、隐藏等待横幅、重建手牌/刷新（保留选牌），`lastAction="error:round_request_rejected"`。
   - `enterStageScreen/enterFormationScreen/onBattlePreview` 清 `cardRules`；`onBattleState` 替换/清空；新预览/成功回放时 `hideToast()` 清旧 Toast。
6. **自动化回归（`app/tools/ui_regression.py`）**：
   - 新增合成 `actPoint=1` 包（由示例 round1 复制改字段）：验证 `battleCardRulesLoaded/battleActPoint=1/battlePlayableHandCount=2`、`ui card-rules` AP=1/两张 `playCost=1/canPlay=true/isCardOpEnd=false`、选第一张后剩余牌 `disabled` 且 title 含“行动点不足”、点击禁用牌无操作、撤回后两张恢复、重进预览清规则。
   - 正常 round1 检查 AP=3 规则；通过 CDP 直接向宿主发送旧 `(1,2)` → 验证 `lastHostError=ROUND_REQUEST_CARD_RULE_VIOLATION` 且含 `HAND_INDEX_OUT_OF_RANGE`、`ui round-request` 无缓存；随后 UI 提交合法 `(1,1)` 并校验 RoundRequest 缓存。
   - 增加启动就绪等待：等命名管道 `ui state` 返回 `screen=stage` 后再跑首条 `start-battle`，消除 CDP 先就绪导致的首条 CLI 误报。
   - 实测 **UI regression: 39 passed, 0 failed**；截图 6 张：`01-preview.png`、`01b-ap1-card-blocked.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`（`%TEMP%\re1999-ui-regression-round7\`）。

### 验证
- `app\build.cmd Debug` → 退出 0；Debug `re1999_tests.exe` → `All engine/content tests passed.`（含新增 `TestBattleCardOperValidation`）。
- `app\build.cmd Release` → 退出 0；Release `re1999_tests.exe` → `All engine/content tests passed.`。
- 回归实测 39/0（上述 AP=1、禁用/恢复、旧下标拒绝、合法 `(1,1)`、缓存/锁定/结算/坏顺序等全部通过）；回归结束时已关闭宿主，当前无 `re1999_win` 残留。

### 边界
- 界面仍只产生 `PlayCard(2)`；`ValidateCardOpers` 已支持 `MoveCard(1)` 校验但没有界面拖动/重排提交；`MoveUniversal(3)`、弃牌/覆盖 `param2/param3/cardParam1`、万能牌/附魔合并、目标候选规则未接入。
- `cardRules` 用默认 `CostContext`（无 Buff 开关）；`actPoint/extraMoveAct/手牌字段` 仍来自权威包/内容接口；本地规则仅是客户端前端门控，不产生伤害/AI/结果。
- 仍无 `stage.10805` 真实权威回合包/服务；`RoundRequest` 仅本地缓存未发送网络；结算为通用初版展示；特效层仍留空（无 VFX 交接资料）。

## 2026-12-29 目标 Round 6：`RoundRequest` 宿主缓存 + 自动化界面回归

### 完成项
1. **宿主（`app/src/win_host/main.cpp`）**：
   - 页面消息 `battle_round_request` 校验 `opers` 项后规范化为 `{format:"re1999-battle-round-request", schemaVersion:"1.0", stageId, party:[预览角色 ID], round, opers, devicesOpers:[]}`，仅保留 `operType/param1/toId/param2/param3/cardParam1` 线字段；缓存在 `lastRoundRequest_`（`battleMutex_` 保护）。
   - `ControlPipeServer` 增加 `roundRequestHandler_` / `round_request` 管道命令 → `{ok, hasRequest, request}`。
   - 收到新 `battle_preview_request` 或成功应用权威回合包（`replay_file` / `replay_round`）后清空该缓存。
2. **CLI**：新增 `re1999_cli ui round-request`，读取宿主缓存并打印 `{ok, hasRequest, request}`；无缓存返回退出码 3。PrintUsage 同步。
3. **前端（`app/web/js/app.js`）**：权威模式提交 `opers` 时向宿主发送 `{protocol:1, type:"battle_round_request", stageId, round, opers}`；`battleOpers` / `battleTargetEntityId` 继续作为页面可读状态。
4. **自动化界面回归（`app/tools/ui_regression.py`）**：
   - 仅在标准库 + `scripts/viewer_cdp.py` 上运行；默认先结束现有 `re1999_win.exe`，自启 Debug 宿主（`RE1999_DEBUG_PORT` + 临时 WebView2 数据目录），结束时自动 `taskkill`（`--keep-open` 可保留）。
   - 经 CLI（命名管道）+ CDP 断言 28 项：启动/预览、选牌不播动作、提交后播动作且 HP 不变、返回重进、逐回合回放、HUD/事件驱动动作、权威手牌入槽、点敌方 HUD 选目标、`opers` 生成、`round_request` 缓存、提交锁定、finished/结算浮层、结算按钮返回、坏顺序包拒绝且状态不变、round1→round2 重试成功；输出 5 张截图。
   - 用法：`python app\tools\ui_regression.py --port 9337 --shots-dir "%TEMP%\re1999-ui-regression"`；`--exe PATH` 可切换构建配置。
5. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` §8.2 / 变更记录、`docs/INTERFACE_CHANGES.md` §5、`app/README.md` 已补充 Round 6；本节补记状态。

### 验证
- `app\build.cmd Debug` / `Release` 均退出 0；两配置 `re1999_tests.exe` 均 `All engine/content tests passed.`。
- `python app\tools\ui_regression.py --port 9337 --shots-dir "%TEMP%\re1999-ui-regression"` → **UI regression: 28 passed, 0 failed**（退出 0）。
- 覆盖的主链路：`start-battle` → 预览选牌 idle → submit 后 `skill1` 且 HP 不变 → `replay-round round1`（round 2 / operate，HUD enemy-2=6654，事件驱动 `skill1`）→ `auth-0/auth-1` 入槽 → 点击 enemy-2（`.targeted`）→ submit → `opers=[{operType:2,param1:1,toId:"enemy-2"},{operType:2,param1:2,toId:"enemy-2"}]` → `ui round-request` 缓存校验 → 提交锁 → `replay-round round2`（finished / fightResult=1 / 结算“胜利” / opers 清空）→ 结算按钮返回 → 新预览直接注入 round2 被拒（`ROUND_OUT_OF_ORDER`）→ round1→round2 重试成功。
- 截图（`%TEMP%\re1999-ui-regression\`）：`01-preview.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`。
- 回归脚本结束时已关闭其启动的宿主；当前无 `re1999_win` 运行实例。

### 边界
- `RoundRequest` 仅停留在本地宿主缓存，**未发送给任何真实权威服务/网络**；`ui replay-round` 仍以合成夹具充当权威回包。
- `opers` 只生成 `PlayCard(operType=2)` 意图；未接入 AP/费用/`isCardOpEnd` 校验、移动/万能牌/弃牌操作、原版目标候选规则；预览卡片费用/合牌规则尚未在界面层拦截。
- 仍无 `stage.10805` 真实权威回合包/抓包；效果白名单外 fail-closed；结算为通用初版展示；特效层留空（无 VFX 交接资料）。

## 2026-12-29 目标 Round 5：逐回合注入（`replay_round`）+ 权威手牌 → `opers` 意图

### 完成项
1. **宿主（`app/src/win_host/main.cpp`）**：`ControlPipeServer` 增加 `replayRoundHandler_`/`SetReplayRoundHandler`；新管道命令 `{"command":"replay_round","packet":{RoundPacket}}` → `HandleReplayRoundRequest`：在 `battleMutex_` 下复制 `battleRuntime_` → `ApplyRoundPacket(work, packet, cardRules_)` → 成功才提交 `battleRuntime_ = work`；向页面推送 `battle_state`（含 events/skipped/ignoredFields/errors?）；管道响应 `{ok,state,errors,events,skipped,ignoredFields,posted}`；失败响应 `ok:false,error:"round packet rejected"` 且宿主运行态不变；无活动预览 → `ok:false,error:"no active battle preview; run ui start-battle first"`。与 `replay_file`（整局从头回放）并存；`battle_preview_request` 重置运行态。
2. **CLI**：`re1999_cli ui replay-round <roundPacketFile>`（读 RoundPacket JSON → `replay_round` → 失败退出 3；成功等待页面 `lastAction=battle_state:*` 且 `battleStateRound/Phase` 与响应一致 → 打印快照退出 0）；PrintUsage 更新。
3. **前端（`app/web/js/app.js`、`css/style.css`）**：
   - 权威回放模式从“只读禁用”改为可操作：`onBattleState` → `resetBattleUiFromState(bs)`：`state.battleUi.all = authoritativeHandCards()`（每张 `id="auth-<index>"`、`index` = `BattleState.hand[]` 的 0 起下标、保留 uid/skillId/anim/actorKey/品阶/分组）；槽位清空、`submitted=false`、`lastOpers=[]`；默认 `targetEntityId` = 第一个未死亡敌方（若旧目标仍存活则保留）。
   - 统一 `renderBattleSlots/renderBattleHand`：权威手牌与预览手牌都可入槽/撤回；`selectBattleCard` 不再拒绝权威模式（仅 `submitted` 时拒绝）；选牌日志区分权威（“手牌 #n → 出牌槽，仅入槽；提交后生成 opers 意图”）；预览模式仍不播动作。
   - 目标选择：`addActorHud` 写 `data-entity-id`；点击敌方 HUD（`#actor-hud-layer .actor-hud.enemy`，CSS `pointer-events:auto; cursor:pointer`）→ `state.targetEntityId`、`.targeted` 高亮/“◎ 目标”标记、`lastAction=target:<id>`；`updateTargetHud()` 同步。
   - 提交（权威模式）：`submitBattleActions` 生成 `opers = [{operType:2, param1: card.index+1, toId: targetEntityId}, …]`（按槽位顺序；`toId` 缺省不写）；`ui.submitted=true`、`state.lastOpers=opers`；横幅“等待权威回合包 / OPERS SUBMITTED · AWAITING ROUNDPACKET”；`refreshBattleChrome` → 提交按钮禁用、提示“已提交操作意图（opers）· 等待权威回包”、状态条“已提交 n 条 opers · 等待权威回包”；`lastAction=submit:<n>:opers-ready`；不播放动作、不改 HP/回合。预览模式路径保持原样（`awaiting-authority` + 表现层动作序列）。
   - 提交后锁定：`selectBattleCard` / `unselectBattleSlot` 在 `battleState && submitted` 时抛 `error:opers already submitted; waiting for authoritative round packet`（槽位与 `battleOpers` 不变）；收到下一个 `battle_state` 由 `resetBattleUiFromState` 解锁并清空 `battleOpers`、按新 `hand` 重建手牌、目标重取。
   - 快照新增 `battleOpers`、`battleTargetEntityId`（`app_state` 同步）；`onBattlePreview` 重置 `lastOpers/targetEntityId`。
4. 文档：`BATTLE_ROUND_INTERFACE.md` §8.2 + §8.1 修订 + 变更记录；`INTERFACE_CHANGES.md` §5 与变更记录；`app/README.md`。

### 验证（Debug 宿主 PID 15640，CDP 9337；Release 同源码已构建/测试通过）
- `app\build.cmd Debug` → 0；`re1999_tests.exe`（Debug）→ 全部通过；`app\build.cmd Release` → 0；`re1999_tests.exe`（Release）→ 全部通过。
- 端到端（合成夹具分拆为 round1/round2 两个 RoundPacket 文件）：
  - `ui start-battle` → 0（`battleStateLoaded=false`）。
  - `ui replay-round round1` → 0：`battleStateRound=2, battleStatePhase=operate, battleStateHandCount=2, battleTargetEntityId='enemy-1', battleOpers=[]`；+0.2s `ally-1: skill1`（由 pkt1 events 驱动）。
  - `ui card auth-0` → `battleSlots=['auth-0',null,null]`、`battleHand=['auth-1']`；`ui card auth-1` → `['auth-0','auth-1',null]`、`battleHand=[]`。
  - CDP 点击 `.actor-hud.enemy[data-entity-id="enemy-2"]` → `battleTargetEntityId='enemy-2'`、`.targeted` 仅 enemy-2、`lastAction='target:enemy-2'`。
  - `ui submit` → 0：`battleOpers=[{operType:2,param1:1,toId:"enemy-2"},{operType:2,param1:2,toId:"enemy-2"}]`、`battleSubmitted=true`、`lastAction='submit:2:opers-ready'`、提示“已提交操作意图（opers）· 等待权威回包”、横幅“等待权威回合包”、`#battle-phase-pill`（刷新后）=“已提交 2 条 opers · 等待权威回包”。
  - 提交后点击槽位/剩余手牌 → `lastAction='error:opers already submitted; waiting for authoritative round packet'`，槽位仍 `['auth-0',null,null]`、`battleSubmitted=true`、`battleOpers` 不变（锁生效）。
  - `ui replay-round round2` → 0：`battleStateRound=2, phase=finished, fightResult=1, battleOpers=[], battleSubmitted=false`；+0.32s `ally-1: skill1`、HUD `enemy-2 = 0 dead`、结算浮层“胜利 / 回合 2 / 20 · 我方未死亡 1/1 · 敌方未死亡 2/3 · 手牌 2 张”。
  - 新预览后直接 `ui replay-round round2`（curRound 2 ≠ state.round 1）→ CLI 退出 3、`ROUND_OUT_OF_ORDER`、`battleStateLoaded=false` 且未推进；随后 `round1` → 0（round 2/operate）、`round2` → 0（finished/1）。
- 截图（`%TEMP%`）：`re1999-opers-ready.png`（两张权威手牌入槽、第 3 槽空、enemy-2 “◎ 目标”、提交按钮亮起“已选 2/3 张 · 可提交并生成 opers”、37 由 pkt1 事件驱动 skill1）、`re1999-opers-submitted.png`（提交后横幅/提示/锁定）、`re1999-round2-finished.png`（结算浮层“胜利”）。

### 边界
- `opers` 目前仅在页面内生成并经 `ui state` 暴露，**未发送给任何真实权威服务**；测试中由 `ui replay-round` 人工/合成注入 RoundPacket 充当权威。
- 界面只生成 `PlayCard(operType=2)` 意图（不含 MoveCard/万能牌/弃牌/param2/param3/cardParam1）；不做 AP/费用/可出牌拦截（`isCardOpEnd` 等未接入 UI 选牌）；目标仅按“点击的敌方实体 / 默认首个未死亡敌方”，未实现原版目标候选规则；仍无真实 10805 回合包/抓包；白名单外效果 fail-closed；结算为通用初版展示。

## 2026-12-29 维护者追加：动作时机修正 + 特效位预留（不自行解析）

### 取证结论（回答“动作在选中时还是提交后播放”）
- 原版 4.0.0/170 Lua：选牌/出牌瞬间执行的是**卡牌级 UI 流程**——`FightViewHandCard:buildPlayHandCardFlow`（L869-931）→ `FightCardPlayEffect`（克隆卡牌飞移/溶解、拖尾、`Play_UI_FightPlayCard` 音效）→ `FightWorkPlayHandCard`；**没有角色技能 Spine 动画**。
- 提交后：`FightWorkSendOperate2Server.onFinish` 发送 `BeginRoundRequest`；回包到达后 `FightWorkPlayShow.onStart`（L18）用 `FightStepBuilder.buildStepWorkList(roundData.fightStep)` 驱动角色技能演出、受击、特效。
- B 站主视频对照：选牌阶段（t≈220–226）角色保持待机，提交后（t≈227 起）才动作。
- 结论：**选中只上槽（不播角色动作）；角色动作在提交后、由回合结算 `fightStep` 驱动。**

### 实现
1. **`app/web/js/app.js`**：
   - `selectBattleCard`：删除 `spineStage.playOneShot(...)`；仅入槽并写日志“仅入槽，不播放角色动作；角色动作按原版在提交后播放”，`lastAction` 仍为 `card:select:<id>:slot<k>`。
   - `submitBattleActions`：提交后调用 `playSubmittedCardSequence`，按槽位顺序用 `setTimeout` 依次播放已选卡的 `presentationAnimation`（间隔 = Spine `animation.duration * 0.95`，首张 +80ms）；仅表现层演示，不改 HP/回合；横幅仍“等待权威战斗逻辑”。`state.animationTimers` 统一管理并在新预览/离开战斗/新回放/新提交时清理（`clearAnimationTimers`）。
   - `onBattleState`：`playReplayAnimations(events)`——对带 `fromId`+`actId` 的事件，经 `findSkillAnywhere(actId)` 取角色资料 `presentationAnimation` 调度（按动画时长推进 offset）；`damage/crit` 事件按目标角色资料 `art.animations.hit` 调度受击（offset+120ms）；没有映射的（河盗技能 `presentationAnimation=null`、缺 `actId`）不播，不自行推断。结算浮层仍即时显示。
   - **特效位**：新增 `#battle-effect-layer`（`index.html`/`style.css`）、`skillEffectAssets(skill)` 与 `playSkillEffect(skill, actorKey)`；预留 `skills[].effectAssets=[{assetId,durationMs?,scale?}]`（只渲染 `catalog.assets` 中 type=image 的既有资产）。**当前角色交接资料无任何特效资源/时间轴**（raw `preFxId` 均为 0、无 VFX 资产包）→ 返回空、特效层留空、不解析原包。
   - 启动日志文案更新（不再写“点击即播动作”）；`example` 回放第 2 回合两个 step 增补 `"actId": 30660111`（合成夹具，仅演示回放按 events 调度动作；引擎状态/测试不受影响）。
2. 文档：`docs/BATTLE_LAYOUT_REFERENCE.md` §4.2（取证+实现+特效位）、`docs/INTERFACE_CHANGES.md` §2.2 预留 `effectAssets` 与变更记录、`app/README.md`。

### 验证（CDP 调试端口 9337，重新启动应用加载最新前端）
- 选中 `30660111`、`30660121` 后 0.35s/0.3s：`getRigs()` → `ally-1: idle`（4 个 actor 均 idle）→ 选中不再播动作；日志最后一条为“选牌：…（仅入槽，不播放角色动作…）”。
- `ui submit`（2 张）→ `submit:2:awaiting-authority`；+0.3s `ally-1: skill1`；+1.4s `ally-1: skill2`（顺序正确）；HP 仍 `["4380","11654","11654","11654"]`（无变化）；日志含两条“提交后表现层动作演示…”。
- `ui replay` 仅第 1 回合（含 `actId=30660111`）→ `phase=operate`；+0.32s `ally-1: skill1`（事件驱动）；+0.57s 仍 skill1；+3.6s `ally-1: skill1`（粘性调试字段）且 `enemy-2: hit`（受击由资料 `art.animations.hit` 调度）；日志含“回放动作（fightStep 驱动）：ally-1 · 三角正论 → skill1”；HP 权威值 `["4380","11654","6654","11654"]`。
- `.btl-effect` 节点数 = 0、`#battle-effect-layer` 存在（特效资料未交接 → 留空）。
- 截图：`re1999-submit-action-1.png`（提交后 skill1 姿态）、`re1999-submit-action-2.png`（skill2）、`re1999-replay-action.png`（回放驱动 skill1，HUD 6654）。
- 说明：`window.__re1999Test.getRigs().currentAnimation` 为写入后不复位的粘性字段（调试用），结束时不会自动显示回 idle；不影响真实 Spine 播放（`playOneShot` 已 `addAnimation(idle, true, 0)` 回待机）。
- 本轮仅改前端/示例夹具/文档，无 C++ 变更；引擎测试与上一轮一致（Debug/Release 已通过）。

### 边界（未变）
- 预览模式提交后的动作序列是**无权威回包时的表现层演示**，不是原版结算；回放模式的动作仅覆盖交接资料有映射的技能/受击；特效层当前为空（等 VFX 交接，Spine/序列帧播放器未实现）；无真实权威回合包。

## 2026-12-29 目标 Round 4：回放接入界面（宿主 `replay_file` → `battle_state` → HUD/手牌/回合/结算浮层）

### 完成项
1. **引擎**：`ReplayBattleFile(preview, replay, rules, BattleRuntime* finalState = nullptr)` 增加可选最终运行态输出（仅成功时写入）；其余 v1 回放逻辑不变，`TestBattleReplay` 仍全通过。
2. **Win32 宿主（`app/src/win_host/main.cpp`）**：
   - `Engine` 加载完成后合并全部角色的 `CardRuleTable`（`playable` 供手牌载荷校验）；`ControlPipeServer` 新增 `replayHandler`、`PostToUi()` 与管道命令 `replay_file`。
   - `battle_preview_request` 成功时保存 `battlePreviewJson_`、`battleRuntime_ = BattleRuntimeFromPreview(preview)`、`hasBattleRuntime_=true`（`battleMutex_` 保护）。
   - `HandleReplayFileRequest`（管道线程）：检查 `replay` 对象与活动预览 → `ReplayBattleFile(preview, replay, cardRules_, &finalRuntime)` → 成功更新 `battleRuntime_`；向页面 `PostWebMessageAsJson` 推送 `{protocol:1,type:"battle_state",ok,state,events,skipped,ignoredFields,errors?}`；管道响应 `{ok,state,errors,events,skipped,ignoredFields,posted,error?}`。失败不改宿主状态。
3. **CLI**：`re1999_cli ui replay <replayFile>`（读 JSON → `replay_file` → 失败打印宿主错误退出 3；成功等待页面 `lastAction` 以 `battle_state:` 开头且 `battleStateRound/Phase` 等于宿主响应中的 `state.round/phase` → 打印页面快照退出 0）。
4. **前端（`app/web/index.html` / `css/style.css` / `js/app.js`）**：
   - state 新增 `battleState`；`snapshotState` 新增 `battleStateLoaded / battleStateRound / battleStatePhase / battleStateIsFinish / battleStateFightResult / battleStateHandCount`，`battlePhase` 在有权威状态时取 `BattleState.phase`（否则仍为预览 `awaiting-battle-logic`）。
   - `onHostMessage` 处理 `battle_state`：`ok:false` → 日志/Toast、不改状态、`lastAction="battle_state:error"`；`ok:true` → `state.battleState=state`、清空槽位与提交态。
   - `applyBattleStateHud`：按 `entityId` 更新头顶 HP 条宽度、HP 数字（护盾 >0 显示 `hp +N盾`）、`dead` 置灰/删除线、title/aria；`applyBattleStateChrome`：回合号=`state.round`、状态条“权威回放 · 回合 n / 战斗结束 · 结果”，`isFinish` 显示 `#battle-result` 结算浮层（结果映射、`ROUND n / maxRound`、我方/敌方未死亡数、手牌数、通用初版说明、返回编队/关卡选择按钮）。
   - `renderBattleHand` 在权威模式渲染 `BattleState.hand`（`findSkillAnywhere(skillId)` 取名称/品阶/分组/动作提示；`data-auth-index` 唯一索引，重复技能各成一卡）；点击 → `previewAuthoritativeCard` 仅用 `card.uid` 作 actorKey 播放 Spine 动作；`renderBattleSlots` 权威模式仅显示空槽；`refreshBattleChrome` 禁用提交并提示“权威回放已接入 · 选牌/提交演示暂停”；`selectBattleCard/submitBattleActions` 在权威模式抛错（CLI `ui card/submit` 被拒）。
   - `onBattlePreview`、`enterStageScreen`、`enterFormationScreen` 清空 `battleState` 并隐藏结算浮层（回到预览演示）；结算浮层按钮绑定 `enterFormationScreen/enterStageScreen`。
5. 文档：`docs/BATTLE_ROUND_INTERFACE.md` 新增 §8.1 宿主/界面接入并更新状态/总览/变更记录；`docs/INTERFACE_CHANGES.md` §5 增补 `battle_state`/`replay_file`/快照字段；`app/README.md` 更新。

### 验证结果（2026-12-29）
- `app\build.cmd Debug` → 0；`re1999_tests.exe`（Debug）→ 全部通过；`app\build.cmd Release` → 0；`re1999_tests.exe`（Release）→ 全部通过。
- 运行实例（Debug 宿主，CDP 9337）：
  - `ui start-battle` → 0：`screen=battle, battlePhase=awaiting-battle-logic, battleStateLoaded=false, actors=4`；预览模式 `ui card 30660111` → 0（`battleSlots=['30660111',null,null]`），预览功能未被破坏。
  - `ui replay app\examples\battle-replay.example.json` → 0：`battleStateLoaded=true, battleStateRound=2, battleStatePhase=finished, battleStateIsFinish=true, battleStateFightResult=1, battleStateHandCount=2, battlePhase=finished, lastAction=battle_state:2:finished`。
    - DOM 实测：pill=`战斗结束 · 胜利`；round=`2`；submitDisabled=true，hint=`权威回放已接入 · 选牌/提交演示暂停`；`#battle-result` 可见，title=`胜利`，summary=`回合 2 / 20 · 我方未死亡 1/1 · 敌方未死亡 2/3 · 手牌 2 张`；HUD：`37 4380(100%)`、`河盗 11654`、`河盗 6654(57.1%)`、`河盗 11654`，结算后 enemy-2=`0(dead=true, width 0%)`；手牌 2 张（三角正论 II `30660112`、曲线映射 I `30660121`）。
  - 仅第 1 回合回放（临时文件）：`battleStateRound=2, phase=operate, fightResult=null, battlePhase=operate, hand=2`；`#battle-result` 隐藏；HUD enemy-2=`6654 (57.1%)`，未死亡。
  - 坏回放（首回合 `curRound=5`）：`ui replay` 退出 3，stderr 含 `ROUND_OUT_OF_ORDER @ rounds[0].curRound`；宿主/UI 保持先前 finished 状态（`battleStateRound=2, finished, fightResult=1`），仅 `lastAction=battle_state:error` 与 Toast。
  - CDP 点击 `#btn-result-stage` → `screen=stage`、`battleStateLoaded=false`（离开战斗清空权威状态）；再 `ui start-battle` → 新预览（`battleStateLoaded=false, battlePhase=awaiting-battle-logic`），随后 `ui replay` 可再次得到 finished 状态。
  - 其他：`ui start-battle` 在权威回放状态后重新调用会等待新预览（因 `battlePhase` 回放后为 `operate/finished`，不再误匹配旧状态）；`ui replay` 等待页面 `battle_state:*` + `battleStateRound/Phase` 一致后返回。
- 截图（`%TEMP%`）：`re1999-replay-round1.png`（未结束：回合 2/20、6654 血条、2 张权威手牌、提交禁用）、`re1999-replay-finished.png` / `re1999-replay-finished-final.png`（结算浮层“胜利 / ROUND 2 / 20 / 我方未死亡 1/1 · 敌方未死亡 2/3 · 手牌 2 张”）。

### 仍未完成（目标保持 active）
- **无真实权威回合包**：全部回放/结算展示都来自合成夹具 `app/examples/battle-replay.example.json`（UI 结算浮层已注明）；原版服务器的 `fightStep` 数据/抓包未接入。
- 权威回放模式下界面选牌/提交暂停（只有 `ui replay` 可继续）；预览卡片的费用/合牌规则未在 UI 层启用；`battle_state` 仅整回合应用，无逐事件演出动画（events 只写日志）；“回合推进”由回放包 `curRound` 决定，非界面自行推进。
- 关卡专属结算、奖励、通关条件（`winCondition/advancedCondition` 等）未解释/未实现；白名单外效果仍 fail-closed。
- 下一步可选：① 将 `ReplayBattleFile`/`ApplyRoundPacket` 的每回合结果逐步应用到 UI（事件步进/动画、`ui replay-step`），并让权威模式下的手牌选择基于 `BattleState.hand` + `opers` 生成 `RoundRequest`；② 进一步扩展效果白名单与关卡机制/真实权威包接入。

## 2026-12-29 目标 Round 3：实现战斗回合回放器（Battle Round Interface v1）

按 Round 2 定稿的 `docs/BATTLE_ROUND_INTERFACE.md` 实现引擎/CLI/测试（维护者未提出改接口，自动目标要求继续推进）：

### 完成项
1. **`battle_replay.hpp` / `battle_replay.cpp`**（`re1999::battle`，已加入 `re1999_engine.vcxproj`）：
   - `BattleRuntimeFromPreview(preview)`：实体 = party + `frontlinePreview==true` 的敌方（本关 ally-1、enemy-1..3）；round=1、fightVersion=4、hand 空、actPoint/move=0。
   - `BattleStateToJson(state)`：`re1999-battle-state` v1.0（round/phase/entities/hand/operate/aiUseCards/isFinish/fightResult）。
   - `ApplyRoundPacket(state, packet, rules, endFightResult?)`：两遍式——先完整校验（包络、curRound 顺序、isFinish/fightResult 规则、效果白名单、未知实体、手牌载荷技能可出性、hurtInfo 字段/absorbHurtParam、未知 actType 等），再在状态副本上落账；任一 error → 原状态不变（含 377 越界这类 apply-time 错误也整体回滚）。
   - 12 个效果处理器逐条对应 `FightCalculateDataMgr.playEffectN/processHurtInfo`：`2 DAMAGE`、`3 CRIT`、`4 HEAL`、`9 DEAD`、`25 SHIELD`、`38 BEATBACK`、`40 AVERAGELIFE`、`41 SHIELDCHANGE`、`75 CARDLEVELCHANGE`、`77 EXTRAMOVEACT`、`149 ADDHANDCARD`、`377 UPDATECARDDATA`；`setHp` 夹 `[0,maxHp]`；`79/149/377` 受 `fightVersion` 两处版本分支（≥1 需 `teamType=1`，`=2` 按原版跳过；<4 后追加 `CombineAdjacentCards`）；`processHurtInfo` 的 `absorbHurtParam` 非空 → `UNSUPPORTED_HURT_ABSORB`。
   - 顺序：`extraMoveAct` 取包值/默认 0 → `aiUseCards` 快照重置 → `fightStep` → `nextRoundBeginStep` → `exPointInfo` HP 快照 → 可选手牌分发（`beforeCards1` + `teamACards1` → 相邻合牌）→ `actPoint/moveNum` → isFinish/fightResult → round 前进（未结束 +1；结束保持）。
   - 输出：`events[]`（seq/phase/step/effect/effectType/kind/targetId/hpBefore/hpAfter/... 含 `hurt` 嵌套）、`skipped[]`（BUFF 步、非 MySide 手牌效果、75 缺手牌、2/3 无 hurtInfo）、`ignoredFields[]`（未知/未用字段路径）。
   - `ReplayBattleFile(preview, replayFile, rules)`：校验 `re1999-battle-replay` 包络、stageId 与预览一致、rounds 数量/顺序、`endFight.fightResult`（仅当存在 `isFinish=true` 回合时允许）、逐回合聚合 events/skipped/ignored 并连续重编号 seq、失败时错误路径加 `rounds[i]` 前缀。
   - `SkillRuleInfo` 增加 `playable`（active_1/active_2/unique）供 `INVALID_CARD_SKILL` 校验；`CardRuleTableFromCharacterJson` 填充。
2. **CLI**：新增 `re1999_cli replay --replay FILE [--with-events] [--app-root PATH] [--out FILE]`（stageId/party 从回放文件读取 → 引擎重建预览 → 合并全局合牌表 → 回放；失败/无法建预览退出 3、输出 `ok:false/state:{} /errors/skipped`）。
3. **测试**：`TestBattleReplay`（`app/src/tests/main.cpp`）——初始状态；文档 §9 示例回合（HP 3180/6654、dead、round 2、手牌合并 `30660112+30660121`、aiUseCards、4 个 events 字段断言）；回合顺序/结束/结果规则（ROUND_OUT_OF_ORDER、RESULT_WITHOUT_FINISH、RESULT_VALUE_INVALID、conflict、ROUND_AFTER_FINISH、endFightResult 补结果）；fail-closed 各错误及“有效前缀不落账”原子性；heal/shield/set-hp/clamp/dead/韧性/破韧；手牌效果 75/149/377、teamType 跳过、75 缺下标跳过、377 越界回滚、areaType 非 0 拒绝；fightVersion 3 vs 4 自动合牌差异；extraMoveAct（包值+effect 77 覆盖、缺省重置 0）、actPoint 缺省保持、exPointInfo 绝对 HP/夹值；BUFF 步跳过与 ignoredFields。
4. **示例夹具**：`app/examples/battle-replay.example.json`（明确“合成协议夹具、数值仅示意”，两回合：第 1 回合伤害+发牌合并，第 2 回合击杀+isFinish/fightResult）。
5. **文档**：`docs/BATTLE_ROUND_INTERFACE.md` 改为 v1.0 已实现（API/CLI/约定/变更记录更新）；`docs/INTERFACE_CHANGES.md` 变更记录；`app/README.md`。

### 验证结果（Debug 与 Release 均执行）
- `app\build.cmd Debug` → 退出 0；`re1999_tests.exe`（Debug）→ `All engine/content tests passed.`（含 `TestBattleReplay`）。
- `app\build.cmd Release` → 退出 0；`re1999_tests.exe`（Release）→ `All engine/content tests passed.`
- CLI 合成回放：`re1999_cli replay --replay app\examples\battle-replay.example.json --with-events` → 退出 0；`ok:true, round:2, phase:"finished", isFinish:true, fightResult:1, actPoint:3`；entities：`ally-1 4380`、`enemy-1 11654`、`enemy-2 0 dead`、`enemy-3 11654`；hand：`30660112, 30660121`；events 5 条：`damage(2), hand-distribute, damage(2), dead(9), hp-snapshot`。
- 错误路径：把首回合 `curRound` 改为 5 → 退出 3，`ok:false`、`state:{}`、`errors[0]={ROUND_OUT_OF_ORDER, rounds[0].curRound}`。
- 说明：本轮为纯 C++/CLI/测试/文档改动（+合成夹具），未改 UI；界面进程已停止以便构建，验证后已重新启动。

### 仍未完成（目标保持 active）
- **Web 界面尚未接入回放**：战斗页仍是界面层选牌→提交→“等待权威战斗逻辑”；`battle_state` 消息、提交后调用回放/驱动 HP/演出/回合推进、结算界面尚未实现；`battleLogic.status` 仍 `not-supplied`（内容接口无内嵌求解器）。
- 无 `stage.10805` 的真实权威回合包（服务器/抓包）；现有示例均为合成夹具。
- 白名单外效果（Buff、ChangeWave、ChangeHero、absorbHurtParam 护盾吸收等）未实现；v1 明确 fail-closed。
- 下一轮方向：把引擎回放接入宿主/前端（命名管道/消息 `battle_state`、`ui` 控制触发 `replay`/步进、UI 按 BattleState 更新 HP/回合/手牌/结束态与结算展示），或继续扩展效果白名单/手牌分发与卡片规则联动（`isCardOpEnd` 使用包内 actPoint/extraMoveAct）。

## 2026-12-29 目标 Round 2（开头）：先定接口 — Battle Round Interface v1 提案

- 维护者在 Round 2 开始时指示“先定好接口并给我一个接口说明”。本轮暂不实现回放器，先交付接口文档：**`docs/BATTLE_ROUND_INTERFACE.md`**（v1.0 提案，含总览、字段表、枚举、错误码、C++ API、CLI、完整示例与待确认事项）。
- 接口要点：
  - 五组接口总览：角色（`re1999-character` v0.1）、关卡（`re1999-stage` v0.1）、资源包（Resource Pack v0.1）、**战斗回合（新，v1）**、引擎↔界面/CLI（已有）。
  - D1 `RoundRequest`（引擎→权威）：`opers[]`（仅线字段 `operType/param1` + 可选 `toId/param2/param3/cardParam1`；不含 `skillId/costActPoint` 等本地字段）。
  - D2 `RoundPacket`（权威→引擎）：`curRound`（严格要求等于 state.round）、`fightVersion`（默认 4，仅两处版本分支）、`actPoint/moveNum/extraMoveAct`、`isFinish/fightResult`、`fightStep[]/nextRoundBeginStep[]`（actType 1/3/6 执行；2 跳过；4/5 v1 不支持）、`exPointInfo[]`（HP 快照）、`aiUseCards[]`（仅展示）、`beforeCards1/teamACards1`（可选手牌分发+相邻合牌）、其他原版字段记入 ignored。
  - 效果白名单 v1：`{2 DAMAGE, 3 CRIT, 4 HEAL, 9 DEAD, 25 SHIELD, 38, 40, 41, 75 CARDLEVELCHANGE, 77 extraMoveAct=effectNum, 149 ADDHANDCARD, 377 UPDATECARDDATA}`，逐条对应 `FightCalculateDataMgr.playEffectN/processHurtInfo`；`hurtInfo.reduceHp` 为 HP 增量（`currentHp + reduceHp`，负为伤害），`setHp` 夹 `[0,maxHp]`；`absorbHurtParam` 非空、未列效果、ChangeWave/ChangeHero 等一律 fail-closed 报错，未知实体报错（比原版静默 return 更严格）。
  - D3 `BattleState`：`round/phase/entities[{entityId,characterId,team,maxHp,currentHp,shieldValue,dead,toughness*,isBroken}]/hand[]/operate{actPoint,moveNum,extraMoveAct}/aiUseCards[]/isFinish/fightResult`；初始状态来自 `BuildBattlePreviewMessage`（仅前沿实体）；回放附带 `events[]` 审计日志。
  - D4 `BattleReplay` 回放文件（`rounds[]` + 可选 `endFight.fightResult`，仅当存在 `isFinish=true` 回合时才允许）+ 计划 CLI `re1999_cli replay --replay FILE [--with-events] [--out FILE]` + 计划 C++ API（`battle_replay.hpp`：`BattleRuntimeFromPreview / ApplyRoundPacket / ReplayBattleFile`）。
  - 待确认 9 项见文档 §11（round 语义与递增、extraMoveAct 并入、手牌分发位置、teamType 规则、reduceHp 符号、fail-closed、白名单、CLI 名称、events 输出）。
- 状态：文档已交付（未改代码/构建产物）；Round 1 的 `re1999::battle` 卡片前端规则、测试与 `cards` 命令保持可用。下一步待维护者确认接口后：实现 `battle_replay.hpp/.cpp`、`replay` CLI、`TestBattleReplay`（合成协议夹具，明确非原版结果），再接入 UI 的“等待权威战斗逻辑”阶段。

## 2026-12-29 目标 Round 1：客户端卡片前端规则切片（`re1999::battle`）

自动目标 Round 1 的方向：原版客户端确实包含一批**确定性前端规则**（费用估算、合牌、可用性、操作序列化、本轮操作截止判断），它们不依赖服务器求解。本轮把这批规则从 Lua 取证、落到数据字段、C++ 模块、CLI 与测试；伤害/AI/胜负/回合推进仍坚持“不伪造”。

### 完成项
1. **取证**：新增 `work/battle-analysis/notes-client-card-rules.md`（逐函数行号、分支顺序、输入来源、未覆盖范围）。要点：
   - `FightCardDataHelper.playActCost/moveActCost`（L500-607）：默认 1 费；特殊侧卡、`NotUseActPoint(8)`、`SKILL3(6)`、`Lorenz(10010)`、`SkillNoUseActPoint`、大/小技能 Buff 开关等分支；移动费用：万能牌 0 其余 1。
   - `canCombineCard/combineCard/combineCardList`（L15-224）：同技能同 owner、非万能/特殊、非 Lorenz、非大技能、有下一级；升级并累加 energy；相邻反复合并循环。
   - `canPlayCard/canMoveCard/allPlayCardCantUse`（L653-846）：NotUse/NotMove、Frozen(10001)、Blockade(10005) 仅首尾可出、Unnamed.lock、SKILL3 不可移、特殊侧卡不可移。
   - `FightOperationItemData` + `FightRpc.insertOp`（L112-187）：本地操作字段 vs 线上 `opers[]` 字段（线上只 `operType/param1` + 可选 `toId/param2/param3/cardParam1`；丢 `SimulateDissolve(-99)`、跳 `Rouge2Music(-100)`）。
   - `FightOperationDataMgr:isCardOpEnd`（L162-206）：手牌空/AP 耗尽/全部牌不可出；`MoveCard` 超过 `extraMoveAct` 免费次数后计 AP；`extraMoveAct=-1` 无限移动。
   - 关键边界证据：`actPoint`、`extraMoveAct`、`beforeCards1/2`、`teamACards1/2`、`cardType/energy/enchants/extraInfos` 都来自服务器回包（`FightCalculateDataMgr` L39-40、`FightOperationDataMgr.dealCardInfoPush` L25-28、`FightRoundData` L77-78/113-135、`FightCardInfoData` L7-61）；`json_fight_move_const`/`json_card_deck_const` 在 Lua 中无引用，未据此臆断规则。
2. **数据字段**（`app/tools/build_initial_content.py` → `app/data/characters/*.json`）：
   - `skills[]` 新增 `isBigSkill / bigSkillPoint / effectType / skillEffectType / nextSkillId`；顶层新增 `skillNext{}`；河盗新增 `skillGroups`（`activeSkill/passiveSkill/uniqueSkill/uniqueSkillPoint`）。
   - 值：37 `30660111→12→13`、`30660121→22→23`、`30660131`（big=true, bigSkillPoint=5）；河盗 `222000311→312`、`222000321→322`、`222000331`（big=true, 5）。来源：`json_skill_effect` 的 `isBigSkill/bigSkillPoint/type`；升级链来自 37 `coreGroups` 与河盗 `json_monster_skill_template[2220003].activeSkill`（两角色在 `json_skill_next.json` 均无行）。
3. **C++ 规则模块**：`app/src/engine/include/re1999/battle_rules.hpp` + `app/src/engine/src/battle_rules.cpp`（加入 `re1999_engine.vcxproj`）。导出：`CardRuleTable/CardState/CostContext/Operation`、`MoveActCost/PlayActCost`、`CanCombineCards/CombineCards/CombineAdjacentCards`、`CanPlayCard/CanMoveCard/AllPlayCardsCantUse`、`MakeMoveCardOperation/MakePlayCardOperation`、`IsCardOpEnd`、`BuildBeginRoundOperations/SerializeOper(List)`、`CardRuleTableFromCharacterJson`。未实现项在头文件逐一注明（Rouge2 音乐/附魔合并、万能牌合并路径、Buff 可用性模拟、Season2 覆盖、目标候选等）。
4. **CLI**：`re1999_cli cards [--character ID] [--app-root PATH] [--out FILE]` 输出每个可出技能卡的规则摘要（37 与河盗默认上下文：普通主动 1 费可合/可移、III 级不可再合、至终仪式 0 费不可移不可合）。
5. **测试**：`app/src/tests/main.cpp::TestClientCardRules`——内容表字段断言、费用各分支、合牌判定/连锁（4 张 I 级→1 张 III 级；混合手牌；河盗 II 级封顶）、可用性/Blockade 首尾/Frozen/Unnamed、opers 过滤与字段取舍、isCardOpEnd（AP 用尽、0 费牌、免费移动/无限移动/`extraMoveAct=0`、全不可出、空手牌）。
6. 文档：`docs/INTERFACE_CHANGES.md`（2.1/2.2/2.4 与变更记录）、`app/README.md`（引擎/CLI/限制）同步。

### 验证结果（2026-12-29）
- `re1999_engine.vcxproj` 的 `battle_rules.cpp` 编译无警告；`re1999_tests.exe`（Debug）→ `All engine/content tests passed.`（含新增规则测试）。
- `re1999_cli.exe cards --character character.37` → 退出 0，输出 7 张可出卡：三角正论/曲线映射 I/II `nextSkillId` 指向下一级且 `playCostDefault=1, canCombineDefault=true`；III 级 `nextSkillId=0, canCombineDefault=false`；数与几何的王国 `isBigSkill=true, bigSkillPoint=5, playCostDefault=0, canMoveDefault=false, canCombineDefault=false`。
- `re1999_win.exe` 当次因正在运行的界面进程占用未能覆盖链接（LNK1168）；其余目标（engine/tests/cli）成功。验证后已停止占用实例并完成全量 Debug 构建（见下）。
- **限制未变**：`battleLogic.status="not-supplied"`；UI 仍是界面层选牌演示，尚未消费这些费用/合牌规则；权威回放（fightStep 落账）尚未实现。

## 2026-12-29 本轮完成

### 1. Bilibili 战斗排版与回合流程取证
- 放弃标题误导的 BV1UCtBzyE7M（实为背后灵节点树界面）；改用：
  - **主视频** `BV1q2CozJEH8`「【1999】薪血第一关实战全程手操轴/全零塑」251.48 s / 1280×720（新版 UI，完整战斗流程）。
  - **旧版对照** `BV1u24y1P7Yj`「萌新讲堂第二期：合卡策略 乘区介绍 战斗机制 零基础全面入坑教学」943.25 s / 852×480（2023 旧版 UI，出牌槽 3 格）。
- 抽帧/联系表存于 `work/bili-layout/`（仅取证，不进入应用资源、不转载）。
- 结论写入 **`docs/BATTLE_LAYOUT_REFERENCE.md`**：
  - 布局：左上“轮次/回合/敌我情报/关卡机制条”；顶部中央出牌槽（空=牌背，旧版 3 格/新版 4 格）；**敌左朝右、我右朝左**；头顶血条+5 菱形（战场不常显 HP 数字）；底部右侧手牌（约 7.4%×20.8% 屏，选中后离开手牌→上槽）；左下资源/牌堆；右侧纵向资源槽（模式特有）；右上小图标；敌方回合 `敌方回合 ENEMY TURN`；角色详情浮层等。
  - 回合流程：出牌阶段（顶部空槽 + 底部手牌）→ 选牌（手牌消失、正面卡进入顶部下一个空槽）→ 提交（顶部卡清空、待结算牌聚到右下并逐张消耗、出现伤害数字与“点击屏幕快进”）→ 敌方回合 `ENEMY TURN` → 回合 +1、补牌回到出牌阶段。录像未清楚拍到提交按钮本身，故“选完手牌后提交”的显式按钮为本应用实现选择。

### 2. 战斗页重排（`app/web/index.html`、`css/style.css`、`js/app.js`）
- 全屏战斗层（隐藏应用顶栏）；左上 `.btl-topleft`（轮次 1/1、回合 1/maxRound、敌我情报按钮→证据弹窗、`关卡机制 · 待解析`）；右上 `数据/编队/关卡` 小图标。
- 敌左我右；头顶 HUD 改为细血条（敌橙/我白）+ 5 个空心菱形 + 小号 HP 数字（原版不常显名称/数字，为接口核对保留）；站位/比例取录像（脚底约 65–66% 高，身高 25.5–28.5% 高）。
- 顶部中央 `#battle-slots`：`slotsMax = clamp(playerMax,1,4)` → 本关 3 格；空槽为 CSS 牌背，选中后显示卡面并略上凸。
- 底部右侧 `#battle-hand`：7 张卡面（37 的 神秘术 I ×3 品阶、神秘术 II ×3 品阶、至终仪式 ×1）；CSS 风格化卡面（品阶星、技能名首字、真实分组横幅）；无原版插画/克制标签/英文类型横幅。
- 交互：点击手牌→选入下一个空槽并播放对应 Spine 动作（`skill1`/`skill1_1`/`skill2`/`unique`）；点击槽内牌→移回手牌；右下 `提交`（至少 1 张才可用）→ 底部中央 `等待权威战斗逻辑 / AWAITING BATTLE LOGIC · NO RESOLUTION`、水位文字 `已提交 n 张行动意图 · 未结算`、提交按钮禁用；修改选择自动退出提交态。**不改变 HP、不产生伤害数字、不推进回合。**
- 左下 `.btl-deck-area` 装饰（四芒星+小牌背+圆环/三角，不填造数值）；右侧纵向资源槽（薪血类）未实现。
- 页面状态新增：`battleHand[]`、`battleSlots[]`、`battleSlotsMax`、`battleSubmitted`。
- 调试钩子：`window.__re1999Test.getRigs()` 返回每个 actor 的 `flipX / skeletonScaleX / currentAnimation / rootWorldX / spineWorldX`；另有 `debugSetFlip / debugPlay`（仅调试）。

### 3. 角色朝向修正（用户提醒“注意角色面朝方向”）
- 初次实现把战斗双方统一 `skeleton.scaleX=-1`，导致右侧的 37 背对敌人。经 Spine 运行时数据与同帧对比截图确认后修正：
  - 现有两个 fight 骨架（37、河盗）**原生都朝左**。
  - 战斗内：我方 37 在右 **不翻转**（`flipX=false, skeleton.scaleX=1`）；敌方河盗在左 **翻转朝右**（`flipX=true, skeleton.scaleX=-1`）。
  - 证据：`skill1` 无 `scaleX` 关键帧，原生朝左前方伸手突进（`spineWorldX≈+14.39`），镜像后指尖朝右（`spineWorldX≈-14.37`）；`skill2`（1.2–1.9 s）与 `unique`（0.3–1.633 s）动画中途自带 `bone2.scaleX=-1` 的转身属动画内容，不能作为默认朝向依据。
  - 详见 `docs/BATTLE_LAYOUT_REFERENCE.md` §4.1。接口暂无“原生朝向”字段；后续若接入原生朝右的骨架需补元数据（当前仅按已交付 37/河盗实测处理）。

### 4. CLI / 控制扩展
- `re1999_cli ui` 新增：`card <cardId>`（选牌入槽并播动作）、`uncard <slot>`（取回）、`submit`（提交行动意图，进入等待权威逻辑态）。用法已更新。
- `handleControl` 新增 `select_card / unselect_card / submit_actions`；`WaitForUiState` 仍按“仅本次命令产生的 error 才失败”处理旧错误残留。
- 刷新页面即可加载新 JS（虚拟主机读盘）；Debug 二进制无需为 JS 改动重编译。

### 5. 工具与文档
- `app/tools/resource_pack.py`：修正 `validate` 误把“已安装冲突”当作包校验失败的问题（`validate` 现为纯包校验 `check_installed=False`；`install` 仍检查冲突/`--replace`）。
- 新增 `app/tools/test_resource_pack.py`（stdlib unittest，9 项）：三个源包 validate 通过、list 含已安装包、`install --replace --dry-run` 不改注册表；哈希不匹配、缺文件、未声明文件、路径穿越、重复 assetId、未知引用均返回退出码 3 且报对应错误码。
- 新增 `docs/BATTLE_LAYOUT_REFERENCE.md`；新增 `docs/INTERFACE_CHANGES.md`（character/stage v0.1 实际字段、资源包 v0.1、引擎消息、语义标签、变更记录）；重写 `app/README.md` 与本文档。
- 未修改 `outputs/`、`original/`、`extracted/`、`viewer/`；未创建 git 提交/远程/定时任务；未改顶层 `STATUS.md`。

## 已执行验证（2026-12-29）

### 构建与测试
- `app\build.cmd Debug` → 退出 0（engine/cli/tests/win_host 全部成功）。
- `app\test.cmd Debug` → `All engine/content tests passed.`
- `app\build.cmd Release` → 退出 0；`re1999_tests.exe`（Release）→ `All engine/content tests passed.`
- Release 构建发生在 CLI 新增命令之后；其后改动仅 JS/Python/文档，JS 由 Debug 宿主载入同一磁盘文件并已做运行验证。

### 离线 CLI
- `re1999_cli validate --app-root app` → `ok:true, stages:1, characters:2, assets:5`（退出 0）。
- `catalog`、`preview --stage stage.10805 --party character.37` → 退出 0，输出写入 `%TEMP%`。
- `resource_pack.py list` → 列出 `derived.stage.10805@4.2.0-190.r1 [custom] assets=2`、`official.character.37@4.1.0-180.r1 [official] assets=1`、`official.enemy.180201@4.2.0-190.r1 [official] assets=2`（退出 0）。
- `resource_pack.py validate work/resource-packs/<id>` ×3 → 退出 0。
- `python app\tools\test_resource_pack.py -v` → `Ran 9 tests ... OK`（退出 0）。

### 宿主 + CLI 实际流程（Debug host，WebView2 CDP 端口 9337）
- `ui state/stage/formation/start-battle` → 退出 0；`screen=battle`、`battlePhase=awaiting-battle-logic`、`battleSlots=[null,null,null]`、`battleHand` 7 项、`spine.actors` 4（ally-1 + enemy-1..3）。
- `ui card 30660111 / 30660121 / 30660131` → 槽位依次为 `['30660111', None, None]` → `['30660111', '30660121', None]` → 满 3 槽，手牌 7→4，`lastAction=card:select:<id>:slot<k>`。
- `ui submit` → 退出 0，`battleSubmitted=true`、`lastAction=submit:3:awaiting-authority`、`battlePhase` 仍为 `awaiting-battle-logic`。
- `ui uncard 1` → 槽 1 清空、手牌回 5、`submitted=false`；再次 `submit` → `submit:2:awaiting-authority`；`card 30660113` 补入 → 槽 1 = `30660113`。
- `ui anim ally-1 skill2` → `animation:ally-1:skill2:ok`；`ui modal battle` / `close` → 弹窗开/关，`modalOpen` 正确。
- 空编队保护：此前已验证 `start-battle` 在空队伍时 `error:party is empty`（退出 3），随后重新 deploy 可成功（旧错误不阻塞新命令）。

### 朝向实测（页面 CDP）
- 修正后 `getRigs()`：`ally-1: flipX=false, skeleton.scaleX=1, anim=idle`；`enemy-1..3: flipX=true, skeleton.scaleX=-1`。
- 选牌时 `skill1` 进行约 0.7 s：`ally-1.currentAnimation=skill1`、`spineWorldX≈-9.09`，截图中 37 指尖朝左指向敌人。
- 对照实验：原生 `skeleton.scaleX=1` 时 `spineWorldX≈+14.39`（指尖朝左）；强制镜像时 `≈-14.37`（指尖朝右，错误状态）。

### 截图（`%TEMP%`，本机临时产物）
- `re1999-bili-battle-facing-fixed.png`：初始战斗页（敌左朝右、37 右朝左、3 空槽、7 手牌）。
- `re1999-bili-battle-skill-facing-fixed.png`：选「三角正论」后 37 朝左施放 `skill1`、槽 1 卡面、提交按钮亮起。
- `re1999-bili-battle-selected.png`（3 槽满）、`re1999-bili-battle-submitted.png`（提交后等待权威逻辑横幅；为朝向修正前截取，仅布局/交互参考）。
- 取证帧/局部放大在 `work/bili-layout/`。

### 环境与方式说明
- CUA（computer-use）此前访问 `re1999_win.exe` 时审批超时，未再重试；界面验证全部通过 **命名管道 CLI + WebView2 远程调试（CDP）** 完成（用户已明确允许截屏）。
- 运行实例环境：Windows，CSS 视口 1362×778、DPR 1.75，截图 2384×1362；Debug 宿主位于 `app\build\bin\Debug\x64\`。

## 已知限制 / 未实现

1. **无权威战斗**：无伤害/治疗/暴击/克制/技能效果结算、无抽牌/合卡/弃牌、无敌方 AI、无死亡/波次/胜负/结算界面；提交只是界面意图暂存。
2. 数值为原始配置行静态值（37 120 级行 HP 4380/ATK 947 等；河盗普通模板 HP 11654），未应用洞悉/共鸣/心相/塑造等加成，未实战校验。
3. 出牌槽按旧版 3 格与 `playerMax=3`；新版录像为 4 格（差异未定论）。手牌是 37 技能记录的卡面展开，不是真实抽牌。
4. 卡面为 CSS 风格化，无原版插画/克制标签/英文类型横幅；无选目标浮层、变卡弹窗、角色详情浮层、至终仪式演出、自动战斗/倍速。
5. 无 BGM/环境音（raw ID 保留、资源缺失）；背景为派生近似预览；无原版战斗场景特效/镜头。
6. 角色“原生朝向”未入接口（当前按 37/河盗实测：我方不翻、敌方翻）；其他角色/敌方原生朝向不同则需补元数据。
7. 无真实 8-5（10805）战斗实录；使用同时代/近版本实战 + 旧版教学对照（用户确认各关布局一致）。主视频含“血红之域/薪血/纵向资源槽”等模式特有元素，未在 10805 复刻。
8. 无 CI；Release 构建未重新打包发布；`docs/RESOURCE_IMPORT_INTERFACE.md` 等早期草案未逐条同步（以 `docs/INTERFACE_CHANGES.md` 为准）。

## 下一步

1. 接入权威战斗事件流（服务器等价 `fightStep/actEffect/hurtInfo/aiUseCards/isFinish`）：按录像流程驱动 角色行动结算 → 敌方回合 → 回合+1 → 结算；把当前选牌队列作为 `opers` 意图输入。
2. 角色/资源接口增加“原生朝向”元数据，按角色决定战斗内镜像；新角色/关卡按 v0.1 接口扩充并导入资源。
3. 如需更贴近原版：补卡牌插画/类型字段（当前技能记录无 Attack/Buff 分类字段）、角色详情/选目标浮层、关卡机制解释；若取得 8-5 实录再核对关卡专属 UI。
4. 继续补自动化（UI 回归脚本、C++ 测试覆盖新状态字段）与 Release 下的界面冒烟测试。
