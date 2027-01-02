# R158 · R156-06 修订回执

本说明取代 R157 交接包的 R156-06。非仪式闪避由角色 agent 在角色候选包中制作。主线不识别 evade_non_ritual 标签，也不会按角色、状态名或技能 ID 自动闪避。通用 expire_after_action 仅负责计时。

## 角色侧接入

在持有者规则注册 {"on":"beforeReceiveHit","op":"invoke","method":"incoming"}。该回调在每个已选定目标进入攻击命中前运行，弹射每次单独调用。ctx.owner 和 ctx.target 为受击者，ctx.actor 为攻击者。读取 ctx.skill、ctx.sourceType、ctx.ultimate、ctx.extra、ctx.origin、ctx.attackPhase、ctx.hitFamily 及 ctx.timed。

- sourceType 的 ritual 表示按仪式执行，shared 表示共享攻击，basic 表示基础攻击单位，skill 表示其他技能。追加行动用独立的 extra 标记，不能仅凭 extra 判断仪式。hitFamily 为主段的现实 1 或精神 2。
- 由角色脚本决定是否放行。正常放行返回空表。需要取消本次命中才返回 {ops={{op="skipHit"}}}。仅限 beforeReceiveHit 且仅作用于当前受击者。主线发出 hitSkipped，跳过这一次命中和命中附效，不重新选敌，不回滚此前的出牌、付费或弹药动作。没有监听或仅添加旧标签不会取消命中。
- 已结算伤害通过 receivedDamage 等回调读取 ctx.damage.kind 和 ctx.damage.category。无攻击来源标识的独立伤害沿用 kind，例如 periodic、reflection。此处只读，不回滚伤害。主动扣血沿用 activeLoss。
- 请角色 agent 自行确定状态筛选、适用来源、持续时间和塑造差异。验收要求覆盖无状态、普通攻击、仪式、追加、群攻混合目标、持有者行动后解除和重新施加。不得为单个角色改主线。

## 文件与目的

app/src/engine/src/stage10805.cpp 移除固定闪避逻辑，在攻击命中前派发目标回调。app/src/engine/include/re1999/mechanics/recipes.hpp 暴露来源字段并限制取消操作的阶段。scripts/r157-probe.cpp 验证角色选择取消、仪式放行、旧标签无效和持有者计时。docs/R157_DYNAMIC.md 更正旧说明。
