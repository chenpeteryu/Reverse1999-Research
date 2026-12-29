# 角色动画/骨骼资产与特效交接（4.2.0 / 190）

> **r94**　[资产安装、动画映射、帧序列契约和验收](R94_RUNTIME_ART.md)。145 名默认角色已安装战斗骨架、头像、半身图和立绘。原版粒子效果待烘焙。下文旧版单图限制已更新。

- 日期：2026-12-29
- 面向：资源解析/美术资产对话、角色内容对话、Windows 实现对话
- 运行时契约现状：`re1999-character` v0.1 扩展；r94 已支持 `formationAssetId`/`rosterAssetId`/`nativeFacing`/`animationCatalog` 与 `type:"vfx", kind:"flipbook"`（见 [R94_RUNTIME_ART.md](R94_RUNTIME_ART.md)）
- 本次产物：`outputs/art-assets/4.2.0-190/runtime/`、`outputs/art-assets/4.2.0-190/vfx/`
- 相关文档：[接口字段](INTERFACE_CHANGES.md)、[角色/关卡接口交接](HANDOFF_INTERFACE_ART_CONTENT.md)、[战斗布局](../docs/BATTLE_LAYOUT_REFERENCE.md)

## 0. 结论

1. **角色资产已按 37 的标准补齐到可运行层**：不是只有立绘/头像；每个可用 role bundle 都有 Spine 4.2.36 的 `fight`/`room`/`ui` 骨架、`.atlas`、图集 PNG、manifest 和 **实际由官方 Spine 运行时读出的动画目录**。
2. **37 确实缺头像和编队立绘**：当前 `app/data/characters/character_37.json` 没有 `portraitAssetId`，也没有任何大立绘/编队图资产。源资源中已有这些图：`headicon_small`、`headicon_middle`、`headicon_img`；本次已在 37 pilot 中给出补齐后的 `art` 片段和文件。同类问题也存在于现有 addon：`app/data/addons/character.*.png` 只是 `headicon_middle` 单张图，`art.animations={}`，没有 Spine。
3. **r94 接口已支持 `type:"vfx", kind:"flipbook"`**（fps 1–240、frameCount 1–4096、layers 1–16 层、每层 frames 长度=frameCount 且帧文件在 `art.resources.files` 声明；`effectAssets` 支持 cast/hit/afterCast 等），见 [R94_RUNTIME_ART.md](R94_RUNTIME_ART.md)。但原始特效是 Unity `ParticleSystem` prefab，**WebView2 仍不能直接执行**；需先用 Unity/粒子渲染器烘焙为透明 PNG 帧序列。当前原始 bundle、材质/贴图 inventory 与四角色源包已备好，但**尚未烘焙帧序列，也没有伪造特效帧**。

## 1. 角色运行包（输出与用法）

运行时根目录：`outputs/art-assets/4.2.0-190/runtime/`

```text
runtime/
  roles/<role-bundle-slug>/
    files/spine/*.skel|*.atlas
    files/textures/*.png
    manifest.json           # 每个 skeleton 的 usage/atlas/pages/动画名/时长/bones/slots
  characters/<characterId>/<skinId>/
    manifest.json           # 皮肤→role packages、三张图片、动画 hints、默认皮肤 art 片段
  images/<characterId>/<skinId>/
    avatar.png              # headicon_small；小头像
    portrait.png            # headicon_middle；名册/半身肖像
    formation.png           # headicon_img；大立绘/编队立绘
  pilots/character_37/      # 37 默认可直接合并的接口示例（Spine + 头像 + 立绘）
  pilots/character_3003/    # 槲寄生 addon 示例
  spine-metadata.json       # 全部 skeleton 的运行时读取结果
  spine-metadata-summary.json
  verification.json
  index.json
```

### 1.1 实测结果

