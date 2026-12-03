// Original database API contracts against the bundled SQLite engine.
#pragma once
static void testDatabaseApi(){
    char path[]="/tmp/mush-database-XXXXXX";int fd=mkstemp(path);
    require(fd>=0,"database fixture file");close(fd);
    struct File {const char *path;~File(){unlink(path);}} file{path};
    std::string error,notes;
    {
        WorldOptions doc;BindLuaCallbacks(doc);
        require(sqlite3_initialize()==SQLITE_OK,"SQLite initialization");
        const auto memoryBefore=sqlite3_memory_used();
        for(int i=0;i<3;++i)require(doc.DatabaseOpen("failed","/dev/null/impossible.sqlite",6)==SQLITE_CANTOPEN,
            "failed database open status");
        require(sqlite3_memory_used()==memoryBefore&&doc.m_Databases.empty(),
            "failed database opens release SQLite handles");
        doc.onScriptError=[&](const CString &text){error=text.str();};
        doc.onTell=[&](const CString &text){notes+=text.str();};
        doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
        require(!doc.m_ScriptEngine->CreateScriptEngine(),"database API engine");
        doc.SetVariable("database_path",path);
        auto run=[&](const char *code){if(doc.m_ScriptEngine->Parse(code,"Original database API regression"))
            throw std::runtime_error("Database API: "+error);};
        run(R"lua(
assert(DatabaseList()==nil and DatabaseInfo('missing',1)==nil)
assert(DatabaseClose('missing')==-1 and DatabaseError('missing')=='database id not found')
assert(DatabaseOpen('memory',':memory:',6)==0)
assert(DatabaseOpen('memory',':memory:',6)==0 and DatabaseOpen('memory','other',6)==-6)
assert(DatabaseStep('memory')==-4 and DatabaseFinalize('memory')==-4)
assert(DatabaseExec('memory','create table test (id integer primary key, name text, weight real, optional text)')==0)
assert(DatabaseExec('memory',"insert into test values (4294967297, 'torch', 1.25, null)")==0)
assert(DatabaseLastInsertRowid('memory')=='4294967297')
assert(DatabaseChanges('memory')==1 and DatabaseTotalChanges('memory')==1)
assert(DatabasePrepare('memory','select name, weight, optional from test')==0)
assert(DatabaseColumns('memory')==3 and DatabaseColumnName('memory',1)=='name')
assert(table.concat(DatabaseColumnNames('memory'),',')=='name,weight,optional')
assert(DatabaseColumnValue('memory',1)==nil and DatabasePrepare('memory','select 1')==-3)
assert(DatabaseExec('memory','select 1')==-3)
assert(DatabaseStep('memory')==100 and DatabaseInfo('memory',2)==true and DatabaseInfo('memory',3)==true)
assert(DatabaseColumnText('memory',1)=='torch' and DatabaseColumnValue('memory',2)==1.25)
assert(DatabaseColumnType('memory',1)==3 and DatabaseColumnType('memory',2)==2 and DatabaseColumnType('memory',3)==5)
assert(DatabaseColumnValue('memory',3)==nil and DatabaseColumnType('memory',0)==-7)
local values=DatabaseColumnValues('memory'); assert(values[1]=='torch' and values[2]==1.25 and values[3]==nil)
assert(DatabaseInfo('memory',1)==':memory:' and DatabaseInfo('memory',4)==3)
assert(DatabaseReset('memory')==0 and DatabaseStep('memory')==100)
assert(DatabaseStep('memory')==101 and DatabaseFinalize('memory')==0)
assert(DatabaseInfo('memory',2)==false and DatabaseInfo('memory',3)==false)
assert(DatabaseGetField('memory','select 123')==123)
assert(DatabaseGetField('memory','select null')==nil)
assert(DatabaseGetField('memory','select name from test where 0')==nil)
assert(DatabaseExec('memory','invalid sql')==1 and DatabaseError('memory'):find('syntax'))
assert(DatabaseExec('memory','begin; update test set name="lamp"; rollback;')==0)
assert(DatabaseGetField('memory','select name from test')=='torch')
assert(DatabaseExec('memory','create virtual table search using fts3(content)')==0)
assert(DatabaseExec('memory',"insert into search values ('torch light')")==0)
assert(DatabaseGetField('memory',"select count(*) from search where search match 'torch'")==1)
assert(DatabaseExec('memory','create virtual table region using rtree(id,minX,maxX,minY,maxY)')==0)
assert(DatabaseGetField('memory',"select soundex('torch')")=='T620')
local uri='file:mushclient-api-fixture?mode=memory&cache=shared'
assert(DatabaseOpen('uri_a',uri,6)==0 and DatabaseExec('uri_a','create table shared_uri(n); insert into shared_uri values(17)')==0)
assert(DatabaseOpen('uri_b',uri,6)==0 and DatabaseGetField('uri_b','select n from shared_uri')==17)
assert(DatabaseClose('uri_a')==0 and DatabaseClose('uri_b')==0)
assert(DatabaseOpen('disk',GetVariable('database_path'),6)==0)
assert(DatabaseExec('disk','create table saved(value text); insert into saved values ("persisted")')==0)
assert(DatabaseClose('disk')==0 and DatabaseOpen('disk',GetVariable('database_path'),2)==0)
assert(DatabaseGetField('disk','select value from saved')=='persisted')
assert(#DatabaseList()==2)
finalizer=newproxy(true)
getmetatable(finalizer).__gc=function() Note(DatabaseGetField('memory',"select 'database survives finalizers'")) end
)lua");
        PluginImportContext plugin;doc.m_CurrentPlugin=&plugin;
        run("assert(DatabaseGetField('memory','select name from test')=='torch'); assert(DatabaseOpen('shared',':memory:',6)==0)");
        doc.m_CurrentPlugin=nullptr;
        run("assert(DatabaseInfo('shared',1)==':memory:' and DatabaseClose('shared')==0)");
        run("assert(DatabasePrepare('disk','select value from saved')==0 and DatabaseStep('disk')==100)");
    }
    require(notes.find("database survives finalizers")!=std::string::npos,"database lifetime through Lua finalizer");
    // A leaked read cursor would retain a lock and block this second connection.
    WorldOptions reopened;
    require(reopened.DatabaseOpen("verify",path,SQLITE_OPEN_READWRITE)==SQLITE_OK&&
        reopened.DatabaseExec("verify","insert into saved values ('after close')")==SQLITE_OK,
        "world close finalizes outstanding statements and releases database locks");
}
