extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
int luaopen_compress(lua_State *);
}
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
void CallLuaCFunction(lua_State *,lua_CFunction);
int CallLuaWithTraceBack(lua_State *,int,int);
int main(){
    char directory[]="/tmp/mush-utils-XXXXXX";
    if(!mkdtemp(directory))return 1;
    const std::string prefix=std::string(directory)+"/";
    const char *names[]={"plain","test.dat",".hidden"};
    for(const char *name:names){FILE *file=fopen((prefix+name).c_str(),"wb");if(!file)return 2;fwrite("torch",1,5,file);fclose(file);}
    if(chmod((prefix+"test.dat").c_str(),0444)||mkdir((prefix+"subdir").c_str(),0700))return 3;
    lua_State *L=luaL_newstate();if(!L)return 4;
    luaL_openlibs(L);CallLuaCFunction(L,luaopen_compress);lua_settop(L,0);
    lua_pushstring(L,directory);lua_setglobal(L,"fixture_directory");
    const char *code=R"lua(
assert(require('utils')==utils)
assert(utils.hash('abc')=='0164b8a914cd2a5e74c4f7ff082c4d97f1edf880')
assert(utils.hash('')=='f96cea198ad1dd5617ac084a3d92c6107708c0ef')
assert(utils.tohex(utils.md5('abc'))=='900150983CD24FB0D6963F7D28E17F72')
assert(utils.tohex(utils.sha256('abc'))=='BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD')
assert(utils.tohex(utils.md5(''))=='D41D8CD98F00B204E9800998ECF8427E')
assert(utils.tohex(utils.sha256(''))=='E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855')
local binary=string.char(0,1,127,128,255)..'torch'
assert(utils.tohex(binary)=='00017F80FF746F726368')
assert(utils.fromhex('00 01 7f 80 ff 74 6f 72 63 68')==binary)
assert(not pcall(utils.fromhex,'0G'))
assert(utils.base64encode('abc')=='YWJj' and utils.base64decode('YWJj')=='abc')
assert(utils.base64decode(utils.base64encode(binary))==binary)
local wrapped=utils.base64encode(string.rep('x',200),true)
assert(wrapped:find('\n') and utils.base64decode(wrapped)==string.rep('x',200))
for _,text in ipairs({'',binary,string.rep('torch',20000)}) do
  for _,level in ipairs({-1,0,1,9}) do assert(utils.decompress(utils.compress(text,level))==text) end
end
assert(not pcall(utils.decompress,'bad compressed data'))
local fields=utils.split(',torch,,lantern,',',')
assert(#fields==5 and fields[1]=='' and fields[2]=='torch' and fields[3]=='' and fields[5]=='')
fields=utils.split('one,two,three',',',1)
assert(#fields==2 and fields[2]=='two,three')
assert(not pcall(utils.split,'a','::') and not pcall(utils.split,'a',',',-1))
local files=assert(utils.readdir(fixture_directory..'/*.*'))
assert(files.plain.size==5 and files['test.dat'].readonly and files['.hidden'].hidden)
assert(files.subdir.directory and files.subdir.size==0)
assert(type(files.plain.write_time)=='number' and type(files.plain.access_time)=='number')
assert(files.plain.create_time==nil and files.plain.archive==nil and files.plain.system==nil)
files=assert(utils.readdir(fixture_directory..'/*.dat'))
assert(files['test.dat'] and files.plain==nil)
local absent,reason=utils.readdir(fixture_directory..'/does-not-exist-*')
assert(absent==nil and reason=='File specification could not be matched')
absent,reason=utils.readdir('')
assert(absent==nil and reason=='Invalid filename specification')
)lua";
    int result=luaL_loadbuffer(L,code,strlen(code),"Original utils regression");
    if(!result)result=CallLuaWithTraceBack(L,0,0);
    if(result)std::fprintf(stderr,"Utility regression: %s\n",lua_tostring(L,-1));
    lua_close(L);
    for(const char *name:names)unlink((prefix+name).c_str());
    rmdir((prefix+"subdir").c_str());rmdir(directory);
    if(result)return 5;
    puts("Original Lua utility/hash/compression/directory regression passed");return 0;
}
