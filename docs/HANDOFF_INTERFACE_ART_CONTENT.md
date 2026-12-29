# 角色 / 敌方 / 关卡接口与美术资源交付交接

- 日期：2026-12-29
- 面向：资源解析对话、美术资源制作对话、角色/敌人/关卡内容数据对话
- 运行时契约维护方：Windows 实现对话
- 配套文档：`docs/INTERFACE_CHANGES.md`（字段定义）、`docs/RESOURCE_IMPORT_INTERFACE.md`（资源包旧草案）、`app/README.md`（工程说明）
- 当前契约：角色/敌方/关卡接口 v0.1；**每个接口必须自带美术资源**。

## 0. 一句话规则

**一个角色/敌人/关卡 = 一份独立 JSON + 一个独立的美术目录。**

- JSON 放 `app/data/characters/`（角色与敌方共用）或 `app/data/stages/`；
- 美术文件放 `app/resources/interfaces/characters/<独立目录>/` 或 `app/resources/interfaces/stages/<独立目录>/`；
- JSON 的 `art.resources` 必须列出本接口的 `root`、全部 `files[]`（路径/字节数/SHA-256）和 `assets[]`（Spine/图片描述）；
- 新角色、新敌人、新关卡必须提供自己的美术文件，**不能只填写原版包或其他接口的 `assetId`**；
- **不要**把接口美术放进 `app/resources/art/`、`app/resources/custom/` 或 `installed-packs.json` 来交付；这些是旧 Resource Pack 的暂存/兼容位置，当前启动不注册。

原始提取/制作资料仍保留在 `original/`、`extracted/`、`outputs/` 等研究目录；本交接要求的是**规范化后的运行时副本**。不要修改 `original/`、`extracted/`、`outputs/`。

## 1. 正式交付落点

```text
D:\Codex Programes\Reverse1999-Research\
  app\
    data\
      characters\
        character_37.json                    我方可玩角色（示例）
        enemy_180201.json                    敌人（示例；与角色同目录）
        character_<新ID>.json                新我方角色
        enemy_<新ID>.json                    新敌人
      stages\
        stage_10805.json                     关卡（示例）
        stage_<新ID>.json                    新关卡
    resources\
      interfaces\
        characters\
          character_37\                      37 接口自己的美术根目录
            files\
              spine\306601_37.atlas
              spine\306601_37_fight.skel
              textures\306601_37.png
          enemy_180201\
            files\
              images\640123_portrait.png
              spine\640123_hd.atlas
              spine\640123_hd_fight.skel
              textures\640123_hd.png
          <新的角色/敌人独立目录>\
            files\...
        stages\
          stage_10805\
            files\
              images\pic_108.png
              images\stage-10805-preview.png
          <新的关卡独立目录>\
            files\...
```

### 1.1 放置规则

1. **角色与敌方共用 `app/data/characters/`**，由 JSON 的 `team` 区分：
   - `"team": "ally"`：我方角色；
   - `"team": "enemy"`：敌人。
   - 引擎不读取 `app/data/enemies/`、`app/data/skills/` 作为内容接口；当前没有这些运行时目录。
2. **关卡放 `app/data/stages/`**，关卡通过 `enemyTeam.slots[].characterId` 引用 `app/data/characters/` 里的敌方接口。
3. 引擎只扫描这两个目录的**直接子文件** `*.json`，不要放到更深层的子目录。
4. JSON 文件名可读即可；运行时身份以 JSON 内的 `id` 为准，建议文件名使用 `<id 中 . 换成 _>.json`（如 `character_37.json`、`enemy_180201.json`、`stage_10805.json`）。
5. 每个接口必须使用**唯一且互不重叠**的美术根目录：
   - 根路径必须以 `interfaces/` 开头；
   - 一个接口不能与其他接口共用根目录，也不能把根目录放在另一个接口根目录之内（引擎和离线工具都会拒绝）；
   - 建议全部使用小写 ASCII 目录名，例如 `characters/character_37`、`characters/enemy_180201`、`stages/stage_10805`。
6. 运行时本地路径使用 `/`（如 `files/spine/306601_37_fight.skel`），不要使用反斜杠、盘符、绝对路径、`..` 或 `.` 段。

## 2. 角色 / 敌方接口（`re1999-character` v0.1）

### 2.1 必须满足的字段

