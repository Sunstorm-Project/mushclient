Notepad *findNotepad(const string &title){
    for(auto *pad:notepads)
        if(pad->worldInstance==notepadWorldInstance && !strcasecmp(pad->title.c_str(),title.c_str()))return pad;
    return nullptr;
}

void focusNotepad(const Notepad &pad){
    XtMapWidget(pad.shell);
    XMapRaised(display,XtWindow(pad.shell));
    XmProcessTraversal(pad.editor,XmTRAVERSE_CURRENT);
}

void focusWorldFromNotepad(const Notepad &pad){
    if(!world || pad.worldInstance!=notepadWorldInstance)return;
    XtMapWidget(shell);
    XMapRaised(display,XtWindow(shell));
    XmProcessTraversal(input,XmTRAVERSE_CURRENT);
}

bool writeNotepad(Notepad &pad,const string &path,bool replace,bool remember){
    try{
        if(path.empty() || path.back()=='/')return false;
        string target=Make_Absolute_Path(path.c_str()).str();
        struct stat previous{};bool exists=false;
        resolveSaveTarget(target,exists,previous);
        if(exists && !replace)return false;
        const string text=encoding(getText(pad.editor),nl_langinfo(CODESET),"UTF-8");
        writeArchive(target,text,exists,previous);
        if(remember){pad.path=target;pad.modified=false;}
        return true;
    }catch(CException *error){message(pad.shell,error->what());error->Delete();}
    catch(const std::exception &error){message(pad.shell,error.what());}
    return false;
}

bool saveNotepad(Notepad &pad){
    Widget picker=XmCreateFileSelectionDialog(pad.shell,const_cast<char*>("saveNotepad"),nullptr,0);
    XtUnmanageChild(XmFileSelectionBoxGetChild(picker,XmDIALOG_HELP_BUTTON));
    Widget name=XmFileSelectionBoxGetChild(picker,XmDIALOG_TEXT);
    setText(name,pad.path.empty()?"notes.txt":pad.path);
    styleDialog(picker,"Save Notepad");
    bool saved=false;
    while(dialogAccepted(picker)){
        const string path=getText(name);
        if(path.empty() || path.back()=='/')continue;
        const bool exists=access(path.c_str(),F_OK)==0;
        if(exists && !confirmQuestion(("Replace "+path+"?").c_str(),true))continue;
        saved=writeNotepad(pad,path,exists,true);
        if(saved)break;
    }
    XtDestroyWidget(picker);
    return saved;
}

bool saveNamedNotepad(Notepad &pad,const string &path,bool remember){
    if(!path.empty())return writeNotepad(pad,path,true,remember);
    if(!pad.path.empty())return writeNotepad(pad,pad.path,true,true);
    return saveNotepad(pad);
}

bool confirmNotepadClose(Notepad &pad){
    if(pad.closePromptOpen)return false;
    const bool query=pad.saveMethod==Notepad::SaveMethod::promptIfModified ||
        (pad.saveMethod==Notepad::SaveMethod::defaultPolicy && pad.promptByDefault);
    if(query && pad.modified && XmTextGetLastPosition(pad.editor)>0){
        pad.closePromptOpen=true;
        Widget dialog=mapDialog(pad.shell,"closeNotepad","Save Notepad?");
        setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Save");
        Widget panel=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
        setLabel(XtVaCreateManagedWidget("message",xmLabelWidgetClass,panel,NULL),"Save the changes to this notepad?");
        bool discard=false;
        mapButton(panel,"discard","Discard",[&]{discard=true;XtCallCallbacks(dialog,XmNokCallback,nullptr);});
        styleDialog(dialog,"Save Notepad?");
        const bool accepted=dialogAccepted(dialog);
        XtDestroyWidget(dialog);
        const bool proceed=accepted && (discard || saveNamedNotepad(pad,"",true));
        pad.closePromptOpen=false;
        return proceed;
    }
    return true;
}

bool confirmAllNotepadsClose(){
    const auto pads=notepads;
    for(auto *pad:pads){
        if(std::find(notepads.begin(),notepads.end(),pad)!=notepads.end() && !confirmNotepadClose(*pad))
            return false;
    }
    return true;
}

