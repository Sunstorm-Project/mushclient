#include "world.h"
#include "../../version.h"
#include <unistd.h>
#include <fcntl.h>
#include <fstream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
extern "C" int getentropy(void *,std::size_t);
// Native replacement for the Windows GUID service; retain its 24-hex-digit ID contract.
CString GetUniqueID() {
    unsigned char bytes[12];
    if (getentropy(bytes,sizeof bytes) != 0)
        throw std::runtime_error("Cannot obtain entropy for world ID");
    CString id;for(unsigned char b:bytes)id+=mushworld::CFormat("%02x",b);return id;
}

extern UINT iLineLastItemFound;
namespace mushworld {
extern UINT iErrorCount;
CString WorldOptions::CreateGUID(){
    unsigned char bytes[16];
    if(getentropy(bytes,sizeof bytes)!=0)return {};
    bytes[6]=(bytes[6]&0x0f)|0x40;
    bytes[8]=(bytes[8]&0x3f)|0x80;
    CString result;
    for(unsigned i=0;i<sizeof bytes;++i){
        if(i==4 || i==6 || i==8 || i==10)result+="-";
        result+=CFormat("%02X",unsigned(bytes[i]));
    }
    return result;
}
NativeStringVariant WorldOptions::GetHostAddress(LPCTSTR name){
    if(!*name)return {};
    const hostent *host=gethostbyname(name);
    if(!host || host->h_addrtype!=AF_INET || host->h_length!=sizeof(in_addr))return {};
    long count=0;
    while(host->h_addr_list[count])++count;
    if(!count)return {};
    NativeValueArray addresses;
    addresses.CreateOneDim(VT_VARIANT,count);
    for(long i=0;i<count;++i){
        in_addr address{};
        std::memcpy(&address,host->h_addr_list[i],sizeof address);
        const NativeStringVariant value{CString(inet_ntoa(address))};
        addresses.PutElement(&i,&value);
    }
    return addresses.Detach();
}
CString WorldOptions::GetHostName(LPCTSTR ip){
    in_addr address{};
    address.s_addr=inet_addr(ip);
    if(address.s_addr==static_cast<decltype(address.s_addr)>(-1))return {};
    const hostent *host=gethostbyaddr(reinterpret_cast<const char*>(&address),sizeof address,AF_INET);
    return host?CString(host->h_name):CString();
}
#include "udp_methods.inc"
#include "find_matching_brace.inc"

namespace {
std::vector<CString> nameStarts,nameMiddles,nameEnds;
CString namesSource;
}

void LoadNameParts(LPCTSTR path){
    std::ifstream file(path);
    if(!file)ThrowErrorException("Cannot open names file");
    std::vector<CString> FirstNames,MiddleNames,LastNames;
    CString sBuf;
    bool bOK;
    auto readNameLine=[&]{
        std::string line;
        if(!std::getline(file,line))return false;
        sBuf=line.c_str();
        return true;
    };
#include "name_parser.inc"
    if(FirstNames.empty() || MiddleNames.empty() || LastNames.empty())
        ThrowErrorException("Each names file section must contain a name part");
    namesSource=path;
    nameStarts.swap(FirstNames);
    nameMiddles.swap(MiddleNames);
    nameEnds.swap(LastNames);
}

const CString &LoadedNamesSource(){return namesSource;}

CString GenerateCharacterName(){
    if(nameStarts.empty())return "";
    CString name=nameStarts[std::rand()%nameStarts.size()];
    name+=nameMiddles[std::rand()%nameMiddles.size()];
    name+=nameEnds[std::rand()%nameEnds.size()];
    return name;
}

long WorldOptions::ChangeDir(LPCTSTR path){
    CString directory(path);
    directory.Replace("\\","/");
    const int previous=open(".",O_RDONLY);
    if(previous<0)return false;
    char resolved[PATH_MAX];
    bool changed=false;
    if(chdir(directory)==0){
        if(getcwd(resolved,sizeof resolved))changed=true;
        else fchdir(previous);
    }
    close(previous);
    if(changed){
        App.m_strWorkingDirectory=resolved;
        if(App.m_strWorkingDirectory.Right(1)!="/")App.m_strWorkingDirectory+="/";
    }
    return changed;
}

long WorldOptions::ReadNamesFile(LPCTSTR path){
    if(!path || !*path)return eNoNameSpecified;
    try{LoadNameParts(path);}
    catch(CException *error){error->Delete();return eCouldNotOpenFile;}
    return eOK;
}

NativeStringVariant WorldOptions::GenerateName(){
    NativeStringVariant result;
    const auto name=GenerateCharacterName();
    if(name.IsEmpty())result.vt=VT_NULL;
    else SetUpVariantString(result,name);
    return result;
}


CString WorldOptions::RecallText(const CString &query, bool bMatchCase, bool bRegexp,
    bool bCommands, bool bOutput, bool bNotes, long lines, const CString &strRecallLinePreamble,
    const std::function<bool(long, long)> &progress){
    CString strMessage;
    std::unique_ptr<t_regexp> regexp;
    if(bRegexp)
        regexp.reset(mushregexp::regcomp(query,(bMatchCase?0:PCRE_CASELESS)|(m_bUTF_8?PCRE_UTF8:0)));
    CString strFindString=query;
    if(!bMatchCase)strFindString.MakeLower();

    const long count=GetLinesInBufferCount();
    // The original walks back from the tail by the requested number of lines.
    const long first=lines>0 && lines<count ? count-lines : 1;
    const long requested=count-first+1;
    long index=first;
    long nextUpdate=first+32;
    if(progress && !progress(0,requested))return strMessage;
    while(index<=count){
        CString strLine;
        CTime theTime;
        int iFlags=0;
        while(index<=count){
            const CLine *line=GetOutputLine(index++);
            strLine+=CString(line->text,line->len);
            theTime=line->m_theTime;
            iFlags=line->flags;
            if(line->hard_return)break;
        }
        if(progress && index>=nextUpdate){
            nextUpdate=index+32;
            if(!progress(index-first,requested))break;
        }
#include "recall_match.inc"
    }
    return strMessage;
}
void WorldOptions::CreateMultiLineTrigger(CString strText, bool matchCase){
    strText.Replace("\r\n","\n");
    const int iCount=1+std::count(strText.str().begin(),strText.str().end(),'\n');
    if(iCount<2 || iCount>MAX_RECENT_LINES || strText.IsEmpty())
        throw std::invalid_argument("Multi-line triggers must match between 2 and "+
            std::to_string(MAX_RECENT_LINES)+" lines.");
    strText.Replace("\n","\\n");
    strText+="\\Z";
    // Match the flags also used when this trigger is edited or loaded from XML.
    const int options=PCRE_MULTILINE|(matchCase?0:PCRE_CASELESS)|(m_bUTF_8?PCRE_UTF8:0);
    std::unique_ptr<t_regexp> regexp(mushregexp::regcomp(strText,options));
#include "multiline_trigger.inc"
}

void WorldOptions::CreateHighlightTrigger(const CString &phrase, bool wholeWord, bool matchCase,
                                          unsigned colour, COLORREF foreground, COLORREF background){
    CString strText;
    if(wholeWord)strText+="\\b";
    strText+=ConvertToRegularExpression(phrase,false,false);
    if(wholeWord)strText+="\\b";
    const int options=(matchCase?0:PCRE_CASELESS)|(m_bUTF_8?PCRE_UTF8:0);
    std::unique_ptr<t_regexp> regexp(mushregexp::regcomp(strText,options));
#include "highlight_trigger.inc"
}

CLineList &NativeCommandView::CompletionLines(){return onCompletionLines?*onCompletionLines():document->m_LineList;}

void WorldOptions::LoadError(const char *type,const char *message,UINT line) {
    if(!line)line=::iLineLastItemFound;
    CString text=CFormat("Line %4u: %s (%s)",line,message,type);
    errors.push_back(text.str());if(onWarning)onWarning(text.str());
    ++iErrorCount;
}
long WorldOptions::SetBackgroundColour(long colour) {
    const long previous=m_iBackgroundColour;
    m_iBackgroundColour=colour;
    Repaint();
    return previous;
}

void WorldOptions::MapColour(long original,long replacement) {
    m_ColourTranslationMap[original]=replacement;
}

long WorldOptions::GetMapColour(long colour) {
    return TranslateOutputColour(colour);
}

COLORREF WorldOptions::TranslateOutputColour(COLORREF colour) const {
    const auto mapped=m_ColourTranslationMap.find(colour);
    return mapped==m_ColourTranslationMap.end()?colour:mapped->second;
}

COLORREF WorldOptions::OutputBackgroundColour() const {
    if(static_cast<COLORREF>(m_iBackgroundColour)!=NO_COLOUR)
        return static_cast<COLORREF>(m_iBackgroundColour);
    return TranslateOutputColour(m_bCustom16isDefaultColour?m_customback[15]:m_normalcolour[0]);
}

static_assert(sizeof(long)==4,"Original option storage requires the Solaris/Win32 ILP32 ABI");
CString MUSHCLIENT_VERSION=VERSION_STRING;
const char *TranslateTime(const char *format) {return format;}
CString CFormat(const char *format,...) {
    va_list ap;va_start(ap,format);CString text;text.FormatV(format,ap);va_end(ap);return text;
}
CString TFormat(const char *format,...) {
    va_list ap;va_start(ap,format);CString text;text.FormatV(format,ap);va_end(ap);return text;
}
}