| 项目 | 结果 |
|---|---|
| 唯一 role bundle | 649 个，全部已复制为 runtime 包 |
| Spine 骨架 | 1,963 个（fight 666 / room 648 / ui 648 / unknown 1），全部为 **4.2.36** |
| 骨架读取 | 使用项目自带官方 `viewer/vendor/spine-webgl.js` 运行时逐个解析，**1,963/1,963 成功，0 失败** |
| 动画目录 | 每个骨架都返回 `animations[{name,duration}]`；如 `idle` 在 1,963 个骨架均存在，另有 `hit` 903、`skill1` 452、`skill2` 454、`unique` 448、`die` 460、`born` 1048 |
| 运行时文件校验 | 5,889 个 spine/textures 文件与原始提取副本 SHA-256 一致 |
| 皮肤 manifest | 471 个（其中 145 个默认可玩角色皮肤带 `interfaceArtFragment`） |
| 可玩角色皮肤图片 | 465 个可玩角色皮肤都有 `avatar/portrait/formation` 三张图；145/145 默认皮肤完整 |
| 37 的旧皮肤 | 306601/306602/306603/306604/306605/30660001 均有 role 包；其中 30660001 的 `folderName` 根包缺失，但 `spine` 根包可用，manifest 保留缺失说明 |

> 说明：6 个非可玩/辅助皮肤记录没有对应图标资源（`images` 为空），不影响 145 个可玩角色。5 个皮肤在 4.2.0 清单中没有任何可用 role bundle（列表见 `runtime/characters` 中的 `missingRoleBundles`）。

### 1.2 现有 37 接口的缺口与可直接合并的修复

`app/data/characters/character_37.json` 当前只有：

- `battleAssetId = character.37.skin.306601.fight`
- `art.resources` 内 1 个 `spine` 资产（fight 骨架 + atlas + PNG）
- 没有 `portraitAssetId`、没有 `formationAssetId`/大立绘

源资源中已找到并提取：

| 用途 | 来源 | 37 实际尺寸/文件 |
|---|---|---|
| 小头像 | `singlebg/headicon_small_basics/sprites/306601.png` | 136×136，`runtime/images/3066/306601/avatar.png` |
| 半身/名册肖像 | `singlebg/headicon_middle_basics/sprites/306601.png` | 224×500，`runtime/images/3066/306601/portrait.png` |
| 编队/详情大立绘 | `singlebg/headicon_img_11/sprites/306601.png` | 1116×1947，`runtime/images/3066/306601/formation.png` |

37 pilot 文件：`runtime/pilots/character_37/`。其中：

- `character_37.art.json`：已按现有 37 的 ID/根目录生成可合并的 `art` 片段：
  - `battleAssetId = character.37.skin.306601.fight`
  - `portraitAssetId = character.37.portrait` → `files/images/avatar.png`
  - `formationAssetId = character.37.formation` → `files/images/formation.png`
  - 额外 `character.37.roster` → `files/images/portrait.png`（供名册/编队槽位半身像）
  - `availableSourceAnimations` 含 37 fight 骨架实际动画：`born, die, freeze, giddy, hit, idle, idle_special1, posture, skill1, skill1_1, skill2, sleep, unique, unique_1`
  - `animations` 仍标记 `mappingStatus:"presentation-hint-unverified"`
- `files/spine/306601_37_fight.skel`、`files/spine/306601_37.atlas`、`files/textures/306601_37.png`、`files/images/{avatar,portrait,formation}.png` 均已落地并 SHA-256 校验。

合并步骤（建议由内容/实现对话执行，避免本对话直接改 `app/`）：

1. 将 pilot `files/` 内容复制到 `app/resources/interfaces/characters/character_37/files/`（保留已有 spine/atlas/texture，新增 `images/avatar.png`、`images/portrait.png`、`images/formation.png`）。
2. 将 `character_37.art.json` 的 `art` 块合并进 `app/data/characters/character_37.json`（保留现有字段，仅加新字段和资源声明）。
3. 运行 `app/tools/interface_art.py` 与 UI 回归，确认 37 在编队/详情页显示头像和大立绘，Spine 行为不变。

`runtime/pilots/character_3003/` 是同类 addon 示例（槲寄生），可证明 addon 可以不再只用单张 PNG。

### 1.3 新角色/其他 addon 的资产要求

`app/data/addons/character.*.json` 目前是非接口内容：没有 `art.resources`，只有同名 PNG（`headicon_middle`），引擎只把它当 `addonIcon`。要让 145 个角色真正显示骨骼动画，必须：

