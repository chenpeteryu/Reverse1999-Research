# P0 / P1 主线与扩展分工

判定原则：改变所有战斗的时序、合法性、事务或状态保存方式，交主线。能用已有事件和操作描述的具体触发条件、数值、目标与素材，交扩展。新算法先补可复用操作，再由包选择，主线不按角色编号分派。

| 范围 | 主线负责 | 扩展负责 |
| --- | --- | --- |
| 美术 | 资源扫描、校验、挂点、镜头投影、图层与事件播放 | 角色模型、皮肤、帧包、时轴、相机采样、命中映射 |
| P0 状态 | 实例、叠层、时限、次数、免疫、驱散、失效事件 | 类型、组、层数、持续时间、能否驱散、条件与效果 |
| P0 被动 | 入场、回合、行动、命中、死亡事件，排序与重入保护 | 谁提供、什么时候触发、作用对象、次数与资源消耗 |
| P1 资源 | 归属、上限、加扣、溢出、退场保留、护盾同时受击与最高值显示 | 启用条件、换算、储存上限、回填时机、同组叠加上限 |
| P1 技能 | 可变技能池、行动区、合法目标、选牌撤销、行动点、复制和延迟发牌 | 小牌与仪式列表、替换关系、隐藏牌和附魔内容、复制保留规则 |
| P1 反应 | 队列、重选、控制中断、链长上限、结算边界 | 触发事件、插入哪张技能、次数、来源 |
| P1 账本 | 逐段来源、护盾、扣血、过量、整牌击杀与结束检查 | 暴击奖励、击杀触发、统计窗口等订阅方 |

## 接入等级

1. 启动读取。角色、关卡和敌人 definition.json，美术 runtime.fragment.json，自定义状态表 buffs.custom.json。可声明规则的边界以实际读取器为准。
2. 需重新编译。mechanics 下 C++ 模块与 registry.hpp 是编译期扩展。已有灵光、薪血、余辉等仍含编号映射，不能宣称复制任意机制文件即可运行。
3. 主线缺口。未支持的事件或操作、三维场景渲染、飞行挂点与镜头能力需先补底层接口。未取得的附魔定义交资料侧，不能从技能文案猜测执行。
4. 暂不开发灵感耐受度及其击穿流程。音频继续忽略。

验收要求：同一套规则换角色、技能编号仍能执行；卸下规则后效果消失；无对应被动不启动；复制预览不污染实战；多段攻击结算完再判断击杀；资源包和原始解包数据只留本地。

## 本轮新增的读取接口

本地扩展角色的 definition.json 旁可放 mechanics.json。由 LoadAddons 随角色装载，重启生效。文件是数据，不运行脚本。下例只说明通用语法，编号需对应本包已登记被动和技能。

```json
{
  "format": "battle-rules-v1",
  "rules": [
    {"on":"entry","passive":91,"op":"bank","cap":2},
    {"on":"roundEnd","passive":91,"op":"restore","limit":5},
    {"on":"roundStart","passive":91,"op":"refill","resource":"supply","amount":1},
    {"on":"teamAttacked","passive":91,"op":"react","spend":"supply","requireSpend":true,"cast":701},
    {"on":"cast","skill":701,"op":"shield","target":"team","id":710,"group":711,"rate":1.5,"ceiling":6.5,"turns":3,"reduction":0.3}
  ]
}
```

- on 按事件匹配，passive 按编队角色已加载的被动表过滤，skill 限定技能。同行动按数组顺序运行。entry 在首次入场扣时前，roundStart 在扣时后。beforeAction 在重选目标后，cast 用于主动结算，hit 针对每个命中目标，critical 按本次攻击是否出现暴击，teamAttacked 按对方一次攻击，spent 记录资源消耗，kill 在行动结束，roundEnd 在持续伤害前。
- provider 开启队伍模式；bank、gain、restore 管理激情；refill 和 spend 管理具名次数；perRound 以角色和 resource 共用计数；grant 套用 buff；cleanse 按 categories 随机移除 kinds 种，有 buff 时可作为未清除时的替代效果；shield 以攻击倍率生成同组叠加护盾；burn、halo 调用已有层数逻辑。不能任意组合不适用的字段，未知事件和操作会拒绝绑定。
- create 按 card 登记技能编号，copy 按 index 从零开始复制此时手牌，保留卡片数据，temporary 可覆盖临时标记。当前在下一次补牌时于仪式后、普通补牌前发放，生成牌可超上限。react 的 cast 指向已注册技能，反应动作不占玩家行动点。以上是本地扩展接口，不能据此推断具体角色的复制、附魔和额外行动规则。
- local-v1 技能按列表顺序从 skillBase 连续分配。三阶 rates 为普通技能，一阶 rates 为仪式，可显式标记 ultimate。首回合每人仍发两张，普通池与仪式池分开。正式包 alternate 只登记不混发。不同仪式按自身费用判定，特殊切换规则须由角色包另行定义。
- 当前 actionArea 是执行中的行动列表快照，actionDamage 保留当前行动各段，非全局历史。战斗内仍有旧角色逻辑待迁移。本轮不承诺全表 buff_act 解释器或所有扩展组合均已支持。

