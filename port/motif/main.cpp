// Solaris 7 shell: native Xt/Motif UI and descriptor-driven socket boundary.
// Original document, XML, regexp, sender, evaluator and Telnet code stay separate.
#include <Xm/Xm.h>
#include <Xm/Protocols.h>
#include <Xm/Form.h>
#include <Xm/RowColumn.h>
#include <Xm/CascadeB.h>
#include <Xm/PushB.h>
#include <Xm/ToggleB.h>
#include <Xm/SeparatoG.h>
#include <Xm/PanedW.h>
#include <Xm/DrawingA.h>
#include <Xm/ScrollBar.h>
#include <Xm/Scale.h>
#include <Xm/Text.h>
#include <Xm/TextF.h>
#include <Xm/Label.h>
#include <Xm/LabelG.h>
#include <Xm/List.h>
#include <Xm/Container.h>
#include <Xm/IconG.h>
#include <Xm/ScrolledW.h>
#include <Xm/ComboBox.h>
#include <Xm/Frame.h>
#include <Xm/MessageB.h>
#include <Xm/SelectioB.h>
#include <Xm/FileSB.h>
#include <Xm/CutPaste.h>
#include <X11/Shell.h>
#include <X11/IntrinsicP.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#ifndef XK_KOREAN
#define XK_KOREAN
#endif
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <strings.h>
#include <langinfo.h>
#include <iconv.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cwchar>
#include <clocale>
#include <functional>
#include <fstream>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <map>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include "../telnet/doc.h"
#include "../xml/world.h"
#include "../lua/engine.h"
#include "Color.h"

#include "../solaris/startup.h"
#include "../audio/player.h"
namespace mapperFlags {
#include "../../flags.h"
}
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <pwd.h>
#include <sys/wait.h>
#include <deque>
#include <sstream>
#include <optional>
#include "output_colours.h"
#include "world_menu.h"
#include "internal_commands.inc"
#include "input_keys.h"

void CMUSHclientDoc::SendPacket(const char *data,int size) {
    if(size>0&&m_pWireWriter)m_pWireWriter(m_pWireContext,data,size);
}
namespace {
constexpr char installedDataDirectory[]="/opt/sst/share/mushclient/";
using std::string;
XmString label(const string &s){return XmStringCreateLocalized(const_cast<char*>(s.c_str()));}
void setLabel(Widget w,const string &s){XmString text=label(s);XtVaSetValues(w,XmNlabelString,text,NULL);XmStringFree(text);}
string getText(Widget w){char *p=XmIsTextField(w)?XmTextFieldGetString(w):XmTextGetString(w);string s=p?p:"";if(p)XtFree(p);return s;}
void setText(Widget w,const string &s){if(XmIsTextField(w))XmTextFieldSetString(w,const_cast<char*>(s.c_str()));else XmTextSetString(w,const_cast<char*>(s.c_str()));}
string encoding(const string &s,const char *from,const char *to) {
    if(!from||!to||!strcmp(from,to))return s;
    iconv_t converter=iconv_open(to,from);if(converter==(iconv_t)-1)return s;
    string result;const char *in=s.data();size_t left=s.size();
    while(left){char out[1024];char *p=out;size_t room=sizeof out;
        size_t rc=iconv(converter,&in,&left,&p,&room);result.append(out,p-out);
        if(rc==(size_t)-1&&errno!=E2BIG){result+='?';++in;--left;}}
    iconv_close(converter);return result;
}
// XmText positions count locale characters; original command strings use bytes.
size_t localCharacterBytes(const char *text,size_t available,std::mbstate_t &state){
    const size_t n=std::mbrlen(text,available,&state);
    if(n==size_t(-1)||n==size_t(-2)||n==0){state={};return 1;}
    return n;
}
size_t localBytePosition(const string &text,size_t characters){
    std::mbstate_t state{};size_t offset=0;
    while(offset<text.size()&&characters--)
        offset+=localCharacterBytes(text.data()+offset,text.size()-offset,state);
    return offset;
}
XmTextPosition localCharacterCount(const string &text){
    std::mbstate_t state{};size_t offset=0;XmTextPosition count=0;
    while(offset<text.size()){
        offset+=localCharacterBytes(text.data()+offset,text.size()-offset,state);
        ++count;
    }
    return count;
}
extern "C" int _pcre_ord2utf(int,unsigned char *);

struct Theme {XmFontList explicitFont=nullptr,systemFont=nullptr;};
void inheritFont(Widget w,bool user=false) {
    XtResource resources[]={
        {const_cast<char*>("fontList"),const_cast<char*>("FontList"),const_cast<char*>(XmRFontList),sizeof(XmFontList),XtOffsetOf(Theme,explicitFont),const_cast<char*>(XtRImmediate),nullptr},
        {const_cast<char*>(user?"userFontList":"systemFontList"),const_cast<char*>(user?"UserFontList":"SystemFontList"),const_cast<char*>(XmRFontList),sizeof(XmFontList),XtOffsetOf(Theme,systemFont),const_cast<char*>(XtRString),const_cast<char*>(user?"-dt-interface user-medium-r-normal-s*-*-*-*-*-*-*-*-*:":"-dt-interface system-medium-r-normal-s*-*-*-*-*-*-*-*-*:")}
    };
    Theme t;XtGetApplicationResources(XtIsWidget(w)?w:XtParent(w),&t,resources,XtNumber(resources),NULL,0);
    if(t.explicitFont||t.systemFont)XtVaSetValues(w,XmNfontList,t.explicitFont?t.explicitFont:t.systemFont,NULL);
}
void styleDialog(Widget dialog,const string &title) {
    XmString text=label(title);XtVaSetValues(dialog,XmNdialogTitle,text,NULL);XmStringFree(text);
    std::function<void(Widget)> visit=[&](Widget w){
        bool user=XmIsText(w)||XmIsTextField(w);
        if(user||XmIsLabel(w)||XmIsLabelGadget(w)||XmIsList(w))inheritFont(w,user);
        if(XtIsComposite(w)){WidgetList children=nullptr;Cardinal count=0;
            XtVaGetValues(w,XtNchildren,&children,XtNnumChildren,&count,NULL);
            for(Cardinal i=0;i<count;++i)visit(children[i]);}
    };visit(dialog);
}
string caption(string s,KeySym *mnemonic=nullptr) {
    string out;for(size_t i=0;i<s.size();++i){if(s[i]=='&'&&i+1<s.size()){
        if(s[i+1]=='&'){out+='&';++i;}else if(mnemonic)*mnemonic=static_cast<unsigned char>(s[i+1]);
    }else out+=s[i];}return out;
}
string accelerator(string s) {
    string modifiers;size_t pos;
    while((pos=s.find('+'))!=string::npos){string word=s.substr(0,pos);s.erase(0,pos+1);
        if(word=="Ctrl")modifiers+="Ctrl ";else if(word=="Alt")modifiers+="Alt ";else if(word=="Shift")modifiers+="Shift ";else return "";}
    if(s=="PageUp")s="Prior";else if(s=="PageDown")s="Next";else if(s=="Space")s="space";else if(s=="Enter")s="Return";else if(s=="Backspace")s="BackSpace";
    if(s.size()==1)s[0]=toupper(static_cast<unsigned char>(s[0]));
    return modifiers+"<Key>"+s;
}
struct Choice {std::function<void()> yes,no;};
void message(Widget parent,const string &text) {
    Widget dialog=XmCreateInformationDialog(parent,const_cast<char*>("message"),NULL,0);
    XmString str=label(text);XtVaSetValues(dialog,XmNmessageString,str,NULL);XmStringFree(str);
    XtUnmanageChild(XmMessageBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));XtUnmanageChild(XmMessageBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);styleDialog(dialog,"MUSHclient");XtManageChild(dialog);
}
Widget question(Widget parent,const string &text,std::function<void()> yes,std::function<void()> no={},bool modal=false) {
    Widget dialog=XmCreateQuestionDialog(parent,const_cast<char*>("question"),NULL,0);auto *choice=new Choice{std::move(yes),std::move(no)};
    XmString str=label(text);XtVaSetValues(dialog,XmNmessageString,str,NULL);XmStringFree(str);
    XtUnmanageChild(XmMessageBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer p,XtPointer){auto fn=static_cast<Choice*>(p)->yes;XtDestroyWidget(w);fn();},choice);
    XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer p,XtPointer){auto fn=static_cast<Choice*>(p)->no;XtDestroyWidget(w);if(fn)fn();},choice);
    XtAddCallback(dialog,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){delete static_cast<Choice*>(p);},choice);styleDialog(dialog,"MUSHclient");
    if(modal){
        XtVaSetValues(dialog,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
        Widget popup=XtParent(dialog);
        XtVaSetValues(popup,XmNdeleteResponse,XmDO_NOTHING,NULL);
        Atom close=XmInternAtom(XtDisplay(dialog),const_cast<char*>("WM_DELETE_WINDOW"),False);
        XmAddWMProtocolCallback(popup,close,[](Widget,XtPointer p,XtPointer){
            XtCallCallbacks(static_cast<Widget>(p),XmNcancelCallback,nullptr);
        },dialog);
    }
    XtManageChild(dialog);return dialog;
}
struct Prompt {std::function<void(string)> done;};
void prompt(Widget parent,const string &title,const string &initial,std::function<void(string)> done) {
    Widget dialog=XmCreatePromptDialog(parent,const_cast<char*>("prompt"),NULL,0);auto *p=new Prompt{std::move(done)};
    XmString str=label(title);XtVaSetValues(dialog,XmNselectionLabelString,str,NULL);XmStringFree(str);
    Widget text=XmSelectionBoxGetChild(dialog,XmDIALOG_TEXT);setText(text,initial);inheritFont(text,true);
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
    XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer p,XtPointer){auto fn=static_cast<Prompt*>(p)->done;string s=getText(XmSelectionBoxGetChild(w,XmDIALOG_TEXT));XtDestroyWidget(w);fn(s);},p);
    XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);
    XtAddCallback(dialog,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){delete static_cast<Prompt*>(p);},p);styleDialog(dialog,title);XtManageChild(dialog);
}
#include "private-fonts.inc"
#include "miniwindows.inc"
#include "hotspots.inc"
#include "media-download.inc"
std::vector<pid_t> desktopChildren;
struct DisplaySpan {string text;COLORREF fg=RGB(192,192,192),bg=RGB(0,0,0);unsigned short flags=0;};
class Client;
struct SoundRepeatWatch {
    XtIntervalId timer=0;
    XtAppContext context=nullptr;
    FrameSound *sound=nullptr;
    ~SoundRepeatWatch(){if(timer)XtRemoveTimeOut(timer);}
    void schedule(XtAppContext loop,FrameSound &player){
        if(timer || !player.hasRepeats())return;
        context=loop;sound=&player;
        timer=XtAppAddTimeOut(context,25,[](XtPointer data,XtIntervalId*){
            auto *watch=static_cast<SoundRepeatWatch*>(data);
            watch->timer=0;
            watch->sound->reap();
            watch->schedule(watch->context,*watch->sound);
        },this);
    }
};
struct InfoBarModel {
    struct Style {
        string font;
        short size=0,flags=0;
        std::optional<COLORREF> colour;
        bool operator==(const Style &other) const {
            return std::tie(font,size,flags,colour)==std::tie(other.font,other.size,other.flags,other.colour);
        }
    };
    struct Run {Style style;string text;};
    Style current;
    std::vector<Run> runs;
    std::optional<COLORREF> background;
    bool visible=false;
};

struct WorldWindows {
    InfoBarModel infoBar;
    FrameSound sound;
    SoundRepeatWatch soundWatch;
    std::vector<std::unique_ptr<Client>> clients;
    ~WorldWindows();
    Client &create();
    Client *openWorld(Client &from,const string &path);
    void openStartup(Client &from,bool connect);
    bool canConnect() const;
    bool canSend() const;
    void sendToWorlds(Client &from);
    bool echoSendToAll=true;
    void connectAll();
    bool exitPending=false;
    bool closingNotepads=false;
    Widget activityShell=nullptr,activityList=nullptr;
    Widget activitySwitch=nullptr,activityConnect=nullptr,activityDisconnect=nullptr,activitySettings=nullptr;
    XtIntervalId activityTimer=0;
    std::vector<Client*> activityWorlds;
    std::vector<string> activityLabels;
    void showActivity(Client &);
    void updateActivity();
    void scheduleActivityUpdate();
    void hideActivity();
    Client *selectedActivityWorld() const;
    enum class Layout { cascade, horizontal, vertical };
    bool canArrange() const;
    void arrange(Layout);
    bool canCloseNotepads() const;
    void closeAllNotepads();
    void exit();
    void prepareExit(size_t index);
    void collect();
};
#include "chat-sessions.inc"
struct Binding {Client *app;int command;};
struct Notepad {
    Client *app;
    string title;
    Widget editor,shell;
    unsigned long worldInstance;
    string path;
    bool modified=false;
    bool closePromptOpen=false;
    bool promptByDefault=true;
    bool placed=false;
    std::optional<mushworld::WorldOptions::ShellGeometry> pendingGeometry;
    std::unique_ptr<OutputColours> colours;
    string fontName;
    short fontSize=0;
    XFontSet font=nullptr;
    enum class SaveMethod { defaultPolicy, promptIfModified, discard } saveMethod=SaveMethod::defaultPolicy;
};
#include "progress.inc"
class Client {
public:
    unsigned progressDialogs=0;
    XtAppContext context=nullptr;Widget shell=nullptr,form=nullptr,menuBar=nullptr,paned=nullptr,input=nullptr,draw=nullptr,bar=nullptr,status=nullptr;
    struct AcceleratorDispatch {
        XtEventDispatchProc previous=nullptr;
        std::map<Widget,Client*> worlds;
    };
    inline static std::map<Display*,AcceleratorDispatch> acceleratorDispatchers;
    Widget infoWidget=nullptr;
    GC infoGC=nullptr;
    Dimension infoPaintWidth=0;
    InfoBarModel localInfoBar;
    std::map<std::tuple<string,short,short>,XFontSet> infoFonts;
    Widget fields[5]{};Display *display=nullptr;GC gc=nullptr;XFontSet normal=nullptr,bold=nullptr,italic=nullptr,boldItalic=nullptr;
    XFontSet worldFonts[4]{};
    string inputFontName,outputFontName;
    std::optional<string> scriptInputFont,scriptOutputFont;
    XFontSet inputFont=nullptr;
    std::map<int,std::vector<Widget>> menuItems;std::vector<std::unique_ptr<Binding>> bindings;
    std::vector<Notepad*> notepads;
    unsigned long notepadWorldInstance=1;
    WorldWindows *windows;
    std::unique_ptr<FrameSound> standaloneSound;
    FrameSound &frameSound;
    SoundRepeatWatch standaloneMusicWatch;
    MediaDownload mediaDownloads[2];
    explicit Client(WorldWindows *group=nullptr):windows(group),
        standaloneSound(group?nullptr:new FrameSound),frameSound(group?group->sound:*standaloneSound){}
    MiniPointer miniPointer;
    int hotspotCursor=-1;
    std::optional<int> scriptCursor;
    Widget hotspotTip=nullptr;
    XtIntervalId tipWatch=0;
    string tipText;
    std::unique_ptr<XMiniDrawing> miniDrawing;
    std::unique_ptr<mushworld::WorldOptions> world;
    std::unique_ptr<CXMLparser> tree;
    std::unique_ptr<CMUSHclientDoc> telnet{new CMUSHclientDoc};
    CLineList completionLines;
    string outputFindText;
    bool outputFindBackwards=false,outputFindCase=true,outputFindRegexp=false;
    long outputFindLine=0;
    size_t outputFindOffset=0;
    int selectedOutputLine=-1;
    bool highlightOutputLine=false;
    struct OutputPosition {int row;size_t column;};
    std::optional<std::pair<OutputPosition,OutputPosition>> outputSelection;
    std::optional<OutputPosition> outputDragAnchor;
    struct OutputLink {unsigned action;string command,hint;bool note;};
    std::optional<OutputLink> pressedLink;
    int linkPressX=0,linkPressY=0;
    Widget outputLinkMenu=nullptr;
    bool linkPointerInside=false;
    int linkPointerX=0,linkPointerY=0;
    XtIntervalId outputDragTimer=0;
    int outputDragX=0,outputDragY=0;
    int outputDispatchDepth=0;
    bool clearOutputAfterDispatch=false;
    std::vector<long> deleteLinesAfterDispatch;
    bool processingRetainedLine=false;
    std::deque<std::unique_ptr<CLine>> lines;std::vector<DisplaySpan> pending;
    std::unique_ptr<OutputColours> outputColours,inputColours;
    MiniwindowPixmaps miniwindowPixmaps;
    Pixel inputThemeText=0,inputThemeBackground=0,inputPaneThemeBackground=0;
    Widget inputPane=nullptr;
    XtIntervalId inputResizeWatch=0,outputResizeWatch=0;
    unsigned long outputResizeWorld=0;
    Dimension inputWrapWidth=0;
    bool inputAutoLayout=false;
    bool autoConnect=true;
    bool outputPaused=false;
    bool shellFocused=false;
    Widget focusedCommandView=nullptr,focusedOutputView=nullptr;
    XtIntervalId worldFocusWatch=0;
    CTime connectedSince;
    long long connectedAt=0,connectionDuration=0;
    long long statusClockStart=0,shownStatusSeconds=-1;
    static long long activitySeconds(){
        LARGE_INTEGER time;
        QueryPerformanceCounter(&time);
        return time.QuadPart/1000000000LL;
    }
    int top=0,visibleRows=1,baseLineHeight=16,lineHeight=16,ascent=12;
    long outputRedrawCount=0;
    bool inOutputDrawCallback=false;
    XtIntervalId pasteWatch=0;
    std::deque<std::pair<CString,bool>> pasteLines;
    long pasteDelay=0,pasteBatch=1,pasteRemaining=0;
    bool pasteEcho=false;
    enum class ProxyStage {none, tcp, method, auth, reply4, reply5};
    ProxyStage proxyStage=ProxyStage::none;
    string proxyConnectRequest,proxyResponse,proxyAuth;
    size_t proxyExpected=0;
    std::unique_ptr<SSL_CTX,decltype(&SSL_CTX_free)> tlsContext{nullptr,SSL_CTX_free};
    std::unique_ptr<SSL,decltype(&SSL_free)> tls{nullptr,SSL_free};
    enum class TlsRetry {none, readOnWrite, writeOnRead};
    TlsRetry tlsRetry=TlsRetry::none;
    size_t tlsWriteLength=0;
    string tlsHost;
    char tlsReadBuffer[4096];
    int fd=-1;bool connecting=false,running=true,closePending=false,windowClosePending=false,fullscreen=false,inputWrite=false;unsigned long generation=0;
    XtInputId readWatch=0,writeWatch=0;XtIntervalId queueWatch=0,connectWatch=0,timerWatch=0;int queueRate=0;
    XtIntervalId scriptWatch=0;bool watchingScript=false;CTime lastScriptNotice;
    string lastTestInput;
    string output;size_t outputOffset=0;string address,worldPath;std::optional<mushworld::WorldOptions::ShellGeometry> normalWorldGeometry;

    mushworld::WorldOptions &document(){if(!world){world.reset(new mushworld::WorldOptions);bind();
        if(world->m_bEnableScripts)world->CreateScriptEngine();
        if(world->m_ScriptEngine)runWorldHandler(world->m_dispidWorldOpen,world->m_strWorldOpen,"world open","opening world");
        if(shellFocused)dispatchWorldFocus(true);
    }return *world;}
    ~Client(){if(worldFocusWatch)XtRemoveTimeOut(worldFocusWatch);additionalViews.clear();if(inputResizeWatch)XtRemoveTimeOut(inputResizeWatch);stopOutputDrag();hideHotspotTip();if(timerWatch)XtRemoveTimeOut(timerWatch);closeScriptWorld();disconnect();if(world){world->CloseOwnedPlugins();world->DisableScripting();}setQueueRate(0);if(world)world->queueTimer.onRate=nullptr;
        cancelScriptConnection();
        if(outputResizeWatch)XtRemoveTimeOut(outputResizeWatch);
        if(scriptCommandWatch)XtRemoveTimeOut(scriptCommandWatch);
        world.reset();
        releaseWorldFonts();
        for(const auto &entry:infoFonts)if(entry.second)XFreeFontSet(display,entry.second);
        if(infoGC)XFreeGC(display,infoGC);
        if(toolbarLayoutWatch)XtRemoveTimeOut(toolbarLayoutWatch);
        if(topWorld==this)topWorld=nullptr;
        if(shell){
            unregisterAcceleratorDispatcher(shell);
            XtDestroyWidget(shell);
        }
        inputColours.reset();
        outputColours.reset();
        if(inputFont)XFreeFontSet(display,inputFont);
        for(Pixmap image:toolbarPixmaps)XFreePixmap(display,image);
        if(gc)XFreeGC(display,gc);if(normal)XFreeFontSet(display,normal);if(bold)XFreeFontSet(display,bold);if(italic)XFreeFontSet(display,italic);if(boldItalic)XFreeFontSet(display,boldItalic);}
    inline static CString translatorPath,translatorLocale;
    void initialize(int &argc,char **argv) {
        App.m_strMUSHclientFileName=ResolveExecutablePath(argv[0]);
        const CString installedPlugins=CString(installedDataDirectory)+"plugins/";
        struct stat local{},installed{};
        if((stat(App.m_strPluginsDirectory,&local)!=0 || !S_ISDIR(local.st_mode)) &&
           stat(installedPlugins,&installed)==0 && S_ISDIR(installed.st_mode))
            App.m_strPluginsDirectory=installedPlugins;
        XtSetLanguageProc(NULL,NULL,NULL);
        shell=XtVaAppInitialize(&context,const_cast<char*>("MUSHclient"),NULL,0,&argc,argv,NULL,
            XtNtitle,"MUSHclient",XtNwidth,880,XtNheight,632,XtNminWidth,480,XtNminHeight,350,NULL);
        initializeShell();
    }
    void initializePeer(Client &from){
        context=from.context;
        shell=XtVaAppCreateShell(nullptr,"MUSHclient",applicationShellWidgetClass,from.display,
            XtNtitle,"MUSHclient",XtNwidth,880,XtNheight,632,XtNminWidth,480,XtNminHeight,350,NULL);
        initializeShell();
    }
    void activateWorldWindow(){
        if(!running || !shell || !XtIsRealized(shell))return;
        const Window window=XtWindow(shell);
        XMapRaised(display,window);
        XWindowAttributes attributes{};
        if(XGetWindowAttributes(display,window,&attributes) && attributes.map_state==IsViewable)
            XSetInputFocus(display,window,RevertToParent,CurrentTime);
        XmProcessTraversal(input,XmTRAVERSE_CURRENT);
    }
    void syncActiveView(){
        if(!world)return;
        if(shellFocused)world->SetUnseenLines(0);
        world->m_pActiveOutputView=focusedOutputView;
        world->m_pActiveCommandView=focusedCommandView;
    }

    void refreshWorldFocus(){
        if(!running)return;
        Window window=None;
        int revert=0;
        XGetInputFocus(display,&window,&revert);
        Widget focused=window!=None && window!=PointerRoot?XtWindowToWidget(display,window):nullptr;
        Widget viewShell=nullptr,viewDraw=nullptr,viewInput=nullptr;
        for(Widget ancestor=focused;ancestor && !viewShell;ancestor=XtParent(ancestor)){
            if(ancestor==shell){
                viewShell=shell;
                viewDraw=draw;
                viewInput=input;
                break;
            }
            for(const auto &view:additionalViews){
                if(ancestor!=view->shell)continue;
                viewShell=view->shell;
                viewDraw=view->draw;
                viewInput=view->input;
                break;
            }
        }
        const bool active=viewShell!=nullptr;
        const bool outputActive=active && (focused==viewDraw ||
            (viewShell==shell && focused!=viewInput && XmGetFocusWidget(shell)==viewDraw));
        Widget nextOutput=outputActive?viewDraw:nullptr;
        Widget nextCommand=active && !outputActive?viewInput:nullptr;
        const bool changed=active!=shellFocused;
        if(!changed && focusedOutputView==nextOutput && focusedCommandView==nextCommand)return;
        focusedOutputView=nextOutput;
        focusedCommandView=nextCommand;
        shellFocused=active;
        syncActiveView();
        if(!changed)return;
        if(active){
            setWindowUrgency(false);
            selectTopWorld();
        }
        frameSound.setFocused(active);
        dispatchWorldFocus(active);
    }

