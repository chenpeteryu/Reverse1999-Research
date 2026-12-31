#pragma once
#include "re1999/engine.hpp"
#include <fstream>
#include <mutex>
#include <set>

// One immutable table per running application. No battle state lives here.
namespace re1999::battle::local::traits
{
using Table=std::map<std::string,std::set<int>,std::less<>>;
struct Bindings
{
    Table tags;
    std::map<std::string,std::set<std::string>> excludes;
    Json support=Json::object(),defaults=Json::array(),entry=Json::array();
};
inline const Bindings& Rules(const std::filesystem::path& path={})
{
    static Bindings rules;
    static std::once_flag once;
    if (!path.empty() && std::filesystem::is_regular_file(path))
        std::call_once(once,[&]{
            std::ifstream stream(path);
            auto doc=Json::parse(stream);
            if (doc.at("version")!=1) throw std::runtime_error("bindings version");
            Bindings next;
            for (const auto& [key,ids]:doc.at("tags").items())
            {
                if (!ids.is_array()) throw std::runtime_error(key);
                for (const auto& id:ids)
                {
                    if (!id.is_number_integer() || id<=0 || id>2147483647) throw std::runtime_error(key);
                    next.tags[key].insert(id.get<int>());
                }
            }
            next.support=doc.at("support");
            next.defaults=doc.at("buffDefaults");
            next.entry=doc.at("entry");
            if (!next.support.is_object() || !next.defaults.is_array() || !next.entry.is_array())
                throw std::runtime_error("bindings schema");
            for (const auto* mode:{"blood","glow","eye","inspiration","field","eureka","purification"})
            {
                const auto file=path.parent_path()/mode/"manifest.json";
                if (!std::filesystem::is_regular_file(file)) continue;
                std::ifstream input(file);
                const auto manifest=Json::parse(input);
                for (const auto& denied:manifest.value("excludes",std::vector<std::string>{}))
                {
                    if (denied==mode) throw std::runtime_error("self exclusion");
                    next.excludes[mode].insert(denied);
                }
            }
            rules=std::move(next);
        });
    return rules;
}
inline bool Has(std::string_view tag,std::int64_t id)
{
    const auto& tags=Rules().tags;
    auto it=tags.find(tag);
    return it!=tags.end() && it->second.contains(static_cast<int>(id));
}
inline int Match(std::string_view tag,const std::set<int>& values)
{
    for (int id:values) if (Has(tag,id)) return id;
    return 0;
}
inline int One(std::string_view tag)
{
    const auto& tags=Rules().tags;
    auto it=tags.find(tag);
    return it==tags.end() || it->second.empty() ? 0 : *it->second.begin();
}
}
