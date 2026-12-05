// port/telnet/doc.h — minimal CMUSHclientDoc shim for the SPARC Solaris 7 port.
//
// Upstream telnet_phases.cpp `#include "doc.h"`. The repo-root doc.h is
// 2985 lines and pulls in OtherTypes.h / plugins.h / worldsock.h / etc.
// Instantiating the real CMUSHclientDoc drags in by-value CTrigger /
// CAlias / CTimer / CPlugin maps, eight CFindInfo members, the doc
// constructor in unported doc_construct.cpp, and ansi.cpp's reliance on
// the CLine/CStyle/CAction document model. The native boundary imports those
// output types and their original ANSI/style methods separately.
//
// Instead, build-shell.sh stages telnet_phases.cpp into a build dir
// alongside THIS file. GCC's `#include "doc.h"` quoted-form lookup
// checks the source file's directory first, so the staged copy of
// telnet_phases.cpp finds this shim before the repo-root doc.h.
//
// What this shim provides:
//  • The enums telnet_phases.cpp's switch statements need (m_phase
//    states, TELNET command bytes, TELOPT_*, eMXP_*, eUseMXP).
//  • `class CMUSHclientDoc` with ONLY the fields telnet_phases.cpp
//    touches, plus declarations of the methods it defines (Phase_*,
//    Handle_*, Send_IAC_*) and the methods it calls externally
//    (SendPacket, SendToAllPluginCallbacks, MXP_*, InterpretANSIcode/
//    256, OnConnectionDisconnect, SendWindowSizes). External-call
//    bodies live in doc.cpp.
//  • Callbacks the native shell uses for wire and output services.
//
// FilterTelnet can feed the original ANSI engine and transfer completed CLine
// ownership to the native display sink. Its text return remains for protocol tests.

#ifndef MUSHCLIENT_PORT_TELNET_DOC_H
#define MUSHCLIENT_PORT_TELNET_DOC_H

#pragma once

#include <string>
#include <map>
#include <zlib.h>
#include <functional>
#include "../display/display_boundary.h"
#include "output_pane.h"

// stdafx.h is force-included by the build, so CString / CFont / Bytef /
// LPCTSTR / etc. are already in scope. Don't re-include it here.



// ───────────────────────────────────────────────────────────────────────
// m_phase values. Verbatim from doc.h:124+ — telnet_phases.cpp has
// switch-and-assign statements against these names. The exact integer
// values don't matter as long as we keep them in the same enum.
// ───────────────────────────────────────────────────────────────────────
enum {
    NONE,
    HAVE_ESC,
    DOING_CODE,
    HAVE_IAC,
    HAVE_WILL,
    HAVE_WONT,
    HAVE_DO,
    HAVE_DONT,
    HAVE_SB,
    HAVE_SUBNEGOTIATION,
    HAVE_SUBNEGOTIATION_IAC,
    HAVE_COMPRESS,
    HAVE_COMPRESS_WILL,
    HAVE_FOREGROUND_256_START,
    HAVE_FOREGROUND_256_FINISH,
    HAVE_BACKGROUND_256_START,
    HAVE_BACKGROUND_256_FINISH,
    HAVE_FOREGROUND_24B_FINISH,
    HAVE_FOREGROUND_24BR_FINISH,
    HAVE_FOREGROUND_24BG_FINISH,
    HAVE_FOREGROUND_24BB_FINISH,
    HAVE_BACKGROUND_24B_FINISH,
    HAVE_BACKGROUND_24BR_FINISH,
    HAVE_BACKGROUND_24BG_FINISH,
    HAVE_BACKGROUND_24BB_FINISH,
    HAVE_UTF8_CHARACTER,
    HAVE_MXP_ELEMENT,
    HAVE_MXP_COMMENT,
    HAVE_MXP_QUOTE,
    HAVE_MXP_ENTITY,
    HAVE_MXP_ROOM_NAME,
    HAVE_MXP_ROOM_DESCRIPTION,
    HAVE_MXP_ROOM_EXITS,
    HAVE_MXP_WELCOME,
};

