# R162 零属性心相

在编队角色卡上点击塑造上方的菱形加号，选择 !?00?!。再次点击白色菱形可卸下。默认空槽，同一测试心相可供多人同时装备。编队保存 psychube，旧存档无此字段时读取为空。

- data/psychubes.json 定义 psychube.00，基础属性全部为零，攻击力特殊词条为 0%，无效果。纯白图标使用界面色块。
- src/win_host/main.cpp 读取本地目录并按角色 ID 绑定到我方实体。战斗 mechanics.psychubes 保存实体对应的心相 ID，mechanics.psychubeBase 提供零基础面板，第三类脚本可读 u.psychubeBase.crit。
- src/win_host/formations.hpp 校验存档字段。web/js/app.js 和 web/css/squad.css 实现装备、卸下、保存、恢复和显示。
- 本轮仅交付零属性测试心相，不提供非零属性叠加、强化或被动执行。隔离窗口验证装备、存档、卸下、读取及入战六项属性全零。
