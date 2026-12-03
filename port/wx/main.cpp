// port/wx/main.cpp — wxWidgets/X11 shell for the SPARC Solaris 7 port
// of nickgammon/mushclient.
//
// Native window/socket/drawing boundary around the upstream Telnet and XML
// document code. World option tables, loaders and serializers are staged from
// upstream by port/xml/stage.py. Automation and the full original display model
// still need to be connected; do not implement replacement engines here.

#include <wx/wx.h>
#include "world_menu.h"
#include <wx/splitter.h>
#include <wx/textctrl.h>
#include <wx/clipbrd.h>
#include <wx/weakref.h>
#if defined(__WXMOTIF__)
#include <Xm/Xm.h>
#endif
#include <wx/menu.h>
#include <wx/statusbr.h>
#include <wx/font.h>
#include <wx/dcclient.h>
#include <wx/scrolwin.h>
#include <wx/socket.h>
#include <wx/textdlg.h>
#include <wx/filedlg.h>
#include <wx/cmdline.h>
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
#include "../xml/world.h"

void CMUSHclientDoc::SendPacket(const char * lpBuf, const int nBufLen) {
    if(nBufLen<=0)return;
    if(m_pWireWriter){m_pWireWriter(m_pWireContext,lpBuf,nBufLen);return;}
    if (!m_pPortSocket) return;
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

    int PageRows() const {return VisibleRows();}
    void ScrollOutput(int delta) {m_topLine+=delta;ClampTopLine();UpdateScrollbar();m_paint->RequestRepaint();}
    void ClearOutput() {m_lines.clear();m_pending.clear();m_topLine=0;UpdateScrollbar();m_paint->RequestRepaint();}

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
    ID_File_OpenWorld,
    ID_File_Connect,
    ID_File_Disconnect,
    ID_Socket,
    ID_PollTimer,
    ID_CommandTimer,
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
        UpdateMenus();
        SetMinSize(wxSize(480, 360));
    }

