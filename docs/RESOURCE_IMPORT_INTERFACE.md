# 资源导入接口（Resource Pack v0.1 草案，待审查）

- 日期：2026-12-28
- 状态：**草案，等待维护者审查；导入工具尚未实现**
- 接口所有者：Windows 实现对话
- 使用方：负责游戏资源解析/制作的其他对话，以及后续内容数据制作对话
- 配套计划：`docs/PLAN_WINDOWS_IMPLEMENTATION.md`

> **状态提醒**：维护者于 2026-12-28 补充的要求（见 `docs/REQUIREMENTS_WINDOWS_IMPLEMENTATION.md`）尚未纳入本草案审查。内容接口将按“关卡”和“角色（包括敌我双方）”两类重新设计，关卡需涵盖 BGM、背景图、关卡机制等全部数据，正式战斗逻辑必须基于原版代码。本文件 v0.1 仅为资源级导入草案，关系与字段均待修订审查，不视为通过。

> **2026-12-29 维护者接口补充**：角色/关卡接口现在**必须保存自己的美术资源**：在每个接口 JSON 的 `art.resources` 中列出 `root`、`files[]`（路径/字节数/SHA-256）与 `assets[]`，文件放在 `app/resources/interfaces/...`；引擎启动时直接读取并验证这些资源。新角色/新关卡必须提供自制美术，不能只引用原版/已有接口的 `assetId`。Resource Pack 仍可作为资源制作/暂存格式，但不是接口美术的运行时来源；实际内容契约以 `docs/INTERFACE_CHANGES.md` §2.1.1 为准。

## 1. 边界声明

- 本对话只开发游戏工程（引擎、CLI、测试、WebView2 宿主、表现层、数据/资源加载与校验工具），**不解析游戏安装包、不提取/解码/生成游戏资源，也不修改 `original/`、`extracted/`、`outputs/`**。
- 其他对话完成资源解析或原创资源制作后，按本接口把结果整理为**资源包**交付；本对话只负责校验、安装、加载和显示。
- 资源包完整性校验 **不等于** 提取语义正确或游戏规则已验证。`origin: official` 表示资源来源声明；内容数据仍需按 `docs/INTERFACE_CHANGES.md` 的 `trace` 标注证据等级。
- 现有角色 37 的 `outputs/37/art/`、`extracted/37/art/` 和 `outputs/37/art/extraction-summary.json` 是接口设计的参考输入，也是后续 37 资源包的来源；其格式不是运行时契约，资源对话需要按本接口生成 manifest。

## 2. 两种交付物

| 交付物 | 内容 | 格式 owner | 生产方 | 消费方式 |
|---|---|---|---|---|
| **资源包 Resource Pack** | Spine 骨架/图集/贴图、静态图片等视觉资源及完整性信息 | 本文档 | 资源解析/资源制作对话 | `app/tools/resource_pack.py` 校验并安装到 `app/resources/` |
| **内容定义 Content Data** | 角色、技能、敌人、关卡、场景的可玩数值与规则，**并在 `art.resources` 内自带本接口的美术文件清单与资源描述** | `docs/INTERFACE_CHANGES.md` | 内容/规则数据对话（可与资源对话相同） | 引擎启动时加载并校验接口美术、`re1999_cli validate` 校验；`app/tools/interface_art.py` 离线校验 |

资源包不包含战斗数值或技能逻辑。**内容定义现在包含本接口自己的美术资源清单和文件**（Spine/PNG 等放在 `resources/interfaces/...`），因为新角色/新关卡需要独立制作美术，不能复用原版资源；Resource Pack 可作为制作/暂存格式，但接口运行时以 `art.resources` 为准。`assetId` 仍作为稳定引用键；资源更新只需更新接口资源文件与清单，不需要改 C++ 或 Web 代码。

## 3. 资源包目录

资源包可以是任意目录（建议放在工作区外的暂存区或 `work/resource-packs/<packId>/`），结构必须为：

