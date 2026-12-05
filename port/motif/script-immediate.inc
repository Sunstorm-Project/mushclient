bool immediateOpen=false;

void runImmediate(){
    if(immediateOpen || !world || !world->m_ScriptEngine)return;
    Widget dialog=mapDialog(shell,"immediateScript","Immediate");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Run");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget expression=mapField(box,"expression","Lua expression",world->m_strLastImmediateExpression.str(),10);
    XmTextSetInsertionPosition(expression,XmTextGetLastPosition(expression));
    styleDialog(dialog,"Immediate");
    immediateOpen=true;
    while(dialogAccepted(dialog)){
        auto &doc=*world;
        if(doc.m_ScriptEngine){
            struct RestoreScriptMode {
                bool &mode;
                bool previous;
                ~RestoreScriptMode(){mode=previous;}
            } restore{doc.m_bInSendToScript,doc.m_bInSendToScript};
            doc.m_bInSendToScript=false;
            doc.m_ScriptEngine->Parse(mapValue(expression),"Immediate");
        }
    }
    const CString last=mapValue(expression);
    if(!last.IsEmpty())world->m_strLastImmediateExpression=last;
    XtDestroyWidget(dialog);
    immediateOpen=false;
}
