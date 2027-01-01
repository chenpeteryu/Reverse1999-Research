#include "re1999/battle_session.hpp"
#include "re1999/local_match.hpp"
#include "re1999/local_rules.hpp"
#include "re1999/extensions.hpp"
#include <fstream>
#include <stdexcept>

namespace
{
using namespace re1999;
using namespace re1999::battle;
using namespace re1999::battle::local;

World Fixture()
{
    World w;
    w.allyCapacity = 3;
    w.enemyCapacity = 3;
    w.limit = 20;
    w.battle.stageId = "synthetic";
    w.battle.round = 20;
    for (const std::string name : {"A", "E", "S"})
    {
        EntityRuntime unit;
        unit.entityId = name;
        unit.team = name == "A" ? "ally" : "enemy";
        unit.position = 1;
        unit.isSub = name == "S";
        unit.listType = unit.isSub ? "sub" : "normal";
        w.battle.entities.push_back(unit);
    }
    return w;
}

// Test commands are synthetic facts, never a production damage or AP implementation.
struct Script : Rules
{
    void Begin(World& w, Events&) const override { w.battle.actPoint = 2; }
    std::vector<Action> EnemyChoices(const World&, const std::vector<Action>& planned) const override
    {
        if (!planned.empty()) return {};
        return {{"E", 1, "A", false}, {"E", 2, "A", true}};
    }
    Draft Plan(World& w, const Json& ops) const override
    {
        Draft draft;
        for (const auto& op : ops)
        {
            draft.actions.push_back({"A", op.get<int>(), "E", false});
            if (op != 0) --w.battle.actPoint;
        }
        draft.remaining = w.battle.actPoint;
        return draft;
    }
    bool Controlled(const World& w, const Action& a) const override
    {
        return w.mechanics.value("stunned", "") == a.actor;
    }
    std::vector<std::string> Targets(const World&, const Action& a) const override
    {
        if (a.actor == "E") return {"A"};
        return {"E", "S"};
    }
    bool Resolve(World& w, const Action& a, std::size_t, Events& out) const override
    {
        out.push_back({{"actor", a.actor}, {"target", a.target}});
        w.battle.actPoint = 0;
        if (a.skill == 3)
        {
            w.mechanics["stunned"] = a.actor;
            return false;
        }
        if (a.skill == 4)
            for (auto& unit : w.battle.entities)
                if (unit.entityId == a.target) unit.dead = true;
        if (a.skill == 5)
        {
            (void)w.random();
            throw std::runtime_error("UNSUPPORTED_SKILL");
        }
        if (a.skill == 6)
            for (auto& unit : w.battle.entities) unit.dead = true;
        if (a.skill == 7) w.battle.entities.front().dead = true;
        return true;
    }
    void End(World&, Events&) const override {}
};

struct StatRules final : Rules
{
    bool malformed = false;
    void Begin(World& w, Events&) const override
    {
        w.battle.actPoint = 2;
        CardState card;
        card.uid = "A";
        card.skillId = 1;
        w.battle.hand = {card};
    }
    std::vector<Action> EnemyChoices(const World&, const std::vector<Action>& planned) const override
    {
        if (!planned.empty()) return {};
        return {{"E", 2, "A", false}};
    }
    Draft Plan(World& w, const Json& ops) const override
    {
        Draft draft;
        if (!ops.empty())
        {
            draft.actions.push_back({"A", 1, "E", false});
            --w.battle.actPoint;
            w.battle.hand.clear();
        }
        draft.remaining = w.battle.actPoint;
        return draft;
    }
    bool Controlled(const World&, const Action&) const override { return false; }
    std::vector<std::string> Targets(const World&, const Action& action) const override
    {
        return action.actor == "A" ? std::vector<std::string>{"E"} : std::vector<std::string>{"A"};
    }
    bool Resolve(World& w, const Action& action, std::size_t segment, Events& out) const override
    {
        if (action.actor == "A" && segment == 0)
        {
            Amount{Amount::Kind::Damage, "A", "E", "mental", 100, 30, 20}.Emit(out);
            Amount{Amount::Kind::Healing, "A", "A", "", 80, 0, 70}.Emit(out);
            w.battle.entities.at(0).currentHp = 100;
            w.battle.entities.at(1).currentHp = 0;
            w.battle.entities.at(1).shieldValue = 0;
            w.battle.entities.at(1).dead = true;
            if (malformed) out.push_back({{"type", "damage"}});
        }
        return true;
    }
    void End(World&, Events&) const override {}
};

struct BaseRules final : LocalRulesBase
{
    using LocalRulesBase::LocalRulesBase;
    void Begin(World&, Events&) const override {}
    std::vector<Action> EnemyChoices(const World&, const std::vector<Action>&) const override { return {}; }
    bool Resolve(World&, const Action&, std::size_t, Events&) const override { return true; }
    void End(World&, Events&) const override {}
};
}

