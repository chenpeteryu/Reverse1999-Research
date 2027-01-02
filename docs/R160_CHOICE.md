# R160 主线接口与角色接入

## R159-01 · 手动选择

角色在 beforeSelect 发出以下操作，每轮资格、剩余选项与仪式解锁由角色脚本维护。不要直接修改正式包里的其他角色。

```lua
{op="choice",key="tech",required=true,total=1,layout="cards",
 label="神秘术升华选择",confirmLabel="升华",
 options={{id="motor",label="质量加速",skill=30860111,rank=1,limit=1,description="填写本次升华效果"}}}
```

required 默认 false。必选只允许在场我方且不可 repeatable。按登记顺序确认，各角色独立 key。即使只有一项也须点牌再确认。Esc 无法跳过，可退出战斗。确认前禁止出牌预览、调律及空提交。单选无目标支持 cards 布局，仪式选项传 ultimate=true。缺图显示阶数与名称，图片查 resources/card-ui/index.json。当前缺 30860142 动能守恒，请美术补索引和图。露西示例 adapter.lua 基于 R159-01 增量，说明为候选摘要，角色负责人核对文案并合并选择部分，勿覆盖新逻辑。未包含测试注入的电能。

## R159-02 · 发牌

choice 可设 expireRound=true，下一回合开始清除过期项。默认保留。choiceConfirmed 及同步派生链内用 {op="create",card=31600113,copies=3,enchant=10017,immediate=true}。直接入手，返回 cardsGranted，保留附魔，不自动合牌，不占下一轮待发队列。允许超过正常补牌上限，下次按剩余手牌补牌，沿用 ignoreHandLimit。单次 1–64 张，目的容器最多 128。其他时点或不声明时仍排入 nextHand。原版时点仍需角色方核实。

## R159-03 · 攻击扣层

buff 使用 stacking="refresh",trigger="afterAttack",modifiers={damage=-0.25}，设合适 cap，按 layers 记录次数，勿再传次数 count。双方普通攻击技能及基础敌人攻击结算后各实例扣一层，多目标多段一次，最后一层 expired。常量属性仅计一次。纯辅助不会触发。仅按主线攻击动作识别，独立伤害、持续伤害不单独扣层。

## R159-04 · 随机升阶

beforeSelect 返回 {op="upgradeHand",amount=2}。从在场同阵营可升阶普通手牌按战斗种子无放回抽取，不足取实际张数，原位只改 skillId，保留附魔，不触发调律、合牌。每次 cardUpgraded 含 actor、owner、index（从零起）、from、skill、powerSpent。
仅本人低阶优先示例 {op="upgradeHand",amount=128,selfOnly=true,lowFirst=true,repeatCard=true,powerCosts={2,3}}。每次重算可负担候选，同阶随机，扣调用者灵光，允许同卡再次升阶。amount 为最大步数 1–128。

## 文件与职责

- recipes.hpp 登记选择、即时发牌和升阶操作，stage10805.cpp 负责顺序校验、过期、退场、随机抽牌和攻击完成时点。
- battle_session.cpp 在结束时清空选择，buffs.hpp 实现攻击扣层和固定属性。
- web/js/app.js 与 web/css/style.css 负责阻塞弹窗、卡面选择和确认。正式程序同步这两份网页文件及 re1999_win.exe。
- 主线交付通用能力，角色脚本和美术包由对应负责人合并。