```text
<PackRoot>/
  resource-pack.json          # 唯一 manifest，文件名固定
  files/                      # 全部资源文件，必须位于此目录下
    spine/...
    textures/...
    ...
```

manifest 使用 UTF-8 编码、无 BOM 的 JSON。`files/` 下可以有子目录；不允许符号链接、目录联接或重解析点。

## 4. Manifest v0.1

### 4.1 顶层字段

| 字段 | 必填 | 类型 | 约束 |
|---|---|---|---|
| `format` | 是 | string | 固定为 `"re1999-resource-pack"` |
| `schemaVersion` | 是 | string | 本版本为 `"0.1"` |
| `packId` | 是 | string | 全局唯一；`^[a-z0-9][a-z0-9._-]{2,63}$`，推荐如 `official.character.37` |
| `packVersion` | 是 | string | `^[0-9A-Za-z][0-9A-Za-z._+-]{0,63}$`，如 `4.1.0-180.r1` |
| `origin` | 是 | string | `"official"` 或 `"custom"` |
| `source` | 是 | object | 来源说明，见 4.2；`custom` 包也必须有 `producer` |
| `files` | 是 | array | 至少 1 项；列出 `files/` 下每一个文件，见 4.3 |
| `assets` | 是 | array | 至少 1 项；类型化资源描述，见 5 |
| `notes` | 否 | string | 自由说明 |

v0.1 对未知字段直接报错，避免拼写错误被静默忽略。新增字段或类型时必须更新 `schemaVersion`。

### 4.2 `source`

```json
{
  "producer": "resource-parser-chat",
  "gameVersion": "4.1.0",
  "versionCode": 180,
  "channel": "bilibili-android",
  "snapshot": "original/20261228-214032",
  "references": [
    "outputs/37/art/extraction-summary.json",
    "outputs/37/art/extracted-manifest.json"
  ]
}
```

- `producer` 必填，标识生产方/脚本名称。
- `gameVersion`、`versionCode`、`channel`、`snapshot`、`references` 对官方资源建议填写，对原创资源可省略。`snapshot`/`references` 是仓库根相对路径或说明性标识，不参与安装路径解析。
- 不得写入账号、凭据、远程 URL 或个人目录。

### 4.3 `files[]`

```json
{
  "path": "files/spine/306601_37_fight.skel",
  "bytes": 659790,
  "sha256": "c1df821fc389bbaa67dac8bccd3bc8b3bc75f47742325c558789e270e903a3ef",
  "mediaType": "application/octet-stream"
}
```

- `path` 必填：相对 pack 根的 POSIX 风格路径，必须以 `files/` 开头；禁止反斜杠、绝对路径、盘符、空段、`.`、`..`、尾斜杠；Windows 下按不区分大小写检查重复。
- `bytes` 必填：非负整数，必须等于实际文件字节数。
- `sha256` 必填：64 位小写十六进制，必须等于实际文件 SHA-256。
- `mediaType` 可选：信息性 MIME 类型，例如 `image/png`。
- `files/` 下的每个实际文件都必须出现在 manifest 中；manifest 中列出的每个文件都必须存在且校验一致。未被任何 `assets[]` 引用的已列出文件允许存在（例如辅助 OBJ、未来使用的 bloom 贴图）。

### 4.4 `assets[]` 通用字段

| 字段 | 必填 | 说明 |
|---|---|---|
| `id` | 是 | 全局唯一 `assetId`，`^[a-z0-9][a-z0-9._-]{1,127}$`；不同包之间也不得重复 |
| `type` | 是 | v0.1 支持 `"spine"`、`"image"` |
| `usage` | 是 | 资源用途；不同 `type` 的允许值见第 5 节 |
| `tags` | 否 | 字符串数组，仅信息性，例如 `["character","37","skin:306601"]` |
| `notes` | 否 | 字符串 |

资源文件路径必须引用 `files[]` 中已列出的 path。跨包引用文件不允许。

