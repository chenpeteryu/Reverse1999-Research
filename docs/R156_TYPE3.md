# R156 多段命中与演出接入

正式目录 D:/Codex Programes/Reverse1999-App。来源 Ritual4/T3/05-Type3-Mainline.zip，基线 R153。只同步演出代码和本地资源，不安装测试桥。

- app/web/js/app.js 三方合并逐段命中、血条与退场时序，保留 R155 的 cardTotal 和 showTotal。分段只影响表现，技能仍由战斗逻辑结算一次。
- app/web/js/presentation.js 同步演出事件调度。
- app/web/js/projection.js 处理选择、挂点、Type57 事件和材质恢复。
- app/extensions/inspiration/asfd.js 更新裂变发射与飞行衔接，去掉交付版音频播放。研究区旧草稿保存在 work/r156/original/research-asfd.js。
- scripts/r156-projection.cjs 是投影回归用例，研究目录运行 node scripts/r156-projection.cjs。
- 正式版 resources/interfaces/characters 下 28 个角色包及 resources/presentation/fission 共 24842 个文件逐项通过清单哈希校验，均独立存放。更新前配置和脚本见 work/r156/original。资源与本地测试截图不入 Git。

四份脚本通过语法检查，投影用例通过。正式版后台 stage.test4 使用 3066，观察到 305 + 306 + 916 = 1527，随后三个敌方行动各显示 10。截图 work/r156-total.png，日志 work/shot156.log。未全量重跑交付方样本。后续美术复测 J 仪式斩击位置、曝光、镜头偏差，混合弹射、追击及致死时序另测。
