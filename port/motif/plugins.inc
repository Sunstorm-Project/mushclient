// Native controls for the original document's plugin list and lifecycle.
Widget pluginBox=nullptr,pluginList=nullptr;
enum PluginAction {Description,Enable,Disable,Reload,Remove,Edit,EditState,PluginActionCount};
Widget pluginButtons[PluginActionCount]{};
struct PluginRow {Widget item;string id;};
std::vector<PluginRow> pluginRows;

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
    WidgetList items=nullptr;
    Cardinal count=0;
    XtVaGetValues(pluginList,XmNselectedObjects,&items,XmNselectedObjectCount,&count,NULL);
    for(const auto &row:pluginRows)
        if(count && std::find(items,items+count,row.item)!=items+count)ids.push_back(row.id);
    return ids;
}

void pluginSelectionChanged(){
    auto ids=selectedPlugins();
    bool description=false,enabled=false,disabled=false,editable=false;
    for(const string &id:ids){
        auto *p=world->GetPlugin(id.c_str());
        if(!p)continue;
        description|=!p->m_strDescription.IsEmpty();
        editable|=!p->m_strSource.IsEmpty();
        if(p->m_bEnabled)enabled=true;else disabled=true;
    }
    XtSetSensitive(pluginButtons[Description],description);
    XtSetSensitive(pluginButtons[Enable],disabled);
    XtSetSensitive(pluginButtons[Disable],enabled);
    XtSetSensitive(pluginButtons[Reload],enabled||disabled);
    XtSetSensitive(pluginButtons[Remove],enabled||disabled);
    XtSetSensitive(pluginButtons[Edit],editable);
    XtSetSensitive(pluginButtons[EditState],!ids.empty() && !world->m_strWorldID.IsEmpty() &&
        !App.m_strDefaultStateFilesDirectory.IsEmpty());
}

void refreshPluginList(){
    auto selected=selectedPlugins();
    for(const auto &row:pluginRows)XtDestroyWidget(row.item);
    pluginRows.clear();
    std::vector<mushworld::CPlugin*> plugins(world->m_PluginList.begin(),world->m_PluginList.end());
    std::stable_sort(plugins.begin(),plugins.end(),[](auto *a,auto *b){
        const int comparison=comparePlugins(*a,*b,pluginSortColumn);
        return pluginSortReverse?comparison>0:comparison<0;
    });
    std::vector<Widget> selectedItems,items;
    for(auto *p:plugins){
        const string id=p->m_strID.str();
        XmString name=label(p->m_strName.str());
        XmString details[PluginColumnCount-1]={
            label(p->m_strPurpose.str()),label(p->m_strAuthor.str()),
            label(p->m_strLanguage.str()),label(p->m_strSource.str()),
            label(p->m_bEnabled?"Yes":"No"),
            label(mushworld::CFormat("%.2f",p->m_dVersion).str())
        };
        Widget item=XtVaCreateWidget("plugin",xmIconGadgetClass,pluginList,
            XmNlabelString,name,XmNdetail,details,XmNdetailCount,XtNumber(details),NULL);
        XmStringFree(name);
        for(auto detail:details)XmStringFree(detail);
        pluginRows.push_back({item,id});
        items.push_back(item);
        if(std::find(selected.begin(),selected.end(),id)!=selected.end())selectedItems.push_back(item);
    }
    if(!items.empty())XtManageChildren(items.data(),items.size());
    if(!selectedItems.empty())
        XtVaSetValues(pluginList,XmNselectedObjects,selectedItems.data(),
            XmNselectedObjectCount,static_cast<Cardinal>(selectedItems.size()),NULL);
    pluginSelectionChanged();
}

void editSelectedPlugins(bool editState=false){
    CString stateDirectory;
    if(editState){
        if(world->m_strWorldID.IsEmpty() || App.m_strDefaultStateFilesDirectory.IsEmpty())return;
        stateDirectory=Make_Absolute_Path(App.m_strDefaultStateFilesDirectory);
    }
    std::vector<CString> sources;
    for(const auto &id:selectedPlugins()){
        const auto *plugin=world->GetPlugin(id.c_str());
        if(!plugin)continue;
        if(editState)
            sources.push_back(stateDirectory+world->m_strWorldID+"-"+plugin->m_strID+"-state.xml");
        else if(!plugin->m_strSource.IsEmpty())sources.push_back(plugin->m_strSource);
    }
    if(sources.empty())return;
    // Release the Motif dialog grab before opening the source editors.
    XtDestroyWidget(pluginBox);
    for(const auto &source:sources)editWorldSource(source);
}

void pluginAction(PluginAction action){
    if(action==Edit || action==EditState){editSelectedPlugins(action==EditState);return;}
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
        case Reload:
            result=world->ReloadPlugin(id.c_str(),false);
            // Reload removes the old plugin before attempting to read the file.
            notify|=result==0 || !world->GetPlugin(id.c_str());
            verb="Reinstalled";
            break;
        case Remove:
            result=world->UnloadPlugin(id.c_str(),false);
            notify|=result==0;
            verb="Removed";
            break;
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
    Widget scroller=XtVaCreateManagedWidget("pluginScroll",xmScrolledWindowWidgetClass,panel,
        XmNscrollingPolicy,XmAUTOMATIC,XmNwidth,780,XmNheight,220,NULL);
    XmString headings[PluginColumnCount];
    for(int column=0;column<PluginColumnCount;++column)headings[column]=label(pluginColumnNames[column]);
    pluginList=XtVaCreateManagedWidget("pluginList",xmContainerWidgetClass,scroller,
        XmNlayoutType,XmDETAIL,XmNselectionPolicy,XmEXTENDED_SELECT,
        XmNdetailColumnHeading,headings,XmNdetailColumnHeadingCount,XtNumber(headings),NULL);
    for(auto heading:headings)XmStringFree(heading);
    Widget buttons=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,panel,XmNorientation,XmHORIZONTAL,NULL);
    Widget add=XtVaCreateManagedWidget("Add...",xmPushButtonWidgetClass,buttons,NULL);
    XtAddCallback(add,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){static_cast<Client*>(p)->addPluginsDialog();},this);
    const char *names[PluginActionCount]={"Description","Enable","Disable","Reload","Remove","Edit","Edit State..."};
    for(int i=0;i<PluginActionCount;++i){
        pluginButtons[i]=XtVaCreateManagedWidget(names[i],xmPushButtonWidgetClass,buttons,NULL);
        XtAddCallback(pluginButtons[i],XmNactivateCallback,[](Widget w,XtPointer data,XtPointer){
            auto *self=static_cast<Client*>(data);
            for(int n=0;n<PluginActionCount;++n)if(self->pluginButtons[n]==w)self->pluginAction(static_cast<PluginAction>(n));
        },this);
    }
    Widget close=XtVaCreateManagedWidget("Close",xmPushButtonWidgetClass,buttons,NULL);
    XtAddCallback(close,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){XtDestroyWidget(static_cast<Client*>(p)->pluginBox);},this);
    XtAddCallback(pluginList,XmNselectionCallback,[](Widget,XtPointer data,XtPointer){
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
