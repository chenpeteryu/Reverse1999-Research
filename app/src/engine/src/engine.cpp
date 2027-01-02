#include "re1999/engine.hpp"
#include "re1999/package_logic.hpp"
#include "re1999/support.hpp"
#include "re1999/mechanics/buffs.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <system_error>

#ifdef _MSC_VER
#pragma comment(lib, "bcrypt.lib")
#endif

namespace re1999
{
namespace
{
constexpr const char* kCharacterFormat = "re1999-character";
constexpr const char* kStageFormat = "re1999-stage";
constexpr const char* kSchemaVersion = "0.1";

std::optional<Json> ReadJsonFile(const std::filesystem::path& path, Diagnostics& diagnostics,
                                 const std::string& label)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        diagnostics.Add("JSON_READ_FAILED", label, "cannot open file");
        return std::nullopt;
    }
    std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF)
    {
        text.erase(0, 3);
    }
    try
    {
        return Json::parse(text);
    }
    catch (const std::exception& error)
    {
        diagnostics.Add("JSON_PARSE_FAILED", label, error.what());
        return std::nullopt;
    }
}

bool GetString(const Json& object, const char* key, std::string& output)
{
    if (!object.is_object())
    {
        return false;
    }
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string())
    {
        return false;
    }
    output = found->get<std::string>();
    return true;
}

std::string GetStringOr(const Json& object, const char* key, const std::string& fallback = {})
{
    std::string value;
    return GetString(object, key, value) ? value : fallback;
}

std::optional<std::int64_t> GetInt64(const Json& object, const char* key)
{
    if (!object.is_object())
    {
        return std::nullopt;
    }
    const auto found = object.find(key);
    if (found == object.end())
    {
        return std::nullopt;
    }
    if (found->is_number_integer())
    {
        return found->get<std::int64_t>();
    }
    if (found->is_number_unsigned())
    {
        const auto value = found->get<std::uint64_t>();
        if (value <= static_cast<std::uint64_t>(INT64_MAX))
        {
            return static_cast<std::int64_t>(value);
        }
    }
    return std::nullopt;
}

std::int64_t GetInt64Or(const Json& object, const char* key, std::int64_t fallback = 0)
{
    const auto value = GetInt64(object, key);
    return value.has_value() ? *value : fallback;
}

bool IsSafeRelativePath(const std::string& path)
{
    if (path.empty() || path.find('\\') != std::string::npos || path.front() == '/' ||
        path.find(':') != std::string::npos)
    {
        return false;
    }
    std::size_t start = 0;
    while (start <= path.size())
    {
        const std::size_t end = path.find('/', start);
        const std::string part =
            path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part.empty() || part == "." || part == "..")
        {
            return false;
        }
        if (end == std::string::npos)
        {
            break;
        }
        start = end + 1;
    }
    return true;
}

std::string AsciiLower(std::string value)
{
    for (char& ch : value)
    {
        if (ch >= 'A' && ch <= 'Z')
        {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return value;
}

bool InterfaceRootsOverlap(const std::string& left, const std::string& right)
{
    return left == right || left.rfind(right + "/", 0) == 0 || right.rfind(left + "/", 0) == 0;
}

bool IsLowerHex64(const std::string& value)
{
    if (value.size() != 64)
    {
        return false;
    }
    return std::all_of(value.begin(), value.end(), [](const unsigned char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

bool Sha256FileMatches(const std::filesystem::path& path, const std::string& expectedLowerHex)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool matches = false;
    do
    {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        {
            break;
        }
        DWORD objectLength = 0;
        DWORD hashLength = 0;
        DWORD resultLength = 0;
        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectLength),
                              sizeof(objectLength), &resultLength, 0) < 0 ||
            BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLength),
                              sizeof(hashLength), &resultLength, 0) < 0 ||
            hashLength != 32)
        {
            break;
        }
        std::vector<UCHAR> objectBuffer(objectLength);
        if (BCryptCreateHash(algorithm, &hash, objectBuffer.data(), objectLength, nullptr, 0, 0) < 0)
        {
            break;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input)
        {
            break;
        }
        std::vector<char> buffer(64 * 1024);
        bool hashOk = true;
        while (input)
        {
            input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize got = input.gcount();
            if (got > 0 &&
                BCryptHashData(hash, reinterpret_cast<PUCHAR>(buffer.data()), static_cast<ULONG>(got), 0) < 0)
            {
                hashOk = false;
                break;
            }
        }
        if (!hashOk || !input.eof())
        {
            break;
        }
        std::vector<UCHAR> digest(hashLength);
        if (BCryptFinishHash(hash, digest.data(), hashLength, 0) < 0)
        {
            break;
        }
        static constexpr char kHex[] = "0123456789abcdef";
        std::string actual(64, '0');
        for (std::size_t i = 0; i < digest.size(); ++i)
        {
            actual[i * 2] = kHex[(digest[i] >> 4) & 0x0F];
            actual[i * 2 + 1] = kHex[digest[i] & 0x0F];
        }
        matches = actual == expectedLowerHex;
    } while (false);
    if (hash != nullptr)
    {
        BCryptDestroyHash(hash);
    }
    if (algorithm != nullptr)
    {
        BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    return matches;
}

std::string JoinResourcePath(const std::string& base, const std::string& relative)
{
    if (base.empty())
    {
        return relative;
    }
    return base + "/" + relative;
}

bool IsRegularFileInside(const std::filesystem::path& root, const std::string& relative)
{
    if (!IsSafeRelativePath(relative))
    {
        return false;
    }
    std::error_code error;
    const auto candidate = root / std::filesystem::path(relative);
    return std::filesystem::is_regular_file(candidate, error) &&
           !std::filesystem::is_symlink(candidate, error);
}

std::vector<std::filesystem::path> SortedJsonFiles(const std::filesystem::path& directory)
{
    std::vector<std::filesystem::path> files;
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error))
    {
        return files;
    }
    for (const auto& entry : std::filesystem::directory_iterator(directory, error))
    {
        if (error)
        {
            break;
        }
        if (entry.is_regular_file() && entry.path().extension() == ".json")
        {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end(),
              [](const auto& left, const auto& right) { return left.filename() < right.filename(); });
    return files;
}

Json StatsForClient(const Json& stats)
{
    if (!stats.is_object())
    {
        return Json::object();
    }
    Json copy = stats;
    copy.erase("rawTemplate");
    return copy;
}

bool BindVisuals(CharacterDef& c, const Json& art, const ResourceRegistry& registry,
                 Diagnostics& diagnostics, const std::string& label)
{
    auto owned = [&](const std::string& id, const char* type, const char* usage) {
        const auto* asset=registry.Find(id);
        return asset && asset->sourceInterface==c.id && asset->type==type &&
               (!usage || asset->usage==usage);
    };
    c.battleAssetId=GetStringOr(art,"battleAssetId");
    c.portraitAssetId=GetStringOr(art,"portraitAssetId");
    c.formationAssetId=GetStringOr(art,"formationAssetId");
    c.rosterAssetId=GetStringOr(art,"rosterAssetId");
    c.nativeFacing=GetStringOr(art,"nativeFacing","unknown");
    if (!owned(c.battleAssetId,"spine",nullptr) ||
        (!c.portraitAssetId.empty() && !owned(c.portraitAssetId,"image",nullptr)) ||
        (!c.formationAssetId.empty() && !owned(c.formationAssetId,"image","formation")) ||
        (!c.rosterAssetId.empty() && !owned(c.rosterAssetId,"image","roster")) ||
        (c.nativeFacing!="unknown" && c.nativeFacing!="left" && c.nativeFacing!="right"))
    {
        diagnostics.Add("INTERFACE_ART_ASSET_REF",label,"invalid local art reference, usage or nativeFacing");
        return false;
    }
    if (art.contains("animations") && art.at("animations").is_object()) c.animations=art.at("animations");
    for (const auto& skill:c.skills)
    {
        if (skill.raw.contains("presentationEvents"))
        {
            const auto& events = skill.raw.at("presentationEvents");
            const auto valid = [](const Json& event) {
                if (!event.is_object() || !event.contains("params") || !event.at("params").is_array() ||
                    event.at("params").size() > 64) return false;
                for (auto key : {"startMs", "durationMs", "type"})
                    if (!event.contains(key) || !event.at(key).is_number_integer() ||
                        event.at(key) < 0 || event.at(key) > 60000) return false;
                for (const auto& param : event.at("params"))
                    if (!param.is_string() || param.get_ref<const std::string&>().size() > 4096) return false;
                return event.at("type") <= 255 && event.at("startMs").get<int>() + event.at("durationMs").get<int>() <= 60000;
            };
            if (!events.is_array() || events.size() > 512 || !std::all_of(events.begin(),events.end(),valid))
            {
                diagnostics.Add("INVALID_PRESENTATION",label,"invalid skill presentation track");
                return false;
            }
        }
        if (!skill.raw.contains("effectAssets")) continue;
        const auto& effects=skill.raw.at("effectAssets");
        if (!effects.is_array()) { diagnostics.Add("INVALID_EFFECTS",label,"expected effectAssets array"); return false; }
        for (const auto& fx:effects)
        {
            const auto id=GetStringOr(fx,"assetId");
            if (!owned(id,"image",nullptr) && !owned(id,"vfx","skill"))
            {
                diagnostics.Add("INVALID_EFFECTS",label,"expected local image or skill vfx: "+id);
                return false;
            }
        }
    }
    if (art.contains("animationCatalog"))
    {
        c.animationCatalog=art.at("animationCatalog");
        if (!c.animationCatalog.contains(c.battleAssetId) ||
            !c.animationCatalog.at(c.battleAssetId).contains("animations") ||
            !c.animationCatalog.at(c.battleAssetId).at("animations").is_array())
        {
            diagnostics.Add("INTERFACE_ART_INVALID",label,"missing battle animation catalog");
            return false;
        }
        std::set<std::string> names;
        for (const auto& anim:c.animationCatalog.at(c.battleAssetId).at("animations"))
            names.insert(GetStringOr(anim,"name"));
        for (auto& skill:c.skills)
        {
            if (skill.presentationAnimation.empty() && c.animations.is_object())
            {
                const auto field=skill.group=="active_1" ? "skill1" : skill.group=="active_2" ? "skill2" :
                    skill.group=="unique" ? "unique" : "";
                if (*field) skill.presentationAnimation=GetStringOr(c.animations,field);
            }
            if (!names.contains(skill.presentationAnimation)) skill.presentationAnimation.clear();
        }
    }
    return true;
}