引擎启动时会拒绝缺少以下任一内容的角色/敌方接口：

| 字段 | 要求 |
|---|---|
| `format` | 固定 `"re1999-character"` |
| `schemaVersion` | 固定 `"0.1"` |
| `kind` | 固定 `"character"` |
| `id` | 非空、全局唯一；我方例 `character.37`，敌方例 `enemy.180201` |
| `name` | 非空显示名 |
| `team` | `"ally"` 或 `"enemy"` |
| `numericId` | 原配置数字 ID（整数）；建议唯一，但运行时唯一性以 `id` 为准 |
| `stats.maxHp` | 整数，界面/初始预览会使用 |
| `art.resources` | **必填**，结构见 §4；必须是本接口自己的资源清单 |
| `art.battleAssetId` | 必填；必须引用本接口 `art.resources.assets[]` 内的 `spine` 资产 |
| `art.portraitAssetId` | 可选；若提供，必须引用本接口 `art.resources.assets[]` 内的 `image` 资产 |

### 2.2 建议完整的字段

按 `docs/INTERFACE_CHANGES.md` §2 提供完整数据，尤其是：

- `nameEn`、`identity`、`stats`、`levelTable`/`statProfileSelection`、`statsEasy`（按内容适用）；
- `skills[]`：技能 ID、名称、分组、品阶、描述、`skillEffect`、`nextSkillId`、`isBigSkill`、`bigSkillPoint`、表现提示等；我方卡牌规则与技能展示会使用；
- `skillNext{}` 与 `skillGroups{}`（提供可合牌链时很重要）；
- `art.animations`（如 `idle/hit/die/skill1/skill2/unique`，仅表现提示）；
- `battleLogic: { "status": "not-supplied", "notes": "..." }`（角色接口不包含权威求解器）；
- `trace`（来源版本、证据路径、`verification`、notes）与 `sourceRecords`（如有）。

### 2.3 结构示例（占位值，不可直接当真实资源运行）

```json
{
  "format": "re1999-character",
  "schemaVersion": "0.1",
  "kind": "character",
  "id": "character.example",
  "name": "示例角色",
  "nameEn": "Example",
  "team": "ally",
  "numericId": 123456,
  "stats": {
    "level": 120,
    "maxHp": 4380
  },
  "skills": [
    {
      "id": 12345611,
      "name": "示例技能 I",
      "group": "active_1",
      "rank": 1,
      "skillEffect": 0,
      "description": "仅作接口结构示例"
    }
  ],
  "skillNext": {
    "12345611": 12345612
  },
  "art": {
    "battleAssetId": "character.example.skin.123456.fight",
    "portraitAssetId": "character.example.portrait",
    "animations": {
      "idle": "idle",
      "hit": "hit",
      "die": "die"
    },
    "resources": {
      "root": "interfaces/characters/character_example",
      "files": [
        {
          "path": "files/spine/example_fight.skel",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>"
        },
        {
          "path": "files/spine/example.atlas",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>"
        },
        {
          "path": "files/textures/example.png",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>",
          "mediaType": "image/png"
        },
        {
          "path": "files/images/example_portrait.png",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>",
          "mediaType": "image/png"
        }
      ],
      "assets": [
        {
          "id": "character.example.skin.123456.fight",
          "type": "spine",
          "usage": "fight",
          "skeleton": "files/spine/example_fight.skel",
          "skeletonFormat": "binary",
          "spineVersion": "4.2.36",
          "atlas": "files/spine/example.atlas",
          "pages": {
            "example.png": "files/textures/example.png"
          }
        },
        {
          "id": "character.example.portrait",
          "type": "image",
          "usage": "portrait",
          "path": "files/images/example_portrait.png"
        }
      ]
    }
  },
  "battleLogic": {
    "status": "not-supplied",
    "notes": "角色接口不包含权威伤害/AI/胜负求解。"
  },
  "trace": {
    "source": "custom-or-client-config",
    "sourceVersion": "填写来源版本",
    "evidence": [
      "填写来源文件或制作记录路径"
    ],
    "verification": "source-only 或 custom",
    "notes": "区分原版配置证据与原创内容。"
  }
}
```

> 示例中的哈希、ID、文件均只是格式占位，不能直接启动。实际交付必须替换为真实文件、真实字节数和真实 SHA-256。

### 2.4 敌方接口

