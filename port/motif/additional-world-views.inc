// Each view owns only native widgets and its viewport. The world, Lua
// environment, telnet parser, history and output lines stay with Client.
struct AdditionalWorldView {
    Client &client;
    Widget shell=nullptr,form=nullptr,draw=nullptr,bar=nullptr,input=nullptr;
    GC gc=nullptr;
    OutputImageCache background,foreground;
    unsigned number;
    int top=0,rows=1,previousCount=0;
    AdditionalWorldView(Client &owner,unsigned ordinal):client(owner),number(ordinal){}
    ~AdditionalWorldView(){
        if(gc)XFreeGC(client.display,gc);
        if(shell){
            client.unregisterAcceleratorDispatcher(shell);
            XtDestroyWidget(shell);
        }
    }
};
std::vector<std::unique_ptr<AdditionalWorldView>> additionalViews;
unsigned nextViewNumber=2;
Widget commandViewOverride=nullptr;

Widget editorForShell(Widget owner) const{
    if(owner!=shell)
        for(const auto &view:additionalViews)
            if(view->shell==owner)return view->input;
    return input;
}

void titleAdditionalView(AdditionalWorldView &view,const string &caption){
    const string title=caption+" ["+std::to_string(view.number)+"]";
    XtVaSetValues(view.shell,XtNtitle,title.c_str(),XtNiconName,title.c_str(),NULL);
}

void redrawAdditionalView(AdditionalWorldView &view,bool follow){
    if(!XtIsRealized(view.draw))return;
    const auto bounds=outputTextRect(view.draw);
    view.rows=std::max(1L,(bounds.bottom-bounds.top)/std::max(1,lineHeight));
    const int count=total();
    const int maximum=std::max(0,count-view.rows);
    view.top=follow?maximum:std::clamp(view.top,0,maximum);
    view.previousCount=count;
    XtVaSetValues(view.bar,XmNminimum,0,XmNmaximum,std::max(count,view.rows),
        XmNsliderSize,view.rows,XmNpageIncrement,view.rows,XmNvalue,view.top,NULL);
    XClearArea(display,XtWindow(view.draw),0,0,0,0,True);
}

void redrawAdditionalViews(){
    for(auto &view:additionalViews)
        redrawAdditionalView(*view,!outputPaused && view->top+view->rows>=view->previousCount);
}

void clearAdditionalViews(){
    if(focusedCommandView!=input)focusedCommandView=nullptr;
    if(focusedOutputView!=draw)focusedOutputView=nullptr;
    additionalViews.clear();
    syncActiveView();
    scheduleWorldFocus();
}

void closeAdditionalView(AdditionalWorldView &view){
    if(sendingFromAdditionalView())return;
    if(focusedCommandView==view.input)focusedCommandView=nullptr;
    if(focusedOutputView==view.draw)focusedOutputView=nullptr;
    syncActiveView();
    const auto found=std::find_if(additionalViews.begin(),additionalViews.end(),
        [&view](const auto &entry){return entry.get()==&view;});
    if(found!=additionalViews.end())additionalViews.erase(found);
    scheduleWorldFocus();
}

