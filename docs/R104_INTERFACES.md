# r104 角色、敌人和关卡接入

角色特效独立交付见 [r112 特效接口](R112_CHARACTER_VFX.md)。

主程序启动时扫描 app/resources/interfaces 下三类目录。每个对象一个文件夹，入口为 UTF-8 definition.json。复制整个文件夹后重启主程序。不要多套一层目录，也不要同时安装旧版 JSON。

|对象|包目录示例|接入步骤|
|---|---|---|
|角色|characters/character_900001|复制 app/examples/addons/ally.json 为 definition.json，kind 为 ally，number 与目录末尾一致，编队界面选择。可在包内放 icon.png。|
|敌人|enemies/enemy_900002|使用 enemy.json，kind 为 enemy，number 对应 enemy.900002，由关卡引用。|
|关卡|stages/stage_training|使用 stage.json，kind 为 stage，id 为 stage.training。enemies 按站位填写敌人 ID，可重复。playerMax 控制上场人数，roleNum 控制编队人数，maxRound 控制回合上限。|

三个模板均为本地 local-v1 示例。训练敌人和训练场已安装。新增时换用未占用的编号、skillBase 和关卡 ID，同步修改引用。先安装对应敌人再测试关卡。完整格式可分别参考 character_3066、enemy_180201 和 stage_10805。完整角色使用 numericId 和 team，保留其技能与机制配置，成功加载不代表专属技能已经实现。

37 的名称为 37，numericId 为 3066，目录固定为 character_3066。存档、编队、回放与特效仍使用历史逻辑 ID character.37。其他角色沿用 character.<numericId>。特效工具应按 numericId 找包，按逻辑 ID 绑定事件。

## 美术和验证

完整包的 art.resources.root 为 interfaces/分类/目录名，使用正斜杠。files/ 中的资源按包内相对路径登记到 art.resources.files 和 assets，维护长度和哈希。请勿借用其他包的文件。关卡预览图保留在关卡包。数据与素材均留在本地。

在项目根目录执行

```powershell
python app/tools/interface_art.py
python app/tools/local_asset_map.py
.\app\build\bin\Release\x64\re1999_cli.exe validate
```

第二步刷新本地美术索引，纯 local-v1 无美术包可直接执行最后一步。INTERFACE_ID 表示目录、类型或编号不匹配，INTERFACE_ROOT 表示美术根路径不匹配。

## 文件调整及迁移

- app/src/engine/src/engine.cpp 负责扫描、校验、加载和头像路径。data/modifiers 保留公共修正表。旧 data/characters、data/stages 和 data/addons 仅用于兼容。
- app/tools 下 install_420.py、install_runtime_art.py、interface_art.py、local_asset_map.py 与 scripts/runtime_vfx_420.py 统一读取或写入包路径。本地 build_initial_content.py 负责初始化三个基础包，跳过已有定义。
- app/src/engine/include/re1999 下 engine.hpp、battle_replay.hpp，以及 app/src/cli/main.cpp、app/src/win_host/main.cpp、app/web/index.html、app/web/js/app.js 移除战备预览和模拟提交。进入战斗与 ui start-battle 均启动本地战斗。调试 ui init-replay 仅初始化空手牌，等待回放数据。正常选牌、移动和撤销仍保留。
- app/src/tests/main.cpp 和 app/tools/ui_regression.py 更新断言与回放入口。Release 引擎测试、独立三包加载和双入口窗口冒烟通过。已有窗口运行时未执行整套 UI 回归。
- 本地 work/r104-interface-migration/manifest.json 记录映射，backup 保存原 data 子目录、resources/art、custom、interfaces 和旧索引。恢复旧版本时先备份当前包，再配套恢复旧程序与原目录。不要混装。
