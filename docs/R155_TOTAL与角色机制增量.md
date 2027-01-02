# R155 单牌总伤害与角色机制增量

请角色 agent 在独立副本为所负责的角色明确各技能的 showTotal，覆盖各阶、变体、仪式、独立追加行动和特殊技能。按原技能含义判断，不能仅凭技能名、描述或攻击倍率。正式运行目录 D:/Codex Programes/Reverse1999-App，主线目录 D:/Codex Programes/Reverse1999-Research。自动化加 --background。不要覆盖主线文件。

## 角色接入

推荐合并进已有 mechanics.json，保留现有 rules、script 等所有其他字段。键为实际数字技能 ID 的字符串，值只用 JSON 布尔值。以下为示意编号。

```json
{"format":"battle-rules-v1","rules":[],"showTotal":{"99100111":true,"99100112":true,"99100121":false}}
```

也可在 definition.json 的 skills 数组中直接为单条技能添加 "showTotal":true。优先级为 mechanics.json 映射、技能字段、旧包按非持续伤害事件自动判断。显式 true 允许只有脚本扣血的技能及实际攻击结果为零的牌显示，false 完全关闭这次行动的 TOTAL。纯增益、纯治疗、只施加状态建议 false。取消、无合法目标而跳过的行动无 TOTAL。不能由角色包重复发送飘字。

## 主线事件

每个行动在 BeforeAction 前拍下对方在场实体生命，跨段保留，完成后在击杀与补位前按同一实体计算 max(0,原生命−现生命)。同牌多段合并，后续追击独立。按目标分别显示，护盾吸收和溢出不计，同牌回血抵扣。cardTotal 的 amount 是各目标净损失合计，targets 含 recipient、before、after、amount。逻辑保留小数，显示向下取整。无伤害事件且无生命变化而显式开启时按所选目标显示 0。此展示不重算统计。参考露西演示，已用正式窗口 37 验证。专项用例覆盖两个 73 生命目标各显示 73、合计 146，减伤归零、关闭、无攻击自动跳过和强制显示零。

## 文件变更

- app/src/engine/include/re1999/battle_session.hpp 与 src/battle_session.cpp 保存行动初始生命并输出结算事件。src/engine.cpp 读取布尔开关，src/stage10805.cpp 应用技能配置，接入来源生命、毒暴击、负面通知及受治疗分档。
- app/src/engine/include/re1999/mechanics/buffs.hpp 与 recipes.hpp 校验策略、保存刷新来源、处理监听和概率。app/web/js/app.js 与 css/style.css 按目标展示 TOTAL。
- scripts/r155-probe.cpp 为内存测试，使用正式内容副本。VS 2022 x64，/std:c++20 /EHsc /MT /DNDEBUG /utf-8 /Iapp/src/engine/include /Iapp/third_party，链接 R155 Release re1999_engine.lib，在主线目录运行。主线已安装，差异仅供查阅。

## R153-01

lethalGuard 增加 restoreBasis。默认 targetMaxHp。{"restore":0.3,"restoreBasis":"sourceMaxHp"} 按该实例 source 在触发时的最大生命读取，来源退场但实体保留时照常读取。实际回复限制在持有者上限，超出记溢出。验证目标上限 5000，来源退场后上限 8000、8001、20000，恢复 2400、2400.3、5000。

## R153-02

示例为两个独立角色规则。第一个由在场提供者启用，毒每次结算读取原施毒者当前双暴和受击者抗暴，攻击基数沿用毒快照，多名提供者不重复掷骰。第二个在同队行动成功添加或刷新 weakening、ailment、control 负面时，由在场监听者对实际目标追加中毒。每条 poison 规则独立使用引擎随机数，chancePermille 为 0 至 1000，不新增行动。例中毒归监听者，若技能要求归其他人需另行核实。未成功的施加无此通知。
```json
[
 {"on":"entry","op":"enablePoisonCrit"},
 {"on":"allyDebuffApplied","op":"poison","target":"target","turns":1,"rate":0.2,"chancePermille":500}
]
```
Lua 可订阅 allyDebuffApplied，ctx.actor 为实际施加者，ctx.target 为持有者。ctx.application 包含 source、target、category、actionActor、actionSkill、sourceSkill、buffId、refresh、derived。事件日志 debuffApplied 可查看直接派生标志。此次监听同步产生的新增和刷新标为 derived，不再次派发该监听。验证千分之千命中时只生成一层且可暴击。未逐角色验收概率和实际配置。

## R154-01

Buff 本体与 modifiers 同级声明 "receivedHealSteps":{"every":0.1,"bonus":0.05,"limit":8}。每次常规治疗前按当前最大生命和小数生命重算完整档数。limit 可省略。每档加成和 modifiers.healingReceived 加算，保留 healingReceivedPerMissing 线性接口。固定 lethalGuard 不走治疗乘区。上限 1000 时 901、900、801、800、200、50 的起始档数和各自连续两次治疗已验证。
