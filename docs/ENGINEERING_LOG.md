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

- [项目说明](../项目说明.md) · [接口说明](接口说明.md) · [调校证据与约定](TUNING.md)。正式运行目录 D:/Codex Programes/Reverse1999-App。研发目录保留。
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

角色、敌人、关卡统一使用 app/resources/interfaces 下的独立包。已移除战备预览。接入、迁移、变更文件及验证见[接口指南](R104_INTERFACES.md)。旧版路径仅供历史参考。

## r103 数值 BUFF 与战备预览

4.2.0 / 190 本地表 2842 条候选定义，支持同名覆盖、叠层刷新、各层计时、延时及双零永久。修正战备预览误列仪式。Release、Debug 和正式开局、预览专项验证通过。文件及边界见 docs/R103_BUFFS.md。

## r102 战斗机制模块化

基于 4.2.0 / 190 与 r101 拆分灵光、薪血、余晖、洞知、启示、术阵。Release、Debug 通过。窗口按位置选牌首次 97/98，指定 6 的攻击牌后 98/98。文件清单、接口、限制与示例见 docs/R102_MECHANICS.md。

## r101 编队塑造与战斗结算

4.2.0 / 190 本地生成 145 人五档配置，接入编队、建局、直伤和部分专属效果。Release、Debug 通过，界面 98 项通过。文件清单、生成步骤和未接入分支见 docs/R101_PORTRAY.md。

# 工程日志：Reverse1999Local 本地战斗回放与界面集成

## r100 五人机制审查与灵光

新增 docs/R100_FIVE_CHARACTER_PLAN.md 和 docs/R100_EUREKA.md，记录五人 50 行基础技能与传承的缺口、触发依据、文件清单、接口及验证边界。改用实体灵光槽，修正 37 仪式与追击，接入 6 的部分效果和启示转换，按客户端布局绘制灵光条。Debug、Release 通过，窗口常规 95 项、混编 96 项通过。

> **r94**　[资产安装、动画映射、帧序列契约和验收](R94_RUNTIME_ART.md)。145 名默认角色已安装战斗骨架、头像、半身图和立绘。原版粒子效果待烘焙。下文旧版单图限制已更新。
> **r93**　app/web/js/app.js 按顺序为每次手牌移动显示一张“移动”牌，app/web/css/style.css 显示起止位置。点击任意已选行动即撤销全部移动和出牌，恢复选择前手牌及 AP，忽略在途旧预览。提交后不能撤销。移动仍仅提交 operType=1，不生成额外技能。app/tools/local_ui_regression.py 增加混合队列及在途撤销用例。独立 Release 窗口已验证从两个槽分别撤销、预览途中撤销、连续移动两次后提交进入下一回合。

> **r92**　app/web/index.html、app/web/js/app.js 统一编队入口。“进入战斗”调用 local_start，旧预览仅保留调试调用。app/tools/local_ui_regression.py 检查单一按钮，docs/ADDONS_R91.md 同步操作说明。独立 Release 窗口验证进入 select 且有手牌。

> **r91 · 2026-12-29**　[扩展目录、模板和验收记录](ADDONS_R91.md)。启动扫描 app/data/addons。当前 145 名角色中 37 保留专用规则，128 名支持部分直伤，16 名仅展示。已验证 37 和槲寄生混编进入训练场第二回合。下方单人限制为 r90 历史记录。

> **2026-12-29 · r90**　[10805 交接、证据与文件清单](R90_EVIDENCE.md)。下文 r89 的工厂缺失说明仅适用于历史版本。无夹具 local_start 已支持单人 37 对河盗。local_preview 新增 draft.canSubmit，剩余 AP 未用完且有手牌时提交返回 AP_REMAINING。其他编队未开放。
>
> Debug、Release 引擎测试通过，11 组原面板种子和 1 组高生命 8 回合夹具。Debug 桌面回归 75 项通过，含无夹具首轮结束及伤害分类。日志见 work/r90-final-Debug.log、work/r90-final-Release.log 和 work/r90-ui.log。构建请串行执行，曾因重复构建 Release 占用同一 obj 而失败。

- 基准：M0 提交 `82daf1f` 之后的本机工作树（2026-12-29）；Round 1–80 为回放基线，M0/M1 为本地战斗与数据适配增量。本文以当前工作树和文档记录为准。
- 用途：开发状态检查、历史修正追溯、问题定位、下一阶段推进。
- 结论口径：**初版可运行、协议回放与界面接入已实现；真实权威结算尚未实现；本文件不是完成报告。**
- 相关文档：[战斗回合接口](BATTLE_ROUND_INTERFACE.md)、[接口与变更记录](INTERFACE_CHANGES.md)、[Windows 实现对话状态](status/windows-implementation.md)、[客户端回放效果调查](../work/battle-analysis/notes-client-replay-effects.md)、[应用说明](../app/README.md)。

## 1. 一页结论

### 1.1 当前能做到什么

- 启动本地 Win32/WebView2 应用，加载角色/关卡接口及接口内嵌美术，完成关卡选择、编队和战备预览。
- 通过 CLI/宿主/UI 注入 `RoundPacket`，确定性回放服务器语义的 `fightStep/actType/actEffect`，输出 `BattleState` 与事件。
- 界面消费权威回放状态：HP、死亡、护盾、Guard、手牌、回合/战斗结束、可选目标、AP/可出牌规则、结算投影。
- 产出操作意图 `RoundRequest` 并在本地缓存；宿主和引擎校验手牌下标、目标候选和费用，不把它发送给真实服务器。
- 预览态只做展示与意图收集；没有权威包时不自行扣血、不放敌方技能、不判定胜负。

### 1.2 当前不能做到什么

- 没有真实 `stage.10805` 权威回合包、服务器或本地权威战斗求解器；没有伤害、暴击、治疗、AI、抽牌、胜负公式。
- 本地 `RoundRequest` 仅缓存；仓库中的回放示例和 89 项 UI 回归检查均为合成夹具，不代表原版游戏结果。
- 117 个当前按 no-op 接受的效果中，仍有 work 映射未审计；“空 `playEffectN`”不等于“客户端无状态变化”。
- 尚有 15 个 work-only 类型未支持；交叉比对另发现 `MISS(1)` 有 work 映射但不在支持清单。
- VFX 资源层为空；角色详情、自动战斗/倍速、部分原版演出未实现。

### 1.3 Round 80 收尾验证快照

以下为 Round 80 正式收尾时的记录，本轮任务只新增/整理文档，不改代码。

| 验证项 | 结果 | 说明 |
|---|---|---|
| Debug 构建 | 退出 0 | `.\app\build.cmd Debug` |
| Debug 引擎/内容测试 | 通过 | `All engine/content tests passed.` |
| Release 构建 | 退出 0 | `.\app\build.cmd Release` |
| Release 引擎/内容测试 | 通过 | `All engine/content tests passed.` |
| CLI `validate` | 退出 0 | 校验当前内容接口 |
| CLI `replay` | 退出 0 | 示例回放，输入为合成夹具 |
| CLI `effects` | 通过 | `supported=298`、`handlers=181`、`noop=117` |
| `kindCounts` | 通过 | `playEffect=153`、`workState=13`、`workPresentation=15`、`noop=117` |
| UI 回归 | `88 passed, 0 failed` | 18 张截图，见 `ui_regression.py` 输出 |
| 接口美术离线检查 | 通过 | `OK (3 interfaces, 5 local assets)` |
| 文本差异检查 | 退出 0 | `git diff --check -- app docs work/battle-analysis`；当前文件均未跟踪，覆盖有限，仅作辅助 |
| 残留进程 | 无 | `re1999_win`、`re1999_tests` 均已清理 |

### 1.4 支持计数分解（严格按当前 `effects` 口径）

```text
supported = 298
├─ 277 个 playEffectN
│  ├─ 153 个非空 playEffectN 处理器（kind=playEffect）
│  ├─   7 个空函数但由 work 接管（kind=workState）
│  │     138 / 139 / 140 / 158 / 161 / 358 / 388
│  └─ 117 个当前按空处理器 no-op（kind=noop，审计债仍在）
├─   6 个仅 work 层有状态类型（kind=workState）
│     241 / 318 / 333 / 334 / 335 / 340
└─  15 个仅 work 层纯表现类型（kind=workPresentation）
      198 / 222 / 246 / 249 / 279 / 339 / 341 / 342 / 344 / 351 / 352 / 353 / 367 / 1000 / 1001
```

- `handlerCount = 181 = 153 + 13 + 15`。
- `workState = 13 = 7 个 work 接管的空 playEffectN + 6 个仅 work 层有状态类型`。
- `supportedCount = 298 = 181 + 117`。
- 这些数字是**当前实现分类**，不是“原版机制还原度”或“目标完成度”。

