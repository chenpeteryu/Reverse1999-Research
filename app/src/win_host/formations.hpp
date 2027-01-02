#pragma once

// Only the host chooses file paths. Re-read before every write so filtered
// launches never discard teams whose members are currently unavailable.
inline re1999::Json FormationRequest(const std::filesystem::path& root,const re1999::Json& request,
                                      const re1999::ContentCatalog& catalog)
{
    using re1999::Json;
    const auto dir=root/"saves";
    const auto file=dir/"formations.json";
    const auto temp=dir/"formations.tmp";
    Json reply={{"protocol",1},{"type","formation_result"},{"ok",false}};
    try
    {
        Json db={{"version",1},{"teams",Json::array()}};
        if (std::filesystem::exists(file))
        {
            std::ifstream in(file,std::ios::binary);
            if (!in || std::filesystem::file_size(file)>4194304) throw std::runtime_error("read");
            db=Json::parse(in);
        }
        auto& teams=db.at("teams");
        if (db.at("version")!=1 || !teams.is_array()) throw std::runtime_error("version");
        auto valid=[&](const Json& team,bool saving) {
            const auto name=team.at("name").get<std::string>();
            const auto& slots=team.at("slots");
            if (name.empty() || name.size()>128 || !slots.is_array() || slots.size()>32)
                throw std::runtime_error("team");
            std::set<std::string> ids;
            for (const auto& slot:slots)
            {
                if (slot.is_null()) continue;
                const auto id=slot.at("id").get<std::string>();
                const auto& level=slot.at("portray");
                if (slot.contains("psychube") && (!slot.at("psychube").is_string() ||
                    slot.at("psychube").get<std::string>().size()>128)) throw std::runtime_error("psychube");
                if (id.empty() || !ids.insert(id).second || !level.is_number_integer() || level<0 || level>5 ||
                    (saving && (!catalog.characters.contains(id) || catalog.characters.at(id).team!="ally")))
                    throw std::runtime_error("slot");
            }
            if (ids.empty()) throw std::runtime_error("empty");
        };
        std::set<std::string> names;
        for (const auto& team:teams)
        {
            valid(team,false);
            if (!names.insert(team.at("name").get<std::string>()).second) throw std::runtime_error("duplicate");
        }
        if (request.at("type")=="formation_save")
        {
            const auto& team=request.at("team");
            valid(team,true);
            auto it=std::find_if(teams.begin(),teams.end(),[&](const auto& row){return row.at("name")==team.at("name");});
            if (it!=teams.end())
            {
                if (!request.contains("previous") || request.at("previous")!=*it)
                    throw std::runtime_error("conflict");
                *it=team;
            }
            else if (request.contains("previous")) throw std::runtime_error("conflict");
            else teams.push_back(team);
            auto bytes=db.dump(2);
            if (bytes.size()>4194304) throw std::runtime_error("size");
            std::filesystem::create_directories(dir);
            std::ofstream out(temp,std::ios::binary|std::ios::trunc);
            out<<bytes;
            out.close();
            if (!out || !MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("write");
            reply["saved"]=team.at("name");
        }
        reply["teams"]=teams;
        reply["ok"]=true;
    }
    catch (const std::exception& e)
    {
        reply["error"]=std::string(e.what())=="conflict" ? "同名编队已存在或已变动，请重新读取后选择覆盖。" :
            "无法读写 saves/formations.json，请检查文件格式和权限。原文件未改动。";
    }
    return reply;
}
