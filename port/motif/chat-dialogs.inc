string chatFilePicker(Widget parent,const string &title,const string &initial,bool save){
    Widget chooser=XmCreateFileSelectionDialog(parent,const_cast<char*>("chatFile"),nullptr,0);
    XtVaSetValues(chooser,XmNmustMatch,save?False:True,NULL);
    XtUnmanageChild(XmFileSelectionBoxGetChild(chooser,XmDIALOG_HELP_BUTTON));
    Widget field=XmFileSelectionBoxGetChild(chooser,XmDIALOG_TEXT);
    if(!initial.empty())setText(field,initial);
    styleDialog(chooser,title);
    const bool active=inputToolOpen;
    inputToolOpen=true;
    string path;
    if(dialogAccepted(chooser,field)){
        const string value=getText(field);
        if(!value.empty() && value.back()!='/')path=Make_Absolute_Path(value.c_str()).str();
    }
    XtDestroyWidget(chooser);
    inputToolOpen=active;
    return path;
}

std::optional<long> chatNumber(Widget field,long minimum,long maximum){
    CString value=mapValue(field);
    value.TrimLeft();value.TrimRight();
    if(value.IsEmpty())return {};
    char *end=nullptr;
    errno=0;
    const long number=strtol(value,&end,10);
    if(errno==ERANGE || *end || number<minimum || number>maximum)return {};
    return number;
}

void chatSettingsDialog(){
    if(!world || inputToolOpen)return;
    auto &doc=*world;
    auto &chat=static_cast<ChatSessions&>(*doc.chat);
    Widget dialog=mapDialog(shell,"chatSettings","World Configuration - Chat");
    Widget columns=XtVaCreateManagedWidget("chatOptions",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,12,NULL);
    Widget box=XtVaCreateManagedWidget("chatConnectionSettings",xmRowColumnWidgetClass,columns,NULL);
    Widget displayOptions=XtVaCreateManagedWidget("chatDisplaySettings",xmRowColumnWidgetClass,columns,NULL);
    Widget name=mapField(box,"chatName","Chat name",doc.m_strOurChatName.str());
    Widget port=mapField(box,"chatPort","Incoming port",std::to_string(doc.m_IncomingChatPort));
    Widget accept=mapToggle(box,"acceptCalls","Accept incoming chat calls",doc.m_bAcceptIncomingChatConnections);
    Widget validate=mapToggle(box,"validateCalls","Confirm incoming chat calls",doc.m_bValidateIncomingCalls);
    Widget saveDirectory=mapField(box,"chatSaveDirectory","Received file directory",doc.m_strChatSaveDirectory.str());
    Widget autoFiles=mapToggle(box,"autoAcceptFiles","Auto-save files from permitted peers",doc.m_bAutoAllowFiles);
    Widget prefix=mapField(displayOptions,"chatPrefix","Message prefix",doc.m_strChatMessagePrefix.str());
    Widget foreground=mapField(displayOptions,"chatForeground","Text colour (#RRGGBB)",formatRgb(doc.m_cChatForegroundColour));
    Widget background=mapField(displayOptions,"chatBackground","Background colour (#RRGGBB)",formatRgb(doc.m_cChatBackgroundColour));
    Widget lines=mapField(displayOptions,"chatLineLimit","Maximum lines (0 for no limit)",
        std::to_string(doc.m_iMaxChatLinesPerMessage));
    Widget bytes=mapField(displayOptions,"chatByteLimit","Maximum bytes (0 for no limit)",
        std::to_string(doc.m_iMaxChatBytesPerMessage));
    Widget ignore=mapToggle(displayOptions,"ignoreChatColours","Ignore incoming chat colours",doc.m_bIgnoreChatColours);
    for(Widget field:{name,port,saveDirectory,prefix,foreground,background,lines,bytes})
        XtVaSetValues(field,XmNcolumns,24,NULL);
    styleDialog(dialog,"World Configuration - Chat");
    inputToolOpen=true;
    while(dialogAccepted(dialog,name)){
        const auto listenPort=chatNumber(port,1,65535);
        CString chatName=mapValue(name);
        chatName.TrimLeft();chatName.TrimRight();
        if(!listenPort || chatName.str().find_first_of("\r\n\t")!=string::npos){
            message(dialog,"Enter a port from 1 to 65535 and a single-line chat name.");
            continue;
        }
        const auto lineLimit=chatNumber(lines,0,10000);
        const auto byteLimit=chatNumber(bytes,0,LONG_MAX);
        COLORREF textColour,backColour;
        if(!lineLimit || !byteLimit || !parseRgb(foreground,textColour) || !parseRgb(background,backColour)){
            message(dialog,"Enter valid message limits and colours in #RRGGBB format.");
            continue;
        }
        const bool incoming=XmToggleButtonGetState(accept);
        const bool confirmCalls=XmToggleButtonGetState(validate);
        const unsigned oldPort=chat.listeningPort();
        if(incoming && oldPort!=*listenPort){
            chat.closeListener();
            if(chat.listen(*listenPort)!=mushworld::eOK){
                if(oldPort)chat.listen(oldPort);
                message(dialog,"Could not start the chat listener on that port.");
                continue;
            }
        }else if(!incoming)chat.stopListening();
        doc.SetOption("chat_port",*listenPort);
        doc.SetOption("validate_incoming_chat_calls",confirmCalls);
        doc.SetOption("chat_foreground_colour",textColour);
        doc.SetOption("chat_background_colour",backColour);
        doc.SetOption("chat_max_lines_per_message",*lineLimit);
        doc.SetOption("chat_max_bytes_per_message",*byteLimit);
        doc.SetOption("ignore_chat_colours",XmToggleButtonGetState(ignore));
        doc.SetOption("auto_allow_files",XmToggleButtonGetState(autoFiles));
        doc.SetAlphaOption("chat_file_save_directory",mapValue(saveDirectory));
        doc.SetAlphaOption("chat_message_prefix",mapValue(prefix));
        chat.setName(chatName);
        break;
    }
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}

