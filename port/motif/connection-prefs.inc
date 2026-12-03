// Store application preferences outside individual world XML files, using
// the original prefs table and option names.
string preferencesPath;
void loadConnectionPreferences() {
    if(preferencesPath.empty()){
        const char *name="mushclient_prefs.sqlite";
        preferencesPath=Make_Absolute_Path(name).str();
        string appPath=App.m_strMUSHclientFileName.str();
        size_t slash=appPath.rfind('/');
        if(access(preferencesPath.c_str(),F_OK)!=0 && slash!=string::npos){
            string besideApp=appPath.substr(0,slash+1)+name;
            if(access(besideApp.c_str(),F_OK)==0)preferencesPath=besideApp;
        }
    }
    sqlite3 *db=nullptr;
    if(sqlite3_open_v2(preferencesPath.c_str(),&db,SQLITE_OPEN_READONLY,nullptr)==SQLITE_OK){
        sqlite3_stmt *stmt=nullptr;
        if(sqlite3_prepare_v2(db,"SELECT name,value FROM prefs WHERE name IN ('AutoConnectWorlds','ReconnectOnLinkFailure')",-1,&stmt,nullptr)==SQLITE_OK){
            while(sqlite3_step(stmt)==SQLITE_ROW){
                string key=reinterpret_cast<const char*>(sqlite3_column_text(stmt,0));
                bool value=sqlite3_column_int(stmt,1)!=0;
                if(key=="AutoConnectWorlds")autoConnect=value;
                else App.m_bReconnectOnLinkFailure=value;
            }
        }
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);
}
void setConnectionPreference(const char *key,bool &setting) {
    sqlite3 *db=nullptr;
    int rc=sqlite3_open(preferencesPath.c_str(),&db);
    if(rc==SQLITE_OK){
        sqlite3_busy_timeout(db,2000);
        rc=sqlite3_exec(db,"CREATE TABLE IF NOT EXISTS prefs (name VARCHAR(50) NOT NULL PRIMARY KEY, value TEXT NOT NULL)",nullptr,nullptr,nullptr);
    }
    sqlite3_stmt *stmt=nullptr;
    if(rc==SQLITE_OK)rc=sqlite3_prepare_v2(db,"INSERT OR REPLACE INTO prefs(name,value) VALUES(?,?)",-1,&stmt,nullptr);
    if(rc==SQLITE_OK)rc=sqlite3_bind_text(stmt,1,key,-1,SQLITE_STATIC);
    if(rc==SQLITE_OK)rc=sqlite3_bind_int(stmt,2,!setting);
    if(rc==SQLITE_OK)rc=sqlite3_step(stmt);
    if(rc==SQLITE_DONE)setting=!setting;
    else message(shell,string("Cannot save the connection preference: ")+(db?sqlite3_errmsg(db):"out of memory"));
    sqlite3_finalize(stmt);sqlite3_close(db);
}
