#include "re1999/battle_statistics.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>

namespace re1999::battle::local
{
namespace
{
void Require(bool ok, const char* code)
{
    if (!ok)
    {
        throw std::runtime_error(code);
    }
}

std::optional<std::int64_t> GetInt(const Json& object, const char* key)
{
    if (!object.is_object())
    {
        return std::nullopt;
    }
    const auto found = object.find(key);
    if (found == object.end() || !found->is_number_integer())
    {
        return std::nullopt;
    }
    try
    {
        return found->get<std::int64_t>();
    }
    catch (...)
    {
        return std::nullopt;
    }
}

struct PendingStat
{
    std::size_t index = 0;
    bool damage = true;
    std::string source;
    std::string recipient;
    std::string category;
    std::int64_t gross = 0;
    std::int64_t absorbed = 0;
    std::int64_t excess = 0;
    double lost = 0;
    bool selfLoss = false;
};
}

BattleStatistics::BattleStatistics(std::string matchId)
{
    Reset(std::move(matchId));
}

void BattleStatistics::Reset(std::string matchId)
{
    Require(!matchId.empty(), "MISSING_MATCH_ID");
    matchId_ = std::move(matchId);
    rows_.clear();
    seen_.clear();
}

void BattleStatistics::RegisterEntity(const std::string& entityId)
{
    Require(!entityId.empty(), "INVALID_ENTITY");
    (void)rows_[entityId];
}

void BattleStatistics::RegisterEntities(const std::vector<std::string>& entityIds)
{
    for (const std::string& entityId : entityIds)
    {
        RegisterEntity(entityId);
    }
}

bool BattleStatistics::Apply(const std::string& matchId, std::uint64_t revision, const Result& result)
{
    if (!result.ok || matchId.empty() || matchId != matchId_)
    {
        return false;
    }
    std::vector<PendingStat> pending;
    for (std::size_t index = 0; index < result.events.size(); ++index)
    {
        const auto key = std::make_tuple(matchId, revision, index);
        if (seen_.contains(key))
        {
            continue;
        }
        const Json& event = result.events[index];
        Require(event.is_object(), "INVALID_STAT_EVENT");
        const auto typeIt = event.find("type");
        Require(typeIt != event.end() && typeIt->is_string(), "INVALID_STAT_EVENT");
        const std::string type = typeIt->get<std::string>();
        if (type=="hpLoss" || type=="hpRedistributed")
        {
            const auto target=event.value("target","");
            const double loss=type=="hpLoss"?event.value("amount",-1.0):
                std::max(0.0,event.at("before").get<double>()-event.at("after").get<double>());
            Require(!target.empty() && loss>=0 && std::isfinite(loss),"INVALID_STAT_EVENT");
            pending.push_back({index,true,"",target,"",0,0,0,loss,true});
            continue;
        }
        if (type != "damage" && type != "healing")
        {
            continue;
        }
        const auto sourceIt = event.find("source");
        const auto recipientIt = event.find("recipient");
        const auto categoryIt = event.find("category");
        Require(sourceIt != event.end() && sourceIt->is_string() &&
                (!sourceIt->get<std::string>().empty() || (type=="damage" && event.value("unattributed",false))),
                "INVALID_STAT_EVENT");
        Require(recipientIt != event.end() && recipientIt->is_string() && !recipientIt->get<std::string>().empty(),
                "INVALID_STAT_EVENT");
        Require(categoryIt != event.end() && categoryIt->is_string(), "INVALID_STAT_EVENT");
        const auto gross = GetInt(event, "gross");
        const auto absorbed = GetInt(event, "absorbed");
        const auto excess = GetInt(event, "excess");
        Require(gross.has_value() && absorbed.has_value() && excess.has_value(), "INVALID_STAT_EVENT");
        Require(*gross >= 0 && *absorbed >= 0 && *excess >= 0 && *absorbed <= *gross &&
                    *excess <= *gross - *absorbed,
                "INVALID_STAT_EVENT");
        const double lost=event.value("rawLoss",static_cast<double>(*gross-*absorbed-*excess));
        Require(lost>=0 && std::isfinite(lost),"INVALID_STAT_EVENT");
        pending.push_back({index, type == "damage", sourceIt->get<std::string>(), recipientIt->get<std::string>(),
                           categoryIt->get<std::string>(), *gross, *absorbed, *excess,lost,false});
    }

    for (const PendingStat& item : pending)
    {
        seen_.insert(std::make_tuple(matchId, revision, item.index));
        const auto sourceIt = rows_.find(item.source);
        const auto recipientIt = rows_.find(item.recipient);
        if (item.damage)
        {
            const std::string category = item.category.empty() ? "unknown" : item.category;
            if (!item.selfLoss && sourceIt != rows_.end())
            {
                auto& sourceRow = sourceIt->second;
                sourceRow.damageDealt += item.gross;
                sourceRow.damageDealtByCategory[category] += item.gross;
                sourceRow.damageDealtAbsorbed += item.absorbed;
                sourceRow.damageDealtExcess += item.excess;
            }
            if (recipientIt != rows_.end())
            {
                auto& recipientRow = recipientIt->second;
                recipientRow.damageTaken += item.lost;
                recipientRow.damageTakenAbsorbed += item.absorbed;
                recipientRow.damageTakenExcess += item.excess;
            }
        }
        else if (sourceIt != rows_.end())
        {
            auto& sourceRow = sourceIt->second;
            sourceRow.healingDone += item.gross;
            sourceRow.healingDoneExcess += item.excess;
        }
    }
    return true;
}

Json BattleStatistics::ToJson() const
{
    Json rows = Json::array();
    for (const auto& [entityId, row] : rows_)
    {
        Json categories = Json::array();
        for (const auto& [category, gross] : row.damageDealtByCategory)
        {
            categories.push_back({{"category", category}, {"gross", gross}});
        }
        rows.push_back({{"entityId", entityId},
                        {"damageDealt", row.damageDealt},
                        {"damageTaken", row.damageTaken},
                        {"healingDone", row.healingDone},
                        {"damageDealtByCategory", std::move(categories)},
                        {"damageDealtAbsorbed", row.damageDealtAbsorbed},
                        {"damageDealtExcess", row.damageDealtExcess},
                        {"damageTakenAbsorbed", row.damageTakenAbsorbed},
                        {"damageTakenExcess", row.damageTakenExcess},
                        {"healingDoneExcess", row.healingDoneExcess}});
    }
    return Json{{"matchId", matchId_}, {"rows", std::move(rows)}};
}
}
