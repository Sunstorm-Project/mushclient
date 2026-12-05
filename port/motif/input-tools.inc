bool inputToolOpen=false;

void globalChange(){
    if(inputToolOpen || !world || !XmTextGetLastPosition(input))return;
    auto &view=world->commandView;
    Widget dialog=mapDialog(shell,"globalChange","Global Change");
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget from=mapField(fields,"changeFrom","Find",view.changeFrom.str());
    Widget to=mapField(fields,"changeTo","Replace with",view.changeTo.str());
    styleDialog(dialog,"Global Change");
    inputToolOpen=true;
    while(dialogAccepted(dialog)){
        const CString search=mapValue(from);
        if(search.IsEmpty()){
            message(dialog,"Find text cannot be empty.");
            continue;
        }
        view.changeFrom=search;
        view.changeTo=mapValue(to);
        if(!view.GlobalChange(view.changeFrom,view.changeTo))
            message(shell,"No replacements made for \""+search.str()+"\".");
        break;
    }
    XtDestroyWidget(dialog);
    inputToolOpen=false;
    XmProcessTraversal(input,XmTRAVERSE_CURRENT);
}

static string keyName(XKeyEvent event){
    const KeySym key=XLookupKeysym(&event,0);
    if(key==NoSymbol || IsModifierKey(key))return {};
    string result;
    if(event.state&ShiftMask)result+="Shift+";
    if(event.state&ControlMask)result+="Ctrl+";
    if(event.state&Mod1Mask)result+="Alt+";
    const char *name=XKeysymToString(key);
    if(!name)return {};
    if(key>=XK_a && key<=XK_z)result+=char('A'+key-XK_a);
    else if(key==XK_Return)result+="Enter";
    else if(key==XK_Prior)result+="Page Up";
    else if(key==XK_Next)result+="Page Down";
    else result+=name;
    return result;
}

void keyNameDialog(){
    if(inputToolOpen)return;
    Widget dialog=mapDialog(shell,"keyName","Key Name");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget capture=mapField(fields,"capture","Press a key or key combination","");
    Widget result=mapField(fields,"name","Key name","",1,false);
    XtInsertEventHandler(capture,KeyPressMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
        auto name=keyName(event->xkey);
        if(!name.empty())setText(static_cast<Widget>(data),name);
        *dispatch=False;
    },result,XtListHead);
    styleDialog(dialog,"Key Name");
    XtVaSetValues(capture,XmNcursorPositionVisible,False,NULL);
    inputToolOpen=true;
    dialogAccepted(dialog,capture);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}

void matchBrace(Widget editor,bool select){
    const string local=getText(editor);
    const char *codeset=nl_langinfo(CODESET);
    XmTextPosition begin,end;
    if(!XmTextGetSelectionPosition(editor,&begin,&end))begin=end=XmTextGetInsertionPosition(editor);
    int first=encoding(local.substr(0,localBytePosition(local,begin)),codeset,"UTF-8").size();
    int last=encoding(local.substr(0,localBytePosition(local,end)),codeset,"UTF-8").size();
    const CString text=encoding(local,codeset,"UTF-8").c_str();
    if(!mushworld::FindMatchingBrace(text,first,last,select,parenMatchFlags)){
        XBell(display,0);
        return;
    }
    begin=localCharacterCount(encoding(text.Left(first).str(),"UTF-8",codeset));
    end=localCharacterCount(encoding(text.Left(last).str(),"UTF-8",codeset));
    const Time time=XtLastTimestampProcessed(display);
    if(begin!=end)XmTextSetSelection(editor,begin,end,time);
    else XmTextClearSelection(editor,time);
    XmTextSetInsertionPosition(editor,end);
    XmProcessTraversal(editor,XmTRAVERSE_CURRENT);
}

void braceMatchingOptions(Widget owner,unsigned &value){
    using namespace mushworld;
    Widget dialog=mapDialog(owner,"braceMatching","Brace Matching");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    const struct { unsigned flag; const char *name; const char *caption; } options[]={
        {PAREN_NEST_BRACES,"nested","Nest different brace types"},
        {PAREN_BACKSLASH_ESCAPES,"backslash","Backslash escapes"},
        {PAREN_PERCENT_ESCAPES,"percent","Percent escapes"},
        {PAREN_SINGLE_QUOTES,"singleQuotes","Skip single-quoted text"},
        {PAREN_DOUBLE_QUOTES,"doubleQuotes","Skip double-quoted text"},
        {PAREN_ESCAPE_SINGLE_QUOTES,"escapeSingle","Allow escapes inside single quotes"},
        {PAREN_ESCAPE_DOUBLE_QUOTES,"escapeDouble","Allow escapes inside double quotes"}
    };
    std::vector<Widget> toggles;
    for(const auto &option:options)toggles.push_back(mapToggle(box,option.name,option.caption,value&option.flag));
    styleDialog(dialog,"Brace Matching");
    if(dialogAccepted(dialog)){
        for(size_t i=0;i<toggles.size();++i){
            if(XmToggleButtonGetState(toggles[i]))value|=options[i].flag;
            else value&=~options[i].flag;
        }
    }
    XtDestroyWidget(dialog);
}
