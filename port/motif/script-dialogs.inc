std::optional<string> scriptInputBox(const mushworld::ScriptInputBox &options) {
    Widget dialog=XmCreatePromptDialog(shell,const_cast<char*>("scriptInput"),nullptr,0);
    Widget reply=XmSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
    Widget promptLabel=XmSelectionBoxGetChild(dialog,XmDIALOG_SELECTION_LABEL);
    Widget ok=XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON);
    Widget cancel=XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON);
    if(options.multiline){
        XtUnmanageChild(reply);
        XtUnmanageChild(promptLabel);
        Widget box=XtVaCreateManagedWidget("editor",xmRowColumnWidgetClass,dialog,NULL);
        promptLabel=XtVaCreateManagedWidget("prompt",xmLabelWidgetClass,box,
            XmNalignment,XmALIGNMENT_BEGINNING,NULL);
        setLabel(promptLabel,options.message);
        Arg args[4];
        XtSetArg(args[0],XmNeditMode,XmMULTI_LINE_EDIT);
        XtSetArg(args[1],XmNrows,8);
        XtSetArg(args[2],XmNcolumns,55);
        XtSetArg(args[3],XmNwordWrap,True);
        reply=XmCreateScrolledText(box,const_cast<char*>("reply"),args,XtNumber(args));
        XtManageChild(reply);
    }else{
        XmString text=label(options.message);
        XtVaSetValues(dialog,XmNselectionLabelString,text,NULL);
        XmStringFree(text);
    }
    const auto size=[](Widget widget,int width,int height){
        if(width)XtVaSetValues(widget,XmNwidth,static_cast<Dimension>(width),NULL);
        if(height)XtVaSetValues(widget,XmNheight,static_cast<Dimension>(height),NULL);
    };
    size(promptLabel,options.promptWidth,options.promptHeight);
    size(options.multiline?XtParent(reply):reply,options.replyWidth,options.replyHeight);
    size(ok,options.okWidth,0);
    size(cancel,options.cancelWidth,0);
    size(dialog,options.width,options.height);
    if(options.maxLength)XtVaSetValues(reply,XmNmaxLength,options.maxLength,NULL);
    XtVaSetValues(reply,XmNeditable,!options.readOnly,NULL);
    if(options.noDefault)XtVaSetValues(dialog,XmNdefaultButton,nullptr,NULL);
    setText(reply,options.initial);
    setLabel(ok,options.ok);
    setLabel(cancel,options.cancel);
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    styleDialog(dialog,options.title);
    const string name=resolveScriptFont(options.font,static_cast<short>(options.fontSize),400,false);
    XFontSet font=name.empty()?nullptr:loadFont(name.c_str());
    if(font)applyFontSet(reply,font);

    std::optional<string> result;
    while(dialogAccepted(dialog,reply,XtIMXEvent)){
        string value=getText(reply);
        if(!options.validate || options.validate(value)){
            result=std::move(value);
            break;
        }
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(font)XFreeFontSet(display,font);
    return result;
}

inline static string lastDebugCommand;

bool scriptDebugger(const mushworld::ScriptDebugSession &session) {
    Widget dialog=mapDialog(shell,"luaDebugger","Lua Debugger");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    mapField(box,"source","Source",session.source,1,false);
    if(!session.name.empty())mapField(box,"functionName","Function",session.name,1,false);
    const string location="Line "+std::to_string(session.currentLine)+"   Defined "+
        std::to_string(session.firstLine)+" to "+std::to_string(session.lastLine);
    const string details=session.kind+" function "+session.function+"   Upvalues "+std::to_string(session.upvalues);
    setLabel(XtVaCreateManagedWidget("location",xmLabelWidgetClass,box,
        XmNalignment,XmALIGNMENT_BEGINNING,NULL),location);
    setLabel(XtVaCreateManagedWidget("details",xmLabelWidgetClass,box,
        XmNalignment,XmALIGNMENT_BEGINNING,NULL),details);
    Widget command=mapField(box,"command","Lua command",lastDebugCommand,5);
    Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    bool aborted=false;
    mapButton(actions,"run","Run",[&]{session.evaluate(mapValue(command).str());});
    mapButton(actions,"locals","Locals",session.showLocals);
    mapButton(actions,"upvalues","Upvalues",session.showUpvalues);
    mapButton(actions,"traceback","Traceback",session.showTraceback);
    mapButton(actions,"abort","Abort",[&]{
        aborted=true;
        XtCallCallbacks(dialog,XmNcancelCallback,nullptr);
    });
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Continue");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON),"Close");
    styleDialog(dialog,"Lua Debugger");
    dialogAccepted(dialog,command,XtIMXEvent);
    string entered=mapValue(command).str();
    if(!entered.empty())lastDebugCommand=std::move(entered);
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    return aborted;
}

