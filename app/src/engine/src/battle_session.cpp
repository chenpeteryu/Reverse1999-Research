#include "re1999/battle_session.hpp"
#include "re1999/mechanics/resources.hpp"
#include "re1999/mechanics/tuning.hpp"
#include <algorithm>
#include <climits>
#include <stdexcept>

namespace re1999::battle::local
{
namespace
{
void Require(bool ok, const char* code)
{
    if (!ok) throw std::runtime_error(code);
}

bool Active(const EntityRuntime& unit)
{
    return unit.inList && unit.listType == "normal" && !unit.dead;
}

bool Present(const World& world, const std::string& id, const std::string& team)
{
    return std::any_of(world.battle.entities.begin(), world.battle.entities.end(), [&](const auto& unit) {
        return unit.entityId == id && Active(unit) && (team.empty() || unit.team == team);
    });
}

void CheckRoster(const World& world)
{
    Require(world.limit > 0 && world.allyCapacity > 0 && world.enemyCapacity > 0, "INVALID_LIMIT");
    std::set<std::string> ids;
    std::set<std::pair<std::string, std::int64_t>> slots;
    int reserves = 0;
    for (const auto& unit : world.battle.entities)
    {
        Require(!unit.entityId.empty() && ids.insert(unit.entityId).second, "INVALID_INSTANCE");
        if (!unit.inList) continue;
        Require(unit.team == "ally" || unit.team == "enemy", "INVALID_TEAM");
        if (unit.listType == "sub")
        {
            if (unit.team == "ally") Require(world.allyCapacity == 3 && ++reserves <= 1, "INVALID_RESERVE");
            continue;
        }
        Require(unit.listType == "normal", "UNSUPPORTED_ROSTER_KIND");
        const int capacity = unit.team == "ally" ? world.allyCapacity : world.enemyCapacity;
        Require(unit.position > 0 && unit.position <= capacity &&
                slots.emplace(unit.team, unit.position).second, "INVALID_SLOT");
    }
}

void Finish(Frame& frame, Events& events, const char* reason)
{
    frame.world.battle.isFinish = true;
    if (frame.suspended) {
        frame.suspended.reset();
        frame.world.mechanics.erase("extraSelection");
    }
    frame.world.mechanics.erase("requiredChoices");
    frame.world.mechanics.erase("choices");
    frame.phase = Phase::Finished;
    frame.reason = reason;
    events.push_back({{"type", "finished"}, {"reason", reason}});
}

// Called only after the action and its reactions have settled.
bool Settle(Frame& frame, const Rules& rules, Events& events)
{
    auto& units = frame.world.battle.entities;
    std::vector<EntityRuntime*> vacancies;
    for (auto& unit : units)
        if (unit.inList && unit.dead && unit.listType == "normal") vacancies.push_back(&unit);
    std::stable_sort(vacancies.begin(), vacancies.end(), [](const auto* a, const auto* b) {
        return a->position < b->position;
    });
    bool unfilled = false;
    bool arrivals=false;
    for (auto* slot : vacancies)
    {
        auto& lost = *slot;
        const auto next = std::find_if(units.begin(), units.end(), [&](const auto& unit) {
            return unit.team == lost.team && unit.inList && !unit.dead && unit.listType == "sub";
        });
        lost.inList = false;
        rules.Depart(frame.world,lost,events);
        if (next == units.end()) { unfilled = true; continue; }
        next->position = lost.position;
        next->isSub = false;
        next->listType = "normal";
        events.push_back({{"type", "replacement"}, {"out", lost.entityId}, {"in", next->entityId},
                          {"position", next->position}});
        arrivals=true;
    }
    if (arrivals) rules.Reinforcements(frame.world,events);
    return unfilled;
}

bool CheckElimination(Frame& frame, Events& events)
{
    const auto& units = frame.world.battle.entities;
    bool allies = false;
    bool enemies = false;
    for (const auto& unit : units)
    {
        if (!Active(unit)) continue;
        if (unit.team == "ally") allies = true;
        else enemies = true;
    }
    if (!allies || !enemies)
        Finish(frame, events, !allies && !enemies ? "both-empty" : allies ? "enemy-empty" : "ally-empty");
    return frame.phase == Phase::Finished;
}

std::size_t Pick(World& world, std::size_t count)
{
    Require(count != 0, "EMPTY_CHOICES");
    return std::uniform_int_distribution<std::size_t>(0, count - 1)(world.random);
}

void PlanEnemies(Frame& frame, const Rules& rules)
{
    for (;;)
    {
        auto choices = rules.EnemyChoices(frame.world, frame.enemies);
        if (choices.empty()) return;
        // A broken adapter returning the same free action forever must not hang the host.
        Require(frame.enemies.size() < 1024, "ENEMY_PLAN_NOT_TERMINATING");
        if (std::any_of(choices.begin(), choices.end(), [](const Action& a) { return a.ultimate; }))
            std::erase_if(choices, [](const Action& a) { return !a.ultimate; });
        auto selected = choices[Pick(frame.world, choices.size())];
        Require(Present(frame.world, selected.actor, "enemy"), "INVALID_ENEMY_ACTOR");
        frame.enemies.push_back(std::move(selected));
    }
}

Draft BuildDraft(World& world, const Rules& rules, const Json& operations)
{
    Require(operations.is_array(), "INVALID_OPERATIONS");
    auto draft = rules.Plan(world, operations);
    Require(draft.remaining >= 0, "INSUFFICIENT_AP");
    for (const auto& action : draft.actions)
        Require(Present(world, action.actor, "ally"), "INVALID_ALLY_ACTOR");
    return draft;
}

void ScheduleFollowUps(Frame& frame, const Rules& rules, bool ally, const Action& completed)
{
    auto extra = rules.FollowUps(frame.world,completed,ally);
    for (auto& action:extra) action.payload["extraAction"]=true;
    for (const auto& action:extra)
        Require(Present(frame.world,action.actor,ally?"ally":"enemy"),"INVALID_FOLLOW_UP");
    for (auto& reaction:frame.world.reactions)
    {
        if (!Present(frame.world,reaction.actor,"")) continue;
        reaction.payload["extraAction"]=!reaction.payload.value("delegatedRitual",false);
        extra.push_back(std::move(reaction));
    }
    frame.world.reactions.clear();
    if (extra.empty()) return;
    Require(extra.size() <= 64u-frame.insertedThisRound,"ACTION_CHAIN_LIMIT");
    for (const auto& action : extra)
        Require(action.skill>0 && Present(frame.world,action.actor,""),
                "INVALID_FOLLOW_UP");
    auto& queue=ally ? frame.allies : frame.enemies;
    queue.insert(queue.begin()+static_cast<std::ptrdiff_t>(frame.cursor),extra.begin(),extra.end());
    frame.insertedThisRound+=static_cast<unsigned>(extra.size());
}

void ResetLedger(World& world)
{
    world.mechanics["actionDamage"]=Json::array();
    world.mechanics["lastSource"]=Json::object();
}

void RecordDamage(Frame& frame,const Events& events,std::size_t start,std::int64_t skill)
{
    auto& data=frame.world.mechanics;
    for (std::size_t n=start;n<events.size();++n)
    {
        const auto& event=events[n];
        if (event.value("type","")!="damage" || !event.contains("recipient") || !event.contains("source")) continue;
        auto& ledger=data["actionDamage"];
        ledger.push_back(event);
        ledger.back().erase("calculation");
        ledger.back()["segment"]=frame.segment;
        ledger.back()["index"]=ledger.size()-1;
        ledger.back()["skill"]=event.value("skill",skill);
        if (event.value("rawLoss",event.value("gross",0.0)-event.value("absorbed",0.0)-event.value("excess",0.0))>0)
            data["lastSource"][event.at("recipient").get<std::string>()]=ledger.size()-1;
    }
}

void ReportKills(World& world,const Rules& rules,Events& events)
{
    const auto& sources=world.mechanics.at("lastSource");
    for (const auto& lost:world.battle.entities)
    {
        if (!lost.dead || !lost.inList || lost.listType!="normal" || !sources.contains(lost.entityId)) continue;
        const auto& hit=world.mechanics.at("actionDamage").at(sources.at(lost.entityId).get<std::size_t>());
        const auto source=hit.at("source").get<std::string>();
        const auto skill=hit.at("skill").get<std::int64_t>();
        events.push_back({{"type","kill"},{"source",source},{"recipient",lost.entityId},{"skill",skill},
            {"periodic",hit.value("periodic",false)},{"kind",hit.value("kind","primary")},{"damageIndex",hit.at("index")}});
        if (!source.empty()) rules.Killed(world,source,lost.entityId,skill,events);
    }
}

// Keep stable history for previousSkill / offset queries. Pending includes
// the executing card until its final segment, and never includes move ops.
bool FullTurn(const Frame& frame)
{
    return frame.suspended && frame.world.mechanics.contains("extraSelection") &&
        frame.world.mechanics.at("extraSelection").value("fullTurn",false);
}

void PublishActionArea(Frame& frame)
{
    auto& world=frame.world;
    const bool ally=frame.phase==Phase::Allies;
    const auto& queue=ally ? frame.allies : frame.enemies;
    auto& area=world.mechanics["actionArea"];
    area={{"cursor",frame.cursor},{"side",frame.closing?"closing":frame.opening?"opening":ally?"ally":"enemy"},
          {"actions",Json::array()},{"pending",Json::array()}};
    if (ally && (!frame.suspended || FullTurn(frame)) && !frame.opening && !frame.closing && world.mechanics.value("inspire",false) &&
        world.mechanics.contains("teamModules") && world.mechanics.at("teamModules").contains("inspiration")) {
        int points=world.mechanics.value("used",0);
        for (size_t i=frame.cursor;i<queue.size();++i) points+=queue[i].payload.value("inspiration",0);
        if (points>0) area["improvised"]={{"points",points},{"origin","inspiration"}};
    }
    world.actionCards.clear();
    for (const auto& item:queue)
    {
        const auto index=world.actionCards.size();
        world.actionCards.push_back(item.played);
        Json entry={{"actor",item.actor},{"skill",item.skill},{"target",item.target},
            {"ultimate",item.ultimate},{"extra",item.payload.value("extraAction",false)},
            {"origin",item.payload.value("origin","")}};
        if (item.played)
        {
            const auto& card=*item.played;
            if (card.fromLeft) entry["handPosition"]={{"left",card.fromLeft},{"right",card.handCount+1-card.fromLeft},{"total",card.handCount}};
            entry["card"]={{"tempCard",card.tempCard},{"cardType",card.cardType},{"energy",card.energy},
                           {"enchants",card.enchants},{"extraInfos",card.extraInfos}};
        }
        area["actions"].push_back(std::move(entry));
        if (index>=frame.cursor) area["pending"].push_back(index);
    }
}

double CardHp(const World& w,const EntityRuntime& u)
{
    const auto it=w.mechanics.find("hp");
    return it==w.mechanics.end()?static_cast<double>(u.currentHp):it->value(u.entityId,static_cast<double>(u.currentHp));
}

void FinishCardTotal(Frame& frame,const Action& action,Events& events)
{
    auto& world=frame.world;
    if (frame.cardStartHp.empty()) return;
    const auto& hits=world.mechanics.at("actionDamage");
    Json targets=Json::array();
    double sum=0;
    for (const auto& u:world.battle.entities) {
        if (!frame.cardStartHp.contains(u.entityId)) continue;
        const bool hit=std::any_of(hits.begin(),hits.end(),[&](const Json& e){
            return e.at("recipient")==u.entityId;
        });
        const auto before=frame.cardStartHp.at(u.entityId).get<double>();
        const auto after=CardHp(world,u);
        if (!hit && before<=after) continue;
        const double loss=std::max(0.,before-after);
        sum+=loss;
        targets.push_back({{"recipient",u.entityId},{"amount",loss},{"before",before},{"after",after}});
    }
    events.push_back({{"type","cardTotal"},{"actor",action.actor},{"skill",action.skill},
                      {"target",action.target},{"amount",sum},{"targets",targets}});
}

void Execute(Frame& frame, const Rules& rules, Events& events)
{
    auto& world = frame.world;
    const bool ally = frame.phase == Phase::Allies;
    auto& queue = ally ? frame.allies : frame.enemies;
    // Never finish between segments. Close the previous card before any
    // follow-up, cancellation, target selection or side transition.
    if (frame.segment == 0 && CheckElimination(frame, events)) return;
    if (frame.pendingFollowUps)
    {
        frame.pendingFollowUps = false;
        ScheduleFollowUps(frame,rules,ally,queue.at(frame.cursor-1));
    }
    if (frame.cursor < queue.size())
    {
        auto& action = queue[frame.cursor];
        auto& area=world.mechanics["actionArea"];
        if (!frame.segment)
        {
            PublishActionArea(frame);
            rules.DescribeArea(world);
            ResetLedger(world);
        }
        bool resolved = false;
        if (!Present(world,action.actor,"") || rules.Controlled(world, action))
        {
            events.push_back({{"type", "cancelled"}, {"actor", action.actor}, {"skill", action.skill}});
        }
        else
        {
            bool skip=false;
            if (frame.segment==0 && rules.RandomTarget(action)) action.target.clear();
            if (frame.segment == 0 && (rules.RequiresTarget(action) || !action.target.empty() || action.payload.value("autoTarget",false)))
            {
                auto legal = rules.Targets(world, action);
                std::erase_if(legal, [&](const auto& id) { return !Present(world, id, ""); });
                if (legal.empty()) {
                    skip=true;
                    events.push_back({{"type","cancelled"},{"actor",action.actor},{"skill",action.skill},{"reason","NO_LEGAL_TARGET"}});
                }
                else if (!rules.RandomTarget(action) && std::find(legal.begin(), legal.end(), action.target) == legal.end())
                {
                    const int priority=action.payload.value("priorityMark",0);
                    if (priority>0 && world.mechanics.contains("timed")) {
                        auto preferred=legal;
                        const auto& marks=world.mechanics.at("timed");
                        std::erase_if(preferred,[&](const auto& candidate){
                            return std::none_of(marks.begin(),marks.end(),[&](const auto& mark){
                                return mark.value("id",0)==priority && mark.value("target","")==candidate;
                            });
                        });
                        if (!preferred.empty()) legal=std::move(preferred);
                    }
                    const auto priorityMode=action.payload.value("priority","");
                    if (!priorityMode.empty() && action.payload.value("extraAction",false)) {
                        const auto& d=world.mechanics;
                        const auto score=[&](const std::string& id)->double {
                            const auto& u=mechanics::Unit(world,id);
                            if (priorityMode=="boss") return d.contains("bosses") && d.at("bosses").value(id,false)?1:0;
                            if (priorityMode=="highestLayers") {
                                const auto layer=action.payload.value("layerKey","");
                                if (layer=="halo" || layer=="burn")
                                    return d.contains(layer) && d.at(layer).contains(id)?d.at(layer).at(id).value("layers",0):0;
                                double total=0;
                                if (d.contains("timed")) for (const auto& mark:d.at("timed"))
                                    if (mark.value("target","")==id && mark.value("id",0)==action.payload.value("buffId",0))
                                        total+=mark.value("layers",1);
                                return total;
                            }
                            const double hp=d.contains("hp")?d.at("hp").value(id,static_cast<double>(u.currentHp)):static_cast<double>(u.currentHp);
                            return priorityMode=="lowestHpRatio"?-hp/static_cast<double>(std::max<std::int64_t>(1,u.maxHp)):-hp;
                        };
                        double best=score(legal.front());
                        for (const auto& id:legal) best=std::max(best,score(id));
                        std::erase_if(legal,[&](const auto& id){return score(id)<best;});
                    }
                    action.target = legal[Pick(world, legal.size())];
                    events.push_back({{"type", "retarget"}, {"target", action.target}});
                }
            }
            if (!skip)
            {
                if (!frame.segment)
                {
                    area["actions"][frame.cursor]["target"]=action.target;
                    frame.cardStartHp=Json::object();
                    if (rules.ShowTotal(action).value_or(true)) {
                        const auto& source=mechanics::Unit(world,action.actor);
                        for (const auto& u:world.battle.entities)
                            if (Active(u) && u.team!=source.team) frame.cardStartHp[u.entityId]=CardHp(world,u);
                    }
                    rules.BeforeAction(world,action,events);
                }
                const bool done = rules.Resolve(world, action, frame.segment, events);
                RecordDamage(frame,events,0,action.skill);
                resolved = done;
                if (!done)
                {
                    ++frame.segment;
                    return;
                }
            }
        }
        const auto flag=rules.ShowTotal(action);
        if (!frame.cardStartHp.empty() && (resolved || frame.segment>0)) {
            const auto& hits=world.mechanics.at("actionDamage");
            const bool attacked=std::any_of(hits.begin(),hits.end(),[&](const Json& hit){
                return frame.cardStartHp.contains(hit.at("recipient").get<std::string>()) && !hit.value("periodic",false);
            });
            const bool cancelled=std::any_of(events.begin(),events.end(),[&](const Json& ev){
                return ev.value("type","")=="cancelled" && ev.value("actor","")==action.actor;
            });
            if (flag.value_or(attacked) && (attacked || !cancelled)) FinishCardTotal(frame,action,events);
        }
        frame.cardStartHp=Json::object();
        ReportKills(world,rules,events);
        ++frame.cursor;
        frame.segment = 0;
        area["pending"].erase(area["pending"].begin());
        if (Settle(frame, rules, events))
        {
            frame.pendingFollowUps = resolved;
            return;
        }
        if (resolved) ScheduleFollowUps(frame,rules,ally,action);
        if (frame.cursor < queue.size()) return;
    }
    if (!ally && !world.mechanics.value("enemyTailDone",false)) {
        if (CheckElimination(frame,events)) return;
        world.mechanics["enemyTailDone"]=true;
        const auto start=events.size();
        rules.AfterEnemies(world,events);
        if (events.size()>start) {
            ResetLedger(world);
            RecordDamage(frame,events,start,0);
            ReportKills(world,rules,events);
            Settle(frame,rules,events);
        }
        if (CheckElimination(frame,events)) return;
        for (auto& reaction:world.reactions) if (Present(world,reaction.actor,"")) {
            Require(frame.insertedThisRound<64,"ACTION_CHAIN_LIMIT");
            ++frame.insertedThisRound;
            reaction.payload["extraAction"]=true;
            queue.push_back(std::move(reaction));
        }
        world.reactions.clear();
        if (frame.cursor<queue.size()) return;
    }
    if (ally && frame.suspended && !FullTurn(frame)) {
        if (CheckElimination(frame,events)) return;
        auto& saved=*frame.suspended;
        std::erase_if(saved.hand,[&](const auto& card){return !Present(world,card.uid,"ally");});
        world.battle.hand=std::move(saved.hand);
        world.battle.actPoint=saved.ap;
        if (!saved.tuning.is_null()) world.mechanics["tuning"]=std::move(saved.tuning);
        world.reactions=std::move(frame.deferredReactions);
        events.push_back({{"type","turnResumed"},{"actor",world.mechanics.at("extraSelection").at("actor")}});
        world.mechanics.erase("extraSelection");
        world.mechanics.erase("actionArea");
        world.actionCards.clear();
        frame.suspended.reset();
        frame.allies.clear();
        frame.cursor=0;
        frame.phase=Phase::Select;
        return;
    }
    // Optional decision point after the complete ally queue (including reactions).
    // Ordinary follow-ups never enter this path or alter AP.
    if (ally && !frame.suspended && !frame.opening && !frame.closing && world.mechanics.contains("pendingSelection")) {
        auto& data=world.mechanics;
        auto request=data.at("pendingSelection");
        data.erase("pendingSelection");
        if (CheckElimination(frame,events)) return;
        const auto id=request.at("actor").get<std::string>();
        if (Present(world,id,"ally")) {
            const auto skill=request.at("card").get<int>();
            if (skill>0) {
                CardState card;
                card.uid=id;
                card.skillId=skill;
                world.battle.hand.push_back(card);
            }
            if (!world.battle.hand.empty()) {
                data["extraSelection"]=request;
                data["selectionRound"]=world.battle.round;
                world.battle.actPoint=request.at("ap").get<int>();
                world.actionCards.clear();
                data.erase("actionArea");
                frame.allies.clear();
                frame.cursor=0;
                frame.phase=Phase::Select;
                events.push_back({{"type","extraSelection"},{"request",request}});
                return;
            }
        }
    }
    if (ally && !FullTurn(frame)) world.mechanics.erase("extraSelection");
    frame.cursor = 0;
    if (frame.closing) { frame.phase=Phase::End; return; }
    if (frame.opening)
    {
        frame.opening=false;
        frame.allies.clear();
        world.actionCards.clear();
        world.mechanics.erase("actionArea");
        if (CheckElimination(frame,events)) return;
        if (frame.resumeSelection) {
            frame.resumeSelection=false;
            world.reactions=std::move(frame.deferredReactions);
        } else if (!FullTurn(frame)) PlanEnemies(frame,rules);
        frame.phase=Phase::Select;
        return;
    }
    if (ally)
    {
        const auto first=events.size();
        rules.AfterAllies(world,events);
        if (world.mechanics.contains("actionArea")) world.mechanics["actionArea"].erase("improvised");
        if (std::any_of(events.begin()+first,events.end(),[](const auto& event){return event.value("type","")=="damage";}))
        {
            ResetLedger(world);
            RecordDamage(frame,events,first,0);
            ReportKills(world,rules,events);
        }
        Settle(frame,rules,events);
    }
    if (FullTurn(frame) && CheckElimination(frame,events)) return;
    frame.phase = ally && !FullTurn(frame) ? Phase::Enemies : Phase::End;
}

void Step(Frame& frame, const Rules& rules, const std::optional<Json>& operations, Events& events)
{
    auto& world = frame.world;
    Require(frame.phase != Phase::Finished, "BATTLE_FINISHED");
    Require((frame.phase == Phase::Select) == operations.has_value(), "WRONG_PHASE");
    switch (frame.phase)
    {
    case Phase::Start: {
        if (world.battle.round > world.limit)
        {
            Finish(frame, events, "round-limit");
            return;
        }
        world.mechanics.erase("enemyTailDone");
        frame.insertedThisRound=0;
        ResetLedger(world);
        rules.Initialize(world,events);
        std::size_t recorded=0;
        rules.StartRound(world,events,[&] {
            recorded=events.size();
            RecordDamage(frame,events,0,0);
            ReportKills(world,rules,events);
            Settle(frame,rules,events);
            return !CheckElimination(frame,events);
        });
        if (frame.phase==Phase::Finished) return;
        RecordDamage(frame,events,recorded,0);
        ReportKills(world,rules,events);
        Settle(frame, rules, events);
        if (CheckElimination(frame, events)) return;
        Require(world.reactions.size()<=64,"ACTION_CHAIN_LIMIT");
        for (auto& action:world.reactions)
        {
            if (!Present(world,action.actor,"")) continue;
            Require(action.skill>0,"INVALID_FOLLOW_UP");
            action.payload["extraAction"]=true;
            frame.allies.push_back(std::move(action));
        }
        world.reactions.clear();
        if (!frame.allies.empty())
        {
            frame.opening=true;
            frame.insertedThisRound=static_cast<unsigned>(frame.allies.size());
            frame.phase=Phase::Allies;
            break;
        }
        if (!FullTurn(frame)) PlanEnemies(frame, rules);
        frame.phase = Phase::Select;
        break;
    }
    case Phase::Select:
    {
        auto draft = BuildDraft(world, rules, *operations);
        Require(draft.canSubmit, "AP_REMAINING");
        events.insert(events.end(),draft.selectionEvents.begin(),draft.selectionEvents.end());
        frame.allies = std::move(draft.actions);
        if (world.mechanics.contains("extraSelection"))
            for (auto& a:frame.allies) a.payload["origin"]="extraSelection";
        if (!frame.suspended && !world.mechanics.contains("extraSelection") && !frame.allies.empty()) {
            frame.phase=Phase::Allies;
            PublishActionArea(frame);
            rules.DescribeArea(world);
            auto tail=rules.CommittedActions(world,events);
            Require(frame.insertedThisRound+tail.size()<=64,"ACTION_CHAIN_LIMIT");
            frame.insertedThisRound+=static_cast<unsigned>(tail.size());
            for (auto& item:tail) frame.allies.push_back(std::move(item));
        }
        if (frame.suspended) {
            const auto& req=world.mechanics.at("extraSelection");
            Require(!frame.allies.empty() || (FullTurn(frame) && world.battle.hand.empty()),"TURN_PLAY_REQUIRED");
            const int tail=req.value("tailSkill",0);
            if (tail) {
                Require(frame.insertedThisRound<64,"ACTION_CHAIN_LIMIT");
                ++frame.insertedThisRound;
                frame.allies.push_back({req.at("actor").get<std::string>(),tail,"",req.value("tailUltimate",false),
                    {{"origin","turnTail"},{"extraAction",true},{"autoTarget",true}}});
            }
        }
    }
        frame.phase = Phase::Allies;
        break;
    case Phase::Allies:
    case Phase::Enemies:
        Execute(frame, rules, events);
        break;
    case Phase::End:
        if (!frame.closing) {
            ResetLedger(world);
            rules.End(world, events);
            RecordDamage(frame,events,0,0);
            ReportKills(world,rules,events);
            Settle(frame, rules, events);
            if (CheckElimination(frame, events)) return;
            if (!world.reactions.empty()) {
                Require(frame.insertedThisRound+world.reactions.size()<=64,"ACTION_CHAIN_LIMIT");
                frame.allies.clear();
                for (auto& action:world.reactions) if (Present(world,action.actor,"")) {
                    action.payload["extraAction"]=true;
                    frame.allies.push_back(std::move(action));
                }
                world.reactions.clear();
                if (!frame.allies.empty()) {
                    frame.insertedThisRound+=static_cast<unsigned>(frame.allies.size());
                    frame.closing=true;
                    frame.cursor=0;
                    frame.phase=Phase::Allies;
                    return;
                }
            }
        }
        frame.closing=false;
        if (FullTurn(frame)) {
            auto& data=world.mechanics;
            auto& prior=*frame.suspended;
            world.battle.actPoint=prior.ap;
            frame.insertedThisRound=prior.inserted;
            for (const auto* key:{"ruleCounts","triggerCounts","cardLocks","choices","openingReplay"}) {
                data.erase(key);
                if (prior.scoped.contains(key)) data[key]=prior.scoped.at(key);
            }
            if (data.contains("choices")) {
                auto& choices=data.at("choices");
                for (auto it=choices.begin();it!=choices.end();)
                    if (!Present(world,it->at("owner").get<std::string>(),"ally")) it=choices.erase(it); else ++it;
            }
            world.reactions=std::move(frame.deferredReactions);
            events.push_back({{"type","turnResumed"},{"actor",data.at("extraSelection").at("actor")}});
            data.erase("extraSelection");
            data.erase("actionArea");
            world.actionCards.clear();
            frame.allies.clear();
            frame.cursor=0;
            frame.suspended.reset();
            rules.ResumeHand(world,events);
            frame.phase=Phase::Select;
            return;
        }
        Require(world.battle.round < INT_MAX, "ROUND_OVERFLOW");
        ++world.battle.round;
        world.actionCards.clear();
        world.mechanics.erase("actionArea");
        frame.allies.clear();
        frame.enemies.clear();
        frame.phase = Phase::Start;
        break;
    case Phase::Finished: break;
    }
}
}

void Rules::Reinforcements(World&,Events&) const {}

void Amount::Emit(Events& events) const
{
    Require((unattributed ? source.empty() && kind==Kind::Damage : !source.empty()) && !recipient.empty() && gross >= 0 && absorbed >= 0 &&
            excess >= 0 && absorbed <= gross && excess <= gross - absorbed, "INVALID_AMOUNT");
    events.push_back({{"type", kind == Kind::Damage ? "damage" : "healing"},
                      {"source", source}, {"recipient", recipient}, {"category", category},
                      {"gross", gross}, {"absorbed", absorbed}, {"excess", excess}});
    if (unattributed) events.back()["unattributed"]=true;
}

Draft PlanCards(World& world, const Json& operations, const CardRuleTable& cards,
                std::vector<std::string>* moxieGains)
{
    // Overlay live cost switches on validation only. Card instances never acquire a persistent exemption.
    auto projected=world.battle;
    if (world.mechanics.contains("timed")) for (const auto& mark:world.mechanics.at("timed")) {
        if (!mark.contains("featureTypes") || (mark.value("left",1)<=0 && mark.value("count",-1)<0)) continue;
        for (const auto& feature:mark.at("featureTypes")) {
            if (feature!="SkillNoUseActPoint" && feature!="BigSkillNoUseActPoint" && feature!="NotBigSkillNoUseActPoint") continue;
            for (auto& u:projected.entities) if (u.entityId==mark.at("target").get<std::string>())
                u.buffs["ap/"+feature.get<std::string>()]={{"featureTypes",Json::array({feature})}};
        }
    }
    auto checked = ValidateCardOpers(projected, cards, operations);
    if (!checked.ok)
    {
        const auto& issue = checked.errors.at(0);
        throw std::runtime_error(issue.code + " @ " + issue.path);
    }
    Draft result;
    if (moxieGains) *moxieGains = checked.mergeOwners;
    for (std::size_t i = 0; i < checked.resolved.size(); ++i)
    {
        const auto& op = checked.resolved[i];
        if (moxieGains && op.operType == enum_value::kCardOpMoveCard)
            moxieGains->push_back(op.belongToEntityId);
        if (op.operType == enum_value::kCardOpPlayCard)
        {
            const SkillRuleInfo* info = cards.Find(op.skillId);
            result.actions.push_back(
                {op.belongToEntityId, op.skillId, op.toId.value_or(""), info != nullptr && info->isBigSkill,
                 operations.at(i)});
            result.actions.back().selected=op.selected;
            result.actions.back().played=op.played;
            auto& payload=result.actions.back().payload;
            for (auto key:{"delegatedRitual","handPosition","sharedHit","areaDuration","areaCategories","sharedOptions"}) payload.erase(key);
            if (op.played && op.played->fromLeft) payload["handPosition"]={{"left",op.played->fromLeft},{"right",op.played->handCount+1-op.played->fromLeft},{"total",op.played->handCount}};
            result.actions.back().payload.erase("extraAction");
            result.actions.back().payload.erase("replayed");
            for (auto key:{"ignoreTaunt","immediateChoice","contractSource","waiveCost","targetGroup","contractFinish"}) result.actions.back().payload.erase(key);
            result.actions.back().payload.erase("autoTarget");
            result.actions.back().payload.erase("inspiration");
            if (op.inspiration>0 && world.mechanics.value("inspire",false))
                result.actions.back().payload["inspiration"]=op.inspiration;
        }
    }
    if (world.mechanics.contains("tuning"))
        result.tuningPower=tuning::Gain(world.mechanics.at("tuning"),static_cast<int>(result.actions.size()),
            static_cast<int>(checked.effectiveCost-checked.playCost),static_cast<int>(checked.mergeOwners.size()));
    world.battle.hand = std::move(checked.finalHand);
    world.battle.actPoint -= checked.effectiveCost;
    result.remaining = world.battle.actPoint;
    return result;
}

Session::Session(World initial, std::uint32_t seed)
{
    CheckRoster(initial);
    Require(!initial.battle.isFinish && initial.battle.round > 0 && !initial.battle.stageId.empty(), "INVALID_START");
    initial.random.seed(seed);
    frame_.world = std::move(initial);
}

Draft Session::Preview(const Rules& rules, const Json& operations) const
{
    Require(frame_.phase == Phase::Select, "WRONG_PHASE");
    auto work = frame_.world;
    auto draft = BuildDraft(work, rules, operations);
    draft.previewHand = BattleStateToJson(work.battle).at("hand");
    for (std::size_t i=0;i<draft.locked.size() && i<draft.previewHand.size();++i)
        if (draft.locked[i]) draft.previewHand.at(i)["unnamedLocked"]=true;
    return draft;
}

Result Session::Advance(const Rules& rules, std::uint64_t expectedRevision, const std::optional<Json>& operations)
{
    if (expectedRevision != frame_.revision) return {false, "STALE_REVISION", {}};
    try
    {
        auto work = frame_;
        Events events;
        if (operations && operations->is_array() && operations->size()==1 && operations->at(0).contains("tuning"))
        {
            Require(work.phase==Phase::Select && operations->at(0).size()==1,"INVALID_TUNING_PHASE");
            Require(!work.suspended || (FullTurn(work) && operations->at(0).at("tuning").contains("choice")),"TURN_ALREADY_ACTIVE");
            rules.Tune(work.world,operations->at(0).at("tuning"),events);
            auto& data=work.world.mechanics;
            if (data.contains("turnRequest")) {
                auto req=data.at("turnRequest");
                data.erase("turnRequest");
                const auto& prior=frame_.world;
                Require(work.allies.empty() && work.cursor==0 && !work.opening && !work.closing,"TURN_CONTEXT_BUSY");
                work.suspended=Frame::SavedSelection{prior.battle.hand,prior.battle.actPoint,prior.mechanics.value("tuning",Json())};
                work.deferredReactions=std::move(work.world.reactions);
                work.world.reactions.clear();
                req["independent"]=true;
                events.push_back({{"type","turnStarted"},{"request",req}});
                if (req.value("fullTurn",false)) {
                    const auto serial=data.value("extraTurnSerial",0)+1;
                    req["serial"]=serial;
                    data["extraTurnSerial"]=serial;
                    work.suspended->inserted=work.insertedThisRound;
                    for (const auto* key:{"ruleCounts","triggerCounts","cardLocks","choices","openingReplay"}) {
                        if (data.contains(key)) work.suspended->scoped[key]=std::move(data.at(key));
                        data.erase(key);
                    }
                    data["extraSelection"]=req;
                    work.phase=Phase::Start;
                    Events opening;
                    Step(work,rules,std::nullopt,opening);
                    events.insert(events.end(),opening.begin(),opening.end());
                } else {
                    data["extraSelection"]=req;
                    work.world.battle.actPoint=req.at("ap").get<int>();
                }
            }
            auto& queue=work.world.reactions;
            if (std::any_of(queue.begin(),queue.end(),[](const Action& a){return a.payload.value("immediateChoice",false);})) {
                Require(!work.world.mechanics.contains("extraSelection"),"NESTED_SELECTION");
                work.allies.clear();
                work.cursor=0;
                for (auto& a:queue) {
                    if (!a.payload.value("immediateChoice",false)) work.deferredReactions.push_back(std::move(a));
                    else if (Present(work.world,a.actor,"ally")) work.allies.push_back(std::move(a));
                }
                queue.clear();
                Require(!work.allies.empty() && work.insertedThisRound+work.allies.size()<=64,"INVALID_CHOICE_ACTION");
                work.insertedThisRound+=static_cast<unsigned>(work.allies.size());
                work.opening=work.resumeSelection=true;
                work.phase=Phase::Allies;
            }
        }
        else Step(work, rules, operations, events);
        if (work.phase==Phase::Allies || work.phase==Phase::Enemies) {
            PublishActionArea(work);
            rules.DescribeArea(work.world);
        }
        else if (work.world.mechanics.contains("actionArea"))
            work.world.mechanics["actionArea"]["pending"]=Json::array();
        CheckRoster(work.world);
        ++work.revision;
        frame_ = std::move(work);
        return {true, {}, std::move(events)};
    }
    catch (const std::exception& error)
    {
        return {false, error.what(), {}};
    }
}
}
