# r112 角色特效交付接口

现有角色仅交付以下两个项目。解压到 app/resources/interfaces/characters 下，确认没有多一层目录，重启 app/run.cmd。新增角色仍需按 R104_INTERFACES.md 提供 definition.json 与基础美术。无需修改 C++、JS 或注册表。

```text
character_<numericId>/
  runtime.fragment.json
  files/vfx/<assetId>/<sha256>.png
```

## 制作方交付

1. 角色目录用 numericId，清单 interfaceId 取 definition.json 的 id。37 的目录为 character_3066，接口 ID 仍是 character.37。
2. 清单是该角色整套特效的完整版本。更新时先复制帧文件再替换清单，保留其他现有特效及飞行参数。不可把同一资产同时写入 definition.json 与清单。没有清单时仍可加载内联资产。删除清单会停用其特效。不要覆盖角色定义、头像、骨架或 camera.json。
3. 使用现有本地素材流程时，在项目根运行 .venv/Scripts/python.exe scripts/runtime_vfx_420.py。取 outputs/art-assets/4.2.0-190/vfx/runtime/drop-in/characters 下本次完成的角色目录。核对 report.json 中 pending 和技能覆盖，禁止用不完整的生成目录覆盖正式包。首次可直接复制，无需再运行安装脚本。--install 遇到有差异的清单会停止，防止覆盖。
4. 在独立副本验证后交付。运行 python app/tools/interface_art.py 及 app/build/bin/Release/x64/re1999_cli.exe validate，启动检查施法、目标切换、跳过和结束。实际帧、清单、截图只在本地交接。

## 清单字段

- art.resources.root 必须等于 interfaces/characters/character_<numericId>。files 每项含 path、bytes、sha256，路径从角色包根开始。assets 为 type=vfx、usage=skill 的运行时资产，包含 id、fps、frameCount、durationMs、anchor、layers 等。layers 的 frames 引用已登记路径，按 normal 和 additive 分层。完整实例可打开本地 character_3053/runtime.fragment.json。
- skills 每个技能 ID 一行，列出 effectAssets。每阶独立绑定。assetId 必须来自本清单。trigger 支持 cast、hit、afterCast。anchor 支持 caster、target、center。delayMs 为相对动作开始或命中事件的毫秒。飞向受击者使用 target 和正整数 flightMs。不要把固定终点或场景效果改成追踪弹。
- 同一技能可提供 presentationEvents 替换基础演出轨道，格式见 R106_PRESENTATION.md。镜头另见 R107_PROJECTION.md。清单只影响演出，不能提供新的战斗算法。
- INVALID_VFX_FRAGMENT 检查接口 ID、根目录、技能 ID、资产引用和锚点。帧文件大小、散列和层引用继续由引擎校验。错误清单会阻止校验通过。

## 本轮变更与证据

app/src/engine/src/engine.cpp 自动合入角色特效，app/tools/interface_art.py 校验同一集合。scripts/install_presentation.py 从四人快照分离清单并保留角色演出，scripts/runtime_vfx_420.py 输出直接可复制的目录，修正动作相对延时。scripts/test_runtime_vfx_420.py 用隔离标记包检查缺帧、直接复制和重复安装。scripts/test_vfx_fragment.py 检查牙仙二技能三阶双层。

r112 正式资源校验 628 项。37、6、曲娘、牙仙分别 12、7、9、16 项。保留 12 条飞行绑定和 98 条仪式事件。牙仙 other.02 不在本次已烘焙内容内。隔离测试使用合成帧，不能代替实战验收。
