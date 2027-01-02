# R163 独立选牌与提交队尾 · R162-01 主线回执

R162-01 采用可选独立按钮。请角色负责人撤掉该入口原先的立即攻击，R161 的 immediate 和 forceAdvantage 仍可供其他规则使用。本次不安装角色候选。

## 第三类脚本示例

角色声明两条 invoke，分别在 beforeSelect 调用 offer 和 choiceConfirmed 调用 enter。以下 energy、tail、ap、allowed 为角色脚本提供的实际余额、当前塑造使用的技能编号、独立行动点与可用条件。合并到已有脚本，不直接覆盖。按钮标签、门槛、扣费、塑造、技能效果均由角色维护。

```lua
if ctx.method=="offer" then
  return {ops={{op="choice",key="sense",layout="turnButton",
    label="使役通感",energyLabel=tostring(energy).."%",enabled=allowed and energy>=100,
    total=1,options={{id="enter",limit=1}}}}}
end
if ctx.method=="enter" and ctx.choice.id==ctx.owner.."/sense" then
  if not allowed or energy<100 then return {} end
  state.energy=energy-100
  return {state=state,ops={{op="extraSelection",label="超凡五感",
    ap=ap,inheritHand=true,tailSkill=tail}}}
end
```

示例假定余额以百分数存在 state.energy。若角色采用其他单位或资源池，请按实际口径实现，只扣一次。不要同时配置 choice.cost 和脚本扣款。按钮每次登记只能确认一次，下一轮过期。enabled 必须是布尔值，能量展示是登记时的文本，确认时应重新校验。未返回启动请求、无牌、技能不属于角色、脚本失败及重复请求都不会提交本次扣款。未点击可正常行动。

## 选牌与计时

- 入口只在无草稿的正常选牌阶段开放，先撤销已选操作才能点按钮。额外阶段不开放调律、嵌套额外阶段或其他按钮。当前策略不保留未提交草稿。
- ap 取 1 至 16。inheritHand 默认 true，复制当前手牌。false 使用空手牌起步。cards 可传调用者的技能编号数组，追加独立手牌。actors 为允许的实体 ID 数组，skills 为允许的技能 ID 数组，不填或空数组表示不筛选。先追加再筛选。独立手牌不会覆盖原手牌。
- mechanics.extraSelection.independent 为 true，actor 为入口持有者。脚本可读 ctx.extraSelection。主线发 turnStarted 和 turnResumed 记录，不推进正常轮数、不重复触发回合开始或结束、不自动扣持续时间、不重排敌方。需要独立计时的角色响应自己的确认及行动事件。未接入自定义全局回合计时。
- 正常提交规则仍然有效，至少打出一张牌。tailSkill 为可选的本人技能编号，来源固定为启动者实体。提交成功才在 actionArea.pending 末尾加入一次，origin 为 turnTail，extra 为 true，执行 payload.extraAction 为 true。无需另发 react。目标按技能规则处理，普通追击紧跟触发行动。不能依靠该入口绕过仪式支付或控制。
- 完成后恢复原 AP、原手牌、原调律状态、原敌方计划与延后的反应队列，移除已退场角色的原手牌。伤害、资源变化和实际退场保留。牌池、草稿、计时策略为当前模拟器约定，原版尚待核实。

## 修改及验证

- app/src/engine/include/re1999/mechanics/recipes.hpp 登记按钮及独立请求，保留旧 afterAction 额外选牌。
- app/src/engine/src/stage10805.cpp 校验选择、来源和牌池，失败交给会话事务回滚。
- app/src/engine/include/re1999/battle_session.hpp 和 app/src/engine/src/battle_session.cpp 保存上下文、提交追加、恢复正常选牌。
- app/web/js/app.js 与 app/web/css/style.css 展示独立按钮、能量与阶段名，复用现有行动区。
- app/tools/r163_regression.cpp 使用独立会话及临时测试规则。与 R161 独立测试编译方式相同。验证无效请求回滚、重复点击、空及重复预览、提交失败重试、A/X/B/C 顺序、队尾前模拟替补与敌方清空、普通阶段恢复。
- Release 全量引擎及内容测试通过。后台 WebView 使用隔离的测试角色与第三类 Lua 脚本，确认独立按钮、提交后三张牌可见及返回原选牌。截图只验证交互，未验证原角色美术和数值。请角色方接入实际技能分档并复测。
