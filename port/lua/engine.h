// Native lifetime and error-reporting boundary for the original Lua dispatcher.
#pragma once
#include "../xml/world.h"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
int CallLuaWithTraceBack(lua_State *, int, int);
void CallLuaCFunction(lua_State *,lua_CFunction);
namespace mushworld {
void LoadTranslator(const CString &path);
bool TranslatorLoaded();
void init_genrand(unsigned long seed);
void init_by_array(unsigned long seeds[],int count);
class CScriptEngine : public NativeScriptEngine {
public:
    WorldOptions *m_pDoc;
    CString m_strLanguage;
    lua_State *L=nullptr;
    explicit CScriptEngine(WorldOptions &);
    CScriptEngine(WorldOptions *,const CString &);
    ~CScriptEngine() override;
    CScriptEngine(const CScriptEngine &)=delete;
    CScriptEngine &operator=(const CScriptEngine &)=delete;
    bool Parse(const CString &code,const CString &what) override { return ParseLua(code,what); }
    bool ParseLua(const CString &,const CString &);
    DISPID GetLuaDispid(const CString &);
    DISPID GetDispid(const CString &name) override {return GetLuaDispid(name);}
    bool IsLua() override {return L!=nullptr;}
    bool CreateScriptEngine() override;
    void CloseLua();
    void SetTriggerStyleRuns(CPaneLine &) override;
    bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
                    list<double> &,list<string> &,long &,const t_regexp *,
                    map<string,string> *,CPaneLine *,bool *);
    bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
                    CString,long &,CString &);
};
void LuaError(lua_State *,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,WorldOptions *);
int RegisterNativeLuaRoutines(lua_State *);
void BindLuaCallbacks(WorldOptions &);
void CloseNativePlugin(CPlugin &);
bool GetNestedFunction(lua_State *,const char *,bool);
int DisableDLLs(lua_State *);
void InitializeLuaEnvironment(CScriptEngine &);
int luaopen_progress_dialog(lua_State *);
int RegisterSpellUtilities(lua_State *);
int NativeSpellPrompt(lua_State *);
class SpellInvocation {
public:
    explicit SpellInvocation(WorldOptions &);
    ~SpellInvocation();
    void Reset();
    lua_State *state=nullptr;
    SpellInvocation(const SpellInvocation &)=delete;
    SpellInvocation &operator=(const SpellInvocation &)=delete;
private:
    bool acquired=false;
};
void InitializeLuaCompletion(lua_State *);
CString GetSelectedFunction(CString &,int &,int &);
extern set<string> LuaFunctionsSet,LuaTablesSet;
bool InvokeWorldHandler(WorldOptions &,DISPID &,const CString &,LPCTSTR,LPCTSTR,
                        list<double> numbers={},list<string> strings={},
                        map<string,string> *arguments=nullptr,bool wantResult=false);
}
