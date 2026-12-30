# 本地关卡接入与四人、五人测试场

在 app/resources/interfaces 下按下列相对路径安装两个 UTF-8 文件，重启 app/run.cmd，选择「四人测试场 · 三目标」，编队选满四人进入。也允许少人测试。依赖本机已有的 enemy.180201 外观。无需复制图片或修改主程序。

## 关卡

使用唯一的 stage.<后缀>，目录建议 stage_<后缀>。playerMax 是我方在场上限（1–5），roleNum 是编队总人数上限，默认等于 playerMax，仅三人场可额外带一名后备。monsterMax 是敌方在场上限（1–4）。enemies 按槽位列出 1–64 个已注册敌人 ID，重复引用会生成独立单位。maxRound 为 1–999。换敌人只改列表即可。


`stages/stage_test4/definition.json`

```json
{
  "format": "local-v1",
  "kind": "stage",
  "id": "stage.test4",
  "name": "四人测试场 · 三目标",
  "playerMax": 4,
  "roleNum": 4,
  "monsterMax": 3,
  "maxRound": 20,
  "enemies": [
    "enemy.900003",
    "enemy.900003",
    "enemy.900003"
  ]
}
```

## 五人场

与四人场共用下方测试敌人。五人同时上场，无后备，基础行动点 5。五人存活时按测试规则补至 10 张再合牌，合牌后手牌可能少于 10 张。

`stages/stage_test5/definition.json`

```json
{
  "format": "local-v1",
  "kind": "stage",
  "id": "stage.test5",
  "name": "五人测试场 · 三目标",
  "playerMax": 5,
  "roleNum": 5,
  "monsterMax": 3,
  "maxRound": 20,
  "enemies": [
    "enemy.900003",
    "enemy.900003",
    "enemy.900003"
  ]
}
```

## 测试敌人

number 生成 enemy.<编号>。新敌人需分配独立编号和连续七个技能 ID（从 skillBase 开始）。artFrom 引用现有外观。普通技能各三阶，仪式一阶，rates 使用千分比。保留三组以满足 local-v1 校验。

可选的 ai 字段 random-basic 只让敌人使用第一组一阶技能。每次行动执行时随机选择一名合法目标，不暴击，不用仪式。示例为现实普攻，100 攻击 × 100%，双防为零，无自带减伤或被动。我方正常结算防御、护盾等，掉血可能低于 100。省略 ai 沿用默认行为。


`enemies/enemy_900003/definition.json`

```json
{
  "format": "local-v1",
  "kind": "enemy",
  "name": "测试单位",
  "number": 900003,
  "skillBase": 90300000,
  "artFrom": "enemy.180201",
  "ai": "random-basic",
  "stats": {
    "maxHp": 10000000000,
    "attack": 100,
    "defense": 0,
    "mdefense": 0
  },
  "skills": [
    {
      "name": "普攻",
      "type": "reality",
      "rates": [
        1000,
        1000,
        1000
      ]
    },
    {
      "name": "普攻",
      "type": "reality",
      "rates": [
        1000,
        1000,
        1000
      ]
    },
    {
      "name": "普攻",
      "type": "reality",
      "rates": [
        1000
      ]
    }
  ]
}
```