// One definition per package. Do not scan arbitrary metadata under files/.
// Runtime fragments can supply visuals only. Never merge arbitrary gameplay fields.
bool AttachEffects(const std::filesystem::path& file, Json& character, Diagnostics& diagnostics)
{
    if (file.filename()!="definition.json" || !character.is_object() ||
        GetStringOr(character,"format")!=kCharacterFormat) return true;
    const auto path=file.parent_path()/"runtime.fragment.json";
    if (!std::filesystem::exists(path)) return true;
    const auto label=path.generic_string();
    try
    {
        if (std::filesystem::is_symlink(path) || !std::filesystem::is_regular_file(path))
            throw std::runtime_error("expected a local fragment file");
        const auto fragment=ReadJsonFile(path,diagnostics,label);
        if (!fragment) return false;
        auto& art=character.at("art").at("resources");
        const auto& src=fragment->at("art").at("resources");
        if (fragment->at("interfaceId")!=character.at("id") || src.at("root")!=art.at("root") ||
            !src.at("assets").is_array() || !src.at("files").is_array() || !fragment->at("skills").is_array())
            throw std::runtime_error("invalid fragment identity, root or arrays");
        std::set<std::string> ids;
        for (const auto& asset:src.at("assets"))
        {
            const auto id=asset.at("id").get<std::string>();
            if (asset.at("type")!="vfx" || asset.at("usage")!="skill" || !ids.insert(id).second)
                throw std::runtime_error("expected unique skill VFX assets");
            art.at("assets").push_back(asset);
        }
        for (const auto& entry:src.at("files"))
        {
            if (!entry.at("path").get<std::string>().starts_with("files/vfx/"))
                throw std::runtime_error("expected files/vfx/ path");
            art.at("files").push_back(entry);
        }
        std::set<std::int64_t> bound;
        for (const auto& row:fragment->at("skills"))
        {
            const auto id=GetInt64Or(row,"id");
            auto& skills=character.at("skills");
            auto it=std::find_if(skills.begin(),skills.end(),[&](const Json& s){return GetInt64Or(s,"id")==id;});
            if (it==skills.end() || !bound.insert(id).second || !row.at("effectAssets").is_array())
                throw std::runtime_error("unknown or duplicate skill: "+std::to_string(id));
            for (const auto& fx:row.at("effectAssets"))
            {
                const auto anchor=GetStringOr(fx,"anchor");
                const auto trigger=GetStringOr(fx,"trigger");
                if (!ids.contains(fx.at("assetId").get<std::string>()) ||
                    (anchor!="target" && anchor!="caster" && anchor!="center") ||
                    (trigger!="hit" && trigger!="cast" && trigger!="afterCast") ||
                    (fx.contains("flightMs") && (anchor!="target" || GetInt64Or(fx,"flightMs")<=0)))
                    throw std::runtime_error("invalid effect binding: "+std::to_string(id));
                (*it)["effectAssets"].push_back(fx);
            }
            if (row.contains("presentationEvents")) (*it)["presentationEvents"]=row.at("presentationEvents");
        }
        return true;
    }
    catch (const std::exception& ex)
    {
        diagnostics.Add("INVALID_VFX_FRAGMENT",label,ex.what());
        return false;
    }
}

struct InterfaceFiles
{
    using Paths=std::vector<std::filesystem::path>;
    Paths actors, stages, extensions;

    InterfaceFiles(const std::filesystem::path& app, Diagnostics& diagnostics, const std::set<std::string>& selected)
        : actors(SortedJsonFiles(app/"data/characters")), stages(SortedJsonFiles(app/"data/stages")),
          extensions(SortedJsonFiles(app/"data/addons"))
    {
        const auto root=app/"resources/interfaces";
        for (const std::string category:{"characters","enemies","stages"})
        {
            std::error_code error;
            const auto dir=root/category;
            if (!std::filesystem::is_directory(dir,error)) continue;
            Paths packages;
            for (const auto& item:std::filesystem::directory_iterator(dir,error))
            {
                // Filter by canonical package number before opening any manifest or effect files.
                if (category=="characters" && !selected.empty())
                {
                    const auto name=item.path().filename().generic_string();
                    if (!name.starts_with("character_") || !selected.contains(name.substr(10))) continue;
                }
                const auto file=item.path()/"definition.json";
                if (item.is_directory() && !item.is_symlink() && std::filesystem::is_regular_file(file) &&
                    !std::filesystem::is_symlink(file)) packages.push_back(file);
            }
            std::sort(packages.begin(),packages.end());
            for (const auto& file:packages)
            {
                const auto label=file.lexically_relative(app).generic_string();
                const auto doc=ReadJsonFile(file,diagnostics,label);
                if (!doc) continue;
                const auto format=GetStringOr(*doc,"format");
                const bool simple=format=="local-v1";
                const auto kind=GetStringOr(*doc,simple?"kind":"team");
                const auto number=GetInt64Or(*doc,simple?"number":"numericId");
                auto folder=GetStringOr(*doc,"id");
                bool valid=category=="stages" && folder.starts_with("stage.") &&
                    (simple ? kind=="stage" : format==kStageFormat);
                if (valid) folder.replace(5,1,"_");
                else
                {
                    valid=(simple || format==kCharacterFormat) && number>0 &&
                        ((category=="characters" && kind=="ally") || (category=="enemies" && kind=="enemy"));
                    folder=(category=="characters"?"character_":"enemy_")+std::to_string(number);
                }
                if (!valid || file.parent_path().filename()!=folder)
                {
                    diagnostics.Add("INTERFACE_ID",label,"package category or folder does not match definition");
                    continue;
                }
                if (doc->contains("art") && doc->at("art").contains("resources") &&
                    GetStringOr(doc->at("art").at("resources"),"root")!="interfaces/"+category+"/"+folder)
                {
                    diagnostics.Add("INTERFACE_ROOT",label,"art.resources.root must point to its own package");
                    continue;
                }
                if (simple || category=="characters") extensions.push_back(file);
                else if (category=="stages") stages.push_back(file);
                else actors.push_back(file);
            }
        }
    }
};

// Resolve stage references after all actors have loaded.
// Only sibling branches of the same rank and cost may replace a dealt card.
void BindVariants(CharacterDef& character,const Json& definition)
{
    std::map<int,std::vector<int>> options;
    for (const auto& row:definition.at("skills"))
    {
        if (GetStringOr(row,"group")!="alternate") continue;
        const auto origin=GetStringOr(row,"origin");
        if (!origin.starts_with("core_group:")) continue;
        const auto boundary=origin.find(":branch:");
        if (boundary==std::string::npos) continue;
        const auto group="active_"+origin.substr(11,boundary-11);
        for (const auto& card:character.skills)
            if (card.group==group && card.rank==GetInt64Or(row,"rank"))
                options[static_cast<int>(card.id)].push_back(static_cast<int>(GetInt64Or(row,"id")));
    }
    for (auto& card:character.skills)
    {
        const auto key=std::to_string(card.id);
        if (definition.contains("showTotal")) {
            const auto& flags=definition.at("showTotal");
            if (!flags.is_object()) throw std::runtime_error("INVALID_SHOW_TOTAL_MAP");
            if (flags.contains(key)) card.raw["showTotal"]=flags.at(key);
        }
        if (card.raw.contains("showTotal") && !card.raw.at("showTotal").is_boolean())
            throw std::runtime_error("INVALID_SHOW_TOTAL_"+key);
        if (definition.contains("targeting") && !definition.at("targeting").is_object())
            throw std::runtime_error("INVALID_TARGETING");
        if (definition.contains("targeting") && definition.at("targeting").contains(key)) {
            const auto& policy=definition.at("targeting").at(key);
            const auto mode=policy.at("mode").get<std::string>();
            if (mode!="ally" && mode!="allyAll" && mode!="self" && mode!="single" && mode!="group" && mode!="all" && mode!="bounce")
                throw std::runtime_error("INVALID_TARGET_MODE");
            if (mode=="group" || mode=="bounce") {
                if (!policy.at("count").is_number_integer() || policy.at("count")<1 || policy.at("count")>64)
                    throw std::runtime_error("INVALID_TARGET_COUNT");
            }
            card.raw["targeting"]=policy;
            card.raw["selectAlly"]=mode=="ally";
            const bool friendly=mode=="ally" || mode=="allyAll" || mode=="self";
            if (friendly && card.raw.at("effect").value("damageRate",0)>0)
                throw std::runtime_error("ALLY_TARGET_WITH_DIRECT_ATTACK");
            for (auto& raw:character.definition.at("skills")) if (raw.at("id")==card.id) {
                raw["effect"]["targetLimit"]=friendly?2:1;
                raw["effect"]["logicTarget"]="1";
            }
        }
        if (definition.contains("variants") && definition.at("variants").contains(key))
            options[static_cast<int>(card.id)]=definition.at("variants").at(key).get<std::vector<int>>();
    }
    for (const auto& [id,list]:options)
    {
        auto find=[&](int wanted)->CharacterSkill& {
            for (auto& card:character.skills) if (card.id==wanted) return card;
            throw std::runtime_error("unknown skill variant");
        };
        auto& parent=find(id);
        std::set<int> seen;
        for (int branch:list)
        {
            const auto& child=find(branch);
            if (id==branch || options.contains(branch) || !seen.insert(branch).second ||
                parent.rank!=child.rank || parent.raw.at("isBigSkill")!=child.raw.at("isBigSkill") ||
                parent.raw.at("bigSkillPoint")!=child.raw.at("bigSkillPoint"))
                throw std::runtime_error("invalid skill variant");
        }
        parent.raw["variants"]=list;
        if (!list.empty()) parent.description="【选择分支】"+parent.name;
        for (auto& skill:character.definition.at("skills"))
            if (skill.at("id")==id) skill["variants"]=list;
    }
}

void AttachRules(const std::filesystem::path& file,Json& definition,Diagnostics& diagnostics,const std::string& label)
{
    definition.erase("program");
    const auto sidecar=file.parent_path()/"mechanics.json";
    if (file.filename()=="definition.json" && std::filesystem::is_regular_file(sidecar))
    {
        auto config=ReadJsonFile(sidecar,diagnostics,label+"/mechanics.json");
        if (!config || config->at("format")!="battle-rules-v1" || !config->at("rules").is_array())
            throw std::runtime_error("invalid mechanics.json");
        definition["battleRules"]=config->at("rules");
        if (config->contains("script"))
            definition["program"]=battle::local::packages::LoadProgram(file.parent_path(),*config);
        if (config->contains("gauge")) definition["gauge"]=config->at("gauge");
        if (config->contains("targeting")) definition["targeting"]=config->at("targeting");
        if (config->contains("showTotal")) definition["showTotal"]=config->at("showTotal");
        if (config->contains("variants")) definition["variants"]=config->at("variants");
    }
}

