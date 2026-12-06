// Button order follows IDR_MAINFRAME, IDR_GAME_TOOLBAR and IDR_ACTIVITY_TOOLBAR.
struct ToolbarPosition {unsigned side=1;bool floating=false;long top=0,left=0;};
static std::array<ToolbarPosition,4> defaultToolbarPositions(){
    return {ToolbarPosition{},ToolbarPosition{},ToolbarPosition{},ToolbarPosition{2}};
}
inline static std::array<ToolbarPosition,4> toolbarPositions=defaultToolbarPositions();
static constexpr unsigned toolbarForGroup[]={0,1,1,2};
std::array<Widget,4> toolbarPopups{},toolbarPopupForms{};
std::array<bool,4> toolbarPopupMapped{};
int infoBarHeight=24;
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
    auto *binding=new Binding{this,id};
    Widget button=XtVaCreateManagedWidget(name,toggle?xmToggleButtonWidgetClass:xmPushButtonWidgetClass,row,
        XmNtraversalOn,False,NULL);
    setLabel(button,title);
    inheritFont(button);
    XtAddCallback(button,toggle?XmNvalueChangedCallback:XmNactivateCallback,
        [](Widget,XtPointer data,XtPointer){
            auto &entry=*static_cast<Binding*>(data);
            entry.app->command(entry.command);
        },binding);
    XtAddCallback(button,XmNdestroyCallback,[](Widget,XtPointer data,XtPointer){
        delete static_cast<Binding*>(data);
    },binding);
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
    if(!toolbarConnection)return;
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
bool layingOutToolbarGroups=false,toolbarLayoutAgain=false;

void scheduleToolbarLayout(){
    if(toolbarLayoutWatch || layingOutToolbarGroups || !paned)return;
    toolbarLayoutWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
        auto &client=*static_cast<Client*>(data);
        client.toolbarLayoutWatch=0;
        client.layoutToolbarGroups();
    },this);
}

struct ToolbarRect {int x=0,y=0,width=0,height=0;};

static void placeToolbar(Widget widget,const ToolbarRect &rect){
    XtVaSetValues(widget,XmNleftAttachment,XmATTACH_FORM,XmNleftOffset,rect.x,
        XmNtopAttachment,XmATTACH_FORM,XmNtopOffset,rect.y,
        XmNwidth,Dimension(std::max(1,rect.width)),XmNheight,Dimension(std::max(1,rect.height)),NULL);
}

static ToolbarRect measureToolbar(Widget group,bool vertical){
    WidgetList children=nullptr;
    Cardinal count=0;
    XtVaGetValues(group,XmNchildren,&children,XmNnumChildren,&count,NULL);
    const int items=std::count_if(children,children+count,[](Widget button){return XtIsManaged(button);});
    const int gaps=std::max(0,items-1)*toolbarSpacing;
    return {0,0,2*toolbarMarginWidth+(vertical?toolbarButtonWidth:items*toolbarButtonWidth+gaps),
        2*toolbarMarginHeight+(vertical?items*toolbarButtonHeight+gaps:toolbarButtonHeight)};
}

static void placeButtons(Widget group,bool vertical){
    WidgetList buttons=nullptr;
    Cardinal count=0;
    XtVaGetValues(group,XmNchildren,&buttons,XmNnumChildren,&count,NULL);
    int x=toolbarMarginWidth,y=toolbarMarginHeight;
    for(Cardinal index=0;index<count;++index){
        Widget button=buttons[index];
        if(!XtIsManaged(button))continue;
        XtConfigureWidget(button,x,y,toolbarButtonWidth,toolbarButtonHeight,0);
        if(vertical)y+=toolbarButtonHeight+toolbarSpacing;
        else x+=toolbarButtonWidth+toolbarSpacing;
    }
}

