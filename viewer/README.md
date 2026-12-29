# 角色 37 Spine 查看器

本地 WebGL 原型，用于验证从 4.1.0 客户端导出的角色 37 Spine 资产可以独立显示和交互。它不依赖 Node，也不调用游戏服务器；资产通过本地 Python HTTP 服务从 `extracted/37/art/` 读取。

## 启动

双击 `viewer/start_viewer.cmd`，或在项目根目录运行：

```powershell
.\.venv\Scripts\python.exe .\viewer\serve.py
```

默认地址：<http://127.0.0.1:8765/viewer/>。服务只监听本机回环地址；关闭终端或按 `Ctrl+C` 停止。

## 已实现的功能

- 9 个形态 / 变体：
  - 306601 默认形态及 `_s` 替换形态；
  - 306602 一位质数、306603 快乐的捕鸟人、306604 泉眼深处及 `_s` 替换形态、306605 完美的流体；
  - 30660001 37的往日（剧情包）；
  - `ytm` 活动变体（Spine JSON：34 骨骼、7 槽位、6 动作）。
- 动作列表从 Spine 数据动态读取，可点击切换，显示动作名和时长；带播放/暂停、循环和 0.25×–2× 速度控制。
- 时间进度条、当前动作显示。
- 画布支持拖拽平移、滚轮缩放、适配画面；可切换骨骼调试图层。
- 界面内操作和键盘快捷键：
  - `Space` 播放/暂停；`←` / `→` 切换动作；
  - `1`–`9` 切换形态；`F` 适配画面；`D` 骨骼开关。
- URL 参数用于确定性截图与回归测试：
  - `?form=306601&anim=skill1&t=0.65&paused=1`；
  - `ui=0` 隐藏侧栏，`debug=1` 显示骨骼。
- `window.__viewerTest` 暴露只读状态与受控调试方法（`getState`、`loadForm`、`playAnimation`、`advance`、`setPaused`、`fit`、`setZoomFactor`）。

## 资产与运行时

- 资产根目录：`extracted/37/art/`，由 [角色 37 美术资产解析说明](../outputs/37/art/README.md) 记录来源和校验。
- 运行时：官方 `@esotericsoftware/spine-webgl@4.2.36` 的浏览器 IIFE 构建，位于 `viewer/vendor/spine-webgl.js`；许可证见 `viewer/vendor/LICENSE`。
- 查看器只加载每个形态的 `*_fight.skel` / JSON、对应 `.atlas` 和主图集 PNG；`_bloom` 贴图与 OBJ 辅助网格不在运行时画面中使用。

## 验证

```powershell
.\.venv\Scripts\python.exe .\scripts\test_viewer.py
.\.venv\Scripts\python.exe .\scripts\test_viewer_interactions.py
```

- `test_viewer.py`：启动临时本地服务和 Chrome 无头 WebGL，通过 `scripts/viewer_cdp.py` 的 DevTools 会话等待页面真正 `ready` 后，逐个加载 9 个形态、检查 Spine 数据版本 `4.2.36`、动作列表、非空渲染像素并保存截图。
  - 报告：`outputs/37/art/viewer/viewer-test-report.json`
  - 截图：`outputs/37/art/viewer/shots/*.png`、`37-default-clean.png`、`37-default-action.png`、`37-default-bones.png`
- `test_viewer_interactions.py`：通过 Chrome DevTools 协议真实派发鼠标和键盘事件，验证播放/暂停、动作按钮、上一个/下一个动作、方向键、骨骼开关、滚轮缩放、画布拖拽、适配按钮和形态切换。
  - 报告：`outputs/37/art/viewer/viewer-interaction-report.json`
  - 截图：`outputs/37/art/viewer/37-default-interaction.png`

最近结果：9/9 形态加载与渲染通过；11/11 交互检查通过。

## 未实现范围

这是**资产查看器**，不是战斗模拟器：没有战斗状态机、伤害计算、回合流程或技能效果；特效包仍未解码/渲染；Live2D 立绘包未拉取。后续若做独立战斗应用，查看器的 `AssetManager`、Skeleton 更新循环、渲染器与输入层可直接复用。
