std::optional<string> scriptInputBox(const mushworld::ScriptInputBox &options) {
    Widget dialog=XmCreatePromptDialog(shell,const_cast<char*>("scriptInput"),nullptr,0);
    Widget reply=XmSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
    Widget promptLabel=XmSelectionBoxGetChild(dialog,XmDIALOG_SELECTION_LABEL);
    Widget ok=XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON);
    Widget cancel=XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON);
    XmString text=label(options.message);
    XtVaSetValues(dialog,XmNselectionLabelString,text,NULL);
    XmStringFree(text);
    const auto size=[](Widget widget,int width,int height){
        if(width)XtVaSetValues(widget,XmNwidth,static_cast<Dimension>(width),NULL);
        if(height)XtVaSetValues(widget,XmNheight,static_cast<Dimension>(height),NULL);
    };
    size(promptLabel,options.promptWidth,options.promptHeight);
    size(reply,options.replyWidth,options.replyHeight);
    size(ok,options.okWidth,0);
    size(cancel,options.cancelWidth,0);
    size(dialog,options.width,options.height);
    if(options.maxLength)XtVaSetValues(reply,XmNmaxLength,options.maxLength,NULL);
    XtVaSetValues(reply,XmNeditable,!options.readOnly,NULL);
    if(options.noDefault)XtVaSetValues(dialog,XmNdefaultButton,nullptr,NULL);
    setText(reply,options.initial);
    setLabel(ok,options.ok);
    setLabel(cancel,options.cancel);
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    styleDialog(dialog,options.title);
    const string name=resolveScriptFont(options.font,static_cast<short>(options.fontSize),400,false);
    XFontSet font=name.empty()?nullptr:loadFont(name.c_str());
    if(font)applyFontSet(reply,font);

    std::optional<string> result;
    while(dialogAccepted(dialog,reply,XtIMXEvent)){
        string value=getText(reply);
        if(!options.validate || options.validate(value)){
            result=std::move(value);
            break;
        }
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(font)XFreeFontSet(display,font);
    return result;
}

std::optional<mushworld::ScriptFontChoice> scriptFontPicker(const string &preferred,int size,long colour) {
    Widget dialog=mapDialog(shell,"scriptFont","Choose Font");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    auto families=availableFontFamilies();
    string initial=preferred;
    const int points=std::clamp(size,1,32767);
    if(resolveScriptFont(initial,points,400,false).empty())initial="fixed";
    families.insert(initial);

    Widget list=XmCreateScrolledList(box,const_cast<char*>("fontFamilies"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,7,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    int position=0;
    for(const auto &family:families){
        XmString item=label(family);
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
        ++position;
        if(family==initial){
            XmListSelectPos(list,position,False);
            XmListSetPos(list,position);
        }
    }
    XtManageChild(list);
    Widget name=mapField(box,"fontFamily","Font family",initial);
    Widget pointSize=mapField(box,"pointSize","Point size",std::to_string(points));
    Widget fontColour=mapField(box,"fontColour","Text colour",formatRgb(colour));
    Widget effects=XtVaCreateManagedWidget("effects",xmRowColumnWidgetClass,box,
        XmNorientation,XmHORIZONTAL,NULL);
    Widget bold=mapToggle(effects,"bold","Bold",false);
    Widget italic=mapToggle(effects,"italic","Italic",false);
    Widget underline=mapToggle(effects,"underline","Underline",false);
    Widget strikeout=mapToggle(effects,"strikeout","Strikeout",false);
    Widget sample=XtVaCreateManagedWidget("sample",xmLabelWidgetClass,box,NULL);
    setLabel(sample,"Aa Bb Cc 0123456789");
    XtAddCallback(list,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer info){
        char *family=nullptr;
        auto item=static_cast<XmListCallbackStruct*>(info)->item;
        if(XmStringGetLtoR(item,XmFONTLIST_DEFAULT_TAG,&family)){
            setText(static_cast<Widget>(data),family);
            XtFree(family);
        }
    },name);

    const auto readChoice=[&]() -> std::optional<mushworld::ScriptFontChoice> {
        auto sizeText=mapValue(pointSize).str();
        char *end=nullptr;
        const long selectedSize=strtol(sizeText.c_str(),&end,10);
        COLORREF selectedColour;
        if(end==sizeText.c_str() || *end || selectedSize<1 || selectedSize>32767 ||
           !parsePickerColour(mapValue(fontColour),selectedColour))return {};
        mushworld::ScriptFontChoice choice;
        choice.name=mapValue(name).str();
        choice.size=selectedSize;
        choice.colour=selectedColour;
        choice.bold=XmToggleButtonGetState(bold);
        choice.italic=XmToggleButtonGetState(italic);
        choice.underline=XmToggleButtonGetState(underline);
        choice.strikeout=XmToggleButtonGetState(strikeout);
        choice.style=choice.bold?(choice.italic?"Bold Italic":"Bold"):(choice.italic?"Italic":"Regular");
        return choice;
    };
    XFontSet preview=nullptr;
    const auto showPreview=[&]() -> std::optional<mushworld::ScriptFontChoice> {
        auto choice=readChoice();
        if(!choice){
            setLabel(sample,"Enter a valid point size and text colour.");
            return {};
        }
        const string font=resolveScriptFont(choice->name,choice->size,choice->bold?700:400,choice->italic);
        XFontSet selected=font.empty()?nullptr:loadFont(font.c_str());
        if(!selected){
            setLabel(sample,"This font is unavailable.");
            return {};
        }
        applyFontSet(sample,selected);
        XtVaSetValues(sample,XmNforeground,outputColours->pixel(choice->colour),NULL);
        setLabel(sample,"Aa Bb Cc 0123456789");
        if(preview)XFreeFontSet(display,preview);
        preview=selected;
        return choice;
    };
    mapButton(box,"preview","Preview",[&]{showPreview();});
    styleDialog(dialog,"Choose Font");
    showPreview();
    std::optional<mushworld::ScriptFontChoice> result;
    while(dialogAccepted(dialog,list,XtIMXEvent)){
        result=showPreview();
        if(result)break;
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(preview)XFreeFontSet(display,preview);
    return result;
}

std::optional<vector<int>> scriptListBox(const string &message,const string &title,
                                         const vector<string> &labels,const vector<int> &initial,bool multiple) {
    Widget dialog=XmCreateSelectionDialog(shell,const_cast<char*>("scriptList"),nullptr,0);
    Widget list=XmSelectionBoxGetChild(dialog,XmDIALOG_LIST);
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_LIST_LABEL),message);
    XtVaSetValues(list,XmNselectionPolicy,multiple?XmMULTIPLE_SELECT:XmBROWSE_SELECT,XmNvisibleItemCount,
                  std::max(1,std::min(10,static_cast<int>(labels.size()))),NULL);
    for(const auto &value:labels){
        XmString item=label(value);
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
    }
    for(int position:initial)XmListSelectPos(list,position,False);
    if(!initial.empty())XmListSetPos(list,initial.front());
    for(unsigned char child:{XmDIALOG_TEXT,XmDIALOG_SELECTION_LABEL,XmDIALOG_HELP_BUTTON,XmDIALOG_APPLY_BUTTON}){
        if(Widget widget=XmSelectionBoxGetChild(dialog,child))XtUnmanageChild(widget);
    }
    styleDialog(dialog,title);
    std::optional<vector<int>> selected;
    if(dialogAccepted(dialog,list,XtIMXEvent)){
        selected.emplace();
        int *positions=nullptr;
        int count=0;
        if(XmListGetSelectedPos(list,&positions,&count)){
            selected->assign(positions,positions+count);
            XtFree(reinterpret_cast<char*>(positions));
        }
    }
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    return selected;
}