inline static string scriptBrowsingDirectory;

static string filePickerDirectory(Widget dialog) {
    XmString current=nullptr;
    XtVaGetValues(dialog,XmNdirectory,&current,NULL);
    char *directory=nullptr;
    string result;
    if(current && XmStringGetLtoR(current,XmFONTLIST_DEFAULT_TAG,&directory)){
        result=directoryPreference(directory).str();
        XtFree(directory);
    }
    if(current)XmStringFree(current);
    return result;
}

std::optional<string> scriptFilePicker(const mushworld::ScriptFilePicker &options) {
    Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("scriptFile"),nullptr,0);
    Widget field=XmFileSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
    XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));

    const auto slash=options.initial.rfind('/');
    const string filename=slash==string::npos?options.initial:options.initial.substr(slash+1);
    const auto directory=browsingDirectory(slash==string::npos?CString(scriptBrowsingDirectory.c_str()):
                                                               CString(options.initial.substr(0,slash+1).c_str()));
    const bool isPattern=filename.find_first_of("*?[")!=string::npos;
    string extension=options.extension;
    if(!extension.empty() && extension.front()=='.')extension.erase(0,1);
    string pattern=extension.empty()?"*":"*."+extension;
    if(!options.filters.empty()){
        auto initial=std::find_if(options.filters.begin(),options.filters.end(),[&](const auto &filter){
            return filter.first==extension;
        });
        if(initial==options.filters.end())initial=options.filters.begin();
        pattern=initial->first=="*"?"*":"*."+initial->first;
    }
    if(isPattern)pattern=filename;
    XmString dir=label(directory.str()), mask=label(pattern);
    XtVaSetValues(dialog,XmNdirectory,dir,XmNpattern,mask,NULL);
    XmStringFree(dir);
    XmStringFree(mask);
    if(!isPattern && !filename.empty()){
        const auto suggested=directory.str()+filename;
        setText(field,suggested);
    }

    struct FilterAction {Widget dialog;string pattern;};
    std::vector<FilterAction> actions;
    actions.reserve(options.filters.size());
    if(!options.filters.empty()){
        Widget filters=XmCreatePulldownMenu(dialog,const_cast<char*>("fileTypes"),nullptr,0);
        Widget active=nullptr;
        for(const auto &filter:options.filters){
            string filterPattern=filter.first=="*"?"*":"*."+filter.first;
            XmString caption=label(filter.second+" ("+filterPattern+")");
            Widget item=XtVaCreateManagedWidget("fileType",xmPushButtonWidgetClass,filters,
                XmNlabelString,caption,NULL);
            XmStringFree(caption);
            if(filterPattern==pattern)active=item;
            actions.push_back({dialog,std::move(filterPattern)});
            XtAddCallback(item,XmNactivateCallback,[](Widget,XtPointer data,XtPointer){
                auto &filter=*static_cast<FilterAction*>(data);
                XmString pattern=label(filter.pattern);
                XtVaSetValues(filter.dialog,XmNpattern,pattern,NULL);
                XmStringFree(pattern);
                XmFileSelectionDoSearch(filter.dialog,nullptr);
            },&actions.back());
        }
        XmString type=label("File type");
        Widget menu=XmCreateOptionMenu(dialog,const_cast<char*>("fileTypeMenu"),nullptr,0);
        XtVaSetValues(menu,XmNsubMenuId,filters,XmNlabelString,type,NULL);
        if(active)XtVaSetValues(menu,XmNmenuHistory,active,NULL);
        XmStringFree(type);
        XtManageChild(menu);
    }
    return runScriptFilePicker(dialog,field,options,extension);
}

