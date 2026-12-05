#include "engine.h"
extern "C" {
int luaopen_rex(lua_State *);
int luaopen_bits(lua_State *);
int luaopen_compress(lua_State *);
int luaopen_lpeg(lua_State *);
int luaopen_lsqlite3(lua_State *);
int luaopen_bc(lua_State *);
}
namespace mushworld {
CScriptEngine::CScriptEngine(WorldOptions &doc):CScriptEngine(&doc,"lua") {}
CScriptEngine::CScriptEngine(WorldOptions *doc,const CString &language):m_pDoc(doc),m_strLanguage(language) {}
bool CScriptEngine::CreateScriptEngine() {
    if(L)return false;
    if(m_strLanguage.CompareNoCase("Lua")!=0){
        m_pDoc->ColourNote("white","red","This Solaris build currently supports Lua scripting; the selected language is not available.");
        return true;
    }
    L=luaL_newstate();
    if(!L)return true;
    luaL_openlibs(L);
    lua_pushlightuserdata(L,m_pDoc);
    lua_setfield(L,LUA_REGISTRYINDEX,"mushclient.document");
    CallLuaCFunction(L,RegisterNativeLuaRoutines);
    CallLuaCFunction(L,luaopen_rex);
    CallLuaCFunction(L,luaopen_bits);
    CallLuaCFunction(L,luaopen_compress);
    CallLuaCFunction(L,RegisterSpellUtilities);
    CallLuaCFunction(L,luaopen_bc);
    CallLuaCFunction(L,luaopen_lsqlite3);
    CallLuaCFunction(L,luaopen_lpeg);
    CallLuaCFunction(L,luaopen_progress_dialog);
    lua_settop(L,0);
    InitializeLuaCompletion(L);
    CallLuaCFunction(L,DisableDLLs);
    InitializeLuaEnvironment(*this);
    return false;
}
CScriptEngine::~CScriptEngine() { CloseLua(); }
void BindLuaCallbacks(WorldOptions &doc) {
    doc.onPluginClosing=CloseNativePlugin;
    doc.onAliasScript=[&doc](CAlias *alias,const CString &text){return doc.InvokeLuaAlias(alias,text);};
    doc.onTriggerScript=[&doc](CTrigger *trigger,const CString &text,CPaneLine &line){doc.InvokeLuaTrigger(trigger,text,line);};
    doc.onTimerScript=[&doc](CTimer *timer,const CString &name){return doc.InvokeLuaTimer(timer,name);};
}
bool InvokeWorldHandler(WorldOptions &doc,DISPID &dispatch,const CString &name,
                        LPCTSTR type,LPCTSTR reason,list<double> numbers,list<string> strings,
                        map<string,string> *arguments,bool wantResult) {
    struct Restore {WorldOptions &doc;CPlugin *plugin;~Restore(){doc.m_CurrentPlugin=plugin;}} restore{doc,doc.m_CurrentPlugin};
    doc.m_CurrentPlugin=nullptr;
    if(!doc.m_ScriptEngine||!doc.SeeIfHandlerCanExecute(name))return false;
    long count=0;bool result=false;
    doc.m_ScriptEngine->ExecuteLua(dispatch,name,eWorldAction,type,reason,numbers,strings,count,
                                   nullptr,arguments,nullptr,wantResult?&result:nullptr);
    return result;
}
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
