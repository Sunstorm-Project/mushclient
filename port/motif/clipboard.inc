// X selection ownership avoids the Motif 1.2 clipboard store's global lock.
struct ClipboardPayload {
    string local,utf8,html;
};
inline static std::map<Widget,ClipboardPayload> ownedClipboard;

static Atom clipboardTarget(Display *d,const char *name){
    return XmInternAtom(d,const_cast<char*>(name),False);
}

static void clipboardDestroyed(Widget owner,XtPointer,XtPointer){
    ownedClipboard.erase(owner);
}

static void clipboardLost(Widget owner,Atom *){
    XtRemoveCallback(owner,XmNdestroyCallback,clipboardDestroyed,nullptr);
    ownedClipboard.erase(owner);
}

static Boolean convertClipboard(Widget owner,Atom *,Atom *target,Atom *type,
                                 XtPointer *value,unsigned long *length,int *format){
    const auto entry=ownedClipboard.find(owner);
    if(entry==ownedClipboard.end())return False;
    const auto &data=entry->second;
    Display *d=XtDisplay(owner);
    const Atom targets=clipboardTarget(d,"TARGETS"),utf8=clipboardTarget(d,"UTF8_STRING");
    const Atom compound=clipboardTarget(d,"COMPOUND_TEXT"),text=clipboardTarget(d,"TEXT");
    const Atom html=clipboardTarget(d,"text/html");
    if(*target==targets){
        const Atom supported[]={targets,XA_STRING,utf8,text,compound,html};
        *length=XtNumber(supported)-(data.html.empty()?1:0);
        *value=XtMalloc(*length*sizeof(Atom));
        std::memcpy(*value,supported,*length*sizeof(Atom));
        *type=XA_ATOM;*format=32;
        return True;
    }
    *format=8;
    if(*target==compound || *target==text){
        char *local=const_cast<char*>(data.local.c_str());
        XTextProperty property{};
        if(XmbTextListToTextProperty(d,&local,1,*target==compound?XCompoundTextStyle:XStdICCTextStyle,&property)<0)
            return False;
        *type=property.encoding;*format=property.format;*length=property.nitems;
        *value=XtMalloc(*length?*length:1);
        if(*length)std::memcpy(*value,property.value,*length);
        if(property.value)XFree(property.value);
        return True;
    }
    const string *bytes=nullptr;
    if(*target==utf8)bytes=&data.utf8;
    else if(*target==XA_STRING)bytes=&data.local;
    else if(*target==html && !data.html.empty())bytes=&data.html;
    if(!bytes || bytes->size()>std::numeric_limits<Cardinal>::max())return False;
    *length=bytes->size();
    *value=XtMalloc(*length?*length:1);
    if(*length)std::memcpy(*value,bytes->data(),*length);
    *type=*target;
    return True;
}

bool writeClipboard(const CString &text,bool utf8,bool html=false){
    if(!XtIsRealized(shell))return false;
    ClipboardPayload data;
    data.local=utf8?encoding(text.str(),"UTF-8",nl_langinfo(CODESET)):text.str();
    data.utf8=utf8?text.str():encoding(text.str(),nl_langinfo(CODESET),"UTF-8");
    if(html)data.html=data.utf8;
    if(!XtOwnSelection(shell,clipboardTarget(display,"CLIPBOARD"),CurrentTime,convertClipboard,
        clipboardLost,nullptr))return false;
    if(ownedClipboard.find(shell)==ownedClipboard.end())
        XtAddCallback(shell,XmNdestroyCallback,clipboardDestroyed,nullptr);
    ownedClipboard[shell]=std::move(data);
    return true;
}

