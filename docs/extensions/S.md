# S · 实时统计独立窗口（r89）

## 状态

已实现并验证。统计页面只消费宿主 `stats_snapshot`，按 `statistics.rows[].entityId` 整表替换，不消费 events、不累加数值。**统计仅保留我方实体：敌方不建行；敌方对己方造成的伤害仍计入我方实体的 `damageTaken`。**

## 实际文件

- `app/web/stats/index.html`
- `app/web/stats/stats.css`
- `app/web/stats/stats.js`
- 原生窗口壳在 `app/src/win_host/main.cpp::StatsWindow`（H 负责，见 H.md）

## 实现要点

- 页面加载后发送 `{protocol:1,type:"stats_ready"}`；校验 `protocol=1`、`type=stats_snapshot`、`matchId`、`revision`、`statistics.rows`。
- 首次快照设置场次；不同场次一律拒收（`MATCH_MISMATCH`）；更小 revision 拒收（`STALE_REVISION`）；同 revision 允许整表替换但不累加。`window.__re1999StatsTest.ingest` 走同一校验/替换路径用于 Q 验证。
- 数据层 `LocalMatch` 只为 `team=="ally"` 的实体注册统计行；`BattleStatistics::Apply` 不再为未登记实体创建行（敌方事件只更新已登记的己方端点）。宿主 `UpdateLocalState`/`BuildStatsSnapshot` 与 `local_ui_regression` 读取的 `localFinalRows` 也过滤敌方行与敌方实体标签，兼容旧夹具/快照。
- 按 row 的 `entityId` 建表，不按角色名/站位合并；`stats.js` 在接收时按 `entities[].team` 再过滤 `enemy` 行。标签与 team/position/dead/isSub/listType 来自 `entities[]`，缺失时回退 entityId。
- 列为 `damageDealt` / `damageTaken` / `healingDone`。点击造成伤害展开 `damageDealtByCategory`：`mental`→“精神”，空类型→“未知”，其他 category 保留原值；同时显示 `damageDealtAbsorbed`、`damageDealtExcess` 作为明细，说明 gross 已含吸收/溢出。
- 我方阵亡/替补/在场由宿主标签显示；宿主 `localEntityInfo_` 保留离场与阵亡实体，重开窗口由宿主重发最新快照；新局窗口关闭并按新快照清零。
- 窗口只读；关闭不结束战斗；主窗口销毁时由宿主回收。

## 验证命令与结果

```powershell
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9395 --shots-dir work\r89-local-ui-shots
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9396 --exe app\build\bin\Release\x64\re1999_win.exe --shots-dir work\r89-local-ui-shots-release
```

- Debug/Release 本地 UI 均 **90 passed, 0 failed**；统计相关验证：独立 target 打开；仅 A 一行（100/80），E/S 行被排除；正式训练场仅我方 ally 行，敌方不对应统计行，但 ally-1 `damageTaken` 仍包含敌方攻击；A 展开“精神 100”；不同场次与更小 revision 被拒；同 revision 替换不累加（A 仍 100）；关闭后 target 消失；重开恢复最新表；对局中新开窗口先收到 rev1 零值快照、推进后收到 rev6 最终值；离开本地模式关闭窗口。
- 截图：`work/ally-stats-local-shots/04_stats_window.png`、`05_stats_expanded.png`、`03_local_finished.png`；Release 同目录后缀 `-release`。

## 待办 / 未测

- 样例只约定 `mental→精神`；现实/本源/其他类别的正式映射等待主线；目前其他类型按原值显示。
- 夹具没有阵亡/同名角色实体，阵亡保留与同名不合并由宿主/页面键逻辑实现但未用真实数据验收。
- 用户直接关闭统计原生窗口时，主界面按钮状态不主动同步；不影响统计数据或战斗。
- 统计口径：敌方不建行；敌方对己方造成的伤害仍计入我方 `damageTaken`，敌方自身造成伤害/受到伤害/治疗不统计。

## 回退

1. 删除 `app/web/stats/` 三个文件；
2. 还原 H 的 `StatsWindow` 与 stats_open/stats_close 宿主接线；
3. 重新构建并跑旧 `ui_regression.py` 确认回放不受影响。