namespace mushworld {
bool WorldOptions::CheckConnected() {
    if(m_pSocket)return false;
    if(m_server!="0.0.0.0") {
        if(onNeedConnection)onNeedConnection();
        else ColourNote("white","red","The connection to the world is not open.");
    }
    return true;
}
bool WorldOptions::PortAliasScript(CAlias *alias,const CString &input) {
    if(alias->strProcedure.IsEmpty())return false;
    if(onAliasScript)return onAliasScript(alias,input);
    CheckScriptingAvailable("Alias",alias->dispid,alias->strProcedure);
    return false;
}
void WorldOptions::PortCommandBuffer(const CString &text) {SetCommand(text);}
void WorldOptions::PortNotepad(const CString &title,const CString &text,bool replace,bool fresh) {
    if(onNotepad)onNotepad(title,text,replace,fresh);
    else ColourNote("white","red","The notepad service is not attached.");
}
}

namespace mushworld {
bool WorldOptions::PortTimerScript(CTimer *timer,const CString &name){
    if(timer->strProcedure.IsEmpty())return false;
    if(!onTimerScript){
        CheckScriptingAvailable("Timer",timer->dispid,timer->strProcedure);
        return true;
    }
    timer->bExecutingScript=true;int source=m_iCurrentActionSource;m_iCurrentActionSource=eTimerFired;
    bool skip=onTimerScript(timer,timer->strLabel.IsEmpty()?name:timer->strLabel);m_iCurrentActionSource=source;timer->bExecutingScript=false;return skip;
}
}

