// Button order follows IDR_MAINFRAME, IDR_GAME_TOOLBAR and IDR_ACTIVITY_TOOLBAR.
Widget toolbarArea=nullptr;
std::array<Widget,4> toolbarGroups{};
static constexpr int toolbarButtonWidth=26,toolbarButtonHeight=26;
static constexpr int toolbarMarginWidth=2,toolbarMarginHeight=1,toolbarSpacing=2;
std::array<Widget,10> worldButtons{};
Widget toolbarConnection=nullptr,toolbarForward=nullptr,toolbarBackward=nullptr;
bool toolbarConnected=false;
inline static std::array<bool,3> toolbarVisible{true,true,true};

static int toolbarIndex(int id){
    using namespace mushmenu;
    switch(id){
    case ID_VIEW_TOOLBAR:return 0;
    case ID_VIEW_GAME_TOOLBAR:return 1;
    case ID_VIEW_ACTIVITYTOOLBAR:return 2;
    default:return -1;
    }
}

Widget toolbarRow(Widget parent,const char *name){
    return XtVaCreateManagedWidget(name,xmRowColumnWidgetClass,parent,
        XmNorientation,XmHORIZONTAL,XmNpacking,XmPACK_NONE,XmNspacing,toolbarSpacing,
        XmNmarginWidth,toolbarMarginWidth,XmNmarginHeight,toolbarMarginHeight,
        XmNresizeWidth,False,XmNresizeHeight,False,NULL);
}

void toolbarCommand(Widget row,const char *name,const char *title,int id,bool toggle=false){
    auto binding=std::make_unique<Binding>(Binding{this,id});
    Widget button=XtVaCreateManagedWidget(name,toggle?xmToggleButtonWidgetClass:xmPushButtonWidgetClass,row,
        XmNtraversalOn,False,NULL);
    setLabel(button,title);
    inheritFont(button);
    XtAddCallback(button,toggle?XmNvalueChangedCallback:XmNactivateCallback,
        [](Widget,XtPointer data,XtPointer){
            auto &entry=*static_cast<Binding*>(data);
            entry.app->command(entry.command);
        },binding.get());
    bindings.push_back(std::move(binding));
    menuItems[id].push_back(button);
}

Client *toolbarWorld(unsigned index){
    if(windows){
        for(const auto &entry:windows->clients)
            if(entry->running && entry->world && index--==0)return entry.get();
        return nullptr;
    }
    return index==0 && world?this:nullptr;
}

void refreshToolbarActions(){
    if(!toolbarArea)return;
    if(toolbarConnected!=(fd>=0)){
        toolbarConnected=fd>=0;
        setLabel(toolbarConnection,toolbarConnected?"Disconnect":"Connect");
    }
    XtSetSensitive(toolbarConnection,fd>=0 || !address.empty());
    const bool canFind=world && !outputFindText.empty();
    XtSetSensitive(toolbarForward,canFind);
    XtSetSensitive(toolbarBackward,canFind);
    updateToolbarActivity();
}