private:
    void BuildMenuBar() {
        SetMenuBar(mushmenu::Build());
        Bind(wxEVT_MENU,&MainFrame::OnNativeMenu,this,mushmenu::First,mushmenu::Last);
        Bind(wxEVT_UPDATE_UI,&MainFrame::OnNativeMenuUpdate,this,mushmenu::First,mushmenu::Last);
        Bind(wxEVT_MENU_OPEN,[this](wxMenuEvent &event){UpdateMenus();event.Skip();});
#if defined(__WXMOTIF__)
        // wx 3.0 Motif omits wx menu-open events. Its cascade callback is the
        // native point at which command availability must be refreshed.
        for(unsigned i=0;i<GetMenuBar()->GetMenuCount();++i) {
            Widget button=static_cast<Widget>(GetMenuBar()->GetMenu(i)->GetButtonWidget());
            if(button)XtAddCallback(button,XmNcascadingCallback,
                [](Widget,XtPointer context,XtPointer){static_cast<MainFrame*>(context)->UpdateMenus();},this);
        }
#endif
    }

    void UpdateMenus() {
        if(!GetMenuBar())return;
        for(unsigned i=0;i<GetMenuBar()->GetMenuCount();++i)GetMenuBar()->GetMenu(i)->UpdateUI(this);
    }

    void OnNativeMenuUpdate(wxUpdateUIEvent &event) {
        using namespace mushmenu;
        const bool connected=m_socket&&m_socket->IsConnected();
        // The popup itself takes X focus; editing still targets the command area.
        const bool input=m_input&&IsShown();
        bool enabled=false;
        switch(event.GetId()) {
        case ID_FILE_OPEN: case ID_APP_EXIT: case ID_APP_ABOUT:
        case ID_CONNECTION_QUICK_CONNECT: case ID_KEYS_ACTIVATECOMMANDVIEW:
        case ID_VIEW_STATUS_BAR: case ID_VIEW_FULLSCREENMODE:
        case ID_WINDOW_MINIMIZE: case ID_GAME_MINIMISEPROGRAM:
        case ID_WINDOW_MAXIMIZE: case ID_WINDOW_RESTORE:
        case ID_TEST_START: case ID_TEST_END: case ID_TEST_PAGEUP:
        case ID_TEST_PAGEDOWN: case ID_TEST_LINEUP: case ID_TEST_LINEDOWN:
        case ID_DISPLAY_NOCOMMANDECHO: enabled=true;break;
        case ID_FILE_CLOSE: enabled=bool(m_world)||connected;break;
        case ID_CONNECTION_CONNECT: enabled=!connected&&!m_lastHostPort.IsEmpty();break;
        case ID_CONNECTION_DISCONNECT: enabled=connected;break;
        case ID_EDIT_UNDO: enabled=input&&m_input->CanUndo();break;
        case ID_EDIT_CUT: enabled=input&&m_input->CanCut();break;
        case ID_EDIT_COPY: enabled=input&&m_input->CanCopy();break;
        case ID_EDIT_PASTE:
#if defined(__WXMOTIF__)
            // wx 3.0 Motif does not implement wxDF_UNICODETEXT. CanPaste()
            // probes it after an empty text clipboard and sends XGetAtomName(0).
            enabled=input&&m_input->IsEditable()&&wxTheClipboard->IsSupported(wxDF_TEXT);
#else
            enabled=input&&m_input->CanPaste();
#endif
            break;
        case ID_EDIT_SELECT_ALL: enabled=input&&!m_input->IsEmpty();break;
        case ID_INPUT_DISCARDQUEUEDCOMMANDS:
            enabled=(m_world&&!m_world->m_QueuedCommandsList.IsEmpty())||
                    (m_session&&!m_session->m_QueuedCommandsList.IsEmpty());break;
        case ID_DISPLAY_CLEAR_OUTPUT: enabled=m_output&&!m_output->Lines().empty();break;
        }
        event.Enable(enabled);
        if(event.GetId()==ID_VIEW_STATUS_BAR)event.Check(m_status&&m_status->IsShown());
        if(event.GetId()==ID_VIEW_FULLSCREENMODE)event.Check(IsFullScreen());
        if(event.GetId()==ID_DISPLAY_NOCOMMANDECHO)
            event.Check(m_world?!m_world->m_display_my_input:(m_session?!m_session->m_display_my_input:false));
    }

    void OnNativeMenu(wxCommandEvent &event) {
        using namespace mushmenu;
        switch(event.GetId()) {
        case ID_FILE_OPEN: OnOpenWorld(event);break;
        case ID_APP_EXIT: OnQuit(event);break;
        case ID_APP_ABOUT: OnAbout(event);break;
        case ID_FILE_CLOSE:
            DoDisconnect();m_commandTimer.Stop();m_world.reset();m_worldTree.reset();m_session.reset();
            m_worldPath.clear();m_lastHostPort.clear();SetTitle(wxT("MUSHclient"));break;
        case ID_CONNECTION_CONNECT: OnConnect(event);break;
        case ID_CONNECTION_QUICK_CONNECT: {
            const wxString address=wxGetTextFromUser(wxT("Enter host:port"),wxT("Quick Connect"),m_lastHostPort,this);
            if(!address.IsEmpty())DoConnect(address);break;
        }
        case ID_CONNECTION_DISCONNECT: OnDisconnect(event);break;
        case ID_EDIT_UNDO: m_input->Undo();break;
        case ID_EDIT_CUT: m_input->Cut();break;
        case ID_EDIT_COPY: m_input->Copy();break;
        case ID_EDIT_PASTE: m_input->Paste();break;
        case ID_EDIT_SELECT_ALL:
            // Motif forwards a negative start position instead of normalizing it.
            m_input->SetSelection(0,m_input->GetLastPosition());break;
        case ID_KEYS_ACTIVATECOMMANDVIEW: m_input->SetFocus();break;
        case ID_INPUT_DISCARDQUEUEDCOMMANDS: {
            auto &doc=CurrentDocument();doc.m_QueuedCommandsList.RemoveAll();doc.ShowQueuedCommands();break;
        }
        case ID_VIEW_STATUS_BAR: m_status->Show(!m_status->IsShown());Layout();break;
        case ID_VIEW_FULLSCREENMODE: ShowFullScreen(!IsFullScreen());break;
        case ID_WINDOW_MINIMIZE: case ID_GAME_MINIMISEPROGRAM: Iconize(true);break;
        case ID_WINDOW_MAXIMIZE: Maximize(true);break;
        case ID_WINDOW_RESTORE: Iconize(false);Maximize(false);break;
        case ID_TEST_START: m_output->ScrollOutput(-1000000);break;
        case ID_TEST_END: m_output->ScrollOutput(1000000);break;
        case ID_TEST_PAGEUP: m_output->ScrollOutput(-m_output->PageRows());break;
        case ID_TEST_PAGEDOWN: m_output->ScrollOutput(m_output->PageRows());break;
        case ID_TEST_LINEUP: m_output->ScrollOutput(-1);break;
        case ID_TEST_LINEDOWN: m_output->ScrollOutput(1);break;
        case ID_DISPLAY_CLEAR_OUTPUT:
            if(wxMessageBox(wxT("Clear the output buffer?"),wxT("MUSHclient"),wxYES_NO|wxICON_QUESTION,this)==wxYES)m_output->ClearOutput();break;
        case ID_DISPLAY_NOCOMMANDECHO: {
            auto &doc=CurrentDocument();doc.m_display_my_input=!doc.m_display_my_input;doc.SetModifiedFlag();break;
        }
        }
        UpdateMenus();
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
        m_input->Bind(wxEVT_TEXT,[this](wxCommandEvent &event){UpdateMenus();event.Skip();});
    }

    void OnQuit(wxCommandEvent &)  { Close(true); }