bool closeNotepad(Notepad &pad,bool query){
    if(pad.closePromptOpen || (query && !confirmNotepadClose(pad)))return false;
    notepads.erase(std::remove(notepads.begin(),notepads.end(),&pad),notepads.end());
    XtDestroyWidget(pad.shell);
    return true;
}

bool closeAllNotepads(){
    const auto pads=notepads;
    for(auto *pad:pads){
        if(std::find(notepads.begin(),notepads.end(),pad)!=notepads.end() && !closeNotepad(*pad,true))
            return false;
    }
    return true;
}

static void applyNotepadGeometry(Notepad &pad,const mushworld::WorldOptions::NotepadPosition &position){
    XtVaSetValues(pad.shell,
        XmNx,static_cast<Position>(std::max(-32768L,std::min(32767L,position.left))),
        XmNy,static_cast<Position>(std::max(-32768L,std::min(32767L,position.top))),
        XmNwidth,static_cast<Dimension>(std::max(1L,std::min(65535L,position.width))),
        XmNheight,static_cast<Dimension>(std::max(1L,std::min(65535L,position.height))),NULL);
}

XFontSet loadStyledFont(const string &name,short size,short style){
    // Build variants with Xsun's installed font families. Accept XLFDs and
    // aliases as well as family names used by portable scripts.
    string family=name.empty()?"dt-interface user":name;
    if(family.front()=='-'){
        const auto start=family.find('-',1);
        const auto end=family.find('-',start+1);
        if(start!=string::npos && end!=string::npos)
            family=family.substr(start+1,end-start-1);
    }
    const string points=size>0?std::to_string(size*10):"*";
    const string weight=style&1?"bold":"medium";
    auto variant=[&](const char *slant,const string &pointSize){
        return "-*-"+family+"-"+weight+"-"+slant+"-*-*-*-"+pointSize+"-*-*-*-*-*-*";
    };
    string candidates[4]={
        variant(style&2?"i":"r",points),
        variant(style&2?"o":"r",points),
        variant(style&2?"i":"r","*"),
        name
    };
    XFontSet font=nullptr;
    for(const auto &candidate:candidates){
        if(installedFont(candidate) && (font=loadFont(candidate.c_str())))break;
    }
    return font;
}

void setNotepadFont(Notepad &pad,const string &name,short size,short style){
    if(!name.empty())pad.fontName=name;
    if(size>0)pad.fontSize=size;
    XFontSet font=loadStyledFont(pad.fontName,pad.fontSize,style);
    applyFontSet(pad.editor,font);
    if(pad.font)XFreeFontSet(display,pad.font);
    pad.font=font;
}

