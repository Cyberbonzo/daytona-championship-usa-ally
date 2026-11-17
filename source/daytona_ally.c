/* Own pause clock bridge. External cabinet compatibility is loaded separately. */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
int install_audio(void);
__declspec(dllexport) volatile ULONGLONG ally_pause_qpc=0;
__declspec(dllexport) volatile ULONGLONG ally_pause_frequency=0;
__declspec(dllexport) volatile DWORD ally_pause_ms=0;
__declspec(dllexport) volatile DWORD ally_pause_ready=0;
static BOOL WINAPI clock_qpc(LARGE_INTEGER *value){
    BOOL ok=QueryPerformanceCounter(value);
    if(ok)value->QuadPart-=(LONGLONG)ally_pause_qpc;
    return ok;
}
static DWORD WINAPI clock_tick(void){return GetTickCount()-ally_pause_ms;}
static DWORD WINAPI clock_time(void){return timeGetTime()-ally_pause_ms;}
static int hook(const char *name,void *target){
    BYTE *base=(BYTE*)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos=(IMAGE_DOS_HEADER*)base;
    IMAGE_NT_HEADERS *nt=(IMAGE_NT_HEADERS*)(base+dos->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *desc=(void*)(base+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for(;desc->Name;desc++){
        if(!desc->OriginalFirstThunk)continue;
        IMAGE_THUNK_DATA *names=(void*)(base+desc->OriginalFirstThunk);
        IMAGE_THUNK_DATA *slots=(void*)(base+desc->FirstThunk);
        for(;names->u1.AddressOfData;names++,slots++){
            if(IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))continue;
            IMAGE_IMPORT_BY_NAME *entry=(void*)(base+names->u1.AddressOfData);
            if(strcmp((char*)entry->Name,name))continue;
            DWORD old;
            if(!VirtualProtect(&slots->u1.Function,sizeof(ULONG_PTR),PAGE_READWRITE,&old))return 0;
            slots->u1.Function=(ULONG_PTR)target;
            VirtualProtect(&slots->u1.Function,sizeof(ULONG_PTR),old,&old);
            return 1;
        }
    }
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID reserved){
    (void)reserved;
    if(reason==DLL_PROCESS_ATTACH){
        char dependency[2048];
        DisableThreadLibraryCalls(module);
        DWORD count=GetEnvironmentVariableA("ALLY_CABINET_DLL",dependency,sizeof(dependency));
        if(!count||count>=sizeof(dependency)||!LoadLibraryA(dependency))return FALSE;
        LARGE_INTEGER frequency;
        if(!QueryPerformanceFrequency(&frequency))return FALSE;
        ally_pause_frequency=frequency.QuadPart;
        ally_pause_ready=hook("QueryPerformanceCounter",clock_qpc)
            +hook("GetTickCount",clock_tick)+hook("timeGetTime",clock_time);
        if(!install_audio())return FALSE;
    }
    return TRUE;
}
