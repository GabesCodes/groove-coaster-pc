/**
 * @file
 * Reads the `*.cfg` files. The format is described in `config.h`.
 */
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#ifdef PORT_FILES
char* LoadFile(const char* path, int* size);           // our program looks files up in its own data folders
int gameFileExists(const char* path);
#endif

/**
 * Copies a text.
 * @param text  The text.
 * @return A new text, which the caller deletes with `delete[]`.
 */
static char* Copy(const char* text)
{
    char* copy = new char[strlen(text) + 1];
    strcpy(copy, text);
    return copy;
}

/**
 * Whether a character can be part of a name: a letter, a digit, an underscore or a dot.
 * @param at  The character.
 * @return True if so.
 */
static bool IsWord(const char* at)
{
    return isalnum((unsigned char)*at) || *at == '_' || *at == '.';
}

/**
 * Reads a number the way the original's C library does.
 *
 * That one reads `1d2` as 100. Later ones do not, but read `0x10`, `inf` and `nan` as numbers. So other builds cut the
 * text to what the old library accepts.
 * @param text  The text. What stands behind the number is ignored.
 * @return The number, 0 when the text does not begin with one.
 */
static double ToNumber(const char* text)
{
#if _MSC_VER >= 1900
    char plain[512];
    int length = 0;
    bool exponent = false;
    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (*text == '-' || *text == '+') {
        plain[length++] = *text++;
    }
    for (; length < (int)sizeof(plain) - 2; text++) {
        if (!exponent && length > 0 && strchr("eEdD", *text) != NULL && *text != 0) {
            exponent = true;
            plain[length++] = 'e';
            if (text[1] == '-' || text[1] == '+') {
                plain[length++] = *++text;
            }
        } else if (isdigit((unsigned char)*text) || (*text == '.' && !exponent)) {
            plain[length++] = *text;
        } else {
            break;
        }
    }
    plain[length] = 0;
    text = plain;
#endif
    return atof(text);
}

/**
 * Is told about mistakes in a file. Empty in the original too.
 * @param file  CVarContainer::title of the file.
 * @param what  The name at the mistake, or NULL.
 * @callers CVarContainer::Parse(), CVarContainer::Clean()
 */
// FUNCTION: GC471 0x00450de0
static void Complain(const char* file, const char* what)
{
}

// ---- Tables ----

// FUNCTION: GC471 0x00450a10
CVarArray::CVarArray(const char* newName)
{
    name = Copy(newName);
    items = NULL;
    texts = NULL;
    integers = NULL;
    numbers = NULL;
    grown = false;
    count = 0;
    room = 0;
}

// FUNCTION: GC471 0x00450a90
CVarArray::~CVarArray()
{
    if (items != NULL) {
        for (int i = 0; i < count; i++) {
            delete items[i];
        }
        delete[] items;
    }
    delete[] name;
    delete[] texts;
    delete[] numbers;
    delete[] integers;
}

// FUNCTION: GC471 0x00450b10
int CVarArray::Count()
{
    return count;
}

// FUNCTION: GC471 0x00450b20
int CVarArray::Read(const char* at)
{
    int used = 1;
    while (at[used] != 0 && at[used] != ')') {
        int taken = AddFrom(at + used);
        used += taken;
        if (at[used] == ',') {
            used++;
        }
#ifdef PORT_FILES                  // the original adds empty values for ever at a stray }
        else if (taken == 0) {
            break;
        }
#endif
    }
#ifdef PORT_FILES                  // and goes on behind the end of a file without the )
    if (at[used] == 0) {
        return used;
    }
#endif
    return used + 1;
}

/**
 * @def INSIDE(index, other)
 * Leaves the function for an index outside the table. Empty in the matching build, because the original does not check.
 * @param index  Index into the table, from 0.
 * @param other  What the function then returns.
 */
