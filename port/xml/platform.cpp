#include "platform.h"
#include "regexp_preferences.h"
#include <sys/stat.h>
#include <unistd.h>
BOOL CFile::GetStatus(const char *path,CFileStatus &status){
    struct stat details{};if(stat(path,&details))return FALSE;
    status.m_mtime=CTime(details.st_mtime);status.m_attribute=0;
    if(S_ISDIR(details.st_mode))status.m_attribute|=CFile::directory;
    if(!(details.st_mode&(S_IWUSR|S_IWGRP|S_IWOTH)))status.m_attribute|=CFile::readOnly;
    return TRUE;
}
CString Make_Absolute_Path(CString path){
    path.Replace("\\","/");
    if(path.Left(1)=="/")return path;
    char directory[PATH_MAX];if(!getcwd(directory,sizeof directory))ThrowFileException("Cannot resolve working directory: %s",std::strerror(errno));
    if(path.Left(2)=="./")path=path.Mid(2);
    return CString(directory)+"/"+path;
}
CString ResolveExecutablePath(const char *argument){
    const std::string name=argument;
    if(name.find('/')!=std::string::npos)return Make_Absolute_Path(argument);
    if(const char *environment=std::getenv("PATH")){
        const std::string path=environment;
        for(std::size_t begin=0;begin<=path.size();){
            const auto end=path.find(':',begin);
            const std::string directory=path.substr(begin,end-begin);
            const CString candidate=Make_Absolute_Path((directory.empty()?name:directory+"/"+name).c_str());
            struct stat info{};
            if(stat(candidate,&info)==0 && S_ISREG(info.st_mode) && access(candidate,X_OK)==0)
                return candidate;
            if(end==std::string::npos)break;
            begin=end+1;
        }
    }
    return Make_Absolute_Path(argument);
}
CString ExtractDirectory(CString path){path.Replace("\\","/");int slash=path.ReverseFind('/');return slash<0?CString("./"):path.Left(slash+1);}
CString RemoveFinalSlash(CString path){while(path.GetLength()>1&&(path.Right(1)=="/"||path.Right(1)=="\\"))path=path.Left(path.GetLength()-1);return path;}
void RemoveTrailingBackslash(CString &path){path=RemoveFinalSlash(path);}
bool UpstreamRegexpMatchEmptyDefault(){return kRegexpMatchEmpty;}
CMUSHclientApp App;
CMUSHclientApp::CMUSHclientApp() { m_strWorkingDirectory=Make_Absolute_Path(""); MXP_LoadEntities(); MXP_LoadColours(); }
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