void layoutToolbarGroups(){
    if(layingOutToolbarGroups || !paned)return;
    struct LayoutScope {
        Client &client;
        explicit LayoutScope(Client &owner):client(owner){client.layingOutToolbarGroups=true;}
        ~LayoutScope(){
            client.layingOutToolbarGroups=false;
            if(client.toolbarLayoutAgain){
                client.toolbarLayoutAgain=false;
                client.scheduleToolbarLayout();
            }
        }
    } scope(*this);
    updateToolbarParents();
    Dimension width=0,height=0,menuHeight=0,statusHeight=0;
    XtVaGetValues(form,XmNwidth,&width,XmNheight,&height,NULL);
    XtVaGetValues(menuBar,XmNheight,&menuHeight,NULL);
    const bool showStatusBar=XtIsManaged(status);
    if(showStatusBar)XtVaGetValues(status,XmNheight,&statusHeight,NULL);
    const int bottom=int(height)-statusHeight;
    std::array<int,5> occupied{};
    constexpr int gap=6;
    constexpr unsigned info=4;
    const bool showInfo=XtIsManaged(infoWidget);
    std::array<ToolbarRect,5> rectangles{};
    std::array<bool,5> placed{};
    const auto logical=[](unsigned group){return group==4?3:toolbarForGroup[group];};

    // Horizontal rows and vertical columns share the same wrapping rule.
    for(unsigned side=1;side<=4;++side){
        const bool vertical=side>=3;
        const int extent=vertical?std::max(1,bottom-int(menuHeight)-occupied[1]-occupied[2]):int(width);
        const auto coordinate=[&](unsigned index){
            const auto &position=toolbarPositions[logical(index)];
            return vertical?position.top-long(menuHeight)-occupied[1]:position.left;
        };
        // Keep ties in the original order and leave the Info Bar on its own edge.
        std::array<unsigned,4> ordered{0,1,2,3};
        std::stable_sort(ordered.begin(),ordered.end(),[&](unsigned first,unsigned second){
            return coordinate(first)<coordinate(second);
        });
        int along=0,across=0,lane=0;
        for(unsigned slot=0;slot<rectangles.size();++slot){
            const unsigned index=slot==info?info:ordered[slot];
            const auto &position=toolbarPositions[logical(index)];
            Widget widget=index==info?infoWidget:toolbarGroups[index];
            if(position.floating || position.side!=side || !XtIsManaged(widget))continue;
            if(index==info){
                across+=lane;
                lane=0;
                rectangles[index]=vertical?ToolbarRect{across,0,160,extent}:
                    ToolbarRect{0,across,int(width),infoBarHeight};
                across+=vertical?160:infoBarHeight;
            }else{
                auto &rect=rectangles[index];
                rect=measureToolbar(widget,vertical);
                const int length=vertical?rect.height:rect.width;
                // Coordinates are relative to the frame, as in the original API.
                const int requested=int(std::clamp(coordinate(index),0L,long(extent)));
                along=std::max(along,std::min(requested,std::max(0,extent-length)));
                if(lane && along+length>extent){
                    across+=lane;
                    along=0;
                    lane=0;
                }
                rect.x=vertical?across:along;
                rect.y=vertical?along:across;
                along+=length+gap;
                lane=std::max(lane,vertical?rect.width:rect.height);
            }
            placed[index]=true;
        }
        occupied[side]=across+lane;
    }
    for(unsigned index=0;index<rectangles.size();++index){
        if(!placed[index])continue;
        const unsigned side=toolbarPositions[logical(index)].side;
        auto rect=rectangles[index];
        if(side==1)rect.y+=menuHeight;
        if(side==2)rect.y=bottom-rect.y-rect.height;
        if(side>=3)rect.y+=menuHeight+occupied[1];
        if(side==4)rect.x=int(width)-rect.x-rect.width;
        Widget widget=index==info?infoWidget:toolbarGroups[index];
        placeToolbar(widget,rect);
        if(index!=info)placeButtons(widget,side>=3);
    }
    XtVaSetValues(paned,XmNtopOffset,occupied[1],XmNbottomOffset,occupied[2],
        XmNbottomAttachment,showStatusBar?XmATTACH_WIDGET:XmATTACH_FORM,XmNbottomWidget,status,
        XmNleftOffset,occupied[3],XmNrightOffset,occupied[4],NULL);

    for(unsigned index=0;index<toolbarPopups.size();++index){
        Widget popup=toolbarPopups[index];
        if(!popup)continue;
        const auto &position=toolbarPositions[index];
        const bool vertical=position.side==3;
        int w=0,h=0;
        for(unsigned group=0;group<toolbarGroups.size();++group){
            if(toolbarForGroup[group]!=index || !XtIsManaged(toolbarGroups[group]))continue;
            auto rect=measureToolbar(toolbarGroups[group],vertical);
            rect.x=vertical?0:w;
            rect.y=vertical?h:0;
            placeToolbar(toolbarGroups[group],rect);
            placeButtons(toolbarGroups[group],vertical);
            w=vertical?std::max(w,rect.width):w+rect.width;
            h=vertical?h+rect.height:std::max(h,rect.height);
        }
        if(index==3 && showInfo){
            w=vertical?160:360;
            h=infoBarHeight;
            placeToolbar(infoWidget,{0,0,w,h});
        }
        if(!w || !h){
            if(toolbarPopupMapped[index]){
                XtPopdown(popup);
                toolbarPopupMapped[index]=false;
            }
            continue;
        }
        Position rootX=0,rootY=0;
        XtTranslateCoords(form,0,0,&rootX,&rootY);
        XtVaSetValues(popup,XtNx,Position(std::clamp(long(rootX)+position.left,-32768L,32767L)),
            XtNy,Position(std::clamp(long(rootY)+position.top,-32768L,32767L)),
            XtNwidth,Dimension(w),XtNheight,Dimension(h),NULL);
        if(!toolbarPopupMapped[index]){
            XtPopup(popup,XtGrabNone);
            toolbarPopupMapped[index]=true;
        }
    }
}