敌人与我方角色使用**同一 schema、同一 `app/data/characters/` 目录**，只需：

- `"team": "enemy"`；
- `numericId` 使用敌方模板/配置 ID（河盗示例为 `180201`）；
- `art.battleAssetId` 指向本敌人接口的 Spine 资产；
- 若界面需要头像，提供 `art.portraitAssetId` 和本接口的 `image` 资产（河盗示例已提供）；
- 关卡 `enemyTeam.slots[].characterId` 必须使用该敌人的 `id`（例如 `enemy.180201`），不能只填数字 ID；
- 不允许把敌人的美术根目录放进我方角色目录，或引用我方角色/原版包的 assetId。

## 3. 关卡接口（`re1999-stage` v0.1）

### 3.1 必须满足的字段与引用

引擎硬性检查：

| 项目 | 要求 |
|---|---|
| `format` / `schemaVersion` / `kind` | `"re1999-stage"` / `"0.1"` / `"stage"` |
| `id` / `name` | 非空；`id` 全局唯一 |
| 顶层 `art.resources` | **必填**，本关卡自己的资源清单 |
| `chapter.coverAssetId` | 必填；必须是本关卡 `art.resources.assets[]` 内的 `image` 资产 |
| `scene.backgroundAssetId` | 必填；必须是本关卡 `art.resources.assets[]` 内的 `image` 资产 |
| `enemyTeam.slots` | 非空数组；每个槽位的 `characterId` 必须是已加载且 `team="enemy"` 的角色接口 ID |
| `scene.bgm.status` | 若写 `"imported"`，对应 `assetId` 必须在资源注册表中存在；当前 v0.1 美术接口只接受 `spine`/`image`，音频尚不支持，缺失时请保留 `"missing-resource"` 与原始 `rawId` |

关卡还应按完整 v0.1 提供：

- `episodeId`、`chapter`（`id/name/nameEn/index`、`coverAssetId`、`ambientMusic` 原始记录）；
- `episode`（描述、`battleId` 等）；
- `battle`：完整原始 `json_battle` 记录（`maxRound/playerMax/monsterMax/roleNum/winCondition/advancedCondition/...`，原样保留，不删未知字段）；
- `enemyTeam`：`groupRaw`、`slots[]`（`slot`、`monsterId`、`characterId`）、`battleMonsterMax`/`battlePlayerMax` 等；
- `scene`：场景 ID/名称/resName、`backgroundAssetId`、`backgroundAssetStatus`、BGM/环境音原始 ID 与状态、`settingsRaw`；
- `mechanics`：保留原始规则字段；未解释的机制不要自行填成已实现公式；
- `rewards`：候选奖励原始记录与关系说明（如果来源已解析）；
- `trace`：来源、版本、证据路径、`verification`、notes；
- `sourceRecords`（如有）。

### 3.2 关卡结构示例（占位值）

```json
{
  "format": "re1999-stage",
  "schemaVersion": "0.1",
  "kind": "stage",
  "id": "stage.example",
  "name": "示例关卡",
  "nameEn": "Example Stage",
  "episodeId": 99999,
  "chapter": {
    "id": 99,
    "name": "示例章节",
    "nameEn": "Example Chapter",
    "index": "1ST",
    "coverAssetId": "stage.example.cover",
    "ambientMusic": {
      "rawId": 0,
      "assetId": "audio.chapter.example.ambient",
      "status": "missing-resource",
      "notes": "当前没有音频文件"
    }
  },
  "episode": {
    "id": 99999,
    "name": "示例关卡",
    "battleId": 9999
  },
  "battle": {
    "id": 9999,
    "maxRound": 20,
    "playerMax": 3,
    "monsterMax": 3,
    "roleNum": 4,
    "winCondition": "1",
    "monsterGroupIds": "999999"
  },
  "enemyTeam": {
    "groupRaw": {
      "id": 999999,
      "monster": "999999"
    },
    "slots": [
      {
        "slot": 1,
        "monsterId": 999999,
        "characterId": "enemy.example"
      }
    ],
    "battleMonsterMax": 3,
    "battlePlayerMax": 3,
    "roleNum": 4
  },
  "scene": {
    "id": 999,
    "sceneLevelId": 99901,
    "name": "示例场景",
    "nameEn": "Example Scene",
    "resName": "example_scene",
    "backgroundAssetId": "stage.example.background",
    "backgroundAssetStatus": "original-or-custom",
    "bgm": {
      "rawId": 0,
      "assetId": "audio.stage.example.bgm",
      "status": "missing-resource",
      "notes": "当前没有音频文件"
    },
    "ambientSound": {
      "rawId": 0,
      "assetId": "audio.stage.example.ambient",
      "status": "missing-resource",
      "notes": "当前没有音频文件"
    }
  },
  "art": {
    "resources": {
      "root": "interfaces/stages/stage_example",
      "files": [
        {
          "path": "files/images/cover.png",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>",
          "mediaType": "image/png"
        },
        {
          "path": "files/images/background.png",
          "bytes": 123,
          "sha256": "<64位小写hex，替换为真实哈希>",
          "mediaType": "image/png"
        }
      ],
      "assets": [
        {
          "id": "stage.example.cover",
          "type": "image",
          "usage": "icon",
          "path": "files/images/cover.png"
        },
        {
          "id": "stage.example.background",
          "type": "image",
          "usage": "background",
          "path": "files/images/background.png"
        }
      ]
    }
  },
  "mechanics": {
    "status": "not-fully-interpreted",
    "entries": [],
    "rawBattleRuleFields": {},
    "notes": "保留原始配置，不自行推导规则。"
  },
  "trace": {
    "source": "custom-or-client-config",
    "sourceVersion": "填写来源版本",
    "evidence": [
      "填写来源或制作记录"
    ],
    "verification": "source-only 或 custom",
    "notes": "未验证的机制不得写成已实现公式。"
  }
}
```