XtIntervalId toolbarLayoutWatch=0;
void scheduleToolbarLayout(){
    if(toolbarLayoutWatch || !toolbarArea || !XtIsManaged(toolbarArea))return;
    toolbarLayoutWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
        auto &client=*static_cast<Client*>(data);
        client.toolbarLayoutWatch=0;
        client.layoutToolbarGroups();
    },this);
}
bool layingOutToolbarGroups=false;
void layoutToolbarGroups(){
    if(layingOutToolbarGroups || !toolbarArea || !XtIsManaged(toolbarArea) || !toolbarGroups.back())return;
    struct LayoutScope {
        bool &active;
        explicit LayoutScope(bool &flag):active(flag){active=true;}
        ~LayoutScope(){active=false;}
    } scope(layingOutToolbarGroups);
    Dimension available=0;
    XtVaGetValues(form,XmNwidth,&available,NULL);
    constexpr int gap=6;
    int x=0,y=0,rowHeight=0;
    struct Placement {Widget group;int x,y,width,height;};
    std::array<Placement,4> placements{};
    size_t used=0;
    for(Widget group:toolbarGroups){
        if(!XtIsManaged(group))continue;
        WidgetList children=nullptr;
        Cardinal count=0;
        XtVaGetValues(group,XmNchildren,&children,XmNnumChildren,&count,NULL);
        const int items=std::count_if(children,children+count,[](Widget button){return XtIsManaged(button);});
        const int width=2*toolbarMarginWidth+items*toolbarButtonWidth+std::max(0,items-1)*toolbarSpacing;
        const int height=2*toolbarMarginHeight+toolbarButtonHeight;
        if(x && x+width>available){
            y+=rowHeight;
            x=0;
            rowHeight=0;
        }
        placements[used++]={group,x,y,width,height};
        x+=width+gap;
        rowHeight=std::max(rowHeight,height);
    }
    const int height=std::max(1,y+rowHeight);
    XtVaSetValues(toolbarArea,XmNheight,height,NULL);
    for(size_t i=0;i<used;++i){
        const auto &item=placements[i];
        XtVaSetValues(item.group,XmNleftAttachment,XmATTACH_FORM,XmNleftOffset,item.x,
            XmNrightAttachment,XmATTACH_FORM,XmNrightOffset,std::max(0,int(available)-item.x-item.width),
            XmNtopAttachment,XmATTACH_FORM,XmNtopOffset,item.y,
            XmNbottomAttachment,XmATTACH_FORM,XmNbottomOffset,height-item.y-item.height,NULL);
        WidgetList buttons=nullptr;
        Cardinal count=0;
        XtVaGetValues(item.group,XmNchildren,&buttons,XmNnumChildren,&count,NULL);
        int buttonX=toolbarMarginWidth;
        for(Cardinal index=0;index<count;++index){
            Widget button=buttons[index];
            if(!XtIsManaged(button))continue;
            XtConfigureWidget(button,buttonX,toolbarMarginHeight,toolbarButtonWidth,toolbarButtonHeight,0);
            buttonX+=toolbarButtonWidth+toolbarSpacing;
        }
    }
}

void updateToolbarVisibility(){
    static constexpr unsigned toggleForGroup[]={0,1,1,2};
    bool visible=false;
    for(unsigned i=0;i<toolbarGroups.size();++i){
        const bool show=toolbarVisible[toggleForGroup[i]] && (i!=3 || toolbarWorld(0));
        if(show){XtManageChild(toolbarGroups[i]);visible=true;}
        else XtUnmanageChild(toolbarGroups[i]);
    }
    if(visible)XtManageChild(toolbarArea);
    else XtUnmanageChild(toolbarArea);
    if(paned)XtVaSetValues(paned,XmNtopWidget,visible?toolbarArea:menuBar,NULL);
    if(visible)scheduleToolbarLayout();
}

void toggleToolbar(unsigned index){
    unsigned mask=0;
    for(unsigned i=0;i<toolbarVisible.size();++i)
        if(toolbarVisible[i]!=(i==index))mask|=1U<<i;
    if(!savePreference("SolarisToolbarMask",std::to_string(mask))){refreshMenus();return;}
    toolbarVisible[index]=!toolbarVisible[index];
    auto update=[](Client &client){client.updateToolbarVisibility();client.refreshMenus();};
    if(windows)for(auto &entry:windows->clients)update(*entry);
    else update(*this);
}

void toolbarStatusHint(Widget button){
    XtAddEventHandler(button,EnterWindowMask|LeaveWindowMask,False,[](Widget w,XtPointer data,XEvent *event,Boolean*){
        auto &client=*static_cast<Client*>(data);
        if(event->type==LeaveNotify){setLabel(client.fields[3],"");return;}
        XmString labelText=nullptr;
        XtVaGetValues(w,XmNlabelString,&labelText,NULL);
        char *text=nullptr;
        if(labelText && XmStringGetLtoR(labelText,XmFONTLIST_DEFAULT_TAG,&text)){
            setLabel(client.fields[3],text);
            XtFree(text);
        }
        if(labelText)XmStringFree(labelText);
    },this);
}

