#include "copy_html_line.inc"

string selectedOutputHtml(){
    const auto range=selectedOutputRange();
    if(!range || !telnet)return {};
    auto *pDoc=world.get();
    const CLine *first=pDoc->GetOutputLine(range->first.row+1);
    COLORREF colour1=0,colour2=0;
    if(!first->styleList.IsEmpty())telnet->GetStyleRGB(first->styleList.GetHead(),colour1,colour2);
    const COLORREF defaultBack=colour2;
    COLORREF lastFore=0,lastBack=0;
    bool inSpan=false;
    mushworld::CArchive ar;
#include "copy_html_header.inc"
    for(int row=range->first.row;row<=range->second.row;++row){
        CLine *line=pDoc->GetOutputLine(row+1);
        const int begin=row==range->first.row?range->first.column:0;
        const int end=row==range->second.row?range->second.column:line->len;
        OutputOneLine(telnet.get(),ar,line,begin,end,defaultBack,lastFore,lastBack,inSpan);
        if(range->first.row!=range->second.row)ar.WriteString(ENDLINE);
    }
    if(inSpan)ar.WriteString("</span>");
    ar.WriteString("</font></font></code></pre>" ENDLINE "</td></tr></table>" ENDLINE);
    return ar.str();
}

void copyOutputHtml(){
    if(!canCopyOutput())return;
    const string html=selectedOutputHtml();
    if(!html.empty() && !writeClipboard(html.c_str(),utf8World(),true))message(shell,"The clipboard is busy.");
    XmProcessTraversal(input,XmTRAVERSE_CURRENT);
}
