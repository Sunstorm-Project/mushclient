// Native controls for the original document's plugin list and lifecycle.
Widget pluginBox=nullptr,pluginList=nullptr,pluginDetails=nullptr;
enum PluginAction {Description,Enable,Disable,Reload,Remove,Edit,PluginActionCount};
Widget pluginButtons[PluginActionCount]{};
std::vector<string> pluginRows;

enum PluginColumn {PluginName,PluginPurpose,PluginAuthor,PluginLanguage,PluginFile,
                   PluginEnabled,PluginVersion,PluginColumnCount};
inline static constexpr const char *pluginColumnNames[PluginColumnCount]={
    "Name","Purpose","Author","Language","File","Enabled","Version"
};

static int comparePlugins(const mushworld::CPlugin &a,const mushworld::CPlugin &b,int column){
    const auto byName=[&]{return a.m_strName.CompareNoCase(b.m_strName);};
    const auto byText=[&](const CString &left,const CString &right){
        const int comparison=left.CompareNoCase(right);
        return comparison?comparison:byName();
    };
    switch(column){
    case PluginPurpose:return a.m_strPurpose.CompareNoCase(b.m_strPurpose);
    case PluginAuthor:return byText(a.m_strAuthor,b.m_strAuthor);
    case PluginLanguage:return byText(a.m_strLanguage,b.m_strLanguage);
    case PluginFile:return a.m_strSource.CompareNoCase(b.m_strSource);
    case PluginEnabled:
        if(bool(a.m_bEnabled)!=bool(b.m_bEnabled))return a.m_bEnabled?1:-1;
        return byName();
    case PluginVersion:
        if(a.m_dVersion<b.m_dVersion)return -1;
        if(a.m_dVersion>b.m_dVersion)return 1;
        return byName();
    default:return byName();
    }
}

std::vector<string> selectedPlugins(){
    std::vector<string> ids;
    int *positions=nullptr,count=0;
    if(XmListGetSelectedPos(pluginList,&positions,&count)){
        for(int i=0;i<count;++i){
            int index=positions[i]-1;
            if(index>=0 && static_cast<size_t>(index)<pluginRows.size())ids.push_back(pluginRows[index]);
        }
        XtFree(reinterpret_cast<char*>(positions));
    }
    return ids;
}

void pluginSelectionChanged(){
    auto ids=selectedPlugins();
    bool description=false,enabled=false,disabled=false,editable=false;
    string detail;
    for(const string &id:ids){
        auto *p=world->GetPlugin(id.c_str());
        if(!p)continue;
        description|=!p->m_strDescription.IsEmpty();
        editable|=!p->m_strSource.IsEmpty();
        if(p->m_bEnabled)enabled=true;else disabled=true;
        if(ids.size()==1)
            detail=mushworld::CFormat("%s  %.2f\n%s\nAuthor: %s\nLanguage: %s\nFile: %s",
                (LPCTSTR)p->m_strName,p->m_dVersion,(LPCTSTR)p->m_strPurpose,
                (LPCTSTR)p->m_strAuthor,(LPCTSTR)p->m_strLanguage,(LPCTSTR)p->m_strSource).str();
    }
    setLabel(pluginDetails,detail);
    XtSetSensitive(pluginButtons[Description],description);
    XtSetSensitive(pluginButtons[Enable],disabled);
    XtSetSensitive(pluginButtons[Disable],enabled);
    XtSetSensitive(pluginButtons[Reload],enabled||disabled);
    XtSetSensitive(pluginButtons[Remove],enabled||disabled);
    XtSetSensitive(pluginButtons[Edit],editable);
}

void refreshPluginList(){
    auto selected=selectedPlugins();
    pluginRows.clear();XmListDeleteAllItems(pluginList);
    std::vector<mushworld::CPlugin*> plugins(world->m_PluginList.begin(),world->m_PluginList.end());
    std::stable_sort(plugins.begin(),plugins.end(),[](auto *a,auto *b){
        const int comparison=comparePlugins(*a,*b,pluginSortColumn);
        return pluginSortReverse?comparison>0:comparison<0;
    });
    for(auto *p:plugins){
        string id=p->m_strID.str();
        pluginRows.push_back(id);
        string row=p->m_strName.str()+(p->m_bEnabled?"  (enabled)":"  (disabled)");
        string detail;
        switch(pluginSortColumn){
        case PluginAuthor:detail=p->m_strAuthor.str();break;
        case PluginLanguage:detail=p->m_strLanguage.str();break;
        case PluginFile:detail=p->m_strSource.str();break;
        case PluginVersion:detail=mushworld::CFormat("%.2f",p->m_dVersion).str();break;
        case PluginEnabled:break;
        default:detail=p->m_strPurpose.str();break;
        }
        if(!detail.empty())row+="   "+detail;
        XmString item=label(row);XmListAddItemUnselected(pluginList,item,0);XmStringFree(item);
        if(std::find(selected.begin(),selected.end(),id)!=selected.end())
            XmListSelectPos(pluginList,static_cast<int>(pluginRows.size()),False);
    }
    pluginSelectionChanged();
}