## 5. v0.1 支持的资源类型

### 5.1 `type: "spine"`

适用于角色、敌人、剧情/界面 Spine 4.2 资源；一个骨架（通常是一份 `.skel` 或 `.json` + 一个 `.atlas` + 图集页贴图）对应一个 asset。

```json
{
  "id": "character.37.skin.306601.fight",
  "type": "spine",
  "usage": "fight",
  "skeleton": "files/spine/306601_37_fight.skel",
  "skeletonFormat": "binary",
  "spineVersion": "4.2.36",
  "atlas": "files/spine/306601_37.atlas",
  "pages": {
    "306601_37.png": "files/textures/306601_37.png"
  },
  "tags": ["character", "37", "skin:306601"]
}
```

- `usage` 允许：`fight`、`room`、`ui`、`story`、`other`。
- `skeleton`：必填，二进制 `.skel` 或 JSON 骨架文件路径（必须在 `files[]` 中）。
- `skeletonFormat`：必填，`"binary"` 或 `"json"`。
- `spineVersion`：必填，生产方确认的 Spine 数据版本字符串，例如 `"4.2.36"`；游戏当前运行时为 4.2.36，其他版本应在交付说明中标注，加载阶段再验证兼容性。
- `atlas`：必填，`.atlas` 文件路径。
- `pages`：必填、非空对象；键必须是 `.atlas` 中出现的图集页文件名（例如 `306601_37.png`），值为对应贴图在 `files[]` 中的路径。运行时据此构造 `loadTextureAtlas` 的 `pageAliases`，所以**不要只写路径约定而漏掉页映射**。
- 当前 `viewer/` 的加载逻辑（`loadTextureAtlas(..., pageAliases)`、`SkeletonBinary`/`SkeletonJson`）即可由该描述直接驱动；不需要 Web 端解析 `.atlas` 来猜贴图路径。
- 一个资源包可以包含多个 spine asset（例如默认皮肤的 fight/room/ui，以及替换形态、`_s`、活动变体、其他皮肤），每个骨架单独一个 `id`，不要把一个骨架的多份文件拆成多个 asset。
- 现有 37 的 `306601_ytm` 使用 JSON 骨架（`306601_ytm.json`），因此 `skeletonFormat: "json"`；其余示例为二进制 `.skel`。

### 5.2 `type: "image"`

适用于静态图片资源（例如原创敌人立绘/占位图、背景、图标）。

```json
{
  "id": "custom.enemy.basic.portrait",
  "type": "image",
  "usage": "portrait",
  "path": "files/enemy/basic/portrait.png"
}
```

- `usage` 允许：`portrait`、`background`、`icon`、`other`。
- `path` 必填，必须在 `files[]` 中；v0.1 支持 PNG/JPEG/WebP，具体媒体类型由 `files[].mediaType` 标注，未标注时由扩展名判断。

### 5.3 尚未支持的资源类型

v0.1 **不接受** `audio`、`effect`、`font`、`live2d`、`video` 等类型；在对应阶段（特效/音频/Live2D）实现前，接口不伪造支持。需要这些资源时，先扩展本文件并提升 `schemaVersion`，再让其他对话生成对应包。

## 6. 现有角色 37 数据到接口的映射参考

现有导出产物（参考，不在本对话重新生成）与资源包字段对应关系：

| 现有产物/字段 | 资源包字段 |
|---|---|
| `extraction-summary.json` 的 `version.version_name` / `version_code` | `source.gameVersion` / `source.versionCode` |
| `bundles[].files[].path`（仓库相对 Windows 路径） | 复制/整理到 pack 的 `files/...`，改为 POSIX 相对路径并写入 `files[]` |
| `bundles[].files[].bytes`、`sha256` | `files[].bytes`、`files[].sha256`（重新按实际文件校验） |
| 某个 `*_fight.skel` / JSON 骨架 | `spine` asset 的 `skeleton`、`skeletonFormat` |
| 对应的 `*.atlas` | `atlas` |
| atlas 首页名（如 `306601_37.png`）及 `textures/306601_37.png` | `pages` 映射 |
| `extraction-summary.json` 的 bundle/skin 信息 | `tags`、`source.references`、`notes`（信息性） |