## 本地落地与边界

四份角色包已分别配置队伍余辉提供条件及燃烧或光晕层数。3127 包另声明入场盾、暴击、激情储存、回填、受击反应与次数免疫。引擎不包含这四名角色的编号。数据文件仅在本地，独立安装见 work/R114-Local-Rules.zip，解压至项目根，需已安装对应角色和新版引擎。原美术包另行安装。

当前未统一的部分包括原有其他角色专用分支、附魔表、具体角色的复制保留配置、不同费用或独立资源的形态切换、特殊交互与完整条件表。此轮不对未确证机制做默认还原。运行验收覆盖五人场一轮，未逐个验证全部皮肤、镜头与附加行动时序。

## 条件触发、行动区复制和仪式费用

- local-v1 的 moxieLimit 默认 5，仪式技能组的 bigSkillPoint 默认为上限，可填 1 至上限的整数。正式包使用正数费用，原始 0 暂沿用上限，未推定为免费。不同仪式可在同次补牌时进入手牌，仍受手牌上限约束。出牌阶段按角色累计预留费用，执行时重新检查并扣费，因控制取消不扣费。不预支本回合尚未执行的普通行动奖励。
- entry、roundStart 产生的 react 由战斗队列在开始效果和发牌后、敌人预告及玩家选牌前处理。沿用控制、目标校验和行动链上限。完成后不执行正常我方阶段结束钩子。反应技能需登记，默认由引擎选取合法目标。
- when 是所有条件同时成立的筛选器。可用 ultimate、extra、round、minMoxie、feature、slot、previousSkill、nextSkill。slot 和 index 从 0 起算，slot 指当前执行队列中的位置，含已插入的反应行动，不含移动填充格。
- copy 使用 index 指定剩余手牌，或用 offset 相对于当前行动选取锁定牌快照。-1、0、1 分别为前一行动、当前行动、下一行动。越界或没有原牌的动作会跳过。keepEnchants、keepEnergy、keepExtras 默认 true，可逐项关闭。临时标记通过 temporary 指定。快照保留原持有者，不信任客户端提交的额外行动标记。

以下示例在普通行动之前复制上一张锁定牌，下回合发放，保留附魔和其他标记，清除灵光。使用者自行配置被动编号及施加条件。

```json
{"on":"beforeAction","op":"copy","offset":-1,"when":{"extra":false,"ultimate":false},"keepEnergy":false,"temporary":true}
```

## 选择复制目标、预备牌和附魔

R114 的 P-01 已有新证据。本机 work/card-markers/source/configs__card_enchant_config.lua 包含 10001 至 10017 的表项，10010 为分维。视觉映射见本地 R116_CARD_ART_MARKERS_HANDOFF.md。费用、不合牌和不加激情依据本机 FightCardDataHelper.lua 的 NotCostPointEnchantsList、NotCombineEnchantsList 和 NotAddExPointEnchantsList。表项存在不能证明每种附魔的战斗效果。

下例中的技能编号由角色包指定。选牌时打开普通咒语列表，取消不入队。引擎验证当前手牌位置、拥有者、技能和普通牌资格，保存快照。按行动结算时的规则生成副本，下一次补牌时发放。copies 为 1 至 64，每局待发队列上限 128。enchant 改写副本附魔，未指定时遵循 keepEnchants。

```json
[
  {"on":"cast","op":"copy","skill":701,"select":"ordinary","copies":3,"temporary":true,"enchant":10010},
  {"on":"cast","op":"nextAP","skill":701,"amount":1}
]
```

当前 3139 包用这两个操作接入仪式。nextAP 在下回合发牌时计入在场角色行动点，遵循已锁定行动不重排的本地约定。原版预备牌上的灵光、额外标记保留和多重附魔替换顺序尚未逐项实测。界面用文字提示分维，未替代专用视觉资源。

