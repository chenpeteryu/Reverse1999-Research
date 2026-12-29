# H · Windows 宿主与通道（r89）

## 状态

已实现并验证。范围附加功能宿主接线；r90/r91 后续已提供 `CreateStage10805` 正式规则工厂（10805 与训练场），无夹具时现可进入正式链路；r89 的 `LOCAL_RULES_UNAVAILABLE` 拒绝仍保留为工厂为空时的 fail-closed 路径。

## 实际文件

- `app/src/win_host/main.cpp`
  - 新增 `StatsWindow`：独立 HWND + 第二个 WebView2 controller，只允许 `/web/stats/`，`stats_ready` 后推送最新快照。
  - 新增 local 消息分流：`local_start`、`local_state`、`local_preview`、`local_submit`、`local_step`、`stats_open`、`stats_close`。
  - 新增显式夹具传输：仅 `RE1999_LOCAL_FIXTURE=<路径>` 时读入，按 `request.dump()` 配对 `response`；`local_preview` 可复用，`local_step/local_submit` 用 FIFO 队列消费。
  - 新增 `localMutex_`、`localMatch_`、`localRules_`、`localState_`、统计快照构建与实体标签保留。
- 未改 `re1999_win.vcxproj`（仍只有 `main.cpp`）。

## 实现要点

- `local_start` 校验 `stageId`/`party[]` 类型；正式路径调用 `BuildWorldFromContent`，失败返回构建错误且不覆盖旧局；若 Rules 工厂为空则返回 `ok=false,error=LOCAL_RULES_UNAVAILABLE,state=null,events=[]`（当前 10805/训练场工厂已接入，不再触发）。
- 正式路径保留候选 `LocalMatch` + 首个 `local_state` 查询成功后才提交替换、生成唯一 `matchId` 与 seed；当前因工厂为空不走入。
- 其余四种 local 请求在同一 `localMutex_` 下串行处理；夹具模式先校验场次与当前 revision，再从配对表取响应；未知请求返回 `FIXTURE_REQUEST_UNKNOWN`，不伪造成功。`MATCH_MISMATCH` 返回 `state=null`。
- `UpdateLocalState` 拒绝同场次更小 revision，合并 `battle.entities[]` 到持久实体标签表（保留已离场/阵亡条目），并从 `localState_.statistics.rows` 与 `stats_snapshot.entities` 排除 `team=="enemy"`；响应 `state` 同步使用过滤后的 `localState_`，然后按需推送仅我方的统计快照。
- `stats_open` 校验当前 `matchId`/是否有局，创建或复用 `StatsWindow`；`stats_close` 仅关闭匹配场次的窗口。新局替换时关闭旧统计窗口。
- `ui_ready` 的 catalog 附加 `localFixture`、`localFixtureConfigured`，夹具无效时附加 `localFixtureError`。
- `WM_DESTROY` 销毁统计窗口并释放 main WebView2/环境；消息入口包在异常捕获中，字段按类型读取，避免类型错误使宿主异常。

## 验证命令与结果

```powershell
.\app\build.cmd Debug
.\app\build.cmd Release
.\app\build\bin\Debug\x64\re1999_tests.exe
.\app\build\bin\Release\x64\re1999_tests.exe
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9395 --shots-dir work\r89-local-ui-shots
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9396 --exe app\build\bin\Release\x64\re1999_win.exe --shots-dir work\r89-local-ui-shots-release
```

- Debug/Release 构建通过；两配置 `re1999_tests.exe` 均输出 `All engine/content tests passed.`
- Debug 与 Release 的 `local_ui_regression.py` 均为 **90 passed, 0 failed**；覆盖夹具启动、统计窗口开关/重开/对局中实时推送、仅我方统计、新局清零、旧场次/重复/过期请求及正式 10805/训练场链路。
- 宿主未新增 CLI 命令；原有 `validate`、`effects` 保持 `298/181/117`（`kindCounts 153/13/15/117`）。

## 待办 / 未测

- `CreateStage10805` 已接入 10805 与训练场；其它编队/角色组合与完整原版权威规则仍受主线边界限制。
- `RE1999_LOCAL_FIXTURE` 是唯一测试入口；正式生产路径没有引入测试 Script。
- 统计窗口被用户直接点关闭时，主界面切换按钮状态不主动同步；再次点击可关闭/重开。不影响战斗或宿主回收。
- 真实多线程并发未单独压测；宿主 WebView2 消息在 UI 线程派发，另有 `localMutex_` 串行保护。

## 回退

1. 还原 `app/src/win_host/main.cpp` 中 r89 附加段落（`StatsWindow`、local/stats 方法、成员、fixture 加载、消息分流与 `WM_DESTROY` 两处），保留 r89 主线 `LocalMatch` 等文件；
2. 重新执行 `app\build.cmd Debug` / `Release`；
3. 本文件可删除或标注撤回。不要重置整个工作树，避免覆盖主线 r89 与旧未提交工作。
