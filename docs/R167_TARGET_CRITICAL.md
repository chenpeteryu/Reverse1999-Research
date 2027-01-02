# R167 按行动与目标判定暴击

app/src/engine/src/stage10805.cpp 原先整张群攻共用随机数，现由每次行动的 ActionCriticals 根据目标实体 ID 保存首次暴击布尔值。不同目标按各自抗暴率独立抽取；同一张牌重复弹射、收尾、允许暴击的 segment 复用该目标结果。即兴咒语在本次施放范围内复用。保留本源默认不可暴击等准入规则、原有倍率与触发次数。治疗、独立附伤和周期结算未改。多个目标会消耗额外随机数，历史种子后续序列可能变化。

cast.critical 兼容首目标，cast.criticalByTarget 按实体列出判定，飘字与统计按各 damage.critical 为准。afterAction 的 Buff 回调仍用 anyCritical。

## 角色 agent

同一行动的附加段用 segment。第三类 Lua 提交多次独立行动时可返回下列操作，skillId 换成已注册的真实行动技能编号，n 为次数，按条件限制触发并避免递归。

```lua
return {ops={{op="directUse",cast=skillId,times=n,sameTarget=true}}}
```

每次出队独立 Resolve，重新判定各目标。追击用 react。仅需要独立附伤而不产生行动时沿用 damage.independentCrit=true。不可为普通多段每段都开独立暴击。正式 3120 的 sacrifice 仅做生命流失，不代表已实现生祭连击。由角色侧按真实机制接线，主线不硬编码。

app/tools/r167_regression.cpp 用第三类脚本连续派发两次同技能，48 个种子下 96 次双目标行动中 42 次两目标判定不同，48 对连续行动中 21 对同一主目标结果不同。另测 96 次八连弹射，逐段核对同目标结果。测试内容根需要 3066、3003 和 stage.test4。Release 全套测试通过。
