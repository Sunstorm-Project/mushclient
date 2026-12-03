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
    {
        CMUSHclientDoc doc;
        doc.m_zCompress.zalloc=countedAlloc;
        doc.m_zCompress.zfree=countedFree;
        if(inflateInit(&doc.m_zCompress)!=Z_OK)return 1;
        doc.m_bCompressInitOK=true;
    }
    if(zAllocations!=zFrees) {
        std::fprintf(stderr,"Telnet document leaked zlib allocations: %u allocated, %u freed\n",zAllocations,zFrees);
        return 1;
    }

}
