#include "re1999/local_world.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace re1999::battle::local
{
namespace
{
WorldBuildResult Error(std::string code, std::string message)
{
    WorldBuildResult result;
    result.code = std::move(code);
    result.message = std::move(message);
    return result;
}

std::optional<std::int64_t> IntField(const Json& object, const char* key)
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

std::int64_t CareerOf(const CharacterDef& character)
{
    const auto identity = character.definition.find("identity");
    if (identity == character.definition.end() || !identity->is_object())
    {
        return 0;
    }
    const auto career = identity->find("career");
    if (career == identity->end() || !career->is_number_integer())
    {
        return 0;
    }
    try
    {
        return career->get<std::int64_t>();
    }
    catch (...)
    {
        return 0;
    }
}

bool MakeUnit(const CharacterDef& character, const std::string& entityId, const std::string& team,
              bool active, std::int64_t position, EntityRuntime& unit, std::string& error)
{
    const auto maxHp = IntField(character.stats, "maxHp");
    if (!maxHp.has_value() || *maxHp <= 0)
    {
        error = "character " + character.id + " has invalid stats.maxHp";
        return false;
    }
    unit = {};
    unit.entityId = entityId;
    unit.characterId = character.id;
    unit.team = team;
    unit.maxHp = *maxHp;
    unit.currentHp = *maxHp;
    unit.career = CareerOf(character);
    // Local powerId 1 only. Other power types have independent protocols.
    if (character.definition.contains("identity"))
    {
        const auto& identity=character.definition.at("identity");
        if (identity.contains("powerMax") && identity.at("powerMax").is_string())
        {
            const auto spec=identity.at("powerMax").get<std::string>();
            if (spec.starts_with("1#") && spec.size()>2 && spec.size()<=11 &&
                spec[2]!='0' && spec.find_first_not_of("0123456789",2)==std::string::npos)
                unit.powerInfos[1]={1,0,std::stoi(spec.substr(2))};
        }
    }
    unit.position = position;
    unit.inList = true;
    unit.isSub = !active;
    unit.listType = active ? "normal" : "sub";
    unit.dead = false;
    return true;
}
}

WorldBuildResult BuildWorldFromContent(const ContentCatalog& content, const std::string& stageId,
                                       const std::vector<std::string>& partyIds, const Json& portrays)
{
    const auto stageIt = content.stages.find(stageId);
    if (stageIt == content.stages.end())
    {
        return Error("STAGE_NOT_FOUND", "stage not found: " + stageId);
    }
    const StageDef& stage = stageIt->second;
    const int maxPartySize = MaxPartySize(stage);
    if (stage.playerMax <= 0 || stage.monsterMax <= 0 || stage.maxRound <= 0 || maxPartySize <= 0 ||
        stage.playerMax > std::numeric_limits<int>::max() ||
        stage.monsterMax > std::numeric_limits<int>::max() ||
        stage.maxRound > std::numeric_limits<int>::max())
    {
        return Error("INVALID_STAGE_CONFIG",
                     "stage needs positive playerMax, monsterMax, maxRound and roleNum/fallback playerMax");
    }
    if (partyIds.empty())
    {
        return Error("EMPTY_PARTY", "party must not be empty");
    }
    if (partyIds.size() > static_cast<std::size_t>(maxPartySize))
    {
        return Error("PARTY_TOO_LARGE",
                     "party size " + std::to_string(partyIds.size()) + " exceeds stage roleNum " +
                         std::to_string(maxPartySize));
    }

    std::set<std::string> uniqueParty;
    for (const std::string& id : partyIds)
    {
        if (!uniqueParty.insert(id).second)
        {
            return Error("DUPLICATE_PARTY_MEMBER", "duplicate party member: " + id);
        }
        const auto found = content.characters.find(id);
        if (found == content.characters.end() || found->second.team != "ally")
        {
            return Error("INVALID_PARTY_MEMBER", "missing or non-ally character: " + id);
        }
        if (found->second.battleLogicStatus=="catalog-only")
        {
            return Error("PARTY_MEMBER_UNAVAILABLE", "character is display-only: " + id);
        }
    }

    struct OrderedEnemySlot
    {
        std::int64_t slot = 0;
        std::string characterId;
    };
    std::vector<OrderedEnemySlot> enemySlots;
    enemySlots.reserve(stage.enemySlots.size());
    std::set<std::int64_t> uniqueSlots;
    for (const StageEnemySlot& slot : stage.enemySlots)
    {
        if (slot.slot <= 0 || !uniqueSlots.insert(slot.slot).second)
        {
            return Error("INVALID_STAGE_CONFIG", "enemy slots must be positive and unique");
        }
        const auto found = content.characters.find(slot.characterId);
        if (found == content.characters.end() || found->second.team != "enemy")
        {
            return Error("INVALID_STAGE_CONFIG",
                         "enemy slot references missing or non-enemy character: " + slot.characterId);
        }
        enemySlots.push_back({slot.slot, slot.characterId});
    }
    if (enemySlots.empty())
    {
        return Error("INVALID_STAGE_CONFIG", "stage enemySlots must not be empty");
    }
    std::sort(enemySlots.begin(), enemySlots.end(), [](const OrderedEnemySlot& a, const OrderedEnemySlot& b) {
        return a.slot < b.slot;
    });

    World world;
    if (!portrays.is_object()) return Error("INVALID_PORTRAY", "expected character levels");
    for (const auto& [id, level] : portrays.items())
    {
        if (!uniqueParty.contains(id) || !level.is_number_integer() || level<0 || level>5)
            return Error("INVALID_PORTRAY", "invalid character or level: "+id);
        if (level==0) continue;
        const auto& def=content.characters.at(id).definition;
        if (!def.contains("portrayLevels")) return Error("INVALID_PORTRAY", "no profile: "+id);
        world.mechanics["portrays"][id]=level;
        for (int i=0;i<level.get<int>();++i)
        {
            const auto& tier=def.at("portrayLevels").at(i);
            for (const auto key:{"variants","rates"})
            {
                if (!tier.contains(key) || !tier.at(key).is_object())
                    return Error("INVALID_PORTRAY", "invalid profile: "+id);
                for (const auto& [skill,value]:tier.at(key).items())
                {
                    if (!value.is_number_integer() || value<=0 || value>2147483647)
                        return Error("INVALID_PORTRAY", "invalid variant: "+id);
                    world.mechanics["portraySkills"][id][key][skill]=value;
                }
            }
        }
    }
    world.allyCapacity = static_cast<int>(stage.playerMax);
    world.enemyCapacity = static_cast<int>(stage.monsterMax);
    world.limit = static_cast<int>(stage.maxRound);
    world.battle.stageId = stage.id;
    world.battle.round = 1;
    world.battle.maxRound = stage.maxRound;
    world.battle.isFinish = false;
    world.battle.entities.reserve(partyIds.size() + enemySlots.size());

    std::string error;
    for (std::size_t index = 0; index < partyIds.size(); ++index)
    {
        const bool active = index < static_cast<std::size_t>(world.allyCapacity);
        EntityRuntime unit;
        if (!MakeUnit(content.characters.at(partyIds[index]), "ally-" + std::to_string(index + 1), "ally",
                      active, active ? static_cast<std::int64_t>(index + 1) : 0, unit, error))
        {
            return Error("INVALID_CHARACTER_STATS", error);
        }
        world.battle.entities.push_back(std::move(unit));
    }
    for (std::size_t index = 0; index < enemySlots.size(); ++index)
    {
        const OrderedEnemySlot& slot = enemySlots[index];
        const bool active = index < static_cast<std::size_t>(world.enemyCapacity);
        EntityRuntime unit;
        if (!MakeUnit(content.characters.at(slot.characterId), "enemy-" + std::to_string(slot.slot), "enemy",
                      active, active ? static_cast<std::int64_t>(index + 1) : 0, unit, error))
        {
            return Error("INVALID_CHARACTER_STATS", error);
        }
        world.battle.entities.push_back(std::move(unit));
    }

    WorldBuildResult result;
    result.ok = true;
    result.world = std::move(world);
    for (const auto& [characterId, character] : content.characters)
    {
        (void)characterId;
        const CardRuleTable table = CardRuleTableFromCharacterJson(character.definition);
        for (const auto& skill : character.skills)
        {
            if (const SkillRuleInfo* info = table.Find(static_cast<int>(skill.id)))
            {
                result.cards.Add(*info);
            }
        }
    }
    return result;
}
}
