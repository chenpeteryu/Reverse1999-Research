#include "re1999/package_logic.hpp"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>
extern "C" {
#include "../../../third_party/lua/lua.h"
#include "../../../third_party/lua/lauxlib.h"
#include "../../../third_party/lua/lualib.h"
}

namespace re1999::battle::local::packages
{
namespace
{
constexpr size_t maxMemory=4*1024*1024;
struct Input { size_t used=0; const Json *context=nullptr,*state=nullptr; int ticks=0; };
void* Allocate(void* user,void* ptr,size_t oldSize,size_t newSize)
{
    auto& used=static_cast<Input*>(user)->used;
    const auto base=used-(ptr?oldSize:0);
    if (!newSize) { std::free(ptr); used=base; return nullptr; }
    if (newSize>maxMemory-base) return nullptr;
    void* result=std::realloc(ptr,newSize);
    if (result) used=base+newSize;
    return result;
}
void Limit(lua_State* vm,lua_Debug*)
{
    void* data=nullptr;
    lua_getallocf(vm,&data);
    if (++static_cast<Input*>(data)->ticks>=100) luaL_error(vm,"instruction limit");
}
using Vm=std::unique_ptr<lua_State,decltype(&lua_close)>;
Vm Open(Input& input)
{
    Vm vm(lua_newstate(Allocate,&input,12345),lua_close);
    if (!vm) throw std::runtime_error("SCRIPT_MEMORY");
    return vm;
}
// Called only inside a Lua protected call. Values are copied, never userdata.
void Push(lua_State* vm,const Json& v,int depth)
{
    if (depth>24 || !lua_checkstack(vm,6)) luaL_error(vm,"input depth");
    if (v.is_null()) lua_pushnil(vm);
    else if (v.is_boolean()) lua_pushboolean(vm,v.get<bool>());
    else if (v.is_number_integer()) lua_pushinteger(vm,v.get<lua_Integer>());
    else if (v.is_number()) lua_pushnumber(vm,v.get<double>());
    else if (v.is_string()) {
        const auto& text=v.get_ref<const std::string&>();
        lua_pushlstring(vm,text.data(),text.size());
    } else {
        lua_newtable(vm);
        if (v.is_array()) {
            lua_Integer n=0;
            for (const auto& item:v) { Push(vm,item,depth+1); lua_rawseti(vm,-2,++n); }
        } else {
            for (auto it=v.begin();it!=v.end();++it) {
                lua_pushlstring(vm,it.key().data(),it.key().size());
                Push(vm,it.value(),depth+1);
                lua_rawset(vm,-3);
            }
        }
    }
}
int Prepare(lua_State* vm)
{
    void* data=nullptr;
    lua_getallocf(vm,&data);
    auto& input=*static_cast<Input*>(data);
    Push(vm,*input.context,0); lua_setglobal(vm,"ctx");
    Push(vm,*input.state,0); lua_setglobal(vm,"state");
    luaopen_math(vm);
    lua_pushnil(vm); lua_setfield(vm,-2,"random");
    lua_pushnil(vm); lua_setfield(vm,-2,"randomseed");
    lua_setglobal(vm,"math");
    return 0;
}
std::string Text(lua_State* vm,int index,size_t& bytes)
{
    size_t n=0;
    const char* str=lua_tolstring(vm,index,&n);
    if (!str || n>bytes) throw std::runtime_error("SCRIPT_TEXT_LIMIT");
    bytes-=n;
    return {str,n};
}
Json Read(lua_State* vm,int depth,int& nodes,size_t& bytes)
{
    if (++nodes>2048 || depth>12) throw std::runtime_error("SCRIPT_RESULT_LIMIT");
    switch (lua_type(vm,-1)) {
    case LUA_TBOOLEAN: return lua_toboolean(vm,-1)!=0;
    case LUA_TNUMBER:
        if (lua_isinteger(vm,-1)) return lua_tointeger(vm,-1);
        if (!std::isfinite(lua_tonumber(vm,-1))) throw std::runtime_error("SCRIPT_NUMBER");
        return lua_tonumber(vm,-1);
    case LUA_TSTRING: return Text(vm,-1,bytes);
    case LUA_TTABLE: {
        const auto n=lua_rawlen(vm,-1);
        if (n>2048) throw std::runtime_error("SCRIPT_ARRAY_LIMIT");
        Json value=n?Json::array():Json::object();
        if (n) for (size_t i=0;i<n;++i) value.push_back(nullptr);
        lua_pushnil(vm);
        while (lua_next(vm,-2)) {
            if (n) {
                const auto slot=lua_tointeger(vm,-2);
                if (!lua_isinteger(vm,-2) || slot<1 || static_cast<size_t>(slot)>n)
                    throw std::runtime_error("SCRIPT_ARRAY_KEYS");
                value.at(static_cast<size_t>(slot-1))=Read(vm,depth+1,nodes,bytes);
            } else {
                if (lua_type(vm,-2)!=LUA_TSTRING) throw std::runtime_error("SCRIPT_OBJECT_KEYS");
                const auto key=Text(vm,-2,bytes);
                value[key]=Read(vm,depth+1,nodes,bytes);
            }
            lua_pop(vm,1);
        }
        if (n) for (const auto& item:value) if (item.is_null()) throw std::runtime_error("SCRIPT_SPARSE_ARRAY");
        return value;
    }
    default: throw std::runtime_error("SCRIPT_RESULT_TYPE");
    }
}
void Compile(lua_State* vm,const std::string& code)
{
    if (luaL_loadbufferx(vm,code.data(),code.size(),"logic.lua","t")!=LUA_OK)
        throw std::runtime_error("SCRIPT_COMPILE_ERROR");
}
}

bool ValidKey(const std::string& id)
{
    return !id.empty() && id.size()<=48 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
}
Json LoadProgram(const std::filesystem::path& directory,const Json& spec)
{
    const auto path=directory/"logic.lua";
    if (spec.at("script")!="logic.lua" || (spec.contains("signals") && !spec.at("signals").is_array()))
        throw std::runtime_error("INVALID_SCRIPT_SPEC");
    const auto signals=spec.value("signals",Json::array());
    for (const auto& event:signals) if (!event.is_string()) throw std::runtime_error("INVALID_SIGNAL");
    const auto utf8=path.u8string();
    return {{"path",std::string(utf8.begin(),utf8.end())},{"signals",signals}};
}

void Materialize(Json& program)
{
    if (program.contains("code")) return;
    const auto raw=program.at("path").get<std::string>();
    const std::filesystem::path path(std::u8string(raw.begin(),raw.end()));
    if (std::filesystem::is_symlink(path.parent_path()) || std::filesystem::is_symlink(path) ||
        !std::filesystem::is_regular_file(path) || std::filesystem::file_size(path)>65536)
        throw std::runtime_error("INVALID_SCRIPT_PATH");
    std::ifstream file(path,std::ios::binary);
    std::string code((std::istreambuf_iterator<char>(file)),{});
    if (code.empty() || code.size()>65536) throw std::runtime_error("SCRIPT_SIZE");
    program["code"]=std::move(code);
}

Json Execute(const Json& program,const Json& context,const Json& state)
{
    Input input{0,&context,&state,0};
    auto vm=Open(input);
    auto* L=vm.get();
    Compile(L,program.at("code").get_ref<const std::string&>());
    lua_pushcfunction(L,Prepare);
    if (lua_pcall(L,0,0,0)!=LUA_OK) throw std::runtime_error("SCRIPT_INPUT_LIMIT");
    lua_sethook(L,Limit,LUA_MASKCOUNT,1000);
    if (lua_pcall(L,0,1,0)!=LUA_OK) throw std::runtime_error(input.ticks>=100?"SCRIPT_STEP_LIMIT":"SCRIPT_RUNTIME_ERROR");
    if (lua_isnil(L,-1)) return Json::object();
    if (!lua_checkstack(L,64)) throw std::runtime_error("SCRIPT_MEMORY");
    int nodes=0;
    size_t bytes=32768;
    auto out=Read(L,0,nodes,bytes);
    if (!out.is_object() || out.dump().size()>65536) throw std::runtime_error("SCRIPT_OUTPUT");
    for (const auto& item:out.items()) if (item.key()!="state" && item.key()!="ops" && item.key()!="payment")
        throw std::runtime_error("SCRIPT_OUTPUT_FIELD");
    return out;
}
}
