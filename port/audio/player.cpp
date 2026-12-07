#include "player.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include "sound_limit.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstring>
#include <random>
#include <mutex>
#include <string>
#include <vector>
#include <strings.h>

struct FrameSound::State {
    bool initialized=false,opened=false,focused=false;
    std::mutex mutex;
    std::vector<Bank*> banks;
    bool active();
    static void mix(void *,Uint8 *,int);
    Mix_Chunk *wave=nullptr;
    int wavePriority=-1;
    int waveRepeats=0;
    std::vector<std::string> wavePaths,musicPaths;
    Mix_Music *music=nullptr;
    Mix_Music *queuedMusic=nullptr;
    std::string midiSetupFile,midiSetupError;
    bool midiInitialized=false;
    int queuedLoops=0,queuedGain=0;
    std::string mspMusicPath;
    int musicRepeats=0;
    bool open(int pcmFrames=512){
        if(opened)return true;
        if(!initialized){
            // Xt owns the application lifecycle. Keep the process signal
            // dispositions when SDL starts its audio subsystem.
            SDL_SetHintWithPriority(SDL_HINT_NO_SIGNAL_HANDLERS,"1",SDL_HINT_OVERRIDE);
            if(SDL_InitSubSystem(SDL_INIT_AUDIO)<0)return false;
            initialized=true;
        }
        opened=Mix_OpenAudioDevice(22050,AUDIO_S16SYS,2,pcmFrames,nullptr,0)==0;
        if(opened)Mix_SetPostMix(mix,this);
        return opened;
    }
    void releaseWave(){
        if(wave){Mix_HaltChannel(0);Mix_FreeChunk(wave);wave=nullptr;}
        wavePaths.clear();
        waveRepeats=0;
    }
    void releaseMusic(){
        if(music){Mix_HaltMusic();Mix_FreeMusic(music);music=nullptr;}
        if(queuedMusic){Mix_FreeMusic(queuedMusic);queuedMusic=nullptr;}
        mspMusicPath.clear();
        musicPaths.clear();
        musicRepeats=0;
    }
    bool startMusic(Mix_Music *next,const std::string &path,int gain,int loops){
        // An explicit request for Roland's setup is already an initialization.
        const auto name=path.substr(path.find_last_of('/')+1);
        const bool needsSetup=Mix_GetMusicType(next)==MUS_MID &&
            !midiSetupFile.empty() && !midiInitialized && strcasecmp(name.c_str(),"MTGM.MID")!=0;
        if(needsSetup){
            Mix_Music *setup=Mix_LoadMUS(midiSetupFile.c_str());
            if(!setup || Mix_GetMusicType(setup)!=MUS_MID || Mix_PlayMusic(setup,0)!=0){
                if(setup)Mix_FreeMusic(setup);
                midiSetupError="MT-32 setup requires Roland's MTGM.MID. Copy it to:\n"+midiSetupFile;
                return false;
            }
            music=setup;
            queuedMusic=next;
            queuedGain=gain;
            queuedLoops=loops;
        }else{
            Mix_VolumeMusic(gain);
            if(Mix_PlayMusic(next,loops)!=0)return false;
            music=next;
        }
        return true;
    }
    template<class Media,class Loader>
    static Media *pick(const std::vector<std::string> &paths,Loader load,std::string *chosen=nullptr){
        if(paths.empty())return nullptr;
        static std::mt19937 random(static_cast<unsigned>(SDL_GetPerformanceCounter()));
        const size_t start=std::uniform_int_distribution<size_t>(0,paths.size()-1)(random);
        for(size_t i=0;i<paths.size();++i){
            const auto &path=paths[(start+i)%paths.size()];
            if(auto *next=load(path.c_str())){
                if(chosen)*chosen=path;
                return next;
            }
        }
        return nullptr;
    }
    void closeIdle(){
        if(opened&&!wave&&!music&&!active()){Mix_SetPostMix(nullptr,nullptr);Mix_CloseAudio();opened=false;}
    }
    ~State(){
        releaseWave();releaseMusic();closeIdle();
        if(initialized)SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
};

FrameSound::FrameSound():state(new State){}
FrameSound::~FrameSound()=default;

void FrameSound::cancel(){
    state->releaseWave();state->releaseMusic();state->closeIdle();
}
void FrameSound::configureMidi(const std::string &setupFile){
    if(state->midiSetupFile==setupFile)return;
    if(state->queuedMusic)stopStream(true);
    state->midiSetupFile=setupFile;
    state->midiInitialized=false;
}
const std::string &FrameSound::midiError() const{return state->midiSetupError;}

void FrameSound::reap(){
    if(state->wave&&!Mix_Playing(0)){
        if(state->waveRepeats){
            if(auto *next=State::pick<Mix_Chunk>(state->wavePaths,
                    [](const char *path){return Mix_LoadWAV(path);})){
                Mix_VolumeChunk(next,state->wave->volume);
                Mix_FreeChunk(state->wave);
                state->wave=next;
            }
            if(Mix_PlayChannel(0,state->wave,0)>=0){
                if(state->waveRepeats>0)--state->waveRepeats;
            }else state->releaseWave();
        }else state->releaseWave();
    }
    if(state->music&&!Mix_PlayingMusic()){
        if(state->queuedMusic){
            Mix_FreeMusic(state->music);
            state->music=state->queuedMusic;
            state->queuedMusic=nullptr;
            state->midiInitialized=true;
            Mix_VolumeMusic(state->queuedGain);
            if(Mix_PlayMusic(state->music,state->queuedLoops)!=0)state->releaseMusic();
        }else if(state->musicRepeats){
            if(auto *next=State::pick<Mix_Music>(state->musicPaths,Mix_LoadMUS,&state->mspMusicPath)){
                Mix_FreeMusic(state->music);
                state->music=next;
            }
            if(Mix_PlayMusic(state->music,0)==0){
                if(state->musicRepeats>0)--state->musicRepeats;
            }else state->releaseMusic();
        }else state->releaseMusic();
    }
    state->closeIdle();
}
bool FrameSound::hasRepeats() const{return state->waveRepeats || state->musicRepeats || state->queuedMusic;}

void FrameSound::stopStream(bool music){
    if(music)state->releaseMusic();
    else state->releaseWave();
    state->closeIdle();
}
bool FrameSound::play(const char *path,int volume,int plays,int stream,int priority,int continuation,const std::vector<std::string> &alternatives){
    state->midiSetupError.clear();
    const char *extension=std::strrchr(path,'.');
    bool wave=stream<0?(extension && strcasecmp(extension,".wav")==0):stream==0;
    const int loops=plays<0?-1:plays-1;
    const int gain=volume*MIX_MAX_VOLUME/100;
    // The original frame cancels previous playback before opening a non-WAV.
    if(!wave && stream<0)cancel();
    const bool largePcm=extension && !strcasecmp(extension,".wav") &&
                        SDL_getenv("MUSHCLIENT_QEMU_PCM_LARGE_BLOCK");
    if(!state->open(largePcm?4096:512))return false;
    if(wave){
        if(priority>=0 && state->wave && (Mix_Playing(0)||state->waveRepeats) && priority<=state->wavePriority)return true;
        Mix_Chunk *next=Mix_LoadWAV(path);
        if(next){
            state->releaseWave();
            Mix_VolumeChunk(next,gain);
            if(Mix_PlayChannel(0,next,alternatives.empty()?loops:0)>=0){
                state->wave=next;
                state->wavePriority=priority;
                if(!alternatives.empty()){
                    state->wavePaths=alternatives;
                    state->waveRepeats=loops;
                }
                return true;
            }
            Mix_FreeChunk(next);
        }
    }else{
        const bool managed=stream==1 && continuation>=0;
        if(managed && continuation && state->mspMusicPath==path &&
           (state->queuedMusic || Mix_PlayingMusic())){
            if(state->queuedMusic)state->queuedGain=gain;
            else Mix_VolumeMusic(gain);
            state->musicRepeats=loops;
            state->musicPaths=alternatives;
            return true;
        }
        Mix_Music *next=Mix_LoadMUS(path);
        if(next){
            state->releaseMusic();
            if(state->startMusic(next,path,gain,managed?0:loops)){
                if(managed){
                    state->mspMusicPath=path;
                    state->musicPaths=alternatives;
                    state->musicRepeats=loops;
                }
                return true;
            }
            Mix_FreeMusic(next);
        }
    }
    state->closeIdle();
    return false;
}

struct FrameSound::Bank final : SoundBuffers {
    struct Slot {
        using Chunk=std::unique_ptr<Mix_Chunk,decltype(&Mix_FreeChunk)>;
        Chunk pcm{nullptr,Mix_FreeChunk};
        Uint32 offset=0;
        bool loop=false,background=false;
        int left=32768,right=32768;
        bool playing() const{return pcm && offset<pcm->alen;}
        void controls(bool repeat,long volume,long pan){
            // DirectSound attenuation is in hundredths of a decibel.
            auto gain=[](long attenuation){
                return attenuation<=-10000?0:int(std::lround(32768*std::pow(10.,attenuation/2000.)));
            };
            left=gain(volume-std::max(0L,pan));
            right=gain(volume+std::min(0L,pan));
            loop=repeat;
        }
    };
    State &device;
    std::array<Slot,MAX_SOUND_BUFFERS> slots;
    explicit Bank(State &state):device(state){
        std::lock_guard<std::mutex> lock(device.mutex);
        device.banks.push_back(this);
    }
    ~Bank(){
        std::lock_guard<std::mutex> lock(device.mutex);
        auto &banks=device.banks;
        banks.erase(std::find(banks.begin(),banks.end(),this));
    }
    bool available() override{return device.open();}
    int status(int index) override{
        std::lock_guard<std::mutex> lock(device.mutex);
        const Slot &slot=slots[index];
        if(!slot.pcm)return -2;
        if(!slot.playing())return 0;
        return slot.loop?2:1;
    }
    void stop(int index) override{
        Slot removed;
        std::lock_guard<std::mutex> lock(device.mutex);
        std::swap(removed,slots[index]);
    }
    bool adjust(int index,bool loop,long volume,long pan) override{
        std::lock_guard<std::mutex> lock(device.mutex);
        if(!slots[index].playing())return false;
        slots[index].controls(loop,volume,pan);
        return true;
    }
    Result load(int index,const char *path,const char *bytes,std::size_t length,
                bool loop,long volume,long pan,bool background) override{
        if(bytes && length>INT_MAX)return failed;
        SDL_RWops *source=bytes?SDL_RWFromConstMem(bytes,int(length)):SDL_RWFromFile(path,"rb");
        if(!source)return bytes?failed:missing;
        stop(index);
        char header[12];
        if(SDL_RWread(source,header,1,sizeof header)!=sizeof header ||
           std::memcmp(header,"RIFF",4)||std::memcmp(header+8,"WAVE",4)||SDL_RWseek(source,0,RW_SEEK_SET)!=0){
            SDL_RWclose(source);
            return failed;
        }
        Slot next;
        next.pcm.reset(Mix_LoadWAV_RW(source,1));
        if(!next.pcm || !next.pcm->alen || next.pcm->alen%4)return failed;
        next.controls(loop,volume,pan);
        next.background=background;
        std::lock_guard<std::mutex> lock(device.mutex);
        slots[index]=std::move(next);
        return played;
    }
};

bool FrameSound::State::active(){
    std::lock_guard<std::mutex> lock(mutex);
    for(auto *bank:banks)for(const auto &slot:bank->slots)if(slot.playing())return true;
    return false;
}
void FrameSound::State::mix(void *context,Uint8 *stream,int length){
    State &device=*static_cast<State*>(context);
    std::lock_guard<std::mutex> lock(device.mutex);
    auto *dest=reinterpret_cast<Sint16*>(stream);
    for(int remaining=length/4;remaining>0;){
        int frames=std::min(remaining,256);
        int sum[512];
        std::copy_n(dest,frames*2,sum);
        for(auto *bank:device.banks)for(auto &slot:bank->slots){
            for(int i=0;i<frames && slot.playing();++i){
                if(device.focused || slot.background){
                    auto *sample=reinterpret_cast<const Sint16*>(slot.pcm->abuf+slot.offset);
                    sum[i*2]+=sample[0]*slot.left/32768;
                    sum[i*2+1]+=sample[1]*slot.right/32768;
                }
                slot.offset+=4;
                if(slot.loop && slot.offset==slot.pcm->alen)slot.offset=0;
            }
        }
        for(int i=0;i<frames*2;++i)dest[i]=Sint16(std::clamp(sum[i],-32768,32767));
        dest+=frames*2;
        remaining-=frames;
    }
}
std::unique_ptr<SoundBuffers> FrameSound::createBank(){return std::make_unique<Bank>(*state);}
void FrameSound::setFocused(bool focused){
    std::lock_guard<std::mutex> lock(state->mutex);
    state->focused=focused;
}
