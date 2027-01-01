# R136 目标选择、Buff、术阵与即兴咒语

## 角色机制 Agent 必做

在 R135（ad9dd9e）的隔离副本合并 overlay。不要直接改正式 App，不提交游戏资源或解包数据。使用 run.cmd --background --characters 3066,3053，按需改编号。交付按角色增量，附修改文件、修改目的、测试记录、未解决清单和填好的 R136-技能目标核对表.csv。

**逐角色、逐技能、逐效果段确认原版目标**。表中已列出当前安装的 145 名角色、1,451 条技能记录。包内 targetLimit 和 logicTarget 仅供追索，不能直接作为验收结论。被动、仪式、各阶小牌、塑造替换、额外牌、变身、分支、追击、反击、召唤物、派生伤害和延迟结算均需覆盖。缺项新增行。同一技能有多个目标集合时拆行，例如攻击敌方同时增强自身。没有选取目标的被动也需写明触发对象或无目标。

1. 对每段填写施法者视角的目标阵营、能否选自身、排除条件、单体/指定人数/全体/随机/弹射、目标数和段数、谁指定首目标、后续如何抽取、是否重复、目标失效时是否重选。区分随机打 N 次与对同一目标连续 N 段。
2. 优先记录原版同版本技能与效果表 ID、字段和实际调用链，或带时间点的可复现原版实测。公开资料注明链接与版本。冲突或证据缺失填待核实，不根据角色名、技能名、伤害类型、测试包默认值推断。
3. 写入 mechanics.json 及各效果 target，并记录验证结果。回执分别汇总已验证、待核实、缺主线能力。交接表不等于已完成适配。UI 不解析技能文案。
4. 验收至少覆盖首目标消失、敌方数量不足、没有合法目标、友方连续两牌选不同人、取消选择、弹射仅剩一个合法敌人、不可驱散和重复护盾。实际检查执行事件目标和状态持有者，不能只看选人高亮。

## 角色侧目标接口

在 battle-rules-v1 顶层添加 targeting，以技能 ID 字符串为键。下面是结构示例，ID 只示意。保留原有 rules，不能整份覆盖。

```json
{"format":"battle-rules-v1","targeting":{"90001":{"mode":"single"},"90002":{"mode":"group","count":3},"90003":{"mode":"all"},"90004":{"mode":"bounce","count":4},"90005":{"mode":"ally"},"90006":{"mode":"allyAll"},"90007":{"mode":"self"}},"rules":[{"on":"cast","skill":90005,"op":"addBuff","buffId":99133,"target":"target"}]}
```

|mode|选人及结算|
|---|---|
|single|敌方单体。每张牌记录自己的首目标，后来点击敌人只影响之后选择的牌。|
|group|敌方指定人数。count 含首目标，其他目标无放回抽取，不足时只打可用者。|
|all|敌方全体。直接攻击遍历合法列表。批量效果另写 target=enemies。|
|bounce|弹射。页面不传 toId，引擎清空指定值。count 次直接攻击独立有放回抽取，允许命中同一目标。逐击效果使用 hit 的实际目标。|
|ally|弹窗选单个队友，包含允许选取的自己。目标效果明确写 target=target，默认 self 不会自动变成队友。|
|allyAll|不弹窗，施法者作行动锚点，效果明确写 target=team。|
|self|不弹窗，施法者作目标，效果写 target=self。|

group 和 bounce 的 count 为 1–64 的整数，控制引擎直伤目标循环。一次 cast 不会自动把所有自定义效果复制 count 次。脚本单独发出的弹射行动须逐次留空目标，单次抽取用 count=1，避免重复放大。技能附带自伤、治疗或团队 Buff 时分别配置。友方模式不能携带对敌直伤倍率。特殊规则如按属性排名、仅其他队友、跨段重新筛选须单独核实，现有接口表达不了的写入回执，不硬套 group。

