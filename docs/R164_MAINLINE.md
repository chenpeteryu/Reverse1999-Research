# R164 主线增量

## R163-01 完整额外回合

角色方在 choiceConfirmed 返回 `{"op":"extraSelection","fullTurn":true,"label":"额外回合","tailSkill":12345}`，替换技能编号，不填 ap、cards。保留 turnButton 入口，门槛、支付、角色特有逻辑由角色包负责。省略 fullTurn 仍按旧独立选牌协议执行。

battle_session.hpp 与 battle_session.cpp 负责挂起普通选择阶段、复用开局与结尾流程、隔离回合计数和恢复原 AP、敌方计划。recipes.hpp 接受新参数。stage10805.cpp 复用普通发牌、合成、仪式准入、行动点与开始和结束效果，冻结双方状态自然扣时，主动消耗、驱散和生命变化保留。额外回合不进入敌方行动，不递归开放按钮。按普通行动队列结算追击和提交队尾。普通轮数不变，使用 ctx.extraSelection.serial 区分独立回合。

衔接约定为保留结算后的手牌，过滤离场者和不再满足条件的仪式，空手时给在场角色各补普通牌。原始手牌快照不覆盖已支付结果。请角色方复跑六档塑造，特别检查支付后选牌与追击。

## R163-02 按行动汇总暴击

stage10805.cpp 在持有者的 Buff 程序 afterAction 提供布尔 ctx.event.anyCritical。主攻击或技能分段任一目标暴击即为 true。每次行动独立，追击另算。反伤、附带状态伤害和治疗不参与。原逐目标 critical 保留。需要按一次咒语扣层时请移除旧逐目标扣层，在 afterAction 判定该值及技能条件后扣一次。角色包负责实际扣层。

## 验证

Release 引擎和内容测试通过。app/tools/r164_regression.cpp 验证完整发牌、双方一回合状态冻结与正常计时、队尾、预览、敌方计划、仪式消费和回合钩子。app/tools/r164crit_regression.cpp 验证双目标无暴击、仅次目标暴击、全部暴击的 Buff 脚本通知。沿用 r163_regression.cpp 检查旧选牌、追击和补位。测试需提供含 3066、3003 和 stage.test4 的内容根目录。仅模拟器通用测试，未验收角色候选全塑造或原游戏。
