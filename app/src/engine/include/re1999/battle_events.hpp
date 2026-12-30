#pragma once
#include "re1999/battle_statistics.hpp"
#include <map>
#include <stdexcept>

namespace re1999::battle::local
{
// Reducers write only their private value. LocalMatch commits the entire copy
// together with Session; no callbacks into the UI during speculative execution.
struct EventBatch
{
    const std::string& match;
    const Frame& frame;
    const Result& result;
};

class EventBus
{
public:
    using Reducer = void (*)(Json&, const EventBatch&);
    EventBus(const std::string& match, const World& initial, bool collect)
        : statistics_(match), collect_(collect)
    {
        if (collect_) for (const auto& unit : initial.battle.entities)
            if (unit.team == "ally") statistics_.RegisterEntity(unit.entityId);
    }

    void Subscribe(const std::string& key, Reducer fn)
    {
        if (revision_ || key.empty() || !fn || !reducers_.emplace(key,fn).second)
            throw std::invalid_argument("INVALID_SUBSCRIPTION");
    }

    void Consume(const EventBatch& batch)
    {
        if (!batch.result.ok || batch.frame.revision != revision_+1)
            throw std::runtime_error("INVALID_EVENT_REVISION");
        if (collect_ && !statistics_.Apply(batch.match,batch.frame.revision,batch.result))
            throw std::runtime_error("STATISTICS_REJECTED");
        for (auto& [key,fn] : reducers_) fn(values_[key],batch);
        revision_=batch.frame.revision;
    }

    const Json& Values() const { return values_; }
    const BattleStatistics& Statistics() const noexcept { return statistics_; }
private:
    BattleStatistics statistics_;
    bool collect_;
    std::uint64_t revision_=0;
    std::map<std::string,Reducer> reducers_;
    Json values_=Json::object();
};
}