void openAdditionalView(){
    if(!world || !running)return;
    auto owned=std::make_unique<AdditionalWorldView>(*this,nextViewNumber++);
    auto &view=*owned;
    view.shell=XtVaAppCreateShell(nullptr,"MUSHclient",applicationShellWidgetClass,display,
        XtNwidth,700,XtNheight,520,XtNminWidth,350,XtNminHeight,220,NULL);
    view.form=XtVaCreateManagedWidget("worldView",xmFormWidgetClass,view.shell,NULL);
    Widget panes=XtVaCreateManagedWidget("panes",xmPanedWindowWidgetClass,view.form,
        XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,
        XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,NULL);
    Widget output=XtVaCreateManagedWidget("output",xmFormWidgetClass,panes,XmNpaneMinimum,100,NULL);
    view.bar=XtVaCreateManagedWidget("scrollback",xmScrollBarWidgetClass,output,
        XmNorientation,XmVERTICAL,XmNrightAttachment,XmATTACH_FORM,
        XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,NULL);
    view.draw=XtVaCreateManagedWidget("drawing",xmDrawingAreaWidgetClass,output,
        XmNbackground,BlackPixelOfScreen(XtScreen(view.shell)),
        XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_WIDGET,XmNrightWidget,view.bar,
        XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,NULL);
    view.input=XtVaCreateManagedWidget("command",xmTextWidgetClass,panes,
        XmNeditMode,XmSINGLE_LINE_EDIT,NULL);
    inheritFont(view.input,true);

    XtAddCallback(view.draw,XmNexposeCallback,[](Widget,XtPointer data,XtPointer){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        auto &client=view.client;
        client.paintWorldView(view.draw,view.form,view.gc,view.top,view.rows,
                              view.background,view.foreground,false);
    },&view);
    XtAddCallback(view.draw,XmNresizeCallback,[](Widget widget,XtPointer data,XtPointer){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        view.client.redrawAdditionalView(view,view.top+view.rows>=view.previousCount);
        view.client.scheduleOutputResizeNotification(widget);
    },&view);
    auto scroll=[](Widget,XtPointer data,XtPointer value){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        view.top=static_cast<XmScrollBarCallbackStruct*>(value)->value;
        view.client.redrawAdditionalView(view,false);
    };
    XtAddCallback(view.bar,XmNvalueChangedCallback,scroll,&view);
    XtAddCallback(view.bar,XmNdragCallback,scroll,&view);
    XtAddEventHandler(view.draw,ButtonPressMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        if(event->xbutton.button!=Button4 && event->xbutton.button!=Button5)return;
        view.top+=event->xbutton.button==Button4?-3:3;
        view.client.redrawAdditionalView(view,false);
        *dispatch=False;
    },&view);
    for(Widget pane : {view.input,view.draw})
        XtAddEventHandler(pane,KeyPressMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
            auto &view=*static_cast<AdditionalWorldView*>(data);
            auto &client=view.client;
            const KeySym key=XLookupKeysym(&event->xkey,0);
            const unsigned modifiers=event->xkey.state&(ControlMask|ShiftMask|Mod1Mask);
            if(client.hasCustomAccelerator(key,modifiers))return;
            int top=view.top;
            if((modifiers==0 || modifiers==ControlMask) && key==XK_Prior)top-=view.rows;
            else if((modifiers==0 || modifiers==ControlMask) && key==XK_Next)top+=view.rows;
            else if(modifiers==ControlMask && key==XK_Home)top=0;
            else if(modifiers==ControlMask && key==XK_End)top=client.total();
            else if(modifiers==ControlMask && key==XK_Up)--top;
            else if(modifiers==ControlMask && key==XK_Down)++top;
            else return;
            view.top=top;
            client.redrawAdditionalView(view,false);
            *dispatch=False;
        },&view);
    watchCommandKeys(view.input);
    XtAddCallback(view.input,XmNactivateCallback,[](Widget widget,XtPointer data,XtPointer){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        if(view.client.world && view.client.running)view.client.sendInput(widget);
    },&view);
    XtVaSetValues(view.shell,XmNdeleteResponse,XmDO_NOTHING,NULL);
    const Atom close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
    XmAddWMProtocolCallback(view.shell,close,[](Widget,XtPointer data,XtPointer){
        auto &view=*static_cast<AdditionalWorldView*>(data);
        view.client.closeAdditionalView(view);
    },&view);

    additionalViews.push_back(std::move(owned));
    registerAcceleratorDispatcher(view.shell);
    updateWorldTitle();
    XtRealizeWidget(view.shell);
    for(Widget widget : {view.shell,view.draw,view.input})watchWorldFocus(widget);
    view.gc=XCreateGC(display,XtWindow(view.draw),0,nullptr);
    redrawAdditionalView(view,true);
    XmProcessTraversal(view.input,XmTRAVERSE_CURRENT);
}
