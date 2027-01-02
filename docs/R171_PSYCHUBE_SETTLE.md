# R171 角色与心相接口增量

改动 app/src/engine/include/re1999/mechanics/recipes.hpp。角色与心相脚本读取同一套按实体区分的装备数据；状态选择器增加仅用于指定实例的结算权限。正式 App 同步 re1999_win.exe 及本文档。未替换任何角色或心相包。

## R170-01 心相常驻暴击

第三类脚本在 ctx.units 中按 u.id == ctx.owner 选持有者。u.psychubeBonus 是装备原始副属性的只读快照，未装备时为空表。所有副词条沿用 R166 的键和小数单位。u.psychubeBase 仍按原定义返回。修改脚本内的表不会回写世界。

```lua
local crit = (u.psychubeBonus and u.psychubeBonus.crit)
          or (u.psychubeBase and u.psychubeBase.crit) or 0
```

4.2 的 cri 对应 bonus.crit，8% 读取为 0.08，入战时已加 80 千分点。按效果 30042 的说明，角色侧可将此常驻值作为增幅基数，100% 提升只额外加 0.08，合计 16 个百分点。双字段优先新值，不能相加，不读最终暴击率、暴击创伤、临时或仪式增益。旧 base.crit 仅兼容原始数据读取，不自动补入面板。请角色侧将逻辑更新到候选。该映射依据配置语义，未做原版实战对照。

Lily170 隔离环境测试六档塑造 × 空槽、00、8% 暴击、旧字段、暴击创伤、双字段共 36 项。队友另装备暴击心相。核对入战面板、单次被动及脚本写入不影响原值。仅在内存替换候选脚本。

## R170-02 按实例结算

新增可选权限，非原版行为认定。默认不变，未证实特例前角色方不要统一启用。

```lua
{op="settleBuffs",target="all",instance=t.instance,consume=true,
 consumeUndispellable=true,factor=t.left}
```

仅在确认需要提前结算并消耗该状态时使用。要求 settleBuffs、consume=true、明确正整数 instance。不可驱散状态仅开放有结算能力的计时实例（中毒或有 settle、可结算周期规则的定义）。不开放普通驱散、批量标签绕过、原生资源、无结算行为的纯属性状态。factor 由角色提供，示例按剩余回合数。选取原实例快照排队，移除原实例，发 consumed，不伪造重复伤害或治疗。

Wood170 交叉阵营测试 dispellable、locked 和新权限八种组合。敌方来源攻击快照 777 的中毒对 ally-2 造成 699.3 本源，敌方来源对 enemy-1 的愈合基础值 888。权限关闭时不可驱散实例保留并各自然触发一次，开启后各消费一次、保留原快照及剩余回合记录，随后不重复。locked 不影响结果。该技能对不可驱散状态是否应启用仍需原版证据或用户裁定。