void editSelectedPlugins(){
    std::vector<CString> sources;
    for(const auto &id:selectedPlugins()){
        const auto *plugin=world->GetPlugin(id.c_str());
        if(plugin && !plugin->m_strSource.IsEmpty())sources.push_back(plugin->m_strSource);
    }
    if(sources.empty())return;
    // Release the Motif dialog grab before opening the source editors.
    XtDestroyWidget(pluginBox);
    for(const auto &source:sources)editWorldSource(source);
}

void pluginAction(PluginAction action){
    if(action==Edit){editSelectedPlugins();return;}
    bool notify=false;
    for(const string &id:selectedPlugins()){
        auto *p=world->GetPlugin(id.c_str());
        if(!p)continue;
        string name=p->m_strName.str(),source=p->m_strSource.str(),verb;
        long result=0;
        switch(action){
        case Description:
            if(!p->m_strDescription.IsEmpty())note(name+" description",p->m_strDescription.str(),true,false);
            continue;
        case Enable: case Disable:{
            bool enable=action==Enable;
            if(bool(p->m_bEnabled)==enable)continue;
            result=world->EnablePlugin(id.c_str(),enable);notify=true;verb=enable?"Enabled":"Disabled";break;
        }
        case Reload:result=world->ReloadPlugin(id.c_str());verb="Reinstalled";break;
        case Remove:result=world->UnloadPlugin(id.c_str());verb="Removed";break;
        default:continue;
        }
        if(result==0)world->Note((verb+" plugin "+name+" ("+id+")").c_str());
        else message(pluginBox,"Unable to "+string(action==Reload?"reload":action==Remove?"remove":"change")+" plugin "+source+
                               " (error "+std::to_string(result)+").");
    }
    if(notify)world->PluginListChanged();
    refreshPluginList();
}

