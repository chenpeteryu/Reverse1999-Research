#include "re1999/round_request.hpp"
#include <string_view>

namespace re1999::battle
{
std::optional<RequestError> PendingRound::Submit(const Json& message, const Json& preview,
                                                 const BattleRuntime& state, const CardRuleTable& rules)
{
    if (state.stageId.empty() || !message.contains("stageId") || message.at("stageId") != state.stageId)
        return RequestError{"ROUND_REQUEST_STAGE_MISMATCH", "stageId must match the current battle"};
    if (!message.contains("round") || !message.at("round").is_number_integer() || message.at("round") != state.round)
        return RequestError{"ROUND_REQUEST_ROUND_MISMATCH", "round must match the current battle"};
    if (HasRequest())
        return RequestError{"ROUND_REQUEST_DUPLICATE", "a request is already pending"};
    if (!message.contains("opers") || !message.at("opers").is_array())
        return RequestError{"ROUND_REQUEST_BAD", "opers array required"};

    Json opers = Json::array();
    for (const auto& item : message.at("opers"))
    {
        if (!item.is_object()) return RequestError{"ROUND_REQUEST_BAD", "operation must be an object"};
        // Keep malformed values visible to validation. Never turn a bad target into automatic targeting.
        Json op = Json::object();
        for (const char* key : {"operType", "param1", "param2", "param3", "toId", "cardParam1"})
        {
            if (!item.contains(key)) continue;
            const auto& value = item.at(key);
            if (value.is_null() || (std::string_view(key) == "toId" && value == ""))
                return RequestError{"ROUND_REQUEST_BAD", std::string("invalid field: ") + key};
            op[key] = value;
        }
        opers.push_back(std::move(op));
    }
    const auto checked = ValidateCardOpers(state, rules, opers);
    if (!checked.ok)
    {
        const auto& issue = checked.errors.at(0);
        return RequestError{"ROUND_REQUEST_CARD_RULE_VIOLATION", issue.code + " @ " + issue.path + ": " + issue.message};
    }
    Json party = Json::array();
    if (preview.contains("party") && preview.at("party").is_array())
        for (const auto& actor : preview.at("party"))
            if (actor.contains("characterId") && actor.at("characterId").is_string())
                party.push_back(actor.at("characterId"));

    request_ = {{"format", "re1999-battle-round-request"}, {"schemaVersion", "1.0"},
                {"stageId", state.stageId}, {"round", state.round}, {"party", std::move(party)},
                {"opers", std::move(opers)}, {"devicesOpers", Json::array()}};
    return std::nullopt;
}

} // namespace re1999::battle