## 2. 权威边界与证据口径

### 2.1 不生成战斗结果

- 原版客户端证据表明，战斗结果由服务器下发的 `fightStep/actEffect/hurtInfo/aiUseCards/isFinish` 驱动；本地引擎只按客户端落账规则消费这些字段。
- 引擎不生成伤害/暴击/治疗/AI/随机数/胜负；数值取包内字段，未给出就保持或跳过，不自行推导。
- `BattlePreview` 固定为 `awaiting-battle-logic`；预览阶段的选牌与提交不改变 HP。
- `endDungeon` 是结束包的结算投影，不是本地客户端计算的奖励。

### 2.2 数据与失败策略

- **未知效果**（不在当前白名单且无已实现 work 映射）：`UNSUPPORTED_EFFECT`，不得静默忽略。
- **未知步骤/操作类型**：`UNSUPPORTED_ACT_TYPE` / `UNSUPPORTED_STEP`，不得猜测执行。
- **坏字段**：`MISSING_FIELD` / `INVALID_FIELD`；整包原子拒绝，状态不变。
- **已知但当前无行为**：归入 `noop` 并发出审计事件；其中带 work 映射的条目必须继续核实，不能当作原版无状态。
- **可选字段保持**：不同字段有各自的原版语义；例如 `heroSpAttributes` 空数组保持旧 map、`skillInfos` 空数组保持旧列表、`power` 缺省保持旧值；不能统一成“空即清空”。

### 2.3 证据版本

- 静态内容基线：敌人/关卡配置来自 4.1.0 / 180 快照；基础测试美术部分来自 4.2.0 / 190，已在包内标注混版本来源。
- 客户端回放规则证据：`work/battle-analysis/lua-src/`（4.0.0 / 170 反编译 Lua；反编译产物不等同于原始源码）。
- 原版结论均以“文件路径 + 行号/函数名”为依据；未做真实游戏内验证的内容明确标为源码级/合成夹具级。

### 2.4 版本控制现状

- 当前仓库已有两个 M0 提交（`a183f30`、`82daf1f`），`app/src` 的 M0 核心与 `docs/HANDOFF_M0_CORE.md` 等已入库。
- `app/web/`、多个 `docs/` 文件与 `docs/ENGINEERING_LOG.md` 仍是本地未跟踪或本机附加文件；本机继续开发的工作树以本文和当前文件为准，不能用远端单提交完整恢复运行数据/界面。

## 3. 架构与文件导航

### 3.1 数据流

```text
app/data/characters/*.json + app/data/stages/*.json + art.resources
        │
        ▼
Engine::Load / ResourceRegistry（接口内嵌资源校验、注册）
        │
        ├─ catalog / battle_preview ───────────────► Win32/WebView2 界面
        │
RoundRequest（opers 意图，本地缓存，未发送）
        │
        ▼
RoundPacket ──► ApplyRoundPacket / ReplayBattleFile ──► BattleRuntime
                                                 │
                                                 ├─ BattleState
                                                 └─ events[]
                                                           │
                                                           ▼
                                     re1999_win 控制管道 / WebView2 前端
                                                           │
                                                           ▼
                                  HUD / 手牌 / cardRules / 结算投影 / 本地意图
```

### 3.2 核心入口

| 位置 | 职责 |
|---|---|
| [`app/src/engine/include/re1999/battle_replay.hpp`](../app/src/engine/include/re1999/battle_replay.hpp) | `BattleRuntime`、效果分类与回放 API |
| [`app/src/engine/src/battle_replay.cpp`](../app/src/engine/src/battle_replay.cpp) | 包校验、原子应用、状态/事件投影、卡片规则与效果支持清单 |
| [`app/src/cli/main.cpp`](../app/src/cli/main.cpp) | `validate`、`replay`、`effects`、`cards`、`ui` 控制命令 |
| [`app/src/tests/main.cpp`](../app/src/tests/main.cpp) | 引擎/内容/卡牌规则/回放回归；每个 Round 的新增行为测试 |
| [`app/src/win_host/main.cpp`](../app/src/win_host/main.cpp) | Win32/WebView2 宿主、命名管道、持久运行态、`RoundRequest` 缓存 |
| [`app/web/js/app.js`](../app/web/js/app.js) | 界面状态、手牌/AP/目标交互、HUD、结算、权威回放消费 |
| [`app/tools/ui_regression.py`](../app/tools/ui_regression.py) | 启动真实宿主 + WebView2/CDP 的端到端 UI 回归 |
| [`app/tools/interface_art.py`](../app/tools/interface_art.py) | 接口内嵌资源清单的路径/大小/SHA-256/归属校验 |
| [`docs/BATTLE_ROUND_INTERFACE.md`](BATTLE_ROUND_INTERFACE.md) | RoundRequest / RoundPacket / BattleReplay / BattleState 契约 |
| [`docs/INTERFACE_CHANGES.md`](INTERFACE_CHANGES.md) | 内容接口、资源接口、宿主消息与逐轮变更记录 |
| [`docs/status/windows-implementation.md`](status/windows-implementation.md) | 实现对话的详细 Round 记录；文末旧“已知限制”仅供参考，见 §6.3 |
| [`work/battle-analysis/notes-client-replay-effects.md`](../work/battle-analysis/notes-client-replay-effects.md) | 原版 Lua 证据、效果语义与每轮实现/边界笔记 |

## 4. 历史演进（Round 1–80）

| 阶段 | 形成的基线 | 值得注意的修正/边界 |
|---|---|---|
| Round 1–20 | 客户端卡片前端规则；`opers` 序列、当前手牌下标、AP/移动/万能牌升级；效果白名单从 12 扩到 46；权威回放接入界面 | Round 7 修正 PlayCard 旧下标；Round 1–4 前后修正“点击即播动作”和角色朝向 |
| Round 21–38 | 从 170 扩到 226 类型；Buff 5/6/7、手牌增删改、HP/护盾/Guard、exPoint、powerInfo、QTE 前置状态、卡牌热度/Pata CD 等 | Round 21 将 124 个空 `playEffectN` 归入 no-op，埋下 work 审计债 |
| Round 39–51 | 实体位置/召唤物/队伍能量/设备区/助理 Boss/子实体；重发牌/嵌套步骤/ChangeHero；Round 48 effects API；Round 49 接入 244；Round 51 接入 337 与 FightData 快照，277 个 playEffectN 全覆盖 | Round 46 修正累计计数少计 1，校正到 150 handler / 274 类型；Round 47 修正 372 固定写 MySide |
| Round 52–64 | 换波队列与 5 类 actType；337 快照补强；结算投影；目标候选；费用 Buff 特性；PlayCard 扩展载荷；自动合牌；Boss/队伍池；customData/indicator/relic 字典 | Round 55/56 补快照字段与 `listType`；Round 57/60 补目标与合牌一致性；Round 62 修正 265 覆盖 Boss 扩展字段；Round 63/64 补全自定义数据与 indicator |
| Round 65–74 | work-only BloodPool/HeatScale；138/139/140/340 术阵；358/388；158/161 BFSG；8 个纯表现；241 通知契约；318 回合偏移；effects kind 四分类 | 多轮把 138/139/140、358/388、158/161 从 no-op 移出，确认“空函数 ≠ 无 work 状态”；Round 74 建立稳定分类 |
| Round 75–80 | 339/353 等纯表现；Guard HUD；RoundPacket 顶层 `heroSpAttributes`、`skillInfos`、`power` 接入 BattleState | Round 77 补 HUD 显示；Round 78 严格保留 MO 的 24 字段并丢弃 4 个非 MO 字段；Round 79/80 按原版空数组/缺失语义处理 |

### 4.1 关键工程决策

1. **白名单 + 原子校验**：未支持类型拒绝，坏包拒绝且不改状态；这样才能区分“实现缺口”和“输入错误”。
2. **no-op 是审计分类，不是语义结论**：`emptyHandler` 只表示当前引擎按空处理器接受；是否被 work 接管、是否只做表现，必须看 `FightStepBuilder.ActEffectWorkCls` 和 work 的 `onStart`。
3. **不手工维护支持计数**：以 CLI `effects`/`ListSupportedEffects()` 为准；Round 46 曾因手算少计 1，Round 74 后改用 kind 分类。
4. **UI 与引擎各自负责不同层**：引擎输出确定性状态；UI 消费 `BattleState`/`cardRules` 并生成 `opers` 意图，不自行推导胜负或伤害。
5. **合成夹具与真实证据分离**：示例回放与 UI 回归包可用于协议/界面回归，但不能作为原版战斗结果证据。

## 5. 历史修正：问题 → 修复顺序表