void TestBattleSession(void (*check)(bool, const std::string&), bool exportTrace)
{
    Events amounts;
    Amount{Amount::Kind::Damage, "S", "A", "mental", 100, 30, 20}.Emit(amounts);
    Amount{Amount::Kind::Healing, "A", "A", "", 80, 0, 70}.Emit(amounts);
    check(amounts.at(0).at("gross") == 100 && amounts.at(1).at("gross") == 80, "gross event contract");
    struct Extra final : Script
    {
        std::vector<Action> FollowUps(const World&,const Action& a,bool ally) const override
        {
            if (ally && a.skill==1) return {{"A",8,"E",false}};
            return {};
        }
        bool Resolve(World& world,const Action& a,std::size_t part,Events& events) const override
        {
            const bool done=Script::Resolve(world,a,part,events);
            events.back()["type"]="cast";
            return done;
        }
    } extra;
    const auto root=std::filesystem::temp_directory_path()/("r108-"+std::to_string(std::random_device{}()));
    if (!std::filesystem::create_directory(root)) throw std::runtime_error("temporary test root");
    auto manifest=[&](const std::string& id, const Json& data) {
        auto folder=root/"extensions"/id;
        std::filesystem::create_directories(folder);
        std::ofstream(folder/"manifest.json") << data.dump();
    };
    manifest("statistics",{{"id","statistics"},{"type","builtin"},{"enabled",false}});
    manifest("blood",{{"id","blood"},{"type","mechanic"},{"enabled",false}});
    manifest("bad",{{"id","blood"},{"type","mechanic"},{"enabled",true}});
    manifest("test",{{"id","test"},{"type","observer"},{"name","Test"},{"subscribe",Json::array({"cast"})},{"enabled",true}});
    Extensions plugins;
    plugins.Read(root);
    check(!plugins.statistics && plugins.entries.size()==3 && plugins.errors.size()==1 &&
          plugins.disabled.contains("blood"),"manifest discovery, toggles, invalid package isolation");
    manifest("blood",{{"id","blood"},{"type","mechanic"},{"enabled",true}});
    plugins.Read(root);
    check(plugins.disabled.empty(),"extension enable on reload");
    for (const auto* id:{"statistics","blood","bad","test"}) {
        auto folder=root/"extensions"/id;
        std::filesystem::remove(folder/"manifest.json");
        std::filesystem::remove(folder);
    }
    std::filesystem::remove(root/"extensions");
    std::filesystem::remove(root);
    World disabled=Fixture();
    disabled.mechanics["disabledModules"]={{"blood",true}};
    disabled.mechanics["mode"]="blood";
    const auto before=disabled.mechanics;
    mechanics::Modules::Loss(disabled,3000,false);
    check(before==disabled.mechanics,"disabled blood does not accumulate");
    LocalMatch testBus("events",Fixture(),42);
    testBus.Subscribe("tick",[](Json& out,const EventBatch& batch){ out=batch.frame.revision; });
    check(testBus.Advance(extra,"events",0).ok && testBus.Advance(extra,"events",1,Json::array({1,2})).ok &&
          testBus.Advance(extra,"events",2).ok && testBus.State().allies.at(1).skill==8 &&
          testBus.State().allies.at(2).skill==2 && testBus.ToJson()["observers"]["tick"]==3,"observer and action ordering");
    LocalMatch reject("reject",Fixture(),42);
    reject.Subscribe("fail",[](Json&,const EventBatch&){ throw std::runtime_error("reject"); });
    check(!reject.Advance(extra,"reject",0).ok && reject.State().revision==0 &&
          reject.ToJson()["observers"].empty(),"observer rollback");
    struct Invalid final : Script
    {
        std::vector<Action> FollowUps(const World&,const Action&,bool) const override
        { return {{"E",8,"A",false}}; }
    } invalid;
    Session invalidQueue(Fixture(),42);
    check(invalidQueue.Advance(invalid,0).ok && invalidQueue.Advance(invalid,1,Json::array({1})).ok &&
          !invalidQueue.Advance(invalid,2).ok && invalidQueue.State().revision==2 &&
          invalidQueue.State().cursor==0,"cross-side insert rollback");
    const Script script;
    auto reserve=Fixture();
    reserve.battle.entities.back().team="ally";
    reserve.battle.entities.front().dead=true;
    reserve.battle.entities.back().exPoint=1;
    Session promotion(reserve,77);
    check(promotion.Advance(script,0).ok && promotion.State().world.battle.entities.back().exPoint==1,
          "reserve retains existing moxie on replacement");
    struct Missing : Script {
        std::vector<std::string> Targets(const World&,const Action&) const override {return {};}
    } missing;
    Session skipped(Fixture(),78);
    check(skipped.Advance(missing,0).ok && skipped.Advance(missing,1,Json::array({1,1})).ok &&
          skipped.Advance(missing,2).events.at(0).at("reason")=="NO_LEGAL_TARGET" &&
          skipped.State().cursor==1 && skipped.Advance(missing,3).ok,"no target consumes queue slot without resolution");
    Session s(Fixture(), 77);
    const auto next = [&](Session& match) { return match.Advance(script, match.State().revision); };
    check(!s.Advance(script, 0, Json::array()).ok, "cannot submit during start");
    check(next(s).ok && s.State().phase == Phase::Select && s.State().enemies.at(0).ultimate, "enemy forecast");
    check(!s.Advance(script, 0).ok && !next(s).ok, "stale or missing input");
    check(s.Preview(script, Json::array({0, 1})).remaining == 1 &&
          s.Preview(script, Json::array()).remaining == 2, "draft recomputes from selection baseline");
    check(!s.Advance(script, 1, Json::array({1,1,1})).ok && s.State().world.battle.actPoint == 2, "invalid AP rollback");
    check(s.Advance(script, 1, Json::array({3,1})).ok, "lock queue");
    const auto pending=[&](){return s.State().world.mechanics.at("actionArea").at("pending");};
    check(pending()==Json::array({0,1}),"submitted cards visible before first hit");
    check(next(s).ok && s.State().segment == 1 && pending()==Json::array({0,1}), "first hit retains current card");
    check(next(s).events.at(0).at("type") == "cancelled" && pending()==Json::array({1}),
          "interruption retires exactly one action");
    check(next(s).events.at(0).at("type") == "cancelled", "still stunned");
    check(next(s).events.at(0).at("actor") == "E", "enemy follows forecast");
    check(next(s).ok && s.State().world.battle.round == 21, "last round completed");
    check(next(s).ok && s.State().reason == "round-limit" && !next(s).ok, "limit before next start");

    struct ClosingRules : Script {
        void End(World& world, Events&) const override {
            world.mechanics["ends"]=world.mechanics.value("ends",0)+1;
            world.reactions.push_back({"A",1,"E",false,{{"autoTarget",true}}});
        }
    } closingRules;
    Session closingMatch(Fixture(),77);
    bool sawClosing=false;
    for (int i=0;i<12 && closingMatch.State().world.battle.round==20;++i) {
        const auto& frame=closingMatch.State();
        if (frame.closing && frame.phase==Phase::Allies)
            sawClosing=frame.allies.front().payload.value("extraAction",false);
        const auto result=frame.phase==Phase::Select?closingMatch.Advance(closingRules,frame.revision,Json::array({1,1})):
            closingMatch.Advance(closingRules,frame.revision);
        if (!result.ok) break;
    }
    check(sawClosing && closingMatch.State().world.battle.round==21 &&
          closingMatch.State().world.mechanics.value("ends",0)==1,"round-end queue resumes without another end tick");
    Session fight(Fixture(), 77);
    check(next(fight).ok && fight.Advance(script, 1, Json::array({4,4})).ok, "two planned hits");
    check(next(fight).ok && fight.State().world.battle.entities.back().position == 1 &&
          !fight.State().world.battle.entities.back().isSub, "replace before elimination");
    check(next(fight).events.at(0).at("type") == "retarget" && fight.State().reason.empty() &&
          !fight.State().world.battle.isFinish && next(fight).events.at(0).at("type") == "finished" &&
          fight.State().reason == "enemy-empty",
          "second locked action despite AP change, target replacement, end before enemy");

    struct Opening final : Script
    {
        bool stun=false;
        void Begin(World& w,Events& log) const override
        {
            Script::Begin(w,log);
            if (stun) w.mechanics["stunned"]="A";
            w.reactions.push_back({"A",1,"",false,{{"autoTarget",true}}});
        }
    } opening;
    for (bool interrupted:{false,true})
    {
        opening.stun=interrupted;
        Session initial(Fixture(),41);
        check(initial.Advance(opening,0).ok && initial.State().opening && initial.State().enemies.empty(),
              "opening waits before forecast");
        const auto result=initial.Advance(opening,1);
        check(result.ok && initial.State().phase==Phase::Select && initial.State().enemies.size()==1 &&
              initial.State().allies.empty() && !initial.State().opening &&
              (interrupted ? result.events.front().value("type","")=="cancelled" :
               result.events.back().value("target","")=="E"),"opening respects control and target selection");
    }
    struct Multi final : Script
    {
        bool Resolve(World& w,const Action&,std::size_t segment,Events& events) const override
        {
            for (auto& unit:w.battle.entities) if (unit.team=="enemy") unit.dead=true;
            events.push_back({{"type",segment==0?"hit":"last-hit"}});
            Amount{Amount::Kind::Damage,"A","E","mental",12,1,segment?11:0}.Emit(events);
            return segment==1;
        }
        std::vector<Action> FollowUps(const World&,const Action&,bool) const override
        { throw std::runtime_error("follow-up after wipe"); }
    } multi;
    Session chain(Fixture(),77);
    check(chain.Advance(multi,0).ok && chain.Advance(multi,1,Json::array({1,2})).ok &&
          chain.Advance(multi,2).events.at(0).at("type")=="hit" &&
          [&]() {
              const auto result=chain.Advance(multi,3);
              return result.ok && result.events.front().at("type")=="last-hit" && result.events.back().at("type")=="kill";
          }() &&
          !chain.State().world.battle.isFinish && chain.State().cursor==1 &&
          chain.Advance(multi,4).events.at(0).at("type")=="finished" &&
          chain.State().cursor==1,"finish only before the next card, never between hits");
    check(chain.State().world.mechanics.at("actionDamage").size()==2 &&
          chain.State().world.mechanics.at("actionArea").at("actions").size()==2,
          "damage ledger preserves both segments and locked actions");
    Session bad(Fixture(), 77);
    check(next(bad).ok && bad.Advance(script, 1, Json::array({5})).ok, "unsupported fixture");
    const auto rng = bad.State().world.random;
    const auto failed = next(bad);
    check(!failed.ok && failed.events.empty() && bad.State().revision == 2 &&
          bad.State().world.random == rng && bad.State().world.battle.actPoint == 1, "segment atomicity");

    Session both(Fixture(), 77);
    check(next(both).ok && both.Advance(script, 1, Json::array({6})).ok && next(both).ok &&
          both.State().reason.empty() && next(both).ok && both.State().reason == "both-empty", "simultaneous elimination");
    auto roster = Fixture();
    roster.battle.entities.front().position = 2;
    roster.battle.entities.back().team = "ally";
    Session sub(roster, 77);
    check(next(sub).ok && sub.Advance(script, 1, Json::array({7})).ok && next(sub).ok &&
          sub.State().world.battle.entities.back().position == 2, "ally replaces in same slot");
    for (int capacity : {4, 5})
    {
        roster.allyCapacity = capacity;
        bool refused = false;
        try { (void)Session(roster, 77); }
        catch (const std::runtime_error&) { refused = true; }
        check(refused, "no reserve in four/five ally stage");
    }

    const StatRules statRules;
    {
        auto world = Fixture();
        world.battle.maxRound = world.limit;
        for (auto& unit : world.battle.entities) unit.maxHp = unit.currentHp = 100;
        world.battle.entities.at(0).currentHp = 90;
        world.battle.entities.at(1).currentHp = 50;
        world.battle.entities.at(1).shieldValue = 30;
        LocalMatch demo("demo-89", world, 99);
        Json trace = Json::array();
        const auto send = [&](Json request) {
            auto response = demo.Handle(statRules, request);
            trace.push_back({{"request", request}, {"response", response}});
            return response;
        };
        Json req = {{"protocol", 1}, {"type", "local_state"}, {"matchId", "demo-89"}};
        check(send(req).at("ok") == true, "snapshot");
        req["type"] = "local_step";
        req["revision"] = 0;
        check(send(req).at("state").at("phase") == "select", "enter select");
        check(send(req).at("error") == "STALE_REVISION", "duplicate step");
        req["revision"] = 1;
        req["type"] = "local_preview";
        req["opers"] = Json::array({Json{{"operType", 2}, {"param1", 1}, {"toId", "E"}}});
        check(send(req).at("draft").at("remaining") == 1 && demo.State().revision == 1 &&
              demo.State().world.battle.hand.size() == 1, "preview is read only");
        req["type"] = "local_submit";
        check(send(req).at("ok") == true, "accept local submission");
        check(send(req).at("error") == "STALE_REVISION", "duplicate submission");
        req["type"] = "local_step";
        req["revision"] = 2;
        check(send(req).at("error") == "INVALID_OPERATIONS", "step rejects operations");
        req.erase("opers");
        for (int rev = 2; rev <= 5; ++rev)
        {
            req["revision"] = rev;
            check(send(req).at("ok") == true, "advance one committed frame");
        }
        check(demo.State().reason == "round-limit" &&
                  demo.Statistics().Rows().size() == 1 &&
                  demo.Statistics().Rows().at("A").damageDealt == 100 &&
                  demo.Statistics().Rows().at("A").healingDone == 80 &&
                  !demo.Statistics().Rows().contains("E") &&
                  !demo.Statistics().Rows().contains("S"),
              "serialized sequence to finish");
        req["revision"] = 6;
        check(send(req).at("error") == "BATTLE_FINISHED", "reject after finish");
        req["matchId"] = "old";
        check(send(req).at("state").is_null(), "do not expose another match");
        if (exportTrace)
        {
            std::ofstream output("r89-local-trace.json");
            output << trace.dump(2) << '\n';
            output.flush();
            check(output.good(), "write synthetic trace");
        }
    }
    LocalMatch match("match-1", Fixture(), 99);
    check(match.Statistics().Rows().size() == 1 &&
              match.Statistics().Rows().contains("A") &&
              !match.Statistics().Rows().contains("E") &&
              !match.Statistics().Rows().contains("S"),
          "local match registers only allied statistics rows");
    check(match.Advance(statRules, "wrong-match", match.State().revision).error == "MATCH_MISMATCH",
          "local match rejects cross-match message");
    const Result start = match.Advance(statRules, "match-1", match.State().revision);
    check(start.ok && match.State().phase == Phase::Select &&
              match.Statistics().Rows().at("A").damageDealt == 0,
          "local match start moves to Select without statistics");
    const auto startedJson = match.ToJson();
    check(startedJson.value("format", std::string()) == "re1999-local-match-state" &&
              startedJson.value("matchId", std::string()) == "match-1" &&
              startedJson.value("phase", std::string()) == "select" &&
              startedJson.value("revision", 0) == 1 &&
              startedJson.at("enemies").size() == 1 &&
              startedJson.at("enemies").at(0).at("actor") == "E" &&
              startedJson.at("battle").at("entities").size() == 3 &&
              startedJson.at("statistics").at("rows").size() == 1 &&
              startedJson.at("statistics").at("rows").at(0).at("entityId") == "A",
          "local match JSON exposes phase, revision, forecast, battle and statistics");
    check(!match.Advance(statRules, "match-1", 0).ok &&
              match.Statistics().Rows().at("A").damageDealt == 0,
          "local match stale revision leaves statistics untouched");
    check(match.Advance(statRules, "match-1", 1, Json::array({1})).ok &&
              match.State().phase == Phase::Allies,
          "local match locks ally queue");
    StatRules malformed;
    malformed.malformed = true;
    const auto beforeFailure = match.ToJson();
    const auto rejected = match.Advance(malformed, "match-1", 2);
    check(!rejected.ok && rejected.error == "INVALID_STAT_EVENT" && rejected.events.empty() &&
          match.ToJson() == beforeFailure, "invalid statistics rolls back the whole action");
    check(match.Advance(statRules, "match-1", 2).ok &&
              match.State().phase == Phase::Enemies &&
              match.Statistics().Rows().at("A").damageDealt == 100 &&
              match.Statistics().Rows().at("A").healingDone == 80 &&
              match.Statistics().Rows().size() == 1 &&
              !match.Statistics().Rows().contains("E") &&
              !match.Statistics().Rows().contains("S"),
          "local match applies committed Amount events after successful Advance");
    const auto afterAlly = match.Statistics().ToJson();
    check(match.Advance(statRules, "match-1", 3).ok &&
              match.Statistics().ToJson() == afterAlly,
          "local match enemy action without Amount leaves totals unchanged");
    bool emptyRejected = false;
    try
    {
        LocalMatch invalidMatch("", Fixture(), 1);
        (void)invalidMatch;
    }
    catch (const std::runtime_error&)
    {
        emptyRejected = true;
    }
    check(emptyRejected, "local match requires match id");

    CardRuleTable cards;
    SkillRuleInfo normal;
    normal.effectTag=1;
    normal.skillId = 1;
    normal.playable = true;
    normal.targetLimit = 1;
    normal.logicTarget = "1";
    cards.Add(normal);
    SkillRuleInfo ultimate;
    ultimate.skillId = 2;
    ultimate.playable = true;
    ultimate.isBigSkill = true;
    ultimate.targetLimit = 1;
    cards.Add(ultimate);
    const BaseRules baseRules(cards);
    World rulesWorld = Fixture();
    rulesWorld.battle.actPoint = 3;
    rulesWorld.battle.hand = {{"A", 1}};
    const auto planned = baseRules.Plan(rulesWorld, Json::array({Json{{"operType", 2}, {"param1", 1}}}));
    check(planned.actions.size() == 1 && planned.actions.at(0).actor == "A" &&
              planned.actions.at(0).skill == 1 && planned.actions.front().played.has_value() && planned.remaining == 2,
          "local rules base plans through client card rules");

    const auto targets = baseRules.Targets(rulesWorld, Action{"A", 1, "E", false});
    check(targets.size() == 1 && targets.at(0) == "E",
          "local rules base returns MySide target candidates");
    bool enemyTargetsRejected = false;
    try
    {
        (void)baseRules.Targets(rulesWorld, Action{"E", 1, "A", false});
    }
    catch (const std::runtime_error&)
    {
        enemyTargetsRejected = true;
    }
    check(enemyTargetsRejected, "local rules base rejects unmodelled enemy target candidates");

    const Action normalAction{"A", 1, "E", false};
    const Action ultimateAction{"A", 2, "E", true};
    auto& actor = rulesWorld.battle.entities.front();
    actor.buffs["b1"] = Json{{"uid", "b1"}, {"featureTypes", Json::array({"Dizzy"})}};
    check(baseRules.Controlled(rulesWorld, normalAction), "local rules base detects hard Dizzy control");
    actor.buffs.clear();
    actor.buffs["b1"] = Json{{"uid", "b1"}, {"featureTypes", Json::array({"Seal"})}};
    check(baseRules.Controlled(rulesWorld, ultimateAction),
          "local rules base treats Seal as blocking ultimate actions");
    check(!baseRules.Controlled(rulesWorld,normalAction),"Seal permits ordinary attacks");
    actor.buffs["b1"]["featureTypes"]=Json::array({"Disarm"});
    check(baseRules.Controlled(rulesWorld,normalAction) && !baseRules.Controlled(rulesWorld,ultimateAction),
          "Disarm blocks ordinary attacks only");
    actor.buffs["b1"]["featureTypes"]=Json::array({"Forbid"});
    check(!baseRules.Controlled(rulesWorld,normalAction),"Forbid permits ordinary attacks");
}
