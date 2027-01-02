#include "re1999/battle_rules.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace re1999::battle
{
namespace
{
bool Contains(const std::vector<int>& values, int wanted)
{
    return std::find(values.begin(), values.end(), wanted) != values.end();
}

// FightCardDataHelper.NotCombineEnchantsList == { FightEnum.EnchantedType.Lorenz }.
bool HadNotCombineEnchant(const CardState& card)
{
    return Contains(card.enchants, enum_value::kEnchantLorenz);
}
} // namespace

void CardRuleTable::Add(SkillRuleInfo info)
{
    const int id = info.skillId;
    skills_[id] = std::move(info);
}

const SkillRuleInfo* CardRuleTable::Find(int skillId) const
{
    const auto found = skills_.find(skillId);
    return found == skills_.end() ? nullptr : &found->second;
}

bool CardRuleTable::Empty() const noexcept
{
    return skills_.empty();
}

bool IsUniversalCard(int skillId)
{
    // FightEnum.UniversalCard = { [30000001] = ..., [30000002] = ... }
    return skillId == enum_value::kUniversalCard1 || skillId == enum_value::kUniversalCard2;
}

bool IsSkill3(const CardState& card)
{
    // FightCardDataHelper.isSkill3
    return card.cardType == enum_value::kCardTypeSkill3;
}

bool IsSpecialCardById(const std::string& uid, int skillId)
{
    // FightCardDataHelper.isSpecialCardById: MySide/EnemySide id and not universal.
    if (IsUniversalCard(skillId))
    {
        return false;
    }
    return uid == enum_value::kMySideId || uid == enum_value::kEnemySideId;
}

bool HasEnchant(const CardState& card, int enchantId)
{
    return Contains(card.enchants, enchantId);
}

bool HasExtraInfo(const CardState& card, int key)
{
    return Contains(card.extraInfos, key);
}

int MoveActCost(const CardState& card)
{
    // FightCardDataHelper.moveActCost
    return IsUniversalCard(card.skillId) ? 0 : 1;
}

int PlayActCost(const CardState& card, const CardRuleTable& table, const CostContext& context)
{
    // FightCardDataHelper.playActCost
    int costPoint = 1;

    // isSpecialCardById -> ROUGE_SP / USE_ACT_POINT cost 1, all other side cards 0.
    if (IsSpecialCardById(card.uid, card.skillId))
    {
        if (card.cardType == enum_value::kCardTypeRougeSp || card.cardType == enum_value::kCardTypeUseActPoint)
        {
            return 1;
        }
        return 0;
    }
    if (HasExtraInfo(card, enum_value::kExtraNotUseActPoint))
    {
        return 0;
    }
    if (IsSkill3(card))
    {
        return 0;
    }
    if (HadNotCombineEnchant(card))
    {
        // hadNotCostPointEnchant: NotCostPointEnchantsList == { Lorenz }
        return 0;
    }
    if (context.skillNoUseActPoint)
    {
        costPoint = 0;
    }

    const SkillRuleInfo* info = table.Find(card.skillId);
    if (info != nullptr)
    {
        // checkIsBigSkillCostActPoint / checkIsSmallSkillCostActPoint. When the
        // skill config is missing, the Lua helpers return true (cost unchanged),
        // so the buff switch is only consulted when the skill row exists.
        if (info->isBigSkill)
        {
            if (context.bigSkillNoUseActPoint)
            {
                costPoint = 0;
            }
        }
        else if (context.notBigSkillNoUseActPoint)
        {
            costPoint = 0;
        }
    }
    return costPoint;
}

bool CanCombineCards(const CardState& first, const CardState& second, const CardRuleTable& table)
{
    // FightCardDataHelper.canCombineCard
    if (first.skillId != second.skillId)
    {
        return false;
    }
    if (IsUniversalCard(first.skillId) || IsUniversalCard(second.skillId))
    {
        return false;
    }
    if (IsSpecialCardById(first.uid, first.skillId) || IsSpecialCardById(second.uid, second.skillId))
    {
        return false;
    }
    if (first.uid != second.uid)
    {
        return false;
    }
    if (HadNotCombineEnchant(first) || HadNotCombineEnchant(second))
    {
        return false;
    }

    const SkillRuleInfo* config1 = table.Find(first.skillId);
    const SkillRuleInfo* config2 = table.Find(second.skillId);
    if (config1 == nullptr || config2 == nullptr)
    {
        return false;
    }
    if (!IsSkill3(first) && !IsSkill3(second) && (config1->isBigSkill || config2->isBigSkill))
    {
        return false;
    }
    // Effective next id: lua_skill_next override if any, otherwise the entity's
    // skill group order (both folded into nextSkillId by the content tool).
    return config1->nextSkillId != 0;
}

bool CanCombineWithUniversalCard(const CardState& universal, const CardState& target, const CardRuleTable& table)
{
    // FightCardDataHelper.canCombineWithUniversal (L234-284). The caller's
    // universal must be one of the two synthetic ids; targets are checked in
    // the same order as the original.
    if (!IsUniversalCard(universal.skillId) || IsUniversalCard(target.skillId))
    {
        return false;
    }
    if (IsSkill3(target))
    {
        return false;
    }
    if (IsSpecialCardById(target.uid, target.skillId))
    {
        return false;
    }
    if (HadNotCombineEnchant(target))
    {
        return false;
    }
    const SkillRuleInfo* info = table.Find(target.skillId);
    if (info == nullptr)
    {
        return false;
    }
    if (universal.skillId == enum_value::kUniversalCard1)
    {
        if (info->skillLevel != 1)
        {
            return false;
        }
    }
    else if (universal.skillId == enum_value::kUniversalCard2)
    {
        if (info->skillLevel != 1 && info->skillLevel != 2)
        {
            return false;
        }
    }
    else
    {
        return false;
    }
    return info->nextSkillId != 0;
}

void CombineUniversalIntoCard(CardState& target, const CardState& universal, const CardRuleTable& table)
{
    if (!CanCombineWithUniversalCard(universal, target, table))
    {
        throw std::invalid_argument("CombineUniversalIntoCard: universal cannot combine with target");
    }
    const SkillRuleInfo* info = table.Find(target.skillId);
    if (info == nullptr || info->nextSkillId == 0)
    {
        throw std::invalid_argument("CombineUniversalIntoCard: target has no next level");
    }
    // FightCardModel.combineTwoCard: afterCombine = target clone; skillId =
    // getCombineSkillId(...)=nextSkillId; energy = universal.energy + target.energy.
    target.skillId = info->nextSkillId;
    target.energy += universal.energy;
    target.tempCard = false;
}

void CombineCards(CardState& target, const CardState& consumed, const CardRuleTable& table)
{
    if (IsUniversalCard(target.skillId))
    {
        // FightCardDataHelper.combineCard swaps universal cards so that the
        // surviving card (cardInfo1) is never universal; callers of this subset
        // must pass the non-universal survivor explicitly.
        throw std::invalid_argument("CombineCards: target must not be a universal card");
    }
    const SkillRuleInfo* info = table.Find(target.skillId);
    if (info == nullptr || info->nextSkillId == 0)
    {
        throw std::invalid_argument("CombineCards: card has no next level");
    }
    // cardInfo1.skillId = getSkillNextLvId(...); tempCard=false; energy += energy.
    if (!target.stockRoot) target.stockRoot=consumed.stockRoot;
    target.skillId = info->nextSkillId;
    target.energy += consumed.energy;
    target.tempCard = false;
    // Not modelled (no such content in scope): Rouge2 musicNote merge,
    // enchantsAfterCombine, table.remove (done by the caller/loop).
}

void CombineAdjacentCards(std::vector<CardState>& hand, const CardRuleTable& table,
                          std::vector<std::string>* mergeOwners)
{
    // FightCardDataHelper.combineCardList (1-based Lua indices mapped to 0-based).
    if (hand.size() < 2)
    {
        return;
    }
    std::size_t index = 0;
    for (;;)
    {
        bool combined = false;
        for (;;)
        {
            if (index + 1 < hand.size() && CanCombineCards(hand[index], hand[index + 1], table))
            {
                CardState removed = std::move(hand[index + 1]);
                hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(index + 1));
                if (mergeOwners) mergeOwners->push_back(hand[index].uid);
                CombineCards(hand[index], removed, table);
                combined = true;
            }
            else
            {
                ++index;
            }
            if (index + 1 >= hand.size())
            {
                break;
            }
        }
        if (!combined)
        {
            break;
        }
        index = 0;
    }
}

