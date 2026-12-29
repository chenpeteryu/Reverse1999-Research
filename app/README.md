# Reverse1999Local — Windows 本地战斗应用工程（初版）

- 更新时间：2026-12-29
- 当前状态：**初版可运行外壳 + 数据/资源接口 + 关卡选择/编队/战备预览 + 命令行调试控制**。
- **核心边界**：原版客户端（4.0.0 反编译，`work/battle-analysis/notes-client-protocol.md`）不包含权威伤害公式、技能求解、敌方 AI 或胜负判定——它只提交操作意图（`BeginRoundRequest.opers`），由服务器返回 `round.fightStep[] / actEffect[] / hurtInfo / aiUseCards / isFinish`。因此本工程**没有可执行的权威战斗结算**：战斗页是“战备预览 + 原版排版 + 选牌/提交界面状态”，不伪造伤害、扣血、AI、回合推进或胜负。要成为真正可玩的原版战斗，必须先接入服务器等价的战斗事件流/权威逻辑包。
- 相关文档：
  - `docs/BATTLE_LAYOUT_REFERENCE.md`：Bilibili 实战录像取证的排版与回合流程（2026-12-29）。
  - `docs/BATTLE_ROUND_INTERFACE.md`：战斗回合接口 v1（RoundRequest / RoundPacket / BattleReplay / BattleState；2026-12-29 已实现引擎/CLI/测试，并接入宿主逐回合回放与界面）。
  - `docs/INTERFACE_CHANGES.md`：角色/关卡接口 v0.1、资源包 v0.1、引擎-前端消息、语义标签。
  - `docs/HANDOFF_INTERFACE_ART_CONTENT.md`：交给资源解析/美术制作/内容对话的接口与美术交付说明（放哪里、如何整理、如何校验）。
  - `docs/status/windows-implementation.md`：实现状态与验证记录。
  - `docs/PLAN_WINDOWS_IMPLEMENTATION.md`、`docs/RESOURCE_IMPORT_INTERFACE.md`：早期草案（顶部带状态提醒；实际实现以 `docs/INTERFACE_CHANGES.md` 为准）。

## 当前功能

1. **本地内容接口**（`app/data/`）
   - 角色（敌我双方）：`characters/character_37.json`（37，ally）、`characters/enemy_180201.json`（河盗，enemy）。
   - 关卡：`stages/stage_10805.json`（10805「地狱之船」，含原始 `json_battle`、敌方 5 槽编组、场景 254/25401、BGM/环境音 raw ID、机制原始字段、奖励候选、取证 trace）。
2. **接口内美术资源与导入工具**
   - 每个角色/关卡 JSON 在 `art.resources` 中自带本接口美术：`root`（`resources/interfaces/...`）、`files[]`（路径/字节数/SHA-256）、`assets[]`（Spine/Image 描述）。新角色/新关卡必须携带自己的美术文件，不能只填原版或其他接口的 `assetId`。
   - 现有 37、河盗、关卡 10805 的美术已迁入 `app/resources/interfaces/characters/...` 与 `.../stages/...`。`app/resources/installed-packs.json` 仍保留 Resource Pack 注册能力，但当前 `packs` 为空；旧 `art/`、`custom/` 包目录仅作迁移/暂存来源，运行时不注册。
   - 新增 `app/tools/interface_art.py` 离线校验接口美术：路径安全、根目录位于 `interfaces/` 且各接口目录互不重叠、文件存在/字节数/实际 SHA-256、Spine/Image 字段与引用、未声明文件、assetId 全局唯一及接口本地归属。
   - `app/tools/resource_pack.py`（Resource Pack v0.1）仍可作为资源制作/暂存工具：`validate / install / list`、schema 与路径安全、SHA-256/大小校验、未声明文件、资源引用、安装冲突、`--replace/--dry-run/--report`（原子替换+备份）。
