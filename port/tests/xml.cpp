#include "../solaris/startup.h"
// Exercises the original xml/xmlparse.cpp and original XML helper functions.
#include "platform.h"
#include <fstream>
#include <unistd.h>

static void require(bool ok,const char *what) {if(!ok)throw std::runtime_error(what);}
static void parse(const std::string &text,const char *path) {
    {std::ofstream f(path,std::ios::binary); f.write(text.data(),text.size());}
    CFile f(path,CFile::modeRead); CXMLparser parser; parser.BuildStructure(&f);
    auto *root=FindNode(parser.m_xmlRoot,"muclient");require(root,"muclient root");
    auto *world=FindNode(*root,"world");require(world,"world element");
    CString name;Get_XML_string(*world,"name",name,false);require(name=="A & B","entity decoding");
    unsigned short port=0;Get_XML_ushort(*world,"port",port,false,1,65535);require(port==4057,"port");
    bool naws=false;Get_XML_boolean(*world,"naws",naws,false);require(naws,"original boolean syntax");
    COLORREF colour=0;Get_XML_colour(*world,"note_text_colour",colour,false);require(colour==RGB(255,0,0),"original named colour table");
    CTime date;Get_XML_date(*world,"date_saved",date,false);require(date.GetTime()!=0,"date");
    auto *triggers=FindNode(*root,"triggers");require(triggers,"triggers element retained");
    auto *trigger=FindNode(*triggers,"trigger");require(trigger,"trigger retained");
    CString send;FindNodeContents(*trigger,"send",send,false);require(send=="say <hello> & goodbye\r\nlook","original CDATA and newline handling");
}
int main(int argc,char **argv) {
#if defined(__sun)
    sst_sol7_run_init_array();
#endif
    try {
        CString formatted;
        const std::string longText(4096,'x');
        formatted.Format("%s:%d",longText.c_str(),42);
        require(formatted.str()==longText+":42","Solaris formatting buffer growth");
        require(argc==2,"scratch filename argument required");
        const std::string xml="<?xml version=\"1.0\"?>\r\n<!DOCTYPE muclient [<!ENTITY label 'A &amp; B'>]>\r\n<muclient><world name='&label;' port='4057' naws='Yes' note_text_colour='red' date_saved='2026-12-02 12:34:56'/><triggers><trigger match='^test$'><send><![CDATA[say <hello> & goodbye\nlook]]></send></trigger></triggers></muclient>";
        parse(xml,argv[1]);
        parse(std::string("\xef\xbb\xbf")+xml,argv[1]);
        std::string wide("\xff\xfe",2);for(unsigned char c:xml){wide+=char(c);wide+='\0';}parse(wide,argv[1]);
        // Byte-order test independent of host wchar_t size and endianness.
        const unsigned char utf16[]={0xe9,0,0x3d,0xd8,0,0xde};
        char utf8[6];require(WideCharToMultiByte(CP_UTF8,0,utf16,3,utf8,6,nullptr,nullptr)==6,"UTF-16 conversion length");
        require(std::string(utf8,6)=="\xc3\xa9\xf0\x9f\x98\x80","UTF-16LE to UTF-8");
        const unsigned char terminated[]={0xe9,0,0x3d,0xd8,0,0xde,0,0};char terminatedOut[7];
        require(WideCharToMultiByte(CP_UTF8,0,terminated,-1,terminatedOut,7,nullptr,nullptr)==7,
                "terminated UTF-16 conversion includes trailing null");
        require(std::string(terminatedOut,7)==std::string("\xc3\xa9\xf0\x9f\x98\x80\0",7),"terminated UTF-16 bytes");
        CString encoded="PG11Y2xpZW50Lz4=";SeeIfBase64(encoded);require(encoded=="<muclient/>","original base64 XML decoding");
        for(const char *bad:{"<muclient><world></muclient>","<muclient a='1' a='2'/>","<muclient>&unknown;</muclient>"}) {
            {std::ofstream f(argv[1]);f<<bad;}
            bool rejected=false;try{CFile f(argv[1],0);CXMLparser p;p.BuildStructure(&f);}catch(CException *e){e->Delete();rejected=true;}
            require(rejected,"invalid XML accepted");
        }
        unlink(argv[1]);std::puts("Original MUSHclient XML regression passed");return 0;
    }catch(CException *e){std::fprintf(stderr,"XML regression: %s\n",e->what());e->Delete();return 1;}catch(const std::exception &e){std::fprintf(stderr,"XML regression: %s\n",e.what());return 1;}
}
