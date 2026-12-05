// Optional MSP downloads use the installed Solaris curl and never block Xt.
struct MediaDownload {
    pid_t child=-1;
    string temporary,path;
    int volume=100,plays=1,priority=50,continuation=1;

    MediaDownload()=default;
    MediaDownload(const MediaDownload &)=delete;
    MediaDownload &operator=(const MediaDownload &)=delete;
    ~MediaDownload(){cancel();}

    void cancel(){
        if(child>0){
            kill(child,SIGKILL);
            while(waitpid(child,nullptr,0)<0 && errno==EINTR){}
            child=-1;
        }
        if(!temporary.empty())unlink(temporary.c_str());
        temporary.clear();
    }

    bool start(const string &url,const string &target,int gain,int count,int rank,int follow){
        const bool web=url.compare(0,7,"http://")==0 || url.compare(0,8,"https://")==0;
        if(!web || url.find_first_of("\r\n")!=string::npos || target.empty())return false;
        cancel();
        path=target;volume=gain;plays=count;priority=rank;continuation=follow;
        string pattern=target+".part.XXXXXX";
        const int file=mkstemp(pattern.data());
        if(file<0)return false;
        close(file);
        temporary=std::move(pattern);
        static constexpr char curl[]="/opt/sst/bin/curl";
        child=fork();
        if(child==0){
            const int sink=open("/dev/null",O_WRONLY);
            if(sink>=0){dup2(sink,STDERR_FILENO);if(sink!=STDERR_FILENO)close(sink);}
            execl(curl,curl,"--disable","--fail","--silent","--globoff","--proto","=http,https",
                "--proto-redir","=http,https","--location","--max-redirs","3","--max-time","20",
                "--max-filesize","16777216","--output",temporary.c_str(),"--",url.c_str(),
                static_cast<char*>(nullptr));
            _exit(127);
        }
        if(child>0)return true;
        cancel();
        return false;
    }

    bool complete(){
        if(child<=0)return false;
        int status=0;
        const pid_t waited=waitpid(child,&status,WNOHANG);
        if(waited==0 || (waited<0 && errno==EINTR))return false;
        child=-1;
        struct stat info{};
        const bool ready=waited>0 && WIFEXITED(status) && WEXITSTATUS(status)==0 &&
            stat(temporary.c_str(),&info)==0 && info.st_size>0 && info.st_size<=16777216 &&
            (link(temporary.c_str(),path.c_str())==0 || errno==EEXIST);
        cancel();
        return ready;
    }
};

bool prepareMediaDirectory(const string &root,const string &relative){
    if(relative.empty() || relative.front()=='/')return false;
    size_t start=0;
    while(true){
        const auto slash=relative.find('/',start);
        const auto component=relative.substr(start,slash-start);
        if(component.empty() || component=="." || component==".." ||
            component.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=string::npos)
            return false;
        if(slash==string::npos)break;
        start=slash+1;
    }
    // Make each required directory below the locally configured media path.
    if(mkdir(root.c_str(),0700)!=0 && errno!=EEXIST)return false;
    for(auto slash=relative.find('/');slash!=string::npos;slash=relative.find('/',slash+1)){
        const string directory=root+relative.substr(0,slash);
        if(mkdir(directory.c_str(),0700)!=0 && errno!=EEXIST)return false;
    }
    return true;
}
