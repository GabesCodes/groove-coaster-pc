/**
 * @file
 * The reader for the `*.cfg` files of `data/`.
 *
 * ```{.unparsed}
 * speed = 5              // a whole number, CONFIG_INTEGER
 * rate = 0.5             // a number, CONFIG_NUMBER. 5.0 is one too, 5 is not
 * title = "text"         // CONFIG_TEXT
 * start = &label         // CONFIG_LABEL
 * list = ( 1, "a", 3 )   // CONFIG_TABLE. Tables can stand in tables
 * group = { speed = 5 }  // becomes group.speed. Groups can stand in groups, the = can be left out
 * ```
 *
 * - Comments are as in C++. A backslash at the end of a line joins it to the next one.
 * - `#` stands for the name of the file without folder and ending, everywhere, also inside a text.
 * - `./` and `../` right behind `"` or `&` stand for the folder of the file and the one above.
 * - In a table `"file[01-12].png"` stands for twelve texts, `"file[5].png"` for five, 1 to 5.
 * - In a text `\n`, `\t`, `\'` and a double backslash work as in C++. There is no way to write a quote.
 * - A name that comes twice keeps the last value. Only the values of a second table are added to those of the first.
 * - Names are letters, digits, `_` and `.`, and upper and lower case differ.
 *
 * A CVarContainer is one file, a CVar one value, a CVarArray the values of a table. CVarManager keeps files that were
 * read. The class names are the original's.
 *
 * The original was linked with link-time code generation here: it passes arguments in registers. Files that call these
 * functions only match when they are linked with them, as `decomp/tools/match.py` does.
 */
#pragma once

/** What a value is. For CVarContainer::Find() 0 means any. */
enum ConfigKind {
    CONFIG_NONE = 0,               ///< Nothing stands behind the name.
    CONFIG_TEXT = 1,               ///< In quotes.
    CONFIG_NUMBER = 2,             ///< Without quotes and with a period, such as `5.0`.
    CONFIG_INTEGER = 3,            ///< Without quotes and without a period. Also a bare word, which has the number 0.
    CONFIG_LABEL = 4,              ///< Begins with `&`, which is not part of the text.
    CONFIG_TABLE = 5               ///< In round brackets.
};

class CVar;
/** The values of a table. 36 bytes. Every CVar has one, which is empty if the value is no table. */
class CVarArray {
public:
    /**
     * Makes an empty table.
     * @param newName  Name of the value it belongs to. Copied.
     */
    CVarArray(const char* newName);
    /** Frees the values. */
    virtual ~CVarArray();
    /** Number of values. */
    int Count();
    /**
     * A value of the table.
     * @param index  From 0. The original does not check it.
     * @return The value. In our program NULL when there is no such value.
     */
    CVar* At(int index);
    /**
     * Adds an empty value called `table[3]`, by its place.
     * @return The new value. Owned by the table.
     * @callers AddFrom(), CVar::Read()
     */
    CVar* Add();
    /**
     * Reads one value from the text of a file and adds it.
     * @param at  Where the value begins.
     * @return Characters taken, see CVar::Read().
     * @callers Read()
     */
    int AddFrom(const char* at);
    /**
     * Reads a table and adds its values to those that are there already.
     * @param at  The opening bracket, in a text from CVarContainer::Clean().
     * @return Characters taken, with both brackets.
     * @callers CVar::Read()
     * @quirk A `}` in a table makes the original add empty values for ever. Without the closing bracket it reads on
     *        behind the end of the file. Our program stops at both.
     */
    int Read(const char* at);
    /**
     * A value as text, see CVar::Text().
     * @param index  From 0. The original does not check it.
     * @return The text, owned by the value. In our program empty when there is no such value.
     */
    const char* Text(int index);
    /**
     * A value as a whole number, see CVar::Integer().
     * @param index  From 0. The original does not check it.
     * @return The number. In our program 0 when there is no such value.
     */
    int Integer(int index);
    /**
     * All values as texts, for the staff roll.
     * @return Count() texts, owned by the values. NULL for an empty table.
     */
    const char** Texts();
    /** Fills #texts, #integers and #numbers again. Called by Texts() if a range such as `[1-12]` was read. */
    void Refresh();

