# 律的调校 · 最初的刻度

## 证据与边界

- 本地 4.1 配置 extracted/config-tables-410/json_cloth.json、json_cloth_level.json 首行和 json_skill.json 的 30010201、30010202。4.2 的 extracted/420-character-lua-src/modules__configs__excel2json__lua_cloth_level.lua 说明字段顺序。未找到 4.2 同行完整数值表。
- 4.2 的 extracted/420-lua-src/modules__logic__fight__view__FightViewClothSkill.lua 第 339–383 行对出牌、付费移动、有效融合做预览，第 475–534 行区分预览与可用值，第 574–599 行检查已选操作、冷却和余额，第 758 行单独发请求。
- 一阶万能牌沿用 app/src/engine/src/battle_rules.cpp 的 CanCombineWithUniversalCard 和 CombineUniversalIntoCard。秘术转换保留阶次的效果交叉参考[最初的刻度](https://res1999.huijiwiki.com/wiki/最初的刻度)。没有原服随机抽取代码，未与原服逐局比对。

## 基础版规则

司辰激情只在 World.mechanics.tuning 内保存，初始 15，上限 99。当前实现第 1 回合也恢复 5。每次出牌加 4，每次消耗行动点的移动加 3，每次符合条件的自然合牌加 2。界面加号后的部分是预计收入，撤销时清除，提交时入账。角色 exPoint 仍由原有实体规则管理。修改司辰余额不会增减任何角色激情，普通移动和自然合牌仍可分别触发两套规则。

|调校|费用|当前处理|
|---|---|---|
|万能牌|40、50、60，之后按 60|点技能选一阶普通牌，取消不扣费，成功升阶后本回合冷却。万能合成本身不奖励激情，后续自然合并正常处理|
|秘术转换|每次 25|从在场我方普通技能池按原阶次独立随机抽取，允许抽回原牌，之后自然合并。保留仪式、特殊牌、临时牌、含能量、附魔或额外信息的牌|

以上首轮恢复时点、费用数组用尽后的处理、冷却跨回合解释及特殊牌过滤为本地实现约定，待原服验证。万能牌生成和使用合并成一次操作，未实现独立持有、跨回合存放或拖动。界面名单按一阶筛选，最终资格由引擎校验，选到受限牌会拒绝且不扣费。

## 开发接口

1. 在 app/src/engine/include/re1999/mechanics/tuning.hpp 定义方案工厂、费用序列和冷却。app/src/engine/src/stage10805.cpp 的 InitializeBattle 选择默认方案，Begin 执行恢复。规则入口为 Rules::Tune，新增效果需显式处理并更新 app/web/js/app.js 的 renderTuning。当前只内置一套，未开放外部 JSON 扫描。
2. 选牌预览返回 draft.tuningPower。UI 在选牌阶段且行动区为空时才可提交调校。引擎不持久化未提交草稿，禁止把调校与其他操作混在同一次提交。
3. 使用现有 local_submit 信封携带 matchId、revision 和 opers。万能牌示例 `[{"tuning":{"id":30010201,"index":0}}]`，index 是当前手牌零基下标。秘术转换示例 `[{"tuning":{"id":30010202}}]`。成功后 revision 增一，仍在 select，返回新手牌、余额、冷却和 tuning 事件。失败丢弃整个副本。两种操作均不消耗行动点。
4. 研发仓库执行 `python scripts/test_branch_copy_ui.py --published --tuning` 与 `python scripts/test_branch_copy_ui.py --published --reroll`。测试需要测试场、WebView2 和独立窗口。脚本短暂安装测试包并在退出时清理。运行测试期间不要发布。

[返回接口说明](接口说明.md)