// TELNET command bytes (RFC 854 + extensions). Matches doc.h:174+.
enum {
    WILL_END_OF_RECORD = 0x19,
    EOR                = 0xEF,
    SE                 = 0xF0,
    NOP                = 0xF1,
    DATA_MARK          = 0xF2,
    BREAK              = 0xF3,
    INTERRUPT_PROCESS  = 0xF4,
    ABORT_OUTPUT       = 0xF5,
    ARE_YOU_THERE      = 0xF6,
    ERASE_CHARACTER    = 0xF7,
    ERASE_LINE         = 0xF8,
    GO_AHEAD           = 0xF9,
    SB                 = 0xFA,
    WILL               = 0xFB,
    WONT               = 0xFC,
    DO                 = 0xFD,
    DONT               = 0xFE,
    IAC                = 0xFF,
};

// MXP modes (doc.h:395+).
enum {
    eMXP_open           = 0,
    eMXP_secure         = 1,
    eMXP_locked         = 2,
    eMXP_reset          = 3,
    eMXP_secure_once    = 4,
    eMXP_perm_open      = 5,
    eMXP_perm_secure    = 6,
    eMXP_perm_locked    = 7,
    eMXP_room_name      = 10,
    eMXP_room_description = 11,
    eMXP_room_exits     = 12,
    eMXP_welcome        = 19,
};

// MXP use-mode (doc.h:417+, drives m_iUseMXP).
enum {
    eOnCommandMXP,    // turn on after IAC SB MXP IAC SE
    eQueryMXP,
    eUseMXP,
    eNoMXP,
};

// MCCP per-packet input-buffer size; matches doc.h's #define.
#define COMPRESS_BUFFER_LENGTH 10000

// TELNET option codes (doc.h:254+). Only the ones telnet_phases.cpp
// references; rest live in doc.h proper.
#define TELOPT_ECHO           1
#define SGA                   3   // suppress go-ahead (doc.h calls this SGA)
#define TELOPT_SUPPRESS_GA    3
#define TELOPT_TERMINAL_TYPE  24
#define TELOPT_NAWS           31
#define TELOPT_CHARSET        42
#define TELOPT_COMPRESS       85
#define TELOPT_COMPRESS2      86
#define TELOPT_MSP            90
#define TELOPT_MXP            91
#define TELOPT_ZMP            93
#define TELOPT_MUD_SPECIFIC   102
#define TELOPT_ATCP           200

// Plugin-callback name constants. Definitions in doc.cpp.
extern const std::string ON_PLUGIN_IAC_GA;
extern const std::string ON_PLUGIN_TELNET_REQUEST;
extern const std::string ON_PLUGIN_TELNET_SUBNEGOTIATION;
extern const std::string ON_PLUGIN_TELNET_OPTION;
extern const std::string ON_PLUGIN_BROADCAST;

// ───────────────────────────────────────────────────────────────────────
// CMUSHclientDoc — minimal field set for telnet_phases.cpp wiring.
// Field names + types match upstream doc.h verbatim so the .cpp file
// compiles unchanged. No inheritance from CDocument; no by-value MFC
// members — anything that would expand the link surface is dropped.
// ───────────────────────────────────────────────────────────────────────

class CMUSHclientDoc {
public:
    CMUSHclientDoc();
    ~CMUSHclientDoc();
    CMUSHclientDoc(const CMUSHclientDoc &)=delete;
    CMUSHclientDoc &operator=(const CMUSHclientDoc &)=delete;

    // Native-shell injection points. main.cpp calls these once after the
    // socket is connected so SendPacket / SendWindowSizes have a sink.
    // m_pOnDisconnect is invoked from OnConnectionDisconnect (e.g.
    // when MCCP init fails); main.cpp registers a closure that calls
    // its own disconnect path.

    typedef void (*DisconnectCb)(void * userdata);
    void SetDisconnectCb(DisconnectCb cb, void * ud) {
        m_pOnDisconnect = cb;
        m_pOnDisconnectUserdata = ud;
    }

    typedef void (*WireWriter)(void *,const char *,int);
    void SetWireWriter(WireWriter writer,void *context) {m_pWireWriter=writer;m_pWireContext=context;}
    WireWriter m_pWireWriter=nullptr;
    void *m_pWireContext=nullptr;

    // Strip Telnet commands in place. Keep protocol state across socket reads.
    std::size_t FilterTelnet(char *data, std::size_t size);
    void Receive(const char *,std::size_t);
    void ReceivePacket(char *,int);
    std::function<void(const char *,int)> onRawLog,onPacketDebug;
    void FilterReceivedPacket(char *data,int size){
        if(onPacketDebug)onPacketDebug(data,size);
        FilterTelnet(data,size);
    }

