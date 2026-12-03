// Exercise original alias APIs through Lua and the original command evaluator.
#pragma once
static void testAliasApi(){
    WorldOptions doc;BindLuaCallbacks(doc);std::string error,wire;
    doc.onScriptError=[&](const CString &text){error=text.str();};
    doc.onPacket=[&](const std::string &text){wire+=text;};
    doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_pSocket=&doc;doc.m_display_my_input=false;
    doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
    require(!doc.m_ScriptEngine->CreateScriptEngine(),"alias API engine");
    auto run=[&](const char *code){if(doc.m_ScriptEngine->Parse(code,"Original alias API regression"))
        throw std::runtime_error("Alias API: "+error);};
    run(R"lua(
local f=alias_flag
assert(GetAliasList()==nil and IsAlias('missing')==error_code.eAliasNotFound)
assert(GetAliasInfo('missing',1)==nil and GetAliasOption('missing','enabled')==nil)
assert(AddAlias('bad name','x','y',f.Enabled)==error_code.eInvalidObjectLabel)
assert(AddAlias('empty','','y',f.Enabled)==error_code.eAliasCannotBeEmpty)
assert(AddAlias('badregexp','(','y',f.Enabled+f.RegularExpression)==error_code.eBadRegularExpression)
assert(AddAlias('first','go *','walk %1',f.Enabled+f.IgnoreAliasCase)==0)
assert(AddAlias('first','x','y',f.Enabled)==error_code.eAliasAlreadyExists)
assert(IsAlias(' FIRST ')==0)
local code,match,send,flags,script=GetAlias('FIRST')
assert(code==0 and match=='go *' and send=='walk %1' and flags==f.Enabled+f.IgnoreAliasCase and script=='')
assert(#GetAliasList()==1 and GetAliasList()[1]=='first')
assert(GetAliasInfo('first',1)=='go *' and GetAliasInfo('first',6)==true and GetAliasInfo('first',8)==true)
assert(SetAliasOption('first','group','travel')==0 and GetAliasOption('first','group')=='travel')
assert(SetAliasOption('first','sequence','17')==0 and GetAliasInfo('first',20)==17)
assert(SetAliasOption('first','enabled','n')==0 and GetAliasOption('first','enabled')==0)
assert(EnableAlias('FIRST',true)==0 and GetAliasInfo('first',6)==true)
assert(SetAliasOption('first','sequence','10001')==error_code.eOptionOutOfRange)
assert(SetAliasOption('first','regexp','y')==error_code.ePluginCannotSetOption)
assert(SetAliasOption('first','unknown','x')==error_code.eUnknownOption)
assert(SetAliasOption('first','match','')==error_code.eAliasCannotBeEmpty)
assert(SetAliasOption('first','match','move *')==0)
assert(Execute('MOVE north')==0)
assert(GetAliasWildcard('first','1')=='north' and GetAliasInfo('first',101)=='north')
assert(GetAliasInfo('first',11)==1 and GetAliasInfo('first',25)=='MOVE north')
assert(type(GetAliasInfo('first',13))=='number' and GetAliasInfo('first',13)<=os.time())
assert(EnableAliasGroup('',false)==0 and EnableAliasGroup('Travel',false)==0)
assert(EnableAliasGroup('travel',false)==1 and GetAliasInfo('first',6)==false)
assert(DeleteAliasGroup('travel')==1 and DeleteAlias('first')==error_code.eAliasNotFound)
assert(AddAlias('temp','temp','',f.Enabled+f.Temporary)==0 and DeleteTemporaryAliases()==1)
assert(AddAlias('replace','old','old',f.Enabled)==0)
assert(AddAlias('replace','new','new',f.Enabled+f.Replace)==0 and GetAliasInfo('replace',1)=='new')
assert(DeleteAlias('replace')==0 and GetAliasList()==nil)
assert(AddAlias('','unused','',f.Enabled)==0)
local generated=GetAliasList()[1]; assert(generated:match('^%*alias') and DeleteAlias(generated)==0)
assert(AddAlias('capture','^route (?P<direction>north|south)$','',f.Enabled+f.RegularExpression)==0)
assert(Execute('route south')==0 and GetAliasWildcard('capture','direction')=='south')
assert(SetAliasOption('capture','match','(')==error_code.eBadRegularExpression)
assert(GetAliasInfo('capture',1)=='^route (?P<direction>north|south)$')
assert(DeleteAlias('capture')==0)
assert(AddAlias('once','once','',f.Enabled+f.OneShot)==0)
assert(Execute('once')==0 and IsAlias('once')==error_code.eAliasNotFound)
function protected_alias(name,text,wildcards)
  assert(DeleteAlias(name)==error_code.eItemInUse)
  assert(DeleteTemporaryAliases()==0)
  SetVariable('callback',wildcards[1])
end
assert(AddAlias('callback','callback *','',f.Enabled+f.Temporary,'protected_alias')==0)
assert(Execute('callback torch')==0 and GetVariable('callback')=='torch')
assert(GetAliasInfo('callback',10)==1 and GetAliasInfo('callback',27)==true)
assert(DeleteTemporaryAliases()==1)
)lua");
    require(wire=="walk north\r\n","API-created alias uses original wildcard sender");
    PluginImportContext plugin;doc.m_CurrentPlugin=&plugin;
    run("assert(AddAlias('isolated','x','y',alias_flag.Enabled)==0 and IsAlias('isolated')==0)");
    doc.m_CurrentPlugin=nullptr;
    run("assert(IsAlias('isolated')==error_code.eAliasNotFound and GetAliasList()==nil)");
}
