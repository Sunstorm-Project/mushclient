extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
int luaopen_lsqlite3(lua_State *);
}
#include <cstdio>
#include <cstring>
int CallLuaWithTraceBack(lua_State *,int,int);
void CallLuaCFunction(lua_State *,lua_CFunction);
int main(){
    lua_State *L=luaL_newstate();if(!L)return 1;luaL_openlibs(L);
    CallLuaCFunction(L,luaopen_lsqlite3);lua_settop(L,0);
    const char *code=R"lua(
assert(require('sqlite3')==sqlite3)
local s=sqlite3; local db=assert(s.open_memory())
assert(db:exec('create table big(id integer primary key); insert into big values(9007199254740993)')==s.OK)
assert(db:last_insert_rowid()=='9007199254740993','large row ID must remain exact')
for row in db:nrows('select id from big') do assert(row.id=='9007199254740993','large integer column must remain exact') end
assert(db:create_function('exact',1,function(ctx,n) assert(n=='9007199254740993');ctx:result_text(n) end)==true)
for value in db:urows('select exact(id) from big') do assert(value=='9007199254740993') end
assert(db:exec('insert into big values(9223372036854775807)')==s.OK)
assert(db:last_insert_rowid()=='9223372036854775807')
for value in db:urows('select -9223372036854775808') do assert(type(value)=='number' and value==-2^63) end
for value in db:urows('select 1152921504606846976') do assert(type(value)=='number' and value==2^60) end
assert(db:exec('create table items(id integer, name text, payload blob, weight real, optional text)')==s.OK)
local put=assert(db:prepare('insert into items values(:id,:name,:payload,:weight,:optional)'))
assert(put:bind_names{id=1,name='torch',weight=1.25}==s.OK)
local binary='x'..string.char(0)..'y';assert(put:bind_blob(3,binary)==s.OK)
assert(put:step()==s.DONE and put:reset()==s.OK)
assert(put:bind_values(2,'lamp',nil,2.5,nil)==s.OK and put:step()==s.DONE)
assert(put:finalize()==s.OK and db:changes()==1 and db:total_changes()==4)
local count=0
for row in db:nrows('select * from items order by id') do
  count=count+1;assert(row.id==count and row.optional==nil)
  if row.id==1 then assert(row.payload==binary and row.weight==1.25) end
end
assert(count==2)
assert(db:create_function('twice',1,function(ctx,n)ctx:result_number(n*2)end)==true)
for value in db:urows('select twice(21)') do assert(value==42) end
local sum=0
assert(db:create_aggregate('total_ids',1,function(ctx,n)sum=sum+n end,function(ctx)ctx:result_number(sum);sum=0 end)==true)
for value in db:urows('select total_ids(id) from items') do assert(value==3) end
assert(db:exec('begin; delete from items; rollback;')==s.OK)
for value in db:urows('select count(*) from items') do assert(value==2) end
assert(db:exec('bad sql')==s.ERROR and db:errmsg():find('syntax'))
assert(db:close()==s.OK and not db:isopen())
collectgarbage('collect')
)lua";
    int rc=luaL_loadbuffer(L,code,std::strlen(code),"Original Lua SQLite regression");
    if(!rc)rc=CallLuaWithTraceBack(L,0,0);
    if(rc)std::fprintf(stderr,"SQLite module regression: %s\n",lua_tostring(L,-1));
    lua_close(L);
    if(!rc)std::puts("Original Lua SQLite module regression passed");
    return rc?1:0;
}