bool CanPlayCard(const CardState& card, std::size_t index, std::size_t handSize)
{
    // FightCardDataHelper.canPlayCard
    if (HasExtraInfo(card, enum_value::kExtraNotUse))
    {
        return false;
    }
    if (HasEnchant(card, enum_value::kEnchantFrozen))
    {
        return false;
    }
    if (HasEnchant(card, enum_value::kEnchantBlockade))
    {
        const bool isFirst = index == 0;
        const bool isLast = handSize > 0 && index + 1 == handSize;
        if (!isFirst && !isLast)
        {
            return false;
        }
    }
    if (card.unnamedLocked)
    {
        // hasUnnamedLockState: cardData(K_Unnamed).jsonValue.lock
        return false;
    }
    return true;
}

bool CanMoveCard(const CardState& card)
{
    // FightCardDataHelper.canMoveCard
    if (HasExtraInfo(card, enum_value::kExtraNotMove))
    {
        return false;
    }
    if (IsSpecialCardById(card.uid, card.skillId))
    {
        return false;
    }
    if (HasEnchant(card, enum_value::kEnchantFrozen))
    {
        return false;
    }
    if (IsSkill3(card))
    {
        return false;
    }
    return true;
}

bool AllPlayCardsCantUse(const std::vector<CardState>& hand)
{
    // FightCardDataHelper.allPlayCardCantUse
    for (std::size_t index = 0; index < hand.size(); ++index)
    {
        if (CanPlayCard(hand[index], index, hand.size()))
        {
            return false;
        }
    }
    return true;
}