public:
    ~MainFrame() override {
        DoDisconnect();m_commandTimer.Stop();
        if(m_world)m_world->queueTimer.onRate=nullptr;
        if(m_session)m_session->queueTimer.onRate=nullptr;
    }
private:
    void OnAbout(wxCommandEvent &) {
        wxMessageBox(wxT("MUSHclient 5.07\nSolaris 7 SPARC development port\n\n"
                         "World settings and Telnet connections are available.\n"
                         "Aliases and command stacking are available.\nTriggers, scripting and plugins are not yet available."),
                     wxT("About MUSHclient"),wxOK|wxICON_INFORMATION,this);
    }

private:
    mushworld::WorldOptions &CurrentDocument() {
        if(m_world)return *m_world;
        if(!m_session)m_session.reset(new mushworld::WorldOptions);
        return *m_session;
    }
    void PumpWire() {
        if(!m_socket||m_transportFailed)return;
        while(m_wireOffset<m_wireOutput.size()) {
            m_socket->Write(m_wireOutput.data()+m_wireOffset,m_wireOutput.size()-m_wireOffset);
            const std::size_t written=m_socket->LastCount();
            m_wireOffset+=written;
            if(m_socket->Error()&&m_socket->LastError()!=wxSOCKET_WOULDBLOCK){m_transportFailed=true;return;}
            if(!written)return;
        }
        m_wireOutput.clear();m_wireOffset=0;
    }
    void QueueWire(const char *data,std::size_t size) {
        if(!m_socket)return;
        m_wireOutput.append(data,size);PumpWire();
    }
    void BindDocument(mushworld::WorldOptions &doc) {
        doc.onPacket=[this](const std::string &bytes){QueueWire(bytes.data(),bytes.size());};
        doc.onDisplay=[this](const std::string &text,int){
            wxString line=wxString::FromUTF8(text.data(),text.size());
            if(line.EndsWith(wxT("\r\n")))line.RemoveLast(2);
            m_output->AppendLine(line);
        };
        doc.onNotepad=[this](const CString &title,const CString &text,bool replace,bool fresh){
            auto &reference=m_notepads[title.str()];
            wxTextCtrl *editor=reference.get();
            if(fresh||!editor) {
                auto *window=new wxFrame(this,wxID_ANY,wxString::FromUTF8(title),wxDefaultPosition,wxSize(600,400));
                editor=new wxTextCtrl(window,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,wxTE_MULTILINE);
                auto *layout=new wxBoxSizer(wxVERTICAL);layout->Add(editor,1,wxEXPAND);window->SetSizer(layout);
                reference=editor;window->Show();
            }
            if(replace)editor->SetValue(wxString::FromUTF8(text));else editor->AppendText(wxString::FromUTF8(text));
            editor->GetParent()->Raise();
        };
        doc.onCommandBuffer=[this](const CString &text){if(m_input->IsEmpty())m_input->SetValue(wxString::FromUTF8(text));};
        doc.onStatus=[this](const CString &text){m_status->Set(SegmentedStatusBar::F_Status,wxString::FromUTF8(text));};
        doc.onClipboard=[](CString &text,bool utf8){
            if(!wxTheClipboard->Open())return false;
            // Motif supports the STRING format, not wxDF_UNICODETEXT.
            wxCustomDataObject data{wxDataFormat(wxDF_TEXT)};
            const bool ok=wxTheClipboard->GetData(data);wxTheClipboard->Close();
            if(ok) {
                const char *raw=static_cast<const char*>(data.GetData());
                std::size_t size=data.GetSize();if(size&&raw[size-1]==0)--size;
                wxString value(raw,wxConvLocal,size);
                if(utf8){auto bytes=value.utf8_str();text=CString(bytes.data(),static_cast<int>(bytes.length()));}
                else {auto bytes=value.mb_str();text=CString(bytes.data(),static_cast<int>(bytes.length()));}
            }
            return ok;
        };
        doc.onNeedConnection=[this]{
            if(wxMessageBox(wxT("The connection to this world is not open. Attempt to reconnect?"),wxT("MUSHclient"),wxYES_NO|wxICON_QUESTION,this)==wxYES) {
                wxCommandEvent event;OnConnect(event);
            }
        };
        doc.onQueueChanged=[this](unsigned count){m_status->Set(SegmentedStatusBar::F_Output,wxString::Format("Queued: %u",count));};
        doc.queueTimer.onRate=[this](int rate){if(rate)m_commandTimer.Start(rate);else m_commandTimer.Stop();};
    }
    void UnbindTransport() {
        if(m_world)m_world->m_pSocket=nullptr;
        if(m_session)m_session->m_pSocket=nullptr;
        m_wireOutput.clear();m_wireOffset=0;m_transportFailed=false;
    }
    void OnCommandTimer(wxTimerEvent &) {
        if(m_world)m_world->queueTimer.OnTimer(0);
        else if(m_session)m_session->queueTimer.OnTimer(0);
    }
