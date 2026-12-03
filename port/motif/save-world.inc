// File > Save World Details and Save World Details As.
bool saveWorld(const string &path){
    if(!world)return false;
    try{
        CString absolute=Make_Absolute_Path(path.c_str());
        string target=absolute.str();
        struct stat previous{};
        bool exists=lstat(target.c_str(),&previous)==0;
        if(!exists&&errno!=ENOENT)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        if(exists){
            char resolved[PATH_MAX];
            if(!realpath(target.c_str(),resolved)||stat(resolved,&previous)!=0)
                ThrowFileException("%s: %s",target.c_str(),strerror(errno));
            target=resolved;
            if(!S_ISREG(previous.st_mode))ThrowFileException("%s is not a regular file",target.c_str());
            if(access(target.c_str(),W_OK)!=0)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        }
        runWorldHandler(world->m_dispidWorldSave,world->m_strWorldSave,"world save","saving world");
        world->SendToAllPluginCallbacks("OnPluginWorldSave");
        mushworld::CArchive archive;
        world->Serialize_World_XML(archive);
        // A failed write or close must leave the previous world usable.
        string temporary=target.substr(0,target.rfind('/')+1)+".mushclient-XXXXXX";
        int fd=mkstemp(&temporary[0]);
        if(fd<0)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        struct PendingFile {
            int fd;
            const char *name;
            ~PendingFile(){if(fd>=0)::close(fd);if(name)unlink(name);}
        } pendingFile{fd,temporary.c_str()};
        const string &bytes=archive.str();
        for(size_t offset=0;offset<bytes.size();){
            ssize_t count=write(fd,bytes.data()+offset,bytes.size()-offset);
            if(count<0&&errno==EINTR)continue;
            if(count<=0)ThrowFileException("%s: %s",target.c_str(),strerror(count<0?errno:EIO));
            offset+=count;
        }
        if(exists&&fchmod(fd,previous.st_mode&0777)!=0)
            ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        if(fsync(fd)!=0)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        pendingFile.fd=-1;
        if(::close(fd)!=0||rename(temporary.c_str(),target.c_str())!=0)
            ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        pendingFile.name=nullptr;
        worldPath=absolute.str();
        world->m_nativePathName=absolute;
        world->m_bVariablesChanged=false;
        world->SetModifiedFlag(FALSE);
        refreshMenus();
        return true;
    }catch(CException *e){message(shell,e->what());e->Delete();}
    catch(const std::exception &e){message(shell,e.what());}
    return false;
}
void saveWorldDialog(){
    if(!world)return;
    Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("saveWorldAs"),NULL,0);
    XmString pattern=label("*.mcl");
    string suggested=worldPath;
    if(suggested.empty()){
        suggested=world->m_mush_name.str();
        suggested.erase(std::remove_if(suggested.begin(),suggested.end(),[](char c){
            return strchr("<>\"|?:#%;/\\",c)!=nullptr;
        }),suggested.end());
        if(suggested.empty())suggested="world";
        suggested+=".mcl";
    }
    XmString initial=label(Make_Absolute_Path(suggested.c_str()).str());
    XtVaSetValues(dialog,XmNpattern,pattern,XmNdirSpec,initial,XmNautoUnmanage,False,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(pattern);XmStringFree(initial);
    XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer p,XtPointer data){
        auto *client=static_cast<Client*>(p);
        auto *selection=static_cast<XmFileSelectionBoxCallbackStruct*>(data);
        char *value=nullptr;
        if(!XmStringGetLtoR(selection->value,XmFONTLIST_DEFAULT_TAG,&value))return;
        string name=value;XtFree(value);
        if(name.empty()||name.back()=='/')return;
        size_t slash=name.rfind('/');
        if(name.find('.',slash==string::npos?0:slash+1)==string::npos)name+=".mcl";
        struct stat existing{};
        if(lstat(name.c_str(),&existing)==0 &&
           !client->confirmQuestion(("Replace "+name+"?").c_str(),true))return;
        if(client->saveWorld(name))XtDestroyWidget(w);
    },this);
    XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);
    styleDialog(dialog,"Save World Details As");XtManageChild(dialog);
}
