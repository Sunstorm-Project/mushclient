// port/wx/main.cpp — wxWidgets/X11 shell for the SPARC Solaris 7 port
// of nickgammon/mushclient.
//
// First-principles GUI: wxApp + wxFrame split into an output pane
// (custom-drawn wxScrolledWindow) on top and an input wxTextCtrl on
// bottom, with a menubar and statusbar. No wxRichTextCtrl — the
// wxX11/wxUniversal backend has known issues with it on Solaris 7.
//
// This is the bring-up shell — it does NOT yet wire up the MUSHclient
// document/socket layer. Goal for v0.1: clickable, visible, types
// echo into the output pane locally. Once that runs on the QEMU
// framebuffer we can grow it into a real client.

#include <wx/wx.h>
#include <wx/splitter.h>
#include <wx/textctrl.h>
#include <wx/menu.h>
#include <wx/statusbr.h>
#include <wx/font.h>
#include <wx/dcclient.h>
#include <wx/scrolwin.h>
#include <wx/socket.h>
#include <wx/textdlg.h>
#include <string>

#ifdef __WXUNIVERSAL__
// Force-link wxUniversal themes. Without these, the static archive
// `libwx_x11univu-3.0.a` carries the theme classes but no theme .o
// is referenced from app code, so the linker drops them and
// wxTheme::CreateDefault() reports "no built-in themes found" (see
// the comment on WX_USE_THEME in wx/univ/theme.h: "without it, an
// over optimizing linker may discard the object module containing
// the theme implementation entirely"). On the Motif build wx uses
// native libXm widgets directly — no theme registration needed.
#include <wx/univ/theme.h>
WX_USE_THEME(win32);
WX_USE_THEME(gtk);
WX_USE_THEME(mono);
#endif

#include <cstddef>
#include <cstdlib>
#include <vector>

// Upstream MUSHclient telnet/IAC state machine. Compiled into
// port/wx/build/ at build time so its `#include "doc.h"` resolves to
// our port-side shim rather than the repo-root real doc.h. See
// port/wx/doc.h for the design rationale.
#include "doc.h"

void CMUSHclientDoc::SendPacket(const char * lpBuf, const int nBufLen) {
    if (!m_pPortSocket || nBufLen <= 0) return;
    m_pPortSocket->Write(lpBuf, static_cast<wxUint32>(nBufLen));
}


// ─────────────────────────────────────────────────────────────────────
// AnsiSpan — one stretch of text sharing a single foreground colour
// and bold attribute. Lines in the OutputPane are sequences of spans.
// We don't render background colour yet; the entire pane stays
// black-on-coloured.
// ─────────────────────────────────────────────────────────────────────

struct AnsiSpan {
    wxString text;
    wxColour fg;
    bool     bold;
};

// Standard ANSI palette, indexed by code 30-37 (foreground).
// Use full-saturation colours rather than the more subtle 0xAA
// half-strengths because the Solaris 7 framebuffer is 8-bit
// PseudoColor on TCX — wx's nearest-colormap-entry allocation
// for any non-primary RGB triple often falls back to black or
// near-black, making text invisible. Pure 0xFF / 0x00 channels
// are guaranteed to map to the static-colour entries the X11
// server installs at Xsun startup.
static wxColour AnsiPaletteColour(int idx, bool bold) {
    static const unsigned char palette[8][3] = {
        {0x00,0x00,0x00}, // 0 black
        {0xFF,0x00,0x00}, // 1 red
        {0x00,0xFF,0x00}, // 2 green
        {0xFF,0xFF,0x00}, // 3 yellow
        {0x00,0x00,0xFF}, // 4 blue
        {0xFF,0x00,0xFF}, // 5 magenta
        {0x00,0xFF,0xFF}, // 6 cyan
        {0xFF,0xFF,0xFF}, // 7 white
    };
    if (idx < 0 || idx > 7) idx = 7;
    // BLACK on a black background would be invisible. Bump to grey
    // — but on 8-bit PseudoColor, grey is risky too; use pale yellow
    // which has reliably-allocated palette entries on Xsun.
    if (idx == 0) return bold ? wxColour(0xC0, 0xC0, 0xC0)
                              : wxColour(0x80, 0x80, 0x80);
    const unsigned char * p = palette[idx];
    return wxColour(p[0], p[1], p[2]);
}

// ─────────────────────────────────────────────────────────────────────
// Decode ANSI styling after Telnet negotiation has been removed.
class AnsiParser {
public:
    enum Phase {
        P_NORMAL,
        P_ESC,
        P_CSI,
    };

    // Feed n bytes; for each completed '\n'-terminated line, call
    // emit(std::vector<AnsiSpan> &&). Carriage returns are stripped.
    template <typename Emit>
    void Feed(const char * data, std::size_t n, Emit emit) {
        for (std::size_t i = 0; i < n; ++i) {
            unsigned char c = static_cast<unsigned char>(data[i]);
            switch (m_phase) {
                case P_NORMAL:
                    if (c == 0x1B)      { Flush(); m_phase = P_ESC; }
                    else if (c == '\r') { /* swallow */ }
                    else if (c == '\n') {
                        Flush();
                        emit(std::move(m_curLine));
                        m_curLine.clear();
                    } else {
                        m_cur.append(reinterpret_cast<const char *>(&c), 1);
                    }
                    break;
                case P_ESC:
                    if (c == '[') { m_phase = P_CSI; m_csiParams.clear(); }
                    else          { m_phase = P_NORMAL; }
                    break;
                case P_CSI:
                    if ((c >= '0' && c <= '9') || c == ';') {
                        m_csiParams.append(reinterpret_cast<const char *>(&c), 1);
                    } else {
                        if (c == 'm') ApplySGR();
                        m_phase = P_NORMAL;
                    }
                    break;

            }
        }
    }

