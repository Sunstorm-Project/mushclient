// Original associative-array contracts, including Lua table import/list forms.
#pragma once
static void testArrayApi(){
    std::string error,notes;WorldOptions doc;BindLuaCallbacks(doc);
    doc.onScriptError=[&](const CString &text){error=text.str();};
    doc.onTell=[&](const CString &text){notes+=text.str();};
    doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
    require(!doc.m_ScriptEngine->CreateScriptEngine(),"array API engine");
    auto run=[&](const char *code){if(doc.m_ScriptEngine->Parse(code,"Original array API regression"))
        throw std::runtime_error("Array API: "+error);};
    run(R"lua(
assert(ArrayCount()==0 and ArrayListAll()==nil and ArrayGet('missing','key')==nil)
assert(ArraySize('missing')==0 and not ArrayExists('missing') and not ArrayKeyExists('missing','key'))
assert(ArrayDelete('missing')==error_code.eArrayDoesNotExist)
assert(ArrayCreate('a')==0 and ArrayCreate('a')==error_code.eArrayAlreadyExists)
assert(ArrayListKeys('a')==nil and ArrayListValues('a')==nil and next(ArrayList('a'))==nil)
assert(select('#',ArrayList('missing'))==0)
assert(ArrayExport('a')=='' and ArrayGetFirstKey('a')==nil and ArrayGetLastKey('a')==nil)
assert(ArraySet('a','10','ten')==0 and ArraySet('a','2','two')==0 and ArraySet('a','-1','minus')==0)
assert(ArraySet('a','name','torch')==0 and ArraySet('a','name','lamp')==error_code.eSetReplacingExistingValue)
assert(ArrayKeyExists('a','name') and not ArrayKeyExists('a','NAME'))
local keys=ArrayListKeys('a'); assert(table.concat(keys,',')=='-1,2,10,name')
assert(table.concat(ArrayListValues('a'),',')=='minus,two,ten,lamp')
assert(ArrayGetFirstKey('a')=='-1' and ArrayGetLastKey('a')=='name' and ArrayList('a').name=='lamp')
assert(ArrayImport('a','new,value,odd')==error_code.eArrayNotEvenNumberOfValues and not ArrayKeyExists('a','new'))
assert(ArrayImport('a','name,updated,extra,yes')==error_code.eImportedWithDuplicates)
assert(ArrayGet('a','name')=='updated' and ArrayGet('a','extra')=='yes')
assert(ArrayImport('a',{table_key='table value',numeric_value=42})==0 and ArrayGet('a','numeric_value')=='42')
assert(not pcall(ArrayImport,'a',{[1]='wrong key type'}))
assert(ArrayCreate('b')==0 and ArrayImport('b',ArrayExport('a'))==0)
for key,value in pairs(ArrayList('a')) do assert(ArrayGet('b',key)==value) end
assert(ArrayExport('a','')==error_code.eBadDelimiter and ArrayExportKeys('a','xx')==error_code.eBadDelimiter)
assert(ArrayImport('a','x,y','\\')==error_code.eBadDelimiter)
assert(ArrayExport('missing')==error_code.eArrayDoesNotExist)
assert(ArrayDeleteKey('a','missing')==error_code.eKeyDoesNotExist and ArrayDeleteKey('a','extra')==0)
assert(ArrayClear('b')==0 and ArraySize('b')==0)
assert(ArraySet('b','comma,key','slash\\value, data')==0)
assert(ArraySet('b','empty','')==0)
assert(ArrayCreate('roundtrip')==0 and ArrayImport('roundtrip',ArrayExport('b'))==0)
assert(ArrayGet('roundtrip','comma,key')=='slash\\value, data' and ArrayGet('roundtrip','empty')=='')
assert(ArrayExportKeys('b')=='comma\\,key,empty')
assert(ArrayCount()==3 and table.concat(ArrayListAll(),',')=='a,b,roundtrip')
assert(ArrayDelete('roundtrip')==0 and ArrayDelete('b')==0)
assert(ArrayCreate('2')==0 and ArrayCreate('10')==0)
assert(table.concat(ArrayListAll(),',')=='2,10,a')
assert(ArrayCreate('lifetime')==0 and ArraySet('lifetime','value','world arrays survive finalizers')==0)
finalizer=newproxy(true)
getmetatable(finalizer).__gc=function() Note(ArrayGet('lifetime','value')) end
)lua");
    PluginImportContext plugin;doc.m_CurrentPlugin=&plugin;
    run("assert(ArrayCount()==0 and ArrayCreate('a')==0 and ArraySet('a','name','plugin')==0)");
    doc.m_CurrentPlugin=nullptr;
    run("assert(ArrayGet('a','name')=='updated')");
    doc.DisableScripting();
    require(notes.find("world arrays survive finalizers")!=std::string::npos,"world arrays live through Lua finalizers");
}