    // Optional native display sink; ANSI interpretation uses the original engine.
    void EnableDisplay();
    void ClearOutput();
    void ResetOutputTail(long removed,std::unique_ptr<CLine> reopened);
    void OutputOutstandingLines();
    void Hyperlink_Helper(LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,BOOL,BOOL);
    void DisplayByte(unsigned char c);
    void DisplayProtocolByte(unsigned char c);
    void DetectPuebloAnnouncement(const CLine &line);
    std::function<bool()> puebloDetectionEnabled;
    std::function<std::string()> puebloNonce;
    std::function<void(const CString &)> onPuebloReply;
    std::string puebloMarker,puebloLine;
    void ExpandTab(int flags);
    std::function<bool()> carriageReturnClearsLine;
    long pendingReturnLine=-1;
    void DispatchDisplayLines();
    void StartNewLine(bool hardReturn,int flags);
    void StartNewLine_KeepPreviousStyle(int flags);
    std::vector<std::unique_ptr<CLine>> readyLines;
    bool m_wrap=true,m_indent_paras=false;
    std::function<void(std::unique_ptr<CLine>)> onDisplayLine;
    bool displayEnabled=false;
    void Note(LPCTSTR);
    void Tell(LPCTSTR);
    void DisplayMsg(LPCTSTR,int,int);
    void SetNewLineColour(int);
    void *m_pLinePositions=nullptr;
    bool m_bNotesNotWantedNow=false,m_bNotesInRGB=false,m_bKeepCommandsOnSameLine=false;
    unsigned short m_iNoteTextColour=4,m_iNoteStyle=0,m_echo_colour=65535;
    COLORREF m_iNoteColourFore=RGB(255,255,255),m_iNoteColourBack=RGB(0,0,0);
    std::vector<CPaneStyle> m_OutstandingLines;
    std::function<void()> onDisplayChanged,onBell;
    std::unique_ptr<CLine> currentLine;
    CLine *m_pCurrentLine=nullptr;
    CActionList m_ActionList;
    CAction *GetAction(const CString &action, const CString &hint, const CString &variable);
    void TransferActionsTo(CMUSHclientDoc &next);
    unsigned short m_iFlags=0;
    COLORREF m_iForeColour=WHITE,m_iBackColour=BLACK;
    COLORREF m_normalcolour[8]{},m_boldcolour[8]{},m_customtext[16]{},m_customback[16]{};
    bool m_bAlternativeInverse=false,m_bCustom16isDefaultColour=false;
    CStyle *AddStyle(unsigned short,COLORREF,COLORREF,int,CAction *,CLine * = nullptr);
    void RememberStyle(const CStyle *);
    void GetStyleRGB(CStyle *,COLORREF &,COLORREF &) const;

    // ─── Phase methods (defined in telnet_phases.cpp) ────────────────
    void Phase_ESC                  (const unsigned char c);
    void Phase_UTF8                 (const unsigned char c);
    void Phase_ANSI                 (const unsigned char c);
    void Phase_IAC                  (unsigned char & c);
    void Phase_WILL                 (const unsigned char c);
    void Phase_WONT                 (const unsigned char c);
    void Phase_DO                   (const unsigned char c);
    void Phase_DONT                 (const unsigned char c);
    void Phase_SB                   (const unsigned char c);
    void Phase_SUBNEGOTIATION       (const unsigned char c);
    void Phase_SUBNEGOTIATION_IAC   (const unsigned char c);
    void Phase_COMPRESS             (const unsigned char c);
    void Phase_COMPRESS_WILL        (const unsigned char c);
    void Handle_IAC_GA              ();
    bool Handle_Telnet_Request      (const int iNumber, const std::string sType);
    void Send_IAC_DO                (const unsigned char c);
    void Send_IAC_DONT              (const unsigned char c);
    void Send_IAC_WILL              (const unsigned char c);
    void Send_IAC_WONT              (const unsigned char c);
    void Handle_TELOPT_COMPRESS2    ();
    void Handle_TELOPT_MXP          ();
    void Handle_TELOPT_CHARSET      ();
    void Handle_TELOPT_MUD_SPECIFIC ();
    void Handle_TELOPT_TERMINAL_TYPE();
    void OutputBadUTF8characters    ();

