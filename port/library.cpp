/**
 * @file
 * Where the game data is on the disk. The functions are described in `library.hpp`.
 */
/** Keeps `windows.h` from defining `min` and `max` as macros. */
#define NOMINMAX
/** Leaves the rarely used parts out of `windows.h`. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include "library.hpp"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace library {
namespace fs=std::filesystem;
namespace {
/**
 * Every file of the 4.74 songs, sorted by path.
 *
 * One entry is a letter for the folder, see place(), then 40 hexadecimal digits of the SHA-1, then the path in lower
 * case with forward slashes. The path begins at character 41.
 */
const char* const entries[]={
#include "index474.inc"
};
/**
 * Reads an environment variable.
 * @param name  Its name.
 * @return Its value as a path, empty when it is not set.
 */
fs::path variable(const wchar_t* name){
    wchar_t* raw=nullptr;size_t count=0;
    _wdupenv_s(&raw,&count,name);
    fs::path value=raw?raw:L"";
    std::free(raw);
    return value;
}
/**
 * Finds a file in #entries.
 * @param name  Path below `data/`.
 * @return The entry, or `nullptr` when it is not listed.
 */
const char* lookup(const fs::path& name){
    std::string key;
    for(const wchar_t c:name.lexically_normal().generic_wstring()){
        if(c>127)return nullptr;                                       // only plain names are listed
        key+=char(c>='A'&&c<='Z'?c+32:c);
    }
    const auto it=std::lower_bound(std::begin(entries),std::end(entries),key,
        [](const char* a,const std::string& b){return std::string_view(a+41)<b;});
    return it!=std::end(entries)&&key==*it+41?*it:nullptr;
}
/**
 * Where a listed file is.
 *
 * The letter of the entry says it: `D` the 4.71 data, `U` the update, `B` the 4.71 data if the file is there, else the
 * update, `A` a portrait that the 4.71 data keeps in a folder with a misspelled name.
 * @param entry  One of #entries.
 * @return The path. It is not checked whether the file exists, except for `B`.
 */
fs::path place(const char* entry){
    const auto data=dataPath();
    const char* name=entry+41;
    switch(*entry){
    case 'D':return data/name;
    case 'A':return data/"2d_boost"/"avater"/fs::path(name).filename();
    case 'B':if(fs::is_regular_file(data/name))return data/name;
        [[fallthrough]];
    default:return updatePath()/name;
    }
}
/**
 * Compares a file with its known SHA-1. The hash only tells versions of the files apart, it is no protection.
 * @param bytes     Contents of the file. They are not changed.
 * @param expected  40 hexadecimal digits in lower case.
 * @return Whether they fit. Throws if the hash cannot be calculated.
 */
bool matches(Bytes& bytes,std::string_view expected){
    UCHAR digest[20]{};
    if(BCryptHash(BCRYPT_SHA1_ALG_HANDLE,nullptr,0,bytes.data(),ULONG(bytes.size()),digest,20)<0)
        throw std::runtime_error("Cannot verify game data");
    constexpr char hex[]="0123456789abcdef";
    for(int i=0;i<20;++i)
        if(hex[digest[i]>>4]!=expected[i*2]||hex[digest[i]&15]!=expected[1+i*2])return false;
    return true;
}
}
fs::path dataPath(){
    static const fs::path root=variable(L"GC471_GAME_DIR")/"data";
    return root;
}
const fs::path& updatePath(){
    static const fs::path root=variable(L"GC474_DIFF_DIR");
    return root;
}
File findInstalled(const fs::path& name){
    auto path=dataPath()/name;
    return fs::is_regular_file(path)?File{std::move(path),{}}:File{};
}
File findListed(const fs::path& name){
    if(updatePath().empty())return {};
    const char* entry=lookup(name);
    if(!entry)return {};
    auto path=place(entry);
    return fs::is_regular_file(path)?File{std::move(path),std::string_view(entry+1,40)}:File{};
}
Bytes read(const File& file,size_t limit){
    std::ifstream in(file.path,std::ios::binary|std::ios::ate);
    const auto size=std::streamoff(in.tellg());
    if(size<=0||std::uint64_t(size)>limit)throw std::runtime_error("missing, empty or too large");
    Bytes bytes(static_cast<size_t>(size));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),size))throw std::runtime_error("cannot be read to its end");
    if(!file.sha1.empty()&&!matches(bytes,file.sha1))throw std::runtime_error("not the expected version");
    return bytes;
}
}