bool clipboard(CString &text,bool utf8){
    if(!XtIsRealized(shell))return false;
    const Atom selection=clipboardTarget(display,"CLIPBOARD");
    const Window owner=XGetSelectionOwner(display,selection);
    if(owner==None){
        // Motif applications can leave saved clipboard data after they exit.
        const Window window=XtWindow(shell);
        if(XmClipboardStartRetrieve(display,window,CurrentTime)!=XmClipboardSuccess)return false;
        const char *formats[]={utf8?"UTF8_STRING":"STRING","STRING"};
        bool ok=false;
        for(const char *format:formats){
            unsigned long size=0,copied=0;long privateId=0;
            auto *name=const_cast<char*>(format);
            if(XmClipboardInquireLength(display,window,name,&size)!=XmClipboardSuccess)continue;
            vector<char> bytes(size+1,0);
            if(XmClipboardRetrieve(display,window,name,bytes.data(),size,&copied,&privateId)!=XmClipboardSuccess)continue;
            while(copied && bytes[copied-1]==0)--copied;
            string value(bytes.data(),copied);
            if(utf8 && strcmp(format,"UTF8_STRING"))value=encoding(value,nl_langinfo(CODESET),"UTF-8");
            text=value.c_str();ok=true;break;
        }
        XmClipboardEndRetrieve(display,window);
        return ok;
    }
    const auto local=ownedClipboard.find(XtWindowToWidget(display,owner));
    if(local!=ownedClipboard.end()){
        text=(utf8?local->second.utf8:local->second.local).c_str();
        return true;
    }

    if(readingClipboard)return false;
    struct PendingSelection {
        bool ready=false,received=false;
        Atom type=None;
        string bytes;
    };
    const auto receive=[](Widget,XtPointer state,Atom *,Atom *type,XtPointer value,unsigned long *length,int *format){
        auto &result=*static_cast<PendingSelection*>(state);
        result.received=*type!=XT_CONVERT_FAIL && *type!=None && *format==8;
        if(result.received && value)result.bytes.assign(static_cast<char*>(value),*length);
        if(value)XtFree(static_cast<char*>(value));
        result.type=*type;
        result.ready=true;
    };
    const Atom utf8Atom=clipboardTarget(display,"UTF8_STRING"),compound=clipboardTarget(display,"COMPOUND_TEXT");
    const Atom targets[]={utf8Atom,compound,XA_STRING};
    readingClipboard=true;
    struct Restore { bool &reading;~Restore(){reading=false;} } restore{readingClipboard};
    for(Atom target:targets){
        PendingSelection result;
        XtGetSelectionValue(shell,selection,target,receive,&result,CurrentTime);
        while(!result.ready)XtAppProcessEvent(context,XtIMXEvent|XtIMTimer);
        if(!result.received)continue;
        while(!result.bytes.empty() && result.bytes.back()==0)result.bytes.pop_back();
        if(result.type==compound){
            XTextProperty property{reinterpret_cast<unsigned char*>(result.bytes.data()),compound,8,result.bytes.size()};
            char **items=nullptr;int count=0;
            if(XmbTextPropertyToTextList(display,&property,&items,&count)<0)continue;
            result.bytes.clear();
            for(int i=0;i<count;++i){if(i)result.bytes+='\n';result.bytes+=items[i];}
            if(items)XFreeStringList(items);
        }
        const char *source=result.type==utf8Atom?"UTF-8":nl_langinfo(CODESET);
        text=encoding(result.bytes,source,utf8?"UTF-8":nl_langinfo(CODESET)).c_str();
        return true;
    }
    return false;
}

bool readingClipboard=false;

void copyCommand(bool cut){
    char *selected=XmTextGetSelection(input);
    if(!selected)return;
    const bool copied=writeClipboard(selected,false);
    XtFree(selected);
    if(copied && cut){
        XmTextPosition first,last;
        if(XmTextGetSelectionPosition(input,&first,&last))
            XmTextReplace(input,first,last,const_cast<char*>(""));
    }
}

void pasteCommand(){
    auto *doc=world.get();
    if(doc){
        auto &editor=doc->commandView.editor;
        editor.Read();
        const CString original=editor.text;
        const int first=editor.first,last=editor.last;
        CString text;
        if(clipboard(text,doc->m_bUTF_8) && world.get()==doc)editor.ReplaceRange(first,last,text,original);
        return;
    }
    const string original=getText(input);
    XmTextPosition first,last;
    if(!XmTextGetSelectionPosition(input,&first,&last))first=last=XmTextGetInsertionPosition(input);
    CString text;
    if(clipboard(text,false) && !world && getText(input)==original)
        XmTextReplace(input,first,last,const_cast<char*>(static_cast<LPCTSTR>(text)));
}