    void scheduleWorldFocus(){
        if(worldFocusWatch || !running)return;
        // Resolve the actual X focus after a paired FocusOut/FocusIn. Both
        // halves of a transition can belong to the same world.
        worldFocusWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
            auto &client=*static_cast<Client*>(data);
            client.worldFocusWatch=0;
            client.refreshWorldFocus();
        },this);
    }

    void watchWorldFocus(Widget widget){
        XtAddEventHandler(widget,FocusChangeMask,False,[](Widget,XtPointer data,XEvent*,Boolean*){
            static_cast<Client*>(data)->scheduleWorldFocus();
        },this);
        if(XmIsText(widget))XtAddCallback(widget,XmNfocusCallback,[](Widget,XtPointer data,XtPointer){
            static_cast<Client*>(data)->scheduleWorldFocus();
        },this);
    }

    Widget commandEditorWidget() const{
        if(commandViewOverride)return commandViewOverride;
        return focusedCommandView?focusedCommandView:input;
    }

    bool sendingFromAdditionalView() const{
        return commandViewOverride && commandViewOverride!=input;
    }
    void dispatchWorldFocus(bool focused){
        if(!world || !running)return;
        auto *focusedWorld=world.get();
        const auto instance=notepadWorldInstance;
        if(focused)
            runWorldHandler(world->m_dispidWorldGetFocus,world->m_strWorldGetFocus,"world get focus","getting focus");
        else
            runWorldHandler(world->m_dispidWorldLoseFocus,world->m_strWorldLoseFocus,"world lose focus","losing focus");
        if(running && world.get()==focusedWorld && notepadWorldInstance==instance)
            world->SendToAllPluginCallbacks(focused ? "OnPluginGetFocus" : "OnPluginLoseFocus");
    }
    inline static bool alwaysOnTop=false;
    inline static Client *topWorld=nullptr;
    Atom aboveHint=None;

    void findAboveHint(){
        const Atom supported=XInternAtom(display,"_NET_SUPPORTED",True);
        const Atom above=XInternAtom(display,"_NET_WM_STATE_ABOVE",True);
        if(!supported || !above)return;
        Atom type=None;
        int format=0;
        unsigned long count=0,remaining=0;
        unsigned char *property=nullptr;
        if(XGetWindowProperty(display,RootWindowOfScreen(XtScreen(shell)),supported,0,4096,
            False,XA_ATOM,&type,&format,&count,&remaining,&property)==Success &&
            type==XA_ATOM && format==32 && property){
            const auto *atoms=reinterpret_cast<const Atom*>(property);
            if(std::find(atoms,atoms+count,above)!=atoms+count)aboveHint=above;
        }
        if(property)XFree(property);
    }

    void requestTopLayer(bool enabled){
        if(!XtIsRealized(shell))return;
        if(aboveHint){
            XEvent event{};
            event.xclient.type=ClientMessage;
            event.xclient.window=XtWindow(shell);
            event.xclient.message_type=XInternAtom(display,"_NET_WM_STATE",False);
            event.xclient.format=32;
            event.xclient.data.l[0]=enabled?1:0;
            event.xclient.data.l[1]=aboveHint;
            event.xclient.data.l[3]=1; // Normal application request.
            XSendEvent(display,RootWindowOfScreen(XtScreen(shell)),False,
                       SubstructureRedirectMask|SubstructureNotifyMask,&event);
        }else if(enabled)raiseTopWorld();
    }

    void raiseTopWorld(){
        XWindowAttributes attributes{};
        if(running && XtIsRealized(shell) && XGetWindowAttributes(display,XtWindow(shell),&attributes) &&
           attributes.map_state==IsViewable)
            XRaiseWindow(display,XtWindow(shell));
    }

    void selectTopWorld(){
        if(!alwaysOnTop || topWorld==this)return;
        if(topWorld)topWorld->requestTopLayer(false);
        topWorld=this;
        requestTopLayer(true);
    }

    void toggleAlwaysOnTop(){
        if(!savePreference("AlwaysOnTop",alwaysOnTop?"0":"1"))return;
        alwaysOnTop=!alwaysOnTop;
        if(alwaysOnTop)selectTopWorld();
        else if(topWorld){
            topWorld->requestTopLayer(false);
            topWorld=nullptr;
        }
        if(windows)for(auto &client:windows->clients)client->refreshMenus();
        else refreshMenus();
    }

    void initializeShell(){
        display=XtDisplay(shell);
        form=XtVaCreateManagedWidget("main",xmFormWidgetClass,shell,NULL);
        loadConnectionPreferences();
        if(translatorLocale.IsEmpty()){
            CString locale;
            if(!globalPreferenceValue("Locale",locale) || locale.IsEmpty() ||
               locale.str().find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=string::npos)
                locale="EN";
            translatorLocale=locale;
            translatorPath=ExtractDirectory(App.m_strMUSHclientFileName)+"locale/"+locale+".lua";
            if(access(translatorPath,R_OK)!=0){
                const CString installed=CString(installedDataDirectory)+"locale/"+locale+".lua";
                if(access(installed,R_OK)==0)translatorPath=installed;
            }
            mushworld::LoadTranslator(translatorPath);
        }
        buildMenus();buildArea();XtRealizeWidget(shell);
        registerAcceleratorDispatcher(shell);
        XWindowAttributes outputAttributes{};
        XGetWindowAttributes(display,XtWindow(draw),&outputAttributes);
        miniDrawing=std::make_unique<XMiniDrawing>(display,XtWindow(draw),form);
        outputColours.reset(new OutputColours(display,outputAttributes));
        XWindowAttributes inputAttributes{};
        XGetWindowAttributes(display,XtWindow(input),&inputAttributes);
        if(inputAttributes.colormap!=outputAttributes.colormap || inputAttributes.visual!=outputAttributes.visual)
            inputColours.reset(new OutputColours(display,inputAttributes));
        XtVaGetValues(input,XmNforeground,&inputThemeText,XmNbackground,&inputThemeBackground,NULL);
        XtVaGetValues(inputPane,XmNbackground,&inputPaneThemeBackground,NULL);
        loadToolbarIcons();
        findAboveHint();
        XtAddEventHandler(shell,VisibilityChangeMask|StructureNotifyMask,False,
            [](Widget,XtPointer data,XEvent *event,Boolean*){
                auto &client=*static_cast<Client*>(data);
                if(!alwaysOnTop || !client.running)return;
                if(event->type==MapNotify && !topWorld)client.selectTopWorld();
                if(!client.aboveHint && topWorld==&client && event->type==VisibilityNotify &&
                   event->xvisibility.state!=VisibilityUnobscured)client.raiseTopWorld();
            },this);
        for(Widget widget : {shell,draw,input})watchWorldFocus(widget);
        Atom close=XmInternAtom(display,const_cast<char*>("WM_DELETE_WINDOW"),False);
        XmAddWMProtocolCallback(shell,close,[](Widget,XtPointer p,XtPointer){auto *app=static_cast<Client*>(p);app->closeWindow();},this);
        XtVaSetValues(shell,XmNdeleteResponse,XmDO_NOTHING,NULL);
        normal=loadFont("-dt-interface user-medium-r-normal-s*-*-*-*-*-*-*-*-*");
        bold=loadFont("-dt-interface user-bold-r-normal-s*-*-*-*-*-*-*-*-*");
        italic=loadFont("-dt-interface user-medium-i-normal-s*-*-*-*-*-*-*-*-*");
        boldItalic=loadFont("-dt-interface user-bold-i-normal-s*-*-*-*-*-*-*-*-*");
        if(!normal)normal=loadFont("fixed");if(!bold)bold=loadFont("fixed");
        if(normal){XFontSetExtents *e=XExtentsOfFontSet(normal);baseLineHeight=lineHeight=std::max(1,int(e->max_logical_extent.height));ascent=-e->max_logical_extent.y;}
        gc=XCreateGC(display,XtWindow(draw),0,NULL);
        updateInfoBar();resize();refreshMenus();XmProcessTraversal(input,XmTRAVERSE_CURRENT);scheduleTimers();
    }
    XFontSet loadFont(const char *name){char **missing=nullptr,*def=nullptr;int count=0;XFontSet fs=XCreateFontSet(display,const_cast<char*>(name),&missing,&count,&def);if(missing)XFreeStringList(missing);return fs;}
    void releaseWorldFonts(){
        for(auto &font:worldFonts){
            if(font)XFreeFontSet(display,font);
            font=nullptr;
        }
    }
    std::set<string> availableFontFamilies() const{
        std::set<string> families;
        int count=0;
        // XLFD lists the foundry first and the family second.
        char **fonts=XListFonts(display,"-*-*-*-*-*-*-*-*-*-*-*-*-*-*",8192,&count);
        for(int i=0;i<count;++i){
            const string name=fonts[i];
            const auto foundryEnd=name.find('-',1);
            if(foundryEnd==string::npos)continue;
            const auto familyEnd=name.find('-',foundryEnd+1);
            if(familyEnd!=string::npos && familyEnd>foundryEnd+1)
                families.insert(name.substr(foundryEnd+1,familyEnd-foundryEnd-1));
        }
        if(fonts)XFreeFontNames(fonts);
        return families;
    }
    bool installedFont(const string &name) const{
        if(name.empty() || name.find(',')!=string::npos)return false;
        int count=0;
        char **names=XListFonts(display,name.c_str(),1,&count);
        if(names)XFreeFontNames(names);
        return count>0;
    }
    static void applyFontSet(Widget widget,XFontSet font){
        if(!font){inheritFont(widget,true);return;}
        XmFontListEntry entry=XmFontListEntryCreate(XmFONTLIST_DEFAULT_TAG,XmFONT_IS_FONTSET,font);
        XmFontList list=XmFontListAppendEntry(nullptr,entry);
        XmFontListEntryFree(&entry);
        XtVaSetValues(widget,XmNfontList,list,NULL);
        XmFontListFree(list);
    }
    string resolveScriptFont(const string &name,short points,short weight,bool italic){
        // XLFD sizes are expressed in decipoints. Let the X server choose the
        // pixel dimensions for its display resolution.
        const string wantedSize=std::to_string(10L*(points>0?points:10));
        if(name.empty() || name.find(',')!=string::npos)return {};
        string xlfd=name;
        if(name.front()!='-'){
            if(auto *font=XLoadQueryFont(display,name.c_str())){
                unsigned long property;
                if(XGetFontProperty(font,XA_FONT,&property)){
                    if(char *expanded=XGetAtomName(display,property)){
                        xlfd=expanded;
                        XFree(expanded);
                    }
                }
                XFreeFont(display,font);
            }
        }
        std::vector<string> fields;
        if(xlfd.front()=='-'){
            std::istringstream parts(xlfd.substr(1));
            for(string field;std::getline(parts,field,'-');)fields.push_back(field);
        }
        if(fields.size()!=14)fields={"*",name,"*","*","*","*","*","*","*","*","*","*","*","*"};
        fields[2]=weight>=600?"bold":"medium";
        fields[3]=italic?"i":"r";
        fields[6]="*";
        fields[7]=wantedSize;
        fields[8]=fields[9]=fields[11]="*";
        const auto pattern=[&]{
            string value;
            for(const auto &field:fields)value+="-"+field;
            return value;
        };
        const auto loadable=[this](const string &candidate){
            if(!installedFont(candidate))return false;
            const auto font=loadFont(candidate.c_str());
            if(!font)return false;
            XFreeFontSet(display,font);
            return true;
        };
        string candidate=pattern();
        if(loadable(candidate))return candidate;
        if(italic){
            fields[3]="o";
            candidate=pattern();
            if(loadable(candidate))return candidate;
        }
        return loadable(name)?name:string();
    }
    void updateInputFont(){
        string name;
        if(world)name=world->m_bUseDefaultInputFont?defaultInputFont:world->m_input_font_name.str();
        if(scriptInputFont)name=*scriptInputFont;
        if(name==inputFontName)return;
        inputFontName=name;
        XFontSet font=installedFont(name)?loadFont(name.c_str()):nullptr;
        applyFontSet(input,font);
        if(inputFont)XFreeFontSet(display,inputFont);
        inputFont=font;
        updateInputWrap();
        scheduleInputResize();
    }
    int inputFontMetric(bool width) const{
        XmFontList fonts=nullptr;
        XtVaGetValues(input,XmNfontList,&fonts,NULL);
        if(!fonts)return 1;
        auto sample=label(width?"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz":"Mg");
        const int pixels=width?(XmStringWidth(fonts,sample)+26)/52:XmStringHeight(fonts,sample);
        XmStringFree(sample);
        return std::max(1,pixels);
    }
    void updateInputWrap(){
        Dimension width=0;
        XtVaGetValues(inputPane,XmNwidth,&width,NULL);
        inputWrapWidth=width;
        const int margin=world && world->m_bAutoWrapInput?world->m_iPixelOffset:0;
        int right=margin;
        if(world && world->m_bAutoWrapInput){
            const int columns=std::clamp(int(world->m_nWrapColumn)+1,20,MAX_LINE_WIDTH);
            right=std::max(margin,int(width)-columns*inputFontMetric(true)-margin);
        }
        int beforeLeft,beforeRight;
        XtVaGetValues(XtParent(input),XmNleftOffset,&beforeLeft,XmNrightOffset,&beforeRight,NULL);
        if(beforeLeft!=margin || beforeRight!=right)
            XtVaSetValues(XtParent(input),XmNleftOffset,margin,XmNrightOffset,right,NULL);
    }
    void scheduleInputResize(){
        const bool automatic=world && world->m_bAutoResizeCommandWindow;
        if(!automatic){
            if(inputAutoLayout)XtVaSetValues(inputPane,XmNpaneMinimum,60,XmNpaneMaximum,180,NULL);
            inputAutoLayout=false;
            return;
        }
        inputAutoLayout=true;
        if(inputResizeWatch)return;
        inputResizeWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
            auto *client=static_cast<Client*>(data);
            client->inputResizeWatch=0;
            client->resizeCommandPane();
        },this);
    }
    int commandPaneAvailableHeight(int paneHeight) const{
        Dimension outputHeight=0,outputMinimum=0;
        XtVaGetValues(XtParent(draw),XmNheight,&outputHeight,XmNpaneMinimum,&outputMinimum,NULL);
        return std::max(1,paneHeight+outputHeight-outputMinimum);
    }
    void applyCommandPaneHeight(int height,int minimum,int available){
        // A PanedWindow applies a fixed height immediately. Restore the sash range afterwards.
        XtVaSetValues(inputPane,XmNpaneMinimum,height,XmNpaneMaximum,height,NULL);
        XtVaSetValues(inputPane,XmNpaneMinimum,minimum,XmNpaneMaximum,available,NULL);
    }
    void resizeCommandPane(){
        if(!world || !world->m_bAutoResizeCommandWindow)return;
        Widget scrollBar=nullptr;
        Dimension paneHeight,textHeight,margin,shadow,highlight;
        XtVaGetValues(XtParent(input),XmNverticalScrollBar,&scrollBar,NULL);
        if(!scrollBar)return;
        XtVaGetValues(input,XmNheight,&textHeight,XmNmarginHeight,&margin,
            XmNshadowThickness,&shadow,XmNhighlightThickness,&highlight,NULL);
        XtVaGetValues(inputPane,XmNheight,&paneHeight,NULL);
        const int linePixels=inputFontMetric(false);
        int lines,visible;
        XtVaGetValues(scrollBar,XmNmaximum,&lines,XmNsliderSize,&visible,NULL);
        // Motif pads the scrollbar range to the viewport size for short input.
        if(lines==visible){
            Position x,first,last;
            if(XmTextPosToXY(input,0,&x,&first) &&
               XmTextPosToXY(input,XmTextGetLastPosition(input),&x,&last))
                lines=1+(last-first)/linePixels;
        }
        const int inset=std::max(0,int(paneHeight)-int(textHeight))+2*(margin+shadow+highlight);
        const int minimum=std::max(1,int(world->m_iAutoResizeMinimumLines));
        const int maximum=std::max(minimum,int(world->m_iAutoResizeMaximumLines));
        if(lines>maximum && paneHeight>inset+maximum*linePixels)return;
        const int available=commandPaneAvailableHeight(paneHeight);
        const int desired=std::min(available,inset+std::clamp(lines,minimum,maximum)*linePixels);
        if(desired!=paneHeight)
            applyCommandPaneHeight(desired,std::min(available,inset+linePixels),available);
    }
    void updateInputColours(){
        auto &colours=inputColours?*inputColours:*outputColours;
        const Pixel text=world?colours.pixel(world->m_input_text_colour):inputThemeText;
        const Pixel background=world?colours.pixel(world->m_input_background_colour):inputThemeBackground;
        XtVaSetValues(input,XmNforeground,text,XmNbackground,background,NULL);
        XtVaSetValues(inputPane,XmNbackground,world?background:inputPaneThemeBackground,NULL);
    }
    bool usesDefaultFonts() const{
        return world && ((world->m_bUseDefaultInputFont && !defaultInputFont.empty()) ||
                         (world->m_bUseDefaultOutputFont && !defaultOutputFont.empty()));
    }
    XFontSet regularOutputFont() const{
        return worldFonts[0]?worldFonts[0]:normal;
    }
    int outputCellWidth() const{
        if(XFontSet font=regularOutputFont())return XmbTextEscapement(font,"M",1);
        return 0;
    }
    int outputRowHeight() const{
        // A positive saved line spacing overrides the font's natural height.
        return world && world->m_iLineSpacing>0?world->m_iLineSpacing:baseLineHeight;
    }
    void updateOutputFont(){
        string name;
        if(world)name=world->m_bUseDefaultOutputFont?defaultOutputFont:world->m_font_name.str();
        if(scriptOutputFont)name=*scriptOutputFont;
        if(name==outputFontName)return;
        outputFontName=name;
        releaseWorldFonts();
        if(installedFont(name)){
            worldFonts[0]=loadFont(name.c_str());
            if(worldFonts[0] && name.front()=='-'){
                const auto family=name.find('-',name.find('-',1)+1);
                const auto weightEnd=name.find('-',family+1);
                const auto slantEnd=name.find('-',weightEnd+1);
                if(family!=string::npos && weightEnd!=string::npos && slantEnd!=string::npos){
                    const char *styles[]={"bold-r","medium-i","bold-i"};
                    for(unsigned i=0;i<3;++i){
                        const auto variant=name.substr(0,family+1)+styles[i]+name.substr(slantEnd);
                        if(installedFont(variant))worldFonts[i+1]=loadFont(variant.c_str());
                    }
                }
            }
        }
        if(XFontSet active=regularOutputFont()){
            auto *extents=XExtentsOfFontSet(active);
            baseLineHeight=std::max(1,int(extents->max_logical_extent.height));
            ascent=-extents->max_logical_extent.y;
        }
        lineHeight=outputRowHeight();
        resize();
    }
    void buildMenus() {
        menuBar=XmCreateMenuBar(form,const_cast<char*>("menuBar"),NULL,0);
        XtVaSetValues(menuBar,XmNtopAttachment,XmATTACH_FORM,XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,NULL);XtManageChild(menuBar);
        std::vector<Widget> menus(sizeof mushmenu::entries/sizeof mushmenu::entries[0],nullptr);
        for(size_t i=0;i<menus.size();++i){const auto &entry=mushmenu::entries[i];Widget parent=entry.parent<0?menuBar:menus[entry.parent];
            if(entry.kind==mushmenu::Popup){Widget pane=XmCreatePulldownMenu(parent,const_cast<char*>("menu"),NULL,0);menus[i]=pane;
                KeySym mnemonic=0;string title=caption(entry.caption,&mnemonic);XmString str=label(title);
                Widget button=XtVaCreateManagedWidget("menu",xmCascadeButtonWidgetClass,parent,XmNlabelString,str,XmNsubMenuId,pane,XmNmnemonic,mnemonic,NULL);XmStringFree(str);inheritFont(button);
                XtAddCallback(button,XmNcascadingCallback,[](Widget,XtPointer p,XtPointer){static_cast<Client*>(p)->refreshMenus();},this);
                if(title=="Help")XtVaSetValues(menuBar,XmNmenuHelpWidget,button,NULL);
            }else if(entry.command==mushmenu::ID_FILE_MRU_FILE1)buildRecentWorlds(parent);
            else if(entry.kind==mushmenu::Separator)XtVaCreateManagedWidget("separator",xmSeparatorGadgetClass,parent,NULL);
            else {string raw=entry.caption,key;size_t tab=raw.find('\t');if(tab!=string::npos){key=raw.substr(tab+1);raw.resize(tab);}KeySym mnemonic=0;string title=caption(raw,&mnemonic);XmString str=label(title);
                Widget item=XtVaCreateManagedWidget("command",entry.kind==mushmenu::Toggle?xmToggleButtonWidgetClass:xmPushButtonWidgetClass,parent,XmNlabelString,str,XmNmnemonic,mnemonic,NULL);XmStringFree(str);inheritFont(item);
                if(!key.empty()){string acc=accelerator(key);XmString text=label(key);if(!acc.empty())XtVaSetValues(item,XmNaccelerator,acc.c_str(),XmNacceleratorText,text,NULL);XmStringFree(text);}
                auto b=std::unique_ptr<Binding>(new Binding{this,entry.command});
                XtAddCallback(item,entry.kind==mushmenu::Toggle?XmNvalueChangedCallback:XmNactivateCallback,
                    [](Widget,XtPointer p,XtPointer data){
                        auto *b=static_cast<Binding*>(p);
                        auto *callback=static_cast<XmAnyCallbackStruct*>(data);
                        XEvent *event=callback?callback->event:nullptr;
                        if(event && event->type==KeyPress &&
                           b->app->hasCustomAccelerator(XLookupKeysym(&event->xkey,0),event->xkey.state)){
                            b->app->refreshMenus();
                            return;
                        }
                        b->app->command(b->command);
                    },b.get());
                bindings.push_back(std::move(b));menuItems[entry.command].push_back(item);XtSetSensitive(item,False);
            }
        }
    }
    #include "toolbars.inc"
    void buildInfoWidget(Widget parent){
        infoWidget=XtVaCreateWidget("infoBar",xmDrawingAreaWidgetClass,parent,XmNheight,24,XmNwidth,160,NULL);
        XtAddCallback(infoWidget,XmNexposeCallback,[](Widget,XtPointer data,XtPointer){
            static_cast<Client*>(data)->paintInfoBar();
        },this);
        XtAddCallback(infoWidget,XmNresizeCallback,[](Widget widget,XtPointer data,XtPointer){
            auto *client=static_cast<Client*>(data);
            Dimension width;
            XtVaGetValues(widget,XmNwidth,&width,NULL);
            if(width!=client->infoPaintWidth)client->paintInfoBar();
        },this);
    }
    void buildArea() {
        buildToolbars();
        status=XtVaCreateManagedWidget("status",xmFormWidgetClass,form,XmNbottomAttachment,XmATTACH_FORM,XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,XmNfractionBase,100,NULL);
        const int boundaries[]={0,53,63,74,88,100};
        for(int i=0;i<5;++i){Widget frame=XtVaCreateManagedWidget("statusSegment",xmFrameWidgetClass,status,XmNshadowType,XmSHADOW_IN,XmNleftAttachment,XmATTACH_POSITION,XmNleftPosition,boundaries[i],XmNrightAttachment,XmATTACH_POSITION,XmNrightPosition,boundaries[i+1],XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,NULL);
            fields[i]=XtVaCreateManagedWidget("statusText",xmLabelWidgetClass,frame,XmNalignment,XmALIGNMENT_BEGINNING,NULL);inheritFont(fields[i]);setLabel(fields[i],i==0?"Ready":"");}
        buildInfoWidget(form);
        paned=XtVaCreateManagedWidget("panes",xmPanedWindowWidgetClass,form,XmNtopAttachment,XmATTACH_WIDGET,XmNtopWidget,menuBar,XmNbottomAttachment,XmATTACH_WIDGET,XmNbottomWidget,status,XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,NULL);
        updateToolbarVisibility();
        Widget outputForm=XtVaCreateManagedWidget("output",xmFormWidgetClass,paned,XmNpaneMinimum,150,NULL);
        bar=XtVaCreateManagedWidget("scrollback",xmScrollBarWidgetClass,outputForm,XmNorientation,XmVERTICAL,XmNrightAttachment,XmATTACH_FORM,XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,NULL);
        draw=XtVaCreateManagedWidget("drawing",xmDrawingAreaWidgetClass,outputForm,XmNbackground,BlackPixelOfScreen(XtScreen(shell)),XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_WIDGET,XmNrightWidget,bar,XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,NULL);
        inputPane=XtVaCreateManagedWidget("commandPane",xmFormWidgetClass,paned,
            XmNheight,110,XmNpaneMinimum,60,XmNpaneMaximum,180,NULL);
        Arg inputArgs[3];
        XtSetArg(inputArgs[0],XmNeditMode,XmMULTI_LINE_EDIT);
        XtSetArg(inputArgs[1],XmNwordWrap,True);
        XtSetArg(inputArgs[2],XmNscrollHorizontal,False);
        input=XmCreateScrolledText(inputPane,const_cast<char*>("input"),inputArgs,XtNumber(inputArgs));
        XtVaSetValues(XtParent(input),XmNtopAttachment,XmATTACH_FORM,XmNbottomAttachment,XmATTACH_FORM,
            XmNleftAttachment,XmATTACH_FORM,XmNrightAttachment,XmATTACH_FORM,NULL);
        inheritFont(input,true);
        XtManageChild(input);
        XtAddEventHandler(inputPane,StructureNotifyMask,False,[](Widget,XtPointer data,XEvent *event,Boolean*){
            auto *client=static_cast<Client*>(data);
            if(event->type==ConfigureNotify && event->xconfigure.width!=client->inputWrapWidth){
                client->updateInputWrap();
                client->scheduleInputResize();
            }
        },this);
        XtAddCallback(draw,XmNexposeCallback,[](Widget,XtPointer p,XtPointer){static_cast<Client*>(p)->paint();},this);
        XtAddCallback(draw,XmNresizeCallback,[](Widget widget,XtPointer data,XtPointer){
            auto &client=*static_cast<Client*>(data);
            client.resize();
            client.scheduleOutputResizeNotification(widget);
        },this);
        XtAddEventHandler(draw,PointerMotionMask|LeaveWindowMask|ButtonPressMask|ButtonReleaseMask,False,
            [](Widget,XtPointer data,XEvent *event,Boolean *dispatch){
                auto *client=static_cast<Client*>(data);
                if(client->outputDragAnchor && (event->type==MotionNotify ||
                    (event->type==ButtonRelease && event->xbutton.button==Button1))){
                    const bool released=event->type==ButtonRelease;
                    client->updateOutputDrag(released?event->xbutton.x:event->xmotion.x,
                                                  released?event->xbutton.y:event->xmotion.y);
                    if(released){
                        auto pressed=client->pressedLink;
                        auto link=client->outputLinkAt(event->xbutton.x,event->xbutton.y);
                        client->stopOutputDrag();
                        if(pressed && link && pressed->action==link->action && pressed->command==link->command && pressed->note==link->note &&
                           std::abs(event->xbutton.x-client->linkPressX)<=3 &&
                           std::abs(event->xbutton.y-client->linkPressY)<=3)
                            client->activateOutputLink(*link);
                    }else if(std::abs(event->xmotion.x-client->linkPressX)>3 ||
                             std::abs(event->xmotion.y-client->linkPressY)>3)client->pressedLink.reset();
                    if(!released && client->world)client->miniPointer.textDrag(*client->world,event->xmotion);
                    *dispatch=False;
                    return;
                }
                if(event->type==MotionNotify || event->type==LeaveNotify)
                    client->scriptCursor.reset();
                bool handled=client->world && client->miniPointer.event(*client->world,*event,XtGetMultiClickTime(client->display));
                if(event->type==MotionNotify){
                    client->linkPointerInside=true;
                    client->linkPointerX=event->xmotion.x;client->linkPointerY=event->xmotion.y;
                }else if(event->type==LeaveNotify || event->type==ButtonPress)
                    client->linkPointerInside=false;
                client->updateHotspotFeedback();
                if(handled) {
                    *dispatch=False;
                } else if(event->type==ButtonPress && event->xbutton.button==Button3 &&
                          client->showOutputLinkMenu(event->xbutton)){
                    *dispatch=False;
                } else if(event->type==ButtonPress && event->xbutton.button==Button1 && client->world){
                    XmProcessTraversal(client->draw,XmTRAVERSE_CURRENT);
                    client->pressedLink=client->outputLinkAt(event->xbutton.x,event->xbutton.y);
                    client->linkPressX=event->xbutton.x;client->linkPressY=event->xbutton.y;
                    client->outputDragAnchor=client->outputPosition(event->xbutton.x,event->xbutton.y);
                    client->extendOutputSelection(event->xbutton.x,event->xbutton.y);
                    *dispatch=False;
                } else if(event->type==ButtonPress && (event->xbutton.button==Button4 || event->xbutton.button==Button5)) {
                    client->scrollBy(event->xbutton.button==Button4?-3:3);
                    *dispatch=False;
                }
            },this);
        for(const auto *callback : {XmNvalueChangedCallback,XmNdragCallback,
                                    XmNincrementCallback,XmNdecrementCallback,
                                    XmNpageIncrementCallback,XmNpageDecrementCallback,
                                    XmNtoTopCallback,XmNtoBottomCallback})
            XtAddCallback(bar,callback,scroll,this);
        XtAddCallback(input,XmNactivateCallback,[](Widget,XtPointer p,XtPointer){static_cast<Client*>(p)->sendInput();},this);
        XtAddCallback(input,XmNmodifyVerifyCallback,[](Widget,XtPointer p,XtPointer data){
            auto *app=static_cast<Client*>(p);
            auto *change=static_cast<XmTextVerifyCallbackStruct*>(data);
            if(!app->inputWrite && app->world && change->doit)
                app->world->commandView.editor.BeginNativeEdit();
        },this);
        XtAddCallback(input,XmNvalueChangedCallback,[](Widget,XtPointer p,XtPointer){
            auto *app=static_cast<Client*>(p);
            if(!app->inputWrite && app->world){
                auto &view=app->world->commandView;
                view.editor.CommitNativeEdit();
                view.OnChange();
            }
            app->scheduleInputResize();
            app->refreshMenus();
        },this);
        for(Widget pane : {input,draw}){
            XtAddEventHandler(pane,KeyPressMask,False,[](Widget pane,XtPointer data,XEvent *event,Boolean *dispatch){
                auto *client=static_cast<Client*>(data);
                const unsigned modifiers=event->xkey.state&(ControlMask|ShiftMask|Mod1Mask);
                if(!client->world)return;
                const KeySym key=XLookupKeysym(&event->xkey,0);
                if(client->hasCustomAccelerator(key,modifiers))return;
                if(pane==client->draw && key==XK_a && modifiers==ControlMask){
                    client->selectAllOutput(event->xkey.time);
                    *dispatch=False;
                    return;
                }
                if(key==XK_c && modifiers==ControlMask && client->canCopyOutput()){
                    client->command(mushmenu::ID_EDIT_COPY);
                    *dispatch=False;
                    return;
                }
                if(key==XK_v && modifiers==(ControlMask|ShiftMask)){
                    client->command(mushmenu::ID_EDIT_PASTETOMUSH);
                    *dispatch=False;
                    return;
                }
                if(key==XK_p && modifiers==ControlMask){
                    client->command(mushmenu::ID_FILE_PRINT_WORLD);
                    *dispatch=False;
                    return;
                }
                if(key==XK_f && (modifiers==ControlMask || modifiers==(ControlMask|ShiftMask))){
                    client->command(modifiers==ControlMask?mushmenu::ID_DISPLAY_FIND:mushmenu::ID_DISPLAY_FINDAGAIN);
                    *dispatch=False;
                    return;
                }
                if(key!=XK_b)return;
                if(modifiers==ControlMask)client->command(mushmenu::ID_DISPLAY_GOTOBOOKMARK);
                else if(modifiers==(ControlMask|ShiftMask))client->command(mushmenu::ID_DISPLAY_BOOKMARKSELECTION);
                else return;
                *dispatch=False;
            },this);
        }
        watchCommandKeys(input);
    }
    struct CommandEditorScope {
        Widget &target;
        Widget previous;
        CommandEditorScope(Widget &slot,Widget editor):target(slot),previous(slot){target=editor;}
        ~CommandEditorScope(){target=previous;}
    };

    void watchCommandKeys(Widget editor){
        XtAddEventHandler(editor,KeyPressMask,False,[](Widget editor,XtPointer p,XEvent *event,Boolean *dispatch){
            auto *a=static_cast<Client*>(p);if(event->type!=KeyPress)return;
            KeySym key=XLookupKeysym(&event->xkey,0);unsigned state=event->xkey.state;
            unsigned modifiers=state&(ControlMask|ShiftMask|Mod1Mask);
            if(a->hasCustomAccelerator(key,modifiers))return;
            CommandEditorScope scope(a->commandViewOverride,editor);
            if(key==XK_Return || key==XK_KP_Enter){a->sendInput(editor);*dispatch=False;return;}
            if(!a->world)return;
            if(key==XK_a && modifiers==ControlMask){
                XmTextSetSelection(editor,0,XmTextGetLastPosition(editor),event->xkey.time);
                *dispatch=False;
                return;
            }
            if((key==XK_Tab || key==XK_ISO_Left_Tab) && modifiers==ShiftMask){
                a->completeFunction();*dispatch=False;return;
            }
            if(key==XK_Tab&&modifiers==0){a->world->commandView.OnKeysTab();*dispatch=False;return;}
            if(key==XK_BackSpace&&modifiers==ControlMask){a->world->commandView.OnRepeatLastWord();*dispatch=False;return;}
            // Index zero retains keypad identity even with NumLock disabled.
            switch(key){case XK_KP_Insert:key=XK_KP_0;break;case XK_KP_End:key=XK_KP_1;break;
            case XK_KP_Down:key=XK_KP_2;break;case XK_KP_Next:key=XK_KP_3;break;
            case XK_KP_Left:key=XK_KP_4;break;case XK_KP_Begin:key=XK_KP_5;break;
            case XK_KP_Right:key=XK_KP_6;break;case XK_KP_Home:key=XK_KP_7;break;
            case XK_KP_Up:key=XK_KP_8;break;case XK_KP_Prior:key=XK_KP_9;break;
            case XK_KP_Delete:key=XK_KP_Decimal;break;}
            for(const auto &binding:inputKeys){
                if(binding.key==key&&binding.modifiers==(state&(ControlMask|ShiftMask|Mod1Mask))){
                    if(a->telnet)a->world->m_bNoEcho=a->telnet->m_bNoEcho;
                    if(binding.keypad)a->world->commandView.OnKeypadCommand(binding.command);
                    else a->world->commandView.OnMacroCommand(binding.command);
                    *dispatch=False;a->refreshMenus();return;
                }
            }
            if((key==XK_Up||key==XK_Down)&&!(state&(ControlMask|ShiftMask))){
                if(!(state&Mod1Mask) && !a->world->m_bArrowsChangeHistory)return;
                auto &view=a->world->commandView;
                if(key==XK_Up){if(state&Mod1Mask)view.OnAltUparrow();else view.OnKeysPrevcommand();}
                else{if(state&Mod1Mask)view.OnAltDownarrow();else view.OnKeysNextcommand();}
                *dispatch=False;a->refreshMenus();
            }
        },this);
    }
    // Motif installs passive grabs for menu accelerators. Process world
    // bindings before Xt can deliver such a key to the menu translation.
    static Boolean dispatchWorldKey(XEvent *event){
        auto &dispatch=acceleratorDispatchers.at(event->xkey.display);
        const auto fallback=dispatch.previous;
        Widget owner=XtWindowToWidget(event->xkey.display,event->xkey.window);
        while(owner && !XtIsShell(owner))owner=XtParent(owner);
        const auto found=dispatch.worlds.find(owner);
        if(found!=dispatch.worlds.end()){
            auto *client=found->second;
            if(client->world && !client->hasModalTool()){
                CommandEditorScope scope(client->commandViewOverride,client->editorForShell(owner));
                const auto key=dynamicAcceleratorKey(XLookupKeysym(&event->xkey,0));
                const auto result=client->world->DispatchAccelerator(acceleratorModifiers(event->xkey.state),key);
                if(result==mushworld::WorldOptions::AcceleratorResult::dispatched)return True;
            }
        }
        return fallback(event);
    }
    void registerAcceleratorDispatcher(Widget owner){
        auto &dispatch=acceleratorDispatchers[display];
        if(dispatch.worlds.empty())dispatch.previous=XtSetEventDispatcher(display,KeyPress,dispatchWorldKey);
        dispatch.worlds.emplace(owner,this);
    }
    void unregisterAcceleratorDispatcher(Widget owner){
        const auto dispatch=acceleratorDispatchers.find(display);
        if(dispatch==acceleratorDispatchers.end())return;
        dispatch->second.worlds.erase(owner);
        if(dispatch->second.worlds.empty()){
            XtSetEventDispatcher(display,KeyPress,dispatch->second.previous);
            acceleratorDispatchers.erase(dispatch);
        }
    }
    bool hasCustomAccelerator(KeySym key,unsigned modifiers) const{
        return world && world->m_AcceleratorOverrides.count(
            acceleratorKeys::chord(acceleratorModifiers(modifiers),dynamicAcceleratorKey(key)));
    }
    static unsigned acceleratorModifiers(unsigned state){
        return (state&ShiftMask?acceleratorKeys::shift:0) |
               (state&ControlMask?acceleratorKeys::control:0) |
               (state&Mod1Mask?acceleratorKeys::alt:0);
    }
    static void scroll(Widget,XtPointer data,XtPointer event){
        auto &client=*static_cast<Client*>(data);
        client.scrollOutputTo(static_cast<XmScrollBarCallbackStruct*>(event)->value);
    }
    int total()const{return int(lines.size())+(!pending.empty());}
    mushworld::MiniRect outputTextRect(){return outputTextRect(draw);}
    mushworld::MiniRect outputTextRect(Widget draw){
        Dimension width=0,height=0;
        XtVaGetValues(draw,XmNwidth,&width,XmNheight,&height,NULL);
        if(!world || !world->textArea.active())return {0,0,width,height};
        const auto &area=world->textArea;
        const long left=std::clamp(area.left,0L,long(width)),topEdge=std::clamp(area.top,0L,long(height));
        const long right=area.right<=0?std::max(left+20,width+area.right):area.right;
        const long bottom=area.bottom<=0?std::max(topEdge+20,height+area.bottom):area.bottom;
        return {left,topEdge,std::clamp(right,left,long(width)),std::clamp(bottom,topEdge,long(height))};
    }
    void scheduleOutputResizeNotification(Widget drawing){
        if(!world || !running || !XtIsRealized(drawing))return;
        outputResizeWorld=notepadWorldInstance;
        if(outputResizeWatch)return;
        // Let Motif finish layout before a script reads or changes the output geometry.
        outputResizeWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
            auto &client=*static_cast<Client*>(data);
            client.outputResizeWatch=0;
            if(client.running && client.world && client.outputResizeWorld==client.notepadWorldInstance)
                client.world->SendToAllPluginCallbacks("OnPluginWorldOutputResized");
        },this);
    }
    void resize(bool textRectangleChanged=false){
        if(!draw||!XtIsRealized(draw))return;
        scheduleToolbarLayout();
        const bool follow=top+visibleRows>=total();
        const int previousRows=visibleRows;
        const auto rect=outputTextRect();
        visibleRows=std::max(1L,(rect.bottom-rect.top)/lineHeight);
        telnet->nawsHeight=visibleRows;

        bool wrapChanged=false;
        const bool primaryViewActive=focusedOutputView==draw || focusedCommandView==input;
        if(world && world->m_bAutoWrapWindowWidth && (primaryViewActive || textRectangleChanged)){
            if(const int pixels=outputCellWidth();pixels>0){
                const long columns=std::clamp<long>((rect.right-rect.left-2)/pixels,20,MAX_LINE_WIDTH);
                if(columns!=world->m_nWrapColumn){
                    world->m_nWrapColumn=columns;
                    prepareOutput();
                    wrapChanged=true;
                }
            }
        }
        if(fd>=0 && !connecting && telnet->m_bNAWS_wanted && (wrapChanged || previousRows!=visibleRows))
            telnet->SendWindowSizes(world->m_nWrapColumn);
        if(wrapChanged){
            updateInputWrap();
            scheduleInputResize();
        }
        if(follow)top=std::max(0,total()-visibleRows);
        updateScroll();
        redraw();
    }
    void updateScroll(){if(!bar)return;top=std::max(0,std::min(top,std::max(0,total()-visibleRows)));XtVaSetValues(bar,XmNminimum,0,XmNmaximum,std::max(visibleRows,total()),XmNsliderSize,visibleRows,XmNpageIncrement,visibleRows,XmNincrement,1,XmNvalue,top,NULL);}
    void requestOutputPaint(Widget view){
        if(!view || !XtIsRealized(view))return;
        Dimension width,height;
        XtVaGetValues(view,XmNwidth,&width,XmNheight,&height,NULL);
        XEvent event{};
        event.xexpose.type=Expose;
        event.xexpose.display=display;
        event.xexpose.window=XtWindow(view);
        event.xexpose.width=width;
        event.xexpose.height=height;
        XSendEvent(display,event.xexpose.window,False,ExposureMask,&event);
    }
    void redraw(){
        requestOutputPaint(draw);
        redrawAdditionalViews();
    }
    void clearOutputBuffer(){
        if(!world)return;
        if(outputDispatchDepth){
            clearOutputAfterDispatch=true;
            return;
        }
        clearOutputAfterDispatch=false;
        deleteLinesAfterDispatch.clear();
        outputFindLine=0;
        stopOutputDrag();
        selectedOutputLine=-1;highlightOutputLine=false;outputSelection.reset();
        lines.clear();telnet->ClearOutput();world->discardedOutputLines=0;
        pending.clear();top=0;changed();
    }
    void deleteOutputLines(long count){
        if(!world || !telnet->m_pCurrentLine)return;
        if(outputDispatchDepth){
            deleteLinesAfterDispatch.push_back(count);
            return;
        }
        if(telnet->m_pCurrentLine->len) --count;
        const long removed=std::min(count,long(lines.size()));
        const int first=int(lines.size()-removed);
        lines.resize(first);
        std::unique_ptr<CLine> reopened;
        if(!lines.empty() && (lines.back()->flags&COMMENT) && !lines.back()->hard_return){
            reopened=std::move(lines.back());
            lines.pop_back();
        }
        adjustOutputSelection(int(lines.size()),removed+(reopened?1:0)+(pending.empty()?0:1));
        if(outputFindLine>world->discardedOutputLines+long(lines.size()))outputFindLine=0;
        telnet->ResetOutputTail(removed,std::move(reopened));
        pending=spans(*telnet->m_pCurrentLine);
        changed();
    }
    void completeOutputDispatch(){
        if(outputDispatchDepth)return;
        if(clearOutputAfterDispatch)clearOutputBuffer();
        if(!deleteLinesAfterDispatch.empty()){
            auto requests=std::move(deleteLinesAfterDispatch);
            deleteLinesAfterDispatch.clear();
            for(long count:requests)deleteOutputLines(count);
        }
        trimOutput();
    }
    void trimOutput(){
        if(outputDispatchDepth || !world)return;
        // The upstream list includes the current, still writable line.
        const size_t limit=world->m_maxlines;
        constexpr size_t jump=100; // JUMP_SIZE in doc.h
        if(limit<jump || lines.size()<limit)return;
        const size_t drop=((lines.size()-limit)/jump+1)*jump;
        lines.erase(lines.begin(),lines.begin()+drop);
        adjustOutputSelection(0,drop);
        world->discardedOutputLines+=drop;
        top=std::max(0,top-int(drop));
        for(auto &view:additionalViews){
            view->top=std::max(0,view->top-int(drop));
            view->previousCount=std::max(0,view->previousCount-int(drop));
        }
    }
    void changed(){
        if(!outputPaused)top=std::max(0,total()-visibleRows);
        updateScroll();
        redraw();
        setLabel(fields[1],std::to_string(lines.size()));
    }
    void append(string text,int flags=COMMENT){
        auto &d=document();
        if(flags&COMMENT)d.Note(text.c_str());
        else {
            if(text.size()<2||text.substr(text.size()-2)!="\r\n")text+="\r\n";
            d.DisplayMsg(text.data(),text.size(),flags);
        }
    }
    bool syncOutputPalette(){
        if(!world || !telnet)return false;
        const auto &d=*world;
        if(telnet->m_bAlternativeInverse==d.m_bAlternativeInverse &&
           telnet->m_bCustom16isDefaultColour==d.m_bCustom16isDefaultColour &&
           std::equal(d.m_normalcolour,d.m_normalcolour+8,telnet->m_normalcolour) &&
           std::equal(d.m_boldcolour,d.m_boldcolour+8,telnet->m_boldcolour) &&
           std::equal(d.m_customtext,d.m_customtext+16,telnet->m_customtext) &&
           std::equal(d.m_customback,d.m_customback+16,telnet->m_customback))return false;
        telnet->m_bAlternativeInverse=d.m_bAlternativeInverse;
        telnet->m_bCustom16isDefaultColour=d.m_bCustom16isDefaultColour;
        std::copy(d.m_normalcolour,d.m_normalcolour+8,telnet->m_normalcolour);
        std::copy(d.m_boldcolour,d.m_boldcolour+8,telnet->m_boldcolour);
        std::copy(d.m_customtext,d.m_customtext+16,telnet->m_customtext);
        std::copy(d.m_customback,d.m_customback+16,telnet->m_customback);
        return true;
    }
    std::vector<DisplaySpan> spans(const CLine &line){
        std::vector<DisplaySpan> result;int offset=0;
        for(POSITION pos=line.styleList.GetHeadPosition();pos;){CStyle *style=line.styleList.GetNext(pos);
            COLORREF fg,bg;telnet->GetStyleRGB(style,fg,bg);
            if(style->iLength)result.push_back({string(line.text+offset,style->iLength),fg,bg,style->iFlags});
            offset+=style->iLength;
        }return result;
    }
    void acceptLine(std::unique_ptr<CLine> line){
        // Trigger and note callbacks can change max_output_lines while the
        // paragraph still holds pointers into this buffer.
        struct Dispatch {
            Client &client;
            bool previous;
            explicit Dispatch(Client &c):client(c),previous(c.processingRetainedLine){
                ++client.outputDispatchDepth;client.processingRetainedLine=true;
            }
            ~Dispatch(){
                client.processingRetainedLine=previous;
                --client.outputDispatchDepth;
                client.completeOutputDispatch();
            }
        } dispatch(*this);
        bool hard=line->hard_return;if(hard)pending.clear();unsigned flags=line->flags;lines.push_back(std::move(line));
        if(world && !shellFocused){
            if(world->m_new_lines++==0){
                refreshPeerToolbarActivity();
                if(!world->m_new_activity_sound.IsEmpty() && world->m_new_activity_sound!=NOSOUNDLIT)
                    world->PlaySoundFile(world->m_new_activity_sound);
            }
        }
        if(!hard||!world||(flags&(USER_INPUT|HORIZ_RULE)))return;
        size_t end=lines.size(),begin=end-1;
        while(begin&& !lines[begin-1]->hard_return&&lines[begin-1]->flags==flags)--begin;
        CLineList paragraph;std::set<CLine*> members;
        for(size_t i=begin;i<end;++i){paragraph.AddTail(lines[i].get());members.insert(lines[i].get());}
        try {
            if(flags&COMMENT){world->LogNoteParagraph(paragraph);return;}
            auto result=world->BeginParagraph(paragraph);
            if(result->omit){
                processingRetainedLine=false;
                lines.erase(std::remove_if(lines.begin(),lines.end(),[&](const std::unique_ptr<CLine>& item){return members.count(item.get())!=0;}),lines.end());
                adjustOutputSelection(begin,end-begin);
                if(top>=int(begin))top=std::max(0,top-int(end-begin));
            }
            world->FinishParagraph(*result);
        }catch(CException *error){message(shell,error->what());error->Delete();}
        catch(const std::exception &error){message(shell,error.what());}
    }
    #include "output_images.inc"
    void paintTextAreaFill(GC gc,Drawable window,Dimension width,Dimension height){
        const auto &area=world->textArea;
        if(!area.active() || area.fillStyle==1)return;
        auto pixel=[&](long colour){return outputColours->pixel(colour&0xffffff);};
        XSetForeground(display,gc,pixel(area.fillColour));
        if(area.fillStyle==0){
            XFillRectangle(display,window,gc,0,0,width,height);
            return;
        }
        const auto brush=mushworld::miniBrush(area.borderColour,area.fillColour,area.fillStyle);
        char rows[8]{};
        for(int y=0;y<8;++y)for(int x=0;x<8;++x)
            if(brush(x,y)==(area.borderColour&0xffffff))rows[y]|=1<<x;
        const Pixmap stipple=XCreateBitmapFromData(display,window,rows,8,8);
        if(!stipple)return;
        XSetForeground(display,gc,pixel(area.borderColour));
        XSetBackground(display,gc,pixel(area.fillColour));
        XSetStipple(display,gc,stipple);
        XSetFillStyle(display,gc,FillOpaqueStippled);
        XFillRectangle(display,window,gc,0,0,width,height);
        XSetFillStyle(display,gc,FillSolid);
        XFreePixmap(display,stipple);
    }
    void paint(){
        paintWorldView(draw,form,gc,top,visibleRows,outputBackground,outputForeground,true);
    }
    void paintWorldView(Widget draw,Widget form,GC gc,int top,int visibleRows,
                        OutputImageCache &background,OutputImageCache &foreground,bool primary){
        if(!gc||!XtIsRealized(draw))return;
        ++outputRedrawCount;
        if(world && !world->m_PluginList.empty() && !inOutputDrawCallback){
            // Update the miniwindows before either drawing layer uses their pixels.
            inOutputDrawCallback=true;
            world->SendToAllPluginCallbacks("OnPluginDrawOutputWindow",long(top)+1,
                long(top)*lineHeight-world->m_iPixelOffset,"",false,false);
            inOutputDrawCallback=false;
        }
        struct RestoreMiniwindows {
            struct State {mushworld::CMiniWindow *window;mushworld::MiniRect rectangle;bool hidden;};
            std::vector<State> states;
            ~RestoreMiniwindows(){
                for(const auto &state:states){
                    state.window->m_rect=state.rectangle;
                    state.window->m_bTemporarilyHide=state.hidden;
                }
            }
        } restore;
        if(!primary && world){
            restore.states.reserve(world->m_MiniWindowsOrder.size());
            for(const auto &item:world->m_MiniWindowsOrder){
                auto *window=item.second;
                restore.states.push_back({window,window->m_rect,window->m_bTemporarilyHide!=0});
            }
        }
        Dimension outputWidth,outputHeight;
        XtVaGetValues(draw,XmNwidth,&outputWidth,XmNheight,&outputHeight,NULL);
        if(!outputWidth || !outputHeight)return;
        int depth;
        Pixel backgroundPixel;
        XtVaGetValues(draw,XmNdepth,&depth,XmNbackground,&backgroundPixel,NULL);
        const Window output=XtWindow(draw);
        // Present the text and miniwindows together, as the Windows view does.
        const Pixmap window=XCreatePixmap(display,output,outputWidth,outputHeight,depth);
        const auto textRect=outputTextRect(draw);
        const bool inset=world && world->textArea.active();
        const long borderWidth=inset?std::clamp(world->textArea.borderWidth,0L,32767L):0;
        const long padding=inset?std::clamp(world->textArea.borderOffset,0L,32767L):0;
        const long fillInset=borderWidth+padding;
        const long left=std::max(0L,textRect.left-fillInset),topEdge=std::max(0L,textRect.top-fillInset);
        const long right=std::min(long(outputWidth),textRect.right+fillInset);
        const long bottom=std::min(long(outputHeight),textRect.bottom+fillInset);
        if(world){
            if(syncOutputPalette() && !pending.empty() && telnet->m_pCurrentLine && telnet->m_pCurrentLine->len)
                pending=spans(*telnet->m_pCurrentLine);
            XSetForeground(display,gc,outputColours->pixel(world->OutputBackgroundColour()));
            if(inset && world->textArea.fillStyle!=1){
                paintTextAreaFill(gc,window,outputWidth,outputHeight);
                XSetForeground(display,gc,outputColours->pixel(world->OutputBackgroundColour()));
                XFillRectangle(display,window,gc,left,topEdge,right-left,bottom-topEdge);
            }else XFillRectangle(display,window,gc,0,0,outputWidth,outputHeight);
        }else{
            XSetForeground(display,gc,backgroundPixel);
            XFillRectangle(display,window,gc,0,0,outputWidth,outputHeight);
        }
        paintOutputImage(world?world->backgroundImage:nullptr,world?world->m_iBackgroundMode:0,background,draw,form,window,gc);
        if(borderWidth){
            XSetForeground(display,gc,outputColours->pixel(world->textArea.borderColour&0xffffff));
            const long horizontal=std::min(borderWidth,bottom-topEdge);
            const long vertical=std::min(borderWidth,right-left);
            XFillRectangle(display,window,gc,left,topEdge,right-left,horizontal);
            XFillRectangle(display,window,gc,left,bottom-horizontal,right-left,horizontal);
            XFillRectangle(display,window,gc,left,topEdge,vertical,bottom-topEdge);
            XFillRectangle(display,window,gc,right-vertical,topEdge,vertical,bottom-topEdge);
        }
        paintMiniwindows(world.get(),draw,form,window,gc,*outputColours,miniwindowPixmaps,true);
        if(inset){
            XRectangle clip{short(textRect.left),short(textRect.top),
                static_cast<unsigned short>(textRect.right-textRect.left),
                static_cast<unsigned short>(textRect.bottom-textRect.top)};
            XSetClipRectangles(display,gc,0,0,&clip,1,Unsorted);
        }
        const auto textPixel=[this](COLORREF colour){
            return outputColours->pixel(world?world->TranslateOutputColour(colour):colour);
        };
        for(int row=0;normal && row<visibleRows;++row){int index=top+row;std::vector<DisplaySpan> rendered;if(index<int(lines.size()))rendered=spans(*lines[index]);const std::vector<DisplaySpan> *runs=index<int(lines.size())?&rendered:(index==int(lines.size())?&pending:nullptr);if(!runs)break;int x=textRect.left+2,y=textRect.top+row*lineHeight+ascent;
            if(index<int(lines.size()) && (lines[index]->flags&HORIZ_RULE)){
                const int inset=x+10;
                const int width=textRect.right-textRect.left-24;
                if(width>0){
                    const int middle=textRect.top+row*lineHeight+std::max(1,lineHeight/2);
                    XSetForeground(display,gc,textPixel(RGB(132,132,132)));
                    XFillRectangle(display,window,gc,inset,middle,width,1);
                    XSetForeground(display,gc,textPixel(RGB(198,198,198)));
                    XFillRectangle(display,window,gc,inset,middle+1,width,1);
                }
            }
            const bool wholeLine=primary && highlightOutputLine && index==selectedOutputLine;
            size_t column=0;
            for(const auto &span:*runs){
                XFontSet font=outputFont(span);
                auto drawText=[&](size_t begin,size_t end,bool selected){
                    if(begin==end)return;
                    string text=worldToLocal(span.text.substr(begin,end-begin));
                    XSetForeground(display,gc,textPixel(selected?span.bg:span.fg));
                    XSetBackground(display,gc,textPixel(selected?span.fg:span.bg));
                    XmbDrawImageString(display,window,font,gc,x,y,text.data(),text.size());
                    int width=XmbTextEscapement(font,text.data(),text.size());
                    if((span.flags&UNDERLINE) && (!world || world->m_bShowUnderline))XDrawLine(display,window,gc,x,y+1,x+width,y+1);
                    if(span.flags&STRIKEOUT)XDrawLine(display,window,gc,x,y-ascent/3,x+width,y-ascent/3);
                    x+=width;
                };
                const size_t length=span.text.size();
                if(primary && outputSelection && index>=outputSelection->first.row && index<=outputSelection->second.row){
                    const auto &match=*outputSelection;
                    auto offset=[&](size_t byte){return byte<=column?size_t(0):std::min(length,byte-column);};
                    const size_t begin=index==match.first.row?offset(match.first.column):0;
                    const size_t end=index==match.second.row?offset(match.second.column):length;
                    drawText(0,begin,false);
                    drawText(begin,end,true);
                    drawText(end,length,false);
                }else drawText(0,length,wholeLine);
                column+=length;
            }
        }
        if(inset)XSetClipMask(display,gc,None);
        paintOutputImage(world?world->foregroundImage:nullptr,world?world->m_iForegroundMode:0,foreground,draw,form,window,gc);
        paintMiniwindows(world.get(),draw,form,window,gc,*outputColours,miniwindowPixmaps,false);
        XSetGraphicsExposures(display,gc,False);
        XCopyArea(display,window,output,gc,0,0,outputWidth,outputHeight,0,0);
        XFreePixmap(display,window);
        XFlush(display);
    }
    void setWindowUrgency(bool urgent){
        if(!shell || !XtIsRealized(shell))return;
        const Window window=XtWindow(shell);
        XWMHints *existing=XGetWMHints(display,window);
        XWMHints hints{};
        if(existing){
            hints=*existing;
            XFree(existing);
        }
        if(bool(hints.flags&XUrgencyHint)==urgent)return;
        if(urgent)hints.flags|=XUrgencyHint;
        else hints.flags&=~XUrgencyHint;
        XSetWMHints(display,window,&hints);
    }
    void updateStatusClock(){
        if(!fields[4])return;
        const long long elapsed=connectedAt?std::max(0LL,activitySeconds()-statusClockStart):-1;
        if(elapsed==shownStatusSeconds)return;
        shownStatusSeconds=elapsed;
        string text;
        if(elapsed>=86400)
            text=mushworld::CFormat("%lldd %02lldh %02lldm %02llds",
                elapsed/86400,elapsed/3600%24,elapsed/60%60,elapsed%60).str();
        else if(elapsed>=3600)
            text=mushworld::CFormat("%02lldh %02lldm %02llds",elapsed/3600,elapsed/60%60,elapsed%60).str();
        else if(elapsed>=60)
            text=mushworld::CFormat("%02lldm %02llds",elapsed/60,elapsed%60).str();
        else if(elapsed>=0)
            text=mushworld::CFormat("%02llds",elapsed).str();
        setLabel(fields[4],text);
    }
    void resetStatusClock(){
        statusClockStart=activitySeconds();
        updateStatusClock();
    }
    void scheduleTimers(){timerWatch=XtAppAddTimeOut(context,App.m_nTimerInterval?App.m_nTimerInterval*1000:MIN_TIMER_INTERVAL,[](XtPointer pointer,XtIntervalId*){
        auto *client=static_cast<Client*>(pointer);client->timerWatch=0;client->frameSound.reap();
        // CDE can transfer keyboard focus between related shells without
        // delivering the matching Motif notification to the new editor.
        if(!client->additionalViews.empty())client->refreshWorldFocus();
        for(int stream=0;stream<2;++stream){
            auto &download=client->mediaDownloads[stream];
            if(download.complete() && client->world){
                client->world->SoundWithSettings(download.path.c_str(),download.volume,download.plays,
                    stream,download.priority,download.continuation,{});
            }
        }
        desktopChildren.erase(std::remove_if(desktopChildren.begin(),desktopChildren.end(),[](pid_t child){
            const pid_t result=waitpid(child,nullptr,WNOHANG);
            return result==child || (result<0 && errno==ECHILD);
        }),desktopChildren.end());
        try{if(client->world)client->world->CheckTimers();}
        catch(CException *error){message(client->shell,error->what());error->Delete();}
        catch(const std::exception &error){message(client->shell,error.what());}
        client->updateStatusClock();
        if(client->running)client->scheduleTimers();
    },this);}
    void setQueueRate(int rate){if(queueWatch){XtRemoveTimeOut(queueWatch);queueWatch=0;}queueRate=rate;if(rate>0)queueWatch=XtAppAddTimeOut(context,rate,queueTick,this);}
    static void queueTick(XtPointer p,XtIntervalId*){auto *a=static_cast<Client*>(p);a->queueWatch=0;if(a->world)a->world->queueTimer.OnTimer(0);if(a->queueRate>0)a->queueWatch=XtAppAddTimeOut(a->context,a->queueRate,queueTick,a);}
    #include "clipboard.inc"
    void displaySimulatedInput(string bytes){
        if(bytes.empty())return;
        prepareOutput();
        telnet->FilterTelnet(bytes.data(),bytes.size());
        world->m_iNoteStyle=telnet->m_iNoteStyle;
    }
    void prepareOutput(){auto &d=*world;
        telnet->m_font=normal; // Original CHARSET handler checks for an output font.
        telnet->m_nWrapColumn=d.m_nWrapColumn;telnet->m_bUTF_8=d.m_bUTF_8;
        telnet->m_wrap=d.m_wrap;telnet->m_indent_paras=d.m_indent_paras;
        telnet->m_bConvertGAtoNewline=d.m_bConvertGAtoNewline;
        telnet->m_bDisableCompression=d.m_bDisableCompression;
        telnet->m_strTerminalIdentification=d.m_strTerminalIdentification;
        const int capacity=d.m_nWrapColumn*(d.m_bUTF_8?4:1);
        CLine *current=telnet->m_pCurrentLine;
        if(current && current->iMemoryAllocated<capacity){
            auto text=std::make_unique<char[]>(capacity);
            std::memcpy(text.get(),current->text,current->len);
            delete[] current->text;
            current->text=text.release();
            current->iMemoryAllocated=capacity;
        }
        syncOutputPalette();
        telnet->onDisplayLine=[this](std::unique_ptr<CLine> line){acceptLine(std::move(line));};
        telnet->onDisplayChanged=[this]{pending=spans(*telnet->m_pCurrentLine);changed();};
        if(!telnet->displayEnabled)telnet->EnableDisplay();
    }
    void syncNoteState(){auto &d=*world;
        telnet->m_bNotesNotWantedNow=d.m_bNotesNotWantedNow;
        telnet->m_bNotesInRGB=d.m_bNotesInRGB;telnet->m_iNoteStyle=d.m_iNoteStyle;
        telnet->m_iNoteTextColour=d.m_iNoteTextColour;telnet->m_iNoteColourFore=d.m_iNoteColourFore;telnet->m_iNoteColourBack=d.m_iNoteColourBack;
        telnet->m_echo_colour=d.m_echo_colour;telnet->m_bKeepCommandsOnSameLine=d.m_bKeepCommandsOnSameLine;
    }
    bool confirmQuestion(const CString &text,bool defaultCancel=false){
        struct Decision {bool done=false,yes=false;Widget dialog=nullptr;};
        auto decision=std::make_shared<Decision>();
        decision->dialog=question(shell,text.str(),[decision]{decision->yes=true;decision->done=true;},[decision]{decision->done=true;},true);
        if(defaultCancel)XtVaSetValues(decision->dialog,XmNdefaultButton,XmMessageBoxGetChild(decision->dialog,XmDIALOG_CANCEL_BUTTON),NULL);
        XtAddCallback(decision->dialog,XmNdestroyCallback,[](Widget,XtPointer p,XtPointer){auto *d=static_cast<Decision*>(p);d->done=true;d->dialog=nullptr;},decision.get());
        while(!decision->done&&running)XtAppProcessEvent(context,XtIMAll);
        if(decision->dialog)XtDestroyWidget(decision->dialog);
        return decision->yes;
    }
    void scheduleScriptWatch(){
        scriptWatch=XtAppAddTimeOut(context,1000,[](XtPointer p,XtIntervalId*){
            auto *client=static_cast<Client*>(p);client->scriptWatch=0;
            try{if(client->world){CFileStatus current;CFile::GetStatus(client->world->m_strScriptFilename,current);
                if(current.m_mtime!=client->lastScriptNotice){client->lastScriptNotice=current.m_mtime;client->world->OnScriptFileChanged();}}}
            catch(CException *e){message(client->shell,e->what());e->Delete();}
            catch(const std::exception &e){message(client->shell,e.what());}
            if(client->watchingScript&&!client->scriptWatch)client->scheduleScriptWatch();
        },this);
    }
    void watchScript(bool enabled){
        if(scriptWatch){XtRemoveTimeOut(scriptWatch);scriptWatch=0;}watchingScript=enabled;
        if(enabled&&world){lastScriptNotice=world->m_timeScriptFileMod;scheduleScriptWatch();}
    }
    void runWorldHandler(mushworld::DISPID &dispatch,const CString &name,const char *type,const char *reason){
        try{if(world)mushworld::InvokeWorldHandler(*world,dispatch,name,type,reason);}
        catch(CException *e){message(shell,e->what());e->Delete();}
        catch(const std::exception &e){message(shell,e.what());}
    }
    void closeScriptWorld(){lastMapAction.clear();lastMapReverse.clear();if(pluginBox)XtDestroyWidget(pluginBox);watchScript(false);if(world)runWorldHandler(world->m_dispidWorldClose,world->m_strWorldClose,"world close","closing world");}
    void bindSound(mushworld::WorldOptions &d){
        if(!d.soundBuffers)d.soundBuffers=frameSound.createBank();
        d.onSound=[this](const CString &filename){
            CString path=filename;path.Replace("\\","/");
            configureFrameMidi();
            const bool played=frameSound.play(path);
            if(played)(windows?windows->soundWatch:standaloneMusicWatch).schedule(context,frameSound);
            else if(!frameSound.midiError().empty())message(shell,frameSound.midiError());
            return played;
        };
        d.onSoundSettings=[this](const CString &filename,int volume,int plays,int stream,int priority,int continuation,std::vector<std::string> alternatives){
            CString path=filename;path.Replace("\\","/");
            for(auto &candidate:alternatives)std::replace(candidate.begin(),candidate.end(),'\\','/');
            configureFrameMidi();
            const bool played=frameSound.play(path,volume,plays,stream,priority,continuation,alternatives);
            if(played)(windows?windows->soundWatch:standaloneMusicWatch).schedule(context,frameSound);
            else if(!frameSound.midiError().empty())message(shell,frameSound.midiError());
            return played;
        };
        d.onMspDownload=[this](const string &url,string root,const string &file,int stream,
                               int volume,int plays,int priority,int continuation){
            auto &download=mediaDownloads[stream];
            if(url.empty()){download.cancel();return true;}
            if(stream==0 && download.child>0 && priority<=download.priority)return false;
            if(root.empty())return false;
            std::replace(root.begin(),root.end(),'\\','/');
            if(root.back()!='/')root+='/';
            if(!prepareMediaDirectory(root,file))return false;
            return download.start(url,root+file,volume,plays,priority,continuation);
        };
        d.onStopSoundStream=[this](bool music){mediaDownloads[music].cancel();frameSound.stopStream(music);};
        d.onCancelSound=[this]{for(auto &download:mediaDownloads)download.cancel();frameSound.cancel();};
    }
    void bindProtocol(){
        telnet->nawsHeight=visibleRows;
        telnet->mxpIdleSeconds=[this]{
            return world->m_bSendMXP_AFK_Response?long(activitySeconds()-world->lastPlayerActivity):-1L;
        };
        telnet->listMxpOptions=[this]{return world->MxpNumericOptions();};
        telnet->getMxpOption=[this](const CString &name){return world->GetOption(name);};
        telnet->onMxpRecommendation=[this](const CString &name,const CString &value){
            const auto result=world->ApplyMxpRecommendation(name,value);
            if(result==MxpRecommendation::applied){
                telnet->m_bUnderlineHyperlinks=world->m_bUnderlineHyperlinks;
                telnet->m_bUseCustomLinkColour=world->m_bUseCustomLinkColour;
            }
            return result;
        };
        telnet->onPacketDebug=[this](const char *data,int size){
            if(world->m_bDebugIncomingPackets)
                world->Debug_Packets("Incoming",data,size,world->m_iInputPacketCount);
        };
        telnet->carriageReturnClearsLine=[this]{return bool(world->m_bCarriageReturnClearsLine);};
        telnet->onBell=[this]{
            if(!world->m_enable_beeps)return;
            if(world->m_strBeepSound.IsEmpty())XBell(display,0);
            else world->PlaySoundFile(world->m_strBeepSound);
        };
        telnet->onPluginNotify=[this](const string &name){world->SendToAllPluginCallbacks(name);};
        telnet->onPluginText=[this](const string &name,const char *text,bool stop){return world->SendToAllPluginCallbacks(name,text,stop);};
        telnet->onPluginNumberText=[this](const string &name,long argument,const string &text,bool yes,bool no){return world->SendToAllPluginCallbacks(name,argument,text,yes,no);};
        telnet->globalEntities=&App.m_EntityMap;telnet->customEntities=&world->m_CustomEntityMap;
        world->onMxpElementReport=[this](bool server){return telnet->MxpElementReport(server);};
        world->onDebugActionReport=[this] {
            std::vector<CString> report;
            std::set<CAction *> seen;
            const auto appendAction = [&](CAction *action) {
                if (!action || !seen.insert(action).second) return;
                report.push_back(mushworld::CFormat("Item %i, Count: %i", int(seen.size()),
                                         action->GetReferenceCount()));
                report.push_back(mushworld::CFormat("Send: %s", (LPCTSTR)action->m_strAction));
                if (!action->m_strHint.IsEmpty())
                    report.push_back(mushworld::CFormat("Hint: %s", (LPCTSTR)action->m_strHint));
                if (!action->m_strVariable.IsEmpty())
                    report.push_back(mushworld::CFormat("Var : %s", (LPCTSTR)action->m_strVariable));
                report.emplace_back("");
            };
            for (POSITION pos = telnet->m_ActionList.GetHeadPosition(); pos;)
                appendAction(telnet->m_ActionList.GetNext(pos));

            // MXP links awaiting text expansion are held directly by styles.
            const auto appendLine = [&](const CLine *line) {
                if (!line) return;
                for (POSITION pos = line->styleList.GetHeadPosition(); pos;) {
                    const CStyle *style = line->styleList.GetNext(pos);
                    if (style->iFlags & ACTIONTYPE) appendAction(style->pAction);
                }
            };
            for (const auto &line : lines) appendLine(line.get());
            for (const auto &line : telnet->readyLines) appendLine(line.get());
            appendLine(telnet->m_pCurrentLine);
            int count = int(seen.size());
            report.push_back(mushworld::TFormat("%i action%s.", count, count == 1 ? "" : "s"));
            return report;
        };
        telnet->m_iUseMXP=world->m_iUseMXP;
        telnet->puebloDetectionEnabled=[this]{return world && world->m_bPueblo;};
        telnet->puebloNonce=[]{
            unsigned char random[16];
            if(RAND_bytes(random,sizeof random)!=1)return string();
            const char hex[]="0123456789abcdef";
            string nonce;
            for(unsigned char byte:random){nonce+=hex[byte>>4];nonce+=hex[byte&15];}
            return nonce;
        };
        telnet->onPuebloReply=[this](const CString &reply){world->SendMsg(reply,false,false,false);};
        telnet->m_bUnderlineHyperlinks=world->m_bUnderlineHyperlinks;
        telnet->m_bUseCustomLinkColour=world->m_bUseCustomLinkColour;
        telnet->m_iHyperlinkColour=world->m_iHyperlinkColour;
        telnet->resolveMxpColour=::SetColour;
        telnet->m_bIgnoreMXPcolourChanges=world->m_bIgnoreMXPcolourChanges;
        telnet->onMxpWorldEvent=[this](bool start){
            if(start)runWorldHandler(world->m_dispidOnMXP_Start,world->m_strOnMXP_Start,"MXP startup","starting MXP");
            else runWorldHandler(world->m_dispidOnMXP_Stop,world->m_strOnMXP_Stop,"MXP shutdown","stopping MXP");
        };
        telnet->retainedMxpLines=[this](long first,CLineList &buffer){
            for(auto it=lines.rbegin();it!=lines.rend()&&(*it)->m_nLineNumber>=first;++it)
                buffer.AddHead(it->get());
        };
        telnet->onMxpCloseTag=[this](const CString &tag,const CString &text){
            if(world->m_dispidOnMXP_CloseTag!=mushworld::DISPID_UNKNOWN)
                mushworld::InvokeWorldHandler(*world,world->m_dispidOnMXP_CloseTag,world->m_strOnMXP_CloseTag,
                    "MXP close tag",CString("closing MXP tag ")+tag,{}, {tag.str(),text.str()});
            if(world->m_bPluginProcessesCloseTag)
                world->SendToAllPluginCallbacks("OnPluginMXPcloseTag",mushworld::CFormat("%s,%s",(LPCTSTR)tag,(LPCTSTR)text),false);
        };
        telnet->onMxpVariable=[this](const CString &name,const CString &text){
            world->StoreMxpVariable(name,text);
            if(world->m_dispidOnMXP_SetVariable!=mushworld::DISPID_UNKNOWN)
                mushworld::InvokeWorldHandler(*world,world->m_dispidOnMXP_SetVariable,world->m_strOnMXP_SetVariable,
                    "MXP set variable",CString("setting MXP variable ")+name,{}, {name.str(),text.str()});
            if(world->m_bPluginProcessesSetVariable)
                world->SendToAllPluginCallbacks("OnPluginMXPsetVariable",
                    mushworld::CFormat("%s=%s",(LPCTSTR)name,(LPCTSTR)text),false);
        };
        telnet->onMxpOpenTag=[this](const CString &tag,const CString &args,const CMUSHclientDoc::CArgumentList &parsed){
            if(world->m_bPluginProcessesOpenTag &&
               !world->SendToAllPluginCallbacks("OnPluginMXPopenTag",
                   mushworld::CFormat("%s,%s",(LPCTSTR)tag,(LPCTSTR)args),true))return true;
            if(world->m_dispidOnMXP_OpenTag==mushworld::DISPID_UNKNOWN)return false;
            std::map<string,string> values;
            for(POSITION pos=parsed.GetHeadPosition();pos;){
                auto *arg=parsed.GetNext(pos);
                values[arg->strName.IsEmpty()?std::to_string(arg->iPosition):arg->strName.str()]=arg->strValue.str();
            }
            return mushworld::InvokeWorldHandler(*world,world->m_dispidOnMXP_OpenTag,world->m_strOnMXP_OpenTag,
                "MXP open tag",CString("opening MXP tag ")+tag,{}, {tag.str(),args.str()},&values,true);
        };
        telnet->onMxpLogin=[this](bool password){
            using Result=CMUSHclientDoc::MxpLoginResult;
            if(!world || fd<0 || connecting || !atWorldAddress() ||
                world->m_connect_now!=mushworld::eConnectMXP)return Result::disabled;
            if(password && world->m_nTotalLinesSent>10)return Result::tooLate;
            const CString &credential=password?world->m_password:world->m_name;
            if(credential.IsEmpty())return Result::missing;
            const CString packet=credential+"\r\n";
            world->SendPacket(packet,packet.GetLength());
            return Result::sent;
        };
        telnet->onMxpDiagnostic=[this](int level,int number,const CString &text){
            const char levels[]=" EWIA";
            string severity(1,level>=0 && level<5?levels[level]:'?');
            long line=long(lines.size()+telnet->readyLines.size())+1;
            if(world->m_dispidOnMXP_Error!=mushworld::DISPID_UNKNOWN &&
               mushworld::InvokeWorldHandler(*world,world->m_dispidOnMXP_Error,world->m_strOnMXP_Error,
                   "MXP Error","processing MXP error",{double(number),double(line)},
                   {severity,text.str()},nullptr,true))return;
            if(world->m_bPluginProcessesError)
                world->SendToAllPluginCallbacks("OnPluginMXPerror",mushworld::CFormat("%s,%d,%ld,%s",
                    severity.c_str(),number,line,(LPCTSTR)text),false);
            if(level<=world->m_iMXPdebugLevel)
                note("MXP Messages - "+world->m_mush_name.str(),mushworld::CFormat("%s %5d: (%5ld) %s%s",
                    severity.c_str(),number,line,(LPCTSTR)text,ENDLINE).str(),false,false,true,false,false);
        };
    }
    void hideHotspotTip(){
        if(tipWatch){XtRemoveTimeOut(tipWatch);tipWatch=0;}
        if(hotspotTip){XtDestroyWidget(hotspotTip);hotspotTip=nullptr;}
        tipText.clear();
    }
    Cursor blankOutputCursor(){
        const char bitmap[]={0};
        const auto window=XtWindow(draw);
        Pixmap bits=XCreateBitmapFromData(display,window,bitmap,1,1);
        XColor black{};
        Cursor blank=XCreatePixmapCursor(display,bits,bits,&black,&black,0,0);
        XFreePixmap(display,bits);
        return blank;
    }
    void updateHotspotFeedback(){
        const auto *spot=world?miniPointer.hover(*world):nullptr;
        static const unsigned shapes[]={XC_left_ptr,XC_hand2,XC_xterm,XC_crosshair,XC_watch,XC_center_ptr,
            XC_bottom_right_corner,XC_bottom_left_corner,XC_sb_h_double_arrow,XC_sb_v_double_arrow,
            XC_fleur,XC_pirate,XC_question_arrow};
        auto link=!spot && linkPointerInside?outputLinkAt(linkPointerX,linkPointerY):std::optional<OutputLink>{};
        int cursor=spot && spot->m_Cursor>=0 && spot->m_Cursor<13?int(spot->m_Cursor):link?1:-1;
        // A script's blank cursor differs from inheritance of the native cursor.
        if(scriptCursor)cursor=*scriptCursor<0?-2:*scriptCursor;
        if(cursor!=hotspotCursor && XtIsRealized(draw)){
            if(cursor==-1) XUndefineCursor(display,XtWindow(draw));
            else {
                Cursor shape=cursor==-2?blankOutputCursor():XCreateFontCursor(display,shapes[cursor]);
                XDefineCursor(display,XtWindow(draw),shape);
                XFreeCursor(display,shape);
            }
            hotspotCursor=cursor;
        }
        string text=spot?spot->m_sTooltipText:link?outputLinkHint(*link):"";
        if(text==tipText)return;
        hideHotspotTip();
        if(text.empty())return;
        tipText=text;
        tipWatch=XtAppAddTimeOut(context,650,[](XtPointer p,XtIntervalId*){
            auto *client=static_cast<Client*>(p);client->tipWatch=0;
            auto *spot=client->world?client->miniPointer.hover(*client->world):nullptr;
            Window root,child;int rx,ry,x,y;unsigned state;
            if(!XQueryPointer(client->display,XtWindow(client->draw),&root,&child,&rx,&ry,&x,&y,&state))return;
            auto link=!spot?client->outputLinkAt(x,y):std::optional<OutputLink>{};
            const string current=spot?spot->m_sTooltipText:link?outputLinkHint(*link):"";
            if(current!=client->tipText){client->hideHotspotTip();return;}
            string text=client->tipText;
            auto tab=text.find('\t');if(tab!=string::npos)text[tab]='\n';
            client->hotspotTip=XtVaCreatePopupShell("hotspotTip",overrideShellWidgetClass,client->shell,
                XtNsaveUnder,True,NULL);
            Widget caption=XtVaCreateManagedWidget("tooltip",xmLabelWidgetClass,client->hotspotTip,NULL);
            setLabel(caption,text);
            XtRealizeWidget(client->hotspotTip);
            Dimension w,h;XtVaGetValues(client->hotspotTip,XtNwidth,&w,XtNheight,&h,NULL);
            Screen *screen=XtScreen(client->draw);
            XtVaSetValues(client->hotspotTip,XtNx,std::max(0,std::min(rx+12,WidthOfScreen(screen)-int(w))),
                XtNy,std::max(0,std::min(ry+18,HeightOfScreen(screen)-int(h))),NULL);
            XtPopup(client->hotspotTip,XtGrabNone);
        },this);
    }
    void bindGraphics(mushworld::WorldOptions &d){
        d.onFontFamilies=[this]{
            auto families=availableFontFamilies();
            privateFonts.list(families);
            return families;
        };
        d.onScriptDebugger=[this](const mushworld::ScriptDebugSession &session){return scriptDebugger(session);};
        d.onSystemQuery=[this](mushworld::WorldOptions::SystemQuery query,long index){
            using Query=mushworld::WorldOptions::SystemQuery;
            switch(query){
            case Query::deviceCaps:return scriptDeviceCaps(index);
            case Query::metrics:return scriptSystemMetric(index);
            case Query::colour:return scriptSystemColour(index);
            }
            return 0L;
        };
        d.onScriptFilePicker=[this](const mushworld::ScriptFilePicker &options){
            return scriptFilePicker(options);
        };
        d.onScriptFontPicker=[this](const string &name,int size,long colour){
            return scriptFontPicker(name,size,colour);
        };
        d.onScriptInputBox=[this](const mushworld::ScriptInputBox &box){return scriptInputBox(box);};
        d.onScriptListBox=[this](const string &message,const string &title,const vector<string> &labels,
                                 const vector<int> &initial,mushworld::ScriptSelectionMode mode){
            if(mode==mushworld::ScriptSelectionMode::dropdown)
                return scriptDropDown(message,title,labels,initial);
            return scriptListBox(message,title,labels,initial,mode==mushworld::ScriptSelectionMode::multiple);
        };
        d.onScriptMessageBox=[this](const string &text,const string &title,const vector<string> &buttons,
                                   char icon,int defaultButton){
            return scriptMessageBox(text,title,buttons,icon,defaultButton);
        };
        d.miniDrawing=miniDrawing.get();
        d.onRepaint=[this]{
            // Changes made by a draw callback appear in the current paint.
            if(!inOutputDrawCallback){redraw();XFlush(display);}
        };
        bindSpellCheck(d);
        d.onProgressDialog=[this](LPCTSTR title){
            return std::make_unique<MotifProgressDialog>(shell,context,progressDialogs,title);
        };
    }
    std::map<int,XtInputId> udpWatches;
    void watchUdp(int descriptor,bool open){
        if(open){
            udpWatches[descriptor]=XtAppAddInput(context,descriptor,
                reinterpret_cast<XtPointer>(XtInputReadMask),[](XtPointer data,int *fd,XtInputId*){
                    auto &client=*static_cast<Client*>(data);
                    if(client.world)client.world->ReceiveUdp(*fd);
                },this);
            return;
        }
        auto watch=udpWatches.find(descriptor);
        if(watch!=udpWatches.end()){
            XtRemoveInput(watch->second);
            udpWatches.erase(watch);
        }
    }
    void bind(){connectedAt=connectionDuration=0;resetStatusClock();auto &d=*world;d.lastPlayerActivity=activitySeconds();outputPaused=d.m_bStartPaused;scriptInputFont.reset();scriptOutputFont.reset();setOutputScrollbarVisible(true);bindGraphics(d);
        d.onPickColour=[this](long suggested){return colourPicker(true,suggested);};
        auto chat=std::make_unique<ChatSessions>(context,d,[this](const string &name,const string &ip){
            return confirmQuestion(("Incoming chat call from "+name+" ("+ip+"). Accept it?").c_str(),true);
        });
        chat->chooseReceiveFile=[this](const string &sender,const string &name,long size){
            const string title="Receive chat file from "+sender+" ("+std::to_string(size)+" bytes)";
            const string directory=world->m_strChatSaveDirectory.IsEmpty()?string():
                Make_Absolute_Path(world->m_strChatSaveDirectory).str()+"/";
            return chatFilePicker(shell,title,directory+name,true);
        };
        chat->chooseSendFile=[this]{return chatFilePicker(shell,"Send chat file","",false);};
        d.chat=std::move(chat);
        d.onUdpWatch=[this](int fd,bool open){watchUdp(fd,open);};
        d.onUdpMessage=[&d](const CString &plugin,const CString &script,const char *text){d.CallPlugin(plugin,script,text);};
        updateInputFont();
        updateInputColours();
        updateInputWrap();
        updateOutputFont();
        lineHeight=outputRowHeight();
        resize();
        syncActiveView();
        miniPointer=MiniPointer{};linkPointerInside=false;scriptCursor.reset();updateHotspotFeedback();
        d.onHotspotAdded=[this](mushworld::CMiniWindow &mw,const char *id){miniPointer.added(*world,mw,id);};
        bindSound(d);bindProtocol();
        mushworld::BindLuaCallbacks(d);
        d.onScriptWatch=[this](bool enabled){watchScript(enabled);};
        d.onConfirmScriptReload=[this](const CString &text){return confirmQuestion(text);};
        bindInfoBar(d);
        d.onTraceStart=[this]{
            if(telnet && telnet->m_pCurrentLine && telnet->m_pCurrentLine->len){
                telnet->StartNewLine(true,telnet->m_pCurrentLine->flags);
                telnet->DispatchDisplayLines();
            }
        };
        d.onScriptError=[this](const CString &text){if(world)world->ColourNote("white","red",text);};
        selectedOutputLine=-1;highlightOutputLine=false;outputSelection.reset();
        outputFindText.clear();outputFindLine=0;stopOutputDrag();
        d.onBookmark=[this](long index,bool set){selectedOutputLine=index;highlightOutputLine=set;outputSelection.reset();redraw();};
        d.readOutputSelection=[this]() -> mushworld::WorldOptions::OutputSelection {
            const auto range=selectedOutputRange();
            if(!range)return {};
            return {range->first.row+1,range->second.row+1,
                    long(range->first.column)+1,long(range->second.column)+1};
        };
        d.outputLineAt=[this](long number){
            return size_t(number)<=lines.size()?lines[number-1].get():telnet->m_pCurrentLine;
        };
        d.outputLineCount=[this]{
            return long(lines.size())+(!processingRetainedLine && telnet && telnet->m_pCurrentLine?1:0);
        };
        d.onOptionChanged=[this,limitOption=d.GetOptionIndex("max_output_lines"),
                           terminalOption=d.GetAlphaOptionIndex("terminal_identification"),
                           fontNameOption=d.GetAlphaOptionIndex("output_font_name"),
                           defaultFontOption=d.GetOptionIndex("use_default_output_font"),
                           inputFontOption=d.GetAlphaOptionIndex("input_font_name"),
                           defaultInputOption=d.GetOptionIndex("use_default_input_font"),
                           inputTextOption=d.GetOptionIndex("input_text_colour"),
                           inputBackgroundOption=d.GetOptionIndex("input_background_colour"),
                           wrapInputOption=d.GetOptionIndex("wrap_input"),
                           wrapColumnOption=d.GetOptionIndex("wrap_column"),
                           pixelOffsetOption=d.GetOptionIndex("pixel_offset"),
                           autoResizeOption=d.GetOptionIndex("auto_resize_command_window"),
                           minInputLinesOption=d.GetOptionIndex("auto_resize_minimum_lines"),
                           maxInputLinesOption=d.GetOptionIndex("auto_resize_maximum_lines"),
                           speedwalkDelayOption=d.GetOptionIndex("speed_walk_delay"),
                           noEchoOption=d.GetOptionIndex("no_echo_off")](int option,bool alpha){
            if(alpha){
                if(option==terminalOption)telnet->m_strTerminalIdentification=world->m_strTerminalIdentification;
                if(option==fontNameOption){scriptOutputFont.reset();updateOutputFont();}
                if(option==inputFontOption){scriptInputFont.reset();updateInputFont();}
                return;
            }
            if(option==defaultFontOption){scriptOutputFont.reset();updateOutputFont();}
            if(option==defaultInputOption){scriptInputFont.reset();updateInputFont();}
            if(option==inputTextOption || option==inputBackgroundOption)updateInputColours();
            if(option==wrapInputOption || option==wrapColumnOption || option==pixelOffsetOption){
                updateInputWrap();
                scheduleInputResize();
            }
            if(option==autoResizeOption || option==minInputLinesOption || option==maxInputLinesOption)
                scheduleInputResize();
            if(option==speedwalkDelayOption && fd>=0 && !connecting && queueRate!=world->m_iSpeedWalkDelay)
                world->queueTimer.ChangeTimerRate(world->m_iSpeedWalkDelay);
            if(option==noEchoOption)telnet->m_bNoEchoOff=world->m_bNoEchoOff;
            if(option==limitOption){trimOutput();changed();}
            const auto previousWidth=telnet->m_nWrapColumn;
            prepareOutput();
            if(world->m_bNAWS!=telnet->m_bNAWS){
                telnet->m_bNAWS=world->m_bNAWS;
                if(fd>=0 && !connecting){
                    if(telnet->m_bNAWS)telnet->Send_IAC_WILL(TELOPT_NAWS);
                    else {telnet->m_bNAWS_wanted=false;telnet->Send_IAC_WONT(TELOPT_NAWS);}
                }
            }else if(fd>=0 && !connecting && telnet->m_bNAWS_wanted && previousWidth!=world->m_nWrapColumn)
                telnet->SendWindowSizes(world->m_nWrapColumn);
            const int height=outputRowHeight();
            if(lineHeight!=height){lineHeight=height;resize();}
            else redraw();
            const auto previousMode=telnet->m_iUseMXP;
            telnet->m_iUseMXP=world->m_iUseMXP;
            telnet->m_bUnderlineHyperlinks=world->m_bUnderlineHyperlinks;
            telnet->m_bUseCustomLinkColour=world->m_bUseCustomLinkColour;
            telnet->m_iHyperlinkColour=world->m_iHyperlinkColour;
            telnet->m_bIgnoreMXPcolourChanges=world->m_bIgnoreMXPcolourChanges;
            if(previousMode!=telnet->m_iUseMXP && fd>=0 && !connecting){
                if(telnet->m_iUseMXP==eNoMXP && telnet->m_bMXP)telnet->MXP_Off(true);
                else if(telnet->m_iUseMXP==eUseMXP && !telnet->m_bMXP)telnet->MXP_On(false,true);
            }
        };
        d.onFlushOutstandingNotes=[this]{prepareOutput();syncNoteState();telnet->OutputOutstandingLines();};
        d.onPacket=[this](const string &s){wire(s.data(),s.size());};
        d.onResetMxp=[this]{telnet->MXP_Off();};
        d.onFlashIcon=[this]{setWindowUrgency(true);};
        d.onResetStatusTime=[this]{resetStatusClock();};
        d.onSetCursor=[this](int cursor){scriptCursor=cursor;updateHotspotFeedback();};
        d.onToolbarPosition=[this](short which,bool floating,short side,long top,long left){
            return positionToolbar(which,floating,side,top,left);
        };
        d.onGlobalOption=[this](LPCTSTR name,CString &value){return globalPreferenceValue(name,value);};
        d.onDisplay=[this](const string &s,int flags){prepareOutput();syncNoteState();telnet->DisplayMsg(s.data(),s.size(),flags);world->m_iNoteStyle=telnet->m_iNoteStyle;};
        d.onSimulate=[this](string bytes){displaySimulatedInput(std::move(bytes));};
        d.onDebugEditSource=[this](const CString &source){editWorldSource(source);};
        d.onDebugProtocol=[this] {
            mushworld::WorldOptions::DebugProtocol state;
            state.compressing=telnet->m_bCompress;
            state.naws=telnet->m_bNAWS_wanted;
            state.compressed=telnet->m_nTotalCompressed;
            state.uncompressed=telnet->m_nTotalUncompressed;
            state.compressionTime=telnet->m_iCompressionTimeTaken;
            state.doCount=telnet->m_nCount_IAC_DO;
            state.dontCount=telnet->m_nCount_IAC_DONT;
            state.willCount=telnet->m_nCount_IAC_WILL;
            state.wontCount=telnet->m_nCount_IAC_WONT;
            state.subCount=telnet->m_nCount_IAC_SB;
            std::copy_n(telnet->m_bClient_sent_IAC_DO,256,state.sentDo);
            std::copy_n(telnet->m_bClient_sent_IAC_DONT,256,state.sentDont);
            std::copy_n(telnet->m_bClient_sent_IAC_WILL,256,state.sentWill);
            std::copy_n(telnet->m_bClient_sent_IAC_WONT,256,state.sentWont);
            std::copy_n(telnet->m_bClient_got_IAC_DO,256,state.gotDo);
            std::copy_n(telnet->m_bClient_got_IAC_DONT,256,state.gotDont);
            std::copy_n(telnet->m_bClient_got_IAC_WILL,256,state.gotWill);
            std::copy_n(telnet->m_bClient_got_IAC_WONT,256,state.gotWont);
            return state;
        };
        d.onFrame=[this]{return XtIsRealized(shell)?static_cast<long>(XtWindow(shell)):0L;};
        d.onFrameBackground=[this](COLORREF colour){
            const Pixel background=outputColours->pixel(colour&0xffffff);
            XtVaSetValues(form,XmNbackground,background,NULL);
            XtVaSetValues(paned,XmNbackground,background,NULL);
        };
        d.onTransparency=[this](long key,short opacity){
            if(!XtIsRealized(shell) || key!=-1)return false;
            const string selection="_NET_WM_CM_S"+std::to_string(XScreenNumberOfScreen(XtScreen(shell)));
            const Atom manager=XInternAtom(display,selection.c_str(),True);
            if(!manager || XGetSelectionOwner(display,manager)==None)return false;
            const Atom property=XInternAtom(display,"_NET_WM_WINDOW_OPACITY",False);
            const auto alpha=std::clamp<int>(opacity,0,255);
            if(alpha==255)XDeleteProperty(display,XtWindow(shell),property);
            else{
                const unsigned long value=0x01010101UL*alpha;
                XChangeProperty(display,XtWindow(shell),property,XA_CARDINAL,32,PropModeReplace,
                                reinterpret_cast<const unsigned char*>(&value),1);
            }
            return true;
        };
        auto fontFiles=std::make_shared<PrivateFonts::Files>();
        d.onAddFont=[fontFiles](LPCTSTR path){return privateFonts.add(path,*fontFiles);};
        d.onLiveInfo=[this,fontFiles](long id){
            mushworld::NativeStringVariant value;
            // Preserve the original information IDs and Lua value types.
            const auto dimension=[this,&value](Widget widget,bool width) {
                Dimension size=0;
                if(widget)XtVaGetValues(widget,width?XmNwidth:XmNheight,&size,NULL);
                world->SetUpVariantLong(value,widget?long(size):-1L);
            };
            switch(id){
            case 69: world->SetUpVariantString(value,translatorPath);break;
            case 70: world->SetUpVariantString(value,translatorLocale);break;
            case 115: world->SetUpVariantBool(value,mushworld::TranslatorLoaded());break;
            case 75: world->SetUpVariantString(value,telnet->m_IAC_subnegotiation_data.c_str());break;
            case 76: world->SetUpVariantString(value,fontFiles->empty()?"":fontFiles->front()->path.c_str());break;
            case 82: world->SetUpVariantString(value,preferencesPath.c_str());break;
            case 84: world->SetUpVariantString(value,scriptBrowsingDirectory.c_str());break;
            case 101: world->SetUpVariantBool(value,telnet->m_bNoEcho);break;
            case 120: world->SetUpVariantBool(value,bar && XtIsManaged(bar));break;
            case 103: world->SetUpVariantBool(value,telnet->m_bCompress);break;
            case 104: world->SetUpVariantBool(value,telnet->m_bMXP);break;
            case 105: world->SetUpVariantBool(value,telnet->m_bPuebloActive);break;
            case 114: world->SetUpVariantBool(value,outputPaused &&
                (world->m_pActiveCommandView || world->m_pActiveOutputView));break;
            case 125: world->SetUpVariantBool(value,fullscreen);break;
            case 272: world->SetUpVariantLong(value,world->textArea.left);break;
            case 273: world->SetUpVariantLong(value,world->textArea.top);break;
            case 274: world->SetUpVariantLong(value,world->textArea.right);break;
            case 275: world->SetUpVariantLong(value,world->textArea.bottom);break;
            case 276: world->SetUpVariantLong(value,world->textArea.borderOffset);break;
            case 277: world->SetUpVariantLong(value,world->textArea.borderWidth);break;
            case 278: world->SetUpVariantLong(value,world->textArea.fillColour);break;
            case 279: world->SetUpVariantLong(value,world->textArea.fillStyle);break;
            case 280:
            case 281:
                if(draw){
                    Dimension size;
                    XtVaGetValues(draw,id==280?XmNheight:XmNwidth,&size,NULL);
                    world->SetUpVariantLong(value,size);
                }
                break;
            case 282: world->SetUpVariantLong(value,world->textArea.borderColour);break;
            case 290: world->SetUpVariantLong(value,outputTextRect().left);break;
            case 291: world->SetUpVariantLong(value,outputTextRect().top);break;
            case 292: world->SetUpVariantLong(value,outputTextRect().right);break;
            case 293: world->SetUpVariantLong(value,outputTextRect().bottom);break;
            case 201: world->SetUpVariantLong(value,telnet->m_total_lines);break;
            case 206: world->SetUpVariantLong(value,long(telnet->m_nTotalUncompressed));break;
            case 207: world->SetUpVariantLong(value,long(telnet->m_nTotalCompressed));break;
            case 208: world->SetUpVariantLong(value,telnet->m_iMCCP_type);break;
            case 209: world->SetUpVariantLong(value,telnet->mxpErrors);break;
            case 210: world->SetUpVariantLong(value,telnet->mxpTags);break;
            case 211: world->SetUpVariantLong(value,long(telnet->m_iMXPentities));break;
            case 212:case 241: world->SetUpVariantLong(value,lineHeight);break;
            case 213:case 240: world->SetUpVariantLong(value,outputCellWidth());break;
            case 249:case 250: dimension(shell,id==250);break;
            case 251:case 252: dimension(toolbarGroups[0],id==252);break;
            case 253:case 254: dimension(toolbarGroups[2],id==254);break;
            case 255:case 256: dimension(toolbarGroups[3],id==256);break;
            case 259:case 260: dimension(status,id==260);break;
            case 261:case 262: {
                Window root=0,parent=0,*children=nullptr;
                unsigned count=0;
                XWindowAttributes geometry{};
                if(XtIsRealized(shell) && XQueryTree(display,XtWindow(shell),&root,&parent,&children,&count) &&
                   XGetWindowAttributes(display,parent==root?XtWindow(shell):parent,&geometry))
                    world->SetUpVariantLong(value,id==262?geometry.width:geometry.height);
                if(children)XFree(children);
                break;
            }
            case 263:case 264: dimension(shell,id==264);break;
            case 283: world->SetUpVariantLong(value,miniPointer.lastMousePosition().x);break;
            case 284: world->SetUpVariantLong(value,miniPointer.lastMousePosition().y);break;
            case 285: world->SetUpVariantBool(value,telnet->m_pCurrentLine!=nullptr);break;
            case 289: world->SetUpVariantLong(value,telnet->m_last_line_with_IAC_GA);break;
            case 294: world->SetUpVariantLong(value,scriptKeyState());break;
            case 295: world->SetUpVariantLong(value,outputRedrawCount);break;
            case 296: world->SetUpVariantLong(value,long(top)*lineHeight);break;
            case 214:case 215: world->SetUpVariantLong(value,inputFontMetric(id==215));break;
            case 257:case 258:{
                Dimension size=0;
                if(XtIsManaged(infoWidget))XtVaGetValues(infoWidget,id==257?XmNheight:XmNwidth,&size,NULL);
                world->SetUpVariantLong(value,size);
                break;
            }
            case 225: world->SetUpVariantLong(value,long(telnet->mxpElements.size()));break;
            default: value.vt=mushworld::VT_NULL;break;
            }
            return value;
        };
        d.onHyperlink=[this](LPCTSTR action,LPCTSTR text,LPCTSTR hint,LPCTSTR fore,LPCTSTR back,BOOL url,BOOL noUnderline){
            prepareOutput();
            syncNoteState();
            telnet->Hyperlink_Helper(action,text,hint,fore,back,url,noUnderline);
        };
        d.onTell=[this](const CString &s){prepareOutput();syncNoteState();telnet->Tell(s);world->m_iNoteStyle=telnet->m_iNoteStyle;};
        d.onNewLineColour=[this](int flags){prepareOutput();syncNoteState();telnet->SetNewLineColour(flags);};
        d.onClipboard=[this](CString &s,bool utf8){return clipboard(s,utf8);};
        d.onClipboardWrite=[this](const CString &s,bool utf8){if(!writeClipboard(s,utf8))message(shell,"The clipboard is busy. The trigger could not copy its text.");};
        d.commandView.editor.onRead=[this](mushworld::CommandEditor &edit){
            Widget input=commandEditorWidget();
            string local=getText(input);XmTextPosition first,last;
            if(!XmTextGetSelectionPosition(input,&first,&last))first=last=XmTextGetInsertionPosition(input);
            edit.text=localToWorld(local).c_str();
            edit.first=localToWorld(local.substr(0,localBytePosition(local,first))).size();
            edit.last=localToWorld(local.substr(0,localBytePosition(local,last))).size();
            edit.caret=localToWorld(local.substr(0,localBytePosition(local,XmTextGetInsertionPosition(input)))).size();
        };
        d.commandView.editor.onWrite=[this](const mushworld::CommandEditor &edit){
            Widget input=commandEditorWidget();
            bool previous=inputWrite;inputWrite=true;string local=worldToLocal(edit.text.str());
            if(getText(input)!=local)setText(input,local);
            XmTextPosition first=localCharacterCount(worldToLocal(edit.text.Left(edit.first).str()));
            XmTextPosition last=localCharacterCount(worldToLocal(edit.text.Left(edit.last).str()));
            Time time=XtLastTimestampProcessed(display);
            if(first!=last)XmTextSetSelection(input,first,last,time);else XmTextClearSelection(input,time);
            XmTextPosition caret=localCharacterCount(worldToLocal(edit.text.Left(edit.caret).str()));
            XmTextSetInsertionPosition(input,caret);inputWrite=previous;refreshMenus();
        };
        d.commandView.onCompletionLines=[this]{completionLines.RemoveAll();
            size_t count=std::min(lines.size(),size_t(std::max<long>(0,world->m_iTabCompletionLines)));
            for(size_t i=lines.size()-count;i<lines.size();++i)completionLines.AddTail(lines[i].get());
            if(telnet&&telnet->m_pCurrentLine)completionLines.AddTail(telnet->m_pCurrentLine);return &completionLines;};
        d.commandView.onConfirm=[this](const CString &text){return confirmQuestion(text,true);};
        d.commandView.onLayout=[this]{refreshMenus();};
        d.onCommandWindowHeight=[this](short height){
            Dimension paneHeight=0;
            XtVaGetValues(inputPane,XmNheight,&paneHeight,NULL);
            const int available=commandPaneAvailableHeight(paneHeight);
            const int minimum=std::min(9,available);
            if(height>available)return mushworld::eBadParameter;
            applyCommandPaneHeight(std::max(minimum,int(height)),minimum,available);
            return mushworld::eOK;
        };
        d.commandView.onUnpause=[this]{outputPaused=false;if(top+visibleRows<total()){top=std::max(0,total()-visibleRows);updateScroll();redraw();}};
        d.commandView.editor.Write();
        scheduleInputResize();
        d.onStatus=[this](const CString &s){setLabel(fields[0],s.str());};
        d.onSetSelection=[this](long first,long last,long start,long end){
            setScriptOutputSelection(first,last,start,end);
        };
        d.onSetScroll=[this](long position,bool visible){setScriptOutputScroll(position,visible);};
        d.onTextRectangle=[this]{resize(true);};
        d.onScriptInputFont=[this](LPCTSTR name,short points,short weight,bool italic){
            scriptInputFont=resolveScriptFont(name,points,weight,italic);
            updateInputFont();
        };
        d.onScriptOutputFont=[this](LPCTSTR name,short points){
            scriptOutputFont=resolveScriptFont(name,points,400,false);
            updateOutputFont();
        };
        d.onPauseOutput=[this](bool paused){
            outputPaused=paused;
            refreshMenus();
        };
        d.onDeleteOutput=[this]{clearOutputBuffer();};
        d.onDeleteLines=[this](long count){deleteOutputLines(count);};
        d.onUnseenLinesChanged=[this]{
            refreshPeerToolbarActivity();
            if(windows)windows->updateActivity();
        };
        d.onNotepad=[this](const CString &title,const CString &text,bool replace,bool fresh){note(title.str(),text.str(),replace,fresh);};
        d.onPacketDebugNotepad=[this](const CString &title,const CString &text){
            note(title.str(),text.str(),false,false,true,false,false);
        };
        d.onNotepadText=[this](const CString &title){
            auto *pad=findNotepad(title.str());
            return pad?CString(encoding(getText(pad->editor),nl_langinfo(CODESET),"UTF-8").c_str()):CString();
        };
        d.onNotepadList=[this](bool all){
            std::vector<CString> titles;
            auto collect=[&](const Client &client){
                for(const auto *pad:client.notepads)
                    if(all || pad->worldInstance==notepadWorldInstance)titles.emplace_back(pad->title.c_str());
            };
            if(all && windows)for(const auto &client:windows->clients)collect(*client);
            else collect(*this);
            return titles;
        };
        d.onWorldPosition=[this](bool actual,mushworld::WorldOptions::ShellGeometry &position){
            if(!actual && normalWorldGeometry){
                position=*normalWorldGeometry;
                return true;
            }
            return currentWorldGeometry(position);
        };
        d.onMoveWorldWindow=[this](const mushworld::WorldOptions::ShellGeometry &position){moveWorldGeometry(position);};
        d.onWorldWindowStatus=[this](short status){
            switch(status){
            case 1: command(mushmenu::ID_WINDOW_MAXIMIZE);break;
            case 2: command(mushmenu::ID_WINDOW_MINIMIZE);break;
            case 3: case 4: command(mushmenu::ID_WINDOW_RESTORE);break;
            }
        };
        d.onNotepadPosition=[this](const CString &title, mushworld::WorldOptions::ShellGeometry &position){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            Position left,top;
            Dimension width,height;
            XtVaGetValues(pad->shell,XmNx,&left,XmNy,&top,XmNwidth,&width,XmNheight,&height,NULL);
            position={left,top,width,height};
            return true;
        };
        d.onMoveNotepad=[this](const CString &title, const mushworld::WorldOptions::ShellGeometry &position){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            if(pad->placed)applyNotepadGeometry(*pad,position);
            else pad->pendingGeometry=position;
            return true;
        };
        d.onNotepadColour=[this](const CString &title, COLORREF foreground, COLORREF background){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            if(!pad->colours){
                XWindowAttributes attributes{};
                if(!XGetWindowAttributes(display,XtWindow(pad->editor),&attributes))return false;
                pad->colours.reset(new OutputColours(display,attributes));
            }
            const auto keep=mushworld::WorldOptions::keepNotepadColour;
            Pixel text,paper;
            XtVaGetValues(pad->editor,XmNforeground,&text,XmNbackground,&paper,NULL);
            if(foreground!=keep)text=pad->colours->pixel(foreground);
            if(background!=keep)paper=pad->colours->pixel(background);
            XtVaSetValues(pad->editor,XmNforeground,text,XmNbackground,paper,NULL);
            return true;
        };
        d.onNotepadFont=[this](const CString &title,const CString &name,short size,short style){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            setNotepadFont(*pad,name.str(),size,style);
            return true;
        };
        d.onNotepadSaveMethod=[this](const CString &title, short method){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            pad->saveMethod=static_cast<Notepad::SaveMethod>(method);
            return true;
        };
        d.onNotepadCommand=[this](const CString &title,mushworld::WorldOptions::NotepadCommand command,const CString &path,bool flag){
            auto *pad=findNotepad(title.str());
            if(!pad)return false;
            switch(command){
            case mushworld::WorldOptions::NotepadCommand::activate:focusNotepad(*pad);return true;
            case mushworld::WorldOptions::NotepadCommand::save:return saveNamedNotepad(*pad,path.str(),flag);
            case mushworld::WorldOptions::NotepadCommand::close:return closeNotepad(*pad,flag);
            case mushworld::WorldOptions::NotepadCommand::readOnly:XmTextSetEditable(pad->editor,!flag);return true;
            }
            return false;
        };
        d.onReconnect=[this]{if(!address.empty())connectTo(address);};
        d.onOpenWorld=[this](LPCTSTR name){
            if(!windows || !running || !*name)return false;
            try{return windows->openWorld(*this,Make_Absolute_Path(name).str())!=nullptr;}
            catch(CException *error){message(shell,error->what());error->Delete();}
            catch(const std::exception &error){message(shell,error.what());}
            return false;
        };
        d.onActivateWorld=[this]{activateWorldWindow();};
        d.onOpenBrowser=[this](LPCTSTR url){return openBrowserUrl(url,true);};
        d.onHelp=[this](LPCTSTR topic){scriptHelp(topic);};
        d.onDoCommand=[this](LPCTSTR name){return postScriptCommand(name);};
        d.onCommandMenu=[this](LPCTSTR items,LPCTSTR initial){return commandMenu(items,initial);};
        d.onInternalCommands=[]{
            mushworld::NativeValueArray names;
            names.CreateOneDim(mushworld::VT_VARIANT,sizeof internalCommands/sizeof *internalCommands);
            long index=0;
            for(const auto &entry:internalCommands){
                const mushworld::NativeStringVariant value{CString(entry.name)};
                names.PutElement(&index,&value);
                ++index;
            }
            return names.Detach();
        };
        d.onWindowTitleChanged=[this]{updateWorldTitle();};
        d.onSaveWorld=[this](LPCTSTR name,bool copy){return saveWorldFromScript(name,copy);};
        d.onConnectionRequest=[this](bool open){return requestScriptConnection(open);};
        d.onConnectionDuration=[this]{return connectedAt?long(activitySeconds()-connectedAt):0L;};
        d.onNeedConnection=[this]{question(shell,"The connection to this world is not open. Attempt to reconnect?",[this]{if(address.empty())prompt(shell,"Enter host:port","",[this](string s){if(!s.empty())connectTo(s);});else connectTo(address);});};
        d.onQueueChanged=[this](unsigned count){setLabel(fields[2],"Queued: "+std::to_string(count));refreshMenus();};
        d.queueTimer.onRate=[this](int rate){setQueueRate(rate);};
        d.OutputOutstandingLines();
    }
    #include "notepad.inc"
    #include "output-navigation.inc"
    #include "script-immediate.inc"
    #include "command-history.inc"
    #include "input-tools.inc"
    #include "edit-tools.inc"
    #include "spell-check.inc"
    #include "help-menu.inc"
    #include "chat-dialogs.inc"
    #include "world-info.inc"
    #include "info-bar.inc"
    #include "additional-world-views.inc"
    void updateWorldTitle(){
        // CDE gives each world one shell. Use the world title for its icon
        // and let the main title override the window caption when both are set.
        const string worldTitle=world?world->m_mush_name.str():"MUSHclient";
        string caption=world?worldTitle+" - MUSHclient":worldTitle;
        string iconName=worldTitle;
        if(world && !world->m_strWindowTitle.IsEmpty())
            caption=iconName=world->m_strWindowTitle.str();
        if(world && !world->m_strMainWindowTitle.IsEmpty())
            caption=world->m_strMainWindowTitle.str();
        XtVaSetValues(shell,XtNtitle,caption.c_str(),XtNiconName,iconName.c_str(),NULL);
        for(const auto &view:additionalViews)titleAdditionalView(*view,caption);
    }
    void updateWorldTitleAndAddress(){
        address=world->m_server.IsEmpty()||world->m_server=="0.0.0.0"||world->m_port<=0?"":world->m_server.str()+":"+std::to_string(world->m_port);
        updateWorldTitle();
    }
    void startWorld(std::unique_ptr<mushworld::WorldOptions> next,const string &path,bool forceConnect){
        if(path.empty()){
            next->m_bUseDefaultInputFont=!defaultInputFont.empty();
            next->m_bUseDefaultOutputFont=!defaultOutputFont.empty();
        }
        clearAdditionalViews();closeScriptWorld();disconnect();if(world){world->CloseOwnedPlugins();world->DisableScripting();}setQueueRate(0);if(world)world->queueTimer.onRate=nullptr;cancelScriptConnection();telnet.reset(new CMUSHclientDoc);pending.clear();lines.clear();top=0;outputRedrawCount=0;world=std::move(next);++notepadWorldInstance;lastTestInput.clear();tree.reset();worldPath=path;bind();
        if(path.empty()&&!defaultMacrosFile.empty())world->m_bUseDefaultMacros=true;
        if(path.empty()&&!defaultAliasesFile.empty())world->m_bUseDefaultAliases=true;
        if(usesDefaultAliases())loadItemSet(shell,XML_ALIASES,defaultAliasesFile,true,false);
        if(path.empty()&&!defaultTriggersFile.empty())world->m_bUseDefaultTriggers=true;
        if(usesDefaultTriggers())loadItemSet(shell,XML_TRIGGERS,defaultTriggersFile,true,false);
        if(path.empty()&&!defaultTimersFile.empty())world->m_bUseDefaultTimers=true;
        if(usesDefaultTimers())loadItemSet(shell,XML_TIMERS,defaultTimersFile,true,false);
        if(usesDefaultMacros())loadMacroSet(shell,defaultMacrosFile);
        if(path.empty()&&!defaultColoursFile.empty())world->m_bUseDefaultColours=true;
        if(usesDefaultColours())loadDefaultColours(shell,false);
        updateWorldTitleAndAddress();world->m_bDisconnectOK=true;
        if(!path.empty())append("World loaded: "+path);for(const auto &error:world->errors)append(error);for(const auto &n:world->importNotes)append(n.second);
        if(world->m_bEnableScripts)world->CreateScriptEngine();
        if(world->m_ScriptEngine)runWorldHandler(world->m_dispidWorldOpen,world->m_strWorldOpen,"world open","opening world");
        if(shellFocused)dispatchWorldFocus(true);
        if(world->m_bAcceptIncomingChatConnections){
            const long result=world->ChatAcceptCalls(world->m_IncomingChatPort);
            if(result!=mushworld::eOK && result!=mushworld::eChatAlreadyListening)
                world->Note("Could not start the chat listener for this world.");
        }
        append(world->m_ScriptEngine?"Aliases, triggers, timers and Lua scripting are active.":
            (world->m_bEnableScripts?"Scripting could not be started. Check the script errors above.":"Scripting is disabled for this world."));
        refreshMenus();
        if(windows)for(auto &peer:windows->clients)peer->refreshToolbarActions();
        const char *overrideEndpoint=getenv("MUSHCLIENT_AUTOCONNECT");
        if(!address.empty() && fd<0 && (forceConnect || (autoConnect && !(overrideEndpoint&&*overrideEndpoint))))connectTo(address);
    }
    bool open(const string &path,Widget errorParent=nullptr){std::unique_ptr<mushworld::WorldOptions> next;try{
            next.reset(new mushworld::WorldOptions);bindGraphics(*next);bindSound(*next);mushworld::BindLuaCallbacks(*next);next->m_nativePathName=Make_Absolute_Path(path.c_str());
            CFile file(next->m_nativePathName,CFile::modeRead);mushworld::CArchive archive(&file,mushworld::CArchive::load);
            {
                // The current document will be replaced, so its ID is available
                // to the incoming world. Restore registration even if loading fails.
                struct Replacing {
                    mushworld::WorldOptions *old;
                    explicit Replacing(mushworld::WorldOptions *doc):old(doc){if(old)App.worldTemplate.Remove(old);}
                    ~Replacing(){if(old)App.worldTemplate.Add(old);}
                } replacing(world.get());
                next->Serialize_World_XML(archive);
                // CDocument::OnOpenDocument clears load-time changes before the
                // world-open callback can make any user-visible edits.
                next->SetModifiedFlag(FALSE);
            }
            const string absolute=next->m_nativePathName.str();
            startWorld(std::move(next),path,false);
            rememberRecentWorld(absolute);
            return true;
        }catch(CException *e){string text=e->what();if(next)for(const auto &error:next->errors)text+="\n"+error;message(errorParent?errorParent:shell,text);e->Delete();}catch(const std::exception &e){message(errorParent?errorParent:shell,e.what());}return false;
    }
    #include "log-session.inc"
    #include "script-dialogs.inc"
    #include "script-system-info.inc"
    #include "mapper.inc"
    #include "startup-list.inc"
    static string formatRgb(COLORREF colour){
        char text[8];
        snprintf(text,sizeof text,"#%02x%02x%02x",unsigned(colour&255),
            unsigned((colour>>8)&255),unsigned((colour>>16)&255));
        return text;
    }
    static bool parseRgb(Widget field,COLORREF &colour){
        const string text=getText(field);
        if(text.size()!=7 || text[0]!='#' ||
            text.find_first_not_of("0123456789abcdefABCDEF",1)!=string::npos)return false;
        const unsigned long rgb=strtoul(text.c_str()+1,nullptr,16);
        colour=RGB(rgb>>16,(rgb>>8)&255,rgb&255);
        return true;
    }
    #include "world-settings.inc"
    #include "input-settings.inc"
    #include "macro-settings.inc"
    #include "list-filter.inc"
    #include "item-set.inc"
    #include "pattern-settings.inc"
    #include "alias-settings.inc"
    #include "trigger-settings.inc"
    #include "timer-settings.inc"
    #include "variable-settings.inc"
    #include "save-world.inc"
    #include "print-output.inc"
    #include "copy-html.inc"
    #include "text-attributes.inc"
    #include "plugins.inc"
    #include "plugin-wizard.inc"
    void openDialog(){Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("openWorld"),NULL,0);configureWorldPicker(dialog,App.m_strDefaultWorldFileDirectory);XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
        XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer p,XtPointer data){char *name=nullptr;auto *c=static_cast<XmFileSelectionBoxCallbackStruct*>(data);if(XmStringGetLtoR(c->value,XmFONTLIST_DEFAULT_TAG,&name)){string path=name;XtFree(name);auto *client=static_cast<Client*>(p);XtDestroyWidget(w);if(client->windows)client->windows->openWorld(*client,path);else client->open(path);}},this);
        XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},NULL);styleDialog(dialog,"Open World");XtManageChild(dialog);
    }
    #include "connection-prefs.inc"
    void cancelPaste(){
        if(pasteWatch){XtRemoveTimeOut(pasteWatch);pasteWatch=0;}
        pasteLines.clear();
    }
    void sendPasteBatch(){
        if(pasteLines.empty() || !world || fd<0 || connecting)return;
        const auto epoch=generation;
        while(!pasteLines.empty()){
            auto entry=pasteLines.front();
            pasteLines.pop_front();
            const bool pause=pasteDelay>0 && entry.second && --pasteRemaining==0;
            world->SendMsg(entry.first,pasteEcho,false,world->LoggingInput());
            if(epoch!=generation || !world)return;
            if(pause && !pasteLines.empty()){
                pasteRemaining=pasteBatch;
                pasteWatch=XtAppAddTimeOut(context,pasteDelay,[](XtPointer data,XtIntervalId *){
                    auto *client=static_cast<Client*>(data);
                    client->pasteWatch=0;
                    client->sendPasteBatch();
                },this);
                return;
            }
        }
    }
    void pasteToWorld(){
        if(!world || fd<0 || connecting || !pasteLines.empty())return;
        CString text;
        if(!clipboard(text,world->m_bUTF_8) || text.IsEmpty())return;
        sendTextToWorld(text,false);
    }
    void sendFileToWorld(){
        if(!world || fd<0 || connecting || !pasteLines.empty())return;
        Widget dialog=XmCreateFileSelectionDialog(shell,const_cast<char*>("sendFile"),nullptr,0);
        XtVaSetValues(dialog,XmNfileTypeMask,XmFILE_REGULAR,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
        XtUnmanageChild(XmFileSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
        XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer data,XtPointer call){
            auto *client=static_cast<Client*>(data);
            auto *selection=static_cast<XmFileSelectionBoxCallbackStruct*>(call);
            char *path=nullptr;
            if(!XmStringGetLtoR(selection->value,XmFONTLIST_DEFAULT_TAG,&path))return;
            string filename=path;XtFree(path);
            struct stat info{};
            if(stat(filename.c_str(),&info)!=0 || !S_ISREG(info.st_mode)){
                message(w,"Choose a regular file.");
                return;
            }
            std::ifstream input(filename,std::ios::binary);
            string bytes;
            char buffer[8192];
            while(input.read(buffer,sizeof buffer) || input.gcount())bytes.append(buffer,input.gcount());
            if(!input.eof() || input.bad() || bytes.find('\0')!=string::npos){
                message(w,"Unable to read the requested text file.");
                return;
            }
            XtDestroyWidget(w);
            client->sendTextToWorld(bytes.c_str(),true);
        },this);
        XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},nullptr);
        styleDialog(dialog,"Send File");
        XtManageChild(dialog);
    }
    static bool transferNumber(Widget field,long minimum,long &value,long maximum=100000){
        const string input=getText(field);
        char *end=nullptr;
        value=strtol(input.c_str(),&end,10);
        return end!=input.c_str() && !*end && value>=minimum && value<=maximum;
    }
    void sendTextToWorld(const CString &text,bool file){
        if(!world || fd<0 || connecting || !pasteLines.empty())return;
        const auto epoch=generation;
        auto &d=*world;
        CString pre=file?d.m_file_preamble:d.m_paste_preamble;
        CString before=file?d.m_line_preamble:d.m_pasteline_preamble;
        CString after=file?d.m_line_postamble:d.m_pasteline_postamble;
        CString post=file?d.m_file_postamble:d.m_paste_postamble;
        bool soft=file?d.m_bFileCommentedSoftcode:d.m_bPasteCommentedSoftcode;
        bool echo=file?d.m_bSendEcho:d.m_bPasteEcho;
        long delay=file?d.m_nFileDelay:d.m_nPasteDelay;
        long batch=file?d.m_nFileDelayPerLines:d.m_nPasteDelayPerLines;
        if(file?d.m_bConfirmOnSend:d.m_bConfirmOnPaste){
            Widget dialog=mapDialog(shell,"sendTextOptions","Send to World");
            Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
            const string bytes=text.str();
            const auto lines=std::count(bytes.begin(),bytes.end(),'\n')+(!bytes.empty() && bytes.back()!='\n');
            setLabel(XtVaCreateManagedWidget("summary",xmLabelWidgetClass,box,NULL),
                "Send "+std::to_string(bytes.size())+" bytes in "+std::to_string(lines)+" lines to "+d.m_mush_name.str()+"?");
            Widget prefix=mapField(box,"preamble","Preamble",pre.str(),2);
            Widget linePrefix=mapField(box,"linePreamble","Line preamble",before.str());
            Widget lineSuffix=mapField(box,"linePostamble","Line postamble",after.str());
            Widget suffix=mapField(box,"postamble","Postamble",post.str(),2);
            Widget interval=mapField(box,"delay","Delay in milliseconds",std::to_string(delay));
            Widget linesPerBatch=mapField(box,"linesPerBatch","Lines per delay",std::to_string(batch));
            Widget useSoft=mapToggle(box,"softcode","Commented softcode",soft);
            Widget useEcho=mapToggle(box,"echo","Echo commands",echo);
            styleDialog(dialog,"Send to World");
            bool accepted=false;
            while(dialogAccepted(dialog)){
                if(!transferNumber(interval,0,delay) || !transferNumber(linesPerBatch,1,batch)){
                    message(dialog,"Enter a delay from 0 to 100000 and a line count from 1 to 100000.");
                    continue;
                }
                pre=mapValue(prefix);before=mapValue(linePrefix);after=mapValue(lineSuffix);post=mapValue(suffix);
                soft=XmToggleButtonGetState(useSoft);echo=XmToggleButtonGetState(useEcho);
                accepted=true;
                break;
            }
            XtDestroyWidget(dialog);
            if(!accepted || epoch!=generation || !world)return;
        }
        pre.Replace("\r\n","\n");pre.Replace("\n","\r\n");
        post.Replace("\r\n","\n");post.Replace("\n","\r\n");
        pasteEcho=echo;
        pasteDelay=delay;
        pasteBatch=pasteRemaining=std::max(1L,batch);
        auto add=[&](const CString &line){pasteLines.emplace_back(before+line+after,true);};
        if(!pre.IsEmpty())pasteLines.emplace_back(pre,false);
        std::istringstream inputText(text.str());
        string raw;
        CString softcode;
        bool first=true,hash=false;
        while(std::getline(inputText,raw)){
            if(!raw.empty() && raw.back()=='\r')raw.pop_back();
            CString line=raw.c_str();
            if(!soft){add(line);continue;}
            line.TrimLeft();
            if(line.IsEmpty())continue;
            if(first){hash=line[0]=='#';first=false;}
            if(line=="-"){add(softcode);softcode.Empty();continue;}
            if(hash && line[0]=='#')continue;
            if(!hash){
                int comment=line.Find("@@");
                if(comment!=-1)line=line.Left(comment);
            }
            softcode+=line;
        }
        if(soft)add(softcode);
        if(!post.IsEmpty())pasteLines.emplace_back(post,false);
        sendPasteBatch();
    }
    // A script can request a new connection while Telnet is dispatching a
    // trigger. Start it after the current event so that parser stays alive.
    enum class ScriptConnection { none,connect,disconnect,reconnect };
    ScriptConnection scriptConnection=ScriptConnection::none;
    XtIntervalId scriptCommandWatch=0;
    std::deque<std::pair<unsigned long,int>> scriptCommands;
    void scheduleScriptCommand(){
        if(scriptCommandWatch || !running || scriptCommands.empty())return;
        scriptCommandWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
            auto &client=*static_cast<Client*>(data);
            client.scriptCommandWatch=0;
            const auto pending=client.scriptCommands.front();
            client.scriptCommands.pop_front();
            if(client.running && client.world && client.notepadWorldInstance==pending.first)
                client.command(pending.second);
            client.scheduleScriptCommand();
        },this);
    }
    long postScriptCommand(const CString &name){
        for(const auto &entry:internalCommands){
            if(name.CompareNoCase(entry.name)!=0)continue;
            if(!entry.id || !running)break;
            scriptCommands.emplace_back(notepadWorldInstance,entry.id);
            scheduleScriptCommand();
            return mushworld::eOK;
        }
        return mushworld::eNoSuchCommand;
    }
    XtIntervalId scriptConnectionWatch=0;
    void cancelScriptConnection(){
        if(scriptConnectionWatch)XtRemoveTimeOut(scriptConnectionWatch);
        scriptConnectionWatch=0;
        scriptConnection=ScriptConnection::none;
    }

    long requestScriptConnection(bool open){
        using namespace mushworld;
        if(!world || !running)return eWorldClosed;
        const bool nativeOpen=world->m_iConnectPhase!=eConnectNotConnected &&
            (world->m_iConnectPhase!=eConnectDisconnecting ||
             scriptConnection==ScriptConnection::disconnect || scriptConnection==ScriptConnection::reconnect);
        const bool requestedOpen=scriptConnection==ScriptConnection::connect ||
            scriptConnection==ScriptConnection::reconnect ||
            (scriptConnection==ScriptConnection::none && nativeOpen);
        if(open && requestedOpen)return eWorldOpen;
        if(!open && !requestedOpen)return eWorldClosed;
        if(open){
            scriptConnection=nativeOpen?ScriptConnection::reconnect:ScriptConnection::connect;
        }else if(nativeOpen){
            scriptConnection=ScriptConnection::disconnect;
            world->m_bDisconnectOK=true;
            world->m_iConnectPhase=eConnectDisconnecting;
        }else{
            cancelScriptConnection();
            return eOK;
        }
        if(!scriptConnectionWatch)scriptConnectionWatch=XtAppAddTimeOut(context,0,[](XtPointer data,XtIntervalId*){
            auto *client=static_cast<Client*>(data);
            const auto request=client->scriptConnection;
            client->scriptConnectionWatch=0;
            client->scriptConnection=ScriptConnection::none;
            if(!client->running || !client->world)return;
            const auto instance=client->notepadWorldInstance;
            if(request==ScriptConnection::disconnect || request==ScriptConnection::reconnect)
                client->disconnect(true);
            if((request==ScriptConnection::connect || request==ScriptConnection::reconnect) &&
               client->running && client->world && client->notepadWorldInstance==instance &&
               !client->address.empty() && client->fd<0)
                client->connectTo(client->address);
        },this);
        return eOK;
    }

    void disconnect(bool manual=false){if(manual)cancelScriptConnection();cancelPaste();proxyStage=ProxyStage::none;
        proxyConnectRequest.clear();proxyResponse.clear();proxyAuth.clear();
        for(auto &download:mediaDownloads)download.cancel();
        if(connectedAt){connectionDuration+=activitySeconds()-connectedAt;connectedAt=0;}
        updateStatusClock();
        tls.reset();tlsContext.reset();tlsHost.clear();tlsRetry=TlsRetry::none;tlsWriteLength=0;bool wasConnected=world&&(world->m_iConnectPhase==mushworld::eConnectConnectedToMud || (world->m_iConnectPhase==mushworld::eConnectDisconnecting && world->m_pSocket));++generation;if(connectWatch){XtRemoveTimeOut(connectWatch);connectWatch=0;}if(readWatch){XtRemoveInput(readWatch);readWatch=0;}if(writeWatch){XtRemoveInput(writeWatch);writeWatch=0;}bool had=fd>=0;if(fd>=0)::close(fd);fd=-1;connecting=false;output.clear();outputOffset=0;if(world){world->m_pSocket=nullptr;world->m_iConnectPhase=mushworld::eConnectNotConnected;if(manual)world->m_bDisconnectOK=true;}
        if(status){setLabel(fields[0],"Ready");if(had&&world&&world->m_bShowConnectDisconnect)append("--- disconnected ---");refreshMenus();}if(wasConnected){refreshPeerToolbarActivity();if(telnet->m_bMXP)telnet->MXP_Off(true);runWorldHandler(world->m_dispidWorldDisconnect,world->m_strWorldDisconnect,"world disconnect","disconnecting from world");world->SendToAllPluginCallbacks("OnPluginDisconnect");}}
    void connectTo(const string &endpoint){cancelScriptConnection();auto &d=document();
        d.m_bDisconnectOK=true; // An unsuccessful connection attempt ends the retry.
        size_t colon=endpoint.rfind(':');string host=endpoint.substr(0,colon),port=colon==string::npos?"23":endpoint.substr(colon+1);char *end=nullptr;long number=strtol(port.c_str(),&end,10);
        if(host.empty()||!end||*end||number<=0||number>65535){message(shell,"Bad host or port number.");return;}
        const bool socks4=d.m_iSocksProcessing==mushworld::eProxyServerSocks4;
        const bool socks5=d.m_iSocksProcessing==mushworld::eProxyServerSocks5;
        const bool useProxy=socks4||socks5;
        if(!useProxy && d.m_iSocksProcessing!=mushworld::eProxyServerNone){message(shell,"Unsupported proxy type.");return;}
        string request,auth;
        in_addr worldIP{};
        if(socks4){
            hostent *target=gethostbyname(host.c_str());
            if(!target||target->h_addrtype!=AF_INET){message(shell,"Cannot resolve world for SOCKS 4.");return;}
            request={4,1,char(number>>8),char(number)};
            request.append(target->h_addr_list[0],4);
            std::memcpy(&worldIP,target->h_addr_list[0],sizeof worldIP);
            request+=d.m_strProxyUserName.str();
            request.push_back(0);
        }else if(socks5){
            const string user=d.m_strProxyUserName.str(),password=d.m_strProxyPassword.str();
            if(host.size()>255 || user.size()>255 || password.size()>255){message(shell,"SOCKS 5 host or credentials are too long.");return;}
            request={5,1,0,3,char(host.size())};
            request+=host;request.push_back(char(number>>8));request.push_back(char(number));
            inet_pton(AF_INET,host.c_str(),&worldIP);
            if(!user.empty()){auth={1,char(user.size())};auth+=user;auth.push_back(char(password.size()));auth+=password;}
        }
        const string peerHost=useProxy?d.m_strProxyServerName.str():host;
        const long peerPort=useProxy?d.m_iProxyServerPort:number;
        if(peerHost.empty() || peerPort<1 || peerPort>65535){message(shell,"Bad proxy host or port.");return;}
        hostent *resolved=gethostbyname(peerHost.c_str());if(!resolved||resolved->h_addrtype!=AF_INET){message(shell,"Cannot resolve connection host.");return;}
        sockaddr_in peer{};peer.sin_family=AF_INET;peer.sin_port=htons(peerPort);memcpy(&peer.sin_addr,resolved->h_addr_list[0],sizeof peer.sin_addr);
        disconnect();fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0){message(shell,strerror(errno));return;}fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);fcntl(fd,F_SETFD,FD_CLOEXEC);address=endpoint;d.m_bDisconnectOK=false;d.m_nTotalLinesSent=0;
        d.worldAddressIPv4=ntohl(useProxy?worldIP.s_addr:peer.sin_addr.s_addr);
        d.proxyAddressIPv4=useProxy?ntohl(peer.sin_addr.s_addr):0;
        d.m_iInputPacketCount=d.m_iOutputPacketCount=0;
        d.m_iConnectPhase=useProxy?mushworld::eConnectConnectingToProxy:mushworld::eConnectConnectingToMud;
        if(d.m_bUseSSL)tlsHost=host;
        proxyStage=useProxy?ProxyStage::tcp:ProxyStage::none;
        proxyConnectRequest=std::move(request);proxyAuth=std::move(auth);
        pending.clear();redraw();
        const long lastLine=telnet->m_total_lines;
        auto nextProtocol = std::make_unique<CMUSHclientDoc>();
        telnet->TransferActionsTo(*nextProtocol);
        telnet = std::move(nextProtocol);
        telnet->m_total_lines=std::max(0L,lastLine-1); // EnableDisplay reopens the current line.
        bindProtocol();telnet->onRawLog=[this](const char *text,int size){if(world&&world->m_bLogRaw)world->WriteToLog(text,size);};telnet->m_bNAWS=d.m_bNAWS;telnet->m_nWrapColumn=d.m_nWrapColumn;telnet->m_bConvertGAtoNewline=d.m_bConvertGAtoNewline;telnet->m_bUTF_8=d.m_bUTF_8;telnet->m_bNoEchoOff=d.m_bNoEchoOff;telnet->m_strTerminalIdentification=d.m_strTerminalIdentification;
        telnet->m_wrap=d.m_wrap;telnet->m_indent_paras=d.m_indent_paras;
        syncOutputPalette();
        telnet->EnableDisplay();telnet->onDisplayLine=[this](std::unique_ptr<CLine> line){acceptLine(std::move(line));};
        telnet->SetWireWriter([](void *p,const char *data,int size){static_cast<Client*>(p)->wire(data,size);},this);telnet->SetDisconnectCb([](void *p){static_cast<Client*>(p)->disconnect();},this);
        append("Connecting to "+endpoint+"...");
        connecting=true;
        connectWatch=XtAppAddTimeOut(context,10000,[](XtPointer p,XtIntervalId*){
            auto *a=static_cast<Client*>(p);a->connectWatch=0;
            if(a->connecting){a->disconnect(true);message(a->shell,"Connection timed out.");}
        },this);
        int rc=::connect(fd,reinterpret_cast<sockaddr*>(&peer),sizeof peer);
        if(rc==0)transportReady();
        else if(errno==EINPROGRESS||errno==EWOULDBLOCK)watchWrite();
        else{string error=strerror(errno);disconnect(true);message(shell,error);}
        refreshMenus();
    }
    void proxyRequest(ProxyStage stage,const string &request,size_t expected){
        proxyStage=stage;proxyExpected=expected;proxyResponse.clear();
        world->m_iConnectPhase=stage==ProxyStage::method?mushworld::eConnectAwaitingProxyResponse1:
            stage==ProxyStage::auth?mushworld::eConnectAwaitingProxyResponse2:mushworld::eConnectAwaitingProxyResponse3;
        output+=request;
        flush();
    }
    void transportReady(){
        if(proxyStage==ProxyStage::none){startWorldTransport();return;}
        readWatch=XtAppAddInput(context,fd,reinterpret_cast<XtPointer>(XtInputReadMask),readReady,this);
        if(proxyConnectRequest[0]==4)proxyRequest(ProxyStage::reply4,proxyConnectRequest,8);
        else proxyRequest(ProxyStage::method,proxyAuth.empty()?string{5,1,0}:string{5,2,0,2},2);
    }
    void proxyFailure(){
        disconnect(true);
        message(shell,"The SOCKS proxy rejected or closed the connection.");
    }
    void receiveProxy(){
        // Read only the handshake frame. A greeting in the same TCP packet
        // must remain available for the Telnet decoder after this transition.
        while(proxyResponse.size()<proxyExpected){
            char byte;
            const ssize_t count=recv(fd,&byte,1,0);
            if(count==1)proxyResponse.push_back(byte);
            else if(count<0 && errno==EINTR)continue;
            else if(count<0 && (errno==EAGAIN || errno==EWOULDBLOCK))return;
            else {proxyFailure();return;}
        }
        const unsigned char version=proxyResponse[0],status=proxyResponse[1];
        switch(proxyStage){
        case ProxyStage::method:
            if(version==5 && status==0)proxyRequest(ProxyStage::reply5,proxyConnectRequest,4);
            else if(version==5 && status==2 && !proxyAuth.empty())proxyRequest(ProxyStage::auth,proxyAuth,2);
            else proxyFailure();
            return;
        case ProxyStage::auth:
            if(version==1 && status==0)proxyRequest(ProxyStage::reply5,proxyConnectRequest,4);
            else proxyFailure();
            return;
        case ProxyStage::reply4:
            if(version!=0 || status!=90){proxyFailure();return;}
            break;
        case ProxyStage::reply5:
            if(version!=5 || status!=0 || proxyResponse[2]!=0){proxyFailure();return;}
            if(proxyExpected==4){
                switch(proxyResponse[3]){
                case 1:proxyExpected=10;break;
                case 3:proxyExpected=5;break;
                case 4:proxyExpected=22;break;
                default:proxyFailure();return;
                }
                return;
            }
            if(proxyExpected==5 && proxyResponse[3]==3){
                proxyExpected=7+static_cast<unsigned char>(proxyResponse[4]);
                return;
            }
            break;
        default:proxyFailure();return;
        }
        proxyStage=ProxyStage::none;
        proxyAuth.clear();proxyResponse.clear();proxyConnectRequest.clear();
        XtRemoveInput(readWatch);readWatch=0;
        startWorldTransport();
    }
    void tlsFailure(){
        string reason="TLS connection failed.";
        const unsigned long code=ERR_peek_last_error();
        if(code){char description[256];ERR_error_string_n(code,description,sizeof description);reason+=" "+string(description);}
        disconnect(true);message(shell,reason);
    }
    void watchRead(){
        if(!readWatch)readWatch=XtAppAddInput(context,fd,reinterpret_cast<XtPointer>(XtInputReadMask),readReady,this);
    }
    void stopWrite(){
        if(writeWatch){XtRemoveInput(writeWatch);writeWatch=0;}
    }
    void startWorldTransport(){
        if(tlsHost.empty()){connected();return;}
        ERR_clear_error();
        tlsContext.reset(SSL_CTX_new(TLS_client_method()));
        if(!tlsContext || !SSL_CTX_set_min_proto_version(tlsContext.get(),TLS1_2_VERSION) ||
           !SSL_CTX_set_default_verify_paths(tlsContext.get())){tlsFailure();return;}
        SSL_CTX_set_verify(tlsContext.get(),SSL_VERIFY_PEER,nullptr);
        const char *ca="/opt/sst/etc/ssl/certs/ca-bundle.crt";
        if(access(ca,R_OK)==0 && !SSL_CTX_load_verify_locations(tlsContext.get(),ca,nullptr)){tlsFailure();return;}
        tls.reset(SSL_new(tlsContext.get()));
        if(!tls || !SSL_set_fd(tls.get(),fd)){tlsFailure();return;}
        in_addr ip{};
        const bool numeric=inet_pton(AF_INET,tlsHost.c_str(),&ip)==1;
        if(numeric){
            if(!X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(tls.get()),tlsHost.c_str())){tlsFailure();return;}
        }else if(!SSL_set1_host(tls.get(),tlsHost.c_str()) ||
                 !SSL_set_tlsext_host_name(tls.get(),tlsHost.c_str())){tlsFailure();return;}
        SSL_set_mode(tls.get(),SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
        world->m_iConnectPhase=mushworld::eConnectAwaitingSSLHandshake;
        advanceTls();
    }
    void advanceTls(){
        ERR_clear_error();
        const int result=SSL_connect(tls.get());
        if(result==1){
            stopWrite();
            const auto epoch=generation;
            connected();
            if(epoch==generation && tls && SSL_pending(tls.get()))receive();
            return;
        }
        switch(SSL_get_error(tls.get(),result)){
        case SSL_ERROR_WANT_READ:stopWrite();watchRead();break;
        case SSL_ERROR_WANT_WRITE:
            if(readWatch){XtRemoveInput(readWatch);readWatch=0;}
            watchWrite();break;
        default:tlsFailure();break;
        }
    }
    bool atWorldAddress() const{
        return address==world->m_server.str()+":"+std::to_string(world->m_port);
    }
    void connected(){connectedSince=CTime::GetCurrentTime();document().m_tConnectTime=connectedSince;connectedAt=activitySeconds();updateStatusClock();document().lastPlayerActivity=connectedAt;if(connectWatch){XtRemoveTimeOut(connectWatch);connectWatch=0;}connecting=false;document().m_pSocket=this;document().ResetAllTimers(document().m_TimerMap);document().m_iConnectPhase=mushworld::eConnectConnectedToMud;document().queueTimer.ChangeTimerRate(document().m_iSpeedWalkDelay);setLabel(fields[0],"Connected to "+address);if(telnet->m_iUseMXP==eUseMXP)telnet->MXP_On();world->StartAutomaticLog();if(world->m_bShowConnectDisconnect)append("--- connected ---");
        auto epoch=generation;
        if(atWorldAddress()){
            CString password=world->m_password;
            const bool needsPassword=(world->m_connect_now!=mushworld::eNoAutoConnect &&
                world->m_connect_now!=mushworld::eConnectMXP && !world->m_name.IsEmpty()) ||
                world->m_connect_text.Find("%password%")!=-1;
            if(password.IsEmpty() && needsPassword){
                if(readWatch){XtRemoveInput(readWatch);readWatch=0;}
                password=promptLoginPassword(world->m_name);
            }
            if(epoch!=generation || !running)return;
            world->SendWorldLogin(password);
            if(epoch!=generation)return;
        }
        if(telnet->m_bNAWS)telnet->Send_IAC_WILL(TELOPT_NAWS);
        watchRead();refreshMenus();refreshPeerToolbarActivity();flush();runWorldHandler(world->m_dispidWorldConnect,world->m_strWorldConnect,"world connect","connecting to world");world->SendToAllPluginCallbacks("OnPluginConnect");}
    void watchWrite(){if(!writeWatch&&fd>=0)writeWatch=XtAppAddInput(context,fd,reinterpret_cast<XtPointer>(XtInputWriteMask),writeReady,this);}
    static void writeReady(XtPointer p,int*,XtInputId*){auto *a=static_cast<Client*>(p);
        if(a->tls && a->connecting){a->advanceTls();return;}
        if(a->tlsRetry==TlsRetry::readOnWrite){a->receive();return;}
        if(a->connecting && (a->proxyStage==ProxyStage::none || a->proxyStage==ProxyStage::tcp)){int error=0;socklen_t length=sizeof error;if(getsockopt(a->fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&length)<0)error=errno;if(error){a->disconnect(true);message(a->shell,strerror(error));return;}a->transportReady();}else a->flush();}
    void wire(const char *data,size_t size){
        if(fd<0||connecting)return;
        const auto epoch=generation;
        if(world){
            ++world->m_iOutputPacketCount;
            if(world->m_bDebugIncomingPackets)
                world->Debug_Packets("Sent ",data,size,world->m_iOutputPacketCount);
        }
        if(epoch!=generation)return;
        if(world)world->m_nBytesOut+=size;
        output.append(data,size);
        flush();
    }
    void flush(){
        if(fd<0 || (connecting&&(proxyStage==ProxyStage::none||proxyStage==ProxyStage::tcp)) ||
           tlsRetry==TlsRetry::readOnWrite)return;
        while(outputOffset<output.size()){
            const char *data=output.data()+outputOffset;
            const size_t length=output.size()-outputOffset;
            ssize_t n;
            if(tls){
                if(!tlsWriteLength)tlsWriteLength=std::min<size_t>(length,16384);
                ERR_clear_error();
                n=SSL_write(tls.get(),data,tlsWriteLength);
                if(n<=0){
                    const int error=SSL_get_error(tls.get(),n);
                    if(error==SSL_ERROR_WANT_READ){tlsRetry=TlsRetry::writeOnRead;stopWrite();return;}
                    if(error==SSL_ERROR_WANT_WRITE){tlsRetry=TlsRetry::none;watchWrite();return;}
                    tlsFailure();return;
                }
                tlsRetry=TlsRetry::none;tlsWriteLength=0;
            }else{
                n=::send(fd,data,length,0);
                if(n<0 && errno==EINTR)continue;
                if(n<0 && (errno==EAGAIN||errno==EWOULDBLOCK)){watchWrite();return;}
                if(n<=0){append("--- socket write failed ---");disconnect();return;}
            }
            outputOffset+=n;
        }
        output.clear();outputOffset=0;stopWrite();
    }
    static void readReady(XtPointer p,int*,XtInputId*){
        auto *a=static_cast<Client*>(p);
        if(a->tls && a->connecting){a->advanceTls();return;}
        if(a->tlsRetry==TlsRetry::writeOnRead){
            const auto epoch=a->generation;a->flush();
            if(epoch!=a->generation || a->tlsWriteLength)return;
        }
        if(a->tlsRetry!=TlsRetry::readOnWrite)a->receive();
    }
    void receive(){
        if(proxyStage!=ProxyStage::none){receiveProxy();return;}
        unsigned long epoch=generation;
        bool got=false;
        for(;;){
            auto &data=tlsReadBuffer;
            if(tls)ERR_clear_error();
            const ssize_t count=tls?SSL_read(tls.get(),data,sizeof data):recv(fd,data,sizeof data,0);
            if(count>0){
                if(tlsRetry==TlsRetry::readOnWrite){tlsRetry=TlsRetry::none;stopWrite();}
                if(world){world->m_iNoteStyle=NORMAL;telnet->m_bDisableCompression=world->m_bDisableCompression;}
                if(world){++world->m_iInputPacketCount;world->m_nBytesIn+=count;}
                telnet->Receive(data,count);
                if(epoch!=generation)return;
                got=true;
            }else if(tls){
                const int error=SSL_get_error(tls.get(),count);
                if(error==SSL_ERROR_WANT_READ){
                    if(tlsRetry==TlsRetry::readOnWrite){tlsRetry=TlsRetry::none;stopWrite();}
                    break;
                }
                if(error==SSL_ERROR_WANT_WRITE){tlsRetry=TlsRetry::readOnWrite;watchWrite();break;}
                if(got){pending=spans(*telnet->m_pCurrentLine);changed();}
                if(error==SSL_ERROR_ZERO_RETURN)disconnect();
                else tlsFailure();
                return;
            }else if(count<0 && errno==EINTR)continue;
            else if(count<0 && (errno==EAGAIN||errno==EWOULDBLOCK))break;
            else{
                if(got){pending=spans(*telnet->m_pCurrentLine);changed();}
                disconnect();return;
            }
        }
        if(got){pending=spans(*telnet->m_pCurrentLine);changed();}
        if(tls && tlsRetry==TlsRetry::none && !output.empty())flush();
    }
    // The original non-UTF-8 world uses the platform's local encoding.
    bool utf8World() const{return world && world->m_bUTF_8;}
    string localToWorld(const string &text) const{
        return utf8World()?encoding(text,nl_langinfo(CODESET),"UTF-8"):text;
    }
    string worldToLocal(const string &text) const{
        return utf8World()?encoding(text,"UTF-8",nl_langinfo(CODESET)):text;
    }
    void sendInput(){sendInput(input);}
    void sendInput(Widget input){
        CommandEditorScope scope(commandViewOverride,input);
        string command=localToWorld(getText(input));
        try{
            auto &d=document();
            const bool script=d.m_bEnableScripts && !d.m_strScriptPrefix.IsEmpty() &&
                command.compare(0,d.m_strScriptPrefix.GetLength(),d.m_strScriptPrefix.str())==0;
            if(d.m_bSpellCheckOnSend && !script && !command.empty() && !d.spellAssetsDirectory.IsEmpty()){
                if(d.SpellCheckCommand(-1,-1)<=0)return;
                command=localToWorld(getText(input));
            }
            d.lastPlayerActivity=activitySeconds();
            d.m_bNoEcho=telnet->m_bNoEcho;
            d.commandView.SendCommand(command.c_str(),FALSE,TRUE);
        }
        catch(CException *e){message(shell,e->what());e->Delete();}catch(const std::exception &e){message(shell,e.what());}
        XmProcessTraversal(input,XmTRAVERSE_CURRENT);refreshMenus();}
    bool canSendToWorld() const{
        return running && world && fd>=0 && !connecting && world->m_pSocket &&
            world->m_iConnectPhase==mushworld::eConnectConnectedToMud;
    }
    bool canPaste(){
        if(!XtIsRealized(shell))return false;
        // Motif's clipboard inquiry walks the X window tree. Menu refreshes
        // also run as dialogs close, when that inquiry can see stale windows.
        const Atom clipboardAtom=XmInternAtom(display,const_cast<char*>("CLIPBOARD"),False);
        return XGetSelectionOwner(display,clipboardAtom)!=None;
    }
    void refreshMenus(){refreshRecentWorlds();refreshToolbarActions();using namespace mushmenu;bool selection=false;if(input){XmTextPosition a,b;selection=XmTextGetSelectionPosition(input,&a,&b);}bool live=fd>=0&&!connecting;
        const bool pasteAvailable=canPaste();
        for(const auto &pair:menuItems){int id=pair.first;bool enabled=helpAddress(id)!=nullptr;
            switch(id){case ID_EDIT_NOTESWORKAREA:case ID_FILE_NEW:case ID_FILE_OPEN:case ID_FILE_PREFERENCES:case ID_APP_EXIT:case ID_APP_ABOUT:case ID_CONNECTION_QUICK_CONNECT:case ID_CONNECTION_AUTOCONNECT:case ID_CONNECTION_RECONNECTONDISCONNECT:case ID_KEYS_ACTIVATECOMMANDVIEW:case ID_VIEW_STATUS_BAR:case ID_VIEW_FULLSCREENMODE:case ID_VIEW_ALWAYSONTOP:case ID_WINDOW_MINIMIZE:case ID_GAME_MINIMISEPROGRAM:case ID_WINDOW_MAXIMIZE:case ID_WINDOW_RESTORE:case ID_TEST_START:case ID_TEST_END:case ID_TEST_PAGEUP:case ID_TEST_PAGEDOWN:case ID_TEST_LINEUP:case ID_TEST_LINEDOWN:case ID_DISPLAY_NOCOMMANDECHO:enabled=true;break;
            case ID_EDIT_FLIPTONOTEPAD:case ID_GAME_WRAPLINES:case ID_DISPLAY_FREEZEOUTPUT:enabled=world!=nullptr;break;
            case ID_GAME_AUTOSAY:enabled=world&&!world->m_strAutoSayString.IsEmpty();break;
            case ID_GAME_SENDTOALLWORLDS:enabled=windows&&windows->canSend();break;case ID_FILE_RELOADDEFAULTS:enabled=usesDefaultFonts()||usesDefaultColours()||usesDefaultTriggers()||usesDefaultMacros()||usesDefaultAliases()||usesDefaultTimers();break;case ID_ACTIONS_QUIT:enabled=live;break;
            case ID_GAME_DOMAPPERCOMMENT:case ID_GAME_DOMAPPERSPECIAL:enabled=world&&world->m_bMapping;break;
            case ID_FILE_IMPORT:case ID_GAME_CONFIGURE_COMMANDS:case ID_GAME_CONFIGURE_OUTPUT:case ID_GAME_CONFIGURE_COLOURS:case ID_GAME_CONFIGURE_CUSTOM_COLOURS:case ID_DEBUG_WORLD_INPUT:case ID_GAME_CONFIGURE_SENDFILE:case ID_GAME_CONFIGURE_PASTETOWORLD:case ID_GAME_CONFIGURE_LOGGING:case ID_GAME_CONFIGURE_SCRIPTING:case ID_GAME_CONFIGURE_NAME_AND_PASSWORD:case ID_GAME_CONFIGURE_NOTES:case ID_GAME_CONFIGURE_MXPPUEBLO:case ID_GAME_PREFERENCES:case ID_GAME_CONFIGURE_MUDADDRESS:case ID_GAME_CONFIGURE_AUTOSAY:case ID_GAME_CONFIGURE_KEYPAD:case ID_GAME_CONFIGURE_MACROS:case ID_GAME_CONFIGURE_TRIGGERS:case ID_GAME_CONFIGURE_TIMERS:case ID_GAME_CONFIGURE_ALIASES:case ID_GAME_CONFIGURE_VARIABLES:case ID_GAME_MAPPER:case ID_FILE_PLUGINS:case ID_FILE_PLUGINWIZARD:case ID_FILE_SAVE:case ID_FILE_SAVE_AS:case ID_DISPLAY_STOPSOUNDPLAYING:case ID_FILE_LOGSESSION:enabled=world!=nullptr;break;case ID_FILE_CLOSE:enabled=world!=nullptr;break;case ID_FILE_OPENWORLDSINSTARTUPLIST:case ID_CONNECTION_CONNECTTOWORLDSINSTARTUPLIST:enabled=windows&&!startupWorlds.empty();break;
            case ID_CONNECTION_CONNECTTOALLOPENWORLDS:enabled=windows?windows->canConnect():fd<0&&!address.empty();break;case ID_CONNECTION_CONNECT:enabled=fd<0&&!address.empty();break;case ID_CONNECTION_DISCONNECT:enabled=fd>=0;break;
            case ID_FILE_WINSOCK:case ID_FILE_PRINT_SETUP:enabled=true;break;case ID_GAME_CONFIGURE_PRINTING:enabled=bool(world);break;case ID_FILE_PRINT_WORLD:enabled=world&&total()>0;break;case ID_FILE_SAVESELECTION:enabled=selectedOutputRange().has_value();break;case ID_EDIT_CUT:enabled=selection;break;case ID_EDIT_COPY:enabled=selection||canCopyOutput();break;case ID_EDIT_COPYASHTML:enabled=canCopyOutput();break;case ID_GAME_PASTEFILE:enabled=live&&pasteLines.empty();break;case ID_EDIT_PASTETOMUSH:enabled=live&&pasteLines.empty()&&pasteAvailable;break;case ID_EDIT_PASTE:enabled=input&&pasteAvailable;break;case ID_EDIT_SELECT_ALL:
                enabled=primaryOutputFocused()?total()>0:input&&XmTextGetLastPosition(commandEditorWidget())>0;
                break;
            case ID_EDIT_GOTOMATCHINGBRACE:case ID_EDIT_SELECTTOMATCHINGBRACE:
                enabled=input&&XmTextGetLastPosition(input)>0;break;
            case ID_WINDOW_NEW:enabled=world!=nullptr;break;
            case ID_WINDOW_CASCADE:case ID_WINDOW_TILE_HORZ:case ID_WINDOW_TILE_VERT:
                enabled=windows&&windows->canArrange();break;
            case ID_DISPLAY_GOTOURL:case ID_DISPLAY_SENDMAILTO:case ID_DISPLAY_TEXTATTRIBUTES:
                enabled=selectedOutputRange().has_value();break;
            case ID_HELP_TIPOFTHEDAY:case ID_GAME_FUNCTIONSLIST:case ID_VIEW_INFOBAR:
            case ID_VIEW_RESET_TOOLBARS:case ID_VIEW_TOOLBAR:case ID_VIEW_GAME_TOOLBAR:case ID_VIEW_ACTIVITYTOOLBAR:enabled=true;break;
            case ID_GAME_CONFIGURE_CHAT:case ID_GAME_CHATSESSIONS:
            case ID_GAME_CONFIGURE_INFO:enabled=bool(world);break;
            case ID_GAME_EDITSCRIPTFILE:enabled=world&&!world->m_strScriptFilename.IsEmpty();break;
            case ID_DISPLAY_ACTIVITYLIST:enabled=windows!=nullptr;break;
            case ID_WINDOW_CLOSEALLNOTEPADWINDOWS:
                enabled=windows?windows->canCloseNotepads():!notepads.empty();break;
            case ID_EDIT_UNDO:enabled=world&&world->commandView.editor.CanUndo();break;
            case ID_EDIT_SPELLCHECK:enabled=world && !world->spellAssetsDirectory.IsEmpty() && !getText(input).empty();break;
            case ID_EDIT_GENERATECHARACTERNAME:case ID_EDIT_RELOADNAMESFILE:
            case ID_EDIT_COLOURPICKER:case ID_EDIT_GENERATEUNIQUEID:case ID_INPUT_KEYNAME:enabled=true;break;
            case ID_EDIT_CONVERTCLIPBOARDFORUMCODES:enabled=pasteAvailable;break;
            case ID_INPUT_GLOBALCHANGE:enabled=world&&input&&XmTextGetLastPosition(input)>0;break;
            case ID_DISPLAY_HIGHLIGHTPHRASE:case ID_DISPLAY_MULTILINETRIGGER:case ID_GAME_TRACE:case ID_EDIT_DEBUGINCOMINGPACKETS:enabled=bool(world);break;
            case ID_GAME_IMMEDIATE:enabled=world && world->m_ScriptEngine && !immediateOpen;break;
            case ID_GAME_RELOAD_SCRIPT_FILE:enabled=world&&(world->m_ScriptEngine||world->m_bSyntaxErrorOnly);break;
            case ID_REPEAT_LAST_WORD:enabled=world&&(world->m_bCtrlBackspaceDeletesLastWord?XmTextGetLastPosition(input)>0:!world->commandView.m_msgList.IsEmpty());break;
            case ID_GAME_COMMANDHISTORY:case ID_REPEAT_LAST_COMMAND:case ID_DISPLAY_CLEAR_COMMAND_HISTORY:case ID_KEYS_NEXTCOMMAND:case ID_KEYS_PREVCOMMAND:enabled=world&&!world->commandView.m_msgList.IsEmpty();break;
            case ID_GAME_RESETALLTIMERS:enabled=world&&!world->m_TimerMap.IsEmpty();break;
            case ID_INPUT_DISCARDQUEUEDCOMMANDS:enabled=world&&!world->m_QueuedCommandsList.IsEmpty();break;case ID_DISPLAY_GOTOLINE:case ID_DISPLAY_RECALLTEXT:enabled=world&&world->GetLinesInBufferCount()>0;break;case ID_DISPLAY_FIND:enabled=bool(world);break;case ID_DISPLAY_FINDAGAIN:enabled=world&&!outputFindText.empty();break;case ID_DISPLAY_BOOKMARKSELECTION:case ID_DISPLAY_GOTOBOOKMARK:enabled=world && world->GetLinesInBufferCount()>0;break;case ID_DISPLAY_CLEAR_OUTPUT:enabled=!lines.empty();break;}
            for(Widget item:pair.second){XtSetSensitive(item,enabled);if(id==ID_CONNECTION_AUTOCONNECT)XmToggleButtonSetState(item,autoConnect,False);
                if(id==ID_CONNECTION_RECONNECTONDISCONNECT)XmToggleButtonSetState(item,App.m_bReconnectOnLinkFailure,False);
                if(id==ID_EDIT_DEBUGINCOMINGPACKETS)XmToggleButtonSetState(item,world&&world->m_bDebugIncomingPackets,False);
                const int toolbar=toolbarIndex(id);
                if(toolbar>=0)XmToggleButtonSetState(item,toolbarVisible[toolbar],False);
                if(id==ID_VIEW_INFOBAR)XmToggleButtonSetState(item,infoModel().visible,False);
                if(id==ID_VIEW_ALWAYSONTOP)XmToggleButtonSetState(item,alwaysOnTop,False);
                if(id==ID_GAME_TRACE)XmToggleButtonSetState(item,world&&world->m_bTrace,False);
                if(id==ID_GAME_WRAPLINES)XmToggleButtonSetState(item,world&&world->m_wrap,False);
                if(id==ID_GAME_AUTOSAY)XmToggleButtonSetState(item,world&&world->m_bEnableAutoSay,False);
                if(id==ID_DISPLAY_FREEZEOUTPUT)XmToggleButtonSetState(item,world&&outputPaused,False);
                if(id==ID_GAME_MAPPER)XmToggleButtonSetState(item,world&&world->m_bMapping,False);if(id==ID_FILE_LOGSESSION)XmToggleButtonSetState(item,world&&world->IsLogOpen(),False);if(id==ID_VIEW_STATUS_BAR)XmToggleButtonSetState(item,status&&XtIsManaged(status),False);if(id==ID_VIEW_FULLSCREENMODE)XmToggleButtonSetState(item,fullscreen,False);if(id==ID_DISPLAY_NOCOMMANDECHO)XmToggleButtonSetState(item,world&&!world->m_display_my_input,False);}}
    }
    XFontSet outputFont(const DisplaySpan &span) const {
        const bool strong=(span.flags&HILITE) && (!world || world->m_bShowBold);
        const bool slant=(span.flags&BLINK) && (!world || world->m_bShowItalic);
        if(worldFonts[0]){
            XFontSet preferred=worldFonts[(strong?1:0)+(slant?2:0)];
            if(!preferred && strong)preferred=worldFonts[1];
            return preferred?preferred:worldFonts[0];
        }
        if(slant){
            XFontSet slanted=strong?boldItalic:italic;
            if(slanted)return slanted;
        }
        return strong?bold:normal;
    }
    OutputPosition outputPosition(int x,int y,bool glyph=false){
        const int count=total();
        if(!count)return {-1,0};
        const auto rect=outputTextRect();
        const int row=std::clamp(top+int(y-rect.top)/lineHeight,0,count-1);
        const auto runs=row<int(lines.size())?spans(*lines[row]):pending;
        size_t column=0;
        int left=rect.left+2;
        for(const auto &run:runs){
            XFontSet font=outputFont(run);
            if(!font)return {row,column};
            size_t offset=0;
            int previousWidth=0;
            std::mbstate_t state{};
            while(offset<run.text.size()){
                size_t end=offset+1;
                if(utf8World()){
                    while(end<run.text.size() && (run.text[end]&0xc0)==0x80)++end;
                }else{
                    end=offset+localCharacterBytes(run.text.data()+offset,run.text.size()-offset,state);
                }
                const string prefix=worldToLocal(run.text.substr(0,end));
                const int width=XmbTextEscapement(font,prefix.data(),prefix.size());
                if(x<left+(glyph?width:(previousWidth+width)/2))return {row,column+offset};
                previousWidth=width;
                offset=end;
            }
            left+=previousWidth;
            column+=run.text.size();
        }
        return {row,column};
    }
    std::optional<OutputLink> outputLinkAt(int x,int y){
        const auto rect=outputTextRect();
        if(!world || x<rect.left+2 || x>=rect.right || y<rect.top || y>=rect.bottom ||
           y>=rect.top+visibleRows*lineHeight)return {};
        const auto point=outputPosition(x,y,true);
        if(point.row<0 || point.row!=top+(y-rect.top)/lineHeight)return {};
        const CLine *line=world->GetOutputLine(point.row+1);
        if(!line || point.column>=line->len)return {};
        size_t offset=0;
        for(POSITION pos=line->styleList.GetHeadPosition();pos;){
            const CStyle *style=line->styleList.GetNext(pos);
            offset+=style->iLength;
            if(point.column>=offset)continue;
            const unsigned action=style->iFlags&ACTIONTYPE;
            if((action!=ACTION_SEND && action!=ACTION_PROMPT && action!=ACTION_HYPERLINK) || !style->pAction)return {};
            const string command=style->pAction->m_strAction.str();
            if(command.empty() || command.find("&text;")!=string::npos)return {};
            return OutputLink{action,command,style->pAction->m_strHint.str(),bool(line->flags&COMMENT)};
        }
        return {};
    }
    static std::vector<string> splitOutputLink(const string &text){
        std::vector<string> entries;
        if(text.empty())return entries;
        size_t start=0;
        for(;;){
            const size_t end=text.find('|',start);
            entries.push_back(text.substr(start,end==string::npos?end:end-start));
            if(end==string::npos)break;
            start=end+1;
        }
        return entries;
    }
    static string outputLinkHint(const OutputLink &link){
        const string &text=link.hint.empty()?link.command:link.hint;
        if(link.action==ACTION_HYPERLINK)return text;
        return text.substr(0,text.find('|'));
    }
    bool showOutputLinkMenu(XButtonPressedEvent event){
        auto link=outputLinkAt(event.x,event.y);
        if(!link)return false;
        if(outputLinkMenu)XtDestroyWidget(outputLinkMenu);
        outputLinkMenu=XmCreatePopupMenu(draw,const_cast<char*>("mxpLinkMenu"),nullptr,0);
        const auto commands=link->action==ACTION_HYPERLINK?std::vector<string>{link->command}:splitOutputLink(link->command);
        const auto hints=link->action==ACTION_HYPERLINK?std::vector<string>{}:splitOutputLink(link->hint);
        const size_t hintStart=hints.size()>commands.size()?1:0;
        const auto epoch=generation;
        for(size_t index=0;index<commands.size();++index){
            if(commands[index].empty())continue;
            const size_t hint=hintStart+index;
            const string caption=hint<hints.size()&&!hints[hint].empty()?hints[hint]:commands[index];
            mapButton(outputLinkMenu,"mxpAction",caption.c_str(),[this,epoch,action=link->action,note=link->note,text=commands[index]]{
                if(epoch==generation)activateOutputLink(OutputLink{action,text,{},note});
            });
        }
        XmMenuPosition(outputLinkMenu,&event);
        XtManageChild(outputLinkMenu);
        return true;
    }
    long openBrowserUrl(const string &url,bool allowMail){
        const bool allowed=(!strncasecmp(url.c_str(),"http://",7) && url.size()>7) ||
                           (!strncasecmp(url.c_str(),"https://",8) && url.size()>8) ||
                           (allowMail && !strncasecmp(url.c_str(),"mailto:",7) && url.size()>7);
        if(!allowed || std::any_of(url.begin(),url.end(),[](unsigned char c){return c<32 || c==127;}))
            return mushworld::eBadParameter;
        const char *browser=getenv("BROWSER");
        if(!browser || !*browser)browser="/usr/dt/bin/sdtwebclient";
        return launchDesktopHandler(browser,url)?mushworld::eOK:mushworld::eCouldNotOpenFile;
    }
    void openOutputUrl(const string &url){
        const long result=openBrowserUrl(url,false);
        if(result==mushworld::eBadParameter)message(shell,"This link is not an HTTP or HTTPS address.");
        else if(result!=mushworld::eOK)message(shell,"Could not start the configured web browser.");
    }
    bool launchDesktopHandler(const char *program,const string &value,const char *option=nullptr){
        int execStatus[2];
        if(pipe(execStatus)<0)return false;
        if(fcntl(execStatus[1],F_SETFD,FD_CLOEXEC)<0){close(execStatus[0]);close(execStatus[1]);return false;}
        const pid_t child=fork();
        if(child==0){
            close(execStatus[0]);
            if(option)execlp(program,program,option,value.c_str(),static_cast<char *>(nullptr));
            else execlp(program,program,value.c_str(),static_cast<char *>(nullptr));
            const char failed=1;
            while(write(execStatus[1],&failed,1)<0 && errno==EINTR){}
            _exit(127);
        }
        close(execStatus[1]);
        if(child<0){close(execStatus[0]);return false;}
        char failed;
        ssize_t received;
        do received=read(execStatus[0],&failed,1);while(received<0 && errno==EINTR);
        close(execStatus[0]);
        desktopChildren.push_back(child);
        return received==0;
    }
    void openSelectedAddress(bool mail){
        CString selected=selectedOutputText().c_str();
        selected.TrimLeft();selected.TrimRight();
        string value=selected.str();
        if(value.empty() || value.size()>(mail?128:512) ||
           std::any_of(value.begin(),value.end(),[](unsigned char c){return c<=32 || c==127;})){
            message(shell,mail?"Select a valid email address.":"Select a valid URL.");
        }else if(mail){
            if(!strncasecmp(value.c_str(),"mailto:",7))value.erase(0,7);
            const auto at=value.find('@');
            if(at==string::npos || at==0 || at+1==value.size() || value.front()=='-'){
                message(shell,"Select a valid email address.");
            }else{
                const char *mailer=getenv("MUSHCLIENT_MAILER");
                if(!launchDesktopHandler(mailer&&*mailer?mailer:"/usr/dt/bin/dtmail",value,"-T"))
                    message(shell,"Could not start the configured mail application.");
            }
        }else{
            if(value.find("://")==string::npos)value="http://"+value;
            openOutputUrl(value);
        }
        XmProcessTraversal(input,XmTRAVERSE_CURRENT);
    }
    void activateOutputLink(const OutputLink &link){
        if(!world)return;
        world->lastPlayerActivity=activitySeconds();
        if(link.action==ACTION_HYPERLINK){openOutputUrl(link.command);return;}
        const CString command(link.command.substr(0,link.command.find('|')).c_str());
        if(command.IsEmpty())return;
        const bool local = link.note && link.action == ACTION_SEND;
        if(!local && (fd<0 || connecting))return;
        const auto epoch=generation;
        if(local){
            if(world->m_bUnpauseOnSend && outputPaused)world->commandView.onUnpause();
            world->ExecuteNoteHyperlink(command);
        }else if(link.action==ACTION_PROMPT){
            if(world->commandView.CheckTyping(world.get(),command) || epoch!=generation || !world)return;
            world->commandView.SetCommand(command);
        }else{
            if(world->m_bHyperlinkAddsToCommandHistory)world->commandView.AddToCommandHistory(command);
            world->SendMsg(command,world->m_bEchoHyperlinkInOutputWindow,false,world->LoggingInput());
        }
        if(epoch!=generation || !world)return;
        if(world->m_bUnpauseOnSend && outputPaused)world->commandView.onUnpause();
        XmProcessTraversal(input,XmTRAVERSE_CURRENT);
    }
    void stopOutputDrag(){
        outputDragAnchor.reset();pressedLink.reset();
        if(outputDragTimer){XtRemoveTimeOut(outputDragTimer);outputDragTimer=0;}
    }
    void updateOutputDrag(int x,int y){
        outputDragX=x;outputDragY=y;
        const auto rect=outputTextRect();
        if(rect.top>=rect.bottom)return;
        extendOutputSelection(x,std::clamp(y,int(rect.top),int(rect.bottom)-1));
        if((y<rect.top || y>=rect.bottom) && !outputDragTimer)
            outputDragTimer=XtAppAddTimeOut(context,70,[](XtPointer data,XtIntervalId *){
                auto *client=static_cast<Client*>(data);
                client->outputDragTimer=0;
                if(!client->outputDragAnchor)return;
                const auto rect=client->outputTextRect();
                if(client->outputDragY>=rect.top && client->outputDragY<rect.bottom)return;
                const int direction=client->outputDragY<rect.top?-1:1;
                client->scrollBy(direction);
                client->updateOutputDrag(client->outputDragX,client->outputDragY);
            },this);
    }
    void setScriptOutputSelection(long first,long last,long start,long end){
        stopOutputDrag();
        outputSelection.reset();
        selectedOutputLine=-1;
        highlightOutputLine=false;
        const auto *firstLine=world->GetOutputLine(first);
        const auto *lastLine=world->GetOutputLine(last);
        if(firstLine && lastLine && start>0 && end>0){
            OutputPosition a{int(first-1),size_t(std::min<long>(start-1,firstLine->len))};
            OutputPosition b{int(last-1),size_t(std::min<long>(end-1,lastLine->len))};
            if(std::tie(b.row,b.column)<std::tie(a.row,a.column))std::swap(a,b);
            if(std::tie(a.row,a.column)!=std::tie(b.row,b.column)){
                outputSelection=std::make_pair(a,b);
                selectedOutputLine=a.row;
                if(world->m_bAutoFreeze)outputPaused=true;
            }
        }
        redraw();
        refreshMenus();
    }
    void setOutputScrollbarVisible(bool visible){
        if(visible!=bool(XtIsManaged(bar))){
            if(visible){
                XtManageChild(bar);
                XtVaSetValues(draw,XmNrightAttachment,XmATTACH_WIDGET,XmNrightWidget,bar,NULL);
            }else{
                XtVaSetValues(draw,XmNrightAttachment,XmATTACH_FORM,NULL);
                XtUnmanageChild(bar);
            }
        }
    }
    void setScriptOutputScroll(long position,bool visible){
        setOutputScrollbarVisible(visible);
        if(position!=-2)
            scrollOutputTo(position==-1?total():position/std::max(1,lineHeight));
        else {
            updateScroll();
            redraw();
        }
        refreshMenus();
    }
    void extendOutputSelection(int x,int y){
        auto start=*outputDragAnchor,end=outputPosition(x,y);
        if(std::tie(end.row,end.column)<std::tie(start.row,start.column))std::swap(start,end);
        selectedOutputLine=start.row;
        highlightOutputLine=false;
        outputSelection.reset();
        if(start.row>=0 && std::tie(start.row,start.column)!=std::tie(end.row,end.column)){
            outputSelection=std::make_pair(start,end);
            if(world->m_bAutoFreeze)outputPaused=true;
            if(world->m_bCopySelectionToClipboard){
                const bool html=world->m_bAutoCopyInHTML;
                const string text=html?selectedOutputHtml():selectedOutputText();
                if(!text.empty())writeClipboard(text.c_str(),utf8World(),html);
            }
        }
        redraw();
    }
    std::optional<std::pair<OutputPosition,OutputPosition>> selectedOutputRange(){
        if(!world)return {};
        auto range=outputSelection;
        if(!range && highlightOutputLine && selectedOutputLine>=0)
            range=std::make_pair(OutputPosition{selectedOutputLine,0},OutputPosition{selectedOutputLine,SIZE_MAX});
        if(!range)return {};
        const auto *first=world->GetOutputLine(range->first.row+1);
        const auto *last=world->GetOutputLine(range->second.row+1);
        if(!first || !last)return {};
        range->first.column=std::min<size_t>(range->first.column,first->len);
        range->second.column=std::min<size_t>(range->second.column,last->len);
        if(std::tie(range->first.row,range->first.column)==std::tie(range->second.row,range->second.column))
            return {};
        return range;
    }
    bool primaryOutputFocused() const{
        Widget focused=XmGetFocusWidget(shell);
        if(focused==input || focused==draw)return focused==draw;
        return focusedOutputView==draw;
    }
    void selectAllOutput(Time time){
        if(!world || !total())return;
        stopOutputDrag();
        XmTextClearSelection(input,time);
        outputSelection=std::make_pair(OutputPosition{0,0},OutputPosition{total()-1,SIZE_MAX});
        selectedOutputLine=0;
        highlightOutputLine=false;
        redraw();
        refreshMenus();
    }
    bool canCopyOutput(){
        return XmGetFocusWidget(shell)!=input && selectedOutputRange().has_value();
    }
    string selectedOutputText(){
        const auto selection=selectedOutputRange();
        if(!selection)return {};
        const auto &range=*selection;
        string result;
        for(int row=range.first.row;row<=range.second.row;++row){
            CLine *line=world->GetOutputLine(row+1);
            if(!line)break;
            const size_t begin=row==range.first.row?std::min<size_t>(range.first.column,line->len):0;
            const size_t end=row==range.second.row?std::min<size_t>(range.second.column,line->len):line->len;
            result.append(line->text+begin,end-begin);
            if(row<range.second.row && line->hard_return)result+="\r\n";
        }
        return result;
    }
    void adjustOutputSelection(int first,int count){
        if(outputDragAnchor && outputDragAnchor->row>=first){
            if(outputDragAnchor->row<first+count)stopOutputDrag();
            else outputDragAnchor->row-=count;
        }
        if(outputSelection && outputSelection->second.row>=first){
            if(outputSelection->first.row<first+count)outputSelection.reset();
            else {
                outputSelection->first.row-=count;
                outputSelection->second.row-=count;
            }
        }
        if(selectedOutputLine<first)return;
        if(selectedOutputLine>=first+count)selectedOutputLine-=count;
        else {selectedOutputLine=-1;highlightOutputLine=false;outputSelection.reset();}
    }
    void toggleBookmark(){
        if(!world)return;
        int index=selectedOutputLine;
        if(index<=0 || index>=world->GetLinesInBufferCount())index=total()-1;
        CLine *line=world->GetOutputLine(index+1);
        if(line)world->Bookmark(index+1,!(line->flags&BOOKMARK));
    }
    void gotoBookmark(){
        if(!world)return;
        const int count=world->GetLinesInBufferCount();
        const int start=selectedOutputLine>=0 && selectedOutputLine<count?selectedOutputLine:0;
        for(int step=1;step<=count;++step){
            int index=(start+step)%count;
            if(!(world->GetOutputLine(index+1)->flags&BOOKMARK))continue;
            selectedOutputLine=index;highlightOutputLine=true;outputSelection.reset();
            if(index<top || index>=top+visibleRows){
                const int lastTop=std::max(0,total()-visibleRows);
                top=std::max(0,index-visibleRows/2);
                if(top>lastTop)top=lastTop;
                else outputPaused=true;
                updateScroll();
            }
            redraw();break;
        }
    }
    void findOutputAgain(){
        if(!world || outputFindText.empty())return;
        const long count=world->GetLinesInBufferCount();
        const long discarded=world->discardedOutputLines;
        CString pattern=outputFindText.c_str();
        if(!outputFindRegexp){
            std::string literal;
            for(char c:outputFindText){
                if(strchr(R"(\.^$|()[]{}*+?)",c))literal+='\\';
                literal+=c;
            }
            pattern=literal.c_str();
        }
        std::unique_ptr<mushregexp::t_regexp> regex;
        try {regex.reset(mushregexp::regcomp(pattern,(outputFindCase?0:PCRE_CASELESS)|(world->m_bUTF_8?PCRE_UTF8:0)));}
        catch(CException *error){message(shell,error->what());error->Delete();return;}
        const long previous=outputFindLine-discarded;
        long cursor=previous>0 && previous<=count?previous:(outputFindBackwards?count:1);
        while(cursor>=1 && cursor<=count){
            long first=cursor;
            while(first>1 && !world->GetOutputLine(first-1)->hard_return)--first;
            long index=first;
            string paragraph;
            do {
                CLine *line=world->GetOutputLine(index++);
                paragraph.append(line->text,line->len);
                if(line->hard_return)break;
            }while(index<=count);
            cursor=outputFindBackwards?first-1:index;
            size_t offset=!outputFindBackwards && first==previous?outputFindOffset:0;
            size_t match=string::npos,end=0;
            while(offset<=paragraph.size() && mushregexp::regexec(regex.get(),paragraph.c_str(),offset)){
                const size_t begin=regex->m_vOffsets[0],finish=regex->m_vOffsets[1];
                if(outputFindBackwards && first==previous && begin>=outputFindOffset)break;
                match=begin;
                end=finish;
                if(!outputFindBackwards)break;
                offset=begin+1;
                while(world->m_bUTF_8 && offset<paragraph.size() && (paragraph[offset]&0xc0)==0x80)++offset;
            }
            if(match==string::npos)continue;
            outputFindLine=first+discarded;
            outputFindOffset=outputFindBackwards?match:end;
            if(!outputFindBackwards && end==match){
                ++outputFindOffset;
                while(world->m_bUTF_8 && outputFindOffset<paragraph.size() && (paragraph[outputFindOffset]&0xc0)==0x80)++outputFindOffset;
            }
            auto position=[&](size_t column){
                long row=first;
                while(row+1<index && column>=world->GetOutputLine(row)->len){
                    column-=world->GetOutputLine(row)->len;
                    ++row;
                }
                return OutputPosition{int(row)-1,column};
            };
            outputSelection=std::make_pair(position(match),position(end));
            selectedOutputLine=outputSelection->first.row;
            highlightOutputLine=false;
            if(selectedOutputLine<top || selectedOutputLine>=top+visibleRows){
                top=std::max(0,selectedOutputLine-visibleRows/2);
                outputPaused=true;
                updateScroll();
            }
            redraw();
            return;
        }
        outputFindLine=0;
        message(shell,"Text not found in the output buffer.");
    }
    void findOutput(){
        if(!world)return;
        Widget dialog=XmCreatePromptDialog(shell,const_cast<char*>("prompt"),NULL,0);
        XmString caption=label("Find in output");
        XtVaSetValues(dialog,XmNselectionLabelString,caption,NULL);
        XmStringFree(caption);
        Widget text=XmSelectionBoxGetChild(dialog,XmDIALOG_TEXT);
        setText(text,worldToLocal(outputFindText));
        inheritFont(text,true);
        Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
        auto toggle=[&](const char *name,const char *title,bool checked){
            XmString caption=label(title);
            Widget item=XtVaCreateManagedWidget(name,xmToggleButtonWidgetClass,options,
                XmNlabelString,caption,XmNset,checked,NULL);
            XmStringFree(caption);
            inheritFont(item);
        };
        toggle("matchCase","Match case",outputFindCase);
        toggle("regexp","Regular expression",outputFindRegexp);
        toggle("backwards","Search backwards",outputFindBackwards);
        XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_HELP_BUTTON));
        XtAddCallback(dialog,XmNokCallback,[](Widget w,XtPointer data,XtPointer){
            auto *client=static_cast<Client*>(data);
            string query=getText(XmSelectionBoxGetChild(w,XmDIALOG_TEXT));
            if(!query.empty()){
                auto checked=[&](const char *name){return XmToggleButtonGetState(XtNameToWidget(w,name));};
                client->outputFindCase=checked("*matchCase");
                client->outputFindRegexp=checked("*regexp");
                client->outputFindBackwards=checked("*backwards");
                client->outputFindText=client->localToWorld(query);
                client->outputFindLine=0;
            }
            XtDestroyWidget(w);
            if(!query.empty()){client->findOutputAgain();client->refreshMenus();}
        },this);
        XtAddCallback(dialog,XmNcancelCallback,[](Widget w,XtPointer,XtPointer){XtDestroyWidget(w);},nullptr);
        styleDialog(dialog,"Find in output");
        XtManageChild(dialog);
    }
    void scrollOutputTo(long row){
        const int bottom=std::max(0,total()-visibleRows);
        top=std::clamp<long>(row,0,bottom);
        if(world && world->m_bAutoFreeze)
            outputPaused=top<bottom || (outputPaused && world->m_bKeepFreezeAtBottom);
        updateScroll();
        redraw();
    }
    void scrollBy(int delta){scrollOutputTo(long(top)+delta);}
    void showStatus(){if(XtIsManaged(status))XtUnmanageChild(status);else XtManageChild(status);layoutInfoBar();}
    long scriptKeyState() const {
        Window root=DefaultRootWindow(display),child;
        int rootX,rootY,localX,localY;
        unsigned state=0;
        if(!XQueryPointer(display,root,&root,&child,&rootX,&rootY,&localX,&localY,&state))return 0;

        char pressed[32]{};
        XQueryKeymap(display,pressed);
        const auto isDown=[&](KeySym symbol) {
            const KeyCode code=XKeysymToKeycode(display,symbol);
            return code && (pressed[code/8]&(1<<(code%8)));
        };
        long result=0;
        if(state&ShiftMask)result|=0x01;
        if(state&ControlMask)result|=0x02;
        if(isDown(XK_Alt_L)||isDown(XK_Alt_R))result|=0x04;
        if(isDown(XK_Shift_L))result|=0x08;
        if(isDown(XK_Shift_R))result|=0x10;
        if(isDown(XK_Control_L))result|=0x20;
        if(isDown(XK_Control_R))result|=0x40;
        if(isDown(XK_Alt_L))result|=0x80;
        if(isDown(XK_Alt_R))result|=0x100;
        if(isDown(XK_Caps_Lock))result|=0x200;
        if(isDown(XK_Num_Lock))result|=0x400;
        if(isDown(XK_Scroll_Lock))result|=0x800;
        if(state&LockMask)result|=0x2000;
        XModifierKeymap *mapping=XGetModifierMapping(display);
        if(mapping){
            const KeyCode num=XKeysymToKeycode(display,XK_Num_Lock);
            const KeyCode scroll=XKeysymToKeycode(display,XK_Scroll_Lock);
            for(int modifier=0;modifier<8;++modifier)if(state&(1u<<modifier))
                for(int i=0;i<mapping->max_keypermod;++i){
                    const KeyCode code=mapping->modifiermap[modifier*mapping->max_keypermod+i];
                    if(code && code==num)result|=0x4000;
                    if(code && code==scroll)result|=0x8000;
                }
            XFreeModifiermap(mapping);
        }
        if(state&Button1Mask)result|=0x10000;
        if(state&Button3Mask)result|=0x20000;
        if(state&Button2Mask)result|=0x40000;
        return result;
    }
    bool currentWorldGeometry(mushworld::WorldOptions::ShellGeometry &position){
        XWindowAttributes geometry{};
        if(!XtIsRealized(shell) || !XGetWindowAttributes(display,XtWindow(shell),&geometry))return false;
        int left,top;
        Window child;
        if(!XTranslateCoordinates(display,XtWindow(shell),geometry.root,0,0,&left,&top,&child))return false;
        position={left,top,geometry.width,geometry.height};
        return true;
    }
    void moveWorldGeometry(const mushworld::WorldOptions::ShellGeometry &position){
        if(!XtIsRealized(shell) || position.width<=0 || position.height<=0)return;
        XMoveResizeWindow(display,XtWindow(shell),
            std::clamp(position.left,-32768L,32767L),std::clamp(position.top,-32768L,32767L),
            std::min(position.width,65535L),std::min(position.height,65535L));
    }
    void sizeWindow(bool maximize){
        if(maximize){
            mushworld::WorldOptions::ShellGeometry position{};
            if(!normalWorldGeometry && currentWorldGeometry(position))normalWorldGeometry=position;
            moveWorldGeometry({0,0,WidthOfScreen(XtScreen(shell))-12,HeightOfScreen(XtScreen(shell))-40});
        }else if(normalWorldGeometry){
            moveWorldGeometry(*normalWorldGeometry);
            normalWorldGeometry.reset();
        }
    }
    void fullScreen(){struct Hints{unsigned long flags,functions,decorations;long inputMode;unsigned long status;};Atom property=XmInternAtom(display,const_cast<char*>("_MOTIF_WM_HINTS"),False);fullscreen=!fullscreen;Hints hints{};hints.flags=2;hints.decorations=fullscreen?0:1;XChangeProperty(display,XtWindow(shell),property,property,32,PropModeReplace,reinterpret_cast<unsigned char*>(&hints),5);sizeWindow(fullscreen);refreshMenus();}
    void command(int id){using namespace mushmenu;Time time=XtLastTimestampProcessed(display);
        const int toolbar=toolbarIndex(id);
        if(toolbar>=0){toggleToolbar(toolbar);return;}
        if(const char *address=helpAddress(id)){openOutputUrl(address);return;}
        switch(id){case ID_EDIT_NOTESWORKAREA:openWorldNotepad(true);break;case ID_EDIT_FLIPTONOTEPAD:openWorldNotepad(false);break;case ID_GAME_SENDTOALLWORLDS:if(windows)windows->sendToWorlds(*this);break;case ID_FILE_IMPORT:importWorldDialog();break;case ID_GAME_CONFIGURE_COMMANDS:commandSettings();break;case ID_GAME_CONFIGURE_OUTPUT:outputSettings();break;case ID_GAME_CONFIGURE_COLOURS:colourSettings(false);break;case ID_GAME_CONFIGURE_CUSTOM_COLOURS:colourSettings(true);break;case ID_DEBUG_WORLD_INPUT:testTrigger();break;case ID_GAME_CONFIGURE_SENDFILE:transferSettings(true);break;case ID_GAME_CONFIGURE_PASTETOWORLD:transferSettings(false);break;case ID_GAME_CONFIGURE_LOGGING:loggingSettings();break;case ID_GAME_CONFIGURE_SCRIPTING:scriptSettings();break;case ID_GAME_CONFIGURE_NAME_AND_PASSWORD:loginSettings();break;case ID_GAME_CONFIGURE_NOTES:worldNotes();break;case ID_GAME_CONFIGURE_MXPPUEBLO:mxpSettings();break;case ID_GAME_CONFIGURE_TRIGGERS:triggerSettings();break;case ID_GAME_CONFIGURE_TIMERS:timerSettings();break;case ID_GAME_CONFIGURE_ALIASES:aliasSettings();break;case ID_GAME_CONFIGURE_VARIABLES:variableSettings();break;case ID_FILE_RELOADDEFAULTS:if(usesDefaultFonts()){updateInputFont();updateOutputFont();}if(usesDefaultColours())loadDefaultColours(shell,true);if(usesDefaultTriggers())loadItemSet(shell,XML_TRIGGERS,defaultTriggersFile,true,true);if(usesDefaultTimers())loadItemSet(shell,XML_TIMERS,defaultTimersFile,true,true);if(usesDefaultAliases())loadItemSet(shell,XML_ALIASES,defaultAliasesFile,true,true);if(usesDefaultMacros()&&loadMacroSet(shell,defaultMacrosFile))world->SetModifiedFlag();break;case ID_GAME_CONFIGURE_MACROS:macroSettings();break;case ID_GAME_CONFIGURE_AUTOSAY:autoSaySettings();break;case ID_GAME_CONFIGURE_KEYPAD:keypadSettings();break;case ID_FILE_NEW:worldSettings(true,false);break;case ID_GAME_PREFERENCES:case ID_GAME_CONFIGURE_MUDADDRESS:worldSettings(false,false);break;case ID_FILE_OPEN:openDialog();break;case ID_FILE_PREFERENCES:startupListDialog();break;case ID_FILE_PLUGINS:pluginsDialog();break;case ID_FILE_PLUGINWIZARD:pluginWizard();break;case ID_FILE_SAVE:if(worldPath.empty())saveWorldDialog();else saveWorld(worldPath);break;case ID_FILE_SAVE_AS:saveWorldDialog();break;case ID_DISPLAY_STOPSOUNDPLAYING:if(world)world->CancelSound();break;case ID_FILE_LOGSESSION:logSession();refreshMenus();break;case ID_APP_EXIT:if(windows)windows->exit();else closeWindow();break;case ID_APP_ABOUT:message(shell,"MUSHclient 5.07\nSolaris 7 SPARC development port\nDirect Xt/Motif interface\n\nAliases, triggers, timers and command stacking are active.\nLua scripting and Lua plugins are available.\nPlugins can be managed from the File menu.");break;
        case ID_FILE_CLOSE:if(sendingFromAdditionalView() || hasModalTool() || (windows && (windows->exitPending || windows->closingNotepads)))break;if(windows&&windows->clients.size()>1){closeWindow();break;}requestWorldClose([this](bool proceed){if(!proceed)return;closeScriptWorld();disconnect();if(world){world->CloseOwnedPlugins();world->DisableScripting();}setQueueRate(0);if(world)world->queueTimer.onRate=nullptr;cancelScriptConnection();clearAdditionalViews();world.reset();++notepadWorldInstance;updateInputFont();updateInputColours();updateInputWrap();scheduleInputResize();updateOutputFont();lastTestInput.clear();scriptCursor.reset();updateHotspotFeedback();setText(input,"");tree.reset();worldPath.clear();address.clear();updateWorldTitle();refreshMenus();});break;
        case ID_EDIT_DEBUGINCOMINGPACKETS:
            if(world)world->m_bDebugIncomingPackets=!world->m_bDebugIncomingPackets;
            break;
        case ID_GAME_TRACE:if(world)world->OnGameTrace();break;
        case ID_GAME_IMMEDIATE:runImmediate();break;
        case ID_CONNECTION_AUTOCONNECT:setConnectionPreference("AutoConnectWorlds",autoConnect);break;
        case ID_CONNECTION_RECONNECTONDISCONNECT:setConnectionPreference("ReconnectOnLinkFailure",App.m_bReconnectOnLinkFailure);break;
        case ID_FILE_OPENWORLDSINSTARTUPLIST:case ID_CONNECTION_CONNECTTOWORLDSINSTARTUPLIST:if(windows)windows->openStartup(*this,id==ID_CONNECTION_CONNECTTOWORLDSINSTARTUPLIST);break;
        case ID_CONNECTION_CONNECTTOALLOPENWORLDS:if(windows){windows->connectAll();break;}[[fallthrough]];
        case ID_CONNECTION_CONNECT:if(fd<0&&!address.empty())connectTo(address);break;case ID_CONNECTION_QUICK_CONNECT:worldSettings(true,true);break;case ID_CONNECTION_DISCONNECT:disconnect(true);break;
        case ID_GAME_MAPPER:if(world)mapperDialog();break;
        case ID_GAME_DOMAPPERSPECIAL:if(world&&world->m_bMapping)mapperSpecial(shell);break;
        case ID_GAME_DOMAPPERCOMMENT:if(world&&world->m_bMapping)mapperComment();break;
        case ID_GAME_WRAPLINES:if(world){world->OnGameWraplines();prepareOutput();}break;
        case ID_GAME_AUTOSAY:if(world&&!world->m_strAutoSayString.IsEmpty())world->OnGameAutosay();break;
        case ID_DISPLAY_FREEZEOUTPUT:
            if(world){outputPaused=!outputPaused;if(!outputPaused){top=std::max(0,total()-visibleRows);updateScroll();redraw();}}
            break;
        case ID_EDIT_GOTOMATCHINGBRACE:case ID_EDIT_SELECTTOMATCHINGBRACE:
            matchBrace(input,id==ID_EDIT_SELECTTOMATCHINGBRACE);break;
        case ID_GAME_CONFIGURE_CHAT:chatSettingsDialog();break;
        case ID_GAME_CHATSESSIONS:chatSessionsDialog();break;
        case ID_GAME_CONFIGURE_INFO:worldInfo();break;
        case ID_DISPLAY_ACTIVITYLIST:if(windows)windows->showActivity(*this);break;
        case ID_WINDOW_NEW:openAdditionalView();break;
        case ID_WINDOW_CASCADE:case ID_WINDOW_TILE_HORZ:case ID_WINDOW_TILE_VERT:
            if(windows)windows->arrange(id==ID_WINDOW_CASCADE?WorldWindows::Layout::cascade:
                id==ID_WINDOW_TILE_HORZ?WorldWindows::Layout::horizontal:WorldWindows::Layout::vertical);
            break;
        case ID_WINDOW_CLOSEALLNOTEPADWINDOWS:
            if(windows)windows->closeAllNotepads();
            else closeAllNotepads();
            break;
        case ID_EDIT_UNDO:if(world)world->commandView.editor.Undo();break;
        case ID_EDIT_SPELLCHECK:if(world && !hasModalTool() && !getText(input).empty())world->SpellCheckCommand(-1,-1);break;
        case ID_EDIT_GENERATECHARACTERNAME:characterNameDialog();break;
        case ID_EDIT_RELOADNAMESFILE:chooseNamesFile(shell);break;
        case ID_GAME_FUNCTIONSLIST:scriptFunctions();break;
        case ID_HELP_TIPOFTHEDAY:showTip();break;
        case ID_GAME_EDITSCRIPTFILE:editWorldScript();break;
        case ID_EDIT_COLOURPICKER:colourPicker();break;
        case ID_EDIT_GENERATEUNIQUEID:uniqueIdDialog();break;
        case ID_EDIT_CONVERTCLIPBOARDFORUMCODES:convertClipboardForumCodes();break;
        case ID_INPUT_GLOBALCHANGE:globalChange();break;
        case ID_INPUT_KEYNAME:keyNameDialog();break;
        case ID_GAME_COMMANDHISTORY:commandHistory();break;
        case ID_REPEAT_LAST_COMMAND:if(world)world->commandView.OnRepeatLastCommand();break;
        case ID_DISPLAY_CLEAR_COMMAND_HISTORY:
            if(world&&confirmQuestion(mushworld::TFormat("Are you SURE you want to clear all %i commands you have typed?",
                                       int(world->commandView.m_msgList.GetCount())),true))world->DeleteCommandHistory();
            break;
        case ID_ACTIONS_QUIT:
            if(world&&fd>=0&&!connecting&&confirmQuestion(mushworld::TFormat("Quit from %s?",(LPCTSTR)world->m_mush_name))){
                world->m_bDisconnectOK=true;world->commandView.SendMacro(mushworld::MAC_QUIT);
            }
            break;
        case ID_REPEAT_LAST_WORD:document().commandView.OnRepeatLastWord();break;
        case ID_KEYS_NEXTCOMMAND:document().commandView.OnKeysNextcommand();break;case ID_KEYS_PREVCOMMAND:document().commandView.OnKeysPrevcommand();break;
        case ID_FILE_WINSOCK:socketInfo();break;case ID_FILE_PRINT_SETUP:printSetupDialog();break;case ID_GAME_CONFIGURE_PRINTING:printingSettings();break;case ID_FILE_PRINT_WORLD:printOutputDialog();break;
        case ID_FILE_SAVESELECTION:saveSelectionDialog();break;
        case ID_EDIT_COPYASHTML:copyOutputHtml();break;
        case ID_EDIT_CUT:copyCommand(true);break;case ID_EDIT_COPY:
            if(canCopyOutput()){
                if(!writeClipboard(selectedOutputText().c_str(),utf8World()))message(shell,"The clipboard is busy.");
            }else copyCommand(false);
            break;case ID_GAME_PASTEFILE:sendFileToWorld();break;case ID_EDIT_PASTETOMUSH:pasteToWorld();break;case ID_EDIT_PASTE:pasteCommand();break;case ID_EDIT_SELECT_ALL:
            if(primaryOutputFocused())selectAllOutput(time);
            else if(Widget editor=commandEditorWidget())XmTextSetSelection(editor,0,XmTextGetLastPosition(editor),time);
            break;
        case ID_KEYS_ACTIVATECOMMANDVIEW:XmProcessTraversal(input,XmTRAVERSE_CURRENT);break;case ID_GAME_RELOAD_SCRIPT_FILE:document().OnGameReloadScriptFile();refreshMenus();break;case ID_GAME_RESETALLTIMERS:document().OnGameResetalltimers();break;case ID_INPUT_DISCARDQUEUEDCOMMANDS:document().DiscardQueue();break;
        case ID_VIEW_ALWAYSONTOP:toggleAlwaysOnTop();break;
        case ID_VIEW_RESET_TOOLBARS:resetToolbarPositions();break;
        case ID_VIEW_INFOBAR:infoModel().visible=!infoModel().visible;notifyInfoBars();break;
        case ID_VIEW_STATUS_BAR:showStatus();break;case ID_VIEW_FULLSCREENMODE:fullScreen();break;case ID_WINDOW_MINIMIZE:case ID_GAME_MINIMISEPROGRAM:XIconifyWindow(display,XtWindow(shell),DefaultScreen(display));break;case ID_WINDOW_MAXIMIZE:sizeWindow(true);break;case ID_WINDOW_RESTORE:XMapRaised(display,XtWindow(shell));sizeWindow(false);break;
        case ID_DISPLAY_HIGHLIGHTPHRASE:highlightPhrase();break;
        case ID_DISPLAY_MULTILINETRIGGER:multiLineTrigger();break;
        case ID_DISPLAY_GOTOLINE:goToLine();break;
        case ID_DISPLAY_GOTOURL:case ID_DISPLAY_SENDMAILTO:openSelectedAddress(id==ID_DISPLAY_SENDMAILTO);break;
        case ID_DISPLAY_TEXTATTRIBUTES:showTextAttributes();break;
        case ID_DISPLAY_RECALLTEXT:recallOutput();break;
        case ID_DISPLAY_FIND:findOutput();break;case ID_DISPLAY_FINDAGAIN:findOutputAgain();break;
        case ID_DISPLAY_BOOKMARKSELECTION:toggleBookmark();break;case ID_DISPLAY_GOTOBOOKMARK:gotoBookmark();break;
        case ID_TEST_START:scrollBy(-1000000);break;case ID_TEST_END:scrollBy(1000000);break;case ID_TEST_PAGEUP:scrollBy(-visibleRows);break;case ID_TEST_PAGEDOWN:scrollBy(visibleRows);break;case ID_TEST_LINEUP:scrollBy(-1);break;case ID_TEST_LINEDOWN:scrollBy(1);break;
        case ID_DISPLAY_CLEAR_OUTPUT:question(shell,"Clear the output buffer?",[this]{clearOutputBuffer();});break;case ID_DISPLAY_NOCOMMANDECHO:document().m_display_my_input=!document().m_display_my_input;document().SetModifiedFlag();break;}
        refreshMenus();
    }
};
#include "world-windows.inc"
#include "activity-list.inc"
WorldWindows *active=nullptr;
}
int main(int argc,char **argv){sst_sol7_run_init_array();signal(SIGPIPE,SIG_IGN);
    std::srand(std::time(nullptr));
    mushworld::init_genrand(std::time(nullptr));
    WorldWindows windows;active=&windows;
    try{Client &app=windows.create();app.initialize(argc,argv);
        CException::reporter=[](const char *s){if(active&&!active->clients.empty())message(active->clients.front()->shell,s);};
        bool skipStartup=argc>1 && !strcasecmp(argv[1],"/noauto");
        if(argc>1 && !skipStartup && !app.open(argv[1]))return 1;
        Window root,child;int rx,ry,wx,wy;unsigned mask=0;
        XQueryPointer(app.display,DefaultRootWindow(app.display),&root,&child,&rx,&ry,&wx,&wy,&mask);
        if(!skipStartup && !(mask&ShiftMask))windows.openStartup(app,false);
        if(const char *endpoint=getenv("MUSHCLIENT_AUTOCONNECT"))if(*endpoint)app.connectTo(endpoint);
        if(!skipStartup && app.showStartupTips)app.showTip();
        XtAppContext context=app.context;
        while(!windows.clients.empty()){XtAppProcessEvent(context,XtIMAll);windows.collect();}
        CException::reporter=nullptr;active=nullptr;return 0;
    }catch(const std::exception &e){fprintf(stderr,"MUSHclient: %s\n",e.what());return 1;}
}
