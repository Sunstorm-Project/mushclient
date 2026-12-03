#pragma once
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <stdexcept>
#include <vector>
#include <strings.h>

using UINT = unsigned int;
using DWORD = std::uint32_t;
using BOOL = int;
using WCHAR = wchar_t;
using LPCTSTR = const char *;
constexpr BOOL TRUE = 1;
constexpr BOOL FALSE = 0;
constexpr UINT MB_ICONINFORMATION = 0x40;
constexpr UINT MB_ICONEXCLAMATION = 0x30;

class CString {
public:
    CString() = default;
    CString(const char * s) : m_str(s ? s : "") {}
    CString(const char * s, int len) : m_str(s ? s : "", static_cast<std::size_t>(len)) {}
    CString(const CString & other) = default;
    CString(CString && other) noexcept = default;
    CString(char ch, int repeat = 1) : m_str(static_cast<std::size_t>(repeat), ch) {}
    explicit CString(const std::string & s) : m_str(s) {}

    CString & operator=(const CString &) = default;
    CString & operator=(CString &&) noexcept = default;
    CString & operator=(const char * s) { m_str = s ? s : ""; return *this; }
    CString & operator=(char ch)        { m_str.assign(1, ch); return *this; }

    // Implicit conversion to const char* — matches MFC behaviour.
    operator const char *() const { return m_str.c_str(); }

    // Length / emptiness
    int  GetLength() const noexcept     { return static_cast<int>(m_str.size()); }
    BOOL IsEmpty() const noexcept       { return m_str.empty() ? TRUE : FALSE; }
    void Empty() noexcept               { m_str.clear(); }

    // Indexed access
    char GetAt(int i) const             { return m_str.at(static_cast<std::size_t>(i)); }
    void SetAt(int i, char ch)          { m_str.at(static_cast<std::size_t>(i)) = ch; }
    char operator[](int i) const        { return m_str[static_cast<std::size_t>(i)]; }

    // Substring extraction
    CString Left(int n) const {
        if (n < 0) n = 0;
        if (static_cast<std::size_t>(n) > m_str.size()) n = static_cast<int>(m_str.size());
        return CString(m_str.substr(0, static_cast<std::size_t>(n)));
    }
    CString Right(int n) const {
        if (n < 0) n = 0;
        if (static_cast<std::size_t>(n) > m_str.size()) n = static_cast<int>(m_str.size());
        return CString(m_str.substr(m_str.size() - static_cast<std::size_t>(n)));
    }
    CString Mid(int first) const {
        if (first < 0) first = 0;
        if (static_cast<std::size_t>(first) >= m_str.size()) return CString();
        return CString(m_str.substr(static_cast<std::size_t>(first)));
    }
    CString Mid(int first, int count) const {
        if (first < 0) first = 0;
        if (count < 0) count = 0;
        if (static_cast<std::size_t>(first) >= m_str.size()) return CString();
        return CString(m_str.substr(
            static_cast<std::size_t>(first),
            static_cast<std::size_t>(count)));
    }

