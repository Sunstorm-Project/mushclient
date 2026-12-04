// Variable changes take effect as each Add, Change, Delete or Load is accepted.
void variableFile(Widget owner,bool save){
    using namespace mushworld;
    Widget picker=XmCreateFileSelectionDialog(owner,const_cast<char*>("variableFile"),nullptr,0);
    XmString pattern=label("*.txt");XtVaSetValues(picker,XmNpattern,pattern,NULL);XmStringFree(pattern);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    if(save)setText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT),"variables.txt");
    styleDialog(picker,save?"Save Variables":"Load Variables");
    bool accepted=dialogAccepted(picker);
    string path=getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT));
    XtDestroyWidget(picker);
    if(!accepted||path.empty())return;
    try{
        if(save){
            string target=Make_Absolute_Path(path.c_str()).str();
            struct stat previous{};bool exists=false;resolveSaveTarget(target,exists,previous);
            if(exists&&!confirmQuestion(("Replace "+target+"?").c_str(),true))return;
            CArchive out;world->Save_World_XML(out,XML_VARIABLES);writeArchive(target,out.str(),exists,previous);
        }else{
            CFile file(path.c_str(),CFile::modeRead);CArchive in(&file,CArchive::load);
            unsigned count=0,bad=0;
            if(IsArchiveXML(in)){
                count=world->Load_World_XML(in,XML_VARIABLES|XML_NO_PLUGINS|XML_IMPORT_MAIN_FILE_ONLY);
            }else{
                std::ifstream input(path);if(!input)ThrowFileException("Cannot read %s",path.c_str());
                string row;
                while(std::getline(input,row)){
                    CString line=row.c_str();line.TrimLeft();if(line.IsEmpty())continue;
                    int tab=line.Find('\t');if(tab<0){++bad;continue;}
                    CString name=line.Left(tab),value=line.Mid(tab+1);
                    name.TrimRight();value.TrimLeft();value.TrimRight();
                    if(world->SetVariable(name,value)==eOK)++count;else ++bad;
                }
                if(input.bad())ThrowFileException("Error reading %s",path.c_str());
            }
            if(count)world->SetModifiedFlag();
            string report="Loaded "+std::to_string(count)+(count==1?" variable.":" variables.");
            if(bad)report+=" Invalid lines: "+std::to_string(bad)+".";
            message(owner,report);
        }
    }catch(CException *e){message(owner,e->what());e->Delete();}
    catch(const std::exception &e){message(owner,e.what());}
}

string editVariable(Widget owner,const string &key){
    using namespace mushworld;
    CVariable *item=nullptr;
    if(!key.empty()&&!world->m_VariableMap.Lookup(key.c_str(),item))return "";
    auto version=item?item->nUpdateNumber:0;
    CString original=item?item->strContents:CString();
    CString shown=original;shown.Replace("\r\n","\n");
    const char *title=item?"Change Variable":"Add Variable";
    Widget dialog=mapDialog(owner,"editVariable",title);
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget name=mapField(box,"name","Name",item?item->strLabel.str():"");
    Widget value=mapField(box,"value","Contents",shown.str(),6);
    XtVaSetValues(name,XmNmaxLength,1000,NULL);styleDialog(dialog,title);
    string result=key;
    while(dialogAccepted(dialog)){
        CString label=mapValue(name);label.TrimLeft();label.TrimRight();
        CString normalized=label;
        if(world->CheckObjectName(normalized)!=eOK){message(dialog,"Enter a valid variable name.");continue;}
        if(!key.empty()&&(!world->m_VariableMap.Lookup(key.c_str(),item)||item->nUpdateNumber!=version)){
            message(owner,"This variable changed while it was being edited. Reopen it to edit its current value.");break;
        }
        CVariable *other=nullptr;
        if(normalized.str()!=key && world->m_VariableMap.Lookup(normalized,other)){
            message(dialog,"This variable name is already in use.");continue;
        }
        CString contents=mapValue(value);
        if(contents==shown)contents=original;
        else{contents.Replace("\r\n","\n");contents.Replace("\n","\r\n");}
        if(item && item->strLabel==label && item->strContents==contents)break;
        if(item){
            if(normalized.str()!=key){
                world->m_VariableMap.SetAt(normalized,item);
                world->m_VariableMap.RemoveKey(key.c_str());
            }
            item->strLabel=label;item->strContents=contents;item->nUpdateNumber=App.GetUniqueNumber();
        }else if(world->SetVariable(label,contents)!=eOK){message(dialog,"Cannot set this variable.");continue;}
        result=normalized.str();world->SetModifiedFlag();break;
    }
    XtDestroyWidget(dialog);return result;
}