public:
    bool OpenWorld(const wxString &path) {
        try {
            std::unique_ptr<mushworld::WorldOptions> next(new mushworld::WorldOptions);
            std::unique_ptr<CXMLparser> tree(new CXMLparser);
            CFile file(path.mb_str(),CFile::modeRead);
            tree->BuildStructure(&file);
            CXMLelement *parent=FindNode(tree->m_xmlRoot,"muclient");
            if(!parent)parent=&tree->m_xmlRoot;
            if(FindNode(*parent,"plugin"))ThrowErrorException("Plugin not expected here. Use a world file.");
            next->Load_General_XML(*parent,0);
            next->Load_Triggers_XML(*parent,0,0);
            next->Load_Aliases_XML(*parent,0,0);
            next->Load_Variables_XML(*parent,0,0);
            // Commit the native document only after parsing/validation succeeds.
            DoDisconnect();
            m_world=std::move(next);
            m_worldTree=std::move(tree);
            m_worldPath=path;
            m_lastHostPort=wxString::FromUTF8(m_world->m_server)+wxString::Format(":%u",m_world->m_port);
            SetTitle(wxString::FromUTF8(m_world->m_mush_name)+wxT(" - MUSHclient"));
            m_output->AppendLine(wxT("World loaded: ")+path);
            for(const auto &error:m_world->errors)m_output->AppendLine(wxString::FromUTF8(error.c_str()));
            for(const auto &note:m_world->importNotes)m_output->AppendLine(wxString::FromUTF8(note.second.c_str()));
            // Keep the original tree intact for later unported document sections.
            for(POSITION pos=parent->ChildrenList.GetHeadPosition();pos;) {
                auto *node=parent->ChildrenList.GetNext(pos);
                if(node->strName=="triggers"||node->strName=="aliases"||node->strName=="timers"||node->strName=="include"||node->strName=="script") {
                    m_output->AppendLine(wxT("Aliases execute in this build. Triggers, timers, scripting and plugins are not active yet."));break;
                }
            }
            std::fprintf(stderr,"[world] loaded site=%s port=%u naws=%d wrap=%u\n",(const char*)m_world->m_server,m_world->m_port,m_world->m_bNAWS,m_world->m_nWrapColumn);
            return true;
        } catch(CException *e) {
            const wxString message=wxString::FromUTF8(e->what());e->Delete();
            wxMessageBox(message,wxT("Open world"),wxOK|wxICON_ERROR,this);
        } catch(const std::exception &e) {
            wxMessageBox(wxString::FromUTF8(e.what()),wxT("Open world"),wxOK|wxICON_ERROR,this);
        }
        return false;
    }
