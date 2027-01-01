# R135 Buff 层数与特殊计时

## 给角色机制 Agent

以 R134（47188eb）隔离副本为基线，合并 overlay，保留本地资源、角色、扩展和配置。不要覆盖正式 App。用 run.cmd --background --characters 3066,3079 验证，替换为实际参测编号。M5 仍由角色侧迁移，提交角色编号、定义 ID、变更文件、逐步预期和实测结果。交付只包含修改的机制文件，不带美术、解包数据或正式程序。

## 选择模式

同一持有者按 group 合并。不同来源若需要分开计时或保留各自快照，请用 independent。不同效果不要复用同一 refresh 组。旧 independent 布尔字段仅兼容，显式 stacking 优先。

|stacking|再次 addBuff|达到 cap|
|---|---|---|
|replace（默认）|覆盖旧实例，重新 apply，始终一层|始终一层|
|refresh|单实例加层，按本次 turns 刷新，保留首个来源、快照、参数和脚本状态|只刷新时间|
|independent|各层有独立 instance、来源、时间和状态|保留原层|

cap=0 表示不另设上限。turns=0 表示无限，不受时间调整影响。层数 layers、剩余时间 left、触发次数 count 分开。无限计数用 refresh、turns=0、count=0、空 modifiers。不要增加计数类型。旧 extend 配置会被拒绝，已有实例用 adjustDuration，首次用 addBuff。

## 可运行配置片段

以下 ID 仅供隔离测试。第一段保存到 resources/interfaces/buffs/buff_99133/definition.json。第二段是角色 mechanics.json 的 rules 数组，校验封顶后消耗和条件判断。

```json
{"format":"buff-v1","id":99133,"group":99133,"tags":["counter"],"turns":0,"stacking":"refresh","cap":100,"negative":false,"dispellable":false,"modifiers":{}}
```

```json
[
 {"on":"entry","op":"buffStacks","buffId":99133,"mode":"set","layers":99},
 {"on":"entry","op":"buffStacks","buffId":99133,"mode":"add","layers":8},
 {"on":"entry","op":"buffStacks","buffId":99133,"mode":"consume","layers":3},
 {"on":"entry","op":"resource","resource":"layersOK","amount":1,"cap":2,"when":{"buffs":{"buffId":99133,"countLayers":true,"min":97,"max":97}}},
 {"on":"entry","op":"buffStacks","buffId":99133,"mode":"clear"}
]
```

- 查询用 when.buffs，countLayers=true 求层数和，省略时按实例计数。Lua 读取 ctx.buff.layers 或遍历 ctx.buffs 按 target 和 id 求和。旧 when.status.layers 按层数判断。
- buffStacks 仅操作指定目标的已注册 buffId。add 增加，set 设为指定值，consume 最多消耗指定值，clear 全清。set 允许零，clear 省略 layers。其他数量为正整数。refresh 支持至 2147483647，其余模式单次 add/set 最多 128。独立层先消耗最早加入者。
- 修改已有层数不续时，正常再次施加并续时用 addBuff。增层缺失时走正常施加和免疫检查。消耗可用于不可驱散的自身计数，清零移除。驱散仍遵守 dispellable。consumeBuffs 的 limit 仍按记录。
- modifiers 按层数生效。共享实例每个事件只触发一次。effects 的 damage、heal、hpLoss、stableGenesis 可指定 perStack=true 让 rate 和 flat 乘层数。脚本自行计算时不要重复乘。
- 新建监听 apply。共享层变化监听 stackChanged，ctx.event 有 before、after、delta。buffStacks 减到零先发层变化再发 consume 和 remove。重新施加监听 refresh，满层不发层变化。触发次数改用 chargeChanged。避免回调无条件修改自身形成循环。

## 时间接口

```json
{"format":"buff-v1","id":99134,"group":99134,"negative":false,"tags":["example"],"stacking":"replace","turns":4,"modifiers":{},"clock":"event","timers":[{"event":"afterAction","skills":[42,43],"extra":false,"delta":-1},{"event":"afterAction","skills":[44],"delta":2}]}
```

- round 默认在回合开始扣一，可再配置 timers。event 只按 timers，必须提供规则。manual 只接受显式调整，不配置 timers。时钟不影响回合事件本身。无限期不会倒计时。
- timers 按数组顺序取首个匹配，每个实例每次通知最多调整一次，在该实例事件处理后执行。最多 32 条。支持 beforeAction、afterAction、beforeDamage、afterDamage、hpLoss、receivedHeal、roundStart、roundEnd。行动事件按持有者执行，skills 为技能 ID 列表，extra 可筛选额外行动，省略表示不限。按技能阶级填实际 ID，无需子弹标签。用 afterAction 计已执行行动，同一次行动内新获得的状态也可能匹配。
- 显式调整支持 instance、buffId、group、标签，作用于匹配的每个有限实例。delta 为非零整数，绝对值最多 100000。增加或减少后仍存在时通知 durationChanged，归零立即 expire 并 remove。自然倒计时不发 durationChanged。复杂条件用脚本发出以下操作，角色规则另加 on。

```json
{"op":"adjustDuration","target":"target","buffId":99134,"delta":-1}
```

## 迁移验收

查找 extend、用 count 储存层数、按记录数判断共享层数、旧 stackChanged 监听次数的写法。覆盖满层续时、独立先到期、消耗不足、不同来源、清零再加、普通与追击筛选以及无限跨回合。逐角色逻辑、技能 ID 和触发时点由 M5 回执确认。不要把测试 ID 装入正式目录。
