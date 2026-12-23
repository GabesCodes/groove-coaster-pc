/**
 * @file
 * Reads settings files with the decompiled reader and writes everything it kept and freed. `test_config.py` compares
 * that with the original.
 *
 * `dump_config <cases> <out> [n]`. With `n`, the block of this number is not freed in each file: a mistake on purpose
 * that the test must notice.
 */
/** Allows functions such as `fopen` without a warning. */
#define _CRT_SECURE_NO_WARNINGS
/**
 * Builds the decompiled reader as the port does: it takes its files from LoadFile() here, and is safe against broken
 * ones.
 */
#define PORT_FILES
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <new>
/** Where the sizes of freed blocks go. Null while nobody looks. */
static std::vector<int>* watched;
static int skipped=-1;             ///< Number of the block that is not freed. -1 for none, and inverted once it was
                                   ///< skipped in a file.
/** What stands in front of every block of memory. */
struct Block{
    unsigned size,                 ///< Size that was asked for, in bytes.
        used;                      ///< `0x600DB10C` while the block is in use, 0 after it was freed.
    unsigned pad[2];               ///< Not used. Keeps the block's start at a multiple of 16.
};
/** Hands out a block with a Block in front. */
void* operator new(size_t size){auto* b=(Block*)malloc(size+sizeof(Block));if(!b)throw std::bad_alloc();b->size=unsigned(size);b->used=0x600DB10C;return b+1;}
/** The same for arrays. */
void* operator new[](size_t size){return ::operator new(size);}
/**
 * Frees a block and notes its size, or -1 if it was freed before. While somebody looks, the memory is kept, so that a
 * second time is seen.
 */
static void release(void* p){
    if(!p)return;
    auto* b=(Block*)p-1;
    if(auto* list=watched){
        watched=nullptr;                     // the list itself grows while it is written
        const bool leave=int(list->size())==skipped;
        if(leave)skipped=~skipped;           // once in each file
        else list->push_back(b->used==0x600DB10C?int(b->size):-1);
        watched=list;
        if(leave)return;
    }
    if(b->used!=0x600DB10C)return;           // a second time
    b->used=0;
    if(!watched)free(b);                     // not at once, so that a second time is seen
}
/** Frees through release(). */
void operator delete(void* p)noexcept{release(p);}
/** Frees through release(). */
void operator delete[](void* p)noexcept{release(p);}
/** Frees through release(). */
void operator delete(void* p,size_t)noexcept{release(p);}
/** Frees through release(). */
void operator delete[](void* p,size_t)noexcept{release(p);}
static std::string current;        ///< Text of the settings file in the running case.
static bool known=true;            ///< Whether that file exists.
int gameFileExists(const char*){return known;}
char* LoadFile(const char*,int* size){
    char* copy=new char[current.size()+1];
    memcpy(copy,current.data(),current.size());copy[current.size()]=0;*size=int(current.size());
    return copy;
}
#include "../src/config.cpp"
static FILE* out;                  ///< The file that is written.
/** Writes a whole number, 4 bytes. */
static void number(int v){fwrite(&v,4,1,out);}
/** Runs `work` and writes the sizes of the blocks it freed, in their order. */
template <class Work> static void cleaning(Work work){
    std::vector<int> freed;freed.reserve(100000);
    watched=&freed;work();watched=nullptr;
    if(skipped<-1)skipped=~skipped;
    number(int(freed.size()));fwrite(freed.data(),4,freed.size(),out);
}
/** Writes a text with its length in front. */
static void text(const char* t){number(int(strlen(t)));fwrite(t,1,strlen(t),out);}
static void table(CVarArray& t);
/** Writes a value: name, kind, text, both numbers and its table. */
static void value(CVar& v){
    const float n=v.Number();text(v.name);number(v.kind);text(v.Text());fwrite(&n,4,1,out);number(v.Integer());table(*v.Row());
}
/** Writes a table with its values, as both the game's functions and the fields give them. */
static void table(CVarArray& t){
    number(t.Count());
    const char** all=t.count?t.Texts():nullptr;
    for(int i=0;i<t.count;++i){value(*t.At(i));text(t.Text(i));number(t.Integer(i));text(all[i]);number(t.integers[i]);fwrite(&t.numbers[i],4,1,out);}
}
/**
 * Reads the cases, writes each file's content and what searches in it find, then some special objects and the list of
 * all files. Returns 2 if arguments are missing, 3 if a file cannot be opened.
 */
