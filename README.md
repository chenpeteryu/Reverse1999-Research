## r104 统一接口与正式战斗入口

角色、敌人、关卡统一使用 app/resources/interfaces 下的独立包。已移除战备预览。接入、迁移、变更文件及验证见[接口指南](docs/R104_INTERFACES.md)。旧版路径仅供历史参考。

# 重返未来：1999 机制研究

目标：客户端资源 → 配置/Lua 机制证据 → 实战对照 → 可显示美术资产且可交互操控的战斗模拟游戏/内核 → 策略搜索。

## 使用

- `01_采集快照.cmd`：连接当前 MuMu，导出 APK、资源文件清单和少量索引，生成 SHA-256 清单。
- `02_导出完整资源.cmd`：资源下载完成后使用；导出当时可访问的整个 ResLib/Android，可能占用数十 GB。下载中快照不是一致性备份。
- `.venv\Scripts\python.exe`：项目隔离 Python 环境。
- `tools/re1999-tools`：上游解包脚本与 LuaJIT 反编译器，保留上游版本。
- `reports`：采集结果、兼容性调查；`original`：只读研究副本；`extracted`：派生文件；`database`：后续机制数据；`engine`：后续 C++ 内核。
- `viewer/`：角色 37 的本地 Spine WebGL 查看器；启动方式见 `viewer/README.md`。
- `outputs/basic-test/enemy-180201_stage-10805/`：基础测试资源包（4.1.0 配置 + 4.2.0 提取的敌人/关卡美术；含 Spine、PNG、OBJ、场景图与近似预览）；来源、版本关系与校验见该目录 `README.md`。
- `database/characters/4.2.0-190/`：当前 4.2.0 / 190 客户端全部 145 个角色的 `re1999-character` v0.1 数据、索引、源表证据与异常说明；详见该目录 `README.md`。
- `outputs/art-assets/4.2.0-190/`：4.2.0 / 190 角色 Spine、皮肤图标、手牌/战斗图集与特效资产的计划、映射、提取和校验；`extracted/art-assets/4.2.0-190/` 保存解包产物。详见该目录 `README.md`。
- `outputs/art-assets/4.2.0-190/runtime/`：按角色/皮肤打包的 Spine 4.2.36 骨架与动作元数据、头像/名册肖像/编队立绘，以及 37 与 3003 的可合并接口 pilot；`vfx/` 与 [角色动画/骨骼资产与特效交接](docs/HANDOFF_CHARACTER_ANIMATION_VFX.md) 记录特效与接口扩展提案。
- `outputs/art-assets/4.2.0-190/vfx/interfaces/`：37、6、曲娘、牙仙四角色自包含特效**预烘焙源包**（14 个特效目录、408 个 `kind:"unity-prefab"` 源资产、151 份闭包 bundle、357 张贴图、2,796 条材质记录）；入口 [vfx/index.json](outputs/art-assets/4.2.0-190/vfx/index.json)，校验 [vfx/verification.json](outputs/art-assets/4.2.0-190/vfx/verification.json)。r94 接口已支持 `type:"vfx"`，但只接受 `kind:"flipbook"`（带 fps/frameCount/layers 帧序列），这些 `unity-prefab` 源清单尚不能直接加载，需先烘焙。
- `outputs/character-mechanics-420/`：4.2.0 / 190 角色逻辑与配置 schema 反编译索引、全 145 角色技能到 behavior/condition/effect 的映射及 EffectType 派发表；源码在 `extracted/420-character-lua-src/` 与 `extracted/420-lua-src/`。详见该目录 `README.md`。
- `docs/HANDOFF_WINDOWS.md`：Windows 本地战斗应用的架构、对话分工、VS 工程约定与里程碑交接文档。

真实路径以 `reports/latest-acquisition.json` 和包信息为准。当前 MuMu 位于 `D:\Program Files\Netease\MuMu`，实例 0 的 ADB 地址为 `127.0.0.1:16384`。项目工具不启用 Root，不改写游戏文件。

已确认安装渠道：B 站，包名 `com.shenlan.m.reverse1999.bilibili`。2026-11-05 快照为 4.0.0 / 170；2026-12-28 快照为 4.1.0 / 180；2026-12-29 复查 MuMu 当前客户端已更新为 **4.2.0 / 190**，最新采集路径见 `reports/latest-acquisition.json`。4.2.0 的外部 `configs` 目录仅保留 `allmanifest.dat`、`assetsalias.dat`、`resinfo.dat`；APK 内 `assets/Android/configs/datacfg_1..5.dat` 是 partygame 表。角色、等级、技能、效果、皮肤等主配置已迁移为 ResLib 外部 `luabytes` 容器中的 `configs/*_config.lua` 数据模块，4.2.0 全角色数据已从该处解析。基础测试包的静态配置仍取自 4.1.0 快照，美术资源另取自 4.2.0 快照。外部资源目录可由普通 ADB 读取。原聊天的国际服 `luabytes` 路径不能直接套用。

上游 https://github.com/hax0r31337/re1999-tools 中 AssetBundle 脚本标注 3.9.0，Lua/文本/元数据标注 1.6.0；当前 4.0.0 必须逐类验证。安装解析器不代表已恢复机制，更不能证明服务器规则。

当前已完成角色主表、角色 37 的配置/代码资料、Spine 模型/贴图/特效记录解析，以及可换形态、播动作、缩放平移的本地 WebGL 查看器，详见 `outputs/37/art/README.md` 与 `viewer/README.md`。基础测试样本已提取河盗与关卡 10805 的 11 张 PNG、52 个 OBJ、Spine 4.2.36 骨架/图集、场景层级材质映射与近似预览，详见 `outputs/basic-test/enemy-180201_stage-10805/README.md` 与 `outputs/basic-test/art/README.md`。4.2.0 / 190 全部 145 个角色的静态数据已按 `re1999-character` v0.1 解析到 `database/characters/4.2.0-190/`，包含等级属性、主动/至终仪式/被动技能、下一级链、效果源行及特殊角色异常记录。尚未实现可运行的战斗模拟器或已验证战斗规则；不将演示伤害公式或虚构角色机制加入正式引擎。
