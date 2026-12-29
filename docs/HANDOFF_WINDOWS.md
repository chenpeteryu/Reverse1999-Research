# Windows 本地战斗应用交接文档

版本：2026-12-28 · 状态：架构与交接约定，未开始实现 · 目标状态：blocked，等待维护者确认后启动

> **2026-12-29 当前契约更新**：角色/敌方/关卡接口与美术资源的交付以 `docs/HANDOFF_INTERFACE_ART_CONTENT.md` 和 `docs/INTERFACE_CHANGES.md` 为准。角色与敌方统一放 `app/data/characters/`，关卡放 `app/data/stages/`；每个接口在 `art.resources` 内自带文件清单，美术文件放 `app/resources/interfaces/characters|stages/<独立目录>/`。本文下方 §4.1、§4.2、§5.C 中早期“技能/敌人独立目录”“新美术放 `app/resources/custom/`”“Resource Pack 安装后引用”的方案已被取代，保留作历史说明。

## 1. 项目目标与平台

在 Windows 10/11 x64 上开发一个**完全本地运行的单机战斗模拟游戏应用**：

- 不使用游戏服务器，不包含联网、账号、支付或热更新；
- 可从本地数据读取角色、技能、敌人和关卡，玩家在应用内操控战斗；
- 所有角色/敌人使用本地美术资产显示（Spine 4.2 运行时 + WebGL）；
- 同一套战斗内核可通过 CLI/无窗口方式运行，便于测试、录制回放和性能基准；
- 新角色、新敌人、新关卡和新机制通过数据定义与资源清单接入，不靠改写客户端二进制；
- “原游戏规则”与“自定义规则”必须显式区分，不能把推测当成已验证事实。

**平台决策：Windows 桌面端优先，不做安卓端首发。**
MuMu / 安卓客户端只用于资源采集和原游戏行为对照，不作为性能或功能测试平台。

## 2. 当前可复用基础（事实）

版本与来源：

- 当前客户端：B 站 Android 4.1.0 / 180；最新快照 `original/20261228-214032/`。
- 历史快照：`original/20261104-154221/`（4.0.0 / 170 APK + 资源清单）、`original/20261105-202715/`、`original/37-collection-20261105/`。

已完成的资产/资料：

- 角色 37：6 条皮肤记录（306601–306605、30660001）及其变体；角色主表在 `outputs/characters/`。
- 角色 37 美术解析完成：
  - 9 个角色/剧情/活动包，原始 bundle 在 `original/20261228-214032/bundles/`；
  - 导出在 `extracted/37/art/`：16 张 PNG、16 个辅助 OBJ 网格、32 个 Spine 文本资产（22 个 `.skel`、9 个 `.atlas`、1 个 JSON）；Spine 版本均为 4.2.36；
  - 说明与索引：`outputs/37/art/README.md`、`bundle-plan.json`、`extraction-summary.json`、`effects-records.json`。
- 配置/Lua 资料：
  - `outputs/37/client-config-tables.zip`（2008 张配置表）；
  - `outputs/37/client-battle-and-schema-source.zip`（3698 份反编译客户端 Lua）；
  - `outputs/37/四部分/` 为洞悉、技能、狂想、塑造的资料入口。
- 已验证的本地查看器：`viewer/`。
  - 本地 WebGL + 官方 `spine-webgl` 4.2.36 IIFE；
  - 可切换 9 个形态、播放动作、缩放/平移、播放/暂停、骨骼调试；
  - 加载/截图测试 9/9 通过，真实鼠标/键盘交互检查 11/11 通过；
  - 报告：`outputs/37/art/viewer/viewer-test-report.json`、`viewer-interaction-report.json`。

尚未完成 / 不得假定：

- 没有已验证的完整战斗规则、伤害公式、回合状态机或技能执行链；
- 服务器在战斗中的职责尚未定论：客户端有大量计算代码与 RPC，但客户端/服务器权威边界仍需通过调用链与实战对照确认；
- 特效只有索引记录，没有解码或渲染；`_bloom` 贴图尚未用于查看器画面；
- Live2D 立绘包已定位但未拉取；
- 没有 Windows 原生宿主、VS 解决方案、JSON 数据模式实现、CLI 战斗内核或自动化规则回归。

## 3. Windows 架构决策

### 3.1 总体分层

