void socketInfo(){
    if(inputToolOpen)return;
    char hostname[256]{};
    const bool named=gethostname(hostname,sizeof hostname-1)==0 && *hostname;
    const auto addresses=named?mushworld::WorldOptions::GetHostAddress(hostname):mushworld::NativeStringVariant{};
    string joined;
    if(addresses.array){
        for(const auto &entry:*addresses.array){
            if(!joined.empty())joined+=", ";
            joined+=entry.bstrVal.str();
        }
    }
    Widget dialog=mapDialog(shell,"socketInfo","Network Socket Information");
    Widget panel=XtVaCreateManagedWidget("network",xmRowColumnWidgetClass,dialog,NULL);
    mapField(panel,"hostname","Host name",named?hostname:"(unknown)",1,false);
    mapField(panel,"addresses","IPv4 addresses",joined.empty()?"(none resolved)":joined,1,false);
    const long limit=sysconf(_SC_OPEN_MAX);
    mapField(panel,"descriptorLimit","Open descriptor limit",limit<0?"(unknown)":std::to_string(limit),1,false);
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Network Socket Information");
    inputToolOpen=true;
    dialogAccepted(dialog);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}
void worldInfo(){
    if(inputToolOpen || !world)return;
    auto &doc=*world;
    Widget dialog=mapDialog(shell,"worldInfo","World Information");
    Widget columns=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,20,NULL);
    Widget left=XtVaCreateManagedWidget("connection",xmRowColumnWidgetClass,columns,NULL);
    Widget right=XtVaCreateManagedWidget("counters",xmRowColumnWidgetClass,columns,NULL);
    auto show=[this](Widget panel,const char *name,const string &value){
        mapField(panel,name,name,value,1,false);
    };
    show(left,"World",doc.m_mush_name.str());
    show(left,"Status",mushworld::GetConnectionStatus(doc.m_iConnectPhase).str());
    sockaddr_in peer{};
    socklen_t length=sizeof peer;
    const bool hasPeer=fd>=0 && getpeername(fd,reinterpret_cast<sockaddr*>(&peer),&length)==0 &&
        peer.sin_family==AF_INET;
    show(left,"IP address",hasPeer?inet_ntoa(peer.sin_addr):"(unknown)");
    show(left,"Connected since",connectedAt?connectedSince.Format("%A, %B %d, %Y, %#I:%M %p").str():"n/a");
    const auto elapsed=connectionDuration+(connectedAt?activitySeconds()-connectedAt:0);
    show(left,"Connection duration",mushworld::CFormat("%lldd %02lldh %02lldm %02llds",
        elapsed/86400,(elapsed/3600)%24,(elapsed/60)%60,elapsed%60).str());
    show(left,"Bytes received",std::to_string(doc.m_nBytesIn));
    show(left,"Bytes sent",std::to_string(doc.m_nBytesOut));
    show(left,"Packets received / sent",std::to_string(doc.m_iInputPacketCount)+" / "+std::to_string(doc.m_iOutputPacketCount));
    const auto compressed=telnet->m_nTotalCompressed;
    const auto uncompressed=telnet->m_nTotalUncompressed;
    show(left,"MCCP",telnet->m_iMCCP_type?
        "Version "+std::to_string(telnet->m_iMCCP_type)+(telnet->m_bCompress?" (active)":" (inactive)"):"Inactive");
    show(left,"Compressed / expanded bytes",std::to_string(compressed)+" / "+std::to_string(uncompressed));
    if(uncompressed)
        show(left,"Compression ratio",mushworld::CFormat("%.1f%%",100.0*compressed/uncompressed).str());

    auto matched=[](auto &map,auto *item){
        long long total=0;
        for(POSITION position=map.GetStartPosition();position;){
            CString key;
            map.GetNextAssoc(position,key,item);
            total+=item->nMatched;
        }
        return std::to_string(map.GetCount())+" / "+std::to_string(total);
    };
    show(right,"Output buffer",std::to_string(doc.GetLinesInBufferCount())+" / "+std::to_string(doc.m_maxlines));
    show(right,"Unseen lines",std::to_string(doc.m_new_lines));
    show(right,"Triggers / matches",matched(doc.m_TriggerMap,static_cast<mushworld::CTrigger*>(nullptr)));
    show(right,"Aliases / matches",matched(doc.m_AliasMap,static_cast<mushworld::CAlias*>(nullptr)));
    show(right,"Timers / firings",matched(doc.m_TimerMap,static_cast<mushworld::CTimer*>(nullptr)));
    show(right,"MXP",telnet->m_bMXP?"Active":"Inactive");
    show(right,"MXP custom elements",std::to_string(telnet->mxpElements.size()));
    show(right,"MXP tags received",std::to_string(telnet->mxpTags));
    show(right,"MXP custom entities",std::to_string(doc.m_CustomEntityMap.GetCount()));
    show(right,"MXP entities received",std::to_string(telnet->m_iMXPentities));
    show(right,"MXP errors",std::to_string(telnet->mxpErrors));
    show(right,"MXP open tags",std::to_string(telnet->m_ActiveTagList.GetCount()));

    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"World Information");
    inputToolOpen=true;
    dialogAccepted(dialog);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}