> 说明：本表只列已落地、已有代码/测试/文档证据的修正；新增能力（如某轮新增某 effectType）不逐项抄录，见 §4 与 `INTERFACE_CHANGES.md`。每行的“验证”均为当时的回归证据，不代表当前全部重跑。

| 序号 | 轮次 | 问题 / 现象 | 根因与证据 | 修复 / 决策 | 主要影响 | 验证 |
|---:|---|---|---|---|---|---|
| 1 | 早期布局后 | 双方 Spine 统一翻转，角色 37 背对敌方 | 两个骨架原生均朝左；我方 37 在右不应翻转，敌方河盗在左应翻转 | 按实测修正页面 rig 的翻转规则；原生朝向元数据仍未入接口 | `app/web/js/app.js`、布局文档 | Spine 数据检查 + 实机截图 |
| 2 | Round 4 后（维护者追加） | 选牌点击即播放技能动作，动作时机错误 | 原版选牌只触发卡牌级 UI；角色动作由提交后的 `fightStep`（`FightWorkPlayShow`）驱动 | 选牌不播角色动作；预览在提交后按槽播放，权威模式按 `events` 驱动；预留 `#battle-effect-layer` | `app.js`、回合接口文档 | UI 回归：选牌不动，提交后动 |
| 3 | Round 7 | 两张手牌生成 `PlayCard(1),PlayCard(2)`，第二张下标失效 | `PlayCard.param1` 是**当前**手牌下标；前一张 Play 已从手牌移除（`FightCardModel:tryGettingHandCardsByOps` 顺序重放） | 新增 `EvaluateBattleCardRules`/`ValidateCardOpers`；按当前手牌生成 `(1,1)`；AP/费用门控；宿主二次校验 | `battle_replay.*`、宿主、`app.js`、测试 | C++ 规则测试；UI 回归 39 项通过 |
| 4 | Round 46 | 累计支持计数少计 1，文档与真实集合不一致 | 逐轮手工累计导致；Round 45 实际为 147 handler / 271 类型，而非少计值 | 按 `IsSupportedEffect` 实际集合复算；Round 46 后修正为 150 handler / 274 类型 | 测试、接口文档与调查笔记 | 测试计数断言、`effects` 输出 |
| 5 | Round 47 | 372 `INITDEVICE` 被按 teamType 分派，可能写错队伍 | `playEffect372` 调 `setDeviceArea(deviceAreaInfo)` 未传 side，原版默认写 MySide | 固定写 `teamType=1`、忽略外层 teamType；与 107 替换/位置逻辑联动 | `battle_replay.cpp`、测试 | 专门测试：teamType=2 仍只写 MySide |
| 6 | Round 55 | 337 换波重建活动实体时，旧实体直接丢弃；快照额外字段和结算回合上限缺失/失真 | 早期以新活动列表整体替换实体向量；FightData 还有 `maxRound` 等字段；UI 结算未优先读取新上限 | 未入新活动列表的旧实体转 `inList=false` 字典项；新增 `fieldVersion/maxRound/curWave/battleId/fightActType/magicCircle/isRecord/episodeId/lastChangeHeroUid` 输出；UI 结算优先 `BattleState.maxRound` | 引擎、`app.js`、测试 | Round 51/55 快照测试、UI 结算断言 |
| 7 | Round 56 | 337 换波缺省可选单实体时会清掉旧实体；普通/子/特殊列表语义混在一起 | 原版 `playerEntity/assistBoss/emitter/vorpalith` 是可选项；`normal/sub/sp/spFight` 才是整表重建 | 新增 `listType`；仅 normal/sub/sp/spFight 总重建，可选单实体缺省/null 时保留旧活动实体；107/293 同步维护 | 引擎、测试 | Round 56 测试：缺省保留、同 uid 替换、总实体字典不丢失 |
| 8 | Round 57 | UI 只会默认敌方目标，MySide 必杀/目标限制与 `toId` 合法性无校验 | 技能目标需从 `targetLimit/logicTarget/behavior 60032` 与 Buff `CantSelect` 特性推导 | 新增 `GetTargetCandidates`；`cardRules` 输出 `targetCandidates`；非空 `toId` 不在候选时报 `TARGET_NOT_ALLOWED`；UI 自动选合法目标并支持点选 | 引擎、`app.js`、测试 | C++ 目标用例；UI 回归 83 项通过 |
| 9 | Round 60 | 每次 Move/Play/MoveUniversal 后，UI 与校验器的自动合牌时序不一致 | 两处各自实现手牌重放，未在同一步后统一执行相邻合牌 | 校验器在每次操作后调用合牌并输出 `finalHand`；UI 重建时执行相同合牌，更新技能/费用 | 校验器、`app.js`、测试 | C++ 合牌用例；UI 回归 84 项通过 |
| 10 | Round 62 | 效果 265 覆盖 Boss 扩展字段并重置运行计数 | 误把 265 当作完整 Boss 配置写入；原版 `switchBossSkill` 只更新 `currCd/cdCfg/formId/skills` | 265 仅更新上述字段；保留 `roundUseLimit/exceedUseFree/params/type` 与运行计数；337/换波在 `assistBossInfo` 存在时清 `paTaRuntime` | 引擎、状态输出、测试 | 预置 Boss 配置/计数后 265 保持的专门测试 |
| 11 | Round 63 | `customData` 只投影 type4，其它类型数据丢失；坏内嵌 JSON 未被校验 | 原版 `FightCustomData` 的 data2Json 类型需要 JSON 解码，type2 保留字符串；嵌套 JSON 可损坏 | type 1/3/4/5/6/7/8/9/10 解码，type2 与其它保留原串；坏 JSON 报 `INVALID_FIELD` 原子拒绝；BattleState 输出 `customData[]` | 快照校验/应用、测试、文档 | type1/2/4/7 输出测试；坏 JSON 拒绝测试 |
| 12 | Round 64 | 敌方 indicator 与 type7 的 Rouge2 relic 字典未进入状态 | 快照 `defender.indicators` 未投影；`buffId2CheckRelicMap` 是内嵌 JSON 字符串 | 新增 `enemyIndicatorDict`/`enemyIndicators[]`、`rouge2BuffId2RelicDict`；要求内嵌 JSON 字符串合法，否则原子拒绝 | 引擎、状态输出、测试 | defender indicator 166:2、type7 字典、坏 JSON 拒绝测试 |
| 13 | Round 66 | 138/139/140 被归入 no-op，漏掉术阵状态修改 | `playEffect138/139/140` 为空，但 `ActEffectWorkCls` 映射到 `FightWorkMagicCircleAdd/Delete/Update`，work 会改 `FightModel._magicCircleInfo` | 将这三种移出 no-op，按 work 语义实现六字段覆盖/同 id 更新/只清 id；补无 `playEffectN` 的 340（无条件升级覆盖） | 引擎、effects、测试、笔记 | 术阵 add/update/delete/upgrade 正反例测试；noop 计数下降 |
| 14 | Round 67 | 358/388 被归入 no-op，丢失晶体选择/QTE 总伤害状态 | `playEffect358/388` 为空，但映射 `FightWorkCrystalSelect358`（`setCrystal`）与 `FightWorkQTETotalDamageUpdate388`（`setQteTotal`） | 支持 358：仅已有 heatScale 更新 crystal；支持 388：覆盖 `qteTotal`；不创建缺失对象、不夹值；计数 281/162/119 | 引擎、BattleState、测试 | 358 缺失对象/更新与 388 状态测试 |
| 15 | Round 69 | 158/161 被归入 no-op，BFSG 并行/唯一技能标志缺失 | 两者空 `playEffectN`，但 work `BFSGSkillStart/End` 会置/清 `forceParallelSkill`、`BeiFangShaoGeUniqueSkill` | 从 no-op 移出；BattleState 输出 `forceParallelSkill/bfsgUniqueSkillActive`，事件 `bfsg-skill-start/end`；noop 119→117 | 引擎、测试、effects | 单包 161→158→161 翻转、跨回合清除测试 |
| 16 | Round 70–71 | 318 会改写 raw `maxRound`；若 UI/结算直接显示 raw 值，会误报有效回合上限 | 原版 `RoundOffset` 用 `maxRound = srcMaxRound + offset` 保持有效值 `maxRound - roundOffset` 不变；只存 raw 不足 | 新增 `roundOffset`/`maxRoundEffective`，保留 raw `maxRound`；UI 与结算优先 `maxRoundEffective`；Round 71 做端到端断言 | 引擎、`app.js`、UI 回归 | 连续 offset 测试 + `14-round-offset.png`（HUD 显示有效上限） |
| 17 | Round 72 | 241 的 `reserveStr` 拆分丢失空段，`targetId` 缺失/清空无法正确表达 | 原版按 `#` 分割保留空段；`targetId` 可选，缺省/null 时清 `notifyEntityId` | 保留空段（尾随 `#` 产生末尾空串）；targetId 缺失/null 时将 `entityId` 置 null；状态输出 `notifyContract`，事件 `notify-contract-bind` | 引擎、测试、文档 | 空段/清空/非法载荷原子拒绝测试 |
| 18 | Round 74 | `effects` 只有 handler/noop 计数，混合了 playEffect 与 work 层，容易误读覆盖度 | 逐轮累计同时包含非空函数、work 接管和纯表现，缺乏稳定分类 | 为 `EffectSupportInfo` 增加 `kind`，按 `playEffect/workState/workPresentation/noop` 四类计数并输出 CLI；测试锁定 298/181/117 与分类计数 | 引擎、CLI、测试、文档 | `effects` JSON 字段与分类断言 |
| 19 | Round 77 | 引擎已有 `entities[].guard`，但 HUD 不显示 Guard，状态不可见 | 状态投影存在，界面只展示 HP/护盾；HUD 未消费 `guard` | 非 0 时 `.hp-num` 追加 `· G<guard>`，tooltip 追加 `Guard <guard>`；不改效果 236 的无夹值语义 | `app.js`、UI 回归 | effect 236 +7 用例；UI 88/0，18 张截图 |
| 20 | Round 78 | RoundPacket 顶层 `heroSpAttributes` 未建模 | `FightModel:updateSpAttributeMo` 按 uid 新建/取得 `HeroSpAttributeMO`；`HeroSpAttributeMO:init` 只复制 24 字段，另外 4 个非 MO 字段不进入模型；空数组保留旧 map | 校验 uid 与 attribute、28 个构造字段若出现须整数；应用只保存 24 个 MO 字段，覆盖同 uid，空数组保持；输出排序 `heroSpAttributes[]`，事件 `hero-sp-attribute-update` | 引擎、BattleState、测试、文档 | 24 字段归一化/丢 4 字段、覆盖、空数组保持、非法字段拒绝 |
| 21 | Round 79 | RoundPacket 顶层 `skillInfos` 未建模，cloth skill 列表缺失 | `FightRoundData.skillInfos` → `FightModel:_updatePlayerSkillInfo`；非空数组清空并重建 `_clothSkillList/_clothSkillDict`，空数组不调用 | 新增 `clothSkillInfos`；校验条目/必填 `skillId` 与可选整数；非空按输入顺序整体替换，空数组保持；输出 `clothSkillInfos[]`，事件 `cloth-skill-info-update` | 引擎、BattleState、测试、文档 | 两技能顺序、空数组保持、单条整体替换、非法 `cd`/缺 `skillId` 拒绝 |
| 22 | Round 80 | RoundPacket 顶层 `power` 未建模；旧测试把 `power` 当“未知顶层字段”占位 | `FightModel:updateFightRound` 设置 `self.power = roundData.power`；旧测试的 dummy 字段与新契约冲突 | 新增可选整数 `power`，出现时更新、缺失/null 保持旧值，事件 `power-set`，BattleState 输出；未知顶层测试改用 `unknownTopLevel` | 引擎、BattleState、测试、文档 | 12 更新/缺省保持/5 覆盖/非整数原子拒绝 |

