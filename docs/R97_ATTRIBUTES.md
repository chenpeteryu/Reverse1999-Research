# r97 本地战斗属性与乘区

## 适用范围

本地 StageRules 战斗。回放仍使用已有事件，不重算历史战斗。打开战斗右上角「乘区」或战斗结束后的「结算明细」可查看本局最近 120 条带 calculation 的正式结算，最新在前。结果为护盾吸收、过量截断前的理论值。界面保留四位小数，悬停查看原数值，战场跳字向下取整。

## 接入

app/src/engine/include/re1999/stage10805.hpp 定义 Attributes 和 Hit。app/src/engine/src/stage10805.cpp 从角色 stats.modifiers 读取常驻修正，按实体合并 world.mechanics.timed 中仍有效的 modifiers。动态效果要有 id、source、target、left，按原状态生命周期更新，不能根据文案猜测。数值为小数，0.2 表示提升 20%。同名项加算，independent 逐项乘算。示例为测试参数。

```json
{"id":9999,"source":"ally-1","target":"ally-2","left":2,"modifiers":{"attack":0.1,"attackFlat":50,"spellPower":0.2}}
```

| 环节 | 修正键和用途 |
|---|---|
| 面板 | attack、defense、mdefense 按基础值乘百分比后加同名 Flat 后缀的固定值 |
| 有效防御 | 目标 realityDown 或 mentalDown 与施法者 penetration 分开乘剩余比例 |
| 创伤 | damage、mental 或 reality、目标 taken 加算，扣除目标 reduction，并合并已有基础增减伤和已实现状态 |
| 威力 | power 加 spellPower 或 ritualPower，追击及即兴可叠加 extraPower |
| 克制 | 有优势时按 1.3 加 restraint 和目标 restraintTaken。中性为 1 |
| 暴击 | crit 减 critResist，暴伤加 critDamage 减 critDefense，按角色指定 overflowToCritDamage 转换溢出。healCrit 仅用于治疗 |
| 最终 | finalDamage 减 finalReduction，双方 independent 分别相乘。仅常规伤害 |
| 本源 | genesis 减 genesisReduction，跳过常规防御、创伤、威力、克制与常规最终区。37 附带本源共享暴击，持续本源不暴击 |
| 持续 | periodic 减 periodicReduction，接入燃烧、光晕和已实现的伤口结算 |
| 治疗 | healing、目标 healingReceived、finalHealing 分别乘算，受疗区含重伤等减益。按已损生命治疗不可暴击 |
| 护盾 | shield 与 shieldReceived 分别乘算。独立护盾同时扣减，以最高值吸收 |

接口覆盖已接入的战斗路径。新角色仍需注册技能触发、目标、叠层与数值。即兴使用在场队员的平均动态面板，暂按无灵感优势处理。额外行动威力与术法威力同区、治疗与护盾的施加和接收分区、独立最终区属于当前模拟约定，未取得服务端结算实现。未新增最大生命变动、未登记的角色被动或新反伤触发器。已有指定技能例外继续保留。

## 客户端依据与显示

- MuMu 4.2.0-190，original/20261229-091723/luabytes/luabytes 中 fight_effect_config、反编译 FightConfig.onConfigLoaded、FightHelper.isRestrain。常规四系优势为 1→4、2→1、3→2、4→3，5 与 6 互克。客户端按目标列 1 至 6 建表。特殊关卡和多灵感组合不作泛化。
- FightFloatMgr、FightFloatItem 指向 ui/sceneui/fight/fightfloat.prefab。读取默认预制体 txtNum 字体引用，再统计 font/bmfont 默认图集不透明像素。damage 节点引用 normal，crit_damage 引用 crit_normal，damage_origin 反而引用 damage，crit_damage_origin 引用 crit_damage。克制使用 restrain 和 crit_restrain。
- app/web/index.html 添加两个入口，app/web/js/app.js 读取事件 critical、advantage、category 和 calculation，app/web/css/style.css 实现普通白灰、克制白红、暴击克制粉红、蓝色本源及绿色治疗，并用字号、符号区分暴击。使用本地系统字体和近似描边，未复制游戏字体、皮肤、动画或贴图。
- [玩家伤害公式研究](https://www.taptap.cn/moment/472076228841439859) 支持六个基础乘区和 37 本源暴击特例。[技能效果资料](https://res1999.huijiwiki.com/wiki/Data%3ASkill_eff_desc.json) 用于区分术法、仪式及额外行动。上述资料不能证明所有新角色例外。
- app/src/tests/main.cpp 覆盖属性聚合、四种暴击克制组合、附带本源、分区治疗，安装对应角色包时另测护盾和持续伤害。测试命令为 app/test.cmd Release 与 app/test.cmd Debug。WebView2 另验证战斗结束后有多条明细及本源记录。实机逐帧对照仍待进行。
