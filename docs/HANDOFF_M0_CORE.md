# M0 与本地战斗核心交接

总 agent 请从 [battle_session.hpp](../app/src/engine/include/re1999/battle_session.hpp) 和 [可执行场景测试](../app/src/tests/battle_session_tests.cpp) 开始。当前 Windows 程序仍走预览或外部回放，已使用新的请求校验。独立 Session 已编入引擎并由测试驱动，尚未提供正式 Rules 实例，界面没有切到本地模拟。不要将测试 Script 配到生产环境。

## 两条执行路径

1. 现有回放保持由 RoundPacket 驱动。Win32 宿主在 battleMutex_ 内调用 PendingRound::Submit 校验并缓存，成功预览、成功回放才清空。整场回放运算期间状态已变化则拒绝覆盖。请求须携带当前 stageId、整数 round、opers 数组。数字目标按十进制字符串查候选，包含 0。无指定目标应省略 toId。这里没有假定原协议所有 0 的含义。重复提交拒绝，失败保留之前的有效请求。
2. 本地模式由独立 Session 直接提交状态副本和事件。一个实例对应一场战斗，由宿主串行调用。不要把相同结果再喂给 ApplyRoundPacket。将来需要回放导出时单独写转换器，对初始状态副本重放比较。此处刻意采用分段提交，使多段控制中断和实时演出共用一个时间顺序。

## 接入顺序

1. **数据接口负责人**将角色、敌人和关卡读入结果合成为 local::World。提供 battle.stageId、round、有效上限 limit、allyCapacity、enemyCapacity 和 battle.entities。实例 ID 在整场唯一，team 用 ally/enemy。在场为 inList=true、listType=normal、position 从 1 起且同队唯一。后备为 inList=true、listType=sub、isSub=true，按配置顺序排列。三人关我方最多一名替补，四五人关无替补。不要直接传仅含前排的旧预览。特殊单位先做显式适配。Session 构造时传入 seed，外层保存初始数据、版本、种子和操作序列。
2. **机制负责人**实现 local::Rules。Begin 负责开始效果、发牌、双方预算。EnemyChoices 返回继续追加一张时的合法候选，须考虑 planned 中已占用的次数和费用，耗尽返回空。核心在仪式优先的候选内随机选择，1024 是防止错误适配器死循环的保护值。目标候选等权时避免按目标数重复列入同一技能。Plan 可直接调用 PlanCards(world, operations, cardTable)，它复用引擎原有手牌和费用校验，只把 PlayCard 转成行动。移动与万能牌在手牌层处理。未证实的激情、额外费用等留在适配器。玩家多次 Preview 都从同一基态重算。
3. **技能负责人**实现 Controlled、Targets、Resolve 和 End。单体行动需带目标实例 ID，空目标代表无指定目标，群体筛选由技能处理。Resolve 每次只执行一段及其反应，返回 false 表示仍有后续段，下次进入前会复核控制。反制眩晕必须在本段写入状态。死亡应设 dead 并保留原槽到 Settle，复活应在连锁完成前清除 dead。回调只能修改传入的 World 和 Events，扩展状态放 mechanics，随机性使用 world.random。不要修改阶段、回合号和 isFinish。缺失能力抛出带角色、技能和机制的异常，不能伪造零伤害。
4. **宿主与界面负责人**新增显式 local 模式，保留 replay 分支。每场分配会话 ID，拒绝跨场消息。Start 调 Advance(rules, revision) 后从 State().enemies 读取预告。Select 期间每次编辑调用 Preview 并捕获异常，确认时 Advance(rules, revision, opers)。Allies、Enemies、End、下一轮 Start 使用无操作参数的 Advance。等待当前演出完成才推进，空事件也要按阶段继续。Finished 只显示战斗结束。错误停止推进并显示原因。新操作须使用界面收到的 revision，不能将旧消息改写为最新版本。
5. **统计负责人**只消费成功 Result.events。用场次 ID、提交后的 revision、事件下标去重。Amount::Emit 提供 damage/healing、source、recipient、category、gross、absorbed、excess。gross 已含吸收和溢出，只累加一次。持续伤害来源填施加者，反伤填本次受击的反伤持有者。独立窗口和累计存储另行实现。失败步不会发布事件，之前已提交的步骤不回滚。

