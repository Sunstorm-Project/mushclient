bool loadMacroSet(Widget owner,const string &path){
    using namespace mushworld;
    try{
        CFile file(path.c_str(),CFile::modeRead);
        CArchive in(&file,CArchive::load);
        if(!IsArchiveXML(in)){message(owner,"File does not have a valid MUSHclient XML signature.");return false;}
        CString before[MACRO_COUNT];unsigned short types[MACRO_COUNT];
        std::copy_n(world->m_macros,MACRO_COUNT,before);std::copy_n(world->m_macro_type,MACRO_COUNT,types);
        try{world->Load_World_XML(in,XML_MACROS|XML_NO_PLUGINS|XML_IMPORT_MAIN_FILE_ONLY);}
        catch(...){
            std::copy_n(before,MACRO_COUNT,world->m_macros);std::copy_n(types,MACRO_COUNT,world->m_macro_type);throw;
        }
        return true;
    }catch(CException *e){message(owner,e->what());e->Delete();}
    catch(const std::exception &e){message(owner,e.what());}
    return false;
}

bool usesDefaultMacros() const{return world && world->m_bUseDefaultMacros && !defaultMacrosFile.empty();}
bool macroFile(Widget owner,bool save){
    using namespace mushworld;
    Widget picker=XmCreateFileSelectionDialog(owner,const_cast<char*>("macroFile"),nullptr,0);
    XmString pattern=label("*.mcm");XtVaSetValues(picker,XmNpattern,pattern,NULL);XmStringFree(pattern);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    if(save){
        string name=world->m_mush_name.str();
        name.erase(std::remove_if(name.begin(),name.end(),[](char c){return strchr("<>\"|?:#%;/\\",c)!=nullptr;}),name.end());
        setText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT),name+" macros.mcm");
    }
    styleDialog(picker,save?"Save Macros":"Load Macros");
    bool accepted=dialogAccepted(picker);
    string path=getText(XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT));
    XtDestroyWidget(picker);
    if(!accepted||path.empty())return false;
    try{
        if(save){
            string target=Make_Absolute_Path(path.c_str()).str();
            struct stat previous{};bool exists=false;
            resolveSaveTarget(target,exists,previous);
            if(exists&&!confirmQuestion(("Replace "+target+"?").c_str(),true))return false;
            CArchive out;world->Save_World_XML(out,XML_MACROS);
            writeArchive(target,out.str(),exists,previous);
        }else{
            if(!loadMacroSet(owner,path))return false;
            world->SetModifiedFlag();
        }
        return true;
    }catch(CException *e){message(owner,e->what());e->Delete();}
    catch(const std::exception &e){message(owner,e.what());}
    return false;
}

