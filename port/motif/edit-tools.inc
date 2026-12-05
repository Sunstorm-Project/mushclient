bool copyEditToolText(const CString &text){
    if(writeClipboard(text,true))return true;
    message(shell,"The clipboard is busy.");
    return false;
}

void uniqueIdDialog(){
    if(inputToolOpen)return;
    CString id;
    try{id=GetUniqueID();}
    catch(const std::exception &error){message(shell,error.what());return;}
    Widget dialog=mapDialog(shell,"uniqueId","Generate Unique ID");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget field=mapField(box,"id","Unique ID",id.str(),1,false);
    mapButton(box,"copy","Copy",[&]{copyEditToolText(id);});
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Generate Unique ID");
    inputToolOpen=true;
    dialogAccepted(dialog,field);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}

void convertClipboardForumCodes(){
    CString text;
    if(!clipboard(text,true))return;
    int changes;
    const CString escaped=mushworld::QuoteForumCodes(text,changes);
    if(confirmQuestion(mushworld::TFormat("Clipboard converted for use with the Forum, %i change%s made",
                                         changes,changes==1?"":"s")))
        copyEditToolText(escaped);
}

static bool parsePickerColour(CString text,COLORREF &colour){
    text.TrimLeft();text.TrimRight();text.MakeLower();
    CColours *named=nullptr;
    if(App.m_ColoursMap.Lookup(text,named)){
        colour=named->iColour;
        return true;
    }
    const bool rgb=text.Left(1)=="#";
    const bool hex=rgb || text.Left(2)=="0x" || text.Left(2)=="&h";
    const string digits=text.Mid(rgb?1:hex?2:0).str();
    if(digits.empty() || digits.find_first_not_of(hex?"0123456789abcdef":"0123456789")!=string::npos)
        return false;
    const unsigned long value=strtoul(digits.c_str(),nullptr,hex?16:10);
    if(value>0xffffff)return false;
    colour=rgb?RGB(value>>16,(value>>8)&255,value&255):COLORREF(value);
    return true;
}

long colourPicker(bool picking=false,long suggested=-1){
    if(hasModalTool())return -1;
    Widget dialog=mapDialog(shell,"colourPicker","Colour Picker");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget palette=XmCreateScrolledList(box,const_cast<char*>("namedColours"),nullptr,0);
    XtVaSetValues(palette,XmNvisibleItemCount,7,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    std::vector<std::pair<string,COLORREF>> names;
    for(POSITION pos=App.m_ColoursMap.GetStartPosition();pos;){
        CString name;CColours *colour;
        App.m_ColoursMap.GetNextAssoc(pos,name,colour);
        names.emplace_back(name.str(),colour->iColour);
    }
    std::sort(names.begin(),names.end());
    for(const auto &entry:names){
        XmString text=label(entry.first);XmListAddItemUnselected(palette,text,0);XmStringFree(text);
    }
    XtManageChild(palette);
    Widget sliders=XtVaCreateManagedWidget("sliders",xmRowColumnWidgetClass,box,NULL);
    Widget channels[3];
    const char *components[]={"Red","Green","Blue"};
    for(size_t i=0;i<3;++i){
        XmString title=label(components[i]);
        channels[i]=XtVaCreateManagedWidget(components[i],xmScaleWidgetClass,sliders,
            XmNtitleString,title,XmNorientation,XmHORIZONTAL,XmNminimum,0,XmNmaximum,255,XmNshowValue,True,NULL);
        XmStringFree(title);
    }
    Widget swatch=XtVaCreateManagedWidget("swatch",xmLabelWidgetClass,box,
        XmNrecomputeSize,False,XmNheight,24,NULL);
    setLabel(swatch,"");
    Widget hsl=XtVaCreateManagedWidget("hsl",xmLabelWidgetClass,box,NULL);
    Widget entry=mapField(box,"colourValue","Colour name or value","red");
    Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    COLORREF current=0;
    auto update=[&](COLORREF rgb){
        current=rgb;
        XtVaSetValues(swatch,XmNbackground,outputColours->pixel(rgb),NULL);
        XmScaleSetValue(channels[0],GetRValue(rgb));
        XmScaleSetValue(channels[1],GetGValue(rgb));
        XmScaleSetValue(channels[2],GetBValue(rgb));
        setText(entry,formatRgb(rgb));
        CColor h(rgb);
        setLabel(hsl,mushworld::TFormat("Hue %.1f   Saturation %.3f   Luminance %.3f",
            h.GetHue(),h.GetSaturation(),h.GetLuminance()).str());
    };
    std::function<void()> fromSliders=[&]{
        int values[3];
        for(size_t i=0;i<3;++i)XmScaleGetValue(channels[i],&values[i]);
        update(RGB(values[0],values[1],values[2]));
    };
    auto slider=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    for(Widget channel:channels){
        XtAddCallback(channel,XmNdragCallback,slider,&fromSliders);
        XtAddCallback(channel,XmNvalueChangedCallback,slider,&fromSliders);
    }
    std::function<void(int)> fromPalette=[&](int position){update(names.at(position-1).second);};
    XtAddCallback(palette,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer info){
        (*static_cast<std::function<void(int)>*>(data))(static_cast<XmListCallbackStruct*>(info)->item_position);
    },&fromPalette);
    auto apply=[&](const CString &text){
        COLORREF parsed;
        if(!parsePickerColour(text,parsed)){message(dialog,"Enter a recognised colour name or value.");return false;}
        update(parsed);
        return true;
    };
    mapButton(actions,"apply","Apply",[&]{apply(mapValue(entry));});
    mapButton(actions,"paste","Paste",[&]{CString text;if(clipboard(text,true))apply(text);});
    mapButton(actions,"random","Random",[&]{
        unsigned char rgb[3];
        if(RAND_bytes(rgb,sizeof rgb)==1)update(RGB(rgb[0],rgb[1],rgb[2]));
    });
    Widget copy=XtVaCreateManagedWidget("copies",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    auto copyValue=[&](const CString &text){
        if(copyEditToolText(text))XtCallCallbacks(dialog,XmNokCallback,nullptr);
    };
    mapButton(copy,"copyMxp","MXP",[&]{copyValue(formatRgb(current).c_str());});
    mapButton(copy,"copyVb","VB",[&]{copyValue(mushworld::CFormat("&H%06lX",static_cast<unsigned long>(current)));});
    mapButton(copy,"copyJscript","JScript",[&]{copyValue(mushworld::CFormat("0x%06lX",static_cast<unsigned long>(current)));});
    mapButton(copy,"copyLua","Lua",[&]{copyValue(std::to_string(current).c_str());});
    mapButton(copy,"copyName","Name",[&]{copyValue(mushworld::ColourToName(current));});
    update(suggested==-1?RGB(255,0,0):static_cast<COLORREF>(suggested)&0xffffff);
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),picking?"Choose":"Close");
    if(!picking)XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Colour Picker");
    inputToolOpen=true;
    long result=-1;
    while(dialogAccepted(dialog)){
        if(picking && !apply(mapValue(entry)))continue;
        result=current;
        break;
    }
    XtDestroyWidget(dialog);
    inputToolOpen=false;
    return result;
}

