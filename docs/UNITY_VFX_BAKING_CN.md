# 从 Unity 特效源包到 r94 播放器

适用本地 4.2.0-190、r99 制作接口。先跑通 37 的一技能第一个特效。完成标准是能在模拟器里看到正确的起手特效，并能与实战录像对照。一个片段通过后再处理飞行和命中。

## 1. 找到源包并确认版本

在项目根目录打开 PowerShell，保持这个窗口供后续步骤使用。下面只读取清单和文件头。

```powershell
Set-Location 'D:\Codex Programes\Reverse1999-Research'
$v = Join-Path $PWD 'outputs/art-assets/4.2.0-190/vfx'
$id = 'character.37.skin.306601.vfx.skill1.01'
$j = (Get-Content "$v/runtime/jobs.json" -Raw -Encoding UTF8 | ConvertFrom-Json).assets | Where-Object assetId -eq $id
$f = Join-Path $v $j.fragment
$a = (Get-Content $f -Raw -Encoding UTF8 | ConvertFrom-Json).art.resources.assets | Where-Object id -eq $id
$j.bindings | Format-Table
$a.prefab
foreach ($rel in (@($a.dependencies) + $a.bundle)) {
    $path = Join-Path (Split-Path $f) $rel
    $stream = [IO.File]::OpenRead($path)
    try {
        $buf = New-Object byte[] 256
        $n = $stream.Read($buf,0,$buf.Length)
        $s = [Text.Encoding]::ASCII.GetString($buf,0,$n)
        $off = $s.IndexOf("UnityFS`0",[StringComparison]::Ordinal)
        if ($off -lt 0) { throw "缺少 UnityFS 文件头 $path" }
        "$off  $path"
    } finally { $stream.Dispose() }
}
```

最后一行是主包，前面是依赖。样本主包 bf8f2a579138bc070ad7e24e6a113de7.dat 的 UnityFS 起点为 1，版本为 2022.3.62f2。逐文件使用检测值。路径相对 fragment 所在目录。若清单缺失，先确认本机有完整源包，再运行第 4 节第一条命令重建任务。

## 2. 先让 Unity 显示正确的粒子

1. 打开 Unity Hub → Installs → Install Editor。优先匹配包头版本，可查 [Unity 版本归档](https://unity.com/releases/editor/archive)。找不到精确补丁时，同系列 2022.3 LTS 只能用于兼容性试验。新建独立 3D 工程，保存在仓库外。按源项目选择渲染管线。若确认是 Android 包，安装 Android Build Support 并切换对应构建目标，仍需验证设备和着色器兼容性。
2. 工程需要一个加载脚本。下方是 C# 实现要点，需接入自己的 MonoBehaviour 或编辑器工具。将上节输出的每行拆成偏移和完整路径，逐个调用 [LoadFromFile](https://docs.unity3d.com/2022.3/Documentation/ScriptReference/AssetBundle.LoadFromFile.html)，保存返回值，依赖加载完才读取主包对象。不要修改原始 dat。

```csharp
// 每个包执行一次，path 为完整路径，offset 为检测到的非负整数
var bundle = UnityEngine.AssetBundle.LoadFromFile(path, 0, (ulong)offset);
if (bundle == null) throw new System.Exception(path);
```

3. 用主包 GetAllAssetNames() 查找以 effects/prefabs/v1a4_37/37_skill1_01_s2.prefab 结尾的唯一完整名称。用主包 LoadAsset<GameObject>(完整名称)，再 Instantiate 到原点。保留依赖直到采集结束。名称不唯一时停止核对。源清单本身无法播放。
4. 在 Game 视图检查粒子、网格、拖尾、Animator 和材质。粉色通常提示 Shader 不可用，先查 Console、平台和渲染管线。缺失控制脚本时核对激活分支、左右方向与生命周期。单靠安装 Editor 无法补齐这些内容。无法确认视觉效果时保留 pending。

## 3. 采集一段可复现的透明序列

先在工程外的临时目录试烘焙。建议从 1024×1024、24 fps 开始，按实际尾迹长度决定帧数。以下为采集器实现步骤，仓库的 Python 编译器只接收已渲染的图片。

1. 专用相机只拍特效层，背景 Solid Color，RGBA 全零，输出带 Alpha 的 ARGB32 RenderTexture。固定机位和画幅，检查峰值范围，留出拖尾边距。记下施法点在画面中的归一化坐标。
2. 以特效激活为局部零点。固定每个粒子系统的随机种子。对纯粒子分支，按帧号 n 从 0 开始，对互不嵌套的粒子根调用 [Simulate](https://docs.unity3d.com/2022.3/Documentation/ScriptReference/ParticleSystem.Simulate.html) 如下。包含 Animator、脚本位移或外部拖尾的效果需要同步推进这些状态，按固定步长连续采集并核对原录像。

```csharp
ps.Simulate(n / (float)fps, true, true, false);
```

3. 每次模拟后渲染相机，设置 RenderTexture.active，使用 RGBA32 Texture2D.ReadPixels、Apply、EncodeToPNG 写出四位帧号，再恢复原 active。普通透明和加色分层采集，保持时间、画幅、种子一致。检查加色层是否有 RGB 却没有 Alpha，普通层是否重复乘了 Alpha。分别叠到黑底和白底检查边缘。每帧单独裁剪会导致位置跳动。
4. 例如实测 1 秒就采 0000 至 0023。循环粒子按技能结束时机停止发射，保留消散过程。不要把时间线 startMs 再烘成片头等待。样本技能 30660111 在 0 ms 由 cast/caster 触发。命中由 hit/target 事件驱动，飞行轨迹需另行处理，详见 [交接说明](R99_VFX_HANDOFF.md)。

## 4. 放入成片并检查

将真实序列放入第一节的 $v/renders/$id/layer0/。核对齐全后最后写入同级目录 $v/renders/$id/clip.json。下面仅适用于单层普通混合、居中、24 帧的例子。

```json
{
  "format": "runtime-vfx-clip-v1",
  "assetId": "character.37.skin.306601.vfx.skill1.01",
  "fps": 24,
  "frameCount": 24,
  "anchor": {"x": 0.5, "y": 0.5},
  "scale": 1.0,
  "layers": [{"blend": "normal"}]
}
```

有加色层时追加 {"blend":"additive"} 并提供 layer1 的完整同步序列。所有层同尺寸 RGBA PNG，单边最多 4096，序号从 0000 连续排列，不能多图、缺图或整段透明。允许 1–16 层、1–240 fps、1–4096 帧且不超过 30 秒。anchor 两轴为 0–1，scale 为 0.01–20。

```powershell
.\.venv\Scripts\python.exe scripts/runtime_vfx_420.py
.\.venv\Scripts\python.exe scripts/test_runtime_vfx_420.py
```

逐条运行，报错就停。第一条刷新任务和编译结果，检查 runtime/interfaces/report.json 和角色 runtime.fragment.json 中是否出现对应 flipbook。缺 clip.json 只会留在 pending，命令成功也可能没有成片。第二条为隔离接口测试，无法证明实际画面正确。

## 5. 安装与回看

关闭应用，备份 app 中要改的角色定义及资源。安装命令会处理所有已通过编译的片段。确认范围后执行。

```powershell
.\.venv\Scripts\python.exe scripts/runtime_vfx_420.py --install
.\app\build\bin\Release\x64\re1999_cli.exe validate --app-root app
```

若同 ID 内容冲突，保留原资源并核对版本。验证通过后重启应用，用 37 释放一技能，检查起手位置、方向、首尾帧、背景和重复施放。保存截图与实战对照，分别记录编译、安装、画面验收结果。仅完成起手时，飞行与命中仍待制作。

依据为 scripts/runtime_vfx_420.py 的 bundle、compile_clip、install，以及本地 runtime/jobs.json 和角色 fragment。本文未执行 Unity 烘焙。源包、帧和本地角色文件均不提交。
