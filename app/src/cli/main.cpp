#include "re1999/engine.hpp"
#include "re1999/battle_rules.hpp"
#include "re1999/battle_replay.hpp"

#include <Windows.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace
{
struct Options
{
    std::string command;
    std::optional<std::string> appRoot;
    std::optional<std::string> stage;
    std::optional<std::string> character;
    std::optional<std::string> replay;
    bool withEvents = false;
    std::string party = "character.37";
    std::optional<std::string> output;
};

void PrintUsage(std::ostream& out)
{
    out << "Usage:\n"
        << "  re1999_cli catalog [--app-root PATH] [--out FILE]\n"
        << "  re1999_cli replay-setup --stage STAGE_ID [--party id,id] [--app-root PATH] [--out FILE]\n"
        << "  re1999_cli cards [--character ID] [--app-root PATH] [--out FILE]\n"
        << "      （客户端卡片前端规则摘要：nextSkillId/isBigSkill/默认费用/可合牌/可移动）\n"
        << "  re1999_cli replay --replay FILE [--with-events] [--app-root PATH] [--out FILE]\n"
        << "      （按 Battle Round Interface v1 回放权威回合包；失败退出 3 且不改状态）\n"
        << "  re1999_cli effects\n"
        << "      （列出回放器支持的效果类型、是否为空处理器 no-op，以及 handler/noop 计数）\n"
        << "  re1999_cli validate [--app-root PATH]\n"
        << "  re1999_cli ui state | ping | stage | formation | start-battle | init-replay\n"
        << "  re1999_cli ui deploy <characterId> [slot] | undeploy <slot> | move <from> <to>\n"
        << "  re1999_cli ui card <cardId> | uncard <slot> | submit\n"
        << "  re1999_cli ui move-card <cardId> <-1|1>\n"
        << "  re1999_cli ui move-universal <universalCardId> <targetCardId>\n"
        << "  re1999_cli ui replay <replayFile>\n"
        << "  re1999_cli ui replay-round <roundPacketFile>\n"
        << "  re1999_cli ui round-request\n"
        << "  re1999_cli ui card-rules\n"
        << "  re1999_cli ui anim <entityKey> <animation> | modal <stage|battle|close>\n"
        << "  re1999_cli ui post <json-message> | raw <json-request>\n"
        << "  (ui commands talk to a running re1999_win.exe through its local debug pipe)\n";
}

constexpr wchar_t kUiControlPipe[] = L"\\\\.\\pipe\\re1999local-control";

std::optional<re1999::Json> SendControlRequest(const re1999::Json& request)
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 30; ++attempt)
    {
        pipe = CreateFileW(kUiControlPipe, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe != INVALID_HANDLE_VALUE)
        {
            break;
        }
        if (GetLastError() == ERROR_PIPE_BUSY)
        {
            WaitNamedPipeW(kUiControlPipe, 150);
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
    }
    if (pipe == INVALID_HANDLE_VALUE)
    {
        std::cerr << "Cannot connect to re1999_win.exe control pipe. Start the app first.\n";
        return std::nullopt;
    }
    const std::string payload = request.dump() + "\n";
    DWORD written = 0;
    if (WriteFile(pipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr) == FALSE ||
        written != payload.size())
    {
        CloseHandle(pipe);
        std::cerr << "Failed to write to the app control pipe.\n";
        return std::nullopt;
    }
    std::string response;
    char buffer[8192];
    bool done = false;
    while (!done)
    {
        DWORD bytesRead = 0;
        const BOOL ok = ReadFile(pipe, buffer, sizeof(buffer), &bytesRead, nullptr);
        if (bytesRead > 0)
        {
            response.append(buffer, bytesRead);
            if (response.find('\n') != std::string::npos)
            {
                done = true;
            }
        }
        if (ok == FALSE || bytesRead == 0)
        {
            break;
        }
    }
    CloseHandle(pipe);
    try
    {
        return re1999::Json::parse(response);
    }
    catch (const std::exception& error)
    {
        std::cerr << "Invalid response from app control pipe: " << error.what() << "\n";
        return std::nullopt;
    }
}

