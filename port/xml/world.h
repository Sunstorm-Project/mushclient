// Native document boundary for upstream world option routines.
#pragma once
#include "platform.h"
#include "../audio/buffers.h"
#include "script_value.h"
#include "../lua/progress.h"
#include "../display/display_boundary.h"
#include "output_pane.h"
#include "../time/time_boundary.h"
#include <functional>
#include <optional>
#include <vector>
#include <deque>
#include <list>
#include <set>
#include "../../sqlite3/sqlite3.h"
#include "../core/regexp_port.h"
CString GetUniqueID();
CString Replace(CString,CString,CString,bool bAll=true);
namespace mushworld {
#include "world_constants.h"
#include "paren_flags.h"
bool FindMatchingBrace(const CString &,int &,int &,bool,unsigned);
extern CString strMacroDescriptions[MACRO_COUNT];
#include "miniwindow_flags.h"
#include "array_types.h"
#include "database_types.h"
struct NativeDatabaseMap : tDatabaseMap {
    NativeDatabaseMap()=default;
    NativeDatabaseMap(const NativeDatabaseMap &)=delete;
    NativeDatabaseMap &operator=(const NativeDatabaseMap &)=delete;
    ~NativeDatabaseMap(){for(auto &entry:*this){auto *db=entry.second;
        if(db->pStmt)sqlite3_finalize(db->pStmt);
        if(db->db)sqlite3_close(db->db);
        delete db;}}
};
// Keep arrays alive through script finalizers, then release the remaining
// original raw map values. ArrayDelete still owns explicit per-array deletion.
struct NativeArrayMap : tStringMapOfMaps {
    NativeArrayMap()=default;
    NativeArrayMap(const NativeArrayMap &)=delete;
    NativeArrayMap &operator=(const NativeArrayMap &)=delete;
    ~NativeArrayMap(){for(auto &entry:*this)delete entry.second;}
};
void StringToVector(const string,vector<string> &,const string,const bool);

class CArchive {
    std::string data;
    CFile *file=nullptr;
    bool storing=true;
public:
    enum {load=0,store=1};
    CArchive()=default;
    CArchive(CFile *source,unsigned mode):file(source),storing(mode==store){}
    bool IsStoring() const{return storing;}
    CFile *GetFile() const{return file;}
    void WriteString(const char *text) {
        if(!storing)ThrowErrorException("Cannot write to a loading archive");
        if(file)file->Write(text,std::strlen(text));else data+=text;
    }
    void Flush(){if(file&&storing)file->Flush();}
    const std::string &str() const {return data;}
};
bool IsArchiveXML(CArchive &);
struct NumericConfiguration {bool bInclude=false;long iValue=0;};
struct AlphaConfiguration {bool bInclude=false;CString sValue;};
using std::vector;
using std::string;
using std::map;
using std::list;
using std::set;
using mushregexp::t_regexp;
using mushregexp::Translate;
using mushregexp::LONGLONG;
using mushregexp::regcomp;
using mushregexp::ConvertToRegularExpression;
using DISPID=long;
constexpr DISPID DISPID_UNKNOWN=-1;
class WorldOptions;
#include "../display/miniwindow.h"
#define DECLARE_DYNAMIC(type) public:
#include "automation_types.h"
#include "timer_types.h"
class NativeScriptEngine {
public:
    virtual ~NativeScriptEngine()=default;
    virtual bool Parse(const CString &,const CString &)=0;
    virtual DISPID GetDispid(const CString &)=0;
    virtual bool IsLua()=0;
    virtual bool CreateScriptEngine()=0;
    virtual bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
        list<double> &,list<string> &,long &,const t_regexp * = nullptr,
        map<string,string> * = nullptr,CPaneLine * = nullptr,bool * = nullptr)=0;
    virtual bool ExecuteLua(DISPID &,LPCTSTR,unsigned short,LPCTSTR,LPCTSTR,
        CString,long &,CString &)=0;
    virtual void SetTriggerStyleRuns(CPaneLine &)=0;
};
#include "plugin_dispatch.h"
class WorldOptions;
#include "../input/command.h"
// Native storage/ownership boundary for the original evaluator and plugin
// dispatcher. XML plugin loading is a separate integration step.
struct PluginImportContext {
    PluginImportContext()=default;
    explicit PluginImportContext(WorldOptions *doc):m_pDoc(doc),m_iSequence(DEFAULT_PLUGIN_SEQUENCE),m_tDateInstalled(CTime::GetCurrentTime()){}
    WorldOptions *m_pDoc=nullptr;
    bool m_bSendToScriptUsed=false,m_bEnabled=true;
    short m_iSequence=0;
    CString m_strLanguage="lua";
    CString m_strName;
    CString m_strAuthor,m_strPurpose,m_strDescription,m_strScript,m_strSource,m_strDirectory,m_strID,m_strCallingPluginID;
    CTime m_tDateWritten,m_tDateModified,m_tDateInstalled;
    double m_dVersion=0,m_dRequiredVersion=0;
    bool m_bSaveState=false,m_bGlobal=false,m_bSavingStateNow=false;
    long m_iLoadOrder=0;
    bool SaveState(bool=false);
    CScriptDispatchIDsMap m_PluginCallbacks;
    DISPID GetPluginDispid(const char *);
    void ExecutePluginScript(CScriptCallInfo &);
    bool ExecutePluginScript(CScriptCallInfo &,const char *);
    bool ExecutePluginScript(CScriptCallInfo &,long,string);
    bool ExecutePluginScript(CScriptCallInfo &,long,long,string);
    bool ExecutePluginScript(CScriptCallInfo &,long,const char *,const char *,const char *);
    void ExecutePluginScriptRtn(CScriptCallInfo &,CString &);
    CAliasMap m_AliasMap;CAliasArray m_AliasArray;CAliasRevMap m_AliasRevMap;
    CVariableMap m_VariableMap;
    NativeArrayMap m_Arrays;
    CTimerMap m_TimerMap;CTimerRevMap m_TimerRevMap;
    CTriggerMap m_TriggerMap;CTriggerArray m_TriggerArray;CTriggerRevMap m_TriggerRevMap;
    NativeScriptEngine *m_ScriptEngine=nullptr;
    std::unique_ptr<NativeScriptEngine> m_nativeScriptOwner;
    long long m_iScriptTimeTaken=0;
    ~PluginImportContext();
};
using CPlugin=PluginImportContext;
using PluginListIterator=std::list<CPlugin*>::iterator;
#include "alias_context.h"
#include "script_context.h"
struct ParagraphTriggers {
    CPaneLine styled;
    CString text,response,extraOutput;
    CTriggerList scripts;
    ScriptItemMap deferred;
    OneShotItemMap oneShots;
    bool omit=false,noLog=false,changedColour=false;
};
std::string tolower(const std::string &);
using ::tolower;
void SortVariables(CVariableMap &,CVariableArray &);
BOOL CheckLabel(const CString &,bool bScript=false);
string FixWildcard(string,bool,int,CString);
class WorldOptions;
class CommandQueueTimer {
public:
    WorldOptions *m_pDoc;
    UINT m_iTimer=0;
    std::function<void(int)> onRate;
    explicit CommandQueueTimer(WorldOptions *doc):m_pDoc(doc){}
    ~CommandQueueTimer(){if(m_iTimer)KillTimer(m_iTimer);}
    UINT SetTimer(UINT,int rate,void *) {if(onRate)onRate(rate);return 1;}
    void KillTimer(UINT){if(onRate)onRate(0);m_iTimer=0;}
    void OnTimer(UINT);
    void ChangeTimerRate(int);
};
extern const string ON_PLUGIN_SEND;
extern const string ON_PLUGIN_SENT;
extern const string ON_PLUGIN_COMMAND;
CString FixUpGerman(CString);
CString StripAnsi(CString);
void LoadMapDirections();
struct ScriptDebugSession {
    string source, name, kind, function;
    int firstLine=0, lastLine=0, currentLine=0, upvalues=0;
    std::function<void(const string &)> evaluate;
    std::function<void()> showLocals, showUpvalues, showTraceback;
};

struct ScriptFilePicker {
    string title, initial, extension;
    bool save;
    vector<std::pair<string,string>> filters;
};

