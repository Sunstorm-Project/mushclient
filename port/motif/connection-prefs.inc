// Store application preferences outside individual world XML files, using
// the original prefs table and option names.
string preferencesPath,startupWorlds;
inline static std::map<string,string> storedPreferences;
inline static string defaultMacrosFile,defaultAliasesFile,defaultTimersFile,defaultTriggersFile,defaultColoursFile;
inline static string defaultInputFont,defaultOutputFont;
bool confirmItemRemoval=true;
inline static bool showStartupTips=true;
inline static bool midiMt32=false,midiSkipSetup=false;
string midiSetupPath() const{
    const char *home=getenv("HOME");
    if(!home || home[0]!='/'){
        const auto *user=getpwuid(getuid());
        if(!user || !user->pw_dir || user->pw_dir[0]!='/')return {};
        home=user->pw_dir;
    }
    const string folder=string(home)+"/.mushclient/";
    const string official=folder+"MTGM.MID";
    struct stat info{};
    const string lower=folder+"mtgm.mid";
    if(access(official.c_str(),R_OK)!=0 && stat(lower.c_str(),&info)==0 && S_ISREG(info.st_mode))return lower;
    return official;
}
void configureFrameMidi(){
    frameSound.configureMidi(midiMt32 && !midiSkipSetup?midiSetupPath():string());
}
inline static int nextTipIndex=0;
inline static int pluginSortColumn=0;
inline static bool pluginSortReverse=false;
inline static string storedTipsRevision;
inline static string namePartsPath="names.txt";
inline static unsigned parenMatchFlags=mushworld::defaultParenMatchFlags;
inline static string printDestination;
inline static int printFontSize=10,printLeftMargin=15,printTopMargin=15,printLinesPerPage=60;
static CString directoryPreference(CString path){
    path.Replace("\\","/");
    if(!path.IsEmpty() && path.Right(1)!="/")path+="/";
    return path;
}
static CString browsingDirectory(const CString &preference){
    const CString directory=Make_Absolute_Path(preference);
    struct stat info{};
    return stat(directory,&info)==0 && S_ISDIR(info.st_mode)?
           directoryPreference(directory):directoryPreference(Make_Absolute_Path(""));
}
void configureWorldPicker(Widget picker,const CString &preference){
    XmString directory=label(browsingDirectory(preference).str()), pattern=label("*.mcl");
    XtVaSetValues(picker,XmNdirectory,directory,XmNpattern,pattern,NULL);
    XmStringFree(directory);XmStringFree(pattern);
}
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
        if(sqlite3_prepare_v2(db,"SELECT name,value FROM prefs",-1,&stmt,nullptr)==SQLITE_OK){
            std::map<string,string> loadedPreferences;
            int step;
            while((step=sqlite3_step(stmt))==SQLITE_ROW){
                const auto *name=reinterpret_cast<const char*>(sqlite3_column_text(stmt,0));
                const auto *stored=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                if(!name || !stored)continue;
                string key=name;
                loadedPreferences.emplace(key,stored);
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
                if(key=="DefaultColoursFile"){defaultColoursFile=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));continue;}
                if(key=="DefaultInputFont" || key=="DefaultOutputFont"){
                    const auto *name=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    (key=="DefaultInputFont"?defaultInputFont:defaultOutputFont)=name?name:"";
                    continue;
                }
                if(key=="WorldList"){
                    startupWorlds=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                CString *directory=nullptr;
                if(key=="PluginsDirectory")directory=&App.m_strPluginsDirectory;
                if(key=="StateFilesDirectory")directory=&App.m_strDefaultStateFilesDirectory;
                if(key=="DefaultWorldFileDirectory")directory=&App.m_strDefaultWorldFileDirectory;
                if(key=="DefaultLogFileDirectory")directory=&App.m_strDefaultLogFileDirectory;
                if(directory){
                    *directory=directoryPreference(reinterpret_cast<const char*>(sqlite3_column_text(stmt,1)));
                    continue;
                }
                if(key=="DefaultNameGenerationFile"){
                    const auto *path=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    if(path&&*path)namePartsPath=path;
                    continue;
                }
                if(key=="SolarisPrinter"){
                    printDestination=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                const int number=sqlite3_column_int(stmt,1);
                if(key==toolbarPositionPreference){
                    loadToolbarPositions(stored);
                    continue;
                }
                if(key=="AlwaysOnTop"){alwaysOnTop=number!=0;continue;}
                if(key=="SolarisToolbarMask"){
                    for(unsigned i=0;i<toolbarVisible.size();++i)toolbarVisible[i]=(number&(1<<i))!=0;
                    continue;
                }
                if(key=="Plugins List Sort Sequence"){pluginSortColumn=number;continue;}
                if(key=="Plugins List Sort Reverse"){pluginSortReverse=number!=0;continue;}
                if(key=="SolarisMidiMt32"){midiMt32=number!=0;continue;}
                if(key=="SolarisMidiSkipSetup"){midiSkipSetup=number!=0;continue;}
                if(key=="Tip_StartUp"){showStartupTips=number==0;continue;}
                if(key=="Tip_FilePos"){nextTipIndex=number;continue;}
                if(key=="Tip_TimeStamp"){
                    storedTipsRevision=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1));
                    continue;
                }
                if(key=="ParenMatchFlags"){parenMatchFlags=number;continue;}
                if(key=="PrinterFontSize"){printFontSize=std::clamp(number,6,36);continue;}
                if(key=="PrinterLeftMargin"){printLeftMargin=std::clamp(number,0,100);continue;}
                if(key=="PrinterTopMargin"){printTopMargin=std::clamp(number,0,100);continue;}
                if(key=="PrinterLinesPerPage"){printLinesPerPage=std::clamp(number,5,120);continue;}
                bool value=sqlite3_column_int(stmt,1)!=0;
                if(key=="AppendToLogFiles")App.m_bAppendToLogFiles=value;
                else if(key=="ConfirmLogFileClose")App.m_bConfirmLogFileClose=value;
                else if(key=="AutoConnectWorlds")autoConnect=value;
                else if(key=="AllowLoadingDlls")App.m_bEnablePackageLibrary=value;
                else if(key=="ConfirmBeforeClosingWorld")App.m_bConfirmBeforeClosingWorld=value;
                else if(key=="ConfirmBeforeSavingVariables")App.m_bConfirmBeforeSavingVariables=value;
                else if(key=="TriggerRemoveCheck")confirmItemRemoval=value;
                else if(key=="ReconnectOnLinkFailure")App.m_bReconnectOnLinkFailure=value;
            }
            if(step==SQLITE_DONE)storedPreferences=std::move(loadedPreferences);
        }
        sqlite3_finalize(stmt);
        loadRecentWorlds(db);
    }
    sqlite3_close(db);
}
bool globalPreferenceValue(const string &name,CString &value) const{
    if(name=="Locale" && !translatorLocale.IsEmpty())value=translatorLocale;
    else if(name=="AutoConnectWorlds")value=autoConnect?"1":"0";
    else if(name=="ReconnectOnLinkFailure")value=App.m_bReconnectOnLinkFailure?"1":"0";
    else if(name=="AppendToLogFiles")value=App.m_bAppendToLogFiles?"1":"0";
    else if(name=="ConfirmLogFileClose")value=App.m_bConfirmLogFileClose?"1":"0";
    else if(name=="AllowLoadingDlls")value=App.m_bEnablePackageLibrary?"1":"0";
    else if(name=="ConfirmBeforeClosingWorld")value=App.m_bConfirmBeforeClosingWorld?"1":"0";
    else if(name=="ConfirmBeforeSavingVariables")value=App.m_bConfirmBeforeSavingVariables?"1":"0";
    else if(name=="TriggerRemoveCheck")value=confirmItemRemoval?"1":"0";
    else if(name=="ParenMatchFlags")value=CString(std::to_string(parenMatchFlags));
    else if(name=="PrinterFontSize")value=CString(std::to_string(printFontSize));
    else if(name=="PrinterLeftMargin")value=CString(std::to_string(printLeftMargin));
    else if(name=="PrinterTopMargin")value=CString(std::to_string(printTopMargin));
    else if(name=="PrinterLinesPerPage")value=CString(std::to_string(printLinesPerPage));
    else if(name=="DefaultInputFont")value=CString(defaultInputFont);
    else if(name=="DefaultOutputFont")value=CString(defaultOutputFont);
    else if(name=="PluginsDirectory")value=App.m_strPluginsDirectory;
    else if(name=="StateFilesDirectory")value=App.m_strDefaultStateFilesDirectory;
    else if(name=="DefaultWorldFileDirectory")value=App.m_strDefaultWorldFileDirectory;
    else if(name=="DefaultLogFileDirectory")value=App.m_strDefaultLogFileDirectory;
    else {
        const auto found=storedPreferences.find(name);
        if(found==storedPreferences.end())return false;
        value=CString(found->second);
    }
    return true;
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
    if(rc==SQLITE_OK)
        for(const auto &entry:values)storedPreferences[entry.first]=entry.second;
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

static constexpr size_t recentWorldLimit=10; // Original LoadStdProfileSettings limit.
inline static std::vector<string> recentWorlds;
inline static unsigned long recentWorldRevision=0;
Widget recentWorldItems[recentWorldLimit]{};
unsigned long renderedRecentWorldRevision=~0UL;

void loadRecentWorlds(sqlite3 *db){
    sqlite3_stmt *stmt=nullptr;
    if(sqlite3_prepare_v2(db,"SELECT path FROM recent_worlds ORDER BY sequence DESC LIMIT 10",
                           -1,&stmt,nullptr)!=SQLITE_OK)return;
    std::vector<string> paths;
    while(sqlite3_step(stmt)==SQLITE_ROW){
        const auto *path=reinterpret_cast<const char*>(sqlite3_column_text(stmt,0));
        if(path&&*path)paths.emplace_back(path);
    }
    sqlite3_finalize(stmt);
    if(paths!=recentWorlds){
        recentWorlds=std::move(paths);
        ++recentWorldRevision;
    }
}

void rememberRecentWorld(const string &path){
    if(path.empty() || (!recentWorlds.empty() && recentWorlds.front()==path))return;
    recentWorlds.erase(std::remove(recentWorlds.begin(),recentWorlds.end(),path),recentWorlds.end());
    recentWorlds.insert(recentWorlds.begin(),path);
    if(recentWorlds.size()>recentWorldLimit)recentWorlds.resize(recentWorldLimit);
    ++recentWorldRevision;

    sqlite3 *db=nullptr;
    int rc=sqlite3_open(preferencesPath.c_str(),&db);
    if(rc==SQLITE_OK){
        sqlite3_busy_timeout(db,2000);
        rc=sqlite3_exec(db,"BEGIN IMMEDIATE;"
            "CREATE TABLE IF NOT EXISTS recent_worlds (sequence INTEGER PRIMARY KEY,path TEXT NOT NULL UNIQUE);",
            nullptr,nullptr,nullptr);
    }
    sqlite3_stmt *stmt=nullptr;
    if(rc==SQLITE_OK)rc=sqlite3_prepare_v2(db,"INSERT OR REPLACE INTO recent_worlds(path) VALUES(?)",-1,&stmt,nullptr);
    if(rc==SQLITE_OK)rc=sqlite3_bind_text(stmt,1,path.c_str(),-1,SQLITE_TRANSIENT);
    if(rc==SQLITE_OK)rc=sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if(rc==SQLITE_DONE)rc=sqlite3_exec(db,
        "DELETE FROM recent_worlds WHERE sequence NOT IN"
        " (SELECT sequence FROM recent_worlds ORDER BY sequence DESC LIMIT 10);COMMIT;",
        nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK)loadRecentWorlds(db);
    sqlite3_close(db); // Roll back any incomplete transaction. Keep the session list usable.
}

void refreshRecentWorlds(){
    if(renderedRecentWorldRevision==recentWorldRevision)return;
    renderedRecentWorldRevision=recentWorldRevision;
    for(size_t i=0;i<recentWorldLimit;++i){
        Widget item=recentWorldItems[i];
        if(!item)continue;
        if(i<recentWorlds.size()){
            const string &path=recentWorlds[i];
            const string caption=std::to_string(i+1)+" "+encoding(path,"UTF-8",nl_langinfo(CODESET));
            setLabel(item,caption);
            XtSetSensitive(item,True);
            XtManageChild(item);
        }else if(i==0){
            setLabel(item,"Recent File");
            XtSetSensitive(item,False);
            XtManageChild(item);
        }else XtUnmanageChild(item);
    }
}

void buildRecentWorlds(Widget parent){
    for(size_t i=0;i<recentWorldLimit;++i){
        Widget item=mapButton(parent,"recentWorld","",[this,i]{
            if(i>=recentWorlds.size())return;
            const string path=recentWorlds[i];
            if(windows)windows->openWorld(*this,path);
            else open(path);
        });
        XtVaSetValues(item,XmNmnemonic,KeySym(i==9?XK_0:XK_1+i),NULL);
        inheritFont(item);
        recentWorldItems[i]=item;
    }
    refreshRecentWorlds();
}
