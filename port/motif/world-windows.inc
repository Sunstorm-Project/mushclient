// Each world has its own document, socket and shell on the same Xt event loop.
WorldWindows::~WorldWindows(){
    hideActivity();
    while(!clients.empty()){
        auto closing=std::move(clients.back());
        clients.pop_back();
        closing.reset();
    }
}

Client &WorldWindows::create(){
    clients.emplace_back(new Client(this));
    return *clients.back();
}

Client *WorldWindows::openWorld(Client &from,const string &path){
    struct stat wanted{};
    if(stat(path.c_str(),&wanted)==0){
        for(auto &entry:clients){
            Client &c=*entry;
            struct stat existing{};
            if(c.running && c.world && stat(c.world->m_nativePathName,&existing)==0 &&
               wanted.st_dev==existing.st_dev && wanted.st_ino==existing.st_ino){
                XMapRaised(c.display,XtWindow(c.shell));
                c.rememberRecentWorld(c.world->m_nativePathName.str());
                return &c;
            }
        }
    }
    Client *target=&from;
    if(from.world){
        target=&create();
        target->initializePeer(from);
    }
    if(target->open(path,from.shell))return target;
    if(target!=&from)target->running=false;
    return nullptr;
}

void WorldWindows::openStartup(Client &from,bool connect){
    for(const string &path:from.startupPaths()){
        Client *client=openWorld(from,path);
        if(connect && client && client->fd<0 && !client->address.empty())
            client->connectTo(client->address);
    }
}

bool WorldWindows::canConnect() const{
    for(const auto &c:clients)
        if(c->running && c->fd<0 && !c->address.empty())return true;
    return false;
}

void WorldWindows::connectAll(){
    for(const auto &c:clients)
        if(c->running && c->fd<0 && !c->address.empty())c->connectTo(c->address);
}

bool WorldWindows::canCloseNotepads() const{
    return !closingNotepads && !exitPending &&
        std::any_of(clients.begin(),clients.end(),[](const auto &client){
            return client->running && !client->notepads.empty();
        });
}

void WorldWindows::closeAllNotepads(){
    if(!canCloseNotepads())return;
    std::vector<Client*> open;
    for(const auto &client:clients)if(client->running)open.push_back(client.get());
    closingNotepads=true;
    for(auto *client:open){
        if(!client->closeAllNotepads())break;
    }
    closingNotepads=false;
}

void WorldWindows::exit(){
    if(closingNotepads || exitPending || std::any_of(clients.begin(),clients.end(),[](const auto &client){
        return client->hasModalTool() || client->closePending || client->windowClosePending || !client->running;
    }))return;
    exitPending=true;
    prepareExit(0);
}

void WorldWindows::prepareExit(size_t index){
    if(index<clients.size()){
        clients[index]->requestWorldClose([this,index](bool proceed){
            if(proceed)prepareExit(index+1);
            else exitPending=false;
        });
        return;
    }

    // Save or discard decisions precede teardown. A cancellation in one
    // window keeps every world and notepad open.
    for(const auto &client:clients){
        if(!client->confirmAllNotepadsClose()){
            exitPending=false;
            return;
        }
    }
    for(const auto &client:clients)client->running=false;
    exitPending=false;
}

void WorldWindows::collect(){
    const size_t before=clients.size();
    for(auto i=clients.begin();i!=clients.end();){
        if((*i)->running){++i;continue;}
        auto closed=std::move(*i);
        i=clients.erase(i);
        closed.reset();
    }
    if(clients.size()!=before)
        for(auto &entry:clients)entry->refreshToolbarActions();
}

bool WorldWindows::canSend() const{
    return std::any_of(clients.begin(),clients.end(),[](const auto &client){
        return client->canSendToWorld();
    });
}

void WorldWindows::sendToWorlds(Client &from){
    struct Recipient { Client *client; unsigned long generation; };
    std::vector<Recipient> recipients;
    for(auto &client:clients)
        if(client->canSendToWorld())recipients.push_back({client.get(),client->generation});
    if(recipients.empty())return;

    Widget dialog=from.mapDialog(from.shell,"sendToWorlds","Send to All Worlds");
    Widget box=XtVaCreateManagedWidget("sendPage",xmRowColumnWidgetClass,dialog,NULL);
    Widget worlds=XmCreateScrolledList(box,const_cast<char*>("worlds"),nullptr,0);
    XtVaSetValues(worlds,XmNvisibleItemCount,6,XmNselectionPolicy,XmMULTIPLE_SELECT,NULL);
    for(size_t i=0;i<recipients.size();++i){
        const auto &doc=*recipients[i].client->world;
        XmString item=label(encoding(doc.m_mush_name.str(),"UTF-8",nl_langinfo(CODESET)));
        XmListAddItemUnselected(worlds,item,0);
        XmStringFree(item);
        if(doc.m_bSelected)XmListSelectPos(worlds,int(i+1),False);
    }
    XtManageChild(worlds);
    Widget actions=XtVaCreateManagedWidget("selectionActions",xmRowColumnWidgetClass,box,
        XmNorientation,XmHORIZONTAL,NULL);
    from.mapButton(actions,"selectAll","Select All",[worlds,count=recipients.size()]{
        for(size_t i=0;i<count;++i)
            if(!XmListPosSelected(worlds,int(i+1)))XmListSelectPos(worlds,int(i+1),False);
    });
    from.mapButton(actions,"selectNone","Select None",[worlds]{XmListDeselectAllItems(worlds);});
    Widget text=from.mapField(box,"commands","Commands","",8);
    inheritFont(text,true);
    Widget echo=from.mapToggle(box,"echo","Echo commands",echoSendToAll);
    styleDialog(dialog,"Send to All Worlds");

    auto stillConnected=[](const Recipient &target){
        return target.client->canSendToWorld() && target.client->generation==target.generation;
    };
    while(from.dialogAccepted(dialog)){
        CString commands=from.mapValue(text);
        int *positions=nullptr,count=0;
        std::vector<Recipient> selected;
        if(XmListGetSelectedPos(worlds,&positions,&count)){
            for(int i=0;i<count;++i){
                const auto &target=recipients.at(positions[i]-1);
                if(stillConnected(target))selected.push_back(target);
            }
            XtFree(reinterpret_cast<char*>(positions));
        }
        if(selected.empty() || commands.IsEmpty()){
            message(dialog,"Select at least one connected world and enter a command.");
            continue;
        }
        const bool echoCommands=XmToggleButtonGetState(echo);
        echoSendToAll=echoCommands;
        for(auto &client:clients)
            if(client->world)client->world->m_bSelected=false;
        for(const auto &target:selected)
            target.client->world->m_bSelected=true;

        commands.Replace("\r\n","\n");
        commands.Replace("\n","\r\n");
        XtDestroyWidget(dialog);
        for(const auto &target:selected){
            if(!stillConnected(target))continue;
            auto &doc=*target.client->world;
            doc.m_bNoEcho=target.client->telnet->m_bNoEcho;
            doc.SendMsg(commands,echoCommands,false,doc.LoggingInput());
        }
        return;
    }
    XtDestroyWidget(dialog);
}

