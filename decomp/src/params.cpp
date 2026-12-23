/**
 * @file
 * Loads the lists of songs, avatars, skins and so on from `data/boot`: CTuneGameParamManager.
 *
 * CTuneGameParamManager::Load() is also the description of the file formats. Every file is a number of rows, 2 bytes,
 * and then the rows with their fields one after the other. Numbers are big-endian. A text is one byte with its length
 * and then that many bytes. `reader.h` has the functions for all that. Bytes after the last row are ignored.
 */
#include <windows.h>
#include "params.h"
#include "reader.h"
#include "model.h"

/** Frees memory made with `new[]` and sets the pointer to NULL. Does nothing for NULL. */
#define DELETE_ARRAY(p) if (p) { delete[] (p); (p) = NULL; }

// FUNCTION: GC471 0x005d8e40
char* LocalText(char* text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t* tmpText = new wchar_t[length];
    MultiByteToWideChar(CP_UTF8, 0, text, -1, tmpText, length);
    length = WideCharToMultiByte(kCodePage, 0, tmpText, -1, NULL, 0, NULL, NULL);
    char* local = new char[length];
    WideCharToMultiByte(kCodePage, 0, tmpText, -1, local, length, NULL, NULL);
    DELETE_ARRAY(text);
    DELETE_ARRAY(tmpText);
    return local;
}

// FUNCTION: GC471 0x005e5a10
bool CTuneGameParamManager::IsLoaded()
{
    return loaded >= 8;
}

