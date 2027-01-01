# R134 Buff 接口与 M5 角色侧交接

[R135 Buff 层数与特殊计时（当前规则）](R135_Buff层数与特殊计时.md)

## 给角色机制 Agent

在 R133 隔离副本上覆盖交接包 overlay 目录内的文件，合并目录，保留角色、资源、扩展和本地配置。测试用 run.cmd --background --characters 3104,3032,3047。正式目录 D:\Codex Programes\Reverse1999-App 由核心对话维护。此包不含候选角色，不要直接安装到正式目录。

主线交付 M1 至 M4。你负责 M5，即角色规则迁移、旧接口兼容验证、全量回归和按批次回执。先对 R133-W2 的并列选敌和毒咒做最小样例，再分批迁移。仅改隔离候选包，发现引擎缺口请给用户可复现用例。不要将游戏资产、解包数据或角色候选上传 GitHub。

## M1 查询与操作

每个状态提供 tags 数组。使用 1 至 48 个小写英文字母、数字、下划线或连字符组成一个标签，一组最多 32 项。保留数字 featureIds、分类 category、buffGroup 和技能的行动标签。正负和分类标签自动补充。标签表达集合关系，不自动赋予伤害、免疫或数值效果。

- tags 同时具备，anyTags 至少一个，excludeTags 排除任意命中，三者可以组合。按 target 确定持有者，mine 限本人来源，source 限来源实体 ID，group、buffId、instance、dispellable、minTurns、maxTurns 可进一步过滤。
- when.buffs 支持 unit 为 owner 或 target，min、max 为匹配数范围，min 默认 1。查询零个时同时填 min=0、max=0。countLayers=true 按层数或发数统计，否则按实例或来源批次计数。Lua 角色通过 ctx.buffs 查询全场快照，Buff 脚本中 ctx.buffs 只含持有者。
- settleBuffs 按先前快照各触发一次，factor 默认 1，consume 默认 false。removeBuffs 驱散，consumeBuffs 消耗，convertBuffs 按匹配实例转换为 into 指定的注册 ID。以上移除尊重 dispellable。limit 限制选中记录数，一条原生灼烧或光晕记录对应一批层数，子弹对应一弹种。精确扣发仍使用 ammo.spend。
- copyBuffs 从选中目标复制给施法者，注册状态重新建立实例和脚本状态，保留剩余时间与参数。共享盾复制为个人盾。adjustDuration 用 delta 调整有期限的实例，可按标签筛选。旧 grant、consume、cleanse 和特性查询仍可用。
- rankByBuffs 在施加前按筛选结果数量降序选 take 人。只有边界并列才调用战斗随机源，目标不重复，人数不足取全部。配 target=enemies、team 或 all。支持 addBuff、grant、poison、burn、halo、sturdy、settleBuffs、removeBuffs、consumeBuffs、convertBuffs。按规则独立拍快照，同一规则内不重新排序。sourceSkill 可显式标明施加来源技能。

~~~json
{"on":"roundStart","op":"poison","target":"enemies","sourceSkill":31040141,
 "rate":0.2,"turns":2,"layers":2,"rankByBuffs":{"tags":["poison"],"take":2}}
~~~

## M2 独立目录与注册

路径为 resources/interfaces/buffs/buff_数字ID/definition.json。一个 ID 一个定义，文件不超过 64 KiB。可选同目录 logic.lua。目录以 buff_ 开头的包会被扫描，错误身份、缺定义或不合法字段需修正后启动。--characters 只筛角色，不筛公共 Buff。定义启动加载，脚本首次使用时读取。先在隔离目录分配不冲突的 ID。不要复制测试样例到正式版。

~~~json
{
  "format":"buff-v1","id":990051,"group":990051,"name":"中毒示例",
  "tags":["poison","dot","genesis"],"featureIds":[803],
  "turns":2,"negative":true,"category":"ailment","dispellable":true,
  "stacking":"independent","modifiers":{},
  "effects":[{"trigger":"roundEnd","op":"damage","periodic":true,
              "snapshot":true,"rate":0.4,"settle":true}]
}
~~~

提交角色规则时按需加 skill、passive 或塑造限制。以下展示先添加再按标签结算，角色无需重写伤害算法。

~~~json
[
  {"on":"cast","op":"addBuff","target":"target","buffId":990051,"applications":2},
  {"on":"cast","op":"settleBuffs","target":"target","tags":["poison"],"factor":1.25}
]
~~~

addBuff 可覆盖 turns、rate、params、applications。rate 覆盖此实例各数值效果的倍率，多种倍率同时存在请用 params 和脚本分别指定。stacking 沿用 replace、refresh、independent，cap 为同组上限。普通回合时钟在回合开始扣时间，turns=0 代表无限，clock=manual 自行维护时间。中毒专用 lockPoison 仅针对旧中毒实例。自定义锁时可用 manual 和 adjustDuration。独立定义不自动继承原生中毒的锁时规则。

## M3 事件、效果和 Lua

effects 每项指定 trigger 和 op。脚本在 definition.json 中声明 script 为 logic.lua、signals 为事件名数组。以下事件名按大小写使用。