void LoadAddons(const std::filesystem::path& dir, const InterfaceFiles::Paths& paths, ContentCatalog& catalog, ResourceRegistry& registry, Diagnostics& diagnostics,
                const std::function<void(const std::filesystem::path&)>& report)
{
    battle::local::mechanics::BuffTable buffs;
    for (const auto* file:{"buffs.json","buffs.custom.json"})
    {
        const auto path=dir.parent_path()/"modifiers"/file;
        if (std::filesystem::is_regular_file(path))
            if (const auto table=ReadJsonFile(path,diagnostics,std::string("data/modifiers/")+file))
                buffs.Merge(*table);
    }
    std::set<int> used;
    for (const auto& [key, c] : catalog.characters)
        for (const auto& skill : c.skills) used.insert(static_cast<int>(skill.id));
    std::vector<std::pair<std::string, Json>> stages;
    for (const auto& file : paths)
    {
        report(file);
        const auto label=file.lexically_relative(dir.parent_path().parent_path()).generic_string();
        auto doc = ReadJsonFile(file, diagnostics, label);
        if (!doc || !AttachEffects(file,*doc,diagnostics)) continue;
        try
        {
            AttachRules(file,*doc,diagnostics,label);
            const auto& d = *doc;
            if (d.at("format") == "re1999-character")
            {
                CharacterDef c;
                c.numericId = GetInt64Or(d,"numericId");
                c.id = GetStringOr(d,"id");
                c.name = d.at("name").get<std::string>();
                c.nameEn = GetStringOr(d,"nameEn");
                c.team = "ally";
                if (d.at("team")!="ally" || d.at("schemaVersion")!="0.1" || !c.id.starts_with("character.") || c.id.size()<=10 || c.id.find_first_not_of("0123456789",10)!=std::string::npos ||
                    c.numericId<=0 || catalog.characters.contains(c.id) ||
                    std::any_of(catalog.characters.begin(),catalog.characters.end(),[&](const auto& item){
                        return item.second.team=="ally" && item.second.numericId==c.numericId; }))
                    throw std::runtime_error("invalid or duplicate character id or package number");
                c.stats = d.at("stats");
                // Client rows use cumulative levels. A short table ends at that unit's own cap.
                if (d.contains("levelTable") && d.at("levelTable").is_array() && !d.at("levelTable").empty())
                {
                    const auto& table=d.at("levelTable");
                    const auto& top=*std::max_element(table.begin(),table.end(),[](const Json& a,const Json& b) {
                        return a.at("level").get<int>()<b.at("level").get<int>();
                    });
                    c.stats.update(top);
                }
                for (auto key : {"maxHp","attack","defense","mdefense"})
                    if (GetInt64Or(c.stats,key,-1)<0 || GetInt64Or(c.stats,"maxHp")<=0) throw std::runtime_error("invalid stats");
                c.definition = {{"id",c.id},{"identity",d.at("identity")},{"skills",Json::array()}};
                const int cap=c.stats.value("level",0);
                if (cap==180 || cap==120)
                    c.definition["identity"]["rank"]=cap==180 ? 4 : 3;
                c.definition["statProfileSelection"]={{"defaultLevel",cap},
                    {"notes",cap==180?"洞悉三 · 60 级（满级）":cap==120?"洞悉二 · 50 级（满级）":"使用角色包最高可用面板"}};
                const auto point=d.at("identity").at("uniqueSkillPoint");
                const auto spec=point.get<std::string>();
                const bool gauge=spec.size()>=3 && spec.size()<=7 && spec[1]=='#' &&
                    spec[0]>='0' && spec[0]<='9' && spec.find_first_not_of("0123456789",2)==std::string::npos &&
                    std::stoi(spec.substr(2))>0;
                bool eligible = gauge &&
                    d.at("identity").value("isOnline","1")=="1";
                c.definition["passives"]=Json::array();
                if (d.contains("program")) c.definition["program"]=d.at("program");
                if (d.contains("gauge")) c.definition["gauge"]=d.at("gauge");
                c.definition["battleRules"]=d.value("battleRules",Json::array());

                std::set<std::string> groups;
                std::set<int> ids;
                std::set<std::int64_t> successors;
                for (const auto& src:d.at("skills"))
                    if (GetStringOr(src,"group").starts_with("active_"))
                        successors.insert(GetInt64Or(src,"nextSkillId"));
                for (const auto& src : d.at("skills"))
                {
                    CharacterSkill skill;
                    skill.group=src.at("group").get<std::string>();
                    if (skill.group=="passive") c.definition["passives"].push_back(GetInt64Or(src,"id"));
                    if (!skill.group.starts_with("active_") && skill.group!="unique" && !skill.group.starts_with("unique_") && skill.group!="alternate") continue;
                    skill.id=GetInt64Or(src,"id");
                    skill.rank=GetInt64Or(src,"rank");
                    skill.name=GetStringOr(src,"name");
                    skill.timeline=GetStringOr(src,"timeline");
                    skill.description=GetStringOr(src,"description");
                    skill.presentationAnimation=GetStringOr(src,"presentationAnimation");
                    skill.skillEffect=GetInt64Or(src,"skillEffect");
                    const auto& effect=src.at("effect");
                    const auto target=GetStringOr(effect,"logicTarget");
                    const auto type=effect.value("damageType",std::string{});
                    const auto family=d.at("identity").value("dmgType",0);
                    const bool mental=type.empty()?family==2:type=="mental";
                    const bool physical=type.empty()?family==1:type=="reality";
                    const bool hit=GetInt64Or(effect,"targetLimit")==1 && GetInt64Or(effect,"damageRate")>0 &&
                        (target=="1" || target=="201" || target=="202") && mental!=physical;
                    const auto support = battle::local::SupportFor(skill.id);
                    const bool selectFriend=GetInt64Or(effect,"targetLimit")==2 && target=="1";
                    auto calls=buffs.Bind(effect,skill.id,hit);
                    const auto& rules=c.definition.at("battleRules");
                    const bool configured=std::any_of(rules.begin(),rules.end(),[&](const Json& rule) {
                        return rule.value("skill",std::int64_t{0})==skill.id;
                    });
                    if (selectFriend && !configured && calls.empty() && !d.contains("program")) {
                        auto direct=effect;
                        direct["numericBuffs"]=true;
                        calls=buffs.Bind(direct,skill.id,false);
                    }
                    const bool extra = configured || !calls.empty() || support.target != battle::local::Support::None;
                    // Direct field placement can occupy any behavior slot. Conditional
                    // providers and multi-argument behaviors remain package-owned.
                    int circle=0;
                    for (int slot=1;slot<=18 && skill.group!="passive";++slot) {
                        const auto suffix=std::to_string(slot);
                        const auto field=GetStringOr(effect,("behavior"+suffix).c_str());
                        if (!field.starts_with("50019#")) continue;
                        const auto when=GetStringOr(effect,("condition"+suffix).c_str());
                        if ((when!="208" && when!="210") || GetStringOr(effect,("behaviorTarget"+suffix).c_str())!="103") continue;
                        const auto number=field.substr(6);
                        if (number.empty() || number.size()>10 || (number.size()==10 && number>"2147483647") ||
                            number.find_first_not_of("0123456789")!=std::string::npos) continue;
                        circle=std::stoi(number);
                        if (circle>0) break;
                    }

                    if (skill.id<=0 || skill.id>2000000000 || !ids.insert(static_cast<int>(skill.id)).second)
                        throw std::runtime_error("invalid skill id");
                    const bool drawRoot=skill.group.starts_with("active_") &&
                        (skill.rank==1 || (skill.rank==0 && !successors.contains(skill.id)));
                    if (drawRoot) groups.insert(skill.group);
                    skill.raw={{"id",skill.id},{"rank",skill.rank},{"group",skill.group},{"drawRoot",drawRoot},
                        {"isBigSkill",skill.group=="unique" || skill.group.starts_with("unique_")},{"nextSkillId",GetInt64Or(src,"nextSkillId")},
                        {"bigSkillPoint",GetInt64Or(src,"bigSkillPoint")},
                        {"effect",{{"effectTag",GetInt64Or(effect,"effectTag")},{"damageRate",hit ? GetInt64Or(effect,"damageRate") : 0},
                            {"targetLimit",GetInt64Or(effect,"targetLimit")},{"logicTarget",target},
                            {"damageType",mental ? "mental" : "reality"}}}};
                    if (src.contains("showTotal")) skill.raw["showTotal"]=src.at("showTotal");
                    if (src.contains("presentationEvents")) skill.raw["presentationEvents"]=src.at("presentationEvents");
                    if (src.contains("effectAssets")) skill.raw["effectAssets"]=src.at("effectAssets");
                    if (!calls.empty())
                    {
                        skill.raw["numericBuffs"]=calls;
                        for (const auto& call:calls)
                            if (!hit && call.at("targetCode")=="0") skill.raw["selectAlly"]=true;
                    }
                    if (selectFriend) skill.raw["selectAlly"]=true;
                    skill.raw["circle"]=circle;
                    skill.description=(circle ? "【术阵·部分效果】" : extra ? "【部分效果】" : hit ? "【仅直伤】" : "【效果未实现】")+skill.description;
                    c.skills.push_back(skill);
                    c.definition["skills"].push_back(skill.raw);
                }
                BindVariants(c,d);
                eligible=eligible && !groups.empty();
                if (eligible)
                {
                    for (int id : ids) if (used.contains(id)) throw std::runtime_error("duplicate skill id");
                    used.insert(ids.begin(),ids.end());
                }
                else c.definition["skills"]=Json::array();
                if (d.contains("art") && d.at("art").contains("resources"))
                {
                    const auto& art=d.at("art");
                    if (!registry.AddInterfaceResources(art.at("resources"),dir.parent_path().parent_path()/"resources",
                                                       c.id,label,diagnostics) ||
                        !BindVisuals(c,art,registry,diagnostics,label)) continue;
                }
                c.battleLogicStatus=eligible ? "partial" : "catalog-only";
                catalog.characters.emplace(c.id,std::move(c));
                continue;
            }
            if (d.at("format") != "local-v1") throw std::runtime_error("expected local-v1");
            if (d.at("kind") == "stage") { stages.emplace_back(label, d); continue; }
            CharacterDef c;
            c.team = d.at("kind").get<std::string>();
            c.name = d.at("name").get<std::string>();
            const auto number = GetInt64Or(d, "number");
            if ((c.team != "ally" && c.team != "enemy") || c.name.empty() || number < 1 || number > 99999999)
                throw std::runtime_error("invalid kind/name/number");
            c.numericId = number;
            c.id = (c.team == "ally" ? "character." : "enemy.") + std::to_string(number);
            if (catalog.characters.contains(c.id)) throw std::runtime_error("duplicate " + c.id);
            c.stats = d.at("stats");
            for (auto field : {"maxHp","attack","defense","mdefense"})
            {
                auto n = GetInt64Or(c.stats, field, -1);
                if (n < 0 || n > (std::string(field)=="maxHp" ? 10000000000LL : 100000000LL) || (n == 0 && std::string(field)=="maxHp"))
                    throw std::runtime_error(std::string("invalid stats.") + field);
            }
            const auto base = GetInt64Or(d,"skillBase");
            const auto& groups = d.at("skills");
            if (!groups.is_array() || groups.empty() || groups.size()>64 || base<1 || base>2000000000)
                throw std::runtime_error("expected skillBase and 1..64 skill groups");
            if (d.contains("ai") && (c.team!="enemy" || d.at("ai")!="random-basic"))
                throw std::runtime_error("expected enemy ai random-basic");
            c.definition = d;
            c.definition["skills"] = Json::array();
            const auto limit=GetInt64Or(d,"moxieLimit",5);
            if (limit<1 || limit>1000) throw std::runtime_error("invalid moxieLimit");
            int index=0, activeCount=0, ritualCount=0;
            for (const auto& g:groups)
            {
                const auto& rates=g.at("rates");
                const bool big=g.value("ultimate",rates.size()==1);
                const auto point=GetInt64Or(g,"bigSkillPoint",big?limit:0);
                if ((big && (point<1 || point>limit)) || (!big && point!=0))
                    throw std::runtime_error("invalid ritual cost");
                const int ranks=big?1:3;
                if (!rates.is_array() || rates.size()!=static_cast<std::size_t>(ranks))
                    throw std::runtime_error("expected three ordinary ranks or one ritual");
                const int n=big ? ++ritualCount : ++activeCount;
                for (int rank=1;rank<=ranks;++rank)
                {
                    CharacterSkill skill;
                    skill.id = base+index++;
                    if (used.contains(static_cast<int>(skill.id))) throw std::runtime_error("duplicate skill id");
                    skill.name = g.at("name").get<std::string>();
                    skill.rank = rank;
                    skill.group = big ? (n==1?"unique":"unique_"+std::to_string(n)) : "active_"+std::to_string(n);
                    const auto type = g.at("type").get<std::string>();
                    if (skill.name.empty() || (type!="mental" && type!="reality") || !rates.is_array() ||
                        !rates.at(rank-1).is_number_integer())
                        throw std::runtime_error("invalid skill name/type/rates");
                    const auto rate = rates.at(rank-1).get<std::int64_t>();
                    if (rate<=0 || rate>100000) throw std::runtime_error("invalid skill multiplier");
                    skill.description = type + " x " + std::to_string(rate/1000.0);
                    skill.raw = {{"id",skill.id},{"rank",skill.rank},{"name",skill.name},{"group",skill.group},
                        {"isBigSkill",big},{"bigSkillPoint",point},{"nextSkillId",rank<ranks ? skill.id+1 : 0},
                        {"effect",{{"targetLimit",1},{"logicTarget","1"},{"damageRate",rate},{"damageType",type}}}};
                    c.definition["skills"].push_back(skill.raw);
                    c.skills.push_back(skill);
                }
            }
            BindVariants(c,d);
            if (!activeCount) throw std::runtime_error("missing ordinary skill");
            if (d.contains("artFrom"))
            {
                const auto& source = catalog.characters.at(d.at("artFrom").get<std::string>());
                if (source.definition.contains("skillBase")) throw std::runtime_error("artFrom requires installed art");
                c.battleAssetId = source.battleAssetId;
                c.portraitAssetId = source.portraitAssetId;
                c.animations = source.animations;
            }
            c.battleLogicStatus = "local-v1";
            for (const auto& skill : c.skills) used.insert(static_cast<int>(skill.id));
            catalog.characters.emplace(c.id,std::move(c));
        }
        catch (const std::exception& e) { diagnostics.Add("ADDON_UNIT", label, e.what()); }
    }
    for (const auto& [label,d] : stages)
    {
        try
        {
            StageDef stage;
            stage.id = d.at("id").get<std::string>();
            stage.name = d.at("name").get<std::string>();
            stage.playerMax = GetInt64Or(d,"playerMax");
            stage.roleNum = GetInt64Or(d,"roleNum",stage.playerMax);
            stage.monsterMax = GetInt64Or(d,"monsterMax");
            stage.maxRound = GetInt64Or(d,"maxRound");
            const auto& enemies = d.at("enemies");
            if (!stage.id.starts_with("stage.") || stage.id.size()<=6 || catalog.stages.contains(stage.id) ||
                stage.name.empty() || stage.playerMax<1 || stage.playerMax>5 ||
                !(stage.roleNum==stage.playerMax || (stage.playerMax==3 && stage.roleNum==4)) ||
                stage.monsterMax<1 || stage.monsterMax>4 || stage.maxRound<1 || stage.maxRound>999 ||
                !enemies.is_array() || enemies.empty() || enemies.size()>64)
                throw std::runtime_error("invalid stage id, limits or enemies");
            for (const auto& id : enemies)
            {
                auto key = id.get<std::string>();
                const auto found = catalog.characters.find(key);
                if (found==catalog.characters.end() || found->second.team!="enemy")
                    throw std::runtime_error("invalid enemy " + key);
                stage.enemySlots.push_back({static_cast<std::int64_t>(stage.enemySlots.size()+1),found->second.numericId,key});
            }
            stage.definition = d;
            catalog.stages.emplace(stage.id,std::move(stage));
        }
        catch (const std::exception& e) { diagnostics.Add("ADDON_STAGE", label, e.what()); }
    }
}
} // namespace

