// Native paragraph storage and notification boundary around the original trigger code.
#include "world.h"
namespace mushworld {
void WorldOptions::CheckMappingFailure(const CString &line){
    if(!m_bMapping||m_strMappingFailure.IsEmpty()||m_strMapList.IsEmpty())return;
    if(m_bMapFailureRegexp){
        if(!mappingFailure||mappingPattern!=m_strMappingFailure||mappingPatternUtf8!=bool(m_bUTF_8)){
            try{
                mappingFailure.reset(regcomp(m_strMappingFailure,m_bUTF_8?PCRE_UTF8:0));
                mappingPattern=m_strMappingFailure;mappingPatternUtf8=m_bUTF_8;
            }catch(CException *e){
                PortMessageBox(TFormat("Error \"%s\" processing mapping failure regular expression \"%s\"",e->what(),(LPCTSTR)m_strMappingFailure));
                e->Delete();m_bMapFailureRegexp=false;mappingFailure.reset();return;
            }
        }
        if(!mushregexp::regexec(mappingFailure.get(),line))return;
    }else if(line!=m_strMappingFailure)return;
    m_strMapList.RemoveTail();
    DrawMappingStatusLine();
}

std::unique_ptr<ParagraphTriggers> WorldOptions::BeginParagraph(CLineList &paragraph) {
    auto result=std::make_unique<ParagraphTriggers>();
    if(paragraph.IsEmpty())return result;
    if(!m_LineList.IsEmpty())throw std::runtime_error("Recursive paragraph processing is not ready");
    struct Restore {
        WorldOptions &doc;CPlugin *plugin;CLine *line;
        ~Restore(){doc.m_LineList.RemoveAll();doc.m_CurrentPlugin=plugin;doc.m_pCurrentLine=line;}
    } restore{*this,m_CurrentPlugin,m_pCurrentLine};
    for(POSITION node=paragraph.GetHeadPosition();node;)m_LineList.AddTail(paragraph.GetNext(node));
    m_pCurrentLine=m_LineList.GetTail();
    POSITION pos,prevpos=m_LineList.GetHeadPosition();int flags=0,iLineCount=0;
    CString &strCurrentLine=result->text;CPaneLine &StyledLine=result->styled;
#include "trigger_assemble.inc"
    if(flags&(NOTE_OR_COMMAND|HORIZ_RULE))return result;
    CheckMappingFailure(strCurrentLine);
    bool bNoLog=!m_bLogOutput,bChangedColour=false;
    m_bLineOmittedFromOutput=false;
#include "trigger_dispatch.inc"
    result->omit=m_bLineOmittedFromOutput;result->noLog=bNoLog;result->changedColour=bChangedColour;
    result->response=strResponse;result->extraOutput=strExtraOutput;
    for(POSITION node=triggerList.GetHeadPosition();node;)result->scripts.AddTail(triggerList.GetNext(node));
    result->deferred.swap(mapDeferredScripts);result->oneShots.swap(mapOneShotItems);
#include "output_logging.inc"
    return result;
}
void WorldOptions::LogNoteParagraph(CLineList &logLines){
    POSITION pos=nullptr,prevpos=logLines.GetHeadPosition();int flags=COMMENT;
    CString strCurrentLine;
    for(POSITION item=prevpos;item;){CLine *line=logLines.GetNext(item);strCurrentLine+=CString(line->text,line->len);}
#include "note_logging.inc"
}
void WorldOptions::FinishParagraph(ParagraphTriggers &result) {
    struct Restore {
        WorldOptions &doc;CPlugin *plugin;bool inScript;
        ~Restore(){doc.m_CurrentPlugin=plugin;doc.m_bInSendToScript=inScript;}
    } restore{*this,m_CurrentPlugin,m_bInSendToScript};
    CString &strExtraOutput=result.extraOutput,&strCurrentLine=result.text;
    CPaneLine &StyledLine=result.styled;CTriggerList &triggerList=result.scripts;
    OneShotItemMap &mapOneShotItems=result.oneShots;
    POSITION pos;CTrigger *trigger_item;
    if(onFlushOutstandingNotes)onFlushOutstandingNotes();
    if(!strExtraOutput.IsEmpty())DisplayMsg(strExtraOutput,strExtraOutput.GetLength(),COMMENT);
    const auto pluginRemoved=[this](CPlugin *plugin){
        return plugin && std::find(m_PluginList.begin(),m_PluginList.end(),plugin)==m_PluginList.end();
    };
    m_bInSendToScript=false;
    for(const auto &deferred:result.deferred){
        if(pluginRemoved(deferred.pWhichPlugin))continue;
        int depth=m_iExecutionDepth;m_iExecutionDepth=0;
        m_iCurrentActionSource=eTriggerFired;m_CurrentPlugin=deferred.pWhichPlugin;
        if(auto *engine=GetScriptEngine())engine->SetTriggerStyleRuns(StyledLine);
        SendTo(eSendToScriptAfterOmit,deferred.sScriptText.c_str(),false,false,deferred.sScriptSource.c_str(),"",strExtraOutput);
        m_iCurrentActionSource=eUnknownActionSource;m_iExecutionDepth=depth;
    }
#include "trigger_named_scripts.inc"
    m_bInSendToScript=true;
    // A deferred or named script can unload the owner of a queued one-shot.
    mapOneShotItems.remove_if([&](const auto &item){return pluginRemoved(item.pWhichPlugin);});
#include "trigger_one_shots.inc"
}
}