void updateToolbarVisibility(){
    for(unsigned i=0;i<toolbarGroups.size();++i){
        const bool show=toolbarVisible[toolbarForGroup[i]] && (i!=3 || toolbarWorld(0));
        if(show)XtManageChild(toolbarGroups[i]);
        else XtUnmanageChild(toolbarGroups[i]);
    }
    scheduleToolbarLayout();
}

void notifyToolbarPositions(){
    if(windows){
        for(auto &client:windows->clients)if(client->running)client->scheduleToolbarLayout();
    }else scheduleToolbarLayout();
}

static constexpr const char *toolbarPositionPreference="SolarisToolbarPositions";

static void loadToolbarPositions(const string &value){
    std::istringstream input(value);
    auto positions=defaultToolbarPositions();
    for(auto &position:positions){
        int side=0,floating=0;
        long top=0,left=0;
        if(!(input>>side>>floating>>top>>left) || (floating!=0 && floating!=1) ||
           (floating?(side!=1 && side!=3):(side<1 || side>4)) ||
           top<-32768L || top>32767L || left<-32768L || left>32767L)
            return;
        position={unsigned(side),floating!=0,top,left};
    }
    input>>std::ws;
    if(input.eof())toolbarPositions=positions;
}

bool saveToolbarPositions(const std::array<ToolbarPosition,4> &positions){
    std::ostringstream value;
    for(const auto &position:positions)
        value<<position.side<<' '<<int(position.floating)<<' '<<position.top<<' '<<position.left<<' ';
    if(!savePreference(toolbarPositionPreference,value.str()))return false;
    toolbarPositions=positions;
    notifyToolbarPositions();
    return true;
}

long positionToolbar(short which,bool floating,short side,long top,long left){
    using namespace mushworld;
    if(which<1 || which>4 || (floating?(side!=1 && side!=3):(side<0 || side>4)))
        return eBadParameter;
    // Native geometry uses signed X11 positions. Bound stored coordinates
    // before computing frame-relative positions or docking offsets.
    auto positions=toolbarPositions;
    positions[which-1]={unsigned(side?side:1),floating,
        std::clamp(top,-32768L,32767L),std::clamp(left,-32768L,32767L)};
    return saveToolbarPositions(positions)?eOK:eCouldNotOpenFile;
}

