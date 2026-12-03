// port/telnet/doc.cpp — bodies for the CMUSHclientDoc methods that
// upstream telnet_phases.cpp calls but doesn't define, plus the
// ON_PLUGIN_* string constants telnet_phases.cpp references and the
// port-side helper functions stdafx.h forward-declares.
//
// Plugin callbacks cross into the native world's original dispatcher when
// attached. Wire methods use the native transport. MXP_* set
// the relevant CMUSHclientDoc fields so future linkage of the MXP
// renderer sees consistent state, but they don't render anything.
//
#include "stdafx.h"
#include "doc.h"        // resolves to port/telnet/doc.h via curdir lookup

#include <cstdarg>
#include <cstring>
#include <cstdio>


// ───────────────────────────────────────────────────────────────────────
// Plugin callback name constants. telnet_phases.cpp references these by
// their original plugins.cpp spelling.
// ───────────────────────────────────────────────────────────────────────

const std::string ON_PLUGIN_IAC_GA              ("OnPlugin_IAC_GA");
const std::string ON_PLUGIN_TELNET_REQUEST      ("OnPluginTelnetRequest");
const std::string ON_PLUGIN_TELNET_SUBNEGOTIATION("OnPluginTelnetSubnegotiation");
const std::string ON_PLUGIN_TELNET_OPTION       ("OnPluginTelnetOption");
const std::string ON_PLUGIN_BROADCAST           ("OnPluginBroadcast");

// ───────────────────────────────────────────────────────────────────────
// CMUSHclientDoc — ctor + per-byte dispatch.
// ───────────────────────────────────────────────────────────────────────

CMUSHclientDoc::CMUSHclientDoc() {
    // m_zCompress is left zeroed; InitZlib() fills it on demand.
    // Pre-set MTTS terminal name so Handle_TELOPT_TERMINAL_TYPE has
    // something to send back. "MUSHCLIENT" matches Gammon's default.
    m_strTerminalIdentification = "MUSHCLIENT";
    // Wrap-column reasonable default; SendWindowSizes overrides on
    // first NAWS exchange.
    m_nWrapColumn = 80;
    Generate256colours();
    SetDefaultAnsiColours(m_normalcolour,m_boldcolour);
    SetDefaultCustomColours(m_customtext,m_customback);
    // Decline MCCP for now — the native shell's read path doesn't run a
    // zlib inflate pump, so accepting MCCP would mean handing
    // compressed bytes to the display path as garbage. MUSHclient's
    // doc.cpp owns the inflate loop; we wire that in when
    // worldsock lands. Until then, m_bDisableCompression makes
    // Phase_WILL reply DONT COMPRESS / DONT COMPRESS2.
    m_bDisableCompression = true;
}

CMUSHclientDoc::~CMUSHclientDoc() {
    readyLines.clear();currentLine.reset();
    if(m_bCompressInitOK)inflateEnd(&m_zCompress);
    std::free(m_CompressInput);
    std::free(m_CompressOutput);
}

std::size_t CMUSHclientDoc::FilterTelnet(char *data, std::size_t size) {
    if(displayEnabled&&size){
        m_iNoteStyle=NORMAL; // Original DisplayMsg resets note style on MUD input.
        if(m_pCurrentLine->flags&NOTE_OR_COMMAND){
            if(m_pCurrentLine->len)StartNewLine(true,0);
            SetNewLineColour(0);DispatchDisplayLines();
        }
    }
    std::size_t written = 0;
    for (std::size_t i = 0; i < size; ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        switch (m_phase) {
            case NONE:
                if (c == IAC) {
                    m_phase = HAVE_IAC;
                    continue;
                }
                if(displayEnabled&&c==27){m_phase=HAVE_ESC;continue;}
                break;
            case HAVE_ESC: Phase_ESC(c);continue;
            case DOING_CODE:
            case HAVE_FOREGROUND_256_START:case HAVE_FOREGROUND_256_FINISH:
            case HAVE_BACKGROUND_256_START:case HAVE_BACKGROUND_256_FINISH:
            case HAVE_FOREGROUND_24B_FINISH:case HAVE_FOREGROUND_24BR_FINISH:
            case HAVE_FOREGROUND_24BG_FINISH:case HAVE_FOREGROUND_24BB_FINISH:
            case HAVE_BACKGROUND_24B_FINISH:case HAVE_BACKGROUND_24BR_FINISH:
            case HAVE_BACKGROUND_24BG_FINISH:case HAVE_BACKGROUND_24BB_FINISH:
                Phase_ANSI(c);continue;
            case HAVE_IAC:
                // doc.cpp treats doubled IAC as one literal byte. Phase_IAC
                // can also return a newline for GA or EOR.
                if (c == IAC) {
                    m_phase = NONE;
                } else {
                    Phase_IAC(c);
                    if (!c) continue;
                }
                break;
            case HAVE_WILL: Phase_WILL(c); continue;
            case HAVE_WONT: Phase_WONT(c); continue;
            case HAVE_DO: Phase_DO(c); continue;
            case HAVE_DONT: Phase_DONT(c); continue;
            case HAVE_SB: Phase_SB(c); continue;
            case HAVE_SUBNEGOTIATION: Phase_SUBNEGOTIATION(c); continue;
            case HAVE_SUBNEGOTIATION_IAC: Phase_SUBNEGOTIATION_IAC(c); continue;
            case HAVE_COMPRESS: Phase_COMPRESS(c); continue;
            case HAVE_COMPRESS_WILL: Phase_COMPRESS_WILL(c); continue;
        }
        m_cLastChar = static_cast<char>(c);
        data[written++] = m_cLastChar;
        if(displayEnabled){DisplayByte(c);DispatchDisplayLines();}
    }
    DispatchDisplayLines();
    return written;
}

