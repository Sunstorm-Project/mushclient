// Native document boundary for upstream world option routines.
#pragma once
#include "platform.h"
#include <functional>
#include <vector>
#include <deque>
#include "../core/regexp_port.h"
CString GetUniqueID();
namespace mushworld {
#include "world_constants.h"

class CArchive {
    std::string data;
public:
    void WriteString(const char *text) { data+=text; }
    const std::string &str() const {return data;}
};
struct NumericConfiguration {bool bInclude=false;long iValue=0;};
struct AlphaConfiguration {bool bInclude=false;CString sValue;};
using std::vector;
using std::string;
using std::map;
using mushregexp::t_regexp;
using mushregexp::Translate;
using mushregexp::LONGLONG;
using mushregexp::regcomp;
using mushregexp::ConvertToRegularExpression;
using DISPID=long;
constexpr DISPID DISPID_UNKNOWN=-1;
#define DECLARE_DYNAMIC(type) public:
#include "automation_types.h"
struct PluginImportContext {bool m_bSendToScriptUsed=false;CString m_strLanguage="lua";};
std::string tolower(const std::string &);
using ::tolower;
void SortVariables(CVariableMap &,CVariableArray &);
BOOL CheckLabel(const CString &,bool bScript=false);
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
CString FixUpGerman(CString);
void LoadMapDirections();
class WorldOptions {
public:
#include "world_fields.h"
    std::vector<std::unique_ptr<NumericConfiguration>> m_NumericConfiguration;
    std::vector<std::unique_ptr<AlphaConfiguration>> m_AlphaConfiguration;
    std::vector<std::string> errors;
    std::function<void(int,bool)> onOptionChanged;
    bool modified=false;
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
    std::function<void(unsigned)> onQueueChanged;
    std::function<bool(const std::string &,const CString &)> onPluginSend;
    bool SendToAllPluginCallbacks(const string &name,const CString &text){return onPluginSend?onPluginSend(name,text):true;}
    void SendPacket(const char *data,int size){if(onPacket)onPacket(std::string(data,size));}
    void DisplayMsg(const char *data,int size,int flags){if(onDisplay)onDisplay(std::string(data,size),flags);}
    void LogCommand(const char *text){if(onLog)onLog(text);}
    void AddToMap(const char *text){if(onMap)onMap(text);}
    void ShowQueuedCommands(){if(onQueueChanged)onQueueChanged(m_QueuedCommandsList.GetCount());}
    bool LoggingInput(){return m_log_input;}
    CString DoEvaluateSpeedwalk(LPCTSTR);
    CString DoReverseSpeedwalk(LPCTSTR);
    void SendMsg(CString,bool,bool,bool);
    void DoSendMsg(const CString &,bool,bool);
    PluginImportContext *m_CurrentPlugin=nullptr;
    CVariableMap m_VariableMap;
    CVariableMap &GetVariableMap(){return m_VariableMap;}
    std::function<bool(CString &,bool)> onClipboard;
    bool GetClipboardContents(CString &text,bool utf8){return onClipboard?onClipboard(text,utf8):false;}
    CString GetLanguage(){return m_CurrentPlugin?m_CurrentPlugin->m_strLanguage:m_strLanguage;}
    long m_iTriggersEvaluatedCount=0;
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
    CTriggerMap &GetTriggerMap(){return m_TriggerMap;}
    CTriggerArray &GetTriggerArray(){return m_TriggerArray;}
    CTriggerRevMap &GetTriggerRevMap(){return m_TriggerRevMap;}
    CAliasMap &GetAliasMap(){return m_AliasMap;}
    CAliasArray &GetAliasArray(){return m_AliasArray;}
    CAliasRevMap &GetAliasRevMap(){return m_AliasRevMap;}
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
    ~WorldOptions() {DELETE_MAP(m_VariableMap,CVariable);DELETE_MAP(m_TriggerMap,CTrigger);DELETE_MAP(m_AliasMap,CAlias);App.m_pWorldDocTemplate->Remove(this);}
    void SetModifiedFlag() {modified=true;}
    long OnPortOptionChanged(int i,bool alpha) {if(onOptionChanged)onOptionChanged(i,alpha);return 0;}
    void HandleLoadException(const char *,CException *);
    void LoadError(const char *,const char *,UINT line=0);
    void CheckUsed(CXMLelement &);
    void Load_Comments_XML(CXMLelement &);
    void Load_General_XML(CXMLelement &,unsigned long);
    void AppendToTheNotepad(const char *title,const char *text,bool,int) {importNotes.emplace_back(title,text);}
    void ActivateNotepad(const char *title) {
        if(onImportNote) for(const auto &note:importNotes) if(note.first==title)onImportNote(note.first,note.second);
    }
    long SetOptionItem(int,long,bool,bool);
    long SetAlphaOptionItem(int,const char *,bool,bool);
    long GetOptionItem(int);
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
CString FixHTMLString(CString);
CString FixHTMLMultilineString(CString);
CString Replace(CString,CString,CString,bool bAll=true);
CString encodeBase64(const char *,bool);
const char *TranslateTime(const char *);
extern CString MUSHCLIENT_VERSION;
void Save_XML_number(CArchive &,const char *,long,bool=false);
void Save_XML_boolean(CArchive &,const char *,long,bool=false);
void Save_XML_string(CArchive &,const char *,const CString &,bool=false);
void Save_XML_date(CArchive &,const char *,const CTime &,bool=false);
void Save_XML_double(CArchive &,const char *,const double &,bool=false);
void Save_XML_colour(CArchive &,const char *,const COLORREF &,bool=false);
void Save_XML_multi(CArchive &,const char *,const CString &);

} // namespace mushworld
