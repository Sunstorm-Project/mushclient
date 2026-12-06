Widget passwordField(Widget box,const char *name,const char *caption,string &secret){
    Widget password=mapField(box,name,caption,string(localCharacterCount(secret),'*'));
    // Keep only mask characters in XmText, including when copying its selection.
    XtAddCallback(password,XmNmodifyVerifyCallback,[](Widget,XtPointer data,XtPointer call){
        auto &secret=*static_cast<string*>(data);
        auto *edit=static_cast<XmTextVerifyCallbackStruct*>(call);
        if(!edit->doit)return;
        const auto first=localBytePosition(secret,edit->startPos);
        const auto last=localBytePosition(secret,edit->endPos);
        const string inserted=edit->text && edit->text->length?
            string(edit->text->ptr,edit->text->length):string();
        if(inserted.find_first_of("\r\n")!=string::npos || inserted.find('\0')!=string::npos){
            edit->doit=False;
            return;
        }
        secret.replace(first,last-first,inserted);
        if(edit->text && edit->text->length){
            std::fill_n(edit->text->ptr,edit->text->length,'*');
            edit->text->length=localCharacterCount(inserted);
        }
    },&secret);
    return password;
}

// General world properties and the original three-field Quick Connect dialog.
void worldSettings(bool creating,bool quick){
    auto *existing=creating?nullptr:world.get();
    if(!creating&&!existing)return;
    const char *title=quick?"Quick Connect":creating?"New World":"World Properties";
    Widget dialog=mapDialog(shell,"worldSettings",title);
    Widget box=XtVaCreateManagedWidget("general",xmRowColumnWidgetClass,dialog,NULL);
    Widget name=mapField(box,"worldName","World name",existing?existing->m_mush_name.str():(quick?"Untitled world":""));
    Widget site=mapField(box,"server","TCP/IP address",existing?existing->m_server.str():"");
    Widget port=mapField(box,"port","Port number",std::to_string(existing?existing->m_port:4000));
    Widget automatic=nullptr,tls=nullptr,proxyType=nullptr,proxySite=nullptr,proxyPort=nullptr;
    Widget proxyUser=nullptr;
    string proxySecret=existing?encoding(existing->m_strProxyPassword.str(),"UTF-8",nl_langinfo(CODESET)):"";
    if(quick){
        XtVaSetValues(name,XmNmaxLength,255,NULL);
        XtVaSetValues(site,XmNmaxLength,255,NULL);
    }else{
        automatic=mapToggle(box,"saveAutomatically","Save world automatically",existing&&existing->m_bSaveWorldAutomatically);
        tls=mapToggle(box,"useSSL","Use SSL/TLS",existing&&existing->m_bUseSSL);
        proxyType=XmCreateRadioBox(box,const_cast<char*>("proxyType"),nullptr,0);
        XtVaSetValues(proxyType,XmNorientation,XmHORIZONTAL,NULL);
        int index=0;
        for(const char *caption:{"No proxy","SOCKS 4","SOCKS 5"}){
            mapToggle(proxyType,"proxy",caption,index==(existing?existing->m_iSocksProcessing:0));++index;
        }
        XtManageChild(proxyType);
        proxySite=mapField(box,"proxyServer","Proxy server",existing?existing->m_strProxyServerName.str():"");
        proxyPort=mapField(box,"proxyPort","Proxy port",std::to_string(existing?existing->m_iProxyServerPort:1080));
        proxyUser=mapField(box,"proxyUser","Proxy user name",existing?existing->m_strProxyUserName.str():"");
        passwordField(box,"proxyPassword","Proxy password",proxySecret);
    }
    styleDialog(dialog,title);
    auto number=[](Widget field,int minimum,long &value){
        CString text=getText(field).c_str();text.TrimLeft();text.TrimRight();
        char *end=nullptr;const char *start=text;
        value=strtol(start,&end,10);
        return end!=start && !*end && value>=minimum && value<=65535;
    };
    while(dialogAccepted(dialog)){
        CString worldName=mapValue(name),server=mapValue(site),proxyServer,proxyUserName,proxyPassword;
        worldName.TrimLeft();worldName.TrimRight();server.TrimLeft();server.TrimRight();
        long serverPort=0,proxyNumber=0;int proxy=0;
        if(worldName.IsEmpty()){message(dialog,"Your world name cannot be blank.");continue;}
        if(server.IsEmpty()){message(dialog,"The world IP address cannot be blank.");continue;}
        if(!number(port,1,serverPort)){message(dialog,"Enter a world port between 1 and 65535.");continue;}
        if(proxyType){
            WidgetList children;Cardinal count;
            XtVaGetValues(proxyType,XmNchildren,&children,XmNnumChildren,&count,NULL);
            for(Cardinal i=0;i<count;++i)if(XmToggleButtonGetState(children[i]))proxy=i;
            proxyServer=mapValue(proxySite);proxyServer.TrimLeft();proxyServer.TrimRight();
            if(proxy && proxyServer.IsEmpty()){message(dialog,"The proxy server address cannot be blank.");continue;}
            if(!number(proxyPort,proxy?1:0,proxyNumber)){message(dialog,"Enter a valid proxy port.");continue;}
            proxyUserName=mapValue(proxyUser);
            proxyPassword=encoding(proxySecret,nl_langinfo(CODESET),"UTF-8").c_str();
            if(proxy==mushworld::eProxyServerSocks5 &&
                (proxyUserName.GetLength()>255 || proxyPassword.GetLength()>255 ||
                 (proxyUserName.IsEmpty() && !proxyPassword.IsEmpty()))){
                message(dialog,"SOCKS 5 credentials need a user name and can contain at most 255 bytes each.");
                continue;
            }
        }
        Client *target=this;
        std::unique_ptr<mushworld::WorldOptions> fresh;
        if(creating){
            fresh.reset(new mushworld::WorldOptions);
            fresh->m_strWorldID=GetUniqueID();
            if(windows && world){target=&windows->create();target->initializePeer(*this);}
        }
        auto &doc=creating?*fresh:*existing;
        bool changed=doc.m_mush_name!=worldName || doc.m_server!=server || doc.m_port!=serverPort;
        doc.m_mush_name=worldName;doc.m_server=server;doc.m_port=serverPort;
        if(!quick){
            bool save=XmToggleButtonGetState(automatic),ssl=XmToggleButtonGetState(tls);
            changed=changed || doc.m_bSaveWorldAutomatically!=save || doc.m_bUseSSL!=ssl ||
                doc.m_iSocksProcessing!=proxy || doc.m_strProxyServerName!=proxyServer || doc.m_iProxyServerPort!=proxyNumber ||
                doc.m_strProxyUserName!=proxyUserName || doc.m_strProxyPassword!=proxyPassword;
            doc.m_bSaveWorldAutomatically=save;doc.m_bUseSSL=ssl;
            doc.m_iSocksProcessing=proxy;doc.m_strProxyServerName=proxyServer;doc.m_iProxyServerPort=proxyNumber;
            doc.m_strProxyUserName=proxyUserName;doc.m_strProxyPassword=proxyPassword;
        }
        if(creating || changed)doc.SetModifiedFlag();
        if(creating)target->startWorld(std::move(fresh),"",quick);
        else if(changed)updateWorldTitleAndAddress();
        break;
    }
    XtDestroyWidget(dialog);
}

