# R165 · 10-T3-Art-Mainline 美术增量

Ritual4/T3/T7 下 08 的 1053 个资源与正式 App 合并前逐一匹配。08 代码沿用 R159 三方合并结果。10 包 SHA-256 为 c6ce4231b023671ae7da328ddea6a7df3d43ccf4b5feef3168b076e5683577e2，SHA256SUMS 265 项通过。未重复安装 T7-Art-Fix。正式 App resources/interfaces/characters 下仅改动以下两组。

- character_3120/runtime.fragment.json 及 files/vfx/character.3120.skin.312002.vfx.skill1.04 的帧，柔化接地边缘。
- character_3070/runtime.fragment.json 及 files/vfx/character.3070.skin.307001.vfx.skill2.06 的帧，消除星光黑块。

先加 89 帧、替换两份清单，再按移除表核对旧哈希并查两角色 JSON 引用后移出 89 帧。复核 delta.json 180 项均为目标状态。回退使用原包 rollback 先还原旧帧再恢复清单，最后按 rollback_remove_paths 核对引用及哈希。未安装 checks 或修改代码、音频、角色机制。正式和研发的 app.js、presentation.js、projection.js 仍一致，保留 Type 3/7/42、伤害同步和相机投影。

正式 App 后台 WebView 抽帧均存本地 work/r165。shots/3120-06.jpg 与 11 帧采样显示光束落在敌方脚下地面，仍有细亮边，采用透明渐隐。beam1.log 及 beam1/natural-5.jpg 实战 31200111 第 558 帧 2683ms 两目标各出现 1582 和 1362，合计各 2944。focus/3070-01、05、10.jpg 为 30700121 单独指定 skill2.06 后的采样，未见旋转黑块。原 sample 指向 .03，不用作 .06 验收。非逐帧全覆盖。unit、verify 与 r156/r157/r159 脚本均通过。

贝丽尔 31340131 仍待美术与数据侧提供事件映射和分层，不推断绑定。生祭 UI 由角色机制 agent 负责。
