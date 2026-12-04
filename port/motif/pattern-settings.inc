template<typename Map,typename Array,typename Reverse,typename Enable,typename Default,typename Item,typename Save>
void patternSettings(const string &type,const string &title,const string &section,unsigned mask,Map &objects,Array &ordered,Reverse &reverse,
                     Enable &active,Default &useDefaults,const string &defaultsPath,CString &filterSource,CString Item::*pattern,
                     string (Client::*editItem)(Widget,const string &),void (*filterInfo)(lua_State *,Item *),
                     void (mushworld::WorldOptions::*sort)(),long (mushworld::WorldOptions::*erase)(LPCTSTR),Save save){
    using namespace mushworld;
    bool triggers=mask==XML_TRIGGERS;
    auto inherited=[&]{return useDefaults&&!defaultsPath.empty();};
    Widget dialog=mapDialog(shell,section.c_str(),title.c_str());
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("contents",xmRowColumnWidgetClass,dialog,NULL);
    Widget enable=mapToggle(box,("enable"+title).c_str(),("Enable "+section).c_str(),active);
    std::function<void()> setSounds;
    if(triggers){
        Widget sounds=mapToggle(box,"enableSounds","Enable trigger sounds",world->m_enable_trigger_sounds);
        setSounds=[&,sounds]{world->m_enable_trigger_sounds=XmToggleButtonGetState(sounds);world->SetModifiedFlag();};
        XtAddCallback(sounds,XmNvalueChangedCallback,[](Widget,XtPointer p,XtPointer){(*static_cast<std::function<void()>*>(p))();},&setSounds);
    }
    Widget defaults=mapToggle(box,("useDefault"+title).c_str(),("Override with default "+section).c_str(),useDefaults);
    XtSetSensitive(defaults,!defaultsPath.empty());
    Widget list=XmCreateScrolledList(box,const_cast<char*>(triggers?"triggerList":"aliasList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);XtManageChild(list);
    Widget filterRow=XtVaCreateManagedWidget("filterControls",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget filter=mapToggle(filterRow,"filter","Filter",false);
    Widget summary=XtVaCreateManagedWidget("summary",xmLabelWidgetClass,filterRow,NULL);
    std::vector<string> keys;
    std::function<void()> sensitivity;
    auto refresh=[&](const string &selection){
        XmListDeleteAllItems(list);keys.clear();
        std::vector<string> visible;
        size_t hidden=filterList(visible,objects,filter,filterSource,(type+" filter").c_str(),filterInfo);
        std::set<string> included(visible.begin(),visible.end());
        for(unsigned i=0;i<ordered.GetSize();++i){
            Item *item=ordered[i];
            auto found=reverse.find(item);if(found==reverse.end())continue;
            if(!included.count(found->second))continue;
            keys.push_back(found->second);
            string row=std::to_string(item->iSequence)+"    "+(item->*pattern).str()+"    "+item->strLabel.str()+"    "+item->strGroup.str();
            XmString str=label(encoding(row,"UTF-8",nl_langinfo(CODESET)));XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(keys.back()==selection)XmListSelectPos(list,keys.size(),False);
        }
        listFilterSummary(summary,keys.size(),hidden);if(sensitivity)sensitivity();
    };
    auto selected=[&](){
        int *positions=nullptr,count=0;std::vector<string> selection;
        if(XmListGetSelectedPos(list,&positions,&count)){
            for(int i=0;i<count;++i)if(positions[i]>0&&size_t(positions[i])<=keys.size())selection.push_back(keys[positions[i]-1]);
            XtFree(reinterpret_cast<char*>(positions));
        }
        return selection;
    };
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget addButton=mapButton(row,"add","Add...",[&]{refresh((this->*editItem)(dialog,""));});
    std::function<void()> change=[&]{auto items=selected();if(!inherited()&&items.size()==1)refresh((this->*editItem)(dialog,items.front()));};
    Widget changeButton=mapButton(row,"change","Change...",change);
    Widget remove=mapButton(row,"delete","Delete",[&]{
        auto selection=selected();if(selection.empty())return;
        std::map<string,long long> versions;Item *item=nullptr;
        for(const auto &key:selection){
            if(!objects.Lookup(key.c_str(),item))continue;
            if(item->bIncluded||item->bExecutingScript){message(dialog,"An included or executing item cannot be deleted.");return;}
            versions[key]=item->nUpdateNumber;
        }
        if(versions.empty())return;
        string prompt=versions.size()==1?"Delete "+type+" "+versions.begin()->first+"?":"Delete "+std::to_string(versions.size())+" selected "+section+"?";
        if(confirmItemRemoval&&!confirmQuestion(prompt.c_str(),true))return;
        for(const auto &entry:versions)
            if(objects.Lookup(entry.first.c_str(),item)&&item->nUpdateNumber==entry.second&&!item->bIncluded)
                (world.get()->*erase)(entry.first.c_str());
        refresh("");
    });
    Widget copyButton=mapButton(row,"copy","Copy",[&]{
        auto selection=selected();if(selection.empty())return;
        CArchive out;world->Save_Header_XML(out,section.c_str(),false);
        for(const auto &key:selection){
            Item *item=nullptr;
            if(objects.Lookup(key.c_str(),item))(world.get()->*save)(out,item);
        }
        world->Save_Footer_XML(out,section.c_str());
        if(!writeClipboard(out.str().c_str(),world->m_bUTF_8))message(dialog,"Cannot copy the selection to the clipboard.");
    });
    mapButton(row,"paste","Paste",[&]{
        CString xml;if(!clipboard(xml,world->m_bUTF_8))return;
        CMemFile bytes(xml,xml.GetLength());CArchive in(&bytes,CArchive::load);
        try{if(importWorldSet(mask,in,false,true))refresh("");}
        catch(CException *e){message(dialog,e->what());e->Delete();}
    });
    Widget loadButton=mapButton(row,"load","Load...",[&]{itemSetFile(dialog,mask,false);refresh("");});
    Widget saveButton=mapButton(row,"save","Save...",[&]{itemSetFile(dialog,mask,true);});
    auto invoke=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    std::function<void()> reload=[&]{refresh("");};
    XtAddCallback(filter,XmNvalueChangedCallback,invoke,&reload);
    mapButton(filterRow,"editFilter","Edit filter...",[&]{
        if(editListFilter(dialog,triggers?"triggerFilter":"aliasFilter",("Edit "+type+" filter").c_str(),filterSource))refresh("");
    });
    Widget query=mapField(box,"findText",("Find in "+section).c_str(),"");
    mapButton(box,"findNext","Find Next",[&]{
        CString needle=mapValue(query);needle.MakeLower();if(needle.IsEmpty())return;
        auto items=selected();auto last=items.empty()?keys.end():std::find(keys.begin(),keys.end(),items.back());
        size_t start=last==keys.end()?0:size_t(last-keys.begin()+1);
        for(size_t n=0;n<keys.size();++n){
            size_t index=(start+n)%keys.size();Item *item=nullptr;
            if(!objects.Lookup(keys[index].c_str(),item))continue;
            CString text=(item->*pattern)+"\t"+item->contents+"\t"+item->strLabel+"\t"+item->strGroup+"\t"+item->strProcedure;
            text.MakeLower();
            if(text.Find(needle)>=0){
                XmListDeselectAllItems(list);XmListSelectPos(list,index+1,False);XmListSetPos(list,index+1);sensitivity();return;
            }
        }
        message(dialog,"No match found.");
    });
    auto move=[&](int direction){
        auto selection=selected();Item *item=nullptr;
        if(selection.size()!=1||inherited()||!objects.Lookup(selection.front().c_str(),item))return;
        int sequence=item->iSequence,nearest=-1;bool same=false;
        for(unsigned i=0;i<ordered.GetSize();++i){
            auto *peer=ordered[i];if(peer==item)continue;
            int n=peer->iSequence;
            if(n==sequence)same=true;
            else if(direction<0&&n<sequence)nearest=n;
            else if(direction>0&&n>sequence&&nearest<0)nearest=n;
        }
        if(same)nearest=sequence+direction;
        if(nearest<0||nearest>10000){message(dialog,direction<0?"Already at the top.":"Already at the bottom.");return;}
        item->iSequence=nearest;item->nUpdateNumber=App.GetUniqueNumber();
        (world.get()->*sort)();world->SetModifiedFlag();refresh(selection.front());
    };
    Widget up=mapButton(filterRow,"up","Move Up",[&]{move(-1);});
    Widget down=mapButton(filterRow,"down","Move Down",[&]{move(1);});
    std::function<void()> enabled=[&]{active=XmToggleButtonGetState(enable);world->SetModifiedFlag();};
    sensitivity=[&]{
        bool local=!inherited();size_t count=selected().size();
        XtSetSensitive(addButton,local);XtSetSensitive(loadButton,local);
        XtSetSensitive(changeButton,local&&count==1);XtSetSensitive(remove,local&&count>0);
        XtSetSensitive(up,local&&count==1);XtSetSensitive(down,local&&count==1);
        XtSetSensitive(copyButton,local&&count>0);XtSetSensitive(saveButton,!keys.empty());
    };
    XtAddCallback(list,XmNextendedSelectionCallback,invoke,&sensitivity);
    std::function<void()> selectDefaults=[&]{
        bool use=XmToggleButtonGetState(defaults);
        if(use&&!objects.IsEmpty()&&!confirmQuestion(("Replace this world's "+section+" with the default set next time you open it?").c_str(),true)){
            XmToggleButtonSetState(defaults,False,False);return;
        }
        useDefaults=use;world->SetModifiedFlag();sensitivity();
    };
    XtAddCallback(defaults,XmNvalueChangedCallback,invoke,&selectDefaults);sensitivity();
    XtAddCallback(enable,XmNvalueChangedCallback,invoke,&enabled);
    XtAddCallback(list,XmNdefaultActionCallback,invoke,&change);
    refresh("");styleDialog(dialog,title);dialogAccepted(dialog);XtDestroyWidget(dialog);
}
