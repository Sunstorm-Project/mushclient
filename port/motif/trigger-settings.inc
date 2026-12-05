// Appearance is edited separately so cancelling either dialog leaves the live trigger intact.
struct TriggerAppearance {
    unsigned short match,style,colour,change,clipboard;
    COLORREF foreground,background;
    CString sound;bool inactive;
    explicit TriggerAppearance(const mushworld::CTrigger &t):match(t.iMatch),style(t.iStyle),colour(t.colour),
        change(t.iColourChangeType),clipboard(t.iClipboardArg),foreground(t.iOtherForeground),
        background(t.iOtherBackground),sound(t.sound_to_play),inactive(t.bSoundIfInactive){}
    bool changed(const mushworld::CTrigger &t) const {
        return match!=t.iMatch||style!=t.iStyle||colour!=t.colour||change!=t.iColourChangeType||clipboard!=t.iClipboardArg||
            foreground!=t.iOtherForeground||background!=t.iOtherBackground||sound!=t.sound_to_play||inactive!=bool(t.bSoundIfInactive);
    }
    void apply(mushworld::CTrigger &t) const {
        t.iMatch=match;t.iStyle=style;t.colour=colour;t.iColourChangeType=change;t.iClipboardArg=clipboard;
        t.iOtherForeground=foreground;t.iOtherBackground=background;t.sound_to_play=sound;t.bSoundIfInactive=inactive;
    }
};

std::function<int()> triggerChoice(Widget group,const char *id,const char *caption,const std::vector<string> &labels,unsigned initial){
    Widget menu=XmCreatePulldownMenu(group,const_cast<char*>("choices"),nullptr,0);
    Widget dest=XmCreateOptionMenu(group,const_cast<char*>(id),nullptr,0);std::vector<Widget> buttons;
    for(const auto &text:labels){
        Widget b=XtVaCreateManagedWidget("choice",xmPushButtonWidgetClass,menu,NULL);setLabel(b,text);buttons.push_back(b);
    }
    XtVaSetValues(dest,XmNsubMenuId,menu,XmNmenuHistory,buttons.at(initial<buttons.size()?initial:0),NULL);
    setLabel(XmOptionLabelGadget(dest),caption);XtManageChild(dest);
    return [dest,buttons]{Widget selected=nullptr;XtVaGetValues(dest,XmNmenuHistory,&selected,NULL);
        return int(std::find(buttons.begin(),buttons.end(),selected)-buttons.begin());};
}