private:
    void OnOpenWorld(wxCommandEvent &) {
        wxFileDialog dialog(this,wxT("Open world"),wxEmptyString,wxEmptyString,
            wxT("MUSHclient worlds (*.mcl)|*.mcl|All files (*.*)|*.*"),wxFD_OPEN|wxFD_FILE_MUST_EXIST);
        if(dialog.ShowModal()==wxID_OK)OpenWorld(dialog.GetPath());
    }
public:
    // Public so MUSHCLIENT_AUTOCONNECT env-var hook can call us
    // without going through the wxGetTextFromUser modal.
    void DoConnect(const wxString & hp) {
        std::fprintf(stderr, "[wx] DoConnect: hp=%s\n",
                     hp.IsEmpty() ? "(empty)" : (const char *)hp.utf8_str());
        if (hp.IsEmpty()) return;
        if(m_world&&(m_world->m_bUseSSL||m_world->m_iSocksProcessing!=mushworld::eProxyServerNone)) {
            wxMessageBox(wxT("TLS and proxy connections are not available in this build."),wxT("Connect"),wxOK|wxICON_ERROR,this);
            return;
        }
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
        m_doc->SetSocket(nullptr);
        UnbindTransport();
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
        if (host.IsEmpty() || !addr.Hostname(host)) {
            m_output->AppendLine(wxT("--- cannot resolve host ---"));
            UpdateStatus();
            return;
        }
        addr.Service(static_cast<unsigned short>(port));

        m_socket = new wxSocketClient(wxSOCKET_NOWAIT);
        m_socket->SetEventHandler(*this, ID_Socket);
        m_socket->SetNotify(wxSOCKET_INPUT_FLAG | wxSOCKET_LOST_FLAG | wxSOCKET_CONNECTION_FLAG);
        m_socket->Notify(true);
        m_parser = AnsiParser{};

        // Wire upstream telnet_phases.cpp's IAC state machine. m_doc's
        // SendPacket / SendWindowSizes need a sink (the connected
        // socket); OnConnectionDisconnect needs a callback into us.
        m_doc.reset(new CMUSHclientDoc);
        mushworld::WorldOptions &document=CurrentDocument();
        BindDocument(document);
        m_doc->m_bNAWS=document.m_bNAWS;
        m_doc->m_nWrapColumn=document.m_nWrapColumn;
        m_doc->m_bConvertGAtoNewline=document.m_bConvertGAtoNewline;
        m_doc->m_bUTF_8=document.m_bUTF_8;
        m_doc->m_bNoEchoOff=document.m_bNoEchoOff;
        m_doc->m_strTerminalIdentification=document.m_strTerminalIdentification;
        m_doc->SetWireWriter([](void *context,const char *data,int size){
            static_cast<MainFrame*>(context)->QueueWire(data,static_cast<std::size_t>(size));
        },this);
        m_doc->SetSocket(m_socket);
        m_doc->SetDisconnectCb(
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
        document.m_pSocket=m_socket;
        document.queueTimer.ChangeTimerRate(document.m_iSpeedWalkDelay);
        m_output->AppendLine(wxT("--- connected ---"));
        UpdateStatus();
        m_pollTimer.Start(50);
    }
private:
    void OnConnect(wxCommandEvent &) {
        std::fprintf(stderr, "[wx] OnConnect: m_lastHostPort=%s\n",
                     m_lastHostPort.IsEmpty() ? "(empty)"
                                              : (const char *)m_lastHostPort.utf8_str());
        if(m_world) {DoConnect(m_lastHostPort);return;}
        wxString hp=wxGetTextFromUser(wxT("Enter host:port"),wxT("Connect to MUD"),m_lastHostPort,this);
        if(hp.IsEmpty())return;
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
        m_doc->SetSocket(nullptr);
        UnbindTransport();
        m_pollTimer.Stop();
        UpdateStatus();
    }
private:

    void OnSocketEvent(wxSocketEvent & ev) {
        wxSocketBase * sock = ev.GetSocket();
        if (sock != m_socket) return;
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
                m_doc->SetSocket(nullptr);
                UnbindTransport();
                m_pollTimer.Stop();
                UpdateStatus();
                break;
            default:
                break;
        }
    }

    void UpdateStatus() {
        UpdateMenus();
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
        {
            try {
                auto &document=CurrentDocument();
                BindDocument(document);
                document.m_bNoEcho=m_doc->m_bNoEcho;
                const wxScopedCharBuffer utf8=line.utf8_str();
                document.m_bOmitFromCommandHistory=false;
                document.m_iExecutionDepth=0;
                CString command(utf8.data(),static_cast<int>(utf8.length()));
                document.Execute(document.m_bTranslateBackslashSequences?FixupEscapeSequences(command):command);
            }catch(CException *e){wxMessageBox(wxString::FromUTF8(e->what()),wxT("Send"),wxOK|wxICON_ERROR,this);e->Delete();}
             catch(const std::exception &e){wxMessageBox(wxString::FromUTF8(e.what()),wxT("Send"),wxOK|wxICON_ERROR,this);}
        }
        m_input->Clear();
        m_input->SetFocus();
    }

    std::map<std::string,wxWeakRef<wxTextCtrl>> m_notepads;
    std::unique_ptr<mushworld::WorldOptions> m_world;
    std::unique_ptr<CXMLparser> m_worldTree;
    std::unique_ptr<mushworld::WorldOptions> m_session;
    std::string m_wireOutput;
    std::size_t m_wireOffset=0;
    bool m_transportFailed=false;
    wxString m_worldPath;
    OutputPane *         m_output{nullptr};
    wxTextCtrl *         m_input{nullptr};
    wxSocketClient *     m_socket{nullptr};
    SegmentedStatusBar * m_status{nullptr};
    AnsiParser     m_parser;        // server-side ANSI parser (color)
    std::unique_ptr<CMUSHclientDoc> m_doc{new CMUSHclientDoc};           // upstream IAC/TELNET state machine
    wxString             m_lastHostPort;  // remember last destination
    wxTimer              m_pollTimer{this, ID_PollTimer};
    wxTimer              m_commandTimer{this, ID_CommandTimer};