```text
app/
  Reverse1999Local.sln           VS2022 解决方案（x64；用户主要入口）
  src/
    engine/                      C++20 静态库：纯逻辑，无 GUI/网络/Windows 依赖
    cli/                         控制台程序：跑场景、输出 JSONL 事件、性能基准
    tests/                       控制台测试程序：确定性/回归测试
    win_host/                    Win32 + WebView2 壳：加载本地 Web 表现层和资产
  web/                           表现层（从 viewer/ 演进，Spine WebGL + 战斗 UI）
  data/                          本地角色/技能/敌人/关卡定义
  resources/                     打包时复制/访问的本地美术与音频资源
  third_party/                   WebView2 SDK、JSON 单头库等（附许可证）
```

当前根目录的 `CMakeLists.txt` / `tests/environment_check.cpp` / `build/` 只是环境检查，不接入新应用；新应用以 `app/Reverse1999Local.sln` 为唯一构建入口。解决方案、`.vcxproj` 和必要构建文件须纳入仓库；`x64/`、`Debug/`、`Release/`、`.vs/`、`*.obj` 不入库。

### 3.2 Visual Studio 工程约束

- 目标：Visual Studio 2022、平台工具集 v143、Windows SDK、`Debug|x64` 与 `Release|x64`、C++20。
- 解决方案下至少包含：
  - `re1999_engine`（Static Library）：数据模型、JSON 加载/校验、确定性 RNG、战斗状态机、事件日志；不依赖 WebView/UI。
  - `re1999_cli`（Console App）：读取场景文件，运行固定种子战斗，输出 JSONL/摘要，支持基准模式。
  - `re1999_tests`（Console App）：无外部测试框架或使用明确固定的轻量框架；失败返回非零；VS 直接 F5 或命令行运行。
  - `re1999_win`（Windows Desktop App）：Win32 窗口承载 WebView2；使用 `SetVirtualHostNameToFolderMapping` 或等价本地映射加载 `web/`、`resources/`，不依赖外部 HTTP 服务、不访问互联网。
- Web 表现层不引入 Node/npm 构建链；使用原生 HTML/CSS/JS 与 vendored `spine-webgl.js`。
- C++ JSON 建议 vendored `nlohmann/json`（记录版本/许可证）；WebView2 SDK 采用 NuGet 固定版本，记录许可证与运行时要求。
- 发布前确认 WebView2 Runtime 可用；开发机已有 WebView2 Runtime 159.0.4402.78。分发包应准备固定版本运行时或安装引导方案。
- 构建与测试必须能从命令行复现（MSBuild/VS devenv 命令写入 `app/README.md`），并尽量提供 `build.cmd` / `test.cmd`。

### 3.3 数据流

```text
JSON/场景 -> re1999_engine -> 战斗事件流（JSON 对象）
                                  ├-> re1999_cli：JSONL + 退出码
                                  └-> re1999_win -> WebView2 postMessage -> web/ 表现层
                                                                 └-> Spine 动画/UI 表现为下一帧
```

Web 表现层只读取状态/事件和用户输入，不自行计算官方战斗数值；新增游戏规则应落在 `engine` 的数据/内核层，经测试后接入 UI。例外：纯视觉插值、镜头和特效时间轴可在表现层实现。

## 4. 本地数据与资源约定

### 4.1 数据文件（建议从 M1 采用）

```text
app/data/
  characters/*.json       角色与敌方接口（由 team=ally/enemy 区分，含技能、数值与 art.resources）
  stages/*.json           关卡完整静态数据（含敌方编组、场景、封面/背景 art.resources）
```

当前只有上述两类内容接口；不设 `app/data/enemies/`、`app/data/skills/` 运行时目录，技能/效果随角色接口提供，关卡通过 `enemyTeam.slots[].characterId` 引用敌方接口。

每个角色/技能/效果记录必须包含可追溯字段：

```json
{
  "source": "client-config-or-handwritten",
  "source_version": "4.1.0/180",
  "evidence": ["outputs/37/...", "original/..."],
  "verification": "verified | observed | hypothesis | custom",
  "notes": "..."
}
```

`verified` 只能用于有客户端证据且与原游戏对照通过的内容；新增自定义角色/机制至少标为 `custom`，不得伪装成官方规则。

### 4.2 美术资产

