// Credential-free original XML plugin loader/lifecycle regression.
#pragma once
#include <sys/stat.h>
static void testPluginLoader(){
    char folder[]="/tmp/mush-plugins-XXXXXX";require(mkdtemp(folder)!=nullptr,"plugin fixture directory");
    struct Files {
        std::string folder;std::vector<std::string> names;
        ~Files(){for(const auto &name:names)unlink(name.c_str());rmdir((folder+"/state").c_str());rmdir(folder.c_str());}
    } files{folder,{}};
    require(mkdir((files.folder+"/state").c_str(),0700)==0,"plugin state directory");
    auto write=[&](const std::string &name,const std::string &text){std::string path=files.folder+"/"+name;
        files.names.push_back(path);std::ofstream out(path);out<<text;require(bool(out),"plugin fixture write");return path;};
    const CString oldPlugins=App.m_strPluginsDirectory,oldState=App.m_strDefaultStateFilesDirectory,oldWorlds=App.m_strDefaultWorldFileDirectory;
    struct Preferences {CString plugins,state,worlds;~Preferences(){App.m_strPluginsDirectory=plugins;App.m_strDefaultStateFilesDirectory=state;App.m_strDefaultWorldFileDirectory=worlds;}} prefs{oldPlugins,oldState,oldWorlds};
    App.m_strPluginsDirectory=(files.folder+"/").c_str();App.m_strDefaultStateFilesDirectory=(files.folder+"/state/").c_str();App.m_strDefaultWorldFileDirectory=(files.folder+"/").c_str();
    std::string notes,error;WorldOptions doc;BindLuaCallbacks(doc);
    doc.onTell=[&](const CString &text){notes+=text.str();};doc.onScriptError=[&](const CString &text){error=text.str();};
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
function OnPluginInstall() assert(GetVariable('persist')=='restored & ready'); Note('installed-first') end
function OnPluginListChanged() SetVariable('list_changed','yes') end
function OnPluginClose() Note('closed-first-'..GetVariable('persist')) end
function OnPluginSaveState() SetVariable('saved','state & <torch>') end
function on_alias(name,text,wildcards) SetVariable('alias_result',wildcards[1]) end
function on_trigger(name,text,wildcards,styles) SetVariable('trigger_result',wildcards[1]) end
function on_timer(name) SetVariable('timer_result',name) end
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
    doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_pSocket=&doc;
    require(doc.Execute("plug torch")==eOK&&value(first,"alias_result")=="torch","loaded plugin alias reaches original Lua callback");
    require(!first->SaveState()&&value(first,"saved")=="state & <torch>","original scripted state-save callback and serializer");
    const std::string second=write("second.xml",R"xml(<muclient><plugin name='Second_Plugin' id='abcdef000000000000000002' language='lua' sequence='-20'/><script>function OnPluginInstall() Note('installed-second') end function OnPluginClose() Note('closed-second') end</script></muclient>)xml");
    doc.InternalLoadPlugin(second.c_str());
    require(doc.m_PluginList.front()->m_strName=="Second_Plugin"&&doc.m_PluginList.back()==first,"original sequence insertion order");
    const std::string plain=write("plain.xml","<muclient><plugin name='Plain_Plugin' id='abcdef000000000000000003'/><variables><variable name='plain'>yes</variable></variables></muclient>");
    doc.InternalLoadPlugin(plain.c_str());CPlugin *last=doc.m_PluginList.back();
    require(last->m_iSequence==5000&&!last->m_ScriptEngine&&value(last,"plain")=="yes","scriptless plugin and original default sequence");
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
    {WorldOptions restored;BindLuaCallbacks(restored);restored.m_strWorldID=doc.m_strWorldID;
     restored.InternalLoadPlugin(plugin.c_str());CPlugin *loaded=restored.m_PluginList.front();
     require(value(loaded,"saved")=="state & <torch>"&&value(loaded,"alias_result")=="torch","original saved state survives unload and fresh load");}
}
