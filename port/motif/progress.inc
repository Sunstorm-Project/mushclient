class MotifProgressDialog : public mushworld::NativeProgressDialog {
public:
    MotifProgressDialog(Widget parent,XtAppContext app,unsigned &openCount,const char *title)
        : context(app),count(openCount),display(XtDisplay(parent)) {
        dialog=XmCreateMessageDialog(parent,const_cast<char*>("scriptProgress"),nullptr,0);
        XtVaSetValues(dialog,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,
            XmNautoUnmanage,False,NULL);
        for(unsigned child:{XmDIALOG_OK_BUTTON,XmDIALOG_HELP_BUTTON,XmDIALOG_SYMBOL_LABEL})
            XtUnmanageChild(XmMessageBoxGetChild(dialog,child));
        Widget work=XtVaCreateManagedWidget("progress",xmRowColumnWidgetClass,dialog,NULL);
        Widget frame=XtVaCreateManagedWidget("progressFrame",xmFrameWidgetClass,work,
            XmNshadowType,XmSHADOW_IN,NULL);
        bar=XtVaCreateManagedWidget("progressBar",xmDrawingAreaWidgetClass,frame,
            XmNwidth,252,XmNheight,14,NULL);
        percent=XtVaCreateManagedWidget("percentage",xmLabelWidgetClass,work,NULL);
        XtVaGetValues(bar,XmNforeground,&foreground,XmNbackground,&background,NULL);
        XtAddCallback(dialog,XmNcancelCallback,Cancel,this);
        popup=XtParent(dialog);
        close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
        XtVaSetValues(popup,XmNdeleteResponse,XmDO_NOTHING,NULL);
        XmAddWMProtocolCallback(popup,close,Cancel,this);
        XtAddCallback(bar,XmNexposeCallback,OnExpose,this);
        XtAddCallback(dialog,XmNdestroyCallback,Destroyed,this);
        ++count;
        styleDialog(dialog,encoding(title,"UTF-8",nl_langinfo(CODESET)));
        XtManageChild(dialog);
        Refresh();
    }
    ~MotifProgressDialog() override {
        if(dialog){
            // Xt may defer widget destruction until the Lua caller's event
            // callback returns. Detach callbacks before deleting the userdata.
            XtRemoveCallback(dialog,XmNdestroyCallback,Destroyed,this);
            XtRemoveCallback(dialog,XmNcancelCallback,Cancel,this);
            XtRemoveCallback(bar,XmNexposeCallback,OnExpose,this);
            XmRemoveWMProtocolCallback(popup,close,Cancel,this);
            --count;
            XtDestroyWidget(dialog);
        }
        if(gc)XFreeGC(display,gc);
    }

protected:
    void Refresh() override {
        if(!dialog)return;
        XmString text=label(encoding(status.str(),"UTF-8",nl_langinfo(CODESET)));
        XtVaSetValues(dialog,XmNmessageString,text,NULL);
        XmStringFree(text);
        setLabel(percent,std::to_string(Percent())+"%");
        Paint();
        XFlush(display);
    }

    void PumpMessages() override {
        // Repaint and accept Cancel while Lua is busy. Leave sockets and
        // timers for the outer event loop so they cannot re-enter Lua here.
        while(dialog && (XtAppPending(context)&XtIMXEvent))
            XtAppProcessEvent(context,XtIMXEvent);
    }

private:
    XtAppContext context;
    unsigned &count;
    Display *display;
    Widget dialog=nullptr,popup=nullptr,bar=nullptr,percent=nullptr;
    Atom close=None;
    GC gc=nullptr;
    Pixel foreground=0,background=0;

    static void Cancel(Widget,XtPointer data,XtPointer){
        static_cast<MotifProgressDialog*>(data)->cancelled=true;
    }
    static void OnExpose(Widget,XtPointer data,XtPointer){
        static_cast<MotifProgressDialog*>(data)->Paint();
    }
    static void Destroyed(Widget,XtPointer data,XtPointer){
        auto &progress=*static_cast<MotifProgressDialog*>(data);
        progress.dialog=nullptr;
        --progress.count;
    }

    void Paint(){
        if(!dialog || !XtIsRealized(bar))return;
        Window window=XtWindow(bar);
        if(!gc)gc=XCreateGC(display,window,0,nullptr);
        if(!gc)return;
        Dimension width,height;
        XtVaGetValues(bar,XmNwidth,&width,XmNheight,&height,NULL);
        XSetForeground(display,gc,background);
        XFillRectangle(display,window,gc,0,0,width,height);
        XSetForeground(display,gc,foreground);
        XFillRectangle(display,window,gc,0,0,unsigned(width)*Percent()/100,height);
    }
};