void resetToolbarPositions(){
    saveToolbarPositions(defaultToolbarPositions());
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

void buildToolbarGroup(unsigned index,Widget parent){
    using namespace mushmenu;
    static const char *names[]={"fileToolbar","worldSettingsToolbar","worldActionsToolbar","activityToolbar"};
    Widget row=toolbarGroups[index]=toolbarRow(parent,names[index]);
    switch(index){
    case 0: {
        Widget file=row;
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

        break;
    }
    case 1: {
        Widget settings=row;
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

        break;
    }
    case 2: {
        Widget tools=row;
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

        break;
    }
    case 3: {
        Widget activity=row;
        for(unsigned i=0;i<worldButtons.size();++i){
            string title=std::to_string((i+1)%10);
            worldButtons[i]=mapButton(activity,("world"+title).c_str(),title.c_str(),[this,i]{
                auto *target=toolbarWorld(i);
                if(!target)return;
                XMapRaised(target->display,XtWindow(target->shell));
                XmProcessTraversal(target->input,XmTRAVERSE_CURRENT);
            });
        }
        break;
    }
    }
}

void buildToolbars(){
    for(unsigned index=0;index<toolbarGroups.size();++index)buildToolbarGroup(index,form);
    XtAddEventHandler(form,StructureNotifyMask,False,[](Widget,XtPointer data,XEvent *event,Boolean*){
        if(event->type==ConfigureNotify)static_cast<Client*>(data)->scheduleToolbarLayout();
    },this);
}

void removeToolbarGroup(Widget group){
    WidgetList children=nullptr;
    Cardinal count=0;
    XtVaGetValues(group,XmNchildren,&children,XmNnumChildren,&count,NULL);
    for(auto &item:menuItems){
        auto &widgets=item.second;
        widgets.erase(std::remove_if(widgets.begin(),widgets.end(),[&](Widget button){
            return std::find(children,children+count,button)!=children+count;
        }),widgets.end());
    }
    XtUnmanageChild(group);
    XtDestroyWidget(group);
}

void updateToolbarParents(){
    bool rebuilt=false;
    for(unsigned index=0;index<toolbarPopups.size();++index){
        const bool floating=toolbarPositions[index].floating;
        Widget &popup=toolbarPopups[index];
        Widget &popupForm=toolbarPopupForms[index];
        if(floating==bool(popup))continue;
        if(floating){
            static const char *titles[]={"File Toolbar","World Toolbar","Activity Toolbar","Info Bar"};
            popup=XtVaCreatePopupShell("floatingToolbar",transientShellWidgetClass,shell,
                XtNtitle,titles[index],XtNtransientFor,shell,XmNdeleteResponse,XmDO_NOTHING,NULL);
            popupForm=XtVaCreateManagedWidget("toolbar",xmFormWidgetClass,popup,
                XmNresizePolicy,XmRESIZE_NONE,NULL);
            const Atom close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
            XmAddWMProtocolCallback(popup,close,[](Widget widget,XtPointer data,XtPointer){
                auto &client=*static_cast<Client*>(data);
                auto &popups=client.toolbarPopups;
                const auto found=std::find(popups.begin(),popups.end(),widget);
                if(found!=popups.end()){
                    const auto slot=found-popups.begin();
                    auto positions=toolbarPositions;
                    positions[slot]=defaultToolbarPositions()[slot];
                    client.saveToolbarPositions(positions);
                }
            },this);
        }
        Widget parent=floating?popupForm:form;
        if(index==3){
            const bool shown=XtIsManaged(infoWidget);
            XtUnmanageChild(infoWidget);
            XtDestroyWidget(infoWidget);
            buildInfoWidget(parent);
            infoPaintWidth=0;
            if(shown)XtManageChild(infoWidget);
        }else{
            for(unsigned group=0;group<toolbarGroups.size();++group){
                if(toolbarForGroup[group]!=index)continue;
                removeToolbarGroup(toolbarGroups[group]);
                buildToolbarGroup(group,parent);
            }
            rebuilt=true;
        }
        if(!floating){
            XtPopdown(popup);
            XtDestroyWidget(popup);
            popup=popupForm=nullptr;
            toolbarPopupMapped[index]=false;
        }
    }
    if(rebuilt){
        std::vector<Pixmap> oldImages;
        toolbarPixmaps.swap(oldImages);
        currentActivityPixmaps.fill(0);
        loadToolbarIcons();
        updateToolbarVisibility();
        toolbarConnected=fd<0;
        refreshMenus();
        for(Pixmap image:oldImages)XFreePixmap(display,image);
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