void buildToolbars(){
    using namespace mushmenu;
    toolbarArea=XtVaCreateManagedWidget("toolbars",xmFormWidgetClass,form,
        XmNtopAttachment,XmATTACH_WIDGET,XmNtopWidget,menuBar,XmNleftAttachment,XmATTACH_FORM,
        XmNrightAttachment,XmATTACH_FORM,XmNresizePolicy,XmRESIZE_NONE,XmNheight,1,NULL);
    XtAddEventHandler(toolbarArea,StructureNotifyMask,False,[](Widget,XtPointer data,XEvent *event,Boolean*){
        if(event->type==ConfigureNotify)static_cast<Client*>(data)->scheduleToolbarLayout();
    },this);
    Widget file=toolbarGroups[0]=toolbarRow(toolbarArea,"fileToolbar");
    Widget settings=toolbarGroups[1]=toolbarRow(toolbarArea,"worldSettingsToolbar");
    Widget tools=toolbarGroups[2]=toolbarRow(toolbarArea,"worldActionsToolbar");
    Widget activity=toolbarGroups[3]=toolbarRow(toolbarArea,"activityToolbar");

    toolbarCommand(file,"newWorld","New",ID_FILE_NEW);
    toolbarCommand(file,"openWorld","Open",ID_FILE_OPEN);
    toolbarCommand(file,"saveWorld","Save",ID_FILE_SAVE);
    toolbarCommand(file,"printWorld","Print",ID_FILE_PRINT_WORLD);
    toolbarCommand(file,"notepad","Notepad",ID_EDIT_NOTESWORKAREA);
    toolbarCommand(file,"cut","Cut",ID_EDIT_CUT);
    toolbarCommand(file,"copy","Copy",ID_EDIT_COPY);
    toolbarCommand(file,"paste","Paste",ID_EDIT_PASTE);
    toolbarCommand(file,"about","About",ID_APP_ABOUT);
    mapButton(file,"help","Context Help",[this]{pickContextHelp();});

    toolbarCommand(settings,"wrap","Wrap",ID_GAME_WRAPLINES,true);
    toolbarCommand(settings,"log","Log",ID_FILE_LOGSESSION,true);
    toolbarConnection=mapButton(settings,"connection","Connect",[this]{
        command(fd>=0?ID_CONNECTION_DISCONNECT:ID_CONNECTION_CONNECT);
    });
    toolbarCommand(settings,"preferences","World",ID_GAME_PREFERENCES);
    toolbarCommand(settings,"triggers","Triggers",ID_GAME_CONFIGURE_TRIGGERS);
    toolbarCommand(settings,"aliases","Aliases",ID_GAME_CONFIGURE_ALIASES);
    toolbarCommand(settings,"timers","Timers",ID_GAME_CONFIGURE_TIMERS);
    toolbarCommand(settings,"output","Output",ID_GAME_CONFIGURE_OUTPUT);
    toolbarCommand(settings,"commands","Commands",ID_GAME_CONFIGURE_COMMANDS);
    toolbarCommand(settings,"scripting","Scripting",ID_GAME_CONFIGURE_SCRIPTING);

    toolbarCommand(tools,"notes","Notes",ID_GAME_CONFIGURE_NOTES);
    toolbarCommand(tools,"variables","Variables",ID_GAME_CONFIGURE_VARIABLES);
    toolbarCommand(tools,"resetTimers","Reset Timers",ID_GAME_RESETALLTIMERS);
    toolbarCommand(tools,"reloadScript","Reload Script",ID_GAME_RELOAD_SCRIPT_FILE);
    toolbarCommand(tools,"autoSay","Auto Say",ID_GAME_AUTOSAY,true);
    toolbarCommand(tools,"freeze","Freeze",ID_DISPLAY_FREEZEOUTPUT,true);
    toolbarCommand(tools,"find","Find",ID_DISPLAY_FIND);
    toolbarForward=mapButton(tools,"findNext","Next",[this]{
        outputFindBackwards=false;findOutputAgain();
    });
    toolbarBackward=mapButton(tools,"findPrevious","Previous",[this]{
        outputFindBackwards=true;findOutputAgain();
    });

    for(unsigned i=0;i<worldButtons.size();++i){
        string title=std::to_string((i+1)%10);
        worldButtons[i]=mapButton(activity,("world"+title).c_str(),title.c_str(),[this,i]{
            auto *target=toolbarWorld(i);
            if(!target)return;
            XMapRaised(target->display,XtWindow(target->shell));
            XmProcessTraversal(target->input,XmTRAVERSE_CURRENT);
        });
    }
}

std::vector<Pixmap> toolbarPixmaps;
std::array<Pixmap,30> activityPixmaps{};
std::array<Pixmap,10> currentActivityPixmaps{};

