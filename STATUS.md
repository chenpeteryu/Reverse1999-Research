## R137 资源按钮与术阵

- app/extensions/{blood,eye,glow}/hud.json、app/web/js/battle-hud.js 和 app/web/css/battle-hud.css 接入三个资源按钮、术阵循环和退场生命周期。
- app/src/engine/src/engine.cpp 修复直接布阵只读首槽，app/src/tests/main.cpp 与 scripts/test_package_logic.py 回归技能映射、按钮与三级电场。
- scripts/install_resource_buttons.py、scripts/install_field_clips.py 校验和安装本地素材，.gitignore 排除本地素材。项目说明、接口说明及角色机制开发入口链接 docs/R137_资源按钮与术阵特效交接.md，记录缺失资源、角色触发和测试范围。

## R136 目标、驱散、战斗 HUD 与扩展接口

- app/src/engine/include/re1999/battle_session.hpp、app/src/engine/src/battle_session.cpp 接入逐牌合法性检查、无目标跳过、即兴咒语展示数据，移除替补固定激情。
- app/src/engine/src/engine.cpp、stage10805.cpp 加载技能目标策略及关卡扩展请求，执行定数群攻、弹射和友方单选。移除首发固定激情。角色最终目标类型由角色侧核对。
- app/src/engine/include/re1999/mechanics/ 下 buffs.hpp 处理重施和图标信息，resources.hpp 分离盾值和时间、传递驱散标记并移除入场赠送，recipes.hpp 处理扩展优先级及移盾限制。
- app/web/index.html 引入 js/battle-hud.js 和 css/battle-hud.css。app/web/js/app.js 每牌保存独立目标，展示友方弹窗、状态图标、术阵、模块和即兴咒语。仅提交本轮更改，保留既有本地演出改动。
- scripts/install_buff_icons.py 从本地交接包装入 resources/buff-ui。app/src/tests/main.cpp、battle_session_tests.cpp 与 scripts/test_package_logic.py 验证规则、界面和未启用启示时的反例。引擎及四组隔离后台测试通过。正式 Reverse1999-App 同步主程序、四个 Web 文件、图标目录与新增说明，单/双/145 角色加载通过。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 链接 docs/R136_目标与战斗HUD交接.md。STATUS.md 和 docs/ENGINEERING_LOG.md 记录范围。本地 work/R136-Mechanism-Delta.zip 含逐技能待核表。图标、配置映射、截图和运行包不上传。

## R135（三种 Buff 叠加规则与事件计时）

- app/src/engine/include/re1999/mechanics/buffs.hpp 实现共享层、封顶刷新、按事件调整时长，移除 extend。status.hpp 防止合计溢出。recipes.hpp 增加 buffStacks，调整条件、复制、部分消耗与按层结算。
- app/src/engine/include/re1999/combat_math.hpp 与 app/src/engine/src/stage10805.cpp 按层数计算属性，区分行动与自然时钟。app/src/engine/src/engine.cpp 注册层数、次数和时间事件。
- app/src/tests/main.cpp 与 scripts/test_package_logic.py 验证独立到期、计数、封顶、清零、时钟和脚本。引擎、隔离后台和正式程序加载回归通过。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md、docs/R103_BUFFS.md、docs/R134_Buff接口与M5交接.md 指向 docs/R135_Buff层数与特殊计时.md。STATUS.md 和 docs/ENGINEERING_LOG.md 记录本次范围。
- 正式 Reverse1999-App 同步 re1999_win.exe、R134 与 R135 Buff 说明。work/R135-Buff-Delta.zip 供角色侧 M5 隔离迁移。未改角色或美术。

## R134 Buff M1–M4

- app/src/engine/include/re1999/mechanics/status.hpp 统一标签、筛选、实例与层数视图。buffs.hpp、resources.hpp、armament.hpp 接入状态标签、护盾和弹药；poison.hpp 将主动结算交给通用入口。
- app/src/engine/include/re1999/engine.hpp、app/src/engine/src/engine.cpp 注册 resources/interfaces/buffs/buff_<id>/definition.json 和可选脚本。mechanics/recipes.hpp 接入标签选择、排名、来源、增删转换、数据效果与实例 Lua 状态。app/src/engine/src/stage10805.cpp 派发事件并结算主动效果。
- app/src/tests/main.cpp 和 scripts/test_package_logic.py 覆盖原生与注册状态、多标签、独立脚本和跨版本结算，后者兼容 WebView2 异步清理。隔离排名验证 48 个序列 168 次。旧状态池由统一视图适配，未双写。未更换候选角色。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 指向 docs/R134_Buff接口与M5交接.md。M5 角色规则迁移、兼容和全量回归留给角色 Agent。

## R133 中毒本源持续伤害

- app/src/engine/include/re1999/mechanics/poison.hpp 维护实例、选取、传播、消耗和转换。buffs.hpp 复用异常状态免疫及净化。recipes.hpp 提供操作、目标数条件和 Lua 数量查询。
- app/src/engine/src/stage10805.cpp 将主动结算和自然回合末结算接入本源周期伤害，保留原始来源。app/src/tests/main.cpp 覆盖跨来源、退场、倍率和期限。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 指向 docs/R133_中毒接口.md。正式版仅同步程序和接口文档。引擎回归、隔离 72 条高生命序列和状态专项通过。未安装候选或上传资源。

## R132 稳态本源与生命流失纠正

- app/src/engine/src/stage10805.cpp 移除阵营转换。hpLoss 对全场逐目标计算，保留数值、上限和可选保底。stableGenesis 及同类追加段以固定值进入通用伤害流程，正常吸盾。采用用户指定规则，未验证原版服务器回包。
- app/web/stats/stats.js 与 docs/R131_扣血弹药与术阵接口.md 修正旧分类和接入说明。app/src/tests/main.cpp 加入无盾、部分吸收、完全吸收与敌方生命流失组合回归。
- 隔离复现的 36 个全场扣血场景均满足队友与施法者判定，108 次敌方扣血符合上限，18 个坚固场景通过。候选包未安装。

## R131 主线结算与接口

- app/src/engine/src/stage10805.cpp 负责按阵营分流直接扣血、技能指定下限、薪血、术阵逐级替换、弹药触发和受治疗通知。battle_session.cpp 在回合末仪式优先选择带标记的合法目标。
- app/src/engine/include/re1999/mechanics/armament.hpp 新增按实体记录的弹药库存。recipes.hpp 扩充上述配置与回调、原生坚固和其他队友激情。buffs.hpp 开放固定面板加值。
- app/src/engine/include/re1999/battle_statistics.hpp 与 app/src/engine/src/battle_statistics.cpp 累计实际生命下降。app/web/stats/index.html、stats.js 更新统计说明与中文分类。
- app/src/tests/main.cpp 增加扣血致死、可选保底、分段、承伤、坚固、弹药、激情和术阵测试。项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 指向 docs/R131_扣血弹药与术阵接口.md。
- Release 引擎及后台扩展测试通过。隔离迁移测试 36 条生命下限、18 条坚固通过。正式目录只同步程序、统计页面两文件与接口文档。未安装角色候选。详细边界见接口文档。

## R130 历批主线请求合并

- app/src/engine/include/re1999/battle_session.hpp 与 src/battle_session.cpp 增加回合末行动恢复点，防止重复结算。
- app/src/engine/src/stage10805.cpp 统一动态激情、分段攻击、生命与实扣通知、退场和伤害追踪。
- app/src/engine/include/re1999/mechanics/recipes.hpp、resources.hpp、buffs.hpp、glow.hpp 提供队伍转移、护盾、持续状态、免疫和分单位容量。
- app/src/tests/main.cpp、battle_session_tests.cpp 与 scripts/test_package_logic.py 增加核心及后台测试。正式版仅更新 exe 和接口回执。核心和后台通过，单人、双人及 145 人加载通过。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 链接 docs/R130_主线接口与历批回执.md，按批列出覆盖范围和剩余工作。未安装角色候选包。

## R129 第七批通用事件与燃烧解耦

- app/src/engine/include/re1999/mechanics/glow.hpp 分离层数写入和余晖观察。recipes.hpp 增加规则信号、原位时长调整、单位状态与命中字段。app/src/engine/src/stage10805.cpp 传递来源面板、攻击前时点、队友命中及实际资源变化。
- app/src/tests/main.cpp 检查双向燃烧和溢出。scripts/test_package_logic.py 验证前后命中、原位延长及通知。核心和后台通过。正式目录只更新 exe 与接口说明，未安装候选。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 链接 docs/R129_燃烧与队友事件.md。复跑 W7 观察器 150 组并补测无余晖 36 组，具体覆盖范围见回执。角色算法、原版证据和前六批其他缺口未合并。

## R128 倍率与取值来源

- app/src/engine/include/re1999/mechanics/recipes.hpp 集中校验 basis 与 formula，区分自己与目标，支持混合系数、个人盾和共享盾上限独立引用，脚本试算复用同一取值器。
- app/src/engine/src/stage10805.cpp 提供包含临时修正的实际属性，对每个目标分别计算主段与附加段输入，复用到治疗、生命损失、吸血和本源伤害。行动结束清理取值声明。
- app/src/tests/main.cpp 检查小数生命、双防、护盾上限和非法来源。scripts/test_package_logic.py 在隔离环境比较同一防御面板的两种护盾倍率，验证战后无规则残留。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 链接 docs/R128_倍率与取值来源.md。docs/examples/R128/mechanics.example.json 为独立示例。正式目录更新 exe 和增量说明，未改角色包或共享机制配置。

## R127 方案 1 通用机制增量

按 work/R120-Mechanisms/R125-classification/方案1通用机制.csv 的 20 类复核。R126 SDK 保留，方案 2、3 的包和角色内容留给角色 Agent。

- app/src/engine/include/re1999/mechanics/recipes.hpp 增加比较、事件筛选、状态消耗、可重放池、转换、位移、对象槽、行动标签、附加行动费用与分支复制，修正不同信号计数互相占用。
- app/src/engine/src/stage10805.cpp 接入分段倍率、临时属性清理、仪式准入、队友通知、均分、塑造版本、退场清理和统一施法。避免特殊仪式绕开 cast。与 app/src/engine/include/re1999/mechanics/glow.hpp 一同按有效新增层保留持续伤害归属。余晖累计公式不变。
- app/src/tests/main.cpp 和 scripts/test_package_logic.py 负责核心回归与后台隔离对局。额外测试护盾仅存在于测试副本。
- 项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 链接 docs/R127_方案1通用机制增量.md 及 docs/examples/R127/ 示例。正式目录仅发布 exe 与新说明，角色包、共享包及美术不变。

## R126 共享扩展和按需角色脚本

- app/src/engine/include/re1999 下 engine.hpp、extensions.hpp、mechanics/registry.hpp、mechanics/recipes.hpp 与 src/engine.cpp 负责目录发现、入场依赖互斥、脚本分发和操作校验。
- package_logic.hpp、src/package_logic.cpp、re1999_engine.vcxproj 与 app/third_party/lua、README.md 接入受限 Lua。scripts/publish_local_app.py 同步许可。
- src/stage10805.cpp 与 src/battle_session.cpp 接通目标传递、选牌暂停和恢复。普通追击继续走原队列。
- scripts/test_package_logic.py 隔离回归通过，核心与内容测试通过。正式目录仅更新 exe、Lua 许可与接口文档，后台加载 1、2、145 人通过。
- docs/R126_扩展与角色脚本接口.md、docs/examples/R126、项目说明、接口说明和角色机制开发入口为交接依据。未安装示例角色机制。

## R123 护盾显示

app/web/js/app.js 统一初始、实战和回放的生命与护盾比例，使用战斗实体的 shieldValue。app/web/css/style.css 绘制绿色生命、白色护盾和随角色移动的护盾光效，按实际高度向上排列信息。scripts/test_shield_hud.py 通过隔离包验证实战、极值与破盾状态，未改战斗结算或角色包。

## R122 后台自动化启动

win_host/main.cpp 和 startup.hpp 让加载与主窗口首次显示时置底且不激活，重复启动不唤起已有实例。statistics_window.hpp 避免后台统计页抢焦点。app/tools 下两个 UI 回归入口及 scripts/test_character_filter.py、test_saved_formations.py 默认传 --background。test_background_launch.py 检查焦点、尺寸、重复启动、定向抓图，test_extension_panels.py 改截取统计 WebView。AGENTS.md、项目说明.md 和正式版使用说明记录默认流程。正式版仅更新 exe 和使用说明。未模拟用户真实点击任务栏。

