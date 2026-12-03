#include "player.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <cstring>
#include <strings.h>

struct FrameSound::State {
    bool initialized=false,opened=false;
    Mix_Chunk *wave=nullptr;
    Mix_Music *music=nullptr;
    bool open(){
        if(opened)return true;
        if(!initialized){
            if(SDL_InitSubSystem(SDL_INIT_AUDIO)<0)return false;
            initialized=true;
        }
        opened=Mix_OpenAudio(22050,AUDIO_S16SYS,2,512)==0;
        return opened;
    }
    void releaseWave(){
        if(wave){Mix_HaltChannel(0);Mix_FreeChunk(wave);wave=nullptr;}
    }
    void releaseMusic(){
        if(music){Mix_HaltMusic();Mix_FreeMusic(music);music=nullptr;}
    }
    void closeIdle(){
        if(opened&&!wave&&!music){Mix_CloseAudio();opened=false;}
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
void FrameSound::reap(){
    if(state->wave&&!Mix_Playing(0))state->releaseWave();
    if(state->music&&!Mix_PlayingMusic())state->releaseMusic();
    state->closeIdle();
}
bool FrameSound::play(const char *path){
    const char *extension=std::strrchr(path,'.');
    bool wave=extension && strcasecmp(extension,".wav")==0;
    // The original frame cancels previous playback before opening a non-WAV.
    if(!wave)cancel();
    if(!state->open())return false;
    if(wave){
        Mix_Chunk *next=Mix_LoadWAV(path);
        if(next){
            state->releaseWave();
            if(Mix_PlayChannel(0,next,0)>=0){state->wave=next;return true;}
            Mix_FreeChunk(next);
        }
    }else{
        Mix_Music *next=Mix_LoadMUS(path);
        if(next){
            if(Mix_PlayMusic(next,0)==0){state->music=next;return true;}
            Mix_FreeMusic(next);
        }
    }
    state->closeIdle();
    return false;
}
