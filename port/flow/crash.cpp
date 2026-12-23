/**
 * @file
 * Writes where the program crashed into the log.
 */
#include "flow.hpp"
#include <dbghelp.h>

namespace flow {
namespace {
/**
 * Called by Windows for an exception that nobody handles. Logs its kind and place, and up to 24 calls that led there.
 *
 * The part "reading" or "writing" and its address only mean something for exception `c0000005`.
 * @param e  The exception and the state of the processor.
 * @return Has Windows end the program without a message.
 */
LONG WINAPI crashed(EXCEPTION_POINTERS* e){
    const HANDLE process=GetCurrentProcess();
    note("Stopped: exception %08x at %p, %s %p",unsigned(e->ExceptionRecord->ExceptionCode),e->ExceptionRecord->ExceptionAddress,
         e->ExceptionRecord->ExceptionInformation[0]?"writing":"reading",reinterpret_cast<void*>(e->ExceptionRecord->ExceptionInformation[1]));
    SymSetOptions(SYMOPT_LOAD_LINES|SYMOPT_UNDNAME);
    SymInitialize(process,nullptr,TRUE);
    CONTEXT c=*e->ContextRecord;
    STACKFRAME64 f{};
    f.AddrPC={c.Eip,0,AddrModeFlat};f.AddrFrame={c.Ebp,0,AddrModeFlat};f.AddrStack={c.Esp,0,AddrModeFlat};
    for(int i=0;i<24&&StackWalk64(IMAGE_FILE_MACHINE_I386,process,GetCurrentThread(),&f,&c,nullptr,SymFunctionTableAccess64,SymGetModuleBase64,nullptr);++i){
        alignas(SYMBOL_INFO) char room[sizeof(SYMBOL_INFO)+256]{};
        auto* s=reinterpret_cast<SYMBOL_INFO*>(room);
        s->SizeOfStruct=sizeof(SYMBOL_INFO);s->MaxNameLen=255;
        DWORD64 off=0;DWORD column=0;
        IMAGEHLP_LINE64 line{sizeof line};
        const bool named=SymFromAddr(process,f.AddrPC.Offset,&off,s),placed=SymGetLineFromAddr64(process,f.AddrPC.Offset,&column,&line);
        const char* file=placed?strrchr(line.FileName,'\\'):nullptr;
        note("  %08x %s+%x %s:%d",unsigned(f.AddrPC.Offset),named?s->Name:"?",unsigned(off),file?file+1:"",placed?int(line.LineNumber):0);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
}

void watchCrashes(){SetUnhandledExceptionFilter(crashed);}
}
