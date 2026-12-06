void pingResult(Peer &peer,const CString &text){
    if(peer.pingStarted==std::chrono::steady_clock::time_point{}){
        doc.ChatNote(mushchat::eChatPing,mushworld::CFormat("Ping response: %s",(LPCTSTR)text));
        return;
    }
    const std::chrono::duration<double> elapsed=std::chrono::steady_clock::now()-peer.pingStarted;
    peer.pingStarted={};
    peer.lastPing=elapsed.count();
    doc.ChatNote(mushchat::eChatPing,mushworld::CFormat("Ping time to %s: %9.3f seconds",
        peer.remoteName.c_str(),elapsed.count()));
}

void queryPeers(Peer &peer,bool peek){
    using namespace mushchat;
    string text;
    const bool names=peek && !peer.zchat;
    const char sep=names?'~':',';
    for(const auto &entry:peers){
        const auto &other=*entry.second;
        if(&other==&peer || other.privatePeer || other.phase!=Phase::open ||
           other.address.empty() || !other.remotePort)continue;
        if(!text.empty())text+=sep;
        text+=other.address+sep+std::to_string(other.remotePort);
        if(names){
            string name=other.remoteName;
            std::replace(name.begin(),name.end(),'~',' ');
            text+=sep+name;
        }
    }
    if(peek && !text.empty())text+=sep;
    sendFrame(peer,peek?CHAT_PEEK_LIST:CHAT_CONNECTION_LIST,text.c_str());
}

void receivePeerList(Peer &peer,const CString &data,bool peek){
    using namespace mushchat;
    if(!peek){
        if(std::chrono::steady_clock::now()>peer.discoveryUntil)return;
        peer.discoveryUntil={};
    }
    const bool names=peek && !peer.zchat;
    const char sep=names?'~':',';
    std::vector<string> fields;
    const string &text=data.str();
    for(size_t start=0;start<text.size();){
        const size_t end=text.find(sep,start);
        fields.push_back(text.substr(start,end-start));
        if(end==string::npos)break;
        start=end+1;
    }
    const size_t width=names?3:2;
    doc.ChatNote(peek?eChatPeekList:eChatConnectionList,mushworld::CFormat(
        "%s found %lu connections to %s",peek?"Peek":"Request",
        static_cast<unsigned long>(fields.size()/width),peer.remoteName.c_str()));
    constexpr auto invalid=static_cast<decltype(in_addr{}.s_addr)>(-1);
    for(size_t i=0;i+width<=fields.size() && peer.fd>=0;i+=width){
        const string &ip=fields[i];
        const string &number=fields[i+1];
        if(inet_addr(ip.c_str())==invalid || number.empty() ||
           number.find_first_not_of("0123456789")!=string::npos)continue;
        char *end=nullptr;
        const long port=strtol(number.c_str(),&end,10);
        if(*end || port<1 || port>65535)continue;
        if(peek){
            const string row=ip+"   "+number+(names?"   "+fields[i+2]:"");
            doc.ChatNote(eChatPeekList,row.c_str());
        }else if(i/width<32)call(ip.c_str(),port,false);
    }
}

static bool Peer::*booleanOption(const CString &name){
    if(name=="private")return &Peer::privatePeer;
    if(name=="ignore")return &Peer::ignore;
    if(name=="can_send_files")return &Peer::allowFiles;
    if(name=="served")return &Peer::served;
    return nullptr;
}

static CString normalizedChatOption(CString name){
    name.TrimLeft();name.TrimRight();name.MakeLower();
    return name;
}

public:
long ping(long id) override {
    auto entry=peers.find(id);
    if(entry==peers.end() || entry->second->phase!=Phase::open)return mushworld::eChatIDNotFound;
    const auto peer=entry->second;
    peer->pingStarted=std::chrono::steady_clock::now();
    sendFrame(*peer,mushchat::CHAT_PING_REQUEST,CTime::GetCurrentTime().Format("%A, %B %d, %Y, %#I:%M %p"));
    return mushworld::eOK;
}

long discover(long id,bool connectPeers) override {
    auto entry=peers.find(id);
    if(entry==peers.end() || entry->second->phase!=Phase::open)return mushworld::eChatIDNotFound;
    const auto peer=entry->second;
    if(connectPeers)peer->discoveryUntil=std::chrono::steady_clock::now()+std::chrono::seconds(30);
    sendFrame(*peer,connectPeers?mushchat::CHAT_REQUEST_CONNECTIONS:mushchat::CHAT_PEEK_CONNECTIONS,"");
    return mushworld::eOK;
}

mushworld::NativeStringVariant getOption(long id,const CString &key) override {
    const auto entry=peers.find(id);
    mushworld::NativeStringVariant result;
    if(entry==peers.end())return result;
    const auto &peer=*entry->second;
    const CString name=normalizedChatOption(key);
    if(const auto field=booleanOption(name))doc.SetUpVariantLong(result,peer.*field);
    else if(name=="user")doc.SetUpVariantLong(result,peer.userOption);
    else if(name=="group")doc.SetUpVariantString(result,peer.group.c_str());
    else if(name=="server")doc.SetUpVariantString(result,peer.server.c_str());
    else if(name=="username")doc.SetUpVariantString(result,peer.remoteName.c_str());
    else if(name=="version")doc.SetUpVariantString(result,peer.version.c_str());
    else if(name=="address")doc.SetUpVariantString(result,peer.address.c_str());
    return result;
}

long setOption(long id,const CString &key,const CString &value) override {
    using namespace mushworld;
    const auto entry=peers.find(id);
    if(entry==peers.end())return eChatIDNotFound;
    auto &peer=*entry->second;
    const CString name=normalizedChatOption(key);
    if(name=="group"){peer.group=value.str();return eOK;}
    if(name=="server" || name=="username" || name=="version" || name=="address")
        return ePluginCannotSetOption;
    const auto field=booleanOption(name);
    if(!field && name!="user")return eUnknownOption;
    const CString input=normalizedChatOption(value);
    long number=0;
    if(field && input=="y")number=1;
    else if(!field || input!="n"){
        char *end=nullptr;
        errno=0;
        number=strtol(input,&end,10);
        if(input.IsEmpty() || *end || errno==ERANGE || (field && number!=0 && number!=1))
            return eOptionOutOfRange;
    }
    if(field)peer.*field=number!=0;
    else peer.userOption=number;
    return eOK;
}

private:
