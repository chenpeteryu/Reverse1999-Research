# Q · 联调与回归（r89）

## 状态

已实现并验证。保留旧 `app/tools/ui_regression.py` 作为回放对照；新增独立的 `app/tools/local_ui_regression.py`。

## 实际文件

- `app/tools/local_ui_regression.py`
  - 显式设置 `RE1999_LOCAL_FIXTURE=<fixture>`、`RE1999_DEBUG_PORT`、`RE1999_WEBVIEW_USER_DATA` 启动 Debug/Release `re1999_win.exe`。
  - 使用独立端口、独立 WebView2 user data；拒绝在已有 `re1999_win.exe` 运行时打断他人会话；结束时只关闭自己启动的进程。
  - 离线运行包内 `verify_trace.py` 校验 20 个包条目、13 帧 request/response 配对与最终统计。
  - 驱动真实 DOM / WebView2 CDP：编队 → 本地启动 → select 预告 → 手牌点击 → 预览/撤回/重选 → 双击提交 → 自动推进 → finished → 原始错误请求 → 统计窗口/展开/关闭/重开 → 返回编队 → 第二局清零/跳过 → 正式 10805/训练场链路。
- `app/tools/ui_regression.py` 未修改。

## 覆盖场景与结果

命令（已验证）：

```powershell
.\.venv\Scripts\python.exe work\handoff-extensions-r89\Reverse1999-Extensions-r89\verify_trace.py
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9395 --shots-dir work\ally-stats-local-shots
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9396 --exe app\build\bin\Release\x64\re1999_win.exe --shots-dir work\ally-stats-local-shots-release
.\.venv\Scripts\python.exe app\tools\ui_regression.py --port 9375 --shots-dir work\r89-replay-ui-shots
.\.venv\Scripts\python.exe app\tools\ui_regression.py --port 9376 --exe app\build\bin\Release\x64\re1999_win.exe --shots-dir work\r89-replay-ui-shots-release
```

| 项目 | Debug | Release |
|---|---|---|
| 离线 verify_trace | PASS（13 帧、统计） | 同左（由本地脚本自动执行一次） |
| 本地 UI 回归 | **90 passed, 0 failed**，8 张截图 | **90 passed, 0 failed**，8 张截图 |
| 旧回放 UI 回归 | r89 基线曾 89/0；当前并行 r93“点选即撤销全部”语义下旧脚本有 4 项旧期望失败（85/4），与统计改动无关 | 同左（本轮未重跑 Release 旧脚本） |
| 引擎测试 | `All engine/content tests passed.` | 同左 |
| CLI validate | exit 0 | —（Release build 通过） |

本地回归已断言：预告 DOM 文本“预告 合成技能 #2 → A”先于选牌；预览不改 revision、`draft.remaining=1`；完整 opers `[{operType:2,param1:1,toId:"E"}]`；撤回/重选；双击提交只生效一次；事件顺序 `damage, healing, replacement, cancelled, finished`；E→S 原位；最终仅 A 行 100/80，E/S 行排除；统计窗口独立 target、关闭/重开、分类展开、不同场景/更小 revision 拒收、同 revision 整表替换不累加；第二局 select 时打开统计窗口收到 rev1 零值快照、推进后收到 rev6 最终值；重复 `local_step rev0`、过期 `local_submit rev1` 返回 `STALE_REVISION`；错误 `matchId=old` 返回 `MATCH_MISMATCH`/`state:null` 且不污染当前局；新局统计清零；跳过演出保持逻辑推进；正式 10805 仅 ally-1 行且受到伤害包含敌方攻击；训练场仅我方行。

## 未测 / 边界

- 夹具只有一条合成路径：真实 20 回合完整循环、真实伤害/治疗/护盾/暴击、发牌/AP、敌方 AI、多牌拖拽重排、目标随机重选、多段眩晕、实例/替补优先级未在本地夹具验证；需要主线规则或新夹具。
- 无真实 VFX/音频/Spine 动画完成事件；占位与计时回调已验证，真实素材表现未作为 Q 验收前置。
- r93 后旧 `ui_regression.py` 的 interleave 用例仍期望“撤回首张后重放剩余动作”，与当前“点击任意已选行动即撤销全部移动和出牌”语义不一致；本次未改动旧脚本。
- 未压缩/上传/提交任何游戏资源；截图与日志位于 `work/`。

## 回退

1. 删除 `app/tools/local_ui_regression.py`；
2. 保留并重新运行旧 `app/tools/ui_regression.py` 作为回放对照；
3. 本文件标注撤回。不改主线测试夹具与包内 `verify_trace.py`。