#ifdef PORT_FILES                  // the original does not check the index
#define INSIDE(index, other) if ((unsigned)(index) >= (unsigned)count) return other
#else
#define INSIDE(index, other)
#endif

// FUNCTION: GC471 0x00450b60
const char* CVarArray::Text(int index)
{
    INSIDE(index, "");
    return items[index]->text;
}

// FUNCTION: GC471 0x00450b70
int CVarArray::Integer(int index)
{
    INSIDE(index, 0);
    return items[index]->integer;
}

// FUNCTION: GC471 0x00450b80
CVar* CVarArray::At(int index)
{
    INSIDE(index, NULL);
    return items[index];
}

// FUNCTION: GC471 0x00450b90
const char** CVarArray::Texts()
{
    if (grown) {
        Refresh();
    }
    return texts;
}

/**
 * Makes one of the lists of CVarArray larger.
 * @param[in,out] list  The list. The old one is deleted, if it had entries.
 * @param used          Entries to copy, 0 when there is no list yet.
 * @param room          Entries of the new list.
 */
template <class T> static void Grow(T** list, int used, int room)
{
    T* larger = new T[room];
    if (used != 0) {
        memcpy(larger, *list, used * sizeof(T));
        delete[] *list;
    }
    *list = larger;
}

// FUNCTION: GC471 0x00450ba0
CVar* CVarArray::Add()
{
    char itemName[256];
    sprintf(itemName, "%s[%d]", name, count);
    if (room <= count) {
        int larger = room != 0 ? room * 2 : 16;
        Grow(&items, room, larger);
        Grow(&texts, room, larger);
        Grow(&numbers, room, larger);
        Grow(&integers, room, larger);
        room = larger;
    }
    CVar* item = new CVar(itemName);
    items[count] = item;
    item->owner = this;
    count++;
    return item;
}

// FUNCTION: GC471 0x00450d40
int CVarArray::AddFrom(const char* at)
{
    int index = count;
    Add();
    int used = items[index]->Read(at);
    texts[index] = items[index]->text;
    integers[index] = items[index]->integer;
    numbers[index] = items[index]->number;
    return used;
}

// FUNCTION: GC471 0x00450d90
void CVarArray::Refresh()
{
    for (int i = 0; i < count; i++) {
        texts[i] = items[i]->text;
        integers[i] = items[i]->integer;
        numbers[i] = items[i]->number;
    }
}

// ---- Values ----

// FUNCTION: GC471 0x0044f7a0
CVar::CVar(const char* newName) : table(newName)
{
    owner = NULL;
    name = Copy(newName);
    kind = CONFIG_NONE;
    text = new char[1];
    text[0] = 0;
    number = 0.0f;
    integer = 0;
}

// FUNCTION: GC471 0x0044f820 ??_GCVar@@UAEPAXI@Z
CVar::~CVar()
{
    delete[] name;
    delete[] text;
}

// FUNCTION: GC471 0x0044fb60
void CVar::SetText(const char* newText)
{
    if (strlen(text) < strlen(newText)) {
        delete[] text;
        text = new char[strlen(newText) + 1];
    }
    strcpy(text, newText);
    number = (float)ToNumber(newText);
    integer = atoi(newText);
}

// FUNCTION: GC471 0x0044fbf0
CVarArray* CVar::Row()
{
    return &table;
}

/**
 * @def MISSING(value)
 * Leaves a function of CVar for a value that is not in the file, where `this` is NULL.
 *
 * The matching build does so only if the caller has set `ifMissing`, as the original does. Our program always does.
 * @param value  What the function then returns.
 */
#ifdef PORT_FILES                  // always, where the original would crash
#define MISSING(value) const CVar* self = this; if (self == NULL) return value
#else
#define MISSING(value) if (this == NULL && ifMissing) return value
#endif

// FUNCTION: GC471 0x0044fc00
const char* CVar::Text(char ifMissing)
{
    MISSING("");
    return text;
}

