# U · 主界面、编队与演出（r89）

## 状态

已实现并验证。旧 preview/replay 路径保留，本地模式使用独立 `state.local`，不把 `local_result` 与外部 `battle_state` 混用。

## 实际文件

- `app/web/index.html`
  - 引入 `js/local-assets.js`；编队新增 `#btn-start-local` 与 `#local-battle-status`；战斗页新增 `#btn-battle-stats`、`#btn-skip-presentation`、`#local-placeholder-layer`；结束面板新增 `#btn-result-stats` 与 `#result-kicker`。
- `app/web/js/app.js`
  - 新增本地状态机（`state.local`、`local_result` 处理、请求在途/预览合并、自动逐步调度、事件演出、`localRawRequest` 测试桥）。
  - 编队显示总容量与在场容量（`1 / 4 · 在场 3`），保留第四名替补槽。
  - 顶部 HUD 在 select 显示敌方 `state.enemies` 头顶预告（按 actor 分组、保留队列顺序）。
  - 手动选牌/撤回/重排发送完整 opers；预览回包 `draft.remaining` 更新 AP；提交锁定经预览的同一序列。
  - `allies`/`enemies` 使用推进前队列与 cursor 识别施法者；处理 `damage`、`healing`、`replacement`（out/in/position）、`cancelled`、`retarget.target`、`finished`；按 segment 记录逐步推进。
  - 缺素材/动画时通过 C 适配器显示占位与文本日志，可点击“跳过演出”，不阻止状态推进。
- `finished` 停止自动推进，显示“战斗结束”与仅我方的最终统计表，不推断胜败、奖励或养成；最终面板与 `localFinalRows` 均排除敌方行。
  - 离开本地模式、进入编队/关卡/旧预览时取消定时器、取消/释放资源会话、关闭统计窗口。
- `app/web/css/style.css`
  - 本地按钮/状态、统计按钮、占位角色、头顶预告、浮动文字、最终统计表样式。

## 关键行为

- 阶段以 `local_state.phase` 为唯一驱动：`start` 自动发一次 `local_step` → `select` 等待玩家；`allies/enemies/end` 在演出结束后定时发 `local_step`；`finished` 停止。没有同步死循环。
- 一次只允许一个 local 请求在途；预览在途时的连续编辑只保留最新完整 opers，回包后如仍匹配则续发最新预览。
- 预览错误/过期/重复回包不覆盖正式状态；推进或提交失败停在原步骤、显示错误码、不自动重试。
- r90/r91 后正式入口可进入 10805/训练场；若工厂为空仍停留在编队并显示 `LOCAL_RULES_UNAVAILABLE`。夹具模式明确标注“测试模式 · 合成夹具（RE1999_LOCAL_FIXTURE）”。
- 夹具没有空 opers 的 `local_preview` 配对帧：测试模式下撤回最后一张牌时清空 draft/AP 提示而不发送未配对请求；非夹具路径会发送完整空 opers。Q 回归验证撤回后可重新选牌并再次预览。

## 验证命令与结果

```powershell
.\.venv\Scripts\python.exe app\tools\ui_regression.py --port 9375 --shots-dir work\r89-replay-ui-shots
.\.venv\Scripts\python.exe app\tools\ui_regression.py --port 9376 --exe app\build\bin\Release\x64\re1999_win.exe --shots-dir work\r89-replay-ui-shots-release
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9395 --shots-dir work\r89-local-ui-shots
```

- 旧回放 UI：Debug **89 passed, 0 failed**、18 张截图；Release **89 passed, 0 failed**、18 张截图。
- 本地夹具/正式链路 UI：Debug/Release 均 **90 passed, 0 failed**；截图见 `work/ally-stats-local-shots/` 与 `work/ally-stats-local-shots-release/`。
- 已验证：预告先于选牌显示；预览不改 revision；撤回/重选；完整 opers；双重点击提交只生效一次；事件顺序 `damage → healing → replacement → cancelled → finished`；E→S 原位替补；最终仅 A 行 100/80、E/S 排除；统计窗口打开/展开/关闭/重开；新局统计清零、跳过演出、正式 10805 与训练场链路。

## 待办 / 未测

- 夹具只有一张手牌、一个合法目标和一条路径；多牌重排、拖拽、目标候选随机重选、万能牌/合牌、真实多段演出未由本地夹具覆盖。
- 正式 `Rules` 与真实 AP/发牌/伤害数据尚未接入，界面不自行计算这些值。
- 实际 Spine 动画结束仍以计时估算（C 适配器回调），未挂接 Spine 原生完成事件；缺 VFX/音频资源继续占位。
- 回合上限夹具只到第 21 回合 finished，未验证真实 20 回合完整循环。

## 回退

1. 还原 `app/web/index.html`、`app/web/js/app.js`、`app/web/css/style.css` 中 r89 本地模式增量；保留旧 preview/replay 路径；
2. 移除 `app/web/js/local-assets.js` 引用并恢复 `index.html` 原脚本列表；
3. 重新用旧 `ui_regression.py` 验证 89/0。不要改动主线 `LocalMatch`/引擎文件。
