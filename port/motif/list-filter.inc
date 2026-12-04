// Evaluate the original filter(key, info) contract in a fresh, world-bound interpreter.
template<typename Item,typename Info>
size_t filterList(std::vector<string> &keys,const CTypedPtrMap<CMapStringToPtr,CString,Item*> &items,
                  Widget toggle,const CString &source,const char *event,Info info){
    using namespace mushworld;
    CString key;Item *item=nullptr;
    keys.clear();
    for(POSITION pos=items.GetStartPosition();pos;){
        items.GetNextAssoc(pos,key,item);keys.push_back(key.str());
    }
    if(!XmToggleButtonGetState(toggle))return 0;
    CScriptEngine engine(*world);
    CString script=source;
    if(engine.CreateScriptEngine())return 0;
    lua_State *L=engine.L;
    bool filtering=!engine.Parse(script,"Script file");
    lua_settop(L,0);
    filtering=filtering&&GetNestedFunction(L,"filter",true);
    size_t hidden=0;
    // Filters may delete objects or reorder the map, including while the script loads.
    auto end=std::remove_if(keys.begin(),keys.end(),[&](const string &name){
        if(!items.Lookup(name.c_str(),item))return true;
        if(!filtering)return false;
        lua_pushvalue(L,1);lua_pushstring(L,name.c_str());lua_newtable(L);info(L,item);
        if(lua_pcall(L,2,1,0)){
            LuaError(L,event,"filter","Lua","",world.get());filtering=false;return false;
        }
        bool exclude=lua_isboolean(L,-1)&&!lua_toboolean(L,-1);lua_pop(L,1);
        if(exclude)++hidden;
        return exclude;
    });
    keys.erase(end,keys.end());
    keys.erase(std::remove_if(keys.begin(),keys.end(),[&](const string &name){return !items.Lookup(name.c_str(),item);}),keys.end());
    return hidden;
}

bool editListFilter(Widget owner,const char *id,const char *title,CString &value){
    Widget editor=mapDialog(owner,id,title);
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,editor,NULL);
    CString original=value;
    CString shown=original;shown.Replace("\r\n","\n");
    Widget source=mapField(fields,"source","Lua script",shown.str(),10);
    styleDialog(editor,title);
    bool accepted=dialogAccepted(editor);
    CString script=mapValue(source);
    XtDestroyWidget(editor);
    if(!accepted)return false;
    if(script!=shown){
        script.Replace("\r\n","\n");script.Replace("\n","\r\n");
        value=script;world->SetModifiedFlag();
    }
    return true;
}