struct ScriptFontChoice {
    string name, style;
    int size=0;
    long colour=0;
    bool bold=false, italic=false, underline=false, strikeout=false;
};

struct ScriptInputBox {
    string message, title, initial, font, ok, cancel;
    int fontSize=9, width=0, height=0, promptWidth=0, promptHeight=0;
    int replyWidth=0, replyHeight=0, maxLength=0, okWidth=0, cancelWidth=0;
    bool readOnly=false, noDefault=false, multiline=false;
    std::function<bool(const string &)> validate;
};

enum class ScriptSelectionMode { dropdown, single, multiple };

class WorldOptions {
public:
#include "world_fields.h"
#include "miniwindow_methods.h"
    std::shared_ptr<const CMiniWindow::Image> backgroundImage,foregroundImage;
    CString m_strBackgroundImageName,m_strForegroundImageName;
    short m_iBackgroundMode=0,m_iForegroundMode=0;
    long m_iBackgroundColour=-1;
    long SetBackgroundColour(long);
    map<COLORREF,COLORREF> m_ColourTranslationMap;
    void MapColour(long,long);
    long GetMapColour(long);
    COLORREF TranslateOutputColour(COLORREF) const;
    COLORREF OutputBackgroundColour() const;
    long SetBackgroundImage(LPCTSTR,short);
    long SetForegroundImage(LPCTSTR,short);
    long setOutputImage(LPCTSTR,short,bool);
    OwnedMiniWindows m_MiniWindows;
    MiniWindowOrder m_MiniWindowsOrder;
    MiniDrawing *miniDrawing=nullptr;
    std::function<void(CMiniWindow &,const char *)> onHotspotAdded;
    void SendHotspotEvent(DISPID,const string,const string,const string,long);
    void ExecuteHotspotScript(DISPID &,LPCTSTR,long,LPCTSTR);
    std::function<void()> onRepaint;
    void Repaint(){if(onRepaint)onRepaint();}
    std::function<void(bool)> onPauseOutput;
    std::function<void()> onDeleteOutput;
    void Pause(BOOL paused){if(onPauseOutput)onPauseOutput(paused!=0);}
    void Redraw(){Repaint();}
    void DeleteOutput(){if(onDeleteOutput)onDeleteOutput();}
    std::function<void(long)> onDeleteLines;
    void DeleteLines(long count){
        if(count>0 && !m_bInSendToScript && onDeleteLines)onDeleteLines(count);
    }
    void SortWindows();
    void LayoutMiniWindows(MiniRect,MiniRect,bool);
    COLORREF m_normalcolour[8]{},m_boldcolour[8]{},m_customtext[MAX_CUSTOM]{},m_customback[MAX_CUSTOM]{};
    CString m_strCustomColourName[MAX_CUSTOM];
    long GetNormalColour(short);
    void SetNormalColour(short,long);
    long GetBoldColour(short);
    void SetBoldColour(short,long);
    long GetCustomColourText(short);
    void SetCustomColourText(short,long);
    long GetCustomColourBackground(short);
    void SetCustomColourBackground(short,long);
    CString GetCustomColourName(short);
    long SetCustomColourName(short,LPCTSTR);
    long AdjustColour(long,short);
    std::function<long(long)> onPickColour;
    long PickColour(long suggested){return onPickColour?onPickColour(suggested):-1;}
    UINT Load_Colours_XML(CXMLelement &,unsigned long);
    void Load_One_Colour_XML(CXMLelement &,long,int,bool,unsigned long);
    void Save_Colours_XML(CArchive &);
    std::vector<std::unique_ptr<NumericConfiguration>> m_NumericConfiguration;
    std::vector<std::unique_ptr<AlphaConfiguration>> m_AlphaConfiguration;
    std::vector<std::string> errors;
    std::function<void(int,bool)> onOptionChanged;
    bool modified=false;
    bool m_bSelected=true;
    bool m_bPluginProcessingSend=false,m_bPluginProcessingSent=false;
    bool m_bNoEcho=false,m_bMapping=false;
    CString m_strLastCommandSent;
    int m_iLastCommandCount=0;
    long m_nTotalLinesSent=0;
    void *m_pSocket=nullptr;
    CStringList m_QueuedCommandsList;
    CommandQueueTimer queueTimer{this};
    std::function<void(const std::string &)> onPacket,onLog,onMap;
    std::function<void(const std::string &,int)> onDisplay;
    std::function<void(std::string)> onSimulate;
    bool m_bDoingSimulate=false;
    void Simulate(LPCTSTR);
    NativeStringVariant GetInfo(long);
    std::function<long()> onFrame;
    std::function<long(short,bool,short,long,long)> onToolbarPosition;
    long SetToolBarPosition(short which,BOOL floating,short side,long top,long left){
        return onToolbarPosition?onToolbarPosition(which,floating!=0,side,top,left):eBadParameter;
    }
    std::function<long(LPCTSTR)> onAddFont;
    long AddFont(LPCTSTR path){return onAddFont?onAddFont(path):eNoSuchCommand;}
    long GetFrame(){return onFrame?onFrame():0;}
    std::function<void(COLORREF)> onFrameBackground;
    void SetFrameBackgroundColour(long colour){if(onFrameBackground)onFrameBackground(colour);}
    std::function<bool(long,short)> onTransparency;
    BOOL Transparency(long key,short opacity){return onTransparency && onTransparency(key,opacity);}
    // The socket adapter resolves names on every call, so these are only
    // the addresses exposed to scripts, independent of an open socket.
    unsigned long worldAddressIPv4=0, proxyAddressIPv4=0;
    void ResetIP(){worldAddressIPv4=proxyAddressIPv4=0;}
    CTime m_tConnectTime;
    long ChangeDir(LPCTSTR path);
    std::function<std::set<string>()> onFontFamilies;
    std::function<std::optional<string>(const ScriptFilePicker &)> onScriptFilePicker;
    std::function<bool(const ScriptDebugSession &)> onScriptDebugger;
    std::function<std::optional<ScriptFontChoice>(const string &,int,long)> onScriptFontPicker;
    std::function<std::optional<string>(const ScriptInputBox &)> onScriptInputBox;
    std::function<std::optional<vector<int>>(const string &,const string &,const vector<string> &,
                                              const vector<int> &,ScriptSelectionMode)> onScriptListBox;
    std::function<string(const string &,const string &,const vector<string> &,char,int)> onScriptMessageBox;
    std::function<void()> onFlashIcon,onResetStatusTime;
    void FlashIcon(){if(onFlashIcon)onFlashIcon();}
    void ResetStatusTime(){if(onResetStatusTime)onResetStatusTime();}
    std::function<void(int)> onSetCursor;
    long SetCursor(long cursor){
        if(cursor < -1 || cursor > 12)return eBadParameter;
        if(onSetCursor)onSetCursor(int(cursor));
        return eOK;
    }
    std::function<NativeStringVariant(long)> onLiveInfo;
    enum class SystemQuery { deviceCaps, metrics, colour };
    std::function<long(SystemQuery,long)> onSystemQuery;
    long GetDeviceCaps(long index){return onSystemQuery?onSystemQuery(SystemQuery::deviceCaps,index):0;}
    long GetSystemMetrics(long index){return onSystemQuery?onSystemQuery(SystemQuery::metrics,index):0;}
    long GetSysColor(long index){return onSystemQuery?onSystemQuery(SystemQuery::colour,index):0;}
    std::function<bool(LPCTSTR,CString &)> onGlobalOption;
    NativeStringVariant GetGlobalOption(LPCTSTR);
    NativeStringVariant GetGlobalOptionList();
    std::function<void(unsigned)> onQueueChanged;
    std::function<bool(const std::string &,const CString &)> onPluginSend;
    bool SendToAllPluginCallbacks(const string &name,const CString &text){
        if(onPluginSend&&!onPluginSend(name,text))return false;
        return SendToAllPluginCallbacks(name,(LPCTSTR)text,false);
    }
    bool m_bNotesNotWantedNow=false;
    std::function<void()> onFlushOutstandingNotes;
    std::function<void()> onResetMxp;
    void Reset(){if(onResetMxp)onResetMxp();}
    void SendToAllPluginCallbacks(const string &);
    bool SendToFirstPluginCallbacks(const string &,const char *);
    bool SendToAllPluginCallbacks(const string &,const char *,bool=false);
    void SendToAllPluginCallbacksRtn(const string &,CString &);
    bool SendToAllPluginCallbacks(const string &,long,string,bool,bool);
    bool SendToAllPluginCallbacks(const string &,long,long,string,bool,bool);
    void SendPacket(const char *data,int size){if(onPacket)onPacket(std::string(data,size));}
    void DisplayMsg(const char *data,int size,int flags){if(onDisplay)onDisplay(std::string(data,size),flags);}
    void LogCommand(const char *);
    CStringList m_strMapList;
    bool m_bRemoveMapReverses=true,m_bShowingMapperStatus=false;
    CString mappingPattern;
    bool mappingPatternUtf8=false;
    std::unique_ptr<t_regexp> mappingFailure;
    void AddToMap(CString);
    void CheckMappingFailure(const CString &);
    void DrawMappingStatusLine();
    CString CalculateSpeedWalkString(bool omitComments=false);
    long AddToMapper(LPCTSTR,LPCTSTR);
    long AddMapperComment(LPCTSTR);
    CString GetRecentLines(long count);
    struct OutputSelection {
        long startLine=0,endLine=0,startColumn=0,endColumn=0;
    };
    std::function<OutputSelection()> readOutputSelection;
    std::function<void(long,long,long,long)> onSetSelection;
    std::function<void(long,bool)> onSetScroll;
    struct TextArea {
        long left=0,top=0,right=0,bottom=0,borderOffset=0,borderColour=0,borderWidth=0,fillColour=0,fillStyle=0;
        bool active() const{return left || top || right || bottom;}
    } textArea;
    std::function<void()> onTextRectangle;
    long TextRectangle(long left,long top,long right,long bottom,long offset,long border,long width,long fill,long style){
        if(style<0 || style>12)return eBrushStyleNotValid;
        textArea={left,top,right,bottom,offset,border,width,fill,style};
        if(onTextRectangle)onTextRectangle();
        return eOK;
    }
    void SetSelection(long first,long last,long start,long end){
        if(onSetSelection)onSetSelection(first,last,start,end);
    }
    long SetScroll(long position,BOOL visible){
        if(onSetScroll)onSetScroll(position,visible!=0);
        return eOK;
    }
    OutputSelection selectedOutput() const {
        return readOutputSelection?readOutputSelection():OutputSelection{};
    }
    long GetSelectionStartLine() const {return selectedOutput().startLine;}
    long GetSelectionEndLine() const {return selectedOutput().endLine;}
    long GetSelectionStartColumn() const {return selectedOutput().startColumn;}
    long GetSelectionEndColumn() const {return selectedOutput().endColumn;}
    std::function<void(long,bool)> onBookmark;
    void Bookmark(long number,BOOL set){
        CLine *line=GetOutputLine(number);
        if(!line)return;
        if(set)line->flags|=BOOKMARK;
        else line->flags&=~BOOKMARK;
        if(onBookmark)onBookmark(number-1,set);
    }
    long m_new_lines=0;
    std::function<void()> onUnseenLinesChanged;
    void SetUnseenLines(long count){
        if(m_new_lines==count)return;
        m_new_lines=count;
        if(onUnseenLinesChanged)onUnseenLinesChanged();
    }
    long discardedOutputLines=0;
    long OutputLineNumber(long index,const CLine &line) const {
        return outputLineAt?discardedOutputLines+index:line.m_nLineNumber;
    }
    long GetLineCount(){
        const long count=GetLinesInBufferCount();
        if(outputLineAt)return discardedOutputLines+count;
        CLine *last=GetOutputLine(count);
        return last?last->m_nLineNumber:0;
    }
    CString RecallText(const CString &query, bool bMatchCase, bool bRegexp, bool bCommands,
        bool bOutput, bool bNotes, long lines, const CString &strRecallLinePreamble,
        const std::function<bool(long, long)> &progress = {});
    NativeStringVariant GetLineInfo(long,short);
    NativeStringVariant GetStyleInfo(long,long,short);
    LARGE_INTEGER m_whenWorldStartedHighPrecision;
    CTime m_whenWorldStarted=CTime::GetCurrentTime();
    std::function<CLine *(long)> outputLineAt;
    CLine *GetOutputLine(long number){
        if(number<=0 || number>GetLinesInBufferCount())return nullptr;
        return outputLineAt?outputLineAt(number):m_LineList.GetAt(m_LineList.FindIndex(number-1));
    }
    std::function<long()> outputLineCount;
    long GetLinesInBufferCount(){return outputLineCount?outputLineCount():m_LineList.GetCount();}
    long GetMappingCount();
    NativeStringVariant GetMappingItem(long);
    NativeStringVariant GetMappingString();
    long DeleteLastMapItem();
    long DeleteAllMapItems();
    void EnableMapping(BOOL);
    void StoreMxpVariable(const CString &,const CString &);
    void ShowQueuedCommands(){if(onQueueChanged)onQueueChanged(m_QueuedCommandsList.GetCount());}
    bool LoggingInput(){return m_log_input;}
    CString DoEvaluateSpeedwalk(LPCTSTR);
    CString DoReverseSpeedwalk(LPCTSTR);
    CString RemoveBacktracks(LPCTSTR);
    long Queue(LPCTSTR,BOOL);
    long DiscardQueue();
    short GetSpeedWalkDelay();
    void SetSpeedWalkDelay(short);
    NativeStringVariant GetQueue();
    CString GetNotes();
    NativeStringVariant Debug(LPCTSTR);
    void ShowOptions();
    void ShowAlphaOptions();
    void ShowOptionInfo();
    void ShowIncludedOptions();
    void SetNotes(LPCTSTR);
    CString GetWorldID();
    CString WorldName();
    CString WorldAddress();
    long WorldPort();
    CString Version();
    BOOL IsConnected();
    BOOL GetEchoInput();
    void SetEchoInput(BOOL);
    std::function<long(bool)> onConnectionRequest;
    std::function<long()> onConnectionDuration;
    long Connect(){return onConnectionRequest?onConnectionRequest(true):eWorldClosed;}
    long Disconnect(){return onConnectionRequest?onConnectionRequest(false):eWorldClosed;}
    long GetConnectDuration(){return IsConnected() && onConnectionDuration?onConnectionDuration():0;}
    void SendMsg(CString,bool,bool,bool);
    void DoSendMsg(const CString &,bool,bool);
    std::list<CPlugin*> m_PluginList;
    std::vector<std::unique_ptr<CPlugin>> m_ownedPlugins;
    std::function<void(CPlugin &)> onPluginClosing;
    struct ChatBoundary {
        virtual ~ChatBoundary()=default;
        virtual long call(const CString &,long,bool)=0;
        virtual long listen(long)=0;
        virtual void stopListening()=0;
        virtual long disconnect(long)=0;
        virtual long disconnectAll()=0;
        virtual long message(long,int,const CString &)=0;
        virtual long tell(long,const CString &,bool)=0;
        virtual long tellNamed(const CString &,const CString &,bool)=0;
        virtual long broadcast(const CString &,const CString &,bool)=0;
        virtual long changeName(CString)=0;
        virtual long paste(long,bool)=0;
        virtual NativeStringVariant info(long,short)=0;
        virtual long find(const CString &)=0;
        virtual NativeStringVariant list()=0;
        virtual long sendFile(long,const CString &)=0;
        virtual long stopFile(long)=0;
        virtual long ping(long)=0;
        virtual long discover(long,bool)=0;
        virtual NativeStringVariant getOption(long,const CString &)=0;
        virtual long setOption(long,const CString &,const CString &)=0;
    };
    std::unique_ptr<ChatBoundary> chat;
    long ChatCall(LPCTSTR host,long port){return chat?chat->call(host,port,false):eCannotCreateChatSocket;}
    long ChatCallzChat(LPCTSTR host,long port){return chat?chat->call(host,port,true):eCannotCreateChatSocket;}
    long ChatAcceptCalls(long port){return chat?chat->listen(port):eCannotCreateChatSocket;}
    void ChatStopAcceptingCalls(){if(chat)chat->stopListening();}
    long ChatDisconnect(long id){return chat?chat->disconnect(id):eChatIDNotFound;}
    long ChatDisconnectAll(){return chat?chat->disconnectAll():0;}
    long ChatMessage(long id,int code,LPCTSTR text){return chat?chat->message(id,code,text):eChatIDNotFound;}
    long ChatID(long id,LPCTSTR text,BOOL emote){return chat?chat->tell(id,text,emote):eChatIDNotFound;}
    long ChatPersonal(LPCTSTR name,LPCTSTR text,BOOL emote){return chat?chat->tellNamed(name,text,emote):(*name?eChatPersonNotFound:eBadParameter);}
    long ChatEverybody(LPCTSTR text,BOOL emote){return chat?chat->broadcast("",text,emote):eNoChatConnections;}
    long ChatGroup(LPCTSTR group,LPCTSTR text,BOOL emote){return !*group?eBadParameter:chat?chat->broadcast(group,text,emote):eNoChatConnections;}
    long ChatNameChange(LPCTSTR value){
        if(chat)return chat->changeName(value);
        CString name=value;
        name.TrimLeft();name.TrimRight();
        if(name.IsEmpty())return eBadParameter;
        if(m_strOurChatName!=name){m_strOurChatName=name;SetModifiedFlag();}
        return eOK;
    }
    long ChatPasteText(long id){return chat?chat->paste(id,false):eChatIDNotFound;}
    long ChatPasteEverybody(){
        if(chat)return chat->paste(0,true);
        CString contents;
        return GetClipboardContents(contents,m_bUTF_8)?eNoChatConnections:eClipboardEmpty;
    }
    NativeStringVariant GetChatInfo(long id,short type){return chat?chat->info(id,type):NativeStringVariant{};}
    long ChatGetID(LPCTSTR name){return chat?chat->find(name):0;}
    NativeStringVariant GetChatList(){return chat?chat->list():NativeStringVariant{};}
    long ChatSendFile(long id,LPCTSTR path){return chat?chat->sendFile(id,path):eChatIDNotFound;}
    long ChatStopFileTransfer(long id){return chat?chat->stopFile(id):eChatIDNotFound;}
    long ChatPing(long id){return chat?chat->ping(id):eChatIDNotFound;}
    long ChatPeekConnections(long id){return chat?chat->discover(id,false):eChatIDNotFound;}
    long ChatRequestConnections(long id){return chat?chat->discover(id,true):eChatIDNotFound;}
    NativeStringVariant GetChatOption(long id,LPCTSTR key){return chat?chat->getOption(id,key):NativeStringVariant{};}
    long SetChatOption(long id,LPCTSTR key,LPCTSTR value){return chat?chat->setOption(id,key,value):eChatIDNotFound;}
    struct UdpListener {int fd;CString plugin,script;};
    std::map<int,UdpListener> udpListeners;
    std::function<void(int,bool)> onUdpWatch;
    std::function<void(const CString &,const CString &,const char *)> onUdpMessage;
    void CloseUdpListeners();
    void ReceiveUdp(int fd);
    long UdpListen(LPCTSTR,int,LPCTSTR);
    long UdpSend(LPCTSTR,int,LPCTSTR);
    long GetUdpPort(long,long);
    NativeStringVariant UdpPortList();
    PluginImportContext *m_CurrentPlugin=nullptr;
    CLine *m_pCurrentLine=nullptr;
    CLineList m_LineList;
    long m_iAliasesEvaluatedCount=0,m_iAliasesMatchedCount=0,m_iAliasesMatchedThisSessionCount=0;
    bool m_bOmitFromCommandHistory=false,m_bDisconnectOK=false,m_bVariablesChanged=false;
    bool m_bPluginProcessingCommand=false,m_bInSendToScript=false;
    int m_iExecutionDepth=0;
    CString m_macros[MACRO_COUNT],m_keypad[eKeypad_Max_Items];
    unsigned short m_macro_type[MACRO_COUNT]{};
    int m_nNormalPrintStyle[8]{},m_nBoldPrintStyle[8]{};
    UINT Load_Macros_XML(CXMLelement &,unsigned long);
    void Load_One_Macro_XML(CXMLelement &,long,bool,unsigned long);
    UINT Load_Keypad_XML(CXMLelement &,unsigned long);
    void Load_One_Key_XML(CXMLelement &,long,bool,unsigned long);
    UINT Load_Printing_XML(CXMLelement &,unsigned long);
    void Load_One_Print_Colour_XML(CXMLelement &,long,int,bool,unsigned long);
    void Save_Macros_XML(CArchive &);void Save_One_Macro_XML(CArchive &,int);
    void Save_Keypad_XML(CArchive &);void Save_One_Keypad_XML(CArchive &,int);
    void Save_Printing_XML(CArchive &);
    CString m_strStatusMessage;
    FILE *m_logfile=nullptr;
    NativeScriptEngine *m_ScriptEngine=nullptr;
    long long m_iScriptTimeTaken=0;
    unsigned short m_iNoteStyle=0;
    bool m_bNotesInRGB=false;
    COLORREF m_iNoteColourFore=RGB(255,255,255),m_iNoteColourBack=RGB(0,0,0);
    std::function<void(const CString &)> onTell;
    std::function<void(LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,BOOL,BOOL)> onHyperlink;
    void Hyperlink_Helper(LPCTSTR action,LPCTSTR text,LPCTSTR hint,LPCTSTR fore,LPCTSTR back,BOOL url,BOOL noUnderline){
        if(onHyperlink)onHyperlink(action,text,hint,fore,back,url,noUnderline);
    }
    list<CPaneStyle> m_OutstandingLines;
    void OutputOutstandingLines();
    std::function<void(int)> onNewLineColour;
    std::function<void(const CString &)> onScriptError;
#include "script_entry_fields.h"
    std::unique_ptr<NativeScriptEngine> m_nativeScriptOwner;
    CString m_strScript;
    bool m_bSyntaxErrorOnly=false,m_bInScriptFileChanged=false;
    CTime m_timeScriptFileMod;
    std::function<void(bool)> onScriptWatch;
    std::function<bool(const CString &)> onConfirmScriptReload;
    bool CreateScriptEngine();
    void DisableScripting(){
        if(onScriptWatch)onScriptWatch(false);
        m_ScriptEngine=nullptr;m_nativeScriptOwner.reset();
    }
    void CreateMonitoringThread(){if(onScriptWatch)onScriptWatch(true);}
    bool ConfirmScriptReload(const CString &text){return onConfirmScriptReload?onConfirmScriptReload(text):false;}
    void OnScriptFileChanged(bool=false);
    void OnGameReloadScriptFile();
    bool SeeIfHandlerCanExecute(const CString &);
    DISPID GetProcedureDispid(const CString &,const CString &,const CString &,CString &);
    DISPID GetProcedureDispidHelper(const CString &,const CString &,const CString &,CString &);
    void FindGlobalEntryPoints(CString &);
    bool FindAllEntryPoints();
    const bool CheckScriptingAvailable(const char *,DISPID,const char *);
    bool InvokeLuaAlias(CAlias *,CString);
    void InvokeLuaTrigger(CTrigger *,CString,CPaneLine &);
    bool InvokeLuaTimer(CTimer *,const CString &);
    NativeScriptEngine *GetScriptEngine(){return m_CurrentPlugin?m_CurrentPlugin->m_ScriptEngine:m_ScriptEngine;}
    std::function<bool(CAlias *,const CString &)> onAliasScript;
    std::function<void(const CString &)> onStatus;
    std::function<void(const CString &,const CString &,bool,bool)> onNotepad;
    std::function<CString(const CString &)> onNotepadText;
    std::function<std::vector<CString>(bool)> onNotepadList;
    enum class NotepadCommand { activate, save, close, readOnly };
    std::function<bool(const CString &,NotepadCommand,const CString &,bool)> onNotepadCommand;
    struct ShellGeometry { long left, top, width, height; };
    std::function<bool(bool,ShellGeometry &)> onWorldPosition;
    std::function<void(const ShellGeometry &)> onMoveWorldWindow;
    std::function<void(short)> onWorldWindowStatus;
    bool GetWorldWindowPosition(long which,bool actual,ShellGeometry &position){
        return which==1 && onWorldPosition && onWorldPosition(actual,position);
    }
    void MoveWorldWindowX(long left,long top,long width,long height,short which){
        if(which==1 && onMoveWorldWindow)onMoveWorldWindow({left,top,width,height});
    }
    void MoveMainWindow(long left,long top,long width,long height){MoveWorldWindowX(left,top,width,height,1);}
    void SetWorldWindowStatus(short status){if(onWorldWindowStatus)onWorldWindowStatus(status);}
    std::function<bool(const CString &, ShellGeometry &)> onNotepadPosition;
    std::function<bool(const CString &, const ShellGeometry &)> onMoveNotepad;
    std::function<bool(const CString &, short)> onNotepadSaveMethod;
    bool GetNotepadWindowPosition(LPCTSTR title, ShellGeometry &position) {
        return onNotepadPosition && onNotepadPosition(title, position);
    }
    long MoveNotepadWindow(LPCTSTR title, long left, long top, long width, long height) {
        return onMoveNotepad && onMoveNotepad(title, {left, top, width, height});
    }
    BOOL NotepadSaveMethod(LPCTSTR title, short method) {
        return method >= 0 && method <= 2 && onNotepadSaveMethod && onNotepadSaveMethod(title, method);
    }
    static constexpr COLORREF keepNotepadColour=~COLORREF(0);
    std::function<bool(const CString &, COLORREF, COLORREF)> onNotepadColour;
    long NotepadColour(LPCTSTR title, LPCTSTR foreground, LPCTSTR background) {
        COLORREF text=keepNotepadColour, paper=keepNotepadColour;
        return onNotepadColour && !::SetColour(foreground, text) && !::SetColour(background, paper)
            && onNotepadColour(title, text, paper);
    }
    std::function<bool(const CString &, const CString &, short, short)> onNotepadFont;
    long NotepadFont(LPCTSTR title, LPCTSTR name, short size, short style, short) {
        // XmText uses the process locale for character encoding.
        return onNotepadFont && onNotepadFont(title, name, size, style);
    }
    BOOL SendToNotepad(LPCTSTR,LPCTSTR);
    BOOL AppendToNotepad(LPCTSTR,LPCTSTR);
    BOOL ReplaceNotepad(LPCTSTR,LPCTSTR);
    CString GetNotepadText(LPCTSTR);
    long GetNotepadLength(LPCTSTR);
    NativeStringVariant GetNotepadList(BOOL);
    long SaveNotepad(LPCTSTR,LPCTSTR,BOOL);
    long CloseNotepad(LPCTSTR,BOOL);
    long NotepadReadOnly(LPCTSTR,BOOL);
    NativeStringVariant GenerateName();
    long ReadNamesFile(LPCTSTR);
    std::function<void(bool)> onInfoVisible;
    std::function<void()> onInfoClear;
    std::function<void(const CString &)> onInfoText;
    std::function<void(COLORREF,bool)> onInfoColour;
    std::function<void(const CString &,short,short)> onInfoFont;
    void ShowInfoBar(BOOL visible){if(onInfoVisible)onInfoVisible(visible);}
    void InfoClear(){if(onInfoClear)onInfoClear();}
    void Info(LPCTSTR text){if(onInfoText)onInfoText(text);}
    void InfoFont(LPCTSTR name,short size,short style){if(onInfoFont)onInfoFont(name,size,style);}
    void InfoColour(LPCTSTR name){SetInfoColour(name,false);}
    void InfoBackground(LPCTSTR name){SetInfoColour(name,true);}
    void SetInfoColour(LPCTSTR name,bool background){
        CString text=name;text.TrimLeft();text.TrimRight();
        COLORREF value;
        if(!text.IsEmpty() && !::SetColour(text,value) && onInfoColour)onInfoColour(value,background);
    }
    bool m_bTrace=false;
    bool m_bDebugIncomingPackets=false,packetDebugActive=false;
    long long m_iInputPacketCount=0,m_iOutputPacketCount=0;
    long long m_nBytesIn=0,m_nBytesOut=0;
    void Debug_Packets(LPCTSTR,LPCTSTR,int,long long);
    std::function<void(const CString &,const CString &)> onPacketDebugNotepad;
    CString m_strLastImmediateExpression;
    std::function<void()> onTraceStart;
    void OnGameTrace();
    void TraceOut(LPCTSTR);
    std::function<void()> onNeedConnection;
    void setupstrings();
    BOOL EvaluateCommand(const CString &,bool,bool &,bool=false);
    bool ProcessOneAliasSequence(CString,bool,bool &,bool &,CAliasList &,OneShotItemMap &);
    bool ExecuteAliasScript(CAlias *,CString);
    bool PortAliasScript(CAlias *,const CString &);
    bool CheckConnected();
    void Trace(const char *,...);
    void ColourNote(const char *,const char *,const char *);
    void Note(LPCTSTR);
    void Tell(LPCTSTR text){
        if(onTell)onTell(CString(text));else if(onDisplay)DisplayMsg(text,std::strlen(text),COMMENT);
        else {COLORREF fore=m_iNoteColourFore,back=m_iNoteColourBack;
            if(!m_bNotesInRGB&&m_iNoteTextColour<MAX_CUSTOM){fore=m_customtext[m_iNoteTextColour];back=m_customback[m_iNoteTextColour];}
            m_OutstandingLines.emplace_back(text,fore,back,m_iNoteStyle);
        }
    }
    void SetNewLineColour(int flags){if(onNewLineColour)onNewLineColour(flags);}
    void ColourTell(LPCTSTR,LPCTSTR,LPCTSTR);
    void NoteHr(){DisplayMsg("",0,HORIZ_RULE);}
    short GetNoteColour();void SetNoteColour(short);
    long GetNoteColourFore();void SetNoteColourFore(long);
    long GetNoteColourBack();void SetNoteColourBack(long);
    void NoteColourRGB(long,long);void NoteColourName(LPCTSTR,LPCTSTR);
    void NoteStyle(short);short GetNoteStyle();
    void AnsiNote(LPCTSTR);
    void ChatNote(short,LPCTSTR);
    void PortCommandBuffer(const CString &);
    void PortNotepad(const CString &,const CString &,bool,bool);
    void ShowStatusLine(bool=false){
        if(m_bShowingMapperStatus){
            m_bShowingMapperStatus=false;
            return;
        }
        m_tStatusDisplayed=CTime::GetCurrentTime();
        if(onStatus)onStatus(m_strStatusMessage);
    }
    void SetStatus(LPCTSTR message){
        m_strStatusMessage=message;
        ShowStatusLine(true);
    }
    void WriteToLog(const char *,size_t);
    void WriteToLog(const CString &);
    CString FormatTime(CTime,LPCTSTR,bool=false);
    long OpenLog(LPCTSTR,BOOL);long CloseLog();long FlushLog();long WriteLog(LPCTSTR);
    BOOL IsLogOpen();
    void LogLineInHTMLcolour(POSITION,CLineList &);
    void StartAutomaticLog();
    void SendWorldLogin(const CString &password);
    CString SuggestedLogName();
    void WriteSessionHeader(CLineList &,int,bool,bool,CString);
    void LogNoteParagraph(CLineList &);
    long SetVariable(LPCTSTR,LPCTSTR);
    long DeleteVariable(LPCTSTR);
    long AddAlias(LPCTSTR,LPCTSTR,LPCTSTR,long,LPCTSTR);
    long DeleteAlias(LPCTSTR);long EnableAlias(LPCTSTR,BOOL);long IsAlias(LPCTSTR);
    long GetAlias(LPCTSTR,NativeStringVariant *,NativeStringVariant *,NativeStringVariant *,NativeStringVariant *,NativeStringVariant *);
    NativeStringVariant GetAliasList();NativeStringVariant GetAliasInfo(LPCTSTR,short);
    NativeStringVariant GetAliasOption(LPCTSTR,LPCTSTR);NativeStringVariant GetAliasWildcard(LPCTSTR,LPCTSTR);
    long SetAliasOption(LPCTSTR,LPCTSTR,LPCTSTR);
    long DeleteTemporaryAliases();long EnableAliasGroup(LPCTSTR,BOOL);long DeleteAliasGroup(LPCTSTR);
    #include "managed_methods.h"
    NativeStringVariant GetVariable(LPCTSTR);
    NativeArrayMap m_Arrays;
    tStringMapOfMaps &GetArrayMap(){return m_CurrentPlugin?m_CurrentPlugin->m_Arrays:m_Arrays;}
    #include "array_methods.h"
    NativeDatabaseMap m_Databases;
    #include "database_methods.h"
    NativeCommandView commandView{this};
    NativeStringVariant GetCommandList(long);
    CString PushCommand();CString GetCommand();CString PasteCommand(LPCTSTR);
    void SelectCommand();void DeleteCommandHistory();long SetCommand(LPCTSTR);
    long SetCommandSelection(long,long);
    set<string> m_ExtraShiftTabCompleteItems;
    bool m_bTabCompleteFunctions=true;
    long ShiftTabCompleteItem(LPCTSTR);
    long EditDistance(LPCTSTR,LPCTSTR);
    CString Metaphone(LPCTSTR,short);
    NativeStringVariant SpellCheck(LPCTSTR);
    NativeStringVariant SpellCheckDlg(LPCTSTR);
    long SpellCheckCommand(long,long);
    long AddSpellCheckWord(LPCTSTR,LPCTSTR,LPCTSTR);
    CString spellAssetsDirectory,spellStateDirectory;
    std::function<std::optional<std::pair<string,string>>(const string &,const vector<string> &)> onSpellCheckDialog;
    long Accelerator(LPCTSTR,LPCTSTR);
    long AcceleratorTo(LPCTSTR,LPCTSTR,short);
    NativeStringVariant AcceleratorList();
    enum class AcceleratorResult {unbound,suppressed,dispatched};
    AcceleratorResult DispatchAccelerator(unsigned modifiers,unsigned key);
    map<long,WORD> m_AcceleratorToCommandMap;
    map<WORD,string> m_CommandToMacroMap,m_CommandToPluginMap;
    map<WORD,short> m_CommandToSendToMap;
    map<long,bool> m_AcceleratorOverrides;
    unsigned m_nextAcceleratorCommand=0;
    std::function<std::unique_ptr<NativeProgressDialog>(LPCTSTR)> onProgressDialog;
    std::function<long(short)> onCommandWindowHeight;
    long SetCommandWindowHeight(short height){
        return height<0 || !onCommandWindowHeight?eBadParameter:onCommandWindowHeight(height);
    }
    void AddToCommandHistory(LPCTSTR);long SendPush(LPCTSTR);
    long SendSpecial(LPCTSTR,BOOL,BOOL,BOOL,BOOL);
    void SetUpVariantString(NativeStringVariant &value,const CString &text){
        VariantClear(&value);value.vt=VT_BSTR;value.bstrVal=text;
    }
    long Send(LPCTSTR);
    long SendImmediate(LPCTSTR);
    long SendNoEcho(LPCTSTR);
    long LogSend(LPCTSTR);
    long Execute(LPCTSTR);
    void ExecuteNoteHyperlink(CString action);
    void DebugHelper(const CString &action, CString argument);
    void DebugShow(LPCTSTR label, LPCTSTR value);
    void DebugShow(LPCTSTR label, long value);
    void DebugShow(LPCTSTR label, bool value);
    void DebugShow(LPCTSTR label, CTime value);
    void DebugShow(LPCTSTR label, CmcDateTime value);
    void DebugShowD(LPCTSTR label, double value);
    std::function<void(const CString &)> onDebugEditSource;
    struct DebugProtocol {
        bool compressing=false, naws=false;
        long long compressed=0, uncompressed=0, compressionTime=0;
        long doCount=0, dontCount=0, willCount=0, wontCount=0, subCount=0;
        bool sentDo[256]{}, sentDont[256]{}, sentWill[256]{}, sentWont[256]{};
        bool gotDo[256]{}, gotDont[256]{}, gotWill[256]{}, gotWont[256]{};
    };
    std::function<DebugProtocol()> onDebugProtocol;
    std::function<void(LPCTSTR,short,short,bool)> onScriptInputFont;
    std::function<void(LPCTSTR,short)> onScriptOutputFont;
    void SetInputFont(LPCTSTR name,short points,short weight,BOOL italic){
        if(onScriptInputFont)onScriptInputFont(name,points,weight,italic!=0);
    }
    void SetOutputFont(LPCTSTR name,short points){
        if(onScriptOutputFont)onScriptOutputFont(name,points);
    }
    std::function<long(LPCTSTR)> onOpenBrowser;
    std::function<void(LPCTSTR)> onHelp;
    long OpenBrowser(LPCTSTR url){return onOpenBrowser?onOpenBrowser(url):eCouldNotOpenFile;}
    void Help(LPCTSTR topic){if(onHelp)onHelp(topic);}
    CString GetUniqueID(){return ::GetUniqueID();}
    long GetUniqueNumber(){return long(App.GetUniqueNumber() & 0x7fffffff);}
    CString CreateGUID();
    CString Hash(LPCTSTR);
    CString ErrorDesc(long);
    double GetScriptTime(){
        return App.m_iCounterFrequency>0?double(m_iScriptTimeTaken)/double(App.m_iCounterFrequency):0.0;
    }
    CString Replace(LPCTSTR,LPCTSTR,LPCTSTR,BOOL);
    CString FixupEscapeSequences(LPCTSTR);
    CString FixupHTML(LPCTSTR);
    CString TranslateGerman(LPCTSTR);
    long TranslateDebug(LPCTSTR);
    CString Trim(LPCTSTR);
    NativeStringVariant Base64Decode(LPCTSTR);
    NativeStringVariant Base64Encode(LPCTSTR,BOOL);
    static NativeStringVariant GetHostAddress(LPCTSTR);
    static CString GetHostName(LPCTSTR);
    std::function<long(LPCTSTR)> onDoCommand;
    std::function<NativeStringVariant()> onInternalCommands;
    std::function<CString(LPCTSTR,LPCTSTR)> onCommandMenu;
    CString Menu(LPCTSTR items,LPCTSTR initial){
        return onCommandMenu?onCommandMenu(items,initial):CString();
    }
    long DoCommand(LPCTSTR name){return onDoCommand?onDoCommand(name):eNoSuchCommand;}
    NativeStringVariant GetInternalCommandsList(){return onInternalCommands?onInternalCommands():NativeStringVariant{};}
    void SendTo(unsigned short,CString,bool,bool,CString,CString,CString &);
    CMapStringToString m_CustomEntityMap;
    std::function<std::vector<CString>(bool)> onMxpElementReport;
    std::function<std::vector<CString>()> onDebugActionReport;
    long ImportXML(LPCTSTR);
    CString ExportXML(short,LPCTSTR);
    long ColourNameToRGB(LPCTSTR name);
    CString RGBColourToName(long colour);
    long BlendPixel(long blend,long base,short mode,double opacity);
    long FilterPixel(long pixel,short operation,double options);
    void MtSrand(long seed);
    double MtRand();
    CString GetEntity(LPCTSTR);
    void SetEntity(LPCTSTR,LPCTSTR);
    CString GetXMLEntity(LPCTSTR);
    CVariableMap m_VariableMap;
    #include "alias_maps.h"
    std::function<bool(CString &,bool)> onClipboard;
    bool GetClipboardContents(CString &text,bool utf8){return onClipboard?onClipboard(text,utf8):false;}
    CString GetLanguage(){return m_CurrentPlugin?m_CurrentPlugin->m_strLanguage:m_strLanguage;}
    long m_iTriggersEvaluatedCount=0,m_iTriggersMatchedCount=0,m_iTriggersMatchedThisSessionCount=0,m_newlines_received=0,m_iUTF8ErrorCount=0;
    int m_iStopTriggerEvaluation=eKeepEvaluatingTriggers,m_iCurrentActionSource=eUnknownActionSource;
    bool m_bLineOmittedFromOutput=false;
    void *m_pActiveCommandView=nullptr,*m_pActiveOutputView=nullptr;
    std::function<void(const CString &,bool)> onClipboardWrite;
    std::function<bool(const CString &)> onSound;
    std::function<void(CTrigger *,const CString &,CPaneLine &)> onTriggerScript;
    void putontoclipboard(const char *text,bool utf8){if(onClipboardWrite)onClipboardWrite(CString(text),utf8);else ColourNote("white","red","Clipboard write service is unavailable.");}
    bool m_bInPlaySoundFilePlugin=false,m_bInCancelSoundFilePlugin=false;
    std::function<void()> onCancelSound;
    std::unique_ptr<SoundBuffers> soundBuffers;
    long PlaySound(short,LPCTSTR,BOOL,double,double);
    long PlaySoundHelper(short,LPCTSTR,BOOL,double,double,LPCTSTR,size_t);
    long GetSoundStatus(short);
    long StopSound(short);
    long Sound(LPCTSTR);
    bool PlaySoundFile(CString,int volume=100,int plays=1,int stream=-1,int priority=-1,int continuation=-1,const std::vector<std::string> &alternatives={});
    long SoundWithSettings(LPCTSTR,int volume,int plays,int stream,int priority,int continuation,const std::vector<std::string> &alternatives);
    std::function<bool(const CString &,int,int,int,int,int,const std::vector<std::string> &)> onSoundSettings;
    std::function<void(bool)> onStopSoundStream;
    std::function<bool(const std::string &,const std::string &,const std::string &,int,int,int,int,int)> onMspDownload;
    void CancelSound();
    void GetStyleRGB(CStyle *,COLORREF &,COLORREF &) const;
    bool FindStyle(const CLine *,int,int &,CStyle *&,POSITION &) const;
    void ProcessOneTriggerSequence(CString &,CPaneLine &,CString &,POSITION,bool &,bool &,bool &,CTriggerList &,CString &,ScriptItemMap &,OneShotItemMap &);
    void ExecuteTriggerScript(CTrigger *trigger,CString text,CPaneLine &styled){if(onTriggerScript)onTriggerScript(trigger,text,styled);else CheckScriptingAvailable("Trigger",trigger->dispid,trigger->strProcedure);}
    std::unique_ptr<ParagraphTriggers> BeginParagraph(CLineList &);
    void FinishParagraph(ParagraphTriggers &);