// FUNCTION: GC471 0x0044fc20
float CVar::Number(char ifMissing)
{
    MISSING(0.0f);
    return number;
}

// FUNCTION: GC471 0x0044fc40
int CVar::Integer(char ifMissing)
{
    MISSING(0);
    return integer;
}

// FUNCTION: GC471 0x0044f870
int CVar::Read(const char* at)
{
    char word[512];
    char pattern[32];
    int length = 0;
    bool quoted = false;
    kind = CONFIG_NONE;
    if (at[0] == '(') {
        kind = CONFIG_TABLE;
        return table.Read(at);
    }
    int used = 0;
    while (at[used] == ' ') {
        used++;
    }
    for (; at[used] != 0; used++) {
        char c = at[used];
        if (!quoted) {
            if (c == '"') {
                quoted = true;
                if (kind == CONFIG_NONE) {
                    kind = CONFIG_TEXT;
                }
                continue;
            }
            if (c == '&') {
                if (kind == CONFIG_NONE) {
                    kind = CONFIG_LABEL;
                }
                continue;
            }
            if (c == ' ' || c == ')' || c == ',' || c == '}') {
                break;
            }
            if (kind == CONFIG_NONE) {
                kind = CONFIG_INTEGER;
            }
            if (kind == CONFIG_INTEGER && c == '.') {
                kind = CONFIG_NUMBER;
            }
        } else if (c == '"') {
            used++;
            break;
        }
#ifdef PORT_FILES                  // the original writes past the end
        if (length < (int)sizeof(word) - 1)
#endif
        word[length++] = c;
    }
    if (kind == CONFIG_NONE) {
        return used;
    }
    word[length] = 0;
    char* open = strchr(word, '[');
    char* dash = NULL;
    char* close = NULL;
    if (open != NULL) {
        dash = strchr(open, '-');
        close = strchr(open, ']');
        if (close != NULL) {
            for (char* digit = open + 1; digit < close; digit++) {
                if ((signed char)*digit < 0 || (!isdigit(*digit) && *digit != '-')) {
                    open = NULL;
                    break;
                }
            }
        }
    }
    if (owner == NULL || open == NULL || close == NULL) {
        SetText(word);
        return used;
    }
#ifdef PORT_FILES                  // the original's is too short for "[1-1000]"
    char* made = new char[strlen(word) + 32];
#else
    char* made = new char[strlen(word) + 1];
#endif
    if (dash > close) {
        dash = NULL;
    }
    *open = 0;
    *close = 0;
    if (dash != NULL) {
        *dash = 0;
    }
    int width = 0;
    int from = 1;
    int to;
    if (dash != NULL) {
        if (open[1] == '0') {
            width = (int)(dash - open) - 1;
        }
        from = atoi(open + 1);
        to = atoi(dash + 1);
    } else {
        to = atoi(open + 1);
    }
    if (width != 0) {
        sprintf(pattern, "%s%d%s", "%s%0", width, "d%s");
    } else {
        sprintf(pattern, "%s%d%s", "%s%", 0, "d%s");
    }
    for (int i = from; i <= to; i++) {
        sprintf(made, pattern, word, i, close + 1);
        if (i == from) {
            SetText(made);
        } else {
            CVar* next = owner->Add();
            next->kind = kind;
            next->SetText(made);
            owner->grown = true;
        }
    }
    delete[] made;
    return used;
}

// ---- Files ----

// FUNCTION: GC471 0x0044fc60
CVarContainer::CVarContainer(const char* newPath)
{
    char drive[_MAX_DRIVE], directory[MAX_PATH], file[_MAX_FNAME], ending[_MAX_EXT];
    if (newPath != NULL) {
        path = new char[strlen(newPath) + 1];
        strcpy(path, newPath);
    } else {
        path = new char[1];
        path[0] = 0;
    }
    _splitpath(path, drive, directory, file, ending);
    title = new char[strlen(file) + 1];
    strcpy(title, file);
    folder = new char[strlen(drive) + strlen(directory) + 1];
    sprintf(folder, "%s%s", drive, directory);
    room = 16;
    values = new CVar*[room];
    count = 0;
    if (newPath != NULL) {
        Parse(strncmp(ending, ".cpt", 256) == 0);
    }
}

