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

int main() {
#if defined(__sun)
    sst_sol7_run_init_array();
#endif
    const unsigned char stream[] = {
        'A', IAC, DO, TELOPT_NAWS, IAC, SB, 201, 'x', IAC, IAC, 'y', IAC, SE,
        27, '[', '3', '1', 'm', 'B', IAC, IAC, IAC, GO_AHEAD
    };
    const unsigned char expectedReply[] = {
        IAC, WILL, TELOPT_NAWS, IAC, SB, TELOPT_NAWS, 0, 80, 0, 24, IAC, SE
    };
    for (std::size_t split = 0; split <= sizeof stream; ++split) {
        CMUSHclientDoc doc;
        doc.m_bNAWS = true;
        doc.m_bConvertGAtoNewline = true;
        reply.clear();
        char buf[sizeof stream];
        std::memcpy(buf, stream, sizeof stream);
        const auto first = doc.FilterTelnet(buf, split);
        std::string visible(buf, first);
        const auto second = doc.FilterTelnet(buf + split, sizeof stream - split);
        visible.append(buf + split, second);
        if (visible != "A\x1b[31mB\xff\n" ||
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
    {
        CMUSHclientDoc doc;
        doc.m_zCompress.zalloc=countedAlloc;
        doc.m_zCompress.zfree=countedFree;
        if(inflateInit(&doc.m_zCompress)!=Z_OK)return 1;
        doc.m_bCompressInitOK=true;
    }
    std::puts("Original MUSHclient Telnet/ANSI style regression passed");
    if(zAllocations!=zFrees) {
        std::fprintf(stderr,"Telnet document leaked zlib allocations: %u allocated, %u freed\n",zAllocations,zFrees);
        return 1;
    }

}