    std::deque<std::string> m_sRecentLines;
    CTrigger *EvaluateTrigger(const CString &,CString &,int &,int &,int &);
    CString FixSendText(CString,int,const t_regexp *,const char *,bool,bool,bool,bool,bool,bool,const char *);
    UINT Load_Variables_XML(CXMLelement &,unsigned long,unsigned long);
    void Load_One_Variable_XML(CXMLelement &,unsigned long,long,bool,unsigned long);
    void Save_Variables_XML(CArchive &);
    void Save_One_Variable_XML(CArchive &,CVariable *);
    CTriggerMap m_TriggerMap;
    CTriggerArray m_TriggerArray;
    CTriggerRevMap m_TriggerRevMap;
    CAliasMap m_AliasMap;
    CAliasArray m_AliasArray;
    CAliasRevMap m_AliasRevMap;
    CTriggerMap &GetTriggerMap(){return m_CurrentPlugin?m_CurrentPlugin->m_TriggerMap:m_TriggerMap;}
    CTriggerArray &GetTriggerArray(){return m_CurrentPlugin?m_CurrentPlugin->m_TriggerArray:m_TriggerArray;}
    CTriggerRevMap &GetTriggerRevMap(){return m_CurrentPlugin?m_CurrentPlugin->m_TriggerRevMap:m_TriggerRevMap;}