### 5.1 表中未列但必须记住的历史教训

- **Round 21 的 no-op 归类是审计起点，不是最终结论。** 当时将 124 个空 `playEffectN` 一并接受；后续 Round 66/67/69 发现其中 7 个有 work 状态语义并移出。当前 117 个 no-op 中仍有 24 个在 `ActEffectWorkCls` 有显式映射，详见 §6.2。
- **Round 28 对 306 的处理不完整。** 当前 `effects` 将 306 归为 `playEffect`（Buff 更新语义），但 `FightStepBuilder` 同时把它映射到 `FightWorkRedOrBlueCountChange`；work 的 `onStart` 会调用 `FightDataHelper.LYDataMgr:setLYCountBuff(buffMo)`，涉及尚未建模的 LY 红蓝点状态。不能把“306 已支持”理解为完整实现，详见 §6.2。
- **Round 55 明确保留了 `fightVersion` 不变。** 337 快照会更新多个 FightData 字段，但按原版 `FightModel._version` 语义不随快照改写；不要为了让测试一致而把它当作漏字段。
- **Round 58/59、65、68、70、73、75、76 等主要是能力扩展或验证扩展**，不是对既有错误的修正；完整列表与证据见 `INTERFACE_CHANGES.md` 和 `notes-client-replay-effects.md`。

## 6. 当前未解决问题与优先队列

> 优先级按“对真实战斗可信度/交付目标的影响”排序，不代表代码改动量。每项都给出证据与验收方向，避免把待办误写成已完成。

### 6.1 P0：真实权威输入缺失（阻塞最终验收）

**P0-1：没有真实 `stage.10805` 权威回合包/服务。**

- 影响：本地引擎只能证明“给定包时确定性回放”，无法验证原版真实伤害、治疗、AI、波次和结算。`RoundRequest` 仅缓存，`battleLogic.status="not-supplied"`。
- 证据：`docs/BATTLE_ROUND_INTERFACE.md` 顶部边界；预览 `phase="awaiting-battle-logic"`；仓库示例为合成夹具。
- 建议修复/验收：
  1. 取得真实关卡权威回合流（或可重放的真实抓包/服务），保留来源、版本和输入输出哈希。
  2. 不改公式，用 `re1999_cli replay` 走完整流程，记录每个回合的 `BattleState`、事件和结束包。
  3. 以真实样本建立 golden test，逐项核对 HP/护盾/Guard/手牌/回合/isFinish/结算字段。
  4. 在拿到该证据前，所有本地结果都标注“合成夹具 / 协议回归”，不得宣称原版战斗已验证。

### 6.2 P1：效果与 work 层保真缺口

**P1-1：117 个 no-op 中，24 个仍有显式 `ActEffectWorkCls` 映射（本轮交叉比对确认）。**

交叉比对方法：从 `FightEnum.lua` 解析 enum 数值，从 `FightStepBuilder.lua` 的 `ActEffectWorkCls` 提取映射，与 `re1999_cli effects` 的 `emptyHandler=true` 集合求交；当前得到 24 项：

```text
FightBuffTriggerEffect（11）:
27 CURE, 33 IMMUNITY, 35 DOT, 36 REBOUND, 39 EXPOINTFIX,
42 ADDTOATTACKER, 50 ADDTOTARGET, 52 DODGESPECSKILL, 53 DODGESPECSKILL2,
68 EXPOINTADD, 69 EXPOINTDEL

其他 work（13）:
15 ADDACT, 61 ROUNDEND, 87 SKILLWEIGHTSELECT, 106 CARDDISAPPEAR,
132 SHIELDBROCKEN, 148 MASTERPOWERCHANGE, 159 USECARDS, 160 CARDINVALID,
269 ACT174FIRST, 362 ROUGE2CHECK, 364 CHANGESCENE, 379 DEVICERUNNING,
380 UNNAMEDSTRENGTHEN
```

- 含义：这些类型当前在引擎顶层按 no-op 接受，但原版有 work 类；work 是否改战斗数据、是否只做表现、是否只经 Buff 触发器调用，必须逐项读 `onStart`/调用路径确认，不能直接归为“已支持”。
- 建议顺序：
  1. 先审 11 个 `FightBuffTriggerEffect`：区分真正由战斗步骤到达的 effectType 与仅 Buff 触发内部使用的类型，记录入口证据。
  2. 再审 13 个其他 work：优先 159/160 `USECARDS/CARDINVALID`（usedCards UI/播放流程）、61 `ROUNDEND`、87 `SKILLWEIGHTSELECT`、132 `SHIELDBROCKEN`。
  3. 每项给出四选一结论：`noop`（附为何原版无状态影响）/`workPresentation`/`workState`/`unimplemented`；不要只改分类不改行为。
- 验收：每类有最小包测试（状态不变或状态改变）、`effects` 分类更新且测试锁定；未完成项保留在本文，不因计数变化而删除。

**新发现（未列入既有 15 项清单）：`MISS(1)` 有 work 映射但不在支持清单。**

- `FightStepBuilder.ActEffectWorkCls` 映射 `MISS(1) → FightWorkEffectMiss`；当前 `effects` 清单没有 1。
- `FightWorkEffectMiss:onStart`（L7-15）只对目标执行 `FightFloatMgr.instance:float(..., fight_float_miss, ...)` 后 `onDone(true)`，没有可见的战斗数据修改；从源码看应优先评估为 `workPresentation`。
- 仍需确认其实际入口是否只经 `actEffect` 到达、以及是否需要和 `MISS` 的 Buff/受击逻辑一起建模；在确认前只记录为审计项，不写成已实现。