- 为每个角色建立独立接口 JSON（`re1999-character` v0.1）与独立资源根目录；
- `art.resources.assets` 至少包含一个 `spine`（`usage:"fight"`），并引用本接口自己的骨架/atlas/图集页；
- 加 `image` 资产：`usage:"portrait"`（小头像）、`usage:"formation"`（大立绘）；可选 `usage:"roster"`（半身像）；
- 所有文件写入 `art.resources.files`（字节数 + SHA-256）；
- 每个皮肤的 runtime manifest 已列出可直接复制的 `rolePackages` 和 `images`，145 个默认皮肤还有 `interfaceArtFragment` 可直接作为 `art` 的起点。

**不要**用 `runtime/roles` 的路径直接替换 `app/resources/interfaces/...` 的路径；运行时必须把文件复制到各接口自己的 `files/` 下，并各自写清单，避免违反接口根目录互斥和自包含规则。

## 2. 接口新增建议（角色）

以下字段目前**尚未被** `app/tools/interface_art.py` 和 `app/src/engine` 接受，需由实现对话同步修改契约后再启用。机器可读版本见 `outputs/art-assets/4.2.0-190/vfx/proposed-schema.json`。

| 字段 | 类型 | 语义 | 现状 |
|---|---|---|---|
| `art.portraitAssetId` | string → image | 小头像（`usage:"portrait"`；本包 `avatar.png`） | v0.1 已有字段，但 37 缺失 |
| `art.formationAssetId` | string → image | **新增**；编队/详情大立绘（`usage:"formation"`；本包 `formation.png`） | 当前接口不支持引用，需实现 |
| `art.rosterAssetId` | string → image | **新增/可选**；名册/编队槽位半身像（`usage:"roster"`；本包 `portrait.png`） | 当前接口不支持引用，需实现 |
| `art.nativeFacing` | `"left"|"right"|"unknown"` | **新增/可选**；骨架原生朝向。当前 37/河盗实测为 left，其余未验证 | 当前靠 UI 约定，不在接口中 |
| `art.animationCatalog` | object | **新增/可选**；按 `battleAssetId` 放 `{spineVersion,bones,slots,animations:[{name,duration}]}` | 当前只有 `art.animations` 提示；本包已有完整元数据可直接生成 |

建议在 `interface_art.py`、`engine.cpp`（`CharacterDef`/catalog/battle_preview）与 `app/web/js/app.js` 中打通：

- `formationAssetId` 必须是本接口 `assets` 中 `type:"image", usage:"formation"` 的资产；编队页优先使用，缺失时回退到 `portraitAssetId`/现有占位。
- `rosterAssetId` 若存在，编队槽位/名册卡使用；否则回退 `portraitAssetId`。
- `animationCatalog` 的动画名从本接口 spine 骨架读取，UI 做无效动作回退，不改变 `presentationAnimation` 的“未验证提示”性质。

## 3. 特效交付方案

### 3.1 为什么原版 prefab 不能直接给（v0.1 限制已由 r94 解决）

- v0.1 时期 `art.resources.assets[].type` 只支持 `spine` / `image`，`skills[].effectAssets` 仅预留 image；r94 已扩展为支持 `type:"vfx", kind:"flipbook"`、cast/hit/afterCast 触发、caster/target/center 锚点、延迟/缩放/循环与 additive 混合（详见 [R94_RUNTIME_ART.md](R94_RUNTIME_ART.md)）。buffApply/buffExpire/slot/群体 targetScope/前后层独立排序仍未实现。
- 原版特效是 Unity `ParticleSystem` prefab（4.2.0：846 个 prefab bundle、550,195 个 ParticleSystem、102,245 个 Material；67 个共享包中已导出 5,221 张贴图）。WebView2/Spine 运行时不能直接执行 Unity ParticleSystem、Shader、AnimationClip。
- 所以当前可交付的是：原始 bundle、贴图、材质 inventory、prefab/时间线候选和四角色预烘焙源包；**未做 Unity 渲染，不能伪造帧序列，也不能把这些源包当 r94 flipbook 接口资产加载**。

### 3.2 推荐：flipbook 帧序列 VFX + `vfx` 资产类型（r94 已接受）

建议把每个技能特效在 Unity/粒子渲染器中按固定 FPS 离线烘焙为透明 PNG 序列（或图层序列），以 `type:"vfx", kind:"flipbook"` 交付。它适配现有 WebView2，不需要引入 Unity 运行时。