void Diagnostics::Add(std::string code, std::string path, std::string message)
{
    items_.push_back(Diagnostic{std::move(code), std::move(path), std::move(message)});
}

bool Diagnostics::Empty() const noexcept
{
    return items_.empty();
}

const std::vector<Diagnostic>& Diagnostics::Items() const noexcept
{
    return items_;
}

Json Diagnostics::ToJson() const
{
    Json result = Json::array();
    for (const auto& item : items_)
    {
        result.push_back({{"code", item.code}, {"path", item.path}, {"message", item.message}});
    }
    return result;
}

Json ResolvedAsset::ToWebJson() const
{
    Json result = {
        {"id", id},
        {"type", type},
        {"usage", usage},
        {"packId", packId},
        {"packVersion", packVersion},
        {"origin", origin},
    };
    if (type == "spine")
    {
        result["skeleton"] = JoinResourcePath(packRelativeDirectory, manifestAsset.value("skeleton", ""));
        result["skeletonFormat"] = manifestAsset.value("skeletonFormat", "binary");
        result["spineVersion"] = manifestAsset.value("spineVersion", "");
        result["atlas"] = JoinResourcePath(packRelativeDirectory, manifestAsset.value("atlas", ""));
        Json pages = Json::object();
        if (const auto found = manifestAsset.find("pages"); found != manifestAsset.end() && found->is_object())
        {
            for (const auto& item : found->items())
            {
                if (item.value().is_string())
                {
                    pages[item.key()] =
                        JoinResourcePath(packRelativeDirectory, item.value().get<std::string>());
                }
            }
        }
        result["pages"] = std::move(pages);
    }
    else if (type == "image")
    {
        result["path"] = JoinResourcePath(packRelativeDirectory, manifestAsset.value("path", ""));
    }
    if (type=="vfx")
    {
        for (const auto key:{"fps","frameCount","durationMs","loop","blend","anchor","layers","kind"})
            if (manifestAsset.contains(key)) result[key]=manifestAsset.at(key);
        for (auto& layer:result.at("layers"))
            for (auto& frame:layer.at("frames"))
                frame=JoinResourcePath(packRelativeDirectory,frame.get<std::string>());
    }
    if (!sourceInterface.empty())
    {
        result["sourceInterface"] = sourceInterface;
    }
    return result;
}

const ResolvedAsset* ResourceRegistry::Find(const std::string& id) const
{
    const auto found = assets_.find(id);
    return found == assets_.end() ? nullptr : &found->second;
}

const std::map<std::string, ResolvedAsset>& ResourceRegistry::Assets() const noexcept
{
    return assets_;
}

bool ResourceRegistry::Load(const std::filesystem::path& resourcesRoot, Diagnostics& diagnostics)
{
    assets_.clear();
    interfaceRoots_.clear();
    const auto registryPath = resourcesRoot / "installed-packs.json";
    const auto registry = ReadJsonFile(registryPath, diagnostics, "resources/installed-packs.json");
    if (!registry.has_value())
    {
        return false;
    }
    if (!registry->is_object() || registry->value("format", "") != "re1999-resource-index" ||
        registry->value("schemaVersion", "") != kSchemaVersion ||
        !registry->contains("packs") || !registry->at("packs").is_array())
    {
        diagnostics.Add("RESOURCE_INDEX_INVALID", "resources/installed-packs.json",
                        "registry has invalid format or schemaVersion");
        return false;
    }
    for (const auto& packEntry : registry->at("packs"))
    {
        if (!packEntry.is_object())
        {
            diagnostics.Add("RESOURCE_INDEX_INVALID", "resources/installed-packs.json",
                            "pack entry is not an object");
            continue;
        }
        const std::string packId = GetStringOr(packEntry, "packId");
        const std::string relDir = GetStringOr(packEntry, "relativePath");
        if (packId.empty() || !IsSafeRelativePath(relDir))
        {
            diagnostics.Add("RESOURCE_INDEX_INVALID", "resources/installed-packs.json",
                            "pack entry has invalid packId or relativePath");
            continue;
        }
        const auto packDirectory = resourcesRoot / std::filesystem::path(relDir);
        const std::string manifestLabel = relDir + "/resource-pack.json";
        const auto manifest = ReadJsonFile(packDirectory / "resource-pack.json", diagnostics, manifestLabel);
        if (!manifest.has_value() || !manifest->is_object() || !manifest->contains("assets") ||
            !manifest->at("assets").is_array())
        {
            diagnostics.Add("RESOURCE_PACK_INVALID", manifestLabel, "manifest is missing an assets array");
            continue;
        }
        if (manifest->value("packId", "") != packId)
        {
            diagnostics.Add("RESOURCE_PACK_INVALID", manifestLabel, "manifest packId differs from index");
            continue;
        }
        const std::string packVersion = manifest->value("packVersion", "");
        const std::string origin = manifest->value("origin", "");
        for (const auto& assetJson : manifest->at("assets"))
        {
            if (!assetJson.is_object() || !assetJson.contains("id") || !assetJson.at("id").is_string())
            {
                diagnostics.Add("RESOURCE_ASSET_INVALID", manifestLabel, "asset entry has no valid id");
                continue;
            }
            ResolvedAsset asset;
            asset.id = assetJson.at("id").get<std::string>();
            asset.type = GetStringOr(assetJson, "type");
            asset.usage = GetStringOr(assetJson, "usage");
            asset.packId = packId;
            asset.packVersion = packVersion;
            asset.origin = origin;
            asset.packRelativeDirectory = relDir;
            asset.manifestAsset = assetJson;

            if (assets_.contains(asset.id))
            {
                diagnostics.Add("RESOURCE_DUPLICATE_ASSET", manifestLabel,
                                "duplicate assetId: " + asset.id);
                continue;
            }
            bool filesOk = true;
            if (asset.type == "spine")
            {
                filesOk &= IsRegularFileInside(packDirectory, GetStringOr(assetJson, "skeleton"));
                filesOk &= IsRegularFileInside(packDirectory, GetStringOr(assetJson, "atlas"));
                if (const auto pages = assetJson.find("pages"); pages != assetJson.end() && pages->is_object())
                {
                    for (const auto& page : pages->items())
                    {
                        filesOk &= page.value().is_string() &&
                                   IsRegularFileInside(packDirectory, page.value().get<std::string>());
                    }
                }
                else
                {
                    filesOk = false;
                }
            }
            else if (asset.type == "image")
            {
                filesOk &= IsRegularFileInside(packDirectory, GetStringOr(assetJson, "path"));
            }
            else
            {
                diagnostics.Add("RESOURCE_UNSUPPORTED_ASSET", manifestLabel,
                                "unsupported asset type: " + asset.type);
                continue;
            }
            if (!filesOk)
            {
                diagnostics.Add("RESOURCE_FILE_MISSING", manifestLabel,
                                "asset points to a missing or unsafe file: " + asset.id);
                continue;
            }
            assets_.emplace(asset.id, std::move(asset));
        }
    }
    return diagnostics.Empty();
}

