#include "engine.h"
namespace mushworld {
CScriptEngine::CScriptEngine(WorldOptions &doc):m_pDoc(&doc) {
    L=luaL_newstate();
    if(!L)throw std::runtime_error("Cannot create Lua state");
    luaL_openlibs(L);
    lua_pushlightuserdata(L,m_pDoc);
    lua_setfield(L,LUA_REGISTRYINDEX,"mushclient.document");
    RegisterNativeLuaRoutines(L);
}
CScriptEngine::~CScriptEngine() { CloseLua(); }
// Windows' Lua error dialog is replaced by the document's native notification
// hook. Keep the original protected-call error and its traceback intact.
void LuaError(lua_State *L,LPCTSTR event,LPCTSTR procedure,LPCTSTR type,
              LPCTSTR reason,WorldOptions *doc) {
    const char *detail=lua_tostring(L,-1);
    CString text=TFormat("%s: %s\n%s %s %s",event,
        detail?detail:"Lua raised a non-string error",type,procedure,reason);
    if(doc->onScriptError)doc->onScriptError(text);
    else doc->ColourNote("white","red",text);
}
}
