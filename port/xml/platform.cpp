#include "platform.h"
#include "regexp_preferences.h"
#include <sys/stat.h>
BOOL CFile::GetStatus(const char *path,CFileStatus &status){
    struct stat details{};if(stat(path,&details))return FALSE;
    status.m_mtime=CTime(details.st_mtime);return TRUE;
}
bool UpstreamRegexpMatchEmptyDefault(){return kRegexpMatchEmpty;}
CMUSHclientApp App;
CMUSHclientApp::CMUSHclientApp() { MXP_LoadEntities(); MXP_LoadColours(); }
[[noreturn]] void ThrowErrorException(const char *format,...) {
    va_list ap; va_start(ap,format); CString message; message.FormatV(format,ap); va_end(ap);
    throw new CException(message.str());
}
[[noreturn]] void ThrowFileException(const char *format,...) {
    va_list ap;va_start(ap,format);CString message;message.FormatV(format,ap);va_end(ap);
    throw new CFileException(message.str());
}
int WideCharToMultiByte(unsigned cp,unsigned,LPCWSTR bytes,int count,char *out,int capacity,const char*,BOOL*) {
    if(cp!=CP_UTF8||!bytes||count < -1) return 0;
    if(count==-1){count=0;while(bytes[2*count]||bytes[2*count+1])++count;++count;}
    std::string encoded;
    for(int i=0;i<count;++i) {
        unsigned c=bytes[2*i]|(unsigned(bytes[2*i+1])<<8);
        if(c>=0xd800&&c<=0xdbff) {
            if(++i>=count)return 0;
            unsigned low=bytes[2*i]|(unsigned(bytes[2*i+1])<<8);
            if(low<0xdc00||low>0xdfff)return 0;
            c=0x10000+((c-0xd800)<<10)+(low-0xdc00);
        } else if(c>=0xdc00&&c<=0xdfff)return 0;
        if(c<0x80) encoded+=char(c);
        else if(c<0x800) {encoded+=char(0xc0|(c>>6));encoded+=char(0x80|(c&63));}
        else if(c<0x10000) {encoded+=char(0xe0|(c>>12));encoded+=char(0x80|((c>>6)&63));encoded+=char(0x80|(c&63));}
        else {encoded+=char(0xf0|(c>>18));encoded+=char(0x80|((c>>12)&63));encoded+=char(0x80|((c>>6)&63));encoded+=char(0x80|(c&63));}
    }
    if(out) {if(capacity<int(encoded.size()))return 0;std::memcpy(out,encoded.data(),encoded.size());}
    return static_cast<int>(encoded.size());
}

CString CMUSHclientApp::GetUniqueString() {
    CString number;number.Format("%lld",GetUniqueNumber());return number;
}

void (*CException::reporter)(const char *)=nullptr;

int PortMessageBox(LPCTSTR text,UINT,UINT) {CException error(text);return error.ReportError();}