**P1-2：306 `REDORBLUECOUNTCHANGE` 的 work 语义缺失，307/311 依赖 LY 状态。**

- 现状：引擎的 306 处理器走 Buff 更新（Round 28 的别名实现）；原版 `FightWorkRedOrBlueCountChange:onStart`（L7-12）还会调用 `FightLYDataMgr:setLYCountBuff(buffMo)`。
- `FightLYDataMgr` 维护 `countBuff`、`LYCardAreaSize`、`LYPointAreaSize`、`pointList`；`refreshPointList/refreshShowAreaSize` 会消费 Buff 的 `actCommonParams` 和 feature 配置，并向 UI 派发红蓝点事件。当前引擎没有该数据模型。
- `307 REDORBLUECHANGETRIGGER`、`311 REDORBLUECOUNTEXSKILL` 的 work 也依赖 LY 触发/区域状态，当前均未支持（见 P1-3）。
- 建议修复：先建模可观察状态（`pointList`、`LYPointAreaSize`、`LYCardAreaSize` 以及必要的 Buff 引用），再为 306 增加 work 层状态更新；307/311 等 LY 主流程明确后再实现，避免只加空壳事件。
- 验收：带 306 Buff 的包输出稳定的 LY 状态/事件；307/311 的触发有来源与回归；若只实现客户端 UI 所需子集，必须在状态输出和文档里标清非完整 LY 语义。

**P1-3：15 个 work-only 类型未支持（既有清单），另有 MISS(1) 审计项。**

```text
183 POLARIZATIONLEVEL       184 RESONANCELEVEL
215 ADDUSECARD              218 PLAYAROUNDUPRANK        219 PLAYAROUNDDOWNRANK
220 PLAYSETGRAY             224 PLAYCHANGERANKFAIL      304 TOCARDAREAREDORBLUE
230 STRESSTRIGGER           307 REDORBLUECHANGETRIGGER  311 REDORBLUECOUNTEXSKILL
336 COLDSATURDAYHURT        343 TRIGGERANALYSIS343      1003 EZIOBIGSKILLEXIT
999 TRIGGER
```

- 183/184：`roundTempData` / UI 状态；
- 215/218/219/220/224/304：`usedCards` UI/播放流程与卡区红蓝；
- 230：`stress` 队列，由 timeline/config 消费；
- 307/311：LY 派生状态/触发（与 P1-2 关联）；
- 336/343/1003：timeline；
- 999：config-driven trigger action。
- 建议：不要一次性收集所有字段；按 P1-2（LY）→ usedCards/roundTempData → stress/timeline/trigger 分批，每批先确认 work 是否只改 UI/临时态，再决定 `workPresentation` 或 `workState`。
- 验收：每批有最小包、状态/事件测试、`effects` 清单更新；不改变现有 298 计数之外的行为，除非测试明确覆盖。

**P1-4：337/换波快照与回合模型仍有保真边界。**

- 已做：337 FightData 快照、`listType`、非活动实体字典、FightData 扩展字段、`customData` 全类型解码、defender indicator、Rouge2 relic 字典。
- 未做/未验证：
  - `attrFinalVal → rouge2AttrParamDict` 的配置名映射未实现（只有 Lua schema，没有可直接使用的关系表行数据）；
  - `assistBossInfo` 的扩展配置仅有原样保存，未完整解释/参与行为；
  - 183/184 `roundTempData`、usedCards（159/160 等）仍缺失；
  - 337 的 `fightVersion` 不随快照变化是原版语义，不是漏字段，需在后续实现时保持；
  - 当前未建模完整 `LYDataMgr`（见 P1-2）。
- 验收：每个新增快照字段都要有“字段来源 L 行 + validate + apply + BattleState 输出 + 合法性/错误原子性测试”；不要用 UI 需求倒推原版字段。

### 6.3 P2：界面、资源与工程卫生

**P2-1：界面/资源仍有限制。**

- UI 不生成 `PlayCard.param2/param3/cardParam1` 载荷；这些字段已在引擎校验层支持（Round 59），但 UI 仍只走普通选牌/移动/万能牌升级路径。
- `#battle-effect-layer` 留空，VFX 资源缺失；`installed-packs.json` 当前 `packs` 为空，运行时美术来自角色/关卡接口 `art.resources`（`origin="interface"`）。
- 回合当前值显示未按 `roundOffset` 调整；`maxRoundEffective` 已接入 HUD/结算（Round 70/71），二者不要混淆。
- 角色详情、自动战斗/倍速、部分原版战斗演出、BGM/环境音缺失；背景为派生近似预览，不能当作原版素材。
- UI 回归为 **89 passed / 18 张截图**；新增状态字段（`heroSpAttributes`、`clothSkillInfos`、`power`）目前是**引擎/状态层**建模，UI 尚未消费，不应在文档中写成“界面已展示”。

**P2-2：文档与版本卫生。**

- `docs/status/windows-implementation.md` 文末《已知限制 / 未实现》（约 L2488-2504）仍保留早期口径（例如“无权威回放/无伤害/无结算界面”），与文件顶部当前状态冲突；以文件顶部、`BATTLE_ROUND_INTERFACE.md` 和本日志为准，后续应合并清理该旧段。
- 仓库无 commit，`app/`、`docs/`、`work/battle-analysis/` 未跟踪；无法用 git 追踪历史修正。建议在后续稳定点做本地版本快照/提交基线（是否执行由维护者决定），并把关键测试日志保存在可追溯位置。
- `reports/` 中最新的报告是内容/资源采集报告，不是应用构建或 UI 回归报告；应用回归证据目前依赖命令输出、文档记录与临时截图目录。后续应把关键验证摘要纳入仓库内可检索记录。

## 7. 复现验证与排障

### 7.1 基线命令（Round 80）

```powershell
$root = 'D:\Codex Programes\Reverse1999-Research'
Set-Location $root

.\app\build.cmd Debug
.\app\build\bin\Debug\x64\re1999_tests.exe

.\app\build.cmd Release
.\app\build\bin\Release\x64\re1999_tests.exe

.\app\build\bin\Debug\x64\re1999_cli.exe validate
.\app\build\bin\Debug\x64\re1999_cli.exe replay --replay .\app\examples\battle-replay.example.json --with-events
.\app\build\bin\Debug\x64\re1999_cli.exe effects

.\.venv\Scripts\python.exe app\tools\interface_art.py
.\.venv\Scripts\python.exe app\tools\ui_regression.py --port 9337 --shots-dir "$env:TEMP\re1999-ui-regression-round80"
git diff --check -- app docs work/battle-analysis
```

预期基线：

- Debug/Release 构建退出 0，两配置测试输出 `All engine/content tests passed.`。
- `effects`：`supported=298`、`handlerCount=181`、`noopCount=117`；`kindCounts` 为 `153/13/15/117`。
- `interface_art.py`：`OK (3 interfaces, 5 local assets)`。
- UI 回归：`88 passed, 0 failed`，保存 18 张 PNG。
- `git diff --check` 退出 0；结束时没有 `re1999_win`/`re1999_tests` 残留进程（当前均为未跟踪文件，diff 检查仅作辅助）。

> 注意：`effects` 的 298/181/117 是协议回放实现分类，不是验收通过数；真实权威样本仍缺失。

### 7.2 症状 → 第一检查点

| 症状 / 错误 | 第一检查 | 常见方向 |
|---|---|---|
| `UNSUPPORTED_EFFECT` | 先跑 `effects`，查 effectType 是否在清单；再查 `FightCalculateDataMgr:playEffectN`、`FightStepBuilder.ActEffectWorkCls`、对应 work `onStart` | 未实现、只在 work 层实现、或入口不在当前 actEffect 路径；不要直接加 no-op |
| `UNSUPPORTED_ACT_TYPE` / `UNSUPPORTED_STEP` | 查 `actType` 是否属于当前支持集及嵌套限制 | 未知步骤类型、162 嵌套越界、4/5 步结构不符 |
| `ROUND_OUT_OF_ORDER` | 比对 `BattleRuntime.round` 与包 `curRound`；检查是否已 `finished` | 包顺序错、在 finished 后继续注入、成功包推进到下一回合后的重复注入 |
| `MISSING_FIELD` / `INVALID_FIELD` | 看 `errors[].path`，先修输入或验证器 | 类型不符、缺必填字段、内嵌 JSON 坏、数组条目结构错 |
| `TARGET_NOT_ALLOWED` / `HAND_INDEX_OUT_OF_RANGE` | 看 `cardRules.hand[]` 的 `targetCandidates/canPlay/moveCost`，以及 `opers` 重放顺序 | `toId` 不在候选、用旧手牌下标、AP/费用变化后重算不一致 |
| UI 手牌被禁用/目标不对 | 查宿主推送的 `battle_state.cardRules` 与 `app_state.battleHandOrder/battleActPoint` | UI 用初始手牌规则而非动态 `handOrder`；AP/Blockade/万能牌边界 |
| BattleState 缺字段 | 对照 `BATTLE_ROUND_INTERFACE.md` 的字段表，查 `BattleStateToJson` 与 `ApplyRoundPacket` | 只改了内部结构、忘了状态输出；或字段只在特定包出现 |
| UI 显示与状态不符 | 先看 `ui state` / `battle_state`，再看 `app.js` 的 `applyBattleStateHud` / 结算渲染；最后看截图 | 前端未消费新字段、首回合/旧状态缓存、HUD 选择器遗漏 |
| 计数漂移 | 以 `re1999_cli effects` JSON 为准，用测试锁定总数与四分类 | 手算错误（Round 46）；work 接管未移出 no-op（Round 66/67/69）；只改分类未改实现 |

