# r106 技能演出接口

## 已接入的本地内容

证据来自 work/R99-VFX-Four-Char-Handoff-v1.zip 的 manifests/unique-timeline-all-tracks.txt、work/debug-snapshot-vfx-four/app 的已编译帧包和 extracted/420-lua-src 下 FightTLEventEntityVisible、FightTLEventEntityRenderOrder、FightTLEventUIVisible 的反编译结果。参见本地 docs/R99_UNIQUE_TIMELINE_GAPS.md。

scripts/install_presentation.py 在项目根目录运行。需要同时具备上述 ZIP 和本地快照。按角色比较非特效字段，备份原定义，核对帧文件 SHA-256 后按包替换 definition.json。脚本会覆盖既有特效绑定和演出轨道，重跑前检查改动。逐包安装，失败时检查已写入的包。此次备份在 work/presentation-backup-wa3lw204。新增 files/vfx 不进入 Git。

|角色目录|特效数|仪式事件数|轨道总长|
|---|---:|---:|---:|
|character_3066|12|14|11000 ms|
|character_3079|7|29|12850 ms|
|character_3083|9|30|12300 ms|
|character_3053|15|25|9300 ms|

## 接入规则

- app/src/engine/src/engine.cpp 将技能的 presentationEvents 校验并传给目录消息。每条含整数 type、startMs、durationMs 和字符串数组 params。最多 512 条，事件终点不超过 60000 ms。源参数按原顺序保存。禁止从参数执行代码或直接加载外部文件。
- app/web/index.html 在 app.js 前加载 app/web/js/presentation.js。app/web/js/app.js 在本地 cast 分支传入角色、主目标及本次受击目标集合，等待轨道结束。effectAssets 的 cast 延迟从首个 9 号动作开始计，hit 仍由实际伤害或治疗事件触发。普通技能保留旧路径。Canvas 图层解码完成后才换帧。跳过或离场清理图层并取消演出。调试入口 __re1999Test.debugPresentation(实体键,技能号,目标键) 仅播演出。
- 内建处理 9 动作、13 双方显隐和过渡、20 血条、21 演员间排序、26 背景以及 11 同皮肤同骨架已有动画。当前仅确认 37 的 unique_1 能实例化。临时骨架沿用施法者站位。未支持完整 UI、特殊可见性例外与场景深度。
- 扩展模块在 presentation.js 后加载。BattlePresentation.register(type, handler) 返回注销函数，同一类型的注册会替换默认实现。handler 在轨道开始收到 event、caster、target、defenders、stage、camera 和 position，可返回 sample(相对毫秒) 与 exit()。在退出时释放自有资源。演出不能写战斗状态。

下一步由镜头解析侧提供 30 的 params[0] 对应镜头和 36 距离修正的合成采样，并将 0 的世界位置投影到同一屏幕空间。以下为调用示意，lookupProjection 由解析侧实现，缺数据则跳过。

```js
BattlePresentation.register(30, ({event, camera, position, caster}) => {
  const track = lookupProjection(event.params[0]);
  if (!track) return;
  return {
    sample(ms) {
      const p = track.sample(ms);
      camera(p.dx, p.dy, p.zoom);
      position(caster, p.x, p.baseline, p.height);
    },
    exit() { camera(0, 0, 1); }
  };
});
```

camera 是画布、特效层和背景的二维平移缩放，原点在视口中心，dx/dy 为视口宽高比例。position 的 x、脚底 baseline 和高度按未施加镜头的画布归一化，左上为原点。不要重复应用投影偏移。

## 缺口与验证范围

无原版相机投影、曲娘独立马和分身骨架与挂点 10/11、禁旋转、3D Boss、条件跳转或角色 RT。音频：忽略。牙仙 other.02、skill2.03 未安装。全场和飞行效果沿用已烘焙片段，未恢复完整深度和路径。回放未接入本地仪式调度。

Release validate 和 interface_art.py 通过，627 项资源。引擎测试通过。node scripts/test_presentation.cjs 用合成时钟验证延时、适配器及恢复。独立 WebView2 以调试入口触发四个仪式，检查动作、帧层、背景、临时骨架和取消，牙仙验证自然结束。未实战逐张抽到并打出四个仪式，未完成原版逐帧对照。
