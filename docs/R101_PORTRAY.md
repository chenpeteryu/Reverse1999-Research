# r101 编队塑造与战斗结算

编入角色后点击卡片下方的「塑造 0 / 5」，选择目标档位即可。选择随角色换位，同一界面会话中移出再加入仍保留。重启恢复 0 塑。无配置角色沿用基础技能。

## 改动与接入

- scripts/export_portray_420.py 从本地 4.2.0 / 190 的 skill_ex_level_config、角色库与 skill_config、skill_effect_config 常量生成 app/data/modifiers/portray.json。根目录运行 `.venv\Scripts\python.exe scripts/export_portray_420.py`。生成表、客户端脚本、美术及解包数据只留本机。
- app/src/engine/src/engine.cpp 在载入扩展后按角色 ID 挂载五档配置，传给编队目录。每档提供 description、variants（基础技能或被动 ID 到替代 ID）、rates（千分制直伤倍率）。新角色包也可在本地表里按同样格式注册。
- app/web/js/app.js 与 app/web/css/style.css 提供等级弹窗、逐档说明和局内调试字段 localPortrays。app/src/win_host/main.cpp 将 local_start 的可选 portrays 对象传给建局，如 `{"character.37":3,"character.3079":5}`。
- app/src/engine/include/re1999/local_world.hpp 与 app/src/engine/src/local_world.cpp 校验队员和整数范围，按顺序覆盖同一基础 ID，记录在 mechanics.portrays 与 mechanics.portraySkills。零塑无需传参。每局独立，不改公共目录。
- app/src/engine/src/stage10805.cpp 保持卡牌、合成和动画使用基础 ID。只对基础直伤已接入且目标类型相符的技能读取倍率。新增特殊效果应在对应触发点读取 Level 或 variants，按数值和行为编码结算，禁止从说明推断。
- app/src/tests/main.cpp 覆盖非法档位、非队员、37 三塑与五塑仪式、追击、被动覆盖和回零。STATUS.md 与 docs/ENGINEERING_LOG.md 记录交接。

## 覆盖边界

145 人共 725 档说明，466 档携带可匹配直伤字段，其中包含倍率未变的记录。编队可用性仍由现有角色包决定。

- 37 已接入暴击率、追击精神与本源倍率、启迪、数维的感知和灵光。
- 6 已接入仪式门槛、消耗、追加倍率与次数，四增益回灵光及已识别负面状态增伤。三塑驱散与完整状态集合待接。
- 牙仙已接入一塑仪式、三塑攻击、四塑治疗。乳牙效果待接。
- 曲娘已接入一塑仪式倍率及缺员加成。酒浆和增益集合待接。露西的专属被动待接。
- 3120 变身牌组缺少稳定基础映射，跳过主动替换。3135 仅取主组。被动 ID 映射不会自动生成执行逻辑。界面说明是客户端目标效果，基础技能详情仍可能显示零塑文本。

Release 与 Debug 引擎测试通过，WebView2 本地回归 98 通过，包含选择 6 五塑并在局内核对。未逐人逐档实战验收。
