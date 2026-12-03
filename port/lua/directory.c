/* Native boundary for utils.readdir; included in the original utility module.
 * Preserve the filename-keyed attribute table and nil/error result contract.
 * Solaris has no portable creation time, archive or system attribute.
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fnmatch.h>

static int getdirectory(lua_State *L) {
    const char *spec=luaL_checkstring(L,1), *slash=strrchr(spec,'/');
    const char *pattern=slash?slash+1:spec;
    size_t prefix=slash?(size_t)(slash-spec)+1:0;
    char *directory=malloc(prefix+2);
    if(!directory)return luaL_error(L,"not enough memory for directory name");
    if(prefix){memcpy(directory,spec,prefix);directory[prefix]=0;}
    else strcpy(directory,".");
    DIR *handle=opendir(directory);free(directory);
    if(!handle||!*pattern){
        if(handle)closedir(handle);
        lua_pushnil(L);lua_pushstring(L,!*pattern?"Invalid filename specification":"File specification could not be matched");return 2;
    }
    /* Win32's all-files pattern also matches extensionless names. */
    if(strcmp(pattern,"*.*")==0)pattern="*";
    lua_newtable(L);unsigned count=0;
    struct dirent *entry;
    while((entry=readdir(handle))!=NULL){
        if(fnmatch(pattern,entry->d_name,0)!=0)continue;
        char *path=malloc(prefix+strlen(entry->d_name)+1);
        if(!path){closedir(handle);return luaL_error(L,"not enough memory for directory entry");}
        memcpy(path,spec,prefix);strcpy(path+prefix,entry->d_name);
#if defined(__sun)
        struct stat64 status;int result=stat64(path,&status);
#else
        struct stat status;int result=stat(path,&status);
#endif
        free(path);if(result!=0)continue;
        lua_pushstring(L,entry->d_name);lua_newtable(L);
        MakeNumberTableItem(L,"size",S_ISDIR(status.st_mode)?0:(double)status.st_size);
        MakeNumberTableItem(L,"access_time",(double)status.st_atime);
        MakeNumberTableItem(L,"write_time",(double)status.st_mtime);
        MakeBoolTableItem(L,"hidden",entry->d_name[0]=='.');
        MakeBoolTableItem(L,"readonly",!(status.st_mode&(S_IWUSR|S_IWGRP|S_IWOTH)));
        MakeBoolTableItem(L,"directory",S_ISDIR(status.st_mode));
        lua_rawset(L,-3);++count;
    }
    closedir(handle);
    if(count)return 1;
    lua_pop(L,1);lua_pushnil(L);lua_pushliteral(L,"File specification could not be matched");return 2;
}