## 每段伤害与整牌击杀

- afterDamage 对来源、receivedDamage 对受击者触发。when 可筛选 damageKind（primary、additional、periodic、reflection）、damageType（reality、mental、genesis）、critical、hpLost、absorbed。后两项判断是否实际扣血及是否吸收，允许完全被盾抵消的命中。critical 作为事件名仍是整次攻击暴击触发。
- actionDamage 逐段给出 skill、source、recipient、kind、index、segment 和 rawAmount、rawAbsorbed、rawLoss、rawExcess。击杀事件取最终扣血段的来源和技能，damageIndex 对应本次结算的账本。回合起止和即兴行动另建账本。
- 反弹按效果持有者攻击计算本源伤害，归属受击者。当前只实现表中 303#0 的持有者攻击倍率语义。下例为一次性反弹，不反复触发反弹，未把其他属性倍率或施加者面板折算成同一效果。

```json
{"id":901,"group":901,"turns":2,"count":1,"category":"counter","trigger":"attacked","rebound":1.0,"negative":false,"modifiers":{}}
```

## 技能分支

正式角色通过 alternate 的 origin 中 core_group 和实际 rank 归入同组同阶普通牌。不要按技能编号末位推算分支。也可在 mechanics.json 的 rules 同级添加 variants。以下为本地扩展示例，两个备选技能需与原牌属于同一个包，阶级、仪式类型和费用一致。

```json
{"format":"battle-rules-v1","rules":[],"variants":{"9800010":[9800011,9800012]}}
```

- 原牌进入手牌，分支不进入随机池。玩家点原牌再选分支，按所选分支判定目标。分支有选牌要求时继续选择普通手牌。取消弹窗不会提交行动。
- 本地 opers 的 variant 只能是原牌登记的编号，未选或越界会拒绝。执行时使用分支编号，复制原牌快照时保留基础编号。分支不自动实现隐藏的附加效果。
- 灰调蓝三个阶级均已识别两个选择。原包只提供数据的状态、吟诵和后续行为仍须单独实现。
- 回归命令为 .venv/Scripts/python.exe scripts/test_branch_copy_ui.py，需安装五人场及测试所用角色。脚本仅在角色目录不存在时创建临时测试包，退出时只删除与本次写入完全一致的两个文件和空目录。

## 组合条件与回合次数

在 rules 的单条规则中配置 when。并列字段全部满足才触发，all 和 any 接受非空条件数组，not 接受一个条件对象。最多嵌套 12 层。未知条件、错误类型和非法状态字段在绑定时拒绝。

```json
{"on":"cast","op":"nextAP","amount":1,"perRound":1,"when":{"status":{"unit":"target","group":987,"category":"control","mine":true,"min":2},"charges":{"resource":"token","min":1},"not":{"extra":true}}}
```

- 示例中的编号和资源均为测试值。status 默认查询 owner，target 读取本次行动目标。按 group 或 category 筛选，mine 为真时仅计入被动持有者施加的实例。min 默认 1，统计匹配的状态实例数，单个实例的剩余次数不算层数。charges 仅读取持有者资源，消耗另配 spend。
- perRound 必须为正整数。默认按持有实体和规则序号分别计次。声明 resource 的规则沿用同资源共享额度，可用 counter 明确指定共享组，或设为空字符串强制独立。条件未满足不占次数。新回合第一次匹配时重置。

## 建局与入场事件

battle-rules-v1 的 on 支持 initialize、entry 和 roundStart。三者沿用同一套 passive、when、op 和目标规则。

| 时机 | 触发范围 | 用途 |
| --- | --- | --- |
| initialize | 首次有效回合前，首发在场实体各一次 | 只在建局时启用的规则 |
| entry | 每个实体首次上场，含替补实际补位 | 入场护盾、被动、储能等 |
| roundStart | 每回合开始，持续效果扣时后 | 每轮重置或获得资源 |

初始化先建立所有属性和上限，再执行 initialize，随后是 entry、全局我方入场激情和队伍入场机制。请勿把同一效果在两个事件中重复登记。补位时仅执行新单位的入场逻辑。以战斗实体 team 选择阵营，禁止通过角色编号、横坐标、朝向或 HUD 样式推断阵营。特效 side.caster 与 side.opposite 均以施法者为参照。详见 [战斗流程图](../CURRENT_BATTLE_FLOW.md)。
