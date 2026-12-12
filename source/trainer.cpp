#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cstddef>
#include <algorithm>
#include <memory>
#include <limits>
#include <cmath>
#include <thread>
#include <deque>

extern "C" void CustomsHookBegin();
extern "C" void CustomsHookEnd();
constexpr DWORD kStamp=0x6B05A574, kImageSize=0xAE9000;
constexpr uintptr_t kTick=0x19E190, kSpawn=0x864B80;
constexpr uintptr_t kResearchNotify=0x4F0310, kResearchRefresh=0x315120, kResearchUiRefresh=0x53860;
constexpr unsigned char kPrologue[]={0x48,0x8b,0xc4,0x48,0x89,0x58,0x18,0x56,0x48,0x81,0xec,0x90,0,0,0};
constexpr unsigned char kSpawnPrologue[]={0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0xd0,0,0,0};
constexpr char kHash[]="3eb4649c01c6a4e01f86ace3bd8135d6359ec3774cf93e17ab69c0f1b65e6d28";
struct House { uint64_t address; uint32_t epoch[3],pad; };
struct PriceSnapshot {
    uint64_t address;
    char name[32];
    float original[2],applied[2];
    uint32_t valid[2];
};
struct State {
    uint64_t spawn,trampoline;
    uint32_t request[3],lock,houses,created[3],batches,educationErrors;
    uint32_t moneyRequest[2],moneyDone[2],moneyCredits[2],moneyErrors[2];
    double moneyStep,cash[2];
    uint32_t researchRequest,researchDone,researchCompleted,researchErrors;
    uint64_t researchNotify,researchRefresh,researchUiRefresh;
    uint32_t exportEnabled,exportApplied,resourcesTouched,priceErrors;
    uint32_t researchLast,reserved;
    uint64_t gameAddress,resourceVectorSeen;
    House entries[1024];
    PriceSnapshot prices[1024];
    uint32_t persistentEnabled,persistentRefills[2],persistentErrors;
    uint32_t dateRequest,dateDone;
    int32_t dateDirection;
    uint32_t dateErrors,dateDay,dateYear,dateChanges,dateReserved;
};
static_assert(offsetof(State,dateRequest)==0x160D0 && offsetof(State,dateDirection)==0x160D8 && offsetof(State,dateDay)==0x160E0 && offsetof(State,dateChanges)==0x160E8);
static_assert(offsetof(State,persistentEnabled)==0x160C0 && offsetof(State,persistentRefills)==0x160C4 && offsetof(State,persistentErrors)==0x160CC);
static_assert(offsetof(State,entries)==192 && offsetof(State,batches)==48 && sizeof(House)==24);
static_assert(offsetof(State,lock)==28 && offsetof(State,created)==36 && offsetof(State,educationErrors)==52);
static_assert(offsetof(State,moneyRequest)==56 && offsetof(State,moneyDone)==64 && offsetof(State,moneyCredits)==72);
static_assert(offsetof(State,moneyErrors)==80 && offsetof(State,moneyStep)==88 && offsetof(State,cash)==96);
static_assert(offsetof(State,researchRequest)==112 && offsetof(State,researchNotify)==128 && offsetof(State,researchUiRefresh)==144);
static_assert(offsetof(State,exportEnabled)==152 && offsetof(State,researchLast)==168 && offsetof(State,gameAddress)==176);
static_assert(offsetof(State,prices)==0x60C0 && sizeof(PriceSnapshot)==64 && offsetof(PriceSnapshot,original)==40 && offsetof(PriceSnapshot,valid)==56);
static HANDLE process=nullptr;
static DWORD gamePid=0;
static uintptr_t tickAddress=0,remoteCode=0,remoteState=0;
static uint32_t requestEpoch[3]{};
static uint32_t moneyEpoch[2]{};
static uint32_t researchEpoch=0;
static HWND mainWindow=nullptr,statusLabel=nullptr,countsLabel=nullptr;
static bool f8WasDown=false,disabled=false;
static bool f7WasDown=false;
static bool f6WasDown=false,exportWanted=false;
static bool persistentWanted=false;
static bool f10WasDown=false;
static std::deque<int32_t> monthQueue;
static std::wstring errorText;
static std::wstring folder;