3. **C++20 引擎**（`re1999_engine`）
   - 启动时先读取 `installed-packs.json`（允许 `packs: []`），随后逐个接口读取 `art.resources`：校验 `root` 为 `resources/interfaces/` 下的安全相对路径、各接口根目录唯一且不互相嵌套、目录非符号链接、`files[]` 非空且唯一、文件存在/字节数匹配并用 Windows BCrypt 实际核对 SHA-256、`assets[]` 非空且 assetId 全局唯一/字段完整/引用本接口文件；注册结果带 `origin:"interface"`、`sourceInterface:<角色或关卡ID>`。角色 `art.battleAssetId`/`portraitAssetId`、关卡 `chapter.coverAssetId`/`scene.backgroundAssetId` 必须在本接口 `art.resources.assets` 中声明并由本接口文件提供，不能借用其他接口或原版包资源；缺少 `art.resources`、清单/文件/哈希/引用不合格或根目录冲突时拒绝启动并返回结构化诊断。
   - 生成 `catalog` 与 `battle_preview` 消息（仅战备：`phase:"awaiting-battle-logic"`, `round:1`）。`catalog`/`battle_preview` 输出关卡 `roleNum` 与派生 `maxPartySize`；预览成员带 `reserve` 标记，`maxPartySize` 以关卡 `roleNum` 为准而不是 `playerMax`。
   - **本地战斗数据适配**（`re1999/local_world.hpp/.cpp`，2026-12-29 新增）：`local::BuildWorldFromContent(ContentCatalog, stageId, partyIds)` 生成完整 `local::World`——我方总编队按 `roleNum`、在场容量按 `playerMax`，敌方总槽位按 `enemySlots`、在场容量按 `monsterMax`；超出在场容量的单位作为 `listType="sub"`、`isSub=true`、`position=0` 的后备实体保留在 `inList=true`。返回 `STAGE_NOT_FOUND / EMPTY_PARTY / PARTY_TOO_LARGE / DUPLICATE_PARTY_MEMBER / INVALID_PARTY_MEMBER / INVALID_CHARACTER_STATS / INVALID_STAGE_CONFIG` 等明确错误。该适配器只组装数据，不提供 Rules、伤害或 AI；旧回放 `BattleRuntimeFromPreview` 仍只纳入在场单位。
   - **实时统计消费者核心**（`re1999/battle_statistics.hpp/.cpp`，2026-12-29 新增）：`local::BattleStatistics` 仅消费 `Result.ok=true` 的 `Result.events`，按 `(matchId, revision, eventIndex)` 去重，累计各实例造成伤害/受到伤害/提供治疗和伤害分类（空分类 `unknown`），并保存 `absorbed/excess` 分量；支持 `RegisterEntities` 预建零值行和 `Reset(matchId)` 清场。独立统计窗口/宿主接线尚未实现。
   - **LocalMatch 协调层**（`re1999/local_match.hpp/.cpp`，2026-12-29 新增）：`local::LocalMatch` 拥有一个 Session 和一个 BattleStatistics；校验场次 ID，成功 Advance 才按提交后的 revision 统计 `Amount` 事件，失败/过期/跨场不污染。`ToJson()` 输出 `re1999-local-match-state`（phase/revision/双方预告/统计/BattleState）；宿主 local 模式后续直接复用，当前仍未接入 UI。
   - **hurtInfo 归因保真**（2026-12-29）：回放 `HurtInfo` 新增保留 `hurtEffect/critical/damageFromType/fromUid/skillId/effectId/configEffect/buffActId/buffUid/hurtMergeFlag/careerRestraint/assassinate/immunityFromType`；`critical` 按 `hurtEffect∈{3,131,268}` 推导，不改变 HP/护盾落账。`WorldBuildResult` 同时携带双方 `CardRuleTable`，`PlanCards` 用 `isBigSkill` 标记 `Action.ultimate`。
   - **LocalRulesBase**（`re1999/local_rules.hpp/.cpp`，2026-12-29 新增）：`LocalRulesBase` 只实现客户端可确认的 `Plan`（PlanCards）、`Controlled`（Dizzy 等硬控与 Seal 终极）和 MySide `Targets`；`Begin/EnemyChoices/Resolve/End` 保持纯虚，未把未知 AP/发牌/敌方 AI/伤害公式造出来。
   - **客户端卡片前端规则**（`re1999::battle`，`battle_rules.hpp/.cpp`，2026-12-29）：按原版 Lua `FightCardDataHelper / FightOperationItemData / FightOperationDataMgr / FightRpc` 实现本地确定性规则切片——移动/出牌费用估算（默认 1 费；万能牌移动 0、`SKILL3` 0、`NotUseActPoint`/Lorenz/Buff 开关等分支）、相邻合牌（同技能同 owner、下一级 `nextSkillId`、大技能不可合、升级累加 energy）、可出/可移/整手不可用判断（Frozen/Blockade/NotUse/NotMove/Unnamed.lock/SKILL3）、操作对象与 `opers[]` 线格式（只上线 `operType/param1` + 可选 `toId/param2/param3/cardParam1`，丢弃 `SimulateDissolve(-99)`、跳过 `Rouge2Music(-100)`）、以及 `isCardOpEnd`（AP 用尽/手牌空/全不可出；`extraMoveAct` 免费移动次数）。**这些是客户端交互/前端规则，仍不含伤害/AI/结算**；`actPoint/extraMoveAct/手牌/卡牌字段` 均由权威回包提供。取证见 `work/battle-analysis/notes-client-card-rules.md`。
   - **规则投影 / opers 校验**（Round 7/16/19）：`EvaluateBattleCardRules` 为当前手牌生成每张牌的 `playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/canCombineWithNext/universalTargets/skillLevel/nextSkillId/universalEligible/upgrades`、`allPlayCardsCantUse` 与基线 `isCardOpEnd`；`universalTargets` 对万能牌列出可升级目标的原始 1 起下标；`upgrades[]` 为该牌后续每一级的 `skillId/skillLevel/nextSkillId/playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/universalEligible`，供 UI 在本地升级后继续投影规则。`ValidateCardOpers` 按原版顺序模拟 `MoveCard(1)` 重排、`PlayCard(2)` 移除/当前 1 起下标、`MoveUniversal(3)` 移动万能牌→目标升级一级→继续普通相邻合牌，并校验费用/AP/免费移动；旧下标 `(1,2)` 会被 `HAND_INDEX_OUT_OF_RANGE` 拒绝（两张牌正确意图是 `(1,1)`）。万能牌升级按 `skills[].rank`：Universal1 仅 rank1，Universal2 可 rank1/2；目标不可为万能/SKILL3/特殊侧/Lorenz 附魔，错误码 `CARD_NOT_UNIVERSAL`/`UNIVERSAL_COMBINE_NOT_ALLOWED`。界面 `ruleCanPlayNow` 用 `canPlayAtEdge/requiresEdge` 按当前 `handOrder` 的位置动态计算 Blockade 可出性；支持 1/2/3，其他类型与载荷 fail-closed。**Round 57 目标候选**：`SkillRuleInfo` 读取技能 `effect.targetLimit/logicTarget/behavior1..9`；`GetTargetCandidates` 按 targetLimit（0 None/1 敌方/2 我方）、logicTarget=="3" 排除施法者、CantSelect/CantSelectEx Buff 过滤，排除 non-active/sub/assistBoss；behavior60032 因缺 skillGroup 数据返回空 fail-closed；`cardRules.hand[]/upgrades[]` 输出 `targetCandidates`，`ValidateCardOpers` 非空 PlayCard.toId 不在候选时返回 `TARGET_NOT_ALLOWED`；界面选牌自动选合法目标（MySide 必杀自动选 ally），每个 PlayCard 动作独立记录 targetEntityId。**Round 58 费用特性**：`CostContextForCard` 从 owner Buff `featureTypes[]` 映射 SkillNoUseActPoint/BigSkillNoUseActPoint/NotBigSkillNoUseActPoint，EvaluateBattleCardRules 与 ValidateCardOpers 均用每张牌 owner 的 CostContext 计算 playCost。**Round 59 PlayCard 扩展载荷**：ValidateCardOpers 支持 param2 弃牌（移除 param1 后的 1 起下标，>0 弃牌并合牌，0 为 UI 无弃牌哨兵）、param3 覆盖技能（按覆盖后技能校验可出/费用/目标，未知技能 INVALID_CARD_SKILL）、cardParam1 字符串透传；UI 仍不生成这些载荷。**Round 60 自动合牌**：ValidateCardOpers 在 MoveCard/PlayCard/MoveUniversal 每步后调用 CombineAdjacentCards，CardOperValidation.finalHand 输出最终手牌；界面 rebuildAuthUiFromActions 同步在每次 move/play/move-universal 后合并相邻同 uid/skill 牌（累加 energy、升级 rule），后续 op 的当前手牌下标与校验器一致。**Round 61 快照扩展**：337/换波支持队伍 `bloodPool{value,max}`、`heatScale{value,max,crystal}`（字段缺省保留旧值；BattleState 输出数组）及 `assistBossInfo.roundUseLimit/exceedUseFree/params/type`；**Round 62 修正**：265 只更新 currCd/cdCfg/formId/skills（兼容旧 cfgCd），保留既有其他 Boss 配置/计数；337/换波存在 assistBossInfo 时重置 paTaPreUsePower/paTaPreCostCd/paTaUseCardCount=0，BattleState 输出 paTaRuntime。**Round 63 customData**：337/换波按 FightCustomData 规则保存全类型 customData（type 1/3/4/5/6/7/8/9/10 JSON 解码，type2 及其它保持原始字符串），BattleState 输出 customData[{type,data}]；type4 的 hero2Health 继续投影 survivalHeroHealth；JSON 类型坏 data 原子拒绝。**Round 64**：BattleState 新增 `enemyIndicators[]`（defender.indicators）；type7 Rouge2 `buffId2CheckRelicMap` 解析为 `rouge2BuffId2RelicDict` 输出，内嵌 JSON 非字符串/非法时报 INVALID_FIELD。
   - **MoveCard 界面、拖拽与时间顺序混排**（Round 8/9/10）：权威模式下悬停任意在手牌显示 ◀/▶ 重排按钮，也可直接拖拽一张手牌到另一张的目标位置（`dragover` 高亮 `.drop-target`，`drop` 记录 `{kind:"move",cardId,targetCardId}`，按目标当前位置生成 `MoveCard(from,to)`）；仅当未提交、`canMove`、当前手牌仍有可出牌、目标/边界有效、当前/移动后费用不超过 AP 时可用。移动按 `extraMoveAct` 计入已选费用。`battleUi.actions` 按用户操作时间顺序记录 move/play，`rebuildAuthUiFromActions()` 从原始 `BattleState.hand` 重放：MoveCard 重排当前手牌、PlayCard 移除当前下标并记下该步 1 起下标；支持 `Play → Move → Play` 混排、仅 MoveCard 提交；点击任意出牌槽撤回 Play 后重放剩余动作并重算后续 Move/Play 下标。CLI `ui move-card <cardId> <-1|1>`。（Round 19/20）万能牌以 `drag-only` 保留拖拽、点击仍拒绝；仅可拖到当前规则允许的目标，记录 `{kind:"move-universal"}` 并生成 `{operType:3,param1,param2}`。动作重放从 `baseCards` 克隆并按 `upgrades[]` 更新目标牌技能名/描述/品阶/动画提示与规则；升级后目标可继续被下一张万能牌升级（U1 仅 rank1、U2 可 rank1/2），并可继续 `PlayCard`/`MoveCard`，不再锁定后续本地操作。CLI 新增 `ui move-universal <universalCardId> <targetCardId>`。
   - **战斗回合回放器**（`re1999::battle`，`battle_replay.hpp/.cpp`，2026-12-29 已实现；Round 11–80 扩展回放逻辑）：按 `docs/BATTLE_ROUND_INTERFACE.md` v1 校验并确定性回放权威 `RoundPacket`——初始状态来自 `battle_preview`（我方 + 前沿敌方）；步骤支持 actType 1/3/6 效果、2 跳过、4 CHANGEHERO（位置交换、actEffect 107 实体替换、活动列表/字典区分；BattleState 仅输出活动实体，效果 162 可嵌套 4）、5 CHANGEWAVE（`waveFights[]` FIFO 队列，BattleState 输出 `waveQueueCount`；效果 162 可嵌套 5）；337/换波快照重建活动列表时按 `listType` 区分总是替换的列表与缺省保留的可选单实体（playerEntity/assistBoss/emitter/vorpalith），未进新列表的旧实体保留为字典实体（`inList=false`），BattleState 输出 `entities[].listType`；并更新 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid`（`fightVersion` 不变）；结束包可选 `endDungeon`（EndDungeonPush 规范化投影：星级/首通/经验/五类 bonus/dropBonus/记录字段，仅 isFinish=true 接受，BattleState 输出 `endDungeon`）；支持 **298 个效果类型**：181 个处理器（153 个非空 playEffectN 处理器 + 13 个有状态 work 层处理器 138/139/140/158/161/241/318/333/334/335/340/358/388 + 15 个纯表现 work-only 处理器 198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001）和 117 个当前按空处理器 no-op（其中部分 work 映射仍待审计）；处理器 `{2 DAMAGE, 3 CRIT, 4 HEAL, 5 BUFFADD, 6 BUFFDEL, 7 BUFFUPDATE, 9 DEAD, 12 BLOODLUST, 18 DAMAGEEXTRA, 25 SHIELD, 38 BEATBACK, 40 AVERAGELIFE, 41 SHIELDCHANGE, 54 REDEALCARD, 56 BUFFDELNOEFFECT, 57 HEALCRIT, 58 UNIVERSALCARD, 59 DEALCARD1, 60 DEALCARD2, 62 SHIELDDEL, 67 MONSTERCHANGE, 75 CARDLEVELCHANGE, 77 EXTRAMOVEACT, 78 SPCARDADD, 85 CARDEFFECTCHANGE, 86 SUMMON, 91 EXPOINTMAXADD, 96 CLEARUNIVERSALCARD, 97 CHANGECAREER, 107 CHANGEHERO, 108 MAXHPCHANGE, 109 CURRENTHPCHANGE, 110 KILL, 111 EXPOINTCHANGE, 113 EXSKILLPOINTCHANGE, 117 INDICATORCHANGE, 125 MULTIHPCHANGE, 127 POWERMAXADD, 128 POWERCHANGE, 130 ORIGINDAMAGE, 131 ORIGINCRIT, 133 CARDREMOVE, 134 SUMMONEDADD, 135 SUMMONEDDELETE, 136 SUMMONEDLEVELUP, 138 MAGICCIRCLEADD, 139 MAGICCIRCLEDELETE, 140 MAGICCIRCLEUPDATE, 141 CHANGETOTEMPCARD, 149 ADDHANDCARD, 152 REMOVEENTITYCARDS, 153 CARDSCOMPOSE, 154 CARDSPUSH, 155 CARDREMOVE2, 156 BFSGCONVERTCARD, 157 BFSGUSECARD, 158 BFSGSKILLEND, 161 BFSGSKILLSTART, 162 FIGHTSTEP, 167 STORAGEINJURY, 170 CARDACONVERTCARDB, 171 HEROUPGRADE, 174 NOTIFYUPGRADEHERO, 188 ROUGEPOWERLIMITCHANGE, 189 ROUGEPOWERCHANGE, 190 ROUGECOINCHANGE, 191 ROUGESPCARDADD, 192, 193, 195, 196 MASTERCARDREMOVE, 197 MASTERADDHANDCARD, 198 FIGHTCOUNTER, 202, 206 MOVE, 207 MOVEFRONT, 208 MOVEBACK, 212 CHANGEROUND, 214 EXPOINTOVERFLOWBANK, 222 RESISTANCES, 228, 233 ENTERFIGHTDEAL, 234 LAYERHALOSYNC, 235 SUBHEROLIFECHANGE, 236 GUARDCHANGE, 238 ENTITYSYNC, 241 NOTIFIYHEROCONTRACT, 244 SPEXPOINTMAXADD, 246 GUARDBREAK, 247 CARDDECKGENERATE, 248 CARDDECKDELETE, 249 DELCARDANDDAMAGE, 251 PROGRESSCHANGE, 252 ASSISTBOSSSKILLCD, 253, 256 PROGRESSMAXCHANGE, 258 ZXQREMOVECARD, 260 ASSISTBOSSCHANGE, 263, 264, 265 ASSISTBOSSSKILLCHANGE, 267 ADDITIONALDAMAGE, 268 ADDITIONALDAMAGECRIT, 270 ACT174USECARD, 271, 272 TOWERSCORECHANGE, 273 ACT174MONSTERAICARD, 274 AFTERREDEALCARD, 275 TEAMENERGYCHANGE, 276 ALLOCATECARDENERGY, 277 EMITTERENERGYCHANGE, 279 CARDDECKCLEAR, 280 EMITTERCREATE, 282 SHAREHURT, 283 PLAYERFINISHERSKILLCHANGE, 287 EMITTERREMOVE, 291 SIMPLEPOLARIZATIONLEVEL, 293 CALLMONSTERTOSUB, 295 POWERINFOCHANGE, 306 REDORBLUECOUNTCHANGE, 308 CARDHEATINIT, 309 CARDHEATVALUECHANGE, 310 CARDDECKNUM, 314, 316 SAVEFIGHTRECORDUPDATE, 318 ROUNDOFFSET, 320 ADDSPHANDCARD, 322 CLEARMONSTERSUB, 323 FIGHTTASKUPDATE, 325 REMOVEMONSTERSUB, 326 ADDCARDRECORDBYROUND, 330 FIGHTPARAMCHANGE, 333 BLOODPOOLMAXCREATE, 334 BLOODPOOLMAXCHANGE, 335 BLOODPOOLVALUECHANGE, 337 NEWCHANGEWAVE, 338 CHANGECARDENERGY, 339 CLIENTEFFECT, 340 MAGICCIRCLEUPGRADE, 341 NUODIKARANDOMATTACK, 342 NUODIKATEAMATTACK, 344 GETSECRETKEY, 345 SURVIVALHEALTHCHANGE, 349, 350 BUFFACTINFOUPDATE, 351 REALDAMAGEKILL, 352 BUFFDELREASON, 353 RANDOMDICEUSESKILL, 354 TOWERDEEPCHANGE, 356 ADDMAXROUND, 358 CRYSTALSELECT, 359, 360 ROUGE2MUSICCARDCHANGE, 361 ROUGE2MUSICBALLCHANGE, 363 INDICATORDIFFCHANGE, 367 EMITTEREXTRADEMAGE, 368 EXTCAREERWEAK, 369 TOUGHNESSRECOVER, 370 TOUGHNESSCHANGE, 371, 372 INITDEVICE, 373 DEVICESKILLINDEX, 374 DEVICEPOWERCHANGE, 375 TOUGHNESSRESET, 376 MOVECARD, 377 UPDATECARDDATA, 378 INSERTHANDCARD, 381 COUNTERCHANGE, 382 DEVICEPOWERCLEAR, 383 DEVICESTOP, 384 QTEPLUGINCREATE, 385 QTEPLUGINMAXCHANGE, 386 QTEPLUGINUPDATE, 387 QTEROUNDCHANGE, 388 QTETOTALDAMAGEUPDATE, 389 ENTITYSTATUSUPDATE, 390 CLUEADD, 391 CLUEDEL, 1000 EZIOBIGSKILLDAMAGE, 1001 EZIOBIGSKILLORIGINDAMAGE, 1002 UPDATEITEMPLAYERSKILL}`（含 HP/护盾、absorbHurtParam.reduceShieldBuffMap 普通护盾与 reduceTeamShareShieldBuffMap 团队分摊护盾扣除、Guard、Buff 字典 add/update/del（56 与 6 共用删除）、exPoint 变化、手牌删除/覆盖/替换/合牌（196/197 别名 133/149，274/276 同 154，320 追加不合牌，170 同 156 覆盖手牌且不合牌，270 按 reserveStr 的 # 下标删除手牌且任何版本不合牌）、59/60 显式发牌、58/96 万能牌生成/清空、108 最大 HP 变化、130/131/267/268/282 仅按 hurtInfo 落账、235 直接 currentHp 不夹值、359/371 复用 149 加牌语义；233 同 59 分发合牌，258 仅 MySide 删除单牌且不合牌，234/306/326 同 7 updateBuff，157 删单牌不合牌，360 同 154 整手替换，369/370 设置/累加两项韧性，97 设置职业，141 标记临时牌，174 记录可升级 ID，214 增加储存激情并可更新 Buff，291 设极化等级，356 累加回合偏移，368 替换额外职业弱点，91/113 在 Common 下累加激情上限与唯一技能费用，127/128/295 更新 powerInfos 的 num/max 或整项刷新，338 修改手牌 energy，349 同 7 更新 Buff，354/363 更新 indicators，117 增清 indicator，350 更新/追加 Buff actInfo，375 重置韧性，378 插牌不合牌，381 设 counter，389 设 status/dead，247/248/310 调整 deckNum，330 累加 fightParams，78/191 追加默认牌，188-190 累加 Rouge 数据，272 累加 PaTaScore，283 覆盖终结技信息，206/207/208 设置位置，252 设置助理 Boss CD，308/309 维护卡牌热度，134-136 维护召唤物，167 更新 Buff，275 累加队伍能量，323 更新战斗任务，384-387 更新 QTE，390/391 增删线索，251/256 更新进度，273 保存敌方 174 卡，277 改发射器能量，361 更新 RouGe2 音乐，376 轮换手牌，265 切换助理 Boss 技能，325 移除实体，345 改生存生命，372/374/382 维护设备区功率，373/383 改设备索引/启停，1002 更新物品技能，67/86/125/171/238/260/316 upsert 实体，280/287 管理发射器实体，293/322 管理子实体，54 重发牌，162 执行嵌套步骤，212 前进字段回合，107 CHANGEHERO 切换实体并维护 normal/sub，244 按 SpExPointMaxAdd 特性设置上限/费用，337 按嵌套 FightData 快照更新已建模状态并在 updateFightData 后恢复 fieldCurRound/param18）；另 117 个当前按空处理器 no-op（其中部分仍有 work 映射待审计；事件 `kind:"noop",emptyHandler:true`，不应用 payload/hurtInfo，当前回放状态不变；完整集合见 `docs/BATTLE_ROUND_INTERFACE.md` §3.5）；Round 66 的 138/139/140/340 按 `FightWorkMagicCircle*` 更新 `magicCircle`（139 仅清 id、140 仅同 id 覆盖、138/340 无条件六字段覆盖）；Round 67 的 358 对已存在 heatScale 直接设置 crystal，388 直接覆盖 `qteTotal` 并在 BattleState 顶层输出；Round 68 的 198/341/342/344/352/367/1000/1001 作为纯表现 work-only 接受，只产生 `kind:"presentation",presentationOnly:true` 事件且不改变 BattleState；Round 69 的 161/158 切换 forceParallelSkill 与 bfsgUniqueSkillActive 并在 BattleState 顶层输出；Round 70 的 318 按 getMaxRound() 语义重编号 maxRound/roundOffset 并保持有效上限，BattleState 输出 roundOffset/maxRoundEffective，UI 回合上限优先使用 maxRoundEffective；Round 72 的 241 保存 notifyContract（targetId 可选、reserveStr 按 # 分割保留空段，BattleState 顶层输出）；Round 73 的 222/246/249/279/351 作为纯表现 work-only 接受，仅产生 presentation 事件且 BattleState 不变；Round 75 的 339 CLIENTEFFECT 按同一分支接受（仅客户端 UI 事件/表现视图，不改 BattleState）；Round 76 的 353 RANDOMDICEUSESKILL 按同一分支接受（仅骰子视图/tempMgr.douQuQuDice，只在 FightDiceView 使用）；Round 78 的 RoundPacket 顶层 heroSpAttributes 按 uid 保存 HeroSpAttributeMO 的 24 个字段（空数组保持旧值），BattleState 输出排序 heroSpAttributes[]；Round 79 的顶层 skillInfos 在非空时按输入顺序整体重建 clothSkillInfos（skillId/cd/needPower/type），空数组保持旧列表；Round 80 的顶层 power 出现时更新 BattleRuntime.power（缺失保持），事件 power-set 并在 BattleState 输出，未声明 effectType 仍 fail-closed；`ParseCardInfo` 除角色普通技能外仅额外放行万能牌 ID `30000001`/`30000002`；58 追加 `uid="0"`、`skillId=effectNum` 的默认 CardInfo，96 删除全部万能牌（`fightVersion<4` 合牌），108 直接改目标 `maxHp` 且不立即夹 `currentHp`/不处理 `hurtInfo`；`EntityRuntime.buffs` 以规范化 uid 保存原始 Buff 条目并在 `BattleState.entities[].buffs[]` 输出；`EntityRuntime.guard` 由效果 236 维护并在 `BattleState.entities[].guard` 输出；`EntityRuntime.exPoint` 由 `exPointInfo.exPoint` 与效果 111 更新并在 `BattleState.entities[].exPoint` 输出；`exPointInfo` HP 快照、`beforeCards2/teamACards2` 发牌缓存、`actPoint/moveNum/extraMoveAct/isFinish/fightResult`；`fightVersion` 控制原版版本分支：`>=4` 不自动发牌（由 59/60 显式触发，59 用 `beforeCards1/teamACards1`、60 用第 2 组，均立即覆盖→追加→相邻合牌）；`<4 && !isFinish` 且第 1 组字段出现时末尾自动分发第 1 组。**其他效果/actType、未知实体、`absorbHurtParam` 非空等一律 fail-closed 报错且整包不改状态**；引擎不生成任何伤害/AI/胜负数值。输出 `BattleState` JSON + `events[]` + `skipped[]` + `ignoredFields[]`。
4. **Win32 + WebView2 宿主**（`re1999_win.exe`）
   - 真实窗口（DPI-aware，约占主显示器工作区 94%，最小 1120×700 逻辑像素）；WebView2 固定 `https://app.re1999.local/web/index.html`；资源同源 `/resources/...`；CSP 仅允许 self/data/blob；外部导航/新窗口拦截。
   - 本地控制命名管道 `\\.\pipe\re1999local-control`：`state / ping / post / replay_file / replay_round / round_request / card_rules`；JS 通过 `app_state` 回报界面状态，CLI 通过 `control` 消息驱动界面。收到 `battle_preview_request` 时保存预览 JSON、`BattleRuntimeFromPreview(preview)` 与全局合牌表；`replay_file{replay}` 从该预览调用 `ReplayBattleFile(..., &finalRuntime)`（整局从头回放）；`replay_round{packet}` 对宿主持久 `BattleRuntime` 调用 `ApplyRoundPacket`（逐回合追加，不清空先前状态）。成功更新运行态并推送 `battle_state`（含宿主计算的 `cardRules`）给页面；失败只推送 `ok:false`/返回错误，运行态不变。页面提交 opers 时发 `battle_round_request`，宿主先按 `ValidateCardOpers` 校验（失败 `ROUND_REQUEST_CARD_RULE_VIOLATION` 不缓存；`round` 不符 `ROUND_REQUEST_ROUND_MISMATCH`），再规范化缓存为 `RoundRequest`（`round_request` 管道读取；新预览或权威回合包应用后清空）。`card_rules` 管道返回同一规则投影（CLI `ui card-rules`）。
   - 环境变量：`RE1999_DEBUG_PORT=<port>`（启用 WebView2 远程调试，截图用）、`RE1999_WEBVIEW_USER_DATA=<dir>`（覆盖用户数据目录）。
