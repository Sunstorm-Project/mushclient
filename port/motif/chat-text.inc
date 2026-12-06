long changeName(CString name) override {
    using namespace mushworld;
    name.TrimLeft();
    name.TrimRight();
    if(name.IsEmpty() || name.str().find_first_of("\r\n\t")!=string::npos)return eBadParameter;
    const CString previous=doc.m_strOurChatName.IsEmpty()?CString("<no name>"):doc.m_strOurChatName;
    doc.ChatNote(mushchat::eChatNameChange,
        mushworld::TFormat("Your chat name changed from %s to %s",(LPCTSTR)previous,(LPCTSTR)name));
    if(doc.m_strOurChatName!=name){
        doc.m_strOurChatName=name;
        doc.SetModifiedFlag();
    }
    broadcastFrame(mushchat::CHAT_NAME_CHANGE,name,"",false);
    return eOK;
}

int broadcastFrame(int code,const CString &line,const CString &group,bool skipIgnored) {
    int count=0;
    for(const auto &entry:sessionRows()){
        const auto found=peers.find(entry.id);
        if(found==peers.end() || found->second->phase!=Phase::open)continue;
        const auto peer=found->second;
        if((skipIgnored && peer->ignore) ||
           (!group.IsEmpty() && group.CompareNoCase(peer->group.c_str())!=0))continue;
        if(group.IsEmpty())++peer->outgoingEverybody;
        else ++peer->outgoingGroup;
        if(message(entry.id,code,line)==mushworld::eOK)++count;
    }
    return count;
}

long broadcast(const CString &group,const CString &text,bool emote) override {
    using namespace mushchat;
    using namespace mushworld;
    const string name=localName();
    CString line;
    if(group.IsEmpty()){
        line=emote
            ? mushworld::CFormat("\n\x1b[1m\x1b[36m%s %s\x1b[31m\n",name.c_str(),(LPCTSTR)text)
            : mushworld::TFormat("\n%s chats to everybody, '\x1b[1m\x1b[36m%s\x1b[31m'\n",name.c_str(),(LPCTSTR)text);
    }else{
        line=emote
            ? mushworld::TFormat("%-15s\nTo the group, \x1b[1m\x1b[36m%s %s\x1b[31m\n",(LPCTSTR)group,name.c_str(),(LPCTSTR)text)
            : mushworld::TFormat("%-15s\n%s chats to the group, '\x1b[1m\x1b[36m%s\x1b[31m'\n",(LPCTSTR)group,name.c_str(),(LPCTSTR)text);
    }
    const bool all=group.IsEmpty();
    const CString destination=all?CString("everybody"):mushworld::TFormat("the group %s",(LPCTSTR)group);
    const short note=all?eChatOutgoingEverybody:eChatOutgoingGroup;
    if(!broadcastFrame(all?CHAT_TEXT_EVERYBODY:CHAT_TEXT_GROUP,line,group,true)){
        doc.ChatNote(note,all?CString("No (relevant) chat connections."):
            mushworld::TFormat("No chat connections in the group %s.",(LPCTSTR)group));
        return eNoChatConnections;
    }
    doc.ChatNote(note,emote
        ? mushworld::TFormat("You emote to %s: \x1b[1m\x1b[36m%s %s\x1b[31m",(LPCTSTR)destination,name.c_str(),(LPCTSTR)text)
        : mushworld::TFormat("You chat to %s, '\x1b[1m\x1b[36m%s\x1b[31m'",(LPCTSTR)destination,(LPCTSTR)text));
    return eOK;
}

std::shared_ptr<Peer> connectedChat(long id) {
    const auto found=peers.find(id);
    if(found!=peers.end() && found->second->phase==Phase::open)return found->second;
    if(id)doc.ChatNote(mushchat::eChatOutgoingPersonal,mushworld::TFormat("Chat ID %ld is not connected.",id));
    return {};
}

long tell(long id,const CString &text,bool emote) override {
    using namespace mushworld;
    const auto peer=connectedChat(id);
    if(!peer)return eChatIDNotFound;
    const string name=localName();
    const CString line=emote
        ? mushworld::CFormat("\nTo you, \x1b[1m\x1b[36m%s %s\x1b[31m\n",name.c_str(),(LPCTSTR)text)
        : mushworld::TFormat("\n%s chats to you, '\x1b[1m\x1b[36m%s\x1b[31m'\n",name.c_str(),(LPCTSTR)text);
    ++peer->outgoingPersonal;
    const long result=message(id,mushchat::CHAT_TEXT_PERSONAL,line);
    if(result==eOK)
        doc.ChatNote(mushchat::eChatOutgoingPersonal,emote
            ? mushworld::TFormat("You emote to %s: \x1b[1m\x1b[36m%s %s\x1b[31m",peer->remoteName.c_str(),name.c_str(),(LPCTSTR)text)
            : mushworld::TFormat("You chat to %s, '\x1b[1m\x1b[36m%s\x1b[31m'",peer->remoteName.c_str(),(LPCTSTR)text));
    return result;
}

long tellNamed(const CString &name,const CString &text,bool emote) override {
    using namespace mushworld;
    if(name.IsEmpty())return eBadParameter;
    int matches=0;
    for(const auto &entry:sessionRows())
        if(entry.open && name.CompareNoCase(entry.name.c_str())==0 && tell(entry.id,text,emote)==eOK)
            ++matches;
    if(!matches){
        doc.ChatNote(mushchat::eChatOutgoingPersonal,mushworld::TFormat("%s is not connected.",(LPCTSTR)name));
        return eChatPersonNotFound;
    }
    if(matches>1)doc.ChatNote(mushchat::eChatOutgoingPersonal,mushworld::TFormat("%i matches.",matches));
    return eOK;
}

