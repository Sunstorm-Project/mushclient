template<typename Item,typename Sort>
bool importItemSet(CTypedPtrMap<CMapStringToPtr,CString,Item*> &items,Sort sort,unsigned mask,
                   mushworld::CArchive &in,bool replace,bool paste,bool markModified){
    using namespace mushworld;
    CTypedPtrMap<CMapStringToPtr,CString,Item*> previous;
    if(replace){
        CString key;Item *item=nullptr;
        for(POSITION pos=items.GetStartPosition();pos;){
            items.GetNextAssoc(pos,key,item);
            if(item->bExecutingScript)ThrowErrorException("An executing item cannot be replaced.");
        }
        std::swap(previous,items);
        sort();
    }else previous=items;
    unsigned count=0;
    try{
        count=world->Load_World_XML(in,mask|XML_NO_PLUGINS|XML_IMPORT_MAIN_FILE_ONLY|(paste?XML_PASTE_DUPLICATE:0));
    }catch(...){
        // Merge keeps existing objects. Release only newly imported items on rollback.
        CString key;Item *item=nullptr,*old=nullptr;
        for(POSITION pos=items.GetStartPosition();pos;){
            items.GetNextAssoc(pos,key,item);
            if(replace||!previous.Lookup(key,old))delete item;
        }
        std::swap(previous,items);sort();throw;
    }
    bool changed=count||(replace&&!previous.IsEmpty());
    if(replace){DELETE_MAP(previous,Item);}
    if(changed){
        sort();if(markModified)world->SetModifiedFlag();
        if(world->m_ScriptEngine)world->FindAllEntryPoints();
    }
    return changed;
}

bool importWorldSet(unsigned mask,mushworld::CArchive &in,bool replace,bool paste,bool markModified=true){
    if(mask==XML_TRIGGERS)return importItemSet(world->m_TriggerMap,[&]{world->SortTriggers();},mask,in,replace,paste,markModified);
    if(mask==XML_TIMERS)return importItemSet(world->m_TimerMap,[&]{world->SortTimers();},mask,in,replace,paste,markModified);
    return importItemSet(world->m_AliasMap,[&]{world->SortAliases();},mask,in,replace,paste,markModified);
}

void loadItemSet(Widget owner,unsigned mask,const string &path,bool replace,bool markModified){
    using namespace mushworld;
    try{
        CFile file(path.c_str(),CFile::modeRead);CArchive in(&file,CArchive::load);
        if(!IsArchiveXML(in)){message(owner,"File does not have a valid MUSHclient XML signature.");return;}
        importWorldSet(mask,in,replace,false,markModified);
    }catch(CException *e){message(owner,e->what());e->Delete();}
    catch(const std::exception &e){message(owner,e.what());}
}

void itemSetFile(Widget owner,unsigned mask,bool save){
    using namespace mushworld;
    bool timers=mask==XML_TIMERS,triggers=mask==XML_TRIGGERS;
    const char *items=timers?"timers":triggers?"triggers":"aliases";
    const char *extension=timers?".mci":triggers?".mct":".mca";
    string title=string(save?"Save ":"Load ")+(timers?"Timers":triggers?"Triggers":"Aliases");
    Widget picker=XmCreateFileSelectionDialog(owner,const_cast<char*>(timers?"timerFile":triggers?"triggerFile":"aliasFile"),nullptr,0);
    XmString pattern=label(string("*")+extension);XtVaSetValues(picker,XmNpattern,pattern,NULL);XmStringFree(pattern);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    Widget replace=nullptr;
    if(save){
        string name=world->m_mush_name.str();
        name.erase(std::remove_if(name.begin(),name.end(),[](char c){return strchr("<>\"|?:#%;/\\",c)!=nullptr;}),name.end());
        setText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT),name+" "+items+extension);
    }else if(timers?!world->m_TimerMap.IsEmpty():triggers?!world->m_TriggerMap.IsEmpty():!world->m_AliasMap.IsEmpty()){
        Widget mode=XmCreateRadioBox(picker,const_cast<char*>("loadMode"),nullptr,0);
        replace=mapToggle(mode,"replace",(string("Replace existing ")+items).c_str(),true);
        mapToggle(mode,"merge",(string("Add to existing ")+items).c_str(),false);XtManageChild(mode);
    }
    styleDialog(picker,title);bool accepted=dialogAccepted(picker);
    string path=getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT));
    bool replaceExisting=replace&&XmToggleButtonGetState(replace);
    XtDestroyWidget(picker);
    if(!accepted||path.empty())return;
    try{
        if(save){
            string target=Make_Absolute_Path(path.c_str()).str();
            struct stat previous{};bool exists=false;resolveSaveTarget(target,exists,previous);
            if(exists&&!confirmQuestion(("Replace "+target+"?").c_str(),true))return;
            CArchive out;world->Save_World_XML(out,mask);writeArchive(target,out.str(),exists,previous);
        }else loadItemSet(owner,mask,path,replaceExisting,true);
    }catch(CException *e){message(owner,e->what());e->Delete();}
    catch(const std::exception &e){message(owner,e.what());}
}

