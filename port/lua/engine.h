// Native lifetime and error-reporting boundary for the original Lua dispatcher.
#pragma once
#include "../xml/world.h"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
int CallLuaWithTraceBack(lua_State *, int, int);
namespace mushworld {
class CScriptEngine : public NativeScriptEngine {
public:
    WorldOptions *m_pDoc;
    lua_State *L=nullptr;
    explicit CScriptEngine(WorldOptions &);
    ~CScriptEngine() override;
    CScriptEngine(const CScriptEngine &)=delete;
    CScriptEngine &operator=(const CScriptEngine &)=delete;
    bool Parse(const CString &code,const CString &what) override { return ParseLua(code,what); }
    bool ParseLua(const CString &,const CString &);
    DISPID GetLuaDispid(const CString &);
    void CloseLua();
    bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
                    list<double> &,list<string> &,long &,const t_regexp *,
                    map<string,string> *,CPaneLine *,bool *);
    bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
                    CString,long &,CString &);
};
void LuaError(lua_State *,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,WorldOptions *);
int RegisterNativeLuaRoutines(lua_State *);
}
