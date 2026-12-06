#include "engine.h"
#include <sys/stat.h>
#include <cerrno>
extern "C" {
int luaopen_rex(lua_State *);
int luaopen_bits(lua_State *);
int luaopen_compress(lua_State *);
int luaopen_lpeg(lua_State *);
int luaopen_lsqlite3(lua_State *);
int luaopen_bc(lua_State *);
}
namespace mushworld {
namespace {
std::unique_ptr<lua_State,decltype(&lua_close)> translator(nullptr,lua_close);

CString translatedMessage(const char *text){
    lua_State *state=translator.get();
    const int top=lua_gettop(state);
    lua_pushliteral(state,"messages");
    lua_rawget(state,LUA_GLOBALSINDEX);
    CString result(text);
    if(lua_istable(state,-1)){
        lua_pushstring(state,text);
        lua_rawget(state,-2);
        if(const char *translation=lua_tostring(state,-1))
            if(*translation)result=translation;
    }
    lua_settop(state,top);
    return result;
}
}

void LoadTranslator(const CString &path){
    mushregexp::translateMessage=nullptr;
    translator.reset();
    struct stat file{};
    if(path.IsEmpty() || stat(path,&file)!=0 || !S_ISREG(file.st_mode))return;
    translator.reset(luaL_newstate());
    if(!translator)return;
    lua_State *state=translator.get();
    luaL_openlibs(state);
    CallLuaCFunction(state,luaopen_rex);
    CallLuaCFunction(state,luaopen_bits);
    CallLuaCFunction(state,luaopen_compress);
    CallLuaCFunction(state,luaopen_bc);
    CallLuaCFunction(state,luaopen_lpeg);
    lua_settop(state,0);

    // Locale scripts are shipped with the application. Keep their runtime
    // independent of the world scripting and native-module settings.
    const char sandbox[]=
        "os = { date=os.date, time=os.time, setlocale=os.setlocale, "
        "clock=os.clock, difftime=os.difftime }; "
        "io, package, require, module, loadfile, dofile, debug = nil";
    if(luaL_loadbuffer(state,sandbox,sizeof(sandbox)-1,"localization sandbox") ||
       lua_pcall(state,0,0,0) || luaL_loadfile(state,path) || lua_pcall(state,0,0,0)){
        const char *error=lua_tostring(state,-1);
        std::fprintf(stderr,"MUSHclient: localization %s: %s\n",path.str().c_str(),
                     error?error:"Lua initialization failed");
        translator.reset();
        return;
    }
    mushregexp::translateMessage=translatedMessage;
}

bool TranslatorLoaded(){return bool(translator);}

long WorldOptions::TranslateDebug(LPCTSTR message){
    lua_State *state=translator.get();
    if(!state)return 1;
    lua_pushliteral(state,"Debug");
    lua_rawget(state,LUA_GLOBALSINDEX);
    if(!lua_isfunction(state,-1)){
        lua_pop(state,1);
        return 2;
    }
    lua_pushstring(state,message);
    if(lua_pcall(state,1,0,0)){
        lua_pop(state,1);
        return 3;
    }
    return 0;
}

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

namespace {
std::unique_ptr<lua_State,decltype(&lua_close)> spellLua(nullptr,lua_close);
CString spellAssets,spellStorage;
bool spellBusy=false;

void setSpellDocument(lua_State *L,WorldOptions *doc){
    if(doc)lua_pushlightuserdata(L,doc);
    else lua_pushnil(L);
    lua_setfield(L,LUA_REGISTRYINDEX,"mushclient.document");
}
}

SpellInvocation::SpellInvocation(WorldOptions &doc){
    if(spellBusy || doc.spellAssetsDirectory.IsEmpty() || doc.spellStateDirectory.IsEmpty())return;
    spellBusy=acquired=true;
    if(spellAssets!=doc.spellAssetsDirectory || spellStorage!=doc.spellStateDirectory)spellLua.reset();
    if(spellLua){
        state=spellLua.get();
        setSpellDocument(state,&doc);
        return;
    }
    const CString directory=RemoveFinalSlash(doc.spellStateDirectory);
    if(::mkdir(directory,0700)!=0 && errno!=EEXIST){
        if(doc.onScriptError)doc.onScriptError("Cannot create user spelling directory: "+directory);
        return;
    }
    struct stat storage{};
    if(::stat(directory,&storage)!=0 || !S_ISDIR(storage.st_mode)){
        if(doc.onScriptError)doc.onScriptError("Cannot open user spelling directory: "+directory);
        return;
    }
    spellLua.reset(luaL_newstate());
    if(!spellLua)return;
    lua_State *L=spellLua.get();
    luaL_openlibs(L);
    setSpellDocument(L,&doc);
    CallLuaCFunction(L,RegisterSpellUtilities);
    CallLuaCFunction(L,luaopen_lsqlite3);
    CallLuaCFunction(L,luaopen_progress_dialog);
    CallLuaCFunction(L,DisableDLLs);
    lua_pushstring(L,doc.spellAssetsDirectory);
    lua_setglobal(L,"mushclient_spell_assets");
    lua_pushstring(L,doc.spellStateDirectory);
    lua_setglobal(L,"mushclient_spell_state");
    lua_settop(L,0);
    const CString source=doc.spellAssetsDirectory+"spellchecker.lua";
    if(luaL_loadfile(L,source) || CallLuaWithTraceBack(L,0,0)){
        LuaError(L,"Spell checker error","spellchecker.lua","initialization","", &doc);
        spellLua.reset();
        return;
    }
    lua_getglobal(L,"spellcheck");
    const bool hasChecker=lua_isfunction(L,-1);
    lua_pop(L,1);
    if(!hasChecker){
        if(doc.onScriptError)doc.onScriptError("spellchecker.lua did not define spellcheck");
        spellLua.reset();
        return;
    }
    spellAssets=doc.spellAssetsDirectory;
    spellStorage=doc.spellStateDirectory;
    state=L;
}

SpellInvocation::~SpellInvocation(){
    if(!acquired)return;
    if(state){
        lua_settop(state,0);
        setSpellDocument(state,nullptr);
    }
    spellBusy=false;
}

void SpellInvocation::Reset(){
    spellLua.reset();
    state=nullptr;
}

int NativeSpellPrompt(lua_State *L){
    const char *word=luaL_checkstring(L,1);
    const bool suggestions=lua_gettop(L)>=2 && !lua_isnil(L,2);
    if(suggestions)luaL_checktype(L,2,LUA_TTABLE);
    int count=0;
    if(suggestions){
        for(;;){
            lua_rawgeti(L,2,count+1);
            if(lua_isnil(L,-1)){lua_pop(L,1);break;}
            luaL_checkstring(L,-1);
            lua_pop(L,1);
            ++count;
        }
    }
    lua_getfield(L,LUA_REGISTRYINDEX,"mushclient.document");
    auto *doc=static_cast<WorldOptions*>(lua_touserdata(L,-1));
    lua_pop(L,1);
    if(doc && doc->onSpellCheckDialog){
        vector<string> candidates;
        candidates.reserve(count);
        for(int i=1;i<=count;++i){
            lua_rawgeti(L,2,i);
            candidates.emplace_back(lua_tostring(L,-1));
            lua_pop(L,1);
        }
        if(const auto choice=doc->onSpellCheckDialog(word,candidates)){
            lua_pushstring(L,choice->first.c_str());
            lua_pushstring(L,choice->second.c_str());
            return 2;
        }
    }
    lua_pushnil(L);
    return 1;
}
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