public:
    // Pulled out of OnSocketEvent so the poll-timer path can call it.
    void DisplayReceived(char *buf, std::size_t size) {
        const std::size_t textSize = m_doc->FilterTelnet(buf, size);
        m_parser.Feed(buf, textSize, [this](std::vector<AnsiSpan> &&spans) {
            m_output->AppendStyledLine(std::move(spans));
        });
    }

    // wxMotif on Solaris 7 doesn't fire wxSOCKET_INPUT events reliably;
    // we drive reads off m_pollTimer at 50ms instead.
    void DrainSocket() {
        if (!m_socket || !m_socket->IsConnected()) return;
        bool received=false;
        for (;;) {
            char buf[4096];
            m_socket->Read(buf, sizeof(buf));
            const std::size_t n = m_socket->LastCount();
            if (n == 0) break;
            if(!received)m_output->BatchBegin();
            received=true;
            DisplayReceived(buf, n);
            if (n < sizeof(buf)) break;
        }
        if(received) {
            m_output->BatchEnd();
            m_output->SetPendingLine(m_parser.Pending());
        }

        // DEBUG: dump IAC counters whenever they change. Goes to stderr
        // so the framebuffer isn't polluted; tail /tmp/mushmot.out on
        // the target. Verifies upstream telnet_phases.cpp's state
        // machine is actually firing on negotiating MUDs.
        static long s_lastDO = -1, s_lastDONT = -1, s_lastWILL = -1,
                    s_lastWONT = -1, s_lastSB = -1;
        if (m_doc->m_nCount_IAC_DO   != s_lastDO   ||
            m_doc->m_nCount_IAC_DONT != s_lastDONT ||
            m_doc->m_nCount_IAC_WILL != s_lastWILL ||
            m_doc->m_nCount_IAC_WONT != s_lastWONT ||
            m_doc->m_nCount_IAC_SB   != s_lastSB) {
            std::fprintf(stderr,
                "[doc] IAC counters: DO=%ld DONT=%ld WILL=%ld WONT=%ld SB=%ld; phase=%d\n",
                m_doc->m_nCount_IAC_DO, m_doc->m_nCount_IAC_DONT,
                m_doc->m_nCount_IAC_WILL, m_doc->m_nCount_IAC_WONT,
                m_doc->m_nCount_IAC_SB, m_doc->m_phase);
            s_lastDO   = m_doc->m_nCount_IAC_DO;
            s_lastDONT = m_doc->m_nCount_IAC_DONT;
            s_lastWILL = m_doc->m_nCount_IAC_WILL;
            s_lastWONT = m_doc->m_nCount_IAC_WONT;
            s_lastSB   = m_doc->m_nCount_IAC_SB;
        }
        if (m_socket->IsDisconnected()) {
            m_output->AppendLine(wxT("--- connection lost ---"));
            m_socket->Destroy();
            m_socket = nullptr;
            m_doc->SetSocket(nullptr);
            UnbindTransport();
            m_pollTimer.Stop();
            UpdateStatus();
        }
    }
    void OnPollTimer(wxTimerEvent &) {
        DrainSocket();PumpWire();
        if(m_transportFailed) {
            m_output->AppendLine(wxT("--- socket write failed ---"));
            DoDisconnect();
        }
    }