- 当前运行时：每个角色/敌方/关卡在自己的 `art.resources` 中声明 `root`、`files[]`（路径/字节数/SHA-256）与 `assets[]`（Spine/Image），文件放在 `app/resources/interfaces/characters|stages/<独立目录>/files/`；引擎启动时逐一读取并校验。完整交付规则见 `docs/HANDOFF_INTERFACE_ART_CONTENT.md`。
- 不修改 `original/`；原始提取/制作资料保留在 `extracted/`、`outputs/`，由资源/内容对话按接口整理为运行时副本，不在客户端或 MuMu 安装目录写文件。
- 新角色/敌人/关卡必须自带美术，不能只引用原版或其他接口的 assetId；每个接口使用唯一、互不重叠的资源目录。
- 资源均通过相对本地路径引用；打包产物不得包含远程 URL。
- Resource Pack v0.1（`app/resources/art/`、`app/resources/custom/`、`installed-packs.json`）仅作为制作/暂存或兼容格式，当前 `installed-packs.json` 的 `packs` 为空；接口运行时不再依赖它。旧查看器关于 `_bloom`/OBJ/特效包的限制仅作历史参考，当前接口美术仍只接受 Spine 与图片。

## 5. 对话拆分与职责

建议拆成 **1 个统筹/取证对话 + 2 个开发对话**，同一工作区、同一仓库、互不重叠的文件所有权。

### A. 本聊天：架构统筹、可行性与取证/资产管线

负责：

- 架构决策、分工调整、交接文档和维护本文件；
- 原客户端版本/资产/规则证据采集，维护 `STATUS.md`、`reports/`、`outputs/` 与 `original/` 研究快照；
- 资产提取、规则证据归档、与开发对话核对阻塞问题；
- 不直接承担 `app/` 的日常功能实现（除非维护者明确要求）。

### B. Windows 复刻实现对话

负责目录：

- `app/`（VS 解决方案、C++ 核心、CLI、测试、WebView2 宿主、构建脚本）；
- `viewer/` 向 `app/web/` 的迁移/集成；
- 应用包装、性能基准、无头测试和发布脚本。

不负责：

- 修改 `data/` 中官方/自定义内容的口径（内容对话负责）；但可以定义/修改数据模式与校验器，并在 `docs/INTERFACE_CHANGES.md` 记录接口变更。

首轮任务：

1. 创建 `app/Reverse1999Local.sln` 与上述项目骨架，确保 Debug/Release x64 可编译；
2. 写最小 JSON 数据模型和校验器（角色、技能、敌人、关卡、场景）；
3. 实现确定性战斗内核最小闭环（固定种子、动作序列、事件流、CLI JSONL、失败测试）；
4. 将 `viewer/` 的 Spine 加载/控制代码整理为 `app/web/` 表现原型，并加 Win32+WebView2 宿主加载本地资源（不启动外部服务器）；
5. 在 `app/README.md` 写明 VS 打开、F5、MSBuild 构建、CLI 运行、测试与已知限制。

### C. 新角色 / 敌对单位 / 内容对话

负责目录：

- `app/data/characters|stages/` 的接口 JSON 内容、`app/resources/interfaces/characters|stages/` 的接口美术资源、`docs/content/` 内容说明；
- 基于 `outputs/37/` 与 `original/` 做规则/数值证据整理；
- 内容断言测试（可由实现对话提供校验器后调用）；
- 新关卡、新角色、新敌人、新机制的本地定义，全部带 verification 标记。

不负责：

- 不改 `app/src/` C++ 内核、`.sln`/`.vcxproj` 或构建脚本；
- 不改 `original/` 与 `extracted/37/art/` 原始导出；新资产只进各自接口的 `art.resources.root` 目录，不能借用原版或其他接口的美术；
- 如需要新内核能力，在 `docs/requests/` 写明确接口需求与验收用例，交由实现对话实现。
- 角色/敌方/关卡与美术的整理格式、正式落点、SHA-256 清单和交付前校验，以 `docs/HANDOFF_INTERFACE_ART_CONTENT.md` 为准。

首轮任务：

1. 为角色 37 做一份“可从客户端配置确认”的数据草稿，按内容类型分类，不推定未验证机制；
2. 设计一个最小原创敌人/关卡/自定义角色的数据模板和资源绑定；
3. 建立内容清单/证据链接，运行数据校验器并报告未决问题；
4. 与实现对话约定数据 schema 的变更流程，避免直接修改内核代码。

### 协作规则

- 两个开发对话必须先读：`AGENTS.md`、`README.md`、`STATUS.md`、本文件。
- 实现对话写 `docs/status/windows-implementation.md`；内容对话写 `docs/status/content.md`。顶层 `STATUS.md` 由统筹对话定期汇总，避免并发修改冲突。
- 不自动 `git commit`/push；维护者确认后先建立仓库基线。并行开发前由维护者建立分支/工作副本（worktree），至少保证两个对话不同时构建同一输出目录。
- 不修改 `original/`，不采集账号/凭据/私人目录；不自动发布客户端资源或创建远程仓库/定时任务。
- 每个机制/数值变化必须带来源、客户端证据、验证状态；不得把演示模拟或未校验反编译结果当作真实游戏规则。