    // Snapshot the in-progress line (m_curLine + any partial m_cur)
    // for rendering as a "pending" line below the committed output.
    // Used so MUD prompts and banner-without-trailing-newline are
    // visible immediately, not held until the next \n.
    std::vector<AnsiSpan> Pending() const {
        std::vector<AnsiSpan> out = m_curLine;
        if (!m_cur.empty()) {
            AnsiSpan span;
            span.text = wxString::FromUTF8(m_cur.c_str(), m_cur.size());
            span.fg   = AnsiPaletteColour(m_fgIndex, m_bold);
            span.bold = m_bold;
            out.push_back(std::move(span));
        }
        return out;
    }

private:
    void Flush() {
        if (m_cur.empty()) return;
        AnsiSpan span;
        span.text = wxString::FromUTF8(m_cur.c_str(), m_cur.size());
        span.fg   = AnsiPaletteColour(m_fgIndex, m_bold);
        span.bold = m_bold;
        m_curLine.push_back(std::move(span));
        m_cur.clear();
    }

    void ApplySGR() {
        std::vector<int> codes;
        std::string token;
        for (char c : m_csiParams) {
            if (c == ';') {
                if (!token.empty()) codes.push_back(std::atoi(token.c_str()));
                token.clear();
            } else {
                token += c;
            }
        }
        if (!token.empty()) codes.push_back(std::atoi(token.c_str()));
        if (codes.empty())  codes.push_back(0);   // ESC[m == ESC[0m

        for (int code : codes) {
            if      (code == 0)                  { m_bold = false; m_fgIndex = 7; }
            else if (code == 1)                  { m_bold = true; }
            else if (code == 22)                 { m_bold = false; }
            else if (code >= 30 && code <= 37)   { m_fgIndex = code - 30; }
            else if (code == 39)                 { m_fgIndex = 7; }
            // background (40-47, 49) ignored for v0.3 — we draw on
            // a fixed-black pane for now
        }
    }

    Phase                  m_phase{P_NORMAL};
    std::string            m_csiParams;
    std::string            m_cur;
    std::vector<AnsiSpan>  m_curLine;
    bool                   m_bold{false};
    int                    m_fgIndex{7};   // default = white
};

// ─────────────────────────────────────────────────────────────────────
// PaintArea — owned by OutputPane. Renders styled-text rows from the
// pane's m_lines vector, starting at index m_topLine. Painting is
// double-buffered through a backing wxBitmap to avoid the two-pass
// erase+paint flicker that wxMotif's default pipe produces. The
// scrollback is owned by OutputPane so the parent can drive a child
// wxScrollBar; PaintArea just renders what it's told to.
//
// Why ditch wxScrolledWindow: on wxMotif Sol 7 its scroll position
// tracking is unreliable when SetVirtualSize is called dynamically,
// the bars don't render even with ShowScrollbars(wxSHOW_SB_ALWAYS),
// and Scroll() triggers full-pane invalidation rather than incremental
// XCopyArea on this version. A plain wxWindow + manual wxScrollBar
// gives us deterministic behaviour.
// ─────────────────────────────────────────────────────────────────────

class OutputPane;

class PaintArea : public wxWindow {
public:
    PaintArea(OutputPane * parent);
    void RequestRepaint();

private:
    void OnPaint(wxPaintEvent &);
    void OnSize(wxSizeEvent &);
    void OnEraseBg(wxEraseEvent &) {}   // suppress wx default grey-paint

    OutputPane * m_pane;
    wxBitmap     m_backing;
};

class OutputPane : public wxPanel {
public:
    OutputPane(wxWindow * parent)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(100, 100),
                  wxBORDER_SUNKEN | wxNO_FULL_REPAINT_ON_RESIZE)
    {
        SetBackgroundColour(*wxBLACK);

        // CDE dtterm-flavour terminal font; same recipe as the prior
        // wxScrolledWindow-based OutputPane.
        m_font = wxFont(12, wxFONTFAMILY_TELETYPE,
                        wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL,
                        false, wxEmptyString);
        m_fontBold = m_font; m_fontBold.SetWeight(wxFONTWEIGHT_BOLD);

        // Manual layout: paint area on the left/centre, scrollbar on
        // the right. wxBoxSizer keeps them packed correctly across
        // resizes. The scrollbar gets its events bound to OnScroll.
        m_paint = new PaintArea(this);
        m_vbar  = new wxScrollBar(this, wxID_ANY,
                                  wxDefaultPosition, wxDefaultSize,
                                  wxSB_VERTICAL);
        wxBoxSizer * row = new wxBoxSizer(wxHORIZONTAL);
        row->Add(m_paint, 1, wxEXPAND);
        row->Add(m_vbar,  0, wxEXPAND);
        SetSizer(row);

        m_vbar->Bind(wxEVT_SCROLL_THUMBTRACK,    &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_THUMBRELEASE,  &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_LINEUP,        &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_LINEDOWN,      &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_PAGEUP,        &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_PAGEDOWN,      &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_TOP,           &OutputPane::OnScroll, this);
        m_vbar->Bind(wxEVT_SCROLL_BOTTOM,        &OutputPane::OnScroll, this);

        Bind(wxEVT_MOUSEWHEEL, &OutputPane::OnWheel, this);

        UpdateScrollbar();
    }

    // Append APIs — same names as the prior placeholder so MainFrame
    // doesn't need changes.
    void AppendLine(const wxString & s) {
        AnsiSpan span;
        span.text = s;
        span.fg   = wxColour(192, 192, 192);
        span.bold = false;
        m_lines.push_back({span});
        if (!m_inBatch) OnContentChanged();
    }

    void AppendStyledLine(std::vector<AnsiSpan> && spans) {
        m_lines.push_back(std::move(spans));
        if (!m_inBatch) OnContentChanged();
    }

    void BatchBegin() { m_inBatch = true; }
    void BatchEnd()   { m_inBatch = false; OnContentChanged(); }

    void SetPendingLine(std::vector<AnsiSpan> spans) {
        if (PendingEqual(m_pending, spans)) return;
        m_pending = std::move(spans);
        m_paint->RequestRepaint();
    }

    // Accessors used by PaintArea::OnPaint.
    const std::vector<std::vector<AnsiSpan> > & Lines()    const { return m_lines; }
    const std::vector<AnsiSpan>               & Pending()  const { return m_pending; }
    int  TopLine() const { return m_topLine; }
    int  CellW()   const { return m_cellW; }
    int  CellH()   const { return m_cellH; }
    const wxFont & Font(bool bold) const { return bold ? m_fontBold : m_font; }

