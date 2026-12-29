#pragma once
#include "re1999/battle_replay.hpp"

namespace re1999::battle
{
struct RequestError
{
    std::string code;
    std::string message;
};

// Owned by the host under battleMutex_. Only successful transitions reset a pending intent.
class PendingRound
{
public:
    [[nodiscard]] std::optional<RequestError> Submit(const Json& message, const Json& preview,
                                                    const BattleRuntime& state, const CardRuleTable& rules);
    bool HasRequest() const { return !request_.empty(); }
    const Json& Request() const { return request_; }
    void Reset() { request_ = Json::object(); }

private:
    Json request_ = Json::object();
};
}