int main(int argc,char** argv){
    if(argc<3)return 2;
    if(argc>3)skipped=atoi(argv[3]);
    FILE* in=fopen(argv[1],"rb");out=fopen(argv[2],"wb");
    if(!in||!out)return 3;
    auto next=[&]{int v=0;fread(&v,4,1,in);return v;};
    auto string=[&]{std::string s(size_t(next()),0);fread(s.data(),1,s.size(),in);return s;};
    for(int n=next();n-->0;){
        const auto path=string();current=string();
        CVarContainer* file=OpenConfig(path.c_str());
        text(file->path);text(file->title);text(file->folder);number(file->count);
        for(int i=0;i<file->count;++i)value(*file->values[i]);
        // How the game asks.
        for(int probes=next();probes-->0;){
            const auto name=string();const int kind=next();
            int found=-1;
            const CVar* v=file->Find(name.c_str(),kind);
            for(int i=0;i<file->count;++i)if(file->values[i]==v)found=i;
            const auto dot=name.rfind('.');              // the same name as a group and a value in it
            const std::string group=dot==name.npos?"":name.substr(0,dot),last=name.substr(dot+1);
            const CVar* in=file->FindIn(group.c_str(),last.c_str(),kind);
            const CVarArray *list=file->ListIn(group.empty()&&last.size()%2?nullptr:group.c_str(),last.c_str()),*whole=file->Table(name.c_str());
            int places[3]={-1,-1,-1};
            for(int i=0;i<file->count;++i){
                if(file->values[i]==in)places[0]=i;
                if(&file->values[i]->table==list)places[1]=i;
                if(&file->values[i]->table==whole)places[2]=i;
            }
            for(int p:places)number(p);
            number(found);number(file->Has(name.c_str(),false));number(file->Has(name.c_str(),true));
        }
        cleaning([&]{CloseConfig(file);});
    }
    // A container without a file, an empty table, and objects whose texts are gone (these are leaked here).
    cleaning([&]{CVarContainer nothing(nullptr);});
    cleaning([&]{CVarArray empty("t");empty.Refresh();});
    cleaning([&]{CVar bare("v");bare.name=bare.text=nullptr;bare.table.name=nullptr;});
    cleaning([&]{CVarArray one("t");one.Add();one.items[0]=nullptr;});
    cleaning([&]{CVarContainer bare(nullptr);bare.path=bare.title=bare.folder=nullptr;});
    cleaning([&]{CVarContainer bare(nullptr);bare.values=nullptr;});
    cleaning([&]{CVarContainer bare(nullptr);bare.values[0]=nullptr;bare.count=1;});
    cleaning([&]{CVarArray one("t");one.Add();one.count=0;});
    // The list of all files: what it finds under which name.
    CVarManager files,nobody;
    current="a = 1";
    known=false;number(nobody.Load("data/a.cfg")!=nullptr);known=true;
    for(auto* path:{"data/a.cfg","data/dir/b.cfg","C:\\x\\c.cfg"})files.Add(path);
    for(auto* path:{"data/a.cfg","DATA/A.CFG","data/dir/../a.cfg","data/dir\\../a.cfg","data/x/y/../../dir/b.cfg","c:\\X\\C.cfg","data/none.cfg","data//../a.cfg","data/x\\y\\../../a.cfg"}){
        const auto* file=files.Load(path);
        int found=-1;
        for(int i=0;i<3;++i)if(files.files[i]==file)found=i;
        number(found);
    }
    const CVar* none=nullptr;
    text(const_cast<CVar*>(none)->Text(1));number(const_cast<CVar*>(none)->Integer(1));
    fclose(out);
    return 0;
}
