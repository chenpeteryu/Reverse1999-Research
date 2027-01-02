#include "re1999/battle_replay.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace re1999::battle
{
namespace
{
constexpr const char* kRoundFormat = "re1999-battle-round";
constexpr const char* kReplayFormat = "re1999-battle-replay";
constexpr const char* kStateFormat = "re1999-battle-state";
constexpr const char* kSchemaVersion = "1.0";
constexpr std::size_t kMaxStepsPerRound = 2048;
constexpr std::size_t kMaxEffectsPerStep = 1024;
constexpr std::size_t kMaxRounds = 64;

// ---- small JSON helpers ----------------------------------------------------

bool IsInt(const Json& value)
{
    return value.is_number_integer() || value.is_number_unsigned();
}

bool TryInt64(const Json& value, std::int64_t& out)
{
    if (!IsInt(value) || (value.is_number_unsigned() && value.get<std::uint64_t>() > INT64_MAX))
    {
        return false;
    }
    try
    {
        out = value.get<std::int64_t>();
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::int64_t GetI(const Json& object, const char* key, std::int64_t fallback = 0)
{
    if (!object.is_object())
    {
        return fallback;
    }
    const auto found = object.find(key);
    std::int64_t value = fallback;
    if (found != object.end() && TryInt64(*found, value))
    {
        return value;
    }
    return fallback;
}

std::string PathIndex(const std::string& base, std::size_t index)
{
    return base + "[" + std::to_string(index) + "]";
}

void AddError(ReplayResult& result, const std::string& code, const std::string& path, const std::string& message)
{
    result.errors.push_back(ReplayIssue{code, path, message});
}

void AddSkip(ReplayResult& result, const std::string& code, const std::string& path, const std::string& message)
{
    result.skipped.push_back(ReplayIssue{code, path, message});
}

void CollectIgnored(const Json& object, std::initializer_list<const char*> known, const std::string& base,
                    std::vector<std::string>& out)
{
    if (!object.is_object())
    {
        return;
    }
    for (auto it = object.begin(); it != object.end(); ++it)
    {
        bool isKnown = false;
        for (const char* name : known)
        {
            if (it.key() == name)
            {
                isKnown = true;
                break;
            }
        }
        if (!isKnown)
        {
            out.push_back(base + "." + it.key());
        }
    }
}

bool IsValidFightResult(int value)
{
    return value == 1 || value == 0 || value == -1 || value == 2;
}

std::map<std::string, std::size_t> BuildEntityIndex(const BattleRuntime& state)
{
    std::map<std::string, std::size_t> index;
    for (std::size_t i = 0; i < state.entities.size(); ++i)
    {
        index[state.entities[i].entityId] = i;
    }
    return index;
}

EntityRuntime* FindEntity(BattleRuntime& state, const std::string& entityId)
{
    for (EntityRuntime& entity : state.entities)
    {
        if (entity.entityId == entityId)
        {
            return &entity;
        }
    }
    return nullptr;
}

void SetHpClamped(EntityRuntime& entity, std::int64_t hp)
{
    // FightEntityMO:defaultSetHp: if hp < 0 -> 0; if maxHp < hp -> maxHp.
    if (hp < 0)
    {
        hp = 0;
    }
    if (entity.maxHp < hp)
    {
        hp = entity.maxHp;
    }
    entity.currentHp = hp;
}

bool ParseCardIndex(const std::string& text, std::size_t& out)
{
    // Lua tonumber(targetId) for CARDLEVELCHANGE: decimal digits only (1-based).
    if (text.empty() || text.size() > 9)
    {
        return false;
    }
    std::size_t value = 0;
    for (const char ch : text)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
        value = value * 10 + static_cast<std::size_t>(ch - '0');
    }
    if (value == 0)
    {
        return false;
    }
    out = value;
    return true;
}

bool ParseHashIndices(const std::string& text, std::vector<std::size_t>& out)
{
    out.clear();
    if (text.empty())
    {
        return true;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t separator = text.find('#', start);
        const std::string token =
            separator == std::string::npos ? text.substr(start) : text.substr(start, separator - start);
        std::size_t value = 0;
        if (!ParseCardIndex(token, value))
        {
            return false;
        }
        out.push_back(value);
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return true;
}

bool ParseInt64Text(const std::string& text, std::int64_t& out)
{
    if (text.empty())
    {
        return false;
    }
    try
    {
        std::size_t used = 0;
        const long long value = std::stoll(text, &used, 10);
        if (used != text.size())
        {
            return false;
        }
        out = static_cast<std::int64_t>(value);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool ParseCommaInt64Pair(const std::string& text, std::int64_t& first, std::int64_t& second)
{
    const std::size_t comma = text.find(',');
    if (comma == std::string::npos || text.find(',', comma + 1) != std::string::npos)
    {
        return false;
    }
    return ParseInt64Text(text.substr(0, comma), first) &&
           ParseInt64Text(text.substr(comma + 1), second);
}

bool ParseCommaInt64List(const std::string& text, std::vector<std::int64_t>& out)
{
    out.clear();
    if (text.empty())
    {
        return true;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t comma = text.find(',', start);
        const std::string token =
            comma == std::string::npos ? text.substr(start) : text.substr(start, comma - start);
        std::int64_t value = 0;
        if (!ParseInt64Text(token, value))
        {
            return false;
        }
        out.push_back(value);
        if (comma == std::string::npos)
        {
            break;
        }
        start = comma + 1;
    }
    return true;
}

bool ParseCardEnergyChanges(const std::string& text,
                            std::vector<std::pair<std::size_t, std::int64_t>>& out)
{
    out.clear();
    if (text.empty())
    {
        return true;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t separator = text.find('|', start);
        const std::string token =
            separator == std::string::npos ? text.substr(start) : text.substr(start, separator - start);
        if (token.empty())
        {
            return false;
        }
        const std::size_t hash = token.find('#');
        if (hash == std::string::npos)
        {
            return false;
        }
        std::size_t index = 0;
        std::int64_t delta = 0;
        if (!ParseCardIndex(token.substr(0, hash), index) ||
            !ParseInt64Text(token.substr(hash + 1), delta))
        {
            return false;
        }
        out.emplace_back(index, delta);
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return true;
}

bool ParseInt64PairMap(const std::string& text,
                       std::vector<std::pair<std::int64_t, std::int64_t>>& out)
{
    out.clear();
    if (text.empty())
    {
        return true;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t separator = text.find('|', start);
        const std::string token =
            separator == std::string::npos ? text.substr(start) : text.substr(start, separator - start);
        const std::size_t hash = token.find('#');
        std::int64_t id = 0;
        std::int64_t value = 0;
        if (hash == std::string::npos || !ParseInt64Text(token.substr(0, hash), id) ||
            !ParseInt64Text(token.substr(hash + 1), value))
        {
            return false;
        }
        out.emplace_back(id, value);
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return true;
}

bool ParseInt64TripleHash(const std::string& text, std::int64_t& first, std::int64_t& second,
                          std::int64_t& third)
{
    const std::size_t firstHash = text.find('#');
    if (firstHash == std::string::npos)
    {
        return false;
    }
    const std::size_t secondHash = text.find('#', firstHash + 1);
    if (secondHash == std::string::npos)
    {
        return false;
    }
    return ParseInt64Text(text.substr(0, firstHash), first) &&
           ParseInt64Text(text.substr(firstHash + 1, secondHash - firstHash - 1), second) &&
           ParseInt64Text(text.substr(secondHash + 1), third);
}

bool ParseInt64HashPair(const std::string& text, std::int64_t& first, std::int64_t& second)
{
    const std::size_t hash = text.find('#');
    if (hash == std::string::npos || text.find('#', hash + 1) != std::string::npos)
    {
        return false;
    }
    return ParseInt64Text(text.substr(0, hash), first) && ParseInt64Text(text.substr(hash + 1), second);
}

std::vector<std::pair<std::string, std::int64_t>> ParseEntityPositions(const std::string& text)
{
    std::vector<std::pair<std::string, std::int64_t>> out;
    if (text.empty())
    {
        return out;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t separator = text.find('|', start);
        const std::string token =
            separator == std::string::npos ? text.substr(start) : text.substr(start, separator - start);
        const std::size_t hash = token.find('#');
        const std::string entityId = token.substr(0, hash);
        std::int64_t position = 1; // tonumber(arr[2]) or 1
        if (hash != std::string::npos)
        {
            std::int64_t parsed = 0;
            if (ParseInt64Text(token.substr(hash + 1), parsed))
            {
                position = parsed;
            }
        }
        if (!entityId.empty())
        {
            out.emplace_back(entityId, position);
        }
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return out;
}

Json CardHeatValueToJson(const CardHeatValueState& value)
{
    return Json{{"id", value.id},
                {"upperLimit", value.upperLimit},
                {"lowerLimit", value.lowerLimit},
                {"value", value.value},
                {"changeValue", value.changeValue}};
}

Json ProgressStateToJson(const ProgressState& value)
{
    return Json{{"id", value.id},
                {"max", value.max},
                {"value", value.value},
                {"showId", value.showId},
                {"skillId", value.skillId.has_value() ? Json(*value.skillId) : Json(nullptr)}};
}

std::intptr_t FindDevicePowerIndex(const Json& powers, std::int64_t powerId)
{
    if (!powers.is_array())
    {
        return -1;
    }
    for (std::size_t i = 0; i < powers.size(); ++i)
    {
        if (powers.at(i).is_object() && GetI(powers.at(i), "id") == powerId)
        {
            return static_cast<std::intptr_t>(i);
        }
    }
    return -1;
}

std::intptr_t FindDeviceIndexByUid(const Json& devices, const std::string& uid)
{
    if (!devices.is_array())
    {
        return -1;
    }
    for (std::size_t i = 0; i < devices.size(); ++i)
    {
        if (devices.at(i).is_object() && devices.at(i).value("uid", std::string()) == uid)
        {
            return static_cast<std::intptr_t>(i);
        }
    }
    return -1;
}

void RecomputeDeviceShowPowers(Json& area)
{
    std::map<std::int64_t, std::int64_t> totals;
    const auto collect = [&totals](const Json& list, bool addPower) {
        if (!list.is_array())
        {
            return;
        }
        for (const Json& item : list)
        {
            if (!item.is_object())
            {
                continue;
            }
            const std::int64_t id = GetI(item, "id");
            if (!totals.contains(id))
            {
                totals[id] = 0;
            }
            if (addPower)
            {
                totals[id] += GetI(item, "power");
            }
        }
    };
    if (const auto show = area.find("showPowerList"); show != area.end())
    {
        collect(*show, false);
    }
    if (const auto powers = area.find("powers"); powers != area.end())
    {
        collect(*powers, true);
    }
    if (const auto clientPowers = area.find("clientPowerList"); clientPowers != area.end())
    {
        collect(*clientPowers, true);
    }
    Json show = Json::array();
    for (const auto& [id, power] : totals)
    {
        show.push_back({{"id", id}, {"power", power}, {"powerType", 3}});
    }
    area["showPowerList"] = std::move(show);
}

struct AbsorbParamInfo
{
    bool ok = true;
    bool analysed = false;
    std::string code;
    std::string message;
    std::vector<std::int64_t> shieldOffsets;
    struct TeamShareOffset
    {
        std::string buffUid;
        std::int64_t offset = 0;
    };
    std::vector<TeamShareOffset> teamShareOffsets;
};

// FightCalculateDataMgr:processHurtInfo L78-122 parses a JSON object embedded
// as a string. Both regular shield and team-share shield maps are modelled.
AbsorbParamInfo ParseAbsorbHurtParam(const Json& hurt)
{
    AbsorbParamInfo out;
    const auto field = hurt.find("absorbHurtParam");
    if (field == hurt.end() || field->is_null())
    {
        return out;
    }
    if (!field->is_string())
    {
        out.ok = false;
        out.code = "INVALID_FIELD";
        out.message = "absorbHurtParam must be a string";
        return out;
    }
    const std::string raw = field->get<std::string>();
    if (raw.empty())
    {
        return out;
    }
    out.analysed = true; // hurtInfo.analysed = true before cjson.decode
    Json parsed;
    try
    {
        parsed = Json::parse(raw);
    }
    catch (...)
    {
        out.ok = false;
        out.code = "INVALID_HURT_ABSORB_PARAM";
        out.message = "absorbHurtParam is not valid JSON";
        return out;
    }
    if (!parsed.is_object())
    {
        out.ok = false;
        out.code = "INVALID_HURT_ABSORB_PARAM";
        out.message = "absorbHurtParam must decode to an object";
        return out;
    }
    const auto teamMap = parsed.find("reduceTeamShareShieldBuffMap");
    if (teamMap != parsed.end() && !teamMap->is_null())
    {
        if (!teamMap->is_string())
        {
            out.ok = false;
            out.code = "INVALID_HURT_ABSORB_PARAM";
            out.message = "reduceTeamShareShieldBuffMap must be a string";
            return out;
        }
        const std::string map = teamMap->get<std::string>();
        std::size_t start = 0;
        for (;;)
        {
            const std::size_t separator = map.find('|', start);
            const std::string token =
                separator == std::string::npos ? map.substr(start) : map.substr(start, separator - start);
            if (!token.empty())
            {
                const std::size_t hash = token.find('#');
                const std::string uid = hash == std::string::npos ? token : token.substr(0, hash);
                const std::string offsetText =
                    hash == std::string::npos ? std::string("0") : token.substr(hash + 1);
                std::int64_t offset = 0;
                if (!uid.empty())
                {
                    if (!ParseInt64Text(offsetText, offset))
                    {
                        out.ok = false;
                        out.code = "INVALID_HURT_ABSORB_PARAM";
                        out.message = "reduceTeamShareShieldBuffMap entry has an invalid offset: " + token;
                        return out;
                    }
                    out.teamShareOffsets.push_back({uid, offset});
                }
            }
            if (separator == std::string::npos)
            {
                break;
            }
            start = separator + 1;
        }
    }
    const auto shieldMap = parsed.find("reduceShieldBuffMap");
    if (shieldMap == parsed.end() || shieldMap->is_null())
    {
        return out;
    }
    if (!shieldMap->is_string())
    {
        out.ok = false;
        out.code = "INVALID_HURT_ABSORB_PARAM";
        out.message = "reduceShieldBuffMap must be a string";
        return out;
    }
    const std::string map = shieldMap->get<std::string>();
    if (map.empty())
    {
        return out;
    }
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t separator = map.find('|', start);
        const std::string token =
            separator == std::string::npos ? map.substr(start) : map.substr(start, separator - start);
        if (!token.empty())
        {
            const std::size_t hash = token.find('#');
            const std::string offsetText =
                hash == std::string::npos ? std::string("0") : token.substr(hash + 1);
            std::int64_t offset = 0;
            if (!ParseInt64Text(offsetText, offset))
            {
                out.ok = false;
                out.code = "INVALID_HURT_ABSORB_PARAM";
                out.message = "reduceShieldBuffMap entry has an invalid offset: " + token;
                return out;
            }
            out.shieldOffsets.push_back(offset);
        }
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return out;
}

Json CardStateToJson(const CardState& card)
{
    Json enchants = Json::array();
    for (const int id : card.enchants)
    {
        enchants.push_back({{"enchantId", id}});
    }
    Json extraInfos = Json::array();
    for (const int key : card.extraInfos)
    {
        extraInfos.push_back({{"key", key}});
    }
    Json result{{"uid", card.uid},
                {"skillId", card.skillId},
                {"cardType", card.cardType},
                {"energy", card.energy},
                {"enchants", enchants},
                {"extraInfos", extraInfos},
                {"unnamedLocked", card.unnamedLocked},
                {"tempCard", card.tempCard}};
    if (card.ignoreHandLimit) result["ignoreHandLimit"]=true;
    return result;
}

// Parses/validates a normalized CardInfo. When `errors` is null (apply pass,
// after validation) it is a pure parse; structural problems make it return
// false without reporting. `entityIndex` is required for non-special owners.
bool ParseCardInfo(const Json& value, const std::string& path, const CardRuleTable& rules,
                   const std::map<std::string, std::size_t>& entityIndex, CardState& out, ReplayResult* errors)
{
    const auto fail = [&](const std::string& code, const std::string& at, const std::string& message) {
        if (errors != nullptr)
        {
            AddError(*errors, code, at, message);
        }
    };
    if (!value.is_object())
    {
        fail("INVALID_FIELD", path, "CardInfo must be an object");
        return false;
    }
    bool ok = true;
    CardState card;
    const auto uid = value.find("uid");
    if (uid == value.end() || !uid->is_string())
    {
        fail("MISSING_FIELD", path + ".uid", "CardInfo.uid (owner entity id) is required");
        return false;
    }
    card.uid = uid->get<std::string>();
    const bool specialSide = card.uid == enum_value::kMySideId || card.uid == enum_value::kEnemySideId;
    if (!specialSide && entityIndex.find(card.uid) == entityIndex.end())
    {
        fail("UNKNOWN_ENTITY", path + ".uid", "unknown card owner entity: " + card.uid);
        ok = false;
    }
    std::int64_t skillId = 0;
    const auto skill = value.find("skillId");
    if (skill == value.end() || !TryInt64(*skill, skillId))
    {
        fail("MISSING_FIELD", path + ".skillId", "CardInfo.skillId is required");
        return false;
    }
    card.skillId = static_cast<int>(skillId);
    const SkillRuleInfo* info = rules.Find(card.skillId);
    // FightEnum.UniversalCard1/2 are synthetic cards with no lua_skill row;
    // original CardInfo data accepts them (FightCardInfoData.New has no skill
    // table check), so allow these two ids while normal cards stay fail-closed.
    if (!IsUniversalCard(card.skillId) && (info == nullptr || !info->playable))
    {
        fail("INVALID_CARD_SKILL", path + ".skillId", "unknown or non-playable card skill: " + std::to_string(skillId));
        ok = false;
    }
    if (const auto it = value.find("cardType"); it != value.end())
    {
        std::int64_t v = 0;
        if (!TryInt64(*it, v))
        {
            fail("INVALID_FIELD", path + ".cardType", "cardType must be an integer");
            ok = false;
        }
        else
        {
            card.cardType = static_cast<int>(v);
        }
    }
    if (const auto it = value.find("energy"); it != value.end())
    {
        std::int64_t v = 0;
        if (!TryInt64(*it, v))
        {
            fail("INVALID_FIELD", path + ".energy", "energy must be an integer");
            ok = false;
        }
        else
        {
            card.energy = static_cast<int>(v);
        }
    }
    if (const auto it = value.find("enchants"); it != value.end())
    {
        if (!it->is_array())
        {
            fail("INVALID_FIELD", path + ".enchants", "enchants must be an array");
            ok = false;
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const Json& enc = (*it)[i];
                std::int64_t id = 0;
                if (!enc.is_object() || enc.find("enchantId") == enc.end() || !TryInt64(enc.at("enchantId"), id))
                {
                    fail("INVALID_FIELD", PathIndex(path + ".enchants", i), "enchant entry needs integer enchantId");
                    ok = false;
                    continue;
                }
                card.enchants.push_back(static_cast<int>(id));
            }
        }
    }
    if (const auto it = value.find("extraInfos"); it != value.end())
    {
        if (!it->is_array())
        {
            fail("INVALID_FIELD", path + ".extraInfos", "extraInfos must be an array");
            ok = false;
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const Json& infoJson = (*it)[i];
                std::int64_t key = 0;
                if (!infoJson.is_object() || infoJson.find("key") == infoJson.end() ||
                    !TryInt64(infoJson.at("key"), key))
                {
                    fail("INVALID_FIELD", PathIndex(path + ".extraInfos", i), "extraInfo entry needs integer key");
                    ok = false;
                    continue;
                }
                card.extraInfos.push_back(static_cast<int>(key));
            }
        }
    }
    if (const auto it = value.find("unnamedLocked"); it != value.end())
    {
        if (!it->is_boolean())
        {
            fail("INVALID_FIELD", path + ".unnamedLocked", "unnamedLocked must be a boolean");
            ok = false;
        }
        else
        {
            card.unnamedLocked = it->get<bool>();
        }
    }
    if (const auto it = value.find("ignoreHandLimit"); it != value.end())
    {
        if (!it->is_boolean())
        {
            fail("INVALID_FIELD", path + ".ignoreHandLimit", "ignoreHandLimit must be a boolean");
            ok = false;
        }
        else card.ignoreHandLimit = it->get<bool>();
    }
    if (const auto it = value.find("tempCard"); it != value.end())
    {
        if (it->is_boolean())
        {
            card.tempCard = it->get<bool>();
        }
        else if (IsInt(*it))
        {
            card.tempCard = GetI(value, "tempCard") != 0;
        }
        else
        {
            fail("INVALID_FIELD", path + ".tempCard", "tempCard must be a boolean or integer");
            ok = false;
        }
    }
    if (ok)
    {
        out = std::move(card);
    }
    return ok;
}

// ---- hurtInfo --------------------------------------------------------------

bool ValidateHurtInfo(const Json& hurt, const std::string& path, ReplayResult& result)
{
    if (!hurt.is_object())
    {
        AddError(result, "INVALID_FIELD", path, "hurtInfo must be an object");
        return false;
    }
    bool ok = true;
    for (const char* key : {"damage", "reduceHp", "toughnessValue", "toughnessPoint"})
    {
        const auto it = hurt.find(key);
        std::int64_t v = 0;
        if (it != hurt.end() && !TryInt64(*it, v))
        {
            AddError(result, "INVALID_FIELD", path + "." + key, std::string(key) + " must be an integer");
            ok = false;
        }
    }
    for (const char* key : {"careerRestraint", "assassinate", "hurtEffect", "damageFromType", "configEffect",
                            "buffActId", "effectId", "skillId", "immunityFromType"})
    {
        const auto it = hurt.find(key);
        std::int64_t v = 0;
        if (it != hurt.end() && !it->is_null() && !TryInt64(*it, v))
        {
            AddError(result, "INVALID_FIELD", path + "." + key, std::string(key) + " must be an integer");
            ok = false;
        }
    }
    if (const auto it = hurt.find("hurtMergeFlag"); it != hurt.end() && !it->is_null() &&
        !it->is_boolean() && !IsInt(*it))
    {
        AddError(result, "INVALID_FIELD", path + ".hurtMergeFlag", "hurtMergeFlag must be boolean or integer");
        ok = false;
    }
    for (const char* key : {"fromUid", "buffUid"})
    {
        const auto it = hurt.find(key);
        if (it != hurt.end() && !it->is_null() && !it->is_string() && !IsInt(*it))
        {
            AddError(result, "INVALID_FIELD", path + "." + key,
                     std::string(key) + " must be a string or integer");
            ok = false;
        }
    }
    if (const auto it = hurt.find("critical"); it != hurt.end() && !it->is_null() &&
        !it->is_boolean() && !IsInt(*it))
    {
        AddError(result, "INVALID_FIELD", path + ".critical", "critical must be boolean or integer");
        ok = false;
    }
    if (const auto it = hurt.find("broken"); it != hurt.end())
    {
        if (!it->is_boolean() && !IsInt(*it))
        {
            AddError(result, "INVALID_FIELD", path + ".broken", "broken must be a boolean or integer");
            ok = false;
        }
    }
    const AbsorbParamInfo absorb = ParseAbsorbHurtParam(hurt);
    if (!absorb.ok)
    {
        AddError(result, absorb.code, path + ".absorbHurtParam", absorb.message);
        ok = false;
    }
    CollectIgnored(hurt,
                   {"damage", "reduceHp", "toughnessValue", "toughnessPoint", "broken", "absorbHurtParam",
                    "hurtEffect", "hurtMergeFlag", "skillId", "buffUid", "effectId", "fromUid", "critical",
                    "careerRestraint", "assassinate", "damageFromType", "configEffect", "buffActId",
                    "immunityFromType", "reduceShield", "reduceTeamShareShield"},
                   path, result.ignoredFields);
    return ok;
}

struct HandDistributionInput
{
    std::vector<CardState> before;
    std::vector<CardState> teamA;
    bool supplied = false;
};

// RoundPacket maps the proto repeated fields beforeCards1/teamACards1 and
// beforeCards2/teamACards2 onto FightRoundData; cacheDistributeCard keeps those
// four arrays for playEffect59/60 (FightHandCardDataMgr.lua L43-48).
HandDistributionInput ReadHandDistribution(const Json& packet, const char* beforeKey, const char* teamKey,
                                           const CardRuleTable& rules,
                                           const std::map<std::string, std::size_t>& entityIndex)
{
    HandDistributionInput input;
    const auto append = [&](const char* key, std::vector<CardState>& out) {
        const auto it = packet.find(key);
        if (it == packet.end() || !it->is_array())
        {
            return;
        }
        input.supplied = true;
        for (std::size_t i = 0; i < it->size(); ++i)
        {
            CardState card;
            if (ParseCardInfo((*it)[i], PathIndex(std::string("$.") + key, i), rules, entityIndex, card, nullptr))
            {
                out.push_back(std::move(card));
            }
        }
    };
    append(beforeKey, input.before);
    append(teamKey, input.teamA);
    return input;
}

struct HandDistributionSizes
{
    std::size_t before = 0;
    std::size_t afterMerge = 0;
    std::size_t after = 0;
};

// FightHandCardDataMgr:distribute (L58-65): cover hand with beforeCards, append
// teamA cards, then always run combineCardList (independent of fightVersion).
HandDistributionSizes DistributeHand(BattleRuntime& state, const HandDistributionInput& input,
                                     const CardRuleTable& rules)
{
    HandDistributionSizes sizes;
    sizes.before = state.hand.size();
    std::vector<CardState> hand = input.before;
    hand.insert(hand.end(), input.teamA.begin(), input.teamA.end());
    sizes.afterMerge = hand.size();
    CombineAdjacentCards(hand, rules);
    sizes.after = hand.size();
    state.hand = std::move(hand);
    return sizes;
}

struct HurtOutcome
{
    std::int64_t hpBefore = 0;
    std::int64_t hpAfter = 0;
    std::int64_t reduceHp = 0;
    std::int64_t damage = 0;
    std::int64_t toughnessValueDelta = 0;
    std::int64_t toughnessPointDelta = 0;
    std::int64_t shieldBefore = 0;
    std::int64_t shieldAfter = 0;
    std::int64_t reduceShield = 0;
    std::int64_t reduceTeamShareShield = 0;
    bool absorbAnalysed = false;
    bool broken = false;
    std::int64_t careerRestraint = 0;
    std::int64_t assassinate = 0;
    std::int64_t hurtEffect = 0;
    bool critical = false;
    std::int64_t damageFromType = 0;
    Json fromUid = nullptr;
    std::int64_t skillId = 0;
    std::int64_t effectId = 0;
    std::int64_t configEffect = 0;
    std::int64_t buffActId = 0;
    Json buffUid = nullptr;
    std::int64_t hurtMergeFlag = 0;
    std::int64_t immunityFromType = 0;
};

HurtOutcome ApplyHurtInfo(BattleRuntime& state, EntityRuntime& entity, const Json& hurt)
{
    // processHurtInfo (FightCalculateDataMgr.lua L48-127). Validation has
    // already accepted absorbHurtParam, so a parse failure here cannot happen
    // for a packet that reaches apply.
    const AbsorbParamInfo absorb = ParseAbsorbHurtParam(hurt);
    if (!absorb.ok)
    {
        return {};
    }
    HurtOutcome out;
    out.damage = GetI(hurt, "damage");
    out.reduceHp = GetI(hurt, "reduceHp");
    out.toughnessValueDelta = GetI(hurt, "toughnessValue");
    out.toughnessPointDelta = GetI(hurt, "toughnessPoint");
    out.careerRestraint = GetI(hurt, "careerRestraint");
    out.assassinate = GetI(hurt, "assassinate");
    out.hurtEffect = GetI(hurt, "hurtEffect");
    out.critical = out.hurtEffect == 3 || out.hurtEffect == 131 || out.hurtEffect == 268;
    out.damageFromType = GetI(hurt, "damageFromType");
    out.skillId = GetI(hurt, "skillId");
    out.effectId = GetI(hurt, "effectId");
    out.configEffect = GetI(hurt, "configEffect");
    out.buffActId = GetI(hurt, "buffActId");
    out.immunityFromType = GetI(hurt, "immunityFromType");
    if (const auto it = hurt.find("fromUid"); it != hurt.end() && !it->is_null())
    {
        out.fromUid = *it;
    }
    if (const auto it = hurt.find("buffUid"); it != hurt.end() && !it->is_null())
    {
        out.buffUid = *it;
    }
    if (const auto it = hurt.find("hurtMergeFlag"); it != hurt.end() && !it->is_null())
    {
        out.hurtMergeFlag = it->is_boolean() ? (it->get<bool>() ? 1 : 0) : GetI(hurt, "hurtMergeFlag");
    }
    if (const auto it = hurt.find("broken"); it != hurt.end())
    {
        if (it->is_boolean())
        {
            out.broken = it->get<bool>();
        }
        else
        {
            out.broken = GetI(hurt, "broken") != 0;
        }
    }
    entity.toughnessValue -= out.toughnessValueDelta;
    entity.toughnessPoint -= out.toughnessPointDelta;
    if (out.broken)
    {
        entity.isBroken = true;
    }
    out.hpBefore = entity.currentHp;
    SetHpClamped(entity, entity.currentHp + out.reduceHp);
    out.hpAfter = entity.currentHp;
    out.absorbAnalysed = absorb.analysed;
    out.shieldBefore = entity.shieldValue;
    for (const std::int64_t offset : absorb.shieldOffsets)
    {
        out.reduceShield += offset;
        entity.shieldValue -= offset; // no clamp, matching processHurtInfo
    }
    out.shieldAfter = entity.shieldValue;
    for (const auto& entry : absorb.teamShareOffsets)
    {
        std::string key = "s:" + entry.buffUid;
        auto ownerIt = state.buffOwners.find(key);
        if (ownerIt == state.buffOwners.end())
        {
            key = "i:" + entry.buffUid;
            ownerIt = state.buffOwners.find(key);
        }
        if (ownerIt == state.buffOwners.end())
        {
            continue; // getBuffMo(uid) returns nil
        }
        const auto buffIt = state.buffDict.find(ownerIt->first);
        if (buffIt == state.buffDict.end())
        {
            continue;
        }
        const auto actInfoIt = buffIt->second.find("actInfo");
        if (actInfoIt == buffIt->second.end() || !actInfoIt->is_array())
        {
            continue;
        }
        for (Json& actInfo : *actInfoIt)
        {
            if (!actInfo.is_object() || GetI(actInfo, "actId") != 1125)
            {
                continue;
            }
            const auto paramIt = actInfo.find("param");
            if (paramIt == actInfo.end() || !paramIt->is_array() || paramIt->empty() ||
                !IsInt((*paramIt)[0]))
            {
                continue; // Lua only mutates when data.param[1] is present/usable
            }
            (*paramIt)[0] = static_cast<std::int64_t>((*paramIt)[0].get<std::int64_t>() - entry.offset);
            out.reduceTeamShareShield += entry.offset;
        }
        if (EntityRuntime* owner = FindEntity(state, ownerIt->second))
        {
            const auto liveIt = owner->buffs.find(ownerIt->first);
            if (liveIt != owner->buffs.end())
            {
                liveIt->second = buffIt->second; // shared object semantics while live
            }
        }
    }
    return out;
}

Json HurtOutcomeJson(const HurtOutcome& hurt)
{
    return Json{{"hpBefore", hurt.hpBefore},
                {"hpAfter", hurt.hpAfter},
                {"damage", hurt.damage},
                {"reduceHp", hurt.reduceHp},
                {"toughnessValueDelta", hurt.toughnessValueDelta},
                {"toughnessPointDelta", hurt.toughnessPointDelta},
                {"shieldBefore", hurt.shieldBefore},
                {"shieldAfter", hurt.shieldAfter},
                {"reduceShield", hurt.reduceShield},
                {"reduceTeamShareShield", hurt.reduceTeamShareShield},
                {"absorbAnalysed", hurt.absorbAnalysed},
                {"broken", hurt.broken},
                {"hurtEffect", hurt.hurtEffect},
                {"critical", hurt.critical},
                {"damageFromType", hurt.damageFromType},
                {"fromUid", hurt.fromUid},
                {"skillId", hurt.skillId},
                {"effectId", hurt.effectId},
                {"configEffect", hurt.configEffect},
                {"buffActId", hurt.buffActId},
                {"buffUid", hurt.buffUid},
                {"hurtMergeFlag", hurt.hurtMergeFlag},
                {"careerRestraint", hurt.careerRestraint},
                {"assassinate", hurt.assassinate},
                {"immunityFromType", hurt.immunityFromType}};
}

void AttachHurtAttribution(Json& event, const HurtOutcome& hurt)
{
    event["hurtEffect"] = hurt.hurtEffect;
    event["critical"] = hurt.critical;
    event["damageFromType"] = hurt.damageFromType;
    event["fromUid"] = hurt.fromUid;
    event["skillId"] = hurt.skillId;
    event["effectId"] = hurt.effectId;
    event["configEffect"] = hurt.configEffect;
    event["buffActId"] = hurt.buffActId;
    event["buffUid"] = hurt.buffUid;
    event["hurtMergeFlag"] = hurt.hurtMergeFlag;
    event["careerRestraint"] = hurt.careerRestraint;
    event["assassinate"] = hurt.assassinate;
    event["immunityFromType"] = hurt.immunityFromType;
}

// ---- effect validation (pass 1) ----------------------------------------------

bool IsHandEffect(int effectType)
{
    return effectType == 58 || effectType == 78 || effectType == 191 || effectType == 75 || effectType == 85 ||
           effectType == 96 || effectType == 133 ||
           effectType == 149 || effectType == 152 || effectType == 155 || effectType == 156 || effectType == 170 ||
           effectType == 196 || effectType == 197 || effectType == 320 || effectType == 359 || effectType == 371 ||
           effectType == 141 || effectType == 157 || effectType == 258 || effectType == 377 || effectType == 378;
}

bool IsTargetEffect(int effectType)
{
    switch (effectType)
    {
    case 2:
    case 3:
    case 4:
    case 9:
    case 12:
    case 18:
    case 25:
    case 97:
    case 214:
    case 91:
    case 113:
    case 127:
    case 128:
    case 295:
    case 375:
    case 389:
    case 130:
    case 131:
    case 38:
    case 40:
    case 41:
    case 57:
    case 62:
    case 108:
    case 109:
    case 110:
    case 111:
    case 174:
    case 192:
    case 193:
    case 195:
    case 202:
    case 228:
    case 235:
    case 236:
    case 253:
    case 263:
    case 264:
    case 267:
    case 268:
    case 282:
    case 271:
    case 314:
    case 369:
    case 370:
    case 368:
        return true;
    default:
        return false;
    }
}

bool IsBuffEffect(int effectType)
{
    return effectType == 5 || effectType == 6 || effectType == 7 || effectType == 56 || effectType == 167 ||
           effectType == 234 || effectType == 306 || effectType == 326 || effectType == 349;
}

// FightCalculateDataMgr has an explicit but empty playEffectN function for
// these ids. Some ids also have a work-layer override; those must be modeled
// separately and removed from this list (Round 66 removed 138/139/140 for
// FightWorkMagicCircleAdd/Delete/Update). Unknown ids remain fail-closed.
bool IsNoopEffect(int effectType)
{
    static constexpr std::array<int, 117> kNoopEffects = {
        8,   13,  14,  15,  16,  17,  19,  20,  21,  22,  23,  24,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,
        36,  37,  39,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  55,  61,  63,  64,  65,  66,  68,
        69,  70,  71,  72,  73,  74,  76,  79,  80,  81,  82,  83,  84,  87,  88,  89,  90,  92,  93,  94,  95,  98,
        99,  100, 101, 102, 103, 104, 105, 106, 112, 114, 115, 116, 118, 119, 120, 121, 122, 123, 124, 126, 129, 132, 137,
        142, 143, 144, 145, 146, 147, 148, 150, 151, 159, 160, 163, 164, 165, 166, 168, 169,
        172, 173, 269, 289, 294, 355, 362, 364, 366, 379, 380,
    };
    return std::binary_search(kNoopEffects.begin(), kNoopEffects.end(), effectType);
}

// work-layer effects with no playEffectN whose original onStart only emits
// presentation/UI events, floats, audio/effects, or immediately calls onDone.
// They are accepted for authoritative-packet compatibility but never mutate
// BattleState (Rounds 68/73/75/76; timeline/used-card handlers remain unsupported).
bool IsPresentationOnlyEffect(int effectType)
{
    static constexpr std::array<int, 15> kPresentationOnlyEffects = {
        198, 222, 246, 249, 279, 339, 341, 342, 344, 351, 352, 353, 367, 1000, 1001,
    };
    return std::binary_search(kPresentationOnlyEffects.begin(), kPresentationOnlyEffects.end(), effectType);
}

bool IsWorkStateEffect(int effectType)
{
    static constexpr std::array<int, 13> kWorkStateEffects = {
        138, 139, 140, 158, 161, 241, 318, 333, 334, 335, 340, 358, 388,
    };
    return std::binary_search(kWorkStateEffects.begin(), kWorkStateEffects.end(), effectType);
}

std::string EffectKind(int effectType)
{
    if (IsNoopEffect(effectType))
    {
        return "noop";
    }
    if (IsPresentationOnlyEffect(effectType))
    {
        return "workPresentation";
    }
    if (IsWorkStateEffect(effectType))
    {
        return "workState";
    }
    return "playEffect";
}

bool IsSupportedEffect(int effectType)
{
    return IsTargetEffect(effectType) || IsHandEffect(effectType) || IsBuffEffect(effectType) || effectType == 77 ||
           effectType == 153 || effectType == 154 || effectType == 274 || effectType == 276 || effectType == 59 ||
           effectType == 60 || effectType == 233 || effectType == 270 || effectType == 360 || effectType == 291 ||
           effectType == 356 || effectType == 338 || effectType == 354 || effectType == 363 ||
           effectType == 117 || effectType == 350 || effectType == 381 || effectType == 247 ||
           effectType == 248 || effectType == 310 || effectType == 330 ||
           effectType == 188 || effectType == 189 || effectType == 190 || effectType == 272 || effectType == 283 ||
           effectType == 206 || effectType == 207 || effectType == 208 || effectType == 252 ||
           effectType == 308 || effectType == 309 ||
           effectType == 134 || effectType == 135 || effectType == 136 || effectType == 275 || effectType == 323 ||
           effectType == 384 || effectType == 385 || effectType == 386 || effectType == 387 ||
           effectType == 390 || effectType == 391 ||
           effectType == 251 || effectType == 256 || effectType == 273 || effectType == 277 ||
           effectType == 361 || effectType == 376 ||
           effectType == 265 || effectType == 325 || effectType == 345 || effectType == 372 ||
           effectType == 374 || effectType == 382 ||
           effectType == 373 || effectType == 383 || effectType == 1002 ||
           effectType == 67 || effectType == 86 || effectType == 125 || effectType == 171 ||
           effectType == 238 || effectType == 260 || effectType == 316 ||
           effectType == 280 || effectType == 287 || effectType == 293 || effectType == 322 ||
           effectType == 54 || effectType == 162 || effectType == 212 ||
           effectType == 107 ||
           effectType == 244 ||
           effectType == 138 || effectType == 139 || effectType == 140 || effectType == 158 || effectType == 161 ||
           effectType == 358 || effectType == 388 ||
           effectType == 241 || effectType == 318 || effectType == 333 || effectType == 334 || effectType == 335 ||
           effectType == 340 ||
           effectType == 337 ||
           IsPresentationOnlyEffect(effectType) ||
           IsNoopEffect(effectType);
}

std::string BuffUidKey(const Json& uid)
{
    if (uid.is_string())
    {
        return "s:" + uid.get<std::string>();
    }
    if (uid.is_number_integer())
    {
        return "i:" + std::to_string(uid.get<std::int64_t>());
    }
    return {};
}

std::string EntityIdFromJson(const Json& value)
{
    if (value.is_string())
    {
        return value.get<std::string>();
    }
    if (IsInt(value))
    {
        return std::to_string(value.get<std::int64_t>());
    }
    return {};
}

bool JsonTruthy(const Json& value)
{
    if (value.is_boolean())
    {
        return value.get<bool>();
    }
    return IsInt(value) && value.get<std::int64_t>() != 0;
}

EntityRuntime EntityFromInfoPayload(const Json& info, const std::string& team)
{
    EntityRuntime entity;
    entity.team = team;
    if (const auto uidIt = info.find("uid"); uidIt != info.end())
    {
        entity.entityId = EntityIdFromJson(*uidIt);
    }
    if (const auto characterIt = info.find("characterId");
        characterIt != info.end() && characterIt->is_string())
    {
        entity.characterId = characterIt->get<std::string>();
    }
    else if (const auto modelIt = info.find("modelId"); modelIt != info.end())
    {
        entity.characterId = EntityIdFromJson(*modelIt);
    }
    if (const auto attrIt = info.find("attr"); attrIt != info.end() && attrIt->is_object())
    {
        entity.maxHp = GetI(*attrIt, "hp");
    }
    else
    {
        entity.maxHp = GetI(info, "maxHp");
    }
    entity.currentHp = GetI(info, "currentHp");
    entity.exPoint = GetI(info, "exPoint");
    entity.shieldValue = GetI(info, "shieldValue");
    entity.guard = GetI(info, "guard");
    entity.career = GetI(info, "career");
    entity.storedExPoint = GetI(info, "storedExPoint");
    entity.exPointType = GetI(info, "exPointType");
    entity.expointMaxAdd = GetI(info, "expointMaxAdd");
    entity.exSkillPointChange = GetI(info, "exSkillPointChange");
    entity.status = GetI(info, "status");
    entity.position = GetI(info, "position");
    entity.subCd = GetI(info, "subCd");
    entity.toughnessValue = GetI(info, "toughnessValue");
    entity.toughnessPoint = GetI(info, "toughnessPoint");
    entity.dead = entity.status == 2 ||
                  (info.contains("dead") && !info.at("dead").is_null() && JsonTruthy(info.at("dead")));
    entity.isBroken = info.contains("isBroken") && !info.at("isBroken").is_null() &&
                      JsonTruthy(info.at("isBroken"));
    entity.isSub = info.contains("isSub") && !info.at("isSub").is_null() && JsonTruthy(info.at("isSub"));
    if (const auto weakIt = info.find("weakCareers"); weakIt != info.end() && weakIt->is_array())
    {
        for (const Json& item : *weakIt)
        {
            if (IsInt(item))
            {
                entity.weakCareers.push_back(item.get<std::int64_t>());
            }
        }
    }
    if (const auto buffsIt = info.find("buffs"); buffsIt != info.end() && buffsIt->is_array())
    {
        for (const Json& buff : *buffsIt)
        {
            if (!buff.is_object() || !buff.contains("uid"))
            {
                continue;
            }
            const std::string key = BuffUidKey(buff.at("uid"));
            if (!key.empty())
            {
                entity.buffs[key] = buff;
            }
        }
    }
    if (const auto powersIt = info.find("powerInfos"); powersIt != info.end() && powersIt->is_array())
    {
        for (const Json& power : *powersIt)
        {
            if (!power.is_object())
            {
                continue;
            }
            const std::int64_t powerId = GetI(power, "powerId");
            entity.powerInfos[powerId] =
                PowerInfoState{powerId, GetI(power, "num"), GetI(power, "max")};
        }
    }
    for (const char* keyName : {"SummonedList", "summonedList"})
    {
        const auto summonedIt = info.find(keyName);
        if (summonedIt == info.end() || !summonedIt->is_array())
        {
            continue;
        }
        for (const Json& summoned : *summonedIt)
        {
            if (!summoned.is_object() || !summoned.contains("uid"))
            {
                continue;
            }
            const std::string key = BuffUidKey(summoned.at("uid"));
            if (!key.empty())
            {
                entity.summoned[key] = summoned;
            }
        }
        break;
    }
    return entity;
}

bool EntityHasBuffFeature(const EntityRuntime& entity, const std::string& feature)
{
    for (const auto& [key, buff] : entity.buffs)
    {
        (void)key;
        if (!buff.is_object())
        {
            continue;
        }
        const auto featuresIt = buff.find("featureTypes");
        if (featuresIt == buff.end() || !featuresIt->is_array())
        {
            continue;
        }
        for (const Json& featureName : *featuresIt)
        {
            if (featureName.is_string() && featureName.get<std::string>() == feature)
            {
                return true;
            }
        }
    }
    return false;
}

std::string ResolveEntityTeamForEffect(BattleRuntime& state, const Json& info, int version, int effectType,
                                       const std::string& targetId)
{
    std::string team = GetI(info, "teamType") == 1 ? "ally" : "enemy";
    if (version < 1 &&
        (effectType == 67 || effectType == 86 || effectType == 107 || effectType == 125 || effectType == 171))
    {
        if (targetId == "0")
        {
            team = "ally";
        }
        else if (targetId == "-99999")
        {
            team = "enemy";
        }
        else if (const EntityRuntime* target = FindEntity(state, targetId))
        {
            team = target->team;
        }
    }
    return team;
}

bool UpsertEntity(BattleRuntime& state, EntityRuntime entity)
{
    const auto existing = std::find_if(state.entities.begin(), state.entities.end(),
                                       [&entity](const EntityRuntime& item) {
                                           return item.entityId == entity.entityId;
                                       });
    if (existing != state.entities.end())
    {
        *existing = std::move(entity);
        return true;
    }
    state.entities.push_back(std::move(entity));
    return false;
}

void ValidateEntityPayload(const Json& info, const std::string& path, ReplayResult& result)
{
    if (!info.is_object())
    {
        AddError(result, "INVALID_FIELD", path, "entity payload must be an object");
        return;
    }
    const auto uidIt = info.find("uid");
    if (uidIt == info.end() || !(uidIt->is_string() || IsInt(*uidIt)) || EntityIdFromJson(*uidIt).empty())
    {
        AddError(result, "MISSING_FIELD", path + ".uid", "entity.uid (non-empty string or integer) is required");
    }
    std::int64_t teamType = 0;
    const auto teamIt = info.find("teamType");
    if (teamIt == info.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
    {
        AddError(result, "MISSING_FIELD", path + ".teamType",
                 "entity.teamType must be 1 (MySide) or 2 (EnemySide)");
    }
    const auto attrIt = info.find("attr");
    if (attrIt == info.end() || !attrIt->is_object())
    {
        AddError(result, "MISSING_FIELD", path + ".attr", "entity.attr object is required");
    }
    else
    {
        std::int64_t hp = 0;
        const auto hpIt = attrIt->find("hp");
        if (hpIt == attrIt->end() || !TryInt64(*hpIt, hp))
        {
            AddError(result, "MISSING_FIELD", path + ".attr.hp", "entity.attr.hp must be an integer");
        }
    }
    std::int64_t currentHp = 0;
    const auto hpIt = info.find("currentHp");
    if (hpIt == info.end() || !TryInt64(*hpIt, currentHp))
    {
        AddError(result, "MISSING_FIELD", path + ".currentHp", "entity.currentHp must be an integer");
    }
    for (const char* field : {"exPoint", "shieldValue", "guard", "career", "storedExPoint", "exPointType",
                              "expointMaxAdd", "exSkillPointChange", "status", "position", "toughnessValue",
                              "toughnessPoint"})
    {
        if (const auto fieldIt = info.find(field);
            fieldIt != info.end() && !fieldIt->is_null())
        {
            std::int64_t value = 0;
            if (!TryInt64(*fieldIt, value))
            {
                AddError(result, "INVALID_FIELD", path + "." + field, "entity fields must be integers");
            }
        }
    }
    for (const char* field : {"dead", "isBroken", "isSub"})
    {
        if (const auto fieldIt = info.find(field); fieldIt != info.end() && !fieldIt->is_null())
        {
            if (!(fieldIt->is_boolean() || IsInt(*fieldIt)))
            {
                AddError(result, "INVALID_FIELD", path + "." + field, "entity flags must be bool or integer");
            }
        }
    }
    if (const auto weakIt = info.find("weakCareers"); weakIt != info.end() && !weakIt->is_null())
    {
        if (!weakIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".weakCareers", "entity.weakCareers must be an array");
        }
        else
        {
            for (const Json& item : *weakIt)
            {
                std::int64_t value = 0;
                if (!TryInt64(item, value))
                {
                    AddError(result, "INVALID_FIELD", path + ".weakCareers", "weakCareers entries must be integers");
                }
            }
        }
    }
    if (const auto buffsIt = info.find("buffs"); buffsIt != info.end() && !buffsIt->is_null())
    {
        if (!buffsIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".buffs", "entity.buffs must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < buffsIt->size(); ++i)
            {
                const Json& buff = buffsIt->at(i);
                if (!buff.is_object() || !buff.contains("uid") ||
                    !(buff.at("uid").is_string() || IsInt(buff.at("uid"))))
                {
                    AddError(result, "INVALID_FIELD", path + ".buffs[" + std::to_string(i) + "].uid",
                             "entity buff needs a string/integer uid");
                }
            }
        }
    }
    if (const auto powersIt = info.find("powerInfos"); powersIt != info.end() && !powersIt->is_null())
    {
        if (!powersIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".powerInfos", "entity.powerInfos must be an array");
        }
        else
        {
            for (const Json& power : *powersIt)
            {
                std::int64_t powerId = 0;
                if (!power.is_object() || power.find("powerId") == power.end() ||
                    !TryInt64(power.at("powerId"), powerId))
                {
                    AddError(result, "INVALID_FIELD", path + ".powerInfos",
                             "powerInfos entries need an integer powerId");
                }
            }
        }
    }
    for (const char* keyName : {"SummonedList", "summonedList"})
    {
        const auto summonedIt = info.find(keyName);
        if (summonedIt == info.end() || summonedIt->is_null())
        {
            continue;
        }
        if (!summonedIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + "." + keyName, "SummonedList must be an array");
        }
        else
        {
            for (const Json& summoned : *summonedIt)
            {
                if (!summoned.is_object() || !summoned.contains("uid") ||
                    !(summoned.at("uid").is_string() || IsInt(summoned.at("uid"))))
                {
                    AddError(result, "INVALID_FIELD", path + "." + keyName,
                             "summoned entries need a string/integer uid");
                }
            }
        }
        break;
    }
}

std::string ReadOptionalStepId(const Json& step, const char* key, const std::string& path, ReplayResult& result)
{
    const auto it = step.find(key);
    if (it == step.end() || it->is_null())
    {
        return {};
    }
    if (!it->is_string() && !IsInt(*it))
    {
        AddError(result, "INVALID_FIELD", path + "." + key, std::string(key) + " must be a string or integer");
        return {};
    }
    return EntityIdFromJson(*it);
}

void ValidateChangeHeroStep(const Json& step, const std::string& path, ReplayResult& result)
{
    (void)ReadOptionalStepId(step, "fromId", path, result);
    (void)ReadOptionalStepId(step, "toId", path, result);
    const auto effectsIt = step.find("actEffect");
    if (effectsIt == step.end() || effectsIt->is_null())
    {
        return;
    }
    if (!effectsIt->is_array())
    {
        AddError(result, "INVALID_FIELD", path + ".actEffect", "CHANGEHERO actEffect must be an array");
        return;
    }
    for (std::size_t i = 0; i < effectsIt->size(); ++i)
    {
        const Json& item = effectsIt->at(i);
        const std::string itemPath = PathIndex(path + ".actEffect", i);
        if (!item.is_object())
        {
            AddError(result, "INVALID_FIELD", itemPath, "actEffect item must be an object");
            continue;
        }
        std::int64_t effectType = 0;
        const auto typeIt = item.find("effectType");
        if (typeIt == item.end())
        {
            continue;
        }
        if (!TryInt64(*typeIt, effectType))
        {
            AddError(result, "INVALID_FIELD", itemPath + ".effectType", "effectType must be an integer");
            continue;
        }
        if (effectType != 107)
        {
            continue; // playChangeHero only looks for FightEnum.EffectType.CHANGEHERO
        }
        const auto entityIt = item.find("entity");
        if (entityIt == item.end() || entityIt->is_null())
        {
            continue;
        }
        ValidateEntityPayload(*entityIt, itemPath + ".entity", result);
    }
}

void ValidateBonusItemArray(const Json& value, const std::string& path, ReplayResult& result)
{
    if (!value.is_array())
    {
        AddError(result, "INVALID_FIELD", path, "bonus list must be an array");
        return;
    }
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        const Json& item = value.at(i);
        const std::string itemPath = PathIndex(path, i);
        if (!item.is_object())
        {
            AddError(result, "INVALID_FIELD", itemPath, "bonus item must be an object");
            continue;
        }
        for (const char* field : {"materilType", "materilId", "quantity"})
        {
            std::int64_t number = 0;
            const auto it = item.find(field);
            if (it == item.end() || it->is_null())
            {
                AddError(result, "MISSING_FIELD", itemPath + "." + field, "bonus field must be an integer");
            }
            else if (!TryInt64(*it, number))
            {
                AddError(result, "INVALID_FIELD", itemPath + "." + field, "bonus field must be an integer");
            }
        }
    }
}

void ValidateEndDungeon(const Json& msg, const std::string& path, ReplayResult& result)
{
    if (!msg.is_object())
    {
        AddError(result, "INVALID_FIELD", path, "endDungeon must be an object");
        return;
    }
    for (const char* field :
         {"chapterId", "episodeId", "playerExp", "star", "oldRecordRound", "newRecordRound", "totalRound"})
    {
        if (const auto it = msg.find(field); it != msg.end() && !it->is_null())
        {
            std::int64_t number = 0;
            if (!TryInt64(*it, number))
            {
                AddError(result, "INVALID_FIELD", path + "." + field, "field must be an integer");
            }
        }
    }
    for (const char* field : {"firstPass", "updateDungeonRecord", "canUpdateDungeonRecord"})
    {
        if (const auto it = msg.find(field); it != msg.end() && !it->is_null() && !it->is_boolean())
        {
            AddError(result, "INVALID_FIELD", path + "." + field, "field must be a boolean");
        }
    }
    for (const char* field : {"assistNickname", "extraStr"})
    {
        if (const auto it = msg.find(field); it != msg.end() && !it->is_null() && !it->is_string())
        {
            AddError(result, "INVALID_FIELD", path + "." + field, "field must be a string");
        }
    }
    if (const auto it = msg.find("assistUserId"); it != msg.end() && !it->is_null() && !it->is_string() && !IsInt(*it))
    {
        AddError(result, "INVALID_FIELD", path + ".assistUserId", "field must be a string or integer");
    }
    for (const char* field : {"firstBonus", "normalBonus", "advencedBonus", "additionBonus", "timeFirstBonus"})
    {
        if (const auto it = msg.find(field); it != msg.end() && !it->is_null())
        {
            ValidateBonusItemArray(*it, path + "." + field, result);
        }
    }
    if (const auto it = msg.find("dropBonus"); it != msg.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".dropBonus", "dropBonus must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const Json& group = it->at(i);
                const std::string groupPath = PathIndex(path + ".dropBonus", i);
                if (!group.is_object())
                {
                    AddError(result, "INVALID_FIELD", groupPath, "dropBonus item must be an object");
                    continue;
                }
                std::int64_t type = 0;
                const auto typeIt = group.find("type");
                if (typeIt == group.end() || !TryInt64(*typeIt, type))
                {
                    AddError(result, "MISSING_FIELD", groupPath + ".type", "dropBonus.type must be an integer");
                }
                if (const auto bonusIt = group.find("bonus"); bonusIt != group.end() && !bonusIt->is_null())
                {
                    ValidateBonusItemArray(*bonusIt, groupPath + ".bonus", result);
                }
            }
        }
    }
}

Json NormalizeBonusList(const Json& owner, const char* key)
{
    Json out = Json::array();
    const auto it = owner.find(key);
    if (it == owner.end() || !it->is_array())
    {
        return out;
    }
    for (const Json& bonus : *it)
    {
        if (bonus.is_object())
        {
            out.push_back(bonus);
        }
    }
    return out;
}

Json NormalizeEndDungeon(const Json& msg)
{
    Json dropBonus = Json::array();
    if (const auto drops = msg.find("dropBonus"); drops != msg.end() && drops->is_array())
    {
        for (const Json& group : *drops)
        {
            if (!group.is_object())
            {
                continue;
            }
            dropBonus.push_back(
                Json{{"type", GetI(group, "type")}, {"bonus", NormalizeBonusList(group, "bonus")}});
        }
    }
    Json assistUserId = nullptr;
    if (const auto it = msg.find("assistUserId"); it != msg.end() && !it->is_null())
    {
        assistUserId = *it;
    }
    return Json{
        {"chapterId", GetI(msg, "chapterId")},
        {"episodeId", GetI(msg, "episodeId")},
        {"playerExp", GetI(msg, "playerExp")},
        {"star", GetI(msg, "star")},
        {"firstPass", msg.value("firstPass", false)},
        {"firstBonus", NormalizeBonusList(msg, "firstBonus")},
        {"normalBonus", NormalizeBonusList(msg, "normalBonus")},
        {"advencedBonus", NormalizeBonusList(msg, "advencedBonus")},
        {"additionBonus", NormalizeBonusList(msg, "additionBonus")},
        {"timeFirstBonus", NormalizeBonusList(msg, "timeFirstBonus")},
        {"dropBonus", std::move(dropBonus)},
        {"updateDungeonRecord", msg.value("updateDungeonRecord", false)},
        {"canUpdateDungeonRecord", msg.value("canUpdateDungeonRecord", false)},
        {"oldRecordRound", GetI(msg, "oldRecordRound")},
        {"newRecordRound", GetI(msg, "newRecordRound")},
        {"assistUserId", std::move(assistUserId)},
        {"assistNickname", msg.value("assistNickname", std::string())},
        {"totalRound", GetI(msg, "totalRound")},
        {"extraStr", msg.value("extraStr", std::string())},
    };
}

bool IsJsonCustomDataType(std::int64_t type)
{
    return type == 1 || type == 3 || type == 4 || type == 5 || type == 6 || type == 7 || type == 8 || type == 9 ||
           type == 10;
}

constexpr const char* kMagicCircleIntFields[] = {"magicCircleId", "round", "electricLevel", "electricProgress",
                                                 "maxElectricProgress"};

std::optional<std::int64_t> MagicCircleIdFromJson(const Json& circle)
{
    if (!circle.is_object())
    {
        return std::nullopt;
    }
    const auto it = circle.find("magicCircleId");
    std::int64_t id = 0;
    if (it != circle.end() && !it->is_null() && TryInt64(*it, id))
    {
        return id;
    }
    return std::nullopt;
}

void ValidateMagicCircleInfoFields(const Json& circle, const std::string& path, ReplayResult& result)
{
    for (const char* field : kMagicCircleIntFields)
    {
        if (const auto it = circle.find(field); it != circle.end() && !it->is_null())
        {
            std::int64_t value = 0;
            if (!TryInt64(*it, value))
            {
                AddError(result, "INVALID_FIELD", path + "." + field,
                         std::string("magicCircle.") + field + " must be an integer");
            }
        }
    }
    if (const auto uid = circle.find("createUid");
        uid != circle.end() && !uid->is_null() && !uid->is_string() && !IsInt(*uid))
    {
        AddError(result, "INVALID_FIELD", path + ".createUid",
                 "magicCircle.createUid must be a string or integer");
    }
}

// FightMagicCircleInfo:refreshData copies exactly these fields; absent/null
// incoming fields become nil (and therefore disappear from replay state).
Json NormalizeMagicCircleInfoForState(const Json& circle)
{
    Json normalized = Json::object();
    for (const char* field : kMagicCircleIntFields)
    {
        if (const auto it = circle.find(field); it != circle.end() && !it->is_null())
        {
            normalized[field] = *it;
        }
    }
    if (const auto uid = circle.find("createUid"); uid != circle.end() && !uid->is_null())
    {
        normalized["createUid"] = *uid;
    }
    return normalized;
}

constexpr const char* kHeroSpAttributeFields[] = {
    "revive", "heal", "absorb", "defenseIgnore", "clutch", "finalAddDmg", "finalDropDmg",
    "normalSkillRate", "playAddRate", "playDropRate", "dizzyResistances", "sleepResistances",
    "petrifiedResistances", "frozenResistances", "disarmResistances", "forbidResistances",
    "sealResistances", "cantGetExskillResistances", "delExPointResistances", "stressUpResistances",
    "controlResilience", "delExPointResilience", "stressUpResilience", "charmResistances",
    "reboundDmg", "extraDmg", "reuseDmg", "bigSkillRate"};

constexpr const char* kHeroSpAttributeMoFields[] = {
    "revive", "heal", "absorb", "defenseIgnore", "clutch", "finalAddDmg", "finalDropDmg",
    "normalSkillRate", "playAddRate", "playDropRate", "dizzyResistances", "sleepResistances",
    "petrifiedResistances", "frozenResistances", "disarmResistances", "forbidResistances",
    "sealResistances", "cantGetExskillResistances", "delExPointResistances", "stressUpResistances",
    "controlResilience", "delExPointResilience", "stressUpResilience", "charmResistances"};

void ValidateFightSnapshot(const Json& fight, const std::string& path, ReplayResult& result)
{
    if (!fight.is_object())
    {
        AddError(result, "INVALID_FIELD", path, "effect 337 fight must be an object");
        return;
    }
    const auto requireInt = [&result](const Json& obj, const char* field, const std::string& base, bool required) {
        const auto it = obj.find(field);
        if (it == obj.end() || it->is_null())
        {
            if (required)
            {
                AddError(result, "MISSING_FIELD", base + "." + field, "field must be an integer");
            }
            return;
        }
        std::int64_t value = 0;
        if (!TryInt64(*it, value))
        {
            AddError(result, "INVALID_FIELD", base + "." + field, "field must be an integer");
        }
    };
    for (const char* teamKey : {"attacker", "defender"})
    {
        const std::string teamBase = path + "." + teamKey;
        const auto teamIt = fight.find(teamKey);
        if (teamIt == fight.end() || !teamIt->is_object())
        {
            AddError(result, "MISSING_FIELD", teamBase, "attacker/defender team object is required");
            continue;
        }
        for (const char* field : {"playerEntity", "assistBoss", "emitter", "vorpalith"})
        {
            if (const auto it = teamIt->find(field); it != teamIt->end() && !it->is_null())
            {
                ValidateEntityPayload(*it, teamBase + "." + field, result);
            }
        }
        for (const char* listName : {"entitys", "subEntitys", "spEntitys", "spFightEntities"})
        {
            const auto listIt = teamIt->find(listName);
            if (listIt == teamIt->end() || listIt->is_null())
            {
                continue;
            }
            if (!listIt->is_array())
            {
                AddError(result, "INVALID_FIELD", teamBase + "." + listName, "entity list must be an array");
                continue;
            }
            for (std::size_t i = 0; i < listIt->size(); ++i)
            {
                ValidateEntityPayload(listIt->at(i),
                                      teamBase + "." + listName + "[" + std::to_string(i) + "]", result);
            }
        }
        requireInt(*teamIt, "energy", teamBase, false);
        for (const char* poolKey : {"bloodPool", "heatScale"})
        {
            if (const auto poolIt = teamIt->find(poolKey); poolIt != teamIt->end() && !poolIt->is_null())
            {
                if (!poolIt->is_object())
                {
                    AddError(result, "INVALID_FIELD", teamBase + "." + poolKey,
                             std::string(poolKey) + " must be an object or null");
                }
                else
                {
                    requireInt(*poolIt, "value", teamBase + "." + poolKey, false);
                    requireInt(*poolIt, "max", teamBase + "." + poolKey, false);
                    if (std::string(poolKey) == "heatScale")
                    {
                        requireInt(*poolIt, "crystal", teamBase + "." + poolKey, false);
                    }
                }
            }
        }
        if (const auto emitterIt = teamIt->find("emitterInfo");
            emitterIt != teamIt->end() && !emitterIt->is_null())
        {
            if (!emitterIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".emitterInfo", "emitterInfo must be an object");
            }
            else
            {
                requireInt(*emitterIt, "energy", teamBase + ".emitterInfo", false);
            }
        }
        if (const auto heatIt = teamIt->find("cardHeat"); heatIt != teamIt->end() && !heatIt->is_null())
        {
            if (!heatIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".cardHeat", "cardHeat must be an object");
            }
            else if (const auto valuesIt = heatIt->find("values");
                     valuesIt != heatIt->end() && !valuesIt->is_null())
            {
                if (!valuesIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + ".cardHeat.values", "cardHeat.values must be an array");
                }
                else
                {
                    for (const Json& value : *valuesIt)
                    {
                        if (!value.is_object())
                        {
                            AddError(result, "INVALID_FIELD", teamBase + ".cardHeat.values",
                                     "cardHeat values must be objects");
                            continue;
                        }
                        requireInt(value, "id", teamBase + ".cardHeat.values", true);
                        for (const char* field : {"upperLimit", "lowerLimit", "value", "changeValue"})
                        {
                            requireInt(value, field, teamBase + ".cardHeat.values", false);
                        }
                    }
                }
            }
        }
        if (const auto itemIt = teamIt->find("itemSkillGroup"); itemIt != teamIt->end() && !itemIt->is_null())
        {
            if (!itemIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".itemSkillGroup", "itemSkillGroup must be an object");
            }
            else if (const auto listIt = itemIt->find("itemSkillInfos");
                     listIt != itemIt->end() && !listIt->is_null())
            {
                if (!listIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + ".itemSkillGroup.itemSkillInfos",
                             "itemSkillInfos must be an array");
                }
                else
                {
                    for (const Json& item : *listIt)
                    {
                        if (!item.is_object())
                        {
                            AddError(result, "INVALID_FIELD", teamBase + ".itemSkillGroup.itemSkillInfos",
                                     "itemSkillInfos entries must be objects");
                            continue;
                        }
                        for (const char* field : {"skillId", "itemId", "cd", "count"})
                        {
                            requireInt(item, field, teamBase + ".itemSkillGroup.itemSkillInfos", false);
                        }
                    }
                }
            }
        }
        for (const char* musicKey : {"musicInfo", "rouge2MusicInfo"})
        {
            const auto musicIt = teamIt->find(musicKey);
            if (musicIt == teamIt->end() || musicIt->is_null())
            {
                continue;
            }
            if (!musicIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + "." + musicKey, "music info must be an object");
            }
            else
            {
                requireInt(*musicIt, "queueMax", teamBase + "." + musicKey, true);
                if (const auto notesIt = musicIt->find("musicNotes");
                    notesIt != musicIt->end() && !notesIt->is_null() && !notesIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + "." + musicKey + ".musicNotes",
                             "musicNotes must be an array");
                }
            }
            break;
        }
        if (const auto areaIt = teamIt->find("deviceArea"); areaIt != teamIt->end() && !areaIt->is_null())
        {
            if (!areaIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".deviceArea", "deviceArea must be an object");
            }
            else
            {
                for (const char* field : {"devices", "clientDeviceList", "powers", "clientPowerList", "showPowerList"})
                {
                    const auto fieldIt = areaIt->find(field);
                    if (fieldIt != areaIt->end() && !fieldIt->is_null() && !fieldIt->is_array())
                    {
                        AddError(result, "INVALID_FIELD", teamBase + ".deviceArea." + field,
                                 "deviceArea fields must be arrays");
                    }
                }
            }
        }
        if (const auto qteIt = teamIt->find("qteInfo"); qteIt != teamIt->end() && !qteIt->is_null())
        {
            if (!qteIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".qteInfo", "qteInfo must be an object");
            }
            else
            {
                requireInt(*qteIt, "max", teamBase + ".qteInfo", true);
                if (const auto energiesIt = qteIt->find("energies");
                    energiesIt != qteIt->end() && !energiesIt->is_null() && !energiesIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + ".qteInfo.energies", "energies must be an array");
                }
            }
        }
        if (const auto clueIt = teamIt->find("clueArea"); clueIt != teamIt->end() && !clueIt->is_null())
        {
            if (!clueIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".clueArea", "clueArea must be an object");
            }
            else if (const auto positionsIt = clueIt->find("cluePositions");
                     positionsIt != clueIt->end() && !positionsIt->is_null())
            {
                if (!positionsIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + ".clueArea.cluePositions",
                             "cluePositions must be an array");
                }
                else
                {
                    for (const Json& position : *positionsIt)
                    {
                        if (!position.is_object())
                        {
                            AddError(result, "INVALID_FIELD", teamBase + ".clueArea.cluePositions",
                                     "cluePositions entries must be objects");
                            continue;
                        }
                        requireInt(position, "position", teamBase + ".clueArea.cluePositions", false);
                        if (const auto cluesIt = position.find("clues");
                            cluesIt != position.end() && !cluesIt->is_null() && !cluesIt->is_array())
                        {
                            AddError(result, "INVALID_FIELD", teamBase + ".clueArea.cluePositions.clues",
                                     "clues must be an array");
                        }
                    }
                }
            }
        }
        if (const auto bossIt = teamIt->find("assistBossInfo"); bossIt != teamIt->end() && !bossIt->is_null())
        {
            if (!bossIt->is_object())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".assistBossInfo", "assistBossInfo must be an object");
            }
            else
            {
                for (const char* field : {"currCd", "formId"})
                {
                    requireInt(*bossIt, field, teamBase + ".assistBossInfo", true);
                }
                const bool hasCdCfg = bossIt->contains("cdCfg") && !bossIt->at("cdCfg").is_null();
                const bool hasLegacyCfgCd = bossIt->contains("cfgCd") && !bossIt->at("cfgCd").is_null();
                if (!hasCdCfg && !hasLegacyCfgCd)
                {
                    AddError(result, "MISSING_FIELD", teamBase + ".assistBossInfo.cdCfg",
                             "field must be an integer");
                }
                else
                {
                    requireInt(*bossIt, hasCdCfg ? "cdCfg" : "cfgCd", teamBase + ".assistBossInfo", true);
                }
                for (const char* field : {"roundUseLimit", "exceedUseFree", "type"})
                {
                    requireInt(*bossIt, field, teamBase + ".assistBossInfo", false);
                }
                if (const auto skillsIt = bossIt->find("skills");
                    skillsIt != bossIt->end() && !skillsIt->is_null() && !skillsIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", teamBase + ".assistBossInfo.skills",
                             "assistBossInfo.skills must be an array");
                }
            }
        }
        if (const auto finisherIt = teamIt->find("playerFinisherInfo");
            finisherIt != teamIt->end() && !finisherIt->is_null() && !finisherIt->is_object())
        {
            AddError(result, "INVALID_FIELD", teamBase + ".playerFinisherInfo",
                     "playerFinisherInfo must be an object or null");
        }
        if (const auto indicatorsIt = teamIt->find("indicators");
            indicatorsIt != teamIt->end() && !indicatorsIt->is_null())
        {
            if (!indicatorsIt->is_array())
            {
                AddError(result, "INVALID_FIELD", teamBase + ".indicators", "indicators must be an array");
            }
            else
            {
                for (const Json& indicator : *indicatorsIt)
                {
                    if (!indicator.is_object() || !indicator.contains("inticatorId") ||
                        !(indicator.at("inticatorId").is_string() || IsInt(indicator.at("inticatorId"))))
                    {
                        AddError(result, "INVALID_FIELD", teamBase + ".indicators",
                                 "indicators need inticatorId and num");
                        continue;
                    }
                    requireInt(indicator, "num", teamBase + ".indicators", true);
                }
            }
        }
    }
    if (const auto finishIt = fight.find("isFinish");
        finishIt == fight.end() || !finishIt->is_boolean())
    {
        AddError(result, "MISSING_FIELD", path + ".isFinish", "fight.isFinish (boolean) is required");
    }
    requireInt(fight, "progress", path, true);
    requireInt(fight, "progressMax", path, true);
    if (const auto paramIt = fight.find("param"); paramIt == fight.end() || !paramIt->is_array())
    {
        AddError(result, "MISSING_FIELD", path + ".param", "fight.param array is required");
    }
    else
    {
        for (const Json& entry : *paramIt)
        {
            if (!entry.is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".param", "param entries must be objects");
                continue;
            }
            requireInt(entry, "key", path + ".param", true);
            requireInt(entry, "value", path + ".param", true);
        }
    }
    if (const auto listIt = fight.find("progressList"); listIt == fight.end() || !listIt->is_array())
    {
        AddError(result, "MISSING_FIELD", path + ".progressList", "fight.progressList array is required");
    }
    else
    {
        for (const Json& entry : *listIt)
        {
            if (!entry.is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".progressList", "progress entries must be objects");
                continue;
            }
            for (const char* field : {"id", "max", "value", "showId"})
            {
                requireInt(entry, field, path + ".progressList", true);
            }
        }
    }
    if (const auto boxIt = fight.find("fightTaskBox"); boxIt != fight.end() && !boxIt->is_null())
    {
        if (!boxIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".fightTaskBox", "fightTaskBox must be an object");
        }
        else if (const auto tasksIt = boxIt->find("tasks"); tasksIt != boxIt->end() && !tasksIt->is_null())
        {
            if (!tasksIt->is_array())
            {
                AddError(result, "INVALID_FIELD", path + ".fightTaskBox.tasks", "tasks must be an array");
            }
            else
            {
                for (const Json& task : *tasksIt)
                {
                    if (!task.is_object())
                    {
                        AddError(result, "INVALID_FIELD", path + ".fightTaskBox.tasks", "tasks must be objects");
                        continue;
                    }
                    requireInt(task, "taskId", path + ".fightTaskBox.tasks", true);
                }
            }
        }
    }
    if (const auto customIt = fight.find("customData"); customIt != fight.end() && !customIt->is_null())
    {
        if (!customIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".customData", "customData must be an array");
        }
        else
        {
            for (const Json& entry : *customIt)
            {
                if (!entry.is_object())
                {
                    AddError(result, "INVALID_FIELD", path + ".customData", "customData entries must be objects");
                    continue;
                }
                requireInt(entry, "type", path + ".customData", true);
                const auto dataIt = entry.find("data");
                if (dataIt == entry.end() || !dataIt->is_string())
                {
                    AddError(result, "MISSING_FIELD", path + ".customData.data",
                             "customData.data (string) is required");
                    continue;
                }
                const std::int64_t type = GetI(entry, "type");
                if (IsJsonCustomDataType(type))
                {
                    Json decoded;
                    try
                    {
                        decoded = Json::parse(dataIt->get<std::string>());
                    }
                    catch (...)
                    {
                        AddError(result, "INVALID_FIELD", path + ".customData.data",
                                 "customData.data must be valid JSON for this type");
                        continue;
                    }
                    if (type == 7 && decoded.is_object())
                    {
                        const auto relicIt = decoded.find("buffId2CheckRelicMap");
                        if (relicIt != decoded.end() && !relicIt->is_null())
                        {
                            if (!relicIt->is_string())
                            {
                                AddError(result, "INVALID_FIELD",
                                         path + ".customData.data.buffId2CheckRelicMap",
                                         "buffId2CheckRelicMap must be a JSON string");
                            }
                            else if (!relicIt->get<std::string>().empty())
                            {
                                try
                                {
                                    (void)Json::parse(relicIt->get<std::string>());
                                }
                                catch (...)
                                {
                                    AddError(result, "INVALID_FIELD",
                                             path + ".customData.data.buffId2CheckRelicMap",
                                             "buffId2CheckRelicMap must contain valid JSON");
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    for (const char* field :
         {"version", "maxRound", "curRound", "curWave", "battleId", "episodeId", "fightActType"})
    {
        requireInt(fight, field, path, false);
    }
    if (const auto it = fight.find("isRecord");
        it != fight.end() && !it->is_null() && !it->is_boolean())
    {
        AddError(result, "INVALID_FIELD", path + ".isRecord", "isRecord must be a boolean");
    }
    if (const auto it = fight.find("lastChangeHeroUid");
        it != fight.end() && !it->is_null() && !it->is_string() && !IsInt(*it))
    {
        AddError(result, "INVALID_FIELD", path + ".lastChangeHeroUid",
                 "lastChangeHeroUid must be a string or integer");
    }
    if (const auto it = fight.find("magicCircle"); it != fight.end() && !it->is_null())
    {
        if (!it->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".magicCircle", "magicCircle must be an object or null");
        }
        else
        {
            ValidateMagicCircleInfoFields(*it, path + ".magicCircle", result);
        }
    }
}

void ApplyFightSnapshot(BattleRuntime& work, const Json& fight, bool restoreSavedFields)
{
    if (!fight.is_object())
    {
        return;
    }
    const auto attackerIt = fight.find("attacker");
    const auto defenderIt = fight.find("defender");
    if (attackerIt == fight.end() || defenderIt == fight.end() || !attackerIt->is_object() ||
        !defenderIt->is_object())
    {
        return;
    }
    const Json& attacker = *attackerIt;
    const Json& defender = *defenderIt;

    const std::vector<EntityRuntime> previousEntities = work.entities;
    std::vector<EntityRuntime> nextEntities;
    const auto appendEntity = [&nextEntities](const Json& info, const std::string& team, const char* listType) {
        if (!info.is_object())
        {
            return;
        }
        EntityRuntime entity = EntityFromInfoPayload(info, team);
        entity.listType = listType;
        entity.isSub = entity.listType == "sub";
        if (entity.entityId.empty())
        {
            return;
        }
        const auto existing = std::find_if(nextEntities.begin(), nextEntities.end(),
                                           [&entity](const EntityRuntime& current) {
                                               return current.entityId == entity.entityId;
                                           });
        if (existing != nextEntities.end())
        {
            *existing = std::move(entity);
        }
        else
        {
            nextEntities.push_back(std::move(entity));
        }
    };
    const auto appendList = [&appendEntity](const Json& teamData, const char* key, const std::string& team,
                                            const char* listType) {
        const auto listIt = teamData.find(key);
        if (listIt == teamData.end() || !listIt->is_array())
        {
            return;
        }
        for (const Json& info : *listIt)
        {
            appendEntity(info, team, listType);
        }
    };
    const auto appendOne = [&appendEntity](const Json& teamData, const char* key, const std::string& team,
                                           const char* listType) {
        const auto it = teamData.find(key);
        if (it != teamData.end() && it->is_object())
        {
            appendEntity(*it, team, listType);
        }
    };

    appendOne(attacker, "playerEntity", "ally", "player");
    appendList(attacker, "entitys", "ally", "normal");
    appendList(attacker, "subEntitys", "ally", "sub");
    appendList(attacker, "spEntitys", "ally", "sp");
    appendList(attacker, "spFightEntities", "ally", "spFight");
    appendOne(attacker, "assistBoss", "ally", "assistBoss");
    appendOne(attacker, "emitter", "ally", "emitter");
    appendOne(attacker, "vorpalith", "ally", "vorpalith");
    appendOne(defender, "playerEntity", "enemy", "player");
    appendList(defender, "entitys", "enemy", "normal");
    appendList(defender, "subEntitys", "enemy", "sub");
    appendList(defender, "spEntitys", "enemy", "sp");
    appendList(defender, "spFightEntities", "enemy", "spFight");
    appendOne(defender, "emitter", "enemy", "emitter");
    work.entities = std::move(nextEntities);
    const auto optionalListPreserved = [&attacker, &defender](const EntityRuntime& oldEntity) {
        const Json& teamData = oldEntity.team == "ally" ? attacker : defender;
        const char* key = nullptr;
        if (oldEntity.listType == "player")
        {
            key = "playerEntity";
        }
        else if (oldEntity.team == "ally" && oldEntity.listType == "assistBoss")
        {
            key = "assistBoss";
        }
        else if (oldEntity.listType == "emitter")
        {
            key = "emitter";
        }
        else if (oldEntity.team == "ally" && oldEntity.listType == "vorpalith")
        {
            key = "vorpalith";
        }
        if (key == nullptr || !oldEntity.inList)
        {
            return false;
        }
        const auto it = teamData.find(key);
        return it == teamData.end() || it->is_null();
    };
    for (const EntityRuntime& oldEntity : previousEntities)
    {
        const auto existing =
            std::find_if(work.entities.begin(), work.entities.end(), [&oldEntity](const EntityRuntime& current) {
                return current.entityId == oldEntity.entityId;
            });
        if (existing == work.entities.end())
        {
            EntityRuntime retired = oldEntity;
            if (!optionalListPreserved(oldEntity))
            {
                retired.inList = false;
                retired.isSub = false;
            }
            work.entities.push_back(std::move(retired)); // entityDataDic keeps entries removed from all lists
        }
    }

    const auto normalizeMusic = [](const Json& info) -> Json {
        Json type2SkillIdStr = nullptr;
        if (const auto it = info.find("type2SkillIdStr"); it != info.end() && !it->is_null())
        {
            type2SkillIdStr = *it;
        }
        Json type2SkillId = Json::object();
        if (const auto it = info.find("type2SkillId"); it != info.end() && it->is_object())
        {
            type2SkillId = *it;
        }
        const auto notesIt = info.find("musicNotes");
        Json notes = (notesIt != info.end() && notesIt->is_array()) ? *notesIt : Json::array();
        return Json{{"queueMax", GetI(info, "queueMax")},
                    {"musicNotes", std::move(notes)},
                    {"type2SkillIdStr", std::move(type2SkillIdStr)},
                    {"type2SkillId", std::move(type2SkillId)}};
    };
    const auto applyTeamData = [&normalizeMusic](BattleRuntime& state, const Json& teamData, int teamType) {
        if (const auto poolIt = teamData.find("bloodPool"); poolIt != teamData.end() && poolIt->is_object())
        {
            state.bloodPoolByTeam[teamType] = BloodPoolState{GetI(*poolIt, "value"), GetI(*poolIt, "max")};
        }
        if (const auto scaleIt = teamData.find("heatScale"); scaleIt != teamData.end() && scaleIt->is_object())
        {
            state.heatScaleByTeam[teamType] =
                HeatScaleState{GetI(*scaleIt, "value"), GetI(*scaleIt, "max"), GetI(*scaleIt, "crystal")};
        }
        state.cardHeat.erase(teamType);
        if (const auto heatIt = teamData.find("cardHeat");
            heatIt != teamData.end() && heatIt->is_object())
        {
            if (const auto valuesIt = heatIt->find("values");
                valuesIt != heatIt->end() && valuesIt->is_array())
            {
                for (const Json& value : *valuesIt)
                {
                    if (!value.is_object())
                    {
                        continue;
                    }
                    const std::int64_t id = GetI(value, "id");
                    state.cardHeat[teamType][id] =
                        CardHeatValueState{id, GetI(value, "upperLimit"), GetI(value, "lowerLimit"),
                                           GetI(value, "value"), GetI(value, "changeValue")};
                }
            }
        }
        state.itemSkillInfos.erase(teamType);
        if (const auto groupIt = teamData.find("itemSkillGroup");
            groupIt != teamData.end() && groupIt->is_object())
        {
            if (const auto listIt = groupIt->find("itemSkillInfos");
                listIt != groupIt->end() && listIt->is_array())
            {
                auto& items = state.itemSkillInfos[teamType];
                for (const Json& item : *listIt)
                {
                    if (!item.is_object())
                    {
                        continue;
                    }
                    items.push_back(ItemSkillState{GetI(item, "skillId"), GetI(item, "itemId"), GetI(item, "cd"),
                                                   GetI(item, "count")});
                }
            }
        }
        if (const auto areaIt = teamData.find("deviceArea");
            areaIt != teamData.end() && areaIt->is_object())
        {
            Json area = *areaIt;
            for (const char* field : {"powers", "clientPowerList", "showPowerList"})
            {
                if (const auto fieldIt = area.find(field); fieldIt == area.end() || !fieldIt->is_array())
                {
                    area[field] = Json::array();
                }
            }
            RecomputeDeviceShowPowers(area);
            state.deviceArea[teamType] = std::move(area);
        }
        else
        {
            state.deviceArea.erase(teamType);
        }
        if (const auto qteIt = teamData.find("qteInfo");
            qteIt != teamData.end() && qteIt->is_object())
        {
            const auto energiesIt = qteIt->find("energies");
            Json normalized = Json{{"max", GetI(*qteIt, "max")},
                                   {"energies", (energiesIt != qteIt->end() && energiesIt->is_array())
                                                    ? *energiesIt
                                                    : Json::array()},
                                   {"threshold", GetI(*qteIt, "threshold")},
                                   {"status", GetI(*qteIt, "status")}};
            if (const auto realIt = qteIt->find("realMax");
                realIt != qteIt->end() && !realIt->is_null())
            {
                normalized["realMax"] = *realIt;
            }
            else
            {
                normalized["realMax"] = nullptr;
            }
            state.qteInfo[teamType] = std::move(normalized);
        }
        else
        {
            state.qteInfo.erase(teamType);
        }
        if (const auto clueIt = teamData.find("clueArea");
            clueIt != teamData.end() && clueIt->is_object())
        {
            auto& positions = state.clueArea[teamType];
            positions.clear();
            if (const auto posList = clueIt->find("cluePositions");
                posList != clueIt->end() && posList->is_array())
            {
                for (const Json& positionEntry : *posList)
                {
                    if (!positionEntry.is_object())
                    {
                        continue;
                    }
                    const std::int64_t position = GetI(positionEntry, "position");
                    auto& clues = positions[position];
                    if (const auto cluesIt = positionEntry.find("clues");
                        cluesIt != positionEntry.end() && cluesIt->is_array())
                    {
                        for (const Json& clue : *cluesIt)
                        {
                            if (!clue.is_object())
                            {
                                continue;
                            }
                            Json uid = 0;
                            Json entityUid = 0;
                            Json clueId = 0;
                            if (const auto it = clue.find("uid"); it != clue.end() && !it->is_null())
                            {
                                uid = *it;
                            }
                            if (const auto it = clue.find("entityUid"); it != clue.end() && !it->is_null())
                            {
                                entityUid = *it;
                            }
                            if (const auto it = clue.find("clueId"); it != clue.end() && !it->is_null())
                            {
                                clueId = *it;
                            }
                            Json normalized = Json{{"uid", uid}, {"entityUid", entityUid}, {"clueId", clueId}};
                            const std::string key = BuffUidKey(normalized.at("uid"));
                            if (!key.empty())
                            {
                                clues[key] = std::move(normalized);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            state.clueArea.erase(teamType);
        }
        const Json* musicInfo = nullptr;
        for (const char* keyName : {"musicInfo", "rouge2MusicInfo"})
        {
            const auto musicIt = teamData.find(keyName);
            if (musicIt != teamData.end() && musicIt->is_object())
            {
                musicInfo = &*musicIt;
                break;
            }
        }
        if (musicInfo != nullptr)
        {
            state.rouge2MusicByTeam[teamType] = normalizeMusic(*musicInfo);
        }
    };
    applyTeamData(work, attacker, 1);
    applyTeamData(work, defender, 2);
    if (const auto myMusic = work.rouge2MusicByTeam.find(1); myMusic != work.rouge2MusicByTeam.end())
    {
        work.rouge2QueueMax = GetI(myMusic->second, "queueMax");
        work.rouge2ServerMusicNotes.clear();
        if (const auto notesIt = myMusic->second.find("musicNotes");
            notesIt != myMusic->second.end() && notesIt->is_array())
        {
            for (const Json& note : *notesIt)
            {
                work.rouge2ServerMusicNotes.push_back(note);
            }
        }
    }

    const std::int64_t savedFieldRound = work.fieldCurRound;
    std::optional<std::int64_t> savedParam18;
    if (const auto it = work.fightParams.find(18); it != work.fightParams.end())
    {
        savedParam18 = it->second;
    }
    if (const auto it = fight.find("isFinish"); it != fight.end() && it->is_boolean())
    {
        work.isFinish = it->get<bool>();
    }
    work.fieldVersion = static_cast<int>(GetI(fight, "version"));
    work.maxRound = GetI(fight, "maxRound");
    work.curWave = static_cast<int>(GetI(fight, "curWave"));
    work.battleId = GetI(fight, "battleId");
    work.episodeId = GetI(fight, "episodeId");
    work.isRecord = fight.value("isRecord", false);
    work.fightActType = (fight.contains("fightActType") && !fight.at("fightActType").is_null())
                            ? static_cast<int>(GetI(fight, "fightActType"))
                            : 1; // FightEnum.FightActType.Normal
    work.lastChangeHeroUid.reset();
    if (const auto uidIt = fight.find("lastChangeHeroUid");
        uidIt != fight.end() && !uidIt->is_null() && (uidIt->is_string() || IsInt(*uidIt)))
    {
        work.lastChangeHeroUid = EntityIdFromJson(*uidIt);
    }
    work.magicCircle.reset();
    if (const auto circleIt = fight.find("magicCircle");
        circleIt != fight.end() && circleIt->is_object())
    {
        work.magicCircle = *circleIt;
    }
    work.progress = GetI(fight, "progress");
    work.progressMax = GetI(fight, "progressMax");

    work.fightParams.clear();
    if (const auto paramIt = fight.find("param"); paramIt != fight.end() && paramIt->is_array())
    {
        for (const Json& entry : *paramIt)
        {
            if (entry.is_object())
            {
                work.fightParams[GetI(entry, "key")] = GetI(entry, "value");
            }
        }
    }
    if (restoreSavedFields && savedParam18.has_value())
    {
        work.fightParams[18] = *savedParam18;
    }
    else if (restoreSavedFields)
    {
        work.fightParams.erase(18);
    }

    work.progressDict.clear();
    if (const auto listIt = fight.find("progressList"); listIt != fight.end() && listIt->is_array())
    {
        for (const Json& entry : *listIt)
        {
            if (!entry.is_object())
            {
                continue;
            }
            ProgressState value;
            value.id = GetI(entry, "id");
            value.max = GetI(entry, "max");
            value.value = GetI(entry, "value");
            value.showId = GetI(entry, "showId");
            if (const auto skillIt = entry.find("skillId");
                skillIt != entry.end() && !skillIt->is_null() && IsInt(*skillIt))
            {
                value.skillId = GetI(entry, "skillId");
            }
            work.progressDict[value.id] = value;
        }
    }

    work.fightTasks.clear();
    if (const auto boxIt = fight.find("fightTaskBox"); boxIt != fight.end() && boxIt->is_object())
    {
        if (const auto tasksIt = boxIt->find("tasks"); tasksIt != boxIt->end() && tasksIt->is_array())
        {
            for (const Json& task : *tasksIt)
            {
                if (!task.is_object())
                {
                    continue;
                }
                const std::int64_t taskId = GetI(task, "taskId");
                Json normalized = Json::object();
                for (const char* field : {"taskId", "status", "values"})
                {
                    if (const auto fieldIt = task.find(field);
                        fieldIt != task.end() && !fieldIt->is_null())
                    {
                        normalized[field] = *fieldIt;
                    }
                }
                work.fightTasks[taskId] = std::move(normalized);
            }
        }
    }

    work.customDataByType.clear();
    work.survivalHeroHealth.clear();
    if (const auto customIt = fight.find("customData"); customIt != fight.end() && customIt->is_array())
    {
        for (const Json& entry : *customIt)
        {
            if (!entry.is_object())
            {
                continue;
            }
            const std::int64_t type = GetI(entry, "type");
            const auto dataIt = entry.find("data");
            if (dataIt == entry.end() || !dataIt->is_string())
            {
                continue;
            }
            Json data;
            try
            {
                data = IsJsonCustomDataType(type) ? Json::parse(dataIt->get<std::string>()) : *dataIt;
            }
            catch (...)
            {
                continue;
            }
            work.customDataByType[static_cast<int>(type)] = data;
        }
    }
    work.rouge2BuffId2RelicDict.reset();
    if (const auto rogueIt = work.customDataByType.find(7);
        rogueIt != work.customDataByType.end() && rogueIt->second.is_object())
    {
        const auto relicIt = rogueIt->second.find("buffId2CheckRelicMap");
        if (relicIt != rogueIt->second.end() && relicIt->is_string() &&
            !relicIt->get<std::string>().empty())
        {
            try
            {
                work.rouge2BuffId2RelicDict = Json::parse(relicIt->get<std::string>());
            }
            catch (...)
            {
            }
        }
    }
    if (const auto survivalIt = work.customDataByType.find(4);
        survivalIt != work.customDataByType.end() && survivalIt->second.is_object())
    {
        const auto healthIt = survivalIt->second.find("hero2Health");
        if (healthIt != survivalIt->second.end() && healthIt->is_object())
        {
            for (const auto& [modelKey, value] : healthIt->items())
            {
                try
                {
                    work.survivalHeroHealth[std::stoll(modelKey)] = value.get<std::int64_t>();
                }
                catch (...)
                {
                }
            }
        }
    }

    const auto loadIndicators = [](const Json& teamData, std::map<std::int64_t, std::int64_t>& target) {
        target.clear();
        const auto indicatorsIt = teamData.find("indicators");
        if (indicatorsIt == teamData.end() || !indicatorsIt->is_array())
        {
            return;
        }
        for (const Json& indicator : *indicatorsIt)
        {
            if (!indicator.is_object() || !indicator.contains("inticatorId"))
            {
                continue;
            }
            std::int64_t id = 0;
            const Json& idValue = indicator.at("inticatorId");
            if (!TryInt64(idValue, id) && idValue.is_string())
            {
                (void)ParseInt64Text(idValue.get<std::string>(), id);
            }
            target[id] = GetI(indicator, "num");
        }
    };
    loadIndicators(attacker, work.indicatorDict);
    loadIndicators(defender, work.enemyIndicatorDict);

    work.playerFinisherInfo.reset();
    if (const auto finisherIt = attacker.find("playerFinisherInfo");
        finisherIt != attacker.end() && finisherIt->is_object())
    {
        work.playerFinisherInfo = *finisherIt;
    }

    if (const auto bossIt = attacker.find("assistBossInfo");
        bossIt != attacker.end() && bossIt->is_object())
    {
        Json skills = Json::array();
        if (const auto skillsIt = bossIt->find("skills"); skillsIt != bossIt->end() && skillsIt->is_array())
        {
            for (const Json& skill : *skillsIt)
            {
                if (!skill.is_object())
                {
                    continue;
                }
                Json normalized = Json::object();
                for (const char* field : {"skillId", "needPower", "powerLow", "powerHigh"})
                {
                    if (const auto fieldIt = skill.find(field);
                        fieldIt != skill.end() && !fieldIt->is_null())
                    {
                        normalized[field] = *fieldIt;
                    }
                }
                skills.push_back(std::move(normalized));
            }
        }
        std::stable_sort(skills.begin(), skills.end(), [](const Json& a, const Json& b) {
            return GetI(a, "powerLow") < GetI(b, "powerLow");
        });
        const std::int64_t cdCfg = bossIt->contains("cdCfg") && !bossIt->at("cdCfg").is_null()
                                       ? GetI(*bossIt, "cdCfg")
                                       : GetI(*bossIt, "cfgCd");
        Json bossInfo = Json{{"currCd", GetI(*bossIt, "currCd")},
                             {"cdCfg", cdCfg},
                             {"cfgCd", cdCfg},
                             {"formId", GetI(*bossIt, "formId")},
                             {"roundUseLimit", GetI(*bossIt, "roundUseLimit")},
                             {"exceedUseFree", GetI(*bossIt, "exceedUseFree")},
                             {"type", GetI(*bossIt, "type")},
                             {"params",
                              (bossIt->contains("params") && !bossIt->at("params").is_null())
                                  ? bossIt->at("params")
                                  : Json(nullptr)},
                             {"skills", std::move(skills)}};
        work.paTaCurrCd = GetI(*bossIt, "currCd");
        work.paTaBossInfo = std::move(bossInfo);
        work.paTaPreUsePower = 0;
        work.paTaPreCostCd = 0;
        work.paTaUseCardCount = 0;
    }

    work.asfdMySideEnergy = GetI(attacker, "energy");
    work.asfdEnemySideEnergy = GetI(defender, "energy");
    if (const auto emitterIt = attacker.find("emitterInfo");
        emitterIt != attacker.end() && emitterIt->is_object())
    {
        work.asfdEmitterMyEnergy = GetI(*emitterIt, "energy");
    }
    if (const auto emitterIt = defender.find("emitterInfo");
        emitterIt != defender.end() && emitterIt->is_object())
    {
        work.asfdEmitterEnemyEnergy = GetI(*emitterIt, "energy");
    }
    work.fieldCurRound = restoreSavedFields ? savedFieldRound : GetI(fight, "curRound");
}

void ValidateEffect(const Json& effect, const std::string& path, int version, const CardRuleTable& rules,
                    const std::map<std::string, std::size_t>& entityIndex, ReplayResult& result)
{
    if (!effect.is_object())
    {
        AddError(result, "INVALID_FIELD", path, "actEffect item must be an object");
        return;
    }
    std::int64_t effectTypeI = 0;
    if (const auto it = effect.find("effectType"); it == effect.end() || !TryInt64(*it, effectTypeI))
    {
        AddError(result, "MISSING_FIELD", path + ".effectType", "effectType is required (integer)");
        return;
    }
    const int effectType = static_cast<int>(effectTypeI);
    if (effectType == 133 || effectType == 155 || effectType == 196)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 85)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr", "cardInfoList"},
                       path, result.ignoredFields);
    }
    else if (effectType == 154 || effectType == 274 || effectType == 276 || effectType == 360)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "cardInfoList"},
                       path, result.ignoredFields);
    }
    else if (effectType == 283)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "playerFinisherInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 206 || effectType == 207 || effectType == 208)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 308)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "cardHeatValue"},
                       path, result.ignoredFields);
    }
    else if (effectType == 134)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "summoned"},
                       path, result.ignoredFields);
    }
    else if (effectType == 135 || effectType == 136)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveId"},
                       path, result.ignoredFields);
    }
    else if (effectType == 323)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "fightTasks"},
                       path, result.ignoredFields);
    }
    else if (effectType >= 384 && effectType <= 387)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "qteInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 390 || effectType == 391)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "cluePosition"},
                       path, result.ignoredFields);
    }
    else if (effectType == 251 || effectType == 256)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "buffActId", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 273)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "cardInfoList"},
                       path, result.ignoredFields);
    }
    else if (effectType == 361)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "rouge2MusicInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 265)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "assistBossInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 372)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "deviceAreaInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 374)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 1002)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 280)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "emitterInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 322)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 162)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "fightStep"},
                       path, result.ignoredFields);
    }
    else if (effectType == 107)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "deviceAreaInfo"},
                       path, result.ignoredFields);
    }
    else if (effectType == 244)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveStr"},
                       path, result.ignoredFields);
    }
    else if (effectType == 138 || effectType == 140 || effectType == 340)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "magicCircle"},
                       path, result.ignoredFields);
    }
    else if (effectType == 139)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "reserveId", "magicCircle"},
                       path, result.ignoredFields);
    }
    else if (effectType == 333 || effectType == 334 || effectType == 335)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "configEffect"},
                       path, result.ignoredFields);
    }
    else if (effectType == 337)
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "fight"},
                       path, result.ignoredFields);
    }
    else if (IsBuffEffect(effectType))
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo", "buff"},
                       path, result.ignoredFields);
    }
    else
    {
        CollectIgnored(effect,
                       {"effectType", "targetId", "effectNum", "effectNum1", "teamType", "entity", "cardInfo",
                        "hurtInfo"},
                       path, result.ignoredFields);
    }
    const bool supported = IsSupportedEffect(effectType);
    if (!supported)
    {
        AddError(result, "UNSUPPORTED_EFFECT", path + ".effectType",
                 "effectType " + std::to_string(effectType) + " is not in the v1 whitelist");
        return;
    }
    if (IsPresentationOnlyEffect(effectType))
    {
        // No playEffectN and the work handler only drives client presentation;
        // extra payload fields were recorded by CollectIgnored above.
        return;
    }
    if (IsNoopEffect(effectType))
    {
        // The original playEffectN body is empty; any accompanying payload is
        // ignored by the client calculator (already recorded as ignoredFields).
        return;
    }
    // state-changing payloads the v1 handlers do not implement -> fail closed.
    for (const char* key : {"buff", "summoned", "magicCircle", "cardInfoList", "fightTasks", "buffActInfo",
                            "deviceAreaInfo", "emitterInfo", "playerFinisherInfo", "powerInfo"})
    {
        if (std::string(key) == "buff" && (IsBuffEffect(effectType) || effectType == 214))
        {
            continue;
        }
        if (std::string(key) == "powerInfo" && effectType == 295)
        {
            continue;
        }
        if (std::string(key) == "buffActInfo" && effectType == 350)
        {
            continue;
        }
        if (std::string(key) == "magicCircle" &&
            (effectType == 138 || effectType == 139 || effectType == 140 || effectType == 340))
        {
            continue;
        }
        if (std::string(key) == "cardInfoList" &&
            (effectType == 85 || effectType == 154 || effectType == 274 || effectType == 276 ||
             effectType == 360 || effectType == 247 || effectType == 248 || effectType == 273))
        {
            continue;
        }
        if (std::string(key) == "playerFinisherInfo" && effectType == 283)
        {
            continue;
        }
        if (std::string(key) == "summoned" && effectType == 134)
        {
            continue;
        }
        if (std::string(key) == "fightTasks" && effectType == 323)
        {
            continue;
        }
        if (std::string(key) == "deviceAreaInfo" && (effectType == 372 || effectType == 107))
        {
            continue;
        }
        if (std::string(key) == "emitterInfo" && effectType == 280)
        {
            continue;
        }
        const auto it = effect.find(key);
        if (it == effect.end() || it->is_null())
        {
            continue;
        }
        const bool emptyArray = it->is_array() && it->empty();
        if (!emptyArray)
        {
            AddError(result, "UNSUPPORTED_EFFECT_PAYLOAD", path + "." + key,
                     std::string("non-empty '") + key + "' payload is not supported in v1");
        }
    }
    if (const auto it = effect.find("hurtInfo"); it != effect.end() && !it->is_null())
    {
        ValidateHurtInfo(*it, path + ".hurtInfo", result);
    }

    const auto hasTargetId = [&](std::string& outId) -> bool {
        const auto it = effect.find("targetId");
        if (it == effect.end() || !it->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".targetId", "targetId (string) is required");
            return false;
        }
        outId = it->get<std::string>();
        return true;
    };
    const auto requireEntity = [&](const std::string& id, const std::string& at) -> bool {
        if (entityIndex.find(id) == entityIndex.end())
        {
            AddError(result, "UNKNOWN_ENTITY", at, "unknown entity: " + id);
            return false;
        }
        return true;
    };
    const auto checkTeamType = [&]() -> bool {
        // returns false when the effect must be skipped (EnemySide hand effect)
        if (version < 1)
        {
            return true;
        }
        std::int64_t teamType = 0;
        const auto it = effect.find("teamType");
        if (it == effect.end() || !TryInt64(*it, teamType))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "teamType is required for hand-card effects when fightVersion >= 1");
            return false;
        }
        if (teamType != 1 && teamType != 2)
        {
            AddError(result, "INVALID_FIELD", path + ".teamType", "teamType must be 1 (MySide) or 2 (EnemySide)");
            return false;
        }
        return teamType == 1;
    };

    switch (effectType)
    {
    case 5:
    case 6:
    case 7:
    case 56:
    case 167: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        const auto buffIt = effect.find("buff");
        if (buffIt == effect.end() || !buffIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".buff", "buff object is required for effect 5/6/7/56");
            break;
        }
        const auto uidIt = buffIt->find("uid");
        if (uidIt == buffIt->end() ||
            !(uidIt->is_string() || uidIt->is_number_integer()))
        {
            AddError(result, "MISSING_FIELD", path + ".buff.uid", "buff.uid (string or integer) is required");
        }
        if (const auto idIt = buffIt->find("buffId"); idIt != buffIt->end())
        {
            std::int64_t buffId = 0;
            if (!TryInt64(*idIt, buffId))
            {
                AddError(result, "INVALID_FIELD", path + ".buff.buffId", "buff.buffId must be an integer");
            }
        }
        break;
    }
    case 2:
    case 3:
    case 4:
    case 9:
    case 12:
    case 18:
    case 25:
    case 130:
    case 131:
    case 38:
    case 40:
    case 41:
    case 57:
    case 62:
    case 108:
    case 109:
    case 110:
    case 111:
    case 192:
    case 193:
    case 195:
    case 202:
    case 228:
    case 235:
    case 236:
    case 253:
    case 263:
    case 264:
    case 267:
    case 268:
    case 282:
    case 271:
    case 97:
    case 174:
    case 214:
    case 368:
    case 91:
    case 113:
    case 127:
    case 128:
    case 295:
    case 369:
    case 370:
    case 375:
    case 389:
    case 314: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        if (const auto it = effect.find("effectNum"); it != effect.end())
        {
            std::int64_t v = 0;
            if (!TryInt64(*it, v))
            {
                AddError(result, "INVALID_FIELD", path + ".effectNum", "effectNum must be an integer");
            }
        }
        if (effectType == 369 || effectType == 370)
        {
            const auto reserveIt = effect.find("reserveStr");
            std::int64_t point = 0;
            std::int64_t value = 0;
            if (reserveIt == effect.end() || !reserveIt->is_string() ||
                !ParseCommaInt64Pair(reserveIt->get<std::string>(), point, value))
            {
                AddError(result, "INVALID_FIELD", path + ".reserveStr",
                         "effect 369/370 reserveStr must be 'toughnessPoint,toughnessValue' integers");
            }
        }
        if (effectType == 368)
        {
            const auto reserveIt = effect.find("reserveStr");
            std::vector<std::int64_t> weakCareers;
            if (reserveIt == effect.end() || !reserveIt->is_string() ||
                !ParseCommaInt64List(reserveIt->get<std::string>(), weakCareers))
            {
                AddError(result, "INVALID_FIELD", path + ".reserveStr",
                         "effect 368 reserveStr must be a comma-separated integer list");
            }
        }
        if (effectType == 375)
        {
            if (const auto reserveIt = effect.find("reserveStr"); reserveIt != effect.end())
            {
                if (!reserveIt->is_string())
                {
                    AddError(result, "INVALID_FIELD", path + ".reserveStr",
                             "effect 375 reserveStr must be a string");
                }
                else if (!reserveIt->get<std::string>().empty())
                {
                    const std::string text = reserveIt->get<std::string>();
                    const std::size_t bar = text.find('|');
                    const std::string first = bar == std::string::npos ? text : text.substr(0, bar);
                    std::int64_t point = 0;
                    std::int64_t value = 0;
                    if (!ParseCommaInt64Pair(first, point, value))
                    {
                        AddError(result, "INVALID_FIELD", path + ".reserveStr",
                                 "effect 375 non-empty reserveStr must start with 'toughnessPoint,toughnessValue'");
                    }
                }
            }
        }
        if (effectType == 214)
        {
            if (const auto buffIt = effect.find("buff"); buffIt != effect.end() && !buffIt->is_null())
            {
                if (!buffIt->is_object())
                {
                    AddError(result, "INVALID_FIELD", path + ".buff", "effect 214 buff must be an object");
                }
                else
                {
                    const auto uidIt = buffIt->find("uid");
                    if (uidIt == buffIt->end() || !(uidIt->is_string() || uidIt->is_number_integer()))
                    {
                        AddError(result, "MISSING_FIELD", path + ".buff.uid",
                                 "effect 214 buff.uid (string or integer) is required");
                    }
                    if (const auto idIt = buffIt->find("buffId"); idIt != buffIt->end())
                    {
                        std::int64_t buffId = 0;
                        if (!TryInt64(*idIt, buffId))
                        {
                            AddError(result, "INVALID_FIELD", path + ".buff.buffId",
                                     "effect 214 buff.buffId must be an integer");
                        }
                    }
                }
            }
        }
        if (effectType == 127 || effectType == 128)
        {
            std::int64_t powerId = 0;
            const auto configIt = effect.find("configEffect");
            if (configIt == effect.end() || !TryInt64(*configIt, powerId))
            {
                AddError(result, "MISSING_FIELD", path + ".configEffect",
                         "effect 127/128 configEffect (powerId) must be an integer");
            }
        }
        if (effectType == 295)
        {
            const auto infoIt = effect.find("powerInfo");
            if (infoIt == effect.end() || !infoIt->is_object())
            {
                AddError(result, "MISSING_FIELD", path + ".powerInfo",
                         "effect 295 powerInfo object is required");
            }
            else
            {
                for (const char* key : {"powerId", "num", "max"})
                {
                    std::int64_t value = 0;
                    const auto field = infoIt->find(key);
                    if (field == infoIt->end() || !TryInt64(*field, value))
                    {
                        AddError(result, "INVALID_FIELD", path + ".powerInfo." + key,
                                 std::string("powerInfo.") + key + " must be an integer");
                    }
                }
            }
        }
        break;
    }
    case 77: {
        std::int64_t v = 0;
        const auto it = effect.find("effectNum");
        if (it == effect.end() || !TryInt64(*it, v))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum", "effectNum is required for effect 77");
        }
        break;
    }
    case 291:
    case 356:
    case 354: {
        if (const auto it = effect.find("effectNum"); it != effect.end())
        {
            std::int64_t v = 0;
            if (!TryInt64(*it, v))
            {
                AddError(result, "INVALID_FIELD", path + ".effectNum", "effectNum must be an integer");
            }
        }
        break;
    }
    case 188:
    case 189:
    case 190:
    case 272: {
        std::int64_t value = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, value))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effectNum must be an integer for effect 188/189/190/272");
        }
        break;
    }
    case 283: {
        if (const auto infoIt = effect.find("playerFinisherInfo");
            infoIt != effect.end() && !infoIt->is_null() && !infoIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".playerFinisherInfo",
                     "effect 283 playerFinisherInfo must be an object or null");
        }
        break;
    }
    case 206:
    case 207:
    case 208: {
        if (effectType != 206)
        {
            std::int64_t position = 0;
            const auto numIt = effect.find("effectNum");
            if (numIt == effect.end() || !TryInt64(*numIt, position))
            {
                AddError(result, "MISSING_FIELD", path + ".effectNum",
                         "effect 207/208 effectNum (position) must be an integer");
            }
        }
        if (const auto targetIt = effect.find("targetId");
            targetIt != effect.end() && !targetIt->is_null() && !targetIt->is_string())
        {
            AddError(result, "INVALID_FIELD", path + ".targetId", "effect 206/207/208 targetId must be a string");
        }
        if (const auto reserveIt = effect.find("reserveStr");
            reserveIt != effect.end() && !reserveIt->is_null() && !reserveIt->is_string())
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 206/207/208 reserveStr must be a string");
        }
        break;
    }
    case 252: {
        std::int64_t cd = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, cd))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 252 effectNum (assist boss skill CD) must be an integer");
        }
        break;
    }
    case 308: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 308 teamType must be 1 (MySide) or 2 (EnemySide)");
            break;
        }
        if (teamType != 1 && teamType != 2)
        {
            AddError(result, "INVALID_FIELD", path + ".teamType",
                     "effect 308 teamType must be 1 (MySide) or 2 (EnemySide)");
            break;
        }
        const auto heatIt = effect.find("cardHeatValue");
        if (heatIt == effect.end() || !heatIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".cardHeatValue",
                     "effect 308 cardHeatValue object is required");
            break;
        }
        std::int64_t id = 0;
        if (const auto idIt = heatIt->find("id"); idIt == heatIt->end() || !TryInt64(*idIt, id))
        {
            AddError(result, "MISSING_FIELD", path + ".cardHeatValue.id",
                     "effect 308 cardHeatValue.id must be an integer");
        }
        for (const char* field : {"upperLimit", "lowerLimit", "value", "changeValue"})
        {
            if (const auto fieldIt = heatIt->find(field);
                fieldIt != heatIt->end() && !fieldIt->is_null())
            {
                std::int64_t fieldValue = 0;
                if (!TryInt64(*fieldIt, fieldValue))
                {
                    AddError(result, "INVALID_FIELD", path + ".cardHeatValue." + field,
                             "effect 308 cardHeatValue fields must be integers");
                }
            }
        }
        break;
    }
    case 309: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 309 teamType must be 1 (MySide) or 2 (EnemySide)");
            break;
        }
        if (teamType != 1 && teamType != 2)
        {
            AddError(result, "INVALID_FIELD", path + ".teamType",
                     "effect 309 teamType must be 1 (MySide) or 2 (EnemySide)");
            break;
        }
        std::int64_t id = 0;
        std::int64_t delta = 0;
        const auto idIt = effect.find("effectNum");
        const auto deltaIt = effect.find("effectNum1");
        if (idIt == effect.end() || !TryInt64(*idIt, id))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 309 effectNum (cardHeat id) must be an integer");
        }
        if (deltaIt == effect.end() || !TryInt64(*deltaIt, delta))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum1",
                     "effect 309 effectNum1 (value delta) must be an integer");
        }
        break;
    }
    case 134: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        const auto summonedIt = effect.find("summoned");
        if (summonedIt != effect.end() && !summonedIt->is_null())
        {
            if (!summonedIt->is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".summoned",
                         "effect 134 summoned must be an object or null");
                break;
            }
            const auto uidIt = summonedIt->find("uid");
            if (uidIt == summonedIt->end() ||
                !(uidIt->is_string() || uidIt->is_number_integer()))
            {
                AddError(result, "MISSING_FIELD", path + ".summoned.uid",
                         "effect 134 summoned.uid (string or integer) is required");
            }
            for (const char* field : {"summonedId", "level"})
            {
                std::int64_t value = 0;
                const auto fieldIt = summonedIt->find(field);
                if (fieldIt == summonedIt->end() || !TryInt64(*fieldIt, value))
                {
                    AddError(result, "MISSING_FIELD", path + ".summoned." + field,
                             "effect 134 summoned fields must be integers");
                }
            }
            if (const auto fromIt = summonedIt->find("fromUid");
                fromIt != summonedIt->end() && !fromIt->is_null() &&
                !(fromIt->is_string() || fromIt->is_number_integer()))
            {
                AddError(result, "INVALID_FIELD", path + ".summoned.fromUid",
                         "effect 134 summoned.fromUid must be a string or integer");
            }
        }
        break;
    }
    case 135:
    case 136: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        const auto reserveIt = effect.find("reserveId");
        if (reserveIt == effect.end() || !(reserveIt->is_string() || reserveIt->is_number_integer()))
        {
            AddError(result, "MISSING_FIELD", path + ".reserveId",
                     "effect 135/136 reserveId (string or integer) is required");
        }
        if (effectType == 136)
        {
            std::int64_t delta = 0;
            const auto numIt = effect.find("effectNum");
            if (numIt == effect.end() || !TryInt64(*numIt, delta))
            {
                AddError(result, "MISSING_FIELD", path + ".effectNum",
                         "effect 136 effectNum (level delta) must be an integer");
            }
        }
        break;
    }
    case 275: {
        std::int64_t side = 0;
        std::int64_t delta = 0;
        const auto sideIt = effect.find("effectNum");
        const auto deltaIt = effect.find("effectNum1");
        if (sideIt == effect.end() || !TryInt64(*sideIt, side))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 275 effectNum (side) must be an integer");
        }
        if (deltaIt == effect.end() || !TryInt64(*deltaIt, delta))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum1",
                     "effect 275 effectNum1 (energy delta) must be an integer");
        }
        break;
    }
    case 323: {
        const auto tasksIt = effect.find("fightTasks");
        if (tasksIt == effect.end() || !tasksIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".fightTasks",
                     "effect 323 fightTasks array is required");
            break;
        }
        for (std::size_t i = 0; i < tasksIt->size(); ++i)
        {
            const Json& task = tasksIt->at(i);
            const std::string base = path + ".fightTasks[" + std::to_string(i) + "]";
            if (!task.is_object())
            {
                AddError(result, "INVALID_FIELD", base, "fightTasks entry must be an object");
                continue;
            }
            std::int64_t taskId = 0;
            if (const auto idIt = task.find("taskId"); idIt == task.end() || !TryInt64(*idIt, taskId))
            {
                AddError(result, "MISSING_FIELD", base + ".taskId", "fightTasks.taskId must be an integer");
            }
            if (const auto statusIt = task.find("status");
                statusIt != task.end() && !statusIt->is_null())
            {
                std::int64_t status = 0;
                if (!TryInt64(*statusIt, status))
                {
                    AddError(result, "INVALID_FIELD", base + ".status", "fightTasks.status must be an integer");
                }
            }
            if (const auto valuesIt = task.find("values");
                valuesIt != task.end() && !valuesIt->is_null() && !valuesIt->is_array())
            {
                AddError(result, "INVALID_FIELD", base + ".values", "fightTasks.values must be an array");
            }
        }
        break;
    }
    case 384:
    case 385:
    case 386:
    case 387: {
        if (const auto teamIt = effect.find("teamType");
            teamIt != effect.end() && !teamIt->is_null())
        {
            std::int64_t teamType = 0;
            if (!TryInt64(*teamIt, teamType) || (teamType != 0 && teamType != 1 && teamType != 2))
            {
                AddError(result, "INVALID_FIELD", path + ".teamType",
                         "effect 384/385/386/387 teamType must be 0, 1 or 2");
            }
        }
        const auto qteIt = effect.find("qteInfo");
        if (qteIt == effect.end() || qteIt->is_null())
        {
            break;
        }
        if (!qteIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".qteInfo", "effect 384/385/386/387 qteInfo must be an object");
            break;
        }
        std::int64_t max = 0;
        if (const auto maxIt = qteIt->find("max"); maxIt == qteIt->end() || !TryInt64(*maxIt, max))
        {
            AddError(result, "MISSING_FIELD", path + ".qteInfo.max", "qteInfo.max must be an integer");
        }
        const auto energiesIt = qteIt->find("energies");
        if (energiesIt == qteIt->end() || !energiesIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".qteInfo.energies", "qteInfo.energies must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < energiesIt->size(); ++i)
            {
                std::int64_t energy = 0;
                if (!TryInt64(energiesIt->at(i), energy))
                {
                    AddError(result, "INVALID_FIELD",
                             path + ".qteInfo.energies[" + std::to_string(i) + "]",
                             "qteInfo.energies entries must be integers");
                }
            }
        }
        for (const char* field : {"threshold", "status", "realMax"})
        {
            if (const auto fieldIt = qteIt->find(field);
                fieldIt != qteIt->end() && !fieldIt->is_null())
            {
                std::int64_t value = 0;
                if (!TryInt64(*fieldIt, value))
                {
                    AddError(result, "INVALID_FIELD", path + ".qteInfo." + field,
                             "qteInfo fields must be integers");
                }
            }
        }
        break;
    }
    case 390:
    case 391: {
        if (const auto teamIt = effect.find("teamType");
            teamIt != effect.end() && !teamIt->is_null())
        {
            std::int64_t teamType = 0;
            if (!TryInt64(*teamIt, teamType) || (teamType != 0 && teamType != 1 && teamType != 2))
            {
                AddError(result, "INVALID_FIELD", path + ".teamType",
                         "effect 390/391 teamType must be 0, 1 or 2");
            }
        }
        const auto clueIt = effect.find("cluePosition");
        if (clueIt == effect.end() || clueIt->is_null())
        {
            break;
        }
        if (!clueIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".cluePosition",
                     "effect 390/391 cluePosition must be an object");
            break;
        }
        if (const auto positionIt = clueIt->find("position");
            positionIt != clueIt->end() && !positionIt->is_null())
        {
            std::int64_t position = 0;
            if (!TryInt64(*positionIt, position))
            {
                AddError(result, "INVALID_FIELD", path + ".cluePosition.position",
                         "cluePosition.position must be an integer");
            }
        }
        const auto cluesIt = clueIt->find("clues");
        if (cluesIt == clueIt->end() || cluesIt->is_null())
        {
            break;
        }
        if (!cluesIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".cluePosition.clues",
                     "cluePosition.clues must be an array");
            break;
        }
        for (std::size_t i = 0; i < cluesIt->size(); ++i)
        {
            const Json& clue = cluesIt->at(i);
            const std::string base = path + ".cluePosition.clues[" + std::to_string(i) + "]";
            if (!clue.is_object())
            {
                AddError(result, "INVALID_FIELD", base, "clue entry must be an object");
                continue;
            }
            for (const char* field : {"uid", "entityUid"})
            {
                if (const auto fieldIt = clue.find(field);
                    fieldIt != clue.end() && !fieldIt->is_null() &&
                    !(fieldIt->is_string() || fieldIt->is_number_integer()))
                {
                    AddError(result, "INVALID_FIELD", base + "." + field,
                             "clue uid/entityUid must be a string or integer");
                }
            }
            if (const auto clueIdIt = clue.find("clueId");
                clueIdIt != clue.end() && !clueIdIt->is_null())
            {
                std::int64_t clueId = 0;
                if (!TryInt64(*clueIdIt, clueId))
                {
                    AddError(result, "INVALID_FIELD", base + ".clueId", "clue.clueId must be an integer");
                }
            }
        }
        break;
    }
    case 251:
    case 277:
    case 376: {
        if (effectType == 251)
        {
            if (const auto idIt = effect.find("buffActId"); idIt != effect.end() && !idIt->is_null())
            {
                std::int64_t progressId = 0;
                if (!TryInt64(*idIt, progressId))
                {
                    AddError(result, "INVALID_FIELD", path + ".buffActId", "effect 251 buffActId must be an integer");
                }
            }
        }
        std::int64_t first = 0;
        std::int64_t second = 0;
        const auto firstIt = effect.find("effectNum");
        if (firstIt == effect.end() || !TryInt64(*firstIt, first))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 251/277/376 effectNum must be an integer");
        }
        if (effectType != 251)
        {
            const auto secondIt = effect.find("effectNum1");
            if (secondIt == effect.end() || !TryInt64(*secondIt, second))
            {
                AddError(result, "MISSING_FIELD", path + ".effectNum1",
                         "effect 277/376 effectNum1 must be an integer");
            }
        }
        break;
    }
    case 256: {
        if (const auto idIt = effect.find("buffActId"); idIt != effect.end() && !idIt->is_null())
        {
            std::int64_t progressId = 0;
            if (!TryInt64(*idIt, progressId))
            {
                AddError(result, "INVALID_FIELD", path + ".buffActId", "effect 256 buffActId must be an integer");
            }
        }
        std::int64_t max = 0;
        std::int64_t effectNum1 = 0;
        const auto maxIt = effect.find("effectNum");
        const auto num1It = effect.find("effectNum1");
        if (maxIt == effect.end() || !TryInt64(*maxIt, max))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 256 effectNum must be an integer");
        }
        if (num1It == effect.end() || !TryInt64(*num1It, effectNum1))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum1",
                     "effect 256 effectNum1 must be an integer");
        }
        if (const auto reserveIt = effect.find("reserveStr");
            reserveIt != effect.end() && !reserveIt->is_null())
        {
            std::int64_t skillId = 0;
            if (!reserveIt->is_string() ||
                (!reserveIt->get<std::string>().empty() && !ParseInt64Text(reserveIt->get<std::string>(), skillId)))
            {
                AddError(result, "INVALID_FIELD", path + ".reserveStr",
                         "effect 256 reserveStr must be empty or a decimal integer string");
            }
        }
        break;
    }
    case 273: {
        const auto listIt = effect.find("cardInfoList");
        if (listIt == effect.end() || !listIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfoList",
                     "effect 273 cardInfoList array is required");
            break;
        }
        for (std::size_t i = 0; i < listIt->size(); ++i)
        {
            if (!listIt->at(i).is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".cardInfoList[" + std::to_string(i) + "]",
                         "effect 273 cardInfoList entries must be objects");
            }
        }
        break;
    }
    case 361: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 361 teamType must be 1 (MySide) or 2 (EnemySide)");
            break;
        }
        const auto infoIt = effect.find("rouge2MusicInfo");
        if (infoIt == effect.end() || !infoIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".rouge2MusicInfo",
                     "effect 361 rouge2MusicInfo object is required");
            break;
        }
        std::int64_t queueMax = 0;
        if (const auto maxIt = infoIt->find("queueMax"); maxIt == infoIt->end() || !TryInt64(*maxIt, queueMax))
        {
            AddError(result, "MISSING_FIELD", path + ".rouge2MusicInfo.queueMax",
                     "rouge2MusicInfo.queueMax must be an integer");
        }
        const auto notesIt = infoIt->find("musicNotes");
        if (notesIt == infoIt->end() || !notesIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".rouge2MusicInfo.musicNotes",
                     "rouge2MusicInfo.musicNotes must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < notesIt->size(); ++i)
            {
                if (!notesIt->at(i).is_object())
                {
                    AddError(result, "INVALID_FIELD",
                             path + ".rouge2MusicInfo.musicNotes[" + std::to_string(i) + "]",
                             "musicNotes entries must be objects");
                }
            }
        }
        if (const auto strIt = infoIt->find("type2SkillIdStr");
            strIt != infoIt->end() && !strIt->is_null() && !strIt->is_string())
        {
            AddError(result, "INVALID_FIELD", path + ".rouge2MusicInfo.type2SkillIdStr",
                     "type2SkillIdStr must be a string or null");
        }
        if (const auto mapIt = infoIt->find("type2SkillId");
            mapIt != infoIt->end() && !mapIt->is_null())
        {
            if (!mapIt->is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".rouge2MusicInfo.type2SkillId",
                         "type2SkillId must be an object or null");
            }
            else
            {
                for (const auto& [key, value] : mapIt->items())
                {
                    (void)key;
                    std::int64_t skillId = 0;
                    if (!TryInt64(value, skillId))
                    {
                        AddError(result, "INVALID_FIELD", path + ".rouge2MusicInfo.type2SkillId",
                                 "type2SkillId values must be integers");
                        break;
                    }
                }
            }
        }
        break;
    }
    case 265: {
        const auto infoIt = effect.find("assistBossInfo");
        if (infoIt == effect.end() || infoIt->is_null())
        {
            break; // switchBossSkill returns on nil
        }
        if (!infoIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".assistBossInfo",
                     "effect 265 assistBossInfo must be an object or null");
            break;
        }
        for (const char* field : {"currCd", "formId"})
        {
            std::int64_t value = 0;
            const auto fieldIt = infoIt->find(field);
            if (fieldIt == infoIt->end() || !TryInt64(*fieldIt, value))
            {
                AddError(result, "MISSING_FIELD", path + ".assistBossInfo." + field,
                         "effect 265 assistBossInfo fields must be integers");
            }
        }
        const bool hasCdCfg = infoIt->contains("cdCfg") && !infoIt->at("cdCfg").is_null();
        const bool hasCfgCd = infoIt->contains("cfgCd") && !infoIt->at("cfgCd").is_null();
        if (!hasCdCfg && !hasCfgCd)
        {
            AddError(result, "MISSING_FIELD", path + ".assistBossInfo.cdCfg",
                     "effect 265 assistBossInfo cdCfg must be an integer");
        }
        else
        {
            for (const char* field : {hasCdCfg ? "cdCfg" : "cfgCd"})
            {
                std::int64_t value = 0;
                if (!TryInt64(infoIt->at(field), value))
                {
                    AddError(result, "INVALID_FIELD", path + ".assistBossInfo." + field,
                             "effect 265 assistBossInfo cdCfg must be an integer");
                }
            }
        }
        for (const char* field : {"roundUseLimit", "exceedUseFree", "type"})
        {
            if (const auto fieldIt = infoIt->find(field); fieldIt != infoIt->end() && !fieldIt->is_null())
            {
                std::int64_t value = 0;
                if (!TryInt64(*fieldIt, value))
                {
                    AddError(result, "INVALID_FIELD", path + ".assistBossInfo." + field,
                             "effect 265 assistBossInfo field must be an integer");
                }
            }
        }
        const auto skillsIt = infoIt->find("skills");
        if (skillsIt == infoIt->end() || !skillsIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".assistBossInfo.skills",
                     "effect 265 assistBossInfo.skills must be an array");
            break;
        }
        for (std::size_t i = 0; i < skillsIt->size(); ++i)
        {
            const Json& skill = skillsIt->at(i);
            const std::string base = path + ".assistBossInfo.skills[" + std::to_string(i) + "]";
            if (!skill.is_object())
            {
                AddError(result, "INVALID_FIELD", base, "assist boss skill must be an object");
                continue;
            }
            for (const char* field : {"skillId", "powerLow"})
            {
                std::int64_t value = 0;
                const auto fieldIt = skill.find(field);
                if (fieldIt == skill.end() || !TryInt64(*fieldIt, value))
                {
                    AddError(result, "MISSING_FIELD", base + "." + field,
                             "assist boss skill fields must be integers");
                }
            }
            for (const char* field : {"needPower", "powerHigh"})
            {
                if (const auto fieldIt = skill.find(field);
                    fieldIt != skill.end() && !fieldIt->is_null())
                {
                    std::int64_t value = 0;
                    if (!TryInt64(*fieldIt, value))
                    {
                        AddError(result, "INVALID_FIELD", base + "." + field,
                                 "assist boss skill fields must be integers");
                    }
                }
            }
        }
        break;
    }
    case 325: {
        const auto targetIt = effect.find("targetId");
        if (targetIt == effect.end() || !targetIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".targetId",
                     "effect 325 targetId (entity id) must be a string");
        }
        break;
    }
    case 345: {
        std::int64_t delta = 0;
        std::int64_t modelId = 0;
        const auto numIt = effect.find("effectNum");
        const auto modelIt = effect.find("effectNum1");
        if (numIt == effect.end() || !TryInt64(*numIt, delta))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 345 effectNum (health delta) must be an integer");
        }
        if (modelIt == effect.end() || !TryInt64(*modelIt, modelId))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum1",
                     "effect 345 effectNum1 (model id) must be an integer");
        }
        break;
    }
    case 372: {
        const auto areaIt = effect.find("deviceAreaInfo");
        if (areaIt == effect.end() || !areaIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".deviceAreaInfo",
                     "effect 372 deviceAreaInfo object is required");
            break;
        }
        for (const char* field : {"devices", "clientDeviceList", "powers", "clientPowerList", "showPowerList"})
        {
            const auto fieldIt = areaIt->find(field);
            if (fieldIt != areaIt->end() && !fieldIt->is_null() && !fieldIt->is_array())
            {
                AddError(result, "INVALID_FIELD", path + ".deviceAreaInfo." + field,
                         "deviceAreaInfo fields must be arrays");
            }
        }
        for (const char* listName : {"powers", "clientPowerList", "showPowerList"})
        {
            const auto listIt = areaIt->find(listName);
            if (listIt == areaIt->end() || !listIt->is_array())
            {
                continue;
            }
            for (std::size_t i = 0; i < listIt->size(); ++i)
            {
                const Json& power = listIt->at(i);
                if (!power.is_object())
                {
                    AddError(result, "INVALID_FIELD",
                             path + ".deviceAreaInfo." + listName + "[" + std::to_string(i) + "]",
                             "device power entries must be objects");
                    continue;
                }
                std::int64_t id = 0;
                std::int64_t value = 0;
                if (const auto idIt = power.find("id"); idIt == power.end() || !TryInt64(*idIt, id))
                {
                    AddError(result, "INVALID_FIELD",
                             path + ".deviceAreaInfo." + listName + "[" + std::to_string(i) + "].id",
                             "device power id must be an integer");
                }
                if (const auto powerIt = power.find("power");
                    powerIt != power.end() && !powerIt->is_null() && !TryInt64(*powerIt, value))
                {
                    AddError(result, "INVALID_FIELD",
                             path + ".deviceAreaInfo." + listName + "[" + std::to_string(i) + "].power",
                             "device power value must be an integer");
                }
            }
        }
        break;
    }
    case 374: {
        if (const auto teamIt = effect.find("teamType");
            teamIt != effect.end() && !teamIt->is_null())
        {
            std::int64_t teamType = 0;
            if (!TryInt64(*teamIt, teamType) || (teamType != 0 && teamType != 1 && teamType != 2))
            {
                AddError(result, "INVALID_FIELD", path + ".teamType",
                         "effect 374 teamType must be 0, 1 or 2");
            }
        }
        const auto reserveIt = effect.find("reserveStr");
        std::vector<std::pair<std::int64_t, std::int64_t>> changes;
        if (reserveIt == effect.end() || !reserveIt->is_string() ||
            !ParseInt64PairMap(reserveIt->get<std::string>(), changes))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 374 reserveStr must be 'id#value|id#value' integers");
        }
        break;
    }
    case 382: {
        if (const auto teamIt = effect.find("teamType");
            teamIt != effect.end() && !teamIt->is_null())
        {
            std::int64_t teamType = 0;
            if (!TryInt64(*teamIt, teamType) || (teamType != 0 && teamType != 1 && teamType != 2))
            {
                AddError(result, "INVALID_FIELD", path + ".teamType",
                         "effect 382 teamType must be 0, 1 or 2");
            }
        }
        break;
    }
    case 373: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 373 teamType must be 1 (MySide) or 2 (EnemySide)");
        }
        const auto targetIt = effect.find("targetId");
        if (targetIt == effect.end() || !targetIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".targetId",
                     "effect 373 targetId (device uid) must be a string");
        }
        std::int64_t index = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, index))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 373 effectNum (skill index) must be an integer");
        }
        break;
    }
    case 383: {
        if (const auto teamIt = effect.find("teamType");
            teamIt != effect.end() && !teamIt->is_null())
        {
            std::int64_t teamType = 0;
            if (!TryInt64(*teamIt, teamType) || (teamType != 0 && teamType != 1 && teamType != 2))
            {
                AddError(result, "INVALID_FIELD", path + ".teamType",
                         "effect 383 teamType must be 0, 1 or 2");
            }
        }
        const auto targetIt = effect.find("targetId");
        if (targetIt == effect.end() || !targetIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".targetId",
                     "effect 383 targetId (device uid) must be a string");
        }
        std::int64_t skillId = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, skillId))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 383 effectNum (0 or skill id) must be an integer");
        }
        break;
    }
    case 1002: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 1002 teamType must be 1 (MySide) or 2 (EnemySide)");
        }
        const auto reserveIt = effect.find("reserveStr");
        std::int64_t skillId = 0;
        std::int64_t count = 0;
        std::int64_t cd = 0;
        if (reserveIt == effect.end() || !reserveIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".reserveStr",
                     "effect 1002 reserveStr must be 'skillId#count#cd' integers");
        }
        else if (!ParseInt64TripleHash(reserveIt->get<std::string>(), skillId, count, cd))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 1002 reserveStr must be 'skillId#count#cd' integers");
        }
        break;
    }
    case 107: {
        const auto entityIt = effect.find("entity");
        if (entityIt == effect.end() || entityIt->is_null())
        {
            break; // playEffect107 returns when entity is nil
        }
        ValidateEntityPayload(*entityIt, path + ".entity", result);
        if (version >= 1 && entityIt->is_object())
        {
            const std::string uid = entityIt->contains("uid") ? EntityIdFromJson(entityIt->at("uid")) : std::string();
            if (!uid.empty() && entityIndex.find(uid) == entityIndex.end())
            {
                AddError(result, "UNKNOWN_ENTITY", path + ".entity.uid",
                         "effect 107 version>=1 requires entity.uid to reference an existing entity");
            }
        }
        if (const auto areaIt = effect.find("deviceAreaInfo");
            areaIt != effect.end() && !areaIt->is_null())
        {
            if (!areaIt->is_object())
            {
                AddError(result, "INVALID_FIELD", path + ".deviceAreaInfo",
                         "effect 107 deviceAreaInfo must be an object or null");
            }
            else
            {
                for (const char* field : {"devices", "clientDeviceList", "powers", "clientPowerList", "showPowerList"})
                {
                    const auto fieldIt = areaIt->find(field);
                    if (fieldIt != areaIt->end() && !fieldIt->is_null() && !fieldIt->is_array())
                    {
                        AddError(result, "INVALID_FIELD", path + ".deviceAreaInfo." + field,
                                 "deviceAreaInfo fields must be arrays");
                    }
                }
            }
        }
        break;
    }
    case 67:
    case 86:
    case 125:
    case 238:
    case 260:
    case 316: {
        if (const auto entityIt = effect.find("entity");
            entityIt != effect.end() && !entityIt->is_null())
        {
            ValidateEntityPayload(*entityIt, path + ".entity", result);
        }
        break;
    }
    case 171: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        if (const auto entityIt = effect.find("entity");
            entityIt != effect.end() && !entityIt->is_null())
        {
            ValidateEntityPayload(*entityIt, path + ".entity", result);
        }
        break;
    }
    case 280: {
        const auto emitterIt = effect.find("emitterInfo");
        if (emitterIt == effect.end() || !emitterIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".emitterInfo",
                     "effect 280 emitterInfo object is required");
            break;
        }
        if (const auto energyIt = emitterIt->find("energy");
            energyIt != emitterIt->end() && !energyIt->is_null())
        {
            std::int64_t energy = 0;
            if (!TryInt64(*energyIt, energy))
            {
                AddError(result, "INVALID_FIELD", path + ".emitterInfo.energy",
                         "emitterInfo.energy must be an integer");
            }
        }
        const auto entityIt = effect.find("entity");
        if (entityIt == effect.end() || !entityIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".entity", "effect 280 entity object is required");
        }
        else
        {
            ValidateEntityPayload(*entityIt, path + ".entity", result);
        }
        break;
    }
    case 287: {
        std::int64_t side = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, side))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 287 effectNum (entity side) must be an integer");
        }
        break;
    }
    case 293: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 293 teamType must be 1 (MySide) or 2 (EnemySide)");
        }
        const auto entityIt = effect.find("entity");
        if (entityIt == effect.end() || !entityIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".entity", "effect 293 entity object is required");
        }
        else
        {
            ValidateEntityPayload(*entityIt, path + ".entity", result);
        }
        break;
    }
    case 322: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 322 teamType must be 1 (MySide) or 2 (EnemySide)");
        }
        const auto reserveIt = effect.find("reserveStr");
        if (reserveIt == effect.end() || !reserveIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".reserveStr",
                     "effect 322 reserveStr (uid list) must be a string");
        }
        break;
    }
    case 162: {
        const auto stepIt = effect.find("fightStep");
        if (stepIt == effect.end() || !stepIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".fightStep",
                     "effect 162 fightStep object is required");
            break;
        }
        std::int64_t actType = 0;
        const auto actTypeIt = stepIt->find("actType");
        if (actTypeIt == stepIt->end() || !TryInt64(*actTypeIt, actType))
        {
            AddError(result, "MISSING_FIELD", path + ".fightStep.actType",
                     "effect 162 nested step actType must be an integer");
            break;
        }
        if (actType == 4)
        {
            ValidateChangeHeroStep(*stepIt, path + ".fightStep", result);
            break;
        }
        if (actType == 2 || actType == 5)
        {
            break; // BUFF step does nothing; CHANGEWAVE consumes the wave queue and ignores actEffect
        }
        if (actType != 1 && actType != 3 && actType != 6)
        {
            AddError(result, "UNSUPPORTED_STEP", path + ".fightStep.actType",
                     "effect 162 nested step actType must be 1/3/6, 4 (hero change), 5 (wave change), or 2 (no-op)");
            break;
        }
        const auto effectsIt = stepIt->find("actEffect");
        if (effectsIt == stepIt->end() || !effectsIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".fightStep.actEffect",
                     "effect 162 nested step actEffect must be an array");
            break;
        }
        for (std::size_t i = 0; i < effectsIt->size(); ++i)
        {
            const Json& nested = effectsIt->at(i);
            if (nested.is_object())
            {
                std::int64_t nestedType = 0;
                if (nested.contains("effectType") && TryInt64(nested.at("effectType"), nestedType) &&
                    nestedType == 162)
                {
                    AddError(result, "UNSUPPORTED_NESTED_STEP", path + ".fightStep.actEffect[" + std::to_string(i) + "]",
                             "nested effect 162 inside effect 162 is not supported");
                    continue;
                }
            }
            ValidateEffect(nested, path + ".fightStep.actEffect[" + std::to_string(i) + "]", version, rules,
                           entityIndex, result);
        }
        break;
    }
    case 244: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        const auto reserveIt = effect.find("reserveStr");
        std::int64_t maxAdd = 0;
        std::int64_t uniqueCost = 0;
        if (reserveIt == effect.end() || !reserveIt->is_string())
        {
            AddError(result, "MISSING_FIELD", path + ".reserveStr",
                     "effect 244 reserveStr must be 'exPointMaxAdd#uniqueCost' integers");
        }
        else if (!ParseInt64HashPair(reserveIt->get<std::string>(), maxAdd, uniqueCost))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 244 reserveStr must be 'exPointMaxAdd#uniqueCost' integers");
        }
        break;
    }
    case 138:
    case 140:
    case 340: {
        const auto circleIt = effect.find("magicCircle");
        if (circleIt == effect.end() || circleIt->is_null())
        {
            AddError(result, "MISSING_FIELD", path + ".magicCircle",
                     "effect 138/140/340 magicCircle object is required");
            break;
        }
        if (!circleIt->is_object())
        {
            AddError(result, "INVALID_FIELD", path + ".magicCircle",
                     "effect 138/140/340 magicCircle must be an object");
            break;
        }
        ValidateMagicCircleInfoFields(*circleIt, path + ".magicCircle", result);
        break;
    }
    case 139: {
        const auto reserveIt = effect.find("reserveId");
        if (reserveIt == effect.end() || reserveIt->is_null())
        {
            AddError(result, "MISSING_FIELD", path + ".reserveId",
                     "effect 139 reserveId (integer or numeric string) is required");
            break;
        }
        std::int64_t id = 0;
        const bool parsed = TryInt64(*reserveIt, id) ||
                            (reserveIt->is_string() && ParseInt64Text(reserveIt->get<std::string>(), id));
        if (!parsed)
        {
            AddError(result, "INVALID_FIELD", path + ".reserveId",
                     "effect 139 reserveId must be an integer or numeric string");
        }
        break;
    }
    case 358: {
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("teamType");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".teamType",
                     "effect 358 teamType must be 1 or 2");
        }
        std::int64_t crystal = 0;
        const auto crystalIt = effect.find("effectNum");
        if (crystalIt == effect.end() || !TryInt64(*crystalIt, crystal))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 358 effectNum (crystal) must be an integer");
        }
        break;
    }
    case 388: {
        std::int64_t value = 0;
        const auto valueIt = effect.find("effectNum");
        if (valueIt == effect.end() || !TryInt64(*valueIt, value))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 388 effectNum (qteTotal) must be an integer");
        }
        break;
    }
    case 318: {
        std::int64_t offset = 0;
        const auto offsetIt = effect.find("effectNum");
        if (offsetIt == effect.end() || !TryInt64(*offsetIt, offset))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 318 effectNum (round offset) must be an integer");
        }
        break;
    }
    case 241: {
        if (const auto targetIt = effect.find("targetId");
            targetIt != effect.end() && !targetIt->is_null() && !targetIt->is_string() && !IsInt(*targetIt))
        {
            AddError(result, "INVALID_FIELD", path + ".targetId",
                     "effect 241 targetId must be a string or integer");
        }
        const auto reserveIt = effect.find("reserveStr");
        if (reserveIt == effect.end() || reserveIt->is_null())
        {
            AddError(result, "MISSING_FIELD", path + ".reserveStr",
                     "effect 241 reserveStr (hash-delimited string) is required");
        }
        else if (!reserveIt->is_string())
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 241 reserveStr must be a string");
        }
        break;
    }
    case 333:
    case 334:
    case 335: {
        std::int64_t configEffect = 0;
        if (const auto it = effect.find("configEffect"); it != effect.end() && !it->is_null() &&
                                                           !TryInt64(*it, configEffect))
        {
            AddError(result, "INVALID_FIELD", path + ".configEffect", "configEffect must be an integer");
        }
        std::int64_t teamType = 0;
        const auto teamIt = effect.find("effectNum");
        if (teamIt == effect.end() || !TryInt64(*teamIt, teamType) || (teamType != 1 && teamType != 2))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 333/334/335 effectNum must be teamType 1 or 2");
        }
        if (const auto it = effect.find("effectNum1"); it != effect.end() && !it->is_null())
        {
            std::int64_t delta = 0;
            if (!TryInt64(*it, delta))
            {
                AddError(result, "INVALID_FIELD", path + ".effectNum1", "effectNum1 must be an integer");
            }
        }
        break;
    }
    case 337: {
        const auto fightIt = effect.find("fight");
        if (fightIt == effect.end() || fightIt->is_null())
        {
            break; // updateFightData(nil) returns without changes
        }
        ValidateFightSnapshot(*fightIt, path + ".fight", result);
        break;
    }
    case 338: {
        const auto reserveIt = effect.find("reserveStr");
        std::vector<std::pair<std::size_t, std::int64_t>> changes;
        if (reserveIt == effect.end() || !reserveIt->is_string() ||
            !ParseCardEnergyChanges(reserveIt->get<std::string>(), changes))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 338 reserveStr must be 'index#delta|index#delta' integers");
        }
        break;
    }
    case 247:
    case 248: {
        if (const auto listIt = effect.find("cardInfoList");
            listIt != effect.end() && !listIt->is_array())
        {
            AddError(result, "INVALID_FIELD", path + ".cardInfoList",
                     "effect 247/248 cardInfoList must be an array");
        }
        break;
    }
    case 310: {
        std::int64_t deckNum = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, deckNum))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 310 effectNum (deck size) must be an integer");
        }
        break;
    }
    case 330: {
        const auto reserveIt = effect.find("reserveStr");
        std::vector<std::pair<std::int64_t, std::int64_t>> changes;
        if (reserveIt == effect.end() || !reserveIt->is_string() ||
            !ParseInt64PairMap(reserveIt->get<std::string>(), changes))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 330 reserveStr must be 'id#offset|id#offset' integers");
        }
        break;
    }
    case 363: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            std::int64_t indicatorId = 0;
            if (!ParseInt64Text(targetId, indicatorId))
            {
                AddError(result, "INVALID_FIELD", path + ".targetId",
                         "effect 363 targetId must be a decimal indicator id");
            }
        }
        if (const auto it = effect.find("effectNum"); it != effect.end())
        {
            std::int64_t v = 0;
            if (!TryInt64(*it, v))
            {
                AddError(result, "INVALID_FIELD", path + ".effectNum", "effectNum must be an integer");
            }
        }
        break;
    }
    case 117: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            std::int64_t indicatorId = 0;
            if (!ParseInt64Text(targetId, indicatorId))
            {
                AddError(result, "INVALID_FIELD", path + ".targetId",
                         "effect 117 targetId must be a decimal indicator id");
            }
        }
        for (const char* key : {"configEffect", "effectNum"})
        {
            if (const auto it = effect.find(key); it != effect.end())
            {
                std::int64_t v = 0;
                if (!TryInt64(*it, v))
                {
                    AddError(result, "INVALID_FIELD", path + "." + key,
                             std::string(key) + " must be an integer");
                }
            }
        }
        break;
    }
    case 350: {
        std::string targetId;
        if (hasTargetId(targetId))
        {
            requireEntity(targetId, path + ".targetId");
        }
        const auto reserveIt = effect.find("reserveId");
        if (reserveIt == effect.end() ||
            !(reserveIt->is_string() || reserveIt->is_number_integer()))
        {
            AddError(result, "MISSING_FIELD", path + ".reserveId",
                     "effect 350 reserveId (buff uid string/integer) is required");
        }
        const auto infoIt = effect.find("buffActInfo");
        if (infoIt == effect.end() || !infoIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".buffActInfo",
                     "effect 350 buffActInfo object is required");
        }
        else
        {
            std::int64_t actId = 0;
            const auto actIt = infoIt->find("actId");
            if (actIt == infoIt->end() || !TryInt64(*actIt, actId))
            {
                AddError(result, "INVALID_FIELD", path + ".buffActInfo.actId",
                         "buffActInfo.actId must be an integer");
            }
            if (const auto paramIt = infoIt->find("param"); paramIt != infoIt->end())
            {
                if (!paramIt->is_array())
                {
                    AddError(result, "INVALID_FIELD", path + ".buffActInfo.param",
                             "buffActInfo.param must be an array of integers");
                }
                else
                {
                    for (std::size_t i = 0; i < paramIt->size(); ++i)
                    {
                        std::int64_t v = 0;
                        if (!TryInt64((*paramIt)[i], v))
                        {
                            AddError(result, "INVALID_FIELD", PathIndex(path + ".buffActInfo.param", i),
                                     "buffActInfo.param entries must be integers");
                        }
                    }
                }
            }
            if (const auto strIt = infoIt->find("strParam"); strIt != infoIt->end() && !strIt->is_string())
            {
                AddError(result, "INVALID_FIELD", path + ".buffActInfo.strParam",
                         "buffActInfo.strParam must be a string");
            }
        }
        break;
    }
    case 381: {
        std::int64_t counterId = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, counterId))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effect 381 effectNum (counter id) must be an integer");
        }
        if (const auto reserveIt = effect.find("reserveStr");
            reserveIt != effect.end() && !reserveIt->is_string())
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "effect 381 reserveStr (counter value) must be a string");
        }
        break;
    }
    case 75: {
        if (!checkTeamType())
        {
            break; // skipped at apply (teamType==2) or teamType error recorded
        }
        const auto entityIt = effect.find("entity");
        if (entityIt == effect.end() || !entityIt->is_object())
        {
            AddError(result, "MISSING_FIELD", path + ".entity", "entity{id} is required for effect 75");
        }
        else
        {
            const auto idIt = entityIt->find("id");
            if (idIt == entityIt->end() || !idIt->is_string())
            {
                AddError(result, "MISSING_FIELD", path + ".entity.id", "entity.id (string) is required");
            }
            else
            {
                requireEntity(idIt->get<std::string>(), path + ".entity.id");
            }
        }
        std::string targetId;
        if (hasTargetId(targetId))
        {
            // tonumber(targetId) is the 1-based hand index; non-numeric is a
            // client "missing hand card" skip, so only the type is checked here.
        }
        std::int64_t newSkill = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, newSkill))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum", "effectNum (new skillId) is required for effect 75");
        }
        else
        {
            const SkillRuleInfo* info = rules.Find(static_cast<int>(newSkill));
            if (info == nullptr || !info->playable)
            {
                AddError(result, "INVALID_CARD_SKILL", path + ".effectNum",
                         "effectNum is not a known playable skill: " + std::to_string(newSkill));
            }
        }
        break;
    }
    case 149:
    case 197:
    case 320:
    case 359:
    case 371:
    case 378: {
        if (!checkTeamType())
        {
            break;
        }
        const auto cardIt = effect.find("cardInfo");
        if (cardIt == effect.end())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfo",
                     "cardInfo is required for effect 149/197/320/359/371/378");
        }
        else
        {
            CardState ignoredCard;
            ParseCardInfo(*cardIt, path + ".cardInfo", rules, entityIndex, ignoredCard, &result);
        }
        if (effectType == 378)
        {
            std::int64_t insertIndex = 0;
            const auto numIt = effect.find("effectNum");
            if (numIt == effect.end() || !TryInt64(*numIt, insertIndex) || insertIndex < 1)
            {
                AddError(result, "MISSING_FIELD", path + ".effectNum",
                         "effect 378 effectNum (1-based insert index) must be a positive integer");
            }
        }
        break;
    }
    case 85: {
        if (!checkTeamType())
        {
            break;
        }
        std::vector<std::size_t> indices;
        if (!ParseHashIndices(effect.value("reserveStr", std::string()), indices))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "reserveStr must be #-separated positive decimal card indexes");
        }
        const auto listIt = effect.find("cardInfoList");
        if (listIt == effect.end() || !listIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfoList",
                     "cardInfoList array is required for effect 85");
        }
        else
        {
            if (listIt->size() < indices.size())
            {
                AddError(result, "INVALID_FIELD", path + ".cardInfoList",
                         "cardInfoList must contain at least one entry per reserveStr index");
            }
            for (std::size_t i = 0; i < listIt->size(); ++i)
            {
                CardState ignoredCard;
                ParseCardInfo((*listIt)[i], PathIndex(path + ".cardInfoList", i), rules, entityIndex,
                              ignoredCard, &result);
            }
        }
        break;
    }
    case 154:
    case 274:
    case 276:
    case 360: {
        const auto listIt = effect.find("cardInfoList");
        if (listIt == effect.end() || !listIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfoList",
                     "cardInfoList array is required for effect 154/274/276/360");
        }
        else
        {
            for (std::size_t i = 0; i < listIt->size(); ++i)
            {
                CardState ignoredCard;
                ParseCardInfo((*listIt)[i], PathIndex(path + ".cardInfoList", i), rules, entityIndex,
                              ignoredCard, &result);
            }
        }
        break;
    }
    case 133:
    case 155:
    case 196: {
        if (!checkTeamType())
        {
            break;
        }
        std::vector<std::size_t> indices;
        if (!ParseHashIndices(effect.value("reserveStr", std::string()), indices))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "reserveStr must be #-separated positive decimal card indexes");
        }
        break;
    }
    case 152: {
        if (!checkTeamType())
        {
            break;
        }
        std::string targetId;
        (void)hasTargetId(targetId);
        break;
    }
    case 153:
        break;
    case 141:
    case 157:
    case 258: {
        if (!checkTeamType())
        {
            break;
        }
        if (effectType == 141)
        {
            std::vector<std::size_t> indices;
            if (!ParseHashIndices(effect.value("reserveStr", std::string()), indices))
            {
                AddError(result, "INVALID_FIELD", path + ".reserveStr",
                         "effect 141 reserveStr must be #-separated positive card indexes");
            }
        }
        break;
    }
    case 59:
    case 60:
        break; // no effect payload; reads cached top-level card arrays in apply
    case 58: {
        if (!checkTeamType())
        {
            break;
        }
        std::int64_t cardSkill = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, cardSkill))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effectNum (universal card skillId) is required for effect 58");
        }
        else if (!IsUniversalCard(static_cast<int>(cardSkill)))
        {
            AddError(result, "INVALID_FIELD", path + ".effectNum",
                     "effect 58 effectNum must be universal card id 30000001 or 30000002");
        }
        break;
    }
    case 78:
    case 191: {
        if (!checkTeamType())
        {
            break;
        }
        std::int64_t cardSkill = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, cardSkill))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effectNum (default card skillId) is required for effect 78/191");
        }
        break;
    }
    case 96: {
        (void)checkTeamType();
        break;
    }
    case 156:
    case 170: {
        if (!checkTeamType())
        {
            break;
        }
        std::int64_t index = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, index))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum",
                     "effectNum (hand index) is required for effect 156/170");
        }
        const auto cardIt = effect.find("cardInfo");
        if (cardIt == effect.end())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfo", "cardInfo is required for effect 156/170");
        }
        else
        {
            CardState ignoredCard;
            ParseCardInfo(*cardIt, path + ".cardInfo", rules, entityIndex, ignoredCard, &result);
        }
        break;
    }
    case 270: {
        std::vector<std::size_t> indices;
        if (!ParseHashIndices(effect.value("reserveStr", std::string()), indices))
        {
            AddError(result, "INVALID_FIELD", path + ".reserveStr",
                     "reserveStr must be #-separated positive decimal card indexes");
        }
        break;
    }
    case 377: {
        if (!checkTeamType())
        {
            break;
        }
        std::int64_t areaType = 0;
        if (const auto it = effect.find("effectNum1"); it != effect.end())
        {
            if (!TryInt64(*it, areaType))
            {
                AddError(result, "INVALID_FIELD", path + ".effectNum1", "effectNum1 must be an integer");
                break;
            }
            if (areaType != 0)
            {
                AddError(result, "UNSUPPORTED_EFFECT_PAYLOAD", path + ".effectNum1",
                         "effect 377 supports only areaType (effectNum1) == 0 in v1");
                break;
            }
        }
        std::int64_t index = 0;
        const auto numIt = effect.find("effectNum");
        if (numIt == effect.end() || !TryInt64(*numIt, index))
        {
            AddError(result, "MISSING_FIELD", path + ".effectNum", "effectNum (hand index) is required for effect 377");
            break;
        }
        const auto cardIt = effect.find("cardInfo");
        if (cardIt == effect.end())
        {
            AddError(result, "MISSING_FIELD", path + ".cardInfo", "cardInfo is required for effect 377");
        }
        else
        {
            CardState ignoredCard;
            ParseCardInfo(*cardIt, path + ".cardInfo", rules, entityIndex, ignoredCard, &result);
        }
        break;
    }
    default:
        break;
    }
}

void ValidateStepArray(const Json& steps, const std::string& basePath, int version, const CardRuleTable& rules,
                       const std::map<std::string, std::size_t>& entityIndex, ReplayResult& result)
{
    if (!steps.is_array())
    {
        AddError(result, "INVALID_FIELD", basePath, "must be an array of FightStep");
        return;
    }
    if (steps.size() > kMaxStepsPerRound)
    {
        AddError(result, "LIMIT_EXCEEDED", basePath, "too many steps in one round (> 2048)");
        return;
    }
    for (std::size_t i = 0; i < steps.size(); ++i)
    {
        const std::string path = PathIndex(basePath, i);
        const Json& step = steps[i];
        if (!step.is_object())
        {
            AddError(result, "INVALID_FIELD", path, "FightStep must be an object");
            continue;
        }
        CollectIgnored(step, {"actType", "fromId", "toId", "actId", "actEffect", "cardIndex", "supportHeroId",
                              "fakeTimeline", "realSkillType", "realSkinId"},
                       path, result.ignoredFields);
        std::int64_t actTypeI = 0;
        const auto actTypeIt = step.find("actType");
        if (actTypeIt == step.end() || !TryInt64(*actTypeIt, actTypeI))
        {
            AddError(result, "MISSING_FIELD", path + ".actType", "actType is required (integer)");
            continue;
        }
        const int actType = static_cast<int>(actTypeI);
        if (actType == 4)
        {
            ValidateChangeHeroStep(step, path, result);
            continue; // playChangeHero replaces entities and updates list membership
        }
        if (actType == 2)
        {
            continue; // BUFF steps are ignored by FightCalculateDataMgr.playStepData (lives in skipped[])
        }
        if (actType == 5)
        {
            continue; // CHANGEWAVE consumes waveFightQueue; actEffect is not read
        }
        if (actType != 1 && actType != 3 && actType != 6)
        {
            AddError(result, "UNSUPPORTED_ACT_TYPE", path + ".actType",
                     "actType " + std::to_string(actType) +
                         " is not supported in v1 (1/3/6 effects, 4 hero change, 5 wave change, 2 skipped)");
            continue;
        }
        const auto effectsIt = step.find("actEffect");
        if (effectsIt == step.end() || !effectsIt->is_array())
        {
            AddError(result, "MISSING_FIELD", path + ".actEffect", "actEffect is required (array)");
            continue;
        }
        if (effectsIt->size() > kMaxEffectsPerStep)
        {
            AddError(result, "LIMIT_EXCEEDED", path + ".actEffect", "too many actEffect items (> 1024)");
            continue;
        }
        for (std::size_t j = 0; j < effectsIt->size(); ++j)
        {
            ValidateEffect((*effectsIt)[j], PathIndex(path + ".actEffect", j), version, rules, entityIndex, result);
        }
    }
}

void ValidateRoundEnvelope(const Json& packet, ReplayResult& result)
{
    if (packet.contains("format"))
    {
        const auto& format = packet.at("format");
        if (!format.is_string() || format.get<std::string>() != kRoundFormat)
        {
            AddError(result, "INVALID_FORMAT", "$.format", "format must be \"re1999-battle-round\"");
        }
    }
    if (packet.contains("schemaVersion"))
    {
        const auto& version = packet.at("schemaVersion");
        if (!version.is_string() || version.get<std::string>() != kSchemaVersion)
        {
            AddError(result, "SCHEMA_VERSION_UNSUPPORTED", "$.schemaVersion", "schemaVersion must be \"1.0\"");
        }
    }
}

void ValidateRoundPacket(const BattleRuntime& state, const Json& packet, const CardRuleTable& rules,
                         ReplayResult& result)
{
    if (!packet.is_object())
    {
        AddError(result, "INVALID_FIELD", "$", "RoundPacket must be an object");
        return;
    }
    ValidateRoundEnvelope(packet, result);
    CollectIgnored(packet,
                   {"format", "schemaVersion", "curRound", "fightVersion", "actPoint", "moveNum", "extraMoveAct",
                    "isFinish", "fightResult", "fightStep", "nextRoundBeginStep", "exPointInfo", "aiUseCards",
                    "beforeCards1", "teamACards1", "beforeCards2", "teamACards2", "redealCards", "waveFights",
                    "heroSpAttributes", "skillInfos", "power", "endDungeon"},
                   "$", result.ignoredFields);

    std::int64_t curRound = 0;
    if (const auto it = packet.find("curRound"); it == packet.end() || !TryInt64(*it, curRound) || curRound < 1)
    {
        AddError(result, "MISSING_FIELD", "$.curRound", "curRound (integer >= 1) is required");
    }
    else if (curRound != state.round)
    {
        AddError(result, "ROUND_OUT_OF_ORDER", "$.curRound",
                 "curRound " + std::to_string(curRound) + " != state.round " + std::to_string(state.round));
    }
    const auto finishIt = packet.find("isFinish");
    bool isFinish = false;
    if (finishIt == packet.end() || !finishIt->is_boolean())
    {
        AddError(result, "MISSING_FIELD", "$.isFinish", "isFinish (boolean) is required");
    }
    else
    {
        isFinish = finishIt->get<bool>();
    }
    int effectiveVersion = state.fightVersion;
    if (const auto it = packet.find("fightVersion"); it != packet.end())
    {
        std::int64_t v = 0;
        if (!TryInt64(*it, v))
        {
            AddError(result, "INVALID_FIELD", "$.fightVersion", "fightVersion must be an integer");
        }
        else
        {
            effectiveVersion = static_cast<int>(v);
        }
    }
    for (const char* key : {"actPoint", "moveNum", "extraMoveAct"})
    {
        if (const auto it = packet.find(key); it != packet.end())
        {
            std::int64_t v = 0;
            if (!TryInt64(*it, v))
            {
                AddError(result, "INVALID_FIELD", std::string("$.") + key, std::string(key) + " must be an integer");
            }
        }
    }
    if (const auto it = packet.find("power"); it != packet.end() && !it->is_null())
    {
        std::int64_t value = 0;
        if (!TryInt64(*it, value))
        {
            AddError(result, "INVALID_FIELD", "$.power", "power must be an integer");
        }
    }
    if (const auto it = packet.find("fightResult"); it != packet.end() && !it->is_null())
    {
        std::int64_t v = 0;
        if (!TryInt64(*it, v) || !IsValidFightResult(static_cast<int>(v)))
        {
            AddError(result, "RESULT_VALUE_INVALID", "$.fightResult",
                     "fightResult must be one of 1(Succ),0(Fail),-1(Abort),2(OutOfRoundFail)");
        }
        else if (!isFinish)
        {
            AddError(result, "RESULT_WITHOUT_FINISH", "$.fightResult", "fightResult provided while isFinish=false");
        }
    }
    if (const auto it = packet.find("endDungeon"); it != packet.end() && !it->is_null())
    {
        if (!isFinish)
        {
            AddError(result, "SETTLEMENT_WITHOUT_FINISH", "$.endDungeon",
                     "endDungeon is only accepted on a packet with isFinish=true");
        }
        else
        {
            ValidateEndDungeon(*it, "$.endDungeon", result);
        }
    }

    const auto entityIndex = BuildEntityIndex(state);
    const auto stepsIt = packet.find("fightStep");
    if (stepsIt == packet.end() || !stepsIt->is_array())
    {
        AddError(result, "MISSING_FIELD", "$.fightStep", "fightStep (array) is required");
    }
    else
    {
        ValidateStepArray(*stepsIt, "$.fightStep", effectiveVersion, rules, entityIndex, result);
    }
    if (const auto it = packet.find("nextRoundBeginStep"); it != packet.end() && !it->is_null())
    {
        ValidateStepArray(*it, "$.nextRoundBeginStep", effectiveVersion, rules, entityIndex, result);
    }
    if (const auto it = packet.find("exPointInfo"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.exPointInfo", "exPointInfo must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const std::string path = PathIndex("$.exPointInfo", i);
                const Json& entry = (*it)[i];
                if (!entry.is_object())
                {
                    AddError(result, "INVALID_FIELD", path, "exPointInfo entry must be an object");
                    continue;
                }
                const auto uidIt = entry.find("uid");
                if (uidIt == entry.end() || !uidIt->is_string())
                {
                    AddError(result, "MISSING_FIELD", path + ".uid", "uid (string) is required");
                }
                else if (entityIndex.find(uidIt->get<std::string>()) == entityIndex.end())
                {
                    AddError(result, "UNKNOWN_ENTITY", path + ".uid", "unknown entity: " + uidIt->get<std::string>());
                }
                std::int64_t hp = 0;
                if (const auto hpIt = entry.find("currentHp"); hpIt == entry.end() || !TryInt64(*hpIt, hp))
                {
                    AddError(result, "MISSING_FIELD", path + ".currentHp", "currentHp (integer) is required");
                }
                if (const auto exIt = entry.find("exPoint"); exIt != entry.end())
                {
                    std::int64_t exPoint = 0;
                    if (!TryInt64(*exIt, exPoint))
                    {
                        AddError(result, "INVALID_FIELD", path + ".exPoint", "exPoint must be an integer");
                    }
                }
            }
        }
    }
    if (const auto it = packet.find("aiUseCards"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.aiUseCards", "aiUseCards must be an array of CardInfo");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                CardState ignoredCard;
                ParseCardInfo((*it)[i], PathIndex("$.aiUseCards", i), rules, entityIndex, ignoredCard, &result);
            }
        }
    }
    if (const auto it = packet.find("heroSpAttributes"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.heroSpAttributes",
                     "heroSpAttributes must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const std::string path = PathIndex("$.heroSpAttributes", i);
                const Json& entry = (*it)[i];
                if (!entry.is_object())
                {
                    AddError(result, "INVALID_FIELD", path, "heroSpAttributes entry must be an object");
                    continue;
                }
                const auto uidIt = entry.find("uid");
                if (uidIt == entry.end() || uidIt->is_null())
                {
                    AddError(result, "MISSING_FIELD", path + ".uid", "uid (string or integer) is required");
                }
                else if (!uidIt->is_string() && !IsInt(*uidIt))
                {
                    AddError(result, "INVALID_FIELD", path + ".uid", "uid must be a string or integer");
                }
                const auto attrIt = entry.find("attribute");
                if (attrIt == entry.end() || attrIt->is_null())
                {
                    AddError(result, "MISSING_FIELD", path + ".attribute",
                             "attribute object is required");
                    continue;
                }
                if (!attrIt->is_object())
                {
                    AddError(result, "INVALID_FIELD", path + ".attribute",
                             "attribute must be an object");
                    continue;
                }
                for (const char* field : kHeroSpAttributeFields)
                {
                    if (const auto fieldIt = attrIt->find(field);
                        fieldIt != attrIt->end() && !fieldIt->is_null())
                    {
                        std::int64_t value = 0;
                        if (!TryInt64(*fieldIt, value))
                        {
                            AddError(result, "INVALID_FIELD", path + ".attribute." + field,
                                     std::string("attribute.") + field + " must be an integer");
                        }
                    }
                }
            }
        }
    }
    if (const auto it = packet.find("skillInfos"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.skillInfos", "skillInfos must be an array");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const std::string path = PathIndex("$.skillInfos", i);
                const Json& entry = (*it)[i];
                if (!entry.is_object())
                {
                    AddError(result, "INVALID_FIELD", path, "skillInfos entry must be an object");
                    continue;
                }
                std::int64_t skillId = 0;
                const auto skillIt = entry.find("skillId");
                if (skillIt == entry.end() || !TryInt64(*skillIt, skillId))
                {
                    AddError(result, "MISSING_FIELD", path + ".skillId",
                             "skillInfos.skillId (integer) is required");
                }
                for (const char* field : {"cd", "needPower", "type"})
                {
                    if (const auto fieldIt = entry.find(field);
                        fieldIt != entry.end() && !fieldIt->is_null())
                    {
                        std::int64_t value = 0;
                        if (!TryInt64(*fieldIt, value))
                        {
                            AddError(result, "INVALID_FIELD", path + "." + field,
                                     std::string("skillInfos.") + field + " must be an integer");
                        }
                    }
                }
            }
        }
    }
    for (const char* key : {"beforeCards1", "teamACards1", "beforeCards2", "teamACards2"})
    {
        const auto it = packet.find(key);
        if (it == packet.end() || it->is_null())
        {
            continue;
        }
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", std::string("$.") + key, std::string(key) + " must be an array of CardInfo");
            continue;
        }
        for (std::size_t i = 0; i < it->size(); ++i)
        {
            CardState ignoredCard;
            ParseCardInfo((*it)[i], PathIndex(std::string("$.") + key, i), rules, entityIndex, ignoredCard, &result);
        }
    }
    if (const auto it = packet.find("redealCards"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.redealCards", "redealCards must be an array of cardInfo arrays");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                const Json& list = it->at(i);
                const std::string base = "$.redealCards[" + std::to_string(i) + "]";
                if (!list.is_array())
                {
                    AddError(result, "INVALID_FIELD", base, "redealCards entry must be an array of CardInfo");
                    continue;
                }
                for (std::size_t j = 0; j < list.size(); ++j)
                {
                    CardState ignoredCard;
                    ParseCardInfo(list.at(j), PathIndex(base, j), rules, entityIndex, ignoredCard, &result);
                }
            }
        }
    }
    if (const auto it = packet.find("waveFights"); it != packet.end() && !it->is_null())
    {
        if (!it->is_array())
        {
            AddError(result, "INVALID_FIELD", "$.waveFights", "waveFights must be an array of FightData objects");
        }
        else
        {
            for (std::size_t i = 0; i < it->size(); ++i)
            {
                ValidateFightSnapshot(it->at(i), PathIndex("$.waveFights", i), result);
            }
        }
    }
}

Json ApplyChangeHeroStep(BattleRuntime& work, const Json& step, int version)
{
    ReplayResult ignored;
    const std::string fromId = ReadOptionalStepId(step, "fromId", "$", ignored);
    const std::string toId = ReadOptionalStepId(step, "toId", "$", ignored);
    Json ev{{"kind", "hero-change"},
            {"fromId", fromId},
            {"toId", toId},
            {"changed", false},
            {"fromFound", false},
            {"targetFound", false},
            {"targetWasInList", false},
            {"fromWasSub", false},
            {"positionMoved", false},
            {"replacements", 0}};

    EntityRuntime* from = FindEntity(work, fromId);
    if (from == nullptr)
    {
        ev["reason"] = "from-missing";
        return ev;
    }
    const std::string fromTeam = from->team;
    const bool fromWasSub = from->isSub;
    const bool fromWasInList = from->inList;
    EntityRuntime* to = FindEntity(work, toId);
    const bool targetFound = to != nullptr;
    const bool targetWasInList = targetFound && to->inList;
    bool positionMoved = false;
    if (to != nullptr && toId != "0")
    {
        const std::int64_t targetPosition = to->position;
        from->position = targetPosition;
        to->position = -1;
        positionMoved = true;
    }

    std::int64_t replacements = 0;
    Json replacedIds = Json::array();
    const auto effectsIt = step.find("actEffect");
    if (effectsIt != step.end() && effectsIt->is_array())
    {
        for (const Json& item : *effectsIt)
        {
            if (!item.is_object() || GetI(item, "effectType") != 107)
            {
                continue;
            }
            const auto entityIt = item.find("entity");
            if (entityIt == item.end() || !entityIt->is_object())
            {
                continue;
            }
            const Json& info = *entityIt;
            const std::string targetId = item.value("targetId", std::string());
            const std::string team = ResolveEntityTeamForEffect(work, info, version, 107, targetId);
            const std::string incomingId = EntityIdFromJson(info.at("uid"));
            const EntityRuntime* existing = FindEntity(work, incomingId);
            const bool existed = existing != nullptr;
            const bool keepSub = existed && existing->isSub;
            const bool keepInList = existed && existing->inList;
            const std::string keepListType = existed ? existing->listType : std::string();
            EntityRuntime incoming = EntityFromInfoPayload(info, team);
            incoming.isSub = keepSub;
            incoming.inList = keepInList;
            if (existed)
            {
                incoming.listType = keepListType;
            }
            (void)UpsertEntity(work, std::move(incoming));
            if (!existed && incomingId != fromId)
            {
                if (EntityRuntime* created = FindEntity(work, incomingId))
                {
                    created->inList = false; // replaceEntityMO creates a dict entry outside every list
                    created->listType = "none";
                }
            }
            ++replacements;
            replacedIds.push_back(incomingId);
        }
    }

    if (targetWasInList)
    {
        if (EntityRuntime* removedTarget = FindEntity(work, toId))
        {
            removedTarget->inList = false;
            removedTarget->isSub = false;
        }
    }
    if (EntityRuntime* insertedFrom = FindEntity(work, fromId))
    {
        insertedFrom->inList = true;
        insertedFrom->isSub = false; // table.insert(originNormalList(side), getById(fromId))
        insertedFrom->listType = "normal";
    }

    std::int64_t activeEntityCount = 0;
    for (const EntityRuntime& entity : work.entities)
    {
        if (entity.inList)
        {
            ++activeEntityCount;
        }
    }
    ev["changed"] = true;
    ev["fromFound"] = true;
    ev["targetFound"] = targetFound;
    ev["targetWasInList"] = targetWasInList;
    ev["fromWasSub"] = fromWasSub;
    ev["fromWasInList"] = fromWasInList;
    ev["fromTeam"] = fromTeam;
    ev["positionMoved"] = positionMoved;
    ev["replacements"] = replacements;
    ev["replacedIds"] = std::move(replacedIds);
    ev["activeEntityCount"] = activeEntityCount;
    return ev;
}

// ---- apply (pass 2; runs on a copy, pre-validated) -----------------------------

void ApplyStepArray(BattleRuntime& work, const CardRuleTable& rules, int version, const Json& packet,
                    const Json& steps, const char* phase, ReplayResult& result, std::int64_t& seq)
{
    if (!steps.is_array())
    {
        return;
    }
    const auto entityIndex = BuildEntityIndex(work);
    for (std::size_t stepIndex = 0; stepIndex < steps.size(); ++stepIndex)
    {
        const Json& step = steps[stepIndex];
        const std::string basePath = std::string("$.") + phase + "[" + std::to_string(stepIndex) + "]";
        const int actType = static_cast<int>(GetI(step, "actType"));
        if (actType == 4)
        {
            Json ev = ApplyChangeHeroStep(work, step, version);
            ev["phase"] = phase;
            ev["step"] = static_cast<std::int64_t>(stepIndex);
            ev["seq"] = ++seq;
            result.events.push_back(std::move(ev));
            continue;
        }
        if (actType == 2)
        {
            AddSkip(result, "SKIPPED_BUFF_STEP", basePath, "BUFF step is ignored by the client calculator");
            continue;
        }
        if (actType == 5)
        {
            const std::int64_t queueBefore = static_cast<std::int64_t>(work.waveFightQueue.size());
            bool consumed = false;
            if (!work.waveFightQueue.empty())
            {
                Json fight = std::move(work.waveFightQueue.front());
                work.waveFightQueue.erase(work.waveFightQueue.begin());
                ApplyFightSnapshot(work, fight, false);
                consumed = true;
            }
            Json ev{{"seq", ++seq},
                    {"phase", phase},
                    {"step", static_cast<std::int64_t>(stepIndex)},
                    {"kind", "wave-change"},
                    {"consumed", consumed},
                    {"queueBefore", queueBefore},
                    {"queueAfter", static_cast<std::int64_t>(work.waveFightQueue.size())},
                    {"entityCount", static_cast<std::int64_t>(work.entities.size())},
                    {"isFinish", work.isFinish},
                    {"fieldCurRound", work.fieldCurRound},
                    {"progress", work.progress},
                    {"progressMax", work.progressMax}};
            result.events.push_back(std::move(ev));
            continue;
        }
        if (actType != 1 && actType != 3 && actType != 6)
        {
            continue; // validation rejected unsupported act types
        }
        const auto& effects = step.at("actEffect");
        for (std::size_t effectIndex = 0; effectIndex < effects.size(); ++effectIndex)
        {
            const Json& effect = effects[effectIndex];
            const std::string path = basePath + ".actEffect[" + std::to_string(effectIndex) + "]";
            const int effectType = static_cast<int>(GetI(effect, "effectType"));
            Json ev{{"phase", phase},
                    {"step", static_cast<std::int64_t>(stepIndex)},
                    {"effect", static_cast<std::int64_t>(effectIndex)},
                    {"effectType", effectType}};
            if (const auto it = step.find("fromId"); it != step.end() && it->is_string())
            {
                ev["fromId"] = it->get<std::string>();
            }
            if (const auto it = step.find("toId"); it != step.end() && it->is_string())
            {
                ev["toId"] = it->get<std::string>();
            }
            if (const auto it = step.find("actId"); it != step.end() && IsInt(*it))
            {
                ev["actId"] = GetI(step, "actId");
            }
            const auto emit = [&](Json payload) {
                payload["seq"] = ++seq;
                result.events.push_back(std::move(payload));
            };
            const auto skip = [&](const std::string& code, const std::string& message) {
                AddSkip(result, code, path, message);
            };

            if (IsNoopEffect(effectType))
            {
                ev["kind"] = "noop";
                ev["emptyHandler"] = true;
                emit(ev);
                continue;
            }

            if (effectType == 158 || effectType == 161)
            {
                const bool active = effectType == 161;
                work.forceParallelSkill = active;     // FightModel.forceParallelSkill
                work.bfsgUniqueSkillActive = active;  // BeiFangShaoGeUniqueSkill
                ev["kind"] = active ? "bfsg-skill-start" : "bfsg-skill-end";
                ev["forceParallelSkill"] = work.forceParallelSkill;
                ev["bfsgUniqueSkillActive"] = work.bfsgUniqueSkillActive;
                emit(ev);
                continue;
            }

            if (effectType == 241)
            {
                const std::string text = effect.value("reserveStr", std::string());
                std::vector<std::string> candidates;
                std::size_t start = 0;
                while (true)
                {
                    const std::size_t pos = text.find('#', start);
                    if (pos == std::string::npos)
                    {
                        candidates.push_back(text.substr(start));
                        break;
                    }
                    candidates.push_back(text.substr(start, pos - start));
                    start = pos + 1;
                }
                Json candidateUids = Json::array();
                for (const std::string& candidate : candidates)
                {
                    candidateUids.push_back(candidate);
                }
                Json entityId = nullptr;
                if (const auto targetIt = effect.find("targetId");
                    targetIt != effect.end() && !targetIt->is_null() &&
                    (targetIt->is_string() || IsInt(*targetIt)))
                {
                    const std::string id = EntityIdFromJson(*targetIt);
                    if (!id.empty())
                    {
                        entityId = id;
                    }
                }
                work.notifyContract = Json{{"entityId", entityId}, {"candidateUids", candidateUids}};
                ev["kind"] = "notify-contract-bind";
                ev["entityId"] = entityId;
                ev["candidateUids"] = candidateUids;
                emit(ev);
                continue;
            }

            if (effectType == 318)
            {
                const std::int64_t delta = GetI(effect, "effectNum");
                const std::int64_t effectiveBefore = work.maxRound - work.roundOffset;
                ev["kind"] = "round-offset";
                ev["maxRoundBefore"] = work.maxRound;
                ev["roundOffsetBefore"] = work.roundOffset;
                ev["effectiveMaxBefore"] = effectiveBefore;
                work.maxRound = effectiveBefore + delta; // maxRound = getMaxRound() + offset
                work.roundOffset = delta;                // setRoundOffset(offset)
                ev["maxRoundAfter"] = work.maxRound;
                ev["roundOffsetAfter"] = work.roundOffset;
                ev["effectiveMaxAfter"] = work.maxRound - work.roundOffset;
                emit(ev);
                continue;
            }

            if (IsPresentationOnlyEffect(effectType))
            {
                ev["kind"] = "presentation";
                ev["presentationOnly"] = true;
                emit(ev);
                continue;
            }

            if (effectType == 358)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                const std::int64_t crystal = GetI(effect, "effectNum");
                ev["kind"] = "heat-scale-crystal-select";
                ev["teamType"] = teamType;
                ev["crystal"] = crystal;
                const auto scaleIt = work.heatScaleByTeam.find(teamType);
                if (scaleIt == work.heatScaleByTeam.end())
                {
                    // FightWorkCrystalSelect358 calls data:setCrystal on the
                    // team's existing heatScale; it does not create one.
                    ev["applied"] = false;
                    ev["reason"] = "heat-scale-missing";
                }
                else
                {
                    ev["crystalBefore"] = scaleIt->second.crystal;
                    scaleIt->second.crystal = crystal; // FightDataHeatScale:setCrystal
                    ev["crystalAfter"] = scaleIt->second.crystal;
                    ev["applied"] = true;
                }
                emit(ev);
                continue;
            }

            if (effectType == 388)
            {
                work.qteTotal = GetI(effect, "effectNum"); // setQteTotal(value)
                ev["kind"] = "qte-total-damage-update";
                ev["qteTotal"] = work.qteTotal;
                emit(ev);
                continue;
            }

            if (effectType == 138 || effectType == 139 || effectType == 140 || effectType == 340)
            {
                if (effectType == 139)
                {
                    const Json& reserve = effect.at("reserveId");
                    std::int64_t targetId = 0;
                    if (!TryInt64(reserve, targetId))
                    {
                        (void)ParseInt64Text(reserve.get<std::string>(), targetId);
                    }
                    const auto currentId =
                        work.magicCircle.has_value() ? MagicCircleIdFromJson(*work.magicCircle) : std::nullopt;
                    const bool deleted = currentId.has_value() && *currentId == targetId;
                    if (deleted)
                    {
                        // FightMagicCircleInfo:deleteData sets only magicCircleId=nil;
                        // the other persisted fields remain until a later refreshData.
                        work.magicCircle->erase("magicCircleId");
                    }
                    ev["kind"] = "magic-circle-delete";
                    ev["deleted"] = deleted;
                    ev["magicCircleId"] = targetId;
                    ev["magicCircle"] =
                        work.magicCircle.has_value() ? Json(*work.magicCircle) : Json(nullptr);
                    emit(ev);
                    continue;
                }

                const Json& incoming = effect.at("magicCircle");
                bool applied = true;
                if (effectType == 140)
                {
                    const auto currentId =
                        work.magicCircle.has_value() ? MagicCircleIdFromJson(*work.magicCircle) : std::nullopt;
                    const auto incomingId = MagicCircleIdFromJson(incoming);
                    const bool sameId = currentId.has_value() == incomingId.has_value() &&
                                        (!currentId.has_value() || *currentId == *incomingId);
                    applied = sameId;
                }
                if (applied)
                {
                    work.magicCircle = NormalizeMagicCircleInfoForState(incoming);
                }
                const auto incomingId = MagicCircleIdFromJson(incoming);
                ev["kind"] = effectType == 138   ? "magic-circle-add"
                             : effectType == 140 ? "magic-circle-update"
                                                 : "magic-circle-upgrade";
                ev["applied"] = applied;
                if (!applied)
                {
                    ev["reason"] = "id-mismatch";
                }
                ev["magicCircleId"] = incomingId.has_value() ? Json(*incomingId) : Json(nullptr);
                ev["magicCircle"] =
                    work.magicCircle.has_value() ? Json(*work.magicCircle) : Json(nullptr);
                emit(ev);
                continue;
            }

            if (effectType == 270)
            {
                std::vector<std::size_t> indices;
                (void)ParseHashIndices(effect.value("reserveStr", std::string()), indices);
                ev["kind"] = "hand-remove";
                const std::size_t before = work.hand.size();
                if (!indices.empty())
                {
                    std::vector<bool> remove(before, false);
                    for (const std::size_t oneBased : indices)
                    {
                        if (oneBased >= 1 && oneBased <= before)
                        {
                            remove[oneBased - 1] = true;
                        }
                    }
                    for (std::size_t i = before; i > 0; --i)
                    {
                        if (remove[i - 1])
                        {
                            work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(i - 1));
                        }
                    }
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 258)
            {
                // playEffect258: teamType must be MySide regardless of version;
                // remove hand[effectNum] if present, never combine.
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType != 1)
                {
                    skip("SKIPPED_OTHER_SIDE_HAND_EFFECT", "teamType is not MySide; playEffect258 returns");
                    continue;
                }
                const std::int64_t indexI = GetI(effect, "effectNum");
                ev["kind"] = "hand-remove";
                ev["handIndex"] = indexI;
                const std::size_t before = work.hand.size();
                if (indexI >= 1 && static_cast<std::size_t>(indexI) <= before)
                {
                    work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(indexI - 1));
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (IsHandEffect(effectType) && version >= 1)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType != 1)
                {
                    skip("SKIPPED_OTHER_SIDE_HAND_EFFECT", "teamType is not MySide; cardChangeIsMySide() skips it");
                    continue;
                }
            }

            if (effectType == 157)
            {
                // playEffect157: teamType is required to be MySide when
                // version>=1 (handled above); remove hand[effectNum], no combine.
                const std::int64_t indexI = GetI(effect, "effectNum");
                ev["kind"] = "hand-remove";
                ev["handIndex"] = indexI;
                const std::size_t before = work.hand.size();
                if (indexI >= 1 && static_cast<std::size_t>(indexI) <= before)
                {
                    work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(indexI - 1));
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 141)
            {
                // playEffect141: teamType MySide for version>=1 (checked above);
                // mark valid hand[reserveStr] entries tempCard=true, no combine.
                std::vector<std::size_t> indices;
                (void)ParseHashIndices(effect.value("reserveStr", std::string()), indices);
                ev["kind"] = "hand-temp-mark";
                Json marked = Json::array();
                for (const std::size_t oneBased : indices)
                {
                    if (oneBased >= 1 && oneBased <= work.hand.size())
                    {
                        work.hand[oneBased - 1].tempCard = true;
                        marked.push_back(static_cast<std::int64_t>(oneBased));
                    }
                }
                ev["markedIndexes"] = std::move(marked);
                ev["handSize"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 338)
            {
                std::vector<std::pair<std::size_t, std::int64_t>> changes;
                (void)ParseCardEnergyChanges(effect.value("reserveStr", std::string()), changes);
                ev["kind"] = "card-energy-change";
                Json applied = Json::array();
                for (const auto& [oneBased, delta] : changes)
                {
                    if (oneBased >= 1 && oneBased <= work.hand.size())
                    {
                        work.hand[oneBased - 1].energy += static_cast<int>(delta);
                        applied.push_back({{"index", static_cast<std::int64_t>(oneBased)}, {"delta", delta}});
                    }
                }
                ev["changes"] = std::move(applied);
                ev["handSize"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }
            if (effectType == 378)
            {
                // playEffect378: teamType checked above when version>=1; insert
                // cardInfo at 1-based insertIndex (1..size+1), never combine.
                const std::int64_t indexI = GetI(effect, "effectNum");
                if (indexI < 1 || static_cast<std::size_t>(indexI) > work.hand.size() + 1)
                {
                    skip("SKIPPED_INSERT_INDEX_MISSING",
                         "effect 378 insert index is outside 1..hand.size()+1; client table.insert would fail");
                    continue;
                }
                CardState card;
                if (!ParseCardInfo(effect.at("cardInfo"), path + ".cardInfo", rules, entityIndex, card, nullptr))
                {
                    continue;
                }
                const std::size_t index = static_cast<std::size_t>(indexI - 1);
                work.hand.insert(work.hand.begin() + static_cast<std::ptrdiff_t>(index), std::move(card));
                ev["kind"] = "hand-insert";
                ev["insertIndex"] = indexI;
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size() - 1);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (IsTargetEffect(effectType))
            {
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr)
                {
                    continue; // validation rejected unknown targets
                }
                ev["targetId"] = targetId;
                const std::int64_t effectNum = GetI(effect, "effectNum");
                const auto hurtIt = effect.find("hurtInfo");
                const bool hasHurt = hurtIt != effect.end() && hurtIt->is_object();

                switch (effectType)
                {
                case 2:
                case 3:
                case 130:
                case 131:
                case 267:
                case 268:
                case 282: {
                    ev["kind"] = effectType == 2     ? "damage"
                                 : effectType == 3   ? "crit"
                                 : effectType == 130 ? "origin-damage"
                                 : effectType == 131 ? "origin-crit"
                                 : effectType == 267 ? "additional-damage"
                                 : effectType == 268 ? "additional-damage-crit"
                                                     : "share-hurt";
                    if (!hasHurt)
                    {
                        ev["hpBefore"] = target->currentHp;
                        ev["hpAfter"] = target->currentHp;
                        emit(ev);
                        skip("SKIPPED_NO_TARGET_HP_CHANGE", "hurtInfo missing; processHurtInfo returns without changes");
                        continue;
                    }
                    const HurtOutcome hurt = ApplyHurtInfo(work, *target, *hurtIt);
                    ev["hpBefore"] = hurt.hpBefore;
                    ev["hpAfter"] = hurt.hpAfter;
                    ev["damage"] = hurt.damage;
                    ev["reduceHp"] = hurt.reduceHp;
                    ev["toughnessValueDelta"] = hurt.toughnessValueDelta;
                    ev["toughnessPointDelta"] = hurt.toughnessPointDelta;
                    ev["shieldBefore"] = hurt.shieldBefore;
                    ev["shieldAfter"] = hurt.shieldAfter;
                    ev["reduceShield"] = hurt.reduceShield;
                    ev["reduceTeamShareShield"] = hurt.reduceTeamShareShield;
                    ev["absorbAnalysed"] = hurt.absorbAnalysed;
                    ev["broken"] = hurt.broken;
                    AttachHurtAttribution(ev, hurt);
                    emit(ev);
                    continue;
                }
                case 4: {
                    ev["kind"] = "heal";
                    ev["hpBefore"] = target->currentHp;
                    SetHpClamped(*target, target->currentHp + effectNum);
                    ev["effectNum"] = effectNum;
                    ev["hpAfter"] = target->currentHp;
                    if (hasHurt)
                    {
                        ev["hurt"] = HurtOutcomeJson(ApplyHurtInfo(work, *target, *hurtIt));
                        ev["hpAfter"] = target->currentHp;
                    }
                    emit(ev);
                    continue;
                }
                case 12:
                case 57:
                case 195: {
                    ev["kind"] = "hp-add";
                    ev["hpBefore"] = target->currentHp;
                    ev["effectNum"] = effectNum;
                    SetHpClamped(*target, target->currentHp + effectNum);
                    ev["hpAfter"] = target->currentHp;
                    if (hasHurt)
                    {
                        ev["hurt"] = HurtOutcomeJson(ApplyHurtInfo(work, *target, *hurtIt));
                        ev["hpAfter"] = target->currentHp;
                    }
                    emit(ev);
                    continue;
                }
                case 18:
                case 192:
                case 193:
                case 202:
                case 253:
                case 263:
                case 264:
                case 314: {
                    ev["kind"] = "hp-sub";
                    ev["hpBefore"] = target->currentHp;
                    ev["effectNum"] = effectNum;
                    SetHpClamped(*target, target->currentHp - effectNum);
                    ev["hpAfter"] = target->currentHp;
                    if (hasHurt)
                    {
                        ev["hurt"] = HurtOutcomeJson(ApplyHurtInfo(work, *target, *hurtIt));
                        ev["hpAfter"] = target->currentHp;
                    }
                    emit(ev);
                    continue;
                }
                case 9: {
                    ev["kind"] = "dead";
                    ev["deadBefore"] = target->dead;
                    ev["statusBefore"] = target->status;
                    target->dead = true;
                    target->status = 2; // FightEnum.EntityStatus.Dead
                    ev["deadAfter"] = target->dead;
                    ev["statusAfter"] = target->status;
                    emit(ev);
                    continue;
                }
                case 25: {
                    ev["kind"] = "shield";
                    ev["shieldBefore"] = target->shieldValue;
                    target->shieldValue = effectNum; // setShield(effectNum)
                    ev["shieldAfter"] = target->shieldValue;
                    ev["effectNum"] = effectNum;
                    emit(ev);
                    continue;
                }
                case 62:
                case 228: {
                    ev["kind"] = "shield";
                    ev["shieldBefore"] = target->shieldValue;
                    target->shieldValue = effectType == 62 ? 0 : effectNum;
                    ev["shieldAfter"] = target->shieldValue;
                    ev["effectNum"] = effectType == 62 ? 0 : effectNum;
                    emit(ev);
                    continue;
                }
                case 271: {
                    ev["kind"] = "shield-add";
                    ev["shieldBefore"] = target->shieldValue;
                    target->shieldValue += effectNum;
                    ev["shieldAfter"] = target->shieldValue;
                    ev["effectNum"] = effectNum;
                    emit(ev);
                    continue;
                }
                case 235: {
                    ev["kind"] = "sub-hero-hp-change";
                    ev["hpBefore"] = target->currentHp;
                    ev["effectNum"] = effectNum;
                    target->currentHp += effectNum; // playEffect235: direct assignment, no clamp
                    ev["hpAfter"] = target->currentHp;
                    emit(ev);
                    continue;
                }
                case 236: {
                    ev["kind"] = "guard-change";
                    ev["guardBefore"] = target->guard;
                    ev["effectNum"] = effectNum;
                    target->guard += effectNum; // playEffect236: entityMO.guard = guard + effectNum
                    ev["guardAfter"] = target->guard;
                    emit(ev);
                    continue;
                }
                case 108: {
                    ev["kind"] = "max-hp-change";
                    ev["maxHpBefore"] = target->maxHp;
                    ev["maxHpAfter"] = effectNum;
                    ev["hpBefore"] = target->currentHp;
                    target->maxHp = effectNum; // playEffect108: attrMO.hp = effectNum
                    ev["hpAfter"] = target->currentHp;
                    emit(ev);
                    continue;
                }
                case 111: {
                    ev["kind"] = "ex-point";
                    ev["exPointBefore"] = target->exPoint;
                    ev["effectNum"] = effectNum;
                    target->exPoint += effectNum; // playEffect111: getExPoint() + effectNum
                    ev["exPointAfter"] = target->exPoint;
                    emit(ev);
                    continue;
                }
                case 97: {
                    ev["kind"] = "career-change";
                    ev["careerBefore"] = target->career;
                    target->career = effectNum; // playEffect97: entityMO.career = effectNum
                    ev["careerAfter"] = target->career;
                    emit(ev);
                    continue;
                }
                case 91: {
                    if (target->exPointType != 0)
                    {
                        skip("SKIPPED_NON_COMMON_EXPOINT",
                             "exPointType is not Common; playEffect91 returns");
                        continue;
                    }
                    ev["kind"] = "ex-point-max-add";
                    ev["before"] = target->expointMaxAdd;
                    target->expointMaxAdd += effectNum; // changeExpointMaxAdd
                    ev["after"] = target->expointMaxAdd;
                    emit(ev);
                    continue;
                }
                case 113: {
                    if (target->exPointType != 0)
                    {
                        skip("SKIPPED_NON_COMMON_EXPOINT",
                             "exPointType is not Common; playEffect113 returns");
                        continue;
                    }
                    ev["kind"] = "ex-skill-point-change";
                    ev["before"] = target->exSkillPointChange;
                    target->exSkillPointChange += effectNum; // changeServerUniqueCost
                    ev["after"] = target->exSkillPointChange;
                    emit(ev);
                    continue;
                }
                case 127: {
                    const std::int64_t powerId = GetI(effect, "configEffect");
                    const auto found = target->powerInfos.find(powerId);
                    if (found == target->powerInfos.end())
                    {
                        continue; // getPowerInfo(powerId) returns nil -> no-op
                    }
                    ev["kind"] = "power-max-add";
                    ev["powerId"] = powerId;
                    ev["before"] = found->second.max;
                    found->second.max += effectNum; // changePowerMax
                    ev["after"] = found->second.max;
                    emit(ev);
                    continue;
                }
                case 128: {
                    const std::int64_t powerId = GetI(effect, "configEffect");
                    const auto found = target->powerInfos.find(powerId);
                    if (found == target->powerInfos.end())
                    {
                        continue; // getPowerInfo(powerId) returns nil -> no-op
                    }
                    ev["kind"] = "power-change";
                    ev["powerId"] = powerId;
                    ev["before"] = found->second.num;
                    found->second.num += effectNum; // powerData.num = old_num + effectNum
                    ev["after"] = found->second.num;
                    emit(ev);
                    continue;
                }
                case 295: {
                    const Json& info = effect.at("powerInfo");
                    const std::int64_t powerId = GetI(info, "powerId");
                    const auto found = target->powerInfos.find(powerId);
                    const bool existed = found != target->powerInfos.end();
                    Json before = nullptr;
                    if (existed)
                    {
                        before = Json{{"powerId", found->second.powerId},
                                      {"num", found->second.num},
                                      {"max", found->second.max}};
                    }
                    target->powerInfos[powerId] =
                        PowerInfoState{powerId, GetI(info, "num"), GetI(info, "max")};
                    const PowerInfoState& after = target->powerInfos.at(powerId);
                    ev["kind"] = "power-info-change";
                    ev["powerId"] = powerId;
                    ev["existed"] = existed;
                    ev["before"] = std::move(before);
                    ev["after"] = Json{{"powerId", after.powerId}, {"num", after.num}, {"max", after.max}};
                    emit(ev);
                    continue;
                }
                case 174: {
                    ev["kind"] = "notify-upgrade-hero";
                    ev["effectNum"] = effectNum;
                    const bool inserted = target->canUpgradeIds.insert(effectNum).second;
                    ev["added"] = inserted;
                    Json ids = Json::array();
                    for (const std::int64_t id : target->canUpgradeIds)
                    {
                        ids.push_back(id);
                    }
                    ev["canUpgradeIds"] = std::move(ids);
                    emit(ev);
                    continue;
                }
                case 214: {
                    ev["kind"] = "ex-point-overflow-bank";
                    ev["storedExPointBefore"] = target->storedExPoint;
                    target->storedExPoint += effectNum;
                    ev["storedExPointAfter"] = target->storedExPoint;
                    if (const auto buffIt = effect.find("buff"); buffIt != effect.end() && buffIt->is_object())
                    {
                        const std::string key = BuffUidKey(buffIt->at("uid"));
                        const auto found = key.empty() ? target->buffs.end() : target->buffs.find(key);
                        const bool updated = found != target->buffs.end();
                        if (updated)
                        {
                            found->second = *buffIt;
                            const auto ownerIt = work.buffOwners.find(key);
                            if (ownerIt != work.buffOwners.end() && ownerIt->second == targetId)
                            {
                                work.buffDict[key] = found->second;
                            }
                        }
                        ev["buffUpdated"] = updated;
                    }
                    emit(ev);
                    continue;
                }
                case 368: {
                    std::vector<std::int64_t> weakCareers;
                    (void)ParseCommaInt64List(effect.value("reserveStr", std::string()), weakCareers);
                    Json before = Json::array();
                    for (const std::int64_t id : target->weakCareers)
                    {
                        before.push_back(id);
                    }
                    Json after = Json::array();
                    for (const std::int64_t id : weakCareers)
                    {
                        after.push_back(id);
                    }
                    target->weakCareers = weakCareers;
                    ev["kind"] = "career-weak-set";
                    ev["weakCareersBefore"] = std::move(before);
                    ev["weakCareersAfter"] = std::move(after);
                    emit(ev);
                    continue;
                }
                case 369:
                case 370: {
                    std::int64_t point = 0;
                    std::int64_t value = 0;
                    (void)ParseCommaInt64Pair(effect.value("reserveStr", std::string()), point, value);
                    ev["kind"] = effectType == 369 ? "toughness-recover" : "toughness-change";
                    ev["toughnessPointBefore"] = target->toughnessPoint;
                    ev["toughnessValueBefore"] = target->toughnessValue;
                    ev["brokenBefore"] = target->isBroken;
                    if (effectType == 369)
                    {
                        target->toughnessPoint = point;
                        target->toughnessValue = value;
                        target->isBroken = false;
                    }
                    else
                    {
                        target->toughnessPoint += point;
                        target->toughnessValue += value;
                    }
                    ev["toughnessPointAfter"] = target->toughnessPoint;
                    ev["toughnessValueAfter"] = target->toughnessValue;
                    ev["brokenAfter"] = target->isBroken;
                    emit(ev);
                    continue;
                }
                case 375: {
                    std::int64_t point = 0;
                    std::int64_t value = 0;
                    bool broken = false;
                    const std::string text = effect.value("reserveStr", std::string());
                    if (!text.empty())
                    {
                        const std::size_t firstBar = text.find('|');
                        const std::string first =
                            firstBar == std::string::npos ? text : text.substr(0, firstBar);
                        (void)ParseCommaInt64Pair(first, point, value);
                        if (firstBar != std::string::npos)
                        {
                            const std::size_t secondBar = text.find('|', firstBar + 1);
                            if (secondBar != std::string::npos)
                            {
                                broken = text.substr(secondBar + 1) == "1";
                            }
                        }
                    }
                    ev["kind"] = "toughness-reset";
                    ev["toughnessPointBefore"] = target->toughnessPoint;
                    ev["toughnessValueBefore"] = target->toughnessValue;
                    ev["brokenBefore"] = target->isBroken;
                    target->toughnessPoint = point;
                    target->toughnessValue = value;
                    target->isBroken = broken;
                    ev["toughnessPointAfter"] = target->toughnessPoint;
                    ev["toughnessValueAfter"] = target->toughnessValue;
                    ev["brokenAfter"] = target->isBroken;
                    emit(ev);
                    continue;
                }
                case 389: {
                    ev["kind"] = "entity-status-update";
                    ev["statusBefore"] = target->status;
                    ev["deadBefore"] = target->dead;
                    target->status = effectNum; // playEffect389: entityMo:setStatus(effectNum)
                    target->dead = effectNum == 2; // EntityStatus.Dead
                    ev["statusAfter"] = target->status;
                    ev["deadAfter"] = target->dead;
                    emit(ev);
                    continue;
                }
                case 38:
                case 40:
                case 109:
                case 110:
                case 41: {
                    ev["kind"] = "set-hp";
                    ev["hpBefore"] = target->currentHp;
                    ev["effectNum"] = effectNum;
                    if (effectType == 38)
                    {
                        SetHpClamped(*target, target->currentHp - effectNum); // playEffect38
                    }
                    else if (effectType == 40)
                    {
                        SetHpClamped(*target, effectNum); // playEffect40: setHp(effectNum)
                    }
                    else if (effectType == 109)
                    {
                        SetHpClamped(*target, effectNum); // playEffect109: setHp(effectNum)
                    }
                    else if (effectType == 110)
                    {
                        SetHpClamped(*target, 0); // playEffect110: setHp(0), no dead flag
                    }
                    else
                    {
                        ev["shieldBefore"] = target->shieldValue;
                        SetHpClamped(*target, target->currentHp + effectNum); // playEffect41
                        target->shieldValue = 0;
                        ev["shieldAfter"] = target->shieldValue;
                    }
                    ev["hpAfter"] = target->currentHp;
                    if (hasHurt)
                    {
                        ev["hurt"] = HurtOutcomeJson(ApplyHurtInfo(work, *target, *hurtIt));
                        ev["hpAfter"] = target->currentHp;
                    }
                    emit(ev);
                    continue;
                }
                default:
                    continue;
                }
            }

            if (effectType == 77)
            {
                ev["kind"] = "extra-move";
                ev["extraMoveActBefore"] = work.extraMoveAct;
                work.extraMoveAct = GetI(effect, "effectNum"); // playEffect77
                ev["extraMoveActAfter"] = work.extraMoveAct;
                emit(ev);
                continue;
            }

            if (effectType == 291)
            {
                ev["kind"] = "simple-polarization-level";
                ev["before"] = work.simplePolarizationLevel;
                work.simplePolarizationLevel = GetI(effect, "effectNum"); // playEffect291
                ev["after"] = work.simplePolarizationLevel;
                emit(ev);
                continue;
            }
            if (effectType == 356)
            {
                ev["kind"] = "max-round-offset";
                ev["before"] = work.maxRoundOffset;
                work.maxRoundOffset += GetI(effect, "effectNum"); // playEffect356
                ev["after"] = work.maxRoundOffset;
                emit(ev);
                continue;
            }
            if (effectType == 188 || effectType == 189 || effectType == 190)
            {
                std::int64_t* field = nullptr;
                const char* fieldName = "";
                if (effectType == 188)
                {
                    field = &work.rougeMagicLimit; // ExIndexForRouge.MagicLimit = 3
                    fieldName = "magicLimit";
                }
                else if (effectType == 189)
                {
                    field = &work.rougeMagic; // ExIndexForRouge.Magic = 2
                    fieldName = "magic";
                }
                else
                {
                    field = &work.rougeCoin; // ExIndexForRouge.Coin = 1
                    fieldName = "coin";
                }
                ev["kind"] = "rouge-ex-change";
                ev["field"] = fieldName;
                ev["delta"] = GetI(effect, "effectNum");
                ev["before"] = *field;
                *field += GetI(effect, "effectNum");
                ev["after"] = *field;
                emit(ev);
                continue;
            }
            if (effectType == 272)
            {
                ev["kind"] = "indicator-change";
                ev["indicatorId"] = 165; // FightEnum.IndicatorId.PaTaScore
                ev["mode"] = "add";
                ev["before"] = work.indicatorDict[165];
                work.indicatorDict[165] += GetI(effect, "effectNum");
                ev["after"] = work.indicatorDict[165];
                emit(ev);
                continue;
            }
            if (effectType == 283)
            {
                ev["kind"] = "player-finisher-info";
                ev["before"] = work.playerFinisherInfo.has_value() ? Json(*work.playerFinisherInfo)
                                                                  : Json(nullptr);
                const auto infoIt = effect.find("playerFinisherInfo");
                if (infoIt == effect.end() || infoIt->is_null())
                {
                    work.playerFinisherInfo.reset(); // coverData(nil, old) -> nil
                }
                else
                {
                    work.playerFinisherInfo = *infoIt; // coverData replaces keys from incoming
                }
                ev["after"] = work.playerFinisherInfo.has_value() ? Json(*work.playerFinisherInfo)
                                                                 : Json(nullptr);
                emit(ev);
                continue;
            }
            if (effectType == 134)
            {
                const auto summonedIt = effect.find("summoned");
                if (summonedIt == effect.end() || summonedIt->is_null())
                {
                    continue; // playEffect134: missing summoned payload returns
                }
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr)
                {
                    continue;
                }
                const Json& info = *summonedIt;
                const std::string key = BuffUidKey(info.at("uid"));
                if (key.empty())
                {
                    continue;
                }
                Json entry = Json::object();
                for (const char* field : {"summonedId", "level", "uid", "fromUid"})
                {
                    if (const auto fieldIt = info.find(field);
                        fieldIt != info.end() && !fieldIt->is_null())
                    {
                        entry[field] = *fieldIt;
                    }
                }
                const bool replaced = target->summoned.find(key) != target->summoned.end();
                ev["kind"] = "summoned-add";
                ev["targetId"] = targetId;
                ev["summonedUid"] = info.at("uid");
                ev["replaced"] = replaced;
                ev["summonedCountBefore"] = static_cast<std::int64_t>(target->summoned.size());
                target->summoned[key] = entry;
                ev["summonedCountAfter"] = static_cast<std::int64_t>(target->summoned.size());
                emit(ev);
                continue;
            }
            if (effectType == 135 || effectType == 136)
            {
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr)
                {
                    continue;
                }
                const std::string key = BuffUidKey(effect.at("reserveId"));
                auto summonedIt = target->summoned.find(key);
                if (summonedIt == target->summoned.end())
                {
                    continue; // getData(uid) returns nil
                }
                ev["targetId"] = targetId;
                ev["summonedUid"] = effect.at("reserveId");
                if (effectType == 135)
                {
                    ev["kind"] = "summoned-del";
                    ev["summonedCountBefore"] = static_cast<std::int64_t>(target->summoned.size());
                    target->summoned.erase(summonedIt);
                    ev["summonedCountAfter"] = static_cast<std::int64_t>(target->summoned.size());
                }
                else
                {
                    ev["kind"] = "summoned-level-up";
                    ev["beforeLevel"] = GetI(summonedIt->second, "level");
                    ev["delta"] = GetI(effect, "effectNum");
                    summonedIt->second["level"] =
                        GetI(summonedIt->second, "level") + GetI(effect, "effectNum");
                    ev["afterLevel"] = GetI(summonedIt->second, "level");
                }
                emit(ev);
                continue;
            }
            if (effectType == 275)
            {
                const std::int64_t side = GetI(effect, "effectNum");
                if (side != 1 && side != 2)
                {
                    continue; // FightASFDDataMgr:changeEnergy ignores other sides
                }
                std::int64_t& energy = side == 1 ? work.asfdMySideEnergy : work.asfdEnemySideEnergy;
                ev["kind"] = "team-energy-change";
                ev["side"] = side;
                ev["delta"] = GetI(effect, "effectNum1");
                ev["before"] = energy;
                energy += GetI(effect, "effectNum1");
                ev["after"] = energy;
                emit(ev);
                continue;
            }
            if (effectType == 323)
            {
                const Json& tasks = effect.at("fightTasks");
                Json changedIds = Json::array();
                for (const Json& task : tasks)
                {
                    const std::int64_t taskId = GetI(task, "taskId");
                    Json normalized = Json::object();
                    for (const char* field : {"taskId", "status", "values"})
                    {
                        if (const auto fieldIt = task.find(field);
                            fieldIt != task.end() && !fieldIt->is_null())
                        {
                            normalized[field] = *fieldIt;
                        }
                    }
                    work.fightTasks[taskId] = std::move(normalized); // coverData full-field replacement
                    changedIds.push_back(taskId);
                }
                ev["kind"] = "fight-task-update";
                ev["taskIds"] = std::move(changedIds);
                ev["taskCountAfter"] = static_cast<std::int64_t>(work.fightTasks.size());
                emit(ev);
                continue;
            }
            if (effectType >= 384 && effectType <= 387)
            {
                const auto qteIt = effect.find("qteInfo");
                if (qteIt == effect.end() || qteIt->is_null())
                {
                    continue; // updateByInfo(nil) logs and returns; getStatus not called
                }
                int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType == 0)
                {
                    teamType = 1; // MySide default
                }
                if (teamType != 1 && teamType != 2)
                {
                    continue; // validation rejects other values
                }
                Json normalized = Json::object();
                normalized["max"] = GetI(*qteIt, "max");
                normalized["energies"] = qteIt->at("energies"); // clear + copy energies
                normalized["threshold"] = GetI(*qteIt, "threshold");
                normalized["status"] = GetI(*qteIt, "status");
                if (const auto realIt = qteIt->find("realMax");
                    realIt != qteIt->end() && !realIt->is_null())
                {
                    normalized["realMax"] = *realIt;
                }
                else
                {
                    normalized["realMax"] = nullptr;
                }
                work.qteInfo[teamType] = normalized; // FightQTEInfoData:updateByInfo
                const std::int64_t status = GetI(normalized, "status");
                if (status == 2)
                {
                    work.qteEnteredSecondStage = true; // QTE_SECOND
                }
                else if (status == 1)
                {
                    work.qteEnteredSecondStage = false; // QTE_FIRST clears
                }
                ev["kind"] = "qte-info-update";
                ev["teamType"] = teamType;
                ev["info"] = normalized;
                ev["status"] = status;
                ev["enteredSecondStage"] = work.qteEnteredSecondStage;
                emit(ev);
                continue;
            }
            if (effectType == 390 || effectType == 391)
            {
                const auto clueIt = effect.find("cluePosition");
                if (clueIt == effect.end() || clueIt->is_null())
                {
                    continue; // updateClueInfo: nil cluePosition returns
                }
                int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType == 0)
                {
                    teamType = 1;
                }
                if (teamType != 1 && teamType != 2)
                {
                    continue;
                }
                const Json& cluePosition = *clueIt;
                const std::int64_t position = GetI(cluePosition, "position");
                const auto cluesIt = cluePosition.find("clues");
                const bool hasClues = cluesIt != cluePosition.end() && cluesIt->is_array();
                const auto countClues = [&work, teamType]() -> std::int64_t {
                    std::int64_t total = 0;
                    const auto teamIt = work.clueArea.find(teamType);
                    if (teamIt == work.clueArea.end())
                    {
                        return 0;
                    }
                    for (const auto& [pos, clues] : teamIt->second)
                    {
                        (void)pos;
                        total += static_cast<std::int64_t>(clues.size());
                    }
                    return total;
                };
                const auto normalizeClue = [](const Json& clue) -> Json {
                    Json uid = 0;
                    Json entityUid = 0;
                    Json clueId = 0;
                    if (const auto it = clue.find("uid"); it != clue.end() && !it->is_null())
                    {
                        uid = *it;
                    }
                    if (const auto it = clue.find("entityUid"); it != clue.end() && !it->is_null())
                    {
                        entityUid = *it;
                    }
                    if (const auto it = clue.find("clueId"); it != clue.end() && !it->is_null())
                    {
                        clueId = *it;
                    }
                    return Json{{"uid", uid}, {"entityUid", entityUid}, {"clueId", clueId}};
                };
                ev["teamType"] = teamType;
                ev["position"] = position;
                if (effectType == 390)
                {
                    const std::int64_t before = countClues();
                    auto& clueMap = work.clueArea[teamType][position]; // getOrCreatePositionData
                    std::int64_t changed = 0;
                    Json changedUids = Json::array();
                    if (hasClues)
                    {
                        for (const Json& clue : *cluesIt)
                        {
                            if (!clue.is_object())
                            {
                                continue;
                            }
                            Json normalized = normalizeClue(clue);
                            const std::string key = BuffUidKey(normalized.at("uid"));
                            if (key.empty())
                            {
                                continue;
                            }
                            clueMap[key] = std::move(normalized); // addClue updates existing or inserts
                            changedUids.push_back(clueMap.at(key).at("uid"));
                            ++changed;
                        }
                    }
                    ev["kind"] = "clue-add";
                    ev["changedCount"] = changed;
                    ev["clueUids"] = std::move(changedUids);
                    ev["clueCountBefore"] = before;
                    ev["clueCountAfter"] = countClues();
                    emit(ev);
                    continue;
                }
                auto teamIt = work.clueArea.find(teamType);
                if (teamIt == work.clueArea.end())
                {
                    continue;
                }
                auto positionIt = teamIt->second.find(position);
                if (positionIt == teamIt->second.end())
                {
                    continue; // getPositionData(position) returns nil -> removeClues returns
                }
                const std::int64_t before = countClues();
                std::int64_t changed = 0;
                Json changedUids = Json::array();
                if (hasClues)
                {
                    for (const Json& clue : *cluesIt)
                    {
                        if (!clue.is_object())
                        {
                            continue;
                        }
                        Json normalized = normalizeClue(clue);
                        const std::string key = BuffUidKey(normalized.at("uid"));
                        if (key.empty())
                        {
                            continue;
                        }
                        if (positionIt->second.erase(key) > 0)
                        {
                            ++changed;
                            changedUids.push_back(normalized.at("uid"));
                        }
                    }
                }
                ev["kind"] = "clue-remove";
                ev["changedCount"] = changed;
                ev["clueUids"] = std::move(changedUids);
                ev["clueCountBefore"] = before;
                ev["clueCountAfter"] = countClues();
                emit(ev);
                continue;
            }
            if (effectType == 251 || effectType == 256)
            {
                const std::int64_t progressId = GetI(effect, "buffActId");
                if (effectType == 251)
                {
                    const std::int64_t delta = GetI(effect, "effectNum");
                    if (progressId != 0)
                    {
                        auto progressIt = work.progressDict.find(progressId);
                        if (progressIt == work.progressDict.end())
                        {
                            continue; // progressDic[progressId] missing returns
                        }
                        ev["kind"] = "progress-change";
                        ev["mode"] = "entry";
                        ev["progressId"] = progressId;
                        ev["before"] = progressIt->second.value;
                        progressIt->second.value += delta;
                        ev["after"] = progressIt->second.value;
                        emit(ev);
                        continue;
                    }
                    ev["kind"] = "progress-change";
                    ev["mode"] = "total";
                    ev["before"] = work.progress;
                    work.progress += delta;
                    ev["after"] = work.progress;
                    emit(ev);
                    continue;
                }

                const std::int64_t effectNum = GetI(effect, "effectNum");
                const std::int64_t effectNum1 = GetI(effect, "effectNum1");
                std::optional<std::int64_t> skillId;
                if (const std::string reserve = effect.value("reserveStr", std::string());
                    !reserve.empty())
                {
                    std::int64_t parsed = 0;
                    if (ParseInt64Text(reserve, parsed))
                    {
                        skillId = parsed;
                    }
                }
                if (progressId != 0)
                {
                    const ProgressState incoming{progressId, effectNum, 0, effectNum1, skillId};
                    const auto existing = work.progressDict.find(progressId);
                    ev["kind"] = "progress-init";
                    ev["progressId"] = progressId;
                    ev["before"] = existing == work.progressDict.end()
                                       ? Json(nullptr)
                                       : ProgressStateToJson(existing->second);
                    work.progressDict[progressId] = incoming; // coverData full-field replacement
                    ev["after"] = ProgressStateToJson(incoming);
                    emit(ev);
                    continue;
                }
                ev["kind"] = "progress-max-change";
                ev["before"] = work.progressMax;
                work.progressMax += effectNum;
                ev["after"] = work.progressMax;
                ev["progressSkill"] = skillId.has_value() ? Json(*skillId) : Json(nullptr);
                ev["progressId"] = effectNum1;
                if (skillId.has_value())
                {
                    work.fightParams[1] = *skillId; // FightParamData.ParamKey.ProgressSkill
                }
                else
                {
                    work.fightParams.erase(1);
                }
                work.fightParams[2] = effectNum1; // FightParamData.ParamKey.ProgressId
                emit(ev);
                continue;
            }
            if (effectType == 273)
            {
                const Json& list = effect.at("cardInfoList");
                work.act174EnemyCards.clear();
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    Json card = list.at(i); // FightClientPlayCardData card fields + 1-based index
                    card["index"] = static_cast<std::int64_t>(i + 1);
                    work.act174EnemyCards.push_back(std::move(card));
                }
                ev["kind"] = "act174-enemy-cards-set";
                ev["cardCount"] = static_cast<std::int64_t>(work.act174EnemyCards.size());
                emit(ev);
                continue;
            }
            if (effectType == 277)
            {
                const std::int64_t side = GetI(effect, "effectNum");
                if (side != 1 && side != 2)
                {
                    continue;
                }
                std::optional<std::int64_t>* energy =
                    side == 1 ? &work.asfdEmitterMyEnergy : &work.asfdEmitterEnemyEnergy;
                if (!energy->has_value())
                {
                    continue; // no emitter info for this side
                }
                ev["kind"] = "emitter-energy-change";
                ev["side"] = side;
                ev["before"] = **energy;
                *energy = **energy + GetI(effect, "effectNum1");
                ev["after"] = **energy;
                emit(ev);
                continue;
            }
            if (effectType == 361)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                const Json& info = effect.at("rouge2MusicInfo");
                Json type2SkillIdStr = nullptr;
                if (const auto it = info.find("type2SkillIdStr"); it != info.end() && !it->is_null())
                {
                    type2SkillIdStr = *it;
                }
                Json type2SkillId = Json::object();
                if (const auto it = info.find("type2SkillId"); it != info.end() && it->is_object())
                {
                    type2SkillId = *it;
                }
                Json normalized = Json{{"queueMax", GetI(info, "queueMax")},
                                       {"musicNotes", info.at("musicNotes")},
                                       {"type2SkillIdStr", std::move(type2SkillIdStr)},
                                       {"type2SkillId", std::move(type2SkillId)}};
                work.rouge2MusicByTeam[teamType] = normalized; // musicInfo:updateInfo
                work.rouge2QueueMax = GetI(info, "queueMax");
                work.rouge2ServerMusicNotes.clear();
                for (const Json& note : info.at("musicNotes"))
                {
                    work.rouge2ServerMusicNotes.push_back(note);
                }
                ev["kind"] = "rouge2-music-change";
                ev["teamType"] = teamType;
                ev["queueMax"] = work.rouge2QueueMax;
                ev["musicNotesCount"] = static_cast<std::int64_t>(work.rouge2ServerMusicNotes.size());
                ev["info"] = normalized;
                emit(ev);
                continue;
            }
            if (effectType == 376)
            {
                const std::int64_t start = GetI(effect, "effectNum");
                const std::int64_t end = GetI(effect, "effectNum1");
                if (start < 1 || end < 1 || start > static_cast<std::int64_t>(work.hand.size()) ||
                    end > static_cast<std::int64_t>(work.hand.size()))
                {
                    continue; // invalid indexes would error in Lua; fail closed at apply
                }
                if (start < end)
                {
                    std::rotate(work.hand.begin() + static_cast<std::ptrdiff_t>(start - 1),
                                work.hand.begin() + static_cast<std::ptrdiff_t>(start),
                                work.hand.begin() + static_cast<std::ptrdiff_t>(end));
                }
                else if (start > end)
                {
                    std::rotate(work.hand.begin() + static_cast<std::ptrdiff_t>(end - 1),
                                work.hand.begin() + static_cast<std::ptrdiff_t>(start - 1),
                                work.hand.begin() + static_cast<std::ptrdiff_t>(start));
                }
                ev["kind"] = "hand-rotate";
                ev["startIndex"] = start;
                ev["endIndex"] = end;
                ev["rotated"] = start != end;
                ev["handSize"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }
            if (effectType == 206 || effectType == 207 || effectType == 208)
            {
                Json changes = Json::array();
                const auto recordPosition = [&changes](EntityRuntime& entity, std::int64_t position) {
                    changes.push_back({{"entityId", entity.entityId},
                                       {"before", entity.position},
                                       {"after", position}});
                    entity.position = position;
                };
                if (effectType != 206)
                {
                    const std::string targetId = effect.value("targetId", std::string());
                    if (!targetId.empty())
                    {
                        if (EntityRuntime* target = FindEntity(work, targetId))
                        {
                            recordPosition(*target, GetI(effect, "effectNum"));
                        }
                    }
                }
                for (const auto& [entityId, position] :
                     ParseEntityPositions(effect.value("reserveStr", std::string())))
                {
                    if (EntityRuntime* entity = FindEntity(work, entityId))
                    {
                        recordPosition(*entity, position);
                    }
                }
                ev["kind"] = "entity-position-change";
                ev["effectType"] = effectType;
                ev["changes"] = std::move(changes);
                emit(ev);
                continue;
            }
            if (effectType == 252)
            {
                ev["kind"] = "assist-boss-skill-cd";
                ev["before"] = work.paTaCurrCd.has_value() ? Json(*work.paTaCurrCd) : Json(nullptr);
                work.paTaCurrCd = GetI(effect, "effectNum"); // FightPaTaDataMgr:setCurrCD
                if (work.paTaBossInfo.has_value() && work.paTaBossInfo->is_object())
                {
                    (*work.paTaBossInfo)["currCd"] = *work.paTaCurrCd;
                }
                ev["after"] = *work.paTaCurrCd;
                emit(ev);
                continue;
            }
            if (effectType == 265)
            {
                const auto infoIt = effect.find("assistBossInfo");
                if (infoIt == effect.end() || infoIt->is_null())
                {
                    continue; // switchBossSkill: nil assistBossInfo returns
                }
                const Json& info = *infoIt;
                Json skills = Json::array();
                for (const Json& skill : info.at("skills"))
                {
                    Json normalized = Json::object();
                    for (const char* field : {"skillId", "needPower", "powerLow", "powerHigh"})
                    {
                        if (const auto fieldIt = skill.find(field);
                            fieldIt != skill.end() && !fieldIt->is_null())
                        {
                            normalized[field] = *fieldIt;
                        }
                    }
                    skills.push_back(std::move(normalized));
                }
                std::stable_sort(skills.begin(), skills.end(), [](const Json& a, const Json& b) {
                    return GetI(a, "powerLow") < GetI(b, "powerLow");
                });
                const std::int64_t cdCfg = info.contains("cdCfg") && !info.at("cdCfg").is_null()
                                               ? GetI(info, "cdCfg")
                                               : GetI(info, "cfgCd");
                Json bossInfo = work.paTaBossInfo.has_value()
                                    ? *work.paTaBossInfo
                                    : Json{{"roundUseLimit", 0},
                                           {"exceedUseFree", 0},
                                           {"type", 0},
                                           {"params", nullptr}};
                bossInfo["currCd"] = GetI(info, "currCd");
                bossInfo["cdCfg"] = cdCfg;
                bossInfo["cfgCd"] = cdCfg;
                bossInfo["formId"] = GetI(info, "formId");
                bossInfo["skills"] = skills;
                const std::int64_t skillCount = static_cast<std::int64_t>(skills.size());
                work.paTaCurrCd = GetI(info, "currCd");
                work.paTaBossInfo = bossInfo;
                ev["kind"] = "assist-boss-skill-change";
                ev["info"] = std::move(bossInfo);
                ev["skillCount"] = skillCount;
                emit(ev);
                continue;
            }
            if (effectType == 325)
            {
                const std::string targetId = effect.value("targetId", std::string());
                const auto entityIt = std::find_if(work.entities.begin(), work.entities.end(),
                                                   [&targetId](const EntityRuntime& entity) {
                                                       return entity.entityId == targetId;
                                                   });
                ev["kind"] = "entity-remove";
                ev["entityId"] = targetId;
                ev["removed"] = entityIt != work.entities.end();
                ev["entityCountBefore"] = static_cast<std::int64_t>(work.entities.size());
                if (entityIt != work.entities.end())
                {
                    work.entities.erase(entityIt);
                }
                ev["entityCountAfter"] = static_cast<std::int64_t>(work.entities.size());
                emit(ev);
                continue;
            }
            if (effectType == 345)
            {
                const std::int64_t modelId = GetI(effect, "effectNum1");
                auto healthIt = work.survivalHeroHealth.find(modelId);
                if (healthIt == work.survivalHeroHealth.end())
                {
                    continue; // customData/hero2Health/value missing returns
                }
                ev["kind"] = "survival-health-change";
                ev["modelId"] = modelId;
                ev["delta"] = GetI(effect, "effectNum");
                ev["before"] = healthIt->second;
                healthIt->second += GetI(effect, "effectNum");
                ev["after"] = healthIt->second;
                emit(ev);
                continue;
            }
            if (effectType == 372)
            {
                const int teamType = 1; // playEffect372 calls setDeviceArea without side -> MySide
                Json area = effect.at("deviceAreaInfo");
                for (const char* field : {"powers", "clientPowerList", "showPowerList"})
                {
                    if (const auto fieldIt = area.find(field);
                        fieldIt == area.end() || !fieldIt->is_array())
                    {
                        area[field] = Json::array();
                    }
                }
                RecomputeDeviceShowPowers(area);
                const std::int64_t deviceCount =
                    area.contains("devices") && area.at("devices").is_array()
                        ? static_cast<std::int64_t>(area.at("devices").size())
                        : 0;
                work.deviceArea[teamType] = area;
                ev["kind"] = "device-area-set";
                ev["teamType"] = teamType;
                ev["deviceCount"] = deviceCount;
                ev["info"] = area;
                emit(ev);
                continue;
            }
            if (effectType == 374)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType != 1 && teamType != 2)
                {
                    continue;
                }
                auto areaIt = work.deviceArea.find(teamType);
                if (areaIt == work.deviceArea.end())
                {
                    continue;
                }
                std::vector<std::pair<std::int64_t, std::int64_t>> changes;
                (void)ParseInt64PairMap(effect.value("reserveStr", std::string()), changes);
                Json& area = areaIt->second;
                if (!area.contains("powers") || !area.at("powers").is_array())
                {
                    area["powers"] = Json::array();
                }
                if (!area.contains("clientPowerList") || !area.at("clientPowerList").is_array())
                {
                    area["clientPowerList"] = Json::array();
                }
                Json applied = Json::array();
                for (const auto& [powerId, delta] : changes)
                {
                    const std::intptr_t index = FindDevicePowerIndex(area.at("powers"), powerId);
                    if (index >= 0)
                    {
                        Json& power = area["powers"][static_cast<std::size_t>(index)];
                        power["power"] = GetI(power, "power") + delta;
                        applied.push_back(
                            {{"id", powerId}, {"delta", delta}, {"power", GetI(power, "power")}});
                    }
                    else
                    {
                        area["powers"].push_back(
                            {{"id", powerId}, {"power", delta}, {"powerType", 1}});
                        applied.push_back({{"id", powerId}, {"delta", delta}, {"power", delta}});
                    }
                }
                RecomputeDeviceShowPowers(area);
                ev["kind"] = "device-power-change";
                ev["teamType"] = teamType;
                ev["changes"] = std::move(applied);
                emit(ev);
                continue;
            }
            if (effectType == 382)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType != 1 && teamType != 2)
                {
                    continue;
                }
                auto areaIt = work.deviceArea.find(teamType);
                if (areaIt == work.deviceArea.end())
                {
                    continue;
                }
                Json& area = areaIt->second;
                std::int64_t cleared = 0;
                for (const char* listName : {"powers", "clientPowerList"})
                {
                    if (!area.contains(listName) || !area.at(listName).is_array())
                    {
                        continue;
                    }
                    for (Json& power : area[listName])
                    {
                        if (power.is_object())
                        {
                            power["power"] = 0;
                            ++cleared;
                        }
                    }
                }
                RecomputeDeviceShowPowers(area);
                ev["kind"] = "device-power-clear";
                ev["teamType"] = teamType;
                ev["clearedCount"] = cleared;
                emit(ev);
                continue;
            }
            if (effectType == 373)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                auto areaIt = work.deviceArea.find(teamType);
                if (areaIt == work.deviceArea.end())
                {
                    continue;
                }
                const std::string uid = effect.value("targetId", std::string());
                const std::int64_t index = GetI(effect, "effectNum");
                Json& area = areaIt->second;
                bool serverUpdated = false;
                bool clientUpdated = false;
                for (const char* listName : {"devices", "clientDeviceList"})
                {
                    if (!area.contains(listName) || !area.at(listName).is_array())
                    {
                        continue;
                    }
                    const std::intptr_t deviceIndex = FindDeviceIndexByUid(area.at(listName), uid);
                    if (deviceIndex < 0)
                    {
                        continue;
                    }
                    Json& device = area[listName][static_cast<std::size_t>(deviceIndex)];
                    device["index"] = index;       // FightDeviceInfoData:actEffectSetIndex
                    device["clientIndex"] = index;
                    if (std::string(listName) == "devices")
                    {
                        serverUpdated = true;
                    }
                    else
                    {
                        clientUpdated = true;
                    }
                }
                ev["kind"] = "device-skill-index";
                ev["teamType"] = teamType;
                ev["targetId"] = uid;
                ev["effectNum"] = index;
                ev["serverUpdated"] = serverUpdated;
                ev["clientUpdated"] = clientUpdated;
                emit(ev);
                continue;
            }
            if (effectType == 383)
            {
                int teamType = static_cast<int>(GetI(effect, "teamType"));
                if (teamType == 0)
                {
                    teamType = 1;
                }
                auto areaIt = work.deviceArea.find(teamType);
                if (areaIt == work.deviceArea.end())
                {
                    continue;
                }
                const std::string uid = effect.value("targetId", std::string());
                const std::int64_t skillId = GetI(effect, "effectNum");
                Json& area = areaIt->second;
                std::int64_t matchedDevices = 0;
                std::int64_t changedSkills = 0;
                if (area.contains("devices") && area.at("devices").is_array())
                {
                    for (Json& device : area["devices"])
                    {
                        if (!device.is_object() || device.value("uid", std::string()) != uid ||
                            !device.contains("skills") || !device.at("skills").is_array())
                        {
                            continue;
                        }
                        ++matchedDevices;
                        bool stopDone = false;
                        for (Json& group : device["skills"])
                        {
                            if (!group.is_object() || !group.contains("skills") ||
                                !group.at("skills").is_array())
                            {
                                continue;
                            }
                            for (Json& skill : group["skills"])
                            {
                                if (!skill.is_object())
                                {
                                    continue;
                                }
                                if (skillId != 0)
                                {
                                    if (!stopDone && GetI(skill, "skillId") == skillId)
                                    {
                                        skill["isStop"] = true; // FightDeviceInfoData:stopSkill
                                        ++changedSkills;
                                        stopDone = true;
                                    }
                                }
                                else
                                {
                                    skill["isStop"] = false; // resetStopAttr
                                    ++changedSkills;
                                }
                            }
                        }
                    }
                }
                ev["kind"] = "device-stop-change";
                ev["teamType"] = teamType;
                ev["targetId"] = uid;
                ev["effectNum"] = skillId;
                ev["mode"] = skillId == 0 ? "restart" : "stop";
                ev["matchedDevices"] = matchedDevices;
                ev["changedSkills"] = changedSkills;
                emit(ev);
                continue;
            }
            if (effectType == 1002)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                std::int64_t skillId = 0;
                std::int64_t count = 0;
                std::int64_t cd = 0;
                (void)ParseInt64TripleHash(effect.value("reserveStr", std::string()), skillId, count, cd);
                const auto teamIt = work.itemSkillInfos.find(teamType);
                if (teamIt == work.itemSkillInfos.end())
                {
                    continue;
                }
                for (ItemSkillState& item : teamIt->second)
                {
                    if (item.skillId != skillId)
                    {
                        continue;
                    }
                    ev["kind"] = "item-skill-update";
                    ev["teamType"] = teamType;
                    ev["skillId"] = skillId;
                    ev["itemId"] = item.itemId;
                    ev["beforeCd"] = item.cd;
                    ev["beforeCount"] = item.count;
                    item.count = count;
                    item.cd = cd;
                    ev["afterCd"] = item.cd;
                    ev["afterCount"] = item.count;
                    emit(ev);
                    break; // first matching skillId only
                }
                continue;
            }
            if (effectType == 67 || effectType == 86 || effectType == 125 || effectType == 171 ||
                effectType == 238 || effectType == 260 || effectType == 316)
            {
                const auto entityIt = effect.find("entity");
                if (entityIt == effect.end() || entityIt->is_null())
                {
                    continue;
                }
                const std::string targetId = effect.value("targetId", std::string());
                const std::string team =
                    ResolveEntityTeamForEffect(work, *entityIt, version, effectType, targetId);
                EntityRuntime incoming = EntityFromInfoPayload(*entityIt, team);
                const std::string entityId = incoming.entityId;
                const bool replaced = UpsertEntity(work, std::move(incoming));
                ev["kind"] = "entity-upsert";
                ev["effectType"] = effectType;
                ev["entityId"] = entityId;
                ev["team"] = team;
                ev["replaced"] = replaced;
                ev["entityCount"] = static_cast<std::int64_t>(work.entities.size());
                emit(ev);
                continue;
            }
            if (effectType == 107)
            {
                const auto entityIt = effect.find("entity");
                if (entityIt == effect.end() || entityIt->is_null())
                {
                    continue;
                }
                const Json& info = *entityIt;
                const std::string payloadUid = EntityIdFromJson(info.at("uid"));
                const std::string targetId = effect.value("targetId", std::string());
                bool targetMoved = false;
                bool deviceInitialized = false;
                bool replaced = false;
                if (version >= 1)
                {
                    const EntityRuntime* change = FindEntity(work, payloadUid);
                    if (change == nullptr)
                    {
                        continue; // validation requires existing entity.uid
                    }
                    const std::int64_t changePosition = change->position;
                    if (EntityRuntime* exit = FindEntity(work, targetId);
                        exit != nullptr && targetId != "0" && targetId != "-99999")
                    {
                        exit->position = changePosition; // changeEntity.position or -1
                        exit->isSub = true;              // moved to originSubList
                        exit->inList = true;
                        exit->listType = "sub";
                        targetMoved = true;
                    }
                    const std::string team =
                        ResolveEntityTeamForEffect(work, info, version, effectType, targetId);
                    EntityRuntime incoming = EntityFromInfoPayload(info, team);
                    incoming.isSub = false; // inserted into originNormalList(side)
                    incoming.inList = true;
                    incoming.listType = "normal";
                    replaced = UpsertEntity(work, std::move(incoming));
                }
                else
                {
                    const EntityRuntime* existing = FindEntity(work, payloadUid);
                    const bool keepSub = existing != nullptr && existing->isSub;
                    const std::string keepListType = existing != nullptr ? existing->listType : std::string();
                    const std::string team =
                        ResolveEntityTeamForEffect(work, info, version, effectType, targetId);
                    EntityRuntime incoming = EntityFromInfoPayload(info, team);
                    incoming.isSub = keepSub;
                    if (existing != nullptr)
                    {
                        incoming.listType = keepListType;
                    }
                    replaced = UpsertEntity(work, std::move(incoming));
                }
                if (GetI(info, "teamType") == 1)
                {
                    if (const auto areaIt = effect.find("deviceAreaInfo");
                        areaIt != effect.end() && areaIt->is_object())
                    {
                        Json area = *areaIt;
                        for (const char* field : {"powers", "clientPowerList", "showPowerList"})
                        {
                            if (const auto fieldIt = area.find(field);
                                fieldIt == area.end() || !fieldIt->is_array())
                            {
                                area[field] = Json::array();
                            }
                        }
                        RecomputeDeviceShowPowers(area);
                        work.deviceArea[1] = area;
                        deviceInitialized = true;
                    }
                }
                ev["kind"] = "monster-change";
                ev["entityId"] = payloadUid;
                ev["targetId"] = targetId;
                ev["targetMovedToSub"] = targetMoved;
                ev["replaced"] = replaced;
                ev["deviceAreaInitialized"] = deviceInitialized;
                emit(ev);
                continue;
            }
            if (effectType == 280)
            {
                const auto emitterIt = effect.find("emitterInfo");
                const auto entityIt = effect.find("entity");
                if (emitterIt == effect.end() || emitterIt->is_null() || entityIt == effect.end() ||
                    entityIt->is_null())
                {
                    continue;
                }
                const std::string team =
                    ResolveEntityTeamForEffect(work, *entityIt, version, effectType, std::string());
                EntityRuntime incoming = EntityFromInfoPayload(*entityIt, team);
                const std::string entityId = incoming.entityId;
                const bool replaced = UpsertEntity(work, std::move(incoming));
                const int side = team == "ally" ? 1 : 2;
                const std::int64_t energy = GetI(*emitterIt, "energy");
                if (side == 1)
                {
                    work.asfdEmitterMyEnergy = energy;
                }
                else
                {
                    work.asfdEmitterEnemyEnergy = energy;
                }
                work.asfdEmitterEntityId[side] = entityId;
                ev["kind"] = "emitter-entity-set";
                ev["side"] = side;
                ev["entityId"] = entityId;
                ev["energy"] = energy;
                ev["replaced"] = replaced;
                emit(ev);
                continue;
            }
            if (effectType == 287)
            {
                const std::int64_t side = GetI(effect, "effectNum");
                if (side != 1 && side != 2)
                {
                    continue;
                }
                const auto emitterIt = work.asfdEmitterEntityId.find(static_cast<int>(side));
                if (emitterIt == work.asfdEmitterEntityId.end())
                {
                    continue;
                }
                const std::string entityId = emitterIt->second;
                const auto entityIt = std::find_if(work.entities.begin(), work.entities.end(),
                                                   [&entityId](const EntityRuntime& entity) {
                                                       return entity.entityId == entityId;
                                                   });
                const bool removed = entityIt != work.entities.end();
                if (removed)
                {
                    work.entities.erase(entityIt);
                }
                work.asfdEmitterEntityId.erase(emitterIt);
                if (side == 1)
                {
                    work.asfdEmitterMyEnergy.reset();
                }
                else
                {
                    work.asfdEmitterEnemyEnergy.reset();
                }
                ev["kind"] = "emitter-entity-remove";
                ev["side"] = side;
                ev["entityId"] = entityId;
                ev["removed"] = removed;
                ev["entityCount"] = static_cast<std::int64_t>(work.entities.size());
                emit(ev);
                continue;
            }
            if (effectType == 293)
            {
                const std::int64_t teamType = GetI(effect, "teamType");
                if (teamType != 1 && teamType != 2)
                {
                    continue;
                }
                const auto entityIt = effect.find("entity");
                if (entityIt == effect.end() || entityIt->is_null())
                {
                    continue;
                }
                const std::string team = teamType == 1 ? "ally" : "enemy";
                EntityRuntime incoming = EntityFromInfoPayload(*entityIt, team);
                incoming.isSub = true; // getOriginSubList(side).insert(entityMO)
                incoming.inList = true;
                incoming.listType = "sub";
                const std::string entityId = incoming.entityId;
                const bool replaced = UpsertEntity(work, std::move(incoming));
                ev["kind"] = "entity-summon-sub";
                ev["teamType"] = teamType;
                ev["entityId"] = entityId;
                ev["replaced"] = replaced;
                ev["entityCount"] = static_cast<std::int64_t>(work.entities.size());
                emit(ev);
                continue;
            }
            if (effectType == 322)
            {
                const std::int64_t teamType = GetI(effect, "teamType");
                if (teamType != 1 && teamType != 2)
                {
                    continue;
                }
                const std::string team = teamType == 1 ? "ally" : "enemy";
                const std::string list = effect.value("reserveStr", std::string());
                Json removedUids = Json::array();
                std::size_t start = 0;
                for (;;)
                {
                    const std::size_t separator = list.find('#', start);
                    const std::string uid =
                        separator == std::string::npos ? list.substr(start) : list.substr(start, separator - start);
                    if (!uid.empty())
                    {
                        const auto entityIt = std::find_if(work.entities.begin(), work.entities.end(),
                                                           [&uid, &team](const EntityRuntime& entity) {
                                                               return entity.entityId == uid && entity.isSub &&
                                                                      entity.team == team;
                                                           });
                        if (entityIt != work.entities.end())
                        {
                            work.entities.erase(entityIt);
                            removedUids.push_back(uid);
                        }
                    }
                    if (separator == std::string::npos)
                    {
                        break;
                    }
                    start = separator + 1;
                }
                const std::int64_t removedCount = static_cast<std::int64_t>(removedUids.size());
                ev["kind"] = "sub-entity-remove";
                ev["teamType"] = teamType;
                ev["removedUids"] = std::move(removedUids);
                ev["removedCount"] = removedCount;
                ev["entityCount"] = static_cast<std::int64_t>(work.entities.size());
                emit(ev);
                continue;
            }
            if (effectType == 54)
            {
                const std::int64_t handSizeBefore = static_cast<std::int64_t>(work.hand.size());
                const std::int64_t queueBefore = static_cast<std::int64_t>(work.redealCardQueue.size());
                std::int64_t redealCount = 0;
                ev["kind"] = "hand-redeal";
                if (!work.redealCardQueue.empty())
                {
                    std::vector<CardState> cards = std::move(work.redealCardQueue.front());
                    work.redealCardQueue.erase(work.redealCardQueue.begin());
                    redealCount = static_cast<std::int64_t>(cards.size());
                    work.hand = std::move(cards); // FightDataUtil.coverData(dealCard, handCard)
                    ev["mode"] = "redeal";
                }
                else
                {
                    ev["mode"] = "combine-only";
                }
                ev["redealCount"] = redealCount;
                ev["handSizeBefore"] = handSizeBefore;
                ev["queueBefore"] = queueBefore;
                CombineAdjacentCards(work.hand, rules);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                ev["queueAfter"] = static_cast<std::int64_t>(work.redealCardQueue.size());
                emit(ev);
                continue;
            }
            if (effectType == 212)
            {
                ev["kind"] = "field-round-advance";
                ev["before"] = work.fieldCurRound;
                work.fieldCurRound += 1; // FightFieldDataMgr.curRound
                std::int64_t resetCount = 0;
                for (EntityRuntime& entity : work.entities)
                {
                    entity.subCd = 0;
                    ++resetCount;
                }
                ev["after"] = work.fieldCurRound;
                ev["entitiesReset"] = resetCount;
                emit(ev);
                continue;
            }
            if (effectType == 162)
            {
                const auto stepIt = effect.find("fightStep");
                if (stepIt == effect.end() || stepIt->is_null())
                {
                    continue;
                }
                const std::int64_t nestedActType = GetI(*stepIt, "actType");
                if (nestedActType == 2)
                {
                    ev["kind"] = "nested-step";
                    ev["actType"] = nestedActType;
                    ev["effectCount"] = 0;
                    emit(ev);
                    continue;
                }
                if (nestedActType != 1 && nestedActType != 3 && nestedActType != 4 && nestedActType != 5 &&
                    nestedActType != 6)
                {
                    continue; // validation rejects unknown and non-integer actType
                }
                const Json nestedSteps = Json::array({*stepIt});
                ApplyStepArray(work, rules, version, packet, nestedSteps, "nestedFightStep", result, seq);
                if (!result.errors.empty())
                {
                    return;
                }
                ev["kind"] = "nested-step";
                ev["actType"] = nestedActType;
                ev["effectCount"] = (stepIt->contains("actEffect") && stepIt->at("actEffect").is_array())
                                        ? static_cast<std::int64_t>(stepIt->at("actEffect").size())
                                        : 0;
                emit(ev);
                continue;
            }
            if (effectType == 244)
            {
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr || !EntityHasBuffFeature(*target, "SpExPointMaxAdd") ||
                    target->exPointType != 0)
                {
                    continue;
                }
                std::int64_t maxAdd = 0;
                std::int64_t uniqueCost = 0;
                (void)ParseInt64HashPair(effect.value("reserveStr", std::string()), maxAdd, uniqueCost);
                ev["kind"] = "ex-point-max-set";
                ev["targetId"] = targetId;
                ev["beforeMaxAdd"] = target->expointMaxAdd;
                ev["beforeUniqueCostChange"] = target->exSkillPointChange;
                target->expointMaxAdd = maxAdd;
                target->exSkillPointChange = uniqueCost;
                ev["afterMaxAdd"] = target->expointMaxAdd;
                ev["afterUniqueCostChange"] = target->exSkillPointChange;
                emit(ev);
                continue;
            }
            if (effectType == 333 || effectType == 334 || effectType == 335)
            {
                const std::int64_t configEffect = GetI(effect, "configEffect");
                const std::int64_t teamType = GetI(effect, "effectNum");
                const std::int64_t delta = GetI(effect, "effectNum1");
                ev["teamType"] = teamType;
                ev["configEffect"] = configEffect;
                ev["delta"] = delta;
                if (configEffect == 0)
                {
                    auto& pool = work.bloodPoolByTeam[static_cast<int>(teamType)];
                    if (effectType == 335)
                    {
                        ev["valueBefore"] = pool.value;
                        pool.value += delta;
                        ev["valueAfter"] = pool.value;
                        ev["kind"] = "blood-pool-value-change";
                    }
                    else
                    {
                        ev["maxBefore"] = pool.max;
                        pool.max += delta;
                        ev["maxAfter"] = pool.max;
                        ev["kind"] = effectType == 333 ? "blood-pool-max-create" : "blood-pool-max-change";
                    }
                }
                else if (configEffect == 1)
                {
                    auto& scale = work.heatScaleByTeam[static_cast<int>(teamType)];
                    if (effectType == 335)
                    {
                        ev["valueBefore"] = scale.value;
                        scale.value += delta;
                        ev["valueAfter"] = scale.value;
                        ev["kind"] = "heat-scale-value-change";
                    }
                    else
                    {
                        ev["maxBefore"] = scale.max;
                        scale.max += delta;
                        ev["maxAfter"] = scale.max;
                        ev["kind"] = effectType == 333 ? "heat-scale-max-create" : "heat-scale-max-change";
                    }
                }
                else
                {
                    ev["kind"] = "blood-pool-config-noop";
                }
                emit(ev);
                continue;
            }
            if (effectType == 337)
            {
                const auto fightIt = effect.find("fight");
                if (fightIt == effect.end() || fightIt->is_null())
                {
                    continue;
                }
                ApplyFightSnapshot(work, *fightIt, true);
                ev["kind"] = "fight-snapshot-update";
                ev["entityCount"] = static_cast<std::int64_t>(work.entities.size());
                ev["isFinish"] = work.isFinish;
                ev["fieldCurRound"] = work.fieldCurRound;
                ev["progress"] = work.progress;
                ev["progressMax"] = work.progressMax;
                emit(ev);
                continue;
            }
            if (effectType == 308)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                const Json& heat = effect.at("cardHeatValue");
                const std::int64_t cardHeatId = GetI(heat, "id");
                CardHeatValueState next{cardHeatId, GetI(heat, "upperLimit"), GetI(heat, "lowerLimit"),
                                        GetI(heat, "value"), GetI(heat, "changeValue")};
                auto& values = work.cardHeat[teamType];
                const auto existing = values.find(cardHeatId);
                ev["kind"] = "card-heat-init";
                ev["teamType"] = teamType;
                ev["cardHeatId"] = cardHeatId;
                ev["before"] = existing == values.end() ? Json(nullptr) : CardHeatValueToJson(existing->second);
                values[cardHeatId] = next; // FightDataCardHeatValue + coverData full-field replacement
                ev["after"] = CardHeatValueToJson(next);
                emit(ev);
                continue;
            }
            if (effectType == 309)
            {
                const int teamType = static_cast<int>(GetI(effect, "teamType"));
                const std::int64_t cardHeatId = GetI(effect, "effectNum");
                auto teamIt = work.cardHeat.find(teamType);
                if (teamIt == work.cardHeat.end())
                {
                    continue;
                }
                auto valueIt = teamIt->second.find(cardHeatId);
                if (valueIt == teamIt->second.end())
                {
                    continue; // playEffect309: missing sideData.cardHeat.values[id] returns
                }
                ev["kind"] = "card-heat-change";
                ev["teamType"] = teamType;
                ev["cardHeatId"] = cardHeatId;
                ev["delta"] = GetI(effect, "effectNum1");
                ev["before"] = CardHeatValueToJson(valueIt->second);
                valueIt->second.value += GetI(effect, "effectNum1");
                ev["after"] = CardHeatValueToJson(valueIt->second);
                emit(ev);
                continue;
            }
            if (effectType == 247 || effectType == 248)
            {
                const auto listIt = effect.find("cardInfoList");
                const std::int64_t length =
                    listIt != effect.end() && listIt->is_array()
                        ? static_cast<std::int64_t>(listIt->size())
                        : 0;
                const std::int64_t delta = effectType == 247 ? length : -length;
                ev["kind"] = "deck-num-change";
                ev["delta"] = delta;
                ev["before"] = work.deckNum;
                work.deckNum += delta; // changeDeckNum(±#cardInfoList)
                ev["after"] = work.deckNum;
                emit(ev);
                continue;
            }
            if (effectType == 310)
            {
                ev["kind"] = "deck-num-set";
                ev["before"] = work.deckNum;
                work.deckNum = GetI(effect, "effectNum"); // dirSetDeckNum
                ev["after"] = work.deckNum;
                emit(ev);
                continue;
            }
            if (effectType == 330)
            {
                std::vector<std::pair<std::int64_t, std::int64_t>> changes;
                (void)ParseInt64PairMap(effect.value("reserveStr", std::string()), changes);
                Json applied = Json::array();
                for (const auto& [id, delta] : changes)
                {
                    work.fightParams[id] += delta;
                    applied.push_back({{"id", id}, {"delta", delta}, {"value", work.fightParams[id]}});
                }
                ev["kind"] = "fight-param-change";
                ev["changes"] = std::move(applied);
                emit(ev);
                continue;
            }
            if (effectType == 354)
            {
                ev["kind"] = "indicator-change";
                ev["indicatorId"] = 166;
                ev["before"] = work.indicatorDict[166];
                work.indicatorDict[166] += GetI(effect, "effectNum"); // playEffect354 TowerDeep
                ev["after"] = work.indicatorDict[166];
                emit(ev);
                continue;
            }
            if (effectType == 363)
            {
                std::int64_t indicatorId = 0;
                (void)ParseInt64Text(effect.value("targetId", std::string()), indicatorId);
                ev["kind"] = "indicator-change";
                ev["indicatorId"] = indicatorId;
                ev["before"] = work.indicatorDict[indicatorId];
                work.indicatorDict[indicatorId] += GetI(effect, "effectNum"); // playEffect363
                ev["after"] = work.indicatorDict[indicatorId];
                emit(ev);
                continue;
            }
            if (effectType == 117)
            {
                std::int64_t indicatorId = 0;
                (void)ParseInt64Text(effect.value("targetId", std::string()), indicatorId);
                const std::int64_t configEffect = GetI(effect, "configEffect");
                if (configEffect == 60016)
                {
                    ev["kind"] = "indicator-change";
                    ev["indicatorId"] = indicatorId;
                    ev["mode"] = "add";
                    ev["before"] = work.indicatorDict[indicatorId];
                    if (indicatorId == 4 || indicatorId == 6 || indicatorId == 168)
                    {
                        work.indicatorDict[indicatorId] += GetI(effect, "effectNum");
                    }
                    else
                    {
                        work.indicatorDict[indicatorId] = GetI(effect, "effectNum");
                    }
                    ev["after"] = work.indicatorDict[indicatorId];
                    emit(ev);
                    continue;
                }
                if (configEffect == 60017)
                {
                    ev["kind"] = "indicator-change";
                    ev["indicatorId"] = indicatorId;
                    ev["mode"] = "clear";
                    ev["before"] = work.indicatorDict[indicatorId];
                    work.indicatorDict.erase(indicatorId);
                    ev["after"] = 0;
                    emit(ev);
                    continue;
                }
                continue; // ConfigEffect outside Add/Clear -> no-op
            }
            if (effectType == 381)
            {
                const std::int64_t counterId = GetI(effect, "effectNum");
                ev["kind"] = "counter-change";
                ev["counterId"] = counterId;
                const auto before = work.counterDict.find(counterId);
                ev["before"] = before == work.counterDict.end() ? Json(nullptr) : Json(before->second);
                const std::string value = effect.value("reserveStr", std::string());
                work.counterDict[counterId] = value;
                ev["after"] = value;
                emit(ev);
                continue;
            }
            if (effectType == 350)
            {
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr)
                {
                    continue; // validation rejected unknown targets
                }
                const Json& reserveId = effect.at("reserveId");
                const std::string key = BuffUidKey(reserveId);
                const auto buffIt = key.empty() ? target->buffs.end() : target->buffs.find(key);
                if (buffIt == target->buffs.end())
                {
                    continue; // local buffDic lacks reserveId
                }
                auto actListIt = buffIt->second.find("actInfo");
                if (actListIt == buffIt->second.end() || !actListIt->is_array())
                {
                    continue;
                }
                const Json& incoming = effect.at("buffActInfo");
                const std::int64_t actId = GetI(incoming, "actId");
                const auto firstSegment = [](const Json& actInfo) -> std::string {
                    const auto strIt = actInfo.find("strParam");
                    if (strIt == actInfo.end() || !strIt->is_string())
                    {
                        return {};
                    }
                    const std::string text = strIt->get<std::string>();
                    const std::size_t hash = text.find('#');
                    return hash == std::string::npos ? text : text.substr(0, hash);
                };
                std::int64_t match = -1;
                for (std::size_t i = 0; i < actListIt->size(); ++i)
                {
                    const Json& item = (*actListIt)[i];
                    if (!item.is_object() || GetI(item, "actId") != actId)
                    {
                        continue;
                    }
                    if (actId == 1131 && firstSegment(item) != firstSegment(incoming))
                    {
                        continue;
                    }
                    match = static_cast<std::int64_t>(i);
                    break;
                }
                ev["kind"] = "buff-actinfo-update";
                ev["targetId"] = targetId;
                ev["buffUid"] = reserveId;
                ev["actId"] = actId;
                ev["updated"] = match >= 0;
                ev["appended"] = match < 0;
                if (match >= 0)
                {
                    (*actListIt)[static_cast<std::size_t>(match)] = incoming;
                }
                else
                {
                    actListIt->push_back(incoming);
                }
                ev["actInfoCount"] = static_cast<std::int64_t>(actListIt->size());
                const auto ownerIt = work.buffOwners.find(key);
                if (ownerIt != work.buffOwners.end() && ownerIt->second == targetId)
                {
                    work.buffDict[key] = buffIt->second;
                }
                emit(ev);
                continue;
            }

            if (IsBuffEffect(effectType))
            {
                const std::string targetId = effect.value("targetId", std::string());
                EntityRuntime* target = FindEntity(work, targetId);
                if (target == nullptr)
                {
                    continue; // validation rejected unknown targets
                }
                const Json& buff = effect.at("buff");
                const std::string key = BuffUidKey(buff.at("uid"));
                if (key.empty())
                {
                    continue; // validation rejected invalid buff.uid
                }
                ev["targetId"] = targetId;
                ev["buffUid"] = buff.at("uid");
                if (buff.contains("buffId"))
                {
                    ev["buffId"] = buff.at("buffId");
                }
                ev["buffCountBefore"] = static_cast<std::int64_t>(target->buffs.size());
                if (effectType == 5)
                {
                    ev["kind"] = "buff-add";
                    const bool added = target->buffs.find(key) == target->buffs.end();
                    if (added)
                    {
                        target->buffs[key] = buff;
                    }
                    // playEffect5 L173-175: addBuff then buffDict[uid] = target's entry.
                    work.buffOwners[key] = targetId;
                    work.buffDict[key] = target->buffs[key];
                    ev["added"] = added;
                }
                else if (effectType == 6 || effectType == 56)
                {
                    ev["kind"] = "buff-del";
                    ev["removed"] = target->buffs.erase(key) > 0;
                    if (effectType == 6)
                    {
                        work.buffOwners.erase(key); // playEffect6 L192 only
                        work.buffDict.erase(key);
                    }
                }
                else
                {
                    ev["kind"] = "buff-update";
                    const auto found = target->buffs.find(key);
                    const bool updated = found != target->buffs.end();
                    if (updated)
                    {
                        // FightEntityMO:updateBuff -> FightDataUtil.coverData(buff, existing):
                        // raw model replaces the dictionary entry with the incoming buff.
                        found->second = buff;
                        const auto ownerIt = work.buffOwners.find(key);
                        if (ownerIt != work.buffOwners.end() && ownerIt->second == targetId)
                        {
                            work.buffDict[key] = found->second;
                        }
                    }
                    ev["updated"] = updated;
                }
                ev["buffCountAfter"] = static_cast<std::int64_t>(target->buffs.size());
                emit(ev);
                continue;
            }

            if (effectType == 58)
            {
                // playEffect58: proto.uid="0", skillId=effectNum; all other
                // fields use FightCardInfoData defaults; append without combine.
                CardState card;
                card.uid = enum_value::kMySideId;
                card.skillId = static_cast<int>(GetI(effect, "effectNum"));
                ev["kind"] = "hand-add-universal";
                ev["cardUid"] = card.uid;
                ev["skillId"] = card.skillId;
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                work.hand.push_back(card);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 78 || effectType == 191)
            {
                // playEffect78/191: identical default CardInfo construction and
                // table.insert(handCard, cardData); no automatic combine.
                CardState card;
                card.uid = enum_value::kMySideId;
                card.skillId = static_cast<int>(GetI(effect, "effectNum"));
                ev["kind"] = "hand-add-default-card";
                ev["cardUid"] = card.uid;
                ev["skillId"] = card.skillId;
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                work.hand.push_back(card);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 96)
            {
                // playEffect96: remove all UniversalCard entries, then combine
                // only for fightVersion < 4.
                ev["kind"] = "hand-clear-universal";
                const std::size_t before = work.hand.size();
                std::int64_t removed = 0;
                for (std::size_t i = before; i > 0; --i)
                {
                    if (IsUniversalCard(work.hand[i - 1].skillId))
                    {
                        work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(i - 1));
                        ++removed;
                    }
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["removed"] = removed;
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                if (version < 4)
                {
                    CombineAdjacentCards(work.hand, rules);
                    ev["handSizeAfterCombine"] = static_cast<std::int64_t>(work.hand.size());
                }
                emit(ev);
                continue;
            }

            if (effectType == 59 || effectType == 60 || effectType == 233)
            {
                const bool first = effectType != 60;
                const HandDistributionInput input =
                    ReadHandDistribution(packet, first ? "beforeCards1" : "beforeCards2",
                                         first ? "teamACards1" : "teamACards2", rules, entityIndex);
                const HandDistributionSizes sizes = DistributeHand(work, input, rules);
                ev["kind"] = "hand-distribute";
                ev["group"] = first ? 1 : 2;
                ev["automatic"] = false;
                ev["handSizeBefore"] = static_cast<std::int64_t>(sizes.before);
                ev["handSizeAfterMerge"] = static_cast<std::int64_t>(sizes.afterMerge);
                ev["handSizeAfter"] = static_cast<std::int64_t>(sizes.after);
                emit(ev);
                continue;
            }

            if (effectType == 75)
            {
                const std::string ownerId = effect.at("entity").value("id", std::string());
                const std::string targetText = effect.value("targetId", std::string());
                std::size_t index = 0;
                if (!ParseCardIndex(targetText, index) || index > work.hand.size())
                {
                    skip("SKIPPED_HAND_INDEX_MISSING", "hand card index missing/not numeric; effect 75 returns");
                    continue;
                }
                const std::int64_t newSkill = GetI(effect, "effectNum");
                CardState& card = work.hand[index - 1];
                ev["kind"] = "hand-level-change";
                ev["targetId"] = ownerId;
                ev["handIndex"] = static_cast<std::int64_t>(index);
                ev["skillIdBefore"] = card.skillId;
                ev["uidBefore"] = card.uid;
                card.uid = ownerId;
                card.skillId = static_cast<int>(newSkill);
                ev["skillIdAfter"] = card.skillId;
                ev["uidAfter"] = card.uid;
                if (version < 4)
                {
                    const std::size_t before = work.hand.size();
                    CombineAdjacentCards(work.hand, rules);
                    ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                    ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                }
                emit(ev);
                continue;
            }

            if (effectType == 149 || effectType == 197 || effectType == 320 || effectType == 359 || effectType == 371)
            {
                CardState card;
                if (!ParseCardInfo(effect.at("cardInfo"), path + ".cardInfo", rules, entityIndex, card, nullptr))
                {
                    continue;
                }
                ev["kind"] = "hand-add";
                ev["cardUid"] = card.uid;
                ev["skillId"] = card.skillId;
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                work.hand.push_back(card);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                if (version < 4 && effectType != 320)
                {
                    CombineAdjacentCards(work.hand, rules);
                    ev["handSizeAfterCombine"] = static_cast<std::int64_t>(work.hand.size());
                }
                emit(ev);
                continue;
            }

            if (effectType == 85)
            {
                std::vector<std::size_t> indices;
                (void)ParseHashIndices(effect.value("reserveStr", std::string()), indices);
                const Json& list = effect.at("cardInfoList");
                ev["kind"] = "hand-replace-many";
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                std::int64_t replaced = 0;
                for (std::size_t i = 0; i < indices.size(); ++i)
                {
                    const std::size_t index = indices[i];
                    if (index == 0 || index > work.hand.size() || i >= list.size())
                    {
                        continue;
                    }
                    CardState card;
                    if (!ParseCardInfo(list.at(i), path + ".cardInfoList", rules, entityIndex, card, nullptr))
                    {
                        continue;
                    }
                    work.hand[index - 1] = std::move(card);
                    ++replaced;
                }
                ev["replaced"] = replaced;
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 154 || effectType == 274 || effectType == 276 || effectType == 360)
            {
                const Json& list = effect.at("cardInfoList");
                ev["kind"] = "hand-replace-all";
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                std::vector<CardState> replacement;
                replacement.reserve(list.size());
                for (std::size_t i = 0; i < list.size(); ++i)
                {
                    CardState card;
                    if (!ParseCardInfo(list.at(i), path + ".cardInfoList", rules, entityIndex, card, nullptr))
                    {
                        continue;
                    }
                    replacement.push_back(std::move(card));
                }
                work.hand = std::move(replacement);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 133 || effectType == 155 || effectType == 196)
            {
                std::vector<std::size_t> indices;
                (void)ParseHashIndices(effect.value("reserveStr", std::string()), indices);
                ev["kind"] = "hand-remove";
                const std::size_t before = work.hand.size();
                if (!indices.empty())
                {
                    std::vector<bool> remove(before, false);
                    for (const std::size_t oneBased : indices)
                    {
                        if (oneBased >= 1 && oneBased <= before)
                        {
                            remove[oneBased - 1] = true;
                        }
                    }
                    for (std::size_t i = before; i > 0; --i)
                    {
                        if (remove[i - 1])
                        {
                            work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(i - 1));
                        }
                    }
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                if ((effectType == 133 || effectType == 196) && !indices.empty() && version < 4)
                {
                    CombineAdjacentCards(work.hand, rules);
                    ev["handSizeAfterCombine"] = static_cast<std::int64_t>(work.hand.size());
                }
                emit(ev);
                continue;
            }

            if (effectType == 152)
            {
                const std::string ownerId = effect.value("targetId", std::string());
                ev["kind"] = "hand-remove-owner";
                ev["targetId"] = ownerId;
                const std::size_t before = work.hand.size();
                for (std::size_t i = before; i > 0; --i)
                {
                    if (work.hand[i - 1].uid == ownerId)
                    {
                        work.hand.erase(work.hand.begin() + static_cast<std::ptrdiff_t>(i - 1));
                    }
                }
                ev["handSizeBefore"] = static_cast<std::int64_t>(before);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                if (version < 4)
                {
                    CombineAdjacentCards(work.hand, rules);
                    ev["handSizeAfterCombine"] = static_cast<std::int64_t>(work.hand.size());
                }
                emit(ev);
                continue;
            }

            if (effectType == 153)
            {
                ev["kind"] = "hand-compose";
                ev["handSizeBefore"] = static_cast<std::int64_t>(work.hand.size());
                CombineAdjacentCards(work.hand, rules);
                ev["handSizeAfter"] = static_cast<std::int64_t>(work.hand.size());
                emit(ev);
                continue;
            }

            if (effectType == 156 || effectType == 170)
            {
                const std::int64_t indexI = GetI(effect, "effectNum");
                const std::size_t index = indexI > 0 ? static_cast<std::size_t>(indexI) : 0;
                if (index == 0 || index > work.hand.size())
                {
                    skip("SKIPPED_HAND_INDEX_MISSING", "effect 156/170 hand card index missing; client skips");
                    continue;
                }
                CardState card;
                if (!ParseCardInfo(effect.at("cardInfo"), path + ".cardInfo", rules, entityIndex, card, nullptr))
                {
                    continue;
                }
                CardState& slotCard = work.hand[index - 1];
                ev["kind"] = "hand-replace";
                ev["handIndex"] = indexI;
                ev["skillIdBefore"] = slotCard.skillId;
                ev["uidBefore"] = slotCard.uid;
                slotCard = card;
                ev["skillIdAfter"] = card.skillId;
                ev["uidAfter"] = card.uid;
                emit(ev);
                continue;
            }

            if (effectType == 377)
            {
                const std::int64_t indexI = GetI(effect, "effectNum");
                const std::size_t index = indexI > 0 ? static_cast<std::size_t>(indexI) : 0;
                if (index == 0 || index > work.hand.size())
                {
                    AddError(result, "HAND_INDEX_OUT_OF_RANGE", path + ".effectNum",
                             "effect 377 hand index " + std::to_string(indexI) + " is outside 1..hand.size()");
                    return;
                }
                CardState card;
                if (!ParseCardInfo(effect.at("cardInfo"), path + ".cardInfo", rules, entityIndex, card, nullptr))
                {
                    continue;
                }
                CardState& slotCard = work.hand[index - 1];
                ev["kind"] = "hand-replace";
                ev["handIndex"] = indexI;
                ev["skillIdBefore"] = slotCard.skillId;
                ev["uidBefore"] = slotCard.uid;
                slotCard = card;
                ev["skillIdAfter"] = card.skillId;
                ev["uidAfter"] = card.uid;
                emit(ev);
                continue;
            }
            // unknown effect types were rejected in validation.
        }
    }
}

void ApplyValidatedRound(BattleRuntime& work, const Json& packet, const CardRuleTable& rules,
                         const std::optional<int>& endFightResult, ReplayResult& result)
{
    const int curRound = static_cast<int>(GetI(packet, "curRound", work.round));
    work.fieldCurRound = curRound; // FightFieldDataMgr.curRound loaded at round start
    if (const auto it = packet.find("fightVersion"); it != packet.end() && IsInt(*it))
    {
        work.fightVersion = static_cast<int>(GetI(packet, "fightVersion"));
    }
    const int version = work.fightVersion;
    std::int64_t seq = 0;

    // extraMoveAct is normalized from cardInfoPush.extraMoveAct and defaults to 0
    // each round; effect 77 may override it again below.
    work.extraMoveAct = packet.contains("extraMoveAct") ? GetI(packet, "extraMoveAct") : 0;

    // aiUseCards is a per-round snapshot (proto list defaults to empty): always
    // reset, then fill from this packet for display only.
    work.aiUseCards.clear();
    if (const auto it = packet.find("aiUseCards"); it != packet.end() && it->is_array())
    {
        const auto entityIndex = BuildEntityIndex(work);
        for (const Json& cardJson : *it)
        {
            CardState card;
            if (ParseCardInfo(cardJson, "$.aiUseCards", rules, entityIndex, card, nullptr))
            {
                work.aiUseCards.push_back(CardStateToJson(card));
            }
        }
    }
    if (const auto it = packet.find("redealCards"); it != packet.end() && it->is_array())
    {
        const auto entityIndex = BuildEntityIndex(work);
        for (const Json& list : *it)
        {
            if (!list.is_array())
            {
                continue;
            }
            std::vector<CardState> cards;
            cards.reserve(list.size());
            for (const Json& cardJson : list)
            {
                CardState card;
                if (ParseCardInfo(cardJson, "$.redealCards", rules, entityIndex, card, nullptr))
                {
                    cards.push_back(std::move(card));
                }
            }
            work.redealCardQueue.push_back(std::move(cards));
        }
    }
    if (const auto it = packet.find("waveFights"); it != packet.end() && it->is_array())
    {
        for (const Json& fight : *it)
        {
            work.waveFightQueue.push_back(fight);
        }
    }

    if (const auto it = packet.find("heroSpAttributes"); it != packet.end() && it->is_array())
    {
        for (std::size_t i = 0; i < it->size(); ++i)
        {
            const Json& entry = (*it)[i];
            if (!entry.is_object())
            {
                continue;
            }
            const std::string uid = EntityIdFromJson(entry.at("uid"));
            if (uid.empty() || !entry.contains("attribute") || !entry.at("attribute").is_object())
            {
                continue;
            }
            const Json& attr = entry.at("attribute");
            // HeroSpAttributeMO:init copies exactly the 24 fields below; the
            // remaining FightHeroSpAttributeData constructor fields are not
            // persisted by the model object.
            Json normalized = Json::object();
            for (const char* field : kHeroSpAttributeMoFields)
            {
                if (const auto fieldIt = attr.find(field);
                    fieldIt != attr.end() && !fieldIt->is_null())
                {
                    normalized[field] = *fieldIt;
                }
            }
            work.heroSpAttributes[uid] = normalized;
            result.events.push_back(
                Json{{"seq", ++seq},
                     {"phase", "heroSpAttributes"},
                     {"index", static_cast<std::int64_t>(i)},
                     {"kind", "hero-sp-attribute-update"},
                     {"uid", uid},
                     {"attribute", normalized}});
        }
    }

    if (const auto it = packet.find("skillInfos");
        it != packet.end() && it->is_array() && !it->empty())
    {
        std::vector<Json> normalizedSkills;
        normalizedSkills.reserve(it->size());
        for (std::size_t i = 0; i < it->size(); ++i)
        {
            const Json& entry = (*it)[i];
            if (!entry.is_object() || !entry.contains("skillId"))
            {
                continue;
            }
            Json normalized = Json::object();
            for (const char* field : {"skillId", "cd", "needPower", "type"})
            {
                if (const auto fieldIt = entry.find(field);
                    fieldIt != entry.end() && !fieldIt->is_null())
                {
                    normalized[field] = *fieldIt;
                }
            }
            normalizedSkills.push_back(std::move(normalized));
        }
        work.clothSkillInfos = std::move(normalizedSkills);
        result.events.push_back(
            Json{{"seq", ++seq},
                 {"phase", "skillInfos"},
                 {"kind", "cloth-skill-info-update"},
                     {"count", static_cast<std::int64_t>(work.clothSkillInfos.size())}});
    }

    if (const auto it = packet.find("power"); it != packet.end() && !it->is_null())
    {
        const std::int64_t before = work.power;
        work.power = GetI(packet, "power"); // FightModel:updateFightRound L574
        result.events.push_back(Json{{"seq", ++seq},
                                     {"phase", "power"},
                                     {"kind", "power-set"},
                                     {"before", before},
                                     {"after", work.power}});
    }

    if (const auto it = packet.find("fightStep"); it != packet.end() && it->is_array())
    {
        ApplyStepArray(work, rules, version, packet, *it, "fightStep", result, seq);
        if (!result.errors.empty())
        {
            return;
        }
    }
    if (const auto it = packet.find("nextRoundBeginStep"); it != packet.end() && it->is_array())
    {
        ApplyStepArray(work, rules, version, packet, *it, "nextRoundBeginStep", result, seq);
        if (!result.errors.empty())
        {
            return;
        }
    }
    // dealExPointInfo: absolute HP snapshot (setHp clamps to [0, maxHp]).
    if (const auto it = packet.find("exPointInfo"); it != packet.end() && it->is_array())
    {
        for (std::size_t i = 0; i < it->size(); ++i)
        {
            const Json& entry = (*it)[i];
            const std::string uid = entry.value("uid", std::string());
            EntityRuntime* entity = FindEntity(work, uid);
            if (entity == nullptr)
            {
                continue; // validation rejected unknown uid
            }
            const std::int64_t snapshot = GetI(entry, "currentHp");
            std::int64_t exPointSnapshot = 0;
            const bool hasExPoint = entry.contains("exPoint") && TryInt64(entry.at("exPoint"), exPointSnapshot);
            Json ev{{"seq", ++seq},
                    {"phase", "exPointInfo"},
                    {"index", static_cast<std::int64_t>(i)},
                    {"kind", "hp-snapshot"},
                    {"targetId", uid},
                    {"hpBefore", entity->currentHp},
                    {"snapshotCurrentHp", snapshot},
                    {"exPointBefore", entity->exPoint}};
            SetHpClamped(*entity, snapshot);
            if (hasExPoint)
            {
                entity->exPoint = exPointSnapshot; // dealExPointInfo setExPoint(v.exPoint)
                ev["exPointSnapshot"] = exPointSnapshot;
            }
            ev["hpAfter"] = entity->currentHp;
            ev["exPointAfter"] = entity->exPoint;
            result.events.push_back(std::move(ev));
        }
    }

    // FightWorkPlayShow L35-40: only version < 4 automatically distributes the
    // first cached hand group after the fight steps. Versions >= 4 use the
    // explicit DEALCARD1/2 effects (59/60) in step order.
    if (version < 4 && !packet.value("isFinish", false))
    {
        const auto entityIndex = BuildEntityIndex(work);
        const HandDistributionInput input =
            ReadHandDistribution(packet, "beforeCards1", "teamACards1", rules, entityIndex);
        if (input.supplied)
        {
            const HandDistributionSizes sizes = DistributeHand(work, input, rules);
            result.events.push_back(Json{{"seq", ++seq},
                                         {"phase", "handDistribute"},
                                         {"kind", "hand-distribute"},
                                         {"group", 1},
                                         {"automatic", true},
                                         {"handSizeBefore", static_cast<std::int64_t>(sizes.before)},
                                         {"handSizeAfterMerge", static_cast<std::int64_t>(sizes.afterMerge)},
                                         {"handSizeAfter", static_cast<std::int64_t>(sizes.after)}});
        }
    }

    if (packet.contains("actPoint"))
    {
        work.actPoint = GetI(packet, "actPoint"); // afterPlayRoundData L39-41
    }
    if (packet.contains("moveNum"))
    {
        work.moveNum = GetI(packet, "moveNum"); // afterPlayRoundData L43-45
    }

    const bool isFinish = packet.value("isFinish", false);
    if (isFinish)
    {
        const auto it = packet.find("fightResult");
        if (it != packet.end() && !it->is_null())
        {
            work.fightResult = static_cast<int>(GetI(packet, "fightResult"));
        }
        else if (endFightResult.has_value())
        {
            work.fightResult = *endFightResult;
        }
        else
        {
            work.fightResult.reset();
        }
        work.isFinish = true;
        work.endDungeon.reset();
        if (const auto endDungeonIt = packet.find("endDungeon");
            endDungeonIt != packet.end() && endDungeonIt->is_object())
        {
            work.endDungeon = NormalizeEndDungeon(*endDungeonIt); // FightResultModel:onEndDungeonPush projection
        }
        // round stays curRound when finished.
    }
    else
    {
        work.isFinish = false;
        work.fightResult.reset();
        work.round = curRound + 1;
    }
}

std::string PrefixRoundPath(std::size_t roundIndex, const std::string& path)
{
    std::string prefix = "rounds[" + std::to_string(roundIndex) + "]";
    if (path.empty() || path == "$")
    {
        return prefix;
    }
    if (path.rfind("$.", 0) == 0)
    {
        return prefix + path.substr(1);
    }
    return prefix + "." + path;
}

void RenumberEvents(std::vector<Json>& events)
{
    std::int64_t seq = 0;
    for (Json& event : events)
    {
        event["seq"] = ++seq;
    }
}

} // namespace

std::vector<EffectSupportInfo> ListSupportedEffects()
{
    std::vector<EffectSupportInfo> out;
    for (int effectType = 0; effectType <= 1002; ++effectType)
    {
        if (IsSupportedEffect(effectType))
        {
            out.push_back(EffectSupportInfo{effectType, IsNoopEffect(effectType), EffectKind(effectType)});
        }
    }
    return out;
}

BattleRuntime BattleRuntimeFromPreview(const Json& previewMessage)
{
    BattleRuntime state;
    if (!previewMessage.is_object())
    {
        return state;
    }
    if (const auto stage = previewMessage.find("stage"); stage != previewMessage.end() && stage->is_object())
    {
        state.stageId = stage->value("id", std::string());
        state.maxRound = GetI(*stage, "maxRound");
    }
    const auto addActor = [&state](const Json& actor, const std::string& defaultTeam) {
        if (!actor.is_object())
        {
            return;
        }
        EntityRuntime entity;
        entity.entityId = actor.value("entityId", std::string());
        if (entity.entityId.empty())
        {
            return;
        }
        entity.characterId = actor.value("characterId", std::string());
        entity.team = actor.value("team", defaultTeam);
        entity.maxHp = GetI(actor, "maxHp");
        entity.currentHp = actor.contains("hp") ? GetI(actor, "hp") : entity.maxHp;
        entity.career = GetI(actor, "career");
        entity.exPointType = GetI(actor, "exPointType");
        entity.expointMaxAdd = GetI(actor, "expointMaxAdd");
        entity.exSkillPointChange = GetI(actor, "exSkillPointChange");
        entity.status = GetI(actor, "status");
        entity.position = GetI(actor, "position");
        entity.subCd = GetI(actor, "subCd");
        if (const auto powers = actor.find("powerInfos"); powers != actor.end() && powers->is_array())
        {
            for (const Json& entry : *powers)
            {
                if (!entry.is_object())
                {
                    continue;
                }
                const std::int64_t powerId = GetI(entry, "powerId");
                entity.powerInfos[powerId] = PowerInfoState{powerId, GetI(entry, "num"), GetI(entry, "max")};
            }
        }
        state.entities.push_back(std::move(entity));
    };
    if (const auto party = previewMessage.find("party"); party != previewMessage.end() && party->is_array())
    {
        for (const Json& actor : *party)
        {
            // The replay path starts from on-field units only. Local sessions
            // consume local::World, which also keeps reserves with listType=sub.
            if (actor.is_object() && actor.value("reserve", false))
            {
                continue;
            }
            addActor(actor, "ally");
        }
    }
    if (const auto enemies = previewMessage.find("enemies"); enemies != previewMessage.end() && enemies->is_array())
    {
        for (const Json& actor : *enemies)
        {
            // Only frontlinePreview actors are on the field in v1 state.
            if (actor.is_object() && actor.value("frontlinePreview", false))
            {
                addActor(actor, "enemy");
            }
        }
    }
    return state;
}

Json BattleStateToJson(const BattleRuntime& state)
{
    Json entities = Json::array();
    for (const EntityRuntime& entity : state.entities)
    {
        if (!entity.inList)
        {
            continue; // original entityDataDic still resolves it, but no side list contains it
        }
        Json upgradeIds = Json::array();
        for (const std::int64_t id : entity.canUpgradeIds)
        {
            upgradeIds.push_back(id);
        }
        Json weakCareers = Json::array();
        for (const std::int64_t id : entity.weakCareers)
        {
            weakCareers.push_back(id);
        }
        Json powerInfos = Json::array();
        for (const auto& [id, info] : entity.powerInfos)
        {
            (void)id;
            powerInfos.push_back(
                {{"powerId", info.powerId}, {"num", info.num}, {"max", info.max}});
        }
        Json buffs = Json::array();
        for (const auto& entry : entity.buffs)
        {
            buffs.push_back(entry.second);
        }
        Json summoned = Json::array();
        for (const auto& [key, entry] : entity.summoned)
        {
            (void)key;
            summoned.push_back(entry);
        }
        entities.push_back(Json{{"entityId", entity.entityId},
                                {"characterId", entity.characterId},
                                {"team", entity.team},
                                {"listType", entity.listType},
                                {"maxHp", entity.maxHp},
                                {"currentHp", entity.currentHp},
                                {"exPoint", entity.exPoint},
                                {"shieldValue", entity.shieldValue},
                                {"guard", entity.guard},
                                {"career", entity.career},
                                {"storedExPoint", entity.storedExPoint},
                                {"weakCareers", std::move(weakCareers)},
                                {"exPointType", entity.exPointType},
                                {"expointMaxAdd", entity.expointMaxAdd},
                                {"exSkillPointChange", entity.exSkillPointChange},
                                {"status", entity.status},
                                {"position", entity.position},
                                {"subCd", entity.subCd},
                                {"canUpgradeIds", std::move(upgradeIds)},
                                {"powerInfos", std::move(powerInfos)},
                                {"dead", entity.dead},
                                {"toughnessValue", entity.toughnessValue},
                                {"toughnessPoint", entity.toughnessPoint},
                                {"isBroken", entity.isBroken},
                                {"isSub", entity.isSub},
                                {"summoned", std::move(summoned)},
                                {"buffs", std::move(buffs)}});
    }
    Json hand = Json::array();
    for (const CardState& card : state.hand)
    {
        hand.push_back(CardStateToJson(card));
    }
    Json indicators = Json::array();
    for (const auto& [id, num] : state.indicatorDict)
    {
        indicators.push_back({{"id", id}, {"num", num}});
    }
    Json enemyIndicators = Json::array();
    for (const auto& [id, num] : state.enemyIndicatorDict)
    {
        enemyIndicators.push_back({{"id", id}, {"num", num}});
    }
    Json counters = Json::array();
    for (const auto& [id, value] : state.counterDict)
    {
        counters.push_back({{"id", id}, {"value", value}});
    }
    Json fightParams = Json::array();
    for (const auto& [id, value] : state.fightParams)
    {
        fightParams.push_back({{"id", id}, {"value", value}});
    }
    Json cardHeat = Json::array();
    for (const auto& [teamType, values] : state.cardHeat)
    {
        Json entries = Json::array();
        for (const auto& [id, value] : values)
        {
            (void)id;
            entries.push_back(CardHeatValueToJson(value));
        }
        cardHeat.push_back({{"teamType", teamType}, {"values", std::move(entries)}});
    }
    Json bloodPool = Json::array();
    for (const auto& [teamType, pool] : state.bloodPoolByTeam)
    {
        bloodPool.push_back(
            {{"teamType", teamType}, {"value", pool.value}, {"max", pool.max}});
    }
    Json heatScale = Json::array();
    for (const auto& [teamType, scale] : state.heatScaleByTeam)
    {
        heatScale.push_back({{"teamType", teamType},
                             {"value", scale.value},
                             {"max", scale.max},
                             {"crystal", scale.crystal}});
    }
    Json fightTasks = Json::array();
    for (const auto& [taskId, task] : state.fightTasks)
    {
        (void)taskId;
        fightTasks.push_back(task);
    }
    Json qteInfos = Json::array();
    for (const auto& [teamType, info] : state.qteInfo)
    {
        qteInfos.push_back({{"teamType", teamType}, {"info", info}});
    }
    Json clueArea = Json::array();
    for (const auto& [teamType, positions] : state.clueArea)
    {
        Json positionList = Json::array();
        for (const auto& [position, clues] : positions)
        {
            Json clueList = Json::array();
            for (const auto& [key, clue] : clues)
            {
                (void)key;
                clueList.push_back(clue);
            }
            positionList.push_back({{"position", position}, {"clues", std::move(clueList)}});
        }
        clueArea.push_back({{"teamType", teamType}, {"cluePositions", std::move(positionList)}});
    }
    Json progressDict = Json::array();
    for (const auto& [id, value] : state.progressDict)
    {
        (void)id;
        progressDict.push_back(ProgressStateToJson(value));
    }
    Json rouge2Music = Json::array();
    for (const auto& [teamType, info] : state.rouge2MusicByTeam)
    {
        rouge2Music.push_back({{"teamType", teamType}, {"info", info}});
    }
    Json deviceAreas = Json::array();
    for (const auto& [teamType, info] : state.deviceArea)
    {
        deviceAreas.push_back({{"teamType", teamType}, {"info", info}});
    }
    Json survivalHeroHealth = Json::array();
    for (const auto& [modelId, value] : state.survivalHeroHealth)
    {
        survivalHeroHealth.push_back({{"modelId", modelId}, {"value", value}});
    }
    Json customData = Json::array();
    for (const auto& [type, data] : state.customDataByType)
    {
        customData.push_back({{"type", type}, {"data", data}});
    }
    Json heroSpAttributes = Json::array();
    for (const auto& [uid, attribute] : state.heroSpAttributes)
    {
        heroSpAttributes.push_back({{"uid", uid}, {"attribute", attribute}});
    }
    Json clothSkillInfos = Json::array();
    for (const Json& skill : state.clothSkillInfos)
    {
        clothSkillInfos.push_back(skill);
    }
    Json itemSkillInfos = Json::array();
    for (const auto& [teamType, items] : state.itemSkillInfos)
    {
        Json entries = Json::array();
        for (const ItemSkillState& item : items)
        {
            entries.push_back({{"skillId", item.skillId},
                               {"itemId", item.itemId},
                               {"cd", item.cd},
                               {"count", item.count}});
        }
        itemSkillInfos.push_back({{"teamType", teamType}, {"values", std::move(entries)}});
    }
    const auto emitterEntityId = [&state](int side) -> Json {
        const auto it = state.asfdEmitterEntityId.find(side);
        return it == state.asfdEmitterEntityId.end() ? Json(nullptr) : Json(it->second);
    };
    Json emitterEntity = Json{{"mySide", emitterEntityId(1)}, {"enemySide", emitterEntityId(2)}};
    Json result = Json{
        {"format", kStateFormat},
        {"schemaVersion", kSchemaVersion},
        {"stageId", state.stageId},
        {"round", state.round},
        {"phase", state.isFinish ? "finished" : "operate"},
        {"fightVersion", state.fightVersion},
        {"entities", std::move(entities)},
        {"hand", std::move(hand)},
        {"operate", {{"actPoint", state.actPoint}, {"moveNum", state.moveNum}, {"extraMoveAct", state.extraMoveAct}}},
        {"power", state.power},
        {"simplePolarizationLevel", state.simplePolarizationLevel},
        {"maxRoundOffset", state.maxRoundOffset},
        {"forceParallelSkill", state.forceParallelSkill},
        {"bfsgUniqueSkillActive", state.bfsgUniqueSkillActive},
        {"roundOffset", state.roundOffset},
        {"maxRoundEffective", state.maxRound - state.roundOffset},
        {"deckNum", state.deckNum},
        {"indicators", std::move(indicators)},
        {"enemyIndicators", std::move(enemyIndicators)},
        {"counters", std::move(counters)},
        {"fightParams", std::move(fightParams)},
        {"fieldCurRound", state.fieldCurRound},
        {"fieldVersion", state.fieldVersion},
        {"maxRound", state.maxRound},
        {"curWave", state.curWave},
        {"battleId", state.battleId},
        {"fightActType", state.fightActType},
        {"magicCircle", state.magicCircle.has_value() ? Json(*state.magicCircle) : Json(nullptr)},
        {"isRecord", state.isRecord},
        {"episodeId", state.episodeId},
        {"lastChangeHeroUid",
         state.lastChangeHeroUid.has_value() ? Json(*state.lastChangeHeroUid) : Json(nullptr)},
        {"redealQueueCount", static_cast<std::int64_t>(state.redealCardQueue.size())},
        {"waveQueueCount", static_cast<std::int64_t>(state.waveFightQueue.size())},
        {"rougeExData",
         {{"coin", state.rougeCoin}, {"magic", state.rougeMagic}, {"magicLimit", state.rougeMagicLimit}}},
        {"rouge2BuffId2RelicDict",
         state.rouge2BuffId2RelicDict.has_value() ? Json(*state.rouge2BuffId2RelicDict) : Json(nullptr)},
        {"playerFinisherInfo", state.playerFinisherInfo.has_value() ? Json(*state.playerFinisherInfo)
                                                                   : Json(nullptr)},
        {"paTaCurrCd", state.paTaCurrCd.has_value() ? Json(*state.paTaCurrCd) : Json(nullptr)},
        {"paTaBossInfo", state.paTaBossInfo.has_value() ? Json(*state.paTaBossInfo) : Json(nullptr)},
        {"paTaRuntime",
         {{"preUsePower", state.paTaPreUsePower},
          {"preCostCd", state.paTaPreCostCd},
          {"useCardCount", state.paTaUseCardCount}}},
        {"cardHeat", std::move(cardHeat)},
        {"bloodPool", std::move(bloodPool)},
        {"heatScale", std::move(heatScale)},
        {"deviceArea", std::move(deviceAreas)},
        {"asfdEnergy",
         {{"mySide", state.asfdMySideEnergy}, {"enemySide", state.asfdEnemySideEnergy}}},
        {"fightTasks", std::move(fightTasks)},
        {"qteInfo", std::move(qteInfos)},
        {"qteEnteredSecondStage", state.qteEnteredSecondStage},
        {"qteTotal", state.qteTotal},
        {"clueArea", std::move(clueArea)},
        {"notifyContract", state.notifyContract.has_value() ? Json(*state.notifyContract) : Json(nullptr)},
        {"progress", state.progress},
        {"progressMax", state.progressMax},
        {"progressDict", std::move(progressDict)},
        {"act174EnemyCards", state.act174EnemyCards},
        {"rouge2Music", std::move(rouge2Music)},
        {"rouge2QueueMax", state.rouge2QueueMax},
        {"rouge2ServerMusicNotes", state.rouge2ServerMusicNotes},
        {"asfdEmitterEnergy",
         {{"mySide", state.asfdEmitterMyEnergy.has_value() ? Json(*state.asfdEmitterMyEnergy) : Json(nullptr)},
          {"enemySide",
           state.asfdEmitterEnemyEnergy.has_value() ? Json(*state.asfdEmitterEnemyEnergy) : Json(nullptr)}}},
        {"asfdEmitterEntity", std::move(emitterEntity)},
        {"survivalHeroHealth", std::move(survivalHeroHealth)},
        {"customData", std::move(customData)},
        {"itemSkillInfos", std::move(itemSkillInfos)},
        {"aiUseCards", state.aiUseCards},
        {"heroSpAttributes", std::move(heroSpAttributes)},
        {"clothSkillInfos", std::move(clothSkillInfos)},
        {"isFinish", state.isFinish},
        {"fightResult", state.fightResult.has_value() ? Json(*state.fightResult) : Json(nullptr)},
        {"endDungeon", state.endDungeon.has_value() ? Json(*state.endDungeon) : Json(nullptr)},
    };
    return result;
}

CostContext CostContextForCard(const BattleRuntime& state, const CardState& card)
{
    CostContext context;
    const auto owner = std::find_if(state.entities.begin(), state.entities.end(),
                                    [&card](const EntityRuntime& entity) {
                                        return entity.entityId == card.uid;
                                    });
    if (owner == state.entities.end())
    {
        return context;
    }
    context.skillNoUseActPoint = EntityHasBuffFeature(*owner, "SkillNoUseActPoint");
    context.bigSkillNoUseActPoint = EntityHasBuffFeature(*owner, "BigSkillNoUseActPoint");
    context.notBigSkillNoUseActPoint = EntityHasBuffFeature(*owner, "NotBigSkillNoUseActPoint");
    return context;
}

std::vector<std::string> GetTargetCandidates(const BattleRuntime& state, const CardRuleTable& cardRules, int skillId,
                                             const std::string& fromId)
{
    std::vector<std::string> candidates;
    const SkillRuleInfo* info = cardRules.Find(skillId);
    if (info != nullptr)
    {
        if (info->targetLimit == 0)
        {
            return candidates; // TargetLimit.None
        }
        if (info->logicTarget == "1" && info->hasBehavior60032)
        {
            return candidates; // requires skillGroup1/skillGroup2 data not present in EntityRuntime
        }
    }
    // getTargetLimits is called with MySide for player card operations:
    // targetLimit 2 = MySide, otherwise fallback = EnemySide.
    const std::string targetTeam = info != nullptr && info->targetLimit == 2 ? "ally" : "enemy";
    for (const EntityRuntime& entity : state.entities)
    {
        if (!entity.inList || entity.isSub || entity.listType == "assistBoss")
        {
            continue;
        }
        if (entity.team != targetTeam)
        {
            continue;
        }
        if (info != nullptr && info->logicTarget == "3" && entity.entityId == fromId)
        {
            continue;
        }
        if (EntityHasBuffFeature(entity, "CantSelect") || EntityHasBuffFeature(entity, "CantSelectEx"))
        {
            continue;
        }
        candidates.push_back(entity.entityId);
    }
    return candidates;
}

BattleCardRules EvaluateBattleCardRules(const BattleRuntime& state, const CardRuleTable& cardRules)
{
    BattleCardRules rules;
    rules.actPoint = state.actPoint;
    rules.moveNum = state.moveNum;
    rules.extraMoveAct = state.extraMoveAct;
    rules.allPlayCardsCantUse = AllPlayCardsCantUse(state.hand);
    rules.isCardOpEnd = IsCardOpEnd(state.actPoint, state.extraMoveAct, {}, state.hand);
    rules.hand.reserve(state.hand.size());
    const auto universalEligible = [&](const CardState& candidate) {
        CardState u1;
        u1.uid = enum_value::kMySideId;
        u1.skillId = enum_value::kUniversalCard1;
        CardState u2;
        u2.uid = enum_value::kMySideId;
        u2.skillId = enum_value::kUniversalCard2;
        return CanCombineWithUniversalCard(u1, candidate, cardRules) ||
               CanCombineWithUniversalCard(u2, candidate, cardRules);
    };
    for (std::size_t index = 0; index < state.hand.size(); ++index)
    {
        const CardState& card = state.hand[index];
        const CostContext cardContext = CostContextForCard(state, card);
        BattleCardRuleEntry entry;
        const SkillRuleInfo* ownInfo = cardRules.Find(card.skillId);
        entry.skillLevel = ownInfo != nullptr ? ownInfo->skillLevel : 0;
        entry.nextSkillId = ownInfo != nullptr ? ownInfo->nextSkillId : 0;
        entry.universalEligible = universalEligible(card);
        entry.targetCandidates = GetTargetCandidates(state, cardRules, card.skillId, card.uid);
        entry.playCost = PlayActCost(card, cardRules, cardContext);
        entry.moveCost = MoveActCost(card);
        entry.canPlay = CanPlayCard(card, index, state.hand.size());
        entry.canPlayAtEdge = CanPlayCard(card, 0, 2);
        entry.requiresEdge = HasEnchant(card, enum_value::kEnchantBlockade);
        entry.canMove = CanMoveCard(card);
        entry.canCombineWithNext = index + 1 < state.hand.size() &&
                                   CanCombineCards(card, state.hand[index + 1], cardRules);
        if (IsUniversalCard(card.skillId))
        {
            for (std::size_t target = 0; target < state.hand.size(); ++target)
            {
                if (target != index && CanCombineWithUniversalCard(card, state.hand[target], cardRules))
                {
                    entry.universalTargets.push_back(static_cast<int>(target + 1));
                }
            }
        }
        CardState upgraded = card;
        const SkillRuleInfo* currentInfo = ownInfo;
        while (currentInfo != nullptr && currentInfo->nextSkillId != 0 && entry.upgrades.size() < 16)
        {
            upgraded.skillId = currentInfo->nextSkillId;
            const SkillRuleInfo* nextInfo = cardRules.Find(upgraded.skillId);
            if (nextInfo == nullptr)
            {
                break;
            }
            UniversalUpgradeRule up;
            up.skillId = nextInfo->skillId;
            up.skillLevel = nextInfo->skillLevel;
            up.nextSkillId = nextInfo->nextSkillId;
            up.playCost = PlayActCost(upgraded, cardRules, cardContext);
            up.moveCost = MoveActCost(upgraded);
            up.canPlayAtEdge = CanPlayCard(upgraded, 0, 2);
            up.canPlay = up.canPlayAtEdge;
            up.requiresEdge = HasEnchant(upgraded, enum_value::kEnchantBlockade);
            up.canMove = CanMoveCard(upgraded);
            up.universalEligible = universalEligible(upgraded);
            up.targetCandidates = GetTargetCandidates(state, cardRules, upgraded.skillId, upgraded.uid);
            entry.upgrades.push_back(up);
            currentInfo = nextInfo;
        }
        rules.hand.push_back(entry);
    }
    return rules;
}

Json BattleCardRulesToJson(const BattleCardRules& rules)
{
    Json hand = Json::array();
    for (std::size_t index = 0; index < rules.hand.size(); ++index)
    {
        const BattleCardRuleEntry& entry = rules.hand[index];
        Json upgrades = Json::array();
        for (const UniversalUpgradeRule& up : entry.upgrades)
        {
            upgrades.push_back(Json{
                {"skillId", up.skillId},
                {"skillLevel", up.skillLevel},
                {"nextSkillId", up.nextSkillId},
                {"playCost", up.playCost},
                {"moveCost", up.moveCost},
                {"canPlay", up.canPlay},
                {"canPlayAtEdge", up.canPlayAtEdge},
                {"requiresEdge", up.requiresEdge},
                {"canMove", up.canMove},
                {"universalEligible", up.universalEligible},
                {"targetCandidates", up.targetCandidates},
            });
        }
        hand.push_back(Json{
            {"index", index + 1},
            {"playCost", entry.playCost},
            {"moveCost", entry.moveCost},
            {"canPlay", entry.canPlay},
            {"canPlayAtEdge", entry.canPlayAtEdge},
            {"requiresEdge", entry.requiresEdge},
            {"canMove", entry.canMove},
            {"canCombineWithNext", entry.canCombineWithNext},
            {"universalTargets", entry.universalTargets},
            {"skillLevel", entry.skillLevel},
            {"nextSkillId", entry.nextSkillId},
            {"universalEligible", entry.universalEligible},
            {"targetCandidates", entry.targetCandidates},
            {"upgrades", std::move(upgrades)},
        });
    }
    return Json{
        {"actPoint", rules.actPoint},
        {"moveNum", rules.moveNum},
        {"extraMoveAct", rules.extraMoveAct},
        {"allPlayCardsCantUse", rules.allPlayCardsCantUse},
        {"isCardOpEnd", rules.isCardOpEnd},
        {"hand", std::move(hand)},
    };
}

namespace
{
void AddCardOperError(CardOperValidation& validation, const std::string& code, const std::string& path,
                      const std::string& message)
{
    validation.errors.push_back(ReplayIssue{code, path, message});
}
} // namespace

CardOperValidation ValidateCardOpers(const BattleRuntime& state, const CardRuleTable& cardRules, const Json& opers)
{
    CardOperValidation validation;
    const auto fail = [&](const std::string& code, const std::string& path, const std::string& message) {
        AddCardOperError(validation, code, path, message);
        return validation;
    };
    if (!opers.is_array())
    {
        return fail("INVALID_FIELD", "$.opers", "opers must be an array");
    }
    if (state.isFinish)
    {
        return fail("BATTLE_FINISHED", "$.state", "battle already finished; no card operation is legal");
    }

    std::vector<CardState> hand = state.hand;
    std::vector<Operation> localOps;
    for (std::size_t i = 0; i < opers.size(); ++i)
    {
        const std::string path = PathIndex("$.opers", i);
        const Json& value = opers[i];
        if (!value.is_object())
        {
            return fail("INVALID_FIELD", path, "oper must be an object");
        }
        std::int64_t operType = 0;
        std::int64_t param1 = 0;
        if (value.find("operType") == value.end() || !TryInt64(value.at("operType"), operType) ||
            value.find("param1") == value.end() || !TryInt64(value.at("param1"), param1))
        {
            return fail("MISSING_FIELD", path, "oper requires integer operType and param1");
        }
        if (operType != enum_value::kCardOpMoveCard && operType != enum_value::kCardOpPlayCard &&
            operType != enum_value::kCardOpMoveUniversal)
        {
            return fail("UNSUPPORTED_OPER_TYPE", path + ".operType",
                        "only MoveCard(1), PlayCard(2) and MoveUniversal(3) are validated by the card front-end");
        }

        if (IsCardOpEnd(state.actPoint, state.extraMoveAct, localOps, hand))
        {
            return fail("ROUND_ALREADY_ENDED", path,
                        "the original client would already have ended card operations before this operation");
        }
        if (state.actPoint <= validation.playCost)
        {
            // FightViewHandCardItem click/drag gates: actPoint <= sum(PlayCard costs).
            return fail("ACT_POINT_EXHAUSTED", path, "actPoint is exhausted by already selected PlayCard intents");
        }

        if (operType == enum_value::kCardOpMoveUniversal)
        {
            std::int64_t param2 = 0;
            if (value.find("param2") == value.end() || !TryInt64(value.at("param2"), param2))
            {
                return fail("MISSING_FIELD", path + ".param2",
                            "MoveUniversal requires integer param2 (target card index)");
            }
            if ((value.contains("toId") && !value.at("toId").is_null()) ||
                (value.contains("param3") && !value.at("param3").is_null()) ||
                (value.contains("cardParam1") && !value.at("cardParam1").is_null()))
            {
                return fail("UNSUPPORTED_OPER_PAYLOAD", path,
                            "MoveUniversal with toId/param3/cardParam1 is not modelled");
            }
            if (param1 < 1 || param2 < 1 || param1 > static_cast<std::int64_t>(hand.size()) ||
                param2 > static_cast<std::int64_t>(hand.size()))
            {
                return fail("HAND_INDEX_OUT_OF_RANGE", path + ".param1",
                            "MoveUniversal from/target must be 1-based indexes into the current hand");
            }
            if (param1 == param2)
            {
                return fail("INVALID_FIELD", path,
                            "MoveUniversal fromIndex equals target index; original client records no op");
            }
            const std::size_t fromIndex = static_cast<std::size_t>(param1 - 1);
            const std::size_t toIndex = static_cast<std::size_t>(param2 - 1);
            if (!IsUniversalCard(hand[fromIndex].skillId))
            {
                return fail("CARD_NOT_UNIVERSAL", path + ".param1",
                            "MoveUniversal param1 must refer to a universal card");
            }
            if (!CanCombineWithUniversalCard(hand[fromIndex], hand[toIndex], cardRules))
            {
                return fail("UNIVERSAL_COMBINE_NOT_ALLOWED", path + ".param2",
                            "target card is not upgradable by this universal card under canCombineWithUniversal");
            }
            const Operation op =
                MakeMoveUniversalOperation(static_cast<int>(param1), static_cast<int>(param2), hand[fromIndex]);

            // FightCardModel.tryGettingHandCardsByOps: moveOnly(cards, param1,
            // moveToIndex=param2), combine the specified adjacent universal +
            // target pair, then continue normal adjacent combine passes.
            CardState universalCard = std::move(hand[fromIndex]);
            hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(fromIndex));
            hand.insert(hand.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(universalCard));
            const std::size_t targetIndex = fromIndex < toIndex ? toIndex - 1 : toIndex + 1;
            if (toIndex < targetIndex)
            {
                CardState targetCard = std::move(hand[targetIndex]);
                CombineUniversalIntoCard(targetCard, hand[toIndex], cardRules);
                hand[toIndex] = std::move(targetCard);
                hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(targetIndex));
            }
            else
            {
                CombineUniversalIntoCard(hand[targetIndex], hand[toIndex], cardRules);
                hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(toIndex));
            }
            CombineAdjacentCards(hand, cardRules, &validation.mergeOwners);
            localOps.push_back(op);
            continue;
        }

        if (operType == enum_value::kCardOpMoveCard)
        {
            std::int64_t param2 = 0;
            if (value.find("param2") == value.end() || !TryInt64(value.at("param2"), param2))
            {
                return fail("MISSING_FIELD", path + ".param2", "MoveCard requires integer param2 (toIndex)");
            }
            if (param1 < 1 || param2 < 1 || param1 > static_cast<std::int64_t>(hand.size()) ||
                param2 > static_cast<std::int64_t>(hand.size()))
            {
                return fail("HAND_INDEX_OUT_OF_RANGE", path + ".param1",
                            "MoveCard from/to must be 1-based indexes into the current hand");
            }
            if (param1 == param2)
            {
                return fail("INVALID_FIELD", path, "MoveCard fromIndex equals toIndex; original client records no op");
            }
            if ((value.contains("toId") && !value.at("toId").is_null()) ||
                (value.contains("param3") && !value.at("param3").is_null()) ||
                (value.contains("cardParam1") && !value.at("cardParam1").is_null()))
            {
                return fail("UNSUPPORTED_OPER_PAYLOAD", path, "MoveCard with target/param3/cardParam1 is not modelled");
            }
            const std::size_t fromIndex = static_cast<std::size_t>(param1 - 1);
            const std::size_t toIndex = static_cast<std::size_t>(param2 - 1);
            const CardState& card = hand[fromIndex];
            if (!CanMoveCard(card))
            {
                return fail("CARD_NOT_MOVABLE", path + ".param1", "card cannot be moved under client canMoveCard");
            }
            const Operation op = MakeMoveCardOperation(static_cast<int>(param1), static_cast<int>(param2), card);
            ++validation.moveCount;
            if (state.extraMoveAct != -1 && validation.moveCount > state.extraMoveAct)
            {
                validation.effectiveCost += op.costActPoint;
            }
            if (validation.effectiveCost > state.actPoint)
            {
                return fail("ACT_POINT_EXHAUSTED", path, "operation cost exceeds actPoint");
            }
            CardState moving = std::move(hand[fromIndex]);
            hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(fromIndex));
            hand.insert(hand.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(moving));
            CombineAdjacentCards(hand, cardRules, &validation.mergeOwners); // tryGettingHandCardsByOps bottom combine loop
            localOps.push_back(op);
            continue;
        }

        // PlayCard(2)
        if (param1 < 1 || param1 > static_cast<std::int64_t>(hand.size()))
        {
            return fail("HAND_INDEX_OUT_OF_RANGE", path + ".param1",
                        "PlayCard param1 must be a 1-based index into the current hand");
        }
        std::int64_t discardIndex = 0;
        if (const auto it = value.find("param2"); it != value.end() && !it->is_null())
        {
            if (!TryInt64(*it, discardIndex) || discardIndex < 0)
            {
                return fail("INVALID_FIELD", path + ".param2", "PlayCard param2 must be a non-negative integer");
            }
        }
        std::int64_t overrideSkillId = 0;
        if (const auto it = value.find("param3"); it != value.end() && !it->is_null())
        {
            if (!TryInt64(*it, overrideSkillId) || overrideSkillId < 0 || overrideSkillId > INT32_MAX)
            {
                return fail("INVALID_FIELD", path + ".param3", "PlayCard param3 must be a non-negative integer");
            }
        }
        std::optional<std::string> cardParam1;
        if (const auto it = value.find("cardParam1"); it != value.end() && !it->is_null())
        {
            if (!it->is_string())
            {
                return fail("INVALID_FIELD", path + ".cardParam1", "PlayCard cardParam1 must be a string");
            }
            cardParam1 = it->get<std::string>();
        }
        const std::size_t cardIndex = static_cast<std::size_t>(param1 - 1);
        CardState playedCard = hand[cardIndex];
        const auto* originalRule=cardRules.Find(playedCard.skillId);
        if (value.contains("variant"))
        {
            std::int64_t variant=0;
            if (overrideSkillId!=0 || !TryInt64(value.at("variant"),variant) || !originalRule ||
                std::find(originalRule->variants.begin(),originalRule->variants.end(),variant)==originalRule->variants.end())
                return fail("INVALID_VARIANT",path,"variant does not belong to this card and rank");
            overrideSkillId=variant;
        }
        else if (originalRule && !originalRule->variants.empty() && overrideSkillId==0)
            return fail("VARIANT_REQUIRED",path,"choose a skill variant");
        if (overrideSkillId != 0)
        {
            playedCard.skillId = static_cast<int>(overrideSkillId);
            if (cardRules.Find(playedCard.skillId) == nullptr)
            {
                return fail("INVALID_CARD_SKILL", path + ".param3",
                            "PlayCard param3 is not a known skill in the card rule table");
            }
        }
        if (!CanPlayCard(playedCard, cardIndex, hand.size()))
        {
            return fail("CARD_NOT_PLAYABLE", path + ".param1", "card cannot be played under client canPlayCard");
        }
        std::string toId;
        if (const auto toIt = value.find("toId"); toIt != value.end() && !toIt->is_null())
        {
            if (toIt->is_string())
            {
                toId = toIt->get<std::string>();
                if (toId.empty()) return fail("INVALID_FIELD", path + ".toId", "omit an unspecified target");
            }
            else if (toIt->is_number_integer())
            {
                toId = toIt->dump();
            }
            else
            {
                return fail("INVALID_FIELD", path + ".toId", "toId must be a string or integer");
            }
        }
        if (!toId.empty())
        {
            const std::vector<std::string> candidates =
                GetTargetCandidates(state, cardRules, playedCard.skillId, playedCard.uid);
            if (std::find(candidates.begin(), candidates.end(), toId) == candidates.end())
            {
                return fail("TARGET_NOT_ALLOWED", path + ".toId",
                            "toId is outside the client target list for skill " +
                                std::to_string(playedCard.skillId));
            }
        }
        const CostContext cardContext = CostContextForCard(state, playedCard);
        Operation op =
            MakePlayCardOperation(static_cast<int>(param1), toId, playedCard, cardRules, cardContext);
        if (cardParam1.has_value())
        {
            op.cardParam1 = *cardParam1;
        }
        if (value.contains("copyIndex"))
        {
            std::int64_t pick=0;
            if (!TryInt64(value.at("copyIndex"),pick) || pick<1 || pick>static_cast<std::int64_t>(hand.size()) || pick==param1)
                return fail("INVALID_COPY_INDEX",path,"choose a different card in the current hand");
            const auto& selected=hand.at(static_cast<std::size_t>(pick-1));
            const auto* info=cardRules.Find(selected.skillId);
            if (!info || !info->playable || info->isBigSkill || info->skillLevel<=0 ||
                value.value("copySkill",0)!=selected.skillId || value.value("copyOwner","")!=selected.uid)
                return fail("INVALID_COPY_CARD",path,"ordinary card changed or not eligible");
            op.selected=selected;
        }
        op.played=hand[cardIndex];
        op.played->fromLeft=static_cast<int>(cardIndex+1);
        op.played->handCount=static_cast<int>(hand.size());
        op.inspiration=playedCard.energy;
        validation.playCost += op.costActPoint;
        validation.effectiveCost += op.costActPoint;
        if (validation.effectiveCost > state.actPoint)
        {
            return fail("ACT_POINT_EXHAUSTED", path, "operation cost exceeds actPoint");
        }
        hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(cardIndex));
        if (discardIndex > 0)
        {
            if (discardIndex > static_cast<std::int64_t>(hand.size()))
            {
                return fail("HAND_INDEX_OUT_OF_RANGE", path + ".param2",
                            "PlayCard param2 discard index is outside the hand after param1 removal");
            }
            hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(discardIndex - 1));
        }
        CombineAdjacentCards(hand, cardRules, &validation.mergeOwners); // tryGettingHandCardsByOps bottom combine loop
        localOps.push_back(op);
    }
    validation.resolved = std::move(localOps);
    validation.finalHand = std::move(hand);
    validation.ok = true;
    return validation;
}

ReplayResult ApplyRoundPacket(BattleRuntime& state, const Json& roundPacket, const CardRuleTable& cardRules,
                              std::optional<int> endFightResult)
{
    ReplayResult result;
    if (state.isFinish)
    {
        AddError(result, "ROUND_AFTER_FINISH", "$.state", "battle already finished; no further round accepted");
        return result;
    }
    ValidateRoundPacket(state, roundPacket, cardRules, result);
    if (endFightResult.has_value())
    {
        if (!IsValidFightResult(*endFightResult))
        {
            AddError(result, "RESULT_VALUE_INVALID", "$.endFight.fightResult",
                     "fightResult must be one of 1(Succ),0(Fail),-1(Abort),2(OutOfRoundFail)");
        }
        else
        {
            const bool isFinish = roundPacket.is_object() && roundPacket.contains("isFinish") &&
                                  roundPacket.at("isFinish").is_boolean() && roundPacket.at("isFinish").get<bool>();
            if (!isFinish)
            {
                AddError(result, "RESULT_WITHOUT_FINISH", "$.endFight.fightResult",
                         "endFightResult requires this packet to set isFinish=true");
            }
            else if (const auto it = roundPacket.find("fightResult");
                     it != roundPacket.end() && it->is_number_integer() &&
                     it->get<std::int64_t>() != static_cast<std::int64_t>(*endFightResult))
            {
                AddError(result, "INVALID_FIELD", "$.endFight.fightResult",
                         "endFightResult conflicts with packet.fightResult");
            }
        }
    }
    if (!result.errors.empty())
    {
        return result;
    }

    BattleRuntime work = state;
    ApplyValidatedRound(work, roundPacket, cardRules, endFightResult, result);
    if (!result.errors.empty())
    {
        return result; // discard work: state unchanged on any error
    }
    state = std::move(work);
    result.ok = true;
    result.state = BattleStateToJson(state);
    return result;
}

ReplayResult ReplayBattleFile(const Json& battlePreviewMessage, const Json& replayFile, const CardRuleTable& cardRules,
                              BattleRuntime* finalState)
{
    ReplayResult result;
    if (!replayFile.is_object())
    {
        AddError(result, "INVALID_FIELD", "$", "replay file must be an object");
        return result;
    }
    if (const auto it = replayFile.find("format");
        it == replayFile.end() || !it->is_string() || it->get<std::string>() != kReplayFormat)
    {
        AddError(result, "INVALID_FORMAT", "$.format", "format must be \"re1999-battle-replay\"");
    }
    if (const auto it = replayFile.find("schemaVersion");
        it == replayFile.end() || !it->is_string() || it->get<std::string>() != kSchemaVersion)
    {
        AddError(result, "SCHEMA_VERSION_UNSUPPORTED", "$.schemaVersion", "schemaVersion must be \"1.0\"");
    }
    CollectIgnored(replayFile, {"format", "schemaVersion", "stageId", "party", "rounds", "endFight"}, "$",
                   result.ignoredFields);

    const std::string stageId = replayFile.value("stageId", std::string());
    if (stageId.empty())
    {
        AddError(result, "MISSING_FIELD", "$.stageId", "stageId (string) is required");
    }
    if (const auto it = replayFile.find("party"); it == replayFile.end() || !it->is_array())
    {
        AddError(result, "MISSING_FIELD", "$.party", "party (string array) is required");
    }
    const auto roundsIt = replayFile.find("rounds");
    if (roundsIt == replayFile.end() || !roundsIt->is_array())
    {
        AddError(result, "REPLAY_FORMAT_ERROR", "$.rounds", "rounds must be an array");
    }
    else if (roundsIt->size() > kMaxRounds)
    {
        AddError(result, "LIMIT_EXCEEDED", "$.rounds", "too many rounds (> 64)");
    }
    bool anyFinish = false;
    if (roundsIt != replayFile.end() && roundsIt->is_array())
    {
        for (const Json& roundJson : *roundsIt)
        {
            if (roundJson.is_object() && roundJson.contains("isFinish") && roundJson.at("isFinish").is_boolean() &&
                roundJson.at("isFinish").get<bool>())
            {
                anyFinish = true;
            }
        }
    }
    std::optional<int> endFightResult;
    const auto endFightIt = replayFile.find("endFight");
    if (endFightIt != replayFile.end() && !endFightIt->is_null())
    {
        if (!endFightIt->is_object())
        {
            AddError(result, "INVALID_FIELD", "$.endFight", "endFight must be an object");
        }
        else
        {
            std::int64_t value = 0;
            if (const auto it = endFightIt->find("fightResult"); it != endFightIt->end() && TryInt64(*it, value) &&
                                                                IsValidFightResult(static_cast<int>(value)))
            {
                endFightResult = static_cast<int>(value);
                if (!anyFinish)
                {
                    AddError(result, "RESULT_WITHOUT_FINISH", "$.endFight.fightResult",
                             "endFight requires at least one round with isFinish=true");
                }
            }
            else
            {
                AddError(result, "RESULT_VALUE_INVALID", "$.endFight.fightResult",
                         "endFight.fightResult must be one of 1,0,-1,2");
            }
        }
    }
    // The preview must correspond to the same stage.
    const Json previewStage = battlePreviewMessage.is_object() && battlePreviewMessage.contains("stage") &&
                                      battlePreviewMessage.at("stage").is_object()
                                  ? battlePreviewMessage.at("stage").value("id", std::string())
                                  : std::string();
    if (!stageId.empty() && previewStage != stageId)
    {
        AddError(result, "INVALID_FIELD", "$.stageId", "stageId does not match the battle preview stage");
    }
    if (!result.errors.empty())
    {
        return result;
    }

    BattleRuntime state = BattleRuntimeFromPreview(battlePreviewMessage);
    if (state.entities.empty())
    {
        AddError(result, "INVALID_FIELD", "$.battlePreview", "battle preview contains no frontline entities");
        return result;
    }

    for (std::size_t i = 0; i < roundsIt->size(); ++i)
    {
        ReplayResult roundResult = ApplyRoundPacket(state, (*roundsIt)[i], cardRules, std::nullopt);
        for (ReplayIssue issue : roundResult.skipped)
        {
            issue.path = PrefixRoundPath(i, issue.path);
            result.skipped.push_back(std::move(issue));
        }
        for (std::string field : roundResult.ignoredFields)
        {
            result.ignoredFields.push_back(PrefixRoundPath(i, field));
        }
        for (Json& event : roundResult.events)
        {
            result.events.push_back(std::move(event));
        }
        if (!roundResult.ok)
        {
            for (ReplayIssue issue : roundResult.errors)
            {
                issue.path = PrefixRoundPath(i, issue.path);
                result.errors.push_back(std::move(issue));
            }
            return result;
        }
    }

    if (endFightResult.has_value())
    {
        if (!state.isFinish)
        {
            AddError(result, "RESULT_WITHOUT_FINISH", "$.endFight.fightResult", "battle is not finished");
            return result;
        }
        if (state.fightResult.has_value() && *state.fightResult != *endFightResult)
        {
            AddError(result, "INVALID_FIELD", "$.endFight.fightResult",
                     "endFightResult conflicts with the fightResult carried by the final round packet");
            return result;
        }
        state.fightResult = *endFightResult;
    }

    RenumberEvents(result.events);
    result.ok = true;
    result.state = BattleStateToJson(state);
    if (finalState != nullptr)
    {
        *finalState = state;
    }
    return result;
}

} // namespace re1999::battle