5. **Web 前端**（`app/web/`，原生 JS + 官方 Spine WebGL 4.2 运行时）
   - 关卡选择：章节/关卡文案、封面、数据 chips、关卡数据弹窗。
   - 编队配置：我方总槽位按关卡 `roleNum`（10805 为 4；前 `playerMax=3` 个为在场槽位，第 4 个为替补；当前仅 37 可用，可移入/移出/调位、空编队时禁止进入战斗）、可用角色列表、敌方 5 个配置槽位（前 3 标前沿/后 2 标后场，未验证波次规则）、右侧角色资料（原始 stats/技能描述/source-only 状态）。预览只把非 `reserve` 我方单位渲染为在场 actor。
   - 战备预览（战斗页，2026-12-29 按原版录像重排）：
     - 全屏战斗层（隐藏应用顶栏）；左上 `轮次:1/1 回合:1/maxRound`、`敌我情报`（打开证据弹窗）、`关卡机制 · 待解析`；右上 `数据/编队/关卡` 小图标。
     - 敌人在左（朝右）、我方在右（朝左）。朝向实测：现有两个 fight 骨架（37、河盗）原生都朝左；因此我方 37 在右保持原生不翻转（`skeleton.scaleX=1`），敌方河盗在左水平翻转朝右（`skeleton.scaleX=-1`）。`skill2`/`unique` 动画中途自带 `bone2.scaleX=-1` 转身属动画内容。头顶细血条 + 5 个菱形（`BattleState.exPoint` 权威值点亮 0..5）+ 小号 HP 数字；敌方橙条/我方白条。细节见 `docs/BATTLE_LAYOUT_REFERENCE.md` §4.1。
     - 顶部中央 3 个出牌槽（本关 `playerMax=3`，与旧版录像 3 格一致；空槽为牌背，选中后显示卡面并略上凸）。
     - 底部右侧 7 张手牌：37 的 `active_1` I/II/III、`active_2` I/II/III、`unique`（卡面为 CSS 风格化：品阶星、技能名首字、真实分组横幅 `神秘术 I/II`、`至终仪式`；无原版插画/克制标签）。
     - 交互（动作时机按原版修正，2026-12-29）：**选中手牌只入槽，不播角色动作**（原版选牌仅卡牌级 UI 效果 `FightCardPlayEffect`）；点击槽内卡 → 移回手牌；右下 `提交` 按钮（至少选 1 张才可用）→ 进入“已提交行动意图、等待权威战斗逻辑”状态（底部中央横幅 + 提示，手牌变灰按钮禁用），并在提交后按槽位顺序定时播放已选卡的 `presentationAnimation`（表现层演示，Spine 时长决定间隔；**不改变 HP、不产生伤害数字、不推进回合**）；修改选择自动清除提交态。角色动作在原版由提交后的 `fightStep` 驱动（`FightWorkPlayShow`）。
     - 左下装饰牌堆（四芒星 + 小牌背 + 圆环/三角），不填造模式资源数值；主视频右侧“薪血”纵向资源槽属模式特有，未实现。
     - **特效位（VFX）**：预留 `#battle-effect-layer` 与 `playSkillEffect` 钩子（`skills[].effectAssets=[{assetId,durationMs?,scale?}]` → 仅渲染 `catalog.assets` 中已有 image 资产）。当前角色交接资料**没有特效资源/时间轴**（raw `preFxId=0`、无 VFX 资产），故特效层**留空、不解析原包**；后续交接 VFX 资料后再接入。
     - **权威回放模式（2026-12-29 Round 4 接入，Round 5 可操作，Round 7 规则门控）**：`ui replay <file>` / `ui replay-round <packet>` → 宿主推送 `battle_state` → 页面以 `BattleState` 更新：头顶 HUD HP 条宽度/数字、护盾文本（`hp +N盾`）、`dead` 置灰划线；左上回合号=`state.round`；底部手牌改为 `BattleState.hand` 的权威卡（`auth-<index>`，`CardInfo.skillId` 映射角色技能名/品阶/分组）。**可点击入槽/撤回（不播动作）；界面按 `battle_state.cardRules` 的 `canPlay` 与 AP 门控禁用当前不可出的牌（AP 用尽时剩余牌 `disabled`，提示 `AP n · 已选费用 m`；撤回后恢复）；点击敌方 HUD 选目标（默认首个未死亡敌方，`.targeted` 高亮）；`提交` 按当前本地手牌下标生成操作意图 `battleOpers=[{operType:2,param1:currentHandIndex+1,toId}]`（每张 PlayCard 后从本地副本移除，两张牌为 `(1,1)`；仅线字段，不结算），横幅“等待权威回合包 / OPERS SUBMITTED · AWAITING ROUNDPACKET”，状态条“已提交 n 条 opers · 等待权威回包”；提交后选牌/取回被锁定，直到下一个 `battle_state` 到达（清空 `battleOpers`、按新手牌重建、默认目标重取）**；宿主缓存前用 `ValidateCardOpers` 再校验，失败 `host_error` 不缓存并撤销提交锁。状态条（未提交时）显示“权威回放 · 回合 n”或“战斗结束 · 结果”。`isFinish=true` 时显示结算浮层（结果：`1 胜利 / 0 失败 / -1 中止 / 2 回合耗尽·失败 / null 结果待权威给出`；`ROUND n / maxRound`；我方/敌方未死亡数与手牌数）。Round 54：若 `BattleState.endDungeon` 非 null，`#result-settlement` 显示 EndDungeonPush 投影的星级/首通/经验/记录/协助/分组奖励（每项 `materilType:materilId ×quantity`），`app_state` 新增 `battleHasEndDungeon/battleSettlementEpisodeId/battleSettlementStar/battleSettlementBonusCount`；无 endDungeon 保留通用初版提示。当前仍为合成夹具回放，按钮 `返回编队`、`关卡选择 →`。离开战斗（`enterStageScreen/enterFormationScreen`）或收到新 `battle_preview` 时清空权威状态/规则回到预览演示。`app_state` 新增 `battleStateLoaded/Round/Phase/IsFinish/FightResult/HandCount / battleCardRulesLoaded / battleActPoint / battlePlayableHandCount / battleOpers / battleTargetEntityId`，`battlePhase` 在有权威状态时取 `BattleState.phase`。
       - 回放动作由 `battle_state.events` 驱动：带 `fromId`+`actId` 的事件 → 查角色资料技能 `presentationAnimation` 按顺序调度（如 `30660111 → skill1`）；`damage/crit` 事件 → 目标按角色资料 `art.animations.hit` 播受击；未提供映射的（河盗技能 `presentationAnimation=null`、缺 `actId`）不播，不自行推断。`currentAnimation` 调试字段为粘性写入值（不自动复位）。
       - 提交 opers 时同时向宿主发送 `battle_round_request` → 宿主按客户端规则校验并缓存规范化 `RoundRequest`（`format:"re1999-battle-round-request"`, `stageId/party/round/opers/devicesOpers`），`ui round-request` 可读；新预览或成功应用权威回合包后缓存清空。
   - 证据弹窗：原版协议取证结论、关卡/角色接口表、已导入资产清单、后续接入点。