建议最小资产描述（完整字段/校验见 `vfx/proposed-schema.json`）：

```json
{
  "id": "character.37.skin.306601.skill1.vfx",
  "type": "vfx",
  "usage": "skill",
  "kind": "flipbook",
  "fps": 30,
  "frameCount": 30,
  "durationMs": 1000,
  "loop": false,
  "blend": "additive",
  "anchor": {"x": 0.5, "y": 0.5},
  "layers": [
    {
      "id": "base",
      "frames": ["files/vfx/37_skill1_000.png", "files/vfx/37_skill1_001.png"],
      "blend": "additive",
      "delayMs": 0,
      "scale": 1.0
    }
  ],
  "source": {
    "prefab": "effects/prefabs/v1a4_37/37_skill1_01_s2.prefab",
    "timeline": "37_306601_skill1",
    "bakeFps": 30
  }
}
```

`art.resources.files` 必须包含所有帧文件（bytes + SHA-256），`assets[]` 包含该 vfx 资产；`skills[].effectAssets` 建议扩展为：

```json
{
  "assetId": "character.37.skin.306601.skill1.vfx",
  "trigger": "cast",
  "delayMs": 0,
  "durationMs": 1000,
  "loop": false,
  "scale": 1.0,
  "anchor": "target",
  "targetScope": "selected",
  "layer": "front"
}
```

其中 `trigger ∈ {cast,hit,afterCast,buffApply,buffExpire}`、`anchor ∈ {caster,target,center,slot}`、`targetScope ∈ {self,selected,allEnemies,allAllies,all}`；`assetId/durationMs/scale` 与现有预留字段兼容，其余为新增。

交付/烘焙流程建议：

1. **烘焙器**（需要 Unity 或等价 ParticleSystem 渲染环境）：读取 `effects/prefabs/<dir>` 的 prefab、依赖 closure、材质/贴图；按技能时间线以固定 30/60 FPS 渲染透明背景 RGBA 帧；记录每帧大小、pivot/锚点、时长、循环、blend、图层偏移。
2. **打包器**：把帧序列写入某角色接口的 `files/vfx/...`，生成 `vfx` assets 描述和 `skills[].effectAssets`，写入 `art.resources.files`，做 SHA-256/尺寸校验。
3. **运行时**：`interface_art.py` 允许 `type:"vfx"`；引擎/引擎协议把 vfx descriptor 透传到 `catalog.assets`；`app/web/js/app.js` 的 `playSkillEffect` 支持预加载与逐帧播放，`trigger/delayMs/anchor/targetScope/loop/scale/layer` 按上述含义执行，缺资产时记录诊断并留空，不崩溃、不借用他人资源。
4. **验收**：至少 37 的 `30660111` 技能帧序列可播放；首帧/锚点/时长/循环和素材哈希通过；同一事件只触发一次；播放不改变 BattleState；旧 `image` 型 effectAssets 仍兼容。

备选：

- **Spine VFX**：若未来把某些特效转换为 Spine 骨架，可直接复用现有 Spine 运行时；但 Unity ParticleSystem 到 Spine 不是自动转换，需要单独制作/验证。
- **Unity prefab 原始运行时**：可归档并提供 `bundle/prefab/dependencies`，但 WebView2 无 Unity ParticleSystem/Shader 运行时，不建议作为可播放接口。若采用，需要新增 `type:"unity-prefab"` 及独立的 Unity 运行时/烘焙器，并在接口中标 `status:"not-renderable"`。

### 3.3 已有候选与首批烘焙建议

`outputs/art-assets/4.2.0-190/vfx/catalog-37.json` 列出 37 各皮肤的效应目录候选（名称启发式：版本前缀 + 别名，未验证）。`vfx/pilot-37-skill1.json` 是首个烘焙输入：

- 角色 3066 / 皮肤 306601 / 技能 30660111（三角正论），timeline `37_306601_skill1`
- 候选 prefab bundle：`effects/prefabs/v1a4_37`（SKILL 1 候选 7 个 prefab：`37_skill1_01_s2`、`37_skill1_02`、...、`37_skill1_1_01/02`）
- 该 bundle：994 个 ParticleSystem、1,351 个 GameObject、154 个 Material、1 个 Texture2D；27 个直接依赖；原始 bundle 与提取贴图/材质 inventory 路径已写入 manifest
- `proposedVfx` 中的 `status:"not-baked"`、`frames:[]`，明确表示等待渲染器补帧