long paste(long id,bool all) override {
    using namespace mushchat;
    using namespace mushworld;
    const auto peer=all?std::shared_ptr<Peer>{}:connectedChat(id);
    if(!all && !peer)return eChatIDNotFound;
    CString text;
    if(!doc.GetClipboardContents(text,doc.m_bUTF_8))return eClipboardEmpty;
    const string name=localName();
    const CString line=mushworld::TFormat("\n%s pastes to %s: \n\n\x1b[1m\x1b[36m%s\x1b[31m\n",
        name.c_str(),all?"everybody":"you",(LPCTSTR)text);
    if(all){
        if(!broadcastFrame(CHAT_TEXT_EVERYBODY,line,"",true)){
            doc.ChatNote(eChatOutgoingEverybody,"No (relevant) chat connections.");
            return eNoChatConnections;
        }
    }else{
        const long result=message(id,CHAT_TEXT_PERSONAL,line);
        if(result!=eOK)return result;
    }
    doc.ChatNote(all?eChatOutgoingEverybody:eChatOutgoingPersonal,
        mushworld::TFormat("You paste to %s: \n\n\x1b[1m\x1b[36m%s\x1b[31m",
                all?"everybody":peer->remoteName.c_str(),(LPCTSTR)text));
    return eOK;
}

mushworld::NativeStringVariant info(long id,short type) override {
    using namespace mushworld;
    NativeStringVariant value;
    const auto found=peers.find(id);
    if(found==peers.end() || found->second->phase!=Phase::open)return value;
    const auto &peer=*found->second;
    sockaddr_in endpoint{};
    socklen_t length=sizeof endpoint;
    if(type==6 || type==7)getpeername(peer.fd,reinterpret_cast<sockaddr*>(&endpoint),&length);
    const auto &transfer=peer.transfer;
    const long total=transfer?transfer->total:0;
    const long block=fileBlockSize(peer);
    switch(type){
    case 1: doc.SetUpVariantString(value,peer.server.c_str());break;
    case 2: doc.SetUpVariantString(value,peer.remoteName.c_str());break;
    case 3: doc.SetUpVariantString(value,peer.group.c_str());break;
    case 4: doc.SetUpVariantString(value,peer.version.c_str());break;
    case 5: doc.SetUpVariantString(value,peer.address.c_str());break;
    case 6: doc.SetUpVariantString(value,inet_ntoa(endpoint.sin_addr));break;
    case 7: doc.SetUpVariantLong(value,ntohs(endpoint.sin_port));break;
    case 8: doc.SetUpVariantLong(value,peer.remotePort);break;
    case 9: doc.SetUpVariantLong(value,4);break; // eChatConnected in the original API
    case 10: doc.SetUpVariantLong(value,peer.zchat?mushchat::eChatZMud:mushchat::eChatMudMaster);break;
    case 11: doc.SetUpVariantLong(value,peer.id);break;
    case 12: doc.SetUpVariantBool(value,peer.incoming);break;
    case 13:case 14:case 15:case 16: doc.SetUpVariantBool(value,false);break;
    case 17: doc.SetUpVariantBool(value,peer.privatePeer);break;
    case 18: doc.SetUpVariantBool(value,peer.allowFiles);break;
    case 19: doc.SetUpVariantBool(value,peer.ignore);break;
    case 20: doc.SetUpVariantDouble(value,peer.lastPing);break;
    case 21: if(peer.started)doc.SetUpVariantDate(value,CTime(peer.started));break;
    case 22: if(peer.lastIn)doc.SetUpVariantDate(value,CTime(peer.lastIn));break;
    case 23: if(peer.lastOut)doc.SetUpVariantDate(value,CTime(peer.lastOut));break;
    case 24: if(transfer)doc.SetUpVariantDate(value,CTime(transfer->started));break;
    case 25: doc.SetUpVariantBool(value,bool(transfer));break;
    case 26: doc.SetUpVariantBool(value,transfer && transfer->sending);break;
    case 27: doc.SetUpVariantString(value,transfer?transfer->path.substr(transfer->path.find_last_of('/')+1).c_str():"");break;
    case 28: doc.SetUpVariantString(value,transfer?transfer->path.c_str():"");break;
    case 29: doc.SetUpVariantLong(value,total);break;
    case 30: doc.SetUpVariantLong(value,total/block+(total%block!=0));break;
    case 31: doc.SetUpVariantLong(value,transfer?(total-transfer->remaining)/block:0);break;
    case 32: doc.SetUpVariantLong(value,block);break;
    case 33: doc.SetUpVariantLong(value,peer.incomingPersonal);break;
    case 34: doc.SetUpVariantLong(value,peer.incomingEverybody);break;
    case 35: doc.SetUpVariantLong(value,peer.incomingGroup);break;
    case 36: doc.SetUpVariantLong(value,peer.outgoingPersonal);break;
    case 37: doc.SetUpVariantLong(value,peer.outgoingEverybody);break;
    case 38: doc.SetUpVariantLong(value,peer.outgoingGroup);break;
    case 39: doc.SetUpVariantLong(value,peer.messages);break;
    case 40: doc.SetUpVariantLong(value,peer.fileBytesIn);break;
    case 41: doc.SetUpVariantLong(value,peer.fileBytesOut);break;
    case 42: doc.SetUpVariantLong(value,peer.stamp);break;
    case 43: doc.SetUpVariantString(value,peer.email.c_str());break;
    case 44: doc.SetUpVariantString(value,peer.pgp.c_str());break;
    case 45: doc.SetUpVariantShort(value,peer.remoteStatus);break;
    case 46: doc.SetUpVariantLong(value,peer.userOption);break;
    }
    return value;
}
