#pragma once
#include "interface.hpp"
#include "re1999/package_logic.hpp"

namespace re1999::battle::local::mechanics
{
// One query surface. Native pools remain authoritative for their own counters.
struct Status
{
    static void Validate(const Json& filter,bool required=false) {
        bool specified=false;
        for (auto field:{"tags","anyTags","excludeTags"}) if (filter.contains(field)) {
            const auto& list=filter.at(field);
            if (!list.is_array() || list.empty() || list.size()>32) throw std::runtime_error("INVALID_BUFF_TAGS");
            for (const auto& tag:list) if (!tag.is_string() || !packages::ValidKey(tag.get<std::string>()))
                throw std::runtime_error("INVALID_BUFF_TAG");
            specified=true;
        }
        if (required && !specified && !filter.contains("buffId") && !filter.contains("instance") && !filter.contains("group"))
            throw std::runtime_error("MISSING_BUFF_SELECTOR");
    }
    static void Tag(Json& m,const std::string& tag) {
        auto& tags=m["tags"];
        if (tags.is_null()) tags=Json::array();
        if (std::find(tags.begin(),tags.end(),tag)==tags.end()) tags.push_back(tag);
    }
    static void Describe(Json& m) {
        Tag(m,m.value("negative",false)?"negative":"positive");
        if (m.contains("category")) Tag(m,m.at("category").get<std::string>());
        if (m.value("shield",false)) Tag(m,"shield");
        if (m.contains("poison")) for (auto t:{"poison","dot","genesis"}) Tag(m,t);
    }
    static bool Has(const Json& m,const Json& tag) {
        if (!m.contains("tags")) return false;
        const auto& tags=m.at("tags");
        return std::find(tags.begin(),tags.end(),tag)!=tags.end();
    }
    static bool Match(const Json& m,const Json& f,const std::string& owner) {
        if ((f.value("mine",false) && m.value("source","")!=owner) ||
            (f.contains("source") && f.at("source")!=m.value("source","")) ||
            (f.contains("group") && f.at("group")!=m.value("buffGroup",0)) ||
            (f.contains("buffId") && f.at("buffId")!=m.at("id")) ||
            (f.contains("instance") && f.at("instance")!=m.value("instance",0LL)) ||
            (f.contains("dispellable") && f.at("dispellable")!=m.value("dispellable",true)) ||
            (f.contains("category") && f.at("category")!=m.value("category","")) ||
            m.value("left",0)<f.value("minTurns",0) || m.value("left",0)>f.value("maxTurns",2147483647)) return false;
        if (f.contains("tags")) for (const auto& t:f.at("tags")) if (!Has(m,t)) return false;
        if (f.contains("excludeTags")) for (const auto& t:f.at("excludeTags")) if (Has(m,t)) return false;
        if (f.contains("anyTags")) {
            for (const auto& t:f.at("anyTags")) if (Has(m,t)) return true;
            return false;
        }
        return true;
    }
    static Json View(const World& w,const std::string& target={},const Json& filter=Json::object(),const std::string& owner={}) {
        Json found=Json::array();
        const auto& d=w.mechanics;
        auto add=[&](Json m){
            Describe(m);
            if (Match(m,filter,owner)) found.push_back(std::move(m));
        };
        if (d.contains("timed")) for (const auto& mark:d.at("timed"))
            if (target.empty() || mark.at("target")==target) add(mark);
        for (const auto* key:{"burn","halo","sturdy","ammo"}) if (d.contains(key))
            for (const auto& [to,stock]:d.at(key).items()) {
                if ((!target.empty() && target!=to) || stock.is_null()) continue;
                const std::string kind=key;
                if (kind=="ammo") {
                    for (const auto& [type,item]:stock.items()) {
                        Json m={{"native",kind},{"target",to},{"id",item.value("stateId",Json(0))},{"source",item.value("source","")},
                            {"ammoType",type},{"layers",item.at("amount")},{"tags",Json::array({"ammo"})}};
                        if (packages::ValidKey(type)) Tag(m,"ammo_"+type);
                        if (item.contains("tags")) for (const auto& t:item.at("tags")) Tag(m,t.get<std::string>());
                        add(m);
                    }
                } else if (kind=="sturdy") {
                    if (stock>0) add({{"native",kind},{"id",302},{"target",to},{"layers",stock},{"tags",Json::array({"sturdy","benefit"})}});
                } else if (stock.value("layers",0)>0) {
                    const auto batches=stock.contains("sources")?stock.at("sources"):Json::array({stock});
                    for (auto m:batches) {
                        m.update(Json{{"native",kind},{"id",kind=="burn"?-1:-2},{"target",to},{"negative",true},
                            {"category","ailment"},{"tags",Json::array({kind,"dot","genesis"})}});
                        add(m);
                    }
                }
            }
        return found;
    }
    static int Count(const Json& matches,bool layers) {
        std::int64_t total=0;
        for (const auto& m:matches) total+=layers?m.value("layers",1):1;
        return static_cast<int>(std::min<std::int64_t>(total,2147483647));
    }
};
}