std::optional<string> runScriptFilePicker(Widget dialog,Widget field,
                                          const mushworld::ScriptFilePicker &options,const string &extension) {
    const string title=options.title.empty()?(options.save?"Save File":"Open File"):options.title;
    styleDialog(dialog,title);
    std::optional<string> result;
    while(dialogAccepted(dialog,field,XtIMXEvent)){
        string path=getText(field);
        if(path.empty() || path.back()=='/')continue;
        if(path.front()!='/')path=filePickerDirectory(dialog)+path;
        path=Make_Absolute_Path(path.c_str()).str();
        const auto start=path.rfind('/');
        if(!extension.empty() && path.find('.',start==string::npos?0:start+1)==string::npos)
            path+='.'+extension;

        struct stat info{};
        const bool exists=stat(path.c_str(),&info)==0;
        if((exists && !S_ISREG(info.st_mode)) || (!exists && !options.save)){
            scriptMessageBox("Choose an existing file.",title,{"ok"},'!',1);
            continue;
        }
        if(options.save){
            struct stat parent{};
            const string directory=path.substr(0,path.rfind('/')+1);
            if(stat(directory.c_str(),&parent)!=0 || !S_ISDIR(parent.st_mode)){
                scriptMessageBox("Choose an existing directory.",title,{"ok"},'!',1);
                continue;
            }
            if(exists && scriptMessageBox("Replace "+path+"?",title,{"yes","no"},'?',2)!="yes")
                continue;
        }
        result=std::move(path);
        break;
    }
    scriptBrowsingDirectory=filePickerDirectory(dialog);
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    return result;
}

