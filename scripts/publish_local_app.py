"""Publish only runtime files. Never mirror/delete user content."""
from pathlib import Path
import shutil

src = Path(__file__).resolve().parents[1] / "app"
dest = src.parent.parent / "Reverse1999-App"
build = src / "build/bin/Release/x64"
dest.mkdir(exist_ok=True)
for folder in ("data", "resources", "web", "extensions"):
    for p in (src / folder).rglob("*"):
        if not p.is_file() or p.name in (".gitkeep", "Thumbs.db") or p.suffix in (".zip",".bak",".tmp",".pdb"):
            continue
        if p == src / "resources/interfaces/README.md":
            continue
        target = dest / p.relative_to(src)
        if target.exists() and (p.stat().st_size,p.stat().st_mtime_ns)==(target.stat().st_size,target.stat().st_mtime_ns):
            continue
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(p,target)
for name in ("re1999_win.exe","WebView2Loader.dll"):
    shutil.copy2(build / name,dest / name)
shutil.copy2(src / "third_party/lua/LICENSE.txt", dest / "Lua-LICENSE.txt")
(dest / "run.cmd").write_text('@echo off\nsetlocal\ncd /d "%~dp0"\nset "RE1999_APP_ROOT=%CD%"\nif "%~1"=="" goto gui\n"%~dp0re1999_win.exe" %*\nexit /b %errorlevel%\n:gui\nstart "" "%~dp0re1999_win.exe"\n',encoding="ascii")
(dest / "resources/interfaces/README.md").write_text(
    "角色放入 characters，敌人放入 enemies，关卡放入 stages。每包一个文件夹，入口 definition.json，安装后重启。\n\n"
    "[研发工作区接口说明](../../../Reverse1999-Research/docs/接口说明.md)\n",encoding="utf8")
shutil.copy2(src.parent / "docs/正式版使用说明.md",dest / "使用说明.md")
print(dest)
