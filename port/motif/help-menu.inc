static const char *helpAddress(int id){
    using namespace mushmenu;
    switch(id){
    case ID_HELP_GETTINGSTARTED:return "https://www.gammon.com.au/mushclient/doc/general/starting.html";
    case ID_HELP_CONTENTS:case ID_HELP_INDEX:case ID_HELP_USING:case ID_HELP_DOCUMENTATIONWEBPAGE:
        return "https://www.gammon.com.au/mushclient/doc/";
    case ID_HELP_BUGREPORTSUGGESTION:return "http://www.gammon.com.au/forum/?bbtopic_id=5";
    case ID_HELP_FORUM:return "http://www.gammon.com.au/forum/?bbsection_id=1";
    case ID_HELP_FUNCTIONSWEBPAGE:return "https://www.gammon.com.au/mushclient/functions/";
    case ID_HELP_MUDLISTS:return "http://www.gammon.com.au/links/muds.htm";
    case ID_WEB_PAGE:return "http://www.gammon.com.au/mushclient/";
    case ID_HELP_PLUGINSLIST:return "https://www.gammon.com.au/mushclient/plugins/";
    case ID_HELP_REGULAREXPRESSIONSWEBPAGE:return "https://www.gammon.com.au/mushclient/doc/general/regexp.html";
    default:return nullptr;
    }
}

void scriptFunctions(){
    if(inputToolOpen)return;
    struct Entry {const char *name; const char *signature;};
    static constexpr Entry functions[]={
#include "script_functions.inc"
    };
    Widget dialog=mapDialog(shell,"scriptFunctions","Functions List");
    Widget box=XtVaCreateManagedWidget("functions",xmRowColumnWidgetClass,dialog,NULL);
    Widget filter=mapField(box,"filter","Filter by function name","");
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
        for(const auto &item:functions){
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
