// Button order follows IDR_MAINFRAME, IDR_GAME_TOOLBAR and IDR_ACTIVITY_TOOLBAR.
Widget toolbarArea=nullptr;
std::array<Widget,3> toolbarRows{};
std::array<Widget,10> worldButtons{};
Widget toolbarConnection=nullptr,toolbarForward=nullptr,toolbarBackward=nullptr;
bool toolbarConnected=false;
inline static std::array<bool,3> toolbarVisible{true,true,true};

static int toolbarIndex(int id){
    using namespace mushmenu;
    switch(id){
    case ID_VIEW_TOOLBAR:return 0;
    case ID_VIEW_GAME_TOOLBAR:return 1;
    case ID_VIEW_ACTIVITYTOOLBAR:return 2;
    default:return -1;
    }
}

Widget toolbarRow(Widget parent,const char *name){
    return XtVaCreateManagedWidget(name,xmRowColumnWidgetClass,parent,
        XmNorientation,XmHORIZONTAL,XmNpacking,XmPACK_TIGHT,XmNspacing,2,
        XmNmarginWidth,2,XmNmarginHeight,1,XmNresizeWidth,False,NULL);
}

void toolbarCommand(Widget row,const char *name,const char *title,int id,bool toggle=false){
    auto binding=std::make_unique<Binding>(Binding{this,id});
    Widget button=XtVaCreateManagedWidget(name,toggle?xmToggleButtonWidgetClass:xmPushButtonWidgetClass,row,
        XmNtraversalOn,False,NULL);
    setLabel(button,title);
    inheritFont(button);
    XtAddCallback(button,toggle?XmNvalueChangedCallback:XmNactivateCallback,
        [](Widget,XtPointer data,XtPointer){
            auto &entry=*static_cast<Binding*>(data);
            entry.app->command(entry.command);
        },binding.get());
    bindings.push_back(std::move(binding));
    menuItems[id].push_back(button);
}

Client *toolbarWorld(unsigned index){
    if(windows){
        for(const auto &entry:windows->clients)
            if(entry->running && entry->world && index--==0)return entry.get();
        return nullptr;
    }
    return index==0 && world?this:nullptr;
}

void refreshToolbarActions(){
    if(!toolbarArea)return;
    if(toolbarConnected!=(fd>=0)){
        toolbarConnected=fd>=0;
        setLabel(toolbarConnection,toolbarConnected?"Disconnect":"Connect");
    }
    XtSetSensitive(toolbarConnection,fd>=0 || !address.empty());
    const bool canFind=world && !outputFindText.empty();
    XtSetSensitive(toolbarForward,canFind);
    XtSetSensitive(toolbarBackward,canFind);
    for(unsigned i=0;i<worldButtons.size();++i)XtSetSensitive(worldButtons[i],toolbarWorld(i)!=nullptr);
}

void updateToolbarVisibility(){
    for(unsigned i=0;i<toolbarRows.size();++i){
        if(toolbarVisible[i])XtManageChild(toolbarRows[i]);
        else XtUnmanageChild(toolbarRows[i]);
    }
    const bool visible=std::any_of(toolbarVisible.begin(),toolbarVisible.end(),[](bool show){return show;});
    if(visible)XtManageChild(toolbarArea);
    else XtUnmanageChild(toolbarArea);
    if(paned)XtVaSetValues(paned,XmNtopWidget,visible?toolbarArea:menuBar,NULL);
}

void toggleToolbar(unsigned index){
    unsigned mask=0;
    for(unsigned i=0;i<toolbarVisible.size();++i)
        if(toolbarVisible[i]!=(i==index))mask|=1U<<i;
    if(!savePreference("SolarisToolbarMask",std::to_string(mask))){refreshMenus();return;}
    toolbarVisible[index]=!toolbarVisible[index];
    auto update=[](Client &client){client.updateToolbarVisibility();client.refreshMenus();};
    if(windows)for(auto &entry:windows->clients)update(*entry);
    else update(*this);
}

