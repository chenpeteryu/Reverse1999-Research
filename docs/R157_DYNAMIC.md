# R157 角色机制增量接口

正式版 D:/Codex Programes/Reverse1999-App。仅在角色候选目录开发，按各单回执调整脚本，提交候选、复现输入和事件日志。不要覆写主程序或修改共享薪血栏。

## 动态数值

角色和扩展的 Lua 调用可读 ctx.units。每次调用拿到一份快照，u.panel.base 为原有数值属性（保留原单位），u.panel.modifiers 为当前生效修正之和，含状态、临时效果与术阵，缺失项按 0。u.panel.independent 为独立乘区系数，u.panel.hp 为实际生命。攻击、防御和双暴最终面板继续从 u.attack、u.defense、u.mdefense、u.crit、u.critDamage 读取。u.power 是灵光。修改快照不会写回战斗。

所有支持脚本返回的操作数值均可用表达式生成，仍须遵守每个操作的触发阶段、整数、范围等校验。temporary.modifiers 支持引擎消费的属性键。没有赋予脚本任意改写引擎状态的权限。beforeHit 限定本次命中的攻击者和目标，其他阶段遵循原有效期。不要把独立乘区或完整面板重复相加。

```lua
-- beforeHit，factor 由角色根据当前技能和状态计算。示例为 0.8。
local factor=0.8
for i=1,#ctx.units do
  local u=ctx.units[i]
  if u.id==ctx.actor then
    local bonus=(u.panel.modifiers.ritualPower or 0)*factor
    return {ops={{op="hitPower",amount=bonus}}}
  end
end
```

同样可返回 {ops={{op="temporary",target="self",modifiers={spellPower=bonus}}}}。这两种方式选一种。普通威力与仪式专属威力分开，避免重复加成。

## 独立只读面板适配

```lua
local v=state.sacrificeui
state.hudPanel=nil
if v and v.round==ctx.round and (v.phase==1 or v.phase==2) then
  state.hudPanel={round=v.round,title="生祭",
    value=v.phase==1 and "吟诵中" or v.points,
    detail=v.phase==1 and "回合末结算" or ("消耗薪血 "..v.spent)}
end
-- 将 state 写回原 reply，保留原有 ops 和 payment。
```

在各个改变私有状态的分支返回前同步。界面不依赖技能是否造成伤害。不要让展示请求结算。

## 修改文件与目的

- app/src/engine/include/re1999/battle_session.hpp 和 app/src/engine/src/battle_session.cpp 将选牌事件随确认提交。
- app/src/engine/include/re1999/mechanics/resources.hpp 统一激情实得及溢出通知。
- app/src/engine/include/re1999/mechanics/buffs.hpp 保留添加时目标最大生命。
- app/src/engine/include/re1999/mechanics/recipes.hpp 校验操作、传递数值快照、移牌结果及面板事件。
- app/src/engine/src/stage10805.cpp 接入选敌、单次命中属性、来源通知和闪避。
- app/web/js/app.js 按实体与回合渲染面板，不执行外部页面脚本。
- scripts/r157-probe.cpp 提供独立候选用例，不向正式角色目录写入。

## 本轮回执

### R155-01

群攻人数在 cast 返回 {ops={{op="groupLimit",count=3}}}。先由角色按实际付费决定，1 至 64，覆盖本行动群攻上限，保留合法主目标，不重复抽取，单体、全体和弹射不变。beforeHit 的 ctx.targetCount 是实际入选数，afterAction 可读 ctx.attackTargets。一次行动只发一次弹药，人数不足的补偿由脚本决定。

### R155-02

普通出牌、合牌、移牌与 gain 统一按实际受益人发送 resourceChanged。灵光沿用 powerChange 转发，队友用 allyResourceChanged。Lua 读取 ctx.actor、ctx.eventResource（gauge 或 power）、ctx.before、ctx.after、ctx.delta、ctx.overflow。只对 delta>0 计数，移除阶段末差分与重复监听。预览在副本运行，正式提交才对局生效。满值溢出可通知本人，不能算实得。

### R156-01

角色包自行将 sacrificeui 投影到 state.hudPanel，含 round、title、value、detail。用数字或短文本，允许 value=0。阶段变化时同步更新，结束时置 nil，均须 return {state=state}。同一响应内的中间态由 entityPanel 事件展示，最终清理由状态应用完成。按 entity/<uid> 隔离，在场且轮次相同才展示。主线不读角色私有字段，不执行外部 JS，不扣费或触发攻击。示例见下文。请在角色候选中适配，未直接安装包内 delta。

