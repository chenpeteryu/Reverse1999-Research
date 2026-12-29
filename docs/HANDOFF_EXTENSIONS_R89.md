# r89 附加功能开发与联调任务书

> 实施记录（2026-12-29）：工作区已完成 H/U/S/C/Q 接线与验证，见 [docs/extensions/README.md](extensions/README.md)。正式 Rules 工厂仍未交付，正式 `local_start` 返回 `LOCAL_RULES_UNAVAILABLE`；测试夹具仅通过 `RE1999_LOCAL_FIXTURE` 显式启用。

本包交给宿主、前端、统计、内容和测试负责人。总 agent 负责主程序战斗逻辑与最终集成。请在现有 Reverse1999-Research 工作区开发，压缩包只用于查阅和测试，不能覆盖主工程。先读项目根目录 AGENTS.md、STATUS.md 以及本文件。旧手册中“仅辅助”的分工已被本次接手安排取代。

## 范围与依赖

- 总 agent 独占 app/src/engine、app/src/tests、主线工程和共享接口版本。负责 World、Rules、费用、目标、随机、行动顺序、中断、补位、结束、统计归因及累计。主线问题请交回总 agent，写明输入、期望与实际、matchId、revision、首个异常步骤。
- r89 已实现 LocalMatch::Handle。尚缺正式 Rules 的 Begin、EnemyChoices、Resolve、End 及完整敌方目标规则。正式数值、补牌、激情、额外行动均不能从本例推导。没有实际规则实例时，只能在明确标识的测试页播放夹具，正式入口应明确提示未接入。现有 preview、replay 两条路径须继续可用。
- 交付顺序为 H 确定宿主消息与生命周期，U、S、C 先用夹具独立开发，H 和 U 接回主窗口，Q 验收。跨模块变更由文件负责人合入。各组分别记录在 docs/extensions/组号.md，写明实际文件、目的、验证命令、结果、待办和回退。不要互相覆盖共享文件或修改主线源码。

## H · Windows 宿主和通道

责任文件为 app/src/win_host/ 下的 main.cpp、工程文件及新增桥接文件。负责创建和销毁本地对局、独立统计窗口、窗口关闭后资源回收、同一局串行调用。App::HandleWebMessage 分流，SendJson 返回。先检查消息类型再读字段，避免类型错误导致宿主异常。不要把 local_submit 送进旧 battle_round_request 缓存。

1. 待实现的宿主启动消息为 {"protocol":1,"type":"local_start","stageId":"stage.10805","party":["角色目录ID"]}。party 顺序为前排后替补，使用正式目录 ID。调用 BuildWorldFromContent(engine_.Content(), stageId, party)。失败返回构建错误，不覆盖现有局。成功后由主线工厂提供与 built.cards 配套的具体 Rules。工厂尚未交付时返回 LOCAL_RULES_UNAVAILABLE，禁止在生产代码引入测试 Script。
2. 宿主生成每局唯一 matchId 和可留档 seed，构造 LocalMatch(matchId, std::move(built.world), seed)。新局构造及首个 local_state 查询成功后才替换旧局。保留 Rules 与 LocalMatch 至该局退出。启动响应沿用 local_result。启动失败返回 ok=false、state=null、events=[] 和 error。local_start 不传给 Handle。
3. 其余四种请求在同一串行队列里调用 match.Handle(rules, request)，接收结果后释放锁再发送给页面。禁止从前端接受 HP、增益、费用、统计或队列覆盖。主战斗页面有推进权限。统计窗口只读，关闭不结束战斗。退出时丢弃旧局排队消息。
4. H 与 S 协作。新增宿主消息 stats_open、stats_close，均携带 protocol=1 和 matchId。检查场次后创建或复用独立窗口。首次打开、每次成功提交、重新打开均通过 stats_snapshot 发送 matchId、revision、statistics 和供显示的实体标签。未打开期间无需保存 UI 日志，直接取最新快照。只允许主界面发开关命令。以上生命周期消息属于待实现的宿主约定。

验收包括错误类型、旧局延迟消息、重复点击、并发推进、窗口关闭再开、重开一局后旧回包不污染，以及原外部回放不受影响。

## U · 主界面、编队与演出

独占 app/web/index.html、js/app.js、css/style.css。建议新增 js/local-battle.js。使用现有 send / onHostMessage 接入，单独保存 local 状态。用 renderBattleScreen、renderBattleHand、applyBattleStateHud、submitBattleActions 作为接线入口。外部回放的 battle_state 不能覆盖 local_result。编队同时展示总容量与前排容量，三人关支持第四名替补，四五人关无我方替补。总容量字段不足时向 H 请求目录扩展。

