#pragma once
#include "re1999/battle_replay.hpp"
#include <random>
#include <functional>

namespace re1999::battle::local
{
enum class Phase { Start, Select, Allies, Enemies, End, Finished };

struct Action
{
    std::string actor;
    std::int64_t skill = 0;
    std::string target; // empty for untargeted actions
    bool ultimate = false;
    Json payload = Json::object();
    std::optional<CardState> selected;
    std::optional<CardState> played;
};

struct Draft
{
    std::vector<Action> actions;
    std::int64_t remaining = 0;
    bool canSubmit = true;
    int tuningPower = -1;
    std::vector<bool> locked;
    Json previewHand = Json::array();
    std::vector<Json> selectionEvents;
};

struct World
{
    BattleRuntime battle;
    int allyCapacity = 0;
    int enemyCapacity = 0;
    int limit = 0; // effective limit supplied by stage/rule adapter
    bool initialized = false;
    Json mechanics = Json::object(); // mutable extension data must live here, not in callbacks
    std::mt19937 random;
    std::vector<CardState> nextHand;
    std::vector<std::optional<CardState>> actionCards;
    std::vector<Action> reactions;
};

// Composition boundary: stage, party and monster adapters supply World, never raw files here.
[[nodiscard]] Draft PlanCards(World&, const Json& operations, const CardRuleTable&,
                              std::vector<std::string>* moxieGains = nullptr);

struct Frame
{
    World world;
    Phase phase = Phase::Start;
    std::vector<Action> allies;
    std::vector<Action> enemies;
    std::size_t cursor = 0;
    std::size_t segment = 0;
    std::uint64_t revision = 0;
    std::string reason;
    unsigned insertedThisRound = 0;
    bool pendingFollowUps = false;
    bool opening = false;
    bool resumeSelection = false;
    struct SavedSelection {
        std::vector<CardState> hand;
        std::int64_t ap;
        Json tuning;
        Json scoped=Json::object();
        unsigned inserted=0;
    };
    std::optional<SavedSelection> suspended;
    std::vector<Action> deferredReactions;
    bool closing = false;
    Json cardStartHp=Json::object();
};

using Events = std::vector<Json>;

// One amount per resolved hit. gross includes absorbed and excess; never add them again.
// source is the applier for periodic effects, the struck defender for reflection.
struct Amount
{
    enum class Kind { Damage, Healing };
    Kind kind;
    std::string source;
    std::string recipient;
    std::string category;
    std::int64_t gross;
    std::int64_t absorbed = 0;
    std::int64_t excess = 0;
    bool unattributed=false;
    void Emit(Events&) const;
};

// Post-defense, pre-rate damage. No implicit caster, attack or critical roll.
struct IndependentHit
{
    std::string target;
    std::string category;
    double baseDamage=0;
    double rate=1;
    std::int64_t skill=0;
    std::string source; // optional attribution
};

// Callbacks are transactional. Throw std::runtime_error for unresolved mechanics.
// Never publish side effects here: consume committed events from Result instead.
struct Rules
{
    virtual ~Rules() = default;
    virtual void IndependentDamage(World&,Events&,const IndependentHit&) const {
        throw std::runtime_error("UNSUPPORTED_INDEPENDENT_DAMAGE");
    }
    // Initialization is part of the first transactional step, before round ticks.
    void Initialize(World& world,Events& events) const
    {
        if (world.initialized) return;
        InitializeBattle(world,events);
        world.initialized=true;
    }
    virtual void InitializeBattle(World&, Events&) const {}
    virtual void Reinforcements(World&, Events&) const;
    virtual void Begin(World&, Events&) const = 0;
    virtual void StartRound(World& w,Events& e,const std::function<bool()>&) const { Begin(w,e); }
    virtual void ResumeHand(World&,Events&) const {}
    virtual void DescribeArea(World&) const {}
    virtual std::vector<Action> CommittedActions(World&,Events&) const { return {}; }
    virtual void BeforeAction(World&,const Action&,Events&) const {}
    virtual void Depart(World&,EntityRuntime&,Events&) const {}
    virtual void Killed(World&,const std::string&,const std::string&,std::int64_t,Events&) const {}
    virtual std::vector<Action> EnemyChoices(const World&, const std::vector<Action>& planned) const = 0;
    virtual void Tune(World&,const Json&,Events&) const { throw std::runtime_error("NO_TUNING"); }
    virtual Draft Plan(World&, const Json& operations) const = 0;
    virtual bool Controlled(const World&, const Action&) const = 0;
    virtual std::optional<bool> ShowTotal(const Action&) const { return false; }
    virtual bool RequiresTarget(const Action&) const { return false; }
    virtual bool RandomTarget(const Action&) const { return false; }
    virtual std::vector<std::string> Targets(const World&, const Action&) const = 0;
    // Resolve one interruptible unit including its reactions. True ends this action.
    virtual bool Resolve(World&, const Action&, std::size_t segment, Events&) const = 0;
    // Native providers only. No UI-supplied action or mid-segment interruption.
    virtual std::vector<Action> FollowUps(const World&, const Action&, bool /*ally*/) const { return {}; }
    virtual void AfterAllies(World&, Events&) const {}
    virtual void AfterEnemies(World&, Events&) const {}
    virtual void End(World&, Events&) const = 0;
};

struct Result
{
    bool ok = false;
    std::string error;
    Events events;
};

// One owner per match. The host supplies a normalized roster (normal/sub in reserve order).
class Session
{
public:
    Session(World initial, std::uint32_t seed);
    const Frame& State() const { return frame_; }
    [[nodiscard]] Draft Preview(const Rules&, const Json& operations) const;
    // Supply operations only during Select. Advance once per animation acknowledgement.
    [[nodiscard]] Result Advance(const Rules&, std::uint64_t expectedRevision,
                                 const std::optional<Json>& operations = std::nullopt);

private:
    Frame frame_;
};
}
