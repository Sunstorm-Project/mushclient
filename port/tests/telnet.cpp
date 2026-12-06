#include "../solaris/startup.h"
// Link the original Telnet handlers with a recording transport.
#include "stdafx.h"
#include "doc.h"

static std::string reply;
static unsigned zAllocations=0,zFrees=0;
static voidpf countedAlloc(voidpf,uInt count,uInt size) {
    void *memory=std::calloc(count,size);if(memory)++zAllocations;return memory;
}
static void countedFree(voidpf,voidpf memory) {if(memory)++zFrees;std::free(memory);}
void CMUSHclientDoc::SendPacket(const char *data, int size) {
    reply.append(data, size);
}

#include <stdexcept>
#include "mccp.h"
static void testMxpEntities(){
    const unsigned char start[]={IAC,SB,TELOPT_MXP,IAC,SE},stop[]={IAC,DONT,TELOPT_MXP};
    std::string input(reinterpret_cast<const char*>(start),sizeof start);
    input+="<!EN denied 'no'>\x1b[4z<!ENTITY lamp '&lt;lit&gt;'>"
           "<!-- > skipped -->&LAMP;&#65;&#x42;\x1b[2z&amp;\n&lamp;\x1b[3z&#67;";
    input.append(reinterpret_cast<const char*>(stop),sizeof stop);input+="&lamp;";
    for(size_t split=0;split<=input.size();++split){
        CMUSHclientDoc doc;doc.m_iUseMXP=eOnCommandMXP;doc.EnableDisplay();
        CMapStringToString globals;globals.SetAt("lt","<");globals.SetAt("gt",">");doc.globalEntities=&globals;
        std::string display,events,entity;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){display.append(line->text,line->len);display+='\n';};
        doc.onPluginNotify=[&](const std::string &name){events+=name+" ";};
        doc.onPluginText=[&](const std::string &name,const char *text,bool){
            if(name=="OnPluginMXPsetEntity")entity=text;
            return true;
        };
        doc.Receive(input.data(),split);doc.Receive(input.data()+split,input.size()-split);
        display.append(doc.m_pCurrentLine->text,doc.m_pCurrentLine->len);
        CString value;
        if(display!="<lit>AB&amp;\n<lit>C&lamp;" || events!="OnPluginMXPstart OnPluginMXPstop " ||
           entity!="lamp=<lit>" || doc.localEntities.Lookup("denied",value) || doc.m_bMXP)
            throw std::runtime_error("MXP negotiation, modes and entity replay: "+display+" / "+events+" / "+entity);
    }
}
static void testMxpFormatting(){
    const std::string input="<b>A<i>B</b>C\x1b[1z<u>D\n</u>E\x1b[1z</u>F<br>G\x1b[1z<br>H\x1b[1z<hr>\x1b[1z<hr>I";
    for(size_t split=0;split<=input.size();++split){
        CMUSHclientDoc doc;doc.EnableDisplay();doc.MXP_On();
        std::string visible;std::vector<unsigned> flags;std::vector<size_t> rules;
        auto record=[&](CLine &line){
            if(line.flags&HORIZ_RULE)rules.push_back(visible.size());
            visible.append(line.text,line.len);
            for(POSITION pos=line.styleList.GetHeadPosition();pos;){
                auto *style=line.styleList.GetNext(pos);
                for(int i=0;i<style->iLength;++i)flags.push_back(style->iFlags&(HILITE|BLINK|UNDERLINE));
            }
        };
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){record(*line);visible+='\n';};
        doc.Receive(input.data(),split);doc.Receive(input.data()+split,input.size()-split);
        record(*doc.m_pCurrentLine);
        const std::vector<unsigned> expected={HILITE,HILITE|BLINK,0,UNDERLINE,UNDERLINE,0,0,0,0};
        if(visible!="ABCD\nEF\nG\nH\n\n\nI"||flags!=expected||rules!=std::vector<size_t>{12,13})
            throw std::runtime_error("MXP formatting and secure tag lifetime: "+visible);
    }
}
static void testMxpLayout(){
    const std::string input="start\x1b[6z<ol><li>first<li>second</ol>after<ul><li>item</ul><ol><li>again</ol>end<p>\t word.   Next!\t OK.\r\nHere\r\n \r\nlast</p>end";
    const std::vector<std::string> expected={"start"," 1. first"," 2. second","after"," * item"," 1. again","end word.  Next!  OK.  Here ","","last","end"};
    for(size_t split=0;split<=input.size();++split){
        CMUSHclientDoc doc;doc.EnableDisplay();doc.MXP_On();
        std::vector<std::unique_ptr<CLine>> lines;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){lines.push_back(std::move(line));};
        doc.retainedMxpLines=[&](long first,CLineList &buffer){
            for(auto &line:lines)if(line->m_nLineNumber>=first)buffer.AddTail(line.get());
        };
        doc.Receive(input.data(),split);doc.Receive(input.data()+split,input.size()-split);
        std::vector<std::string> actual;
        for(auto &line:lines)actual.emplace_back(line->text,line->len);
        actual.emplace_back(doc.m_pCurrentLine->text,doc.m_pCurrentLine->len);
        if(actual!=expected){
            std::string details="MXP layout at input split "+std::to_string(split);
            for(const auto &line:actual)details+=" ["+line+"]";
            throw std::runtime_error(details);
        }
    }
}
static void testTerminalControls(){
    const std::string input="a\tb\a\r\n\033[31mold\rnew\t!\r\n";
    for(bool clear:{false,true})for(size_t split=0;split<=input.size();++split){
        CMUSHclientDoc doc;doc.EnableDisplay();
        doc.carriageReturnClearsLine=[clear]{return clear;};
        int bells=0;doc.onBell=[&]{++bells;};
        std::vector<std::unique_ptr<CLine>> lines;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){lines.push_back(std::move(line));};
        doc.Receive(input.data(),split);doc.Receive(input.data()+split,input.size()-split);
        if(bells!=1 || lines.size()!=2 || std::string(lines[0]->text,lines[0]->len)!="a       b" ||
           std::string(lines[1]->text,lines[1]->len)!=(clear?"new     !":"oldnew  !") ||
           lines[1]->styleList.GetTail()->iForeColour!=(clear?WHITE:RED))
            throw std::runtime_error("Received tab, bell, CR overwrite or CRLF at split "+std::to_string(split));
    }
}
static void testMxpLinks(){
    CMUSHclientDoc doc;doc.EnableDisplay();doc.MXP_On();
    std::vector<std::unique_ptr<CLine>> lines;
    doc.onDisplayLine=[&](std::unique_ptr<CLine> line){lines.push_back(std::move(line));};
    doc.retainedMxpLines=[&](long first,CLineList &buffer){
        for(auto &line:lines)if(line->m_nLineNumber>=first)buffer.AddTail(line.get());
    };
    const std::string wire="\x1b[6z<send href='look &text;' hint='See &text;'><b>gate</b></send>."
        "<send prompt>say </send><a href='https://example.invalid/'>help</a>"
        "<a xch_cmd='Look &text;' xch_hint='See &text;'>plaque</a>\r\n";
    for(char byte:wire)doc.Receive(&byte,1);
    if(lines.size()!=1)throw std::runtime_error("MXP links: missing display line");
    const auto &line=*lines[0];
    std::vector<unsigned> actions;
    for(POSITION pos=line.styleList.GetHeadPosition();pos;){
        const CStyle *style=line.styleList.GetNext(pos);
        if(!style->iLength)continue;
        actions.push_back(style->iFlags&ACTIONTYPE);
        if(actions.back()==ACTION_SEND){
            if(!style->pAction)throw std::runtime_error("MXP SEND action missing");
            if(actions.size()==1){
                if(style->pAction->m_strAction!="look gate" || style->pAction->m_strHint!="See gate" || !(style->iFlags&HILITE))
                    throw std::runtime_error("MXP SEND action, hint, or nested bold");
            }else if(style->pAction->m_strAction!="Look plaque" || style->pAction->m_strHint!="See plaque")
                throw std::runtime_error("Pueblo command link target or hint");
        }
        if(actions.back()==ACTION_PROMPT && (!style->pAction || style->pAction->m_strAction!="say "))
            throw std::runtime_error("MXP PROMPT uses visible text");
        if(actions.back()==ACTION_HYPERLINK && (!style->pAction || style->pAction->m_strAction!="https://example.invalid/"))
            throw std::runtime_error("MXP A action");
    }
    if(actions!=std::vector<unsigned>{ACTION_SEND,ACTION_NONE,ACTION_PROMPT,ACTION_HYPERLINK,ACTION_SEND} ||
       !doc.m_bPuebloActive)
        throw std::runtime_error("MXP action boundaries or Pueblo command link type");
}
static void testMxpImageLinks(){
    const std::string url="https://example.invalid/atlas.png";
    const std::string cases[]={
        "before\x1b[6z<image url='https://example.invalid/' fname='atlas.png'>after\r\n",
        "before\x1b[6z<img src='https://example.invalid/atlas.png'>after\r\n"
    };
    for(const auto &wire:cases)for(size_t split=0;split<=wire.size();++split){
        CMUSHclientDoc doc;doc.EnableDisplay();doc.MXP_On();
        std::vector<std::unique_ptr<CLine>> lines;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){lines.push_back(std::move(line));};
        doc.Receive(wire.data(),split);doc.Receive(wire.data()+split,wire.size()-split);
        if(lines.size()!=3)throw std::runtime_error("MXP image line boundaries");
        auto text=[&](size_t row){return std::string(lines[row]->text,lines[row]->len);};
        const auto *style=lines[1]->styleList.GetHead();
        if(text(0)!="before" || text(1)!="["+url+"]" || text(2)!="after" ||
           !style->pAction || style->pAction->m_strAction!=url.c_str() ||
           (style->iFlags&ACTIONTYPE)!=ACTION_HYPERLINK ||
           (lines[2]->styleList.GetHead()->iFlags&ACTIONTYPE)!=ACTION_NONE)
            throw std::runtime_error("MXP image link text, target or style after image");
    }
    CMUSHclientDoc pueblo;pueblo.EnableDisplay();pueblo.MXP_On(true);
    std::string output;
    pueblo.onDisplayLine=[&](std::unique_ptr<CLine> line){output.append(line->text,line->len);output+='\n';};
    const std::string html="\x1b[6z<img src='https://example.invalid/atlas.png' xch_mode='purehtml'>one\r\ntwo<img xch_mode='html'>\r\n";
    for(char byte:html)pueblo.Receive(&byte,1);
    if(output!="["+url+"]\nonetwo\n")throw std::runtime_error("Pueblo image src and newline modes");
}
static void testPuebloNegotiation(){
    const std::string nonce="0123456789abcdef0123456789abcdef";
    const std::string announcement="This world is Pueblo 2.50 enhanced.\r\n";
    const std::string wire=announcement+"plain <example>\r\n</xch_mudtext><b>ready</b>\r\n";
    for(bool enabled:{false,true}){
        CMUSHclientDoc doc;doc.EnableDisplay();doc.m_iUseMXP=eUseMXP;
        std::string output,reply;
        doc.puebloDetectionEnabled=[enabled]{return enabled;};
        doc.puebloNonce=[&]{return nonce;};
        doc.onPuebloReply=[&](const CString &text){reply=text.str();};
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.append(line->text,line->len);output+="\r\n";};
        for(char byte:wire)doc.Receive(&byte,1);
        if(enabled){
            if(!doc.m_bPuebloActive || output!=announcement+"plain <example>\r\nready\r\n" ||
               reply!="PUEBLOCLIENT 2.50 md5=\""+nonce+"\"")
                throw std::runtime_error("Pueblo negotiation reply, fragmented marker or secure output");
        }else if(doc.m_bPuebloActive || !reply.empty() || output!=wire)
            throw std::runtime_error("Pueblo disabled must preserve input");
    }
}
static void testPuebloPageLayout(){
    CMUSHclientDoc doc;doc.EnableDisplay();doc.MXP_On(true);
    std::vector<std::unique_ptr<CLine>> lines;
    doc.onDisplayLine=[&](std::unique_ptr<CLine> line){lines.push_back(std::move(line));};
    doc.retainedMxpLines=[&](long first,CLineList &buffer){
        for(auto &line:lines)if(line->m_nLineNumber>=first)buffer.AddTail(line.get());
    };
    const std::string wire="\x1b[6z<html><body><pre>  code\r\n  more</pre>\r\n"
        "<b>bold<xch_page>plain</body></html>\r\n";
    for(char byte:wire)doc.Receive(&byte,1);
    if(lines.size()!=3)throw std::runtime_error("Pueblo page line count");
    auto text=[&](size_t index){return std::string(lines[index]->text,lines[index]->len);};
    if(text(0)!="  code" || text(1)!="  more" || text(2)!="boldplain" ||
       !(lines[2]->styleList.GetHead()->iFlags&HILITE) || (lines[2]->styleList.GetTail()->iFlags&HILITE) ||
       doc.m_bPreMode || !doc.m_bPuebloActive)
        throw std::runtime_error("Pueblo preformatted output and page style reset");
}
int main() {
#if defined(__sun)
    sst_sol7_run_init_array();
#endif
    try{testMccp();testMxpEntities();testMxpFormatting();testMxpLayout();testMxpLinks();testMxpImageLinks();testPuebloNegotiation();testPuebloPageLayout();testTerminalControls();}catch(const std::exception &error){fprintf(stderr,"%s\n",error.what());return 1;}
    const unsigned char stream[] = {
        'A', IAC, DO, TELOPT_NAWS, IAC, SB, 201, 'x', 0, IAC, IAC, 'y', IAC, SE,
        27, '[', '3', '1', 'm', 'B', IAC, IAC, IAC, GO_AHEAD
    };
    const unsigned char expectedReply[] = {
        IAC, WILL, TELOPT_NAWS, IAC, SB, TELOPT_NAWS, 0, 80, 0, 24, IAC, SE
    };
    for (std::size_t split = 0; split <= sizeof stream; ++split) {
        CMUSHclientDoc doc;
        doc.m_bNAWS = true;
        doc.m_bConvertGAtoNewline = true;
        unsigned subnegotiations=0,goAheads=0;bool validCallbacks=true;
        doc.onPluginNumberText=[&](const std::string &name,long option,const std::string &text,bool yes,bool no){
            ++subnegotiations;validCallbacks=validCallbacks&&name=="OnPluginTelnetSubnegotiation"&&option==201&&
                text==std::string("x\0\xffy",4)&&!yes&&!no;return true;
        };
        doc.onPluginNotify=[&](const std::string &name){++goAheads;validCallbacks=validCallbacks&&name=="OnPlugin_IAC_GA";};
        reply.clear();
        char buf[sizeof stream];
        std::memcpy(buf, stream, sizeof stream);
        const auto first = doc.FilterTelnet(buf, split);
        std::string visible(buf, first);
        const auto second = doc.FilterTelnet(buf + split, sizeof stream - split);
        visible.append(buf + split, second);
        if (!validCallbacks||subnegotiations!=1||goAheads!=1||visible != "A\x1b[31mB\xff\n" ||
            reply != std::string(reinterpret_cast<const char *>(expectedReply), sizeof expectedReply)) {
            std::fprintf(stderr, "Telnet replay failed at split %zu\n", split);
            return 1;
        }
    }
    // Original ANSI interpretation must preserve style state across every packet split.
    const std::string ansi="A\x1b[1;31mB\x1b[0mC\x1b[38;5;196mD\x1b[38;2;12;34;56mE\x1b[48;2;2;4;6mF\x1b[7mG\nH";
    for(std::size_t split=0;split<=ansi.size();++split){
        CMUSHclientDoc doc;doc.EnableDisplay();
        std::string visible;std::vector<COLORREF> fore,back;std::vector<unsigned short> flags;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> owned){const CLine &line=*owned;
            visible.append(line.text,line.len);
            for(POSITION pos=line.styleList.GetHeadPosition();pos;){CStyle *style=line.styleList.GetNext(pos);COLORREF f,b;doc.GetStyleRGB(style,f,b);
                for(unsigned i=0;i<style->iLength;++i){fore.push_back(f);back.push_back(b);flags.push_back(style->iFlags);}}
        };
        std::vector<char> bytes(ansi.begin(),ansi.end());
        doc.FilterTelnet(bytes.data(),split);doc.FilterTelnet(bytes.data()+split,bytes.size()-split);
        if(visible!="ABCDEFG"||fore.size()!=7||fore[0]!=RGB(192,192,192)||fore[1]!=RGB(255,0,0)||!(flags[1]&HILITE)||
           fore[2]!=RGB(192,192,192)||fore[3]!=RGB(255,0,0)||fore[4]!=RGB(12,34,56)||back[5]!=RGB(2,4,6)||
           fore[6]!=RGB(2,4,6)||back[6]!=RGB(12,34,56)||doc.m_pCurrentLine->len!=1||doc.m_pCurrentLine->text[0]!='H'){
            std::fprintf(stderr,"Original ANSI style replay failed at split %zu\n",split);return 1;
        }
        COLORREF f,b;doc.GetStyleRGB(doc.m_pCurrentLine->styleList.GetTail(),f,b);
        if(f!=RGB(2,4,6)||b!=RGB(12,34,56)){std::fprintf(stderr,"ANSI style did not survive newline\n");return 1;}
    }
    {
        CMUSHclientDoc doc;doc.m_bCustom16isDefaultColour=true;doc.EnableDisplay();
        std::string text="\x1b[0mX\x1b[31mY";doc.FilterTelnet(&text[0],text.size());
        CStyle *style=doc.m_pCurrentLine->styleList.GetTail();COLORREF f,b;doc.GetStyleRGB(style,f,b);
        if((style->iFlags&COLOURTYPE)!=COLOUR_RGB||f!=RGB(128,0,0)||b!=doc.m_customback[15])return 1;
    }
    struct WrapCase {unsigned width;bool wrap,indent,utf8;const char *text;std::vector<std::string> lines;};
    const WrapCase wrapping[]={
        {8,true,false,false,"one two three\n",{"one two ","three"}},
        {8,true,true,false,"one two three\n",{"one two"," three"}},
        {8,false,false,false,"abcdefghij\n",{"abcdefgh","ij"}},
        {8,true,false,false,"one \x1b[31mtwo three\n",{"one two ","three"}},
        {3,false,false,true,"a\xc3\xa9\xe4\xb8\xad" "b\n",{"a\xc3\xa9\xe4\xb8\xad","b"}},
        {3,false,false,true,"a\xf0\x9f\x98\x80" "b\n",{"a\xf0\x9f\x98\x80","b"}},
    };
    for(const auto &test:wrapping){std::string text=test.text;
        for(size_t split=0;split<=text.size();++split){CMUSHclientDoc doc;
            doc.m_nWrapColumn=test.width;doc.m_wrap=test.wrap;doc.m_indent_paras=test.indent;doc.m_bUTF_8=test.utf8;doc.EnableDisplay();
            std::vector<std::string> actual;bool consistent=true;
            doc.onDisplayLine=[&](std::unique_ptr<CLine> line){
                actual.emplace_back(line->text,line->len);unsigned length=0;
                for(POSITION pos=line->styleList.GetHeadPosition();pos;)length+=line->styleList.GetNext(pos)->iLength;
                consistent=consistent&&length==unsigned(line->len)&&line->hard_return==(actual.size()==test.lines.size());
                if(test.text==wrapping[3].text&&actual.size()==2){COLORREF f,b;doc.GetStyleRGB(line->styleList.GetHead(),f,b);consistent=consistent&&f==RGB(128,0,0);}
            };
            std::vector<char> bytes(text.begin(),text.end());doc.FilterTelnet(bytes.data(),split);doc.FilterTelnet(bytes.data()+split,bytes.size()-split);
            if(actual!=test.lines||!consistent){std::fprintf(stderr,"Original wrap replay failed: width %u at split %zu\n",test.width,split);return 1;}
        }
    }
    {
        CMUSHclientDoc doc;doc.EnableDisplay();bool deliveredBeforeNextLine=false;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){
            if(std::string(line->text,line->len)=="first")deliveredBeforeNextLine=doc.m_pCurrentLine->len==0;
        };
        std::string packet="first\npartial";doc.FilterTelnet(&packet[0],packet.size());
        if(!deliveredBeforeNextLine){std::fprintf(stderr,"Completed line was delivered after later packet text\n");return 1;}
    }
    {
        CMUSHclientDoc doc;doc.EnableDisplay();std::string complete;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){complete.append(line->text,line->len);};
        std::string packet="prompt> ";doc.FilterTelnet(&packet[0],packet.size());
        if(!complete.empty())return 1;
        doc.StartNewLine(true,0);doc.DispatchDisplayLines();
        if(complete!="prompt> "||doc.m_pCurrentLine->len){std::fprintf(stderr,"Pending line boundary failed\n");return 1;}
    }
    {
        CMUSHclientDoc doc;doc.EnableDisplay();
        char mud[]="\x1b[31mred MUD text";doc.FilterTelnet(mud,sizeof(mud)-1);
        const unsigned short savedFlags=doc.m_iFlags;
        const COLORREF savedForeground=doc.m_iForeColour,savedBackground=doc.m_iBackColour;
        doc.StartNewLine(true,COMMENT);
        doc.AddStyle(COLOUR_RGB|HILITE,RGB(0,0,255),RGB(255,255,0),0,nullptr);
        doc.AddToLine("a coloured note",COMMENT);
        doc.StartNewLine(true,0);
        if(doc.m_iFlags!=savedFlags||doc.m_iForeColour!=savedForeground||doc.m_iBackColour!=savedBackground){
            std::fprintf(stderr,"Note style leaked into saved MUD ANSI state\n");return 1;
        }
        CStyle *next=doc.m_pCurrentLine->styleList.GetTail();
        if(next->iFlags!=savedFlags||next->iForeColour!=savedForeground||next->iBackColour!=savedBackground){
            std::fprintf(stderr,"MUD line did not resume its original ANSI style\n");return 1;
        }
    }
    {
        CMUSHclientDoc doc;doc.m_bNotesInRGB=true;doc.m_iNoteStyle=HILITE;
        doc.m_iNoteColourFore=RGB(0,0,255);doc.m_iNoteColourBack=RGB(255,255,0);
        doc.EnableDisplay();std::vector<std::unique_ptr<CLine>> output;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.push_back(std::move(line));};
        doc.Tell("left");doc.Tell("right");
        if(!output.empty()||std::string(doc.m_pCurrentLine->text,doc.m_pCurrentLine->len)!="leftright")return 1;
        doc.Note("done");
        if(output.size()!=1||std::string(output[0]->text,output[0]->len)!="leftrightdone"||output[0]->flags!=COMMENT)return 1;
        CStyle *style=output[0]->styleList.GetHead();
        COLORREF fore,back;doc.GetStyleRGB(style,fore,back);
        if(fore!=RGB(0,0,255)||back!=RGB(255,255,0)||!(style->iFlags&HILITE)||doc.m_iNoteStyle!=NORMAL)return 1;
        if(doc.m_pCurrentLine->len||doc.m_pCurrentLine->flags)return 1;
        doc.Note("already\r\n");if(output.size()!=2)return 1;
        char partial[]="\x1b[3";doc.FilterTelnet(partial,sizeof(partial)-1);
        int phase=doc.m_phase;doc.Note("during ANSI");if(doc.m_phase!=phase)return 1;
        char rest[]="1mred\n";doc.FilterTelnet(rest,sizeof(rest)-1);
        if(std::string(output.back()->text,output.back()->len)!="red"||output.back()->flags)return 1;
        style=output.back()->styleList.GetHead();
        if((style->iFlags&COLOURTYPE)!=COLOUR_ANSI||style->iForeColour!=RED)return 1;
    }
    {
        CMUSHclientDoc doc;doc.Note("deferred");
        if(doc.m_OutstandingLines.size()!=1||doc.m_OutstandingLines[0].m_sText!="deferred\r\n")return 1;
        std::vector<std::unique_ptr<CLine>> output;
        doc.onDisplayLine=[&](std::unique_ptr<CLine> line){output.push_back(std::move(line));};
        doc.EnableDisplay();
        if(!doc.m_OutstandingLines.empty()||output.size()!=1||std::string(output[0]->text,output[0]->len)!="deferred")return 1;
        char partial[]="partial MUD line";doc.FilterTelnet(partial,sizeof(partial)-1);
        doc.m_bNotesNotWantedNow=true;doc.Note("queued callback note");
        if(doc.m_OutstandingLines.size()!=1||std::string(doc.m_pCurrentLine->text,doc.m_pCurrentLine->len)!=partial)return 1;
        doc.m_bNotesNotWantedNow=false;char newline[]="\n";doc.FilterTelnet(newline,1);doc.OutputOutstandingLines();
        if(!doc.m_OutstandingLines.empty()||output.size()!=3||std::string(output[1]->text,output[1]->len)!=partial||
           std::string(output[2]->text,output[2]->len)!="queued callback note")return 1;
    }
    {
        CMUSHclientDoc doc;
        doc.m_zCompress.zalloc=countedAlloc;
        doc.m_zCompress.zfree=countedFree;
        if(inflateInit(&doc.m_zCompress)!=Z_OK)return 1;
        doc.m_bCompressInitOK=true;
    }
    std::puts("Original MUSHclient Telnet/ANSI/wrapping regression passed");
    if(zAllocations!=zFrees) {
        std::fprintf(stderr,"Telnet document leaked zlib allocations: %u allocated, %u freed\n",zAllocations,zFrees);
        return 1;
    }

}