bool ResourceRegistry::AddInterfaceResources(const Json& resources, const std::filesystem::path& resourcesRoot,
                                             const std::string& interfaceId, const std::string& label,
                                             Diagnostics& diagnostics)
{
    bool ok = true;
    const auto fail = [&](const std::string& code, const std::string& message) {
        diagnostics.Add(code, label, message);
        ok = false;
    };
    if (!resources.is_object())
    {
        fail("INTERFACE_ART_INVALID", "art.resources must be an object");
        return false;
    }
    const std::string relativeRoot = GetStringOr(resources, "root");
    if (!IsSafeRelativePath(relativeRoot) || relativeRoot.rfind("interfaces/", 0) != 0)
    {
        fail("INTERFACE_ART_INVALID", "art.resources.root must be a safe path under resources/interfaces/");
        return false;
    }
    const auto rootDirectory = resourcesRoot / std::filesystem::path(relativeRoot);
    std::error_code error;
    if (!std::filesystem::is_directory(rootDirectory, error) ||
        std::filesystem::is_symlink(rootDirectory, error))
    {
        fail("INTERFACE_ART_ROOT_MISSING", "art.resources.root directory is missing: " + relativeRoot);
        return false;
    }
    const std::string rootKey = AsciiLower(relativeRoot);
    for (const auto& existing : interfaceRoots_)
    {
        if (InterfaceRootsOverlap(rootKey, existing))
        {
            fail("INTERFACE_ART_ROOT_CONFLICT",
                 "art.resources.root overlaps another interface art directory: " + relativeRoot);
            return false;
        }
    }

    std::set<std::string> declaredFiles;
    const auto filesIt = resources.find("files");
    if (filesIt == resources.end() || !filesIt->is_array() || filesIt->empty())
    {
        fail("INTERFACE_ART_INVALID", "art.resources.files must be a non-empty array");
    }
    else
    {
        for (std::size_t i = 0; i < filesIt->size(); ++i)
        {
            const Json& fileJson = (*filesIt)[i];
            const std::string at = label + " art.resources.files[" + std::to_string(i) + "]";
            if (!fileJson.is_object())
            {
                diagnostics.Add("INTERFACE_ART_INVALID", at, "file entry must be an object");
                ok = false;
                continue;
            }
            const std::string filePath = GetStringOr(fileJson, "path");
            const auto bytesIt = fileJson.find("bytes");
            const auto shaIt = fileJson.find("sha256");
            if (!IsSafeRelativePath(filePath) || filePath.rfind("files/", 0) != 0 ||
                declaredFiles.contains(filePath))
            {
                diagnostics.Add("INTERFACE_ART_INVALID", at,
                                "file path must be a unique safe path under files/");
                ok = false;
                continue;
            }
            if (bytesIt == fileJson.end() || !GetInt64(fileJson, "bytes").has_value() ||
                *GetInt64(fileJson, "bytes") < 0)
            {
                diagnostics.Add("INTERFACE_ART_INVALID", at, "file bytes must be a non-negative integer");
                ok = false;
                continue;
            }
            if (shaIt == fileJson.end() || !shaIt->is_string() || !IsLowerHex64(shaIt->get<std::string>()))
            {
                diagnostics.Add("INTERFACE_ART_INVALID", at, "file sha256 must be 64 lowercase hex characters");
                ok = false;
                continue;
            }
            if (!IsRegularFileInside(rootDirectory, filePath))
            {
                diagnostics.Add("INTERFACE_ART_FILE_MISSING", at,
                                "interface art file is missing or unsafe: " + filePath);
                ok = false;
                continue;
            }
            const auto actualSize = std::filesystem::file_size(rootDirectory / std::filesystem::path(filePath), error);
            if (error || actualSize != static_cast<std::uintmax_t>(*GetInt64(fileJson, "bytes")))
            {
                diagnostics.Add("INTERFACE_ART_FILE_SIZE", at, "interface art file size differs from manifest: " + filePath);
                ok = false;
                continue;
            }
            if (!Sha256FileMatches(rootDirectory / std::filesystem::path(filePath), shaIt->get<std::string>()))
            {
                diagnostics.Add("INTERFACE_ART_FILE_HASH", at, "interface art file SHA-256 differs from manifest: " + filePath);
                ok = false;
                continue;
            }
            declaredFiles.insert(filePath);
        }
    }

    const auto assetsIt = resources.find("assets");
    if (assetsIt == resources.end() || !assetsIt->is_array() || assetsIt->empty())
    {
        fail("INTERFACE_ART_INVALID", "art.resources.assets must be a non-empty array");
        return false;
    }
    for (std::size_t i = 0; i < assetsIt->size(); ++i)
    {
        const Json& assetJson = (*assetsIt)[i];
        const std::string at = label + " art.resources.assets[" + std::to_string(i) + "]";
        if (!assetJson.is_object() || !assetJson.contains("id") || !assetJson.at("id").is_string())
        {
            diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "asset entry has no valid id");
            ok = false;
            continue;
        }
        ResolvedAsset asset;
        asset.id = assetJson.at("id").get<std::string>();
        asset.type = GetStringOr(assetJson, "type");
        asset.usage = GetStringOr(assetJson, "usage");
        asset.packId = interfaceId;
        asset.packVersion = "0.1";
        asset.origin = "interface";
        asset.sourceInterface = interfaceId;
        asset.packRelativeDirectory = relativeRoot;
        asset.manifestAsset = assetJson;
        if (asset.id.empty() || asset.usage.empty())
        {
            diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "asset id and usage are required");
            ok = false;
            continue;
        }
        if (assets_.contains(asset.id))
        {
            diagnostics.Add("RESOURCE_DUPLICATE_ASSET", at, "duplicate assetId: " + asset.id);
            ok = false;
            continue;
        }
        bool referencesOk = true;
        const auto requireFile = [&](const std::string& filePath, const std::string& field) {
            if (!declaredFiles.contains(filePath) || !IsRegularFileInside(rootDirectory, filePath))
            {
                diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at,
                                field + " must reference a declared interface art file: " + filePath);
                referencesOk = false;
            }
        };
        if (asset.type == "spine")
        {
            const std::string format = GetStringOr(assetJson, "skeletonFormat");
            if (format != "binary" && format != "json")
            {
                diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "skeletonFormat must be binary or json");
                referencesOk = false;
            }
            if (GetStringOr(assetJson, "spineVersion").empty())
            {
                diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "spineVersion is required");
                referencesOk = false;
            }
            requireFile(GetStringOr(assetJson, "skeleton"), "skeleton");
            requireFile(GetStringOr(assetJson, "atlas"), "atlas");
            const auto pages = assetJson.find("pages");
            if (pages == assetJson.end() || !pages->is_object() || pages->empty())
            {
                diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "pages must be a non-empty object");
                referencesOk = false;
            }
            else
            {
                for (const auto& page : pages->items())
                {
                    if (!page.value().is_string())
                    {
                        diagnostics.Add("INTERFACE_ART_ASSET_INVALID", at, "page path must be a string");
                        referencesOk = false;
                        continue;
                    }
                    requireFile(page.value().get<std::string>(), "pages." + page.key());
                }
            }
        }
        else if (asset.type == "image")
        {
            requireFile(GetStringOr(assetJson, "path"), "path");
        }
        else if (asset.type=="vfx")
        {
            const auto fps=GetInt64Or(assetJson,"fps");
            const auto count=GetInt64Or(assetJson,"frameCount");
            const auto layers=assetJson.find("layers");
            if (asset.usage!="skill" || GetStringOr(assetJson,"kind")!="flipbook" ||
                fps<1 || fps>240 || count<1 || count>4096 || layers==assetJson.end() ||
                !layers->is_array() || layers->empty() || layers->size()>16)
            {
                fail("INVALID_FLIPBOOK","invalid flipbook metadata: "+asset.id);
                continue;
            }
            for (const auto& layer:*layers)
            {
                if (!layer.contains("frames") || !layer.at("frames").is_array() ||
                    layer.at("frames").size()!=static_cast<std::size_t>(count))
                {
                    fail("INVALID_FLIPBOOK","frame count mismatch: "+asset.id);
                    referencesOk=false;
                    break;
                }
                for (const auto& frame:layer.at("frames"))
                {
                    const auto path=frame.is_string()?frame.get<std::string>():"";
                    requireFile(path,"frames");
                    if (!path.ends_with(".png")) { fail("INVALID_FLIPBOOK","expected PNG"); referencesOk=false; }
                }
            }
        }
        else
        {
            diagnostics.Add("RESOURCE_UNSUPPORTED_ASSET", at, "unsupported asset type: " + asset.type);
            referencesOk = false;
        }
        if (!referencesOk)
        {
            ok = false;
            continue;
        }
        assets_.emplace(asset.id, std::move(asset));
    }
    if (!ok)
    {
        return false;
    }
    interfaceRoots_.push_back(rootKey);
    return true;
}

int MaxPartySize(const StageDef& stage)
{
    const std::int64_t requested = stage.roleNum > 0 ? stage.roleNum : stage.playerMax;
    if (requested <= 0 || requested > std::numeric_limits<int>::max())
    {
        return 0;
    }
    return static_cast<int>(requested);
}

