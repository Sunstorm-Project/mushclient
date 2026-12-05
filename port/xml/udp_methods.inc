// Native IPv4 transport for the original Lua UDP methods.
static constexpr auto invalidIpv4Address=static_cast<decltype(in_addr{}.s_addr)>(-1);
long WorldOptions::UdpSend(LPCTSTR address,int port,LPCTSTR text){
    sockaddr_in target{};
    target.sin_family=AF_INET;
    target.sin_port=htons(port);
    target.sin_addr.s_addr=inet_addr(address);
    if(target.sin_addr.s_addr==invalidIpv4Address || port<1 || port>65535)return -1;

    const int fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd<0)return errno;
    const int enabled=1;
    setsockopt(fd,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<const char*>(&enabled),sizeof enabled);
    const auto sent=sendto(fd,text,strlen(text),0,reinterpret_cast<const sockaddr*>(&target),sizeof target);
    const int result=sent<0?errno:0;
    close(fd);
    return result;
}

long WorldOptions::UdpListen(LPCTSTR address,int port,LPCTSTR script){
    if(!m_CurrentPlugin)return eNotAPlugin;
    const auto plugin=m_CurrentPlugin->m_strID;
    auto previous=udpListeners.find(port);
    if(previous!=udpListeners.end()){
        if(previous->second.plugin!=plugin)return eBadParameter;
        const int fd=previous->second.fd;
        if(onUdpWatch)onUdpWatch(fd,false);
        close(fd);
        udpListeners.erase(previous);
    }
    if(!*script)return eNoNameSpecified;
    if(port<1 || port>65535)return eBadParameter;
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_port=htons(port);
    local.sin_addr.s_addr=*address?inet_addr(address):htonl(INADDR_ANY);
    if(local.sin_addr.s_addr==invalidIpv4Address)return eBadParameter;

    const int fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd<0)return eBadParameter;
    if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || fcntl(fd,F_SETFL,O_NONBLOCK)<0 ||
       bind(fd,reinterpret_cast<const sockaddr*>(&local),sizeof local)<0){
        close(fd);
        return eBadParameter;
    }
    udpListeners.emplace(port,UdpListener{fd,plugin,script});
    if(onUdpWatch)onUdpWatch(fd,true);
    return eOK;
}

void WorldOptions::ReceiveUdp(int fd){
    for(const auto &entry:udpListeners){
        if(entry.second.fd!=fd)continue;
        char text[1000];
        const auto count=recv(fd,text,sizeof text,0);
        if(count<0 || size_t(count)>=sizeof text)return;
        text[count]='\0';
        const auto listener=entry.second;
        if(onUdpMessage)onUdpMessage(listener.plugin,listener.script,text);
        return;
    }
}

void WorldOptions::CloseUdpListeners(){
    for(const auto &entry:udpListeners){
        const int fd=entry.second.fd;
        if(onUdpWatch)onUdpWatch(fd,false);
        close(fd);
    }
    udpListeners.clear();
}

NativeStringVariant WorldOptions::UdpPortList(){
    NativeValueArray ports;
    if(!udpListeners.empty()){
        ports.CreateOneDim(VT_VARIANT,udpListeners.size());
        long index=0;
        for(const auto &entry:udpListeners){
            NativeStringVariant port;
            SetUpVariantLong(port,entry.first);
            ports.PutElement(&index,&port);
            ++index;
        }
    }
    return ports.Detach();
}

long WorldOptions::GetUdpPort(long first,long last){
    if(first>last || first<1 || last>65535)return 0;
    std::set<long> used;
    auto *documents=App.m_pWorldDocTemplate;
    for(POSITION position=documents->GetFirstDocPosition();position;){
        const auto *doc=documents->GetNextDoc(position);
        for(const auto &entry:doc->udpListeners)used.insert(entry.first);
    }
    for(long port=first;port<last;++port)
        if(!used.count(port))return port;
    return 0;
}
