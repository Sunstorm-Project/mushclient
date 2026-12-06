static const char *helpAddress(int id){
    using namespace mushmenu;
    switch(id){
    case ID_HELP_GETTINGSTARTED:return "https://www.gammon.com.au/forum/topics/120.html?bbtopic_id=120";
    case ID_HELP_CONTENTS:case ID_HELP_INDEX:case ID_HELP_USING:case ID_HELP_DOCUMENTATIONWEBPAGE:
        return "https://www.gammon.com.au/mushclient/doc/";
    case ID_HELP_BUGREPORTSUGGESTION:return "https://www.gammon.com.au/forum/topics/5.html";
    case ID_HELP_FORUM:return "https://www.gammon.com.au/forum/sections/1.html";
    case ID_HELP_FUNCTIONSWEBPAGE:return "https://www.gammon.com.au/mushclient/functions/";
    case ID_HELP_MUDLISTS:return "http://www.gammon.com.au/links/muds.htm";
    case ID_WEB_PAGE:return "http://www.gammon.com.au/mushclient/";
    case ID_HELP_PLUGINSLIST:return "https://www.gammon.com.au/mushclient/plugins/";
    case ID_HELP_REGULAREXPRESSIONSWEBPAGE:return "https://www.gammon.com.au/mushclient/doc/general/regexp.html";
    default:return nullptr;
    }
}

struct ScriptFunction {const char *name; const char *signature;};
inline static constexpr ScriptFunction scriptFunctionTable[]={
#include "script_functions.inc"
};