6. **CLI**（`re1999_cli.exe`）
   - 离线：`validate`、`catalog`、`preview --stage <id> [--party <id,id>] [--out FILE]`、`cards [--character character.37|enemy.180201] [--out FILE]`（输出每张可出技能卡的 `isBigSkill/bigSkillPoint/nextSkillId/playCostDefault/moveCostDefault/canMoveDefault/canPlayDefault/canCombineDefault`，默认无 Buff/附魔上下文）、`replay --replay FILE [--with-events] [--out FILE]`（按 Battle Round Interface v1 回放权威回合包；成功输出 BattleState，失败输出 errors 并退出 3）、`effects`（输出 `re1999-effect-support` 清单：298 个支持类型 / 181 个处理器 / 117 个当前按空处理器 no-op；含有状态 work 层 138/139/140/158/161/241/318/333/334/335/340/358/388 与纯表现 work-only 198/222/246/249/279/339/341/342/344/351/352/353/367/1000/1001，原版 277 个 playEffectN 仍全部覆盖；每行含 `kind`，顶层 `kindCounts` 为 playEffect=153/workState=13/workPresentation=15/noop=117；无需加载 app root）。
   - 在线界面控制（需先启动 `re1999_win.exe`）：`ui state / ping / stage / formation / start-battle / deploy / undeploy / move / card / uncard / move-card <cardId> <-1|1> / submit / replay <replayFile> / replay-round <roundPacketFile> / round-request / card-rules / anim / modal / post / raw`。`ui replay <file>` 通过宿主 `replay_file` 回放整个 `BattleReplay`；`ui replay-round <packet>` 通过 `replay_round` 在持久运行态上追加一个回合包；两者成功都等待页面 `lastAction=battle_state:<round>:<phase>`、`battleStateRound/Phase` 与宿主响应一致，失败退出 3（宿主回 `ok:false`）。权威模式下 `ui card auth-<index>` 选牌（受 AP/`canPlay` 规则门控）、`ui move-card auth-<index> <-1|1>` 重排（受 MoveCard/AP 规则门控）、`ui submit` 生成 `battleOpers`（`ui state` 可读）；`ui round-request` 读取宿主缓存的规范化 RoundRequest（无缓存退出 3）；`ui card-rules` 读取宿主计算的当前手牌规则（无活动预览退出 3）；目标默认首个未死亡敌方，点击敌方 HUD 可改选。

