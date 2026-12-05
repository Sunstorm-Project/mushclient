// Store application preferences outside individual world XML files, using
// the original prefs table and option names.
string preferencesPath,startupWorlds;
inline static string defaultMacrosFile,defaultAliasesFile,defaultTimersFile,defaultTriggersFile;
bool confirmItemRemoval=true;
inline static string printDestination;
inline static int printFontSize=10,printLeftMargin=15,printTopMargin=15,printLinesPerPage=60;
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
        if(sqlite3_prepare_v2(db,"SELECT name,value FROM prefs WHERE name IN ('AutoConnectWorlds','ReconnectOnLinkFailure','WorldList','DefaultMacrosFile','DefaultAliasesFile','DefaultTimersFile','DefaultTriggersFile','TriggerRemoveCheck','PrinterFontSize','PrinterLeftMargin','PrinterTopMargin','PrinterLinesPerPage','SolarisPrinter')",-1,&stmt,nullptr)==SQLITE_OK){
            while(sqlite3_step(stmt)==SQLITE_ROW){
                string key=reinterpret_cast<const char*>(sqlite3_column_text(stmt,0));
                if(key=="DefaultMacrosFile"){
                    defaultMacrosFile=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                if(key=="DefaultAliasesFile"){
                    defaultAliasesFile=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                if(key=="DefaultTimersFile"){
                    defaultTimersFile=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                if(key=="DefaultTriggersFile"){defaultTriggersFile=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));continue;}
                if(key=="WorldList"){
                    startupWorlds=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                if(key=="SolarisPrinter"){
                    printDestination=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                const int number=sqlite3_column_int(stmt,1);
                if(key=="PrinterFontSize"){printFontSize=std::clamp(number,6,36);continue;}
                if(key=="PrinterLeftMargin"){printLeftMargin=std::clamp(number,0,100);continue;}
                if(key=="PrinterTopMargin"){printTopMargin=std::clamp(number,0,100);continue;}
                if(key=="PrinterLinesPerPage"){printLinesPerPage=std::clamp(number,5,120);continue;}
                bool value=sqlite3_column_int(stmt,1)!=0;
                if(key=="AutoConnectWorlds")autoConnect=value;
                else if(key=="TriggerRemoveCheck")confirmItemRemoval=value;
                else App.m_bReconnectOnLinkFailure=value;
            }
        }
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);
}
bool savePreferences(const std::map<string,string> &values) {
    sqlite3 *db=nullptr;
    int rc=sqlite3_open(preferencesPath.c_str(),&db);
    if(rc==SQLITE_OK){
        sqlite3_busy_timeout(db,2000);
        rc=sqlite3_exec(db,"CREATE TABLE IF NOT EXISTS prefs (name VARCHAR(50) NOT NULL PRIMARY KEY, value TEXT NOT NULL)",nullptr,nullptr,nullptr);
    }
    sqlite3_stmt *stmt=nullptr;
    if(rc==SQLITE_OK)rc=sqlite3_prepare_v2(db,"INSERT OR REPLACE INTO prefs(name,value) VALUES(?,?)",-1,&stmt,nullptr);
    if(rc==SQLITE_OK)rc=sqlite3_exec(db,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr);
    for(const auto &entry:values){
        if(rc!=SQLITE_OK)break;
        rc=sqlite3_bind_text(stmt,1,entry.first.c_str(),-1,SQLITE_TRANSIENT);
        if(rc==SQLITE_OK)rc=sqlite3_bind_text(stmt,2,entry.second.c_str(),-1,SQLITE_TRANSIENT);
        if(rc==SQLITE_OK)rc=sqlite3_step(stmt);
        if(rc==SQLITE_DONE)rc=sqlite3_reset(stmt);
    }
    if(rc==SQLITE_OK)rc=sqlite3_exec(db,"COMMIT",nullptr,nullptr,nullptr);
    if(rc!=SQLITE_OK)message(shell,string("Cannot save preference: ")+(db?sqlite3_errmsg(db):"out of memory"));
    sqlite3_finalize(stmt);sqlite3_close(db);
    return rc==SQLITE_OK;
}
bool savePreference(const char *key,const string &value){return savePreferences({{key,value}});}
void setConnectionPreference(const char *key,bool &setting){
    if(!savePreference(key,setting?"0":"1"))return;
    setting=!setting;
    if(windows && &setting==&autoConnect)
        for(auto &client:windows->clients)client->autoConnect=autoConnect;
}
std::vector<string> startupPaths() const{
    std::vector<string> paths;
    size_t start=0;
    while(start<startupWorlds.size()){
        size_t end=startupWorlds.find('*',start);
        if(end!=start)paths.push_back(startupWorlds.substr(start,end-start));
        if(end==string::npos)break;
        start=end+1;
    }
    return paths;
}
