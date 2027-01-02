#pragma once
#include "resources.hpp"
#include <random>

namespace re1999::battle::local::mechanics
{
struct Armament {
    static void Validate(const Json& r) {
        Status::Validate(r);
        const auto mode=r.value("mode","load");
        if (mode=="clear") return;
        if (mode=="draw") {
            std::set<std::string> types;
            if (!r.at("pool").is_array() || r.at("pool").size()>64) throw std::runtime_error("INVALID_ARSENAL");
            for (const auto& item:r.at("pool")) {
                if (item.value("mode","load")!="load" || !types.insert(item.at("ammoType").get<std::string>()).second)
                    throw std::runtime_error("INVALID_ARSENAL");
                Validate(item);
            }
            if (!r.at("draw").is_number_integer() || r.at("draw")<1 || r.at("draw")>static_cast<int>(types.size()))
                throw std::runtime_error("INVALID_DRAW");
            return;
        }
        const auto match=r.value("match","any");
        if ((match!="any" && match!="spell" && match!="ritual") || (r.contains("protectLast") && !r.at("protectLast").is_boolean()))
            throw std::runtime_error("INVALID_AMMO_POLICY");
        for (const auto* phase:{"ammoStart","ammoEnd"}) if (r.contains(phase)) {
            const auto& list=r.at(phase);
            if (!list.is_array() || list.size()>16) throw std::runtime_error("INVALID_AMMO_EFFECTS");
            for (const auto& effect:list) {
                const auto op=effect.value("op","");
                if ((op!="temporary" && op!="segment" && op!="burn" && op!="grant" && op!="stableGenesis" && op!="heal")
                    || effect.contains("spend") || effect.contains("passive") || effect.contains("cast") ||
                    (std::string(phase)=="ammoEnd" && (op=="temporary" || op=="segment")))
                    throw std::runtime_error("INVALID_AMMO_EFFECT");
            }
        }
        if (r.value("ammoType","").empty() || (mode!="load" && mode!="transfer" && mode!="convert" && mode!="spend")
            || !r.at("amount").is_number_integer() || r.at("amount")<1 || r.at("amount")>1000000
            || (mode=="convert" && (r.value("fromType","").empty() || r.at("fromType")==r.at("ammoType"))))
            throw std::runtime_error("INVALID_AMMO");
    }
    static Json Stock(const World& w,const std::string& id) {
        const auto& d=w.mechanics;
        return d.contains("ammo")?d.at("ammo").value(id,Json::object()):Json::object();
    }
    static int Take(Json& bag,const std::string& key,int count) {
        if (!bag.contains(key)) return 0;
        auto& n=bag.at(key).at("amount");
        const int used=std::min(n.get<int>(),count);
        n=n.get<int>()-used;
        if (n==0) bag.erase(key);
        return used;
    }
    static void Apply(Context ctx,const std::string& source,const std::string& to,const Json& row) {
        auto& w=ctx.world;
        auto& bag=w.mechanics["ammo"][to];
        if (bag.is_null()) bag=Json::object();
        const auto mode=row.value("mode","load");
        if (mode=="draw") {
            auto pool=row.at("pool").get<std::vector<Json>>();
            std::shuffle(pool.begin(),pool.end(),w.random);
            std::stable_partition(pool.begin(),pool.end(),[&](const Json& x){return !bag.contains(x.at("ammoType").get<std::string>());});
            for (int i=0;i<row.at("draw").get<int>();++i) Apply(ctx,source,to,pool.at(i));
            return;
        }
        const auto key=row.value("ammoType","");
        if (mode=="clear") { if (key.empty()) bag.clear(); else bag.erase(key); }
        else if (mode=="spend") Take(bag,key,row.at("amount").get<int>());
        else {
            Json item=row;
            int n=row.at("amount").get<int>();
            if (mode=="transfer") {
                if (source==to) return;
                auto& other=w.mechanics.at("ammo")[source];
                if (other.is_null()) other=Json::object();
                if (!other.contains(key)) return;
                item=other.at(key);
                n=Take(other,key,n);
            } else {
                if (mode=="convert") n=Take(bag,row.at("fromType").get<std::string>(),n);
                item["source"]=source;
            }
            if (!n) return;
            if (bag.contains(key)) n+=bag.at(key).at("amount").get<int>();
            if (n>1000000 || (bag.size()>=64 && !bag.contains(key))) throw std::runtime_error("AMMO_LIMIT");
            item["amount"]=n;
            bag[key]=item;
        }
        ctx.events.push_back({{"type","ammoChanged"},{"actor",source},{"target",to},{"mode",mode},{"types",bag.size()}});
    }
    static Json Fire(Context ctx,const Action& a,const std::vector<std::string>& targets) {
        auto& d=ctx.world.mechanics;
        Json snapshot=Stock(ctx.world,a.actor);
        if (snapshot.empty() || targets.empty()) return Json::object();
        Json shots=Json::object();
        int serial=d.value("shotSerial",0)+1;
        d["shotSerial"]=serial;
        const bool protect=d.contains("circle") && d.at("circle").at("team")==Unit(ctx.world,a.actor).team &&
            d.at("circle").contains("policy") && d.at("circle").at("policy").value("protectLast",false);
        auto& bag=d.at("ammo").at(a.actor);
        for (const auto& [key,rounds]:snapshot.items()) {
            const auto match=rounds.value("match","any");
            if (match!="any" && match!=(a.ultimate?"ritual":"spell")) continue;
            const int used=(protect || rounds.value("protectLast",false)) && rounds.at("amount")==1?0:Take(bag,key,1);
            shots[key]={{"spent",used},{"remaining",rounds.at("amount").get<int>()-used}};
        }
        Json report={{"type","ammoAttack"},{"attackId",serial},{"actor",a.actor},{"skill",a.skill},
            {"primary",a.target.empty()?targets.front():a.target},{"targets",targets},{"stock",snapshot},
            {"types",snapshot.size()},{"shots",shots},{"extra",a.payload.value("extraAction",false)}};
        ctx.events.push_back(report);
        return report;
    }
};
}