同一张牌开始时校验原目标，失效时在合法集合中重选。无合法目标则以 NO_LEGAL_TARGET 跳过，不执行施法和追击。整张行动结束后才做击杀结算。下一张重新检查，不因单张无目标抛出整轮错误。保留专有机制明确指定的优先标记。初始和补位均无通用 +2 激情，角色自身明确提供的初值、被动继续有效。

## Buff 和护盾

沿用 R135 三种层数模式。不可叠加且重施不续期用 stacking=replace、refreshDuration=false，保留原实例。默认 true。护盾值与时间分开，shield 的 stack 取 sum/max/replace，refreshDuration 单独控制。普通及共享护盾均接受 dispellable，默认 true。免驱散不免受击消耗或自然到期。清层和机制消耗与驱散分开处理。

```json
{"on":"cast","op":"shield","id":99001,"group":99001,"target":"team","turns":2,"basis":"attack","rate":1.5,"ceiling":6.5,"stack":"sum","refreshDuration":false,"dispellable":false}
```

上例只示范字段，勿据此确定角色的驱散属性。库珀花环和玛尔纱需分别核实盾值、上限、重施时间、可驱散性。普通 Buff 定义可给 name、description、iconId。默认根据 Buff ID 查本地表。未记录施加者时明确显示未记录，不虚构来源。图标找不到时以正负符号代替。相同来源、时间、效果的记录仅在显示时合并。

## 扩展和美术 Agent

- 关卡 definition.json 可加 requiredModules，例如 ["field","ext_demo"]。通过我方一号位优先请求，依赖和互斥仍生效，缺失或冲突导致无法满足时启动对局报错。保留 field、eureka、purification 及已注册 ext_ 扩展。薪血、余晖、洞知、启示仍须角色入场提供，关卡不得伪造被动。
- 每个启用的扩展可在 extensions/<模块键>/hud.json 声明展示信息。原生入口 blood、glow、eye、inspiration 也可放同名目录。icon 采用同目录 PNG 文件名。valueKey 读取 mechanics 的顶层数字。只在可选牌且无请求时接受操作。页面发出 battle:module-request，detail 包含 module、action、matchId、revision。此为点击请求接口，未绑定具体资源消耗、技能或美术。页面不能直接修改战斗状态。
- 术阵读取 mechanics.circle 或 objects 中 kind=field 的对象。当前是通用角标与战场边缘提示，悬停显示来源。扩展字段 key 用作没有名称时的显示文本。尚未实测对齐原版电场美术。
- **即兴咒语**必须由入场被动 provider 的 mode=inspiration 成功激活。仅有灵光不触发。激活者之后退场不撤销。提交携带启示的牌后 actionArea.improvised.points 展示预计累计，实际按已执行牌结算。取消行动不贡献点数。该条目仅展示，保留原 AfterAllies 单次结算，切勿再插入一张伤害行动。监听 battle:improvised 获取 actor、skill、points、hits，在此接正式美术。
- 本地安装图标用 python scripts/install_buff_icons.py work/R136-Buff-Icons-Handoff-v1.zip app。正式目录只由主线维护。GitHub 不含图标和数据表。

```json
{"label":"洞知","icon":"eye.png","description":"查看洞知","valueKey":"eye","action":"inspect"}
```

## 依据与边界

本地原版材料来自 R136-Buff-Icons-Handoff-v1 的 FightBuffItem 和 FightBuffTipsView 取图记录及 catalog/buff_rows.jsonl。R119_ALL_CHARACTER_MECHANISM_AUDIT.md 的 APROX-09 已标明全局入场加成缺少证据。本轮按用户校正删除。公开资料 [无韵律跳步](https://wiki.biligame.com/reverse1999/无韵律跳步) 说明特定心相有入场效果，[库珀花环](https://wiki.biligame.com/reverse1999/库珀花环) 记载护盾值叠加和启示被动，[即兴咒语词条说明](https://res1999.huijiwiki.com/wiki/UTTU聚光专栏·亡灵欢歌/恒常的配方) 说明追加位置。公开描述不足以证明盾的重施时钟或原版界面精确样式，两项按用户规则与通用展示实现，角色逐项证据另交。