void completeFunction(){
    if(!world || inputToolOpen)return;
    auto &editor=world->commandView.editor;
    editor.Read();
    const CString original=editor.text;
    CString search=original;
    int first=editor.first,last=editor.last;
    const CString word=mushworld::GetSelectedFunction(search,first,last);
    if(word.IsEmpty())return;

    std::map<string,string> candidates;
    if(world->m_bTabCompleteFunctions){
        const bool lua=world->m_ScriptEngine && world->m_ScriptEngine->IsLua();
        if(lua){
            for(const auto &name:mushworld::LuaFunctionsSet)candidates.emplace(name,"( )");
            for(const auto &name:mushworld::LuaTablesSet)candidates.emplace(name,"");
        }
        for(const auto &item:scriptFunctionTable)candidates[item.name]=item.signature;
    }
    for(const auto &name:world->m_ExtraShiftTabCompleteItems)candidates.emplace(name,"");

    Widget dialog=mapDialog(shell,"completeFunction","Complete Function");
    Widget fields=XtVaCreateManagedWidget("completion",xmRowColumnWidgetClass,dialog,NULL);
    Widget filter=mapField(fields,"filter","Filter by function name",word.str());
    Widget list=XmCreateScrolledList(fields,const_cast<char*>("completionList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    XtManageChild(list);
    std::vector<decltype(candidates)::const_iterator> matches;
    std::function<void()> refill=[&]{
        CString prefix=mapValue(filter);
        prefix.TrimLeft();prefix.TrimRight();prefix.MakeLower();
        matches.clear();
        XmListDeleteAllItems(list);
        for(auto item=candidates.cbegin();item!=candidates.cend();++item){
            CString name=item->first.c_str();
            name.MakeLower();
            if(name.Left(prefix.GetLength())!=prefix)continue;
            matches.push_back(item);
            XmString text=label(item->first);
            XmListAddItemUnselected(list,text,0);
            XmStringFree(text);
        }
        if(!matches.empty())XmListSelectPos(list,1,False);
        XtSetSensitive(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),!matches.empty());
    };
    XtAddCallback(filter,XmNvalueChangedCallback,[](Widget,XtPointer data,XtPointer){
        (*static_cast<std::function<void()>*>(data))();
    },&refill);
    XtAddCallback(list,XmNdefaultActionCallback,[](Widget,XtPointer data,XtPointer){
        XtCallCallbacks(static_cast<Widget>(data),XmNokCallback,nullptr);
    },dialog);
    styleDialog(dialog,"Complete Function");
    refill();
    inputToolOpen=true;
    const bool accepted=dialogAccepted(dialog,list);
    int *positions=nullptr,count=0;
    const bool selected=accepted && XmListGetSelectedPos(list,&positions,&count);
    const unsigned index=selected?positions[0]-1:matches.size();
    if(positions)XtFree(reinterpret_cast<char*>(positions));
    XtDestroyWidget(dialog);
    inputToolOpen=false;

    if(index>=matches.size())return;
    editor.Read();
    if(editor.text!=original)return;
    const auto &item=*matches[index];
    string replacement=item.first;
    int next=last;
    while(next<original.GetLength() && next-last<30 &&
          std::isspace(static_cast<unsigned char>(original[next])))++next;
    const bool addArguments=!item.second.empty() &&
        (next==original.GetLength() || original[next]!='(' || next-last==30);
    if(addArguments)replacement+=" "+item.second;
    editor.SetSel(first,last);
    editor.ReplaceSel(replacement.c_str());
    if(addArguments){
        const int caret=first+item.first.size()+2;
        editor.SetSel(caret,caret);
    }
    XmProcessTraversal(input,XmTRAVERSE_CURRENT);
}

void scriptHelp(CString topic){
    topic.TrimLeft();
    topic.TrimRight();
    topic.MakeLower();
    static constexpr const char *luaManual="https://www.lua.org/manual/5.1/manual.html";
    static constexpr const char *luaExtensions="https://www.gammon.com.au/mushclient/doc/general/lua.html";
    if(topic=="lua"){openOutputUrl(luaManual);return;}
    const string name=topic.str();
    if(name.compare(0,4,"lua ")==0 && name.size()>4){
        switch(name[4]){
        case 'b': openOutputUrl(name=="lua bc"?luaExtensions:string(luaManual)+"#5.1");return;
        case 'c': openOutputUrl(string(luaManual)+"#5.2");return;
        case 'p': openOutputUrl(string(luaManual)+"#5.3");return;
        case 's': openOutputUrl(string(luaManual)+"#5.4");return;
        case 't': openOutputUrl(string(luaManual)+"#5.5");return;
        case 'm': openOutputUrl(string(luaManual)+"#5.6");return;
        case 'i': openOutputUrl(string(luaManual)+"#5.7");return;
        case 'o': openOutputUrl(string(luaManual)+"#5.8");return;
        case 'd': openOutputUrl(string(luaManual)+"#5.9");return;
        case 'r': case 'u': openOutputUrl(luaExtensions);return;
        }
    }
    if(mushworld::LuaFunctionsSet.count(name)){
        const auto dot=name.find('.');
        const string library=name.substr(0,dot);
        const bool standard=dot==string::npos || library=="string" || library=="table" || library=="math" ||
            library=="io" || library=="os" || library=="debug" || library=="package" || library=="coroutine";
        openOutputUrl(standard?string(luaManual)+"#pdf-"+name:luaExtensions);
        return;
    }
    for(const auto &entry:scriptFunctionTable){
        if(topic.CompareNoCase(entry.name)!=0)continue;
        openOutputUrl(string(helpAddress(mushmenu::ID_HELP_FUNCTIONSWEBPAGE))+entry.name+".html");
        return;
    }
    scriptFunctions(name);
}

void scriptFunctions(const string &initialQuery={}){
    if(inputToolOpen)return;
    using Entry=ScriptFunction;
    Widget dialog=mapDialog(shell,"scriptFunctions","Functions List");
    Widget box=XtVaCreateManagedWidget("functions",xmRowColumnWidgetClass,dialog,NULL);
    Widget filter=mapField(box,"filter","Filter by function name",initialQuery);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("functionList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    XtManageChild(list);
    Widget signature=mapField(box,"signature","Arguments","",3,false);
    std::vector<const Entry*> shown;
    auto selection=[&]() -> const Entry *{
        int *positions=nullptr,count=0;
        if(!XmListGetSelectedPos(list,&positions,&count))return nullptr;
        const unsigned index=positions[0]-1;
        XtFree(reinterpret_cast<char*>(positions));
        return index<shown.size()?shown[index]:nullptr;
    };
    std::function<void()> preview=[&]{
        const auto *item=selection();
        setText(signature,item?string(item->name)+" "+item->signature:"");
    };
    std::function<void()> refill=[&]{
        CString query=mapValue(filter);
        query.MakeLower();
        shown.clear();
        XmListDeleteAllItems(list);
        for(const auto &item:scriptFunctionTable){
            CString name=item.name;
            name.MakeLower();
            if(!query.IsEmpty() && name.Find(query)<0)continue;
            shown.push_back(&item);
            XmString text=label(item.name);XmListAddItemUnselected(list,text,0);XmStringFree(text);
        }
        if(shown.size()==1)XmListSelectPos(list,1,False);
        preview();
    };
    auto call=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    XtAddCallback(filter,XmNvalueChangedCallback,call,&refill);
    XtAddCallback(list,XmNbrowseSelectionCallback,call,&preview);
    Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(actions,"copy","Copy Name",[&]{if(const auto *item=selection())copyEditToolText(item->name);});
    mapButton(actions,"reference","Online Reference",[&]{openOutputUrl(helpAddress(mushmenu::ID_HELP_FUNCTIONSWEBPAGE));});
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Functions List");
    refill();
    inputToolOpen=true;
    dialogAccepted(dialog,filter);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
}

void showTip(){
    if(inputToolOpen)return;
#include "tips.inc"
    constexpr int count=sizeof(tips)/sizeof(tips[0]);
    int index=storedTipsRevision==tipsRevision && nextTipIndex>=0 && nextTipIndex<count
        ? nextTipIndex : 0;
    Widget dialog=mapDialog(shell,"tipOfTheDay","Tip of the Day");
    Widget box=XtVaCreateManagedWidget("tipControls",xmRowColumnWidgetClass,dialog,NULL);
    Widget tip=mapField(box,"tip","Did you know...",tips[index],5,false);
    XtVaSetValues(tip,XmNwordWrap,True,XmNcolumns,56,NULL);
    Widget startup=mapToggle(box,"showStartup","Show Tips on Startup",showStartupTips);
    mapButton(box,"nextTip","Next Tip",[&]{
        index=(index+1)%count;
        setText(tip,encoding(tips[index],"UTF-8",nl_langinfo(CODESET)));
    });
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"OK");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    styleDialog(dialog,"Tip of the Day");
    inputToolOpen=true;
    const bool accepted=dialogAccepted(dialog);
    const bool show=XmToggleButtonGetState(startup);
    XtDestroyWidget(dialog);
    inputToolOpen=false;
    std::map<string,string> values{
        {"Tip_FilePos",std::to_string((index+1)%count)},{"Tip_TimeStamp",tipsRevision}
    };
    if(accepted)values["Tip_StartUp"]=show?"0":"1";
    if(savePreferences(values)){
        nextTipIndex=(index+1)%count;
        storedTipsRevision=tipsRevision;
        if(accepted)showStartupTips=show;
    }
}

const char *contextHelpAddress(Widget widget){
    using namespace mushmenu;
    for(;widget;widget=XtParent(widget)){
        if(widget==input)return "https://www.gammon.com.au/mushclient/doc/general/send.html";
        for(const auto &entry:menuItems){
            const auto &items=entry.second;
            if(std::find(items.begin(),items.end(),widget)==items.end())continue;
            switch(entry.first){
            case ID_GAME_CONFIGURE_TRIGGERS:case ID_DISPLAY_HIGHLIGHTPHRASE:case ID_DISPLAY_MULTILINETRIGGER:
                return "https://www.gammon.com.au/mushclient/doc/general/triggers.html";
            case ID_GAME_CONFIGURE_ALIASES:
                return "https://www.gammon.com.au/mushclient/doc/general/aliases.html";
            case ID_GAME_CONFIGURE_TIMERS:case ID_GAME_RESETALLTIMERS:
                return "https://www.gammon.com.au/mushclient/doc/general/timers.html";
            case ID_GAME_CONFIGURE_SCRIPTING:case ID_GAME_RELOAD_SCRIPT_FILE:case ID_GAME_EDITSCRIPTFILE:
                return "https://www.gammon.com.au/mushclient/doc/general/scripting.html";
            case ID_FILE_LOGSESSION:case ID_GAME_CONFIGURE_LOGGING:
                return "https://www.gammon.com.au/mushclient/doc/general/logging.html";
            case ID_FILE_PLUGINS:case ID_FILE_PLUGINWIZARD:
                return "https://www.gammon.com.au/mushclient/doc/general/plugins.html";
            case ID_GAME_FUNCTIONSLIST:return helpAddress(ID_HELP_FUNCTIONSWEBPAGE);
            default:
                if(const char *address=helpAddress(entry.first))return address;
                break;
            }
        }
        if(widget==shell)break;
    }
    return helpAddress(ID_HELP_CONTENTS);
}

void pickContextHelp(){
    if(!XtIsRealized(shell))return;
    XmString statusText=nullptr;
    XtVaGetValues(fields[0],XmNlabelString,&statusText,NULL);
    setLabel(fields[0],"Select a control for help. Press Escape to cancel.");
    Cursor helpCursor=XCreateFontCursor(display,XC_question_arrow);
    XEvent event{};
    Widget widget=XmTrackingEvent(shell,helpCursor,False,&event);
    XFreeCursor(display,helpCursor);
    if(statusText){
        XtVaSetValues(fields[0],XmNlabelString,statusText,NULL);
        XmStringFree(statusText);
    }
    if(widget && event.type==ButtonRelease)
        openOutputUrl(contextHelpAddress(widget));
}
