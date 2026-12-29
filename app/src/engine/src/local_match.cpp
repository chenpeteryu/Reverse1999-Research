#include "re1999/local_match.hpp"

#include <stdexcept>
#include <utility>

namespace re1999::battle::local
{
namespace
{
const char* PhaseName(Phase phase)
{
    switch (phase)
    {
    case Phase::Start: return "start";
    case Phase::Select: return "select";
    case Phase::Allies: return "allies";
    case Phase::Enemies: return "enemies";
    case Phase::End: return "end";
    case Phase::Finished: return "finished";
    }
    return "unknown";
}

Json ActionToJson(const Action& action)
{
    return Json{{"actor", action.actor},
                {"skill", action.skill},
                {"target", action.target},
                {"ultimate", action.ultimate},
                {"payload", action.payload}};
}
}

LocalMatch::LocalMatch(std::string matchId, World initial, std::uint32_t seed)
    : matchId_(std::move(matchId)),
      session_(std::move(initial), seed),
      statistics_(matchId_)
{
    if (matchId_.empty())
    {
        throw std::runtime_error("MISSING_MATCH_ID");
    }
    for (const EntityRuntime& unit : session_.State().world.battle.entities)
    {
        // Statistics present only the player's side. Enemy events may still
        // contribute to an ally's damageTaken, but enemies never get rows.
        if (unit.team == "ally")
        {
            statistics_.RegisterEntity(unit.entityId);
        }
    }
}

Draft LocalMatch::Preview(const Rules& rules, const Json& operations) const
{
    return session_.Preview(rules, operations);
}

Result LocalMatch::Advance(const Rules& rules, const std::string& matchId,
                           std::uint64_t expectedRevision,
                           const std::optional<Json>& operations)
{
    if (matchId.empty() || matchId != matchId_)
    {
        return {false, "MATCH_MISMATCH", {}};
    }
    if (expectedRevision != session_.State().revision)
        return {false, "STALE_REVISION", {}};
    try
    {
        // Publish neither side until the event consumer has accepted this step.
        auto next = session_;
        Result result = next.Advance(rules, expectedRevision, operations);
        if (!result.ok) return result;
        auto totals = statistics_;
        if (!totals.Apply(matchId_, next.State().revision, result))
            return {false, "STATISTICS_REJECTED", {}};
        session_ = std::move(next);
        statistics_ = std::move(totals);
        return result;
    }
    catch (const std::exception& error)
    {
        return {false, error.what(), {}};
    }
}

Json LocalMatch::Handle(const Rules& rules, const Json& request)
{
    const auto reply = [&](bool ok, const std::string& error, const Events& events) {
        return Json{{"type", "local_result"}, {"protocol", 1}, {"ok", ok}, {"error", error},
                    {"state", ToJson()}, {"events", events}};
    };
    if (!request.contains("matchId") || request.at("matchId") != matchId_)
        return Json{{"type", "local_result"}, {"protocol", 1}, {"ok", false},
                    {"error", "MATCH_MISMATCH"}, {"state", nullptr}, {"events", Json::array()}};
    if (!request.contains("protocol") || !request.at("protocol").is_number_integer() ||
        request.at("protocol") != 1 || !request.contains("type") || !request.at("type").is_string())
        return reply(false, "INVALID_REQUEST", {});
    const auto type = request.at("type").get<std::string>();
    if (type == "local_state") return reply(true, "", {});
    if (!request.contains("revision") || !request.at("revision").is_number_integer() ||
        request.at("revision") != State().revision)
        return reply(false, "STALE_REVISION", {});
    const bool preview = type == "local_preview";
    const bool submit = type == "local_submit";
    if (!preview && !submit && type != "local_step") return reply(false, "INVALID_REQUEST", {});
    if ((preview || submit) != request.contains("opers") ||
        (request.contains("opers") && !request.at("opers").is_array()))
        return reply(false, "INVALID_OPERATIONS", {});
    if (preview)
    {
        try
        {
            const auto draft = Preview(rules, request.at("opers"));
            auto result = reply(true, "", {});
            Json actions = Json::array();
            for (const auto& action : draft.actions) actions.push_back(ActionToJson(action));
            result["draft"] = {{"remaining", draft.remaining}, {"canSubmit", draft.canSubmit}, {"actions", std::move(actions)}};
            return result;
        }
        catch (const std::exception& error)
        {
            return reply(false, error.what(), {});
        }
    }
    const auto result = Advance(rules, matchId_, State().revision,
                                submit ? std::optional<Json>(request.at("opers")) : std::nullopt);
    return reply(result.ok, result.error, result.events);
}

Json LocalMatch::ToJson() const
{
    const Frame& frame = session_.State();
    Json allies = Json::array();
    for (const Action& action : frame.allies)
    {
        allies.push_back(ActionToJson(action));
    }
    Json enemies = Json::array();
    for (const Action& action : frame.enemies)
    {
        enemies.push_back(ActionToJson(action));
    }
    return Json{{"format", "re1999-local-match-state"},
                {"schemaVersion", "1.0"},
                {"matchId", matchId_},
                {"phase", PhaseName(frame.phase)},
                {"revision", frame.revision},
                {"reason", frame.reason},
                {"limit", frame.world.limit},
                {"allyCapacity", frame.world.allyCapacity},
                {"enemyCapacity", frame.world.enemyCapacity},
                {"cursor", frame.cursor},
                {"segment", frame.segment},
                {"allies", std::move(allies)},
                {"enemies", std::move(enemies)},
                {"mechanics", frame.world.mechanics},
                {"statistics", statistics_.ToJson()},
                {"battle", BattleStateToJson(frame.world.battle)}};
}
}
