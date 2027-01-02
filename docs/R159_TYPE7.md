# R159 · Type 7 与位置回调

## 正式版演出

从 Ritual4/T3/T7/08-Type7-Mainline.zip 按 05 基线三方合并。交付清单和增量哈希均通过。正式版 Reverse1999-App 本地安装 character_3120 的 camera.json、runtime.fragment.json 和 1051 张 PNG。含 06，不含 07 生祭界面，不调整音频，未安装测试桥。资源不进入仓库。

- app/web/js/projection.js 将两类 Type 30 活动镜头的矩阵、角色世界坐标用于 Type 7，支持镜像、两侧最外单位中点和相机局部坐标。退出时释放，不可用时沿用旧定位。
- app/web/js/app.js 使用新投影和扣血事件匹配逻辑，保留实体面板、Type 54 行动事件和 TOTAL。
- app/web/js/presentation.js 补入 Type 42 对应命中时间。
- scripts/r159-projection.cjs 验证镜像、宽高比、深度、两侧、背景、裁切和退出。另运行 r156-projection.cjs 和 r157-operation.cjs。

实际窗口使用 --background，5 组 11 名角色各抽 1 个技能。3120、3052、3066、3111、3135、3147、3065、3072、3159、3070、3113 均有 world 投影记录，共 258 帧采样。日志 work/r159/live.log，目标窗口截图 work/r159/shots。另用正式版真实出牌，37 两个目标两段分别在同一毫秒记录 573、572，见 work/r159/shot2.log。未覆盖全部技能。特殊相机及关卡阵型附加偏移未实战验证，后者依赖 levelId 和 stanceIds。诺谛卡水平边缘已复现，伽菈波那黑块由交接方报告，两项留待 09 美术包。

## 位置接口改动

app/src/engine/include/re1999/mechanics/recipes.hpp 增加站位抽样、容量、按实体移位及事件数据。app/src/engine/src/stage10805.cpp 派发抽样结果和实际移动路径。scripts/r159-position.cpp 覆盖 8 组空位、交换、无效移动、资源上限和退场隔离。原版策略尚未确认，角色侧决定何时收取及消耗，未修改自动合牌。

# R159 · R158-01 位置机制与改写牌回执

位置资源用原有 team 资源池，每个位置使用不同键，空位同样可保存。角色或共享扩展自行定义前缀、上限与规则。不要用实体 ID 当作站位。

1. 脚本可读 ctx.capacity。返回 {op="samplePositions",count=5,excludeSelf=true} 从己方合法站位无放回抽取，包含空位，排除发起者所在位置。positionsSampled 回调中的 ctx.positions 为有序数组，实际数量不超过候选数。不得在同一回调反复抽样。
2. 示例 {op="resource",scope="team",resource="slot_"..pos,amount=1,cap=4}。按 ctx.charges.ally["slot_"..pos] 读取，缺省 0。到达上限时仅以资源事件的 ctx.delta 实际增量计。扣除时使用负数，必要时 upTo=true。
3. 位置变化后 positionChanged 派给移动实体，交换双方各一次。ctx.movement 有 from、to、path、initiator。path 不含起点，包含终点。移动不是退场，死亡补位不走此通知。共享扩展监听时用 ctx.owner 确定移动者。位置资源转为个人资源请由脚本返回相应扣除和授予操作，并以 resourceChanged 跟踪实得。经过与停留是否都消耗仍待原版证据。
4. 交互重排可在 beforeSelect 使用 choice 选择编号方案，在 choiceConfirmed 读取 ctx.choice.counts，按当前队列顺序依次发 {op="move",target="team",entityId=uid,position=pos,swap=true}。使用原有选项界面，按实际交换次数派发，不提供拖放或一次性静默排列。实体 ID 和已有行动归属不变。选项总数上限 32，多个步骤可拆分。
5. battle_rules.cpp 中 HadNotCombineEnchant 目前仅处理既有洛伦兹附魔。CombineCards 保留目标卡附魔、提升技能 ID，不继承被消耗卡的全部历史。ctx.original 和历史 original 是实际打出的卡在本次改换前的技能 ID，无法恢复合成前所有牌。按各阶 ID 集合并检查 ctx.enchants 或历史 enchants 区分 10016 与 10017。未证实禁合，不改原有合牌约束。混合附魔的继承与免扣优先级仍需补证。