> 绑定关系仍有不确定性：技能 `30660111` → `effects/prefabs/v1a4_37` 的目录对应来自 `effects.json` 的名称启发式；prefab 与技能的子文件名关系也来自文件名。烘焙/验收前需用游戏内实际表现或 timeline 证据确认；当前只能作为候选输入，不能当作已证实的唯一特效。

> **2026-12-29 更新**：37、6、曲娘、牙仙四名角色的全部皮肤特效目录已解析为自包含源包，见 §6。skill1 的证据仍是目录名 + prefab 文件名的候选映射，timing 与游戏内实际绑定未验证。

## 4. 文件与复现命令

本次新增/使用的产物：

- `outputs/art-assets/4.2.0-190/runtime/`：角色运行包、动画元数据、图片、pilots
- `outputs/art-assets/4.2.0-190/vfx/`：`catalog-37.json`、`pilot-37-skill1.json`、`proposed-schema.json`、`index.json`、`verification.json`
- `outputs/art-assets/4.2.0-190/vfx/interfaces/character_{37,3079,3083,3053}/`：四角色自包含特效源包（`files/bundles`、`files/textures`、`files/inventories`、`interface.effects.fragment.json`、`README.md`）
- `outputs/art-assets/4.2.0-190/vfx/source/`：14 个特效目录的材质/对象 inventory 与提取贴图
- `outputs/art-assets/4.2.0-190/vfx/verification.json`：四角色源包校验结果
- `scripts/package_runtime_roles_420.py`：复制 649 个 role 包
- `scripts/extract_spine_metadata_420.py`：无头 Chrome 调用官方 Spine 4.2.36 运行时读取 1,963 个骨架
- `scripts/package_runtime_characters_420.py`：生成 471 个皮肤 manifest、465×3 张图片、145 个 `interfaceArtFragment`、37/3003 pilot
- `scripts/verify_runtime_assets_420.py`：校验运行包/图片/fragment/pilot
- `scripts/build_vfx_handoff_420.py`：生成 37 特效候选与接口提案
- `scripts/build_portable_effects_420.py`：解析四角色 14 个特效目录并生成 4 个自包含 VFX 源包
- `scripts/verify_portable_effects_420.py`：校验四角色 VFX 源包的文件哈希、依赖闭包与 fragment 引用

```powershell
.\.venv\Scripts\python.exe scripts\package_runtime_roles_420.py
.\.venv\Scripts\python.exe scripts\extract_spine_metadata_420.py
.\.venv\Scripts\python.exe scripts\package_runtime_characters_420.py
.\.venv\Scripts\python.exe scripts\verify_runtime_assets_420.py
.\.venv\Scripts\python.exe scripts\build_vfx_handoff_420.py
.\.venv\Scripts\python.exe scripts\build_portable_effects_420.py
.\.venv\Scripts\python.exe scripts\verify_portable_effects_420.py
```

## 5. 待实现/待确认清单

1. **实现对话（r94 已落地）**：`interface_art.py`/`engine.cpp`/`app.js` 已支持 `formationAssetId`、`rosterAssetId`、`nativeFacing`、`animationCatalog` 与 `type:"vfx", kind:"flipbook"`；验收见 [R94_RUNTIME_ART.md](R94_RUNTIME_ART.md)。
2. **内容对话（r94 已落地）**：145 名默认角色已安装战斗骨架、头像、半身图和立绘；本目录 `runtime/pilots/character_37/` 仍作为源片段保留。
3. **VFX 烘焙**：四角色源包已就绪（§6）；选择 Unity/粒子渲染烘焙器，以 `vfx/interfaces/character_37/`（或 6/曲娘/牙仙）为输入产出 PNG 帧序列和 `kind:"flipbook"` 的 `vfx` 资产；需要先确认 `v1a4_37` 等目录与技能/时间线的实际绑定。
4. **接口契约（r94 已落地）**：flipbook `vfx` 与 `effectAssets` 扩展已实现，契约见 [R94_RUNTIME_ART.md](R94_RUNTIME_ART.md)；`vfx/proposed-schema.json` 已标注为历史提案。
5. **未验证**：我们没有运行游戏，也没有 Unity 渲染环境；所有动画名/骨骼数量来自官方 Spine runtime 读取的客户端资产，不等于战斗技能动作与特效在游戏内的实际绑定或结算结果。

