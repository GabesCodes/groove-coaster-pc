/**
 * @file
 * Stops time and sound for the game, see `hold.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/sound.h"
#include "../../decomp/src/voice.h"
#include "hold.hpp"
#undef timeGetTime
#undef GetTickCount

namespace pc {
namespace {
bool still=false,                  ///< The time stands still.
    byFrames=false,                ///< Frames make the time, see runFrames().
    quiet=false;                   ///< stopSound() was called.
unsigned long lost=0,              ///< How far the game's clock is behind the real one. May wrap around.
    at=0,                          ///< The game's time while it stands still or frames make it.
    last=0;                        ///< The real time of the last question.
double part=0;                     ///< What #at lacks, less than a millisecond.
/** A channel that was playing. */
struct Playing {
    unsigned channel;              ///< Its number.
    IDirectSoundBuffer* buffer;    ///< Its buffer, to see whether it is still the same.
    bool loop;                     ///< It plays again and again.
};
std::vector<Playing> playing;      ///< What stopSound() has stopped.
}
unsigned long gameClock(unsigned long real){
    last=real;
    return still||byFrames?at:real-lost;
}
void stopClock(){
    if(still)return;
    at=gameTime();
    still=true;
}
void runClock(){
    if(!still)return;
    gameTime();                    // asks the real clock, for `last`
    still=false;
    if(!byFrames)lost=last-at;
}
void runFrames(bool on){
    if(on==byFrames)return;
    if(on)at=gameTime();
    else{gameTime();lost=last-at;}
    byFrames=on;
    part=0;
}
void frameDone(){
    if(!byFrames||still)return;
    part+=1000./60;
    at+=unsigned(part);
    part-=unsigned(part);
}
void stopSound(){
    if(quiet)return;
    quiet=true;
    playing.clear();
    auto* device=SoundDevice();
    if(!device->Ready())return;
    for(unsigned i=0;i<device->channels.size();++i){
        auto* c=device->channels[i];
        DWORD status=0;
        if(!c||!c->buffer||FAILED(c->buffer->GetStatus(&status))||!(status&DSBSTATUS_PLAYING))continue;
        c->buffer->Stop();
        if(i<CHANNEL_EFFECT||i>=CHANNEL_EFFECT+4)playing.push_back({i,c->buffer,(status&DSBSTATUS_LOOPING)!=0});
    }
}
void runSound(){
    if(!quiet)return;
    quiet=false;
    auto& channels=SoundDevice()->channels;
    // The two parts of a song were stopped one after the other. They begin again at the same place.
    const auto stem=[&](unsigned n){
        for(auto& p:playing)if(p.channel==n&&n<channels.size()&&channels[n]&&channels[n]->buffer==p.buffer)return p.buffer;
        return static_cast<IDirectSoundBuffer*>(nullptr);
    };
    auto *music=stem(CHANNEL_MUSIC),*shots=stem(CHANNEL_MUSIC+1);
    DWORD place=0;
    if(music&&shots&&SUCCEEDED(music->GetCurrentPosition(&place,nullptr)))shots->SetCurrentPosition(place);
    for(auto& p:playing)if(p.channel<channels.size()&&channels[p.channel]&&channels[p.channel]->buffer==p.buffer)
        p.buffer->Play(0,0,p.loop?DSBPLAY_LOOPING:0);
    playing.clear();
}
}