    char* name;                    ///< +04 Name of the value the table belongs to. Owned.
    int count;                     ///< +08 Number of values.
    int room;                      ///< +0C Values that fit into the lists below. 0, then 16 and always twice as many.
    bool grown;                    ///< +10 A range such as `[1-12]` has added values that the three lists do not have
                                   ///< yet.
    CVar** items;                  ///< +14 The values. Owned.
    const char** texts;            ///< +18 Their texts, for Texts(). They belong to the values.
    float* numbers;                ///< +1C The same as numbers. Nothing in the decompiled source reads it.
    int* integers;                 ///< +20 The same as whole numbers. Nothing in the decompiled source reads it.
};
/**
 * One value of a file. 64 bytes.
 *
 * Whatever #kind it has, it can be read as text and as number: a text that does not begin with a number is 0.
 */
class CVar {
public:
    /**
     * Makes an empty value.
     * @param newName  Its name, with the group in front. Copied.
     */
    CVar(const char* newName);
    /** Frees the texts and the table. */
    virtual ~CVar();
    /**
     * Reads the value from the text of a file.
     *
     * A text with a range such as `[1-12]` becomes the first text of the range. The table that the value is in gets the
     * others. Outside a table the text stays as it is.
     * @param at  Where the value begins, in a text from CVarContainer::Clean().
     * @return Characters taken, with spaces in front and quotes.
     * @callers CVarContainer::Parse(), CVarContainer::Add(), CVarArray::AddFrom()
     * @quirk The original has room for 511 characters and does not check it. For a range it has room for the text as it
     *        stands in the file, which is too short if the numbers need more places than the brackets leave.
     */
    int Read(const char* at);
    /**
     * Sets text and numbers. The #kind stays.
     * @param newText  The text. Copied.
     * @callers Read()
     */
    void SetText(const char* newText);
    /**
     * The value as text.
     *
     * This and the next two may be called for a value that does not exist, because CVarContainer::Find() returns NULL
     * for it. The original crashes then, unless `ifMissing` is set, which nothing in the decompiled source does. Our
     * program always returns the value for nothing.
     * @param ifMissing  Not 0 allows a value that does not exist.
     * @return The text, owned by the value. Empty for a table and when there is nothing.
     */
    const char* Text(char ifMissing = 0);
    /**
     * The value as a number.
     * @param ifMissing  See Text().
     * @return The number. 0 for a table, for a text without a number and when there is nothing.
     */
    float Number(char ifMissing = 0);
    /**
     * The value as a whole number.
     * @param ifMissing  See Text().
     * @return The number without what stands behind a period. 0 as with Number().
     */
    int Integer(char ifMissing = 0);
    /** The table. Empty if the value is none. Used for tables in tables, such as the `MovieList` of a screen. */
    CVarArray* Row();

    char* name;                    ///< +04 Name with the group in front. Owned.
    int kind;                      ///< +08 A #ConfigKind.
    char* text;                    ///< +0C The value as text, without quotes. Never NULL. Owned.
    float number;                  ///< +10 The value as a number.
    int integer;                   ///< +14 The value as a whole number.
    CVarArray table;               ///< +18 The values in round brackets.
    CVarArray* owner;              ///< +3C The table this value is in. NULL outside a table.
};
/** One file with all its values. 28 bytes. */
class CVarContainer {
public:
    /**
     * Reads a file. If there is a mistake in it, the values before that stay.
     * @param newPath  Path of the file. NULL makes an empty object.
     * @callers CVarManager::Add(), OpenConfig()
     */
    CVarContainer(const char* newPath);
    /** Frees all values. */
    virtual ~CVarContainer();
    /**
     * Reads the file at #path.
     * @param encrypted  True for the ending `.cpt`. Such files are not read: `data/` has none, and that part of the
     *                   original is left out here.
     * @return False when the file is not there or has a mistake. Nobody looks at it.
     * @callers CVarContainer::CVarContainer()
     */
    bool Parse(bool encrypted);
    /**
     * Takes comments and spaces out, and puts in what a number sign or a dot with a slash stand for.
     *
     * Of the spaces outside a text one is left in front of a letter, a digit, an underscore or a dot. Texts in code
     * page 932 stay whole.
     * @param text  The file as it is.
     * @return A new text, which the caller deletes. NULL when a text or comment has no end, for a line end or an
     *         escaped quote in a text, and for a backslash in the middle of a line.
     * @callers Parse()
     */
    char* Clean(const char* text);
    /**
     * Adds a value and reads it.
     * @param name  Name with the group in front.
     * @param at    Where the value begins in the text of the file.
     * @return Characters taken, see CVar::Read().
     * @callers Parse()
     */
    int Add(const char* name, const char* at);
    /**
     * Finds a value by its name.
     * @param name  Name with the group in front.
     * @param kind  A #ConfigKind it must have, 0 for any. Mind that `5` is no #CONFIG_NUMBER.
     * @return The value, or NULL. Owned by the file.
     */
    CVar* Find(const char* name, int kind = 0);
    /**
     * Finds a table by its name.
     * @param name  Name with the group in front.
     * @return The table, or NULL when there is no such value or it is no table. Owned by the file.
     */
    CVarArray* Table(const char* name);
    /**
     * Finds a value in a group.
     * @param group  Name of the group. NULL or an empty text for none.
     * @param name   Name in the group.
     * @param kind   See Find().
     * @return The value, or NULL. Owned by the file.
     */
    CVar* FindIn(const char* group, const char* name, int kind = 0);
    /**
     * Finds a table in a group.
     * @param group  Name of the group. NULL or an empty text for none.
     * @param name   Name in the group.
     * @return The table, or NULL as with Table(). Owned by the file.
     */
    CVarArray* ListIn(const char* group, const char* name);
    /**
     * Whether there is a group with at least one value.
     *
     * Used to go through numbered groups until one is missing.
     * @param group     Name of the group, at most 62 characters.
     * @param anywhere  Not 0 also finds a group inside another one, and one whose name only ends like this. Every
     *                  caller in the decompiled source passes 0.
     * @return True when there is one.
     */
    bool Has(const char* group, int anywhere);

