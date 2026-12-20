// Native (x86-64) test of the platform-independent logic: ini parse/write and aim_core, using fake memory.
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include "focus_plugin.c"
uint32_t host_counter(void) { static uint32_t t; return t; }
static uint32_t g_t; uint32_t host_now_set(uint32_t v){ return g_t=v; }
// ---- stubs for imports
Hook forge_hook_create(void*a,void*b,void**c){(void)a;(void)b;(void)c;Hook h={{0}};return h;}
void *forge_hook_getContext(void){return 0;}
uint32_t forge_mem_getMainTextAddr(void){return 0;}
void forge_log(int l,const char*f,...){(void)l;(void)f;}
static char files[4][600]; static int fcount; static char fpaths[4][96]; static int mounted;
static const char *mp="save";
bool forge_fs_mountSaveData(void){mounted=1;return 1;} void forge_fs_unmountSaveData(void){mounted=0;}
const char *forge_fs_getSaveDataMountPoint(void){return mp;}
static int find_f(const char*p){for(int i=0;i<fcount;i++) if(!strcmp(fpaths[i],p)) return i; return -1;}
bool forge_fs_openFile(const char*p,uint32_t m,uint32_t*h){(void)m;int i=find_f(p); if(i<0)return 0; *h=i+1; return 1;}
bool forge_fs_getFileSize(uint32_t h,int64_t*s){*s=(int64_t)strlen(files[h-1]);return 1;}
bool forge_fs_readFile(uint32_t h,int64_t o,void*b,uint32_t n){memcpy(b,files[h-1]+o,n);return 1;}
void forge_fs_closeFile(uint32_t h){(void)h;}
uint32_t _ZN2nn2fs10DeleteFileEPKc(const char*p){int i=find_f(p); if(i>=0){files[i][0]=0; fpaths[i][0]='?';} return 0;}
static int cur;
uint32_t _ZN2nn2fs10CreateFileEPKcx(const char*p,int64_t s){(void)s;cur=fcount++; strcpy(fpaths[cur],p); files[cur][0]=0; return 0;}
uint32_t _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(uint32_t*h,const char*p,int m){(void)m;*h=(uint32_t)find_f(p)+1;return 0;}
uint32_t _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE(uint32_t h,int64_t o,const void*b,uint32_t n,const uint32_t*opt){(void)opt;memcpy(files[h-1]+o,b,n);files[h-1][o+n]=0;return 0;}
uint32_t _ZN2nn2fs9FlushFileENS0_10FileHandleE(uint32_t h){(void)h;return 0;}
void _ZN2nn2fs9CloseFileENS0_10FileHandleE(uint32_t h){(void)h;}
uint32_t _ZN2nn2fs14CommitSaveDataEPKc(const char*m){(void)m;return 0;}
void *igGetIO_Nil(void){return 0;} void *igGetForegroundDrawList_Nil(void){return 0;}
void ImDrawList_AddRectFilled(void*l,ImVec2 a,ImVec2 b,uint32_t c,float r,int f){(void)l;(void)a;(void)b;(void)c;(void)r;(void)f;}

static int fails;
#define CHECK(c,m) do{ if(c) printf("PASS %s\n",m); else {printf("FAIL %s\n",m); fails++;} }while(0)
int main(void){
    // ---- ini
    ini_load();
    int i=find_f("save:/focus_mode_merged.ini");
    CHECK(i>=0 && strstr(files[i],"Enabled = true\n") && strstr(files[i],"DurationMs = 1000\n"),"creates default ini");
    strcpy(files[i],"; x\nEnabled = false\r\nDurationMs=2500\n"); ini_load();
    CHECK(S.off==1 && S.ms==2500 && S.ticks==2500u*19200u,"parse false/2500");
    strcpy(files[i],"enabled=On\ndurationms=50"); ini_load();
    CHECK(S.off==0 && S.ms==100,"parse On / clamp low");
    S.off=1; S.ms=7; ini_save(); i=find_f("save:/focus_mode_merged.ini"); CHECK(i>=0 && strstr(files[i],"Enabled = false\n") && strstr(files[i],"DurationMs = 7\n"),"save");
    S.off=0; S.ms=1000; S.ticks=1000u*19200u;
    // ---- aim_core on fake memory (MAP_32BIT so 32-bit guest addresses work)
    uint8_t *mem=mmap(0,0x400000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0);
    if(mem==MAP_FAILED){puts("mmap failed");return 1;}
    uint32_t base=(uint32_t)(uintptr_t)mem; (void)base;
    G.base=(uint32_t)(uintptr_t)mem & ~0xFFFu; // singleton offset is far outside; keep it zero by using separate memory
    // choose base so base+OFF_SINGLETON etc. fall in readable zero memory: allocate a big region instead
    munmap(mem,0x400000);
    size_t sz=0x2200000+0x10000; // covers OFF_PADCTX (0x2126888)
    uint8_t *big=mmap(0,sz+0x10000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0);
    if(big==MAP_FAILED){puts("mmap2 failed");return 1;}
    uint32_t gb=(uint32_t)(uintptr_t)big; G.base=gb;
    // pad context block + a player object
    uint32_t pc=gb+0x100000; ST32(gb+OFF_PADCTX,pc);
    ST32(pc+0x6000+2912,0);               // slot 0
    uint32_t pl=gb+0x200000;
    *(volatile uint32_t*)P(pl+0x1000+972)=1;           // local flag
    *(volatile int16_t*)P(pl+PL_HP)=100;
    *(volatile uint8_t*)P(pl+PL_INDEX)=0;
    *(volatile float*)P(pl+PL_SPEED)=2.0f;
    *(volatile uint16_t*)P(pl+PL_FACING)=0;
    G.cur36=pl; G.idx40=0; G.cam48=0x4000;                    // camera 90 degrees away
    *(volatile uint32_t*)P(pc+464)=PAD_HOLD_BIT;               // hold mode
    uint32_t out=0, r=aim_core(pl,&out);
    CHECK(r==1,"aim_core active in hold mode");
    CHECK(out==(uint32_t)(2*1456.3555908203125f),"first turn step limited to 2*1456 units");
    CHECK(S.state==2,"state=hold");
    *(volatile uint32_t*)P(pc+464)=0; G.frame44++; r=aim_core(pl,&out);
    CHECK(r==0,"aim_core inactive with no button");
    // timed mode
    S.prev=0; *(volatile uint32_t*)P(pc+464)=PAD_TIMED_BIT; G.frame44++; r=aim_core(pl,&out);
    CHECK(r==1 && S.state==1,"timed mode starts on L press");
    printf(fails?"SOME FAILED\n":"ALL OK\n"); return fails!=0;
}
