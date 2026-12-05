// File > Plugin Wizard. Export the original plugin XML from the world namespace.
struct PluginExportItem {
    string label;
    std::function<bool(mushworld::CArchive &)> save;
    std::function<long()> remove;
};

template<class Map,class Item,class Caption,class Available>
vector<PluginExportItem> pluginExportItems(mushworld::WorldOptions &doc,Map &items,
    void (mushworld::WorldOptions::*save)(mushworld::CArchive &,Item *),
    long (mushworld::WorldOptions::*remove)(LPCTSTR),Caption caption,Available available){
    vector<PluginExportItem> result;
    for(POSITION pos=items.GetStartPosition();pos;){
        CString key;
        Item *item=nullptr;
        items.GetNextAssoc(pos,key,item);
        if(!available(*item))continue;
        const auto version=item->nUpdateNumber;
        result.push_back({caption(*item),[&doc,&items,key,version,save,available](mushworld::CArchive &out){
            Item *current=nullptr;
            if(!items.Lookup(key,current) || current->nUpdateNumber!=version || !available(*current))return false;
            (doc.*save)(out,current);
            return true;
        },[&doc,key,remove]{return (doc.*remove)(key);}});
    }
    std::stable_sort(result.begin(),result.end(),[](const auto &a,const auto &b){return a.label<b.label;});
    return result;
}

struct PluginExportGroup {
    const char *tag;
    const char *caption;
    vector<PluginExportItem> items;
    Widget list=nullptr;
    vector<size_t> selected;
};