void addPluginsDialog(){
    Widget chooser=XmCreateFileSelectionDialog(pluginBox,const_cast<char*>("addPlugin"),NULL,0);
    XmString directory=label(Make_Absolute_Path(App.m_strPluginsDirectory).str()),pattern=label("*.xml");
    XtVaSetValues(chooser,XmNdirectory,directory,XmNpattern,pattern,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(directory);XmStringFree(pattern);
    Widget list=XmFileSelectionBoxGetChild(chooser,XmDIALOG_LIST);
    XtVaSetValues(list,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);
    XtUnmanageChild(XmFileSelectionBoxGetChild(chooser,XmDIALOG_HELP_BUTTON));
    XtAddCallback(chooser,XmNokCallback,[](Widget w,XtPointer data,XtPointer call){
        auto *self=static_cast<Client*>(data);
        Widget list=XmFileSelectionBoxGetChild(w,XmDIALOG_LIST);
        XmStringTable selected=nullptr;int count=0;
        XtVaGetValues(list,XmNselectedItems,&selected,XmNselectedItemCount,&count,NULL);
        auto *selection=static_cast<XmFileSelectionBoxCallbackStruct*>(call);
        std::vector<string> paths;
        for(int i=0;i<std::max(1,count);++i){
            char *name=nullptr;
            if(XmStringGetLtoR(count>1?selected[i]:selection->value,XmFONTLIST_DEFAULT_TAG,&name)){
                paths.emplace_back(name);XtFree(name);
            }
        }
        XtDestroyWidget(w);
        bool changed=false;
        for(const auto &path:paths){
            try{
                self->world->InternalLoadPlugin(path.c_str());
                self->world->Note(("Added plugin "+path).c_str());changed=true;
            }catch(CException *e){message(self->pluginBox,path+"\n"+e->what());e->Delete();}
        }
        if(changed){self->world->PluginListChanged();self->world->SetModifiedFlag();}
        self->refreshPluginList();
    },this);
    XtAddCallback(chooser,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);
    XtVaSetValues(XtParent(chooser),XmNdeleteResponse,XmDESTROY,NULL);
    styleDialog(chooser,"Add Plugin");XtManageChild(chooser);
}

void pluginSortControls(Widget panel){
    if(pluginSortColumn<0 || pluginSortColumn>=PluginColumnCount)pluginSortColumn=PluginName;
    Widget row=XtVaCreateManagedWidget("sortControls",xmRowColumnWidgetClass,panel,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget menu=XmCreatePulldownMenu(row,const_cast<char*>("sortFields"),nullptr,0);
    Widget choice=XmCreateOptionMenu(row,const_cast<char*>("sortBy"),nullptr,0);
    Widget current=nullptr;
    Widget reverse=mapToggle(row,"reversePluginSort","Descending",pluginSortReverse);
    for(int column=0;column<PluginColumnCount;++column){
        Widget field=mapButton(menu,pluginColumnNames[column],pluginColumnNames[column],[this,column,reverse]{
            if(pluginSortColumn==column)pluginSortReverse=!pluginSortReverse;
            else{
                pluginSortColumn=column;
                pluginSortReverse=false;
            }
            XmToggleButtonSetState(reverse,pluginSortReverse,False);
            refreshPluginList();
            savePreferences({{"Plugins List Sort Sequence",std::to_string(pluginSortColumn)},
                             {"Plugins List Sort Reverse",pluginSortReverse?"1":"0"}});
        });
        if(column==pluginSortColumn)current=field;
    }
    XtVaSetValues(choice,XmNsubMenuId,menu,XmNmenuHistory,current,NULL);
    setLabel(XmOptionLabelGadget(choice),"Sort by");
    XtManageChild(choice);
    XtAddCallback(reverse,XmNvalueChangedCallback,[](Widget widget,XtPointer data,XtPointer){
        auto &client=*static_cast<Client*>(data);
        pluginSortReverse=XmToggleButtonGetState(widget);
        client.refreshPluginList();
        client.savePreference("Plugins List Sort Reverse",pluginSortReverse?"1":"0");
    },this);
}

void pluginsDialog(){
    if(pluginBox){XtManageChild(pluginBox);refreshPluginList();return;}
    pluginBox=XmCreateFormDialog(shell,const_cast<char*>("plugins"),NULL,0);
    XtVaSetValues(pluginBox,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,XmNautoUnmanage,False,NULL);
    XtVaSetValues(XtParent(pluginBox),XmNdeleteResponse,XmDESTROY,NULL);
    Widget panel=XtVaCreateManagedWidget("controls",xmRowColumnWidgetClass,pluginBox,
        XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,
        XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,NULL);
    pluginSortControls(panel);
    Arg args[2];XtSetArg(args[0],XmNselectionPolicy,XmEXTENDED_SELECT);XtSetArg(args[1],XmNvisibleItemCount,10);
    pluginList=XmCreateScrolledList(panel,const_cast<char*>("pluginList"),args,2);XtManageChild(pluginList);
    pluginDetails=XtVaCreateManagedWidget("details",xmLabelWidgetClass,panel,XmNalignment,XmALIGNMENT_BEGINNING,NULL);
    Widget buttons=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,panel,XmNorientation,XmHORIZONTAL,NULL);
    Widget add=XtVaCreateManagedWidget("Add...",xmPushButtonWidgetClass,buttons,NULL);
    XtAddCallback(add,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){static_cast<Client*>(p)->addPluginsDialog();},this);
    const char *names[PluginActionCount]={"Description","Enable","Disable","Reload","Remove","Edit"};
    for(int i=0;i<PluginActionCount;++i){
        pluginButtons[i]=XtVaCreateManagedWidget(names[i],xmPushButtonWidgetClass,buttons,NULL);
        XtAddCallback(pluginButtons[i],XmNactivateCallback,[](Widget w,XtPointer data,XtPointer){
            auto *self=static_cast<Client*>(data);
            for(int n=0;n<PluginActionCount;++n)if(self->pluginButtons[n]==w)self->pluginAction(static_cast<PluginAction>(n));
        },this);
    }
    Widget close=XtVaCreateManagedWidget("Close",xmPushButtonWidgetClass,buttons,NULL);
    XtAddCallback(close,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){XtDestroyWidget(static_cast<Client*>(p)->pluginBox);},this);
    XtAddCallback(pluginList,XmNextendedSelectionCallback,[](Widget,XtPointer data,XtPointer){
        static_cast<Client*>(data)->pluginSelectionChanged();
    },this);
    XtAddCallback(pluginList,XmNdefaultActionCallback,[](Widget,XtPointer data,XtPointer){
        static_cast<Client*>(data)->editSelectedPlugins();
    },this);
    XtAddCallback(pluginBox,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){
        auto *self=static_cast<Client*>(p);self->pluginBox=nullptr;self->pluginRows.clear();
    },this);
    refreshPluginList();styleDialog(pluginBox,"Plugins");XtManageChild(pluginBox);
}
