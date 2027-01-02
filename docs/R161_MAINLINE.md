# R161 通用接口与角色接线回执

适用主线 49c2524 之后的 R161。只交付主线能力，角色负责人按下列说明修改候选并重测，勿覆盖正式程序。归档表示本批主线请求已答复，尚未开放的系统依赖见 02、05。

## R160-02 仪式识别与耐受依赖

持有者 buff 的 beforeAction 和 afterAction 均可读 ctx.event.ultimate、skill、target、extra。普通追加仍为普通，不能靠 extra 判断仪式。只选一个时点发奖，例如 afterAction，按 ctx.source 处理来源。角色方复测普通、追加普通、仪式三种行动。

灵感耐受度仍按项目决定暂不开发。没有击穿事件或本次击穿集合，禁止以破盾、属性克制代替。后续需提供关卡及目标耐受初始值与上限、适用灵感、扣减公式和修正、击穿阈值、恢复及重复击穿规则、行动标识与逐目标前后值、薪血角色资格来源。队伍已开启薪血不代表每位队员具备资格。实际发奖、回合限次、塑造与扩展同步由角色及扩展负责。

## R160-03 状态动态免耗

在加护的 buff 上声明 featureTypes=["SkillNoUseActPoint"]，仅普通牌用 NotBigSkillNoUseActPoint，仅仪式用 BigSkillNoUseActPoint。移除旧 editHand.freeAP=true，重开对局验证。预览与提交按当前持有者状态计费，不写卡牌 extraInfos，不覆盖其他免耗或附魔。驱散或到期后恢复，已提交队列不追溯。移牌仍按原规则计费。

## R160-04 立即行动和强制克制

choiceConfirmed 同步链可返回 {op="react",cast=技能号,immediate=true}。选牌前须先确认选择，立即行动及追击走主结算器后返回本轮选牌，不重排敌方，不消耗普通 AP。未标记的 react 保留原触发时序。不开嵌套 extraSelection，仍受每轮插入上限约束。
对应技能在 cast 返回 {op="forceAdvantage"}，或静态规则指定 on、skill。主攻击走正常克制判定与修正，随行动清理，不能用固定倍率替代。本源沿用原规则。主动触发的原版时点仍待角色方实录确认。

## R160-05 心相预留

第三类脚本使用 (u.psychubeBase and u.psychubeBase.crit) or 0，其中 u 为 ctx.units 中对应实体。尚未接入装备，默认空表。未来装备模块写入 mechanics.psychubeBase[entityId]，约定 crit 为小数比例，仅装备基础贡献，8% 写 0.08。请勿从最终面板反推。入场、仪式、临时增益不应翻倍，切换时按装备重建。

## R160-06 最右升阶

beforeSelect 使用 {op="upgradeHand",amount=1,selfOnly=true,rightmost=true}。在可升阶候选里取手牌数组末端，不抽随机数，沿用原位更新、附魔、能量及 cardUpgraded。lowFirst 同开则先筛低阶，无候选不操作。

## R160-07 按组免疫

免疫提供者的 buff 写 immuneGroups=[6002,6003,6004]。依据传入状态 group 拦截，发 immune，不写入、叠层或移除，不受 dispellable 影响。5111 保留。可与 immuneCategories 共用。删除旧的事后 consumeBuffs 补丁。

## R160-08 嘲讽与激情保护

持有者状态配置 featureTypes=["Taunt"] 或 ["GaugeLossImmune"]，可并列。嘲讽优先合法单体攻击，包括测试敌人；多目标、全体、弹射、契约强制、限定 targetGroup 不改。react/directUse 可声明 ignoreTaunt=true 跳过。多个合法嘲讽者沿用原目标合法性及随机规则。激情保护阻止其他实体经 resource 对持有者的负向 gauge 操作，自身消费和仪式支付不受影响。

## R160-09 激情偷取

对敌目标返回 {op="resource",resource="gauge",target="target",amount=-1,steal=true}。替换原先扣减和 gain 两个操作。按实际扣减给施术者结算，支持不足时只扣现有量、免疫、代收、上限、溢出。目标为零或免疫时不产生偷取收益。普通出牌自身所得激情单独记录。未引入未经核实的随机抵抗公式。

## 修改文件及验证

- app/src/engine/include/re1999/mechanics/buffs.hpp 增加状态特征与写入前的分组拦截。
- app/src/engine/include/re1999/mechanics/recipes.hpp 增加选项触发标识、强制克制、激情保护及转移、心相读取。
- app/src/engine/include/re1999/battle_session.hpp 和 app/src/engine/src/battle_session.cpp 保存普通反应队列，处理选牌期行动与动态 AP。
- app/src/engine/src/stage10805.cpp 处理升阶、嘲讽、克制及仪式事件。
- app/web/js/app.js 在即时确认后继续推进演出和结算。
- app/tools/r161_regression.cpp 为独立回归用例。使用 Release x64 的引擎静态库、app/src/engine/include、app/third_party，MSVC /std:c++20 /EHsc /utf-8 /MT /DNDEBUG，运行时传入含测试场及测试角色的隔离 App 路径。

Release 全量引擎和内容测试通过。独立用例验证最右升阶与随机状态、组免疫、嘲讽、独立免耗、实际偷取、强制克制后下一次群攻、即时行动与普通反应分离。均为模拟器回归，未逐角色实战或复核原版。