## 未决边界

- 我方多槽同时阵亡且仅有一名替补时返回 UNRESOLVED_RESERVE_PRIORITY。没有可重选目标时返回 NO_LEGAL_TARGET。待裁定后实现槽位优先级与费用策略。无后备时按全灭检查。
- 新上场者不继承死亡者的行动。已锁定队列不因行动点变更而重排。多个仪式候选暂用相同随机选择逻辑。原版 AP、补牌和公式仍见 [研究任务](仍需研究的原版机制.md)。
- 错误回滚以一次 Advance 为界。Preview 和构造函数可抛异常。World 副本优先保证隔离，性能优化前先测量。跨工具链重放建议保存候选顺序与最终选择，不能只依赖种子。

## 文件变更与原因

| 相对路径 | 调整目标和影响 |
|---|---|
| app/src/engine/include/re1999/round_request.hpp | 新增 PendingRound 的只读查询、提交和重置接口，集中管理请求生命周期 |
| app/src/engine/src/round_request.cpp | 从宿主抽出字段检查、身份匹配、重复保护及封装，防止畸形字段被静默忽略 |
| app/src/win_host/main.cpp | 替换散落的缓存字段，加入整场回放提交前的版本检查，防止旧结果冲掉新状态 |
| app/src/engine/include/re1999/battle_replay.hpp | 校验成功后提供 resolved 操作序列，供本地计划使用 |
| app/src/engine/src/battle_replay.cpp | 修补整数目标跳检、过大无符号值和技能 ID 截断，返回实际操作，避免重复推算变化中的手牌下标 |
| app/src/engine/include/re1999/battle_session.hpp | 新增 World、Rules、Session、事件与统计数据约定 |
| app/src/engine/src/battle_session.cpp | 新增阶段推进、预告、锁队、控制、重选、补位、结束和失败隔离 |
| app/src/engine/re1999_engine.vcxproj | 将两个新模块编入库 |
| app/src/engine/re1999_engine.vcxproj.filters | 在 VS 里显示新增头文件和实现 |
| app/src/tests/main.cpp | 请求、整数目标、溢出、真实卡牌计划测试及场景测试入口 |
| app/src/tests/battle_session_tests.cpp | 新增独立合成场景，验证阶段顺序、控制、锁队、统计事件、回滚、替补和结束 |
| app/src/tests/re1999_tests.vcxproj | 编译场景测试 |
| app/src/tests/re1999_tests.vcxproj.filters | 在 VS 中显示场景测试 |
| app/tools/ui_regression.py | 有现存宿主时退出，避免误关同名窗口 |
| docs/HANDOFF_M0_CORE.md | 记录接入与回退方式 |
| docs/PLAN_LOCAL_BATTLE.md | 标出本轮实现与原计划的差异 |
| docs/BATTLE_ROUND_INTERFACE.md | 记录请求校验和本地分支边界 |
| docs/INTERFACE_CHANGES.md | 通知旧调用方适配必填字段及重复提交行为 |
| docs/ENGINEERING_LOG.md | 留存本轮构建与验证记录 |
| STATUS.md | 增加总入口，避免把可测试核心当成已接通的游戏 |

## 复核与回退

仓库当时没有提交。work/m0-baseline-20261229-160311/source.tar 是修改前的 app/src、前端 app.js、构建入口、docs 和 STATUS.md 快照，SHA-256 为 3A48EEA83DB53FBFA3169CE606B38B2DBED9EE682B71571B1CB344E20A74A878。它不含界面测试脚本，该脚本的旧版两处文本按本轮替换内容反推，已纳入补丁。不要整包覆盖其他 agent 后来的工作。

在项目根目录先执行 git apply --reverse --check work/m0-core.patch。若后续需要回退，先确认没有重叠的新改动，再移除 --check 执行逆向应用，最后重新构建。检查失败时逐块合并。work/m0-*.log、work/m0-*.json、work/m0-ui-shots 和 app/build 是验证产物，不属于源码补丁。
