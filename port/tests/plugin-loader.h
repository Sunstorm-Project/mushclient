// Credential-free original XML plugin loader/lifecycle regression.
#pragma once
#include <sys/stat.h>
static void testPluginLoader(){
    char folder[]="/tmp/mush-plugins-XXXXXX";require(mkdtemp(folder)!=nullptr,"plugin fixture directory");
    struct Files {
        std::string folder;std::vector<std::string> names;
        ~Files(){for(const auto &name:names)unlink(name.c_str());rmdir((folder+"/state").c_str());rmdir(folder.c_str());}
    } files{folder,{}};
    auto write=[&](const std::string &name,const std::string &text){std::string path=files.folder+"/"+name;
        files.names.push_back(path);std::ofstream out(path);out<<text;require(bool(out),"plugin fixture write");return path;};
    const CString oldPlugins=App.m_strPluginsDirectory,oldState=App.m_strDefaultStateFilesDirectory,oldWorlds=App.m_strDefaultWorldFileDirectory;
    struct Preferences {CString plugins,state,worlds;~Preferences(){App.m_strPluginsDirectory=plugins;App.m_strDefaultStateFilesDirectory=state;App.m_strDefaultWorldFileDirectory=worlds;}} prefs{oldPlugins,oldState,oldWorlds};
    App.m_strPluginsDirectory=(files.folder+"/").c_str();App.m_strDefaultStateFilesDirectory=(files.folder+"/state/").c_str();App.m_strDefaultWorldFileDirectory=(files.folder+"/").c_str();
    {
        char cwd[PATH_MAX];
        require(getcwd(cwd,sizeof cwd)!=nullptr,"capture the plugin test working directory");
        require(chdir(files.folder.c_str())==0,"enter the fresh plugin test directory");
        struct RestoreDirectory {
            const char *cwd;
            CString state;
            ~RestoreDirectory(){App.m_strDefaultStateFilesDirectory=state;chdir(cwd);}
        } restore{cwd,App.m_strDefaultStateFilesDirectory};
        App.m_strDefaultStateFilesDirectory="./state/";
        const char *worldID="aa0011223344556677889900";
        const char *pluginID="bb0011223344556677889900";
        const auto include=[](const char *command){
            return std::string("<muclient><aliases><alias name='external' match='travel *' enabled='y'><send>")+
                command+" %1</send></alias></aliases></muclient>";
        };
        write("Routes.xml",include("walk"));
        write("Persistent.xml",R"xml(<muclient>
          <plugin name="Persistent" id="bb0011223344556677889900" language="Lua" save_state="y"/>
          <script>function OnPluginSaveState() SetVariable('checkpoint','world save') end</script>
        </muclient>)xml");
        const std::string source=write("source.mcl",R"xml(<muclient>
          <include name="$WORLDDIR\Routes.xml"/>
          <world defaults="y" name="Linked world" id="aa0011223344556677889900"/>
          <include name="$PLUGINSDEFAULTDIR\Persistent.xml" plugin="y"/>
        </muclient>)xml");
        const std::string saved=files.folder+"/saved.mcl";
        files.names.push_back(saved);
        files.names.push_back(files.folder+"/state/"+worldID+"-"+pluginID+"-state.xml");
        auto openWorld=[](WorldOptions &world,const std::string &path){
            BindLuaCallbacks(world);
            world.m_nativePathName=path.c_str();
            CFile input(path.c_str(),CFile::modeRead);
            CArchive archive(&input,CArchive::load);
            world.Serialize_World_XML(archive);
            for(const auto &message:world.errors)std::fprintf(stderr,"%s\n",message.c_str());
            require(world.errors.empty(),"load linked world without include warnings");
        };
        {
            WorldOptions world;
            openWorld(world,source);
            CPlugin *plugin=world.GetPlugin(pluginID);
            require(plugin && world.GetAliasMap().GetCount()==1,"load external alias and stateful plugin");
            CFile output(saved.c_str(),CFile::modeWrite|CFile::modeCreate);
            CArchive archive(&output,CArchive::store);
            world.Serialize_World_XML(archive);
            archive.Flush();
            output.Close();
            require(access(files.names.back().c_str(),F_OK)==0,"world save writes plugin state before close");
            plugin->m_bSaveState=false; // Isolate the state produced by document serialization.
        }
        std::ifstream disk(saved);
        std::string contents((std::istreambuf_iterator<char>(disk)),std::istreambuf_iterator<char>());
        require(contents.find(R"($WORLDDIR\Routes.xml)")!=std::string::npos &&
                contents.find("Persistent.xml")!=std::string::npos && contents.find("travel *")==std::string::npos,
                "world retains external references without embedding included alias");
        write("Routes.xml",include("ride"));
        WorldOptions reopened;
        openWorld(reopened,saved);
        CPlugin *plugin=reopened.GetPlugin(pluginID);
        CVariable *checkpoint=nullptr;
        require(plugin && plugin->m_VariableMap.Lookup("checkpoint",checkpoint) && checkpoint->strContents=="world save",
                "world reopen restores state written by plugin save callback");
        std::string wire;
        reopened.onPacket=[&](const std::string &packet){wire+=packet;};
        reopened.m_iConnectPhase=eConnectConnectedToMud;
        reopened.m_pSocket=&reopened;
        require(reopened.Execute("travel west")==eOK && wire=="ride west\r\n","reopened world executes updated external alias");
    }
    std::string notes,error;WorldOptions doc;BindLuaCallbacks(doc);
    doc.onTell=[&](const CString &text){notes+=text.str();};doc.onScriptError=[&](const CString &text){error=text.str();};
    {CScriptEngine empty(doc);require(!empty.CreateScriptEngine(),"empty plugin list engine");
     require(!empty.Parse("assert(GetPluginList()==nil and GetPluginInfo('missing',1)==nil)","Empty plugin results"),"original empty plugin results");}
    const std::string id="abcdef000000000000000001";
    const std::string state=files.folder+"/state/"+doc.m_strWorldID.str()+"-"+id+"-state.xml";files.names.push_back(state);
    {std::ofstream out(state);out<<"<muclient><variables><variable name='persist'>restored &amp; ready</variable></variables></muclient>";}
    write("helper.xml","<muclient><variables><variable name='helper'>included</variable></variables><script><![CDATA[helper_loaded=true]]></script></muclient>");
    const std::string plugin=write("first.xml",R"xml(<muclient>
<plugin name='First_Plugin' id='ABCDEF000000000000000001' language='Lua' sequence='-10' save_state='y' version='1.25' requires='5.0'><description>original description</description></plugin>
<include name='$PLUGINDIR/helper.xml'/>
<aliases><alias name='plug' match='plug *' enabled='y' script='on_alias'/></aliases>
<triggers><trigger name='plugin_trigger' match='Plugin: *' enabled='y' script='on_trigger'/></triggers>
<timers><timer name='plugin_timer' enabled='y' active_closed='y' second='1' script='on_timer'/></timers>
<script><![CDATA[
assert(helper_loaded and GetVariable('helper')=='included')
assert(ArrayCreate('lifecycle')==0 and ArraySet('lifecycle','value','plugin arrays survive finalizers')==0)
array_finalizer=newproxy(true)
getmetatable(array_finalizer).__gc=function() Note(ArrayGet('lifecycle','value')) end
function OnPluginInstall() assert(GetVariable('persist')=='restored & ready'); Note('installed-first') end
function OnPluginListChanged() SetVariable('list_changed','yes') end
function OnPluginClose() assert(ArrayGet('lifecycle','value')=='plugin arrays survive finalizers'); Note('closed-first-'..GetVariable('persist')) end
function OnPluginSaveState() SetVariable('saved','state & <torch>') end
function on_alias(name,text,wildcards) SetVariable('alias_result',wildcards[1]) end
function on_trigger(name,text,wildcards,styles) SetVariable('trigger_result',wildcards[1]) end
function on_timer(name) SetVariable('timer_result',name) end
function OnPluginEnable() SetVariable('enabled_callback','yes') end
function OnPluginDisable() SetVariable('disabled_callback','yes') end
function OnPluginBroadcast(n,id,name,text) SetVariable('broadcast',n..':'..id..':'..name..':'..text) end
api={echo=function(...) return ... end}
function broken_api() error('PLUGIN_API_ERROR') end
function table_api() return {} end
function identity_api() return GetPluginID(),GetPluginName() end
function caller_api() return GetPluginInfo(GetPluginID(),23) end
function self_api()
  local id=GetPluginID(); local before=GetPluginInfo(id,23)
  local code,caller=CallPlugin(id,'caller_api'); assert(code==0 and caller==id and GetPluginInfo(id,23)==before)
  local t={}; local code,result=CallPlugin(id,'api.echo',t); assert(code==0 and result==t); return true
end
]]></script></muclient>)xml");
    doc.InternalLoadPlugin(plugin.c_str());
    doc.PluginListChanged();
    require(doc.m_CurrentPlugin==nullptr&&doc.m_PluginList.size()==1&&doc.m_ownedPlugins.size()==1,"original plugin load owns exactly one context");
    CPlugin *first=doc.m_PluginList.front();
    require(first->m_strID==id.c_str()&&first->m_strLanguage=="lua"&&first->m_iSequence==-10&&first->m_dVersion==1.25,
        "original plugin identity version and sequence metadata");
    require(first->m_strDescription=="original description"&&first->m_strDirectory==(files.folder+"/").c_str(),"plugin description and native source directory");
    require(notes.find("installed-first")!=std::string::npos&&first->m_ScriptEngine&&first->m_nativeScriptOwner,
        "original install callback after state restoration and script setup");
    auto value=[&](CPlugin *which,const char *name){CVariable *variable=nullptr;return which->m_VariableMap.Lookup(name,variable)?variable->strContents:CString();};
    require(value(first,"persist")=="restored & ready"&&value(first,"list_changed")=="yes"&&doc.m_VariableMap.IsEmpty(),"plugin state and callbacks are isolated from world variables");
    {
        first->m_tDateWritten=CTime(2020,2,29,12,34,56);
        CScriptEngine caller(doc);require(!caller.CreateScriptEngine(),"plugin API caller engine");
        require(!caller.Parse(R"lua(
local id='abcdef000000000000000001'
assert(GetPluginID()=='' and GetPluginName()=='')
local list=GetPluginList(); assert(#list==1 and list[1]==id)
assert(GetPluginInfo(id,1)=='First_Plugin' and GetPluginInfo(id,2)=='')
assert(GetPluginInfo(id,3)=='original description')
assert(GetPluginInfo(id,4):find('function identity_api',1,true))
assert(GetPluginInfo(id,5)=='lua' and GetPluginInfo(id,6):match('/first.xml$'))
assert(GetPluginInfo(id,7)==id and GetPluginInfo(id,8)=='')
assert(GetPluginInfo(id,9)==1 and GetPluginInfo(id,10)==1 and GetPluginInfo(id,11)==1)
assert(GetPluginInfo(id,12)==3)
assert(os.date('%Y-%m-%d %H:%M:%S',GetPluginInfo(id,13))=='2020-02-29 12:34:56')
assert(GetPluginInfo(id,14)==nil)
assert(GetPluginInfo(id,15)==true and GetPluginInfo(id,16)==true and GetPluginInfo(id,17)==true)
assert(GetPluginInfo(id,18)==5 and GetPluginInfo(id,19)==1.25)
assert(GetPluginInfo(id,20):match('/$') and GetPluginInfo(id,21)==1)
assert(type(GetPluginInfo(id,22))=='number' and GetPluginInfo(id,22)<=os.time())
assert(GetPluginInfo(id,23)=='' and GetPluginInfo(id,24)>=0 and GetPluginInfo(id,25)==-10)
assert(GetPluginInfo(id,0)==nil and GetPluginInfo(id,26)==nil)
assert(IsPluginInstalled(id) and not IsPluginInstalled('missing'))
assert(PluginSupports(id,'api.echo')==0)
assert(PluginSupports(id,'absent')==error_code.eNoSuchRoutine)
assert(GetPluginVariable(id,'persist')=='restored & ready')
assert(GetPluginVariableList(id).helper=='included')
assert(GetPluginAliasList(id)[1]=='plug' and GetPluginAliasInfo(id,'plug',1)=='plug *')
assert(GetPluginAliasOption(id,'plug','enabled')==1)
assert(GetPluginTriggerList(id)[1]=='plugin_trigger' and GetPluginTriggerInfo(id,'plugin_trigger',1)=='Plugin: *')
assert(GetPluginTriggerOption(id,'plugin_trigger','enabled')==1)
assert(GetPluginTimerList(id)[1]=='plugin_timer' and GetPluginTimerInfo(id,'plugin_timer',3)==1)
assert(GetPluginTimerOption(id,'plugin_timer','enabled')==1)
assert(GetPluginAliasList('missing')==nil and GetPluginTriggerInfo('missing','x',1)==nil)
assert(GetPluginTimerOption('missing','x','enabled')==nil and GetPluginAliasList('')==nil)
assert(select('#',GetPluginVariableList('missing'))==0)
local code,a,b,c,d=CallPlugin(id,'api.echo',nil,true,17,'x'..string.char(0)..'y')
assert(code==0 and a==nil and b==true and c==17 and d=='x'..string.char(0)..'y')
local code,pid,name=CallPlugin(id,'identity_api')
assert(code==0 and pid==id and name=='First_Plugin')
local code,result=CallPlugin(id,'self_api'); assert(code==0 and result==true)
assert(CallPlugin(id,'api.echo',{})==error_code.eBadParameter)
assert(CallPlugin(id,'table_api')==error_code.eErrorCallingPluginRoutine)
assert(CallPlugin(id,'broken_api')==error_code.eErrorCallingPluginRoutine)
assert(EnablePlugin(id,false)==0)
assert(GetPluginInfo(id,17)==false)
assert(GetPluginVariable(id,'disabled_callback')=='yes')
assert(CallPlugin(id,'api.echo')==error_code.ePluginDisabled)
assert(EnablePlugin(id,true)==0 and GetPluginVariable(id,'enabled_callback')=='yes')
assert(BroadcastPlugin(7,'hello')==1)
assert(GetPluginVariable(id,'broadcast')=='7:::hello')
assert(SaveState()==error_code.eNotAPlugin)
assert(UnloadPlugin('missing')==error_code.eNoSuchPlugin)
)lua","Original plugin API regression"),"original Lua plugin API behavior");
        require(doc.m_CurrentPlugin==nullptr,"inter-plugin API restores world context");
    }
    doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_pSocket=&doc;
    require(doc.Execute("plug torch")==eOK&&value(first,"alias_result")=="torch","loaded plugin alias reaches original Lua callback");
    require(!first->SaveState()&&value(first,"saved")=="state & <torch>","original scripted state-save callback and serializer");
    const std::string second=write("second.xml",R"xml(<muclient><plugin name='Second_Plugin' id='abcdef000000000000000002' language='lua' sequence='-20'/><script>function OnPluginInstall() Note('installed-second') end function OnPluginClose() Note('closed-second') end</script></muclient>)xml");
    doc.InternalLoadPlugin(second.c_str());
    require(doc.m_PluginList.front()->m_strName=="Second_Plugin"&&doc.m_PluginList.back()==first,"original sequence insertion order");
    const std::string plain=write("plain.xml","<muclient><plugin name='Plain_Plugin' id='abcdef000000000000000003'/><variables><variable name='plain'>yes</variable></variables></muclient>");
    doc.InternalLoadPlugin(plain.c_str());CPlugin *last=doc.m_PluginList.back();
    require(last->m_iSequence==5000&&!last->m_ScriptEngine&&value(last,"plain")=="yes","scriptless plugin and original default sequence");
    {CScriptEngine list(doc);require(!list.CreateScriptEngine(),"ordered plugin list engine");
     require(!list.Parse("local p=GetPluginList(); assert(#p==3 and p[1]=='abcdef000000000000000002' and p[2]=='abcdef000000000000000001' and p[3]=='abcdef000000000000000003'); assert(GetPluginInfo(p[1],21)==1 and GetPluginInfo(p[2],21)==2 and GetPluginInfo(p[3],21)==3 and GetPluginInfo(p[3],16)==false)","Ordered plugin list"),"original plugin list order and scriptless info");}
    const std::string managed=write("managed.xml","<muclient><plugin name='Managed_Plugin' id='abcdef000000000000000007'/></muclient>");
    require(doc.LoadPlugin(managed.c_str())==eOK&&doc.m_ownedPlugins.size()==4,"public plugin load adopts owner");
    doc.m_CurrentPlugin=doc.GetPlugin("abcdef000000000000000007");
    require(doc.UnloadPlugin("Managed_Plugin")==eBadParameter&&doc.ReloadPlugin("Managed_Plugin")==eBadParameter,
        "original management APIs reject unloading or reloading current plugin");
    doc.m_CurrentPlugin=first;
    require(doc.ReloadPlugin("managed_plugin")==eOK&&doc.m_CurrentPlugin==first&&doc.m_ownedPlugins.size()==4,
        "public case-insensitive reload replaces owner and restores calling plugin");
    require(doc.UnloadPlugin("MANAGED_PLUGIN")==eOK&&doc.m_CurrentPlugin==first&&doc.m_ownedPlugins.size()==3,
        "public unload removes owner and restores calling plugin");
    require(doc.LoadPlugin((files.folder+"/absent.xml").c_str())==ePluginFileNotFound&&doc.m_CurrentPlugin==first,
        "public load failure preserves calling plugin");
    doc.m_CurrentPlugin=nullptr;
    auto reject=[&](const std::string &name,const std::string &body){const auto count=doc.m_PluginList.size();bool rejected=false;
        try{doc.InternalLoadPlugin(write(name,body).c_str());}catch(CArchiveException *e){rejected=true;e->Delete();}
        require(rejected&&doc.m_CurrentPlugin==nullptr&&doc.m_PluginList.size()==count&&doc.m_ownedPlugins.size()==count,"failed plugin load restores context and ownership");};
    bool duplicate=false;try{doc.InternalLoadPlugin(plugin.c_str());}catch(CArchiveException *e){e->Delete();duplicate=true;}
    require(duplicate&&doc.m_PluginList.size()==3&&doc.m_CurrentPlugin==nullptr,"original duplicate ID rejection");
    reject("bad-id.xml","<muclient><plugin name='Bad' id='not-hex'/></muclient>");
    reject("requires.xml","<muclient><plugin name='Future' id='abcdef000000000000000004' requires='99'/></muclient>");
    reject("syntax.xml","<muclient><plugin name='Syntax' id='abcdef000000000000000004' language='lua'/><script>function broken(</script></muclient>");
    reject("missing.xml","<muclient><plugin name='Missing' id='abcdef000000000000000004' language='lua'/><aliases><alias name='bad' match='bad' script='missing'/></aliases><script>x=1</script></muclient>");
    reject("two.xml","<muclient><plugin name='One' id='abcdef000000000000000004'/><plugin name='Two' id='abcdef000000000000000005'/></muclient>");
    {
        const std::string nested=write("nested.xml","<muclient><plugin name='Nested' id='abcdef000000000000000006'/></muclient>");
        CFile file(nested.c_str(),0);CXMLparser parser;parser.BuildStructure(&file);
        CPlugin *enclosing=new CPlugin(&doc);doc.m_CurrentPlugin=enclosing;bool rejected=false;
        try{doc.Load_Plugin_XML(*FindNode(parser.m_xmlRoot,"muclient"));}catch(CException *e){e->Delete();rejected=true;}
        const bool retained=doc.m_CurrentPlugin==enclosing;
        if(retained)delete enclosing; // The affected implementation has already deleted it.
        doc.m_CurrentPlugin=nullptr;
        require(rejected&&retained,"nested plugin metadata rejection must retain its enclosing context");
    }
    CArchive serialized;doc.Save_World_XML(serialized,XML_VARIABLES|XML_PLUGINS,"Plugin fixture");
    require(serialized.str().find("<!-- MuClient version 5.07 -->")!=std::string::npos,"original whole-world version header uses native CString boundary");
    require(serialized.str().find("plugin=\"y\"")!=std::string::npos&&serialized.str().find("first.xml")!=std::string::npos,"original plugin include serialization");
    const CString directoryBefore=App.m_strPluginsDirectory;CString differentCase=directoryBefore;differentCase.Replace("mush-plugins","MUSH-PLUGINS");
    App.m_strPluginsDirectory=differentCase;CArchive caseSensitive;doc.Save_Plugins_XML(caseSensitive);App.m_strPluginsDirectory=directoryBefore;
    require(caseSensitive.str().find(plugin)!=std::string::npos,"native plugin paths retain filesystem case sensitivity");
    doc.CloseOwnedPlugins();
    require(doc.m_PluginList.empty()&&doc.m_ownedPlugins.empty()&&notes.find("closed-first-restored & ready")!=std::string::npos&&notes.find("closed-second")!=std::string::npos,
        "original close callbacks and owned plugin cleanup");
    require(notes.find("closed-second")<notes.find("closed-first"),"plugin close order follows original sequence list");
    require(notes.find("plugin arrays survive finalizers")!=std::string::npos,"plugin arrays live through close callbacks and Lua finalizers");
    {WorldOptions restored;BindLuaCallbacks(restored);restored.m_strWorldID=doc.m_strWorldID;
     restored.InternalLoadPlugin(plugin.c_str());CPlugin *loaded=restored.m_PluginList.front();
     require(value(loaded,"saved")=="state & <torch>"&&value(loaded,"alias_result")=="torch","original saved state survives unload and fresh load");}
}