void variableSettings(){
    if(!world)return;
    using namespace mushworld;
    Widget dialog=mapDialog(shell,"variables","Variables");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("contents",xmRowColumnWidgetClass,dialog,NULL);
    Arg sizing;XtSetArg(sizing,XmNlistSizePolicy,XmCONSTANT);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("variableList"),&sizing,1);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);XtManageChild(list);
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget filterRow=XtVaCreateManagedWidget("filterControls",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget filter=mapToggle(filterRow,"filter","Filter",false);
    Widget summary=XtVaCreateManagedWidget("summary",xmLabelWidgetClass,box,XmNalignment,XmALIGNMENT_BEGINNING,NULL);
    std::vector<string> keys;
    auto selected=[&](){
        std::vector<string> result;
        int *positions=nullptr,count=0;
        if(XmListGetSelectedPos(list,&positions,&count)){
            for(int i=0;i<count;++i){int pos=positions[i]-1;if(pos>=0 && pos<int(keys.size()))result.push_back(keys[pos]);}
            XtFree(reinterpret_cast<char*>(positions));
        }
        return result;
    };
    auto refresh=[&](const string &key){
        keys.clear();XmListDeleteAllItems(list);
        CString name;CVariable *v=nullptr;
        for(POSITION p=world->m_VariableMap.GetStartPosition();p;){
            world->m_VariableMap.GetNextAssoc(p,name,v);keys.push_back(name.str());
        }
        std::unique_ptr<CScriptEngine> engine;
        lua_State *state=nullptr;
        size_t hidden=0;
        if(XmToggleButtonGetState(filter)){
            engine.reset(new CScriptEngine(*world));
            CString source=world->m_strVariablesFilter;
            if(!engine->CreateScriptEngine()&&!engine->Parse(source,"Script file")){
                lua_settop(engine->L,0);
                if(GetNestedFunction(engine->L,"filter",true))state=engine->L;
            }
        }
        // A filter can change world variables. Never retain a map iterator across a Lua call.
        if(state){
            auto end=std::remove_if(keys.begin(),keys.end(),[&](const string &key){
                if(!state||!world->m_VariableMap.Lookup(key.c_str(),v))return false;
                lua_pushvalue(state,1);
                lua_pushstring(state,key.c_str());
                lua_newtable(state);
                lua_pushlstring(state,v->strContents,v->strContents.GetLength());
                lua_setfield(state,-2,"contents");
                if(lua_pcall(state,2,1,0)){
                    LuaError(state,"Variable filter","filter","Lua","",world.get());
                    state=nullptr;
                    return false;
                }
                bool exclude=lua_isboolean(state,-1)&&!lua_toboolean(state,-1);
                lua_pop(state,1);
                if(exclude)++hidden;
                return exclude;
            });
            keys.erase(end,keys.end());
        }
        keys.erase(std::remove_if(keys.begin(),keys.end(),[&](const string &key){
            return !world->m_VariableMap.Lookup(key.c_str(),v);
        }),keys.end());
        std::sort(keys.begin(),keys.end());
        string count=std::to_string(keys.size())+(keys.size()==1?" item.":" items.");
        if(hidden)count+=" ("+std::to_string(hidden)+(hidden==1?" item":" items")+" hidden by filter)";
        setLabel(summary,count.c_str());
        for(size_t i=0;i<keys.size();++i){
            world->m_VariableMap.Lookup(keys[i].c_str(),v);CString text=v->strContents;
            text.Replace("\r","");text.Replace("\n","\\n");
            XmString str=label(encoding(v->strLabel.str()+"    "+text.str(),"UTF-8",nl_langinfo(CODESET)));
            XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(keys[i]==key)XmListSelectPos(list,int(i+1),False);
        }
    };
    auto change=[&]{auto selection=selected();if(selection.size()==1)refresh(editVariable(dialog,selection.front()));};
    mapButton(row,"add","Add...",[&]{refresh(editVariable(dialog,""));});
    mapButton(row,"change","Change...",change);
    std::function<void()> edit=change;
    auto activate=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    XtAddCallback(list,XmNdefaultActionCallback,activate,&edit);
    std::function<void()> reload=[&]{refresh("");};
    XtAddCallback(filter,XmNvalueChangedCallback,activate,&reload);
    mapButton(filterRow,"editFilter","Edit filter...",[&]{
        Widget editor=mapDialog(dialog,"variableFilter","Edit variable filter");
        Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,editor,NULL);
        CString original=world->m_strVariablesFilter;
        CString shown=original;shown.Replace("\r\n","\n");
        Widget source=mapField(fields,"source","Lua script",shown.str(),10);
        styleDialog(editor,"Edit variable filter");
        bool accepted=dialogAccepted(editor);
        CString script=mapValue(source);
        XtDestroyWidget(editor);
        if(!accepted)return;
        if(script!=shown){
            script.Replace("\r\n","\n");script.Replace("\n","\r\n");
            world->m_strVariablesFilter=script;world->SetModifiedFlag();
        }
        refresh("");
    });
    mapButton(row,"remove","Delete",[&]{
        std::map<string,long long> versions;
        CVariable *v=nullptr;
        for(const string &key:selected())if(world->m_VariableMap.Lookup(key.c_str(),v))versions[key]=v->nUpdateNumber;
        if(versions.empty())return;
        string question=versions.size()==1?"Delete variable "+versions.begin()->first+"?":
                                           "Delete "+std::to_string(versions.size())+" selected variables?";
        if(confirmItemRemoval&&!confirmQuestion(question.c_str(),true))return;
        for(const auto &entry:versions)
            if(world->m_VariableMap.Lookup(entry.first.c_str(),v)&&v->nUpdateNumber==entry.second)world->DeleteVariable(entry.first.c_str());
        refresh("");
    });
    mapButton(row,"copy","Copy",[&]{
        auto selection=selected();if(selection.empty())return;
        CArchive out;world->Save_Header_XML(out,"variables",false);
        CVariable *v=nullptr;
        for(const string &key:selection)if(world->m_VariableMap.Lookup(key.c_str(),v))world->Save_One_Variable_XML(out,v);
        world->Save_Footer_XML(out,"variables");
        if(!writeClipboard(out.str().c_str(),world->m_bUTF_8))message(dialog,"Cannot copy variables to the clipboard.");
    });
    mapButton(row,"paste","Paste",[&]{
        CString xml;if(!clipboard(xml,world->m_bUTF_8))return;
        CMemFile bytes(xml,xml.GetLength());CArchive in(&bytes,CArchive::load);
        try{
            if(world->Load_World_XML(in,XML_VARIABLES|XML_NO_PLUGINS|XML_PASTE_DUPLICATE|XML_IMPORT_MAIN_FILE_ONLY)){
                world->SetModifiedFlag();refresh("");
            }
        }catch(CException *e){message(dialog,e->what());e->Delete();}
    });
    Widget search=mapField(box,"findText","Find in names and contents","");
    mapButton(box,"findNext","Find Next",[&]{
        CString query=mapValue(search);query.MakeLower();if(query.IsEmpty())return;
        auto selection=selected();
        auto current=selection.empty()?keys.end():std::find(keys.begin(),keys.end(),selection.back());
        size_t start=current==keys.end()?0:size_t(current-keys.begin()+1);
        for(size_t n=0;n<keys.size();++n){
            size_t index=(start+n)%keys.size();CVariable *v=nullptr;
            if(!world->m_VariableMap.Lookup(keys[index].c_str(),v))continue;
            CString candidate=v->strContents+"\t"+v->strLabel;candidate.MakeLower();
            if(candidate.Find(query)>=0){
                XmListDeselectAllItems(list);XmListSelectPos(list,int(index+1),False);XmListSetPos(list,int(index+1));return;
            }
        }
        message(dialog,"No matching variable.");
    });
    mapButton(row,"load","Load...",[&]{variableFile(dialog,false);refresh("");});
    mapButton(row,"save","Save...",[&]{variableFile(dialog,true);});
    refresh("");styleDialog(dialog,"Variables");dialogAccepted(dialog);
    XtRemoveCallback(list,XmNdefaultActionCallback,activate,&edit);XtDestroyWidget(dialog);
}