private:
    static bool PendingEqual(const std::vector<AnsiSpan> & a,
                             const std::vector<AnsiSpan> & b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i].text != b[i].text) return false;
            if (a[i].bold != b[i].bold) return false;
            if (a[i].fg   != b[i].fg)   return false;
        }
        return true;
    }

    void OnContentChanged() {
        constexpr std::size_t kMaxLines = 5000;
        if (m_lines.size() > kMaxLines) {
            const std::size_t drop = m_lines.size() - kMaxLines;
            m_lines.erase(m_lines.begin(), m_lines.begin() + drop);
            // Keep view aligned to the same VISIBLE lines after trim.
            m_topLine = std::max(0, m_topLine - static_cast<int>(drop));
        }
        // Was the user pinned at bottom before this batch arrived?
        const int total = static_cast<int>(m_lines.size());
        const int visibleRows = VisibleRows();
        // m_topLine is the index of the row drawn at the top of the
        // viewport. "At bottom" means topLine + visibleRows ~ prior
        // total. Approximate: if topLine >= prevBottom-1, follow.
        const bool userAtBottom = (m_topLine + visibleRows) >= total - /*just-added=*/0;
        if (userAtBottom || m_topLine == 0 /* first content fits */) {
            m_topLine = std::max(0, total - visibleRows);
        }
        UpdateScrollbar();
        m_paint->RequestRepaint();
    }

    int VisibleRows() const {
        const int h = m_paint->GetClientSize().GetHeight();
        return std::max(1, h / m_cellH);
    }

    void UpdateScrollbar() {
        const int total = static_cast<int>(m_lines.size());
        const int page  = VisibleRows();
        // wxScrollBar params: pos, thumbSize, range, pageSize.
        // range covers all lines; thumb size = page; pos = m_topLine.
        m_vbar->SetScrollbar(m_topLine, page,
                             std::max(total, page), page,
                             /*refresh=*/true);
    }

    void OnScroll(wxScrollEvent & ev) {
        m_topLine = ev.GetPosition();
        ClampTopLine();
        m_paint->RequestRepaint();
    }

    void OnWheel(wxMouseEvent & ev) {
        const int linesPerNotch = 3;
        const int delta = ev.GetWheelRotation() / ev.GetWheelDelta();
        m_topLine -= delta * linesPerNotch;
        ClampTopLine();
        UpdateScrollbar();
        m_paint->RequestRepaint();
    }

    void ClampTopLine() {
        const int maxTop = std::max(0, static_cast<int>(m_lines.size()) - VisibleRows());
        if (m_topLine < 0)      m_topLine = 0;
        if (m_topLine > maxTop) m_topLine = maxTop;
    }

    std::vector<std::vector<AnsiSpan> > m_lines;
    std::vector<AnsiSpan>               m_pending;
    int          m_topLine{0};
    PaintArea *  m_paint{nullptr};
    wxScrollBar* m_vbar {nullptr};
    wxFont       m_font;
    wxFont       m_fontBold;
    int          m_cellW{8};
    int          m_cellH{14};
    bool         m_inBatch{false};

    friend class PaintArea;
};

PaintArea::PaintArea(OutputPane * parent)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, wxSize(100, 100),
               wxNO_FULL_REPAINT_ON_RESIZE)
    , m_pane(parent)
{
    SetBackgroundColour(*wxBLACK);
    Bind(wxEVT_PAINT,             &PaintArea::OnPaint,   this);
    Bind(wxEVT_SIZE,              &PaintArea::OnSize,    this);
    Bind(wxEVT_ERASE_BACKGROUND,  &PaintArea::OnEraseBg, this);
}

void PaintArea::RequestRepaint() {
    Refresh(false);
}

void PaintArea::OnSize(wxSizeEvent & ev) {
    ev.Skip();
    // Discard cached backing — it'll be recreated at the new size on
    // the next paint.
    m_backing = wxBitmap{};
    m_pane->UpdateScrollbar();
    Refresh(false);
}

