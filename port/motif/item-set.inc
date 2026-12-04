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
