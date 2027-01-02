#pragma once
#include "re1999/local_world.hpp"
#include "re1999/package_logic.hpp"
#include <fstream>
#include <cmath>
#include <set>
#include <map>

namespace re1999::battle::local::psychubes {
namespace fs=std::filesystem;
inline double Number(const Json& j,const std::string& key,double limit) {
    const double n=j.value(key,0.0);
    if (!std::isfinite(n) || n<0 || n>limit) throw std::runtime_error("INVALID_PSYCHUBE_VALUE_"+key);
    return n;
}
struct Catalog {
    Json items=Json::object(), programs=Json::object(), errors=Json::array();
    void Add(const fs::path& dir) {
        const auto key=dir.filename().string();
        const auto id="psychube."+key;
        auto path=dir/"psychube.json";
        if (!packages::ValidKey(key) || items.contains(id) || fs::is_symlink(dir) ||
            fs::is_symlink(path) || fs::file_size(path)>65536) throw std::runtime_error("INVALID_PSYCHUBE_PACKAGE");
        std::ifstream in(path);
        auto item=Json::parse(in);
        const auto& base=item.at("base");
        const auto& bonus=item.at("bonus");
        static const std::set<std::string> allowed={"hp","attack","defense","mdefense","crit","critDamage",
            "damage","reduction","spellPower","ritualPower","healing","healingReceived","revive","critResist","critDefense","penetration"};
        if (item.at("id")!=id || item.at("name").get<std::string>().empty() || !base.is_object() ||
            base.size()!=4 || !bonus.is_object() || bonus.size()!=1 || !allowed.contains(bonus.begin().key()))
            throw std::runtime_error("INVALID_PSYCHUBE_SCHEMA");
        for (auto k:{"hp","attack","defense","mdefense"}) {
            if (!base.contains(k)) throw std::runtime_error("MISSING_PSYCHUBE_BASE");
            Number(base,k,10000000);
        }
        Number(bonus,bonus.begin().key(),10);
        item["description"]=item.value("description",std::string{});
        item["color"]="#ffffff";
        item["icon"]=fs::is_regular_file(dir/"icon.png") && !fs::is_symlink(dir/"icon.png") ?
            "/resources/psychubes/"+key+"/icon.png":"";
        if (item.contains("script")) {
            auto program=packages::LoadProgram(dir,item);
            if (program.at("signals").empty() || !fs::is_regular_file(dir/"logic.lua") || fs::is_symlink(dir/"logic.lua"))
                throw std::runtime_error("INVALID_PSYCHUBE_SCRIPT");
            programs[id]=std::move(program);
        }
        items[id]=std::move(item);
    }
    void Load(const fs::path& root) {
        *this=Catalog{};
        std::ifstream old(root/"data"/"psychubes.json");
        if (old) {
            auto data=Json::parse(old,nullptr,false);
            if (data.is_object()) items=std::move(data);
        }
        const auto dir=root/"resources"/"psychubes";
        if (!fs::is_directory(dir)) return;
        for (const auto& entry:fs::directory_iterator(dir)) if (entry.is_directory()) {
            try { Add(entry.path()); }
            catch (const std::exception& e) {
                auto name=entry.path().filename().u8string();
                errors.push_back(std::string(name.begin(),name.end())+" / "+e.what());
            }
        }
    }
    void Equip(WorldBuildResult& built,const ContentCatalog& source,const Json& loadout) const {
        auto& data=built.world.mechanics;
        if (!built.ok || !loadout.is_object() || data.contains("psychubes")) throw std::runtime_error("INVALID_PSYCHUBE_LOADOUT");
        for (auto& u:built.world.battle.entities) {
            if (u.team!="ally" || !loadout.contains(u.characterId)) continue;
            const auto id=loadout.at(u.characterId).get<std::string>();
            if (!items.contains(id)) throw std::runtime_error("UNKNOWN_PSYCHUBE");
            const auto& item=items.at(id);
            const auto& base=item.at("base");
            const auto& bonus=item.at("bonus");
            auto panel=source.characters.at(u.characterId).stats;
            for (auto k:{"hp","attack","defense","mdefense"}) {
                const auto field=std::string_view(k)=="hp"?"maxHp":k;
                const double value=(panel.value(field,0.0)+base.value(k,0.0))*(1+bonus.value(k,0.0));
                panel[field]=value;
            }
            u.currentHp=u.maxHp=static_cast<std::int64_t>(std::floor(panel.at("maxHp").get<double>()));
            panel["maxHp"]=u.maxHp;
            const auto key=bonus.begin().key();
            const double value=bonus.begin().value().get<double>();
            static const std::map<std::string,std::string> rates={{"crit","crit"},{"critDamage","critDmg"},
                {"damage","addDmg"},{"reduction","dropDmg"},{"critResist","recri"},{"critDefense","critDef"},{"revive","revive"}};
            if (rates.contains(key)) {
                const auto& field=rates.at(key);
                panel[field]=panel.value(field,key=="critDamage"?1000.0:0.0)+1000*value;
            } else if (!base.contains(key)) {
                auto& mods=panel["modifiers"];
                if (mods.is_null()) mods=Json::object();
                mods[key]=mods.value(key,0.0)+value;
            }
            const auto& uid=u.entityId;
            data["psychubes"][uid]=id;
            data["psychubeBase"][uid]=base;
            data["psychubeBonus"][uid]=bonus;
            built.psychubePanels[uid]=std::move(panel);
            if (programs.contains(id)) built.psychubePrograms[uid]=programs.at(id);
        }
    }
};
}