### 7.3 每轮修复记录模板

新增/修复一项效果或协议字段时，按以下顺序留证据，避免只凭最终点击截图验收：

```markdown
### Round N：标题
- 现象 / 保真缺口：……
- 原版证据：`路径:行号`（函数名；若为反编译文件，注明）
- 入口与语义：actEffect / work / 顶层字段；前置条件；空数组、缺失、非法输入语义
- 实现：Validate（错误码/原子性） → Apply（事件/顺序） → BattleState 输出
- 测试：正值、边界、非法输入原子拒绝、跨回合保持/覆盖
- 文档：BATTLE_ROUND_INTERFACE / INTERFACE_CHANGES / windows-implementation / notes / README
- 验证：构建、测试、CLI、effects、UI 回归、接口美术、diff、进程清理
- 边界 / 未完成：明确列出未建模依赖，不把“接受包”写成“完整机制”
```

## 8. 下一阶段推进顺序（建议）

1. **冻结并标注基线**：确认 Round 80 的 298/181/117 与 88/18 基线，记录环境与时间；不再手工维护计数。
2. **先清理 P1-1 审计债**：按 §6.2 的 24 项清单逐项判断入口和 work 语义；先处理 `FightBuffTriggerEffect` 分组，再处理 159/160、61、87、132 等。每项四选一分类并加测试。
3. **处理 P1-2 的 306/LY 状态**：这是目前最明确的“已写处理器但 work 语义缺失”缺口；同步评估 307/311，避免只做表面 handler。
4. **按批推进 P1-3**：LY → usedCards/roundTempData → stress/timeline/trigger；每批完成后再更新 `effects`，不积压大类。
5. **复核 337/换波边界**：`attrFinalVal` 映射、assistBossInfo 扩展、roundTempData/usedCards 依赖；保持 `fightVersion` 不变等原版语义。
6. **再投入 P2 UI/资源**：PlayCard 扩展载荷生成、VFX 资源接入、回合当前值/偏移显示、角色详情/自动/倍速与更多原版演出；没有权威输入时仍以协议和界面回归为主。
7. **P0 权威样本到位后立即接入**：以真实 `stage.10805` 回合流建 golden test，核对实际 HP/AI/波次/胜负/结算；这是最终目标的验收门槛。

**整体完成判据（未被当前状态满足）**：真实关卡权威输入可复现通过回放；客户端可完整进行关卡→编队→战斗操作→权威结果/结算；关键规则有源码证据与测试；UI/CLI/构建回归通过；未解决问题有明确边界和后续项。当前仅达到其中的协议回放、初版界面与合成回归部分。

## 9. 本日志修订记录

- **2026-12-29（初版，Round 80 基准）**：整理当前验证快照、298/181/117 计数分解、Round 1–80 历史演进与 22 条问题→修复记录；汇总 P0/P1/P2 风险；根据当前 `FightStepBuilder.lua` 与 `effects` 现场交叉比对，确认 24 个 no-op 带显式 work 映射，并记录 `MISS(1)` 的额外审计项。

## 10. M0 与独立战斗调度（2026-12-29）

- 变更前无提交，源码快照、逐文件原因、接口与回退说明见 [交接](HANDOFF_M0_CORE.md)。原 Debug/Release 测试程序通过，effects 298/181/117。
- 宿主校验拆分为 PendingRound，修复整数目标绕过候选与过大技能 ID 截断。新增 Session 的输入预览、敌方预告、分段执行、控制中断、原位替补、结束和统计事件接口。按用户规则实现和测试，不能作为原版依据。
- 沙箱并行构建停滞后使用本机 app/test.cmd Debug 和 Release 重建，均通过，日志见 work/m0-final-Debug.log 与 work/m0-final-Release.log。两套 CLI validate、replay --replay app/examples/battle-replay.example.json --with-events 成功，回放输出 SHA-256 均为 5D4AFBFD12E8DB8BC52B5FDDCEC20BCC88CB3E1CAABE678865D3B74B4ABA1120，effects 计数不变。
- app/tools/interface_art.py 通过 3 接口和 5 资源。app/tools/ui_regression.py --port 9368 --shots-dir work/m0-ui-shots 通过 88 项，0 失败，18 截图，见 work/m0-ui.log。这覆盖旧预览和回放界面。本地核心由合成场景及已有卡牌规则验证，未进行原版实战、正式模拟界面或真实伤害公式验收。

## 11. M1 正式数据适配：roleNum 编队与 local::World（2026-12-29）

### 11.1 用户裁定与证据

- 用户明确：我方总编队人数由关卡决定，可能为 3/4/5；敌方总人数也由关卡决定。不能以 `playerMax` 当作我方总编队上限，也不能用旧预览只取敌方前排。
- 10805 关卡接口事实：`battle.roleNum=4`、`battle.playerMax=3`、`battle.monsterMax=3`、`enemyTeam.slots` 共 5 个（全部为 `enemy.180201`）、`battle.maxRound=20`。因此 10805 我方上限为 4 人（在场 3 + 后备 1），敌方总槽位 5（在场 3 + 后备 2）。
- 与既有规则的关系：`BattleSession` 已实现“3 容量时允许 1 名我方替补；4/5 容量无我方替补”的约束；本适配器按关卡 `roleNum` 产出总编队，由 `Session` 构造继续做最终不变量校验。

### 11.2 实现

1. 新模块 [`local_world.hpp`](../app/src/engine/include/re1999/local_world.hpp) / [`local_world.cpp`](../app/src/engine/src/local_world.cpp)：新增 `BuildWorldFromContent(const ContentCatalog&, stageId, partyIds)`，返回 `{ok, code, message, world}`。
2. `World` 构造：
   - `allyCapacity=stage.playerMax`、`enemyCapacity=stage.monsterMax`、`limit=stage.maxRound`、`battle.stageId/round=1/maxRound`。
   - 我方按 `partyIds` 顺序：前 `playerMax` 名为 `listType="normal"`、position 1..N；超出者为 `listType="sub"`、`isSub=true`、`position=0`、`inList=true`。
   - 敌方按配置槽位升序：全部 `enemySlots` 进入实体表；前 `monsterMax` 名为 normal、position 1..N；其余为 sub/position 0/inList。
   - `maxHp/currentHp` 来自角色 `stats.maxHp`，`career` 来自 `definition.identity.career`（缺失为 0）。
   - 错误码：`STAGE_NOT_FOUND`、`INVALID_STAGE_CONFIG`、`EMPTY_PARTY`、`PARTY_TOO_LARGE`、`DUPLICATE_PARTY_MEMBER`、`INVALID_PARTY_MEMBER`、`INVALID_CHARACTER_STATS`。
3. `Engine::MaxPartySize`：取关卡 `roleNum`（为 0/缺失时回退 `playerMax`）；`catalog` 和 `battle_preview` 输出 `maxPartySize`，预览 stage 增加 `roleNum`，我方/敌方成员增加 `reserve` 布尔。
4. `BuildBattlePreviewMessage` 的 `PARTY_TOO_LARGE` 改按总编队上限 `roleNum/maxPartySize` 校验；旧 `BattleRuntimeFromPreview` 跳过我方 `reserve=true`，保持回放初始状态只取在场单位；本地模式不复用该预览转换。
5. UI：`app.js` 新增 `maxPartySlots/fieldPartySlots/compactPartySlots`；10805 显示 4 个我方编队槽位（前 3 在场、第 4 替补），徽标/提示/roster 状态同步；战场预览与 Spine actor 只消费非 `reserve` 我方单位。

### 11.3 测试与验证

