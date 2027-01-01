# r103 数值 BUFF 表与预览修复

[R135 Buff 层数与特殊计时（当前规则）](R135_Buff层数与特殊计时.md)

## 证据与界限

客户端版本 4.2.0 / 190。本地 outputs/buff-mechanics-420/README.md 和 buff_classification.csv 来自 skill_buff_config、buff_act_config 与对应 schema。database/characters/4.2.0-190 及安装的角色包中，技能 effect 的 behaviorN 通过 1#编号 引用独立 BUFF。features 中 100#属性#千分值 对应属性变化。静态配置能验证引用关系，不能证明服务器的完整叠加与触发顺序。

scripts/export_numeric_buffs_420.py 读取本地 CSV、反编译字面量及同版本 skill_bufftype_config 常量，运行 `.venv\Scripts\python.exe scripts/export_numeric_buffs_420.py` 生成 app/data/modifiers/buffs.json。当前 2842 条候选定义，含 1616 条限时和 1226 条永久。仅收全部特征为已支持属性且增减方向一致的记录。尚未涵盖条件属性、触发器、光环、次数型、控制和驱散。定义数量不等于已接入技能数量。客户端表和生成结果留在本地。

## 扩展一个数值效果

在 app/data/modifiers/buffs.custom.json 写入独立对象，启动时在生成表之后合并，相同 ID 由自定义表覆盖。新 ID 使用不与既有技能组冲突的正整数。示例为 2 回合攻击 +10%、暴击率 +5%。

```json
{
  "90000001": {
    "group": 90000001,
    "turns": 2,
    "negative": false,
    "stacking": "replace",
    "cap": 0,
    "modifiers": {"attack": 0.10, "crit": 0.05}
  }
}
```

角色包使用现有完整角色格式，在技能的 effect 内保留原有技能和目标字段，加入以下字段即可调用该效果。例子作用于己方全体。

```json
{
  "numericBuffs": true,
  "condition1": "208",
  "behavior1": "1#90000001",
  "behaviorTarget1": "101"
}
```

- 直接辅助技能目标 101 为己方全体、202 为敌方全体、103 为自身、0 为己方选定单体。攻击类的 999 或 0 使用本次实际命中的目标，在本次伤害后施加。仅处理 208 和 210 的已核对简化路径，不通用解释客户端条件。保持技能自身 targetLimit、logicTarget 与用途一致。
- 按用户确认的规则，导出时将同名状态映射到同一 group，显式可与同名共存的例外分组。自定义表应复用对应的 group。replace 覆盖同名旧效果，refresh 加层并按新持续时间刷新同组，independent 每层独立计时，累加时间用 adjustDuration。cap 为零表示不限层，达到上限时 refresh 仍刷新，独立层暂保留原层。默认 round 的有限期状态回合开始减 1。Buffs::Adjust 按 instance 额外增减，归零立即移除。永久效果用 turns=0 且 count=0，局内用 left=0 且 count=0，界面显示 ∞。次数型不按永久处理。不同组在同一属性内相加。positive、negative 和 buffGroup 用于 6 的状态种类计数。状态保留施加者，按现有回合开始队列到期。
- 原有十四行诗、柏林以东保留无生成表时的基础兼容定义。首批校验的技能组另含尼克·波顿、婴儿蓝、斯奈德、泥鯭的士、贝蒂、兔毛手袋、牙仙。仅已识别的技能分支，未覆盖整套被动及塑造替换。未识别的单条定义或调用跳过。新机制涉及动态行为时参考 R102_MECHANICS.md。

## 叠层及特殊计时

导出策略按 4.2.0 / 190 的类型表和已核对编号维护，运行时不解析说明。当前表含覆盖 2094 条、统一刷新 707 条、独立计时 32 条、叠加持续时间 9 条。未注明的同名效果按覆盖处理。不同步推定特殊条件下的上限、转移或驱散。

梁月 31100131 的 behavior4 为 1#31100111#6，三塑起 12 层。驱厉每层受创减免 +0.8%，2 回合独立计时，上限 30 层。31100111 至 31100113 的 20005#31100111#1 使全队已有驱厉延长一回合。除厄 31100121 至 31100123 使用 899 与数值特征的组合，分阶累加时间并在成功追击后扣减。R135 统一用 adjustDuration 增减时间，暂未自动施加除厄或实现其追击。没有证据证明除厄免除自然倒计时。

## 原版计时证据

以下文件位于 extracted/420-lua-src，省略模块路径前缀。

- FightBuffInfoData.lua 第 12 行从回包读取 duration。FightBuffTipsView.lua 第 336 行在 duration 和 count 都为 0 时使用 forever。FightHelper.lua 第 2840 行按 uid 应用 BUFFUPDATE。永久与有限归零分别处理，避免混淆。
- FightSkillBuffMgr.lua 第 62 至 95 行和 FightEnum.lua 的 BuffIncludeTypes 表将 10、12、14、15 判为叠层类型。解析 configs/skill_bufftype_config.lua 的 6417 条记录后，驱厉是 10#30，除厄三个阶级均为 2，takeStage 为 -1。FightBuffComp.lua 中 takeStage 的可见用途是控制浮字，不能据此推断服务端扣时。
- 同名覆盖、加层刷新、独立计时的应用顺序及回合开始扣时依据用户确认，尚无原版实战验收。结构化字段可识别叠层，不能单独证明全部特殊计时规则。

## 修改位置和目的

- app/src/engine/include/re1999/mechanics/buffs.hpp 实现定义校验、绑定、施加、覆盖、独立层和属性收集。app/src/engine/src/engine.cpp 按顺序加载表并为角色包绑定，传递友方选中标志。
- app/src/engine/include/re1999/support.hpp、app/src/engine/src/stage10805.cpp 移除旧的合并效果与重复乘区，接入选中、全体和命中后调用。app/src/engine/include/re1999/mechanics/eureka.hpp 按状态组统计增益。
- app/web/js/app.js 按名称和剩余时间合并层数显示，并修复调试预览 buildBattleCards 将全部技能平铺成手牌的问题。该路径无激情账本，仅展示普通咒语并标注预览。正式 local_start 的发牌与释放门槛保持原样。回放继续使用实收手牌。
- app/src/tests/main.cpp 覆盖扩展校验、独立层、选中目标、牙仙明昧、群体与自身效果、跨阶覆盖、到期、实际伤害对照及 37 在 0、4、5 激情时的仪式发牌。app/tools/ui_regression.py 增加调试预览排除仪式断言。STATUS.md 与 docs/ENGINEERING_LOG.md 记录验收。

## 验收记录

Release、Debug 引擎测试通过。独立 Release103 校验后同步到主项目 Release，再次通过引擎测试与真实窗口预览和正式开局检查。独立 debug-snapshot-skill101 保留原样。开发中 WebView2 混编脚本初次假设必有律与戒导致 5 项失败，改为按实际手牌选牌后通过 98 项。最终永久状态表示调整后复跑引擎与预览、正式开局专项，未重新执行全部窗口用例。
