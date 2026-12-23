/**
 * @file
 * Stands in for the cabinet's own hardware: coins, lamps, motors, headphone knob, battery memory and test mode.
 *
 * Playing is free. Lamps and motors do not exist, so their functions do nothing.
 */
#include "flow.hpp"
#include <mutex>
#include "../../decomp/src/flow.h"
#include "../../decomp/src/voice.h"
#include "../../decomp/src/sound.h"
#include "../../decomp/src/input.h"
#include "../../decomp/src/loaders.h"

CCoin* Coin(){static CCoin one;return &one;}
const char* CCoin::Text(){return "FREE PLAY";}
int CCoin::Coins(){return 0;}
int CCoin::Credits(){return 0;}
bool CCoin::UseCredit(){return true;}
bool CCoin::CanStart(){return true;}

CVibrationCtrl* Motors(){static CVibrationCtrl one;return &one;}
int CVibrationCtrl::Setup(int){return MOTORS_FAILED;}
void CVibrationCtrl::Restart(){}
Vibration::Vibration(){}
void Vibration::Read(const void*,unsigned){}
int Vibration::Update(int){return 0;}
void StopVibration(){}
/** Whether the volume of the headphones changed. There is no knob, so never. */
bool HeadphoneChanged();
bool HeadphoneChanged(){return false;}

CabinetLights::CabinetLights():ready(false),frame(0),backIndex(0),backFrames(0),red(0),green(0),blue(0),pulse(0){}
CabinetLights::~CabinetLights(){}
CabinetLights* Voice(){static CabinetLights one;return &one;}
void CabinetLights::PlayClear(){}
void CabinetLights::PlayFail(){}
void CabinetLights::Idle(unsigned){}
void CabinetLights::Nothing(){}
void CabinetLights::AllOff(){}
void CabinetLights::Animate(unsigned,unsigned){}
void CabinetLights::Set(unsigned,unsigned char,unsigned char,unsigned char,unsigned char){}
void CabinetLights::Drop(){}
void CabinetLights::StartStage(){}
void CabinetLights::SetFrame(int){}
void CabinetLights::FollowStage(){}
void CabinetLights::ShowNotes(){}
void CabinetLights::Beat(){}

// The operator's settings, which the cabinet keeps in battery memory.
int CBackupData::Step(){
    settings.unknown30[0]=0;
    settings.unknown30[1]=settings.unknown30[2]=100;   // music and effects, percent
    settings.unknown30[3]=100;                         // of that while nobody plays
    settings.coinsPerPlay=0;
    settings.stages=3;
    return 1;
}
/** Closes the driver of the battery memory. There is none. */
void CloseBattery();
void CloseBattery(){}
ScoreRule* CBackupData::Settings(){return &settings;}
/** The texts of the test mode and the error screens, which this program does not have. */
class TextTable {public:const char** Row(int,int*);};
/** The one table of texts. */
TextTable* Texts(){static TextTable one;return &one;}
/**
 * A row of texts.
 * @param[out] count  Number of texts, always 0. May be NULL.
 * @return 278 texts, all empty but the first, which is the name of a font.
 */
const char** TextTable::Row(int,int* count){
    static const char* row[278];
    for(auto& text:row)text="";
    row[0]="MS Gothic";
    if(count)*count=0;
    return row;
}

// The engine's locks for its own threads.
/** One lock for all the engine's locks. The same thread may take it more than once. */
static std::recursive_mutex locks;
void EngineLock::Lock0(){}
void EngineLock::Enter(){locks.lock();}
void EngineLock::Leave(){locks.unlock();}
/** Protects the lists of textures that wait to be filled. */
EngineLock textureLock,
/** Protects the navigator's lines that wait to be spoken. */
    voiceLock;
