// port/wx/doc_stubs.cpp — bodies for the CMUSHclientDoc methods that
// upstream telnet_phases.cpp calls but doesn't define, plus the
// ON_PLUGIN_* string constants telnet_phases.cpp references and the
// port-side helper functions stdafx.h forward-declares.
//
// The stubs default to "no-op" for anything plugin-related (we have no
// plugins yet) and to the smallest-correct write for things that
// actually go on the wire (SendPacket, SendWindowSizes). MXP_* set
// the relevant CMUSHclientDoc fields so future linkage of the MXP
// renderer sees consistent state, but they don't render anything.
//
#include "stdafx.h"
#include "doc.h"        // resolves to port/wx/doc.h via curdir lookup

#include <cstdarg>
#include <cstring>
#include <cstdio>


// ───────────────────────────────────────────────────────────────────────
// Plugin callback name constants. telnet_phases.cpp references these by
// name only — we don't dispatch anything off them yet.
// ───────────────────────────────────────────────────────────────────────

const std::string ON_PLUGIN_IAC_GA              ("OnPluginIacGa");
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
    // Decline MCCP for now — the wx-shell's read path doesn't run a
    // zlib inflate pump, so accepting MCCP would mean handing
    // compressed bytes to AnsiParser as garbage. MUSHclient's
    // worldsock.cpp owns the inflate loop; we wire that in when
    // worldsock lands. Until then, m_bDisableCompression makes
    // Phase_WILL reply DONT COMPRESS / DONT COMPRESS2.
    m_bDisableCompression = true;
}

std::size_t CMUSHclientDoc::FilterTelnet(char *data, std::size_t size) {
    std::size_t written = 0;
    for (std::size_t i = 0; i < size; ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        switch (m_phase) {
            case NONE:
                if (c == IAC) {
                    m_phase = HAVE_IAC;
                    continue;
                }
                break;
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
    }
    return written;
}

// ───────────────────────────────────────────────────────────────────────
// Wire-emitting methods. SendPacket writes raw bytes to the wxSocket;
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
// Plugin callback hooks — stubs. Returning false means "no plugin
// claimed/handled this", which is the correct semantic for a
// no-plugins build.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::SendToAllPluginCallbacks(const std::string & /*sName*/) {
}

bool CMUSHclientDoc::SendToAllPluginCallbacks(const std::string & /*sName*/,
                                              const char * /*sText*/,
                                              const bool /*bStopOnFalse*/) {
    return false;
}

bool CMUSHclientDoc::SendToAllPluginCallbacks(const std::string & /*sName*/,
                                              const long /*arg1*/,
                                              const std::string /*sText*/,
                                              const bool /*bStopOnTrue*/,
                                              const bool /*bStopOnFalse*/) {
    return false;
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
// ANSI interpretation — stubbed. The wx-shell's AnsiParser owns
// rendering for now; these stubs just keep the call sites linkable.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::InterpretANSIcode(const int /*iCode*/) {
}

void CMUSHclientDoc::Interpret256ANSIcode(const int /*iCode*/) {
}

// ───────────────────────────────────────────────────────────────────────
// AddToLine — telnet_phases.cpp's UTF-8 paths emit through this. We
// don't have a CPaneLine to append to; just no-op so UTF-8 sequences
// drop out without breaking the link.
// ───────────────────────────────────────────────────────────────────────

void CMUSHclientDoc::AddToLine(LPCTSTR /*lpszText*/, const int /*flags*/) {
}

// ───────────────────────────────────────────────────────────────────────
// Disconnect signal. main.cpp registers itself via SetMainFrame; we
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

// PCRE internal UTF-8 validator. telnet_phases.cpp's Phase_UTF8 uses
// it to gate "valid sequence → AddToLine". We don't link PCRE into
// the wx-shell (no triggers yet). Stub returns 0 = "valid"; AddToLine
// is itself a no-op so this just lets the state machine clean up.
extern "C" int _pcre_valid_utf(const unsigned char * /*str*/,
                               int /*length*/,
                               int * /*erroroffset*/) {
    return 0;
}

int InitZlib(z_stream & strm) {
    std::memset(&strm, 0, sizeof strm);
    strm.zalloc = Z_NULL;
    strm.zfree  = Z_NULL;
    strm.opaque = Z_NULL;
    return inflateInit(&strm) == Z_OK ? 1 : 0;
}