## R121 主程序通用扩展

- engine.cpp、stage10805.cpp、battle_session.hpp/.cpp 处理结构化伤害、零阶起始牌、独立槽、资源、投影、事件及效果队列，web/js/app.js 展示独立槽和相同长度的锁牌预览。
- mechanics/recipes.hpp、buffs.hpp、resources.hpp、field.hpp 管理规则、特征、共享盾和对象。bindings.hpp、eureka.hpp、inspiration.hpp 与 extensions/combat-bindings.json 把分阶值交给表配置。
- app/src/tests/main.cpp 添加合成角色和生命周期回归。scripts/test_saved_formations.py、test_character_filter.py、test_extension_roster.py 覆盖锁牌、撤销与逐包入场，使用独立端口。项目说明.md、docs/接口说明.md、docs/角色机制开发入口.md 指向 docs/R121_接口说明.md 和 docs/R121_待补资料.md。
- 未安装候选包，未改角色资源。正式发布只同步 Release 主程序、公共绑定、主界面脚本及两份 R121 说明。角色专属配置与样本由用户分派。

## 满级面板、扩展入场和编队存档

统一角色载入，按敌我站位顺序处理被动请求和互斥。编队独立存盘，等级固定为角色上限。文件、原因、验收入口与本机包边界见 docs/主线接入记录.md。角色制作先读 docs/角色机制开发入口.md。

## 命令行只按角色包编号选择

- app/src/win_host/main.cpp 删除 37 到 3066 的映射，修正示例。docs/正式版使用说明.md 和正式版使用说明同步。仅更新正式版程序和说明。
- scripts/test_character_filter.py 验证 37、6、character.37 都返回错误，3066 与 3053 组合可开战，默认 145 人。全量引擎测试通过。
- docs/正式版硬编码检查.md 区分通用流程特例、专属技能和协议常量，其余运行逻辑未改。

## 正式版按编号加载角色

- app/src/engine/include/re1999/engine.hpp 和 app/src/engine/src/engine.cpp 在读取角色包前筛选，保留敌人与关卡。app/src/win_host/main.cpp 解析 --characters 并将带参数启动的错误写入 stderr，返回非零退出码。
- app/run.cmd 和 scripts/publish_local_app.py 保留调用方的标准流和退出码，正式版同步使用说明。项目说明.md 指向 docs/正式版使用说明.md。
- scripts/test_character_filter.py 在正式版验证单角色、合并去重、无参数全量、格式错误及缺失编号。两组筛选均可进入战斗，默认 145 个角色。全量引擎测试通过。

## 律的调校与独立运行版

- [项目说明](项目说明.md) · [接口说明](docs/接口说明.md) · [调校证据与约定](docs/TUNING.md)。正式运行目录 D:/Codex Programes/Reverse1999-App。研发目录保留。
- app/src/engine/include/re1999/ 下 mechanics/tuning.hpp 与 battle_session.hpp 定义独立司辰余额、技能和规则入口。app/src/engine/src/ 下 battle_session.cpp 负责预览和原子提交，local_match.cpp 返回预览值，stage10805.cpp 处理初始化、回合恢复、万能升阶与同阶转换。
- app/web/index.html、css/style.css、js/app.js 接入选牌阶段控制面板。scripts/publish_local_app.py 独立发布，scripts/test_branch_copy_ui.py 增加正式版测试。Release 全量引擎测试及独立窗口两种调校测试通过。原服特殊牌和时序仍待核验。

## 未提交手牌合并预览

- app/src/engine/include/re1999/battle_session.hpp、app/src/engine/src/battle_session.cpp、app/src/engine/src/local_match.cpp 将草稿副本的合并结果通过 local_preview 的 draft.hand 返回。正式战斗状态保持原样。
- app/web/js/app.js 仅采纳当前版本及操作序列匹配的预览，保留每次合并后的牌序供后续选牌和移动使用。预览在途时暂停新增操作，撤销仍清空整组。
- scripts/test_branch_copy_ui.py --merge 在独立窗口验证一阶 ABA 选走 B、继续出二阶 A、正式手牌未变及整组撤销。Release 和引擎全测通过。
- 未接入诺谛卡生祭吟诵。R116 lock_buffs.json 的特征 1006 与 FightViewHandCardItemLock.lua 支持按持有者禁牌。后续需核对预选模拟生效时机，将状态接入角色规则、选牌校验和执行期控制。

## 战斗初始化与阵营数据统一

- app/src/engine/include/re1999/battle_session.hpp、app/src/engine/src/battle_session.cpp、local_match.cpp 在首次有效 Start 事务中调用一次 Initialize，向界面公开 initialized。同批替补就位后分发入场。app/src/engine/src/stage10805.cpp、mechanics/recipes.hpp、registry.hpp 分离 initialize、entry、roundStart。首发先准备双方属性，替补不重复建局。初始护盾按 R114 PART2 首轮 4→3。
- app/web/js/app.js 通过 entityId 登记在场实体和占位单位，projection.js 按施法者 team 选 side 成员后计算位置，presentation.js 消除从 HUD 样式推断阵营。纳入 R117 side 绑定必要代码，其他并行演出修改未提交。审查本地建局、目标、队伍来源与补位，未发现其他以屏幕坐标或编号前缀判断敌我的路径。
- app/src/tests/main.cpp、scripts/test_branch_copy_ui.py、scripts/test_vfx_bindings.cjs 覆盖初始化不重入、首轮护盾、次回合、镜头越线、同阵营占位和分身排除。Release、session-only、完整引擎内容与工作区独立窗口通过。单独校验暂存 JS 语法与绑定测试通过，未逐角色验收全部演出。
- docs/CURRENT_BATTLE_FLOW.md 和 docs/extensions/MAINLINE_SCOPE.md 同步流程、入口和扩展规则。

## 当前战斗流程核对

- docs/CURRENT_BATTLE_FLOW.md 整理建局与回合循环、整牌和行动区、阵营与特效定位三张图。核对主线 94928cd 与本机 R117 交接工作区，区分已实现流程和阵营定位建议。未改运行逻辑。

## R117 全局我方入场激情与特效绑定审查

- app/src/engine/include/re1999/mechanics/resources.hpp 的 Moxie::allyEntryBonus 设置为 2，按实体记录，沿用 Gain 的上限及溢出规则。app/src/engine/src/stage10805.cpp 在首轮发牌前叠加角色被动，battle_session.cpp 在替补实际补位时即时发放，后续回合不重复。仅本地模拟，不改回放。
- app/src/tests/main.cpp、app/src/tests/battle_session_tests.cpp 和 scripts/test_branch_copy_ui.py 核验首发、替补、敌方、激情上限和仪式发牌。Release、session-only、完整引擎内容测试和窗口通过。37 入场为 2，测试角色自带 5 点时达到 7，消耗 6 后下轮为 1。
- 核对 docs/R117_VFX_BINDINGS_HANDOFF.md 与八包。101 项中 80 个显式绑定 ID 全部存在，25 个 screen 为近似，另有 3 项多挂点未解析。side 以屏幕左右判断阵营存在越线风险。JS 语法和 scripts/test_vfx_bindings.cjs 通过，未逐项演出验收，不合并特效 agent 在途改动。

## R117 卡面类型底纹修正

- scripts/install_card_art.py 增装默认 672800 的 bg_sx.png，app/web/css/style.css 用原图透明轮廓代替矩形黑底。依据 R116 prefab-trees/fightcarditem.json 的 lv1/image 和用户露西截图。仅本地安装图片。
- 1280×580 独立窗口验证手牌、选牌槽和结算队列，类型图底色透明并载入底纹，队列 3→2→1→0。截图见 work/vfx-scale-audit/hand/01_action.png。

## R117 手牌组合与结算队列

- app/src/engine/src/battle_session.cpp 在提交、分段结算和追加后同步 mechanics.actionArea。actions 保留当前一方的行动记录，pending 为按结算顺序排列的未完成索引，包含当前牌。移动在提交时结算，不占执行队列。app/src/tests/battle_session_tests.cpp 验证首段不移除和受控只移除当前牌。
- app/web/index.html、app/web/js/app.js、app/web/css/style.css 在选牌时显示上方槽，提交成功后隐藏手牌和上方槽，原位显示只读行动区。演出结束后才应用下一快照。scripts/install_card_art.py 补装默认 672800 亮星、暗星和卡背，使用原始类型 PNG 加纯黑背景，普通牌按阶数显示星星，仪式无普通星级。
- 依据为 R116 fightcarditem.json 的 160×250 卡框、168×56 tagIcon、FightViewCardItem.lua refreshTag/refreshStar、用户露西录像 7.7s 与 8.4–11s、37-preview.mp4 46s。显示比例按录像适配，非完整动效还原。
- scripts/test_branch_copy_ui.py 增加提交隐藏与分支队列断言。Release 构建、session-only、完整引擎内容、独立窗口通过。work/vfx-scale-audit/hand/probe-log.json 记录 1280×580 正式版 3→2→1→0 和下回合恢复。保留运行中的旧程序为构建目录 re1999_win.prequeue.exe，重启 app/run.cmd 使用新版。

## R117 手牌图案、技能类型与控制标识

- scripts/install_card_art.py 从 R116 本地 ZIP 生成 app/resources/card-ui/index.json 与 418 张 PNG（406 图标、4 框、8 个引用标签），覆盖 946 个技能，缺图保留文字。仅本地安装。
- app/web/js/app.js、app/web/css/style.css 接入手牌与行动区、分支与复制选择，按技能和牌实例显示类型、阶级、附魔、预备、费用及控制。修复封锁首尾例外、分维预览合并及升阶预备标记。
- app/src/engine/include/re1999/battle_rules.hpp、app/src/engine/src/battle_rules.cpp 和 engine.cpp 传递 effectTag。mechanics/buffs.hpp 和 local_rules.cpp 启用缴械、缄默、封印，按技能类型拦截，不再因普通牌遇到封印抛错。
- app/src/tests/battle_session_tests.cpp、main.cpp 和 scripts/test_branch_copy_ui.py 增加规则与窗口断言。Release、session-only、全量引擎与内容、分支复制窗口回归通过。正式角色截图 work/vfx-scale-audit/hand/01_action.png。docs/R117_VFX_AGENT_HANDOFF.md 追加未覆盖卡牌、类型变体、未命名附魔和动画交接，未逐张实机验收。

## R117 入场属性去重、通用特效接口和手牌资源核验

- app/src/engine/src/engine.cpp 统一角色规则读取并登记基础包被动。stage10805.cpp 将 37 暴击和暴伤、6 伤害的旧值改为按被动和属性缺项兼容，攻击时只另算塑造差额。仅在本地 app/resources/interfaces/characters/character_3066 和 character_3079 的 mechanics.json 安装三项永久不可驱散规则，未批量合并。
- app/src/tests/main.cpp 检查两回合属性只计一次，持续和梁月测试按状态及目标断言。Release、session-only 和完整引擎内容测试通过。
- app/web/js/projection.js 与 app/web/js/app.js 新增通用 root、bone、screen 定位。scripts/install_r117_calibration.py 保留包内绑定，移除指定角色配置生成。scripts/test_vfx_bindings.cjs 与 JS 语法及本地安装核验通过。未对单角色特效作调整，尚无逐角色实机验收。
- docs/R117_VFX_AGENT_HANDOFF.md 交接特效缺项、配置与 R116 手牌索引。946 行对应 406 图标，类型图集 18 项。仅核验，不上传资源。

## R117 美术接入与全屏适配

- scripts/install_r117_calibration.py 从项目根目录运行，核对 work/R117-All-VFX-Handoff-v1.zip 的 9792 个 runtime 文件（JSON 按内容、PNG 按字节）。app/resources/interfaces/characters/character_{3053,3066,3079,3083,3127,3134,3139,3158}/camera.json 前四份补装，全部补入 vfxOrthoSize 标定，共 40 项。保留原 runtime.fragment.json 和帧。资源仅本地。
- app/web/js/projection.js 按绑定读取标定并传递投影点高度，presentation.js 保存世界高度，app.js 按投影高度和烘焙正交尺寸计算宽度。vfxRootWidthVh 可选固定宽度并对齐角色脚底。未配置镜头的包沿用旧标定。
- 三份 JS 语法检查通过。work/vfx-scale-audit/r117/probe-log.json 独立窗口 1280×720 验证 37 unique.01，2170ms 原审计 298.46vh，原始镜头实测约 428.5vh，适配后 149.72vh。矩阵在该帧投影约 71.93%，与审计 25.50% 不符。固定宽度为临时措施，非完整动态还原。special1 跟随、其余角色逐帧验收和 4 个阻塞素材仍待处理。