### 3.3 关卡与敌人的配套要求

- 关卡 JSON 可以先放，但**启动前对应的敌人接口也必须已放进 `app/data/characters/`**；否则报 `CONTENT_CHARACTER_REF`，整个引擎启动失败。
- 关卡背景图、章节封面图必须随关卡接口自带，不能引用 `character_37`、`enemy_180201` 或其他关卡的资产目录。
- 关卡负责战斗的静态数据与编组；**权威回合事件（`RoundPacket`/`fightStep/actEffect/hurtInfo`）不是内容接口的一部分**，不要填成角色/关卡美术字段。

## 4. `art.resources` 的统一格式（角色/敌方/关卡相同）

```json
{
  "root": "interfaces/characters/character_example",
  "files": [
    {
      "path": "files/spine/example_fight.skel",
      "bytes": 659790,
      "sha256": "64位小写十六进制哈希",
      "mediaType": "application/octet-stream"
    },
    {
      "path": "files/textures/example.png",
      "bytes": 2930807,
      "sha256": "64位小写十六进制哈希",
      "mediaType": "image/png"
    }
  ],
  "assets": [
    {
      "id": "character.example.skin.123456.fight",
      "type": "spine",
      "usage": "fight",
      "skeleton": "files/spine/example_fight.skel",
      "skeletonFormat": "binary",
      "spineVersion": "4.2.36",
      "atlas": "files/spine/example.atlas",
      "pages": {
        "example.png": "files/textures/example.png"
      },
      "tags": [
        "character",
        "example"
      ]
    }
  ]
}
```

规则：

1. `root`：必填，安全相对路径，必须形如 `interfaces/characters/<目录>` 或 `interfaces/stages/<目录>`；目录必须实际存在且不是符号链接。
2. `files`：非空数组；每项包含：
   - `path`：相对 `root` 的路径，必须以 `files/` 开头，不能重复，不能穿越；
   - `bytes`：真实字节数（非负整数）；
   - `sha256`：真实文件内容的 64 位**小写**十六进制 SHA-256；
   - `mediaType`：可选（PNG 建议 `image/png`）。
3. `assets`：非空数组；每项必须有 `id`、`type`、`usage`：
   - `spine`：`skeleton`、`skeletonFormat`（`binary`/`json`）、`spineVersion`、`atlas`、`pages`（非空对象：**atlas 页名 → 本接口贴图文件路径**）；这些路径必须出现在本接口 `files[]` 中；
   - `image`：`path`（必须出现在本接口 `files[]` 中）；`usage` 示例：`portrait`、`background`、`icon`、`other`。
