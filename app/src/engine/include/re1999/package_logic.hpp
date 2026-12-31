#pragma once
#include "re1999/engine.hpp"

namespace re1999::battle::local::packages
{
bool ValidKey(const std::string& id);
Json LoadProgram(const std::filesystem::path& directory,const Json& spec);
void Materialize(Json& program);
Json Execute(const Json& program,const Json& context,const Json& state);
}