void buildToolbars(){
    using namespace mushmenu;
    toolbarArea=XtVaCreateManagedWidget("toolbars",xmRowColumnWidgetClass,form,
        XmNtopAttachment,XmATTACH_WIDGET,XmNtopWidget,menuBar,XmNleftAttachment,XmATTACH_FORM,
        XmNrightAttachment,XmATTACH_FORM,XmNspacing,0,XmNmarginHeight,0,XmNmarginWidth,0,NULL);
    Widget file=toolbarRows[0]=toolbarRow(toolbarArea,"fileToolbar");
    Widget game=toolbarRows[1]=XtVaCreateManagedWidget("worldToolbar",xmRowColumnWidgetClass,toolbarArea,
        XmNspacing,0,XmNmarginHeight,0,XmNmarginWidth,0,NULL);
    Widget activity=toolbarRows[2]=toolbarRow(toolbarArea,"activityToolbar");

    toolbarCommand(file,"newWorld","New",ID_FILE_NEW);
    toolbarCommand(file,"openWorld","Open",ID_FILE_OPEN);
    toolbarCommand(file,"saveWorld","Save",ID_FILE_SAVE);
    toolbarCommand(file,"printWorld","Print",ID_FILE_PRINT_WORLD);
    toolbarCommand(file,"notepad","Notepad",ID_EDIT_NOTESWORKAREA);
    toolbarCommand(file,"cut","Cut",ID_EDIT_CUT);
    toolbarCommand(file,"copy","Copy",ID_EDIT_COPY);
    toolbarCommand(file,"paste","Paste",ID_EDIT_PASTE);
    toolbarCommand(file,"about","About",ID_APP_ABOUT);
    mapButton(file,"help","Help",[this]{openOutputUrl(helpAddress(ID_HELP_CONTENTS));});

    Widget settings=toolbarRow(game,"worldSettingsToolbar");
    toolbarCommand(settings,"wrap","Wrap",ID_GAME_WRAPLINES,true);
    toolbarCommand(settings,"log","Log",ID_FILE_LOGSESSION,true);
    toolbarConnection=mapButton(settings,"connection","Connect",[this]{
        command(fd>=0?ID_CONNECTION_DISCONNECT:ID_CONNECTION_CONNECT);
    });
    toolbarCommand(settings,"preferences","World",ID_GAME_PREFERENCES);
    toolbarCommand(settings,"triggers","Triggers",ID_GAME_CONFIGURE_TRIGGERS);
    toolbarCommand(settings,"aliases","Aliases",ID_GAME_CONFIGURE_ALIASES);
    toolbarCommand(settings,"timers","Timers",ID_GAME_CONFIGURE_TIMERS);
    toolbarCommand(settings,"output","Output",ID_GAME_CONFIGURE_OUTPUT);
    toolbarCommand(settings,"commands","Commands",ID_GAME_CONFIGURE_COMMANDS);
    toolbarCommand(settings,"scripting","Scripting",ID_GAME_CONFIGURE_SCRIPTING);

    Widget tools=toolbarRow(game,"worldActionsToolbar");
    toolbarCommand(tools,"notes","Notes",ID_GAME_CONFIGURE_NOTES);
    toolbarCommand(tools,"variables","Variables",ID_GAME_CONFIGURE_VARIABLES);
    toolbarCommand(tools,"resetTimers","Reset Timers",ID_GAME_RESETALLTIMERS);
    toolbarCommand(tools,"reloadScript","Reload Script",ID_GAME_RELOAD_SCRIPT_FILE);
    toolbarCommand(tools,"autoSay","Auto Say",ID_GAME_AUTOSAY,true);
    toolbarCommand(tools,"freeze","Freeze",ID_DISPLAY_FREEZEOUTPUT,true);
    toolbarCommand(tools,"find","Find",ID_DISPLAY_FIND);
    toolbarForward=mapButton(tools,"findNext","Next",[this]{
        outputFindBackwards=false;findOutputAgain();
    });
    toolbarBackward=mapButton(tools,"findPrevious","Previous",[this]{
        outputFindBackwards=true;findOutputAgain();
    });

    for(unsigned i=0;i<worldButtons.size();++i){
        string title=std::to_string((i+1)%10);
        worldButtons[i]=mapButton(activity,("world"+title).c_str(),title.c_str(),[this,i]{
            auto *target=toolbarWorld(i);
            if(!target)return;
            XMapRaised(target->display,XtWindow(target->shell));
            XmProcessTraversal(target->input,XmTRAVERSE_CURRENT);
        });
    }
}