void editTriggerAppearance(Widget owner,TriggerAppearance &value){
    using namespace mushworld;
    Widget dialog=mapDialog(owner,"triggerAppearance","Trigger colours, styles and sound");
    Widget cols=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,dialog,XmNorientation,XmHORIZONTAL,NULL);
    Widget match=XtVaCreateManagedWidget("matching",xmRowColumnWidgetClass,cols,NULL);
    Widget output=XtVaCreateManagedWidget("output",xmRowColumnWidgetClass,cols,NULL);
    std::vector<string> ansi={"Any","Black","Red","Green","Yellow","Blue","Magenta","Cyan","White"};
    auto fg=triggerChoice(match,"matchText","Match text colour",ansi,value.match&TRIGGER_MATCH_TEXT?1+((value.match>>4)&7):0);
    auto bg=triggerChoice(match,"matchBack","Match background",ansi,value.match&TRIGGER_MATCH_BACK?1+((value.match>>8)&7):0);
    unsigned tests[]={TRIGGER_MATCH_HILITE,TRIGGER_MATCH_BLINK,TRIGGER_MATCH_INVERSE,TRIGGER_MATCH_UNDERLINE};
    unsigned bits[]={HILITE,BLINK,INVERSE,UNDERLINE};
    const char *captions[]={"Match bold","Match italic","Match inverse","Match underline"};
    std::vector<std::function<int()>> styles;
    for(unsigned i=0;i<4;++i)styles.push_back(triggerChoice(match,"matchStyle",captions[i],{"Any","Off","On"},
        value.match&tests[i]?(value.match&bits[i]?2:1):0));
    Widget sound=mapField(match,"sound","Sound file",value.sound.str());
    Widget inactive=mapToggle(match,"inactive","Play sound only when inactive",value.inactive);
    Widget clip=mapField(match,"clipboard","Copy wildcard to clipboard (0 for none)",std::to_string(value.clipboard));
    std::vector<string> colours={"No change"};
    for(unsigned i=0;i<MAX_CUSTOM;++i)colours.push_back(world->m_strCustomColourName[i].IsEmpty()?
        "Custom "+std::to_string(i+1):world->m_strCustomColourName[i].str());
    colours.push_back("Other");auto colour=triggerChoice(output,"colour","Output colour",colours,value.colour==SAMECOLOUR?0:value.colour+1);
    auto change=triggerChoice(output,"colourChange","Change",{"Text and background","Text only","Background only"},value.change);
    Widget fore=mapField(output,"otherText","Other text colour (#RRGGBB)",formatRgb(value.foreground));
    Widget back=mapField(output,"otherBack","Other background colour (#RRGGBB)",formatRgb(value.background));
    Widget bold=mapToggle(output,"bold","Make bold",value.style&HILITE);
    Widget italic=mapToggle(output,"italic","Make italic",value.style&BLINK);
    Widget underline=mapToggle(output,"underline","Make underline",value.style&UNDERLINE);
    styleDialog(dialog,"Trigger colours, styles and sound");
    while(dialogAccepted(dialog)){
        COLORREF foreground,background;CString arg=mapValue(clip);char *end=nullptr;long wildcard=strtol(arg,&end,10);
        if(arg.IsEmpty()||*end||wildcard<0||wildcard>10){message(dialog,"Choose a clipboard wildcard from 0 to 10.");continue;}
        if(!parseRgb(fore,foreground)||!parseRgb(back,background)){message(dialog,"Enter the other colours as #RRGGBB.");continue;}
        value.clipboard=wildcard;value.foreground=foreground;value.background=background;
        value.sound=mapValue(sound);value.inactive=XmToggleButtonGetState(inactive);
        value.colour=colour()?colour()-1:SAMECOLOUR;value.change=change();
        value.match=0;if(int n=fg())value.match|=TRIGGER_MATCH_TEXT|((n-1)<<4);
        if(int n=bg())value.match|=TRIGGER_MATCH_BACK|((n-1)<<8);
        for(unsigned i=0;i<4;++i)if(int n=styles[i]()){value.match|=tests[i];if(n==2)value.match|=bits[i];}
        value.style=(XmToggleButtonGetState(bold)?HILITE:0)|(XmToggleButtonGetState(italic)?BLINK:0)|
                    (XmToggleButtonGetState(underline)?UNDERLINE:0);break;
    }
    XtDestroyWidget(dialog);
}

void highlightPhrase(){
    if(!world || inputToolOpen)return;
    COLORREF originalFore=world->m_normalcolour[7],originalBack=world->m_normalcolour[0];
    string selected=selectedOutputText();
    auto end=std::min<size_t>(80,selected.find_first_of("\r\n"));
    if(world->m_bUTF_8)
        while(end<selected.size() && (static_cast<unsigned char>(selected[end])&0xc0)==0x80)--end;
    selected.resize(std::min(end,selected.size()));
    if(const auto range=selectedOutputRange();range && telnet){
        auto *line=world->GetOutputLine(range->first.row+1);
        CStyle *style=nullptr;
        POSITION position=nullptr;
        int column=0;
        if(world->FindStyle(line,range->first.column,column,style,position))
            telnet->GetStyleRGB(style,originalFore,originalBack);
    }

    Widget dialog=mapDialog(shell,"highlightPhrase","Highlight Phrase");
    Widget box=XtVaCreateManagedWidget("highlightOptions",xmRowColumnWidgetClass,dialog,NULL);
    Widget phrase=mapField(box,"phrase","Text to highlight",selected);
    XtVaSetValues(phrase,XmNmaxLength,255,NULL);
    Widget wholeWord=mapToggle(box,"wholeWord","Match whole words",true);
    Widget matchCase=mapToggle(box,"matchCase","Match case",false);
    std::vector<string> colours;
    for(unsigned i=0;i<MAX_CUSTOM;++i)
        colours.push_back(world->m_strCustomColourName[i].IsEmpty()?
            "Custom "+std::to_string(i+1):world->m_strCustomColourName[i].str());
    colours.push_back("Other");
    auto colour=triggerChoice(box,"colour","Highlight colour",colours,OTHER_CUSTOM);
    Widget fore=mapField(box,"foreground","Other text colour (#RRGGBB)",formatRgb(originalFore));
    Widget back=mapField(box,"background","Other background colour (#RRGGBB)",formatRgb(originalBack));
    styleDialog(dialog,"Highlight Phrase");
    inputToolOpen=true;
    while(dialogAccepted(dialog,phrase)){
        CString text=mapValue(phrase);
        if(text.IsEmpty()){message(dialog,"The text to highlight cannot be empty.");continue;}
        const auto selectedColour=colour();
        COLORREF foreground=originalFore,background=originalBack;
        if(selectedColour==OTHER_CUSTOM){
            if(!parseRgb(fore,foreground)||!parseRgb(back,background)){
                message(dialog,"Enter the other colours as #RRGGBB.");continue;
            }
            if(foreground==originalFore && background==originalBack){
                message(dialog,"Please choose a different colour than the original one.");continue;
            }
        }
        try{
            world->CreateHighlightTrigger(text,XmToggleButtonGetState(wholeWord),
                XmToggleButtonGetState(matchCase),selectedColour,foreground,background);
            break;
        }catch(CException *error){
            message(dialog,error->what());
            error->Delete();
        }
    }
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}