bool Engine::Load(const std::filesystem::path& appRoot, Diagnostics& diagnostics, LoadProgress progress,
                  const std::set<std::string>& characterNumbers)
{
    root_ = appRoot;
    notices_.clear();
    content_ = {};

    if (!resources_.Load(root_ / "resources", diagnostics))
    {
        return false;
    }

    try { battle::local::traits::Rules(root_/"extensions/combat-bindings.json"); }
    catch (const std::exception& e)
    {
        diagnostics.Add("INVALID_BINDINGS","extensions/combat-bindings.json",e.what());
        return false;
    }
    // A manifest alone never executes code. Only a requested provider can activate it.
    std::error_code extensionError;
    for (const auto& dir:std::filesystem::directory_iterator(root_/"extensions",extensionError)) {
        const auto id=dir.path().filename().string();
        if (!id.starts_with("ext_") || !dir.is_directory() || dir.is_symlink()) continue;
        const auto path=dir.path()/"manifest.json";
        const auto label="extensions/"+id+"/manifest.json";
        try {
            if (!battle::local::packages::ValidKey(id) || std::filesystem::is_symlink(path) ||
                std::filesystem::file_size(path)>16384) throw std::runtime_error("invalid package directory");
            auto doc=ReadJsonFile(path,diagnostics,label);
            if (!doc || doc->value("format","")!="shared-rules-v1") continue;
            if (doc->at("type")!="mechanic" || doc->at("id")!=id || !doc->at("enabled").is_boolean())
                throw std::runtime_error("invalid shared package identity");
            Json spec={{"enabled",doc->at("enabled")},{"excludes",doc->value("excludes",Json::array())}};
            for (const auto& blocked:spec.at("excludes").get<std::vector<std::string>>())
                if (!battle::local::packages::ValidKey(blocked) || blocked==id) throw std::runtime_error("invalid exclusion");
            spec["requires"]=doc->value("requires",Json::array());
            for (const auto& dep:spec.at("requires").get<std::vector<std::string>>())
                if (!battle::local::packages::ValidKey(dep) || dep==id || !dep.starts_with("ext_"))
                    throw std::runtime_error("invalid dependency");
            if (doc->at("enabled")==true) {
                spec["rules"]=doc->value("rules",Json::array());
                if (!spec.at("rules").is_array()) throw std::runtime_error("invalid shared rules");
                if (doc->contains("script")) spec["program"]=battle::local::packages::LoadProgram(dir.path(),*doc);
                if (spec.at("rules").empty() && !spec.contains("program")) throw std::runtime_error("empty package");
            }
            content_.sharedRules[id]=std::move(spec);
        } catch (const std::exception& e) {
            diagnostics.Add("INVALID_SHARED_RULES",label,e.what());
        }
    }
    const auto buffRoot=root_/"resources/interfaces/buffs";
    if (std::filesystem::exists(buffRoot)) for (const auto& dir:std::filesystem::directory_iterator(buffRoot)) {
        const auto key=dir.path().filename().string();
        if (!key.starts_with("buff_")) continue;
        const auto label="resources/interfaces/buffs/"+key+"/definition.json";
        try {
            const auto path=dir.path()/"definition.json";
            if (dir.is_symlink() || !dir.is_directory() || std::filesystem::is_symlink(path) ||
                std::filesystem::file_size(path)>65536) throw std::runtime_error("invalid buff directory");
            auto doc=ReadJsonFile(path,diagnostics,label);
            if (!doc || doc->value("format","")!="buff-v1" || !doc->at("id").is_number_integer() ||
                doc->at("id")<1 || doc->at("id")>2147483647) throw std::runtime_error("invalid buff identity");
            const auto id=std::to_string(doc->at("id").get<int>());
            if (key!="buff_"+id || content_.buffDefinitions.contains(id) || !doc->contains("tags") ||
                !battle::local::mechanics::BuffTable::Valid(*doc)) throw std::runtime_error("invalid buff specification");
            doc->erase("program");
            if (doc->contains("script")) (*doc)["program"]=battle::local::packages::LoadProgram(dir.path(),*doc);
            if (doc->contains("effects") && (!doc->at("effects").is_array() || doc->at("effects").size()>32))
                throw std::runtime_error("invalid buff effects");
            static const std::set<std::string> hooks={"apply","refresh","stackChanged","durationChanged","chargeChanged","roundStart","roundEnd",
                "holderBeforeHit","beforeAction","afterAction","beforeDamage","afterDamage","hpLoss","receivedHeal","settle",
                "consume","dispel","expire","remove","death"};
            for (const auto& signal:doc->value("signals",Json::array()))
                if (!hooks.contains(signal.get<std::string>())) throw std::runtime_error("invalid buff signal");
            for (const auto& effect:doc->value("effects",Json::array()))
                if (!hooks.contains(effect.at("trigger").get<std::string>()) || !effect.at("op").is_string())
                    throw std::runtime_error("invalid buff effect");
            content_.buffDefinitions[id]=std::move(*doc);
        } catch (const std::exception& e) {
            diagnostics.Add("INVALID_BUFF_PACKAGE",label,e.what());
            return false;
        }
    }
    const InterfaceFiles files(root_,diagnostics,characterNumbers);
    const auto total=files.actors.size()+files.extensions.size()+files.stages.size();
    std::size_t index=0;
    auto report=[&](const std::filesystem::path& path) {
        if (progress) progress(++index,total,path);
    };
    for (const auto& file : files.actors)
    {
        report(file);
        const auto label=file.lexically_relative(root_).generic_string();
        auto document = ReadJsonFile(file, diagnostics, label);
        if (!document.has_value() || !AttachEffects(file,*document,diagnostics))
        {
            continue;
        }
        if (!document->is_object() || document->value("format", "") != kCharacterFormat ||
            document->value("schemaVersion", "") != kSchemaVersion ||
            document->value("kind", "") != "character")
        {
            diagnostics.Add("CONTENT_SCHEMA", label,
                            "expected format=re1999-character, schemaVersion=0.1, kind=character");
            continue;
        }
        CharacterDef character;
        character.id = GetStringOr(*document, "id");
        character.name = GetStringOr(*document, "name");
        character.nameEn = GetStringOr(*document, "nameEn");
        character.team = GetStringOr(*document, "team");
        const auto numericId = GetInt64(*document, "numericId");
        if (character.id.empty() || character.name.empty() || !numericId.has_value() ||
            (character.team != "ally" && character.team != "enemy"))
        {
            diagnostics.Add("CONTENT_SCHEMA", label,
                            "character needs id, name, team (ally/enemy), numericId");
            continue;
        }
        if (content_.characters.contains(character.id))
        {
            diagnostics.Add("CONTENT_DUPLICATE", label, "duplicate character id: " + character.id);
            continue;
        }
        character.numericId = *numericId;
        if (const auto stats = document->find("stats");
            stats == document->end() || !stats->is_object() || !GetInt64(*stats, "maxHp").has_value())
        {
            diagnostics.Add("CONTENT_SCHEMA", label, "character stats.maxHp is required");
            continue;
        }
        character.stats = document->at("stats");
        if (document->contains("statsEasy") && document->at("statsEasy").is_object())
        {
            character.statsEasy = document->at("statsEasy");
        }
        const auto art = document->find("art");
        if (art == document->end() || !art->is_object() || !art->contains("resources") ||
            !art->at("resources").is_object())
        {
            diagnostics.Add("INTERFACE_ART_MISSING", label,
                            "character interface must carry art.resources (self-contained art files/assets)");
            continue;
        }
        if (!resources_.AddInterfaceResources(art->at("resources"), root_ / "resources", character.id, label,
                                              diagnostics))
        {
            continue;
        }
        std::set<std::string> localAssetIds;
        for (const auto& assetJson : art->at("resources").at("assets"))
        {
            if (assetJson.is_object() && assetJson.contains("id") && assetJson.at("id").is_string())
            {
                localAssetIds.insert(assetJson.at("id").get<std::string>());
            }
        }
        character.battleAssetId = GetStringOr(*art, "battleAssetId");
        character.portraitAssetId = GetStringOr(*art, "portraitAssetId");
        if (art->contains("animations"))
        {
            character.animations = art->at("animations");
        }
        if (character.battleAssetId.empty() || !localAssetIds.contains(character.battleAssetId))
        {
            diagnostics.Add("INTERFACE_ART_ASSET_REF", label,
                            "art.battleAssetId must be declared in this character's art.resources.assets");
            continue;
        }
        const ResolvedAsset* battleAsset = resources_.Find(character.battleAssetId);
        if (battleAsset == nullptr || battleAsset->type != "spine")
        {
            diagnostics.Add("CONTENT_ASSET_REF", label,
                            "art.battleAssetId must reference an interface spine asset");
            continue;
        }
        if (!character.portraitAssetId.empty())
        {
            if (!localAssetIds.contains(character.portraitAssetId))
            {
                diagnostics.Add("INTERFACE_ART_ASSET_REF", label,
                                "art.portraitAssetId must be declared in this character's art.resources.assets");
                continue;
            }
            const ResolvedAsset* portrait = resources_.Find(character.portraitAssetId);
            if (portrait == nullptr || portrait->type != "image")
            {
                diagnostics.Add("CONTENT_ASSET_REF", label,
                                "art.portraitAssetId must reference an interface image asset");
                continue;
            }
        }
        if (const auto skills = document->find("skills"); skills != document->end() && skills->is_array())
        {
            for (const auto& skillJson : *skills)
            {
                if (!skillJson.is_object())
                {
                    continue;
                }
                CharacterSkill skill;
                skill.id = GetInt64Or(skillJson, "id");
                skill.name = GetStringOr(skillJson, "name");
                skill.group = GetStringOr(skillJson, "group");
                skill.timeline = GetStringOr(skillJson, "timeline");
                skill.rank = GetInt64Or(skillJson, "rank");
                skill.skillEffect = GetInt64Or(skillJson, "skillEffect");
                skill.description = GetStringOr(skillJson, "description");
                skill.presentationAnimation = GetStringOr(skillJson, "presentationAnimation");
                skill.raw = skillJson;
                character.skills.push_back(std::move(skill));
            }
        }
        if (const auto logic = document->find("battleLogic"); logic != document->end() && logic->is_object())
        {
            character.battleLogicStatus = GetStringOr(*logic, "status", "unknown");
        }
        if (const auto trace = document->find("trace"); trace != document->end() && trace->is_object())
        {
            character.verification = GetStringOr(*trace, "verification");
        }
        if (!BindVisuals(character,*art,resources_,diagnostics,label)) continue;
        try
        {
            AttachRules(file,*document,diagnostics,label);
            if (character.team=="enemy") character.battleLogicStatus="partial";
            auto& passives=(*document)["passives"];
            passives=Json::array();
            for (const auto& skill:document->at("skills"))
                if (skill.value("group","")=="passive") passives.push_back(skill.at("id"));
        }
        catch (const std::exception& error)
        {
            diagnostics.Add("CONTENT_SCHEMA",label,error.what());
            continue;
        }
        character.definition = *document;
        content_.characters.emplace(character.id, std::move(character));
    }

    LoadAddons(root_/"data/addons",files.extensions,content_,resources_,diagnostics,report);
    const auto holdPath=root_/"extensions/party-hold.json";
    if (std::filesystem::is_regular_file(holdPath))
    {
        const auto held=ReadJsonFile(holdPath,diagnostics,"extensions/party-hold.json");
        if (!held || !held->is_object())
        {
            diagnostics.Add("INVALID_PARTY_HOLD","extensions/party-hold.json","expected character id map");
            return false;
        }
        for (auto& [id,member]:content_.characters)
            if (member.team=="ally" && held->contains(id)) member.battleLogicStatus="catalog-only";
    }
    if (!characterNumbers.empty())
    {
        auto missing=characterNumbers;
        // Legacy data/ JSON files may also supply allies. Never expose unrequested ones.
        std::erase_if(content_.characters,[&](const auto& entry) {
            const auto& c=entry.second;
            if (c.team!="ally") return false;
            const auto number=std::to_string(c.numericId);
            missing.erase(number);
            return !characterNumbers.contains(number);
        });
        for (const auto& number:missing)
            diagnostics.Add("CHARACTER_NOT_FOUND","--characters", "未找到可用角色包 character_"+number);
        if (!missing.empty()) return false;
    }
    for (const auto& file : files.stages)
    {
        report(file);
        const auto label=file.lexically_relative(root_).generic_string();
        auto document = ReadJsonFile(file, diagnostics, label);
        if (!document.has_value() || !AttachEffects(file,*document,diagnostics))
        {
            continue;
        }
        if (!document->is_object() || document->value("format", "") != kStageFormat ||
            document->value("schemaVersion", "") != kSchemaVersion ||
            document->value("kind", "") != "stage")
        {
            diagnostics.Add("CONTENT_SCHEMA", label,
                            "expected format=re1999-stage, schemaVersion=0.1, kind=stage");
            continue;
        }
        StageDef stage;
        stage.id = GetStringOr(*document, "id");
        stage.name = GetStringOr(*document, "name");
        stage.nameEn = GetStringOr(*document, "nameEn");
        stage.episodeId = GetInt64Or(*document, "episodeId");
        if (stage.id.empty() || stage.name.empty())
        {
            diagnostics.Add("CONTENT_SCHEMA", label, "stage id and name are required");
            continue;
        }
        if (content_.stages.contains(stage.id))
        {
            diagnostics.Add("CONTENT_DUPLICATE", label, "duplicate stage id: " + stage.id);
            continue;
        }
        const auto stageArt = document->find("art");
        if (stageArt == document->end() || !stageArt->is_object() || !stageArt->contains("resources") ||
            !stageArt->at("resources").is_object())
        {
            diagnostics.Add("INTERFACE_ART_MISSING", label,
                            "stage interface must carry art.resources (self-contained art files/assets)");
            continue;
        }
        if (!resources_.AddInterfaceResources(stageArt->at("resources"), root_ / "resources", stage.id, label,
                                              diagnostics))
        {
            continue;
        }
        std::set<std::string> stageLocalAssetIds;
        for (const auto& assetJson : stageArt->at("resources").at("assets"))
        {
            if (assetJson.is_object() && assetJson.contains("id") && assetJson.at("id").is_string())
            {
                stageLocalAssetIds.insert(assetJson.at("id").get<std::string>());
            }
        }
        if (const auto chapter = document->find("chapter"); chapter != document->end() && chapter->is_object())
        {
            stage.chapterId = GetInt64Or(*chapter, "id");
            stage.chapterName = GetStringOr(*chapter, "name");
            stage.chapterNameEn = GetStringOr(*chapter, "nameEn");
            stage.chapterIndex = GetStringOr(*chapter, "index");
            stage.coverAssetId = GetStringOr(*chapter, "coverAssetId");
            if (const auto music = chapter->find("ambientMusic"); music != chapter->end() && music->is_object())
            {
                stage.chapterMusicRawId = GetInt64Or(*music, "rawId");
            }
        }
        if (const auto episode = document->find("episode"); episode != document->end() && episode->is_object())
        {
            stage.battleId = GetInt64Or(*episode, "battleId");
        }
        if (const auto battle = document->find("battle"); battle != document->end() && battle->is_object())
        {
            stage.maxRound = GetInt64Or(*battle, "maxRound");
            stage.playerMax = GetInt64Or(*battle, "playerMax");
            stage.monsterMax = GetInt64Or(*battle, "monsterMax");
            stage.roleNum = GetInt64Or(*battle, "roleNum");
        }
        if (const auto enemyTeam = document->find("enemyTeam"); enemyTeam != document->end() && enemyTeam->is_object())
        {
            if (const auto groupRaw = enemyTeam->find("groupRaw");
                groupRaw != enemyTeam->end() && groupRaw->is_object())
            {
                stage.monsterGroupId = GetInt64Or(*groupRaw, "id");
            }
            if (const auto slots = enemyTeam->find("slots"); slots != enemyTeam->end() && slots->is_array())
            {
                for (const auto& slotJson : *slots)
                {
                    if (!slotJson.is_object())
                    {
                        continue;
                    }
                    StageEnemySlot slot;
                    slot.slot = GetInt64Or(slotJson, "slot");
                    slot.monsterId = GetInt64Or(slotJson, "monsterId");
                    slot.characterId = GetStringOr(slotJson, "characterId");
                    stage.enemySlots.push_back(std::move(slot));
                }
            }
        }
        if (const auto scene = document->find("scene"); scene != document->end() && scene->is_object())
        {
            stage.sceneId = GetInt64Or(*scene, "id");
            stage.sceneLevelId = GetInt64Or(*scene, "sceneLevelId");
            stage.sceneName = GetStringOr(*scene, "name");
            stage.sceneNameEn = GetStringOr(*scene, "nameEn");
            stage.sceneResName = GetStringOr(*scene, "resName");
            stage.backgroundAssetId = GetStringOr(*scene, "backgroundAssetId");
            if (const auto bgm = scene->find("bgm"); bgm != scene->end() && bgm->is_object())
            {
                stage.bgmRawId = GetInt64Or(*bgm, "rawId");
                stage.bgmAssetId = GetStringOr(*bgm, "assetId");
                stage.bgmStatus = GetStringOr(*bgm, "status");
            }
            if (const auto ambient = scene->find("ambientSound");
                ambient != scene->end() && ambient->is_object())
            {
                stage.ambientRawId = GetInt64Or(*ambient, "rawId");
                stage.ambientAssetId = GetStringOr(*ambient, "assetId");
                stage.ambientStatus = GetStringOr(*ambient, "status");
            }
        }
        const auto cover = resources_.Find(stage.coverAssetId);
        if (cover == nullptr || cover->type != "image" || !stageLocalAssetIds.contains(stage.coverAssetId))
        {
            diagnostics.Add("CONTENT_ASSET_REF", label,
                            "chapter.coverAssetId must reference an image asset declared in this stage's art.resources");
            continue;
        }
        const auto background = resources_.Find(stage.backgroundAssetId);
        if (background == nullptr || background->type != "image" ||
            !stageLocalAssetIds.contains(stage.backgroundAssetId))
        {
            diagnostics.Add("CONTENT_ASSET_REF", label,
                            "scene.backgroundAssetId must reference an image asset declared in this stage's art.resources");
            continue;
        }
        if (stage.bgmStatus == "imported" && resources_.Find(stage.bgmAssetId) == nullptr)
        {
            diagnostics.Add("CONTENT_ASSET_REF", label, "bgm status is imported but assetId is missing");
            continue;
        }
        if (stage.enemySlots.empty())
        {
            diagnostics.Add("CONTENT_SCHEMA", label, "enemyTeam.slots must not be empty");
            continue;
        }
        bool slotsOk = true;
        for (const auto& slot : stage.enemySlots)
        {
            const auto found = content_.characters.find(slot.characterId);
            if (found == content_.characters.end() || found->second.team != "enemy")
            {
                diagnostics.Add("CONTENT_CHARACTER_REF", label,
                                "enemy slot references missing or non-enemy character: " + slot.characterId);
                slotsOk = false;
            }
        }
        if (!slotsOk)
        {
            continue;
        }
        if (const auto trace = document->find("trace"); trace != document->end() && trace->is_object())
        {
            stage.verification = GetStringOr(*trace, "verification");
        }
        stage.definition = *document;
        content_.stages.emplace(stage.id, std::move(stage));
    }

    const auto portrayFile = root_ / "data/modifiers/portray.json";
    if (std::filesystem::is_regular_file(portrayFile))
    {
        const auto table = ReadJsonFile(portrayFile, diagnostics, "data/modifiers/portray.json");
        if (table && table->is_object())
            for (auto& [id, c] : content_.characters)
                if (table->contains(id) && table->at(id).is_array() && table->at(id).size()==5)
                    c.definition["portrayLevels"]=table->at(id);
    }
    if (content_.characters.empty())
    {
        diagnostics.Add("CONTENT_EMPTY", "data/characters", "no valid character definitions loaded");
    }
    if (content_.stages.empty())
    {
        diagnostics.Add("CONTENT_EMPTY", "data/stages", "no valid stage definitions loaded");
    }

    notices_ = {
        "本地战斗使用研究规则。原版客户端的服务器结算不可用，战备预览只展示意图。",
        "从 resources/interfaces 按角色、敌人和关卡读取独立包。仅直伤角色不结算额外机制，特殊资源或缺少可用技能的角色只展示。",
        "关卡 10805 背景为其他对话提供的近似预览图，不是原版实时截图；BGM/环境音仅保留原始 ID，音频文件尚未导入。",
        "角色以本地配置面板为基础。37 单独处理部分洞悉效果，尚未接入完整养成系统。",
    };
    return diagnostics.Empty();
}

