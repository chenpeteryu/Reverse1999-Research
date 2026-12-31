# 本地战斗流程与阵营定位

本图描述本地模拟。角色配置和关卡先建立实体，再执行一次初始化。回放与录像不在此流程内。

## 1　建局与回合循环

```mermaid
flowchart TD
  P["玩家编队、塑造"] --> B["校验角色和关卡，创建战斗实例"]
  S["关卡 enemySlots"] --> B
  B --> U["每个实例登记 entityId、characterId、team、position、首发或替补"]
  U --> R{"回合数超过上限？"}
  R -->|是| F["战斗结束"]
  R -->|否| I{"已初始化？"}
  I -->|否| J0["登记双方属性和激情上限，首发执行 initialize"]
  J0 --> E["在场单位 entry、我方激情奖励、队伍机制入场"]
  E --> T["持续效果扣时与回合开始被动"]
  I -->|是| T
  T --> H["计算行动点，补仪式、待发牌、普通牌"]
  H --> K["汇总击杀、补位并检查存活"]
  K -->|一方无人| F
  K -->|继续| O{"有开场追加行动？"}
  O -->|有| A["执行开场队列"]
  O -->|无| AI["敌方规划，显示行动预告"]
  A -->|继续| AI
  A -->|清场| F
  AI --> C["玩家选牌、移动、选分支或目标"]
  C --> D{"根据完整操作重算草稿，确认提交？"}
  D -->|继续编辑或全部撤销| C
  D -->|提交通过| Q["执行我方行动队列"]
  Q -->|继续| N["执行敌方已规划队列"]
  Q -->|清场| F
  N -->|清场| F
  N -->|继续| Z["回合结束效果、击杀和补位"]
  Z -->|一方无人| F
  Z -->|继续| L["清空队列，回合数加一"]
  L --> R
```

- 首次有效 Start 在同一个事务中按顺序调用 Initialize 和 Begin。初始化失败时不提交半成品，界面通过 initialized 判断是否已完成。initialize 只由首发在场单位触发，entry 由首次实际登场的单位触发，roundStart 每轮触发。现有 entry 规则无需改名。
- Settle 先完成同批补位，再执行新上场实体的 entry 和我方 2 点激情奖励、刷新队伍来源与入场模块。补位不重复全局初始化。时限遵循既有回合开始规则，入场 4 回合的护盾在首回合扣时后剩 3。
- 上限为 20 时，第 21 回合先结束战斗，不再扣减状态或自动结算持续伤害。角色入场与战斗建局是两个不同的时点。

## 2　单张牌与行动区

```mermaid
flowchart TD
  S["确认操作，移动已结算，出牌进入队列"] --> P["发布 actionArea，保留当前牌及后续牌"]
  P --> B{"新行动边界，一方已无人？"}
  B -->|是| F["结束战斗"]
  B -->|否| Q{"有待执行行动？"}
  Q -->|无| E["交给下一阶段"]
  Q -->|有| C{"行动者仍在场且未受控？"}
  C -->|否| X["取消本次行动"]
  C -->|是| A["首次执行时检查目标，失效则从合法目标重选"]
  A --> D["行动前触发，执行一段，累积伤害账本"]
  D --> T{"整张牌已完成？"}
  T -->|否，保留当前牌和目标| C
  T -->|是| K["整牌击杀归属、推进游标、死亡补位"]
  X --> K
  K --> I["按规则插入追加行动，发布新快照"]
  I --> V["界面播完本步事件再更新右下角队列"]
  V --> B
```

actions 保存当前一方的有序记录。pending 存的是仍待结算的索引，包含正在执行的牌。多段间不重选目标、不提前结束战斗。受控中断仅移除当前行动。发生界面跳过演出时直接应用已结算快照。玩家选牌阶段的撤销仍撤销整组操作。

## 3　阵营与特效坐标

```mermaid
flowchart TD
  U["战斗实体 entityId + team"] --> V["按当前在场名单筛选，按站位排序"]
  V --> G["按实体 team 分配基础站位，按 entityId 登记在场单位"]
  G --> M["同一份 stage.field 映射"]
  M --> B["side 按施法者 team 选同阵营或对方"]
  M --> H["演出移动、显隐、层级根据实体阵营选人"]
  B --> C["读取已选单位的投影位置，无模型时用基础站位"]
  C --> F["横向两端取中点，基线和高度取平均"]
  H --> F2["更新画面，不反向改变阵营"]
  D["死亡、退场、补位、阵营变化"] --> V
```

逻辑层以 EntityRuntime.team 为准。stage.field 是按 entityId 建立的显示快照，保留同角色的不同实例和无模型单位，排除未登场的替补及演出分身。移过中线、镜头翻转、隐藏 HUD 都不会改变选人。阵营或成员变化时重建快照。找不到施法者或目标阵营为空时不绘制该阵营特效。

| 入口 | 负责内容 |
| --- | --- |
| [local_world.cpp](../app/src/engine/src/local_world.cpp) · BuildWorldFromContent、MakeUnit | 编队、敌方槽、实例与阵营 |
| [battle_session.cpp](../app/src/engine/src/battle_session.cpp) · Step、Execute、Settle、PublishActionArea | 回合状态、整牌边界、队列和补位 |
| [stage10805.cpp](../app/src/engine/src/stage10805.cpp) · Begin、Plan、Resolve | 发牌、行动点、技能结算 |
| [resources.hpp](../app/src/engine/include/re1999/mechanics/resources.hpp) · Moxie::Enter | 我方入场奖励与去重 |
| [app.js](../app/web/js/app.js) · makeActorSpec、renderActionQueue、playSkillEffect | 渲染对象、行动区和演出 |
| [projection.js](../app/web/js/projection.js) · attachment | 按阵营选取成员并计算显示坐标 |