void chatCallDialog(Widget parent){
    Widget dialog=mapDialog(parent,"chatCall","Chat Call");
    Widget box=XtVaCreateManagedWidget("chatCallFields",xmRowColumnWidgetClass,dialog,NULL);
    Widget host=mapField(box,"chatHost","Host","");
    Widget port=mapField(box,"remoteChatPort","Port",std::to_string(DEFAULT_CHAT_PORT));
    Widget zchat=mapToggle(box,"zchat","Use zChat protocol",false);
    styleDialog(dialog,"Chat Call");
    while(dialogAccepted(dialog,host)){
        CString endpoint=mapValue(host);
        endpoint.TrimLeft();endpoint.TrimRight();
        const auto remotePort=chatNumber(port,1,65535);
        if(endpoint.IsEmpty() || !remotePort){message(dialog,"Enter a host and a port from 1 to 65535.");continue;}
        const long result=XmToggleButtonGetState(zchat)?world->ChatCallzChat(endpoint,*remotePort):
            world->ChatCall(endpoint,*remotePort);
        if(result==mushworld::eOK)break;
        message(dialog,"Could not place chat call (error "+std::to_string(result)+").");
    }
    XtDestroyWidget(dialog);
}

void chatSessionsDialog(){
    if(!world || inputToolOpen)return;
    auto &chat=static_cast<ChatSessions&>(*world->chat);
    Widget dialog=mapDialog(shell,"chatSessions","Chat Sessions");
    Widget box=XtVaCreateManagedWidget("chatControls",xmRowColumnWidgetClass,dialog,NULL);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("chatPeers"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,8,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    XtManageChild(list);
    Widget text=mapField(box,"chatText","Message","",3);
    Widget actions=XtVaCreateManagedWidget("chatActions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    std::vector<ChatSessions::SessionRow> rows;
    auto selected=[&]() -> const ChatSessions::SessionRow *{
        int *indices=nullptr,count=0;
        if(!XmListGetSelectedPos(list,&indices,&count))return nullptr;
        const auto i=static_cast<unsigned>(indices[0]-1);
        XtFree(reinterpret_cast<char*>(indices));
        return i<rows.size()?&rows[i]:nullptr;
    };
    auto send=[&](bool emote){
        const auto picked=selected();
        const CString line=mapValue(text);
        if(!picked || line.IsEmpty())return;
        const long id=picked->id;
        if(chat.tell(id,line,emote)==mushworld::eOK)setText(text,"");
        else message(dialog,"The selected chat session is unavailable.");
    };
    mapButton(actions,"call","Call...",[&]{chatCallDialog(dialog);});
    Widget tell=mapButton(actions,"sendChat","Chat",[&]{send(false);});
    Widget emote=mapButton(actions,"emoteChat","Emote",[&]{send(true);});
    Widget hangup=mapButton(actions,"hangup","Hang Up",[&]{
        if(const auto picked=selected())world->ChatDisconnect(picked->id);
    });
    Widget fileActions=XtVaCreateManagedWidget("chatFileActions",xmRowColumnWidgetClass,box,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget sendFile=mapButton(fileActions,"sendFile","Send File...",[&]{
        const auto picked=selected();
        if(!picked)return;
        const long id=picked->id;
        const string path=chatFilePicker(dialog,"Send chat file","",false);
        if(!path.empty() && world->ChatSendFile(id,path.c_str())!=mushworld::eOK)
            message(dialog,"Could not start the file transfer.");
    });
    Widget cancelFile=mapButton(fileActions,"cancelFile","Cancel Transfer",[&]{
        if(const auto picked=selected())world->ChatStopFileTransfer(picked->id);
    });
    Widget allowFiles=mapToggle(fileActions,"allowFiles","Allow files from this peer",false);
    std::function<void()> onAllowFiles=[&]{
        if(const auto picked=selected())chat.allowFiles(picked->id,XmToggleButtonGetState(allowFiles));
    };
    XtAddCallback(allowFiles,XmNvalueChangedCallback,[](Widget,XtPointer data,XtPointer){
        (*static_cast<std::function<void()>*>(data))();
    },&onAllowFiles);
    Widget discovery=XtVaCreateManagedWidget("chatDiscovery",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget ping=mapButton(discovery,"pingPeer","Ping",[&]{
        if(const auto picked=selected())world->ChatPing(picked->id);
    });
    Widget peek=mapButton(discovery,"peekPeers","Peek",[&]{
        if(const auto picked=selected())world->ChatPeekConnections(picked->id);
    });
    Widget request=mapButton(discovery,"requestPeers","Request",[&]{
        if(const auto picked=selected())world->ChatRequestConnections(picked->id);
    });
    Widget privacy=mapToggle(discovery,"privatePeer","Private",false);
    Widget muted=mapToggle(discovery,"ignorePeer","Ignore",false);
    auto setFlag=[&](Widget button,const char *option){
        if(const auto picked=selected())
            world->SetChatOption(picked->id,option,XmToggleButtonGetState(button)?"1":"0");
    };
    std::function<void()> onPrivacy=[&]{setFlag(privacy,"private");};
    std::function<void()> onMute=[&]{setFlag(muted,"ignore");};
    auto optionChanged=[](Widget,XtPointer data,XtPointer){
        (*static_cast<std::function<void()>*>(data))();
    };
    XtAddCallback(privacy,XmNvalueChangedCallback,optionChanged,&onPrivacy);
    XtAddCallback(muted,XmNvalueChangedCallback,optionChanged,&onMute);
    auto sensitivity=[&]{
        const auto picked=selected();
        XtSetSensitive(tell,picked && picked->open);
        XtSetSensitive(emote,picked && picked->open);
        XtSetSensitive(hangup,picked!=nullptr);
        const bool ready=picked && picked->open;
        const bool transfer=ready && chat.transferringFile(picked->id);
        XtSetSensitive(sendFile,ready && !transfer);
        XtSetSensitive(cancelFile,transfer);
        XtSetSensitive(allowFiles,ready);
        for(Widget button:{ping,peek,request,privacy,muted})XtSetSensitive(button,ready);
        XmToggleButtonSetState(privacy,ready && world->GetChatOption(picked->id,"private").lVal,False);
        XmToggleButtonSetState(muted,ready && world->GetChatOption(picked->id,"ignore").lVal,False);
        XmToggleButtonSetState(allowFiles,ready && chat.allowsFiles(picked->id),False);
    };
    std::function<void()> update=[&]{
        auto current=chat.sessionRows();
        if(current!=rows){
            const auto picked=selected();
            const long id=picked?picked->id:0;
            rows=std::move(current);
            XmListDeleteAllItems(list);
            for(size_t i=0;i<rows.size();++i){
                const auto &row=rows[i];
                const string caption=row.name+"   "+(row.zchat?"zChat":"MudMaster")+"   "+
                    (row.open?row.version:"Connecting...");
                XmString item=label(caption);
                XmListAddItemUnselected(list,item,0);
                XmStringFree(item);
                if(row.id==id)XmListSelectPos(list,i+1,False);
            }
        }
        sensitivity();
    };
    std::function<void()> onSelection=sensitivity;
    XtAddCallback(list,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer){
        (*static_cast<std::function<void()>*>(data))();
    },&onSelection);
    struct Refresh {
        XtAppContext context;
        XtIntervalId timer=0;
        std::function<void()> &update;
        static void tick(XtPointer data,XtIntervalId*){
            auto &r=*static_cast<Refresh*>(data);
            r.update();
            r.timer=XtAppAddTimeOut(r.context,250,tick,&r);
        }
    } refresh{context,0,update};
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Chat Sessions");
    inputToolOpen=true;
    update();
    refresh.timer=XtAppAddTimeOut(context,250,Refresh::tick,&refresh);
    dialogAccepted(dialog,text);
    XtRemoveTimeOut(refresh.timer);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}