void PaintArea::OnPaint(wxPaintEvent &) {
    const wxSize sz = GetClientSize();
    if (sz.GetWidth() <= 0 || sz.GetHeight() <= 0) {
        wxPaintDC dc(this);   // still consume the event
        return;
    }

    // Direct paint to wxPaintDC. Paints in this order: black fill of
    // the entire client area, then text on top. This is ONE paint
    // pass — no separate EraseBackground (suppressed by OnEraseBg) —
    // so the user sees one composite rather than erase-then-text.
    //
    // Earlier attempt used a backing wxBitmap with wxMemoryDC + Blit,
    // but wxBitmap creation on wxMotif's 8-bit PseudoColor TCX visual
    // returned an unallocated bitmap; DrawBitmap then painted nothing
    // and the panel's default grey bg leaked through.
    wxPaintDC dc(this);
    dc.SetBackground(wxBrush(*wxBLACK));
    dc.Clear();
    dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);

    const auto & lines    = m_pane->Lines();
    const auto & pending  = m_pane->Pending();
    const int    topLine  = m_pane->TopLine();
    const int    cellH    = m_pane->CellH();
    const int    visRows  = std::max(1, sz.GetHeight() / cellH);
    const int    total    = static_cast<int>(lines.size());

    const int firstLine = std::max(0, topLine);
    const int lastLine  = std::min(total, topLine + visRows);

    auto drawSpans = [&](int y, const std::vector<AnsiSpan> & spans) {
        int x = 0;
        for (const AnsiSpan & span : spans) {
            dc.SetFont(m_pane->Font(span.bold));
            dc.SetTextForeground(span.fg);
            dc.DrawText(span.text, x, y);
            int w, h;
            dc.GetTextExtent(span.text, &w, &h);
            x += w;
        }
    };

    for (int i = firstLine; i < lastLine; ++i) {
        drawSpans((i - topLine) * cellH, lines[static_cast<std::size_t>(i)]);
    }
    if (!pending.empty()) {
        const int pendIdx = total;
        if (pendIdx >= topLine && pendIdx < topLine + visRows) {
            drawSpans((pendIdx - topLine) * cellH, pending);
        }
    }
}


// ─────────────────────────────────────────────────────────────────────
// Frame — top-level window. Splitter divides output (top) from input
// (bottom). Menubar + status bar.
// ─────────────────────────────────────────────────────────────────────

enum {
    ID_File_Quit = wxID_EXIT,
    ID_Help_About = wxID_ABOUT,
    ID_Input_Send = wxID_HIGHEST + 1,
    ID_File_Connect,
    ID_File_Disconnect,
    ID_Socket,
    ID_PollTimer,
};

// SegmentedStatusBar — wxMotif's default wxStatusBar paints as a flat
// strip with no field separators. Real CDE / Motif apps use a row of
// XmFrame-with-SHADOW_IN segments. We approximate that with a wxPanel
// hosting a horizontal sizer of wxStaticText controls each with a
// wxBORDER_SUNKEN; wxMotif maps that to an XmFrame with shadowType=
// SHADOW_IN, giving the inset look. Layout matches Gammon's MainFrm:
// wide status field plus three narrow fields (lines / output / time)
// at stretch 4:1:1:1.
class SegmentedStatusBar : public wxPanel {
public:
    enum Field { F_Status = 0, F_Lines, F_Output, F_Time, F_Count };
    SegmentedStatusBar(wxWindow * parent)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE)
    {
        wxBoxSizer * row = new wxBoxSizer(wxHORIZONTAL);
        const int stretch[F_Count] = { 4, 1, 1, 1 };
        for (int i = 0; i < F_Count; ++i) {
            m_field[i] = new wxStaticText(this, wxID_ANY, wxEmptyString,
                                          wxDefaultPosition, wxDefaultSize,
                                          wxBORDER_SUNKEN | wxST_NO_AUTORESIZE);
            row->Add(m_field[i], stretch[i], wxEXPAND | wxALL, 1);
        }
        SetSizer(row);
        SetMinSize(wxSize(-1, 22));
    }
    void Set(Field f, const wxString & s) {
        if (f >= 0 && f < F_Count) m_field[f]->SetLabel(s);
    }
private:
    wxStaticText * m_field[F_Count]{};
};

class MainFrame : public wxFrame {
public:
    MainFrame()
        : wxFrame(nullptr, wxID_ANY, wxT("MUSHclient"),
                  wxDefaultPosition, wxSize(880, 600))
    {
        BuildMenuBar();
        BuildClientArea();
        SetMinSize(wxSize(480, 360));
    }

private:
    void BuildMenuBar() {
        wxMenu * file = new wxMenu;
        file->Append(ID_File_Connect,    wxT("&Connect...\tCtrl+N"), wxT("Connect to a MUD server"));
        file->Append(ID_File_Disconnect, wxT("&Disconnect"),         wxT("Drop the current connection"));
        file->AppendSeparator();
        file->Append(ID_File_Quit,       wxT("E&xit\tCtrl+Q"),       wxT("Close MUSHclient"));
        wxMenu * help = new wxMenu;
        help->Append(ID_Help_About, wxT("&About...\tF1"), wxT("About MUSHclient SPARC port"));
        wxMenuBar * mb = new wxMenuBar;
        mb->Append(file, wxT("&File"));
        mb->Append(help, wxT("&Help"));
        SetMenuBar(mb);
    }

