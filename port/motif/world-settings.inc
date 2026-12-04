// General world properties and the original three-field Quick Connect dialog.
void worldSettings(bool creating,bool quick){
    auto *existing=creating?nullptr:world.get();
    if(!creating&&!existing)return;
    const char *title=quick?"Quick Connect":creating?"New World":"World Properties";
    Widget dialog=mapDialog(shell,"worldSettings",title);
    Widget box=XtVaCreateManagedWidget("general",xmRowColumnWidgetClass,dialog,NULL);
    Widget name=mapField(box,"worldName","World name",existing?existing->m_mush_name.str():(quick?"Untitled world":""));
    Widget site=mapField(box,"server","TCP/IP address",existing?existing->m_server.str():"");
    Widget port=mapField(box,"port","Port number",std::to_string(existing?existing->m_port:4000));
    Widget automatic=nullptr,tls=nullptr,proxyType=nullptr,proxySite=nullptr,proxyPort=nullptr;
    if(quick){
        XtVaSetValues(name,XmNmaxLength,255,NULL);
        XtVaSetValues(site,XmNmaxLength,255,NULL);
    }else{
        automatic=mapToggle(box,"saveAutomatically","Save world automatically",existing&&existing->m_bSaveWorldAutomatically);
        tls=mapToggle(box,"useSSL","Use SSL/TLS",existing&&existing->m_bUseSSL);
        proxyType=XmCreateRadioBox(box,const_cast<char*>("proxyType"),nullptr,0);
        XtVaSetValues(proxyType,XmNorientation,XmHORIZONTAL,NULL);
        int index=0;
        for(const char *caption:{"No proxy","SOCKS 4","SOCKS 5"}){
            mapToggle(proxyType,"proxy",caption,index==(existing?existing->m_iSocksProcessing:0));++index;
        }
        XtManageChild(proxyType);
        proxySite=mapField(box,"proxyServer","Proxy server",existing?existing->m_strProxyServerName.str():"");
        proxyPort=mapField(box,"proxyPort","Proxy port",std::to_string(existing?existing->m_iProxyServerPort:1080));
    }
    styleDialog(dialog,title);
    auto number=[](Widget field,int minimum,long &value){
        CString text=getText(field).c_str();text.TrimLeft();text.TrimRight();
        char *end=nullptr;const char *start=text;
        value=strtol(start,&end,10);
        return end!=start && !*end && value>=minimum && value<=65535;
    };
    while(dialogAccepted(dialog)){
        CString worldName=mapValue(name),server=mapValue(site),proxyServer;
        worldName.TrimLeft();worldName.TrimRight();server.TrimLeft();server.TrimRight();
        long serverPort=0,proxyNumber=0;int proxy=0;
        if(worldName.IsEmpty()){message(dialog,"Your world name cannot be blank.");continue;}
        if(server.IsEmpty()){message(dialog,"The world IP address cannot be blank.");continue;}
        if(!number(port,1,serverPort)){message(dialog,"Enter a world port between 1 and 65535.");continue;}
        if(proxyType){
            WidgetList children;Cardinal count;
            XtVaGetValues(proxyType,XmNchildren,&children,XmNnumChildren,&count,NULL);
            for(Cardinal i=0;i<count;++i)if(XmToggleButtonGetState(children[i]))proxy=i;
            proxyServer=mapValue(proxySite);proxyServer.TrimLeft();proxyServer.TrimRight();
            if(proxy && proxyServer.IsEmpty()){message(dialog,"The proxy server address cannot be blank.");continue;}
            if(!number(proxyPort,proxy?1:0,proxyNumber)){message(dialog,"Enter a valid proxy port.");continue;}
        }
        Client *target=this;
        std::unique_ptr<mushworld::WorldOptions> fresh;
        if(creating){
            fresh.reset(new mushworld::WorldOptions);
            fresh->m_strWorldID=GetUniqueID();
            if(windows && world){target=&windows->create();target->initializePeer(*this);}
        }
        auto &doc=creating?*fresh:*existing;
        bool changed=doc.m_mush_name!=worldName || doc.m_server!=server || doc.m_port!=serverPort;
        doc.m_mush_name=worldName;doc.m_server=server;doc.m_port=serverPort;
        if(!quick){
            bool save=XmToggleButtonGetState(automatic),ssl=XmToggleButtonGetState(tls);
            changed=changed || doc.m_bSaveWorldAutomatically!=save || doc.m_bUseSSL!=ssl ||
                doc.m_iSocksProcessing!=proxy || doc.m_strProxyServerName!=proxyServer || doc.m_iProxyServerPort!=proxyNumber;
            doc.m_bSaveWorldAutomatically=save;doc.m_bUseSSL=ssl;
            doc.m_iSocksProcessing=proxy;doc.m_strProxyServerName=proxyServer;doc.m_iProxyServerPort=proxyNumber;
        }
        if(creating || changed)doc.SetModifiedFlag();
        if(creating)target->startWorld(std::move(fresh),"",quick);
        else if(changed)updateWorldTitleAndAddress();
        break;
    }
    XtDestroyWidget(dialog);
}