std::optional<mushworld::ScriptFontChoice> scriptFontPicker(const string &preferred,int size,long colour) {
    Widget dialog=mapDialog(shell,"scriptFont","Choose Font");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    auto families=availableFontFamilies();
    string initial=preferred;
    const int points=std::clamp(size,1,32767);
    if(resolveScriptFont(initial,points,400,false).empty())initial="fixed";
    families.insert(initial);

    Widget list=XmCreateScrolledList(box,const_cast<char*>("fontFamilies"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,7,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    int position=0;
    for(const auto &family:families){
        XmString item=label(family);
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
        ++position;
        if(family==initial){
            XmListSelectPos(list,position,False);
            XmListSetPos(list,position);
        }
    }
    XtManageChild(list);
    Widget name=mapField(box,"fontFamily","Font family",initial);
    Widget pointSize=mapField(box,"pointSize","Point size",std::to_string(points));
    Widget fontColour=mapField(box,"fontColour","Text colour",formatRgb(colour));
    Widget effects=XtVaCreateManagedWidget("effects",xmRowColumnWidgetClass,box,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget bold=mapToggle(effects,"bold","Bold",false);
    Widget italic=mapToggle(effects,"italic","Italic",false);
    Widget underline=mapToggle(effects,"underline","Underline",false);
    Widget strikeout=mapToggle(effects,"strikeout","Strikeout",false);
    Widget sample=XtVaCreateManagedWidget("sample",xmLabelWidgetClass,box,NULL);
    setLabel(sample,"Aa Bb Cc 0123456789");
    XtAddCallback(list,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer info){
        char *family=nullptr;
        auto item=static_cast<XmListCallbackStruct*>(info)->item;
        if(XmStringGetLtoR(item,XmFONTLIST_DEFAULT_TAG,&family)){
            setText(static_cast<Widget>(data),family);
            XtFree(family);
        }
    },name);

    const auto readChoice=[&]() -> std::optional<mushworld::ScriptFontChoice> {
        auto sizeText=mapValue(pointSize).str();
        char *end=nullptr;
        const long selectedSize=strtol(sizeText.c_str(),&end,10);
        COLORREF selectedColour;
        if(end==sizeText.c_str() || *end || selectedSize<1 || selectedSize>32767 ||
           !parsePickerColour(mapValue(fontColour),selectedColour))return {};
        mushworld::ScriptFontChoice choice;
        choice.name=mapValue(name).str();
        choice.size=selectedSize;
        choice.colour=selectedColour;
        choice.bold=XmToggleButtonGetState(bold);
        choice.italic=XmToggleButtonGetState(italic);
        choice.underline=XmToggleButtonGetState(underline);
        choice.strikeout=XmToggleButtonGetState(strikeout);
        choice.style=choice.bold?(choice.italic?"Bold Italic":"Bold"):(choice.italic?"Italic":"Regular");
        return choice;
    };
    XFontSet preview=nullptr;
    const auto showPreview=[&]() -> std::optional<mushworld::ScriptFontChoice> {
        auto choice=readChoice();
        if(!choice){
            setLabel(sample,"Enter a valid point size and text colour.");
            return {};
        }
        const string font=resolveScriptFont(choice->name,choice->size,choice->bold?700:400,choice->italic);
        XFontSet selected=font.empty()?nullptr:loadFont(font.c_str());
        if(!selected){
            setLabel(sample,"This font is unavailable.");
            return {};
        }
        applyFontSet(sample,selected);
        XtVaSetValues(sample,XmNforeground,outputColours->pixel(choice->colour),NULL);
        setLabel(sample,"Aa Bb Cc 0123456789");
        if(preview)XFreeFontSet(display,preview);
        preview=selected;
        return choice;
    };
    mapButton(box,"preview","Preview",[&]{showPreview();});
    styleDialog(dialog,"Choose Font");
    showPreview();
    std::optional<mushworld::ScriptFontChoice> result;
    while(dialogAccepted(dialog,list,XtIMXEvent)){
        result=showPreview();
        if(result)break;
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(preview)XFreeFontSet(display,preview);
    return result;
}

std::optional<vector<int>> scriptDropDown(const string &message,const string &title,
                                          const vector<string> &labels,const vector<int> &initial) {
    Widget dialog=mapDialog(shell,"scriptChoice",title.c_str());
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    setLabel(XtVaCreateManagedWidget("prompt",xmLabelWidgetClass,box,
        XmNalignment,XmALIGNMENT_BEGINNING,NULL),message);
    Arg args[2];
    XtSetArg(args[0],XmNpositionMode,XmONE_BASED);
    XtSetArg(args[1],XmNvisibleItemCount,std::max(1,std::min(10,static_cast<int>(labels.size()))));
    Widget choices=XmCreateDropDownList(box,const_cast<char*>("choices"),args,XtNumber(args));
    const auto add=[&](const string &caption){
        XmString item=label(caption);
        XmComboBoxAddItem(choices,item,0,False);
        XmStringFree(item);
    };
    // A drop-down list always displays an item. The blank entry represents
    // the original unselected state when no default key was supplied.
    const int offset=initial.empty()?1:0;
    if(offset)add("");
    for(const auto &caption:labels)add(caption);
    XtVaSetValues(choices,XmNselectedPosition,offset?1:initial.front(),NULL);
    XtManageChild(choices);
    styleDialog(dialog,title);
    Widget list=nullptr;
    XtVaGetValues(choices,XmNlist,&list,NULL);
    if(list)inheritFont(list);

    std::optional<vector<int>> selected;
    if(dialogAccepted(dialog,choices,XtIMXEvent)){
        selected.emplace();
        int position=0;
        XtVaGetValues(choices,XmNselectedPosition,&position,NULL);
        position-=offset;
        if(position>0 && static_cast<size_t>(position)<=labels.size())selected->push_back(position);
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    return selected;
}

std::optional<vector<int>> scriptListBox(const string &message,const string &title,
                                         const vector<string> &labels,const vector<int> &initial,bool multiple) {
    Widget dialog=XmCreateSelectionDialog(shell,const_cast<char*>("scriptList"),nullptr,0);
    Widget list=XmSelectionBoxGetChild(dialog,XmDIALOG_LIST);
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_LIST_LABEL),message);
    XtVaSetValues(list,XmNselectionPolicy,multiple?XmMULTIPLE_SELECT:XmBROWSE_SELECT,XmNvisibleItemCount,
                  std::max(1,std::min(10,static_cast<int>(labels.size()))),NULL);
    for(const auto &value:labels){
        XmString item=label(value);
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
    }
    for(int position:initial)XmListSelectPos(list,position,False);
    if(!initial.empty())XmListSetPos(list,initial.front());
    for(unsigned char child:{XmDIALOG_TEXT,XmDIALOG_SELECTION_LABEL,XmDIALOG_HELP_BUTTON,XmDIALOG_APPLY_BUTTON}){
        if(Widget widget=XmSelectionBoxGetChild(dialog,child))XtUnmanageChild(widget);
    }
    styleDialog(dialog,title);
    std::optional<vector<int>> selected;
    Widget focus=labels.empty()?XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON):list;
    if(dialogAccepted(dialog,focus,XtIMXEvent)){
        selected.emplace();
        int *positions=nullptr;
        int count=0;
        if(XmListGetSelectedPos(list,&positions,&count)){
            selected->assign(positions,positions+count);
            XtFree(reinterpret_cast<char*>(positions));
        }
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    return selected;
}

string scriptMessageBox(const string &text,const string &title,const vector<string> &buttons,
                        char icon,int defaultButton) {
    Widget dialog=XmCreateMessageDialog(shell,const_cast<char*>("scriptMessage"),nullptr,0);
    const unsigned char type=icon=='?'?XmDIALOG_QUESTION:icon=='i'?XmDIALOG_INFORMATION:
                             icon=='.'?XmDIALOG_ERROR:XmDIALOG_WARNING;
    XmString message=label(text);
    XtVaSetValues(dialog,XmNmessageString,message,XmNdialogType,type,
        XmNautoUnmanage,False,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(message);
    XtVaSetValues(XtParent(dialog),XmNdeleteResponse,XmUNMAP,NULL);

    struct Selection {bool done=false;int button=-1;} selection;
    struct Action {Selection *selection;int button;};
    Action actions[]={{&selection,0},{&selection,1},{&selection,2},{&selection,-1}};
    const auto select=[](Widget,XtPointer data,XtPointer){
        auto *action=static_cast<Action*>(data);
        action->selection->done=true;
        action->selection->button=action->button;
    };
    const unsigned char children[]={XmDIALOG_OK_BUTTON,XmDIALOG_CANCEL_BUTTON,XmDIALOG_HELP_BUTTON};
    const char *callbacks[]={XmNokCallback,XmNcancelCallback,XmNhelpCallback};
    for(size_t i=0;i<3;++i){
        Widget child=XmMessageBoxGetChild(dialog,children[i]);
        if(i>=buttons.size()){
            XtUnmanageChild(child);
            continue;
        }
        string caption=buttons[i];
        caption.front()=toupper(static_cast<unsigned char>(caption.front()));
        setLabel(child,caption);
        XtAddCallback(dialog,callbacks[i],select,&actions[i]);
    }
    const auto index=std::min(static_cast<size_t>(defaultButton),buttons.size())-1;
    Widget defaultWidget=XmMessageBoxGetChild(dialog,children[index]);
    XtVaSetValues(dialog,XmNdefaultButton,defaultWidget,NULL);
    XtAddCallback(dialog,XmNunmapCallback,select,&actions[3]);
    styleDialog(dialog,title);
    XtManageChild(dialog);
    XmProcessTraversal(defaultWidget,XmTRAVERSE_CURRENT);
    while(!selection.done && running)XtAppProcessEvent(context,XtIMXEvent);
    XtRemoveCallback(dialog,XmNunmapCallback,select,&actions[3]);
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(selection.button>=0)return buttons[selection.button];
    if(buttons.size()==1)return buttons.front();
    return std::find(buttons.begin(),buttons.end(),"cancel")!=buttons.end()?"cancel":"other";
}