private:
    wxDECLARE_EVENT_TABLE();
};

wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
    EVT_TEXT_ENTER(ID_Input_Send,  MainFrame::OnInputEnter)
    EVT_SOCKET(ID_Socket,          MainFrame::OnSocketEvent)
    EVT_TIMER(ID_PollTimer,        MainFrame::OnPollTimer)
    EVT_TIMER(ID_CommandTimer,     MainFrame::OnCommandTimer)
wxEND_EVENT_TABLE()

// ─────────────────────────────────────────────────────────────────────
// Solaris startup compatibility is shared with the native core regressions.
#include "../solaris/startup.h"

// ─────────────────────────────────────────────────────────────────────
// App
// ─────────────────────────────────────────────────────────────────────

class MushApp : public wxApp {
    wxString m_startWorld;
public:
    void OnInitCmdLine(wxCmdLineParser &parser) override {
        wxApp::OnInitCmdLine(parser);
        parser.AddParam(wxT("world file"),wxCMD_LINE_VAL_STRING,wxCMD_LINE_PARAM_OPTIONAL);
    }
    bool OnCmdLineParsed(wxCmdLineParser &parser) override {
        if(!wxApp::OnCmdLineParsed(parser))return false;
        if(parser.GetParamCount())m_startWorld=parser.GetParam(0);
        return true;
    }
    bool OnInit() override {
        std::fprintf(stderr, "[wx] App::OnInit entered\n");
        if (!wxApp::OnInit()) {
            std::fprintf(stderr, "[wx] base OnInit returned false\n");
            return false;
        }
        CException::reporter=[](const char *text){wxMessageBox(wxString::FromUTF8(text),wxT("MUSHclient"),wxOK|wxICON_ERROR);};
        wxSocketBase::Initialize();
        std::fprintf(stderr, "[wx] base OnInit OK; creating MainFrame\n");
        MainFrame * f = new MainFrame();
        std::fprintf(stderr, "[wx] MainFrame ctor returned; calling Show\n");
        f->Show(true);
        std::fprintf(stderr, "[wx] Show returned; entering event loop\n");

        if(!m_startWorld.IsEmpty()&&!f->OpenWorld(m_startWorld)) {f->Destroy();return false;}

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