string scriptMessageBox(const string &text,const string &title,const vector<string> &buttons,
                        char icon,int defaultButton) {
    Widget dialog=XmCreateMessageDialog(shell,const_cast<char*>("scriptMessage"),nullptr,0);
    const unsigned char type=icon=='?'?XmDIALOG_QUESTION:icon=='i'?XmDIALOG_INFORMATION:
                             icon=='.'?XmDIALOG_ERROR:XmDIALOG_WARNING;
    XmString message=label(text);
    XtVaSetValues(dialog,XmNmessageString,message,XmNdialogType,type,
        XmNautoUnmanage,False,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
    XmStringFree(message);
    XtVaSetValues(XtParent(dialog),XmNdeleteResponse,XmUNMAP,NULL);

    struct Selection {bool done=false;int button=-1;} selection;
    struct Action {Selection *selection;int button;};
    Action actions[]={{&selection,0},{&selection,1},{&selection,2},{&selection,-1}};
    const auto select=[](Widget,XtPointer data,XtPointer){
        auto *action=static_cast<Action*>(data);
        action->selection->done=true;
        action->selection->button=action->button;
    };
    const unsigned char children[]={XmDIALOG_OK_BUTTON,XmDIALOG_CANCEL_BUTTON,XmDIALOG_HELP_BUTTON};
    const char *callbacks[]={XmNokCallback,XmNcancelCallback,XmNhelpCallback};
    for(size_t i=0;i<3;++i){
        Widget child=XmMessageBoxGetChild(dialog,children[i]);
        if(i>=buttons.size()){
            XtUnmanageChild(child);
            continue;
        }
        string caption=buttons[i];
        caption.front()=toupper(static_cast<unsigned char>(caption.front()));
        setLabel(child,caption);
        XtAddCallback(dialog,callbacks[i],select,&actions[i]);
    }
    const auto index=std::min(static_cast<size_t>(defaultButton),buttons.size())-1;
    Widget defaultWidget=XmMessageBoxGetChild(dialog,children[index]);
    XtVaSetValues(dialog,XmNdefaultButton,defaultWidget,NULL);
    XtAddCallback(dialog,XmNunmapCallback,select,&actions[3]);
    styleDialog(dialog,title);
    XtManageChild(dialog);
    XmProcessTraversal(defaultWidget,XmTRAVERSE_CURRENT);
    while(!selection.done && running)XtAppProcessEvent(context,XtIMXEvent);
    XtRemoveCallback(dialog,XmNunmapCallback,select,&actions[3]);
    XtUnmanageChild(dialog);
    XtDestroyWidget(dialog);
    if(selection.button>=0)return buttons[selection.button];
    if(buttons.size()==1)return buttons.front();
    return std::find(buttons.begin(),buttons.end(),"cancel")!=buttons.end()?"cancel":"other";
}
