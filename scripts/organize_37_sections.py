"""Organize saved material into the four requested gameplay sections."""
import json,pathlib,re,shutil,zipfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
BASE=ROOT/'outputs/37'
DEST=BASE/'四部分'
def read(name):return json.loads((BASE/'config_37'/('json_'+name+'.json')).read_text(encoding='utf8'))
def save(p,v):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(v,ensure_ascii=False,indent=2),encoding='utf8')
sections={
 '01_洞悉':['skill_passive_level'],
 '02_技能':['character'],
 '03_狂想':['character_destiny','character_destiny_facets','destiny_facets_ex_level','fight_qte_skillgroup'],
 '04_塑造':['skill_ex_level'],
}
skill=read('skill');effect=read('skill_effect')
for label,names in sections.items():
    folder=DEST/label;folder.mkdir(parents=True,exist_ok=True)
    roots={k:read(k) for k in names}
    if label=='02_技能':
        roots={'character_skill_fields':[{k:r['values'][k] for k in ['id','name','skill','exSkill']} for r in roots['character']['records']]}
    # Only exact numerical tokens, with the group ordinal (1/2) excluded by matching actual IDs.
    text=json.dumps(roots,ensure_ascii=False)
    ids={int(n) for n in re.findall(r'\d+',text)}
    sr=[r for r in skill['records'] if r['values']['id'] in ids]
    effect_ids={r['values']['skillEffect'] for r in sr}
    er=[r for r in effect['records'] if r['values']['id'] in effect_ids]
    save(folder/'入口.json',dict(section=label,root_configuration=roots,referenced_skill_records=sr,referenced_effect_records=er,
         note='原始字段及显式数值 ID 对应；不是完整执行链。共享 Buff、效果与通用执行上下文见上级目录。'))
    for k in names:
        if label!='02_技能':shutil.copy2(BASE/'config_37'/('json_'+k+'.json'),folder/('json_'+k+'.json'))

with zipfile.ZipFile(BASE/'client-battle-and-schema-source.zip') as z:
    wanted=['modules/logic/character/config/SkillConfig.lua','modules/logic/character/config/CharacterDestinyConfig.lua',
      'modules/logic/fight/config/FightConfig.lua','modules/logic/fight/view/FightQteEntityItem37.lua']
    for n in wanted:
        p=DEST/'共用客户端代码'/pathlib.PurePosixPath(n).name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(z.read(n))
    for label,names in sections.items():
        for k in names:
            n='modules/configs/excel2json/lua_'+k+'.lua'
            (DEST/label/pathlib.PurePosixPath(n).name).write_bytes(z.read(n))

doc='''# 37：洞悉、技能、狂想、塑造

这四部分应分别查看，先前目录按底层表名归档，不便阅读，现已整理。

| 部分 | 入口 | 原始配置 |
|---|---|---|
| 洞悉 | 01_洞悉/入口.json | skill_passive_level；关联 skill、skill_effect |
| 技能 | 02_技能/入口.json | character.skill、character.exSkill；关联 skill、skill_effect |
| 狂想 | 03_狂想/入口.json | character_destiny、character_destiny_facets、destiny_facets_ex_level、fight_qte_skillgroup |
| 塑造 | 04_塑造/入口.json | skill_ex_level；其中包括技能及被动替换字段 |

各入口保留根配置、直接匹配的技能与效果原始数值；包含基础及替换 ID 时都原样保留，不推导它们的结算效果。

## “机制代码”与“字段代码”的区别

- 各部分的 lua_*.lua 只定义配置列名与加载入口，不是完整技能执行代码。
- 原始数值和条件/行为编码主要在上级 config_37/json_skill_effect.json；Buff 与类型在 json_skill_buff.json、json_skill_bufftype.json。它们是数据驱动配置，不是可独立运行的 37.lua。
- 共用客户端代码/SkillConfig.lua 包含被动/塑造配置读取及技能替换等处理入口；CharacterDestinyConfig.lua 包含狂想配置读取入口；FightConfig.lua 包含技能效果与 Buff 配置读取入口。
- FightQteEntityItem37.lua 是 37 对应的客户端 QTE 界面代码，不能称为 37 全部战斗机制实现。
- 更广的客户端共用代码在上级 client-battle-and-schema-source.zip；原始字节码变体与完整配置也已保留。

本次没有找到或证实一个独立、完整、包含所有实际战斗结算的“37 技能源码”。先前“代码资料已保存”仅表示提取到的客户端配置与相关代码已保存，不表示完整执行链已经还原。尚未定位到的执行端、动态引用和服务器逻辑仍需以后研究。

本次只整理四部分入口，没有进行机制解释或实战验证。
'''
(DEST/'README.md').write_text(doc,encoding='utf8')
print('Saved four section entrypoints and shared client code')