4. **一个接口只能引用自己的 `files[]`**。`battleAssetId`、`portraitAssetId`、`coverAssetId`、`backgroundAssetId` 必须在本接口 `assets[]` 中声明。资源 ID 全工程唯一，不能与已有接口或旧 Resource Pack 重名。
5. `files/` 下实际存在的每个文件都应在 `files[]` 中声明；离线 `interface_art.py` 会拒绝未声明文件。
6. 一个接口一个根目录；根目录不能与其他接口共用、互相嵌套（不区分 ASCII 大小写比较）。
7. **禁止复用原版/其他接口的美术**：新建角色、敌人、关卡必须自己制作/准备 Spine 或图片资源；不能只在角色 JSON 中填一个原版 assetId。接口校验只能阻止跨接口引用，不能证明美术原创性，制作方需自行保证资源可用。

## 5. 文件摆放与 SHA-256 生成

推荐目录布局：

```text
<root>/
  files/
    spine/
      <name>.skel
      <name>.atlas
    textures/
      <page>.png
    images/
      <portrait-or-background>.png
```

- 贴图文件名应与 `.atlas` 中页名一致，`pages` 的 key 写该页名，值写 `files/textures/...` 相对路径；至少一个页。
- 角色/敌人使用 `spine` 时，默认至少有一个战斗骨架资产；敌人可选头像 `image`。
- 关卡至少有一个封面 `image` 和一个背景 `image`。
- 可用下面的脚本生成 `files[]`（把 `ROOT` 改成实际接口目录；输出后复制到 JSON，或用于核对）：

```python
from pathlib import Path
import hashlib, json

ROOT = Path(r"app/resources/interfaces/characters/character_example")
files = []
for p in sorted((ROOT / "files").rglob("*")):
    if p.is_file():
        data = p.read_bytes()
        files.append({
            "path": p.relative_to(ROOT).as_posix(),
            "bytes": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        })
print(json.dumps(files, ensure_ascii=False, indent=2))
```

PowerShell 等价：

```powershell
$root = 'app\resources\interfaces\characters\character_example'
Get-ChildItem -Recurse -File (Join-Path $root 'files') | ForEach-Object {
  [pscustomobject]@{
    path   = $_.FullName.Substring((Resolve-Path $root).Path.Length + 1) -replace '\\', '/'
    bytes  = $_.Length
    sha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLowerInvariant()
  }
} | ConvertTo-Json -Depth 4
```

## 6. 交付后必须运行的校验

在仓库根目录（`D:\Codex Programes\Reverse1999-Research`）执行：

```powershell
# 0) 先确保没有残留应用进程占用旧数据（如有）
Get-Process re1999_win -ErrorAction SilentlyContinue | Stop-Process -Force

# 1) 离线校验所有接口美术（路径、目录互斥、大小、SHA-256、类型、引用、未声明文件）
.\.venv\Scripts\python.exe app\tools\interface_art.py

# 2) 引擎/内容加载与完整测试（会编译 Debug）
.\app\test.cmd Debug

# 3) 也可以单独运行已有 Debug 可执行校验
.\app\build\bin\Debug\x64\re1999_cli.exe validate
```

期望输出：

```text
interface art: OK (N interfaces, M local assets)
All engine/content tests passed.
```

`validate` 失败时退出码非 0，并返回结构化诊断。**在所有接口和配套敌人 JSON 都放好之前，不要把半成品 JSON 留在 `app/data/`**；当前引擎会一次性加载全部接口，任意一个失败会阻止启动。

常见诊断与处理：

| 诊断/现象 | 原因与处理 |
|---|---|
| `INTERFACE_ART_MISSING` | 角色/关卡缺少 `art.resources`；按 §4 添加 |
| `INTERFACE_ART_INVALID` | root 不在 `interfaces/`、files/assets 为空、路径不安全、字段类型错误等 |
| `INTERFACE_ART_ROOT_CONFLICT` | 两个接口共用/嵌套同一个美术根目录；改为各自独立目录 |
| `INTERFACE_ART_ROOT_MISSING` | `art.resources.root` 指向的目录不存在或为符号链接 |
| `INTERFACE_ART_FILE_MISSING` | `files[]` 中声明的文件不存在或路径越界 |
| `INTERFACE_ART_FILE_SIZE` | `bytes` 与实际文件大小不符；重新计算并更新 JSON |
| `INTERFACE_ART_FILE_HASH` | SHA-256 不符；重新计算并更新 JSON（必须为 64 位小写 hex） |
| `INTERFACE_ART_ASSET_INVALID` | spine 字段/pages 缺失，或引用了未在 `files[]` 声明的路径 |
| `INTERFACE_ART_ASSET_REF` | `battleAssetId`/`portraitAssetId`/封面/背景引用了别处资产 |
| `CONTENT_ASSET_REF` | 引用资产不存在、类型不对（如 battleAssetId 不是 spine） |
| `RESOURCE_DUPLICATE_ASSET` | assetId 与已有接口/旧包重复；换全局唯一的 ID |
| `CONTENT_DUPLICATE` / `CONTENT_SCHEMA` | 角色或关卡 `id` 重复、缺少 ID/name/team/numericId/stats 等 |
| `CONTENT_CHARACTER_REF` | 关卡 `enemyTeam.slots[].characterId` 找不到对应敌人或该接口不是 `team="enemy"` |
| `interface_art.py` 报未声明文件 | `files/` 下有文件没出现在 `files[]`；补清单或移除多余文件 |

