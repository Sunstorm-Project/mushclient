void resolveSaveTarget(string &target,bool &exists,struct stat &previous){
    exists=lstat(target.c_str(),&previous)==0;
    if(!exists&&errno!=ENOENT)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
    if(exists){
        char resolved[PATH_MAX];
        if(!realpath(target.c_str(),resolved)||stat(resolved,&previous)!=0)
            ThrowFileException("%s: %s",target.c_str(),strerror(errno));
        target=resolved;
        if(!S_ISREG(previous.st_mode))ThrowFileException("%s is not a regular file",target.c_str());
        if(access(target.c_str(),W_OK)!=0)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
    }
}
void writeArchive(const string &target,const string &bytes,bool exists,const struct stat &previous){
    // A failed write or close must leave the previous world usable.
    string temporary=target.substr(0,target.rfind('/')+1)+".mushclient-XXXXXX";
    int fd=mkstemp(&temporary[0]);
    if(fd<0)ThrowFileException("%s: %s",target.c_str(),strerror(errno));
    struct PendingFile {
        int fd;
        const char *name;
        ~PendingFile(){if(fd>=0)::close(fd);if(name)unlink(name);}
    } pendingFile{fd,temporary.c_str()};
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
}
bool worldSaveInProgress=false,scriptSavePickerOpen=false;
struct SaveInProgress {
    bool &flag;
    explicit SaveInProgress(bool &flag):flag(flag){flag=true;}
    ~SaveInProgress(){flag=false;}
};

// File > Save World Details and Save World Details As.
bool saveWorld(const string &path,bool adoptPath=true){
    if(!world || worldSaveInProgress)return false;
    SaveInProgress saving(worldSaveInProgress);
    const auto instance=notepadWorldInstance;
    try{
        CString absolute=Make_Absolute_Path(path.c_str());
        string target=absolute.str();
        struct stat previous{};bool exists=false;
        resolveSaveTarget(target,exists,previous);
        runWorldHandler(world->m_dispidWorldSave,world->m_strWorldSave,"world save","saving world");
        if(!world || notepadWorldInstance!=instance)return false;
        world->SendToAllPluginCallbacks("OnPluginWorldSave");
        if(!world || notepadWorldInstance!=instance)return false;
        mushworld::CArchive archive;
        world->Serialize_World_XML(archive);
        writeArchive(target,archive.str(),exists,previous);
        if(adoptPath){
            worldPath=absolute.str();
            world->m_nativePathName=absolute;
            rememberRecentWorld(target);
        }
        world->m_bVariablesChanged=false;
        world->SetModifiedFlag(FALSE);
        refreshMenus();
        return true;
    }catch(CException *e){message(shell,e->what());e->Delete();}
    catch(const std::exception &e){message(shell,e.what());}
    return false;
}
void saveSelectionDialog(){
    if(!selectedOutputRange())return;
    Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("saveSelection"),NULL,0);
    struct Request {Client *client;string text;};
    auto *request=new Request{this,selectedOutputText()};
    XmString pattern=label("*.txt");
    XmString initial=label(Make_Absolute_Path("selection.txt").str());
    XtVaSetValues(dialog,XmNpattern,pattern,XmNdirSpec,initial,
        XmNautoUnmanage,False,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(pattern);
    XmStringFree(initial);
    XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer data,XtPointer call){
        auto *request=static_cast<Request*>(data);
        auto *selection=static_cast<XmFileSelectionBoxCallbackStruct*>(call);
        char *path=nullptr;
        if(!XmStringGetLtoR(selection->value,XmFONTLIST_DEFAULT_TAG,&path))return;
        string name=path;
        XtFree(path);
        if(name.empty() || name.back()=='/')return;
        const auto slash=name.rfind('/');
        if(name.find('.',slash==string::npos?0:slash+1)==string::npos)name+=".txt";
        try{
            name=Make_Absolute_Path(name.c_str()).str();
            struct stat previous{};
            bool exists=false;
            request->client->resolveSaveTarget(name,exists,previous);
            if(exists && !request->client->confirmQuestion(("Replace "+name+"?").c_str(),true))return;
            request->client->writeArchive(name,request->text,exists,previous);
            XtDestroyWidget(w);
        }catch(CException *error){message(w,error->what());error->Delete();}
        catch(const std::exception &error){message(w,error.what());}
    },request);
    XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},nullptr);
    XtAddCallback(dialog,XmNdestroyCallback,[](Widget,XtPointer data,XtPointer){delete static_cast<Request*>(data);},request);
    styleDialog(dialog,"Save Selection");
    XtManageChild(dialog);
}
void saveWorldDialog(std::function<void(bool)> completion={},bool adoptPath=true){
    if(!world){if(completion)completion(false);return;}
    Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("saveWorldAs"),NULL,0);
    struct SaveRequest {Client *client;std::function<void(bool)> done;bool adoptPath;std::uint64_t instance;};
    auto *request=new SaveRequest{this,std::move(completion),adoptPath,notepadWorldInstance};
    string suggested=world->m_nativePathName.str();
    if(suggested.empty()){
        suggested=world->m_mush_name.str();
        suggested.erase(std::remove_if(suggested.begin(),suggested.end(),[](char c){
            return strchr("<>\"|?:#%;/\\",c)!=nullptr;
        }),suggested.end());
        if(suggested.empty())suggested="world";
        suggested=browsingDirectory(App.m_strDefaultWorldFileDirectory).str()+suggested+".mcl";
    }
    configureWorldPicker(dialog,ExtractDirectory(suggested.c_str()));
    XmString initial=label(suggested);
    XtVaSetValues(dialog,XmNdirSpec,initial,XmNautoUnmanage,False,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(initial);
    XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer p,XtPointer data){
        auto *request=static_cast<SaveRequest*>(p);
        auto *client=request->client;
        if(!client->world || client->notepadWorldInstance!=request->instance){XtDestroyWidget(w);return;}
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
        if(client->saveWorld(name,request->adoptPath)){
            auto done=std::move(request->done);
            XtDestroyWidget(w);
            if(done)done(true);
        }
    },request);
    XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);
    XtAddCallback(dialog,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){
        std::unique_ptr<SaveRequest> request(static_cast<SaveRequest*>(p));
        if(request->done)request->done(false);
    },request);
    XtVaSetValues(XtParent(dialog),XmNdeleteResponse,XmDESTROY,NULL);
    styleDialog(dialog,"Save World Details As");XtManageChild(dialog);
}

