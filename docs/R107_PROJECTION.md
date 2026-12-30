# r107 世界坐标投影接口

音频：忽略。10 号事件在扩展分派前直接跳过。

本地四份 definition.json 的 30 号事件已核对。交接 ZIP 提供镜头引用与区间，没有镜头逐帧矩阵。目前四包均无 camera.json，运行时沿用原站位。仅投影算法通过合成数据测试，未验证原版画面。

|角色目录|tracks 键|开始 ms|轨道长度 ms|
|---|---|---:|---:|
|character_3066|306601_37/37_unique|0|11000|
|character_3079|307901_6/6_unique|1850|11000|
|character_3083|308301_qn/qn_unique|0|12300|
|character_3053|305301_yaxian/yaxian_unique|0|9300|

## 自有镜头数据

在角色包 definition.json 旁放置 camera.json，重启程序。示意为一秒静止正交镜头，sample 是示例键。

```json
{"format":"world-camera-v1","tracks":{"sample":{"aspect":1,"frames":[
  {"ms":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1],"points":{"caster":[0,0,0,1]}},
  {"ms":1000,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1],"points":{"caster":[0,0,0,1]}}
]}}}
```

- app/src/engine/src/engine.cpp 仅为有文件的角色提供 cameraFile，限制 8 MiB。app/web/index.html 加载 app/web/js/projection.js，app/web/js/app.js 异步读取，未完成或缺轨时保持默认站位。
- 每条轨道含 2 至 7201 帧。ms 从镜头事件开始算，严格递增，首尾为 0 和事件时长。矩阵为行主序的世界到裁剪空间矩阵，右乘齐次列向量，镜头前 w 为正。aspect 为原宽高比，按固定垂直视场适配。相邻矩阵和角色点按分量线性插值，适用于密集采样。
- points 各帧保持相同角色键。caster、target、defender0 起的受击列表以及 extra/临时编号均可用。值依次为脚底世界 x、y、z 和沿正 Y 的高度。输入需包含移动和镜头距离修正。当前支持直立 Spine 的位置、高度和跟随锚点，未处理三维场景重建、骨架倾斜、遮挡或原生曲线求值。
- app/web/js/presentation.js 负责分派与音频忽略。scripts/test_projection.cjs 验证透视除法、宽高比、裁剪、时间范围与清理。另运行 node scripts/test_presentation.cjs 和 Release validate。