Operation MakeMoveCardOperation(int fromIndex, int toIndex, const CardState& card)
{
    // FightOperationItemData:moveCard
    Operation op;
    op.operType = enum_value::kCardOpMoveCard;
    op.param1 = fromIndex;
    op.param2 = toIndex;
    op.costActPoint = MoveActCost(card);
    op.skillId = card.skillId;
    op.belongToEntityId = card.uid;
    return op;
}

Operation MakeMoveUniversalOperation(int fromIndex, int toIndex, const CardState& universal)
{
    // FightOperationItemData:moveUniversalCard: operType=3, param1=from,
    // param2=to, costActPoint=moveActCost(universal)=0; no toId/param3/
    // cardParam1 is present on the wire.
    Operation op;
    op.operType = enum_value::kCardOpMoveUniversal;
    op.param1 = fromIndex;
    op.param2 = toIndex;
    op.costActPoint = MoveActCost(universal);
    op.skillId = universal.skillId;
    op.belongToEntityId = universal.uid;
    return op;
}

Operation MakePlayCardOperation(int cardIndex, const std::string& toId, const CardState& card,
                                const CardRuleTable& table, const CostContext& context)
{
    // FightOperationItemData:playCard (param2/param3/cardParam1 are optional and
    // omitted for the plain play-card path modelled here).
    Operation op;
    op.operType = enum_value::kCardOpPlayCard;
    op.param1 = cardIndex;
    op.toId = toId;
    op.played=card;
    op.costActPoint = PlayActCost(card, table, context);
    op.skillId = card.skillId;
    op.belongToEntityId = card.uid;
    return op;
}

