# 第三方依赖记录

所有版本均为当前工程锁定的版本。新增或升级依赖时必须更新本文件，并记录许可证与来源。

## nlohmann/json

- 版本：3.12.0（单头文件）
- 来源：https://github.com/nlohmann/json/releases/tag/v3.12.0
- 本地位置：`app/third_party/nlohmann/json.hpp`
- 许可证：MIT，全文见 `app/third_party/nlohmann/LICENSE.MIT`
- SHA-256（json.hpp）：`AAF127C04CB31C406E5B04A63F1AE89369FCCDE6D8FA7CDDA1ED4F32DFC5DE63`
- 集成方式：随仓库提供；`Directory.Build.props` 将 `app/third_party` 加入所有项目的附加包含目录，可在工程中直接 `#include <nlohmann/json.hpp>`。

## Microsoft.Web.WebView2

- 版本：1.0.4402.50（固定版本，非浮动版本）
- 来源：https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.4402.50
- 许可证：BSD-3-Clause 风格许可；包内 `LICENSE.txt`、`NOTICE.txt` 副本保存在 `app/third_party/webview2/`
- 集成方式：`re1999_win.vcxproj` 的 `PackageReference`；首次构建由 NuGet 还原到用户级全局包缓存。包的原生目标文件会为 C++ 工程添加头文件包含路径、链接 `WebView2Loader.dll.lib`，并把 `x64` 的 `WebView2Loader.dll` 复制到输出目录。
- 运行时：WebView2 SDK 不等于浏览器运行时；目标机器必须具备 WebView2 Runtime。2026-12-28 检查开发机已安装 Evergreen Runtime **159.0.4402.78**。发布前需要确定最低兼容运行时，并在分发包中准备固定版本运行时或安装引导。
- 当前验证范围：SDK 已通过编译包含与输出文件检查；WebView2 窗口初始化尚未实现，也未做运行时行为验证。

## 尚未接入

- Spine WebGL 运行时：当前位于 `viewer/`，待 M2 迁移到 `app/web/` 时记录版本、许可证与文件哈希。

## Lua 5.5.1 (R126)

[Official source](https://www.lua.org/ftp/lua-5.5.1.tar.gz), SHA256
`1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce`.
MIT notice in lua/LICENSE.txt, distributed as Lua-LICENSE.txt.
The engine builds the vendored C core, auxiliary library and math library.
Only the restricted math table is exposed to battle packages.
