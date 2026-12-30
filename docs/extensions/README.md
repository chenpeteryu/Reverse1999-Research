[P0 / P1 主线与扩展边界、角色规则文件](MAINLINE_SCOPE.md)

## r104 统一接口与正式战斗入口

角色、敌人、关卡统一使用 app/resources/interfaces 下的独立包。已移除战备预览。接入、迁移、变更文件及验证见[接口指南](../R104_INTERFACES.md)。旧版路径仅供历史参考。

# r89 附加功能实现索引

> **r103**　[数值 BUFF 表与技能调用](../R103_BUFFS.md)。包含覆盖、叠层、独立计时、持续时间调整及自定义配置。

> **r102**　[战斗机制扩展指南与示例](../R102_MECHANICS.md)。新机制在 mechanics 下编写头文件并注册，角色包通过被动编号启用。

> **r92**　app/web/index.html、app/web/js/app.js 统一编队入口。“进入战斗”调用 local_start，旧预览仅保留调试调用。app/tools/local_ui_regression.py 检查单一按钮，docs/ADDONS_R91.md 同步操作说明。独立 Release 窗口验证进入 select 且有手牌。

> **r91 · 2026-12-29**　[扩展目录、模板和验收记录](../ADDONS_R91.md)。启动扫描 app/data/addons。当前 145 名角色中 37 保留专用规则，128 名支持部分直伤，16 名仅展示。已验证 37 和槲寄生混编进入训练场第二回合。下方单人限制为 r90 历史记录。

> **2026-12-29 · r90**　[10805 交接、证据与文件清单](../R90_EVIDENCE.md)。下文 r89 的工厂缺失说明仅适用于历史版本。无夹具 local_start 已支持单人 37 对河盗。local_preview 新增 draft.canSubmit，剩余 AP 未用完且有手牌时提交返回 AP_REMAINING。其他编队未开放。
>
> Debug、Release 引擎测试通过，11 组原面板种子和 1 组高生命 8 回合夹具。Debug 桌面回归 75 项通过，含无夹具首轮结束及伤害分类。日志见 work/r90-final-Debug.log、work/r90-final-Release.log 和 work/r90-ui.log。构建请串行执行，曾因重复构建 Release 占用同一 obj 而失败。

本目录记录 r89 附加功能 H/U/S/C/Q 的实际落地与验证；任务书见 [HANDOFF_EXTENSIONS_R89.md](../HANDOFF_EXTENSIONS_R89.md)。

| 组 | 记录 | 主要交付 |
|---|---|---|
| H | [H.md](H.md) | `app/src/win_host/main.cpp` 本地生命周期、夹具传输、独立统计窗口与快照 |
| U | [U.md](U.md) | 主界面本地状态机、编队/预告/选牌/演出/结束与统计入口 |
| S | [S.md](S.md) | `app/web/stats/` 独立统计页（按 entityId、整表替换、分类展开） |
| C | [C.md](C.md) | `app/web/js/local-assets.js`、映射脚本与 `app/web/local-assets-map.json` |
| Q | [Q.md](Q.md) | `app/tools/local_ui_regression.py` 与旧回放对照结果 |

总体验收（2026-12-29）：

- 本地 UI：Debug/Release 均 **90 passed, 0 failed**（8 张截图，含正式 10805 与训练场）；统计只保留我方实体，敌方不建行，敌方对己方造成的伤害仍计入我方 `damageTaken`。
- 引擎 Debug/Release 测试通过；CLI `validate` exit 0；`effects` 保持 `298/181/117`（`153/13/15/117`）；`interface_art.py` OK。
- 统计仅保留我方实体（`team=ally`）：`LocalMatch` 只为我方注册统计行，`BattleStatistics::Apply` 不为敌方建行，宿主与统计页再做一次敌方过滤；敌方对己方造成的伤害仍计入我方 `damageTaken`。夹具只通过 `RE1999_LOCAL_FIXTURE` 显式开启。
