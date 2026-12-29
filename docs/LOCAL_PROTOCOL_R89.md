# r89 本地战斗对接协议

## 已实现的引擎入口

文件 app/src/engine/include/re1999/local_match.hpp，命名空间 re1999::battle::local。单局由宿主串行持有 LocalMatch 和具体 Rules。调用 match.Handle(rules, request) 得到 JSON。以下是引擎调用示意，前置条件为当前已有 match 和 rules。

```cpp
using re1999::battle::Json;
Json request = {{"protocol", 1}, {"type", "local_state"}, {"matchId", match.MatchId()}};
Json snapshot = match.Handle(rules, request);
// 仅在 start 阶段演示一次推进。实际消息需保留发送方看到的版本号。
request["type"] = "local_step";
request["revision"] = snapshot.at("state").at("revision");
Json reply = match.Handle(rules, request);
```

| type | 输入 | 成功语义 |
|---|---|---|
| local_state | protocol=1、matchId | 只读快照，可用于重连 |
| local_preview | 同上，加整数 revision、完整 opers 数组 | 仅 select，返回 draft.actions 和 draft.remaining，不改正式状态 |
| local_submit | 同上，加整数 revision、完整 opers 数组 | 仅 select，确认行动，进入 allies |
| local_step | 同上，加整数 revision，不能有 opers | 每次推进一个阶段或一个可中断片段，不在 select 使用 |

opers 使用当前手牌的 1 起下标，按操作顺序重放。移动为 {"operType":1,"param1":1,"param2":2}，出牌为 {"operType":2,"param1":1,"toId":"E"}，万能牌为 {"operType":3,"param1":2,"param2":1}。不同时传相互冲突的动作。旧回放的 round 与本地 revision 不能互换。主程序只接受操作意图，禁止页面直接写战斗状态。

响应固定为 protocol=1、type=local_result、ok、error、state、events。state.format 为 re1999-local-match-state，schemaVersion 为 1.0。只有成功预览另带 draft。matchId 不符时 state=null，其他失败返回当前快照，events 为空。对错误帧不要执行动画、统计或推进。一次成功写入使 revision 加一，查询和预览不增加。预览没有单独序号，第一版必须串行并保留最后一次编辑。

| 读取位置 | 使用原则 |
|---|---|
| state.phase | start → select → allies → enemies → end → start，任意满足结束规则的结算点可进入 finished |
| state.battle | round、hand、entities 等回放兼容投影。使用外层 limit 和 phase 判局内显示 |
| state.allies / enemies | 锁定行动数组。每项 actor、skill、target、ultimate、payload。enemies 是预告来源，不要从 battle.aiUseCards 猜测 |
| state.cursor / segment | 当前队列索引及行动段，从 0 起。执行后可能已指向下一动作，播放时结合推进前快照 |
| state.statistics | matchId 与 rows，是本场全量累计快照。entityId 为键。事件在 response.events |
| state.reason | round-limit、ally-empty、enemy-empty、both-empty 等诊断值，面向玩家统一显示战斗结束 |

错误处理包括 MATCH_MISMATCH 丢弃旧局、STALE_REVISION 重新同步、INVALID_REQUEST / INVALID_OPERATIONS / WRONG_PHASE 修正输入、BATTLE_FINISHED 停止。遇到 INVALID_STAT_EVENT、NO_LEGAL_TARGET、UNRESOLVED_RESERVE_PRIORITY 或 UNSUPPORTED_*，保留失败请求和前一快照，报告主线。禁止擅自扣费、换人或反复重试。

## 包内样例

fixtures/r89-local-trace.json 是测试程序通过 LocalMatch::Handle 导出的 13 对请求和响应。下标从 0 起。0 初始、1 预告、2 重复推进、3 预览、4 提交、5 重复提交、6 错误载荷、7 伤害与治疗及换人、8 已阵亡敌人取消行动、9 进入第 21 回合、10 结束、11 结束后再推进、12 错场次。

A、E、S 和技能编号是合成标识。StatRules 只产生指定场景，不能验证真实技能、目标、AP 或发牌。没有素材时用占位显示。夹具不含 local_start、stats_open、stats_close、stats_snapshot，这些由宿主组按任务书实现。没有新增 CLI 管道命令。

## 接口缺口和反馈

正式 Rules 工厂、选择阶段变动后完整手牌与目标候选投影、特殊资源消耗、正式演出片段标识和完整伤害类别映射由主线跟进。当前 preview 只提供操作队列与剩余 AP，前端不能把本地推演作为最终结果。若需要新增字段，提供缺失字段、当前帧编号、UI 用例和最小输入。
