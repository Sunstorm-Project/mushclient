extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
int luaopen_bc(lua_State *);
}
#include <cstdio>
#include <cstring>
void CallLuaCFunction(lua_State *,lua_CFunction);
int CallLuaWithTraceBack(lua_State *,int,int);
static lua_State *open(){lua_State *L=luaL_newstate();if(L){luaL_openlibs(L);CallLuaCFunction(L,luaopen_bc);lua_settop(L,0);}return L;}
static bool run(lua_State *L,const char *code){int rc=luaL_loadbuffer(L,code,std::strlen(code),"Original bc regression");
    if(!rc)rc=CallLuaWithTraceBack(L,0,0);
    if(rc)std::fprintf(stderr,"bc regression: %s\n",lua_tostring(L,-1));
    return rc==0;}
int main(){
    lua_State *first=open();if(!first)return 1;
    bool ok=run(first,R"lua(
assert(require('bc')==bc and bc.version:find('GNU bc'))
assert(bc.digits()==0)
local n=bc.number('340282366920938463463374607431768211456')
assert(bc.tostring(bc.pow(2,128))==tostring(n))
assert(tostring(n+1)=='340282366920938463463374607431768211457')
assert(bc.compare(n,n+1)<0 and n<n+1 and n==bc.pow(2,128))
assert(tostring(bc.mul('12345678901234567890',9))=='111111110111111111010')
local q,r=bc.divmod(17,5);assert(tostring(q)=='3' and tostring(r)=='2' and tostring(bc.mod(17,5))=='2')
assert(tostring(bc.powmod(2,10,17))=='4')
assert(bc.iszero(bc.sub(n,n)) and bc.isneg(-n) and tostring(bc.neg(-n))==tostring(n))
assert(bc.tonumber(bc.sqrt(144))==12)
assert(bc.digits(6)==0 and tostring(bc.div(1,3))=='0.333333')
assert(bc.tonumber(bc.trunc('1.234567',3))==1.234)
assert(not pcall(bc.add,{},1))
assert(select('#',bc.div(1,0))==0)
shared=bc.number('12345678901234567890')
collectgarbage('collect')
)lua");
    lua_State *second=open();if(!second){lua_close(first);return 1;}
    ok=ok&&run(second,"assert(bc.digits()==6); bc.digits(0); other=bc.number('17'); assert(tostring(other*other)=='289')");
    ok=ok&&run(first,"assert(bc.digits()==0 and tostring(shared+1)=='12345678901234567891')");
    lua_close(first);
    ok=ok&&run(second,"assert(tostring(other*other)=='289'); collectgarbage('collect')");
    lua_close(second);
    lua_State *third=open();if(!third)return 1;
    ok=ok&&run(third,"assert(tostring(bc.pow(2,128))=='340282366920938463463374607431768211456')");
    lua_close(third);
    if(ok)std::puts("Original Lua arbitrary-precision module regression passed");
    return ok?0:1;
}
