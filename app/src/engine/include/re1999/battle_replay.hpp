#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "re1999/battle_rules.hpp"

namespace re1999::battle
{
// ---------------------------------------------------------------------------
// Battle Round Interface v1 — deterministic authority-event replay.
//
// Implements docs/BATTLE_ROUND_INTERFACE.md (v1.0):
//   RoundPacket (server-equivalent round result) -> BattleState + events.
// The engine NEVER computes damage/AI/outcome formulas. Every number comes
// from the packet; handlers mirror FightCalculateDataMgr.playEffectN /
// processHurtInfo (client 4.0.0 / 170 Lua). Unsupported input is rejected and
// leaves the state untouched (fail-closed, unlike the client's silent returns).
// ---------------------------------------------------------------------------

struct ReplayIssue
{
    std::string code;
    std::string path;
    std::string message;
};

struct PowerInfoState
{
    std::int64_t powerId = 0;
    std::int64_t num = 0;
    std::int64_t max = 0;
};

struct CardHeatValueState
{
    std::int64_t id = 0;
    std::int64_t upperLimit = 0;
    std::int64_t lowerLimit = 0;
    std::int64_t value = 0;
    std::int64_t changeValue = 0;
};

struct ProgressState
{
    std::int64_t id = 0;
    std::int64_t max = 0;
    std::int64_t value = 0;
    std::int64_t showId = 0;
    std::optional<std::int64_t> skillId;
};

struct ItemSkillState
{
    std::int64_t skillId = 0;
    std::int64_t itemId = 0;
    std::int64_t cd = 0;
    std::int64_t count = 0;
};

struct BloodPoolState
{
    std::int64_t value = 0;
    std::int64_t max = 0;
};

struct HeatScaleState
{
    std::int64_t value = 0;
    std::int64_t max = 0;
    std::int64_t crystal = 0;
};

struct EntityRuntime
{
    std::string entityId;
    std::string characterId;
    std::string team; // "ally" / "enemy"
    std::int64_t maxHp = 0;
    std::int64_t currentHp = 0;
    std::int64_t exPoint = 0;
    std::int64_t shieldValue = 0;
    std::int64_t guard = 0;
    std::int64_t career = 0;
    std::int64_t storedExPoint = 0;
    std::vector<std::int64_t> weakCareers;
    std::int64_t exPointType = 0;
    std::int64_t expointMaxAdd = 0;
    std::int64_t exSkillPointChange = 0;
    std::int64_t status = 0; // FightEnum.EntityStatus: 0 Normal / 1 Dying / 2 Dead
    std::int64_t position = 0;
    std::int64_t subCd = 0;
    std::int64_t toughnessValue = 0;
    std::int64_t toughnessPoint = 0;
    std::set<std::int64_t> canUpgradeIds;
    bool dead = false;
    bool isBroken = false;
    bool isSub = false; // 293 originSubList membership projection
    // Membership in one active side list. FightEntityDataMgr keeps removed
    // entities in entityDataDic, so getById still resolves them while list /
    // display iteration no longer includes them (playChangeHero).
    bool inList = true;
    // Original FightEntityDataMgr side list kind for this entry:
    // player / normal / sub / sp / spFight / assistBoss / emitter / vorpalith.
    // Always-rebuilt lists become inactive when absent from a FightData snapshot;
    // optional single-entity lists stay active when the snapshot omits that field.
    std::string listType = "normal";
    // Raw buff dictionary keyed by normalized buff.uid (client FightEntityMO.buffDic).
    std::map<std::string, Json> buffs;
    // FightEntityMO:getSummonedInfo().dataDic, keyed by canonical summoned uid.
    std::map<std::string, Json> summoned;
    // FightEntityMO._powerInfos: map keyed by powerId (FightPowerInfoData {powerId,num,max}).
    std::map<std::int64_t, PowerInfoState> powerInfos;
};

struct BattleRuntime
{
    std::string stageId;
    int round = 1;        // current operate round (next packet's curRound must equal this)
    int fightVersion = 4; // FightModel._version equivalent (only two version branches)
    int fieldVersion = 0; // FightFieldDataMgr.version updated by FightData snapshots
    std::int64_t maxRound = 0;
    // FightModel.roundOffset (effect 318). FightModel:getMaxRound() returns
    // maxRound - roundOffset; unlike maxRoundOffset (field maxRoundOffset).
    std::int64_t roundOffset = 0;
    int curWave = 0;
    std::int64_t battleId = 0;
    int fightActType = 1; // FightEnum.FightActType.Normal
    bool isRecord = false;
    std::int64_t episodeId = 0;
    std::optional<std::string> lastChangeHeroUid;
    std::optional<Json> magicCircle;
    bool isFinish = false;
    std::optional<int> fightResult;
    // Normalized EndDungeonPush projection supplied with the finishing packet.
    // Absent means the authority did not provide settlement data.
    std::optional<Json> endDungeon;
    std::vector<EntityRuntime> entities; // allies (party order) then frontline enemies
    std::vector<CardState> hand;
    std::vector<std::vector<CardState>> redealCardQueue;
    // FightCacheFightDataMgr.cache (FIFO). Transport extension `waveFights[]`
    // normalizes separate FightWavePush messages; actType=5 consumes the front.
    std::vector<Json> waveFightQueue;
    std::int64_t actPoint = 0;
    std::int64_t moveNum = 0;
    std::int64_t extraMoveAct = 0;
    // FightModel.power (roundData.power; also initialized from attacker.power).
    std::int64_t power = 0;
    std::int64_t simplePolarizationLevel = 0;
    std::int64_t maxRoundOffset = 0;
    std::int64_t deckNum = 0;
    // FightModel.forceParallelSkill / FightWorkBFSGSkillStart.BeiFangShaoGeUniqueSkill
    // (effects 161 start, 158 end); not part of FightData snapshots.
    bool forceParallelSkill = false;
    bool bfsgUniqueSkillActive = false;
    std::map<std::int64_t, std::int64_t> indicatorDict;
    std::map<std::int64_t, std::int64_t> enemyIndicatorDict;
    std::map<std::int64_t, std::string> counterDict;
    std::map<std::int64_t, std::int64_t> fightParams;
    // FightFieldDataMgr.exTeamStr indices 1..3 (FightEnum.ExIndexForRouge).
    std::int64_t rougeCoin = 0;
    std::int64_t rougeMagic = 0;
    std::int64_t rougeMagicLimit = 0;
    // FightFieldDataMgr.playerFinisherInfo, replacing the previous value
    // with the incoming proto table (FightDataUtil.coverData semantics).
    std::optional<Json> playerFinisherInfo;
    // FightPaTaDataMgr.currCd (effect 252).
    std::optional<std::int64_t> paTaCurrCd;
    // FightPaTaDataMgr.switchBossSkill normalized state (effect 265).
    std::optional<Json> paTaBossInfo;
    std::int64_t paTaPreUsePower = 0;
    std::int64_t paTaPreCostCd = 0;
    std::int64_t paTaUseCardCount = 0;
    // FightTeamDataMgr[teamType].cardHeat.values keyed by cardHeatValue.id.
    std::map<int, std::map<std::int64_t, CardHeatValueState>> cardHeat;
    // FightTeamDataMgr[team].bloodPool / heatScale; absent team entries keep old values.
    std::map<int, BloodPoolState> bloodPoolByTeam;
    std::map<int, HeatScaleState> heatScaleByTeam;
    // FightTeamDataMgr[team].deviceArea normalized object (effects 372/374/382).
    std::map<int, Json> deviceArea;
    // FightASFDDataMgr.mySideEnergy / enemySideEnergy (effect 275).
    std::int64_t asfdMySideEnergy = 0;
    std::int64_t asfdEnemySideEnergy = 0;
    // FightFieldDataMgr.fightTaskBox.tasks keyed by FightTaskData.taskId.
    std::map<std::int64_t, Json> fightTasks;
    // FightFieldDataMgr.progress / progressMax / progressDic.
    std::int64_t progress = 0;
    std::int64_t progressMax = 0;
    std::map<std::int64_t, ProgressState> progressDict;
    std::int64_t fieldCurRound = 1; // FightFieldDataMgr.curRound projection (effect 212)
    // FightPlayCardDataMgr.enemyAct174PlayCard (effect 273).
    std::vector<Json> act174EnemyCards;
    // FightTeamDataMgr[team].rouge2MusicInfo and Rouge2MusicDataMgr global projection.
    std::map<int, Json> rouge2MusicByTeam;
    std::int64_t rouge2QueueMax = 0;
    std::vector<Json> rouge2ServerMusicNotes;
    // FightASFDDataMgr attackerEmitterInfo/defenderEmitterInfo.energy (optional).
    std::optional<std::int64_t> asfdEmitterMyEnergy;
    std::optional<std::int64_t> asfdEmitterEnemyEnergy;
    // Entity id created by 280 and removed by 287.
    std::map<int, std::string> asfdEmitterEntityId;
    // FightTeamDataMgr[team].itemSkillInfos (preserves array order).
    std::map<int, std::vector<ItemSkillState>> itemSkillInfos;
    // FightFieldDataMgr.customData[Survival].hero2Health (effect 345).
    std::map<std::int64_t, std::int64_t> survivalHeroHealth;
    // FightQTEDataMgr.myQteInfoData/enemyQteInfoData normalized fields.
    std::map<int, Json> qteInfo;
    bool qteEnteredSecondStage = false;
    // FightQTEDataMgr.qteTotal (effect 388); not part of FightData snapshots.
    std::int64_t qteTotal = 0;
    // FightTeamDataMgr[team].clueArea: team -> position -> canonical clue uid -> clue.
    std::map<int, std::map<std::int64_t, std::map<std::string, Json>>> clueArea;
    // FightModel.notifyEntityId / canContractList (effect 241), set by
    // FightWorkNotifyBindContract; not part of FightData snapshots.
    std::optional<Json> notifyContract;
    // FightModel.entitySpAttrMoDict keyed by entity uid. Top-level round
    // heroSpAttributes update the 24 HeroSpAttributeMO fields; empty arrays
    // preserve the previous map.
    std::map<std::string, Json> heroSpAttributes;
    // FightRoundData.skillInfos -> FightModel._clothSkillList/_clothSkillDict.
    // Non-empty arrays replace the list; empty arrays preserve previous entries.
    std::vector<Json> clothSkillInfos;
    // FightCustomData[type]: JSON-decoded for types 1/3/4/5/6/7/8/9/10,
    // raw string for other types (e.g. WeekwalkVer2 type 2).
    std::map<int, Json> customDataByType;
    std::optional<Json> rouge2BuffId2RelicDict;
    std::vector<Json> aiUseCards; // normalized CardInfo JSON; display only
    // FightCalculateDataMgr.buffDict equivalent: canonical buff uid -> owner
    // entityId. Registered by effect 5, removed by effect 6; effect 56 only
    // deletes from entity.buffs (matching the original calculator).
    std::map<std::string, std::string> buffOwners;
    // Shared buff objects referenced by buffDict. While the owner still has a
    // live entry, team-share absorption writes the changed object back to it;
    // effect 56 deletes entity.buffs but leaves this registered copy.
    std::map<std::string, Json> buffDict;
};

struct ReplayResult
{
    bool ok = false;
    std::vector<ReplayIssue> errors;
    std::vector<ReplayIssue> skipped;
    std::vector<std::string> ignoredFields;
    std::vector<Json> events;
    Json state = Json::object(); // BattleState JSON when ok
};

struct EffectSupportInfo
{
    int effectType = 0;
    bool emptyHandler = false; // original playEffectN body is empty (explicit no-op)
    // playEffect / workState / workPresentation / noop
    std::string kind;
};

// Sorted whitelist projection: effectType + whether the original handler is empty.
[[nodiscard]] std::vector<EffectSupportInfo> ListSupportedEffects();

// Read-only card front-end rule projection over BattleState.hand and operate.
// All values are computed by re1999::battle's client-rule functions; this does
// not resolve any authority outcome.
struct UniversalUpgradeRule
{
    int skillId = 0;
    int skillLevel = 0;
    int nextSkillId = 0;
    int playCost = 0;
    int moveCost = 0;
    bool canPlay = false;
    bool canPlayAtEdge = false;
    bool requiresEdge = false;
    bool canMove = false;
    bool universalEligible = false; // still a valid target for U1/U2 by level+next
    std::vector<std::string> targetCandidates; // FightHelper.getTargetLimits for this upgraded skill
};

struct BattleCardRuleEntry
{
    int playCost = 0;
    int moveCost = 0;
    bool canPlay = false;
    bool canPlayAtEdge = false; // CanPlayCard at hand edge, ignoring Blockade position
    bool requiresEdge = false;  // has Blockade enchant: only first/last may be played
    bool canMove = false;
    bool canCombineWithNext = false;
    // For a universal card: 1-based original BattleState.hand indexes of cards
    // it may combine with (CanCombineWithUniversalCard). Empty otherwise.
    std::vector<int> universalTargets;
    int skillLevel = 0;
    int nextSkillId = 0;
    bool universalEligible = false;
    std::vector<std::string> targetCandidates; // FightHelper.getTargetLimits for current skill/owner
    // Rules for the next skill levels of this same card state (upgrade path).
    std::vector<UniversalUpgradeRule> upgrades;
};

struct BattleCardRules
{
    std::int64_t actPoint = 0;
    std::int64_t moveNum = 0;
    std::int64_t extraMoveAct = 0;
    bool allPlayCardsCantUse = false;
    bool isCardOpEnd = false; // no local ops yet: original isCardOpEnd() baseline
    std::vector<BattleCardRuleEntry> hand;
};

// Local validation of serialized RoundRequest.opers against the current
// BattleState, mirroring FightOperationDataMgr/FightCardModel's local hand
// simulation: MoveCard reorders the current hand, PlayCard removes the current
// hand entry at param1, and subsequent ops refer to the resulting indexes.
// Costs use the original client's card-rule functions; no authority result is
// produced. Any error leaves ok=false and reports ReplayIssue entries.
struct CardOperValidation
{
    bool ok = false;
    std::vector<ReplayIssue> errors;
    std::int64_t playCost = 0;      // sum of PlayCard playActCost values
    std::int64_t moveCount = 0;     // all MoveCard operations
    std::int64_t effectiveCost = 0; // playCost + paid MoveCard costs beyond extraMoveAct
    std::vector<std::string> mergeOwners;
    std::vector<Operation> resolved; // current-hand operations, populated only on success
    std::vector<CardState> finalHand; // hand after all local ops and original auto-combine passes
};

// Initial state from Engine::BuildBattlePreviewMessage JSON:
//   entities = party[] + enemies[] where frontlinePreview == true
//   (currentHp = hp, maxHp = maxHp; hand empty; round 1; actPoint/move=0).
[[nodiscard]] BattleRuntime BattleRuntimeFromPreview(const Json& previewMessage);

// BattleState JSON (format "re1999-battle-state", schemaVersion "1.0").
[[nodiscard]] Json BattleStateToJson(const BattleRuntime& state);

// Host/UI projection of client front-end card rules (not authority outcomes).
[[nodiscard]] BattleCardRules EvaluateBattleCardRules(const BattleRuntime& state, const CardRuleTable& cardRules);
[[nodiscard]] Json BattleCardRulesToJson(const BattleCardRules& rules);

// FightHelper.getTargetLimits + FightSkillTargetView selection filters for a
// MySide card skill. Returns active non-sub, non-assistBoss entities on the
// target side in state order, excluding the caster when logicTarget=="3" and
// entities whose normalized buff featureTypes include CantSelect/CantSelectEx.
// A logicTarget=="1" skill carrying behavior 60032 is not modelled and returns
// an empty candidate list (fail-closed).
[[nodiscard]] std::vector<std::string> GetTargetCandidates(const BattleRuntime& state,
                                                            const CardRuleTable& cardRules, int skillId,
                                                            const std::string& fromId);

// Validate wire-format opers (array of {operType,param1,toId?,param2?...}) for
// local legality. MoveCard(1), PlayCard(2) and MoveUniversal(3) are modelled;
// other op types are rejected (fail-closed). extraMoveAct == -1 means unlimited free moves.
[[nodiscard]] CardOperValidation ValidateCardOpers(const BattleRuntime& state, const CardRuleTable& cardRules,
                                                   const Json& opers);

// Validate + apply one RoundPacket (without format envelope allowed). On any
// error the state is left unchanged. `endFightResult` mirrors
// EndFightPush.record.fightResult and is only valid when this packet sets
// isFinish=true (conflicting with packet.fightResult -> INVALID_FIELD).
ReplayResult ApplyRoundPacket(BattleRuntime& state, const Json& roundPacket, const CardRuleTable& cardRules,
                              std::optional<int> endFightResult = std::nullopt);

// Replay a BattleReplay file (format "re1999-battle-replay"):
//   { stageId, party, rounds:[RoundPacket without envelope], endFight?:{fightResult} }
// `battlePreviewMessage` must be the preview for the same stageId/party.
// When `finalState` is non-null it receives the final runtime state on success
// only (untouched on failure).
ReplayResult ReplayBattleFile(const Json& battlePreviewMessage, const Json& replayFile, const CardRuleTable& cardRules,
                              BattleRuntime* finalState = nullptr);

} // namespace re1999::battle