void worldNotes(){
    if(!world)return;
    Widget dialog=mapDialog(shell,"worldNotes","World Notes");
    Widget box=XtVaCreateManagedWidget("notesPage",xmRowColumnWidgetClass,dialog,NULL);
    CString original=world->m_notes;
    original.Replace("\r\n","\n");
    Widget field=mapField(box,"notes","Notes",original.str(),12);
    styleDialog(dialog,"World Notes");
    if(dialogAccepted(dialog)){
        CString edited=mapValue(field);
        if(edited!=original){
            edited.Replace("\n","\r\n");
            world->m_notes=edited;
            world->SetModifiedFlag();
        }
    }
    XtDestroyWidget(dialog);
}

void mxpSettings(){
    if(!world)return;
    Widget dialog=mapDialog(shell,"mxpSettings","MXP / Pueblo");
    Widget box=XtVaCreateManagedWidget("mxpPage",xmRowColumnWidgetClass,dialog,NULL);
    Widget modes=XmCreateRadioBox(box,const_cast<char*>("mxpMode"),nullptr,0);
    Widget choices[4];
    choices[eOnCommandMXP]=mapToggle(modes,"onCommand","Enable MXP on subnegotiation",world->m_iUseMXP==eOnCommandMXP);
    choices[eQueryMXP]=mapToggle(modes,"query","Enable MXP on Telnet negotiation",world->m_iUseMXP==eQueryMXP);
    choices[eUseMXP]=mapToggle(modes,"always","Always enable MXP",world->m_iUseMXP==eUseMXP);
    choices[eNoMXP]=mapToggle(modes,"never","Never enable MXP",world->m_iUseMXP==eNoMXP);
    XtManageChild(modes);
    Widget pueblo=mapToggle(box,"pueblo","Detect Pueblo",world->m_bPueblo);
    Widget underline=mapToggle(box,"underline","Underline hyperlinks",world->m_bUnderlineHyperlinks);
    Widget linkColour=mapToggle(box,"linkColour","Use custom hyperlink colour",world->m_bUseCustomLinkColour);
    Widget ignore=mapToggle(box,"ignoreColours","Ignore MXP colour changes",world->m_bIgnoreMXPcolourChanges);
    Widget afk=mapToggle(box,"afkResponse","Reply to MXP idle-time requests",world->m_bSendMXP_AFK_Response);
    Widget recommend=mapToggle(box,"recommendOptions","Allow server recommendations for link options",world->m_bMudCanChangeOptions);
    Widget debug=mapField(box,"debugLevel","MXP messages (0 off, 1 errors, 2 warnings, 3 info, 4 all)",
        std::to_string(world->m_iMXPdebugLevel));
    styleDialog(dialog,"MXP / Pueblo");
    while(dialogAccepted(dialog)){
        long level;
        if(!transferNumber(debug,0,level,4)){
            message(dialog,"Enter an MXP message level from 0 to 4.");
            continue;
        }
        for(int mode=eOnCommandMXP;mode<=eNoMXP;++mode)
            if(XmToggleButtonGetState(choices[mode]))world->SetOption("use_mxp",mode);
        world->SetOption("detect_pueblo",XmToggleButtonGetState(pueblo));
        world->SetOption("underline_hyperlinks",XmToggleButtonGetState(underline));
        world->SetOption("use_custom_link_colour",XmToggleButtonGetState(linkColour));
        world->SetOption("ignore_mxp_colour_changes",XmToggleButtonGetState(ignore));
        world->SetOption("send_mxp_afk_response",XmToggleButtonGetState(afk));
        world->SetOption("mud_can_change_options",XmToggleButtonGetState(recommend));
        world->SetOption("mxp_debug_level",level);
        break;
    }
    XtDestroyWidget(dialog);
}