- 以 state.phase 为准，不用内层 battle.phase 驱动。start 发一次 local_step，select 显示 state.enemies 的头顶预告，按 actor 分组保留队列顺序。手动操作，禁用我方自动战斗。编辑、撤回、重排每次发送完整 opers，使用 draft.remaining 刷新行动点，不自行计算简化返还。一次只允许一个请求在途，连续编辑只保留最新待预览内容。确认时锁定经预览的同一序列。
- allies / enemies 用推进前的队列和 cursor 识别当前施法者，以返回事件呈现结果。取消行动不播攻击，重定向按 retarget.target 更新，replacement 按 out/in/position 换人。敌方直接行动，不展示选牌动作。多段看 segment，动画结束才继续。无事件也可能成功推进，逐步调度，禁止同步死循环。动画丢失用文本提示和可跳过的降级演出，不能阻止推进。
- end 仍需 local_step，finished 停止并显示“战斗结束”、最终统计及返回入口。无胜败推断、奖励、养成。失败停在原步骤，展示错误码，禁止自动重复提交。退出取消旧回调。

## S · 实时统计独立窗口

独占 app/web/stats/，自行提供 index.html、样式和脚本。原生窗口壳由 H 实现。以 statistics.rows 按 entityId 键更新整张表，显示双方、阵亡与替补各自记录。同名角色和同一站位不能合并。列为 damageDealt、damageTaken、healingDone。点击造成伤害展开 damageDealtByCategory 数组中的 category 和 gross，支持精神、现实、本源、未知。样例只约定 mental 为精神，其他类型保留原值，待主线给出映射。

按快照替换，禁止再次累计 events。吸收和溢出已在 gross，Absorbed / Excess 字段只作明细。持续伤害、反伤由主线决定来源。拒收旧场次和更小版本，相同版本重复展示不累加。重开窗口恢复、角色死亡不消失、新局清零、结束后可查看。夹具最后 A 总伤害 100、精神 100、治疗 80，E 承伤 100，S 承伤 0。

## C · 内容、资源与动画适配

负责 app/tools 下资源生成和校验脚本、独立资源映射表及 app/web/js/local-assets.js。不要直接改 U 的入口或覆盖正式角色数据库。以 entityId 关联实例，以 characterId 和技能 ID 查素材，给 U 提供加载、播放完成、错误与取消回调。先覆盖 10805、河盗与 37，再扩展。缺少素材显示可辨识的占位与日志。一次动作多次回调只完成一次。退出后释放纹理、动画和监听。UI 速度变化不得改变逻辑顺序。

遵循 RESOURCE_IMPORT_INTERFACE.md 和 HANDOFF_INTERFACE_ART_CONTENT.md。仅在本机处理已有合法资源，禁止把游戏音频、美术、解包文件、原表或内嵌数据提交到 GitHub。不要修改 original 或游戏安装目录。

## Q · 联调与回归

负责新增 app/tools/local_ui_regression.py，保留现有 ui_regression.py 作为回放对照。测试模式只在显式开启时消费 fixtures/r89-local-trace.json，按 request 和 response 配对，不接受任意操作伪造成功。使用包内 verify_trace.py 做离线检查。

| 场景 | 验收 |
|---|---|
| 首轮 | 预告先于玩家选牌出现，手动选牌可撤回，预览不改变正式状态 |
| 重复与乱序 | 重复请求不重播、不重复统计，旧局返回不覆盖当前局 |
| 行动和替补 | 先播我方，E 退场、S 原位入场，E 预定行动取消 |
| 统计 | 独立窗口开关、刷新、切局、伤害展开与最终数值一致 |
| 回合上限 | 第 20 回合完整执行，第 21 回合开始后只显示结束 |
| 回归 | 旧预览及 replay 仍可启动、选目标、提交、回放与结束 |

夹具只包含一条合成路径。简化牌、三人关补位、多段眩晕、合法目标随机重选、真实数值、资源绑定均需单独验收。按 Debug/Release、CLI、UI 分别报告通过与未测。不要关闭他人正在运行的程序。

## 提交约定

每组将独立源文件和记录交给总 agent 审阅。未经明确授权不推送。禁止 git add -A、git add .、github-tool sync，逐文件暂存和核查。验证截图、日志、联调 JSON、资源及压缩包留在 work。主线版本以本机 r88 工作树叠加 r89 为准，远端 82daf1f 没有这些新增文件。
