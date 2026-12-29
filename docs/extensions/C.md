# C · 内容、资源与动画适配（r89）

## 状态

已实现并验证。仅引用 `app/resources/interfaces` 中已有资源，不复制原版美术/音频/原表，不改正式角色数据库。

## 实际文件

- `app/web/js/local-assets.js`
  - `window.LocalAssets`：`init`（读取映射表）、`configure`（catalog/assets）、`resolveActor`、`resolveSkill`、`createSession`。
  - 会话提供 `playAction`（Promise + `onComplete/onError/onCancel/onPlaceholder`）、`cancel/cancelAll`、`setSpeed`、`dispose`、`getStats`。
  - 以 `entityId` 关联实例，按 `characterId` 查角色/Spine，按技能 ID 查 `presentationAnimation`；缺素材/缺动画产生占位并记录原因。
  - 每个动作 token 只会 settle 一次；取消/释放不会触发完成；计时只随 UI 速度缩放，U 仍按顺序 await。
- `app/tools/local_asset_map.py`
  - 生成/校验 `app/web/local-assets-map.json`；支持 `--check`。
  - 校验角色 `battleAssetId/portraitAssetId` 在其 `art.resources.assets` 中声明、资源文件存在、技能 `presentationAnimation` 在动画/源动画列表中。
- `app/web/local-assets-map.json`
  - 当前覆盖 2 个角色（`character.37`、`enemy.180201`）和 1 个关卡（`stage.10805`），并显式标记合成夹具实体 A/E/S、技能 1/2 为 synthetic 占位。

## 验证命令与结果

```powershell
.\.venv\Scripts\python.exe app\tools\local_asset_map.py --check
.\.venv\Scripts\python.exe app\tools\interface_art.py
.\.venv\Scripts\python.exe app\tools\local_ui_regression.py --port 9395 --shots-dir work\r89-local-ui-shots
```

- 映射检查：`OK: app/web/local-assets-map.json current; 2 characters, 1 stages`；生成时 3 个 fixture entities。
- `interface_art.py`：`OK (3 interfaces, 5 local assets)`。
- UI 回归资源断言通过：mapping 覆盖 37/河盗/10805；character.37 解析到 Spine；A 占位；缺素材回调恰好一次（complete=1、placeholder=1、error=0）；取消动作 cancel=1、complete=0；dispose 不再回调。
- 截图：`work/r89-local-ui-shots/01_local_select.png` 等显示 A/E/S 可辨识占位，37/河盗正式素材在旧回放仍正常。

## 待办 / 未测

- 当前资源映射表覆盖 37、河盗、10805；更多角色/关卡加入 `app/data` 后可重新生成扩展（脚本动态扫描）。
- 未导入/复制 VFX、BGM、环境音；缺资源继续占位。Spine 真实结束事件未绑定，播放时长按动画时长估算。
- UI 速度接口已提供但当前主界面未暴露速度滑块；停止/退出释放路径已验证，未验证真实纹理上传后的显存回收细节。

## 回退

1. 删除 `app/web/js/local-assets.js`、`app/web/local-assets-map.json`、`app/tools/local_asset_map.py`；
2. 还原 `index.html` 脚本引用与 U 的适配调用；
3. 不影响 `app/resources`、`app/data` 或主线内容接口。重新运行旧回放回归确认。
