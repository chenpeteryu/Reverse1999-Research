## r104 统一接口与正式战斗入口

角色、敌人、关卡统一使用 app/resources/interfaces 下的独立包。已移除战备预览。接入、迁移、变更文件及验证见[接口指南](R104_INTERFACES.md)。旧版路径仅供历史参考。

# r91 角色、敌人和关卡接口

> **r94**　[资产安装、动画映射、帧序列契约和验收](R94_RUNTIME_ART.md)。145 名默认角色已安装战斗骨架、头像、半身图和立绘。原版粒子效果待烘焙。下文旧版单图限制已更新。
> **r93**　app/web/js/app.js 按顺序为每次手牌移动显示一张“移动”牌，app/web/css/style.css 显示起止位置。点击任意已选行动即撤销全部移动和出牌，恢复选择前手牌及 AP，忽略在途旧预览。提交后不能撤销。移动仍仅提交 operType=1，不生成额外技能。app/tools/local_ui_regression.py 增加混合队列及在途撤销用例。独立 Release 窗口已验证从两个槽分别撤销、预览途中撤销、连续移动两次后提交进入下一回合。

## 使用方法

启动时扫描 [app/data/addons](../app/data/addons) 顶层的 UTF-8 小写 .json 文件，不递归，不执行 Lua。保存文件后关闭并重开程序，无需改代码或重新编译。旧的 app/data/characters、app/data/stages 仍负责带完整美术清单的内置内容，先于扩展加载。不要将索引或资源清单放在 addons。

1. 从 [角色模板](../app/examples/addons/ally.json) 复制一份到 addons。修改 name、number、skillBase、stats 和 skills。文件名任选，例如 learner.json。每个文件一个对象。
2. 可在同目录放 character.900001.png 作为头像，数字跟随 number。敌人同理用 enemy.900002.png。未提供图片时显示文字。local-v1 可选 artFrom 引用已有内置模型，例如 character.37，不要用它冒充新角色的真实模型。
3. [敌人模板](../app/examples/addons/enemy.json) 和 [关卡模板](../app/examples/addons/stage.json) 已分别作为 training-enemy.json 和 training-stage.json 安装。新建副本需改 ID 和技能区间。删除训练示例时同时移出这两个文件。新敌人只需被关卡 enemies 引用。
4. 启动 [app/run.cmd](../app/run.cmd)，在关卡选择页切换至训练场。进入编队，搜索槲寄生或 3003，点击上阵。点击 × 移除，按编入顺序排位。点“进入战斗”。默认 37 和原关卡 10805 不受示例影响。
5. 如启动报错，在项目根目录用 PowerShell 执行 `app/build/bin/Release/x64/re1999_cli.exe validate --app-root app`。扩展出错会阻止加载，先根据错误路径修正或移出该文件。重复 ID 不会覆盖旧定义。

## local-v1 文件约定

| 字段 | 约定 |
|---|---|
| format / kind / name | local-v1，类别 ally、enemy 或 stage，显示名非空 |
| number | 角色或敌人的正整数编号，最多 99999999。生成 character.编号 或 enemy.编号 |
| skillBase | 1 至 2000000000，起始编号及接下来的 6 个技能 ID 均需全局唯一 |
| stats | maxHp、attack、defense、mdefense 为 0 到 100000000 的整数，生命必须大于零 |
| skills | 依次为两张普通牌和一张仪式。每项需要 name、type 和 rates。类型 reality 或 mental。普通牌分三级，仪式一个倍率。倍率为 1 到 100000 的整数，1000 表示 100%。仅单体攻击，5 激情仪式 |
| 关卡 id | stage. 加自定义唯一后缀 |
| playerMax / roleNum | 在场人数 1 到 4。总人数默认等于在场人数，仅 3 人关卡可额外设置 roleNum 为 4 |
| monsterMax / maxRound | 在场敌人 1 到 4，回合上限 1 到 999 |
| enemies | 1 到 64 个敌人 ID，按数组顺序列出。可重复，超出在场上限的实例排在后备。角色 ID 不能用于此处 |

## 4.2.0 / 190 数据

- [数据库](../database/characters/4.2.0-190/README.md) 的 re1999-character 0.1 JSON 也可直接放入同一目录。用 `python app/tools/install_420.py` 从本机数据库批量复制缺少的定义及 headicon_middle 头像，已有改动不覆盖。3066 复用内置 character.37，保留原专用规则及原面板。不要重复安装。
- [机制索引](../outputs/character-mechanics-420/README.md) 用作字段核对，运行时直接读取角色文件 skills[].effect。原始表是等级 120 面板。[美术索引](../outputs/art-assets/4.2.0-190/README.md) 提供头像来源。新增角色目前用静态头像代替战斗骨骼。没有导入整包特效、语音和养成。
- 145 名入册，其中 37 单独处理，128 名支持部分直伤，16 名仅展示。入场门槛为上线、常规 0#5 激情、两张一级牌和仪式齐备，至少一张有可识别的直伤。仅展示包括四名未上线、八名特殊资源、技能组不完整的诺谛卡，以及维拉、白朗姆、乌尔里希。以实际目录为准。
- 128 名角色中 607 条技能等级记录符合直伤筛选。用 targetLimit=1、正 damageRate、logicTarget 为 1/201/202 和描述中唯一出现的现实或精神创伤识别，暂按单体、双目标、全体处理。描述分类是近似方法，未逐卡核对。沿用 [r90 研究公式](R90_EVIDENCE.md)，暂不模拟全量克制、被动、条件、治疗、附加伤害、增益及特殊资源。标记“效果未实现”的牌照常消耗行动和处理激情，发 EFFECT_NOT_IMPLEMENTED 事件，不擅自换成攻击。
- 数据库与机制映射含更多原始字段。下一步按 behavior 和 condition 逐项实现，并用按实例隔离的状态和实战样本验收。新增特殊机制仍需编写对应处理器，不能由客户端派发类型自动推导服务器行为。

## 改动与验证

- app/src/engine/src/engine.cpp 新增 LoadAddons，先读单位再校验关卡，目录投影增加头像、目标和能力状态。app/src/engine/src/stage10805.cpp 保留原工厂入口名，改为按每个出场角色查面板和技能，支持混编、每人两张起手、各敌人独立选技。BuildWorldFromContent 继续按关卡槽位创建敌方。
- app/web/index.html、app/web/js/app.js、app/web/css/style.css 加入关卡选择、搜索、头像、能力提示和自动目标。app/tools/install_420.py 仅在本地导入。app/.gitignore 保护本地数据。app/examples/addons 下 ally.json、enemy.json、stage.json 为自编模板。app/data/addons 下 144 对本地角色与头像、训练场两份 JSON 和 README.md。
- app/src/tests/main.cpp 取消固定目录数量及排序假设，逐个检查可用扩展角色首张出牌。app/tools/local_ui_regression.py 增加训练场混编、搜索、头像容器、行动点和次回合统计验收。Release WebView2 81 项通过，包含无夹具的 10805 和训练场。没有逐一实测所有被动或全部技能组合。另在隔离目录验证三份示例的预览、重复角色拒绝。参考 work/r91-release-ui.log。
- STATUS.md、docs/ENGINEERING_LOG.md、BATTLE_ROUND_INTERFACE.md、INTERFACE_CHANGES.md、extensions/README.md、本文同步接入方式。数据、截图及解包材料不提交 GitHub。