static void Log(const std::string& text) {
    SYSTEMTIME t; GetLocalTime(&t);
    std::ofstream f(folder+L"\\CustomsTrainer.log",std::ios::app);
    char b[64]; sprintf_s(b,"%04u-%02u-%02u %02u:%02u:%02u ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    f << b << text << "\n";
}
static void Require(bool condition,const char* text) { if(!condition) throw std::runtime_error(text); }
static bool Read(uintptr_t p,void* dst,size_t n) {
    SIZE_T got=0; return ReadProcessMemory(process,(void*)p,dst,n,&got) && got==n;
}
static bool Write(uintptr_t p,const void* src,size_t n) {
    SIZE_T done=0; return WriteProcessMemory(process,(void*)p,src,n,&done) && done==n;
}
static std::string FileHash(const std::wstring& path) {
    std::ifstream f(path,std::ios::binary); Require((bool)f,"Cannot read the game executable.");
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});
    unsigned char digest[32];
    Require(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,data.data(),(ULONG)data.size(),digest,32)>=0,"Cannot verify game fingerprint.");
    std::string result; char b[3]; for(auto c:digest){sprintf_s(b,"%02x",c);result+=b;} return result;
}
struct FrozenThreads {
    std::vector<HANDLE> handles;
    bool ok=true;
    FrozenThreads(DWORD pid,uintptr_t entry) {
        HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
        if(snap==INVALID_HANDLE_VALUE){ok=false;return;}
        THREADENTRY32 e{};e.dwSize=sizeof(e);
        if(Thread32First(snap,&e))do{
            if(e.th32OwnerProcessID!=pid || e.th32ThreadID==GetCurrentThreadId())continue;
            HANDLE h=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION,FALSE,e.th32ThreadID);
            if(!h){ok=false;break;}
            if(SuspendThread(h)==DWORD(-1)){CloseHandle(h);ok=false;break;}
            handles.push_back(h);
            CONTEXT c{};c.ContextFlags=CONTEXT_CONTROL;
            if(!GetThreadContext(h,&c) || (c.Rip>=entry && c.Rip<entry+sizeof(kPrologue))){ok=false;break;}
        }while(Thread32Next(snap,&e));
        CloseHandle(snap);
    }
    ~FrozenThreads(){for(auto it=handles.rbegin();it!=handles.rend();++it){ResumeThread(*it);CloseHandle(*it);}}
};
static std::vector<unsigned char> Jump(uintptr_t target,size_t len) {
    std::vector<unsigned char> b(len,0x90); b[0]=0xff;b[1]=0x25;
    std::fill(b.begin()+2,b.begin()+6,(unsigned char)0);memcpy(b.data()+6,&target,8);return b;
}
static bool PatchEntry(const void* bytes) {
    DWORD old=0,unused=0;
    if(!VirtualProtectEx(process,(void*)tickAddress,sizeof(kPrologue),PAGE_EXECUTE_READWRITE,&old))return false;
    bool ok=Write(tickAddress,bytes,sizeof(kPrologue));
    FlushInstructionCache(process,(void*)tickAddress,sizeof(kPrologue));
    VirtualProtectEx(process,(void*)tickAddress,sizeof(kPrologue),old,&unused);
    return ok;
}
static void AllocateHook(uintptr_t spawnAddress,uintptr_t notify,uintptr_t refresh,uintptr_t uiRefresh) {
    auto begin=(const unsigned char*)&CustomsHookBegin;
    size_t size=(const unsigned char*)&CustomsHookEnd-begin;
    Require(size>40 && size<8192,"Invalid trainer hook size.");
    std::vector<unsigned char> code(begin,begin+size);
    remoteState=(uintptr_t)VirtualAllocEx(process,nullptr,sizeof(State),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    remoteCode=(uintptr_t)VirtualAllocEx(process,nullptr,16384,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    Require(remoteState && remoteCode,"Could not allocate trainer memory.");
    uint64_t marker=0x1122334455667788ULL;int replacements=0;
    for(size_t i=0;i+8<=code.size();i++) if(!memcmp(code.data()+i,&marker,8)){memcpy(code.data()+i,&remoteState,8);replacements++;}
    Require(replacements==1,"Invalid trainer state marker.");
    uintptr_t trampoline=remoteCode+8192;
    State state{};state.spawn=spawnAddress;state.trampoline=trampoline;state.moneyStep=1000000.0;
    state.researchNotify=notify;state.researchRefresh=refresh;state.researchUiRefresh=uiRefresh;
    state.exportEnabled=exportWanted?1u:0u;
    state.persistentEnabled=persistentWanted?1u:0u;
    std::vector<unsigned char> original(std::begin(kPrologue),std::end(kPrologue));
    auto jumpBack=Jump(tickAddress+sizeof(kPrologue),14);original.insert(original.end(),jumpBack.begin(),jumpBack.end());
    Require(Write(remoteState,&state,sizeof(state)) && Write(remoteCode,code.data(),code.size()) && Write(trampoline,original.data(),original.size()),"Could not prepare trainer memory.");
    DWORD old=0;Require(VirtualProtectEx(process,(void*)remoteCode,16384,PAGE_EXECUTE_READ,&old)!=FALSE,"Could not enable trainer code.");
    FlushInstructionCache(process,(void*)remoteCode,16384);
}
static void FreeUninstalled() {
    if(remoteCode)VirtualFreeEx(process,(void*)remoteCode,0,MEM_RELEASE);
    if(remoteState)VirtualFreeEx(process,(void*)remoteState,0,MEM_RELEASE);
    remoteCode=remoteState=0;
}
static void CloseConnection() {
    if(process)CloseHandle(process);
    process=nullptr;gamePid=0;tickAddress=remoteCode=remoteState=0;
    std::fill(std::begin(requestEpoch),std::end(requestEpoch),0u);
    std::fill(std::begin(moneyEpoch),std::end(moneyEpoch),0u);
    researchEpoch=0;
    monthQueue.clear();
}
// Called with game threads frozen, or synchronously in the native self-test.
// Only restore matching live records whose quotes still equal our last write.
static bool RestoreExports(const State& state) {
    if(!state.gameAddress)return true;
    uintptr_t range[2]{};
    if(!Read(state.gameAddress+0xC350,range,sizeof(range)))return false;
    if(!range[0] && !range[1])return true;
    if(!range[0] || range[1]<range[0] || (range[1]-range[0])%0x380 || (range[1]-range[0])/0x380>1024)return false;
    for(size_t i=0;i<(range[1]-range[0])/0x380;i++){
        unsigned char record[0x68];uintptr_t address=range[0]+i*0x380;
        if(!Read(address,record,sizeof(record)))return false;
        const auto& snapshot=state.prices[i];
        if(memcmp(record,snapshot.name,32))continue;
        for(int currency=0;currency<2;currency++){
            if(snapshot.valid[currency]!=1 || memcmp(record+0x60+currency*4,&snapshot.applied[currency],4))continue;
            if(!Write(address+0x60+currency*4,&snapshot.original[currency],4))return false;
        }
    }
    return true;
}
static void Detach() {
    if(!process)return;
    if(WaitForSingleObject(process,0)!=WAIT_OBJECT_0){
        // Disable pending batches first. Retain remote memory until the game exits:
        // a game thread could be inside SpawnCitizen with a return address in it.
        uint32_t zero[3]{}; Write(remoteState+offsetof(State,request),zero,sizeof(zero));
        Write(remoteState+offsetof(State,moneyRequest),zero,2*sizeof(uint32_t));
        Write(remoteState+offsetof(State,researchRequest),zero,sizeof(uint32_t));
        Write(remoteState+offsetof(State,exportEnabled),zero,sizeof(uint32_t));
        Write(remoteState+offsetof(State,persistentEnabled),zero,sizeof(uint32_t));
        uint32_t done=0;if(Read(remoteState+offsetof(State,dateDone),&done,4))Write(remoteState+offsetof(State,dateRequest),&done,4);
        bool restored=false;
        for(int i=0;i<20 && !restored;i++){
            {FrozenThreads frozen(gamePid,tickAddress);
             if(frozen.ok){unsigned char live[15];auto patch=Jump(remoteCode,15);State liveState{};
                if(Read(remoteState,&liveState,sizeof(liveState)) && !liveState.lock && RestoreExports(liveState) && Read(tickAddress,live,15) && !memcmp(live,patch.data(),15))restored=PatchEntry(kPrologue);
             }}
            if(!restored)Sleep(10);
        }
        Log(restored?"Detached; export quotes and original customs tick restored. Runtime allocation retained until game exit.":"Pending actions disabled. Busy/changed entry retained to allow price restoration on the next game update.");
    }
    CloseConnection();
}
static bool Attach(DWORD pid) {
    HANDLE p=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_OPERATION|PROCESS_VM_READ|PROCESS_VM_WRITE|SYNCHRONIZE,FALSE,pid);
    if(!p){errorText=L"Cannot attach. Run the game and trainer under the same Windows user.";return false;}
    process=p;gamePid=pid;
    bool installed=false;
    try{
        wchar_t path[32768];DWORD length=32768;
        Require(QueryFullProcessImageNameW(p,0,path,&length)!=FALSE,"Cannot locate the running game.");
        Require(FileHash(path)==kHash,"Unsupported game build. This trainer supports Steam 1.2.0.9 (build 26953348). No changes made.");
        HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
        Require(snap!=INVALID_HANDLE_VALUE,"Cannot inspect game modules.");
        MODULEENTRY32W me{};me.dwSize=sizeof(me);BOOL found=Module32FirstW(snap,&me);CloseHandle(snap);
        Require(found!=FALSE,"Cannot find the game image.");uintptr_t base=(uintptr_t)me.modBaseAddr;
        IMAGE_DOS_HEADER dos{};Require(Read(base,&dos,sizeof(dos)) && dos.e_magic==IMAGE_DOS_SIGNATURE,"Invalid game image.");
        IMAGE_NT_HEADERS64 nt{};Require(Read(base+dos.e_lfanew,&nt,sizeof(nt)) && nt.Signature==IMAGE_NT_SIGNATURE && nt.FileHeader.TimeDateStamp==kStamp && nt.OptionalHeader.SizeOfImage==kImageSize,"Game image does not match supported build.");
        tickAddress=base+kTick;
        unsigned char current[sizeof(kSpawnPrologue)];
        Require(Read(base+kSpawn,current,sizeof(current)) && !memcmp(current,kSpawnPrologue,sizeof(current)),"Worker creation code was changed by another mod. No changes made.");
        Require(Read(tickAddress,current,sizeof(kPrologue)) && !memcmp(current,kPrologue,sizeof(kPrologue)),"Customs update code was changed by another mod. No changes made.");
        const unsigned char notifyStart[]={0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x48};
        const unsigned char refreshStart[]={0x40,0x57,0x48,0x83,0xec,0x60,0x48,0x8d};
        Require(Read(base+kResearchNotify,current,8) && !memcmp(current,notifyStart,8),"Research notification code was changed by another mod.");
        Require(Read(base+kResearchRefresh,current,8) && !memcmp(current,refreshStart,8),"Research refresh code was changed by another mod.");
        const unsigned char uiStart[]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55};
        Require(Read(base+kResearchUiRefresh,current,8) && !memcmp(current,uiStart,8),"Research UI code was changed by another mod.");
        AllocateHook(base+kSpawn,base+kResearchNotify,base+kResearchRefresh,base+kResearchUiRefresh); auto patch=Jump(remoteCode,15);
        for(int attempt=0;attempt<20 && !installed;attempt++){
            {FrozenThreads frozen(pid,tickAddress);
             if(frozen.ok && Read(tickAddress,current,15) && !memcmp(current,kPrologue,15))installed=PatchEntry(patch.data());}
            if(!installed)Sleep(10);
        }
        Require(installed,"Game was busy or customs code changed. Try restarting the trainer.");
        Log("Attached v5 to verified Steam 1.2.0.9. F6 finishes active research; Ctrl+F6 toggles export quotes x5. Existing money and people keys retained.");
        errorText.clear();return true;
    }catch(const std::exception& e){
        Log(e.what());std::string s=e.what();errorText.assign(s.begin(),s.end());
        if(!installed)FreeUninstalled();CloseConnection();return false;
    }
}
static DWORD FindGame() {
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)return 0;
    PROCESSENTRY32W e{};e.dwSize=sizeof(e);DWORD pid=0;
    if(Process32FirstW(snap,&e))do{if(!_wcsicmp(e.szExeFile,L"SOVIET64.exe")){pid=e.th32ProcessID;break;}}while(Process32NextW(snap,&e));
    CloseHandle(snap);return pid;
}
static int PressType(bool down,bool foreground,bool ctrl,bool alt,bool shift) {
    bool fired=down && !f8WasDown && foreground && !(ctrl && alt) && !(shift && (ctrl || alt));
    f8WasDown=down;
    return fired?(shift?3:ctrl?1:alt?2:0):-1;
}
static int MoneyPressType(bool down,bool foreground,bool ctrl,bool alt,bool shift) {
    bool fired=down && !f7WasDown && foreground && !shift && !alt;
    f7WasDown=down;
    return fired?(ctrl?1:0):-1;
}
static int UtilityPressType(bool down,bool foreground,bool ctrl,bool alt,bool shift) {
    bool fired=down && !f6WasDown && foreground && !shift && !alt;f6WasDown=down;
    return fired?(ctrl?1:0):-1;
}
static void QueueResearch() {
    uint32_t houses=0;
    if(!process || !Read(remoteState+offsetof(State,houses),&houses,4) || !houses || researchEpoch>=0x7fffffff)return;
    uint32_t next=researchEpoch+1;
    if(Write(remoteState+offsetof(State,researchRequest),&next,4)){researchEpoch=next;Log("Queued finish of all currently active research projects.");}
}
static int MonthPressType(bool down,bool foreground,bool ctrl,bool alt,bool shift) {
    bool fired=down && !f10WasDown && foreground && !alt && !shift;f10WasDown=down;
    return fired?(ctrl?-1:1):0;
}
static void DispatchMonth(const State& s) {
    if(monthQueue.empty() || s.dateRequest!=s.dateDone || s.dateRequest==UINT32_MAX)return;
    int32_t direction=monthQueue.front();uint32_t next=s.dateRequest+1;
    if(Write(remoteState+offsetof(State,dateDirection),&direction,4) && Write(remoteState+offsetof(State,dateRequest),&next,4)){
        monthQueue.pop_front();Log(direction>0?"Queued calendar +1 month.":"Queued calendar -1 month.");
    }
}
static void SetExportWanted(bool enabled) {
    uint32_t desired=enabled?1u:0u;
    if(process && !Write(remoteState+offsetof(State,exportEnabled),&desired,4))return;
    exportWanted=enabled;
    if(mainWindow)SendDlgItemMessageW(mainWindow,4,BM_SETCHECK,enabled?BST_CHECKED:BST_UNCHECKED,0);
    Log(enabled?"Export prices x5 requested; import prices unchanged.":"Normal export prices requested.");
}
static void SetPersistentWanted(bool enabled) {
    uint32_t desired=enabled?1u:0u;
    if(process && !Write(remoteState+offsetof(State,persistentEnabled),&desired,4))return;
    persistentWanted=enabled;
    if(mainWindow)SendDlgItemMessageW(mainWindow,5,BM_SETCHECK,enabled?BST_CHECKED:BST_UNCHECKED,0);
    Log(enabled?"Worker refill ON: add 500 to each worker group below 100 at every customs house.":"Worker refill OFF.");
}
static void TickUI() {
    static DWORD lastAttempt=0,lastFailedPid=0;
    bool down=(GetAsyncKeyState(VK_F8)&0x8000)!=0;
    bool moneyDown=(GetAsyncKeyState(VK_F7)&0x8000)!=0;
    bool utilityDown=(GetAsyncKeyState(VK_F6)&0x8000)!=0;
    bool monthDown=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
    DWORD focused=0;GetWindowThreadProcessId(GetForegroundWindow(),&focused);
    bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
    bool alt=(GetAsyncKeyState(VK_MENU)&0x8000)!=0;
    bool shift=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
    int pressed=PressType(down,process && focused==gamePid,ctrl,alt,shift);
    int moneyPressed=MoneyPressType(moneyDown,process && focused==gamePid,ctrl,alt,shift);
    int utilityPressed=UtilityPressType(utilityDown,process && focused==gamePid,ctrl,alt,shift);
    int monthPressed=MonthPressType(monthDown,process && focused==gamePid,ctrl,alt,shift);
    if(process && WaitForSingleObject(process,0)==WAIT_OBJECT_0){Log("Game exited.");CloseConnection();lastFailedPid=0;}
    if(!process && !disabled && GetTickCount()-lastAttempt>=1500){
        lastAttempt=GetTickCount();DWORD pid=FindGame();
        if(pid && pid!=lastFailedPid && !Attach(pid))lastFailedPid=pid;
    }
    if(!process){SetWindowTextW(statusLabel,errorText.empty()?L"Waiting for SOVIET64.exe. Launch the game normally or use the button.":errorText.c_str());SetWindowTextW(countsLabel,L"Hotkeys work while the game is the active window.");return;}
    State s{};
    if(!Read(remoteState,&s,sizeof(s))){SetWindowTextW(statusLabel,L"Could not read trainer status. Close the trainer and restart the game.");return;}
    if(s.houses && utilityPressed==0)QueueResearch();
    if(s.houses && utilityPressed==1)SetExportWanted(!exportWanted);
    if(s.houses && monthPressed && monthQueue.size()<256)monthQueue.push_back(monthPressed);
    DispatchMonth(s);
    if(pressed==3)SetPersistentWanted(!persistentWanted);
    if(pressed>=0 && pressed<3 && s.houses>0 && requestEpoch[pressed]<0x7fffffff){
        uint32_t next=requestEpoch[pressed]+1;
        const char* names[]={"normal workers","university-educated workers","tourists"};
        if(Write(remoteState+offsetof(State,request)+pressed*4,&next,4)){
            requestEpoch[pressed]=next;
            Log(std::string("Queued ")+names[pressed]+" batch "+std::to_string(next)+" (+500 per customs house).");
        }
    }
    if(moneyPressed>=0 && s.houses>0 && moneyEpoch[moneyPressed]<0x7fffffff){
        uint32_t next=moneyEpoch[moneyPressed]+1;
        if(Write(remoteState+offsetof(State,moneyRequest)+moneyPressed*4,&next,4)){
            moneyEpoch[moneyPressed]=next;
            Log(std::string("Queued +1,000,000 ")+(moneyPressed?"USD":"RUB")+" credit "+std::to_string(next)+" (once for the republic).");
        }
    }
    uint32_t errors=s.educationErrors+s.moneyErrors[0]+s.moneyErrors[1]+s.researchErrors+s.priceErrors+s.persistentErrors+s.dateErrors;
    SetWindowTextW(statusLabel,errors?L"A data check failed. Close the trainer and check the game before adding more.":s.houses?L"Ready. Resume the game to apply actions. Calendar changes do not undo events.":L"Attached. Load your map and let it run briefly to find customs houses.");
    wchar_t b[1000];swprintf_s(b,L"Normal: %u   Educated: %u   Tourists: %u\r\nFunds: RUB %.2f   USD %.2f\r\nMillion credits: RUB %u   USD %u\r\nResearch finished: %u   Last press: %u projects\r\nExport prices: %s   Import prices: normal\r\nWorker refill: %s   Batches: normal %u / educated %u\r\nCalendar month changes: %u   Pending: %u\r\nCustoms houses: %u   Data errors: %u",s.created[0],s.created[1],s.created[2],s.cash[0],s.cash[1],s.moneyCredits[0],s.moneyCredits[1],s.researchCompleted,s.researchLast,s.exportApplied?L"x5":L"normal",s.persistentEnabled?L"ON":L"OFF",s.persistentRefills[0],s.persistentRefills[1],s.dateChanges,(unsigned)monthQueue.size()+(s.dateRequest!=s.dateDone?1u:0u),s.houses,errors);SetWindowTextW(countsLabel,b);
}
struct MockResearch {
    unsigned char padding[0x120]{};
    float progress=0.0f;
    uint32_t reserved=0;
    void* university=nullptr;
    uint16_t flags=0;
    unsigned char tail[6]{};
};
static_assert(sizeof(MockResearch)==0x138 && offsetof(MockResearch,university)==0x128);
struct MockResource {
    char name[32]{};
    unsigned char padding[0x58-32]{};
    float buy[2]{},sell[2]{};
    unsigned char tail[0x380-0x68]{};
};
static_assert(sizeof(MockResource)==0x380 && offsetof(MockResource,sell)==0x60);
struct MockGame {
    unsigned char padding[0x5A8]{};
    double dollars=-75.5,rubles=125.25;
    uint32_t dateDay=318,dateYear=1970;
    uint64_t sentinel=0x246813579BDFACE0ULL;
    unsigned char paddingToResources[0xC350-0x5C8]{};
    MockResource* resourceBegin=nullptr;
    MockResource* resourceEnd=nullptr;
    MockResource* resourceCapacity=nullptr;
    unsigned char paddingToResearch[0x11818-0xC368]{};
    MockResearch* researchBegin=nullptr;
    MockResearch* researchEnd=nullptr;
    MockResearch* researchCapacity=nullptr;
};
static_assert(offsetof(MockGame,dollars)==0x5A8 && offsetof(MockGame,rubles)==0x5B0);
static_assert(offsetof(MockGame,dateDay)==0x5B8 && offsetof(MockGame,dateYear)==0x5BC);
static_assert(offsetof(MockGame,resourceBegin)==0xC350 && offsetof(MockGame,researchBegin)==0x11818);
static MockGame* expectedGame=nullptr;
static unsigned mockNotifyCalls=0,mockRefreshCalls=0,mockUiCalls=0;
static unsigned mockErrors=0;
static void FakeResearchNotify(MockGame* game,void* university,MockResearch* research){
    if(game!=expectedGame || university!=research->university || !university || !(research->progress<1.0f))mockErrors++;
    mockNotifyCalls++;
}
static void FakeResearchRefresh(MockGame* game){
    if(game!=expectedGame)mockErrors++;mockRefreshCalls++;
    for(auto p=game->researchBegin;p<game->researchEnd;p++)if(p->progress>=1.0f)p->flags=1;
}
static void FakeResearchUi(void* context,int event){if(context!=expectedGame || event!=4)mockErrors++;mockUiCalls++;}
struct MockCitizen {
    unsigned char before[0xA8]{};
    float education=1.0f;
    unsigned char after[0x750-0xAC]{};
};
static_assert(offsetof(MockCitizen,education)==0xA8);
struct MockHouse {
    unsigned char padding[0xBC0]{};
    MockCitizen** begin=nullptr;
    MockCitizen** end=nullptr;
    MockCitizen** capacity=nullptr;
    std::vector<std::unique_ptr<MockCitizen>> citizens;
    std::vector<MockCitizen*> slots;
};
static_assert(offsetof(MockHouse,begin)==0xBC0 && offsetof(MockHouse,end)==0xBC8);
static void FakeSpawn(void* game,MockHouse* h,bool a,bool b,bool c,bool foreign){
    if(game!=expectedGame || a||b||c)mockErrors++;
    auto person=std::make_unique<MockCitizen>();
    unsigned foreignFlag=foreign?1:0,touristFlag=foreign?0:1;
    memcpy((unsigned char*)person.get()+0x748,&foreignFlag,4);
    memcpy((unsigned char*)person.get()+0x71C,&touristFlag,4);
    memcpy((unsigned char*)person.get()+0x58,&h,sizeof(h));
    h->slots.push_back(person.get());h->citizens.push_back(std::move(person));
    h->begin=h->slots.data();h->end=h->begin+h->slots.size();h->capacity=h->begin+h->slots.capacity();
}
static size_t CountPeople(const MockHouse& h,int type){
    size_t count=0;
    for(auto& p:h.citizens){unsigned foreign=0;memcpy(&foreign,(unsigned char*)p.get()+0x748,4);
        if(type==2?!foreign:foreign && (type==1?p->education==2.0f:p->education==1.0f))count++;
    }return count;
}
static int SelfTest() {
    process=GetCurrentProcess();
    void* stub=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
    Require(stub!=nullptr,"Mock allocation failed.");tickAddress=(uintptr_t)stub;
    std::vector<unsigned char> mock(std::begin(kPrologue),std::end(kPrologue));
    unsigned char end[]={0x48,0x8b,0x9c,0x24,0xb0,0,0,0,0x48,0x81,0xc4,0x90,0,0,0,0x5e,0xc3};
    mock.insert(mock.end(),std::begin(end),std::end(end));memcpy(stub,mock.data(),mock.size());
    AllocateHook((uintptr_t)&FakeSpawn,(uintptr_t)&FakeResearchNotify,(uintptr_t)&FakeResearchRefresh,(uintptr_t)&FakeResearchUi);auto patch=Jump(remoteCode,15);Require(PatchEntry(patch.data()),"Mock patch failed.");
    using Tick=void(*)(void*,MockHouse*);auto tick=(Tick)stub;MockHouse houses[4];MockGame game;expectedGame=&game;
    auto run=[&](int n){for(int i=0;i<n;i++)tick(&game,&houses[i]);};
    run(3);State s{};Require(Read(remoteState,&s,sizeof(s)) && s.houses==3 && s.created[0]==0,"Discovery changed worker counts.");
    uint32_t epoch=1;Require(Write(remoteState+16,&epoch,4),"Queue failed.");run(3);run(3);
    for(int i=0;i<3;i++)Require(CountPeople(houses[i],0)==500,"First press/repeat count failed.");
    epoch=3;Write(remoteState+16,&epoch,4);run(3);run(3);run(3);
    for(int i=0;i<3;i++)Require(CountPeople(houses[i],0)==1500,"Queued presses were lost or repeated.");
    run(4);Require(houses[3].citizens.empty(),"New customs received old requests.");
    epoch=4;Write(remoteState+16,&epoch,4);run(4);
    Require(CountPeople(houses[3],0)==500,"New customs missed next request.");
    uint32_t locked=1;Write(remoteState+28,&locked,4);epoch=5;Write(remoteState+16,&epoch,4);run(4);
    Require(CountPeople(houses[3],0)==500,"Concurrent entry bypassed lock.");locked=0;Write(remoteState+28,&locked,4);run(4);
    Require(mockErrors==0 && CountPeople(houses[3],0)==1000,"Game call arguments or pending request failed.");
    epoch=1;Write(remoteState+20,&epoch,4);run(4);run(4);
    for(auto& h:houses)Require(CountPeople(h,1)==500 && CountPeople(h,2)==0,"Educated batch changed wrong group or repeated.");
    Write(remoteState+24,&epoch,4);run(4);run(4);
    for(auto& h:houses)Require(CountPeople(h,1)==500 && CountPeople(h,2)==500,"Tourist batch changed wrong group or repeated.");
    epoch=3;Write(remoteState+20,&epoch,4);Write(remoteState+24,&epoch,4);run(4);run(4);run(4);
    for(auto& h:houses)Require(CountPeople(h,1)==1500 && CountPeople(h,2)==1500,"Independent queues lost or mixed types.");
    Require(Read(remoteState,&s,sizeof(s)) && s.educationErrors==0 && mockErrors==0,"Education checks or spawn arguments failed.");
    Require(game.rubles==125.25 && game.dollars==-75.5,"People commands changed money.");
    epoch=1;Require(Write(remoteState+offsetof(State,moneyRequest),&epoch,4),"Money queue failed.");run(4);run(4);
    Require(game.rubles==1000125.25 && game.dollars==-75.5,"Ruble credit repeated per customs, overwrote the balance, or changed USD.");
    Require(Write(remoteState+offsetof(State,moneyRequest)+4,&epoch,4),"USD queue failed.");run(4);run(4);
    Require(game.rubles==1000125.25 && game.dollars==999924.5,"USD credit changed rubles or failed with a negative balance.");
    uint32_t moneyRequests[2]={3,2};Write(remoteState+offsetof(State,moneyRequest),moneyRequests,sizeof(moneyRequests));run(4);run(4);
    Require(game.rubles==3000125.25 && game.dollars==1999924.5,"Queued money presses were lost or repeated.");
    Require(Read(remoteState,&s,sizeof(s)) && s.moneyCredits[0]==3 && s.moneyCredits[1]==2 && !s.moneyErrors[0] && !s.moneyErrors[1],"Currency credit counters failed.");
    game.rubles=std::numeric_limits<double>::quiet_NaN();moneyRequests[0]++;Write(remoteState+offsetof(State,moneyRequest),moneyRequests,sizeof(moneyRequests));run(4);
    Require(std::isnan(game.rubles) && game.dollars==1999924.5,"Invalid ruble balance changed another account.");
    Require(Read(remoteState,&s,sizeof(s)) && s.moneyErrors[0]==1 && s.moneyCredits[0]==3 && s.moneyDone[0]==4,"Invalid balance was not rejected once.");
    game.rubles=3000125.25;
    Require(game.sentinel==0x246813579BDFACE0ULL,"Money command touched neighboring fields.");
    auto press=[&](bool down,bool focus,bool ctrl,bool alt,bool shift){return PressType(down,focus,ctrl,alt,shift);};
    f8WasDown=false;Require(press(true,true,false,false,false)==0,"F8 failed.");Require(press(true,true,false,false,false)==-1,"Held F8 repeated.");press(false,true,false,false,false);
    Require(press(true,true,true,false,false)==1,"Ctrl+F8 failed.");press(false,true,false,false,false);
    Require(press(true,true,false,true,false)==2,"Alt+F8 failed.");press(false,true,false,false,false);
    Require(press(true,false,false,false,false)==-1,"Hotkey fired outside game.");press(false,true,false,false,false);
    Require(press(true,true,true,true,false)==-1,"Ambiguous modifiers fired.");press(false,true,false,false,false);
    Require(press(true,true,false,false,true)==3,"Shift+F8 toggle failed.");press(false,true,false,false,false);
    Require(press(true,true,true,false,true)==-1,"Ctrl+Shift+F8 fired.");
    auto moneyPress=[&](bool down,bool focus,bool ctrl,bool alt,bool shift){return MoneyPressType(down,focus,ctrl,alt,shift);};
    f7WasDown=false;Require(moneyPress(true,true,false,false,false)==0,"F7 failed.");Require(moneyPress(true,true,false,false,false)==-1,"Held F7 repeated.");moneyPress(false,true,false,false,false);
    Require(moneyPress(true,true,true,false,false)==1,"Ctrl+F7 failed.");Require(moneyPress(true,true,false,false,false)==-1,"Releasing Ctrl while holding F7 added rubles.");moneyPress(false,true,false,false,false);
    Require(moneyPress(true,false,false,false,false)==-1,"Money key fired outside game.");moneyPress(false,true,false,false,false);
    Require(moneyPress(true,true,false,true,false)==-1,"Alt+F7 fired.");moneyPress(false,true,false,false,false);
    Require(moneyPress(true,true,false,false,true)==-1,"Shift+F7 fired.");

    // The real record layout includes one owning university per active project.
    std::vector<MockResearch> research(5);
    research[0].progress=0.0f;research[0].university=(void*)0x1000;
    research[1].progress=0.5f;research[1].university=(void*)0x2000;
    research[2].progress=0.99f;research[2].university=(void*)0x3000;
    research[3].progress=0.25f; // previously started, currently not selected
    research[4].progress=1.0f;research[4].university=(void*)0x4000;
    game.researchBegin=research.data();game.researchEnd=research.data()+research.size();game.researchCapacity=game.researchEnd;
    uintptr_t uiContext=(uintptr_t)&game;memcpy((unsigned char*)&game+0xD450,&uiContext,8);
    epoch=1;Write(remoteState+offsetof(State,researchRequest),&epoch,4);run(4);run(4);
    for(int i=0;i<3;i++)Require(research[i].progress==1.0f && !research[i].university && research[i].flags==1,"Active research or unlock refresh failed.");
    Require(research[3].progress==0.25f && !research[3].flags && mockNotifyCalls==3 && mockRefreshCalls==1 && mockUiCalls==1,"Idle research changed or completion repeated per customs.");
    epoch=2;Write(remoteState+offsetof(State,researchRequest),&epoch,4);run(4);
    Require(Read(remoteState,&s,sizeof(s)) && s.researchLast==0 && s.researchCompleted==3,"Research with no active selection was not a no-op.");
    research[3].university=(void*)0x5000;run(4);
    Require(research[3].progress==0.25f,"Old research press finished a newly selected project.");
    epoch=3;Write(remoteState+offsetof(State,researchRequest),&epoch,4);run(4);
    Require(research[3].progress==1.0f && mockNotifyCalls==4 && mockRefreshCalls==2 && mockUiCalls==2 && !mockErrors,"Second research request or native callbacks failed.");

    std::vector<MockResource> resources(3);
    strcpy_s(resources[0].name,"positive");resources[0].buy[0]=8;resources[0].buy[1]=9;resources[0].sell[0]=5;resources[0].sell[1]=7;
    strcpy_s(resources[1].name,"negative");resources[1].buy[0]=-2;resources[1].buy[1]=-3;resources[1].sell[0]=-5;resources[1].sell[1]=-7;
    strcpy_s(resources[2].name,"zero");
    auto bindResources=[&](){game.resourceBegin=resources.data();game.resourceEnd=resources.data()+resources.size();game.resourceCapacity=resources.data()+resources.capacity();};
    bindResources();uint32_t enabled=1;Write(remoteState+offsetof(State,exportEnabled),&enabled,4);run(4);run(4);
    Require(resources[0].sell[0]==25 && resources[0].sell[1]==35 && resources[1].sell[0]==-25 && resources[1].sell[1]==-35 && resources[2].sell[0]==0,"Signed export scaling repeated or mixed currencies.");
    Require(resources[0].buy[0]==8 && resources[0].buy[1]==9 && resources[1].buy[0]==-2 && resources[1].buy[1]==-3,"Export scaling changed import prices.");
    resources[0].sell[0]=6;run(4);Require(resources[0].sell[0]==30,"Fresh economy quote was not scaled exactly once.");
    std::vector<MockResource> moved=resources;resources.swap(moved);bindResources();run(4);
    Require(resources[0].sell[0]==30 && resources[1].sell[0]==-25,"Resource-vector relocation compounded prices.");
    MockResource extra;strcpy_s(extra.name,"new_mod_resource");extra.buy[0]=12;extra.sell[0]=9;extra.sell[1]=-9;resources.push_back(extra);bindResources();run(4);
    Require(resources[0].sell[0]==30 && resources[3].sell[0]==45 && resources[3].sell[1]==-45 && resources[3].buy[0]==12,"New resource handling or pointer relocation failed.");
    enabled=0;Write(remoteState+offsetof(State,exportEnabled),&enabled,4);run(4);
    Require(resources[0].sell[0]==6 && resources[1].sell[0]==-5 && resources[3].sell[0]==9,"Disabling export modifier did not restore normal quotes.");
    std::thread toggler([&](){for(uint32_t i=0;i<10000;i++){uint32_t value=i&1u;Write(remoteState+offsetof(State,exportEnabled),&value,4);}});
    for(int i=0;i<10000;i++)run(4);
    toggler.join();enabled=0;Write(remoteState+offsetof(State,exportEnabled),&enabled,4);run(4);run(4);
    Require(resources[0].sell[0]==6 && resources[1].sell[0]==-5 && resources[3].sell[0]==9,"Concurrent export toggles left a scaled quote while disabled.");
    enabled=1;Write(remoteState+offsetof(State,exportEnabled),&enabled,4);run(4);
    Require(Read(remoteState,&s,sizeof(s)) && !s.priceErrors && !s.researchErrors && s.exportApplied==1,"New feature guards or state acknowledgment failed.");
    Require(RestoreExports(s) && resources[0].sell[0]==6 && resources[1].sell[0]==-5 && resources[3].sell[1]==-9,"Closing while paused failed to restore export quotes.");
    f6WasDown=false;Require(UtilityPressType(true,true,false,false,false)==0,"F6 failed.");Require(UtilityPressType(true,true,true,false,false)==-1,"Held F6 switched actions.");UtilityPressType(false,true,false,false,false);
    Require(UtilityPressType(true,true,true,false,false)==1,"Ctrl+F6 failed.");UtilityPressType(false,true,false,false,false);
    Require(UtilityPressType(true,false,false,false,false)==-1,"Utility key fired outside game.");UtilityPressType(false,true,false,false,false);
    Require(UtilityPressType(true,true,false,true,false)==-1,"Alt+F6 fired.");
    // Calendar commands execute once for the republic, with no simulation catch-up.
    uint32_t dateEpoch=0;
    auto month=[&](int32_t direction){Write(remoteState+offsetof(State,dateDirection),&direction,4);dateEpoch++;Write(remoteState+offsetof(State,dateRequest),&dateEpoch,4);run(4);run(4);};
    month(1);Require(game.dateDay==348 && game.dateYear==1970,"November 15 to December 15 failed or repeated.");
    month(-1);month(-1);Require(game.dateDay==287 && game.dateYear==1970,"November 15 to October 15 failed.");
    game.dateDay=364;month(1);Require(game.dateDay==30 && game.dateYear==1971,"December to January year rollover failed.");
    month(-1);Require(game.dateDay==364 && game.dateYear==1970,"January to December year rollover failed.");
    game.dateDay=30;game.dateYear=1972;month(1);Require(game.dateDay==58,"January 31 did not clamp to game February 28.");
    month(-1);Require(game.dateDay==27,"Clamped date was not preserved on the next shift.");
    game.dateDay=89;month(1);Require(game.dateDay==119,"March 31 to April 30 failed.");
    game.dateDay=0;game.dateYear=1800;month(-1);Require(game.dateDay==0 && game.dateYear==1800,"Lower year bound failed.");
    game.dateDay=364;game.dateYear=2999;month(1);Require(game.dateDay==364 && game.dateYear==2999,"Upper year bound failed.");
    game.dateDay=365;month(1);Require(game.dateDay==365,"Invalid day was not rejected.");
    game.dateDay=0;game.dateYear=1970;month(2);Require(game.dateDay==0,"Invalid direction was accepted.");
    Require(Read(remoteState,&s,sizeof(s)) && s.dateErrors==4 && s.dateDone==dateEpoch,"Calendar acknowledgment or guards failed.");
    for(uint32_t day=0;day<365;day++)for(int32_t direction:{-1,1}){
        static const uint32_t lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
        uint32_t d=day,m=0;while(d>=lengths[m])d-=lengths[m++];
        int target=(int)m+direction;uint32_t y=1972;if(target<0){target=11;y--;}if(target==12){target=0;y++;}
        uint32_t expected=std::min(d,lengths[target]-1);for(int i=0;i<target;i++)expected+=lengths[i];
        game.dateDay=day;game.dateYear=1972;month(direction);
        Require(game.dateDay==expected && game.dateYear==y,"Exhaustive calendar transition failed.");
    }
    Require(game.sentinel==0x246813579BDFACE0ULL && game.rubles==3000125.25 && game.dollars==1999924.5,"Calendar changed simulation time or funds.");
    game.dateDay=30;game.dateYear=1970;monthQueue.push_back(1);monthQueue.push_back(-1);
    Read(remoteState,&s,sizeof(s));DispatchMonth(s);Read(remoteState,&s,sizeof(s));DispatchMonth(s);
    Require(monthQueue.size()==1,"Pending month request was overwritten before acknowledgment.");run(4);
    Read(remoteState,&s,sizeof(s));DispatchMonth(s);run(4);
    Require(monthQueue.empty() && game.dateDay==27 && game.dateYear==1970,"Opposite queued month keys lost order or month-end clamping.");
    f10WasDown=false;Require(MonthPressType(true,true,false,false,false)==1,"F10 failed.");Require(!MonthPressType(true,true,true,false,false),"Held F10 switched direction.");MonthPressType(false,true,false,false,false);
    Require(MonthPressType(true,true,true,false,false)==-1,"Ctrl+F10 failed.");MonthPressType(false,true,false,false,false);
    Require(!MonthPressType(true,false,false,false,false),"Month key fired outside game.");MonthPressType(false,true,false,false,false);
    Require(!MonthPressType(true,true,false,true,false),"Alt+F10 fired.");
    // A fresh customs house refills immediately; the trigger is strictly below 100.
    MockHouse refillHouse;enabled=1;Write(remoteState+offsetof(State,persistentEnabled),&enabled,4);tick(&game,&refillHouse);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,0)==500 && CountPeople(refillHouse,1)==500 && CountPeople(refillHouse,2)==0,"Initial refill or no-repeat threshold failed.");
    refillHouse.slots.erase(refillHouse.slots.begin());
    auto bindRefill=[&](){refillHouse.begin=refillHouse.slots.data();refillHouse.end=refillHouse.begin+refillHouse.slots.size();};bindRefill();
    tick(&game,&refillHouse);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,0)==500 && CountPeople(refillHouse,1)==500,"499 basic workers triggered a refill.");
    auto removeWaiting=[&](float education,unsigned count){for(unsigned i=0;i<count;i++)refillHouse.slots.erase(std::find_if(refillHouse.slots.begin(),refillHouse.slots.end(),[&](MockCitizen* p){return p->education==education;}));bindRefill();};
    removeWaiting(1.0f,399);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,0)==500,"Exactly 100 basic workers triggered a refill.");
    removeWaiting(1.0f,1);tick(&game,&refillHouse);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,0)==1000 && CountPeople(refillHouse,1)==500,"99 basic workers did not receive exactly 500 more.");
    removeWaiting(2.0f,400);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,1)==500,"Exactly 100 educated workers triggered a refill.");
    removeWaiting(2.0f,1);
    tick(&game,&refillHouse);tick(&game,&refillHouse);
    Require(CountPeople(refillHouse,0)==1000 && CountPeople(refillHouse,1)==1000,"Educated refill changed the wrong group.");
    enabled=0;Write(remoteState+offsetof(State,persistentEnabled),&enabled,4);refillHouse.slots.clear();bindRefill();tick(&game,&refillHouse);
    Require(refillHouse.citizens.size()==2000,"Refill continued while disabled.");
    // Tourists, uneducated citizens and workers assigned elsewhere cannot meet the threshold.
    FakeSpawn(&game,&refillHouse,false,false,false,false);
    FakeSpawn(&game,&refillHouse,false,false,false,true);refillHouse.citizens.back()->education=0.5f;
    FakeSpawn(&game,&refillHouse,false,false,false,true);MockHouse* other=&houses[0];memcpy((unsigned char*)refillHouse.citizens.back().get()+0x58,&other,8);
    enabled=1;Write(remoteState+offsetof(State,persistentEnabled),&enabled,4);tick(&game,&refillHouse);tick(&game,&refillHouse);
    Require(refillHouse.citizens.size()==3003,"Refill counted tourists, uneducated people, or departed workers.");
    Require(Read(remoteState,&s,sizeof(s)) && s.persistentRefills[0]==3 && s.persistentRefills[1]==3 && !s.persistentErrors && !s.educationErrors,"Refill counters or education validation failed.");
    enabled=0;Write(remoteState+offsetof(State,persistentEnabled),&enabled,4);
    moneyRequests[0]++;moneyRequests[1]++;Write(remoteState+offsetof(State,moneyRequest),moneyRequests,sizeof(moneyRequests));
    Require(PatchEntry(kPrologue),"Restore failed.");auto oldCount=houses[0].citizens.size();run(4);Require(houses[0].citizens.size()==oldCount && game.rubles==3000125.25 && game.dollars==1999924.5,"Detach left additions active.");
    FreeUninstalled();VirtualFree(stub,0,MEM_RELEASE);process=nullptr;
    Log("SELF-TEST V5 PASS: previous people/money/research/export checks; 730 calendar transitions, year rollover, month-end clamping, bounds and invalid commands; independent worker refills, exact threshold, no repeats, excluded passenger types and toggle-off; hotkeys.");
    return 0;
}
static LRESULT CALLBACK WindowProc(HWND w,UINT m,WPARAM a,LPARAM b) {
    switch(m){
    case WM_CREATE:{
        auto label=[&](const wchar_t* text,int x,int y,int width,int height){return CreateWindowW(L"STATIC",text,WS_CHILD|WS_VISIBLE,x,y,width,height,w,nullptr,nullptr,nullptr);};
        label(L"Soviet Republic Trainer v5 | Steam 1.2.0.9",18,16,630,30);
        label(L"F8               +500 normal workers",18,53,580,25);
        label(L"Ctrl + F8     +500 university-educated workers",18,82,580,25);
        label(L"Alt + F8       +500 tourists",18,111,580,25);
        label(L"F7               +1,000,000 rubles",18,140,580,25);
        label(L"Ctrl + F7     +1,000,000 USD",18,169,580,25);
        CreateWindowW(L"BUTTON",L"Finish active research (F6)",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,18,205,245,32,w,(HMENU)3,nullptr,nullptr);
        CreateWindowW(L"BUTTON",L"Export prices x5 (Ctrl+F6)",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,285,205,310,32,w,(HMENU)4,nullptr,nullptr);
        label(L"F10: next month   |   Ctrl+F10: previous month",18,250,630,25);
        CreateWindowW(L"BUTTON",L"Worker refill (Shift+F8): +500 per group below 100",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,18,282,630,30,w,(HMENU)5,nullptr,nullptr);
        statusLabel=label(L"Checking for the game...",18,327,630,45);
        countsLabel=label(L"",18,382,630,190);
        CreateWindowW(L"BUTTON",L"Launch game",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,18,590,145,34,w,(HMENU)1,nullptr,nullptr);
        CreateWindowW(L"BUTTON",L"Open log",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,177,590,120,34,w,(HMENU)2,nullptr,nullptr);
        label(L"Keep this window open. Resume the game to apply queued actions.",18,640,630,25);
        HFONT font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);for(HWND child=GetWindow(w,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))SendMessage(child,WM_SETFONT,(WPARAM)font,TRUE);
        SetTimer(w,1,60,nullptr);return 0;}
    case WM_TIMER:TickUI();return 0;
    case WM_COMMAND:
        if(LOWORD(a)==1)ShellExecuteW(w,L"open",L"steam://rungameid/784150",nullptr,nullptr,SW_SHOWNORMAL);
        if(LOWORD(a)==2)ShellExecuteW(w,L"open",(folder+L"\\CustomsTrainer.log").c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        if(LOWORD(a)==3)QueueResearch();
        if(LOWORD(a)==4)SetExportWanted(SendDlgItemMessageW(w,4,BM_GETCHECK,0,0)==BST_CHECKED);
        if(LOWORD(a)==5)SetPersistentWanted(SendDlgItemMessageW(w,5,BM_GETCHECK,0,0)==BST_CHECKED);
        return 0;
    case WM_CLOSE:KillTimer(w,1);Detach();DestroyWindow(w);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }return DefWindowProcW(w,m,a,b);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR command,int show) {
    wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);folder=path;folder=folder.substr(0,folder.find_last_of(L"\\/"));
    if(wcsstr(command,L"--self-test")){try{return SelfTest();}catch(const std::exception& e){Log(std::string("SELF-TEST FAIL: ")+e.what());return 1;}}
    if(wcsstr(command,L"--verify-game")){try{Require(FileHash(folder+L"\\..\\SOVIET64.exe")==kHash,"Unsupported executable fingerprint.");Log("VERIFY PASS: installed executable fingerprint matches Steam 1.2.0.9.");return 0;}catch(const std::exception& e){Log(e.what());return 1;}}
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\SovietCustomsWorkerTrainer");if(GetLastError()==ERROR_ALREADY_EXISTS){MessageBoxW(nullptr,L"The customs trainer is already open.",L"Customs Worker Trainer",MB_OK);return 0;}
    Log("Trainer v5 started. F10 next month; Ctrl+F10 previous month; Shift+F8 worker refill. Previous keys retained. Export modifier and refill start off.");SetProcessDPIAware();
    WNDCLASSW c{};c.lpfnWndProc=WindowProc;c.hInstance=instance;c.lpszClassName=L"SovietCustomsTrainer";c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&c);
    mainWindow=CreateWindowW(c.lpszClassName,L"Soviet Republic Trainer v5",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,680,730,nullptr,nullptr,instance,nullptr);
    ShowWindow(mainWindow,show);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}CloseHandle(mutex);return 0;
}