**片段示例**（不是完整 37 包；只展示默认皮肤战斗骨架的最小资产条目及其三个文件）：

```json
{
  "format": "re1999-resource-pack",
  "schemaVersion": "0.1",
  "packId": "official.character.37",
  "packVersion": "4.1.0-180.r1",
  "origin": "official",
  "source": {
    "producer": "resource-parser-chat",
    "gameVersion": "4.1.0",
    "versionCode": 180,
    "channel": "bilibili-android",
    "snapshot": "original/20261228-214032",
    "references": ["outputs/37/art/extraction-summary.json"]
  },
  "files": [
    {
      "path": "files/spine/306601_37.atlas",
      "bytes": 8799,
      "sha256": "2bc0a13a969d640757c71e5086a8e91c7d7ac0bf773f110da4da25953147080e"
    },
    {
      "path": "files/spine/306601_37_fight.skel",
      "bytes": 659790,
      "sha256": "c1df821fc389bbaa67dac8bccd3bc8b3bc75f47742325c558789e270e903a3ef"
    },
    {
      "path": "files/textures/306601_37.png",
      "bytes": 2930807,
      "sha256": "9b1f4f3e1164df7831ff3a57bca24dd26bfa3b6e9cfc35bf2a8c8fe7ce325ead",
      "mediaType": "image/png"
    }
  ],
  "assets": [
    {
      "id": "character.37.skin.306601.fight",
      "type": "spine",
      "usage": "fight",
      "skeleton": "files/spine/306601_37_fight.skel",
      "skeletonFormat": "binary",
      "spineVersion": "4.2.36",
      "atlas": "files/spine/306601_37.atlas",
      "pages": {
        "306601_37.png": "files/textures/306601_37.png"
      },
      "tags": ["character", "37", "skin:306601"]
    }
  ]
}
```

完整的 37 包可以包含全部 9 个已提取包的 64 个文件并在 `assets[]` 中逐骨架登记（默认形态、`_s` 替换、五套皮肤、往日剧情、`ytm` JSON）。是否把 Bloom/OBJ 一并列入 `files[]` 由资源对话按用途决定；列入时必须校验实际文件，未列入不影响 v0.1 的运行时。

## 7. 安装布局与导入工具

### 7.1 安装布局

通过校验后，导入工具复制到游戏工程：

```text
app/resources/
  art/<packId>/resource-pack.json
  art/<packId>/files/...            # origin = official
  custom/<packId>/resource-pack.json
  custom/<packId>/files/...         # origin = custom
  installed-packs.json              # 工具生成的索引，不手工编辑
```

- `origin` 与安装根目录必须一致；`official` 进 `art/`，`custom` 进 `custom/`。
- `installed-packs.json` 记录每个已安装包的 `packId`、`packVersion`、`origin`、相对目录、manifest SHA-256 和 `assetIds`；供引擎加载和内容校验引用。
- 不把资源包复制到 `original/`、`extracted/` 或客户端/模拟器目录；不修改 `app/web/`、`app/src/`。

### 7.2 导入工具（M1.0 实现）

工具位置：`app/tools/resource_pack.py`（仅开发/导入工具，使用项目 `.venv` 的 Python 3.10+ 标准库；游戏运行时不需要 Python）。

```text
python app/tools/resource_pack.py validate <pack-root> [--report <file>]
python app/tools/resource_pack.py install <pack-root> [--replace] [--dry-run]
python app/tools/resource_pack.py list
```

退出码：`0` 成功；`2` 命令行用法错误；`3` 包校验失败；`4` I/O、冲突或安装失败。`--report` 输出机器可读 JSON，至少包含 `ok`、`packId` 和 `errors[]`（每项有稳定 `code`、`path`、`message`）。