Notepad *note(const string &title,const string &text,bool replace,bool fresh,bool related=true,bool activate=false,
          bool promptByDefault=true){
    const auto instance=related?notepadWorldInstance:0;
    Notepad *pad=!fresh && related?findNotepad(title):nullptr;
    if(!pad){
        Widget editor=nullptr;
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
        pad=new Notepad{this,title,editor,window,instance};
        pad->promptByDefault=promptByDefault;
        notepads.push_back(pad);
        XtAddCallback(window,XmNdestroyCallback,[](Widget,XtPointer data,XtPointer){
            auto *pad=static_cast<Notepad*>(data);
            auto &entries=pad->app->notepads;
            entries.erase(std::remove(entries.begin(),entries.end(),pad),entries.end());
            if(pad->font)XFreeFontSet(pad->app->display,pad->font);
            delete pad;
        },pad);
        XtAddCallback(editor,XmNvalueChangedCallback,[](Widget,XtPointer data,XtPointer){
            static_cast<Notepad*>(data)->modified=true;
        },pad);
        mapButton(actions,"saveNotepad","Save",[this,pad]{saveNamedNotepad(*pad,"",true);});
        mapButton(actions,"saveNotepadAs","Save As...",[this,pad]{saveNotepad(*pad);});
        mapButton(actions,"spellCheckNotepad","Spell Check",[this,pad]{spellCheckNotepad(*pad);});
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
        }
        XtAddEventHandler(editor,KeyPressMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
            const auto &key=event->xkey;
            const auto modifiers=key.state&(ControlMask|Mod1Mask|ShiftMask);
            const auto symbol=XLookupKeysym(&event->xkey,0);
            if(symbol==XK_j && modifiers==ControlMask){
                auto *pad=static_cast<Notepad*>(data);
                pad->app->spellCheckNotepad(*pad);
                *dispatch=False;
                return;
            }
            if(symbol==XK_e && (modifiers==ControlMask || modifiers==(ControlMask|ShiftMask))){
                auto *pad=static_cast<Notepad*>(data);
                pad->app->matchBrace(pad->editor,modifiers&ShiftMask);
                *dispatch=False;
                return;
            }
            if(symbol==XK_space && (key.state&(ControlMask|Mod1Mask|ShiftMask))==(ControlMask|Mod1Mask)){
                auto *pad=static_cast<Notepad*>(data);
                pad->app->focusWorldFromNotepad(*pad);
                *dispatch=False;
            }
        },pad);
        Atom close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
        XtVaSetValues(window,XmNdeleteResponse,XmDO_NOTHING,NULL);
        XmAddWMProtocolCallback(window,close,[](Widget,XtPointer data,XtPointer){
            auto *pad=static_cast<Notepad*>(data);
            pad->app->closeNotepad(*pad,true);
        },pad);
        // CDE can replace geometry requests made before its initial placement.
        XtAddEventHandler(window,StructureNotifyMask,False,[](Widget,XtPointer data,XEvent *event,Boolean *){
            if(event->type!=MapNotify)return;
            auto &pad=*static_cast<Notepad*>(data);
            pad.placed=true;
            if(pad.pendingGeometry){
                applyNotepadGeometry(pad,*pad.pendingGeometry);
                pad.pendingGeometry.reset();
            }
        },pad);
        XtPopup(window,XtGrabNone);
    }
    Widget editor=pad->editor;
    if(replace)setText(editor,encoding(text,"UTF-8",nl_langinfo(CODESET)));
    else if(!text.empty()){
        string local=encoding(text,"UTF-8",nl_langinfo(CODESET));
        XmTextInsert(editor,XmTextGetLastPosition(editor),local.data());
    }
    if(activate)focusNotepad(*pad);
    return pad;
}

void openWorldNotepad(bool seedFromSelection){
    if(!world){note("Notepad","",false,true,false,true);return;}
    const string title="Notepad: "+world->m_mush_name.str();
    string text;
    if(seedFromSelection && !findNotepad(title)){
        if(XmGetFocusWidget(shell)==input){
            char *selected=XmTextGetSelection(input);
            text=encoding(selected?selected:getText(input),nl_langinfo(CODESET),"UTF-8");
            if(selected)XtFree(selected);
        }else text=selectedOutputText();
    }
    note(title,text,false,false,true,true);
}

void editWorldScript(){
    if(!world || world->m_strScriptFilename.IsEmpty())return;
    editWorldSource(world->m_strScriptFilename);
}

void editWorldSource(const CString &filename){
    const string path=Make_Absolute_Path(filename).str();
    if(!world->GetOption("edit_script_with_notepad")){
        const char *editor=getenv("EDITOR");
        launchDesktopHandler(editor&&*editor?editor:"/usr/dt/bin/dtpad",path);
        return;
    }
    for(auto *pad:notepads){
        if(pad->worldInstance==notepadWorldInstance && pad->path==path){
            focusNotepad(*pad);
            return;
        }
    }
    std::ifstream file(path,std::ios::binary);
    if(!file){
        message(shell,"Unable to edit the source file: "+path);
        return;
    }
    const string script(std::istreambuf_iterator<char>(file),{});
    if(file.bad() || script.find('\0')!=string::npos){
        message(shell,"Unable to read the source as text: "+path);
        return;
    }
    Notepad *pad=note(path,script,true,true,true,true);
    pad->path=path;
    pad->modified=false;
}