## 6. 四角色特效源包（37 / 6 / 曲娘 / 牙仙）

按用户指示，四名角色（37=3066、6=3079、曲娘=3083、牙仙=3053）全部皮肤的特效目录已解析为自包含源包。入口：

- 总索引：`outputs/art-assets/4.2.0-190/vfx/index.json`
- 校验结果：`outputs/art-assets/4.2.0-190/vfx/verification.json`
- 每角色目录：`outputs/art-assets/4.2.0-190/vfx/interfaces/character_<tag>/`，其中 `character_37`、`character_3079`、`character_3083`、`character_3053`
- 共享源 inventory/贴图：`outputs/art-assets/4.2.0-190/vfx/source/{inventories,textures}/`

### 6.1 皮肤 → 特效目录映射

| 角色 | characterId | interfaceId | 默认皮肤 | 皮肤 → 特效目录 |
|---|---:|---|---:|---|
| 37 | 3066 | `character.37` | 306601 | 306601/306602 → `v1a4_37`；306603 → `v1a7_37_bnr`；306604 → `v2a2_37_qysc`；306605 → `v3a7_37`；30660001 → `v1a4_37`（复用默认 spine，候选） |
| 6 | 3079 | `character.3079` | 307901 | 307901/307902 → `v1a4_6`；307903 → `v2a0_6_hshd`；307904 → `v2a7_6`；307905 → `v3a4_6` |
| 曲娘 | 3083 | `character.3083` | 308301 | 308301/308302 → `v1a6_qn`；308303 → `v2a5_qn` |
| 牙仙 | 3053 | `character.3053` | 305301 | 305301/305302 → `v1a2_yaxian`；305303 → `v1a5_yaxian`；305304 → `v2a3_yaxian_yjdzyc`；305305 → `v3a4_yx` |

14 个目标目录：`v1a2_yaxian`、`v1a4_37`、`v1a4_6`、`v1a5_yaxian`、`v1a6_qn`、`v1a7_37_bnr`、`v2a0_6_hshd`、`v2a2_37_qysc`、`v2a3_yaxian_yjdzyc`、`v2a5_qn`、`v2a7_6`、`v3a4_6`、`v3a4_yx`、`v3a7_37`。

修正说明：`skins.json` 的自动目录名启发式对曲娘/牙仙默认皮肤给的是空 `effectCandidateDirs`；本次按皮肤名/目录名/prefab 名确认默认特效为 `v1a6_qn`（prefab 前缀 `qn_skill*`）与 `v1a2_yaxian`（prefab 前缀 `yaxian_skill*`）。37 的 `30660001` 在 `skins.json` 中无特效目录，脚本按“复用默认 spine”显式映射到 `v1a4_37` 并保持候选标记。

### 6.2 产物统计

| 角色 | 皮肤 | 特效目录 | prefab 唯一数 | VFX 资产 | 贴图 | 材质 | ParticleSystem | 闭包 bundle | 包大小 | 包内文件 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 37 | 6 | 4 | 77 | 117 | 53 | 699 | 4,072 | 41 | 142.4 MB | 98 |
| 6 | 5 | 4 | 98 | 121 | 111 | 852 | 5,298 | 44 | 178.1 MB | 159 |
| 曲娘 | 3 | 2 | 46 | 69 | 101 | 366 | 2,408 | 30 | 134.2 MB | 133 |
| 牙仙 | 5 | 4 | 80 | 101 | 92 | 879 | 4,872 | 36 | 151.3 MB | 132 |
| **合计** | **19** | **14** | **301** | **408** | **357** | **2,796** | **16,650** | **151** | **605.9 MB** | **522** |

“VFX 资产”按“每皮肤每 prefab 一条”计数；同一 prefab 目录被多个皮肤复用时（如 37 的 306601/306602/30660001 共用 `v1a4_37`）会在每个皮肤下各有一条资产。“包内文件”含 bundle + inventory + 贴图；四个包大小合计 605.9 MB，`bytesChecked` 为 603,560,955（不含 fragment/README）。

14 个目录明细：

