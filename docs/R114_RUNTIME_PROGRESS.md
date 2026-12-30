> P-01 更新。R116 已取得本地 4.2 附魔表。分维与逐段伤害进展见 [接入说明](extensions/MAINLINE_SCOPE.md)。历史快照的“待提取”不再适用。

> 最新进度见 [主线与扩展分工](extensions/MAINLINE_SCOPE.md)。下文保留首阶段记录。后续已接入次数、部分被动与激情储存等通用操作。灵感耐受度与击穿暂不开发。

# R114 缺口复核与接入进度

本页追踪两份分类报告之后的增量，保留原报告作为历史快照。Part 2 的 145 人统计是当时的静态入口审查，不能据此判定战斗效果完整，也未在本次重新统计。P-03 已撤销，玛尔纱溢出激情上限 2，入场护盾配置 4，入场扣一次后有效 3 回合。两项是已确认规则，本次没有实现这两个被动。

## 已接通的路径

| 原条目 | 能力 | 仍缺 |
| --- | --- | --- |
| I-01 | Buffs::Has 同时查询实体状态与本地 timed，过期或驱散立即失效，无需镜像复制 | 通用 buff_act、条件表达式、次数型触发、从原表批量生成特征 |
| I-02 | 六类本地状态、实例保护、控制免疫、按目标和类别驱散。双方执行前检查控制，战斗阶段筛选不可选目标 | 不自动改写回放实体、独立燃烧和光晕容器，未覆盖所有选牌预览与特殊控制 |
| I-06 | ActionCrit 和 AfterDamage 模块钩子，牙仙 30530131 接入 | 额外本源、持续伤害、反伤逐段通知，整牌结束击杀事件 |

## 状态表与技能

在 app/data/modifiers/buffs.custom.json 可声明下列测试状态。表只定义效果，仍需技能调用。沿用 R103 的 numericBuffs 显式绑定与 208/210、目标筛选，或由模块调用 Buffs::Apply。新增表项不会自动放开角色加载资格。

```json
{
  "990001": {
    "group": 990001, "turns": 1, "negative": true,
    "category": "control", "featureTypes": ["Dizzy"],
    "dispellable": true, "modifiers": {}
  }
}
```

- 负面类别 weakening、ailment、control，正面 enhancement、benefit、counter。旧数值表按 negative 默认归属性削弱或提升，typeId 只透传。未标类别的旧手写状态不参与类别驱散。
- 控制特征 Dizzy、Charm、Petrified、Sleep、Frozen、Freeze、CastChannel 沿用行动取消规则。ControlImmune 阻止新控制，保留已有控制。CantSelect、CantSelectEx 用于目标排除。未知特征不接受。永久仍用 turns=0 且 count=0。
- Buffs::Dispel(ctx, target, categories, source, limit) 按加入顺序移除本地实例，默认不限数量，跳过 dispellable=false。immune 与 dispelled 事件可用于跟踪。
- DamageResult 仅在同步回调内有效。每个目标主伤害记录含行动、双方、伤害、护盾吸收、实际扣血、暴击、共享攻击标志。在该目标生命回写后派发，禁止把瞬时死亡当成战斗结束。
- purification 模块给坏齿舞曲增加 30 个百分点暴击率。暴击时清除己方在场成员可驱散的上述三类负面状态。河盗的两个负面标记也已分类。

## 后续顺序与验收

1. 扩充 I-01/02 的类别映射和条件触发，逐个验证驱散顺序、独立层数及不可驱散；I-09 将护盾、激情存储和团队资源独立建模，优先测玛尔纱。
2. I-03/04/05/10 统一行动队列、来源、特殊牌和回合开始注入，验证取消、重选、复制、递归边界。4.2 card_enchant 缺件独立跟踪，勿用旧版本映射填补。
3. I-06 补逐段账本和整牌结算，I-07/08 补耐受与交互选择。未知倍率、抽样和反应顺序保留待验证。
4. 逐角色核验 15 个 catalog-only 和 alternate 加载资格。按技能、被动、塑造和混编分别验收，不以加载成功判为完整。

本地运行 app/test.cmd Release。安装牙仙和 10805 后可执行控制过期、不可选、免疫、强制暴击和非暴击、不可驱散实例回归。
