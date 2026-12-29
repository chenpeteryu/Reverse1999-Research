# r95 战斗机制交接

适用本地 10805 适配器。规则来自用户裁定和 MuMu 4.2.0-190 的配置，尚未逐角色进行原版对局对照。未知行为不按技能文案生成代码。

## 修改文件与接入点

- app/src/engine/include/re1999/support.hpp 按技能组与星级注册 SupportFor。attack、maxHp、defense、mdefense 分别乘施法者攻击、最大生命、现实和精神防御。missing 乘目标已损生命并禁止暴击，noCrit 可显式禁止。防御系数已预留，暂无已核对的具体技能。
- app/src/engine/src/engine.cpp 保留被动与术阵配置并标示部分支持。新技能先校对角色配置 behavior 和技能 ID，再补目标、倍率及例外，禁止把未知技能默认作为攻击。
- app/src/engine/src/stage10805.cpp 负责入场、回合分配、治疗、护盾、状态、术阵及队伍资源。治疗暴击按完整倍率，群体共用判定。检查 30300121、30240121、30820121、30870121、30090121 可分别参考群疗、损血、生命、指定和持续治疗。已接重伤、坚固、部分增减伤及燃烧和光晕。术阵全场单槽，新阵替换旧阵。10002、10004、10006 部分数值已接，属性判定仍有近似，子弹及毒等联动待补。
- app/src/engine/include/re1999/battle_rules.hpp、app/src/engine/src/battle_replay.cpp、battle_session.cpp 传递卡牌启示点，友方行动完成后再触发即兴。local_match.cpp 暴露 mechanics，app/web/js/app.js 和 app/web/css/style.css 负责友方选取、暴击、状态及资源显示。
- app/src/tests/main.cpp 覆盖治疗暴击、溢出、损血禁暴、重伤和薪血。运行 app/test.cmd Release 和 Debug。美术与生成的本地资源映射均不发布。

## 资源边界

1. 薪血启用时，Blood 只接实际扣血。受击 30%，主动烧血 100%，护盾吸收与溢出不计。队伍共用余数，累计 3000 换 1 点。2100 主动损失加实际受击 3000 正好 1 点。bloodEarned 代表累计产出，不能直接作为可消费余额。需核实在场总生命对应的上限与变更规则，再实现封顶、消费及返还。新伤害来源须显式确定类别。
2. 余辉按施加层数计算，重复施加也计入，回合开始减半。按用户裁定处理重复施加。角色返还需独立注册。薪血、余辉、洞知眼同时激活时记录 EXCLUSIVE_TEAM_RESOURCES 并停用冲突模式。
3. 洞知点队伍共享，已接部分入场被动及 15 点上限。后续按效果 ID 增加供点，补手动开启、弱点洞穿和技能解锁。
4. 启示按已接入的灵光消耗 1 比 1 记录，回合开始随机分给普通牌，单牌最多 5。即兴咒语按出牌点数追加攻击，统计暂归最后出启示牌者。需补其他灵光来源及归属对照。

## 核验线索

本地 work/r95/skill_eff_desc_config.lua 第 4336、11043、14655、20095、29235 行附近及 magic_circle_config.lua，另查 database/characters/4.2.0-190 下角色技能。FightDataBloodPool.lua 接收服务端上限，未找到计算式。仅保留路径，禁止提交原始数据。

[薪血说明](https://res1999.huijiwiki.com/wiki/诺谛卡) · [队伍机制](https://www.gacha.gg/reverse-1999/mechanics) · [余辉测试](https://yuanaruru.com/reverse1999-wiki/arcanists/beryl/) · [技能效果](https://res1999.huijiwiki.com/wiki/Data%3ASkill_eff_desc.json)


复查 extracted/420-lua-src 下 FightBloodPoolData 从 proto 读取 value 和 max。FightWorkCreateBloodPool333 和 FightWorkBloodPoolMaxChange334 将 effectNum1 加到上限，FightWorkBloodPoolValueChange335 将其加到当前值。FightBloodPoolView 预览限制在 0 到 max 之间。skill_eff_desc_config.lua 第 16295 至 16299 行上限说明为空，fight_const_config 未见对应系数。主动烧血全额按用户裁定，配置明确限制的是受击部分。以上为客户端反编译证据，不能代替服务端公式。


## r96 队伍资源触发条件修订

以此节为准。依据本地 4.2.0-190 的 database/characters 中 skills 的 passive 组及 effect 行。运行时按被动 ID 注册，不解析描述。app/src/engine/src/stage10805.cpp 的 RefreshSources 在回合开始、分牌前、行动边界与即兴前检查己方在场被动。普通掉血、施加状态、消耗灵光均不自动开启资源。相同累计效果只启用一次，角色各自的入场奖励单独处理。

- 薪血 31200142、31250141、31260141、31610140、31670140。补登诺谛卡，仅涉及累计开关。
- 余辉 31270141、31340140、31390140、31580141。燃烧和光晕状态独立结算。
- 洞知眼 31550140、31590140。冲突时不发入场洞知点。
- 启示 31080141、31130141、31170141、31410141。鹭鸶剪使单牌上限变为 8，其余默认 5。灵光与启示独立。新增消耗点时必须检查累计被动。

### r98 队伍机制持续时间

按用户裁定，开局已激活的薪血、余辉、洞知眼和启示持续到本场战斗结束。即使所有提供者死亡或退场，仍可累计、分配、消耗及正常衰减。不得因来源消失清空卡上或待分配启示，也不得取消即兴。已有互斥模式优先保留，冲突仍记录提示。

app/src/engine/src/stage10805.cpp 的 RefreshSources 保留本场已激活的 mode 和 inspire。沿用后备上场才触发的处理，后续首次激活也按本局持续。角色自身入场奖励不重复发放，鹭鸶剪的单牌上限提升暂按个人在场效果处理。当前未细分洞悉解锁或临时封印。app/src/tests/main.cpp 用合成被动组合验证阵亡、退场、跨回合与无来源对照，未做原版实战对照。