bool saveWorldFromScript(LPCTSTR name,bool copy){
    if(!world || worldSaveInProgress || scriptSavePickerOpen)return false;
    const string path=*name?name:worldPath;
    if(!path.empty())return saveWorld(path,!copy);
    SaveInProgress picking(scriptSavePickerOpen);
    std::optional<bool> result;
    saveWorldDialog([&](bool saved){result=saved;},!copy);
    while(!result)XtAppProcessEvent(context,XtIMAll);
    return *result;
}

void closeWindow(){
    if(sendingFromAdditionalView() || hasModalTool() || windowClosePending || (windows && (windows->exitPending || windows->closingNotepads)))return;
    windowClosePending=true;
    requestWorldClose([this](bool proceed){
        if(proceed && confirmAllNotepadsClose())running=false;
        windowClosePending=false;
    });
}

void requestWorldClose(std::function<void(bool)> finish){
    if(closePending){finish(false);return;}
    if(!world){finish(true);return;}
    closePending=true;
    auto complete=[this,finish](bool proceed){
        closePending=false;
        finish(proceed);
    };
    if(world->m_pSocket && world->m_iConnectPhase==mushworld::eConnectConnectedToMud &&
       App.m_bConfirmBeforeClosingWorld &&
       !confirmQuestion(("This will end your "+world->m_mush_name.str()+" session.").c_str())){
        complete(false);return;
    }
    auto save=[this,complete]{
        if(worldPath.empty())saveWorldDialog(complete);
        else complete(saveWorld(worldPath));
    };
    if(world->modified && world->m_bSaveWorldAutomatically){save();return;}
    bool variablesOnly=!world->modified && world->m_bVariablesChanged && App.m_bConfirmBeforeSavingVariables;
    if(!world->modified && !variablesOnly){complete(true);return;}
    string name=worldPath.empty()?world->m_mush_name.str():worldPath;
    if(name.empty())name="Untitled";
    string text=variablesOnly?"World internal variables (only) have changed.\n\n":"";
    Widget box=question(shell,text+"Save changes to "+name+"?",save,[complete]{complete(false);},true);
    XmString saveText=label("Save"),discardText=label("Discard");
    XtVaSetValues(box,XmNokLabelString,saveText,XmNhelpLabelString,discardText,NULL);
    XmStringFree(saveText);XmStringFree(discardText);
    auto *discard=new std::function<void(bool)>(complete);
    XtAddCallback(box,XmNhelpCallback,[](Widget w,XtPointer p,XtPointer){
        auto done=*static_cast<std::function<void(bool)>*>(p);
        XtDestroyWidget(w);done(true);
    },discard);
    XtAddCallback(box,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){
        delete static_cast<std::function<void(bool)>*>(p);
    },discard);
    XtManageChild(XmMessageBoxGetChild(box,XmDIALOG_HELP_BUTTON));
}
