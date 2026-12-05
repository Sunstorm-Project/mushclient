static string attributeRgb(COLORREF colour){
    char text[8];
    snprintf(text,sizeof text,"#%02X%02X%02X",unsigned(GetRValue(colour)),
        unsigned(GetGValue(colour)),unsigned(GetBValue(colour)));
    return text;
}

static string attributeColour(unsigned flags,unsigned colour){
    static constexpr const char *ansi[]={"Black","Red","Green","Yellow","Blue","Magenta","Cyan","White"};
    switch(flags&COLOURTYPE){
    case COLOUR_CUSTOM:return "Custom";
    case COLOUR_RGB:return attributeRgb(colour);
    default:
        if(colour<8)return ansi[colour];
        if(colour<256)return attributeRgb(xterm_256_colours[colour]);
        return "Unknown";
    }
}

static string attributeFlags(unsigned flags){
    string result;
    for(const auto &flag:std::initializer_list<std::pair<unsigned,const char*>>{
        {HILITE,"Bold"},{UNDERLINE,"Underline"},{BLINK,"Italic"},{STRIKEOUT,"Strikeout"},{INVERSE,"Inverse"},{CHANGED,"Modified by a trigger"}}){
        if(!(flags&flag.first))continue;
        if(!result.empty())result+=", ";
        result+=flag.second;
    }
    return result.empty()?"None":result;
}

string lineAttributeReport(CLine &line,int row){
    string report="Line "+std::to_string(row+1)+" ("+std::to_string(line.m_nLineNumber)+")\n";
    for(const auto &flag:std::initializer_list<std::pair<unsigned,const char*>>{
        {COMMENT,"Note"},{USER_INPUT,"User input"},{LOG_LINE,"Log"},{BOOKMARK,"Bookmark"}}){
        if(line.flags&flag.first)report+=string(flag.second)+"\n";
    }
    if(line.hard_return)report+="End of paragraph\n";
    report+="Length: "+std::to_string(line.len)+"\nText: "+string(line.text,line.len)+"\n\n";
    size_t offset=0;
    for(POSITION pos=line.styleList.GetHeadPosition();pos;){
        CStyle *style=line.styleList.GetNext(pos);
        COLORREF foreground,background;
        telnet->GetStyleRGB(style,foreground,background);
        report+="Offset "+std::to_string(offset)+", length "+std::to_string(style->iLength)+
            ", foreground "+attributeRgb(foreground)+", background "+attributeRgb(background)+"\n";
        report+="  "+attributeFlags(style->iFlags)+"\n";
        if(style->pAction){
            const auto &action=*style->pAction;
            const char *kind="MXP action";
            switch(style->iFlags&ACTIONTYPE){
            case ACTION_SEND:kind="Send to MUD";break;
            case ACTION_HYPERLINK:kind="Hyperlink";break;
            case ACTION_PROMPT:kind="Send to command window";break;
            }
            report+="  "+string(kind)+": "+action.m_strAction.str()+"\n";
            if(!action.m_strHint.IsEmpty())report+="  Hint: "+action.m_strHint.str()+"\n";
            if(!action.m_strVariable.IsEmpty())report+="  Variable: "+action.m_strVariable.str()+"\n";
        }
        offset+=style->iLength;
    }
    return report;
}

void showTextAttributes(){
    if(inputToolOpen || !telnet)return;
    const auto selection=selectedOutputRange();
    if(!selection)return;
    const auto start=selection->first;
    CLine *line=world->GetOutputLine(start.row+1);
    CStyle *style=nullptr;
    POSITION position=nullptr;
    int column=0;
    if(!line || start.column>=size_t(line->len) ||
        !world->FindStyle(line,int(start.column)+1,column,style,position)){
        message(shell,"Cannot find style of this character");
        return;
    }
    COLORREF foreground,background;
    telnet->GetStyleRGB(style,foreground,background);
    size_t end=start.column+1;
    while(world->m_bUTF_8 && end<size_t(line->len) &&
            (static_cast<unsigned char>(line->text[end])&0xc0)==0x80)++end;
    const string character(line->text+start.column,end-start.column);
    const string report=lineAttributeReport(*line,start.row);
    const string title="Line Information - "+world->m_mush_name.str();

    Widget dialog=mapDialog(shell,"textAttributes","Text Attributes");
    Widget box=XtVaCreateManagedWidget("textAttributeFields",xmRowColumnWidgetClass,dialog,NULL);
    mapField(box,"attributeCharacter","Character",character,1,false);
    auto addColour=[&](const char *name,const char *caption,unsigned raw,COLORREF rgb){
        Widget row=XtVaCreateManagedWidget(name,xmRowColumnWidgetClass,box,
            XmNorientation,XmHORIZONTAL,NULL);
        const string stored=attributeColour(style->iFlags,raw);
        const string rendered=attributeRgb(rgb);
        mapField(row,"colour",caption,stored==rendered?stored:stored+" "+rendered,1,false);
        if(outputColours){
            Widget swatch=XtVaCreateManagedWidget("swatch",xmLabelWidgetClass,row,
                XmNwidth,24,XmNheight,24,XmNrecomputeSize,False,XmNbackground,outputColours->pixel(rgb),NULL);
            setLabel(swatch,"");
        }
    };
    addColour("foreground","Text colour",style->iForeColour,foreground);
    addColour("background","Background colour",style->iBackColour,background);
    if((style->iFlags&COLOURTYPE)==COLOUR_CUSTOM && style->iForeColour<MAX_CUSTOM)
        mapField(box,"customColour","Custom colour",world->m_strCustomColourName[style->iForeColour].str(),1,false);
    mapField(box,"attributeFlags","Style",attributeFlags(style->iFlags),1,false);
    bool showReport=false;
    mapButton(box,"lineInformation","Line Information",[&]{
        showReport=true;
        XtCallCallbacks(dialog,XmNokCallback,nullptr);
    });
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Text Attributes");
    inputToolOpen=true;
    dialogAccepted(dialog);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
    if(showReport)note(title,report,false,false,true,true,false);
}
