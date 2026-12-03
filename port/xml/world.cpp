#include "world.h"
#include "../../version.h"
#include <unistd.h>
#include <fcntl.h>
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

void WorldOptions::LoadError(const char *type,const char *message,UINT line) {
    if(!line)line=::iLineLastItemFound;
    CString text=CFormat("Line %4u: %s (%s)",line,message,type);
    errors.push_back(text.str());if(onWarning)onWarning(text.str());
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
void WorldOptions::ColourNote(const char *,const char *,const char *text) {
    CString line=CString(text)+ENDLINE;DisplayMsg(line,line.GetLength(),COMMENT);
}
void WorldOptions::Trace(const char *format,...) {
    if(!onTrace)return;
    va_list args;va_start(args,format);CString line;line.FormatV(format,args);va_end(args);onTrace(line);
}
bool WorldOptions::PortAliasScript(CAlias *alias,const CString &input) {
    if(alias->strProcedure.IsEmpty())return false;
    if(onAliasScript)return onAliasScript(alias,input);
    ColourNote("white","red","Alias script cannot execute because scripting is not available in this build.");
    return false;
}
void WorldOptions::PortCommandBuffer(const CString &text) {
    if(onCommandBuffer)onCommandBuffer(text);
    else ColourNote("white","red","The command input service is not attached.");
}
void WorldOptions::PortNotepad(const CString &title,const CString &text,bool replace,bool fresh) {
    if(onNotepad)onNotepad(title,text,replace,fresh);
    else ColourNote("white","red","The notepad service is not attached.");
}
}

namespace mushworld {
bool WorldOptions::PortTimerScript(CTimer *timer,const CString &name){
    if(timer->strProcedure.IsEmpty())return false;
    if(!onTimerScript){
        if(m_bWarnIfScriptingInactive)ColourNote("white","red","Timer script cannot execute because scripting is not available in this build.");
        return true;
    }
    timer->bExecutingScript=true;int source=m_iCurrentActionSource;m_iCurrentActionSource=eTimerFired;
    onTimerScript(timer,timer->strLabel.IsEmpty()?name:timer->strLabel);m_iCurrentActionSource=source;timer->bExecutingScript=false;return false;
}
}
