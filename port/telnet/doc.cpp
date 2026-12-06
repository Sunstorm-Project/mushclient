// port/telnet/doc.cpp — bodies for the CMUSHclientDoc methods that
// upstream telnet_phases.cpp calls but doesn't define, plus the
// ON_PLUGIN_* string constants telnet_phases.cpp references and the
// port-side helper functions stdafx.h forward-declares.
//
// Plugin callbacks cross into the native world's original dispatcher when
// attached. Wire methods use the native transport. Incoming MXP entity
// definitions and references share the active world's custom entity map.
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

}

CMUSHclientDoc::~CMUSHclientDoc() {
    DELETE_LIST(m_ActiveTagList);
    readyLines.clear();currentLine.reset();
    // Output can outlive its parser. Detach any actions still held by styles.
    for (POSITION pos = m_ActionList.GetHeadPosition(); pos;)
        m_ActionList.GetNext(pos)->m_pDoc = nullptr;
    if(m_bCompressInitOK)inflateEnd(&m_zCompress);
    std::free(m_CompressInput);
    std::free(m_CompressOutput);
}

void CMUSHclientDoc::TransferActionsTo(CMUSHclientDoc &next) {
    while (!m_ActionList.IsEmpty()) {
        CAction *action = m_ActionList.GetHead();
        next.m_ActionList.AddTail(action);
        m_ActionList.RemoveHead();
        action->m_pDoc = &next;
    }
}