    CTimerMap m_TimerMap;CTimerRevMap m_TimerRevMap;
    CTimerMap &GetTimerMap(){return m_CurrentPlugin?m_CurrentPlugin->m_TimerMap:m_TimerMap;}
    CTimerRevMap &GetTimerRevMap(){return m_CurrentPlugin?m_CurrentPlugin->m_TimerRevMap:m_TimerRevMap;}
    int m_iConnectPhase=eConnectNotConnected;
    long m_iTimersFiredCount=0,m_iTimersFiredThisSessionCount=0;
    CTime m_tStatusDisplayed=CTime::GetCurrentTime(),m_LastFlushTime=CTime::GetCurrentTime();
    CString m_logfile_name;
    std::function<void()> onReconnect,onReapChat;
    std::function<bool(CTimer *,const CString &)> onTimerScript;
    void ReapDeletedChatSessions(){if(onReapChat)onReapChat();}
    void ConnectSocket(){if(onReconnect)onReconnect();}
    void PortStatusMessage(const CString &text){m_strStatusMessage=text;m_tStatusDisplayed=CTime::GetCurrentTime();if(onStatus)onStatus(text);}
    bool PortTimerScript(CTimer *,const CString &);
    void ResetOneTimer(CTimer *);void ResetAllTimers(CTimerMap &);
    void OnGameResetalltimers();
    void OnGameWraplines();
    void OnGameAutosay();
    void CheckTimerList(CTimerMap &);void CheckTimers();void SortTimers();
    UINT Load_Timers_XML(CXMLelement &,unsigned long,unsigned long);
    bool Load_One_Timer_XML(CXMLelement &,unsigned long,long,bool,unsigned long);
    void Save_Timers_XML(CArchive &);void Save_One_Timer_XML(CArchive &,CTimer *);
    void CreateMultiLineTrigger(CString expression, bool matchCase);
    void CreateHighlightTrigger(const CString &phrase, bool wholeWord, bool matchCase,
                                unsigned colour, COLORREF foreground, COLORREF background);
    void SortTriggers();
    void SortAliases();
    long CheckObjectName(CString &,bool conform=true);
    UINT Load_Triggers_XML(CXMLelement &,unsigned long,unsigned long);
    UINT Load_Aliases_XML(CXMLelement &,unsigned long,unsigned long);
    bool Load_One_Trigger_XML(CXMLelement &,unsigned long,long,bool,unsigned long);
    bool Load_One_Alias_XML(CXMLelement &,unsigned long,long,bool,unsigned long);
    void Save_Header_XML(CArchive &,const char *,bool showVersion=true);
    void Save_Footer_XML(CArchive &,const char *);
    void Save_Triggers_XML(CArchive &);
    void Save_Aliases_XML(CArchive &);
    void Save_One_Trigger_XML(CArchive &,CTrigger *);
    void Save_One_Alias_XML(CArchive &,CAlias *);
    std::vector<std::pair<std::string,std::string>> importNotes;
    std::function<void(const std::string &)> onWarning;
    std::function<void(const std::string &,const std::string &)> onImportNote;
    WorldOptions();
    void CloseOwnedPlugins(){
        for(auto it=m_PluginList.begin();it!=m_PluginList.end();){
            for(auto &owned:m_ownedPlugins)if(owned.get()==*it){owned.reset();break;}
            it=m_PluginList.erase(it);
        }
        m_ownedPlugins.clear();
    }
    ~WorldOptions() {chat.reset();CloseOwnedPlugins();CloseUdpListeners();m_ScriptEngine=nullptr;m_nativeScriptOwner.reset();CloseLog();DELETE_MAP(m_TimerMap,CTimer);DELETE_MAP(m_VariableMap,CVariable);DELETE_MAP(m_TriggerMap,CTrigger);DELETE_MAP(m_AliasMap,CAlias);App.m_pWorldDocTemplate->Remove(this);}
    CString m_nativePathName;
    CString GetPathName() const{return m_nativePathName;}
    std::function<bool(LPCTSTR,bool)> onSaveWorld;
    std::function<bool(LPCTSTR)> onOpenWorld;
    std::function<void()> onActivateWorld;
    bool OpenWorldFile(LPCTSTR name){return onOpenWorld && onOpenWorld(name);}
    void Activate(){if(onActivateWorld)onActivateWorld();}
    void ActivateClient(){Activate();}
    CString m_strWindowTitle,m_strMainWindowTitle;
    std::function<void()> onWindowTitleChanged;
    void SetTitle(LPCTSTR title){
        m_strWindowTitle=title;
        if(onWindowTitleChanged)onWindowTitleChanged();
    }
    void SetMainTitle(LPCTSTR title){
        m_strMainWindowTitle=title;
        if(onWindowTitleChanged)onWindowTitleChanged();
    }
    long EnableGroup(LPCTSTR,BOOL);
    long DeleteGroup(LPCTSTR);
    bool SaveWorldFile(LPCTSTR name,bool copy){return onSaveWorld && onSaveWorld(name,copy);}
    void SetChanged(BOOL changed){SetModifiedFlag(changed);}
    CString GetClipboard(){CString text;GetClipboardContents(text,m_bUTF_8);return text;}
    void SetClipboard(LPCTSTR text){putontoclipboard(text,m_bUTF_8);}
    CStringList m_strIncludeFileList,m_strCurrentIncludeFileList;
    bool m_bPluginProcessesOpenTag=false,m_bPluginProcessesCloseTag=false,m_bPluginProcessesSetVariable=false,
         m_bPluginProcessesSetEntity=false,m_bPluginProcessesError=false;
    void PluginListChanged();
    void Load_Plugin_XML(CXMLelement &);void Load_Scripts_XML(CXMLelement &);
    void InternalLoadPlugin(const CString &);
    CPlugin *GetPlugin(LPCTSTR);
    CString GetPluginID();CString GetPluginName();
    NativeStringVariant GetPluginVariable(LPCTSTR,LPCTSTR);
    NativeStringVariant GetWorldList();NativeStringVariant GetWorldIdList();
    NativeStringVariant GetPluginList();NativeStringVariant GetPluginInfo(LPCTSTR,short);
    NativeStringVariant GetPluginAliasList(LPCTSTR);NativeStringVariant GetPluginTriggerList(LPCTSTR);NativeStringVariant GetPluginTimerList(LPCTSTR);
    NativeStringVariant GetPluginAliasInfo(LPCTSTR,LPCTSTR,short);NativeStringVariant GetPluginTriggerInfo(LPCTSTR,LPCTSTR,short);NativeStringVariant GetPluginTimerInfo(LPCTSTR,LPCTSTR,short);
    NativeStringVariant GetPluginAliasOption(LPCTSTR,LPCTSTR,LPCTSTR);NativeStringVariant GetPluginTriggerOption(LPCTSTR,LPCTSTR,LPCTSTR);NativeStringVariant GetPluginTimerOption(LPCTSTR,LPCTSTR,LPCTSTR);
    void SetUpVariantShort(NativeStringVariant &,short);
    void SetUpVariantLong(NativeStringVariant &,long);
    void SetUpVariantBool(NativeStringVariant &,BOOL);
    void SetUpVariantDouble(NativeStringVariant &,double);
    void SetUpVariantDate(NativeStringVariant &,CTime);
    void SetUpVariantDate(NativeStringVariant &value,COleDateTime date){
        SetUpVariantDate(value,CTime(date.GetYear(),date.GetMonth(),date.GetDay(),
            date.GetHour(),date.GetMinute(),date.GetSecond()));
    }
    long LoadPlugin(LPCTSTR);
    long ReloadPlugin(LPCTSTR,bool notify=true);
    long UnloadPlugin(LPCTSTR,bool notify=true);
    long EnablePlugin(LPCTSTR,BOOL);long PluginSupports(LPCTSTR,LPCTSTR);
    BOOL IsPluginInstalled(LPCTSTR);
    long SaveState();long BroadcastPlugin(long,LPCTSTR);long CallPlugin(LPCTSTR,LPCTSTR,LPCTSTR);
    void DeleteOwnedPlugin(CPlugin *plugin){
        for(auto it=m_ownedPlugins.begin();it!=m_ownedPlugins.end();++it)if(it->get()==plugin){
            auto owner=std::move(*it);m_ownedPlugins.erase(it);owner.reset();return;
        }
        delete plugin;
    }
    UINT Load_World_XML(CArchive &,unsigned long,unsigned long=0,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr,UINT * =nullptr);
    void Load_Includes_XML(CXMLelement &,unsigned long,unsigned long,bool,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*);
    void Load_One_Include_XML(CXMLelement &,unsigned long,unsigned long,bool,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*,UINT*);
    bool m_bLoaded=false;
    void Serialize_World_XML(CArchive &);
    void Save_World_XML(CArchive &,unsigned long,CString="");
    void Save_Includes_XML(CArchive &);void Save_Plugins_XML(CArchive &);
    void SetModifiedFlag(BOOL flag=TRUE) {modified=flag;}
    long OnPortOptionChanged(int i,bool alpha) {if(onOptionChanged)onOptionChanged(i,alpha);return 0;}
    void HandleLoadException(const char *,CException *);
    void LoadError(const char *,const char *,UINT line=0);
    void CheckUsed(CXMLelement &);
    void Load_Comments_XML(CXMLelement &);
    void Load_General_XML(CXMLelement &,unsigned long);
    void AppendToTheNotepad(const char *title,const char *text,bool replace,int type) {
        if(type==eNotepadPacketDebug && onPacketDebugNotepad)onPacketDebugNotepad(title,text);
        else if(onNotepad)onNotepad(title,text,replace,false);
        else importNotes.emplace_back(title,text);
    }
    BOOL ActivateNotepad(LPCTSTR title);
    long SetOptionItem(int,long,bool,bool);
    long SetAlphaOptionItem(int,const char *,bool,bool);
    long GetOptionItem(int);
    CString MxpNumericOptions();
    MxpRecommendation ApplyMxpRecommendation(const CString &,const CString &);
    long long lastPlayerActivity=0;
    long GetOptionIndex(LPCTSTR);
    long GetOption(LPCTSTR);
    NativeStringVariant GetOptionList();
    NativeStringVariant GetAlphaOptionList();
    NativeStringVariant GetLoadedValue(LPCTSTR);
    NativeStringVariant GetDefaultValue(LPCTSTR);
    NativeStringVariant GetCurrentValue(LPCTSTR);
    long SetOption(LPCTSTR,long);
    long GetAlphaOptionIndex(LPCTSTR);
    NativeStringVariant GetAlphaOption(LPCTSTR);
    long SetAlphaOption(LPCTSTR,LPCTSTR);
    CString GetAlphaOptionItem(int);
    void SetDefaults(bool);
    void SetAlphaDefaults(bool);
    void Load_World_Numeric_Options_XML(CXMLelement &,bool,unsigned long);
    void Load_World_Single_Line_Alpha_Options_XML(CXMLelement &,bool,unsigned long);
    void Load_World_Multi_Line_Alpha_Options_XML(CXMLelement &,bool,unsigned long);
    void Save_Version_And_Date_XML(CArchive &);
    void Save_World_Numeric_Options_XML(CArchive &);
    void Save_World_Single_Line_Alpha_Options_XML(CArchive &);
    void Save_World_Multi_Line_Alpha_Options_XML(CArchive &);
    void Save_General_XML(CArchive &);
};
CString CFormat(const char *,...);
CString TFormat(const char *,...);
CString ColourToName(COLORREF);
void SetDefaultAnsiColours(COLORREF *,COLORREF *);
void SetDefaultCustomColours(COLORREF *,COLORREF *);
void LoadNameParts(LPCTSTR);
const CString &LoadedNamesSource();
CString GenerateCharacterName();
CString QuoteForumCodes(const CString &,int &);
CString FixHTMLString(CString);
CString FixHTMLMultilineString(CString);
using ::Replace;
CString encodeBase64(const char *,bool);
const char *TranslateTime(const char *);
CString GetConnectionStatus(int);
extern CString MUSHCLIENT_VERSION;
void Save_XML_number(CArchive &,const char *,long,bool=false);
void Save_XML_boolean(CArchive &,const char *,long,bool=false);
void Save_XML_string(CArchive &,const char *,const CString &,bool=false);
void Save_XML_date(CArchive &,const char *,const CTime &,bool=false);
void Save_XML_double(CArchive &,const char *,const double &,bool=false);
void Save_XML_colour(CArchive &,const char *,const COLORREF &,bool=false);
void Save_XML_multi(CArchive &,const char *,const CString &);

} // namespace mushworld