// ───────────────────────────────────────────────────────────────────────
// Wire-emitting methods. SendPacket writes raw bytes to the native socket;
// SendWindowSizes builds an IAC SB NAWS … IAC SE frame.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::SendPacket(const unsigned char * lpBuf, const int nBufLen) {
    SendPacket(reinterpret_cast<const char *>(lpBuf), nBufLen);
}

void CMUSHclientDoc::SendWindowSizes(const int iNewWidth) {
    // RFC 1073: IAC SB NAWS WIDTH-HI WIDTH-LO HEIGHT-HI HEIGHT-LO IAC SE.
    // Height is unknown to telnet_phases (it only passes width); fix at
    // a sensible default so the server gets a complete frame. Real impl
    // when the doc gets a real OutputView is iNewHeight from there.
    const int height = 24;
    unsigned char frame[9] = {
        IAC, SB, TELOPT_NAWS,
        static_cast<unsigned char>((iNewWidth >> 8) & 0xFF),
        static_cast<unsigned char>(iNewWidth        & 0xFF),
        static_cast<unsigned char>((height   >> 8)  & 0xFF),
        static_cast<unsigned char>(height           & 0xFF),
        IAC, SE,
    };
    SendPacket(frame, sizeof frame);
}

// ───────────────────────────────────────────────────────────────────────
// Native plugin hooks. Default results match the original dispatcher:
// absent veto handlers allow an action; absent request handlers do not claim it.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::SendToAllPluginCallbacks(const std::string &name) {
    if(onPluginNotify)onPluginNotify(name);
}

bool CMUSHclientDoc::SendToAllPluginCallbacks(const std::string &name,
                                              const char *text,
                                              const bool stopOnFalse) {
    return onPluginText?onPluginText(name,text,stopOnFalse):true;
}

bool CMUSHclientDoc::SendToAllPluginCallbacks(const std::string &name,
                                              const long argument,
                                              const std::string text,
                                              const bool stopOnTrue,
                                              const bool stopOnFalse) {
    return onPluginNumberText?onPluginNumberText(name,argument,text,stopOnTrue,stopOnFalse):!stopOnTrue;
}

// ───────────────────────────────────────────────────────────────────────
// MXP — set state but don't render. mushview port will replace these.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::MXP_Off(const bool /*bCompletely*/) {
    m_bMXP = false;
}

void CMUSHclientDoc::MXP_On(const bool /*bPueblo*/, const bool /*bManual*/) {
    m_bMXP = true;
}

void CMUSHclientDoc::MXP_mode_change(int /*iNewMode*/) {
    // No-op — MXP modes drive line-class parsing in mushview, which
    // isn't ported yet.
}