- `TestLocalWorld`：
  - 10805 正式内容：1 名 ally + 5 个 enemy 槽位；`enemy-1..3` normal/position 1..3，`enemy-4..5` sub/isSub/position 0/inList；`ally-1` HP 4380、`enemy-1` HP 11654、limit=20。
  - 合成 4 人编队：3 个 normal ally + 1 个 ally sub；`Session` 构造通过；3 人编队无替补。
  - 缺失关卡、空编队、重复、非我方、超过 roleNum、非法 maxHp 均有明确拒绝。
  - 带 `reserve=true` 的旧预览经 `BattleRuntimeFromPreview` 后只保留在场单位。
- `TestBattlePreview`：10805 总编队上限为 4；4 个重复成员先进入重复校验（不再被 `PARTY_TOO_LARGE` 拒绝），5 个成员报 `PARTY_TOO_LARGE`。
- Debug/Release 构建和 `re1999_tests.exe` 通过；CLI `validate`/`replay`/`preview` 退出 0；`effects` 保持 **298/181/117**（`kindCounts 153/13/15/117`）；`interface_art.py` 通过 3 接口/5 资源。
- UI 回归：**89 passed, 0 failed**，18 张截图（`--port 9368 --shots-dir %TEMP%\re1999-ui-regression-local-world`）；新增断言 `formation: total party slots follow stage roleNum (4 for 10805)`。

### 11.4 边界与下一步

- 本步只把正式数据组装为 `local::World`；未实现生产 `local::Rules`（伤害/治疗/暴击/AP/发牌/技能/控制/AI 仍待原版机制研究落表），旧预览/回放与合成 UI 夹具继续保留。
- `local::World` 中的后备只影响调度层；宿主 local 模式、CLI 本地推进命令、独立实时统计窗口和 UI 本地战斗循环尚未接入。
- 未生成真实 10805 权威回合包或实战结果；原版研究组继续在共享研究文件推进，未把研究中的待确认公式写入生产代码。

## 12. 实时统计累计核心（2026-12-29）

- 新增 `battle_statistics.hpp/.cpp` 的 `local::BattleStatistics`：只消费 `Result.ok=true` 的 `Result.events`；按 `(matchId, revision, eventIndex)` 去重；`gross` 已含护盾吸收与过量部分，故只累计一次；按 `source/recipient` 形成逐实例行，记录造成伤害、受到伤害、提供治疗及 `damageDealtByCategory`；空分类单列 `unknown`。
- `Amount::{damage,healing}` 的 `absorbed/excess` 分别累计到对应行；`RegisterEntity/RegisterEntities` 预建双方实例零值行，阵亡不删除；`Reset(matchId)` 开始新场并清空去重/累计；跨场或失败 Result 不改状态；坏统计事件整批拒绝。
- 测试 `TestBattleStatistics` 覆盖：damage/healing gross、吸收/溢出分量、分类、重复 revision、失败 Result、场次不匹配、后续 revision 累加、空分类、JSON 确定性、Reset 和坏事件原子性。
- 验证：Debug/Release 构建与测试通过；尚未接入宿主 local 模式、独立统计窗口或 UI 执行循环，因此目前只是核心数据消费者，不是完成“实时统计窗口”。
- 依据边界：伤害/治疗归因继续遵守 [研究 F](../work/battle-analysis/research-F.md) 与 `Amount` 契约；持续伤害来源填施加者、反伤来源填本次受击反伤持有者由未来 Rules 负责，本消费者只按事件 `source` 记账，不重新推断。

## 13. LocalMatch 协调层（2026-12-29）

- 新增 `local_match.hpp/.cpp` 的 `local::LocalMatch`：一个实例对应一场本地战斗，内部持有 `Session` 与 `BattleStatistics`。构造时注册全部世界实体的零值统计行。
- 语义：
  - `Preview` 只转发 `Session::Preview`，不改当前帧/统计；
  - `Advance(matchId, expectedRevision, ops)` 先拒绝跨场消息（`MATCH_MISMATCH`，不改状态），再调用 `Session::Advance`；只有返回 `ok=true` 才把提交后的 `Session::State().revision` 与 `Result.events` 交给 `BattleStatistics::Apply`；
  - 失败步和过期 revision 不累计事件；空 `matchId` 构造拒绝。
- 测试 `StatRules`/`LocalMatch`：注册 A/E/S 三行、跨场拒绝、Start 到 Select 无统计、过期 revision 不改统计、锁队进入 Allies、成功行动后 A 造成 100/治疗 80、E 受到 100、敌方无 Amount 时统计不变、空场次 ID 拒绝。
- `LocalMatch::ToJson()` 提供宿主/UI 投影：顶层 `format:"re1999-local-match-state"`、`schemaVersion:"1.0"`、matchId、phase（start/select/allies/enemies/end/finished）、revision、reason、limit、allyCapacity/enemyCapacity、allies/enemies 计划、cursor/segment、statistics，以及嵌套 `BattleState`。它是本地模式消息草案，不改变 RoundPacket 回放协议。
- 作用：宿主 local 模式可直接使用这一协调层，避免“提交成功但统计重复/漏记”的分叉；当前仍无生产 Rules、宿主 local 命令和独立统计窗口。
- 研究同步（2026-12-29）：A–F 六份 `work/battle-analysis/research-*.md` 已齐。A 确认客户端费用分支与“简化=BigSkillNoUseActPoint 0 费”；B/C/D/E 确认伤害数值、发牌/仪式生成、敌方预告与实例槽位主要由服务器决定（客户端无公式/AI）；F 说明统计归因需保留额外 hurtInfo 字段。以上未知项未写入生产 Rules。

## 14. 回放 hurtInfo 归因字段（2026-12-29）

- 依据 [研究 F](../work/battle-analysis/research-F.md)：当前回放丢弃 `damageFromType/fromUid/hurtEffect/skillId/buffUid/effectId` 等归因字段。本轮只做保真，不把它们当公式。
- `ValidateHurtInfo` 新增整数校验：`careerRestraint/assassinate/hurtEffect/damageFromType/configEffect/buffActId/effectId/skillId/immunityFromType`；`hurtMergeFlag` 接受 bool/int；`fromUid/buffUid` 接受 string/int；`critical` 兼容输入但输出按 `hurtEffect∈{3,131,268}` 推导。
- `HurtOutcome`/`HurtOutcomeJson` 保存上述归因字段；伤害类效果（2/3/130/131/267/268/282）事件顶层附加 `AttachHurtAttribution`，带 `hurtInfo` 的治疗等事件在 `hurt` 子对象保留同组字段。
- 不改变 `processHurtInfo` 的 HP/韧性/护盾计算，不改变 `effects` 支持计数。测试覆盖完整字段、`critical` 推导、数字 `fromUid/buffUid`、非法字段类型原子拒绝。

## 15. World 卡牌规则表与 ultimate 标记（2026-12-29）

- `WorldBuildResult` 增加 `CardRuleTable cards`：`BuildWorldFromContent` 从同一正式 `ContentCatalog` 合并双方所有角色技能的 `CardRuleTableFromCharacterJson` 结果；不读取额外原始表，不复制另一份数据源。
- `local::PlanCards` 的 `Action.ultimate` 改为读取 `cards.Find(skillId)->isBigSkill`，避免终极仪式动作在本地调度/控制/UI 侧被误标为普通行动。其余 `ValidateCardOpers` 的移动/出牌/合牌/费用逻辑不变。
- 测试：10805 世界实体 30660111（非 big）、30660131（big）、222000311（非 big）、222000331（big）；`PlanCards` 将 30660131 标为 `ultimate=true`；既有规划/AP/目标测试保持。

## 16. LocalRulesBase 可确认规则基类（2026-12-29）

- 新增 `local_rules.hpp/.cpp` 的 `local::LocalRulesBase : Rules`，只落地客户端证据可直接支持的部分，避免把未确认公式写进生产代码：
  - `Plan` 直接调用 `PlanCards(world, operations, cards_)`；
  - `Controlled` 检查实体 Buff JSON 的 `featureTypes[]`：`Dizzy/Charm/Petrified/Sleep/Frozen/Freeze/CastChannel` 为硬控；`Seal` 对 `Action.ultimate` 为硬控，否则抛 `UNSUPPORTED_CONTROL_FEATURE_SEAL`；`Disarm/Forbid` 抛 `UNSUPPORTED_CONTROL_FEATURE`；
  - `Targets` 对 MySide actor 调 `GetTargetCandidates`，对敌方 actor 抛 `UNSUPPORTED_ENEMY_TARGETS`（避免套用未确认的敌方目标语义）。
- `Begin/EnemyChoices/Resolve/End` 仍为纯虚：初始 AP/发牌、敌方 AI、伤害/治疗/护盾数值和回合结束效果尚无完整本地规则，不能用临时值补全。
- 测试 `BaseRules`：客户端规划、MySide 目标候选、Dizzy、Seal 终极/非终极、Disarm、敌方目标 fail-closed 均通过。无 effect 计数变化。

