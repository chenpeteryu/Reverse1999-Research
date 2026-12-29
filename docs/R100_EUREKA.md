# 灵光接口与核验记录

4.2.0 / 190。本轮聚焦五人组中拥有灵光槽的 37 和 6，队伍共享机制及其他角色按已支持的触发点接入。没有启示被动也可使用个人灵光。

## 数据依据

- 本地 extracted/420-lua-src 中 FightEnum.PowerType.Power 为 1，FightPowerInfoData 读取 powerId、num、max。FightWorkEffectPowerChange 取目标变化前后数值，FightWorkEffectPowerMaxAdd 处理上限变化。客户端回放接收结果，不能单靠播放代码推导服务端条件。
- database/characters/4.2.0-190 下角色 identity.powerMax 提供基础上限。现有 11 份灵光配置中，37、6 等为 1#5，纸信圈儿为 1#6。曲娘、牙仙、露西无此槽。露西获得电能要监听其他角色的灵光净增长，不要给她虚设灵光。
- 30660131 的 50017#1#2 和 30660141 的 50017#1#1 共同作用。补充算式查完整 skill_effect_config_1 的 30660181。[37 实测资料](https://www.taptap.cn/moment/465893081384750008) 交叉核对仪式 +3、上限 5、溢出丢弃、受控暂缓和追击不再获得灵光。
- 30790111–13 的条件 180210#2#1#4，30790121–23 的 180208#1#1#5 及 50017#1#-5，30790131 的 10012#750#4#2#4#6 与 50017#1#-6。按基础技能处理，未核实塑造替换。按已识别状态计数的范围见五人计划。

## 修改文件及调用约定

- app/src/engine/src/local_world.cpp 从当前已见的两种 powerMax 格式建槽。状态唯一来源为 EntityRuntime.powerInfos[1]，复用现有 BattleStateToJson，回放协议保持原样。英雄激情仍是 exPoint，卡牌启示仍是 CardState.energy。
- app/src/engine/include/re1999/stage10805.hpp 与 app/src/engine/src/stage10805.cpp 提供 Eureka(unit) 和 ChangeEureka(world,unit,delta,events,reason)。正数加至上限，负数需全额可支付，无槽、离场、死亡或不足时不扣费。使用返回值决定是否执行支付奖励。不要直接改 num 或重复计入启示。
- powerChange 记录 actor、powerId、before、after、delta、overflow、inspiration 和 reason。只用正的实际 delta 触发获点监听。消耗仅在己方已激活启示时按实际消耗量进入待分配池，溢出不能用作实际获得。入场上限修正只执行一次，记录 powerMaxAdd。已移除本地全局 eureka 和专用 energy 字典。
- 37 在行动结算后与回合开始检查满槽，若受控或无目标不支付。额外行动的生产者须使用内部 Action.payload.extraAction=true，经 Resolve 成功结算才给其他友方 37 加一点。不要把多段伤害、合卡、纯附伤或动画回调当成额外行动。补充算式直接调用 Attack，避免自身递归。本轮也将仪式数维感知从 37 独享修正为各在场友方分别持有。
- app/src/engine/include/re1999/support.hpp 将 6 的职与责注册为指定友方。stage10805.cpp 按消耗成功与否赋予强化，未实现的随机增益和驱散保留明确提示。
- app/web/js/app.js 从权威状态读取角色灵光当前值与上限，显示数维感知、启迪和咒语强化，记录灵光变化。app/src/tests/main.cpp 增加真实角色配置下的上限隔离、失败支付、仪式、溢出、追击、友方额外行动和启示转换用例。

## 边界与下一步

阿莱夫从独立字典迁至同一灵光槽，支持回合加点、支付和概率返还。芭卡洛儿、鹭鸶剪、库珀花环等接入部分入场、回合或支付行为。其余角色还需补齐各自的专属条件，包括北方哨歌、蘑菇、四重奏、极光冕等，未通用解释全部 50017 或复合行为。6 的状态种类计数目前只覆盖已识别状态。37 的友方额外行动已有接口与合成测试，曲娘、露西实际触发链及受控解除的精确时点仍待对局验证。详细依赖见 [五人计划](R100_FIVE_CHARACTER_PLAN.md)。

## 界面依据

直接读取 FightNameUI、FightNameUIPower，powerId 为 1，layout/energy 下按 max 创建 energyitem，前 num 个点亮。ui/sceneui 的 fightname.prefab 中血条宽 134，灵光行宽 130、高 9，bg 与 light 为 24×12 的可拉伸图。检查 ui/ui_share_1 空槽及本地亮槽像素，亮槽的主色为 #7d97b6 和 #8293b5。energyitem_open 长 1.7 秒，energyitem_close 长 0.5 秒。app/web/js/app.js 与 app/web/css/style.css 按这些参数实现分格、逐区间亮灭及悬停读数，同时接入回放。CSS 近似发光，不复制原图和 Unity 动画。未使用 B 站视频。

本地验证使用 app/test.cmd Release、app/test.cmd Debug、node --check app/web/js/app.js 和 work/r100ui.py。两套引擎回归均通过，窗口 95 项通过，含 37 开局五个空槽及行动后点亮。未在原版进行逐回合数值对照。

混编补测 work/r100six.py 共 96 项通过，界面截图见 work/r100six-shots/08_training_round.png，37 为 1/5，6 为 2/6。
