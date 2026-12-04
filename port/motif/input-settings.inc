// Controls and document fields from the Auto Say and Keypad world property pages.
void autoSaySettings(){
    if(!world)return;
    auto &d=*world;
    Widget dialog=mapDialog(shell,"autoSaySettings","Auto Say");
    Widget box=XtVaCreateManagedWidget("settings",xmRowColumnWidgetClass,dialog,NULL);
    Widget enabled=mapToggle(box,"enabled","Enable Auto Say",d.m_bEnableAutoSay);
    Widget prefix=mapField(box,"prefix","Auto Say string",d.m_strAutoSayString.str());
    Widget override=mapField(box,"override","Override prefix",d.m_strOverridePrefix.str());
    Widget macros=mapToggle(box,"excludeMacros","Exclude macros",d.m_bExcludeMacros);
    Widget nonAlpha=mapToggle(box,"excludeNonAlpha","Only Auto Say lines beginning with a letter or digit",d.m_bExcludeNonAlpha);
    Widget evaluate=mapToggle(box,"evaluate","Re-evaluate after adding the Auto Say string",d.m_bReEvaluateAutoSay);
    styleDialog(dialog,"Auto Say");
    while(dialogAccepted(dialog)){
        CString say=mapValue(prefix),escape=mapValue(override);
        bool on=XmToggleButtonGetState(enabled),skipMacros=XmToggleButtonGetState(macros),
             skipNonAlpha=XmToggleButtonGetState(nonAlpha),again=XmToggleButtonGetState(evaluate);
        if(on&&say.IsEmpty()){message(dialog,"Your Auto Say string cannot be blank.");continue;}
        if(d.m_strAutoSayString!=say || d.m_strOverridePrefix!=escape || d.m_bEnableAutoSay!=on ||
           d.m_bExcludeMacros!=skipMacros || d.m_bExcludeNonAlpha!=skipNonAlpha || d.m_bReEvaluateAutoSay!=again){
            d.m_strAutoSayString=say;d.m_strOverridePrefix=escape;d.m_bEnableAutoSay=on;
            d.m_bExcludeMacros=skipMacros;d.m_bExcludeNonAlpha=skipNonAlpha;d.m_bReEvaluateAutoSay=again;
            d.SetModifiedFlag();
        }
        break;
    }
    XtDestroyWidget(dialog);
}

void keypadSettings(){
    if(!world)return;
    using namespace mushworld;
    struct Key {const char *label;int plain,control;};
    const Key keys[]={
        {"7",eKeypad_7,eCtrl_Keypad_7},{"8",eKeypad_8,eCtrl_Keypad_8},{"9",eKeypad_9,eCtrl_Keypad_9},
        {"4",eKeypad_4,eCtrl_Keypad_4},{"5",eKeypad_5,eCtrl_Keypad_5},{"6",eKeypad_6,eCtrl_Keypad_6},
        {"1",eKeypad_1,eCtrl_Keypad_1},{"2",eKeypad_2,eCtrl_Keypad_2},{"3",eKeypad_3,eCtrl_Keypad_3},
        {"0",eKeypad_0,eCtrl_Keypad_0},{".",eKeypad_Dot,eCtrl_Keypad_Dot},{"+",eKeypad_Plus,eCtrl_Keypad_Plus},
        {"/",eKeypad_Slash,eCtrl_Keypad_Slash},{"*",eKeypad_Star,eCtrl_Keypad_Star},{"-",eKeypad_Dash,eCtrl_Keypad_Dash}
    };
    Widget dialog=mapDialog(shell,"keypadSettings","Keypad");
    Widget box=XtVaCreateManagedWidget("settings",xmRowColumnWidgetClass,dialog,NULL);
    Widget enabled=mapToggle(box,"enabled","Enable keypad",world->m_keypad_enable);
    Widget control=mapToggle(box,"control","Control key",false);
    CString draft[eKeypad_Max_Items];
    std::copy_n(world->m_keypad,eKeypad_Max_Items,draft);
    Widget fields[XtNumber(keys)],row=nullptr;
    for(size_t i=0;i<XtNumber(keys);++i){
        if(i%3==0)row=XtVaCreateManagedWidget("row",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
        fields[i]=mapField(row,("key"+std::to_string(keys[i].plain)).c_str(),keys[i].label,draft[keys[i].plain].str());
        XtVaSetValues(fields[i],XmNcolumns,12,NULL);
    }
    bool ctrl=false;
    auto saveFields=[&]{
        for(size_t i=0;i<XtNumber(keys);++i)draft[ctrl?keys[i].control:keys[i].plain]=mapValue(fields[i]);
    };
    std::function<void()> switchBank=[&]{
        saveFields();ctrl=XmToggleButtonGetState(control);
        for(size_t i=0;i<XtNumber(keys);++i)
            setText(fields[i],encoding(draft[ctrl?keys[i].control:keys[i].plain].str(),"UTF-8",nl_langinfo(CODESET)));
    };
    auto change=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    XtAddCallback(control,XmNvalueChangedCallback,change,&switchBank);
    styleDialog(dialog,"Keypad");
    if(dialogAccepted(dialog)){
        saveFields();bool on=XmToggleButtonGetState(enabled);
        if(world->m_keypad_enable!=on || !std::equal(draft,draft+eKeypad_Max_Items,world->m_keypad)){
            world->m_keypad_enable=on;std::copy_n(draft,eKeypad_Max_Items,world->m_keypad);
            world->SetModifiedFlag();
        }
    }
    XtRemoveCallback(control,XmNvalueChangedCallback,change,&switchBank);
    XtDestroyWidget(dialog);
}