## R114 通用被动条件和次数隔离

- app/src/engine/include/re1999/mechanics/recipes.hpp 增加组合条件、状态实例与来源筛选、资源门槛和绑定校验，修复无资源名的规则误共享回合额度，保留显式共享。
- app/src/tests/main.cpp 用无关编号验证条件失败保留额度、独立与共享次数和跨回合重置。docs/extensions/MAINLINE_SCOPE.md 记录字段与示例，更新本机 work/R114-Local-Rules.zip 并验证 CRC。
- Release 构建、session-only、完整引擎与内容测试、scripts/test_branch_copy_ui.py 独立窗口通过。引擎未引用四角色编号或玛尔纱名称。无资源提交，灵感耐受度未开发。

## 技能分支选择与复合选牌回归

- app/src/engine/src/engine.cpp 绑定同角色同阶备选技能、校验费用并向界面提供列表。battle_rules.cpp 与 app/src/engine/include/re1999/battle_rules.hpp 保存可选编号，battle_replay.cpp 校验原牌、锁定分支并保留复制快照，stage10805.cpp 排除随机抽分支。app/web/js/app.js 新增分支选择、目标和行动槽展示。
- app/src/tests/main.cpp 覆盖灰调蓝三阶六个有效选择和非法选择。scripts/test_branch_copy_ui.py 从临时角色包验证开局行动、双仪式、分支、选牌、费用和跨回合附魔副本。Release 全量与窗口回归通过。docs/extensions/MAINLINE_SCOPE.md 记录配置边界，已刷新本地规则 ZIP。

## R114 / R116 普通牌选择、分维与逐段伤害

- app/src/engine/include/re1999/ 的 battle_rules.hpp、battle_session.hpp 和 app/src/engine/src/ 的 battle_replay.cpp、battle_session.cpp 保存并验证所选手牌、分段扣血与击杀归属。engine.cpp、app/web/js/app.js 传递选择要求、选择普通牌并展示分维费用。
- mechanics/recipes.hpp 支持生成多张附魔牌、次回合行动点和伤害条件。buffs.hpp 增加反弹，glow.hpp 保留施加技能，interface.hpp 和 purification.hpp 区分伤害种类。stage10805.cpp 统一结算并限制分维激情收益。角色 3139 的 mechanics.json 与 work/R114-Local-Rules.zip 仅保留本地。
- app/src/tests/main.cpp 验证 3139 接口、复制牌费用和反弹归属。Release 完整回归与独立窗口通过，临时包二阶牌复制三份、附魔 10010、次回合 3 AP。docs/extensions/MAINLINE_SCOPE.md 和 docs/R114_RUNTIME_PROGRESS.md 更正原表缺件记录及接口边界。

## 可变仪式费用、选牌前行动和按条件复制

- app/src/engine/src/engine.cpp 校验 local-v1 仪式费用和上限，stage10805.cpp 统一发牌、选牌预留、扣费和敌方候选。app/web/js/app.js 按实际容量绘制激情，按实例字段显示护盾、储存和次数。
- app/src/engine/include/re1999/ 的 battle_rules.hpp、battle_session.hpp 及 app/src/engine/src/ 同名 cpp 保留打出时的卡牌快照并处理选牌前行动。mechanics/recipes.hpp 增加条件、邻接复制与保留选项。docs/extensions/MAINLINE_SCOPE.md 补接口，更新本地规则 ZIP。
- app/src/tests/main.cpp、battle_session_tests.cpp 增加多仪式、双重预支、相邻复制、开局行动与受控取消验证。Release 全量通过。独立窗口临时角色三组普通牌、两仪式、上限 7，自动行动命中 100，费用 6 的仪式使用后次回合剩 1。临时包已清理。

## R114 四角色美术与可读取规则

- app/resources/interfaces/characters 下 character_3127、character_3134、character_3139、character_3158 安装 4565 个美术文件并逐项 CRC 核验，分别添加 mechanics.json。四个规则包另存 work/R114-Local-Rules.zip。资源、规则包和解包数据不提交。
- app/src/engine/include/re1999/ 下 battle_session.hpp 与 app/src/engine/src/battle_session.cpp 新增延迟发牌、行动区、反应、分段账本及整牌击杀。mechanics/ 下 buffs.hpp 支持次数和按种类净化，resources.hpp 处理护盾与激情，recipes.hpp 解释规则，glow.hpp 与 registry.hpp 改由角色声明层数和队伍来源。
- app/src/engine/src/ 下 engine.cpp 读取规则和变长技能组，battle_rules.cpp 注册可用卡，stage10805.cpp 接入事件与技能池。app/web/js/app.js 识别额外组。app/src/tests/main.cpp 和 battle_session_tests.cpp 验证换编号、消耗、净化、复制和多段击杀。docs/extensions/README.md、MAINLINE_SCOPE.md、docs/R114_RUNTIME_PROGRESS.md 记录分工。
- Release 独立会话与完整回归通过。独立窗口记录 57 项特效，37 加四名角色进入第二回合，余辉启用、五人入场盾各 1381、急救 2。未验证所有技能与特效，详见分工。灵感耐受度暂不开发。

## R114 本地状态与暴击净化

- app/src/engine/include/re1999/mechanics/ 下 buffs.hpp 增加特征查询、分类、免疫和驱散，interface.hpp 增加技能暴击与主伤害回调，registry.hpp 注册 purification.hpp 的牙仙净化模块。
- app/src/engine/src/ 下 local_rules.cpp 接通控制，stage10805.cpp 接通目标过滤、伤害通知并分类河盗状态，engine.cpp 更新技能能力标签。
- app/src/tests/main.cpp 回归控制、到期、目标、免疫和坏齿舞曲暴击分支。Release 引擎与内容测试通过。docs/R114_RUNTIME_PROGRESS.md 记录接口和未覆盖范围。

## 五人测试场 · 三目标

- 本地 app/resources/interfaces/stages/stage_test5/definition.json 复用四人场敌人。docs/STAGE_INTERFACE.md 补充五人示例。
- app/src/engine/src/engine.cpp 允许五人上阵，app/web/js/app.js 增加五人站位，app/src/engine/src/stage10805.cpp 增加五人次回合补牌上限 10（测试约定）。
- app/src/tests/main.cpp 同测四人和五人行动点、次回合补牌、百亿血量与随机目标，Release 通过。独立窗口确认八个单位和第五人选牌。

## 四人测试场 · 三目标

- docs/STAGE_INTERFACE.md 记录接口和安装示例。仅本机 app/resources/interfaces 下新增 stages/stage_test4/definition.json 与 enemies/enemy_900003/definition.json，复用河盗外观。
- app/src/engine/src/engine.cpp 放宽本地生命上限至百亿并校验 AI，app/src/engine/src/stage10805.cpp 增加随机单体普攻和禁暴击，app/web/js/app.js 补齐第四站位。
- app/src/tests/main.cpp 在安装示例时验证百亿血量、三次行动与 64 个种子的目标覆盖。Release 测试通过，独立窗口确认四名队员、三名敌人及生命显示。

## 统计窗口与特效比例修复

app/src/win_host/statistics_window.hpp 显示统计窗口并隔离旧异步回调，main.cpp 通知主页面关闭状态。app/web/js/app.js 同步按钮，角色挂载特效按投影高度和烘焙参考比例缩放，全场特效保留原规则。参考 work/37-vfx-preview/motion/build_four_char_manifest.py 的 1.2591644196221103 和 2.5/0.87，非客户端绝对比例。scripts/test_extension_panels.py 验证实际可见、三行数据和关闭重开，scripts/test_effect_scale.py 对比 37 命中特效在三个视口的比例。Release 引擎测试通过。

## r112 角色特效自动接入

四角色 44 项正式特效，牙仙二技能三阶已验证。角色目录自动读取 runtime.fragment.json，制作、交付、验证及文件记录见 docs/R112_CHARACTER_VFX.md。

## r111 开屏进度与防重复启动

app/run.cmd 选版本前显示启动信息。win_host/main.cpp、startup.hpp 提前创建窗口，后台加载并按应用根目录和 WebView 配置防重开。engine.hpp、engine.cpp 回报包序号与名称，百分比按阶段分配。web/index.html、web/js/app.js 接管最后的渲染提示。Release 引擎测试通过，独立配置复测进程启动约 0.63 秒出现窗口、5.19 秒关卡就绪，第二进程退出。计时不含脚本选版。

## r110 攻击特效目标

app/web/js/app.js 优先按实际受击人分配飞行与命中特效，修正缩放轴心，回放按步骤去重并传递受击人。scripts/runtime_vfx_420.py 和 scripts/install_presentation.py 读取本地时间线 type 6、flyType 2，给 37 和曲娘一技能三阶共 12 条绑定补充 flightMs 和 target。本地 character_3066、character_3083 的 definition.json 同步，资源不提交。当前用屏幕角色中心线性插值，未还原世界偏移。37 二技能固定终点保留原场景定位。scripts/test_vfx_targets.py 用独立窗口调试检查 12 张截图，未跑整场及回放。

## r109 卡牌结算与结束判定

用户规则。battle_session.cpp 将死亡补位与全灭判定拆开，当前牌所有段完成后处理补位，下一次行动边界先检查全灭，再处理追加行动、换边或回合末。battle_session.hpp 保存待处理的追加行动标记。battle_session_tests.cpp 验证多段首击清场、最后一张牌、补位及双方同时退场。Release 测试通过。

## r108 战斗扩展 M1～M5

已接入事件订阅、行动间扩展、清单发现与开关、独立统计和调试面板、六种机制选择。文件与测试说明见 docs/R108_EXTENSIONS.md。即时仪式未启用。

## r107 世界坐标投影接口

四人镜头引用与区间已核对，缺实际轨迹。音频：忽略。文件变更、数据约定及验证见 docs/R107_PROJECTION.md。

## r106 技能演出通道

四人 43 项特效和 98 条仪式事件已接入本地包。主程序新增演出调度和镜头适配接口。原始镜头与独立骨架仍缺。文件变更、验证及交接见 R106_PRESENTATION.md（docs 目录）。

## r105 修复启动失败

r104 仅更新 Release，旧 Debug 查找已迁移的 data/characters 和 data/stages，返回 CONTENT_EMPTY。重新构建 Debug。app/run.cmd 与 app/ui.cmd 调用 app/select-build.cmd，按各自的可执行文件修改时间选择较新的版本，平局优先 Release。两版 validate 均通过，实际启动窗口响应正常，ui.cmd state 成功。

## r104 统一接口与正式战斗入口

角色、敌人、关卡统一使用 app/resources/interfaces 下的独立包。已移除战备预览。接入、迁移、变更文件及验证见[接口指南](docs/R104_INTERFACES.md)。旧版路径仅供历史参考。

## r103 数值 BUFF 与战备预览

4.2.0 / 190 本地表 2842 条候选定义，支持同名覆盖、叠层刷新、各层计时、延时及双零永久。修正战备预览误列仪式。Release、Debug 和正式开局、预览专项验证通过。文件及边界见 docs/R103_BUFFS.md。

## r102 战斗机制模块化

基于 4.2.0 / 190 与 r101 拆分灵光、薪血、余晖、洞知、启示、术阵。Release、Debug 通过。窗口按位置选牌首次 97/98，指定 6 的攻击牌后 98/98。文件清单、接口、限制与示例见 docs/R102_MECHANICS.md。

## r101 编队塑造与战斗结算

4.2.0 / 190 本地生成 145 人五档配置，接入编队、建局、直伤和部分专属效果。Release、Debug 通过，界面 98 项通过。文件清单、生成步骤和未接入分支见 docs/R101_PORTRAY.md。

## r100 五人机制审查与灵光

新增 docs/R100_FIVE_CHARACTER_PLAN.md 和 docs/R100_EUREKA.md，记录五人 50 行基础技能与传承的缺口、触发依据、文件清单、接口及验证边界。改用实体灵光槽，修正 37 仪式与追击，接入 6 的部分效果和启示转换，按客户端布局绘制灵光条。Debug、Release 通过，窗口常规 95 项、混编 96 项通过。

## r99 特效运行时接口与制作交接

新增 scripts/runtime_vfx_420.py、scripts/test_runtime_vfx_420.py 和 docs/R99_VFX_HANDOFF.md。五角色默认技能时间线产生 60 个制作任务，牙仙仪式另有一个外部引用待核查。源文件 597 个校验通过，隔离测试标记通过 CLI 与 WebView2 回归 94 项。正式帧尚未交付，未修改正式角色资源。