// FUNCTION: GC471 0x005e5a30
NavigatorData* CTuneGameParamManager::Navigator(int id)
{
    NavigatorData* found = NULL;
    for (int i = 0; i < navigatorCount; i++) {
        if (navigators[i].id == id) {
            found = &navigators[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5a90
SoundSetData* CTuneGameParamManager::SoundSet(int id)
{
    SoundSetData* found = NULL;
    for (int i = 0; i < soundSetCount; i++) {
        if (soundSets[i].id == id) {
            found = &soundSets[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5af0
MessageData* CTuneGameParamManager::Message(int id)
{
    MessageData* found = NULL;
    for (int i = 0; i < messageCount; i++) {
        if (messages[i].id == id) {
            found = &messages[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5b50
TitleData* CTuneGameParamManager::Title(int id)
{
    TitleData* found = NULL;
    for (int i = 0; i < titleCount; i++) {
        if (titles[i].id == id) {
            found = &titles[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5bb0
GoodsData* CTuneGameParamManager::Goods(int id)
{
    GoodsData* found = NULL;
    for (int i = 0; i < goodsCount; i++) {
        if (goods[i].id == id) {
            found = &goods[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5c10
SkinData* CTuneGameParamManager::Skin(int id)
{
    SkinData* found = NULL;
    for (int i = 0; i < skinCount; i++) {
        if (skins[i].id == id) {
            found = &skins[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5c70
ItemData* CTuneGameParamManager::Find(int id)
{
    ItemData* found = NULL;
    for (int i = 0; i < count; i++) {
        if (items[i].id == id) {
            found = &items[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5cd0
SongData* CTuneGameParamManager::Song(int id)
{
    SongData* found = NULL;
    for (int i = 0; i < songCount; i++) {
        if (songs[i].id == id) {
            found = &songs[i];
            break;
        }
    }
    return found;
}

// FUNCTION: GC471 0x005e5d40
CTuneGameParamManager::CTuneGameParamManager()
{
    loaded = 0;
    songCount = 0;
    songs = NULL;
    count = 0;
    items = NULL;
    skinCount = 0;
    skins = NULL;
    goodsCount = 0;
    goods = NULL;
    titleCount = 0;
    titles = NULL;
    messageCount = 0;
    messages = NULL;
    soundSetCount = 0;
    soundSets = NULL;
    navigatorCount = 0;
    navigators = NULL;
}

// FUNCTION: GC471 0x005e8780
CTuneGameParamManager::~CTuneGameParamManager()
{
    Free();
}

/**
 * Reads a text that the file has twice, Japanese first and then English. Keeps the one for the Region().
 * @param field  Gets the text, converted by LocalText().
 */
#define READ_LOCAL(field) \
    if (Region() == 0) { \
        field = ReadString(); \
        field = LocalText(field); \
        SkipString(); \
    } else { \
        SkipString(); \
        field = ReadString(); \
        field = LocalText(field); \
    }

// FUNCTION: GC471 0x005e5e10
bool CTuneGameParamManager::Load()
{
    switch (loaded) {
    case 0: {
        char* file = LoadFile("data/boot/stage_param.dat", NULL);
        OpenData(file, 0);
        songCount = ReadShort();
        songs = new SongData[songCount];
        lastSong = 0;
        for (int i = 0; i < songCount; i++) {
            SongData* song = &songs[i];
            song->id = ReadInt();
            song->title = ReadString();
            song->title = LocalText(song->title);
            song->art = ReadString();
            song->artist = ReadString();
            song->artist = LocalText(song->artist);
            song->text10 = ReadString();
            song->text10 = LocalText(song->text10);
            song->sortKey = ReadString();
            song->sortKey = LocalText(song->sortKey);
            song->genre = ReadByte();
            song->time = ReadString();
            for (int j = 0; j < 4; j++) {
                song->level[j] = ReadByte();
            }
            song->tempo = ReadString();
            for (int j = 0; j < 4; j++) {
                song->musicVolume[j] = ReadByte();
            }
            for (int j = 0; j < 4; j++) {
                song->shotVolume[j] = ReadByte();
            }
            song->unknown54 = ReadInt();
            song->previewStart = ReadInt();
            song->previewEnd = ReadInt();
            song->skin = ReadByte();
            song->kind = ReadByte();
            song->folder = ReadString();
            for (int j = 0; j < 4; j++) {
                song->music[j] = ReadString();
            }
            for (int j = 0; j < 4; j++) {
                song->shots[j] = ReadString();
            }
            for (int j = 0; j < 4; j++) {
                song->chart[j] = ReadString();
            }
            song->text9C = ReadString();
            song->price = ReadInt();
            song->offline = ReadByte();
            song->overseas = ReadByte();
            song->textAC = ReadString();
            song->textAC = LocalText(song->textAC);
            song->firstInGenre = ReadByte();
            if (song->id > lastSong) {
                lastSong = song->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 1: {
        char* file = LoadFile("data/boot/player.dat", NULL);
        OpenData(file, 0);
        count = ReadShort();
        items = new ItemData[count];
        lastAvatar = 0;
        for (int i = 0; i < count; i++) {
            ItemData* avatar = &items[i];
            avatar->id = ReadInt();
            avatar->key = ReadString();
            if (Region() == 0) {
                avatar->name = ReadString();
                avatar->text0C = ReadString();
                avatar->text10 = ReadString();
                SkipString();
                SkipString();
                SkipString();
            } else {
                SkipString();
                SkipString();
                SkipString();
                avatar->name = ReadString();
                avatar->text0C = ReadString();
                avatar->text10 = ReadString();
            }
            avatar->unknown14 = ReadByte();
            avatar->text18 = ReadString();
            avatar->text1C = ReadString();
            avatar->text20 = ReadString();
            avatar->size = ReadInt();
            avatar->color.r = ReadByte() / 255.0f;
            avatar->color.g = ReadByte() / 255.0f;
            avatar->color.b = ReadByte() / 255.0f;
            avatar->color.a = ReadByte() / 255.0f;
            avatar->look = ReadByte();
            avatar->gaugeLimit = ReadInt();
            avatar->unknown40 = ReadInt();
            avatar->unknown44 = ReadInt();
            avatar->gaugePercent = ReadInt();
            avatar->enabled = ReadByte();
            READ_LOCAL(avatar->note)
            avatar->order = ReadInt();
            if (avatar->id > lastAvatar) {
                lastAvatar = avatar->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 2: {
        char* file = LoadFile("data/boot/skin.dat", NULL);
        OpenData(file, 0);
        skinCount = ReadShort();
        skins = new SkinData[skinCount];
        lastSkin = 0;
        for (int i = 0; i < skinCount; i++) {
            SkinData* skin = &skins[i];
            skin->id = ReadInt();
            skin->name = ReadString();
            skin->text08 = ReadString();
            skin->text0C = ReadString();
            skin->enabled = ReadByte();
            READ_LOCAL(skin->note)
            if (skin->id > lastSkin) {
                lastSkin = skin->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 3: {
        char* file = LoadFile("data/boot/item.dat", NULL);
        OpenData(file, 0);
        goodsCount = ReadShort();
        goods = new GoodsData[goodsCount];
        lastGoods = 0;
        for (int i = 0; i < goodsCount; i++) {
            GoodsData* entry = &goods[i];
            entry->id = ReadInt();
            entry->name = ReadString();
            entry->text08 = ReadString();
            entry->enabled = ReadByte();
            READ_LOCAL(entry->note)
            if (entry->id > lastGoods) {
                lastGoods = entry->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 4: {
        char* file = LoadFile("data/boot/title.dat", NULL);
        OpenData(file, 0);
        titleCount = ReadShort();
        titles = new TitleData[titleCount];
        lastTitle = 0;
        for (int i = 0; i < titleCount; i++) {
            TitleData* title = &titles[i];
            title->id = ReadInt();
            title->name = ReadString();
            title->text08 = ReadString();
            READ_LOCAL(title->text0C)
            title->enabled = ReadByte();
            READ_LOCAL(title->text14)
            READ_LOCAL(title->note)
            title->kind = ReadByte();
            title->unknown20 = ReadInt();
            title->unknown24 = ReadByte();
            if (title->id > lastTitle) {
                lastTitle = title->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 5: {
        char* file = LoadFile("data/boot/message.dat", NULL);
        OpenData(file, 0);
        messageCount = ReadShort();
        messages = new MessageData[messageCount];
        lastMessage = 0;
        for (int i = 0; i < messageCount; i++) {
            MessageData* message = &messages[i];
            message->id = ReadInt();
            message->name = ReadString();
            message->text08 = ReadString();
            ReadByte();
            READ_LOCAL(message->text)
            message->enabled = ReadByte();
            message->isDefault = ReadByte() == 0;
            if (message->id > lastMessage) {
                lastMessage = message->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 6: {
        char* file = LoadFile("data/boot/se.dat", NULL);
        OpenData(file, 0);
        soundSetCount = ReadShort();
        soundSets = new SoundSetData[soundSetCount];
        lastSoundSet = 0;
        for (int i = 0; i < soundSetCount; i++) {
            SoundSetData* set = &soundSets[i];
            set->id = ReadInt();
            set->name = ReadString();
            set->files[0] = ReadString();
            set->files[1] = ReadString();
            set->files[2] = ReadString();
            set->files[3] = ReadString();
            set->files[4] = ReadString();
            set->files[5] = ReadString();
            set->enabled = ReadByte();
            READ_LOCAL(set->note)
            if (set->id > lastSoundSet) {
                lastSoundSet = set->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    case 7: {
        char* file = LoadFile("data/boot/navigator.dat", NULL);
        OpenData(file, 0);
        navigatorCount = ReadShort();
        navigators = new NavigatorData[navigatorCount];
        lastNavigator = 0;
        for (int i = 0; i < navigatorCount; i++) {
            NavigatorData* navigator = &navigators[i];
            navigator->id = ReadInt();
            navigator->icon = ReadString();
            navigator->key = ReadString();
            if (Region() == 0) {
                navigator->name = ReadString();
                navigator->name = LocalText(navigator->name);
                navigator->first = ReadString();
                navigator->first = LocalText(navigator->first);
                navigator->second = ReadString();
                navigator->second = LocalText(navigator->second);
                navigator->artist = ReadString();
                navigator->artist = LocalText(navigator->artist);
                SkipString();
                SkipString();
                SkipString();
                SkipString();
            } else {
                SkipString();
                SkipString();
                SkipString();
                SkipString();
                navigator->name = ReadString();
                navigator->name = LocalText(navigator->name);
                navigator->first = ReadString();
                navigator->first = LocalText(navigator->first);
                navigator->second = ReadString();
                navigator->second = LocalText(navigator->second);
                navigator->artist = ReadString();
                navigator->artist = LocalText(navigator->artist);
            }
            navigator->group = ReadByte();
            navigator->priority = ReadByte();
            navigator->enabled = ReadByte();
            navigator->unknown0C = ReadByte() == 1;
            // Five flags the program does not use.
            SkipData(1);
            SkipData(4);
            SkipData(1);
            SkipData(1);
            SkipData(1);
            navigator->gift = ReadByte();
            navigator->voice = ReadByte();
            navigator->hasFace = ReadByte() == 1;
            READ_LOCAL(navigator->note)
            if (navigator->id > lastNavigator) {
                lastNavigator = navigator->id;
            }
        }
        CloseData();
        DELETE_ARRAY(file);
        loaded++;
        break;
    }
    }
    return IsLoaded();
}

// FUNCTION: GC471 0x005e7280
void CTuneGameParamManager::Free()
{
    for (int i = 0; i < songCount; i++) {
        DELETE_ARRAY(songs[i].title);
        DELETE_ARRAY(songs[i].art);
        DELETE_ARRAY(songs[i].artist);
        DELETE_ARRAY(songs[i].text10);
        DELETE_ARRAY(songs[i].sortKey);
        DELETE_ARRAY(songs[i].time);
        DELETE_ARRAY(songs[i].tempo);
        DELETE_ARRAY(songs[i].folder);
        for (int j = 0; j < 4; j++) {
            DELETE_ARRAY(songs[i].music[j]);
        }
        for (int j = 0; j < 4; j++) {
            DELETE_ARRAY(songs[i].shots[j]);
        }
        for (int j = 0; j < 4; j++) {
            DELETE_ARRAY(songs[i].chart[j]);
        }
        DELETE_ARRAY(songs[i].text9C);
        DELETE_ARRAY(songs[i].textAC);
    }
    songCount = 0;
    DELETE_ARRAY(songs);
    for (int i = 0; i < count; i++) {
        DELETE_ARRAY(items[i].key);
        DELETE_ARRAY(items[i].name);
        DELETE_ARRAY(items[i].text0C);
        DELETE_ARRAY(items[i].text10);
        DELETE_ARRAY(items[i].text18);
        DELETE_ARRAY(items[i].text1C);
        DELETE_ARRAY(items[i].text20);
        DELETE_ARRAY(items[i].note);
    }
    count = 0;
    DELETE_ARRAY(items);
    for (int i = 0; i < skinCount; i++) {
        DELETE_ARRAY(skins[i].name);
        DELETE_ARRAY(skins[i].text08);
        DELETE_ARRAY(skins[i].text0C);
        DELETE_ARRAY(skins[i].note);
    }
    skinCount = 0;
    DELETE_ARRAY(skins);
    for (int i = 0; i < goodsCount; i++) {
        DELETE_ARRAY(goods[i].name);
        DELETE_ARRAY(goods[i].text08);
        DELETE_ARRAY(goods[i].note);
    }
    goodsCount = 0;
    DELETE_ARRAY(goods);
    for (int i = 0; i < titleCount; i++) {
        DELETE_ARRAY(titles[i].name);
        DELETE_ARRAY(titles[i].text08);
        DELETE_ARRAY(titles[i].text0C);
        DELETE_ARRAY(titles[i].text14);
        DELETE_ARRAY(titles[i].note);
    }
    titleCount = 0;
    DELETE_ARRAY(titles);
    for (int i = 0; i < messageCount; i++) {
        DELETE_ARRAY(messages[i].name);
        DELETE_ARRAY(messages[i].text08);
        DELETE_ARRAY(messages[i].text);
    }
    messageCount = 0;
    DELETE_ARRAY(messages);
    for (int i = 0; i < soundSetCount; i++) {
        DELETE_ARRAY(soundSets[i].name);
        DELETE_ARRAY(soundSets[i].files[0]);
        DELETE_ARRAY(soundSets[i].files[1]);
        DELETE_ARRAY(soundSets[i].files[2]);
        DELETE_ARRAY(soundSets[i].files[3]);
        DELETE_ARRAY(soundSets[i].files[4]);
        DELETE_ARRAY(soundSets[i].files[5]);
        DELETE_ARRAY(soundSets[i].note);
    }
    soundSetCount = 0;
    DELETE_ARRAY(soundSets);
    for (int i = 0; i < navigatorCount; i++) {
        DELETE_ARRAY(navigators[i].icon);
        DELETE_ARRAY(navigators[i].key);
        DELETE_ARRAY(navigators[i].name);
        DELETE_ARRAY(navigators[i].first);
        DELETE_ARRAY(navigators[i].second);
        DELETE_ARRAY(navigators[i].artist);
        DELETE_ARRAY(navigators[i].note);
    }
    navigatorCount = 0;
    DELETE_ARRAY(navigators);
    loaded = 0;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0043bea0 ??_GCTuneGameParamManager@@UAEPAXI@Z