// ───────────────────────────────────────────────────────────────────────
// Display storage boundary. ANSI semantics, styles, palettes and line ownership
// and text accumulation are upstream. Line allocation/notifications are native.
void CMUSHclientDoc::EnableDisplay() {
    displayEnabled=true;
    m_pLinePositions=this; // Native display storage exists; original Tell tests this sentinel.
    currentLine.reset(new CLine(m_total_lines,m_nWrapColumn,m_iFlags,m_iForeColour,m_iBackColour,m_bUTF_8));
    m_pCurrentLine=currentLine.get();
    OutputOutstandingLines();
}
void CMUSHclientDoc::StartNewLine(bool hardReturn,int flags) {
    m_pCurrentLine->hard_return=hardReturn;
    // As in the original StartNewLine, use the saved MUD ANSI state below.
    // Note/echo/trigger styles belong to their line, not to that saved state.
    // AddToLine still adjusts the previous line after StartNewLine returns.
    // Keep ownership until AddToLine has finished processing the current byte.
    readyLines.push_back(std::move(currentLine));
    ++m_total_lines;
    currentLine.reset(new CLine(m_total_lines,m_nWrapColumn,m_iFlags,m_iForeColour,m_iBackColour,m_bUTF_8));
    m_pCurrentLine=currentLine.get();m_pCurrentLine->flags=flags;
}
void CMUSHclientDoc::DispatchDisplayLines(){
    // The original AddToLine has finished moving styles before this notification.
    // Deliver now, before consuming any later line from the same packet.
    std::vector<std::unique_ptr<CLine>> ready;ready.swap(readyLines);
    if(onDisplayLine)for(auto &line:ready)onDisplayLine(std::move(line));
}
void CMUSHclientDoc::DisplayByte(unsigned char c) {
    if(m_pCurrentLine->flags&NOTE_OR_COMMAND){
        if(m_pCurrentLine->len){StartNewLine(true,0);DispatchDisplayLines();}
        SetNewLineColour(0);
    }
    if(c=='\r')return;
    if(c=='\n'){StartNewLine(true,0);return;}
    char text[]={static_cast<char>(c),0};AddToLine(text,0);
}

// Native display service for original Note/Tell. The saved ANSI state and
// AddToLine/wrapping remain original; notes do not enter Telnet/MXP phases.
void CMUSHclientDoc::DisplayMsg(LPCTSTR lpszText,int size,int flags) {
    if(!displayEnabled)return;
    if(!(flags&NOTE_OR_COMMAND))throw std::runtime_error("MUD input must use FilterTelnet");
    CString strOriginalText;
#include "note_message_prefix.inc"
    DispatchDisplayLines();
    int i,spaces;
    for(int index=0;index<size;++index){
        unsigned char c=static_cast<unsigned char>(lpszText[index]);
        switch(c){
        case '\n':
            m_iNoteStyle=NORMAL;
            StartNewLine(true,flags);SetNewLineColour(flags);break;
        case '\r':case 27:break;
        case '\a':if(onBell)onBell();break;
#include "note_tab.inc"
        default:{char one[]={static_cast<char>(c),0};AddToLine(one,flags);break;}
        }
        DispatchDisplayLines();
    }
    if(onDisplayChanged)onDisplayChanged();
}

// ───────────────────────────────────────────────────────────────────────
// Disconnect signal. main.cpp registers itself via SetDisconnectCb; we
// route through that.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::OnConnectionDisconnect() {
    if (m_pOnDisconnect) m_pOnDisconnect(m_pOnDisconnectUserdata);
}

// ───────────────────────────────────────────────────────────────────────
// Port-side helpers that stdafx.h forward-declares. Real impls in
// upstream Utilities.cpp / xml_serialize.cpp; for now provide just
// enough to satisfy the link.
// ───────────────────────────────────────────────────────────────────────

CString TFormat(const char * fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char buf[1024];
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return CString(buf);
}

CString Translate(LPCTSTR english) {
    return CString(english);
}

void StringToVector(const std::string s,
                    std::vector<std::string> & v,
                    const std::string delim,
                    const bool /*trim_spaces*/) {
    v.clear();
    if (delim.empty()) { v.push_back(s); return; }
    std::size_t pos = 0;
    while (pos <= s.size()) {
        const std::size_t hit = s.find(delim, pos);
        if (hit == std::string::npos) { v.push_back(s.substr(pos)); break; }
        v.push_back(s.substr(pos, hit - pos));
        pos = hit + delim.size();
    }
}

int InitZlib(z_stream & strm) {
    std::memset(&strm, 0, sizeof strm);
    strm.zalloc = Z_NULL;
    strm.zfree  = Z_NULL;
    strm.opaque = Z_NULL;
    return inflateInit(&strm) == Z_OK ? 1 : 0;
}