void scriptSettings(){
    if(!world)return;
    auto &doc=*world;
    Widget dialog=mapDialog(shell,"scriptSettings","World Scripting");
    Widget columns=XtVaCreateManagedWidget("scriptPage",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    Widget general=XtVaCreateManagedWidget("general",xmRowColumnWidgetClass,columns,NULL);
    Widget events=XtVaCreateManagedWidget("worldEvents",xmRowColumnWidgetClass,columns,NULL);
    Widget mxp=XtVaCreateManagedWidget("mxpEvents",xmRowColumnWidgetClass,columns,NULL);

    Widget enable=mapToggle(general,"enableScripts","Enable world scripting",doc.m_bEnableScripts);
    Widget useNotepad=mapToggle(general,"editScriptWithNotepad","Edit script with MUSHclient notepad",
        doc.GetOption("edit_script_with_notepad")!=0);
    Widget reload=XmCreateRadioBox(general,const_cast<char*>("scriptReload"),nullptr,0);
    Widget modes[3];
    modes[mushworld::eReloadConfirm]=mapToggle(reload,"confirmReload","Ask before reloading",doc.m_nReloadOption==mushworld::eReloadConfirm);
    modes[mushworld::eReloadAlways]=mapToggle(reload,"alwaysReload","Always reload",doc.m_nReloadOption==mushworld::eReloadAlways);
    modes[mushworld::eReloadNever]=mapToggle(reload,"neverReload","Never reload",doc.m_nReloadOption==mushworld::eReloadNever);
    XtManageChild(reload);

    Widget language=nullptr,lua=nullptr;
    if(doc.m_strLanguage.CompareNoCase("lua")!=0){
        // Keep a loaded world's saved language until the user chooses Lua.
        Widget choices=XmCreatePulldownMenu(general,const_cast<char*>("scriptLanguages"),nullptr,0);
        const string legacy=doc.m_strLanguage.IsEmpty()?"Unspecified":doc.m_strLanguage.str();
        XmString legacyLabel=label(legacy+" (unavailable)");
        Widget saved=XtVaCreateManagedWidget("savedLanguage",xmPushButtonWidgetClass,choices,
            XmNlabelString,legacyLabel,NULL);
        XmStringFree(legacyLabel);
        XmString luaLabel=label("Lua");
        lua=XtVaCreateManagedWidget("luaLanguage",xmPushButtonWidgetClass,choices,
            XmNlabelString,luaLabel,NULL);
        XmStringFree(luaLabel);
        XmString caption=label("Script language");
        Arg args[3];
        XtSetArg(args[0],XmNsubMenuId,choices);
        XtSetArg(args[1],XmNlabelString,caption);
        XtSetArg(args[2],XmNmenuHistory,saved);
        language=XmCreateOptionMenu(general,const_cast<char*>("scriptLanguage"),args,3);
        XmStringFree(caption);
        XtManageChild(language);
    }

    struct Field { const char *key; const char *label; Widget parent; Widget widget; };
    Field fields[]={
        {"script_filename","Script file",general,nullptr},
        {"script_prefix","Script command prefix",general,nullptr},
        {"on_world_open","World open",events,nullptr},
        {"on_world_save","World save",events,nullptr},
        {"on_world_close","World close",events,nullptr},
        {"on_world_connect","World connect",events,nullptr},
        {"on_world_disconnect","World disconnect",events,nullptr},
        {"on_world_get_focus","World gains focus",events,nullptr},
        {"on_world_lose_focus","World loses focus",events,nullptr},
        {"on_mxp_start","MXP starts",mxp,nullptr},
        {"on_mxp_stop","MXP stops",mxp,nullptr},
        {"on_mxp_open_tag","MXP opens a tag",mxp,nullptr},
        {"on_mxp_close_tag","MXP closes a tag",mxp,nullptr},
        {"on_mxp_set_variable","MXP sets a variable",mxp,nullptr},
        {"on_mxp_error","MXP error",mxp,nullptr},
    };
    for(auto &field:fields){
        field.widget=mapField(field.parent,field.key,field.label,
            doc.GetAlphaOptionItem(doc.GetAlphaOptionIndex(field.key)).str());
        XtVaSetValues(field.widget,XmNcolumns,24,NULL);
    }

    styleDialog(dialog,"World Scripting");
    if(dialogAccepted(dialog)){
        const CString previousFile=doc.m_strScriptFilename;
        bool languageChanged=false;
        if(language){
            Widget selected=nullptr;
            XtVaGetValues(language,XmNmenuHistory,&selected,NULL);
            if(selected==lua){
                doc.SetAlphaOption("script_language","lua");
                languageChanged=true;
            }
        }
        const bool wasEnabled=doc.m_bEnableScripts;
        const bool enabled=XmToggleButtonGetState(enable);
        bool handlersChanged=false;
        for(const auto &field:fields){
            CString value=mapValue(field.widget);
            const int option=doc.GetAlphaOptionIndex(field.key);
            if(doc.GetAlphaOptionItem(option)==value)continue;
            doc.SetAlphaOption(field.key,value);
            if(field.parent!=general)handlersChanged=true;
        }
        for(int mode=mushworld::eReloadConfirm;mode<=mushworld::eReloadNever;++mode)
            if(XmToggleButtonGetState(modes[mode]))doc.SetOption("script_reload_option",mode);
        doc.SetOption("edit_script_with_notepad",XmToggleButtonGetState(useNotepad));
        doc.SetOption("enable_scripts",enabled);
        const bool fileChanged=previousFile!=doc.m_strScriptFilename;
        if(!enabled || fileChanged || languageChanged)doc.DisableScripting();
        if(!enabled)doc.m_bSyntaxErrorOnly=false;
        else if(!wasEnabled || fileChanged || languageChanged)doc.CreateScriptEngine();
        else if(handlersChanged && doc.m_ScriptEngine)doc.FindAllEntryPoints();
    }
    XtDestroyWidget(dialog);
    refreshMenus();
}

void loginSettings(){
    if(!world)return;
    auto &doc=*world;
    Widget dialog=mapDialog(shell,"loginSettings","Connecting");
    Widget box=XtVaCreateManagedWidget("loginPage",xmRowColumnWidgetClass,dialog,NULL);
    Widget player=mapField(box,"player","Character name",doc.m_name.str());
    string secret=encoding(doc.m_password.str(),"UTF-8",nl_langinfo(CODESET));
    passwordField(box,"password","Password",secret);

    Widget methods=XmCreateRadioBox(box,const_cast<char*>("loginMethod"),nullptr,0);
    Widget modes[4];
    modes[mushworld::eNoAutoConnect]=mapToggle(methods,"manual","No automatic login",doc.m_connect_now==mushworld::eNoAutoConnect);
    modes[mushworld::eConnectMUSH]=mapToggle(methods,"mush","MUSH/MUX (connect name password)",doc.m_connect_now==mushworld::eConnectMUSH);
    modes[mushworld::eConnectDiku]=mapToggle(methods,"diku","Diku (name and password on separate lines)",doc.m_connect_now==mushworld::eConnectDiku);
    modes[mushworld::eConnectMXP]=mapToggle(methods,"mxp","MXP (respond to secure login requests)",doc.m_connect_now==mushworld::eConnectMXP);
    XtManageChild(methods);

    CString original=doc.m_connect_text;
    original.Replace("\r\n","\n");
    Widget commands=mapField(box,"connectText","Connect commands (%name%, %password%)",original.str(),5);
    styleDialog(dialog,"Connecting");
    if(dialogAccepted(dialog)){
        doc.SetAlphaOption("player",mapValue(player));
        doc.SetAlphaOption("password",encoding(secret,nl_langinfo(CODESET),"UTF-8").c_str());
        for(int mode=mushworld::eNoAutoConnect;mode<=mushworld::eConnectMXP;++mode)
            if(XmToggleButtonGetState(modes[mode]))doc.SetOption("connect_method",mode);
        CString edited=mapValue(commands);
        if(edited!=original){
            edited.Replace("\n","\r\n");
            doc.SetAlphaOption("connect_text",edited);
        }
    }
    XtDestroyWidget(dialog);
}

CString promptLoginPassword(const CString &player){
    Widget dialog=mapDialog(shell,"loginPassword","World Password");
    Widget box=XtVaCreateManagedWidget("passwordPage",xmRowColumnWidgetClass,dialog,NULL);
    string secret;
    passwordField(box,"password",player.IsEmpty()?"Password":("Password for "+player.str()).c_str(),secret);
    styleDialog(dialog,"World Password");
    CString password;
    if(dialogAccepted(dialog))password=encoding(secret,nl_langinfo(CODESET),"UTF-8").c_str();
    XtDestroyWidget(dialog);
    return password;
}

void transferSettings(bool file){
    if(!world)return;
    auto &doc=*world;
    const char *title=file?"Send File Settings":"Paste to World Settings";
    Widget dialog=mapDialog(shell,file?"sendFileSettings":"pasteWorldSettings",title);
    Widget columns=XtVaCreateManagedWidget("transferPage",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    Widget text=XtVaCreateManagedWidget("text",xmRowColumnWidgetClass,columns,NULL);
    Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,columns,NULL);

    struct Field { const char *key; const char *name; const char *label; int rows; Widget widget; };
    Field fields[]={
        {file?"send_to_world_file_preamble":"paste_preamble","preamble","Preamble",3,nullptr},
        {file?"send_to_world_line_preamble":"paste_line_preamble","linePreamble","Line preamble",1,nullptr},
        {file?"send_to_world_line_postamble":"paste_line_postamble","linePostamble","Line postamble",1,nullptr},
        {file?"send_to_world_file_postamble":"paste_postamble","postamble","Postamble",3,nullptr},
    };
    for(auto &field:fields){
        CString value=doc.GetAlphaOptionItem(doc.GetAlphaOptionIndex(field.key));
        if(field.rows>1)value.Replace("\r\n","\n");
        field.widget=mapField(text,field.name,field.label,value.str(),field.rows);
    }

    const char *delayKey=file?"send_file_delay":"paste_delay";
    const char *batchKey=file?"send_file_delay_per_lines":"paste_delay_per_lines";
    Widget delay=mapField(options,"delay","Delay in milliseconds",std::to_string(doc.GetOption(delayKey)));
    Widget batch=mapField(options,"linesPerBatch","Lines per delay",std::to_string(doc.GetOption(batchKey)));
    XtVaSetValues(delay,XmNcolumns,12,NULL);
    XtVaSetValues(batch,XmNcolumns,12,NULL);
    struct Toggle { const char *key; const char *name; const char *label; Widget widget; };
    Toggle toggles[]={
        {file?"confirm_on_send":"confirm_on_paste","confirm","Confirm before sending",nullptr},
        {file?"send_echo":"paste_echo","echo","Echo commands",nullptr},
        {file?"send_file_commented_softcode":"paste_commented_softcode","softcode","Commented softcode",nullptr},
    };
    for(auto &toggle:toggles)
        toggle.widget=mapToggle(options,toggle.name,toggle.label,doc.GetOption(toggle.key)!=0);

    styleDialog(dialog,title);
    while(dialogAccepted(dialog)){
        long millis=0,linesPerDelay=0;
        if(!transferNumber(delay,0,millis) || !transferNumber(batch,1,linesPerDelay)){
            message(dialog,"Enter a delay from 0 to 100000 and a line count from 1 to 100000.");
            continue;
        }
        doc.SetOption(delayKey,millis);
        doc.SetOption(batchKey,linesPerDelay);
        for(const auto &toggle:toggles)
            doc.SetOption(toggle.key,XmToggleButtonGetState(toggle.widget));
        for(const auto &field:fields){
            CString value=mapValue(field.widget);
            if(field.rows>1){
                CString previous=doc.GetAlphaOptionItem(doc.GetAlphaOptionIndex(field.key));
                previous.Replace("\r\n","\n");
                if(value==previous)continue;
                value.Replace("\n","\r\n");
            }
            doc.SetAlphaOption(field.key,value);
        }
        break;
    }
    XtDestroyWidget(dialog);
}

void testTrigger(){
    if(!world)return;
    Widget dialog=mapDialog(shell,"testTrigger","Test Trigger");
    Widget box=XtVaCreateManagedWidget("testTriggerPage",xmRowColumnWidgetClass,dialog,NULL);
    Widget input=mapField(box,"simulatedInput","Simulated world input",lastTestInput,12);
    inheritFont(input,true);

    struct Special { string label,bytes; };
    std::vector<Special> specials;
    auto add=[&](const string &name,const string &bytes){specials.push_back({name,bytes});};
    auto AddOtherSpecial=[&](const char *name,int code){add(name,mushworld::CFormat("\\%02X",code).str());};
    auto AddAnsiSpecial=[&](const char *name,int code){add(string("ANSI ")+name,"\\1B["+std::to_string(code)+"m");};
    auto AddMXPSpecial=[&](const char *name,int code){add(string("MXP ")+name,"\\1B["+std::to_string(code)+"z");};
#include "test_trigger_specials.inc"

    Widget insert=XtVaCreateManagedWidget("insertBar",xmRowColumnWidgetClass,box,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget menu=XmCreatePulldownMenu(insert,const_cast<char*>("specialValues"),nullptr,0);
    auto insertBytes=[input](const string &bytes){
        XmTextPosition first=XmTextGetInsertionPosition(input),last=first;
        XmTextGetSelectionPosition(input,&first,&last);
        XmTextReplace(input,first,last,const_cast<char*>(bytes.c_str()));
        XmTextSetInsertionPosition(input,first+bytes.size());
    };
    for(const auto &entry:specials)
        mapButton(menu,"special",entry.label.c_str(),[insertBytes,bytes=entry.bytes]{insertBytes(bytes);});
    Arg args[1];XtSetArg(args[0],XmNsubMenuId,menu);
    Widget picker=XmCreateOptionMenu(insert,const_cast<char*>("insertSpecial"),args,1);
    setLabel(XmOptionLabelGadget(picker),"Insert special");
    XtManageChild(picker);
    mapButton(insert,"insertUnicode","Insert Unicode...",[this,dialog,insertBytes]{
        Widget unicode=mapDialog(dialog,"unicode","Insert Unicode");
        Widget fields=XtVaCreateManagedWidget("unicodeFields",xmRowColumnWidgetClass,unicode,NULL);
        Widget code=mapField(fields,"codePoint","Hexadecimal code point","");
        styleDialog(unicode,"Insert Unicode");
        while(dialogAccepted(unicode)){
            const string text=getText(code);
            char *end=nullptr;
            const long value=strtol(text.c_str(),&end,16);
            if(end==text.c_str() || *end || value<0 || value>0x10ffff ||
                (value>=0xd800 && value<=0xdfff)){
                message(unicode,"Enter a valid Unicode code point in hexadecimal.");
                continue;
            }
            unsigned char bytes[6];
            const int count=_pcre_ord2utf(value,bytes);
            string escaped;
            for(int i=0;i<count;++i)escaped+=mushworld::CFormat("\\%02X",unsigned(bytes[i])).str();
            insertBytes(escaped);
            break;
        }
        XtDestroyWidget(unicode);
    });
    styleDialog(dialog,"Test Trigger");
    const bool accepted=dialogAccepted(dialog);
    if(accepted)lastTestInput=mapValue(input).str();
    XtDestroyWidget(dialog);
    if(!accepted)return;

    std::string bytes;
    const std::string &source=lastTestInput;
#include "test_trigger_input.inc"
    displaySimulatedInput(std::move(bytes));
}

bool usesDefaultColours() const{
    return world && world->m_bUseDefaultColours && !defaultColoursFile.empty();
}

bool loadDefaultColours(Widget owner,bool markModified){
    using namespace mushworld;
    auto copyPalette=[](const WorldOptions &from,WorldOptions &to){
        std::copy_n(from.m_normalcolour,8,to.m_normalcolour);
        std::copy_n(from.m_boldcolour,8,to.m_boldcolour);
        std::copy_n(from.m_customtext,MAX_CUSTOM,to.m_customtext);
        std::copy_n(from.m_customback,MAX_CUSTOM,to.m_customback);
        std::copy_n(from.m_strCustomColourName,MAX_CUSTOM,to.m_strCustomColourName);
    };
    try{
        WorldOptions palette;
        copyPalette(*world,palette);
        CFile file(Make_Absolute_Path(defaultColoursFile.c_str()),CFile::modeRead);
        CArchive archive(&file,CArchive::load);
        if(!IsArchiveXML(archive)){message(owner,"File does not have a valid MUSHclient XML signature.");return false;}
        const unsigned count=palette.Load_World_XML(archive,XML_COLOURS|XML_NO_PLUGINS|XML_IMPORT_MAIN_FILE_ONLY,0);
        if(!palette.errors.empty()){message(owner,palette.errors.front());return false;}
        if(!count){message(owner,"The default file contains no colours.");return false;}
        copyPalette(palette,*world);
        if(markModified)world->SetModifiedFlag();
        prepareOutput();
        pending=spans(*telnet->m_pCurrentLine);
        redraw();
        return true;
    }catch(CException *error){message(owner,error->what());error->Delete();}
    catch(const std::exception &error){message(owner,error.what());}
    return false;
}

void colourSettings(bool custom){
    if(!world)return;
    auto &doc=*world;
    const char *title=custom?"Custom Colours":"ANSI Colours";
    Widget dialog=mapDialog(shell,custom?"customColours":"ansiColours",title);
    Widget page=XtVaCreateManagedWidget("palettePage",xmRowColumnWidgetClass,dialog,NULL);
    Widget groups=XtVaCreateManagedWidget("paletteGroups",xmRowColumnWidgetClass,page,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    const char *ansi[]={"Black","Red","Green","Yellow","Blue","Magenta","Cyan","White"};
    const int count=custom?MAX_CUSTOM:8;
    struct Row { Widget name=nullptr,first=nullptr,second=nullptr; };
    Row rows[MAX_CUSTOM];
    Widget group=nullptr;
    auto entry=[&](Widget row,const string &name,const string &text,int columns){
        Widget field=XtVaCreateManagedWidget(name.c_str(),xmTextWidgetClass,row,
            XmNeditMode,XmSINGLE_LINE_EDIT,XmNcolumns,columns,NULL);
        inheritFont(field,true);setText(field,text);
        return field;
    };
    auto colourEntry=[&](Widget row,const string &name,COLORREF colour){
        Widget field=entry(row,name,formatRgb(colour),8);
        Widget swatch=XtVaCreateManagedWidget("swatch",xmLabelWidgetClass,row,
            XmNrecomputeSize,False,XmNwidth,18,XmNheight,18,
            XmNbackground,outputColours->pixel(colour),NULL);
        setLabel(swatch,"");
        XtAddCallback(field,XmNvalueChangedCallback,[](Widget field,XtPointer data,XtPointer){
            auto swatch=static_cast<Widget>(data);
            OutputColours *colours=nullptr;
            XtVaGetValues(swatch,XmNuserData,&colours,NULL);
            COLORREF value;
            if(parseRgb(field,value))XtVaSetValues(swatch,XmNbackground,colours->pixel(value),NULL);
        },swatch);
        XtVaSetValues(swatch,XmNuserData,outputColours.get(),NULL);
        return field;
    };
    for(int i=0;i<count;++i){
        if(i%8==0){
            group=XtVaCreateManagedWidget("palette",xmRowColumnWidgetClass,groups,NULL);
            const char *caption=custom?"Name / Text / Background":"Colour / Normal / Bright";
            setLabel(XtVaCreateManagedWidget("heading",xmLabelWidgetClass,group,NULL),caption);
        }
        Widget row=XtVaCreateManagedWidget("paletteRow",xmRowColumnWidgetClass,group,XmNorientation,XmHORIZONTAL,NULL);
        const string slot=std::to_string(i+1);
        if(custom)rows[i].name=entry(row,"name"+slot,
            encoding(doc.m_strCustomColourName[i].str(),"UTF-8",nl_langinfo(CODESET)),12);
        else{
            Widget label=XtVaCreateManagedWidget("ansiName",xmLabelWidgetClass,row,
                XmNalignment,XmALIGNMENT_BEGINNING,XmNwidth,65,XmNrecomputeSize,False,NULL);
            setLabel(label,ansi[i]);
        }
        rows[i].first=colourEntry(row,"first"+slot,custom?doc.m_customtext[i]:doc.m_normalcolour[i]);
        rows[i].second=colourEntry(row,"second"+slot,custom?doc.m_customback[i]:doc.m_boldcolour[i]);
    }
    Widget mode=custom?mapToggle(page,"paletteMode","Use Custom 16 as the default colour",doc.m_bCustom16isDefaultColour):
        mapToggle(page,"paletteMode","Use alternative inverse colours",doc.m_bAlternativeInverse);
    Widget defaults=mapToggle(page,"useDefaultColours","Override with default colours",doc.m_bUseDefaultColours);
    Widget restore=mapButton(page,"defaultPalette","Restore built-in colours",[&]{
        COLORREF first[MAX_CUSTOM],second[MAX_CUSTOM];
        if(custom)mushworld::SetDefaultCustomColours(first,second);
        else mushworld::SetDefaultAnsiColours(first,second);
        for(int i=0;i<count;++i){
            setText(rows[i].first,formatRgb(first[i]));
            setText(rows[i].second,formatRgb(second[i]));
        }
    });

    struct PaletteControls {Widget groups,restore;bool hasDefault;};
    PaletteControls controls{groups,restore,!defaultColoursFile.empty()};
    auto updatePalette=+[](Widget toggle,XtPointer data,XtPointer){
        const auto &controls=*static_cast<PaletteControls*>(data);
        const bool editable=!(controls.hasDefault&&XmToggleButtonGetState(toggle));
        XtSetSensitive(controls.groups,editable);
        XtSetSensitive(controls.restore,editable);
    };
    XtAddCallback(defaults,XmNvalueChangedCallback,updatePalette,&controls);
    updatePalette(defaults,&controls,nullptr);

    styleDialog(dialog,title);
    while(dialogAccepted(dialog)){
        const bool useDefault=XmToggleButtonGetState(defaults);
        if(useDefault&&!defaultColoursFile.empty()){
            if(!doc.m_bUseDefaultColours&&!loadDefaultColours(dialog,true))continue;
        }else{
            COLORREF first[MAX_CUSTOM],second[MAX_CUSTOM];
            bool valid=true;
            for(int i=0;i<count;++i){
                if(!parseRgb(rows[i].first,first[i]) || !parseRgb(rows[i].second,second[i])){
                    message(dialog,("Enter both colours in row "+std::to_string(i+1)+" as #RRGGBB.").c_str());
                    valid=false;
                    break;
                }
            }
            if(!valid)continue;
            bool changedPalette=false;
            for(int i=0;i<count;++i){
                COLORREF &before=custom?doc.m_customtext[i]:doc.m_normalcolour[i];
                COLORREF &after=custom?doc.m_customback[i]:doc.m_boldcolour[i];
                changedPalette|=before!=first[i] || after!=second[i];
                before=first[i];after=second[i];
                if(custom){
                    CString name=mapValue(rows[i].name);
                    changedPalette|=name!=doc.m_strCustomColourName[i];
                    doc.m_strCustomColourName[i]=name;
                }
            }
            if(changedPalette)doc.SetModifiedFlag();
        }
        doc.SetOption("use_default_colours",useDefault);
        doc.SetOption(custom?"custom_16_is_default_colour":"alternative_inverse",XmToggleButtonGetState(mode));
        prepareOutput();
        pending=spans(*telnet->m_pCurrentLine);
        redraw();
        break;
    }
    XtDestroyWidget(dialog);
}

bool chooseFont(Widget parent,Widget target,const char *title){
    Widget dialog=mapDialog(parent,"fontChooser",title);
    Widget box=XtVaCreateManagedWidget("fonts",xmRowColumnWidgetClass,dialog,NULL);
    Widget field=mapField(box,"fontPattern","X11 font name",mapValue(target).str());
    XtVaSetValues(field,XmNcolumns,70,NULL);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("installedFonts"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    std::set<string> entries;
    for(const char *pattern:{"-*-*-medium-r-*-*-*-*-*-*-m-*-*-*","-*-*-medium-r-*-*-*-*-*-*-c-*-*-*"}){
        int count=0;
        char **names=XListFonts(display,pattern,512,&count);
        for(int i=0;i<count;++i)entries.insert(names[i]);
        if(names)XFreeFontNames(names);
    }
    entries.insert("fixed");
    for(const auto &name:entries){
        XmString item=label(name);
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
    }
    XtAddCallback(list,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer call){
        auto *selection=static_cast<XmListCallbackStruct*>(call);
        char *name=nullptr;
        if(XmStringGetLtoR(selection->item,XmFONTLIST_DEFAULT_TAG,&name)){
            setText(static_cast<Widget>(data),name);
            XtFree(name);
        }
    },field);
    XtManageChild(list);
    styleDialog(dialog,title);
    bool accepted=false;
    while(dialogAccepted(dialog)){
        const string name=getText(field);
        if(!installedFont(name)){message(dialog,"Choose an installed X11 font.");continue;}
        XFontSet test=loadFont(name.c_str());
        if(!test){message(dialog,"Xsun could not load that font.");continue;}
        XFreeFontSet(display,test);
        setText(target,name);
        accepted=true;
        break;
    }
    XtDestroyWidget(dialog);
    return accepted;
}

void outputSettings(){
    if(!world)return;
    auto &doc=*world;
    Widget dialog=mapDialog(shell,"outputSettings","World Output");
    Widget columns=XtVaCreateManagedWidget("outputPage",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    Widget layout=XtVaCreateManagedWidget("layout",xmRowColumnWidgetClass,columns,NULL);
    Widget protocol=XtVaCreateManagedWidget("protocol",xmRowColumnWidgetClass,columns,NULL);
    struct Number { const char *key; const char *label; long min,max; Widget field; };
    Number numbers[]={
        {"max_output_lines","Scrollback lines",200,500000,nullptr},
        {"wrap_column","Wrap column",20,MAX_LINE_WIDTH,nullptr},
        {"line_spacing","Line height (pixels, 0 uses font)",0,100,nullptr},
    };
    for(auto &number:numbers){
        number.field=mapField(layout,number.key,number.label,std::to_string(doc.GetOption(number.key)));
        XtVaSetValues(number.field,XmNcolumns,12,NULL);
    }
    Widget terminal=mapField(protocol,"terminal_identification","Terminal identification",
        doc.m_strTerminalIdentification.str());
    XtVaSetValues(terminal,XmNcolumns,20,XmNmaxLength,20,NULL);
    Widget font=mapField(protocol,"outputFont","Output font",doc.m_font_name.str(),1,false);
    XtVaSetValues(font,XmNcolumns,30,NULL);
    Widget defaultFont=mapToggle(protocol,"defaultOutputFont","Use default output font",
        doc.m_bUseDefaultOutputFont);
    mapButton(protocol,"chooseOutputFont","Choose Font...",[this,dialog,font,defaultFont]{
        if(chooseFont(dialog,font,"Choose Output Font"))XmToggleButtonSetState(defaultFont,False,False);
    });
    struct Toggle { const char *key; const char *label; Widget parent,field; };
    Toggle toggles[]={
        {"wrap","Wrap output",layout,nullptr},
        {"indent_paras","Indent wrapped paragraphs",layout,nullptr},
        {"start_paused","Start with output paused",layout,nullptr},
        {"auto_pause","Pause while selecting or scrolling",layout,nullptr},
        {"keep_pause_at_bottom","Keep output paused at bottom",layout,nullptr},
        {"copy_selection_to_clipboard","Copy selected output automatically",layout,nullptr},
        {"auto_copy_to_clipboard_in_html","Copy automatic selections as HTML",layout,nullptr},
        {"unpause_on_send","Unpause when sending",layout,nullptr},
        {"enable_beeps","Enable beeps",layout,nullptr},
        {"show_bold","Draw bold text",layout,nullptr},
        {"show_italic","Draw italic text",layout,nullptr},
        {"show_underline","Draw underlined text",layout,nullptr},
        {"show_connect_disconnect","Show connection and disconnection messages",layout,nullptr},
        {"utf_8","UTF-8 output",protocol,nullptr},
        {"naws","Negotiate window size (NAWS)",protocol,nullptr},
        {"convert_ga_to_newline","Treat Telnet Go Ahead as a newline",protocol,nullptr},
        {"disable_compression","Disable compression on negotiation",protocol,nullptr},
    };
    for(auto &toggle:toggles)
        toggle.field=mapToggle(toggle.parent,toggle.key,toggle.label,doc.GetOption(toggle.key)!=0);

    styleDialog(dialog,"World Output");
    while(dialogAccepted(dialog)){
        long values[sizeof numbers/sizeof numbers[0]];
        bool valid=true;
        for(size_t i=0;i<sizeof numbers/sizeof numbers[0];++i){
            const auto &number=numbers[i];
            if(!transferNumber(number.field,number.min,values[i],number.max)){
                message(dialog,(string(number.label)+" must be between "+std::to_string(number.min)+
                    " and "+std::to_string(number.max)+".").c_str());
                valid=false;
                break;
            }
        }
        if(!valid)continue;
        for(size_t i=0;i<sizeof numbers/sizeof numbers[0];++i)
            doc.SetOption(numbers[i].key,values[i]);
        for(const auto &toggle:toggles)
            doc.SetOption(toggle.key,XmToggleButtonGetState(toggle.field));
        doc.SetAlphaOption("terminal_identification",mapValue(terminal));
        if(mapValue(font)!=doc.m_font_name)doc.SetAlphaOption("output_font_name",mapValue(font));
        doc.SetOption("use_default_output_font",XmToggleButtonGetState(defaultFont));
        break;
    }
    XtDestroyWidget(dialog);
    refreshMenus();
}

void commandSettings(){
    if(!world)return;
    auto &doc=*world;
    Widget dialog=mapDialog(shell,"commandSettings","World Commands");
    Widget columns=XtVaCreateManagedWidget("commandPage",xmRowColumnWidgetClass,dialog,
        XmNorientation,XmHORIZONTAL,XmNspacing,16,NULL);
    Widget send=XtVaCreateManagedWidget("sendOptions",xmRowColumnWidgetClass,columns,NULL);
    Widget typing=XtVaCreateManagedWidget("typingOptions",xmRowColumnWidgetClass,columns,NULL);

    struct Number { const char *key,*label; long min,max; Widget parent,field; };
    Number numbers[]={
        {"speed_walk_delay","Speedwalk delay (milliseconds)",0,30000,send,nullptr},
        {"spam_line_count","Repeated commands before anti-spam step",5,500,send,nullptr},
        {"history_lines","Command history lines",20,5000,typing,nullptr},
        {"tab_completion_lines","Output lines searched for completion",1,500000,typing,nullptr},
    };
    for(auto &number:numbers){
        number.field=mapField(number.parent,number.key,number.label,std::to_string(doc.GetOption(number.key)));
        XtVaSetValues(number.field,XmNcolumns,12,NULL);
    }
    Widget delimiter=mapField(send,"stackCharacter","Command stack character",doc.m_strCommandStackCharacter.str());
    XtVaSetValues(delimiter,XmNcolumns,4,XmNmaxLength,1,NULL);
    Widget prefix=mapField(send,"speedwalkPrefix","Speedwalk prefix",doc.m_speed_walk_prefix.str());
    Widget filler=mapField(send,"speedwalkFiller","Speedwalk filler command",doc.m_strSpeedWalkFiller.str());
    Widget spam=mapField(send,"spamCommand","Anti-spam command",doc.m_strSpamMessage.str());
    CString completions=doc.m_strTabCompletionDefaults;
    completions.Replace("\r\n","\n");
    Widget words=mapField(typing,"completionDefaults","Tab completion defaults",completions.str(),4);

    Widget font=mapField(typing,"inputFont","Input font",doc.m_input_font_name.str(),1,false);
    XtVaSetValues(font,XmNcolumns,30,NULL);
    Widget defaultFont=mapToggle(typing,"defaultInputFont","Use default input font",doc.m_bUseDefaultInputFont);
    mapButton(typing,"chooseInputFont","Choose Font...",[this,dialog,font,defaultFont]{
        if(chooseFont(dialog,font,"Choose Input Font"))XmToggleButtonSetState(defaultFont,False,False);
    });
    Widget colours=XtVaCreateManagedWidget("inputColours",xmRowColumnWidgetClass,typing,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget inputText=mapField(colours,"inputTextColour","Text (#RRGGBB)",formatRgb(doc.m_input_text_colour));
    Widget inputBackground=mapField(colours,"inputBackgroundColour","Background (#RRGGBB)",formatRgb(doc.m_input_background_colour));
    for(Widget field:{inputText,inputBackground})
        XtVaSetValues(field,XmNcolumns,9,XmNmaxLength,7,NULL);
    bool autoResize=doc.m_bAutoResizeCommandWindow;
    long minInputLines=doc.m_iAutoResizeMinimumLines,maxInputLines=doc.m_iAutoResizeMaximumLines;
    mapButton(typing,"inputPaneSize","Command Pane Size...",[&]{
        Widget size=mapDialog(dialog,"commandPaneSize","Command Pane Size");
        Widget fields=XtVaCreateManagedWidget("inputSize",xmRowColumnWidgetClass,size,NULL);
        Widget enabled=mapToggle(fields,"autoResize","Resize to fit command text",autoResize);
        Widget minLines=mapField(fields,"minCommandLines","Minimum lines",std::to_string(minInputLines));
        Widget maxLines=mapField(fields,"maxCommandLines","Maximum lines",std::to_string(maxInputLines));
        for(Widget field:{minLines,maxLines})XtVaSetValues(field,XmNcolumns,8,NULL);
        styleDialog(size,"Command Pane Size");
        while(dialogAccepted(size)){
            long minimum,maximum;
            if(!transferNumber(minLines,1,minimum,100) || !transferNumber(maxLines,minimum,maximum,100)){
                message(size,"Enter ordered line limits between 1 and 100.");
                continue;
            }
            autoResize=XmToggleButtonGetState(enabled);
            minInputLines=minimum;
            maxInputLines=maximum;
            break;
        }
        XtDestroyWidget(size);
    });
    Widget stacking=mapToggle(send,"enable_command_stack","Enable command stacking",doc.m_enable_command_stack);
    Widget speedwalk=mapToggle(send,"enable_speed_walk","Enable speedwalks",doc.m_enable_speed_walk);
    struct Toggle { const char *key,*label; Widget parent,field; };
    Toggle toggles[]={
        {"enable_spam_prevention","Enable spam prevention",send,nullptr},
        {"spell_check_on_send","Spell-check commands before sending",send,nullptr},
        {"display_my_input","Echo commands",send,nullptr},
        {"translate_german","Translate German characters",send,nullptr},
        {"translate_backslash_sequences","Translate backslash sequences",send,nullptr},
        {"no_echo_off","Ignore server requests to turn echo off",send,nullptr},
        {"auto_repeat","Keep command in input after sending",typing,nullptr},
        {"always_record_command_history","Always record command history",typing,nullptr},
        {"arrows_change_history","Arrow keys browse command history",typing,nullptr},
        {"arrow_keys_wrap","Wrap command history navigation",typing,nullptr},
        {"wrap_input","Use output wrap column for input",typing,nullptr},
        {"lower_case_tab_completion","Lowercase tab completions",typing,nullptr},
        {"tab_completion_space","Add a space after tab completion",typing,nullptr},
    };
    for(auto &toggle:toggles)
        toggle.field=mapToggle(toggle.parent,toggle.key,toggle.label,doc.GetOption(toggle.key)!=0);

    styleDialog(dialog,"World Commands");
    while(dialogAccepted(dialog)){
        COLORREF textColour,backgroundColour;
        if(!parseRgb(inputText,textColour) || !parseRgb(inputBackground,backgroundColour)){
            message(dialog,"Enter both command input colours as #RRGGBB.");
            continue;
        }
        const CString stack=mapValue(delimiter),walk=mapValue(prefix);
        if((XmToggleButtonGetState(stacking) && stack.IsEmpty()) ||
            (!stack.IsEmpty() && (stack.GetLength()!=1 || !std::isgraph(static_cast<unsigned char>(stack[0]))))){
            message(dialog,"Enter one printable, non-space command stack character.");
            continue;
        }
        if(XmToggleButtonGetState(speedwalk) && walk.IsEmpty()){
            message(dialog,"Enter a prefix for enabled speedwalks.");
            continue;
        }
        long values[sizeof numbers/sizeof numbers[0]];
        bool valid=true;
        for(size_t i=0;i<sizeof numbers/sizeof numbers[0];++i){
            const auto &number=numbers[i];
            if(!transferNumber(number.field,number.min,values[i],number.max)){
                message(dialog,(string(number.label)+" must be between "+std::to_string(number.min)+
                    " and "+std::to_string(number.max)+".").c_str());
                valid=false;
                break;
            }
        }
        if(!valid)continue;
        if(stack!=doc.m_strCommandStackCharacter){
            doc.m_strCommandStackCharacter=stack;
            doc.SetModifiedFlag();
        }
        doc.SetOption("enable_command_stack",XmToggleButtonGetState(stacking));
        doc.SetOption("enable_speed_walk",XmToggleButtonGetState(speedwalk));
        doc.SetAlphaOption("speed_walk_prefix",walk);
        doc.SetAlphaOption("speed_walk_filler",mapValue(filler));
        doc.SetAlphaOption("spam_message",mapValue(spam));
        if(mapValue(font)!=doc.m_input_font_name)doc.SetAlphaOption("input_font_name",mapValue(font));
        doc.SetOption("use_default_input_font",XmToggleButtonGetState(defaultFont));
        doc.SetOption("input_text_colour",textColour);
        doc.SetOption("input_background_colour",backgroundColour);
        doc.SetOption("auto_resize_minimum_lines",minInputLines);
        doc.SetOption("auto_resize_maximum_lines",maxInputLines);
        doc.SetOption("auto_resize_command_window",autoResize);
        CString edited=mapValue(words);
        if(edited!=completions){
            edited.Replace("\n","\r\n");
            doc.SetAlphaOption("tab_completion_defaults",edited);
        }
        for(const auto &toggle:toggles)
            doc.SetOption(toggle.key,XmToggleButtonGetState(toggle.field));
        for(size_t i=0;i<sizeof numbers/sizeof numbers[0];++i)
            doc.SetOption(numbers[i].key,values[i]);
        break;
    }
    XtDestroyWidget(dialog);
    refreshMenus();
}
