# R117 特效制作交接

项目根目录 `D:\Codex Programes\Reverse1999-Research`。请负责资源制作、按包绑定和实机截图验收。不要把角色编号、技能编号或骨骼名写进主程序。需要新增渲染能力时交回主线。音频忽略。美术、解包数据、截图和本地角色配置不提交 GitHub。

## 先读

- `work/R117-All-VFX-Handoff-v1.zip` 提供 runtime、clip-metadata、manifests 和 evidence。当前本地八个包已经装好，无须整包覆盖。详见 `docs/R117_VFX_COMPLETION.md`、`docs/R117_VFX_SCALE_AUDIT.md` 和 `docs/R99_UNIQUE_TIMELINE_GAPS.md`。
- 105 项默认皮肤活动绑定中已安装 101 项，40 项读取烘焙正交尺寸。不要把 639 个非默认或未绑定资源算入这 4 个阻塞项。
- 原始安装脚本 `python scripts/install_r117_calibration.py` 用于未改动的 R117 基线，按文件核验后才安装，保留已有定位配置。改过帧包或镜头后不要强制覆盖。

## 按包接入

在 `app/resources/interfaces/characters/character_<数字>/camera.json` 保留 world-camera-v1 的 tracks，追加以下同级字段。没有镜头可用空对象 tracks。键替换成 runtime.fragment.json 内 effectAssets 的确切 assetId。示例为不同资源，勿直接写入正式包。

```json
{
  "format": "world-camera-v1",
  "tracks": {},
  "vfxOrthoSize": {"sample.follow": 8},
  "vfxBindings": {
    "sample.follow": {"space": "bone", "bone": "mount_name"},
    "sample.floor": {"space": "root"},
    "sample.scene": {"space": "screen", "x": 0.5, "y": 0.5, "widthVh": 150}
  }
}
```

- 先由 effectAssets.anchor 决定 caster 或 target，root 跟随脚底，bone 跟随 Spine 世界坐标并考虑镜像。骨骼不存在时回到原角色中心。骨骼必须是实际 bone 名，不可直接假定 slot 名可用。只跟随位置，不继承旋转。飞行效果保留原轨迹。
- screen 以视口左上为 (0,0)，右下为 (1,1)，固定宽度必填。root、bone 可选固定宽度，否则随投影高度变化。widthVh 范围 (0,500]，图层 scale 仍会相乘。图像内部锚点沿用 asset.anchor。vfxOrthoSize 用 report.finalOrthoSize，不填被截断的 scale。vfxBindings 优先于历史 vfxRootWidthVh。
- 入口为 app/web/js/projection.js 和 app/web/js/app.js。先运行 node scripts/test_vfx_bindings.cjs，再重启 app/run.cmd。检查 .skill-frame 的 data-asset、data-entity、data-space、data-attached，骨骼找不到会显示 false。通用数学测试无法替代逐技能实机检查。

## 仍需处理

1. 37 unique.01 原审计宽 298.46vh。2170ms 的 R107 矩阵投影角色高约 71.93%，审计表为 25.50%。现存 vfxRootWidthVh 149.72 仅为临时参考。请核对角色原点、CameraDistance、镜头起点、全屏层和遮挡，不把单帧宽度当整段真值。unique.02 需验证 special1 对应骨骼并绑定。核对隐藏、UI、额外 Spine 飞下和退场复位。基线在 work/vfx-scale-audit/r117/probe-log.json 与同目录截图。
2. 3053 other.02、3134 other.01 缺角色 RenderTexture 和遮罩输入。请明确输入格式、遮罩和合成方式，不能交空白帧。3134 unique.04 和 3139 unique.03 为纯 Mesh 场景，需要带相机的场景烘焙或提交主线渲染需求。
3. 八角色逐技能检查起始、命中、峰值与结束，覆盖镜像、多目标、不同窗口比例、角色移动和中断后的清理。交回按角色目录的增量文件、绑定清单、前后截图、实测宽度、缺项原因和主线需求。未实测写待验收。

## 手牌资源另包

R117 特效包和 R114 四角色美术包没有找到独立的手牌图案与类型标识目录。对应资源在 `work/R116-Card-Art-Markers-Handoff-v1.zip`，已展开于 `work/card-markers/handoff/R116-Card-Art-Markers-Handoff-v1/`。索引说明见 docs/R116_CARD_ART_MARKERS_HANDOFF.md。

按 catalog/card_skills.json 的 character_id 和 skill_id 查询 icon_file、frame_file_default_672800、tag_candidates。默认卡框固定 672800。946 条记录覆盖 137 名角色，406 个不同图标、4 个卡框、8 个被引用的候选类型图案。catalog/tag_sprites.json 列有 18 张含变体的标识，勿将候选列表全部叠画。以上引用已读取 ZIP 并核对 PNG 文件头。9998、3103、3111、3116、3124、3149、3999、3162 无卡牌记录，需核对是否可出牌，勿自行补图。手牌静态资源现已按下方约定接入。

## 手牌 UI 后续交付给特效 Agent

- 主线已用 scripts/install_card_art.py 从 R116 原包生成本地 app/resources/card-ui/index.json 与 418 张 PNG，按 skillId 读取正面、默认框、类型图和附魔名称。索引使用安装时生成的文件名，不要直接修改数字文件。重新安装命令为 python scripts/install_card_art.py。主线负责状态与操作判定，不由动画决定能否出牌。
- 请核对 8 个缺行角色中实际可出牌的技能，以及分支、特殊生成牌和即兴咒语。按 R116 的 card_skills.json 字段交增量清单与源 PNG，附角色 ID、技能 ID、卡阶、showTag、icon_file、frame_file_default_672800、tag_candidates。无可出牌技能请标注原因。不要给合成测试角色配图。已覆盖行无缺图。
- 目前类型图配中文短标签，动态状态为文字标记。请核查默认 672800 的 attribute_14、attribute_skill3 同名变体及即兴咒语专用层。附魔 10008、10009 名称为空，核实前保持通用“附魔”。针对冻结、封锁、预备、简化、附魔、预删除、升降阶提供可播放的透明帧序列或已有图素的动画参数，并说明触发、循环、退场、相对卡框的锚点、层级及混合方式。已有静态图或 prefab 不代表运行时动画已经就绪。不得将缺失的效果判定逻辑写入美术包。
- 请交付 ZIP 到 work，带索引和逐项缺口。主线后续负责载入动态效果，音频忽略。
