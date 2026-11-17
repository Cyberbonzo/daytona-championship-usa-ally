/* Own stereo output queue for the original six-channel PCM renderer.
 * The game's decoder and sound assets remain in the user-supplied executable.
 */
#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
enum { FRAMES=512, QUEUES=6 };
__declspec(dllexport) volatile DWORD ally_audio_ready=0;
__declspec(dllexport) volatile DWORD ally_audio_blocks=0;
__declspec(dllexport) volatile DWORD ally_audio_empty=0;
__declspec(dllexport) volatile DWORD ally_audio_errors=0;
typedef int (__cdecl *Renderer)(void*,int,float**,int);
typedef DWORD (WINAPI *OriginalThread)(void*);
static OriginalThread original_thread;
typedef struct { WAVEHDR headers[QUEUES]; short pcm[QUEUES][FRAMES*2]; } Queue;
static short pcm16(float sample){
    if(!isfinite(sample))return 0;
    if(sample>1.0f)sample=1.0f;
    if(sample< -1.0f)sample=-1.0f;
    return (short)(sample*32767.0f);
}
static DWORD WINAPI stereo_thread(void *object){
    BYTE *self=object;
    HWAVEOUT output=NULL;
    HANDLE event=CreateEventW(NULL,FALSE,FALSE,NULL);
    WAVEFORMATEX format={WAVE_FORMAT_PCM,2,48000,192000,4,16,0};
    Queue *queue=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Queue));
    if(!event||!queue||waveOutOpen(&output,WAVE_MAPPER,&format,(DWORD_PTR)event,0,CALLBACK_EVENT)!=MMSYSERR_NOERROR){
        ally_audio_errors++;
        if(event)CloseHandle(event);
        if(queue)HeapFree(GetProcessHeap(),0,queue);
        return original_thread(object);
    }
    int prepared=0;
    for(int n=0;n<QUEUES;n++){
        queue->headers[n].lpData=(LPSTR)queue->pcm[n];
        queue->headers[n].dwBufferLength=sizeof(queue->pcm[n]);
        if(waveOutPrepareHeader(output,&queue->headers[n],sizeof(WAVEHDR))!=MMSYSERR_NOERROR)break;
        prepared++;
    }
    ally_audio_ready=prepared==QUEUES?2:3;
    CRITICAL_SECTION *guard=(void*)(self+0x20020);
    while(prepared==QUEUES && !*(volatile DWORD*)(self+0x20044)){
        int submitted=0;
        for(int n=0;n<QUEUES;n++){
            WAVEHDR *header=&queue->headers[n];
            if(header->dwFlags&WHDR_INQUEUE)continue;
            memset(queue->pcm[n],0,sizeof(queue->pcm[n]));
            EnterCriticalSection(guard);
            Renderer render=*(Renderer*)(self+8);
            if(render && *(DWORD*)(self+4)==1){
                float *channels[6];
                for(int ch=0;ch<6;ch++){
                    channels[ch]=(float*)(self+0x20+ch*0x4000);
                    memset(channels[ch],0,FRAMES*sizeof(float));
                }
                int count=render(*(void**)(self+12),6,channels,FRAMES);
                if(count<0)count=0;
                if(count>FRAMES)count=FRAMES;
                if(!count)ally_audio_empty++;
                /* Renderer order: FL, FR, rear L, rear R, center, LFE.
                 * Headroom before combining the cabinet's six loudspeakers. */
                for(int f=0;f<count;f++){
                    float common=.70710678f*channels[4][f]+.25f*channels[5][f];
                    queue->pcm[n][f*2]=pcm16(.35f*(channels[0][f]+.70710678f*channels[2][f]+common));
                    queue->pcm[n][f*2+1]=pcm16(.35f*(channels[1][f]+.70710678f*channels[3][f]+common));
                }
            }
            LeaveCriticalSection(guard);
            if(waveOutWrite(output,header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){ally_audio_errors++;break;}
            ally_audio_blocks++;submitted++;
        }
        if(!submitted)WaitForSingleObject(event,20);
    }
    waveOutReset(output);
    for(int n=0;n<prepared;n++)waveOutUnprepareHeader(output,&queue->headers[n],sizeof(WAVEHDR));
    waveOutClose(output);CloseHandle(event);HeapFree(GetProcessHeap(),0,queue);
    ally_audio_ready=0;
    return 0;
}
int install_audio(void){
    BYTE *site=(BYTE*)GetModuleHandleW(NULL)+0x199870;
    const BYTE expected[6]={0x55,0x8b,0xec,0x83,0xec,0x48};
    if(memcmp(site,expected,sizeof(expected)))return 0;
    BYTE *bridge=VirtualAlloc(NULL,16,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
    if(!bridge)return 0;
    memcpy(bridge,site,6);bridge[6]=0xe9;
    *(int32_t*)(bridge+7)=(int32_t)((intptr_t)(site+6)-(intptr_t)(bridge+11));
    original_thread=(OriginalThread)bridge;
    DWORD old;
    if(!VirtualProtect(site,6,PAGE_EXECUTE_READWRITE,&old)){VirtualFree(bridge,0,MEM_RELEASE);return 0;}
    site[0]=0xe9;*(int32_t*)(site+1)=(int32_t)((intptr_t)stereo_thread-(intptr_t)(site+5));site[5]=0x90;
    FlushInstructionCache(GetCurrentProcess(),site,6);VirtualProtect(site,6,old,&old);
    ally_audio_ready=1;return 1;
}