    void BuildClientArea() {
        // Top-level vertical layout: splitter on top, segmented status
        // bar pinned to the bottom. We build our own status bar (rather
        // than wxFrame::CreateStatusBar) because wxMotif's default is a
        // flat un-segmented strip; SegmentedStatusBar gives us the
        // proper CDE sunken-bevel multi-field look.
        wxBoxSizer * frame_sizer = new wxBoxSizer(wxVERTICAL);

        wxSplitterWindow * split = new wxSplitterWindow(this, wxID_ANY,
            wxDefaultPosition, wxDefaultSize, wxSP_3D | wxSP_LIVE_UPDATE);
        m_output = new OutputPane(split);
        m_input  = new wxTextCtrl(split, ID_Input_Send, wxEmptyString,
                                  wxDefaultPosition, wxDefaultSize,
                                  wxTE_PROCESS_ENTER);
        split->SplitHorizontally(m_output, m_input, -120);
        split->SetMinimumPaneSize(60);

        m_status = new SegmentedStatusBar(this);
        m_status->Set(SegmentedStatusBar::F_Status, wxT("Ready"));

        frame_sizer->Add(split,    1, wxEXPAND);
        frame_sizer->Add(m_status, 0, wxEXPAND);
        SetSizer(frame_sizer);

        m_input->SetFocus();
    }

    void OnQuit(wxCommandEvent &)  { Close(true); }
    void OnAbout(wxCommandEvent &) {
        wxMessageBox(wxT("MUSHclient SPARC Solaris 7 port\n"
                         "wxWidgets/X11 shell — v0.5\n\n"
                         "Connect / Disconnect via the File menu.\n"
                         "Lines from the server land in the output pane.\n"
                         "Lines you type in the input box go to the server.\n\n"
                         "Sunstorm-Project/mushclient feat/sparc-solaris7-port"),
                     wxT("About"), wxOK | wxICON_INFORMATION, this);
    }

public:
    // Public so MUSHCLIENT_AUTOCONNECT env-var hook can call us
    // without going through the wxGetTextFromUser modal.
    void DoConnect(const wxString & hp) {
        std::fprintf(stderr, "[wx] DoConnect: hp=%s\n",
                     hp.IsEmpty() ? "(empty)" : (const char *)hp.utf8_str());
        if (hp.IsEmpty()) return;
        // Force-clean any prior socket state. wxMotif on Sol 7 doesn't
        // reliably fire wxSOCKET_LOST when the server times us out, so
        // a stale m_socket may still be non-null with IsConnected()
        // returning true. Don't trust either — close + destroy
        // unconditionally so reconnect always proceeds.
        m_pollTimer.Stop();
        if (m_socket) {
            m_socket->Close();
            m_socket->Destroy();
            m_socket = nullptr;
        }
        m_doc.SetSocket(nullptr);
        m_lastHostPort = hp;

        wxString host, portstr;
        const int colon = hp.Find(':', true);
        if (colon == wxNOT_FOUND) { host = hp; portstr = wxT("23"); }
        else { host = hp.Mid(0, colon); portstr = hp.Mid(colon + 1); }
        long port = 0;
        if (!portstr.ToLong(&port) || port <= 0 || port > 65535) {
            wxMessageBox(wxT("Bad port number."), wxT("Connect"),
                         wxOK | wxICON_ERROR, this);
            return;
        }

        wxIPV4address addr;
        addr.Hostname(host);
        addr.Service(static_cast<unsigned short>(port));

        m_socket = new wxSocketClient(wxSOCKET_NOWAIT);
        m_socket->SetEventHandler(*this, ID_Socket);
        m_socket->SetNotify(wxSOCKET_INPUT_FLAG | wxSOCKET_LOST_FLAG | wxSOCKET_CONNECTION_FLAG);
        m_socket->Notify(true);
        m_parser = AnsiParser{};

        // Wire upstream telnet_phases.cpp's IAC state machine. m_doc's
        // SendPacket / SendWindowSizes need a sink (the connected
        // socket); OnConnectionDisconnect needs a callback into us.
        m_doc = CMUSHclientDoc{};
        m_doc.SetSocket(m_socket);
        m_doc.SetDisconnectCb(
            [](void * ud) { static_cast<MainFrame *>(ud)->DoDisconnect(); },
            this);

        m_output->AppendLine(wxString::Format(wxT("Connecting to %s:%ld..."), host, port));
        // wxMotif's async wxSOCKET_CONNECTION event is unreliable on
        // Solaris 7; explicit WaitOnConnect drives the FD to readiness
        // here. wxSOCKET_INPUT also doesn't fire reliably so we poll
        // the recv buffer on a 50ms wxTimer (see m_pollTimer + DrainSocket).
        m_socket->Connect(addr, false);
        const bool ok = m_socket->WaitOnConnect(10);
        if (!ok || !m_socket->IsConnected()) {
            m_output->AppendLine(wxT("--- connect failed (timeout or refused) ---"));
            return;
        }
        m_output->AppendLine(wxT("--- connected ---"));
        UpdateStatus();
        m_pollTimer.Start(50);
    }
private:
    void OnConnect(wxCommandEvent &) {
        std::fprintf(stderr, "[wx] OnConnect: m_lastHostPort=%s\n",
                     m_lastHostPort.IsEmpty() ? "(empty)"
                                              : (const char *)m_lastHostPort.utf8_str());
        // wxMotif on Sol 7 wxGetTextFromUser is unreliable — it
        // sometimes returns an empty string without ever showing the
        // dialog. Try the dialog; if it returns empty AND we have a
        // last-known host, just reconnect there silently. The user
        // can still change destinations by editing the dialog text
        // when it does work, and a future "Connect To..." menu item
        // will give an explicit reconfigure path.
        const wxString defaultHp = m_lastHostPort.IsEmpty()
                                   ? wxString(wxT("aardmud.org:23"))
                                   : m_lastHostPort;
        wxString hp = wxGetTextFromUser(
            wxT("Enter host:port (e.g. aardmud.org:23)"),
            wxT("Connect to MUD"),
            defaultHp,
            this);
        std::fprintf(stderr, "[wx] OnConnect: dialog returned %s\n",
                     hp.IsEmpty() ? "(empty)" : (const char *)hp.utf8_str());
        if (hp.IsEmpty()) {
            // Fallback when the dialog flat-out failed.
            hp = defaultHp;
            std::fprintf(stderr, "[wx] OnConnect: falling back to %s\n",
                         (const char *)hp.utf8_str());
        }
        DoConnect(hp);
    }

