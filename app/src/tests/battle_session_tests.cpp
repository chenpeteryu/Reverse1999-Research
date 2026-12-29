#include "re1999/battle_session.hpp"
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
struct Script final : Rules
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
}

void TestBattleSession(void (*check)(bool, const std::string&))
{
    Events amounts;
    Amount{Amount::Kind::Damage, "S", "A", "mental", 100, 30, 20}.Emit(amounts);
    Amount{Amount::Kind::Healing, "A", "A", "", 80, 0, 70}.Emit(amounts);
    check(amounts.at(0).at("gross") == 100 && amounts.at(1).at("gross") == 80, "gross event contract");
    const Script script;
    Session s(Fixture(), 77);
    const auto next = [&](Session& match) { return match.Advance(script, match.State().revision); };
    check(!s.Advance(script, 0, Json::array()).ok, "cannot submit during start");
    check(next(s).ok && s.State().phase == Phase::Select && s.State().enemies.at(0).ultimate, "enemy forecast");
    check(!s.Advance(script, 0).ok && !next(s).ok, "stale or missing input");
    check(s.Preview(script, Json::array({0, 1})).remaining == 1 &&
          s.Preview(script, Json::array()).remaining == 2, "draft recomputes from selection baseline");
    check(!s.Advance(script, 1, Json::array({1,1,1})).ok && s.State().world.battle.actPoint == 2, "invalid AP rollback");
    check(s.Advance(script, 1, Json::array({3,1})).ok, "lock queue");
    check(next(s).ok && s.State().segment == 1, "first hit committed");
    check(next(s).events.at(0).at("type") == "cancelled", "stun interrupts remaining hits");
    check(next(s).events.at(0).at("type") == "cancelled", "still stunned");
    check(next(s).events.at(0).at("actor") == "E", "enemy follows forecast");
    check(next(s).ok && s.State().world.battle.round == 21, "last round completed");
    check(next(s).ok && s.State().reason == "round-limit" && !next(s).ok, "limit before next start");

    Session fight(Fixture(), 77);
    check(next(fight).ok && fight.Advance(script, 1, Json::array({4,4})).ok, "two planned hits");
    check(next(fight).ok && fight.State().world.battle.entities.back().position == 1 &&
          !fight.State().world.battle.entities.back().isSub, "replace before elimination");
    check(next(fight).events.at(0).at("type") == "retarget" && fight.State().reason == "enemy-empty",
          "second locked action despite AP change, target replacement, end before enemy");

    Session bad(Fixture(), 77);
    check(next(bad).ok && bad.Advance(script, 1, Json::array({5})).ok, "unsupported fixture");
    const auto rng = bad.State().world.random;
    const auto failed = next(bad);
    check(!failed.ok && failed.events.empty() && bad.State().revision == 2 &&
          bad.State().world.random == rng && bad.State().world.battle.actPoint == 1, "segment atomicity");

    Session both(Fixture(), 77);
    check(next(both).ok && both.Advance(script, 1, Json::array({6})).ok && next(both).ok &&
          both.State().reason == "both-empty", "simultaneous elimination");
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
}