Pixmap toolbarPixmap(Widget button,const unsigned char *tile,const COLORREF *colours,unsigned background){
    Pixel paper,ink,topShadow,bottomShadow;
    XtVaGetValues(button,XmNbackground,&paper,XmNforeground,&ink,
        XmNtopShadowColor,&topShadow,XmNbottomShadowColor,&bottomShadow,NULL);
    const Window drawable=XtWindow(shell);
    const Pixmap image=XCreatePixmap(display,drawable,16,15,DefaultDepthOfScreen(XtScreen(shell)));
    GC paint=XCreateGC(display,image,0,nullptr);
    XSetForeground(display,paint,paper);
    XFillRectangle(display,image,paint,0,0,16,15);
    XPoint points[16][240];
    int counts[16]{};
    for(short y=0;y<15;++y){
        for(short x=0;x<16;++x){
            const unsigned byte=tile[y*8+x/2];
            const unsigned index=x%2?byte&15:byte>>4;
            if(index!=background)points[index][counts[index]++]={x,y};
        }
    }
    for(unsigned i=0;i<16;++i){
        if(!counts[i])continue;
        Pixel pixel;
        if(colours[i]==RGB(0,0,0))pixel=ink;
        else if(colours[i]==RGB(128,128,128))pixel=bottomShadow;
        else if(colours[i]==RGB(255,255,255))pixel=topShadow;
        else pixel=outputColours->pixel(colours[i]);
        XSetForeground(display,paint,pixel);
        XDrawPoints(display,image,paint,points[i],counts[i],CoordModeOrigin);
    }
    XFreeGC(display,paint);
    toolbarPixmaps.push_back(image);
    return image;
}

void assignToolbarPixmap(Widget button,Pixmap image){
    XtVaSetValues(button,XmNlabelType,XmPIXMAP,XmNlabelPixmap,image,
        XmNrecomputeSize,False,NULL);
    if(XmIsToggleButton(button))XtVaSetValues(button,XmNselectPixmap,image,NULL);
}

void loadToolbarIcons(){
#include "toolbar_icons.inc"
    auto loadRow=[&](Widget row,const unsigned char (*tiles)[120],const COLORREF *colours,
                     unsigned background,unsigned length){
        WidgetList children=nullptr;
        Cardinal count=0;
        XtVaGetValues(row,XmNchildren,&children,XmNnumChildren,&count,NULL);
        if(count!=length)return;
        for(unsigned i=0;i<count;++i){
            assignToolbarPixmap(children[i],toolbarPixmap(children[i],tiles[i],colours,background));
            toolbarStatusHint(children[i]);
        }
    };
    loadRow(toolbarGroups[0],toolbar1Tiles,toolbar1Colours,toolbar1Background,10);
    loadRow(toolbarGroups[1],game_tooTiles,
        game_tooColours,game_tooBackground,10);
    loadRow(toolbarGroups[2],game_tooTiles+10,
        game_tooColours,game_tooBackground,9);
    for(unsigned i=0;i<activityPixmaps.size();++i)
        activityPixmaps[i]=toolbarPixmap(worldButtons[i%10],activity_toolbarTiles[i],
            activity_toolbarColours,activity_toolbarBackground);
    for(Widget button:worldButtons)toolbarStatusHint(button);
    updateToolbarActivity();
}

void updateToolbarActivity(){
    bool visibilityChanged=false;
    for(unsigned i=0;i<worldButtons.size();++i){
        Widget button=worldButtons[i];
        if(!button)continue;
        const auto *target=toolbarWorld(i);
        if(bool(target)!=bool(XtIsManaged(button))){
            if(target)XtManageChild(button);
            else XtUnmanageChild(button);
            visibilityChanged=true;
        }
        unsigned offset=0;
        if(target){
            if(target->world->m_iConnectPhase!=mushworld::eConnectConnectedToMud || !target->world->m_pSocket)
                offset=20;
            else if(target->world->m_new_lines)offset=10;
        }
        const Pixmap image=activityPixmaps[i+offset];
        if(image && image!=currentActivityPixmaps[i]){
            currentActivityPixmaps[i]=image;
            assignToolbarPixmap(button,image);
        }
    }
    if(visibilityChanged)updateToolbarVisibility();
}

void refreshPeerToolbarActivity(){
    if(windows){
        for(auto &peer:windows->clients)peer->updateToolbarActivity();
    }else updateToolbarActivity();
}