## 环境要求（已验证）

- Visual Studio 2022 Community 17.14.45（MSBuild 17.14.60），MSVC v143（14.44.35207），Windows SDK 10.0.26100.0
- WebView2 Runtime 159.0.4402.78；NuGet 包 `Microsoft.Web.WebView2 1.0.4402.50`
- Python（仅工具脚本用）：`python app/tools/resource_pack.py ...`、`app/tools/ui_screenshot.py`（依赖 `scripts/viewer_cdp.py` 与标准库；本机使用 `.venv\Scripts\python.exe`）
- 可选调试工具：`yt-dlp`、`ffmpeg/ffprobe`（仅排版取证时使用，非应用依赖）

## 构建、运行、测试

```bat
:: 构建（输出 app\build\bin\<Config>\x64\）
app\build.cmd Debug
app\build.cmd Release
app\build.cmd all

:: 引擎/内容测试
app\test.cmd Debug
app\test.cmd Release
:: 等价：app\build\bin\Debug\x64\re1999_tests.exe

:: 资源包工具回归（9 项，临时副本，不改已安装资源）
python app\tools\test_resource_pack.py -v

:: 自动化 UI 回归（Debug 宿主 + CLI + CDP；会先结束现有 re1999_win，结束后自动关闭）
python app\tools\ui_regression.py --port 9337 --shots-dir "%TEMP%\re1999-ui-regression"

:: 启动应用（优先 Debug，其次 Release；异步启动）
app\run.cmd

:: 命令行读取界面状态 / 操作界面
app\ui.cmd state
app\ui.cmd stage
app\ui.cmd formation
app\ui.cmd deploy character.37 0
app\ui.cmd undeploy 0
app\ui.cmd move 2 0
app\ui.cmd start-battle
app\ui.cmd card 30660111
app\ui.cmd card 30660121
app\ui.cmd card 30660131
app\ui.cmd submit
app\ui.cmd uncard 1
:: 仅权威回放模式下可用：悬停界面手牌 ◀/▶ 对应同一 MoveCard 操作
app\ui.cmd move-card auth-0 1
app\ui.cmd anim ally-1 skill1
app\ui.cmd modal battle
app\ui.cmd modal close

:: 离线
app\build\bin\Debug\x64\re1999_cli.exe validate
app\build\bin\Debug\x64\re1999_cli.exe catalog
app\build\bin\Debug\x64\re1999_cli.exe preview --stage stage.10805 --party character.37
app\build\bin\Debug\x64\re1999_cli.exe cards --character character.37
app\build\bin\Debug\x64\re1999_cli.exe cards --character enemy.180201
:: 合成协议夹具回放（数值仅示意协议，不是原版游戏结果）
app\build\bin\Debug\x64\re1999_cli.exe replay --replay app\examples\battle-replay.example.json --with-events
:: 界面回放（需先用 app\run.cmd 启动、app\ui.cmd start-battle 进入战斗页）
app\ui.cmd replay app\examples\battle-replay.example.json
# 回放后查看当前手牌规则 / RoundRequest 缓存
app\ui.cmd card-rules
app\ui.cmd round-request
```

