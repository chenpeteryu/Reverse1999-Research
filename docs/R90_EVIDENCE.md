# r90 · 10805 单人战斗交接与证据

2026-12-29。运行 app/run.cmd，在编队中选择 37，启动本地战斗。清除环境变量 RE1999_LOCAL_FIXTURE 后走正式入口。只覆盖现有 10805、37、180201 内容。一个我方实例，敌方三人在场、两人后备。其余内容没有接入。主窗口手动选牌，统计窗口按实例显示，点击展开分类。关闭自动出牌。

## 已验证范围

- WebView2 实测无夹具启动、手牌和预览、花完 AP、提交、精神和本源分类、三名河盗分别造成伤害、首轮战斗结束。当前面板 4380 HP，三次无暴击、无坚固、无伤口的直接伤害合计 (1285−400)×1.5×1.2×3 = 4779。不要把脚本加血测试当作正常编队可持续游玩的证据。
- 独立统计窗口实时更新、展开、关闭、重开清零、受控取消、补位与治疗由合成轨迹覆盖。实际关卡没有治疗角色。旧回放仍独立。当前统计沿用逐次向下取整的 gross 整数，含溢出。精确伤害和溢出在 rawAmount、rawExcess，剩余 HP 小数存于 World.mechanics.hp。以后如需总计后取整，改统计累计层。
- 无完整角色养成、多人编队或完整状态系统。37 暂启用全部洞悉被动。连续行动只识别现有 I 标识。头顶预告由宿主 enemies 投影提供。上限检查在 Begin 前，超限不触发下一次状态结算。有效目标在行动开始时重选，同一行动各段不改目标，结束后按位置处理空位。追击目前在原行动内完成，独立结算边界待核。

## 证据与分歧

1. MuMu 哔哩哔哩客户端 com.shenlan.m.reverse1999.bilibili 4.2.0 (190)，24 个 dat 与 original/20261229-091723/luabytes/luabytes 的 SHA-256 一致。只读。当前 app/data 正式定义仍来自 4.1，未做全量升级。保留配置、脚本、资源在本机。
2. work/r90/CharacterTipView.lua 620–627 与 extracted/420-configs-lua/configs__fight_const_config.lua 常量 11–14 支持技巧每 30 点增加 1 个百分点暴击率，每 20 点增加 1 个百分点暴伤。[玩家换算](https://www.taptap.cn/moment/416556906220356009)亦如此。客户端显示不能证明服务器计算顺序。最终暴击率减抗暴，整张牌公用一次判定。本源通常不暴击，37 洞悉例外。溢出转换留给具体角色。
3. [伤害乘区研究](https://www.taptap.cn/moment/472076228841439859)支持普通伤害暂用 (攻击−对应防御×(1−降防)×(1−穿透))×倍率×(1+创伤加成−减免)×威力区×克制区×暴击区。百分比调整防御后扣除，未证实防御本身转换为百分比减伤。按用户裁定无最低伤害，舍弃[另一攻略](https://www.mobbang.com/mb/80368.html)的保底。普通克制默认 1.3 可覆盖，当前 monster_config 180201 对应中性，取 1。本源跳过常规防御与增减伤，另算本源区。当前关卡没有全量乘区样本。
4. skill_buff_config 中 302 坚固为受创减免 25%，按受击次数消耗。306601311、306601312 分别为攻击和本源加成，2220004 为剧毒伤口，5112 为重伤。伤口按已有层触发再追加，刷新、重复层和先后次序待实测。[37 追击资料](https://res1999.huijiwiki.com/wiki/37)与 work/battle-analysis/extracted-char37.json 用于追击倍率。FightCardDataHelper.isDiscard 只确认 10004 标记，222000341 回合结束标记手牌并发出 DISCARD_TIMING_UNVERIFIED，暂不主动删除。不要将标记当成已验证的弃置结算。
5. [手牌记录](https://www.ldplayer.tw/blog/19540.html)支持后续 1/2/3 无替补/3 带替补/4 人上限 4/5/6/7/8，5 人未知。按用户裁定首轮每人两张，此关只一人，后续先仪式再普通，合并后不补抽。手牌超过上限保留并减少下次抽牌。仪式默认占位，特殊豁免另做。移牌、合牌各得一点激情，可叠加。主动撤回只改预览，受控取消不返还，锁定后不因 AP 变化改队列。敌人各自使用自己的 AP，仪式优先，其余随机一级。
6. F 组为状态。按用户暂定在回合开始依添加顺序处理持续时间和到期，当前只做伤口、重伤计时。[中毒资料](https://res1999.huijiwiki.com/wiki/洁西卡)和配置 30560101 明写回合结束，不能统一把持续伤害改到开始。后续将持续时间、自然触发、角色主动引爆分开。待接入的护盾各自计时、同时扣减、最高值显示，持续伤害锁面板归施加者，反伤归受击持有效果者，吸血以实际伤害为基数，治疗同区加算跨区乘算。

## 文件与分工

- app/src/engine/include/re1999/stage10805.hpp 和 app/src/engine/src/stage10805.cpp 新增关卡规则、手牌上限、伤害模型。re1999_engine.vcxproj 及 .filters 注册源文件。
- 同目录 battle_rules.hpp/.cpp、battle_replay.hpp/.cpp 回传合并所属实例，battle_session.hpp/.cpp 处理激情归属、提交限制、目标锁定和补位顺序，local_match.cpp 增加 draft.canSubmit。旧调用可不接收合并列表。
- app/src/win_host/main.cpp 接入 CreateStage10805。app/web/js/app.js 消费 canSubmit、仪式自选目标、提示研究边界。app/src/tests/main.cpp 增加公式和种子整局测试。app/tools/local_ui_regression.py 将无夹具分支改为实际战斗验收。
- STATUS.md、docs/ENGINEERING_LOG.md、BATTLE_ROUND_INTERFACE.md、INTERFACE_CHANGES.md、PLAN_LOCAL_BATTLE.md、extensions/README.md 和本文同步入口与验收范围。r89 文件历史见 [分组索引](extensions/README.md)。
- 下一步先补正式队友与养成数据，由内容适配层通过 BuildWorldFromContent 接入。扩编前将单人 mechanics 的灵光、坚固、增益按 entityId 隔离，首轮按角色分别抽两张。宿主只负责推进，页面只提交 opers 并使用服务器端预览，统计只消费成功提交事件。逐项对照实战伤害、弃置和状态时点，避免用测试值替换正式配置。
