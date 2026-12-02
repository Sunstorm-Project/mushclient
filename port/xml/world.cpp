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