# 2026-11-04 环境准备

> **r94**　[资产安装、动画映射、帧序列契约和验收](docs/R94_RUNTIME_ART.md)。145 名默认角色已安装战斗骨架、头像、半身图和立绘。原版粒子效果待烘焙。下文旧版单图限制已更新。
> **r93**　app/web/js/app.js 按顺序为每次手牌移动显示一张“移动”牌，app/web/css/style.css 显示起止位置。点击任意已选行动即撤销全部移动和出牌，恢复选择前手牌及 AP，忽略在途旧预览。提交后不能撤销。移动仍仅提交 operType=1，不生成额外技能。app/tools/local_ui_regression.py 增加混合队列及在途撤销用例。独立 Release 窗口已验证从两个槽分别撤销、预览途中撤销、连续移动两次后提交进入下一回合。

> **r92**　app/web/index.html、app/web/js/app.js 统一编队入口。“进入战斗”调用 local_start，旧预览仅保留调试调用。app/tools/local_ui_regression.py 检查单一按钮，docs/ADDONS_R91.md 同步操作说明。独立 Release 窗口验证进入 select 且有手牌。

> **r91 · 2026-12-29**　[扩展目录、模板和验收记录](docs/ADDONS_R91.md)。启动扫描 app/data/addons。当前 145 名角色中 37 保留专用规则，128 名支持部分直伤，16 名仅展示。已验证 37 和槲寄生混编进入训练场第二回合。下方单人限制为 r90 历史记录。

> **2026-12-29 · r90**　[10805 交接、证据与文件清单](docs/R90_EVIDENCE.md)。下文 r89 的工厂缺失说明仅适用于历史版本。无夹具 local_start 已支持单人 37 对河盗。local_preview 新增 draft.canSubmit，剩余 AP 未用完且有手牌时提交返回 AP_REMAINING。其他编队未开放。
>
> Debug、Release 引擎测试通过，11 组原面板种子和 1 组高生命 8 回合夹具。Debug 桌面回归 75 项通过，含无夹具首轮结束及伤害分类。日志见 work/r90-final-Debug.log、work/r90-final-Release.log 和 work/r90-ui.log。构建请串行执行，曾因重复构建 Release 占用同一 obj 而失败。

## 已验证

