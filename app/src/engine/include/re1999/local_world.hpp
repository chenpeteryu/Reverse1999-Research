#pragma once

#include <string>
#include <vector>

#include "re1999/battle_session.hpp"
#include "re1999/engine.hpp"

namespace re1999::battle::local
{
struct WorldBuildResult
{
    bool ok = false;
    std::string code;
    std::string message;
    World world;
    // Client card-rule metadata composed from the same content catalog
    // (active/unique/passive skills for both teams), ready for PlanCards.
    CardRuleTable cards;
    Json psychubePanels=Json::object(), psychubePrograms=Json::object();
};

// Compose a complete local battle roster from the formal character/stage
// interfaces. The stage supplies the total roster size (roleNum) and the
// on-field capacities (playerMax/monsterMax); no front-line-only preview is
// reused here. All configured enemy slots are included, and units beyond the
// on-field capacity are emitted as active inList sub entities with position 0.
[[nodiscard]] WorldBuildResult BuildWorldFromContent(const ContentCatalog& content,
                                                     const std::string& stageId,
                                                     const std::vector<std::string>& partyIds, const Json& portrays=Json::object());
}