bool PostUiControl(const std::string& action, const re1999::Json& arguments = re1999::Json::object())
{
    const auto response = SendControlRequest({
        {"command", "post"},
        {"message", {{"protocol", 1}, {"type", "control"}, {"action", action}, {"args", arguments}}},
    });
    if (!response.has_value())
    {
        return false;
    }
    if (!response->value("ok", false))
    {
        std::cerr << response->dump(2) << "\n";
        return false;
    }
    return true;
}

std::optional<re1999::Json> ReadUiState()
{
    auto response = SendControlRequest({{"command", "state"}});
    if (!response.has_value())
    {
        return std::nullopt;
    }
    if (!response->value("ok", false) || !response->value("hasState", false))
    {
        std::cerr << "The app has not reported UI state yet. " << response->dump() << "\n";
        return std::nullopt;
    }
    return response->value("state", re1999::Json::object());
}

std::optional<re1999::Json> WaitForUiState(const std::function<bool(const re1999::Json&)>& predicate,
                                           int timeoutMs = 18000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    re1999::Json last = re1999::Json::object();
    std::string initialLastAction;
    bool firstRead = true;
    while (std::chrono::steady_clock::now() < deadline)
    {
        auto state = ReadUiState();
        if (!state.has_value())
        {
            return std::nullopt;
        }
        last = *state;
        const std::string lastAction = last.value("lastAction", "");
        if (firstRead)
        {
            initialLastAction = lastAction;
            firstRead = false;
        }
        // Ignore an error left over from an earlier command; only a new error
        // reported after this command was posted should fail this wait.
        if (lastAction != initialLastAction && lastAction.rfind("error:", 0) == 0)
        {
            std::cerr << "UI control failed: " << last.dump(2) << "\n";
            return std::nullopt;
        }
        if (predicate(last))
        {
            return last;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
    }
    std::cerr << "Timed out waiting for UI state. Last state:\n" << last.dump(2) << "\n";
    return std::nullopt;
}

void PrintUiState(const re1999::Json& state)
{
    std::cout << state.dump(2) << "\n";
}

int RunUiCommand(int argc, char** argv)
{
    if (argc < 3)
    {
        PrintUsage(std::cerr);
        return 2;
    }
    const std::string action = argv[2];
    if (action == "state")
    {
        auto response = SendControlRequest({{"command", "state"}});
        if (!response.has_value())
        {
            return 4;
        }
        PrintUiState(response->value("state", re1999::Json::object()));
        return response->value("ok", false) && response->value("hasState", false) ? 0 : 3;
    }
    if (action == "ping")
    {
        auto response = SendControlRequest({{"command", "ping"}});
        if (!response.has_value())
        {
            return 4;
        }
        std::cout << response->dump(2) << "\n";
        return response->value("ok", false) ? 0 : 3;
    }
    if (action == "raw")
    {
        if (argc < 4)
        {
            std::cerr << "ui raw requires a JSON request argument\n";
            return 2;
        }
        try
        {
            auto response = SendControlRequest(re1999::Json::parse(argv[3]));
            if (!response.has_value())
            {
                return 4;
            }
            std::cout << response->dump(2) << "\n";
            return response->value("ok", false) ? 0 : 3;
        }
        catch (const std::exception& error)
        {
            std::cerr << "invalid JSON: " << error.what() << "\n";
            return 2;
        }
    }
    if (action == "post")
    {
        if (argc < 4)
        {
            std::cerr << "ui post requires a JSON message argument\n";
            return 2;
        }
        try
        {
            auto response = SendControlRequest(
                {{"command", "post"}, {"message", re1999::Json::parse(argv[3])}});
            if (!response.has_value())
            {
                return 4;
            }
            std::cout << response->dump(2) << "\n";
            return response->value("ok", false) ? 0 : 3;
        }
        catch (const std::exception& error)
        {
            std::cerr << "invalid JSON: " << error.what() << "\n";
            return 2;
        }
    }
    if (action == "stage" || action == "formation")
    {
        const std::string expected = action;
        const std::string controlAction = action == "stage" ? "show_stage" : "show_formation";
        if (!PostUiControl(controlAction))
        {
            return 4;
        }
        auto state = WaitForUiState([expected](const re1999::Json& value) {
            return value.value("screen", "") == expected &&
                   value.contains("spine") && value.at("spine").is_object() &&
                   value.at("spine").contains("actors") && !value.at("spine").at("actors").empty();
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "deploy")
    {
        if (argc < 4)
        {
            std::cerr << "ui deploy requires <characterId> [slot]\n";
            return 2;
        }
        const std::string characterId = argv[3];
        re1999::Json arguments = {{"characterId", characterId}};
        int requestedSlot = -1;
        if (argc >= 5)
        {
            try
            {
                requestedSlot = std::stoi(argv[4]);
            }
            catch (...)
            {
                std::cerr << "invalid slot\n";
                return 2;
            }
            arguments["slot"] = requestedSlot;
        }
        if (!PostUiControl("deploy", arguments))
        {
            return 4;
        }
        auto state = WaitForUiState([&](const re1999::Json& value) {
            if (!value.contains("partySlots") || !value.at("partySlots").is_array())
            {
                return false;
            }
            const auto& slots = value.at("partySlots");
            if (requestedSlot >= 0)
            {
                return requestedSlot < static_cast<int>(slots.size()) && slots.at(requestedSlot) == characterId;
            }
            for (const auto& slot : slots)
            {
                if (slot == characterId)
                {
                    return true;
                }
            }
            return false;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "undeploy")
    {
        if (argc < 4)
        {
            std::cerr << "ui undeploy requires <slot>\n";
            return 2;
        }
        int slot = -1;
        try
        {
            slot = std::stoi(argv[3]);
        }
        catch (...)
        {
            std::cerr << "invalid slot\n";
            return 2;
        }
        if (!PostUiControl("undeploy", {{"slot", slot}}))
        {
            return 4;
        }
        auto state = WaitForUiState([slot](const re1999::Json& value) {
            return value.contains("partySlots") && value.at("partySlots").is_array() &&
                   slot >= 0 && slot < static_cast<int>(value.at("partySlots").size()) &&
                   value.at("partySlots").at(slot).is_null();
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "move")
    {
        if (argc < 5)
        {
            std::cerr << "ui move requires <fromSlot> <toSlot>\n";
            return 2;
        }
        int from = -1;
        int to = -1;
        try
        {
            from = std::stoi(argv[3]);
            to = std::stoi(argv[4]);
        }
        catch (...)
        {
            std::cerr << "invalid slots\n";
            return 2;
        }
        if (!PostUiControl("move", {{"from", from}, {"to", to}}))
        {
            return 4;
        }
        auto state = WaitForUiState([from, to](const re1999::Json& value) {
            return value.value("lastAction", "") ==
                   ("move:" + std::to_string(from) + ":" + std::to_string(to));
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "start-battle")
    {
        if (!PostUiControl("start_battle")) return 4;
        const auto state=WaitForUiState([](const re1999::Json& value) {
            return value.value("screen","")=="battle" && value.value("localPhase","")=="select";
        });
        if (!state.has_value()) return 3;
        PrintUiState(*state);
        return 0;
    }
    if (action == "init-replay")
    {
        if (!PostUiControl("init_replay"))
        {
            return 4;
        }
        auto state = WaitForUiState([](const re1999::Json& value) {
            return value.value("screen", "") == "battle" &&
                   value.value("battlePhase", "") == "replay-ready" &&
                   value.contains("spine") && value.at("spine").is_object() &&
                   value.at("spine").value("actors", re1999::Json::array()).size() >= 2;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "anim")
    {
        if (argc < 5)
        {
            std::cerr << "ui anim requires <entityKey> <animation>\n";
            return 2;
        }
        const std::string entityKey = argv[3];
        const std::string animation = argv[4];
        if (!PostUiControl("play_animation", {{"entityKey", entityKey}, {"animation", animation}}))
        {
            return 4;
        }
        const std::string expectedOk = "animation:" + entityKey + ":" + animation + ":ok";
        const std::string expectedError = "animation:" + entityKey + ":" + animation + ":error";
        auto state = WaitForUiState([&](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction == expectedOk || lastAction == expectedError;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return state->value("lastAction", "") == expectedOk ? 0 : 3;
    }
    if (action == "card")
    {
        if (argc < 4)
        {
            std::cerr << "ui card requires <cardId>\n";
            return 2;
        }
        const std::string cardId = argv[3];
        if (!PostUiControl("select_card", {{"cardId", cardId}}))
        {
            return 4;
        }
        const std::string prefix = "card:select:" + cardId + ":";
        auto state = WaitForUiState([&](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction.compare(0, prefix.size(), prefix) == 0;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "uncard")
    {
        if (argc < 4)
        {
            std::cerr << "ui uncard requires <slot>\n";
            return 2;
        }
        int slot = -1;
        try
        {
            slot = std::stoi(argv[3]);
        }
        catch (...)
        {
            std::cerr << "invalid slot\n";
            return 2;
        }
        if (!PostUiControl("unselect_card", {{"slot", slot}}))
        {
            return 4;
        }
        const std::string prefix = "card:unselect:";
        auto state = WaitForUiState([&](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction.compare(0, prefix.size(), prefix) == 0;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "move-card")
    {
        if (argc < 5)
        {
            std::cerr << "ui move-card requires <cardId> <-1|1>\n";
            return 2;
        }
        const std::string cardId = argv[3];
        int direction = 0;
        try
        {
            direction = std::stoi(argv[4]);
        }
        catch (...)
        {
            std::cerr << "invalid move direction\n";
            return 2;
        }
        if (direction != -1 && direction != 1)
        {
            std::cerr << "move direction must be -1 or 1\n";
            return 2;
        }
        if (!PostUiControl("move_card", {{"cardId", cardId}, {"dir", direction}}))
        {
            return 4;
        }
        const std::string expected = "card:move:" + cardId + ":" + std::to_string(direction);
        auto state = WaitForUiState([&](const re1999::Json& value) {
            return value.value("lastAction", "") == expected;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "move-universal")
    {
        if (argc < 5)
        {
            std::cerr << "ui move-universal requires <universalCardId> <targetCardId>\n";
            return 2;
        }
        const std::string cardId = argv[3];
        const std::string targetCardId = argv[4];
        if (!PostUiControl("move_universal", {{"cardId", cardId}, {"targetCardId", targetCardId}}))
        {
            return 4;
        }
        const std::string expected = "card:move-universal:" + cardId + ":" + targetCardId;
        auto state = WaitForUiState([&](const re1999::Json& value) {
            return value.value("lastAction", "") == expected;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "submit")
    {
        if (!PostUiControl("submit_actions"))
        {
            return 4;
        }
        auto state = WaitForUiState([](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction.compare(0, 7, "submit:") == 0 && value.value("battleSubmitted", false);
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "replay")
    {
        if (argc < 4)
        {
            std::cerr << "ui replay requires a replay file\n";
            return 2;
        }
        std::ifstream file(argv[3], std::ios::binary);
        if (!file)
        {
            std::cerr << "cannot open replay file: " << argv[3] << "\n";
            return 2;
        }
        re1999::Json replay;
        try
        {
            file >> replay;
        }
        catch (const std::exception& error)
        {
            std::cerr << "invalid replay JSON: " << error.what() << "\n";
            return 2;
        }
        const auto response = SendControlRequest({{"command", "replay_file"}, {"replay", replay}});
        if (!response.has_value())
        {
            return 4;
        }
        if (!response->value("ok", false))
        {
            std::cerr << response->dump(2) << "\n";
            return 3;
        }
        const int expectedRound = response->at("state").value("round", 0);
        const std::string expectedPhase = response->at("state").value("phase", std::string());
        auto state = WaitForUiState([expectedRound, expectedPhase](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction.rfind("battle_state:", 0) == 0 &&
                   value.value("battleStateRound", -1) == expectedRound &&
                   value.value("battleStatePhase", std::string()) == expectedPhase;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "replay-round")
    {
        if (argc < 4)
        {
            std::cerr << "ui replay-round requires a round packet file\n";
            return 2;
        }
        std::ifstream file(argv[3], std::ios::binary);
        if (!file)
        {
            std::cerr << "cannot open round packet file: " << argv[3] << "\n";
            return 2;
        }
        re1999::Json packet;
        try
        {
            file >> packet;
        }
        catch (const std::exception& error)
        {
            std::cerr << "invalid round packet JSON: " << error.what() << "\n";
            return 2;
        }
        const auto response = SendControlRequest({{"command", "replay_round"}, {"packet", packet}});
        if (!response.has_value())
        {
            return 4;
        }
        if (!response->value("ok", false))
        {
            std::cerr << response->dump(2) << "\n";
            return 3;
        }
        const int expectedRound = response->at("state").value("round", 0);
        const std::string expectedPhase = response->at("state").value("phase", std::string());
        auto state = WaitForUiState([expectedRound, expectedPhase](const re1999::Json& value) {
            const std::string lastAction = value.value("lastAction", "");
            return lastAction.rfind("battle_state:", 0) == 0 &&
                   value.value("battleStateRound", -1) == expectedRound &&
                   value.value("battleStatePhase", std::string()) == expectedPhase;
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    if (action == "round-request")
    {
        auto response = SendControlRequest({{"command", "round_request"}});
        if (!response.has_value())
        {
            return 4;
        }
        std::cout << response->dump(2) << "\n";
        return response->value("ok", false) && response->value("hasRequest", false) ? 0 : 3;
    }
    if (action == "card-rules")
    {
        auto response = SendControlRequest({{"command", "card_rules"}});
        if (!response.has_value())
        {
            return 4;
        }
        std::cout << response->dump(2) << "\n";
        return response->value("ok", false) && response->value("hasBattleRuntime", false) ? 0 : 3;
    }
    if (action == "modal")
    {
        if (argc < 4)
        {
            std::cerr << "ui modal requires <stage|battle|close>\n";
            return 2;
        }
        const std::string mode = argv[3];
        if (mode == "close")
        {
            if (!PostUiControl("close_modal"))
            {
                return 4;
            }
            auto state = WaitForUiState([](const re1999::Json& value) {
                return value.value("modalOpen", true) == false;
            });
            if (!state.has_value())
            {
                return 3;
            }
            PrintUiState(*state);
            return 0;
        }
        if (mode != "stage" && mode != "battle")
        {
            std::cerr << "ui modal requires <stage|battle|close>\n";
            return 2;
        }
        if (!PostUiControl("open_modal", {{"mode", mode}}))
        {
            return 4;
        }
        auto state = WaitForUiState([&](const re1999::Json& value) {
            return value.value("modalOpen", false) && value.value("lastAction", "") == "modal:" + mode + ":open";
        });
        if (!state.has_value())
        {
            return 3;
        }
        PrintUiState(*state);
        return 0;
    }
    PrintUsage(std::cerr);
    return 2;
}

std::optional<Options> ParseOptions(int argc, char** argv)
{
    if (argc < 2)
    {
        return std::nullopt;
    }
    Options options;
    options.command = argv[1];
    for (int index = 2; index < argc; ++index)
    {
        const std::string arg = argv[index];
        const auto requireValue = [&](const char* name) -> std::optional<std::string> {
            if (index + 1 >= argc)
            {
                std::cerr << "missing value for " << name << "\n";
                return std::nullopt;
            }
            return std::string(argv[++index]);
        };
        if (arg == "--app-root")
        {
            const auto value = requireValue("--app-root");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.appRoot = *value;
        }
        else if (arg == "--stage")
        {
            const auto value = requireValue("--stage");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.stage = *value;
        }
        else if (arg == "--character")
        {
            const auto value = requireValue("--character");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.character = *value;
        }
        else if (arg == "--replay")
        {
            const auto value = requireValue("--replay");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.replay = *value;
        }
        else if (arg == "--with-events")
        {
            options.withEvents = true;
        }
        else if (arg == "--party")
        {
            const auto value = requireValue("--party");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.party = *value;
        }
        else if (arg == "--out")
        {
            const auto value = requireValue("--out");
            if (!value.has_value())
            {
                return std::nullopt;
            }
            options.output = *value;
        }
        else
        {
            std::cerr << "unknown option: " << arg << "\n";
            return std::nullopt;
        }
    }
    return options;
}

std::vector<std::string> SplitParty(const std::string& value)
{
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= value.size())
    {
        const auto comma = value.find(',', start);
        const auto item = value.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (!item.empty())
        {
            result.push_back(item);
        }
        if (comma == std::string::npos)
        {
            break;
        }
        start = comma + 1;
    }
    return result;
}

bool WriteOutput(const std::string& text, const std::optional<std::string>& path)
{
    if (!path.has_value())
    {
        std::cout << text << '\n';
        return static_cast<bool>(std::cout);
    }
    std::ofstream output(*path, std::ios::binary);
    if (!output)
    {
        std::cerr << "cannot open output file: " << *path << "\n";
        return false;
    }
    output << text << '\n';
    return static_cast<bool>(output);
}
} // namespace

int main(int argc, char** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    if (argc >= 2 && std::string(argv[1]) == "ui")
    {
        return RunUiCommand(argc, argv);
    }
    const auto options = ParseOptions(argc, argv);
    if (!options.has_value())
    {
        PrintUsage(std::cerr);
        return 2;
    }
    if (options->command == "--help" || options->command == "-h" || options->command == "help")
    {
        PrintUsage(std::cout);
        return 0;
    }
    if (options->command == "effects")
    {
        const auto supported = re1999::battle::ListSupportedEffects();
        re1999::Json rows = re1999::Json::array();
        std::int64_t noopCount = 0;
        std::int64_t playEffectCount = 0;
        std::int64_t workStateCount = 0;
        std::int64_t workPresentationCount = 0;
        for (const auto& info : supported)
        {
            rows.push_back(
                {{"effectType", info.effectType}, {"emptyHandler", info.emptyHandler}, {"kind", info.kind}});
            if (info.emptyHandler)
            {
                ++noopCount;
            }
            else if (info.kind == "workState")
            {
                ++workStateCount;
            }
            else if (info.kind == "workPresentation")
            {
                ++workPresentationCount;
            }
            else
            {
                ++playEffectCount;
            }
        }
        const re1999::Json result{
            {"format", "re1999-effect-support"},
            {"supportedCount", static_cast<std::int64_t>(supported.size())},
            {"handlerCount", static_cast<std::int64_t>(supported.size()) - noopCount},
            {"noopCount", noopCount},
            {"kindCounts",
             {{"playEffect", playEffectCount},
              {"workState", workStateCount},
              {"workPresentation", workPresentationCount},
              {"noop", noopCount}}},
            {"effects", rows},
        };
        std::cout << result.dump(2) << "\n";
        return 0;
    }
    if (options->command != "catalog" && options->command != "replay-setup" && options->command != "validate" &&
        options->command != "cards" && options->command != "replay" && options->command != "effects")
    {
        PrintUsage(std::cerr);
        return 2;
    }
    if (options->command == "replay-setup" && !options->stage.has_value())
    {
        std::cerr << "replay-setup requires --stage\n";
        return 2;
    }

    const std::filesystem::path appRoot =
        options->appRoot.has_value() ? std::filesystem::path(*options->appRoot)
                                     : re1999::Engine::FindAppRoot(argc > 0 ? argv[0] : "");
    if (appRoot.empty())
    {
        std::cerr << "cannot locate app root; use --app-root\n";
        return 4;
    }

    re1999::Engine engine;
    re1999::Diagnostics diagnostics;
    if (!engine.Load(appRoot, diagnostics))
    {
        std::cerr << re1999::Json{{"ok", false}, {"errors", diagnostics.ToJson()}}.dump(2) << "\n";
        return 2;
    }

    re1999::Json result;
    if (options->command == "catalog")
    {
        result = engine.BuildCatalogMessage();
    }
    else if (options->command == "replay-setup")
    {
        result = engine.BuildReplaySetupMessage(*options->stage, SplitParty(options->party));
        if (result.value("type", "") == "host_error")
        {
            std::cerr << result.dump(2) << "\n";
            return 3;
        }
    }
    else if (options->command == "cards")
    {
        const std::string characterId = options->character.value_or("character.37");
        const auto found = engine.Content().characters.find(characterId);
        if (found == engine.Content().characters.end())
        {
            std::cerr << "unknown character: " << characterId << "\n";
            return 3;
        }
        const auto table = re1999::battle::CardRuleTableFromCharacterJson(found->second.definition);
        re1999::Json rows = re1999::Json::array();
        for (const auto& skill : found->second.skills)
        {
            if (skill.group != "active_1" && skill.group != "active_2" && skill.group != "unique")
            {
                continue;
            }
            const auto* info = table.Find(static_cast<int>(skill.id));
            if (info == nullptr)
            {
                continue;
            }
            // Default context: no buffs, enchants, extra infos or server cardType.
            // Only the unique/ex skill is represented as SKILL3 (the cardType the
            // server normally attaches; SKILL3 maps to "skill3"/ultimate audio in
            // FightViewHandCard.lua:1065-1066).
            re1999::battle::CardState card;
            card.uid = found->second.id;
            card.skillId = info->skillId;
            card.cardType = skill.group == "unique" ? re1999::battle::enum_value::kCardTypeSkill3
                                                    : re1999::battle::enum_value::kCardTypeNone;
            const re1999::battle::CostContext context{};
            rows.push_back({
                {"id", info->skillId},
                {"name", skill.name},
                {"group", skill.group},
                {"rank", skill.rank},
                {"isBigSkill", info->isBigSkill},
                {"bigSkillPoint", info->bigSkillPoint},
                {"nextSkillId", info->nextSkillId},
                {"playCostDefault", re1999::battle::PlayActCost(card, table, context)},
                {"moveCostDefault", re1999::battle::MoveActCost(card)},
                {"canMoveDefault", re1999::battle::CanMoveCard(card)},
                {"canPlayDefault", re1999::battle::CanPlayCard(card, 0, 3)},
                {"canCombineDefault", info->nextSkillId != 0},
            });
        }
        result = {
            {"characterId", characterId},
            {"ruleset", "client-card-frontend-v1"},
            {"note", "原版客户端本地规则摘要（费用估算/合牌链/可用性），静态默认上下文：无 Buff、附魔、额外信息。非伤害或结算公式。"},
            {"skills", rows},
        };
    }
    else if (options->command == "replay")
    {
        if (!options->replay.has_value())
        {
            std::cerr << "replay requires --replay FILE\n";
            return 2;
        }
        std::ifstream input(*options->replay, std::ios::binary);
        if (!input)
        {
            std::cerr << "cannot open replay file: " << *options->replay << "\n";
            return 4;
        }
        re1999::Json replayFile;
        try
        {
            input >> replayFile;
        }
        catch (const std::exception& error)
        {
            std::cerr << "invalid replay JSON: " << error.what() << "\n";
            return 4;
        }
        const std::string stageId =
            replayFile.is_object() ? replayFile.value("stageId", std::string()) : std::string();
        std::vector<std::string> party;
        if (replayFile.is_object())
        {
            if (const auto it = replayFile.find("party"); it != replayFile.end() && it->is_array())
            {
                for (const auto& item : *it)
                {
                    if (item.is_string())
                    {
                        party.push_back(item.get<std::string>());
                    }
                }
            }
        }
        const auto issuesToJson = [](const std::vector<re1999::battle::ReplayIssue>& issues) {
            re1999::Json list = re1999::Json::array();
            for (const auto& issue : issues)
            {
                list.push_back(
                    {{"code", issue.code}, {"path", issue.path}, {"message", issue.message}});
            }
            return list;
        };
        re1999::Json preview = engine.BuildReplaySetupMessage(stageId, party);
        if (preview.value("type", std::string()) == "host_error")
        {
            re1999::Json output = {
                {"ok", false},
                {"state", re1999::Json::object()},
                {"errors",
                 re1999::Json::array({{{"code", preview.value("code", std::string())},
                                       {"path", "$.battlePreview"},
                                       {"message", preview.value("message", std::string())}}})},
                {"skipped", re1999::Json::array()},
            };
            const bool written = WriteOutput(output.dump(2), options->output);
            return written ? 3 : 4;
        }
        // Merge every character's card rule table (active_1 / active_2 / unique).
        re1999::battle::CardRuleTable merged;
        for (const auto& [characterId, character] : engine.Content().characters)
        {
            (void)characterId;
            const auto table = re1999::battle::CardRuleTableFromCharacterJson(character.definition);
            for (const auto& skill : character.skills)
            {
                if (const auto* info = table.Find(static_cast<int>(skill.id)))
                {
                    merged.Add(*info);
                }
            }
        }
        const auto replayResult = re1999::battle::ReplayBattleFile(preview, replayFile, merged);
        re1999::Json output = {
            {"ok", replayResult.ok},
            {"state", replayResult.state},
            {"errors", issuesToJson(replayResult.errors)},
            {"skipped", issuesToJson(replayResult.skipped)},
            {"ignoredFields", replayResult.ignoredFields},
        };
        if (options->withEvents)
        {
            output["events"] = replayResult.events;
        }
        const bool written = WriteOutput(output.dump(2), options->output);
        return written ? (replayResult.ok ? 0 : 3) : 4;
    }
    else
    {
        result = {
            {"ok", true},
            {"appRoot", appRoot.generic_string()},
            {"characters", engine.Content().characters.size()},
            {"stages", engine.Content().stages.size()},
            {"assets", engine.Resources().Assets().size()},
        };
    }
    return WriteOutput(result.dump(2), options->output) ? 0 : 4;
}
