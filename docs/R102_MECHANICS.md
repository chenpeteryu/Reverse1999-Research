# r102 战斗机制扩展指南

## 边界和修改清单

本次迁移 r101 的本地结算规则，基线提交 9040497，沿用 4.2.0 / 190 的版本、证据和未验证项。来源见 docs/R90_EVIDENCE.md、docs/R101_PORTRAY.md 和工程日志 r100。原实现位于 app/src/engine/src/stage10805.cpp 的 RefreshSources、StartTeam、Attack、Resolve、End。未重新推定客户端公式。

- app/src/engine/include/re1999/combat_math.hpp 提供共用 Hit 与 Attributes 声明，stage10805.hpp 保留旧入口。stage10805.cpp 仍负责回合、手牌与目标流程、面板计算、通用结算、事件、追加行动执行和部分角色分支。
- app/src/engine/include/re1999/mechanics/interface.hpp 定义 Module、按注册顺序调用的 Pipeline、Context、Strike、Sources 以及共用查找与随机函数。registry.hpp 汇总模块、扫描在场被动、识别资源冲突并管理首次入场。
- 同目录的 eureka.hpp 管理个人灵光、上下限、消耗、部分技能触发和回合结算。inspiration_pool.hpp 只将成功消耗的我方灵光转换为已开启的启示。inspiration.hpp 管理启示、分牌、即兴咒语次数与倍率。
- blood.hpp 处理薪血来源及掉血权重。glow.hpp 处理余晖、燃烧和光晕施加、衰减与暴击。eye.hpp 处理洞知眼开启及已有入场点数。field.hpp 处理术阵替换、到期、暴击及伤害修正。
- app/src/tests/main.cpp 增加单模块注册、跨局隔离、被动开启、退场保留、受击与主动自损权重、首次入场和乘区叠加测试。docs/extensions/README.md、STATUS.md、docs/ENGINEERING_LOG.md 提供入口和验收记录。

## 新增一个队伍被动

在 mechanics 目录新增头文件。以下例子使用虚构的被动编号，演示每回合增加一点独立资源。替换编号和字段名后，在 registry.hpp 引入文件并将类型加入 Modules 的 Pipeline 参数列表。重新编译应用。角色数据包的 passives 提供编号，禁止根据技能文案猜测触发条件。

```cpp
#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Example : Module
{
    static void Providers(Sources& s,const Passives& p)
    {
        if (p.contains(99999999)) s.flags.insert("example");
    }
    static void Refresh(Context ctx,const Sources& s)
    {
        if (s.flags.contains("example")) ctx.world.mechanics["exampleEnabled"]=true;
    }
    static void Round(Context ctx)
    {
        auto& d=ctx.world.mechanics;
        if (d.value("exampleEnabled",false)) d["examplePoints"]=d.value("examplePoints",0)+1;
    }
};
}
```

只实现需要的静态方法，签名与 interface.hpp 保持一致。模块按固定顺序收到调用，自己检查来源、阵营或技能。每局状态放在 World，个人灵光仍使用 powerInfos。不要在静态变量保存局内数据。Sources.flags 是当次扫描结果，永久开启要像例子一样写入局内状态。互斥资源才使用 modes，现有冲突仍记录 EXCLUSIVE_TEAM_RESOURCES 等待确认。

## 触发顺序

| 时机 | 接口与约束 |
|---|---|
| 识别来源 | Providers 汇总在场我方被动，Refresh 可多次调用，不能重复发奖励 |
| 回合开始 | 每位在场我方首次 Enter，随后 RoundUnit，全部完成后 Round |
| 发牌后 | Deal 可查询卡牌是否为仪式，随机选择使用本局 Pick |
| 开始处理行动 | Cast 位于仪式费用检查前，不能据此判定成功释放 |
| 暴击和直伤 | Crit 返回加算值，治疗也使用。Modify 修改 Hit 的倍率和乘区，OnHit 在扣盾扣血前按目标触发 |
| 生命损失 | Loss 接收现有我方命中损血和主动烧血路径，传入实际损失，attacked 区分受击。持续伤害另有结算路径 |
| 行动完成 | Finish 接收角色被动和塑造等级，在 37 追击检查前调用 |
| 我方行动后 | AfterAllies 可请求共用队伍面板攻击，当前使用即兴咒语的执行与事件格式 |
| 回合结束 | End 在燃烧、光晕持续伤害前调用 |

现有时机足够时只加头文件、注册、角色数据与测试。若需要新的结算阶段或上下文字段，扩展 interface.hpp 与核心调用点。UI 需要单独消费状态。C++ 头文件需编译，数据包仍按原流程加载。个人被动、具体技能的额外行动与部分消耗仍在角色分支中，后续按需要继续迁移。薪血上限、洞知完整行为和未确认的角色机制保持原有覆盖范围。

## 验收

项目根目录执行 `app\test.cmd Release` 和 `app\test.cmd Debug`。新机制至少测无来源、正常触发、退场后状态、重复扫描、下一局清空及与已有机制混编。界面回归用于本地模拟器验证，不能替代客户端实战对照。

本轮本机 Release、Debug 测试通过。WebView2 使用 work/r101ui.py 的混编场景首次 97/98，按位置出牌无法保证 6 出攻击牌。work/r102ui.py 明确选用「律与戒」后 98/98，6 造成 2036 精神创伤。上述诊断脚本仅存本地，未上传截图或客户端数据。