| 角色 | 特效目录 | prefab | 贴图 | 材质 | ParticleSystem |
|---|---|---:|---:|---:|---:|
| 37 | `v1a4_37` | 20 | 1 | 154 | 994 |
| 37 | `v1a7_37_bnr` | 21 | 2 | 154 | 1,064 |
| 37 | `v2a2_37_qysc` | 16 | 4 | 131 | 754 |
| 37 | `v3a7_37` | 20 | 46 | 260 | 1,260 |
| 6 | `v1a4_6` | 23 | 1 | 129 | 772 |
| 6 | `v2a0_6_hshd` | 22 | 6 | 153 | 922 |
| 6 | `v2a7_6` | 28 | 66 | 334 | 1,842 |
| 6 | `v3a4_6` | 25 | 38 | 236 | 1,762 |
| 曲娘 | `v1a6_qn` | 23 | 31 | 154 | 1,286 |
| 曲娘 | `v2a5_qn` | 23 | 70 | 212 | 1,122 |
| 牙仙 | `v1a2_yaxian` | 21 | 1 | 162 | 874 |
| 牙仙 | `v1a5_yaxian` | 26 | 2 | 215 | 1,206 |
| 牙仙 | `v2a3_yaxian_yjdzyc` | 20 | 17 | 211 | 1,166 |
| 牙仙 | `v3a4_yx` | 13 | 72 | 291 | 1,626 |

### 6.3 包内布局与 fragment

每个包目录：

```text
vfx/interfaces/character_37/
  interface.effects.fragment.json
  README.md
  files/bundles/<physical>.dat           # effect prefab bundle + 依赖闭包
  files/textures/<slug>/*.png            # 该目录 bundle 的 Texture2D
  files/inventories/<effectDir>.json     # 对象类型统计 / 材质 / 贴图引用 / prefab 分组
```

`interface.effects.fragment.json` 是**预烘焙源清单**（不是 r94 可加载接口），资产采用 `type:"vfx", kind:"unity-prefab"` 的源形式，放在 `art.resources` 下（与角色 runtime fragment 结构一致）：

```json
{
  "format": "re1999-vfx-interface-fragment",
  "schemaVersion": "0.1",
  "status": "pre-bake source manifest; not loadable by r94 flipbook validator",
  "characterId": 3066,
  "interfaceId": "character.37",
  "defaultSkinId": 306601,
  "root": "interfaces/characters/character_37",
  "skins": [
    {
      "skinId": 306601,
      "name": "37",
      "isDefault": true,
      "effectDirs": ["v1a4_37"],
      "vfxAssetIds": {
        "skill1": ["character.37.skin.306601.vfx.skill1.01"],
        "skill2": ["..."],
        "unique": ["..."],
        "innate": ["..."],
        "qte": ["..."],
        "other": ["..."]
      },
      "mappingStatus": "heuristic-prefab-name-unverified"
    }
  ],
  "skills": [
    {
      "skillId": 30660111,
      "name": "三角正论",
      "group": "active_1",
      "effectAssets": [{"assetId": "character.37.skin.306601.vfx.skill1.01"}],
      "mappingStatus": "heuristic-prefab-name-unverified"
    }
  ],
  "art": {
    "resources": {
      "root": "interfaces/characters/character_37",
      "files": [{"path": "files/bundles/bf8f....dat", "bytes": 682996, "sha256": "..."}],
      "assets": [
        {
          "id": "character.37.skin.306601.vfx.skill1.01",
          "type": "vfx",
          "usage": "skill",
          "kind": "unity-prefab",
          "status": "not-renderable-with-webview",
          "runtimeRequirement": "unity-particle-runtime",
          "bundle": "files/bundles/bf8f2a579138bc070ad7e24e6a113de7.dat",
          "prefab": "effects/prefabs/v1a4_37/37_skill1_01_s2.prefab",
          "dependencies": ["files/bundles/..."],
          "sourceEffectDir": "v1a4_37",
          "sourceInventory": "files/inventories/v1a4_37.json",
          "objectCounts": {"ParticleSystem": 994, "Material": 154},
          "textureFiles": ["files/textures/effects__prefabs__v1a4_37/Default-Particle.png"]
        }
      ]
    }
  }
}
```