void macroSettings(){
    if(!world)return;
    using namespace mushworld;
    Widget dialog=mapDialog(shell,"macroSettings","Macros");
    Widget box=XtVaCreateManagedWidget("macros",xmRowColumnWidgetClass,dialog,NULL);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("macroList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,9,XmNselectionPolicy,XmBROWSE_SELECT,NULL);XtManageChild(list);
    Widget text=mapField(box,"macroText","Command","",3);
    Widget radio=XmCreateRadioBox(box,const_cast<char*>("macroAction"),nullptr,0);
    XtVaSetValues(radio,XmNorientation,XmHORIZONTAL,NULL);
    Widget replace=mapToggle(radio,"replace","Replace",false);
    Widget send=mapToggle(radio,"send","Send now",false);
    Widget insert=mapToggle(radio,"insert","Insert",false);XtManageChild(radio);
    CString values[MACRO_COUNT];unsigned short types[MACRO_COUNT];
    std::vector<int> order;
    for(int i=0;i<MACRO_COUNT;++i)order.push_back(i);
    std::sort(order.begin(),order.end(),[](int a,int b){return strMacroDescriptions[a].CompareNoCase(strMacroDescriptions[b])<0;});
    int pos=0;string shownText;
    auto caption=[&](int i){
        CString value=values[i];value.Replace("\r\n","\\n");
        const char *action=types[i]==SEND_NOW?"Send now":types[i]==ADD_TO_COMMAND?"Insert":"Replace";
        return label(encoding(strMacroDescriptions[i].str()+"   "+action+"   "+value.str(),"UTF-8",nl_langinfo(CODESET)));
    };
    auto remember=[&]{
        int i=order[pos];
        if(getText(text)!=shownText){
            CString value=mapValue(text);value.Replace("\r\n","\n");value.Replace("\n","\r\n");values[i]=value;
        }
        if(XmToggleButtonGetState(send))types[i]=SEND_NOW;
        else if(XmToggleButtonGetState(insert))types[i]=ADD_TO_COMMAND;
        else if(XmToggleButtonGetState(replace))types[i]=REPLACE_COMMAND;
        XmString item=caption(i);XmListReplaceItemsPos(list,&item,1,pos+1);XmStringFree(item);
    };
    auto show=[&]{
        int i=order[pos];CString value=values[i];value.Replace("\r\n","\n");
        shownText=encoding(value.str(),"UTF-8",nl_langinfo(CODESET));setText(text,shownText);
        XmToggleButtonSetState(replace,types[i]==REPLACE_COMMAND,False);
        XmToggleButtonSetState(send,types[i]==SEND_NOW,False);
        XmToggleButtonSetState(insert,types[i]==ADD_TO_COMMAND,False);
        XmListSelectPos(list,pos+1,False);
    };
    auto reload=[&]{
        std::copy_n(world->m_macros,MACRO_COUNT,values);std::copy_n(world->m_macro_type,MACRO_COUNT,types);
        XmListDeleteAllItems(list);
        for(int i:order){XmString item=caption(i);XmListAddItemUnselected(list,item,0);XmStringFree(item);}
        show();
    };
    reload();
    std::function<void(int)> select=[&](int next){if(next!=pos){remember();pos=next;show();}};
    auto change=[](Widget,XtPointer p,XtPointer event){
        (*static_cast<std::function<void(int)>*>(p))(static_cast<XmListCallbackStruct*>(event)->item_position-1);
    };
    XtAddCallback(list,XmNbrowseSelectionCallback,change,&select);
    Widget files=XtVaCreateManagedWidget("files",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget load=mapButton(files,"load","Load...",[&]{if(macroFile(dialog,false))reload();});
    mapButton(files,"save","Save...",[&]{macroFile(dialog,true);});
    Widget defaults=mapToggle(box,"useDefaultMacros","Override with default macros",world->m_bUseDefaultMacros);
    XtSetSensitive(defaults,!defaultMacrosFile.empty());
    std::function<void()> sensitivity=[&]{
        bool editable=defaultMacrosFile.empty()||!XmToggleButtonGetState(defaults);
        XtSetSensitive(text,editable);XtSetSensitive(radio,editable);XtSetSensitive(load,editable);
    };
    auto toggle=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    XtAddCallback(defaults,XmNvalueChangedCallback,toggle,&sensitivity);sensitivity();
    styleDialog(dialog,"Macros");
    while(dialogAccepted(dialog)){
        bool use=XmToggleButtonGetState(defaults);
        if(use && !world->m_bUseDefaultMacros &&
           !confirmQuestion("Override this world's macros with the default set next time you open it?",true))continue;
        if(use!=world->m_bUseDefaultMacros){world->m_bUseDefaultMacros=use;world->SetModifiedFlag();}
        remember();
        if(!std::equal(values,values+MACRO_COUNT,world->m_macros)||!std::equal(types,types+MACRO_COUNT,world->m_macro_type)){
            std::copy_n(values,MACRO_COUNT,world->m_macros);std::copy_n(types,MACRO_COUNT,world->m_macro_type);
            world->SetModifiedFlag();
        }
        break;
    }
    XtRemoveCallback(defaults,XmNvalueChangedCallback,toggle,&sensitivity);
    XtRemoveCallback(list,XmNbrowseSelectionCallback,change,&select);XtDestroyWidget(dialog);
}
