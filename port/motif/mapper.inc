// Game menu controls for the original speedwalk recorder.
string lastMapAction,lastMapReverse;
Widget mapperBox=nullptr;
std::function<void()> updateMapper;

Widget mapDialog(Widget parent,const char *name,const char *title){
    Widget dialog=XmCreatePromptDialog(parent,const_cast<char*>(name),nullptr,0);
    for(unsigned char child:{XmDIALOG_SELECTION_LABEL,XmDIALOG_TEXT,XmDIALOG_HELP_BUTTON})
        XtUnmanageChild(XmSelectionBoxGetChild(dialog,child));
    XmString caption=label(title);
    XtVaSetValues(dialog,XmNdialogTitle,caption,NULL);
    XmStringFree(caption);
    return dialog;
}
Widget mapField(Widget parent,const char *name,const char *caption,const string &value,int rows=1,bool editable=true){
    setLabel(XtVaCreateManagedWidget("label",xmLabelWidgetClass,parent,XmNalignment,XmALIGNMENT_BEGINNING,NULL),caption);
    Widget field=XtVaCreateManagedWidget(name,xmTextWidgetClass,parent,XmNcolumns,40,XmNrows,rows,
        XmNeditMode,rows>1?XmMULTI_LINE_EDIT:XmSINGLE_LINE_EDIT,XmNeditable,editable?True:False,NULL);
    setText(field,encoding(value,"UTF-8",nl_langinfo(CODESET)));
    return field;
}
CString mapValue(Widget field){
    return CString(encoding(getText(field),nl_langinfo(CODESET),"UTF-8").c_str());
}
Widget mapToggle(Widget parent,const char *name,const char *caption,bool initial){
    Widget toggle=XtVaCreateManagedWidget(name,xmToggleButtonWidgetClass,parent,XmNset,initial?True:False,NULL);
    setLabel(toggle,caption);
    return toggle;
}
Widget mapButton(Widget parent,const char *name,const char *caption,std::function<void()> action){
    Widget button=XtVaCreateManagedWidget(name,xmPushButtonWidgetClass,parent,NULL);
    setLabel(button,caption);
    auto *fn=new std::function<void()>(std::move(action));
    XtAddCallback(button,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){(*static_cast<std::function<void()>*>(p))();},fn);
    XtAddCallback(button,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){delete static_cast<std::function<void()>*>(p);},fn);
    return button;
}
void mapperComment(){
    Widget dialog=mapDialog(shell,"mapComment","Map Comment");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget field=mapField(box,"comment","Comment","");
    XtVaSetValues(field,XmNmaxLength,100,NULL);
    styleDialog(dialog,"Map Comment");
    while(dialogAccepted(dialog)){
        CString value=mapValue(field);value.TrimLeft();value.TrimRight();
        if(value.IsEmpty()||strpbrk(value,"{}")){message(dialog,"Enter a comment without braces.");continue;}
        world->m_strMapList.AddTail("{"+value+"}");
        world->DrawMappingStatusLine();
        break;
    }
    XtDestroyWidget(dialog);
}
void mapperSpecial(Widget parent){
    Widget dialog=mapDialog(parent,"mapSpecial","Special Map Movement");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget forward=mapField(box,"action","Action",lastMapAction);
    Widget reverse=mapField(box,"reverse","Reverse",lastMapReverse);
    Widget send=mapToggle(box,"send","Send to MUD",true);
    styleDialog(dialog,"Special Map Movement");
    while(dialogAccepted(dialog)){
        CString action=mapValue(forward),back=mapValue(reverse);
        action.TrimLeft();action.TrimRight();back.TrimLeft();back.TrimRight();
        if((action.IsEmpty()&&back.IsEmpty())||strpbrk(action,"{}()/\\")||strpbrk(back,"{}()/\\")){
            message(dialog,"Enter an action or reverse action. Neither may contain braces, parentheses or slashes.");
            continue;
        }
        lastMapAction=action.str();lastMapReverse=back.str();
        if(XmToggleButtonGetState(send)&&!action.IsEmpty()){
            struct Restore { bool &flag;bool old;~Restore(){flag=old;} } restore{world->m_bMapping,world->m_bMapping};
            world->m_bMapping=false;
            world->SendMsg(action,world->m_display_my_input,false,world->LoggingInput());
        }
        world->AddToMapper(action,back);
        break;
    }
    XtDestroyWidget(dialog);
}
void mapperAlias(Widget parent,const CString &route){
    Widget dialog=mapDialog(parent,"routeAlias","Add alias");
    Widget box=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,dialog,NULL);
    Widget match=mapField(box,"match","Alias","");
    Widget response=mapField(box,"response","Send",route.str(),3);
    Widget name=mapField(box,"name","Label","");
    styleDialog(dialog,"Add alias");
    while(dialogAccepted(dialog)){
        long result=world->AddAlias(mapValue(name),mapValue(match),mapValue(response),mapperFlags::eEnabled|mapperFlags::eAliasSpeedWalk,"");
        if(result==mushworld::eOK)break;
        message(dialog,"Unable to add alias (error "+std::to_string(result)+").");
    }
    XtDestroyWidget(dialog);
}
void mapperDialog(){
    if(mapperBox)return;
    auto &d=*world;
    bool previous=d.m_bMapping;
    Widget dialog=mapperBox=mapDialog(shell,"mapper","Mapper");
    Widget box=XtVaCreateManagedWidget("controls",xmRowColumnWidgetClass,dialog,NULL);
    Widget enabled=mapToggle(box,"enabled","Enabled",previous||d.m_strMapList.IsEmpty());
    Widget forward=mapField(box,"forwards","Current route","",2,false);
    Widget reverse=mapField(box,"backwards","Reverse route","",2,false);
    Widget failure=mapField(box,"failure","Failure message",d.m_strMappingFailure.str(),2);
    Widget regexp=mapToggle(box,"regexp","Regular Expression",d.m_bMapFailureRegexp);
    Widget backtracks=mapToggle(box,"backtracks","Remove Backtracks",d.m_bRemoveMapReverses);
    auto row=[&](){return XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);};
    Widget actions=row();
    std::vector<Widget> needRoute;
    mapButton(actions,"special","Special Move...",[&]{mapperSpecial(dialog);updateMapper();});
    needRoute.push_back(mapButton(actions,"removeLast","Remove Last",[&]{d.DeleteLastMapItem();updateMapper();}));
    needRoute.push_back(mapButton(actions,"removeAll","Remove All...",[&]{
        if(d.GetMappingCount()>1&&!confirmQuestion(mushworld::CFormat("Remove existing %ld directions from the map?",d.GetMappingCount())))return;
        d.DeleteAllMapItems();updateMapper();
    }));
    actions=row();
    needRoute.push_back(mapButton(actions,"return","Take Reverse Route",[&]{
        d.SendMsg(d.DoEvaluateSpeedwalk(mapValue(reverse)),d.m_display_my_input,true,d.LoggingInput());
    }));
    needRoute.push_back(mapButton(actions,"make","Make Alias...",[&]{mapperAlias(dialog,mapValue(forward));}));
    needRoute.push_back(mapButton(actions,"makeReverse","Make Reverse Alias...",[&]{mapperAlias(dialog,mapValue(reverse));}));
    actions=row();
    mapButton(actions,"edit","Edit Failure Message...",[&]{
        Widget editor=mapDialog(dialog,"editFailure","Edit mapping failure 'match' text");
        Widget field=mapField(editor,"edit","Failure message",mapValue(failure).str(),5);
        styleDialog(editor,"Edit mapping failure 'match' text");
        if(dialogAccepted(editor))setText(failure,getText(field));
        XtDestroyWidget(editor);
    });
    Widget convert=mapButton(actions,"convert","Convert to Regular Expression",[&]{
        CString value=mapValue(failure);
        if(value.Find("**")!=-1){message(dialog,"Remove consecutive asterisks before converting the match text.");return;}
        setText(failure,encoding(mushworld::ConvertToRegularExpression(value).str(),"UTF-8",nl_langinfo(CODESET)));
        XmToggleButtonSetState(regexp,True,True);
    });
    XtAddCallback(regexp,XmNvalueChangedCallback,[](Widget w,XtPointer p,XtPointer){
        XtSetSensitive(static_cast<Widget>(p),!XmToggleButtonGetState(w));
    },convert);
    XtSetSensitive(convert,!d.m_bMapFailureRegexp);
    long lastCount=-1;
    updateMapper=[&]{
        if(lastCount==d.GetMappingCount())return;
        lastCount=d.GetMappingCount();
        CString route=d.CalculateSpeedWalkString();
        setText(forward,encoding(route.str(),"UTF-8",nl_langinfo(CODESET)));
        setText(reverse,encoding(d.DoReverseSpeedwalk(route).str(),"UTF-8",nl_langinfo(CODESET)));
        for(auto button:needRoute)XtSetSensitive(button,!d.m_strMapList.IsEmpty());
    };
    d.m_bMapping=true;
    updateMapper();styleDialog(dialog,"Mapper");
    bool accepted=false;
    while(dialogAccepted(dialog)){
        CString value=mapValue(failure);bool regex=XmToggleButtonGetState(regexp);
        if(regex&&!value.IsEmpty()){
            try{std::unique_ptr<mushregexp::t_regexp> check(mushregexp::regcomp(value,d.m_bUTF_8?PCRE_UTF8:0));}
            catch(CException *e){message(dialog,e->what());e->Delete();continue;}
        }
        if(d.m_strMappingFailure!=value||bool(d.m_bMapFailureRegexp)!=regex)d.SetModifiedFlag();
        d.m_strMappingFailure=value;d.m_bMapFailureRegexp=regex;
        d.m_bRemoveMapReverses=XmToggleButtonGetState(backtracks);
        d.m_bMapping=XmToggleButtonGetState(enabled);accepted=true;break;
    }
    updateMapper={};mapperBox=nullptr;XtDestroyWidget(dialog);
    if(!accepted){
        d.m_bMapping=previous;
        if(!previous&&d.m_strMapList.IsEmpty())
            d.m_bMapping=confirmQuestion("Mapping was canceled. Enable mapping now?");
    }
}