// FUNCTION: GC471 0x0044fe10
CVarContainer::~CVarContainer()
{
    delete[] path;
    delete[] title;
    delete[] folder;
    if (values != NULL) {
        for (int i = 0; i < count; i++) {
            delete values[i];
        }
        delete[] values;
    }
}

// FUNCTION: GC471 0x0044fe80
CVar* CVarContainer::FindIn(const char* group, const char* name, int kind)
{
    char full[256];
    if (group != NULL && group[0] != 0) {
        sprintf(full, "%s.%s", group, name);
        return Find(full, kind);
    }
    return Find(name, kind);
}

// FUNCTION: GC471 0x0044fee0
CVar* CVarContainer::Find(const char* name, int kind)
{
    for (int i = 0; i < count; i++) {
        if ((kind == 0 || kind == values[i]->kind) && strcmp(values[i]->name, name) == 0) {
            return values[i];
        }
    }
    return NULL;
}

// FUNCTION: GC471 0x0044ff60
CVarArray* CVarContainer::ListIn(const char* group, const char* name)
{
    char full[256];
    if (group != NULL && group[0] != 0) {
        sprintf(full, "%s.%s", group, name);
        name = full;
    }
    return Table(name);
}

// FUNCTION: GC471 0x0044ffe0
CVarArray* CVarContainer::Table(const char* name)
{
    CVar* value = Find(name, CONFIG_TABLE);
    if (value == NULL) {
        return NULL;
    }
    return &value->table;
}

