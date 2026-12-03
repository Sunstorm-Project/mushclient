#include "engine.h"
#include "../solaris/startup.h"
#include <memory>
#include <stdexcept>
using namespace mushworld;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try {
    WorldOptions world;std::string error;
    world.onScriptError=[&](const CString &text){error=text.str();};
    CScriptEngine engine(world);
    require(!engine.ParseLua("callbacks={}; function callbacks.trigger(n,s,w,extra,styles) "
        "assert(n==17 and s=='say torch'); assert(w[0]=='say torch' and w[1]=='torch' and w.item=='torch'); "
        "assert(extra.context=='world'); assert(#styles==1 and styles[1].text=='torch'); "
        "assert(styles[1].length==5 and styles[1].textcolour==255 and styles[1].backcolour==0 and styles[1].style==1); "
        "return false end; function callbacks.transform(s) return s..string.char(0)..'done' end; "
        "function callbacks.zero() return 0 end; function callbacks.yes() return true end; "
        "function callbacks.fail() error('CALLBACK_ERROR') end", "Callback definitions"),"script definitions");
    require(engine.GetLuaDispid("callbacks.trigger")==1,"original dotted function lookup");
    require(engine.GetLuaDispid("callbacks.nope")==DISPID_UNKNOWN,"missing function lookup");
    require(engine.GetLuaDispid("callbacks.trigger.invalid")==DISPID_UNKNOWN,"function is not a nested table");
    require(lua_gettop(engine.L)==0,"lookup clears Lua stack");
    std::unique_ptr<t_regexp> regexp(regcomp("^say (?<item>.*)$"));
    require(mushregexp::regexec(regexp.get(),"say torch"),"capture setup");
    list<double> numbers{17};list<string> strings{"say torch"};map<string,string> table{{"context","world"}};
    CPaneLine line;line.AddStyle(CPaneStyle("torch",255,0,1));
    DISPID dispatch=1;long count=0;bool result=true;world.m_iNoteStyle=4;
    require(!engine.ExecuteLua(dispatch,"callbacks.trigger",eTriggerFired,"trigger","test",
        numbers,strings,count,regexp.get(),&table,&line,&result),"original wildcard/style callback");
    require(!result&&count==1&&dispatch==1,"boolean result and invocation count");
    require(world.m_iNoteStyle==4&&world.m_iCurrentActionSource==eUnknownActionSource,"style/action restored");
    require(lua_gettop(engine.L)==0&&world.m_iScriptTimeTaken>0,"stack cleanup and real script timing");
    CString transformed;
    require(!engine.ExecuteLua(dispatch,"callbacks.transform",eUserTyping,"alias","test",
        "input",count,transformed),"string-result overload");
    require(transformed.GetLength()==10&&transformed.str()==std::string("input\0done",10),"binary string result preserved");
    numbers.clear();strings.clear();
    require(!engine.ExecuteLua(dispatch,"callbacks.zero",eDontChangeAction,"plugin","test",
        numbers,strings,count,nullptr,nullptr,nullptr,&result)&&!result,"numeric zero means false");
    PluginImportContext plugin;world.m_CurrentPlugin=&plugin;
    require(!engine.ExecuteLua(dispatch,"callbacks.yes",eDontChangeAction,"plugin","test",
        numbers,strings,count,nullptr,nullptr,nullptr,&result)&&result,"boolean true result");
    require(plugin.m_iScriptTimeTaken>0,"plugin-context script timing");world.m_CurrentPlugin=nullptr;
    long before=count;
    require(engine.ExecuteLua(dispatch,"callbacks.fail",eTriggerFired,"trigger","test",
        numbers,strings,count,nullptr,nullptr,nullptr,nullptr),"callback error returned");
    require(dispatch==DISPID_UNKNOWN&&count==before&&error.find("CALLBACK_ERROR")!=std::string::npos&&
        error.find("stack traceback")!=std::string::npos,"error disables routine and reports traceback");
    require(!engine.ExecuteLua(dispatch,"callbacks.yes",eTriggerFired,"trigger","test",
        numbers,strings,count,nullptr,nullptr,nullptr,nullptr)&&count==before,"disabled callback skipped");
    require(engine.ParseLua("function broken(","Bad source")&&error.find("Compile error")!=std::string::npos,"compile error notification");
    require(!engine.ParseLua("assert(2+2==4)","Recovery"),"parse recovers after error");
    world.m_ScriptEngine=&engine;CString extra;
    world.SendTo(eSendToScript,"inline_marker=42",false,false,"Inline script","",extra);
    require(!engine.Parse("assert(inline_marker==42)","Inline result"),"original SendTo reaches real world engine");
    {
        PluginImportContext context;CScriptEngine pluginEngine(world);
        context.m_ScriptEngine=&pluginEngine;world.m_CurrentPlugin=&context;
        world.SendTo(eSendToScript,"plugin_marker=17; assert(inline_marker==nil)",false,false,"Plugin inline","",extra);
        require(!pluginEngine.Parse("assert(plugin_marker==17)","Plugin result"),"original SendTo selects plugin engine");
        world.m_CurrentPlugin=nullptr;
        require(!engine.Parse("assert(plugin_marker==nil and inline_marker==42)","World isolation"),"independent Lua states");
    }
    world.m_ScriptEngine=nullptr;
    engine.CloseLua();engine.CloseLua();
    require(engine.L==nullptr&&engine.GetLuaDispid("callbacks.yes")==DISPID_UNKNOWN,"idempotent close");
    puts("Original MUSHclient Lua dispatch regression passed");return 0;
 }catch(const std::exception &e){fprintf(stderr,"Script regression: %s\n",e.what());return 1;}
}
