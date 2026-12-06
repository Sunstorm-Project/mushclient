// TCP and Xt boundary for the original MUSHclient chat wire formats.
#include "../core/chat_wire.h"
#include "../../version.h"

class ChatSessions : public mushworld::WorldOptions::ChatBoundary {
    enum class Phase { connecting, request, confirmation, open };
    struct FileTransfer {
        int fd;
        bool sending;
        const long total;
        long remaining;
        const std::time_t started=std::time(nullptr);
        string path,temporary;
        std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> hash{EVP_MD_CTX_new(),EVP_MD_CTX_free};
        FileTransfer(int fd,bool sending,long remaining,const string &path):
            fd(fd),sending(sending),total(remaining),remaining(remaining),path(path){}
        ~FileTransfer(){
            if(fd>=0)close(fd);
            if(!temporary.empty())unlink(temporary.c_str());
        }
        bool init(){return hash && EVP_DigestInit_ex(hash.get(),EVP_sha1(),nullptr)==1;}
    };
    struct Peer {
        ChatSessions &owner;
        long id;
        int fd;
        Phase phase;
        std::optional<mushchat::Wire> wire;
        bool zchat=false,allowFiles=false,privatePeer=false,ignore=false,served=false,incoming=false;
        std::chrono::steady_clock::time_point discoveryUntil{};
        long userOption=0;
        long incomingPersonal=0,incomingEverybody=0,incomingGroup=0;
        long outgoingPersonal=0,outgoingEverybody=0,outgoingGroup=0;
        long messages=0,fileBytesIn=0,fileBytesOut=0;
        double lastPing=0;
        std::time_t started=0,lastIn=0,lastOut=0;
        std::uint32_t stamp=0;
        short remoteStatus=0;
        string email,pgp;
        unsigned remotePort=0;
        string address,server,group;
        std::chrono::steady_clock::time_point pingStarted{};
        std::shared_ptr<FileTransfer> transfer;
        XtInputId reader=0,writer=0;
        XtIntervalId timeout=0,requestQuiet=0;
        string hello,output,remoteName,localAddress,version;
        size_t sent=0;
        Peer(ChatSessions &owner,long id,int fd,Phase phase):owner(owner),id(id),fd(fd),phase(phase){}
    };
    XtAppContext context;
    mushworld::WorldOptions &doc;
    int listener=-1;
    unsigned listenPort=0;
    XtInputId listenerWatch=0;
    std::map<long,std::shared_ptr<Peer>> peers;

    static bool setup(int fd){
        return fcntl(fd,F_SETFD,FD_CLOEXEC)==0 && fcntl(fd,F_SETFL,O_NONBLOCK)==0;
    }

    string localName() const {
        const string name=doc.m_strOurChatName.IsEmpty()?doc.m_name.str():doc.m_strOurChatName.str();
        return name.empty() || name.find_first_of("\r\n\t")!=string::npos?"Name-not-set":name;
    }

    void say(const string &text){
        doc.ChatNote(mushchat::eChatConnection,text.c_str());
    }