`validate` 只读检查：manifest 字段、路径安全、文件存在、大小/SHA-256、重复 packId/assetId、资源引用、已安装冲突。`install` 先完整 validate，再复制到临时目录并校验，通过后移动到目标位置并更新索引。默认拒绝覆盖已安装的 `packId`；`--replace` 才允许替换，并保留备份目录，失败时回滚。

导入工具**不解析** `.skel`/`.atlas`/PNG 语义，也不从原始游戏包提取资源；它只执行本文件和完整性规则。Spine 实际可读性由 M2 的加载冒烟测试验证。

### 7.3 错误码族（v0.1 约定）

`PACK_FORMAT`、`PACK_UNSUPPORTED_VERSION`、`PACK_SCHEMA`、`PACK_FIELD_UNKNOWN`、`PACK_PATH`、`PACK_DUPLICATE`、`PACK_FILE_MISSING`、`PACK_UNDECLARED_FILE`、`PACK_HASH_MISMATCH`、`PACK_SIZE_MISMATCH`、`PACK_ASSET_REF`、`PACK_ID_CONFLICT`、`PACK_INSTALL_CONFLICT`。实现时可以增加更细的 code，但不得改变已发布 code 的含义。

## 8. 内容数据如何引用资源

内容对话按 `docs/INTERFACE_CHANGES.md` 的 content schema 定义角色/敌人/关卡时，用 `assetId` 绑定视觉资源，例如：

```json
{
  "art": {
    "battle": "character.37.skin.306601.fight",
    "portrait": "character.37.skin.306601.portrait",
    "animations": {
      "idle": "idle",
      "hit": "hit",
      "defeat": "die"
    }
  }
}
```

- `art` 中字段的最终名称以 `docs/INTERFACE_CHANGES.md` 的 content schema 为准；资源包只保证 `assetId` 可解析。
- 动作名必须来自对应 Spine 资源实际包含的动画（`viewer/` 的运行时枚举可验证）；不存在的动画由内容校验或加载测试报告错误，不静默替换。
- 内容加载器若找不到 `assetId`、资源清单哈希不符或文件缺失，返回明确错误并阻止进入关卡，不进入“无资源空画面”继续运行。

## 9. 交给其他对话的操作流程

1. 阅读本文件与 `docs/PLAN_WINDOWS_IMPLEMENTATION.md`；不要修改 `app/src/`、`app/web/` 或 `.sln`。
2. 解析/制作完成后，把目标资源复制到一个独立的 pack 目录，保持 `files/` 布局；计算每个文件的字节数与 SHA-256，写 `resource-pack.json`。
3. 在仓库根目录运行 `python app/tools/resource_pack.py validate <pack-root> --report <report.json>`；根据 `errors[]` 修正，直到退出码 0。
4. 把通过校验的 pack 目录交给实现/维护者，或在批准后运行 `install` 安装；不要直接往 `app/resources/` 手工拷贝。
5. 资源包更新用新的 `packVersion`；`packId` 变更或 `assetId` 破坏性变更需同步通知内容对话并记录在接口变更中。

## 10. 审查时需确认的接口要点

1. `resource-pack.json` + `files/` 的 pack 目录形式，以及 `validate/install/list` 三个工具子命令。
2. v0.1 只支持 `spine` 与 `image`，其他类型待对应功能阶段再扩展；不把音频/特效/Live2D 提前塞入未验证结构。
3. Spine 资源以 `skeleton + skeletonFormat + spineVersion + atlas + pages` 描述，`pages` 显式声明图集页到文件的映射。
4. 安装目录按 `origin` 分为 `app/resources/art/<packId>/` 与 `app/resources/custom/<packId>/`，由生成的 `installed-packs.json` 索引。
5. 内容数据与资源包分离，通过全局唯一 `assetId` 引用；资源包不携带战斗数值/规则。
