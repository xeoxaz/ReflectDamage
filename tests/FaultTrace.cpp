#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <DbgHelp.h>
#include <fstream>
#include <iomanip>
#include <filesystem>

namespace {
std::filesystem::path faultRoot;
LONG WINAPI Trace(EXCEPTION_POINTERS* e){
 if(e->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION)return EXCEPTION_CONTINUE_SEARCH;
 std::ofstream out(faultRoot / "fault.txt",std::ios::app);
 auto* c=e->ContextRecord;
 out<<std::hex<<"pid="<<GetCurrentProcessId()<<" RIP="<<c->Rip<<" RAX="<<c->Rax<<" RBX="<<c->Rbx<<" RCX="<<c->Rcx<<" RDX="<<c->Rdx<<" RDI="<<c->Rdi<<" RSI="<<c->Rsi<<"\n";
 void* stack[40]{};auto n=CaptureStackBackTrace(0,40,stack,nullptr);for(unsigned i=0;i<n;++i)out<<stack[i]<<' ';out<<'\n';out.flush();
 static bool dumped=false;if(!dumped){dumped=true;auto h=CreateFileW((faultRoot / "fault.dmp").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(h!=INVALID_HANDLE_VALUE){MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(),e,FALSE};MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),h,MiniDumpNormal,&info,nullptr,nullptr);CloseHandle(h);}}
 return EXCEPTION_CONTINUE_SEARCH;
}
}
void InstallFaultTrace(){std::error_code ec;faultRoot=std::filesystem::temp_directory_path()/"Fallout4-ReflectDamage-Tests";std::filesystem::create_directories(faultRoot,ec);AddVectoredExceptionHandler(0,Trace);}
