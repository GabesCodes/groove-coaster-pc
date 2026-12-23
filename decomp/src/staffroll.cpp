/**
 * @file
 * Loading the staff roll, lines of text over some songs. `staffroll.h` describes its files, `panel.cpp` draws it.
 *
 * SubtitleSet::Start() opens the file. SubtitleSet::Loaded() makes one group per frame, and Subtitle draws each of its
 * lines into a texture. A line that says only `YOU` becomes the name of the player who signed in.
 */
#include <windows.h>
#include <stdio.h>
#include "staffroll.h"
#include "params.h"
#include "session.h"
#include "avatar.h"
#include "sound.h"

// FUNCTION: GC471 0x005c6960
void SubtitleSet::Zero()
{
    shown = 0;
}

// FUNCTION: GC471 0x005c69e0
SubtitleSet::~SubtitleSet()
{
}

// FUNCTION: GC471 0x005c6a00
void SubtitleSet::Start(int number)
{
    if (number == 1) {
        if (Region() == 1) {
            file = Configs()->Load("data/staffroll_rtm.cfg");
        } else {
            file = Configs()->Load("data/staffroll.cfg");
        }
    } else if (number == 2) {
        if (Region() == 1) {
            file = Configs()->Load("data/staffroll2_rtm2.cfg");
        } else if (Region() == 2) {
            file = Configs()->Load("data/staffroll2_gc2.cfg");
        } else {
            file = Configs()->Load("data/staffroll2.cfg");
        }
    } else if (number == 3) {
        if (Region() == 1) {
            file = Configs()->Load("data/staffroll3_rtm.cfg");
        } else {
            file = Configs()->Load("data/staffroll3.cfg");
        }
    } else if (number == 4) {
        if (Region() == 1) {
            file = Configs()->Load("data/staffroll4_rtm.cfg");
        } else {
            file = Configs()->Load("data/staffroll4.cfg");
        }
    } else if (number == 5) {
        if (Region() == 1) {
            file = Configs()->Load("data/staffroll5_rtm.cfg");
        } else {
            file = Configs()->Load("data/staffroll5.cfg");
        }
    }
    if (file != NULL) {
        shown = static_cast<ConfigInteger*>(file->Find("enable", CONFIG_INTEGER))->Integer();
        gap = static_cast<ConfigInteger*>(file->Find("line_space", CONFIG_INTEGER))->Integer();
    }
}

// FUNCTION: GC471 0x005c6bd0
void SubtitleSet::Free()
{
    if (shown == 0) {
        return;
    }
    for (unsigned i = 0; i < list.size(); i++) {
        if (list[i] != NULL) {
            delete list[i];
            list[i] = NULL;
        }
    }
    std::vector<Subtitle*>().swap(list);
    Zero();
}

// FUNCTION: GC471 0x005c6ce0
SubtitleSet::SubtitleSet()
{
}

// FUNCTION: GC471 0x005c6d10
bool SubtitleSet::Loaded()
{
    if (shown == 0) {
        return true;
    }
    char group[32];
    sprintf(group, "group%d", list.size());
    if (file->Has(group, false)) {
        int kind = file->FindIn(group, "type", CONFIG_INTEGER)->Integer();
        int newStart = file->FindIn(group, "start_time", CONFIG_INTEGER)->Integer();
        int end = file->FindIn(group, "end_time", CONFIG_INTEGER)->Integer();
        int xNo = file->ListIn(group, "center_pos")->Integer(0);
        int y = file->ListIn(group, "center_pos")->Integer(1);
        int heightNo = file->FindIn(group, "font_height", CONFIG_INTEGER)->Integer();
        int redItem = file->ListIn(group, "font_color")->Integer(0);
        int greenNo = file->ListIn(group, "font_color")->Integer(1);
        int curBlue = file->ListIn(group, "font_color")->Integer(2);
        const char** curTexts = file->ListIn(group, "strings")->Texts();
        int countId = file->ListIn(group, "strings")->Count();
        Subtitle* madeWork = new Subtitle(kind, newStart, end, xNo, y, heightNo, redItem, greenNo, curBlue, curTexts, countId, gap);
        list.push_back(madeWork);
        return false;
    } else {
        return true;
    }
}

// FUNCTION: GC471 0x005c7540
Subtitle::~Subtitle()
{
    for (unsigned i = 0; i < lines.size(); i++) {
        if (lines[i] != NULL) {
            delete lines[i];
            lines[i] = NULL;
        }
    }
}

// FUNCTION: GC471 0x005c7620
Subtitle::Subtitle(int newKind, int newStart, int newEnd, int newX, int newY, int height, int red, int green, int blue,
                   const char** texts, int count, int gap)
{
    kind = newKind;
    start = newStart;
    end = newEnd;
    x = newX;
    y = newY;
    baseX = 0;
    baseY = 0;
    for (int i = 0; i < count; i++) {
        if (texts[i][0] != 0) {
            wchar_t wide[256];
            // The original states a room of 512 characters for this array of 256.
#ifdef PORT_FILES
            enum { room = 256 };
#else
            enum { room = 512 };
#endif
            if (strcmp(texts[i], "YOU") == 0 && CurrentSession()->SignedIn()) {
                MultiByteToWideChar(kCodePage, MB_PRECOMPOSED, PlayerOf(Options()->localPlayer)->Name(), -1, wide, room);
            } else {
                MultiByteToWideChar(kCodePage, MB_PRECOMPOSED, texts[i], -1, wide, room);
            }
            D3DCOLOR color = 0xff000000 | (red & 0xff) << 16 | (green & 0xff) << 8 | (blue & 0xff);
            int scale = 2;
            CFontTexture* lineNo = new CFontTexture;
            lineNo->Make(GameWindow(), GetDevice(), wide, L"InfinityFont_midiam_dot", 1, height, 0, 1, color, color, scale);
            lines.push_back(lineNo);
            IDirect3DTexture9* texture = lineNo->Data();
            if (texture != NULL) {
                D3DSURFACE_DESC desc;
                texture->GetLevelDesc(0, &desc);
                baseX = baseX < (int)desc.Width / 2 ? desc.Width / 2 : baseX;
                baseY += (desc.Height + gap) / 2;
            }
        }
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00441ba0 ??_GSubtitle@@UAEPAXI@Z
// FUNCTION: GC471 0x00441bd0 ??_GSubtitleSet@@UAEPAXI@Z