`ui` 命令退出码：`0` 成功；`3` UI 未达到预期状态/超时或控制被 JS 判定失败；`4` 无法连接命名管道或宿主拒绝；`2` 参数错误。`ui state` 输出 UTF-8 JSON（`battleHand / battleSlots / battleSlotsMax / battleSubmitted / battlePhase / lastAction / spine.actors[]` 等）。

### 自动化 UI 回归

`python app\tools\ui_regression.py --port 9337 --shots-dir "%TEMP%\re1999-ui-regression"`

- 默认先 `taskkill` 所有 `re1999_win.exe`，再以 `RE1999_DEBUG_PORT` 与临时 `RE1999_WEBVIEW_USER_DATA` 启动 Debug 宿主；`--exe PATH` 可指定其他构建。
- 经命名管道 CLI + CDP 断言 **88 项**（含 Round 54 结算断言、Round 57 目标规则断言、Round 60 自动合牌断言、Round 70/71 回合偏移 HUD 有效上限断言与 Round 77 Guard HUD 断言）：启动（页面与管道就绪）/预览、选牌不播角色动作、提交后动作序列且 HP 不变、返回重进、合成 AP=1 包下的 `cardRules`/`ui card-rules`、第一张选中后第二张禁用（“行动点不足”）、禁用牌点击无效、撤回后恢复、清空规则、逐回合回放、HUD/事件驱动动作、`ui card-rules` AP=3、权威手牌入槽、点击敌方 HUD 选目标、旧的 `(1,2)` opers 被宿主拒绝且不缓存、合法 `(1,1)` opers、`round_request` 缓存、提交锁定、finished/结算浮层、结算按钮返回、坏顺序回包拒绝且状态不变、round1→round2 重试成功；**Round 8 新增**：合成三牌包、悬停 ◀/▶ 边界、UI 按钮重排记录 MoveCard、付费移动计入 AP 提示、重排后选牌、第三张牌因 AP3=费用3 被禁用、`MoveCard+PlayCard` opers 与宿主缓存、CLI `ui move-card`、仅 MoveCard 的 RoundRequest 缓存；**Round 9 新增**：`auth-0` 出牌后移动剩余 `auth-1`、再选 `auth-2`，撤回第 1 槽后 Move 由 1->2 重算为 2->3 并重放，重选 `auth-0` 后提交 `[Move(2->3),Play(2),Play(1)]` 与宿主缓存；**Round 10 新增**：CDP 真实 DragEvent `dragstart(auth-0)`/`dragover(auth-2)` 落点高亮、`drop` 后手牌 `["auth-1","auth-2","auth-0"]` 与 `MoveCard(1->3)`、仅移动提交和宿主缓存；**Round 14 新增**：`p1` 的 `exPointInfo ally-1 exPoint=3` 后，HUD `.pips i.lit` = 3；**Round 16 新增**：三牌 Blockade 包 `cardRules.hand[1]` 的 `canPlayAtEdge=true/requiresEdge=true/canPlay=false`、`auth-1` 初始禁用、`ui move-card auth-1 -1` 到首格后即时启用；**Round 17**：合成示例/变体第 1 回合加入显式 `59 DEALCARD1`，在 `fightVersion=4` 下发牌；**Round 18 新增**：正常牌+两张万能牌夹具 `battleStateHandCount=3`、`cardRules` 的 `moveCost=0/canCombineWithNext=false/universalTargets=[1]`、DOM 万能牌 `rule-blocked + drag-only` 且 title 含“万能牌”、CLI `ui card auth-1` fail-closed 拒绝；**Round 19 新增**：真实 DragEvent `dragover(auth-0)` 接受并高亮、`drop` 后 `battleHand=["auth-0","auth-2"]`、提交 `battleOpers=[{operType:3,param1:2,param2:1}]`、宿主缓存接受、新预览 CLI `ui move-universal auth-1 auth-0` 成功；**Round 20 新增**：第二次 U2 升级 `30660112→30660113`、升级后选牌入槽、提交 `[MoveUniversal(2->1),MoveUniversal(2->1),PlayCard(1)]`、宿主缓存接受；接口美术迁移后重跑保持 79 项、0 failed、**16 张截图**（`01-preview.png`、`01b-ap1-card-blocked.png`、`02-opers-ready.png`、`03-opers-submitted.png`、`04-finished.png`、`05-final.png`、`06a-move-buttons.png`、`06-move-opers.png`、`07-interleaved-opers.png`、`08a-drag-target.png`、`08-drag-opers.png`、`09-blockade-edge.png`、`10-universal-cards.png`、`11-universal-combine-target.png`、`12-universal-move-opers.png`、`13-universal-chain-opers.png`）。
- 结束时自动关闭其启动的宿主；`--keep-open` 可保留现场。脚本只使用标准库 + `scripts/viewer_cdp.py`。

