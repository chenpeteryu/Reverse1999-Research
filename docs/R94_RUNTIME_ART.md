# r94 · 默认皮肤、动画与帧序列

依据 [交接文档](HANDOFF_CHARACTER_ANIMATION_VFX.md)，本地使用 B 站 Android 4.2.0 / 190 的 outputs/art-assets/4.2.0-190/runtime。保留内置 character.37 对应 3066。没有写回客户端，没有上传素材。

## 安装及维护

在项目根目录依次执行以下命令。已有角色定义时可以跳过第一行。安装器校验源文件和已有目标文件的 SHA-256，遇到同名不同内容时中止，不要强制覆盖定制资产。

```powershell
python app/tools/install_420.py
python app/tools/install_runtime_art.py
python app/tools/interface_art.py
app/build/bin/Release/x64/re1999_cli.exe validate --app-root app
```

- app/tools/install_runtime_art.py 新增本机安装器。将默认角色包中 fight 骨架、atlas、纹理、头像、名册半身图及编队立绘复制至 app/resources/interfaces/characters/character_<编号>/files。合并 app/data/characters/character_37.json 和 app/data/addons/character.*.json 的 art 字段。37 原三份 Spine 文件与试装包哈希相同，保留原件。其他角色保留原 PNG 兜底。
- app/src/engine/include/re1999/engine.hpp 和 app/src/engine/src/engine.cpp 支持角色自有的 portraitAssetId、formationAssetId、rosterAssetId、nativeFacing、animationCatalog。扩展中的 re1999-character 0.1 走同一资源注册器。图片和动画目录随 catalog 及 preview 提供。local-v1 仍支持轻量头像和 artFrom。app/tools/interface_art.py 增加扩展目录及素材检查。
- app/web/js/app.js 和 app/web/css/style.css 连接角色头像、立绘、战斗骨骼、施法、受击和特效。app/tools/local_ui_regression.py 检查头像尺寸、槲寄生编队立绘、实际骨骼加载和出牌动作。战斗规则及可编入范围仍见 [r91](ADDONS_R91.md)。

## 技能演出接口

技能动画按角色包的 skill1、skill2、unique 提示映射，与实际动画目录核对。没有对应动作时降级。记录中 137 名角色的三个技能组均有动作提示，未逐一核对原版时间线和朝向。登记素材不表示角色机制已实现。

技能可设置 effectAssets 数组，assetId 只能引用本角色的 image 或 usage=skill 的 vfx。vfx.kind 为 flipbook，fps 整数 1–240，frameCount 整数 1–4096，layers 共 1–16 层，每层 frames 为长度等于 frameCount 的 PNG 路径数组，文件须在 art.resources.files 中声明大小与 SHA-256。示例结构参考原交接 §3.2，其截断示例的帧数必须补齐。

本地演出支持 cast、hit、afterCast，anchor 支持 caster、target、center，支持延迟、缩放、时长、有限循环及 additive 混合。hit 跟随每次实际伤害或治疗事件，afterCast 跟随动作演出完成。暂未实现 buffApply、buffExpire、slot、群体 targetScope、前后层独立排序和 Unity 粒子渲染。仅按已确认的触发方式制作资源。实际技能没有绑定任何推测的特效。

## 验收与下一步

Debug 和 Release 引擎通过。147 份接口、584 个资产校验通过。目录核查 145 个我方角色均有四个有效资产引用和动画目录。Release 桌面 92 项通过，见 work/r94-ui.log 和 work/r94-shots。隔离目录 work/r94-flipbook 以两张现有图片测试切帧与清理，错误帧数被拒，37 编队立绘宽度 1116。测试图不进入正式技能。未逐一进场实测 145 人。

美术侧下一步先核实 30660111 与 v1a4_37 候选 prefab 的关联，再交付带来源和时间线的透明 PNG 帧序列、帧率、触发点及锚点。outputs/art-assets/4.2.0-190/vfx/pilot-37-skill1.json 仅为候选，尚无原版烘焙帧。
