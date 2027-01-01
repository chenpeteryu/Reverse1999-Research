#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <set>

#include <nlohmann/json.hpp>

namespace re1999
{
using Json = nlohmann::json;

struct Diagnostic
{
    std::string code;
    std::string path;
    std::string message;
};

class Diagnostics
{
public:
    void Add(std::string code, std::string path, std::string message);
    [[nodiscard]] bool Empty() const noexcept;
    [[nodiscard]] const std::vector<Diagnostic>& Items() const noexcept;
    [[nodiscard]] Json ToJson() const;

private:
    std::vector<Diagnostic> items_;
};

struct ResolvedAsset
{
    std::string id;
    std::string type;
    std::string usage;
    std::string packId;
    std::string packVersion;
    std::string origin;
    std::string sourceInterface;
    std::string packRelativeDirectory;
    Json manifestAsset;

    [[nodiscard]] Json ToWebJson() const;
};

class ResourceRegistry
{
public:
    bool Load(const std::filesystem::path& resourcesRoot, Diagnostics& diagnostics);
    // Load art resources carried by one character/stage interface's
    // art.resources object. Paths resolve under resourcesRoot/<root>; root
    // must live under interfaces/ so a new character/stage can never borrow
    // another interface's or an installed official pack's files.
    bool AddInterfaceResources(const Json& resources, const std::filesystem::path& resourcesRoot,
                               const std::string& interfaceId, const std::string& label,
                               Diagnostics& diagnostics);
    [[nodiscard]] const ResolvedAsset* Find(const std::string& id) const;
    [[nodiscard]] const std::map<std::string, ResolvedAsset>& Assets() const noexcept;

private:
    std::map<std::string, ResolvedAsset> assets_;
    std::vector<std::string> interfaceRoots_;
};

struct CharacterSkill
{
    std::int64_t id = 0;
    std::string name;
    std::string group;
    std::string timeline;
    std::int64_t rank = 0;
    std::int64_t skillEffect = 0;
    std::string description;
    std::string presentationAnimation;
    Json raw;
};

struct CharacterDef
{
    std::string id;
    std::string name;
    std::string nameEn;
    std::string team;
    std::int64_t numericId = 0;
    Json stats;
    Json statsEasy;
    std::vector<CharacterSkill> skills;
    std::string battleAssetId;
    std::string portraitAssetId;
    std::string formationAssetId;
    std::string rosterAssetId;
    std::string nativeFacing = "unknown";
    Json animationCatalog = Json::object();
    Json animations;
    std::string battleLogicStatus;
    std::string verification;
    Json definition;
};

struct StageEnemySlot
{
    std::int64_t slot = 0;
    std::int64_t monsterId = 0;
    std::string characterId;
};

struct StageDef
{
    std::string id;
    std::string name;
    std::string nameEn;
    std::int64_t episodeId = 0;
    std::int64_t chapterId = 0;
    std::string chapterName;
    std::string chapterNameEn;
    std::string chapterIndex;
    std::string coverAssetId;
    std::string backgroundAssetId;
    std::int64_t battleId = 0;
    std::int64_t monsterGroupId = 0;
    std::int64_t sceneId = 0;
    std::int64_t sceneLevelId = 0;
    std::string sceneName;
    std::string sceneNameEn;
    std::string sceneResName;
    std::int64_t maxRound = 0;
    std::int64_t playerMax = 0;
    std::int64_t monsterMax = 0;
    std::int64_t roleNum = 0;
    std::int64_t bgmRawId = 0;
    std::int64_t ambientRawId = 0;
    std::int64_t chapterMusicRawId = 0;
    std::string bgmAssetId;
    std::string bgmStatus;
    std::string ambientAssetId;
    std::string ambientStatus;
    std::vector<StageEnemySlot> enemySlots;
    std::string verification;
    Json definition;
};

// Total selectable party size supplied by the stage (roleNum, e.g. 4 for 10805).
// playerMax is only the number of simultaneously deployed slots. Falls back to
// playerMax only for older stage interfaces that predate roleNum.
[[nodiscard]] int MaxPartySize(const StageDef& stage);

struct ContentCatalog
{
    std::map<std::string, CharacterDef> characters;
    std::map<std::string, StageDef> stages;
    Json buffDefinitions=Json::object();
    Json sharedRules=Json::object();
};

using LoadProgress = std::function<void(std::size_t,std::size_t,const std::filesystem::path&)>;

class Engine
{
public:
    bool Load(const std::filesystem::path& appRoot, Diagnostics& diagnostics, LoadProgress progress = {},
              const std::set<std::string>& characterNumbers = {});

    [[nodiscard]] Json BuildCatalogMessage() const;
    [[nodiscard]] Json BuildReplaySetupMessage(
        const std::string& stageId, const std::vector<std::string>& partyIds) const;

    [[nodiscard]] const std::filesystem::path& Root() const noexcept;
    [[nodiscard]] const ResourceRegistry& Resources() const noexcept;
    [[nodiscard]] const ContentCatalog& Content() const noexcept;
    [[nodiscard]] const std::vector<std::string>& Notices() const noexcept;

    [[nodiscard]] static std::filesystem::path FindAppRoot(const std::string& argv0);

private:
    std::filesystem::path root_;
    ResourceRegistry resources_;
    ContentCatalog content_;
    std::vector<std::string> notices_;
};

} // namespace re1999