void importWorldDialog(){
    using namespace mushworld;
    if(!world)return;
    auto *document=world.get();
    Widget dialog=mapDialog(shell,"importWorld","Import World Data");
    Widget panel=XtVaCreateManagedWidget("importOptions",xmRowColumnWidgetClass,dialog,NULL);
    struct Section { unsigned mask;const char *name,*label;Widget toggle; };
    Section sections[]={
        {XML_GENERAL,"general","General settings",nullptr},
        {XML_TRIGGERS,"triggers","Triggers",nullptr},
        {XML_ALIASES,"aliases","Aliases",nullptr},
        {XML_TIMERS,"timers","Timers",nullptr},
        {XML_MACROS,"macros","Macros",nullptr},
        {XML_VARIABLES,"variables","Variables",nullptr},
        {XML_COLOURS,"colours","Colours",nullptr},
        {XML_KEYPAD,"keypad","Keypad",nullptr},
        {XML_PRINTING,"printing","Printing styles",nullptr},
    };
    for(auto &section:sections)section.toggle=mapToggle(panel,section.name,section.label,true);
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"From File...");
    bool clipboardSource=false;
    mapButton(panel,"fromClipboard","From Clipboard",[&]{
        clipboardSource=true;
        XtCallCallbacks(dialog,XmNokCallback,nullptr);
    });
    styleDialog(dialog,"Import World Data");

    auto import=[&](CArchive &archive,unsigned mask){
        if(!IsArchiveXML(archive)){message(dialog,"This source does not contain MUSHclient XML.");return false;}
        UINT counts[8]{};
        document->Load_World_XML(archive,mask|XML_NO_PLUGINS|XML_IMPORT_MAIN_FILE_ONLY,0,
            &counts[0],&counts[1],&counts[2],&counts[3],&counts[4],&counts[5],&counts[6],&counts[7]);
        if(world.get()!=document)return true;
        document->SetModifiedFlag();
        if(document->m_ScriptEngine)document->FindAllEntryPoints();
        if(mask&XML_GENERAL){
            if(fd<0)updateWorldTitleAndAddress();
            else{
                const string title=document->m_mush_name.str()+" - MUSHclient";
                XtVaSetValues(shell,XtNtitle,title.c_str(),NULL);
            }
        }
        prepareOutput();
        pending=spans(*telnet->m_pCurrentLine);
        changed();
        refreshMenus();
        string summary;
        for(size_t i=0;i<8;++i){
            if(!counts[i])continue;
            if(!summary.empty())summary+=", ";
            summary+=std::to_string(counts[i])+" "+sections[i+1].label;
        }
        if(summary.empty())summary=(mask&XML_GENERAL)?"General settings imported.":"No selected items found.";
        else summary="Imported "+summary+".";
        message(shell,summary.c_str());
        return true;
    };

    while(dialogAccepted(dialog) && world.get()==document){
        unsigned mask=0;
        for(const auto &section:sections)
            if(XmToggleButtonGetState(section.toggle))mask|=section.mask;
        const bool useClipboard=clipboardSource;
        clipboardSource=false;
        if(!mask){message(dialog,"Select at least one section to import.");continue;}
        try{
            if(useClipboard){
                CString xml;
                if(!clipboard(xml,true)){message(dialog,"No text is available on the clipboard.");continue;}
                CMemFile bytes(xml,xml.GetLength());
                CArchive archive(&bytes,CArchive::load);
                if(import(archive,mask))break;
            }else{
                Widget picker=XmCreateFileSelectionDialog(dialog,const_cast<char*>("importFile"),nullptr,0);
                XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
                styleDialog(picker,"Import World File");
                const bool accepted=dialogAccepted(picker);
                const string path=getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT));
                XtDestroyWidget(picker);
                if(world.get()!=document)break;
                if(!accepted || path.empty())continue;
                CFile file(path.c_str(),CFile::modeRead);
                CArchive archive(&file,CArchive::load);
                if(import(archive,mask))break;
            }
        }catch(CException *error){message(dialog,error->what());error->Delete();}
        catch(const std::exception &error){message(dialog,error.what());}
    }
    XtDestroyWidget(dialog);
}