    // ─── Original output and native boundary methods ─────────────
    void SendPacket                 (const char * lpBuf, const int nBufLen);
    void SendPacket                 (const unsigned char * lpBuf, const int nBufLen);
    void SendToAllPluginCallbacks   (const std::string & sName);
    std::function<void(const std::string &)> onPluginNotify;
    std::function<bool(const std::string &,const char *,bool)> onPluginText;
    std::function<bool(const std::string &,long,const std::string &,bool,bool)> onPluginNumberText;
    bool SendToAllPluginCallbacks   (const std::string & sName, const char * sText, const bool bStopOnFalse = false);
    bool SendToAllPluginCallbacks   (const std::string & sName, const long arg1, const std::string sText, const bool bStopOnTrue, const bool bStopOnFalse);
    void MXP_Off                    (const bool bCompletely = false);
    void MXP_On                     (const bool bPueblo = false, const bool bManual = false);
    void MXP_mode_change            (int iNewMode);
    void InterpretANSIcode          (const int iCode);
    void Interpret256ANSIcode       (const int iCode);
    void OnConnectionDisconnect     ();
    void SendWindowSizes            (const int iNewWidth);
    void AddToLine                  (LPCTSTR lpszText, const int flags);

    // ─── Fields telnet_phases.cpp accesses ───────────────────────────
    // Phase / parser state.
    int   m_phase                = NONE;
    int   m_code                 = 0;
    int   m_subnegotiation_type  = 0;
    std::string m_IAC_subnegotiation_data;
    long  m_total_lines          = 0;
    long  m_last_line_with_IAC_GA = 0;
    char  m_cLastChar            = 0;
    int   m_ttype_sequence       = 0;
    unsigned short m_nWrapColumn = 80;
    int nawsHeight=24;

    // UTF-8 state.
    unsigned char m_UTF8Sequence[5] = {};   // up to 4 UTF8 bytes + null
    int   m_iUTF8BytesLeft       = 0;
    bool  m_bUTF_8               = false;

    // MCCP state.
    z_stream m_zCompress{};
    Bytef *  m_CompressInput     = nullptr;
    Bytef *  m_CompressOutput    = nullptr;
    long     m_nCompressionOutputBufferSize = COMPRESS_BUFFER_LENGTH;
    // QueryPerformanceCounter in the native display boundary returns nanoseconds.
    static constexpr std::int64_t m_iCounterFrequency=1000000000;
    std::int64_t m_nTotalCompressed=0,m_nTotalUncompressed=0,m_iCompressionTimeTaken=0;
    int      m_iMCCP_type        = 0;
    bool     m_bReceiveFailed=false;
    bool     m_bCompress         = false;
    bool     m_bCompressInitOK   = false;
    bool     m_bDisableCompression = false;
    bool     m_bSupports_MCCP_2  = false;

