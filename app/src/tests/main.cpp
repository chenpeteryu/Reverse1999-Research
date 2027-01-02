#include "re1999/battle_session.hpp"
#include "re1999/battle_statistics.hpp"
#include "re1999/stage10805.hpp"
#include "re1999/mechanics/registry.hpp"
#include "re1999/mechanics/recipes.hpp"
#include "re1999/mechanics/buffs.hpp"
#include "re1999/local_match.hpp"
#include "re1999/round_request.hpp"
#include "re1999/engine.hpp"
#include "re1999/battle_rules.hpp"
#include "re1999/battle_replay.hpp"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>

void TestBattleSession(void (*check)(bool, const std::string&), bool exportTrace);

namespace
{
int failures = 0;

void Check(bool condition, const std::string& message)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "[FAIL] " << message << "\n";
    }
}

template <typename T>
void CheckEqual(const T& actual, const T& expected, const std::string& message)
{
    if (!(actual == expected))
    {
        ++failures;
        std::cerr << "[FAIL] " << message << "\n";
    }
}

void TestEngineLoadAndCatalog(const std::filesystem::path& appRoot)
{
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    const bool loaded = engine.Load(appRoot, diagnostics);
    if (!loaded)
    {
        ++failures;
        std::cerr << "[FAIL] Engine::Load returned false: " << diagnostics.ToJson().dump() << "\n";
        return;
    }
    Check(diagnostics.Empty(), "successful load has no diagnostics");
    for (const auto& [key,character]:engine.Content().characters)
    {
        if (character.team!="ally" || !character.definition.contains("statProfileSelection")) continue;
        const auto source=appRoot/"resources/interfaces/characters"/("character_"+std::to_string(character.numericId))/"definition.json";
        if (!std::filesystem::is_regular_file(source)) continue;
        std::ifstream input(source);
        const auto raw=re1999::Json::parse(input);
        if (!raw.contains("levelTable")) continue;
        int cap=0;
        for (const auto& row:raw.at("levelTable")) cap=std::max(cap,row.at("level").get<int>());
        if (cap==180 || cap==120)
            Check(character.definition.at("identity").at("rank")== (cap==180?4:3),"maximum insight: "+key);
        Check(character.stats.at("level")==cap,"maximum available stats: "+key);
    }
    Check(engine.Content().characters.size()>=2, "two character definitions loaded");
    Check(engine.Content().stages.size()>=1, "one stage definition loaded");
    Check(engine.Resources().Find("character.37.skin.306601.fight") != nullptr,
          "character 37 spine asset is resolved");
    Check(engine.Resources().Find("enemy.180201.skin.640123.fight") != nullptr,
          "enemy 180201 spine asset is resolved");
    Check(engine.Resources().Find("stage.10805.background.preview") != nullptr,
          "stage background asset is resolved");
    const auto* c37Asset = engine.Resources().Find("character.37.skin.306601.fight");
    Check(c37Asset != nullptr && c37Asset->origin == "interface" &&
              c37Asset->sourceInterface == "character.37" &&
              c37Asset->packRelativeDirectory == "interfaces/characters/character_3066",
          "character 37 art is loaded from its own interface resources");
    const auto* enemyPortrait = engine.Resources().Find("enemy.180201.portrait");
    Check(enemyPortrait != nullptr && enemyPortrait->origin == "interface" &&
              enemyPortrait->sourceInterface == "enemy.180201",
          "enemy portrait is loaded from enemy interface resources");
    const auto* stageBackground = engine.Resources().Find("stage.10805.background.preview");
    Check(stageBackground != nullptr && stageBackground->origin == "interface" &&
              stageBackground->sourceInterface == "stage.10805",
          "stage background is loaded from stage interface resources");

    const re1999::Json catalog = engine.BuildCatalogMessage();
    CheckEqual(catalog.value("protocol", 0), 1, "catalog protocol is 1");
    CheckEqual(catalog.value("type", std::string()), std::string("catalog"), "catalog type");
    CheckEqual(catalog.value("battleResolutionStatus", std::string()),
               std::string("local"), "battle resolution status is explicit");
    CheckEqual(catalog.at("characters").size(), engine.Content().characters.size(), "catalog has two characters");
    CheckEqual(catalog.at("stages").size(), engine.Content().stages.size(), "catalog has one stage");
    Check(catalog.at("assets").contains("character.37.skin.306601.fight"),
          "asset map exposes character 37 spine asset");
    const auto& assetJson = catalog.at("assets").at("character.37.skin.306601.fight");
    Check(assetJson.value("origin", std::string()) == "interface" &&
              assetJson.value("sourceInterface", std::string()) == "character.37" &&
              assetJson.value("skeleton", std::string())
                      .rfind("interfaces/characters/character_3066/files/", 0) == 0,
          "catalog asset paths come from the character interface resource root");
    const auto findEntry = [&](const char* key, const char* id) -> re1999::Json {
        for (auto& item:catalog.at(key)) if (item.at("id")==id) return item;
        return nullptr;
    };
    const auto stage = findEntry("stages","stage.10805");
    CheckEqual(stage.at("id").get<std::string>(), std::string("stage.10805"), "stage id in catalog");
    CheckEqual(stage.at("maxRound").get<std::int64_t>(), std::int64_t{20}, "stage maxRound");
    CheckEqual(stage.at("playerMax").get<std::int64_t>(), std::int64_t{3}, "stage playerMax");
    CheckEqual(stage.at("monsterMax").get<std::int64_t>(), std::int64_t{3}, "stage monsterMax");
    CheckEqual(stage.at("roleNum").get<std::int64_t>(), std::int64_t{4}, "stage roleNum total roster");
    CheckEqual(stage.at("maxPartySize").get<std::int64_t>(), std::int64_t{4},
               "stage maxPartySize follows roleNum");
    CheckEqual(stage.at("enemySlots").size(), std::size_t{5}, "five enemy configuration slots");
    CheckEqual(stage.at("coverAssetId").get<std::string>(), std::string("stage.10805.cover"),
               "stage cover asset id");

    const auto character = findEntry("characters","character.37");
    Check(character.at("id").get<std::string>() == "character.37" ||
              character.at("id").get<std::string>() == "enemy.180201",
          "catalog exposes character ids");
}

void TestReplaySetup(const std::filesystem::path& appRoot)
{
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        ++failures;
        return;
    }

    const re1999::Json preview = engine.BuildReplaySetupMessage("stage.10805", {"character.37"});
    CheckEqual(preview.value("type", std::string()), std::string("replay_setup"), "preview message type");
    CheckEqual(preview.value("phase", std::string()), std::string("replay-ready"),
               "preview phase is awaiting logic");
    CheckEqual(preview.at("party").size(), std::size_t{1}, "one ally in preview");
    CheckEqual(preview.at("enemies").size(), std::size_t{5}, "all five enemy slots in preview");
    CheckEqual(preview.at("party").at(0).at("maxHp").get<std::int64_t>(), std::int64_t{5045},
               "character 37 maximum level displayed HP");
    CheckEqual(preview.at("enemies").at(0).at("maxHp").get<std::int64_t>(), std::int64_t{11654},
               "enemy normal-template displayed HP");
    int frontLine = 0;
    for (const auto& enemy : preview.at("enemies"))
    {
        if (enemy.value("frontlinePreview", false))
        {
            ++frontLine;
        }
    }
    CheckEqual(frontLine, 3, "three enemies marked as frontline preview hint");

    const re1999::Json unknown = engine.BuildReplaySetupMessage("stage.99999", {"character.37"});
    CheckEqual(unknown.value("type", std::string()), std::string("host_error"), "unknown stage is rejected");
    CheckEqual(unknown.value("code", std::string()), std::string("STAGE_NOT_FOUND"), "unknown stage code");

    const re1999::Json empty = engine.BuildReplaySetupMessage("stage.10805", {});
    CheckEqual(empty.value("code", std::string()), std::string("EMPTY_PARTY"), "empty party is rejected");

    const re1999::Json duplicate =
        engine.BuildReplaySetupMessage("stage.10805", {"character.37", "character.37"});
    CheckEqual(duplicate.value("code", std::string()), std::string("DUPLICATE_PARTY_MEMBER"),
               "duplicate party member is rejected");

    const re1999::Json wrongTeam = engine.BuildReplaySetupMessage("stage.10805", {"enemy.180201"});
    CheckEqual(wrongTeam.value("code", std::string()), std::string("INVALID_PARTY_MEMBER"),
               "enemy cannot be selected as ally");

    const re1999::Json fourDuplicates = engine.BuildReplaySetupMessage(
        "stage.10805",
        {"character.37", "character.37", "character.37", "character.37"});
    CheckEqual(fourDuplicates.value("code", std::string()),
               std::string("DUPLICATE_PARTY_MEMBER"),
               "four-member formation is allowed by roleNum before duplicate validation");
    const re1999::Json five = engine.BuildReplaySetupMessage(
        "stage.10805",
        {"character.37", "character.37", "character.37", "character.37", "character.37"});
    CheckEqual(five.value("code", std::string()), std::string("PARTY_TOO_LARGE"),
               "five-member formation exceeds stage roleNum 4");
}

void TestLocalWorld(const std::filesystem::path& appRoot)
{
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        ++failures;
        return;
    }

    for (const auto& [id,field]:std::map<int,int>{{3084,10002},{3088,10004},{3098,22100003},{3102,10006}}) {
        const auto key="character."+std::to_string(id);
        if (!engine.Content().characters.contains(key)) continue;
        const auto& skills=engine.Content().characters.at(key).skills;
        Check(std::any_of(skills.begin(),skills.end(),[field](const auto& skill){
            return skill.raw.value("circle",0)==field;
        }),"direct field placement from all behavior slots");
    }
    for (int size : {4,5})
    {
        const auto stageId = "stage.test"+std::to_string(size);
        if (!engine.Content().stages.contains(stageId)) continue;
        using namespace re1999::battle::local;
        std::vector<std::string> party{"character.37","character.3079","character.3083","character.3053"};
        if (size==5) party.push_back("character.3086");
        auto built=BuildWorldFromContent(engine.Content(),stageId,party);
        auto rules=CreateStage10805(built,engine.Content());
        Check(built.ok && rules && built.world.allyCapacity==size,"training stage loads");
        if (!rules) return;
        auto& world=built.world;
        Events log;
        rules->Begin(world,log);
        Check(world.battle.actPoint==size,"one AP per training ally");
        Check(world.battle.entities.front().exPoint==0 && world.battle.entities.back().exPoint==0,
              "no automatic entry moxie");
        for (const std::string feature:{"Disarm","Forbid","Seal"})
        {
            auto controlled=world;
            controlled.mechanics["timed"].push_back({{"target","ally-1"},{"left",1},{"featureTypes",{feature}}});
            Check(rules->Controlled(controlled,{"ally-1",30660111})==(feature=="Disarm") &&
                  rules->Controlled(controlled,{"ally-1",30660131,"",true})==(feature=="Seal"),
                  "attack and ultimate use different lock categories");
            controlled.mechanics["timed"].back()["target"]="ally-4";
            Check(rules->Controlled(controlled,{"ally-4",30530121})==(feature=="Forbid"),
                  "healing spell respects silence only");
        }
        auto next=world;
        next.battle.round=2;
        next.battle.hand.clear();
        rules->Begin(next,log);
        Check(!next.battle.hand.empty() && next.battle.actPoint==size,"training round two refill");
        Check(next.battle.entities.front().exPoint==0,"entry moxie never repeats on round start");
        for (const auto* sample:{&world,&next})
        {
            auto bonus=[&](const std::string& id,const char* stat) {
                Attributes attrs;
                const auto& data=sample->mechanics;
                if (data.contains("attributes") && data.at("attributes").contains(id))
                    attrs.Add(data.at("attributes").at(id));
                mechanics::Buffs::Collect(data,id,attrs);
                return attrs.Get(stat);
            };
            Check(bonus("ally-1","crit")==.20 && bonus("ally-1","critDamage")==.15 &&
                  bonus("ally-2","damage")==.08,"entry modifiers applied once across rounds");
        }
        auto choices=rules->EnemyChoices(world,{});
        Check(choices.size()==3 && world.battle.entities.size()==party.size()+3,"three enemy actions");
        std::set<std::string> targets;
        for (auto& unit:world.battle.entities)
            if (unit.team=="enemy") Check(unit.currentHp==10000000000LL && unit.maxHp==unit.currentHp,"64-bit enemy HP");
        for (int i=0;i<64 && !choices.empty();++i)
        {
            auto sample=world;
            sample.random.seed(i);
            Events events;
            const auto& attack=choices.at(i%choices.size());
            rules->Resolve(sample,attack,0,events);
            int count=0;
            for (const auto& event:events) if (event.at("type")=="damage")
            {
                ++count;
                targets.insert(event.at("recipient").get<std::string>());
                Check(!event.at("critical").get<bool>() && event.at("rawAmount").get<double>()<=100.0,
                      "test enemy normal hit");
            }
            Check(count==1 && !attack.ultimate && attack.skill==90300000,"one basic attack");
        }
        Check(targets.size()==party.size(),"random targets include all deployed slots");
        if (size==4) {
            auto catalog=engine.Content();
            catalog.stages.at(stageId).definition["requiredModules"]=nlohmann::json::array({"field"});
            for (const bool bounce:{false,true}) {
                for (auto& skill:catalog.characters.at("character.37").skills)
                    if (skill.id==30660111) skill.raw["targeting"]={{"mode",bounce?"bounce":"group"},{"count",bounce?6:3}};
                auto trial=BuildWorldFromContent(catalog,stageId,party);
                auto groupRules=CreateStage10805(trial,catalog);
                Events results;
                groupRules->Begin(trial.world,results);
                Check(trial.world.mechanics.at("teamModules").contains("field"),"stage requests field");
                Action action{"ally-1",30660111,bounce?"":"enemy-2",false};
                Check(groupRules->RandomTarget(action)==bounce,"only bounce clears selected target");
                groupRules->Resolve(trial.world,action,0,results);
                std::vector<std::string> hits;
                for (const auto& ev:results) if (ev.value("kind","")=="primary" && ev.value("type","")=="damage")
                    hits.push_back(ev.at("recipient").get<std::string>());
                Check(bounce?hits.size()==6:(hits.size()==3 && hits.front()=="enemy-2" &&
                    std::set<std::string>(hits.begin(),hits.end()).size()==3),"bounce with replacement / group without replacement");
            }
        }
    }
    const auto real = re1999::battle::local::BuildWorldFromContent(
        engine.Content(), "stage.10805", {"character.37"});
    Check(real.ok, "local world: 10805 builds from formal content");
    if (real.ok)
    {
        const auto& world = real.world;
        {
            using namespace re1999::battle::local;
            {
                struct Probe : mechanics::Module
                {
                    static void Round(mechanics::Context ctx) { ctx.world.mechanics["probe"]=true; }
                };
                auto sample=world;
                Events log;
                mechanics::Pipeline<Probe>::Round({sample,log});
                Check(sample.mechanics.value("probe",false) && !world.mechanics.contains("probe"),
                      "modules: custom hook isolated by world");
                mechanics::Roster roster{{"character.37",{}}};
                mechanics::RefreshSources(sample,log,roster);
                mechanics::Modules::Loss(sample,3000,false);
                Check(!sample.mechanics.contains("bloodEarned"),"modules: locked without source");
                roster.at("character.37").insert(31250141);
                mechanics::RefreshSources(sample,log,roster);
                Check(!mechanics::Enabled(sample.mechanics,"blood"),"passive number alone cannot enable blood");
                mechanics::Recipes providers;
                providers.Bind("character.37",re1999::Json::array({
                    {{"on","entry"},{"op","provider"},{"passive",91},{"mode","blood"}}}),{91});
                providers.RequestModules(sample,sample.battle.entities.front());
                auto conflict=sample;
                conflict.mechanics["teamProviders"]["ally-1"]["eye"]=re1999::Json::object();
                conflict.mechanics["moduleRequests"].push_back({{"actor","ally-1"},{"mode","eye"}});
                mechanics::RefreshSources(conflict,log,roster);
                Check(conflict.mechanics.at("resourceConflict")==true &&
                      conflict.mechanics.at("teamModules").contains("blood") &&
                      !conflict.mechanics.at("teamModules").contains("eye"),"first request wins");
                mechanics::RefreshSources(sample,log,roster);
                mechanics::Modules::Loss(sample,1000,true);
                sample.battle.entities.front().dead=true;
                mechanics::RefreshSources(sample,log,roster);
                mechanics::Modules::Loss(sample,2700,false);
                Check(sample.mechanics.value("bloodEarned",0)==1 && sample.mechanics.value("bloodRemainder",-1.0)==0,
                      "modules: weighted loss and persistent unlock");
                auto& unit=sample.battle.entities.front();
                sample.mechanics["circle"]={{"id",10002},{"team","ally"}};
                sample.mechanics["teamProviders"]["ally-1"]["field"]=re1999::Json::object();
                sample.mechanics["teamProviders"]["ally-1"]["inspiration"]=re1999::Json::object();
                mechanics::RefreshSources(sample,log,roster);
                for (const auto* mode:{"inspiration","field"})
                    sample.mechanics["moduleRequests"].push_back({{"actor","ally-1"},{"mode",mode}});
                mechanics::RefreshSources(sample,log,roster);
                sample.mechanics["used"]=4;
                sample.mechanics["improvBonus"]=.2;
                const Action note{"ally-1",2240002,"",false};
                Hit strike;
                mechanics::Modules::Modify({sample.mechanics,unit,unit,note,0,true,true},strike);
                Check(strike.rate==2.6 && strike.bonus==.2,"modules: only declared shared bonus");
                mechanics::Field::Place({sample,log},note,unit,98765);
                Check(sample.mechanics.at("circle").at("id")==98765,"field replacement by arbitrary id");
                mechanics::Field::Round({sample,log});
                Check(sample.mechanics.at("circle").at("left")==2,"field duration");
                auto eye=world;
                roster.at("character.37")={31550140};
                eye.mechanics["teamProviders"]["ally-1"]["eye"]={{"entryAmount",4}};
                eye.mechanics["moduleRequests"].push_back({{"actor","ally-1"},{"mode","eye"}});
                mechanics::EnterTeam(eye,log,roster);
                mechanics::StartTeam(eye,log,roster);
                mechanics::EnterTeam(eye,log,roster);
                mechanics::StartTeam(eye,log,roster);
                Check(eye.mechanics.value("eye",0)==4,"modules: entry once per match");
            }
            if (engine.Content().characters.contains("character.3053"))
            {
                auto built=BuildWorldFromContent(engine.Content(),"stage.10805",{"character.37","character.3053"});
                auto rules=CreateStage10805(built,engine.Content());
                Check(built.ok && rules,"status: purification party");
                if (!rules) return;
                auto& w=built.world;
                Events log;
                rules->Begin(w,log);
                mechanics::Unit(w,"ally-2").exPoint=5;
                const Action cast{"ally-2",30530131,"enemy-1",true};
                const Action normal{"ally-1",30660111,"enemy-1",false};
                {
                    auto scene=w;
                    auto& source=mechanics::Unit(scene,normal.actor);
                    Events trace;
                    {
                        auto test=w;
                        Events output;
                        mechanics::Recipes toxins;
                        toxins.stat=[](const auto&,const auto& who,const char*) { return who.entityId=="ally-1"?1000.0:400.0; };
                        toxins.Bind(source.characterId,re1999::Json::parse(R"([
                            {"on":"cast","op":"poison","target":"target","turns":2,"rate":0.4},
                            {"on":"beforeAction","op":"settleDot","resource":"poison","rate":1.25,"target":"target","minPoison":2}
                        ])"),{});
                        auto& a1=mechanics::Unit(test,"ally-1");
                        auto& a2=mechanics::Unit(test,"ally-2");
                        toxins.Bind(a2.characterId,re1999::Json::parse(R"([
                            {"on":"cast","op":"poison","target":"target","turns":1,"rate":0.5}
                        ])"),{});
                        toxins.Run("cast",{test,output},a1,normal);
                        toxins.Run("cast",{test,output},a2,{"ally-2",30530131,"enemy-1"});
                        toxins.Run("beforeAction",{test,output},a1,normal);
                        rules->BeforeAction(test,normal,output);
                        const auto checkDots=[&](bool automatic,int expected){
                            int n=0;
                            for (const auto& hit:output) if (hit.contains("dot")) {
                                ++n;
                                const bool first=hit.at("source")=="ally-1";
                                Check(hit.at("dot").at("automatic")==automatic && hit.at("category")=="genesis" &&
                                    hit.at("periodic")==true && hit.at("critical")==false &&
                                    hit.at("skill")== (first?30660111:30530131) &&
                                    hit.at("calculation").at("attack")== (first?1000:400) &&
                                    hit.at("calculation").at("rate")== (first?0.4:0.5)*(automatic?1.0:1.25),
                                    "poison source, snapshot and independent multiplier");
                            }
                            Check(n==expected,"poison tick count");
                            output.clear();
                        };
                        checkDots(false,2);
                        auto dots=mechanics::Poison::Collect(test,"enemy-1");
                        Check(dots.size()==2 && dots.front().at("left")==2 && dots.back().at("left")==1,"manual poison does not shorten duration");
                        a2.dead=true;
                        rules->End(test,output);
                        checkDots(true,2);
                        dots=mechanics::Poison::Collect(test,"enemy-1");
                        Check(dots.size()==1 && dots.front().at("left")==1,"one poison expires independently");
                        ++test.battle.round;
                        rules->Begin(test,output);
                        checkDots(true,0);
                        rules->End(test,output);
                        checkDots(true,1);
                        Check(mechanics::Poison::Collect(test,"enemy-1").empty(),"poison expires after last tick");
                    }
                    {
                        auto viewWorld=w;
                        Events resultLog;
                        mechanics::Recipes selection;
                        const auto registry=re1999::Json::parse(R"({"9007":{"id":9007,"group":9007,"negative":true,"turns":3,"tags":["poison","dot","custom"],"modifiers":{},"stacking":"independent"}})");
                        selection.Definitions(registry);
                        selection.Bind(source.characterId,re1999::Json::parse(R"([
                          {"on":"cast","op":"addBuff","target":"target","buffId":9007,"applications":2},
                          {"on":"cast","op":"poison","target":"target","turns":2,"rate":0.4},
                          {"on":"cast","op":"burn","target":"target","layers":4},
                          {"on":"cast","op":"halo","target":"target","layers":2},
                          {"on":"cast","op":"sturdy","amount":3},
                          {"on":"cast","op":"ammo","ammoType":"test","amount":4},
                          {"on":"cast","op":"adjustDuration","target":"target","tags":["custom"],"delta":1},
                          {"on":"roundEnd","op":"removeBuffs","target":"target","tags":["dot"],"excludeTags":["custom"]},
                          {"on":"roundEnd","op":"consumeBuffs","anyTags":["sturdy","ammo"]}
                        ])"),{});
                        auto& caster=mechanics::Unit(viewWorld,normal.actor);
                        selection.Run("cast",{viewWorld,resultLog},caster,normal,100);
                        const auto query=[&](const std::string& who,const char* filter) {
                            return mechanics::Status::View(viewWorld,who,re1999::Json::parse(filter),normal.actor);
                        };
                        auto dots=query(normal.target,R"({"tags":["negative","dot"],"mine":true})");
                        Check(dots.size()==5 && mechanics::Status::Count(dots,true)==9,"native and package DOTs share query and layer count");
                        Check(query(normal.target,R"({"tags":["custom","poison"],"minTurns":4})").size()==2,"selective duration by tags");
                        Check(mechanics::Status::Count(query(normal.actor,R"({"anyTags":["sturdy","ammo"]})"),true)==7,"native stocks in buff view");
                        selection.Bind(source.characterId,re1999::Json::parse(R"([
                          {"on":"entry","op":"poison","turns":2,"rate":0.2,"target":"enemies","sourceSkill":99888,
                           "rankByBuffs":{"tags":["poison"],"take":2}}
                        ])"),{});
                        selection.Run("entry",{viewWorld,resultLog},caster,normal,100);
                        auto ranked=mechanics::Poison::Collect(viewWorld,"");
                        int selectedCount=0;
                        for (const auto& mark:ranked) if (mark.at("sourceSkill")==99888) ++selectedCount;
                        Check(selectedCount==2 && mechanics::Poison::Collect(viewWorld,normal.target).size()==2,
                            "snapshot picks highest poison count then fills tied slot and retains source skill");
                        selection.Run("roundEnd",{viewWorld,resultLog},caster,normal);
                        Check(query(normal.target,R"({"tags":["dot"]})").size()==2 &&
                              query(normal.actor,R"({"anyTags":["ammo","sturdy"]})").empty(),"removal updates authoritative native stocks");
                    }
                    for (int shield:{0,40,150}) {
                        auto sample=w;
                        auto& caster=mechanics::Unit(sample,normal.actor);
                        caster.maxHp=1000;
                        const auto enemy=normal.target;
                        sample.mechanics["hp"][enemy]=2000.0;
                        mechanics::Unit(sample,enemy).currentHp=2000;
                        if (shield) sample.mechanics["timed"].push_back({{"id",9111},{"target",enemy},{"shield",true},{"value",shield},{"left",2}});
                        mechanics::Recipes costs;
                        costs.Bind(caster.characterId,re1999::Json::parse(R"([
                            {"on":"beforeAction","op":"hpLoss","target":"all","basis":"targetHp","rate":0.2,"sourceMaxRatio":0.2,"selfFloorRatio":0.15},
                            {"on":"beforeAction","op":"stableGenesis","target":"target","flat":100,"rate":0}
                        ])"),{});
                        Events events;
                        costs.Run("beforeAction",{sample,events},caster,normal);
                        rules->BeforeAction(sample,normal,events);
                        int drains=0,hits=0;
                        for (const auto& ev:events) {
                            if (ev.value("type","")=="hpLoss" && ev.at("target")==enemy) {
                                ++drains;
                                Check(ev.at("amount")==200,"enemy hpLoss respects caster cap and bypasses shield");
                            }
                            if (ev.value("type","")=="damage" && ev.at("recipient")==enemy) {
                                ++hits;
                                Check(ev.at("category")=="stableGenesis" && ev.at("rawAmount")==100 &&
                                      ev.at("rawAbsorbed")==std::min(shield,100) && ev.at("rawLoss")==std::max(100-shield,0),
                                      "stable genesis uses ordinary shield absorption");
                            }
                        }
                        Check(drains==1 && hits==1 && sample.mechanics.at("hp").at(enemy)==1800-std::max(100-shield,0),
                              "opposing hpLoss stays separate from damage");
                    }
                    mechanics::Recipes testRules;
                    testRules.Bind(source.characterId,re1999::Json::parse(R"([
                        {"on":"cast","op":"ammo","mode":"draw","draw":2,"pool":[{"ammoType":"a","amount":4,"ammoStart":[{"op":"segment","segmentId":"shot","kind":"stableGenesis","rate":0,"flat":73}]},{"ammoType":"b","protectLast":true,"amount":1}]},
                        {"on":"cast","op":"sturdy","amount":2,"target":"team"},
                        {"on":"cast","op":"field","resource":"f1","meter":"pool","target":"team","tiers":[
                            {"resource":"f1","threshold":0,"modifiers":{}},{"resource":"f2","threshold":10,"modifiers":{}},{"resource":"f3","threshold":20,"modifiers":{}}]},
                        {"on":"cast","op":"segment","kind":"stableGenesis","segmentId":"fixed","basis":"maxHp","rate":0,"flat":200},
                        {"on":"cast","op":"stableGenesis","target":"target","basis":"maxHp","rate":0,"flat":101},
                        {"on":"cast","op":"hpLoss","target":"team","basis":"selfHp","rate":0.2,"selfFloorRatio":0.15}
                    ])"),{});
                    for (auto who:{"ally-1","ally-2"}) {
                        scene.mechanics["hp"][who]=100.0;
                        mechanics::Unit(scene,who).currentHp=100;
                    }
                    auto& peer=mechanics::Unit(scene,"ally-2");
                    peer.exPoint=2;
                    const auto savedGauge=source.exPoint;
                    testRules.Bind(source.characterId,re1999::Json::parse(R"([
                        {"on":"cast","op":"resource","target":"otherAllies","resource":"gauge","amount":1}
                    ])"),{});
                    testRules.Run("cast",{scene,trace},source,normal,200);
                    Check(peer.exPoint==3 && source.exPoint==savedGauge,"grant moxie only to other allies");
                    {
                        auto ammoWorld=scene;
                        Events audit;
                        mechanics::Context context{ammoWorld,audit};
                        mechanics::Armament::Apply(context,"ally-1","ally-1",{{"ammoType","a"},{"amount",4}});
                        mechanics::Armament::Apply(context,"ally-1","ally-2",{{"mode","transfer"},{"ammoType","a"},{"amount",3}});
                        mechanics::Armament::Apply(context,"ally-2","ally-2",{{"mode","convert"},{"fromType","a"},{"ammoType","x"},{"amount",1}});
                        auto bank=mechanics::Armament::Stock(ammoWorld,"ally-2");
                        Check(bank.size()==2 && bank.at("a").at("amount")==2 && bank.at("x").at("amount")==1,"transfer and convert exact quantities");
                        Action extraShot{"ally-2",1,"enemy-1",false,{{"extraAction",true}}};
                        const auto fired=mechanics::Armament::Fire(context,extraShot,{"enemy-1","enemy-2","enemy-3"});
                        bank=mechanics::Armament::Stock(ammoWorld,"ally-2");
                        Check(fired.at("extra")==true && bank.size()==1 && bank.at("a").at("amount")==1,"multi-target extra attack spends once and drops empty type");
                        mechanics::Armament::Apply(context,"ally-1","ally-2",{{"mode","clear"}});
                        Check(mechanics::Armament::Stock(ammoWorld,"ally-2").empty(),"clear only selected holder");
                    }
                    Check(scene.mechanics.at("sturdy").at("ally-2")==2,"shared sturdy counter");
                    rules->Resolve(scene,normal,0,trace);
                    int shots=0,losses=0;
                    std::set<int> fixedLoss;
                    for (const auto& ev:trace) {
                        if (ev.value("category","")=="stableGenesis") fixedLoss.insert(ev.at("gross").get<int>());
                        if (ev.value("type","")=="ammoAttack") {
                            ++shots;
                            Check(ev.at("shots").at("a").at("remaining")==3 && ev.at("shots").at("b").at("spent")==0,"one shot per type with last protected");
                        }
                        if (ev.value("type","")=="hpLoss") {
                            ++losses;
                            Check(ev.at("amount")== (ev.at("target")=="ally-1"?0:20),"floor applies to owner alone");
                        }
                    }
                    Check(fixedLoss==std::set<int>{73,101,200},"stable damage, fixed segment and ammunition ignore bonuses");
                    Check(shots==1 && losses==2,"one attack and one loss per target");
                    {
                        auto lethal=scene;
                        mechanics::Recipes plain;
                        plain.Bind(source.characterId,re1999::Json::parse(R"([{"on":"beforeAction","op":"hpLoss","target":"self","basis":"selfHp","rate":1}])"),{});
                        Events costs;
                        plain.Run("beforeAction",{lethal,costs},mechanics::Unit(lethal,normal.actor),normal);
                        rules->BeforeAction(lethal,normal,costs);
                        Check(mechanics::Unit(lethal,normal.actor).dead && lethal.mechanics.at("hp").at(normal.actor)==0,"no implicit floor for self cost");
                    }
                    scene.mechanics["charges"]["ally"]["pool"]=30;
                    for (int step=2;step<=3;++step) {
                        ++scene.battle.round;
                        rules->Begin(scene,trace);
                        Check(scene.mechanics.at("objects").front().at("level")==step,"one field promotion per round");
                    }
                }
                {
                    auto scene=w;
                    auto& source=mechanics::Unit(scene,normal.actor);
                    source.maxHp=12000;
                    source.currentHp=6100;
                    scene.mechanics["hp"][normal.actor]=6100.75;
                    Events trace;
                    mechanics::Recipes factors;
                    factors.stat=[](const auto&,const auto&,const char* name) {
                        return std::string(name)=="defense"?400.0:200.0;
                    };
                    factors.Bind(source.characterId,re1999::Json::parse(R"([
                        {"on":"cast","op":"scaleHit","basis":"selfHp","rate":0.3},
                        {"on":"cast","op":"segment","kind":"reality","segmentId":"extra","formula":{"selfMaxHp":0.1},"rate":1},
                        {"on":"cast","op":"segment","kind":"mental","segmentId":"extra2","basis":"defense","rate":2},
                        {"on":"cast","op":"segment","kind":"genesis","segmentId":"extra3","basis":"maxHp","rate":0.1,"critical":true},
                        {"on":"cast","op":"shield","basis":"defense","rate":1.5,"ceilingBasis":"maxHp","ceiling":0.04,"id":9201,"group":9201,"turns":2},
                        {"on":"cast","op":"shield","shared":true,"formula":{"defense":1,"mdefense":0.5},"rate":2,"poolCapBasis":"maxHp","poolCap":0.06,"id":9202,"group":9202,"turns":2}
                    ])"),{});
                    factors.Run("cast",{scene,trace},source,normal,9999);
                    bool single=false,sharedPool=false;
                    for (const auto& mark:scene.mechanics.at("timed")) {
                        if (mark.at("id")==9201 && mark.at("value")==480) single=true;
                        if (mark.at("id")==9202 && mark.at("value")==720) sharedPool=true;
                    }
                    Check(single && sharedPool,"defense, mixed shields and independent HP caps");
                    rules->Resolve(scene,normal,0,trace);
                    int segments=0;
                    for (const auto& event:trace) if (event.value("kind","")=="segment") {
                        ++segments;
                        if (event.at("segmentId")=="extra")
                            Check(event.at("calculation").at("attack")==1200,"independent pre-defense basis");
                    }
                    Check(segments==3 && !scene.mechanics.contains("segments"),"three typed segments retire once");
                    bool primary=false;
                    for (const auto& ev:trace) if (ev.value("kind","")=="primary") {
                        const auto& calc=ev.at("calculation");
                        primary=calc.at("attack")==6100.75 && calc.at("rate")==0.3;
                    }
                    Check(primary && !scene.mechanics.contains("hitBasis"),"HP replaces attack only during this action");
                    Check(mechanics::Recipes::UsesMissing({{"basis","selfMissing"}}),"missing HP healing cannot crit");
                    bool invalid=false;
                    try { factors.Bind(source.characterId,re1999::Json::parse(R"([{"on":"cast","op":"damage","basis":"typo","rate":1}])"),{}); }
                    catch (const std::exception&) { invalid=true; }
                    Check(invalid,"unknown basis rejected");
                }
                if (engine.Content().characters.contains("character.3135"))
                {
                    auto branches=BuildWorldFromContent(engine.Content(),"stage.10805",{"character.3135"});
                    auto branchRules=CreateStage10805(branches,engine.Content());
                    Check(branchRules!=nullptr,"branch character loaded");
                    if (!branchRules) return;
                    branchRules->Begin(branches.world,log);
                    for (int rank=1;rank<=3;++rank)
                    {
                        const int base=31350110+rank;
                        for (int choice=1;choice<=3;++choice)
                        {
                            auto round=branches.world;
                            round.battle.hand={{"ally-1",base}};
                            const int selected=base*10+choice;
                            re1999::Json command={{"operType",2},{"param1",1},{"variant",selected},
                                {"toId",choice==2?"ally-1":"enemy-1"}};
                            bool accepted=false;
                            try {
                                const auto result=branchRules->Plan(round,re1999::Json::array({command}));
                                accepted=result.actions.size()==1 && result.actions.front().skill==selected &&
                                    result.actions.front().played && result.actions.front().played->skillId==base;
                            } catch (const std::runtime_error& err) {
                                Check(std::string(err.what()).find("INVALID_VARIANT")!=std::string::npos,"branch validation reason");
                            }
                            Check(accepted==(choice<=2),"only declared alternatives, snapshot retains base");
                        }
                    }
                }
                {
                    auto reflected=w;
                    Events hits;
                    auto& defender=mechanics::Unit(reflected,"enemy-1");
                    const re1999::Json counter={{"id",901},{"group",901},{"turns",2},{"count",1},{"negative",false},
                        {"trigger","attacked"},{"category","counter"},{"rebound",1.0},{"modifiers",re1999::Json::object()}};
                    Check(mechanics::BuffTable::Valid(counter),"rebound definition");
                    mechanics::Buffs::Apply({reflected,hits},{"enemy-2",901},defender,counter);
                    rules->Resolve(reflected,normal,0,hits);
                    int reflectedHits=0,additional=0;
                    for (const auto& hit:hits)
                    {
                        if (hit.value("kind","")=="reflection" && hit.at("source")=="enemy-1" &&
                            hit.at("recipient")=="ally-1" && hit.at("skill")==901) ++reflectedHits;
                        if (hit.value("kind","")=="additional" && hit.at("category")=="genesis") ++additional;
                    }
                    Check(reflectedHits==1 && additional==0,"one reflection without implicit extra segments");
                }
                if (engine.Content().characters.contains("character.3139") &&
                    !engine.Content().characters.at("character.3139").definition.value("battleRules",re1999::Json::array()).empty())
                {
                    auto package=BuildWorldFromContent(engine.Content(),"stage.10805",{"character.3139","character.37"});
                    auto printer=CreateStage10805(package,engine.Content());
                    if (!printer) { Check(false,"copy rule load"); return; }
                    auto& pw=package.world;
                    printer->Begin(pw,log);
                    pw.battle.entities.front().exPoint=5;
                    pw.battle.hand={{"ally-1",31390131},{"ally-2",30660111}};
                    const re1999::Json op={{"operType",2},{"param1",1},{"toId","ally-1"},{"copyIndex",2},
                        {"copySkill",30660111},{"copyOwner","ally-2"}};
                    const auto chosen=printer->Plan(pw,re1999::Json::array({op}));
                    Check(chosen.actions.at(0).selected.has_value(),"ordinary selection locked");
                    printer->Resolve(pw,chosen.actions.front(),0,log);
                    Check(pw.nextHand.size()==3,"three prepared cards");
                    pw.battle.hand.clear();
                    pw.battle.round=2;
                    printer->Begin(pw,log);
                    Check(pw.battle.actPoint==3 && pw.nextHand.empty(),"next round AP and delivery");
                    Check(std::count_if(pw.battle.hand.begin(),pw.battle.hand.end(),[](const auto& c){
                        return c.tempCard && c.uid=="ally-2" && HasEnchant(c,10010);
                    })==3,"enchanted copies cannot merge");
                    const auto playCopy=printer->Plan(pw,re1999::Json::array({{{"operType",2},{"param1",1},{"toId","enemy-1"}}}));
                    const auto before=pw.battle.entities.at(1).exPoint;
                    printer->Resolve(pw,playCopy.actions.front(),0,log);
                    Check(playCopy.remaining==3 && pw.battle.entities.at(1).exPoint==before,"copy no AP or moxie");
                }
                auto snapshot=w;
                const auto& caster=snapshot.battle.entities.front();
                snapshot.mechanics["actionArea"]={{"cursor",1},{"actions",re1999::Json::array({
                    {{"skill",101}},{{"skill",202}},{{"skill",303}}})}};
                re1999::battle::CardState original;
                original.uid=caster.entityId;
                original.skillId=101;
                original.energy=3;
                original.enchants={8,9};
                original.extraInfos={4};
                snapshot.actionCards={original,std::nullopt,std::nullopt};
                {
                    auto trial=snapshot;
                    auto& unit=trial.battle.entities.front();
                    mechanics::Recipes extensions;
                    extensions.Bind(unit.characterId,re1999::Json::parse(R"([
                        {"on":"cast","op":"lock","skill":202,"scope":"team"},
                        {"on":"cast","op":"resource","resource":"sync","scope":"team","cap":8,"amount":10},
                        {"on":"cast","op":"device","resource":"probe","turns":2},
                        {"on":"cast","op":"copy","select":"area","index":0},
                        {"on":"cast","op":"directUse","cast":303,"origin":"counter"},
                        {"on":"cast","op":"nextAP","amount":1,"when":{"object":"probe","charges":{"scope":"team","resource":"sync","min":8}}}
                    ])"),{});
                    Events emitted;
                    {
                        auto sandbox=trial;
                        auto& host=sandbox.battle.entities.front();
                        mechanics::Recipes common;
                        common.Bind(host.characterId,re1999::Json::parse(R"([
                            {"on":"beforeAction","op":"tag","tag":"counter"},
                            {"on":"beforeAction","op":"temporary","modifiers":{"attack":0.25},"when":{"tag":"counter"}},
                            {"on":"cast","op":"resource","resource":"first","amount":5,"cap":5},
                            {"on":"cast","op":"convert","from":"first","cost":3,"resource":"second","amount":2,"cap":2,
                             "when":{"compare":{"field":"resource","resource":"first","test":"ge","value":3}}},
                            {"on":"cast","op":"convert","from":"first","cost":1,"resource":"second","amount":1,"cap":2},
                            {"on":"cast","op":"pool","count":3,"candidates":[
                              {"weight":2,"buff":{"id":911,"group":911,"negative":false,"turns":2,"modifiers":{"attack":0.1}}},
                              {"weight":1,"buff":{"id":912,"group":912,"negative":false,"turns":2,"modifiers":{"attack":0.2}}}]},
                            {"on":"afterAction","op":"consume","buffId":911}
                        ])"),{});
                        sandbox.mechanics["timed"]=re1999::Json::array();
                        common.Run("beforeAction",{sandbox,emitted},host,{host.entityId,202});
                        auto replay=sandbox;
                        auto& peer=replay.battle.entities.front();
                        Events repeated;
                        common.Run("cast",{sandbox,emitted},host,{host.entityId,202});
                        common.Run("cast",{replay,repeated},peer,{peer.entityId,202});
                        auto& m=sandbox.mechanics;
                        Check(m.at("timed")==replay.mechanics.at("timed") && m.at("timed").size()==2,"seeded pool without replacement");
                        const auto& bank=m.at("charges").at(host.entityId);
                        Check(bank.at("first")==2 && bank.at("second")==2 && m.at("actionAttributes").at(host.entityId).at("attack")==0.25,"conditional conversion and action modifier");
                        common.Run("afterAction",{sandbox,emitted},host,{host.entityId,202});
                        Check(m.at("timed").size()==1 && m.at("timed").front().at("id")==912,"consume matching layer");
                        emitted.clear();
                    }
                    {
                        auto arenaDot=trial;
                        auto& casterDot=arenaDot.battle.entities.front();
                        auto& victimDot=mechanics::Unit(arenaDot,"enemy-1");
                        mechanics::Recipes layerRules;
                        layerRules.Bind(casterDot.characterId,re1999::Json::parse(R"([
                            {"on":"beforeHit","op":"burn","target":"target","layers":9},
                            {"on":"afterHit","op":"burn","target":"target","layers":25}
                        ])"),{});
                        arenaDot.mechanics.erase("mode");
                        arenaDot.mechanics.erase("glow");
                        const Action impact{casterDot.entityId,102,victimDot.entityId};
                        layerRules.Run("beforeHit",{arenaDot,emitted},casterDot,impact,420);
                        layerRules.Run("afterHit",{arenaDot,emitted},casterDot,impact,520);
                        const auto& dot=arenaDot.mechanics.at("burn").at(victimDot.entityId);
                        Check(dot.at("layers")==30 && dot.at("sources").back().at("attack")==520 &&
                              emitted.back().at("added")==21 && emitted.back().at("overflow")==4 &&
                              !arenaDot.mechanics.contains("glow"),"burn without glow and actual gain");
                        mechanics::LayeredDot::Apply(arenaDot,{victimDot.entityId,103},casterDot,321,4,false);
                        Check(arenaDot.mechanics.at("burn").at(casterDot.entityId).at("source")==victimDot.entityId,"enemy can burn allies");
                        mechanics::Recipes limits;
                        limits.Bind(casterDot.characterId,re1999::Json::parse(R"([
                            {"on":"entry","op":"layerLimit","resource":"burn","bonus":5},
                            {"on":"entry","op":"resource","resource":"battery","amount":8,"cap":30},
                            {"on":"entry","op":"transfer","from":"battery","resource":"field","direction":"deposit","cap":5,"amount":10},
                            {"on":"entry","op":"transfer","from":"field","resource":"battery","direction":"withdraw","cap":30,"amount":2}
                        ])"),{});
                        limits.Run("entry",{arenaDot,emitted},casterDot,impact);
                        auto& banks=arenaDot.mechanics.at("charges");
                        Check(banks.at(casterDot.team).at("field")==3 && banks.at(casterDot.entityId).at("battery")==5,"transfer respects stock and capacity");
                        Check(mechanics::LayeredDot::Apply(arenaDot,impact,casterDot,1,40,false)==31 &&
                              mechanics::LayeredDot::Apply(arenaDot,impact,victimDot,1,40,false)==0,"layer limit follows recipient only");
                        emitted.clear();
                    }
                    {
                        auto shieldWorld=trial;
                        auto twin=shieldWorld.battle.entities.front();
                        twin.entityId="test-shield-peer";
                        shieldWorld.battle.entities.push_back(twin);
                        auto& first=shieldWorld.battle.entities.front();
                        auto& second=shieldWorld.battle.entities.back();
                        mechanics::Shields::Shared({shieldWorld,emitted},{first.entityId,1},first,
                            {{"id",81},{"group",81},{"turns",2},{"poolCap",120},{"controlUses",1}},100);
                        const auto stun=re1999::Json::parse(R"({"id":711,"group":711,"turns":1,"negative":true,"category":"control","featureTypes":["Dizzy"],"modifiers":{}})");
                        mechanics::Buffs::Apply({shieldWorld,emitted},{"enemy-1",11},first,stun);
                        mechanics::Buffs::Apply({shieldWorld,emitted},{"enemy-1",11},second,stun);
                        Check(!mechanics::Buffs::Has(shieldWorld,first,"Dizzy") && mechanics::Buffs::Has(shieldWorld,second,"Dizzy"),"one control immunity shared across shield holders");
                        mechanics::Shields::Absorb(shieldWorld,first,30);
                        Check(second.shieldValue==70,"shared shield tracks other allies");
                        mechanics::Shields::Absorb(shieldWorld,second,40);
                        Check(first.shieldValue==30,"shared shield drains once per hit");
                        emitted.clear();
                    }
                    extensions.Run("cast",{trial,emitted},unit,{unit.entityId,202});
                    Check(extensions.Locked(trial,unit.entityId) && trial.mechanics.at("nextAP").at(unit.entityId)==1 &&
                        emitted.front().at("overflow")==2 && trial.reactions.back().payload.at("origin")=="counter" &&
                        trial.nextHand.back().skillId==original.skillId,"extension resource, object, lock and queue");
                    ++trial.battle.round;
                    Check(!extensions.Locked(trial,unit.entityId),"lock ends at next round");
                }
                mechanics::Recipes recipe;
                recipe.Bind(caster.characterId,re1999::Json::array({
                    {{"on","beforeAction"},{"op","copy"},{"offset",-1},{"temporary",true},{"keepEnergy",false},
                     {"when",{{"slot",1},{"previousSkill",101},{"nextSkill",303},{"extra",false}}}},
                    {{"on","beforeAction"},{"op","copy"},{"offset",1}}
                }),{});
                auto& source=snapshot.battle.entities.front();
                recipe.Run("beforeAction",{snapshot,log},source,{"ally-1",202});
                recipe.Run("beforeAction",{snapshot,log},source,{"ally-1",202,"",false,{{"extraAction",true}}});
                Check(snapshot.nextHand.size()==1 && snapshot.nextHand.front().energy==0 &&
                      snapshot.nextHand.front().enchants==original.enchants && snapshot.nextHand.front().tempCard &&
                      snapshot.actionCards.front()->energy==3 && w.nextHand.empty(),
                      "conditional adjacent copy preserves specified fields and skips non-card actions");
                {
                    auto trial=snapshot;
                    auto& testOwner=trial.battle.entities.front();
                    testOwner.characterId="unrelated-id";
                    auto& state=trial.mechanics;
                    state["nextAP"][testOwner.entityId]=0;
                    state["charges"][testOwner.entityId]["token"]=1;
                    mechanics::Recipes checks;
                    auto rows=re1999::Json::parse(R"([
                        {"on":"cast","op":"nextAP","amount":1,"perRound":1,
                         "when":{"all":[{"charges":{"resource":"token","min":1}},{"not":{"extra":true}},
                            {"any":[{"ultimate":true},{"status":{"unit":"target","group":987,"category":"control","mine":true,"min":2}}]}]}},
                        {"on":"cast","op":"nextAP","amount":2,"perRound":1},
                        {"on":"cast","op":"nextAP","amount":4,"perRound":1,"counter":"shared"},
                        {"on":"cast","op":"nextAP","amount":8,"perRound":1,"counter":"shared"}
                    ])");
                    checks.Bind(testOwner.characterId,rows,{});
                    const auto fire=[&](){checks.Run("cast",{trial,log},testOwner,{testOwner.entityId,202,"victim"});};
                    const re1999::Json layer={{"target","victim"},{"source",testOwner.entityId},{"buffGroup",987},{"category","control"}};
                    state["timed"]=re1999::Json::array({layer});
                    fire();
                    Check(state["nextAP"][testOwner.entityId]==6,"inactive condition preserves quota and shared bucket fires once");
                    state["timed"].push_back(layer);
                    fire(); fire();
                    Check(state["nextAP"][testOwner.entityId]==7,"independent rule fires once after second layer");
                    ++trial.battle.round;
                    fire();
                    Check(state["nextAP"][testOwner.entityId]==14,"all quotas reset next round");
                }
                auto copied=w;
                copied.battle.round=2;
                copied.battle.hand.clear();
                auto copy=w.battle.hand.front();
                copy.tempCard=true;
                copied.nextHand.push_back(copy);
                Events copyLog;
                rules->Begin(copied,copyLog);
                Check(copied.nextHand.empty() && std::any_of(copyLog.begin(),copyLog.end(),[](const auto& entry){
                    return entry.at("type")=="cardCreated";
                }),"queued copy delivered once");
                re1999::Json stun={{"id",900},{"group",900},{"turns",1},{"negative",true},
                    {"category","control"},{"featureTypes",{"Dizzy"}},{"modifiers",re1999::Json::object()}};
                Check(mechanics::BuffTable::Valid(stun),"status: feature-only control");
                auto grant=[&](const char* id,const re1999::Json& row) {
                    mechanics::Buffs::Apply({w,log},cast,mechanics::Unit(w,id),row);
                };
                grant("ally-1",stun);
                Check(rules->Controlled(w,normal),"status: local stun cancels action");
                auto next=w;
                next.battle.round=2;
                rules->Begin(next,log);
                Check(!rules->Controlled(next,normal),"status: expired stun cleared");
                auto hidden=stun;
                hidden["featureTypes"]={"CantSelect"};
                hidden["category"]="benefit";
                hidden["negative"]=false;
                grant("enemy-1",hidden);
                auto legal=rules->Targets(w,normal);
                Check(std::find(legal.begin(),legal.end(),"enemy-1")==legal.end(),"status: untargetable");
                mechanics::Buffs::Dispel({w,log},"enemy-1",{"benefit"},"ally-1");
                auto immune=hidden;
                immune["featureTypes"]={"ControlImmune"};
                grant("ally-2",immune);
                grant("ally-2",stun);
                Check(!rules->Controlled(w,cast) && log.back().at("type")=="immune","status: immunity");
                auto locked=stun;
                locked["group"]=901;
                locked["featureTypes"]={"CantSelect"};
                locked["category"]="ailment";
                locked["dispellable"]=false;
                grant("ally-1",locked);
                for (double rate:{-2.0,2.0})
                {
                    auto sample=w;
                    Events trace;
                    mechanics::Buffs::Apply({sample,trace},cast,mechanics::Unit(sample,"ally-2"),
                        {{"id",902},{"group",902},{"turns",2},{"negative",false},{"modifiers",{{"crit",rate}}}});
                    rules->Resolve(sample,cast,0,trace);
                    Check(std::any_of(trace.begin(),trace.end(),[&](const auto& event){
                        return event.at("type")=="damage" && event.at("critical")== (rate>0);
                    }),"status: ultimate resolves with forced crit outcome");
                    Check(rules->Controlled(sample,normal),"status: critical hit alone does not cleanse");
                    mechanics::Buffs::Dispel({sample,trace},"ally-1",{"control","ailment"},"ally-2");
                    Check(!rules->Controlled(sample,normal),"status: explicit cleanse removes stun");
                    Check(mechanics::Buffs::Has(sample,mechanics::Unit(sample,"ally-1"),"CantSelect"),
                          "status: undispellable survives");
                }
            }
            {
                mechanics::BuffTable table;
                const re1999::Json row={{"group",900},{"turns",2},{"negative",true},{"independent",true},
                    {"modifiers",{{"critResist",-.25}}}};
                table.Merge({{"900",row},{"901",{{"turns",0}}}});
                const auto calls=table.Bind({{"numericBuffs",true},{"behavior1","1#900"},
                    {"condition1","210"},{"behaviorTarget1","0"}},1,true);
                Check(calls.size()==1 && !table.rows.contains("901"),"buff: validate and bind extension");
                auto scenario=world;
                Events log;
                const auto& target=scenario.battle.entities.front();
                for (int n=0;n<2;++n)
                    mechanics::Buffs::Apply({scenario,log},{"enemy-1",1,"ally-1",false},target,calls.at(0));
                Attributes attr;
                mechanics::Buffs::Collect(scenario.mechanics,"ally-1",attr);
                Check(attr.Get("critResist")==-.5 && log.size()==2,"buff: two independent stacks");
                auto& marks=scenario.mechanics.at("timed");
                mechanics::Buffs::Adjust({scenario,log},1,-1);
                Check(marks.at(0).at("left")==1 && marks.at(1).at("left")==2,"buff: independent clocks");
                auto applied=calls.at(0);
                applied["group"]=901;
                applied["stacking"]="refresh";
                applied["cap"]=2;
                auto grant=[&]() {mechanics::Buffs::Apply({scenario,log},{"enemy-1",1,"ally-1",false},target,applied);};
                grant();
                mechanics::Buffs::Adjust({scenario,log},3,-1);
                grant();
                Check(marks.size()==3 && marks.at(2).at("left")==2 && marks.at(2).at("layers")==2,"buff: stack refreshes all");
                mechanics::Buffs::Adjust({scenario,log},3,-1);
                grant();
                Attributes combined;
                mechanics::Buffs::Collect(scenario.mechanics,"ally-1",combined);
                Check(marks.size()==3 && marks.back().at("left")==2 && combined.Get("critResist")==-1,"buff: cap and refresh");
                applied["group"]=902;
                applied["stacking"]="extend";
                Check(!mechanics::BuffTable::Valid(applied),"buff: no fourth stack mode");
                applied["stacking"]="replace";
                grant();
                mechanics::Buffs::Adjust({scenario,log},4,2);
                Check(marks.size()==4 && marks.back().at("left")==4,"buff: additive duration");
                mechanics::Buffs::Adjust({scenario,log},4,-4);
                Check(marks.size()==3 && log.back().at("type")=="expired","buff: consume duration");
                applied["turns"]=0;
                applied["count"]=1;
                Check(!mechanics::BuffTable::Valid(applied),"buff: counted effects are not permanent");
                applied["count"]=0;
                applied["group"]=903;
                applied["modifiers"]={{"damage",.1}};
                Check(mechanics::BuffTable::Valid(applied),"buff: infinite duration allowed");
                grant();
                Check(!mechanics::Buffs::Adjust({scenario,log},5,-1),"buff: infinite ignores duration loss");
                auto ticks=CreateStage10805(real,engine.Content());
                applied["turns"]=2;
                applied["group"]=904;
                grant();
                mechanics::Buffs::Adjust({scenario,log},6,2);
                applied["group"]=905;
                applied["clock"]="event";
                Check(!mechanics::BuffTable::Valid(applied),"buff: event requires timers");
                applied["timers"]=nlohmann::json::array({{{"event","afterAction"},{"skills",nlohmann::json::array({42})},{"extra",false},{"delta",-1}}});
                Check(mechanics::BuffTable::Valid(applied),"buff: event timer accepted");
                grant();
                mechanics::Recipes timers;
                timers.Notify({scenario,log},"ally-1","afterAction",{{"skill",42},{"extra",true}});
                timers.Notify({scenario,log},"ally-1","afterAction",{{"skill",41}});
                timers.Notify({scenario,log},"ally-1","afterAction",{{"skill",42}});
                Check(marks.back().at("left")==1,"buff: selective timing");
                ticks->Begin(scenario,log);
                Check(std::count_if(marks.begin(),marks.end(),[](const auto& mark){
                    return mark.value("buffGroup",0)==904 && mark.at("left")==3;
                })==1,"buff: extended duration still ticks");
                Check(std::count_if(marks.begin(),marks.end(),[](const auto& mark){
                    return mark.value("buffGroup",0)==905 && mark.at("left")==1;
                })==1,"buff: event ignores round clock");
                timers.Notify({scenario,log},"ally-1","afterAction",{{"skill",42}});
                Check(std::none_of(marks.begin(),marks.end(),[](const auto& mark){
                    return mark.value("buffGroup",0)==905;
                }),"buff: event expiry");
                for (int n=0;n<3;++n) ticks->Begin(scenario,log);
                Attributes lasting;
                mechanics::Buffs::Collect(scenario.mechanics,"ally-1",lasting);
                Check(std::count_if(marks.begin(),marks.end(),[](const auto& mark){
                    return mark.value("buffGroup",0)==903 && mechanics::Buffs::Permanent(mark);
                })==1 && std::none_of(marks.begin(),marks.end(),[](const auto& mark){
                    return mark.value("buffGroup",0)==904;
                }) && lasting.Get("damage")==.1,
                      "buff: permanent survives finite expiry");
                applied["group"]=906;
                applied["refreshDuration"]=false;
                grant();
                auto kept=marks.back().at("instance").get<std::int64_t>();
                mechanics::Buffs::Adjust({scenario,log},kept,-1);
                grant();
                Check(marks.back().at("instance")==kept && marks.back().at("left")==1,"buff: keep original duration");
                auto& patient=scenario.battle.entities.front();
                auto barrier=[&](bool renew){
                    mechanics::Shields::Grant({scenario,log},{"ally-1",1,"ally-1"},patient,907,907,2,20,50,0,"sum",renew,false);
                };
                barrier(false);
                mechanics::Buffs::Adjust({scenario,log},marks.back().at("instance").get<std::int64_t>(),-1);
                barrier(false);
                Check(marks.back().at("left")==1 && marks.back().at("value")==40 && !marks.back().at("dispellable").get<bool>(),
                      "shield: add value without renewing");
                barrier(true);
                Check(mechanics::Buffs::Dispel({scenario,log},patient.entityId,{"benefit"},"enemy-1")==0,
                    "shield: dispel respects protected mark");
                Check(marks.back().at("left")==2 && marks.back().at("value")==50,"shield: renew with cap");
            }
            if (engine.Content().characters.contains("character.3023") &&
                engine.Content().characters.contains("character.3020"))
            {
                auto fixture=engine.Content();
                // Isolated synthetic rules use held characters as test fixtures.
                fixture.characters.at("character.3023").battleLogicStatus="partial";
                fixture.characters.at("character.3020").battleLogicStatus="partial";
                fixture.characters.at("character.3023").definition["battleRules"]=re1999::Json::parse(R"([
                  {"on":"cast","skill":30230121,"op":"grant","target":"team","buff":{"id":811,"group":811,"modifiers":{"damage":0.15},"turns":2,"negative":false}},
                  {"on":"cast","skill":30230121,"op":"grant","target":"self","buff":{"id":812,"group":812,"modifiers":{"penetration":0.1},"turns":2,"negative":false}},
                  {"on":"cast","skill":30230122,"op":"grant","target":"team","buff":{"id":813,"group":811,"modifiers":{"damage":0.2,"reduction":0.2},"turns":2,"negative":false}}
                ])");
                fixture.characters.at("character.3020").definition["battleRules"]=re1999::Json::parse(R"([
                  {"on":"cast","skill":30200121,"op":"grant","target":"target","buff":{"id":814,"group":814,"modifiers":{"defense":-0.15,"reduction":-0.15},"turns":2,"negative":true}}
                ])");
                auto party=BuildWorldFromContent(fixture,"stage.10805",{"character.3023","character.3020"});
                auto ruleset=CreateStage10805(party,fixture);
                Check(bool(ruleset),"buff: party");
                if (!ruleset) return;
                auto& w=party.world;
                Events log;
                ruleset->Begin(w,log);
                auto attrs=[&](const std::string& id) {
                    Attributes result;
                    mechanics::Buffs::Collect(w.mechanics,id,result);
                    return result;
                };
                auto baseline=w;
                Events plain;
                ruleset->Resolve(baseline,{"ally-1",30230111,"enemy-1",false},0,plain);
                re1999::Json baseTrace;
                for (const auto& event:plain)
                    if (event.contains("calculation")) baseTrace=event.at("calculation");
                ruleset->Resolve(w,{"ally-1",30230121,"ally-1",false},0,log);
                Check(attrs("ally-1").Get("penetration")==.1 && attrs("ally-2").Get("penetration")==0 &&
                      attrs("ally-2").Get("damage")==.15,"buff: party and caster routing");
                ruleset->Resolve(w,{"ally-1",30230122,"ally-1",false},0,log);
                ruleset->Resolve(w,{"ally-2",30200121,"enemy-1",false},0,log);
                Check(attrs("ally-2").Get("damage")==.20 && attrs("ally-1").Get("reduction")==.20 &&
                      attrs("enemy-1").Get("defense")==-.15 && attrs("enemy-1").Get("reduction")==-.15,
                      "buff: group replacement and negative modifiers");
                ruleset->Resolve(w,{"ally-1",30230111,"enemy-1",false},0,log);
                bool applied=false;
                for (const auto& event:log)
                    if (event.contains("calculation") && event.at("calculation").value("penetration",0.0)==.10 &&
                        std::abs(event.at("calculation").value("bonus",0.0)-baseTrace.value("bonus",0.0)-.35)<1e-9 &&
                        std::abs(event.at("calculation").value("defense",0.0)-
                                 baseTrace.value("defense",0.0)*.85*.90)<1e-8) applied=true;
                Check(applied,"buff: actual damage trace");
                ruleset->Begin(w,log);
                Check(attrs("ally-1").Get("damage")==.20,"buff: active after first tick");
                ruleset->Begin(w,log);
                Check(attrs("ally-1").Get("damage")==0 && attrs("enemy-1").Get("defense")==0,
                      "buff: expired after second tick");
            }
            if (engine.Content().characters.contains("character.3053") &&
                engine.Content().characters.contains("character.3005") &&
                engine.Content().characters.at("character.3053").skills.front().raw.contains("numericBuffs"))
            {
                auto party=BuildWorldFromContent(engine.Content(),"stage.10805",{"character.3053","character.3005"});
                auto adapter=CreateStage10805(party,engine.Content());
                Check(bool(adapter),"buff: targeted party");
                if (!adapter) return;
                auto& w=party.world;
                Events log;
                adapter->Begin(w,log);
                const Action guard{"ally-2",30050121,"ally-1",false};
                Check(adapter->Targets(w,guard).size()==2,"buff: select friendly target");
                adapter->Resolve(w,guard,0,log);
                Attributes patient,caster;
                mechanics::Buffs::Collect(w.mechanics,"ally-1",patient);
                mechanics::Buffs::Collect(w.mechanics,"ally-2",caster);
                Check(patient.Get("defense")==.25 && patient.Get("mdefense")==.25 &&
                      patient.Get("reduction")==.25 && caster.Get("defense")==0,"buff: selected ally only");
                adapter->Resolve(w,{"ally-1",30530111,"enemy-1",false},0,log);
                Attributes enemy;
                mechanics::Buffs::Collect(w.mechanics,"enemy-1",enemy);
                Check(enemy.Get("critResist")==-.25,"buff: post-hit crit resistance");
                adapter->Begin(w,log);
                Attributes expired;
                mechanics::Buffs::Collect(w.mechanics,"enemy-1",expired);
                Check(expired.Get("critResist")==0,"buff: one turn expiry");
            }
            {
                auto party=BuildWorldFromContent(engine.Content(),"stage.10805",{"character.37","character.3053"});
                if (party.ok) {
                    auto& w=party.world;
                    Events log;
                    re1999::Json mark={{"id",901},{"group",901},{"turns",2},{"negative",false},
                        {"stacking","independent"},{"cap",6},{"modifiers",{{"attack",.01}}}};
                    for (auto& u:w.battle.entities) if (u.team=="ally")
                        for(int n=0;n<6;++n) mechanics::Buffs::Apply({w,log},{"ally-1",901},u,mark);
                    const auto& layers=w.mechanics.at("timed");
                    auto sixEach=[&](int duration) {
                        for (const auto* unit:{"ally-1","ally-2"})
                            if (std::count_if(layers.begin(),layers.end(),[&](const auto& mark){
                                return mark.at("target")==unit && mark.at("left")==duration && mark.value("source","")=="ally-1";
                            })!=6) return false;
                        return true;
                    };
                    Check(sixEach(2),"buff: six layers per ally");
                    mechanics::Buffs::ExtendTeam({w,log},"ally",901,1);
                    Check(sixEach(3),"buff: extend entire team");
                }
            }
            Hit h;
            h.attack = 100.5; h.defense = 100; h.penetration = .25; h.defenseDown = .5;
            Check(h.Calculate() == 63, "stage: fractional defense");
            h.defense = 999;
            Check(std::abs(h.Calculate()-10.05)<1e-10,"stage: fractional attack floor");
            {
                Hit x;
                x.attack=100; x.defense=470;
                Check(x.Calculate()==10 && x.Trace().at("attackFloor")==10 && x.Trace().at("attackTerm")==10,"stage: high defense");
                x.attack=1000; x.rate=2;
                for (int def:{800,900,950,1200}) {
                    x.defense=def;
                    Check(x.Calculate()==(def==800?400:200) && x.Trace().contains("attackFloor")== (def>900),"stage: floor boundary");
                }
                x.bonus=-1;
                Check(x.Calculate()==0,"stage: floor precedes damage reduction");
                x.bonus=0; x.defense=800; x.penetration=.2; x.defenseDown=.2;
                Check(x.Calculate()==976 && x.Trace().at("attackTerm")==488,"stage: defense and penetration");
                x.genesis=true;
                Check(x.Calculate()==2000 && !x.Trace().contains("attackTerm"),"stage: genesis bypass");
            }
            h.genesis = true; h.bonus = .5; h.genesisBonus = .25;
            Check(h.Calculate() == 125.625, "stage: genesis ignores ordinary bonus");
            Check(HandLimit(1,false)==4 && HandLimit(3,true)==7 && HandLimit(4,false)==8, "stage: hand cap");
            auto rules = CreateStage10805(real, engine.Content());
            Check(bool(rules), "stage: factory");
            Attributes mods;
            mods.Add({{"attack",.25},{"attackFlat",10},{"power",.125},{"independent",.5}});
            mods.Add({{"attack",.25},{"ritualPower",.25},{"extraPower",.5},{"independent",.25}});
            Check(mods.Stat({{"attack",100}},"attack")==160 && mods.independent==1.875,"attributes: grouped and independent");
            Check(mods.Power(true,false)==.375 && mods.Power(false,true)==.625,"attributes: power routing");
            Check(Attributes::Advantage(1,4) && Attributes::Advantage(6,5) &&
                  !Attributes::Advantage(4,1) && !Attributes::Advantage(1,0),"attributes: career pairs");
            if (rules)
            {
                auto fixture=engine.Content();
                fixture.characters.at("character.37").definition["battleRules"].push_back(
                    {{"op","segment"},{"on","cast"},{"kind","genesis"},{"critical",true},{"basis","attack"},{"rate",.4},{"segmentId","test"}});
                auto segmented=CreateStage10805(real,fixture);
                for (bool strong:{false,true}) for (bool critical:{false,true})
                {
                    auto scenario=world;
                    Events log;
                    rules->Begin(scenario,log);
                    auto& units=scenario.battle.entities;
                    units.front().career=1;
                    for (auto& unit:units) if (unit.team=="enemy") unit.career=strong?4:0;
                    scenario.mechanics["attributes"]["ally-1"]={{"spellPower",.25},{"crit",critical?2:-2},{"genesis",.5}};
                    scenario.mechanics["timed"].push_back({{"target","ally-1"},{"id",9999},{"left",2},
                        {"modifiers",{{"spellPower",.25},{"finalDamage",.25}}}});
                    segmented->Resolve(scenario,{"ally-1",30660111,"enemy-1",false},0,log);
                    bool mainHit=false, bonusHit=false;
                    for (const auto& event:log)
                    {
                        if (event.value("type","")!="damage") continue;
                        const auto& trace=event.at("calculation");
                        const bool origin=event.at("category")=="genesis";
                        mainHit|=!origin; bonusHit|=origin;
                        Check(event.at("critical")==critical && event.at("advantage")==(!origin && strong),
                              "attributes: event flags");
                        Check(trace.at("power")== (origin?1:1.5) && trace.at("restraint")==(!origin&&strong?1.3:1)
                              && trace.at("final")== (origin?1:1.25) && trace.at("amount")==event.at("rawAmount"),
                              "attributes: trace matches resolution");
                        if (origin) Check(trace.at("bonus")==1.5,"attributes: separate origin zone");
                    }
                    Check(mainHit && bonusHit,"attributes: normal and origin");
                }
            }
            if (!rules) return;
            for (const int points:{0,2,3,4,5})
            {
                auto scenario=world;
                auto& owner=scenario.battle.entities.front();
                owner.exPoint=points;
                Events events;
                rules->Begin(scenario,events);
                int ultimates=0;
                for (const auto& card:scenario.battle.hand)
                    if (card.skillId==30660131) ++ultimates;
                Check(owner.exPoint==points,"entry preserves configured gauge");
                Check(ultimates==(points>=5?1:0),"37: deal ultimate only at full moxie after entry");
            }
            {
                auto scenario=world;
                Events log;
                rules->Begin(scenario,log);
                auto& hero=scenario.battle.entities.front();
                Check(hero.powerInfos.contains(1) && hero.powerInfos.at(1).max==5,"eureka: 37 base cap");
                if (!hero.powerInfos.contains(1)) return;
                hero.exPoint=5;
                rules->Resolve(scenario,{"ally-1",30660131,"ally-1",true},0,log);
                Check(Eureka(hero)==0,"no implicit ritual power");
                Check(ChangeEureka(scenario,hero,3,log,"test"),"explicit power gain");
                Check(!ChangeEureka(scenario,hero,-5,log,"test") && Eureka(hero)==3,"eureka: atomic spend");
                ChangeEureka(scenario,hero,5,log,"test");
                Check(Eureka(hero)==5 && ChangeEureka(scenario,hero,-5,log,"test") && Eureka(hero)==0,"power cap and spend");
            }
            if (engine.Content().characters.at("character.37").definition.contains("portrayLevels"))
            {
                const auto create=[&](const re1999::Json& levels) {
                    return BuildWorldFromContent(engine.Content(),"stage.10805",{"character.37"},levels);
                };
                Check(!create({{"character.37",6}}).ok && !create({{"character.37",1.5}}).ok &&
                      !create({{"character.3053",1}}).ok,"portray: invalid selection");
                for (const int level:{3,5,0})
                {
                    auto match=create({{"character.37",level}});
                    auto chosen=CreateStage10805(match,engine.Content());
                    Check(match.ok && bool(chosen),"portray: create");
                    if (!chosen) return;
                    Events events;
                    chosen->Begin(match.world,events);
                    auto& unit=match.world.battle.entities.front();
                    unit.exPoint=5;
                    chosen->Resolve(match.world,{"ally-1",30660131,"ally-1",true},0,events);
                    Check(unit.exPoint==0 && !match.world.mechanics.contains("enlighten"),"portray: cost without implicit effects");
                    if (level==5) Check(match.world.mechanics.at("portraySkills").at("character.37").at("variants").at("30660141")==30660143,
                                        "portray: cumulative passive");
                }
            }
            if (engine.Content().characters.contains("character.3079") &&
                engine.Content().characters.contains("character.3113"))
            {
                auto party=BuildWorldFromContent(engine.Content(),"stage.10805",
                    {"character.37","character.3079","character.3113"});
                auto powerRules=CreateStage10805(party,engine.Content());
                Check(bool(powerRules),"eureka: mixed party");
                if (!powerRules) return;
                auto& state=party.world;
                Events log;
                powerRules->Begin(state,log);
                auto& hero=state.battle.entities.at(0);
                auto& six=state.battle.entities.at(1);
                auto& aleph=state.battle.entities.at(2);
                const auto oldSix=Eureka(six),oldHero=Eureka(hero),oldOther=Eureka(aleph);
                Check(ChangeEureka(state,six,99,log,"test") && Eureka(six)==six.powerInfos.at(1).max,"resource clamp");
                Check(Eureka(hero)==oldHero && Eureka(aleph)==oldOther && Eureka(six)>oldSix,"independent power balances");
            }
            for (const auto& [key,c] : engine.Content().characters)
            {
                if (c.team!="ally" || (c.battleLogicStatus!="partial" && c.battleLogicStatus!="local-v1")) continue;
                auto sample = real;
                for (auto& unit : sample.world.battle.entities)
                    if (unit.team=="ally") unit.characterId=key;
                auto adapter=CreateStage10805(sample,engine.Content());
                Check(bool(adapter),"addon: supported profile");
                if (!adapter) continue;
                LocalMatch match("profile",sample.world,1);
                auto start=match.Advance(*adapter,"profile",0);
                Check(start.ok && !match.State().world.battle.hand.empty(),"addon: opening hand");
                if (!start.ok || match.State().world.battle.hand.empty()) continue;
                const auto card=match.State().world.battle.hand.front();
                auto info=sample.cards.Find(card.skillId);
                Check(info && info->playable,"addon: first playable skill");
                if (!info) continue;
                auto op=re1999::Json::array({{{"operType",2},{"param1",1},{"toId",info->targetLimit==2?"ally-1":"enemy-1"}}});
                if (!info->variants.empty())
                {
                    const int variantId=info->variants.front();
                    const auto* variantInfo=sample.cards.Find(variantId);
                    Check(variantInfo && variantInfo->playable,"addon: variant skill registered");
                    if (!variantInfo) continue;
                    op.at(0)["variant"]=variantId;
                    op.at(0)["toId"]=variantInfo->targetLimit==2?"ally-1":"enemy-1";
                }
                auto submit=match.Advance(*adapter,"profile",1,op);
                auto action=match.Advance(*adapter,"profile",2);
                if (!submit.ok || !action.ok) std::cerr << key << " " << submit.error << " " << action.error << "\n";
                Check(submit.ok && action.ok,"addon: execute first skill");
            }
            if (engine.Content().characters.contains("character.3030") &&
                engine.Content().characters.contains("character.3024") &&
                engine.Content().characters.contains("character.3125"))
            {
                auto catalog=engine.Content();
                // Isolated synthetic rules use held characters as test fixtures.
                catalog.characters.at("character.3030").battleLogicStatus="partial";
                catalog.characters.at("character.3024").battleLogicStatus="partial";
                {
                    auto model=catalog.characters.at("character.3030");
                    model.id="character.99100";
                    model.numericId=99100;
                    model.battleLogicStatus="local-v1";
                    model.skills.clear();
                    model.definition={{"skillBase",9910000},{"moxieLimit",7},{"skills",re1999::Json::array()}};
                    for (int n=0;n<5;++n)
                    {
                        re1999::CharacterSkill ability;
                        ability.id=9910000+n;
                        ability.rank=1;
                        ability.group=n<3?"active_"+std::to_string(n+1):n==3?"unique":"unique_2";
                        ability.raw={{"id",ability.id},{"rank",1},{"group",ability.group},{"isBigSkill",n>=3},
                            {"bigSkillPoint",n==3?3:n==4?6:0},{"effect",{{"targetLimit",1},{"logicTarget","1"},
                            {"damageRate",1000},{"damageType","reality"}}}};
                        model.skills.push_back(ability);
                        model.definition["skills"].push_back(ability.raw);
                    }
                    catalog.characters.emplace(model.id,model);
                    auto test=BuildWorldFromContent(catalog,"stage.10805",{model.id});
                    auto poolRules=CreateStage10805(test,catalog);
                    Check(test.ok && poolRules,"variable skill pool factory");
                    if (!poolRules) return;
                    Events events;
                    auto& state=test.world;
                    auto& owner=state.battle.entities.front();
                    owner.exPoint=3;
                    poolRules->Begin(state,events);
                    Check(state.battle.hand.front().skillId==9910003 && state.mechanics.at("moxieLimits").at("ally-1")==7,
                          "only affordable ritual dealt below cap");
                    state.battle.hand.clear();
                    owner.exPoint=7;
                    poolRules->Begin(state,events);
                    Check(state.battle.hand.size()>=2 && state.battle.hand[1].skillId==9910004,
                          "two affordable rituals");
                    auto draft=state;
                    draft.battle.actPoint=2;
                    const re1999::Json play={{"operType",2},{"param1",1},{"toId","enemy-1"}};
                    bool rejected=false;
                    try { poolRules->Plan(draft,re1999::Json::array({play,play})); }
                    catch (const std::runtime_error& err) { rejected=std::string(err.what())=="INSUFFICIENT_MOXIE"; }
                    Check(rejected,"cannot double spend across different rituals");
                    poolRules->Resolve(state,{"ally-1",9910004,"enemy-1",true},0,events);
                    Check(owner.exPoint==1,"ritual spends its own cost");
                    catalog.characters.at(model.id).definition["battleRules"]=re1999::Json::parse(R"([
                      {"on":"entry","op":"tool","resource":"tool","turns":2},
                      {"on":"entry","op":"grant","buff":{"id":84,"typeId":85,"featureIds":[86],"group":84,"negative":false,"turns":2,"modifiers":{}}},
                      {"on":"buffAdded","when":{"eventTypeId":85,"status":{"featureId":86,"buffId":84,"layers":1}},"op":"resource","resource":"seen","amount":1,"cap":2},
                      {"on":"buffRemoved","when":{"eventBuff":84},"op":"resource","resource":"expired","amount":1,"cap":2},
                      {"on":"entry","op":"field","resource":"aura","turns":2},
                      {"on":"entry","op":"summon","resource":"pet","turns":1,"cast":9910001},
                      {"on":"objectTick","op":"resource","resource":"energy","amount":4,"cap":5,"when":{"eventResource":"tool"}},
                      {"on":"cast","skill":9910003,"op":"lock","scope":"team"},
                      {"on":"afterAction","op":"hpLoss","flat":40},
                      {"on":"afterAction","op":"heal","formula":{"missing":0.5}},
                      {"on":"exit","op":"resource","amount":1,"cap":2,"resource":"departed"},
                      {"on":"death","op":"resource","amount":1,"cap":2,"resource":"fallen"}
                    ])");
                    catalog.characters.at(model.id).definition["gauge"]={{"initial",7},{"label","test"},
                        {"rituals",re1999::Json::array({{{"skill",9910003},{"cost",2},{"threshold",7}}})}};
                    auto custom=BuildWorldFromContent(catalog,"stage.10805",{model.id});
                    auto ext=CreateStage10805(custom,catalog);
                    Check(ext!=nullptr,"extension factory");
                    if (!ext) return;
                    auto& scene=custom.world;
                    auto& who=scene.battle.entities.front();
                    who.exPoint=0;
                    ext->Begin(scene,events);
                    Check(scene.mechanics.at("charges").at("ally-1").at("seen")==1 &&
                        !scene.mechanics.at("charges").at("ally-1").contains("expired"),"status lifecycle events");
                    Check(scene.mechanics.at("objects").size()==3,"extension objects on entry");
                    scene.battle.actPoint=2;
                    auto preview=scene;
                    const auto chosen=ext->Plan(preview,re1999::Json::array({play}));
                    Check(chosen.canSubmit && chosen.locked.size()==scene.battle.hand.size()-1 && !chosen.locked.empty() &&
                        std::all_of(chosen.locked.begin(),chosen.locked.end(),[](bool value){return value;}) &&
                        !scene.mechanics.contains("cardLocks"),"preview locks remaining hand without mutating session");
                    ext->Resolve(scene,{"ally-1",9910003,"enemy-1",true},0,events);
                    Check(ext->Controlled(scene,{"ally-1",9910001}) && who.currentHp==who.maxHp-20 && who.exPoint==5,
                        "resolved lock and missing health recovery");
                    ++scene.battle.round;
                    ext->Begin(scene,events);
                    Check(scene.mechanics.at("objects").size()==2 && scene.reactions.size()==1 &&
                        scene.mechanics.at("charges").at("ally-1").at("energy")==4,"tool tick and summon expiry");
                    Check(scene.mechanics.at("charges").at("ally-1").at("expired")==1,"status expiry dispatched once");
                    auto leave=scene;
                    auto& live=leave.battle.entities.front();
                    live.inList=false;
                    ext->Depart(leave,live,events);
                    const auto& counters=leave.mechanics.at("charges").at("ally-1");
                    Check(counters.at("departed")==1 && !counters.contains("fallen") &&
                          events.back().at("reason")=="leave","living departure skips death");
                    who.dead=true;
                    who.inList=false;
                    ext->Depart(scene,who,events);
                    Check(scene.mechanics.at("charges").at("ally-1").at("departed")==1 &&
                          events.back().at("reason")=="death","death dispatches exit");
                    Check(scene.mechanics.at("charges").at("ally-1").at("fallen")==1,"departure trigger");
                    catalog.characters.erase(model.id);
                }
                for (auto id:{"character.3030","character.3024"})
                {
                    auto& stats=catalog.characters.at(id).stats;
                    stats["attack"]=1000; stats["crit"]=1000; stats["critDmg"]=1500; stats["technic"]=0;
                }
                catalog.characters.at("character.3030").definition["battleRules"]=re1999::Json::parse(R"([
                  {"on":"cast","op":"heal","skill":30300121,"target":"team","basis":"attack","rate":0.8}])");
                catalog.characters.at("character.3024").definition["battleRules"]=re1999::Json::parse(R"([
                  {"on":"cast","op":"heal","skill":30240121,"target":"team","basis":"targetMissing","rate":0.25}])");
                catalog.characters.at("character.3125").definition["battleRules"].push_back(
                    {{"on","afterPayment"},{"op","hpLoss"},{"skill",31250111},{"target","self"},{"basis","targetHp"},{"rate",.1},{"reason","skill"}});
                auto sample=BuildWorldFromContent(catalog,"stage.10805",{"character.3030","character.3024","character.3125"});
                auto adapter=CreateStage10805(sample,catalog);
                Check(adapter!=nullptr,"support: factory");
                if (!adapter) return;
                auto& w=sample.world;
                Events events;
                adapter->Begin(w,events);
                auto& target=w.battle.entities.at(0);
                target.currentHp=1000; target.maxHp=5000;
                adapter->Resolve(w,{"ally-1",30300121,"ally-1",false},0,events);
                Check(target.currentHp==2200,"support: full critical healing factor");
                Check(events.back().at("critical")==true && events.back().at("excess")==1200,
                      "support: overheal recorded");
                adapter->Resolve(w,{"ally-2",30240121,"ally-2",false},0,events);
                Check(target.currentHp==2900 && events.back().at("critical")==false,
                      "support: missing hp cannot crit");
                w.mechanics["timed"].push_back({{"target","ally-1"},{"id",5112},{"left",2}});
                adapter->Resolve(w,{"ally-1",30300121,"ally-1",false},0,events);
                Check(target.currentHp==3500,"support: severe wound");
                auto& berry=w.battle.entities.at(2);
                berry.currentHp=21000; berry.maxHp=21000;
                w.mechanics["hp"]["ally-3"]=21000.0;
                adapter->Resolve(w,{"ally-3",31250111,"enemy-1",false},0,events);
                Check(w.mechanics.value("bloodRemainder",-1.0)==2100,"blood: self cost counts 100 percent");
                w.mechanics["hp"]["ally-1"]=3000.0;
                w.battle.entities.at(3).exPoint=5;
                w.mechanics["timed"].push_back({{"target","ally-1"},{"id",30209000},{"modifiers",{{"taken",10.0}}},{"left",1}});
                adapter->Resolve(w,{"enemy-1",222000311,"ally-1",false},0,events);
                Check(w.mechanics.value("bloodEarned",0)==1 && w.mechanics.value("bloodRemainder",-1.0)==0,
                      "blood: 2100 self plus 30 percent of actual 3000, no overkill");

                {
                    auto healing=sample.world;
                    healing.battle.entities.front().dead=false;
                    healing.mechanics["hp"]["ally-1"]=100.0;
                    healing.mechanics["timed"]=nlohmann::json::array();
                    healing.mechanics["attributes"]["ally-1"]={{"healing",.5},{"healingReceived",-.5}};
                    adapter->Resolve(healing,{"ally-1",30300121,"ally-1",false},0,events);
                    Check(healing.mechanics["hp"]["ally-1"]==1000,"attributes: healing zones multiply");
                }
                if (catalog.characters.contains("character.3127") &&
                    catalog.characters.at("character.3127").battleLogicStatus=="partial" &&
                    !catalog.characters.at("character.3127").definition.at("battleRules").empty())
                {
                    auto shielded=BuildWorldFromContent(catalog,"stage.10805",{"character.3127"});
                    auto shieldRules=CreateStage10805(shielded,catalog);
                    Check(bool(shieldRules),"attributes: shield factory");
                    if (!shieldRules) return;
                    auto& arena=shielded.world;
                    Events log;
                    shieldRules->Initialize(arena,log);
                    const auto shieldLeft=[&]() {
                        for (const auto& mark:arena.mechanics.at("timed"))
                            if (mark.at("id")==31270501) return mark.at("left").get<int>();
                        return -1;
                    };
                    const auto firstEvents=log.size();
                    shieldRules->Initialize(arena,log);
                    Check(arena.initialized && firstEvents==log.size() && shieldLeft()==4 &&
                          arena.battle.entities.front().shieldValue>0,"initial shield precedes round one and fires once");
                    shieldRules->Begin(arena,log);
                    Check(shieldLeft()==3,"entry shield ticks at first round start");
                    auto& medic=arena.battle.entities.front();
                    Check(medic.shieldValue>0 && mechanics::Buffs::Has(arena,medic,"ControlImmune"),"medic entry shield and immunity");
                    for (int attempt=0;attempt<2;++attempt)
                        mechanics::Buffs::Apply({arena,log},{"enemy-1",900},medic,{{"id",900},{"group",900},{"turns",1},
                            {"category","control"},{"negative",true},{"featureTypes",{"Dizzy"}},{"modifiers",re1999::Json::object()}});
                    Check(mechanics::Buffs::Has(arena,medic,"Dizzy") && !mechanics::Buffs::Has(arena,medic,"ControlImmune"),"single immunity spent");
                    mechanics::Buffs::Dispel({arena,log},medic.entityId,{"control"},"ally-1");
                    medic.exPoint=5;
                    for(int j=0;j<4;++j) mechanics::Moxie::Gain(arena,medic,5);
                    medic.exPoint=0;
                    mechanics::Moxie::Restore({arena,log},medic,5);
                    Check(medic.exPoint==2,"moxie overflow capped");
                    arena.mechanics["attributes"]["ally-1"]={{"shield",.5},{"shieldReceived",.25},{"periodic",.5}};
                    shieldRules->Resolve(arena,{"ally-1",31270121,"ally-1",false,{{"extraAction",true}}},0,log);
                    const auto atk=catalog.characters.at("character.3127").stats.at("attack").get<double>();
                    Check(arena.battle.entities.front().shieldValue==static_cast<std::int64_t>(atk*1.5+atk*1.5*1.5*1.25),
                          "attributes: outgoing and received shield");
                    auto reacted=arena;
                    reacted.mechanics["actionArea"]=re1999::Json::object();
                    mechanics::Recipes renamed;
                    renamed.Bind("character.9900",{{{"on","teamAttacked"},{"op","react"},{"passive",91},{"cast",701},
                        {"spend","supply"},{"requireSpend",true}}},{91});
                    auto& model=reacted.battle.entities.front();
                    model.characterId="character.9900";
                    reacted.mechanics["charges"][model.entityId]["supply"]=1;
                    for(int j=0;j<2;++j) renamed.Run("teamAttacked",{reacted,log},model,{"enemy-1",1});
                    Check(reacted.reactions.size()==1 && reacted.reactions.front().skill==701,"rule reused under different character, passive, skill and charge IDs");
                    arena.mechanics["halo"]["enemy-1"]={{"source","ally-1"},{"attack",100},{"layers",2}};
                    auto& victim=mechanics::Unit(arena,"enemy-1");
                    mechanics::LayeredDot::Apply(arena,{"ally-1",901},victim,200,2,true);
                    shieldRules->End(arena,log);
                    const auto& residual=arena.mechanics.at("halo").at("enemy-1");
                    Check(residual.at("layers")==2 && residual.at("sources").size()==1 &&
                          residual.at("sources").front().at("attack")==100,"decay keeps oldest source snapshot");
                    Check(std::any_of(log.begin(),log.end(),[](const auto& ev){
                        return ev.value("periodic",false) && ev.value("skill",0)==901 && ev.value("rawAmount",0.0)==24;
                    }),"separate periodic snapshots");
                    bool tick=false;
                    for (const auto& event:log)
                        if (event.value("periodic",false) && event.contains("rawAmount") && event.at("rawAmount")==12) tick=true;
                    Check(tick,"attributes: periodic multiplier and snapshot");
                }
                for (const bool reverse:{false,true})
                {
                    auto copy=catalog;
                    auto& a=copy.characters.at("character.3030").definition;
                    auto& b=copy.characters.at("character.3024").definition;
                    a["passives"]={91};
                    b["passives"]={92};
                    a["battleRules"]=re1999::Json::array({{{"on","entry"},{"op","provider"},{"passive",91},{"mode","blood"}}});
                    b["battleRules"]=re1999::Json::array({{{"on","entry"},{"op","provider"},{"passive",92},{"mode","glow"}}});
                    std::vector<std::string> party{"character.3030","character.3024"};
                    if (reverse) std::reverse(party.begin(),party.end());
                    auto encounter=BuildWorldFromContent(copy,"stage.10805",party);
                    auto entryRules=CreateStage10805(encounter,copy);
                    auto& entryWorld=encounter.world;
                    std::reverse(entryWorld.battle.entities.begin(),entryWorld.battle.entities.end());
                    Events trace;
                    entryRules->Initialize(entryWorld,trace);
                    auto& m=entryWorld.mechanics;
                    Check(m.at("entryOrder")==re1999::Json::array({"enemy-1","enemy-2","enemy-3","ally-1","ally-2"}),
                          "enemy then ally slot order independent of storage order");
                    Check(m.at("mode")==std::string(reverse?"glow":"blood") &&
                          m.at("moduleConflicts").at(0).at("actor")=="ally-2","slot one wins both ways");
                    mechanics::Unit(entryWorld,"ally-1").dead=true;
                    mechanics::RefreshSources(entryWorld,trace,{});
                    Check(m.at("mode")==std::string(reverse?"glow":"blood") && m.at("moduleConflicts").size()==1,
                          "provider death keeps accepted modules without retrying the loser");
                }
                // Synthetic passive sets isolate the trigger from the character and card.
                for (int passive:{0,31200142,31270141,31550140,31080141,31410141})
                {
                    catalog.characters.at("character.3125").definition["passives"]=nlohmann::json::array();
                    catalog.characters.at("character.3030").definition["passives"]=nlohmann::json::array({passive});
                    catalog.characters.at("character.3024").definition["passives"]=nlohmann::json::array({passive});
                    catalog.characters.at("character.3030").definition["battleRules"]=re1999::Json::array({
                        {{"on","entry"},{"op","provider"},{"mode","glow"},{"passive",31270141}},
                        {{"on","entry"},{"op","provider"},{"mode","eye"},{"entryAmount",4},{"passive",31550140}},
                        {{"on","entry"},{"op","provider"},{"mode","blood"},{"passive",31200142}},
                        {{"on","entry"},{"op","provider"},{"mode","inspiration"},{"passive",31080141},{"entryAmount",3}},
                        {{"on","entry"},{"op","provider"},{"mode","inspiration"},{"passive",31410141},{"noteLimit",8}}});
                    catalog.characters.at("character.3024").definition["battleRules"]=
                        catalog.characters.at("character.3030").definition.at("battleRules");
                    auto gated=BuildWorldFromContent(catalog,"stage.10805",{"character.3030","character.3024","character.3125"});
                    auto gatedRules=CreateStage10805(gated,catalog);
                    auto& state=gated.world;
                    auto& m=state.mechanics;
                    Events log;
                    m["pool"]=1;
                    gatedRules->Begin(state,log);
                    const bool enabled=passive==31080141 || passive==31410141;
                    Check(m.value("inspire",false)==enabled,"resource: inspiration provider");
                    Check(m.value("mode","")==std::string(passive==31200142?"blood":passive==31270141?"glow":
                          passive==31550140?"eye":""),"resource: only registered passives enable team counters");
                    Check(m.value("noteLimit",0)==(passive==31410141?8:5),"resource: card cap");
                    int assigned=0;
                    for (const auto& card:state.battle.hand) assigned+=card.energy;
                    Check(assigned==(passive==31080141?7:enabled?1:0),"resource: gated distribution");
                    auto& payer=state.battle.entities.at(2);
                    payer.maxHp=payer.currentHp=21000;
                    Action cost{"ally-3",31250111,"enemy-1",false};
                    cost.payload["inspiration"]=1;
                    gatedRules->Resolve(state,cost,0,log);
                    Check(m.value("bloodRemainder",0.0)==(passive==31200142?2100:0),"resource: two sources count once");
                    Check(m.value("used",0)==(enabled?1:0),"resource: reject notes without source");
                    if (enabled) {
                        auto probe=state;
                        Events sampleEvents;
                        gatedRules->IndependentDamage(probe,sampleEvents,{"enemy-1","mental",123.5,2.0,987});
                        bool foundIndependent=false;
                        for (const auto& ev:sampleEvents) if (ev.value("type","")=="damage" && ev.value("skill",0)==987) {
                            foundIndependent=ev.value("unattributed",false) && ev.at("source")=="" &&
                                ev.at("calculation").at("baseDamage")==123.5 && ev.at("calculation").at("rate")==2;
                        }
                        Check(foundIndependent,"independent: direct base and no actor");
                        double totalPanel=0;
                        for (const auto* id:{"ally-1","ally-2","ally-3"}) {
                            auto solo=state;
                            for (auto& u:solo.battle.entities)
                                if (u.team=="ally" && u.entityId!=id) u.inList=false;
                            Events one;
                            gatedRules->AfterAllies(solo,one);
                            for (const auto& ev:one)
                                if (ev.value("type","")=="improvised")
                                    totalPanel+=ev.at("averagePanel").at("attack").get<double>();
                        }
                        for (int points:{1,3,6,12,20}) {
                            auto copy=state;
                            copy.mechanics["used"]=points;
                            Events notes;
                            gatedRules->AfterAllies(copy,notes);
                            int hits=0;
                            double attack=0;
                            for (const auto& ev:notes) {
                                if (ev.value("type","")=="improvised") attack=ev.at("averagePanel").at("attack").get<double>();
                                if (ev.value("type","")!="damage" || ev.value("kind","")!="primary") continue;
                                ++hits;
                                Check(attack>0 && std::abs(attack-totalPanel/3)<1e-7 && ev.at("calculation").at("attack")==attack &&
                                      ev.at("calculation").at("rate")==2.0+.15*points,"improvised: panel and per hit rate");
                            }
                            Check(hits==(points==1?1:points==3?2:points==6?3:points==12?4:6),"improvised: tiers");
                        }
                    }
                    const auto mode=m.at("mode").get<std::string>();
                    if (enabled) m["pool"]=2;
                    if (mode=="glow") m["glow"]=10;
                    state.battle.entities.at(0).dead=true;
                    state.battle.entities.at(1).inList=false;
                    const auto before=log.size();
                    gatedRules->AfterAllies(state,log);
                    bool improvised=false;
                    for (auto i=before;i<log.size();++i)
                        if (log[i].value("type","")=="improvised") improvised=true;
                    Check(improvised==enabled && m.at("mode")==mode && m.at("inspire")==enabled,
                          "resource: death and withdrawal keep unlocked team effects");
                    gatedRules->End(state,log);
                    state.battle.round=2;
                    gatedRules->Begin(state,log);
                    int nextNotes=0;
                    for (const auto& card:state.battle.hand) nextNotes+=card.energy;
                    Check(m.at("mode")==mode && m.at("inspire")==enabled && nextNotes==(enabled?2:0),
                          "resource: activation and pending notes survive round boundary");
                    if (mode=="eye") Check(m.at("eye")==8,"resource: retain eye without regrant");
                    if (mode=="glow") Check(m.at("glow")==5,"resource: glow still decays");
                    if (mode=="blood")
                    {
                        gatedRules->Resolve(state,cost,0,log);
                        Check(m.at("bloodEarned")==1 && m.at("bloodRemainder")==990,
                              "resource: surviving ally still contributes blood");
                    }
                }
            }
            for (unsigned seed=0; seed<12; ++seed)
            {
                auto scenario = world;
                if (seed == 11)
                {
                    scenario.limit = 8;
                    for (auto& u : scenario.battle.entities)
                        if (u.team == "ally") { u.maxHp = 999999; u.currentHp = 999999; u.exPoint = 5; }
                }
                LocalMatch sim("r90", scenario, seed);
                for (int i=0; i<240 && sim.State().phase!=Phase::Finished; ++i)
                {
                    const auto& frame = sim.State();
                    std::optional<re1999::Json> ops;
                    if (frame.phase == Phase::Select)
                    {
                        const auto& b = frame.world.battle;
                        if (i==1)
                        {
                            Check(frame.enemies.size()==3 && b.hand.size()==4 && (seed==11 ? b.hand.front().skillId==30660131 : (b.hand[0].skillId==b.hand[2].skillId && b.hand[0].skillId!=b.hand[1].skillId)), "stage: opening");
                            Check(sim.Advance(*rules,"r90",frame.revision,re1999::Json::array()).error=="AP_REMAINING", "stage: no pass");
                        }
                        if (b.hand.empty()) break;
                        std::string target;
                        for (const auto& u:b.entities)
                            if (u.team=="enemy" && u.inList && !u.dead && u.listType=="normal") target=u.entityId;
                        if (b.hand.front().skillId==30660131) target="ally-1";
                        ops=re1999::Json::array({{{"operType",2},{"param1",1},{"toId",target}}});
                        Check(sim.Preview(*rules,*ops).canSubmit, "stage: preview");
                    }
                    auto result=sim.Advance(*rules,"r90",frame.revision,ops);
                    if (!result.ok) { std::cerr << result.error << "\n"; break; }
                }
                Check(sim.State().phase==Phase::Finished,"stage: reaches end");
                if (seed == 11) Check(sim.State().reason=="round-limit", "stage: extended fixture");
            }
        }
        Check(world.battle.stageId == "stage.10805" && world.battle.round == 1 &&
                  world.battle.maxRound == 20 && world.limit == 20,
              "local world: stage id, round and effective limit");
        Check(world.allyCapacity == 3 && world.enemyCapacity == 3,
              "local world: on-field capacities use playerMax/monsterMax");
        Check(world.battle.entities.size() == 6,
              "local world: one ally plus all five configured enemy slots");
        const auto find = [&world](const std::string& id) -> const re1999::battle::EntityRuntime* {
            for (const auto& unit : world.battle.entities)
            {
                if (unit.entityId == id)
                {
                    return &unit;
                }
            }
            return nullptr;
        };
        const auto* ally = find("ally-1");
        const auto* enemy1 = find("enemy-1");
        const auto* enemy3 = find("enemy-3");
        const auto* enemy4 = find("enemy-4");
        const auto* enemy5 = find("enemy-5");
        Check(ally != nullptr && ally->team == "ally" && ally->listType == "normal" &&
                  !ally->isSub && ally->inList && ally->position == 1 && ally->maxHp == 5045 &&
                  ally->currentHp == 5045,
              "local world: ally-1 is active with formal stats");
        Check(enemy1 != nullptr && enemy1->team == "enemy" && enemy1->listType == "normal" &&
                  enemy1->position == 1 && enemy1->maxHp == 11654,
              "local world: enemy-1 is active with formal stats");
        Check(enemy3 != nullptr && enemy3->listType == "normal" && enemy3->position == 3,
              "local world: enemy-3 occupies the third field slot");
        Check(enemy4 != nullptr && enemy4->listType == "sub" && enemy4->isSub &&
                  enemy4->inList && enemy4->position == 0 &&
                  enemy5 != nullptr && enemy5->listType == "sub" && enemy5->isSub &&
                  enemy5->inList && enemy5->position == 0,
              "local world: enemy-4/enemy-5 remain inList reserves with position 0");
        const auto* normalSkill = real.cards.Find(30660111);
        const auto* allyUltimate = real.cards.Find(30660131);
        const auto* enemySkill = real.cards.Find(222000311);
        const auto* enemyUltimate = real.cards.Find(222000331);
        Check(normalSkill != nullptr && !normalSkill->isBigSkill &&
                  allyUltimate != nullptr && allyUltimate->isBigSkill &&
                  enemySkill != nullptr && !enemySkill->isBigSkill &&
                  enemyUltimate != nullptr && enemyUltimate->isBigSkill,
              "local world: card rule table covers both teams and preserves isBigSkill");
    }

    for (const auto& [party, expected] : std::vector<std::pair<std::vector<std::string>, std::string>>{
             {{}, "EMPTY_PARTY"},
             {{"character.37", "character.37"}, "DUPLICATE_PARTY_MEMBER"},
             {{"enemy.180201"}, "INVALID_PARTY_MEMBER"},
             {{"character.37", "character.37", "character.37", "character.37", "character.37"},
              "PARTY_TOO_LARGE"},
         })
    {
        const auto invalid = re1999::battle::local::BuildWorldFromContent(
            engine.Content(), "stage.10805", party);
        Check(!invalid.ok && invalid.code == expected, "local world rejects " + expected);
    }
    const auto missingStage = re1999::battle::local::BuildWorldFromContent(
        engine.Content(), "stage.99999", {"character.37"});
    Check(!missingStage.ok && missingStage.code == "STAGE_NOT_FOUND",
          "local world rejects missing stage");

    auto synthetic = re1999::ContentCatalog{};
    re1999::StageDef stage;
    stage.id = "stage.synthetic";
    stage.name = "Synthetic";
    stage.maxRound = 10;
    stage.playerMax = 3;
    stage.monsterMax = 3;
    stage.roleNum = 4;
    for (std::int64_t slot = 1; slot <= 5; ++slot)
    {
        stage.enemySlots.push_back({slot, 1000 + slot, "enemy.synthetic"});
    }
    synthetic.stages.emplace(stage.id, stage);
    const auto addCharacter = [&synthetic](const std::string& id, const std::string& team,
                                            std::int64_t hp, std::int64_t career) {
        re1999::CharacterDef character;
        character.id = id;
        character.name = id;
        character.team = team;
        character.stats = re1999::Json{{"maxHp", hp}};
        character.definition = re1999::Json{{"identity", {{"career", career}}}};
        synthetic.characters.emplace(id, std::move(character));
    };
    addCharacter("ally.a", "ally", 100, 1);
    addCharacter("ally.b", "ally", 200, 2);
    addCharacter("ally.c", "ally", 300, 3);
    addCharacter("ally.d", "ally", 400, 4);
    addCharacter("enemy.synthetic", "enemy", 900, 5);

    const auto four = re1999::battle::local::BuildWorldFromContent(
        synthetic, "stage.synthetic", {"ally.a", "ally.b", "ally.c", "ally.d"});
    Check(four.ok && four.world.battle.entities.size() == 9, "local world: four-member roster + five enemies");
    if (four.ok)
    {
        const auto& units = four.world.battle.entities;
        Check(units.size() == 9 && units[0].position == 1 && units[2].position == 3 &&
                  units[2].listType == "normal" &&
                  units[3].entityId == "ally-4" && units[3].position == 0 &&
                  units[3].isSub && units[3].listType == "sub" && units[3].inList &&
                  units[4].listType == "normal" && units[4].position == 1 &&
                  units[8].listType == "sub" && units[8].isSub && units[8].position == 0,
              "local world: roleNum-bounded allies use field slots then reserve; enemy slots preserve order");
        bool sessionOk = true;
        try
        {
            re1999::battle::local::Session session(std::move(four.world), 7);
            Check(session.State().phase == re1999::battle::local::Phase::Start,
                  "local world: four-member roster passes Session validation");
        }
        catch (...)
        {
            sessionOk = false;
        }
        Check(sessionOk, "local world: Session accepts 3 field + 1 ally reserve");
    }
    const auto three = re1999::battle::local::BuildWorldFromContent(
        synthetic, "stage.synthetic", {"ally.a", "ally.b", "ally.c"});
    Check(three.ok && three.world.battle.entities.size() == 8 &&
              three.world.battle.entities[0].listType == "normal" &&
              three.world.battle.entities[2].listType == "normal",
          "local world: smaller-than-roleNum party has no reserve");

    auto badStats = synthetic;
    badStats.characters.at("ally.d").stats["maxHp"] = 0;
    const auto invalidStats = re1999::battle::local::BuildWorldFromContent(
        badStats, "stage.synthetic", {"ally.a", "ally.b", "ally.c", "ally.d"});
    Check(!invalidStats.ok && invalidStats.code == "INVALID_CHARACTER_STATS",
          "local world rejects non-positive stats.maxHp");

    const re1999::Json preview = re1999::Json::parse(R"json({
        "stage": {"id": "stage.synthetic"},
        "party": [
            {"entityId": "ally-1", "characterId": "ally.a", "team": "ally", "maxHp": 100},
            {"entityId": "ally-2", "characterId": "ally.b", "team": "ally", "maxHp": 200},
            {"entityId": "ally-3", "characterId": "ally.c", "team": "ally", "maxHp": 300},
            {"entityId": "ally-4", "characterId": "ally.d", "team": "ally", "maxHp": 400, "reserve": true}
        ],
        "enemies": [
            {"entityId": "enemy-1", "characterId": "enemy.synthetic", "team": "enemy", "maxHp": 900,
             "frontlinePreview": true}
        ]
    })json");
    const auto replayInitial = re1999::battle::BattleRuntimeFromPreview(preview);
    Check(replayInitial.entities.size() == 4 &&
              replayInitial.entities.at(3).entityId == "enemy-1",
          "replay preview path ignores reserve actors and keeps old on-field semantics");
}

void TestBattleStatistics()
{
    using namespace re1999::battle;
    using namespace re1999::battle::local;

    BattleStatistics stats("match-1");
    stats.RegisterEntities({"A", "E", "S"});
    Events events;
    Amount{Amount::Kind::Damage, "S", "A", "mental", 100, 30, 20}.Emit(events);
    Amount{Amount::Kind::Healing, "A", "A", "", 80, 0, 70}.Emit(events);
    Result first;
    first.ok = true;
    first.events = events;
    Check(stats.Apply("match-1", 2, first), "statistics accepts committed Result");
    const auto& rows = stats.Rows();
    Check(rows.at("S").damageDealt == 100 && rows.at("S").damageDealtAbsorbed == 30 &&
              rows.at("S").damageDealtExcess == 20 &&
              rows.at("S").damageDealtByCategory.at("mental") == 100,
          "statistics sums damage dealt, absorbed, excess and category from gross once");
    Check(rows.at("A").damageTaken == 50 && rows.at("A").damageTakenAbsorbed == 30 &&
              rows.at("A").damageTakenExcess == 20 &&
              rows.at("A").healingDone == 80 && rows.at("A").healingDoneExcess == 70,
          "statistics sums damage taken and healing done including shield/overheal");
    Check(rows.at("E").damageDealt == 0 && rows.at("E").damageTaken == 0 &&
              rows.at("E").healingDone == 0,
          "registered zero rows are retained");

    const auto afterFirst = stats.ToJson();
    Check(stats.Apply("match-1", 2, first) && stats.ToJson() == afterFirst,
          "statistics ignores duplicate match/revision/event index");
    Result failed;
    failed.ok = false;
    failed.error = "UNSUPPORTED_SKILL";
    failed.events = events;
    Check(!stats.Apply("match-1", 3, failed) && stats.ToJson() == afterFirst,
          "statistics ignores failed Result events");
    Check(!stats.Apply("match-2", 3, first) && stats.ToJson() == afterFirst,
          "statistics rejects mismatched match without mixing rows");

    Events more;
    Amount{Amount::Kind::Damage, "S", "A", "mental", 50, 0, 0}.Emit(more);
    Result second;
    second.ok = true;
    second.events = more;
    Check(stats.Apply("match-1", 3, second) && stats.Rows().at("S").damageDealt == 150 &&
              stats.Rows().at("S").damageDealtByCategory.at("mental") == 150 &&
              stats.Rows().at("A").damageTaken == 100,
          "statistics accumulates a later revision");

    Events unknown;
    Amount{Amount::Kind::Damage, "E", "S", "", 7, 0, 0}.Emit(unknown);
    Result third;
    third.ok = true;
    third.events = unknown;
    Check(stats.Apply("match-1", 4, third) &&
              stats.Rows().at("E").damageDealtByCategory.at("unknown") == 7,
          "statistics keeps unknown damage category separate");
    const auto doc = stats.ToJson();
    Check(doc.value("matchId", "") == "match-1" && doc.at("rows").size() == 3 &&
              doc.at("rows").at(0).contains("damageDealtByCategory"),
          "statistics JSON is deterministic with match id and rows");

    stats.Reset("match-2");
    Check(stats.Rows().empty() && !stats.Apply("match-1", 2, first),
          "statistics reset clears rows/dedup and old match cannot repopulate");

    BattleStatistics strict("match-3");
    strict.RegisterEntities({"A", "S"});
    Result malformed;
    malformed.ok = true;
    malformed.events = Json::array(
        {Json{{"type", "damage"}, {"source", "S"}, {"recipient", "A"}, {"category", "mental"},
              {"gross", 10}, {"absorbed", 0}, {"excess", 0}},
         Json{{"type", "damage"}, {"source", "S"}, {"recipient", "A"}, {"category", "mental"},
              {"gross", -1}, {"absorbed", 0}, {"excess", 0}}});
    bool threw = false;
    try
    {
        (void)strict.Apply("match-3", 1, malformed);
    }
    catch (const std::exception&)
    {
        threw = true;
    }
    Check(threw && strict.Rows().at("A").damageTaken == 0 &&
              strict.Rows().at("S").damageDealt == 0,
          "statistics rejects malformed batch atomically");

    Result anonymous;
    anonymous.ok=true;
    anonymous.events=Json::array({Json{{"type","damage"},{"source",""},{"unattributed",true},
        {"recipient","A"},{"category","mental"},{"gross",100},{"absorbed",30},{"excess",10}}});
    (void)strict.Apply("match-3",2,anonymous);
    Check(strict.Rows().at("A").damageTaken==60 && strict.Rows().at("S").damageDealt==0 &&
          strict.Rows().size()==2,"unattributed damage counts recipient only");

    BattleStatistics alliesOnly("match-4");
    alliesOnly.RegisterEntities({"A", "B"});
    Events mixed;
    Amount{Amount::Kind::Damage, "E", "A", "mental", 40, 0, 0}.Emit(mixed);
    Amount{Amount::Kind::Damage, "A", "E", "mental", 30, 0, 0}.Emit(mixed);
    Amount{Amount::Kind::Damage, "A", "B", "reality", 5, 0, 0}.Emit(mixed);
    Amount{Amount::Kind::Healing, "A", "A", "", 20, 0, 0}.Emit(mixed);
    Amount{Amount::Kind::Healing, "E", "E", "", 10, 0, 0}.Emit(mixed);
    mixed.push_back({{"type","hpLoss"},{"source","A"},{"target","A"},{"amount",3.75}});
    Amount{Amount::Kind::Damage,"A","B","stableGenesis",11,0,2}.Emit(mixed);
    mixed.back()["rawLoss"]=9.5;
    Result mixedResult;
    mixedResult.ok = true;
    mixedResult.events = mixed;
    Check(alliesOnly.Apply("match-4", 1, mixedResult),
          "statistics accepts mixed-side events when only allies are registered");
    const auto& allyRows = alliesOnly.Rows();
    Check(allyRows.size() == 2 && allyRows.contains("A") && allyRows.contains("B") &&
              !allyRows.contains("E") && !allyRows.contains("S"),
          "unregistered enemies never get statistics rows");
    Check(allyRows.at("A").damageDealt == 46 && allyRows.at("A").damageTaken == 43.75 &&
              allyRows.at("A").healingDone == 20 && allyRows.at("B").damageTaken == 14.5,
          "enemy actions count only on the tracked ally side; enemy self-healing is ignored");
}

void TestInterfaceArtRequirements()
{
    const auto tempRoot = std::filesystem::temp_directory_path() / "re1999-interface-art-required-test";
    std::error_code error;
    std::filesystem::remove_all(tempRoot, error);
    std::filesystem::create_directories(tempRoot / "resources", error);
    std::filesystem::create_directories(tempRoot / "data" / "characters", error);
    {
        std::ofstream out(tempRoot / "resources" / "installed-packs.json", std::ios::binary);
        out << R"json({"format":"re1999-resource-index","schemaVersion":"0.1","packs":[]})json";
    }
    {
        std::ofstream out(tempRoot / "data" / "characters" / "bad_character.json", std::ios::binary);
        out << R"json({
          "format":"re1999-character","schemaVersion":"0.1","kind":"character",
          "id":"character.bad","name":"Bad","team":"ally","numericId":1,
          "stats":{"maxHp":1}
        })json";
    }
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    const bool loaded = engine.Load(tempRoot, diagnostics);
    bool sawMissingArt = false;
    for (const auto& item : diagnostics.Items())
    {
        if (item.code == "INTERFACE_ART_MISSING")
        {
            sawMissingArt = true;
        }
    }
    Check(!loaded && sawMissingArt, "engine rejects character interface without art.resources");

    std::filesystem::create_directories(tempRoot / "resources" / "interfaces" / "test" / "files", error);
    {
        std::ofstream out(tempRoot / "resources" / "interfaces" / "test" / "files" / "x.bin", std::ios::binary);
        out << "1234";
    }
    re1999::Json badResources = {
        {"root", "interfaces/test"},
        {"files", re1999::Json::array({re1999::Json{{"path", "files/x.bin"},
                                                    {"bytes", 4},
                                                    {"sha256", std::string(64, '0')}}})},
        {"assets", re1999::Json::array({re1999::Json{{"id", "test.image"},
                                                      {"type", "image"},
                                                      {"usage", "other"},
                                                      {"path", "files/x.bin"}}})},
    };
    re1999::ResourceRegistry registry;
    re1999::Diagnostics hashDiagnostics;
    const bool hashAccepted = registry.AddInterfaceResources(
        badResources, tempRoot / "resources", "test.interface", "test", hashDiagnostics);
    bool sawHashError = false;
    for (const auto& item : hashDiagnostics.Items())
    {
        if (item.code == "INTERFACE_ART_FILE_HASH")
        {
            sawHashError = true;
        }
    }
    Check(!hashAccepted && sawHashError, "interface art loader rejects SHA-256 mismatch");

    re1999::Json goodResources = badResources;
    goodResources["files"][0]["sha256"] =
        "03ac674216f3e15c761ee1a5e255f067953623c8b388b4459e13f978d7c846f4";
    re1999::Diagnostics firstDiagnostics;
    const bool firstAccepted = registry.AddInterfaceResources(
        goodResources, tempRoot / "resources", "test.interface", "test", firstDiagnostics);
    Check(firstAccepted, "interface art loader accepts a valid interface root");
    re1999::Json secondResources = goodResources;
    secondResources["assets"][0]["id"] = "test.image.second";
    re1999::Diagnostics conflictDiagnostics;
    const bool conflictAccepted = registry.AddInterfaceResources(
        secondResources, tempRoot / "resources", "test.interface.second", "test2", conflictDiagnostics);
    bool sawRootConflict = false;
    for (const auto& item : conflictDiagnostics.Items())
    {
        if (item.code == "INTERFACE_ART_ROOT_CONFLICT")
        {
            sawRootConflict = true;
        }
    }
    Check(!conflictAccepted && sawRootConflict,
          "interface art loader rejects an art directory shared by two interfaces");
    std::filesystem::remove_all(tempRoot, error);
}

void TestClientCardRules(const std::filesystem::path& appRoot)
{
    using namespace re1999::battle;

    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        ++failures;
        return;
    }
    const auto& allyDef = engine.Content().characters.at("character.37").definition;
    const auto& enemyDef = engine.Content().characters.at("enemy.180201").definition;
    const CardRuleTable allyRules = CardRuleTableFromCharacterJson(allyDef);
    const CardRuleTable enemyRules = CardRuleTableFromCharacterJson(enemyDef);
    Check(!allyRules.Empty(), "ally rule table is filled from character JSON");
    Check(!enemyRules.Empty(), "enemy rule table is filled from character JSON");

    const auto expectSkill = [](const CardRuleTable& table, int id, int nextId, bool big, const std::string& label) {
        const SkillRuleInfo* info = table.Find(id);
        Check(info != nullptr, label + ": skill exists");
        if (info != nullptr)
        {
            CheckEqual(info->nextSkillId, nextId, label + ": nextSkillId");
            CheckEqual(info->isBigSkill, big, label + ": isBigSkill");
        }
    };
    expectSkill(allyRules, 30660111, 30660112, false, "37 三角正论 I");
    expectSkill(allyRules, 30660112, 30660113, false, "37 三角正论 II");
    expectSkill(allyRules, 30660113, 0, false, "37 三角正论 III");
    expectSkill(allyRules, 30660121, 30660122, false, "37 曲线映射 I");
    expectSkill(allyRules, 30660122, 30660123, false, "37 曲线映射 II");
    expectSkill(allyRules, 30660123, 0, false, "37 曲线映射 III");
    expectSkill(allyRules, 30660131, 0, true, "37 数与几何的王国 (unique)");
    expectSkill(enemyRules, 222000311, 222000312, false, "河盗 好斗本能 I");
    expectSkill(enemyRules, 222000312, 0, false, "河盗 好斗本能 II (max rank)");
    expectSkill(enemyRules, 222000321, 222000322, false, "河盗 开放创口 I");
    expectSkill(enemyRules, 222000322, 0, false, "河盗 开放创口 II (max rank)");
    expectSkill(enemyRules, 222000331, 0, true, "河盗 不安定情绪 (unique)");
    const SkillRuleInfo* unique37 = allyRules.Find(30660131);
    Check(unique37 != nullptr && unique37->bigSkillPoint == 5, "37 unique bigSkillPoint=5 from skill_effect config");

    const auto makeCard = [](const std::string& uid, int skillId, int cardType = 0) {
        CardState card;
        card.uid = uid;
        card.skillId = skillId;
        card.cardType = cardType;
        return card;
    };
    const std::string allyUid = "ally-1";
    const CostContext plain{};

    // ---- moveActCost / playActCost ------------------------------------------------
    {
        CardState active = makeCard(allyUid, 30660111);
        CheckEqual(MoveActCost(active), 1, "normal card move cost is 1");
        CheckEqual(PlayActCost(active, allyRules, plain), 1, "normal active card play cost is 1");
        CardState universal = makeCard("0", enum_value::kUniversalCard1);
        CheckEqual(MoveActCost(universal), 0, "universal card move cost is 0");
        Check(IsUniversalCard(enum_value::kUniversalCard2), "universal card id 30000002 recognised");
        Check(!IsUniversalCard(30660111), "normal skill is not universal");

        CardState unique = makeCard(allyUid, 30660131, enum_value::kCardTypeSkill3);
        CheckEqual(PlayActCost(unique, allyRules, plain), 0, "SKILL3 (unique) card play cost is 0");
        Check(!CanMoveCard(unique), "SKILL3 card cannot be moved");
        CardState bigAsNormalType = makeCard(allyUid, 30660131, enum_value::kCardTypeNone);
        CheckEqual(PlayActCost(bigAsNormalType, allyRules, plain), 1,
                   "big skill without SKILL3 cardType/extra/buff still costs 1 (no implicit free flag)");

        CardState extraFree = active;
        extraFree.extraInfos = {enum_value::kExtraNotUseActPoint};
        CheckEqual(PlayActCost(extraFree, allyRules, plain), 0, "NotUseActPoint extra makes play cost 0");
        CardState lorenz = active;
        lorenz.enchants = {enum_value::kEnchantLorenz};
        CheckEqual(PlayActCost(lorenz, allyRules, plain), 0, "Lorenz enchant makes play cost 0");

        CostContext skillFree{};
        skillFree.skillNoUseActPoint = true;
        CheckEqual(PlayActCost(active, allyRules, skillFree), 0, "SkillNoUseActPoint buff zeroes cost");
        CostContext smallFree{};
        smallFree.notBigSkillNoUseActPoint = true;
        CheckEqual(PlayActCost(active, allyRules, smallFree), 0, "small-skill buff zeroes small skill cost");
        CheckEqual(PlayActCost(bigAsNormalType, allyRules, smallFree), 1,
                   "small-skill buff does not zero big skill cost");
        CostContext bigFree{};
        bigFree.bigSkillNoUseActPoint = true;
        CheckEqual(PlayActCost(active, allyRules, bigFree), 1, "big-skill buff does not zero small skill cost");
        CheckEqual(PlayActCost(bigAsNormalType, allyRules, bigFree), 0,
                   "big-skill buff zeroes big skill cost");

        CardState specialNormal = makeCard(enum_value::kMySideId, 30660111, 0);
        CheckEqual(PlayActCost(specialNormal, allyRules, plain), 0,
                   "special MySide card without ROUGE_SP/USE_ACT_POINT costs 0");
        CardState specialUseAp = makeCard(enum_value::kMySideId, 30660111, enum_value::kCardTypeUseActPoint);
        CheckEqual(PlayActCost(specialUseAp, allyRules, plain), 1, "special USE_ACT_POINT card costs 1");
        CardState specialRouge = makeCard(enum_value::kEnemySideId, 30660111, enum_value::kCardTypeRougeSp);
        CheckEqual(PlayActCost(specialRouge, allyRules, plain), 1, "special ROUGE_SP card costs 1");
        Check(!CanMoveCard(specialNormal), "special side card cannot be moved");
        CardState unknown = makeCard(allyUid, 99999999);
        CheckEqual(PlayActCost(unknown, allyRules, smallFree), 1,
                   "unknown skill keeps cost 1 even when small-skill buff is set");
    }

    // ---- combine rules ------------------------------------------------------------
    {
        CardState a = makeCard(allyUid, 30660111);
        CardState b = makeCard(allyUid, 30660111);
        Check(CanCombineCards(a, b, allyRules), "two identical 37 rank-I cards combine");
        CardState other = makeCard(allyUid, 30660121);
        Check(!CanCombineCards(a, other, allyRules), "different skills do not combine");
        CardState otherOwner = makeCard("ally-2", 30660111);
        Check(!CanCombineCards(a, otherOwner, allyRules), "same skill on different owners does not combine");
        CardState rank3 = makeCard(allyUid, 30660113);
        Check(!CanCombineCards(rank3, rank3, allyRules), "37 rank-III max level does not combine");
        CardState unique = makeCard(allyUid, 30660131, enum_value::kCardTypeSkill3);
        Check(!CanCombineCards(unique, unique, allyRules), "SKILL3/unique cards do not combine");
        CardState frozenA = a;
        frozenA.enchants = {enum_value::kEnchantFrozen};
        Check(CanCombineCards(frozenA, b, allyRules), "Frozen enchant does not block combining (only Lorenz does)");
        CardState lorenzA = a;
        lorenzA.enchants = {enum_value::kEnchantLorenz};
        Check(!CanCombineCards(lorenzA, b, allyRules), "Lorenz enchant blocks combining");

        CardState enemyI = makeCard("enemy-1", 222000311);
        CardState enemyI2 = makeCard("enemy-1", 222000311);
        CardState enemyII = makeCard("enemy-1", 222000312);
        Check(CanCombineCards(enemyI, enemyI2, enemyRules), "enemy rank-I cards combine");
        Check(!CanCombineCards(enemyII, enemyII, enemyRules), "enemy rank-II is max and cannot combine");

        CardState target = makeCard(allyUid, 30660112);
        target.energy = 1;
        CardState consumed = makeCard(allyUid, 30660112);
        consumed.energy = 2;
        CombineCards(target, consumed, allyRules);
        CheckEqual(target.skillId, 30660113, "CombineCards upgrades skill id to next level");
        CheckEqual(target.energy, 3, "CombineCards adds consumed card energy");

        std::vector<CardState> hand = {
            makeCard(allyUid, 30660111), makeCard(allyUid, 30660111),
            makeCard(allyUid, 30660111), makeCard(allyUid, 30660111),
        };
        CombineAdjacentCards(hand, allyRules);
        CheckEqual(hand.size(), std::size_t{1}, "four rank-I cards collapse into one card");
        CheckEqual(hand.at(0).skillId, 30660113, "four rank-I cards upgrade to rank III");

        std::vector<CardState> mixed = {
            makeCard(allyUid, 30660111), makeCard(allyUid, 30660111),
            makeCard(allyUid, 30660121), makeCard(allyUid, 30660121),
            makeCard(allyUid, 30660131, enum_value::kCardTypeSkill3),
        };
        CombineAdjacentCards(mixed, allyRules);
        CheckEqual(mixed.size(), std::size_t{3}, "mixed hand combines adjacent pairs only");
        CheckEqual(mixed.at(0).skillId, 30660112, "mixed[0] upgraded to rank II");
        CheckEqual(mixed.at(1).skillId, 30660122, "mixed[1] upgraded to rank II");
        CheckEqual(mixed.at(2).skillId, 30660131, "unique card untouched by combining");

        std::vector<CardState> enemyHand = {
            makeCard("enemy-1", 222000311), makeCard("enemy-1", 222000311), makeCard("enemy-1", 222000311),
        };
        CombineAdjacentCards(enemyHand, enemyRules);
        CheckEqual(enemyHand.size(), std::size_t{2}, "enemy 3x rank-I leaves 2 cards (rank II is max)");
        CheckEqual(enemyHand.at(0).skillId, 222000312, "enemy first card upgraded to rank II");
        CheckEqual(enemyHand.at(1).skillId, 222000311, "enemy leftover card stays rank I");

        std::vector<CardState> empty;
        CombineAdjacentCards(empty, allyRules);
        Check(empty.empty(), "empty hand combine is a no-op");
    }

    // ---- canPlayCard / canMoveCard / allPlayCardCantUse ---------------------------
    {
        CardState normal = makeCard(allyUid, 30660111);
        Check(CanPlayCard(normal, 1, 3), "normal card is playable anywhere in hand");
        Check(CanMoveCard(normal), "normal card is movable");
        CardState notUse = normal;
        notUse.extraInfos = {enum_value::kExtraNotUse};
        Check(!CanPlayCard(notUse, 0, 3), "NotUse extra makes card unplayable");
        CardState notMove = normal;
        notMove.extraInfos = {enum_value::kExtraNotMove};
        Check(!CanMoveCard(notMove), "NotMove extra makes card immovable");
        Check(CanPlayCard(notMove, 0, 3), "NotMove extra does not affect playability");
        CardState frozen = normal;
        frozen.enchants = {enum_value::kEnchantFrozen};
        Check(!CanPlayCard(frozen, 0, 3), "Frozen card is unplayable");
        Check(!CanMoveCard(frozen), "Frozen card is immovable");
        CardState blockade = normal;
        blockade.enchants = {enum_value::kEnchantBlockade};
        Check(CanPlayCard(blockade, 0, 3), "Blockade card playable at first position");
        Check(!CanPlayCard(blockade, 1, 3), "Blockade card unplayable in the middle");
        Check(CanPlayCard(blockade, 2, 3), "Blockade card playable at last position");
        Check(CanMoveCard(blockade), "Blockade card remains movable");
        CardState unnamed = normal;
        unnamed.unnamedLocked = true;
        Check(!CanPlayCard(unnamed, 0, 3), "unnamed lock makes card unplayable");
        Check(CanMoveCard(unnamed), "unnamed lock does not affect canMoveCard");
        Check(AllPlayCardsCantUse({}), "allPlayCardCantUse(empty) is true (Lua loop returns true)");
        Check(AllPlayCardsCantUse({frozen, frozen}), "hand of frozen cards cannot be played");
        Check(!AllPlayCardsCantUse({frozen, normal}), "hand with one normal card is playable");
    }

    // ---- operation construction, wire serialization, and isCardOpEnd ---------------
    {
        CardState card = makeCard(allyUid, 30660111);
        const Operation move = MakeMoveCardOperation(3, 1, card);
        CheckEqual(move.operType, 1, "move op operType=MoveCard(1)");
        CheckEqual(move.costActPoint, 1, "move op local cost=1");
        const re1999::Json moveWire = SerializeOper(move);
        CheckEqual(moveWire.value("operType", 0), 1, "wire move operType");
        CheckEqual(moveWire.value("param1", 0), 3, "wire move param1=from");
        CheckEqual(moveWire.value("param2", 0), 1, "wire move param2=to");
        Check(!moveWire.contains("toId") && !moveWire.contains("param3") && !moveWire.contains("cardParam1"),
              "wire move op omits unset optional fields");
        Check(!moveWire.contains("costActPoint") && !moveWire.contains("skillId") &&
                  !moveWire.contains("belongToEntityId") && !moveWire.contains("cardData"),
              "wire move op does not send local-only fields");

        const Operation play = MakePlayCardOperation(1, "enemy-1", card, allyRules, plain);
        const re1999::Json playWire = SerializeOper(play);
        CheckEqual(playWire.value("operType", 0), 2, "wire play operType");
        CheckEqual(playWire.value("param1", 0), 1, "wire play param1=cardIndex");
        CheckEqual(playWire.value("toId", std::string()), std::string("enemy-1"), "wire play toId");
        Check(!playWire.contains("skillId") && !playWire.contains("costActPoint"),
              "wire play op does not send skillId/costActPoint");
        Operation rich = play;
        rich.param2 = 2;
        rich.param3 = 30660112;
        rich.cardParam1 = "30660111#ally-1";
        const re1999::Json richWire = SerializeOper(rich);
        CheckEqual(richWire.value("param2", 0), 2, "optional param2 serialized when set");
        CheckEqual(richWire.value("param3", 0), 30660112, "optional param3 serialized when set");
        CheckEqual(richWire.value("cardParam1", std::string()), std::string("30660111#ally-1"),
                   "optional cardParam1 serialized when set");

        Operation dissolve;
        dissolve.operType = enum_value::kCardOpSimulateDissolve;
        Operation music;
        music.operType = enum_value::kCardOpRouge2Music;
        const re1999::Json list = SerializeOperList({move, dissolve, music, play});
        CheckEqual(list.size(), std::size_t{2}, "SimulateDissolve and Rouge2Music are dropped from oper list");
        CheckEqual(list.at(0).value("operType", 0), 1, "first surviving op is move");
        CheckEqual(list.at(1).value("operType", 0), 2, "second surviving op is play");

        // isCardOpEnd
        std::vector<CardState> hand = {makeCard(allyUid, 30660111), makeCard(allyUid, 30660111),
                                       makeCard(allyUid, 30660111)};
        Check(IsCardOpEnd(3, 0, {}, {}), "empty hand ends card operations");
        Check(!IsCardOpEnd(3, 0, {}, hand), "AP 3, no ops, playable hand -> not ended");
        Operation play1 = MakePlayCardOperation(1, "enemy-1", hand.at(0), allyRules, plain);
        Check(IsCardOpEnd(1, 0, {play1}, {hand[1], hand[2]}), "AP 1 exhausted by a 1-cost play -> ended");
        Check(!IsCardOpEnd(3, 0, {play1}, {hand[1], hand[2]}), "AP 3 with one 1-cost play -> not ended");
        Operation play2 = play1;
        Check(!IsCardOpEnd(3, 0, {play1, play2}, {hand[2]}), "AP 3 with two 1-cost plays -> not ended");
        Check(IsCardOpEnd(3, 0, {play1, play2, play1}, {}), "AP 3 with three 1-cost plays -> ended");

        Operation zeroCostPlay = MakePlayCardOperation(
            1, "enemy-1", makeCard(allyUid, 30660131, enum_value::kCardTypeSkill3), allyRules, plain);
        CheckEqual(zeroCostPlay.costActPoint, 0, "unique SKILL3 play op cost is 0");
        Check(!IsCardOpEnd(1, 0, {zeroCostPlay}, {hand[1], hand[2]}),
              "after a 0-cost play with AP 1 and playable cards left -> not ended");

        // free moves: the first `extraMoveAct` MoveCard ops do not consume AP.
        const Operation moveOp = MakeMoveCardOperation(2, 1, hand[0]);
        const Operation moveOp2 = MakeMoveCardOperation(1, 2, hand[0]);
        Check(!IsCardOpEnd(1, 1, {moveOp}, hand), "one move with extraMoveAct=1 is free; AP remains -> not ended");
        Check(IsCardOpEnd(1, 1, {moveOp, moveOp2}, hand),
              "second move with extraMoveAct=1 costs the last AP -> ended");
        Check(!IsCardOpEnd(1, -1, {moveOp, moveOp2, moveOp, moveOp2}, hand),
              "extraMoveAct=-1 means unlimited free moves -> not ended while AP remains");
        Check(IsCardOpEnd(1, 0, {moveOp}, hand), "extraMoveAct=0 makes the first move cost AP -> ended");

        std::vector<CardState> unplayable = {makeCard(allyUid, 30660111)};
        unplayable[0].enchants = {enum_value::kEnchantFrozen};
        Check(IsCardOpEnd(9, 0, {}, unplayable), "no playable card left -> ended regardless of AP");
    }
}

void TestBattleReplay(const std::filesystem::path& appRoot)
{
    using namespace re1999::battle;
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        ++failures;
        return;
    }
    re1999::Json preview = engine.BuildReplaySetupMessage("stage.10805", {"character.37"});
    // Historical packet fixtures below start at 4380 HP, independent of today's live level cap.
    preview["party"][0]["hp"]=4380;
    preview["party"][0]["maxHp"]=4380;
    CardRuleTable rules;
    for (const auto& [characterId, character] : engine.Content().characters)
    {
        (void)characterId;
        const auto table = CardRuleTableFromCharacterJson(character.definition);
        for (const auto& skill : character.skills)
        {
            if (const auto* info = table.Find(static_cast<int>(skill.id)))
            {
                rules.Add(*info);
            }
        }
    }
    const auto findEntity = [](const BattleRuntime& state, const std::string& id)
        -> const re1999::battle::EntityRuntime* {
        for (const auto& entity : state.entities)
        {
            if (entity.entityId == id)
            {
                return &entity;
            }
        }
        return nullptr;
    };
    const auto hasCode = [](const std::vector<re1999::battle::ReplayIssue>& issues, const std::string& code) {
        for (const auto& issue : issues)
        {
            if (issue.code == code)
            {
                return true;
            }
        }
        return false;
    };
    const auto hasIgnored = [](const std::vector<std::string>& values, const std::string& wanted) {
        for (const auto& value : values)
        {
            if (value == wanted)
            {
                return true;
            }
        }
        return false;
    };

    // ---- initial state from battle preview ---------------------------------------
    BattleRuntime initial = BattleRuntimeFromPreview(preview);
    CheckEqual(initial.entities.size(), std::size_t{4}, "replay: initial entities = 1 ally + 3 frontline enemies");
    CheckEqual(initial.round, 1, "replay: initial round is 1");
    Check(!initial.isFinish, "replay: initial state is not finished");
    if (const EntityRuntime* ally = findEntity(initial, "ally-1"))
    {
        CheckEqual(ally->currentHp, std::int64_t{4380}, "replay: ally-1 initial HP 4380");
        CheckEqual(ally->maxHp, std::int64_t{4380}, "replay: ally-1 maxHp 4380");
        CheckEqual(ally->team, std::string("ally"), "replay: ally-1 team");
    }
    else
    {
        Check(false, "replay: ally-1 exists");
    }
    if (const EntityRuntime* enemy2 = findEntity(initial, "enemy-2"))
    {
        CheckEqual(enemy2->currentHp, std::int64_t{11654}, "replay: enemy-2 initial HP 11654");
        CheckEqual(enemy2->team, std::string("enemy"), "replay: enemy-2 team");
    }
    Check(findEntity(initial, "enemy-4") == nullptr, "replay: backline enemy-4 is not an on-field entity");
    const re1999::Json initialJson = BattleStateToJson(initial);
    CheckEqual(initialJson.value("format", std::string()), std::string("re1999-battle-state"), "state format");
    CheckEqual(initialJson.value("phase", std::string()), std::string("operate"), "initial phase operate");
    CheckEqual(initialJson.at("entities").size(), std::size_t{4}, "state JSON has 4 entities");
    Check(initialJson.at("fightResult").is_null(), "state JSON initial fightResult null");

    // ---- the documented synthetic example (BATTLE_ROUND_INTERFACE §9) -------------
    BattleRuntime state = initial;
    const re1999::Json round1 = re1999::Json::parse(R"json({
      "format": "re1999-battle-round", "schemaVersion": "1.0",
      "curRound": 1, "fightVersion": 4, "actPoint": 3, "moveNum": 0, "extraMoveAct": 0,
      "isFinish": false,
      "fightStep": [
        { "actType": 1, "fromId": "ally-1", "toId": "enemy-2", "actId": 30660111,
          "actEffect": [ { "targetId": "enemy-2", "effectType": 2, "effectNum": 0,
            "hurtInfo": { "damage": 5000, "reduceHp": -5000, "toughnessValue": 0, "toughnessPoint": 0, "broken": 0 } } ] },
        { "actType": 3, "fromId": "enemy-1", "toId": "ally-1", "actId": 0,
          "actEffect": [ { "targetId": "ally-1", "effectType": 2, "effectNum": 0,
            "hurtInfo": { "damage": 1200, "reduceHp": -1200 } } ] },
        { "actType": 3, "fromId": "ally-1", "toId": "enemy-2", "actId": 0,
          "actEffect": [ { "targetId": "enemy-2", "effectType": 9, "effectNum": 0 } ] },
        { "actType": 3, "actEffect": [ { "effectType": 59 } ] }
      ],
      "nextRoundBeginStep": [], "exPointInfo": [],
      "aiUseCards": [ { "uid": "enemy-1", "skillId": 222000311, "cardType": 0 } ],
      "beforeCards1": [],
      "teamACards1": [
        { "uid": "ally-1", "skillId": 30660111, "cardType": 0 },
        { "uid": "ally-1", "skillId": 30660111, "cardType": 0 },
        { "uid": "ally-1", "skillId": 30660121, "cardType": 0 }
      ]
    })json");
    const ReplayResult r1 = ApplyRoundPacket(state, round1, rules);
    Check(r1.ok, "replay example round 1 applies");
    if (r1.ok)
    {
        const EntityRuntime* ally = findEntity(state, "ally-1");
        const EntityRuntime* enemy1 = findEntity(state, "enemy-1");
        const EntityRuntime* enemy2 = findEntity(state, "enemy-2");
        const EntityRuntime* enemy3 = findEntity(state, "enemy-3");
        Check(ally != nullptr && ally->currentHp == 3180, "replay example: ally-1 HP 4380-1200=3180");
        Check(enemy1 != nullptr && enemy1->currentHp == 11654 && !enemy1->dead, "replay example: enemy-1 untouched");
        Check(enemy2 != nullptr && enemy2->currentHp == 6654 && enemy2->dead, "replay example: enemy-2 HP 6654 and dead");
        Check(enemy3 != nullptr && enemy3->currentHp == 11654 && !enemy3->dead, "replay example: enemy-3 untouched");
        CheckEqual(state.round, 2, "replay example: round advances to 2");
        CheckEqual(state.actPoint, std::int64_t{3}, "replay example: actPoint from packet");
        CheckEqual(state.hand.size(), std::size_t{2}, "replay example: hand distributed and merged to 2 cards");
        if (state.hand.size() == 2)
        {
            CheckEqual(state.hand[0].skillId, 30660112, "replay example: two 30660111 merged into 30660112");
            CheckEqual(state.hand[1].skillId, 30660121, "replay example: 30660121 kept");
        }
        CheckEqual(state.aiUseCards.size(), std::size_t{1}, "replay example: aiUseCards stored for display");
        Check(!state.isFinish && !state.fightResult.has_value(), "replay example: not finished");
        CheckEqual(r1.state.value("round", 0), 2, "replay example: BattleState.round == 2");
        CheckEqual(r1.state.value("phase", std::string()), std::string("operate"), "replay example: phase operate");
        CheckEqual(r1.state.value("isFinish", true), false, "replay example: JSON isFinish false");
        CheckEqual(r1.events.size(), std::size_t{4}, "replay example: events recorded (damage x2, dead, hand distribute)");
        if (!r1.events.empty())
        {
            CheckEqual(r1.events.at(0).value("seq", 0), 1, "replay example: first event seq 1");
            CheckEqual(r1.events.at(0).value("effectType", 0), 2, "replay example: first event effectType 2");
            CheckEqual(r1.events.at(0).value("hpBefore", 0), 11654, "replay example: event hpBefore 11654");
            CheckEqual(r1.events.at(0).value("hpAfter", 0), 6654, "replay example: event hpAfter 6654");
            CheckEqual(r1.events.at(0).value("reduceHp", 0), -5000, "replay example: event reduceHp -5000");
        }
    }

    // ---- Round 17: explicit hand distribution 59/60 + version-gated auto ---------
    {
        BattleRuntime s = initial;
        const ReplayResult explicit59 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({
              "curRound":1, "fightVersion":4, "isFinish":false,
              "fightStep":[
                {"actType":3,"actEffect":[{"effectType":59}]},
                {"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}
              ],
              "beforeCards1":[
                {"uid":"ally-1","skillId":30660111},
                {"uid":"ally-1","skillId":30660111}
              ]
            })json"),
            rules);
        Check(explicit59.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660112 &&
                  s.hand[1].skillId == 30660121,
              "hand distribution: v4 effect 59 merges before a later effect 149 adds a card");
        Check(explicit59.events.size() == 2 &&
                  explicit59.events[0].value("kind", std::string()) == "hand-distribute" &&
                  explicit59.events[0].value("effectType", 0) == 59 &&
                  explicit59.events[0].value("group", 0) == 1 &&
                  !explicit59.events[0].value("automatic", true) &&
                  explicit59.events[0].value("handSizeAfterMerge", 0) == 2 &&
                  explicit59.events[0].value("handSizeAfter", 0) == 1 &&
                  explicit59.events[1].value("kind", std::string()) == "hand-add",
              "hand distribution: 59 emits hand-distribute in step order before hand-add");

        BattleRuntime noExplicit = initial;
        const ReplayResult seedB = ApplyRoundPacket(
            noExplicit,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(seedB.ok && noExplicit.hand.size() == 1,
              "hand distribution: explicit 59 seeds hand for later checks");
        const ReplayResult ignoredTopLevel = ApplyRoundPacket(
            noExplicit,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[],"beforeCards1":[],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(ignoredTopLevel.ok && noExplicit.hand.size() == 1 &&
                  noExplicit.hand[0].skillId == 30660121 && ignoredTopLevel.events.empty(),
              "hand distribution: v4 top-level cards without 59/60 do not auto-distribute");

        BattleRuntime group2 = initial;
        const ReplayResult explicit60 = ApplyRoundPacket(
            group2,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":60}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111}],"teamACards1":[{"uid":"ally-1","skillId":30660111}],"beforeCards2":[{"uid":"ally-1","skillId":30660121}],"teamACards2":[{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(explicit60.ok && group2.hand.size() == 1 && group2.hand[0].skillId == 30660122 &&
                  explicit60.events.size() == 1 &&
                  explicit60.events[0].value("group", 0) == 2 &&
                  explicit60.events[0].value("handSizeAfterMerge", 0) == 2 &&
                  explicit60.events[0].value("handSizeAfter", 0) == 1,
              "hand distribution: effect 60 uses beforeCards2/teamACards2 and merges, ignoring group 1");

        BattleRuntime nextPhase = initial;
        const ReplayResult next60 = ApplyRoundPacket(
            nextPhase,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[],"nextRoundBeginStep":[{"actType":3,"actEffect":[{"effectType":60}]}],"beforeCards2":[{"uid":"ally-1","skillId":30660111}],"teamACards2":[{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(next60.ok && nextPhase.hand.size() == 1 && nextPhase.hand[0].skillId == 30660112 &&
                  next60.events.size() == 1 &&
                  next60.events[0].value("phase", std::string()) == "nextRoundBeginStep",
              "hand distribution: effect 60 also applies inside nextRoundBeginStep");

        BattleRuntime clear = initial;
        (void)ApplyRoundPacket(
            clear,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult clear59 = ApplyRoundPacket(
            clear,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}]})json"),
            rules);
        Check(clear59.ok && clear.hand.empty(),
              "hand distribution: explicit 59 with omitted card arrays distributes empty hand");

        BattleRuntime team2 = initial;
        const ReplayResult enemySide59 = ApplyRoundPacket(
            team2,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59,"teamType":2}]}],"teamACards1":[{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(enemySide59.ok && team2.hand.size() == 1 && team2.hand[0].skillId == 30660111,
              "hand distribution: 59 ignores teamType because playEffect59 has no side check");

        BattleRuntime v3Auto = initial;
        const ReplayResult autoV3 = ApplyRoundPacket(
            v3Auto,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}],"teamACards2":[{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(autoV3.ok && v3Auto.hand.size() == 2 && autoV3.events.size() == 1 &&
                  autoV3.events[0].value("automatic", false) &&
                  autoV3.events[0].value("phase", std::string()) == "handDistribute",
              "hand distribution: v3 auto-distributes group 1 only");

        BattleRuntime v3Finish = initial;
        const ReplayResult finishV3 = ApplyRoundPacket(
            v3Finish,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":true,"fightResult":1,"fightStep":[],"teamACards1":[{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(finishV3.ok && v3Finish.hand.empty() && finishV3.events.empty(),
              "hand distribution: finished v3 packet does not auto-distribute");

        BattleRuntime invalidGroup2 = initial;
        const ReplayResult badGroup2 = ApplyRoundPacket(
            invalidGroup2,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[],"teamACards2":{}})json"),
            rules);
        Check(!badGroup2.ok && hasCode(badGroup2.errors, "INVALID_FIELD"),
              "hand distribution: non-array teamACards2 rejected");
        const ReplayResult badOwner2 = ApplyRoundPacket(
            invalidGroup2,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[],"beforeCards2":[{"uid":"missing-owner","skillId":30660111}]})json"),
            rules);
        Check(!badOwner2.ok && hasCode(badOwner2.errors, "UNKNOWN_ENTITY"),
              "hand distribution: beforeCards2 entries are validated with ParseCardInfo");
    }

    // ---- Round 18: 58 UNIVERSALCARD / 96 CLEARUNIVERSALCARD / 108 MAXHPCHANGE ----
    {
        BattleRuntime s = initial;
        const ReplayResult r108 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":108,"effectNum":20000,"hurtInfo":{"damage":500,"reduceHp":-500}}]}]})json"),
            rules);
        const EntityRuntime* enemy1 = findEntity(s, "enemy-1");
        Check(r108.ok && enemy1 != nullptr && enemy1->maxHp == 20000 && enemy1->currentHp == 11654,
              "max hp: effect 108 sets maxHp and leaves currentHp/hurtInfo unchanged");
        Check(r108.events.size() == 1 &&
                  r108.events[0].value("kind", std::string()) == "max-hp-change" &&
                  r108.events[0].value("maxHpBefore", 0) == 11654 &&
                  r108.events[0].value("maxHpAfter", 0) == 20000 &&
                  r108.events[0].value("hpBefore", 0) == 11654 &&
                  r108.events[0].value("hpAfter", 0) == 11654,
              "max hp: 108 event records maxHp change without immediate HP clamp");

        const ReplayResult clampAfter108 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":108,"effectNum":10000},{"targetId":"enemy-1","effectType":4,"effectNum":100}]}]})json"),
            rules);
        enemy1 = findEntity(s, "enemy-1");
        Check(clampAfter108.ok && enemy1 != nullptr && enemy1->maxHp == 10000 && enemy1->currentHp == 10000,
              "max hp: later heal setHp clamps currentHp to the new lower maxHp");

        const ReplayResult growThenSet = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":108,"effectNum":30000},{"targetId":"enemy-1","effectType":109,"effectNum":25000}]}]})json"),
            rules);
        enemy1 = findEntity(s, "enemy-1");
        Check(growThenSet.ok && enemy1 != nullptr && enemy1->maxHp == 30000 && enemy1->currentHp == 25000,
              "max hp: later setHp uses the increased maxHp");

        BattleRuntime u = initial;
        const ReplayResult seedUniversal = ApplyRoundPacket(
            u,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30000001},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(seedUniversal.ok && u.hand.size() == 3 && u.hand[1].skillId == 30000001,
              "universal: CardInfo accepts synthetic universal skill 30000001 in distributed hand");

        const ReplayResult addUniversal = ApplyRoundPacket(
            u,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":58,"teamType":1,"effectNum":30000002}]}]})json"),
            rules);
        Check(addUniversal.ok && u.hand.size() == 4 && u.hand[3].uid == "0" &&
                  u.hand[3].skillId == 30000002 && u.hand[3].cardType == 0,
              "universal: effect 58 appends uid 0 / skill 30000002 with CardInfo defaults");
        Check(addUniversal.events.size() == 1 &&
                  addUniversal.events[0].value("kind", std::string()) == "hand-add-universal" &&
                  addUniversal.events[0].value("skillId", 0) == 30000002 &&
                  addUniversal.events[0].value("handSizeAfter", 0) == 4,
              "universal: 58 emits hand-add-universal with skillId/hand size");

        const BattleCardRules projected = EvaluateBattleCardRules(u, rules);
        Check(projected.hand.size() == 4 && projected.hand[1].moveCost == 0 &&
                  projected.hand[1].canPlay && !projected.hand[1].canCombineWithNext &&
                  projected.hand[3].moveCost == 0 && !projected.hand[3].canCombineWithNext,
              "universal: card-rule projection has moveCost 0 and never combines universal cards");

        const ReplayResult clearV4 = ApplyRoundPacket(
            u,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":96,"teamType":1}]}]})json"),
            rules);
        Check(clearV4.ok && u.hand.size() == 2 && u.hand[0].skillId == 30660111 &&
                  u.hand[1].skillId == 30660111,
              "universal: v4 effect 96 removes both universal cards and does not auto-combine remaining A,A");
        Check(clearV4.events.size() == 1 &&
                  clearV4.events[0].value("kind", std::string()) == "hand-clear-universal" &&
                  clearV4.events[0].value("removed", 0) == 2 &&
                  clearV4.events[0].value("handSizeAfter", 0) == 2 &&
                  !clearV4.events[0].contains("handSizeAfterCombine"),
              "universal: 96 event records removed count and v4 omits combine");

        BattleRuntime v3 = initial;
        const ReplayResult seedV3 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30000001},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(seedV3.ok && v3.hand.size() == 3,
              "universal: v3 seed keeps A/U/A separate (universal never combines)");
        const ReplayResult clearV3 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":96,"teamType":1}]}]})json"),
            rules);
        Check(clearV3.ok && v3.hand.size() == 1 && v3.hand[0].skillId == 30660112 &&
                  clearV3.events.size() == 1 &&
                  clearV3.events[0].value("handSizeAfter", 0) == 2 &&
                  clearV3.events[0].value("handSizeAfterCombine", 0) == 1,
              "universal: v3 effect 96 combines remaining adjacent A,A after removal");

        BattleRuntime sideSkip = initial;
        const ReplayResult sideSeed = ApplyRoundPacket(
            sideSkip,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"teamACards1":[{"uid":"ally-1","skillId":30000001}]})json"),
            rules);
        const ReplayResult side = ApplyRoundPacket(
            sideSkip,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":58,"teamType":2,"effectNum":30000002},{"effectType":96,"teamType":2}]}]})json"),
            rules);
        Check(sideSeed.ok && side.ok && sideSkip.hand.size() == 1 &&
                  sideSkip.hand[0].skillId == 30000001 &&
                  hasCode(side.skipped, "SKIPPED_OTHER_SIDE_HAND_EFFECT"),
              "universal: teamType=2 skips both 58 and 96");

        BattleRuntime invalid = initial;
        const ReplayResult bad58 = ApplyRoundPacket(
            invalid,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":58,"teamType":1,"effectNum":30660111}]}]})json"),
            rules);
        Check(!bad58.ok && hasCode(bad58.errors, "INVALID_FIELD") && invalid.hand.empty(),
              "universal: effect 58 rejects a non-universal skill id");
        const ReplayResult missing58 = ApplyRoundPacket(
            invalid,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":58,"teamType":1}]}]})json"),
            rules);
        Check(!missing58.ok && hasCode(missing58.errors, "MISSING_FIELD"),
              "universal: effect 58 requires effectNum");
    }

    // ---- Round 21: explicit empty playEffectN handlers are no-op ----------------
    {
        const std::vector<int> noopTypes = {
            8,   13,  14,  15,  16,  17,  19,  20,  21,  22,  23,  24,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,
            36,  37,  39,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  55,  61,  63,  64,  65,  66,  68,
            69,  70,  71,  72,  73,  74,  76,  79,  80,  81,  82,  83,  84,  87,  88,  89,  90,  92,  93,  94,  95,  98,
            99,  100, 101, 102, 103, 104, 105, 106, 112, 114, 115, 116, 118, 119, 120, 121, 122, 123, 124, 126, 129, 132, 137,
            142, 143, 144, 145, 146, 147, 148, 150, 151, 159, 160, 163, 164, 165, 166, 168, 169,
            172, 173, 269, 289, 294, 355, 362, 364, 366, 379, 380,
        };
        re1999::Json effects = re1999::Json::array();
        for (const int effectType : noopTypes)
        {
            effects.push_back(re1999::Json{{"effectType", effectType}});
        }
        re1999::Json step;
        step["actType"] = 3;
        step["actEffect"] = effects;
        re1999::Json steps = re1999::Json::array();
        steps.push_back(step);
        re1999::Json packet;
        packet["curRound"] = 1;
        packet["fightVersion"] = 4;
        packet["isFinish"] = false;
        packet["fightStep"] = steps;

        BattleRuntime s = initial;
        const ReplayResult noopResult = ApplyRoundPacket(s, packet, rules);
        bool allNoop = noopResult.events.size() == noopTypes.size();
        for (std::size_t i = 0; allNoop && i < noopResult.events.size(); ++i)
        {
            allNoop = noopResult.events[i].value("kind", std::string()) == "noop" &&
                      noopResult.events[i].value("emptyHandler", false) &&
                      noopResult.events[i].value("effectType", 0) == noopTypes[i];
        }
        Check(noopResult.ok && allNoop,
              "noop effects: all 117 currently unmodeled empty playEffectN handlers produce noop events");
        Check(s.round == 2 && s.hand.empty() && s.entities.size() == initial.entities.size() &&
                  s.entities[0].currentHp == initial.entities[0].currentHp &&
                  s.entities[1].currentHp == initial.entities[1].currentHp,
              "noop effects: the 117-handler packet leaves state unchanged");

        BattleRuntime payloadState = initial;
        const ReplayResult payloadNoop = ApplyRoundPacket(
            payloadState,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":61,"buff":{"uid":"ignored"},"hurtInfo":{"damage":10,"reduceHp":-10},"cardInfoList":[{"uid":"ally-1","skillId":30660111}]}]}]})json"),
            rules);
        Check(payloadNoop.ok && payloadNoop.events.size() == 1 &&
                  payloadNoop.events[0].value("kind", std::string()) == "noop" &&
                  payloadState.entities[0].currentHp == initial.entities[0].currentHp &&
                  payloadState.hand.empty(),
              "noop effects: known empty handler ignores accompanying payload/hurtInfo");

        BattleRuntime unknownState = initial;
        const ReplayResult unknownNoop = ApplyRoundPacket(
            unknownState,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":9999}]}]})json"),
            rules);
        Check(!unknownNoop.ok && hasCode(unknownNoop.errors, "UNSUPPORTED_EFFECT"),
              "noop effects: undeclared effectType remains fail-closed as UNSUPPORTED_EFFECT");
    }

    // ---- Round 22: 56 BUFFDELNOEFFECT + 130/131 origin hurtInfo-only ------------
    {
        BattleRuntime s = initial;
        const ReplayResult addBuff = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":5,"targetId":"enemy-1","buff":{"uid":"b56","buffId":1234,"duration":2,"count":1}}]}]})json"),
            rules);
        Check(addBuff.ok, "effect 56: seed buff b56 via effect 5");
        const ReplayResult del56 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":56,"targetId":"enemy-1","buff":{"uid":"b56"}}]}]})json"),
            rules);
        const EntityRuntime* enemy1 = findEntity(s, "enemy-1");
        Check(del56.ok && enemy1 != nullptr && enemy1->buffs.empty() && del56.events.size() == 1 &&
                  del56.events[0].value("kind", std::string()) == "buff-del" &&
                  del56.events[0].value("removed", false) == true,
              "effect 56: deletes buff by uid with buff-del event like effect 6");
        const ReplayResult del56Missing = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":56,"targetId":"enemy-1","buff":{"uid":"missing"}}]}]})json"),
            rules);
        Check(del56Missing.ok && del56Missing.events.size() == 1 &&
                  del56Missing.events[0].value("removed", true) == false,
              "effect 56: missing buff uid is a no-op with removed=false");

        BattleRuntime h = initial;
        const ReplayResult origin130 = ApplyRoundPacket(
            h,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":130,"effectNum":9999,"hurtInfo":{"damage":100,"reduceHp":-100,"toughnessValue":7,"toughnessPoint":2,"broken":true}}]}]})json"),
            rules);
        enemy1 = findEntity(h, "enemy-1");
        Check(origin130.ok && enemy1 != nullptr && enemy1->currentHp == 11554 &&
                  enemy1->toughnessValue == -7 && enemy1->toughnessPoint == -2 && enemy1->isBroken,
              "effect 130: applies hurtInfo only (reduceHp/toughness/broken), ignores effectNum as direct HP change");
        Check(origin130.events.size() == 1 &&
                  origin130.events[0].value("kind", std::string()) == "origin-damage" &&
                  origin130.events[0].value("damage", 0) == 100 &&
                  origin130.events[0].value("reduceHp", 0) == -100 &&
                  origin130.events[0].value("hpBefore", 0) == 11654 &&
                  origin130.events[0].value("hpAfter", 0) == 11554,
              "effect 130: emits origin-damage event with hurtInfo outcome");
        const ReplayResult origin131 = ApplyRoundPacket(
            h,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":131,"hurtInfo":{"damage":200,"reduceHp":-200}}]}]})json"),
            rules);
        enemy1 = findEntity(h, "enemy-1");
        Check(origin131.ok && enemy1 != nullptr && enemy1->currentHp == 11354 &&
                  origin131.events.size() == 1 &&
                  origin131.events[0].value("kind", std::string()) == "origin-crit" &&
                  origin131.events[0].value("hpAfter", 0) == 11354,
              "effect 131: applies hurtInfo only and emits origin-crit");
        const ReplayResult originNoHurt = ApplyRoundPacket(
            h,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":130,"effectNum":500}]}]})json"),
            rules);
        enemy1 = findEntity(h, "enemy-1");
        Check(originNoHurt.ok && enemy1 != nullptr && enemy1->currentHp == 11354 &&
                  hasCode(originNoHurt.skipped, "SKIPPED_NO_TARGET_HP_CHANGE") &&
                  originNoHurt.events.size() == 1 &&
                  originNoHurt.events[0].value("kind", std::string()) == "origin-damage",
              "effect 130/131: missing hurtInfo leaves HP unchanged and records skipped");
    }

    // ---- Round 23: 196/197 aliases + 235 direct HP + 236 guard -------------------
    {
        BattleRuntime s = initial;
        const ReplayResult seed4 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult remove196 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":196,"teamType":1,"reserveStr":"2#4"}]}]})json"),
            rules);
        Check(seed4.ok && remove196.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 &&
                  remove196.events.size() == 1 &&
                  remove196.events[0].value("kind", std::string()) == "hand-remove",
              "effect 196: removes reserveStr indexes without v4 combine (alias of 133)");
        const ReplayResult add197 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":197,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(add197.ok && s.hand.size() == 3 && s.hand[2].skillId == 30660121,
              "effect 197: appends cardInfo without v4 combine (alias of 149)");
        BattleRuntime v3 = initial;
        const ReplayResult seed3 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult remove196v3 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":196,"teamType":1,"reserveStr":"2#4"}]}]})json"),
            rules);
        Check(seed3.ok && remove196v3.ok && v3.hand.size() == 1 && v3.hand[0].skillId == 30660112,
              "effect 196: v3 combines remaining adjacent A,A after removal");
        const ReplayResult add197v3 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":197,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660112}}]}]})json"),
            rules);
        Check(add197v3.ok && v3.hand.size() == 1 && v3.hand[0].skillId == 30660113,
              "effect 197: v3 combines appended same card level");

        BattleRuntime hp = initial;
        const ReplayResult hp235a = ApplyRoundPacket(
            hp,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":235,"effectNum":-12000,"hurtInfo":{"damage":1,"reduceHp":-999}}]}]})json"),
            rules);
        const EntityRuntime* enemy1 = findEntity(hp, "enemy-1");
        Check(hp235a.ok && enemy1 != nullptr && enemy1->currentHp == -346 &&
                  hp235a.events.size() == 1 &&
                  hp235a.events[0].value("kind", std::string()) == "sub-hero-hp-change" &&
                  hp235a.events[0].value("hpBefore", 0) == 11654 &&
                  hp235a.events[0].value("hpAfter", 0) == -346,
              "effect 235: direct currentHp += effectNum without clamp, ignores hurtInfo");
        const ReplayResult hp235b = ApplyRoundPacket(
            hp,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":235,"effectNum":500}]}]})json"),
            rules);
        const EntityRuntime* ally1 = findEntity(hp, "ally-1");
        Check(hp235b.ok && ally1 != nullptr && ally1->currentHp == 4880 && ally1->maxHp == 4380,
              "effect 235: direct add can exceed maxHp without clamp");

        BattleRuntime guard = initial;
        const ReplayResult guard236a = ApplyRoundPacket(
            guard,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":236,"effectNum":10},{"targetId":"enemy-1","effectType":236,"effectNum":-3}]}]})json"),
            rules);
        enemy1 = findEntity(guard, "enemy-1");
        Check(guard236a.ok && enemy1 != nullptr && enemy1->guard == 7 &&
                  guard236a.events.size() == 2 &&
                  guard236a.events[0].value("kind", std::string()) == "guard-change" &&
                  guard236a.events[0].value("guardBefore", 0) == 0 &&
                  guard236a.events[0].value("guardAfter", 0) == 10 &&
                  guard236a.events[1].value("guardBefore", 0) == 10 &&
                  guard236a.events[1].value("guardAfter", 0) == 7,
              "effect 236: guard += effectNum (10 then -3 => 7) with before/after events");
        const re1999::Json guardJson = BattleStateToJson(guard);
        Check(guardJson.at("entities").at(1).value("guard", 0) == 7,
              "effect 236: BattleState JSON exposes entities[].guard");
    }

    // ---- Round 24: 267/268/282 hurt-only, 274/276 replace, 320 add-no-combine -----
    {
        BattleRuntime s = initial;
        const ReplayResult r = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":267,"effectNum":9999,"hurtInfo":{"damage":100,"reduceHp":-100,"toughnessValue":3}},{"targetId":"enemy-1","effectType":268,"hurtInfo":{"damage":50,"reduceHp":-50}},{"targetId":"enemy-1","effectType":282,"hurtInfo":{"damage":25,"reduceHp":-25,"toughnessPoint":1}}]}]})json"),
            rules);
        const EntityRuntime* enemy1 = findEntity(s, "enemy-1");
        Check(r.ok && enemy1 != nullptr && enemy1->currentHp == 11479 &&
                  enemy1->toughnessValue == -3 && enemy1->toughnessPoint == -1,
              "effects 267/268/282: apply hurtInfo only (HP 11654-100-50-25, toughness deltas)");
        Check(r.events.size() == 3 &&
                  r.events[0].value("kind", std::string()) == "additional-damage" &&
                  r.events[0].value("effectType", 0) == 267 &&
                  r.events[1].value("kind", std::string()) == "additional-damage-crit" &&
                  r.events[2].value("kind", std::string()) == "share-hurt",
              "effects 267/268/282: emit additional-damage / additional-damage-crit / share-hurt events");

        BattleRuntime v3 = initial;
        const ReplayResult seed = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult r274 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":274,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111}]}]}]})json"),
            rules);
        Check(seed.ok && r274.ok && v3.hand.size() == 2 &&
                  v3.hand[0].skillId == 30660111 && v3.hand[1].skillId == 30660111 &&
                  r274.events.size() == 1 &&
                  r274.events[0].value("kind", std::string()) == "hand-replace-all",
              "effect 274: replaces whole hand with cardInfoList and does not combine even on v3");
        const ReplayResult r276 = ApplyRoundPacket(
            v3,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":276,"cardInfoList":[{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        Check(r276.ok && v3.hand.size() == 3 && v3.hand[0].skillId == 30660121 &&
                  v3.hand[1].skillId == 30660121 && v3.hand[2].skillId == 30660121,
              "effect 276: replaces whole hand with cardInfoList and does not combine on v3");

        BattleRuntime add = initial;
        const ReplayResult seed320 = ApplyRoundPacket(
            add,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        const ReplayResult add320 = ApplyRoundPacket(
            add,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":320,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(seed320.ok && add320.ok && add.hand.size() == 4 &&
                  add.hand[2].skillId == 30660111 && add.hand[3].skillId == 30660111 &&
                  add320.events.size() == 1 &&
                  add320.events[0].value("kind", std::string()) == "hand-add" &&
                  !add320.events[0].contains("handSizeAfterCombine"),
              "effect 320: appends cardInfo with teamType but never combines even on v3");
    }

    // ---- Round 25: 170 card convert alias + 270 ACT174USECARD -------------------
    {
        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult convert = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":170,"teamType":1,"effectNum":2,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(seed.ok && convert.ok && s.hand.size() == 2 &&
                  s.hand[0].skillId == 30660111 && s.hand[1].skillId == 30660111 &&
                  convert.events.size() == 1 &&
                  convert.events[0].value("kind", std::string()) == "hand-replace" &&
                  convert.events[0].value("handIndex", 0) == 2 &&
                  convert.events[0].value("skillIdAfter", 0) == 30660111,
              "effect 170: replaces hand[2] via cardInfo and never auto-combines (alias of 156)");
        const ReplayResult convertMissing = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":170,"teamType":1,"effectNum":99,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(convertMissing.ok && s.hand.size() == 2 &&
                  hasCode(convertMissing.skipped, "SKIPPED_HAND_INDEX_MISSING"),
              "effect 170: missing hand index is skipped without changes");

        BattleRuntime cut = initial;
        const ReplayResult seed270 = ApplyRoundPacket(
            cut,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult remove270 = ApplyRoundPacket(
            cut,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":270,"reserveStr":"2#4"}]}]})json"),
            rules);
        Check(seed270.ok && remove270.ok && cut.hand.size() == 2 &&
                  cut.hand[0].skillId == 30660111 && cut.hand[1].skillId == 30660111 &&
                  remove270.events.size() == 1 &&
                  remove270.events[0].value("kind", std::string()) == "hand-remove" &&
                  remove270.events[0].value("handSizeBefore", 0) == 4 &&
                  remove270.events[0].value("handSizeAfter", 0) == 2 &&
                  !remove270.events[0].contains("handSizeAfterCombine"),
              "effect 270: removes reserveStr indexes without teamType and never auto-combines");
    }

    // ---- round ordering / finish / result rules ------------------------------------
    {
        BattleRuntime s = initial;
        const ReplayResult badOrder = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[]})json"), rules);
        Check(!badOrder.ok && hasCode(badOrder.errors, "ROUND_OUT_OF_ORDER"), "replay: curRound mismatch rejected");
        CheckEqual(s.round, 1, "replay: state unchanged after rejected round");
        const ReplayResult badResult = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightResult":1,"fightStep":[]})json"), rules);
        Check(!badResult.ok && hasCode(badResult.errors, "RESULT_WITHOUT_FINISH"),
              "replay: fightResult without isFinish rejected");
        const ReplayResult badEnd = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[]})json"), rules, 1);
        Check(!badEnd.ok && hasCode(badEnd.errors, "RESULT_WITHOUT_FINISH"),
              "replay: endFightResult without isFinish rejected");
        const ReplayResult badValue = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":1,"isFinish":true,"fightResult":7,"fightStep":[]})json"), rules);
        Check(!badValue.ok && hasCode(badValue.errors, "RESULT_VALUE_INVALID"),
              "replay: invalid fightResult value rejected");
        const ReplayResult conflict = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":1,"isFinish":true,"fightResult":1,"fightStep":[]})json"), rules, 0);
        Check(!conflict.ok && hasCode(conflict.errors, "INVALID_FIELD"),
              "replay: conflicting endFightResult rejected");
        Check(!s.isFinish && s.round == 1, "replay: state unchanged after result validation failures");
        const ReplayResult finished = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":1,"isFinish":true,"fightResult":1,"fightStep":[]})json"), rules);
        Check(finished.ok && s.isFinish && s.fightResult.has_value() && *s.fightResult == 1,
              "replay: finish packet sets isFinish and fightResult");
        CheckEqual(s.round, 1, "replay: finished state keeps curRound");
        CheckEqual(finished.state.value("phase", std::string()), std::string("finished"),
                   "replay: phase finished in BattleState");
        const ReplayResult after = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[]})json"), rules);
        Check(!after.ok && hasCode(after.errors, "ROUND_AFTER_FINISH"), "replay: packet after finish rejected");
        BattleRuntime s2 = initial;
        const ReplayResult endOnly = ApplyRoundPacket(
            s2, re1999::Json::parse(R"json({"curRound":1,"isFinish":true,"fightStep":[]})json"), rules, 2);
        Check(endOnly.ok && s2.fightResult.has_value() && *s2.fightResult == 2,
              "replay: endFightResult fills result when packet has none");
    }

    // ---- fail-closed: unsupported input never mutates state -------------------------
    {
        BattleRuntime s = initial;
        const ReplayResult unsupportedEffect = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":9999,"targetId":"enemy-1"}]}]})json"),
            rules);
        Check(!unsupportedEffect.ok && hasCode(unsupportedEffect.errors, "UNSUPPORTED_EFFECT"),
              "replay: undeclared effect 9999 rejected (not whitelisted)");
        const ReplayResult unsupportedAct = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":7,"actEffect":[]}]})json"),
            rules);
        Check(!unsupportedAct.ok && hasCode(unsupportedAct.errors, "UNSUPPORTED_ACT_TYPE"),
              "replay: unknown actType 7 rejected");
        const ReplayResult absorb = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":2,"targetId":"enemy-1","hurtInfo":{"damage":10,"reduceHp":-10,"absorbHurtParam":"not-json"}}]}]})json"),
            rules);
        Check(!absorb.ok && hasCode(absorb.errors, "INVALID_HURT_ABSORB_PARAM"),
              "replay: malformed absorbHurtParam JSON rejected");
        const ReplayResult teamShare = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":2,"targetId":"enemy-1","hurtInfo":{"damage":10,"reduceHp":-10,"absorbHurtParam":"{\"reduceTeamShareShieldBuffMap\":\"buff#abc\"}"}}]}]})json"),
            rules);
        Check(!teamShare.ok && hasCode(teamShare.errors, "INVALID_HURT_ABSORB_PARAM"),
              "replay: team-share shield map with invalid offset rejected");
        const ReplayResult unknown = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":2,"targetId":"enemy-9","hurtInfo":{"damage":10,"reduceHp":-10}}]}]})json"),
            rules);
        Check(!unknown.ok && hasCode(unknown.errors, "UNKNOWN_ENTITY"), "replay: unknown target entity rejected");
        const ReplayResult unknownCardSkill = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":12345678}}]}]})json"),
            rules);
        Check(!unknownCardSkill.ok && hasCode(unknownCardSkill.errors, "INVALID_CARD_SKILL"),
              "replay: unknown card skill rejected");
        const ReplayResult missingTeam = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(!missingTeam.ok && hasCode(missingTeam.errors, "MISSING_FIELD"),
              "replay: missing teamType for hand effect rejected");
        CheckEqual(s.round, 1, "replay: state unchanged after all rejected packets");
        if (const EntityRuntime* ally = findEntity(s, "ally-1"))
        {
            CheckEqual(ally->currentHp, std::int64_t{4380}, "replay: HP unchanged after rejected packets");
        }
    }
    // Atomicity after a successful round: a later bad packet with one valid effect
    // followed by an unsupported one must not apply the valid prefix.
    {
        BattleRuntime s = state; // after example round 1: round 2, ally-1 HP 3180
        const ReplayResult partial = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"ally-1","effectType":2,"hurtInfo":{"reduceHp":-100}},{"targetId":"ally-1","effectType":9999}]}]})json"),
            rules);
        Check(!partial.ok && hasCode(partial.errors, "UNSUPPORTED_EFFECT"),
              "replay: undeclared effect 9999 after valid damage rejects whole packet");
        if (const EntityRuntime* ally = findEntity(s, "ally-1"))
        {
            CheckEqual(ally->currentHp, std::int64_t{3180}, "replay: valid prefix was not applied on rejection");
        }
        CheckEqual(s.round, 2, "replay: round unchanged on rejected packet");
    }

    // ---- heal / shield / set-hp effects / clamping / toughness ---------------------
    {
        BattleRuntime s = initial;
        const re1999::Json packet = re1999::Json::parse(R"json({
          "curRound": 1, "isFinish": false,
          "fightStep": [
            { "actType": 1, "actEffect": [
              { "targetId": "ally-1", "effectType": 2, "hurtInfo": { "reduceHp": -1000 } },
              { "targetId": "ally-1", "effectType": 4, "effectNum": 200 },
              { "targetId": "ally-1", "effectType": 25, "effectNum": 500 },
              { "targetId": "ally-1", "effectType": 41, "effectNum": 100 },
              { "targetId": "enemy-1", "effectType": 38, "effectNum": 300 },
              { "targetId": "enemy-2", "effectType": 40, "effectNum": 5000 },
              { "targetId": "enemy-3", "effectType": 9 },
              { "targetId": "enemy-3", "effectType": 2, "hurtInfo": { "reduceHp": -100 } },
              { "targetId": "enemy-1", "effectType": 2, "hurtInfo": { "reduceHp": -54, "toughnessValue": 5, "toughnessPoint": 3, "broken": 1 } },
              { "targetId": "ally-1", "effectType": 4, "effectNum": 99999 },
              { "targetId": "enemy-2", "effectType": 38, "effectNum": 99999 }
            ] }
          ]
        })json");
        const ReplayResult r = ApplyRoundPacket(s, packet, rules);
        Check(r.ok, "replay effects: heal/shield/set-hp packet applies");
        if (r.ok)
        {
            const EntityRuntime* ally = findEntity(s, "ally-1");
            const EntityRuntime* e1 = findEntity(s, "enemy-1");
            const EntityRuntime* e2 = findEntity(s, "enemy-2");
            const EntityRuntime* e3 = findEntity(s, "enemy-3");
            // ally: 4380-1000=3380; +200=3580; shield 500; effect41 +100=3680 shield 0; heal 99999 clamps 4380
            Check(ally != nullptr && ally->currentHp == 4380 && ally->shieldValue == 0,
                  "replay effects: heal + clamp + effect41 final ally HP 4380 / shield 0");
            // enemy-1: 11654-300=11354; then -54=11300; toughness deltas; broken
            Check(e1 != nullptr && e1->currentHp == 11300 && e1->toughnessValue == -5 &&
                      e1->toughnessPoint == -3 && e1->isBroken,
                  "replay effects: enemy-1 HP 11300, toughness -5/-3, isBroken");
            // enemy-2: set to 5000; then effect38 99999 -> clamp 0
            Check(e2 != nullptr && e2->currentHp == 0 && !e2->dead,
                  "replay effects: enemy-2 HP clamped to 0 but dead only via effect 9");
            // enemy-3: dead true; HP still changes on later damage (no client guard)
            Check(e3 != nullptr && e3->dead && e3->currentHp == 11554,
                  "replay effects: enemy-3 dead flag and HP 11554 after post-death damage");
        }
    }

    // ---- extended simple effects (Round 11): HP +/-/set, shield set/add/del, card aliases ----
    {
        BattleRuntime s = initial;
        const re1999::Json packet = re1999::Json::parse(R"json({
          "curRound": 1, "isFinish": false,
          "fightStep": [
            { "actType": 3, "actEffect": [
              { "targetId": "enemy-1", "effectType": 25, "effectNum": 100 },
              { "targetId": "enemy-1", "effectType": 271, "effectNum": 50 },
              { "targetId": "enemy-1", "effectType": 228, "effectNum": 400 },
              { "targetId": "enemy-1", "effectType": 62 },
              { "targetId": "enemy-3", "effectType": 228, "effectNum": 250 },
              { "targetId": "enemy-3", "effectType": 271, "effectNum": 100 },
              { "targetId": "enemy-2", "effectType": 109, "effectNum": 5000, "hurtInfo": { "reduceHp": -1000 } },
              { "targetId": "enemy-2", "effectType": 18, "effectNum": 500, "hurtInfo": { "reduceHp": -100 } },
              { "targetId": "enemy-2", "effectType": 192, "effectNum": 200 },
              { "targetId": "enemy-2", "effectType": 193, "effectNum": 100 },
              { "targetId": "enemy-2", "effectType": 202, "effectNum": 50 },
              { "targetId": "enemy-2", "effectType": 253, "effectNum": 150 },
              { "targetId": "enemy-2", "effectType": 263, "effectNum": 100 },
              { "targetId": "enemy-2", "effectType": 264, "effectNum": 50 },
              { "targetId": "enemy-2", "effectType": 314, "effectNum": 30 },
              { "targetId": "enemy-2", "effectType": 12, "effectNum": 400, "hurtInfo": { "reduceHp": 50 } },
              { "targetId": "enemy-2", "effectType": 57, "effectNum": 300 },
              { "targetId": "enemy-2", "effectType": 195, "effectNum": 200 },
              { "targetId": "enemy-2", "effectType": 110 },
              { "effectType": 359, "teamType": 1, "cardInfo": { "uid": "ally-1", "skillId": 30660111 } },
              { "effectType": 371, "teamType": 1, "cardInfo": { "uid": "ally-1", "skillId": 30660121 } }
            ] }
          ]
        })json");
        const ReplayResult r = ApplyRoundPacket(s, packet, rules);
        Check(r.ok, "replay extended: new HP/shield/card-alias effects packet applies");
        if (r.ok)
        {
            const EntityRuntime* e1 = findEntity(s, "enemy-1");
            const EntityRuntime* e2 = findEntity(s, "enemy-2");
            const EntityRuntime* e3 = findEntity(s, "enemy-3");
            Check(e1 != nullptr && e1->shieldValue == 0,
                  "replay extended: shield set/add/set/del sequence leaves enemy-1 shield 0");
            Check(e3 != nullptr && e3->shieldValue == 350,
                  "replay extended: effect 228 set 250 then 271 +100 leaves enemy-3 shield 350");
            Check(e2 != nullptr && e2->currentHp == 0 && !e2->dead,
                  "replay extended: HP +/-/set chain ends at 0 and effect 110 does not set dead");
            Check(s.hand.size() == 2 && s.hand[0].skillId == 30660111 && s.hand[1].skillId == 30660121,
                  "replay extended: effect 359/371 add hand cards via playEffect149 semantics");
            const auto hasKind = [&](const std::string& kind) {
                for (const auto& event : r.events)
                {
                    if (event.value("kind", std::string()) == kind)
                    {
                        return true;
                    }
                }
                return false;
            };
            Check(hasKind("hp-add") && hasKind("hp-sub") && hasKind("shield-add"),
                  "replay extended: hp-add/hp-sub/shield-add events emitted");
            CheckEqual(r.events.size(), std::size_t{21}, "replay extended: one event per effect (21)");
            CheckEqual(s.round, 2, "replay extended: non-finish packet advances round");
        }
    }

    // ---- Round 26: absorbHurtParam regular shield map -------------------------------
    {
        BattleRuntime s = initial;
        const ReplayResult grant = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":25,"effectNum":40}]}]})json"),
            rules);
        const ReplayResult absorb = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"damage":30,"reduceHp":-10,"absorbHurtParam":"{\"reduceShieldBuffMap\":\"buffA#15|buffB#10\"}"}}]}]})json"),
            rules);
        const EntityRuntime* absorbed = findEntity(s, "enemy-1");
        Check(grant.ok && absorb.ok && absorbed != nullptr && absorbed->currentHp == 11644 &&
                  absorbed->shieldValue == 15 && absorb.events.size() == 1 &&
                  absorb.events[0].value("kind", std::string()) == "damage" &&
                  absorb.events[0].value("shieldBefore", 0) == 40 &&
                  absorb.events[0].value("shieldAfter", 0) == 15 &&
                  absorb.events[0].value("reduceShield", 0) == 25 &&
                  absorb.events[0].value("absorbAnalysed", false),
              "replay absorb: regular shield offsets reduce shield 40->15 and set reduceShield=25");

        const ReplayResult neutral = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"absorbHurtParam":"{\"x\":1}"}}]}]})json"),
            rules);
        const EntityRuntime* unchanged = findEntity(s, "enemy-1");
        Check(neutral.ok && unchanged != nullptr && unchanged->shieldValue == 15 &&
                  neutral.events.size() == 1 &&
                  neutral.events[0].value("reduceShield", 0) == 0 &&
                  neutral.events[0].value("absorbAnalysed", false),
              "replay absorb: valid object without a shield map is analysed but leaves shield unchanged");

        const ReplayResult overdraw = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"absorbHurtParam":"{\"reduceShieldBuffMap\":\"buffC#20\"}"}}]}]})json"),
            rules);
        const EntityRuntime* overdrawEntity = findEntity(s, "enemy-1");
        Check(overdraw.ok && overdrawEntity != nullptr && overdrawEntity->shieldValue == -5 &&
                  overdraw.events.size() == 1 &&
                  overdraw.events[0].value("reduceShield", 0) == 20,
              "replay absorb: shield subtraction is not clamped and can go negative");
    }

    // ---- Round 27: absorbHurtParam team-share shield (buff actInfo 1125) --------------
    {
        BattleRuntime s = initial;
        const ReplayResult add = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":5,"buff":{"uid":"7001","buffId":9001,"actInfo":[{"actId":1125,"param":[30]},{"actId":1125,"param":[10]},{"actId":9999,"param":[5]}]}}]}]})json"),
            rules);
        Check(add.ok && s.buffOwners.contains("s:7001") && s.buffOwners.at("s:7001") == "ally-1",
              "replay team-share: effect 5 registers buffDict owner for uid 7001");
        const ReplayResult absorb = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"damage":0,"reduceHp":0,"absorbHurtParam":"{\"reduceTeamShareShieldBuffMap\":\"7001#12|missing#5\"}"}}]}]})json"),
            rules);
        const EntityRuntime* ally = findEntity(s, "ally-1");
        const Json* buff = nullptr;
        if (ally != nullptr)
        {
            const auto it = ally->buffs.find("s:7001");
            if (it != ally->buffs.end())
            {
                buff = &it->second;
            }
        }
        Check(absorb.ok && buff != nullptr && buff->at("actInfo").at(0).at("param").at(0) == 18 &&
                  buff->at("actInfo").at(1).at("param").at(0) == -2 &&
                  buff->at("actInfo").at(2).at("param").at(0) == 5 &&
                  absorb.events.size() == 1 &&
                  absorb.events[0].value("reduceTeamShareShield", 0) == 24 &&
                  absorb.events[0].value("reduceShield", 0) == 0,
              "replay team-share: both actId 1125 params decrease by 12, missing uid ignored, sum=24");
        const ReplayResult del56 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":56,"buff":{"uid":"7001"}}]}]})json"),
            rules);
        const ReplayResult staleAbsorb = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"absorbHurtParam":"{\"reduceTeamShareShieldBuffMap\":\"7001#3\"}"}}]}]})json"),
            rules);
        const EntityRuntime* noLiveBuff = findEntity(s, "ally-1");
        Check(del56.ok && noLiveBuff != nullptr && noLiveBuff->buffs.empty() &&
                  s.buffDict.contains("s:7001") && staleAbsorb.ok && staleAbsorb.events.size() == 1 &&
                  staleAbsorb.events[0].value("reduceTeamShareShield", 0) == 6 &&
                  s.buffDict.at("s:7001").at("actInfo").at(0).at("param").at(0) == 15 &&
                  s.buffDict.at("s:7001").at("actInfo").at(1).at("param").at(0) == -5,
              "replay team-share: effect 56 removes live buff but buffDict copy still absorbs");
        const ReplayResult del = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":5,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":6,"buff":{"uid":"7001"}}]}]})json"),
            rules);
        const ReplayResult afterDelete = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":6,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"absorbHurtParam":"{\"reduceTeamShareShieldBuffMap\":\"7001#5\"}"}}]}]})json"),
            rules);
        Check(del.ok && s.buffOwners.empty() && s.buffDict.empty() && afterDelete.ok &&
                  afterDelete.events.size() == 1 &&
                  afterDelete.events[0].value("reduceTeamShareShield", 0) == 0,
              "replay team-share: effect 6 removes buffDict registration; later map entry is a no-op");
    }

    // ---- Round 84: hurtInfo attribution fields --------------------------------
    {
        BattleRuntime s = initial;
        const ReplayResult attributed = ApplyRoundPacket(
            s,
            re1999::Json::parse(
                R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":1,"fromId":"ally-1","toId":"enemy-1","actId":30660111,"actEffect":[{"effectType":2,"targetId":"enemy-1","hurtInfo":{"damage":100,"reduceHp":-80,"hurtEffect":3,"damageFromType":3,"fromUid":"ally-1","skillId":30660111,"effectId":42,"configEffect":7,"buffActId":9,"buffUid":"buff-x","hurtMergeFlag":1,"careerRestraint":2,"assassinate":1,"immunityFromType":0,"toughnessValue":0,"toughnessPoint":0}}]}]})json"),
            rules);
        Check(attributed.ok && attributed.events.size() == 1 &&
                  attributed.events[0].value("hpAfter", 0) == 11574 &&
                  attributed.events[0].value("hurtEffect", 0) == 3 &&
                  attributed.events[0].value("critical", false) &&
                  attributed.events[0].value("damageFromType", 0) == 3 &&
                  attributed.events[0].value("fromUid", std::string()) == "ally-1" &&
                  attributed.events[0].value("skillId", 0) == 30660111 &&
                  attributed.events[0].value("effectId", 0) == 42 &&
                  attributed.events[0].value("configEffect", 0) == 7 &&
                  attributed.events[0].value("buffActId", 0) == 9 &&
                  attributed.events[0].value("buffUid", std::string()) == "buff-x" &&
                  attributed.events[0].value("hurtMergeFlag", 0) == 1 &&
                  attributed.events[0].value("careerRestraint", 0) == 2 &&
                  attributed.events[0].value("assassinate", 0) == 1 &&
                  attributed.events[0].value("immunityFromType", 0) == 0,
              "replay hurtInfo: preserves attribution fields and derives critical from hurtEffect");
        const ReplayResult numericIds = ApplyRoundPacket(
            s,
            re1999::Json::parse(
                R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":130,"targetId":"enemy-1","hurtInfo":{"damage":5,"reduceHp":0,"hurtEffect":130,"fromUid":123,"buffUid":456}}]}]})json"),
            rules);
        Check(numericIds.ok && numericIds.events.size() == 1 &&
                  numericIds.events[0].value("critical", true) == false &&
                  numericIds.events[0].value("fromUid", -1) == 123 &&
                  numericIds.events[0].value("buffUid", -1) == 456,
              "replay hurtInfo: accepts numeric fromUid/buffUid and leaves non-crit hurtEffect false");

        for (const auto& [key, value] : std::vector<std::pair<const char*, re1999::Json>>{
                 {"hurtEffect", "3"},
                 {"damageFromType", "buff"},
                 {"fromUid", re1999::Json::object()},
                 {"buffUid", false},
                 {"hurtMergeFlag", "1"},
             })
        {
            BattleRuntime bad = initial;
            re1999::Json packet = re1999::Json::parse(
                R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":2,"targetId":"enemy-1","hurtInfo":{"damage":10,"reduceHp":-10}}]}]})json");
            packet["fightStep"][0]["actEffect"][0]["hurtInfo"][key] = value;
            const ReplayResult rejected = ApplyRoundPacket(bad, packet, rules);
            Check(!rejected.ok && hasCode(rejected.errors, "INVALID_FIELD") &&
                      bad.entities.at(1).currentHp == initial.entities.at(1).currentHp,
                  std::string("replay hurtInfo rejects invalid type for ") + key);
        }
    }

    // ---- Round 28: 233 ENTERFIGHTDEAL, 258 ZXQREMOVECARD, buff-update aliases -------
    {
        BattleRuntime s = initial;
        const ReplayResult enter = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":233}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(enter.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660112 &&
                  enter.events.size() == 1 && enter.events[0].value("effectType", 0) == 233 &&
                  enter.events[0].value("group", 0) == 1,
              "effect 233 distributes beforeCards1 and combines like effect 59");
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        const ReplayResult cut = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":258,"teamType":1,"effectNum":2}]}]})json"),
            rules);
        Check(seed.ok && cut.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 && cut.events.size() == 1 &&
                  cut.events[0].value("kind", std::string()) == "hand-remove" &&
                  cut.events[0].value("handIndex", 0) == 2 &&
                  !cut.events[0].contains("handSizeAfterCombine"),
              "effect 258 removes hand[2] without combining even on fightVersion=3");
        const ReplayResult skip258 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":258,"teamType":2,"effectNum":1}]}]})json"),
            rules);
        Check(skip258.ok && s.hand.size() == 2 && hasCode(skip258.skipped, "SKIPPED_OTHER_SIDE_HAND_EFFECT"),
              "effect 258 skips teamType=EnemySide unconditionally");

        const ReplayResult addBuff = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":5,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":5,"buff":{"uid":"8001","buffId":9002,"count":1}}]}]})json"),
            rules);
        const ReplayResult updates = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":6,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":234,"buff":{"uid":"8001","buffId":9002,"count":2}},{"targetId":"ally-1","effectType":306,"buff":{"uid":"8001","buffId":9002,"count":3}},{"targetId":"ally-1","effectType":326,"buff":{"uid":"8001","buffId":9002,"count":4}}]}]})json"),
            rules);
        const EntityRuntime* ally = findEntity(s, "ally-1");
        Check(addBuff.ok && updates.ok && updates.events.size() == 3 &&
                  updates.events[0].value("effectType", 0) == 234 &&
                  updates.events[1].value("effectType", 0) == 306 &&
                  updates.events[2].value("effectType", 0) == 326 &&
                  ally != nullptr && ally->buffs.at("s:8001").at("count") == 4 &&
                  s.buffDict.at("s:8001").at("count") == 4,
              "effects 234/306/326 update the live buff and registered buffDict copy");
    }

    // ---- Round 29: 157 BFSGUSECARD, 360 whole-hand alias, 369/370 toughness ---------
    {
        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        const ReplayResult cut = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":157,"teamType":1,"effectNum":2}]}]})json"),
            rules);
        Check(seed.ok && cut.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 && cut.events.size() == 1 &&
                  cut.events[0].value("kind", std::string()) == "hand-remove" &&
                  cut.events[0].value("handIndex", 0) == 2 &&
                  !cut.events[0].contains("handSizeAfterCombine"),
              "effect 157 removes hand[2] without combining even on fightVersion=3");
        const ReplayResult skip157 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":157,"teamType":2,"effectNum":1}]}]})json"),
            rules);
        Check(skip157.ok && s.hand.size() == 2 && hasCode(skip157.skipped, "SKIPPED_OTHER_SIDE_HAND_EFFECT"),
              "effect 157 skips teamType=EnemySide on fightVersion=3");
        const ReplayResult replace360 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":360,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        Check(replace360.ok && s.hand.size() == 3 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 && s.hand[2].skillId == 30660121,
              "effect 360 replaces the whole hand via effect-154 semantics without combining");

        BattleRuntime t = initial;
        const ReplayResult breakTarget = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"toughnessValue":4,"toughnessPoint":2,"broken":true}}]}]})json"),
            rules);
        const ReplayResult recover = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":369,"reserveStr":"7,9"}]}]})json"),
            rules);
        const ReplayResult change = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":370,"reserveStr":"3,-2"}]}]})json"),
            rules);
        const EntityRuntime* target = findEntity(t, "enemy-1");
        Check(breakTarget.ok && recover.ok && change.ok && target != nullptr &&
                  target->toughnessPoint == 10 && target->toughnessValue == 7 && !target->isBroken &&
                  recover.events.size() == 1 &&
                  recover.events[0].value("kind", std::string()) == "toughness-recover" &&
                  recover.events[0].value("toughnessPointAfter", 0) == 7 &&
                  recover.events[0].value("toughnessValueAfter", 0) == 9 &&
                  !recover.events[0].value("brokenAfter", true) &&
                  change.events.size() == 1 &&
                  change.events[0].value("kind", std::string()) == "toughness-change" &&
                  change.events[0].value("toughnessPointAfter", 0) == 10 &&
                  change.events[0].value("toughnessValueAfter", 0) == 7,
              "effects 369/370 set and add toughnessPoint/toughnessValue; 369 clears isBroken");
        const ReplayResult badReserve = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":370,"reserveStr":"1"}]}]})json"),
            rules);
        const EntityRuntime* unchanged = findEntity(t, "enemy-1");
        Check(!badReserve.ok && hasCode(badReserve.errors, "INVALID_FIELD") && unchanged != nullptr &&
                  unchanged->toughnessPoint == 10 && unchanged->toughnessValue == 7,
              "effect 370 rejects a reserveStr without two integers and leaves state unchanged");
    }

    // ---- Round 30: 97 CHANGECAREER, 141 CHANGETOTEMPCARD, 174 NOTIFYUPGRADEHERO -----
    {
        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111}]}]}]})json"),
            rules);
        const ReplayResult mark = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":141,"teamType":1,"reserveStr":"1#3"}]}]})json"),
            rules);
        Check(seed.ok && mark.ok && s.hand.size() == 3 && s.hand[0].tempCard && !s.hand[1].tempCard &&
                  s.hand[2].tempCard && mark.events.size() == 1 &&
                  mark.events[0].value("kind", std::string()) == "hand-temp-mark" &&
                  mark.events[0].at("markedIndexes").size() == 2 &&
                  BattleStateToJson(s).at("hand").at(0).value("tempCard", false),
              "effect 141 marks hand[1]/hand[3] tempCard=true without combining");

        BattleRuntime combineState = initial;
        const ReplayResult seedTwo = ApplyRoundPacket(
            combineState,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111}]}]}]})json"),
            rules);
        const ReplayResult markTwo = ApplyRoundPacket(
            combineState,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":141,"teamType":1,"reserveStr":"1#2"}]}]})json"),
            rules);
        const ReplayResult compose = ApplyRoundPacket(
            combineState,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":153}]}]})json"),
            rules);
        Check(seedTwo.ok && markTwo.ok && compose.ok && combineState.hand.size() == 1 &&
                  combineState.hand[0].skillId == 30660112 && !combineState.hand[0].tempCard,
              "Combining two tempCard cards resets tempCard=false (FightCardModel L496)");

        BattleRuntime t = initial;
        const ReplayResult stateChange = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":97,"effectNum":5},{"targetId":"enemy-1","effectType":174,"effectNum":3066}]}]})json"),
            rules);
        const EntityRuntime* enemy = findEntity(t, "enemy-1");
        const re1999::Json stateJson = BattleStateToJson(t);
        Check(stateChange.ok && enemy != nullptr && enemy->career == 5 &&
                  enemy->canUpgradeIds.contains(3066) && stateChange.events.size() == 2 &&
                  stateChange.events[0].value("kind", std::string()) == "career-change" &&
                  stateChange.events[0].value("careerBefore", -1) == 0 &&
                  stateChange.events[0].value("careerAfter", 0) == 5 &&
                  stateChange.events[1].value("kind", std::string()) == "notify-upgrade-hero" &&
                  stateChange.events[1].value("added", false) &&
                  stateJson.at("entities").at(1).value("career", 0) == 5 &&
                  stateJson.at("entities").at(1).at("canUpgradeIds").at(0) == 3066,
              "effects 97/174 set career and canUpgradeIds and expose them in BattleState");
    }

    // ---- Round 31: 214 overflow bank, 291 polarization, 356 max round, 368 weak careers
    {
        BattleRuntime s = initial;
        const ReplayResult first = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":291,"effectNum":3},{"effectType":356,"effectNum":2},{"targetId":"enemy-1","effectType":368,"reserveStr":"1,2,3"},{"targetId":"enemy-1","effectType":5,"buff":{"uid":"9001","buffId":9100,"count":1}},{"targetId":"enemy-1","effectType":214,"effectNum":7,"buff":{"uid":"9001","buffId":9100,"count":2}}]}]})json"),
            rules);
        const EntityRuntime* enemy = findEntity(s, "enemy-1");
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(first.ok && s.simplePolarizationLevel == 3 && s.maxRoundOffset == 2 &&
                  enemy != nullptr && enemy->weakCareers == std::vector<std::int64_t>({1, 2, 3}) &&
                  enemy->storedExPoint == 7 && enemy->buffs.at("s:9001").at("count") == 2 &&
                  s.buffDict.at("s:9001").at("count") == 2 && first.events.size() == 5 &&
                  first.events[2].value("kind", std::string()) == "career-weak-set" &&
                  first.events[4].value("kind", std::string()) == "ex-point-overflow-bank" &&
                  first.events[4].value("buffUpdated", false) &&
                  stateJson.value("simplePolarizationLevel", 0) == 3 &&
                  stateJson.value("maxRoundOffset", 0) == 2 &&
                  stateJson.at("entities").at(1).value("storedExPoint", 0) == 7 &&
                  stateJson.at("entities").at(1).at("weakCareers").size() == 3,
              "effects 214/291/356/368 apply state, sync updated buff, and serialize BattleState");
        const ReplayResult second = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":368,"reserveStr":""},{"targetId":"enemy-1","effectType":214,"effectNum":5}]}]})json"),
            rules);
        const EntityRuntime* after = findEntity(s, "enemy-1");
        Check(second.ok && after != nullptr && after->weakCareers.empty() && after->storedExPoint == 12 &&
                  second.events.size() == 2 &&
                  second.events[0].at("weakCareersAfter").empty() &&
                  second.events[1].value("storedExPointBefore", 0) == 7 &&
                  second.events[1].value("storedExPointAfter", 0) == 12,
              "effect 368 empty list clears weakCareers; effect 214 without buff adds storedExPoint");
    }

    // ---- Round 32: 91 EXPOINTMAXADD / 113 EXSKILLPOINTCHANGE ------------------------
    {
        BattleRuntime s = initial;
        const ReplayResult first = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":91,"effectNum":2},{"targetId":"enemy-1","effectType":113,"effectNum":-1}]}]})json"),
            rules);
        const EntityRuntime* enemy = findEntity(s, "enemy-1");
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(first.ok && enemy != nullptr && enemy->exPointType == 0 && enemy->expointMaxAdd == 2 &&
                  enemy->exSkillPointChange == -1 && first.events.size() == 2 &&
                  first.events[0].value("kind", std::string()) == "ex-point-max-add" &&
                  first.events[0].value("after", 0) == 2 &&
                  first.events[1].value("kind", std::string()) == "ex-skill-point-change" &&
                  first.events[1].value("after", 0) == -1 &&
                  stateJson.at("entities").at(1).value("expointMaxAdd", 0) == 2 &&
                  stateJson.at("entities").at(1).value("exSkillPointChange", 0) == -1,
              "effects 91/113 update Common exPoint fields and serialize BattleState");
        for (EntityRuntime& modifiable : s.entities)
        {
            if (modifiable.entityId == "enemy-1")
            {
                modifiable.exPointType = 1;
            }
        }
        const ReplayResult skipped = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":91,"effectNum":5},{"targetId":"enemy-1","effectType":113,"effectNum":5}]}]})json"),
            rules);
        const EntityRuntime* after = findEntity(s, "enemy-1");
        Check(skipped.ok && after != nullptr && after->expointMaxAdd == 2 &&
                  after->exSkillPointChange == -1 && skipped.events.empty() &&
                  hasCode(skipped.skipped, "SKIPPED_NON_COMMON_EXPOINT"),
              "effects 91/113 skip non-Common exPointType without changing state");
    }

    // ---- Round 33: 127 POWERMAXADD / 128 POWERCHANGE / 295 POWERINFOCHANGE -----------
    {
        BattleRuntime s = initial;
        for (EntityRuntime& entity : s.entities)
        {
            if (entity.entityId == "enemy-1")
            {
                entity.powerInfos[1] = PowerInfoState{1, 2, 10};
            }
        }
        const ReplayResult update = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":127,"configEffect":1,"effectNum":5},{"targetId":"enemy-1","effectType":128,"configEffect":1,"effectNum":3},{"targetId":"enemy-1","effectType":295,"powerInfo":{"powerId":2,"num":7,"max":9}}]}]})json"),
            rules);
        const EntityRuntime* enemy = findEntity(s, "enemy-1");
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(update.ok && enemy != nullptr && enemy->powerInfos.at(1).num == 5 &&
                  enemy->powerInfos.at(1).max == 15 && enemy->powerInfos.at(2).num == 7 &&
                  enemy->powerInfos.at(2).max == 9 && update.events.size() == 3 &&
                  update.events[0].value("kind", std::string()) == "power-max-add" &&
                  update.events[1].value("kind", std::string()) == "power-change" &&
                  update.events[2].value("kind", std::string()) == "power-info-change" &&
                  stateJson.at("entities").at(1).at("powerInfos").size() == 2 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(0).value("powerId", 0) == 1 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(0).value("num", 0) == 5 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(0).value("max", 0) == 15 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(1).value("powerId", 0) == 2 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(1).value("num", 0) == 7 &&
                  stateJson.at("entities").at(1).at("powerInfos").at(1).value("max", 0) == 9,
              "effects 127/128/295 update powerInfos and serialize sorted BattleState array");
        const ReplayResult invalid = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":295}]}]})json"),
            rules);
        Check(!invalid.ok && hasCode(invalid.errors, "MISSING_FIELD") && enemy != nullptr &&
                  enemy->powerInfos.at(1).max == 15,
              "effect 295 without powerInfo is rejected atomically");
    }

    // ---- Round 34: 338 CHANGECARDENERGY, 349 buff-update alias, 354/363 indicators ---
    {
        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        const ReplayResult energy = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":338,"reserveStr":"1#3|2#-1"}]}]})json"),
            rules);
        Check(seed.ok && energy.ok && s.hand.size() == 2 && s.hand[0].energy == 3 &&
                  s.hand[1].energy == -1 && energy.events.size() == 1 &&
                  energy.events[0].value("kind", std::string()) == "card-energy-change" &&
                  energy.events[0].at("changes").size() == 2,
              "effect 338 applies index#delta energy changes without combining");
        const ReplayResult badEnergy = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":338,"reserveStr":"1"}]}]})json"),
            rules);
        Check(!badEnergy.ok && hasCode(badEnergy.errors, "INVALID_FIELD") &&
                  s.hand[0].energy == 3 && s.hand[1].energy == -1,
              "effect 338 rejects malformed reserveStr atomically");
        const ReplayResult buff = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":5,"buff":{"uid":"9002","buffId":9101,"count":1}},{"targetId":"ally-1","effectType":349,"buff":{"uid":"9002","buffId":9101,"count":2}}]}]})json"),
            rules);
        const EntityRuntime* ally = findEntity(s, "ally-1");
        Check(buff.ok && ally != nullptr && ally->buffs.at("s:9002").at("count") == 2 &&
                  s.buffDict.at("s:9002").at("count") == 2 && buff.events.size() == 2 &&
                  buff.events[1].value("kind", std::string()) == "buff-update" &&
                  buff.events[1].value("effectType", 0) == 349,
              "effect 349 updates an existing buff and syncs buffDict like effect 7");
        const ReplayResult indicators = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":354,"effectNum":5},{"effectType":363,"targetId":"4","effectNum":3},{"effectType":363,"targetId":"4","effectNum":2}]}]})json"),
            rules);
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(indicators.ok && s.indicatorDict.at(166) == 5 && s.indicatorDict.at(4) == 5 &&
                  indicators.events.size() == 3 &&
                  indicators.events[0].value("kind", std::string()) == "indicator-change" &&
                  indicators.events[0].value("indicatorId", 0) == 166 &&
                  indicators.events[1].value("indicatorId", 0) == 4 &&
                  indicators.events[2].value("after", 0) == 5 &&
                  stateJson.at("indicators").size() == 2 &&
                  stateJson.at("indicators").at(0).value("id", 0) == 4 &&
                  stateJson.at("indicators").at(0).value("num", 0) == 5 &&
                  stateJson.at("indicators").at(1).value("id", 0) == 166 &&
                  stateJson.at("indicators").at(1).value("num", 0) == 5,
              "effects 354/363 update indicatorDict and serialize sorted BattleState indicators");
    }

    // ---- Round 35: 117 INDICATORCHANGE / 350 BUFFACTINFOUPDATE -----------------------
    {
        BattleRuntime s = initial;
        const ReplayResult indicators = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":117,"targetId":"168","configEffect":60016,"effectNum":5},{"effectType":117,"targetId":"168","configEffect":60016,"effectNum":7},{"effectType":117,"targetId":"10","configEffect":60016,"effectNum":4},{"effectType":117,"targetId":"10","configEffect":60016,"effectNum":2},{"effectType":117,"targetId":"10","configEffect":60017}]}]})json"),
            rules);
        Check(indicators.ok && s.indicatorDict.at(168) == 12 && !s.indicatorDict.contains(10) &&
                  indicators.events.size() == 5 &&
                  indicators.events[0].value("after", 0) == 5 &&
                  indicators.events[1].value("after", 0) == 12 &&
                  indicators.events[2].value("after", 0) == 4 &&
                  indicators.events[3].value("after", 0) == 2 &&
                  indicators.events[4].value("mode", std::string()) == "clear",
              "effect 117 adds special indicator ids, sets other ids, and clears with configEffect 60017");

        BattleRuntime b = initial;
        const ReplayResult addBuff = ApplyRoundPacket(
            b,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":5,"buff":{"uid":"9003","buffId":9102,"actInfo":[{"actId":1131,"strParam":"1#old","param":[1]},{"actId":1200,"strParam":"x","param":[9]}]}}]}]})json"),
            rules);
        const ReplayResult update = ApplyRoundPacket(
            b,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":350,"reserveId":"9003","buffActInfo":{"actId":1131,"strParam":"1#new","param":[2]}},{"targetId":"ally-1","effectType":350,"reserveId":"9003","buffActInfo":{"actId":1200,"strParam":"y","param":[7]}},{"targetId":"ally-1","effectType":350,"reserveId":"9003","buffActInfo":{"actId":1300,"strParam":"z","param":[3]}},{"targetId":"ally-1","effectType":350,"reserveId":"9003","buffActInfo":{"actId":1131,"strParam":"2#other","param":[4]}}]}]})json"),
            rules);
        const EntityRuntime* ally = findEntity(b, "ally-1");
        const Json* buff = nullptr;
        if (ally != nullptr)
        {
            const auto it = ally->buffs.find("s:9003");
            if (it != ally->buffs.end())
            {
                buff = &it->second;
            }
        }
        Check(addBuff.ok && update.ok && buff != nullptr &&
                  buff->at("actInfo").size() == 4 &&
                  buff->at("actInfo").at(0).at("strParam") == "1#new" &&
                  buff->at("actInfo").at(0).at("param").at(0) == 2 &&
                  buff->at("actInfo").at(1).at("strParam") == "y" &&
                  buff->at("actInfo").at(1).at("param").at(0) == 7 &&
                  buff->at("actInfo").at(2).at("actId") == 1300 &&
                  buff->at("actInfo").at(3).at("strParam") == "2#other" &&
                  b.buffDict.at("s:9003").at("actInfo").size() == 4 && update.events.size() == 4 &&
                  update.events[0].value("updated", false) &&
                  update.events[1].value("updated", false) &&
                  update.events[2].value("appended", false) &&
                  update.events[3].value("appended", false),
              "effect 350 updates matching actInfo (1131 compares strParam prefix), appends new ones, and syncs buffDict");
    }

    // ---- Round 36: 375 toughness reset, 378 insert hand, 381 counter, 389 status ----
    {
        BattleRuntime t = initial;
        const ReplayResult broken = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":2,"hurtInfo":{"reduceHp":0,"toughnessValue":4,"toughnessPoint":2,"broken":true}}]}]})json"),
            rules);
        const ReplayResult reset1 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":375,"reserveStr":"7,9|0"}]}]})json"),
            rules);
        const ReplayResult reset2 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":375,"reserveStr":"3,4|0|1"}]}]})json"),
            rules);
        const ReplayResult reset3 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":375,"reserveStr":""}]}]})json"),
            rules);
        const EntityRuntime* enemy = findEntity(t, "enemy-1");
        Check(broken.ok && reset1.ok && reset2.ok && reset3.ok && enemy != nullptr &&
                  enemy->toughnessPoint == 0 && enemy->toughnessValue == 0 && !enemy->isBroken &&
                  reset1.events[0].value("toughnessPointAfter", 0) == 7 &&
                  reset1.events[0].value("toughnessValueAfter", 0) == 9 &&
                  !reset1.events[0].value("brokenAfter", true) &&
                  reset2.events[0].value("toughnessPointAfter", 0) == 3 &&
                  reset2.events[0].value("toughnessValueAfter", 0) == 4 &&
                  reset2.events[0].value("brokenAfter", false) &&
                  reset3.events[0].value("kind", std::string()) == "toughness-reset",
              "effect 375 resets toughness from point,value|brokenFlag and clears on empty reserveStr");

        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        const ReplayResult insert = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":378,"teamType":1,"effectNum":2,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(seed.ok && insert.ok && s.hand.size() == 3 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 && s.hand[2].skillId == 30660121 &&
                  insert.events[0].value("kind", std::string()) == "hand-insert" &&
                  insert.events[0].value("insertIndex", 0) == 2,
              "effect 378 inserts cardInfo at 1-based index 2 without combining A,A");
        const ReplayResult misc = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":381,"effectNum":5,"reserveStr":"abc"},{"effectType":381,"effectNum":5,"reserveStr":"def"},{"targetId":"enemy-1","effectType":389,"effectNum":2}]}]})json"),
            rules);
        const EntityRuntime* statusEnemy = findEntity(s, "enemy-1");
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(misc.ok && s.counterDict.at(5) == "def" && misc.events.size() == 3 &&
                  misc.events[0].value("kind", std::string()) == "counter-change" &&
                  misc.events[1].value("before", std::string()) == "abc" &&
                  misc.events[1].value("after", std::string()) == "def" &&
                  misc.events[2].value("kind", std::string()) == "entity-status-update" &&
                  statusEnemy != nullptr && statusEnemy->status == 2 && statusEnemy->dead &&
                  stateJson.at("counters").size() == 1 &&
                  stateJson.at("counters").at(0).value("id", 0) == 5 &&
                  stateJson.at("counters").at(0).value("value", std::string()) == "def" &&
                  stateJson.at("entities").at(1).value("status", 0) == 2,
              "effects 381/389 set counters and status/dead and serialize BattleState");
        const ReplayResult revive = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"enemy-1","effectType":389,"effectNum":0}]}]})json"),
            rules);
        const EntityRuntime* reset = findEntity(s, "enemy-1");
        Check(revive.ok && reset != nullptr && reset->status == 0 && !reset->dead,
              "effect 389 status Normal clears dead flag in the engine projection");
    }

    // ---- Round 37: 247/248 deck count, 310 deck set, 330 fight params ----------------
    {
        BattleRuntime s = initial;
        const ReplayResult deck = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":247,"cardInfoList":[{},{},{}]},{"effectType":247,"cardInfoList":[]},{"effectType":248,"cardInfoList":[{},{}]},{"effectType":310,"effectNum":7},{"effectType":330,"reserveStr":"5#3|7#-2|5#4"}]}]})json"),
            rules);
        const re1999::Json stateJson = BattleStateToJson(s);
        Check(deck.ok && s.deckNum == 7 && s.fightParams.at(5) == 7 && s.fightParams.at(7) == -2 &&
                  deck.events.size() == 5 &&
                  deck.events[0].value("kind", std::string()) == "deck-num-change" &&
                  deck.events[0].value("after", 0) == 3 &&
                  deck.events[2].value("after", 0) == 1 &&
                  deck.events[3].value("kind", std::string()) == "deck-num-set" &&
                  deck.events[3].value("after", 0) == 7 &&
                  deck.events[4].value("kind", std::string()) == "fight-param-change" &&
                  deck.events[4].at("changes").size() == 3 &&
                  stateJson.value("deckNum", 0) == 7 &&
                  stateJson.at("fightParams").size() == 2 &&
                  stateJson.at("fightParams").at(0).value("id", 0) == 5 &&
                  stateJson.at("fightParams").at(0).value("value", 0) == 7 &&
                  stateJson.at("fightParams").at(1).value("id", 0) == 7 &&
                  stateJson.at("fightParams").at(1).value("value", 0) == -2,
              "effects 247/248/310/330 update deckNum and fightParams and serialize BattleState");
        const ReplayResult badParam = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":330,"reserveStr":"#"}]}]})json"),
            rules);
        Check(!badParam.ok && hasCode(badParam.errors, "INVALID_FIELD") && s.deckNum == 7 &&
                  s.fightParams.at(5) == 7,
              "effect 330 rejects malformed reserveStr atomically");
    }

    // ---- Round 38: 78/191 default cards, 188-190 rouge ex data, 272 PaTaScore, 283 finisher ----
    {
        BattleRuntime s = initial;
        const ReplayResult add = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":78,"teamType":1,"effectNum":30660111},{"effectType":191,"teamType":1,"effectNum":30660121}]}]})json"),
            rules);
        Check(add.ok && s.hand.size() == 2 && s.hand[0].uid == "0" && s.hand[0].skillId == 30660111 &&
                  s.hand[1].uid == "0" && s.hand[1].skillId == 30660121 &&
                  add.events.size() == 2 &&
                  add.events[0].value("kind", std::string()) == "hand-add-default-card" &&
                  add.events[1].value("skillId", 0) == 30660121 &&
                  add.events[1].value("handSizeAfter", 0) == 2,
              "effects 78/191 append uid-0 default cards without combining");
        const ReplayResult badAdd = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":78,"teamType":1}]}]})json"),
            rules);
        Check(!badAdd.ok && hasCode(badAdd.errors, "MISSING_FIELD") && s.hand.size() == 2,
              "effect 78 rejects missing effectNum atomically");
    }
    {
        BattleRuntime s = initial;
        const ReplayResult exResult = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":188,"effectNum":3},{"effectType":189,"effectNum":2},{"effectType":190,"effectNum":1},{"effectType":188,"effectNum":-1},{"effectType":272,"effectNum":5},{"effectType":272,"effectNum":3},{"effectType":272,"effectNum":-2},{"effectType":283,"playerFinisherInfo":{"type":1,"roundUseLimit":2,"skills":[{"id":101,"rank":2}]}}]}]})json"),
            rules);
        const re1999::Json exJson = BattleStateToJson(s);
        Check(exResult.ok && s.rougeMagicLimit == 2 && s.rougeMagic == 2 && s.rougeCoin == 1 &&
                  s.indicatorDict.at(165) == 6 && s.playerFinisherInfo.has_value() &&
                  exResult.events.size() == 8 &&
                  exResult.events[0].value("kind", std::string()) == "rouge-ex-change" &&
                  exResult.events[0].value("field", std::string()) == "magicLimit" &&
                  exResult.events[0].value("after", 0) == 3 &&
                  exResult.events[3].value("after", 0) == 2 &&
                  exResult.events[4].value("kind", std::string()) == "indicator-change" &&
                  exResult.events[4].value("indicatorId", 0) == 165 &&
                  exResult.events[4].value("after", 0) == 5 &&
                  exResult.events[6].value("after", 0) == 6 &&
                  exResult.events[7].value("kind", std::string()) == "player-finisher-info" &&
                  exJson.at("rougeExData").value("coin", 0) == 1 &&
                  exJson.at("rougeExData").value("magic", 0) == 2 &&
                  exJson.at("rougeExData").value("magicLimit", 0) == 2 &&
                  exJson.at("indicators").size() == 1 &&
                  exJson.at("indicators").at(0).value("id", 0) == 165 &&
                  exJson.at("indicators").at(0).value("num", 0) == 6 &&
                  exJson.at("playerFinisherInfo").value("type", 0) == 1 &&
                  exJson.at("playerFinisherInfo").at("skills").size() == 1,
              "effects 188/189/190/272/283 update rouge data, indicator 165, and finisher info");

        const ReplayResult replace = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":283,"playerFinisherInfo":{"type":2,"skills":[{"id":202}]}}]}]})json"),
            rules);
        Check(replace.ok && s.playerFinisherInfo.has_value() &&
                  !s.playerFinisherInfo->contains("roundUseLimit") &&
                  s.playerFinisherInfo->value("type", 0) == 2 &&
                  s.playerFinisherInfo->at("skills").at(0).value("id", 0) == 202,
              "effect 283 replaces playerFinisherInfo and removes stale keys");

        const ReplayResult clear = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":283,"playerFinisherInfo":null}]}]})json"),
            rules);
        Check(clear.ok && !s.playerFinisherInfo.has_value() &&
                  BattleStateToJson(s).at("playerFinisherInfo").is_null(),
              "effect 283 clears playerFinisherInfo when payload is null");

        const ReplayResult badInfo = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":283,"playerFinisherInfo":[]}]}]})json"),
            rules);
        Check(!badInfo.ok && hasCode(badInfo.errors, "INVALID_FIELD") && !s.playerFinisherInfo.has_value(),
              "effect 283 rejects non-object playerFinisherInfo atomically");
    }

    // ---- Round 39: 206/207/208 positions, 252 assist boss CD, 308/309 card heat ----
    {
        BattleRuntime s = initial;
        const ReplayResult posResult = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":206,"reserveStr":"enemy-1#2|enemy-2#3|missing#9|enemy-3#x"},{"effectType":207,"targetId":"enemy-1","effectNum":4,"reserveStr":"enemy-2#5"},{"effectType":208,"targetId":"enemy-3","effectNum":6,"reserveStr":"enemy-1"}]}]})json"),
            rules);
        const re1999::Json posJson = BattleStateToJson(s);
        const EntityRuntime* enemy1 = findEntity(s, "enemy-1");
        const EntityRuntime* enemy2 = findEntity(s, "enemy-2");
        const EntityRuntime* enemy3 = findEntity(s, "enemy-3");
        Check(posResult.ok && enemy1 != nullptr && enemy2 != nullptr && enemy3 != nullptr &&
                  enemy1->position == 1 && enemy2->position == 5 && enemy3->position == 6 &&
                  posResult.events.size() == 3 &&
                  posResult.events[0].value("kind", std::string()) == "entity-position-change" &&
                  posResult.events[0].at("changes").size() == 3 &&
                  posResult.events[1].at("changes").size() == 2 &&
                  posResult.events[2].at("changes").size() == 2 &&
                  posJson.at("entities").at(1).value("position", 0) == 1 &&
                  posJson.at("entities").at(2).value("position", 0) == 5 &&
                  posJson.at("entities").at(3).value("position", 0) == 6,
              "effects 206/207/208 set entity positions from target and reserveStr entries");

        const ReplayResult badPos = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":207,"targetId":"enemy-1","reserveStr":"enemy-2#9"}]}]})json"),
            rules);
        Check(!badPos.ok && hasCode(badPos.errors, "MISSING_FIELD") &&
                  findEntity(s, "enemy-1")->position == 1 && findEntity(s, "enemy-2")->position == 5,
              "effect 207 rejects missing effectNum atomically");

        const ReplayResult cdResult = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":252,"effectNum":3}]}]})json"),
            rules);
        const re1999::Json cdJson = BattleStateToJson(s);
        Check(cdResult.ok && s.paTaCurrCd.has_value() && *s.paTaCurrCd == 3 &&
                  cdResult.events.size() == 1 &&
                  cdResult.events[0].value("kind", std::string()) == "assist-boss-skill-cd" &&
                  cdResult.events[0].value("after", 0) == 3 &&
                  cdJson.value("paTaCurrCd", 0) == 3,
              "effect 252 sets assist boss skill CD and serializes paTaCurrCd");
    }
    {
        BattleRuntime h = initial;
        const ReplayResult heatResult = ApplyRoundPacket(
            h,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":308,"teamType":1,"cardHeatValue":{"id":2,"upperLimit":20,"lowerLimit":1,"value":8,"changeValue":2}},{"effectType":308,"teamType":1,"cardHeatValue":{"id":1,"upperLimit":10,"lowerLimit":0,"value":4,"changeValue":1}},{"effectType":308,"teamType":2,"cardHeatValue":{"id":1,"upperLimit":5,"lowerLimit":0,"value":5,"changeValue":0}},{"effectType":309,"teamType":1,"effectNum":1,"effectNum1":3},{"effectType":309,"teamType":2,"effectNum":1,"effectNum1":-2},{"effectType":309,"teamType":1,"effectNum":99,"effectNum1":10}]}]})json"),
            rules);
        const re1999::Json heatJson = BattleStateToJson(h);
        Check(heatResult.ok && h.cardHeat.at(1).at(1).value == 7 && h.cardHeat.at(1).at(2).value == 8 &&
                  h.cardHeat.at(2).at(1).value == 3 &&
                  heatResult.events.size() == 5 &&
                  heatResult.events[0].value("kind", std::string()) == "card-heat-init" &&
                  heatResult.events[3].value("kind", std::string()) == "card-heat-change" &&
                  heatResult.events[3].at("after").value("value", 0) == 7 &&
                  heatResult.events[4].at("after").value("value", 0) == 3 &&
                  heatJson.at("cardHeat").size() == 2 &&
                  heatJson.at("cardHeat").at(0).value("teamType", 0) == 1 &&
                  heatJson.at("cardHeat").at(0).at("values").size() == 2 &&
                  heatJson.at("cardHeat").at(0).at("values").at(0).value("id", 0) == 1 &&
                  heatJson.at("cardHeat").at(0).at("values").at(0).value("value", 0) == 7 &&
                  heatJson.at("cardHeat").at(0).at("values").at(1).value("id", 0) == 2 &&
                  heatJson.at("cardHeat").at(1).value("teamType", 0) == 2 &&
                  heatJson.at("cardHeat").at(1).at("values").at(0).value("value", 0) == 3,
              "effects 308/309 initialize card heat, add values, skip missing ids, and serialize sorted teams/ids");

        const ReplayResult badHeat = ApplyRoundPacket(
            h,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":308,"teamType":1,"cardHeatValue":{"id":1,"upperLimit":10,"value":"bad"}}]}]})json"),
            rules);
        Check(!badHeat.ok && hasCode(badHeat.errors, "INVALID_FIELD") && h.cardHeat.at(1).at(1).value == 7,
              "effect 308 rejects non-integer cardHeatValue fields atomically");
    }

    // ---- Round 40: 134/135/136 summoned, 167 buff alias, 275 team energy, 323 fight tasks ----
    {
        BattleRuntime s = initial;
        const ReplayResult summonedAdded = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":5,"targetId":"ally-1","buff":{"uid":"9100","buffId":9101,"count":1}},{"effectType":167,"targetId":"ally-1","buff":{"uid":"9100","buffId":9101,"count":2}},{"effectType":134,"targetId":"ally-1","summoned":{"summonedId":5001,"level":2,"uid":"sum1","fromUid":"ally-1"}},{"effectType":134,"targetId":"ally-1","summoned":{"summonedId":5001,"level":3,"uid":"sum1","fromUid":"ally-1"}},{"effectType":136,"targetId":"ally-1","reserveId":"sum1","effectNum":2},{"effectType":134,"targetId":"ally-1","summoned":{"summonedId":5002,"level":1,"uid":"sum2","fromUid":"ally-1"}}]}]})json"),
            rules);
        const EntityRuntime* allyEnt = findEntity(s, "ally-1");
        Check(summonedAdded.ok && allyEnt != nullptr && allyEnt->summoned.size() == 2 &&
                  allyEnt->summoned.at("s:sum1").value("level", 0) == 5 &&
                  allyEnt->summoned.at("s:sum2").value("level", 0) == 1 &&
                  s.buffDict.contains("s:9100") && s.buffDict.at("s:9100").value("count", 0) == 2 &&
                  summonedAdded.events.size() == 6 &&
                  summonedAdded.events[0].value("kind", std::string()) == "buff-add" &&
                  summonedAdded.events[1].value("kind", std::string()) == "buff-update" &&
                  summonedAdded.events[1].value("updated", false) &&
                  summonedAdded.events[2].value("kind", std::string()) == "summoned-add" &&
                  !summonedAdded.events[2].value("replaced", true) &&
                  summonedAdded.events[3].value("replaced", false) &&
                  summonedAdded.events[4].value("kind", std::string()) == "summoned-level-up" &&
                  summonedAdded.events[4].value("afterLevel", 0) == 5,
              "effects 134/136 add/replace/level summoned data; 167 updates buffs and buffDict");

        const ReplayResult summonedRemoved = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":135,"targetId":"ally-1","reserveId":"sum1"},{"effectType":135,"targetId":"ally-1","reserveId":"sum1"}]}]})json"),
            rules);
        const re1999::Json summonedJson = BattleStateToJson(s);
        const EntityRuntime* allyAfter = findEntity(s, "ally-1");
        Check(summonedRemoved.ok && allyAfter != nullptr && allyAfter->summoned.size() == 1 &&
                  !allyAfter->summoned.contains("s:sum1") && allyAfter->summoned.contains("s:sum2") &&
                  summonedRemoved.events.size() == 1 &&
                  summonedRemoved.events[0].value("kind", std::string()) == "summoned-del" &&
                  summonedJson.at("entities").at(0).at("summoned").size() == 1 &&
                  summonedJson.at("entities").at(0).at("summoned").at(0).value("uid", std::string()) == "sum2",
              "effect 135 removes an existing summoned uid, skips missing, and serializes summoned[]");

        const ReplayResult badSummoned = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":136,"targetId":"ally-1","effectNum":1}]}]})json"),
            rules);
        Check(!badSummoned.ok && hasCode(badSummoned.errors, "MISSING_FIELD") &&
                  findEntity(s, "ally-1")->summoned.size() == 1,
              "effect 136 rejects missing reserveId atomically");
    }
    {
        BattleRuntime t = initial;
        const ReplayResult tasksRound1 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":275,"effectNum":1,"effectNum1":5},{"effectType":275,"effectNum":2,"effectNum1":-3},{"effectType":275,"effectNum":9,"effectNum1":7},{"effectType":323,"fightTasks":[{"taskId":2,"status":1,"values":[{"x":1}]},{"taskId":1,"status":0,"values":[]}]}]}]})json"),
            rules);
        const re1999::Json taskJson = BattleStateToJson(t);
        Check(tasksRound1.ok && t.asfdMySideEnergy == 5 && t.asfdEnemySideEnergy == -3 &&
                  t.fightTasks.size() == 2 && t.fightTasks.at(2).value("status", 0) == 1 &&
                  t.fightTasks.at(2).at("values").size() == 1 &&
                  tasksRound1.events.size() == 3 &&
                  tasksRound1.events[0].value("kind", std::string()) == "team-energy-change" &&
                  tasksRound1.events[0].value("after", 0) == 5 &&
                  tasksRound1.events[1].value("after", 0) == -3 &&
                  tasksRound1.events[2].value("kind", std::string()) == "fight-task-update" &&
                  tasksRound1.events[2].at("taskIds").size() == 2 &&
                  taskJson.at("asfdEnergy").value("mySide", 0) == 5 &&
                  taskJson.at("asfdEnergy").value("enemySide", 0) == -3 &&
                  taskJson.at("fightTasks").size() == 2 &&
                  taskJson.at("fightTasks").at(0).value("taskId", 0) == 1 &&
                  taskJson.at("fightTasks").at(1).value("taskId", 0) == 2,
              "effects 275/323 update team energy and sorted fight tasks; unknown side is ignored");

        const ReplayResult tasksRound2 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":323,"fightTasks":[{"taskId":2,"status":3,"values":[{"x":2},{"x":3}]}]}]}]})json"),
            rules);
        Check(tasksRound2.ok && t.fightTasks.size() == 2 && t.fightTasks.at(1).value("status", 0) == 0 &&
                  t.fightTasks.at(2).value("status", 0) == 3 && t.fightTasks.at(2).at("values").size() == 2 &&
                  tasksRound2.events.size() == 1 &&
                  tasksRound2.events[0].at("taskIds").at(0).get<std::int64_t>() == 2,
              "effect 323 replaces only the listed task ids and keeps other tasks");

        const ReplayResult badTasks = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":323}]}]})json"),
            rules);
        Check(!badTasks.ok && hasCode(badTasks.errors, "MISSING_FIELD") &&
                  t.fightTasks.at(2).value("status", 0) == 3,
              "effect 323 rejects missing fightTasks atomically");
    }

    // ---- Round 41: 384-387 QTE info updates, 390/391 clue area add/remove ----
    {
        BattleRuntime s = initial;
        const ReplayResult qteRound1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":384,"teamType":1,"qteInfo":{"max":10,"energies":[1,2,3],"threshold":4,"status":1,"realMax":12}},{"effectType":385,"teamType":0,"qteInfo":{"max":20,"energies":[2],"threshold":5,"status":2}},{"effectType":386,"teamType":2,"qteInfo":{"max":30,"energies":[],"threshold":0,"status":0,"realMax":null}},{"effectType":387}]}]})json"),
            rules);
        const re1999::Json qteJson = BattleStateToJson(s);
        Check(qteRound1.ok && s.qteInfo.size() == 2 && s.qteInfo.at(1).value("max", 0) == 20 &&
                  s.qteInfo.at(1).at("energies").size() == 1 && s.qteInfo.at(1).value("threshold", 0) == 5 &&
                  s.qteInfo.at(1).value("status", 0) == 2 && s.qteInfo.at(1).at("realMax").is_null() &&
                  s.qteInfo.at(2).value("max", 0) == 30 && s.qteEnteredSecondStage &&
                  qteRound1.events.size() == 3 &&
                  qteRound1.events[0].value("kind", std::string()) == "qte-info-update" &&
                  qteRound1.events[0].value("status", 0) == 1 &&
                  !qteRound1.events[0].value("enteredSecondStage", true) &&
                  qteRound1.events[1].value("enteredSecondStage", false) &&
                  qteRound1.events[2].value("enteredSecondStage", false) &&
                  qteJson.at("qteInfo").size() == 2 &&
                  qteJson.at("qteInfo").at(0).value("teamType", 0) == 1 &&
                  qteJson.at("qteInfo").at(1).value("teamType", 0) == 2 &&
                  qteJson.value("qteEnteredSecondStage", false),
              "effects 384/385/386/387 update team QTE info, default teamType 0 to MySide, and track second stage");

        const ReplayResult qteRound2 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":387,"teamType":1,"qteInfo":{"max":20,"energies":[2,2],"threshold":6,"status":1,"realMax":13}}]}]})json"),
            rules);
        Check(qteRound2.ok && s.qteInfo.at(1).at("energies").size() == 2 &&
                  s.qteInfo.at(1).value("threshold", 0) == 6 &&
                  s.qteInfo.at(1).value("realMax", 0) == 13 && !s.qteEnteredSecondStage &&
                  qteRound2.events.size() == 1 &&
                  qteRound2.events[0].value("enteredSecondStage", true) == false,
              "effect 387 replaces QTE energies/fields and QTE_FIRST clears enteredSecondStage");

        const ReplayResult badQte = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":386,"teamType":1,"qteInfo":{"max":10,"energies":[1,"bad"]}}]}]})json"),
            rules);
        Check(!badQte.ok && hasCode(badQte.errors, "INVALID_FIELD") &&
                  s.qteInfo.at(1).at("energies").size() == 2 && !s.qteEnteredSecondStage,
              "QTE effects reject non-integer energies atomically");
    }
    {
        BattleRuntime c = initial;
        const ReplayResult clueRound1 = ApplyRoundPacket(
            c,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":390,"teamType":1,"cluePosition":{"position":2,"clues":[{"uid":"c1","entityUid":"ally-1","clueId":11},{"uid":7,"entityUid":"enemy-1","clueId":12}]}},{"effectType":390,"teamType":1,"cluePosition":{"position":2,"clues":[{"uid":"c1","entityUid":"ally-1","clueId":99},{"uid":"c2","entityUid":"ally-1","clueId":13}]}},{"effectType":390,"teamType":0,"cluePosition":{"position":1,"clues":[{"uid":"c1","entityUid":"ally-1","clueId":50}]}},{"effectType":390,"teamType":2,"cluePosition":{"position":3,"clues":[{"uid":"e1","entityUid":"enemy-1","clueId":21}]}}]}]})json"),
            rules);
        const re1999::Json clueJson = BattleStateToJson(c);
        Check(clueRound1.ok && c.clueArea.at(1).at(2).size() == 3 &&
                  c.clueArea.at(1).at(2).at("s:c1").value("clueId", 0) == 99 &&
                  c.clueArea.at(1).at(1).at("s:c1").value("clueId", 0) == 50 &&
                  c.clueArea.at(2).at(3).at("s:e1").value("clueId", 0) == 21 &&
                  clueRound1.events.size() == 4 &&
                  clueRound1.events[0].value("kind", std::string()) == "clue-add" &&
                  clueRound1.events[0].value("changedCount", 0) == 2 &&
                  clueRound1.events[1].value("changedCount", 0) == 2 &&
                  clueRound1.events[1].value("clueCountAfter", 0) == 3 &&
                  clueJson.at("clueArea").size() == 2 &&
                  clueJson.at("clueArea").at(0).value("teamType", 0) == 1 &&
                  clueJson.at("clueArea").at(0).at("cluePositions").size() == 2 &&
                  clueJson.at("clueArea").at(0).at("cluePositions").at(0).value("position", 0) == 1 &&
                  clueJson.at("clueArea").at(1).value("teamType", 0) == 2,
              "effects 390 adds clues, updates existing uids, defaults teamType 0, and serializes sorted positions");

        const ReplayResult clueRound2 = ApplyRoundPacket(
            c,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":391,"teamType":1,"cluePosition":{"position":2,"clues":[{"uid":"c1"},{"uid":"missing"}]}},{"effectType":391,"teamType":1,"cluePosition":{"position":99,"clues":[{"uid":"c1"}]}}]}]})json"),
            rules);
        Check(clueRound2.ok && c.clueArea.at(1).at(2).size() == 2 &&
                  !c.clueArea.at(1).at(2).contains("s:c1") &&
                  c.clueArea.at(1).at(2).contains("s:c2") && c.clueArea.at(1).at(2).contains("i:7") &&
                  clueRound2.events.size() == 1 &&
                  clueRound2.events[0].value("kind", std::string()) == "clue-remove" &&
                  clueRound2.events[0].value("changedCount", 0) == 1 &&
                  clueRound2.events[0].value("clueCountAfter", 0) == 3,
              "effect 391 removes existing clue uids, skips missing uids/positions, and keeps other clues");

        const ReplayResult badClue = ApplyRoundPacket(
            c,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":390,"teamType":1,"cluePosition":{"position":"bad","clues":[]}}]}]})json"),
            rules);
        Check(!badClue.ok && hasCode(badClue.errors, "INVALID_FIELD") &&
                  c.clueArea.at(1).at(2).size() == 2,
              "clue effects reject non-integer positions atomically");
    }

    // ---- Round 42: 251/256 progress, 273 act174 cards, 277 emitter energy, 361 music, 376 hand rotate ----
    {
        BattleRuntime s = initial;
        const ReplayResult progressRound1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":256,"buffActId":7,"effectNum":10,"effectNum1":3,"reserveStr":"12345"},{"effectType":251,"buffActId":7,"effectNum":4},{"effectType":256,"buffActId":7,"effectNum":20,"effectNum1":9,"reserveStr":""},{"effectType":251,"buffActId":7,"effectNum":1},{"effectType":251,"buffActId":0,"effectNum":6},{"effectType":256,"buffActId":0,"effectNum":5,"effectNum1":2,"reserveStr":"54321"},{"effectType":273,"cardInfoList":[{"uid":"enemy-1","skillId":222000311,"cardType":0},{"uid":"enemy-1","skillId":222000321}]}]}]})json"),
            rules);
        const re1999::Json progressJson = BattleStateToJson(s);
        Check(progressRound1.ok && s.progress == 6 && s.progressMax == 5 && s.progressDict.size() == 1 &&
                  s.progressDict.at(7).max == 20 && s.progressDict.at(7).value == 1 &&
                  s.progressDict.at(7).showId == 9 && !s.progressDict.at(7).skillId.has_value() &&
                  s.fightParams.at(1) == 54321 && s.fightParams.at(2) == 2 &&
                  s.act174EnemyCards.size() == 2 && s.act174EnemyCards[0].value("index", 0) == 1 &&
                  s.act174EnemyCards[1].value("index", 0) == 2 &&
                  progressRound1.events.size() == 7 &&
                  progressRound1.events[0].value("kind", std::string()) == "progress-init" &&
                  progressRound1.events[1].value("kind", std::string()) == "progress-change" &&
                  progressRound1.events[1].value("after", 0) == 4 &&
                  progressRound1.events[2].value("kind", std::string()) == "progress-init" &&
                  progressRound1.events[3].value("after", 0) == 1 &&
                  progressRound1.events[4].value("mode", std::string()) == "total" &&
                  progressRound1.events[5].value("after", 0) == 5 &&
                  progressRound1.events[6].value("kind", std::string()) == "act174-enemy-cards-set" &&
                  progressJson.value("progress", 0) == 6 && progressJson.value("progressMax", 0) == 5 &&
                  progressJson.at("progressDict").size() == 1 &&
                  progressJson.at("progressDict").at(0).at("skillId").is_null() &&
                  progressJson.at("act174EnemyCards").size() == 2 &&
                  progressJson.at("act174EnemyCards").at(1).value("index", 0) == 2,
              "effects 251/256 update progress/progressDict/fightParams and 273 stores indexed enemy cards");

        const ReplayResult progressRound2 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":251,"buffActId":99,"effectNum":3},{"effectType":273,"cardInfoList":[]}]}]})json"),
            rules);
        Check(progressRound2.ok && progressRound2.events.size() == 1 &&
                  progressRound2.events[0].value("kind", std::string()) == "act174-enemy-cards-set" &&
                  s.act174EnemyCards.empty() && s.progressDict.at(7).value == 1 && s.progress == 6,
              "effect 251 skips a missing progress id and 273 with an empty list clears enemy cards");

        const ReplayResult badProgress = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":256,"buffActId":7,"effectNum":5,"effectNum1":1,"reserveStr":"abc"}]}]})json"),
            rules);
        Check(!badProgress.ok && hasCode(badProgress.errors, "INVALID_FIELD") &&
                  s.progressDict.at(7).max == 20 && s.progressDict.at(7).value == 1,
              "effect 256 rejects non-integer reserveStr atomically");
    }
    {
        BattleRuntime t = initial;
        const ReplayResult musicRound1 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660111}},{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}},{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660111}},{"effectType":361,"teamType":1,"rouge2MusicInfo":{"queueMax":3,"musicNotes":[{"type":1,"blueValue":2},{"type":2,"blueValue":0}],"type2SkillIdStr":"1#30660111|2#30660121","type2SkillId":{"1":30660111,"2":30660121}}},{"effectType":277,"effectNum":1,"effectNum1":5},{"effectType":376,"effectNum":1,"effectNum1":3}]}]})json"),
            rules);
        const re1999::Json musicJson = BattleStateToJson(t);
        Check(musicRound1.ok && t.hand.size() == 3 && t.hand[0].skillId == 30660121 &&
                  t.hand[1].skillId == 30660111 && t.hand[2].skillId == 30660111 &&
                  t.rouge2MusicByTeam.size() == 1 &&
                  t.rouge2MusicByTeam.at(1).value("queueMax", 0) == 3 &&
                  t.rouge2MusicByTeam.at(1).at("musicNotes").size() == 2 &&
                  t.rouge2QueueMax == 3 && t.rouge2ServerMusicNotes.size() == 2 &&
                  !t.asfdEmitterMyEnergy.has_value() &&
                  musicRound1.events.size() == 5 &&
                  musicRound1.events[3].value("kind", std::string()) == "rouge2-music-change" &&
                  musicRound1.events[4].value("kind", std::string()) == "hand-rotate" &&
                  musicRound1.events[4].value("rotated", false) &&
                  musicJson.at("rouge2Music").size() == 1 &&
                  musicJson.at("rouge2Music").at(0).value("teamType", 0) == 1 &&
                  musicJson.value("rouge2QueueMax", 0) == 3 &&
                  musicJson.at("rouge2ServerMusicNotes").size() == 2 &&
                  musicJson.at("asfdEmitterEnergy").at("mySide").is_null(),
              "effect 361 stores team/global music info and 376 rotates the hand; 277 with no emitter info is no-op");

        t.asfdEmitterMyEnergy = 10;
        t.asfdEmitterEnemyEnergy = -2;
        const ReplayResult musicRound2 = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":277,"effectNum":1,"effectNum1":5},{"effectType":277,"effectNum":2,"effectNum1":-3},{"effectType":277,"effectNum":9,"effectNum1":7},{"effectType":376,"effectNum":3,"effectNum1":1}]}]})json"),
            rules);
        const re1999::Json emitterJson = BattleStateToJson(t);
        Check(musicRound2.ok && *t.asfdEmitterMyEnergy == 15 && *t.asfdEmitterEnemyEnergy == -5 &&
                  t.hand[0].skillId == 30660111 && t.hand[1].skillId == 30660121 &&
                  musicRound2.events.size() == 3 &&
                  musicRound2.events[0].value("kind", std::string()) == "emitter-energy-change" &&
                  musicRound2.events[0].value("after", 0) == 15 &&
                  musicRound2.events[1].value("after", 0) == -5 &&
                  musicRound2.events[2].value("kind", std::string()) == "hand-rotate" &&
                  musicRound2.events[2].value("rotated", false) &&
                  emitterJson.at("asfdEmitterEnergy").value("mySide", 0) == 15 &&
                  emitterJson.at("asfdEmitterEnergy").value("enemySide", 0) == -5,
              "effect 277 changes emitter energy only when present and side is 1/2; 376 rotates right");

        const ReplayResult badEmitter = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":277,"effectNum":1}]}]})json"),
            rules);
        Check(!badEmitter.ok && hasCode(badEmitter.errors, "MISSING_FIELD") &&
                  *t.asfdEmitterMyEnergy == 15 && t.hand[2].skillId == 30660111,
              "effect 277 rejects missing effectNum1 atomically");
    }

    // ---- Round 43: 265 assist boss, 325 entity remove, 345 survival health, 372/374/382 device area ----
    {
        BattleRuntime s = initial;
        s.survivalHeroHealth[1001] = 500;
        const ReplayResult bossRound1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":265,"assistBossInfo":{"currCd":2,"cfgCd":5,"formId":3,"skills":[{"skillId":20,"needPower":5,"powerLow":8,"powerHigh":10},{"skillId":10,"needPower":1,"powerLow":2,"powerHigh":4}]}},{"effectType":252,"effectNum":4},{"effectType":345,"effectNum":-100,"effectNum1":1001},{"effectType":345,"effectNum":20,"effectNum1":9999},{"effectType":325,"targetId":"enemy-3"},{"effectType":325,"targetId":"missing"}]}]})json"),
            rules);
        const re1999::Json bossJson = BattleStateToJson(s);
        Check(bossRound1.ok && s.paTaCurrCd.has_value() && *s.paTaCurrCd == 4 &&
                  s.paTaBossInfo.has_value() && s.paTaBossInfo->value("currCd", 0) == 4 &&
                  s.paTaBossInfo->value("cfgCd", 0) == 5 && s.paTaBossInfo->value("formId", 0) == 3 &&
                  s.paTaBossInfo->at("skills").size() == 2 &&
                  s.paTaBossInfo->at("skills").at(0).value("skillId", 0) == 10 &&
                  s.paTaBossInfo->at("skills").at(1).value("skillId", 0) == 20 &&
                  s.survivalHeroHealth.at(1001) == 400 && s.entities.size() == 3 &&
                  findEntity(s, "enemy-3") == nullptr &&
                  bossRound1.events.size() == 5 &&
                  bossRound1.events[0].value("kind", std::string()) == "assist-boss-skill-change" &&
                  bossRound1.events[1].value("kind", std::string()) == "assist-boss-skill-cd" &&
                  bossRound1.events[2].value("kind", std::string()) == "survival-health-change" &&
                  bossRound1.events[2].value("after", 0) == 400 &&
                  bossRound1.events[3].value("kind", std::string()) == "entity-remove" &&
                  bossRound1.events[3].value("removed", false) &&
                  bossRound1.events[4].value("removed", true) == false &&
                  bossJson.at("paTaBossInfo").value("currCd", 0) == 4 &&
                  bossJson.at("survivalHeroHealth").size() == 1 &&
                  bossJson.at("survivalHeroHealth").at(0).value("value", 0) == 400 &&
                  bossJson.at("entities").size() == 3,
              "effects 265/252/345/325 update boss info/CD, survival health, and remove entities");

        const ReplayResult badBoss = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":265,"assistBossInfo":{"skills":[]}}]}]})json"),
            rules);
        Check(!badBoss.ok && hasCode(badBoss.errors, "MISSING_FIELD") &&
                  s.paTaBossInfo->value("currCd", 0) == 4 && s.entities.size() == 3,
              "effect 265 rejects missing assistBossInfo fields atomically");
    }
    {
        BattleRuntime d = initial;
        const ReplayResult deviceRound1 = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":372,"teamType":1,"deviceAreaInfo":{"devices":[{"uid":"dev1"}],"powers":[{"id":1,"power":2},{"id":2,"power":5}],"clientPowerList":[],"showPowerList":[{"id":1,"power":0},{"id":2,"power":0}]}},{"effectType":374,"teamType":1,"reserveStr":"1#3|3#7"}]}]})json"),
            rules);
        const re1999::Json deviceJson = BattleStateToJson(d);
        const Json& area = d.deviceArea.at(1);
        Check(deviceRound1.ok && area.at("powers").size() == 3 &&
                  area.at("powers").at(0).value("power", 0) == 5 &&
                  area.at("powers").at(1).value("power", 0) == 5 &&
                  area.at("powers").at(2).value("id", 0) == 3 &&
                  area.at("powers").at(2).value("power", 0) == 7 &&
                  area.at("showPowerList").size() == 3 &&
                  area.at("showPowerList").at(0).value("power", 0) == 5 &&
                  area.at("showPowerList").at(1).value("power", 0) == 5 &&
                  area.at("showPowerList").at(2).value("power", 0) == 7 &&
                  deviceRound1.events.size() == 2 &&
                  deviceRound1.events[0].value("kind", std::string()) == "device-area-set" &&
                  deviceRound1.events[1].value("kind", std::string()) == "device-power-change" &&
                  deviceRound1.events[1].at("changes").size() == 2 &&
                  deviceJson.at("deviceArea").size() == 1 &&
                  deviceJson.at("deviceArea").at(0).value("teamType", 0) == 1 &&
                  deviceJson.at("deviceArea").at(0).at("info").at("showPowerList").at(2).value("power", 0) == 7,
              "effects 372/374 initialize device area and change/add power values with sorted showPowerList");

        const ReplayResult deviceRound2 = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":382,"teamType":1}]}]})json"),
            rules);
        Check(deviceRound2.ok && d.deviceArea.at(1).at("powers").at(0).value("power", 1) == 0 &&
                  d.deviceArea.at(1).at("powers").at(1).value("power", 1) == 0 &&
                  d.deviceArea.at(1).at("powers").at(2).value("power", 1) == 0 &&
                  d.deviceArea.at(1).at("showPowerList").at(0).value("power", 1) == 0 &&
                  d.deviceArea.at(1).at("showPowerList").at(2).value("power", 1) == 0 &&
                  deviceRound2.events.size() == 1 &&
                  deviceRound2.events[0].value("kind", std::string()) == "device-power-clear" &&
                  deviceRound2.events[0].value("clearedCount", 0) == 3,
              "effect 382 clears server/client device power and recomputes zero show powers");

        const ReplayResult badDevice = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":374,"teamType":1,"reserveStr":"bad"}]}]})json"),
            rules);
        Check(!badDevice.ok && hasCode(badDevice.errors, "INVALID_FIELD") &&
                  d.deviceArea.at(1).at("showPowerList").at(2).value("power", 1) == 0,
              "effect 374 rejects malformed reserveStr atomically");
    }

    // ---- Round 44: 373 device skill index, 383 device stop/restart, 1002 item skill update ----
    {
        BattleRuntime d = initial;
        d.itemSkillInfos[1].push_back(ItemSkillState{222000311, 5001, 2, 1});
        const ReplayResult deviceRound1 = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":372,"teamType":1,"deviceAreaInfo":{"devices":[{"uid":"dev1","index":1,"clientIndex":1,"skills":[{"skills":[{"skillId":101,"isStop":false},{"skillId":102,"isStop":false}]},{"skills":[{"skillId":201,"isStop":true}]}]}],"clientDeviceList":[{"uid":"dev1","index":1,"clientIndex":1,"skills":[]}],"powers":[],"clientPowerList":[],"showPowerList":[]}},{"effectType":373,"teamType":1,"targetId":"dev1","effectNum":2},{"effectType":383,"teamType":0,"targetId":"dev1","effectNum":102},{"effectType":383,"teamType":1,"targetId":"dev1","effectNum":0},{"effectType":1002,"teamType":1,"reserveStr":"222000311#5#7"}]}]})json"),
            rules);
        const re1999::Json stateJson = BattleStateToJson(d);
        const Json& area = d.deviceArea.at(1);
        const Json& device = area.at("devices").at(0);
        const Json& skillGroup1 = device.at("skills").at(0);
        const Json& skillGroup2 = device.at("skills").at(1);
        Check(deviceRound1.ok && device.value("index", 0) == 2 && device.value("clientIndex", 0) == 2 &&
                  area.at("clientDeviceList").at(0).value("index", 0) == 2 &&
                  area.at("clientDeviceList").at(0).value("clientIndex", 0) == 2 &&
                  skillGroup1.at("skills").at(0).value("isStop", true) == false &&
                  skillGroup1.at("skills").at(1).value("isStop", true) == false &&
                  skillGroup2.at("skills").at(0).value("isStop", true) == false &&
                  d.itemSkillInfos.at(1).at(0).cd == 7 && d.itemSkillInfos.at(1).at(0).count == 5 &&
                  d.itemSkillInfos.at(1).at(0).itemId == 5001 &&
                  deviceRound1.events.size() == 5 &&
                  deviceRound1.events[1].value("kind", std::string()) == "device-skill-index" &&
                  deviceRound1.events[1].value("serverUpdated", false) &&
                  deviceRound1.events[1].value("clientUpdated", false) &&
                  deviceRound1.events[2].value("kind", std::string()) == "device-stop-change" &&
                  deviceRound1.events[2].value("mode", std::string()) == "stop" &&
                  deviceRound1.events[2].value("changedSkills", 0) == 1 &&
                  deviceRound1.events[3].value("mode", std::string()) == "restart" &&
                  deviceRound1.events[3].value("changedSkills", 0) == 3 &&
                  deviceRound1.events[4].value("kind", std::string()) == "item-skill-update" &&
                  deviceRound1.events[4].value("afterCd", 0) == 7 &&
                  deviceRound1.events[4].value("afterCount", 0) == 5 &&
                  stateJson.at("itemSkillInfos").size() == 1 &&
                  stateJson.at("itemSkillInfos").at(0).value("teamType", 0) == 1 &&
                  stateJson.at("itemSkillInfos").at(0).at("values").at(0).value("count", 0) == 5 &&
                  stateJson.at("deviceArea").at(0).at("info").at("devices").at(0).value("index", 0) == 2,
              "effects 373/383 update device index and stop/restart flags; 1002 updates first matching item skill");

        const ReplayResult deviceRound2 = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":373,"teamType":2,"targetId":"dev1","effectNum":3},{"effectType":383,"teamType":2,"targetId":"dev1","effectNum":0},{"effectType":1002,"teamType":1,"reserveStr":"999#1#1"}]}]})json"),
            rules);
        Check(deviceRound2.ok && deviceRound2.events.empty() && d.itemSkillInfos.at(1).at(0).cd == 7 &&
                  d.deviceArea.at(1).at("devices").at(0).value("index", 0) == 2 &&
                  d.deviceArea.at(1).at("devices").at(0).at("skills").at(0).at("skills").at(1).value(
                      "isStop", true) == false,
              "effects 373/383 without team area and 1002 without matching skill are no-ops");

        const ReplayResult badItemSkill = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":1002,"teamType":1,"reserveStr":"1#2"}]}]})json"),
            rules);
        Check(!badItemSkill.ok && hasCode(badItemSkill.errors, "INVALID_FIELD") &&
                  d.itemSkillInfos.at(1).at(0).cd == 7 && d.itemSkillInfos.at(1).at(0).count == 5,
              "effect 1002 rejects malformed reserveStr atomically");
    }

    // ---- Round 45: 67/86/125/171/238/260/316 entity upsert, 280/287 emitter entity, 293/322 sub entity ----
    {
        using Json = re1999::Json;
        BattleRuntime s = initial;
        const auto makeEntity = [](const std::string& uid, int teamType, std::int64_t maxHp, std::int64_t hp) {
            return Json{{"uid", uid},
                        {"modelId", 3066},
                        {"teamType", teamType},
                        {"attr", {{"hp", maxHp}}},
                        {"currentHp", hp},
                        {"exPoint", 3},
                        {"shieldValue", 5},
                        {"guard", 2},
                        {"career", 1},
                        {"status", 0},
                        {"position", 2},
                        {"toughnessValue", 10},
                        {"toughnessPoint", 5},
                        {"isBroken", false},
                        {"weakCareers", Json::array({1, 2})},
                        {"buffs", Json::array({Json{{"uid", "b1"}, {"buffId", 9001}, {"count", 1}}})},
                        {"powerInfos", Json::array({Json{{"powerId", 2}, {"num", 3}, {"max", 5}}})},
                        {"SummonedList",
                         Json::array({Json{{"uid", "s1"},
                                           {"summonedId", 500},
                                           {"level", 2},
                                           {"fromUid", uid}}})}};
        };
        const auto makePacket = [](int round, Json effects) {
            return Json{{"curRound", round},
                        {"isFinish", false},
                        {"fightStep",
                         Json::array({Json{{"actType", 3}, {"actEffect", std::move(effects)}}})}};
        };
        Json effects = Json::array({
            Json{{"effectType", 86}, {"entity", makeEntity("new-1", 1, 1000, 800)}},
            Json{{"effectType", 238}, {"entity", makeEntity("new-1", 2, 1200, 700)}},
            Json{{"effectType", 171}, {"targetId", "ally-1"}, {"entity", makeEntity("new-2", 1, 1000, 900)}},
            Json{{"effectType", 67}, {"entity", makeEntity("new-3", 2, 500, 400)}},
            Json{{"effectType", 125}, {"entity", makeEntity("new-4", 1, 600, 500)}},
            Json{{"effectType", 260}, {"entity", makeEntity("new-5", 2, 700, 600)}},
            Json{{"effectType", 316}, {"entity", makeEntity("new-6", 1, 800, 700)}},
        });
        const ReplayResult entityRound1 = ApplyRoundPacket(s, makePacket(1, std::move(effects)), rules);
        const EntityRuntime* new1 = findEntity(s, "new-1");
        Check(entityRound1.ok && entityRound1.events.size() == 7 &&
                  entityRound1.events[0].value("kind", std::string()) == "entity-upsert" &&
                  entityRound1.events[0].value("effectType", 0) == 86 &&
                  entityRound1.events[0].value("replaced", true) == false &&
                  entityRound1.events[1].value("effectType", 0) == 238 &&
                  entityRound1.events[1].value("replaced", false) &&
                  s.entities.size() == 10 && new1 != nullptr && new1->team == "enemy" &&
                  new1->maxHp == 1200 && new1->currentHp == 700 && new1->buffs.size() == 1 &&
                  new1->powerInfos.at(2).num == 3 && new1->powerInfos.at(2).max == 5 &&
                  new1->summoned.contains("s:s1") && !new1->isSub &&
                  findEntity(s, "new-2") != nullptr && findEntity(s, "new-6") != nullptr &&
                  findEntity(s, "new-3")->team == "enemy",
              "effects 67/86/125/171/238/260/316 upsert full entity payloads and preserve modeled fields");

        const ReplayResult entityRound2 = ApplyRoundPacket(
            s,
            makePacket(2, Json::array({Json{{"effectType", 125}, {"entity", makeEntity("new-1", 1, 1300, 650)}}})),
            rules);
        const EntityRuntime* new1After = findEntity(s, "new-1");
        Check(entityRound2.ok && entityRound2.events.size() == 1 &&
                  entityRound2.events[0].value("replaced", false) && s.entities.size() == 10 &&
                  new1After != nullptr && new1After->team == "ally" && new1After->maxHp == 1300 &&
                  new1After->currentHp == 650,
              "entity upsert replaces an existing uid without duplicating it");

        Json badEntity = makeEntity("bad-1", 1, 100, 90);
        badEntity.erase("attr");
        const ReplayResult badUpsert = ApplyRoundPacket(
            s, makePacket(3, Json::array({Json{{"effectType", 67}, {"entity", std::move(badEntity)}}})), rules);
        Check(!badUpsert.ok && hasCode(badUpsert.errors, "MISSING_FIELD") && s.entities.size() == 10,
              "entity upsert rejects payloads without attr.hp atomically");

        BattleRuntime legacy = initial;
        const ReplayResult legacyRound = ApplyRoundPacket(
            legacy,
            Json{{"curRound", 1},
                 {"fightVersion", 0},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 67},
                                                       {"targetId", "0"},
                                                       {"entity", makeEntity("legacy-1", 2, 500, 400)}}})}}})}},
            rules);
        const EntityRuntime* legacyEntity = findEntity(legacy, "legacy-1");
        Check(legacyRound.ok && legacyEntity != nullptr && legacyEntity->team == "ally",
              "version<1 entity effects use targetId/MySide to override entity side");
    }
    {
        using Json = re1999::Json;
        BattleRuntime e = initial;
        const auto makeEntity = [](const std::string& uid, int teamType, std::int64_t hp) {
            return Json{{"uid", uid},
                        {"modelId", 3066},
                        {"teamType", teamType},
                        {"attr", {{"hp", hp}}},
                        {"currentHp", hp}};
        };
        const auto makePacket = [](int round, Json effects) {
            return Json{{"curRound", round},
                        {"isFinish", false},
                        {"fightStep",
                         Json::array({Json{{"actType", 3}, {"actEffect", std::move(effects)}}})}};
        };
        Json effects = Json::array({
            Json{{"effectType", 280},
                 {"emitterInfo", {{"energy", 9}}},
                 {"entity", makeEntity("emit-1", 1, 500)}},
            Json{{"effectType", 280},
                 {"emitterInfo", {{"energy", 4}}},
                 {"entity", makeEntity("emit-2", 2, 500)}},
            Json{{"effectType", 293}, {"teamType", 1}, {"entity", makeEntity("sub-1", 1, 300)}},
            Json{{"effectType", 293}, {"teamType", 2}, {"entity", makeEntity("sub-2", 2, 300)}},
            Json{{"effectType", 322}, {"teamType", 1}, {"reserveStr", "sub-1#missing"}},
            Json{{"effectType", 287}, {"effectNum", 1}},
        });
        const ReplayResult emitterRound1 = ApplyRoundPacket(e, makePacket(1, std::move(effects)), rules);
        const re1999::Json emitterJson = BattleStateToJson(e);
        Check(emitterRound1.ok && emitterRound1.events.size() == 6 &&
                  emitterRound1.events[0].value("kind", std::string()) == "emitter-entity-set" &&
                  emitterRound1.events[0].value("energy", 0) == 9 &&
                  emitterRound1.events[4].value("kind", std::string()) == "sub-entity-remove" &&
                  emitterRound1.events[4].value("removedCount", 0) == 1 &&
                  emitterRound1.events[5].value("kind", std::string()) == "emitter-entity-remove" &&
                  emitterRound1.events[5].value("removed", false) &&
                  e.entities.size() == 6 && findEntity(e, "emit-1") == nullptr &&
                  findEntity(e, "sub-1") == nullptr && findEntity(e, "sub-2") != nullptr &&
                  findEntity(e, "sub-2")->isSub && findEntity(e, "emit-2") != nullptr &&
                  !e.asfdEmitterMyEnergy.has_value() && e.asfdEmitterEnemyEnergy.has_value() &&
                  *e.asfdEmitterEnemyEnergy == 4 && e.asfdEmitterEntityId.size() == 1 &&
                  e.asfdEmitterEntityId.at(2) == "emit-2" &&
                  emitterJson.at("asfdEmitterEntity").at("mySide").is_null() &&
                  emitterJson.at("asfdEmitterEntity").value("enemySide", std::string()) == "emit-2",
              "effects 280/287 create/remove emitter entities and 293/322 add/remove sub entities");

        const ReplayResult emitterRound2 = ApplyRoundPacket(
            e,
            makePacket(2, Json::array({Json{{"effectType", 322}, {"teamType", 2}, {"reserveStr", "sub-2"}},
                                       Json{{"effectType", 287}, {"effectNum", 2}}})),
            rules);
        Check(emitterRound2.ok && emitterRound2.events.size() == 2 && e.entities.size() == 4 &&
                  findEntity(e, "sub-2") == nullptr && findEntity(e, "emit-2") == nullptr &&
                  e.asfdEmitterEntityId.empty() && !e.asfdEmitterMyEnergy.has_value() &&
                  !e.asfdEmitterEnemyEnergy.has_value(),
              "effect 322 removes only sub entities and 287 clears the side emitter entity/energy");

        const ReplayResult badEmitter = ApplyRoundPacket(
            e,
            Json{{"curRound", 3},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 280},
                                                                     {"emitterInfo", {{"energy", 1}}}}})}}})}},
            rules);
        Check(!badEmitter.ok && hasCode(badEmitter.errors, "MISSING_FIELD") && e.entities.size() == 4,
              "effect 280 rejects missing entity payload atomically");
    }

    // ---- Round 46: 54 redeal, 162 nested step, 212 field round/subCd ----
    {
        BattleRuntime s = initial;
        const ReplayResult redealRound1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"redealCards":[[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111}],[{"uid":"ally-1","skillId":30660121}]],"fightStep":[{"actType":3,"actEffect":[{"effectType":54}]}]})json"),
            rules);
        Check(redealRound1.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660112 &&
                  s.redealCardQueue.size() == 1 && redealRound1.events.size() == 1 &&
                  redealRound1.events[0].value("kind", std::string()) == "hand-redeal" &&
                  redealRound1.events[0].value("mode", std::string()) == "redeal" &&
                  redealRound1.events[0].value("redealCount", 0) == 2 &&
                  redealRound1.events[0].value("queueAfter", 0) == 1,
              "effect 54 pops the first redeal list, replaces hand, and combines adjacent cards");
        const ReplayResult redealRound2 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":54}]}]})json"),
            rules);
        Check(redealRound2.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660121 &&
                  s.redealCardQueue.empty() && redealRound2.events[0].value("redealCount", 0) == 1,
              "effect 54 pops the next queued redeal list in FIFO order");
        const ReplayResult redealRound3 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":54}]}]})json"),
            rules);
        Check(redealRound3.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660121 &&
                  redealRound3.events[0].value("mode", std::string()) == "combine-only" &&
                  redealRound3.events[0].value("queueBefore", 0) == 0,
              "effect 54 with an empty queue still combines the existing hand");
    }
    {
        BattleRuntime n = initial;
        const ReplayResult nestedRound = ApplyRoundPacket(
            n,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":162,"fightStep":{"actType":1,"actEffect":[{"effectType":9,"targetId":"enemy-1"},{"effectType":236,"targetId":"ally-1","effectNum":5}]}},{"effectType":162,"fightStep":{"actType":2,"actEffect":[{"effectType":9,"targetId":"enemy-2"}]}},{"effectType":162,"fightStep":{"actType":3,"actEffect":[{"effectType":25,"targetId":"ally-1","effectNum":7}]}}]}]})json"),
            rules);
        Check(nestedRound.ok && nestedRound.events.size() == 6 &&
                  findEntity(n, "enemy-1")->dead && !findEntity(n, "enemy-2")->dead &&
                  findEntity(n, "ally-1")->guard == 5 && findEntity(n, "ally-1")->shieldValue == 7 &&
                  nestedRound.events[2].value("kind", std::string()) == "nested-step" &&
                  nestedRound.events[3].value("actType", 0) == 2 &&
                  nestedRound.events[3].value("effectCount", 0) == 0,
              "effect 162 recursively executes nested steps (1/3/6), skips actType 2, and emits wrapper events");
        const ReplayResult badNested = ApplyRoundPacket(
            n,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":162,"fightStep":{"actType":3,"actEffect":[{"effectType":162,"fightStep":{"actType":3,"actEffect":[]}}]}}]}]})json"),
            rules);
        Check(!badNested.ok && hasCode(badNested.errors, "UNSUPPORTED_NESTED_STEP") &&
                  !findEntity(n, "enemy-2")->dead,
              "effect 162 rejects nested effect 162 inside effect 162 atomically");
    }
    {
        BattleRuntime t = initial;
        t.entities[1].subCd = 9;
        t.entities[2].subCd = 4;
        const ReplayResult fieldRound = ApplyRoundPacket(
            t,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":212}]}]})json"),
            rules);
        const re1999::Json fieldJson = BattleStateToJson(t);
        bool subCdAllZero = true;
        for (const EntityRuntime& entity : t.entities)
        {
            subCdAllZero = subCdAllZero && entity.subCd == 0;
        }
        Check(fieldRound.ok && t.fieldCurRound == 2 && subCdAllZero &&
                  fieldRound.events.size() == 1 &&
                  fieldRound.events[0].value("kind", std::string()) == "field-round-advance" &&
                  fieldRound.events[0].value("before", 0) == 1 &&
                  fieldRound.events[0].value("after", 0) == 2 &&
                  fieldRound.events[0].value("entitiesReset", 0) == 4 &&
                  fieldJson.value("fieldCurRound", 0) == 2 && fieldJson.value("redealQueueCount", 1) == 0,
              "effect 212 increments fieldCurRound and resets all entity subCd values");
    }

    // ---- Round 47: 107 monster change and 372 always-MySide device area ----
    {
        using Json = re1999::Json;
        const auto makeEntity = [](const std::string& uid, int teamType, std::int64_t maxHp,
                                   std::int64_t currentHp, std::int64_t position) {
            return Json{{"uid", uid},
                        {"modelId", 3066},
                        {"teamType", teamType},
                        {"attr", {{"hp", maxHp}}},
                        {"currentHp", currentHp},
                        {"position", position}};
        };
        const auto makePacket = [](int round, Json effects) {
            return Json{{"curRound", round},
                        {"isFinish", false},
                        {"fightStep",
                         Json::array({Json{{"actType", 3}, {"actEffect", std::move(effects)}}})}};
        };
        BattleRuntime s = initial;
        s.entities[0].position = 4; // ally-1
        s.entities[1].position = 2; // enemy-1
        Json effects = Json::array({
            Json{{"effectType", 107},
                 {"targetId", "enemy-2"},
                 {"entity", makeEntity("enemy-1", 2, 1500, 1200, 3)}},
            Json{{"effectType", 107},
                 {"targetId", "enemy-3"},
                 {"teamType", 1},
                 {"entity", makeEntity("ally-1", 1, 1000, 900, 1)},
                 {"deviceAreaInfo",
                  Json{{"powers", Json::array({Json{{"id", 1}, {"power", 4}}})},
                       {"clientPowerList", Json::array()},
                       {"showPowerList", Json::array()}}}},
        });
        const ReplayResult changeRound = ApplyRoundPacket(s, makePacket(1, std::move(effects)), rules);
        const EntityRuntime* enemy1 = findEntity(s, "enemy-1");
        const EntityRuntime* enemy2 = findEntity(s, "enemy-2");
        const EntityRuntime* enemy3 = findEntity(s, "enemy-3");
        const EntityRuntime* ally = findEntity(s, "ally-1");
        Check(changeRound.ok && changeRound.events.size() == 2 &&
                  changeRound.events[0].value("kind", std::string()) == "monster-change" &&
                  changeRound.events[0].value("targetMovedToSub", false) &&
                  changeRound.events[0].value("replaced", false) &&
                  changeRound.events[1].value("deviceAreaInitialized", false) &&
                  enemy1 != nullptr && enemy1->currentHp == 1200 && enemy1->maxHp == 1500 &&
                  enemy1->position == 3 && !enemy1->isSub && enemy1->team == "enemy" &&
                  enemy2 != nullptr && enemy2->position == 2 && enemy2->isSub &&
                  enemy3 != nullptr && enemy3->position == 4 && enemy3->isSub &&
                  ally != nullptr && ally->currentHp == 900 && ally->maxHp == 1000 &&
                  ally->position == 1 && s.deviceArea.contains(1) &&
                  s.deviceArea.at(1).at("showPowerList").at(0).value("power", 0) == 4,
              "effect 107 replaces the changed entity, moves target to sub list, and initializes MySide device area");

        BattleRuntime legacy = initial;
        const ReplayResult legacyChange = ApplyRoundPacket(
            legacy,
            Json{{"curRound", 1},
                 {"fightVersion", 0},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 107},
                                                       {"targetId", "0"},
                                                       {"entity", makeEntity("enemy-1", 2, 800, 700, 0)}}})}}})}},
            rules);
        Check(legacyChange.ok && findEntity(legacy, "enemy-1") != nullptr &&
                  findEntity(legacy, "enemy-1")->team == "ally",
              "effect 107 version<1 uses targetId 0 to override entity side to ally");

        const ReplayResult badChange = ApplyRoundPacket(
            s,
            makePacket(2, Json::array({Json{{"effectType", 107},
                                             {"targetId", "enemy-2"},
                                             {"entity", makeEntity("ghost", 2, 100, 100, 0)}}})),
            rules);
        Check(!badChange.ok && hasCode(badChange.errors, "UNKNOWN_ENTITY") &&
                  s.entities.size() == 4 && findEntity(s, "ghost") == nullptr,
              "effect 107 version>=1 rejects a non-existing change entity uid atomically");

        BattleRuntime d = initial;
        const ReplayResult fixed372 = ApplyRoundPacket(
            d,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":372,"teamType":2,"deviceAreaInfo":{"powers":[{"id":1,"power":4}],"clientPowerList":[],"showPowerList":[]}}]}]})json"),
            rules);
        Check(fixed372.ok && d.deviceArea.contains(1) && !d.deviceArea.contains(2) &&
                  d.deviceArea.at(1).at("showPowerList").at(0).value("power", 0) == 4 &&
                  fixed372.events[0].value("teamType", 0) == 1,
              "effect 372 ignores teamType and always stores deviceArea on MySide (original setDeviceArea omits side)");
    }

    // ---- Round 49: 244 SpExPointMaxAdd feature and exPoint max/unique cost set ----
    {
        BattleRuntime s = initial;
        const ReplayResult featureRound1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":5,"targetId":"ally-1","buff":{"uid":"f1","buffId":9001,"featureTypes":["SpExPointMaxAdd"]}},{"effectType":244,"targetId":"ally-1","reserveStr":"4#2"},{"effectType":244,"targetId":"enemy-1","reserveStr":"7#3"}]}]})json"),
            rules);
        Check(featureRound1.ok && featureRound1.events.size() == 2 &&
                  findEntity(s, "ally-1")->expointMaxAdd == 4 &&
                  findEntity(s, "ally-1")->exSkillPointChange == 2 &&
                  findEntity(s, "enemy-1")->expointMaxAdd == 0 &&
                  findEntity(s, "enemy-1")->exSkillPointChange == 0 &&
                  featureRound1.events[1].value("kind", std::string()) == "ex-point-max-set" &&
                  featureRound1.events[1].value("beforeMaxAdd", 0) == 0 &&
                  featureRound1.events[1].value("afterMaxAdd", 0) == 4 &&
                  featureRound1.events[1].value("afterUniqueCostChange", 0) == 2,
              "effect 244 sets exPointMaxAdd/exSkillPointChange only when SpExPointMaxAdd feature exists");

        const ReplayResult featureRound2 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":244,"targetId":"ally-1","reserveStr":"5#3"}]}]})json"),
            rules);
        Check(featureRound2.ok && findEntity(s, "ally-1")->expointMaxAdd == 5 &&
                  findEntity(s, "ally-1")->exSkillPointChange == 3 &&
                  featureRound2.events.size() == 1 &&
                  featureRound2.events[0].value("beforeMaxAdd", 0) == 4,
              "effect 244 overwrites existing Common expoint max/unique-cost values");

        s.entities[0].exPointType = 1; // ally-1 becomes non-Common
        const ReplayResult featureRound3 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":244,"targetId":"ally-1","reserveStr":"9#9"}]}]})json"),
            rules);
        Check(featureRound3.ok && featureRound3.events.empty() &&
                  findEntity(s, "ally-1")->expointMaxAdd == 5 &&
                  findEntity(s, "ally-1")->exSkillPointChange == 3,
              "effect 244 skips non-Common exPointType");

        const ReplayResult badCost = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":244,"targetId":"ally-1","reserveStr":"bad"}]}]})json"),
            rules);
        Check(!badCost.ok && hasCode(badCost.errors, "INVALID_FIELD") &&
                  findEntity(s, "ally-1")->expointMaxAdd == 5 &&
                  findEntity(s, "ally-1")->exSkillPointChange == 3,
              "effect 244 rejects malformed reserveStr atomically");
    }

    // ---- Round 51: 337 NEWCHANGEWAVE full FightData snapshot ----
    {
        using Json = re1999::Json;
        BattleRuntime s = initial;
        CardState untouchedCard;
        untouchedCard.uid = "ally-1";
        untouchedCard.skillId = 30660111;
        s.hand.push_back(untouchedCard);
        s.fightParams[18] = 99;
        s.paTaPreUsePower = 4;
        s.paTaPreCostCd = 2;
        s.paTaUseCardCount = 3;
        const auto makeEntity = [](const std::string& uid, int teamType, std::int64_t maxHp, std::int64_t hp) {
            return Json{{"uid", uid},
                        {"modelId", 3066},
                        {"teamType", teamType},
                        {"attr", {{"hp", maxHp}}},
                        {"currentHp", hp}};
        };
        Json fight = {
            {"isFinish", false},
            {"curRound", 5},
            {"version", 9},
            {"maxRound", 30},
            {"curWave", 2},
            {"battleId", 1802},
            {"fightActType", 2},
            {"isRecord", true},
            {"episodeId", 10805},
            {"lastChangeHeroUid", "ally-new"},
            {"magicCircle",
             Json{{"magicCircleId", 12},
                  {"round", 3},
                  {"createUid", "ally-new"},
                  {"electricLevel", 4},
                  {"electricProgress", 5},
                  {"maxElectricProgress", 6}}},
            {"progress", 12},
            {"progressMax", 30},
            {"param", Json::array({Json{{"key", 1}, {"value", 10}},
                                   Json{{"key", 2}, {"value", 20}},
                                   Json{{"key", 18}, {"value", 777}}})},
            {"progressList",
             Json::array({Json{{"id", 7}, {"max", 20}, {"value", 3}, {"showId", 9}, {"skillId", 12345}}})},
            {"fightTaskBox",
             Json{{"tasks", Json::array({Json{{"taskId", 5}, {"status", 2}, {"values", Json::array({Json{{"x", 1}}})}}})}}},
            {"customData",
             Json::array({Json{{"type", 1}, {"data", std::string(R"({"act183":true})")}},
                          Json{{"type", 2}, {"data", "raw-weekwalk"}},
                          Json{{"type", 4}, {"data", std::string(R"({"hero2Health":{"1001":500}})")}},
                          Json{{"type", 7},
                               {"data", std::string(
                                            R"({"attrFinalVal":{"1":2},"buffId2CheckRelicMap":"{\"101\":{\"202\":3}}"})")}}})},
            {"attacker",
             Json{{"playerEntity", makeEntity("ally-new", 1, 1000, 900)},
                  {"entitys", Json::array({makeEntity("ally-normal", 1, 800, 700)})},
                  {"subEntitys", Json::array({makeEntity("ally-sub", 1, 400, 300)})},
                  {"spEntitys", Json::array()},
                  {"spFightEntities", Json::array()},
                  {"energy", 11},
                  {"bloodPool", Json{{"value", 2}, {"max", 5}}},
                  {"heatScale", Json{{"value", 1}, {"max", 3}, {"crystal", 2}}},
                  {"emitterInfo", Json{{"energy", 6}}},
                   {"assistBossInfo",
                    Json{{"currCd", 3},
                        {"cdCfg", 5},
                        {"formId", 2},
                        {"roundUseLimit", 2},
                        {"exceedUseFree", 1},
                        {"type", 3},
                        {"params", Json::array({1, 2})},
                        {"skills",
                         Json::array({Json{{"skillId", 20}, {"powerLow", 5}},
                                      Json{{"skillId", 10}, {"powerLow", 1}}})}}},
                  {"playerFinisherInfo", Json{{"type", 3}, {"skills", Json::array({Json{{"id", 9}}})}}},
                  {"cardHeat",
                   Json{{"values", Json::array({Json{{"id", 1},
                                                     {"upperLimit", 10},
                                                     {"lowerLimit", 0},
                                                     {"value", 7},
                                                     {"changeValue", 1}}})}}},
                  {"itemSkillGroup",
                   Json{{"itemSkillInfos",
                         Json::array({Json{{"skillId", 222000311},
                                           {"itemId", 1},
                                           {"cd", 4},
                                           {"count", 2}}})}}},
                  {"musicInfo",
                   Json{{"queueMax", 2},
                        {"musicNotes", Json::array({Json{{"type", 1}, {"blueValue", 2}}})},
                        {"type2SkillIdStr", "1#30660111"},
                        {"type2SkillId", Json{{"1", 30660111}}}}},
                  {"deviceArea",
                   Json{{"devices", Json::array()},
                        {"powers", Json::array({Json{{"id", 1}, {"power", 5}}})},
                        {"clientPowerList", Json::array()},
                        {"showPowerList", Json::array()}}},
                  {"qteInfo",
                   Json{{"max", 9},
                        {"energies", Json::array({1, 2})},
                        {"threshold", 3},
                        {"status", 2},
                        {"realMax", 10}}},
                  {"clueArea",
                   Json{{"cluePositions",
                         Json::array({Json{{"position", 2},
                                           {"clues",
                                            Json::array({Json{{"uid", "c1"},
                                                              {"entityUid", "ally-new"},
                                                              {"clueId", 8}}})}}})}}},
                  {"indicators", Json::array({Json{{"inticatorId", "165"}, {"num", 6}}})}}},
            {"defender",
             Json{{"entitys", Json::array({makeEntity("enemy-new", 2, 500, 400)})},
                  {"subEntitys", Json::array()},
                  {"spEntitys", Json::array()},
                  {"spFightEntities", Json::array()},
                  {"energy", -2},
                  {"bloodPool", Json{{"value", 0}, {"max", 4}}},
                  {"emitterInfo", Json{{"energy", 1}}},
                  {"cardHeat", Json{{"values", Json::array({Json{{"id", 2}, {"value", 3}}})}}},
                  {"itemSkillGroup", Json{{"itemSkillInfos", Json::array()}}},
                  {"musicInfo", Json{{"queueMax", 1}, {"musicNotes", Json::array()}}},
                  {"qteInfo", Json{{"max", 4}, {"energies", Json::array()}, {"status", 0}}},
                  {"clueArea", Json{{"cluePositions", Json::array()}}},
                  {"indicators", Json::array({Json{{"inticatorId", 166}, {"num", 2}}})}}},
        };
        const ReplayResult snapshotRound = ApplyRoundPacket(
            s,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 337}, {"fight", fight}}})}}})}},
            rules);
        const re1999::Json snapshotJson = BattleStateToJson(s);
        Check(snapshotRound.ok && snapshotRound.events.size() == 1 &&
                  snapshotRound.events[0].value("kind", std::string()) == "fight-snapshot-update" &&
                  s.entities.size() == 8 && findEntity(s, "ally-1") != nullptr &&
                  !findEntity(s, "ally-1")->inList && !findEntity(s, "enemy-1")->inList &&
                  findEntity(s, "ally-new") != nullptr && findEntity(s, "enemy-new") != nullptr &&
                  findEntity(s, "ally-sub") != nullptr && findEntity(s, "ally-sub")->isSub &&
                  findEntity(s, "ally-new")->listType == "player" &&
                  findEntity(s, "ally-sub")->listType == "sub" &&
                  findEntity(s, "enemy-new")->listType == "normal" &&
                  !findEntity(s, "ally-normal")->isSub && s.fightVersion == 4 &&
                  s.hand.size() == 1 && s.hand[0].skillId == 30660111 &&
                  s.fieldCurRound == 1 && s.fieldVersion == 9 && s.maxRound == 30 && s.curWave == 2 &&
                  s.battleId == 1802 && s.fightActType == 2 && s.isRecord && s.episodeId == 10805 &&
                  s.lastChangeHeroUid.has_value() && *s.lastChangeHeroUid == "ally-new" &&
                  s.magicCircle.has_value() && s.magicCircle->value("magicCircleId", 0) == 12 &&
                  s.progress == 12 && s.progressMax == 30 &&
                  s.fightParams.at(1) == 10 && s.fightParams.at(2) == 20 && s.fightParams.at(18) == 99 &&
                  s.progressDict.at(7).value == 3 && s.progressDict.at(7).skillId.has_value() &&
                  *s.progressDict.at(7).skillId == 12345 && s.fightTasks.at(5).value("status", 0) == 2 &&
                  s.survivalHeroHealth.at(1001) == 500 && s.indicatorDict.at(165) == 6 &&
                  s.customDataByType.size() == 4 && s.customDataByType.at(1).value("act183", false) &&
                  s.customDataByType.at(2).get<std::string>() == "raw-weekwalk" &&
                  s.customDataByType.at(7).at("attrFinalVal").at("1").get<int>() == 2 &&
                  s.rouge2BuffId2RelicDict.has_value() &&
                  s.rouge2BuffId2RelicDict->at("101").at("202").get<int>() == 3 &&
                  snapshotJson.at("customData").size() == 4 &&
                  snapshotJson.at("customData").at(0).value("type", 0) == 1 &&
                  snapshotJson.at("customData").at(2).at("data").value("hero2Health", Json::object()).contains("1001") &&
                  snapshotJson.at("rouge2BuffId2RelicDict").at("101").at("202").get<int>() == 3 &&
                  snapshotJson.at("enemyIndicators").size() == 1 &&
                  snapshotJson.at("enemyIndicators").at(0).value("id", 0) == 166 &&
                  s.enemyIndicatorDict.at(166) == 2 &&
                  s.playerFinisherInfo.has_value() && s.paTaCurrCd.has_value() && *s.paTaCurrCd == 3 &&
                  s.paTaPreUsePower == 0 && s.paTaPreCostCd == 0 && s.paTaUseCardCount == 0 &&
                  s.paTaBossInfo.has_value() && s.paTaBossInfo->value("cdCfg", 0) == 5 &&
                  s.paTaBossInfo->value("cfgCd", 0) == 5 &&
                  s.paTaBossInfo->value("roundUseLimit", 0) == 2 &&
                  s.paTaBossInfo->value("exceedUseFree", 0) == 1 &&
                  s.paTaBossInfo->value("type", 0) == 3 &&
                  s.paTaBossInfo->at("params").size() == 2 &&
                  s.paTaBossInfo->at("skills").at(0).value("skillId", 0) == 10 &&
                  s.bloodPoolByTeam.at(1).value == 2 && s.bloodPoolByTeam.at(1).max == 5 &&
                  s.heatScaleByTeam.at(1).value == 1 && s.heatScaleByTeam.at(1).max == 3 &&
                  s.heatScaleByTeam.at(1).crystal == 2 && s.bloodPoolByTeam.at(2).max == 4 &&
                  s.cardHeat.at(1).at(1).value == 7 && s.cardHeat.at(2).at(2).value == 3 &&
                  s.itemSkillInfos.at(1).at(0).cd == 4 && s.itemSkillInfos.at(1).at(0).count == 2 &&
                  s.rouge2MusicByTeam.at(1).value("queueMax", 0) == 2 && s.rouge2QueueMax == 2 &&
                  s.rouge2ServerMusicNotes.size() == 1 && s.deviceArea.at(1).at("showPowerList").at(0).value("power", 0) == 5 &&
                  s.qteInfo.at(1).value("status", 0) == 2 && s.qteInfo.at(1).at("energies").size() == 2 &&
                  s.clueArea.at(1).at(2).at("s:c1").value("clueId", 0) == 8 &&
                  s.asfdMySideEnergy == 11 && s.asfdEnemySideEnergy == -2 &&
                  s.asfdEmitterMyEnergy.has_value() && *s.asfdEmitterMyEnergy == 6 &&
                  s.asfdEmitterEnemyEnergy.has_value() && *s.asfdEmitterEnemyEnergy == 1 &&
                  snapshotJson.at("entities").size() == 4 && snapshotJson.value("fieldCurRound", 0) == 1,
              "effect 337 applies a fight snapshot, resets modeled managers, and restores fieldCurRound/param18");

        const ReplayResult emptySnapshot = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":337}]}]})json"),
            rules);
        Check(emptySnapshot.ok && emptySnapshot.events.empty() && s.entities.size() == 8,
              "effect 337 without fight payload is a no-op");

        const ReplayResult badSnapshot = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":337,"fight":{"isFinish":false,"progress":0,"progressMax":0,"param":[],"progressList":[]}}]}]})json"),
            rules);
        Check(!badSnapshot.ok && hasCode(badSnapshot.errors, "MISSING_FIELD") && s.entities.size() == 8,
              "effect 337 rejects snapshot without attacker/defender atomically");

        Json preserveMusicFight = fight;
        preserveMusicFight["progress"] = 13;
        preserveMusicFight["attacker"].erase("musicInfo");
        preserveMusicFight["defender"].erase("musicInfo");
        const ReplayResult preserveMusic = ApplyRoundPacket(
            s,
            Json{{"curRound", 3},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", preserveMusicFight}}})}}})}},
            rules);
        Check(preserveMusic.ok && s.progress == 13 &&
                  s.rouge2MusicByTeam.at(1).value("queueMax", 0) == 2 &&
                  s.rouge2QueueMax == 2 && s.rouge2ServerMusicNotes.size() == 1,
              "effect 337 preserves existing musicInfo when the snapshot omits it");
    }

    // ---- Round 52: actType=5 CHANGEWAVE consumes cached wave FightData ----
    {
        using Json = re1999::Json;
        BattleRuntime waveState = initial;
        waveState.fightParams[18] = 99;
        const std::size_t waveHandBefore = waveState.hand.size();
        const auto waveEntity = [](const std::string& uid, int teamType, std::int64_t maxHp, std::int64_t hp) {
            return Json{{"uid", uid},
                        {"modelId", 3066},
                        {"teamType", teamType},
                        {"attr", {{"hp", maxHp}}},
                        {"currentHp", hp}};
        };
        const auto makeWaveFight = [&](const std::string& suffix, std::int64_t progress, std::int64_t param18,
                                       std::int64_t fieldRound) {
            return Json{
                {"curRound", fieldRound},
                {"isFinish", false},
                {"progress", progress},
                {"progressMax", 100},
                {"param", Json::array({Json{{"key", 18}, {"value", param18}},
                                       Json{{"key", 3}, {"value", 9}}})},
                {"progressList", Json::array()},
                {"attacker",
                 Json{{"entitys", Json::array({waveEntity("ally-wave-" + suffix, 1, 500, 400)})}, {"energy", 5}}},
                {"defender",
                 Json{{"entitys", Json::array({waveEntity("enemy-wave-" + suffix, 2, 300, 200)})}, {"energy", 2}}},
            };
        };
        const Json waveFightA = makeWaveFight("a", 22, 777, 7);
        const Json waveFightB = makeWaveFight("b", 33, 888, 8);
        const ReplayResult waveRound1 = ApplyRoundPacket(
            waveState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"waveFights", Json::array({waveFightA, waveFightB})},
                 {"fightStep", Json::array({Json{{"actType", 5}}})}},
            rules);
        Check(waveRound1.ok && waveRound1.events.size() == 1 &&
                  waveRound1.events[0].value("kind", std::string()) == "wave-change" &&
                  waveRound1.events[0].value("consumed", false) &&
                  waveRound1.events[0].value("queueBefore", 0) == 2 &&
                  waveRound1.events[0].value("queueAfter", 0) == 1 &&
                  waveRound1.state.value("waveQueueCount", 0) == 1 && waveState.entities.size() == 6 &&
                  findEntity(waveState, "ally-1") != nullptr && !findEntity(waveState, "ally-1")->inList &&
                  findEntity(waveState, "ally-wave-a") != nullptr &&
                  findEntity(waveState, "enemy-wave-a") != nullptr && waveState.progress == 22 &&
                  waveState.fightParams.at(18) == 777 && waveState.fieldCurRound == 7 &&
                  waveState.round == 2 && waveState.hand.size() == waveHandBefore,
              "actType 5 consumes FIFO wave FightData and updates fieldCurRound/param18 without 337 restore");

        const ReplayResult waveRound2 = ApplyRoundPacket(
            waveState,
            Json{{"curRound", 2},
                 {"isFinish", false},
                 {"fightStep", Json::array({Json{{"actType", 5}}})}},
            rules);
        Check(waveRound2.ok && waveRound2.events.size() == 1 &&
                  waveRound2.events[0].value("consumed", false) &&
                  waveRound2.events[0].value("queueBefore", 0) == 1 &&
                  waveRound2.events[0].value("queueAfter", 0) == 0 && waveState.progress == 33 &&
                  waveState.fightParams.at(18) == 888 && waveState.fieldCurRound == 8 &&
                  findEntity(waveState, "ally-wave-b") != nullptr && waveState.entities.size() == 8 &&
                  !findEntity(waveState, "ally-wave-a")->inList && waveState.round == 3 &&
                  waveState.hand.size() == waveHandBefore,
              "actType 5 wave queue persists across rounds in FIFO order");

        const ReplayResult waveRound3 = ApplyRoundPacket(
            waveState,
            Json{{"curRound", 3},
                 {"isFinish", false},
                 {"fightStep", Json::array({Json{{"actType", 5}}})}},
            rules);
        Check(waveRound3.ok && waveRound3.events.size() == 1 &&
                  !waveRound3.events[0].value("consumed", true) &&
                  waveRound3.events[0].value("queueBefore", -1) == 0 &&
                  waveRound3.events[0].value("queueAfter", -1) == 0 && waveState.progress == 33 &&
                  waveState.fieldCurRound == 3 && waveState.round == 4 && waveState.entities.size() == 8,
              "actType 5 with an empty wave queue is an audited no-op");

        BattleRuntime badWaveState = initial;
        const ReplayResult badWave = ApplyRoundPacket(
            badWaveState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"waveFights", Json::array({Json::object()})},
                 {"fightStep", Json::array({Json{{"actType", 5}}})}},
            rules);
        Check(!badWave.ok && hasCode(badWave.errors, "MISSING_FIELD") && badWaveState.entities.size() == 4 &&
                  badWaveState.round == 1 && badWaveState.waveFightQueue.empty(),
              "invalid waveFights entry is rejected atomically before queuing");

        BattleRuntime nestedWaveState = initial;
        const Json waveFightC = makeWaveFight("c", 44, 999, 9);
        const ReplayResult nestedWave = ApplyRoundPacket(
            nestedWaveState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"waveFights", Json::array({waveFightC})},
                 {"fightStep",
                  Json::array({Json{{"actType", 1},
                                    {"fromId", "ally-1"},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 162},
                                                       {"fightStep", Json{{"actType", 5}}}}})}}})}},
            rules);
        Check(nestedWave.ok && nestedWave.events.size() == 2 &&
                  nestedWave.events[0].value("kind", std::string()) == "wave-change" &&
                  nestedWave.events[0].value("phase", std::string()) == "nestedFightStep" &&
                  nestedWave.events[1].value("kind", std::string()) == "nested-step" &&
                  nestedWave.events[1].value("actType", 0) == 5 &&
                  nestedWave.events[1].value("effectCount", -1) == 0 && nestedWaveState.progress == 44 &&
                  nestedWaveState.fieldCurRound == 9 && nestedWaveState.waveFightQueue.empty(),
              "effect 162 can execute a nested actType 5 wave change without actEffect");
    }

    // ---- Round 56: FightData snapshot listType preserves omitted optional singles ----
    {
        using Json = re1999::Json;
        BattleRuntime listState = initial;
        EntityRuntime optionalPlayer;
        optionalPlayer.entityId = "ally-player";
        optionalPlayer.characterId = "3066";
        optionalPlayer.team = "ally";
        optionalPlayer.listType = "player";
        optionalPlayer.inList = true;
        optionalPlayer.maxHp = 1000;
        optionalPlayer.currentHp = 800;
        listState.entities.push_back(optionalPlayer);
        EntityRuntime optionalBoss;
        optionalBoss.entityId = "ally-boss";
        optionalBoss.characterId = "3066";
        optionalBoss.team = "ally";
        optionalBoss.listType = "assistBoss";
        optionalBoss.inList = true;
        optionalBoss.maxHp = 700;
        optionalBoss.currentHp = 600;
        listState.entities.push_back(optionalBoss);
        const Json listFight1 = Json::parse(R"json({
            "curRound":4,"isFinish":false,"progress":1,"progressMax":9,
            "param":[],"progressList":[],
            "attacker":{"entitys":[{"uid":"ally-snap","modelId":3066,"teamType":1,
                                    "attr":{"hp":500},"currentHp":400}]},
            "defender":{"entitys":[{"uid":"enemy-snap","modelId":180201,"teamType":2,
                                    "attr":{"hp":300},"currentHp":200}]}
        })json");
        const ReplayResult listRound1 = ApplyRoundPacket(
            listState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", listFight1}}})}}})}},
            rules);
        const Json listStateJson = BattleStateToJson(listState);
        Check(listRound1.ok && listState.entities.size() == 8 && listStateJson.at("entities").size() == 4 &&
                  findEntity(listState, "ally-player") != nullptr && findEntity(listState, "ally-player")->inList &&
                  findEntity(listState, "ally-player")->listType == "player" &&
                  findEntity(listState, "ally-boss") != nullptr && findEntity(listState, "ally-boss")->inList &&
                  findEntity(listState, "ally-boss")->listType == "assistBoss" &&
                  findEntity(listState, "ally-snap")->inList && findEntity(listState, "ally-snap")->listType == "normal" &&
                  findEntity(listState, "enemy-snap")->inList &&
                  !findEntity(listState, "ally-1")->inList &&
                  listStateJson.at("entities").size() == 4,
              "snapshot omission keeps playerEntity/assistBoss active, normal old entities become dictionary-only");

        Json listFight2 = listFight1;
        listFight2["progress"] = 2;
        listFight2["attacker"]["assistBoss"] = Json{{"uid", "ally-boss"},
                                                    {"modelId", 3066},
                                                    {"teamType", 1},
                                                    {"attr", {{"hp", 1500}}},
                                                    {"currentHp", 1200}};
        const ReplayResult listRound2 = ApplyRoundPacket(
            listState,
            Json{{"curRound", 2},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", listFight2}}})}}})}},
            rules);
        Check(listRound2.ok && listState.entities.size() == 8 &&
                  findEntity(listState, "ally-boss")->inList &&
                  findEntity(listState, "ally-boss")->listType == "assistBoss" &&
                  findEntity(listState, "ally-boss")->currentHp == 1200 &&
                  findEntity(listState, "ally-player")->inList &&
                  findEntity(listState, "ally-player")->listType == "player" &&
                  findEntity(listState, "ally-snap")->inList &&
                  findEntity(listState, "enemy-snap")->inList && listState.entities.size() == 8,
              "snapshot with assistBoss replaces it and preserves omitted playerEntity");
    }

    // ---- Round 57: client target limits and opers.toId validation ----
    {
        const std::vector<std::string> enemyCandidates =
            GetTargetCandidates(initial, rules, 30660111, "ally-1");
        Check(enemyCandidates.size() == 3 &&
                  std::find(enemyCandidates.begin(), enemyCandidates.end(), "enemy-1") != enemyCandidates.end() &&
                  std::find(enemyCandidates.begin(), enemyCandidates.end(), "ally-1") == enemyCandidates.end(),
              "target candidates: EnemySide skill returns active enemies but not self ally");
        const std::vector<std::string> allyCandidates =
            GetTargetCandidates(initial, rules, 30660131, "ally-1");
        Check(allyCandidates.size() == 1 && allyCandidates[0] == "ally-1",
              "target candidates: MySide unique skill returns the active ally");

        CardRuleTable targetRules = rules;
        SkillRuleInfo selfExcludeRule;
        selfExcludeRule.skillId = 990001;
        selfExcludeRule.targetLimit = 2;
        selfExcludeRule.logicTarget = "3";
        targetRules.Add(selfExcludeRule);
        Check(GetTargetCandidates(initial, targetRules, 990001, "ally-1").empty(),
              "target candidates: logicTarget 3 removes the caster from MySide list");
        SkillRuleInfo noneRule;
        noneRule.skillId = 990002;
        noneRule.targetLimit = 0;
        targetRules.Add(noneRule);
        Check(GetTargetCandidates(initial, targetRules, 990002, "ally-1").empty(),
              "target candidates: TargetLimit.None yields no candidates");
        SkillRuleInfo behavior60032Rule;
        behavior60032Rule.skillId = 990003;
        behavior60032Rule.targetLimit = 1;
        behavior60032Rule.logicTarget = "1";
        behavior60032Rule.hasBehavior60032 = true;
        targetRules.Add(behavior60032Rule);
        Check(GetTargetCandidates(initial, targetRules, 990003, "ally-1").empty(),
              "target candidates: behavior 60032 is fail-closed without skillGroup data");

        BattleRuntime cantSelectState = initial;
        for (EntityRuntime& entity : cantSelectState.entities)
        {
            if (entity.entityId == "enemy-2")
            {
                entity.buffs["blocked"] = re1999::Json{{"featureTypes", re1999::Json::array({"CantSelect"})}};
            }
        }
        const std::vector<std::string> filtered =
            GetTargetCandidates(cantSelectState, rules, 30660111, "ally-1");
        Check(filtered.size() == 2 &&
                  std::find(filtered.begin(), filtered.end(), "enemy-2") == filtered.end(),
              "target candidates: CantSelect buff feature filters the entity");

        BattleRuntime targetState = initial;
        CardState attackCard;
        attackCard.uid = "ally-1";
        attackCard.skillId = 30660111;
        targetState.hand.push_back(attackCard);
        targetState.actPoint = 3;
        const CardOperValidation validTarget = ValidateCardOpers(
            targetState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"toId":"enemy-1"}])json"));
        Check(validTarget.ok, "CardOpers: valid EnemySide toId accepted");
        const CardOperValidation invalidTarget = ValidateCardOpers(
            targetState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"toId":"ally-1"}])json"));
        Check(!invalidTarget.ok && hasCode(invalidTarget.errors, "TARGET_NOT_ALLOWED"),
              "CardOpers: invalid MySide toId for EnemySide skill rejected");

        BattleRuntime uniqueTargetState = initial;
        CardState uniqueCard;
        uniqueCard.uid = "ally-1";
        uniqueCard.skillId = 30660131;
        uniqueTargetState.hand.push_back(uniqueCard);
        uniqueTargetState.actPoint = 3;
        const CardOperValidation uniqueEnemy = ValidateCardOpers(
            uniqueTargetState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"toId":"enemy-1"}])json"));
        const CardOperValidation uniqueAlly = ValidateCardOpers(
            uniqueTargetState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"toId":"ally-1"}])json"));
        Check(!uniqueEnemy.ok && hasCode(uniqueEnemy.errors, "TARGET_NOT_ALLOWED") && uniqueAlly.ok,
              "CardOpers: MySide unique skill accepts ally target and rejects enemy target");
    }

    // ---- Round 58: buff-feature CostContext projection ----
    {
        BattleRuntime skillCostState = initial;
        for (EntityRuntime& entity : skillCostState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.buffs["cost-all"] =
                    re1999::Json{{"featureTypes", re1999::Json::array({"SkillNoUseActPoint"})}};
            }
        }
        CardState smallCostCard;
        smallCostCard.uid = "ally-1";
        smallCostCard.skillId = 30660111;
        skillCostState.hand = {smallCostCard};
        skillCostState.actPoint = 1;
        const BattleCardRules skillCostRules = EvaluateBattleCardRules(skillCostState, rules);
        const CardOperValidation skillCostValidation = ValidateCardOpers(
            skillCostState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1}])json"));
        Check(skillCostRules.hand.size() == 1 && skillCostRules.hand[0].playCost == 0 &&
                  skillCostValidation.ok && skillCostValidation.playCost == 0,
              "cost context: SkillNoUseActPoint makes a small skill cost 0 at AP 1");

        BattleRuntime bigCostState = initial;
        for (EntityRuntime& entity : bigCostState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.buffs["cost-big"] =
                    re1999::Json{{"featureTypes", re1999::Json::array({"BigSkillNoUseActPoint"})}};
            }
        }
        CardState bigUniqueCard;
        bigUniqueCard.uid = "ally-1";
        bigUniqueCard.skillId = 30660131;
        bigCostState.hand = {smallCostCard, bigUniqueCard};
        const BattleCardRules bigCostRules = EvaluateBattleCardRules(bigCostState, rules);
        Check(bigCostRules.hand.size() == 2 && bigCostRules.hand[0].playCost == 1 &&
                  bigCostRules.hand[1].playCost == 0,
              "cost context: BigSkillNoUseActPoint frees only the big skill");

        BattleRuntime smallCostState = initial;
        for (EntityRuntime& entity : smallCostState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.buffs["cost-small"] =
                    re1999::Json{{"featureTypes", re1999::Json::array({"NotBigSkillNoUseActPoint"})}};
            }
        }
        smallCostState.hand = {smallCostCard, bigUniqueCard};
        const BattleCardRules smallCostRules = EvaluateBattleCardRules(smallCostState, rules);
        Check(smallCostRules.hand.size() == 2 && smallCostRules.hand[0].playCost == 0 &&
                  smallCostRules.hand[1].playCost == 1,
              "cost context: NotBigSkillNoUseActPoint frees only non-big skills");
    }

    // ---- Round 59: PlayCard param2 discard / param3 skill override / cardParam1 ----
    {
        BattleRuntime payloadState = initial;
        CardState payloadA;
        payloadA.uid = "ally-1";
        payloadA.skillId = 30660111;
        CardState payloadB;
        payloadB.uid = "ally-1";
        payloadB.skillId = 30660131;
        payloadB.cardType = 6; // SKILL3: cost 0, distinguishes discard from no-discard
        CardState payloadC;
        payloadC.uid = "ally-1";
        payloadC.skillId = 30660121;
        payloadState.hand = {payloadA, payloadB, payloadC};
        payloadState.actPoint = 3;
        const CardOperValidation discarded = ValidateCardOpers(
            payloadState, rules,
            re1999::Json::parse(R"json([
                {"operType":2,"param1":1,"param2":1},
                {"operType":2,"param1":1}
            ])json"));
        Check(discarded.ok && discarded.playCost == 2,
              "PlayCard param2 discards the post-play index and exposes the next card");

        BattleRuntime discardOverflowState = initial;
        discardOverflowState.hand = {payloadA};
        discardOverflowState.actPoint = 3;
        const CardOperValidation discardOverflow = ValidateCardOpers(
            discardOverflowState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"param2":1}])json"));
        Check(!discardOverflow.ok && hasCode(discardOverflow.errors, "HAND_INDEX_OUT_OF_RANGE"),
              "PlayCard param2 out of range is rejected after param1 removal");

        BattleRuntime overrideState = initial;
        for (EntityRuntime& entity : overrideState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.buffs["cost-small"] =
                    re1999::Json{{"featureTypes", re1999::Json::array({"NotBigSkillNoUseActPoint"})}};
            }
        }
        overrideState.hand = {payloadA};
        overrideState.actPoint = 3;
        const CardOperValidation overridden = ValidateCardOpers(
            overrideState, rules,
            re1999::Json::parse(
                R"json([{"operType":2,"param1":1,"param3":30660131,"cardParam1":"30660131#ally-1"}])json"));
        const CardOperValidation notOverridden = ValidateCardOpers(
            overrideState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1}])json"));
        Check(overridden.ok && overridden.playCost == 1 && notOverridden.ok && notOverridden.playCost == 0,
              "PlayCard param3 overrides the played skill for cost while cardParam1 is accepted");
        const CardOperValidation badOverride = ValidateCardOpers(
            overrideState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1,"param3":999999}])json"));
        Check(!badOverride.ok && hasCode(badOverride.errors, "INVALID_CARD_SKILL"),
              "PlayCard param3 unknown skill is rejected");

        BattleRuntime zeroDiscardState = initial;
        zeroDiscardState.hand = {payloadA, payloadB};
        zeroDiscardState.actPoint = 3;
        const CardOperValidation zeroDiscard = ValidateCardOpers(
            zeroDiscardState, rules,
            re1999::Json::parse(R"json([
                {"operType":2,"param1":1,"param2":0},
                {"operType":2,"param1":1}
            ])json"));
        Check(zeroDiscard.ok && zeroDiscard.playCost == 1,
              "PlayCard param2=0 is treated as the UI no-discard sentinel");
    }

    // ---- Round 60: auto-combine after every local MoveCard/PlayCard op ----
    {
        BattleRuntime moveCombineState = initial;
        CardState moveA;
        moveA.uid = "ally-1";
        moveA.skillId = 30660111;
        CardState moveB;
        moveB.uid = "ally-1";
        moveB.skillId = 30660121;
        CardState moveA2 = moveA;
        moveCombineState.hand = {moveA, moveB, moveA2};
        moveCombineState.actPoint = 3;
        const CardOperValidation movedCombine = ValidateCardOpers(
            moveCombineState, rules,
            re1999::Json::parse(R"json([{"operType":1,"param1":3,"param2":1}])json"));
        Check(movedCombine.ok && movedCombine.finalHand.size() == 2 &&
                  movedCombine.finalHand[0].skillId == 30660112 &&
                  movedCombine.finalHand[1].skillId == 30660121,
              "auto-combine: MoveCard reorder runs adjacent combine and exposes upgraded final hand");

        BattleRuntime playCombineState = initial;
        CardState playA;
        playA.uid = "ally-1";
        playA.skillId = 30660111;
        CardState playB = playA;
        CardState playC = playA;
        playCombineState.hand = {playA, playB, playC};
        playCombineState.actPoint = 3;
        const CardOperValidation playedCombine = ValidateCardOpers(
            playCombineState, rules,
            re1999::Json::parse(R"json([{"operType":2,"param1":1}])json"));
        Check(playedCombine.ok && playedCombine.finalHand.size() == 1 &&
                  playedCombine.finalHand[0].skillId == 30660112,
              "auto-combine: PlayCard removal runs adjacent combine on the remaining hand");
    }

    // ---- Round 61: team bloodPool/heatScale snapshot fields ----
    {
        using Json = re1999::Json;
        BattleRuntime poolState = initial;
        Json poolFight = Json::parse(R"json({
            "curRound":1,"isFinish":false,"progress":1,"progressMax":9,
            "param":[],"progressList":[],
            "attacker":{
                "entitys":[{"uid":"ally-pool","modelId":3066,"teamType":1,
                            "attr":{"hp":500},"currentHp":400}],
                "bloodPool":{"value":3,"max":7},
                "heatScale":{"value":2,"max":6,"crystal":4}
            },
            "defender":{
                "entitys":[{"uid":"enemy-pool","modelId":180201,"teamType":2,
                            "attr":{"hp":300},"currentHp":200}]
            }
        })json");
        const ReplayResult poolRound1 = ApplyRoundPacket(
            poolState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", poolFight}}})}}})}},
            rules);
        const Json poolStateJson = BattleStateToJson(poolState);
        Check(poolRound1.ok && poolState.bloodPoolByTeam.at(1).value == 3 &&
                  poolState.bloodPoolByTeam.at(1).max == 7 && poolState.heatScaleByTeam.at(1).value == 2 &&
                  poolState.heatScaleByTeam.at(1).max == 6 && poolState.heatScaleByTeam.at(1).crystal == 4 &&
                  poolState.bloodPoolByTeam.find(2) == poolState.bloodPoolByTeam.end() &&
                  poolStateJson.at("bloodPool").size() == 1 && poolStateJson.at("bloodPool").at(0).value("teamType", 0) == 1 &&
                  poolStateJson.at("heatScale").at(0).value("crystal", 0) == 4,
              "FightData snapshot stores modeled team bloodPool and heatScale values");

        Json poolFight2 = poolFight;
        poolFight2["progress"] = 4;
        poolFight2["attacker"].erase("bloodPool");
        poolFight2["attacker"].erase("heatScale");
        const ReplayResult poolRound2 = ApplyRoundPacket(
            poolState,
            Json{{"curRound", 2},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", poolFight2}}})}}})}},
            rules);
        Check(poolRound2.ok && poolState.progress == 4 && poolState.bloodPoolByTeam.at(1).max == 7 &&
                  poolState.heatScaleByTeam.at(1).crystal == 4,
              "FightData snapshot omission preserves existing bloodPool/heatScale");
    }

    // ---- Round 62: PaTa runtime counters and switchBossSkill field preservation ----
    {
        using Json = re1999::Json;
        BattleRuntime paTaState = initial;
        paTaState.paTaBossInfo =
            Json{{"currCd", 9},
                 {"cdCfg", 9},
                 {"cfgCd", 9},
                 {"formId", 1},
                 {"roundUseLimit", 2},
                 {"exceedUseFree", 1},
                 {"type", 3},
                 {"params", Json::array({5})},
                 {"skills", Json::array()}};
        paTaState.paTaPreUsePower = 5;
        paTaState.paTaPreCostCd = 2;
        paTaState.paTaUseCardCount = 1;
        const ReplayResult paTaRound = ApplyRoundPacket(
            paTaState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 265},
                                                       {"assistBossInfo",
                                                        Json{{"currCd", 4},
                                                             {"cdCfg", 7},
                                                             {"formId", 2},
                                                             {"roundUseLimit", 99},
                                                             {"exceedUseFree", 99},
                                                             {"type", 99},
                                                             {"params", Json::array({9})},
                                                             {"skills",
                                                              Json::array({Json{{"skillId", 10},
                                                                                {"powerLow", 2}},
                                                                           Json{{"skillId", 20},
                                                                                {"powerLow", 1}}})}}}},
                                                      })}}})}},
            rules);
        const Json paTaStateJson = BattleStateToJson(paTaState);
        Check(paTaRound.ok && paTaState.paTaCurrCd.has_value() && *paTaState.paTaCurrCd == 4 &&
                  paTaState.paTaBossInfo->value("cdCfg", 0) == 7 &&
                  paTaState.paTaBossInfo->value("formId", 0) == 2 &&
                  paTaState.paTaBossInfo->at("skills").at(0).value("skillId", 0) == 20 &&
                  paTaState.paTaBossInfo->value("roundUseLimit", 0) == 2 &&
                  paTaState.paTaBossInfo->value("exceedUseFree", 0) == 1 &&
                  paTaState.paTaBossInfo->value("type", 0) == 3 &&
                  paTaState.paTaBossInfo->at("params").at(0).get<int>() == 5 &&
                  paTaState.paTaPreUsePower == 5 && paTaState.paTaPreCostCd == 2 &&
                  paTaState.paTaUseCardCount == 1 &&
                  paTaStateJson.at("paTaRuntime").value("preUsePower", 0) == 5 &&
                  paTaStateJson.at("paTaRuntime").value("preCostCd", 0) == 2 &&
                  paTaStateJson.at("paTaRuntime").value("useCardCount", 0) == 1,
              "effect 265 updates only currCd/cd/form/skills and preserves PaTa config and counters");
    }

    // ---- Round 63: customData type decoding and malformed JSON rejection ----
    {
        using Json = re1999::Json;
        BattleRuntime badCustomState = initial;
        const Json badCustomFight = Json::parse(R"json({
            "curRound":1,"isFinish":false,"progress":0,"progressMax":9,
            "param":[],"progressList":[],
            "customData":[{"type":1,"data":"not-json"}],
            "attacker":{"entitys":[{"uid":"ally-bad-custom","modelId":3066,"teamType":1,
                                    "attr":{"hp":500},"currentHp":400}]},
            "defender":{"entitys":[{"uid":"enemy-bad-custom","modelId":180201,"teamType":2,
                                    "attr":{"hp":300},"currentHp":200}]}
        })json");
        const ReplayResult badCustom = ApplyRoundPacket(
            badCustomState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", badCustomFight}}})}}})}},
            rules);
        Check(!badCustom.ok && hasCode(badCustom.errors, "INVALID_FIELD") &&
                  badCustomState.customDataByType.empty() && badCustomState.entities.size() == 4,
              "customData JSON decode failure is rejected atomically");

        Json badRelicFight = badCustomFight;
        badRelicFight["customData"] =
            Json::array({Json{{"type", 7},
                              {"data", std::string(R"({"buffId2CheckRelicMap":"not-json"})")}}});
        BattleRuntime badRelicState = initial;
        const ReplayResult badRelic = ApplyRoundPacket(
            badRelicState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 337}, {"fight", badRelicFight}}})}}})}},
            rules);
        Check(!badRelic.ok && hasCode(badRelic.errors, "INVALID_FIELD") &&
                  !badRelicState.rouge2BuffId2RelicDict.has_value() &&
                  badRelicState.customDataByType.empty() && badRelicState.entities.size() == 4,
              "Rouge2 buffId2CheckRelicMap malformed nested JSON is rejected atomically");
    }

    // ---- Round 65: work-layer bloodPool/heatScale effects 333/334/335 ----
    {
        BattleRuntime scaleState = initial;
        const ReplayResult scaleRound = ApplyRoundPacket(
            scaleState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({
                                         Json{{"effectType", 333}, {"configEffect", 0}, {"effectNum", 1}, {"effectNum1", 5}},
                                         Json{{"effectType", 334}, {"configEffect", 0}, {"effectNum", 1}, {"effectNum1", 3}},
                                         Json{{"effectType", 335}, {"configEffect", 0}, {"effectNum", 1}, {"effectNum1", -2}},
                                         Json{{"effectType", 333}, {"configEffect", 1}, {"effectNum", 2}, {"effectNum1", 4}},
                                         Json{{"effectType", 334}, {"configEffect", 1}, {"effectNum", 2}, {"effectNum1", 2}},
                                         Json{{"effectType", 335}, {"configEffect", 1}, {"effectNum", 2}, {"effectNum1", 3}},
                                         Json{{"effectType", 335}, {"configEffect", 9}, {"effectNum", 1}, {"effectNum1", 99}},
                                     })}}})}},
            rules);
        Check(scaleRound.ok && scaleRound.events.size() == 7 &&
                  scaleState.bloodPoolByTeam.at(1).max == 8 && scaleState.bloodPoolByTeam.at(1).value == -2 &&
                  scaleState.bloodPoolByTeam.find(2) == scaleState.bloodPoolByTeam.end() &&
                  scaleState.heatScaleByTeam.at(2).max == 6 && scaleState.heatScaleByTeam.at(2).value == 3 &&
                  scaleState.heatScaleByTeam.at(2).crystal == 0 &&
                  scaleState.heatScaleByTeam.find(1) == scaleState.heatScaleByTeam.end() &&
                  scaleRound.events[0].value("kind", std::string()) == "blood-pool-max-create" &&
                  scaleRound.events[1].value("kind", std::string()) == "blood-pool-max-change" &&
                  scaleRound.events[2].value("kind", std::string()) == "blood-pool-value-change" &&
                  scaleRound.events[3].value("kind", std::string()) == "heat-scale-max-create" &&
                  scaleRound.events[4].value("kind", std::string()) == "heat-scale-max-change" &&
                  scaleRound.events[5].value("kind", std::string()) == "heat-scale-value-change" &&
                  scaleRound.events[6].value("kind", std::string()) == "blood-pool-config-noop",
              "effects 333/334/335 create and mutate bloodPool/heatScale by configEffect/teamType/delta");

        BattleRuntime badScaleState = initial;
        const ReplayResult badScale = ApplyRoundPacket(
            badScaleState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 335},
                                                       {"configEffect", 0},
                                                       {"effectNum", 3},
                                                       {"effectNum1", 1}}})}}})}},
            rules);
        Check(!badScale.ok && hasCode(badScale.errors, "MISSING_FIELD") &&
                  badScaleState.bloodPoolByTeam.empty() && badScaleState.entities.size() == 4,
              "effects 333/334/335 reject invalid teamType atomically");
    }

    // ---- Round 66: work-layer magic circle 138/139/140/340 ----
    {
        using Json = re1999::Json;
        const Json fullCircle = Json{{"magicCircleId", 12},
                                     {"round", 3},
                                     {"createUid", "ally-new"},
                                     {"electricLevel", 4},
                                     {"electricProgress", 5},
                                     {"maxElectricProgress", 6}};
        const auto packetWithEffects = [](const Json& effects) {
            return Json{{"curRound", 1},
                        {"fightVersion", 4},
                        {"isFinish", false},
                        {"fightStep",
                         Json::array({Json{{"actType", 3}, {"actEffect", effects}}})}};
        };

        Json mismatchCircle = fullCircle;
        mismatchCircle["magicCircleId"] = 99;
        BattleRuntime circleState = initial;
        const ReplayResult circleRound = ApplyRoundPacket(
            circleState,
            packetWithEffects(Json::array({
                Json{{"effectType", 138}, {"magicCircle", fullCircle}},
                Json{{"effectType", 140},
                     {"magicCircle", Json{{"magicCircleId", 12}, {"electricProgress", 9}}}},
                Json{{"effectType", 140}, {"magicCircle", mismatchCircle}},
                Json{{"effectType", 139}, {"reserveId", "12"}},
                Json{{"effectType", 139}, {"reserveId", 12}},
                Json{{"effectType", 340},
                     {"magicCircle", Json{{"magicCircleId", 22}, {"electricLevel", 7}}}},
                Json{{"effectType", 340}, {"magicCircle", Json{{"magicCircleId", 23}, {"round", 8}}}},
            })),
            rules);
        Check(circleRound.ok && circleRound.events.size() == 7 &&
                  circleRound.events[0].value("kind", std::string()) == "magic-circle-add" &&
                  circleRound.events[0].at("magicCircle").value("round", 0) == 3 &&
                  circleRound.events[1].value("kind", std::string()) == "magic-circle-update" &&
                  circleRound.events[1].value("applied", false) &&
                  circleRound.events[1].at("magicCircle").value("magicCircleId", 0) == 12 &&
                  circleRound.events[1].at("magicCircle").value("electricProgress", 0) == 9 &&
                  !circleRound.events[1].at("magicCircle").contains("round") &&
                  !circleRound.events[1].at("magicCircle").contains("electricLevel") &&
                  circleRound.events[2].value("kind", std::string()) == "magic-circle-update" &&
                  !circleRound.events[2].value("applied", true) &&
                  circleRound.events[2].value("reason", std::string()) == "id-mismatch" &&
                  circleRound.events[3].value("kind", std::string()) == "magic-circle-delete" &&
                  circleRound.events[3].value("deleted", false) &&
                  !circleRound.events[3].at("magicCircle").contains("magicCircleId") &&
                  circleRound.events[3].at("magicCircle").value("electricProgress", 0) == 9 &&
                  circleRound.events[4].value("kind", std::string()) == "magic-circle-delete" &&
                  !circleRound.events[4].value("deleted", true) &&
                  circleRound.events[5].value("kind", std::string()) == "magic-circle-upgrade" &&
                  circleRound.events[5].value("applied", false) &&
                  circleRound.events[5].at("magicCircle").value("magicCircleId", 0) == 22 &&
                  circleRound.events[6].value("kind", std::string()) == "magic-circle-upgrade" &&
                  circleRound.events[6].value("applied", false) &&
                  circleState.magicCircle.has_value() &&
                  circleState.magicCircle->value("magicCircleId", 0) == 23 &&
                  circleState.magicCircle->value("round", 0) == 8 &&
                  !circleState.magicCircle->contains("electricProgress") &&
                  !circleState.magicCircle->contains("createUid") &&
                  !circleState.magicCircle->contains("electricLevel") &&
                  !circleState.magicCircle->contains("maxElectricProgress"),
              "work-layer magic circle: add refresh, same-id update, mismatch no-op, delete preserves fields, upgrade overwrites");

        const Json circleJson = BattleStateToJson(circleState);
        Check(circleJson.at("magicCircle").value("magicCircleId", 0) == 23 &&
                  circleJson.at("magicCircle").value("round", 0) == 8 &&
                  !circleJson.at("magicCircle").contains("electricProgress"),
              "work-layer magic circle is projected to BattleState with six-field refresh semantics");

        BattleRuntime badFieldState = initial;
        const ReplayResult badField = ApplyRoundPacket(
            badFieldState,
            packetWithEffects(Json::array(
                {Json{{"effectType", 138}, {"magicCircle", Json{{"magicCircleId", "12"}}}}})),
            rules);
        Check(!badField.ok && hasCode(badField.errors, "INVALID_FIELD") &&
                  !badFieldState.magicCircle.has_value() && badFieldState.entities.size() == 4,
              "work-layer magic circle rejects non-integer magicCircleId atomically");

        BattleRuntime missingCircleState = initial;
        const ReplayResult missingCircle =
            ApplyRoundPacket(missingCircleState,
                             packetWithEffects(Json::array({Json{{"effectType", 340}}})), rules);
        Check(!missingCircle.ok && hasCode(missingCircle.errors, "MISSING_FIELD") &&
                  !missingCircleState.magicCircle.has_value(),
              "work-layer magic circle upgrade requires a magicCircle payload");

        BattleRuntime badReserveState = initial;
        const ReplayResult badReserve = ApplyRoundPacket(
            badReserveState,
            packetWithEffects(Json::array({
                Json{{"effectType", 138}, {"magicCircle", fullCircle}},
                Json{{"effectType", 139}, {"reserveId", "not-an-integer"}},
            })),
            rules);
        Check(!badReserve.ok && hasCode(badReserve.errors, "INVALID_FIELD") &&
                  !badReserveState.magicCircle.has_value() && badReserveState.entities.size() == 4,
              "work-layer magic circle rejects invalid delete reserveId atomically");
    }

    // ---- Round 67: work-layer heatScale crystal 358 + qteTotal 388 ----
    {
        using Json = re1999::Json;
        BattleRuntime qteState = initial;
        const ReplayResult qteRound = ApplyRoundPacket(
            qteState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({
                                         Json{{"effectType", 333}, {"configEffect", 1}, {"effectNum", 1}, {"effectNum1", 4}},
                                         Json{{"effectType", 358}, {"teamType", 1}, {"effectNum", 2}},
                                         Json{{"effectType", 358}, {"teamType", 2}, {"effectNum", 5}},
                                         Json{{"effectType", 388}, {"effectNum", 12345}},
                                     })}}})}},
            rules);
        Check(qteRound.ok && qteRound.events.size() == 4 &&
                  qteState.heatScaleByTeam.at(1).crystal == 2 &&
                  qteState.heatScaleByTeam.at(1).max == 4 && qteState.heatScaleByTeam.at(1).value == 0 &&
                  qteState.heatScaleByTeam.find(2) == qteState.heatScaleByTeam.end() &&
                  qteRound.events[1].value("kind", std::string()) == "heat-scale-crystal-select" &&
                  qteRound.events[1].value("applied", false) &&
                  qteRound.events[1].value("crystalBefore", -1) == 0 &&
                  qteRound.events[1].value("crystalAfter", -1) == 2 &&
                  !qteRound.events[2].value("applied", true) &&
                  qteRound.events[2].value("reason", std::string()) == "heat-scale-missing" &&
                  qteRound.events[3].value("kind", std::string()) == "qte-total-damage-update" &&
                  qteRound.events[3].value("qteTotal", 0) == 12345 && qteState.qteTotal == 12345,
              "effects 358/388 set existing heatScale.crystal and qteTotal without creating a missing heatScale");

        const Json qteJson = BattleStateToJson(qteState);
        Check(qteJson.at("qteTotal").get<std::int64_t>() == 12345 &&
                  qteJson.at("heatScale").size() == 1 &&
                  qteJson.at("heatScale").at(0).value("teamType", 0) == 1 &&
                  qteJson.at("heatScale").at(0).value("crystal", 0) == 2 &&
                  qteJson.at("heatScale").at(0).value("max", 0) == 4,
              "Round67 outputs qteTotal and updated heatScale crystal in BattleState");

        BattleRuntime badQteState = initial;
        const ReplayResult badQte = ApplyRoundPacket(
            badQteState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 388}}})}}})}},
            rules);
        Check(!badQte.ok && hasCode(badQte.errors, "MISSING_FIELD") && badQteState.qteTotal == 0 &&
                  badQteState.entities.size() == 4,
              "effect 388 requires an integer effectNum and rejects atomically");

        BattleRuntime badCrystalState = initial;
        const ReplayResult badCrystal = ApplyRoundPacket(
            badCrystalState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 358}, {"teamType", 3}, {"effectNum", 1}}})}}})}},
            rules);
        Check(!badCrystal.ok && hasCode(badCrystal.errors, "MISSING_FIELD") &&
                  badCrystalState.heatScaleByTeam.empty(),
              "effect 358 validates teamType and rejects without mutating heatScale");
    }

    // ---- Round 80: round power -> FightModel.power projection ----
    {
        using Json = re1999::Json;
        BattleRuntime powerState = initial;
        const ReplayResult powerRound1 = ApplyRoundPacket(
            powerState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"power", 12}},
            rules);
        Check(powerRound1.ok && powerRound1.events.size() == 1 &&
                  powerRound1.events[0].value("kind", std::string()) == "power-set" &&
                  powerRound1.events[0].value("before", -1) == initial.power &&
                  powerRound1.events[0].value("after", 0) == 12 && powerState.power == 12,
              "round power updates FightModel.power with before/after event");

        const Json powerJson1 = BattleStateToJson(powerState);
        Check(powerJson1.value("power", 0) == 12, "Round80 power is projected to BattleState");

        const ReplayResult powerRound2 = ApplyRoundPacket(
            powerState,
            Json{{"curRound", 2}, {"fightVersion", 4}, {"isFinish", false}, {"fightStep", Json::array()}},
            rules);
        Check(powerRound2.ok && powerRound2.events.empty() && powerState.power == 12,
              "missing power preserves previous FightModel.power");

        const ReplayResult powerRound3 = ApplyRoundPacket(
            powerState,
            Json{{"curRound", 3},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"power", 5}},
            rules);
        Check(powerRound3.ok && powerRound3.events.size() == 1 &&
                  powerRound3.events[0].value("before", -1) == 12 &&
                  powerRound3.events[0].value("after", 0) == 5 && powerState.power == 5,
              "later power value overwrites the previous value");

        BattleRuntime badPowerState = initial;
        const ReplayResult badPower = ApplyRoundPacket(
            badPowerState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"power", "12"}},
            rules);
        Check(!badPower.ok && hasCode(badPower.errors, "INVALID_FIELD") &&
                  badPowerState.power == initial.power,
              "power rejects non-integer input atomically");
    }

    // ---- Round 79: round skillInfos -> clothSkillInfos projection ----
    {
        using Json = re1999::Json;
        BattleRuntime skillState = initial;
        const ReplayResult skillRound1 = ApplyRoundPacket(
            skillState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"skillInfos",
                  Json::array({Json{{"skillId", 7001},
                                    {"cd", 2},
                                    {"needPower", 3},
                                    {"type", 4}},
                               Json{{"skillId", 7002},
                                    {"cd", 0},
                                    {"needPower", 1},
                                    {"type", 0}}})}},
            rules);
        Check(skillRound1.ok && skillRound1.events.size() == 1 &&
                  skillRound1.events[0].value("kind", std::string()) == "cloth-skill-info-update" &&
                  skillRound1.events[0].value("count", 0) == 2 &&
                  skillState.clothSkillInfos.size() == 2 &&
                  skillState.clothSkillInfos[0].value("skillId", 0) == 7001 &&
                  skillState.clothSkillInfos[0].value("cd", 0) == 2 &&
                  skillState.clothSkillInfos[0].value("needPower", 0) == 3 &&
                  skillState.clothSkillInfos[0].value("type", 0) == 4 &&
                  skillState.clothSkillInfos[1].value("skillId", 0) == 7002,
              "round skillInfos replaces cloth skill list in input order");

        const Json skillJson1 = BattleStateToJson(skillState);
        Check(skillJson1.at("clothSkillInfos").size() == 2 &&
                  skillJson1.at("clothSkillInfos").at(0).value("skillId", 0) == 7001 &&
                  skillJson1.at("clothSkillInfos").at(1).value("needPower", 0) == 1,
              "Round79 clothSkillInfos projected to BattleState");

        const ReplayResult skillRound2 = ApplyRoundPacket(
            skillState,
            Json{{"curRound", 2},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"skillInfos", Json::array()}},
            rules);
        Check(skillRound2.ok && skillState.clothSkillInfos.size() == 2 &&
                  skillState.clothSkillInfos[0].value("skillId", 0) == 7001,
              "empty skillInfos array preserves cloth skill list");

        const ReplayResult skillRound3 = ApplyRoundPacket(
            skillState,
            Json{{"curRound", 3},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"skillInfos", Json::array({Json{{"skillId", 8001}, {"cd", 9}}})}},
            rules);
        Check(skillRound3.ok && skillState.clothSkillInfos.size() == 1 &&
                  skillState.clothSkillInfos[0].value("skillId", 0) == 8001 &&
                  skillState.clothSkillInfos[0].value("cd", 0) == 9 &&
                  !skillState.clothSkillInfos[0].contains("needPower") &&
                  !skillState.clothSkillInfos[0].contains("type"),
              "non-empty skillInfos replaces the whole list and omits absent optional fields");

        BattleRuntime badSkillState = initial;
        const ReplayResult badSkill = ApplyRoundPacket(
            badSkillState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"skillInfos", Json::array({Json{{"skillId", 7001}, {"cd", "bad"}}})}},
            rules);
        Check(!badSkill.ok && hasCode(badSkill.errors, "INVALID_FIELD") && badSkillState.clothSkillInfos.empty(),
              "skillInfos rejects non-integer cd atomically");

        BattleRuntime missingSkillState = initial;
        const ReplayResult missingSkill = ApplyRoundPacket(
            missingSkillState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"skillInfos", Json::array({Json{{"cd", 1}}})}},
            rules);
        Check(!missingSkill.ok && hasCode(missingSkill.errors, "MISSING_FIELD") &&
                  missingSkillState.clothSkillInfos.empty(),
              "skillInfos requires integer skillId and rejects atomically");
    }

    // ---- Round 78: round heroSpAttributes projection ----
    {
        using Json = re1999::Json;
        BattleRuntime spState = initial;
        const ReplayResult spRound1 = ApplyRoundPacket(
            spState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"heroSpAttributes",
                  Json::array({Json{{"uid", "ally-1"},
                                    {"attribute",
                                     Json{{"revive", 1},
                                          {"heal", 20},
                                          {"absorb", 5},
                                          {"charmResistances", 1000},
                                          {"reboundDmg", 99}}}}})}},
            rules);
        Check(spRound1.ok && spRound1.events.size() == 1 &&
                  spRound1.events[0].value("kind", std::string()) == "hero-sp-attribute-update" &&
                  spRound1.events[0].value("uid", std::string()) == "ally-1" &&
                  spRound1.events[0].at("attribute").value("revive", 0) == 1 &&
                  spRound1.events[0].at("attribute").value("heal", 0) == 20 &&
                  spRound1.events[0].at("attribute").value("absorb", 0) == 5 &&
                  spRound1.events[0].at("attribute").value("charmResistances", 0) == 1000 &&
                  !spRound1.events[0].at("attribute").contains("reboundDmg") &&
                  spState.heroSpAttributes.size() == 1 &&
                  spState.heroSpAttributes.at("ally-1").value("revive", 0) == 1 &&
                  !spState.heroSpAttributes.at("ally-1").contains("reboundDmg"),
              "round heroSpAttributes stores the 24 HeroSpAttributeMO fields and drops non-MO constructor fields");

        const Json spJson1 = BattleStateToJson(spState);
        Check(spJson1.at("heroSpAttributes").size() == 1 &&
                  spJson1.at("heroSpAttributes").at(0).value("uid", std::string()) == "ally-1" &&
                  spJson1.at("heroSpAttributes").at(0).at("attribute").value("heal", 0) == 20,
              "Round78 heroSpAttributes projected to BattleState");

        const ReplayResult spRound2 = ApplyRoundPacket(
            spState,
            Json{{"curRound", 2},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"heroSpAttributes",
                  Json::array({Json{{"uid", "ally-1"}, {"attribute", Json{{"revive", 2}}}}})}},
            rules);
        Check(spRound2.ok && spState.heroSpAttributes.at("ally-1").value("revive", 0) == 2 &&
                  !spState.heroSpAttributes.at("ally-1").contains("heal") &&
                  !spState.heroSpAttributes.at("ally-1").contains("absorb"),
              "heroSpAttributes entry replaces the uid's MO fields (missing fields become nil)");

        const ReplayResult spRound3 = ApplyRoundPacket(
            spState,
            Json{{"curRound", 3},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"heroSpAttributes", Json::array()}},
            rules);
        Check(spRound3.ok && spState.heroSpAttributes.size() == 1 &&
                  spState.heroSpAttributes.at("ally-1").value("revive", 0) == 2,
              "empty heroSpAttributes array preserves previous MO map");

        BattleRuntime badSpState = initial;
        const ReplayResult badSp = ApplyRoundPacket(
            badSpState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"heroSpAttributes",
                  Json::array({Json{{"uid", "ally-1"}, {"attribute", Json{{"heal", "bad"}}}}})}},
            rules);
        Check(!badSp.ok && hasCode(badSp.errors, "INVALID_FIELD") && badSpState.heroSpAttributes.empty(),
              "heroSpAttributes rejects non-integer attribute fields atomically");

        BattleRuntime missingSpState = initial;
        const ReplayResult missingSp = ApplyRoundPacket(
            missingSpState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"heroSpAttributes", Json::array({Json{{"uid", "ally-1"}}})}},
            rules);
        Check(!missingSp.ok && hasCode(missingSp.errors, "MISSING_FIELD") &&
                  missingSpState.heroSpAttributes.empty(),
              "heroSpAttributes requires an attribute object and rejects atomically");
    }

    // ---- Round 76: random-dice presentation-only 353 ----
    {
        using Json = re1999::Json;
        BattleRuntime diceState = initial;
        const ReplayResult diceRound = ApplyRoundPacket(
            diceState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 353},
                                                       {"effectNum", 1},
                                                       {"targetId", "ally-1"}}})}}})}},
            rules);
        Check(diceRound.ok && diceRound.events.size() == 1 &&
                  diceRound.events[0].value("kind", std::string()) == "presentation" &&
                  diceRound.events[0].value("presentationOnly", false) &&
                  diceRound.events[0].value("effectType", 0) == 353 &&
                  diceState.entities.size() == initial.entities.size() &&
                  diceState.entities[0].currentHp == initial.entities[0].currentHp &&
                  diceState.hand.empty() && !diceState.magicCircle.has_value(),
              "effect 353 is accepted as dice-view presentation and leaves BattleState unchanged");
    }

    // ---- Round 75: client-effect presentation-only 339 ----
    {
        using Json = re1999::Json;
        BattleRuntime clientEffectState = initial;
        const ReplayResult clientEffectRound = ApplyRoundPacket(
            clientEffectState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 339},
                                                       {"effectNum", 5},
                                                       {"targetId", "ally-1"}}})}}})}},
            rules);
        Check(clientEffectRound.ok && clientEffectRound.events.size() == 1 &&
                  clientEffectRound.events[0].value("kind", std::string()) == "presentation" &&
                  clientEffectRound.events[0].value("presentationOnly", false) &&
                  clientEffectRound.events[0].value("effectType", 0) == 339 &&
                  clientEffectState.entities.size() == initial.entities.size() &&
                  clientEffectState.entities[0].currentHp == initial.entities[0].currentHp &&
                  clientEffectState.hand.empty() && !clientEffectState.magicCircle.has_value(),
              "effect 339 is accepted as client presentation and leaves BattleState unchanged");
    }

    // ---- Round 73: additional presentation-only work-only effects ----
    {
        using Json = re1999::Json;
        const std::vector<int> presentationTypes = {222, 246, 249, 279, 351};
        Json effects = Json::array();
        for (const int effectType : presentationTypes)
        {
            effects.push_back(Json{{"effectType", effectType},
                                   {"targetId", "enemy-1"},
                                   {"effectNum", 1},
                                   {"reserveStr", "client-effect-only"}});
        }
        BattleRuntime presentationState = initial;
        const ReplayResult presentationRound = ApplyRoundPacket(
            presentationState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array({Json{{"actType", 3}, {"actEffect", effects}}})}},
            rules);
        bool allPresentation = presentationRound.ok && presentationRound.events.size() == presentationTypes.size();
        for (std::size_t i = 0; allPresentation && i < presentationRound.events.size(); ++i)
        {
            allPresentation = presentationRound.events[i].value("kind", std::string()) == "presentation" &&
                              presentationRound.events[i].value("presentationOnly", false) &&
                              presentationRound.events[i].value("effectType", 0) == presentationTypes[i];
        }
        Check(allPresentation, "5 additional work-only presentation effects emit presentation events without rejection");
        Check(presentationState.entities.size() == initial.entities.size() &&
                  presentationState.entities[0].currentHp == initial.entities[0].currentHp &&
                  presentationState.entities[1].currentHp == initial.entities[1].currentHp &&
                  presentationState.hand.empty() && presentationState.qteTotal == 0 &&
                  !presentationState.magicCircle.has_value(),
              "Round73 presentation-only effects leave replay state unchanged");
    }

    // ---- Round 72: work-layer notify bind contract 241 ----
    {
        using Json = re1999::Json;
        BattleRuntime notifyState = initial;
        const ReplayResult notifyRound = ApplyRoundPacket(
            notifyState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 241},
                                                       {"targetId", "ally-1"},
                                                       {"reserveStr", "ally-1#ally-2#"}}})}}})}},
            rules);
        Check(notifyRound.ok && notifyRound.events.size() == 1 &&
                  notifyRound.events[0].value("kind", std::string()) == "notify-contract-bind" &&
                  notifyRound.events[0].value("entityId", std::string()) == "ally-1" &&
                  notifyRound.events[0].at("candidateUids").size() == 3 &&
                  notifyRound.events[0].at("candidateUids").at(0) == "ally-1" &&
                  notifyRound.events[0].at("candidateUids").at(1) == "ally-2" &&
                  notifyRound.events[0].at("candidateUids").at(2) == "" &&
                  notifyState.notifyContract.has_value() &&
                  notifyState.notifyContract->value("entityId", std::string()) == "ally-1" &&
                  notifyState.notifyContract->at("candidateUids").size() == 3,
              "effect 241 stores notify entity and hash-split contract candidates preserving empty segments");

        const Json notifyJson = BattleStateToJson(notifyState);
        Check(notifyJson.at("notifyContract").value("entityId", std::string()) == "ally-1" &&
                  notifyJson.at("notifyContract").at("candidateUids").size() == 3,
              "Round72 notifyContract is projected to BattleState");

        const ReplayResult notifyClear = ApplyRoundPacket(
            notifyState,
            Json{{"curRound", 2},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 241}, {"reserveStr", ""}}})}}})}},
            rules);
        Check(notifyClear.ok && notifyClear.events.size() == 1 &&
                  notifyClear.events[0].at("entityId").is_null() &&
                  notifyClear.events[0].at("candidateUids").size() == 1 &&
                  notifyClear.events[0].at("candidateUids").at(0) == "" &&
                  notifyState.notifyContract.has_value() &&
                  notifyState.notifyContract->at("entityId").is_null(),
              "effect 241 with no targetId clears notify entity while splitting empty reserveStr");

        BattleRuntime badNotifyState = initial;
        const ReplayResult badNotify = ApplyRoundPacket(
            badNotifyState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 241}, {"targetId", "ally-1"}}})}}})}},
            rules);
        Check(!badNotify.ok && hasCode(badNotify.errors, "MISSING_FIELD") &&
                  !badNotifyState.notifyContract.has_value(),
              "effect 241 requires reserveStr and rejects atomically");

        BattleRuntime badTargetNotifyState = initial;
        const ReplayResult badTargetNotify = ApplyRoundPacket(
            badTargetNotifyState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 241},
                                                       {"targetId", Json::array({1})},
                                                       {"reserveStr", "ally-1"}}})}}})}},
            rules);
        Check(!badTargetNotify.ok && hasCode(badTargetNotify.errors, "INVALID_FIELD") &&
                  !badTargetNotifyState.notifyContract.has_value(),
              "effect 241 rejects non-string/non-integer targetId atomically");
    }

    // ---- Round 70: work-layer round offset 318 ----
    {
        using Json = re1999::Json;
        const std::int64_t initialMax = initial.maxRound;
        BattleRuntime roundOffsetState = initial;
        const ReplayResult offset3 = ApplyRoundPacket(
            roundOffsetState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 318}, {"effectNum", 3}}})}}})}},
            rules);
        Check(offset3.ok && offset3.events.size() == 1 &&
                  offset3.events[0].value("kind", std::string()) == "round-offset" &&
                  offset3.events[0].value("maxRoundBefore", -1) == initialMax &&
                  offset3.events[0].value("roundOffsetBefore", -1) == 0 &&
                  offset3.events[0].value("effectiveMaxBefore", -1) == initialMax &&
                  offset3.events[0].value("maxRoundAfter", -1) == initialMax + 3 &&
                  offset3.events[0].value("roundOffsetAfter", -1) == 3 &&
                  offset3.events[0].value("effectiveMaxAfter", -1) == initialMax &&
                  roundOffsetState.maxRound == initialMax + 3 && roundOffsetState.roundOffset == 3 &&
                  roundOffsetState.maxRound - roundOffsetState.roundOffset == initialMax,
              "effect 318 shifts raw maxRound and roundOffset while preserving getMaxRound()");

        const Json offsetJson = BattleStateToJson(roundOffsetState);
        Check(offsetJson.value("maxRound", 0) == initialMax + 3 && offsetJson.value("roundOffset", 0) == 3 &&
                  offsetJson.value("maxRoundEffective", 0) == initialMax,
              "Round70 projects maxRound, roundOffset and maxRoundEffective to BattleState");

        const ReplayResult offset1 = ApplyRoundPacket(
            roundOffsetState,
            Json{{"curRound", 2},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 318}, {"effectNum", 1}}})}}})}},
            rules);
        Check(offset1.ok && offset1.events.size() == 1 &&
                  offset1.events[0].value("effectiveMaxBefore", -1) == initialMax &&
                  offset1.events[0].value("effectiveMaxAfter", -1) == initialMax &&
                  roundOffsetState.maxRound == initialMax + 1 && roundOffsetState.roundOffset == 1,
              "repeated effect 318 recomputes from effective maxRound and preserves it");

        BattleRuntime badOffsetState = initial;
        const ReplayResult badOffset = ApplyRoundPacket(
            badOffsetState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 318}}})}}})}},
            rules);
        Check(!badOffset.ok && hasCode(badOffset.errors, "MISSING_FIELD") &&
                  badOffsetState.maxRound == initialMax && badOffsetState.roundOffset == 0,
              "effect 318 requires an integer effectNum and rejects atomically");
    }

    // ---- Round 69: BFSG skill start/end flags 161/158 ----
    {
        using Json = re1999::Json;
        BattleRuntime bfsgState = initial;
        const ReplayResult startEndStart = ApplyRoundPacket(
            bfsgState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 161}},
                                                  Json{{"effectType", 158}},
                                                  Json{{"effectType", 161}}})}}})}},
            rules);
        Check(startEndStart.ok && startEndStart.events.size() == 3 &&
                  startEndStart.events[0].value("kind", std::string()) == "bfsg-skill-start" &&
                  startEndStart.events[0].value("forceParallelSkill", false) &&
                  startEndStart.events[0].value("bfsgUniqueSkillActive", false) &&
                  startEndStart.events[1].value("kind", std::string()) == "bfsg-skill-end" &&
                  !startEndStart.events[1].value("forceParallelSkill", true) &&
                  !startEndStart.events[1].value("bfsgUniqueSkillActive", true) &&
                  startEndStart.events[2].value("kind", std::string()) == "bfsg-skill-start" &&
                  bfsgState.forceParallelSkill && bfsgState.bfsgUniqueSkillActive,
              "effects 161/158 toggle forceParallelSkill and bfsgUniqueSkillActive in order");

        const Json bfsgJson = BattleStateToJson(bfsgState);
        Check(bfsgJson.value("forceParallelSkill", false) && bfsgJson.value("bfsgUniqueSkillActive", false),
              "Round69 BFSG skill flags are projected to BattleState");

        const ReplayResult endNextRound = ApplyRoundPacket(
            bfsgState,
            Json{{"curRound", 2},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 3},
                                    {"actEffect", Json::array({Json{{"effectType", 158}}})}}})}},
            rules);
        Check(endNextRound.ok && endNextRound.events.size() == 1 &&
                  endNextRound.events[0].value("kind", std::string()) == "bfsg-skill-end" &&
                  !bfsgState.forceParallelSkill && !bfsgState.bfsgUniqueSkillActive,
              "effect 158 clears BFSG flags on a later round");
    }

    // ---- Round 68: presentation-only work-only effects ----
    {
        using Json = re1999::Json;
        const std::vector<int> presentationTypes = {198, 341, 342, 344, 352, 367, 1000, 1001};
        Json effects = Json::array();
        for (const int effectType : presentationTypes)
        {
            effects.push_back(Json{{"effectType", effectType},
                                   {"targetId", "enemy-1"},
                                   {"effectNum", 1},
                                   {"reserveStr", "client-presentation-only"}});
        }
        BattleRuntime presentationState = initial;
        const ReplayResult presentationRound = ApplyRoundPacket(
            presentationState,
            Json{{"curRound", 1},
                 {"fightVersion", 4},
                 {"isFinish", false},
                 {"fightStep", Json::array({Json{{"actType", 3}, {"actEffect", effects}}})}},
            rules);
        bool allPresentation = presentationRound.ok && presentationRound.events.size() == presentationTypes.size();
        for (std::size_t i = 0; allPresentation && i < presentationRound.events.size(); ++i)
        {
            allPresentation = presentationRound.events[i].value("kind", std::string()) == "presentation" &&
                              presentationRound.events[i].value("presentationOnly", false) &&
                              presentationRound.events[i].value("effectType", 0) == presentationTypes[i];
        }
        Check(allPresentation, "8 work-only presentation effects emit presentation events without rejection");
        Check(presentationState.entities.size() == initial.entities.size() &&
                  presentationState.entities[0].currentHp == initial.entities[0].currentHp &&
                  presentationState.entities[1].currentHp == initial.entities[1].currentHp &&
                  presentationState.hand.empty() && presentationState.qteTotal == 0 &&
                  !presentationState.magicCircle.has_value(),
              "presentation-only work effects leave replay state unchanged");
    }

    // ---- Round 53: actType=4 CHANGEHERO replaces entities and moves lists ----
    {
        using Json = re1999::Json;
        const auto stateHasEntity = [](const Json& state, const std::string& uid) {
            for (const Json& entity : state.at("entities"))
            {
                if (entity.value("entityId", std::string()) == uid)
                {
                    return true;
                }
            }
            return false;
        };

        BattleRuntime heroState = initial;
        for (EntityRuntime& entity : heroState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.position = 2;
            }
        }
        EntityRuntime heroSub;
        heroSub.entityId = "ally-sub";
        heroSub.characterId = "3066";
        heroSub.team = "ally";
        heroSub.maxHp = 1000;
        heroSub.currentHp = 900;
        heroSub.position = 5;
        heroSub.isSub = true;
        heroState.entities.push_back(heroSub);
        const ReplayResult heroStep = ApplyRoundPacket(
            heroState,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":4,"fromId":"ally-sub","toId":"ally-1"}]})json"),
            rules);
        const Json heroStateJson = BattleStateToJson(heroState);
        Check(heroStep.ok && heroStep.events.size() == 1 &&
                  heroStep.events[0].value("kind", std::string()) == "hero-change" &&
                  heroStep.events[0].value("changed", false) &&
                  heroStep.events[0].value("targetFound", false) &&
                  heroStep.events[0].value("targetWasInList", false) &&
                  heroStep.events[0].value("fromWasSub", false) &&
                  heroStep.events[0].value("positionMoved", false) &&
                  heroStep.events[0].value("replacements", -1) == 0 &&
                  heroStep.events[0].value("activeEntityCount", 0) == 4 && heroState.entities.size() == 5 &&
                  findEntity(heroState, "ally-sub") != nullptr && findEntity(heroState, "ally-sub")->inList &&
                  !findEntity(heroState, "ally-sub")->isSub && findEntity(heroState, "ally-sub")->position == 2 &&
                  findEntity(heroState, "ally-1") != nullptr && !findEntity(heroState, "ally-1")->inList &&
                  !findEntity(heroState, "ally-1")->isSub && findEntity(heroState, "ally-1")->position == -1 &&
                  heroState.round == 2 && heroStateJson.at("entities").size() == 4 &&
                  !stateHasEntity(heroStateJson, "ally-1") && stateHasEntity(heroStateJson, "ally-sub"),
              "actType 4 moves from sub to normal, swaps position, and removes to from active lists but keeps dictionary");

        BattleRuntime replaceHeroState = initial;
        for (EntityRuntime& entity : replaceHeroState.entities)
        {
            if (entity.entityId == "ally-1")
            {
                entity.position = 2;
            }
            if (entity.entityId == "enemy-1")
            {
                entity.position = 3;
            }
        }
        EntityRuntime replaceSub;
        replaceSub.entityId = "ally-sub-r";
        replaceSub.characterId = "3066";
        replaceSub.team = "ally";
        replaceSub.maxHp = 300;
        replaceSub.currentHp = 260;
        replaceSub.position = 6;
        replaceSub.isSub = true;
        replaceHeroState.entities.push_back(replaceSub);
        const ReplayResult replaceHero = ApplyRoundPacket(
            replaceHeroState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 4},
                                    {"fromId", "ally-sub-r"},
                                    {"toId", "enemy-1"},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 107},
                                                       {"targetId", "enemy-1"},
                                                       {"entity",
                                                        Json{{"uid", "ally-sub-r"},
                                                             {"modelId", 3066},
                                                             {"teamType", 1},
                                                             {"attr", {{"hp", 2000}}},
                                                             {"currentHp", 1800},
                                                             {"position", 4},
                                                             {"shieldValue", 50}}}},
                                                  Json{{"effectType", 9999}}})}}})}},
            rules);
        const Json replaceHeroJson = BattleStateToJson(replaceHeroState);
        Check(replaceHero.ok && replaceHero.events.size() == 1 &&
                  replaceHero.events[0].value("kind", std::string()) == "hero-change" &&
                  replaceHero.events[0].value("replacements", -1) == 1 &&
                  replaceHero.events[0].at("replacedIds").at(0).get<std::string>() == "ally-sub-r" &&
                  replaceHero.events[0].value("targetWasInList", false) &&
                  replaceHero.events[0].value("positionMoved", false) &&
                  replaceHero.events[0].value("activeEntityCount", 0) == 4 &&
                  findEntity(replaceHeroState, "ally-sub-r")->maxHp == 2000 &&
                  findEntity(replaceHeroState, "ally-sub-r")->currentHp == 1800 &&
                  findEntity(replaceHeroState, "ally-sub-r")->shieldValue == 50 &&
                  findEntity(replaceHeroState, "ally-sub-r")->position == 4 &&
                  findEntity(replaceHeroState, "ally-sub-r")->inList &&
                  !findEntity(replaceHeroState, "ally-sub-r")->isSub &&
                  !findEntity(replaceHeroState, "enemy-1")->inList &&
                  findEntity(replaceHeroState, "enemy-1")->position == -1 && replaceHeroState.round == 2 &&
                  replaceHeroJson.at("entities").size() == 4 &&
                  !stateHasEntity(replaceHeroJson, "enemy-1") &&
                  stateHasEntity(replaceHeroJson, "ally-sub-r"),
              "actType 4 replaces an entity by uid, ignores other effect types, and finalizes list membership");

        BattleRuntime ghostHeroState = initial;
        EntityRuntime ghostSub;
        ghostSub.entityId = "ally-sub-created";
        ghostSub.characterId = "3066";
        ghostSub.team = "ally";
        ghostSub.maxHp = 500;
        ghostSub.currentHp = 450;
        ghostSub.position = 7;
        ghostSub.isSub = true;
        ghostHeroState.entities.push_back(ghostSub);
        const ReplayResult ghostHero = ApplyRoundPacket(
            ghostHeroState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 4},
                                    {"fromId", "ally-sub-created"},
                                    {"toId", "enemy-2"},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 107},
                                                       {"entity",
                                                        Json{{"uid", "ally-ghost"},
                                                             {"modelId", 3066},
                                                             {"teamType", 1},
                                                             {"attr", {{"hp", 600}}},
                                                             {"currentHp", 500}}}}})}}})}},
            rules);
        const Json ghostHeroJson = BattleStateToJson(ghostHeroState);
        Check(ghostHero.ok && ghostHero.events.size() == 1 &&
                  ghostHero.events[0].value("replacements", -1) == 1 &&
                  findEntity(ghostHeroState, "ally-ghost") != nullptr &&
                  !findEntity(ghostHeroState, "ally-ghost")->inList &&
                  findEntity(ghostHeroState, "ally-sub-created")->inList &&
                  !findEntity(ghostHeroState, "ally-sub-created")->isSub &&
                  !findEntity(ghostHeroState, "enemy-2")->inList &&
                  !stateHasEntity(ghostHeroJson, "ally-ghost") &&
                  !stateHasEntity(ghostHeroJson, "enemy-2") &&
                  stateHasEntity(ghostHeroJson, "ally-sub-created"),
              "actType 4 entity replacement with a new uid creates a dictionary-only entity");

        BattleRuntime missingHeroState = initial;
        const ReplayResult missingHero = ApplyRoundPacket(
            missingHeroState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 4},
                                    {"fromId", "missing-hero"},
                                    {"toId", "enemy-1"},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 107},
                                                       {"entity",
                                                        Json{{"uid", "still-ghost"},
                                                             {"modelId", 3066},
                                                             {"teamType", 1},
                                                             {"attr", {{"hp", 600}}},
                                                             {"currentHp", 500}}}}})}}})}},
            rules);
        Check(missingHero.ok && missingHero.events.size() == 1 &&
                  !missingHero.events[0].value("changed", true) &&
                  missingHero.events[0].value("reason", std::string()) == "from-missing" &&
                  missingHeroState.entities.size() == 4 && findEntity(missingHeroState, "still-ghost") == nullptr &&
                  findEntity(missingHeroState, "enemy-1")->inList && missingHeroState.round == 2,
              "actType 4 missing fromId returns without applying actEffect or list changes");

        BattleRuntime nestedHeroState = initial;
        for (EntityRuntime& entity : nestedHeroState.entities)
        {
            if (entity.entityId == "enemy-1")
            {
                entity.position = 3;
            }
        }
        const ReplayResult nestedHero = ApplyRoundPacket(
            nestedHeroState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep",
                  Json::array({Json{{"actType", 1},
                                    {"fromId", "ally-1"},
                                    {"actEffect",
                                     Json::array({Json{{"effectType", 162},
                                                       {"fightStep",
                                                        Json{{"actType", 4},
                                                             {"fromId", "ally-1"},
                                                             {"toId", "enemy-1"}}}}})}}})}},
            rules);
        Check(nestedHero.ok && nestedHero.events.size() == 2 &&
                  nestedHero.events[0].value("kind", std::string()) == "hero-change" &&
                  nestedHero.events[0].value("phase", std::string()) == "nestedFightStep" &&
                  nestedHero.events[1].value("kind", std::string()) == "nested-step" &&
                  nestedHero.events[1].value("actType", 0) == 4 &&
                  nestedHero.events[1].value("effectCount", -1) == 0 &&
                  findEntity(nestedHeroState, "ally-1")->inList &&
                  !findEntity(nestedHeroState, "enemy-1")->inList && nestedHeroState.round == 2,
              "effect 162 can execute a nested actType 4 CHANGEHERO without actEffect");
    }

    // ---- Round 54: optional normalized EndDungeonPush settlement ----
    {
        using Json = re1999::Json;
        const Json endDungeon = {
            {"chapterId", 108},
            {"episodeId", 10805},
            {"playerExp", 320},
            {"star", 3},
            {"firstPass", true},
            {"firstBonus", Json::array({Json{{"materilType", 2}, {"materilId", 101}, {"quantity", 2}}})},
            {"normalBonus", Json::array({Json{{"materilType", 1}, {"materilId", 10001}, {"quantity", 1}}})},
            {"dropBonus",
             Json::array({Json{{"type", 3},
                               {"bonus",
                                Json::array({Json{{"materilType", 2},
                                                  {"materilId", 202},
                                                  {"quantity", 3}}})}}})},
            {"updateDungeonRecord", true},
            {"canUpdateDungeonRecord", false},
            {"oldRecordRound", 5},
            {"newRecordRound", 2},
            {"assistUserId", "friend-1"},
            {"assistNickname", "测试协助"},
            {"totalRound", 2},
            {"extraStr", "synthetic"},
        };
        BattleRuntime settlementState = initial;
        const ReplayResult settlement = ApplyRoundPacket(
            settlementState,
            Json{{"curRound", 1},
                 {"isFinish", true},
                 {"fightResult", 1},
                 {"fightStep", Json::array()},
                 {"endDungeon", endDungeon}},
            rules);
        const Json settlementJson = BattleStateToJson(settlementState);
        Check(settlement.ok && settlementState.isFinish && settlementState.endDungeon.has_value() &&
                  settlementState.round == 1 &&
                  settlementState.endDungeon->value("chapterId", 0) == 108 &&
                  settlementState.endDungeon->value("episodeId", 0) == 10805 &&
                  settlementState.endDungeon->value("playerExp", 0) == 320 &&
                  settlementState.endDungeon->value("star", 0) == 3 &&
                  settlementState.endDungeon->value("firstPass", false) &&
                  settlementState.endDungeon->at("firstBonus").size() == 1 &&
                  settlementState.endDungeon->at("firstBonus").at(0).value("quantity", 0) == 2 &&
                  settlementState.endDungeon->at("normalBonus").size() == 1 &&
                  settlementState.endDungeon->at("advencedBonus").empty() &&
                  settlementState.endDungeon->at("additionBonus").empty() &&
                  settlementState.endDungeon->at("timeFirstBonus").empty() &&
                  settlementState.endDungeon->at("dropBonus").size() == 1 &&
                  settlementState.endDungeon->at("dropBonus").at(0).value("type", 0) == 3 &&
                  settlementState.endDungeon->at("dropBonus").at(0).at("bonus").at(0).value("quantity", 0) == 3 &&
                  settlementState.endDungeon->value("updateDungeonRecord", false) &&
                  !settlementState.endDungeon->value("canUpdateDungeonRecord", true) &&
                  settlementState.endDungeon->value("oldRecordRound", 0) == 5 &&
                  settlementState.endDungeon->value("newRecordRound", 0) == 2 &&
                  settlementState.endDungeon->value("assistUserId", std::string()) == "friend-1" &&
                  settlementState.endDungeon->value("totalRound", 0) == 2 &&
                  settlementJson.at("endDungeon").value("star", 0) == 3 &&
                  settlementJson.at("endDungeon").at("episodeId").get<int>() == 10805,
              "finishing packet normalizes EndDungeonPush settlement and exposes it in BattleState");

        BattleRuntime prematureState = initial;
        const ReplayResult premature = ApplyRoundPacket(
            prematureState,
            Json{{"curRound", 1},
                 {"isFinish", false},
                 {"fightStep", Json::array()},
                 {"endDungeon", endDungeon}},
            rules);
        Check(!premature.ok && hasCode(premature.errors, "SETTLEMENT_WITHOUT_FINISH") &&
                  !prematureState.isFinish && !prematureState.endDungeon.has_value() &&
                  prematureState.round == 1 && prematureState.entities.size() == 4,
              "endDungeon on a non-finishing packet is rejected atomically");

        Json malformedEndDungeon = endDungeon;
        malformedEndDungeon["normalBonus"] =
            Json::array({Json{{"materilType", 1}, {"materilId", 10001}, {"quantity", "one"}}});
        BattleRuntime malformedState = initial;
        const ReplayResult malformed = ApplyRoundPacket(
            malformedState,
            Json{{"curRound", 1},
                 {"isFinish", true},
                 {"fightResult", 1},
                 {"fightStep", Json::array()},
                 {"endDungeon", malformedEndDungeon}},
            rules);
        Check(!malformed.ok && hasCode(malformed.errors, "INVALID_FIELD") && !malformedState.isFinish &&
                  !malformedState.endDungeon.has_value() && malformedState.entities.size() == 4,
              "malformed EndDungeonPush bonus item is rejected atomically");

        BattleRuntime noSettlementState = initial;
        const ReplayResult noSettlement = ApplyRoundPacket(
            noSettlementState,
            Json{{"curRound", 1},
                 {"isFinish", true},
                 {"fightResult", 0},
                 {"fightStep", Json::array()}},
            rules);
        const Json noSettlementJson = BattleStateToJson(noSettlementState);
        Check(noSettlement.ok && !noSettlementState.endDungeon.has_value() &&
                  noSettlementJson.at("endDungeon").is_null(),
              "finishing packet without endDungeon keeps settlement null");
    }

    // ---- hand effects Round 15: 85 CARDEFFECTCHANGE / 154 CARDSPUSH -----------------
    {
        BattleRuntime s = initial;
        const auto seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111}]})json"),
            rules);
        Check(seed.ok && s.hand.size() == 3, "hand effects: 85/154 seed A,B,A");
        const auto many = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":85,"teamType":1,"reserveStr":"1#3","cardInfoList":[{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        Check(many.ok && s.hand.size() == 3 && s.hand[0].skillId == 30660121 &&
                  s.hand[1].skillId == 30660121 && s.hand[2].skillId == 30660121,
              "hand effects: 85 replaces hand[1]/hand[3] with B from cardInfoList");
        const auto all = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]}]}]})json"),
            rules);
        Check(all.ok && s.hand.size() == 3 && s.hand[0].skillId == 30660111 &&
                  s.hand[1].skillId == 30660111 && s.hand[2].skillId == 30660121,
              "hand effects: 154 replaces whole hand without combining A,A");
        const auto empty = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":154,"cardInfoList":[]}]}]})json"),
            rules);
        Check(empty.ok && s.hand.empty(), "hand effects: 154 empty cardInfoList clears hand");
        const auto hasKind = [](const ReplayResult& result, const std::string& kind) {
            for (const auto& event : result.events)
            {
                if (event.value("kind", std::string()) == kind)
                {
                    return true;
                }
            }
            return false;
        };
        Check(hasKind(many, "hand-replace-many") && hasKind(all, "hand-replace-all"),
              "hand effects: 85/154 emit hand-replace-many / hand-replace-all events");
        BattleRuntime bad = initial;
        const auto invalid = ApplyRoundPacket(
            bad,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":85,"teamType":1,"reserveStr":"1#2","cardInfoList":[{"uid":"ally-1","skillId":30660111}]}]}]})json"),
            rules);
        Check(!invalid.ok && hasCode(invalid.errors, "INVALID_FIELD"),
              "hand effects: 85 cardInfoList shorter than reserveStr indexes rejected");
    }

    // ---- hand-card effects: 75 / 149 / 377 + teamType skip + version branch --------
    // ---- buff dictionary effects 5 / 6 / 7 (Round 13) --------------------------------
    {
        BattleRuntime s = initial;
        const auto r = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":5,"targetId":"enemy-1","buff":{"uid":"b1","buffId":1001,"duration":2,"count":1}},{"effectType":5,"targetId":"enemy-1","buff":{"uid":"b1","buffId":1001,"duration":2,"count":9}},{"effectType":7,"targetId":"enemy-1","buff":{"uid":"b1","buffId":1001,"duration":3,"count":2}},{"effectType":5,"targetId":"enemy-1","buff":{"uid":"b2","buffId":1002,"duration":1,"count":1}},{"effectType":6,"targetId":"enemy-1","buff":{"uid":"b1"}},{"effectType":6,"targetId":"enemy-1","buff":{"uid":"b1"}},{"effectType":7,"targetId":"enemy-1","buff":{"uid":"b2","buffId":1002,"duration":4,"count":3}},{"effectType":7,"targetId":"enemy-1","buff":{"uid":"missing","buffId":9999,"duration":1,"count":1}}]}]})json"),
            rules);
        Check(r.ok, "buff effects: 5/6/7 packet applies");
        if (r.ok)
        {
            const EntityRuntime* e1 = findEntity(s, "enemy-1");
            Check(e1 != nullptr && e1->buffs.size() == 1,
                  "buff effects: final dictionary contains only b2");
            if (e1 != nullptr)
            {
                const auto found = e1->buffs.find("s:b2");
                Check(found != e1->buffs.end() && found->second.value("count", 0) == 3 &&
                          found->second.value("duration", 0) == 4,
                      "buff effects: update b2 replaces count=3 duration=4");
            }
            const re1999::Json stateJson = BattleStateToJson(s);
            bool exposed = false;
            for (const auto& entity : stateJson.at("entities"))
            {
                if (entity.value("entityId", std::string()) == "enemy-1")
                {
                    exposed = entity.contains("buffs") && entity.at("buffs").is_array() &&
                              entity.at("buffs").size() == 1 &&
                              entity.at("buffs").at(0).value("uid", std::string()) == "b2";
                }
            }
            Check(exposed, "buff effects: BattleStateToJson exposes enemy-1 buffs[]");
            int adds = 0;
            int dels = 0;
            int updates = 0;
            for (const auto& event : r.events)
            {
                const std::string kind = event.value("kind", std::string());
                if (kind == "buff-add")
                {
                    ++adds;
                }
                else if (kind == "buff-del")
                {
                    ++dels;
                }
                else if (kind == "buff-update")
                {
                    ++updates;
                }
            }
            Check(adds == 3 && dels == 2 && updates == 3, "buff effects: 3 add / 2 del / 3 update events");
            CheckEqual(r.events.size(), std::size_t{8}, "buff effects: one event per buff effect (8)");
        }
        BattleRuntime bad = initial;
        const auto invalid = ApplyRoundPacket(
            bad,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":5,"targetId":"enemy-1"}]}]})json"),
            rules);
        Check(!invalid.ok && hasCode(invalid.errors, "MISSING_FIELD"),
              "buff effects: missing buff payload rejected");
        if (const EntityRuntime* e1 = findEntity(bad, "enemy-1"))
        {
            Check(e1->buffs.empty(), "buff effects: rejected packet leaves buff dictionary empty");
        }
    }

    // ---- exPoint effect 111 + exPointInfo optional snapshot (Round 14) ---------------
    {
        BattleRuntime s = initial;
        const auto r = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"fightStep":[{"actType":1,"actEffect":[{"effectType":111,"targetId":"enemy-1","effectNum":2},{"effectType":111,"targetId":"enemy-1","effectNum":-1}]}],"exPointInfo":[{"uid":"ally-1","currentHp":4380,"exPoint":3}]})json"),
            rules);
        Check(r.ok, "exPoint: effect 111 + exPointInfo snapshot packet applies");
        if (r.ok)
        {
            const EntityRuntime* ally = findEntity(s, "ally-1");
            const EntityRuntime* e1 = findEntity(s, "enemy-1");
            Check(ally != nullptr && ally->exPoint == 3,
                  "exPoint: exPointInfo optional exPoint sets ally-1 to 3");
            Check(e1 != nullptr && e1->exPoint == 1,
                  "exPoint: effect 111 +2 then -1 leaves enemy-1 exPoint 1");
            const re1999::Json stateJson = BattleStateToJson(s);
            bool exposed = false;
            for (const auto& entity : stateJson.at("entities"))
            {
                if (entity.value("entityId", std::string()) == "ally-1")
                {
                    exposed = entity.value("exPoint", -1) == 3;
                }
            }
            Check(exposed, "exPoint: BattleStateToJson exposes entity exPoint");
            bool emitted = false;
            for (const auto& event : r.events)
            {
                if (event.value("kind", std::string()) == "ex-point" && event.value("exPointAfter", -1) == 2)
                {
                    emitted = true;
                }
            }
            Check(emitted, "exPoint: effect 111 emits ex-point event with exPointAfter");
        }
        const auto keep = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[],"exPointInfo":[{"uid":"ally-1","currentHp":4380}]})json"),
            rules);
        if (const EntityRuntime* ally = findEntity(s, "ally-1"))
        {
            Check(keep.ok && ally->exPoint == 3,
                  "exPoint: exPointInfo without exPoint keeps existing exPoint");
        }
    }

    // ---- hand effects Round 12: 133 / 152 / 153 / 155 / 156 --------------------------
    {
        BattleRuntime s = initial;
        const auto seed1 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121},{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(seed1.ok && s.round == 2 && s.hand.size() == 4,
              "hand effects: seed A,B,A,B via teamACards1");
        const auto remove = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"fightVersion":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":133,"teamType":1,"reserveStr":"2#4"}]}]})json"),
            rules);
        Check(remove.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660112,
              "hand effects: 133 removes 2#4 and fightVersion<4 combines remaining A,A to A2");
        const auto seed2 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"0","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(seed2.ok && s.round == 4 && s.hand.size() == 3,
              "hand effects: seed mixed owners ally-1 / special side 0");
        const auto mixed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":152,"teamType":1,"targetId":"ally-1"},{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660111}},{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660111}},{"effectType":153}]}]})json"),
            rules);
        Check(mixed.ok && s.hand.size() == 2 && s.hand[0].uid == "0" && s.hand[0].skillId == 30660111 &&
                  s.hand[1].uid == "ally-1" && s.hand[1].skillId == 30660112,
              "hand effects: 152 removes ally cards, 149 adds two A, 153 composes to A2");
        const auto replace = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":5,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":155,"teamType":1,"reserveStr":"2"},{"effectType":156,"teamType":1,"effectNum":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(replace.ok && s.hand.size() == 1 && s.hand[0].uid == "ally-1" && s.hand[0].skillId == 30660121,
              "hand effects: 155 removes index 2 without combine, 156 replaces hand[1]");
        const auto hasKind = [](const ReplayResult& result, const std::string& kind) {
            for (const auto& event : result.events)
            {
                if (event.value("kind", std::string()) == kind)
                {
                    return true;
                }
            }
            return false;
        };
        Check(hasKind(remove, "hand-remove") && hasKind(mixed, "hand-remove-owner") &&
                  hasKind(mixed, "hand-compose") && hasKind(replace, "hand-replace"),
              "hand effects: hand-remove/remove-owner/compose/replace events emitted");
        const auto skipped = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":6,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":133,"teamType":2,"reserveStr":"1"}]}]})json"),
            rules);
        Check(skipped.ok && s.hand.size() == 1 && s.hand[0].skillId == 30660121 &&
                  hasCode(skipped.skipped, "SKIPPED_OTHER_SIDE_HAND_EFFECT"),
              "hand effects: 133 teamType=2 skipped by cardChangeIsMySide");
    }

    // ---- hand-card effects: 75 / 149 / 377 + teamType skip + version branch --------
    {
        BattleRuntime s = initial;
        const ReplayResult seed = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"teamACards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(seed.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660111 && s.round == 2,
              "replay hand: teamACards1 seeds two cards");
        const ReplayResult lvl = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":75,"teamType":1,"entity":{"id":"ally-1"},"targetId":"1","effectNum":30660112}]}]})json"),
            rules);
        Check(lvl.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660112 && s.hand[0].uid == "ally-1",
              "replay hand: effect 75 changes hand[1] skill to 30660112");
        const ReplayResult enemySide = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":75,"teamType":2,"targetId":"1","effectNum":30660113}]}]})json"),
            rules);
        Check(enemySide.ok && s.hand[0].skillId == 30660112 && hasCode(enemySide.skipped, "SKIPPED_OTHER_SIDE_HAND_EFFECT"),
              "replay hand: teamType=2 effect 75 skipped per cardChangeIsMySide");
        const ReplayResult missingIndex = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":75,"teamType":1,"entity":{"id":"ally-1"},"targetId":"9","effectNum":30660113}]}]})json"),
            rules);
        Check(missingIndex.ok && s.hand[0].skillId == 30660112 && hasCode(missingIndex.skipped, "SKIPPED_HAND_INDEX_MISSING"),
              "replay hand: effect 75 missing hand card index is skipped");
        const ReplayResult add = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":5,"isFinish":false,"fightVersion":4,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(add.ok && s.hand.size() == 3 && s.hand[2].skillId == 30660121,
              "replay hand: effect 149 appends card (fightVersion 4, no auto combine)");
        const ReplayResult replace = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":6,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":377,"teamType":1,"effectNum":2,"effectNum1":0,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(replace.ok && s.hand.size() == 3 && s.hand[1].skillId == 30660111 && s.hand[1].uid == "ally-1",
              "replay hand: effect 377 replaces hand[2] with skill 30660111");
        // 377 out of range is an error; the preceding valid effect 25 in the same
        // packet must not be committed.
        const int roundBefore = s.round;
        const ReplayResult badReplace = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":7,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"targetId":"ally-1","effectType":25,"effectNum":7},{"effectType":377,"teamType":1,"effectNum":99,"effectNum1":0,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(!badReplace.ok && hasCode(badReplace.errors, "HAND_INDEX_OUT_OF_RANGE"),
              "replay hand: effect 377 index 99 rejected");
        if (const EntityRuntime* ally = findEntity(s, "ally-1"))
        {
            CheckEqual(ally->shieldValue, std::int64_t{0}, "replay hand: earlier effect 25 rolled back on 377 error");
        }
        CheckEqual(s.round, roundBefore, "replay hand: round unchanged after 377 error");
        // 377 areaType != 0 -> unsupported payload
        const ReplayResult badArea = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":7,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":377,"teamType":1,"effectNum":1,"effectNum1":1,"cardInfo":{"uid":"ally-1","skillId":30660111}}]}]})json"),
            rules);
        Check(!badArea.ok && hasCode(badArea.errors, "UNSUPPORTED_EFFECT_PAYLOAD"),
              "replay hand: effect 377 areaType!=0 rejected");
    }
    // fightVersion < 4 auto-combines after ADDHANDCARD; version 4 does not.
    {
        BattleRuntime s = initial;
        const ReplayResult seed3 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":3,"isFinish":false,"fightStep":[],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        Check(seed3.ok && s.fightVersion == 3 && s.hand.size() == 2, "replay v3: seed hand, fightVersion 3");
        const ReplayResult add3 = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(add3.ok && s.hand.size() == 2 && s.hand[0].skillId == 30660111 && s.hand[1].skillId == 30660122,
              "replay v3: fightVersion<4 auto-combines adjacent 30660121+30660121 -> 30660122");
        BattleRuntime s4 = initial;
        (void)ApplyRoundPacket(
            s4,
            re1999::Json::parse(R"json({"curRound":1,"fightVersion":4,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":59}]}],"beforeCards1":[{"uid":"ally-1","skillId":30660111},{"uid":"ally-1","skillId":30660121}]})json"),
            rules);
        const ReplayResult add4 = ApplyRoundPacket(
            s4,
            re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[{"actType":3,"actEffect":[{"effectType":149,"teamType":1,"cardInfo":{"uid":"ally-1","skillId":30660121}}]}]})json"),
            rules);
        Check(add4.ok && s4.hand.size() == 3 && s4.hand[2].skillId == 30660121,
              "replay v4: fightVersion 4 does not auto-combine after ADDHANDCARD");
    }

    // ---- extraMoveAct (packet + effect 77), actPoint retention, exPointInfo --------
    {
        BattleRuntime s = initial;
        const ReplayResult em = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"extraMoveAct":2,"actPoint":3,"fightStep":[{"actType":3,"actEffect":[{"effectType":77,"effectNum":-1}]}]})json"),
            rules);
        Check(em.ok && s.extraMoveAct == -1 && s.actPoint == 3, "replay: effect 77 overrides extraMoveAct with -1");
        const ReplayResult keep = ApplyRoundPacket(
            s, re1999::Json::parse(R"json({"curRound":2,"isFinish":false,"fightStep":[]})json"), rules);
        Check(keep.ok && s.extraMoveAct == 0 && s.actPoint == 3,
              "replay: omitted extraMoveAct resets to 0, omitted actPoint keeps previous value");
        const ReplayResult snap = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":3,"isFinish":false,"fightStep":[],"exPointInfo":[{"uid":"ally-1","currentHp":1234},{"uid":"enemy-2","currentHp":99999}]})json"),
            rules);
        Check(snap.ok, "replay: exPointInfo snapshot applies");
        if (const EntityRuntime* ally = findEntity(s, "ally-1"))
        {
            CheckEqual(ally->currentHp, std::int64_t{1234}, "replay: exPointInfo sets absolute HP 1234");
        }
        if (const EntityRuntime* e2 = findEntity(s, "enemy-2"))
        {
            CheckEqual(e2->currentHp, std::int64_t{11654}, "replay: exPointInfo HP clamped to maxHp");
        }
    }
    // BUFF steps (actType 2) are skipped; ignored fields are reported.
    {
        BattleRuntime s = initial;
        const ReplayResult r = ApplyRoundPacket(
            s,
            re1999::Json::parse(R"json({"curRound":1,"isFinish":false,"unknownTopLevel":123,"fightStep":[{"actType":2,"actEffect":[{"effectType":5,"targetId":"enemy-1"}]},{"actType":3,"unknownStepField":99,"actEffect":[{"effectType":77,"effectNum":2,"reserveStr":"abc"}]}]})json"),
            rules);
        Check(r.ok && hasCode(r.skipped, "SKIPPED_BUFF_STEP"), "replay: BUFF step skipped without validating its effects");
        Check(r.ok && s.extraMoveAct == 2, "replay: following step effect 77 still applied");
        Check(hasIgnored(r.ignoredFields, "$.unknownTopLevel"), "replay: unknown top-level field reported as ignored");
        Check(hasIgnored(r.ignoredFields, "$.fightStep[1].unknownStepField"), "replay: unknown step field reported as ignored");
        Check(hasIgnored(r.ignoredFields, "$.fightStep[1].actEffect[0].reserveStr"),
              "replay: unused effect field reported as ignored");
    }

    // ---- ReplayBattleFile: multi-round aggregation, endFight, error paths -----------
    {
        const re1999::Json replay = re1999::Json::parse(R"json({
          "format": "re1999-battle-replay", "schemaVersion": "1.0",
          "stageId": "stage.10805", "party": ["character.37"],
          "rounds": [
            { "curRound": 1, "fightVersion": 4, "actPoint": 3, "moveNum": 0, "extraMoveAct": 0, "isFinish": false,
              "fightStep": [ { "actType": 1, "fromId": "ally-1", "toId": "enemy-2", "actId": 30660111,
                "actEffect": [ { "targetId": "enemy-2", "effectType": 2, "hurtInfo": { "damage": 5000, "reduceHp": -5000 } } ] } ] },
            { "curRound": 2, "isFinish": true, "actPoint": 3,
              "fightStep": [
                { "actType": 3, "actEffect": [ { "targetId": "enemy-2", "effectType": 2, "hurtInfo": { "damage": 6654, "reduceHp": -6654 } } ] },
                { "actType": 3, "actEffect": [ { "targetId": "enemy-2", "effectType": 9 } ] }
              ],
              "exPointInfo": [ { "uid": "enemy-2", "currentHp": 0 } ] }
          ],
          "endFight": { "fightResult": 1 }
        })json");
        const ReplayResult rep = ReplayBattleFile(preview, replay, rules);
        Check(rep.ok, "replay file: two-round replay applies");
        if (rep.ok)
        {
            const re1999::Json& st = rep.state;
            CheckEqual(st.value("round", 0), 2, "replay file: finished state keeps curRound 2");
            CheckEqual(st.value("phase", std::string()), std::string("finished"), "replay file: phase finished");
            Check(st.value("isFinish", false), "replay file: isFinish true");
            CheckEqual(st.value("fightResult", 0), 1, "replay file: endFight.fightResult=1 applied");
            const auto& entities = st.at("entities");
            bool enemy2ZeroDead = false;
            for (const auto& entity : entities)
            {
                if (entity.value("entityId", std::string()) == "enemy-2")
                {
                    enemy2ZeroDead = entity.value("currentHp", -1) == 0 && entity.value("dead", false);
                }
            }
            Check(enemy2ZeroDead, "replay file: enemy-2 HP 0 and dead");
            Check(rep.events.size() >= 4, "replay file: events aggregated across rounds");
            bool sequential = true;
            for (std::size_t i = 0; i < rep.events.size(); ++i)
            {
                if (rep.events[i].value("seq", 0) != static_cast<std::int64_t>(i + 1))
                {
                    sequential = false;
                }
            }
            Check(sequential, "replay file: aggregated events renumbered sequentially");
        }
        const ReplayResult noFinish = ReplayBattleFile(
            preview,
            re1999::Json::parse(R"json({"format":"re1999-battle-replay","schemaVersion":"1.0","stageId":"stage.10805","party":["character.37"],"rounds":[{"curRound":1,"isFinish":false,"fightStep":[]}],"endFight":{"fightResult":1}})json"),
            rules);
        Check(!noFinish.ok && hasCode(noFinish.errors, "RESULT_WITHOUT_FINISH"),
              "replay file: endFight without any finished round rejected");
        const ReplayResult outOfOrder = ReplayBattleFile(
            preview,
            re1999::Json::parse(R"json({"format":"re1999-battle-replay","schemaVersion":"1.0","stageId":"stage.10805","party":["character.37"],"rounds":[{"curRound":1,"isFinish":false,"fightStep":[]},{"curRound":3,"isFinish":false,"fightStep":[]}]})json"),
            rules);
        Check(!outOfOrder.ok && hasCode(outOfOrder.errors, "ROUND_OUT_OF_ORDER"),
              "replay file: skipped curRound rejected");
        bool prefixed = false;
        for (const auto& issue : outOfOrder.errors)
        {
            if (issue.path.rfind("rounds[1]", 0) == 0)
            {
                prefixed = true;
            }
        }
        Check(prefixed, "replay file: error path prefixed with rounds[index]");
        const ReplayResult badFormat = ReplayBattleFile(
            preview, re1999::Json::parse(R"json({"format":"nope","schemaVersion":"1.0"})json"), rules);
        Check(!badFormat.ok && hasCode(badFormat.errors, "INVALID_FORMAT"), "replay file: wrong format rejected");
        const ReplayResult mismatch = ReplayBattleFile(
            preview,
            re1999::Json::parse(R"json({"format":"re1999-battle-replay","schemaVersion":"1.0","stageId":"stage.99999","party":["character.37"],"rounds":[]})json"),
            rules);
        Check(!mismatch.ok && hasCode(mismatch.errors, "INVALID_FIELD"),
              "replay file: stageId not matching the preview rejected");
    }

    // ---- supported effect whitelist API ------------------------------------------
    {
        const auto supported = ListSupportedEffects();
        int handlerCount = 0;
        int noopCount = 0;
        int playEffectKindCount = 0;
        int workStateKindCount = 0;
        int workPresentationKindCount = 0;
        int noopKindCount = 0;
        int previous = -1;
        bool sortedUnique = true;
        bool has107 = false;
        bool has162 = false;
        bool has212 = false;
        bool has244 = false;
        bool has337 = false;
        bool has333 = false;
        bool has334 = false;
        bool has335 = false;
        bool hasMagicCircleWork = false;
        bool hasCrystalAndQte = false;
        bool hasBfsgState = false;
        bool hasRoundOffset = false;
        bool hasNotifyContract = false;
        int presentationHandlerCount = 0;
        const auto isPresentationOnly = [](int effectType) {
            return effectType == 198 || effectType == 222 || effectType == 246 || effectType == 249 ||
                   effectType == 279 || effectType == 339 || effectType == 341 || effectType == 342 ||
                   effectType == 344 || effectType == 351 || effectType == 352 || effectType == 353 ||
                   effectType == 367 || effectType == 1000 || effectType == 1001;
        };
        for (const auto& info : supported)
        {
            if (info.effectType <= previous)
            {
                sortedUnique = false;
            }
            previous = info.effectType;
            if (info.kind == "playEffect")
            {
                ++playEffectKindCount;
            }
            else if (info.kind == "workState")
            {
                ++workStateKindCount;
            }
            else if (info.kind == "workPresentation")
            {
                ++workPresentationKindCount;
            }
            else if (info.kind == "noop")
            {
                ++noopKindCount;
            }
            if (info.emptyHandler)
            {
                ++noopCount;
            }
            else
            {
                ++handlerCount;
                hasMagicCircleWork = hasMagicCircleWork || info.effectType == 138 || info.effectType == 139 ||
                                     info.effectType == 140 || info.effectType == 340;
                hasCrystalAndQte =
                    hasCrystalAndQte || info.effectType == 358 || info.effectType == 388;
                hasBfsgState = hasBfsgState || info.effectType == 158 || info.effectType == 161;
                hasRoundOffset = hasRoundOffset || info.effectType == 318;
                hasNotifyContract = hasNotifyContract || info.effectType == 241;
                if (isPresentationOnly(info.effectType))
                {
                    ++presentationHandlerCount;
                }
            }
            has107 = has107 || info.effectType == 107;
            has162 = has162 || info.effectType == 162;
            has212 = has212 || info.effectType == 212;
            has244 = has244 || info.effectType == 244;
            has337 = has337 || info.effectType == 337;
            has333 = has333 || info.effectType == 333;
            has334 = has334 || info.effectType == 334;
            has335 = has335 || info.effectType == 335;
        }
        Check(supported.size() == 298, "effect whitelist API exposes 298 supported effect types");
        Check(handlerCount == 181 && noopCount == 117,
              "effect whitelist API splits 181 handlers and 117 currently unmodeled empty-handler no-ops");
        Check(playEffectKindCount == 153 && workStateKindCount == 13 && workPresentationKindCount == 15 &&
                  noopKindCount == 117,
              "effect whitelist API kind counts split 153 playEffect, 13 workState, 15 workPresentation, 117 noop");
        Check(presentationHandlerCount == 15,
              "effect whitelist API includes all 15 presentation-only work handlers as non-empty handlers");
        Check(sortedUnique, "effect whitelist API is strictly sorted and unique");
        Check(has107 && has162 && has212 && has244 && has333 && has334 && has335 && has337 && hasMagicCircleWork &&
                  hasCrystalAndQte && hasBfsgState && hasRoundOffset && hasNotifyContract,
              "effect whitelist API includes 277 playEffectN plus magic-circle/heatScale/QTE/BFSG/round-offset/notify-contract and presentation work handlers");
    }
}

void TestBattleCardOperValidation(const std::filesystem::path& appRoot)
{
    using namespace re1999::battle;
    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        ++failures;
        return;
    }
    const auto& allyDef = engine.Content().characters.at("character.37").definition;
    const CardRuleTable rules = CardRuleTableFromCharacterJson(allyDef);
    const auto makeCard = [](int skillId) {
        CardState card;
        card.uid = "ally-1";
        card.skillId = skillId;
        return card;
    };
    const auto hasCode = [](const CardOperValidation& validation, const std::string& code) {
        for (const auto& issue : validation.errors)
        {
            if (issue.code == code)
            {
                return true;
            }
        }
        return false;
    };
    const auto parseOpers = [](const char* text) { return re1999::Json::parse(text); };

    BattleRuntime state;
    state.stageId = "stage.10805";
    state.round = 2;
    state.actPoint = 3;
    state.extraMoveAct = 0;
    EntityRuntime operandAlly;
    operandAlly.entityId = "ally-1";
    operandAlly.characterId = "3066";
    operandAlly.team = "ally";
    operandAlly.inList = true;
    operandAlly.listType = "normal";
    operandAlly.maxHp = 4380;
    operandAlly.currentHp = 4380;
    EntityRuntime operandEnemy;
    operandEnemy.entityId = "enemy-2";
    operandEnemy.characterId = "180201";
    operandEnemy.team = "enemy";
    operandEnemy.inList = true;
    operandEnemy.listType = "normal";
    operandEnemy.maxHp = 11654;
    operandEnemy.currentHp = 11654;
    state.entities = {operandAlly, operandEnemy};
    state.hand = {makeCard(30660112), makeCard(30660121)};

    BattleCardRules evaluated = EvaluateBattleCardRules(state, rules);
    CheckEqual(evaluated.hand.size(), std::size_t{2}, "evaluate rules: one entry per hand card");
    CheckEqual(evaluated.actPoint, std::int64_t{3}, "evaluate rules: actPoint copied from BattleState");
    CheckEqual(evaluated.hand.at(0).playCost, 1, "evaluate rules: normal card playCost=1");
    CheckEqual(evaluated.hand.at(0).moveCost, 1, "evaluate rules: normal card moveCost=1");
    Check(evaluated.hand.at(0).canPlay && evaluated.hand.at(1).canPlay,
          "evaluate rules: both normal hand cards are playable");
    Check(evaluated.hand.at(0).canMove && evaluated.hand.at(1).canMove,
          "evaluate rules: both normal hand cards are movable");
    Check(!evaluated.hand.at(0).canCombineWithNext, "evaluate rules: different skills do not combine");
    Check(!evaluated.allPlayCardsCantUse, "evaluate rules: playable hand is not all-unusable");
    Check(!evaluated.isCardOpEnd, "evaluate rules: AP 3 with playable hand and no ops -> not ended");
    const re1999::Json report = BattleCardRulesToJson(evaluated);
    CheckEqual(report.at("hand").size(), std::size_t{2}, "rules JSON: hand entry count");
    CheckEqual(report.at("hand").at(0).value("index", 0), 1, "rules JSON: hand index is 1-based");
    CheckEqual(report.value("actPoint", 0), 3, "rules JSON: actPoint");
    Check(report.at("isCardOpEnd") == false, "rules JSON: isCardOpEnd false");

    state.hand = {makeCard(30660111), makeCard(30660111)};
    evaluated = EvaluateBattleCardRules(state, rules);
    Check(evaluated.hand.at(0).canCombineWithNext,
          "evaluate rules: two adjacent rank-I cards expose canCombineWithNext=true");

    CardState blockade = makeCard(30660111);
    blockade.enchants = {enum_value::kEnchantBlockade};
    state.actPoint = 3;
    state.hand = {makeCard(30660121), blockade, makeCard(30660112)};
    evaluated = EvaluateBattleCardRules(state, rules);
    Check(evaluated.hand.at(1).requiresEdge && evaluated.hand.at(1).canPlayAtEdge &&
              !evaluated.hand.at(1).canPlay,
          "evaluate rules: middle Blockade card exposes requiresEdge/canPlayAtEdge and initial canPlay=false");
    CardOperValidation blockadeValidation =
        ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":2,"param1":2}])json"));
    Check(!blockadeValidation.ok && hasCode(blockadeValidation, "CARD_NOT_PLAYABLE"),
          "validate opers: middle Blockade card cannot be played");
    blockadeValidation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":1,"param1":2,"param2":1},{"operType":2,"param1":1}])json"));
    Check(blockadeValidation.ok, "validate opers: moving Blockade card to edge makes it playable");

    CardState frozen = makeCard(30660111);
    frozen.enchants = {enum_value::kEnchantFrozen};
    state.hand = {frozen};
    evaluated = EvaluateBattleCardRules(state, rules);
    Check(!evaluated.hand.at(0).canPlay && !evaluated.hand.at(0).canMove,
          "evaluate rules: Frozen card is not playable or movable");
    Check(evaluated.allPlayCardsCantUse && evaluated.isCardOpEnd,
          "evaluate rules: all-unplayable hand ends card operations");
    state.actPoint = 0;
    state.hand = {makeCard(30660111)};
    evaluated = EvaluateBattleCardRules(state, rules);
    Check(evaluated.isCardOpEnd, "evaluate rules: AP 0 ends card operations");

    // PlayCard.param1 addresses the *current* local hand. Each PlayCard removes
    // the card (FightCardModel:tryGettingHandCardsByOps L339-370), so two cards
    // sent in one round are (1,1), not (1,2).
    state.actPoint = 3;
    state.extraMoveAct = 0;
    state.hand = {makeCard(30660112), makeCard(30660121)};
    {
        auto sample = state;
        sample.entities.at(1).entityId = "42";
        PendingRound pending;
        auto request = re1999::Json::parse(R"({"stageId":"stage.10805","round":2,"opers":[{"operType":2,"param1":1,"toId":42}]})");
        const auto submit = [&](const re1999::Json& message) {
            return pending.Submit(message, re1999::Json::object(), sample, rules);
        };
        for (const auto& field : {"stageId", "round"})
        {
            auto invalid = request;
            invalid.erase(field);
            Check(submit(invalid).has_value(), "pending: missing identity");
            invalid[field] = 99;
            Check(submit(invalid).has_value(), "pending: mismatched identity");
        }
        for (const auto& invalid : parseOpers(R"([0,43,"43","",null,false,1.5,{},[]])"))
        {
            auto bad = request;
            bad["opers"][0]["toId"] = invalid;
            Check(submit(bad).has_value() && !pending.HasRequest(), "pending: reject invalid target");
        }
        for (const auto& field : {"param2", "param3", "cardParam1"})
        {
            auto bad = request;
            bad["opers"][0][field] = false;
            Check(submit(bad).has_value() && !pending.HasRequest(), "pending: invalid optional payload");
        }
        Check(!submit(request) && pending.HasRequest(), "pending: valid integer target");
        local::World world;
        world.battle = sample;
        const auto draft = local::PlanCards(world, request.at("opers"), rules);
        Check(draft.actions.size() == 1 && draft.actions.front().target == "42" &&
              draft.actions.front().skill == 30660112 && draft.remaining == 2 &&
              world.battle.hand.size() == 1, "local planner: real card rules to locked actions");
        {
            local::World ultimateWorld;
            ultimateWorld.battle = sample;
            ultimateWorld.battle.hand = {makeCard(30660131)};
            const re1999::Json ultimateOpers =
                re1999::Json::array({re1999::Json{{"operType", 2}, {"param1", 1}}});
            const auto ultimateDraft = local::PlanCards(ultimateWorld, ultimateOpers, rules);
            Check(ultimateDraft.actions.size() == 1 &&
                      ultimateDraft.actions.front().skill == 30660131 &&
                      ultimateDraft.actions.front().ultimate,
                  "local planner: isBigSkill marks action ultimate");
        }
        auto overflow = request.at("opers");
        overflow[0]["param3"] = 4294967296LL + 30660112;
        Check(!ValidateCardOpers(sample, rules, overflow).ok, "reject narrowing skill override");
        const auto stored = pending.Request();
        request["opers"][0]["toId"] = "42";
        Check(submit(request).has_value() && pending.Request() == stored, "pending: reject overwrite");
        pending.Reset();
        Check(!submit(request), "pending: valid string target");
        pending.Reset();
        sample.isFinish = true;
        Check(submit(request).has_value() && !pending.HasRequest(), "pending: reject after finish");
    }
    CardOperValidation validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":2,"param1":1,"toId":"enemy-2"},{"operType":2,"param1":1,"toId":"enemy-2"}])json"));
    Check(validation.ok, "validate opers: two PlayCard(1,1) are legal (hand shrinks after first)");
    CheckEqual(validation.playCost, std::int64_t{2}, "validate opers: two normal plays cost 2");
    CheckEqual(validation.effectiveCost, std::int64_t{2}, "validate opers: effective cost 2");
    CheckEqual(validation.moveCount, std::int64_t{0}, "validate opers: no moves counted");

    validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":2,"param1":1},{"operType":2,"param1":2}])json"));
    Check(!validation.ok && hasCode(validation, "HAND_INDEX_OUT_OF_RANGE"),
          "validate opers: stale second index (1 then 2) is rejected after first removal");

    state.actPoint = 1;
    validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":2,"param1":1},{"operType":2,"param1":1}])json"));
    Check(!validation.ok &&
              (hasCode(validation, "ROUND_ALREADY_ENDED") || hasCode(validation, "ACT_POINT_EXHAUSTED")),
          "validate opers: AP 1 rejects a second PlayCard beyond the budget");

    state.actPoint = 1;
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":2,"param1":1}])json"));
    Check(validation.ok && validation.playCost == 1, "validate opers: one PlayCard with AP 1 is legal");
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":2,"param1":3}])json"));
    Check(!validation.ok && hasCode(validation, "HAND_INDEX_OUT_OF_RANGE"),
          "validate opers: out-of-range PlayCard index rejected");

    state.actPoint = 3;
    state.hand = {frozen, makeCard(30660111)};
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":2,"param1":1}])json"));
    Check(!validation.ok && hasCode(validation, "CARD_NOT_PLAYABLE"),
          "validate opers: Frozen card rejected by canPlayCard while another playable card keeps ops open");

    CardState notUse = makeCard(30660111);
    notUse.extraInfos = {enum_value::kExtraNotUse};
    state.actPoint = 3;
    state.extraMoveAct = 1;
    state.hand = {notUse, notUse};
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":1,"param1":1,"param2":2}])json"));
    Check(!validation.ok && hasCode(validation, "ROUND_ALREADY_ENDED"),
          "validate opers: a hand with all cards NotUse ends card operations before any MoveCard");

    // MoveCard reorders the current hand; subsequent PlayCard indexes refer to
    // the reordered hand. First extraMoveAct moves are free.
    state.actPoint = 2;
    state.extraMoveAct = 1;
    state.hand = {makeCard(30660111), makeCard(30660121), makeCard(30660111)};
    validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":1,"param1":3,"param2":1},{"operType":2,"param1":1},{"operType":2,"param1":1}])json"));
    Check(validation.ok, "validate opers: MoveCard then two PlayCard(1,1) is legal with reordered hand");
    CheckEqual(validation.moveCount, std::int64_t{1}, "validate opers: one MoveCard counted");
    CheckEqual(validation.playCost, std::int64_t{2}, "validate opers: playCost excludes free move");
    CheckEqual(validation.effectiveCost, std::int64_t{2}, "validate opers: free move adds no effective cost");

    state.extraMoveAct = 0;
    state.actPoint = 2;
    state.hand = {makeCard(30660111), makeCard(30660121), makeCard(30660111)};
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":1,"param1":3,"param2":1}])json"));
    Check(validation.ok && validation.effectiveCost == 1,
          "validate opers: a move beyond extraMoveAct consumes 1 act point");
    state.actPoint = 1;
    validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":1,"param1":3,"param2":1},{"operType":2,"param1":1}])json"));
    Check(!validation.ok, "validate opers: paid move exhausting AP blocks following PlayCard");

    CardState unique = makeCard(30660131);
    unique.cardType = enum_value::kCardTypeSkill3;
    state.actPoint = 3;
    state.extraMoveAct = 0;
    state.hand = {unique, makeCard(30660111)};
    validation = ValidateCardOpers(state, rules, parseOpers(R"json([{"operType":1,"param1":1,"param2":2}])json"));
    Check(!validation.ok && hasCode(validation, "CARD_NOT_MOVABLE"),
          "validate opers: SKILL3/unique card cannot be moved");

    // ---- Round 19: MoveUniversal(3) + universal card combine ---------------------
    {
        CardState universal1 = makeCard(enum_value::kUniversalCard1);
        universal1.uid = "0";
        CardState universal2 = makeCard(enum_value::kUniversalCard2);
        universal2.uid = "0";
        Check(rules.Find(30660111) != nullptr && rules.Find(30660111)->skillLevel == 1 &&
                  rules.Find(30660112) != nullptr && rules.Find(30660112)->skillLevel == 2 &&
                  rules.Find(30660113) != nullptr && rules.Find(30660113)->skillLevel == 3,
              "universal rules: skillLevel comes from skills[].rank");
        Check(CanCombineWithUniversalCard(universal1, makeCard(30660111), rules),
              "universal rules: Universal1 can upgrade rank 1 target");
        Check(!CanCombineWithUniversalCard(universal1, makeCard(30660112), rules),
              "universal rules: Universal1 cannot upgrade rank 2 target");
        Check(CanCombineWithUniversalCard(universal2, makeCard(30660112), rules),
              "universal rules: Universal2 can upgrade rank 2 target");
        Check(!CanCombineWithUniversalCard(universal2, makeCard(30660113), rules) &&
                  !CanCombineWithUniversalCard(universal2, makeCard(30660131), rules),
              "universal rules: Universal2 cannot upgrade rank 3, unique/big, or no-next targets");
        CardState specialTarget = makeCard(30660111);
        specialTarget.uid = enum_value::kMySideId;
        Check(!CanCombineWithUniversalCard(universal2, specialTarget, rules),
              "universal rules: special-side non-universal target rejected");
        CardState skill3Target = makeCard(30660111);
        skill3Target.cardType = enum_value::kCardTypeSkill3;
        Check(!CanCombineWithUniversalCard(universal2, skill3Target, rules),
              "universal rules: SKILL3 target rejected");
        CardState lorenzTarget = makeCard(30660111);
        lorenzTarget.enchants = {enum_value::kEnchantLorenz};
        Check(!CanCombineWithUniversalCard(universal2, lorenzTarget, rules),
              "universal rules: Lorenz/no-combine enchant target rejected");

        CardState combined = makeCard(30660111);
        combined.energy = 2;
        CardState consumed = universal1;
        consumed.energy = 3;
        CombineUniversalIntoCard(combined, consumed, rules);
        Check(combined.skillId == 30660112 && combined.energy == 5 && combined.uid == "ally-1",
              "universal combine: target survives, advances one skill, adds universal energy");

        state.actPoint = 3;
        state.extraMoveAct = 0;
        state.hand = {makeCard(30660111), universal1, universal2};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":2,"param2":1}])json"));
        Check(validation.ok && validation.playCost == 0 && validation.moveCount == 0 &&
                  validation.effectiveCost == 0,
              "validate opers: MoveUniversal(3) Universal1 -> rank1 accepted with zero cost");
        validation = ValidateCardOpers(
            state, rules,
            parseOpers(R"json([{"operType":3,"param1":2,"param2":1},{"operType":2,"param1":1}])json"));
        Check(validation.ok && validation.playCost == 1 && validation.effectiveCost == 1,
              "validate opers: PlayCard on upgraded target after MoveUniversal accepted");

        state.hand = {makeCard(30660111), universal1, universal1};
        validation = ValidateCardOpers(
            state, rules,
            parseOpers(R"json([{"operType":3,"param1":2,"param2":1},{"operType":3,"param1":2,"param2":1}])json"));
        Check(!validation.ok && hasCode(validation, "UNIVERSAL_COMBINE_NOT_ALLOWED"),
              "validate opers: second Universal1 cannot upgrade the now-rank2 target");
        state.hand = {makeCard(30660111), universal2, universal2};
        validation = ValidateCardOpers(
            state, rules,
            parseOpers(R"json([{"operType":3,"param1":2,"param2":1},{"operType":3,"param1":2,"param2":1}])json"));
        Check(validation.ok, "validate opers: two Universal2 cards can upgrade rank1 -> rank2 -> rank3");
        state.hand = {makeCard(30660112), universal2};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":2,"param2":1}])json"));
        Check(validation.ok, "validate opers: Universal2 can upgrade a pre-existing rank2 target");
        state.hand = {makeCard(30660113), universal2};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":2,"param2":1}])json"));
        Check(!validation.ok && hasCode(validation, "UNIVERSAL_COMBINE_NOT_ALLOWED"),
              "validate opers: Universal2 rejects rank3 target");

        state.hand = {makeCard(30660111), makeCard(30660121)};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":1,"param2":2}])json"));
        Check(!validation.ok && hasCode(validation, "CARD_NOT_UNIVERSAL"),
              "validate opers: MoveUniversal source must be a universal card");
        state.hand = {universal1, universal2};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":1,"param2":2}])json"));
        Check(!validation.ok && hasCode(validation, "UNIVERSAL_COMBINE_NOT_ALLOWED"),
              "validate opers: universal target rejected");
        state.hand = {universal1, universal2};
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":1,"param2":9}])json"));
        Check(!validation.ok && hasCode(validation, "HAND_INDEX_OUT_OF_RANGE"),
              "validate opers: MoveUniversal out-of-range target rejected");
        validation = ValidateCardOpers(
            state, rules, parseOpers(R"json([{"operType":3,"param1":1,"param2":1}])json"));
        Check(!validation.ok && hasCode(validation, "INVALID_FIELD"),
              "validate opers: MoveUniversal from == target rejected");
        validation = ValidateCardOpers(
            state, rules,
            parseOpers(R"json([{"operType":3,"param1":1,"param2":2,"toId":"enemy-1"}])json"));
        Check(!validation.ok && hasCode(validation, "UNSUPPORTED_OPER_PAYLOAD"),
              "validate opers: MoveUniversal with toId payload rejected");

        state.actPoint = 3;
        state.hand = {makeCard(30660111), universal1, makeCard(30660112), universal2,
                      makeCard(30660113), makeCard(30660131)};
        const BattleCardRules projectedRules = EvaluateBattleCardRules(state, rules);
        Check(projectedRules.hand.size() == 6 &&
                  projectedRules.hand[1].universalTargets == std::vector<int>{1} &&
                  projectedRules.hand[3].universalTargets == std::vector<int>{1, 3},
              "universal projection: U1 targets only rank1; U2 targets rank1/rank2 by original hand index");
        Check(projectedRules.hand[0].skillLevel == 1 && projectedRules.hand[0].nextSkillId == 30660112 &&
                  projectedRules.hand[0].universalEligible &&
                  projectedRules.hand[0].upgrades.size() == 2 &&
                  projectedRules.hand[0].upgrades[0].skillId == 30660112 &&
                  projectedRules.hand[0].upgrades[0].skillLevel == 2 &&
                  projectedRules.hand[0].upgrades[0].nextSkillId == 30660113 &&
                  projectedRules.hand[0].upgrades[0].playCost == 1 &&
                  projectedRules.hand[0].upgrades[0].universalEligible &&
                  projectedRules.hand[0].upgrades[1].skillId == 30660113 &&
                  projectedRules.hand[0].upgrades[1].skillLevel == 3 &&
                  !projectedRules.hand[0].upgrades[1].universalEligible &&
                  projectedRules.hand[4].upgrades.empty() && !projectedRules.hand[4].universalEligible,
              "universal projection: upgrade chain exposes rank/next/rule and eligibility per level");
        const re1999::Json projectedJson = BattleCardRulesToJson(projectedRules);
        Check(projectedJson.at("hand").at(1).at("universalTargets").size() == 1 &&
                  projectedJson.at("hand").at(3).at("universalTargets").size() == 2 &&
                  projectedJson.at("hand").at(0).at("upgrades").size() == 2 &&
                  projectedJson.at("hand").at(0).value("skillLevel", 0) == 1,
              "universal projection: cardRules JSON includes universalTargets and upgrade chain");
    }
    validation = ValidateCardOpers(
        state, rules,
        parseOpers(R"json([{"operType":2,"param1":1,"param2":"bad"}])json"));
    Check(!validation.ok && hasCode(validation, "INVALID_FIELD"),
          "validate opers: PlayCard malformed param2 type is rejected");
}
} // namespace

int main(int argc, char** argv) try
{
    const std::filesystem::path appRoot = re1999::Engine::FindAppRoot(argc > 0 ? argv[0] : "");
    if (appRoot.empty())
    {
        std::cerr << "[FAIL] cannot locate app root; set RE1999_APP_ROOT\n";
        return 1;
    }
    if (argc==2 && std::string(argv[1])=="--session-only")
    {
        TestBattleSession(Check,false);
        return failures==0?0:1;
    }
    TestEngineLoadAndCatalog(appRoot);
    TestInterfaceArtRequirements();
    TestReplaySetup(appRoot);
    TestLocalWorld(appRoot);
    TestClientCardRules(appRoot);
    TestBattleReplay(appRoot);
    TestBattleCardOperValidation(appRoot);
    TestBattleSession(Check, argc == 2 && std::string(argv[1]) == "--export-local-trace");
    TestBattleStatistics();
    if (failures == 0)
    {
        std::cout << "All engine/content tests passed.\n";
        return 0;
    }
    std::cerr << failures << " test(s) failed.\n";
    return 1;
}
catch (const std::exception& error)
{
    std::cerr<<"[FAIL] exception: "<<error.what()<<"\n";
    return 1;
}
