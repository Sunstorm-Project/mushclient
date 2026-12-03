// One numbered sound bank belongs to each world. Slots here are zero-based.
#pragma once
#include <cstddef>
class SoundBuffers {
public:
    virtual ~SoundBuffers()=default;
    virtual bool available()=0;
    virtual int status(int slot)=0; // free=-2, finished=0, playing=1, looping=2
    virtual void stop(int slot)=0;
    virtual bool adjust(int slot,bool loop,long volume,long pan)=0;
    enum Result { played, missing, failed };
    virtual Result load(int slot,const char *path,const char *bytes,std::size_t length,
                        bool loop,long volume,long pan,bool background)=0;
};
