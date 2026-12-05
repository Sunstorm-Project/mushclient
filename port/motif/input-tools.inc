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
