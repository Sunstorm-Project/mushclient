void WorldWindows::hideActivity(){
    if(activityTimer){XtRemoveTimeOut(activityTimer);activityTimer=0;}
    if(activityShell)XtDestroyWidget(activityShell);
    activityShell=activityList=nullptr;
    activityWorlds.clear();
    activityLabels.clear();
}

Client *WorldWindows::selectedActivityWorld() const{
    int *positions=nullptr,count=0;
    if(!activityList || !XmListGetSelectedPos(activityList,&positions,&count))return nullptr;
    const unsigned index=positions[0]-1;
    XtFree(reinterpret_cast<char*>(positions));
    if(index>=activityWorlds.size())return nullptr;
    Client *selected=activityWorlds[index];
    for(const auto &entry:clients)
        if(entry.get()==selected && entry->running && entry->world)return selected;
    return nullptr;
}

void WorldWindows::updateActivity(){
    if(!activityList)return;
    Client *selected=selectedActivityWorld();
    std::vector<Client*> current;
    std::vector<string> rows;
    for(const auto &entry:clients){
        if(!entry->running || !entry->world)continue;
        auto &doc=*entry->world;
        current.push_back(entry.get());
        const auto status=mushworld::GetConnectionStatus(doc.m_iConnectPhase);
        string row=std::to_string(current.size())+"  "+doc.m_mush_name.str()+"   |   "+
            std::to_string(doc.m_new_lines)+" new   |   "+std::to_string(doc.GetLineCount())+
            " lines   |   "+status.str();
        long long seconds=entry->connectionDuration;
        if(entry->connectedAt){
            seconds+=Client::activitySeconds()-entry->connectedAt;
            row+="   |   Since "+entry->connectedSince.Format("%#I:%M %p, %d %b").str();
        }
        if(seconds>0){
            string elapsed;
            if(seconds>=86400)elapsed+=std::to_string(seconds/86400)+"d ";
            if(seconds>=3600)elapsed+=std::to_string((seconds/3600)%24)+"h ";
            if(seconds>=60)elapsed+=std::to_string((seconds/60)%60)+"m ";
            row+="   |   "+elapsed+std::to_string(seconds%60)+"s";
        }
        rows.push_back(encoding(row,"UTF-8",nl_langinfo(CODESET)));
    }
    if(rows!=activityLabels || current!=activityWorlds){
        int top=1;
        XtVaGetValues(activityList,XmNtopItemPosition,&top,NULL);
        XmListDeleteAllItems(activityList);
        activityWorlds=std::move(current);
        activityLabels=std::move(rows);
        for(size_t i=0;i<activityLabels.size();++i){
            XmString text=label(activityLabels[i]);XmListAddItemUnselected(activityList,text,0);XmStringFree(text);
            if(activityWorlds[i]==selected)XmListSelectPos(activityList,i+1,False);
        }
        if(!activityWorlds.empty())XmListSetPos(activityList,std::min(top,int(activityWorlds.size())));
    }
    XtSetSensitive(activitySwitch,selected!=nullptr);
    XtSetSensitive(activitySettings,selected && !selected->connecting);
    XtSetSensitive(activityConnect,selected && selected->fd<0 && !selected->address.empty());
    XtSetSensitive(activityDisconnect,selected && selected->fd>=0);
}

void WorldWindows::showActivity(Client &from){
    if(activityShell){
        updateActivity();
        XMapRaised(from.display,XtWindow(activityShell));
        return;
    }
    activityShell=XtVaAppCreateShell("activity","MUSHclient",topLevelShellWidgetClass,from.display,
        XtNtitle,"Activity List",XtNwidth,900,XtNheight,300,NULL);
    Widget box=XtVaCreateManagedWidget("activity",xmRowColumnWidgetClass,activityShell,NULL);
    activityList=XmCreateScrolledList(box,const_cast<char*>("worldActivity"),nullptr,0);
    XtVaSetValues(activityList,XmNvisibleItemCount,10,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    XtManageChild(activityList);
    Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    auto switchWorld=[this]{
        auto *client=selectedActivityWorld();
        if(!client)return;
        XMapRaised(client->display,XtWindow(client->shell));
        XWindowAttributes window;
        if(XGetWindowAttributes(client->display,XtWindow(client->shell),&window) && window.map_state==IsViewable)
            XSetInputFocus(client->display,XtWindow(client->shell),RevertToParent,CurrentTime);
        XmProcessTraversal(client->input,XmTRAVERSE_CURRENT);
    };
    activitySwitch=from.mapButton(actions,"switchWorld","Switch to World",switchWorld);
    activityConnect=from.mapButton(actions,"connect","Connect",[this]{
        if(auto *client=selectedActivityWorld())client->command(mushmenu::ID_CONNECTION_CONNECT);
        updateActivity();
    });
    activityDisconnect=from.mapButton(actions,"disconnect","Disconnect",[this]{
        if(auto *client=selectedActivityWorld())client->command(mushmenu::ID_CONNECTION_DISCONNECT);
        updateActivity();
    });
    activitySettings=from.mapButton(actions,"settings","Configure World...",[this]{
        if(auto *client=selectedActivityWorld())client->command(mushmenu::ID_GAME_PREFERENCES);
        updateActivity();
    });
    from.mapButton(actions,"close","Close",[this]{hideActivity();});
    XtAddCallback(activityList,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer){
        static_cast<WorldWindows*>(data)->updateActivity();
    },this);
    XtAddCallback(activityList,XmNdefaultActionCallback,[](Widget,XtPointer data,XtPointer){
        auto *windows=static_cast<WorldWindows*>(data);
        XtCallCallbacks(windows->activitySwitch,XmNactivateCallback,nullptr);
    },this);
    const Atom close=XmInternAtom(from.display,const_cast<char*>("WM_DELETE_WINDOW"),False);
    XtVaSetValues(activityShell,XmNdeleteResponse,XmDO_NOTHING,NULL);
    XmAddWMProtocolCallback(activityShell,close,[](Widget,XtPointer data,XtPointer){
        static_cast<WorldWindows*>(data)->hideActivity();
    },this);
    styleDialog(box,"Activity List");
    updateActivity();
    XtPopup(activityShell,XtGrabNone);
    scheduleActivityUpdate();
}

void WorldWindows::scheduleActivityUpdate(){
    auto refresh=[](XtPointer data,XtIntervalId*){
        auto *windows=static_cast<WorldWindows*>(data);
        windows->activityTimer=0;
        if(windows->activityShell){
            windows->updateActivity();
            windows->scheduleActivityUpdate();
        }
    };
    activityTimer=XtAppAddTimeOut(XtWidgetToApplicationContext(activityShell),1000,refresh,this);
}