    // Connection / negotiation flags.
    void Phase_MXP_ELEMENT(unsigned char);
    void Phase_MXP_COMMENT(unsigned char);
    void Phase_MXP_QUOTE(unsigned char);
    void Phase_MXP_ENTITY(unsigned char);
    void Phase_MXP_COLLECT_SPECIAL(unsigned char);
    #include "mxp_types.inc"
    CActiveTagList m_ActiveTagList;
    bool MXP_Open() const{return m_iMXP_mode==eMXP_open || m_iMXP_mode==eMXP_perm_open;}
    bool MXP_Secure() const{return m_iMXP_mode==eMXP_secure || m_iMXP_mode==eMXP_secure_once || m_iMXP_mode==eMXP_perm_secure;}
    void MXP_Restore_Mode(){if(m_iMXP_mode==eMXP_secure_once)m_iMXP_mode=m_iMXP_previousMode;}
    void MXP_EndTag(CString);
    void MXP_CloseOpenTags();
    void MXP_CloseAllTags();
    std::function<void(long,CLineList &)> retainedMxpLines;
    std::function<void(const CString &,const CString &)> onMxpCloseTag,onMxpVariable;
    bool m_bUnderlineHyperlinks=true,m_bUseCustomLinkColour=true;
    std::function<long()> mxpIdleSeconds;
    std::function<CString()> listMxpOptions;
    std::function<long(const CString &)> getMxpOption;
    std::function<MxpRecommendation(const CString &,const CString &)> onMxpRecommendation;
    long mxpErrors=0,mxpTags=0,mxpLastTagWarning=0;
    COLORREF m_iHyperlinkColour=RGB(0,128,255);
    void RestoreMxpStyle(const CActiveTag &);
    bool BuildArgumentList(CArgumentList &,CString);
    struct MxpArguments : CArgumentList {~MxpArguments(){DELETE_LIST((*this));}};
    struct MxpAtom {CString name;MxpArguments arguments;};
    struct MxpElement {
        bool open=false,command=false;
        int tagNumber=0;
        CString variable;
        MxpArguments attributes;
        std::vector<std::unique_ptr<MxpAtom>> atoms;
    };
    std::map<std::string,std::shared_ptr<MxpElement>> mxpElements;
    std::vector<CString> MxpElementReport(bool server) const;
    void DefineMxpElement(CString,CString);
    void ExtendMxpAttributes(CString,CString);
    void ApplyMxpAtom(const CString &,CArgumentList &,CActiveTag *);
    void OpenMxpFormat(CString,bool);
    bool m_bIgnoreMXPcolourChanges=false;
    std::function<bool(const CString &,COLORREF &)> resolveMxpColour;
    void MXP_collected_element();
    void MXP_collected_entity();
    void MXP_unterminated_element(const char *);
    CString MXP_GetEntity(CString &);
    void MXP_Entity(CString,CString);
    void MXP_error(int level,int number,const CString &message);
    std::function<bool(const CString &,const CString &,const CArgumentList &)> onMxpOpenTag;
    std::function<void(int,int,const CString &)> onMxpDiagnostic;
    std::function<void(bool)> onMxpWorldEvent;
    enum class MxpLoginResult { disabled, missing, tooLate, sent };
    std::function<MxpLoginResult(bool)> onMxpLogin;
    CMapStringToString localEntities;
    CMapStringToString *globalEntities=nullptr,*customEntities=&localEntities;
    CString m_strMXPstring;
    int m_iMXP_mode=eMXP_open,m_iMXP_defaultMode=eMXP_open,m_iMXP_previousMode=eMXP_open;
    unsigned long m_iMXPentities=0;
    char m_cMXPquoteTerminator=0;
    bool  m_bMXP                 = false;
    bool m_bPuebloActive=false,m_bSuppressNewline=false,m_bPreMode=false;
    int   m_iUseMXP              = eNoMXP;
    bool  m_bSSL_Connected       = false;
    bool  m_bConvertGAtoNewline  = false;
    bool  m_bNAWS                = false;
    bool  m_bNAWS_wanted         = false;
    bool  m_bNoEcho              = false;
    bool  m_bNoEchoOff           = false;

    // Per-option client/server state (which IAC verb we sent + got).
    bool  m_bClient_sent_IAC_DO[256]   = {};
    bool  m_bClient_sent_IAC_DONT[256] = {};
    bool  m_bClient_sent_IAC_WILL[256] = {};
    bool  m_bClient_sent_IAC_WONT[256] = {};
    bool  m_bClient_got_IAC_DO[256]    = {};
    bool  m_bClient_got_IAC_DONT[256]  = {};
    bool  m_bClient_got_IAC_WILL[256]  = {};
    bool  m_bClient_got_IAC_WONT[256]  = {};

    bool m_bInParagraph=false;
    enum {eNoList,eOrderedList,eUnorderedList};
    int m_iListMode=eNoList,m_iListCount=0;

    // IAC counters.
    long  m_nCount_IAC_DO   = 0;
    long  m_nCount_IAC_DONT = 0;
    long  m_nCount_IAC_WILL = 0;
    long  m_nCount_IAC_WONT = 0;
    long  m_nCount_IAC_SB   = 0;

    // Terminal-type response (driven by Handle_TELOPT_TERMINAL_TYPE).
    CString m_strTerminalIdentification;

    // m_font is checked for non-null in Handle_TELOPT_CHARSET. Real
    // value is a CFont* on Win32; we only ever read the pointer-truthy
    // here, so declare it as void* sized exactly the same. Keeping it
    // a real pointer means the mfc_shim CFont type doesn't matter.
    void * m_font                = nullptr;

    // ─── Native-shell injection state (NOT in upstream doc.h) ────────────

    DisconnectCb     m_pOnDisconnect           = nullptr;
    void *           m_pOnDisconnectUserdata   = nullptr;
};

// Free function declared in port/stdafx.h, defined here-or-in-stubs.
int InitZlib(z_stream & strm);

#endif  // MUSHCLIENT_PORT_TELNET_DOC_H
