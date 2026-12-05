// Native controls for CLogDlg and the save-file picker in OnFileLogsession.
bool dialogAccepted(Widget dialog,Widget initialFocus=nullptr,XtInputMask events=XtIMAll) {
    int result=0;
    auto ok=[](Widget,XtPointer data,XtPointer){*static_cast<int*>(data)=1;};
    auto cancel=[](Widget,XtPointer data,XtPointer){*static_cast<int*>(data)=-1;};
    XtVaSetValues(dialog,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,XmNautoUnmanage,False,NULL);
    XtVaSetValues(XtParent(dialog),XmNdeleteResponse,XmUNMAP,NULL);
    XtAddCallback(dialog,XmNokCallback,ok,&result);
    XtAddCallback(dialog,XmNcancelCallback,cancel,&result);
    XtAddCallback(dialog,XmNunmapCallback,cancel,&result);
    XtManageChild(dialog);
    if(initialFocus)XmProcessTraversal(initialFocus,XmTRAVERSE_CURRENT);
    while(!result && running){
        XtAppProcessEvent(context,events);
        if(updateMapper)updateMapper();
    }
    XtRemoveCallback(dialog,XmNokCallback,ok,&result);
    XtRemoveCallback(dialog,XmNcancelCallback,cancel,&result);
    XtRemoveCallback(dialog,XmNunmapCallback,cancel,&result);
    return result==1;
}

void logSession() {
    if(!world) return;
    auto &doc=*world;
    if(doc.IsLogOpen()){
        if(!App.m_bConfirmLogFileClose || confirmQuestion(mushworld::TFormat("Close log file %s?",static_cast<const char*>(doc.m_logfile_name))))
            doc.CloseLog();
        return;
    }

    int capture=0;
    bool appendFile=false,writeName=doc.m_bWriteWorldNameToLog;
    CString preamble;
    auto count=[this]{return int(lines.size())+(telnet&&telnet->m_pCurrentLine?1:0);};
    if(!doc.m_bLogRaw){
        int originalCount=count();
        Widget dialog=XmCreatePromptDialog(shell,const_cast<char*>("logOptions"),NULL,0);
        setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_SELECTION_LABEL),"Include lines from screen buffer in log file");
        Widget number=XmSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
        setText(number,std::to_string(originalCount));
        XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
        Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
        auto toggle=[&](const char *name,const char *caption,bool value){
            Widget button=XtVaCreateManagedWidget(name,xmToggleButtonWidgetClass,options,XmNset,value?True:False,NULL);
            setLabel(button,caption);
            return button;
        };
        setLabel(XtVaCreateManagedWidget("label",xmLabelWidgetClass,options,NULL),"Comment to put in log file:");
        Widget text=XtVaCreateManagedWidget("preamble",xmTextWidgetClass,options,XmNeditMode,XmMULTI_LINE_EDIT,XmNrows,3,NULL);
        setText(text,encoding(doc.m_strLogFilePreamble.str(),"UTF-8",nl_langinfo(CODESET)));
        Widget output=toggle("output","Log Output",doc.m_bLogOutput);
        Widget inputLog=toggle("input","Log Commands",doc.m_log_input);
        Widget notes=toggle("notes","Log Notes",doc.m_bLogNotes);
        Widget append=toggle("append","Append to existing log file",App.m_bAppendToLogFiles);
        Widget header=toggle("worldName","Write world name to log file",writeName);
        styleDialog(dialog,"Log game session");
        while(true){
            if(!dialogAccepted(dialog)){XtDestroyWidget(dialog);return;}
            string value=getText(number);char *end=nullptr;
            long n=strtol(value.c_str(),&end,10);
            if(end==value.c_str()||*end||n<0||n>500000){
                message(dialog,"Enter a line count between 0 and 500000.");
                continue;
            }
            if(!XmToggleButtonGetState(output) && !confirmQuestion("You are not logging output from the MUD - is this intentional?",true))continue;
            capture=int(n);
            if(capture>0)capture+=std::max(0,count()-originalCount);
            break;
        }
        appendFile=XmToggleButtonGetState(append);
        writeName=XmToggleButtonGetState(header);
        doc.m_bLogOutput=XmToggleButtonGetState(output);
        doc.m_log_input=XmToggleButtonGetState(inputLog);
        doc.m_bLogNotes=XmToggleButtonGetState(notes);
        preamble=encoding(getText(text),nl_langinfo(CODESET),"UTF-8").c_str();
        XtDestroyWidget(dialog);
    }
    Widget picker=XmCreateFileSelectionDialog(shell,const_cast<char*>("logFile"),NULL,0);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    Widget filename=XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT);
    const CString suggestion=doc.SuggestedLogName();
    XmString directory=label(browsingDirectory(ExtractDirectory(suggestion)).str());
    XtVaSetValues(picker,XmNdirectory,directory,NULL);
    XmStringFree(directory);
    setText(filename,suggestion.str());
    styleDialog(picker,"Log file name");
    string path;
    while(true){
        if(!dialogAccepted(picker)){XtDestroyWidget(picker);return;}
        path=getText(filename);
        if(path.empty()||path.back()=='/')continue;
        auto name=path.substr(path.find_last_of('/')+1);
        if(name.find('.')==string::npos)path+=".txt";
        if(!appendFile && access(path.c_str(),F_OK)==0 && !confirmQuestion(("Replace "+path+"?").c_str(),true))continue;
        break;
    }
    XtDestroyWidget(picker);
    if(doc.OpenLog(path.c_str(),appendFile)!=mushworld::eOK){
        message(shell,"Unable to open log file \""+path+"\"");
        return;
    }
    CLineList history;
    for(const auto &line:lines)history.AddTail(line.get());
    if(telnet&&telnet->m_pCurrentLine)history.AddTail(telnet->m_pCurrentLine);
    doc.WriteSessionHeader(history,capture,appendFile,writeName,preamble);
}

