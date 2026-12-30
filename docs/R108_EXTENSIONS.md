# r108 战斗扩展开发与回退

启动入口为 app/run.cmd。发布时同时携带 app/extensions 和 app/web。每个扩展一个目录，目录名等于清单 id。开关在下次启动读取。此次没有启用即时仪式，也没有改变正常行动顺序。

## 只复制数据的扩展

新建 app/extensions/hit_log/manifest.json，重启后战斗右上角出现命中记录按钮。

```json
{"id":"hit_log","name":"命中","type":"observer","enabled":true,"subscribe":["damage","healing"]}
```

小写英文、数字、下划线或连字符，最长 48 字符。subscribe 用 * 订阅全部。通用面板保存最近 120 条匹配的已提交事件，点击查看。事件以 matchId 和 revision 去重，切换战斗清空。设置 enabled 为 false 后重启停用。app/extensions/event_history 是实际示例。清单不执行第三方代码。自定义界面仍需注册受信 JS 和入口脚本。

## M1 至 M5 的文件与边界

1. app/src/engine/include/re1999/battle_events.hpp、local_match.hpp 和 app/src/engine/src/local_match.cpp 将统计和订阅状态与战斗副本一起提交。开局前 LocalMatch::Subscribe 注册无外部副作用的归约函数，仅修改自己的 JSON。拒绝、异常、预览及重复请求不能写入正式状态。UI 读取 state.observers。统计保留原 statistics 字段和原生校验。
2. battle_session.hpp 和 battle_session.cpp 在完整行动和死亡结算之后调用 Rules::FollowUps。返回同侧额外行动，按列表顺序插在游标前方，原队列保留。下一步重新判断在场、控制与合法目标。每回合新增最多 64 项，超限拒绝该步。提供方须校验技能归属与资源。此接口只供编译内规则使用。后续点击即时仪式仍需输入窗口、暂停推进、资源和手牌处理。现有技能内部同步追击维持原行为。
3. extensions.hpp 与 win_host/main.cpp 启动时发现 manifest.json，将清单和诊断发送给 WebView。内建功能和原生机制缺清单时沿用启用默认值，错误清单隔离并记录。禁用请明确设置 enabled=false。app/web/js/extensions.js 分派只读事件副本，app/web/index.html 加载内建模块。app.js 保留通用按钮连接和战斗调度。
4. app/extensions/statistics、calculations、debug 的 panel.js 与清单分别管理统计窗口及最终统计表、乘区历史和数据检视。Windows 窗口实现抽到 app/src/win_host/statistics_window.hpp，仍由宿主负责窗口生命周期。原统计页面继续使用 app/web/stats。移除数据页中已失效的战备预览说明。
5. mechanics/interface.hpp、registry.hpp 统一注册、查询和筛选钩子。blood、glow、eye、inspiration、eureka、field 六个头文件和同名扩展清单控制薪血、余晖、洞知、启示、灵光和术阵。stage10805.cpp 对直接入口同步检查。开关只允许或禁止模块运行，角色提供者仍决定局内激活。新算法仍要实现 Module、定义 Id 并加入 Pipeline 后编译。公共数值 Buff、角色专用技能分支保留现有实现。开关仅在正式 Windows 本地对局加载，独立引擎调用由调用者传入配置。

## 验证及回退

- app/src/tests/battle_session_tests.cpp 新增提交、撤销、插入次序、非法阵营、开关、错误清单及薪血禁用测试。运行 app/test.cmd Release。
- node scripts/test_extensions.cjs 覆盖清单观察者过滤、去重和跨局清空。项目根目录运行 .venv/Scripts/python.exe scripts/test_extension_panels.py 使用独立 WebView2 测试窗口，需本机完整内容。
- 上一提交 65b352a8d976093e62ee99084409c51681a5f681。回退本轮请在已保存其他工作的干净分支执行 git revert 本轮提交号，再执行 app/build.cmd Release。Git 只能恢复跟踪文件。不要覆盖本地素材或其他 agent 的未提交内容。