    void OnDisconnect(wxCommandEvent &) { DoDisconnect(); }

public:
    void DoDisconnect() {
        if (m_socket) {
            m_socket->Close();
            m_socket->Destroy();
            m_socket = nullptr;
            m_output->AppendLine(wxT("--- disconnected ---"));
        }
        m_doc.SetSocket(nullptr);
        m_pollTimer.Stop();
        UpdateStatus();
    }
private:

    void OnSocketEvent(wxSocketEvent & ev) {
        wxSocketBase * sock = ev.GetSocket();
        switch (ev.GetSocketEvent()) {
            case wxSOCKET_CONNECTION:
                m_output->AppendLine(wxT("--- connected ---"));
                UpdateStatus();
                break;
            case wxSOCKET_INPUT: {
                // Drain the socket recv buffer; wxSOCKET_INPUT only
                // re-fires when MORE bytes arrive, so we have to
                // pull everything currently available in one event.
                m_output->BatchBegin();
                for (;;) {
                    char buf[4096];
                    sock->Read(buf, sizeof(buf));
                    const std::size_t n = sock->LastCount();
                    if (n == 0) break;
                    DisplayReceived(buf, n);
                    if (n < sizeof(buf)) break;
                }
                m_output->BatchEnd();
                m_output->SetPendingLine(m_parser.Pending());
                break;
            }
            case wxSOCKET_LOST:
                m_output->AppendLine(wxT("--- connection lost ---"));
                if (m_socket) { m_socket->Destroy(); m_socket = nullptr; }
                UpdateStatus();
                break;
            default:
                break;
        }
    }

    void UpdateStatus() {
        if (!m_status) return;
        if (m_socket && m_socket->IsConnected()) {
            m_status->Set(SegmentedStatusBar::F_Status,
                          wxString::Format(wxT("Connected to %s"), m_lastHostPort));
        } else {
            m_status->Set(SegmentedStatusBar::F_Status, wxT("Ready"));
        }
    }

    void OnInputEnter(wxCommandEvent & ev) {
        // wxMotif's wxTextCtrl populates ev.GetString() inconsistently
        // — it can come back empty even when the box has text, so we
        // were sending blank "\r\n" lines to the server. Read the
        // widget's value directly; fall back to the event string only
        // if m_input is somehow null.
        const wxString line = m_input ? m_input->GetValue() : ev.GetString();
        if (m_socket && m_socket->IsConnected()) {
            wxString out = line + wxT("\r\n");
            const wxScopedCharBuffer utf8 = out.utf8_str();
            m_socket->Write(utf8.data(), utf8.length());
            // local echo so the user sees what they typed even before
            // the server echoes it back. MUDs typically suppress echo
            // of password lines via TELNET WILL ECHO; we'll handle
            // that later when we add a real ANSI/telnet parser.
            m_output->AppendLine(wxString::Format(wxT("> %s"), line));
        } else {
            m_output->AppendLine(wxString::Format(wxT("(offline) > %s"), line));
        }
        m_input->Clear();
        m_input->SetFocus();
    }

    OutputPane *         m_output{nullptr};
    wxTextCtrl *         m_input{nullptr};
    wxSocketClient *     m_socket{nullptr};
    SegmentedStatusBar * m_status{nullptr};
    AnsiParser     m_parser;        // server-side ANSI parser (color)
    CMUSHclientDoc       m_doc;           // upstream IAC/TELNET state machine
    wxString             m_lastHostPort;  // remember last destination
    wxTimer              m_pollTimer{this, ID_PollTimer};

public:
    // Pulled out of OnSocketEvent so the poll-timer path can call it.
    void DisplayReceived(char *buf, std::size_t size) {
        const std::size_t textSize = m_doc.FilterTelnet(buf, size);
        m_parser.Feed(buf, textSize, [this](std::vector<AnsiSpan> &&spans) {
            m_output->AppendStyledLine(std::move(spans));
        });
    }

