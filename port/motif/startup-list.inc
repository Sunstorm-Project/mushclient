// The Worlds page edits the same ordered, asterisk-separated list as GlobalPrefsP1.
void startupListDialog(){
    Widget dialog=mapDialog(shell,"startupWorlds","Global Preferences");
    Widget box=XtVaCreateManagedWidget("worlds",xmRowColumnWidgetClass,dialog,NULL);
    setLabel(XtVaCreateManagedWidget("title",xmLabelWidgetClass,box,NULL),"Worlds to open at startup");
    Widget list=XmCreateScrolledList(box,const_cast<char*>("startupList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,8,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    XtManageChild(list);
    auto paths=startupPaths();
    CString worldFolder=App.m_strDefaultWorldFileDirectory,logFolder=App.m_strDefaultLogFileDirectory;
    CString pluginFolder=App.m_strPluginsDirectory,stateFolder=App.m_strDefaultStateFilesDirectory;
    bool appendLogs=App.m_bAppendToLogFiles,confirmLogClose=App.m_bConfirmLogFileClose;
    auto refresh=[&](int index){
        XmListDeleteAllItems(list);
        for(const auto &path:paths){
            XmString item=label(path);XmListAddItemUnselected(list,item,0);XmStringFree(item);
        }
        if(index>=0 && index<int(paths.size()))XmListSelectPos(list,index+1,False);
    };
    auto selection=[&](){
        int *positions=nullptr,count=0;
        if(!XmListGetSelectedPos(list,&positions,&count))return -1;
        int index=positions[0]-1;XtFree(reinterpret_cast<char*>(positions));return index;
    };
    auto add=[&](const string &name){
        if(name.find('*')!=string::npos){message(dialog,"A startup world path cannot contain an asterisk.");return;}
        auto found=std::find(paths.begin(),paths.end(),name);
        if(found!=paths.end()){XmListSelectPos(list,int(found-paths.begin())+1,False);return;}
        paths.push_back(name);refresh(int(paths.size())-1);
    };
    refresh(-1);
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(row,"add","Add...",[&]{
        Widget picker=XmCreateFileSelectionDialog(dialog,const_cast<char*>("chooseWorlds"),nullptr,0);
        configureWorldPicker(picker,worldFolder);
        Widget files=XmFileSelectionBoxGetChild(picker,XmDIALOG_LIST);
        XtVaSetValues(files,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);
        XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
        styleDialog(picker,"Add Startup Worlds");
        if(dialogAccepted(picker)){
            XmStringTable selected=nullptr;int count=0;
            XtVaGetValues(files,XmNselectedItems,&selected,XmNselectedItemCount,&count,NULL);
            auto addFile=[&](const string &name){
                struct stat info{};
                if(stat(name.c_str(),&info)==0 && S_ISREG(info.st_mode))add(Make_Absolute_Path(name.c_str()).str());
                else message(dialog,"Cannot open "+name);
            };
            for(int i=0;i<count;++i){
                char *name=nullptr;
                if(XmStringGetLtoR(selected[i],XmFONTLIST_DEFAULT_TAG,&name)){addFile(name);XtFree(name);}
            }
            if(!count)addFile(getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT)));
        }
        XtDestroyWidget(picker);
    });
    Widget current=mapButton(row,"current","Add Current World",[&]{if(world)add(world->m_nativePathName.str());});
    XtSetSensitive(current,world&&!world->m_nativePathName.IsEmpty());
    mapButton(row,"remove","Remove",[&]{
        int index=selection();if(index<0)return;
        paths.erase(paths.begin()+index);refresh(std::min(index,int(paths.size())-1));
    });
    auto move=[&](int delta){
        int index=selection(),target=index+delta;
        if(index<0 || target<0 || target>=int(paths.size()))return;
        std::swap(paths[index],paths[target]);refresh(target);
    };
    mapButton(row,"up","Move Up",[&]{move(-1);});
    mapButton(row,"down","Move Down",[&]{move(1);});
    auto defaultFile=[&](Widget field,const char *button,const char *caption,const char *pickerName,const char *glob,const char *title){
        mapButton(box,button,caption,[&,field,pickerName,glob,title]{
            Widget picker=XmCreateFileSelectionDialog(dialog,const_cast<char*>(pickerName),nullptr,0);
            XmString pattern=label(glob);XtVaSetValues(picker,XmNpattern,pattern,NULL);XmStringFree(pattern);
            XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
            styleDialog(picker,title);
            if(dialogAccepted(picker))setText(field,getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT)));
            XtDestroyWidget(picker);
        });
    };
    Widget macros=mapField(box,"defaultMacrosFile","Default macros file",defaultMacrosFile);
    defaultFile(macros,"chooseMacros","Choose macro set...","chooseMacrosFile","*.mcm","Default Macros File");
    Widget aliases=mapField(box,"defaultAliasesFile","Default aliases file",defaultAliasesFile);
    defaultFile(aliases,"chooseAliases","Choose alias set...","chooseAliasesFile","*.mca","Default Aliases File");
    Widget timers=mapField(box,"defaultTimersFile","Default timers file",defaultTimersFile);
    defaultFile(timers,"chooseTimers","Choose timer set...","chooseTimersFile","*.mci","Default Timers File");
    Widget triggers=mapField(box,"defaultTriggersFile","Default triggers file",defaultTriggersFile);
    defaultFile(triggers,"chooseTriggers","Choose trigger set...","chooseTriggersFile","*.mct","Default Triggers File");
    Widget colours=mapField(box,"defaultColoursFile","Default colours file",defaultColoursFile);
    defaultFile(colours,"chooseColours","Choose colour set...","chooseColoursFile","*.mcc","Default Colours File");
    mapButton(box,"fileLocations","File Locations...",[&]{
        Widget folders=mapDialog(dialog,"fileLocationsDialog","File Locations");
        Widget rows=XtVaCreateManagedWidget("folders",xmRowColumnWidgetClass,folders,NULL);
        Widget worlds=mapField(rows,"worldsDirectory","Worlds folder",worldFolder.str());
        Widget logs=mapField(rows,"logsDirectory","Logs folder",logFolder.str());
        Widget plugins=mapField(rows,"pluginsDirectory","Plugins folder",pluginFolder.str());
        Widget state=mapField(rows,"stateFilesDirectory","Plugin state folder",stateFolder.str());
        Widget append=mapToggle(rows,"appendToLogFiles","Append to existing log files by default",appendLogs);
        Widget confirm=mapToggle(rows,"confirmLogFileClose","Confirm before closing log files",confirmLogClose);
        styleDialog(folders,"File Locations");
        if(dialogAccepted(folders)){
            worldFolder=directoryPreference(mapValue(worlds));
            logFolder=directoryPreference(mapValue(logs));
            pluginFolder=directoryPreference(mapValue(plugins));
            stateFolder=directoryPreference(mapValue(state));
            appendLogs=XmToggleButtonGetState(append);
            confirmLogClose=XmToggleButtonGetState(confirm);
        }
        XtDestroyWidget(folders);
    });
    string inputFontPreference=defaultInputFont,outputFontPreference=defaultOutputFont;
    mapButton(box,"defaultFonts","Default Fonts...",[&]{
        Widget fonts=mapDialog(dialog,"defaultFontsDialog","Default Fonts");
        Widget rows=XtVaCreateManagedWidget("fontOptions",xmRowColumnWidgetClass,fonts,NULL);
        Widget inputField=mapField(rows,"inputFont","Input font",inputFontPreference);
        mapButton(rows,"chooseInputFont","Choose Input Font...",[&]{chooseFont(fonts,inputField,"Choose Input Font");});
        Widget outputField=mapField(rows,"outputFont","Output font",outputFontPreference);
        mapButton(rows,"chooseOutputFont","Choose Output Font...",[&]{chooseFont(fonts,outputField,"Choose Output Font");});
        styleDialog(fonts,"Default Fonts");
        if(dialogAccepted(fonts)){
            inputFontPreference=mapValue(inputField).str();
            outputFontPreference=mapValue(outputField).str();
        }
        XtDestroyWidget(fonts);
    });
    bool mt32=midiMt32,skipSetup=midiSkipSetup;
    mapButton(box,"midiSettings","MIDI Settings...",[&]{
        Widget settings=mapDialog(dialog,"midiSettingsDialog","MIDI Settings");
        Widget rows=XtVaCreateManagedWidget("midiOptions",xmRowColumnWidgetClass,settings,NULL);
        Widget devices=XmCreateRadioBox(rows,const_cast<char*>("midiDevice"),nullptr,0);
        Widget gm=mapToggle(devices,"generalMidi","General MIDI",!mt32);
        Widget mt=mapToggle(devices,"mt32","Roland MT-32 compatible",mt32);
        XtManageChild(devices);
        setLabel(XtVaCreateManagedWidget("models",xmLabelWidgetClass,rows,NULL),
                 "MT-32, CM-32L, CM-64 (LA part), LAPC-I, or compatible emulator");
        Widget skip=mapToggle(rows,"skipMtgm","Disable automatic MTGM.MID setup",skipSetup);
        XtSetSensitive(skip,mt32);
        XtAddCallback(mt,XmNvalueChangedCallback,[](Widget toggle,XtPointer control,XtPointer){
            XtSetSensitive(static_cast<Widget>(control),XmToggleButtonGetState(toggle));
        },skip);
        mapField(rows,"mtgmPath",
                 "Automatic MT-32 setup requires Roland's MTGM.MID. Copy it to:",
                 "$HOME/.mushclient/MTGM.MID",1,false);
        styleDialog(settings,"MIDI Settings");
        if(dialogAccepted(settings)){
            mt32=!XmToggleButtonGetState(gm);
            skipSetup=XmToggleButtonGetState(skip);
        }
        XtDestroyWidget(settings);
    });
    unsigned matching=parenMatchFlags;
    mapButton(box,"braceMatching","Brace Matching...",[&]{braceMatchingOptions(dialog,matching);});
    styleDialog(dialog,"Global Preferences");
    while(dialogAccepted(dialog)){
        string value;
        for(const string &path:paths){if(!value.empty())value+='*';value+=path;}
        string macroPath=mapValue(macros).str(),aliasPath=mapValue(aliases).str(),timerPath=mapValue(timers).str(),triggerPath=mapValue(triggers).str();
        if(!savePreferences({{"WorldList",value},{"DefaultMacrosFile",macroPath},{"DefaultAliasesFile",aliasPath},{"DefaultTimersFile",timerPath},{"DefaultTriggersFile",triggerPath},{"ParenMatchFlags",std::to_string(matching)},
                             {"DefaultColoursFile",mapValue(colours).str()},{"PluginsDirectory",pluginFolder.str()},{"StateFilesDirectory",stateFolder.str()},
                             {"DefaultWorldFileDirectory",worldFolder.str()},{"DefaultLogFileDirectory",logFolder.str()},
                             {"AppendToLogFiles",appendLogs?"1":"0"},{"ConfirmLogFileClose",confirmLogClose?"1":"0"},
                             {"DefaultInputFont",inputFontPreference},{"DefaultOutputFont",outputFontPreference},
                             {"SolarisMidiMt32",mt32?"1":"0"},{"SolarisMidiSkipSetup",skipSetup?"1":"0"}}))continue;
        App.m_strPluginsDirectory=pluginFolder;
        App.m_strDefaultStateFilesDirectory=stateFolder;
        App.m_strDefaultWorldFileDirectory=worldFolder;
        App.m_strDefaultLogFileDirectory=logFolder;
        App.m_bAppendToLogFiles=appendLogs;
        App.m_bConfirmLogFileClose=confirmLogClose;
        parenMatchFlags=matching;
        defaultColoursFile=mapValue(colours).str();
        defaultMacrosFile=macroPath;defaultAliasesFile=aliasPath;defaultTimersFile=timerPath;defaultTriggersFile=triggerPath;
        startupWorlds=value;
        midiMt32=mt32; midiSkipSetup=skipSetup;
        configureFrameMidi();
        defaultInputFont=inputFontPreference;
        defaultOutputFont=outputFontPreference;
        updateInputFont();
        updateOutputFont();
        if(windows)for(auto &client:windows->clients){
            client->startupWorlds=value;
            if(client.get()==this)continue;
            client->updateInputFont();
            client->updateOutputFont();
        }
        break;
    }
    XtDestroyWidget(dialog);
}
