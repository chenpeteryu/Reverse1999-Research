# Reverse1999-Research 总 Agent 交接手册

## 接手先看

- 项目根目录为 `D:\Codex Programes\Reverse1999-Research`。在本机先看 AGENTS.md、README.md、STATUS.md 和 reports 下最新调查，确认其他 agent 正在处理的文件。GitHub 仅保存经过审核的代码和文档，无法仅凭克隆恢复游戏数据、界面素材和完整测试环境。
- [GitHub 私有仓库](https://github.com/chenpeteryu/Reverse1999-Research) 的所有者为 `chenpeteryu`，默认分支为 `main`，远端为 `origin`。[M0 首次提交 a183f30](https://github.com/chenpeteryu/Reverse1999-Research/commit/a183f30c65936f29da8a128a9895eba711d728b0) 收录 35 个文件。后文的 20 项变更记录对应 M0 开发前后差异，与首次入库范围不同。
- 优先完成 10805 关的本地完整流程。先让数据适配器提供 World，再接入已取证的 Rules，然后接宿主、动画和统计。原版研究任务由其他 agent 负责，细分见 [研究清单](仍需研究的原版机制.md) 与 [开发计划](PLAN_LOCAL_BATTLE.md)。未确认公式不要用临时数值代替。
- M0 验收记录包括 Debug、Release 构建和引擎测试通过，两个配置的示例回放逐字节一致，原界面回归 88 项通过、0 失败、18 张截图。298 个接受的效果类型中，181 个有处理器，117 个按 no-op 接受。此结果不能证明真实技能已完整还原。

## 已裁定的局内行为

1. 每回合开始先检查回合号是否超过有效上限。上限 20 允许完整执行第 20 回合，第 21 回合开始即结束。处理开始效果与补牌，敌方按行动点预排本回合行动并在头顶展示。双方共用行动点机制，各自维护预算，考虑连续行动等效果。
2. 我方手动先行，关闭自动战斗。放牌、撤回和重排必须实时重算。“简化”牌放入时立即补偿 1 点，普通 1 费牌因此净耗 0，执行时不得重复返还。双方行动一经排定，中途行动点变化不增删或重排行动。
3. 我方依序演出，敌方按预告直接执行，不另做出牌动作。敌方优先合法仪式，其余随机选合法牌。目标死亡后遵守嘲讽等限制随机重选合法目标。双方控制覆盖行动，受控的原行动完全停止，保留已结算部分。
4. 行动及连锁结束后补位，敌人按配置顺序，我方三人关替补填入原槽，四五人关无替补。任一方没有剩余角色、双方全灭或超时都只显示“战斗结束”。暂不发放奖励。
5. 必须另开实时统计窗口，按双方实例显示造成伤害、受到伤害、提供治疗，点击伤害展开精神、现实、本源等类型。计入护盾吸收、过量伤害和过量治疗。持续伤害归施加者，反伤归本次被攻击的反伤持有者。阵亡保留、替补分列、跨回合累计、新战斗清零。

## GitHub 提交流程

**禁止上传原版游戏资源及解包数据，即使仓库是私有的。** 包括 APK、客户端脚本及反编译文本、配置原表、角色和关卡数据、内嵌素材的 JSON、图片、模型、Spine、音频、抓包和提取报告。不要上传凭据、个人目录、构建结果、快照、补丁包或日志。禁止将上述内容改后缀、编码或嵌入源码、测试夹具和 Markdown 后提交。测试使用独立合成输入。

根目录 .gitignore 已按目录排除 original、extracted、database、outputs、reports、work、app/data、app/resources、app/examples 等。它不会保护已跟踪文件，也无法判断源码中的嵌入内容。app/web 等目录仍需逐文件检查。不要用 `git add -A`、`git add .`、`git add -f` 或 `git commit -a`。不要运行 `github-tool sync`，本机版本会自动执行 `git add -A` 和合并拉取。仓库已建立，无需再运行 init 或 publish。

### 1. 检查工具和远端

以下命令使用同一个 PowerShell 会话。工具位于 `C:\Users\ROG\CodexTools\github-tool`，不依赖系统 PATH。`github-tool.cmd doctor` 可诊断安装，`github-tool.cmd gh` 可转发 GitHub CLI 命令。已有登录时跳过 setup。若登录失效，优先使用工具目录的 gh.exe 进行网页登录，不要把令牌打印、复制到文档或写入 git remote。

```powershell
Set-Location -LiteralPath 'D:\Codex Programes\Reverse1999-Research'
$toolRoot = 'C:\Users\ROG\CodexTools\github-tool'
$tool = Join-Path $toolRoot 'github-tool.cmd'
$gh = Join-Path $toolRoot 'bin\gh.exe'
$env:GH_CONFIG_DIR = Join-Path $toolRoot 'config'
$repo = 'chenpeteryu/Reverse1999-Research'
$helper = 'credential.https://github.com.helper=!C:/Users/ROG/CodexTools/github-tool/bin/gh.exe auth git-credential'
& $tool doctor
if ((& $gh api user --jq .login) -ne 'chenpeteryu') { throw '检查登录账号' }
if ((& $gh repo view $repo --json visibility --jq .visibility) -ne 'PRIVATE') { throw '私有状态未确认' }
if ((git remote get-url --push origin) -ne "https://github.com/$repo.git") { throw '推送地址不符' }
if ((git remote get-url origin) -ne "https://github.com/$repo.git") { throw '拉取地址不符' }
git status -sb -uno
git -c credential.helper= -c $helper fetch origin main
if ($LASTEXITCODE -ne 0) { throw '拉取失败' }
if ((git branch --show-current) -ne 'main' -or (git rev-parse HEAD) -ne (git rev-parse origin/main)) { throw '先核对分支与未同步提交' }
git diff --cached --quiet
if ($LASTEXITCODE -ne 0) { throw '已有暂存内容，请与其他 agent 协调' }
```

如需恢复登录，运行 `& $gh auth login --hostname github.com --git-protocol https --web` 后重新核对。若只落后于远端，先确认没有会被覆盖的工作，再用 `git merge --ff-only origin/main`。若本地已有待推提交，逐笔检查 `git log --oneline origin/main..HEAD` 与 `git diff --stat origin/main HEAD`。不要自动合并、强推或重置他人的修改。

### 2. 明确选择本轮文件，先审再提交

以下为只更新交接手册的例子。按本轮实际文件改写 $files，每项只能是一个已确认的文件路径。多人同时编辑同一文件时用 `git add -p -- 路径` 逐块选择。若误暂存，使用 `git restore --staged -- 路径` 仅撤销自己的暂存，保留工作区改动。

```powershell
$files = @('docs/HANDOFF_M0_CORE.md')
git add -- $files
if ($LASTEXITCODE -ne 0) { throw '暂存失败' }
git -c core.quotepath=false diff --cached --name-status
git diff --cached --stat
git diff --cached --check
if ($LASTEXITCODE -ne 0) { throw '检查差异格式' }
git diff --cached
```

人工核对所有新增、删除、改名和二进制项目。范围应限定为本轮源代码、工程文件、合成测试与脱敏文档。若资源或凭据已进入本地提交，停止推送，先核对所有待推提交历史。仅在后一个提交中删除文件无法清除旧提交中的内容。

### 3. 验证、提交、推送、复核

代码改动按下文执行相关回归。提交说明写明修改目的，交接记录列出文件、原因、验证和未完成项。经授权上传时再执行下面的推送。命令只向当前进程提供凭据助手，不改动全局 Git 配置。

```powershell
git commit -m 'docs: update battle core handoff'
if ($LASTEXITCODE -ne 0) { throw '提交失败' }
$sha = git rev-parse HEAD
git show --stat --oneline $sha
if ((git rev-parse "$sha^") -ne (git rev-parse origin/main)) { throw '存在其他待推提交，先逐笔检查' }
git -c credential.helper= -c $helper push origin "$($sha):refs/heads/main"
if ($LASTEXITCODE -ne 0) { throw '推送失败，不要强推' }
$remoteSha = & $gh api "repos/$repo/commits/main" --jq .sha
if ($remoteSha -ne $sha) { throw '远端与本次提交不一致，请核对' }
git status -sb -uno
```

### 4. 本机回归与交接

在项目根目录运行 `.\app\test.cmd Debug` 和 `.\app\test.cmd Release`。分别使用 `app\build\bin\<配置>\x64\re1999_cli.exe` 执行 `validate`、`effects`、`replay --replay app/examples/battle-replay.example.json --with-events`。界面变更再运行 `.\.venv\Scripts\python.exe app/tools/ui_regression.py --port 9368 --shots-dir work/ui-check`，有现存宿主时不要强关。记录退出码和实际覆盖范围。纯文档提交检查链接、差异和文件范围即可。

本机修改程序后更新 STATUS.md、docs/ENGINEERING_LOG.md，接口变化同步 docs/BATTLE_ROUND_INTERFACE.md 与 docs/INTERFACE_CHANGES.md。它们可能引用本地取证材料，入库前需单独脱敏审查。给下一位负责人提供远端提交链接、逐文件修改目的、未完成问题和本地验证结果。

## M0 核心实现与分工

总 agent 请从 [battle_session.hpp](../app/src/engine/include/re1999/battle_session.hpp) 和 [可执行场景测试](../app/src/tests/battle_session_tests.cpp) 开始。当前 Windows 程序仍走预览或外部回放，已使用新的请求校验。独立 Session 已编入引擎并由测试驱动，尚未提供正式 Rules 实例，界面没有切到本地模拟。不要将测试 Script 配到生产环境。

## 两条执行路径

1. 现有回放保持由 RoundPacket 驱动。Win32 宿主在 battleMutex_ 内调用 PendingRound::Submit 校验并缓存，成功预览、成功回放才清空。整场回放运算期间状态已变化则拒绝覆盖。请求须携带当前 stageId、整数 round、opers 数组。数字目标按十进制字符串查候选，包含 0。无指定目标应省略 toId。这里没有假定原协议所有 0 的含义。重复提交拒绝，失败保留之前的有效请求。
2. 本地模式由独立 Session 直接提交状态副本和事件。一个实例对应一场战斗，由宿主串行调用。不要把相同结果再喂给 ApplyRoundPacket。将来需要回放导出时单独写转换器，对初始状态副本重放比较。此处刻意采用分段提交，使多段控制中断和实时演出共用一个时间顺序。

## 接入顺序

1. **数据接口负责人**将角色、敌人和关卡读入结果合成为 local::World。提供 battle.stageId、round、有效上限 limit、allyCapacity、enemyCapacity 和 battle.entities。实例 ID 在整场唯一，team 用 ally/enemy。在场为 inList=true、listType=normal、position 从 1 起且同队唯一。后备为 inList=true、listType=sub、isSub=true，按配置顺序排列。三人关我方最多一名替补，四五人关无替补。不要直接传仅含前排的旧预览。特殊单位先做显式适配。Session 构造时传入 seed，外层保存初始数据、版本、种子和操作序列。
2. **机制负责人**实现 local::Rules。Begin 负责开始效果、发牌、双方预算。EnemyChoices 返回继续追加一张时的合法候选，须考虑 planned 中已占用的次数和费用，耗尽返回空。核心在仪式优先的候选内随机选择，1024 是防止错误适配器死循环的保护值。目标候选等权时避免按目标数重复列入同一技能。Plan 可直接调用 PlanCards(world, operations, cardTable)，它复用引擎原有手牌和费用校验，只把 PlayCard 转成行动。移动与万能牌在手牌层处理。未证实的激情、额外费用等留在适配器。玩家多次 Preview 都从同一基态重算。
3. **技能负责人**实现 Controlled、Targets、Resolve 和 End。单体行动需带目标实例 ID，空目标代表无指定目标，群体筛选由技能处理。Resolve 每次只执行一段及其反应，返回 false 表示仍有后续段，下次进入前会复核控制。反制眩晕必须在本段写入状态。死亡应设 dead 并保留原槽到 Settle，复活应在连锁完成前清除 dead。回调只能修改传入的 World 和 Events，扩展状态放 mechanics，随机性使用 world.random。不要修改阶段、回合号和 isFinish。缺失能力抛出带角色、技能和机制的异常，不能伪造零伤害。
4. **宿主与界面负责人**新增显式 local 模式，保留 replay 分支。每场分配会话 ID，拒绝跨场消息。Start 调 Advance(rules, revision) 后从 State().enemies 读取预告。Select 期间每次编辑调用 Preview 并捕获异常，确认时 Advance(rules, revision, opers)。Allies、Enemies、End、下一轮 Start 使用无操作参数的 Advance。等待当前演出完成才推进，空事件也要按阶段继续。Finished 只显示战斗结束。错误停止推进并显示原因。新操作须使用界面收到的 revision，不能将旧消息改写为最新版本。
5. **统计负责人**只消费成功 Result.events。用场次 ID、提交后的 revision、事件下标去重。Amount::Emit 提供 damage/healing、source、recipient、category、gross、absorbed、excess。gross 已含吸收和溢出，只累加一次。持续伤害来源填施加者，反伤填本次受击的反伤持有者。独立窗口和累计存储另行实现。失败步不会发布事件，之前已提交的步骤不回滚。

## 未决边界

- 我方多槽同时阵亡且仅有一名替补时返回 UNRESOLVED_RESERVE_PRIORITY。没有可重选目标时返回 NO_LEGAL_TARGET。待裁定后实现槽位优先级与费用策略。无后备时按全灭检查。
- 新上场者不继承死亡者的行动。已锁定队列不因行动点变更而重排。多个仪式候选暂用相同随机选择逻辑。原版 AP、补牌和公式仍见 [研究任务](仍需研究的原版机制.md)。
- 错误回滚以一次 Advance 为界。Preview 和构造函数可抛异常。World 副本优先保证隔离，性能优化前先测量。跨工具链重放建议保存候选顺序与最终选择，不能只依赖种子。

## 文件变更与原因

| 相对路径 | 调整目标和影响 |
|---|---|
| app/src/engine/include/re1999/round_request.hpp | 新增 PendingRound 的只读查询、提交和重置接口，集中管理请求生命周期 |
| app/src/engine/src/round_request.cpp | 从宿主抽出字段检查、身份匹配、重复保护及封装，防止畸形字段被静默忽略 |
| app/src/win_host/main.cpp | 替换散落的缓存字段，加入整场回放提交前的版本检查，防止旧结果冲掉新状态 |
| app/src/engine/include/re1999/battle_replay.hpp | 校验成功后提供 resolved 操作序列，供本地计划使用 |
| app/src/engine/src/battle_replay.cpp | 修补整数目标跳检、过大无符号值和技能 ID 截断，返回实际操作，避免重复推算变化中的手牌下标 |
| app/src/engine/include/re1999/battle_session.hpp | 新增 World、Rules、Session、事件与统计数据约定 |
| app/src/engine/src/battle_session.cpp | 新增阶段推进、预告、锁队、控制、重选、补位、结束和失败隔离 |
| app/src/engine/re1999_engine.vcxproj | 将两个新模块编入库 |
| app/src/engine/re1999_engine.vcxproj.filters | 在 VS 里显示新增头文件和实现 |
| app/src/tests/main.cpp | 请求、整数目标、溢出、真实卡牌计划测试及场景测试入口 |
| app/src/tests/battle_session_tests.cpp | 新增独立合成场景，验证阶段顺序、控制、锁队、统计事件、回滚、替补和结束 |
| app/src/tests/re1999_tests.vcxproj | 编译场景测试 |
| app/src/tests/re1999_tests.vcxproj.filters | 在 VS 中显示场景测试 |
| app/tools/ui_regression.py | 有现存宿主时退出，避免误关同名窗口 |
| docs/HANDOFF_M0_CORE.md | 记录接入与回退方式 |
| docs/PLAN_LOCAL_BATTLE.md | 标出本轮实现与原计划的差异 |
| docs/BATTLE_ROUND_INTERFACE.md | 记录请求校验和本地分支边界 |
| docs/INTERFACE_CHANGES.md | 通知旧调用方适配必填字段及重复提交行为 |
| docs/ENGINEERING_LOG.md | 留存本轮构建与验证记录 |
| STATUS.md | 增加总入口，避免把可测试核心当成已接通的游戏 |

## 复核与回退

仓库当时没有提交。work/m0-baseline-20261229-160311/source.tar 是修改前的 app/src、前端 app.js、构建入口、docs 和 STATUS.md 快照，SHA-256 为 3A48EEA83DB53FBFA3169CE606B38B2DBED9EE682B71571B1CB344E20A74A878。它不含界面测试脚本，该脚本的旧版两处文本按本轮替换内容反推，已纳入补丁。不要整包覆盖其他 agent 后来的工作。

在项目根目录先执行 git apply --reverse --check work/m0-core.patch。若后续需要回退，先确认没有重叠的新改动，再移除 --check 执行逆向应用，最后重新构建。检查失败时逐块合并。work/m0-*.log、work/m0-*.json、work/m0-ui-shots 和 app/build 是验证产物，不属于源码补丁。
