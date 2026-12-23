/**
 * @file
 * The developers' logs, texts and markers of the original. Nearly all do nothing, as in the released game. What the
 * game says through `Log()` and `SoundLog()` goes to our own log.
 */
#include "flow.hpp"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/gametask.h"
#include <stdarg.h>

MainWindow* Window(){alignas(8) static char none[0x100];return reinterpret_cast<MainWindow*>(none);}
int TuneLog::Write(const char*){return 0;}
int TuneLog::EndLine(){return 0;}
void TuneLog::WriteTime(int){}
bool TuneLog::Save(){return true;}
void TuneLog::Clear(){}
bool TuneLog::SaveMarks(const char*,int,int){return true;}
void Judge::WriteLog(char*,int*,int){}
void DebugPrint(float,float,DebugColor,const char*,...){}
bool CGameMainTask::PickByHand(){return false;}
/**
 * Writes a message about sound to the log. The original's does nothing.
 * @param format  As for `printf`. Cut off after 1023 characters.
 */
void SoundLog(const char*,...);
void SoundLog(const char* format,...){
    char text[1024];
    va_list args;
    va_start(args,format);
    vsnprintf(text,sizeof text,format,args);
    va_end(args);
    flow::note("Sound: %s",text);
}
void LogText(const char*){}
void Log(const char* format,...){
    char text[1024];
    va_list args;
    va_start(args,format);
    vsnprintf(text,sizeof text,format,args);
    va_end(args);
    flow::note("  %s",text);
}
DrawMarker::DrawMarker(const char*,int,int,int,int):name{}{}
DrawMarker::~DrawMarker(){}
GWTextFont* OpenTextFont(const char*){return nullptr;}
GWText* CreateText(int,void*){return nullptr;}