bool chooseNamesFile(Widget owner){
    Widget dialog=XmCreateFileSelectionDialog(owner,const_cast<char*>("namesFile"),nullptr,0);
    XmString pattern=label("*");
    XtVaSetValues(dialog,XmNpattern,pattern,NULL);
    XmStringFree(pattern);
    XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    Widget path=XmFileSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
    setText(path,namePartsPath);
    styleDialog(dialog,"Select Names File");
    bool loaded=false;
    const bool previous=inputToolOpen;
    inputToolOpen=true;
    while(dialogAccepted(dialog)){
        const string file=Make_Absolute_Path(getText(path).c_str()).str();
        try{
            mushworld::LoadNameParts(file.c_str());
            namePartsPath=file;
            savePreferences({{"DefaultNameGenerationFile",file}});
            loaded=true;
            break;
        }catch(CException *error){
            message(dialog,error->what());error->Delete();
        }
    }
    XtDestroyWidget(dialog);
    inputToolOpen=previous;
    return loaded;
}

void characterNameDialog(){
    if(inputToolOpen)return;
    if(mushworld::GenerateCharacterName().IsEmpty()){
        string path=namePartsPath;
        if(path=="names.txt" && access(path.c_str(),R_OK)!=0){
            const string executable=App.m_strMUSHclientFileName.str();
            const auto slash=executable.rfind('/');
            if(slash!=string::npos)path=executable.substr(0,slash+1)+path;
            const string installedNames=string(installedDataDirectory)+"names.txt";
            if(access(path.c_str(),R_OK)!=0 && access(installedNames.c_str(),R_OK)==0)
                path=installedNames;
        }
        try{mushworld::LoadNameParts(path.c_str());}
        catch(CException *error){error->Delete();if(!chooseNamesFile(shell))return;}
    }
    Widget dialog=mapDialog(shell,"characterName","Generate Character Name");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget name=mapField(box,"generatedName","Name",mushworld::GenerateCharacterName().str());
    Widget file=mapField(box,"sourceFile","Names file",mushworld::LoadedNamesSource().str(),1,false);
    Widget buttons=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(buttons,"again","Try Again",[&]{setText(name,encoding(mushworld::GenerateCharacterName().str(),"UTF-8",nl_langinfo(CODESET)));});
    mapButton(buttons,"copy","Copy",[&]{copyEditToolText(mapValue(name));});
    Widget send=mapButton(buttons,"send","Send to World",[&]{
        if(canSendToWorld())world->SendMsg(mapValue(name),world->m_display_my_input,false,world->LoggingInput());
    });
    XtSetSensitive(send,canSendToWorld());
    mapButton(buttons,"browse","Browse...",[&]{if(chooseNamesFile(dialog))setText(file,encoding(mushworld::LoadedNamesSource().str(),"UTF-8",nl_langinfo(CODESET)));});
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Generate Character Name");
    inputToolOpen=true;
    dialogAccepted(dialog,name);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}
