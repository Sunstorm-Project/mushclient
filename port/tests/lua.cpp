extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
#include <cstdio>
#include <cstring>
#if defined(__sun)
static_assert(sizeof(void *) == 4 && sizeof(long) == 4,
              "The Solaris target must retain its ILP32 ABI");
static_assert(sizeof(lua_Integer) == 4,
              "Lua's public integer API must retain its 32-bit ABI");
#endif
int CallLuaWithTraceBack(lua_State *, int, int);

static bool run(lua_State *L, const char *code, bool expectError = false)
{
    lua_settop(L, 0);
    int rc = luaL_loadbuffer(L, code, std::strlen(code), "Lua regression");
    if (!rc) rc = CallLuaWithTraceBack(L, 0, 0);
    if ((rc != 0) != expectError) {
        std::fprintf(stderr, "Lua regression: %s\n", lua_tostring(L, -1));
        return false;
    }
    return true;
}
int main()
{
    lua_State *L = luaL_newstate();
    if (!L) return 1;
    luaL_openlibs(L);
    bool ok = run(L,
        "assert(_VERSION == 'Lua 5.1'); "
        "assert(math.mod == nil, 'legacy math.mod exposed'); "
        "local ok,err=pcall(string.gfind); "
        "assert(not ok and err:find('renamed'), 'legacy string.gfind enabled'); "
        "assert(string.format('%d', 1099511627776) == '1099511627776', '64-bit integer format'); "
        "local legacy=loadstring('return function(...) return arg end')(); "
        "assert(legacy(1,2) == nil, 'implicit vararg table exposed'); "
        "local f=loadstring('return function(...) return arg, select(\"#\", ...) end')(); "
        "local a,n=f(1,nil,3); assert(a == nil and n == 3); "
        "local s='a'..string.char(0)..'b'; assert(#s == 3 and s:byte(3) == 98); "
        "module('ported.test', package.seeall); function add(a,b) return a+b end; "
        "assert(ported.test.add(2,3) == 5)");
    ok = ok && run(L, "local function inner() error('TRACE_MARKER') end; inner()", true);
    if (ok) {
        const char *error = lua_tostring(L, -1);
        ok = error && std::strstr(error, "TRACE_MARKER") && std::strstr(error, "stack traceback");
    }
    // The original helper deliberately falls back to pcall when scripts alter
    // debug or debug.traceback. Exercise both branches with the real VM.
    ok = ok && run(L, "debug.traceback=false; error('NO_TRACEBACK')", true);
    ok = ok && run(L, "debug=false; error('NO_DEBUG')", true);
    ok = ok && run(L, "assert(6*7 == 42)");
    lua_close(L);
    if (!ok) return 1;
    std::puts("Original Lua VM/configuration and protected-call regressions passed");
    return 0;
}
