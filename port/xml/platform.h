// The file/container boundary used by Gammon's XML reader. No XML grammar here.
#pragma once
#include "../mfc_shim.h"
#include <climits>
#include <ctime>
#include <list>
#include <map>
#include <stdexcept>
#include <memory>
#include <cerrno>

// Win32 and Solaris SPARC both use 32-bit long; retain that contract on LP64 hosts.
#undef LONG_MIN
#undef LONG_MAX
#define LONG_MIN (-2147483647L - 1)
#define LONG_MAX 2147483647L
using __int64 = long long;
#define _atoi64 atoll
using LONG = long;
using BYTE = unsigned char;
using COLORREF = std::uint32_t;
using LPCWSTR = const unsigned char *;
using POSITION = const void *;
class CObject {};
class CMapStringToPtr {};
class CPtrList {};

template<class Base, class Key, class Value> class CTypedPtrMap {
    std::map<Key, Value> values;
public:
    int GetCount() const {return static_cast<int>(values.size());}
    bool IsEmpty() const {return values.empty();}
    bool RemoveKey(const Key &key) {return values.erase(key)!=0;}
    void InitHashTable(unsigned, BOOL = TRUE) {}
    void SetAt(const Key &key, const Value &value) { values[key] = value; }
    BOOL Lookup(const Key &key, Value &value) const {
        auto it=values.find(key); if(it==values.end()) return FALSE;
        value=it->second; return TRUE;
    }
    void RemoveAll() { values.clear(); }
    POSITION GetStartPosition() const { return values.empty()?nullptr:&*values.begin(); }
    void GetNextAssoc(POSITION &pos, Key &key, Value &value) const {
        const auto *item=static_cast<const typename decltype(values)::value_type *>(pos);
        auto it=values.find(item->first); key=it->first; value=it->second;
        ++it; pos=it==values.end()?nullptr:&*it;
    }
};
using CMapStringToString=CTypedPtrMap<CMapStringToPtr,CString,CString>;

template<class Base, class T> class CTypedPtrList {
    struct Node { T value; Node *next=nullptr,*prev=nullptr; explicit Node(const T &v):value(v){} };
    Node *head=nullptr, *tail=nullptr;
    unsigned count=0;
public:
    CTypedPtrList()=default;
    CTypedPtrList(const CTypedPtrList &)=delete;
    CTypedPtrList &operator=(const CTypedPtrList &)=delete;
    ~CTypedPtrList() { RemoveAll(); }
    bool IsEmpty() const { return !head; }
    unsigned GetCount() const { return count; }
    void AddTail(const T &value) {
        Node *n=new Node(value);n->prev=tail;if(tail) tail->next=n; else head=n; tail=n; ++count;
    }
    T RemoveHead() { Node *n=head; T v=n->value; head=n->next; if(head)head->prev=nullptr;else tail=nullptr; delete n; --count; return v; }
    void RemoveAll() { while(head) RemoveHead(); }
    void Remove(const T &value) {
        Node *previous=nullptr;
        for(Node *n=head;n;previous=n,n=n->next) if(n->value==value) {
            if(previous)previous->next=n->next;else head=n->next;
            if(n->next)n->next->prev=previous;
            if(tail==n)tail=previous;delete n;--count;return;
        }
    }
    POSITION InsertAfter(POSITION pos,const T &value) {
        if(!pos){AddHead(value);return head;}
        Node *previous=const_cast<Node*>(static_cast<const Node*>(pos));Node *n=new Node(value);
        n->next=previous->next;n->prev=previous;if(n->next)n->next->prev=n;previous->next=n;if(tail==previous)tail=n;++count;return n;
    }
    T GetHead() const {return head->value;}
    POSITION GetTailPosition() const {return tail;}
    void AddHead(const T &value) {
        Node *n=new Node(value);n->next=head;if(head)head->prev=n;head=n;if(!tail)tail=n;++count;
    }
    T GetTail() const {return tail->value;}
    T RemoveTail() {T value=tail->value;RemoveAt(tail);return value;}
    POSITION Find(const T &value) const {
        for(Node *n=head;n;n=n->next)if(n->value==value)return n;
        return nullptr;
    }
    void RemoveAt(POSITION pos) {
        Node *previous=nullptr;
        for(Node *n=head;n;previous=n,n=n->next)if(n==pos){
            if(previous)previous->next=n->next;else head=n->next;
            if(n->next)n->next->prev=previous;
            if(tail==n)tail=previous;delete n;--count;return;
        }
    }
    POSITION FindIndex(long index) const {
        if(index<0 || static_cast<unsigned long>(index)>=count)return nullptr;
        Node *node=head;
        while(index--)node=node->next;
        return node;
    }
    POSITION GetHeadPosition() const { return head; }
    T GetNext(POSITION &pos) const { const Node *n=static_cast<const Node*>(pos); pos=n->next; return n->value; }
    T GetPrev(POSITION &pos) const { const Node *n=static_cast<const Node*>(pos);pos=n->prev;return n->value; }
    T GetAt(POSITION pos) const {return static_cast<const Node*>(pos)->value;}
};
using CStringList=CTypedPtrList<CPtrList,CString>;
class CPtrArray {};
template<class Base,class T> class CTypedPtrArray {
    std::vector<T> values;
public:
    void SetSize(unsigned size){values.resize(size);}
    void SetAt(unsigned index,const T &value){values.at(index)=value;}
    T *GetData(){return values.data();}
    T &operator[](unsigned index){return values.at(index);}
    unsigned GetSize() const {return values.size();}
};
#define DELETE_LIST(list) do { while(!(list).IsEmpty()) delete (list).RemoveHead(); } while(false)
#define DELETE_MAP(map,type) do { CString key; type *value; CTypedPtrList<CPtrList,type*> items; \
 for(POSITION pos=(map).GetStartPosition();pos;) { (map).GetNextAssoc(pos,key,value);items.AddTail(value); } \
 (map).RemoveAll();DELETE_LIST(items); } while(false)