std::filesystem::path Engine::FindAppRoot(const std::string& argv0)
{
    const auto looksLikeRoot = [](const std::filesystem::path& candidate) {
        std::error_code error;
        return std::filesystem::is_directory(candidate / "data", error) &&
               std::filesystem::is_directory(candidate / "resources", error) &&
               std::filesystem::is_directory(candidate / "web", error);
    };

    std::string envRoot;
#ifdef _MSC_VER
    char* envBuffer = nullptr;
    std::size_t envSize = 0;
    if (_dupenv_s(&envBuffer, &envSize, "RE1999_APP_ROOT") == 0 && envBuffer != nullptr)
    {
        envRoot = envBuffer;
        std::free(envBuffer);
    }
#else
    if (const char* envBuffer = std::getenv("RE1999_APP_ROOT"); envBuffer != nullptr)
    {
        envRoot = envBuffer;
    }
#endif
    if (!envRoot.empty())
    {
        const auto fromEnv = std::filesystem::path(envRoot);
        if (looksLikeRoot(fromEnv))
        {
            return fromEnv;
        }
    }

    std::vector<std::filesystem::path> starts;
    std::error_code error;
    starts.push_back(std::filesystem::current_path(error));
    if (!argv0.empty())
    {
        const auto absolute = std::filesystem::absolute(std::filesystem::path(argv0), error);
        if (!error)
        {
            starts.push_back(absolute.parent_path());
        }
    }
    for (auto candidate : starts)
    {
        for (int depth = 0; depth < 10 && !candidate.empty(); ++depth)
        {
            if (looksLikeRoot(candidate))
            {
                return candidate;
            }
            const auto parent = candidate.parent_path();
            if (parent == candidate)
            {
                break;
            }
            candidate = parent;
        }
    }
    return std::filesystem::path();
}