## 17. 主线/附加分离与交接包（Round 88，2026-12-29）

- 新增 [主线算法交接](HANDOFF_MAINLINE_LOGIC.md)：主线为 `engine` 内容定义、`battle_rules`、`battle_replay`、`battle_session`、`local_world`、`local_rules` 与对应测试；附加为美术/Spine/VFX、宿主/UI、统计消费者与独立窗口、结算展示、资源导入工具、UI 回归、请求缓存。
- 交接包 `work/Reverse1999-Mainline-Handoff-r88.zip`（校验值见包外 `.sha256` sidecar）包含接手工作日志 `docs/WORK_LOG_AFTER_GPT_HANDOFF.md`、主线源码/测试/协议与研究文档/合成示例；排除 `app/data`、`app/resources`、`app/web`、宿主/CLI/工具、`original`/`extracted`/`outputs`/`reports`/`lua-src` 与二进制产物。
- 已独立核对包内 48 个 MANIFEST 哈希（0 失败）、无禁止目录命中、ZIP `testzip=None`。
- 阻塞与下一阶段：伤害/治疗/护盾/暴击、初始/连续 AP、发牌/仪式、敌方 AI、实例/替补优先级仍缺客户端可证明规则；本地 `Rules` 的 Begin/EnemyChoices/Resolve/End 未完成。本轮尝试将目标置为 blocked，但目标当前 `phase=paused`、blocked 只接受 active 且模型无权 resume，实际仍为 paused；等待公式/规则裁定或真实 10805 权威样本，并由用户恢复目标后可再标记 blocked。附加功能由其它 agent 并行推进后协同接入。

## r89 主线接管

- app/src/engine/include/re1999/local_match.hpp 声明 Handle。app/src/engine/src/local_match.cpp 统一查询、预览、提交、逐步执行，按场次与版本检查。原先 Session 成功后统计可能抛错，现复制两者并在统计通过后共同提交，代价为每次写操作额外复制状态和统计历史，待性能测量。
- app/src/tests/battle_session_tests.cpp 增加非法统计事件回滚及同版本重试，13 组请求响应覆盖预览、重复提交、换人、取消、结束与跨局隔离。app/src/tests/main.cpp 增加 --export-local-trace，仅显式开启时写当前目录 r89-local-trace.json。示例来自合成规则，不能用作正式数值依据。
- docs/HANDOFF_EXTENSIONS_R89.md 规定文件责任和验收，docs/LOCAL_PROTOCOL_R89.md 定义引擎调用。STATUS.md、docs/BATTLE_ROUND_INTERFACE.md、docs/INTERFACE_CHANGES.md 增加索引。原 r88 交接和既有未提交工作均保留。
- app/test.cmd Debug 与 Release 通过。work 下两个配置分别重跑 re1999_tests.exe --export-local-trace 通过，样例 SHA-256 均为 53a87f5914dd9a8ca9d4f4ade6a2797ef3f04d507c75ca94a4fdb3f7d496a752。未修改 UI，未跑新界面实测。回退只对照 r88 还原上述四个 C++ 文件的本轮增量和文档新增段落，避免重置整个工作树。
- 主线下一步先补正式规则注入和动态选牌投影，核实双方 AP、发牌与伤害证据。敌方优先仪式、随机合法牌及锁队按用户裁定，原版 AI 权重不作为开发前置条件。

## r89 附加功能落地（H/U/S/C/Q）

- H：`app/src/win_host/main.cpp` 新增 `StatsWindow`（独立 HWND + 第二 WebView2 controller，只允许 `/web/stats/`）与 local/stats 消息分流；新增 `localMutex_`、正式候选局/首快照提交路径、`LOCAL_RULES_UNAVAILABLE` 正式拒绝、`RE1999_LOCAL_FIXTURE` 显式夹具传输、revision/场次防污染、`stats_snapshot` 实体标签保留。`ui_ready` 增加夹具状态字段。
- U：`app/web/index.html`、`js/app.js`、`css/style.css` 增加独立 `state.local`；实现 `start → select → allies → enemies → end → finished`、敌方头顶预告、手动选牌/撤回/重排、完整 opers 预览合并、`draft.remaining` AP、同序列提交锁定、事件演出（damage/healing/replacement/cancelled/retarget/finished）、占位降级/跳过、结束统计面板与统计窗口开关；旧 preview/replay 分支保留。
- S：新增 `app/web/stats/index.html/css/js`；按 entityId 建表、整表替换、不消费 events；只保留我方实体（敌方不建行）；mental→精神/其它原值；拒收不同场次与更小 revision；同 revision 替换不累加；分类展开与吸收/溢出明细。
- C：新增 `app/web/js/local-assets.js`、`app/tools/local_asset_map.py`、`app/web/local-assets-map.json`；覆盖 37/河盗/10805 与 synthetic A/E/S/技能 1/2；映射校验通过；占位/取消/释放回调一次完成。
- Q：新增 `app/tools/local_ui_regression.py`，保留 `ui_regression.py`。Debug/Release 本地/正式链路 UI 均 **90 passed, 0 failed**（8 张截图，含 10805 与训练场）；离线 verify_trace PASS；Debug/Release 引擎测试通过。
- 记录：`docs/extensions/H.md`、`U.md`、`S.md`、`C.md`、`Q.md`、`README.md`；夹具限制（空 opers 预览跳过、单牌单路径、真实 Rules/数值未接入）已在各组文档列明。

## 统计口径：仅统计我方（2026-12-29）

- 用户要求“数据统计不统计敌方”。`app/src/engine/src/local_match.cpp` 只为 `team=="ally"` 注册统计行；`battle_statistics.cpp` 的 Apply 不再通过 `rows_[id]` 创建未登记行，按事件两端分别更新已登记行：敌方→我方仍计入我方 `damageTaken`，我方→敌方计入我方 `damageDealt`，敌方自疗/敌方→敌方忽略。
- 宿主 `main.cpp` 过滤旧夹具/响应中的敌方统计行与敌方 `entities`，并把过滤后的 `state` 回传页面；`app/web/js/app.js` 的 `localFinalRows` 与结束面板、`app/web/stats/stats.js` 的接收表也按 team 过滤敌方。
- 测试：`battle_session_tests.cpp` 更新 LocalMatch 仅 A 行；`main.cpp::TestBattleStatistics` 新增 alliesOnly 混合事件用例；`local_ui_regression.py` 更新夹具与正式局断言（E/S 不出现、formal ally-1 承伤含敌方攻击）；`work/r89-local-trace.json` 重新导出为仅 A 行。
- 结果：Debug/Release 构建、引擎测试通过；Debug/Release 本地回归均 90/0（8 张截图）；Debug 旧 `ui_regression.py` 85/4，失败为既有 r93 撤销全部语义与旧脚本 interleave 期望不符，与统计改动无关。


## r95 治疗与队伍资源

详见 docs/R95_MECHANICS.md 的文件清单、接入方式和客户端核验依据。Debug、Release 测试通过，窗口回归通过 90 项。薪血只统计产出，上限待核对。排除本地生成的资源映射，避免同步解包数据。


## r96 队伍资源来源检查
修改 stage10805.cpp 与测试 main.cpp，修复启示缺少来源复查、诺谛卡漏登记和洞知眼冲突入场发点。文件职责、配置证据及假设见 docs/R95_MECHANICS.md 末节。Debug、Release 回归通过。


## r97 战斗属性、乘区与飘字
调整 stage10805.hpp、stage10805.cpp 和测试 main.cpp，合并常驻与限时修正，接入动态攻防、威力、克制、暴击、持续伤害、治疗和护盾。index.html、app.js、style.css 新增乘区明细与六种普通或本源伤害样式。说明、接入参数及证据见 docs/R97_ATTRIBUTES.md。Debug、Release 通过，WebView2 93 项通过，JS 12 组输入通过。只提交代码与文档。


## r98 队伍资源持续整局
按用户裁定修正 stage10805.cpp 的来源刷新逻辑，已激活的队伍机制在角色死亡或退场后仍持续。测试 main.cpp 覆盖跨回合累计、分配、衰减及无被动对照。Debug 和 Release 测试通过。详见 docs/R95_MECHANICS.md 末节。

## r99 特效运行时接口与制作交接

新增 scripts/runtime_vfx_420.py、scripts/test_runtime_vfx_420.py 和 docs/R99_VFX_HANDOFF.md。五角色默认技能时间线产生 60 个制作任务，牙仙仪式另有一个外部引用待核查。源文件 597 个校验通过，隔离测试标记通过 CLI 与 WebView2 回归 94 项。正式帧尚未交付，未修改正式角色资源。