void CMUSHclientDoc::Receive(const char *data,std::size_t size){
    while(size&&!m_bReceiveFailed){char buffer[COMPRESS_BUFFER_LENGTH];int count=std::min<std::size_t>(4096,size);
        std::memcpy(buffer,data,count);ReceivePacket(buffer,count);data+=count;size-=count;}
}
void CMUSHclientDoc::ReceivePacket(char *buff,int count){
#include "mccp_receive.inc"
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
    for (char *p=data; size>0; ++p,--size) {
        unsigned char c = static_cast<unsigned char>(*p);
        // A CRLF may straddle socket reads or MCCP output buffers.
        if(pendingReturnLine>=0){
            if(c!='\n' && m_pCurrentLine->m_nLineNumber==pendingReturnLine){
#include "clear_returned_line.inc"
            }
            pendingReturnLine=-1;
        }
        if(m_phase>=HAVE_MXP_ELEMENT && m_phase<=HAVE_MXP_ENTITY &&
           (c=='\n' || c=='\r' || c==27 || c==IAC)){
            MXP_unterminated_element(c==IAC?"got <IAC>":c==27?"got <ESC>":"got <NEWLINE>");
            m_phase=NONE;
        }
        switch (m_phase) {
            case HAVE_MXP_ELEMENT:Phase_MXP_ELEMENT(c);continue;
            case HAVE_MXP_COMMENT:Phase_MXP_COMMENT(c);continue;
            case HAVE_MXP_QUOTE:Phase_MXP_QUOTE(c);continue;
            case HAVE_MXP_ENTITY:Phase_MXP_ENTITY(c);continue;
            case NONE:
                if (c == IAC) {
                    m_phase = HAVE_IAC;
                    continue;
                }
                if(displayEnabled && m_bMXP){
                    if(c=='\n' && !m_bPuebloActive){if(!MXP_Open())MXP_CloseOpenTags();MXP_mode_change(-1);}
                    if((MXP_Open() || MXP_Secure()) && (c=='<' || c=='&')){
                        m_strMXPstring.Empty();m_phase=c=='<'?HAVE_MXP_ELEMENT:HAVE_MXP_ENTITY;continue;
                    }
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

            case HAVE_COMPRESS: Phase_COMPRESS(c); continue;
#include "mccp_transition.inc"
        }
        data[written++] = static_cast<char>(c);
        if(displayEnabled){DisplayProtocolByte(c);DispatchDisplayLines();}
        else m_cLastChar=static_cast<char>(c);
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
    const int height = nawsHeight;
    const unsigned char payload[]={
        static_cast<unsigned char>((iNewWidth>>8)&0xff),
        static_cast<unsigned char>(iNewWidth&0xff),
        static_cast<unsigned char>((height>>8)&0xff),
        static_cast<unsigned char>(height&0xff),
    };
    std::string frame={char(IAC),char(SB),char(TELOPT_NAWS)};
    for(unsigned char byte:payload){
        frame+=char(byte);
        if(byte==IAC)frame+=char(IAC);
    }
    frame+=char(IAC);
    frame+=char(SE);
    SendPacket(frame.data(),frame.size());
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
enum {DBG_NONE,DBG_ERROR,DBG_WARNING,DBG_INFO,DBG_ALL};
#include "../../version.h"
#include "Color.h"
#include "mxp_receive.inc"
#include "mxp_format.inc"
#include "pueblo_constants.inc"

void CMUSHclientDoc::MXP_error(int level,int number,const CString &message){
    if(level==DBG_ERROR){++mxpErrors;MXP_Restore_Mode();}
    if(onMxpDiagnostic)onMxpDiagnostic(level,number,message);
}

void CMUSHclientDoc::MXP_collected_element(){
    m_strMXPstring.TrimLeft();m_strMXPstring.TrimRight();
    if(m_strMXPstring.Left(1)=="/"){MXP_EndTag(m_strMXPstring.Mid(1));return;}
    bool secure=MXP_Secure();
    MXP_Restore_Mode();
    if(m_strMXPstring.Left(1)=="!"){
        CString text=m_strMXPstring.Mid(1),kind,name;
        GetWord(kind,text);kind.MakeLower();
        if(kind=="el" || kind=="element" || kind=="at" || kind=="attlist"){
            if(!secure){MXP_error(DBG_ERROR,errMXP_DefinitionWhenNotSecure,"Element definition outside secure mode");return;}
            GetWord(name,text);
            if(!IsValidName(name)){MXP_error(DBG_ERROR,errMXP_InvalidElementName,name);return;}
            if(kind=="el" || kind=="element")DefineMxpElement(name,text);
            else ExtendMxpAttributes(name,text);
            return;
        }
        if(kind=="en" || kind=="entity"){
            if(!secure){MXP_error(DBG_ERROR,errMXP_DefinitionWhenNotSecure,"Entity definition outside secure mode");return;}
            GetWord(name,text);
            if(!IsValidName(name)){MXP_error(DBG_ERROR,errMXP_InvalidEntityName,name);return;}
            MXP_Entity(name,text);return;
        }
        MXP_error(DBG_WARNING,wrnMXP_TagNotImplemented,m_strMXPstring);
        return;
    }
    OpenMxpFormat(m_strMXPstring,secure);
}
static const tMXP_element *findMxpTag(const CString &name){
    const auto *end=std::end(MXP_elements);
    const auto *tag=std::find_if(std::cbegin(MXP_elements),end,
                                 [&](const tMXP_element &entry){return name==entry.pName;});
    return tag==end?nullptr:tag;
}

std::vector<CString> CMUSHclientDoc::MxpElementReport(bool server) const {
    std::vector<CString> lines;
    size_t count=0;
    if(!server){
        for(const auto &tag:MXP_elements){
            if(!tag.pName || !*tag.pName)continue;
            CString line=TFormat("%-25s %3i",tag.pName,tag.iAction);
            if(tag.iFlags&TAG_OPEN)line+=" open";
            if(tag.iFlags&TAG_COMMAND)line+=" empty";
            if(tag.iFlags&TAG_NO_RESET)line+=" no_reset";
            if(tag.iFlags&TAG_NOT_IMP)line+=" not_imp";
            if(tag.pArgs && *tag.pArgs)line+=TFormat(" (%s)",tag.pArgs);
            lines.push_back(std::move(line));
            ++count;
        }
    }else{
        count=mxpElements.size();
        for(const auto &entry:mxpElements){
            const auto &element=*entry.second;
            CString name=entry.first.c_str();
            if(element.open)name+=" open";
            if(element.command)name+=" empty";
            if(element.tagNumber)name+=TFormat(" tag=%i",element.tagNumber);
            if(!element.variable.IsEmpty())name+=TFormat(" flag=%s",(LPCTSTR)element.variable);
            lines.push_back(std::move(name));

            if(!element.attributes.IsEmpty()){
                lines.emplace_back("  Attributes:");
                for(POSITION pos=element.attributes.GetHeadPosition();pos;){
                    const auto *argument=element.attributes.GetNext(pos);
                    if(argument->strName.IsEmpty())
                        lines.push_back(TFormat("    %s=''",(LPCTSTR)argument->strValue));
                    else
                        lines.push_back(TFormat("    %s='%s'",(LPCTSTR)argument->strName,(LPCTSTR)argument->strValue));
                }
            }
            for(const auto &atom:element.atoms){
                CString line=TFormat("  <%s",(LPCTSTR)atom->name);
                for(POSITION pos=atom->arguments.GetHeadPosition();pos;){
                    const auto *argument=atom->arguments.GetNext(pos);
                    if(argument->strName.IsEmpty())
                        line+=TFormat(" %s",(LPCTSTR)argument->strValue);
                    else
                        line+=TFormat(" %s='%s'",(LPCTSTR)argument->strName,(LPCTSTR)argument->strValue);
                }
                line+=">";
                lines.push_back(std::move(line));
            }
            lines.emplace_back("");
        }
    }
    lines.push_back(TFormat("%lu %selement%s.",static_cast<unsigned long>(count),
                            server?"server ":"",count==1?"":"s"));
    return lines;
}

void CMUSHclientDoc::DefineMxpElement(CString name,CString text){
    name.MakeLower();
    if(findMxpTag(name)){
        MXP_error(DBG_ERROR,errMXP_CannotRedefineElement,name);
        return;
    }
    MxpArguments arguments;
    if(BuildArgumentList(arguments,text))return;
    if(GetKeyword(arguments,"delete")){mxpElements.erase(name.str());return;}
    auto element=std::make_shared<MxpElement>();
    element->open=GetKeyword(arguments,"open");
    element->command=GetKeyword(arguments,"empty");
    const CString strArgument=GetArgument(arguments,"",1,false);
#include "mxp_custom_definition.inc"
    if(BuildArgumentList(element->attributes,GetArgument(arguments,"att",2,false)))return;
    // Upstream retains TAG as metadata. Its CSI z handler controls security modes.
    const CString tagText=GetArgument(arguments,"tag",3,true);
    const auto &digits=tagText.str();
    if(!digits.empty() && digits.find_first_not_of("0123456789")==std::string::npos){
        const long number=std::strtol(digits.c_str(),nullptr,10);
        if(number>=20 && number<=99)element->tagNumber=number;
    }
    CString flag=GetArgument(arguments,"flag",4,true);
    if(flag.Left(4)=="set ")flag=flag.Mid(4);
    flag.TrimLeft();flag.TrimRight();flag.Replace(" ","_");
    if(!flag.IsEmpty() && !IsValidName(flag)){
        MXP_error(DBG_ERROR,errMXP_BadVariableName,flag);
        return;
    }
    element->variable=flag;
    if(mxpElements.count(name.str()))MXP_error(DBG_WARNING,wrnMXP_ReplacingElement,name);
    mxpElements[name.str()]=std::move(element);
}

void CMUSHclientDoc::ExtendMxpAttributes(CString name,CString text){
    name.MakeLower();
    auto found=mxpElements.find(name.str());
    if(found==mxpElements.end()){
        MXP_error(DBG_ERROR,errMXP_UnknownElementInAttlist,
            TFormat("Cannot add attributes to undefined MXP element: <%s>",(LPCTSTR)name));
        return;
    }
    MxpArguments additions;
    if(BuildArgumentList(additions,text))return;
    while(!additions.IsEmpty())found->second->attributes.AddTail(additions.RemoveHead());
}

void CMUSHclientDoc::RestoreMxpStyle(const CActiveTag &saved){
    CLineList buffer;
    if(retainedMxpLines)retainedMxpLines(saved.firstLine,buffer);
    for(auto &line:readyLines)if(line->m_nLineNumber>=saved.firstLine)buffer.AddTail(line.get());
    buffer.AddTail(m_pCurrentLine);
    POSITION oldlinepos=nullptr,stylepos=nullptr,linepos=buffer.GetTailPosition();
    CLine *opening=nullptr;CStyle *pStyle=nullptr;POSITION markerPos=nullptr;
    while(linepos&&!opening){
        oldlinepos=linepos;
        auto *line=buffer.GetPrev(linepos);
        for(POSITION pos=line->styleList.GetTailPosition();pos;){
            markerPos=pos;pStyle=line->styleList.GetPrev(pos);
            if((pStyle->iFlags&START_TAG)&&pStyle->pAction==saved.marker){opening=line;break;}
        }
    }
    if(opening){
        CLineList &m_LineList=buffer;
#include "mxp_capture.inc"
        if (saved.link && !saved.link->m_pDoc) {
            CString action = saved.link->m_strAction;
            CString hint = saved.link->m_strHint;
            if (action.IsEmpty()) action = strText;
            else action.Replace("&text;", strText);
            hint.Replace("&text;", strText);

            // Rebind styles that still reference this tag. Nested links keep
            // their own actions, and matching resolved links share an entry.
            CAction *resolved = GetAction(action, hint, saved.link->m_strVariable);
            for (POSITION pos = oldlinepos; pos;) {
                CLine *line = buffer.GetNext(pos);
                for (POSITION style = line->styleList.GetHeadPosition(); style;) {
                    CStyle *run = line->styleList.GetNext(style);
                    if (run->pAction != saved.link) continue;
                    if (resolved) resolved->AddRef();
                    run->pAction->Release();
                    run->pAction = resolved;
                }
            }
            if (resolved) resolved->Release();
        }
        opening->styleList.RemoveAt(markerPos);
        delete pStyle;
        if(onMxpCloseTag)onMxpCloseTag(saved.strName,strText);
        if(!saved.marker->m_strVariable.IsEmpty()){
            CString name="mxp_"+saved.marker->m_strVariable;
            if(onMxpVariable)onMxpVariable(name,strText);
            customEntities->SetAt(name,strText);
            SendToAllPluginCallbacks("OnPluginMXPsetEntity",TFormat("%s=%s",(LPCTSTR)name,(LPCTSTR)strText),false);
        }
    }else if(retainedMxpLines){
        MXP_error(DBG_WARNING,wrnMXP_OpenTagNotInOutputBuffer,
                  TFormat("Opening MXP tag <%s> not found in output buffer",(LPCTSTR)saved.strName));
        return;
    }
    if(const auto *tag=findMxpTag(saved.strName)){
        switch(tag->iAction){
#include "mxp_layout_close.inc"
        }
    }
    RememberStyle(AddStyle(saved.flags,saved.fore,saved.back,0,saved.priorAction));
}

static bool handlesMxpAction(int action){
    switch(action){
    case MXP_ACTION_BOLD:case MXP_ACTION_ITALIC:case MXP_ACTION_UNDERLINE:
    case MXP_ACTION_COLOR:case MXP_ACTION_HIGH:case MXP_ACTION_FONT:
    case MXP_ACTION_H1:case MXP_ACTION_H2:case MXP_ACTION_H3:case MXP_ACTION_H4:
    case MXP_ACTION_H5:case MXP_ACTION_H6:case MXP_ACTION_BR:case MXP_ACTION_RESET:
    case MXP_ACTION_PRE:case MXP_ACTION_BODY:case MXP_ACTION_HEAD:case MXP_ACTION_HTML:
    case MXP_ACTION_TITLE:case MXP_ACTION_SAMP:case MXP_ACTION_CENTER:
    case MXP_ACTION_XCH_PANE:case MXP_ACTION_XCH_PAGE:
    case MXP_ACTION_P:case MXP_ACTION_OL:case MXP_ACTION_UL:case MXP_ACTION_LI:
    case MXP_ACTION_SEND:case MXP_ACTION_HYPERLINK:
    case MXP_ACTION_USER:case MXP_ACTION_PASSWORD:
    case MXP_ACTION_IMG:case MXP_ACTION_IMAGE:
    case MXP_ACTION_AFK:case MXP_ACTION_OPTION:case MXP_ACTION_RECOMMEND_OPTION:
    case MXP_ACTION_HR:case MXP_ACTION_VAR:case MXP_ACTION_VERSION:case MXP_ACTION_SUPPORT:case MXP_ACTION_MXP:return true;
    default:return false;
    }
}

void CMUSHclientDoc::OpenMxpFormat(CString text,bool secure){
    CString name;GetWord(name,text);
    ++mxpTags;
    if(!IsValidName(name)){
        MXP_error(DBG_ERROR,errMXP_InvalidElementName,TFormat("Invalid MXP element name '%s' supplied.",(LPCTSTR)name));
        return;
    }
    name.MakeLower();
    const auto *tag=findMxpTag(name);
    const auto found=mxpElements.find(name.str());
    const auto element=found==mxpElements.end()?nullptr:found->second;
    if(!tag && !element){MXP_error(DBG_ERROR,errMXP_UnknownElement,TFormat("Unknown MXP element: <%s>",(LPCTSTR)name));return;}
    if(!(tag?bool(tag->iFlags&TAG_OPEN):element->open) && !secure){MXP_error(DBG_ERROR,errMXP_ElementWhenNotSecure,TFormat("Secure MXP tag ignored when not in secure mode: <%s>",(LPCTSTR)name));return;}
    MxpArguments ArgumentList;
    if(BuildArgumentList(ArgumentList,text))return;
    if(tag){
#include "mxp_expand_arguments.inc"
    }
    CStyle *prior=m_pCurrentLine->styleList.GetTail();
    const auto flags=prior->iFlags&STYLE_BITS;
    const COLORREF fore=prior->iForeColour,back=prior->iBackColour;
    CAction *priorAction=prior->pAction;
    if(priorAction)priorAction->AddRef();
    auto releaseAction=[](CAction *action){action->Release();};
    std::unique_ptr<CAction,decltype(releaseAction)> keepPrior(priorAction,releaseAction);
    CActiveTag *active=nullptr;
    if(!(tag?bool(tag->iFlags&TAG_COMMAND):element->command)){
        auto saved=std::make_unique<CActiveTag>();
        saved->strName=name;saved->bSecure=secure;saved->bNoReset=tag && (tag->iFlags&TAG_NO_RESET);
        saved->flags=prior->iFlags;saved->fore=prior->iForeColour;saved->back=prior->iBackColour;
        saved->firstLine=m_pCurrentLine->m_nLineNumber;
        saved->marker=new CAction(name);saved->marker->AddRef();
        if(element)saved->marker->m_strVariable=element->variable;
        AddStyle(flags|START_TAG,fore,back,0,saved->marker);
        saved->priorAction=priorAction;
        if(priorAction)priorAction->AddRef();
        active=saved.get();
        m_ActiveTagList.AddTail(saved.get());saved.release();
        const long count=m_ActiveTagList.GetCount();
        if(count%100==0 && count!=mxpLastTagWarning){
            mxpLastTagWarning=count;
            MXP_error(DBG_WARNING,wrnMXP_ManyOutstandingTags,TFormat("Now have %ld outstanding MXP tags",count));
        }
    }
    CStyle *pStyle=AddStyle(flags,fore,back,0,priorAction);
    if(onMxpOpenTag && name!="afk"){
        CString strArgument;
#include "mxp_callback_arguments.inc"
        bool veto=onMxpOpenTag(name,strArgument,ArgumentList);
        pStyle=m_pCurrentLine->styleList.GetTail();
        pStyle->iFlags=flags;pStyle->iForeColour=fore;pStyle->iBackColour=back;
        if(veto){RememberStyle(pStyle);return;}
    }
    if(tag)ApplyMxpAtom(name,ArgumentList,active);
    else {
#include "mxp_custom_apply.inc"
    }
}

void CMUSHclientDoc::ApplyMxpAtom(const CString &name,CArgumentList &ArgumentList,CActiveTag *active){
    const auto *tag=findMxpTag(name);
    CStyle *pStyle=m_pCurrentLine->styleList.GetTail();
    const auto flags=pStyle->iFlags&STYLE_BITS;
    const COLORREF fore=pStyle->iForeColour,back=pStyle->iBackColour;
    CAction *priorAction=pStyle->pAction;
    if(priorAction)priorAction->AddRef();
    auto release=[](CAction *action){action->Release();};
    std::unique_ptr<CAction,decltype(release)> keepPrior(priorAction,release);
    if(!handlesMxpAction(tag->iAction)){MXP_error(DBG_WARNING,wrnMXP_TagNotImplemented,name);return;}
    COLORREF colour1,colour2;GetStyleRGB(pStyle,colour1,colour2);
    CString strArgument,strVariable,strAction,strHint;
    auto SetColour=[this](const CString &colour,COLORREF &value){
        return resolveMxpColour?resolveMxpColour(colour,value):!colour.IsEmpty();
    };
    int actionCode=tag->iAction;
    // The original client accepts Pueblo command links in either MXP mode.
    if(actionCode==MXP_ACTION_HYPERLINK &&
       !GetArgument(ArgumentList,"xch_cmd",0,true).IsEmpty()){
        m_bPuebloActive=true;
        actionCode=MXP_ACTION_SEND;
    }
    switch(actionCode){
    case MXP_ACTION_USER:
    case MXP_ACTION_PASSWORD:{
        const bool password=tag->iAction==MXP_ACTION_PASSWORD;
        const auto result=onMxpLogin?onMxpLogin(password):MxpLoginResult::disabled;
        if(result==MxpLoginResult::sent)
            MXP_error(DBG_INFO,password?infoMXP_PasswordSent:infoMXP_CharacterNameSent,
                password?"Sent password to world.":"Sent character name to world.");
        else if(result==MxpLoginResult::tooLate)
            MXP_error(DBG_WARNING,wrnMXP_PasswordNotSent,"Too many lines sent to MUD - password not sent.");
        else if(password)
            MXP_error(DBG_WARNING,wrnMXP_PasswordRequestedButNotDefined,
                result==MxpLoginResult::disabled?"Password requested but auto-connect not set to MXP.":
                "Password requested but none defined.");
        else
            MXP_error(DBG_WARNING,wrnMXP_CharacterNameRequestedButNotDefined,
                result==MxpLoginResult::disabled?"Character name requested but auto-connect not set to MXP.":
                "Character name requested but none defined.");
        break;
    }
    case MXP_ACTION_IMG:
    case MXP_ACTION_IMAGE:{
        GetKeyword(ArgumentList,"ismap");
        const CString mode=GetArgument(ArgumentList,"xch_mode",0,false);
        if(!mode.IsEmpty()){
            m_bPuebloActive=true;
            if(mode.CompareNoCase("purehtml")==0)m_bSuppressNewline=true;
            else if(mode.CompareNoCase("html")==0)m_bSuppressNewline=false;
        }
        CString url=GetArgument(ArgumentList,"url",0,false);
        if(url.IsEmpty())url=GetArgument(ArgumentList,"src",0,false);
        if(url.IsEmpty())break;
        url+=GetArgument(ArgumentList,"fname",0,false);

        // The original client shows an image as a bracketed link on its own line.
        if(m_pCurrentLine->len)StartNewLine(true,0);
        unsigned short linkFlags=(flags&~ACTIONTYPE)|ACTION_HYPERLINK;
        if(m_bUnderlineHyperlinks)linkFlags|=UNDERLINE;
        if(m_bUseCustomLinkColour)linkFlags=(linkFlags&~COLOURTYPE)|COLOUR_RGB;
        CAction *action = GetAction(url, "", "");
        RememberStyle(AddStyle(linkFlags,m_bUseCustomLinkColour?m_iHyperlinkColour:fore,
            m_bUseCustomLinkColour?colour2:back,0,action));
        action->Release();
        AddToLine(CString("[")+url+"]",0);
        StartNewLine(true,0);
        RememberStyle(AddStyle(flags,fore,back,0,priorAction));
        break;
    }
#include "mxp_format_effects.inc"
    }
    if(active && !m_ActiveTagList.Find(active))active=nullptr;
    if(active && (actionCode==MXP_ACTION_SEND || actionCode==MXP_ACTION_HYPERLINK)){
        // A link expanded at tag close needs its own mutable action while open.
        CAction *action;
        if (strAction.IsEmpty() || strAction.Find("&text;") >= 0 || strHint.Find("&text;") >= 0) {
            action = new CAction(strAction);
            action->m_strHint = strHint;
            action->AddRef();
        } else {
            action = GetAction(strAction, strHint, "");
        }
        if(active->link)active->link->Release();
        active->link=action;
        if(pStyle->pAction)pStyle->pAction->Release();
        action->AddRef();pStyle->pAction=action;
    }
    if(active && !strVariable.IsEmpty())active->marker->m_strVariable=strVariable;
    RememberStyle(m_pCurrentLine->styleList.GetTail());
}
void CMUSHclientDoc::MXP_Off(bool completely){
    if(m_pCurrentLine)InterpretANSIcode(0);
    if(!m_bMXP)return;
    MXP_CloseAllTags();
    m_bInParagraph=false;m_bPreMode=false;m_iListMode=eNoList;m_iListCount=0;
    MXP_error(DBG_INFO,infoMXP_ResetReceived,"MXP reset.");
    if(!completely)return;
    MXP_mode_change(eMXP_open);
    if(m_phase>=HAVE_MXP_ELEMENT && m_phase<=HAVE_MXP_WELCOME)m_phase=NONE;
    MXP_error(DBG_INFO,infoMXP_off,m_bPuebloActive?"Pueblo turned off.":"MXP turned off.");
    m_bMXP=false;m_bPuebloActive=false;m_bSuppressNewline=false;
    if(onMxpWorldEvent)onMxpWorldEvent(false);
    SendToAllPluginCallbacks("OnPluginMXPstop");
}
void CMUSHclientDoc::MXP_On(bool pueblo,bool manual){
    if(m_bMXP)return;
    MXP_error(DBG_INFO,infoMXP_on,pueblo?"Pueblo turned on.":"MXP turned on.");
    if(onMxpWorldEvent)onMxpWorldEvent(true);
    SendToAllPluginCallbacks("OnPluginMXPstart");
    m_bMXP=true;m_iMXPentities=0;mxpErrors=mxpTags=mxpLastTagWarning=0;m_bPuebloActive=pueblo;
    m_bInParagraph=false;m_bPreMode=false;m_iListMode=eNoList;m_iListCount=0;
    if(!manual){MXP_mode_change(eMXP_open);customEntities->RemoveAll();mxpElements.clear();}
}

// Display storage boundary. ANSI semantics, styles, palettes and line ownership
// and text accumulation are upstream. Line allocation/notifications are native.
void CMUSHclientDoc::EnableDisplay() {
    displayEnabled=true;
    m_pLinePositions=this; // Native display storage exists; original Tell tests this sentinel.
    currentLine.reset(new CLine(++m_total_lines,m_nWrapColumn,m_iFlags,m_iForeColour,m_iBackColour,m_bUTF_8));
    m_pCurrentLine=currentLine.get();
    OutputOutstandingLines();
}
void CMUSHclientDoc::ClearOutput(){
    if(!displayEnabled)return;
    readyLines.clear();
    pendingReturnLine=-1;
    m_total_lines=1;
    currentLine.reset(new CLine(m_total_lines,m_nWrapColumn,0,WHITE,BLACK,m_bUTF_8));
    m_pCurrentLine=currentLine.get();
}
void CMUSHclientDoc::ResetOutputTail(long removed,std::unique_ptr<CLine> reopened){
    pendingReturnLine=-1;
    m_total_lines-=removed+(reopened?1:0);
    currentLine=reopened?std::move(reopened):std::make_unique<CLine>(
        m_total_lines,m_nWrapColumn,m_iFlags,m_iForeColour,m_iBackColour,m_bUTF_8);
    m_pCurrentLine=currentLine.get();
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
    CStyle *prior=readyLines.back()->styleList.GetTail();
    if(hardReturn && !(flags&NOTE_OR_COMMAND) && (m_iFlags&ACTIONTYPE) && prior && prior->pAction){
        auto *style=m_pCurrentLine->styleList.GetTail();
        style->pAction=prior->pAction;
        style->pAction->AddRef();
    }
}
void CMUSHclientDoc::DispatchDisplayLines(){
    // The original AddToLine has finished moving styles before this notification.
    // Deliver now, before consuming any later line from the same packet.
    std::vector<std::unique_ptr<CLine>> ready;ready.swap(readyLines);
    for(auto &line:ready){
        DetectPuebloAnnouncement(*line);
        if(onDisplayLine)onDisplayLine(std::move(line));
    }
}
void CMUSHclientDoc::ExpandTab(int flags){
    int i,spaces;
#include "display_tab.inc"
}
void CMUSHclientDoc::DetectPuebloAnnouncement(const CLine &line){
    if(line.flags&(NOTE_OR_COMMAND|HORIZ_RULE))return;
    constexpr size_t prefixLimit=sizeof(PUEBLO_ID_STRING3)-1;
    puebloLine.append(line.text,std::min<size_t>(line.len,prefixLimit-puebloLine.size()));
    if(!line.hard_return)return;
    const CString announcement(puebloLine);
    puebloLine.clear();
    const auto startsWith=[&](const char *text){return announcement.Left(strlen(text)).CompareNoCase(text)==0;};
    const char *version=startsWith(PUEBLO_ID_STRING1)?"1.10":
                        startsWith(PUEBLO_ID_STRING3)?"2.50":
                        startsWith(PUEBLO_ID_STRING2)?"1.0":nullptr;
    if(!version)return;
    if(!puebloDetectionEnabled || !puebloDetectionEnabled() || m_iUseMXP==eNoMXP || m_bPuebloActive){
        MXP_error(DBG_WARNING,wrnMXP_NotStartingPueblo,"Pueblo negotiation is disabled or already active.");
        return;
    }
    CString reply=PUEBLO_REPLY2;
    if(strcmp(version,"1.0")!=0){
        const std::string nonce=puebloNonce?puebloNonce():std::string();
        if(nonce.size()!=32){
            MXP_error(DBG_WARNING,wrnMXP_NotStartingPueblo,"Cannot generate a Pueblo negotiation nonce.");
            return;
        }
        reply=TFormat(PUEBLO_REPLY1,version,nonce.c_str());
    }
    if(onPuebloReply)onPuebloReply(reply);
    MXP_Off(true);
}
void CMUSHclientDoc::DisplayProtocolByte(unsigned char c){
    static constexpr char marker[]=PUEBLO_START;
    if(!puebloMarker.empty()){
        if(!m_bMXP && c==marker[puebloMarker.size()]){
            puebloMarker+=c;
            if(puebloMarker.size()==sizeof(marker)-1){
                puebloMarker.clear();
                MXP_On(true);
                m_iMXP_defaultMode=m_iMXP_mode=eMXP_perm_secure;
            }
            return;
        }
        for(unsigned char previous:puebloMarker)DisplayByte(previous);
        puebloMarker.clear();
    }
    if(c=='<' && !m_bMXP && !m_bPuebloActive && m_iUseMXP!=eNoMXP &&
       puebloDetectionEnabled && puebloDetectionEnabled())puebloMarker="<";
    else DisplayByte(c);
}
void CMUSHclientDoc::DisplayByte(unsigned char c) {
    if(m_pCurrentLine->flags&NOTE_OR_COMMAND){
        if(m_pCurrentLine->len){StartNewLine(true,0);DispatchDisplayLines();}
        SetNewLineColour(0);
    }
    if(c=='\r'){
        if(carriageReturnClearsLine && carriageReturnClearsLine())
            pendingReturnLine=m_pCurrentLine->m_nLineNumber;
        return;
    }
    if(c=='\a'){if(onBell)onBell();return;}
    if(m_bInParagraph){
        if(c=='\t')c=' ';
        if(c==' ' || c=='\n'){
            const int flags=0;
            switch(c){
#include "mxp_paragraph.inc"
            }
            return;
        }
    }
    if(c=='\t'){ExpandTab(0);return;}
    m_cLastChar=static_cast<char>(c);
    if(c=='\n'){if(!m_bMXP || !m_bSuppressNewline)StartNewLine(true,0);return;}
    char text[]={static_cast<char>(c),0};AddToLine(text,0);
}

// Native display service for original Note/Tell. The saved ANSI state and
// AddToLine/wrapping remain original; notes do not enter Telnet/MXP phases.
#include "note_hyperlink.inc"
void CMUSHclientDoc::DisplayMsg(LPCTSTR lpszText,int size,int flags) {
    if(!displayEnabled)return;
    if(flags==HORIZ_RULE){
        if(m_pCurrentLine->len){
            StartNewLine(true,0);
            DispatchDisplayLines();
        }
        m_pCurrentLine->flags=HORIZ_RULE;
        StartNewLine(true,0);
        DispatchDisplayLines();
        if(onDisplayChanged)onDisplayChanged();
        return;
    }
    if(!(flags&NOTE_OR_COMMAND))throw std::runtime_error("MUD input must use FilterTelnet");
    CString strOriginalText;
#include "note_message_prefix.inc"
    DispatchDisplayLines();
    for(int index=0;index<size;++index){
        unsigned char c=static_cast<unsigned char>(lpszText[index]);
        switch(c){
        case '\n':
            m_iNoteStyle=NORMAL;
            StartNewLine(true,flags);SetNewLineColour(flags);break;
        case '\r':case 27:break;
        case '\a':if(onBell)onBell();break;
        case '\t':ExpandTab(flags);break;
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
    m_bReceiveFailed=true;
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
    CString text;
    text.FormatV(fmt,ap);
    va_end(ap);
    return text;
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
