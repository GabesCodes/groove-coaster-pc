/**
 * @file
 * Small helpers every screen uses: the clock (timer.h), opening hours (coin.h), the headphone volume and the size of
 * a pile of coins (game.h).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include "game.h"
#include "timer.h"
#include "coin.h"
#include "input.h"

/**
 * The volume knob of the headphones, 0 to 65535.
 *
 * The start value stands for as loud as possible. The original's cabinet code (`006336A0`), which is not decompiled,
 * reads the knob from the I/O board. In our program the value stays.
 */
// GLOBAL: GC471 0x00783130
static unsigned knob = 0xFFFFFFFF;

// FUNCTION: GC471 0x00404580
CAppTimerSystem* AppTimer()
{
    // EXTERN: GC471 0x007da694 ?$S1@?1??AppTimer@@YAPAVCAppTimerSystem@@XZ@4IA
    static CAppTimerSystem
        // EXTERN: GC471 0x007da6a4 ?timer@?1??AppTimer@@YAPAVCAppTimerSystem@@XZ@4V2@A
        timer;
    // EXTERN: GC471 0x006a9f30 ??__Ftimer@?1??AppTimer@@YAPAVCAppTimerSystem@@XZ@YAXXZ
    return &timer;
}

// FUNCTION: GC471 0x006350c0
float CAppTimerSystem::Seconds()
{
    return seconds;
}

// FUNCTION: GC471 0x006350e0
void CAppTimerSystem::Tick()
{
    last = now;
    now = timeGetTime();
    unsigned passed = now > last ? now - last : 0xFFFFFFFF - (last - now) + 1;
    seconds = passed / 1000.0f;
}

// FUNCTION: GC471 0x00635160
void CAppTimerSystem::Restart()
{
    start = timeGetTime();
    last = start;
    now = last;
    seconds = 0.0f;
}

// FUNCTION: GC471 0x006351a0
CAppTimerSystem::~CAppTimerSystem()
{
    timeEndPeriod(caps.wPeriodMin);
}

// FUNCTION: GC471 0x006351d0
CAppTimerSystem::CAppTimerSystem()
{
    timeGetDevCaps(&caps, sizeof(caps));
    timeBeginPeriod(caps.wPeriodMin);
    Restart();
}

/**
 * The position of the headphones' volume knob. Only the sound page of the original's test menu asks.
 * @return 0 to 1. Exactly 1 from `0xFF00` on.
 */
// FUNCTION: GC471 0x006331c0
float KnobVolume()
{
    float volume = 0.0f;
    if (knob >= 0xFF00)
        volume = 1.0f;
    else
        volume = knob / 65535.0f;
    return volume;
}

// FUNCTION: GC471 0x00633470
void SetHeadphoneVolume(unsigned percent)
{
    if (percent > 100)
        percent = 100;
    CurrentSession()->SetVolume(percent);
}

// FUNCTION: GC471 0x006334a0
unsigned HeadphoneVolume()
{
    unsigned percent = CurrentSession()->Volume();
    if (percent > 100)
        percent = 100;
    return percent;
}

// FUNCTION: GC471 0x00633690
bool HasHeadphones()
{
    return SwitchDown(18);
}

// FUNCTION: GC471 0x00634180
int CCoin::ClosingTime()
{
    int curMinutes = 0;
    ScoreRule* rule = Rule();
    if (rule) {
        if (rule->weekly == 0) {
            curMinutes = rule->closeHour * 60 + rule->closeMinute;
        } else {
            SYSTEMTIME timeNo;
            GetLocalTime(&timeNo);
            int now = timeNo.wHour * 60 + timeNo.wMinute;
            int today = (timeNo.wDayOfWeek + 6) % 7;      // Monday is the first
            int yesterday = (today + 6) % 7;
            int openData = rule->hours[today][0] * 60 + rule->hours[today][1];
            int oneClose = rule->hours[today][2] * 60 + rule->hours[today][3];
            int openBeforeNo = rule->hours[yesterday][0] * 60 + rule->hours[yesterday][1];
            int closeBeforeValue = rule->hours[yesterday][2] * 60 + rule->hours[yesterday][3];
            if (openBeforeNo > closeBeforeValue && now < closeBeforeValue)
                curMinutes = closeBeforeValue;             // still last night
            else if (openData == oneClose)
                curMinutes = 0;
            else
                curMinutes = oneClose;
        }
    }
    return curMinutes;
}

// FUNCTION: GC471 0x00634370
int CCoin::MinutesOpen()
{
    int curMinutes = 1440;
    ScoreRule* rule = Rule();
    if (rule) {
        SYSTEMTIME time;
        GetLocalTime(&time);
        int now = time.wHour * 60 + time.wMinute;
        if (rule->weekly == 0) {
            int openId = rule->openHour * 60 + rule->openMinute;
            int close = rule->closeHour * 60 + rule->closeMinute;
            if (openId != close) {
                if (openId < close) {
                    if (now >= openId && now < close)
                        curMinutes = close - now;
                    else
                        curMinutes = 0;
                } else {
                    if (now < close)
                        curMinutes = close - now;
                    else if (now >= openId)
                        curMinutes = close + 1440 - now;
                    else
                        curMinutes = 0;
                }
            }
        } else {
            int today = (time.wDayOfWeek + 6) % 7;      // Monday is the first
            int yesterday = (today + 6) % 7;
            int openData = rule->hours[today][0] * 60 + rule->hours[today][1];
            int oneClose = rule->hours[today][2] * 60 + rule->hours[today][3];
            int openBeforeNo = rule->hours[yesterday][0] * 60 + rule->hours[yesterday][1];
            int theCloseBefore = rule->hours[yesterday][2] * 60 + rule->hours[yesterday][3];
            if (openBeforeNo > theCloseBefore && now < theCloseBefore)
                curMinutes = theCloseBefore - now;       // still last night
            else if (openData == oneClose)
                curMinutes = 1440;
            else if (openData < oneClose) {
                if (now < openData)
                    curMinutes = 0;
                else if (now < oneClose)
                    curMinutes = oneClose - now;
                else
                    curMinutes = 0;
            } else {
                if (now < openData)
                    curMinutes = 0;
                else
                    curMinutes = oneClose + 1440 - now;
            }
        }
    }
    return curMinutes;
}

// FUNCTION: GC471 0x00634570
bool CCoin::IsFreePlay()
{
    return Rule()->coinsPerPlay == 0;
}

// FUNCTION: GC471 0x00635b70
int CoinLevel(int coins)
{
    int level;
    if (coins < 1)
        level = 0;
    else if (coins < 101)
        level = 1;
    else if (coins < 251)
        level = 2;
    else if (coins < 501)
        level = 3;
    else if (coins < 1001)
        level = 4;
    else
        level = 0;
    return level;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00409ea0 ??_GCAppTimerSystem@@UAEPAXI@Z
