#include "engine.h"
#include "../solaris/startup.h"
#include <memory>
#include <stdexcept>
#include <unistd.h>
#include <fstream>
#include <utime.h>
using namespace mushworld;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
#include "plugin-loader.h"
#include "alias-api.h"
#include "managed-api.h"
#include "array-api.h"
#include "database-api.h"
#include "input-api.h"
#include "logging-api.h"
static void testPluginCallbacks(){
    WorldOptions doc;std::string notes,error;
    doc.onTell=[&](const CString &text){notes+=text.str();};
    doc.onScriptError=[&](const CString &text){error=text.str();};
    {
        PluginImportContext first,second,disabled,sentinel;
        const char *source=R"lua(
function notify() assert(GetVariable('tag')==tag); Note(tag); end
function veto(text) SetVariable('text',text); return tag~='A'; end
function pair(n,text) assert(n==17 and text=='x'..string.char(0)..'y'); return tag=='B'; end
function triple(n,m,text) assert(n==2 and m==3 and text=='text'); return false; end
function many(n,a,b,c) assert(n==42 and a=='one' and b=='two' and c=='three'); return true; end
function transform(text) return text..tag; end
function broken() error('PLUGIN_CALLBACK_ERROR'); end
function OnPluginSend(text) SetVariable('sending',text); return not(text=='veto' and tag=='A'); end
function OnPluginSent(text) SetVariable('sent',text); end
function OnPluginPlaySound(text)
 if text~='' then assert(Sound('nested.wav')==0) end
end
shutdown=newproxy(true)
getmetatable(shutdown).__gc=function() Note('closed-'..GetVariable('tag')) end
)lua";
        int index=0;const char *names[]={"A","B","disabled"};
        for(CPlugin *plugin:{&first,&second,&disabled}){
            plugin->m_pDoc=&doc;plugin->m_strName=names[index++];
            doc.m_CurrentPlugin=plugin;
            plugin->m_nativeScriptOwner.reset(new CScriptEngine(doc));
            plugin->m_ScriptEngine=plugin->m_nativeScriptOwner.get();
            require(!plugin->m_ScriptEngine->CreateScriptEngine(),"owned plugin engine creation");
            auto *engine=static_cast<CScriptEngine*>(plugin->m_ScriptEngine);
            lua_pushstring(engine->L,plugin->m_strName);lua_setglobal(engine->L,"tag");
            doc.SetVariable("tag",plugin->m_strName);
            require(!engine->Parse(source,"Plugin callback fixture"),"plugin callback definitions");
            for(const char *name:{"notify","veto","pair","triple","many","transform","broken","OnPluginSend","OnPluginSent","OnPluginPlaySound"})
                plugin->m_PluginCallbacks[name]._dispid=plugin->GetPluginDispid(name);
        }
        disabled.m_bEnabled=false;doc.m_PluginList={&first,&second,&disabled};doc.m_CurrentPlugin=&sentinel;
        doc.m_iCurrentActionSource=eTriggerFired;
        int nativePlays=0,nativeCancels=0;
        doc.onSound=[&](const CString &path){++nativePlays;return path=="nested.wav";};
        doc.onCancelSound=[&]{++nativeCancels;};
        require(doc.Sound("")==eNoNameSpecified && doc.Sound("plugin.wav")==eOK,"original Sound validation and plugin interception");
        doc.CancelSound();
        require(first.m_PluginCallbacks["OnPluginPlaySound"]._count==2 && second.m_PluginCallbacks["OnPluginPlaySound"]._count==0 &&
                nativePlays==1 && nativeCancels==0 && doc.m_CurrentPlugin==&sentinel,"first plugin handles sound and cancel; nested Sound reaches device");
        first.m_bEnabled=false;second.m_bEnabled=false;
        require(doc.Sound("missing.wav")==eCannotPlaySound,"playback failure reaches original Sound API");
        doc.CancelSound();require(nativeCancels==1,"unhandled cancellation reaches device");
        first.m_bEnabled=true;second.m_bEnabled=true;
        doc.SendToAllPluginCallbacks("notify");
        require(notes=="A\r\nB\r\n"&&first.m_PluginCallbacks["notify"]._count==1&&
            second.m_PluginCallbacks["notify"]._count==1&&disabled.m_PluginCallbacks["notify"]._count==0,
            "original ordered callback dispatch and disabled-plugin filtering");
        require(doc.m_CurrentPlugin==&sentinel&&!doc.m_bNotesNotWantedNow&&doc.m_iCurrentActionSource==eTriggerFired,
            "plugin context batch and action restoration");
        require(!doc.SendToAllPluginCallbacks("veto","stop",true)&&second.m_PluginCallbacks["veto"]._count==0,
            "original veto stops on first false");
        require(!doc.SendToAllPluginCallbacks("veto","all",false)&&second.m_PluginCallbacks["veto"]._count==1,
            "original all-plugin veto aggregation");
        require(!doc.SendToAllPluginCallbacks("veto",CString("default"))&&second.m_PluginCallbacks["veto"]._count==2,
            "CString bridge retains original all-plugin default");
        std::string packets;doc.onPacket=[&](const std::string &text){packets+=text;};
        doc.m_pSocket=&doc;doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_display_my_input=false;
        require(doc.Send("veto")==eOK&&packets.empty()&&second.m_PluginCallbacks["OnPluginSend"]._count==1,
            "original sender consults every plugin and obeys veto");
        require(doc.Send("go")==eOK&&packets=="go\r\n"&&first.m_PluginCallbacks["OnPluginSent"]._count==1&&
            second.m_PluginCallbacks["OnPluginSent"]._count==1,"sender notifies plugins after actual transmission");
        std::string binary("x\0y",3);
        require(doc.SendToAllPluginCallbacks("pair",17,binary,true,false),"number/string callback preserves embedded null");
        require(!doc.SendToAllPluginCallbacks("pair",17,binary,false,true),"numeric callback stop-on-false");
        require(!doc.SendToAllPluginCallbacks("missing",17,binary,true,false),"missing callbacks cannot claim a request");
        require(doc.SendToAllPluginCallbacks("missing","text",true),"missing veto callback allows action");
        require(!doc.SendToAllPluginCallbacks("triple",2,3,std::string("text"),false,true),"two-number callback argument order");
        CString transformed(binary);doc.SendToAllPluginCallbacksRtn("transform",transformed);
        require(transformed.str()==binary+"AB","original chained binary string transformation");
        CScriptCallInfo call("many",first.m_PluginCallbacks["many"]);
        require(first.ExecutePluginScript(call,42,"one","two","three")&&call._dispid_info._count==1,
            "original number and three-string callback");
        doc.SendToAllPluginCallbacks("broken");
        require(error.find("PLUGIN_CALLBACK_ERROR")!=std::string::npos&&
            first.m_PluginCallbacks["broken"]._dispid==DISPID_UNKNOWN,"callback error disables failing handler");
        doc.SendToAllPluginCallbacks("broken");
        require(first.m_PluginCallbacks["broken"]._count==1&&second.m_PluginCallbacks["broken"]._count==1,
            "disabled callback does not run again");
        require(doc.m_CurrentPlugin==&sentinel&&!doc.m_bNotesNotWantedNow,"callback error restores context and batch flag");
        doc.m_PluginList.clear();doc.m_CurrentPlugin=nullptr;
    }
    require(notes.find("closed-A")!=std::string::npos&&notes.find("closed-B")!=std::string::npos,
        "owned plugin finalizers retain their own variable context and live maps");
}
static void loadCallbacks(WorldOptions &world,const char *xml){
    char path[]="/tmp/mush-lua-callback-XXXXXX";int fd=mkstemp(path);require(fd>=0,"callback fixture file");close(fd);
    {std::ofstream out(path);out<<xml;}
    CFile file(path,0);CXMLparser parser;parser.BuildStructure(&file);unlink(path);
    CXMLelement *root=FindNode(parser.m_xmlRoot,"muclient");require(root,"callback fixture XML");
    world.Load_Aliases_XML(*root,0,0);world.Load_Triggers_XML(*root,0,0);world.Load_Timers_XML(*root,0,0);
    require(world.errors.empty(),"original callback definition import");
}
static void testWorldFileRoundTrip(){
    char path[]="/tmp/mush-world-save-XXXXXX";
    int fd=mkstemp(path);
    require(fd>=0,"create disposable world");
    close(fd);
    struct Fixture { const char *path; ~Fixture(){unlink(path);} } fixture{path};
    const char initial[]=R"xml(<muclient>
      <world defaults="y" name="Saved world" site="localhost" port="4201" id="1234567890abcdef12345678"/>
      <aliases><alias name="travel" match="travel *" enabled="y"><send>go %1</send></alias></aliases>
      <variables><variable name="inventory">lamp &amp; key</variable></variables>
      <printing><ansi><normal><style seq="2" italic="y"/></normal></ansi></printing>
    </muclient>)xml";
    {
        WorldOptions world;
        CMemFile input(initial,sizeof(initial)-1);
        CArchive incoming(&input,CArchive::load);
        world.Serialize_World_XML(incoming);
        require(world.m_bLoaded && world.errors.empty(),"load original world before saving");
        CFile output(path,CFile::modeWrite|CFile::modeCreate);
        CArchive outgoing(&output,CArchive::store);
        world.Serialize_World_XML(outgoing);
        outgoing.Flush();
        output.Close();
    }
    WorldOptions reopened;
    CFile saved(path,CFile::modeRead);
    CArchive archive(&saved,CArchive::load);
    reopened.Serialize_World_XML(archive);
    for(const auto &message:reopened.errors)std::fprintf(stderr,"%s\n",message.c_str());
    require(reopened.m_bLoaded && reopened.errors.empty(),"reload serialized world without warnings");
    require(reopened.m_mush_name=="Saved world" && reopened.m_server=="localhost" && reopened.m_port==4201 &&
            reopened.m_strWorldID=="1234567890abcdef12345678","saved world identity and connection");
    require(reopened.GetVariable("inventory").bstrVal=="lamp & key" && reopened.m_nNormalPrintStyle[1]==FONT_ITALIC,
            "saved variable and printing preferences");
    std::string sent;
    reopened.onPacket=[&](const std::string &text){sent+=text;};
    reopened.m_iConnectPhase=eConnectConnectedToMud;
    reopened.m_pSocket=&reopened;
    require(reopened.Execute("travel west")==eOK && sent=="go west\r\n","saved alias executes after reopening");
}
static void testXmlTransfer(){
    WorldOptions world;
    world.onScriptError=[](const CString &text){std::fprintf(stderr,"%s\n",static_cast<const char*>(text));};
    CScriptEngine engine(world);
    require(!engine.CreateScriptEngine(),"XML transfer Lua engine");
    std::string wire;
    world.onPacket=[&](const std::string &text){wire+=text;};
    world.m_iConnectPhase=eConnectConnectedToMud;
    world.m_pSocket=&world;
    world.m_display_my_input=false;
    require(!engine.Parse(R"lua(
        local xml=[[<muclient>
          <world name="Ignored world name"/>
          <aliases><alias name="xml_alias" match="xml command *" enabled="y"><send>walk %1</send></alias></aliases>
          <variables><variable name="xml_value">torch &amp; lamp</variable></variables>
          <triggers><trigger name="xml_trigger" match="A torch." enabled="y"/></triggers>
          <timers><timer name="xml_timer" second="17"/></timers>
          <macros><macro name="F2" type="insert"><send>look</send></macro></macros>
          <keypad><key name="Ctrl+1"><send>south</send></key></keypad>
        </muclient>]]
        assert(ImportXML('plain text')==-1 and ImportXML('<aliases><alias></aliases>')==-1)
        assert(ImportXML(xml)==6 and GetVariable('xml_value')=='torch & lamp')
        assert(GetWorld('Ignored world name')==nil)
        assert(ExportXML(99,'missing')=='' and ExportXML(1,'missing')=='')
        for _,item in ipairs{{0,'XML_TRIGGER','triggers'},{1,'XML_ALIAS','aliases'},{2,'XML_TIMER','timers'},
                             {3,'F2','macros'},{4,'XML_VALUE','variables'},{5,'Ctrl+1','keypad'}} do
            local exported=ExportXML(item[1],item[2])
            assert(exported:sub(1,#item[3]+2)=='<'..item[3]..'>',item[3])
            assert(ImportXML(exported)==1,item[3])
        end
        assert(Execute('xml command south')==0)
    )lua","XML import and export"),"original XML object import and export");
    require(wire=="walk south\r\n","reimported alias executes through sender");
    PluginImportContext context;
    world.m_CurrentPlugin=&context;
    require(!engine.Parse(R"lua(
        assert(ExportXML(4,'xml_value')=='')
        assert(ImportXML('<variables><variable name="xml_value">plugin</variable></variables>')==1)
        assert(ExportXML(4,'xml_value'):find('>plugin<',1,true))
    )lua","Plugin XML transfer"),"XML APIs use plugin object storage");
    world.m_CurrentPlugin=nullptr;
    require(world.GetVariable("xml_value").bstrVal=="torch & lamp","plugin XML import leaves world variable intact");
}
int main(){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try {
    testPluginCallbacks();
    testPluginLoader();
    testAliasApi();
    testManagedApi();
    testArrayApi();
    testDatabaseApi();
    testInputApi();
    testLoggingApi();
    testXmlTransfer();
    testWorldFileRoundTrip();
    WorldOptions world;std::string error;
    world.onScriptError=[&](const CString &text){error=text.str();};
    CScriptEngine engine(world);
    require(!engine.CreateScriptEngine(),"standalone Lua engine creation");
    require(!engine.Parse(
        "assert(require('bit')==bit and require('rex')==rex and require('lpeg')==lpeg and require('utils')==utils and require('sqlite3')==sqlite3 and require('bc')==bc); assert(bc.tostring(bc.pow(2,128))=='340282366920938463463374607431768211456'); local db=sqlite3.open_memory(); assert(db:create_function('native_twice',1,function(ctx,n) ctx:result_number(n*2) end)); for n in db:urows('select native_twice(21)') do assert(n==42) end; assert(db:close()==sqlite3.OK); "
        "assert(utils.hash('abc')=='0164b8a914cd2a5e74c4f7ff082c4d97f1edf880'); "
        "assert(utils.decompress(utils.compress('torch'))=='torch'); "
        "assert(bit.band(255,170,15)==10 and bit.bor(1,2,4)==7 and bit.xor(255,15)==240); "
        "assert(bit.shl(1,40)==1099511627776 and bit.shr(1099511627776,40)==1); "
        "assert(bit.ashr(-8,2)==-2 and bit.mod(17,5)==2); "
        "assert(bit.test(66,64,2) and not bit.test(2,3) and bit.clear(273,1,16)==256); "
        "assert(bit.tostring(0,36)=='0' and bit.tostring(-255,16)=='-FF'); "
        "assert(bit.tonumber('ABCDEF',16)==11259375); "
        "assert(bit.tonumber(bit.tostring(281474976710656,36),36)==281474976710656); "
        "assert(not pcall(bit.tonumber,'G',16) and not pcall(bit.tostring,1,37)); "
        "local re=rex.new('(?<item>[a-z]+)=(\\\\d+)'); "
        "local first,last,captures=re:match('torch=42'); "
        "assert(first==1 and last==8 and captures[1]=='torch' and captures[2]=='42'); "
        "assert(re:match('no match')==nil); "
        "local P,R,C,Ct=lpeg.P,lpeg.R,lpeg.C,lpeg.Ct; "
        "local word=C(R('az')^1); local grammar=Ct(word*(P(',')*word)^0)*-P(1); "
        "local words=lpeg.match(grammar,'torch,lantern'); "
        "assert(#words==2 and words[1]=='torch' and words[2]=='lantern'); "
        "assert(lpeg.match(grammar,'torch,42')==nil and lpeg.version()=='1.0.0')",
        "Bundled Lua modules"),"original bit, PCRE rex and LPeg modules");
    bool pixelError=engine.Parse(R"lua(
        assert(WindowList()==nil)
        assert(WindowCreate('',0,0,4,4,0,0,0)==error_code.eNoNameSpecified)
        assert(WindowCreate('map',0,0,-1,4,0,0,0)==error_code.eBadParameter)
        assert(WindowCreate('map',0,0,6,5,miniwin.pos_bottom_right,0,0x123456)==0)
        assert(WindowInfo('absent',1)==nil and WindowInfo('map',999)==nil)
        assert(WindowInfo('map',3)==6 and WindowInfo('map',4)==5 and WindowInfo('map',5)==false)
        assert(WindowInfo('map',9)==0x123456 and WindowInfo('map',21)>0 and WindowInfo('map',23)=='')
        assert(WindowFontList('map')==nil and WindowFontInfo('map','absent',1)==nil)
        assert(WindowList()[1]=='map' and WindowGetPixel('map',1,2)==0x123456)
        assert(WindowRectOp('map',miniwin.rect_fill,1,1,-1,-1,0x111111)==0)
        assert(WindowGetPixel('map',4,3)==0x111111 and WindowGetPixel('map',5,4)==0x123456)
        assert(WindowRectOp('map',miniwin.rect_invert,1,1,2,2,0)==0)
        assert(WindowGetPixel('map',1,1)==0xeeeeee and WindowGetPixel('map',6,0)==-1)
        assert(WindowSetPixel('map',5,4,0xaabbcc)==0 and WindowSetZOrder('map',-3)==0)
        assert(WindowResize('map',8,6,0xff)==0)
        assert(WindowGetPixel('map',5,4)==0xaabbcc and WindowGetPixel('map',6,4)==0xff)
        assert(WindowPosition('map',5,6,4,miniwin.create_absolute_location)==0)
        assert(WindowShow('map',true)==0 and WindowInfo('map',5)==true)
        assert(WindowInfo('map',1)==5 and WindowInfo('map',2)==6 and WindowInfo('map',22)==-3)
        assert(WindowWrite('absent','map.png')==error_code.eNoSuchWindow)
        assert(WindowWrite('map',' ')==error_code.eNoNameSpecified and WindowWrite('map','map.gif')==error_code.eBadParameter)
        assert(WindowWrite('map','mini-export.png')==0 and WindowWrite('map','mini-export.BMP')==0)
        local bmp=assert(io.open('mini-export.BMP','rb')); local bytes=bmp:read('*a');bmp:close()
        assert(#bytes==54+24*6 and bytes:sub(1,2)=='BM' and bytes:byte(11)==54)
        assert(bytes:sub(55,57)==string.char(0,0,255) and bytes:sub(175,177)==string.char(0x12,0x34,0x56))
        local png=assert(io.open('mini-export.png','rb'));assert(png:read(8)=='\137PNG\r\n\026\n');png:close()
        assert(WindowImageList('map')==nil and WindowImageInfo('map','tile',2)==nil)
        assert(WindowDrawImage('map','tile',0,0,0,0,1)==error_code.eImageNotInstalled)
        assert(WindowImageFromWindow('map','tile','absent')==error_code.eNoSuchWindow)
        assert(WindowCreate('tileSource',0,0,2,2,4,0,0)==0)
        assert(WindowSetPixel('tileSource',1,0,0xff)==0 and WindowSetPixel('tileSource',0,1,0xff00)==0)
        assert(WindowSetPixel('tileSource',1,1,0xff0000)==0)
        assert(WindowImageFromWindow('map','tile','tileSource')==0 and WindowDelete('tileSource')==0)
        assert(WindowImageList('map')[1]=='tile' and WindowImageInfo('map','tile',2)==2)
        assert(WindowImageInfo('map','tile',4)==8 and WindowImageInfo('map','tile',6)==32)
        assert(WindowDrawImage('map','tile',0,0,0,0,3)==0)
        assert(WindowGetPixel('map',0,0)==0x123456 and WindowGetPixel('map',1,1)==0xff0000)
        assert(WindowDrawImage('map','tile',0,0,0,0,1,1,0,0,-1)==0 and WindowGetPixel('map',0,0)==0xff)
        assert(WindowDrawImage('map','tile',0,0,1,1,2)==0 and WindowGetPixel('map',0,0)==0x404040)
        assert(WindowDrawImage('map','tile',4,4,2,2,2)==0 and WindowGetPixel('map',2,2)==0xff0000)
        assert(WindowDrawImage('map','tile',0,0,0,0,9)==error_code.eBadParameter)
        assert(WindowImageFromWindow('map','tile','map')==0 and WindowImageInfo('map','tile',2)==8)
        for _,filename in ipairs{'mini-export.png','mini-export.BMP'} do
            assert(WindowLoadImage('map','loaded',filename)==0 and WindowImageInfo('map','loaded',6)==24)
            assert(WindowDrawImage('map','loaded',0,0,0,0)==0)
            assert(WindowGetPixel('map',0,0)==0x123456 and WindowGetPixel('map',5,4)==0xaabbcc)
            assert(WindowGetImageAlpha('map','loaded',0,0,1,1)==error_code.eImageNotInstalled)
        end
        local function bytes(hex) return (hex:gsub('%x%x',function(n) return string.char(tonumber(n,16)) end)) end
        local rgba=bytes('89504e470d0a1a0a0000000d4948445200000002000000010806000000f4227f8a0000001149444154789c63e012916ba8300af80f00082e02b6a63bbb390000000049454e44ae426082')
        assert(WindowLoadImageMemory('map','rgba',rgba)==0 and WindowImageInfo('map','rgba',6)==32)
        assert(WindowGetImageAlpha('map','rgba',0,0,2,1)==0 and WindowGetPixel('map',0,0)==0x808080)
        assert(WindowSetPixel('map',0,0,0)==0 and WindowDrawImageAlpha('map','rgba',0,0,2,1,0.5)==0)
        assert(WindowGetPixel('map',0,0)==0x080503)
        assert(WindowLoadImageMemory('map','rgba',rgba,true)==0)
        assert(WindowGetImageAlpha('map','rgba',0,0,1,1)==0 and WindowGetPixel('map',0,0)==0x0a0a0a)
        assert(WindowDrawImage('map','rgba',0,0,0,0)==0 and WindowGetPixel('map',0,0)==0x801e14)
        assert(WindowLoadImageMemory('map','rgba',rgba:sub(1,14))==error_code.eUnableToLoadImage)
        assert(WindowImageInfo('map','rgba',2)==nil)
        local bitmap=assert(io.open('indexed.bmp','wb'));bitmap:write(bytes('424d46000000000000003e000000280000000300000002000000010001000000000008000000c40e0000c40e0000020000000200000000000000ffffff00a000000040000000'));bitmap:close()
        assert(WindowLoadImage('map','loaded','indexed.bmp')==0 and WindowImageInfo('map','loaded',6)==1)
        assert(WindowDrawImage('map','loaded',0,0,0,0)==0)
        assert(WindowGetPixel('map',1,0)==0xffffff and WindowGetPixel('map',1,1)==0)
        assert(WindowLoadImage('map','loaded','missing-file.png')==error_code.eFileNotFound)
        assert(WindowLoadImage('map','tile','   ')==0 and WindowImageInfo('map','tile',2)==nil)
        assert(WindowAddHotspot('map','key',1,2,-1,0,'bad name','','','','','',0,0)==error_code.eInvalidObjectLabel)
        assert(WindowAddHotspot('map','key',1,2,-1,0,'','','','','','tip',1,1)==0)
        assert(WindowHotspotList('map')[1]=='key' and WindowHotspotInfo('map','key',3)==7)
        assert(WindowMoveHotspot('map','key',2,1,0,-1)==0 and WindowHotspotInfo('map','key',4)==5)
        assert(WindowHotspotTooltip('map','key','new tip')==0 and WindowHotspotInfo('map','key',10)=='new tip')
        assert(WindowDragHandler('map','key','','',3)==0 and WindowHotspotInfo('map','key',15)==3)
        assert(WindowScrollwheelHandler('map','key','')==0)
        assert(WindowCreate('map',0,0,8,6,4,16,0)==0 and WindowHotspotList('map')[1]=='key')
        assert(WindowCreate('map',0,0,8,6,4,0,0)==0 and WindowHotspotList('map')==nil)
        assert(WindowDeleteHotspot('map','key')==error_code.eHotspotNotInstalled)

        local src,base=0x3479ad,0x7d32a4
        assert(WindowCreate('src',0,0,3,2,4,0,src)==0)
        assert(WindowImageFromWindow('map','blend','src')==0)
        for mode=1,64 do
            assert(WindowRectOp('map',2,0,0,0,0,base)==0)
            assert(WindowBlendImage('map','blend',1,1,4,3,mode,0.6)==0)
            local actual=WindowGetPixel('map',3,2)
            if mode==4 then assert(actual==src or actual==base)
            -- The image API converts hue, saturation and luminance to RGB channels in mode 64.
            elseif mode==64 then assert(actual==0x766650,string.format('HSL %06x',actual))
            else assert(actual==BlendPixel(src,base,mode,0.6),'blend mode '..mode) end
            assert(WindowGetPixel('map',0,1)==base)
        end
        assert(WindowBlendImage('map','blend',1,1,4,3,65)==error_code.eUnknownOption)
        assert(WindowRectOp('src',2,0,0,0,0,0xff00ff)==0 and WindowImageFromWindow('map','mask','src')==0)
        assert(WindowRectOp('map',2,0,0,0,0,base)==0)
        assert(WindowMergeImageAlpha('map','blend','mask',1,1,0,0,0)==0)
        assert(WindowGetPixel('map',1,1)==0x3432ad and WindowGetPixel('map',4,2)==base)
        assert(WindowMergeImageAlpha('map','blend','mask',4,1,0,0,1)==0 and WindowGetPixel('map',4,1)==base)
        for op=1,27 do assert(WindowFilter('map',1,1,4,3,op,1)==0,'filter '..op) end
        assert(WindowGradient('map',1,1,5,3,0,0x808080,1)==0)
        assert(WindowGetPixel('map',2,1)==0x202020 and WindowGetPixel('map',4,2)==0x606060)
        assert(WindowFilter('map',1,1,5,3,27,0)==0 and WindowGetPixel('map',4,2)==0x303030)
        assert(WindowGradient('map',1,1,5,3,0x010101,0,3)==0 and WindowGetPixel('map',1,1)==0x010101)
        local flagCount=0
        for name,value in pairs(miniwin) do
            assert(type(name)=='string' and type(value)=='number')
            flagCount=flagCount+1
        end
        assert(flagCount==220)
        assert(miniwin.font_family_modern==48 and miniwin.rect_edge_at_all==15)
        assert(miniwin.cursor_hand==1 and miniwin.wheel_scroll_back==256)
        assert(WindowMenu('missing',0,0,'test')=='')
        assert(WindowMenu('map',-1,0,'test')=='')
        assert(WindowMenu('map',0,0,'')=='')
        local twice='1,1, 7,1, 7,7, 1,7, 1,1, 7,1, 7,7, 1,7'
        local blank=WindowGetPixel('map',3,3)
        assert(WindowPolygon('map',twice,0,5,0,0x123abc,0,true,false)==0)
        assert(WindowGetPixel('map',3,3)==blank)
        assert(WindowPolygon('map',twice,0,5,0,0x123abc,0,true,true)==0)
        assert(WindowGetPixel('map',3,3)==0x123abc)
        assert(WindowPolygon('map','1,2,3',0,0,1,0,1,false,false)==error_code.eInvalidNumberOfPoints)
        assert(WindowBezier('map','1,x,2,2,3,3,4,4',0,0,1)==error_code.eInvalidPoint)
        assert(WindowBezier('map','1,2,3,4',0,0,1)==error_code.eInvalidNumberOfPoints)
        assert(WindowCreateImage('map','diagonal',128,64,32,16,8,4,2,1)==0)
        assert(WindowImageInfo('map','diagonal',4)==2 and WindowImageInfo('map','diagonal',6)==1)
        assert(WindowTransformImage('map','diagonal',8,0,1,0,-1,1,0)==0)
        assert(WindowGetPixel('map',7,0)==0xffffff and WindowGetPixel('map',6,0)==0)
        assert(WindowRectOp('map',2,0,0,0,0,base)==0)
        assert(WindowTransformImage('map','diagonal',0,0,3,1,0,0,1)==0)
        assert(WindowGetPixel('map',0,0)==base and WindowGetPixel('map',1,0)==0)
        assert(WindowTransformImage('map','diagonal',0,0,1,1,1,1,1)==error_code.eBadParameter)
        assert(WindowImageOp('map',1,0,0,0,0,0,0,1,0,'absent')==error_code.eImageNotInstalled)
        assert(WindowDelete('src')==0)
        assert(WindowDelete('map')==0)
        assert(WindowList()==nil and WindowGetPixel('map',1,1)==-2)
        assert(colour_names.red==0xff and extended_colours[196]==0xff)
        assert(ColourNameToRGB("blue")==0xff0000 and ColourNameToRGB("invalid")==-1)
        assert(ColourNameToRGB(RGBColourToName(0x123456))==0x123456)
        assert(BlendPixel(0x123456,0xabcdef,miniwin.blend_red,1)==0xabcd56)
        assert(world.BlendPixel(0xffffff,0,miniwin.blend_normal,0.5)==0x808080)
        assert(BlendPixel(0,0,65,1)==-1 and BlendPixel(0,0,1,2)==-2)
        assert(FilterPixel(0x1234ff,miniwin.filter_brightness,2)==0x1436ff)
        assert(FilterPixel(0x123456,miniwin.filter_average,0)==0x123456)
        assert(FilterPixel(0,miniwin.filter_blur,0)==-1)
        for mode=1,64 do assert(BlendPixel(0x123456,0xabcdef,mode,1)>=0) end
        MtSrand({1,2,3})
        local noisy=FilterPixel(0x808080,miniwin.filter_noise,50)
        local next_value=MtRand()
        MtSrand({1,2,3})
        assert(noisy==FilterPixel(0x808080,miniwin.filter_noise,50) and next_value==MtRand())
    )lua","Original pixel APIs");
    if(pixelError) std::fprintf(stderr,"%s\n",error.c_str());
    require(!pixelError,"pixel channels, opacity, unsupported arguments and shared random sequence");
    require(!engine.Parse(R"lua(
        assert(GetEntity('Test')=='')
        SetEntity('Test','value')
        assert(GetEntity('Test')=='value' and GetEntity('test')=='')
        SetEntity('amp','custom')
        assert(GetEntity('amp')=='custom' and GetXMLEntity('amp')=='&')
        assert(GetXMLEntity('Test')=='' and GetXMLEntity('#65')=='A')
        assert(GetXMLEntity('#x41')=='A' and GetXMLEntity('#9')=='\t')
        assert(GetXMLEntity('#256')=='' and GetXMLEntity('#10')=='')
        SetEntity('Test')
        assert(GetEntity('Test')=='')
    )lua","Original entity APIs"),"custom world entities and independent XML parser lookup");
    require(!engine.Parse("check(error_code.eOK); local ok,err=pcall(os.exit,0); "
        "assert(not ok and err:find('not implemented in MUSHclient')); "
        "ok,err=pcall(io.popen,'unused'); assert(not ok and err:find('not implemented in MUSHclient'))",
        "Original Lua environment"),"original check and standard-library overrides");
    // Counter resolution does not guarantee that a tiny callback spans a tick.
    // Use a real wait when asserting non-zero timing, as the time regression does.
    lua_pushcfunction(engine.L,[](lua_State *)->int{usleep(20000);return 0;});
    lua_setglobal(engine.L,"test_wait");
    std::string notes;
    world.onDisplay=[&](const std::string &text,int flags){require((flags&COMMENT)!=0,"notes are comments");notes+=text;};
    require(!engine.Parse("Note('one',42); Tell('two'); print('three',4); "
        "NoteStyle(1); assert(GetNoteStyle()==1); NoteStyle(0); "
        "NoteColourName('blue','yellow'); ColourNote('red','black','colour')",
        "Original note wrappers"),"original note, tell, print and colour wrappers");
    require(notes=="one42\r\ntwothree 4\r\ncolour\r\n","original note concatenation and print delimiters");
    world.m_mush_name="Script test world";
    require(!engine.Parse("assert(world and error_code.eOK==0); "
        "assert(Send('closed')==error_code.eWorldClosed); "
        "assert(SetVariable('Torch','lit')==error_code.eOK); "
        "assert(GetVariableList().torch=='lit'); "
        "assert(GetVariable('TORCH')=='lit'); assert(GetVariable('missing')==nil); "
        "assert(GetVariable('bad name')==nil); "
        "assert(SetVariable('empty','')==error_code.eOK and GetVariable('empty')==''); "
        "local text=string.char(195,169); SetVariable('unicode',text); assert(GetVariable('unicode')==text); "
        "assert(SetVariable('bad name','x')==error_code.eInvalidObjectLabel); "
        "assert(DeleteVariable('torch')==error_code.eOK); "
        "assert(DeleteVariable('torch')==error_code.eVariableNotFound); "
        "assert(SetOption('enable_triggers',false)==error_code.eOK); "
        "assert(GetOption('enable_triggers')==0); "
        "assert(SetOption('enable_triggers',true)==error_code.eOK); "
        "assert(SetAlphaOption('notes','Lua notes')==error_code.eOK); "
        "assert(GetAlphaOption('notes')=='Lua notes' and GetAlphaOption('not_an_option')==nil); "
        "assert(GetWorld('SCRIPT TEST WORLD'):SetVariable('self','yes')==error_code.eOK)",
        "World bindings"),"original option, variable and world-userdata wrappers");
    std::string wire;world.onPacket=[&](const std::string &text){wire+=text;};
    world.m_iConnectPhase=eConnectConnectedToMud;world.m_pSocket=&world;world.m_display_my_input=false;
    require(!engine.Parse("assert(Send('say ',42)==error_code.eOK); "
        "assert(world.SendImmediate('look')==error_code.eOK); "
        "assert(SendNoEcho('north')==error_code.eOK)","Sending bindings"),"original sender wrappers");
    require(wire=="say 42\r\nlook\r\nnorth\r\n","Lua calls use original network sender");

    {
        WorldOptions other;other.m_mush_name="Other script world";
        other.m_strWorldID="123456789012345678901234";
        require(!engine.Parse("local names,ids=GetWorldList(),GetWorldIdList(); "
            "assert(#names==#ids); for i,n in ipairs(names) do if n=='Other script world' then "
            "assert(ids[i]=='123456789012345678901234'); return end end; error('missing open world')",
            "Open world lists"),"Lua lists each registered document and its corresponding ID");
        require(!engine.Parse("held=GetWorld('Other script world'); assert(tostring(held)=='world'); "
            "assert(held:GetEntity('amp')==''); held:SetEntity('amp','other'); "
            "assert(held:GetEntity('amp')=='other' and GetEntity('amp')=='custom'); "
            "assert(held:SetVariable('cross','yes')==error_code.eOK)","Cross-world bindings"),"original cross-world userdata dispatch");
        CVariable *value=nullptr;
        require(other.GetVariableMap().Lookup("cross",value)&&value->strContents=="yes","cross-world variable target");
    }
    require(!engine.Parse("local ok,err=pcall(function() held:SetVariable('gone','x') end); "
        "assert(not ok and err:find('world is no longer available'))", "Closed world userdata"),"original stale-world check");
    require(!engine.ParseLua("callbacks={}; function callbacks.trigger(n,s,w,extra,styles) test_wait(); "
        "assert(n==17 and s=='say torch'); assert(w[0]=='say torch' and w[1]=='torch' and w.item=='torch'); "
        "assert(extra.context=='world'); assert(#styles==1 and styles[1].text=='torch'); "
        "assert(styles[1].length==5 and styles[1].textcolour==255 and styles[1].backcolour==0 and styles[1].style==1); "
        "return false end; function callbacks.transform(s) return s..string.char(0)..'done' end; "
        "function callbacks.zero() return 0 end; function callbacks.yes() test_wait(); return true end; "
        "function callbacks.fail() error('CALLBACK_ERROR') end", "Callback definitions"),"script definitions");
    require(engine.GetLuaDispid("callbacks.trigger")==1,"original dotted function lookup");
    require(engine.GetLuaDispid("callbacks.nope")==DISPID_UNKNOWN,"missing function lookup");
    require(engine.GetLuaDispid("callbacks.trigger.invalid")==DISPID_UNKNOWN,"function is not a nested table");
    require(lua_gettop(engine.L)==0,"lookup clears Lua stack");
    std::unique_ptr<t_regexp> regexp(regcomp("^say (?<item>.*)$"));
    require(mushregexp::regexec(regexp.get(),"say torch"),"capture setup");
    list<double> numbers{17};list<string> strings{"say torch"};map<string,string> table{{"context","world"}};
    CPaneLine line;line.AddStyle(CPaneStyle("torch",255,0,1));
    DISPID dispatch=1;long count=0;bool result=true;world.m_iNoteStyle=4;
    require(!engine.ExecuteLua(dispatch,"callbacks.trigger",eTriggerFired,"trigger","test",
        numbers,strings,count,regexp.get(),&table,&line,&result),"original wildcard/style callback");
    require(!result&&count==1&&dispatch==1,"boolean result and invocation count");
    require(world.m_iNoteStyle==4&&world.m_iCurrentActionSource==eUnknownActionSource,"style/action restored");
    require(lua_gettop(engine.L)==0&&world.m_iScriptTimeTaken>0,"stack cleanup and real script timing");
    CString transformed;
    require(!engine.ExecuteLua(dispatch,"callbacks.transform",eUserTyping,"alias","test",
        "input",count,transformed),"string-result overload");
    require(transformed.GetLength()==10&&transformed.str()==std::string("input\0done",10),"binary string result preserved");
    numbers.clear();strings.clear();
    require(!engine.ExecuteLua(dispatch,"callbacks.zero",eDontChangeAction,"plugin","test",
        numbers,strings,count,nullptr,nullptr,nullptr,&result)&&!result,"numeric zero means false");
    PluginImportContext plugin;world.m_CurrentPlugin=&plugin;
    require(!engine.Parse("assert(SetVariable('context','plugin')==error_code.eOK); "
        "assert(GetVariable('context')=='plugin' and GetVariable('unicode')==nil); "
        "assert(GetAlphaOption('password')==nil); "
        "assert(SetAlphaOption('name','forbidden')==error_code.ePluginCannotSetOption)",
        "Plugin variable/options"),"original plugin storage and option restrictions");
    require(!engine.ExecuteLua(dispatch,"callbacks.yes",eDontChangeAction,"plugin","test",
        numbers,strings,count,nullptr,nullptr,nullptr,&result)&&result,"boolean true result");
    require(plugin.m_iScriptTimeTaken>0,"plugin-context script timing");world.m_CurrentPlugin=nullptr;
    long before=count;
    require(engine.ExecuteLua(dispatch,"callbacks.fail",eTriggerFired,"trigger","test",
        numbers,strings,count,nullptr,nullptr,nullptr,nullptr),"callback error returned");
    require(dispatch==DISPID_UNKNOWN&&count==before&&error.find("CALLBACK_ERROR")!=std::string::npos&&
        error.find("stack traceback")!=std::string::npos,"error disables routine and reports traceback");
    require(!engine.ExecuteLua(dispatch,"callbacks.yes",eTriggerFired,"trigger","test",
        numbers,strings,count,nullptr,nullptr,nullptr,nullptr)&&count==before,"disabled callback skipped");
    require(engine.ParseLua("function broken(","Bad source")&&error.find("Compile error")!=std::string::npos,"compile error notification");
    require(!engine.ParseLua("assert(2+2==4)","Recovery"),"parse recovers after error");
    world.m_ScriptEngine=&engine;CString extra;
    world.SendTo(eSendToScript,"inline_marker=42",false,false,"Inline script","",extra);
    require(!engine.Parse("assert(inline_marker==42)","Inline result"),"original SendTo reaches real world engine");
    {
        PluginImportContext context;CScriptEngine pluginEngine(world);
        require(!pluginEngine.CreateScriptEngine(),"plugin-context Lua engine creation");
        context.m_ScriptEngine=&pluginEngine;world.m_CurrentPlugin=&context;
        world.SendTo(eSendToScript,"plugin_marker=17; assert(inline_marker==nil)",false,false,"Plugin inline","",extra);
        require(!pluginEngine.Parse("assert(plugin_marker==17)","Plugin result"),"original SendTo selects plugin engine");
        world.m_CurrentPlugin=nullptr;
        require(!engine.Parse("assert(plugin_marker==nil and inline_marker==42)","World isolation"),"independent Lua states");
    }
    BindLuaCallbacks(world);
    {
        PluginImportContext context;
        CScriptEngine pluginEngine(world);
        require(!pluginEngine.CreateScriptEngine(),"deferred plugin Lua engine");
        context.m_ScriptEngine=&pluginEngine;
        ParagraphTriggers deferred;
        deferred.styled.AddStyle(CPaneStyle("north ",255,0,1));
        deferred.styled.AddStyle(CPaneStyle("gate",0,16777215,2));
        const char *inspect=R"lua(
            local runs=TriggerStyleRuns
            assert(#runs==2 and runs[1].text=='north ' and runs[1].length==6)
            assert(runs[1].textcolour==255 and runs[1].backcolour==0 and runs[1].style==1)
            assert(runs[2].text=='gate' and runs[2].length==4)
            assert(runs[2].textcolour==0 and runs[2].backcolour==16777215 and runs[2].style==2)
            observed=runs
        )lua";
        deferred.deferred.push_back(ScriptItem(nullptr,inspect,"World trigger"));
        deferred.deferred.push_back(ScriptItem(&context,inspect,"Plugin trigger"));
        world.FinishParagraph(deferred);
        require(!engine.Parse("assert(observed==TriggerStyleRuns); observed[1].text='world'","World styles"),
                "deferred world trigger receives original style runs");
        require(!pluginEngine.Parse("assert(observed==TriggerStyleRuns and observed[1].text=='north ')","Plugin styles"),
                "deferred plugin trigger receives independent style runs");
    }
    require(!engine.Parse(
        "function native_alias(name,line,w) assert(name=='alias_cb' and line=='cast torch' and w[1]=='torch'); SetVariable('alias_result',w[1]) end; "
        "function native_trigger(name,line,w,styles) assert(name=='trigger_cb' and line=='hit goblin' and w[1]=='goblin'); "
        "assert(#styles==1 and styles[1].text=='hit goblin'); SetVariable('trigger_result',w[1]) end; "
        "function native_timer(name) assert(name=='timer_cb'); SetVariable('timer_result',name) end; "
        "function native_open() SetVariable('open_result','yes') end", "Native callback definitions"),"native callback source");
    loadCallbacks(world,"<muclient><aliases><alias name='alias_cb' enabled='y' match='cast *' script='native_alias' send_to='2'><send>ALIAS_ACTION</send></alias></aliases>"
        "<triggers><trigger name='deferred_cb' enabled='y' match='hit *' sequence='1' keep_evaluating='y' send_to='14' omit_from_output='y'>"
        "<send>SetVariable('deferred_text', TriggerStyleRuns[1].text)</send></trigger><trigger name='trigger_cb' enabled='y' match='hit *' sequence='20' script='native_trigger' send_to='2'><send>TRIGGER_ACTION</send></trigger></triggers>"
        "<timers><timer name='timer_cb' enabled='y' second='1' one_shot='y' script='native_timer' send_to='2'><send>TIMER_ACTION</send></timer></timers></muclient>");
    world.m_strWorldOpen="native_open";
    require(!world.FindAllEntryPoints()&&world.m_dispidWorldOpen==1,"original global/item entry lookup");
    require(world.Execute("cast torch")==eOK,"alias action dispatch");
    CAlias *alias=nullptr;require(world.GetAliasMap().Lookup("alias_cb",alias)&&alias->nInvocationCount==1&&!alias->bExecutingScript,"original alias callback lifecycle");
    auto callbackLine=std::make_unique<CLine>(0,32,0,WHITE,BLACK,false);const char text[]="hit goblin";
    std::memcpy(callbackLine->text,text,sizeof(text)-1);callbackLine->len=sizeof(text)-1;callbackLine->styleList.GetTail()->iLength=callbackLine->len;callbackLine->hard_return=true;
    CLineList paragraph;paragraph.AddTail(callbackLine.get());auto processed=world.BeginParagraph(paragraph);world.FinishParagraph(*processed);
    require(processed->omit,"incoming trigger marks the line for omission");
    world.m_LineList.AddTail(callbackLine.get());
    require(!engine.Parse(
        "Bookmark(1,true); assert(GetLineInfo(1).bookmark); Bookmark(2,true); "
        "Bookmark(1,false); assert(not GetLineInfo(1,7)); "
        "local l=GetLineInfo(1); local s=GetStyleInfo(1,1); "
        "assert(l.text=='hit goblin' and l.newline and GetLineInfo(1,2)==#l.text); "
        "assert(s.text==l.text and s.column==1 and GetStyleInfo(1,0,2)[1]==#l.text); "
        "assert(GetLineInfo(0)==nil and GetStyleInfo(1,99)==nil)","Inspect trigger line"),
        "Lua reads line and style fields from a paragraph without a window");
    world.m_LineList.RemoveAll();
    require(!engine.Parse("assert(GetRecentLines(1)=='hit goblin' and GetRecentLines(0)=='')","Recent lines"),
            "recent incoming lines include omitted trigger matches");
    require(world.GetVariable("deferred_text").bstrVal=="hit goblin",
            "received line exposes fresh styles to the script after omission");
    CTrigger *trigger=nullptr;require(world.GetTriggerMap().Lookup("trigger_cb",trigger)&&trigger->nInvocationCount==1&&!trigger->bExecutingScript,"original trigger callback lifecycle");
    CTimer *timer=nullptr;require(world.GetTimerMap().Lookup("timer_cb",timer),"named timer loaded");
    timer->tFireTime=CmcDateTime::GetTimeNow()-CmcDateTimeSpan(0,0,0,2);world.CheckTimers();
    require(!world.GetTimerMap().Lookup("timer_cb",timer),"successful scripted one-shot cleanup");
    require(!engine.Parse("assert(GetVariable('alias_result')=='torch' and GetVariable('trigger_result')=='goblin' and GetVariable('timer_result')=='timer_cb')", "Callback results"),"original document dispatch reached Lua callbacks");
    loadCallbacks(world,"<muclient><timers><timer name='missing_cb' enabled='y' second='1' one_shot='y' script='no_such_timer' send_to='2'><send>MISSING_ACTION</send></timer></timers></muclient>");
    require(world.FindAllEntryPoints()&&error.find("no_such_timer")!=std::string::npos,"missing entry point report");
    require(world.GetTimerMap().Lookup("missing_cb",timer),"missing callback timer loaded");
    timer->tFireTime=CmcDateTime::GetTimeNow()-CmcDateTimeSpan(0,0,0,2);world.CheckTimers();
    require(world.GetTimerMap().Lookup("missing_cb",timer),"original missing-script timer skip preserves one-shot");
    world.m_ScriptEngine=nullptr;
    {
        char path[]="/tmp/mush-lua-script-XXXXXX";int fd=mkstemp(path);require(fd>=0,"script source file");close(fd);
        struct Remove {const char *path;~Remove(){unlink(path);}} remove{path};
        auto write=[&](const char *text,int offset){
            {std::ofstream out(path);out<<text;}
            utimbuf stamp{};stamp.actime=std::time(nullptr);stamp.modtime=stamp.actime+offset;
            require(utime(path,&stamp)==0,"distinct script modification time");
        };
        std::vector<bool> watches;std::string lifecycleError;
        WorldOptions loaded;BindLuaCallbacks(loaded);
        loaded.m_strScriptFilename=path;loaded.m_strWorldOpen="loaded_open";loaded.m_strScriptPrefix="/";
        loaded.onScriptWatch=[&](bool start){watches.push_back(start);};
        loaded.onScriptError=[&](const CString &text){lifecycleError=text.str();};
        CString oldSandbox=App.m_strLuaScript;App.m_strLuaScript="sandbox_marker=17; Execute('/SetVariable(\"sandbox_self\",\"yes\")')";
        write("assert(sandbox_marker==17 and GetVariable('sandbox_self')=='yes'); old_only=42; SetVariable('version','A'); "
            "function loaded_open() SetVariable('open_result','A') end; "
            "shutdown=newproxy(true); getmetatable(shutdown).__gc=function() SetVariable('closed','yes') end",0);
        require(!loaded.CreateScriptEngine()&&loaded.m_ScriptEngine&&loaded.m_nativeScriptOwner,"original script file startup");
        InvokeWorldHandler(loaded,loaded.m_dispidWorldOpen,loaded.m_strWorldOpen,"world open","test open");
        require(!loaded.m_ScriptEngine->Parse("assert(GetVariable('open_result')=='A')","Open result"),"original global event lookup/dispatch");
        write("assert(old_only==nil and sandbox_marker==17); SetVariable('version','B'); "
            "function loaded_open() SetVariable('open_result','B') end",2);
        loaded.m_nReloadOption=eReloadAlways;loaded.OnScriptFileChanged();
        require(loaded.m_ScriptEngine&&!loaded.m_ScriptEngine->Parse(
            "assert(GetVariable('version')=='B' and GetVariable('closed')=='yes' and GetVariable('open_result')=='A')",
            "Reload result"),"reload creates a fresh state and finalizes while document data lives");
        require(watches.size()==3&&watches[0]&&!watches[1]&&watches[2],"native watch start/stop follows original lifecycle");
        write("function broken(",4);loaded.OnScriptFileChanged();
        require(!loaded.m_ScriptEngine&&!loaded.m_nativeScriptOwner&&loaded.m_bSyntaxErrorOnly&&
            lifecycleError.find("Compile error")!=std::string::npos,"original parse failure disables scripting");
        loaded.DisableScripting();App.m_strLuaScript=oldSandbox;
    }
    {
        bool previous=App.m_bEnablePackageLibrary;App.m_bEnablePackageLibrary=false;
        CScriptEngine restricted(world);
        require(!restricted.CreateScriptEngine(),"restricted Lua engine creation");
        require(!restricted.Parse("assert(package.loadlib==nil and package.loaders[3]==nil and package.loaders[4]==nil)",
            "Package preference"),"original package-library preference");App.m_bEnablePackageLibrary=previous;
    }
    engine.CloseLua();engine.CloseLua();
    require(engine.L==nullptr&&engine.GetLuaDispid("callbacks.yes")==DISPID_UNKNOWN,"idempotent close");
    puts("Original MUSHclient Lua dispatch regression passed");return 0;
 }catch(const std::exception &e){fprintf(stderr,"Script regression: %s\n",e.what());return 1;}
}