static bool arrangeableWorld(const Client &client,XWindowAttributes &geometry){
    return client.running && client.world && !client.fullscreen && client.shell &&
        XtIsRealized(client.shell) &&
        XGetWindowAttributes(client.display,XtWindow(client.shell),&geometry) &&
        geometry.map_state==IsViewable;
}

bool WorldWindows::canArrange() const{
    return std::any_of(clients.begin(),clients.end(),[](const auto &client){
        return client->running && client->world && !client->fullscreen && XtIsRealized(client->shell);
    });
}

void WorldWindows::arrange(Layout layout){
    struct WorldFrame{
        Client *client;
        int decorationWidth,decorationHeight,minWidth,minHeight;
    };
    std::vector<WorldFrame> visible;
    int minimumWidth=1,minimumHeight=1;
    for(const auto &client:clients){
        XWindowAttributes geometry;
        if(!arrangeableWorld(*client,geometry))continue;
        const Window clientWindow=XtWindow(client->shell);
        Window frameWindow=clientWindow;
        for(;;){
            Window root,parent,*children=nullptr;
            unsigned count=0;
            const Status found=XQueryTree(client->display,frameWindow,&root,&parent,&children,&count);
            if(children)XFree(children);
            if(!found || !parent || parent==root)break;
            frameWindow=parent;
        }
        XWindowAttributes frame;
        int borderWidth=0,borderHeight=0;
        if(frameWindow!=clientWindow && XGetWindowAttributes(client->display,frameWindow,&frame)){
            borderWidth=std::max(0,frame.width-geometry.width+2*frame.border_width);
            borderHeight=std::max(0,frame.height-geometry.height+2*frame.border_width);
        }
        int minWidth=1,minHeight=1;
        XtVaGetValues(client->shell,XtNminWidth,&minWidth,XtNminHeight,&minHeight,NULL);
        minimumWidth=std::max(minimumWidth,minWidth+borderWidth);
        minimumHeight=std::max(minimumHeight,minHeight+borderHeight);
        visible.push_back({client.get(),borderWidth,borderHeight,minWidth,minHeight});
    }
    if(visible.empty())return;

    Screen *screen=XtScreen(visible.front().client->shell);
    const int screenWidth=WidthOfScreen(screen),screenHeight=HeightOfScreen(screen);
    const int number=visible.size();
    int columns=1,rows=1;
    if(layout==Layout::horizontal){
        rows=std::min(number,std::max(1,screenHeight/minimumHeight));
        columns=std::min((number+rows-1)/rows,std::max(1,screenWidth/minimumWidth));
    }else if(layout==Layout::vertical){
        columns=std::min(number,std::max(1,screenWidth/minimumWidth));
        rows=std::min((number+columns-1)/columns,std::max(1,screenHeight/minimumHeight));
    }
    const int step=28;
    const int cascadeSlots=1+std::max(0,std::min((screenWidth-minimumWidth)/step,(screenHeight-minimumHeight)/step));
    const int offsets=std::min(number,cascadeSlots)-1;
    for(int i=0;i<number;++i){
        int x,y,width,height;
        if(layout==Layout::cascade){
            x=y=(i%cascadeSlots)*step;
            width=screenWidth-offsets*step;
            height=screenHeight-offsets*step;
        }else{
            const int index=i%(columns*rows);
            const int column=layout==Layout::horizontal?index/rows:index%columns;
            const int row=layout==Layout::horizontal?index%rows:index/columns;
            x=column*screenWidth/columns;
            y=row*screenHeight/rows;
            width=(column+1)*screenWidth/columns-x;
            height=(row+1)*screenHeight/rows-y;
        }
        auto &frame=visible[i];
        XMoveResizeWindow(frame.client->display,XtWindow(frame.client->shell),x,y,
            std::max(frame.minWidth,width-frame.decorationWidth),
            std::max(frame.minHeight,height-frame.decorationHeight));
    }
    XFlush(visible.front().client->display);
}