Json Engine::BuildCatalogMessage() const
{
    Json assets = Json::object();
    for (const auto& [id, asset] : resources_.Assets())
    {
        assets[id] = asset.ToWebJson();
    }

    Json characters = Json::array();
    for (const auto& [id, character] : content_.characters)
    {
        Json skills = Json::array();
        const auto rules=character.definition.value("battleRules",Json::array());
        for (const auto& skill : character.skills)
        {
            const bool selection=std::any_of(rules.begin(),rules.end(),[&](const auto& rule){
                return rule.value("skill",std::int64_t{})==skill.id && rule.value("select","")=="ordinary";
            });
            skills.push_back({
                {"effectTag",skill.raw.contains("effect") && skill.raw.at("effect").is_object() ?
                    GetInt64Or(skill.raw.at("effect"),"effectTag") : 0},
                {"selectOrdinary",selection},{"variants",skill.raw.value("variants",Json::array())},
                {"id", skill.id},
                {"name", skill.name},
                {"group", skill.group},
                {"rank", skill.rank},
                {"timeline", skill.timeline},
                {"skillEffect", skill.skillEffect},
                {"description", skill.description},
                {"presentationEvents", skill.raw.value("presentationEvents",Json::array())},
                {"effectAssets", skill.raw.value("effectAssets",Json::array())},
                {"targetMode",skill.raw.value("targeting",Json::object()).value("mode","")},
                {"allyTarget",skill.raw.value("selectAlly",false) || (!skill.raw.contains("targeting") && battle::local::SupportFor(skill.id).target==battle::local::Support::Selected)},
                {"selfTarget",skill.raw.contains("targeting")?
                    (skill.raw.at("targeting").at("mode")=="self" || skill.raw.at("targeting").at("mode")=="allyAll"):
                    skill.raw.contains("effect") && skill.raw.at("effect").is_object() &&
                    GetInt64Or(skill.raw.at("effect"),"targetLimit")==2},
                {"presentationAnimation", skill.presentationAnimation},
            });
        }
        Json entry = {
            {"id", character.id},
            {"name", character.name},
            {"nameEn", character.nameEn},
            {"team", character.team},
            {"numericId", character.numericId},
            {"stats", StatsForClient(character.stats)},
            {"skills", std::move(skills)},
            {"battleAssetId", character.battleAssetId},
            {"portraitAssetId", character.portraitAssetId},
            {"formationAssetId", character.formationAssetId},
            {"rosterAssetId", character.rosterAssetId},
            {"nativeFacing", character.nativeFacing},
            {"animationCatalog", character.animationCatalog},
            {"animations", character.animations},
            {"battleLogicStatus", character.battleLogicStatus},
            {"addonIcon", (character.battleLogicStatus=="partial" || character.battleLogicStatus=="catalog-only" ||
                character.battleLogicStatus=="local-v1") && std::filesystem::is_regular_file(root_ / "data" / "addons" / (character.id+".png"))},
            {"verification", character.verification},
        };
        if (!character.statsEasy.is_null() && character.statsEasy.is_object())
        {
            entry["statsEasy"] = StatsForClient(character.statsEasy);
        }
        const auto packageRoot="resources/interfaces/characters/character_"+std::to_string(character.numericId)+"/";
        const auto icon=packageRoot+"icon.png";
        const auto camera=packageRoot+"camera.json";
        if (character.team=="ally" && std::filesystem::is_regular_file(root_/camera) &&
            !std::filesystem::is_symlink(root_/camera) && std::filesystem::file_size(root_/camera)<=8388608)
            entry["cameraFile"]=camera;
        if (character.team=="ally" && std::filesystem::is_regular_file(root_/icon)) entry["packageIcon"]=icon;
        if (const auto identity=character.definition.find("identity");
            identity!=character.definition.end() && identity->is_object())
        {
            for (const auto key:{"career","rare","skinId"})
                if (const auto value=GetInt64(*identity,key)) entry["identity"][key]=*value;
        }
        if (character.definition.contains("portrayLevels"))
            entry["portrayLevels"]=character.definition.at("portrayLevels");
        if (character.definition.contains("statProfileSelection"))
        {
            entry["statProfileSelection"] = character.definition.at("statProfileSelection");
        }
        characters.push_back(std::move(entry));
    }

    Json stages = Json::array();
    for (const auto& [id, stage] : content_.stages)
    {
        Json slots = Json::array();
        for (const auto& slot : stage.enemySlots)
        {
            slots.push_back(
                {{"slot", slot.slot}, {"monsterId", slot.monsterId}, {"characterId", slot.characterId}});
        }
        std::string description;
        if (const auto episode = stage.definition.find("episode");
            episode != stage.definition.end() && episode->is_object())
        {
            description = GetStringOr(*episode, "description");
        }
        stages.push_back({
            {"id", stage.id},
            {"name", stage.name},
            {"nameEn", stage.nameEn},
            {"description", description},
            {"episodeId", stage.episodeId},
            {"chapterId", stage.chapterId},
            {"chapterName", stage.chapterName},
            {"chapterNameEn", stage.chapterNameEn},
            {"chapterIndex", stage.chapterIndex},
            {"coverAssetId", stage.coverAssetId},
            {"backgroundAssetId", stage.backgroundAssetId},
            {"battleId", stage.battleId},
            {"monsterGroupId", stage.monsterGroupId},
            {"sceneId", stage.sceneId},
            {"sceneLevelId", stage.sceneLevelId},
            {"sceneName", stage.sceneName},
            {"sceneNameEn", stage.sceneNameEn},
            {"sceneResName", stage.sceneResName},
            {"maxRound", stage.maxRound},
            {"playerMax", stage.playerMax},
            {"monsterMax", stage.monsterMax},
            {"roleNum", stage.roleNum},
            {"maxPartySize", MaxPartySize(stage)},
            {"enemySlots", std::move(slots)},
            {"bgm", {{"rawId", stage.bgmRawId}, {"assetId", stage.bgmAssetId}, {"status", stage.bgmStatus}}},
            {"ambientSound",
             {{"rawId", stage.ambientRawId},
              {"assetId", stage.ambientAssetId},
              {"status", stage.ambientStatus}}},
            {"chapterMusicRawId", stage.chapterMusicRawId},
            {"verification", stage.verification},
        });
    }

    return Json{
        {"protocol", 1},
        {"type", "catalog"},
        {"appVersion", "0.1.0"},
        {"battleResolutionStatus", "local"},
        {"characters", std::move(characters)},
        {"stages", std::move(stages)},
        {"assets", std::move(assets)},
        {"notices", notices_},
    };
}

Json Engine::BuildReplaySetupMessage(const std::string& stageId,
                                       const std::vector<std::string>& partyIds) const
{
    const auto stageIt = content_.stages.find(stageId);
    if (stageIt == content_.stages.end())
    {
        return Json{{"protocol", 1},
                    {"type", "host_error"},
                    {"code", "STAGE_NOT_FOUND"},
                    {"message", "stage not found: " + stageId}};
    }
    if (partyIds.empty())
    {
        return Json{{"protocol", 1},
                    {"type", "host_error"},
                    {"code", "EMPTY_PARTY"},
                    {"message", "编队不能为空"}};
    }
    const StageDef& stage = stageIt->second;
    const int maxPartySize = MaxPartySize(stage);
    if (maxPartySize <= 0)
    {
        return Json{{"protocol", 1},
                    {"type", "host_error"},
                    {"code", "INVALID_STAGE_CONFIG"},
                    {"message", "关卡缺少有效的总编队上限（roleNum/playerMax）"}};
    }
    if (partyIds.size() > static_cast<std::size_t>(maxPartySize))
    {
        return Json{{"protocol", 1},
                    {"type", "host_error"},
                    {"code", "PARTY_TOO_LARGE"},
                    {"message", "队伍人数超过关卡总编队上限 roleNum"}};
    }
    std::set<std::string> unique;
    for (const auto& id : partyIds)
    {
        if (!unique.insert(id).second)
        {
            return Json{{"protocol", 1},
                        {"type", "host_error"},
                        {"code", "DUPLICATE_PARTY_MEMBER"},
                        {"message", "编队包含重复角色"}};
        }
        const auto found = content_.characters.find(id);
        if (found == content_.characters.end() || found->second.team != "ally")
        {
            return Json{{"protocol", 1},
                        {"type", "host_error"},
                        {"code", "INVALID_PARTY_MEMBER"},
                        {"message", "角色不存在或不是我方单位: " + id}};
        }
    }

    const auto actorJson = [](const CharacterDef& character, const std::string& entityId,
                              std::int64_t slot, const std::string& team) {
        Json actor{
            {"entityId", entityId}, {"characterId", character.id}, {"slot", slot},
            {"name", character.name}, {"nameEn", character.nameEn}, {"team", team},
            {"hp", GetInt64Or(character.stats, "maxHp")},
            {"maxHp", GetInt64Or(character.stats, "maxHp")},
            {"attack", GetInt64Or(character.stats, "attack")},
            {"defense", GetInt64Or(character.stats, "defense")},
            {"battleAssetId", character.battleAssetId},
            {"portraitAssetId", character.portraitAssetId},
            {"formationAssetId", character.formationAssetId},
            {"rosterAssetId", character.rosterAssetId},
            {"nativeFacing", character.nativeFacing},
            {"animationCatalog", character.animationCatalog},
            {"animations", character.animations},
        };
        if (const auto identity = character.definition.find("identity");
            identity != character.definition.end() && identity->is_object())
        {
            if (const auto career = GetInt64(*identity, "career"); career.has_value())
            {
                actor["career"] = *career;
            }
        }
        return actor;
    };

    Json party = Json::array();
    int partyIndex = 1;
    for (const auto& id : partyIds)
    {
        Json actor = actorJson(content_.characters.at(id), "ally-" + std::to_string(partyIndex),
                               partyIndex, "ally");
        actor["reserve"] = partyIndex > stage.playerMax;
        party.push_back(std::move(actor));
        ++partyIndex;
    }
    Json enemies = Json::array();
    for (const auto& slot : stage.enemySlots)
    {
        Json actor = actorJson(content_.characters.at(slot.characterId),
                               "enemy-" + std::to_string(slot.slot), slot.slot, "enemy");
        actor["frontlinePreview"] = slot.slot <= stage.monsterMax;
        actor["reserve"] = slot.slot > stage.monsterMax;
        enemies.push_back(std::move(actor));
    }

    return Json{
        {"protocol", 1},
        {"type", "replay_setup"},
        {"phase", "replay-ready"},
        {"stage", {{"id", stage.id},
                   {"name", stage.name},
                   {"nameEn", stage.nameEn},
                   {"maxRound", stage.maxRound},
                   {"playerMax", stage.playerMax},
                   {"monsterMax", stage.monsterMax},
                   {"roleNum", stage.roleNum},
                   {"maxPartySize", maxPartySize},
                   {"backgroundAssetId", stage.backgroundAssetId},
                   {"coverAssetId", stage.coverAssetId},
                   {"chapterName", stage.chapterName},
                   {"chapterIndex", stage.chapterIndex},
                   {"sceneName", stage.sceneName},
                   {"bgm", {{"rawId", stage.bgmRawId}, {"status", stage.bgmStatus}}}}},
        {"party", std::move(party)},
        {"enemies", std::move(enemies)},
        {"revision", 0},
        {"round", 1},
        {"notes",
         Json::array({
             "当前为战备/阵容预览：角色和敌人使用真实导入资产与原始配置数值。",
             "原版客户端不包含权威伤害、技能结算、敌方 AI 或胜负求解；在战斗逻辑接口导入前，不执行或伪造战斗结果。",
             "我方总编队按关卡 roleNum、在场槽位按 playerMax；敌方总槽位按 enemySlots、在场槽位按 monsterMax；reserve=true 标记后备单位。",
         })},
    };
}

const std::filesystem::path& Engine::Root() const noexcept
{
    return root_;
}

const ResourceRegistry& Engine::Resources() const noexcept
{
    return resources_;
}

const ContentCatalog& Engine::Content() const noexcept
{
    return content_;
}

const std::vector<std::string>& Engine::Notices() const noexcept
{
    return notices_;
}

} // namespace re1999
