#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace re1999::battle
{
using Json = nlohmann::json;

// ---------------------------------------------------------------------------
// Client-side card front-end rules (original client 4.0.0 / 170 Lua evidence).
//
// This module reproduces ONLY the deterministic local logic that the original
// client performs while collecting card operations / checking playability /
// merging cards / deciding when to submit the round's operations. It is NOT a
// damage / AI / turn-result resolver: authoritative outcomes arrive from the
// server in round.fightStep[] and are applied by the client as an event replay.
//
// Every supported branch is annotated with the Lua source it mirrors; see
// work/battle-analysis/notes-client-card-rules.md for the evidence notes.
// ---------------------------------------------------------------------------

namespace enum_value
{
// FightEnum.CardType
constexpr int kCardTypeRougeSp = 1;
constexpr int kCardTypeUseActPoint = 5;
constexpr int kCardTypeSkill3 = 6;
// FightEnum.CardOpType
constexpr int kCardOpMoveCard = 1;
constexpr int kCardOpPlayCard = 2;
constexpr int kCardOpMoveUniversal = 3;
constexpr int kCardOpSimulateDissolve = -99;
constexpr int kCardOpRouge2Music = -100;
// FightEnum.EnchantedType
constexpr int kEnchantFrozen = 10001;
constexpr int kEnchantBlockade = 10005;
constexpr int kEnchantLorenz = 10010; // the only "no cost / no add ex-point / not combinable" enchant in 4.0.0
// FightCardExtraInfoData.ExtraKey
constexpr int kExtraNotMove = 4;
constexpr int kExtraNotUse = 5;
constexpr int kExtraNotUseActPoint = 8;
// FightEnum.UniversalCard1 / UniversalCard2
constexpr int kUniversalCard1 = 30000001;
constexpr int kUniversalCard2 = 30000002;
// FightEntityScene.MySideId / EnemySideId
constexpr const char* kMySideId = "0";
constexpr const char* kEnemySideId = "-99999";
// FightEnum.CardType.NONE
constexpr int kCardTypeNone = 0;
} // namespace enum_value

struct SkillRuleInfo
{
    int skillId = 0;
    int nextSkillId = 0;     // 0 = no next level (Lua nil)
    int skillLevel = 0;      // skills[].rank / lua_skill.skillRank (universal card target level checks)
    bool isBigSkill = false; // json_skill_effect.isBigSkill == 1
    int bigSkillPoint = 0;
    bool playable = false;   // group in {active_1, active_2, unique} (a hand-card skill)
    int targetLimit = 0;     // FightEnum.TargetLimit: 0 None / 1 EnemySide / 2 MySide
    std::string logicTarget; // lua_skill.logicTarget string
    bool hasBehavior60032 = false; // logicTarget=="1" skillGroup1/2 filter (not modelled)
    std::vector<int> variants;
    int effectTag = 0;
};

// Map skillId -> rule info built from a character definition's skills[].
class CardRuleTable
{
public:
    void Add(SkillRuleInfo info);
    [[nodiscard]] const SkillRuleInfo* Find(int skillId) const;
    [[nodiscard]] bool Empty() const noexcept;

private:
    std::map<int, SkillRuleInfo> skills_;
};

// A hand card as the original client models it in FightCardInfoData, reduced to
// the fields that the supported rule slice reads. All fields originate from the
// server round packet (beforeCards1/teamACards1, cardInfo...) or from local
// client events (CARDLEVELCHANGE etc.) -- never from damage formulas.
struct CardState
{
    std::string uid;             // owner entity id (server cardInfo.uid)
    int skillId = 0;             // server cardInfo.skillId
    int cardType = 0;            // server cardInfo.cardType (FightEnum.CardType)
    int energy = 0;              // server cardInfo.energy
    std::vector<int> enchants;   // FightEnum.EnchantedType ids
    std::vector<int> extraInfos; // FightCardExtraInfoData.ExtraKey ids
    bool unnamedLocked = false;  // cardData Unnamed jsonValue.lock (server cardInfo.cardDataes)
    bool tempCard = false;       // FightCardInfoData.tempCard (CHANGETOTEMPCARD / combine resets false)
    bool ignoreHandLimit = false;
    int stockRoot=0, fromLeft=0, handCount=0; // local provenance and selection snapshot
};

// Entity-state switches that the cost rules consult (original reads buff
// features). Inputs only: the engine never derives buffs by itself.
struct CostContext
{
    bool skillNoUseActPoint = false;       // BuffFeature.SkillNoUseActPoint
    bool bigSkillNoUseActPoint = false;    // BuffType_BigSkillNoUseActPoint (applies to big skills)
    bool notBigSkillNoUseActPoint = false; // BuffType_NotBigSkillNoUseActPoint (applies to small skills)
};

[[nodiscard]] bool IsUniversalCard(int skillId);
[[nodiscard]] bool IsSkill3(const CardState& card);
[[nodiscard]] bool IsSpecialCardById(const std::string& uid, int skillId);
[[nodiscard]] bool HasEnchant(const CardState& card, int enchantId);
[[nodiscard]] bool HasExtraInfo(const CardState& card, int key);

// FightCardDataHelper.moveActCost: universal cards cost 0, everything else 1.
[[nodiscard]] int MoveActCost(const CardState& card);

// FightCardDataHelper.playActCost. Like the Lua version, buff/branch flags are
// consulted in this order: special-card by side id -> NotUseActPoint extra ->
// SKILL3 -> Lorenz enchant -> SkillNoUseActPoint -> big/small buff switch.
[[nodiscard]] int PlayActCost(const CardState& card, const CardRuleTable& table, const CostContext& context);

// FightCardDataHelper.canCombineCard. `nextSkillId` in the table is the
// effective next level (lua_skill_next override if any, otherwise the entity
// skillGroup order, as produced by build_initial_content.py).
[[nodiscard]] bool CanCombineCards(const CardState& first, const CardState& second, const CardRuleTable& table);

// FightCardDataHelper.canCombineWithUniversal L234-284:
// universal card -> non-universal target; target is not SKILL3/special/Lorenz,
// has a next level, and its skillLevel satisfies UniversalCard1==1 or
// UniversalCard2 in {1,2}. Universal cards themselves never combine this way.
[[nodiscard]] bool CanCombineWithUniversalCard(const CardState& universal, const CardState& target,
                                               const CardRuleTable& table);

// FightCardModel.combineTwoCard with beCombineCardMO=target (universal path):
// the target survives, its skillId advances by one nextSkillId, energy is the
// sum of both cards. Rouge2/enchant merge details are not modelled (same
// limitation as CombineCards); effect 58 creates default cards with no extras.
void CombineUniversalIntoCard(CardState& target, const CardState& universal, const CardRuleTable& table);

// FightCardDataHelper.combineCard subset: upgrades target.skillId to its next
// level and adds the consumed card's energy. Renders using the card-level
// Rouge2 music note only; musicNote / enchant merge are NOT modelled (no such
// content in the initial scope; callers must not pass such cards).
// Precondition: CanCombineCards(target, consumed, table) is true.
void CombineCards(CardState& target, const CardState& consumed, const CardRuleTable& table);

// FightCardDataHelper.combineCardList: repeated adjacent-combine passes.
void CombineAdjacentCards(std::vector<CardState>& hand, const CardRuleTable& table,
                          std::vector<std::string>* mergeOwners = nullptr);

// FightCardDataHelper.canPlayCard / canMoveCard / allPlayCardCantUse.
// `index` is the 0-based position of `card` in the current hand (used only for
// the Blockade enchant: only the first or last card may be played).
[[nodiscard]] bool CanPlayCard(const CardState& card, std::size_t index, std::size_t handSize);
[[nodiscard]] bool CanMoveCard(const CardState& card);
[[nodiscard]] bool AllPlayCardsCantUse(const std::vector<CardState>& hand);

// Local operation record (FightOperationItemData). Wire-relevant fields are
// operType/param1/param2/param3/toId/cardParam1; the remaining fields are local
// metadata that FightRpc.insertOp does NOT send.
struct Operation
{
    int operType = 0;
    int param1 = 0; // always written by insertOp
    std::optional<int> param2;
    std::optional<int> param3;
    std::optional<std::string> toId;
    std::optional<std::string> cardParam1;
    // local-only (not serialized):
    int costActPoint = 0;
    int skillId = 0;
    std::string belongToEntityId;
    int inspiration = 0;
    std::optional<CardState> selected;
    std::optional<CardState> played; // Local snapshot, never read from wire.
};

// FightOperationItemData:moveCard / playCard (indices are 1-based, as in Lua).
[[nodiscard]] Operation MakeMoveCardOperation(int fromIndex, int toIndex, const CardState& card);
[[nodiscard]] Operation MakeMoveUniversalOperation(int fromIndex, int toIndex, const CardState& universal);
[[nodiscard]] Operation MakePlayCardOperation(int cardIndex, const std::string& toId, const CardState& card,
                                               const CardRuleTable& table, const CostContext& context);

// FightOperationDataMgr:isCardOpEnd (except the fieldMgr:isSeason2() override,
// which belongs to a special game mode and is not modelled).
// extraMoveAct < 0 means unlimited local moves (isUnlimitMoveCard).
[[nodiscard]] bool IsCardOpEnd(std::int64_t actPoint, std::int64_t extraMoveAct, const std::vector<Operation>& ops,
                               const std::vector<CardState>& handAfterLocalOps);

// FightRpc.buildBeginRoundOper + insertOp:
//  * SimulateDissolveCard (-99) is removed from the copied list;
//  * Rouge2Music (-100) is skipped;
//  * only operType, param1 (always) and toId/param2/param3/cardParam1 (when set)
//    are copied into the wire object.
[[nodiscard]] std::vector<Operation> BuildBeginRoundOperations(const std::vector<Operation>& localOps);
[[nodiscard]] Json SerializeOper(const Operation& op);
[[nodiscard]] Json SerializeOperList(const std::vector<Operation>& localOps);

// Reads skills[].id / nextSkillId / isBigSkill / bigSkillPoint from a character
// definition produced by app/tools/build_initial_content.py.
[[nodiscard]] CardRuleTable CardRuleTableFromCharacterJson(const Json& characterDefinition);

} // namespace re1999::battle