    // Case
    void MakeUpper() {
        for (char & c : m_str) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    void MakeLower() {
        for (char & c : m_str) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    // Trim — MFC defaults to whitespace
    void TrimLeft() {
        std::size_t i = 0;
        while (i < m_str.size() && std::isspace(static_cast<unsigned char>(m_str[i]))) ++i;
        m_str.erase(0, i);
    }
    void TrimRight() {
        while (!m_str.empty() && std::isspace(static_cast<unsigned char>(m_str.back()))) m_str.pop_back();
    }
    void TrimLeft(char ch) {
        std::size_t i = 0;
        while (i < m_str.size() && m_str[i] == ch) ++i;
        m_str.erase(0, i);
    }
    void TrimRight(char ch) {
        while (!m_str.empty() && m_str.back() == ch) m_str.pop_back();
    }

    void TrimLeft(const char *chars) { m_str.erase(0, m_str.find_first_not_of(chars)); }
    void TrimRight(const char *chars) {
        auto last=m_str.find_last_not_of(chars);
        if(last==std::string::npos) m_str.clear(); else m_str.erase(last+1);
    }
    int Remove(char ch) {
        auto size=m_str.size(); m_str.erase(std::remove(m_str.begin(),m_str.end(),ch),m_str.end());
        return static_cast<int>(size-m_str.size());
    }

    // Find — MFC returns -1 on miss, position otherwise
    int Find(char ch) const {
        auto p = m_str.find(ch);
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    int Find(char ch, int start) const {
        auto p = m_str.find(ch, static_cast<std::size_t>(start));
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    int Find(const char * sub) const {
        auto p = m_str.find(sub);
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    int Find(const char * sub, int start) const {
        auto p = m_str.find(sub, static_cast<std::size_t>(start));
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    int ReverseFind(char ch) const {
        auto p = m_str.rfind(ch);
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }
    // FindOneOf — MFC's "find first char that's in the set". Maps
    // to std::string::find_first_of.
    int FindOneOf(const char * cset) const {
        auto p = m_str.find_first_of(cset);
        return p == std::string::npos ? -1 : static_cast<int>(p);
    }

    // Replace — MFC returns count of replacements made
    int Replace(char from, char to) {
        int n = 0;
        for (char & c : m_str) if (c == from) { c = to; ++n; }
        return n;
    }
    int Replace(const char * from, const char * to) {
        if (!from || !*from) return 0;
        int n = 0;
        std::size_t flen = std::strlen(from);
        std::size_t tlen = to ? std::strlen(to) : 0;
        std::size_t pos = 0;
        while ((pos = m_str.find(from, pos)) != std::string::npos) {
            m_str.replace(pos, flen, to ? to : "");
            pos += tlen;
            ++n;
        }
        return n;
    }

    // Comparison
    int  Compare(const char * s) const          { return std::strcmp(m_str.c_str(), s ? s : ""); }
    int  CompareNoCase(const char * s) const    { return ::strcasecmp(m_str.c_str(), s ? s : ""); }

    // Format / FormatV — printf-style
    void Format(const char * fmt, ...) {
        std::va_list ap;
        va_start(ap, fmt);
        FormatV(fmt, ap);
        va_end(ap);
    }
    void FormatV(const char * fmt, std::va_list ap) {
        // Solaris 7 vsnprintf may return -1 for a too-small buffer and does
        // not support the C99 nullptr/zero-length size probe.
        std::vector<char> buffer(128);
        for (;;) {
            std::va_list copy;
            va_copy(copy, ap);
            int count = std::vsnprintf(buffer.data(), buffer.size(), fmt, copy);
            va_end(copy);
            if (count >= 0 && static_cast<std::size_t>(count) < buffer.size()) {
                m_str.assign(buffer.data(), static_cast<std::size_t>(count));
                return;
            }
            const std::size_t next = count >= 0 ? static_cast<std::size_t>(count) + 1 : buffer.size() * 2;
            if (next <= buffer.size() || next > buffer.max_size()) throw std::length_error("Formatted string size overflow");
            buffer.resize(next);
        }
    }

    // GetBuffer / ReleaseBuffer — MFC's "give me a writable C string of at
    // least N chars" idiom. Caller must call ReleaseBuffer() after writing,
    // optionally passing the new length (-1 = strlen the result).
    char * GetBuffer(int min_len = 0) {
        if (static_cast<std::size_t>(min_len) > m_str.size())
            m_str.resize(static_cast<std::size_t>(min_len));
        return &m_str[0];
    }
    void ReleaseBuffer(int new_len = -1) {
        if (new_len < 0)
            new_len = static_cast<int>(std::strlen(m_str.c_str()));
        m_str.resize(static_cast<std::size_t>(new_len));
    }

    // LoadString — MFC pulls from STRING_TABLE in the .rc file. We don't
    // have those; return FALSE so callers fall through to the constant
    // string they already have inline.
    BOOL LoadString(UINT /*id*/) { return FALSE; }

    // Insert / Delete — direct char-position editing
    int Insert(int pos, const char * s) {
        if (!s) return GetLength();
        if (pos < 0) pos = 0;
        if (static_cast<std::size_t>(pos) > m_str.size()) pos = static_cast<int>(m_str.size());
        m_str.insert(static_cast<std::size_t>(pos), s);
        return GetLength();
    }
    int Insert(int pos, char ch) {
        if (pos < 0) pos = 0;
        if (static_cast<std::size_t>(pos) > m_str.size()) pos = static_cast<int>(m_str.size());
        m_str.insert(m_str.begin() + pos, ch);
        return GetLength();
    }
    int Delete(int pos, int count = 1) {
        if (pos < 0 || static_cast<std::size_t>(pos) >= m_str.size()) return GetLength();
        if (count < 0) count = 0;
        m_str.erase(static_cast<std::size_t>(pos), static_cast<std::size_t>(count));
        return GetLength();
    }

    // Concatenation
    CString & operator+=(const CString & rhs) { m_str += rhs.m_str; return *this; }
    CString & operator+=(const char * rhs)    { m_str += (rhs ? rhs : ""); return *this; }
    CString & operator+=(char ch)             { m_str += ch; return *this; }

    friend CString operator+(char a, const CString & b) {
        CString result; result += a; result += b; return result;
    }
    friend CString operator+(const CString & a, const CString & b) {
        CString r(a); r += b; return r;
    }
    friend CString operator+(const CString & a, const char * b) {
        CString r(a); r += b; return r;
    }
    friend CString operator+(const char * a, const CString & b) {
        CString r(a); r += b; return r;
    }

    // Equality / ordering
    friend bool operator==(const CString & a, const CString & b) { return a.m_str == b.m_str; }
    friend bool operator==(const CString & a, const char * b)    { return a.m_str == (b ? b : ""); }
    friend bool operator==(const char * a, const CString & b)    { return (a ? a : "") == b.m_str; }
    friend bool operator!=(const CString & a, const CString & b) { return !(a == b); }
    friend bool operator!=(const CString & a, const char * b)    { return !(a == b); }
    friend bool operator!=(const char * a, const CString & b)    { return !(a == b); }
    friend bool operator< (const CString & a, const CString & b) { return a.m_str <  b.m_str; }
    friend bool operator<=(const CString & a, const CString & b) { return a.m_str <= b.m_str; }
    friend bool operator> (const CString & a, const CString & b) { return a.m_str >  b.m_str; }
    friend bool operator>=(const CString & a, const CString & b) { return a.m_str >= b.m_str; }

    // Escape hatch for std::-based code
    const std::string & str() const noexcept { return m_str; }
    std::string &       str()       noexcept { return m_str; }

private:
    std::string m_str;
};

#ifdef NDEBUG
#define TRACE(...) ((void)0)
#else
#define TRACE(...) std::fprintf(stderr, __VA_ARGS__)
#endif
#define TRACE1(format, value) TRACE(format, value)

inline int AfxMessageBox(const char * msg, UINT /*type*/ = 0, UINT /*helpid*/ = 0) {
    if (msg) std::fprintf(stderr, "[AfxMessageBox] %s\n", msg);
    return 1;   // IDOK
}