## 7. 来源、证据与边界

- 解析/制作对话必须保留来源记录，并按项目约定在 `trace` 中写清：
  - `source`、`sourceVersion`、`evidence[]`、`verification`、`notes`；
  - 官方配置证据与原版运行时验证要区分（`source-only` 不等于游戏内已验证）；
  - 原创角色/敌人/关卡标为 `custom`，不得伪装成官方数据。
- 本次交付**不要求也不接受**把伤害公式、AI、胜负求解写进角色/关卡 JSON；`battleLogic` 保持 `"not-supplied"`。正式战斗规则由独立权威回合接口另管。
- 当前无 VFX 资源，`skills[].effectAssets` 留空/不提供，不要伪造特效文件；BGM/环境音当前只保留原始 ID/状态，`art.resources` v0.1 不支持 audio 资产。若要导入音频/VFX，需要先扩展接口 schema。
- 不修改 `app/src/`、构建脚本或校验器来绕过校验；需要新字段或新资源类型时，先在 `docs/requests/`（或交接消息）写明需求和验收用例，由接口维护方扩展。

## 8. 交接清单（其他对话交付时复制填写）

```markdown
## 本次接口/资源交付

- 我方角色：
  - 接口 JSON：`app/data/characters/<file>.json`（id=`...`）
  - 美术根目录：`app/resources/interfaces/characters/<dir>/`
  - assetIds：`...`（battleAssetId=`...`，portraitAssetId=`...`）
- 敌方角色：
  - 接口 JSON：`app/data/characters/<file>.json`（id=`...`，team=`enemy`）
  - 美术根目录：`app/resources/interfaces/characters/<dir>/`
  - assetIds：`...`
- 关卡：
  - 接口 JSON：`app/data/stages/<file>.json`（id=`...`）
  - 配套敌人 id：`...`
  - 美术根目录：`app/resources/interfaces/stages/<dir>/`
  - assetIds：`...`（coverAssetId=`...`，backgroundAssetId=`...`）
- 来源与证据：
  - sourceVersion / evidence / verification / notes：...
- 缺失或下一阶段：
  - VFX / BGM / 环境音 / 其他（明确写“未提供”）
- 校验结果：
  - `interface_art.py`：`interface art: OK (... interfaces, ... local assets)`
  - `re1999_cli validate` / `app/test.cmd Debug`：通过/失败（附诊断）
```

## 9. 当前示例索引

| 接口 | JSON | 美术根目录 | 说明 |
|---|---|---|---|
| 37（我方） | `app/data/characters/character_37.json` | `app/resources/interfaces/characters/character_37` | fight Spine；`battleAssetId` 本地声明 |
| 河盗（敌方） | `app/data/characters/enemy_180201.json` | `app/resources/interfaces/characters/enemy_180201` | fight Spine + 头像；`battleAssetId`/`portraitAssetId` 本地声明 |
| 关卡 10805 | `app/data/stages/stage_10805.json` | `app/resources/interfaces/stages/stage_10805` | 章节封面 + 派生近似背景；敌人槽引用 `enemy.180201` |

`app/resources/installed-packs.json` 当前为 `"packs": []`。旧 `app/resources/art/`、`app/resources/custom/` 目录仅保留为迁移/暂存来源，不是接口美术的运行时来源。接口美术的结构和校验细节以 `docs/INTERFACE_CHANGES.md` §2.1.1 和 `app/tools/interface_art.py` 为准。
