#pragma once
#include "re1999/local_world.hpp"
#include <memory>
#include "re1999/combat_math.hpp"
#include "re1999/mechanics/eureka.hpp"

namespace re1999::battle::local
{
[[nodiscard]] int HandLimit(int front, bool reserve);
[[nodiscard]] std::unique_ptr<Rules> CreateStage10805(const WorldBuildResult& built, const ContentCatalog& content);
}