void multiLineTrigger(){
    if(!world)return;
    CString selection=selectedOutputText().c_str();
    selection=selection.Left(10000);
    selection.Replace("\r","");
    CString shown=mushworld::ConvertToRegularExpression(selection,false,false);
    shown.Replace("\\n","\n");

    Widget dialog=mapDialog(shell,"multiLineTrigger","Multi-Line Trigger");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget expression=mapField(box,"expression","Trigger text",shown.str(),10);
    Widget matchCase=mapToggle(box,"matchCase","Match case",true);
    XmTextSetInsertionPosition(expression,XmTextGetLastPosition(expression));
    styleDialog(dialog,"Multi-Line Trigger");
    while(dialogAccepted(dialog)){
        try{
            world->CreateMultiLineTrigger(mapValue(expression),XmToggleButtonGetState(matchCase));
            break;
        }catch(CException *error){
            message(dialog,error->what());
            error->Delete();
        }catch(const std::invalid_argument &error){
            message(dialog,error.what());
        }
    }
    XtDestroyWidget(dialog);
}

string editTrigger(Widget owner,const string &key){
    using namespace mushworld;
    CTrigger defaults;defaults.colour=SAMECOLOUR;
    defaults.ignore_case=world->m_bDefaultTriggerIgnoreCase;
    defaults.bRegexp=world->m_bDefaultTriggerRegexp;
    defaults.bExpandVariables=world->m_bDefaultTriggerExpandVariables;
    defaults.bKeepEvaluating=world->m_bDefaultTriggerKeepEvaluating;
    defaults.iSequence=world->m_iDefaultTriggerSequence;
    defaults.iSendTo=world->m_iDefaultTriggerSendTo;
    CTrigger *item=&defaults;
    if(!key.empty()&&!world->m_TriggerMap.Lookup(key.c_str(),item))return "";
    if(item->bIncluded||item->bExecutingScript){message(owner,"This trigger is included or executing and cannot be changed.");return key;}
    auto version=item->nUpdateNumber;
    const char *title=key.empty()?"Add Trigger":"Change Trigger";
    Widget dialog=mapDialog(owner,"editTrigger",title);
    Widget columns=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,dialog,XmNorientation,XmHORIZONTAL,NULL);
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,columns,NULL);
    Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,columns,NULL);
    Widget match=mapField(fields,"match","Trigger",item->trigger.str());
    CString original=item->contents,shown=original;shown.Replace("\r\n","\n");
    Widget send=mapField(fields,"send","Send",shown.str(),4);
    Widget name=mapField(fields,"name","Label",item->strLabel.str());
    Widget script=mapField(fields,"script","Script",item->strProcedure.str());
    Widget group=mapField(fields,"group","Group",item->strGroup.str());
    Widget variable=mapField(fields,"variable","Variable",item->strVariable.str());
    Widget sequence=mapField(options,"sequence","Sequence",std::to_string(item->iSequence));
    XtVaSetValues(sequence,XmNcolumns,8,NULL);
    std::vector<Widget> choices;
    Widget dest=sendDestination(options,item->iSendTo,choices);
    std::vector<std::function<bool(CTrigger &,bool)>> flags;
    auto toggle=[&](const char *id,const char *caption,auto member){
        Widget w=mapToggle(options,id,caption,item->*member);
        flags.push_back([w,member](CTrigger &trigger,bool apply){
            bool value=XmToggleButtonGetState(w),changed=bool(trigger.*member)!=value;
            if(apply)trigger.*member=value;
            return changed;
        });
        return w;
    };
    toggle("enabled","Enabled",&CTrigger::bEnabled);
    Widget ignore=toggle("ignoreCase","Ignore case",&CTrigger::ignore_case);
    Widget regex=toggle("regexp","Regular expression",&CTrigger::bRegexp);
    toggle("expand","Expand variables",&CTrigger::bExpandVariables);
    toggle("keep","Keep evaluating",&CTrigger::bKeepEvaluating);
    toggle("once","One shot",&CTrigger::bOneShot);
    toggle("repeat","Repeat on same line",&CTrigger::bRepeat);
    toggle("omitLog","Omit from log",&CTrigger::omit_from_log);
    toggle("omitOutput","Omit from output",&CTrigger::bOmitFromOutput);
    toggle("lowercase","Lower-case wildcards",&CTrigger::bLowercaseWildcard);
    Widget multi=toggle("multiLine","Multi-line trigger",&CTrigger::bMultiLine);
    toggle("temporary","Temporary",&CTrigger::bTemporary);
    mapButton(fields,"convert","Convert to regular expression",[&]{
        if(XmToggleButtonGetState(regex))return;
        setText(match,encoding(ConvertToRegularExpression(mapValue(match)).str(),"UTF-8",nl_langinfo(CODESET)));
        XmToggleButtonSetState(regex,True,False);
    });
    Widget lines=mapField(options,"lines","Lines to match",std::to_string(item->iLinesToMatch));
    XtVaSetValues(lines,XmNcolumns,4,NULL);
    TriggerAppearance appearance(*item);
    mapButton(fields,"appearance","Colours, styles and sound...",[&]{editTriggerAppearance(dialog,appearance);});
    styleDialog(dialog,title);string result=key;
    auto trimmed=[&](Widget w){CString s=mapValue(w);s.TrimLeft();s.TrimRight();return s;};
    while(dialogAccepted(dialog)){
        if(!key.empty()&&(!world->m_TriggerMap.Lookup(key.c_str(),item)||item->nUpdateNumber!=version||item->bIncluded||item->bExecutingScript)){
            message(owner,"This trigger changed while it was being edited. Reopen it to see its current value.");break;
        }
        CString pattern=mapValue(match),contents=mapValue(send),label=trimmed(name),proc=trimmed(script);
        CString grp=trimmed(group),var=trimmed(variable),seq=trimmed(sequence);
        Widget choice=nullptr;XtVaGetValues(dest,XmNmenuHistory,&choice,NULL);
        int target=std::find(choices.begin(),choices.end(),choice)-choices.begin();
        char *end=nullptr;long order=strtol(seq,&end,10);
        if(seq.IsEmpty()||*end||order<0||order>10000||target>=eSendToLast){message(dialog,"Choose a destination and a sequence between 0 and 10000.");continue;}
        bool regular=XmToggleButtonGetState(regex);
        if(pattern.IsEmpty()||(!regular&&pattern.Find("**")>=0)){message(dialog,"Enter a trigger match without adjacent wildcard asterisks.");continue;}
        auto invalid=[](const CString &text,bool multiline){
            for(unsigned char c:text.str())if(c<16&&!(multiline&&(c=='\n'||c=='\r'||c=='\t')))return true;
            return false;
        };
        if(invalid(pattern,false)||invalid(contents,true)){message(dialog,"Match or send text contains an invalid control character.");continue;}
        if((!label.IsEmpty()&&CheckLabel(label))||(!proc.IsEmpty()&&CheckLabel(proc,true))||
           (!var.IsEmpty()&&CheckLabel(var))||(target==eSendToVariable&&var.IsEmpty())){
            message(dialog,"Check the trigger label, script and variable names.");continue;
        }
        CString lineText=trimmed(lines);long lineCount=strtol(lineText,&end,10);
        bool multiline=XmToggleButtonGetState(multi);
        if(lineText.IsEmpty()||*end||lineCount<0||lineCount>MAX_RECENT_LINES||(multiline&&(!regular||lineCount<2))){
            message(dialog,"Check the line count. Multi-line triggers require a regular expression and at least two lines.");continue;
        }
        if(target!=eSendToWorld&&contents.IsEmpty()&&confirmQuestion("The Send field is empty. Return to editing it?"))continue;
        // A timer or script may have removed this trigger while a confirmation dialog was open.
        if(!key.empty()&&(!world->m_TriggerMap.Lookup(key.c_str(),item)||item->nUpdateNumber!=version||item->bIncluded||item->bExecutingScript)){
            message(owner,"This trigger changed while it was being edited.");break;
        }
        if(contents==shown)contents=original;
        else{contents.Replace("\r\n","\n");contents.Replace("\n","\r\n");}
        bool changed=key.empty()||item->trigger!=pattern||item->contents!=contents||item->strLabel!=label||
            item->strProcedure!=proc||item->strVariable!=var||item->strGroup!=grp||item->iSequence!=order||item->iSendTo!=target||item->iLinesToMatch!=lineCount||appearance.changed(*item);
        for(auto &flag:flags)if(flag(*item,false))changed=true;
        if(!changed)break;
        CString lookup=label;lookup.MakeLower();
        if(lookup.IsEmpty()){
            if(!key.empty()&&item->strLabel.IsEmpty())lookup=key.c_str();
            else lookup.Format("*trigger%s",(LPCTSTR)App.GetUniqueString());
        }
        CTrigger *other=nullptr;
        if(world->m_TriggerMap.Lookup(lookup,other)&&other!=item){message(dialog,"This trigger label is already in use.");continue;}
        int modifiers=XmToggleButtonGetState(ignore)?PCRE_CASELESS:0;
        if(world->m_bUTF_8)modifiers|=PCRE_UTF8;
        if(multiline)modifiers|=PCRE_MULTILINE;
        std::unique_ptr<t_regexp> compiled;
        try{compiled.reset(regcomp(regular?pattern:ConvertToRegularExpression(pattern),modifiers));}
        catch(CException *e){message(dialog,e->what());e->Delete();continue;}
        CString warning;
        DISPID procedure=DISPID_UNKNOWN;
        if(!proc.IsEmpty()&&world->GetScriptEngine())procedure=world->GetProcedureDispid(proc,"Trigger",label,warning);
        if(key.empty())item=new CTrigger;
        if(lookup.str()!=key){
            world->m_TriggerMap.SetAt(lookup,item);
            if(!key.empty())world->m_TriggerMap.RemoveKey(key.c_str());
        }
        item->strInternalName=lookup;item->trigger=pattern;item->contents=contents;item->strLabel=label;item->strProcedure=proc;
        item->strGroup=grp;item->strVariable=var;item->iSequence=order;item->iSendTo=target;
        for(auto &flag:flags)flag(*item,true);
        if(item->regexp)compiled->iTimeTaken=item->regexp->iTimeTaken;
        appearance.apply(*item);item->iLinesToMatch=lineCount;
        delete item->regexp;item->regexp=compiled.release();item->dispid=procedure;
        item->nUpdateNumber=App.GetUniqueNumber();world->SortTriggers();
        if(!item->bTemporary)world->SetModifiedFlag();
        result=lookup.str();if(!warning.IsEmpty())message(owner,warning.str());break;
    }
    XtDestroyWidget(dialog);return result;
}