## 6. 里程碑与验收

### M0：工程基线（实现对话）

- `.sln` 可在 VS2022 打开，Debug/Release x64 构建通过；
- 解决方案内至少存在可运行的 CLI 和测试程序；
- 用户无需手动配置 PATH 即可按 `app/README.md` 构建。

### M1：确定性内核

- 能加载最小角色/敌人/关卡/场景 JSON；
- 固定种子 + 动作序列重复运行产生相同事件流；
- CLI 输出 JSONL，非零退出码表示失败；
- 至少覆盖“回合推进、行动选择、伤害/治疗、状态持续、死亡/胜负”的最小规则测试；
- 所有未确认数值/规则都标为 `hypothesis` 或 `custom`，不进入官方规则断言。

### M2：Windows 表现层集成

- `re1999_win` 在 Windows 10/11 x64 上离线启动；
- 通过 WebView2 显示角色 37，能换形态、切换动作、接收内核状态；
- 无外部网络依赖、无本地 HTTP 服务器仍需常驻；
- 画面与现有 `viewer/` 截图基线一致；WebView2 测试/日志可复现。

### M3：角色 37 垂直切片

- 单关卡 + 角色 37 + 至少一个敌人 + 少量技能；
- 应用内可完成选择目标、出牌/行动、回合推进、胜负结算；
- 输出逐步事件日志，与原始游戏观测逐项核对，记录差异；
- 性能基准：Windows PC、1920×1080、目标 60 FPS（记录机器/驱动/配置，不承诺所有机器）。

### M4：内容扩展

- 新敌人、关卡、自定义角色和新机制可由内容对话仅通过数据与资源接入；
- 数据校验器可阻止缺失资产、重复 ID、无来源的 verified 规则；
- 特效/视觉提升（bloom、shader、演出）另行排期，不阻塞内核验证。

## 7. 风险与待定项

1. **规则权威边界未定**：需要先检查 `FightRpc` 调用、`FightController` 执行顺序、`FightWorkCompareServerEntityData` 调用点，判断“客户端模拟 + 服务器抽检”还是“服务器权威、客户端回放/预测”。这决定内核复刻的风险与验证方式。
2. **美术完全一致成本高**：Spine 骨架/贴图已高保真，但 Shader、Bloom、后处理、特效 prefab、时间线与镜头尚未还原。
3. **反编译语义风险**：3698 份 Lua 无异常/无诊断不等于语义等同于原程序；任何规则须做行为对照。
4. **性能边界**：当前未做多角色/全屏特效基准；WebView2 或 WebGL 若成为瓶颈，可保留 C++ 内核、替换原生渲染层。
5. **分发与依赖**：WebView2 Runtime、Spine 运行时/许可证、第三方库版本需在发布前固定并记录；不自动发布任何客户端资源。

## 8. 给新对话的启动提示

### 给 Windows 实现对话

> 阅读 `D:\Codex Programes\Reverse1999-Research\docs\HANDOFF_WINDOWS.md`、`AGENTS.md`、`README.md`、`STATUS.md`。你是 Windows 实现对话，拥有 `app/` 与 `viewer/` 集成代码；内容对话拥有 `app/data/`、`app/resources/custom/`。先完成 M0/M1：建立 VS2022 x64 `.sln`、`re1999_engine` 静态库、`re1999_cli`、`re1999_tests`，实现最小 JSON 场景加载与确定性战斗闭环，再把 `viewer/` 的 Spine 表现接入 WebView2 宿主。不要修改原始快照或抢先推定未验证官方规则。

### 给内容/角色/敌人对话

> 阅读 `D:\Codex Programes\Reverse1999-Research\docs\HANDOFF_WINDOWS.md`、`AGENTS.md`、`README.md`、`STATUS.md`。你是内容对话，负责 `app/data/`、`app/resources/custom/`、`docs/content/`；不改 `app/src/` 内核或 `.sln`。先整理角色 37 有证据支持的配置数据草稿，设计一个原创敌人/关卡/自定义角色模板与资产绑定，所有记录标注 `verified/observed/hypothesis/custom` 与来源。需要新内核能力请在 `docs/requests/` 提需求，不直接改实现对话文件。
