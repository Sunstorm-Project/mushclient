// Existing bring-up ANSI view adapter, moved from the previous shell.
// Replace with the original MUSHclient line/style model as that port lands.
#pragma once
#include <string>
#include <vector>
#include <cstdlib>
#include <utility>
struct AnsiSpan {std::string text;int fg=7;bool bold=false;};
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
            span.text = m_cur;
            span.fg   = m_fgIndex;
            span.bold = m_bold;
            out.push_back(std::move(span));
        }
        return out;
    }

private:
    void Flush() {
        if (m_cur.empty()) return;
        AnsiSpan span;
        span.text = m_cur;
        span.fg   = m_fgIndex;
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