void loggingSettings(){
    if(!world)return;
    Widget dialog=mapDialog(shell,"loggingSettings","World Logging");
    Widget columns=XtVaCreateManagedWidget("loggingPage",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    Widget general=XtVaCreateManagedWidget("general",xmRowColumnWidgetClass,columns,NULL);
    Widget templates=XtVaCreateManagedWidget("templates",xmRowColumnWidgetClass,columns,NULL);

    struct Toggle { const char *key; const char *label; Widget field; };
    Toggle toggles[]={
        {"log_output","Log output",nullptr},
        {"log_input","Log commands",nullptr},
        {"log_notes","Log notes",nullptr},
        {"write_world_name_to_log","Write world name to log file",nullptr},
        {"log_raw","Log raw network data",nullptr},
        {"log_html","Use HTML",nullptr},
        {"log_in_colour","Include colours in HTML",nullptr},
    };
    for(auto &toggle:toggles)
        toggle.field=mapToggle(general,toggle.key,toggle.label,world->GetOption(toggle.key)!=0);

    struct Text { const char *key; const char *label; int rows; Widget parent; Widget field; };
    Text fields[]={
        {"auto_log_file_name","Automatic log filename",1,general,nullptr},
        {"log_file_preamble","File preamble",3,general,nullptr},
        {"log_file_postamble","File postamble",3,general,nullptr},
        {"log_line_preamble_output","Output prefix",1,templates,nullptr},
        {"log_line_postamble_output","Output suffix",1,templates,nullptr},
        {"log_line_preamble_input","Command prefix",1,templates,nullptr},
        {"log_line_postamble_input","Command suffix",1,templates,nullptr},
        {"log_line_preamble_notes","Note prefix",1,templates,nullptr},
        {"log_line_postamble_notes","Note suffix",1,templates,nullptr},
    };
    for(auto &field:fields){
        CString value=world->GetAlphaOptionItem(world->GetAlphaOptionIndex(field.key));
        if(field.rows>1)value.Replace("\r\n","\n");
        field.field=mapField(field.parent,
            field.key,field.label,value.str(),field.rows);
        XtVaSetValues(field.field,XmNcolumns,32,NULL);
    }

    styleDialog(dialog,"World Logging");
    if(dialogAccepted(dialog)){
        for(const auto &toggle:toggles)
            world->SetOption(toggle.key,XmToggleButtonGetState(toggle.field));
        for(const auto &field:fields){
            CString value=mapValue(field.field);
            if(field.rows>1){
                CString previous=world->GetAlphaOptionItem(world->GetAlphaOptionIndex(field.key));
                previous.Replace("\r\n","\n");
                if(value==previous)continue;
                value.Replace("\n","\r\n");
            }
            world->SetAlphaOption(field.key,value);
        }
    }
    XtDestroyWidget(dialog);
}