namespace mushworld {
BOOL WorldOptions::SendToNotepad(LPCTSTR title,LPCTSTR text){
    if(!onNotepad)return FALSE;
    onNotepad(title,text,true,true);
    return TRUE;
}

BOOL WorldOptions::AppendToNotepad(LPCTSTR title,LPCTSTR text){
    if(!onNotepad)return FALSE;
    onNotepad(title,text,false,false);
    return TRUE;
}

BOOL WorldOptions::ReplaceNotepad(LPCTSTR title,LPCTSTR text){
    if(!onNotepad)return FALSE;
    onNotepad(title,text,true,false);
    return TRUE;
}

BOOL WorldOptions::ActivateNotepad(LPCTSTR title){
    if(onNotepadCommand && onNotepadCommand(title,NotepadCommand::activate,"",false))return TRUE;
    if(onImportNote)for(const auto &note:importNotes){
        if(note.first!=title)continue;
        onImportNote(note.first,note.second);
        return TRUE;
    }
    return FALSE;
}

CString WorldOptions::GetNotepadText(LPCTSTR title){
    return onNotepadText?onNotepadText(title):CString();
}

long WorldOptions::GetNotepadLength(LPCTSTR title){
    return GetNotepadText(title).GetLength();
}

NativeStringVariant WorldOptions::GetNotepadList(BOOL all){
    NativeValueArray list;
    if(onNotepadList){
        const auto titles=onNotepadList(all);
        if(!titles.empty()){
            list.CreateOneDim(VT_VARIANT,titles.size());
            for(long i=0;i<long(titles.size());++i){
                const NativeStringVariant title(titles[i]);
                list.PutElement(&i,&title);
            }
        }
    }
    return list.Detach();
}

long WorldOptions::SaveNotepad(LPCTSTR title,LPCTSTR path,BOOL replace){
    return onNotepadCommand && onNotepadCommand(title,NotepadCommand::save,path,replace);
}

long WorldOptions::CloseNotepad(LPCTSTR title,BOOL query){
    return onNotepadCommand && onNotepadCommand(title,NotepadCommand::close,"",query);
}

long WorldOptions::NotepadReadOnly(LPCTSTR title,BOOL readOnly){
    return onNotepadCommand && onNotepadCommand(title,NotepadCommand::readOnly,"",readOnly);
}
}
