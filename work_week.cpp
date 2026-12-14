// Work Week, The Sims Legacy Collection, Steam 1.10.7.
#include <string.h>
#include "simsmod.h"
#include "work_week.h"

namespace {
using Ptr = unsigned char *;
uintptr_t base;
using Dispatch = int (__thiscall *)(Ptr,Ptr,const unsigned char *);
Dispatch stock;
bool enabled;
template<class T> T get(const void *p, unsigned offset) {
    T v;
    memcpy(&v, static_cast<const unsigned char *>(p)+offset, sizeof(v));
    return v;
}
template<class R, class... A> R method(unsigned rva, Ptr self, A... args) {
    return reinterpret_cast<R (__thiscall *)(Ptr,A...)>(base+rva)(self,args...);
}
Ptr simulator() {
    auto app = get<Ptr>(reinterpret_cast<Ptr>(base),0x667044);
    return app ? get<Ptr>(app,0x1c) : nullptr;
}

// Stock BHAV expression records, including the true and false destinations.
// Work on a comparison only. The game's normal expression evaluator still
// runs, including other plugins such as Family Friends.
constexpr unsigned char pickup[] = {2,0,53,6,0,0,4,0,0,2,6,25};
constexpr unsigned char reminder[] = {2,0,16,12,0,0,0,0,0,2,25,6};
constexpr unsigned char missed[] = {2,0,7,255,0,0,0,0,0,2,25,6};

constexpr unsigned char manualJob[] = {2,0,5,253,0,0,56,0,0,5,8,18};
constexpr unsigned char autoJob[] = {2,0,6,253,0,0,56,0,0,5,8,19};
constexpr unsigned char manualTest[] = {2,0,255,1,0,0,0,0,0,2,8,7};
constexpr unsigned char autoTest[] = {2,0,255,2,0,0,0,0,0,15,8,7};

// CarGlobals 8197 and 8203 first read the candidate's career into temp 0,
// then test for no job. Recognize the pair in the same object and frame.
// Never inspect memory outside the instruction supplied by the simulator.
struct Pending { Ptr owner, frame; bool automatic; };
Pending pending;

int __fastcall dispatch(Ptr obj, void *, Ptr frame, const unsigned char *op) {
    if (!enabled || get<uint16_t>(op,0)!=2)
        return stock(obj,frame,op);
    bool car = false;
    if (pending.owner) {
        car = pending.owner==obj && pending.frame==frame &&
              !memcmp(op,pending.automatic ? autoTest : manualTest,12);
        pending = {};
    }
    if (op[4]==0 && op[6]==56 && op[10]==8 &&
        (!memcmp(op,manualJob,12) || !memcmp(op,autoJob,12)))
        pending = {obj,frame,op[11]==19};

    int result = stock(obj,frame,op);
    if (car) {
        if (result != 0) return result;
        int job = get<short>(obj,0x3a);
        if (!week::mask(job,0)) return result;
        int rank = method<short>(0x210d90,obj,op[3]==1 ? 18 : 19,57,false);
        auto sim = simulator();
        int work = week::mask(job,rank);
        if (sim && work && !week::scheduled(work,week::shiftDay(
                week::today(get<uint16_t>(sim,0x48)),get<short>(sim,0x10),1)))
            return 1; // take the ordinary "not my car" branch
        return result;
    }
    if (result!=1 || op[9]!=2) return result;
    int offset;
    if (!memcmp(op,pickup,12)) offset=1;
    else if (!memcmp(op,reminder,12)) offset=2;
    else if (!memcmp(op,missed,12)) offset=-1;
    else return result;
    auto selector=get<Ptr>(obj,0x120);
    if (!selector || method<uint32_t>(0x1963c0,selector)!=0x865a6812) return result;
    int work=week::mask(get<short>(obj,0x3a),get<short>(obj,0x3c));
    auto sim=simulator();
    if (!work || !sim) return result;
    int shift=week::shiftDay(week::today(get<uint16_t>(sim,0x48)),get<short>(sim,0x10),offset);
    return week::scheduled(work,shift) ? result : 0;
}

struct Text {
    unsigned storage[6];
    explicit Text(const char *s) { method<void>(0x2d5f10,reinterpret_cast<Ptr>(this),s); }
    ~Text() { method<void>(0x2d5fe0,reinterpret_cast<Ptr>(this)); }
};
using Caption = void (__thiscall *)(Ptr,void *);
using MouseDown = bool (__thiscall *)(Ptr,int,int,unsigned);
MouseDown originalMouse;

int selectedIndex() {
    return reinterpret_cast<int (__cdecl *)()>(base+0x3bba0)();
}
int selectedMask(int index) {
    auto data=index<0 ? nullptr : reinterpret_cast<Ptr (__cdecl *)(int)>(base+0x3a480)(index);
    return data ? week::mask(get<short>(data,0x70),get<short>(data,0x72)) : 0;
}

// cWinSubpanelJob paints skill bars with this same canvas. Batch the
// entire week into a single triangle list in logical panel coordinates.
struct Vertex { float x,y,z; unsigned color; };
struct VertexBuffer { unsigned buffer[2],first,count; Vertex *vertices; unsigned reserved; };
using Paint = bool (__thiscall *)(Ptr,Ptr);
Paint originalPaint;
void drawWeek(int x,int y,int work,int day) {
    // Seven pixel capitals, top to bottom. Bit 6 is the left edge.
    static constexpr unsigned char glyphs[7][7]={
        {65,99,85,73,65,65,65}, {127,8,8,8,8,8,8},
        {65,65,65,73,85,99,65}, {127,8,8,8,8,8,8},
        {63,32,32,62,32,32,32}, {30,33,32,30,1,33,30},
        {30,33,32,30,1,33,30}
    };
    Vertex batch[6*(7*7*4+4)];
    unsigned n=0;
    auto stroke=[&](int left,int right,int row,unsigned color){
        float l=x+left,r=x+right,t=y+row,b=t+1;
        batch[n++]={l,t,0,color};
        batch[n++]={r,t,0,color};
        batch[n++]={r,b,0,color};
        batch[n++]={r,b,0,color};
        batch[n++]={l,b,0,color};
        batch[n++]={l,t,0,color};
    };
    for (int i=0;i<7;++i) {
        unsigned color=week::scheduled(work,i) ? 0xffffeb45 : 0xffa47a69; // ABGR
        for (int row=0;row<7;++row) {
            int bits=glyphs[i][row];
            for (int j=0;j<7;) {
                if (!(bits & (64>>j))) { ++j; continue; }
                int start=j++;
                while (j<7 && (bits & (64>>j))) ++j;
                stroke(i*12+start,i*12+j,row,color);
            }
        }
    }
    for (int i=0;i<4;++i) stroke(day*12+3-i,day*12+4+i,8+i,0xff60dbff);

    auto device=reinterpret_cast<Ptr (__cdecl *)()>(base+0x2d8050)();
    if (!device) return;
    Ptr pass=method<Ptr>(0x3376b0,device);
    if (!pass || !get<Ptr>(pass,8)) return;
    auto pipeline=get<Ptr>(pass,12);
    if (!pipeline) return;
    VertexBuffer lines{};
    method<void>(0xca7c0,reinterpret_cast<Ptr>(&pass),&lines,n);
    if (!lines.vertices || lines.count!=n) return;
    memcpy(lines.vertices,batch,n*sizeof(Vertex));
    Ptr state=pass+0xa0;
    method<void>(0x336090,state,get<unsigned>(pipeline,0),get<unsigned>(pipeline,4),
                 get<unsigned>(pipeline,8),get<unsigned>(pipeline,12));
    method<void>(0x336270,state,lines.buffer[0],lines.buffer[1]);
    method<void>(0x336380,state,pass+16,64,1);
    reinterpret_cast<void (__cdecl *)(unsigned,unsigned,unsigned,unsigned)>(base+0x3388b0)(
        get<unsigned>(state,0),get<unsigned>(state,4),lines.first,lines.count);
}
bool __fastcall jobPaint(Ptr panel,void *,Ptr context) {
    bool result=originalPaint(panel,context);
    if (!enabled || !result) return result;
    int work=selectedMask(selectedIndex());
    auto sim=simulator();
    if (sim && work) {
        auto bar=reinterpret_cast<Ptr>(base+0x6507e8);
        // Longer captions can wrap onto the second line. Reserve that
        // line and use the gap under the performance rating instead.
        auto buttons=get<Ptr>(panel,0x13c);
        auto title=buttons ? get<Ptr>(buttons,0) : nullptr;
        bool longTitle=!title || get<unsigned>(title,0x50+16)>13;
        drawWeek(get<int>(panel,0x1c)+get<int>(bar,0)-151,
                 get<int>(panel,0x20)+get<int>(bar,4)+(longTitle ? 78 : 33),
                 work,week::today(get<uint16_t>(sim,0x48)));
    }
    return result;
}

// Use the time text rectangle that cWinViewControl paints, in panel
// coordinates. Allow a little padding without reaching the speed buttons.
bool __fastcall clockClick(Ptr panel,void *,int x,int y,unsigned flags) {
    auto rect=reinterpret_cast<Ptr>(base+0x6665dc);
    if (!enabled || x<get<int>(rect,0)-6 || x>=get<int>(rect,8)+6 ||
        y<get<int>(rect,4)-2 || y>=get<int>(rect,12)+5)
        return originalMouse(panel,x,y,flags);
    auto sim=simulator();
    auto dialogs=get<Ptr>(reinterpret_cast<Ptr>(base),0x663570);
    if (!sim || !dialogs) return originalMouse(panel,x,y,flags);
    static const char *full[]={"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"};
    int day=week::today(get<uint16_t>(sim,0x48));
    int work=selectedMask(selectedIndex());
    char message[128]="Today is ";
    strcat(message,full[day]);
    strcat(message,".");
    if (work) {
        bool due=week::scheduled(work,day);
        strcat(message,due ? "\nWork today. Next day off is " : "\nDay off. Next shift starts on ");
        for(int i=1;i<=7;++i) {
            int next=(day+i)%7;
            if (week::scheduled(work,next)!=due) {
                strcat(message,full[next]);
                break;
            }
        }
        strcat(message,".");
    }
    method<int>(0x572d0,dialogs,message,"Work Week",0,0);
    return true;
}
using JobHelp = void (__thiscall *)(Ptr,int);
JobHelp stockHelp;
char schedule[160];
int scheduleOwner=-1;

// The job panel has its own click-to-open help card. Its salary row
// consumes pointer events before a standard tooltip can appear.
void __fastcall jobHelp(Ptr panel,void *,int row) {
    stockHelp(panel,row);
    if (!enabled || row!=1 || !schedule[0] ||
        reinterpret_cast<int (__cdecl *)()>(base+0x3bba0)()!=scheduleOwner) return;
    auto card=get<Ptr>(panel,0x194);
    if (!card) return;
    method<void>(0x8fec0,card,"Work Week");
    method<void>(0x8fd70,card,schedule);
}
void __fastcall salary(Ptr label,void *,void *amount) {
    auto set=get<Caption>(get<Ptr>(label,0),0x9c);
    int index=selectedIndex();
    auto sim=simulator();
    int work=selectedMask(index);
    schedule[0]=0;
    scheduleOwner=index;
    if (!enabled || !work || !sim || get<unsigned>(amount,16)>28) {
        Text empty("");
        method<void>(0x2def20,label,&empty);
        set(label,amount);
        return;
    }
    const char *pay=get<unsigned>(amount,20)>15 ? get<const char *>(amount,0) : static_cast<const char *>(amount);
    static const char *names[]={"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
    int day=week::today(get<uint16_t>(sim,0x48));
    bool working=week::scheduled(work,day);
    char line[48]={},tip[160]={};
    strcpy(line,names[day]);
    strcat(line,working ? " " : " Off");
    if (working) strcat(line,pay);
    strcpy(tip,names[day]);
    strcat(tip,working ? " - Work day" : " - Day off");
    strcat(tip,"\nWork days: ");
    bool first=true;
    for(int i=0;i<7;++i) if(week::scheduled(work,i)) {
        if (!first) strcat(tip,", ");
        strcat(tip,names[i]);
        first=false;
    }
    strcat(tip,"\nPay per shift: ");
    strcat(tip,pay);
    strcpy(schedule,tip);
    Text caption(line),hint("Click for work days and pay per shift");
    set(label,&caption);
    method<void>(0x2def20,label,&hint);
}
}

extern "C" __declspec(dllexport) const unsigned SimsMod_Games=SIMSMOD_GAME_LEGACY;
extern "C" __declspec(dllexport) int __cdecl SimsMod_Init(const SimsLoaderApi *api) {
    if (api->version!=SIMSMOD_API_VERSION || SimsMod_GetGame(api)!=SIMSMOD_GAME_LEGACY) return 1;
    base=api->exeBase;
    static const OrigSig entry={0x215cb0,5,{0x55,0x8b,0xec,0x6a,0xff},0};
    auto site=reinterpret_cast<Ptr>(base+0xe012b);
    const unsigned char expected[]={0xff,0x90,0x9c,0,0,0};
    if (memcmp(site,expected,6)) return 2;
    if (!api->Detour("Work Week",&entry,(void *)dispatch,(void **)&stock)) return 3;
    static const OrigSig help={0xdea70,5,{0x55,0x8b,0xec,0x6a,0xff},0};
    if (!api->Detour("Work Week salary help",&help,(void *)jobHelp,(void **)&stockHelp)) {
        api->Log("[work_week] Incompatible job panel, schedules disabled.");
        return 0;
    }
    unsigned char patch[]={0xe8,0,0,0,0,0x90};
    uint32_t distance=reinterpret_cast<uintptr_t>(salary)-reinterpret_cast<uintptr_t>(site+5);
    memcpy(patch+1,&distance,4);
    // Keep the dispatcher inert if another plugin owns the salary label.
    enabled=api->WriteCode(site,patch,6);
    auto paintSlot=reinterpret_cast<Ptr>(base+0x58acbc+87*4);
    originalPaint=get<Paint>(paintSlot,0);
    auto paint=&jobPaint;
    if (enabled && reinterpret_cast<uintptr_t>(originalPaint)==base+0xdf680 &&
        api->WriteCode(paintSlot,&paint,sizeof(paint)))
        api->Log("[work_week] Weekday strip enabled.");
    auto mouseSlot=reinterpret_cast<Ptr>(base+0x58c6dc+55*4);
    originalMouse=get<MouseDown>(mouseSlot,0);
    auto handler=&clockClick;
    if (enabled && reinterpret_cast<uintptr_t>(originalMouse)==base+0xf8a00 &&
        api->WriteCode(mouseSlot,&handler,sizeof(handler)))
        api->Log("[work_week] Clock click enabled.");
    api->Log(enabled ? "[work_week] Job schedules enabled." : "[work_week] Job panel unavailable, schedules disabled.");
    return 0;
}
