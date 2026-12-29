#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "re1999/battle_session.hpp"

namespace re1999::battle::local
{
struct BattleStatisticsRow
{
    std::int64_t damageDealt = 0;
    std::int64_t damageTaken = 0;
    std::int64_t healingDone = 0;
    std::map<std::string, std::int64_t> damageDealtByCategory;
    std::int64_t damageDealtAbsorbed = 0;
    std::int64_t damageDealtExcess = 0;
    std::int64_t damageTakenAbsorbed = 0;
    std::int64_t damageTakenExcess = 0;
    std::int64_t healingDoneExcess = 0;
};

// Real-time statistics consumer for a single local match.
// It only consumes Events from successful Result submissions and deduplicates
// by (matchId, revision, event index). Amount.gross already includes absorbed
// and excess portions, so totals are accumulated from gross exactly once.
// Rows are keyed by entity/instance ID and survive death; Reset() starts a new
// match and clears all rows and deduplication state. Only explicitly registered
// rows are created; an event with an unregistered endpoint still updates the
// registered endpoint (e.g. an ally takedamage from an untracked enemy), but
// never creates a row for the untracked enemy.
class BattleStatistics
{
public:
    BattleStatistics() = default;
    explicit BattleStatistics(std::string matchId);

    void Reset(std::string matchId);
    void RegisterEntity(const std::string& entityId);
    void RegisterEntities(const std::vector<std::string>& entityIds);

    // Returns false for a failed Result or a mismatched matchId without
    // changing state. A valid same-match call returns true even when all of its
    // events are duplicates or non-statistics events.
    bool Apply(const std::string& matchId, std::uint64_t revision, const Result& result);

    [[nodiscard]] const std::string& MatchId() const noexcept { return matchId_; }
    [[nodiscard]] const std::map<std::string, BattleStatisticsRow>& Rows() const noexcept { return rows_; }
    [[nodiscard]] Json ToJson() const;

private:
    std::string matchId_;
    std::map<std::string, BattleStatisticsRow> rows_;
    std::set<std::tuple<std::string, std::uint64_t, std::size_t>> seen_;
};
}