    char* path;                    ///< +04 Path as it was given. Owned.
    char* title;                   ///< +08 Name of the file without folder and ending, for `#`. Owned.
    char* folder;                  ///< +0C Its folder with the last slash, for `./`. Owned.
    CVar** values;                 ///< +10 The values in the order of the file. Owned.
    int room;                      ///< +14 Values that fit into #values. 16 and always 16 more.
    int count;                     ///< +18 Number of values.
};
/** Keeps the files that were read, so that each is read only once. 12 bytes. There is one, see Configs(). */
class CVarManager {
public:
    /** Makes an empty list. */
    CVarManager();
    /** Frees all files. */
    virtual ~CVarManager();
    /**
     * Gets a file.
     *
     * The original has read all files of `data/` at the start (`0044F450`) and only searches here. Our program reads a
     * file when it is first asked for.
     * @param path  Path from the game's folder, such as `data/trophy_reword.cfg`. Upper and lower case are the same.
     *              `../` is worked out.
     * @return The file, or NULL when there is none. Owned by this object.
     * @callers CSeqTaskBase::Init(), CSeq_Base::Step(), TrophyRewards(), and the staff roll
     * @quirk With more `../` than folders the original searches on in front of the text. Our program stops.
     */
    CVarContainer* Load(const char* path);
    /**
     * Reads a file and adds it to the list, even if it cannot be read.
     * @param path  Path of the file.
     */
    void Add(const char* path);
    /** Frees all files. Called by the destructor. */
    void Clear();

    CVarContainer** files;         ///< +04 The files. Owned. NULL without any.
    int count;                     ///< +08 Number of files.
};
/** The files that were read. Made at the first call. */
CVarManager* Configs();
/**
 * Reads a file for the caller alone, without CVarManager.
 * @param path  Path from the game's folder.
 * @return The file, or NULL when it is not there. CloseConfig() frees it. For the path NULL the original returns an
 *         empty file, our program NULL.
 * @callers JudgeConfig::Load(), ExpConfig::Load(), TestConfig::Load(), DisplayConfig::Load()
 */
CVarContainer* OpenConfig(const char* path);
/**
 * Frees a file from OpenConfig().
 * @param file  The file. NULL does nothing.
 * @callers JudgeConfig::Load(), ExpConfig::Load(), TestConfig::Load(), DisplayConfig::Load()
 */
void CloseConfig(CVarContainer* file);

// The names other files use for the same classes.
/** Another name for CVar, used by the scripts. */
typedef CVar ConfigValue;
/** Another name for CVar. No longer used. */
typedef CVar ConfigRecord;
/** Another name for CVar, used by the staff roll. */
typedef CVar ConfigInteger;
/** Another name for CVarArray, used by several screens for a row of `MovieList`. */
typedef CVarArray ConfigRow;
/** Another name for CVarArray. No longer used. */
typedef CVarArray ConfigList;
/** Another name for CVarContainer, used for files with numbered groups. */
typedef CVarContainer ConfigGroups;