    // wxMotif on Solaris 7 doesn't fire wxSOCKET_INPUT events reliably;
    // we drive reads off m_pollTimer at 50ms instead.
    void DrainSocket() {
        if (!m_socket || !m_socket->IsConnected()) return;
        m_output->BatchBegin();
        for (;;) {
            char buf[4096];
            m_socket->Read(buf, sizeof(buf));
            const std::size_t n = m_socket->LastCount();
            if (n == 0) break;
            DisplayReceived(buf, n);
            if (n < sizeof(buf)) break;
        }
        m_output->BatchEnd();
        m_output->SetPendingLine(m_parser.Pending());

        // DEBUG: dump IAC counters whenever they change. Goes to stderr
        // so the framebuffer isn't polluted; tail /tmp/mushmot.out on
        // the target. Verifies upstream telnet_phases.cpp's state
        // machine is actually firing on negotiating MUDs.
        static long s_lastDO = -1, s_lastDONT = -1, s_lastWILL = -1,
                    s_lastWONT = -1, s_lastSB = -1;
        if (m_doc.m_nCount_IAC_DO   != s_lastDO   ||
            m_doc.m_nCount_IAC_DONT != s_lastDONT ||
            m_doc.m_nCount_IAC_WILL != s_lastWILL ||
            m_doc.m_nCount_IAC_WONT != s_lastWONT ||
            m_doc.m_nCount_IAC_SB   != s_lastSB) {
            std::fprintf(stderr,
                "[doc] IAC counters: DO=%ld DONT=%ld WILL=%ld WONT=%ld SB=%ld; phase=%d\n",
                m_doc.m_nCount_IAC_DO, m_doc.m_nCount_IAC_DONT,
                m_doc.m_nCount_IAC_WILL, m_doc.m_nCount_IAC_WONT,
                m_doc.m_nCount_IAC_SB, m_doc.m_phase);
            s_lastDO   = m_doc.m_nCount_IAC_DO;
            s_lastDONT = m_doc.m_nCount_IAC_DONT;
            s_lastWILL = m_doc.m_nCount_IAC_WILL;
            s_lastWONT = m_doc.m_nCount_IAC_WONT;
            s_lastSB   = m_doc.m_nCount_IAC_SB;
        }
        if (m_socket->IsDisconnected()) {
            m_output->AppendLine(wxT("--- connection lost ---"));
            m_socket->Destroy();
            m_socket = nullptr;
            m_pollTimer.Stop();
            UpdateStatus();
        }
    }
    void OnPollTimer(wxTimerEvent &) { DrainSocket(); }

private:
    wxDECLARE_EVENT_TABLE();
};

wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
    EVT_MENU(ID_File_Quit,         MainFrame::OnQuit)
    EVT_MENU(ID_File_Connect,      MainFrame::OnConnect)
    EVT_MENU(ID_File_Disconnect,   MainFrame::OnDisconnect)
    EVT_MENU(ID_Help_About,        MainFrame::OnAbout)
    EVT_TEXT_ENTER(ID_Input_Send,  MainFrame::OnInputEnter)
    EVT_SOCKET(ID_Socket,          MainFrame::OnSocketEvent)
    EVT_TIMER(ID_PollTimer,        MainFrame::OnPollTimer)
wxEND_EVENT_TABLE()

// ─────────────────────────────────────────────────────────────────────
// Solaris 7 SPARC global INIT_ARRAY walker.
//
// Solaris 7's ld.so.1 honours DT_INIT (a single function pointer) and
// runs `_init()` for every loaded ELF, but it does NOT understand
// DT_INIT_ARRAY — the modern way GCC records C++ static constructors
// and `__attribute__((constructor))` functions. Since GCC 5+, every
// ctor lands in DT_INIT_ARRAY by default; none of them run on Solaris 7.
//
// For wxX11 + glib + pango, that's catastrophic: GObject type
// registration for pango lives in `__attribute__((constructor))`
// functions inside libgobject / libpangoxft / libpango / libcairo /
// libgio / libglib. With those skipped, `g_type_init()` aborts the
// first time anything touches GObject.
//
// Walking just our own binary's INIT_ARRAY isn't enough — the ctors
// that initialise GObject's GType system live in the shared libs.
// We have to walk every loaded DSO's INIT_ARRAY.
//
// Plan: at DT_INIT time (which Solaris ld.so.1 calls for our main
// exe AFTER all the shared libs are loaded but BEFORE main runs),
// use dl_iterate_phdr (provided by libsolcompat on Solaris 7) to walk
// every loaded ELF, find each one's PT_DYNAMIC, scan it for
// DT_INIT_ARRAY + DT_INIT_ARRAYSZ, and call each function pointer.
// Skip our own main exe (we're being called from its DT_INIT — its
// INIT_ARRAY runs last via the linker-defined __init_array_start/end
// symbols).

// Solaris 7's <link.h> transitively includes <libelf.h>, which the
// patched sysroot copy errors-out on whenever `_FILE_OFFSET_BITS != 32`
// — a state most C++ source picks up implicitly via wx's flags.
// We don't need either header for the walker; declare just enough of
// the ELF dynamic-table machinery and dl_iterate_phdr's signature.

struct sst_phdr {
    unsigned int  p_type;
    unsigned long p_offset;
    unsigned long p_vaddr;
    unsigned long p_paddr;
    unsigned long p_filesz;
    unsigned long p_memsz;
    unsigned int  p_flags;
    unsigned long p_align;
};

struct sst_dyn {
    long          d_tag;
    union { unsigned long d_val; unsigned long d_ptr; } d_un;
};

struct sst_dl_phdr_info {
    unsigned long          dlpi_addr;
    const char *           dlpi_name;
    const struct sst_phdr * dlpi_phdr;
    unsigned short         dlpi_phnum;
    // libsolcompat truncates to these fields; the Linux glibc struct
    // has more after this, but we only ever read the head.
};

