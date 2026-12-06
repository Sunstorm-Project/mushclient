// The legacy receiver requests fixed blocks, including one extra request
// after the last block. The advertised byte count excludes final padding.
static unsigned fileBlockSize(const Peer &peer){return peer.zchat?1024:500;}

static bool validTransferName(const string &name){
    return !name.empty() && name!="." && name!=".." &&
        name.find_first_of("/\\,")==string::npos &&
        std::none_of(name.begin(),name.end(),[](unsigned char byte){return byte<32 || byte==127 || byte==255;});
}

void cancelFile(Peer &peer,const char *reason){
    peer.transfer.reset();
    sendFrame(peer,mushchat::CHAT_FILE_CANCEL,"");
    doc.ChatNote(mushchat::eChatFile,reason);
}

static CString fileChecksum(FileTransfer &transfer,const char *label){
    unsigned char digest[20];
    unsigned length=0;
    if(EVP_DigestFinal_ex(transfer.hash.get(),digest,&length)!=1 || length!=sizeof digest)return "";
    string text=label;
    for(unsigned index=0;index<sizeof digest;++index){
        if(index%4==0)text+=' ';
        char hex[3];
        snprintf(hex,sizeof hex,"%02X",unsigned(digest[index]));
        text+=hex;
    }
    return text.c_str();
}

void receiveOffer(Peer &peer,const CString &offer){
    using namespace mushchat;
    if(peer.transfer || !peer.allowFiles){
        sendFrame(peer,CHAT_FILE_DENY,"This chat session is not accepting a file.");
        return;
    }
    const string description=offer.str();
    const auto comma=description.find(',');
    if(comma==string::npos || !validTransferName(description.substr(0,comma))){
        sendFrame(peer,CHAT_FILE_DENY,"Expected a file name and size.");
        return;
    }
    const string name=description.substr(0,comma);
    const string sizeText=description.substr(comma+1);
    char *end=nullptr;
    errno=0;
    const long size=strtol(sizeText.c_str(),&end,10);
    if(errno || *end || size<=0 || sizeText.find_first_not_of("0123456789")!=string::npos){
        sendFrame(peer,CHAT_FILE_DENY,"Invalid file size.");
        return;
    }

    string path;
    if(doc.m_bAutoAllowFiles && !doc.m_strChatSaveDirectory.IsEmpty()){
        path=Make_Absolute_Path(doc.m_strChatSaveDirectory).str()+"/"+name;
    }else if(chooseReceiveFile){
        XtRemoveInput(peer.reader);
        peer.reader=0;
        path=chooseReceiveFile(peer.remoteName,name,size);
        if(peer.fd<0)return;
        watchRead(peer);
    }
    if(path.empty() || peer.transfer || !peer.allowFiles){
        sendFrame(peer,CHAT_FILE_DENY,"File declined.");
        return;
    }
    struct stat existing{};
    if(lstat(path.c_str(),&existing)==0 || errno!=ENOENT){
        sendFrame(peer,CHAT_FILE_DENY,"Cannot save to the selected file.");
        return;
    }
    string pattern=path+".part.XXXXXX";
    std::vector<char> temporary(pattern.begin(),pattern.end());
    temporary.push_back('\0');
    const int fd=mkstemp(temporary.data());
    if(fd<0){sendFrame(peer,CHAT_FILE_DENY,"Cannot open the destination file.");return;}
    auto transfer=std::make_shared<FileTransfer>(fd,false,size,path);
    transfer->temporary=temporary.data();
    if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || !transfer->init()){
        sendFrame(peer,CHAT_FILE_DENY,"Cannot prepare the destination file.");
        return;
    }
    peer.transfer=transfer;
    sendFrame(peer,CHAT_FILE_BLOCK_REQUEST,"");
}

void sendFileBlock(Peer &peer){
    using namespace mushchat;
    const auto transfer=peer.transfer;
    if(!transfer || !transfer->sending || !transfer->remaining)return;
    const unsigned block=fileBlockSize(peer);
    const size_t length=std::min<long>(transfer->remaining,block);
    std::array<char,1024> data{};
    size_t done=0;
    while(done<length){
        const auto count=::read(transfer->fd,data.data()+done,length-done);
        if(count>0){done+=count;continue;}
        if(count<0 && errno==EINTR)continue;
        cancelFile(peer,"Chat file transfer stopped after a read error.");
        return;
    }
    if(EVP_DigestUpdate(transfer->hash.get(),data.data(),length)!=1){
        cancelFile(peer,"Could not calculate the chat file checksum.");
        return;
    }
    transfer->remaining-=length;
    peer.fileBytesOut+=length;
    sendFrame(peer,CHAT_FILE_BLOCK,CString(data.data(),block));
    if(peer.transfer!=transfer || transfer->remaining)return;
    peer.transfer.reset();
    sendFrame(peer,CHAT_FILE_END,"");
    const CString checksum=fileChecksum(*transfer,"Sumcheck from sender was:");
    if(!checksum.IsEmpty())sendFrame(peer,CHAT_MESSAGE,checksum);
    doc.ChatNote(eChatFile,"Chat file sent.");
}

void receiveFileBlock(Peer &peer,const CString &data){
    using namespace mushchat;
    const auto transfer=peer.transfer;
    if(!transfer || transfer->sending || !transfer->remaining)return;
    const unsigned block=fileBlockSize(peer);
    const size_t length=std::min<long>(transfer->remaining,block);
    if(data.str().size()!=block){
        cancelFile(peer,"Chat file transfer stopped after an invalid block.");
        return;
    }
    size_t done=0;
    while(done<length){
        const auto count=::write(transfer->fd,data.str().data()+done,length-done);
        if(count>0){done+=count;continue;}
        if(count<0 && errno==EINTR)continue;
        cancelFile(peer,"Chat file transfer stopped after a write error.");
        return;
    }
    if(EVP_DigestUpdate(transfer->hash.get(),data.str().data(),length)!=1){
        cancelFile(peer,"Could not calculate the chat file checksum.");
        return;
    }
    transfer->remaining-=length;
    peer.fileBytesIn+=length;
    if(!transfer->remaining){
        const int closed=close(transfer->fd);
        transfer->fd=-1;
        // Publish atomically without replacing an existing file or symlink.
        if(closed!=0 || link(transfer->temporary.c_str(),transfer->path.c_str())!=0){
            cancelFile(peer,"Could not save the received chat file.");
            return;
        }
        peer.transfer.reset();
    }
    sendFrame(peer,CHAT_FILE_BLOCK_REQUEST,"");
    if(!transfer->remaining){
        const CString checksum=fileChecksum(*transfer,"Sumcheck as received was:");
        if(!checksum.IsEmpty())sendFrame(peer,CHAT_MESSAGE,checksum);
        doc.ChatNote(eChatFile,"Chat file received.");
    }
}
