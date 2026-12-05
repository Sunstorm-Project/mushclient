void focusWorldFromNotepad(const Notepad &pad){
    if(!world || pad.worldInstance!=notepadWorldInstance)return;
    XtMapWidget(shell);
    XMapRaised(display,XtWindow(shell));
    XmProcessTraversal(input,XmTRAVERSE_CURRENT);
}

void saveNotepad(Notepad &pad){
    Widget picker=XmCreateFileSelectionDialog(pad.shell,const_cast<char*>("saveNotepad"),nullptr,0);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    Widget name=XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT);
    setText(name,pad.path.empty()?"notes.txt":pad.path);
    styleDialog(picker,"Save Notepad");
    while(dialogAccepted(picker)){
        const string path=getText(name);
        if(path.empty() || path.back()=='/')continue;
        try{
            string target=Make_Absolute_Path(path.c_str()).str();
            struct stat previous{};bool exists=false;
            resolveSaveTarget(target,exists,previous);
            if(exists && !confirmQuestion(("Replace "+target+"?").c_str(),true))continue;
            const string text=encoding(getText(pad.editor),nl_langinfo(CODESET),"UTF-8");
            writeArchive(target,text,exists,previous);
            pad.path=target;
            pad.modified=false;
            break;
        }catch(CException *error){message(picker,error->what());error->Delete();}
        catch(const std::exception &error){message(picker,error.what());}
    }
    XtDestroyWidget(picker);
}

void note(const string &title,const string &text,bool replace,bool fresh,bool related=true,bool activate=false){
    const auto instance=related?notepadWorldInstance:0;
    const string key=std::to_string(instance)+":"+title;
    const auto existing=notepads.find(key);
    Widget editor=existing==notepads.end()?nullptr:existing->second;
    if(fresh||!editor){
        Widget window=XtVaCreatePopupShell("notepad",topLevelShellWidgetClass,shell,
            XtNtitle,title.c_str(),XtNwidth,600,XtNheight,400,NULL);
        Widget panel=XtVaCreateManagedWidget("form",xmFormWidgetClass,window,NULL);
        Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,panel,
            XmNorientation,XmHORIZONTAL,XmNbottomAttachment,XmATTACH_FORM,
            XmNleftAttachment,XmATTACH_FORM,NULL);
        Arg args[1];XtSetArg(args[0],XmNeditMode,XmMULTI_LINE_EDIT);
        editor=XmCreateScrolledText(panel,const_cast<char*>("notepadText"),args,1);
        Widget scroller=XtParent(editor);
        XtVaSetValues(scroller,XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,
            XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_WIDGET,XmNbottomWidget,actions,NULL);
        inheritFont(editor,true);
        XtManageChild(editor);
        auto *pad=new Notepad{this,key,editor,window,instance};
        notepads[key]=editor;
        XtAddCallback(window,XmNdestroyCallback,[](Widget,XtPointer data,XtPointer){
            auto *pad=static_cast<Notepad*>(data);
            auto &entries=pad->app->notepads;
            auto entry=entries.find(pad->key);
            if(entry!=entries.end() && entry->second==pad->editor)entries.erase(entry);
            delete pad;
        },pad);
        XtAddCallback(editor,XmNvalueChangedCallback,[](Widget,XtPointer data,XtPointer){
            static_cast<Notepad*>(data)->modified=true;
        },pad);
        mapButton(actions,"saveNotepad","Save...",[this,pad]{saveNotepad(*pad);});
        if(related){
            mapButton(actions,"flipToWorld","Return to World",[this,pad]{focusWorldFromNotepad(*pad);});
            mapButton(actions,"sendToCommand","Copy Selection to Command Line",[this,pad]{
                if(!world || pad->worldInstance!=notepadWorldInstance)return;
                char *selection=XmTextGetSelection(pad->editor);
                if(!selection)return;
                CString text=encoding(selection,nl_langinfo(CODESET),"UTF-8").c_str();
                XtFree(selection);
                if(!world->commandView.CheckTyping(world.get(),text)){
                    world->SetCommand(text);
                    focusWorldFromNotepad(*pad);
                }
            });
            XtAddEventHandler(editor,KeyPressMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
                const auto &key=event->xkey;
                if(XLookupKeysym(&event->xkey,0)==XK_space && (key.state&(ControlMask|Mod1Mask|ShiftMask))==(ControlMask|Mod1Mask)){
                    auto *pad=static_cast<Notepad*>(data);
                    pad->app->focusWorldFromNotepad(*pad);
                    *dispatch=False;
                }
            },pad);
        }
        Atom close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
        XtVaSetValues(window,XmNdeleteResponse,XmDO_NOTHING,NULL);
        XmAddWMProtocolCallback(window,close,[](Widget window,XtPointer data,XtPointer){
            auto *pad=static_cast<Notepad*>(data);
            if(!pad->modified || pad->app->confirmQuestion("Discard unsaved notepad text?",true))
                XtDestroyWidget(window);
        },pad);
        XtPopup(window,XtGrabNone);
    }else if(activate){
        Widget window=editor;
        while(!XtIsShell(window))window=XtParent(window);
        XtMapWidget(window);
        XMapRaised(display,XtWindow(window));
    }
    if(replace)setText(editor,encoding(text,"UTF-8",nl_langinfo(CODESET)));
    else if(!text.empty()){
        string local=encoding(text,"UTF-8",nl_langinfo(CODESET));
        XmTextInsert(editor,XmTextGetLastPosition(editor),local.data());
    }
    if(activate)XmProcessTraversal(editor,XmTRAVERSE_CURRENT);
}

void openWorldNotepad(bool seedFromSelection){
    if(!world){note("Notepad","",false,true,false,true);return;}
    const string title="Notepad: "+world->m_mush_name.str();
    const string key=std::to_string(notepadWorldInstance)+":"+title;
    string text;
    if(seedFromSelection && !notepads.count(key)){
        if(XmGetFocusWidget(shell)==input){
            char *selected=XmTextGetSelection(input);
            text=encoding(selected?selected:getText(input),nl_langinfo(CODESET),"UTF-8");
            if(selected)XtFree(selected);
        }else text=selectedOutputText();
    }
    note(title,text,false,false,true,true);
}