|事件|触发含义|
|---|---|
|apply、refresh、stackChanged、chargeChanged|施加、刷新、层数变化、原生触发计数变化|
|roundStart、roundEnd|在场持有者回合边界|
|beforeAction、afterAction|持有者行动前后|
|beforeDamage、afterDamage|持有者吸盾前及伤害记录产生后|
|hpLoss、receivedHeal|持有者生命流失和治疗记录|
|settle|外部主动结算|
|consume、dispel、expire、remove|消耗、驱散、到期和最终移除|
|death|持有者退场处理中的死亡通知|

beforeDamage 不能直接重写已计算的伤害值。伤害前后通知与生命流失独立。移除原因事件后再发 remove，不要在两处重复发奖。回合末自然结算用 roundEnd，主动结算用 settle。periodic=true 的效果默认可主动结算，settle=false 可关闭。若只想主动触发就只写 trigger=settle。snapshot=true 表示取施加时的攻击面板；其他取值用 basis 或 formula。periodic damage 使用本源与持续伤害乘区。因果链中避免在 afterDamage 无条件再次造成伤害。

脚本由现有 Lua 运行环境执行。ctx.signal、ctx.owner（持有者）、ctx.source（施加者）、ctx.buff、ctx.buffs、ctx.event、ctx.round、ctx.factor 可读。脚本返回 state 和 ops。state 按实例隔离，最大 16 KiB，移除后释放。单次最多 32 条脚本操作，先在副本校验。运行错误查 buffError。属性、伤害等数值操作的执行者默认为施加者，目标默认是持有者。脚本无需重复乘 ctx.factor。不要用角色的共享 state 模拟各个实例的次数。

~~~lua
if ctx.signal == "roundStart" then
    state.count = 0
elseif ctx.signal == "settle" then
    state.count = math.min(4, (state.count or 0) + 1)
end
return {state=state}
~~~

Buff 效果支持 damage、heal、hpLoss、stableGenesis、shield、addBuff、grant、cleanse、resource、sturdy、burn、halo、poison、removeBuffs、consumeBuffs、adjustDuration 和 beforeAction 的 temporary。组合时仍需满足各操作自身的参数要求。脚本不得直接修改引擎对象。

## M4 现有机制接入边界

统一入口是 Status::View。普通状态、护盾与中毒来自 timed。灼烧和光晕按原生来源批次投影，坚固按持有者，弹药按持有者和弹种。原生池保留唯一真实数值，标签操作写回对应原生池。不要在角色侧再建第二份库存或再挂同效果的自定义状态。原生特殊状态没有全部改写成 JSON，独立 Lua 回调属于通过 addBuff 建立的注册实例。

|状态|标签|继续沿用的算法|
|---|---|---|
|中毒|poison、dot、genesis|来源快照、独立到期、主动倍率|
|灼烧和光晕|burn 或 halo、dot、genesis|层数上限、按来源归属、回合衰减、余晖联动|
|坚固|sturdy、benefit|多来源共用计数，每次主击减一|
|护盾|shield|个人盾、共享池及吸收|
|子弹|ammo、ammo_弹种键|攻击快照、扣发与末发保护|

旧 settleDot 对 poison 的 rate 仍为结算倍率，对 burn 和 halo 仍为每层倍率。新 settleBuffs 的 factor 始终为相对倍率。含 poison 的注册实例可以被旧主动结算选中。角色若同时启用旧手工结算和新标签结算会重复扣血。术阵和队伍资源仍沿用原有接口。

## M5 验收清单

1. 用 R133-W2 为候选对照，整理每个角色的旧规则、替换规则、触发时点、来源技能和重复风险，优先迁移可复用的公共定义。
2. 对并列选敌重跑单、双、三目标和六档塑造，删除旧的缺员预期。毒咒用独立 ID、poison 标签和实例计数；次数上限、每回合重置、额外结算和自然结算分别核验。原版证据不足的行为单列。
3. 验证同名不同来源、锁时、刷新、免疫、净化、死亡、替补、主动结算保留时长、共享盾、各类弹药与余晖满层重复施加。检查事件顺序与原始数值，不能只看提示消失。
4. 全量角色、技能、塑造及回归矩阵由角色侧运行。返回候选增量、哈希、覆盖表、原始事件与失败复现。说明是否改动测试血量、目标数、行动顺序或脚本。未经用户统筹不发布正式包。

## 主线验证记录

- scripts/test_package_logic.py 使用隔离目录加载两个临时定义。同一类型两个实例的 Lua 状态各自独立，旧 settleDot 请求结算自定义 poison 的基础 8 × 1.5，随后回合末自动结算基础 8。该用例未安装到正式包。
- work/R120-Mechanisms/R131/r134-probe 以 R133-W2 的 48 条输入改用 rankByBuffs，仅替换测试加载的回合开始分支。共核对 168 次选敌，检查人数、每人两个实例、来源技能及三目标边界优先级，结果见 selection.csv。正式角色脚本没有变动。角色侧仍需改掉旧并列逻辑和旧缺员断言。
- 应用级检查覆盖主线引擎、通用注册表和测试场景，不代表全体角色已经完成 M5。