### R156-02

cast 返回 {ops={{op="discardSkills",skills={101,102,103}}}}，显式列出各阶技能 ID。只移除自身剩余手牌中 ID 匹配的卡，不触及已排队卡。同一行动 afterAction 读取 ctx.removedCards，每项 skill、rank，空表不奖励。按序遍历并仅结算一次。若要保留仪式，请勿将仪式 ID 放进列表。

### R156-03

通用面板接口见下文。Lua 可根据所有参战单位的数值生成操作参数，beforeHit 支持 temporary 本次命中修正。威力示例只借用 ritualPower 属性，保留自身咒语、追加与通用威力，不改变行动分类或扣费。

### R156-04

temporary 可附 entityId 精确限定受益人，与 target 取交集。先扫描 ctx.timed 持有者、来源、层数并按实体去重，每人发一条 {op="temporary",target="enemies",entityId=uid,modifiers={taken=0.30}}。beforeAction、cast、ammoStart 作用到本行动结束，beforeHit 仅当前攻击者或本次受击者。

### R156-05

使用 sourceHitComplete。整次 Attack 的命中和同步附伤完成后，按实际命中的不同目标及仍在场的状态来源各派发一次。ctx.owner 是来源，ctx.actor 是攻击者，ctx.target 是受击者。请自行匹配 ctx.timed 中 source、target 和所需状态，读取 targetMaxHpAtApply（新建或 renewSnapshot 时记录）和目标 panel.hp。严格小于阈值时由来源返回 stableGenesis，避免再由 targetHitComplete 重复触发。后续队列的独立行动另计。

### R156-06

通用状态 tags 使用 ["evade_non_ritual","expire_after_action"]。前者使非仪式被选中后跳过该次命中及命中附效，产生 evaded。后者在持有者完成行动时解除其行动前已存在的实例，新授予的实例保留。持续回合由角色按塑造填写。

### R156-07

已核对，心相选择仍为禁用占位，未接入装备属性来源。目前按无心相处理，额外加成为零。禁止用总暴击或总增幅反推心相基础值。待心相系统提供独立基础属性后再验收基础 10%、心相基础 8%、条件 5% 只追加 8 个百分点。本单按来件要求完成现状确认。

### R156-08

Type 54 逐项操作使用 BattlePresentation.registerOperation(adapter)，返回注销函数。只允许由已审核的前端模块注册，不加载包内任意脚本。角色侧负责提供适配模块和完整数据。

- prepare(step, info) 收到本次行动事件副本 step.events 和原 actEffect。用 info.skill、info.caster、info.track 校验绑定与记录完整性。不匹配、无可操作次数、缺少收尾或数量不符返回 null，不推算伤害或重新选敌。Type 54 到点时 info.track.startMs 为 0。
- mount(root, track, step, host) 接入 mountQTE，按钮设 pointer-events:auto，返回带 skip 和 abort 的句柄。auto(info) 和 draw(level, remaining, clip, info) 可选。host.accept(item) 只接受下一个序号及对应原记录。
- schedule(item,info) 同步返回 false 拒绝，成功返回子演出 Promise 或带 done 的对象，不要重新调用顶层 play。主线等待全部子演出完成，再调用一次 finish(result,info)，适配器依次播放 result.append、result.group 并返回完成 Promise。不得重复提交普通 followUps 或显示第二次 TOTAL。
- 主线暂停父时间线的调度与采样，子演出、已启动的独立动画仍可运行。跳过只消费余项，退出直接中断，模块监听 info.signal 取消子演出。缺少完整事件时回退。未安装角色演示页面，原 341/342/349 数据、子时间线与原版动效仍待角色及美术侧交付。

app/web/js/presentation.js 增加上述调度，app/web/js/app.js 转交行动结果并区分跳过和退出。scripts/r157-operation.cjs 测试拒绝、重试、去重、等待、恢复、跳过、退出和回退。

## 验收边界

Release 引擎和内容测试通过。组合探针检查一至三目标、零值面板、动态威力、定向修正、来源去重、移牌与闪避。后台窗口用合成面板数据检查双实体、零值和过期清理，并实测普通出牌和合牌激情事件。测试不代表各角色全塑造或完整原版演出验收。角色候选未覆盖安装。