    void closePeer(Peer &peer,bool announce=true){
        if(peer.fd<0)return;
        if(peer.reader)XtRemoveInput(peer.reader);
        if(peer.writer)XtRemoveInput(peer.writer);
        if(peer.timeout)XtRemoveTimeOut(peer.timeout);
        if(peer.requestQuiet)XtRemoveTimeOut(peer.requestQuiet);
        close(peer.fd);
        peer.fd=-1;
        peer.transfer.reset();
        peers.erase(peer.id);
        if(announce && peer.phase==Phase::open)
            doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_CHAT_USERDISCONNECT,
                peer.id,peer.remoteName,false,false);
    }

    void watchWrite(Peer &peer){
        if(!peer.writer && peer.fd>=0)
            peer.writer=XtAppAddInput(context,peer.fd,reinterpret_cast<XtPointer>(XtInputWriteMask),
                [](XtPointer data,int *,XtInputId *){
                    auto &entry=*static_cast<Peer*>(data);
                    auto active=entry.owner.peers.at(entry.id);
                    entry.owner.write(*active);
                },&peer);
    }

    void flush(Peer &peer){
        if(peer.fd<0)return;
        while(peer.sent<peer.output.size()){
            const auto result=send(peer.fd,peer.output.data()+peer.sent,peer.output.size()-peer.sent,0);
            if(result>0){peer.sent+=result;continue;}
            if(result<0 && errno==EINTR)continue;
            if(result<0 && (errno==EAGAIN || errno==EWOULDBLOCK)){watchWrite(peer);return;}
            closePeer(peer);
            return;
        }
        peer.output.clear();
        peer.sent=0;
        if(peer.writer){XtRemoveInput(peer.writer);peer.writer=0;}
    }

    void queue(Peer &peer,const CString &text){
        if(peer.fd<0)return;
        if(peer.sent){peer.output.erase(0,peer.sent);peer.sent=0;}
        if(text.str().size()>1024*1024-peer.output.size()){closePeer(peer);return;}
        peer.output+=text.str();
        flush(peer);
    }

    void connected(Peer &peer){
        sockaddr_in local{};
        socklen_t length=sizeof local;
        if(getsockname(peer.fd,reinterpret_cast<sockaddr*>(&local),&length)<0){closePeer(peer);return;}
        peer.phase=Phase::confirmation;
        peer.localAddress=inet_ntoa(local.sin_addr);
        queue(peer,peer.zchat
            ? mushworld::CFormat("ZCHAT:%s\t\n%s%05u",localName().c_str(),peer.localAddress.c_str(),listenPort)
            : mushworld::CFormat("CHAT:%s\n%s%-5u",localName().c_str(),peer.localAddress.c_str(),listenPort));
    }

    void write(Peer &peer){
        if(peer.phase==Phase::connecting){
            int result=0;
            socklen_t length=sizeof result;
            if(getsockopt(peer.fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&result),&length)<0 || result){
                say("Chat connection failed.");
                closePeer(peer);
                return;
            }
            connected(peer);
        }else flush(peer);
    }

    void watchRead(Peer &peer){
        peer.reader=XtAppAddInput(context,peer.fd,reinterpret_cast<XtPointer>(XtInputReadMask),
            [](XtPointer data,int *,XtInputId *){
                auto &entry=*static_cast<Peer*>(data);
                auto active=entry.owner.peers.at(entry.id);
                entry.owner.read(*active);
            },&peer);
    }

    std::shared_ptr<Peer> add(int fd,Phase phase,bool zchat=false){
        long id=App.GetUniqueNumber();
        if(!id)id=App.GetUniqueNumber(); // The Lua lookup API reserves zero for no peer.
        auto peer=std::make_shared<Peer>(*this,id,fd,phase);
        peer->zchat=zchat;
        peer->served=peer->incoming=phase==Phase::request;
        peers.emplace(id,peer);
        watchRead(*peer);
        peer->timeout=XtAppAddTimeOut(context,30000,[](XtPointer data,XtIntervalId*){
            auto &entry=*static_cast<Peer*>(data);
            auto active=entry.owner.peers.at(entry.id);
            entry.timeout=0;
            entry.owner.closePeer(*active);
        },peer.get());
        return peer;
    }

    void sendFrame(Peer &peer,int code,const CString &text){
        if(peer.fd<0 || peer.phase!=Phase::open)return;
        if(!doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_CHAT_MESSAGE_OUT,
            peer.id,code,text.str(),false,true) || peer.fd<0)return;
        const CString frame=peer.wire->encode(code,text);
        peer.lastOut=std::time(nullptr);
        queue(peer,frame);
    }

    void open(Peer &peer){
        using namespace mushchat;
        peer.phase=Phase::open;
        peer.started=std::time(nullptr);
        XtRemoveTimeOut(peer.timeout);
        peer.timeout=0;
        const auto stamp=static_cast<std::uint32_t>(std::time(nullptr))^peer.id;
        peer.wire.emplace(peer.zchat?eChatZMud:eChatMudMaster,stamp);
        sendFrame(peer,CHAT_VERSION,"MUSHclient v" VERSION_STRING);
        if(peer.zchat){
            sendFrame(peer,CHAT_STATUS,CString(char(1)));
            sendFrame(peer,CHAT_STAMP,peer.wire->MakeStamp(stamp));
        }
        if(peer.fd>=0)
            doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_CHAT_NEWUSER,
                peer.id,peer.remoteName,false,false);
    }

    void negotiate(Peer &peer){
        const auto newline=peer.hello.find('\n');
        if(peer.phase==Phase::confirmation){
            if(peer.hello.compare(0,2,"NO")==0){say("Peer rejected the chat call.");closePeer(peer);return;}
            if(newline==string::npos)return;
            if(peer.hello.compare(0,4,"YES:")!=0 || newline<=4){closePeer(peer);return;}
            peer.remoteName=peer.hello.substr(4,newline-4);
            peer.hello.erase(0,newline+1);
            open(peer);
            return;
        }
        if(newline==string::npos)return;
        const bool zchat=peer.hello.compare(0,6,"ZCHAT:")==0;
        if(!zchat && peer.hello.compare(0,5,"CHAT:")!=0){closePeer(peer);return;}
        const auto prefix=zchat?6U:5U;
        if(newline<=prefix){closePeer(peer);return;}
        // The original request ends with an IPv4 address and a five-byte port.
        const auto nextLine=peer.hello.find('\n',newline+1);
        const string endpoint=peer.hello.substr(newline+1,nextLine==string::npos?string::npos:nextLine-newline-1);
        if(endpoint.size()<12)return;
        const string ip=endpoint.substr(0,endpoint.size()-5);
        const string port=endpoint.substr(endpoint.size()-5);
        constexpr auto invalid=static_cast<decltype(in_addr{}.s_addr)>(-1);
        if(inet_addr(ip.c_str())==invalid || std::strspn(port.c_str(),"0123456789 ")!=port.size())return;
        peer.zchat=zchat;
        peer.address=ip;
        const long advertised=strtol(port.c_str(),nullptr,10);
        peer.remotePort=advertised>=1 && advertised<=65535?advertised:0;
        peer.remoteName=peer.hello.substr(prefix,newline-prefix);
        peer.remoteName.resize(std::min(peer.remoteName.size(),peer.remoteName.find('\t')));
        peer.hello.clear();
        sockaddr_in source{};
        socklen_t length=sizeof source;
        if(getpeername(peer.fd,reinterpret_cast<sockaddr*>(&source),&length)<0){closePeer(peer);return;}
        const string actual=inet_ntoa(source.sin_addr);
        const string offer=actual+","+peer.remoteName;
        // The confirmation dialog pumps Xt events. Keep this socket out of
        // that nested loop until we have accepted or refused its request.
        XtRemoveInput(peer.reader);
        peer.reader=0;
        if(!doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_CHAT_ACCEPT,offer.c_str(),true) ||
           peer.fd<0 || (doc.m_bValidateIncomingCalls && confirm && !confirm(peer.remoteName,actual))){
            if(peer.fd>=0){queue(peer,"NO");closePeer(peer);}
            return;
        }
        if(peer.fd<0)return;
        queue(peer,mushworld::CFormat("YES:%s\n",localName().c_str()));
        if(peer.fd>=0){watchRead(peer);open(peer);}
    }

    #include "chat-transfer.inc"
    #include "chat-discovery.inc"

    void dispatch(Peer &peer,mushchat::Frame frame){
        using namespace mushchat;
        if(!doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_CHAT_MESSAGE,
            peer.id,frame.command,frame.text.str(),false,true) || peer.fd<0)return;
        peer.lastIn=std::time(nullptr);
        switch(frame.command){
        case CHAT_NAME_CHANGE:peer.remoteName=frame.text.str();break;
        case CHAT_VERSION:peer.version=frame.text.str();break;
        case CHAT_STATUS:
            if(!frame.text.IsEmpty())peer.remoteStatus=static_cast<unsigned char>(frame.text[0]);
            break;
        case CHAT_EMAIL_ADDRESS:peer.email=frame.text.str();break;
        case CHAT_PGP_KEY:peer.pgp=frame.text.str();break;
        case CHAT_STAMP:
            if(frame.text.GetLength()>=4)peer.stamp=peer.wire->GetStamp(frame.text);
            break;
        case CHAT_PING_REQUEST:sendFrame(peer,CHAT_PING_RESPONSE,frame.text);break;
        case CHAT_PING_RESPONSE:pingResult(peer,frame.text);break;
        case CHAT_PEEK_CONNECTIONS:queryPeers(peer,true);break;
        case CHAT_REQUEST_CONNECTIONS:queryPeers(peer,false);break;
        case CHAT_PEEK_LIST:receivePeerList(peer,frame.text,true);break;
        case CHAT_CONNECTION_LIST:receivePeerList(peer,frame.text,false);break;
        case CHAT_TEXT_EVERYBODY:case CHAT_TEXT_PERSONAL:case CHAT_TEXT_GROUP:{
            if(peer.ignore)break;
            peer.wire->GetStamp(frame.text);
            if(frame.command==CHAT_TEXT_PERSONAL)++peer.incomingPersonal;
            else if(frame.command==CHAT_TEXT_GROUP)++peer.incomingGroup;
            else ++peer.incomingEverybody;
            const short note=frame.command==CHAT_TEXT_PERSONAL?eChatIncomingPersonal:
                frame.command==CHAT_TEXT_GROUP?eChatIncomingGroup:eChatIncomingEverybody;
            if(frame.command==CHAT_TEXT_GROUP){
                if(frame.text.GetLength()<=15)break;
                frame.text=frame.text.Mid(15);
            }
            doc.ChatNote(note,frame.text);
            break;
        }
        case CHAT_MESSAGE:if(!peer.ignore){++peer.messages;doc.ChatNote(eChatMessage,frame.text);}break;
        case CHAT_FILE_START:receiveOffer(peer,frame.text);break;
        case CHAT_FILE_BLOCK_REQUEST:sendFileBlock(peer);break;
        case CHAT_FILE_BLOCK:receiveFileBlock(peer,frame.text);break;
        case CHAT_FILE_DENY:doc.ChatNote(eChatFile,frame.text);peer.transfer.reset();break;
        case CHAT_FILE_CANCEL:peer.transfer.reset();break;
        case CHAT_FILE_END:
            if(peer.transfer && !peer.transfer->sending)cancelFile(peer,"The sender ended the file early.");
            break;
        }
    }

    void read(Peer &peer){
        char data[4096];
        const auto count=recv(peer.fd,data,sizeof data,0);
        if(count<0 && (errno==EINTR || errno==EAGAIN || errno==EWOULDBLOCK))return;
        if(count<=0){closePeer(peer);return;}
        try{
            if(peer.phase!=Phase::open){
                peer.hello.append(data,count);
                if(peer.hello.size()>8192){closePeer(peer);return;}
                if(peer.phase==Phase::request){
                    // Legacy callers omit a final delimiter after the port.
                    // Let split request bytes arrive before interpreting its tail.
                    if(peer.requestQuiet)XtRemoveTimeOut(peer.requestQuiet);
                    peer.requestQuiet=XtAppAddTimeOut(context,100,[](XtPointer data,XtIntervalId*){
                        auto &entry=*static_cast<Peer*>(data);
                        auto active=entry.owner.peers.at(entry.id);
                        entry.requestQuiet=0;
                        entry.owner.negotiate(*active);
                    },&peer);
                    return;
                }
                negotiate(peer);
                if(peer.fd<0 || peer.phase!=Phase::open)return;
                peer.wire->append(peer.hello.data(),peer.hello.size());
                peer.hello.clear();
            }else peer.wire->append(data,count);
            while(peer.fd>=0){
                auto message=peer.wire->next();
                if(!message)break;
                dispatch(peer,std::move(*message));
            }
        }catch(const std::exception &){closePeer(peer);}
    }

    void acceptOne(){
        const int fd=accept(listener,nullptr,nullptr);
        if(fd<0)return;
        if(!setup(fd)){close(fd);return;}
        add(fd,Phase::request);
    }

