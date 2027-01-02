# R166 独立心相开发与验收

## 给心相开发对话

研发根目录 D:\Codex Programes\Reverse1999-Research，正式目录 D:\Codex Programes\Reverse1999-App。先读两边 AGENTS.md 和研发根目录项目说明。只在 work 下建独立候选，使用自己的输出目录，交付按 App 相对路径的 resources/psychubes/<编号>/。无需改主程序、角色包、共享扩展或旧 data/psychubes.json。不要把游戏图像或解包数据提交 GitHub。缺少通用能力时带最小复现、预期、实际事件、版本及哈希反馈给主线。未经用户授权不替换正式程序。

已有数据在研发根目录 work/R164-SixStar-Psychubes-Handoff-v1/，入口 catalog/psychubes_6star.csv、icons/、README.md。按 docs/R164_SIX_STAR_PSYCHUBES_HANDOFF.md 核对 74 项满级数据，保留原排除项。逐项区分已验证、仅属性、待考证，不把描述当作可执行机制。SDK 不包含游戏素材。

## 包结构

重启时扫描 resources/psychubes 下一层文件夹。目录名 1 至 48 位小写字母、数字、下划线或短横线。00 为旧测试心相保留。示例见 example/resources/psychubes/demo，复制整个 demo 到隔离 App 对应目录即可。psychube.json 是 UTF-8 文件，最多 64 KiB。

```json
{"id":"psychube.demo","name":"接口测试","base":{"hp":100,"attack":50,"defense":20,"mdefense":30},"bonus":{"attack":0.1},"description":"测试用。入场记录面板，每回合开始获得 1 点独立计数。","script":"logic.lua","signals":["entry","roundStart"]}
```

id 必须等于 psychube. 加目录名。可选 icon.png，缺失时白色。没有机制就同时省略 script、signals、logic.lua。description 只供显示。无效包的加载错误在选择弹窗显示。按角色保存 ID，允许多人同时装备，同一持有者每局只绑定一次，空槽无加成。旧版 !?00?! 继续使用原文件。

## 数值

base 恰好四项，分别取 hp_60、attack_60、defense_60、mdefense_60，均为非负绝对值。bonus 只放一项，填小数，CSV 的 secondary_value 除以 100，例如 16 填 0.16。不要再用脚本重复加面板。

- hp / attack / defense / mdefense 按 (角色初始值 + 心相固定值) × (1 + 对应副词条) 计算。当前约定生命上限向下取整且满血入场，攻防保留小数，再进入战斗倍率。
- cri → crit，criDmg → critDamage，addDmg → damage，dropDmg → reduction。按百分点直接加到面板，内部换算为千分值，暴击技巧单独换算一次。另支持 critResist、critDefense。
- clutch → ritualPower，normalSkillRate → spellPower，heal → healing。另支持 healingReceived 和 penetration。写入初始面板 modifiers，由战斗公式读取。
- revive → revive 为受创回复，仅保留面板千分值。主线目前没有通用受创回复结算，请先核实触发时机、基数和限制，在心相脚本实现或反馈缺口，不要当成受治疗率。

## 机制

logic.lua 最多 64 KiB，按声明事件动态加载。与角色脚本共用受限执行环境，只有 ctx、state、math 等可用，不依赖 ipairs、require、文件系统或随机库。signals.txt 是规则信号表，需确认实际场景确实发出事件，默认按持有者分发。常用 initialize、entry、roundStart、beforeAction、beforeHit、afterAction、receivedDamage、roundEnd、exit。全队事件需显式选择 allyAction 等。相同事件先执行已注册规则及共享扩展，再运行心相和角色脚本。

ctx.psychube 是 ID，ctx.base、ctx.bonus 是包内原值。ctx.owner 为持有者实体，ctx.actor、target、skill、ultimate、extra、round、ap、units、hand 随事件读取。用 ctx.units[i].id 找到持有者，panel.base 为装备后的基础面板，panel.modifiers 为当前修正；unit.crit/critDamage 为含在场效果的小数。ctx.attack 是事件参数，可能为零。字段与操作见 reference 中 recipes.hpp 的 Dispatch、Bind 和 R126 文档。

返回 {state=state,ops={{op="resource",resource="psychube_demo",amount=1,cap=10}}}。state 每名持有者每场独立，最多 16 KiB，不直接写 ctx。ops 最多 32 条，先试算再提交，不传 on、perRound、invoke、provider、lock、passive、project=true、spend。可用已有合法操作调整资源、添加状态等，状态 ID 须已注册。共享资源键要主动加心相编号前缀。packageState、scriptFaults、packageCall 和 packageError 用 equipment/<实体ID> 定位。脚本失败隔离，不能据此认定被动已生效。

## 验收

在 SDK 根执行 python -X utf8 validate.py example/resources/psychubes，再把参数换成候选目录。静态检查不执行 Lua。隔离 App 用 run.cmd --background --characters 3066,3003，检查图标、装备、卸下、保存、读取、空槽、入战、两人同装、触发次数、不可触发分支、预览撤销与重开。仅截取对应窗口。记录每个 ID 的技能条件、效果、待验证项和证据。独立引擎调用顺序为 Catalog.Load → BuildWorldFromContent → Catalog.Equip → CreateStage10805 → Session，loadout 形如 {"character.37":"psychube.demo"}。仅构造 World 不会自动装备。测试源码 r166_regression.cpp 需隔离根含 demo、旧 00、stage.test4 和上述两名角色。

## 主线改动

app/src/engine/include/re1999/psychubes.hpp 负责扫描、校验、绑定和计算。local_world.hpp 存放单局面板及脚本描述，src/stage10805.cpp 使用入战面板，mechanics/recipes.hpp 分派持有者脚本。app/src/win_host/main.cpp 在编队到开战时接入，app/web/js/app.js 与 app/web/css/squad.css 展示数据、图标和错误。app/tools/r166_regression.cpp 回归，正式目录只同步程序、上述两个网页文件及本文档。未安装 demo 或 74 个实际心相。Release 全套和专项测试、隔离窗口测试通过，不代表原游戏逐项验收。
