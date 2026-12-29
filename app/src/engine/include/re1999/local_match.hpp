#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "re1999/battle_session.hpp"
#include "re1999/battle_statistics.hpp"

namespace re1999::battle::local
{
// One owner for one local match. It binds the serial Session to the
// post-commit statistics consumer so both always observe the same committed
// events and revision; the host can forward preview/advance requests directly.
class LocalMatch
{
public:
    LocalMatch(std::string matchId, World initial, std::uint32_t seed);

    [[nodiscard]] const std::string& MatchId() const noexcept { return matchId_; }
    [[nodiscard]] const Frame& State() const noexcept { return session_.State(); }
    [[nodiscard]] const BattleStatistics& Statistics() const noexcept { return statistics_; }

    [[nodiscard]] Draft Preview(const Rules& rules, const Json& operations) const;

    // Rejects messages for another match without touching session/statistics.
    // A successful Advance consumes its committed events into statistics using
    // the post-commit Session revision as the deduplication key.
    [[nodiscard]] Result Advance(const Rules& rules, const std::string& matchId,
                                 std::uint64_t expectedRevision,
                                 const std::optional<Json>& operations = std::nullopt);

    // Host/UI projection: local phase/revision/plans/statistics plus the
    // BattleState projection of the current world. Not a RoundPacket protocol
    // message and not persisted by the replay engine.
    [[nodiscard]] Json ToJson() const;

    // Serialized by the caller. The host authenticates the match; clients supply only intents.
    [[nodiscard]] Json Handle(const Rules& rules, const Json& request);

private:
    std::string matchId_;
    Session session_;
    BattleStatistics statistics_;
};
}
