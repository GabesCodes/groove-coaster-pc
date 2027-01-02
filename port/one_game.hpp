/**
 * @file
 * One game for a profile: two of them would write over each other's scores. The running game holds a mutex with the folder in its name, and Play.exe looks for
 * it. The program itself says nothing about that, because the song editor runs hidden copies of it with profiles of their own.
 */
#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
/**
 * The name of the mutex for a folder.
 * @param dir the folder of the profile
 * @return the same name for every way to write the folder
 */
inline std::wstring profileMark(const std::filesystem::path& dir){
    std::error_code e;
    auto place=std::filesystem::weakly_canonical(dir,e).wstring();
    if(e||place.empty())place=dir.wstring();
    while(place.size()>3&&(place.back()==L'\\'||place.back()==L'/'))place.pop_back();
    CharLowerBuffW(place.data(),DWORD(place.size()));
    unsigned long long sum=14695981039346656037ull;
    for(const wchar_t c:place)sum=(sum^c)*1099511628211ull;
    return L"Local\\GC4MAX-Profile-"+std::to_wstring(sum);
}
/**
 * Looks for a running game.
 * @param dir the folder of the profile
 * @return whether a game with this folder runs
 */
inline bool profileInUse(const std::filesystem::path& dir){
    const HANDLE h=OpenMutexW(SYNCHRONIZE,FALSE,profileMark(dir).c_str());
    if(h)CloseHandle(h);
    return h!=nullptr;
}