- 已读取关联聊天，研究目标是配置/Lua 机制分析与后续无界面模拟器。
- 项目位置：D:\Codex Programes\Reverse1999-Research。
- MuMu：D:\Program Files\Netease\MuMu，实例目录 vms\MuMuPlayer-15.0-0，ADB 127.0.0.1:16384。
- 客户端：com.shenlan.m.reverse1999.bilibili，versionName=4.0.0，versionCode=170。
- 普通 ADB 能读取 APK 和外部 ResLib；未启用 Root。
- APK 已导出（2,070,836,472 字节），ZIP 目录可正常读取，7483 项；SHA-256 见 original 下 manifest.json。
- 外部资源现场约 5.3 GB；下载完成状态未知，未导出所有美术/音频资源。
- APK 内有 24 个 assets/Android/luabytes/*.dat，另有 assets/bin/Data/Managed/Metadata/global-metadata.dat。
- 上游 re1999-tools 固定提交 b2f2d4f27c4effe6ebae8275da732f226a159e69，LuaJIT 反编译子模块 e4552fda8bece1aa7b9ca12025179eb1b11dac1e。
- Python 3.10 隔离环境，UnityPy、pycryptodome、LuaJIT 解析器导入通过；依赖见 requirements-lock.txt。
- MSVC 19.38 + CMake 4.4.4，C++20 环境程序构建成功，CTest 1/1 通过。这是环境检查，不验证游戏规则。
- Lua 包初步提取保留 9615 个文件，样本头为 LuaJIT 2；单个配置脚本反编译成功。完整 APK 有 41418 条脚本记录（包含可能重复项），本次主动停止全量提取；尚无完整批量报告。已有路径提示见 reports/lua-index.json，该索引仅覆盖较早的 4595 个样本。03_提取APK脚本.cmd 可重新全量运行并逐包保存报告。

## 继续工作

1. 资源下载完成后重新运行采集快照；需要完整资源时运行 02_导出完整资源.cmd。运行时采集不能证明所有文件来自同一个资源版本。
2. 检查 Lua 批量报告中的失败项、重复 tag 覆盖和脚本路径；对配置/战斗相关脚本建立有来源的索引。
3. 验证国服 4.0.0 的文本配置、AssetBundle、元数据格式。不能把旧版脚本的版本标注视为全格式兼容证明。
4. 优先选择单角色/单技能，整理配置与执行逻辑，保存实战输入和输出；再实现 C++ 模型与回归测试。

尚未完成：全量反编译、完整机制数据库、真实游戏战斗对照、可用战斗模拟器、策略优化器。未建立远程仓库或定时任务。

## 2026-11-05 全部角色配置导出

- 重新连接 MuMu，采集下载完成后的当前 configs。客户端仍为 B 站版 4.0.0 / 170；外部资源约 18 GB，文件清单 10490 项。
- 原始配置快照：original/20261105-202715；含 SHA-256 清单。此次只采集所需配置和资源清单，未复制全部音频/美术资源。
- 使用上游文本资源 AES 方案解密 datacfg_1..5，成功读取角色主表。
- 仅反编译 lua_character 的字段声明用于还原 43 列表结构，未分析角色技能/战斗实现。
- 全量保留 140 条角色记录，ID 唯一、所有行 43 列、名称非空且没有替换字符；isOnline 原值 1 共 138 条、0 共 2 条，未据此过滤。
- 同时导出 character_data 1516 条、skin 450 条，保留原始表结构。它们是资料/皮肤记录数，并非角色人数。
- 输出：outputs/characters 下的角色浏览.html、角色清单.md、characters.json、characters.csv，以及两份关联原始表。
- 可重复程序：scripts/export_characters.py；读取现场 configs 后重新导出。采集历史：reports/character-export.json。
- 完整性范围是当前客户端角色主表的全部记录；不等于服务器当前可获取角色清单。未进行全量美术提取、全量 Lua 反编译或机制验证。

## 2026-11-05 角色 37 资料归档（未做机制分析）

- 角色 37 的 ID 为 3066；按用户要求，仅整理数值、引用候选与代码，不解释机制或验证效果。
- 重新采集当前 24 个 luabytes 与 9 个 configs 文件，原始副本 original/37-collection-20261105。
- Lua 容器完整扫描：41532 条记录、20766 个 tag，两种字节码变体均按 SHA-256 保留；另有 12 个 AES 包装 PE，已解密保存，未执行或反编译。
- 已反编译配置字段定义、fight 和 character 上下文等 3698 份 Lua，未抛异常且诊断为空；这不是语义正确性证明。
- 解密全部 2008 张配置表保存后备归档。37 精简资料包括 30 张表、567 条直接/数值引用候选；1685 条候选引用边。全部选中行与字段定义列数一致，所有三份 ZIP CRC 检查通过。
- 输出 outputs/37/README.md，以及 config_37、code_entrypoints、完整配置/字节码/相关反编译源码归档和来源校验记录。
- 数值前缀与相等关系仅用于资料定位，可能包含其他用途记录，未证明依赖完整性；服务器规则不在保存范围。未分析结算逻辑、推导公式、建立模拟器或进行实战验证。
- 复现程序 scripts/collect_37.py 与 scripts/index_37.py。

## 37 四部分入口整理

按用户明确分类，新增 outputs/37/四部分，分为洞悉、技能、狂想、塑造。各入口保留原始根配置、显式 ID 匹配的技能/效果记录；另保存 SkillConfig、CharacterDestinyConfig、FightConfig 等共用代码。特别澄清 lua_*.lua 是字段定义，FightQteEntityItem37 是界面代码，均不能称作完整技能执行实现。尚未还原完整战斗执行链，本次未解释机制。

## 2026-12-28 角色 37 美术资产解析（4.1.0）

- 用户设定长期目标：最终建立/解构可运行的游戏战斗模拟软件，支持美术资产显示和玩家交互操控，而非仅数值模拟。
- 启动本机 MuMu 实例 0，ADB `127.0.0.1:16384` 连接成功；实时确认当前安装包由旧快照的 4.0.0 / 170 更新为 **4.1.0 / 180**（Android 15）。资源目录约 18 GB，6490 个 bundles。
- 当前快照：`original/20261228-214032`，含 package.txt、configs（9 文件）、localhash、remote-files.txt、resource-size.txt 和哈希清单。`reports/latest-acquisition.json` 已更新到该快照。
- 从 4.1.0 `allmanifest.dat`/`resinfo.dat`/`metainfo.dat` 验证物理 bundle 定位规则：`bundles/<MD5(logical_abName)>.dat`；计划归并出 14 个模型/Live2D 根包（9 个角色/剧情角色包 + 5 个 Live2D 包）、5 个专用特效 prefab 包和 3 个共享特效记录包。
- 拉取 9 个角色/剧情/活动模型包及其 10 个直接依赖，共 19 个 bundle；MD5 与大小全部与 4.1.0 `resinfo.dat` 一致。原始 bundle 位于 `original/20261228-214032/bundles/`。
- 离线解析 9 个角色包（UnityPy 1.25.4）成功：角色战斗模型为 **Spine 4.2.36** 骨骼动画（不是 3D 蒙皮网格）。导出 16 张 PNG 贴图、16 个 OBJ 辅助网格、32 个 Spine 文本资产（22 个 `.skel`、9 个 `.atlas`、1 个 Spine JSON）；22 个 `.skel` 版本均为 4.2.36。
- 角色 37 的 6 条皮肤记录（306601/306602/306603/306604/306605/30660001）及其变体均有对应产物；`extracted/37/art/` 中 64 个导出文件校验通过，16 张贴图可完整解码，16 个 OBJ 索引有效。
- 特效仅记录：5 个专用 prefab bundle（80 个资源）、3 个共享包中 33 条 37 资源（effects_share 2、cameraanim 8、rolestimeline 23）、11 条配置记录；未拉取或渲染特效 prefab。
- 复现程序：`scripts/collect_37_art.py`（snapshot/plan/pull）与 `scripts/extract_37_art.py`（离线提取/校验）。说明见 `outputs/37/art/README.md`。
- 未完成：Live2D 包拉取与解析、Spine 运行时加载/渲染、模型接入战斗界面、真实战斗规则验证。后续可单独测试 MuMu 无窗口启动方式。

## 2026-12-28 角色 37 Spine 查看器

- 在 `viewer/` 实现独立本地 WebGL 查看器：无 Node 依赖，使用官方 `@esotericsoftware/spine-webgl@4.2.36` IIFE 运行时与 Python 本地静态服务；不调用游戏服务器或联网服务。
- 支持 9 个形态/变体（306601、306601_s、306602、306603、306604、306604_s、306605、30660001、ytm），其中 ytm 使用 Spine JSON，其余为 `.skel` 二进制；支持动作列表、播放/暂停、循环、速度、时间进度、骨骼调试、适配画面、滚轮缩放、拖拽平移及键盘快捷键。
- 发现并修复早期 TextAsset 提取的二进制编码错误：UnityPy 的 `m_Script` 使用 surrogateescape 表示不可解码字节，改用 `surrogateescape` 恢复后原始字节与 Unity 对象数据一致；重跑全部提取并加入逐字节校验字段。修正后默认 306601 的 `fight.skel` 为 659790 字节（之前为错误的 996578 字节），Spine 运行时因此可正常读取。
- 新增 `scripts/viewer_cdp.py` 与 `scripts/test_viewer.py`：通过 DevTools 协议轮询页面真正 `ready` 后取样，消除无头 Chrome 虚拟时间竞态；9/9 形态在无头 Chrome + SwiftShader WebGL 中加载成功，Spine 数据版本均为 4.2.36，动作数与骨骼数正确；输出 `outputs/37/art/viewer/viewer-test-report.json` 和 12 张验证截图。
- 新增 `scripts/test_viewer_interactions.py`：通过 Chrome DevTools 协议真实派发指针/键盘事件，11/11 检查通过（初始加载、播放/暂停、动作按钮、下一个动作、方向键、骨骼快捷键、滚轮缩放、拖拽平移、适配视图、截图、形态切换），输出 `outputs/37/art/viewer/viewer-interaction-report.json`。
- 查看器启动：`viewer/start_viewer.cmd` 或 `.venv\Scripts\python.exe viewer\serve.py`，地址 `http://127.0.0.1:8765/viewer/`。说明见 `viewer/README.md`。
- 本阶段边界：查看器仅显示已提取资产，未接入战斗状态机/技能规则，未渲染特效包；Live2D 包仍未拉取。
- 下一步需先决定架构方向（修改/克隆游戏客户端，还是继续发展独立应用），在决定前不继续推进战斗模拟器实现。

## 2026-12-28 Windows 平台定位与开发交接

- 平台定位：第一目标为 Windows 10/11 x64 本地桌面应用，不做安卓首发；MuMu 仅用于资源采集和原游戏表现对照，不作为性能或功能测试平台。
- 推荐架构：Visual Studio 2022 `Debug|Release x64` 解决方案；`re1999_engine`（C++20 纯逻辑静态库）+ `re1999_cli` + `re1999_tests` + `re1999_win`（Win32 + WebView2 本地资源宿主）+ `viewer/` 演进的 WebGL/Spine 表现层。本机已确认 WebView2 Runtime 159.0.4402.78。
- 对话分工建议：本聊天作为统筹/可行性与取证；另设 Windows 实现对话负责 `app/` 与 `viewer/` 集成，内容对话负责 `app/data/`、`app/resources/custom/` 与角色/敌人内容，并保持文件所有权分离。
- 交接文档：`docs/HANDOFF_WINDOWS.md`，包含当前事实、架构、VS 工程约束、数据/资源规范、协作边界、M0–M4 验收标准和两段新对话启动提示。
- 当前尚未创建 `app/` VS 工程或新战斗内核；目标继续保持 blocked，确认启动后再从 M0/M1 开始。

## 2026-12-29 基础测试静态样本（敌人 180201 / 关卡 10805）

- 本聊天范围限定为角色、敌人、关卡等静态配置解析，不分析战斗执行、技能效果结算或模拟器逻辑。
- 从 4.1.0 / 180 最新快照 `original/20261228-214032` 解密 5 份 `datacfg_*.dat`，确认共 2008 张表；5 份配置与 4.0.0 归档逐文件 SHA-256 相同。字段名使用 `outputs/37/client-battle-and-schema-source.zip` 的 4.0.0 反编译字段定义，并核对 4.1.0 当前数据行宽。
- 选定普通敌人 `json_monster[180201]`“河盗”：`json_monster_skin[640123]`、`json_monster_template[180201]`、Easy 模板 `1080201`、`json_monster_skill_template[2220003]`，并解析 6 条 `json_skill` 静态记录。
- 选定主线关卡 `json_episode[10805]`“地狱之船” / “Waterway to Hell”：章节 `json_chapter[108]`“忧郁的热带”、`json_battle[1802]`、`json_monster_group[180201]`（5 个相同 `180201`，`bossId` 为空、无支援/替补引用）、`json_scene[254]` → `json_scene_level[25401]`；`bonus`/`reward` 在 `json_reward` 命中 `1080201`/`1080202`。
- 输出目录：`outputs/basic-test/enemy-180201_stage-10805/`，包含 `enemy.json`、`stage.json`、`sample.json`、`records.json`、`schemas.json`、`manifest.json`、`README.md`；汇总报告为 `reports/basic-test-sample.json`。
- 可重复程序：`scripts/export_basic_test_sample.py`。校验通过：12 张引用表行宽与主键、静态引用链、19 条记录、输出文件 SHA-256 清单。未做游戏内运行验证，也未分析战斗逻辑。
- 保留未决项：`battle.monsterMax=3` 与怪物组 5 个槽位；`monster.passiveSkillCount=9` 与技能模板 6 个显式技能 ID；`episode.advancedBonus=1000099` 未在 `json_reward` 命中；`skillEffect` 仅保留 ID，未展开技能效果表。
- 初版仅配置打包曾生成 7 个成员 / 24,463 字节的同名 ZIP；后续补充美术后已重建，当前产物见下方“基础测试美术提取与重打包”。

## 2026-12-29 基础测试美术提取与重打包（4.2.0 / 190）

- 复查 MuMu 当前客户端已更新为 **4.2.0 / 190**；采集独立快照 `original/20261229-091723`（configs 仅 `allmanifest.dat`、`assetsalias.dat`、`resinfo.dat`，无 `datacfg_*.dat`）。4.1.0 快照保留不动，静态配置样本仍为 4.1.0 / 180。
- 版本核对：4.1.0 的敌人包 `roles/v2a2_640123_hd` 已被 4.2.0 覆盖（4.2.0 MD5 `58e03a1e4336a0d7933921d6040aca07`，4.1.0 清单 `fa5f162baaa87819609d8269bf81a4ec`）；场景根包 `scenes/v2a2_m_s254_dwehyl`（MD5 `1f026a17be86c8a371eb996f6ff6d323`）与章节普通图包 `singlebg/dungeon_basics` 和 4.1.0 逐字节一致；敌人、头像、章节锁定图来自 4.2.0。该差异已写入包内 README/art-manifest，未把两种版本静默混称同一版本。
- 按静态配置标识定位 5 个根 bundle（敌人包 `roles/v2a2_640123_hd`、怪物头像 `singlebg/headicon_monster`、场景 `scenes/v2a2_m_s254_dwehyl`、章节普通/锁定图包）及 12 个依赖，共拉取 17 个 bundle，MD5/大小零差异；原始文件在 `original/20261229-091723/bundles/`，元数据在 `outputs/basic-test/art/`。
- 离线提取：11 张 PNG、52 个 OBJ、3 个 Spine TextAsset（2 个 `.skel` 均为 4.2.36，1 个 `.atlas` 含 31 个区域）、24 条材质记录；场景图导出 76 个节点、59 个 MeshRenderer（含 zwrite 重复 pass）、51 个网格、7 个材质、6 张贴图。全部 PNG 可解码、OBJ 索引有效、TextAsset 原始字节校验通过；派生文件在 `extracted/basic-test/art/`。
- 生成 `previews/preview-contact-sheet.png` 和 `previews/stage-preview-approx.png`；场景预览由提取网格与主贴图进行软件合成，采用手工预览相机并简化 alpha/fog，未应用原始 Shader、粒子、动画或游戏相机，不能当作原版运行截图。场景变换/网格/材质映射见 `art-inventories/scene-graph.json`。
- 重打包：`outputs/basic-test/enemy-180201_stage-10805/` 现含 `assets/`、`runtime/enemy-spine/`（atlas、两个 skel、两个 PNG 同目录，可直接按图集文件名加载）、`art-inventories/`、`previews/` 与 `art-manifest.json`；`enemy.json`、`stage.json`、`sample.json` 升级为 v2 并带 `art_source`/`art` 路径。当前 ZIP 为 92 个成员、6,738,237 字节，SHA-256 `fb5bcc2bedb29e0241196772717dafa5cb8eb150a32c6d6b50a7fb07ef128649`。
- 校验通过：包内 91 条 manifest 文件哈希、ZIP CRC/成员名/逐文件内容、图像解码、atlas 主图同名解析及报告/ZIP 哈希一致。官方 `@esotericsoftware/spine-core@4.2.36` 运行时解析两个 `.skel` 通过：fight 为 53 骨骼 / 31 插槽 / 8 个动作，ui 为 53 骨骼 / 31 插槽 / 2 个动作。可重复程序：`scripts/collect_basic_test_art.py`、`scripts/extract_basic_test_art.py`、`scripts/export_basic_test_scene_graph.py`、`scripts/assemble_basic_test_package.py`；近似预览生成脚本位于 `work/basic-test/`。未在游戏运行时验证渲染或相机/Shader。

## 2026-12-29 4.2.0 / 190 全角色数据解析（145 条）

- 按用户要求以 MuMu 当前安装的 B 站 Android 4.2.0 / 190 为准；快照 `original/20261229-091723` 追加 24 个 `luabytes` 容器（136,993,878 字节，位于 `luabytes/luabytes/`）。定位到 4.2.0 主配置不再是旧 datacfg：APK 内 `assets/Android/configs/datacfg_1..5.dat` 只有 partygame 表，角色/等级/技能/效果/皮肤等已迁为 `luabytes` 内 `configs/*_config.lua` 数据模块。
- 使用 LuaJIT 反编译 + 纯字面量解析（不执行游戏字节码）：读取角色主表 145 行、等级表 691 行、技能表 26,561 行、被动表 431 行、塑造表 725 行、下一级表 104 行、皮肤表 471 行、洞悉表 546 行；4 个效果分片共 24,918 行（7233/7233/7233/3219），提取所需 1,267 个效果行。4.2.0 字段定义来自 `modules/configs/excel2json/lua_*.lua`。
- 输出 `database/characters/4.2.0-190/`：145 个 `character_<numericId>.json`（`re1999-character` v0.1）、`index.json`、`manifest.json`、`README.md`；证据表与源模块记录在 `extracted/420-configs/`，汇总报告为 `reports/characters-420.json`。可重复程序：`scripts/export_characters_420.py`、`scripts/lua_literal.py`。
- 口径：145 个角色全部有 120 级属性行与默认皮肤；`stats` 固定取 120 级原始行，`levelTable` 保留全部档位；`skills[]` 含 `active_1`/`active_2`/`unique`/`passive`（3135 额外含 6 条 `alternate`），共 1,444 条技能记录（1,435 个唯一技能 ID）。与 4.1.0 的 140 条相比新增 3159/3160/3161/3162/3167，无移除；当前 `isOnline=1` 141 条、`isOnline=0` 4 条（3029、3162、3999、9998），全部保留并带原始 `isOnline/version`。
- 特殊数据未伪造、未静默修复：3135 灰调蓝逗号备选链保存到 `skillGroups.alternateGroups` 且技能组标为 `alternate`；3144 珐琅眼缺 31440112/31440113/31440122/31440123、3145 回声谣缺 31450123（4.2.0 技能表确无这些行）；3149 双生舞伶重复技能 ID 去重并在 `occurrences` 保留全部位置；3999 残留影像是 `isOnline=0/未上线` 且引用 `heroId=3028` 的技能。7 项异常全部写入角色 `sourceAnomalies`、索引与管理清单。
- 边界：所有 145 个角色的 `art.resourceStatus="not-extracted"`、`animations={}`；这些文件未复制进 `app/data/characters/`（缺少已安装 Spine 资源包会导致引擎校验失败）。`battleLogic.status="not-supplied"`，不推导战斗公式/AI/回合规则。
- 校验通过：147 条 manifest 文件哈希（145 个角色文件 + `index.json` + `README.md`）、角色结构/120 级属性/统计一致、技能与效果 ID 闭包、源表行锚点、索引与角色文件一致；结果见 `reports/characters-420.json`（`validation.ok=true`）。

## 2026-12-29 M0 与本地核心

[总 agent 交接及逐文件变更](docs/HANDOFF_M0_CORE.md)。请求校验已接入 Windows 宿主，Session 可在测试中独立推进。正式数据、机制、战斗窗口接线和统计消费者尚待接入。Debug/Release 引擎与内容测试、CLI validate 和示例回放通过，原 UI 回归 88/88。无原版实战验证。

## 2026-12-29 4.2.0 / 190 美术资产批量解析（角色、手牌、图标、特效）

- 本聊天在卡死会话后继续，原任务为“解析美术资产，包括角色、特效、手牌等”；未改 `app/` 数据，也未进行战斗结算或机制推导。
- 以 `original/20261229-091723`（4.2.0 / 190）为源，从 MuMu 实例 0 只读 ADB 拉取 1875 个闭包包，快照 `bundles/` 共 3,332.5 MB，MD5/大小零差异；快照 `manifest.json` 刷新为 1,910 个文件。
- 产物：`outputs/art-assets/4.2.0-190/`（计划、映射、覆盖率、校验、Lua 反编译配置、每包 inventory、图集预览）与 `extracted/art-assets/4.2.0-190/`（实际美术文件）；详见该目录 `README.md`。
- 映射范围：471 个皮肤、145 个可玩角色、488 个皮肤图标字段 ID、36 个 `singlebg/fight*` 包、4 个 `sp_fight_skillcard` 手牌图集 + 3 个补充战斗图集、846 个特效 prefab + 67 个特效共享包、237 行动作特效配置。
- 角色：649 个 role bundle 全部成功；1,299 张贴图、1,322 个 OBJ、2,612 个 Spine TextAsset（1,962 个 `.skel` 全部 4.2.36，649 个 `.atlas` 共 60,714 个 region）、11,043 条材质。145/145 个可玩角色默认皮肤均有 role bundle；466/471 个皮肤至少有一个；92 个被引用 role 根包不在 4.2.0 清单中（完整列表见 coverage.json，未补造）。
- 图标：216 个包导出 4,787 张 Sprite；488 个皮肤字段图标 ID 中 453 个有清单资源且均至少导出一次，剩余 35 个无 manifest 匹配；5 条非图片匹配是 `room/block` 的 `.prefab`。
- 手牌/技能图标：4 个手牌图集导出 103 个 Sprite；36 个 `singlebg/fight*` 包导出 1,028 张 Sprite；590 个 `/fight/skill/` ID 全部解析。按角色接口统计：active_1 429（3 个配置无图标）、active_2 428（3 个无图标）、unique 143（1 个无图标）、alternate 6 个全部解析；passive 有 161 个图标 ID 在 4.2.0 清单无对应资源、239 个无图标。补充的 `sp_fightpassive`、`sp_fight`、`ui_fight` 图集已解析。
- 特效：846 个 prefab 包全部拉取并统计对象类型（550,195 个 ParticleSystem 等）；67 个共享包导出 5,221 张贴图；37 的 4 个皮肤特效包与 `v4a2_bzd` 共 5 个代表 prefab 导出 117 张贴图、844 条材质记录。皮肤→特效目录映射是版本前缀+别名启发式，未经运行时验证；未渲染 prefab/粒子/Shader。
- 校验：`verify_art_assets_420.py` 通过，0 问题、0 警告；17,048 个提取文件、3,436.6 MB，13,114 张 PNG 可解码，1,962 个 `.skel` 均为 4.2.36，649 个 atlas 共 60,714 个 region，1,322 个 OBJ 索引有效；结果见 `outputs/art-assets/4.2.0-190/verification.json` 与 `reports/art-assets-420.json`。
- 未完成：Live2D（340 包、1,535.0 MB，仅 `live2d.json` 索引）、特效运行时渲染/真实绑定、游戏内运行验证；不自动发布客户端资源。
- 复现：`decompile_art_configs_420.py` → `plan_art_assets_420.py` → `pull_art_assets_420.py` → `extract_art_assets_420.py --stage roles/icons/fight/cards/effects` → `verify_art_assets_420.py` → `summarize_art_assets_420.py` → `index_live2d_420.py`。

## 2026-12-29 M1 数据适配：roleNum 编队与 local::World

- 按用户明确口径：我方总编队人数由关卡决定（10805 `battle.roleNum=4`，`playerMax=3` 仅表示在场槽位）；敌方总人数由关卡槽位决定（10805 `enemyTeam.slots` 5 个，`monsterMax=3` 仅表示在场槽位）。不以 `playerMax` 限制我方总编队，也不只取敌方前排。
- 新增 `app/src/engine/include/re1999/local_world.hpp` 与 `app/src/engine/src/local_world.cpp`：`BuildWorldFromContent(ContentCatalog, stageId, partyIds)` 构建完整 `local::World`，校验关卡/编队/槽位/角色/HP，并输出明确错误码；前 `playerMax`/`monsterMax` 为 `normal` 在场单位，其余为 `sub`、`isSub=true`、`position=0`、`inList=true` 的后备。`Engine` 新增 `MaxPartySize`，`catalog`/`battle_preview` 输出 `roleNum/maxPartySize` 与成员 `reserve`。
- 预览/编队 UI 改用关卡总编队槽位（10805=4）：`allocatePartySlots`/`compactPartySlots`、徽标/提示/角色状态同步；预览只渲染非 `reserve` 我方单位为在场 actor；旧回放 `BattleRuntimeFromPreview` 跳过 `reserve=true` 我方成员，保持“只取在场”的旧路径语义。
- 测试：`TestLocalWorld` 覆盖 10805（1 我方 + 5 敌方槽位，敌方 3 normal + 2 sub）、合成 4 人编队（3 normal + 1 ally sub 且 `Session` 接受）、3 人编队无替补、非法 HP/错误编队/未知关卡、预览后备过滤与旧回放路径；`TestBattlePreview` 验证 4 人允许、5 人 `PARTY_TOO_LARGE`。
- 验证：Debug/Release 构建和引擎测试通过；CLI `validate`/`replay`/`preview` 退出 0；`effects` 仍为 298/181/117（kindCounts 153/13/15/117）；`interface_art.py` 通过（3 接口、5 资源）；UI 回归 **89 passed, 0 failed**、18 张截图（新增 10805 总编队 4 槽断言）。
- 边界：`local::World` 只组装正式数据；尚未提供生产 `local::Rules`、宿主 local 模式、独立统计窗口或界面本地执行；旧预览/回放分支与合成 UI 夹具保持原样。真实 10805 权威/实战结果仍未验证。

## 2026-12-29 M1 实时统计累计核心

- 新增 `app/src/engine/include/re1999/battle_statistics.hpp` 与 `app/src/engine/src/battle_statistics.cpp`：`BattleStatistics` 只消费成功 `Result.events`，按 `(matchId, revision, eventIndex)` 去重；`gross` 只累计一次，按 `source/recipient` 分列造成伤害/受到伤害/提供治疗，并按 `category` 分列造成伤害（空分类记 `unknown`）。
- 记录护盾吸收/过量伤害/过量治疗对应的 `absorbed/excess` 分量；`RegisterEntity/RegisterEntities` 可预建双方实例零值行；`Reset(matchId)` 清空累计与去重，跨场事件返回 false 不混账。
- `TestBattleStatistics` 覆盖 Amount 累计、分类、去重、失败 Result 忽略、场次不匹配、后续 revision 累加、空分类、JSON 输出、Reset 清空和坏事件整批拒绝。
- 验证：Debug/Release 测试通过；该核心尚未接入宿主命令、独立统计窗口或 UI 本地战斗循环，旧预览/回放/UI 基线保持。

## 2026-12-29 M1 LocalMatch 协调层

- 新增 `app/src/engine/include/re1999/local_match.hpp` 与 `src/local_match.cpp`：`LocalMatch` 拥有一个 `Session` 和一个 `BattleStatistics`，构造时按世界实体注册统计零值行。
- `Advance` 先校验场次 ID，不匹配返回 `MATCH_MISMATCH` 且不改状态；成功 `Session::Advance` 后才把提交后的 revision 与 `Result.events` 交给统计核心；失败/过期 revision 不累计。
- `battle_session_tests.cpp` 新增 `StatRules` 与 `LocalMatch` 测试：初始行、跨场拒绝、成功 Start、过期 revision、锁队、成功行动 Amount 累计、敌方无 Amount 不改统计、空场次 ID 拒绝。
- `LocalMatch::ToJson()` 新增宿主/UI 投影：`format:"re1999-local-match-state"`、matchId、phase、revision、reason、limit、双方容量、allies/enemies 计划、cursor/segment、statistics 与嵌套 BattleState。测试断言 Start 后 Select 阶段、revision=1、敌方 1 条预告、3 条实体/统计行。
- 验证：Debug/Release 测试通过；尚未接入宿主 local 命令或 UI。统计核心与协调层仅为接线基础设施，不代表真实技能已可结算。
- 研究同步：A–F 六组报告已落盘。A：费用/免费移动/简化=`BigSkillNoUseActPoint` 0 费，初始 AP 与服务端扣费仍未知（我方每角色 1 AP 仅为用户口述）；B：伤害/治疗/护盾/暴击公式客户端无，数值来自服务器；C：发牌/仪式生成/激情权威值来自服务器；D：敌方预告为回包顺序，无客户端 AI；E：实例 ID/槽位来自服务器，roleNum 语义仍待回包；F：统计需保留更多 hurtInfo 归因字段。上述未确认部分未写入生产 Rules。

## 2026-12-29 回放 hurtInfo 归因字段

- `battle_replay.cpp` 的 `ValidateHurtInfo`/`ApplyHurtInfo`/`HurtOutcomeJson` 扩展：保留 `hurtEffect`、`damageFromType`、`fromUid`、`skillId`、`effectId`、`configEffect`、`buffActId`、`buffUid`、`hurtMergeFlag`、`careerRestraint`、`assassinate`、`immunityFromType`；`critical` 按原版 `hurtEffect∈{3,131,268}` 推导为 bool，不信任输入 `critical`。
- 伤害类效果（2/3/130/131/267/268/282）事件顶层输出归因字段；带 `hurtInfo` 的治疗等事件在 `hurt` 子对象输出同一组字段。`fromUid`/`buffUid` 接受 string/int，`hurtMergeFlag` 接受 bool/int 并归一化为 0/1；非法类型整包原子拒绝。
- 不改变 HP/韧性/护盾落账，不改变 `effects` 计数。
- 测试：新增 `hurtInfo attribution` 块验证完整字段、critical 推导、数字 fromUid/buffUid、非法类型拒绝；Debug/Release 测试与现有 UI/CLI 基线保持。

## 2026-12-29 World 卡牌规则表与 ultimate 标记

- `WorldBuildResult` 新增 `cards`（`CardRuleTable`）：`BuildWorldFromContent` 从同一 `ContentCatalog` 汇总双方角色技能的 `CardRuleTableFromCharacterJson` 条目，供 `PlanCards`/本地 Rules 使用；不新增数据源。
- `local::PlanCards` 生成的 `Action.ultimate` 改为按技能 `CardRuleInfo.isBigSkill` 推导，不再恒为 false；仍沿用 `ValidateCardOpers` 的移动/出牌/合牌/费用校验。
- 测试：10805 世界包含 30660111（非 big）、30660131（big）、222000311（非 big）、222000331（big）；`PlanCards` 对 30660131 输出 `ultimate=true`。

## 2026-12-29 LocalRulesBase 可确认规则切片

- 新增 `app/src/engine/include/re1999/local_rules.hpp` 与 `src/local_rules.cpp`：`LocalRulesBase` 继承 `Rules`，只实现已由客户端证据支持的 `Plan`（经 `PlanCards`）、`Controlled`（硬控 Buff feature）和 MySide `Targets`（`GetTargetCandidates`）。
- `Controlled` 识别 `Dizzy/Charm/Petrified/Sleep/Frozen/Freeze/CastChannel` 为硬控；`Seal` 对 ultimate 为硬控、非 ultimate 返回 `UNSUPPORTED_CONTROL_FEATURE_SEAL`；`Disarm/Forbid` 返回 `UNSUPPORTED_CONTROL_FEATURE`，不静默放行。`Targets` 对敌方 actor 返回 `UNSUPPORTED_ENEMY_TARGETS`。`Begin/EnemyChoices/Resolve/End` 仍为纯虚，未伪造 AP/发牌/伤害/AI。
- 测试 `BaseRules` 子类验证：PlanCards 规划、MySide 目标候选、敌方目标 fail-closed、Dizzy 硬控、Seal 打终极、Seal 非终极拒绝、Disarm 拒绝。

## 2026-12-29 Round 88 主线/附加分离与交接包

- 新增 `docs/HANDOFF_MAINLINE_LOGIC.md`：明确主线（内容适配、卡牌规则、效果回放、Session/Rules、World、LocalRulesBase）与附加功能（美术/Spine/VFX、Win32/WebView2 宿主与 UI、统计消费者/独立窗口、结算展示/奖励、资源导入工具、UI 回归）。
- 生成 `work/Reverse1999-Mainline-Handoff-r88.zip`（571,666 字节，50 条目，49 个 MANIFEST 校验文件全通过），SHA-256 `fdf65a40a38bcf1c668e255cb01c76e58752977dba320d26c9a3263c89ef6f77`；包含 `docs/WORK_LOG_AFTER_GPT_HANDOFF.md`（从接手 GPT M0 交接到 Round 88 的工作日志）、主线源码/测试/接口与研究文档/合成回放，不含 `app/data`、`app/resources`、`app/web`、宿主/CLI/工具、原版/解包材料或构建产物。
- 包内 README/VERSION/MANIFEST 与阻塞说明齐全；明确附加功能不需要主线完成，可并行推进美术显示、统计窗口、结算 UI、宿主接线。
- 主线仍阻塞于 A–F 研究确认的客户端缺失边界：伤害/治疗/护盾/暴击公式、初始/连续 AP、发牌/仪式生成、敌方 AI、实例/替补优先级；`LocalRulesBase` 仅实现可确认的 Plan/Controlled/Targets，Begin/EnemyChoices/Resolve/End 仍待裁定/实现。本轮完成交接后尝试将目标置为 blocked；目标当前 `phase=paused`，blocked 只接受 active 且模型无权 resume paused goal，故实际仍为 paused（阻塞原因已写入交接文档 §8）。

## 2026-12-29 原版机制研究 A–F（取证交付）

- 按 `docs/仍需研究的原版机制.md` 完成 A–F 六组取证，交付 `work/battle-analysis/research-A.md` … `research-F.md`；仅新增/修改这些研究文件与两份索引文档，未改引擎、UI、共享计划或 `original/`，未动安装目录；临时查询脚本已清理。
- 版本口径：Lua 为 4.0.0/170（`work/battle-analysis/lua-src/`）；全量配置为 `extracted/config-tables-410/`（4.0.0/170 载荷，`STATUS`/`notes-char37.md`/`notes-enemy-180201.md` 已核对与 4.1.0/180 五份 datacfg SHA-256 相同）；4.2.0/190 仅使用 `extracted/420-configs/tables/` 选定表，缺表处已列版本缺口。**全部结论为静态代码/配置证据，未进行实机/真实回包验证；未将合成夹具当原版或实战证据。**
- A：客户端单侧 `actPoint` 初值 0，仅由服务器 `cardInfoPush`/`round.actPoint` 覆盖（`FightOperationDataMgr.lua:8,25-29`；`FightRoundData.lua:77-79`；`FightCalculateDataMgr.lua:34-46`）；普通牌 1 费/移动 1 费、免费移动 `extraMoveAct`、`isCardOpEnd` 与撤回重排路径；**简化=Buff 31280116「仪式简化」features 946→`json_buff_act[946].type=BigSkillNoUseActPoint`→`FightCardDataHelper.checkIsBigSkillCostActPoint`/`playActCost` 使大技能 0 费**；敌方真实 AP 配置例 51400211-13（红豆/绿豆/黄豆）/51400215-16/901300101/832071801；连续行动Ⅰ 306600021 features `920#1`（BuffAddActLimit）客户端无消费分支。
- B：30660111 `damageRate=1400`、`NoBuffId(306601611)→OriginDamage(30014)`、`HasBuffId(306601611)→OriginDamageCanCrit(30015)` 两分支参数 `#400`；4.2.0 37 选中技能/等级行与基线一致但缺 Buff/行为表；客户端 `processHurtInfo` 先按 `reduceHp` 改 HP 再按 `absorbHurtParam` 扣盾/团队分摊，`damage` 不改 HP；`HEAL/HEALCRIT` 直接取 `effectNum`（溢出前值）后夹值；仓库无真实 `hurtInfo` 样本；已交付 S1–S9 最小对照样本。
- C：发牌仅服务器快照（`beforeCards1/2`、`teamACards1/2`）经 `distribute` 覆盖/追加并 `combineCardList`；`version<4` 自动第 1 组、`version>=4` 由 59/60/233 触发；合牌整轮重扫、energy 相加；出牌/移牌/合牌 preview 基础 +1（`FightViewExPoint`/`FightEntityMO`）与大技能预扣 `getUniqueSkillPoint()` 均不改权威 `exPoint`；仪式卡生成/占槽/消耗/失效客户端无算法（服务器）；已交付 37+河盗 12 步记录与缺口。
- D：敌方预告 `aiUseCards`/`entityAiUseCards` 原样来自服务器并按 `uid` 关联，数组顺序即显示顺序，客户端无 AI 选择/排序；`getEnemyActPoint=#aiUseCards`；河盗 6 技能候选表；控制配置眩晕 4010-12(features 401→Dizzy)、缴械 4051/4052(405→Disarm)、封印 4071-73(407→Seal)，`FightViewHandCardItemLock` 按 `effectTag`/`isBigSkill` 锁牌；受击眩晕配置例 231030193（behavior2 `1#4011`，挂载到 `json_monster[102311004]/[102311009]` 尤利西斯 `passiveSkillsEx`，经 `FightConfig:getPassiveSkills` L767-802 读入）；客户端无行动队列取消/退费代码，控制优先/逻辑取消须按本地裁定或服务器。
- E：10805 `roleNum=4/playerMax=3/monsterMax=3`、5 个相同 180201 槽位、bossId 与四类支援空；真实实体列表/实例 ID 来自服务器 `fightData` proto，`FightEntityMO:init` 用 `info.uid`；多人多死仅一替补的槽位优先级/替补当回合行动/复活顺序客户端无规则；318 `ROUNDOFFSET`（`FightWorkRoundOffset` 改 raw maxRound+roundOffset，`getCurRoundId/getMaxRound` 减 offset）与 356 `maxRoundOffset`（仅 `FightView` 显示加）分立，4.0.0 客户端内均不影响 `isFinish` 结束判定。
- F：原版无实时统计累计，仅 `EndFightPush.record.attackStatistics`（`FightRecordMO`/`FightStatModel`/`FightStatMO`，每角色 harm/hurt/heal/cards，仅回包展示）；`hurtInfo` 无精神/现实/本源字段（有 `damageFromType` 0..6、`hurtEffect`、critical 派生）；`DOT=35`/`REBOUND=36` 仅表现触发；拆分/合并/复制（hurtMergeFlag、reserveId、诺迪卡）为表现层不重复落账；当前本地引擎 `ValidateHurtInfo` 丢弃 `damageFromType/fromUid/skillId/buffUid/hurtEffect/hurtMergeFlag` 等，回放无法恢复的来源/学派/溢出/过量治疗/持续施加者/反伤持有者须由本地结算器保留，已交付字段映射与清单。
- 用户 2026-12-29 口述补充（**非代码证据，单列**）：我方每角色 1 AP、连续行动额外 1 AP；简化牌不占 AP（可用选中 +1/取消 -1 等价实现）；发牌随机、同卡相邻合并最高三级并给 1 激情；移动耗 1 AP 并给牌主 1 激情。已写入 `research-A.md` §6 与 `research-C.md` §10，未改写静态证据等级。
- 已更新 `docs/仍需研究的原版机制.md` 分派/执行状态表；后续最小取证需求（真实 10805 回包、受击反制/控制样本、318/356 样本、4.2.0 完整表）见各组报告 §5–§7。

## 2026-12-29 4.2.0/190 原版 Lua 反编译与对照（补充 A–F）

- 新增 `scripts/decompile_fight_420.py`：只读 `original/20261229-091723/luabytes/luabytes/*.dat`，用项目自带 LuaJIT 反编译器提取 4.2.0 战斗模块与关键 schema；不执行字节码。结果：24 个容器、3082 条目标脚本记录、**1541 个唯一模块、0 反编译错误**，输出 `extracted/420-lua-src/`（含 `manifest.json`）。
- 新增 `scripts/extract_420_research_configs.py`：反编译并按 `lua_literal.py` 解析 15 个 4.2.0 配置数据模块（不执行 Lua），输出 `extracted/420-configs-lua/` 与 `key_rows.json`/`manifest.json`。关键配置行与 4.0 基线逐字段相同：`skill_buff` 选中 18 行、`buff_act` 8 行、`battle[1802]`、`monster_group[180201]`、`monster[180201/61412101-3]`、`monster_template[180201]`、`monster_skill_template[2220003/51400211-13/7254021/2310301]`、`rule[1001]`；`fight_const` 45 行、`card_deck_const` 6 行、`fight_next_round_get_card` 29 行、`fight_card_choice` 50 行、`fight_const_move` 1 行逐行相同。
- 对照：4.0/4.2 同名 1511 个 fight+schema 模块中 1392 个归一化后相同、119 个有差异、4.2 新增 30 个模块；结果 `extracted/420-lua-src/_compare.json`、`_key-diffs.txt`；配置对比 `extracted/420-configs-lua/_diff_vs_410.txt`；汇总报告 `work/battle-analysis/research-420-lua-对照.md`，A–F 各报告末尾均追加「4.2.0 / 190 原版 Lua 对照补充」。
- **4.2.0 关键新发现**：
  - A/C：`FightCardDataHelper.playActCost` 4.2 L568-633 仍保留简化 `BigSkillNoUseActPoint` 0 费分支（L512-534/612-622），并**新增一次性 FirstActFree**（L624-630；`FightEntityMO` L1464-1477、`FightUpdateEntityMoComp` L17-26 按 `BuffFeature.FirstActFree` 重算）；合牌新增 `NotCompose=1`/`NOT_COMPOSE_UNIVERSAL=12` 限制（canCombineCard L177、canCombineWithUniversal L261-267）。
  - B/F：**新增 `FightHealInfoData`**（`toUid/healHp/realHealHp/fromUid/reason{type,skillId,effectId,configEffect,buffUid,buffActId}`；`FightActEffectData` L99-101）；但 `FightWorkEffectHeal` L25-30 仍用 `effectNum` 加 HP，`healInfo` 仅 L52-68 用于 Narcissus 表现；`FightStatModel`/`FightStatMO`/`FightResultModel`/`FightHurtInfoData` 4.2 未变，原版仍无实时统计累计。`FightCalculateDataMgr.processHurtInfo` L48-127 仅在 L74 前新增 `OnProcessHurtInfo` 事件钩子，HP/盾顺序不变。
  - D：`FightEnemyActionView`/`FightViewHandCardItemLock`/`FightEnemySideModel` 4.2 未变，`aiUseCards` 逻辑不变；控制 Buff 4010-12/4051-52/4071-73/4101 与 `buff_act[401/405/407/502]` 4.2 同 4.0。
  - E：4.2 `FightModel` roundOffset L108-119、`FightWorkRoundOffset`、`playEffect356` L2456-2458、`FightView._refreshRoundUI` L305-310 均保持原式；`FightEntityDataMgr` 新增 `heroId2EntityMo` 仅按 modelId 查找，不提供替补优先级。318/356 在 4.2 客户端内仍仅显示/表现，结束看 `isFinish`。
- 4.2 未重抽：`configs/skill_config.lua` 与 `configs/skill_effect_config_1..4.lua` 全量数据模块；敌方 2220xxx/231030193 的 4.2 skill/effect 数据行未直接核对（37 选中行已由既有导出验证一致）。所有结论仍未实机验证，未执行游戏字节码/Lua。
## r89 主线接管与附加功能对接

总 agent 负责主线与最终集成。r88 压缩包 CRC、外部 SHA-256 和 49 条清单记录已验证。工作区主线源码和测试在修改前与包一致，保留原工作树。新入口见 [接口说明](docs/LOCAL_PROTOCOL_R89.md) 和 [分工](docs/HANDOFF_EXTENSIONS_R89.md)。Debug、Release 构建、测试通过，13 帧合成联调样例一致。正式规则、WebView2 接线及实战未完成。详见工程日志 r89。

## r89 附加功能 H/U/S/C/Q 落地

- **H 宿主**：`app/src/win_host/main.cpp` 已分流 `local_start/local_state/local_preview/local_submit/local_step/stats_open/stats_close`，新增 `StatsWindow` 第二 WebView2 窗口、同局串行与旧 revision 防护；r90/r91 起 `CreateStage10805` 工厂接入 10805/训练场，若工厂为空仍返回 `LOCAL_RULES_UNAVAILABLE`；仅在显式 `RE1999_LOCAL_FIXTURE` 下按 request/response 配对使用合成夹具。
- **U 主界面**：`app/web/index.html`、`js/app.js`、`css/style.css` 新增独立本地状态机；编队显示总容量/在场容量，启动后按 `state.phase` 自动推进，select 显示敌方头顶预告，手动选牌/撤回/重排发送完整 opers，`draft.remaining` 显示 AP，经预览同一序列提交；按事件演出伤害/治疗/替补/取消/结束，缺素材占位且可跳过；finished 显示“战斗结束”和最终统计，不推断胜败/奖励。
- **S 统计**：`app/web/stats/index.html/css/js` 独立页按 `statistics.rows[].entityId` 整表替换，列 damageDealt/damageTaken/healingDone；只保留我方实体（敌方不建行），点击造成伤害展开分类（`mental`→精神，其他保留原值）；拒收不同场次与更小 revision，同 revision 不累加，我方阵亡/离场标签由宿主快照保留。
- **C 资源**：`app/web/js/local-assets.js`、`app/tools/local_asset_map.py`、`app/web/local-assets-map.json`；覆盖 character.37、enemy.180201、stage.10805，A/E/S 与技能 1/2 为显式 synthetic 占位；缺素材/缺动画一次完成占位回调，支持取消/释放/速度缩放。
- **Q 回归**：新增 `app/tools/local_ui_regression.py`；保留 `app/tools/ui_regression.py` 未改。当前 Debug/Release 本地/正式链路 UI 均 **90 passed, 0 failed**（8 张截图，含 10805 与训练场）；离线 `verify_trace.py` PASS；Debug/Release 引擎测试通过。
- 其它验证：CLI `validate` exit 0；`effects` 保持 `298/181/117`（kindCounts `153/13/15/117`）；`interface_art.py` OK（3 interfaces, 5 local assets）；`local_asset_map.py --check` OK；映射生成 2 characters/1 stage。
- 各组记录见 [docs/extensions/README.md](docs/extensions/README.md)（H/U/S/C/Q 各自文件含验证命令、待办与回退）。正式 Rules、真实数值/发牌/敌方 AI 与真实资源绑定仍未接入；本地夹具只验证一条合成路径。

## 2026-12-29 统计口径：仅统计我方

- 用户要求“数据统计不统计敌方”后，`LocalMatch` 构造时只对 `team=="ally"` 的实体调用 `BattleStatistics::RegisterEntity`；`BattleStatistics::Apply` 改为只更新已登记行，不再因 `rows_[id]` 为未登记敌方创建行。
- 事件按端点分别累计：敌方→我方的伤害仍计入我方 `damageTaken`；我方→敌方的伤害计入我方 `damageDealt`；敌方→敌方/敌方自疗不产生任何统计。通用 `BattleStatistics::RegisterEntities` API 仍允许测试显式登记任意行。
- 宿主 `UpdateLocalState` 过滤 `localState_.statistics.rows` 中 `team=="enemy"` 的行并回写响应 `state`；`BuildStatsSnapshot` 的 `entities` 也排除敌方，兼容旧夹具；UI `localFinalRows`、结束面板与 `app/web/stats/` 再按 `team` 过滤。
- 测试更新：`battle_session_tests.cpp` 断言 LocalMatch 只有 A 一行且无 E/S；`TestBattleStatistics` 新增“仅登记我方”混合事件测试（E→A 计入 A 承伤、A→E 计入 A 输出、E 自疗忽略、无 E 行）；`local_ui_regression.py` 夹具只断言 A 行 100/80、E/S 排除，正式 10805 只保留 ally-1 行且受到伤害仍包含敌方攻击。
- 验证：Debug/Release 构建与引擎测试通过；Debug/Release `local_ui_regression.py` 均 **90 passed, 0 failed**（8 张截图）；本轮 Debug 旧 `ui_regression.py` 为 85/4，失败为 r93“点选即撤销全部”新语义与旧脚本 interleave 旧期望不一致，不涉及统计或引擎改动。
- 工作夹具 `work/r89-local-trace.json` 已用 `re1999_tests.exe --export-local-trace` 重新生成，统计行仅 A；包内原始 13 帧校验收据保留。截图/日志：`work/ally-stats-local-shots/`、`work/ally-stats-local-shots-release/`、`work/ally-stats-local-ui*.log`。

## 2026-12-29 角色机制代码补齐（4.2.0 / 190）

- 用户追问“角色机制代码部分呢？”后，补齐 4.2.0 的 `modules/logic/character/**` 204 个模块、全部 `modules/configs/excel2json/**` 2,142 个 schema 与 `SkillHelper` 1 个模块；0 反编译错误。此前 1,541 个 fight/schema 模块保留在 `extracted/420-lua-src/`；本次新增 `extracted/420-character-lua-src/`（2,347 个模块）。
- 新增 `scripts/decompile_character_420.py`、`scripts/index_character_mechanics_420.py`、`scripts/verify_character_mechanics_420.py`；输出 `outputs/character-mechanics-420/`（README、index、character-skill-code-map、behavior/condition legend、effect-type-dispatch、entrypoints、verification）。
- 全角色映射：145 角色 / 1,444 条技能记录 / 1,435 个唯一技能 / 1,267 个唯一效果全部解析；2,819 次 behavior 出现全部解析到 474 行 behavior 配置；2,818 次 condition 出现全部解析（含 18 个复合条件）；0 未解析。392 个 `FightEnum.EffectType` 枚举值中 220 个在 `FightStepBuilder` 有直接 work/flow 类映射；28 个关键入口带行号。
- 37 例：`30660111` → behavior `30014 OriginDamage` / `30015 OriginDamageCanCrit`，条件 `572081 NoBuffId` / `192081 HasBuffId`；`FightEnum.lua:188` 的 `ORIGINDAMAGE=130` 经 `FightStepBuilder.lua:51` 映射到 `FightWorkOriginDamage`。
- 口径：`modules/logic/character/**` 主要是角色资料、养成、技能描述/标签与 UI（`HeroSkillModel` 做描述富文本，不是结算）；真正战斗执行在 `modules/logic/fight/**`。客户端仍无攻防/暴击/治疗公式，behavior.type 到服务器 actEffect.effectType 的绑定需回包确认，未做游戏内运行验证。
- 校验：`verify_character_mechanics_420.py` 通过（`ok=true`），检查 1,541 + 2,347 = 3,888 个模块文件（header/大小归一化后 0 问题）；结果见 `outputs/character-mechanics-420/verification.json`。

## 2026-12-29 角色运行时动画包与 VFX 接口提案（4.2.0 / 190）

- 用户指出角色美术资产不止立绘/头像，需补齐动作、骨骼动画（参考 37），并明确特效交付与接口缺口；本轮未改 `app/`，新增 `outputs/art-assets/4.2.0-190/runtime/`、`vfx/` 与 `docs/HANDOFF_CHARACTER_ANIMATION_VFX.md`。
- 运行时角色包：649 个唯一 role bundle 复制为 `runtime/roles/<slug>/`（Spine/atlas/贴图 + manifest）；1,963 个骨架（fight 666 / room 648 / ui 648 / unknown 1）全部由项目自带官方 Spine 4.2.36 运行时解析成功（0 失败），全部识别为 4.2.36，并回写 `bones/slots/animations[{name,duration}]`；5,889 个 spine/texture 文件与原始提取副本 SHA-256 一致。
- 皮肤与图片：471 个皮肤 manifest；145 个默认可玩角色皮肤附 `interfaceArtFragment`；465 个可玩角色皮肤均有 `avatar.png`（headicon_small）、`portrait.png`（headicon_middle）、`formation.png`（headicon_img）三张图。6 个非可玩/辅助皮肤无对应图标资源，不影响 145 个可玩角色。
- 37 确认缺头像与编队立绘：现有 `character_37.json` 无 `portraitAssetId`/大立绘；`runtime/pilots/character_37/` 已生成按 `character.37` ID/根目录的可合并 `art` 片段与真实文件（avatar 136²、portrait 224×500、formation 1116×1947）。`runtime/pilots/character_3003/` 作为 addon 示例；现有 addons 仍只是 `headicon_middle` 单张 PNG（`art.animations={}`），需改用带 Spine 的接口资源。
- 特效：当前接口只认 `spine`/`image`，`skills[].effectAssets` 仅预留 image 渲染。`vfx/proposed-schema.json` 提出新 `vfx` 资产（flipbook 帧序列，兼容可选 spine；Unity prefab 仅归档）、扩展 `effectAssets`（trigger/delayMs/anchor/targetScope/loop/scale/layer）、角色侧新增 `art.formationAssetId`/`art.rosterAssetId` 及可选 `nativeFacing`/`animationCatalog` 与实现触点。`vfx/pilot-37-skill1.json` 给出 37 的 `v1a4_37` 7 个 skill1 候选 prefab、27 依赖、994 ParticleSystem/154 Material 等；状态 `not-baked`，未伪造特效帧。
- 校验：`verify_runtime_assets_420.py` 通过（`ok=true`、0 问题）；`runtime/verification.json`、报告 `reports/character-runtime-420.json`。脚本：`package_runtime_roles_420.py`、`extract_spine_metadata_420.py`、`package_runtime_characters_420.py`、`verify_runtime_assets_420.py`、`build_vfx_handoff_420.py`。
- 口径：动画目录/骨骼数量来自官方 Spine 运行时读取的客户端资产，不等于技能动作/特效的权威绑定；`presentationAnimation` 仍为未验证提示；Live2D 仍未提取，`formation.png` 为静态大立绘。

## 2026-12-29 四角色特效源包（37 / 6 / 曲娘 / 牙仙，4.2.0 / 190）

- 用户要求先把 37、6、曲娘、牙仙的相关特效解析出来并按接口给出；四角色 ID：3066、3079、3083、3053。未改 `app/`，新增 `outputs/art-assets/4.2.0-190/vfx/interfaces/character_{37,3079,3083,3053}/`、`vfx/source/`、`vfx/verification.json`、`reports/portable-effects-420.json`。
- 解析 14 个特效目录（37：`v1a4_37`/`v1a7_37_bnr`/`v2a2_37_qysc`/`v3a7_37`；6：`v1a4_6`/`v2a0_6_hshd`/`v2a7_6`/`v3a4_6`；曲娘：`v1a6_qn`/`v2a5_qn`；牙仙：`v1a2_yaxian`/`v1a5_yaxian`/`v2a3_yaxian_yjdzyc`/`v3a4_yx`），共 301 个唯一 prefab、357 张贴图、2,796 条材质记录、16,650 个 ParticleSystem。
- 生成 408 个 `vfx` 资产（每皮肤每 prefab 一条；37=117、6=121、曲娘=69、牙仙=101，覆盖 19 个皮肤），按提案 `type:"vfx", kind:"unity-prefab", status:"not-renderable-with-webview", runtimeRequirement:"unity-particle-runtime"` 放在 `interface.effects.fragment.json` 的 `art.resources.assets`；`art.resources.files` 含 522 个包内文件的 bytes/SHA-256；`skins[].vfxAssetIds` 按 prefab 组列出；默认皮肤 `skills[].effectAssets` 合计 219 条引用（每角色 10 行）。
- 每角色自包含 41/44/30/36 个 bundle（4 包去重 61 个，合计 151 份）及闭包；包大小 142.4/178.1/134.2/151.3 MB（合计 605.9 MB）。皮肤→目录修正：曲娘默认 `v1a6_qn`、牙仙默认 `v1a2_yaxian`；37 旧皮肤 30660001 映射 `v1a4_37` 标候选。
- 校验：`verify_portable_effects_420.py` ok=true、0 问题；522 个包内文件 SHA-256/大小一致，151 份 bundle MD5/大小与 bundle-plan 及原始包一致，408 资产被 19 皮肤各引用一次，219 条技能引用与默认皮肤组一致；结果在 `vfx/verification.json`。脚本：`build_portable_effects_420.py`、`verify_portable_effects_420.py`。
- 边界：仍是 `unity-prefab` 预烘焙源清单（fragment `status` = `pre-bake source manifest; not loadable by r94 flipbook validator`），未烘焙 flipbook 帧（本机只有 Unity Hub 无 Editor，未伪造帧）。**r94 接口已支持 `type:"vfx"`，但只接受 `kind:"flipbook"`**（fps/frameCount/layers 帧序列、`usage:"skill"`），本包不能直接加载，需先用 Unity 烘焙器转帧后重写资产清单。皮肤→目录、prefab 分组、技能→组均为文件名/目录名候选映射，未做游戏内或 timeline 验证。文档 `docs/HANDOFF_CHARACTER_ANIMATION_VFX.md` §6 与 `outputs/art-assets/4.2.0-190/README.md` 2.8 已更新，契约以 `docs/R94_RUNTIME_ART.md` 为准。


## r95 治疗与队伍资源

详见 docs/R95_MECHANICS.md 的文件清单、接入方式和客户端核验依据。Debug、Release 测试通过，窗口回归通过 90 项。薪血只统计产出，上限待核对。排除本地生成的资源映射，避免同步解包数据。


## r96 队伍资源来源检查
修改 stage10805.cpp 与测试 main.cpp，修复启示缺少来源复查、诺谛卡漏登记和洞知眼冲突入场发点。文件职责、配置证据及假设见 docs/R95_MECHANICS.md 末节。Debug、Release 回归通过。


## r97 战斗属性、乘区与飘字
调整 stage10805.hpp、stage10805.cpp 和测试 main.cpp，合并常驻与限时修正，接入动态攻防、威力、克制、暴击、持续伤害、治疗和护盾。index.html、app.js、style.css 新增乘区明细与六种普通或本源伤害样式。说明、接入参数及证据见 docs/R97_ATTRIBUTES.md。Debug、Release 通过，WebView2 93 项通过，JS 12 组输入通过。只提交代码与文档。


## r98 队伍资源持续整局
按用户裁定修正 stage10805.cpp 的来源刷新逻辑，已激活的队伍机制在角色死亡或退场后仍持续。测试 main.cpp 覆盖跨回合累计、分配、衰减及无被动对照。Debug 和 Release 测试通过。详见 docs/R95_MECHANICS.md 末节。
