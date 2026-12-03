// Each world has its own document, socket and shell on the same Xt event loop.
WorldWindows::~WorldWindows(){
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

void WorldWindows::exit(){
    for(auto &c:clients){
        if(!c->running)continue;
        Client *current=c.get();
        current->requestWorldClose([this,current]{current->running=false;exit();});
        return;
    }
}

void WorldWindows::collect(){
    for(auto i=clients.begin();i!=clients.end();){
        if((*i)->running){++i;continue;}
        auto closed=std::move(*i);
        i=clients.erase(i);
        closed.reset();
    }
}