### 截屏验证（WebView2 CDP）

```powershell
Get-Process re1999_win -ErrorAction SilentlyContinue | Stop-Process -Force
$env:RE1999_DEBUG_PORT='9337'
$env:RE1999_WEBVIEW_USER_DATA="$env:TEMP\re1999-webview-testX"
.\app\run.cmd
# 等 4~5 秒后：
python app\tools\ui_screenshot.py --port 9337 --out "$env:TEMP\shot.png"
```

脚本会打印 `window.__re1999Test.getState()` 并用 `Page.captureScreenshot` 保存 PNG（本机窗口 CSS 视口约 1362×778、DPR 1.75，截图 2384×1362）。CUA（computer-use）在本机访问 `re1999_win.exe` 时审批超时，未再重试；全部界面验证通过命名管道 CLI + CDP 完成。

## 目录结构

```text
app/
  Reverse1999Local.sln / Directory.Build.props / nuget.config
  build.cmd / test.cmd / run.cmd / ui.cmd
  README.md
  src/
    engine/        re1999_engine（C++20 静态库；include/re1999/engine.hpp、src/engine.cpp）
    cli/           re1999_cli（离线命令 + ui 控制客户端）
    tests/         re1999_tests（引擎/内容测试）
    win_host/      re1999_win（Win32 + WebView2 + 控制管道）
  web/
    index.html / css/style.css / js/app.js
    vendor/spine-webgl.js + LICENSE（官方 runtime 4.2）
  data/
    characters/character_37.json、enemy_180201.json
    stages/stage_10805.json
  resources/
    installed-packs.json      可选 Resource Pack 注册表；当前 packs 为空
    interfaces/
      characters/character_37/files/…      37 接口自带 Spine 美术
      characters/enemy_180201/files/…      河盗接口自带 Spine/头像
      stages/stage_10805/files/…           关卡接口自带封面/近似背景
    art/official.character.37/…            旧包暂存，运行时不注册
    art/official.enemy.180201/…            旧包暂存，运行时不注册
    custom/derived.stage.10805/…           旧包暂存，运行时不注册
  tools/
    resource_pack.py          Resource Pack v0.1 validate/install/list
    interface_art.py          接口 art.resources 离线校验（路径/大小/SHA-256/归属）
    build_initial_content.py  从既有导出整理 app/data/*.json（不解析原始资源）
    build_initial_packs.py    打包 work/resource-packs/<packId>
    ui_screenshot.py          WebView2 CDP 截图/状态辅助
  third_party/               nlohmann/json 3.12.0、WebView2 许可与说明
```

构建产物在 `app/build/`（已忽略）；分析/临时文件在 `work/`（不纳入交付）。

## 已知限制（必须如实对待）