bool IsCardOpEnd(std::int64_t actPoint, std::int64_t extraMoveAct, const std::vector<Operation>& ops,
                 const std::vector<CardState>& handAfterLocalOps)
{
    // FightOperationDataMgr:isCardOpEnd. The fieldMgr:isSeason2() special mode
    // (canUsePoint = 1; any op ends the phase, and one op per round) is not
    // modelled; all normal-mode branches are.
    if (handAfterLocalOps.empty())
    {
        return true;
    }

    std::int64_t costActPoint = 0;
    std::int64_t moveCount = 0;
    const bool unlimitedMove = extraMoveAct == -1; // isUnlimitMoveCard()
    for (const Operation& op : ops)
    {
        if (op.operType == enum_value::kCardOpPlayCard)
        {
            costActPoint += op.costActPoint;
        }
        else if (op.operType == enum_value::kCardOpMoveCard)
        {
            ++moveCount;
            if (!unlimitedMove && extraMoveAct < moveCount)
            {
                costActPoint += op.costActPoint;
            }
        }
    }

    if (actPoint <= costActPoint)
    {
        return true;
    }
    if (AllPlayCardsCantUse(handAfterLocalOps))
    {
        return true;
    }
    return false;
}

std::vector<Operation> BuildBeginRoundOperations(const std::vector<Operation>& localOps)
{
    // buildBeginRoundOper removes SimulateDissolveCard (-99); insertOp skips
    // Rouge2Music (-100). The relative order of the remaining ops is preserved.
    std::vector<Operation> result;
    result.reserve(localOps.size());
    for (const Operation& op : localOps)
    {
        if (op.operType == enum_value::kCardOpSimulateDissolve || op.operType == enum_value::kCardOpRouge2Music)
        {
            continue;
        }
        result.push_back(op);
    }
    return result;
}

Json SerializeOper(const Operation& op)
{
    // FightRpc.insertOp: always writes operType and param1; writes toId / param2 /
    // param3 / cardParam1 only when present. Local-only metadata is not sent.
    Json wire = Json::object();
    wire["operType"] = op.operType;
    if (op.toId.has_value())
    {
        wire["toId"] = *op.toId;
    }
    wire["param1"] = op.param1;
    if (op.param2.has_value())
    {
        wire["param2"] = *op.param2;
    }
    if (op.param3.has_value())
    {
        wire["param3"] = *op.param3;
    }
    if (op.cardParam1.has_value())
    {
        wire["cardParam1"] = *op.cardParam1;
    }
    return wire;
}

Json SerializeOperList(const std::vector<Operation>& localOps)
{
    Json list = Json::array();
    for (const Operation& op : BuildBeginRoundOperations(localOps))
    {
        list.push_back(SerializeOper(op));
    }
    return list;
}

CardRuleTable CardRuleTableFromCharacterJson(const Json& characterDefinition)
{
    CardRuleTable table;
    if (!characterDefinition.is_object())
    {
        return table;
    }
    const auto skills = characterDefinition.find("skills");
    if (skills == characterDefinition.end() || !skills->is_array())
    {
        return table;
    }
    for (const Json& skill : *skills)
    {
        if (!skill.is_object())
        {
            continue;
        }
        SkillRuleInfo info;
        info.skillId = skill.value("id", 0);
        if (info.skillId == 0)
        {
            continue;
        }
        info.nextSkillId = skill.value("nextSkillId", 0);
        info.skillLevel = skill.value("rank", 0);
        info.isBigSkill = skill.value("isBigSkill", false);
        info.bigSkillPoint = skill.value("bigSkillPoint", 0);
        info.variants=skill.value("variants",std::vector<int>{});
        const std::string group = skill.value("group", "");
        info.playable = group.starts_with("active_") || group == "unique" || group.starts_with("unique_") || group=="alternate";
        if (const auto effectIt = skill.find("effect"); effectIt != skill.end() && effectIt->is_object())
        {
            info.effectTag = effectIt->value("effectTag", 0);
            info.targetLimit = effectIt->value("targetLimit", 0);
            info.logicTarget = effectIt->value("logicTarget", std::string());
            for (int behaviorIndex = 1; behaviorIndex <= 9; ++behaviorIndex)
            {
                const std::string behavior =
                    effectIt->value("behavior" + std::to_string(behaviorIndex), std::string());
                if (behavior.rfind("60032#", 0) == 0)
                {
                    info.hasBehavior60032 = true;
                }
            }
        }
        table.Add(info);
    }
    return table;
}

} // namespace re1999::battle