static void triggerFilterInfo(lua_State *L,mushworld::CTrigger *trigger){
    using namespace mushworld;FilterInfo info{L};
    info.number("back_colour",(trigger->iMatch >> 8) & 0x0F);
    info.flag("bold",trigger->iMatch & HILITE);
    info.number("clipboard_arg",trigger->iClipboardArg);
    info.number("colour_change_type",trigger->iColourChangeType);
    info.flag("enabled",trigger->bEnabled);
    info.flag("expand_variables",trigger->bExpandVariables);
    info.text("group",trigger->strGroup.str());
    info.flag("ignore_case",trigger->ignore_case);
    info.flag("inverse",trigger->iMatch & INVERSE);
    info.flag("italic",trigger->iMatch & BLINK);
    info.number("lines_to_match",trigger->iLinesToMatch);
    info.flag("keep_evaluating",trigger->bKeepEvaluating);
    info.flag("make_bold",trigger->iStyle & HILITE);
    info.flag("make_italic",trigger->iStyle & BLINK);
    info.flag("make_underline",trigger->iStyle & UNDERLINE);
    info.text("match",trigger->trigger.str());
    info.flag("match_back_colour",trigger->iMatch & TRIGGER_MATCH_BACK);
    info.flag("match_bold",trigger->iMatch & TRIGGER_MATCH_HILITE);
    info.flag("match_inverse",trigger->iMatch & TRIGGER_MATCH_INVERSE);
    info.flag("match_italic",trigger->iMatch & TRIGGER_MATCH_BLINK);
    info.flag("match_text_colour",trigger->iMatch & TRIGGER_MATCH_TEXT);
    info.flag("match_underline",trigger->iMatch & TRIGGER_MATCH_UNDERLINE);
    info.flag("multi_line",trigger->bMultiLine);
    info.text("name",trigger->strLabel.str());
    info.flag("one_shot",trigger->bOneShot);
    info.flag("omit_from_log",trigger->omit_from_log);
    info.flag("omit_from_output",trigger->bOmitFromOutput);
    info.number("other_text_colour",trigger->iOtherForeground);
    info.number("other_back_colour",trigger->iOtherBackground);
    info.flag("regexp",trigger->bRegexp);
    info.flag("repeat",trigger->bRepeat);
    info.text("script",trigger->strProcedure.str());
    info.text("send",trigger->contents.str());
    info.number("send_to",trigger->iSendTo);
    info.number("sequence",trigger->iSequence);
    info.text("sound",trigger->sound_to_play.str());
    info.flag("sound_if_inactive",trigger->bSoundIfInactive);
    info.flag("lowercase_wildcard",trigger->bLowercaseWildcard);
    info.flag("temporary",trigger->bTemporary);
    info.number("text_colour",(trigger->iMatch >> 4) & 0x0F);
    info.number("user",trigger->iUserOption);
    info.text("variable",trigger->strVariable.str());
    info.number("custom_colour",trigger->colour==SAMECOLOUR?0:trigger->colour+1);
    info.number("invocation_count",trigger->nInvocationCount);
    info.number("times_matched",trigger->nMatched);
    info.flag("included",trigger->bIncluded);
    if(time_t matched=trigger->tWhenMatched.GetTime()){
        char stamp[128];struct tm tm;
        if(localtime_r(&matched,&tm)&&strftime(stamp,sizeof stamp,"%x %X",&tm))info.text("when_matched",stamp);
    }
    info.flag("script_valid",trigger->dispid!=DISPID_UNKNOWN);
    if(auto *rx=trigger->regexp){
        info.number("match_count",rx->m_iCount);info.text("last_match",rx->m_sTarget);
        if(!rx->m_program)info.number("execution_error",rx->m_iExecutionError);
        if(App.m_iCounterFrequency)info.number("execution_time",double(rx->iTimeTaken)/App.m_iCounterFrequency);
        info.number("match_attempts",rx->m_iMatchAttempts);
    }
}

void triggerSettings(){
    if(world)patternSettings("Trigger","Triggers","triggers",XML_TRIGGERS,world->m_TriggerMap,world->m_TriggerArray,world->m_TriggerRevMap,
        world->m_enable_triggers,world->m_bUseDefaultTriggers,defaultTriggersFile,world->m_strTriggersFilter,
        &mushworld::CTrigger::trigger,&Client::editTrigger,triggerFilterInfo,&mushworld::WorldOptions::SortTriggers,
        &mushworld::WorldOptions::DeleteTrigger,&mushworld::WorldOptions::Save_One_Trigger_XML);
}

bool usesDefaultTriggers() const{return world&&world->m_bUseDefaultTriggers&&!defaultTriggersFile.empty();}
