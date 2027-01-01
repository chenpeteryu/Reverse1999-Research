# R139 即兴咒语美术合并

基于 R138-ASFD-Inspiration-Handoff-v2.zip 的演出脚本、样式和本地烘焙资产。旧版程序与角色定义不覆盖正式版。无 C++、倍率、目标选择、行动队列生成或角色规则变更。音频忽略。

- app/extensions/inspiration/asfd.js 和 asfd.css 负责卡面、点数、发射源、飞弹及命中。以实际即兴咒语主伤害事件绑定目标和飘字时序，不对反伤补发飞弹。没有有效目标时不虚构攻击。
- app/web/index.html、js/app.js、js/battle-hud.js 引用表现层，沿用原行动区最后一格和现有计入点数。没有单独添加手牌或重复生成技能。艺术层不写入战斗状态。
- scripts/install_inspiration_art.py 从研发目录已有的 card-ui/asfd 和本地角色 3108 烘焙目录安装到 app/extensions/inspiration/art。50 种特效，2972 张分层帧。运行时不要求加载 3108。素材按 .gitignore 仅保留本地。
- scripts/test_package_logic.py --hud-only --formal-web 在隔离角色规则下核对行动区末位、点数、命中图层及下一回合。参考 work/r136-queue.png，实测 work/r139-queue.png 和 work/r139-impact.png。覆盖默认表现，不等于全部皮肤实战验收。