public:
    std::function<bool(const string &,const string &)> confirm;
    std::function<string(const string &,const string &,long)> chooseReceiveFile;
    std::function<string()> chooseSendFile;

    ChatSessions(XtAppContext context,mushworld::WorldOptions &doc,
                 std::function<bool(const string &,const string &)> confirm):
        context(context),doc(doc),confirm(std::move(confirm)){}

    ~ChatSessions() override {
        closeListener();
        while(!peers.empty()){
            auto peer=peers.begin()->second;
            closePeer(*peer,false);
        }
    }

    long call(const CString &host,long port,bool zchat) override {
        using namespace mushworld;
        if(!port)port=DEFAULT_CHAT_PORT;
        if(port<1 || port>65535 || host.IsEmpty())return eBadParameter;
        const hostent *destination=gethostbyname(host);
        if(!destination || destination->h_addrtype!=AF_INET || !destination->h_addr_list[0])
            return eCannotLookupDomainName;
        sockaddr_in endpoint{};
        endpoint.sin_family=AF_INET;
        endpoint.sin_port=htons(port);
        memcpy(&endpoint.sin_addr,destination->h_addr_list[0],sizeof endpoint.sin_addr);
        const string ip=inet_ntoa(endpoint.sin_addr);
        for(const auto &entry:peers){
            if(entry.second->address==ip && entry.second->remotePort==unsigned(port))
                return eChatAlreadyConnected;
        }
        const int fd=socket(AF_INET,SOCK_STREAM,0);
        if(fd<0)return eCannotCreateChatSocket;
        if(!setup(fd)){close(fd);return eCannotCreateChatSocket;}
        const int result=connect(fd,reinterpret_cast<sockaddr*>(&endpoint),sizeof endpoint);
        if(result<0 && errno!=EINPROGRESS){close(fd);return eCannotCreateChatSocket;}
        auto peer=add(fd,Phase::connecting,zchat);
        peer->remoteName=host.str();
        peer->server=host.str();
        peer->address=ip;
        peer->remotePort=port;
        if(!result)connected(*peer);
        else watchWrite(*peer);
        return eOK;
    }

    long listen(long port) override {
        using namespace mushworld;
        if(listener>=0)return eChatAlreadyListening;
        if(!port)port=doc.m_IncomingChatPort?doc.m_IncomingChatPort:DEFAULT_CHAT_PORT;
        if(port<1 || port>65535)return eBadParameter;
        const int fd=socket(AF_INET,SOCK_STREAM,0);
        if(fd<0)return eCannotCreateChatSocket;
        int reuse=1;
        setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,reinterpret_cast<char*>(&reuse),sizeof reuse);
        sockaddr_in endpoint{};
        endpoint.sin_family=AF_INET;
        endpoint.sin_port=htons(port);
        endpoint.sin_addr.s_addr=htonl(INADDR_ANY);
        if(!setup(fd) || bind(fd,reinterpret_cast<sockaddr*>(&endpoint),sizeof endpoint)<0 || ::listen(fd,8)<0){
            close(fd);
            return eCannotCreateChatSocket;
        }
        listener=fd;
        listenPort=port;
        listenerWatch=XtAppAddInput(context,listener,reinterpret_cast<XtPointer>(XtInputReadMask),
            [](XtPointer data,int *,XtInputId *){static_cast<ChatSessions*>(data)->acceptOne();},this);
        if(!doc.m_bAcceptIncomingChatConnections || doc.m_IncomingChatPort!=port)doc.SetModifiedFlag();
        doc.m_bAcceptIncomingChatConnections=true;
        doc.m_IncomingChatPort=port;
        return eOK;
    }

    void closeListener(){
        if(listener<0)return;
        XtRemoveInput(listenerWatch);
        close(listener);
        listener=-1;
        listenPort=0;
    }

    void stopListening() override {
        closeListener();
        if(doc.m_bAcceptIncomingChatConnections){
            doc.m_bAcceptIncomingChatConnections=false;
            doc.SetModifiedFlag();
        }
    }

    unsigned listeningPort() const {return listenPort;}

    void allowFiles(long id,bool allow){
        auto entry=peers.find(id);
        if(entry!=peers.end())setOption(id,"can_send_files",allow?"1":"0");
    }

    bool allowsFiles(long id) const {
        auto entry=peers.find(id);
        return entry!=peers.end() && entry->second->allowFiles;
    }

    long sendFile(long id,const CString &path) override {
        using namespace mushworld;
        auto entry=peers.find(id);
        if(entry==peers.end() || entry->second->phase!=Phase::open)return eChatIDNotFound;
        const auto peer=entry->second;
        if(peer->transfer)return eAlreadyTransferringFile;
        const string target=path.IsEmpty() && chooseSendFile?chooseSendFile():path.str();
        if(peer->fd<0)return eChatIDNotFound;
        if(peer->transfer)return eAlreadyTransferringFile;
        if(target.empty())return eFileNotFound;
        const auto name=target.substr(target.find_last_of('/')+1);
        if(!validTransferName(name))return eBadParameter;
        const int fd=::open(target.c_str(),O_RDONLY|O_NONBLOCK);
        if(fd<0)return eFileNotFound;
        struct stat info{};
        if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || fstat(fd,&info)<0 ||
           !S_ISREG(info.st_mode) || info.st_size<=0 || info.st_size>LONG_MAX){
            close(fd);
            return eFileNotFound;
        }
        auto transfer=std::make_shared<FileTransfer>(fd,true,info.st_size,target);
        if(!transfer->init())return eFileNotFound;
        peer->transfer=transfer;
        sendFrame(*peer,mushchat::CHAT_FILE_START,
            mushworld::CFormat("%s,%ld",name.c_str(),transfer->remaining));
        return eOK;
    }

    long stopFile(long id) override {
        auto entry=peers.find(id);
        if(entry==peers.end())return mushworld::eChatIDNotFound;
        const auto peer=entry->second;
        if(!peer->transfer)return mushworld::eNotTransferringFile;
        cancelFile(*peer,"Chat file transfer cancelled.");
        return mushworld::eOK;
    }

    bool transferringFile(long id) const {
        auto entry=peers.find(id);
        return entry!=peers.end() && bool(entry->second->transfer);
    }

    void setName(const CString &name){changeName(name);}

    struct SessionRow {
        long id;
        string name;
        string version;
        bool zchat,open;
        bool operator==(const SessionRow &row) const {
            return id==row.id && name==row.name && version==row.version && zchat==row.zchat && open==row.open;
        }
    };

    std::vector<SessionRow> sessionRows() const {
        std::vector<SessionRow> rows;
        for(const auto &entry:peers){
            const auto &p=*entry.second;
            rows.push_back({p.id,p.remoteName,p.version,p.zchat,p.phase==Phase::open});
        }
        return rows;
    }

    #include "chat-text.inc"

    long disconnect(long id) override {
        auto entry=peers.find(id);
        if(entry==peers.end())return mushworld::eChatIDNotFound;
        auto peer=entry->second;
        closePeer(*peer);
        return mushworld::eOK;
    }

    long disconnectAll() override {
        std::vector<long> ids;
        for(const auto &entry:peers)ids.push_back(entry.first);
        long count=0;
        for(long id:ids)if(disconnect(id)==mushworld::eOK)++count;
        return count;
    }

    long message(long id,int code,const CString &text) override {
        auto entry=peers.find(id);
        if(entry==peers.end() || entry->second->phase!=Phase::open)return mushworld::eChatIDNotFound;
        auto peer=entry->second;
        try{sendFrame(*peer,code,text);}
        catch(const std::exception &){return mushworld::eBadParameter;}
        return mushworld::eOK;
    }

    long find(const CString &value) override {
        CString name=value;
        name.TrimLeft();name.TrimRight();
        if(name.IsEmpty())return 0;
        char *end=nullptr;
        const long id=strtol(name,&end,10);
        if(end && !*end && peers.count(id))return id;
        for(const auto &entry:peers)
            if(entry.second->phase==Phase::open && name.CompareNoCase(entry.second->remoteName.c_str())==0)
                return entry.first;
        return 0;
    }

    mushworld::NativeStringVariant list() override {
        mushworld::NativeValueArray array;
        std::vector<long> ids;
        for(const auto &entry:peers)
            if(entry.second->phase==Phase::open)ids.push_back(entry.first);
        if(!ids.empty()){
            array.CreateOneDim(mushworld::VT_VARIANT,ids.size());
            for(long index=0;index<static_cast<long>(ids.size());++index){
                mushworld::NativeStringVariant item;
                doc.SetUpVariantLong(item,ids[index]);
                array.PutElement(&index,&item);
            }
        }
        return array.Detach();
    }
};
