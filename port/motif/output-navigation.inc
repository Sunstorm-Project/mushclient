long lastGoTo=1;
string lastRecall;
bool recallCase=false,recallRegexp=false,recallCommands=true,recallServer=true,recallNotes=true;

void goToLine(){
    if(!world || !world->GetLinesInBufferCount())return;
    Widget dialog=mapDialog(shell,"goToLine","Go To Line");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget target=mapField(box,"line","Line number",std::to_string(lastGoTo));
    styleDialog(dialog,"Go To Line");
    while(dialogAccepted(dialog)){
        long line;
        const long count=world->GetLinesInBufferCount();
        if(!transferNumber(target,1,line,count)){
            message(dialog,"Enter a line number from 1 to "+std::to_string(count)+".");
            continue;
        }
        lastGoTo=line;
        const int row=line-1;
        outputSelection=std::make_pair(OutputPosition{row,0},OutputPosition{row+1,0});
        if(line==count)outputSelection->second={row,SIZE_MAX};
        selectedOutputLine=row;
        highlightOutputLine=false;
        if(row<top || row>=top+visibleRows)top=std::max(0,row-visibleRows/2);
        outputPaused=true;
        updateScroll();
        redraw();
        break;
    }
    XtDestroyWidget(dialog);
}

void showRecall(const string &query,bool matchCase,bool regexp,bool commands,bool server,bool notes,long count){
    auto &doc=*world;
    try{
        CString recalled=doc.RecallText(query.c_str(),matchCase,regexp,commands,server,notes,count,
            doc.m_strRecallLinePreamble);
        if(recalled.IsEmpty()){
            message(shell,"Text not found in the output buffer.");
            return;
        }
        const string title="Recall: "+query;
        note(title,recalled.str(),false,true,true,true,false);
    }catch(CException *error){
        message(shell,error->what());
        error->Delete();
    }
}

void recallOutput(){
    if(!world || !world->GetLinesInBufferCount())return;
    const auto selected=selectedOutputText();
    if(!selected.empty() && selected.find("\r\n")==string::npos){
        showRecall(selected,false,false,true,true,true,0);
        return;
    }
    Widget dialog=mapDialog(shell,"recallOutput","Recall Text");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget query=mapField(box,"query","Find text",lastRecall);
    Widget lines=mapField(box,"lines","Lines to search (0 for all)",std::to_string(world->GetLinesInBufferCount()));
    Widget preamble=mapField(box,"preamble","Line preamble",world->m_strRecallLinePreamble.str());
    Widget matchCase=mapToggle(box,"matchCase","Match case",recallCase);
    Widget regexp=mapToggle(box,"regexp","Regular expression",recallRegexp);
    Widget commands=mapToggle(box,"commands","Commands",recallCommands);
    Widget server=mapToggle(box,"server","World output",recallServer);
    Widget notes=mapToggle(box,"notes","Notes",recallNotes);
    styleDialog(dialog,"Recall Text");
    while(dialogAccepted(dialog)){
        long count;
        const CString text=mapValue(query);
        if(text.IsEmpty() || !transferNumber(lines,0,count,world->GetLinesInBufferCount())){
            message(dialog,"Enter search text and a valid line count.");
            continue;
        }
        lastRecall=text.str();
        recallCase=XmToggleButtonGetState(matchCase);
        recallRegexp=XmToggleButtonGetState(regexp);
        recallCommands=XmToggleButtonGetState(commands);
        recallServer=XmToggleButtonGetState(server);
        recallNotes=XmToggleButtonGetState(notes);
        const CString prefix=mapValue(preamble);
        if(world->m_strRecallLinePreamble!=prefix){
            world->m_strRecallLinePreamble=prefix;
            world->SetModifiedFlag();
        }
        XtDestroyWidget(dialog);
        showRecall(lastRecall,recallCase,recallRegexp,recallCommands,recallServer,recallNotes,count);
        return;
    }
    XtDestroyWidget(dialog);
}