[[noreturn]] void ThrowErrorException(const char *,...);
[[noreturn]] void ThrowFileException(const char *,...);
struct CFileStatus;
class CFile {
    std::FILE *file=nullptr;
    CString path;
protected:
    CFile()=default;
public:
    enum {modeRead=0,modeWrite=1,modeReadWrite=2,shareDenyWrite=0x20,modeCreate=0x1000,typeBinary=0,readOnly=1,directory=0x10};
    CFile(const char *name, unsigned flags) : file(std::fopen(name,(flags&modeCreate)?"w+b":(flags&3)?"r+b":"rb")),path(name) {
        if(!file)ThrowFileException("%s: %s",name,std::strerror(errno));
    }
    CFile(const CFile &)=delete;
    virtual ~CFile() { if(file) std::fclose(file); }
    void Close(){if(file){std::FILE *closing=file;file=nullptr;if(std::fclose(closing))ThrowFileException("File close failed: %s",std::strerror(errno));}}
    void Write(const void *data,UINT size){if(std::fwrite(data,1,size,file)!=size)ThrowFileException("File write failed: %s",std::strerror(errno));}
    void Flush(){if(std::fflush(file))ThrowFileException("File flush failed: %s",std::strerror(errno));}
    virtual void SeekToBegin(){if(std::fseek(file,0,SEEK_SET))ThrowFileException("File seek failed: %s",std::strerror(errno));}
    static BOOL GetStatus(const char *,CFileStatus &);
    virtual unsigned long GetLength() const {
        long here=std::ftell(file); if(here<0||std::fseek(file,0,SEEK_END))ThrowFileException("File seek failed: %s",std::strerror(errno));
        long end=std::ftell(file); if(end<0||std::fseek(file,here,SEEK_SET))ThrowFileException("File seek failed: %s",std::strerror(errno));
        return static_cast<unsigned long>(end);
    }
    virtual UINT Read(void *data,UINT size) {UINT count=static_cast<UINT>(std::fread(data,1,size,file));if(std::ferror(file))ThrowFileException("File read failed: %s",std::strerror(errno));return count;}
    CString GetFilePath() const { return path; }
};
// Read-only view for the synchronous XML signature check and document loader.
class CMemFile final : public CFile {
    const char *bytes;
    size_t length,position=0;
public:
    CMemFile(const char *source,size_t size):bytes(source),length(size){}
    unsigned long GetLength() const override{return length;}
    void SeekToBegin() override{position=0;}
    UINT Read(void *destination,UINT size) override{
        UINT count=std::min<size_t>(size,length-position);
        std::memcpy(destination,bytes+position,count);
        position+=count;
        return count;
    }
};
class CTimeSpan {
    double seconds;
public: explicit CTimeSpan(double value):seconds(value){}
    double GetTotalSeconds() const{return seconds;}
};
class CTime {
    std::time_t value=0;
public:
    CTime()=default;
    CTime(int n):value(n){}
    CTime(int y,int m,int d,int h,int min,int sec,int dst=-1) {
        std::tm t={};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;t.tm_hour=h;t.tm_min=min;t.tm_sec=sec;t.tm_isdst=dst;
        value=std::mktime(&t);
    }
    static CTime GetCurrentTime() { return CTime(std::time(nullptr)); }
    CTime(std::time_t t):value(t){}
    CString Format(const char *format) const {
        auto time = std::localtime(&value);
        if (!time) return "";
        std::string nativeFormat;
        for (const char *p = format; *p; ++p) {
            if (*p == '%' && p[1] == '%') {
                nativeFormat += "%%";
                ++p;
            } else if (*p == '%' && p[1] == '#' && p[2] == 'I') {
                // MFC uses an unpadded 12-hour clock for session headers.
                nativeFormat += std::to_string((time->tm_hour + 11) % 12 + 1);
                p += 2;
            } else {
                nativeFormat += *p;
            }
        }
        char buffer[128];
        if (!std::strftime(buffer, sizeof buffer, nativeFormat.c_str(), time)) return "";
        return buffer;
    }
    std::time_t GetTime() const { return value; }
    bool operator==(const CTime &other) const{return value==other.value;}
    bool operator!=(const CTime &other) const{return !(*this==other);}
};
struct CFileStatus { CTime m_mtime;unsigned m_attribute=0; };
inline CTimeSpan operator-(const CTime &a,const CTime &b){return CTimeSpan(std::difftime(a.GetTime(),b.GetTime()));}
constexpr COLORREF RGB(unsigned r,unsigned g,unsigned b) { return (r&255)|((g&255)<<8)|((b&255)<<16); }
constexpr unsigned GetRValue(COLORREF c) {return c&255;}
constexpr unsigned GetGValue(COLORREF c) {return (c>>8)&255;}
constexpr unsigned GetBValue(COLORREF c) {return (c>>16)&255;}
struct CColours { CString strName; COLORREF iColour=0; };
struct tMXP_colour { const char *pName; COLORREF iColour; };
namespace mushworld { class WorldOptions; }
class PortWorldDocTemplate {
    CTypedPtrList<CPtrList,mushworld::WorldOptions*> documents;
public:
    POSITION GetFirstDocPosition() const {return documents.GetHeadPosition();}
    mushworld::WorldOptions *GetNextDoc(POSITION &pos) const {return documents.GetNext(pos);}
    void Add(mushworld::WorldOptions *doc) {documents.AddTail(doc);}
    void Remove(mushworld::WorldOptions *doc) {documents.Remove(doc);}
};
bool UpstreamRegexpMatchEmptyDefault();
class CMUSHclientApp {
public:
    PortWorldDocTemplate worldTemplate;
    PortWorldDocTemplate *m_pWorldDocTemplate=&worldTemplate;
    CMapStringToString m_EntityMap;
    CTypedPtrMap<CMapStringToPtr,CString,CColours*> m_ColoursMap;
    CMUSHclientApp();
    ~CMUSHclientApp() { DELETE_MAP(m_ColoursMap,CColours); }
    bool m_bRegexpMatchEmpty=UpstreamRegexpMatchEmptyDefault();
    long long m_iCounterFrequency=1000000000;
    unsigned m_nTimerInterval=0;
    CTime m_whenClientStarted=CTime::GetCurrentTime();
    bool m_bReconnectOnLinkFailure=false;
    bool m_bEnablePackageLibrary=true; // Original AllowLoadingDlls default is 1.
    CString m_strLuaScript;
    bool m_bConfirmBeforeClosingWorld=true,m_bConfirmBeforeSavingVariables=true;
    bool m_bConfirmLogFileClose=true,m_bAppendToLogFiles=false;
    CString m_strWorkingDirectory,m_strDefaultLogFileDirectory="./logs/";
    // Original globalregistryoptions.cpp WordDelimiters default.
    CString m_strWordDelimiters=".,()[]\"\'";
    CString m_strPluginsDirectory="./plugins/",m_strDefaultStateFilesDirectory="./state/",
            m_strDefaultWorldFileDirectory="./worlds/",m_strMUSHclientFileName;
    long long m_nUniqueNumber=0;
    long long GetUniqueNumber() {return m_nUniqueNumber++;}
    CString GetUniqueString();
    void MXP_LoadEntities();
    void MXP_LoadColours();
};
extern CMUSHclientApp App;
#define NUMITEMS(a) (sizeof(a)/sizeof((a)[0]))
class CException : public std::exception {
    std::string message;
public:
    explicit CException(std::string s):message(std::move(s)){}
    const char *what() const noexcept override { return message.c_str(); }
    void Delete() {delete this;}
    static void (*reporter)(const char *);
    UINT ReportError(UINT=0,UINT=0) const {
        if(reporter)reporter(what());else std::fprintf(stderr,"%s\n",what());
        return 1;
    }
    BOOL GetErrorMessage(char *out,UINT size,UINT *context=nullptr) const {
        if(context)*context=0; if(size){std::strncpy(out,message.c_str(),size);out[size-1]=0;}return TRUE;
    }
};
class CFileException : public CException {public:using CException::CException;};
class CArchiveException : public CException {
public:enum {badSchema=1};explicit CArchiveException(int):CException("Invalid XML archive schema"){}
};
[[noreturn]] inline void AfxThrowArchiveException(int cause){throw new CArchiveException(cause);}
[[noreturn]] void ThrowErrorException(const char *,...);
CString decodeBase64(const char *);
void SeeIfBase64(CString &);
bool SetColour(const CString &,COLORREF &);
void StringToList(CString,const char *,CStringList &);
int myAtoF(const char *,double *);
bool IsNumber(const CString &,bool bAllowSign=true);
// The original file reader interprets a Win32 UTF-16LE byte buffer.
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
int WideCharToMultiByte(unsigned,unsigned,LPCWSTR,int,char*,int,const char*,BOOL*);
#include "../../xml/xmlparse.h"

CString FixupEscapeSequences(const CString &);

int PortMessageBox(LPCTSTR,UINT=0,UINT=0);
CString Make_Absolute_Path(CString);
CString ResolveExecutablePath(const char *);
CString ExtractDirectory(CString);
CString RemoveFinalSlash(CString);
void RemoveTrailingBackslash(CString &);
