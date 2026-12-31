#pragma once
#include "re1999/mechanics/registry.hpp"
#include <filesystem>
#include <fstream>
#include <set>

namespace re1999::battle::local
{
struct Extensions
{
    Json entries=Json::array(), errors=Json::array(), disabled=Json::object();
    bool statistics=true;
    void Read(const std::filesystem::path& root)
    {
        namespace fs=std::filesystem;
        std::error_code ec;
        std::set<fs::path> files;
        for (const auto& dir:fs::directory_iterator(root/"extensions",ec))
            if (!dir.is_symlink() && dir.is_directory()) files.insert(dir.path()/"manifest.json");
        *this=Extensions{};
        const std::set<std::string> builtin={"statistics","calculations","debug"};
        for (const auto& file:files)
        {
            try
            {
                if (!fs::is_regular_file(file) || fs::is_symlink(file) || fs::file_size(file)>16384)
                    throw std::runtime_error("manifest");
                std::ifstream stream(file);
                auto row=Json::parse(stream);
                const auto id=row.at("id").get<std::string>();
                const auto enabled=row.at("enabled").get<bool>();
                const auto type=row.at("type").get<std::string>();
                if (id.empty() || id.size()>48 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos ||
                    file.parent_path().filename()!=id || !row.at("enabled").is_boolean() ||
                    type!=((mechanics::Modules::Registered(id) || (id.starts_with("ext_") && row.value("format","")=="shared-rules-v1"))?"mechanic":builtin.contains(id)?"builtin":"observer"))
                    throw std::runtime_error("identity");
                if (type=="observer")
                {
                    if (!row.at("subscribe").is_array() || !row.at("name").is_string())
                        throw std::runtime_error("observer");
                    for (const auto& key:row.at("subscribe"))
                        if (!key.is_string()) throw std::runtime_error("event");
                }
                if (!enabled && type=="mechanic") disabled[id]=true;
                if (id=="statistics") statistics=enabled;
                entries.push_back(row);
            }
            catch (const std::exception&) { errors.push_back(file.parent_path().filename().generic_string()); }
        }
    }
};
}