void pluginWizard(){
    using namespace mushworld;
    if(!world || hasModalTool())return;
    auto &doc=*world;
    struct WizardOpen{
        bool &open;
        explicit WizardOpen(bool &value):open(value){open=true;}
        ~WizardOpen(){open=false;}
    } open(inputToolOpen);
    try{
        Widget metadata=mapDialog(shell,"pluginMetadata","Plugin Wizard");
        Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,metadata,NULL);
        Widget nameField=mapField(fields,"pluginName","Name","");
        Widget authorField=mapField(fields,"pluginAuthor","Author","");
        Widget purposeField=mapField(fields,"pluginPurpose","Purpose","");
        Widget versionField=mapField(fields,"pluginVersion","Version","1.0");
        Widget requiresField=mapField(fields,"pluginRequires","Requires",MUSHCLIENT_VERSION.str());
        const CString pluginId=GetUniqueID();
        mapField(fields,"pluginId","ID",pluginId.str(),1,false);
        const CString dateWritten=CTime::GetCurrentTime().Format("%Y-%m-%d %H:%M:%S");
        Widget removeField=mapToggle(fields,"pluginRemove","Remove exported items from this world",true);
        setLabel(XmSelectionBoxGetChild(metadata,XmDIALOG_OK_BUTTON),"Next");
        styleDialog(metadata,"Plugin Wizard");
        CString name,author,purpose,version;
        double requires=0;
        bool remove=false,accepted=false;
        const auto decimal=[](CString value,double &number){
            value.TrimLeft();value.TrimRight();
            const auto &text=value.str();
            return text.size()<=24 && text.find_first_of("0123456789")!=string::npos &&
                text.find_first_not_of("0123456789.")==string::npos &&
                myAtoF(value,&number)==value.GetLength() && std::isfinite(number);
        };
        while(dialogAccepted(metadata,nameField)){
            name=mapValue(nameField); name.TrimLeft(); name.TrimRight();
            CString normalized=name;
            author=mapValue(authorField); purpose=mapValue(purposeField); version=mapValue(versionField);
            double numericVersion=0;
            if(name.IsEmpty() || name.GetLength()>32 || doc.CheckObjectName(normalized)!=eOK){
                message(metadata,"Enter a name of up to 32 letters, numbers or underscores, starting with a letter.");
                continue;
            }
            if(author.GetLength()>32 || purpose.GetLength()>100 || !decimal(version,numericVersion) ||
               !decimal(mapValue(requiresField),requires) || requires>100000){
                message(metadata,"Check the author, purpose, version and minimum client version.");
                continue;
            }
            remove=XmToggleButtonGetState(removeField);
            accepted=true;
            break;
        }
        XtDestroyWidget(metadata);
        if(!accepted)return;

        const auto persistent=[](const auto &item){return !item.bTemporary && !item.bExecutingScript;};
        const auto caption=[](const CString &name,const CString &text){
            CString shortText=text.Left(110);shortText.Replace("\r"," ");shortText.Replace("\n"," ");
            return name.IsEmpty()?shortText.str():(name+"   "+shortText).str();
        };
        PluginExportGroup groups[]={
            {"triggers","Triggers",pluginExportItems(doc,doc.m_TriggerMap,&WorldOptions::Save_One_Trigger_XML,
                &WorldOptions::DeleteTrigger,[&](const CTrigger &t){return caption(t.strLabel,t.trigger);},persistent)},
            {"aliases","Aliases",pluginExportItems(doc,doc.m_AliasMap,&WorldOptions::Save_One_Alias_XML,
                &WorldOptions::DeleteAlias,[&](const CAlias &a){return caption(a.strLabel,a.name);},persistent)},
            {"timers","Timers",pluginExportItems(doc,doc.m_TimerMap,&WorldOptions::Save_One_Timer_XML,
                &WorldOptions::DeleteTimer,[&](const CTimer &t){return caption(t.strLabel,t.strContents);},persistent)},
            {"variables","Variables",pluginExportItems(doc,doc.m_VariableMap,&WorldOptions::Save_One_Variable_XML,
                &WorldOptions::DeleteVariable,[&](const CVariable &v){return caption(v.strLabel,v.strContents);},
                [](const CVariable &){return true;})}
        };
        Widget items=mapDialog(shell,"pluginItems","Plugin Wizard — World Items");
        Widget lists=XtVaCreateManagedWidget("items",xmRowColumnWidgetClass,items,NULL);
        for(auto &group:groups){
            setLabel(XtVaCreateManagedWidget("heading",xmLabelWidgetClass,lists,NULL),group.caption);
            group.list=XmCreateScrolledList(lists,const_cast<char*>(group.tag),nullptr,0);
            XtVaSetValues(group.list,XmNvisibleItemCount,4,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);
            for(const auto &item:group.items){
                XmString row=label(encoding(item.label,"UTF-8",nl_langinfo(CODESET)));
                XmListAddItemUnselected(group.list,row,0);XmStringFree(row);
            }
            XtManageChild(group.list);
        }
        setLabel(XmSelectionBoxGetChild(items,XmDIALOG_OK_BUTTON),"Next");
        styleDialog(items,"Plugin Wizard — World Items");
        accepted=dialogAccepted(items);
        if(accepted)for(auto &group:groups){
            int *positions=nullptr,count=0;
            if(XmListGetSelectedPos(group.list,&positions,&count)){
                for(int i=0;i<count;++i)group.selected.push_back(positions[i]-1);
                XtFree(reinterpret_cast<char*>(positions));
            }
        }
        XtDestroyWidget(items);
        if(!accepted)return;

        string source;
        if(!doc.m_strScriptFilename.IsEmpty()){
            std::ifstream script(doc.m_strScriptFilename.str(),std::ios::binary);
            if(script)source.assign(std::istreambuf_iterator<char>(script),{});
            if(!script || script.bad())message(shell,"The world script could not be read. You can enter the plugin script here.");
        }
        Widget options=mapDialog(shell,"pluginOptions","Plugin Wizard — Description and Script");
        fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,options,NULL);
        Widget descriptionField=mapField(fields,"pluginDescription","Description","",3);
        Widget aliasField=mapField(fields,"pluginHelpAlias","Help alias",(name+":help").str());
        Widget helpField=mapToggle(fields,"pluginHelp","Generate help alias",true);
        Widget scriptField=mapField(fields,"pluginScript","Lua script",source,7);
        Widget luaField=mapToggle(fields,"pluginLua","Enable Lua scripting",true);
        Widget constantsField=mapToggle(fields,"pluginConstants","Include constants.lua",false);
        Widget stateField=mapToggle(fields,"pluginState","Save plugin state",!groups[3].items.empty());
        Widget commentsField=mapField(fields,"pluginComments","XML comments","",2);
        setLabel(XmSelectionBoxGetChild(options,XmDIALOG_OK_BUTTON),"Save As...");
        styleDialog(options,"Plugin Wizard — Description and Script");
        CString description,helpAlias,script,comments;
        bool lua=false,constants=false,saveState=false;
        accepted=false;
        while(dialogAccepted(options)){
            description=mapValue(descriptionField);helpAlias=mapValue(aliasField);
            script=mapValue(scriptField);comments=mapValue(commentsField);
            lua=XmToggleButtonGetState(luaField);
            constants=XmToggleButtonGetState(constantsField);
            saveState=XmToggleButtonGetState(stateField);
            if(!XmToggleButtonGetState(helpField) || description.IsEmpty())helpAlias.Empty();
            if(comments.Find("--")>=0 || (!comments.IsEmpty() && comments.Right(1)=="-")){
                message(options,"XML comments cannot contain two consecutive hyphens or end with a hyphen.");
                continue;
            }
            if(!lua && (!script.IsEmpty() || constants || !helpAlias.IsEmpty())){
                message(options,"Enable Lua to include a script, constants or a help alias.");
                continue;
            }
            accepted=true;
            break;
        }
        XtDestroyWidget(options);
        if(!accepted)return;

        Widget picker=XmCreateFileSelectionDialog(shell,const_cast<char*>("pluginSave"),nullptr,0);
        XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
        const string directory=Make_Absolute_Path(App.m_strPluginsDirectory).str();
        XmString folder=label(directory),pattern=label("*.xml");
        XtVaSetValues(picker,XmNdirectory,folder,XmNpattern,pattern,NULL);XmStringFree(folder);XmStringFree(pattern);
        Widget fileField=XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT);
        setText(fileField,directory+(directory.empty() || directory.back()=='/'?"":"/")+name.str()+".xml");
        styleDialog(picker,"Save Plugin As");
        string path;
        while(dialogAccepted(picker,fileField)){
            path=getText(fileField);
            if(path.empty() || path.back()=='/'){path.clear();continue;}
            if(path.find('.',path.rfind('/')+1)==string::npos)path+=".xml";
            break;
        }
        XtDestroyWidget(picker);
        if(path.empty())return;

        string target=Make_Absolute_Path(path.c_str()).str();
        struct stat previous{};bool exists=false;
        resolveSaveTarget(target,exists,previous);
        if(exists && !confirmQuestion(("Replace "+target+"?").c_str(),true))return;
        CArchive out;
        out.WriteString("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<!DOCTYPE muclient>\r\n");
        if(!comments.IsEmpty())out.WriteString("<!--\r\n"+comments+"\r\n-->\r\n");
        out.WriteString("<muclient>\r\n<plugin\r\n");
        Save_XML_string(out,"name",name);
        Save_XML_string(out,"author",author);
        Save_XML_string(out,"id",pluginId);
        if(lua)Save_XML_string(out,"language","Lua");
        Save_XML_string(out,"purpose",purpose);
        Save_XML_boolean(out,"save_state",saveState);
        Save_XML_string(out,"date_written",dateWritten);
        Save_XML_double(out,"requires",requires);
        Save_XML_string(out,"version",version);
        out.WriteString(">\r\n");
        Save_XML_multi(out,"description",description);
        out.WriteString("</plugin>\r\n");
        if(constants)out.WriteString("<include name=\"constants.lua\"/>\r\n");
        for(const auto &group:groups){
            if(group.selected.empty())continue;
            doc.Save_Header_XML(out,group.tag,false);
            for(auto index:group.selected){
                if(!group.items[index].save(out)){
                    message(shell,"A selected world item changed while the wizard was open. Reopen the wizard to export it.");
                    return;
                }
            }
            doc.Save_Footer_XML(out,group.tag);
        }
        Save_XML_multi(out,"script",script);
        if(!helpAlias.IsEmpty()){
            out.WriteString("<aliases>\r\n<alias\r\n");
            Save_XML_string(out,"match",helpAlias);
            Save_XML_string(out,"script","OnHelp");
            Save_XML_boolean(out,"enabled",true);
            out.WriteString(">\r\n</alias>\r\n</aliases>\r\n");
            Save_XML_multi(out,"script","function OnHelp ()\n  world.Note(world.GetPluginInfo(world.GetPluginID(), 3))\nend\n");
        }
        out.WriteString("</muclient>\r\n");
        writeArchive(target,out.str(),exists,previous);
        if(remove){
            bool removedAll=true;
            for(const auto &group:groups)for(auto index:group.selected){
                if(group.items[index].remove()!=eOK)removedAll=false;
            }
            if(!removedAll)message(shell,"The plugin was saved. Some world items could not be removed.");
            refreshMenus();
        }
    }catch(CException *error){message(shell,error->what());error->Delete();}
    catch(const std::exception &error){message(shell,error.what());}
}