// FUNCTION: GC471 0x00450000
bool CVarContainer::Has(const char* group, int anywhere)
{
    char start[64];
    sprintf(start, "%s.", group);
    for (int i = 0; i < count; i++) {
        if (!(char)anywhere) {
            const char* own = values[i]->name;
            if (own == strstr(own, start)) {
                return true;
            }
        } else if (strstr(values[i]->name, start) != NULL) {
            return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x004500a0
int CVarContainer::Add(const char* name, const char* at)
{
    if (count >= room) {
        room += 16;
        CVar** larger = new CVar*[room];
        memcpy(larger, values, count * sizeof(CVar*));
        delete[] values;
        values = larger;
    }
    values[count] = new CVar(name);
    int used = values[count]->Read(at);
    count++;
    return used;
}

// FUNCTION: GC471 0x00450130
bool CVarContainer::Parse(bool encrypted)
{
    if (encrypted) {               // *.cpt, which data/ does not have. Left out on purpose
        return false;
    }
#ifdef PORT_FILES
    int size = 0;
    char* raw = LoadFile(path, &size);
    if (raw == NULL) {
        return false;
    }
    int length = 0;                // what reading in text mode does
    for (int i = 0; i < size && raw[i] != 0x1A; i++) {
        if (raw[i] != '\r' || raw[i + 1] != '\n') {
            raw[length++] = raw[i];
        }
    }
#else
    FILE* file = fopen(path, "rt");
    if (file == NULL) {
        return false;
    }
    fseek(file, 0, SEEK_END);
    int size = ftell(file);
    char* raw = new char[size + 1];
    fseek(file, 0, SEEK_SET);
    int length = (int)fread(raw, 1, size, file);
    fclose(file);
#endif
    raw[length] = 0;
    char* text = Clean(raw);
    delete[] raw;
    if (text == NULL) {
        return false;
    }
    char group[256] = "";
    char full[256];
    bool good = true;
    for (char* at = text; *at != 0;) {
        while (*at == ' ') {
            at++;
        }
        if (*at == '}') {
            if (group[0] == 0) {
                Complain(title, NULL);
                good = false;
                break;
            }
            char* dot = strrchr(group, '.');
            if (dot != NULL) {
                *dot = 0;
            } else {
                group[0] = 0;
            }
            at++;
        }
        if (*at == 0) {
            break;
        }
        while (*at == ' ') {
            at++;
        }
        char* name = at;
        while (IsWord(at)) {
            at++;
        }
        if (*at == '=') {
            *at++ = 0;
        } else if (*at != '{') {
            *at = 0;
            Complain(title, name);
            good = false;
            break;
        }
        if (*at == '{') {
            *at++ = 0;
            if (group[0] != 0) {
                sprintf(group + strlen(group), ".%s", name);
            } else {
                strcpy(group, name);
            }
            continue;
        }
        if (group[0] != 0) {
            sprintf(full, "%s.%s", group, name);
        } else {
            strcpy(full, name);
        }
        CVar* known = Find(full, 0);
        if (known != NULL) {
            at += known->Read(at);
        } else {
            at += Add(full, at);
        }
    }
    delete[] text;
    return good;
}

/**
 * @def EMIT(c)
 * Writes a character of CVarContainer::Clean(), with a space in front if one was left out before a name.
 * @param c  The character.
 */
// FUNCTION: GC471 0x00450470
char* CVarContainer::Clean(const char* text)
{
    size_t titleLength = strlen(title);
    size_t folderLength = strlen(folder);
    size_t length = 0;
    const char* at;
    for (at = text; *at != 0; at++) {
        length++;
        if (*at == '#') {
            length += titleLength;
        }
        if (strncmp(at, "&./", 3) == 0 || strncmp(at, "\"./", 3) == 0 || strncmp(at, "&../", 4) == 0 || strncmp(at, "\"../", 4) == 0) {
            length += folderLength;
        }
    }
    char* clean = new char[length + 1];
    char* out = clean;
    for (at = text; *at != 0; at++) {
        if (*at == '#') {
            out += sprintf(out, "%s", title);
        } else if (strncmp(at, "&./", 3) == 0) {
            out += sprintf(out, "&%s", folder);
            at += 2;
        } else if (strncmp(at, "\"./", 3) == 0) {
            out += sprintf(out, "\"%s", folder);
            at += 2;
        } else if (strncmp(at, "&../", 4) == 0) {
            out += sprintf(out, "&%s../", folder);
            at += 3;
        } else if (strncmp(at, "\"../", 4) == 0) {
            out += sprintf(out, "\"%s../", folder);
            at += 3;
        } else {
            *out++ = *at;
        }
    }
    *out = 0;

    enum { PLAIN, LINE_COMMENT, COMMENT, TEXT, ESCAPE, SECOND_BYTE } state = PLAIN;
    bool space = false;            // stands before the next word
    bool wrong = false;
    out = clean;
    const char* in = clean;
#define EMIT(c) \
    if (space && IsWord(in)) \
        *out++ = ' '; \
    *out++ = (c); \
    space = false
    while (*in != 0 && !wrong) {
        unsigned char c = *in;
        switch (state) {
        case PLAIN:
            if (c == '/' && in[1] == '/') {
                state = LINE_COMMENT;
                space = true;
                in += 2;
                continue;
            }
            if (c == '/' && in[1] == '*') {
                state = COMMENT;
                space = true;
                in += 2;
                continue;
            }
            if (c == '"') {
                state = TEXT;
                EMIT(*in);
            } else if (c == '\\') {
                if (in[1] != '\n') {
                    wrong = true;
                } else {
                    in += 2;
                    continue;
                }
            } else if (c == '\r' || c == '\n' || c == '\t' || c == ' ') {
                space = true;
            } else {
                EMIT(*in);
            }
            break;
        case LINE_COMMENT:
            if (c == '\n') {
                state = PLAIN;
            }
            break;
        case COMMENT:
            if (c == '*' && in[1] == '/') {
                state = PLAIN;
                in += 2;
                continue;
            }
            break;
        case TEXT:
            if ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC)) {
                state = SECOND_BYTE;
                EMIT(*in);
            } else if (c == '"') {
                state = PLAIN;
                EMIT(*in);
            } else if (c == '\\') {
                state = ESCAPE;
            } else if (c == '\n') {
                wrong = true;
            } else {
                EMIT(*in);
            }
            break;
        case ESCAPE:
            state = TEXT;
            switch (c) {
            case '\n':
                break;
            case '"':              // there is no way to write a quote
                wrong = true;
                break;
            case '\'':
            case '\\':
                *out++ = c;
                break;
            case 'n':
                *out++ = '\n';
                break;
            case 't':
                *out++ = '\t';
                break;
            default:
                *out++ = '\\';
                *out++ = c;
                break;
            }
            break;
        case SECOND_BYTE:
            state = TEXT;
            EMIT(*in);
            break;
        }
        in++;
    }
#undef EMIT
    *out = 0;
    if (wrong || state == COMMENT || state == TEXT || state == ESCAPE) {
        Complain(title, NULL);
        delete[] clean;
        return NULL;
    }
    return clean;
}

// ---- All files ----

// FUNCTION: GC471 0x0044f280
CVarManager::CVarManager() : files(NULL), count(0)
{
}

// FUNCTION: GC471 0x0044f2c0
CVarManager::~CVarManager()
{
    Clear();
}

// FUNCTION: GC471 0x0044f2d0
void CVarManager::Clear()
{
    if (files != NULL) {
        for (int i = 0; i < count; i++) {
            delete files[i];
        }
        delete[] files;
        files = NULL;
        count = 0;
    }
}

// FUNCTION: GC471 0x0044f640
void CVarManager::Add(const char* path)
{
    CVarContainer** larger = new CVarContainer*[count + 1];
    if (files != NULL) {
        memcpy(larger, files, count * sizeof(CVarContainer*));
        delete[] files;
    }
    files = larger;
    files[count] = new CVarContainer(path);
    count++;
}

// FUNCTION: GC471 0x0044f340
CVarContainer* CVarManager::Load(const char* path)
{
    char name[256];
    char rest[256];
    strcpy(name, path);
    for (char* up = strstr(name, "../"); up != NULL; up = strstr(name, "../")) {
        char* end = up - 2;
        up[0] = 0;
#ifdef PORT_FILES
        if (end < name) {
            break;
        }
#endif
#ifdef PORT_FILES                  // the original looks on in front of the text when there is no folder left
        while (end > name && *end != '/' && *end != '\\') {
#else
        while (*end != '/' && *end != '\\') {
#endif
            end--;
        }
        *end = 0;
        sprintf(rest, "%s%s", name, up + 2);
        strcpy(name, rest);
    }
    for (int i = 0; i < count; i++) {
        if (_stricmp(files[i]->path, name) == 0) {
            return files[i];
        }
    }
#ifdef PORT_FILES
    if (gameFileExists(name)) {
        Add(name);
        return files[count - 1];
    }
#endif
    return NULL;
}

// FUNCTION: GC471 0x0044f700
CVarContainer* OpenConfig(const char* path)
{
#ifdef PORT_FILES
    if (path == NULL || !gameFileExists(path)) {
        return NULL;
    }
#else
    if (path != NULL) {
        FILE* file = fopen(path, "r");
        if (file == NULL) {
            return NULL;
        }
        fclose(file);
    }
#endif
    return new CVarContainer(path);
}

// FUNCTION: GC471 0x0044f790
void CloseConfig(CVarContainer* file)
{
    if (file != NULL) {
        delete file;
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0044f290 ??_GCVarManager@@UAEPAXI@Z
// FUNCTION: GC471 0x0044fdf0 ??_GCVarContainer@@UAEPAXI@Z
// FUNCTION: GC471 0x00450a70 ??_GCVarArray@@UAEPAXI@Z
