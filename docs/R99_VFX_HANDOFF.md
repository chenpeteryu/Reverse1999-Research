# r99 特效制作交接 · 4.2.0 / 190

交付给特效 agent。工作目录是项目根目录，以下 VFX 指 outputs/art-assets/4.2.0-190/vfx。原始 interfaces、source、timelines 均保持原样。只向 VFX/renders 写入正式制作结果。所有素材、任务索引、烘焙帧、运行时角色定义和测试标记均留在本机，不推送 GitHub。

## 任务顺序

1. 读取 VFX/runtime/jobs.json，优先制作 bindings 非空的条目。任务的 fragment 指向角色源包，按 assetId 反查 art.resources.assets 中的 bundle、prefab、dependencies、sourceInventory。文件路径相对 fragment 所在文件夹。先完成 character.37.skin.306601.vfx.skill1.01 至该时间线其余条目，验证施法、飞行与命中后再扩展。
2. 默认皮肤共 60 个待制作资产。37 有 12 个，6 有 7 个，曲娘有 9 个，牙仙和露西各 16 个。对应 35 行技能、140 条引用。一个资产可多次出现在同一时间线，保留各自的触发时间。其余 483 条包含其他皮肤、被动和未匹配资产，仅保留清单，不按名称强行绑定。
3. 核查牙仙 30530131 的 effects/prefabs/roleeffects/roleeffect_uniformsize.prefab。确认它是尺寸控制还是独立可见特效。若可见，补齐源清单与依赖再重新生成。记录处理结果。被动、升华、非默认皮肤需补各自时间线及对应运行时技能或换肤路由。
4. 在 Unity 或等效粒子渲染器中还原材质、网格、粒子、相机、左右分支和透明通道。检查拖尾、边缘黑底、镜像、遮挡、全屏范围。不要把纹理图集当成动画或用占位帧交付。无法还原的条目保留待办并说明原因。

## 回传格式

每个资产单独建目录 VFX/renders/<assetId>/，放 clip.json 和 layer0/0000.png、layer0/0001.png 等。下面为 2 层、每层 24 帧的格式示例。两层都要提供 0000 至 0023 的完整序列。帧间空白用全透明图表示，整段不能全透明。

```json
{
  "format": "runtime-vfx-clip-v1",
  "assetId": "character.37.skin.306601.vfx.skill1.01",
  "fps": 24,
  "frameCount": 24,
  "anchor": {"x": 0.5, "y": 0.5},
  "scale": 1.0,
  "layers": [{"blend": "normal"}, {"blend": "additive"}]
}
```

- fps 为 1–240 整数，frameCount 为 1–4096 整数，时长最长 30 秒。1–16 层，均为同尺寸、单边不超过 4096 像素的 RGBA PNG。层号从 0 起，按数组顺序叠加。scale 范围 0.01–20，锚点是贴图内 0–1 的归一化位置。主程序基准宽度为 clamp(80px,9vw,150px)。
- 施法者定位取角色中心。客户端事件 5 对应 cast/caster，7 对应 cast/center，6 暂按 cast/center 处理，飞行轨迹需预烘焙或另提动态轨迹需求。以上延迟来自原时间线的 startMs。8、28 对应 hit/target，延迟 0，跟随实际伤害或治疗事件。一次行动多伤害事件可能多次触发，未按原版 DefHit 比例拆分。当前不承诺摄像机、动态追踪、过场与原版逐帧同步。
- VFX/runtime/timelines.json 保留五人 15 条默认技能时间线，行内依次为秒数、事件类型、prefab 路径。来源为 source/rolestimeline.dat 的 m_Tracks、m_Clips、m_Start、ParamList，事件解释参考 FightSkillComp。时间线记录 65 条，64 条匹配包内路径，1 条待核查。触发点是当前播放器适配约定。

## 编译、验收与安装

```powershell
.\.venv\Scripts\python.exe scripts/runtime_vfx_420.py
.\.venv\Scripts\python.exe scripts/test_runtime_vfx_420.py
.\.venv\Scripts\python.exe scripts/runtime_vfx_420.py --install
.\app\build\bin\Release\x64\re1999_cli.exe validate --app-root app
```

第一条更新 VFX/runtime 下的任务、时间线、interfaces/report.json 和每角色 runtime.fragment.json。缺失 clip.json 只进入 pending，已提交但格式错误的包中止编译。第二条只在临时应用副本测试两层标记、缺帧拒绝、35 行绑定、重复安装及 CLI。第三条只在正式帧通过检查后执行，允许分批安装，按角色已有 art.resources.root 复制文件并合并技能。若同 ID 已有内容不同则中止，请保留定制资源并交回主程序 agent 处理版本更新。安装后重启应用。

主程序接收 type=vfx、usage=skill、kind=flipbook，使用 layers[].frames、fps、frameCount、durationMs、anchor、loop=false。每个文件声明 path、bytes、sha256。技能 effectAssets 引用 assetId、trigger、anchor、delayMs、scale。禁止将源包 kind=unity-prefab 直接注册到 WebView。最终交付附每角色完成数、未解决项、实际截图及实战对照记录。

## 本轮文件与验证

scripts/runtime_vfx_420.py 编译任务、帧包、安装片段。scripts/test_runtime_vfx_420.py 在隔离应用验证。现有 C++ 注册器和 WebView 播放器沿用 r94。源包 597 个文件通过大小与 SHA-256 核验。隔离标记通过 CLI，WebView2 94 项通过，含真实技能调用时双层换帧加载检查。当前正式帧 0 个，尚未验收原版视觉效果。
