# 本地战斗流程与阵营定位

核对基线为主线 94928cd 和本机 R117 特效交接工作区。图 1、2 描述本地模拟，图 3 同时标出待改的渲染路径。回放与录像不在此流程内。

## 1　建局与回合循环

```mermaid
flowchart TD
  P["玩家编队、塑造"] --> B["校验角色和关卡，创建战斗实例"]
  S["关卡 enemySlots"] --> B
  B --> U["每个实例登记 entityId、characterId、team、position、首发或替补"]
  U --> R{"回合数超过上限？"}
  R -->|是| F["战斗结束"]
  R -->|否| E["首次入场规则与我方激情奖励"]
  E --> T["队伍机制、持续效果、回合开始被动"]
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

- 建局时登记所有单位。首发我方在首回合 Begin 执行角色入场规则后获得 2 点激情。替补在 Settle 实际补位时立即获得 2 点，其他通过 Begin 分发的入场规则到下次 Begin 执行。奖励由 entryMoxieGranted 按实体去重，保留角色上限及溢出逻辑。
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
  V --> G["按 ally 和 enemy 分配站位"]
  G --> S["makeActorSpec 传 key、角色、站位、朝向，未传 team"]
  S --> X["当前 side 绑定用投影 x 大于 0.5 判断右侧"]
  X --> M["取横坐标两端中点、平均基线和平均高度"]
  M --> F["绘制特效"]
  V -.建议.-> A["维护 entityId 到在场实体的映射"]
  A -.-> B["按施法者 team 和 caster 或 opposite 选成员"]
  B -.-> C["仅对已选成员采样当前坐标，排除退场、替补与临时分身"]
  C -.-> F
  style X fill:#ffe2d9,stroke:#c75030,color:#482217
  style B fill:#def5e9,stroke:#31855a,color:#163e2b
```

**建议按阵营选人，再按坐标定位。** 镜头平移、角色冲锋、模型翻转都不改变阵营。死亡补位或退场时刷新在场名单。未来若有主动改变阵营的机制，由逻辑层更新 team。几名同款敌人可共享 characterId，索引必须用 entityId。缺模型单位也应保留逻辑站位。图中虚线为建议，尚未接入。

| 入口 | 负责内容 |
| --- | --- |
| [local_world.cpp](../app/src/engine/src/local_world.cpp) · BuildWorldFromContent、MakeUnit | 编队、敌方槽、实例与阵营 |
| [battle_session.cpp](../app/src/engine/src/battle_session.cpp) · Step、Execute、Settle、PublishActionArea | 回合状态、整牌边界、队列和补位 |
| [stage10805.cpp](../app/src/engine/src/stage10805.cpp) · Begin、Plan、Resolve | 发牌、行动点、技能结算 |
| [resources.hpp](../app/src/engine/include/re1999/mechanics/resources.hpp) · Moxie::Enter | 我方入场奖励与去重 |
| [app.js](../app/web/js/app.js) · makeActorSpec、renderActionQueue、playSkillEffect | 渲染对象、行动区和演出 |
| [projection.js](../app/web/js/projection.js) · attachment | R117 工作区的 side 判定与定位，尚未计入基线提交 |