1. **没有真实权威战斗结果来源；界面回放仅消费合成夹具**：引擎不生成伤害/治疗/暴击/克制公式、技能效果求解、抽牌/洗牌随机、敌方 AI、胜负判定；这些数值只能由权威 `RoundPacket` 提供，原版客户端本身也不含这些求解（它消费服务器的 `fightStep/actEffect/hurtInfo/isFinish`）。已实现 `re1999::battle` 的**客户端卡片前端规则**与**回合包确定性回放器**，并通过 `ui replay` / `ui replay-round` 接入界面（HUD/回合/权威手牌/结算浮层；结束包可带 `endDungeon` 显示 EndDungeonPush 投影，否则通用提示）；但尚无 `stage.10805` 的真实服务端回合包或抓包（`app/examples/battle-replay.example.json` 是**合成协议夹具**，UI 结算浮层也注明“不代表原版游戏实际结果”）。权威回放模式下可从 `BattleState.hand` 选牌/重排并提交生成 `opers[]`（`battleOpers`，经 `ui state` 暴露；并上报宿主缓存为 `RoundRequest`，`ui round-request` 可读），提交后锁定等待权威回包；**该 RoundRequest 仅停留在本地宿主缓存，未发送给任何真实权威服务/网络**。**Round 7 已接入客户端卡片规则投影**：`battle_state.cardRules`/`ui card-rules` 提供 `playCost/moveCost/canPlay/canPlayAtEdge/requiresEdge/canMove/canCombineWithNext` 与 `isCardOpEnd`，界面按 AP/动态 `canPlay` 禁用不可出的牌，提交前宿主用 `ValidateCardOpers` 校验当前手牌下标/费用/可出性；这仅是客户端前端门控，不生成伤害/AI/结果。**Round 8/9/10 已接入 MoveCard 相邻按钮/任意落点拖拽与时间顺序混排**：悬停 ◀/▶ 或 DragEvent 拖拽（一次 MoveCard）、付费移动计入 AP、动作日志重放支持 `Play→Move→Play`、撤回任意出牌槽后重算下标、支持仅 MoveCard 提交；弃牌/覆盖 `param2/param3/cardParam1`、普通牌合牌的附魔合并等尚未实现。预览模式仍是表现层演示，未接规则拦截；界面使用默认无 Buff 的 `CostContext`（`actPoint` 来自权威包，Buff 费用开关需后续接入）；**Round 16**：Blockade 可出性已由 `canPlayAtEdge/requiresEdge` 按当前手牌位置动态计算。**Round 17**：发牌时序按原版区分 `fightVersion`：`>=4` 仅步骤内 `59/60` 显式发牌，`<4 && !isFinish` 才自动分发第 1 组；两组顶层缓存字段已校验，`*2` 不再被视作仅展示字段。**Round 18**：引擎支持 `58 UNIVERSALCARD`/`96 CLEARUNIVERSALCARD` 与 `108 MAXHPCHANGE`；万能牌仅允许 ID 30000001/30000002，HUD 的 maxHp 直接消费 BattleState 的新值。**Round 19**：实现 `MoveUniversal(3)` 与万能升级（rank1/2 条件、目标牌存续并升级、后续普通合牌，费用 0）；界面万能牌为 `drag-only`（拖到规则允许目标，点击出牌仍拒），新增 `ui move-universal`。**Round 20**：`cardRules` 新增 `skillLevel/nextSkillId/universalEligible/upgrades[]`；前端从 `baseCards` 重放动作并在 MoveUniversal 后更新目标牌技能名/品阶/动画提示/规则，按当前规则动态判断下一张万能牌，支持同回合连续 U1→U2 升级并继续 `PlayCard`/`MoveCard`，不再锁定后续操作。升级后目标的 `canCombineWithNext` 仅作静态显示、不动态重算（不参与 UI 操作门控；宿主仍按最终 opers 独立校验）。**Round 22–25**：新增 56/130/131、196/197/235/236、267/268/282/274/276/320、170/270 回放效果；状态处理器现为 61 个、总计 185 个效果类型。实体 `guard` 已输出到 BattleState，但界面尚未显示 Guard 数值；235 直接加减 `currentHp` 不夹值（可低于 0 或高于 maxHp）。关卡专属结算、奖励、逐事件完整演出动画未实现；`battleLogic.status` 仍为 `not-supplied`（内容接口不含求解器）。
2. **动作/特效数据边界**：动作仅使用交接资料已有映射（`skills[].presentationAnimation`、`art.animations.hit`）；河盗技能未提供 `presentationAnimation`（null）故其攻击动作不播；**特效资源/时间轴未在角色交接资料中**（`preFxId=0`、无 VFX 资产）→ `#battle-effect-layer` 留空，不自行解析原包；预留 `skills[].effectAssets` 字段与 image 型特效渲染钩子，Spine/序列帧 VFX 播放器待资料与后续实现。
2. 编队/战斗中的静态数值仅来自原始配置行（37 取 120 级行 HP 4380/ATK 947 等；河盗取普通模板 HP 11654），未应用洞悉/共鸣/心相/塑造等加成，未做游戏内实测。
3. 出牌槽 3 格按旧版录像与 `playerMax=3` 设定；新版录像为 4 格（版本/队伍差异未定论）。手牌为 37 的 7 条技能记录展开（6 个品阶 + 1 至终仪式），不是真实抽牌结果。
4. 卡面为 CSS 风格化（无原版卡牌插画、无“克制”标签、英文类别横幅以真实分组名代替）；无选目标浮层、变卡弹窗、角色详情浮层、至终仪式演出、自动战斗/倍速。角色“原生朝向”尚未纳入接口字段：当前按已交付的 37/河盗实测（原生均朝左）处理为我方不翻、敌方翻转；若后续角色原生朝右需补元数据。
5. 无 BGM/环境音（关卡 raw ID 保留，资源缺失）；背景为派生近似预览图；无原版战斗场景 Spine/特效/镜头动画。
6. `docs/RESOURCE_IMPORT_INTERFACE.md` 等早期草案未逐条与实现同步，以 `docs/INTERFACE_CHANGES.md` 为准。资源包负例测试已补：`python app\tools\test_resource_pack.py -v`（9 项，使用 `work/resource-packs/` 的临时副本，不改注册表）；无 CI 接入。
7. **接口美术加载只验证结构、路径/引用、文件字节数与 SHA-256**，不验证 Spine/PNG 的语义正确性或视觉质量；新角色/新关卡仍需由内容/资源制作方提供自己的合规美术文件。当前无 VFX 资源，特效位继续留空。回放中 `hurtInfo.absorbHurtParam.reduceShieldBuffMap` 已按原版扣减普通护盾；`reduceTeamShareShieldBuffMap` 也会按原版修改 Buff `actInfo` 1125 的 `param` 首项并累计 `reduceTeamShareShield`，缺失注册表 Buff 对象/actInfo/整数参数时跳过。
8. 未自动创建 git 提交、远程仓库或定时任务；不发布客户端资源。

## 后续接入点

- 接入权威战斗事件流（服务器等价 `fightStep/actEffect/hurtInfo/aiUseCards/isFinish`）：引擎按事件更新状态，前端按录像流程驱动 角色行动结算 → 敌方回合（ENEMY TURN）→ 回合+1 → 结束结算界面；`opers` 即当前“已选卡牌+提交”的意图队列。
- 更多角色/关卡：按 `docs/INTERFACE_CHANGES.md` 的 character/stage v0.1 扩充 `app/data/`，并在 `art.resources` 中携带本接口自己的美术文件（`resources/interfaces/...`）、文件清单和 Spine/Image 资产描述；新角色不能复用原版或其他接口的美术。可用 `app/tools/interface_art.py` 离线校验后再启动引擎。
- 持续扩展自动化界面回归（`app/tools/ui_regression.py` 已固化 88 项主链路）与 C++ 测试对新增界面状态字段的覆盖；后续按需实现弃牌/覆盖载荷、升级后 `canCombineWithNext` 的动态重算、角色详情/目标候选/关卡机制解释；为后续角色补“原生朝向”元数据。

## r89 附加功能（本地测试入口与统计）

- 编队页“进入战斗”已接本地入口：r90/r91 起可进入 10805 与训练场；若 Rules 工厂为空仍返回 `LOCAL_RULES_UNAVAILABLE` 并停在编队。原有调试预览/回放路径保持可用。
- 仅当宿主环境变量 `RE1999_LOCAL_FIXTURE=<路径>` 显式设置时，本地入口播放 `r89-local-trace.json` 的合成夹具（13 帧 request/response 配对，非正式数值），界面明确标注“测试模式 · 合成夹具”。可通过 `app/tools/local_ui_regression.py` 驱动验证。
- 本地模式独立状态：手动选牌/撤回/重排发送完整 opers，`draft.remaining` 显示 AP，提交锁定同一预览序列；按 `local_result.state.phase` 自动逐步推进并演出事件；结束显示“战斗结束”和最终统计，不推断胜败/奖励。
- 战斗页“统计”打开独立 WebView2 窗口（`app/web/stats/`），按 `statistics.rows[].entityId` 整表替换；点击造成伤害展开分类（`mental`→精神，其他保留原值）；窗口只读，关闭不结束战斗。
- 资源适配：`app/web/js/local-assets.js` + `app/tools/local_asset_map.py` + `app/web/local-assets-map.json`；当前覆盖 37/河盗/10805，缺素材显示占位并一次性回调完成/取消；合成实体 A/E/S 为显式占位。
- 记录与验证：见 `docs/extensions/README.md`；Debug/Release 本地 UI 各 90/0。统计仅保留我方实体（敌方不建行，敌方对己方造成的伤害计入我方受到伤害）。