- `art.resources.files` 列出 `files/` 下全部 522 个文件（bundle/inventory/贴图）的字节数与 SHA-256。`dependencies` 为角色包闭包减去自身 bundle，共 40/43/29/35 个（按角色）。
- 资产 `usage` 规则：`skill1/skill2/unique` → `skill`；`innate` → `innate`；`qte` → `qte`；其余 prefab 组 → `other`（这是**源清单**的写法；r94 flipbook 资产只允许 `usage:"skill"`）。`status` 均为 `not-renderable-with-webview`、`runtimeRequirement` 均为 `unity-particle-runtime`；fragment 的 `status` 为 `pre-bake source manifest; not loadable by r94 flipbook validator`。**没有 flipbook 帧，不能由 r94/WebView2 播放器直接加载**。
- `skins[]` 中每个皮肤用 `vfxAssetIds` 按 prefab 组列出其全部 VFX 资产；408 条资产被 19 个皮肤各引用一次。非默认皮肤也有完整资产引用。
- `skills[]` 只挂在默认皮肤（`skillId // 100 == defaultSkinId`，4 角色各 10 行：active_1 ×3、active_2 ×3、unique ×1、passive ×3），`effectAssets` 与默认皮肤对应 `vfxAssetIds` 组逐项相等；因 timing 未验证，每项只保留 `assetId`。4 角色共 219 条 effectAssets 引用（53+61+61+44）。
- 组映射（`active_1→skill1`、`active_2→skill2`、`unique→unique`、`passive→innate`）及同组多行技能行均来自 prefab 文件名/技能分组，属于 **heuristic-prefab-name-unverified**，不能当成游戏内实际表现。

### 6.4 校验

`scripts/verify_portable_effects_420.py` 输出 `ok=true`、0 问题（`vfx/verification.json`、`reports/portable-effects-420.json`）：

- 522 个包内文件（bundle 151、inventory 14、贴图 357）逐一存在，字节数与 SHA-256 全部匹配；`files/` 下无未声明文件。
- 151 份 bundle 副本的 MD5/大小与 `bundle-plan.json` 的 `resinfo_md5/resinfo_size` 一致，且对应原始包；每角色包闭包与 `bundle-plan` 依赖遍历完全一致（37=41、6=44、曲娘=30、牙仙=36；四包去重后 61 个唯一 bundle）。
- 408 个 VFX 资产的 `bundle`、`prefab`、`dependencies`、`sourceInventory`、`textureFiles` 均指向已声明文件；`dependencies` 等于包闭包减自身 bundle；`objectCounts`/`textureFiles` 与目录 inventory 一致。
- 19 个皮肤、40 行技能、219 条 effectAssets 引用全部有效且与皮肤 `vfxAssetIds` 对齐；`art.resources.files` 的 522 条记录与实际文件一一对应。
- 14 个源 inventory 与包内副本一致，`errors=[]`；357 张贴图的字节数/SHA 与 inventory 记录一致。

### 6.5 边界与下一步

- 当前仍**未烘焙帧序列**：本机只有 Unity Hub，没有 Unity Editor，也没有实现 Unity ParticleSystem/Shader 离线渲染；因此包内是 `kind:"unity-prefab"` 源包而非 `kind:"flipbook"` 可播放资产，未伪造任何帧。
- **r94 接口已支持 `type:"vfx"`，但只接受 `kind:"flipbook"`**（并限制 `usage:"skill"`、fps 1–240、frameCount 1–4096、layers 1–16）；本包 `kind:"unity-prefab"` 且无帧，合并前必须先用 Unity 烘焙器把 prefab 候选转为透明 PNG 帧序列并回填 `fps/frameCount/durationMs/loop/blend/anchor/layers[].frames`，同时按其 `usage:"skill"` 约束重写资产清单。`proposed-schema.json` 仅为历史提案。
- 绑定不确定性未消除：皮肤→特效目录为目录名/prefab 名候选（曲娘/牙仙/6 已人工修正，37 的 30660001 为复用候选），skin 组内 prefab 为文件名分组，技能→组为技能分组名映射；均未做游戏内/时间线验证。
- `kind:"unity-prefab"` 包可用作 Unity 工程的输入资产（含 closure、材质列表、贴图与对象统计），但不包含 Unity 工程/Shader 实现，也不保证能在任意 Unity 版本直接实例化。