#define PT_DYNAMIC          2
#define DT_NULL             0
#define DT_INIT_ARRAY       25
#define DT_INIT_ARRAYSZ     27

extern "C" {
    extern void (*__init_array_start[])(int, char **, char **) __attribute__((weak));
    extern void (*__init_array_end[])(int, char **, char **)   __attribute__((weak));

    int dl_iterate_phdr(int (*)(struct sst_dl_phdr_info *, std::size_t, void *), void *);

    static int sst_sol7_visit_dso(struct sst_dl_phdr_info * info, std::size_t /*sz*/, void * /*data*/) {
        // Skip the main executable — its INIT_ARRAY is run separately
        // via the linker-emitted __init_array_{start,end} brackets.
        if (info->dlpi_addr == 0 && info->dlpi_name && info->dlpi_name[0] == '\0') {
            return 0;
        }
        // Find PT_DYNAMIC in this DSO.
        const struct sst_phdr * dyn_phdr = nullptr;
        for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
            if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
                dyn_phdr = &info->dlpi_phdr[i];
                break;
            }
        }
        if (!dyn_phdr) return 0;

        const struct sst_dyn * dyn = (const struct sst_dyn *)(info->dlpi_addr + dyn_phdr->p_vaddr);
        void (**init_array)(int, char **, char **) = nullptr;
        std::size_t init_array_sz = 0;
        for (; dyn->d_tag != DT_NULL; ++dyn) {
            if (dyn->d_tag == DT_INIT_ARRAY)
                init_array = (void (**)(int, char **, char **))(info->dlpi_addr + dyn->d_un.d_ptr);
            else if (dyn->d_tag == DT_INIT_ARRAYSZ)
                init_array_sz = dyn->d_un.d_val / sizeof(void *);
        }
        if (!init_array || !init_array_sz) return 0;

        // Solaris 7 printf doesn't grok %zu — prints literal "zu".
        // Cast to unsigned long and use %lu to match.
        std::fprintf(stderr, "[sst-init] %s: walking %lu init_array entries\n",
                     info->dlpi_name && *info->dlpi_name ? info->dlpi_name : "(self)",
                     static_cast<unsigned long>(init_array_sz));
        for (std::size_t i = 0; i < init_array_sz; ++i) {
            if (init_array[i]) init_array[i](0, nullptr, nullptr);
        }
        return 0;
    }

    __attribute__((visibility("default")))
    void sst_sol7_run_init_array(void) {
        std::setvbuf(stderr, nullptr, _IONBF, 0);   // unbuffered so we see progress before any abort
        std::fprintf(stderr, "[sst-init] DT_INIT entered\n");

        // Phase 1: walk every loaded shared library's INIT_ARRAY.
        // dl_iterate_phdr is provided by libsolcompat on Solaris 7.
        dl_iterate_phdr(sst_sol7_visit_dso, nullptr);

        // Phase 2: walk our own binary's INIT_ARRAY (the C++ ctors
        // for our wxApp etc. live here, not in any DSO).
        if (__init_array_start && __init_array_end) {
            std::size_t n = __init_array_end - __init_array_start;
            std::fprintf(stderr, "[sst-init] (main exe): walking %lu init_array entries\n",
                         static_cast<unsigned long>(n));
            for (void (**fn)(int, char **, char **) = __init_array_start;
                 fn < __init_array_end; ++fn)
            {
                if (*fn) (*fn)(0, nullptr, nullptr);
            }
        }
        std::fprintf(stderr, "[sst-init] DT_INIT done\n");
    }
}

// ─────────────────────────────────────────────────────────────────────
// App
// ─────────────────────────────────────────────────────────────────────

class MushApp : public wxApp {
public:
    bool OnInit() override {
        std::fprintf(stderr, "[wx] App::OnInit entered\n");
        if (!wxApp::OnInit()) {
            std::fprintf(stderr, "[wx] base OnInit returned false\n");
            return false;
        }
        wxSocketBase::Initialize();
        std::fprintf(stderr, "[wx] base OnInit OK; creating MainFrame\n");
        MainFrame * f = new MainFrame();
        std::fprintf(stderr, "[wx] MainFrame ctor returned; calling Show\n");
        f->Show(true);
        std::fprintf(stderr, "[wx] Show returned; entering event loop\n");

        // MUSHCLIENT_AUTOCONNECT=host:port — auto-connect at startup,
        // skipping the wxGetTextFromUser dialog. Useful for scripted
        // testing and as a poor-man's auto-open-last-world.
        if (const char * hp = std::getenv("MUSHCLIENT_AUTOCONNECT")) {
            if (*hp) {
                std::fprintf(stderr, "[wx] autoconnect: %s\n", hp);
                f->DoConnect(wxString::FromUTF8(hp));
            }
        }
        return true;
    }
};

// Use IMPLEMENT_APP_NO_MAIN so we can write our own main() that
// drives the global INIT_ARRAY walker before wxEntry instantiates
// the wxApp instance.
wxIMPLEMENT_APP_NO_MAIN(MushApp);

int main(int argc, char ** argv) {
    sst_sol7_run_init_array();
    std::fprintf(stderr, "[main] sst init done; DISPLAY=%s; calling wxEntry\n",
                 std::getenv("DISPLAY") ? std::getenv("DISPLAY") : "(unset)");
    std::fflush(stderr);
    int rc = wxEntry(argc, argv);
    std::fprintf(stderr, "[main] wxEntry returned %d\n", rc);
    return rc;
}
