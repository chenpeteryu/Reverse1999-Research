# R180 发牌、咒语盒及 R179 接口

## 使用与规则

战斗右上角打开咒语盒，查看全队剩余总数及每种基础咒语数量，点击卡面看角色和说明。Esc 或关闭返回。此界面只读，未提交的选择不会扣库存。

在场一至五人分别为 4、5、6、8、10 张，三人有活替补为 7 张。仪式优先，预定牌随后加入，不占位牌不计容量。普通起手将自然发牌根技能全队打乱后循环填空位，单人 ABAB 或 BABA。发牌前完成死亡补位。每回合填满、合牌，再按空位补一次并合牌结束。调校按同阶及剩余库存重抽符合条件的手牌，只合牌一次，不再补。全队共享库存每种 8，发牌和合牌不扣，实际主动使用一张普通牌扣一份，合成或升阶仍扣原根一次，余额最低 0。按剩余数量加权，全部用完重建。退场移除，补位新建，位移不变。机制生成牌默认不扣，生成基础技能时可传 consumeStock=true。Lua 读取 ctx.deck[单位ID][基础技能ID字符串]，不要用显示阶次反推库存。

## R179-01 咒语区

手动出牌的 draft.actions[i].payload.handPosition、行动区条目及 Lua ctx.handPosition 提供 left、right、total，左右均从 1 起，按该步移除前的手牌计算。额外、重放看 ctx.extra、ctx.replayed，无位置时不应用区域。挂在受益者的 buff 可带 handArea={width=3,rightRank=1,leftTurns=1,categories={"enhancement"}}。四张范围改 width=4。区域随状态消失。右区使用下一阶技能数据，保留选牌、目标及费用，ctx.original 取原技能，baseRank/effectiveRank 分别读原阶和生效阶。仪式不适用，无下一阶的牌不升阶。左区仅延长本次主动施加且类别匹配的有限状态，不追改旧状态。重叠同时生效。计数及分支由角色实现。

## R179-02 共享逐击

角色 program.signals 订阅 sharedHit。在场同队监听者含施法者自身均可收到，角色自行检查被动条件。ctx.sharedHit 含 instance、skill、target、index、total、last、critical，按实际主伤害事件计，飘字不拆。普通击对目标走原 addBuff。末击按各目标层数返回 {op="sharedStrike",victim=敌方实体ID,rate=0.8} 等，每条用同一份团队面板追加精神 segment，不另开行动或递归触发 sharedHit。倍率在返回前按层数算好。附伤请求在本击回调结束后处理，若同时返回清层操作，清层会先于附伤落地，影响防御的状态需注意时序。未开放改写主击目标。请勿同时用 allyHit 重复计数。

## R179-03 委托仪式

afterAction 返回 {op="delegateRitual",caster=友方实体ID}。ctx.units[i].ritualInfo 提供 skill、cost、gaugeType、canDelegate，rituals 保留候选列表。仅单一普通激情仪式，特殊能量、多仪式、自动或手动专用仪式不接管。执行时仍检查存活、控制和使用封锁。委托为非额外行动，无手牌及 AP 消耗，按实际激情全付，完成返还不超过正常费用，reason 为 ritual 和 refund，消耗读 spent。ctx.delegatedRitual 标识委托，避免自循环。仪式已有明确目标模式时可读 ctx.targetShape，未知不猜。角色侧自行选人及限制触发。

## R179-04 启示

beforeSelect 返回 {op="improvise",each=1} 给带牌库来源的非临时普通牌逐张加点，含留牌，受单卡上限约束。roundStart 可用 {op="improvise",overflowToCritDamage=0.5} 仅给本轮共享攻击加溢出转换系数。sharedPanel 在团队面板构建前触发，可根据 ctx.units 的 shield 和当前状态返回 {op="sharedStats",modifiers={crit=0.1}}，修正只作用于该次共享攻击。逐击监听同 R179-02。

## R179-05 对侧行动监听

enemyAction 在对侧完成行动后触发，含普通攻击和辅助，读 ctx.actor、skill、target、extra、origin。角色侧按需返回 {op="react",cast=自身技能ID,counterTarget=true}。取消不触发。enemyPhaseEnd 在普通敌方队列耗尽后、轮末清理前触发一次，可用 react 配置 priority="boss" 等既有规则。仅我方额外回合不触发。请撤掉原 teamAttacked 和 roundEnd 的重复路径。监视层数、触发判断及选敌由角色包负责。

## 文件和验证

- app/src/engine/include/re1999/battle_rules.hpp、src/battle_rules.cpp、src/battle_replay.cpp 记录牌库来源、合并继承和选中位置。
- battle_session.hpp、battle_session.cpp 调整发牌前结算、队列及对侧阶段结束时机。
- mechanics/buffs.hpp、inspiration.hpp、recipes.hpp 和 src/stage10805.cpp 实现以上接口、发牌和库存。
- app/src/tests/main.cpp 更新单人起手及锁定断言。app/web/index.html、css/style.css、js/app.js 增加咒语盒。
- 专项探针 work/r180.cpp 使用 work/r166/app 隔离样本，另有后台五人队截图 work/r180/fullshot/box.jpg。角色包未替换，角色原始数值与组合需由角色侧联调。
