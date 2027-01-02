// Host test for the 012 adapter: synthetic RAM from the measured layout.
#include "adapter.h"
#include "announce.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <functional>
#include <array>
#include <map>
#include <string>
#include <vector>
namespace oga { extern const Adapter kDissidia012; }
namespace oga { namespace dissidia012 { bool FieldLiveForTest(void); } }
namespace oga {
static bool NoAttach(const Host*){return false;} static void NoFrame(){} static void NoCmd(Command){} static bool NoReady(){return false;} static void NoDetach(){}
extern const Adapter kFireEmblemShadowDragon, kGameBoyAdvance, kDragonBallZSaiyans;
const Adapter kFireEmblemShadowDragon={"fe11","stub","YFEE",NoAttach,NoFrame,NoCmd,NoReady,NoDetach};
const Adapter kGameBoyAdvance={"gba","stub","AGB",NoAttach,NoFrame,NoCmd,NoReady,NoDetach};
const Adapter kDragonBallZSaiyans={"dbz","stub","YDBE",NoAttach,NoFrame,NoCmd,NoReady,NoDetach};
}
static std::map<uint32_t,uint32_t> ram; static std::vector<std::string> said; static int fails=0, n=0;
#define CHECK(c,m) do{n++; if(!(c)){fails++; printf("FAIL: %s\n",m);}}while(0)
static uint32_t r32(void*,uint32_t a){auto i=ram.find(a);return i==ram.end()?0:i->second;}
static uint16_t r16(void*,uint32_t a){return r32(0,a)&0xffff;} static uint8_t r8(void*,uint32_t a){return r32(0,a)&0xff;}
static void spk(void*,const char*s,bool){said.push_back(s);}
static std::vector<std::string> qsaid; static void qspk(void*,const char*s,bool,uint32_t){qsaid.push_back(s);} static void lg(void*,const char*){}
static std::string g_dirs; static int g_dirsFull=0;
static uint32_t lsaves(void*,char*b,uint32_t cap){ if(g_dirsFull){ memset(b,'A',cap-1); b[cap-1]=0; return cap-1; } uint32_t n=(uint32_t)std::min<size_t>(g_dirs.size(),cap-1); memcpy(b,g_dirs.data(),n); b[n]=0; return n; }
static uint32_t g_padHeld=0; static void ppad(void*,uint32_t* held,uint32_t* pressed){ if(held) *held=g_padHeld; if(pressed) *pressed=0; }
static bool g_udlg=false; static bool udlg(void*){ return g_udlg; }
static void setfp(){ ram[0x08871e28]=1007028381u; ram[0x08871e2c]=3301742380u; ram[0x088a9dec]=2946826240u; ram[0x088a9df0]=16797733u; ram[0x088d75f4]=2947547136u; ram[0x088d75f8]=2947612676u; }
int main(){
  oga::Host h={}; h.read8=r8;h.read16=r16;h.read32=r32;h.speak=spk;h.log=lg;h.utility_dialog=udlg;
  const oga::Adapter*a=&oga::kDissidia012;
  CHECK(!strcmp(a->game_code,"ULUS10566"),"game code");
  CHECK(oga::find_by_game_code("ULUS10566")==a,"registry");
  CHECK(!a->attach(&h),"wrong build refused");
  setfp(); CHECK(a->attach(&h),"right build attaches"); CHECK(a->ready(),"ready");
  ram[0x096ae208]=65793; ram[0x096ae210]=16447; ram[0x096ae214]=0xFFFFFFFFu;
  ram[0x096ae218]=0x096edcc0u; ram[0x096ae21c]=0xbe43; ram[0x096ae220]=0x096f9b80u; ram[0x096ae224]=0x5482;
  ram[0x096ae20c]=0; a->on_frame(); CHECK(said.size()==1&&said[0]=="New Game","speaks New Game");
  a->on_frame(); CHECK(said.size()==1,"no repeat");
  ram[0x096ae20c]=1; a->on_frame(); CHECK(said.back()=="Load Game","Load Game");
  ram[0x096ae20c]=2; a->on_frame(); CHECK(said.back()=="Extras","Extras");
  size_t k=said.size(); ram[0x096ae214]=0; a->on_frame(); CHECK(said.size()==k,"stale struct silent");
  ram[0x096ae214]=0xFFFFFFFFu; ram[0x096ae20c]=7; a->on_frame(); CHECK(said.size()==k,"out of range silent");
  ram[0x096ae20c]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Load Game","query speaks");
  // Back from Quicksave the words beside the cursor hold other values (addendum 97).
  ram[0x096ae208]=0x711a0001u; ram[0x096ae210]=0xf8ded263u; ram[0x096ae20c]=0; a->on_frame(); CHECK(said.back()=="New Game","title after Quicksave");
  k=said.size(); ram[0x096ae224]=0x5483; ram[0x096ae20c]=1; a->on_frame(); CHECK(said.size()==k,"title: other file size, silent"); ram[0x096ae224]=0x5482;
  ram[0x096ae218]=0x096edcc4u; ram[0x096ae20c]=2; a->on_frame(); CHECK(said.size()==k,"title: other file, silent"); ram[0x096ae218]=0x096edcc0u;
  ram[0x096ae21c]=0xbe44; ram[0x096ae20c]=1; a->on_frame(); CHECK(said.size()==k,"title: other first size, silent"); ram[0x096ae21c]=0xbe43;
  ram[0x096ae220]=0x096f9b84u; ram[0x096ae20c]=2; a->on_frame(); CHECK(said.size()==k,"title: other second file, silent"); ram[0x096ae220]=0x096f9b80u;
  ram[0x096ae208]=0x711a0002u; ram[0x096ae20c]=1; a->on_frame(); CHECK(said.size()==k,"title: byte before the cursor not 1, silent"); ram[0x096ae208]=0x711a0001u;
  ram[0x096ae204]=5; ram[0x096ae20c]=2; a->on_frame(); CHECK(said.size()==k,"title: word before not 0, silent"); ram[0x096ae204]=0;
  ram[0x096ae20c]=1; a->on_frame(); CHECK(said.back()=="Load Game","title again");
  // The PSP's own Load screen and message box (addendum 97).
  { auto put=[](uint32_t ad,const char*s){ size_t i=0; for(;s[i];i++) ram[ad+i]=(uint8_t)s[i]; ram[ad+i]=0; };
    auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
    const uint32_t SD=0x08BAEF18u, MD=0x08B84B54u;
    const std::string LOAD="Load. Cross to load your save, Circle to go back.", LOADING="Loading. Cross again to continue.";
    auto sdUp=[&](){ ram[SD]=0x600; put(SD+0x3C,"ULUS10566"); ram[SD+0x30]=4; put(SD+0x4C,"GameData*"); ram[SD+0x1C]=0; };
    // Each piece of the request block missing: no Load screen.
    sdUp(); ram[SD]=0x5FC; k=said.size(); a->on_frame(); CHECK(said.size()==k,"load: other size, silent");
    sdUp(); put(SD+0x3C,"ULUS10567"); a->on_frame(); CHECK(said.size()==k,"load: other game, silent");
    sdUp(); ram[SD+0x3C+9]='X'; a->on_frame(); CHECK(said.size()==k,"load: game code not ended, silent");
    sdUp(); ram[SD+0x30]=8; a->on_frame(); CHECK(said.size()==k,"load: not list load, silent");
    sdUp(); put(SD+0x4C,"GameData00"); a->on_frame(); CHECK(said.size()==k,"load: one file, silent");
    sdUp(); ram[SD+0x1C]=1; a->on_frame(); CHECK(said.size()==k,"load: answered, silent");
    sdUp(); a->on_frame(); CHECK(said.size()==k+1&&said.back()==LOAD,"load screen arrives");
    a->on_frame(); CHECK(said.size()==k+1,"load screen no repeat");
    ram[0x096ae20c]=2; a->on_frame(); CHECK(said.size()==k+1,"load screen covers the title");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==LOAD,"load screen query");
    k=said.size(); run(34); a->command(oga::Command::OskType); CHECK(said.size()==k,"load: Cross while it fades, silent");
    a->on_frame(); a->command(oga::Command::OskType); CHECK(said.size()==k+1&&said.back()==LOADING,"load: Cross loads");
    a->command(oga::Command::OskType); CHECK(said.size()==k+1,"load: second Cross silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==LOADING,"loading query");
    // Circle backs out: the title's row again.
    ram[SD+0x1C]=1; a->on_frame(); CHECK(said.back()=="Extras","load: Circle, title again");
    sdUp(); a->on_frame(); k=said.size(); ram[SD+0x1C]=1; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Extras","load: Circle on the same row, said again");
    // Up again, and this time it loads: the title stays quiet until its struct goes.
    sdUp(); a->on_frame(); CHECK(said.back()==LOAD,"load screen again, not loading");
    k=said.size(); a->command(oga::Command::OskType); CHECK(said.size()==k,"load again: Cross while it fades, silent");
    run(37); a->command(oga::Command::OskType); CHECK(said.back()==LOADING,"load: Cross at the end of the fade");
    k=said.size(); put(SD+0x4C,"GameData00"); a->on_frame(); CHECK(said.size()==k,"load done, silent");
    ram[0x096ae20c]=1; run(3); CHECK(said.size()==k,"title struct on the way out, silent");
    ram[0x096ae20c]=0; a->command(oga::Command::WhereAmI); CHECK(said.size()==k||said.back()!="New Game","title quiet to the query");
    k=said.size(); ram[0x096ae21c]=0; a->on_frame(); ram[0x096ae21c]=0xbe43; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="New Game","title back after its struct went");
    ram[SD+0x30]=8; ram[0x096ae20c]=9; a->on_frame();
    // "There is no data" (Data Config's Transfer save data on a first boot): the save folders come
    // from the host's list, matched against the request's code and its list of save names.
    { const uint32_t LIST=0x08BAED38u;
      const std::string NODATA="There is no data. Circle to go back.";
      const std::string XFER="Transfer. Cross to load your DISSIDIA FINAL FANTASY save, Circle to go back.";
      auto close=[&](){ ram[SD+0x30]=8; a->on_frame(); };
      auto xfer=[&](){ sdUp(); put(SD+0x3C,"ULUS10437"); ram[SD+0x60]=LIST; put(LIST,"GameData00"); put(LIST+20,"GameData01"); put(LIST+40,""); };
      k=said.size(); xfer(); a->on_frame(); CHECK(said.size()==k+1&&said.back()==XFER,"transfer: no host list, the screen without a verdict");
      close(); h.list_saves=lsaves; g_dirs="";
      xfer(); a->on_frame(); CHECK(said.back()==NODATA,"transfer: no folders, no data");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==NODATA,"no data query");
      k=said.size(); a->command(oga::Command::OskType); CHECK(said.size()==k+1&&said.back()==NODATA,"no data: Cross says what works");
      run(40); a->command(oga::Command::OskType); CHECK(said.back()==NODATA,"no data: Cross after the fade does not load");
      ram[0x096ae20c]=2; a->on_frame(); k=said.size();
      ram[SD+0x1C]=0x80110307u; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Extras","no data: Circle, the row again");
      ram[0x096ae20c]=9; a->on_frame();
      g_dirs="ULUS10437GameData01\n"; xfer(); a->on_frame(); CHECK(said.back()==XFER,"transfer: second save there");
      k=said.size(); run(37); a->command(oga::Command::OskType); CHECK(said.back()==LOADING,"transfer: Cross loads");
      close();
      g_dirs="ULUS10566GameData00\nULUS10437GameData0\nULUS10437GameData02\nXULUS10437GameData00\n"; xfer(); a->on_frame(); CHECK(said.back()==NODATA,"transfer: other game, short and unlisted names are no data");
      close();
      g_dirs="ULUS10437GameData00"; xfer(); a->on_frame(); CHECK(said.back()==NODATA,"transfer: a name must end its line");
      close();
      g_dirs="ULUS10437GameData00\n"; xfer(); put(LIST,"GameData10"); put(LIST+20,"GameData00"); a->on_frame(); CHECK(said.back()==XFER,"transfer: a later name matches");
      close();
      g_dirs=""; xfer(); ram[SD+0x60]=0x0A000000u; a->on_frame(); CHECK(said.back()==XFER,"transfer: list outside RAM, no verdict");
      close();
      xfer(); ram[SD+0x60]=0x087FFFFCu; a->on_frame(); CHECK(said.back()==XFER,"transfer: list below RAM, no verdict");
      close();
      xfer(); put(LIST+20,"Game/01"); a->on_frame(); CHECK(said.back()==XFER,"transfer: a name with a slash, no verdict");
      close();
      xfer(); put(LIST+20,"Game 01"); a->on_frame(); CHECK(said.back()==XFER,"transfer: a name with a space, no verdict");
      close();
      xfer(); for(int i=0;i<20;i++) ram[LIST+20+i]='G'; a->on_frame(); CHECK(said.back()==XFER,"transfer: a name with no end, no verdict");
      close();
      xfer(); for(uint32_t e=0;e<64;e++) put(LIST+e*20,"GameData00"); a->on_frame(); CHECK(said.back()==XFER,"transfer: a list with no end, no verdict");
      close();
      for(uint32_t e=0;e<65;e++) for(int i=0;i<20;i++) ram.erase(LIST+e*20+i);
      g_dirsFull=1; xfer(); a->on_frame(); CHECK(said.back()==XFER,"transfer: a folder list too long, no verdict"); g_dirsFull=0;
      close();
      sdUp(); ram[SD+0x60]=LIST; put(LIST,"GameData00"); put(LIST+20,""); a->on_frame(); CHECK(said.back()==NODATA,"load: no folders, no data");
      close();
      g_dirs="ULUS10437GameData00\n"; sdUp(); ram[SD+0x60]=LIST; a->on_frame(); CHECK(said.back()==NODATA,"load: the other game's save is not this one's");
      close();
      g_dirs="ULUS10566GameData00\n"; sdUp(); ram[SD+0x60]=LIST; a->on_frame(); CHECK(said.back()==LOAD,"load: own save there");
      close();
      for(uint32_t e=0;e<65;e++) for(int i=0;i<20;i++) ram.erase(LIST+e*20+i);
      ram.erase(SD+0x60); h.list_saves=nullptr; g_dirs=""; }
    // The message box.
    auto mdUp=[&](const char*t,uint32_t opt){ ram[MD]=0x2C4; ram[MD+0x34]=1; put(MD+0x3C,t); ram[MD+0x23C]=opt; ram[MD+0x240]=0; };
    auto mdClose=[&](){ ram[MD+0x240]=1; a->on_frame(); ram[0x096ae21c]=0; a->on_frame(); ram[0x096ae21c]=0xbe43; };
    const char* QS="Story Mode Quicksave data was detected.\nResume from Quicksave data?";
    const std::string QSL="Story Mode Quicksave data was detected. Resume from Quicksave data?";
    k=said.size(); mdUp(QS,0x93); ram[MD]=0x2C0; a->on_frame(); CHECK(said.size()==k,"box: other size, silent");
    mdUp(QS,0x93); ram[MD+0x34]=2; a->on_frame(); CHECK(said.size()==k,"box: not a message, silent");
    mdUp(QS,0x93); ram[MD+0x240]=1; a->on_frame(); CHECK(said.size()==k,"box: answered, silent");
    mdUp("\n \n",0x93); a->on_frame(); CHECK(said.size()==k,"box: blank, silent");
    mdUp("Bad\x07text",0x93); a->on_frame(); CHECK(said.size()==k,"box: control byte, silent");
    mdUp("Bad\x7ftext",0x93); a->on_frame(); CHECK(said.size()==k,"box: delete byte, silent");
    mdUp("Bad\xf5text",0x93); a->on_frame(); CHECK(said.size()==k,"box: not UTF-8, silent");
    mdUp(QS,0x93); for(uint32_t i=0;i<512;i++) ram[MD+0x3C+i]='a'; a->on_frame(); CHECK(said.size()==k,"box: no end, silent");
    mdUp(QS,0x93); a->on_frame(); CHECK(said.size()==k+1&&said.back()==QSL+" Yes","box arrives with Yes");
    ram[0x096ae20c]=1; a->on_frame(); CHECK(said.size()==k+1,"box no repeat, covers the title"); ram[0x096ae20c]=9;
    a->command(oga::Command::WhereAmI); CHECK(said.back()==QSL+" Yes","box query");
    k=said.size(); run(41); a->command(oga::Command::MenuRight); CHECK(said.size()==k+1&&said.back()=="Yes","box: Right while it fades stays on Yes");
    a->on_frame(); a->command(oga::Command::MenuRight); CHECK(said.back()=="Yes","box: Right one frame early stays on Yes");
    a->on_frame(); a->command(oga::Command::MenuRight); CHECK(said.back()=="No","box: Right to No");
    a->command(oga::Command::MenuRight); CHECK(said.back()=="No","box: Right stops at No");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==QSL+" No","box query on No");
    a->command(oga::Command::MenuLeft); CHECK(said.back()=="Yes","box: Left to Yes");
    a->command(oga::Command::MenuLeft); CHECK(said.back()=="Yes","box: Left stops at Yes");
    k=said.size(); mdClose(); CHECK(said.size()==k,"box closed, silent");
    mdUp("Save and return to the title screen?",0x193); a->on_frame(); CHECK(said.back()=="Save and return to the title screen? No","box with No first");
    a->command(oga::Command::MenuLeft); CHECK(said.back()=="No","No first: Left while it fades stays on No");
    run(44); a->command(oga::Command::MenuLeft); CHECK(said.back()=="Yes","No first: Left to Yes"); mdClose();
    mdUp("The Memory Stick\xe2\x84\xa2 is\nready.",0xA3); a->on_frame(); CHECK(said.back()=="The Memory Stick\xe2\x84\xa2 is ready. OK","OK box with UTF-8");
    k=said.size(); run(44); a->command(oga::Command::MenuRight); CHECK(said.size()==k,"OK box: Right says nothing");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="The Memory Stick\xe2\x84\xa2 is ready. OK","OK box query"); mdClose();
    mdUp("Saving.",0x80); a->on_frame(); CHECK(said.back()=="Saving.","box with no buttons"); mdClose();
    mdUp("Proceeding to deletion screen.\n*At least \x13""352 KB of free space\n is necessary to save game data.",0xA3); a->on_frame();
    CHECK(said.back()=="Proceeding to deletion screen. *At least 352 KB of free space is necessary to save game data. OK","OK box: the mark before a number left out"); mdClose();
    mdUp("Bad\x12text",0xA3); k=said.size(); a->on_frame(); CHECK(said.size()==k,"box: the byte below the mark, silent"); mdClose();
    mdUp("Bad\x14text",0xA3); k=said.size(); a->on_frame(); CHECK(said.size()==k,"box: the byte above the mark, silent"); mdClose();
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=SD&&ad<SD+0x600)||(ad>=MD&&ad<MD+0x2C4); it=drop?ram.erase(it):std::next(it); }
    a->on_frame(); }
  // Data Config
  ram[0x096ae20c]=9; a->on_frame();  // title cursor out of range: title off
  ram[0x096aea6c]=8; ram[0x096aea78]=1; ram[0x096aea70]=0; a->on_frame(); CHECK(said.back()=="Create New Data","config row 0");
  ram[0x096aea70]=1; a->on_frame(); CHECK(said.back()=="Transfer save data","config row 1");
  k=said.size(); ram[0x096aea78]=0; ram[0x096aea70]=0; a->on_frame(); CHECK(said.size()==k,"config stale silent");
  ram[0x096aea78]=1; ram[0x096aea70]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Transfer save data","config query");
  // Transfer save data with no DISSIDIA FINAL FANTASY save: "There is no data" covers the row,
  // and Circle on it says the row again (measured on the disc 2026-12-10).
  { const uint32_t SD=0x08BAEF18u, LIST=0x08BAED38u;
    auto put=[](uint32_t ad,const char*s){ size_t i=0; for(;s[i];i++) ram[ad+i]=(uint8_t)s[i]; ram[ad+i]=0; };
    h.list_saves=lsaves; g_dirs="";
    k=said.size(); a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Transfer save data","config: on the row before the screen");
    ram[SD]=0x600; put(SD+0x3C,"ULUS10437"); ram[SD+0x30]=4; put(SD+0x4C,"GameData*"); ram[SD+0x1C]=0; ram[SD+0x60]=LIST; put(LIST,"GameData00"); put(LIST+20,"");
    a->on_frame(); CHECK(said.back()=="There is no data. Circle to go back.","config: no data over the row");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="There is no data. Circle to go back.","config: no data query");
    k=said.size(); ram[SD+0x1C]=0x80110307u; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Transfer save data","config: Circle on no data, the row again");
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=SD&&ad<SD+0x600)||(ad>=LIST&&ad<LIST+40); it=drop?ram.erase(it):std::next(it); }
    h.list_saves=nullptr; a->on_frame(); }
  // Nickname step (id 8): the Data Config cursor words linger there. First the message box
  // (title pointer and substate both 0), then the keyboard (substate 4, title pointer set,
  // name buffer pointer at 0x096aec0c).
  const std::string nick="Enter a nickname. Other players can see your nickname during wireless play. Avoid entering any sensitive information.";
  ram[0x096aec1c]=8; ram[0x096aea70]=0; a->on_frame(); CHECK(said.back()==nick,"nickname message box arrival");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"message box no repeat");
  a->command(oga::Command::WhereAmI); CHECK(said.back()==nick,"message box query, not Create New Data");
  { const char* nm="PPSSPP"; for(int i=0;nm[i];i++) ram[0x096aecd0+2*i]=(uint8_t)nm[i]; }
  ram[0x096aec00]=0x096aeecc; ram[0x096aec0c]=0x096aecd0; ram[0x096aec18]=4;
  a->on_frame(); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On 1.","keyboard arrival reads the name and the key");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"keyboard no repeat");
  ram[0x096aecdc]=0xFF11; a->on_frame(); CHECK(said.back()=="1. Name P P S S P P 1.","typed character (full-width folded) reads the key and the name");
  ram[0x096aecdc]=0; a->on_frame(); CHECK(said.back()=="Deleted 1. Name P P S S P P.","deleted character reads what went");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On 1, row 1, column 1. Start to finish.","keyboard query");
  // Keys: the host echoes the D-pad and Select; the grid and its wraps are PPSSPP's own.
  a->command(oga::Command::MenuRight); a->command(oga::Command::MenuRight); CHECK(said.back()=="3","key right");
  a->command(oga::Command::MenuNext); CHECK(said.back()=="e","key down");
  a->command(oga::Command::MenuPrev); CHECK(said.back()=="3","key up");
  a->command(oga::Command::MenuLeft); a->command(oga::Command::MenuLeft); a->command(oga::Command::MenuLeft); CHECK(said.back()=="plus","key left wraps in the row, symbol named");
  a->command(oga::Command::OskShift); CHECK(said.back()=="Uppercase. plus.","shift names the case and the key");
  a->command(oga::Command::MenuNext); CHECK(said.back()=="right brace","uppercase grid");
  a->command(oga::Command::MenuLeft); a->command(oga::Command::MenuLeft); CHECK(said.back()=="cap P","capital key says cap");
  a->command(oga::Command::OskShift); CHECK(said.back()=="Lowercase. p.","shift back");
  a->command(oga::Command::MenuPrev); a->command(oga::Command::MenuPrev); CHECK(said.back()=="star","up wraps to the bottom row");
  // A typed letter pins the cursor even if a press was missed: the reader thought "*" but
  // the player typed "q", so the next Right is "w".
  ram[0x096aecdc]='q'; a->on_frame(); CHECK(said.back()=="q. Name P P S S P P q.","typed letter");
  a->command(oga::Command::MenuRight); CHECK(said.back()=="w","typed letter pins the cursor");
  ram[0x096aecdc]=0; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On w, row 2, column 2. Start to finish.","query after a pin");
  // L and R step through the keyboard's languages (the disc's field allows all five), keeping
  // the row and column; Select swaps the case where the language has one.
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="Japanese, hiragana. ki.","R to Japanese keeps row 2, column 2 (13 columns)");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On ki, row 2, column 2. Japanese, hiragana. Start to finish.","query names the keyboard");
  a->command(oga::Command::OskShift); CHECK(said.back()=="Katakana. ki.","Select to katakana");
  a->command(oga::Command::MenuRight); CHECK(said.back()=="shi","kana key romanised");
  a->command(oga::Command::MenuPrev); a->command(oga::Command::MenuPrev); CHECK(said.back()=="touten","up wraps into the kana grid's sixth row");
  a->command(oga::Command::MenuNext); a->command(oga::Command::MenuNext);
  ram[0x096aecdc]=0x30AB; a->on_frame(); CHECK(said.back()=="ka. Name P P S S P P ka.","typed katakana read as a word");
  a->command(oga::Command::MenuRight); CHECK(said.back()=="sa","typed kana pins the cursor");
  ram[0x096aecdc]=0; a->on_frame(); CHECK(said.back()=="Deleted ka. Name P P S S P P.","deleted kana");
  ram[0x096aecdc]=0x30E7; a->on_frame(); CHECK(said.back()=="small yo. Name P P S S P P small yo.","typed key past the Latin grid's 60 cells");
  a->command(oga::Command::MenuRight); CHECK(said.back()=="long vowel","pinned past cell 60");
  ram[0x096aecdc]=0; a->on_frame();
  ram[0x096aecdc]=0x30AB; a->on_frame(); a->command(oga::Command::MenuRight); CHECK(said.back()=="sa","pinned back on ka");
  ram[0x096aecdc]=0; a->on_frame();
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="Korean. 3.","R to Korean");
  a->command(oga::Command::OskShift); CHECK(said.back()=="No shift. 3.","Korean has no case");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On 3, row 1, column 3. Korean. Start to finish.","Korean query, no case named");
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="Russian. 3.","R to Russian");
  a->command(oga::Command::OskShift); CHECK(said.back()=="Uppercase. number sign.","Russian shift");
  ram[0x096aecdc]=0x042F; a->on_frame(); CHECK(said.back()=="cap ya. Name P P S S P P cap ya.","typed Cyrillic capital");
  a->command(oga::Command::MenuRight); CHECK(said.back()=="cap che","Cyrillic pins the cursor");
  ram[0x096aecdc]=0; a->on_frame();
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="English Full-width. x.","R to full-width, lower case, plain name");
  ram[0x096aecdc]=0xFF41; a->on_frame(); CHECK(said.back()=="a. Name P P S S P P a.","typed full-width letter");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P a. On a, row 3, column 1. English Full-width, lowercase. Start to finish.","pinned on the full-width keyboard, not the Latin one");
  ram[0x096aecdc]=0; a->on_frame();
  a->command(oga::Command::OskPrevLang); CHECK(said.back()=="Russian. ef.","L back to Russian");
  a->command(oga::Command::OskNextLang); a->command(oga::Command::OskNextLang); CHECK(said.back()=="English. a.","R round to English");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On a, row 3, column 1. Start to finish.","English query has no keyboard name");
  // Cross, Circle and Square are spoken from the name itself, so their echoes say nothing.
  k=said.size(); a->command(oga::Command::OskType); a->command(oga::Command::OskDelete); CHECK(said.size()==k,"edit echoes silent");
  // The keyboard's own Latin symbols read back as themselves (UTF-8), not as question marks.
  ram[0x096aecdc]=0x00A3; a->on_frame(); CHECK(said.back()=="pound. Name P P S S P P pound.","pound sign kept and named");
  ram[0x096aecdc]=0x20AC; a->on_frame(); CHECK(said.back()=="Name P P S S P P euro.","euro sign kept, distinct from pound");
  ram[0x096aecdc]=0x0001; a->on_frame(); CHECK(said.back()=="Name P P S S P P question mark.","control character shown as a question mark");
  { for(int i=0;i<16;i++) ram[0x096aecd0+2*i]=0x20AC; ram[0x096aecd0+32]=0; a->on_frame();
    std::string e="Name"; for(int i=0;i<16;i++) e+=" euro"; e+="."; CHECK(said.back()==e,"sixteen three-byte characters fit");
    for(int i=6;i<17;i++) ram[0x096aecd0+2*i]=0; for(int i=0;i<6;i++) ram[0x096aecd0+2*i]=(uint8_t)"PPSSPP"[i]; a->on_frame(); }
  for(int i=0;i<6;i++) ram[0x096aecd0+2*i]=0; a->on_frame(); CHECK(said.back()=="Name empty.","empty name");
  k=said.size(); ram[0x096aec18]=2; a->on_frame(); CHECK(said.size()==k,"unknown substate silent");
  a->command(oga::Command::WhereAmI); CHECK(said.back()!="Create New Data","unknown substate never reads Data Config");
  k=said.size(); ram[0x096aec18]=4; ram[0x096aec0c]=0; a->on_frame(); CHECK(said.size()==k,"bad buffer pointer silent");
  ram[0x096aec0c]=0x096aecd0;
  a->command(oga::Command::OskNextLang);   // left on Japanese: the next arrival is English again
  // Back from the confirm screen's No: message box again with the title pointer still set and
  // the confirm tag 9 left behind, then the keyboard.
  ram[0x096aea6c]=9; ram[0x096aec18]=0; a->on_frame(); CHECK(said.back()==nick,"message box again after No");
  ram[0x096aec18]=4; for(int i=0;i<6;i++) ram[0x096aecd0+2*i]=(uint8_t)"PPSSPP"[i];
  ram[0x096aebf4]=0x4|0x8|0x10000|0x20000;   // a field that allows only Latin and Russian
  a->on_frame(); CHECK(said.back()=="Player Name Entry. Name P P S S P P. On 1.","keyboard again after No, cursor home");
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="Russian. 1.","the field's input type decides which keyboards R reaches");
  a->command(oga::Command::OskNextLang); CHECK(said.back()=="English. 1.","and skips back to English");
  ram[0x096aebf4]=0;
  k=said.size(); ram[0x096aea6c]=7; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Not on the field.","other tag on id 8 silent");
  ram[0x096aea6c]=8;
  // Hand-off id 9 (two frames between the keyboard and Play Plan) must not read Data Config.
  k=said.size(); ram[0x096aec1c]=9; a->on_frame(); CHECK(said.size()==k,"hand-off id 9 silent");
  ram[0x096aec1c]=2; a->on_frame(); CHECK(said.back()=="Create New Data","back on Data Config (id 2)");
  ram[0x096aec1c]=0;
  // Setup screens
  ram[0x096aeaa0]=0;
  struct T{uint32_t id,tag,mx;const char*r0;const char*r1;const char*q;} ts[]={{10,8,2,"Casual","Average","What sort of gamer are you?"},{12,8,6,"Mon","Tue","Which day of the week do you play the most?"},{14,8,1,"Action-style","RPG Mode","Which battle style will you use?"},{16,8,2,"Standard","Strong","Select difficulty of opponents in Story Mode."},{18,9,1,"Yes","No","Proceed with these settings?"}};
  for (auto&t:ts){ ram[0x096aea6c]=t.tag; ram[0x096aec1c]=t.id; ram[0x096aea78]=t.mx; ram[0x096aea70]=0; a->on_frame();
    CHECK(said.back()==std::string(t.q)+" "+t.r0,t.r0);
    ram[0x096aea70]=1; a->on_frame(); CHECK(said.back()==t.r1,t.r1); }
  // The confirm screen's tag is 9 on the disc; tag 8 there (or 9 on a picker) is a mismatch.
  k=said.size(); ram[0x096aea6c]=8; ram[0x096aea70]=0; a->on_frame(); CHECK(said.size()==k,"confirm with tag 8 silent");
  ram[0x096aea6c]=9; a->on_frame(); CHECK(said.back()=="Proceed with these settings? Yes","confirm arrival speaks the question");
  ram[0x096aea70]=1; a->on_frame(); CHECK(said.back()=="No","confirm move speaks the row alone");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Proceed with these settings? No","confirm query");
  ram[0x096aec1c]=10; ram[0x096aea78]=2; k=said.size(); ram[0x096aea70]=2; a->on_frame(); CHECK(said.size()==k,"picker with tag 9 silent");
  ram[0x096aea6c]=8; a->on_frame(); CHECK(said.back()=="What sort of gamer are you? Hardcore","picker back on tag 8 speaks the question");
  ram[0x096aec1c]=16; ram[0x096aea78]=6; k=said.size(); ram[0x096aea70]=2; a->on_frame(); CHECK(said.size()==k,"id/max mismatch silent");
  // Subtitle Language (id 25) and the Prologus transfer question (id 26), after confirm Yes.
  ram[0x096aea6c]=9; ram[0x096aea70]=0; ram[0x096aea78]=1;
  // The settings block fills a few frames after the id: arrival waits for the value.
  k=said.size(); ram[0x096aec1c]=25; for(int i=0;i<4;i++) a->on_frame(); CHECK(said.size()==k,"language arrival waits for the value");
  ram[0x09765630]=0x08abf468u; ram[0x0976564d]=0; a->on_frame();
  CHECK(said.size()==k+1 && said.back()=="Subtitle Language, English. Set language for subtitles.","language arrival");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"language no repeat");
  ram[0x0976564d]=1; a->on_frame(); CHECK(said.back()=="French","language Right");
  ram[0x0976564d]=4; a->on_frame(); CHECK(said.back()=="Spanish","language wraps to Spanish");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Subtitle Language, Spanish. Set language for subtitles.","language query");
  k=said.size(); ram[0x0976564d]=7; a->on_frame(); CHECK(said.size()==k,"language out of range silent");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Subtitle Language. Set language for subtitles.","language unknown value: heading only");
  ram[0x0976564d]=2; a->on_frame(); CHECK(said.back()=="German","language readable again");
  k=said.size(); ram[0x09765630]=0; a->on_frame(); CHECK(said.size()==k,"language block missing: silent");
  ram[0x09765630]=0x08abf468u; a->on_frame();
  // Arriving with no readable value: the heading alone after the wait.
  ram[0x096aec1c]=0; a->on_frame(); ram[0x09765630]=0; ram[0x096aec1c]=25; k=said.size();
  for(int i=0;i<29;i++) a->on_frame(); CHECK(said.size()==k,"no value: still waiting");
  a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Subtitle Language. Set language for subtitles.","no value: heading after the wait");
  ram[0x09765630]=0x08abf468u; a->on_frame(); CHECK(said.back()=="German","value appears late: row alone");
  const std::string xq="DISSIDIA Duodecim Prologus FINAL FANTASY save data can also be transferred. Transfer this data as well?";
  ram[0x096aea40]=9; ram[0x096aea44]=1; ram[0x096aea4c]=1; ram[0x096aec1c]=26; a->on_frame();
  CHECK(said.back()==xq+" No","transfer arrival on No");
  ram[0x096aea44]=0; a->on_frame(); CHECK(said.back()=="Yes","transfer Yes");
  a->command(oga::Command::WhereAmI); CHECK(said.back()==xq+" Yes","transfer query");
  k=said.size(); ram[0x096aea40]=8; ram[0x096aea44]=1; a->on_frame(); CHECK(said.size()==k,"transfer wrong tag silent");
  ram[0x096aea40]=0; ram[0x096aea44]=0; ram[0x096aea4c]=0; ram[0x09765630]=0; ram[0x0976564d]=0;
  k=said.size(); ram[0x096aec1c]=28; a->on_frame(); CHECK(said.size()==k,"system save dialog (id 28) silent");
  ram[0x096aea6c]=0; ram[0x096aea78]=0;
  // Data Config's editor (start menu > Data Config, addendum 110): id 6, the cursor's max 7.
  { const std::string DQ="Data Config. Select a category to edit.";
    using C=oga::Command;
    auto nm=[&](const char*t){ size_t i=0; for(;t[i];i++) ram[0x096aecea+2*i]=(uint8_t)t[i]; ram[0x096aecea+2*i]=0; };
    auto where=[&](){ a->command(C::WhereAmI); return said.back(); };
    nm("PPSSPP"); ram[0x096aec34]=1; ram[0x096aec3c]=0; ram[0x096aec40]=0; ram[0x096aec44]=0; ram[0x096aec18]=0;
    ram[0x096aea6c]=8; ram[0x096aea78]=7; ram[0x096aea70]=0; k=said.size(); ram[0x096aec1c]=6; a->on_frame();
    CHECK(said.size()==k+1&&said.back()==DQ+" Player Name: PPSSPP.","data config: arrival with the question");
    a->on_frame(); CHECK(said.size()==k+1,"data config: said once");
    const char* rows[8]={"Player Name: PPSSPP.","Play Plan: Casual.","Bonus Day: Mon.","Battle Mode: Action-style.","Story Mode: Standard.","Party.","Friend Card.","Original Rules."};
    for(int i=1;i<8;i++){ ram[0x096aea70]=i; a->on_frame(); CHECK(said.back()==rows[i],rows[i]); }
    ram[0x096aea70]=0; a->on_frame(); CHECK(said.back()=="Player Name: PPSSPP.","data config: Down from the last row to the first");
    CHECK(where()==DQ+" Player Name: PPSSPP, 1 of 8.","data config: Where Am I");
    ram[0x096aea70]=7; CHECK(where()==DQ+" Original Rules, 8 of 8.","data config: Where Am I on the last row");
    // The values.
    ram[0x096aea70]=1; ram[0x096aec3c]=1; a->on_frame(); CHECK(said.back()=="Play Plan: Average.","data config: Play Plan 1");
    ram[0x096aec3c]=2; CHECK(where()==DQ+" Play Plan: Hardcore, 2 of 8.","data config: Play Plan 2");
    ram[0x096aec3c]=3; CHECK(where()==DQ+" Play Plan: Grind-lover, 2 of 8.","data config: Play Plan 3 is Grind-lover");
    ram[0x096aec3c]=4; CHECK(where()==DQ+" Play Plan: Treasure Hunter, 2 of 8.","data config: Play Plan 4 is Treasure Hunter");
    ram[0x096aec3c]=5; CHECK(where()==DQ+" Play Plan, 2 of 8.","data config: Play Plan out of range, the label alone");
    ram[0x096aec3c]=0;
    ram[0x096aea70]=2; ram[0x096aec34]=0; a->on_frame(); CHECK(said.back()=="Bonus Day: Sun.","data config: Bonus Day 0 is Sunday");
    ram[0x096aec34]=2; CHECK(where()==DQ+" Bonus Day: Tue, 3 of 8.","data config: Bonus Day 2");
    ram[0x096aec34]=6; CHECK(where()==DQ+" Bonus Day: Sat, 3 of 8.","data config: Bonus Day 6");
    ram[0x096aec34]=7; CHECK(where()==DQ+" Bonus Day, 3 of 8.","data config: Bonus Day out of range");
    ram[0x096aec34]=1;
    ram[0x096aea70]=3; ram[0x096aec40]=1; a->on_frame(); CHECK(said.back()=="Battle Mode: RPG Mode.","data config: Battle Mode 1");
    ram[0x096aec40]=2; CHECK(where()==DQ+" Battle Mode, 4 of 8.","data config: Battle Mode out of range");
    ram[0x096aec40]=0;
    ram[0x096aea70]=4; ram[0x096aec44]=2; a->on_frame(); CHECK(said.back()=="Story Mode: Moderate.","data config: Story Mode 2");
    ram[0x096aec44]=1; CHECK(where()==DQ+" Story Mode: Strong, 5 of 8.","data config: Story Mode 1");
    ram[0x096aec44]=3; CHECK(where()==DQ+" Story Mode, 5 of 8.","data config: Story Mode out of range");
    ram[0x096aec44]=0;
    ram[0x096aea70]=0; a->on_frame();
    nm("Kain"); CHECK(where()==DQ+" Player Name: Kain, 1 of 8.","data config: the name as it is now");
    nm(""); CHECK(where()==DQ+" Player Name, 1 of 8.","data config: no name, the label alone");
    nm("ABCDEFGHIJKLMNOP"); CHECK(where()==DQ+" Player Name: ABCDEFGHIJKLMNOP, 1 of 8.","data config: a 16-letter name");
    for(int i=0;i<17;i++) ram[0x096aecea+2*i]='A'; ram[0x096aecea+34]=0; CHECK(where()==DQ+" Player Name, 1 of 8.","data config: a name with no end in 16");
    nm("x"); ram[0x096aecea]=0xFF21; CHECK(where()==DQ+" Player Name: A, 1 of 8.","data config: a full-width letter");
    nm("PPSSPP");
    // Every check fails closed: silent, and Where Am I gives no Data Config line.
    auto off=[&](const char* what,uint32_t ad,uint32_t v){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2;
      CHECK(quiet&&where().rfind("Data Config.",0)!=0,what); ram[ad]=old; a->on_frame(); CHECK(said.back()==DQ+" Player Name: PPSSPP.","data config: back after a failed check"); };
    off("data config: another screen id",0x096aec1c,7); off("data config: the substate not idle",0x096aec18,0x20);
    off("data config: tag 9",0x096aea6c,9); off("data config: max 6",0x096aea78,6); off("data config: cursor past the last row",0x096aea70,8);
    // Play Plan's own screen, its box and its "changed." line.
    ram[0x096aea70]=1; a->on_frame();
    ram[0x096aec1c]=10; ram[0x096aea78]=2; ram[0x096aea70]=0; a->on_frame(); CHECK(said.back()=="What sort of gamer are you? Casual","data config: Play Plan's screen");
    ram[0x096aea70]=1; a->on_frame(); CHECK(said.back()=="Average","data config: Play Plan's screen, Down");
    ram[0x096aea78]=4; ram[0x096aea70]=3; a->on_frame(); CHECK(said.back()=="Grind-lover","data config: Play Plan's five-value screen, Grind-lover");
    ram[0x096aea70]=4; a->on_frame(); CHECK(said.back()=="Treasure Hunter","data config: Play Plan's five-value screen, Treasure Hunter");
    ram[0x096aea70]=1; ram[0x096aea78]=2; a->on_frame();
    const std::string PQ="This will change your play plan. Proceed?";
    ram[0x096aea40]=9; ram[0x096aea44]=1; ram[0x096aea4c]=1; k=said.size(); ram[0x096aec18]=2; a->on_frame();
    CHECK(said.size()==k+1&&said.back()==PQ+" No","data config: the box opens on No");
    a->on_frame(); CHECK(said.size()==k+1,"data config: the box said once");
    CHECK(where()==PQ+" No","data config: Where Am I on the box");
    ram[0x096aea44]=0; a->on_frame(); CHECK(said.back()=="Yes","data config: Left to Yes");
    ram[0x096aea44]=1; a->on_frame(); CHECK(said.back()=="No","data config: Right to No");
    k=said.size(); ram[0x096aec18]=6; a->on_frame(); CHECK(said.size()==k,"data config: the box shutting, silent");
    ram[0x096aec18]=0; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="What sort of gamer are you? Average","data config: No, back to the screen");
    a->on_frame(); CHECK(said.size()==k+1,"data config: back to the screen said once");
    ram[0x096aec18]=0xa; a->on_frame(); ram[0x096aec18]=0; a->on_frame(); CHECK(said.size()==k+1,"data config: a box that never opened, silent");
    ram[0x096aec18]=6; ram[0x096aec1c]=14; ram[0x096aea78]=1; ram[0x096aea70]=0; a->on_frame(); k=said.size(); ram[0x096aec18]=0; a->on_frame();
    CHECK(said.size()==k,"data config: Battle Mode's screen after substate 6, nothing more");
    ram[0x096aec1c]=10; ram[0x096aea78]=2; ram[0x096aea70]=1; a->on_frame();
    ram[0x096aec18]=2; a->on_frame(); CHECK(said.back()==PQ+" No","data config: the box again");
    ram[0x096aea44]=0; a->on_frame(); k=said.size(); ram[0x096aec18]=6; a->on_frame(); ram[0x096aec18]=0x80; ram[0x096aec3c]=1; a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="Play plan changed.","data config: Yes, changed");
    a->on_frame(); CHECK(said.size()==k+1,"data config: changed said once");
    CHECK(where()=="Play plan changed.","data config: Where Am I on the changed line");
    ram[0x096aec18]=0x40; a->on_frame(); k=said.size(); ram[0x096aec18]=0; ram[0x096aec1c]=5; a->on_frame(); ram[0x096aec18]=0x20; ram[0x096aec1c]=6; ram[0x096aea78]=7; ram[0x096aea70]=1; a->on_frame(); CHECK(said.size()==k,"data config: on the way back, silent");
    ram[0x096aec18]=0; a->on_frame(); CHECK(said.back()==DQ+" Play Plan: Average.","data config: back on the list with the new value");
    // Bonus Day's.
    ram[0x096aea70]=2; a->on_frame(); ram[0x096aec1c]=12; ram[0x096aea78]=6; ram[0x096aea70]=0; a->on_frame();
    CHECK(said.back()=="Which day of the week do you play the most? Mon","data config: Bonus Day's screen");
    ram[0x096aea70]=1; a->on_frame(); ram[0x096aea44]=1; ram[0x096aec18]=2; a->on_frame();
    CHECK(said.back()=="This will change your Bonus Day. Proceed? No","data config: Bonus Day's box");
    ram[0x096aea44]=0; a->on_frame(); ram[0x096aec18]=0x80; a->on_frame(); CHECK(said.back()=="Bonus Day changed.","data config: Bonus Day changed");
    // The box and the line need their screen.
    ram[0x096aec18]=0; a->on_frame();
    auto nobox=[&](const char* what,std::function<void()> f){ ram[0x096aec1c]=10; ram[0x096aea78]=2; ram[0x096aea6c]=8; ram[0x096aea40]=9; ram[0x096aea44]=1; ram[0x096aea4c]=1; ram[0x096aec18]=0; a->on_frame();
      f(); size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2||said.back().find("Proceed?")==std::string::npos;
      CHECK(quiet&&where().find("Proceed?")==std::string::npos,what); };
    nobox("data config box: Battle Mode's screen",[&](){ ram[0x096aec1c]=14; ram[0x096aea78]=1; ram[0x096aec18]=2; });
    nobox("data config box: tag 8",[&](){ ram[0x096aea40]=8; ram[0x096aec18]=2; });
    nobox("data config box: max 2",[&](){ ram[0x096aea4c]=2; ram[0x096aec18]=2; });
    nobox("data config box: cursor 2",[&](){ ram[0x096aea44]=2; ram[0x096aec18]=2; });
    nobox("data config box: another substate",[&](){ ram[0x096aec18]=3; });
    auto noline=[&](const char* what,std::function<void()> f){ ram[0x096aec1c]=10; ram[0x096aea78]=2; ram[0x096aea6c]=8; ram[0x096aec18]=0; a->on_frame();
      f(); size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2||said.back().find("changed.")==std::string::npos;
      CHECK(quiet&&where().find("changed.")==std::string::npos,what); };
    noline("data config changed: Battle Mode's screen",[&](){ ram[0x096aec1c]=14; ram[0x096aea78]=1; ram[0x096aec18]=0x80; });
    noline("data config changed: Play Plan with Bonus Day's max",[&](){ ram[0x096aea78]=6; ram[0x096aec18]=0x80; });
    noline("data config changed: Bonus Day with Play Plan's max",[&](){ ram[0x096aec1c]=12; ram[0x096aec18]=0x80; });
    noline("data config changed: tag 9",[&](){ ram[0x096aea6c]=9; ram[0x096aec18]=0x80; });
    noline("data config changed: substate 0x81",[&](){ ram[0x096aec18]=0x81; });
    // Back on the list, with the title's words on screen: the title's, not Data Config's.
    ram[0x096aec18]=0; ram[0x096aec1c]=6; ram[0x096aea78]=7; ram[0x096aea6c]=8; ram[0x096aea70]=1; a->on_frame();
    CHECK(said.back()==DQ+" Play Plan: Average.","data config: back on the list");
    { k=said.size(); std::map<uint32_t,uint32_t> keep; for(uint32_t ad=0x096ae204; ad<=0x096ae224; ad+=4) keep[ad]=ram.count(ad)?ram[ad]:0;
      ram[0x096ae204]=0; ram[0x096ae208]=0x711a0001u; ram[0x096ae214]=0xFFFFFFFFu; ram[0x096ae218]=0x096edcc0u; ram[0x096ae21c]=0xbe43; ram[0x096ae220]=0x096f9b80u; ram[0x096ae224]=0x5482; ram[0x096ae20c]=0;
      a->on_frame(); a->on_frame(); ram[0x096aea70]=2; a->on_frame();
      bool none=true; for(size_t j=k;j<said.size();j++) if(said[j].find("Bonus Day")!=std::string::npos||said[j].rfind("Data Config",0)==0) none=false;
      std::string w=where(); CHECK(none&&w.rfind("Data Config",0)!=0,"data config: the title up, silent");
      for(auto&kv:keep) ram[kv.first]=kv.second; ram[0x096aea70]=1; a->on_frame(); }
    // Attaching again on the list, or on the box, says it whole.
    k=said.size(); a->detach(); setfp(); a->attach(&h); a->on_frame(); CHECK(said.size()==k+1&&said.back()==DQ+" Play Plan: Average.","data config: said again after attaching");
    ram[0x096aec1c]=10; ram[0x096aea78]=2; ram[0x096aea70]=1; ram[0x096aea40]=9; ram[0x096aea44]=1; ram[0x096aea4c]=1; ram[0x096aec18]=2; a->on_frame();
    k=said.size(); a->detach(); setfp(); a->attach(&h); a->on_frame(); CHECK(said.size()>=k+1&&said.back()==PQ+" No","data config: the box said again after attaching");
    // Through the real queue: the list's question waits behind "Play plan changed.", and a
    // row moved to before it is heard carries it.
    { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false;
      oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
      h.announce_q=Q; h.now_ms=0; qsaid.clear();
      auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
      qrun(200); ram[0x096aea44]=0; qrun(60); ram[0x096aec18]=0x80; qrun(1); CHECK(!qsaid.empty()&&qsaid.back()=="Play plan changed.","data config queue: changed speaking");
      ram[0x096aec18]=0; ram[0x096aec1c]=6; ram[0x096aea78]=7; ram[0x096aea70]=1; qrun(1); ram[0x096aea70]=2; qrun(300);
      CHECK(qsaid.back()==DQ+" Bonus Day: Mon.","data config queue: the moved row carries the question");
      h.announce_q=nullptr; oga::announce_destroy(Q); }
    for(uint32_t i=0;i<40;i++) ram.erase(0x096aecea+i);
    for(uint32_t ad: {0x096aec18u,0x096aec34u,0x096aec3cu,0x096aec40u,0x096aec44u,0x096aea40u,0x096aea44u,0x096aea4cu}) ram.erase(ad);
    ram[0x096aec1c]=0; ram[0x096aea70]=0; a->on_frame(); }
  // Main menu
  ram[0x096aec1c]=0; ram[0x096aea70]=0; ram[0x096aea6c]=0; ram[0x096aebe8]=8;
  ram[0x096aebec]=0; ram[0x096aec14]=0; k=said.size(); for(int i=0;i<23;i++) a->on_frame();
  CHECK(said.size()==k,"main menu arrival waits for a submenu");
  a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Story Mode","main row 0");
  k=said.size(); ram[0x096aebec]=3; ram[0x096aec14]=3; a->on_frame(); CHECK(said.size()==k,"greyed PP Catalog silent");
  ram[0x096aebec]=6; ram[0x096aec14]=6; a->on_frame(); CHECK(said.back()=="Options","main row 6");
  k=said.size(); ram[0x096aec14]=2; a->on_frame(); CHECK(said.size()==k,"mirror mismatch silent");
  ram[0x096aec14]=6; ram[0x096aebec]=6; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Options","main query");
  // Back from Save and Quit (addendum 79) the setup id's word holds picture bytes; the row bound
  // after the cursor (6) then has to hold, and a small id is still a setup screen.
  ram[0x096aec1c]=0xc6cdccc7u; ram[0x096aebf4]=6; ram[0x096aebec]=1; ram[0x096aec14]=1; for(int i=0;i<24;i++) a->on_frame(); CHECK(said.back()=="Battle Mode","main menu read with picture bytes in the setup id");
  k=said.size(); ram[0x096aebf4]=5; ram[0x096aebec]=2; ram[0x096aec14]=2; a->on_frame(); CHECK(said.size()==k,"main menu with picture bytes and the wrong bound silent");
  ram[0x096aebf4]=6; ram[0x096aec1c]=16; a->on_frame(); CHECK(said.size()==k,"main menu under a setup id silent");
  ram[0x096aec1c]=0; ram[0x096aebf4]=0; for(int i=0;i<24;i++) a->on_frame(); CHECK(said.back()=="Communications Mode","main menu with the setup id clear needs no bound");
  // The start menu's help lines, submenus, greyed PP Catalog and Save and Quit box (addendum 95):
  // the menu's text objects at 0x096aea78 + 4 * i, its pak's handle just before them.
  { auto saved=ram;
    const uint32_t SL=0x096aea78, PH=0x099fb5c0, P=0x096af1c0, TB=P+0x1000, TO=0x08bef000;
    uint32_t off=0x80;
    auto put=[&](int m,const char* t){ ram[TB+2+2*m]=off; uint32_t ad=TB+2*off; uint32_t n0=(uint32_t)strlen(t); ram[ad]=2*(n0+1);
      for(uint32_t i=0;i<n0;i++) ram[ad+2+2*i]=(uint8_t)t[i]; ram[ad+2+2*n0]=0; off+=n0+2; };
    auto slot=[&](int i,uint32_t len,uint32_t alpha){ ram[SL+4*i]=TO+0x60*i; ram[TO+0x60*i+4]=len; ram[TO+0x60*i+0xc]=alpha<<24|0x201413u; };
    auto lit=[&](int i,uint32_t alpha){ ram[TO+0x60*i+0xc]=alpha<<24|0x201413u; };
    ram[0x096aea74]=PH; ram[PH]=P; ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=2; ram[P+0x10]=0x1000; ram[TB]=80;
    const std::string sh="Story Mode. Unlock gateways around the world map to progress through the story.";
    const std::string bh="Battle Mode. Engage in various types of battles.";
    const std::string q1="Quick Battle (1-on-1). Engage in customizable one-on-one battles against the computer.";
    const std::string qp="Quick Battle (Party). Engage in customizable party battles against the computer.";
    put(17,"Unlock gateways around the world map to progress through the story."); put(67,"Engage in various types of battles.");
    put(20,"Engage in customizable one-on-one battles against the computer."); put(73,"Engage in customizable party battles against the computer.");
    put(18,"Use preset or custom characters to run a gauntlet of battles."); put(34,"You cannot select this yet.");
    put(58,"Save and return to the title screen?");
    const uint32_t ml[7]={10,11,11,19,10,10,7}; for(int i=0;i<7;i++) slot(i,ml[i],0xfd); lit(5,0x7e);
    ram[0x096aebec]=0; ram[0x096aec14]=0; a->on_frame(); CHECK(said.back()==sh,"start menu: row with its help line");
    ram[0x096aebec]=3; ram[0x096aec14]=3; a->on_frame(); CHECK(said.back()=="PP Catalog. You cannot select this yet.","start menu: greyed PP Catalog says it cannot be picked");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="PP Catalog. You cannot select this yet.","start menu: greyed PP Catalog query");
    lit(5,0); ram[0x096aebec]=4; ram[0x096aec14]=4; a->on_frame(); size_t k=said.size(); ram[0x096aebec]=3; ram[0x096aec14]=3; a->on_frame();
    CHECK(said.size()==k,"start menu: PP Catalog not drawn, silent"); lit(5,0x7e);
    slot(1,12,0xfd); ram[0x096aebec]=1; ram[0x096aec14]=1; a->on_frame(); CHECK(said.back()=="Battle Mode","start menu: slot not the name's length, name alone");
    slot(1,11,0xfd); a->command(oga::Command::WhereAmI); CHECK(said.back()==bh,"start menu: query with the help line");
    // The start menu's manual and notices (addendum 143): the guide's window on this pak's table 1.
    // A notice comes up by itself (state 5, the list's cursor never set up); Start opens the manual.
    { const uint32_t GH=0x08b84b4c, W=0x09701640, WC=W+0x10a0, T1=P+0x3000; uint32_t o1=0x80;
      auto put1=[&](int m,uint32_t lead,const char* t){ std::vector<uint32_t> u; if(lead) u.push_back(lead); for(;*t;t++) u.push_back((uint8_t)*t);
        ram[T1+2+2*m]=o1; uint32_t ad=T1+2*o1; ram[ad]=2*(uint32_t)(u.size()+1);
        for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o1+=(uint32_t)u.size()+2; };
      ram[P+0x18]=0x3000; ram[T1]=40;
      put1(0,0,"Start Menu"); put1(1,0x25c6,"Welcome to DISSIDIA 012 FINAL FANTASY!"); put1(3,0x25c6,"PP Catalog Unlocked!"); put1(4,0x25c6,"Modes Unlocked!");
      put1(8,0,"Welcome!"); put1(11,0,"The PP Catalog has been unlocked! Take a look."); put1(12,0,"New modes are open."); put1(13,0,"Try them out.");
      auto rec=[&](uint32_t i,int n,int t,int x){ uint32_t r=W+28*i; ram[r+0x20]=(uint32_t)n; ram[r+0x22]=(uint32_t)t; ram[r+0x24]=(uint32_t)x; ram[r+0x26]=(uint32_t)x+1; };
      rec(0,1,1,8); rec(1,1,3,11); rec(2,2,4,12); rec(3,1,3,11);
      const std::string pp="PP Catalog Unlocked! The PP Catalog has been unlocked! Take a look. Circle to close.";
      auto notice=[&](){ ram[W]=10; ram[W+0xedc]=PH; ram[W+0xee0]=1; ram[W+8]=5; ram[W+0x14]=0; ram[W+0x18]=3; ram[W+0x10ec]=0;
        for(uint32_t i=0;i<0x28;i+=4) ram[WC+i]=0; ram[W+0x10a4]=1; ram[GH]=W; };   // the cursor's row word is the page
      notice(); size_t k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()==pp,"start notice: read as it comes up, the diamond dropped, Circle named");
      a->on_frame(); CHECK(said.size()==k+1,"start notice: no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==pp,"start notice: query reads it");
      ram[0x096aebec]=0; ram[0x096aec14]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"start notice: the main row under it not said");
      ram[W+0x10a4]=2; a->on_frame(); CHECK(said.back()=="Modes Unlocked!, page 1 of 2. New modes are open. Circle to close.","start notice: a notice of two texts");
      ram[W+0x10ec]=1; a->on_frame(); CHECK(said.back()=="Page 2 of 2. Try them out. Circle to close.","start notice: turning its page");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Modes Unlocked!, page 2 of 2. Try them out. Circle to close.","start notice: query on its second text");
      // Closing is the menu's arrival again: the row waits for a submenu as it does then.
      auto settle=[&](){ for(int i=0;i<24;i++) a->on_frame(); };
      ram[W+8]=0; k=said.size(); for(int i=0;i<23;i++) a->on_frame(); CHECK(said.size()==k,"start notice: closing, the row waits");
      a->on_frame(); CHECK(said.size()==k+1 && said.back()==sh,"start notice: closing reads the start menu's row");
      a->on_frame(); CHECK(said.size()==k+1,"start notice: closed, once");
      // Start: the manual's list (the cursor set up), a page, and back.
      ram[W]=15; ram[W+8]=2; ram[W+0x10a4]=1; ram[W+0x10ec]=0; ram[WC]=0xc; ram[WC+4]=0; ram[WC+0xc]=2; ram[WC+0x20]=0; ram[WC+0x24]=2;
      k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Manual, Start Menu. Welcome to DISSIDIA 012 FINAL FANTASY!","start manual: opening names the heading and the topic");
      ram[WC+4]=1; a->on_frame(); CHECK(said.back()=="PP Catalog Unlocked!","start manual: a move on the list");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Start Menu: PP Catalog Unlocked!, 2 of 3","start manual: query on the list");
      ram[W+8]=5; a->on_frame(); CHECK(said.back()=="PP Catalog Unlocked! The PP Catalog has been unlocked! Take a look.","start manual: a topic's page");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Start Menu, PP Catalog Unlocked! The PP Catalog has been unlocked! Take a look.","start manual: query on a page");
      ram[W+8]=2; a->on_frame(); CHECK(said.back()=="PP Catalog Unlocked!","start manual: back on the list");
      ram[0x096aebec]=1; ram[0x096aec14]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"start manual: the main row under it not said");
      ram.erase(GH); settle(); CHECK(said.size()==k+1 && said.back()==bh,"start manual: closing reads the start menu's row");
      // Each guard leaves the notice unread: the menu's row is said again as it goes.
      struct SG { uint32_t at, bad; const char* m; } sg[]={ {W+0xedc,P,"start notice: another file"}, {W+0xee0,2,"start notice: another table"},
        {W+8,2,"start notice: the list's state"}, {WC,4,"start notice: a cursor set up"}, {W+0x18,31,"start notice: too many topics"},
        {W+0x10a4,3,"start notice: a page past the topics"} };
      for(const SG& g: sg){ notice(); a->on_frame(); CHECK(said.back()==pp,g.m); uint32_t keep=ram[g.at]; ram[g.at]=g.bad; settle(); CHECK(said.back()==bh,g.m); ram[g.at]=keep; }
      // A title that is only the diamond: nothing to read.
      put1(5,0x25c6,""); rec(4,1,5,11); notice(); ram[W+0x18]=5; a->on_frame(); CHECK(said.back()==pp,"start notice: before a title of only the diamond");
      ram[W+0x10a4]=4; k=said.size(); a->on_frame(); CHECK(said.size()==k,"start notice: a title of only the diamond, silent");
      ram[W+0x18]=3; settle();
      // With the menu's pak out of reach its row loses its help line too.
      notice(); a->on_frame(); ram[0x096aea74]=0x0a000000; k=said.size(); settle(); CHECK(said.size()==k+1 && said.back()=="Battle Mode","start notice: the menu's pak out of reach"); ram[0x096aea74]=PH;
      notice(); a->on_frame(); ram[W+0x18]=0; k=said.size(); settle(); CHECK(said.size()==k+1 && said.back()==bh,"start notice: no topics");
      ram.erase(GH); a->on_frame(); }
    // Battle Mode's submenu: rows 21 to 23 drawn, the cursor's row again at 32 + k.
    for(int i=2;i<7;i++) lit(i,0);
    ram[0x096aec18]=8; ram[0x096aec1c]=0; ram[0x096aec24]=2; ram[0x096aec44]=0;
    slot(21,21,0xfd); slot(22,20,0xfd); slot(23,11,0xfd); slot(32,21,0xfc); slot(33,20,0); slot(34,11,0);
    k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()==q1,"submenu: opens on its first row with its help line");
    ram[0x096aec1c]=1; ram[0x096aec44]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"submenu: cursor ahead of the drawn row, silent");
    lit(32,0); lit(33,0xfc); a->on_frame(); CHECK(said.size()==k+1 && said.back()==qp,"submenu: next row once drawn");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==qp,"submenu: query reads the submenu's row");
    ram[0x096aec1c]=2; ram[0x096aec44]=2; lit(33,0); lit(32,0xfc); k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()==q1,"submenu: the lit copy is the row under the cursor (Collection's display order)"); lit(32,0); lit(33,0xfc); ram[0x096aec1c]=1; ram[0x096aec44]=1; a->on_frame();
    ram[0x096aec24]=3; k=said.size(); ram[0x096aec1c]=2; ram[0x096aec44]=2; lit(33,0); lit(34,0xfc); a->on_frame();
    CHECK(said.size()==k,"submenu: rows drawn not the bound's count, silent");
    ram[0x096aec24]=2; a->on_frame(); CHECK(said.back()=="Arcade Mode. Use preset or custom characters to run a gauntlet of battles.","submenu: third row");
    // Circle: the submenu's rows go, the cursor words stay; the parent row is said again.
    for(int i=21;i<35;i++) lit(i,0);
    a->on_frame(); CHECK(said.back()==bh,"submenu closed: parent row again");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"submenu closed: once");
    ram[0x096aebec]=0; ram[0x096aec14]=0; a->on_frame(); CHECK(said.back()==sh,"main menu read with the submenu's cursor left in the setup id");
    ram[0x096aec18]=0; ram[0x096aebec]=1; ram[0x096aec14]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"setup id with no submenu words, silent");
    ram[0x096aec18]=8; a->on_frame();
    // A submenu's screen hides the whole menu; back from it, the menu's rows come before the
    // submenu's and the parent row waits for them.
    ram[0x096aec1c]=0; ram[0x096aec44]=0; for(int i=21;i<24;i++) lit(i,0xfd); lit(32,0xfc); a->on_frame();
    for(int i=0;i<35;i++) lit(i,0); k=said.size(); for(int i=0;i<5;i++) a->on_frame(); CHECK(said.size()==k,"submenu's screen: silent");
    lit(0,0xfd); lit(1,0xfd); for(int i=0;i<14;i++) a->on_frame(); CHECK(said.size()==k,"back from the submenu's screen: main row waits");
    for(int i=21;i<24;i++) lit(i,0xfd); lit(32,0xfc); a->on_frame(); CHECK(said.size()==k+1 && said.back()==q1,"back from the submenu's screen: submenu row alone");
    for(int i=21;i<35;i++) lit(i,0); a->on_frame(); CHECK(said.back()==bh,"closed again");
    // Save and Quit: the box at slot 81, its cursor at 0x096aecec (tag 9, bound 1).
    ram[0x096aece8]=9; ram[0x096aecec]=1; ram[0x096aecf4]=1; slot(81,36,0xfd);
    a->on_frame(); CHECK(said.back()=="Save and return to the title screen? No","quit box arrival on No");
    ram[0x096aecec]=0; a->on_frame(); CHECK(said.back()=="Yes","quit box Yes");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Save and return to the title screen? Yes","quit box query");
    ram[0x096aecec]=1; ram[0x096aec14]=1; ram[0x096aebec]=1; ram[SL+4*81]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"quit box closed: the row under it not said again");
    slot(81,30,0xfd); a->on_frame(); CHECK(said.size()==k,"quit box: text not the question's length, silent");
    slot(81,36,0xfd); ram[0x096aece8]=8; a->on_frame(); CHECK(said.size()==k,"quit box: cursor tag not 9, silent");
    ram[0x096aece8]=9; ram[0x096aecf4]=2; a->on_frame(); CHECK(said.size()==k,"quit box: bound not 1, silent");
    // A heap whose arena base is not 0x0968ca40: every menu address follows the arena word.
    { const uint32_t OLD=0x0968ca40u, NEW=0x09700000u, D=NEW-OLD;
      ram[0x096aea78+4*81]=0; ram[0x08b84b28]=NEW;
      std::map<uint32_t,uint32_t> cp; for(auto& e:ram) if(e.first>=OLD+0x22000u && e.first<OLD+0x26000u) cp[e.first+D]=e.second;
      for(auto& e:cp) ram[e.first]=e.second;
      ram[NEW+(0x096aebec-OLD)]=0; ram[NEW+(0x096aec14-OLD)]=0; ram[NEW+(0x096aec1c-OLD)]=0;
      k=said.size(); for(int i=0;i<24;i++) a->on_frame(); CHECK(said.size()==k+1 && said.back()==sh,"start menu: follows a shifted arena base");
      ram[0x08b84b28]=0; }
    ram=saved; a->on_frame(); }
  // Quick Battle's Player Select, CPU Select and battle setup (addendum 96): the select
  // screen's manager at 0x096aeae8 (twice), the setup's at 0x096aeb34, one pak for both.
  { auto saved=ram;
    const uint32_t PH=0x099fb5c0, P=0x096b75c0, S=0x09705540, O=0x097055c0, TO=0x08bf0000, T=0x08a864d0, SV=0x08baed38;
    std::map<int,uint32_t> toff={{0,0x1000},{1,0x3000},{2,0x5000},{3,0x7000},{6,0x9000},{7,0xb000},{12,0xd000}};
    std::map<int,uint32_t> next;
    ram[PH]=P; ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13;
    for(auto& t:toff){ ram[P+0x10+8*t.first]=t.second; ram[P+t.second]=130; next[t.first]=0x100; }
    auto put=[&](int t,int m,const char* s){ uint32_t tb=P+toff[t], off=next[t]; ram[tb+2+2*m]=off; uint32_t ad=tb+2*off, n0=(uint32_t)strlen(s); ram[ad]=2*(n0+1);
      for(uint32_t i=0;i<n0;i++) ram[ad+2+2*i]= s[i]=='~'?0x3000u:(uint8_t)s[i]; ram[ad+2+2*n0]=0; next[t]=off+n0+2; };
    auto drawn=[](const char* s){ uint32_t d=0; for(;*s;s++) if(*s!='\n') d++; return d; };
    auto text=[&](uint32_t at,int i,uint32_t len,bool on){ uint32_t o=TO+0x60*i; ram[at]=o; ram[o+4]=len; ram[o+0x10]=on?0x864au:0x824au; };
    const char* dB="[Mimic]\n~Mimes the attacks of his companions,\n~adding his own special touches.";
    const char* dL="[Paradigm Commando]\n~Uses one of three roles to adapt to\n~the pace of battle.";
    const char* dV="[Adroit Attacker] \n~Keeps opponents on their toes by\n~switching weapons quickly.";
    put(0,0,"Play as this character?"); put(0,1,"Fight against this character?"); put(0,30,"Random"); put(0,29,"Enter Battle");
    put(0,53,"A selectable character is chosen at random."); put(0,15,"Bartz Klauser"); put(0,62,"Lightning"); put(0,61,"Vaan");
    put(2,9,dB); put(2,29,dL); put(2,28,dV); put(6,0,"Normal"); put(7,0,"Set A"); put(7,1,"Set B");
    // The overlay's character table and the save's looks.
    auto ch=[&](int i,int d,int id,int place){ ram[T+12*i+6]=d; ram[T+12*i+8]=id; ram[0x089cbc98+place]=id; ram[SV+0xf58+1912*place+0x774]=1; };
    ch(0,29,31,29); ch(1,28,30,28); ch(10,9,9,8); ram[0x089d712c]=SV; ram[0x08a85b92+2]=0;
    // The screen: its cells (used, key, index), cursor, key, box cursor and state words.
    auto cell=[&](int c,int key,int idx){ uint32_t r=O+0x678+8*c; ram[r]=1; ram[r+2]=key; ram[r+4]=idx; };
    for(int c=0;c<40;c++){ uint32_t r=O+0x678+8*c; ram[r]=0; ram[r+2]=0xffff; ram[r+4]=0xffff; }
    cell(2,0,0); cell(3,1,1); cell(14,10,10); cell(24,20,0xfffe);
    auto st=[&](uint32_t f){ ram[O+0x5ec]=f; ram[O+0x5f0]=f; };
    auto at=[&](uint32_t cur,uint32_t key){ ram[O+0x5fc]=cur; ram[O+0x600]=key; };
    auto sl=[&](int i,uint32_t len,bool on){ text(O+0x594+4*i,i,len,on); };
    ram[0x096aeae8]=S; ram[0x096aeaec]=S; ram[S+0x1c]=0x096aeaf0; ram[S+0x28]=O; ram[0x096aeaf8]=PH; ram[O+0x590]=PH; ram[S+4]=2;
    for(int i=0;i<20;i++) sl(i,5,false);
    sl(0,23,false); sl(2,43,false); sl(4,6,true); sl(5,6,true); sl(6,5,true); sl(7,5,true);
    st(0x2bf1); at(10,10); size_t k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Player Select. Bartz Klauser. Look: Normal. Set A.","quick battle: Player Select arrival with the look and set");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: no repeat");
    at(0,0); a->on_frame(); CHECK(said.back()=="Lightning. Look: Normal. Set A.","quick battle: next character");
    at(1,0); k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: cursor and highlighted cell apart, silent");
    at(1,1); a->on_frame(); CHECK(said.back()=="Vaan. Look: Normal. Set A.","quick battle: cell and cursor agree");
    sl(6,5,false); sl(8,4,true); k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: set not the drawn length, silent");
    sl(8,5,true); a->on_frame(); CHECK(said.back()=="Set B.","quick battle: Select changes the set");
    sl(4,5,true); k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: look not the drawn length, silent");
    a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="Player Select. Vaan. Set B. Adroit Attacker. Keeps opponents on their toes by switching weapons quickly.","quick battle: query adds the description, drops the unmatched look");
    sl(4,6,true); a->on_frame();
    { uint32_t m0=ram[0x096aebe8], m1=ram[0x096aebec], m2=ram[0x096aec14]; ram[0x096aebe8]=8; ram[0x096aebec]=6; ram[0x096aec14]=6; k=said.size();
      for(int i=0;i<30;i++) a->on_frame(); CHECK(said.size()==k,"quick battle: main menu words under the screen, silent"); ram[0x096aebe8]=m0; ram[0x096aebec]=m1; ram[0x096aec14]=m2; }
    // The "?" cell: its key moves first, its line follows.
    st(0x6800); at(0xfffffffeu,20); sl(4,6,false); sl(5,6,false); sl(8,5,false); k=said.size(); a->on_frame();
    CHECK(said.size()==k,"quick battle: random cell before its line, silent");
    sl(2,43,true); a->on_frame(); CHECK(said.back()=="Random. A selectable character is chosen at random.","quick battle: random cell");
    // Cross: the box with the random pick (cursor 0, key still the "?").
    st(0x113f4); at(0,20); sl(2,43,false); sl(0,23,true); sl(1,drawn(dL),true); sl(4,6,true); sl(6,5,true);
    a->on_frame(); CHECK(said.back()=="Lightning. Paradigm Commando. Uses one of three roles to adapt to the pace of battle. Play as this character? Yes","quick battle: box names the pick");
    ram[O+0x604]=1; a->on_frame(); CHECK(said.back()=="No","quick battle: box No");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Lightning. Paradigm Commando. Uses one of three roles to adapt to the pace of battle. Play as this character? No","quick battle: box query");
    ram[O+0x604]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: box cursor out of range, silent"); ram[O+0x604]=1; a->on_frame();
    sl(1,drawn(dL)+1,true); ram[O+0x604]=0; a->on_frame(); CHECK(said.size()==k,"quick battle: description not the drawn length, silent"); sl(1,drawn(dL),true); ram[O+0x604]=1; a->on_frame();
    sl(0,23,false); ram[O+0x604]=0; a->on_frame(); CHECK(said.size()==k,"quick battle: box state without its text, silent"); sl(0,23,true); ram[O+0x604]=1; a->on_frame();
    // Circle: back on the "?" cell, the cursor word keeping the pick.
    st(0x6800); sl(0,23,false); sl(1,drawn(dL),false); sl(4,6,false); sl(6,5,false); sl(2,43,true);
    a->on_frame(); CHECK(said.back()=="Random. A selectable character is chosen at random.","quick battle: box closed, the cell by its key");
    st(0); at(10,10); sl(2,43,false); sl(4,6,true); sl(6,5,true); k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: state word 0 between states, silent");
    // CPU Select (manager +4 = 6): no look or set; its box asks the other question.
    ram[S+4]=6; st(0x2b11); at(1,1); sl(4,6,false); sl(6,5,false); a->on_frame(); CHECK(said.back()=="CPU Select. Vaan.","quick battle: CPU Select arrival");
    st(0x11314); sl(0,29,true); sl(1,drawn(dV),true); ram[O+0x604]=0; a->on_frame();
    CHECK(said.back()=="Vaan. Adroit Attacker. Keeps opponents on their toes by switching weapons quickly. Fight against this character? Yes","quick battle: CPU box");
    st(0x2b11); sl(0,29,false); sl(1,drawn(dV),false); a->on_frame(); CHECK(said.back()=="Vaan.","quick battle: CPU box closed");
    ram[O+0x590]=PH+4; at(0,0); k=said.size(); a->on_frame(); CHECK(said.size()==k,"quick battle: another pak, silent"); ram[O+0x590]=PH;
    ram[S+0x1c]=0; a->on_frame(); CHECK(said.size()==k,"quick battle: manager list not its own, silent"); ram[S+0x1c]=0x096aeaf0;
    ram[0x096aeaec]=S+8; a->on_frame(); CHECK(said.size()==k,"quick battle: manager words apart, silent"); ram[0x096aeaec]=S;
    ram[S+4]=3; a->on_frame(); CHECK(said.size()==k,"quick battle: another manager state, silent"); ram[S+4]=6;
    ram[T+6]=40; a->on_frame(); CHECK(said.size()==k,"quick battle: character number out of range, silent"); ram[T+6]=29;
    a->on_frame(); CHECK(said.back()=="CPU Select. Lightning.","quick battle: back from a state that is not the screen, an arrival");
    // Battle setup: the select manager gone, the setup object at 0x096aeb34.
    ram[0x096aeae8]=0; ram[0x096aeaec]=0;
    const uint32_t S2=0x09705540, D=S2+0x710, OPT=0x08ab2344, OT=0x08ab2000;
    put(1,12,"Old Chaos Shrine"); put(3,0,"Auto"); put(3,17,"Average"); put(3,26,"None");
    ram[0x096aeb34]=S2; ram[0x096aeb38]=S2; ram[0x096aeb44]=PH; ram[S2+0x564]=PH;
    { const uint32_t tm[5]={0,3,1,9,12}; for(int t=0;t<5;t++) ram[0x096aeb3c+0xc+4*t]=tm[t]; }
    ram[S2+0x1df0]=8; ram[S2+0x1df4]=0; ram[S2+0x1e10]=0; ram[S2+0x1e14]=5;
    // Rows by data index: 0 stage, 1 level, 2 type, 3 strength, 5 rules.
    auto opt=[&](int r,int b,int line,int which){ uint32_t t=OT+0x100*r; ram[OPT+8*r]=t; ram[OPT+8*r+4]=8; ram[t+12*b+4]=line; ram[t+12*b+8]=which; };
    auto val=[&](int r,int v,int n,int b,uint32_t len){ ram[D+r]=v; ram[D+6+r]=n; ram[D+0x11+64*r+v]=b; text(S2+0x4d8+4*r,40+r,len,true); };
    opt(0,0,30,0); opt(0,1,12,2); opt(1,0,0,1); opt(3,4,17,1); opt(5,0,26,1);
    val(0,0,15,0,6); val(1,0,2,0,4); val(3,4,9,4,7); val(5,0,6,0,4);
    { const char* rn="Official"; for(int i=0;rn[i];i++) ram[D+0x194+2*i]=(uint8_t)rn[i]; ram[D+0x194+16]=0; }
    a->on_frame(); CHECK(said.back()=="Enter Battle.","battle setup: arrival on Enter Battle");
    ram[S2+0x1df4]=1; a->on_frame(); CHECK(said.back()=="Stage: Random, 1 of 15.","battle setup: stage row");
    val(0,1,15,1,15); k=said.size(); a->on_frame(); CHECK(said.size()==k,"battle setup: value not the drawn length, silent");
    val(0,1,15,1,16); a->on_frame(); CHECK(said.back()=="Old Chaos Shrine, 2 of 15.","battle setup: value change");
    ram[S2+0x1df4]=2; a->on_frame(); CHECK(said.back()=="Strength (CPU): Average, 5 of 9.","battle setup: strength row");
    ram[S2+0x1df4]=3; a->on_frame(); CHECK(said.back()=="Level (CPU): Auto, 1 of 2.","battle setup: level row");
    val(1,1,2,1,2); k=said.size(); a->on_frame(); CHECK(said.size()==k,"battle setup: level number not the drawn length, silent");
    val(1,1,2,1,1); a->on_frame(); CHECK(said.back()=="1, 2 of 2.","battle setup: level past Auto is its number");
    ram[S2+0x1df4]=5; a->on_frame(); CHECK(said.back()=="Rules: None, 1 of 6.","battle setup: rules row");
    val(5,1,6,1,8); a->on_frame(); CHECK(said.back()=="Official, 2 of 6.","battle setup: a rule set's own name");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Rules: Official, 2 of 6.","battle setup: query");
    val(5,0,6,0,4); a->on_frame(); CHECK(said.back()=="None, 1 of 6.","battle setup: back to no rules");
    val(5,1,6,1,9); k=said.size(); a->on_frame(); CHECK(said.size()==k,"battle setup: rule set name not the drawn length, silent");
    val(5,1,6,1,8); a->on_frame(); CHECK(said.back()=="Official, 2 of 6.","battle setup: rule set name once drawn"); k=said.size();
    val(5,6,6,1,8); a->on_frame(); CHECK(said.size()==k,"battle setup: value past the count, silent"); val(5,1,6,1,8);
    ram[S2+0x1e14]=4; ram[S2+0x1df4]=1; a->on_frame(); CHECK(said.size()==k,"battle setup: row widget not 6 rows, silent"); ram[S2+0x1e14]=5; ram[S2+0x1df4]=5;
    ram[0x096aeb38]=S2+8; ram[S2+0x1df4]=1; a->on_frame(); CHECK(said.size()==k,"battle setup: manager words apart, silent"); ram[0x096aeb38]=S2; ram[S2+0x1df4]=5;
    ram[S2+0x564]=0; ram[S2+0x1df4]=1; a->on_frame(); CHECK(said.size()==k,"battle setup: object without the pak, silent"); ram[S2+0x564]=PH;
    a->on_frame(); CHECK(said.back()=="Stage: Old Chaos Shrine, 2 of 15.","battle setup: back on the stage row");
    ram=saved; a->on_frame(); }
  // Quick Battle (Party) (addendum 104): the party list, the member slots and their grid, and
  // Job Bonus Settings, one object at 0x096aeb6c (twice) with the pak at +0x714.
  { auto saved=ram;
    const uint32_t PH=0x099fb5c0, P=0x096b75c0, PO=0x09705540, E=PO+0xa80, S=0x09720000, G=0x09722000, J=0x09706880, T=0x08a864d0, SV=0x08baed38, TO=0x08bf0000;
    std::map<int,uint32_t> toff={{0,0x1000},{1,0xb000},{2,0x3000},{3,0xd000},{8,0x5000},{9,0x7000},{10,0x9000}};
    std::map<int,uint32_t> next;
    ram[PH]=P; ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13;
    for(auto& t:toff){ ram[P+0x10+8*t.first]=t.second; ram[P+t.second]=130; next[t.first]=0x100; }
    // '#' is the Cross button's icon, '$' Square's.
    auto put=[&](int t,int m,const char* s){ uint32_t tb=P+toff[t], off=next[t]; ram[tb+2+2*m]=off; uint32_t ad=tb+2*off, u=0;
      for(const char* c=s;*c;c++){ if(*c=='#'||*c=='$'){ ram[ad+2+2*u++]=0x1e; ram[ad+2+2*u++]=*c=='#'?0x8001u:0x3001u; } else ram[ad+2+2*u++]=*c=='~'?0x3000u:(uint8_t)*c; }
      ram[ad]=2*(u+1); ram[ad+2+2*u]=0; next[t]=off+u+2; };
    put(0,62,"Lightning"); put(0,61,"Vaan"); put(0,30,"Random");
    put(0,105,"Please choose a member."); put(0,106,"Create a party to fight.\n*Set CPU strength on the next screen.");
    put(0,54,"#: One slot random\n$: All Random"); put(0,56,"#: Reset highlighted slot\n$: Reset all slots");
    put(2,29,"[Paradigm Commando]\n~Uses one of three roles.");
    put(8,3,"Undecided"); for(int i=0;i<5;i++){ char nm[16]; snprintf(nm,sizeof nm,"Party %c",'A'+i); put(8,4+i,nm); }
    put(8,9,"Load party edit menu"); put(8,10,"OK"); put(8,21,"Job Bonus Settings");
    put(9,0,"Freelancer"); put(9,1,"Warrior"); put(9,2,"Monk"); put(9,15,"Sage"); put(9,16,"Extra");
    put(10,0,"FL: No Bonus Effects"); put(10,1,"WR: ATK +3."); put(10,15,"SG: Clear Story Mode to unlock.");
    auto ch=[&](int i,int d,int id){ ram[T+12*i+6]=d; ram[T+12*i+8]=id; };
    ch(0,29,31); ch(1,28,30); ram[0x089d712c]=SV;
    // A party in the save's layout: used, count, the name and five members {id, job}.
    auto party=[&](uint32_t r,uint32_t used,const char* nm,std::vector<std::pair<uint32_t,int>> m){
      ram[r]=used; ram[r+2]=(uint32_t)m.size(); for(uint32_t i=0;i<14;i++) ram[r+4+2*i]=0;
      for(uint32_t i=0;nm[i];i++) ram[r+4+2*i]=(uint8_t)nm[i];
      for(uint32_t i=0;i<5;i++){ ram[r+0x20+8*i]= i<m.size()?m[i].first:0; ram[r+0x24+8*i]= i<m.size()?(uint32_t)m[i].second:0xffffffffu; } };
    const uint32_t PA=SV+0x3e75c;
    party(PA,0,"",{}); party(PA+0x48,1,"Team",{{31,0},{30,-1}}); party(PA+0x90,1,"",{{30,15}});
    ram[0x096aeb6c]=PO; ram[0x096aeb70]=PO; ram[PO+0x714]=PH; ram[PO+0x718]=8; ram[PO+0x71c]=7; ram[PO+0x720]=9; ram[PO+0x724]=10; ram[PO+0x728]=0; ram[PO+0x72c]=2; ram[PO+0x730]=6;
    ram[PO+4]=2; ram[PO+0x740]=0; size_t k=said.size(); a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="Quick Battle (Party). Party A. Load party edit menu.","party: list arrival on an empty party");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: no repeat");
    ram[PO+0x740]=1; a->on_frame(); CHECK(said.back()=="Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party: a named party with its members and jobs");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Quick Battle (Party). Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided. Triangle: Edit Party.","party: query names Triangle");
    ram[PO+0x740]=2; a->on_frame(); CHECK(said.back()=="Party C. 1st Vaan, Sage.","party: no name, the default");
    for(uint32_t i=0;i<14;i++) ram[PA+0x90+4+2*i]='X'; a->on_frame(); CHECK(said.back()=="Party C. 1st Vaan, Sage.","party: a name with no end, the default");
    ram[PA+0x90+4]=7; ram[PA+0x90+6]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: a control unit in the name, the default (no change)");
    ram[PA+0x90+4]='R'; a->on_frame(); CHECK(said.back()=="R. 1st Vaan, Sage.","party: one-letter name");
    ram[PA+0x90+2]=6; a->on_frame(); CHECK(said.back()=="R. Load party edit menu.","party: more than five members reads as none");
    ram[PA+0x90+2]=1; ram[PA+0x90+0x20]=29; a->on_frame(); CHECK(said.back()=="R.","party: a member not in the table is skipped");
    ram[PA+0x90+0x20]=30; a->on_frame();
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Quick Battle (Party). R. 1st Vaan, Sage. Triangle: Edit Party.","party: query on a party with members");
    ram[PO+0x740]=0; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Quick Battle (Party). Party A. Load party edit menu.","party: query on an empty party, no Triangle");
    ram[PO+0x740]=5; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: cursor out of range, silent");
    ram[PO+0x740]=1; ram[0x096aeb70]=PO+8; a->on_frame(); CHECK(said.size()==k,"party: words apart, silent");
    ram[0x096aeb74]=PO; ram[0x096aeb78]=PO; a->on_frame(); CHECK(said.back()=="Quick Battle (Party). Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party: the second pair, an arrival");
    ram[0x096aeb74]=0; ram[0x096aeb78]=0; ram[0x096aeb70]=PO;
    // Each guard on its own, with the cursor moved so a missed guard would speak.
    ram[PO+0x740]=2; ram[PO+0x720]=8; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: other jobs table, silent"); ram[PO+0x720]=9;
    ram[PO+0x718]=7; a->on_frame(); CHECK(said.size()==k,"party: other labels table, silent"); ram[PO+0x718]=8;
    ram[PO+0x724]=9; a->on_frame(); CHECK(said.size()==k,"party: other help table, silent"); ram[PO+0x724]=10;
    ram[PO+0x71c]=1; a->on_frame(); CHECK(said.size()==k,"party: other sets table, silent"); ram[PO+0x71c]=7;
    ram[PO+0x728]=6; a->on_frame(); CHECK(said.size()==k,"party: other names table, silent"); ram[PO+0x728]=0;
    ram[PO+0x72c]=5; a->on_frame(); CHECK(said.size()==k,"party: other descriptions table, silent"); ram[PO+0x72c]=2;
    ram[PO+0x730]=4; a->on_frame(); CHECK(said.size()==k,"party: other looks table, silent"); ram[PO+0x730]=6;
    ram[PO+0x714]=PH+4; a->on_frame(); CHECK(said.size()==k,"party: no pak, silent"); ram[PO+0x714]=PH; ram[PO+0x740]=1;
    a->on_frame(); CHECK(said.back()=="Quick Battle (Party). Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party: back");
    // Editing Party B: Player Select's slots, the edit copy at +0x10ac.
    const uint32_t RC=PO+0x10ac;
    party(RC,1,"",{}); ram[PO+4]=0xa; ram[PO+0x704]=E; ram[PO+0x708]=E; ram[E+4]=2; ram[PO+0x10f8]=0;
    ram[PO+0x1140]=S; ram[PO+0x1144]=S; ram[S+4]=0xa; ram[S+0x28]=G;
    a->on_frame(); CHECK(said.back()=="Player Select. Please choose a member. 1st: empty.","party: Player Select arrival");
    ram[PO+0x708]=E+4; k=said.size(); ram[PO+0x10f8]=5; a->on_frame(); CHECK(said.size()==k,"party: edit words apart, silent"); ram[PO+0x708]=E;
    ram[PO+0x704]=E+4; ram[PO+0x708]=E+4; a->on_frame(); CHECK(said.size()==k,"party: edit words not the edit object, silent"); ram[PO+0x708]=E;
    a->on_frame(); CHECK(said.size()==k,"party: first edit word not the edit object, silent"); ram[PO+0x704]=E;
    ram[PO+0x1144]=0; a->on_frame(); CHECK(said.size()==k,"party: select manager words apart, silent"); ram[PO+0x1144]=S;
    ram[S+4]=0xc; a->on_frame(); CHECK(said.size()==k,"party: select manager in another state, silent"); ram[S+4]=0xa;
    ram[PO+0x10f8]=6; a->on_frame(); CHECK(said.size()==k,"party: slot out of range, silent");
    ram[PO+0x10f8]=5; a->on_frame(); CHECK(said.back()=="OK.","party: the slots' OK");
    ram[PO+0x10f8]=0; a->on_frame(); CHECK(said.back()=="1st: empty.","party: back to 1st");
    // The grid: an object of Quick Battle's select screen.
    for(int c=0;c<40;c++){ uint32_t r=G+0x678+8*c; ram[r]=0; ram[r+2]=0xffff; ram[r+4]=0xffff; }
    auto cell=[&](int c,int key,int idx){ uint32_t r=G+0x678+8*c; ram[r]=1; ram[r+2]=key; ram[r+4]=idx; };
    cell(2,0,0); cell(3,1,1); cell(24,20,0xfffe); cell(25,21,0xfffd);
    auto gst=[&](uint32_t f){ ram[G+0x5ec]=f; ram[G+0x5f0]=f; };
    auto gat=[&](uint32_t cur,uint32_t key){ ram[G+0x5fc]=cur; ram[G+0x600]=key; };
    auto help=[&](uint32_t len){ uint32_t o=TO; ram[G+0x594+8]=o; ram[o+4]=len; };
    ram[G+0x590]=PH; gst(0x2b11); gat(0,0); ram[E+4]=4; a->on_frame(); CHECK(said.back()=="Lightning.","party: grid, the character under the cursor");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Select, 1st. Lightning. Paradigm Commando. Uses one of three roles.","party: grid query names the slot and the description");
    gat(1,0); k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: grid cursor and cell apart, silent");
    gat(1,1); a->on_frame(); CHECK(said.back()=="Vaan.","party: grid next character");
    k=said.size(); gst(0x113f4); gat(0,0); a->on_frame(); CHECK(said.size()==k,"party: grid box up, silent");
    a->on_frame(); CHECK(said.size()==k,"party: grid box, still silent");
    gst(0x2b11); gat(0xfffe,20); help(17); k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: random cell, help not the drawn length, silent");
    help(31); a->on_frame(); CHECK(said.back()=="Random. Cross: One slot random, Square: All Random.","party: the random cell and its buttons");
    gat(0xfffd,21); k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: reset cell, help not its drawn length, silent");
    help(43); a->on_frame(); CHECK(said.back()=="Reset. Cross: Reset highlighted slot, Square: Reset all slots.","party: the reset cell and its buttons");
    ram[G+0x590]=PH+4; gat(0,0); k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: grid with another pak, silent"); ram[G+0x590]=PH;
    a->on_frame(); CHECK(said.back()=="Lightning.","party: grid back");
    // Picked: the slots again, without their heading.
    ram[RC+2]=1; ram[RC+0x20]=31; ram[RC+0x24]=0; ram[E+4]=2; a->on_frame(); CHECK(said.back()=="1st: Lightning.","party: back on the slots, the pick");
    ram[PO+0x10f8]=1; a->on_frame(); CHECK(said.back()=="2nd: empty.","party: 2nd slot");
    ram[PO+0x10f8]=0; a->on_frame(); ram[RC+0x28]=29; ram[PO+0x10f8]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: a member not in the table, silent"); ram[RC+0x28]=0; a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="2nd: empty.","party: 2nd slot again");
    // CPU Select: its help without the asterisk.
    ram[S+4]=0xb; ram[PO+0x10f8]=0; party(RC,1,"",{}); a->on_frame();
    CHECK(said.back()=="CPU Select. Create a party to fight. Set CPU strength on the next screen. 1st: empty.","party: CPU Select arrival");
    ram[E+4]=4; gat(1,1); a->on_frame(); CHECK(said.back()=="Vaan.","party: CPU grid");
    a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("CPU Select, 1st. Vaan.",0)==0,"party: CPU grid query");
    ram[E+4]=2; a->on_frame(); CHECK(said.back()=="1st: empty.","party: CPU grid closed, no heading");
    // Job Bonus Settings: its own copy of the party at +0x8a0.
    ram[S+4]=0xa; party(RC,1,"",{{31,0}}); party(J+0x8a0,1,"",{{31,0}});
    ram[E+4]=8; ram[PO+0xfa4]=J; ram[PO+0xfa8]=J; ram[J+4]=2; ram[J+0x8ec]=0; a->on_frame();
    CHECK(said.back()=="Job Bonus Settings. 1st Lightning: Freelancer. FL: No Bonus Effects.","party: Job Bonus Settings arrival");
    ram[J+0x8ec]=5; a->on_frame(); CHECK(said.back()=="OK.","party: jobs' OK");
    ram[J+0x8c8]=30; ram[J+0x8ec]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: job row past the members, silent"); ram[J+0x8c8]=0;
    ram[J+0x8ec]=0; ram[PO+0xfa8]=0; a->on_frame(); CHECK(said.size()==k,"party: jobs words apart, silent"); ram[PO+0xfa8]=J;
    ram[J+4]=4; a->on_frame(); CHECK(said.size()==k,"party: jobs in another state, silent");
    ram[J+4]=3; ram[J+0x938]=0; ram[J+0x964]=1; a->on_frame(); CHECK(said.back()=="Warrior. WR: ATK +3.","party: the job grid, no heading, one full stop");
    ram[J+0x938]=7; ram[J+0x964]=1; a->on_frame(); CHECK(said.back()=="Sage. SG: Clear Story Mode to unlock.","party: the last job");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Job Bonus Settings, 1st Lightning. Sage. SG: Clear Story Mode to unlock.","party: job grid query names the member");
    ram[J+0x938]=8; ram[J+0x964]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: job row out of range, silent");
    ram[J+0x938]=0; ram[J+0x964]=2; a->on_frame(); CHECK(said.size()==k,"party: job column out of range, silent");
    // A pick lands in the job screen's copy at once; the edit copy waits for OK.
    ram[J+0x964]=1; a->on_frame(); ram[J+0x8c4]=1; ram[J+4]=2; a->on_frame();
    CHECK(said.back()=="1st Lightning: Warrior. WR: ATK +3.","party: back from the job grid, the picked job, no heading");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Job Bonus Settings. 1st Lightning: Warrior. WR: ATK +3.","party: jobs query");
    // Done: the list again, without its heading.
    ram[PO+4]=2; ram[PO+0x740]=0; a->on_frame(); CHECK(said.back()=="Party A. Load party edit menu.","party: back on the list, no heading");
    ram[PO+4]=5; ram[PO+0x740]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: another state, silent"); ram[PO+0x740]=0;
    ram[0x096aeb6c]=0; ram[0x096aeb70]=0; a->on_frame(); ram[PO+4]=2; ram[0x096aeb6c]=PO; ram[0x096aeb70]=PO; a->on_frame();
    CHECK(said.back()=="Quick Battle (Party). Party A. Load party edit menu.","party: gone and back, the heading again");
    a->detach(); CHECK(a->attach(&h),"party: attach again"); k=said.size(); a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="Quick Battle (Party). Party A. Load party edit menu.","party: after attaching again, the heading again");
    // Party Settings (Data Config, addendum 111): the same object held at 0x096ae5d0 with Data
    // Config's own tables (labels 0, sets 1, jobs 2, job help 3, looks 4, descriptions 5, names
    // 6), its Edit Party menu (P+4 3), Delete Party box (5) and Change Name keyboard (4).
    { const uint32_t PH2=0x099fb600, P2=0x09760000;
      std::map<int,uint32_t> t2={{0,0x1000},{1,0x3000},{2,0x5000},{3,0x7000},{4,0x9000},{5,0xb000},{6,0xd000}};
      std::map<int,uint32_t> n2;
      ram[PH2]=P2; ram[P2]=0x7373656d; ram[P2+4]=0x6b617020; ram[P2+0xa]=13;
      for(auto& t:t2){ ram[P2+0x10+8*t.first]=t.second; ram[P2+t.second]=130; n2[t.first]=0x100; }
      auto put2=[&](int t,int m,const char* s){ uint32_t tb=P2+t2[t], off=n2[t]; ram[tb+2+2*m]=off; uint32_t ad=tb+2*off, u=0;
        for(const char* c=s;*c;c++){ if(*c=='#'||*c=='$'){ ram[ad+2+2*u++]=0x1e; ram[ad+2+2*u++]=*c=='#'?0x8001u:0x3001u; } else ram[ad+2+2*u++]=*c=='~'?0x3000u:(uint8_t)*c; }
        ram[ad]=2*(u+1); ram[ad+2+2*u]=0; n2[t]=off+u+2; };
      put2(0,0,"Edit Party"); put2(0,1,"Change Name"); put2(0,2,"Delete Party"); put2(0,14,"Do you wish to delete this party?");
      put2(0,3,"Undecided"); for(int i=0;i<5;i++){ char nm[16]; snprintf(nm,sizeof nm,"Party %c",'A'+i); put2(0,4+i,nm); }
      put2(0,9,"Load party edit menu"); put2(6,62,"Lightning"); put2(6,61,"Vaan"); put2(2,0,"Freelancer"); put2(2,15,"Sage");
      put2(6,105,"Please choose a member."); put2(6,30,"Random"); put2(6,54,"#: One slot random\n$: All Random"); put2(5,29,"[Paradigm Commando]\n~Uses one of three roles.");
      put2(1,0,"Set A"); put2(0,21,"Job Bonus Settings"); put2(3,0,"FL: No Bonus Effects");
      auto dct=[&](uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f,uint32_t g){ ram[PO+0x718]=a; ram[PO+0x71c]=b; ram[PO+0x720]=c; ram[PO+0x724]=d; ram[PO+0x728]=e; ram[PO+0x72c]=f; ram[PO+0x730]=g; };
      ram[0x096aeb6c]=0; ram[0x096aeb70]=0; a->on_frame();
      ram[0x096ae5d0]=PO; ram[0x096ae5d4]=PO; ram[PO+0x714]=PH2; dct(0,1,2,3,6,5,4);
      ram[PO+4]=2; ram[PO+0x740]=1; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Party Settings. Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party settings: list arrival with its own tables");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Party Settings. Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party settings: query names no Triangle");
      // Each table in Quick Battle's place, or Quick Battle's map at this hold, reads as no party screen.
      ram[PO+0x740]=0; k=said.size();
      const uint32_t dcm[7]={0,1,2,3,6,5,4};
      for(int i=0;i<7;i++){ ram[PO+0x718+4*i]=dcm[i]+7; a->on_frame(); CHECK(said.size()==k,"party settings: a table not its own, silent"); ram[PO+0x718+4*i]=dcm[i]; }
      ram[PO+0x714]=PH; dct(8,7,9,10,0,2,6); a->on_frame(); CHECK(said.size()==k,"party settings: Quick Battle's tables at this hold, silent");
      ram[0x096ae5d0]=0; ram[0x096ae5d4]=0; ram[0x096aeb6c]=PO; ram[0x096aeb70]=PO; ram[PO+0x714]=PH2; dct(0,1,2,3,6,5,4);
      a->on_frame(); CHECK(said.size()==k,"party settings: its tables at Quick Battle's hold, silent");
      ram[0x096aeb6c]=0; ram[0x096aeb70]=0; ram[0x096ae5d0]=PO; ram[0x096ae5d4]=PO+8; a->on_frame(); CHECK(said.size()==k,"party settings: words apart, silent");
      ram[0x096ae5d4]=PO; a->on_frame(); CHECK(said.back()=="Party Settings. Party A. Load party edit menu.","party settings: back, the heading again");
      // Player Select, its grid and Job Bonus Settings read Data Config's tables.
      party(RC,1,"",{}); ram[PO+4]=0xa; ram[PO+0x704]=E; ram[PO+0x708]=E; ram[E+4]=2; ram[PO+0x10f8]=0; ram[S+4]=0xa; ram[S+0x28]=G;
      a->on_frame(); CHECK(said.back()=="Player Select. Please choose a member. 1st: empty.","party settings: Player Select arrival");
      ram[G+0x590]=PH2; gst(0x2b11); gat(0,0); ram[E+4]=4; a->on_frame(); CHECK(said.back()=="Lightning.","party settings: grid, the character");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Select, 1st. Lightning. Paradigm Commando. Uses one of three roles.","party settings: grid query, the description");
      { uint32_t o=TO+0x400; ram[G+0x594+4*6]=o; ram[o+4]=5; ram[o+0x10]=0x864au; } gat(1,1); a->on_frame(); gat(0,0); a->on_frame();
      CHECK(said.back()=="Lightning. Set A.","party settings: grid, the set");
      { uint32_t o=TO+0x400; ram[o+0x10]=0x824au; } gat(0xfffe,20); help(31); a->on_frame(); CHECK(said.back()=="Random. Cross: One slot random, Square: All Random.","party settings: the random cell and its buttons");
      ram[S+4]=0xa; party(RC,1,"",{{31,0}}); party(J+0x8a0,1,"",{{31,0}}); ram[E+4]=8; ram[PO+0xfa4]=J; ram[PO+0xfa8]=J; ram[J+4]=2; ram[J+0x8ec]=0; ram[J+0x8c4]=0; a->on_frame();
      CHECK(said.back()=="Job Bonus Settings. 1st Lightning: Freelancer. FL: No Bonus Effects.","party settings: Job Bonus Settings arrival");
      ram[PO+4]=2; ram[PO+0x740]=0; a->on_frame(); CHECK(said.back()=="Party A. Load party edit menu.","party settings: back on the list");
      // The Edit Party menu.
      const uint32_t W=PO+0x744, B=PO+0x86c;
      ram[PO+0x740]=1; a->on_frame(); ram[W]=8; ram[W+4]=0; ram[W+12]=2; ram[PO+4]=3; a->on_frame();
      CHECK(said.back()=="Edit Party.","party settings: the menu, its row");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Party Settings. Team. Edit Party, 1 of 3.","party settings: menu query names the party");
      ram[W+4]=2; a->on_frame(); CHECK(said.back()=="Delete Party.","party settings: menu, Delete Party");
      ram[W+4]=3; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party settings: menu row out of range, silent");
      ram[W+4]=1; ram[W]=9; a->on_frame(); CHECK(said.size()==k,"party settings: menu widget of another kind, silent");
      ram[W]=8; ram[W+12]=1; a->on_frame(); CHECK(said.size()==k,"party settings: menu widget with another count, silent"); ram[W+12]=2;
      a->on_frame(); CHECK(said.back()=="Change Name.","party settings: menu, Change Name");
      // Delete Party's box: No first; No goes back to the menu, Yes to the list.
      ram[W+4]=2; a->on_frame(); ram[B]=9; ram[B+4]=1; ram[B+12]=1; ram[PO+4]=5; a->on_frame();
      CHECK(said.back()=="Do you wish to delete this party? No.","party settings: delete box arrival on No");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Do you wish to delete this party? No.","party settings: delete box query");
      ram[B+4]=0; a->on_frame(); CHECK(said.back()=="Yes.","party settings: delete box, Yes");
      ram[B+4]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party settings: box answer out of range, silent");
      ram[B+4]=1; ram[B]=8; a->on_frame(); CHECK(said.size()==k,"party settings: box of another kind, silent"); ram[B]=9;
      ram[B+12]=2; a->on_frame(); CHECK(said.size()==k,"party settings: box with another count, silent"); ram[B+12]=1;
      a->on_frame(); CHECK(said.back()=="No.","party settings: delete box, No");
      ram[PO+4]=3; a->on_frame(); a->detach(); CHECK(a->attach(&h),"party settings: attach again"); k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Delete Party.","party settings: attaching again forgets the wait");
      ram[PO+4]=5; a->on_frame();
      ram[PO+4]=3; k=said.size(); for(int i=0;i<8;i++) a->on_frame(); CHECK(said.size()==k,"party settings: the menu waits after the box");
      a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Delete Party.","party settings: still the menu, its row");
      ram[PO+4]=5; ram[B+4]=0; a->on_frame(); ram[PO+4]=3; a->on_frame(); ram[PO+4]=2; party(PA+0x48,0,"",{}); k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Party B. Load party edit menu.","party settings: Yes, the list with the party gone and no menu row");
      party(PA+0x48,1,"Team",{{31,0},{30,-1}});
      // Change Name: the PSP's notice and then its keyboard, the party's name in the request.
      const uint32_t O=PO+0x7dc, D=PO+0x81c, TX=PO+0x770;
      ram[PO+4]=3; ram[W+4]=1; a->on_frame(); a->on_frame();
      ram[O]=0x40; ram[O+0x30]=1; ram[O+0x34]=D; ram[D+0x10]=0x4|0x8|0x10000|0x20000; ram[D+0x20]=0; ram[D+0x28]=0; ram[PO+4]=4; k=said.size(); a->on_frame();
      CHECK(said.size()==k,"party settings: the notice before the keyboard, silent here");
      a->command(oga::Command::WhereAmI); CHECK(!said.back().empty()&&said.back().rfind("Party",0)!=0,"party settings: the notice's query is not the party's");
      { const char* nm="Team"; for(int i=0;nm[i];i++) ram[TX+2*i]=(uint8_t)nm[i]; ram[TX+8]=0; }
      ram[D+0x20]=TX; ram[D+0x28]=TX; a->on_frame(); CHECK(said.back()=="Party Name Entry. Name T e a m. On 1.","party settings: the keyboard reads the party's name");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Party Name Entry. Name T e a m. On 1, row 1, column 1. Start to finish.","party settings: keyboard query");
      a->command(oga::Command::OskNextLang); CHECK(said.back()=="Russian. 1.","party settings: the request's input type decides the keyboards");
      a->command(oga::Command::OskNextLang); CHECK(said.back()=="English. 1.","party settings: and back to English");
      ram[TX+8]='2'; ram[TX+10]=0; a->on_frame(); CHECK(said.back()=="2. Name T e a m 2.","party settings: a typed character");
      // Each guard breaks the keyboard on its own: mending it brings the keyboard back anew.
      const std::string again="Party Name Entry. Name T e a m 2. On 1.";
      auto guard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; a->on_frame(); ram[ad]=was; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before+1&&said.back()==again,what); };
      guard(D+0x20,TX+2,"party settings: keyboard text read elsewhere, not the keyboard");
      guard(D+0x28,TX+2,"party settings: keyboard text written elsewhere, not the keyboard");
      guard(O+0x34,D+4,"party settings: request field elsewhere, not the keyboard");
      guard(O+0x30,2,"party settings: two fields, not the keyboard");
      guard(O,0x44,"party settings: another request size, not the keyboard");
      guard(PO+0x718,8,"party settings: another labels table, not the keyboard");
      for(uint32_t i=0;i<14;i++) ram[PA+0x48+4+2*i]=0; { const char* nm="Team2"; for(int i=0;nm[i];i++) ram[PA+0x48+4+2*i]=(uint8_t)nm[i]; }
      ram[PO+4]=3; a->on_frame(); CHECK(said.back()=="Team2. Change Name.","party settings: back from the keyboard, the new name and the row");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Party Settings. Team2. Change Name, 2 of 3.","party settings: the request left behind is not the keyboard on the menu");
      ram[PO+4]=2; a->on_frame(); CHECK(said.back()=="Team2. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party settings: the list with the new name");
      party(PA+0x48,1,"Team",{{31,0},{30,-1}});
      ram[0x096ae5d0]=0; ram[0x096ae5d4]=0; ram[PO+0x714]=PH; dct(8,7,9,10,0,2,6); ram[PO+4]=2; ram[0x096aeb6c]=PO; ram[0x096aeb70]=PO; a->on_frame(); CHECK(said.back()=="Team. 1st Lightning, Freelancer. 2nd Vaan, Undecided.","party: Quick Battle's tables again, its list");
      // Quick Battle's object has no menu, box or keyboard of its own: its states 3 to 5 with
      // those words left in place read as no party screen.
      put(8,1,"Change Name"); ram[W+4]=1; ram[PO+4]=3; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: Quick Battle in state 3, silent");
      ram[PO+4]=5; a->on_frame(); CHECK(said.size()==k,"party: Quick Battle in state 5, silent");
      ram[PO+4]=4; a->on_frame(); CHECK(said.size()==k,"party: Quick Battle in state 4, silent");
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Party Name Entry",0)!=0,"party: Quick Battle in state 4 is not the keyboard");
      k=said.size(); ram[PO+4]=2; a->on_frame(); CHECK(said.size()==k,"party: back from those states on the same row, nothing new");
      ram[PO+0x740]=0; a->on_frame(); CHECK(said.back()=="Party A. Load party edit menu.","party: the list still reads"); }
    // The battle setup after CPU Select (addendum 105): one object at 0x096b6200 (twice), the
    // pak at +0x64c, a block of settings for each match 0x16dc apart from +0xa58.
    { const uint32_t SS=0x09730000, FW=0x09738000, OPT=0x08ab2344, OT=0x08ab2000, MB=0x16dc;
      put(0,29,"Enter Battle"); put(0,99,"Tournament"); put(0,100,"Round-Robin"); put(0,101,"A mode where the same character battles"); put(1,12,"Old Chaos Shrine"); put(3,17,"Average");
      auto opt=[&](int r,int b,int line,int which){ uint32_t t=OT+0x100*r; ram[OPT+8*r]=t; ram[OPT+8*r+4]=8; ram[t+12*b+4]=line; ram[t+12*b+8]=which; };
      opt(0,0,30,0); opt(0,1,12,2); opt(3,4,17,1);
      auto txt=[&](uint32_t at,int i,uint32_t len){ uint32_t o=TO+0x800+0x20*i; ram[at]=o; ram[o+4]=len; };
      // Match m's settings: value v of row r, its count n, option b at v.
      auto mval=[&](int m,int r,int v,int n,int b){ uint32_t d=SS+0xa58+MB*m; ram[d+r]=v; ram[d+6+r]=n; ram[d+0x11+64*r+v]=b; };
      for(int m=0;m<5;m++){ mval(m,0,0,15,0); ram[SS+0xa58+MB*m+0x12]=1; ram[SS+0x1fdc+MB*m]=0; }
      auto row=[&](int m,uint32_t len){ if(len) txt(SS+0x52c+4*m,m,len); else ram[SS+0x52c+4*m]=0; };
      row(0,6); row(1,6); row(2,0); row(3,0); row(4,0);
      party(SS+0x768,1,"",{{30,0},{31,1}}); party(SS+0x894,0,"",{{31,0}});
      const uint32_t tb[6]={0,3,1,9,12,11}; for(int i=0;i<6;i++) ram[SS+0x650+4*i]=tb[i];
      ram[SS+0x64c]=PH; ram[SS+4]=2; ram[SS+0x7ca4]=FW; ram[FW]=0;
      ram[SS+0x5a4]=5; ram[SS+0x5c0]=0; ram[SS+0x5c4]=5; ram[SS+0x5d0]=0; ram[SS+0x5ec]=0xffffffffu; ram[SS+0x5f0]=0xffffffffu;
      ram[0x096aeb6c]=0; ram[0x096aeb70]=0; a->on_frame();
      ram[0x096b6200]=SS; ram[0x096b6204]=SS; size_t k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Quick Battle (Party). Tournament. Enter Battle.","party setup: arrival on Enter Battle");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: no repeat");
      ram[SS+0x5a4]=0; a->on_frame(); CHECK(said.back()=="1st: Vaan, Freelancer, against Lightning. Stage: Random.","party setup: a match, both members");
      ram[SS+0x1fdc+MB]=1; row(1,16); ram[SS+0x5a4]=1; a->on_frame(); CHECK(said.back()=="2nd: Lightning, Warrior. Stage: Old Chaos Shrine.","party setup: a player member alone, the match's own stage");
      ram[SS+0x5a4]=0; a->on_frame(); row(1,15); ram[SS+0x5a4]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: stage not the drawn length, silent");
      row(1,16); ram[SS+0x1fdc]=1; ram[SS+0x5a4]=0; a->on_frame(); CHECK(said.size()==k,"party setup: the 1st's stage moved, the 2nd's text, silent");
      ram[SS+0x1fdc]=0; ram[SS+0xa58+MB+6]=1; ram[SS+0x5a4]=1; a->on_frame(); CHECK(said.size()==k,"party setup: kept stage past its count, silent"); ram[SS+0xa58+MB+6]=15;
      a->on_frame(); CHECK(said.back()=="2nd: Lightning, Warrior. Stage: Old Chaos Shrine.","party setup: back on the 2nd");
      ram[SS+0x5a4]=2; a->on_frame(); CHECK(said.back()=="3rd: empty.","party setup: an empty match");
      row(3,6); ram[SS+0x5a4]=3; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: empty match with a stage drawn, silent"); row(3,0);
      ram[SS+0x5a4]=2; a->on_frame(); ram[FW]=1; a->on_frame(); CHECK(said.back()=="Round-Robin.","party setup: Square swaps the format");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Quick Battle (Party), Round-Robin. 3rd: empty.","party setup: query");
      ram[FW]=2; ram[SS+0x5a4]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: another format word, silent"); ram[FW]=1;
      ram[SS+0x7ca4]=0; a->on_frame(); CHECK(said.size()==k,"party setup: no format word, silent"); ram[SS+0x7ca4]=FW;
      ram[SS+0x5a4]=6; a->on_frame(); CHECK(said.size()==k,"party setup: cursor past Enter Battle, silent");
      ram[SS+0x5a4]=0; ram[SS+0x5c4]=4; a->on_frame(); CHECK(said.size()==k,"party setup: list widget not six rows, silent"); ram[SS+0x5c4]=5;
      ram[SS+0x5c0]=1; a->on_frame(); CHECK(said.size()==k,"party setup: list widget not from the top, silent"); ram[SS+0x5c0]=0;
      ram[0x096b6204]=SS+8; a->on_frame(); CHECK(said.size()==k,"party setup: holder words apart, silent"); ram[0x096b6204]=SS;
      ram[SS+0x658]=2; a->on_frame(); CHECK(said.size()==k,"party setup: tables not its own, silent"); ram[SS+0x658]=1;
      ram[SS+0x664]=10; a->on_frame(); CHECK(said.size()==k,"party setup: last table not its own, silent"); ram[SS+0x664]=11;
      ram[SS+0x64c]=PH+4; a->on_frame(); CHECK(said.size()==k,"party setup: no pak, silent"); ram[SS+0x64c]=PH;
      { uint32_t e29=ram[P+0x1000+2+2*29]; ram[P+0x1000+2+2*29]=0; a->on_frame(); CHECK(said.size()==k,"party setup: a pak without Enter Battle, silent"); ram[P+0x1000+2+2*29]=e29; }
      ram[SS+0x768+0x24]=3; a->on_frame(); CHECK(said.size()==k,"party setup: a job with no name, silent"); ram[SS+0x768+0x24]=0;
      { uint32_t m0=ram[0x096aebe8], m1=ram[0x096aebec], m2=ram[0x096aec14]; ram[0x096aebe8]=8; ram[0x096aebec]=6; ram[0x096aec14]=6; row(0,7);
        for(int i=0;i<30;i++) a->on_frame(); CHECK(said.size()==k,"party setup: a row being redrawn keeps the main menu's words quiet"); row(0,6); ram[0x096aebe8]=m0; ram[0x096aebec]=m1; ram[0x096aec14]=m2; }
      ram[SS+0x894+0x20]=29; a->on_frame(); CHECK(said.size()==k,"party setup: CPU member not in the table, silent"); ram[SS+0x894+0x20]=31;
      ram[SS+0x768+0x20]=29; a->on_frame(); CHECK(said.size()==k,"party setup: player member not in the table, silent"); ram[SS+0x768+0x20]=30;
      a->on_frame(); CHECK(said.back()=="Quick Battle (Party). Round-Robin. 1st: Vaan, Freelancer, against Lightning. Stage: Random.","party setup: back after its words broke, the heading again");
      // A CPU member with no player member.
      party(SS+0x768,1,"",{{30,0}}); party(SS+0x894,0,"",{{31,0},{30,2}}); ram[SS+0x5a4]=1; a->on_frame();
      CHECK(said.back()=="2nd: against Vaan. Stage: Old Chaos Shrine.","party setup: a CPU member alone");
      party(SS+0x768,1,"",{{30,0},{31,1}}); party(SS+0x894,0,"",{{31,0}}); a->on_frame();
      // The 1st's box: its settings in place, the box's own text slots.
      auto bval=[&](int r,int v,uint32_t len){ ram[SS+0xa58+r]=v; txt(SS+0x4d8+4*r,10+r,len); };
      mval(0,3,4,9,4); bval(0,0,6); bval(3,4,7);
      ram[SS+0x5a4]=0; a->on_frame(); ram[SS+4]=3; ram[SS+0x5d0]=0; ram[SS+0x5ec]=0; ram[SS+0x5f0]=4; a->on_frame();
      CHECK(said.back()=="Stage: Random, 1 of 15.","party setup: box opens on its stage");
      bval(0,1,15); k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: box value not the drawn length, silent");
      bval(0,1,16); a->on_frame(); CHECK(said.back()=="Old Chaos Shrine, 2 of 15.","party setup: box value change");
      ram[SS+0x5d0]=1; a->on_frame(); CHECK(said.back()=="Strength (CPU): Average, 5 of 9.","party setup: box strength row");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="1st match. Strength (CPU): Average, 5 of 9.","party setup: box query names the match");
      ram[SS+0x5d0]=0; ram[SS+0x5f0]=5; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: box widget not five rows, silent"); ram[SS+0x5f0]=4;
      ram[SS+0x5ec]=1; a->on_frame(); CHECK(said.size()==k,"party setup: box widget not from the top, silent"); ram[SS+0x5ec]=0;
      ram[SS+0x5d0]=5; a->on_frame(); CHECK(said.size()==k,"party setup: box cursor past Rules, silent"); ram[SS+0x5d0]=0;
      // A sixth block would start at the format word's pointer; give it a count to read.
      ram[SS+0x7caa]=15; txt(SS+0x4d8,10,6); ram[SS+0x5a4]=5; a->on_frame(); CHECK(said.size()==k,"party setup: box on Enter Battle, silent"); ram[SS+0x5a4]=0; ram[SS+0x7caa]=0; txt(SS+0x4d8,10,16);
      ram[SS+4]=4; a->on_frame(); CHECK(said.size()==k,"party setup: another state, silent"); ram[SS+4]=3;
      a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Stage: Old Chaos Shrine, 2 of 15.","party setup: back from states that are not the box, the row the cursor is on");
      // The 2nd's box reads the 2nd's settings.
      ram[SS+0x5a4]=1; a->on_frame(); CHECK(said.back()=="Stage: Old Chaos Shrine, 2 of 15.","party setup: the 2nd's box, its own block");
      ram[SS+0xa58+MB]=0; txt(SS+0x4d8,10,6); a->on_frame(); CHECK(said.back()=="Random, 1 of 15.","party setup: the 2nd's box, its own value");
      // Circle: the list again, the kept stage.
      ram[SS+0xa58+MB]=1; ram[SS+0x5a4]=0; ram[SS+4]=2; ram[SS+0x1fdc]=1; row(0,16); a->on_frame();
      CHECK(said.back()=="1st: Vaan, Freelancer, against Lightning. Stage: Old Chaos Shrine.","party setup: box closed, the kept stage");
      // R: Job Bonus Settings in a party object held at 0x096aeb7c, its editing block at +0x1c00.
      const uint32_t X=0x09740000, XE=X+0x1c00, XJ=0x09744000;
      ram[X+0x714]=PH; ram[X+0x718]=8; ram[X+0x71c]=7; ram[X+0x720]=9; ram[X+0x724]=10; ram[X+0x728]=0; ram[X+0x72c]=2; ram[X+0x730]=6; ram[X+4]=0xa;
      ram[X+0x704]=XE; ram[X+0x708]=XE; ram[XE+4]=8; ram[XE+0x524]=XJ; ram[XE+0x528]=XJ; ram[XJ+4]=2; ram[XJ+0x8ec]=0;
      party(XE+0x62c,1,"",{{30,0},{31,1}}); party(XJ+0x8a0,1,"",{{30,0},{31,1}});
      ram[0x096b6200]=0; ram[0x096b6204]=0; ram[0x096aeb7c]=X; ram[0x096aeb80]=X; a->on_frame();
      CHECK(said.back()=="Job Bonus Settings. 1st Vaan: Freelancer. FL: No Bonus Effects.","party setup: R opens Job Bonus Settings");
      ram[X+0x704]=XE+4; ram[X+0x708]=XE+4; ram[XJ+0x8ec]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party setup: editing block in neither place, silent");
      ram[X+0x704]=XE; ram[X+0x708]=XE; a->on_frame(); CHECK(said.back()=="2nd Lightning: Warrior. WR: ATK +3.","party setup: Job Bonus Settings' 2nd");
      ram[XJ+4]=3; ram[XJ+0x938]=1; ram[XJ+0x964]=0; a->on_frame(); CHECK(said.back()=="Monk.","party setup: the job grid");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Job Bonus Settings, 2nd Lightning. Monk.","party setup: job grid query names the member");
      ram[XJ+4]=2; a->on_frame();
      ram[0x096aeb7c]=0; ram[0x096aeb80]=0; ram[0x096b6200]=SS; ram[0x096b6204]=SS; ram[SS+0x5a4]=5; a->on_frame();
      CHECK(said.back()=="Enter Battle.","party setup: back from Job Bonus Settings, no heading");
      ram[0x096b6200]=0; a->on_frame(); ram[0x096b6200]=SS; a->on_frame();
      CHECK(said.back()=="Quick Battle (Party). Round-Robin. Enter Battle.","party setup: gone and back, the heading again");
      ram[0x096b6200]=0; ram[0x096aeb7c]=X; ram[0x096aeb80]=X; a->on_frame(); ram[0x096aeb7c]=0; ram[0x096aeb80]=0; a->on_frame();
      a->detach(); CHECK(a->attach(&h),"party setup: attach between Job Bonus Settings and the setup"); ram[0x096b6200]=SS; a->on_frame();
      CHECK(said.back()=="Quick Battle (Party). Round-Robin. Enter Battle.","party setup: attaching forgets Job Bonus Settings, the heading again");
      a->detach(); CHECK(a->attach(&h),"party setup: attach again"); k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Quick Battle (Party). Round-Robin. Enter Battle.","party setup: after attaching again, the heading again");
      ram[0x096b6200]=0; ram[0x096b6204]=0; a->on_frame(); }
    // Friend Card Settings (Data Config, addendum 112): one object at 0x096b99b0, its pak at
    // +0x26dc (tables 1, 2, 7, 9), the rows' widget at +0x16c0, {value, count} pairs from
    // +0x1690, the card in the save at +0x1fdd8.
    { const uint32_t PH3=0x099fb700, P3=0x09780000, F=0x09790000, HO=0x096b99b0, C=SV+0x1fdd8;
      ram[0x096aeb6c]=0; ram[0x096aeb70]=0; ram[0x096ae5d0]=0; ram[0x096ae5d4]=0; ram[0x096b6200]=0; a->on_frame();
      std::map<int,uint32_t> t3={{1,0x1000},{2,0x3000},{7,0x5000},{9,0x7000}};
      std::map<int,uint32_t> n3;
      ram[PH3]=P3; ram[P3]=0x7373656d; ram[P3+4]=0x6b617020; ram[P3+0xa]=13;
      for(auto& t:t3){ ram[P3+0x10+8*t.first]=t.second; ram[P3+t.second]=420; n3[t.first]=0x200; }
      auto put3=[&](int t,int m,const char* s){ uint32_t tb=P3+t3[t], off=n3[t]; ram[tb+2+2*m]=off; uint32_t ad=tb+2*off, u=0;
        for(const char* c=s;*c;c++) ram[ad+2+2*u++]=(uint8_t)*c; ram[ad]=2*(u+1); ram[ad+2+2*u]=0; n3[t]=off+u+2; };
      put3(1,107,"Set A"); put3(1,108,"Set B"); put3(1,109,"Set C"); put3(1,155,"Set D"); put3(1,156,"Set E");
      put3(1,110,"Select a player icon."); put3(1,111,"Edit the message displayed on your Friend Card.");
      put3(1,112,"Configure a solitary or party ghost character."); put3(1,203,"Configure original rule settings.");
      put3(1,204,"Select the character that represents your ghost player."); put3(1,205,"Select a set to be used.");
      put3(1,206,"Select an equipment set for your ghost player."); put3(1,168,"Rules Off"); put3(1,169,"Ghost");
      put3(2,0,"Warrior"); put3(2,1,"Thief"); put3(2,412,"Quest: No Character");
      put3(2,310,"Lightning"); put3(2,311,"Vaan"); put3(2,341,"Chaos"); put3(2,342,"Feral Chaos");
      for(int i=0;i<5;i++){ char nm[16]; snprintf(nm,sizeof nm,"Party %c",'A'+i); put3(7,4+i,nm); }
      put3(9,24,"Official"); put3(9,25,"Off. (Skill)"); put3(9,28,"BRV-Centric");
      put3(9,29,"Not a set"); put3(7,9,"Not a party");   // lines past the last, so a missed bound would name them
      ch(30,32,32); ch(31,23,23);
      auto str=[&](uint32_t at,const char* s,uint32_t units){ for(uint32_t i=0;i<units;i++) ram[at+2*i]=0; for(uint32_t i=0;s[i];i++) ram[at+2*i]=(uint8_t)s[i]; };
      ram[C]=0x444e5246; ram[C+4]=0x44524143; ram[C+0x24]=1; str(C+0x30,"PPSSPP",16); str(C+0x4a,"Hi.There",76); ram[C+0xe4]=0x100|31; ram[C+0xf0]=0xffff;
      auto vals=[&](int r,uint32_t v,uint32_t cnt){ ram[F+0x1690+8*r]=v; ram[F+0x1694+8*r]=cnt; };
      vals(0,1,56); vals(1,0,0); vals(2,0,1); vals(3,0,6); vals(4,0,16); vals(5,0,5);
      ram[F]=0x08a1ab08; ram[F+0x16c0]=8; ram[F+0x16c4]=0; ram[F+0x16cc]=5; ram[F+0x26dc]=PH3; ram[F+0x10fc]=0;
      ram[HO]=F; size_t k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Friend Card Settings. Icon: Thief, 2 of 56. Select a player icon.","friend card: arrival on Icon");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"friend card: no repeat");
      ram[C+0x24]=412; vals(0,55,56); a->on_frame(); CHECK(said.back()=="Quest: No Character, 56 of 56.","friend card: the icon, a line of table 2");
      ram[C+0x24]=0x10000|0; vals(0,0,56); a->on_frame(); CHECK(said.back()=="Warrior, 1 of 56.","friend card: the icon is a halfword");
      ram[F+0x16c4]=1; a->on_frame(); CHECK(said.back()=="Edit message. Edit the message displayed on your Friend Card.","friend card: Edit message has no value");
      ram[F+0x16c4]=2; a->on_frame(); CHECK(said.back()=="Ghost: Ghost, 1 of 1. Configure a solitary or party ghost character.","friend card: Ghost row");
      ram[F+0x16c4]=3; a->on_frame(); CHECK(said.back()=="Rules: Rules Off, 1 of 6. Configure original rule settings.","friend card: Rules row");
      vals(3,1,6); a->on_frame(); CHECK(said.back()=="Official, 2 of 6.","friend card: the first rule set");
      vals(3,5,6); a->on_frame(); CHECK(said.back()=="BRV-Centric, 6 of 6.","friend card: the last rule set");
      vals(3,6,6); k=said.size(); a->on_frame(); CHECK(said.size()==k,"friend card: value past the count, silent");
      vals(3,6,7); a->on_frame(); CHECK(said.back()=="7 of 7.","friend card: a sixth rule set, its count alone");
      vals(3,0,1000); k=said.size(); a->on_frame(); CHECK(said.size()==k,"friend card: a count too large, silent");
      vals(3,0,6); a->on_frame(); CHECK(said.back()=="Rules Off, 1 of 6.","friend card: back to Rules Off");
      ram[F+0x16c4]=4; a->on_frame(); CHECK(said.back()=="Character: Lightning, 1 of 16. Select the character that represents your ghost player.","friend card: Character row, the card's byte");
      ram[C+0xe4]=30; a->on_frame(); CHECK(said.back()=="Vaan, 1 of 16.","friend card: the name follows the card at once");
      vals(4,1,16); a->on_frame(); CHECK(said.back()=="Vaan, 2 of 16.","friend card: the value follows");
      vals(4,1,17); a->on_frame(); CHECK(said.back()=="Vaan, 2 of 17.","friend card: the count follows on its own"); vals(4,1,16); a->on_frame();
      ram[C+0xe4]=32; a->on_frame(); CHECK(said.back()=="Feral Chaos, 2 of 16.","friend card: Feral Chaos comes last");
      ram[C+0xe4]=23; a->on_frame(); CHECK(said.back()=="Chaos, 2 of 16.","friend card: Chaos before it");
      ram[C+0xe4]=5; a->on_frame(); CHECK(said.back()=="2 of 16.","friend card: a character not in the table, its count alone");
      ram[C+0xe4]=31; a->on_frame();
      ram[F+0x16c4]=5; vals(5,3,5); a->on_frame(); CHECK(said.back()=="Set: Set D, 4 of 5. Select an equipment set for your ghost player.","friend card: Set D");
      vals(5,4,5); a->on_frame(); CHECK(said.back()=="Set E, 5 of 5.","friend card: Set E");
      vals(5,2,5); a->on_frame(); CHECK(said.back()=="Set C, 3 of 5.","friend card: Set C");
      vals(5,5,6); a->on_frame(); CHECK(said.back()=="6 of 6.","friend card: a sixth set, its count alone");
      vals(5,0,5); a->on_frame(); CHECK(said.back()=="Set A, 1 of 5.","friend card: Set A");
      // A party ghost: the party by name, its members on Character.
      ram[F+0x16c4]=2; vals(2,1,2); ram[C+0xf0]=1; a->on_frame(); CHECK(said.back()=="Ghost: Team, 2 of 2. Configure a solitary or party ghost character.","friend card: a party ghost by its name");
      party(PA,0,"Old",{}); ram[C+0xf0]=0; a->on_frame(); CHECK(said.back()=="Party A, 2 of 2.","friend card: an unused party, its label and not a name left in it");
      party(PA+0x90,1,"",{{30,15}}); ram[C+0xf0]=2; a->on_frame(); CHECK(said.back()=="Party C, 2 of 2.","friend card: an unnamed party, its own label");
      ram[C+0xf0]=5; a->on_frame(); CHECK(said.back()=="2 of 2.","friend card: a party out of range, the count alone");
      ram[C+0xf0]=1; a->on_frame(); vals(4,0,2); party(PA,0,"",{});
      ram[F+0x16c4]=4; a->on_frame(); CHECK(said.back()=="Character: Lightning, 1 of 2. Select a set to be used.","friend card: a party's member and its own help");
      vals(4,1,2); a->on_frame(); CHECK(said.back()=="Vaan, 2 of 2.","friend card: the second member");
      ram[PA+0x48+0x20+16]=31; vals(4,2,3); a->on_frame(); CHECK(said.back()=="3 of 3.","friend card: past the members, the count alone"); ram[PA+0x48+0x20+16]=0;
      party(PA+5*0x48,1,"",{{31,0},{30,-1},{31,0}}); ram[C+0xf0]=5; a->on_frame(); CHECK(said.back()=="3 of 3.","friend card: a party out of range has no members");
      ram[C+0xf0]=1; a->on_frame();
      ram[C+0xf0]=0xffff; vals(4,0,16); vals(2,0,1); a->on_frame(); CHECK(said.back()=="Lightning, 1 of 16.","friend card: the lone ghost again");
      a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="Friend Card Settings. PPSSPP's card. Message: Hi. There. Character: Lightning, 1 of 16. Select the character that represents your ghost player. Square: Export.","friend card: query, the message as two sentences");
      str(C+0x4a,"Done!",76); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Message: Done! Character")!=std::string::npos,"friend card: query, no stop after a message's own");
      str(C+0x4a,"This is your friend card.Personalize it with your message!",76); a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("Message: This is your friend card. Personalize it with your message! Character")!=std::string::npos,"friend card: query, a message past a name's 16 reads whole");
      str(C+0x30,"",16); str(C+0x4a,"",76); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Friend Card Settings. Character: Lightning, 1 of 16. Select the character that represents your ghost player. Square: Export.","friend card: query, no name or message");
      str(C+0x30,"PPSSPP",16); str(C+0x4a,"Hi.There",76);
      // The card's record checked: without it the icon has no name.
      ram[F+0x16c4]=0; ram[C+4]=0; a->on_frame(); CHECK(said.back()=="Icon: 1 of 56. Select a player icon.","friend card: no card record, the icon's count alone");
      ram[C+4]=0x44524143; a->on_frame(); CHECK(said.back()=="Warrior, 1 of 56.","friend card: the record again");
      // Each guard on the object on its own, with the row moved so a missed guard would speak.
      auto fguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[F+0x16c4]=ram[F+0x16c4]==3?5:3; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before,what); ram[ad]=was; a->on_frame(); };
      fguard(F,0x08a1ab0c,"friend card: another object, silent");
      fguard(F+0x16c0,9,"friend card: widget not a list, silent");
      fguard(F+0x16cc,4,"friend card: widget not six rows, silent");
      fguard(F+0x26dc,0,"friend card: no pak, silent");
      fguard(F+0x26dc,PH3+2,"friend card: pak word not aligned, silent");
      fguard(HO,F+2,"friend card: hold not aligned, silent");
      ram[F+0x16c4]=6; k=said.size(); a->on_frame(); CHECK(said.size()==k,"friend card: row out of range, silent");
      ram[F+0x16c4]=0; a->on_frame(); CHECK(said.back()=="Friend Card Settings. Icon: Warrior, 1 of 56. Select a player icon.","friend card: back from no screen, the heading again");
      // The ghost panel (addendum 198): Level, Rank and Behavior under the Rules row, built from
      // the record at *(*(0x08A23FF0)+0x154)+0x652C+0x38*slot, its character id matching the
      // Character row. Rank and Behavior ids index the overlay's two line tables.
      put3(1,73,"SSS"); put3(1,74,"SS"); put3(1,75,"S");
      put3(1,84,"Vicious"); put3(1,85,"Tactician"); put3(1,86,"Valiant"); put3(1,87,"Cautious"); put3(1,89,"Calm");
      ram[0x08a23aa4]=73; ram[0x08a23aa6]=74; ram[0x08a23aa8]=75;
      ram[0x08a23aba]=84; ram[0x08a23abc]=85; ram[0x08a23abe]=86; ram[0x08a23ac0]=87; ram[0x08a23ac4]=89;
      ram[0x08a23ff0]=0x09900000; ram[0x09900154]=0x09910000;
      { const uint32_t GR=0x09910000+0x652c;
        auto grec=[&](int slot,uint32_t cid,uint32_t lvl,uint32_t rk,uint32_t bh){ uint32_t r=GR+0x38*slot; ram[r+0xf8]=cid; ram[r+0xfc]=lvl; ram[r+0xfe]=rk; ram[r+0x100]=bh; };
        ram[C+0xe4]=0x100|31; ram[C+0xf0]=0xffff; vals(2,0,1); vals(4,0,16); grec(0,31,100,0,0);
        ram[F+0x16c4]=4; a->on_frame();
        CHECK(said.back()=="Character: Lightning, 1 of 16. Select the character that represents your ghost player. Level 100, Rank SSS, Behavior Vicious.","ghost panel: arrival on Character with the panel");
        k=said.size(); a->on_frame(); CHECK(said.size()==k,"ghost panel: said once");
        a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="Friend Card Settings. PPSSPP's card. Message: Hi. There. Character: Lightning, 1 of 16. Select the character that represents your ghost player. Level 100, Rank SSS, Behavior Vicious. Square: Export.","ghost panel: in Where Am I");
        ram[C+0xe4]=30; grec(0,30,55,1,3); a->on_frame();
        CHECK(said.back()=="Vaan, 1 of 16. Level 55, Rank SS, Behavior Cautious.","ghost panel: follows the character row and the record");
        grec(0,30,100,11,6); a->on_frame();
        CHECK(said.back()=="Level 100.","ghost panel: rank and behavior ids out of range, the level alone");
        grec(0,30,1000,0,0); a->on_frame();
        CHECK(said.back()=="Rank SSS, Behavior Vicious.","ghost panel: a level past 999 leaves the rank and behavior");
        grec(0,30,100,0,0);
        ram[C+0xe4]=5; a->on_frame();
        CHECK(said.back()=="1 of 16.","ghost panel: a character not in the table leaves the panel quiet");
        ram[C+0xe4]=30; a->on_frame(); CHECK(said.back()=="Vaan, 1 of 16. Level 100, Rank SSS, Behavior Vicious.","ghost panel: back to a known character");
        grec(0,29,100,0,0); a->on_frame(); a->command(oga::Command::WhereAmI);
        CHECK(said.back().find("Level ")==std::string::npos,"ghost panel: a record naming another character stays quiet");
        grec(0,30,100,0,0);
        // A party ghost: slot 0 is the party, slot 1 its second member (Lightning then Vaan).
        party(PA,1,"Team",{{31,3},{30,2}}); ram[C+0xf0]=0; vals(2,1,2); vals(4,1,2); grec(0,31,100,0,3); grec(1,30,100,0,5);
        a->on_frame();
        CHECK(said.back()=="Vaan, 2 of 2. Level 100, Rank SSS, Behavior Calm.","ghost panel: a party ghost reads its Character row's slot");
        vals(4,0,2); a->on_frame();
        CHECK(said.back()=="Lightning, 1 of 2. Level 100, Rank SSS, Behavior Cautious.","ghost panel: the party's first member");
        ram[C+0xf0]=0xffff; vals(2,0,1); vals(4,0,16); ram[C+0xe4]=31; grec(0,31,100,0,0); a->on_frame();
        // Each guard fails closed.
        auto pguard=[&](const char* what,uint32_t ad,uint32_t bad,const char* gone){ uint32_t was=ram[ad]; ram[ad]=bad; a->command(oga::Command::WhereAmI);
          CHECK(said.back().find(gone)==std::string::npos,"ghost panel guard: "+std::string(what)); ram[ad]=was; };
        pguard("no hold",0x08a23ff0,0,"Level ");
        pguard("hold not aligned",0x08a23ff0,0x09900002,"Level ");
        pguard("no base",0x09900154,0,"Level ");
        pguard("rank table gone",0x08a23aa4,0,"Rank ");
        pguard("behavior table gone",0x08a23aba,0,"Behavior ");
        ram[0x08a23ff0]=0; ram[0x09900154]=0;
      }
      // Edit message: the PSP's notice and then its keyboard, the message in the request.
      const uint32_t RQ=HO+0xb0, FD=HO+0x130, FT=HO+4;
      ram[F+0x16c4]=1; a->on_frame();
      ram[0x096aebf4]=0; ram[RQ]=0x40; ram[RQ+0x30]=1; ram[RQ+0x34]=FD; ram[FD+0x10]=0x4|0x8|0x10000|0x20000; ram[FD+0x20]=0; ram[FD+0x28]=0; ram[FD+0x24]=78; ram[F+0x10fc]=2; k=said.size(); a->on_frame();
      CHECK(said.size()==k,"friend card: the notice before the keyboard, nothing new");
      str(FT,"Hi.There",78); ram[FD+0x20]=FT; ram[FD+0x28]=FT; a->on_frame();
      CHECK(said.back()=="Edit message. Message: Hi.There. On 1.","friend card: the keyboard reads the message as text");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Edit message. Message: Hi.There. On 1, row 1, column 1. Start to finish.","friend card: keyboard query");
      a->command(oga::Command::OskNextLang); CHECK(said.back()=="Russian. 1.","friend card: the request's input type decides the keyboards");
      a->command(oga::Command::OskNextLang); CHECK(said.back()=="English. 1.","friend card: and back to English");
      ram[FT+16]='y'; a->on_frame(); CHECK(said.back()=="y.","friend card: a typed character says only the key");
      ram[FT+16]=0; a->on_frame(); CHECK(said.back()=="Deleted y.","friend card: a deletion says only that");
      // A message as long as the request allows reads whole, past a name's 16.
      { std::string m(78,'a'); str(FT,m.c_str(),78); ram[FT+156]=0; a->on_frame(); a->command(oga::Command::WhereAmI);
        CHECK(said.back().rfind("Edit message. Message: "+m+". On ",0)==0,"friend card: a 78-character message reads whole"); }
      str(FT,"Hi.There",78); a->on_frame();
      const std::string again="Edit message. Message: Hi.There. On 1.";
      auto kguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; a->on_frame(); ram[ad]=was; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before+1&&said.back()==again,what); };
      kguard(FD+0x20,FT+2,"friend card: keyboard text read elsewhere, not the keyboard");
      kguard(FD+0x28,FT+2,"friend card: keyboard text written elsewhere, not the keyboard");
      kguard(RQ+0x34,FD+4,"friend card: request field elsewhere, not the keyboard");
      kguard(RQ+0x30,2,"friend card: two fields, not the keyboard");
      kguard(RQ,0x44,"friend card: another request size, not the keyboard");
      kguard(F+0x10fc,0,"friend card: the screen's step not Edit message, not the keyboard");
      kguard(F,0,"friend card: no screen, not the keyboard");
      // Finished: the step goes back to 0 with the request left in place.
      str(C+0x4a,"Hi.There!",76); ram[F+0x10fc]=0; a->on_frame(); CHECK(said.back()=="Message: Hi. There! Edit message.","friend card: back from the keyboard, the message and the row");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"friend card: back from the keyboard, said once");
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Friend Card Settings. PPSSPP's card.",0)==0,"friend card: the request left behind is not the keyboard");
      ram[F+0x10fc]=2; a->on_frame(); ram[F+0x10fc]=0; str(C+0x4a,"",76); a->on_frame(); CHECK(said.back()=="Edit message.","friend card: back with no message, the row alone");
      ram[F+0x10fc]=2; a->on_frame(); a->detach(); CHECK(a->attach(&h),"friend card: attach on the keyboard"); ram[F+0x10fc]=0; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Friend Card Settings. Edit message. Edit the message displayed on your Friend Card.","friend card: attaching again, the heading again");
      // Export (Square, addendum 115): a list save on the request at F + 0x3164 while the game's
      // utility task word at 0x08baed10 holds a heap pointer.
      { const uint32_t R=F+0x3164, L=F+0x2980, UT=0x08baed10;
        auto put=[](uint32_t ad,const char*s){ size_t i=0; for(;s[i];i++) ram[ad+i]=(uint8_t)s[i]; ram[ad+i]=0; };
        auto say=[&](oga::Command c){ a->command(c); return said.back(); };
        using CC=oga::Command;
        const std::string HEAD="Export your friend card. ", KEYS=" Up and Down choose a slot, Cross saves there, Circle goes back.";
        const std::string SAVING="Saving. Circle goes back when it's done.";
        auto exp=[&](uint32_t focus){ ram[R]=0x600; put(R+0x3c,"ULUS10566"); ram[R+0x30]=5; put(R+0x4c,"FCard*"); ram[R+0x1c]=0x801103c7;
          ram[R+0x60]=L; ram[R+0x5c8]=focus; for(int i=0;i<100;i++){ char b[16]; snprintf(b,sizeof b,"FCard%02d",i); put(L+20*i,b); } put(L+2000,""); ram[UT]=0x08c14630; };
        auto close=[&](){ ram[UT]=0; a->on_frame(); };
        auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
        auto oldList=h.list_saves; h.list_saves=lsaves; g_dirs="ULUS10566GameData00\n";
        k=said.size(); exp(7); a->on_frame();
        CHECK(said.size()==k+1&&said.back()==HEAD+"Slot 1 of 100, empty."+KEYS,"export: arrival on the first empty slot");
        a->on_frame(); CHECK(said.size()==k+1,"export: said once");
        CHECK(say(CC::WhereAmI)==HEAD+"Slot 1 of 100, empty."+KEYS,"export: Where Am I");
        run(42); CHECK(say(CC::MenuNext)=="Slot 2 of 100, empty.","export: Down");
        CHECK(say(CC::MenuPrev)=="Slot 1 of 100, empty.","export: Up");
        CHECK(say(CC::OskType)==SAVING,"export: Cross on an empty slot saves");
        ram[R+0x1c]=0; close(); CHECK(said.back()=="Saved.","export: closed with the result 0, saved");
        k=said.size(); a->command(CC::WhereAmI); CHECK(said.size()==k+1&&said.back().rfind("Friend Card Settings.",0)==0,"export: back on Friend Card Settings");
        // A friend card on the card: the overwrite question.
        g_dirs="ULUS10566FCard00\nULUS10566GameData00\n"; exp(7); a->on_frame();
        CHECK(said.back()==HEAD+"Slot 2 of 100, empty."+KEYS,"export: the first empty slot after a friend card");
        run(42); CHECK(say(CC::MenuPrev)=="Slot 1 of 100, a friend card.","export: a saved friend card");
        CHECK(say(CC::OskType)=="Do you want to overwrite the data? No","export: Cross on a friend card asks on No");
        CHECK(say(CC::OskDelete)=="Slot 1 of 100, a friend card.","export: Circle back to the list");
        k=said.size(); ram[R+0x1c]=1; close(); CHECK(said.size()==k,"export: Circle out of the list, silent");
        // The sizing's result left in place, or a cancel after Cross, is not a save.
        exp(7); a->on_frame(); run(42); say(CC::OskType); k=said.size(); close(); CHECK(said.size()==k,"export: the sizing's result still there, not saved");
        exp(7); a->on_frame(); run(42); say(CC::OskType); k=said.size(); ram[R+0x1c]=1; close(); CHECK(said.size()==k,"export: cancelled after Cross, not saved");
        // The PSP's own box (the task word 0) and back: the screen again.
        exp(7); a->on_frame(); run(42); say(CC::MenuNext); ram[UT]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"export: the task word gone, silent");
        ram[UT]=0x08c14578; a->on_frame(); CHECK(said.back()==HEAD+"Slot 2 of 100, empty."+KEYS,"export: back from a box, the screen again");
        // The game's own box on top while the task word still reads: the box speaks, then the screen again.
        { const uint32_t MD=0x08b84b54u;
          ram[MD]=0x2c4; ram[MD+0x34]=1; put(MD+0x3c,"Saving."); ram[MD+0x23c]=0x80; ram[MD+0x240]=0; a->on_frame();
          CHECK(said.back()=="Saving.","export: the game's box on top speaks");
          CHECK(say(CC::WhereAmI)=="Saving.","export: Where Am I on the box");
          ram[MD+0x240]=1; a->on_frame(); CHECK(said.back()==HEAD+"Slot 2 of 100, empty."+KEYS,"export: the screen again once the box is gone");
          for(uint32_t i=0;i<0x2c4;i++) ram.erase(MD+i); a->on_frame(); }
        // The end of the hundred names.
        run(42); for(int i=0;i<98;i++) a->command(CC::MenuNext);
        CHECK(said.back()=="Slot 100 of 100, empty.","export: the hundredth slot");
        CHECK(say(CC::MenuNext)=="Slot 100 of 100, empty.","export: Down stops at the last slot");
        a->detach(); CHECK(a->attach(&h),"export: attach on the list"); k=said.size(); a->on_frame();
        CHECK(said.size()==k+1&&said.back()==HEAD+"Slot 2 of 100, empty."+KEYS,"export: after attaching, the screen again"); close();
        h.list_saves=nullptr; exp(7); a->on_frame(); CHECK(said.back()=="Export your friend card. Cross saves, Circle goes back.","export: no host list, no slots");
        run(42); k=said.size(); a->command(CC::MenuNext); CHECK(said.size()==k,"export: no host list, Down silent"); close(); h.list_saves=lsaves;
        // Each piece of the witness on its own.
        auto eoff=[&](const char* what,std::function<void()> f){ exp(7); f(); size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2;
          a->command(CC::WhereAmI); CHECK(quiet&&said.back().rfind("Export",0)!=0,what); close(); for(uint32_t i=0;i<16;i++){ ram.erase(R+0x3c+i); ram.erase(R+0x4c+i); }
          ram[HO]=F; ram[F]=0x08a1ab08; a->on_frame(); };
        eoff("export: no task",[&](){ ram[UT]=0; });
        eoff("export: task outside RAM",[&](){ ram[UT]=0x0a000000; });
        eoff("export: task not aligned",[&](){ ram[UT]=0x08c14632; });
        eoff("export: no screen held",[&](){ ram[HO]=0; });
        eoff("export: screen not aligned",[&](){ ram[HO]=F+2; });
        eoff("export: another object",[&](){ ram[F]=0x08a1ab0c; });
        eoff("export: other request size",[&](){ ram[R]=0x5fc; });
        eoff("export: the other game's code",[&](){ put(R+0x3c,"ULUS10437"); });
        eoff("export: the sizing step",[&](){ ram[R+0x30]=8; });
        eoff("export: a list load",[&](){ ram[R+0x30]=4; });
        eoff("export: another name",[&](){ put(R+0x4c,"FCard00"); });
        eoff("export: the game's save name",[&](){ put(R+0x4c,"GameData*"); });
        eoff("export: a name that runs on",[&](){ put(R+0x4c,"FCard*0"); });
        // A whole screen and request, but at a hold not aligned: silent.
        { const uint32_t G=F+2, RG=G+0x3164; exp(7); for(uint32_t i=0;i<0x600;i++) ram.erase(R+i); ram[HO]=G; ram[G]=0x08a1ab08; ram[RG]=0x600; put(RG+0x3c,"ULUS10566"); ram[RG+0x30]=5; put(RG+0x4c,"FCard*");
          ram[RG+0x1c]=0x801103c7; ram[RG+0x60]=L; ram[RG+0x5c8]=7; size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2;
          a->command(CC::WhereAmI); CHECK(quiet&&said.back().rfind("Export",0)!=0,"export: a whole request at a hold not aligned"); close();
          for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=ad==G||(ad>=RG&&ad<RG+0x600); it=drop?ram.erase(it):std::next(it); }
          ram[HO]=F; a->on_frame(); }
        for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=L&&ad<R+0x600)||ad==UT; it=drop?ram.erase(it):std::next(it); }
        h.list_saves=oldList; g_dirs=""; a->on_frame(); }
      ram[HO]=0; a->on_frame(); k=said.size(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1&&said.back().rfind("Friend Card",0)!=0,"friend card: gone, not the query's"); }
    // Original Rules (Data Config, addendum 113): one object at 0x096b6c10, its pak at +0xd4
    // (tables 2 and 7), the rows' widget at +0x52d0 and the columns' at +0x52fc, the state at
    // +0x3d8 and what is open over the list at +0x3dc, the five rules in the save at +0x3e0b0.
    { const uint32_t PH4=0x099fb800, P4=0x097a0000, O=0x097b0000, HO=0x096b6c10, R=SV+0x3e0b0, AS=SV+0x3e754, BOX=0x096b4b80;
      ram[0x096b99b0]=0; ram[0x096aebe8]=0; a->on_frame();   // no start menu left under it from the tests before
      std::map<int,uint32_t> t4={{1,0x5000},{2,0x1000},{7,0x3000}};
      std::map<int,uint32_t> n4;
      ram[PH4]=P4; ram[P4]=0x7373656d; ram[P4+4]=0x6b617020; ram[P4+0xa]=13;
      for(auto& t:t4){ ram[P4+0x10+8*t.first]=t.second; ram[P4+t.second]=420; n4[t.first]=0x200; }
      auto put4=[&](int t,int m,const char* s){ uint32_t tb=P4+t4[t], off=n4[t]; ram[tb+2+2*m]=off; uint32_t ad=tb+2*off, u=0;
        for(const char* c=s;*c;c++) ram[ad+2+2*u++]=(uint8_t)*c; ram[ad]=2*(u+1); ram[ad+2+2*u]=0; n4[t]=off+u+2; };
      put4(2,27,"My Rules"); put4(2,28,"Preset Rules"); put4(2,30,"Last Update: \x0d");
      put4(2,31,"Edit"); put4(2,32,"Change Name"); put4(2,33,"Assign to Battles"); put4(2,34,"Delete"); put4(2,35,"Not a menu item");
      put4(2,36,"Delete this rule?"); put4(2,41,"No Rule"); put4(2,42,"No Name");
      put4(7,24,"Official"); put4(7,25,"Off. (Skill)"); put4(7,26,"EX-Centric"); put4(7,27,"AST-Centric"); put4(7,28,"BRV-Centric"); put4(7,29,"Not a preset");
      put4(7,47,"Standard rule for Group Battles."); put4(7,48,"A technical rule."); put4(7,49,"EX help."); put4(7,50,"AST help."); put4(7,51,"BRV help");
      put4(7,52,"Choose original battle rules of your own design."); put4(7,53,"Not a help line.");
      auto rule=[&](int k,const char* nm,uint32_t stamp){ uint32_t r=R+0x154*(uint32_t)k; for(uint32_t i=0;i<13;i++) ram[r+2*i]=0;
        for(uint32_t i=0;nm[i];i++) ram[r+2*i]=(uint8_t)nm[i]; ram[r+0x150]=stamp; };
      for(int i=0;i<5;i++) rule(i,"",0);
      rule(1,"Duel",0x7eac384e); ram[R+0x154*2+0x150]=0; ram[R+0x154*2]='X';   // an empty slot with a name left in it
      ram[AS]=0xffffffffu;
      ram[O+0xd4]=PH4; ram[O+0x3d8]=2; ram[O+0x3dc]=0;
      ram[O+0x52d0]=8; ram[O+0x52d4]=0; ram[O+0x52dc]=4; ram[O+0x52fc]=9; ram[O+0x5300]=0; ram[O+0x5308]=1;
      ram[O+0x5328]=8; ram[O+0x532c]=0; ram[O+0x5334]=3; ram[BOX]=9; ram[BOX+4]=1; ram[BOX+0xc]=1;
      ram[HO]=O; size_t k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Original Rules. My Rules. No Rule, 1 of 5. Choose original battle rules of your own design.","original rules: arrival on an empty slot");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: no repeat");
      ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/07.","original rules: a kept rule, its name and last update");
      ram[AS]=1; a->on_frame(); CHECK(said.back()=="Duel, assigned, 2 of 5. Last Update: 2026/12/07.","original rules: the rule assigned to battles");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: assigned, no repeat");
      rule(1,"",0x7eac384e); a->on_frame(); CHECK(said.back()=="No Name, assigned, 2 of 5. Last Update: 2026/12/07.","original rules: no name, the game's own");
      rule(1,"Duel",0x7eac384e); ram[AS]=0xffffffffu; a->on_frame();
      { std::string nm(12,'a'); rule(1,nm.c_str(),0x7eac384e); ram[R+0x154+26]='b'; a->on_frame();
        CHECK(said.back()=="aaaaaaaaaaaa, 2 of 5. Last Update: 2026/12/07.","original rules: a name of 12, not what follows its end");
        ram[R+0x154+26]=0; ram[R+0x154+24]='b'; a->on_frame(); CHECK(said.back()=="No Name, 2 of 5. Last Update: 2026/12/07.","original rules: a name with no end, the game's own");
        ram[R+0x154+24]=0; ram[R+0x154+26]=0; }
      rule(1,"Duel",0x7ea0384e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5.","original rules: month 0, no last update");
      rule(1,"Duel",0x7ead384e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5.","original rules: month 13, no last update");
      rule(1,"Duel",0x7eac384e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/07.","original rules: the last update again");
      rule(1,"Duel",0x7eac004e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5.","original rules: day 0, no last update");
      rule(1,"Duel",0x7eacf84e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/31.","original rules: day 31");
      rule(1,"Duel",0x7ea1084e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/01/01.","original rules: January the 1st");
      rule(1,"Duel",0x7eac384e); a->on_frame();
      ram[O+0x52d4]=2; ram[AS]=2; a->on_frame(); CHECK(said.back()=="No Rule, 3 of 5. Choose original battle rules of your own design.","original rules: empty, not assigned, no name left in it");
      ram[AS]=0xffffffffu; ram[O+0x52d4]=4; a->on_frame(); CHECK(said.back()=="No Rule, 5 of 5. Choose original battle rules of your own design.","original rules: the last slot");
      // The save gone: no rule is kept.
      ram[0x089d712c]=0; ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="No Rule, 2 of 5. Choose original battle rules of your own design.","original rules: no save, no rule kept");
      ram[0x089d712c]=SV+2; ram[O+0x52d4]=0; a->on_frame(); ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="No Rule, 2 of 5. Choose original battle rules of your own design.","original rules: save not aligned, no rule kept");
      { const uint32_t LO=0x01000000; for(uint32_t i=0;i<13;i++) ram[LO+0x3e0b0+0x154+2*i]=0; ram[LO+0x3e0b0+0x154]='L'; ram[LO+0x3e0b0+0x154+0x150]=0x7eac384e;
        ram[0x089d712c]=LO; ram[O+0x52d4]=0; a->on_frame(); ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="No Rule, 2 of 5. Choose original battle rules of your own design.","original rules: a save outside the heap, no rule kept"); }
      ram[0x089d712c]=SV; a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/07.","original rules: the save again");
      // Preset Rules: the game's five, never assigned.
      ram[O+0x5300]=1; ram[AS]=1; a->on_frame(); CHECK(said.back()=="Preset Rules. Off. (Skill), 2 of 5. A technical rule.","original rules: the presets, the column first");
      ram[O+0x52d4]=0; a->on_frame(); CHECK(said.back()=="Official, 1 of 5. Standard rule for Group Battles.","original rules: Official");
      ram[O+0x52d4]=4; a->on_frame(); CHECK(said.back()=="BRV-Centric, 5 of 5. BRV help.","original rules: the last preset, a stop after its help");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Original Rules. Preset Rules. BRV-Centric, 5 of 5. BRV help.","original rules: query on a preset");
      ram[O+0x52d4]=1; ram[O+0x5300]=0; a->on_frame(); CHECK(said.back()=="My Rules. Duel, assigned, 2 of 5. Last Update: 2026/12/07.","original rules: back to My Rules, the column again");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Original Rules. My Rules. Duel, assigned, 2 of 5. Last Update: 2026/12/07.","original rules: query on a kept rule");
      ram[AS]=0xffffffffu; a->on_frame();
      // The slot menu.
      ram[O+0x3dc]=0x80000; a->on_frame(); CHECK(said.back()=="Edit, 1 of 4.","original rules: the slot menu opens on Edit");
      ram[O+0x532c]=3; a->on_frame(); CHECK(said.back()=="Delete, 4 of 4.","original rules: Delete on a kept rule");
      ram[O+0x532c]=2; a->on_frame(); CHECK(said.back()=="Assign to Battles, 3 of 4.","original rules: Assign to Battles");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: menu, no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Original Rules. My Rules. Duel, 2 of 5. Last Update: 2026/12/07. Assign to Battles, 3 of 4.","original rules: query on the menu");
      ram[O+0x3dc]=0; a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/07.","original rules: menu closed, the slot again");
      ram[O+0x52d4]=0; a->on_frame(); ram[O+0x3dc]=0x80000; a->on_frame(); CHECK(said.back()=="Assign to Battles, unavailable, 3 of 4.","original rules: an empty slot greys Assign to Battles");
      ram[O+0x532c]=3; a->on_frame(); CHECK(said.back()=="Delete, unavailable, 4 of 4.","original rules: and Delete");
      ram[O+0x532c]=1; a->on_frame(); CHECK(said.back()=="Change Name, 2 of 4.","original rules: not Change Name");
      ram[O+0x532c]=0; a->on_frame(); CHECK(said.back()=="Edit, 1 of 4.","original rules: nor Edit");
      auto mguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[O+0x532c]=ram[O+0x532c]==0?1:0; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before,what); ram[ad]=was; a->on_frame(); };
      mguard(O+0x5328,9,"original rules: menu widget not a list, silent");
      mguard(O+0x5334,4,"original rules: menu not four items, silent");
      mguard(O+0x5300,1,"original rules: no menu over the presets, silent");
      ram[O+0x532c]=4; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: menu cursor out of range, silent");
      ram[O+0x532c]=0; ram[O+0x3dc]=0; ram[O+0x52d4]=1; a->on_frame();
      CHECK(said.back()=="Original Rules. My Rules. Duel, 2 of 5. Last Update: 2026/12/07.","original rules: back from a screen it could not read, the heading again");
      // Delete this rule?
      ram[O+0x3dc]=0x400000; a->on_frame(); CHECK(said.back()=="Delete this rule? No.","original rules: Delete's box opens on No");
      ram[BOX+4]=0; a->on_frame(); CHECK(said.back()=="Yes.","original rules: Yes");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: box, no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Original Rules. My Rules. Duel, 2 of 5. Last Update: 2026/12/07. Delete this rule? Yes.","original rules: query on the box");
      ram[BOX+4]=1; a->on_frame(); CHECK(said.back()=="No.","original rules: No");
      auto bguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[BOX+4]=ram[BOX+4]==0?1:0; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before,what); ram[ad]=was; ram[BOX+4]=1; a->on_frame(); a->on_frame(); };
      bguard(BOX,8,"original rules: box widget not a row, silent");
      bguard(BOX+0xc,2,"original rules: box not two answers, silent");
      bguard(O+0x5300,1,"original rules: no box over the presets, silent");
      ram[O+0x3dc]=0x400000; ram[BOX+4]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: box cursor out of range, silent");
      ram[BOX+4]=1; a->on_frame(); a->on_frame();
      ram[O+0x3dc]=0; rule(1,"",0); ram[R+0x154]='D'; a->on_frame(); CHECK(said.back()=="No Rule, 2 of 5. Choose original battle rules of your own design.","original rules: deleted, the slot empty");
      rule(1,"Duel",0x7eac384e); a->on_frame(); CHECK(said.back()=="Duel, 2 of 5. Last Update: 2026/12/07.","original rules: kept again");
      ram[O+0x3dc]=0x1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: something else open, silent");
      ram[O+0x3dc]=0x80000|0x400000; a->on_frame(); CHECK(said.size()==k,"original rules: two things open, silent");
      ram[O+0x3dc]=0; a->on_frame(); CHECK(said.back()=="Original Rules. My Rules. Duel, 2 of 5. Last Update: 2026/12/07.","original rules: back from what it could not read, the heading again");
      ram[O+0x5300]=1; a->on_frame(); ram[O+0x3dc]=0x800000; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: no Change Name over the presets, silent");
      ram[O+0x3dc]=0; a->on_frame(); CHECK(said.back()=="Original Rules. Preset Rules. Off. (Skill), 2 of 5. A technical rule.","original rules: and the heading again after it");
      ram[O+0x5300]=0; a->on_frame();
      // The start menu's words left under the screen don't speak through it.
      ram[0x096aebe8]=8; k=said.size(); for(int i=0;i<30;i++) a->on_frame(); CHECK(said.size()==k,"original rules: the start menu under it, silent"); ram[0x096aebe8]=0; a->on_frame();
      // Change Name: the PSP's notice, then its keyboard on the request at +0x5710.
      const uint32_t RQ=O+0x5710, FD=O+0x5790, FT=O+0x54fc;
      ram[O+0x3dc]=0x800000; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: the notice before the keyboard, nothing from the list");
      a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1&&said.back().rfind("Original Rules",0)!=0,"original rules: the notice, not the list's query");
      auto nstr=[&](uint32_t at,const char* s,uint32_t units){ for(uint32_t i=0;i<units;i++) ram[at+2*i]=0; for(uint32_t i=0;s[i];i++) ram[at+2*i]=(uint8_t)s[i]; };
      ram[0x096aebf4]=0; ram[RQ]=0x40; ram[RQ+0x30]=1; ram[RQ+0x34]=FD; ram[FD+0x10]=1; ram[FD+0x20]=0; ram[FD+0x28]=0; ram[FD+0x24]=0x101; ram[FD+0x30]=12;
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: request without text, not yet the keyboard");
      nstr(FT,"Duel",13); ram[FD+0x20]=FT; ram[FD+0x28]=FT; a->on_frame();
      CHECK(said.back().rfind("Rule Name Entry. ",0)==0&&said.back().find("D u e l")!=std::string::npos,"original rules: the keyboard, its title and the name");
      const std::string again=said.back();
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Rule Name Entry. ",0)==0&&said.back().find("Start to finish.")!=std::string::npos,"original rules: keyboard query");
      auto oguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; a->on_frame(); ram[ad]=was; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before+1&&said.back()==again,what); };
      oguard(FD+0x20,FT+2,"original rules: keyboard text read elsewhere, not the keyboard");
      oguard(FD+0x28,FT+2,"original rules: keyboard text written elsewhere, not the keyboard");
      oguard(RQ+0x34,FD+4,"original rules: request field elsewhere, not the keyboard");
      oguard(RQ+0x30,2,"original rules: two fields, not the keyboard");
      oguard(RQ,0x44,"original rules: another request size, not the keyboard");
      oguard(O+0x3dc,0x80000,"original rules: the menu, not the keyboard");
      oguard(O+0x3d8,7,"original rules: the editor, not the keyboard");
      oguard(HO,0,"original rules: no screen, not the keyboard");
      // Finished: the name kept and the list back, said once.
      rule(1,"Rival",0x7eac384e); ram[O+0x3dc]=0; a->on_frame(); CHECK(said.back()=="Rival, 2 of 5. Last Update: 2026/12/07.","original rules: back from the keyboard, the new name");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: back from the keyboard, said once");
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Original Rules. My Rules. Rival",0)==0,"original rules: the request left behind is not the keyboard");
      // The rule editor with none of its screen there: silent, and the list again after it.
      ram[O+0x3d8]=7; ram[O+0x52d4]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: the editor, silent");
      a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1&&said.back().rfind("Original Rules",0)!=0,"original rules: the editor, not the list's query");
      ram[O+0x3d8]=2; ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="Rival, 2 of 5. Last Update: 2026/12/07.","original rules: back from the editor, the slot");
      // The rule editor (addendum 114): state 7, the categories' widget at +0x428 and the rows'
      // at +0x454, the rule copied at +0x5364 with its 21 balance values from +0x1a, the value
      // kept for the row at +0x54cc, the step while changing at +0x54d4 (+0x54d8 to +0x54dc).
      { put4(1,120,"Adjusts battle system and balance settings."); put4(1,121,"Disables selected items"); put4(1,122,"Disables selected accessories.");
        put4(1,123,"Disables selected Summonstones."); put4(1,124,"Disables selected battle settings."); put4(1,125,"This is a confirmation screen. Preset rules cannot be altered.");
        const int nm[21]={0,1,2,3,4,5,6,7,8,9,10,11,29,30,31,36,37,38,39,40,35};
        const int hp[21]={12,13,14,15,16,17,18,19,20,21,22,23,32,33,34,41,42,43,44,45,46};
        for(int i=0;i<21;i++){ char b[24]; snprintf(b,sizeof b,"Name %d",i); put4(7,nm[i],b); snprintf(b,sizeof b,"Help %d",i); put4(7,hp[i],b); }
        put4(2,35,"Return category settings to default?"); put4(2,39,"Calendar Bonus"); put4(2,40,"Artifacts");
        put4(2,44,"Disable all calendar bonuses."); put4(2,45,"Disable artifacts");
        const uint32_t RU=O+0x5364, VA=RU+0x1a;
        auto rname=[&](const char* s){ for(uint32_t i=0;i<13;i++) ram[RU+2*i]=0; for(uint32_t i=0;s[i];i++) ram[RU+2*i]=(uint8_t)s[i]; };
        auto val=[&](int r,int v){ ram[VA+2*(uint32_t)r]=(uint32_t)v&0xffffu; };
        rname("Rival"); for(int i=0;i<21;i++) val(i,100+i);
        ram[O+0x428]=10; ram[O+0x42c]=0; ram[O+0x434]=4; ram[O+0x454]=12; ram[O+0x458]=0; ram[O+0x460]=20;
        ram[O+0x54c8]=0xffffffffu; ram[O+0x54cc]=0; ram[O+0x564]=0x3d; ram[O+0x566]=0; ram[O+0x56c]=0x3e; ram[O+0x56e]=0;
        ram[O+0x52d4]=1; ram[O+0x3dc]=2; ram[O+0x3d8]=7; k=said.size(); a->on_frame();
        CHECK(said.size()==k+1&&said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0.","rule editor: arrival, the rule, the category and the first setting");
        k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: no repeat");
        for(int i=1;i<21;i++){ ram[O+0x458]=(uint32_t)i; a->on_frame(); char b[96]; snprintf(b,sizeof b,"Name %d: %d, %d of 21. Help %d.",i,100+i,i+1,i);
          CHECK(said.back()==b,"rule editor: each balance setting, its name, value and help"); }
        ram[O+0x458]=11; a->on_frame(); val(11,-10); a->on_frame(); CHECK(said.back()=="Name 11: -10.","rule editor: a value below zero");
        ram[O+0x54c8]=11; ram[O+0x54cc]=7; a->on_frame(); CHECK(said.back()=="Name 11: 7.","rule editor: the value kept for the row, ahead of the copy");
        ram[O+0x458]=12; a->on_frame(); CHECK(said.back()=="Name 12: 112, 13 of 21. Help 12.","rule editor: the kept value only for its own row");
        ram[O+0x54c8]=0xffffffffu; ram[O+0x458]=0; a->on_frame();
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0. Square: return the category to default.","rule editor: query on the rows");
        // Changing a value: the step times the setting's size, from its base.
        ram[O+0x54c8]=0; ram[O+0x54cc]=100; ram[O+0x54d4]=3; ram[O+0x54d8]=0; ram[O+0x54dc]=9; ram[O+0x3dc]=0x100002; a->on_frame();
        CHECK(said.back()=="Changing: 30.","rule editor: changing, the value first");
        ram[O+0x54d4]=4; a->on_frame(); CHECK(said.back()=="40.","rule editor: the value as it changes");
        k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: changing, no repeat");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 40, 1 of 21. Help 0. Changing: 40. Left and Right to change, Square for the default, Cross to keep.","rule editor: query while changing");
        auto eguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[O+0x54d4]=ram[O+0x54d4]==4?5:4; size_t before=said.size(); a->on_frame();
          CHECK(said.size()==before,what); ram[ad]=was; ram[O+0x54d4]=4; a->on_frame(); };
        eguard(O+0x54c8,1,"rule editor: changing another row, silent");
        eguard(O+0x54d8,0xffffffffu,"rule editor: lowest step below zero, silent");
        eguard(O+0x54dc,0xffffffffu,"rule editor: highest step below the lowest, silent");
        eguard(O+0x54dc,10000,"rule editor: highest step too high, silent");
        eguard(O+0x54d8,6,"rule editor: step below the lowest, silent");
        eguard(O+0x54dc,3,"rule editor: step above the highest, silent");
        ram[O+0x5300]=1; ram[O+0x54d4]=5; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: no changing on a preset, silent");
        ram[O+0x5300]=0; ram[O+0x54d4]=4; a->on_frame(); a->on_frame();
        ram[O+0x3dc]=2; ram[O+0x54cc]=40; a->on_frame(); CHECK(said.back()=="Name 0: 40.","rule editor: kept, the setting again");
        ram[O+0x458]=1; ram[O+0x54c8]=1; ram[O+0x54d4]=99; ram[O+0x54dc]=99; ram[O+0x3dc]=0x100002; a->on_frame(); CHECK(said.back()=="Changing: 10000.","rule editor: a setting counted from 1, in hundreds");
        ram[O+0x3dc]=2; ram[O+0x54cc]=10000; a->on_frame(); ram[O+0x458]=11; ram[O+0x54c8]=11; ram[O+0x54d4]=0; ram[O+0x3dc]=0x100002; a->on_frame();
        CHECK(said.back()=="Changing: -100.","rule editor: Bravery Bonus counted from -100");
        ram[O+0x3dc]=2; ram[O+0x54cc]=0xffffff9cu; a->on_frame(); CHECK(said.back()=="Name 11: -100.","rule editor: kept below zero");
        ram[O+0x458]=9; ram[O+0x54c8]=9; ram[O+0x54d4]=19; ram[O+0x54dc]=29; ram[O+0x3dc]=0x100002; a->on_frame(); CHECK(said.back()=="Changing: 20.","rule editor: a setting counted from 1, in ones");
        ram[O+0x3dc]=2; ram[O+0x54cc]=20; a->on_frame(); ram[O+0x458]=20; ram[O+0x54c8]=20; ram[O+0x54d4]=4; ram[O+0x3dc]=0x100002; a->on_frame(); CHECK(said.back()=="Changing: 5.","rule editor: the last setting counted from 1");
        ram[0x096aebe8]=8; k=said.size(); for(int i=0;i<30;i++) a->on_frame(); CHECK(said.size()==k,"rule editor: the start menu under it, silent"); ram[0x096aebe8]=0; a->on_frame();
        a->detach(); CHECK(a->attach(&h),"rule editor: attach while changing"); k=said.size(); a->on_frame();
        CHECK(said.size()==k+1&&said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 20: 5, 21 of 21. Help 20. Changing: 5.","rule editor: attaching while changing, the heading and the value");
        ram[O+0x3dc]=2; ram[O+0x54cc]=5; a->on_frame(); ram[O+0x458]=0; ram[O+0x54c8]=0; ram[O+0x54cc]=40; a->on_frame();
        // Square: back to the defaults, asked first.
        ram[BOX]=9; ram[BOX+4]=1; ram[BOX+0xc]=1; ram[O+0x3dc]=0x200002; a->on_frame(); CHECK(said.back()=="Return category settings to default? No.","rule editor: the default box opens on No");
        ram[BOX+4]=0; a->on_frame(); CHECK(said.back()=="Yes.","rule editor: Yes");
        k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: box, no repeat");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 40, 1 of 21. Help 0. Return category settings to default? Yes.","rule editor: query on the box");
        auto dguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[BOX+4]=ram[BOX+4]==0?1:0; size_t before=said.size(); a->on_frame();
          CHECK(said.size()==before,what); ram[ad]=was; ram[BOX+4]=0; a->on_frame(); };
        dguard(BOX,8,"rule editor: box widget not a row, silent");
        dguard(BOX+0xc,2,"rule editor: box not two answers, silent");
        dguard(O+0x5300,1,"rule editor: no box on a preset, silent");
        ram[BOX+4]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: box cursor out of range, silent");
        ram[BOX+4]=1; a->on_frame(); a->detach(); CHECK(a->attach(&h),"rule editor: attach on the box"); k=said.size(); a->on_frame();
        CHECK(said.size()==k+1&&said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 40, 1 of 21. Help 0. Return category settings to default? No.","rule editor: attaching on the box, the heading and the question");
        ram[O+0x3dc]=2; ram[O+0x54cc]=100; a->on_frame(); CHECK(said.back()=="Name 0: 100.","rule editor: back to the default, the value again");
        ram[O+0x3dc]=1; ram[O+0x458]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: something else open, silent");
        ram[O+0x3dc]=2; ram[O+0x3d8]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: its words left over the list, silent"); ram[O+0x3d8]=7;
        ram[O+0x3dc]=2; a->on_frame(); CHECK(said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 2: 102, 3 of 21. Help 2.","rule editor: back from what it could not read, the heading again");
        // L and R: the categories. The lists in the middle say only the category.
        ram[O+0x42c]=1; ram[O+0x460]=6; ram[O+0x458]=0; a->on_frame(); CHECK(said.back()=="Category 2 of 5. Disables selected items.","rule editor: the items category, its help with a stop");
        ram[O+0x458]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: items not read, silent");
        ram[O+0x3dc]=0x100002; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: no changing outside the balance settings, silent");
        ram[O+0x3dc]=2; a->on_frame();
        ram[O+0x42c]=3; ram[O+0x458]=0; a->on_frame(); CHECK(said.back()=="Category 4 of 5. Disables selected Summonstones.","rule editor: Summonstones");
        // The battle settings: disabled by the row's look.
        ram[O+0x42c]=4; ram[O+0x460]=1; a->on_frame(); CHECK(said.back()=="Category 5 of 5. Disables selected battle settings. Calendar Bonus, 1 of 2. Disable all calendar bonuses.","rule editor: the battle settings");
        ram[O+0x566]=0x32; a->on_frame(); CHECK(said.back()=="Calendar Bonus, disabled.","rule editor: Calendar Bonus disabled");
        ram[O+0x566]=0; a->on_frame(); CHECK(said.back()=="Calendar Bonus. Enabled.","rule editor: and enabled again");
        ram[O+0x56e]=0x32; ram[O+0x458]=1; a->on_frame(); CHECK(said.back()=="Artifacts, disabled, 2 of 2. Disable artifacts.","rule editor: Artifacts, disabled, its help with a stop");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Rival. Category 5 of 5. Disables selected battle settings. Artifacts, disabled, 2 of 2. Disable artifacts. Square: return the category to default.","rule editor: query on a battle setting");
        auto cguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[O+0x56e]=ram[O+0x56e]==0x32?0:0x32; size_t before=said.size(); a->on_frame();
          CHECK(said.size()==before,what); ram[ad]=was; ram[O+0x56e]=0x32; a->on_frame(); };
        cguard(O+0x56c,0x3d,"rule editor: the row's look for another slot, silent");
        cguard(O+0x460,2,"rule editor: not two battle settings, silent");
        cguard(O+0x3dc,0x100002,"rule editor: no changing a battle setting, silent");
        ram[O+0x42c]=0; ram[O+0x458]=0; ram[O+0x460]=20; a->on_frame(); CHECK(said.back()=="Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0.","rule editor: back to the balance settings");
        // Each guard on the object on its own, with the row moved so a missed guard would speak.
        auto rguard=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[O+0x458]=ram[O+0x458]==0?1:0; size_t before=said.size(); a->on_frame();
          CHECK(said.size()==before,what); ram[ad]=was; ram[O+0x458]=0; a->on_frame(); a->on_frame(); };
        rguard(O+0x428,11,"rule editor: categories not a row, silent");
        rguard(O+0x434,3,"rule editor: not five categories, silent");
        rguard(O+0x42c,5,"rule editor: category out of range, silent");
        rguard(O+0x454,8,"rule editor: rows not a list, silent");
        rguard(O+0x460,19,"rule editor: not 21 balance settings, silent");
        rguard(O+0x3d8,3,"rule editor: another state, silent");
        rguard(P4+0x18,0x80000000u,"rule editor: table of categories out of reach, silent");
        rguard(O+0x52d0,9,"rule editor: the list under it not there, silent");
        ram[O+0x458]=21; k=said.size(); a->on_frame(); CHECK(said.size()==k,"rule editor: row past the last, silent");
        ram[O+0x458]=0; a->on_frame(); a->on_frame();
        rname(""); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("No Name. Category 1 of 5.",0)==0,"rule editor: no name, the game's own");
        { rname(""); for(uint32_t i=0;i<13;i++) ram[RU+2*i]='z'; val(0,0); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("No Name. Category 1 of 5.",0)==0,"rule editor: a name with no end in its 12, the game's own"); val(0,100); }
        rname("Rival");
        // A preset: shown only, its line said, nothing to change.
        ram[O+0x3d8]=2; ram[O+0x3dc]=0; a->on_frame(); ram[O+0x5300]=1; a->on_frame(); ram[O+0x3d8]=7; ram[O+0x3dc]=2; rname("Official"); a->on_frame();
        CHECK(said.back()=="Official. This is a confirmation screen. Preset rules cannot be altered. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0.","rule editor: a preset, its line after its name");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Official. This is a confirmation screen. Preset rules cannot be altered. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0.","rule editor: query on a preset, no Square");
        ram[O+0x458]=1; a->on_frame(); CHECK(said.back()=="Name 1: 101, 2 of 21. Help 1.","rule editor: a preset's settings");
        ram[O+0x3d8]=2; ram[O+0x3dc]=0; a->on_frame(); ram[O+0x5300]=0; a->on_frame(); ram[O+0x3d8]=7; ram[O+0x3dc]=2; rname("Rival"); ram[O+0x458]=0; a->on_frame();
        a->detach(); CHECK(a->attach(&h),"rule editor: attach again"); k=said.size(); a->on_frame();
        CHECK(said.size()==k+1&&said.back()=="Rival. Category 1 of 5. Adjusts battle system and balance settings. Name 0: 100, 1 of 21. Help 0.","rule editor: attaching again, the heading again");
        ram[O+0x3d8]=2; ram[O+0x3dc]=0; ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="Rival, 2 of 5. Last Update: 2026/12/07.","rule editor: back to the list, the slot");
        ram[O+0x428]=0; ram[O+0x454]=0; a->on_frame(); }
      // Each guard on the object on its own, with the row moved so a missed guard would speak.
      auto oog=[&](uint32_t ad,uint32_t bad,const char* what){ uint32_t was=ram[ad]; ram[ad]=bad; ram[O+0x52d4]=ram[O+0x52d4]==1?3:1; size_t before=said.size(); a->on_frame();
        CHECK(said.size()==before,what); ram[ad]=was; a->on_frame(); };
      oog(O+0x52d0,9,"original rules: rows not a list, silent");
      oog(O+0x52dc,5,"original rules: rows not five, silent");
      oog(O+0x52fc,8,"original rules: columns not a row, silent");
      oog(O+0x5308,2,"original rules: columns not two, silent");
      oog(O+0x5300,2,"original rules: column out of range, silent");
      oog(O+0xd4,0,"original rules: no pak, silent");
      oog(O+0xd4,PH4+2,"original rules: pak word not aligned, silent");
      oog(O+0x3d8,3,"original rules: another state, silent");
      oog(HO,O+2,"original rules: hold not aligned, silent");
      { std::vector<std::pair<uint32_t,uint32_t>> cp; for(auto& e:ram) if(e.first>=O&&e.first<O+0x6000) cp.push_back(e);
        for(auto& e:cp) ram[e.first-O+0x01bd8000]=e.second;
        ram[0x01bd8000+0x52d4]=4; ram[HO]=0x01bd8000; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: the hold's word off the screen, a copy of the screen there, silent");
        ram[HO]=O; a->on_frame(); }
      ram[O+0x52d4]=5; k=said.size(); a->on_frame(); CHECK(said.size()==k,"original rules: row out of range, silent");
      ram[O+0x52d4]=1; a->on_frame(); CHECK(said.back()=="Original Rules. My Rules. Rival, 2 of 5. Last Update: 2026/12/07.","original rules: back from no screen, the heading again");
      a->detach(); CHECK(a->attach(&h),"original rules: attach again"); k=said.size(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Original Rules. My Rules. Rival, 2 of 5. Last Update: 2026/12/07.","original rules: attaching again, the heading again");
      ram[HO]=0; a->on_frame(); k=said.size(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1&&said.back().rfind("Original Rules",0)!=0,"original rules: gone, not the query's"); }
    ram=saved; a->on_frame(); }
  // Field reader (static chain 0x089D83D8 -> controller -> +0x6D0)
  ram[0x096aebe8]=0; ram[0x096aebec]=0; ram[0x096aec14]=0; ram[0x096aec1c]=0; ram[0x096aea6c]=0; ram[0x096aea78]=0;
  ram[0x089d83d8]=0; k=said.size();
  a->command(oga::Command::WhereAmI); CHECK(said.size()>k && said.back()=="Not on the field.","no field: refuses");
  ram[0x089d83d8]=0x08b83714u; ram[0x08b83714+0x6d0]=0;   // controller, no player (cutscene)
  CHECK(!oga::dissidia012::FieldLiveForTest(),"cutscene not live");
  ram[0x08b83714+0x6d0]=0x0976b250u;
  ram[0x08b83714+0x38]=8; ram[0x08b83714+0x40]=0xffffffffu;   // cell (8,-1)
  ram[0x0976b250+0x30]=0x42680000u; ram[0x0976b250+0x34]=0xbf333333u; ram[0x0976b250+0x38]=0x41a00000u;
  CHECK(oga::dissidia012::FieldLiveForTest(),"field live via chain");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","field position spoken");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"field stays quiet on frame");
  {
    // Gateways (addendum 81): gate manager at ctrl+0x88, anchor points in the world manager,
    // camera vector at 0x08BAEA90 (stick-up heading is atan2(x, z) of it; counterclockwise is left).
    auto F=[](float f){ uint32_t u; memcpy(&u,&f,4); return u; };
    const uint32_t C=0x08b83714u, GM=0x095d75c0u, WM=0x09aef8d8u, PT=0x09600000u, CP=0x09600800u, CAM=0x08baea90u;
    auto pt=[&](int i,float x,float z){ ram[PT+0x3c*i+0x24]=F(x); ram[PT+0x3c*i+0x2c]=F(z); };
    auto gate=[&](int k,uint32_t A,int enter,uint32_t B,int point,uint32_t state){ uint32_t e=GM+4+0x14*k; ram[e]=A; ram[e+4]=B; ram[e+12]=state; ram[A+4]=(uint16_t)enter; ram[B+2]=(uint16_t)point; };
    ram[C+0x88]=GM; ram[GM]=4; ram[WM+0x210]=0xFFFFFFFFu; ram[WM+0x6c]=PT; ram[WM+0x58]=CP; ram[CP]=4;
    pt(1,58,80); pt(2,59,21); pt(3,18,20);
    gate(0,0x09601000u,0,0x09601100u,1,0);        // 60 units toward +Z
    gate(1,0x09601010u,-1,0x09601110u,2,0);       // scenery: not a gateway
    gate(2,0x09601020u,0,0x09601120u,3,0);        // 40 units toward -X
    gate(3,0x09601030u,0,0x09601130u,2,5);        // spent
    ram[CAM]=F(1); ram[CAM+4]=0; ram[CAM+8]=0;    // stick up walks toward +Z
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","gateways nearest first with sides");
    ram[CAM]=0; ram[CAM+8]=F(-1);                 // stick up walks toward -X
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units ahead, 60 units right.","sides turn with the camera");
    ram[CAM]=F(0.7071f); ram[CAM+8]=F(-0.7071f);  // toward (-X, +Z): 45 degrees between them
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units ahead left, 60 units ahead right.","eighths");
    ram[CAM]=F(-1); ram[CAM+8]=0;                 // toward -Z
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units right, 60 units behind.","behind");
    ram[CAM+4]=F(0.9f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","camera vector too long with its tilt: distances only");
    ram[CAM+4]=0; ram[CAM]=F(0.5f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","short camera vector: distances only");
    ram[CAM]=F(1.2f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","long camera vector: distances only");
    ram[CAM]=F(1); ram[CAM+4]=F(-0.6f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","tilted down: distances only");
    // Addendum 136: a unit vector pitched up or down still gives the heading of its level part.
    ram[CAM]=F(0.8f); ram[CAM+4]=F(0.6f); ram[CAM+8]=0;   // toward +Z, looking up
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","pitched-up unit camera: sides kept");
    ram[CAM+4]=F(-0.6f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","pitched-down unit camera: sides kept");
    ram[CAM]=0; ram[CAM+4]=F(0.6f); ram[CAM+8]=F(-0.8f);   // toward -X, looking up
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units ahead, 60 units right.","pitched camera: the level part turns the sides");
    ram[CAM]=F(0.3141f); ram[CAM+4]=F(0.4863f); ram[CAM+8]=F(-0.8154f);   // as read at the wall on the disc
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units ahead, 60 units right.","pitch read on the disc: sides kept");
    ram[CAM]=F(0.48f); ram[CAM+4]=F(0.8773f); ram[CAM+8]=0;   // level part 0.23: past 60 degrees
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","steep camera: distances only");
    ram[CAM+4]=F(-0.8773f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","steep down camera: distances only");
    ram[CAM]=F(0.52f); ram[CAM+4]=F(0.8542f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","just under 60 degrees: sides kept");
    ram[CAM]=F(0.8f); ram[CAM+4]=F(0.9f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","pitched but too long: distances only");
    ram[CAM]=F(0.6f); ram[CAM+4]=F(0.5f); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","pitched but too short: distances only");
    ram[CAM+4]=F(std::nanf("")); ram[CAM]=F(1); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units, 60 units.","NaN tilt: distances only");
    ram[CAM]=F(1); ram[CAM+8]=0;
    ram[CAM+4]=0;
    ram[0x09601024]=0xFFFF; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","one gateway");
    ram[0x09601024]=0;
    ram[GM+4+0x14*2+12]=5; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","spent gate skipped");
    ram[GM+4+0x14*2+12]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","other states kept");
    ram[GM+4+0x14*2+12]=0;
    ram[0x09601122]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","point past the count skipped");
    ram[0x09601122]=0xFFFF; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","negative point skipped");
    ram[0x09601122]=3;
    ram[CP]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","point count bounds");
    ram[CP]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","no points: no gateways");
    ram[CP]=257; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","too many points: no gateways");
    ram[CP]=256; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","256 points allowed");
    ram[CP]=4;
    ram[GM]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","no gates");
    ram[GM]=129; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","gate count bound");
    ram[GM]=128; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","128 gates allowed");
    // Chapter 6's field read 65 entries after one gateway was spent (the manager appends an
    // entry); the 64 bound dropped every gateway on the field.
    ram[GM]=65; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","65 gates allowed (Chapter 6 field after a gateway)");
    ram[GM]=64; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","64 gates allowed");
    // Scenario 013's Prologue field reads 33 entries; the old bound of 32 dropped every gateway.
    ram[GM]=33; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","33 gates allowed (Scenario 013 field)");
    ram[GM]=2; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","gate count read");
    ram[GM]=4;
    for (uint32_t bad : {0x095d7702u, 0x07000000u}) {   // a gate list that would read, at a bad address
      ram[bad]=1; ram[bad+4]=0x09601000u; ram[bad+8]=0x09601100u; ram[bad+16]=0; ram[C+0x88]=bad;
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.",bad&3?"unaligned gate manager":"gate manager out of RAM");
    }
    ram[C+0x88]=GM;
    ram[GM+4]=0x07000000u; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 40 units left.","bad record A skipped");
    ram[GM+4]=0x09601000u; ram[GM+8]=0x09601102u; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 40 units left.","bad record B skipped");
    ram[GM+8]=0x09601100u;
    { // Addendum 174: a region gate -- the map-to-map exit (Main Scenario 013 Chapter 8's
      // post-Garland pocket) -- has no entry key (key -1) yet the gate tester enters it by its
      // phase 3: the A word at +8 has bit 2, the A s16 at +0x10 is 0 or more, and the B s16 at
      // +0x0E names a jump-tag volume. Listed it speaks as an unnamed "Gateway".
      pt(2,58,40);                                   // 20 units ahead
      auto rg=[&](uint32_t a8,uint16_t w10,uint16_t be,uint32_t st){
        gate(1,0x09601010u,-1,0x09601110u,2,st);
        ram[0x09601010u+8]=a8; ram[0x09601010u+0x10]=w10; ram[0x09601110u+0x0E]=be; };
      ram[0x09601010u+0x12]=0; ram[0x09601010u+0x0E]=0;
      rg(5u,79u,3u,0);
      a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20. Gateways: 20 units ahead, 40 units left, 60 units ahead.","region gate listed with the keyed ones");
      ram[0x09601004]=0xFFFF; ram[0x09601024]=0xFFFF;   // the keyed gates closed: the region gate alone
      a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20. Gateway: 20 units ahead.","region gate alone, unnamed");
      rg(1u,79u,3u,0); a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20.","region gate needs the bit in the A word at +8");
      rg(5u,0xFFFFu,3u,0); a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20.","region gate needs the A s16 at +0x10 at least 0");
      rg(5u,79u,0xFFFFu,0); a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20.","region gate needs a jump-tag volume");
      rg(5u,79u,3u,5); a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="On the field. Position 58, 20.","spent region gate skipped");
      rg(5u,79u,3u,0);
      ram[0x09601010u+8]=0; ram[0x09601010u+0x10]=0; ram[0x09601110u+0x0E]=0; ram[0x09601004]=0; ram[0x09601024]=0; pt(2,59,21);
    }
    ram[WM+0x58]=CP+2; ram[CP+2]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","bad count pointer");
    ram[WM+0x58]=CP; ram[WM+0x6c]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","no point table");
    ram[WM+0x6c]=PT;
    ram[WM+0x210]=1; ram[0x6c]=PT; ram[0x58]=CP; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","unknown world object");
    ram[0x6c]=0; ram[0x58]=0; ram[WM+0x210]=0; ram[WM+0x108+0x6c]=PT; ram[WM+0x108+0x58]=CP; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.","world object 0 is manager+0x108");
    ram[WM+0x108+0x6c]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20.","world object 0 read at +0x108");
    ram[WM+0x210]=0xFFFFFFFFu;
    { // Routes on foot (addendum 128): the world object's collision mesh, ground faces 0x2Dxx.
      // A wall at z 40..44 from x 30 eastward stands between her (58, 20) and the gate ahead.
      const uint32_t HD=0x09650000u, PS=0x09651000u, FC=0x09652000u;
      auto P=[&](int i,float x,float z){ ram[PS+16*i]=F(x); ram[PS+16*i+4]=0; ram[PS+16*i+8]=F(z); ram[PS+16*i+12]=F(1); };
      auto Q=[&](int f,uint32_t flags,int shape,std::vector<int> v){ uint32_t A=FC+24*f; ram[A]=flags; ram[A+4]=shape; for(size_t j=0;j<v.size();j++) ram[A+8+2*(uint32_t)j]=(uint32_t)v[j]; };
      P(0,0,0); P(1,150,0); P(2,150,40); P(3,0,40); P(4,30,40); P(5,30,44); P(6,0,44); P(7,150,44); P(8,150,100); P(9,0,100);
      Q(0,0x2d00,2,{0,1,2,3}); Q(1,0x2d05,2,{3,4,5,6}); Q(2,0x2d00,1,{6,7,8}); Q(3,0x2d00,1,{6,9,8}); Q(4,0x0c00,2,{4,2,7,5});   // the fourth wound the other way
      ram[HD+0x10]=F(0); ram[HD+0x18]=F(0); ram[HD+0x1c]=F(150); ram[HD+0x24]=F(100); ram[HD+0x34]=10; ram[HD+0x40]=5;
      const std::string flat="On the field. Position 58, 20. Gateways: 40 units left, 60 units ahead.";
      a->command(oga::Command::WhereAmI); CHECK(said.back()==flat,"routes: no mesh, straight lines");
      ram[WM+4]=HD; ram[WM+8]=PS; ram[WM+0x14]=FC;
      const std::string way="On the field. Position 58, 20. Gateways: 40 units left; 86 units on foot: ahead left 35 units, then bear right.";
      const std::string shut="On the field. Position 58, 20. Gateways: 40 units left; 60 units ahead, no way on foot.";
      uint32_t nf=5; auto W=[&](const std::string& want,const char* m){ ram[HD+0x40]=++nf; a->command(oga::Command::WhereAmI); CHECK(said.back()==want,m); };
      W(way,"routes: round the wall's end, a bend");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==way,"routes: the same mesh again");
      ram[FC+24+8]=10; W(shut,"routes: a point past the count leaves the gap shut");
      ram[FC+24+8]=3; ram[PS+16*4]=F(NAN); W(shut,"routes: a NaN point leaves the gap shut");
      ram[PS+16*4]=F(30); ram[PS+16*4+8]=F(NAN); W(shut,"routes: a NaN Z leaves the gap shut");
      ram[PS+16*4+8]=F(40); ram[FC+24+4]=3; W(shut,"routes: an unknown shape leaves the gap shut");
      ram[FC+24+4]=2; ram[FC+24]=0x0c05; W(shut,"routes: a wall face isn't ground");
      ram[FC+24]=0x2d05; W(way,"routes: the gap open again");
      ram[FC+24*4]=0x2d00; W("On the field. Position 58, 20. Gateways: 40 units left; 60 units ahead.","routes: a clear line, straight");
      ram[FC+24*4]=0x0c00;
      // A gap one cell wide on a slant: its cells meet only at their corners, so no way through.
      P(10,9.7f,40); P(11,10.3f,40); P(12,14.3f,44); P(13,13.7f,44); ram[HD+0x34]=14; ram[FC+24+8]=10; ram[FC+24+10]=11; ram[FC+24+12]=12; ram[FC+24+14]=13;
      W(shut,"routes: no cutting between corners");
      ram[HD+0x34]=10; ram[FC+24+8]=3; ram[FC+24+10]=4; ram[FC+24+12]=5; ram[FC+24+14]=6;
      pt(3,60,40.5f); W("On the field. Position 58, 20. Gateways: 20 units ahead; 86 units on foot: ahead left 35 units, then bear right.","routes: a gate in the wall, the nearest ground before it");
      pt(3,0.5f,80); W("On the field. Position 58, 20. Gateways: 84 units ahead left; 86 units on foot: ahead left 35 units, then bear right.","routes: a slight corner, one stretch");
      pt(3,130,20); W("On the field. Position 58, 20. Gateways: 72 units right; 86 units on foot: ahead left 35 units, then bear right.","routes: the shorter way first");
      ram[HD+0x40]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 60 units ahead, 72 units right.","routes: no faces, straight lines");
      pt(3,18,20);
      ram[FC]=0x0100; W(flat,"routes: off the ground, straight lines");
      ram[FC]=0x2d00; W(way,"routes: back on the ground");
      for (auto bad : std::vector<std::pair<uint32_t,uint32_t>>{{HD+0x34,0},{HD+0x34,20001},{HD+0x1c,F(-1)},{HD+0x24,F(0)},{HD+0x1c,F(511)},{HD+0x10,F(NAN)},{HD+0x24,F(NAN)},{HD+0x10,F(-30000)}}) {
        uint32_t keep=ram[bad.first]; ram[bad.first]=bad.second; W(flat,"routes: a bad header, straight lines"); ram[bad.first]=keep; }
      ram[HD+0x10]=F(-20000); ram[HD+0x1c]=F(-19900); W(flat,"routes: a far mesh, straight lines");
      ram[HD+0x10]=F(0); ram[HD+0x1c]=F(150);
      ram[HD+0x1c]=F(509); W(way,"routes: a wide mesh read");
      ram[HD+0x1c]=F(150);
      ram[HD+0x40]=20001; a->command(oga::Command::WhereAmI); CHECK(said.back()==flat,"routes: too many faces");
      ram[HD+0x40]=20000; a->command(oga::Command::WhereAmI); CHECK(said.back()==way,"routes: 20000 faces allowed");
      for (uint32_t slot : {WM+4,WM+8,WM+0x14}) {   // each with its table copied there, so it would read
        const uint32_t keep=ram[slot]; const auto snap=ram;
        for (uint32_t bad : {keep+2, 0x07000000u}) {
          for (auto& e:snap) if(e.first>=keep&&e.first<keep+0x1000) ram[e.first-keep+bad]=e.second;
          ram[slot]=bad; W(flat,bad&3?"routes: a mesh pointer not aligned":"routes: a mesh pointer off RAM"); ram=snap; }
      }
      W(way,"routes: the mesh again");
      ram[WM+4]=0; ram[WM+8]=0; ram[WM+0x14]=0;
      a->command(oga::Command::WhereAmI); CHECK(said.back()==flat,"routes: mesh gone");
      { // Ground height (addendum 150 A): a two-tier grid. Lower ground at y 0, an upper
        // plateau at y 3 over x 40..150, z 40..75 between her (58, 20) and the gate (58, 80).
        // The height-unaware grid walked straight across the plateau; the height-aware one
        // must go round it through the lower west corridor (x < 40).
        const uint32_t HD=0x09653000u, PS=0x09654000u, FC=0x09655000u;
        auto P=[&](int i,float x,float y,float z){ ram[PS+16*i]=F(x); ram[PS+16*i+4]=F(y); ram[PS+16*i+8]=F(z); ram[PS+16*i+12]=F(1); };
        auto Q=[&](int f,uint32_t flags,int shape,std::vector<int> v){ uint32_t A=FC+24*f; ram[A]=flags; ram[A+4]=shape; for(size_t j=0;j<v.size();j++) ram[A+8+2*(uint32_t)j]=(uint32_t)v[j]; };
        P(0,0,0,0); P(1,150,0,0); P(2,150,0,40); P(3,0,0,40);
        P(4,40,0,40); P(5,40,3,40); P(6,150,3,40); P(7,150,3,75); P(8,40,3,75);
        P(9,40,0,75); P(10,150,0,75); P(11,40,0,100); P(12,0,0,100); P(13,150,0,100);
        Q(0,0x2d00,2,{0,1,2,3}); Q(1,0x2d00,2,{3,4,11,12}); Q(2,0x2d00,2,{5,6,7,8}); Q(3,0x2d00,2,{9,10,13,11});
        ram[HD+0x10]=F(0); ram[HD+0x18]=F(0); ram[HD+0x1c]=F(150); ram[HD+0x24]=F(100); ram[HD+0x34]=14; ram[HD+0x40]=4;
        ram[WM+4]=HD; ram[WM+8]=PS; ram[WM+0x14]=FC;
        ram[GM]=1; pt(1,58,80);
        a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="On the field. Position 58, 20. Gateway: 81 units on foot: ahead left 28 units, then bear right.","height: the route goes round the cliff, not over it");
        // A gate on the plateau above her: no step from y 0 to y 3 is allowed.
        pt(1,58,60); a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="On the field. Position 58, 20. Gateway: 40 units ahead, no way on foot.","height: the tier above is no way on foot");
        // A NaN height leaves its ground faces unreadable, so the lower corridor shuts.
        P(4,40,NAN,40); ram[HD+0x40]=6; pt(1,58,80); a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead, no way on foot.","height: a NaN height leaves the ground shut");
        ram[WM+4]=0; ram[WM+8]=0; ram[WM+0x14]=0; ram[GM]=4;
      }
    }
    pt(3,18,NAN); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","NaN point skipped");
    pt(3,NAN,20); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","NaN X skipped");
    pt(3,18,30000); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","far Z skipped");
    pt(3,-30000,20); a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateway: 60 units ahead.","far X skipped");
    pt(3,18,20);
    // More than three: the nearest three, nearest first (one more 50 units toward +X, one 70 toward -Z).
    ram[GM]=6; pt(0,108.6f,20); gate(4,0x09601040u,0,0x09601140u,0,0); pt(2,58,-50); gate(5,0x09601050u,0,0x09601150u,2,0);
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: 40 units left, 51 units right, 60 units ahead.","nearest three, rounded");
    ram[GM]=4; pt(2,59,21);
    // The gateway panel (addendum 83): the gate's key (A s16 +4) finds its record in the table
    // at *(0x08B82520 + 0xC) (mode word 1, records from +0x90); the record's +6 keys the KP
    // table at *(0x089D7384) (count at *(0x089D7380)+8), its +8 is the name in the field pak's
    // table 4, its +0xA bits turn Rules (2) and Skills (1) off. The pak's handle is at 0x08B834F4.
    { const uint32_t PK=0x09610000u, HD=0x09630000u, GC=0x08b82520u, GT=0x09640000u, KC=0x09641000u, KT=0x09641100u, PL=0x0976b250u;
      ram[PK]=0x7373656d; ram[PK+4]=0x6b617020; ram[PK+0xa]=10;
      auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PK+0x1000*(t+1); ram[PK+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
        for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; std::vector<uint32_t> u; for(const char* q=lines[m];*q;q++) u.push_back((uint8_t)*q);
          if(t==2 && (m==21||m==22)){ u.insert(u.begin(),'P'); u.insert(u.begin(),0x11); u.push_back(0x11); u.push_back('d'); }
          if(t==7 && m==1){ u.push_back(' '); u.push_back(0x1E); u.push_back(0x2F01); }
          ram[a2]=2*(uint32_t)(u.size()+1); for(size_t i=0;i<u.size();i++) ram[a2+2+2*(uint32_t)i]=u[i]; ram[a2+2+2*(uint32_t)u.size()]=0; off+=(uint32_t)u.size()+2; } };
      { std::vector<const char*> k0(36,"x"); k0[14]="Win battle"; k0[35]="None"; tab(0,k0); }
      { std::vector<const char*> w2(23,"x"); w2[21]="Enabled"; w2[22]="Disabled"; tab(2,w2); }
      tab(4,{"Forsaken Kingdom","Gateway to Departure"});
      tab(7,{"Destination","Back"});
      ram[0x08b834f4]=HD; ram[HD]=PK;
      auto rec=[&](int i,int key,int kp,int name,int bits){ uint32_t r=GT+0x90+0x14*i; ram[r]=(uint16_t)key; ram[r+6]=(uint16_t)kp; ram[r+8]=(uint16_t)name; ram[r+0xa]=(uint16_t)bits; };
      ram[GC]=1; ram[GC+0xc]=GT; ram[GT]=2; rec(0,3,40,0,0); rec(1,7,24,1,2);
      ram[0x089d7380]=KC; ram[KC+8]=2; ram[0x089d7384]=KT; ram[KT]=40; ram[KT+6]=31; ram[KT+0x14]=24; ram[KT+0x14+6]=14;
      ram[0x09601024]=7;
      ram[CAM]=F(1); ram[CAM+4]=0; ram[CAM+8]=0;
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: Gateway to Departure, 40 units left; 60 units ahead.","gateway named from its record");
      auto at=[&](float x){ ram[PL+0x30]=F(x); };
      at(21); k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Gateway to Departure. KP Chance: Win battle. Rules: Disabled. Skills: Enabled.","panel read near the gate");
      a->on_frame(); CHECK(said.size()==k+1,"panel no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 21, 20. Gateways: Gateway to Departure, 3 units left; 70 units ahead right.","named at the gate");
      k=said.size(); at(23.5f); a->on_frame(); at(21); a->on_frame(); CHECK(said.size()==k,"panel not repeated inside 6 units");
      at(22.1f); ram[GT+0x90+0x14+0xa]=1; at(24.5f); a->on_frame(); at(21.9f); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Gateway to Departure. KP Chance: Win battle. Rules: Enabled. Skills: Disabled.","panel again after 6 units, bits read");
      k=said.size(); at(30); a->on_frame(); at(22.5f); a->on_frame(); CHECK(said.size()==k,"panel waits for 4 units");
      at(21.9f); a->on_frame(); CHECK(said.size()==k+1,"panel inside 4 units");
      at(30); a->on_frame(); ram[GT+0x90+0x14+6]=25; ram[GT+0x90+0x14+0xa]=3; at(21); a->on_frame(); CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Disabled.","no KP record: None");
      ram[GT+0x90+0x14+6]=40; at(30); a->on_frame(); at(21); a->on_frame(); CHECK(said.back()=="Gateway to Departure. KP Chance: x. Rules: Disabled. Skills: Disabled.","KP line read from its record");
      ram[GT+0x90+0x14+6]=24; ram[GT+0x90+0x14+0xa]=2;
      struct Bad { uint32_t a, v; const char* m; } bads[] = {
        {GC,0,"mode 0: no record"}, {GC,2,"mode 2: no record"}, {GC+0xc,GT+2,"unaligned gateway table"}, {GT,1025,"gateway count bound"},
        {GT,1,"gateway count read"}, {0x08b834f4,0,"no pak"}, {HD,PK+4,"not a pak"}, {0x09601024,9,"no record for the key"}, {0x09601024,0xffff,"not open"} };
      for (const Bad& b : bads) {
        uint32_t keep=ram[b.a]; ram[b.a]=b.v; at(30); a->on_frame(); at(21); k=said.size(); a->on_frame(); CHECK(said.size()==k,b.m);
        a->command(oga::Command::WhereAmI); CHECK(said.back().find("Gateway to Departure")==std::string::npos,b.m); ram[b.a]=keep; }
      ram[GT]=1024; ram[GT+0x90+0x14*1023]=7; ram[GT+0x90+0x14*1023+6]=24; ram[GT+0x90+0x14*1023+8]=0; ram[GT+0x90+0x14+0]=6;
      at(30); a->on_frame(); at(21); a->on_frame(); CHECK(said.back()=="Forsaken Kingdom. KP Chance: Win battle. Rules: Enabled. Skills: Enabled.","1024 gateway records searched");
      // Addendum 86: the map screen (ctrl state 14, the player still loaded) reads its one line,
      // "Back" and the Circle icon from the field pak's table 7.
      { const uint32_t ST=0x08b83714+0x68, PO=0x08b83714+0x6d0;
        ram[ST]=14; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Map. Back Circle.","map screen read");
        a->on_frame(); CHECK(said.size()==k+1,"map no repeat");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Map. Back Circle.","map query");
        ram[ST]=2; a->on_frame(); ram[ST]=14; a->on_frame(); CHECK(said.size()==k+3 && said.back()=="Map. Back Circle.","map again after leaving it");
        struct MB { uint32_t a, v; const char* m; } mbs[] = { {ST,13,"map: another state"}, {PO,0,"map: no player"}, {PK+0xa,7,"map: no table 7"}, {0x08b834f4,0,"map: no pak"} };
        for (const MB& b : mbs) { uint32_t keep=ram[b.a]; ram[b.a]=b.v; ram[ST]=b.a==ST?13:14; ram[ST]=(b.a==ST)?b.v:14; k=said.size(); a->on_frame(); CHECK(said.size()==k,b.m);
          a->command(oga::Command::WhereAmI); CHECK(said.back().find("Map.")==std::string::npos,b.m); ram[b.a]=keep; ram[ST]=2; a->on_frame(); }
        ram[ST]=0; a->on_frame();
        // The title card: the gate she stood at is named when the board's state 20 comes up
        // (2 -> 5 -> 19 -> 20 on the disc), the field records being gone by then.
        auto enter=[&](int wait){ ram[PO]=0; ram[ST]=5; for(int i=0;i<wait;i++) a->on_frame(); ram[ST]=19; a->on_frame(); ram[ST]=20; };
        auto back=[&](){ ram[ST]=0; ram[PO]=PL; };
        at(30); a->on_frame(); at(21); a->on_frame(); k=said.size(); enter(60); CHECK(said.size()==k,"entering: silent until the card");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Forsaken Kingdom.","title card names the gate");
        a->on_frame(); CHECK(said.size()==k+1,"title card no repeat");
        back(); at(21); a->on_frame(); k=said.size(); enter(298); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Forsaken Kingdom.","title card inside the window");
        back(); at(21); a->on_frame(); k=said.size(); enter(299); a->on_frame(); CHECK(said.size()==k,"title card too long after the gate: silent");
        back(); at(21); a->on_frame(); at(30); a->on_frame(); k=said.size(); enter(5); a->on_frame(); CHECK(said.size()==k,"walked away from the gate: silent");
        back(); at(21); a->on_frame(); at(23.5f); a->on_frame(); k=said.size(); enter(5); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Forsaken Kingdom.","between 4 and 6 units the name is kept");
        back(); at(21); a->on_frame(); k=said.size(); enter(5); ram[ST]=21; a->on_frame(); CHECK(said.size()==k,"state 21: not a gate's card");
        ram[PO]=PL; ram[ST]=20; a->on_frame(); { bool bare=false; for(size_t i=k;i<said.size();i++) if(said[i]=="Forsaken Kingdom.") bare=true; CHECK(!bare,"player still loaded: not the card"); }
        back(); at(21); a->on_frame(); ram[GT+0x90+0x14*1023+8]=50; a->on_frame(); ram[GT+0x90+0x14*1023+8]=0; k=said.size(); enter(5); a->on_frame(); CHECK(said.size()==k,"name unreadable at the gate: the older name is dropped");
        back(); a->on_frame(); }
      // Addendum 88: the talk prompt. 0x08B833A0 holds the Cross icon's sprite while it shows,
      // 0x08B833A4 the person it is over; the model name at +0x4CC picks the field pak's
      // table 1 line ("p_for110_w" is Kain, "p_eht110_w" Laguna).
      { const uint32_t IC=0x08b833a0u, TG=0x08b833a4u, KA=0x097890a0u, LA=0x097a7dc0u, YU=0x097c58e0u, V=0x09b30e50u;
        { std::vector<const char*> n1(54,"x"); n1[6]="Cecil"; n1[45]="Kain"; n1[47]="Laguna"; n1[48]="Yuna"; tab(1,n1); }
        auto model=[&](uint32_t o,const char* m){ for(uint32_t i=0;i<12;i++) ram[o+0x4cc+i]=0; for(uint32_t i=0;m[i];i++) ram[o+0x4cc+i]=(uint8_t)m[i]; };
        model(KA,"p_for110_w"); model(LA,"p_eht110_w"); model(YU,"p_ten110_w");
        auto prompt=[&](uint32_t o){ ram[IC]=o?0x09700000u:0; ram[TG]=o; };
        auto box=[&](bool up){ ram[C+0x744]=up?V:0; ram[V+0x5bc]=V; ram[V+8]=0x09b40000u; };
        auto frames=[&](int n){ for(int i=0;i<n;i++) a->on_frame(); };
        // Stepping away means she moved: the re-arm waits for her to leave where the prompt was spoken.
        auto away=[&](){ prompt(0); frames(30); at(61.5f); a->on_frame(); at(58); a->on_frame(); };
        at(58); a->on_frame();
        k=said.size(); prompt(KA); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Talk to Kain: Cross.","talk prompt names Kain");
        a->on_frame(); CHECK(said.size()==k+1,"talk prompt no repeat");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 58, 20. Gateways: Forsaken Kingdom, 40 units left; Forsaken Kingdom, 60 units ahead. Talk to Kain: Cross.","Where Am I adds the prompt");
        // On the disc: the prompt goes 8 frames before the box, and is back 2 frames after it.
        k=said.size(); prompt(0); frames(8); box(true); frames(100); box(false); frames(2); prompt(KA); a->on_frame(); CHECK(said.size()==k,"prompt back after a talk box: quiet");
        prompt(0); frames(29); box(true); frames(5); box(false); frames(29); prompt(KA); a->on_frame(); CHECK(said.size()==k,"a box restarts the half second");
        prompt(0); frames(29); prompt(KA); a->on_frame(); CHECK(said.size()==k,"back inside half a second: quiet");
        // A following assistant's prompt flickers off for a moment as it walks: the same
        // person back while she has not moved stays quiet (measured with Cloud on Chapter 3's field).
        prompt(0); frames(40); prompt(KA); a->on_frame(); CHECK(said.size()==k,"same person, prompt flickered off in place: quiet");
        away(); prompt(KA); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Talk to Kain: Cross.","walked away and back: spoken again");
        prompt(LA); a->on_frame(); CHECK(said.size()==k+2 && said.back()=="Talk to Laguna: Cross.","another person: Laguna");
        prompt(YU); a->on_frame(); CHECK(said.size()==k+3 && said.back()=="Talk to Yuna: Cross.","Yuna");
        away(); model(KA,"p_gst110_w"); prompt(KA); a->on_frame(); CHECK(said.back()=="Talk: Cross.","unnamed model: generic line");
        away(); model(KA,"p_for110"); prompt(KA); a->on_frame(); CHECK(said.back()=="Talk to Kain: Cross.","model with no suffix");
        away(); model(KA,"x_for110_w"); prompt(KA); a->on_frame(); CHECK(said.back()=="Talk: Cross.","not a model name: generic");
        away(); model(KA,"p_for1100"); prompt(KA); a->on_frame(); CHECK(said.back()=="Talk: Cross.","longer code: generic");
        away(); model(KA,"p_for110_w"); ram[PK+0xa]=1; prompt(KA); a->on_frame(); CHECK(said.back()=="Talk: Cross.","no names table: generic"); ram[PK+0xa]=10;
        prompt(0); a->on_frame();
        struct TB { uint32_t a, v; const char* m; } tbs[] = { {TG,0,"no target: silent"}, {TG,KA+2,"unaligned target: silent"}, {TG,0x07000000u,"target out of RAM: silent"},
          {IC,0,"no icon: silent"}, {IC,0x07000000u,"icon out of RAM: silent"}, {0x08b83714u+0x6d0,0,"no player: silent"} };
        away();
        for (const TB& b : tbs) { prompt(KA); uint32_t keep=ram[b.a]; ram[b.a]=b.v; k=said.size(); a->on_frame(); CHECK(said.size()==k,b.m);
          a->command(oga::Command::WhereAmI); CHECK(said.back().find("Talk")==std::string::npos,b.m); ram[b.a]=keep; away(); }
        prompt(KA); a->on_frame(); ram[0x08b83714u+0x6d0]=0; frames(30); ram[0x08b83714u+0x6d0]=PL; k=said.size(); a->on_frame(); CHECK(said.size()==k+1,"off the field and back: spoken again");
        away(); }
      // Addendum 89: wall bumps. The stick's push is the float at 0x08C15BBC; she walks in ctrl
      // state 2, moving every other frame. Pushing while moving under 0.1 units in 4 frames is
      // a wall: one bump as it starts, then one each 30 frames.
      { const uint32_t SP=0x08c15bbcu, ST=0x08b83714u+0x68, V=0x09b30e50u;
        int got=0; bool ret=false;
        auto take=[&](){ oga::CueSnapshot cs; cs.wall_bump=true; ret=a->cue_snapshot(&cs); if(cs.wall_bump) got++; return cs.wall_bump; };
        float px=40; int ph=0;   // she moves on every other frame, as on the disc
        auto run=[&](int n,float step){ for(int i=0;i<n;i++){ if((ph++&1) && step!=0){ px+=step; at(px); } a->on_frame(); take(); } };
        ram[ST]=2; ram[SP]=F(1.0f); at(px); got=0;
        run(40,0.28f); CHECK(got==0,"walking: no bump");
        run(4,0); CHECK(got==1,"stopped by a wall: one bump within 4 frames");
        run(29,0); CHECK(got==1,"no second bump inside half a second");
        run(1,0); CHECK(got==2,"another bump each half second");
        got=0; run(60,0.0098f); CHECK(got==2,"creeping along the edge is still a wall");
        got=0; run(6,0.28f); run(3,0); CHECK(got==0,"a short hitch is not a wall"); run(1,0); CHECK(got==1,"four frames still is");
        got=0; ram[SP]=0; run(10,0); CHECK(got==0,"stick centred: no bump");
        ram[SP]=F(0.05f); run(10,0); CHECK(got==0,"stick barely pushed: no bump");
        ram[SP]=F(0.564f); run(4,0); CHECK(got==0,"a fresh push waits for 4 frames"); run(1,0); CHECK(got==1,"then bumps");
        struct WB { uint32_t a, v; const char* m; } wbs[] = { {ST,3,"talk box state: no bump"}, {ST,14,"map: no bump"}, {ST,0,"other state: no bump"},
          {PL+0x30,0x7fc00000u,"NaN position: no bump"}, {SP,0x7fc00000u,"NaN push: no bump"}, {SP,F(3.0f),"push out of range: no bump"} };
        for (const WB& b : wbs) { uint32_t keep=ram[b.a]; ram[b.a]=b.v; got=0; run(40,0); CHECK(got==0,b.m); ram[b.a]=keep; ram[SP]=0; run(1,0); ram[SP]=F(1.0f); }
        got=0; ram[C+0x744]=V; ram[V+0x5bc]=V; ram[V+8]=0x09b40000u; run(40,0); CHECK(got==0,"talk running: no bump"); ram[C+0x744]=0;
        got=0; ram[0x08b83714u+0x6d0]=0; run(40,0); CHECK(got==0,"no player: no bump"); ram[0x08b83714u+0x6d0]=PL;
        ram[SP]=0; run(1,0); ram[SP]=F(1.0f); run(5,0); got=0; ret=false;
        run(30,0); run(1,0); CHECK(got==1 && !ret,"pending bump taken out of a fight, then nothing to take");
        { run(28,0); oga::CueSnapshot cs; bool r1=(a->on_frame(), a->cue_snapshot(&cs)); CHECK(r1 && cs.wall_bump && !cs.battle,"a bump outside a fight is a snapshot without a battle");
          bool r2=a->cue_snapshot(&cs); CHECK(!r2 && !cs.wall_bump,"taken once"); }
        ram[SP]=0; ram[ST]=0; at(58); a->on_frame(); take(); }
      ram[GT]=2; ram[GT+0x90+0x14]=7;
      ram[KC+8]=1; at(30); a->on_frame(); at(21); a->on_frame(); CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Enabled.","KP count read");
      ram[KC+8]=2; ram[0x089d7384]=KT+2; at(30); a->on_frame(); at(21); a->on_frame(); CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Enabled.","unaligned KP table");
      ram[0x089d7384]=KT; ram[0x089d7380]=0; at(30); a->on_frame(); at(21); a->on_frame(); CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Enabled.","no KP holder");
      ram[0x089d7380]=KC;
      at(30); a->on_frame(); at(21); a->on_frame(); ram[0x089d83d8]=0; a->on_frame(); ram[0x089d83d8]=C; k=said.size(); a->on_frame(); CHECK(said.size()==k+1,"leaving the field resets the panel");
      // Unaligned tables are refused even when records would read there.
      { uint32_t G2=GT+0x802; ram[G2]=2; ram[G2+0x90+0x14]=7; ram[G2+0x90+0x14+6]=24; ram[G2+0x90+0x14+8]=1; ram[GC+0xc]=G2; at(30); a->on_frame(); at(21); k=said.size(); a->on_frame();
        CHECK(said.size()==k,"unaligned gateway table with records, silent"); ram[GC+0xc]=GT; }
      { uint32_t K2=KT+0x402, C2b=KC+0x82; ram[K2+0x14]=24; ram[K2+0x14+6]=16; ram[0x089d7384]=K2; at(30); a->on_frame(); at(21); a->on_frame();
        CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Enabled.","unaligned KP table with records, None");
        ram[0x089d7384]=KT; ram[C2b+8]=2; ram[0x089d7380]=C2b; at(30); a->on_frame(); at(21); a->on_frame();
        CHECK(said.back()=="Gateway to Departure. KP Chance: None. Rules: Disabled. Skills: Enabled.","unaligned KP holder with a count, None"); ram[0x089d7380]=KC; }
      ram[KT+0x14+6]=50; at(30); a->on_frame(); at(21); k=said.size(); a->on_frame(); CHECK(said.size()==k,"unreadable KP line, silent"); ram[KT+0x14+6]=14;
      at(58); ram[0x09601024]=0; ram[GC]=0; ram[0x08b834f4]=0; ram[0x089d7380]=0; ram[0x089d7384]=0; a->on_frame(); }
    ram[C+0x88]=0;
  }
  // 2026-12-25 field report: the render copy (+0x30) froze on the phone while the character
  // kept walking. The gameplay root (+0x80) and the most recently moved copy win; a position
  // that stops moving while the stick is pushed in walk state is reported, not sworn to.
  { const uint32_t C2=0x08b83714u, PL=0x0976b250u, SP=0x08c15bbcu, CAM=0x08baea90u;
    auto F=[](float f){ uint32_t u; memcpy(&u,&f,4); return u; };
    ram[0x089d83d8]=C2; ram[C2+0x6d0]=PL; ram[C2+0x68]=2; ram[C2+0x88]=0; ram[SP]=F(1.0f);
    auto row=[&](uint32_t off,float x,float z){ ram[PL+off]=F(x); ram[PL+off+4]=F(0.0f); ram[PL+off+8]=F(z); ram[PL+off+0xc]=F(1.0f); };
    row(0x80,58,20); row(0x30,58,20);
    a->on_frame();
    row(0x80,70,20); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back().rfind("On the field. Position 70, 20.",0)==0,"field: gameplay row wins over a frozen render copy");
    row(0x30,80,20); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back().rfind("On the field. Position 80, 20.",0)==0,"field: the moving copy wins whichever it is");
    for(int i=0;i<95;i++) a->on_frame();
    a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="On the field. Position not updating; last known 80, 20.","field: frozen while pushing reported");
    row(0x80,82,20); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="On the field. Position 82, 20.","field: moving again trusted");
    ram[SP]=0; row(0x80,84,20); a->on_frame(); for(int i=0;i<120;i++) a->on_frame();
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="On the field. Position 84, 20.","field: standing still is trusted");
    // Interactables: pint list 0 KIND 2 orb spawn points in the readout and the R3 beacon.
    const uint32_t PV=0x09650000u, LST=0x09651000u, GM=0x09652000u, PT=0x09653000u, CP=0x09653800u, WM=0x09aef8d8u;
    ram[0x089d83b0]=PV; ram[PV]=LST; ram[LST+4]=4;
    auto pr=[&](int i,int id,int set,int kind,float x,float z){ uint32_t r=LST+8+0x2c*i; ram[r]=(uint16_t)id; ram[r+4]=(uint16_t)set; ram[r+6]=(uint16_t)kind; ram[r+0x10]=F(x); ram[r+0x14]=F(z); };
    pr(0,9,1,2,58,30); pr(1,10,1,5,58,21); pr(2,11,1,2,58.2f,30.1f); pr(3,12,1,2,72,42);
    ram[C2+0x88]=GM; ram[GM]=1; ram[GM+4]=0x09654000u; ram[GM+8]=0x09654100u; ram[0x09654000u+4]=0; ram[0x09654100u+2]=0;
    ram[WM+0x210]=0xFFFFFFFFu; ram[WM+0x6c]=PT; ram[WM+0x58]=CP; ram[CP]=1;
    ram[PT+0x24]=F(58); ram[PT+0x2c]=F(25);
    row(0x80,58,20); ram[CAM]=F(1); ram[CAM+4]=0; ram[CAM+8]=0;   // +Z is ahead
    a->on_frame(); a->command(oga::Command::WhereAmI);
    if(said.back()!="On the field. Position 58, 20. Gateway: 5 units ahead. Orbs: 10 units ahead, 26 units ahead right.") printf("ORBSAID=[%s]\n",said.back().c_str());
    CHECK(said.back()=="On the field. Position 58, 20. Gateway: 5 units ahead. Orbs: 10 units ahead, 26 units ahead right.","field: orbs covered with gateways");
    a->command(oga::Command::Guide);
    CHECK(said.back()=="Gateway, 5 units ahead.","guide: first press selects the gateway");
    a->command(oga::Command::Guide);
    CHECK(said.back()=="Orb 1 of 2, 10 units ahead.","guide: steps to the nearest orb");
    { oga::CueSnapshot cs; bool r=a->cue_snapshot(&cs);
      CHECK(r && cs.field && cs.kind==4 && fabsf(cs.dist-10.0f)<0.1f && fabsf(cs.bearing_deg)<1.0f && cs.heading_live,"beacon: orb bearing, distance and kind"); }
    a->command(oga::Command::Guide);
    CHECK(said.back()=="Orb 2 of 2, 26 units ahead right.","guide: next orb");
    { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.bearing_deg-32.5f)<1.0f,"beacon: right is positive bearing"); }
    a->command(oga::Command::Guide); CHECK(said.back()=="Gateway, 5 units ahead.","guide: cycles");
    ram[PV]=0; { oga::CueSnapshot cs; a->command(oga::Command::Guide); CHECK(said.back()=="Gateway, 5 units ahead.","guide: list without orbs still steps"); }
    ram[0x089d83b0]=0; ram[C2+0x88]=0; a->command(oga::Command::Guide); CHECK(said.back()=="No interactables nearby.","guide: none nearby");
    { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"beacon: silent with no selection"); }
    ram[SP]=F(1.0f); for(int i=0;i<95;i++) a->on_frame(); a->command(oga::Command::Guide);
    if(said.back()!="No position for the beacon.") printf("GUIDESTSAID=[%s]\n",said.back().c_str()); CHECK(said.back()=="No position for the beacon.","guide: refuses on an untrusted position");
    ram[SP]=0; ram[C2+0x68]=2; row(0x30,58,20); row(0x80,58,20); a->on_frame();
    { // Guide routes on foot round the mesh's obstacles, and the ahead-obstacle warning.
      const uint32_t GM2=0x09660000u, PT2=0x09661000u, CP2=0x09661800u;
      const uint32_t HD=0x09662000u, PS=0x09663000u, FC=0x09664000u;
      const uint32_t PV2=0x09665000u, LST2=0x09666000u, NPC=0x09667000u;
      ram[C2+0x88]=GM2; ram[GM2]=1; ram[GM2+4]=0x09668000u; ram[GM2+8]=0x09668100u;
      ram[0x09668000u+4]=0; ram[0x09668100u+2]=1;
      ram[WM+0x210]=0xFFFFFFFFu; ram[WM+0x6c]=PT2; ram[WM+0x58]=CP2; ram[CP2]=4;
      auto pt2=[&](int i,float x,float z){ ram[PT2+0x3c*i+0x24]=F(x); ram[PT2+0x3c*i+0x2c]=F(z); };
      pt2(1,58,80);
      auto P=[&](int i,float x,float z){ ram[PS+16*i]=F(x); ram[PS+16*i+4]=0; ram[PS+16*i+8]=F(z); ram[PS+16*i+12]=F(1); };
      auto Q=[&](int f,uint32_t flags,int shape,std::vector<int> v){ uint32_t A=FC+24*f; ram[A]=flags; ram[A+4]=shape; for(size_t j=0;j<v.size();j++) ram[A+8+2*(uint32_t)j]=(uint32_t)v[j]; };
      P(0,0,0); P(1,150,0); P(2,150,40); P(3,0,40); P(4,30,40); P(5,30,44); P(6,0,44); P(7,150,44); P(8,150,100); P(9,0,100);
      Q(0,0x2d00,2,{0,1,2,3}); Q(1,0x2d05,2,{3,4,5,6}); Q(2,0x0c00,2,{4,2,7,5}); Q(3,0x2d00,1,{6,7,8}); Q(4,0x2d00,1,{6,9,8});
      ram[HD+0x10]=F(0); ram[HD+0x18]=F(0); ram[HD+0x1c]=F(150); ram[HD+0x24]=F(100); ram[HD+0x34]=10; ram[HD+0x40]=5;
      uint32_t nf=5; auto bump=[&](){ ram[HD+0x40]=++nf; };
      ram[WM+4]=HD; ram[WM+8]=PS; ram[WM+0x14]=FC;
      ram[0x089d83b0]=0; ram[0x08b833a0]=0; ram[0x08b833a4]=0; ram[SP]=0;
      row(0x80,58,20); row(0x30,58,20); ram[CAM]=F(1); ram[CAM+4]=0; ram[CAM+8]=0;
      auto reset=[&](){ ram[C2+0x6d0]=0; a->on_frame(); ram[C2+0x6d0]=PL; row(0x80,58.5f,20); row(0x30,58.5f,20); a->on_frame(); row(0x80,58,20); row(0x30,58,20); a->on_frame(); a->command(oga::Command::Guide); };
      const std::string bend="Gateway, 86 units on foot: ahead left 35 units, then bear right.";
      // The wall across the way, the gap at its west end: a bent route like Where Am I's.
      reset();
      if(said.back()!=bend) printf("GUIDE-BEND=[%s]\n",said.back().c_str());
      CHECK(said.back()==bend,"guide route: round the wall's end, a bend");
      { oga::CueSnapshot cs; bool r=a->cue_snapshot(&cs);
        if(!(r && cs.field && cs.kind==2 && fabsf(cs.dist-86.0f)<1.0f && cs.bearing_deg<-22.0f && cs.bearing_deg>-68.0f))
          printf("BEACON-BEND dist=%.2f bearing=%.2f kind=%d r=%d\n",cs.dist,cs.bearing_deg,cs.kind,(int)r);
        CHECK(r && cs.field && cs.kind==2 && fabsf(cs.dist-86.0f)<1.0f && cs.bearing_deg<-22.0f && cs.bearing_deg>-68.0f,"beacon: bearing along the first stretch, distance the route");
      }
      a->command(oga::Command::Guide);
      CHECK(said.back()==bend,"guide route: cycling the sole target repeats it");
      // A gap shut by a bad point number: unreachable, straight line plus the warning.
      ram[FC+24+8]=10; bump();
      reset();
      if(said.back()!="Gateway, 60 units ahead, no way on foot.") printf("GUIDE-SHUT=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 60 units ahead, no way on foot.","guide route: gap shut, no way on foot");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs);
        CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-60.0f)<1.0f && fabsf(cs.bearing_deg)<1.0f,"beacon: unreachable target falls back to the straight line"); }
      ram[FC+24+8]=3; bump();
      // Water and cliff face kinds are obstacles just as a mountain face is.
      for (auto kv : std::vector<std::pair<uint32_t,const char*>>{{0x0100,"water"},{0x0d00,"cliff"}}) {
        ram[FC+24*2]=kv.first; bump(); reset();
        if(said.back()!=bend) printf("GUIDE-%s=[%s]\n",kv.second,said.back().c_str());
        CHECK(said.back()==bend,kv.second);
      }
      ram[FC+24*2]=0x2d00; bump(); reset();
      CHECK(said.back()=="Gateway, 60 units ahead.","guide route: wall made ground, compact straight line");
      ram[FC+24*2]=0x0c00; bump(); reset();
      CHECK(said.back()==bend,"guide route: wall again");
      // A full-width wall: no way round, unreachable.
      ram[FC+24*1]=0x0c00; bump(); reset();
      if(said.back()!="Gateway, 60 units ahead, no way on foot.") printf("GUIDE-FULL=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 60 units ahead, no way on foot.","guide route: wall spanning the map, no way on foot");
      ram[FC+24*1]=0x2d05; bump();
      // A target inside the wall snaps to the nearest walkable cell before it.
      pt2(1,60,40.5f); reset();
      if(said.back()!="Gateway, 20 units ahead.") printf("GUIDE-INSIDE=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 20 units ahead.","guide route: a target inside the wall snaps to the ground before it");
      // A target just off the mesh snaps too; one beyond the snap is unreachable.
      pt2(1,152,20); reset();
      if(said.back()!="Gateway, 92 units right.") printf("GUIDE-OFFSNAP=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 92 units right.","guide route: a target just off the mesh snaps to the nearest ground");
      pt2(1,160,50); reset();
      if(said.back()!="Gateway, 106 units right, no way on foot.") printf("GUIDE-OFF=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 106 units right, no way on foot.","guide route: a target far off the mesh is no way on foot");
      // A bad header and a missing mesh fail closed to the straight line.
      pt2(1,58,80); reset(); CHECK(said.back()==bend,"guide route: restored gate again");
      ram[HD+0x40]=20001; reset();
      CHECK(said.back()=="Gateway, 60 units ahead.","guide route: too many faces, straight line");
      ram[HD+0x40]=nf;
      { uint32_t keep=ram[WM+4]; ram[WM+4]=0; reset(); CHECK(said.back()=="Gateway, 60 units ahead.","guide route: no mesh, straight line"); ram[WM+4]=keep; }
      reset(); CHECK(said.back()==bend,"guide route: mesh back, route again");
      // The target moving invalidates the route cache even with the mesh unchanged.
      pt2(1,58,30); reset();
      if(said.back()!="Gateway, 10 units ahead.") printf("GUIDE-MOVE=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway, 10 units ahead.","guide route: a moved target re-routes");
      // Orbs route the same way: behind the wall, and inside it (snapped).
      pt2(1,58,80); ram[GM2]=0;
      ram[0x089d83b0]=PV2; ram[PV2]=LST2; ram[LST2+4]=1;
      { uint32_t r=LST2+8; ram[r]=9; ram[r+4]=1; ram[r+6]=2; ram[r+0x10]=F(58); ram[r+0x14]=F(80); }
      reset();
      if(said.back()!="Orb, 86 units on foot: ahead left 35 units, then bear right.") printf("GUIDE-ORB=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Orb, 86 units on foot: ahead left 35 units, then bear right.","guide route: orb target routes round the wall");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs);
        CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-86.0f)<1.0f && cs.bearing_deg<-22.0f && cs.bearing_deg>-68.0f,"beacon: orb follows its route, kind 4"); }
      ram[LST2+8+0x10]=F(60); ram[LST2+8+0x14]=F(40.5f); reset();
      if(said.back()!="Orb, 20 units ahead.") printf("GUIDE-ORBINSIDE=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Orb, 20 units ahead.","guide route: an orb inside the wall snaps to the ground before it");
      ram[0x089d83b0]=0;
      // A field NPC exposed by the talk prompt is a target too, routed like the rest.
      ram[GM2]=0;
      ram[0x08b833a0]=0x09700000u; ram[0x08b833a4]=NPC;
      ram[NPC+0x80]=F(58); ram[NPC+0x84]=F(0); ram[NPC+0x88]=F(80); ram[NPC+0x8c]=F(1);
      reset();
      if(said.back()!="Someone, 86 units on foot: ahead left 35 units, then bear right.") printf("GUIDE-NPC=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Someone, 86 units on foot: ahead left 35 units, then bear right.","guide route: talk-prompt NPC target routes round the wall");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs);
        CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-86.0f)<1.0f,"beacon: NPC target is an interactable along its route"); }
      ram[0x08b833a0]=0; ram[0x08b833a4]=0; ram[NPC+0x80]=0; ram[NPC+0x88]=0; ram[NPC+0x8c]=0;
      // Route-metric order (t_5cc5a062): the gateway nearest by straight line (60) is farther
      // on foot (86) than one 42 away on open ground, so the cycle puts the 42 gateway first.
      pt2(2,100,20); ram[GM2]=2;
      ram[0x09668200u+4]=0; ram[0x09668300u+2]=2; ram[GM2+0x14+4]=0x09668200u; ram[GM2+0x14+8]=0x09668300u;
      reset();
      if(said.back()!="Gateway 1 of 2, 42 units right.") printf("GUIDE-ORDER=[%s]\n",said.back().c_str());
      CHECK(said.back()=="Gateway 1 of 2, 42 units right.","guide order: nearest on foot comes first, not nearest straight line");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-42.0f)<1.0f && fabsf(cs.bearing_deg-90.0f)<1.0f,"guide order: beacon on the nearest-on-foot gateway"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 86 units on foot: ahead left 35 units, then bear right.","guide order: the farther-on-foot gateway follows");
      ram[GM2]=0; ram[GM2+0x14+4]=0; ram[GM2+0x14+8]=0; ram[0x09668200u+4]=0; ram[0x09668300u+2]=0;
      // Ahead-obstacle warning: walking at the wall says "Wall ahead." before the bump cue.
      ram[GM2]=0; ram[C2+0x68]=2; ram[SP]=F(1.0f); row(0x80,60,36); row(0x30,60,36); a->on_frame();
      { int gotwall=0; float pz=36.0f; int ph=0;
        for(int i=0;i<20;i++){ if((ph++&1)){ pz+=0.28f; row(0x80,60,pz); row(0x30,60,pz); } a->on_frame(); oga::CueSnapshot cs; if(a->cue_snapshot(&cs) && cs.wall_bump) gotwall++; }
        if(said.back()!="Wall ahead.") printf("GUIDE-WALL=[%s]\n",said.back().c_str());
        CHECK(said.back()=="Wall ahead.","ahead obstacle: walking at the wall warns before the wall bump");
        CHECK(gotwall==0,"ahead obstacle: the wall warning is not the bump cue");
      }
      for(int i=0;i<6;i++) a->on_frame();   // stop: the warning re-arms
      row(0x80,60,36); row(0x30,60,36); a->on_frame();
      { float pz=36.0f; int ph=0;
        for(int i=0;i<10;i++){ if((ph++&1)){ pz+=0.28f; row(0x80,60,pz); row(0x30,60,pz); } a->on_frame(); }
        CHECK(said.back()=="Wall ahead.","ahead obstacle: after stopping, the warning says again");
      }
      for(int i=0;i<6;i++) a->on_frame();
      // A cliff: a two-tier mesh with a ground tier 3 units up ahead of her.
      { const uint32_t HD3=0x09669000u, PS3=0x0966a000u, FC3=0x0966b000u;
        auto P3=[&](int i,float x,float y,float z){ ram[PS3+16*i]=F(x); ram[PS3+16*i+4]=F(y); ram[PS3+16*i+8]=F(z); ram[PS3+16*i+12]=F(1); };
        auto Q3=[&](int f,uint32_t flags,int shape,std::vector<int> v){ uint32_t A=FC3+24*f; ram[A]=flags; ram[A+4]=shape; for(size_t j=0;j<v.size();j++) ram[A+8+2*(uint32_t)j]=(uint32_t)v[j]; };
        P3(0,0,0,0); P3(1,100,0,0); P3(2,100,0,40); P3(3,0,0,40); P3(4,0,3,40); P3(5,100,3,40); P3(6,100,3,100); P3(7,0,3,100);
        Q3(0,0x2d00,2,{0,1,2,3}); Q3(1,0x2d00,2,{4,5,6,7});
        ram[HD3+0x10]=F(0); ram[HD3+0x18]=F(0); ram[HD3+0x1c]=F(100); ram[HD3+0x24]=F(100); ram[HD3+0x34]=8; ram[HD3+0x40]=2;
        ram[WM+4]=HD3; ram[WM+8]=PS3; ram[WM+0x14]=FC3;
        row(0x80,50,36); row(0x30,50,36); a->on_frame();
        float pz=36.0f; int ph=0;
        for(int i=0;i<12;i++){ if((ph++&1)){ pz+=0.28f; row(0x80,50,pz); row(0x30,50,pz); } a->on_frame(); }
        if(said.back()!="Cliff ahead.") printf("GUIDE-CLIFF=[%s]\n",said.back().c_str());
        CHECK(said.back()=="Cliff ahead.","ahead obstacle: a height step ahead is a cliff");
        for(int i=0;i<6;i++) a->on_frame();
        // The map's edge: walking off the mesh's bounds.
        row(0x80,50,2.5f); row(0x30,50,2.5f); a->on_frame();
        pz=2.5f; ph=0;
        for(int i=0;i<12;i++){ if((ph++&1)){ pz-=0.28f; row(0x80,50,pz); row(0x30,50,pz); } a->on_frame(); }
        if(said.back()!="Map edge ahead.") printf("GUIDE-EDGE=[%s]\n",said.back().c_str());
        CHECK(said.back()=="Map edge ahead.","ahead obstacle: leaving the mesh's bounds is the map edge");
        for(int i=0;i<6;i++) a->on_frame();
      }
      ram[SP]=0; ram[WM+4]=0; ram[WM+8]=0; ram[WM+0x14]=0; ram[GM2]=0; ram[0x089d83b0]=0;
      ram[0x08b833a0]=0; ram[0x08b833a4]=0;
      ram[C2+0x6d0]=PL; row(0x80,58,20); row(0x30,58,20); ram[C2+0x68]=0; a->on_frame();
    }
    // R3 Guide cycle (t_5cc5a062): the nearest gateway first, then the other gateways, then
    // orbs nearest first, then the talk-prompt NPC; the selection is pinned by identity
    // across a re-sort, advances to its successor when the target vanishes, wraps, and dies
    // when the field is left, a non-walking state is entered or the map changes.
    { const uint32_t G3=0x09670000u, PT3=0x09672000u, CP3=0x09672800u, PV3=0x09673000u, LST3=0x09673100u;
      const uint32_t A0=0x09673a00u, B0=0x09673b00u, A1=0x09673a10u, B1=0x09673b10u, NPC3=0x09673c00u;
      ram[0x08b834f4]=0;   // no pak: the targets are unnamed
      ram[0x089d83b0]=PV3; ram[PV3]=LST3; ram[LST3+4]=2;
      auto pr3=[&](int i,int id,int kind,float x,float z){ uint32_t r=LST3+8+0x2c*i; ram[r]=(uint16_t)id; ram[r+4]=1; ram[r+6]=(uint16_t)kind; ram[r+0x10]=F(x); ram[r+0x14]=F(z); };
      pr3(0,9,2,58,12); pr3(1,10,2,58,16);      // orbs: id 9 is 8 behind, id 10 is 4 behind
      ram[C2+0x88]=G3; ram[G3]=2;
      ram[G3+4]=A0; ram[G3+8]=B0; ram[G3+0x14+4]=A1; ram[G3+0x14+8]=B1;
      ram[A0+4]=7; ram[B0+2]=0; ram[A1+4]=3; ram[B1+2]=1;
      ram[WM+0x210]=0xFFFFFFFFu; ram[WM+0x6c]=PT3; ram[WM+0x58]=CP3; ram[CP3]=2;
      ram[PT3+0x24]=F(58); ram[PT3+0x2c]=F(30);             // key 3: 10 ahead
      ram[PT3+0x3c+0x24]=F(58); ram[PT3+0x3c+0x2c]=F(26);   // key 7: 6 ahead
      ram[WM+4]=0; ram[WM+8]=0; ram[WM+0x14]=0;             // no mesh: straight lines
      ram[0x08b833a0]=0x09700000u; ram[0x08b833a4]=NPC3;    // talk prompt over an NPC
      ram[NPC3+0x80]=F(58); ram[NPC3+0x84]=F(0); ram[NPC3+0x88]=F(22); ram[NPC3+0x8c]=F(1);
      for(uint32_t i=0;i<12;i++) ram[NPC3+0x4cc+i]=0;
      ram[CAM]=F(1); ram[CAM+4]=0; ram[CAM+8]=0; ram[SP]=0; ram[C2+0x68]=2;
      row(0x80,58,20); row(0x30,58,20); a->on_frame();
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide cycle: first press is the nearest gateway");
      { oga::CueSnapshot cs; bool r=a->cue_snapshot(&cs); CHECK(r && cs.field && cs.kind==2 && fabsf(cs.dist-6.0f)<0.1f && fabsf(cs.bearing_deg)<1.0f,"guide cycle: gateway beacon is kind 2 with its bearing"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 10 units ahead.","guide cycle: then the next gateway");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-10.0f)<0.1f,"guide cycle: beacon follows the second gateway"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide cycle: then orbs nearest first");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-4.0f)<0.1f && fabsf(fabsf(cs.bearing_deg)-180.0f)<1.0f,"guide cycle: orb beacon is kind 4, behind"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 2 of 2, 8 units behind.","guide cycle: next orb");
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Someone, 2 units ahead.","guide cycle: then the talk-prompt NPC");
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-2.0f)<0.1f && fabsf(cs.bearing_deg)<1.0f,"guide cycle: NPC is kind 4 with its bearing"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide cycle: wraps to the first gateway");
      // Identity pin: move so the gateways re-sort; the beacon keeps the chosen one and the
      // next press steps on from ITS new place, not from the old index.
      row(0x80,58,34); row(0x30,58,34); a->on_frame();
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-8.0f)<0.1f && fabsf(fabsf(cs.bearing_deg)-180.0f)<1.0f,"guide pin: beacon stays on the chosen gateway after a re-sort"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 18 units behind.","guide pin: the next press steps from the chosen gateway's new place");
      // The same for an orb: move so the two orbs swap order; the chosen orb stays selected.
      row(0x80,58,10); row(0x30,58,10); a->on_frame();
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-6.0f)<0.1f && fabsf(cs.bearing_deg)<1.0f,"guide pin: beacon stays on the chosen orb after a re-sort"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Someone, 12 units ahead.","guide pin: the next press steps from the chosen orb's new place");
      row(0x80,58,20); row(0x30,58,20); a->on_frame();
      // The selected target vanishes: the beacon advances silently to its same-kind
      // successor (or the next kind), and the next press steps on from there.
      ram[0x08b833a0]=0;   // the NPC prompt ends
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-6.0f)<0.1f,"guide vanish: no NPC kind left, the beacon wraps to the first gateway"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 10 units ahead.","guide vanish: the press steps from the advanced selection");
      ram[A0+4]=0xFFFF;   // the selected gateway (the farther of the two) gone: next kind
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-4.0f)<0.1f,"guide vanish: last of the gateway kind hands over to the next kind"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 2 of 2, 8 units behind.","guide vanish: the press steps on from the handed-over orb");
      ram[A0+4]=7;
      ram[LST3+8+6]=5;   // orb id 9 (the selected one) gone: it was the farthest orb
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-6.0f)<0.1f,"guide vanish: last of the orb kind wraps to the first gateway"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 10 units ahead.","guide vanish: the press lands on the gateway after the wrap");
      ram[LST3+8+6]=2;
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide vanish: the cycle continues to the orbs again");
      // A nearer target of a kind vanishes: the next farther member of the same kind takes over.
      ram[LST3+8+0x2c+6]=5;   // orb id 10 (nearest, selected) gone: id 9 at 8 units remains
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==4 && fabsf(cs.dist-8.0f)<0.1f,"guide vanish: orb advances to the next farther orb of its kind"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide vanish: the last remaining orb hands over to the gateway");
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 10 units ahead.","guide cycle: the next gateway after the handover");
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb, 8 units behind.","guide cycle: a lone orb needs no position");
      ram[LST3+8+6]=5;   // last orb gone: the orb kind is empty
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-6.0f)<0.1f,"guide vanish: empty kind hands over to the next non-empty kind"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 2 of 2, 10 units ahead.","guide vanish: the press lands on the handed-over kind");
      ram[LST3+8+6]=2; ram[LST3+8+0x2c+6]=2; ram[0x08b833a0]=0x09700000u; a->on_frame();
      // Leaving walking (a menu, map screen, talk box, board or fight): the selection ends
      // and the beacon is silent until the next press, which starts on the gateway again.
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide reset: selected an orb before leaving walking");
      ram[C2+0x68]=14; a->on_frame();
      { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: not walking silences the beacon"); }
      ram[C2+0x68]=2; a->on_frame();
      { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: returning to walking starts with no selection"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide reset: the first press is the gateway again");
      // Off the field altogether (the player object gone).
      a->command(oga::Command::Guide);
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide reset: an orb selected before leaving the field");
      ram[C2+0x6d0]=0; a->on_frame();
      ram[C2+0x6d0]=PL; row(0x80,58,20); row(0x30,58,20); a->on_frame();
      { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: off the field and back, the beacon is silent"); }
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide reset: off the field and back, the cycle starts at the gateway");
      // A new map (the map's own gate and mesh identity changes).
      a->command(oga::Command::Guide);
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide reset: an orb selected before the map changes");
      ram[G3]=1; a->on_frame();
      { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: a new map silences the beacon"); }
      ram[G3]=2; a->on_frame();
      a->command(oga::Command::Guide);
      CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide reset: a new map's first press is the gateway");
      // An untrusted position silences the beacon; the selection survives a stalled read
      // and resumes when she moves again.
      ram[SP]=F(1.0f); for(int i=0;i<95;i++) a->on_frame();
      { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide beacon: silent while the position is untrusted"); }
      ram[SP]=0; row(0x80,58,21); row(0x30,58,21); a->on_frame();
      { oga::CueSnapshot cs; a->cue_snapshot(&cs); CHECK(cs.field && cs.kind==2 && fabsf(cs.dist-5.0f)<0.1f,"guide beacon: the selection resumes when the position is trusted again"); }
      row(0x80,58,20); row(0x30,58,20); a->on_frame();
      // The PSP pause menu is up: the selection dies and the beacon is silent; closing the
      // menu returns to walking with no selection, so the next press is the gateway again.
      { const uint32_t PH=0x089d69f0u, P=0x09a04000u, PT=0x09a04100u, FC=0x08b837d8u, FH=0x08b83b00u, FT=0x09a04200u;
        auto putline=[&](uint32_t tb,uint32_t& o,int m,const char* t){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; size_t n=strlen(t); ram[ad]=2*(uint32_t)(n+1);
          for(size_t i=0;i<n;i++) ram[ad+2+2*(uint32_t)i]=(uint8_t)t[i]; ram[ad+2+2*(uint32_t)n]=0; o+=(uint32_t)n+2; };
        ram[PH]=P; ram[P+0x10]=66; ram[P+0x14]=PT; ram[PT]=66;
        uint32_t poff=0x80, hoff=0x100;
        putline(PT,poff,0x2d,"Return to Game");
        ram[FH]=0x60; ram[FH+4]=FT; ram[FT]=0x60; putline(FT,hoff,0x4b,"Close the pause menu.");
        uint32_t r=FC+0x3c; ram[r+0xc]=0x09a04300u; ram[0x09a04300u+4]=14; ram[r+0x18]=0x2d; ram[r+0x1c]=0x4b;
        ram[r+0x30]=FC; ram[r+0x38]=0; ram[FC+0x1c]=3; ram[FC+0x14]=0; ram[FC+0xc]=1;
        a->on_frame();
        CHECK(said.back()=="Paused. Return to Game. Close the pause menu.","guide reset: the pause menu still speaks");
        { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: the pause menu silences the beacon"); }
        ram[FC+0xc]=0; a->on_frame();
        { oga::CueSnapshot cs; CHECK(!a->cue_snapshot(&cs) || !cs.field,"guide reset: after the pause menu no selection remains"); }
        a->command(oga::Command::Guide);
        CHECK(said.back()=="Gateway 1 of 2, 6 units ahead.","guide reset: after the pause the cycle starts at the gateway");
        // Every open gateway is in the cycle, not only the nearest three (the Scenario 013
        // Epilogue field holds ten open gateways at once, live 2026-12-29): four more gates.
        { const uint32_t A2=0x09673d00u,B2=0x09673e00u,A3=0x09673d10u,B3=0x09673e10u,A4=0x09673d20u,B4=0x09673e20u,A5=0x09673d30u,B5=0x09673e30u;
          ram[G3]=6;
          ram[G3+4+0x14*2]=A2; ram[G3+8+0x14*2]=B2; ram[A2+4]=8; ram[B2+2]=2;
          ram[G3+4+0x14*3]=A3; ram[G3+8+0x14*3]=B3; ram[A3+4]=9; ram[B3+2]=3;
          ram[G3+4+0x14*4]=A4; ram[G3+8+0x14*4]=B4; ram[A4+4]=10; ram[B4+2]=4;
          ram[G3+4+0x14*5]=A5; ram[G3+8+0x14*5]=B5; ram[A5+4]=11; ram[B5+2]=5;
          ram[CP3]=6;
          ram[PT3+0x3c*2+0x24]=F(58); ram[PT3+0x3c*2+0x2c]=F(60);
          ram[PT3+0x3c*3+0x24]=F(58); ram[PT3+0x3c*3+0x2c]=F(70);
          ram[PT3+0x3c*4+0x24]=F(58); ram[PT3+0x3c*4+0x2c]=F(80);
          ram[PT3+0x3c*5+0x24]=F(58); ram[PT3+0x3c*5+0x2c]=F(90);
          a->on_frame();
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 1 of 6, 6 units ahead.","guide covers every gateway: first of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 2 of 6, 10 units ahead.","guide covers every gateway: second of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 3 of 6, 40 units ahead.","guide covers every gateway: third of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 4 of 6, 50 units ahead.","guide covers every gateway: fourth of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 5 of 6, 60 units ahead.","guide covers every gateway: fifth of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Gateway 6 of 6, 70 units ahead.","guide covers every gateway: sixth of six");
          a->command(oga::Command::Guide);
          CHECK(said.back()=="Orb 1 of 2, 4 units behind.","guide covers every gateway: after the last gateway come the orbs");
          ram[G3]=2; ram[CP3]=2;
          ram[0x08b833a0]=0; ram[0x08b833a4]=0;
        }
        ram[FC+0xc]=0; ram[FC+0x14]=0; ram[FC+0x1c]=0;
        ram[FC+0x3c+0xc]=0; ram[FC+0x3c+0x18]=0; ram[FC+0x3c+0x1c]=0; ram[FC+0x3c+0x30]=0; ram[FC+0x3c+0x38]=0;
        ram[PH]=0; ram[P+0x10]=0; ram[P+0x14]=0; ram[PT]=0; ram[FH]=0; ram[FH+4]=0; ram[FT]=0; }
      ram[0x089d83b0]=0; ram[0x08b833a0]=0; ram[0x08b833a4]=0; ram[C2+0x88]=0; ram[WM+4]=0;
    }
  }
  ram[0x08b83714+0x6d0]=0; CHECK(!oga::dissidia012::FieldLiveForTest(),"player gone -> not live");
  // Gateway board (ctrl state 20; cells per session 10). Controller chain as the field.
  ram[0x089d83d8]=0x08b83714u; ram[0x08b83714+0x6d0]=0;   // no field player object on the board
  ram[0x08b83714+0x68]=20;
  // Board identity (session 14): the disc-exists fingerprint of the prologue board,
  // plus the entry (B) and Stigma (H) disc objects' coordinates for the spot-check.
  for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // B at (-14,-4)
  ram[0x095cd570+0x40*27]=0x41200000u; ram[0x095cd570+0x40*27+8]=0xC0800000u;   // H at (10,-4)
  ram[0x08b82a24]=21; ram[0x095d123c]=0;                  // entry transition: manager still null
  ram[0x095cd410]=0xFFFFFFFFu; ram[0x095cd41c]=0xFFFFFFFFu;
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"board transition silent");
  ram[0x095d123c]=0x08b82ad8u; ram[0x095cd410]=0x08b82ad8u;   // settled on B, focus at rest
  a->on_frame(); CHECK(said.back()=="On B, the entry disc. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.","board entry B");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"board steady silent");
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ae0u; ram[0x095cd410]=0x08b82ae0u;
  a->on_frame(); CHECK(said.back()=="On C. Left: B, the entry disc. Right: chest on D. Up: nothing. Down: nothing.","hop to C");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="On C. Left: B, the entry disc. Right: chest on D. Up: nothing. Down: nothing.","board query");
  // Addendum 129: attached with the board already up (a save state loaded mid-board), no disc is the entry disc.
  // Addendum 133: a board first seen right after attaching speaks after it has been up 40 frames.
  a->detach(); setfp(); CHECK(a->attach(&h),"board: attach mid-board"); k=said.size();
  for(int i=0;i<20;i++) a->on_frame();
  CHECK(said.size()==k,"attached mid-board: silent while the board settles");
  ram[0x08bbfa00]=7; ram[0x08bbfa28]=7; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Gil: 7.","attached mid-board: money still watched while it settles");
  k=said.size(); for(int i=0;i<19;i++) a->on_frame();
  CHECK(said.size()==k,"attached mid-board: silent while the board settles");
  a->on_frame(); CHECK(said.size()==k+1,"attached mid-board: then speaks");
  { std::string arr=said.back(); ram[0x08bbfa00]=0; ram[0x08bbfa28]=0; a->on_frame(); CHECK(said.back()=="Gil: 0.","attached mid-board: gil back"); said.push_back(arr); }
  CHECK(said.back()=="On C. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.","attached mid-board: no entry disc");
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82ad8u; ram[0x095cd410]=0x08b82ad8u;
  a->on_frame(); CHECK(said.back()=="On B. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.","attached mid-board: B not the entry either");
  // Addendum 133: attached in a fight inside the gateway (board states, cells broken, the
  // battle overlay up), then the board comes back: not the entry, and it settles first.
  { auto ovl=[&](bool on){ ram[0x08ABE9F4]=on?0xAFB3002Cu:0; ram[0x08ABE9F8]=on?0x00809825u:0; };
    auto frames=[&](int n){ for(int i=0;i<n;i++) a->on_frame(); };
    const std::string onB="On B. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.";
    const std::string onBe="On B, the entry disc. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.";
    a->detach(); setfp(); CHECK(a->attach(&h),"board: attach mid-fight");
    ram[0x095d123c]=0; ovl(true); k=said.size(); frames(100); ovl(false); frames(35);
    ram[0x095d123c]=0x08b82ad8u; frames(40); CHECK(said.size()==k,"after a fight: silent while the board settles");
    frames(1); CHECK(said.size()==k+1 && said.back()==onB,"after a fight: then her disc, not the entry");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==onB,"after a fight: query, not the entry");
    k=said.size(); ram[0x095d123c]=0; ovl(true); frames(100); ovl(false); frames(10); ram[0x095d123c]=0x08b82ad8u; frames(60);
    // A fight on a board whose def did not change still returns with her disc announced (the
    // live behaviour for a tabled board, where the def is lost during the fight and found
    // again on return; a generic board had no such change and stayed silent -- fixed).
    CHECK(said.size()==k+1 && said.back()==onB,"a fight while the board was live: her disc announced again");
    // From the field (another controller state): the stale overlay for a few board-state frames
    // is not a fight, so the landing disc is the entry and is said at once.
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; frames(1); ram[0x08b83714+0x68]=20; frames(1);
    k=said.size(); ovl(true); frames(29); ovl(false); frames(20); ram[0x095d123c]=0x08b82ad8u; frames(1);
    CHECK(said.size()==k+1 && said.back()==onBe,"from the field: stale overlay 29 frames, entry said at once");
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; frames(1); ram[0x08b83714+0x68]=20; frames(1);
    k=said.size(); ovl(true); frames(30); ovl(false); frames(20); ram[0x095d123c]=0x08b82ad8u; frames(40);
    CHECK(said.size()==k,"from the field: overlay 30 frames is a fight, the board settles");
    frames(1); CHECK(said.size()==k+1 && said.back()==onB,"from the field: after a fight, not the entry");
    // Leaving the board states forgets a fight seen in them.
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; frames(1); ram[0x08b83714+0x68]=20;
    ovl(true); frames(30); ram[0x08b83714+0x68]=3; frames(1); ram[0x08b83714+0x68]=20; ovl(false); frames(5);
    k=said.size(); ram[0x095d123c]=0x08b82ad8u; frames(1); CHECK(said.size()==k+1 && said.back()==onBe,"field between: the fight is forgotten");
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; frames(1); ram[0x08b83714+0x68]=20;
    ovl(true); frames(30); ram[0x08b83714+0x68]=3; frames(1); ram[0x08b83714+0x68]=20; frames(1); ovl(false); frames(5);
    k=said.size(); ram[0x095d123c]=0x08b82ad8u; frames(1); CHECK(said.size()==k+1 && said.back()==onBe,"field between: the count starts again too");
    // An overlay gap restarts the count.
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; frames(1); ram[0x08b83714+0x68]=20;
    ovl(true); frames(20); ovl(false); frames(1); ovl(true); frames(20); ovl(false);
    k=said.size(); ram[0x095d123c]=0x08b82ad8u; frames(1); CHECK(said.size()==k+1 && said.back()==onBe,"overlay gap: two short runs are not a fight");
    // Back to attached mid-board on B, as before.
    a->detach(); setfp(); CHECK(a->attach(&h),"board: attach mid-board again"); frames(41); CHECK(said.back()==onB,"attached mid-board again"); }
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ae0u; ram[0x095cd410]=0x08b82ae0u; a->on_frame();
  ram[0x095cd410]=0x08b82ae8u;                            // chest prompt opens (target D)
  a->on_frame(); CHECK(said.back()=="Treasure Chest — Contains helpful items. Engage / Cancel","chest prompt");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"prompt no repeat");
  ram[0x095cd410]=0x08b82ae0u; a->on_frame();             // cancel: focus back to her disc
  ram[0x095cd410]=0x08b82ae8u; a->on_frame(); CHECK(said.back()=="Treasure Chest — Contains helpful items. Engage / Cancel","chest prompt again");
  ram[0x095cd410]=0x08b82ae0u; a->on_frame();
  // Addendum 131: the board's mode word (board +0x40, the board at controller +0x84). After
  // Cancel the focus keeps the target, so only the mode tells a prompt reopened on that disc.
  { const std::string chest="Treasure Chest — Contains helpful items. Engage / Cancel", onC="On C. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.";
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; k=said.size(); a->on_frame(); CHECK(said.size()==k,"board mode: at rest, silent");
    ram[0x095cd410]=0x08b82ae8u; ram[0x095cd0c0]=0x18; a->on_frame(); CHECK(said.size()==k+1 && said.back()==chest,"board mode: prompt opens once");
    ram[0x095cd0c0]=0x19; a->on_frame(); CHECK(said.size()==k+1,"board mode: prompt up, no repeat");
    ram[0x08b83714+0x84]=0; a->on_frame(); ram[0x08b83714+0x84]=0x095cd080u; a->on_frame(); CHECK(said.size()==k+1,"board mode: board unreadable a frame, no repeat");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==chest,"board mode: query reads the open prompt");
    ram[0x095cd0c0]=6; k=said.size(); a->on_frame(); CHECK(said.size()==k,"board mode: cancel silent, focus kept");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==onC,"board mode: after cancel the query reads her disc");
    k=said.size(); ram[0x095cd0c0]=0x18; a->on_frame(); CHECK(said.size()==k+1 && said.back()==chest,"board mode: prompt reopened on the same disc");
    ram[0x095cd0c0]=0x19; a->on_frame(); ram[0x095cd0c0]=6; a->on_frame();
    k=said.size(); ram[0x095cd0c0]=0x19; a->on_frame(); CHECK(said.size()==k+1 && said.back()==chest,"board mode: prompt reopened straight to up");
    ram[0x095cd410]=0x08b82ae0u; a->command(oga::Command::WhereAmI); CHECK(said.back()==onC,"board mode: focus on her disc, query reads her disc");
    ram[0x095cd410]=0x08b82ae8u; ram[0x08b83714+0x84]=0x095cd082u; ram[0x095cd0c2]=0x19; a->command(oga::Command::WhereAmI); CHECK(said.back()==onC,"board mode: misaligned board, no prompt");
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=0x21; ram[0x095cd41c]=0x08b82ae8u; a->on_frame();
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Scan: D. Treasure Chest — Contains helpful items.","board mode: query reads the scan cursor");
    ram[0x095cd41c]=0xFFFFFFFFu; ram[0x095cd0c0]=6; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()==onC,"board mode: scan off, query reads her disc");
    ram[0x095cd0c2]=0; ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=0x19; ram[0x08b82a24]=23; ram[0x095d123c]=0x08b82ae8u; a->on_frame();
    a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("On D.",0)==0,"board mode: focus on the chest disc she stands on, query reads her disc");
    ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ae0u; ram[0x095cd0c0]=6; a->on_frame();
    // A board entered from the chapter shell (controller state 21, the Epilogue's included)
    // leaves ctrl+0x84 zero; the board object sits at the fixed 0x095CD080, so prompts still
    // open and read there (live 2026-12-26, addendum 149).
    { uint32_t sv=ram[0x08b83714+0x68]; ram[0x08b83714+0x68]=3; a->on_frame();   // off the board first: fresh
      ram[0x08b83714+0x68]=21; ram[0x08b83714+0x84]=0;
      ram[0x095cd0c0]=6; ram[0x095cd410]=0x08b82ae0u;
      for(int i=0;i<45;i++) a->on_frame();   // fresh board settles first
      k=said.size(); ram[0x095cd410]=0x08b82ae8u; ram[0x095cd0c0]=0x18; a->on_frame();
      CHECK(said.size()==k+1 && said.back()==chest,"board mode: state 21 board at the fixed object opens its prompt");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==chest,"board mode: state 21 query reads the open prompt");
      ram[0x095cd0c0]=6; a->on_frame();
      ram[0x08b83714+0x68]=sv; ram[0x08b83714+0x84]=0x095cd080u;
      ram[0x095cd410]=0x08b82ae0u; ram[0x095cd41c]=0xFFFFFFFFu; ram[0x095d123c]=0x08b82ae0u; ram[0x08b82a24]=22; a->on_frame(); }
    ram[0x095cd410]=0x08b82ae0u; ram[0x08b83714+0x84]=0; ram[0x095cd0c0]=0; a->on_frame(); }
  // Addendum 134: a board met fresh with the focus still on a piece (Cancel keeps it) and no
  // prompt open says her disc only; a prompt then opened, or really open at attach, is said.
  { auto frames=[&](int n){ for(int i=0;i<n;i++) a->on_frame(); };
    const std::string chest="Treasure Chest — Contains helpful items. Engage / Cancel", onC="On C. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.";
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x095cd410]=0x08b82ae8u;
    a->detach(); setfp(); CHECK(a->attach(&h),"stale focus: attach"); k=said.size(); frames(41);
    CHECK(said.size()==k+1 && said.back()==onC,"stale focus: her disc only, no prompt");
    k=said.size(); frames(5); CHECK(said.size()==k,"stale focus: then silent");
    ram[0x095cd0c0]=0x18; a->on_frame(); CHECK(said.size()==k+1 && said.back()==chest,"stale focus: the prompt opened there is said");
    ram[0x095cd0c0]=0x19; a->detach(); setfp(); a->attach(&h); k=said.size(); frames(41);
    CHECK(said.size()==k+2 && said[k]==onC && said.back()==chest,"open prompt at attach: said after her disc");
    ram[0x095cd0c0]=6; a->on_frame();
    k=said.size(); ram[0x095cd410]=0x08b82b08u; a->on_frame(); CHECK(said.size()==k+1 && said.back().rfind("Stigma of Chaos",0)==0,"after the first look: a new target at rest is said as before");
    ram[0x095cd410]=0x08b82ae8u; a->on_frame();
    ram[0x095cd0c0]=6; a->on_frame();
    ram[0x08b83714+0x84]=0; a->detach(); setfp(); a->attach(&h); k=said.size(); frames(41);
    CHECK(said.size()==k+2 && said.back()==chest,"mode unreadable at attach: the target is said as before");
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=0x1C; a->detach(); setfp(); a->attach(&h); k=said.size(); frames(60);
    CHECK(said.size()==k,"customization at attach: silent over the menu");
    ram[0x095cd0c0]=6; a->on_frame(); CHECK(said.size()==k+1 && said.back()==onC,"customization closed: her disc, no prompt");
    k=said.size(); frames(3); CHECK(said.size()==k,"customization closed: then silent");
    ram[0x095cd0c0]=0x18; a->on_frame(); CHECK(said.size()==k+1 && said.back()==chest,"customization closed: a prompt opened is said");
    ram[0x095cd0c0]=6; a->on_frame();
    ram[0x08b83714+0x68]=3; ram[0x095d123c]=0; a->on_frame(); ram[0x08b83714+0x68]=20; a->on_frame();
    k=said.size(); ram[0x095d123c]=0x08b82ae0u; a->on_frame();
    CHECK(said.size()==k+1 && said.back().rfind("On C, the entry disc.",0)==0,"from the field with a stale focus: the entry, no prompt");
    ram[0x095cd410]=0x08b82ae0u; ram[0x08b83714+0x84]=0; ram[0x095cd0c0]=0; a->on_frame(); }
  ram[0x095cd41c]=0x08b82ae0u; a->on_frame(); CHECK(said.back()=="Scan: C.","scan on C");
  ram[0x095cd41c]=0x08b82ae8u; a->on_frame(); CHECK(said.back()=="Scan: D. Treasure Chest — Contains helpful items.","scan chest");
  ram[0x095cd41c]=0x08b82af0u; a->on_frame(); CHECK(said.back()=="Scan: E. Enemy manikin.","scan manikin");
  ram[0x095cd41c]=0xFFFFFFFFu; k=said.size(); a->on_frame(); CHECK(said.size()==k,"scan off silent");
  ram[0x08b82a24]=24; ram[0x095d123c]=0x08b82af0u; ram[0x095cd410]=0x08b82af0u;
  a->on_frame(); CHECK(said.back()=="On E. Enemy manikin here. Left: chest on D. Right: F, empty. Up: nothing. Down: Kain on J.","on manikin disc");
  ram[0x08b82a24]=26; ram[0x095d123c]=0x08b82b00u; ram[0x095cd410]=0x08b82b00u;
  a->on_frame(); CHECK(said.back()=="On G. Left: F, empty. Right: Stigma of Chaos on H. Up: nothing. Down: nothing.","hop to G");
  ram[0x095cd410]=0x08b82b08u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos — Engaging this piece finishes the level. Engage / Cancel","stigma prompt");
  ram[0x08b83714+0x68]=21; a->on_frame(); CHECK(said.back()=="Level finished. Story Mode chapter select.","stigma exit");
  ram[0x095d123c]=0xFFFFFFFFu;   // the shell's measured manager value (session 13): cells broken
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"exit no repeat / shell silent");
  ram[0x08b83714+0x68]=20; ram[0x08b82a24]=30; ram[0x095d123c]=0x08b82a30u+8u*30u;  // unknown board
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"unknown grid silent");
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ad8u;        // grid/manager disagreement
  a->on_frame(); CHECK(said.size()==k,"disagreement silent");
  // Session 14: KP/Gil change announcements on the board (change-triggered only).
  ram[0x095d123c]=0x08b82ae0u; ram[0x095cd410]=0x08b82ae0u;   // settled on C again, focus at rest
  a->on_frame(); CHECK(said.back()=="On C, the entry disc. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.","board re-settles on C");
  ram[0x08bbfa00]=50; ram[0x08bbfa28]=50; a->on_frame(); CHECK(said.back()=="Gil: 50.","gil change speaks");
  ram[0x089d65a8]=0x09ae3b04u; ram[0x089d85bc]=0x09ae3b04u; ram[0x09ae3d64]=0;
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"kp baseline silent");
  ram[0x09ae3d64]=1; a->on_frame(); CHECK(said.back()=="KP: 1.","kp change speaks");
  ram[0x08bbfa00]=64; ram[0x08bbfa28]=64; a->on_frame(); CHECK(said.back()=="Gil: 64.","gil change 2");
  ram[0x09ae3d64]=0xFFFFFF9Eu; k=said.size(); a->on_frame(); CHECK(said.size()==k,"kp garbage silent");
  ram[0x089d85bc]=0x09ae3c04u; ram[0x09ae3d64]=2; a->on_frame(); CHECK(said.size()==k,"kp twin mismatch silent");
  ram[0x089d85bc]=0x09ae3b04u; a->on_frame(); CHECK(said.back()=="KP: 2.","kp sane again speaks");
  ram[0x08bbfa28]=999; k=said.size(); a->on_frame(); CHECK(said.size()==k,"gil pair disagreement silent");
  ram[0x08bbfa00]=78; ram[0x08bbfa28]=78; a->on_frame(); CHECK(said.back()=="Gil: 78.","gil pair restored speaks");
  // Session 14: Chapter 1's Crescent Lake board plays at ctrl state 21.
  for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {2,12,16,20,22,23,25,26,30,31,32,33,34,35,36,42,45,52,55}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x095cd570+0x40*55]=0x40000000u; ram[0x095cd570+0x40*55+8]=0x41000000u;   // Stigma disc 55 at (2,8)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=21; a->on_frame(); CHECK(said.back()=="Exited the gateway. Story Mode chapter select.","state 20 visit closes at 21");
  a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 30, empty.","lake entry disc 20");
  ram[0x08b82a24]=32; ram[0x095d123c]=0x08b82a30u+8u*32u; ram[0x095cd410]=0x08b82a30u+8u*32u;
  a->on_frame(); CHECK(said.back()=="On disc 32. Left: Fleeting Flash on disc 31. Right: Fleeting Flash on disc 33. Up: Capricious Reaper on disc 22. Down: disc 42, empty.","lake disc 32");
  ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Fleeting Flash — Lv 2. Battle stage: Old Chaos Shrine. KP chance: Win battle. Engage / Cancel","flash prompt");
  ram[0x095cd410]=0x08b82a30u+8u*32u; ram[0x095d123c]=0;   // battle: the board cells break
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"battle break silent, no exit");
  ram[0x095d123c]=0x08b82a30u+8u*32u; ram[0x09ae3d64]=3; ram[0x08bbfa00]=92; ram[0x08bbfa28]=92;
  a->on_frame(); CHECK(said[said.size()-2]=="KP: 3."&&said.back()=="Gil: 92.","battle deltas speak on return");
  ram[0x095cd41c]=0x08b82a30u+8u*36u; a->on_frame(); CHECK(said.back()=="Scan: disc 36. Laguna — Assist Character.","scan laguna");
  ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b82a24]=45; ram[0x095d123c]=0x08b82a30u+8u*45u; ram[0x095cd410]=0x08b82a30u+8u*45u;
  a->on_frame(); CHECK(said.back()=="On disc 45. Left: nothing. Right: nothing. Up: disc 35, empty. Down: Stigma of Chaos on disc 55.","lake disc 45");
  // Addendum 122: a disc past 59 that the table leaves out (the chest disc 62 below 52)
  // comes from the live disc objects, as a neighbour and as the disc she stands on.
  ram[0x08b82a30+8*62]=1; ram[0x095cd570+0x40*62]=0xC1200000u; ram[0x095cd570+0x40*62+8]=0x41400000u;   // disc 62 at (-10,12)
  ram[0x08b82a24]=52; ram[0x095d123c]=0x08b82a30u+8u*52u; ram[0x095cd410]=0x08b82a30u+8u*52u;
  a->on_frame(); CHECK(said.back()=="On disc 52. Delusory Dragoon here. Left: nothing. Right: nothing. Up: disc 42, empty. Down: disc 62, empty.","lake: the untabled disc below 52");
  ram[0x08b82a24]=62; ram[0x095d123c]=0x08b82a30u+8u*62u; ram[0x095cd410]=0x08b82a30u+8u*62u;
  a->on_frame(); CHECK(said.back()=="On disc 62. Left: nothing. Right: nothing. Up: Delusory Dragoon on disc 52. Down: nothing.","lake: standing on the untabled disc");
  // A tabled disc whose live object sits there is not taken for it: the table placed it.
  ram[0x08b82a30+8*62]=0; ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x41400000u;
  ram[0x08b82a24]=52; ram[0x095d123c]=0x08b82a30u+8u*52u; ram[0x095cd410]=0x08b82a30u+8u*52u;
  a->on_frame(); CHECK(said.back()=="On disc 52. Delusory Dragoon here. Left: nothing. Right: nothing. Up: disc 42, empty. Down: nothing.","lake: a tabled disc's live object is not an extra neighbour");
  ram.erase(0x095cd570+0x40*42); ram.erase(0x095cd570+0x40*42+8);
  // Standing on a grid that is neither in the table nor a live disc stays silent.
  ram[0x08b82a24]=62; ram[0x095d123c]=0x08b82a30u+8u*62u; ram[0x095cd410]=0x08b82a30u+8u*62u;
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"lake: a grid that is no disc, silent");
  ram.erase(0x095cd570+0x40*62); ram.erase(0x095cd570+0x40*62+8);
  ram[0x08b82a24]=45; ram[0x095d123c]=0x08b82a30u+8u*45u; ram[0x095cd410]=0x08b82a30u+8u*45u;
  a->on_frame();
  ram[0x095cd410]=0x08b82a30u+8u*55u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos — Engaging this piece finishes the level. Engage / Cancel","lake stigma prompt");
  ram[0x08b83714+0x68]=3; a->on_frame(); CHECK(said.back()=="Level finished.","lake exit to field");
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"lake exit no repeat");
  // Session 14: an unrecognised board is announced generically, pieces never named.
  for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
  ram[0x08b82a30+8*40]=1; ram[0x08b82a30+8*41]=1; ram[0x08b82a30+8*50]=1;
  ram[0x095cd570+0x40*41]=0x40800000u;   // disc 41 at (4,0); disc 40 at (0,0), disc 50 at (0,4)
  ram[0x095cd570+0x40*50+8]=0x40800000u;
  ram[0x08b83714+0x68]=21; ram[0x08b82a24]=40; ram[0x095d123c]=0x08b82a30u+8u*40u; ram[0x095cd410]=0x08b82a30u+8u*40u; ram[0x095cd41c]=0xFFFFFFFFu;
  a->on_frame(); CHECK(said.back()=="On disc 40, the entry disc. Left: nothing. Right: disc 41, empty. Up: nothing. Down: disc 50, empty.","generic board arrival");
  ram[0x095cd41c]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Scan: disc 41.","generic scan");
  ram[0x095cd41c]=0xFFFFFFFFu; ram[0x095cd410]=0x08b82a30u+8u*41u;
  k=said.size(); a->on_frame(); CHECK(said.size()==k,"generic prompt silent");
  ram[0x08b83714+0x68]=2; a->on_frame(); CHECK(said.back()=="Exited the gateway.","generic exit");
  // Addendum 87: the entry disc is the one she lands on. From the field the prologue
  // lands her on A, though the table's fingerprint disc is B.
  for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;
  ram[0x095cd570+0x40*27]=0x41200000u; ram[0x095cd570+0x40*27+8]=0xC0800000u;
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82ad0u; ram[0x095cd410]=0x08b82ad0u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame();
  CHECK(said.back()=="On A, the entry disc. Left: nothing. Right: B, empty. Up: nothing. Down: nothing.","field entry lands on A");
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82ad8u; ram[0x095cd410]=0x08b82ad8u; a->on_frame();
  CHECK(said.back()=="On B. Left: A, the entry disc. Right: C, empty. Up: T1, empty. Down: nothing.","B is not the entry when she landed on A");
  a->command(oga::Command::WhereAmI);
  CHECK(said.back()=="On B. Left: A, the entry disc. Right: C, empty. Up: T1, empty. Down: nothing.","Where Am I keeps the landing disc");
  ram[0x08b83714+0x68]=2; a->on_frame(); CHECK(said.back()=="Exited the gateway.","prologue exit from B");
  ram[0x08b83714+0x68]=20; a->command(oga::Command::WhereAmI);
  CHECK(said.back()=="On B. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.","the last visit's landing disc is forgotten on exit");
  a->on_frame();
  CHECK(said.back()=="On B, the entry disc. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.","a new visit takes its own landing disc");
  // Addendum 133: a fight while the board is live is forgotten once the board is back, and on
  // the 20 -> 21 exit (a Stigma fight finishes the level), and when detaching.
  { auto ovl=[&](bool on){ ram[0x08ABE9F4]=on?0xAFB3002Cu:0; ram[0x08ABE9F8]=on?0x00809825u:0; };
    auto frames=[&](int n){ for(int i=0;i<n;i++) a->on_frame(); };
    ram[0x095d123c]=0; ovl(true); frames(30); ram[0x095d123c]=0x08b82ad8u; k=said.size(); frames(2);
    CHECK(said.size()==k,"fight while live: back on the board, silent");
    ram[0x095d123c]=0xFFFFFFFFu; frames(1); ovl(false); frames(5);
    for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
    ram[0x08b82a30+8*40]=1; ram[0x08b82a30+8*41]=1; ram[0x08b82a30+8*50]=1;
    ram[0x08b82a24]=40; ram[0x095d123c]=0x08b82a30u+8u*40u; ram[0x095cd410]=0x08b82a30u+8u*40u; frames(1);
    CHECK(said.size()==k+1 && said.back()=="On disc 40, the entry disc. Left: nothing. Right: disc 41, empty. Up: nothing. Down: disc 50, empty.","another board after a fight that ended on the board: the entry, at once");
    ram[0x095d123c]=0; ovl(true); frames(30); k=said.size();
    ram[0x08b83714+0x68]=21; frames(1); CHECK(said.size()==k+1 && said.back()=="Exited the gateway. Story Mode chapter select.","a fight then the 20 to 21 exit");
    ovl(false); frames(3); ram[0x095d123c]=0x08b82a30u+8u*40u; frames(1);
    CHECK(said.size()==k+2 && said.back()=="On disc 40, the entry disc. Left: nothing. Right: disc 41, empty. Up: nothing. Down: disc 50, empty.","the board after that exit: the entry, at once");
    ram[0x095d123c]=0; ovl(true); frames(30); a->detach(); setfp(); CHECK(a->attach(&h),"board: attach after a fight");
    ovl(false); frames(1); k=said.size(); ram[0x095d123c]=0x08b82a30u+8u*40u; frames(1);
    CHECK(said.size()==k+1 && said.back().rfind("On disc 40, the entry disc.",0)==0,"attaching forgets the fight");
    for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
    ram[0x08b83714+0x68]=20; ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82ad8u; ram[0x095cd410]=0x08b82ad8u; }
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
  ram[0x08b82a30+8*40]=1; ram[0x08b82a30+8*41]=1; ram[0x08b82a30+8*50]=1;   // the generic board again
  // Addendum 85: pieces named from the game's own data on a board with no table. The piece
  // list (0x24-byte records from 0x08B82C60: u16 +2 1 on the board / 3 used up, u16 +4 2 live,
  // +0x20 the definition: s16 +0x12 type, +0x18 disc, +0x3A description line, +0x3C name line)
  // and the board pak through the board overlay's UI object (0x08B41CC0) +0xC8 -> handle.
  { const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(46,"x"); c2[45]="Kain"; tab(2,c2); }
    { std::vector<const char*> d4(10,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level."; tab(4,d4); }
    { std::vector<const char*> n5(10,"x"); n5[1]="Treasure Chest"; n5[6]="Stigma of Chaos"; n5[3]="Potion"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto piece=[&](int i,int type,int grid,int name,int desc,int st,int live){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i; ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint16_t)desc; ram[d+0x3c]=(uint16_t)name; };
    piece(0,6,41,1,1,1,2); piece(1,7,50,6,9,1,2); piece(2,0xc,40,-1,-1,1,2); piece(3,9,30,45,0,1,2); piece(4,3,40,3,1,1,2);
    for (int i=5;i<32;i++) piece(i,-1,-1,-1,-1,1,1);
    ram[0x08b82a30+8*30]=1; ram[0x095cd570+0x40*30+8]=0xC0800000u;   // disc 30 at (0,-4)
    ram[0x08b83714+0x68]=21; ram[0x08b82a24]=40; ram[0x095d123c]=0x08b82a30u+8u*40u; ram[0x095cd410]=0x08b82a30u+8u*40u; ram[0x095cd41c]=0xFFFFFFFFu;
    const char* full="On disc 40, the entry disc. Piece here. Left: nothing. Right: Treasure Chest on disc 41. Up: Kain on disc 30. Down: Stigma of Chaos on disc 50.";
    a->on_frame(); CHECK(said.back()==full,"live pieces named on an untabled board (battle and gimmick pieces left out; the battle piece reads \"piece\")");
    ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Treasure Chest — Contains helpful items. Engage / Cancel","live chest prompt");
    ram[0x095cd410]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Kain — Assist Character. Engage / Cancel","live assist prompt from the character names");
    ram[0x095cd410]=0x08b82a30u+8u*40u; a->on_frame();
    ram[0x095cd41c]=0x08b82a30u+8u*50u; a->on_frame(); CHECK(said.back()=="Scan: disc 50. Stigma of Chaos — Engaging this piece finishes the level.","live scan");
    ram[0x095cd41c]=0x08b82a30u+8u*40u; a->on_frame(); CHECK(said.back()=="Scan: disc 40. Piece.","battle piece unnamed on scan reads piece, not empty");
    ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
    // Each broken link leaves the pieces unnamed (the disc still read). The unaligned cases
    // point at a copy of the rest of the chain, so only the alignment check can refuse them.
    ram[UI+2+0xc8]=BK; ram[BK+1]=HB; ram[DF+2+0x12]=6; ram[DF+2+0x18]=41; ram[DF+2+0x3a]=1; ram[DF+2+0x3c]=1;
    struct Bad { uint32_t a, v; const char* m; } bads[] = {
      {0x08b41cc0,0,"no board UI"}, {0x08b41cc0,UI+2,"unaligned board UI"}, {UI+0xc8,0,"no text block"}, {UI+0xc8,BK+1,"unaligned text block"},
      {BK,0,"no pak handle"}, {BK,HB+2,"unaligned pak handle"}, {HB,PB+2,"unaligned pak"}, {PB+0xa,10,"field pak, not the board's"}, {PB,0,"not a mess pak"},
      {PL0+0x24*0+0x20,DF+2,"unaligned definition"}, {PL0+0x24*0+0x20,0x10,"definition outside RAM"}, {DF+0x18,42,"definition on another disc"},
      {PL0+0x24*0+2,3,"used chest"}, {PL0+0x24*0+4,1,"empty slot"}, {DF+0x3c,0xffff,"no name line"}, {DF+0x3a,0xffff,"no description line"},
      {DF+0x12,5,"type below 6"}, {DF+0x3c,10,"name line past the table"} };
    for (const Bad& b : bads) {
      uint32_t keep=ram[b.a]; ram[b.a]=b.v; a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("Treasure Chest")==std::string::npos && (said.back().find("disc 41, empty")!=std::string::npos || said.back().find("piece on disc 41")!=std::string::npos),b.m); ram[b.a]=keep; }
    a->command(oga::Command::WhereAmI); CHECK(said.back()==full,"names back once the links are whole");
    ram[PL0+0x24*31+0x20]=DF+0xf0*31; piece(31,6,41,1,1,1,2); piece(0,6,41,1,1,3,0);
    a->command(oga::Command::WhereAmI); CHECK(said.back()==full,"a live piece in the last slot is found");
    piece(0,6,41,1,1,1,2); piece(31,-1,-1,-1,-1,1,1);
    ram[0x095cd410]=0x08b82a30u+8u*41u; ram[0x095cd410]=0x08b82a30u+8u*50u; a->on_frame();
    CHECK(said.back()=="Stigma of Chaos — Engaging this piece finishes the level. Engage / Cancel","live stigma prompt");
    ram[0x08b83714+0x68]=3; a->on_frame(); CHECK(said.back()=="Level finished.","the finishing piece is known from its type");
    ram[0x08b83714+0x68]=21; ram[0x095cd410]=0x08b82a30u+8u*40u; a->on_frame();
    ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); ram[0x08b83714+0x68]=3; a->on_frame(); CHECK(said.back()=="Exited the gateway.","a chest prompt is not the finish");
    // On a known board the table speaks, except for a piece the game shows used up.
    for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
    for (int i=0;i<5;i++) piece(i,-1,-1,-1,-1,1,1);
    ram[0x08b83714+0x68]=20; ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ae0u; ram[0x095cd410]=0x08b82ae0u; a->on_frame();
    CHECK(said.back()=="On C, the entry disc. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.","tabled chest named while no record says otherwise");
    piece(0,6,23,1,1,3,0); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="On C, the entry disc. Left: B, empty. Right: D, empty. Up: nothing. Down: nothing.","looted tabled chest not named");
    ram[0x095cd410]=0x08b82ae8u; k=said.size(); a->on_frame(); CHECK(said.size()==k,"looted chest: no prompt");
    ram[0x095cd410]=0x08b82ae0u; ram[0x095cd41c]=0x08b82ae8u; a->on_frame(); CHECK(said.back()=="Scan: D.","looted chest: scan reads the disc alone");
    ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
    piece(1,6,23,1,1,1,2); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="On C, the entry disc. Left: B, empty. Right: chest on D. Up: nothing. Down: nothing.","a live record on the disc keeps the table's piece");
    piece(1,-1,-1,-1,-1,1,1); piece(0,6,23,1,1,1,1); a->command(oga::Command::WhereAmI);
    CHECK(said.back().find("chest on D")!=std::string::npos,"an empty-state record does not hide the piece");
    piece(0,-1,-1,-1,-1,1,1);
    // Addendum 135: a hidden event trigger (type 12) left live on the disc of a used piece
    // does not bring the piece back; on its own it doesn't hide the table's piece either.
    { const std::string onCe="On C, the entry disc. Left: B, empty. Right: D, empty. Up: nothing. Down: nothing.";
      piece(0,6,23,1,1,3,0); piece(1,0xc,23,-1,-1,1,2); a->command(oga::Command::WhereAmI);
      CHECK(said.back()==onCe,"switch: a used piece with a live trigger reads empty");
      ram[0x095cd410]=0x08b82ae8u; k=said.size(); a->on_frame(); CHECK(said.size()==k,"switch: no prompt for the used piece");
      ram[0x095cd410]=0x08b82ae0u; ram[0x095cd41c]=0x08b82ae8u; a->on_frame(); CHECK(said.back()=="Scan: D.","switch: scan reads the disc alone");
      ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
      piece(2,0xb,23,-1,-1,1,2); a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("chest on D")!=std::string::npos,"switch: another live type still keeps the piece");
      piece(2,0xd,23,-1,-1,1,2); a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("chest on D")!=std::string::npos,"switch: a live type past it still keeps the piece");
      piece(2,-1,-1,-1,-1,1,1); piece(0,6,23,1,1,1,2); a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("chest on D")!=std::string::npos,"switch: a live piece beside the trigger is named");
      piece(0,-1,-1,-1,-1,1,1); a->command(oga::Command::WhereAmI);
      CHECK(said.back().find("chest on D")!=std::string::npos,"switch: a trigger alone leaves the table's piece");
      piece(0,6,23,1,1,3,0); piece(1,0xc,24,-1,-1,1,2); a->command(oga::Command::WhereAmI);
      CHECK(said.back()==onCe,"switch: a trigger on another disc changes nothing");
      piece(0,-1,-1,-1,-1,1,1); piece(1,-1,-1,-1,-1,1,1); }
    // The board's banner (addendum 121): an object at +0x20 of the UI block (class word 0x089CEEE0
    // at +0x24) with a queue of 0x1C-byte entries from +0x48 (+4 handle, +8 table, +0xC line,
    // +0x10 value, +0x14 values) and the count at +0xD4, spoken as the object takes one off.
    { const uint32_t BO=0x0972c090u, Q=BO+0x48, GD=0x0972e000u, GC=0x0972e400u, GT=0x0972e800u, ID=0x0972f000u, IC=0x0972f400u, IT=0x0972f800u;
      tab(12,{"Obtained \x13 PP\x1b from chest!","Obtained \x13 gil\x1b from chest!","Obtained \x18\x1b from chest!","Obtained \x1a\x1b from chest!","Obtained \x13\x1b from chest!"});
      auto raw=[&](uint32_t T,std::vector<const char*> lines){ ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
        for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
          ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
      raw(GT,{"x","x","x","Buckler"}); ram[0x09b4e828]=4; ram[0x09b4e82c]=GT; ram[0x089d740c]=GD; ram[0x089d7408]=GC; ram[GC+8]=1; ram[GD]=57; ram[GD+2]=3;
      raw(IT,{"x","Hi-Potion"}); ram[0x09b49118]=2; ram[0x09b4911c]=IT; ram[0x089d72bc]=ID; ram[0x089d72b8]=IC; ram[IC+8]=1; ram[ID]=112; ram[ID+2]=1;
      auto ent=[&](uint32_t i,uint32_t t,uint32_t line,int32_t v,uint32_t n){ uint32_t e=Q+0x1c*i; ram[e]=0x08c15c50u; ram[e+4]=HB; ram[e+8]=t; ram[e+0xc]=line; ram[e+0x10]=(uint32_t)v; ram[e+0x14]=n; };
      ram[BK+0x20]=BO; ram[BO+0x24]=0x089ceee0u; ram[BO+0xd4]=0; a->on_frame();
      ent(0,12,2,57,1); ram[BO+0xd4]=1; size_t k=said.size(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"board banner: filed, not yet drawn, silent");
      ram[BO+0xd4]=0; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Obtained Buckler from chest!","board banner: a piece from a chest as it is drawn");
      a->on_frame(); a->on_frame(); CHECK(said.size()==k+1,"board banner: no repeat");
      ent(0,12,1,300,1); ent(1,12,3,112,1); ram[BO+0xd4]=2; a->on_frame();
      ent(0,12,3,112,1); ram[BO+0xd4]=1; a->on_frame(); CHECK(said.back()=="Obtained 300 gil from chest!","board banner: gil, the first of two");
      ram[BO+0xd4]=0; a->on_frame(); CHECK(said.back()=="Obtained Hi-Potion from chest!","board banner: an item, the second");
      ent(0,12,0,5,1); ent(1,12,2,57,1); ram[BO+0xd4]=2; a->on_frame(); ram[BO+0xd4]=0; a->on_frame();
      CHECK(said.back()=="Obtained 5 PP from chest! Obtained Buckler from chest!","board banner: two taken off at once, in order");
      ent(0,5,1,0,0); ram[BO+0xd4]=1; a->on_frame(); ram[BO+0xd4]=0; a->on_frame(); CHECK(said.back()=="Treasure Chest","board banner: a line with no values from another table");
      // What can't be built stays quiet.
      struct BQ { uint32_t t, line; int32_t v; uint32_t n; const char* m; } bq[]={ {12,4,3,1,"board banner: a name from another file, silent"}, {12,4,112,1,"board banner: a name from another file, silent (an item number)"},
        {5,1,3,1,"board banner: a value on another table, silent"}, {12,2,58,1,"board banner: a piece not in the table, silent"},
        {12,2,57,2,"board banner: two values, silent"}, {14,0,0,0,"board banner: a table past the pak, silent"} };
      for(const BQ& b: bq){ ent(0,b.t,b.line,b.v,b.n); ram[BO+0xd4]=1; a->on_frame(); k=said.size(); ram[BO+0xd4]=0; a->on_frame(); CHECK(said.size()==k,b.m); }
      // The object's guards: each makes the queue unread, so its next take is not spoken.
      struct BG { uint32_t at, bad; const char* m; } bg[]={ {BO+0x24,0x089ceee4u,"board banner: another class, silent"}, {BK+0x20,BO+2,"board banner: unaligned object, silent"},
        {BK+0x20,0,"board banner: no object, silent"}, {UI+0xc8,0,"board banner: no UI block, silent"}, {0x08b41cc0,0,"board banner: no board UI, silent"},
        {UI+0xc8,BK+2,"board banner: unaligned UI block, silent"}, {0x08b41cc0,UI+2,"board banner: unaligned board UI, silent"} };
      // Each bad address leads on to a good-looking object, so only the alignment check stops it.
      ram[BO+2+0x24]=0x089ceee0u; ram[BK+2+0x20]=BO; ram[UI+2+0xc8]=BK;
      for(const BG& g: bg){ ent(0,12,2,57,1); ram[BO+0xd4]=1; a->on_frame(); uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); ram[g.at]=keep;
        ram[BO+0xd4]=0; a->on_frame(); CHECK(said.size()==k,g.m);
        ram[BO+0xd4]=1; a->on_frame(); ram[BO+0xd4]=0; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Obtained Buckler from chest!",g.m); }
      ent(0,12,2,57,1); ram[BO+0xd4]=6; a->on_frame(); k=said.size(); ram[BO+0xd4]=0; a->on_frame(); CHECK(said.size()==k,"board banner: a count past five is not a queue");
      for(uint32_t x: {0x09b4e828u,0x09b4e82cu,0x089d740cu,0x089d7408u,0x09b49118u,0x09b4911cu,0x089d72bcu,0x089d72b8u,BK+0x20,BK+0x22,UI+0xca}) ram.erase(x);
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if((f>=BO && f<BO+0x100) || (f>=GD && f<0x09730000u)) it=ram.erase(it); else ++it; } }
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
    ram[0x08b41cc0]=0; }
  // Session 16: Chapter 1's Sage's Path board (state 20, field-entered). Its
  // fingerprint must NOT require a Stigma: none is on the board at entry.
  for (int g=0;g<60;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {2,3,4,6,7,12,13,14,16,20,21,22,23,24,25,26,32,33,34,35,42,44}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","sages entry disc 20");
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u;
  a->on_frame(); CHECK(said.back()=="On disc 22. Left: disc 21, empty. Right: disc 23, empty. Up: Idle Sky Pirate on disc 12. Down: Fleeting Flash on disc 32.","sages disc 22");
  ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 6. Battle stage: Order's Sanctuary. KP chance: Win battle. Engage / Cancel","sky pirate prompt");
  ram[0x095cd410]=0x08b82a30u+8u*22u; a->on_frame();
  ram[0x08b82a24]=24; ram[0x095d123c]=0x08b82a30u+8u*24u; ram[0x095cd410]=0x08b82a30u+8u*24u;
  a->on_frame(); CHECK(said.back()=="On disc 24. Left: disc 23, empty. Right: Delusory Dragoon on disc 25. Up: disc 14, empty. Down: disc 34, empty.","sages disc 24");
  ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 2. Battle stage: Lunar Subterrane. KP chance: Win battle. Engage / Cancel","dragoon lv2 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame();
  ram[0x08b82a24]=34; ram[0x095d123c]=0x08b82a30u+8u*34u; ram[0x095cd410]=0x08b82a30u+8u*34u;
  a->on_frame(); CHECK(said.back()=="On disc 34. Left: disc 33, empty. Right: Tifa on disc 35. Up: disc 24, empty. Down: disc 44, empty.","sages disc 34");
  ram[0x095cd410]=0x08b82a30u+8u*35u; a->on_frame(); CHECK(said.back()=="Tifa \u2014 Assist Character. Engage / Cancel","tifa prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame();
  ram[0x095cd41c]=0x08b82a30u+8u*35u; a->on_frame(); CHECK(said.back()=="Scan: disc 35. Tifa \u2014 Assist Character.","scan tifa");
  ram[0x095cd41c]=0x08b82a30u+8u*7u; a->on_frame(); CHECK(said.back()=="Scan: disc 7. ??? \u2014 Engage this piece to find its true form.","scan unknown");
  ram[0x095cd41c]=0x08b82a30u+8u*16u; a->on_frame(); CHECK(said.back()=="Scan: disc 16. Treasure Chest \u2014 Contains helpful items.","scan sages chest");
  ram[0x095cd41c]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Scan: disc 32. Fleeting Flash \u2014 Lv 6. Battle stage: Order's Sanctuary.","scan flash lv6");
  ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x095cd410]=0x08b82a30u+8u*7u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","unknown prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame();
  ram[0x08b82a24]=14; ram[0x095d123c]=0x08b82a30u+8u*14u; ram[0x095cd410]=0x08b82a30u+8u*14u;
  a->on_frame(); CHECK(said.back()=="On disc 14. Left: disc 13, empty. Right: nothing. Up: disc 4, empty. Down: disc 24, empty.","sages disc 14");
  // Session 21: Chapter 1's Gateway of Fools and Hope (state 20).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,4,12,14,15,20,21,24,32,33,34,43}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: Fleeting Flash on disc 21. Up: nothing. Down: nothing.","fools entry");
  {
    // Addendum 137: disc 22 is the bridge past the toll fight, its record off until the
    // Flash on 21 is beaten. The board is still known without it and with it.
    const uint32_t R=0x08b82a30u;
    auto stand=[&](int g){ ram[0x08b82a24]=g; ram[0x095d123c]=R+8u*g; ram[0x095cd410]=R+8u*g; a->on_frame(); };
    ram[0x095cd41c]=R+8u*2u; a->on_frame(); CHECK(said.back()=="Scan: disc 2. Idle Sky Pirate \u2014 Lv 6. Battle stage: Old Chaos Shrine.","fools: pirate scanned before the bridge");
    ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
    stand(12); CHECK(said.back()=="On disc 12. Left: nothing. Right: nothing. Up: Idle Sky Pirate on disc 2. Down: nothing.","fools: no bridge below 12 before the toll fight");
    { size_t k0=said.size(); stand(22); CHECK(said.size()==k0,"fools: the bridge's grid read before it is on says nothing"); }
    stand(12); ram[0x095cd410]=R+8u*12u; a->on_frame();
    ram[R+8*22]=1;   // the toll fight won: the bridge's record turns on
    stand(22); CHECK(said.back()=="On disc 22. Left: Fleeting Flash on disc 21. Right: nothing. Up: disc 12, empty. Down: disc 32, empty.","fools: the bridge is a known disc");
    stand(12); CHECK(said.back()=="On disc 12. Left: nothing. Right: nothing. Up: Idle Sky Pirate on disc 2. Down: disc 22, empty.","fools: board still known with the bridge");
    ram[0x095cd41c]=R+8u*2u; a->on_frame(); CHECK(said.back()=="Scan: disc 2. Idle Sky Pirate \u2014 Lv 6. Battle stage: Old Chaos Shrine.","fools: pirate scanned after the bridge");
    ram[0x095cd41c]=R+8u*33u; a->on_frame(); CHECK(said.back()=="Scan: disc 33. Delusory Dragoon \u2014 Lv 2. Battle stage: World of Darkness.","fools: dragoon scanned after the bridge");
    ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
    ram[R+8*23]=1; ram[0x095cd41c]=R+8u*2u; a->on_frame(); CHECK(said.back()=="Scan: disc 2.","fools: an unlisted disc still makes the board unknown");
    ram[0x095cd41c]=0xFFFFFFFFu; a->on_frame();
    ram[R+8*23]=0; ram[R+8*22]=0;
  }
  // Session 25: Chapter 2's Encounters and Treason.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,11,12,13,14,15,20,21,25,30,31,33,34,35,36,37,40,43,50,51,52,53,63,64}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry disc 53 at (-6,8)
  ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 53, the entry disc. Left: disc 52, empty. Right: nothing. Up: disc 43, empty. Down: disc 63, empty.","encounters entry");
  // Session 26: Chapter 2's Gulg Gateway (a 90-second board).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,2,3,4,11,12,13,20,21,23,25,30,31,33,34,35,41,43,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*11]=0xC1600000u; ram[0x095cd570+0x40*11+8]=0xC1000000u;   // entry disc 11 at (-14,-8)
  ram[0x08b82a24]=11; ram[0x095d123c]=0x08b82a30u+8u*11u; ram[0x095cd410]=0x08b82a30u+8u*11u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 11, the entry disc. Left: nothing. Right: disc 12, empty. Up: nothing. Down: disc 21, empty.","gulg entry");
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u; ram[0x095cd410]=0x08b82a30u+8u*3u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 3. Idle Sky Pirate here. Left: disc 2, empty. Right: Summonstone on disc 4. Up: nothing. Down: disc 13, empty.","gulg disc 3");
  ram[0x095cd410]=0x08b82a30u+8u*4u; a->on_frame(); CHECK(said.back()=="Summonstone \u2014 An unknown summon is sealed within. Engage / Cancel","summonstone prompt");
  ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame();
  // Session 27: Chapter 2's Snow of Sorrow.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,2,3,11,20,21,22,23,24,31,32,33,42,43,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;   // entry disc 22 at (-10,-4)
  ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // Stigma disc 42 at (-10,4)
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 22, the entry disc. Left: disc 21, empty. Right: disc 23, empty. Up: nothing. Down: disc 32, empty.","snow entry");
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21. Left: Idle Sky Pirate on disc 20. Right: disc 22, the entry disc. Up: Idle Sky Pirate on disc 11. Down: Fleeting Flash on disc 31.","snow disc 21");
  ram[0x095cd410]=0x08b82a30u+8u*20u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 7. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","snow 90s prompt");
  ram[0x095cd410]=0x08b82a30u+8u*21u; a->on_frame();
  // Session 27: Chapter 2's Seasonless Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,10,20,23,24,25,30,31,32,33,34,35,40,43,50,53,54,55,60}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*31]=0xC1600000u; ram[0x095cd570+0x40*31+8]=0x00000000u;   // entry disc 31 at (-14,0)
  ram[0x095cd570+0x40*55]=0x40000000u; ram[0x095cd570+0x40*55+8]=0x41000000u;   // Stigma disc 55 at (2,8)
  ram[0x08b82a24]=31; ram[0x095d123c]=0x08b82a30u+8u*31u; ram[0x095cd410]=0x08b82a30u+8u*31u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 31, the entry disc. Left: disc 30, empty. Right: disc 32, empty. Up: nothing. Down: nothing.","seasonless entry");
  // Session 28: Chapter 3's first gateway (banner name never recorded).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {4,12,13,14,21,23,30,31,32,33,41,43,44,52,53,54,62}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*30]=0xC1900000u; ram[0x095cd570+0x40*30+8]=0x00000000u;   // entry disc 30 at (-18,0)
  ram[0x095cd570+0x40*44]=0xC0000000u; ram[0x095cd570+0x40*44+8]=0x40800000u;   // Stigma disc 44 at (-2,4)
  ram[0x08b82a24]=30; ram[0x095d123c]=0x08b82a30u+8u*30u; ram[0x095cd410]=0x08b82a30u+8u*30u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 30, the entry disc. Left: nothing. Right: chest on disc 31. Up: nothing. Down: nothing.","ch3 first entry");
  // Session 29: Chapter 3's Gateway To Decay.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {11,14,20,21,22,23,24,25,26,32,33,34,41,42,44,45,46,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x095cd570+0x40*46]=0x40C00000u; ram[0x095cd570+0x40*46+8]=0x40800000u;   // Stigma disc 46 at (6,4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","decay entry");
  ram[0x08b82a24]=41; ram[0x095d123c]=0x08b82a30u+8u*41u; ram[0x095cd410]=0x08b82a30u+8u*41u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 41. Fleeting Flash here. Left: nothing. Right: disc 42, empty. Up: nothing. Down: Potion on disc 51.","decay disc 41");
  ram[0x095cd410]=0x08b82a30u+8u*51u; a->on_frame(); CHECK(said.back()=="Potion. Engage / Cancel","potion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame();
  // Session 35: Chapter 4's West Melmond Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,11,12,20,21,22,23,24,25,26,31,34,35,41,45,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x095cd570+0x40*26]=0x40C00000u; ram[0x095cd570+0x40*26+8]=0xC0800000u;   // Stigma disc 26 at (6,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","west melmond entry");
  // Session 35: Chapter 4's North Melmond Gateway (entry disc past 60).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {3,13,22,23,31,33,34,35,43,45,51,52,53,54,63}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*63]=0xC0C00000u; ram[0x095cd570+0x40*63+8]=0x41400000u;   // entry disc 63 at (-6,12)
  ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;   // Stigma disc 3 at (-6,-12)
  ram[0x08b82a24]=63; ram[0x095d123c]=0x08b82a30u+8u*63u; ram[0x095cd410]=0x08b82a30u+8u*63u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 63, the entry disc. Left: nothing. Right: nothing. Up: disc 53, empty. Down: nothing.","north melmond entry");
  // Session 35: Chapter 4's Gateway to the Shrine (the Blue board).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,3,5,12,13,14,20,22,24,25,26,31,32,33,34,42}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*13]=0xC0C00000u; ram[0x095cd570+0x40*13+8]=0xC1000000u;   // entry disc 13 at (-6,-8)
  ram[0x095cd570+0x40*14]=0xC0000000u; ram[0x095cd570+0x40*14+8]=0xC1000000u;   // Stigma disc 14 at (-2,-8)
  ram[0x08b82a24]=13; ram[0x095d123c]=0x08b82a30u+8u*13u; ram[0x095cd410]=0x08b82a30u+8u*13u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 13, the entry disc. Left: disc 12, empty. Right: Stigma of Chaos on disc 14. Up: disc 3, empty. Down: nothing.","blue entry");
  // Session 35: Chapter 4's Southern Shrine Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,10,11,12,14,15,20,22,24,30,31,32,33,34,35,36,37,40,42,44,51,52,53,54,60}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry disc 53 at (-6,8)
  ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 53, the entry disc. Left: disc 52, empty. Right: disc 54, empty. Up: nothing. Down: nothing.","south shrine entry");
  // Session 37: Chapter 5's North Sanctuary Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,2,4,10,12,14,20,21,22,23,24,30,32,33,34,40,42,43,52}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*52]=0xC1200000u; ram[0x095cd570+0x40*52+8]=0x41000000u;   // entry disc 52 at (-10,8)
  ram[0x095cd570+0x40*2]=0xC1200000u; ram[0x095cd570+0x40*2+8]=0xC1400000u;   // Stigma disc 2 at (-10,-12)
  ram[0x08b82a24]=52; ram[0x095d123c]=0x08b82a30u+8u*52u; ram[0x095cd410]=0x08b82a30u+8u*52u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 52, the entry disc. Left: nothing. Right: nothing. Up: disc 42, empty. Down: nothing.","north sanctuary entry");
  // Session 37: Chapter 5's Forsaken Kingdom.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,10,11,13,20,21,22,23,24,25,30,31,33,40,43}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: disc 10, empty. Down: disc 30, empty.","forsaken entry");
  // Session 39: Chapter 6's Sunken Lake Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,3,12,13,20,21,22,23,24,25,26,32,34,42,44}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry disc 20 at (-18,-4)
  ram[0x095cd570+0x40*26]=0x40C00000u; ram[0x095cd570+0x40*26+8]=0xC0800000u;   // Stigma disc 26 at (6,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","sunken entry");
  // Session 46: Chapter 6's Legendary Lake Gateway.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,3,4,5,10,12,13,14,20,21,22,23,24,30,32,34}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*32]=0xC1200000u; ram[0x095cd570+0x40*32+8]=0x00000000u;   // entry disc 32 at (-10,0)
  ram[0x095cd570+0x40*34]=0xC0000000u; ram[0x095cd570+0x40*34+8]=0x00000000u;   // Stigma disc 34 at (-2,0)
  ram[0x08b82a24]=32; ram[0x095d123c]=0x08b82a30u+8u*32u; ram[0x095cd410]=0x08b82a30u+8u*32u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 32, the entry disc. Left: nothing. Right: nothing. Up: disc 22, empty. Down: nothing.","legendary entry");
  // Session 60: Chapter 6's Gateway of True Intent.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {3,13,21,22,23,24,25,30,33,43,44,51,52,53,55}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry disc 53 at (-6,8)
  ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;   // Stigma disc 3 at (-6,-12)
  ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 53, the entry disc. Left: disc 52, empty. Right: nothing. Up: disc 43, empty. Down: nothing.","true intent entry");
  // Session 63: Chapter 6's Ryukahn Gateway (the Stigma presents as ???).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {2,10,11,12,13,14,21,23,31,32,33,34,35,36,42,44}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // entry disc 42 at (-10,4)
  ram[0x095cd570+0x40*2]=0xC1200000u; ram[0x095cd570+0x40*2+8]=0xC1400000u;   // Stigma disc 2 at (-10,-12)
  ram[0x08b82a24]=42; ram[0x095d123c]=0x08b82a30u+8u*42u; ram[0x095cd410]=0x08b82a30u+8u*42u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","ryukahn entry");
  ram[0x08b82a24]=12; ram[0x095d123c]=0x08b82a30u+8u*12u; ram[0x095cd410]=0x08b82a30u+8u*12u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 12. Delusory Dragoon here. Left: Firion on disc 11. Right: disc 13, empty. Up: ??? on disc 2. Down: nothing.","ryukahn disc 12");
  ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","ryukahn stigma prompt");
  ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame();
  // Session 68: Chapter 7's Solitude and Treachery (a 90-second board).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {3,4,5,6,12,13,15,20,21,22,23,25,32,33,35,43,44,45,46}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // entry disc 21 at (-14,-4)
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // Stigma disc 20 at (-18,-4)
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: Stigma of Chaos on disc 20. Right: disc 22, empty. Up: nothing. Down: nothing.","solitude entry");
  ram[0x08b82a24]=13; ram[0x095d123c]=0x08b82a30u+8u*13u; ram[0x095cd410]=0x08b82a30u+8u*13u;
  a->on_frame(); CHECK(said.back()=="On disc 13. Left: Imitation Despot on disc 12. Right: nothing. Up: Ephemeral Vision on disc 3. Down: disc 23, empty.","solitude disc 13");
  ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Ephemeral Vision \u2014 Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","vision prompt");
  ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame();
  ram[0x08b82a24]=33; ram[0x095d123c]=0x08b82a30u+8u*33u; ram[0x095cd410]=0x08b82a30u+8u*33u;
  a->on_frame(); CHECK(said.back()=="On disc 33. Left: Delusory Dragoon on disc 32. Right: nothing. Up: disc 23, empty. Down: Counterfeit Wraith on disc 43.","solitude disc 33");
  ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 1. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","dragoon prompt");
  ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame();
  ram[0x095cd41c]=0x08b82a30u+8u*6u; a->on_frame(); CHECK(said.back()=="Scan: disc 6. Treasure Chest \u2014 Contains helpful items.","scan solitude chest");
  ram[0x095cd41c]=0xFFFFFFFFu;
  // 2026-12-26: Chapter 7's Frozen Continent (live from the 100% save's replay) -- a
  // 90-second board whose finish is the ??? piece on disc 3, not a Stigma.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,2,3,10,12,20,21,22,23,24,25,30,31,32,33,41,42,52}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // entry disc 21 at (-14,-4)
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: Fleeting Flash on disc 20. Right: disc 22, empty. Up: nothing. Down: disc 31, empty.","frozen continent entry");
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u; ram[0x095cd410]=0x08b82a30u+8u*3u;
  a->on_frame(); CHECK(said.back()=="On disc 3. ??? here. Left: Imaginary Brawler on disc 2. Right: nothing. Up: nothing. Down: nothing.","frozen boss disc");
  ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Imaginary Brawler \u2014 Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","frozen brawler prompt");
  ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 1. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","frozen dragoon prompt");
  ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Fallacious Tree \u2014 Lv 16. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","frozen tree prompt");
  ram[0x095cd410]=0x08b82a30u+8u*42u; a->on_frame(); CHECK(said.back()=="Imaginary Brawler \u2014 Lv 4. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","frozen rift brawler prompt");
  ram[0x08b82a24]=2; ram[0x095d123c]=0x08b82a30u+8u*2u; ram[0x095cd410]=0x08b82a30u+8u*3u;
  a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","frozen boss prompt");
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u;
  ram[0x095cd410]=0x08b82a30u+8u*52u; a->on_frame(); CHECK(said.back()=="Potion. Engage / Cancel","frozen potion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*3u;
  // Chapter 7's Snow of Sorrow has the same disc fingerprint and geometry as Chapter 2's:
  // the piece models tell them apart. The two sig discs hold enemy01/enemy02 live here.
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,2,3,11,20,21,22,23,24,31,32,33,42,43,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;   // entry disc 22 at (-10,-4)
  ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // Stigma disc 42 at (-10,4)
  { const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,24,"enemy01"); model(1,3,33,"enemy02");
    for (int i=2;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 22, the entry disc. Left: disc 21, empty. Right: disc 23, empty. Up: nothing. Down: disc 32, empty.","snow7 entry");
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u;
    a->on_frame(); CHECK(said.back()=="On disc 21. Left: enemy manikin on disc 20. Right: disc 22, the entry disc. Up: Fleeting Flash on disc 11. Down: disc 31, empty.","snow7 disc 21");
    ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 7. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","snow7 wraith prompt");
    ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Imitation Despot \u2014 Lv 11. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","snow7 despot prompt");
    // With the piece models gone the same disc set falls through to Chapter 2's table.
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: Idle Sky Pirate on disc 20. Right: disc 22, empty. Up: Idle Sky Pirate on disc 11. Down: Fleeting Flash on disc 31.","snow2 falls through when the models are absent"); }
  // 2026-12-26: Chapter 7's Ryukahn Gateway (not Chapter 6's Ryukahn: different disc set).
  ram[0x08b83714+0x68]=2; a->on_frame();   // leave the previous board
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {2,10,11,12,13,15,16,21,23,30,31,32,33,35,36,40,42,44}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // entry disc 42 at (-10,4)
  ram[0x095cd570+0x40*2]=0xC1200000u; ram[0x095cd570+0x40*2+8]=0xC1400000u;   // Stigma disc 2 at (-10,-12)
  ram[0x08b82a24]=42; ram[0x095d123c]=0x08b82a30u+8u*42u; ram[0x095cd410]=0x08b82a30u+8u*42u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","ryu7 entry");
  ram[0x08b82a24]=12; ram[0x095d123c]=0x08b82a30u+8u*12u; ram[0x095cd410]=0x08b82a30u+8u*12u;
  a->on_frame(); CHECK(said.back()=="On disc 12. Left: Kain on disc 11. Right: Imaginary Brawler on disc 13. Up: Stigma of Chaos on disc 2. Down: nothing.","ryu7 disc 12");
  ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Kain \u2014 Assist Character. Engage / Cancel","ryu7 kain prompt");
  ram[0x095cd410]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Fleeting Flash \u2014 Lv 16. Battle stage: Old Chaos Shrine. KP chance: Win battle. Engage / Cancel","ryu7 flash prompt");
  ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win battle. Engage / Cancel","ryu7 dragoon prompt");
  ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="Imaginary Brawler \u2014 Lv 11. Battle stage: Pandaemonium. KP chance: Win battle. Engage / Cancel","ryu7 brawler prompt");
  ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","ryu7 stigma prompt");
  // 2026-12-26: the Epilogue's optional blue gateways. Recurring Tragedy (28 discs, entry 60,
  // Stigma 40) and Gateway of Lost Innocence (18 discs, entry 11, Stigma 1).
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,2,3,4,5,15,20,21,22,23,24,25,34,35,40,42,43,44,50,53,54,60,61,62,63,64,65}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*60]=0xC1900000u; ram[0x095cd570+0x40*60+8]=0x41400000u;   // entry disc 60 at (-18,12)
  ram[0x095cd570+0x40*40]=0xC1900000u; ram[0x095cd570+0x40*40+8]=0x40800000u;   // Stigma disc 40 at (-18,4)
  ram[0x08b82a24]=60; ram[0x095d123c]=0x08b82a30u+8u*60u; ram[0x095cd410]=0x08b82a30u+8u*60u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 60, the entry disc. Left: nothing. Right: disc 61, empty. Up: disc 50, empty. Down: nothing.","recurring tragedy entry");
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u;
  a->on_frame(); CHECK(said.back()=="On disc 22. Left: Transient Gunner on disc 21. Right: disc 23, empty. Up: nothing. Down: nothing.","recurring tragedy disc 22");
  ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Ephemeral Summoner \u2014 Lv 24. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","recurring tragedy summoner prompt");
  ram[0x095cd410]=0x08b82a30u+8u*54u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 24. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","recurring tragedy pirate prompt");
  ram[0x095cd410]=0x08b82a30u+8u*65u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 24. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","recurring tragedy dragoon prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 24. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","recurring tragedy girl prompt");
  ram[0x095cd410]=0x08b82a30u+8u*40u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","recurring tragedy stigma prompt");
  // Gateway of Lost Innocence
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,3,4,11,13,14,16,20,21,22,24,25,26,32,33,34,36}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*11]=0xC1600000u; ram[0x095cd570+0x40*11+8]=0xC1000000u;   // entry disc 11 at (-14,-8)
  ram[0x095cd570+0x40*1]=0xC1600000u; ram[0x095cd570+0x40*1+8]=0xC1400000u;   // Stigma disc 1 at (-14,-12)
  ram[0x08b82a24]=11; ram[0x095d123c]=0x08b82a30u+8u*11u; ram[0x095cd410]=0x08b82a30u+8u*11u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 11, the entry disc. Left: nothing. Right: nothing. Up: Stigma of Chaos on disc 1. Down: disc 21, empty.","lost innocence entry");
  ram[0x08b82a24]=2; ram[0x095d123c]=0x08b82a30u+8u*2u; ram[0x095cd410]=0x08b82a30u+8u*2u;
  a->on_frame(); CHECK(said.back()=="On disc 2. Phantasmal Harlequin here. Left: Stigma of Chaos on disc 1. Right: disc 3, empty. Up: nothing. Down: nothing.","lost innocence disc 2");
  ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame();
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u; ram[0x095cd410]=0x08b82a30u+8u*4u;
  a->on_frame(); CHECK(said.back()=="Transient Witch \u2014 Lv 24. Battle stage: Crystal World. KP chance: BRV Break within 60 seconds. Engage / Cancel","lost innocence witch prompt");
  ram[0x095cd410]=0x08b82a30u+8u*20u; a->on_frame(); CHECK(said.back()=="False Stalwart \u2014 Lv 24. Battle stage: The Rift. KP chance: BRV Break within 60 seconds. Engage / Cancel","lost innocence stalwart prompt");
  ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 35. Battle stage: The Rift. KP chance: BRV Break within 60 seconds. Engage / Cancel","lost innocence champion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","lost innocence stigma prompt");
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u; ram[0x095cd410]=0x08b82a30u+8u*2u;
  a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 19. Battle stage: Orphan's Cradle. KP chance: BRV Break within 60 seconds. Engage / Cancel","lost innocence harlequin prompt");
  ram[0x095cd410]=0x08b82a30u+8u*2u;
  // 2026-12-27: Scenario 013's Prologue board and Chapter 1's four boards (addendum 152).
  // Every prompt string below was read live at the piece; the KP chance is the board panel's.
  {
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,10,11,13,20,21,22,23,24,25,30,31,33,40,43,52,53,54}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
  ram[0x095cd570+0x40*25]=0x40000000u; ram[0x095cd570+0x40*25+8]=0xC0800000u;   // Stigma 25 at (2,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  // Scenario 013's chapters open on a board whose object is up before its mode word is real
  // and before the piece records are live (measured on Chapter 2's entry: mode 0x96CD100 and
  // every piece 1/1 for the whole opening scene). The arrival must wait for a real mode word,
  // or it reports a neighbour "empty" that holds an Emblem.
  ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=0x96cd100u; size_t k0=said.size(); ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.size()==k0,"s13 board: no arrival while the mode word is garbage");
  // A piece record still in the pre-activation 1/1 state holds the arrival back, so a disc
  // whose piece goes live after the opening scene is never called "empty".
  { const uint32_t PL0=0x08b82c60u, DF=0x095ce710u; uint32_t r=PL0, d=DF;
    ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=d; ram[d]=0x6d656e65u; ram[d+4]=0x30327900u; ram[d+0x12]=3; ram[d+0x18]=21;
    size_t k1=said.size(); ram[0x08b83714+0x68]=20; ram[0x095cd0c0]=6; for(int q=0;q<41;q++) a->on_frame(); CHECK(said.size()==k1,"s13 board: a 1/1 piece holds the arrival");
    ram[r+4]=2; for(int q=0;q<3;q++) a->on_frame();
    CHECK(said.back().rfind("On disc 20, the entry disc.",0)==0,"s13 prologue entry");
    for (uint32_t b=PL0; b<PL0+0x24; b++) ram.erase(b);
    for (uint32_t b=DF; b<DF+0x40; b++) ram.erase(b); }
  for(int q=0;q<2;q++) a->on_frame();
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u;
  a->on_frame(); CHECK(said.back()=="On disc 22. Left: disc 21, empty. Right: False Hero on disc 23. Up: nothing. Down: nothing.","s13 prologue disc 22");
  ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="False Hero \u2014 Lv 8. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 prologue false hero prompt");
  ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Fleeting Flash \u2014 Lv 8. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 prologue fleeting flash prompt");
  ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 prologue stigma prompt");
  ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*52u;
  a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 prologue chest prompt");
  // Chapter 1's first board: 21 discs, entry 52 at (-10,8), Stigma on 2.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,2,3,4,10,12,14,20,21,22,23,24,32,33,34,40,41,42,43,52}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*52]=0xC1200000u; ram[0x095cd570+0x40*52+8]=0x41000000u;   // entry 52 at (-10,8)
  ram[0x095cd570+0x40*2]=0xC1200000u; ram[0x095cd570+0x40*2+8]=0xC1400000u;     // Stigma 2 at (-10,-12)
  ram[0x08b82a24]=52; ram[0x095d123c]=0x08b82a30u+8u*52u; ram[0x095cd410]=0x08b82a30u+8u*52u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=21; a->on_frame(); CHECK(said.back()=="On disc 52, the entry disc. Left: nothing. Right: nothing. Up: disc 42, empty. Down: nothing.","s13 ch1 first board entry");
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u;
  ram[0x095cd410]=0x08b82a30u+8u*10u; a->on_frame(); CHECK(said.back()=="Fleeting Flash \u2014 Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch1 flash prompt");
  ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="False Hero \u2014 Lv 5. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch1 false hero prompt");
  ram[0x095cd410]=0x08b82a30u+8u*14u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch1 thief 8 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 5. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch1 thief 5 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*21u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch1 chest prompt");
  ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch1 stigma prompt");
  // Gateway of Good and Evil: 19 discs, entry 32 at (-10,0), no Stigma; ??? finish on 15.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {2,12,13,14,15,21,22,23,24,32,33,34,41,42,43,44,45,52,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*32]=0xC1200000u; ram[0x095cd570+0x40*32+8]=0;   // entry 32 at (-10,0)
  ram[0x08b82a24]=32; ram[0x095d123c]=0x08b82a30u+8u*32u; ram[0x095cd410]=0x08b82a30u+8u*32u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 32, the entry disc. Left: nothing. Right: disc 33, empty. Up: disc 22, empty. Down: disc 42, empty.","s13 gge entry");
  ram[0x08b82a24]=43; ram[0x095d123c]=0x08b82a30u+8u*43u;
  ram[0x095cd410]=0x08b82a30u+8u*52u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 5. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 gge dragoon prompt");
  ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.back()=="Imaginary Brawler \u2014 Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 gge brawler prompt");
  ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Ephemeral Vision \u2014 Lv 8. Battle stage: The Rift. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 gge vision prompt");
  ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 5. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 gge champion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*15u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 gge ??? prompt");
  // Beyond the Continent: 18 discs, entry 30 at (-18,0), Stigma on 50.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {11,21,22,23,24,30,31,32,33,34,35,42,43,44,50,51,52,54}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*30]=0xC1900000u; ram[0x095cd570+0x40*30+8]=0;   // entry 30 at (-18,0)
  ram[0x095cd570+0x40*50]=0xC1900000u; ram[0x095cd570+0x40*50+8]=0x41000000u;   // Stigma 50 at (-18,8)
  ram[0x08b82a24]=30; ram[0x095d123c]=0x08b82a30u+8u*30u; ram[0x095cd410]=0x08b82a30u+8u*30u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 btc entry");
  ram[0x08b82a24]=32; ram[0x095d123c]=0x08b82a30u+8u*32u;
  ram[0x095cd410]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 9. Battle stage: Order's Sanctuary. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 btc knight prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 15. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 btc champion prompt");
  ram[0x08b82a30+8*22]=0; ram[0x08b82a30+8*51]=0;
  // (51 is part of the set; put it back so the fingerprint still matches)
  ram[0x08b82a30+8*51]=1; ram[0x08b82a30+8*22]=1;
  ram[0x095cd410]=0x08b82a30u+8u*54u; a->on_frame(); CHECK(said.back()=="Imaginary Soldier \u2014 Lv 15. Battle stage: Order's Sanctuary. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 btc soldier prompt");
  ram[0x095cd410]=0x08b82a30u+8u*52u; a->on_frame(); CHECK(said.back()=="Ephemeral Vision \u2014 Lv 9. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 btc vision prompt");
  ram[0x095cd410]=0x08b82a30u+8u*51u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 9. Battle stage: Order's Sanctuary. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 btc second knight prompt");
  ram[0x095cd410]=0x08b82a30u+8u*50u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 btc stigma prompt");
  // Dried River Gateway: 15 discs, entry 3 at (-6,-12), Stigma on 40.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,3,10,13,20,21,22,23,24,33,34,40,41,42,43}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;   // entry 3 at (-6,-12)
  ram[0x095cd570+0x40*40]=0xC1900000u; ram[0x095cd570+0x40*40+8]=0x40800000u;   // Stigma 40 at (-18,4)
  ram[0x08b82a24]=3; ram[0x095d123c]=0x08b82a30u+8u*3u; ram[0x095cd410]=0x08b82a30u+8u*3u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 3, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 13, empty.","s13 drg entry");
  ram[0x08b82a24]=23; ram[0x095d123c]=0x08b82a30u+8u*23u;
  ram[0x095cd410]=0x08b82a30u+8u*10u; a->on_frame(); CHECK(said.back()=="Delusory Warlock \u2014 Lv 20. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 drg warlock prompt");
  ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Imaginary Soldier \u2014 Lv 14. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 drg soldier prompt");
  ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Fallacious Wanderer \u2014 Lv 14. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 drg wanderer prompt");
  ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 drg harlequin prompt");
  ram[0x095cd410]=0x08b82a30u+8u*40u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 drg stigma prompt");
  // Gulg Gateway: 20 discs, entry 11 at (-14,-8), no Stigma; ??? finish (Sephiroth Lv 20,
  // Planet's Core) on 25.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,2,3,4,11,12,13,20,21,23,25,30,31,32,33,34,35,41,43,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*11]=0xC1600000u; ram[0x095cd570+0x40*11+8]=0xC1000000u;   // entry 11 at (-14,-8)
  ram[0x08b82a24]=11; ram[0x095d123c]=0x08b82a30u+8u*11u; ram[0x095cd410]=0x08b82a30u+8u*11u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 11, the entry disc. Left: nothing. Right: disc 12, empty. Up: nothing. Down: disc 21, empty.","s13 gulg entry");
  ram[0x08b82a24]=31; ram[0x095d123c]=0x08b82a30u+8u*31u;
  ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 14. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 gulg pirate prompt");
  ram[0x08b82a24]=33; ram[0x095d123c]=0x08b82a30u+8u*33u;
  ram[0x095cd410]=0x08b82a30u+8u*31u; a->on_frame(); CHECK(said.back()=="Capricious Reaper \u2014 Lv 25. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 gulg reaper prompt");
  ram[0x08b82a24]=31; ram[0x095d123c]=0x08b82a30u+8u*31u;
  ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 14. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 gulg gunner prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 gulg wraith prompt");
  ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Potion \u2014 Restores HP and EX Gauge to 100%. Engage / Cancel","s13 gulg potion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 gulg ??? prompt");
  // Main Scenario 013 Chapter 2's first board shares its fingerprint with Scenario 012's West
  // Melmond Gateway: the piece models tell them apart (enemy03 on 1, enemy00 on 22, enemy01
  // on 24). Without them the same disc set falls through to West Melmond's table.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {1,2,11,12,20,21,22,23,24,25,26,31,34,35,41,45,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
  ram[0x095cd570+0x40*26]=0x40C00000u; ram[0x095cd570+0x40*26+8]=0xC0800000u;   // Stigma 26 at (6,-4)
  { const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,1,"enemy03"); model(1,3,22,"enemy00"); model(2,3,24,"enemy01");
    for (int i=3;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=21; for(int q=0;q<41;q++) a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","s13 ch2 first board entry");
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u;
    ram[0x095cd410]=0x08b82a30u+8u*22u; ram[0x095cd0c0]=0x19; a->on_frame();
    CHECK(said.back()=="Ephemeral Summoner \u2014 Lv 5. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 summoner prompt");
    ram[0x095cd0c0]=6;
    ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 5. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 wraith prompt");
    ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 9. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 9. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 youth prompt");
    // Without the models the same board is Chapter 4's West Melmond Gateway.
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*22u;
    ram[0x08b83714+0x68]=21; for(int q=0;q<41;q++) a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: disc 20, empty. Right: Imitation Despot on disc 22. Up: disc 11, empty. Down: disc 31, empty.","s13 ch2 falls through to West Melmond"); }
  // Chapter 2's North Melmond Gateway (17 discs, entry 63 at (-6,12), Stigma 3 at (-6,-12))
  // and Gateway to Decay (17 discs, entry 20 at (-18,-4), no Stigma; ??? finish on 46).
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {3,13,22,23,30,31,33,34,35,41,43,45,51,52,53,54,63}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*63]=0xC0C00000u; ram[0x095cd570+0x40*63+8]=0x41400000u;   // entry 63 at (-6,12)
  ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;     // Stigma 3 at (-6,-12)
  ram[0x08b82a24]=63; ram[0x095d123c]=0x08b82a30u+8u*63u; ram[0x095cd410]=0x08b82a30u+8u*63u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 63, the entry disc. Left: nothing. Right: nothing. Up: disc 53, empty. Down: nothing.","s13 ch2 north melmond entry");
  ram[0x08b82a24]=23; ram[0x095d123c]=0x08b82a30u+8u*23u;
  ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="False Hero \u2014 Lv 9. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 nm false hero prompt");
  ram[0x095cd410]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 5. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 nm harlequin prompt");
  ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Fleeting Flash \u2014 Lv 9. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 nm flash prompt");
  ram[0x095cd410]=0x08b82a30u+8u*52u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 9. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 nm thief prompt");
  ram[0x095cd410]=0x08b82a30u+8u*35u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch2 nm chest prompt");
  // Gateway to Decay
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {11,14,20,21,22,23,24,25,26,33,34,41,42,44,45,46,51}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
  ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","s13 ch2 gateway to decay entry");
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u;
  ram[0x095cd410]=0x08b82a30u+8u*14u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 18. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 decay champion prompt");
  ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 decay gunner 18 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 13. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 decay gunner 13 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*45u; a->on_frame(); CHECK(said.back()=="Imaginary Soldier \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 decay soldier prompt");
  ram[0x095cd410]=0x08b82a30u+8u*46u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch2 decay ??? prompt");
  // Chapter 2's Omen of Destruction (18 discs, entry 30 at (-18,0), Stigma 44 at (-2,4)).
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {4,12,13,14,21,22,23,30,31,32,33,41,43,44,52,53,54,62}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*30]=0xC1900000u; ram[0x095cd570+0x40*30+8]=0;   // entry 30 at (-18,0)
  ram[0x095cd570+0x40*44]=0xC0000000u; ram[0x095cd570+0x40*44+8]=0x40800000u;   // Stigma 44 at (-2,4)
  ram[0x08b82a24]=30; ram[0x095d123c]=0x08b82a30u+8u*30u; ram[0x095cd410]=0x08b82a30u+8u*30u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 ch2 omen entry");
  ram[0x08b82a24]=32; ram[0x095d123c]=0x08b82a30u+8u*32u;
  ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 13. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch2 omen thief prompt");
  ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="False Stalwart \u2014 Lv 13. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch2 omen stalwart prompt");
  ram[0x095cd410]=0x08b82a30u+8u*14u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 24. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch2 omen harlequin prompt");
  ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 18. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch2 omen girl prompt");
  ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch2 omen stigma prompt");
  ram[0x095cd410]=0x08b82a30u+8u*4u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch2 omen chest prompt");
  // Chapter 2's Seasonless Gateway (19 discs, entry 31 at (-14,0), no Stigma; ??? on 55).
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {10,20,23,24,25,30,31,32,33,34,35,40,43,44,50,53,54,55,60}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*31]=0xC1600000u; ram[0x095cd570+0x40*31+8]=0;   // entry 31 at (-14,0)
  ram[0x08b82a24]=31; ram[0x095d123c]=0x08b82a30u+8u*31u; ram[0x095cd410]=0x08b82a30u+8u*31u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 31, the entry disc. Left: disc 30, empty. Right: disc 32, empty. Up: nothing. Down: nothing.","s13 ch2 seasonless entry");
  ram[0x095cd410]=0x08b82a30u+8u*10u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 seasonless wraith prompt");
  ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 13. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 seasonless youth prompt");
  ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="False Stalwart \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 seasonless stalwart prompt");
  ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 13. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 seasonless youth 43 prompt");
  ram[0x095cd410]=0x08b82a30u+8u*50u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch2 seasonless girl prompt");
  ram[0x095cd410]=0x08b82a30u+8u*55u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch2 seasonless ??? prompt");
  ram[0x095cd410]=0x08b82a30u+8u*60u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch2 seasonless chest prompt");
  // Chapter 3's first board (15 discs, entry 22 at (-10,-4), Stigma 42 at (-10,4)).
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,1,2,3,11,20,21,22,23,24,31,33,42,43,53}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;   // entry 22 at (-10,-4)
  ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // Stigma 42 at (-10,4)
  ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 22, the entry disc. Left: disc 21, empty. Right: disc 23, empty. Up: nothing. Down: nothing.","s13 ch3 first board entry");
  ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u;
  ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 7. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 girl prompt");
  ram[0x095cd410]=0x08b82a30u+8u*31u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 harlequin prompt");
  ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 4. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 youth prompt");
  ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 4. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 pirate prompt");
  ram[0x095cd410]=0x08b82a30u+8u*42u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch3 stigma prompt");
  ram[0x095cd410]=0x08b82a30u+8u*0u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch3 chest prompt");
  // Chapter 3's Frozen Continent (19 discs, entry 21 at (-14,-4), Stigma 3 at (-6,-12));
  // 012's Frozen Continent shares the disc set and entry but has no Stigma, so the models
  // and the Stigma's presence pick the 013 def.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,2,3,10,11,12,20,21,22,23,24,25,30,31,32,33,41,42,52}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // entry 21 at (-14,-4)
  ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;     // Stigma 3 at (-6,-12)
  { const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,2,"enemy02"); model(1,3,12,"enemy01"); model(2,3,24,"enemy04");
    for (int i=3;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: disc 20, empty. Right: disc 22, empty. Up: disc 11, empty. Down: disc 31, empty.","s13 ch3 frozen entry");
    ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 frozen pirate prompt");
    ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 4. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 frozen girl prompt");
    ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 7. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 frozen harlequin prompt");
    ram[0x095cd410]=0x08b82a30u+8u*42u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 7. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 frozen dragoon prompt");
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch3 frozen stigma prompt");
    ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch3 frozen chest prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame(); }
  }
  // Chapter 3's Solitude and Treachery (19 discs, entry 21 at (-14,-4), Stigma 20 at
  // (-18,-4)); 012's Chapter 7 board shares the disc set and Stigma, so the models pick
  // the 013 def and the 013 prompt lines.
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {3,4,5,6,12,13,15,20,21,22,23,25,32,33,35,43,44,45,46}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // entry 21 at (-14,-4)
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // Stigma 20 at (-18,-4)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,3,"enemy01"); model(1,3,5,"enemy00"); model(2,3,12,"enemy02"); model(3,3,32,"enemy05"); model(4,3,43,"enemy04");
    model(5,6,6,"tbox01"); model(6,7,20,"step");
    for (int i=7;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 21, the entry disc. Left: Stigma of Chaos on disc 20. Right: disc 22, empty. Up: nothing. Down: nothing.","s13 ch3 solitude entry");
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Imitation Liegeman \u2014 Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 solitude liegeman prompt");
    ram[0x095cd410]=0x08b82a30u+8u*5u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 solitude champion prompt");
    ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 solitude knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="False Stalwart \u2014 Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 solitude stalwart prompt");
    ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Fallacious Wanderer \u2014 Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 solitude wanderer prompt");
    ram[0x095cd410]=0x08b82a30u+8u*20u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch3 solitude stigma prompt");
    ram[0x095cd410]=0x08b82a30u+8u*6u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch3 solitude chest prompt");
    // models cleared: the same board falls through to 012's Solitude and Treachery table.
    for (int i=0;i<7;i++) { uint32_t d=DF+0xf0*i; for (int b=0;b<4;b++) ram.erase(d+b); }
    ram[0x08b83714+0x68]=2; a->on_frame();   // leave, so the next entry re-identifies
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u;
    ram[0x08b83714+0x68]=20; a->on_frame();
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Ephemeral Vision \u2014 Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 solitude falls to 012 table");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 3's Gateway of Melting Snows (entry 20 at (-18,-4), no Stigma: the ??? finish
  // is on 35; discs 24 and 25 are late bridge discs).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,4,10,11,12,13,15,20,21,22,23,32,33,35,40,42,44}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,11,"enemy00"); model(1,3,12,"enemy01"); model(2,3,13,"enemy04"); model(3,13,35,"step"); model(4,6,2,"tbox01");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: disc 10, empty. Down: nothing.","s13 ch3 melting entry with late discs absent");
    ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Delusory Warlock \u2014 Lv 9. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 melting warlock prompt");
    ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 melting girl prompt");
    ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 9. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 melting harlequin prompt");
    ram[0x095cd410]=0x08b82a30u+8u*35u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch3 melting finish prompt");
    ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch3 melting chest prompt");
    // the bridge opens: 24 and 25 exist and 25 is the way to the finish on 35.
    ram[0x08b82a30+8*24]=1; ram[0x08b82a30+8*25]=1;
    ram[0x08b82a24]=25; ram[0x095d123c]=0x08b82a30u+8u*25u; ram[0x095cd410]=0x08b82a30u+8u*25u;
    a->on_frame(); CHECK(said.back()=="On disc 25. Left: disc 24, empty. Right: nothing. Up: disc 15, empty. Down: ??? on disc 35.","s13 ch3 melting bridge to the finish");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 3's Ryukahn Gateway (entry 42 at (-10,4), Stigma 2 at (-10,-12), discs 11 and
  // 20 late: disc 10 has no other neighbour in the set).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,10,12,13,14,15,16,21,23,30,31,32,33,34,35,36,40,42,44,50}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*42]=0xC1200000u; ram[0x095cd570+0x40*42+8]=0x40800000u;   // entry 42 at (-10,4)
    ram[0x095cd570+0x40*2]=0xC1200000u; ram[0x095cd570+0x40*2+8]=0xC1400000u;     // Stigma 2 at (-10,-12)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,2,"step"); model(1,3,14,"enemy07"); model(2,3,21,"enemy06"); model(3,3,30,"enemy02"); model(4,3,34,"enemy08");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=42; ram[0x095d123c]=0x08b82a30u+8u*42u; ram[0x095cd410]=0x08b82a30u+8u*42u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch3 ryukahn entry");
    ram[0x095cd410]=0x08b82a30u+8u*14u; a->on_frame(); CHECK(said.back()=="Imaginary Brawler \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 ryukahn brawler prompt");
    ram[0x095cd410]=0x08b82a30u+8u*21u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 ryukahn gunner prompt");
    ram[0x095cd410]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 22. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 ryukahn wraith prompt");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 ryukahn pirate prompt");
    ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch3 ryukahn stigma prompt");
    ram[0x08b82a24]=12; ram[0x095d123c]=0x08b82a30u+8u*12u; ram[0x095cd410]=0x08b82a30u+8u*12u;
    a->on_frame(); CHECK(said.back()=="On disc 12. Left: nothing. Right: disc 13, empty. Up: Stigma of Chaos on disc 2. Down: nothing.","s13 ch3 ryukahn disc 11 absent");
    ram[0x08b82a30+8*11]=1;
    ram[0x08b82a24]=13; ram[0x095d123c]=0x08b82a30u+8u*13u; ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame();
    ram[0x08b82a24]=12; ram[0x095d123c]=0x08b82a30u+8u*12u; ram[0x095cd410]=0x08b82a30u+8u*12u;
    a->on_frame(); CHECK(said.back()=="On disc 12. Left: disc 11, empty. Right: disc 13, empty. Up: Stigma of Chaos on disc 2. Down: nothing.","s13 ch3 ryukahn late disc 11 on");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 3's Gateway of True Intent (entry 53 at (-6,8), Stigma 3 at (-6,-12)).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {3,11,13,21,22,23,24,25,30,33,43,44,51,52,53,55}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry 53 at (-6,8)
    ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;     // Stigma 3 at (-6,-12)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,3,"step"); model(1,3,11,"enemy03"); model(2,3,13,"enemy02"); model(3,3,24,"enemy01"); model(4,3,51,"enemy08");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 53, the entry disc. Left: disc 52, empty. Right: nothing. Up: disc 43, empty. Down: nothing.","s13 ch3 true intent entry");
    ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 18. Battle stage: Phantom Train. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 true intent gunner prompt");
    ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 13. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 true intent harlequin prompt");
    ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 18. Battle stage: Phantom Train. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 true intent youth prompt");
    ram[0x095cd410]=0x08b82a30u+8u*51u; a->on_frame(); CHECK(said.back()=="Capricious Reaper \u2014 Lv 13. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch3 true intent reaper prompt");
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch3 true intent stigma prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 3's Crescent Lake Gateway (entry 20 at (-18,-4), no Stigma: ??? on 55).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,12,16,20,22,23,25,30,31,32,33,34,35,36,45,52,55}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,3,12,"enemy01"); model(1,3,23,"enemy10"); model(2,3,25,"enemy02"); model(3,3,45,"enemy09"); model(4,13,55,"step");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 30, empty.","s13 ch3 crescent entry");
    ram[0x095cd410]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Transient Witch \u2014 Lv 18. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 crescent witch prompt");
    ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 13. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 crescent harlequin prompt");
    ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 13. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 crescent dragoon prompt");
    ram[0x095cd410]=0x08b82a30u+8u*45u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch3 crescent girl prompt");
    ram[0x095cd410]=0x08b82a30u+8u*55u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch3 crescent finish prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's first board (the chapter opens on it; entry 4 at (-2,-12), Stigma 1).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,4,10,11,13,14,15,16,20,24,30,31,32,33,34,42,44,45}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*4]=0xC0000000u; ram[0x095cd570+0x40*4+8]=0xC1400000u;     // entry 4 at (-2,-12)
    ram[0x095cd570+0x40*1]=0xC1600000u; ram[0x095cd570+0x40*1+8]=0xC1400000u;     // Stigma 1 at (-14,-12)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,1,"step"); model(1,3,11,"enemy03"); model(2,3,15,"enemy00"); model(3,3,34,"enemy06"); model(4,3,44,"enemy04");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=4; ram[0x095d123c]=0x08b82a30u+8u*4u; ram[0x095cd410]=0x08b82a30u+8u*4u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 4, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 14, empty.","s13 ch4 first board entry");
    ram[0x095cd410]=0x08b82a30u+8u*15u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 3. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 first knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 8. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 first thief prompt");
    ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Transient Gunner \u2014 Lv 3. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 first gunner prompt");
    ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.back()=="Fleeting Flash \u2014 Lv 8. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 first flash prompt");
    ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch4 first stigma prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's Gateway to the Shore (entry 22 at (-10,-4), Stigma 1 at (-14,-12)).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,10,11,14,20,22,23,30,31,32,33,34,36,41,42,43,51}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;   // entry 22 at (-10,-4)
    ram[0x095cd570+0x40*1]=0xC1600000u; ram[0x095cd570+0x40*1+8]=0xC1400000u;     // Stigma 1 at (-14,-12)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,1,"step"); model(1,3,11,"enemy03"); model(2,3,20,"enemy01"); model(3,3,34,"enemy02"); model(4,3,41,"enemy00");
    for (int i=5;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82a30u+8u*22u; ram[0x095cd410]=0x08b82a30u+8u*22u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 22, the entry disc. Left: nothing. Right: disc 23, empty. Up: nothing. Down: disc 32, empty.","s13 ch4 shore entry");
    ram[0x095cd410]=0x08b82a30u+8u*20u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 8. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 shore knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Imaginary Soldier \u2014 Lv 8. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 shore soldier prompt");
    ram[0x095cd410]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Phantasmal Girl \u2014 Lv 8. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 shore girl prompt");
    ram[0x095cd410]=0x08b82a30u+8u*11u; a->on_frame(); CHECK(said.back()=="Counterfeit Youth \u2014 Lv 8. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 shore youth prompt");
    ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch4 shore stigma prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's End of Isolation Gateway (entry 12 at (-10,-8), Stigma 53 at (-6,8)).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,3,4,10,12,20,21,22,23,24,30,33,34,40,42,43,44,50,53}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*12]=0xC1200000u; ram[0x095cd570+0x40*12+8]=0xC1000000u;   // entry 12 at (-10,-8)
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;     // Stigma 53 at (-6,8)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,53,"step"); model(1,3,3,"enemy03"); model(2,3,10,"enemy02"); model(3,3,30,"enemy00"); model(4,3,42,"enemy05"); model(5,6,4,"tbox01");
    for (int i=6;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=12; ram[0x095d123c]=0x08b82a30u+8u*12u; ram[0x095cd410]=0x08b82a30u+8u*12u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 12, the entry disc. Left: nothing. Right: nothing. Up: disc 2, empty. Down: disc 22, empty.","s13 ch4 end of isolation entry");
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Ephemeral Phantom \u2014 Lv 19. Battle stage: The Rift. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 end of isolation phantom prompt");
    ram[0x095cd410]=0x08b82a30u+8u*10u; a->on_frame(); CHECK(said.back()=="Phantasmal Harlequin \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 end of isolation harlequin prompt");
    ram[0x095cd410]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 end of isolation champion prompt");
    ram[0x095cd410]=0x08b82a30u+8u*42u; a->on_frame(); CHECK(said.back()=="False Stalwart \u2014 Lv 8. Battle stage: The Rift. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 end of isolation stalwart prompt");
    ram[0x095cd410]=0x08b82a30u+8u*4u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch4 end of isolation chest prompt");
    ram[0x095cd410]=0x08b82a30u+8u*53u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch4 end of isolation stigma prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's Gateway of Fools and Hope (entry 20 at (-18,-4), no Stigma: ??? on 15).
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,2,4,12,14,15,20,21,22,24,31,32,33,34,43}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,4,15,"step"); model(1,3,2,"enemy02"); model(2,3,32,"enemy05"); model(3,3,34,"enemy03"); model(4,3,43,"enemy06"); model(5,6,1,"tbox02");
    for (int i=6;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","s13 ch4 fools and hope entry");
    ram[0x095cd410]=0x08b82a30u+8u*2u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 21. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 fools wraith prompt");
    ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 8. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 fools knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 8. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 fools dragoon prompt");
    ram[0x095cd410]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Ephemeral Summoner \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 fools summoner prompt");
    ram[0x095cd410]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch4 fools chest prompt");
    ram[0x095cd410]=0x08b82a30u+8u*15u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch4 fools finish prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's Sunken Lake Gateway (entry 20 at (-18,-4), Stigma 26 at (6,-4)); same disc
  // fingerprint as 012's Sunken Lake, so the piece models pick the 013 def and clearing them
  // falls through to 012's table.
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,3,12,13,20,21,22,23,24,25,26,32,34,42,44}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    ram[0x095cd570+0x40*26]=0x40C00000u; ram[0x095cd570+0x40*26+8]=0xC0800000u;     // Stigma 26 at (6,-4)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,7,26,"step"); model(1,3,3,"enemy03"); model(2,3,23,"enemy00"); model(3,3,24,"enemy05"); model(4,3,32,"enemy04"); model(5,3,34,"enemy01"); model(6,6,44,"tbox01");
    for (int i=7;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","s13 ch4 sunken entry");
    ram[0x095cd410]=0x08b82a30u+8u*3u; a->on_frame(); CHECK(said.back()=="Delusory Warlock \u2014 Lv 11. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 sunken warlock prompt");
    ram[0x095cd410]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="Delusory Dragoon \u2014 Lv 18. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 sunken dragoon prompt");
    ram[0x095cd410]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Imaginary Soldier \u2014 Lv 11. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 sunken soldier prompt");
    ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Imaginary Champion \u2014 Lv 18. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 sunken champion prompt");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Capricious Reaper \u2014 Lv 23. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch4 sunken reaper prompt");
    ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch4 sunken chest prompt");
    ram[0x095cd410]=0x08b82a30u+8u*26u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch4 sunken stigma prompt");
    // Models cleared: the signature no longer holds and, on the next visit, 012's Sunken
    // Lake table takes over for whatever is still live.
    for (int i=0;i<7;i++) { uint32_t d=DF+0xf0*i; for (int b=0;b<4;b++) ram.erase(d+b); }
    ram[0x08b83714+0x68]=2; a->on_frame();   // leave, so the next entry re-identifies
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u;
    ram[0x08b83714+0x68]=20; a->on_frame();
    ram[0x095cd410]=0x08b82a30u+8u*32u; a->on_frame(); CHECK(said.back()=="Imitation Despot \u2014 Lv 7. KP chance: Win battle. Engage / Cancel","s13 ch4 sunken falls through to 012");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 4's Gulg Gateway (entry 11 at (-14,-8), no Stigma: ??? on 25); the same disc set
  // and entry disc as Chapter 2's Gulg Gateway, so the piece models pick the 013 def.
  {
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,11,12,13,20,21,23,25,30,31,32,33,34,35,41,43,51}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*11]=0xC1600000u; ram[0x095cd570+0x40*11+8]=0xC1000000u;   // entry 11 at (-14,-8)
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    model(0,13,25,"step"); model(1,3,13,"enemy00"); model(2,3,20,"enemy05"); model(3,3,31,"enemy04"); model(4,3,33,"enemy01"); model(5,6,51,"tbox02");
    for (int i=6;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=11; ram[0x095d123c]=0x08b82a30u+8u*11u; ram[0x095cd410]=0x08b82a30u+8u*11u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6;
    ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 11, the entry disc. Left: nothing. Right: disc 12, empty. Up: nothing. Down: disc 21, empty.","s13 ch4 gulg entry");
    ram[0x095cd410]=0x08b82a30u+8u*31u; a->on_frame(); CHECK(said.back()=="Imitation Liegeman \u2014 Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 gulg liegeman prompt");
    ram[0x095cd410]=0x08b82a30u+8u*20u; a->on_frame(); CHECK(said.back()=="Delusory Warlock \u2014 Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 gulg warlock prompt");
    ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="Idle Sky Pirate \u2014 Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 gulg pirate prompt");
    ram[0x095cd410]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Delusory Knight \u2014 Lv 11. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch4 gulg knight prompt");
    ram[0x095cd410]=0x08b82a30u+8u*51u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch4 gulg chest prompt");
    ram[0x095cd410]=0x08b82a30u+8u*25u; a->on_frame(); CHECK(said.back()=="??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch4 gulg finish prompt");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Main Scenario 013 Chapter 5 boards (live 2026-12-28; t_b35f3a95). Each shares a disc
  // fingerprint with an existing def, so each is identified by piece models.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,"s13 ch5 entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    // (1) Chapter 5's first board: same fingerprint as Chapter 4's first board.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,4,10,11,13,14,15,16,20,24,30,31,32,33,34,42,44,45}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*4]=0xC0000000u; ram[0x095cd570+0x40*4+8]=0xC1400000u;     // entry 4 at (-2,-12)
    ram[0x095cd570+0x40*1]=0xC1600000u; ram[0x095cd570+0x40*1+8]=0xC1400000u;     // Stigma 1 at (-14,-12)
    model(7,6,45,"tbox01"); model(0,7,1,"step"); model(1,3,10,"enemy05"); model(2,3,11,"enemy03");
    model(3,3,15,"enemy00"); model(4,3,44,"enemy04"); model(5,9,42,"asist"); model(6,11,14,"gimick_02");
    clear(8);
    enter(4,"On disc 4, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 14, empty.");
    prompt(10,"Counterfeit Youth \u2014 Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 first youth");
    prompt(11,"Ephemeral Phantom \u2014 Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 first phantom");
    prompt(15,"Ephemeral Vision \u2014 Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 first vision lv4");
    prompt(44,"Ephemeral Vision \u2014 Lv 9. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 first vision lv9");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 first chest");
    prompt(1,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 first stigma");
    // (2) Chapter 5's Gateway to the Shore: same fingerprint as Chapter 4's Shore board.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,10,11,14,20,22,23,30,31,32,33,34,36,41,42,43,51}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;   // entry 22 at (-10,-4)
    ram[0x095cd570+0x40*1]=0xC1600000u; ram[0x095cd570+0x40*1+8]=0xC1400000u;
    model(0,7,1,"step"); model(1,3,11,"enemy03"); model(2,12,11,"swicth00"); model(3,3,20,"enemy01");
    model(4,3,34,"enemy02"); model(5,3,41,"enemy00"); model(6,11,31,"gimick_02"); model(7,9,42,"asist");
    clear(8);
    enter(22,"On disc 22, the entry disc. Left: nothing. Right: disc 23, empty. Up: nothing. Down: disc 32, empty.");
    prompt(11,"Counterfeit Youth \u2014 Lv 9. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 shore youth");
    prompt(20,"Ephemeral Vision \u2014 Lv 4. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 shore vision lv4");
    prompt(34,"Imaginary Soldier \u2014 Lv 4. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 shore soldier");
    prompt(41,"Ephemeral Vision \u2014 Lv 9. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 shore vision lv9");
    prompt(1,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 shore stigma");
    // (3) Chapter 5's Sage's Path Gateway: same fingerprint as 012's Sage's Path.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,3,5,6,7,12,13,14,16,20,21,22,23,24,25,26,32,33,34,35,42,44}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    model(0,4,7,"step"); model(1,3,3,"enemy02"); model(2,3,12,"enemy01"); model(3,3,14,"enemy03");
    model(4,3,25,"enemy04"); model(5,3,32,"enemy00"); model(6,12,26,"switch00"); model(7,6,42,"tbox01");
    model(8,9,35,"asist");
    clear(9);
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.");
    prompt(3,"Ephemeral Phantom \u2014 Lv 9. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 sage phantom");
    prompt(12,"Fleeting Flash \u2014 Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 sage flash");
    prompt(14,"Capricious Thief \u2014 Lv 4. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 sage thief lv4");
    prompt(25,"Ephemeral Vision \u2014 Lv 9. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 sage vision");
    prompt(32,"Capricious Thief \u2014 Lv 9. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 sage thief lv9");
    prompt(7,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch5 sage finish");
    prompt(42,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 sage chest");
    // (4) Chapter 5's Legendary Lake Gateway: same fingerprint as 012's Legendary Lake.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,2,3,4,5,10,12,13,14,20,21,22,23,24,30,32,34}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*32]=0xC1200000u; ram[0x095cd570+0x40*32+8]=0x00000000u;   // entry 32 at (-10,0)
    ram[0x095cd570+0x40*34]=0xC0000000u; ram[0x095cd570+0x40*34+8]=0x00000000u;   // Stigma 34 at (-2,0)
    model(0,7,34,"step"); model(1,3,2,"enemy03"); model(2,3,4,"enemy02"); model(3,3,10,"enemy04");
    model(4,3,13,"enemy01"); model(5,3,24,"enemy00"); model(6,6,5,"tbox02"); model(7,11,3,"gimick_03");
    model(8,11,22,"gimick_01");
    clear(9);
    enter(32,"On disc 32, the entry disc. Left: nothing. Right: nothing. Up: disc 22, empty. Down: nothing.");
    prompt(2,"Ephemeral Summoner \u2014 Lv 16. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 lake summoner lv16");
    prompt(4,"Delusory Dragoon \u2014 Lv 16. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 lake dragoon");
    prompt(10,"Ephemeral Phantom \u2014 Lv 16. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 lake phantom");
    prompt(13,"Ephemeral Summoner \u2014 Lv 10. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 lake summoner lv10");
    prompt(24,"Delusory Warlock \u2014 Lv 10. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch5 lake warlock");
    prompt(5,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 lake chest");
    prompt(34,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 lake stigma");
    // (5) Chapter 5's Hidden Darkness Gateway: a third instance of the board Chapter 2's and
    // Chapter 6's Hidden Darkness share; this one is tabled by piece models.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,3,4,10,11,12,13,14,20,21,22,23,24,32,33,34,35,36}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*23]=0xC0C00000u; ram[0x095cd570+0x40*23+8]=0xC0800000u;   // entry 23 at (-6,-4)
    ram[0x095cd570+0x40*14]=0xC0000000u; ram[0x095cd570+0x40*14+8]=0xC1000000u;   // Stigma 14 at (-2,-8)
    model(0,7,14,"step"); model(1,3,3,"enemy03"); model(2,3,10,"enemy01"); model(3,3,21,"enemy00");
    model(4,3,35,"enemy05"); model(5,6,0,"tbox02"); model(6,6,36,"tbox01"); model(7,9,11,"asist");
    model(8,11,13,"gimick_01");
    clear(9);
    enter(23,"On disc 23, the entry disc. Left: disc 22, empty. Right: disc 24, empty. Up: disc 13, empty. Down: disc 33, empty.");
    prompt(3,"Imaginary Brawler \u2014 Lv 16. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 hidden brawler");
    prompt(10,"Fallacious Tree \u2014 Lv 25. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 hidden tree");
    prompt(21,"Delusory Knight \u2014 Lv 16. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 hidden knight");
    prompt(35,"Counterfeit Wraith \u2014 Lv 10. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 hidden wraith");
    prompt(0,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 hidden chest");
    prompt(14,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 hidden stigma");
    // Models cleared: the signature no longer holds, so Hidden Darkness falls back to generic
    // and the other four boards fall through to their colliding defs.
    for (int i=0;i<9;i++) { uint32_t d=DF+0xf0*i; for (int b=0;b<4;b++) ram.erase(d+b); }
    clear(0);
    leave();
    ram[0x08b82a24]=23; ram[0x095d123c]=0x08b82a30u+8u*23u; ram[0x095cd410]=0x08b82a30u+8u*23u;
    ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back().rfind("On disc 23, the entry disc.",0)==0, "s13 ch5 hidden falls back to generic");
    leave();
  }
  // Chapter 5's Encounters and Treason: Chapter 2's board shape plus a Stigma on 31; the
  // piece models pick this 013 def.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,11,12,13,14,15,20,21,25,30,31,33,34,35,36,37,40,43,50,51,52,53,63,64}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry 53 at (-6,8)
    ram[0x095cd570+0x40*31]=0xC1600000u; ram[0x095cd570+0x40*31+8]=0x00000000u;   // Stigma 31 at (-14,0)
    model(0,7,31,"step"); model(1,3,34,"enemy00"); model(2,3,13,"enemy07"); model(3,3,36,"enemy03");
    model(4,3,51,"enemy01"); model(5,6,50,"tbox01"); model(6,9,20,"asist"); model(7,11,33,"gimick_04");
    for (int i=8;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back()=="On disc 53, the entry disc. Left: disc 52, empty. Right: nothing. Up: disc 43, empty. Down: disc 63, empty.","s13 ch5 enc entry");
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Ephemeral Phantom \u2014 Lv 10. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 enc phantom");
    ram[0x095cd410]=0x08b82a30u+8u*13u; a->on_frame(); CHECK(said.back()=="Capricious Thief \u2014 Lv 19. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 enc thief");
    ram[0x095cd410]=0x08b82a30u+8u*36u; a->on_frame(); CHECK(said.back()=="Ephemeral Summoner \u2014 Lv 10. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 enc summoner");
    ram[0x095cd410]=0x08b82a30u+8u*51u; a->on_frame(); CHECK(said.back()=="Counterfeit Wraith \u2014 Lv 26. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 enc wraith");
    ram[0x095cd410]=0x08b82a30u+8u*50u; a->on_frame(); CHECK(said.back()=="Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 enc chest");
    ram[0x095cd410]=0x08b82a30u+8u*31u; a->on_frame(); CHECK(said.back()=="Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 enc stigma");
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Chapter 5's Crescent Lake Gateway (012's kLakeDef set plus disc 62, which the 012
  // fingerprint does not scan; the piece models pick this 013 def) and Gulg Gateway
  // (Chapter 4's Gulg shape: the emblem on 33 and the ??? on 25 pick this one).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,"s13 ch5 entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    // Crescent Lake
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,12,16,20,22,23,25,26,30,31,32,33,34,35,36,42,45,52,55,62}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    ram[0x095cd570+0x40*55]=0x40000000u; ram[0x095cd570+0x40*55+8]=0x41000000u;   // Stigma 55 at (2,8)
    model(0,7,55,"step"); model(1,3,12,"enemy01"); model(2,3,16,"enemy05"); model(3,3,23,"enemy10");
    model(4,3,25,"enemy02"); model(5,3,52,"enemy07"); model(6,6,2,"tbox01"); model(7,11,22,"gimick_03");
    model(8,11,26,"gimick_05"); model(9,11,34,"gimick_02");
    clear(10);
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 30, empty.");
    prompt(12,"Capricious Thief \u2014 Lv 16. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 cres thief16 crystal");
    prompt(16,"Capricious Thief \u2014 Lv 16. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 cres thief16 pand");
    prompt(23,"Idle Sky Pirate \u2014 Lv 16. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 cres pirate");
    prompt(25,"Ephemeral Summoner \u2014 Lv 10. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 cres summoner");
    prompt(52,"Capricious Thief \u2014 Lv 10. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 cres thief10");
    prompt(2,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 cres chest");
    prompt(55,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch5 cres stigma");
    // Gulg
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,11,12,13,20,21,23,25,30,31,32,33,34,35,41,43,51}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*11]=0xC1600000u; ram[0x095cd570+0x40*11+8]=0xC1000000u;   // entry 11 at (-14,-8)
    model(0,13,25,"step"); model(1,3,3,"enemy02"); model(2,3,13,"enemy00"); model(3,3,30,"enemy07");
    model(4,3,34,"enemy08"); model(5,3,35,"pt1"); model(6,6,4,"tbox01"); model(7,11,33,"gimick_04");
    clear(8);
    enter(11,"On disc 11, the entry disc. Left: nothing. Right: disc 12, empty. Up: nothing. Down: disc 21, empty.");
    prompt(3,"False Stalwart \u2014 Lv 19. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 gulg stalwart19");
    prompt(13,"Imaginary Brawler \u2014 Lv 10. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 gulg brawler");
    prompt(30,"False Stalwart \u2014 Lv 10. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 gulg stalwart10");
    prompt(34,"Imitation Liegeman \u2014 Lv 10. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 gulg liegeman");
    prompt(35,"Ephemeral Vision \u2014 Lv 19. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch5 gulg vision19");
    prompt(4,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch5 gulg chest");
    prompt(25,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch5 gulg finish");
    clear(0);
    leave();
  }
  // Main Scenario 013 Chapter 6 (live 2026-12-28): the chapter's first board, Legendary
  // Lake Gateway (012's kLegendaryDef shape), Hidden Darkness Gateway (Chapter 5's Hidden
  // Darkness shape) and Encounters and Treason (012's kEncountersDef shape), each of the
  // three gateways identified by piece models and listed before its twin.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,"s13 ch6 entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    // Chapter 6 first board: entry 12 at (-10,-8), Stigma 53 at (-6,8); disc 42 at (-10,4)
    // turns off and disc 40 at (-18,4) turns on partway through (both late).
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,3,4,10,12,20,21,22,23,24,30,33,34,42,43,44,50,53}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*12]=0xC1200000u; ram[0x095cd570+0x40*12+8]=0xC1000000u;   // entry 12 at (-10,-8)
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // Stigma 53 at (-6,8)
    model(0,7,53,"step"); model(1,3,3,"enemy03"); model(2,6,4,"tbox01"); model(3,3,23,"enemy01");
    model(4,3,30,"enemy00"); model(5,9,33,"asist"); model(6,11,22,"gimick_03");
    model(7,3,43,"enemy04"); model(8,6,50,"tbox02");
    clear(9);
    enter(12,"On disc 12, the entry disc. Left: nothing. Right: nothing. Up: disc 2, empty. Down: disc 22, empty.");
    prompt(3,"Imitation Liegeman \u2014 Lv 12. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 b1 liegeman12");
    prompt(23,"False Hero \u2014 Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 b1 hero7");
    prompt(30,"Imitation Liegeman \u2014 Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 b1 liegeman7");
    prompt(43,"Fleeting Flash \u2014 Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 b1 flash7");
    prompt(4,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 b1 chest");
    prompt(53,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch6 b1 stigma");
    // The disc swap: 42 off, 40 on; the board identifies in both states and 43's left edge
    // reads nothing while 42 is off.
    ram[0x08b82a30+8*42]=0; ram[0x08b82a30+8*40]=1; ram[0x095cd570+0x40*40]=0xC1100000u; ram[0x095cd570+0x40*40+8]=0x40800000u;
    arrive(43,"On disc 43. Fleeting Flash here. Left: nothing. Right: disc 44, empty. Up: disc 33, empty. Down: Stigma of Chaos on disc 53.","s13 ch6 b1 disc 40 on, 42 off");
    // Legendary Lake Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,2,3,4,5,10,12,13,14,20,21,22,23,24,30,32,34}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*32]=0xC1200000u; ram[0x095cd570+0x40*32+8]=0;                // entry 32 at (-10,0)
    ram[0x095cd570+0x40*34]=0xC0000000u; ram[0x095cd570+0x40*34+8]=0;                // Stigma 34 at (-2,0)
    model(0,4,34,"step"); model(1,3,4,"enemy02"); model(2,6,5,"tbox02"); model(3,3,13,"enemy01");
    model(4,11,14,"gimick_05"); model(5,3,20,"enemy06"); model(6,11,23,"gimick_04"); model(7,3,24,"enemy00");
    clear(8);
    enter(32,"On disc 32, the entry disc. Left: nothing. Right: nothing. Up: disc 22, empty. Down: nothing.");
    prompt(4,"Fallacious Wanderer \u2014 Lv 12. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 lake wanderer");
    prompt(13,"Ephemeral Phantom \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 lake phantom");
    prompt(20,"Ephemeral Summoner \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 lake summoner");
    prompt(24,"Imaginary Soldier \u2014 Lv 7. Battle stage: Crystal World. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 lake soldier");
    prompt(34,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch6 lake finish");
    prompt(5,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 lake chest");
    // Hidden Darkness Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,3,4,10,11,12,13,14,20,21,22,23,24,32,33,34,35,36}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*23]=0xC0C00000u; ram[0x095cd570+0x40*23+8]=0xC0800000u;   // entry 23 at (-6,-4)
    ram[0x095cd570+0x40*14]=0xC0000000u; ram[0x095cd570+0x40*14+8]=0xC1000000u;   // Stigma 14 at (-2,-8)
    model(0,3,3,"enemy03"); model(1,9,11,"asist"); model(2,3,12,"enemy02"); model(3,11,13,"gimick_01");
    model(4,7,14,"step"); model(5,3,21,"enemy00"); model(6,11,22,"gimick_05"); model(7,3,32,"enemy04");
    model(8,11,33,"gimick_02"); model(9,3,35,"enemy05"); model(10,6,36,"tbox01");
    clear(11);
    enter(23,"On disc 23, the entry disc. Left: disc 22, empty. Right: disc 24, empty. Up: disc 13, empty. Down: disc 33, empty.");
    prompt(3,"Idle Sky Pirate \u2014 Lv 12. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 hidden pirate");
    prompt(12,"Transient Witch \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 hidden witch");
    prompt(21,"Imitation Despot \u2014 Lv 12. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 hidden despot");
    prompt(32,"Delusory Dragoon \u2014 Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 hidden dragoon");
    prompt(35,"Imaginary Champion \u2014 Lv 21. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 hidden champion");
    prompt(14,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch6 hidden stigma");
    prompt(36,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 hidden chest");
    // Encounters and Treason
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,11,12,13,14,15,20,21,25,30,31,33,34,35,36,37,40,43,50,51,52,53,63,64}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;   // entry 53 at (-6,8)
    model(0,3,13,"enemy07"); model(1,3,15,"enemy02"); model(2,9,20,"asist"); model(3,12,21,"gimick_05");
    model(4,3,30,"enemy04"); model(5,4,31,"step"); model(6,11,33,"gimick_04"); model(7,3,34,"enemy00");
    model(8,12,40,"gimick_06"); model(9,6,50,"tbox01"); model(10,3,51,"enemy01");
    clear(11);
    enter(53,"On disc 53, the entry disc. Left: disc 52, empty. Right: nothing. Up: disc 43, empty. Down: disc 63, empty.");
    prompt(13,"Fallacious Tree \u2014 Lv 11. Battle stage: World of Darkness. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 enc tree");
    prompt(15,"Phantasmal Girl \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 enc girl18");
    prompt(34,"Phantasmal Girl \u2014 Lv 11. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 enc girl11");
    prompt(51,"Imitation Despot \u2014 Lv 18. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch6 enc despot");
    prompt(31,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch6 enc finish");
    prompt(50,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 enc chest");
    arrive(30,"On disc 30. Enemy manikin here. Left: nothing. Right: ??? on disc 31. Up: disc 20, empty. Down: disc 40, empty.","s13 ch6 enc unmeasured piece on 30 a generic manikin");
    // Models cleared: Encounters falls through to 012's kEncountersDef (its prompt on 34).
    for (int i=0;i<11;i++) { uint32_t d=DF+0xf0*i; for (int b=0;b<4;b++) ram.erase(d+b); }
    clear(0);
    leave();
    ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u;
    ram[0x08b83714+0x68]=20; a->on_frame();
    ram[0x095cd410]=0x08b82a30u+8u*34u; a->on_frame();
    CHECK(said.back()=="Fleeting Flash \u2014 Lv 2. Battle stage: World of Darkness. KP chance: Win battle. Engage / Cancel","s13 ch6 enc falls through to 012 Encounters");
    leave();
  }
  // Main Scenario 013 Chapter 7's Forgotten Trail, Northern Lufenia Gateway and Southern
  // Lufenia Gateway (live 2026-12-29): 19 discs entry 11 with the ??? piece on 16 as the
  // finish; 14 discs entry 21 Stigma 10; 19 discs entry 42 with the ??? piece on 30 as the
  // finish.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    // Forgotten Trail: disc 14 holds enemy05 and gimick03 together; the prompt is the battle.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {3,10,11,12,13,14,15,16,20,22,23,24,31,32,34,40,42,44,52}) ram[0x08b82a30+8*g]=1;
    pos(3,0xC0C00000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u);
    pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u);
    pos(15,0x40000000u,0xC1000000u); pos(16,0x40C00000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u);
    pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(34,0xC0000000u,0); pos(40,0xC1900000u,0x40800000u);
    pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(52,0xC1200000u,0x41000000u);
    model(0,3,14,"enemy05"); model(1,11,14,"gimick_03"); model(2,3,15,"enemy03");
    model(3,13,16,"step"); model(4,3,20,"enemy00"); model(5,11,32,"gimick01");
    model(6,3,40,"enemy01"); model(7,3,42,"enemy06"); model(8,6,52,"tbox01");
    clear(9);
    enter(11,"On disc 11, the entry disc. Left: disc 10, empty. Right: disc 12, empty. Up: nothing. Down: nothing.","s13 ch7 forgotten entry");
    prompt(14,"False Hero \u2014 Lv 13. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 forgotten false hero 13 beats the emblem on the same disc");
    prompt(15,"Transient Lion \u2014 Lv 19. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 forgotten lion19");
    prompt(20,"Fleeting Flash \u2014 Lv 13. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 forgotten flash13");
    prompt(42,"Imitation Despot \u2014 Lv 24. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 forgotten despot24");
    prompt(16,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch7 forgotten finish");
    prompt(52,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch7 forgotten chest");
    arrive(13,"On disc 13. Left: disc 12, empty. Right: False Hero on disc 14. Up: disc 3, empty. Down: disc 23, empty.","s13 ch7 forgotten arrival names the battle on dual disc 14");
    // Northern Lufenia Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,10,12,13,20,21,22,23,31,41,42,51,60,61}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u); pos(21,0xC1600000u,0xC0800000u);
    pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(31,0xC1600000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(42,0xC1200000u,0x40800000u); pos(51,0xC1600000u,0x41000000u);
    pos(60,0xC1900000u,0x41400000u); pos(61,0xC1600000u,0x41400000u);
    model(0,3,2,"enemy04"); model(1,7,10,"step"); model(2,11,12,"gimick_01"); model(3,3,13,"enemy03");
    model(4,3,42,"enemy01"); model(5,11,51,"gimick_02"); model(6,6,60,"tbox01"); model(7,3,61,"enemy02");
    clear(8);
    enter(21,"On disc 21, the entry disc. Left: disc 20, empty. Right: disc 22, empty. Up: nothing. Down: disc 31, empty.","s13 ch7 north lufenia entry");
    prompt(2,"Phantasmal Harlequin \u2014 Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north lufenia harlequin13");
    prompt(13,"Fallacious Wanderer \u2014 Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north lufenia wanderer13");
    prompt(42,"Transient Witch \u2014 Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north lufenia witch19");
    prompt(61,"False Hero \u2014 Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north lufenia hero19");
    prompt(10,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch7 north lufenia stigma");
    prompt(60,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch7 north lufenia chest");
    // Southern Lufenia Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,10,11,12,13,15,20,22,24,30,32,33,34,35,36,42,44}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u);
    pos(22,0xC1200000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(36,0x40C00000u,0); pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    model(0,3,0,"enemy07"); model(1,3,2,"enemy01"); model(2,11,11,"gimick_03"); model(3,11,12,"gimick_01");
    model(4,3,13,"enemy02"); model(5,3,20,"enemy05"); model(6,13,30,"step"); model(7,3,35,"enemy04");
    clear(8);
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch7 south lufenia entry");
    prompt(0,"Transient Gunner \u2014 Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia gunner19");
    prompt(20,"Transient Witch \u2014 Lv 13. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia witch13");
    prompt(2,"Fallacious Wanderer \u2014 Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia wanderer13");
    prompt(35,"Phantasmal Harlequin \u2014 Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia harlequin13");
    prompt(13,"Imitation Liegeman \u2014 Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia liegeman19");
    prompt(30,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch7 south lufenia finish");
    leave();
  }
  // Main Scenario 013 Chapter 7's Northern Mirage Gateway, Eastern Mirage Gateway and The
  // Flowing Spring (live 2026-12-29): 23 discs entry 50 Stigma 6; 21 discs entry 30 with the
  // ??? piece on 64 as the finish; 20 discs entry 20 Stigma 25.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    // Northern Mirage Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,5,6,10,11,12,14,20,21,23,25,31,32,34,41,43,50,51,52,53}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u); pos(6,0x40C00000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u); pos(21,0xC1600000u,0xC0800000u);
    pos(23,0xC0C00000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(31,0xC1600000u,0);
    pos(32,0xC1200000u,0); pos(34,0xC0000000u,0); pos(41,0xC1600000u,0x40800000u);
    pos(43,0xC0C00000u,0x40800000u); pos(50,0xC1900000u,0x41000000u); pos(51,0xC1600000u,0x41000000u);
    pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u);
    model(0,3,5,"enemy00"); model(1,7,6,"step"); model(2,3,12,"enemy03"); model(3,11,14,"gimick_01");
    model(4,3,25,"enemy06"); model(5,3,32,"enemy02"); model(6,6,43,"tbox01"); model(7,11,52,"gimick_02");
    model(8,3,53,"enemy01");
    clear(9);
    enter(50,"On disc 50, the entry disc. Left: nothing. Right: disc 51, empty. Up: nothing. Down: nothing.","s13 ch7 north entry");
    prompt(5,"Ephemeral Summoner \u2014 Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north summoner6");
    prompt(12,"Imitation Liegeman \u2014 Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north liegeman12");
    prompt(32,"Fallacious Tree \u2014 Lv 6. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north tree6");
    prompt(53,"Transient Gunner \u2014 Lv 12. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 north gunner12");
    prompt(6,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch7 north stigma");
    prompt(43,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch7 north chest");
    arrive(25,"On disc 25. Enemy manikin here. Left: nothing. Right: nothing. Up: nothing. Down: nothing.","s13 ch7 north unreached piece on 25 a generic manikin");
    // Eastern Mirage Gateway
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {11,13,15,21,22,23,24,25,26,27,30,31,33,34,35,36,45,53,54,55,64}) ram[0x08b82a30+8*g]=1;
    pos(11,0xC1600000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u);
    pos(27,0x41200000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0); pos(45,0x40000000u,0x40800000u);
    pos(53,0xC0C00000u,0x41000000u); pos(54,0xC0000000u,0x41000000u); pos(55,0x40000000u,0x41000000u);
    pos(64,0xC0000000u,0x41400000u);
    model(0,3,13,"enemy01"); model(1,3,15,"enemy02"); model(2,11,24,"gimick_01"); model(3,11,25,"gimick_03");
    model(4,3,33,"enemy00"); model(5,3,35,"enemy03"); model(6,3,54,"enemy05"); model(7,4,64,"step");
    clear(8);
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 ch7 east entry");
    prompt(13,"Transient Lion \u2014 Lv 12. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 east lion12");
    prompt(15,"Imaginary Brawler \u2014 Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 east brawler12");
    prompt(33,"Imaginary Brawler \u2014 Lv 6. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 east brawler6");
    prompt(35,"Fallacious Wanderer \u2014 Lv 6. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 east wanderer6");
    prompt(54,"Capricious Reaper \u2014 Lv 6. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 east reaper6");
    prompt(64,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch7 east finish");
    // The Flowing Spring
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,3,11,13,14,20,21,22,23,24,25,31,33,34,41,42,43,51,52,53}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u); pos(11,0xC1600000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u);
    pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(31,0xC1600000u,0);
    pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(41,0xC1600000u,0x40800000u); pos(42,0xC1200000u,0x40800000u);
    pos(43,0xC0C00000u,0x40800000u); pos(51,0xC1600000u,0x41000000u); pos(52,0xC1200000u,0x41000000u);
    pos(53,0xC0C00000u,0x41000000u);
    model(0,6,2,"tbox01"); model(1,3,13,"enemy03"); model(2,7,25,"step"); model(3,3,31,"enemy00");
    model(4,3,33,"enemy05"); model(5,11,42,"gimick_01"); model(6,3,51,"enemy04");
    clear(7);
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.","s13 ch7 flowing entry");
    prompt(2,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch7 flowing chest");
    prompt(13,"False Stalwart \u2014 Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 flowing stalwart12");
    prompt(33,"Transient Witch \u2014 Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 flowing witch12");
    prompt(31,"Fallacious Wanderer \u2014 Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 flowing wanderer6");
    prompt(51,"Idle Sky Pirate \u2014 Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 flowing pirate6");
    prompt(25,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch7 flowing stigma");
    leave();
  }
  // Main Scenario 013 Chapter 7's first board (live 2026-12-28): 19 discs, entry 20 at
  // (-18,-4), Stigma 25 at (2,-4); disc 0's battle piece is a generic manikin (unreached).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,"s13 ch7 entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,11,13,20,21,22,23,24,25,30,33,40,41,42,44,52}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    ram[0x095cd570+0x40*25]=0x40000000u; ram[0x095cd570+0x40*25+8]=0xC0800000u;   // Stigma 25 at (2,-4)
    model(0,3,0,"enemy00"); model(1,11,21,"gimick_02"); model(2,3,22,"enemy01"); model(3,3,24,"enemy03");
    model(4,7,25,"step"); model(5,3,40,"enemy02"); model(6,6,41,"tbox01");
    clear(7);
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: disc 30, empty.");
    prompt(22,"Capricious Thief \u2014 Lv 12. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 b1 thief12");
    prompt(24,"Transient Witch \u2014 Lv 6. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 b1 witch6");
    prompt(40,"Transient Lion \u2014 Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 b1 lion6");
    prompt(41,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch7 b1 chest");
    prompt(25,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch7 b1 stigma");
    arrive(0,"On disc 0. Enemy manikin here. Left: nothing. Right: nothing. Up: nothing. Down: nothing.","s13 ch7 b1 unreached piece on 0 a generic manikin");
    leave();
  }
  // Main Scenario 013 Chapter 8 "Trust" (live 2026-12-29): the first board (Gateway to a
  // Micro Desert: 20 discs, entry 20, Stigma 25), Gateway of Trials (22 discs, entry 35, the
  // ??? piece on 22 as the finish) and Chapter 8's Southern Lufenia Gateway (the same
  // 19-disc fingerprint as Chapter 7's, identified by its empty grids 2, 11 and 12).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    // Gateway to a Micro Desert: entry 20 at (-18,-4), Stigma 25 at (2,-4).
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,11,13,20,21,22,23,24,25,30,33,40,41,42,43,44,52}) ram[0x08b82a30+8*g]=1;
    pos(20,0xC1900000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u);
    model(0,3,0,"enemy07"); model(1,9,11,"asist"); model(2,6,13,"tbox02"); model(3,11,22,"gimick_01");
    model(4,3,23,"enemy06"); model(5,3,24,"enemy03"); model(6,7,25,"step"); model(7,3,42,"enemy05");
    model(8,6,52,"tbox03");
    clear(9);
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: disc 30, empty.","s13 ch8 b1 entry");
    prompt(42,"Fallacious Wanderer \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 b1 wanderer12");
    prompt(23,"Idle Sky Pirate \u2014 Lv 6. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 b1 pirate6");
    prompt(24,"Capricious Thief \u2014 Lv 6. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 b1 thief6");
    prompt(13,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 b1 chest 13");
    prompt(52,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 b1 chest 52");
    prompt(25,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch8 b1 stigma");
    arrive(0,"On disc 0. Enemy manikin here. Left: nothing. Right: nothing. Up: nothing. Down: nothing.","s13 ch8 b1 unreached piece on 0 a generic manikin");
    // Gateway of Trials: entry 35 at (2,0), no Stigma, the ??? piece on 22 as the finish.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,3,4,5,6,7,11,12,13,14,17,22,24,25,26,27,34,35,36,37}) ram[0x08b82a30+8*g]=1;
    pos(35,0x40000000u,0);
    model(0,6,0,"tbox01"); model(1,3,1,"enemy05"); model(2,3,6,"enemy03"); model(3,3,7,"enemy02");
    model(4,11,11,"gimick_03"); model(5,3,14,"enemy06"); model(6,11,17,"gimick_02");
    model(7,4,22,"step"); model(8,9,24,"asist"); model(9,3,26,"enemy00"); model(10,11,27,"gimick_01");
    clear(11);
    enter(35,"On disc 35, the entry disc. Left: disc 34, empty. Right: disc 36, empty. Up: disc 25, empty. Down: nothing.","s13 ch8 gw1 entry");
    prompt(7,"Capricious Thief \u2014 Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 gw1 thief6");
    prompt(6,"Fallacious Wanderer \u2014 Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 gw1 wanderer12");
    prompt(1,"Capricious Reaper \u2014 Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 gw1 reaper12");
    prompt(14,"Delusory Knight \u2014 Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 gw1 knight6");
    prompt(26,"Fallacious Wanderer \u2014 Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 gw1 wanderer6");
    prompt(0,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 gw1 chest");
    prompt(22,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch8 gw1 finish");
    // Chapter 8's Southern Lufenia Gateway: entry 42 at (-10,4), no Stigma; the Chapter 7
    // table has the same fingerprint and must not be picked.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,10,11,12,13,15,20,22,24,30,32,33,34,35,36,42,44}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u);
    pos(22,0xC1200000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(36,0x40C00000u,0); pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    model(0,3,0,"enemy07"); model(1,3,20,"enemy05"); model(2,3,24,"enemy03"); model(3,13,30,"step");
    model(4,11,34,"gimick_05"); model(5,3,35,"enemy04"); model(6,3,44,"enemy09"); model(7,6,-1,"Item00");
    clear(8);
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch8 south lufenia entry");
    prompt(44,"Capricious Thief \u2014 Lv 9. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia thief9");
    prompt(24,"Imitation Despot \u2014 Lv 9. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia despot9");
    prompt(35,"Capricious Reaper \u2014 Lv 14. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia reaper14");
    prompt(20,"Transient Lion \u2014 Lv 14. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia lion14");
    prompt(0,"Fallacious Wanderer \u2014 Lv 14. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia wanderer14");
    prompt(30,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch8 south lufenia finish");
    // After disc 44 is fought and the emblem on 34 collected, the empty-grid signature still
    // picks the Chapter 8 def (a live-piece signature would have fallen back to Chapter 7).
    ram[PL0+0x24*6+2]=3; ram[PL0+0x24*6+4]=1;
    ram[PL0+0x24*4+2]=3; ram[PL0+0x24*4+4]=1;
    leave();
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch8 south lufenia re-entry after pieces used");
    prompt(24,"Imitation Despot \u2014 Lv 9. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 south lufenia still the Chapter 8 def after 44 and 34 are used");
    // One piece on disc 2 breaks the Chapter 8 signature (and Chapter 7's signature does not
    // match), so the board falls back to the generic reader: no invented piece names.
    model(7,3,2,"enemy01"); clear(8);
    leave();
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch8 south lufenia falls back to generic when the signature does not match");
    { size_t n0=said.size(); ram[0x095cd410]=0x08b82a30u+8u*44u; a->on_frame(); CHECK(said.size()==n0,"s13 ch8 south lufenia generic board names no piece"); }
    // With Chapter 7's piece models the same fingerprint still identifies kCh7Sl13Def.
    model(0,3,0,"enemy07"); model(1,3,2,"enemy01"); model(2,11,11,"gimick_03"); model(3,11,12,"gimick_01");
    model(4,3,13,"enemy02"); model(5,3,20,"enemy05"); model(6,13,30,"step"); model(7,3,35,"enemy04");
    clear(8);
    leave();
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch7 south lufenia still identified with its models");
    prompt(13,"Imitation Liegeman \u2014 Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch7 south lufenia liegeman19 after the Chapter 8 def");
    leave();
  }
  // Main Scenario 013 Chapter 8's Ryukahn Gateway (live 2026-12-30; the optional blue
  // gateway on the map the post-Garland pocket's region gate opens): 21 discs, entry 42 at
  // (-10,4), Stigma on 2 at (-10,-12). Chapter 3's 22-disc Ryukahn board has the same entry
  // and Stigma and leaves disc 20 optional, so the piece models are the signature
  // (14 enemy07, 21 enemy06, 34 enemy08, 50 enemy09, 36 asist2) with disc 30 left empty.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.";
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,10,11,12,13,14,15,16,21,23,30,31,32,33,34,35,36,40,42,44,50}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u);
    pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u);
    pos(15,0x40000000u,0xC1000000u); pos(16,0x40C00000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u);
    pos(23,0xC0C00000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0);
    pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(40,0xC1900000u,0x40800000u); pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(50,0xC1900000u,0x41000000u);
    model(0,7,2,"step"); model(1,3,14,"enemy07"); model(2,6,16,"tbox01"); model(3,3,21,"enemy06");
    model(4,3,34,"enemy08"); model(5,9,36,"asist2"); model(6,3,50,"enemy09");
    clear(7);
    enter(42,entrySay,"s13 ch8 ryukahn entry");
    prompt(14,"Fleeting Flash \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 ryukahn flash14");
    prompt(21,"Delusory Knight \u2014 Lv 9. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 ryukahn knight9");
    prompt(34,"Capricious Thief \u2014 Lv 9. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 ryukahn thief9");
    prompt(50,"Counterfeit Youth \u2014 Lv 14. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch8 ryukahn youth14");
    prompt(36,"Squall \u2014 Assist Character. Engage / Cancel","s13 ch8 ryukahn squall assist");
    prompt(16,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 ryukahn chest");
    prompt(2,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch8 ryukahn stigma");
    // After the pieces are used the empty-grid part of the signature still holds (disc 30 is
    // empty on this board, where Chapter 3's has a piece), so it stays the Chapter 8 table.
    for (int i : {1,2,3,4,6}) { ram[PL0+0x24*i+2]=3; ram[PL0+0x24*i+4]=1; }
    leave();
    enter(42,entrySay,"s13 ch8 ryukahn re-entry after pieces used");
    prompt(36,"Squall \u2014 Assist Character. Engage / Cancel","s13 ch8 ryukahn still the Chapter 8 def after the pieces are used");
    // A piece on disc 30 is Chapter 3's layout: the Chapter 8 signature does not match and
    // Chapter 3's table (no signature) names the pieces instead.
    for (int i=0;i<7;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    model(7,3,30,"enemy00"); clear(8);
    leave();
    enter(42,entrySay,"s13 ch8 ryukahn with a piece on 30 falls through to Chapter 3's table");
    prompt(14,"Imaginary Brawler \u2014 Lv 14. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 ryukahn ch3 table when 30 is not empty");
    leave();
  }
  // Main Scenario 013 Chapter 8's Gateway of the Great Will (live 2026-12-30, after the
  // post-Garland region gate, the Ryukahn Gateway board and the kaname_01 quickmove line):
  // 18 discs, entry 40 at (-18,4), Stigma 4 at (-2,-12). Its disc set adds 33 (Squall
  // assist) to Chapter 6's 17-disc board of the same name, and its piece models are the
  // signature (13 enemy03, 20 enemy00, 22 enemy02, 33 asist, 34 gimick_02, 42 enemy01,
  // 44 enemy05, 45 tbox01). Field panel "Gateway of the Great Will. KP Chance: Win within
  // 90 seconds."; every prompt takes that chance.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 40, the entry disc. Left: nothing. Right: nothing. Up: disc 30, empty. Down: disc 50, empty.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {4,12,13,14,20,22,24,30,31,32,33,34,40,42,44,45,50,51}) ram[0x08b82a30+8*g]=1;
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0);
    pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(40,0xC1900000u,0x40800000u); pos(42,0xC1200000u,0x40800000u);
    pos(44,0xC0000000u,0x40800000u); pos(45,0x40000000u,0x40800000u); pos(50,0xC1900000u,0x41000000u);
    pos(51,0xC1600000u,0x41000000u);
    model(0,7,4,"step"); model(1,3,13,"enemy03"); model(2,3,20,"enemy00"); model(3,3,22,"enemy02");
    model(4,9,33,"asist"); model(5,11,34,"gimick_02"); model(6,3,42,"enemy01"); model(7,3,44,"enemy05");
    model(8,6,45,"tbox01");
    clear(9);
    leave();
    enter(40,entrySay,"s13 ch8 great will entry");
    prompt(13,"Fallacious Tree \u2014 Lv 9. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will tree9");
    prompt(20,"Transient Gunner \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will gunner14");
    prompt(22,"Capricious Reaper \u2014 Lv 14. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will reaper14");
    prompt(42,"Imaginary Brawler \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will brawler14");
    prompt(44,"Transient Witch \u2014 Lv 24. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will witch24");
    prompt(33,"Squall \u2014 Assist Character. Engage / Cancel","s13 ch8 great will squall assist");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 great will chest");
    prompt(4,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch8 great will stigma");
    // After the pieces are used the signature still holds (used records: +2==3), so it stays
    // the Chapter 8 table.
    for (int i : {1,2,3,4,6,7}) { ram[PL0+0x24*i+2]=3; ram[PL0+0x24*i+4]=1; }
    leave();
    enter(40,entrySay,"s13 ch8 great will re-entry after pieces used");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch8 great will still the Chapter 8 def after the pieces are used");
    // Without disc 33 the disc set is Chapter 6's 17-disc board of the same name: the Chapter 8
    // def does not match and Chapter 6's table names the pieces (Delusory Dragoon Lv 11 on 22).
    for (int i=0;i<9;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    ram[0x08b82a30+8*33]=0;
    model(0,7,4,"step"); model(1,3,22,"enemy02"); model(2,3,24,"enemy04"); model(3,3,42,"enemy01");
    model(4,3,44,"enemy05"); model(5,6,45,"tbox01");
    clear(6);
    leave();
    enter(40,entrySay,"s13 ch8 great will without 33 falls through to Chapter 6's table");
    prompt(22,"Delusory Dragoon \u2014 Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 great will ch6 table when 33 is absent");
    leave();
  }
  // Main Scenario 013 Chapter 8's Inherited Memories (live 2026-12-30; the chapter's last board,
  // Stigma 0 opens the Kuja Lv 22 scene and fight): 20 discs, entry 43 at (-6,4), Stigma 0 at
  // (-18,-12). The disc set and geometry are the Epilogue's Inherited Memories (and 012's), so
  // the def sits before them and its signature (4 enemy04, 12 enemy05, 21 enemy09, 22
  // gimick_04, 23 enemy10, 32 enemy06, 33 gimick_02) picks it; field panel "Inherited
  // Memories. KP Chance: Win within 90 seconds.".
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 43, the entry disc. Left: nothing. Right: Kain on disc 44. Up: disc 33, empty. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,4,12,13,14,21,22,23,25,31,32,33,34,35,36,43,44,55}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(23,0xC0C00000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0);
    pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(55,0x40000000u,0x41000000u);
    model(0,13,0,"step"); model(1,3,4,"enemy04"); model(2,3,12,"enemy05"); model(3,3,21,"enemy09");
    model(4,11,22,"gimick_04"); model(5,3,23,"enemy10"); model(6,3,32,"enemy06"); model(7,11,33,"gimick_02");
    clear(8);
    leave();
    enter(43,entrySay,"s13 ch8 inherited memories entry");
    prompt(4,"Counterfeit Wraith \u2014 Lv 18. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im wraith18");
    prompt(12,"Capricious Reaper \u2014 Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im reaper14");
    prompt(21,"Fallacious Tree \u2014 Lv 18. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im tree18");
    prompt(23,"Delusory Knight \u2014 Lv 14. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im knight14");
    prompt(32,"Fleeting Flash \u2014 Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im flash18");
    prompt(44,"Kain \u2014 Assist Character. Engage / Cancel","s13 ch8 im kain assist");
    prompt(0,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch8 im stigma (Kuja boss)");
    // With Chapter 8's pieces spent the signature still answers (used records).
    for (int i : {1,2,3,5,6}) { ram[PL0+0x24*i+2]=3; ram[PL0+0x24*i+4]=1; }
    leave();
    enter(43,entrySay,"s13 ch8 im re-entry after pieces used");
    prompt(44,"Kain \u2014 Assist Character. Engage / Cancel","s13 ch8 im still the Chapter 8 def after the pieces are used");
    // The Epilogue's piece layout (enemy07 on 35, gimick_01 on 34) is not Chapter 8's: the
    // Chapter 8 signature fails and the Epilogue's Inherited Memories table applies instead.
    for (int i=0;i<8;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    model(0,13,0,"step"); model(1,3,35,"enemy07"); model(2,11,34,"gimick_01");
    clear(3);
    leave();
    enter(43,entrySay,"s13 ch8 im falls through to the Epilogue table");
    prompt(35,"Counterfeit Wraith \u2014 Lv 38. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch8 im epilogue table on the Epilogue layout");
    leave();
  }
  // Main Scenario 013 Chapter 9's first board (live 2026-12-30, from the chapter opening):
  // 17 discs, entry 4 at (-2,-12), Stigma 10 at (-18,-8). Ephemeral Summoner Lv 13 (Kefka's
  // Tower) on 11, Fleeting Flash Lv 7 (Orphan's Cradle) on 13, Fallacious Wanderer Lv 7
  // (Kefka's Tower) on 15; Emblems on 12 and 23; the Stigma on 10 plays the Chaos-side scene.
  // Banner "KP Win within 90 seconds" (live board screenshot).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 4, the entry disc. Left: disc 3, empty. Right: disc 5, empty. Up: nothing. Down: disc 14, empty.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {3,4,5,10,11,12,13,14,15,16,23,24,32,33,34,35,45}) ram[0x08b82a30+8*g]=1;
    pos(3,0xC0C00000u,0xC1400000u); pos(4,0xC0000000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(45,0x40000000u,0x40800000u);
    model(0,7,10,"step"); model(1,3,11,"enemy02"); model(2,11,12,"gimick_01"); model(3,3,13,"enemy01");
    model(4,3,15,"enemy00"); model(5,11,23,"gimick_02");
    clear(6);
    leave();
    enter(4,entrySay,"s13 ch9 first board entry");
    prompt(11,"Ephemeral Summoner \u2014 Lv 13. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 first board summoner13");
    prompt(13,"Fleeting Flash \u2014 Lv 7. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 first board flash7");
    prompt(15,"Fallacious Wanderer \u2014 Lv 7. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 first board wanderer7");
    prompt(10,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 first board stigma");
    for (int i : {1,3,4}) { ram[PL0+0x24*i+2]=3; ram[PL0+0x24*i+4]=1; }
    leave();
    enter(4,entrySay,"s13 ch9 first board re-entry after the enemies are used");
    prompt(10,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 first board still the Chapter 9 def after the enemies are used");
    leave();
  }
  // Main Scenario 013 Chapter 9's Confinement and Flight (live 2026-12-30): 16 discs, entry 30
  // at (-18,0), Stigma 35 at (2,0). Its disc set lacks 14, which the Epilogue's board of the
  // same name (kEpi13ConfDef, 17 discs) carries, so the two are told apart by the set alone; the
  // piece on 12 is a two-round party battle (pt1: Imaginary Champion Lv 13 Crystal Tower, then
  // Fallacious Tree Lv 13 Dream's End). Banner "BRV Break within 60 sec" (field panel).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,12,13,21,22,24,30,31,32,33,34,35,41,42,52,62}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(41,0xC1600000u,0x40800000u);
    pos(42,0xC1200000u,0x40800000u); pos(52,0xC1200000u,0x41000000u); pos(62,0xC1200000u,0x41400000u);
    model(0,5,12,"pt1"); model(1,6,13,"tbox02"); model(2,11,22,"gimick_01"); model(3,6,24,"tbox03");
    model(4,3,32,"enemy00"); model(5,3,34,"enemy01"); model(6,7,35,"step"); model(7,11,42,"gimick_02");
    model(8,3,52,"enemy02"); model(9,6,62,"tbox01");
    clear(10);
    leave();
    enter(30,entrySay,"s13 ch9 confinement and flight entry");
    prompt(12,"Imaginary Champion \u2014 Lv 13. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch9 confinement champion13 (two-round pt1)");
    prompt(32,"Imaginary Brawler \u2014 Lv 7. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch9 confinement brawler7");
    prompt(34,"Fallacious Tree \u2014 Lv 7. Battle stage: Dream's End. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch9 confinement tree7");
    prompt(52,"Delusory Knight \u2014 Lv 13. Battle stage: Orphan's Cradle. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch9 confinement knight13");
    prompt(35,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 confinement stigma");
    prompt(13,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 confinement chest 13");
    prompt(62,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 confinement chest 62");
    // With disc 14 present the set is the Epilogue's 17-disc board of the same name: this def
    // does not match and kEpi13ConfDef names the pieces.
    for (int i=0;i<10;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    ram[0x08b82a30+8*14]=1; pos(14,0xC0000000u,0xC1000000u);
    model(0,3,32,"enemy01");
    clear(1);
    leave();
    enter(30,entrySay,"s13 ch9 confinement falls through to the Epilogue table with 14 present");
    prompt(32,"Phantasmal Girl \u2014 Lv 37. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 confinement epilogue table when 14 is present");
    leave();
  }
  // Main Scenario 013 Chapter 9's Gateway of Sullen Eyes (live 2026-12-30): 21 discs, entry 20
  // at (-18,-4), Stigma 1 at (-14,-12). Fallacious Tree Lv 7 (Planet's Core) on 13, Phantasmal
  // Girl Lv 13 (Crystal Tower) on 25, Delusory Warlock Lv 7 (Pandaemonium) on 31, Imaginary
  // Soldier Lv 13 (Pandaemonium) on 33 (pt1, two rounds), Emblems on 12/23/24/32, chest 43.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: nothing. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,3,6,11,12,13,15,16,20,21,22,23,24,25,31,32,33,35,36,43,46}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u); pos(6,0x40C00000u,0xC1400000u);
    pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(15,0x40000000u,0xC1000000u); pos(16,0x40C00000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u);
    pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(31,0xC1600000u,0);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(43,0xC0C00000u,0x40800000u); pos(46,0x40C00000u,0x40800000u);
    model(0,7,1,"step"); model(1,11,12,"gimick_01"); model(2,3,13,"enemy03"); model(3,11,23,"gimick_03");
    model(4,11,24,"gimick_04"); model(5,3,25,"enemy04"); model(6,3,31,"enemy01"); model(7,11,32,"gimick_02");
    model(8,5,33,"enemy02"); model(9,6,43,"tbox01");
    clear(10);
    leave();
    enter(20,entrySay,"s13 ch9 sullen eyes entry");
    prompt(13,"Fallacious Tree \u2014 Lv 7. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 sullen eyes tree7");
    prompt(25,"Phantasmal Girl \u2014 Lv 13. Battle stage: Crystal Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 sullen eyes girl13");
    prompt(31,"Delusory Warlock \u2014 Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 sullen eyes warlock7");
    prompt(33,"Imaginary Soldier \u2014 Lv 13. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 sullen eyes soldier13 (two-round pt1)");
    prompt(1,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 sullen eyes stigma");
    prompt(43,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 sullen eyes chest 43");
    // With the pt1 model on 33 changed the signature fails and no other board shares this 21-disc
    // set, so the adapter refuses to invent a name: the prompt adds no line.
    ram[PL0+0x24*8+2]=1; ram[PL0+0x24*8+4]=2; ram[DF+0xf0*8]='x';
    leave();
    enter(20,entrySay,"s13 ch9 sullen eyes re-entry with a changed model");
    prompt(33,entrySay,"s13 ch9 sullen eyes generic when the signature fails");
    leave();
  }
  // Main Scenario 013 Chapter 9's Inherited Memories (live 2026-12-30): 20 discs, entry 43 at
  // (-6,4), finish piece 0 (type 4 "step") at (-18,-12) — the same set and geometry as Chapter
  // 8's Inherited Memories, told apart by the signature (pt1 on 1, enemies on 12/21/32, item
  // on 13). Capricious Reaper Lv 12 (Lunar Subterrane) on 1 (pt1, two rounds: then Fallacious
  // Tree Lv 17, Sky Fortress Bahamut), Capricious Thief Lv 12 (Pandaemonium - Top Floor) on 12,
  // Fallacious Wanderer Lv 17 (Pandaemonium - Top Floor) on 21, Imitation Liegeman Lv 17 (Sky
  // Fortress Bahamut) on 32, item on 13, Emblems on 22/23, Kain assist on 44.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 43, the entry disc. Left: nothing. Right: Kain on disc 44. Up: disc 33, empty. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,4,12,13,14,21,22,23,25,31,32,33,34,35,36,43,44,55}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(23,0xC0C00000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(31,0xC1600000u,0);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(36,0x40C00000u,0); pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(55,0x40000000u,0x41000000u);
    model(0,4,0,"step"); model(1,5,1,"pt1"); model(2,3,12,"enemy05"); model(3,6,13,"Item01");
    model(4,3,21,"enemy09"); model(5,11,22,"gimick_04"); model(6,11,23,"gimick_03"); model(7,3,32,"enemy06");
    clear(8);
    leave();
    enter(43,entrySay,"s13 ch9 inherited memories entry");
    prompt(1,"Capricious Reaper \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 im reaper12 (two-round pt1)");
    prompt(12,"Capricious Thief \u2014 Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 im thief12");
    prompt(21,"Fallacious Wanderer \u2014 Lv 17. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 im wanderer17");
    prompt(32,"Imitation Liegeman \u2014 Lv 17. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 im liegeman17");
    prompt(0,"\?\?\? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch9 im finish piece");
    prompt(44,"Kain \u2014 Assist Character. Engage / Cancel","s13 ch9 im kain assist");
    // Chapter 8's layout on the same discs falls to kCh8IM13Def instead.
    for (int i=0;i<8;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    model(0,13,0,"step"); model(1,3,4,"enemy04"); model(2,3,12,"enemy05"); model(3,3,21,"enemy09");
    model(4,11,22,"gimick_04"); model(5,3,23,"enemy10"); model(6,3,32,"enemy06"); model(7,11,33,"gimick_02");
    clear(8);
    leave();
    enter(43,entrySay,"s13 ch9 im falls through to Chapter 8's table on Chapter 8's layout");
    prompt(4,"Counterfeit Wraith \u2014 Lv 18. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 im Chapter 8 table on the Chapter 8 layout");
    leave();
  }
  // Main Scenario 013 Chapter 9's Gateway of the Great Will (live 2026-12-31): 16 discs, entry
  // 40 at (-18,4), Stigma 4 at (-2,-12). Fallacious Tree Lv 17 (The Rift) on 22, Capricious
  // Thief Lv 12 (Orphan's Cradle) on 42, Phantasmal Girl Lv 12 (Pandaemonium - Top Floor) on
  // 44 (a three-round piece: then Imitation Liegeman Lv 17, Fallacious Wanderer Lv 17), Emblem
  // on 32 (gimick_01), Stigma on 4. Chapter 8's 18-disc Gateway of the Great Will (33 and 45)
  // and Chapter 6's 17-disc one do not match this set. Signature fails -> generic board.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 40, the entry disc. Left: nothing. Right: nothing. Up: disc 30, empty. Down: disc 50, empty.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {4,12,13,14,20,22,24,30,31,32,34,40,42,44,50,51}) ram[0x08b82a30+8*g]=1;
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0);
    pos(32,0xC1200000u,0); pos(34,0xC0000000u,0); pos(40,0xC1900000u,0x40800000u);
    pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(50,0xC1900000u,0x41000000u);
    pos(51,0xC1600000u,0x41000000u);
    model(0,7,4,"step"); model(1,3,22,"enemy02"); model(2,11,32,"gimick_01");
    model(3,3,42,"enemy01"); model(4,3,44,"enemy05");
    clear(5);
    leave();
    enter(40,entrySay,"s13 ch9 gateway of the great will entry");
    prompt(22,"Fallacious Tree \u2014 Lv 17. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 gw tree17 rift");
    prompt(42,"Capricious Thief \u2014 Lv 12. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 gw thief12 orphan");
    prompt(44,"Phantasmal Girl \u2014 Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 gw girl12 pand top");
    prompt(4,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 gw stigma finish");
    // Signature broken (the enemy records no longer match): generic board, no piece named.
    model(3,3,42,"enemy00");
    leave();
    enter(40,entrySay,"s13 ch9 gw signature fails to generic");
    { size_t k=said.size(); ram[0x095cd410]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.size()==k,"s13 ch9 gw generic prompt silent"); }
    leave();
  }
  // Main Scenario 013 Chapter 9's Ryukahn Gateway (live 2026-12-31, walked on foot across
  // Shinryu's Isle's mainland through field gate key 75): 18 discs, entry 42 at (-10,4),
  // Stigma 2 at (-10,-12). Disc 15 is a three-round piece: Phantasmal Girl Lv 12 (The Rift),
  // then Imaginary Champion Lv 17 (Sky Fortress Bahamut), then Counterfeit Wraith Lv 17
  // (Crystal World); Fallacious Tree Lv 17 (Sky Fortress Bahamut) on 31; Delusory Warlock
  // Lv 12 (Ultimecia's Castle) on 35; Emblems on 14/23/32/34; Squall assist on 36; chest on
  // 16; Stigma on 2. Chapter 8's 21-disc Ryukahn (11, 30, 50) and Chapter 3's 22-disc one do
  // not match this set. Signature fails -> generic board.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,10,12,13,14,15,16,21,23,31,32,33,34,35,36,40,42,44}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0);
    pos(35,0x40000000u,0); pos(36,0x40C00000u,0); pos(40,0xC1900000u,0x40800000u);
    pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    model(0,7,2,"step"); model(1,11,14,"gimick_03"); model(2,5,15,"enemy01"); model(3,6,16,"tbox01");
    model(4,11,23,"gimick_04"); model(5,3,31,"enemy10"); model(6,11,32,"gimick_01"); model(7,11,34,"gimick_02");
    model(8,3,35,"enemy11"); model(9,9,36,"asist2");
    clear(10);
    leave();
    enter(42,entrySay,"s13 ch9 ryukahn entry");
    prompt(15,"Phantasmal Girl \u2014 Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 ryukahn girl12 rift");
    prompt(31,"Fallacious Tree \u2014 Lv 17. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 ryukahn tree17 bahamut");
    prompt(35,"Delusory Warlock \u2014 Lv 12. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 ryukahn warlock12 uc");
    prompt(36,"Squall \u2014 Assist Character. Engage / Cancel","s13 ch9 ryukahn squall assist");
    prompt(16,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 ryukahn chest");
    prompt(2,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch9 ryukahn stigma");
    // Signature broken (the enemy record no longer matches): generic board, no piece named.
    model(8,3,35,"enemy00");
    leave();
    enter(42,entrySay,"s13 ch9 ryukahn signature fails to generic");
    { size_t k=said.size(); ram[0x095cd410]=0x08b82a30u+8u*31u; a->on_frame(); CHECK(said.size()==k,"s13 ch9 ryukahn generic prompt silent"); }
    leave();
  }
  // Main Scenario 013 Chapter 9's Gateway of Artificial Life (live 2026-12-31, the chapter's
  // Exdeath finale, walked from map 147 spot 86 after the warp back from Shinryu's Isle;
  // field panel "Gateway of Artificial Life."): 20 discs, entry 30 at (-18,0), the finish
  // piece (Exdeath Lv 25, The Rift) on 36 at (6,0). The same 20-disc layout as Scenario 012's
  // Gateway of Artificial Life and the Epilogue's; the signature (12 empty, 15 enemy07,
  // 32 enemy01, 34 gimick_01, 44 asist, 53 tbox01) picks this table. Imaginary Champion
  // Lv 16 (The Rift) on 32, Delusory Warlock Lv 16 (Orphan's Cradle) on 35, False Stalwart
  // Lv 28 (Crystal World) on 15, the two-round party piece on 43 (Delusory Warlock Lv 22
  // Orphan's Cradle, then False Stalwart Lv 22 Pandaemonium - Top Floor), Squall assist on
  // 44, Emblems on 33 (gimick_04) and 34 (gimick_01), chests on 5 (tbox03) and 53 (tbox01).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    const char* entrySay="On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.";
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,5,11,12,14,15,22,24,30,31,32,33,34,35,36,43,44,52,53,61}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u);
    pos(15,0x40000000u,0xC1000000u); pos(22,0xC1200000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u); pos(61,0xC1600000u,0x41400000u);
    model(0,11,33,"gimick_04"); model(1,11,34,"gimick_01"); model(2,3,15,"enemy07");
    model(3,3,32,"enemy01"); model(4,5,43,"pt1"); model(5,9,44,"asist");
    model(6,6,53,"tbox01"); model(7,6,5,"tbox03"); model(8,3,35,"enemy02");
    clear(9);   // disc 12 stays empty: the signature's "-" entry
    leave();
    enter(30,entrySay,"s13 ch9 artificial life entry");
    prompt(32,"Imaginary Champion \u2014 Lv 16. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife champion16 rift");
    prompt(35,"Delusory Warlock \u2014 Lv 16. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife warlock16 orphan");
    prompt(15,"False Stalwart \u2014 Lv 28. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife stalwart28 crystal");
    prompt(43,"Delusory Warlock \u2014 Lv 22. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife party22 orphan");
    prompt(44,"Squall \u2014 Assist Character. Engage / Cancel","s13 ch9 artlife squall assist");
    prompt(5,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 artlife chest 5");
    prompt(53,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch9 artlife chest 53");
    prompt(36,"Exdeath \u2014 Lv 25. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife exdeath finish");
    // Signature broken (a piece stands on 12, where the 013 board leaves it empty): the 013
    // table drops out and Scenario 012's Gateway of Artificial Life (no signature) names the
    // same board: disc 12 reads its Transient Witch Lv 18 (Kefka's Tower).
    model(9,3,12,"enemy03");
    clear(10);
    leave();
    enter(30,entrySay,"s13 ch9 artlife signature fails to the 012 table");
    prompt(12,"Transient Witch \u2014 Lv 18. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 ch9 artlife falls to the 012 table");
    leave();
    // And the used-piece boundary: a fought signature piece (32, enemy01) keeps the 013 table
    // up, with disc 12 empty again as the 013 board leaves it.
    clear(9);
    ram[PL0+0x24*3+2]=3; ram[PL0+0x24*3+4]=1;   // disc 32 fought
    leave();
    enter(30,entrySay,"s13 ch9 artlife still the 013 table with disc 32 used");
    prompt(35,"Delusory Warlock \u2014 Lv 16. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch9 artlife still 013 with disc 32 used");
    leave();
  }
  // Main Scenario 013 Chapter 10 chapter-opening board (live 2026-12-30): same 18 discs as the Prologue Forsaken Kingdom, told apart by its signature; False Stalwart Lv 13/7 (Order's Sanctuary), False Hero Lv 7, Delusory Warlock Lv 7, Stigma 25 (Garland Lv 17), chests 1/52. Changing disc 24's model falls through to the Prologue table's Fleeting Flash Lv 8.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,10,11,13,20,21,22,23,24,25,30,31,33,40,43,52,53,54}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000,0xC1400000); pos(10,0xC1900000,0xC1000000); pos(11,0xC1600000,0xC1000000); pos(13,0xC0C00000,0xC1000000);
    pos(20,0xC1900000,0xC0800000); pos(21,0xC1600000,0xC0800000); pos(22,0xC1200000,0xC0800000); pos(23,0xC0C00000,0xC0800000);
    pos(24,0xC0000000,0xC0800000); pos(25,0x40000000,0xC0800000); pos(30,0xC1900000,0x00000000); pos(31,0xC1600000,0x00000000);
    pos(33,0xC0C00000,0x00000000); pos(40,0xC1900000,0x40800000); pos(43,0xC0C00000,0x40800000); pos(52,0xC1200000,0x41000000);
    pos(53,0xC0C00000,0x41000000); pos(54,0xC0000000,0x41000000);
    model(0,6,1,"tbox03"); model(1,3,11,"enemy00"); model(2,11,21,"gimick_02"); model(3,3,24,"enemy03");
    model(4,4,25,"step"); model(5,3,31,"enemy01"); model(6,3,43,"enemy04"); model(7,6,52,"tbox01");
    clear(8);
    leave();
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: disc 10, empty. Down: disc 30, empty.","s13 ch10 first board entry");
    prompt(11,"False Stalwart \u2014 Lv 13. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 first stalwart13");
    prompt(24,"False Stalwart \u2014 Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 first stalwart7");
    prompt(31,"False Hero \u2014 Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 first hero7");
    prompt(43,"Delusory Warlock \u2014 Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 first warlock7");
    prompt(25,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch10 first stigma");
    prompt(1,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 first chest 1");
    for (int i=0;i<8;i++) { ram[PL0+0x24*i+2]=1; ram[PL0+0x24*i+4]=2; }
    ram[PL0+0x24*3+2]=1; ram[PL0+0x24*3+4]=2; ram[DF+0xf0*3]='x';
    leave();
    enter(20,"On disc 20, the entry disc. Left: nothing. Right: disc 21, empty. Up: disc 10, empty. Down: disc 30, empty.","s13 ch10 first falls through to the Prologue table with a changed model re-entry");
    prompt(24,"Fleeting Flash \u2014 Lv 8. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 first falls through to the Prologue table with a changed model");
    leave();
  }
  // Main Scenario 013 Chapter 10 Gateway of the Damned (live 2026-12-30): 19 discs, entry 4, Stigma 1 (Sephiroth Lv 17); Reaper Lv 13, Witch Lv 7, Stalwart Lv 7, Lion Lv 13; Emblems 14/33; chest 45.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,4,10,11,13,14,15,16,20,24,30,31,32,33,34,42,44,45}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000,0xC1400000); pos(4,0xC0000000,0xC1400000); pos(10,0xC1900000,0xC1000000); pos(11,0xC1600000,0xC1000000);
    pos(13,0xC0C00000,0xC1000000); pos(14,0xC0000000,0xC1000000); pos(15,0x40000000,0xC1000000); pos(16,0x40C00000,0xC1000000);
    pos(20,0xC1900000,0xC0800000); pos(24,0xC0000000,0xC0800000); pos(30,0xC1900000,0x00000000); pos(31,0xC1600000,0x00000000);
    pos(32,0xC1200000,0x00000000); pos(33,0xC0C00000,0x00000000); pos(34,0xC0000000,0x00000000); pos(42,0xC1200000,0x40800000);
    pos(44,0xC0000000,0x40800000); pos(45,0x40000000,0x40800000);
    model(0,4,1,"step"); model(1,3,11,"enemy03"); model(2,3,13,"enemy01"); model(3,11,14,"gimick_02");
    model(4,3,20,"enemy02"); model(5,11,33,"gimick_01"); model(6,3,44,"enemy04"); model(7,6,45,"tbox01");
    clear(8);
    leave();
    enter(4,"On disc 4, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 14, empty.","s13 ch10 damned entry");
    prompt(11,"False Stalwart \u2014 Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 damned stalwart7");
    prompt(13,"Capricious Reaper \u2014 Lv 13. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 damned reaper13");
    prompt(20,"Transient Witch \u2014 Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 damned witch7");
    prompt(44,"Transient Lion \u2014 Lv 13. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 damned lion13");
    prompt(1,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch10 damned stigma");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 damned chest 45");
  }
  // Main Scenario 013 Chapter 10 Southern Lufenia Gateway (live 2026-12-30): 19 discs, entry 42, finish 30 (Ultimecia Lv 19); Phantom Lv 7, Witch Lv 7, Dragoon Lv 13, Brawler Lv 13; Emblems 0/24; chest 36.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,10,11,12,13,15,20,22,24,30,32,33,34,35,36,42,44}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000,0xC1400000); pos(1,0xC1600000,0xC1400000); pos(2,0xC1200000,0xC1400000); pos(10,0xC1900000,0xC1000000);
    pos(11,0xC1600000,0xC1000000); pos(12,0xC1200000,0xC1000000); pos(13,0xC0C00000,0xC1000000); pos(15,0x40000000,0xC1000000);
    pos(20,0xC1900000,0xC0800000); pos(22,0xC1200000,0xC0800000); pos(24,0xC0000000,0xC0800000); pos(30,0xC1900000,0x00000000);
    pos(32,0xC1200000,0x00000000); pos(33,0xC0C00000,0x00000000); pos(34,0xC0000000,0x00000000); pos(35,0x40000000,0x00000000);
    pos(36,0x40C00000,0x00000000); pos(42,0xC1200000,0x40800000); pos(44,0xC0000000,0x40800000);
    model(0,11,0,"gimick_02"); model(1,3,10,"enemy00"); model(2,3,13,"enemy02"); model(3,3,20,"enemy05");
    model(4,11,24,"gimick_04"); model(5,4,30,"step"); model(6,3,35,"enemy04"); model(7,6,36,"tbox01");
    clear(8);
    leave();
    enter(42,"On disc 42, the entry disc. Left: nothing. Right: nothing. Up: disc 32, empty. Down: nothing.","s13 ch10 southern lufenia entry");
    prompt(10,"Ephemeral Phantom \u2014 Lv 7. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 sl phantom7");
    prompt(13,"Transient Witch \u2014 Lv 7. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 sl witch7");
    prompt(20,"Delusory Dragoon \u2014 Lv 13. Battle stage: Dream's End. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 sl dragoon13");
    prompt(35,"Imaginary Brawler \u2014 Lv 13. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 sl brawler13");
    prompt(30,"\?\?\? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch10 sl finish piece");
    prompt(36,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 sl chest 36");
  }
  // Main Scenario 013 Chapter 10 Conquered Trials Gateway (live 2026-12-30): 19 discs, entry 41, Stigma 0 (no boss, Cosmos scene); Harlequin Lv 12, Despot Lv 20 (shares disc 22 with an Emblem), Stalwart Lv 12, Warlock Lv 27, Wraith Lv 20; Emblem 32; chest 35.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,10,11,12,20,21,22,23,30,32,34,35,40,41,42,43,44}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000,0xC1400000); pos(2,0xC1200000,0xC1400000); pos(3,0xC0C00000,0xC1400000); pos(10,0xC1900000,0xC1000000);
    pos(11,0xC1600000,0xC1000000); pos(12,0xC1200000,0xC1000000); pos(20,0xC1900000,0xC0800000); pos(21,0xC1600000,0xC0800000);
    pos(22,0xC1200000,0xC0800000); pos(23,0xC0C00000,0xC0800000); pos(30,0xC1900000,0x00000000); pos(32,0xC1200000,0x00000000);
    pos(34,0xC0000000,0x00000000); pos(35,0x40000000,0x00000000); pos(40,0xC1900000,0x40800000); pos(41,0xC1600000,0x40800000);
    pos(42,0xC1200000,0x40800000); pos(43,0xC0C00000,0x40800000); pos(44,0xC0000000,0x40800000);
    model(0,7,0,"step"); model(1,3,10,"enemy01"); model(2,3,22,"enemy06"); model(3,11,22,"gimick_04");
    model(4,3,30,"enemy00"); model(5,11,32,"gimick_02"); model(6,3,34,"enemy04"); model(7,6,35,"tbox02");
    model(8,3,43,"enemy02");
    clear(9);
    leave();
    enter(41,"On disc 41, the entry disc. Left: disc 40, empty. Right: disc 42, empty. Up: nothing. Down: nothing.","s13 ch10 conquered trials entry");
    prompt(10,"Phantasmal Harlequin \u2014 Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 ct harlequin12");
    prompt(22,"Imitation Despot \u2014 Lv 20. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 ct despot20 on the dual-piece disc");
    prompt(30,"False Stalwart \u2014 Lv 12. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 ct stalwart12");
    prompt(34,"Delusory Warlock \u2014 Lv 27. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 ct warlock27");
    prompt(43,"Counterfeit Wraith \u2014 Lv 20. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec. Engage / Cancel","s13 ch10 ct wraith20");
    prompt(0,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch10 ct stigma");
    prompt(35,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 ct chest 35");
  }
  // Main Scenario 013 Chapter 10 Conflicting Virtues (live 2026-12-30): 18 discs, entry 1, finish 5 (The Emperor Lv 24); Champion Lv 20, Reaper Lv 12, Stalwart Lv 14, Girl Lv 20, Despot Lv 12; Potion 30; Emblems 11/22; chest 42.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,3,5,10,11,12,13,14,15,21,22,23,25,30,31,33,41,42}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000,0xC1400000); pos(3,0xC0C00000,0xC1400000); pos(5,0x40000000,0xC1400000); pos(10,0xC1900000,0xC1000000);
    pos(11,0xC1600000,0xC1000000); pos(12,0xC1200000,0xC1000000); pos(13,0xC0C00000,0xC1000000); pos(14,0xC0000000,0xC1000000);
    pos(15,0x40000000,0xC1000000); pos(21,0xC1600000,0xC0800000); pos(22,0xC1200000,0xC0800000); pos(23,0xC0C00000,0xC0800000);
    pos(25,0x40000000,0xC0800000); pos(30,0xC1900000,0x00000000); pos(31,0xC1600000,0x00000000); pos(33,0xC0C00000,0x00000000);
    pos(41,0xC1600000,0x40800000); pos(42,0xC1200000,0x40800000);
    model(0,4,5,"step"); model(1,3,10,"enemy00"); model(2,11,11,"gimick_03"); model(3,3,13,"enemy04");
    model(4,3,15,"enemy06"); model(5,11,22,"gimick_01"); model(6,6,30,"Item02"); model(7,3,31,"enemy02");
    model(8,3,41,"enemy05"); model(9,6,42,"tbox01");
    clear(10);
    leave();
    enter(1,"On disc 1, the entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 11, empty.","s13 ch10 conflicting virtues entry");
    prompt(10,"Imaginary Champion \u2014 Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 cv champion20");
    prompt(13,"Capricious Reaper \u2014 Lv 12. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 cv reaper12");
    prompt(15,"False Stalwart \u2014 Lv 14. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 cv stalwart14");
    prompt(31,"Phantasmal Girl \u2014 Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 cv girl20");
    prompt(41,"Imitation Despot \u2014 Lv 12. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 cv despot12");
    prompt(5,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch10 cv stigma");
    prompt(30,"Potion \u2014 Restores HP and EX Gauge to 100%. Engage / Cancel","s13 ch10 cv potion");
    prompt(42,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 cv chest 42");
  }
  // Main Scenario 013 Chapter 10 Pervasive Sorrow (live 2026-12-30): 26 discs, entry 54, boss 0 (Garland Lv 26); Tree Lv 20, Stalwart Lv 20, Gunner Lv 20, Wraith Lv 20; Emblems 11/44; chests 42/57.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,5,10,11,12,14,20,21,23,24,25,26,27,31,35,37,41,42,44,45,47,54,57}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000,0xC1400000); pos(2,0xC1200000,0xC1400000); pos(3,0xC0C00000,0xC1400000); pos(4,0xC0000000,0xC1400000);
    pos(5,0x40000000,0xC1400000); pos(10,0xC1900000,0xC1000000); pos(11,0xC1600000,0xC1000000); pos(12,0xC1200000,0xC1000000);
    pos(14,0xC0000000,0xC1000000); pos(20,0xC1900000,0xC0800000); pos(21,0xC1600000,0xC0800000); pos(23,0xC0C00000,0xC0800000);
    pos(24,0xC0000000,0xC0800000); pos(25,0x40000000,0xC0800000); pos(26,0x40C00000,0xC0800000); pos(27,0x41200000,0xC0800000);
    pos(31,0xC1600000,0x00000000); pos(35,0x40000000,0x00000000); pos(37,0x41200000,0x00000000); pos(41,0xC1600000,0x40800000);
    pos(42,0xC1200000,0x40800000); pos(44,0xC0000000,0x40800000); pos(45,0x40000000,0x40800000); pos(47,0x41200000,0x40800000);
    pos(54,0xC0000000,0x41000000); pos(57,0x41200000,0x41000000);
    model(0,13,0,"boss"); model(1,3,10,"enemy01"); model(2,11,11,"gimick_04"); model(3,3,24,"enemy00");
    model(4,3,41,"enemy03"); model(5,6,42,"tbox01"); model(6,11,44,"gimick_01"); model(7,3,47,"enemy02");
    model(8,6,57,"tbox02");
    clear(9);
    leave();
    enter(54,"On disc 54, the entry disc. Left: nothing. Right: nothing. Up: disc 44, empty. Down: nothing.","s13 ch10 pervasive sorrow entry");
    prompt(10,"Fallacious Tree \u2014 Lv 20. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 ps tree20");
    prompt(24,"False Stalwart \u2014 Lv 20. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 ps stalwart20");
    prompt(41,"Transient Gunner \u2014 Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 ps gunner20");
    prompt(47,"Counterfeit Wraith \u2014 Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch10 ps wraith20");
    prompt(0,"\?\?\? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch10 ps boss piece");
    prompt(42,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 ps chest 42");
    prompt(57,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch10 ps chest 57");
  }
  // Main Scenario 013 Chapter 6's Gateway of the Great Will and The Gateway of Wails
  // (live 2026-12-29): 17 discs with entry 40 and Stigma 4; and 18 discs with entry 17 and
  // the ??? piece on 40 as the finish (disc 10 an isolated piece tabled as a manikin).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,"s13 ch6 gw entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    // Gateway of the Great Will: entry 40 at (-18,4), Stigma 4 at (-2,-12).
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {4,12,13,14,20,22,24,30,31,32,34,40,42,44,45,50,51}) ram[0x08b82a30+8*g]=1;
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(20,0xC1900000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0);
    pos(34,0xC0000000u,0); pos(40,0xC1900000u,0x40800000u); pos(42,0xC1200000u,0x40800000u);
    pos(44,0xC0000000u,0x40800000u); pos(45,0x40000000u,0x40800000u); pos(50,0xC1900000u,0x41000000u);
    pos(51,0xC1600000u,0x41000000u);
    model(0,7,4,"step"); model(1,3,22,"enemy02"); model(2,3,24,"enemy04"); model(3,11,32,"gimick_01");
    model(4,3,42,"enemy01"); model(5,3,44,"enemy05"); model(6,6,45,"tbox01");
    clear(7);
    enter(40,"On disc 40, the entry disc. Left: nothing. Right: nothing. Up: disc 30, empty. Down: disc 50, empty.");
    prompt(22,"Delusory Dragoon \u2014 Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 gw dragoon11");
    prompt(24,"Fallacious Wanderer \u2014 Lv 18. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 gw wanderer18");
    prompt(42,"Capricious Reaper \u2014 Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 gw reaper18");
    prompt(44,"Counterfeit Youth \u2014 Lv 18. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 gw youth18");
    prompt(4,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 ch6 gw stigma");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 gw chest");
    // The Gateway of Wails: entry 17 at (10,-8), no Stigma, the ??? piece on 40 as the finish.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,10,12,14,15,16,17,22,23,24,26,30,31,32,34,40,42,43}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u); pos(16,0x40C00000u,0xC1000000u);
    pos(17,0x41200000u,0xC1000000u); pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u); pos(30,0xC1900000u,0);
    pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(34,0xC0000000u,0); pos(40,0xC1900000u,0x40800000u);
    pos(42,0xC1200000u,0x40800000u); pos(43,0xC0C00000u,0x40800000u);
    model(0,6,2,"tbox01"); model(1,3,10,"enemy03"); model(2,3,12,"enemy02"); model(3,3,14,"enemy00");
    model(4,3,30,"enemy06"); model(5,11,32,"gimick_01"); model(6,4,40,"step"); model(7,3,42,"enemy05");
    model(8,6,43,"tbox03");
    clear(9);
    enter(17,"On disc 17, the entry disc. Left: disc 16, empty. Right: nothing. Up: nothing. Down: nothing.");
    prompt(14,"Fallacious Wanderer \u2014 Lv 18. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 wails wanderer18");
    prompt(12,"Delusory Warlock \u2014 Lv 18. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 wails warlock18");
    prompt(30,"False Stalwart \u2014 Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 wails stalwart18");
    prompt(42,"Delusory Warlock \u2014 Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds. Engage / Cancel","s13 ch6 wails warlock11");
    prompt(40,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 ch6 wails finish");
    prompt(2,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 wails chest 2");
    prompt(43,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 ch6 wails chest 43");
    arrive(10,"On disc 10. Enemy manikin here. Left: nothing. Right: nothing. Up: nothing. Down: nothing.","s13 ch6 wails unreached piece on 10 a generic manikin");
    // The board waits in mode 0xa for Cross after the finish piece's victory (live after
    // Jecht, Ultimecia and the Emperor); the prompt is said once per board, and only after
    // 0xa has held for BOARD_EXIT_STABLE frames: entering a battle piece passes the mode
    // word through 0xa for a frame or two on the Scenario 013 Epilogue boards (live
    // 2026-12-29) and must not announce the exit then.
    ram[0x095cd0c0]=0xA;
    for (uint32_t f=0; f<8; f++) { a->on_frame(); CHECK(said.back()!="Gateway cleared. Cross to exit.","s13 exit prompt waits for a stable mode 0xa"); }
    ram[0x095cd0c0]=6; a->on_frame();   // transient: back to a normal mode
    ram[0x095cd0c0]=0xA;
    for (uint32_t f=0; f<11; f++) a->on_frame();
    CHECK(said.back()!="Gateway cleared. Cross to exit.","s13 exit prompt not said before the stability bound");
    a->on_frame(); a->on_frame();
    CHECK(said.back()=="Gateway cleared. Cross to exit.","s13 ch6 exit prompt on a stable mode 0xa");
    size_t n0=said.size(); a->on_frame();
    CHECK(said.size()==n0,"s13 ch6 exit prompt said once");
    ram[0x095cd0c0]=6; a->on_frame();
    leave();
  }
  // Main Scenario 013 Epilogue "Conclusion of the Cycle" boards (live 2026-12-29; addendum
  // 169): To a Foreign World (18 discs, entry 30, Stigma 38, late disc 34), Gateway of
  // Artificial Life and Inherited Memories (same disc fingerprints as the 012 Epilogue's
  // boards, so identified by piece models and listed before them) and Confinement and Flight
  // (17 discs, entry 30, Stigma 35, no twin).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto quiet=[&](int g,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; size_t n0=said.size(); a->on_frame(); CHECK(said.size()==n0,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    // To a Foreign World: entry 30 at (-18,0), Stigma 38 at (14,0), disc 34 late.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {4,24,26,30,31,32,33,35,36,37,38,43,46,52,53,55,64}) ram[0x08b82a30+8*g]=1;
    pos(4,0xC0000000u,0xC1400000u); pos(24,0xC0000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0); pos(37,0x41200000u,0);
    pos(38,0x41600000u,0); pos(43,0xC0C00000u,0x40800000u); pos(46,0x40C00000u,0x40800000u);
    pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u); pos(55,0x40000000u,0x41000000u);
    pos(64,0xC0000000u,0x41400000u);
    model(0,3,33,"enemy00"); model(1,3,46,"enemy05"); model(2,6,24,"tbox03"); model(3,7,38,"step");
    clear(4);
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 epi foreign entry");
    prompt(33,"Fallacious Tree \u2014 Lv 18. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi foreign tree18");
    prompt(46,"Counterfeit Wraith \u2014 Lv 23. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi foreign wraith23");
    prompt(24,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi foreign chest");
    prompt(38,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 epi foreign stigma");
    // Disc 34 is late: not on the board until its record turns on.
    arrive(35,"On disc 35. Left: nothing. Right: disc 36, empty. Up: nothing. Down: nothing.","s13 epi foreign late disc off");
    ram[0x08b82a30+8*34]=1;
    arrive(31,"On disc 31. Left: disc 30, the entry disc. Right: disc 32, empty. Up: nothing. Down: nothing.","s13 epi foreign late disc on: back to 31");
    arrive(35,"On disc 35. Left: disc 34, empty. Right: disc 36, empty. Up: nothing. Down: nothing.","s13 epi foreign late disc on");
    // Gateway of Artificial Life: entry 30 at (-18,0), Stigma 36 at (6,0). Shares the 012
    // board's discs; the signature (34 enemy09, 53 enemy08) picks this table.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,5,11,12,14,15,22,24,30,31,32,33,34,35,36,43,44,52,53,61}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u);
    pos(15,0x40000000u,0xC1000000u); pos(22,0xC1200000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u); pos(61,0xC1600000u,0x41400000u);
    model(0,11,33,"gimick_04"); model(1,3,34,"enemy09"); model(2,6,35,"tbox05");
    model(3,9,44,"asist"); model(4,6,52,"tbox02"); model(5,3,53,"enemy08");
    clear(6);
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 epi artlife entry");
    prompt(34,"Capricious Reaper \u2014 Lv 24. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi artlife reaper24");
    prompt(53,"Transient Witch \u2014 Lv 28. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi artlife witch28");
    prompt(35,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi artlife chest 35 not the 012 party prompt");
    prompt(52,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi artlife chest 52 not the 012 piece");
    prompt(44,"Kain \u2014 Assist Character. Engage / Cancel","s13 epi artlife kain");
    prompt(36,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 epi artlife stigma");
    arrive(43,"On disc 43. Left: nothing. Right: Kain on disc 44. Up: disc 33, empty. Down: Transient Witch on disc 53.","s13 epi artlife names come from the 013 table, not 012");
    // Boundary: a piece the game marks used up keeps its model record, so the board is still
    // the 013 def (the 012 twin must never speak on it) and the used piece holds no prompt.
    ram[PL0+0x24*1+2]=3; ram[PL0+0x24*1+4]=1;   // disc 34 fought
    quiet(34,"s13 epi artlife fought piece holds no prompt");
    prompt(53,"Transient Witch \u2014 Lv 28. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi artlife still the 013 def after 34 is used");
    ram[PL0+0x24*5+2]=3; ram[PL0+0x24*5+4]=1;   // disc 53 fought
    prompt(35,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi artlife still the 013 def with both sig pieces used");
    // Inherited Memories: entry 43 at (-6,4), Stigma 0 at (-18,-12). Shares the 012 board's
    // discs; the signature (35 enemy07, 34 gimick_01) picks this table.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,4,12,13,14,21,22,23,25,31,32,33,34,35,36,43,44,55}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(23,0xC0C00000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u);
    pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0);
    pos(35,0x40000000u,0); pos(36,0x40C00000u,0);
    pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(55,0x40000000u,0x41000000u);
    model(0,7,0,"step"); model(1,3,1,"pt1"); model(2,11,2,"gimick_07"); model(3,3,13,"enemy00");
    model(4,6,25,"tbox01"); model(5,11,34,"gimick_01"); model(6,3,35,"enemy07"); model(7,6,36,"Item02");
    model(8,9,44,"asist");
    clear(9);
    enter(43,"On disc 43, the entry disc. Left: nothing. Right: Kain on disc 44. Up: disc 33, empty. Down: nothing.","s13 epi inherited entry");
    prompt(0,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 epi inherited stigma");
    prompt(1,"Phantasmal Harlequin \u2014 Lv 24. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi inherited party24 not the 012 Lv 13 prompt");
    prompt(13,"Ephemeral Summoner \u2014 Lv 28. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi inherited summoner28 not the 012 Lv 13 prompt");
    prompt(35,"Counterfeit Wraith \u2014 Lv 38. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi inherited wraith38 not the 012 party prompt");
    prompt(25,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi inherited chest");
    arrive(12,"On disc 12. Left: nothing. Right: Ephemeral Summoner on disc 13. Up: disc 2, empty. Down: disc 22, empty.","s13 epi inherited 012 piece on 12 not named");
    ram[PL0+0x24*6+2]=3; ram[PL0+0x24*6+4]=1;   // disc 35 fought
    ram[PL0+0x24*5+2]=3; ram[PL0+0x24*5+4]=1;   // Emblem on 34 collected
    prompt(13,"Ephemeral Summoner \u2014 Lv 28. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi inherited still the 013 def after 35 and 34 are used");
    // Confinement and Flight: entry 30 at (-18,0), Stigma 35 at (2,0); no twin.
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {2,12,13,14,21,22,24,30,31,32,33,34,35,41,42,52,62}) ram[0x08b82a30+8*g]=1;
    pos(2,0xC1200000u,0xC1400000u); pos(12,0xC1200000u,0xC1000000u); pos(13,0xC0C00000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(21,0xC1600000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0);
    pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(42,0xC1200000u,0x40800000u);
    pos(52,0xC1200000u,0x41000000u); pos(62,0xC1200000u,0x41400000u);
    model(0,11,2,"Item00"); model(1,3,12,"pt1"); model(2,9,14,"asist"); model(3,11,22,"gimick_01");
    model(4,6,24,"tbox03"); model(5,3,32,"enemy00"); model(6,3,34,"enemy01"); model(7,11,42,"gimick_02");
    model(8,3,52,"enemy02"); model(9,6,62,"tbox01");
    clear(10);
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s13 epi confinement entry");
    prompt(12,"Counterfeit Wraith \u2014 Lv 31. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi confinement wraith31");
    prompt(32,"Phantasmal Girl \u2014 Lv 37. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi confinement girl37");
    prompt(34,"Fallacious Wanderer \u2014 Lv 37. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi confinement wanderer37");
    prompt(52,"Delusory Warlock \u2014 Lv 41. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi confinement warlock41");
    prompt(24,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi confinement chest 24");
    prompt(62,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi confinement chest 62");
    prompt(35,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s13 epi confinement stigma");
    // Refusal: with the entry off its measured spot the board is not the tabled one; the
    // generic reader speaks the discs and names no table piece (32's prompt is silent), so
    // no label is invented on a board whose identity did not match.
    leave();
    pos(30,0x40000000u,0);   // entry where the table does not place it
    enter(30,"On disc 30, the entry disc. Left: piece on disc 34. Right: nothing. Up: nothing. Down: nothing.","s13 epi confinement identity mismatch falls back to generic");
    quiet(32,"s13 epi confinement generic board names no piece at 32");
    arrive(12,"On disc 12. Piece here. Left: nothing. Right: disc 13, empty. Up: disc 2, empty. Down: disc 22, empty.","s13 epi confinement generic arrival invents no piece");
    leave();
  }
  // Scenario 013 Epilogue final four (live 2026-12-30): Gateway of Infernos (18 discs,
  // entry 4 at (-2,-12), finish Golbez Lv 39 on 10 at (-18,-8); no twin).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto quiet=[&](int g,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; size_t n0=said.size(); a->on_frame(); CHECK(said.size()==n0,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {3,4,5,10,11,12,13,14,15,16,21,23,24,32,33,34,35,45}) ram[0x08b82a30+8*g]=1;
    pos(3,0xC0C00000u,0xC1400000u); pos(4,0xC0000000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0); pos(34,0xC0000000u,0); pos(35,0x40000000u,0);
    pos(45,0x40000000u,0x40800000u);
    model(0,3,11,"enemy02"); model(1,11,12,"gimick_01"); model(2,3,13,"enemy01");
    model(3,3,15,"enemy00"); model(4,6,16,"tbox01"); model(5,9,21,"asist");
    model(6,11,23,"gimick_02"); model(7,3,32,"enemy04"); model(8,11,34,"gimick_03");
    model(9,3,35,"enemy05"); model(10,4,10,"step"); model(11,6,45,"tbox02");
    clear(12);
    enter(4,"On disc 4, the entry disc. Left: disc 3, empty. Right: disc 5, empty. Up: nothing. Down: disc 14, empty.","s13 epi infernos entry");
    prompt(11,"Ephemeral Phantom \u2014 Lv 37. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos phantom37");
    prompt(13,"Capricious Reaper \u2014 Lv 31. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos reaper31");
    prompt(15,"Fallacious Tree \u2014 Lv 42. Battle stage: Pandaemonium. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos tree42");
    prompt(32,"Counterfeit Youth \u2014 Lv 37. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos youth37");
    prompt(35,"Delusory Knight \u2014 Lv 37. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos knight37");
    prompt(10,"Golbez \u2014 Lv 39. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos golbez39 finish");
    prompt(16,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi infernos chest 16");
    prompt(45,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi infernos chest 45");
    quiet(21,"s13 epi infernos assist disc is named live, silent without the pak");
    arrive(14,"On disc 14. Left: Capricious Reaper on disc 13. Right: Fallacious Tree on disc 15. Up: disc 4, the entry disc. Down: disc 24, empty.","s13 epi infernos names the neighbours");
    ram[PL0+0x24*0+2]=3; ram[PL0+0x24*0+4]=1;   // Ephemeral Phantom on 11 fought
    quiet(11,"s13 epi infernos fought piece holds no prompt");
    prompt(13,"Capricious Reaper \u2014 Lv 31. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 seconds. Engage / Cancel","s13 epi infernos table holds after a fight");
    leave();
    pos(4,0x40000000u,0);
    enter(4,"On disc 4, the entry disc. Left: disc 34, empty. Right: nothing. Up: nothing. Down: disc 45, empty.","s13 epi infernos identity mismatch falls back to generic");
    quiet(13,"s13 epi infernos generic board names no piece");
    leave();
  }
  // Scenario 013 Epilogue: Pervasive Sorrow (live 2026-12-30; 25 discs, entry 54 at
  // (-2,8), finish The Emperor Lv 45 on 0 at (-18,-12); no twin).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto quiet=[&](int g,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; size_t n0=said.size(); a->on_frame(); CHECK(said.size()==n0,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,2,3,4,10,11,12,14,20,21,23,24,25,26,27,31,35,37,41,42,44,45,47,54,57}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u);
    pos(12,0xC1200000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u);
    pos(20,0xC1900000u,0xC0800000u); pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u);
    pos(27,0x41200000u,0xC0800000u);
    pos(31,0xC1600000u,0); pos(35,0x40000000u,0); pos(37,0x41200000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(42,0xC1200000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(45,0x40000000u,0x40800000u); pos(47,0x41200000u,0x40800000u);
    pos(54,0xC0000000u,0x41000000u); pos(57,0x41200000u,0x41000000u);
    model(0,4,0,"boss"); model(1,6,3,"tbox03"); model(2,5,4,"pt01"); model(3,11,14,"gimick_03");
    model(4,9,20,"asist"); model(5,3,23,"enemy04"); model(6,3,41,"enemy03"); model(7,6,42,"tbox01");
    model(8,11,45,"gimick_02"); model(9,3,47,"enemy02"); model(10,6,57,"tbox02");
    clear(11);
    enter(54,"On disc 54, the entry disc. Left: nothing. Right: nothing. Up: disc 44, empty. Down: nothing.","s13 epi pervasive entry");
    prompt(0,"The Emperor \u2014 Lv 45. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive emperor45 finish");
    prompt(4,"Transient Witch \u2014 Lv 31. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive party first foe witch31");
    prompt(23,"Imitation Liegeman \u2014 Lv 37. Battle stage: Crystal World. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive liegeman37");
    prompt(41,"Phantasmal Harlequin \u2014 Lv 44. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive harlequin44");
    prompt(47,"False Hero \u2014 Lv 37. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive hero37");
    prompt(3,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi pervasive chest 3");
    arrive(24,"On disc 24. Left: Imitation Liegeman on disc 23. Right: disc 25, empty. Up: disc 14, empty. Down: nothing.","s13 epi pervasive names the neighbours");
    ram[PL0+0x24*5+2]=3; ram[PL0+0x24*5+4]=1;   // Liegeman on 23 fought
    quiet(23,"s13 epi pervasive fought piece holds no prompt");
    prompt(41,"Phantasmal Harlequin \u2014 Lv 44. Battle stage: Planet's Core. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi pervasive table holds after a fight");
    leave();
  }
  // Scenario 013 Epilogue: Solitary Salvation (live 2026-12-30; 39 discs, entry 30 at
  // (-18,0), finish Garland Lv 48 on 39 at (18,0); no twin).
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto quiet=[&](int g,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; size_t n0=said.size(); a->on_frame(); CHECK(said.size()==n0,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,4,5,6,8,11,12,16,17,18,20,22,23,24,25,26,28,30,31,32,33,34,38,39,40,42,48,50,54,60,61,62,63,64,65,67,68}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(4,0xC0000000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u); pos(6,0x40C00000u,0xC1400000u);
    pos(8,0x41600000u,0xC1400000u);
    pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u); pos(17,0x41200000u,0xC1000000u); pos(18,0x41600000u,0xC1000000u);
    pos(20,0xC1900000u,0xC0800000u); pos(22,0xC1200000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u);
    pos(24,0xC0000000u,0xC0800000u); pos(25,0x40000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u);
    pos(28,0x41600000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(38,0x41600000u,0); pos(39,0x41900000u,0);
    pos(40,0xC1900000u,0x40800000u); pos(42,0xC1200000u,0x40800000u); pos(48,0x41600000u,0x40800000u);
    pos(50,0xC1900000u,0x41000000u); pos(54,0xC0000000u,0x41000000u);
    pos(60,0xC1900000u,0x41400000u); pos(61,0xC1600000u,0x41400000u); pos(62,0xC1200000u,0x41400000u);
    pos(63,0xC0C00000u,0x41400000u); pos(64,0xC0000000u,0x41400000u); pos(65,0x40000000u,0x41400000u);
    pos(67,0x41200000u,0x41400000u); pos(68,0x41600000u,0x41400000u);
    model(0,6,4,"tbox02"); model(1,3,6,"enemy09"); model(2,6,12,"tbox05"); model(3,6,20,"tbox06");
    model(4,3,22,"enemy08"); model(5,9,23,"asist"); model(6,6,31,"tbox07"); model(7,11,33,"gimick_02");
    model(8,5,34,"pt01"); model(9,4,39,"step"); model(10,6,40,"tbox08"); model(11,6,54,"tbox04");
    model(12,3,60,"enemy07"); model(13,6,65,"Item02");
    clear(14);
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: chest on disc 31. Up: chest on disc 20. Down: chest on disc 40.","s13 epi solitary entry");
    prompt(39,"Garland \u2014 Lv 48. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary garland48 finish");
    prompt(34,"Imitation Despot \u2014 Lv 37. Battle stage: Pandaemonium. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary party first foe despot37");
    prompt(6,"Ephemeral Phantom \u2014 Lv 46. Battle stage: World of Darkness. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary phantom46");
    prompt(22,"Imaginary Champion \u2014 Lv 46. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary champion46");
    prompt(60,"Capricious Reaper \u2014 Lv 46. Battle stage: The Rift. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary reaper46");
    quiet(23,"s13 epi solitary assist disc is named live, silent without the pak");
    prompt(4,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi solitary chest 4");
    arrive(33,"On disc 33. Left: disc 32, empty. Right: Imitation Despot on disc 34. Up: disc 23, empty. Down: nothing.","s13 epi solitary names the neighbours");
    ram[PL0+0x24*1+2]=3; ram[PL0+0x24*1+4]=1;   // Ephemeral Phantom on 6 fought
    quiet(6,"s13 epi solitary fought piece holds no prompt");
    prompt(22,"Imaginary Champion \u2014 Lv 46. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds. Engage / Cancel","s13 epi solitary table holds after a fight");
    leave();
  }
  // Scenario 013 Epilogue: Edge of Discord floors 1-3 (live 2026-12-30). Floor 1: 36 discs,
  // entry 54 at (-2,8), Stigma on 14 at (-2,-8) moves to the next floor. Floor 2: 45 discs,
  // entry 64 at (-2,12), Stigma 14. Floor 3: 35 discs, entry 54, the ??? piece on 24 is Chaos.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u;
    auto model=[&](int i,int type,int grid,const char* md){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=1; ram[r+4]=2; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=0xffffu; ram[d+0x3c]=0xffffu; };
    auto clear=[&](int n){ for (int i=n;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; } };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
      CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto quiet=[&](int g,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; size_t n0=said.size(); a->on_frame(); CHECK(said.size()==n0,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto pos=[&](int g,uint32_t x,uint32_t z){ ram[0x095cd570+0x40*g]=x; ram[0x095cd570+0x40*g+8]=z; };
    leave();
    // Floor 1
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,3,5,7,10,12,13,14,15,16,19,21,23,24,25,27,30,31,32,33,34,35,36,37,38,41,44,45,47,52,53,54,55,56,58,64}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(7,0x41200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u); pos(19,0x41900000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(25,0x40000000u,0xC0800000u); pos(27,0x41200000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0); pos(37,0x41200000u,0); pos(38,0x41600000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(45,0x40000000u,0x40800000u);
    pos(47,0x41200000u,0x40800000u); pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u);
    pos(54,0xC0000000u,0x41000000u); pos(55,0x40000000u,0x41000000u); pos(56,0x40C00000u,0x41000000u);
    pos(58,0x41600000u,0x41000000u); pos(64,0xC0000000u,0x41400000u);
    model(0,3,13,"enemy02"); model(1,7,14,"step"); model(2,3,15,"enemy03"); model(3,6,24,"tbox01");
    model(4,3,32,"enemy00"); model(5,3,36,"enemy01"); model(6,9,45,"asist");
    clear(7);
    enter(54,"On disc 54, the entry disc. Left: disc 53, empty. Right: disc 55, empty. Up: disc 44, empty. Down: disc 64, empty.","s13 epi edge f1 entry");
    prompt(13,"False Hero \u2014 Lv 41. Battle stage: Old Chaos Shrine. KP chance: Win battle. Engage / Cancel","s13 epi edge f1 hero41");
    prompt(15,"Ephemeral Summoner \u2014 Lv 40. Battle stage: Dream's End. KP chance: Win battle. Engage / Cancel","s13 epi edge f1 summoner40");
    prompt(32,"Imitation Liegeman \u2014 Lv 41. Battle stage: Pandaemonium. KP chance: Win battle. Engage / Cancel","s13 epi edge f1 liegeman41");
    prompt(36,"Fleeting Flash \u2014 Lv 39. Battle stage: Orphan's Cradle. KP chance: Win battle. Engage / Cancel","s13 epi edge f1 flash39");
    prompt(14,"Stigma of Chaos \u2014 Engaging this piece moves to the next floor. Engage / Cancel","s13 epi edge f1 stigma moves to the next floor");
    prompt(24,"Treasure Chest \u2014 Contains helpful items. Engage / Cancel","s13 epi edge f1 chest");
    arrive(34,"On disc 34. Left: disc 33, empty. Right: disc 35, empty. Up: chest on disc 24. Down: disc 44, empty.","s13 epi edge f1 names the neighbours");
    leave();
    // Floor 2
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {0,1,2,3,5,6,7,8,10,11,12,14,17,21,23,24,25,26,27,28,30,31,32,33,34,35,37,41,43,44,45,48,50,53,54,55,57,58,60,61,62,64,66,67,68}) ram[0x08b82a30+8*g]=1;
    pos(0,0xC1900000u,0xC1400000u); pos(1,0xC1600000u,0xC1400000u); pos(2,0xC1200000u,0xC1400000u);
    pos(3,0xC0C00000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u); pos(6,0x40C00000u,0xC1400000u);
    pos(7,0x41200000u,0xC1400000u); pos(8,0x41600000u,0xC1400000u);
    pos(10,0xC1900000u,0xC1000000u); pos(11,0xC1600000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(14,0xC0000000u,0xC1000000u); pos(17,0x41200000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(25,0x40000000u,0xC0800000u); pos(26,0x40C00000u,0xC0800000u); pos(27,0x41200000u,0xC0800000u);
    pos(28,0x41600000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(37,0x41200000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(43,0xC0C00000u,0x40800000u); pos(44,0xC0000000u,0x40800000u);
    pos(45,0x40000000u,0x40800000u); pos(48,0x41600000u,0x40800000u);
    pos(50,0xC1900000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u); pos(54,0xC0000000u,0x41000000u);
    pos(55,0x40000000u,0x41000000u); pos(57,0x41200000u,0x41000000u); pos(58,0x41600000u,0x41000000u);
    pos(60,0xC1900000u,0x41400000u); pos(61,0xC1600000u,0x41400000u); pos(62,0xC1200000u,0x41400000u);
    pos(64,0xC0000000u,0x41400000u); pos(66,0x40C00000u,0x41400000u); pos(67,0x41200000u,0x41400000u); pos(68,0x41600000u,0x41400000u);
    model(0,6,7,"Item01"); model(1,6,11,"Item00"); model(2,7,14,"step"); model(3,9,23,"asist");
    model(4,3,25,"enemy03"); model(5,11,26,"gimick_02"); model(6,3,27,"enemy05"); model(7,3,31,"enemy04");
    model(8,11,32,"gimick_01"); model(9,3,33,"enemy02"); model(10,3,45,"enemy01"); model(11,3,53,"enemy00");
    clear(12);
    enter(64,"On disc 64, the entry disc. Left: nothing. Right: nothing. Up: disc 54, empty. Down: nothing.","s13 epi edge f2 entry");
    prompt(25,"Transient Lion \u2014 Lv 43. Battle stage: Ultimecia's Castle. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 lion43");
    prompt(27,"Capricious Thief \u2014 Lv 43. Battle stage: M.S. Prima Vista. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 thief43");
    prompt(31,"Imitation Liegeman \u2014 Lv 41. Battle stage: Pandaemonium. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 liegeman41");
    prompt(33,"Imaginary Soldier \u2014 Lv 43. Battle stage: Planet's Core. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 soldier43");
    prompt(45,"Delusory Knight \u2014 Lv 42. Battle stage: Lunar Subterrane. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 knight42");
    prompt(53,"Delusory Dragoon \u2014 Lv 39. Battle stage: Lunar Subterrane. KP chance: Win battle. Engage / Cancel","s13 epi edge f2 dragoon39");
    prompt(14,"Stigma of Chaos \u2014 Engaging this piece moves to the next floor. Engage / Cancel","s13 epi edge f2 stigma moves to the next floor");
    leave();
    // Floor 3
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,3,5,7,10,12,13,14,15,16,19,21,23,24,25,27,30,31,32,33,34,35,36,37,38,41,44,47,52,53,54,55,56,58,64}) ram[0x08b82a30+8*g]=1;
    pos(1,0xC1600000u,0xC1400000u); pos(3,0xC0C00000u,0xC1400000u); pos(5,0x40000000u,0xC1400000u);
    pos(7,0x41200000u,0xC1400000u); pos(10,0xC1900000u,0xC1000000u); pos(12,0xC1200000u,0xC1000000u);
    pos(13,0xC0C00000u,0xC1000000u); pos(14,0xC0000000u,0xC1000000u); pos(15,0x40000000u,0xC1000000u);
    pos(16,0x40C00000u,0xC1000000u); pos(19,0x41900000u,0xC1000000u);
    pos(21,0xC1600000u,0xC0800000u); pos(23,0xC0C00000u,0xC0800000u); pos(24,0xC0000000u,0xC0800000u);
    pos(25,0x40000000u,0xC0800000u); pos(27,0x41200000u,0xC0800000u);
    pos(30,0xC1900000u,0); pos(31,0xC1600000u,0); pos(32,0xC1200000u,0); pos(33,0xC0C00000u,0);
    pos(34,0xC0000000u,0); pos(35,0x40000000u,0); pos(36,0x40C00000u,0); pos(37,0x41200000u,0); pos(38,0x41600000u,0);
    pos(41,0xC1600000u,0x40800000u); pos(44,0xC0000000u,0x40800000u); pos(47,0x41200000u,0x40800000u);
    pos(52,0xC1200000u,0x41000000u); pos(53,0xC0C00000u,0x41000000u); pos(54,0xC0000000u,0x41000000u);
    pos(55,0x40000000u,0x41000000u); pos(56,0x40C00000u,0x41000000u); pos(58,0x41600000u,0x41000000u);
    pos(64,0xC0000000u,0x41400000u);
    model(0,11,23,"gimick_02"); model(1,13,24,"boss"); model(2,11,25,"gimick_04"); model(3,11,34,"gimick_01");
    model(4,9,35,"asist"); model(5,6,52,"Item00"); model(6,6,56,"Item01");
    clear(7);
    enter(54,"On disc 54, the entry disc. Left: disc 53, empty. Right: disc 55, empty. Up: disc 44, empty. Down: disc 64, empty.","s13 epi edge f3 entry");
    prompt(24,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s13 epi edge f3 chaos is the ??? piece");
    arrive(34,"On disc 34. Left: disc 33, empty. Right: disc 35, empty. Up: ??? on disc 24. Down: disc 44, empty.","s13 epi edge f3 arrival names the ??? piece");
    leave();
  }
  // Session 46: Hidden Darkness is NOT tabled -- its Chapter 6 instance
  // shares this fingerprint with different pieces, so the board must be
  // announced generically, pieces never named.
  ram[0x08b83714+0x68]=2; a->on_frame();
  for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
  for (int g : {0,3,4,10,11,12,13,14,20,21,22,23,24,32,33,34,35,36}) ram[0x08b82a30+8*g]=1;
  ram[0x095cd570+0x40*23]=0xC0C00000u; ram[0x095cd570+0x40*23+8]=0xC0800000u;
  ram[0x095cd570+0x40*22]=0xC1200000u; ram[0x095cd570+0x40*22+8]=0xC0800000u;
  ram[0x095cd570+0x40*24]=0xC0000000u; ram[0x095cd570+0x40*24+8]=0xC0800000u;
  ram[0x095cd570+0x40*13]=0xC0C00000u; ram[0x095cd570+0x40*13+8]=0xC1000000u;
  ram[0x095cd570+0x40*33]=0xC0C00000u; ram[0x095cd570+0x40*33+8]=0x00000000u;
  ram[0x08b82a24]=23; ram[0x095d123c]=0x08b82a30u+8u*23u; ram[0x095cd410]=0x08b82a30u+8u*23u; ram[0x095cd41c]=0xFFFFFFFFu;
  ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()=="On disc 23, the entry disc. Left: disc 22, empty. Right: disc 24, empty. Up: disc 13, empty. Down: disc 33, empty.","hidden darkness stays generic");
  // Addendum 58: battle HUD reader. The container sits in the heap (found by its class word,
  // a bounded slice per frame); offsets as measured on the tutorial fights.
  ram[0x08b83714+0x68]=2; a->on_frame();   // off the board
  const uint32_t C=0x0969D680u;
  auto hud=[&](int oh,int ob,int fh,int fb,int pool){ ram[C]=0x089DF4B8u; ram[C+0x54]=0x089E05F0u; ram[C+0xA8]=0x089E05F0u;
    ram[C+0x9C]=1; ram[C+0xF0]=2; ram[C+0x08]=ob; ram[C+0x10]=fh; ram[C+0x5C]=fb; ram[C+0x64]=oh; ram[C+0xB0]=pool; };
  auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
  auto snap=[&](){ oga::CueSnapshot cs; cs.battle=true; cs.foe_beep=true; a->cue_snapshot(&cs); return cs; };
  hud(1000,73,338,117,133);
  k=said.size(); run(40); CHECK(said.size()==k,"no battle overlay: silent");
  CHECK(!snap().battle,"no overlay: snapshot not in battle");
  ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u;   // OVL_BATTLE_APP resident
  run(40); CHECK(said.size()==k,"fight joined: primed silently");
  CHECK(snap().battle,"snapshot in battle");
  a->command(oga::Command::WhereAmI); CHECK(said.back()=="Your HP 1000, Bravery 73. Foe HP 338, Bravery 117. Stage Bravery 133.","battle where");
  k=said.size(); ram[C+0x10]=255; run(3); CHECK(said.size()==k,"hit not spoken while settling");
  run(10); CHECK(said.size()==k+1 && said.back()=="Foe health 75 percent.","foe 75");
  { oga::CueSnapshot cs=snap(); CHECK(cs.foe_beep && !cs.own_beep && cs.foe_beep_pan>0.7f && cs.foe_beep_hz>300.0f && cs.foe_beep_hz<1200.0f,"foe beep right, mid pitch");
    CHECK(!snap().foe_beep,"beep is one-shot"); }
  k=said.size(); ram[C+0x10]=200; run(1); ram[C+0x10]=157; run(12);
  CHECK(said.size()==k+1 && said.back()=="Foe health 50 percent.","stepped drain: one line");
  k=said.size(); ram[C+0x10]=27; run(12); CHECK(said.size()==k+1 && said.back()=="Foe nearly gone.","foe nearly gone skips 25");
  k=said.size(); ram[C+0x64]=400; run(12); CHECK(said.size()==k+1 && said.back()=="Your health 50 percent.","own 50 (skips 75)");
  { oga::CueSnapshot cs=snap(); CHECK(cs.own_beep && cs.own_beep_pan<-0.7f && cs.own_beep_hz>200.0f && cs.own_beep_hz<800.0f,"own beep left"); }
  k=said.size(); ram[C+0x64]=450; run(12); ram[C+0x64]=420; run(12); CHECK(said.size()==k,"small heal does not re-arm");
  CHECK(snap().own_beep,"own hit still beeps");
  ram[C+0x64]=600; run(12); ram[C+0x64]=450; run(12); CHECK(said.size()==k+1 && said.back()=="Your health 50 percent.","heal to 60 re-arms 50");
  k=said.size(); ram[C+0x5C]=0; ram[C+0xB0]=0; ram[C+0x08]=206; run(1); CHECK(said.size()==k+1 && said.back()=="Foe broken.","foe broken");
  ram[C+0xB0]=133; ram[C+0x5C]=40; run(2);
  k=said.size(); ram[C+0x08]=0; ram[C+0xB0]=0; ram[C+0x5C]=173; run(1); CHECK(said.size()==k+1 && said.back()=="You're broken.","you're broken");
  k=said.size(); ram[C+0x10]=0; run(12); CHECK(said.size()==k,"killing blow silent");
  CHECK(!snap().battle,"fight over: snapshot out of battle");
  ram[C+0x64]=0; run(5);
  hud(1000,0,500,0,100); run(12); CHECK(said.size()==k,"next fight primes silently");
  ram[C+0xF0]=3; run(12); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP",0)!=0,"bad widget index: not a fight");
  ram[C+0xF0]=2;
  // Overlay unloads while the container's heap words survive: the cached HUD must not keep the
  // finished fight live (no battle Where Am I, no battle snapshot).
  hud(1000,0,500,0,100); run(140); CHECK(snap().battle,"live again before unload (re-found within one sweep)");
  ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; run(2);
  CHECK(!snap().battle,"overlay gone: cached HUD dropped");
  a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP",0)!=0,"overlay gone: no battle where");
  // Through the real announce queue: a BREAK and both sides' milestones landing together must
  // all be heard (one shared group let one replace or suppress another, never retried).
  { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
    oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
    h.announce_q=Q; h.now_ms=0;
    auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
    ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u;
    hud(1000,100,500,50,133); qrun(140); qsaid.clear();
    ram[C+0x5C]=0; ram[C+0xB0]=0; ram[C+0x08]=233; ram[C+0x10]=200; ram[C+0x64]=400;
    qrun(400);
    auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
    CHECK(heard("Foe broken."),"queue: break heard");
    CHECK(heard("Your health 50 percent."),"queue: own milestone heard");
    CHECK(heard("Foe health 50 percent."),"queue: foe milestone heard");
    CHECK(qsaid.size()==3,"queue: nothing else");
    h.announce_q=nullptr; oga::announce_destroy(Q); }
  ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; ram[C]=0; run(2);
  // Addendum 63: the battle's message line. The manager sits after two overlay code words; its
  // table's strings are glyph numbers (digits 0x56, capitals 0x60, lower case 0x7A, two-byte
  // glyphs at 0x80 and above), 1E 00 01 id a button picture, 10 + 5 bytes a colour.
  { const uint32_t M=0x0969E038u, T=0x096A0000u;
    std::vector<std::vector<uint8_t>> lines;
    auto glyphs=[&](std::vector<uint8_t>& v,const char* s){ for(;*s;s++){ uint32_t g; char c=*s;
        if(c==' '){ v.push_back(0x20); continue; }
        if(c>='0'&&c<='9') g=0x56+(c-'0'); else if(c>='A'&&c<='Z') g=0x60+(c-'A'); else if(c>='a'&&c<='z') g=0x7A+(c-'a');
        else if(c=='!') g=0x12D; else if(c==':') g=0x139; else if(c=='+') g=0x134; else if(c=='\'') g=0x131; else if(c=='-') g=0x159; else g=0x200;
        if(g<0x80) v.push_back((uint8_t)g); else { v.push_back((uint8_t)(0x80|(g&0x7F))); v.push_back((uint8_t)(g>>7)); } } };
    auto icon=[&](std::vector<uint8_t>& v,uint8_t id){ v.push_back(0x1E); v.push_back(0); v.push_back(1); v.push_back(id); };
    auto colour=[&](std::vector<uint8_t>& v){ uint8_t c[]={0x10,0x00,0x81,0x81,0x01,0xFF}; v.insert(v.end(),c,c+6); };
    auto endcol=[&](std::vector<uint8_t>& v){ v.push_back(0x1B); v.push_back(0); };
    auto start=[&](){ return std::vector<uint8_t>{0x1C,0x00}; };
    { auto v=start(); glyphs(v,"Near death!"); v.push_back(0); lines.push_back(v); }                       // 0
    { auto v=start(); glyphs(v,"Press "); icon(v,0x2D); glyphs(v," while holding "); icon(v,0x2C);
      glyphs(v," to "); colour(v); glyphs(v,"Change Paradigms"); endcol(v); glyphs(v,"!"); v.push_back(0); lines.push_back(v); } // 1
    { auto v=start(); icon(v,0x31); glyphs(v,": Aerial Recovery"); v.push_back(0); lines.push_back(v); }    // 2
    { auto v=start(); icon(v,0x2D); glyphs(v,"+"); icon(v,0x30); glyphs(v,": Enter "); colour(v); glyphs(v,"EX Mode"); endcol(v); v.push_back(0); lines.push_back(v); } // 3
    { auto v=start(); icon(v,0x1F); glyphs(v,"Bravery reduced by 1000!"); v.push_back(0); lines.push_back(v); } // 4
    { auto v=start(); icon(v,0x1F); glyphs(v,"Foe can't see bravery!"); v.push_back(0); lines.push_back(v); }  // 5
    { auto v=start(); glyphs(v,"Received "); icon(v,0x21); v.push_back(0x13); v.push_back(0); glyphs(v,"!"); v.push_back(0); lines.push_back(v); } // 6
    { std::vector<uint8_t> v{0x50,0x5A,0x4F,0x02}; lines.push_back(v); }                                    // 7: not a line
    { auto v=start(); icon(v,0x01); glyphs(v,"Auto-chase initialized"); v.push_back(0); lines.push_back(v); } // 8
    { auto v=start(); icon(v,0x21); v.push_back(0x13); v.push_back(0); glyphs(v," bonus!"); v.push_back(0); lines.push_back(v); } // 9
    for(uint8_t r=0x0D;r<=0x11;r++){ auto v=start(); icon(v,r); glyphs(v," accessory created!"); v.push_back(0); lines.push_back(v); } // 10 to 14: the ranks' stars (addendum 126)
    const uint32_t count=(uint32_t)lines.size();
    ram[T]=count; uint32_t off=0x80;  // strings from T+0x100 (offsets count halfwords)
    for(uint32_t i=0;i<count;i++){ ram[T+2+2*i]=off; uint32_t a=T+2*off; ram[a]=(uint32_t)lines[i].size();
      for(size_t j=0;j<lines[i].size();j++) ram[a+2+(uint32_t)j]=lines[i][j]; off+=(uint32_t)(lines[i].size()+3)/2+1; }
    ram[M-0x14]=0x089E2A48u; ram[M-0x0C]=0x089E2210u; ram[M]=count; ram[M+4]=T;
    auto slot=[&](int i,int line){ uint32_t s=M+0x9C+0x78u*(uint32_t)i; ram[s+0x3C]=M; ram[s+0x08]=line>=0?1u:0u; ram[s+0x48]=(uint32_t)line; };
    for(int i=0;i<16;i++) slot(i,-1);
    slot(0,1);
    k=said.size(); run(40); CHECK(said.size()==k,"battle line: no overlay, silent");
    ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u;
    run(40); CHECK(said.size()==k+1 && said.back()=="Press R while holding L to Change Paradigms!","battle line: paradigm hint read (found by scan)");
    run(20); CHECK(said.size()==k+1,"battle line: a line staying up is not repeated");
    slot(1,2); run(1); CHECK(said.back()=="Cross: Aerial Recovery","battle line: button prompt");
    slot(1,-1); run(12); slot(1,2); run(1); CHECK(said.size()==k+3 && said.back()=="Cross: Aerial Recovery","battle line: shown again after its slot freed");
    // Addendum 132: the game drops a line for a couple of frames and puts it back, often in
    // another slot, whenever another line comes or goes. That is the same line still up.
    slot(1,-1); run(2); slot(4,2); run(1); CHECK(said.size()==k+3,"battle line: back in another slot within a few frames, not repeated");
    slot(4,-1); run(8); slot(1,2); run(1); CHECK(said.size()==k+3,"battle line: back after exactly the window, not repeated");
    slot(1,-1); run(9); slot(1,2); run(1); CHECK(said.size()==k+4 && said.back()=="Cross: Aerial Recovery","battle line: back after the window, read again");
    slot(4,2); run(1); CHECK(said.size()==k+4,"battle line: the same line in a second slot while still up, not repeated");
    slot(4,-1); slot(1,-1); run(2); slot(3,0); run(1); CHECK(said.size()==k+5 && said.back()=="Near death!","battle line: a different line soon after is read");
    slot(3,5); run(1); CHECK(said.size()==k+6 && said.back()=="Foe can't see bravery!","battle line: a line taking another's slot is read");
    slot(5,0); run(1); CHECK(said.size()==k+6,"battle line: the line it pushed out, back in another slot, is not repeated");
    slot(3,-1); slot(5,-1); run(12);
    { uint32_t v7=M+0x9C+0x78u*7u+0x54, v9=M+0x9C+0x78u*9u+0x54;
      ram[v7]=50; slot(7,6); run(1); CHECK(said.back()=="Received EXP 50!","battle line: EXP read");
      slot(7,-1); run(2); ram[v9]=60; slot(9,6); run(1); CHECK(said.size()==k+8 && said.back()=="Received EXP 60!","battle line: the same line with a new value soon after is read");
      ram[v7]=60; slot(7,6); run(1); CHECK(said.size()==k+8,"battle line: the same line and value in a second slot, not repeated");
      slot(9,-1); slot(7,-1); run(2); slot(5,6); ram[M+0x9C+0x78u*5u+0x54]=60; run(1); CHECK(said.size()==k+8,"battle line: the same line and value back in a third slot, not repeated");
      slot(5,-1); ram[M+0x9C+0x78u*5u+0x54]=0; slot(9,6); run(1); CHECK(said.size()==k+8,"battle line: and back again in the first, not repeated");
      ram[v7]=70; slot(7,-1); run(1); slot(7,6); run(1); CHECK(said.size()==k+9 && said.back()=="Received EXP 70!","battle line: a new value in the slot it left is read");
      slot(7,-1); slot(9,-1); ram[v7]=0; ram[v9]=0; run(12); }
    slot(2,3); slot(5,4); run(1); CHECK(said.back()=="R + Square: Enter EX Mode Bravery reduced by 1000!","battle line: two at once go as one line; colour and status picture skipped");
    slot(6,5); run(1); CHECK(said.back()=="Foe can't see bravery!","battle line: apostrophe");
    // Addendum 91: the value the game fills in is the slot's +0x54, and picture 0x21 is the EXP badge.
    ram[M+0x9C+0x78u*7u+0x54]=147; slot(7,6); run(1); CHECK(said.back()=="Received EXP 147!","battle line: EXP badge and the slot's value read");
    slot(7,-1); run(1); ram[M+0x9C+0x78u*12u+0x54]=1326; slot(12,9); run(1); CHECK(said.back()=="EXP 1326 bonus!","battle line: value before a word");
    slot(12,-1); run(1); ram[M+0x9C+0x78u*12u+0x54]=0xFFFFFFF6u; slot(12,9); run(1); CHECK(said.back()=="EXP -10 bonus!","battle line: value read signed");
    slot(12,-1); ram[M+0x9C+0x78u*12u+0x54]=0; run(1);
    slot(8,8); run(1); CHECK(said.back()=="Auto-chase initialized","battle line: dash");
    { const char* rk[]={"Star rank accessory created!","A rank accessory created!","B rank accessory created!","C rank accessory created!","accessory created!"};
      for(int r=0;r<5;r++){ slot(14,10+r); run(1); CHECK(said.back()==rk[r],"battle line: an accessory created, with its rank's star"); slot(14,-1); run(1); } }
    k=said.size(); slot(9,7); slot(10,count+3); run(2); CHECK(said.size()==k,"battle line: a non-line and an out-of-range number stay silent");
    { uint32_t s=M+0x9C+0x78u*11u; ram[s+0x3C]=M+4; ram[s+0x08]=1; ram[s+0x48]=0; run(2); CHECK(said.size()==k,"battle line: slot not pointing back at the manager"); }
    hud(1000,73,338,117,133); run(140);
    a->command(oga::Command::WhereAmI);
    CHECK(said.back().rfind("Your HP 1000, Bravery 73. Foe HP 338, Bravery 117. Stage Bravery 133. Press R while holding L to Change Paradigms!",0)==0,"battle where: lines on screen follow the status");
    ram[M+0x9C+0x78u*13u+0x54]=147; slot(13,6); run(1); a->command(oga::Command::WhereAmI);
    CHECK(said.back().find("initialized Received EXP 147!")!=std::string::npos,"battle where: a line's value read too"); slot(13,-1); run(1);
    for(int i=1;i<16;i++) slot(i,-1);
    ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; run(2);
    k=said.size(); ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; run(140);
    CHECK(said.size()>k && said[k]=="Press R while holding L to Change Paradigms!","battle line: overlay reloaded, the hint is read again");
    // Through the real queue: the hint and a BREAK landing together are both heard.
    { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
      oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
      h.announce_q=Q; h.now_ms=0;
      auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
      hud(1000,100,500,50,133); qrun(10); qsaid.clear();
      ram[C+0x5C]=0; ram[C+0xB0]=0; ram[C+0x08]=233; slot(3,0); qrun(200);
      auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
      CHECK(heard("Foe broken.") && heard("Near death!"),"queue: battle line and BREAK both heard");
      h.announce_q=nullptr; oga::announce_destroy(Q); }
    for(int i=0;i<16;i++) slot(i,-1);
    ram[M-0x0C]=0; ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; ram[C]=0; run(2); }
  // Addendum 64: Lightning's Paradigm. Fighters at *(0x089D6A10)+0x38, the player's at
  // *(0x089D4958)+0x14; a stance table at fighter+0xD5C (count byte +2 = 3, mode byte +6 = 1)
  // and the current entry in the byte at fighter+0xD60 (0 Commando, 1 Ravager, 2 Medic).
  { const uint32_t L=0x08B87668u, P=0x08BAE9F0u, A=0x09749190u, B=0x09756A00u, T=0x09B695C8u;
    const std::string st="Your HP 1000, Bravery 73. Foe HP 338, Bravery 117. Stage Bravery 133.";
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    ram[0x089D6A10]=L; ram[L+0x38]=A; ram[L+0x3C]=B; ram[0x089D4958]=P; ram[P+0x14]=A;
    ram[T+2]=3; ram[T+6]=1; ram[A+0xD5C]=T; ram[B+0xD5C]=T; ram[A+0xD60]=0; ram[B+0xD60]=0;
    on(); hud(1000,73,338,117,133); k=said.size(); run(140); CHECK(said.size()==k,"paradigm: fight joined, both stances primed silently");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==st+" Paradigm Commando. Foe Paradigm Commando.","paradigm: where says both stances");
    k=said.size(); ram[A+0xD60]=1; run(5); CHECK(said.size()==k,"paradigm: not said before it settles");
    run(10); CHECK(said.size()==k+1 && said.back()=="Ravager","paradigm: own change");
    k=said.size(); ram[B+0xD60]=2; run(4); ram[B+0xD60]=0; run(4); ram[B+0xD60]=1; run(20);
    CHECK(said.size()==k+1 && said.back()=="Foe Ravager","paradigm: foe stepping through two stances is said once, where it lands");
    k=said.size(); ram[A+0xD60]=2; run(4); ram[A+0xD60]=1; run(20); CHECK(said.size()==k,"paradigm: a stance left before it settles is silent");
    ram[A+0xD60]=2; run(20); a->command(oga::Command::WhereAmI); CHECK(said.back()==st+" Paradigm Medic. Foe Paradigm Ravager.","paradigm: where after changes");
    // The player is whichever listed fighter the player word names.
    ram[P+0x14]=B; a->command(oga::Command::WhereAmI); CHECK(said.back()==st+" Paradigm Ravager. Foe Paradigm Medic.","paradigm: player is the second listed fighter");
    k=said.size(); ram[P+0x14]=0x09700000u; run(20); a->command(oga::Command::WhereAmI);
    CHECK(said.size()==k+1 && said.back()==st,"paradigm: player word naming neither fighter reads no stance");
    ram[P+0x14]=A; run(20);
    // A table of another shape (another fighter's stances) is not a Paradigm.
    k=said.size(); ram[B+0xD5C]=T+0x100; ram[T+0x102]=6; ram[T+0x106]=1; ram[B+0xD60]=4; run(20);
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()==st+" Paradigm Medic.","paradigm: another table shape is left out");
    k=said.size(); ram[B+0xD60]=0; run(20); CHECK(said.size()==k,"paradigm: changes on another table shape are silent");
    ram[T+0x106]=0; ram[T+0x102]=3; run(20); CHECK(said.size()==k,"paradigm: mode other than 1 is not a Paradigm");
    ram[B+0xD5C]=0x01000000u; run(20); CHECK(said.size()==k,"paradigm: table pointer out of range is silent");
    ram[B+0xD5C]=T; ram[B+0xD60]=0x80; run(20); CHECK(said.size()==k,"paradigm: negative entry is silent");
    ram[B+0xD60]=2; run(20); CHECK(said.size()==k+1 && said.back()=="Foe Medic","paradigm: foe readable again speaks a new stance");
    // A fight ending and the next one starting prime again: no stance is said on arrival.
    off(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Paradigm")==std::string::npos,"paradigm: overlay gone, no stance");
    k=said.size(); ram[A+0xD60]=0; ram[B+0xD60]=2; on(); run(140); CHECK(said.size()==k,"paradigm: next fight primes silently");
    // Through the real queue: a stance changed while a long line is speaking is still heard.
    { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=4000; cfg.est_ms_per_byte=1;
      oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
      h.announce_q=Q; h.now_ms=0;
      auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
      hud(1000,100,500,50,133); qrun(10); qsaid.clear();
      ram[C+0x5C]=0; ram[C+0xB0]=0; ram[C+0x08]=233; qrun(2);
      ram[A+0xD60]=1; ram[B+0xD60]=0; qrun(600);
      auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
      CHECK(heard("Foe broken.") && heard("Ravager") && heard("Foe Commando"),"queue: stances heard behind a long line");
      h.announce_q=nullptr; oga::announce_destroy(Q); }
    // Addendum 99: the EX gauge and EX Mode. Each fighter's live stats at *(fighter+0x52C): u16
    // damage +0x08, u16 max HP +0x0C, float gauge +0x18 (full 10000); EX Mode is bit 0x40000 of
    // fighter+0x5B0. Read only while max HP less damage is the HUD's HP for that side.
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      const uint32_t SA=0x09762250u, SB=0x09763070u;
      const std::string ws="Your HP 1000, Bravery 73, EX gauge 10 percent. Foe HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.";
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A;
      ram[A+0x52C]=SA; ram[SA+0x0C]=1000; ram[SA+0x08]=0; fl(SA+0x18,1000.0f); ram[A+0x5B0]=0x10035u;
      ram[B+0x52C]=SB; ram[SB+0x0C]=1428; ram[SB+0x08]=1090; fl(SB+0x18,4567.0f); ram[B+0x5B0]=0x10031u;
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"ex: fight joined, primed silently");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==ws,"ex: where gives both gauges");
      k=said.size(); fl(SB+0x18,10000.0f); run(2); CHECK(said.size()==k+1 && said.back()=="Foe EX gauge full.","ex: foe gauge full");
      run(20); CHECK(said.size()==k+1,"ex: full gauge not repeated");
      fl(SA+0x18,10000.0f); run(5); CHECK(said.size()==k+2 && said.back()=="EX gauge full.","ex: own gauge full");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Your HP 1000, Bravery 73, EX gauge full. Foe HP 338, Bravery 117, EX gauge full. Stage Bravery 133.","ex: where says full");
      k=said.size(); ram[A+0x5B0]=0x50035u; run(2); CHECK(said.size()==k+1 && said.back()=="EX Mode.","ex: own EX Mode");
      fl(SA+0x18,6050.0f); run(5); CHECK(said.size()==k+1,"ex: draining gauge is silent");
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP 1000, Bravery 73, EX Mode, 60 percent left. Foe",0)==0,"ex: where gives EX Mode and what is left");
      k=said.size(); fl(SA+0x18,0.0f); ram[A+0x5B0]=0x10035u; run(2); CHECK(said.size()==k+1 && said.back()=="EX Mode over.","ex: own EX Mode over");
      k=said.size(); ram[B+0x5B0]=0x200D1031u; fl(SB+0x18,9990.0f); run(2); CHECK(said.size()==k+1 && said.back()=="Foe EX Mode.","ex: foe EX Mode, not a gauge line");
      fl(SB+0x18,10000.0f); run(2); CHECK(said.size()==k+1,"ex: foe gauge at the top in EX Mode is not a full gauge");
      fl(SB+0x18,0.0f); ram[B+0x5B0]=0x10031u; run(2); CHECK(said.size()==k+2 && said.back()=="Foe EX Mode over.","ex: foe EX Mode over");
      fl(SB+0x18,9999.0f); run(2); CHECK(said.size()==k+2,"ex: almost full is silent");
      fl(SB+0x18,10000.0f); run(2); CHECK(said.size()==k+3 && said.back()=="Foe EX gauge full.","ex: foe full again after emptying");
      // The stats are trusted only while they agree with the HUD.
      fl(SA+0x18,2500.0f); fl(SB+0x18,4567.0f); run(2);
      k=said.size(); ram[SA+0x08]=1; run(2); ram[A+0x5B0]=0x50035u; run(5); CHECK(said.size()==k,"ex: HP not matching the HUD, silent");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Your HP 1000, Bravery 73. Foe HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","ex: where leaves out a side that doesn't match");
      ram[SA+0x08]=0; run(2); CHECK(said.size()==k+2 && said.back()=="EX Mode.","ex: a change made while unreadable is said once readable");
      ram[A+0x5B0]=0x10035u; run(2); k=said.size();
      auto quiet=[&](const char* m){ ram[A+0x5B0]=0x50035u; run(3); CHECK(said.size()==k,m); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP 1000, Bravery 73. Foe",0)==0,m); k=said.size(); ram[A+0x5B0]=0x10035u; run(3); CHECK(said.size()==k,m); };
      fl(SA+0x18,std::nanf("")); quiet("ex: NaN gauge unread"); fl(SA+0x18,10000.5f); quiet("ex: gauge past full unread");
      fl(SA+0x18,-1.0f); quiet("ex: negative gauge unread"); fl(SA+0x18,2500.0f);
      auto fake=[&](uint32_t t){ ram[t+0x0C]=1000; ram[t+0x08]=0; fl(t+0x18,2500.0f); ram[A+0x52C]=t; };
      fake(0x01000000u); quiet("ex: stats outside RAM unread"); fake(SA+2); quiet("ex: stats pointer misaligned unread"); ram[A+0x52C]=SA;
      ram[SA+0x0C]=0; quiet("ex: max HP 0 unread"); ram[SA+0x0C]=1000; ram[SA+0x08]=1200; quiet("ex: damage past max HP unread"); ram[SA+0x08]=0;
      run(2); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Your HP 1000, Bravery 73, EX gauge 25 percent. Foe HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","ex: readable again");
      // The player is whichever fighter the player word names.
      ram[SA+0x08]=1090; ram[SA+0x0C]=1428; ram[SB+0x08]=0; ram[SB+0x0C]=1000; ram[P+0x14]=B; run(2);
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Your HP 1000, Bravery 73, EX gauge 45 percent. Foe HP 338, Bravery 117, EX gauge 25 percent. Stage Bravery 133.","ex: player is the second listed fighter");
      ram[SA+0x08]=0; ram[SA+0x0C]=1000; ram[SB+0x08]=1090; ram[SB+0x0C]=1428; ram[P+0x14]=A; run(2);
      // A new fight primes again: EX Mode already on is not announced.
      off(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.back().find("EX")==std::string::npos,"ex: overlay gone, no gauge");
      k=said.size(); ram[A+0x5B0]=0x50035u; fl(SB+0x18,10000.0f); on(); run(140); CHECK(said.size()==k,"ex: next fight primes silently");
      // Through the real queue: both sides entering EX Mode together are both heard.
      { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
        oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
        h.announce_q=Q; h.now_ms=0;
        auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
        ram[A+0x5B0]=0x10035u; qrun(10); qsaid.clear();
        ram[A+0x5B0]=0x50035u; ram[B+0x5B0]=0x50031u; qrun(200);
        auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
        CHECK(heard("EX Mode.") && heard("Foe EX Mode."),"queue: both EX Modes heard");
        h.announce_q=nullptr; oga::announce_destroy(Q); }
      ram[A+0x5B0]=0; ram[B+0x5B0]=0; ram[A+0x52C]=0; ram[B+0x52C]=0; ram[A+0xD5C]=T; ram[B+0xD5C]=T; hud(1000,73,338,117,133); run(2); }
    // Addendum 100: the Assist gauge, a float at +0x1C of the same live stats (one bar 5000, full
    // 10000). The fighter list's word +0x40 is the assist of the fighter at +0x38, +0x44 that of
    // the one at +0x3C; 0 there means that side has no assist and nothing is said about its gauge.
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      const uint32_t SA=0x09762250u, SB=0x09763070u, AA=0x0978A5E0u, AB=0x0978CCE0u;
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A;
      ram[A+0x52C]=SA; ram[SA+0x0C]=1000; ram[SA+0x08]=0; fl(SA+0x18,1000.0f); fl(SA+0x1C,2330.0f); ram[A+0x5B0]=0x10035u;
      ram[B+0x52C]=SB; ram[SB+0x0C]=1428; ram[SB+0x08]=1090; fl(SB+0x18,4567.0f); fl(SB+0x1C,4000.0f); ram[B+0x5B0]=0x10031u;
      ram[L+0x40]=AA; ram[L+0x44]=AB;
      const std::string ex1=", EX gauge 10 percent", ex2=", EX gauge 45 percent";
      auto where=[&](const std::string& o,const std::string& f){ return "Your HP 1000, Bravery 73"+ex1+o+". Foe HP 338, Bravery 117"+ex2+f+". Stage Bravery 133."; };
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"assist: fight joined, primed silently");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge 23 percent",", Assist gauge 40 percent"),"assist: where gives both gauges");
      k=said.size(); fl(SB+0x1C,4999.0f); run(2); CHECK(said.size()==k,"assist: just short of a bar is silent");
      fl(SB+0x1C,5000.0f); run(2); CHECK(said.size()==k+1 && said.back()=="Foe Assist ready.","assist: foe's first bar");
      run(20); CHECK(said.size()==k+1,"assist: a bar held is not repeated");
      fl(SB+0x1C,4500.0f); run(2); fl(SB+0x1C,5250.0f); run(2); CHECK(said.size()==k+1,"assist: draining round a bar's edge is silent");
      fl(SB+0x1C,4001.0f); run(2); fl(SB+0x1C,5000.0f); run(2); CHECK(said.size()==k+1,"assist: just inside the margin is still silent");
      fl(SB+0x1C,3999.0f); run(2); CHECK(said.size()==k+1,"assist: falling is silent");
      fl(SB+0x1C,5000.0f); run(2); CHECK(said.size()==k+2 && said.back()=="Foe Assist ready.","assist: a bar spent and filled again is said again");
      fl(SB+0x1C,9999.0f); run(2); CHECK(said.size()==k+2,"assist: almost full is silent");
      fl(SB+0x1C,10000.0f); run(2); CHECK(said.size()==k+3 && said.back()=="Foe Assist gauge full.","assist: foe full");
      fl(SB+0x1C,9001.0f); run(2); fl(SB+0x1C,10000.0f); run(2); CHECK(said.size()==k+3,"assist: full again inside the margin is silent");
      fl(SB+0x1C,5000.0f); run(2); CHECK(said.size()==k+3,"assist: a bar spent from full is silent");
      fl(SB+0x1C,10000.0f); run(2); CHECK(said.size()==k+4 && said.back()=="Foe Assist gauge full.","assist: full again after spending a bar");
      fl(SB+0x1C,0.0f); run(2); fl(SB+0x1C,10000.0f); run(2); CHECK(said.size()==k+5 && said.back()=="Foe Assist gauge full.","assist: empty straight to full says full");
      k=said.size(); fl(SA+0x1C,5000.0f); run(5); CHECK(said.size()==k+1 && said.back()=="Assist ready.","assist: own first bar");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge 50 percent, 1 bar ready",", Assist gauge full"),"assist: where says a bar ready and full");
      k=said.size(); fl(SA+0x1C,10000.0f); run(2); CHECK(said.size()==k+1 && said.back()=="Assist gauge full.","assist: own full");
      fl(SA+0x1C,7330.0f); run(2); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()==where(", Assist gauge 73 percent, 1 bar ready",", Assist gauge full"),"assist: own bar spent is silent; where gives the rest");
      // Unreadable gauges and sides with no assist.
      k=said.size(); ram[L+0x44]=0; fl(SB+0x1C,0.0f); run(2); fl(SB+0x1C,10000.0f); run(2); CHECK(said.size()==k,"assist: foe without an assist is silent");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge 73 percent, 1 bar ready",""),"assist: where leaves out a side with no assist");
      k=said.size(); ram[L+0x44]=0x01000000u; a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge 73 percent, 1 bar ready",""),"assist: assist word outside RAM is no assist");
      ram[L+0x44]=AB+2; a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge 73 percent, 1 bar ready",""),"assist: assist word misaligned is no assist");
      ram[L+0x44]=AB; run(2); CHECK(said.size()==k+2,"assist: an assist seen again doesn't say the full gauge it kept");
      k=said.size(); ram[L+0x40]=0; ram[L+0x44]=AA; a->command(oga::Command::WhereAmI); CHECK(said.back()==where("",", Assist gauge full"),"assist: each side reads its own word");
      ram[L+0x40]=AA; ram[L+0x44]=AB;
      auto quiet=[&](const char* m){ fl(SA+0x1C,10000.0f); run(3); CHECK(said.size()==k,m); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Assist gauge 73")==std::string::npos && said.back().rfind("Your HP 1000, Bravery 73",0)==0 && said.back().find("Foe HP 338, Bravery 117"+ex2+", Assist gauge full.")!=std::string::npos,m); k=said.size(); fl(SA+0x1C,7330.0f); run(3); CHECK(said.size()==k,m); };
      k=said.size();
      ram[SA+0x08]=1; quiet("assist: HP not matching the HUD unread"); ram[SA+0x08]=0;
      fl(SA+0x1C,std::nanf("")); run(2); k=said.size(); a->command(oga::Command::WhereAmI); CHECK(said.back()==where("",", Assist gauge full"),"assist: NaN gauge left out");
      fl(SA+0x1C,10000.5f); a->command(oga::Command::WhereAmI); CHECK(said.back()==where("",", Assist gauge full"),"assist: gauge past full left out");
      fl(SA+0x1C,-1.0f); a->command(oga::Command::WhereAmI); CHECK(said.back()==where("",", Assist gauge full"),"assist: negative gauge left out");
      k=said.size(); fl(SA+0x1C,10000.5f); run(3); fl(SA+0x1C,-1.0f); run(3); CHECK(said.size()==k,"assist: unread gauges are silent");
      fl(SA+0x1C,7330.0f); run(2); CHECK(said.size()==k,"assist: readable again below full is silent");
      auto fake=[&](uint32_t t){ ram[t+0x0C]=1000; ram[t+0x08]=0; fl(t+0x1C,1000.0f); ram[A+0x52C]=t; };
      fake(0x01000000u); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP 1000, Bravery 73. Foe",0)==0,"assist: stats outside RAM unread");
      fake(SA+2); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Your HP 1000, Bravery 73. Foe",0)==0,"assist: stats misaligned unread");
      ram[A+0x52C]=SA; run(2);
      // The player is whichever fighter the player word names, with that fighter's own assist.
      ram[SA+0x08]=1090; ram[SA+0x0C]=1428; ram[SB+0x08]=0; ram[SB+0x0C]=1000; fl(SA+0x18,4567.0f); fl(SB+0x18,1000.0f); ram[P+0x14]=B; ram[L+0x40]=0; run(2);
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist gauge full",""),"assist: player is the second listed fighter");
      ram[SA+0x08]=0; ram[SA+0x0C]=1000; ram[SB+0x08]=1090; ram[SB+0x0C]=1428; fl(SA+0x18,1000.0f); fl(SB+0x18,4567.0f); ram[P+0x14]=A; ram[L+0x40]=AA; run(2);
      // A new fight primes again: a gauge already full is not announced.
      off(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Assist")==std::string::npos,"assist: overlay gone, no gauge");
      k=said.size(); fl(SA+0x1C,10000.0f); fl(SB+0x1C,10000.0f); on(); run(140); CHECK(said.size()==k,"assist: next fight primes silently");
      // Through the real queue: both sides filling together are both heard.
      { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
        oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
        h.announce_q=Q; h.now_ms=0;
        auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
        fl(SA+0x1C,0.0f); fl(SB+0x1C,0.0f); qrun(10); qsaid.clear();
        fl(SA+0x1C,10000.0f); fl(SB+0x1C,5000.0f); qrun(200);
        auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
        CHECK(heard("Assist gauge full.") && heard("Foe Assist ready."),"queue: both assist lines heard");
        h.announce_q=nullptr; oga::announce_destroy(Q); }
      ram[L+0x40]=0; ram[L+0x44]=0; ram[A+0x5B0]=0; ram[B+0x5B0]=0; ram[A+0x52C]=0; ram[B+0x52C]=0; ram[A+0xD5C]=T; ram[B+0xD5C]=T; hud(1000,73,338,117,133); run(2); }
    // Addendum 103: Cecil's form. His model at +0x4CC is "p_for10" and a digit; his stance table at
    // +0xD5C reads count 2 (byte +2) and mode 0 (byte +6), and the byte at +0xD60 is 0 as a Dark
    // Knight and 1 as a Paladin. Changes that hold 12 frames are said; Where Am I names the form.
    { const uint32_t TC=0x09B692B8u;
      const uint32_t keep[]={A+0xD5C,B+0xD5C,A+0xD60,B+0xD60,P+0x14,0x08ABE9F4u,0x08ABE9F8u};
      uint32_t kept[7]; for(int i=0;i<7;i++) kept[i]=ram[keep[i]];
      auto model=[&](uint32_t f,const char* c){ for(uint32_t i=0;i<12;i++) ram[f+0x4CC+i]=0; for(uint32_t i=0;c[i]&&i<12;i++) ram[f+0x4CC+i]=(uint8_t)c[i]; };
      auto where=[&](){ a->command(oga::Command::WhereAmI); return said.back(); };
      const std::string base="Your HP 1000, Bravery 73. Foe HP 338, Bravery 117. Stage Bravery 133.";
      off(); run(2); ram[TC+2]=2; ram[TC+6]=0; ram[P+0x14]=A;
      model(A,"p_for100"); ram[A+0xD5C]=TC; ram[A+0xD60]=0; model(B,"p_gst130"); ram[B+0xD5C]=0; ram[B+0xD60]=0;
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"form: fight joined, form primed silently");
      CHECK(where()==base+" Dark Knight form.","form: where names Dark Knight");
      k=said.size(); ram[A+0xD60]=1; run(5); CHECK(said.size()==k,"form: not said before it settles");
      run(10); CHECK(said.size()==k+1 && said.back()=="Paladin.","form: own change to Paladin");
      CHECK(where()==base+" Paladin form.","form: where names Paladin");
      k=said.size(); ram[A+0xD60]=0; run(4); ram[A+0xD60]=1; run(20); CHECK(said.size()==k,"form: a form left before it settles is silent");
      ram[A+0xD60]=0; run(20); CHECK(said.size()==k+1 && said.back()=="Dark Knight.","form: own change back to Dark Knight");
      // A Cecil on the other side: first readable sight primes silently, then changes say "Foe".
      k=said.size(); model(B,"p_for100"); ram[B+0xD5C]=TC; ram[B+0xD60]=1; run(20); CHECK(said.size()==k,"form: foe first seen primes silently");
      CHECK(where()==base+" Dark Knight form. Foe Paladin form.","form: where names both forms");
      k=said.size(); ram[B+0xD60]=0; run(20); CHECK(said.size()==k+1 && said.back()=="Foe Dark Knight.","form: foe change");
      ram[B+0xD60]=1; run(20); CHECK(said.size()==k+2 && said.back()=="Foe Paladin.","form: foe change to Paladin");
      ram[P+0x14]=B; CHECK(where()==base+" Paladin form. Foe Dark Knight form.","form: player is the second listed fighter");
      ram[P+0x14]=A;
      // Only Cecil's model: another character, an assist's model, and the digit's edges.
      const char* models[][2]={{"p_for110","-"},{"p_for100_a","-"},{"p_for10/","-"},{"p_for10:","-"},{"p_fot100","-"},{"q_for100","-"},
                               {"p_for109","+"},{"p_for107","+"}};
      for(auto& m:models){ model(B,m[0]); CHECK(where()==base+" Dark Knight form."+(m[1][0]=='+'?" Foe Paladin form.":""),m[0]); }
      model(B,"p_for100x"); CHECK(where()==base+" Dark Knight form.","form: a longer model is not Cecil's");
      model(B,"p_for100"); CHECK(where()==base+" Dark Knight form. Foe Paladin form.","form: Cecil again");
      // Only Cecil's table shape, a table in RAM and a form in range.
      ram[TC+2]=3; CHECK(where()==base,"form: count 3 is not a form");
      ram[TC+2]=1; CHECK(where()==base,"form: count 1 is not a form");
      ram[TC+2]=2; ram[TC+6]=1; CHECK(where()==base,"form: mode 1 is not a form");
      ram[TC+6]=0; ram[B+0xD5C]=0x01000000u; CHECK(where()==base+" Dark Knight form.","form: table outside RAM");
      ram[B+0xD5C]=0x0A000000u; ram[0x0A000002u]=2; CHECK(where()==base+" Dark Knight form.","form: table past RAM");
      ram[B+0xD5C]=TC+1; ram[TC+3]=2; ram[TC+7]=0; CHECK(where()==base+" Dark Knight form.","form: misaligned table");
      ram[B+0xD5C]=0x087FFFFCu; ram[0x087FFFFEu]=2; CHECK(where()==base+" Dark Knight form.","form: table below RAM");
      ram[B+0xD5C]=0; CHECK(where()==base+" Dark Knight form.","form: no table");
      ram[B+0xD5C]=TC; ram[B+0xD60]=2; CHECK(where()==base+" Dark Knight form.","form: entry 2 is not a form");
      ram[B+0xD60]=0xFF; CHECK(where()==base+" Dark Knight form.","form: entry -1 is not a form");
      ram[B+0xD60]=0x101; CHECK(where()==base+" Dark Knight form. Foe Paladin form.","form: only the entry's byte is read");
      // Lightning's table with Cecil's model is her Paradigm, not a form.
      k=said.size(); ram[B+0xD5C]=T; ram[B+0xD60]=1; run(20); CHECK(where()==base+" Foe Paradigm Ravager. Dark Knight form.","form: Lightning's table reads as a Paradigm");
      ram[B+0xD5C]=TC; ram[B+0xD60]=1; run(20);
      // A fight ending and the next one starting prime again.
      off(); run(2); CHECK(where().find("form")==std::string::npos,"form: overlay gone, no form");
      k=said.size(); ram[A+0xD60]=1; ram[B+0xD60]=0; on(); run(140); CHECK(said.size()==k,"form: next fight primes silently");
      CHECK(where()==base+" Paladin form. Foe Dark Knight form.","form: where in the next fight");
      // The fight's first frame counts: a change on the second frame is said.
      off(); run(2); ram[A+0xD60]=0; on(); for(int q=0;q<200 && where().rfind("Your HP",0)!=0;q++) run(1);
      k=said.size(); ram[A+0xD60]=1; run(20);
      CHECK(said.size()==k+1 && said.back()=="Paladin.","form: a change right after the first frame is said");
      // The form follows the weapon in Where Am I.
      { const uint32_t act=0x0978F800u; const char* nm="BR_B_SWICH_KATA";
        for(uint32_t i=0;i<16;i++) ram[act-0x10+i]=0; for(uint32_t i=0;nm[i];i++) ram[act-0x10+i]=(uint8_t)nm[i];
        ram[A+0x101C]=act; run(12); ram[A+0x101C]=0; run(2);
        CHECK(where()==base+" Holding Katana. Paladin form. Foe Dark Knight form.","form: after the weapon in where");
        for(uint32_t i=0;i<16;i++) ram[act-0x10+i]=0; }
      model(A,""); model(B,""); ram[TC+2]=0; ram[TC+3]=0; ram[TC+7]=0; ram[0x0A000002u]=0; ram[0x087FFFFEu]=0;
      for(int i=0;i<7;i++) ram[keep[i]]=kept[i];
      run(2); }
    // Addendum 102: which character an assist is. Its model at +0x4CC ("p_nin200_a") is matched to a
    // fighter number in the overlay's code list (8 bytes each from 0x08AFB7F8), whose name line the
    // 35-word map at 0x089CC020 gives in the results object's names (handle at R+0x24).
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      const uint32_t SA=0x09762250u, SB=0x09763070u, AA=0x0978A5E0u, AB=0x0978CCE0u;
      const uint32_t R=0x09AEE89Cu, NT=0x096B9840u, CODES=0x08AFB7F8u, MAP=0x089CC020u;
      auto str=[&](uint32_t at,uint32_t len,const char* c){ for(uint32_t i=0;i<len;i++) ram[at+i]=0; for(uint32_t i=0;c[i]&&i<len;i++) ram[at+i]=(uint8_t)c[i]; };
      auto model=[&](uint32_t a,const char* m){ str(a+0x4CC,16,m); };
      auto code=[&](int f,const char* c){ str(CODES+8u*(uint32_t)f,8,c); };
      const char* lines[5]={"Zidane","Kuja","Laguna","Jecht","Aerith"};
      { uint32_t off=0x10; ram[NT]=5; for(uint32_t i=0;i<5;i++){ ram[NT+2+2*i]=off; uint32_t at=NT+2*off; uint32_t n=(uint32_t)strlen(lines[i]); ram[at]=2*n+2;
          for(uint32_t k=0;k<n;k++) ram[at+2+2*k]=(uint8_t)lines[i][k]; ram[at+2+2*n]=0; off+=n+2; } }
      ram[0x089D6854]=R; ram[R+0x24]=5; ram[R+0x28]=NT;
      code(17,"nin100"); ram[MAP+4*17]=0; code(18,"nin200"); ram[MAP+4*18]=1; code(27,"eht110"); ram[MAP+4*27]=2; code(20,"ten200"); ram[MAP+4*20]=3;
      code(34,"sev120"); ram[MAP+4*34]=4; code(35,"xyz100"); ram[MAP+4*35]=4; code(0,"abc100"); ram[MAP]=4; code(1,"one100"); ram[MAP+4]=99;
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A;
      ram[A+0x52C]=SA; ram[SA+0x0C]=1000; ram[SA+0x08]=0; fl(SA+0x18,1000.0f); fl(SA+0x1C,2330.0f); ram[A+0x5B0]=0x10035u;
      ram[B+0x52C]=SB; ram[SB+0x0C]=1428; ram[SB+0x08]=1090; fl(SB+0x18,4567.0f); fl(SB+0x1C,5000.0f); ram[B+0x5B0]=0x10031u;
      ram[L+0x40]=AA; ram[L+0x44]=AB; model(AA,"p_eht110_a"); model(AB,"p_nin200_a");
      auto where=[&](const std::string& o,const std::string& f){ return "Your HP 1000, Bravery 73, EX gauge 10 percent"+o+". Foe HP 338, Bravery 117, EX gauge 45 percent"+f+". Stage Bravery 133."; };
      auto foe=[&](){ a->command(oga::Command::WhereAmI); std::string s=said.back(); size_t i=s.find("Foe HP"); return i==std::string::npos?s:s.substr(i); };
      auto foeIs=[&](const std::string& part){ return "Foe HP 338, Bravery 117, EX gauge 45 percent"+part+". Stage Bravery 133."; };
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"assist name: fight joined, nothing said");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist Laguna, gauge 23 percent",", Assist Kuja, gauge 50 percent, 1 bar ready"),"assist name: both assists named");
      fl(SB+0x1C,10000.0f); CHECK(foe()==foeIs(", Assist Kuja, gauge full"),"assist name: named with a full gauge");
      fl(SB+0x1C,4000.0f);  CHECK(foe()==foeIs(", Assist Kuja, gauge 40 percent"),"assist name: named below a bar");
      model(AB,"p_nin200"); CHECK(foe()==foeIs(", Assist Kuja, gauge 40 percent"),"assist name: a model without _a");
      model(AB,"p_ten200_a"); CHECK(foe()==foeIs(", Assist Jecht, gauge 40 percent"),"assist name: another assist");
      model(AB,"p_sev120_a"); CHECK(foe()==foeIs(", Assist Aerith, gauge 40 percent"),"assist name: the last number in the list");
      model(AB,"p_nin100_a"); CHECK(foe()==foeIs(", Assist Zidane, gauge 40 percent"),"assist name: the name on the first line");
      const char* bad[]={"p_xyz100_a","p_abc100_a","p_one100_a","p_nin2000","p_nin200a","q_nin200_a","pxnin200_a","p_nin20","p_","","p_eht11"};
      for(const char* m: bad){ model(AB,m); CHECK(foe()==foeIs(", Assist gauge 40 percent"),(std::string("assist name: no name for '")+m+"'").c_str()); }
      model(AB,"p_nin200_a"); code(18,"nin2001"); CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: a longer code in the list is another code");
      code(18,"nin20"); CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: a shorter code in the list is another code");
      code(18,"nin200"); CHECK(foe()==foeIs(", Assist Kuja, gauge 40 percent"),"assist name: code restored");
      ram[0x089D6854]=0; CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: no results object, no name");
      ram[0x089D6854]=R+2; ram[R+2+0x24]=5; ram[R+2+0x28]=NT; CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: results object misaligned, no name");
      ram[0x089D6854]=0x01000000u; ram[0x01000024]=5; ram[0x01000028]=NT; CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: results object outside RAM, no name");
      ram[R+2+0x24]=0; ram[R+2+0x28]=0; ram[0x01000024]=0; ram[0x01000028]=0;
      ram[0x089D6854]=R; ram[R+0x24]=1; CHECK(foe()==foeIs(", Assist gauge 40 percent"),"assist name: line past the handle's count, no name");
      ram[R+0x24]=5; CHECK(foe()==foeIs(", Assist Kuja, gauge 40 percent"),"assist name: names back");
      // The player listed second has the second assist word, and its name.
      ram[SA+0x08]=1090; ram[SA+0x0C]=1428; ram[SB+0x08]=0; ram[SB+0x0C]=1000; fl(SA+0x18,4567.0f); fl(SB+0x18,1000.0f); ram[P+0x14]=B; run(2);
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist Kuja, gauge 40 percent",", Assist Laguna, gauge 23 percent"),"assist name: player listed second");
      k=said.size(); fl(SA+0x1C,5000.0f); run(3); CHECK(said.size()==k+1 && said.back()=="Foe Assist ready.","assist name: the gauge lines stay as they were");
      for(uint32_t f=0;f<36;f++){ code((int)f,""); ram[MAP+4*f]=0; }
      for(uint32_t i=0;i<0x60;i++) ram[NT+i]=0;
      ram[0x089D6854]=0; ram[R+0x24]=0; ram[R+0x28]=0; model(AA,""); model(AB,""); ram[P+0x14]=A;
      ram[L+0x40]=0; ram[L+0x44]=0; ram[A+0x5B0]=0; ram[B+0x5B0]=0; ram[A+0x52C]=0; ram[B+0x52C]=0; ram[A+0xD5C]=T; ram[B+0xD5C]=T; hud(1000,73,338,117,133); run(2); }
    // Fighter names in Where Am I: a fighter's model code (the same list addendum 102 uses) gives
    // its fighter number, and a foe the battle setup marks as a manikin (its enemy record's byte +3
    // clear, addendum 98) takes the manikin line of the VS names map instead of its roster line.
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      const uint32_t SA=0x09762250u, SB=0x09763070u;
      const uint32_t R=0x09AEE89Cu, NT=0x096B9840u, CODES=0x08AFB7F8u, MAP=0x089CC020u;
      const uint32_t G=0x09AFB8A0u, EH=0x089D73A8u, H=0x09A00100u, T=0x09A00200u, NAMES=0x08AFB6E8u;
      auto str=[&](uint32_t at,uint32_t len,const char* c){ for(uint32_t i=0;i<len;i++) ram[at+i]=0; for(uint32_t i=0;c[i]&&i<len;i++) ram[at+i]=(uint8_t)c[i]; };
      auto model=[&](uint32_t a,const char* m){ str(a+0x4CC,16,m); };
      auto code=[&](int f,const char* c){ str(CODES+8u*(uint32_t)f,8,c); };
      const char* lines[4]={"Lightning","Vaan","Fleeting Flash","Kuja"};
      { uint32_t off=0x10; ram[NT]=4; for(uint32_t i=0;i<4;i++){ ram[NT+2+2*i]=off; uint32_t at=NT+2*off; uint32_t n=(uint32_t)strlen(lines[i]); ram[at]=2*n+2;
          for(uint32_t k=0;k<n;k++) ram[at+2+2*k]=(uint8_t)lines[i][k]; ram[at+2+2*n]=0; off+=n+2; } }
      ram[0x089D6854]=R; ram[R+0x24]=4; ram[R+0x28]=NT;
      code(31,"gst130"); ram[MAP+4*31]=0; code(30,"gst120"); ram[MAP+4*30]=1; ram[NAMES+8*31+4]=2;
      // The setup: side 0 the player (enemy key -1), side 1 the foe (enemy key 100).
      ram[EH]=H; ram[H]=T; ram[T+4]=2; ram[T+8]=50; ram[T+0x24+8]=100; ram[T+0x24+8+2]=30; ram[T+0x24+8+3]=1;
      ram[G]=31; ram[G+0xF3C]=0xFFFF; ram[G+0x1060]=30; ram[G+0x1060+0xF3C]=100;
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A;
      ram[A+0x52C]=SA; ram[SA+0x0C]=1000; ram[SA+0x08]=0; fl(SA+0x18,1000.0f); fl(SA+0x1C,2330.0f); ram[A+0x5B0]=0x10035u;
      ram[B+0x52C]=SB; ram[SB+0x0C]=1428; ram[SB+0x08]=1090; fl(SB+0x18,4567.0f); fl(SB+0x1C,5000.0f); ram[B+0x5B0]=0x10031u;
      ram[L+0x40]=0; ram[L+0x44]=0;
      model(A,"p_gst130"); model(B,"p_gst120");
      auto where=[&](){ a->command(oga::Command::WhereAmI); return said.back(); };
      auto plain="Your HP 1000, Bravery 73, EX gauge 10 percent. Foe HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.";
      auto both=std::string("Your Lightning HP 1000, Bravery 73, EX gauge 10 percent. Foe Vaan HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.");
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"fight name: fight joined, nothing said");
      CHECK(where()==both,"fight name: both fighters named");
      auto ownOnly=std::string("Your Lightning HP 1000, Bravery 73, EX gauge 10 percent. Foe HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.");
      // A manikin is a look of a roster fighter (here fighter 31's model, the Fleeting Flash look).
      model(B,"p_gst130"); ram[G+0x1060]=31; ram[T+0x24+8+2]=31; ram[T+0x24+8+3]=0;
      CHECK(where()=="Your Lightning HP 1000, Bravery 73, EX gauge 10 percent. Foe Fleeting Flash HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","fight name: a manikin foe takes the manikin line");
      ram[T+0x24+8+3]=1;
      CHECK(where()=="Your Lightning HP 1000, Bravery 73, EX gauge 10 percent. Foe Lightning HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","fight name: an enemy record not marked a manikin is the roster name");
      ram[T+0x24+8+3]=0; ram[G+0x1060]=27;
      CHECK(where()=="Your Lightning HP 1000, Bravery 73, EX gauge 10 percent. Foe Lightning HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","fight name: a setup side that names another fighter is not this one's manikin");
      ram[G+0x1060]=31; CHECK(where().find("Foe Fleeting Flash HP")!=std::string::npos,"fight name: manikin again");
      ram[G+0x1060+0xF3C]=0xFFFF; CHECK(where().find("Foe Lightning HP")!=std::string::npos,"fight name: no enemy key, no manikin");
      ram[G+0x1060+0xF3C]=100;
      model(B,"p_gst120");
      ram[MAP+4*30]=0xFFFFFFFFu; CHECK(where()==ownOnly,"fight name: a negative line is no name");
      ram[MAP+4*30]=99; CHECK(where()==ownOnly,"fight name: a line past the names is no name");
      ram[MAP+4*30]=1;
      model(A,""); CHECK(where()=="Your HP 1000, Bravery 73, EX gauge 10 percent. Foe Vaan HP 338, Bravery 117, EX gauge 45 percent. Stage Bravery 133.","fight name: an unreadable model leaves the player plain");
      model(A,"p_gst130"); model(B,"p_gst120"); ram[0x089D6854]=0;
      CHECK(where()==plain,"fight name: no results object, no names");
      ram[0x089D6854]=R;
      for(const char* m: {"","p_","p_gst130_a_b","q_gst120","p_xyz000","p_gst1200"}){ model(B,m); CHECK(where()==ownOnly,(std::string("fight name: no name for '")+m+"'").c_str()); }
      for(uint32_t f=0;f<36;f++){ code((int)f,""); ram[MAP+4*f]=0; }
      for(uint32_t i=0;i<0x60;i++) ram[NT+i]=0;
      for(uint32_t i=0;i<0x40;i++) ram[G+i]=0;
      for(uint32_t i=0;i<0x40;i++) ram[G+0x1060+i]=0;
      for(uint32_t i=0;i<0x40;i++) ram[NAMES+i]=0;
      ram[0x089D6854]=0; ram[R+0x24]=0; ram[R+0x28]=0; model(A,""); model(B,""); ram[P+0x14]=A; ram[A+0x52C]=0; ram[B+0x52C]=0;
      ram[A+0x5B0]=0; ram[B+0x5B0]=0; ram[A+0xD5C]=T; ram[B+0xD5C]=T; hud(1000,73,338,117,133); run(2); }
    // Addendum 116: Assist Lock. The word at 0x089D69F8 points at the assist manager, whose words
    // +0x28 and +0x2C point at each fighter's state machine (fighter at -0x18, class 0x08AEED18 at
    // +4, state at +8, time in that state at +0x10). State 2 is the lock; it lasts until the time
    // reaches the float at +0x28 of *(0x08B4B038) times the halfword at 0x09AFDE90 over 100.
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      const uint32_t SA=0x09762250u, SB=0x09763070u, AA=0x0978A5E0u, AB=0x0978CCE0u;
      const uint32_t MG=0x08B86C94u, MA=0x09791550u, MB=0x09791D60u, LT=0x08C00100u, PCT=0x09AFDE90u;
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A;
      ram[A+0x52C]=SA; ram[SA+0x0C]=1000; ram[SA+0x08]=0; fl(SA+0x18,1000.0f); fl(SA+0x1C,2330.0f); ram[A+0x5B0]=0x10035u;
      ram[B+0x52C]=SB; ram[SB+0x0C]=1428; ram[SB+0x08]=1090; fl(SB+0x18,4567.0f); fl(SB+0x1C,4000.0f); ram[B+0x5B0]=0x10031u;
      ram[L+0x40]=AA; ram[L+0x44]=AB;
      // The foe's machine is listed first: each is found by the fighter it names.
      ram[0x089D69F8]=MG; ram[MG+0x28]=MB; ram[MG+0x2C]=MA;
      ram[MA-0x18]=A; ram[MA+4]=0x08AEED18u; ram[MA+8]=2; fl(MA+0x10,0.0f);
      ram[MB-0x18]=B; ram[MB+4]=0x08AEED18u; ram[MB+8]=0; fl(MB+0x10,0.0f);
      ram[0x08B4B038]=LT; fl(LT+0x28,1200.0f); ram[PCT]=100;
      auto where=[&](const std::string& o,const std::string& f){ return "Your HP 1000, Bravery 73, EX gauge 10 percent"+o+". Foe HP 338, Bravery 117, EX gauge 45 percent"+f+". Stage Bravery 133."; };
      auto own=[&](){ a->command(oga::Command::WhereAmI); std::string s=said.back(); size_t i=s.find(". Foe HP"); return i==std::string::npos?s:s.substr(0,i+1); };
      auto ownIs=[&](const std::string& part){ return "Your HP 1000, Bravery 73, EX gauge 10 percent"+part+"."; };
      const std::string G23=", Assist gauge 23 percent", G40=", Assist gauge 40 percent";
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"lock: fight joined during a lock, primed silently");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist locked, 20 seconds left",G40),"lock: where gives the time left");
      fl(MA+0x10,1139.0f); CHECK(own()==ownIs(", Assist locked, 2 seconds left"),"lock: part of a second counts as a second");
      fl(MA+0x10,1140.0f); CHECK(own()==ownIs(", Assist locked, 1 second left"),"lock: one second, singular");
      fl(MA+0x10,1199.5f); CHECK(own()==ownIs(", Assist locked, 1 second left"),"lock: just short of the limit");
      fl(MA+0x10,1200.0f); CHECK(own()==ownIs(", Assist locked"),"lock: time at the limit, no seconds");
      fl(MA+0x10,1500.0f); CHECK(own()==ownIs(", Assist locked"),"lock: time past the limit, no seconds");
      fl(MA+0x10,600.0f); ram[PCT]=50; CHECK(own()==ownIs(", Assist locked"),"lock: half the limit already reached");
      fl(MA+0x10,0.0f); CHECK(own()==ownIs(", Assist locked, 10 seconds left"),"lock: the percentage scales the limit");
      ram[PCT]=0xFFFF; CHECK(own()==ownIs(", Assist locked"),"lock: negative percentage, no seconds");
      ram[PCT]=0; CHECK(own()==ownIs(", Assist locked"),"lock: zero percentage, no seconds");
      ram[PCT]=1001; CHECK(own()==ownIs(", Assist locked"),"lock: percentage too big, no seconds");
      ram[PCT]=1000; CHECK(own()==ownIs(", Assist locked, 200 seconds left"),"lock: largest percentage taken");
      ram[PCT]=100;
      fl(LT+0x28,0.0f); CHECK(own()==ownIs(", Assist locked"),"lock: zero limit, no seconds");
      fl(LT+0x28,std::nanf("")); CHECK(own()==ownIs(", Assist locked"),"lock: NaN limit, no seconds");
      fl(LT+0x28,36001.0f); CHECK(own()==ownIs(", Assist locked"),"lock: limit too big, no seconds");
      fl(LT+0x28,36000.0f); CHECK(own()==ownIs(", Assist locked, 600 seconds left"),"lock: largest limit taken");
      fl(LT+0x28,1200.0f);
      fl(MA+0x10,-1.0f); CHECK(own()==ownIs(", Assist locked"),"lock: negative time, no seconds");
      fl(MA+0x10,std::nanf("")); CHECK(own()==ownIs(", Assist locked"),"lock: NaN time, no seconds");
      fl(MA+0x10,1e30f); CHECK(own()==ownIs(", Assist locked"),"lock: time far past the limit, no seconds");
      fl(MA+0x10,0.0f);
      ram[0x08B4B038]=0; CHECK(own()==ownIs(", Assist locked"),"lock: no limit table, no seconds");
      fl(LT+2+0x28,1200.0f); ram[0x08B4B038]=LT+2; CHECK(own()==ownIs(", Assist locked"),"lock: limit table misaligned, no seconds"); ram[LT+2+0x28]=0;
      fl(0x01000028u,1200.0f); ram[0x08B4B038]=0x01000000u; CHECK(own()==ownIs(", Assist locked"),"lock: limit table outside RAM, no seconds"); ram[0x01000028u]=0;
      ram[0x08B4B038]=LT; CHECK(own()==ownIs(", Assist locked, 20 seconds left"),"lock: limit back");
      // The machine has to be the fighter's own, of the battle's class, in RAM.
      ram[MA-0x18]=B; CHECK(own()==ownIs(G23),"lock: machine of another fighter not taken"); ram[MA-0x18]=A;
      ram[MA+4]=0x08AEED1Cu; CHECK(own()==ownIs(G23),"lock: another class not taken"); ram[MA+4]=0x08AEED18u;
      ram[MG+0x2C]=MA+2; ram[MA+2-0x18]=A; ram[MA+2+4]=0x08AEED18u; ram[MA+2+8]=2; CHECK(own()==ownIs(G23),"lock: machine misaligned not taken");
      ram[MA+2-0x18]=0; ram[MA+2+4]=0; ram[MA+2+8]=0;
      ram[MG+0x2C]=0x01000000u; ram[0x01000000u-0x18]=A; ram[0x01000004u]=0x08AEED18u; ram[0x01000008u]=2; CHECK(own()==ownIs(G23),"lock: machine outside RAM not taken");
      ram[0x01000000u-0x18]=0; ram[0x01000004u]=0; ram[0x01000008u]=0; ram[MG+0x2C]=MA;
      ram[0x089D69F8]=MG+2; ram[MG+2+0x28]=MB; ram[MG+2+0x2C]=MA; CHECK(own()==ownIs(G23),"lock: manager misaligned not taken"); ram[MG+2+0x28]=0; ram[MG+2+0x2C]=0;
      ram[0x089D69F8]=0; CHECK(own()==ownIs(G23),"lock: no manager, the gauge as before");
      ram[0x089D69F8]=MG; ram[MG+0x28]=MA; ram[MG+0x2C]=MB; CHECK(own()==ownIs(", Assist locked, 20 seconds left"),"lock: found in the first slot too");
      for(uint32_t st: {0u,1u,3u,4u,0x102u}){ ram[MA+8]=st; CHECK(own()==ownIs(G23),(std::string("lock: state ")+std::to_string(st)+" is not the lock").c_str()); }
      ram[MA+8]=2; run(2);
      // The lock ending is said once; its start is left to the game's own line.
      k=said.size(); ram[MA+8]=0; run(2); CHECK(said.size()==k+1 && said.back()=="Assist Lock over.","lock: own lock over");
      run(20); CHECK(said.size()==k+1,"lock: over not repeated");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(G23,G40),"lock: where gives the gauge again");
      k=said.size(); ram[MB+8]=2; run(5); CHECK(said.size()==k,"lock: foe lock starting is silent");
      ram[MB+8]=0; run(2); CHECK(said.size()==k+1 && said.back()=="Foe Assist Lock over.","lock: foe lock over");
      k=said.size(); ram[MB+8]=3; run(2); ram[MB+8]=4; run(2); ram[MB+8]=0; run(2); CHECK(said.size()==k,"lock: other states are silent");
      // Unreadable frames keep the latch: a lock that ended unseen is said once it can be read.
      ram[MA+8]=2; run(2); k=said.size(); ram[0x089D69F8]=0; run(2); ram[MA+8]=0; run(2); CHECK(said.size()==k,"lock: manager gone, silent");
      ram[0x089D69F8]=MG; run(2); CHECK(said.size()==k+1 && said.back()=="Assist Lock over.","lock: over said once readable again");
      ram[MA+8]=2; run(2); k=said.size(); ram[SA+0x08]=1; ram[MA+8]=0; run(2); CHECK(said.size()==k,"lock: HP not matching the HUD, silent");
      ram[SA+0x08]=0; run(2); CHECK(said.size()==k+1 && said.back()=="Assist Lock over.","lock: over said once the HUD matches");
      // A side with no assist says nothing, whatever its machine reads.
      ram[MA+8]=2; ram[L+0x40]=0; run(2); a->command(oga::Command::WhereAmI); CHECK(said.back()==where("",G40),"lock: own side with no assist left out");
      k=said.size(); ram[MA+8]=0; run(2); ram[MA+8]=2; run(2); CHECK(said.size()==k,"lock: side with no assist silent");
      ram[L+0x40]=AA; run(2); k=said.size(); ram[MA+8]=0; run(2); CHECK(said.size()==k+1 && said.back()=="Assist Lock over.","lock: assist back, latch kept from before");
      // A lock left in the last fight is not said over in the next.
      ram[MA+8]=2; run(2); off(); run(2); ram[MA+8]=0; k=said.size(); on(); run(140); CHECK(said.size()==k,"lock: last fight's lock not said over in the next");
      // A new fight joined during a lock; the player listed second has the second machine.
      ram[MA+8]=2; ram[MB+8]=2; off(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Assist")==std::string::npos,"lock: overlay gone, nothing about the assist");
      k=said.size(); on(); run(140); CHECK(said.size()==k,"lock: next fight joined during a lock, silent");
      ram[SA+0x08]=1090; ram[SA+0x0C]=1428; ram[SB+0x08]=0; ram[SB+0x0C]=1000; fl(SA+0x18,4567.0f); fl(SB+0x18,1000.0f); ram[P+0x14]=B; run(2);
      a->command(oga::Command::WhereAmI); CHECK(said.back()==where(", Assist locked, 20 seconds left",", Assist locked, 20 seconds left"),"lock: player listed second, both locked");
      k=said.size(); ram[MB+8]=0; run(2); CHECK(said.size()==k+1 && said.back()=="Assist Lock over.","lock: player listed second, own over");
      ram[MA+8]=0; run(2); CHECK(said.size()==k+2 && said.back()=="Foe Assist Lock over.","lock: player listed second, foe over");
      ram[SA+0x08]=0; ram[SA+0x0C]=1000; ram[SB+0x08]=1090; ram[SB+0x0C]=1428; fl(SA+0x18,1000.0f); fl(SB+0x18,4567.0f); ram[P+0x14]=A; run(2);
      // Through the real queue: both locks ending together are both heard.
      { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
        oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
        h.announce_q=Q; h.now_ms=0;
        auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
        // The foe's gauge line still speaking leaves both lock lines waiting together.
        ram[MA+8]=2; ram[MB+8]=2; fl(SB+0x1C,0.0f); qrun(10); qsaid.clear();
        fl(SB+0x1C,5000.0f); qrun(1); ram[MA+8]=0; ram[MB+8]=0; qrun(200);
        auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
        CHECK(heard("Assist Lock over.") && heard("Foe Assist Lock over."),"queue: both lock lines heard");
        h.announce_q=nullptr; oga::announce_destroy(Q); }
      for(uint32_t m: {MA,MB}){ ram[m-0x18]=0; ram[m+4]=0; ram[m+8]=0; ram[m+0x10]=0; }
      ram[0x089D69F8]=0; ram[MG+0x28]=0; ram[MG+0x2C]=0; ram[0x08B4B038]=0; ram[LT+0x28]=0; ram[PCT]=0;
      ram[L+0x40]=0; ram[L+0x44]=0; ram[A+0x5B0]=0; ram[B+0x5B0]=0; ram[A+0x52C]=0; ram[B+0x52C]=0; ram[A+0xD5C]=T; ram[B+0xD5C]=T; hud(1000,73,338,117,133); run(2); }
    // Addendum 101: Vaan's weapons. A fighter's current action is a pointer at fighter+0x101C
    // (0 between actions), its internal name 0x10 bytes before it. A switch action
    // ("BR_B_SWICH_KATA") that has run 10 frames says the weapon now held; once a fighter has
    // switched, its plain weapon attacks ("BR_B_KATANA2") quietly keep the weapon held true.
    { uint32_t nextAct=0x0978F000u;
      auto put=[&](uint32_t p,const char* nm){ for(uint32_t i=0;i<16;i++) ram[p-0x10+i]=0; for(uint32_t i=0;nm[i]&&i<16;i++) ram[p-0x10+i]=(uint8_t)nm[i]; return p; };
      auto rec=[&](const char* nm){ return put(nextAct+=0x40,nm); };
      auto act=[&](uint32_t f,uint32_t p){ ram[f+0x101C]=p; };
      off(); run(2); ram[A+0xD5C]=0; ram[B+0xD5C]=0; ram[P+0x14]=A; act(A,0); act(B,0);
      const std::string base="Your HP 1000, Bravery 73. Foe HP 338, Bravery 117. Stage Bravery 133.";
      auto where=[&](){ a->command(oga::Command::WhereAmI); return said.back(); };
      hud(1000,73,338,117,133); k=said.size(); on(); run(140); CHECK(said.size()==k,"weapon: fight joined, nothing said");
      CHECK(where()==base,"weapon: where names no weapon before a switch");
      const uint32_t kat2=rec("BR_B_KATANA2"), axePre=rec("BR_L_SWICH_AXE_"), sGrea=rec("BR_B_SWICH_GREA"), sKata=rec("BR_B_SWICH_KATA");
      k=said.size(); act(A,kat2); run(30); act(A,0); run(2); CHECK(said.size()==k,"weapon: a plain attack before any switch is silent");
      CHECK(where()==base,"weapon: a plain attack before a switch is not taken as held");
      k=said.size(); act(A,sKata); run(9); act(A,0); run(20); CHECK(said.size()==k,"weapon: a switch cut short before it settles is silent");
      act(A,axePre); run(6); act(A,sGrea); run(9); CHECK(said.size()==k,"weapon: the six-frame preamble and an unsettled switch are silent");
      run(1); CHECK(said.size()==k+1 && said.back()=="Switched to Greatsword.","weapon: own switch said when it settles");
      run(60); CHECK(said.size()==k+1,"weapon: a switch held is not repeated");
      act(A,0); run(3); act(A,sGrea); run(20); act(A,0); run(2); CHECK(said.size()==k+1,"weapon: switching to the weapon already held is silent");
      k=said.size(); CHECK(where()==base+" Holding Greatsword.","weapon: where names the weapon held");
      k=said.size(); act(A,kat2); run(9); CHECK(where()==base+" Holding Greatsword.","weapon: a plain attack counts only once it settles");
      run(1); act(A,0); run(2); k=said.size(); CHECK(where()==base+" Holding Katana.","weapon: a switcher's plain attack updates the weapon held");
      k=said.size(); act(A,sGrea); run(10); act(A,0); run(2); CHECK(said.size()==k+1 && said.back()=="Switched to Greatsword.","weapon: switching back is said");
      act(A,kat2); run(12); act(A,sKata); run(12); act(A,0); run(2); CHECK(said.size()==k+1,"weapon: a switch to the weapon a plain attack already took is silent");
      // Every weapon, from the ground (L), the air (A) and both (B).
      const char* names[8][2]={{"BR_L_SWICH_SWOR","Sword"},{"BR_A_SWICH_AXE","Axe"},{"BR_B_SWICH_GREA","Greatsword"},{"BR_B_SWICH_KATA","Katana"},
                               {"BR_B_SWICH_SPEA","Spear"},{"BR_B_SWICH_STAF","Staff"},{"BR_B_SWICH_CROS","Crossbow"},{"BR_B_SWICH_GUN2","Gun"}};
      for(int i=0;i<8;i++){ k=said.size(); act(A,rec(names[i][0])); run(12); act(A,0); run(2);
        CHECK(said.size()==k+1 && said.back()==std::string("Switched to ")+names[i][1]+".",names[i][0]); }
      // The foe's switches, and both in Where Am I.
      k=said.size(); act(B,rec("BR_A_SWICH_GUN1")); run(10); CHECK(said.size()==k+1 && said.back()=="Foe switched to Gun.","weapon: foe switch says Foe");
      act(B,0); run(2); CHECK(where()==base+" Holding Gun. Foe holding Gun.","weapon: where names both weapons");
      act(B,rec("BR_A_SPEAR3")); run(12); act(B,0); run(2); CHECK(where()==base+" Holding Gun. Foe holding Spear.","weapon: foe's plain attack updates the foe's weapon");
      // Names that are not a weapon action leave the weapon held alone.
      const char* bad[]={"HP_L_CATACLYSM","BR_L_SMASH2","BR_X_SWICH_KATA","BR_LSWICH_KATA","BR_LxSWICH_KATA","XR_L_SWICH_KATA","BRxB_SWICH_KATA","BR_B_SWICH_BOW","BR_B_SWICHKATA","BR_B_SWICHxKATA","BR_B_KAT","br_b_swich_kata",""};
      for(const char* nm: bad){ k=said.size(); act(A,rec(nm)); run(12); act(A,0); run(2); CHECK(said.size()==k && where()==base+" Holding Gun. Foe holding Spear.",(std::string("weapon: ignores '")+nm+"'").c_str()); }
      { uint32_t p=rec("BR_B_SWICH_KATA"); ram[p-0x10+3]=0; k=said.size(); act(A,p); run(12); act(A,0); run(2); CHECK(said.size()==k,"weapon: a name cut off after BR_ is ignored"); }
      // Pointers that cannot be an action record.
      { uint32_t good=rec("BR_B_SWICH_KATA"); k=said.size();
        act(A,0x01000000u); put(0x01000000u,"BR_B_SWICH_KATA"); run(12); act(A,0); run(2); CHECK(said.size()==k,"weapon: action outside RAM is ignored");
        act(A,good+2); put(good+2,"BR_B_SWICH_KATA"); run(12); act(A,0); run(2); CHECK(said.size()==k,"weapon: misaligned action is ignored");
        act(A,0x08800000u); put(0x08800000u,"BR_B_SWICH_KATA"); run(12); act(A,0); run(2); CHECK(said.size()==k,"weapon: name before RAM is ignored");
        act(A,0x0A000000u); put(0x0A000000u,"BR_B_SWICH_KATA"); run(12); act(A,0); run(2); CHECK(said.size()==k,"weapon: action past RAM with its name inside is ignored");
        ram[P+0x14]=0x09700000u; ram[0x101C]=rec("BR_B_SWICH_KATA"); run(12); CHECK(said.size()==k,"weapon: no player, no fighter read");
        ram[0x101C]=0; ram[P+0x14]=A; act(A,0); run(2); }
      // The record follows the pointer: the same record changing name is weighed as it settled.
      { uint32_t p=rec("BR_B_SWICH_STAF"); k=said.size(); act(A,p); run(10); CHECK(said.size()==k+1 && said.back()=="Switched to Staff.","weapon: staff");
        put(p,"BR_B_SWICH_SPEA"); run(30); CHECK(said.size()==k+1,"weapon: an action is weighed once, when it settles"); act(A,0); run(2); }
      // The player can be the second listed fighter.
      ram[P+0x14]=B; run(2); k=said.size(); act(B,rec("BR_B_SWICH_KATA")); act(A,rec("BR_B_SWICH_CROS")); run(10);
      CHECK(said.size()==k+2,"weapon: both sides switching together are both said");
      { bool own=false, foe=false; for(size_t i=k;i<said.size();i++){ own|=said[i]=="Switched to Katana."; foe|=said[i]=="Foe switched to Crossbow."; } CHECK(own && foe,"weapon: player as the second fighter"); }
      act(A,0); act(B,0); ram[P+0x14]=A; run(2);
      // A new fight forgets the weapons and who switches.
      off(); run(2); k=said.size(); CHECK(where().find("olding")==std::string::npos,"weapon: overlay gone, no weapon");
      on(); run(140); CHECK(where()==base,"weapon: next fight starts with no weapon");
      k=said.size(); act(A,kat2); run(12); act(A,0); run(2); CHECK(said.size()==k && where()==base,"weapon: next fight's plain attacks wait for a switch again");
      // Through the real queue: both sides' lines are heard.
      { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
        oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
        h.announce_q=Q; h.now_ms=0;
        auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
        qrun(10); qsaid.clear(); act(A,rec("BR_B_SWICH_AXE")); qrun(2); act(B,rec("BR_B_SWICH_SWOR")); qrun(8); act(A,rec("BR_B_SWICH_GUN1")); qrun(200);
        auto heard=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
        CHECK(heard("Switched to Axe.") && heard("Foe switched to Sword.") && heard("Switched to Gun."),"queue: own and foe weapon lines queue apart");
        h.announce_q=nullptr; oga::announce_destroy(Q); }
      act(A,0); act(B,0); ram[A+0xD5C]=T; ram[B+0xD5C]=T; run(2); }
    // Addendum 66: the lock-on beacon. The player's target word (fighter+0x1114) names the foe;
    // positions at fighter+0x80/+0x84/+0x88 give the distance the host beacon beeps by.
    { auto fl=[&](uint32_t at,float v){ uint32_t w; memcpy(&w,&v,4); ram[at]=w; };
      auto pos=[&](uint32_t f,float x,float y,float z){ fl(f+0x80,x); fl(f+0x84,y); fl(f+0x88,z); };
      ram[P+0x14]=A; ram[A+0x1114]=0; pos(A,0,0,0); pos(B,3,4,0); hud(1000,73,338,117,133); on(); run(20);
      CHECK(snap().battle && !snap().locked,"beacon: no target, battle but not locked");
      ram[A+0x1114]=B; { oga::CueSnapshot cs=snap(); CHECK(cs.locked && cs.dist>4.99f && cs.dist<5.01f,"beacon: target is the foe, locked at 5 units"); }
      pos(A,1,-2,10); pos(B,1,-2,-20); { oga::CueSnapshot cs=snap(); CHECK(cs.locked && cs.dist>29.99f && cs.dist<30.01f,"beacon: distance follows both fighters"); }
      ram[A+0x1114]=0x09700000u; CHECK(!snap().locked,"beacon: target that is not the foe is not locked");
      ram[A+0x1114]=B; fl(B+0x84,std::nanf("")); CHECK(!snap().locked,"beacon: NaN position is not locked");
      fl(B+0x84,2e7f); CHECK(!snap().locked,"beacon: wild position is not locked");
      pos(B,0,0,0); ram[P+0x14]=B; ram[B+0x1114]=A; CHECK(snap().locked,"beacon: player as the second fighter locks on the first");
      // The on-demand foe query (NextAlly or NextEnemy in a fight).
      ram[P+0x14]=A; ram[A+0x1114]=0; pos(A,0,0,0); pos(B,3,4,0);
      k=said.size(); a->command(oga::Command::NextAlly); CHECK(said.size()==k+1 && said.back()=="Foe 5 away.","foe query: distance, level (4 up is not above)");
      pos(B,0,12,5); a->command(oga::Command::NextEnemy); CHECK(said.back()=="Foe 13 away, above you.","foe query: above");
      pos(A,0,12,5); pos(B,0,0,0); a->command(oga::Command::NextAlly); CHECK(said.back()=="Foe 13 away, below you.","foe query: below");
      // Addendum 72: which way, from the player in the frame of the camera (eye at P+0xE0,
      // looked-at point at P+0xF0). Looking down -z, +x is right.
      { auto cam=[&](float ex,float ey,float ez,float tx,float ty,float tz){ fl(P+0xE0,ex); fl(P+0xE4,ey); fl(P+0xE8,ez); fl(P+0xF0,tx); fl(P+0xF4,ty); fl(P+0xF8,tz); };
        auto ask=[&](){ a->command(oga::Command::NextEnemy); return said.back(); };
        cam(0,3,10, 0,1,0); pos(A,0,0,0);
        pos(B,3,4,0);   CHECK(ask()=="Foe 5 away, right.","foe side: right");
        pos(B,-1,0,-5); CHECK(ask()=="Foe 5 away, ahead.","foe side: a little left is still ahead");
        pos(B,-4,0,-3); CHECK(ask()=="Foe 5 away, ahead left.","foe side: ahead left");
        pos(B,-4,0,0);  CHECK(ask()=="Foe 4 away, left.","foe side: left");
        pos(B,-3,0,4);  CHECK(ask()=="Foe 5 away, behind left.","foe side: behind left");
        pos(B,1,0,6);   CHECK(ask()=="Foe 6 away, behind.","foe side: behind");
        pos(B,4,0,3);   CHECK(ask()=="Foe 5 away, behind right.","foe side: behind right");
        pos(B,4,0,-3);  CHECK(ask()=="Foe 5 away, ahead right.","foe side: ahead right");
        pos(B,-4,12,-3); CHECK(ask()=="Foe 13 away, ahead left, above you.","foe side: with above");
        pos(A,5,0,5); pos(B,1,0,2); CHECK(ask()=="Foe 5 away, ahead left.","foe side: measured from the player, not the camera");
        pos(A,0,0,0); cam(10,3,0, 0,1,0); pos(B,0,0,-4); CHECK(ask()=="Foe 4 away, right.","foe side: turns with the camera");
        cam(10,3,0, 10,1,0); CHECK(ask()=="Foe 4 away.","foe side: camera looking straight down, no side");
        cam(0,3,10, 0,1,0); fl(P+0xF8,std::nanf("")); CHECK(ask()=="Foe 4 away.","foe side: NaN camera, no side");
        fl(P+0xF8,0); fl(P+0xE0,2e7f); CHECK(ask()=="Foe 4 away.","foe side: wild camera, no side");
        cam(0,3,10, 0,1,0); pos(B,0.2f,6,0); CHECK(ask()=="Foe 6 away, above you.","foe side: foe straight above, no side");
        cam(0,0,0, 0,0,0); }
      fl(B+0x80,std::nanf("")); k=said.size(); a->command(oga::Command::NextAlly); CHECK(said.size()==k,"foe query: NaN position says nothing");
      pos(B,0,0,0);
      ram[P+0x14]=A; off(); run(2); { oga::CueSnapshot cs=snap(); CHECK(!cs.battle && !cs.locked,"beacon: overlay gone, no beacon"); }
      k=said.size(); a->command(oga::Command::NextAlly); CHECK(said.size()==k,"foe query: no fight, nothing said");
      on(); ram[C]=0; run(140); k=said.size(); a->command(oga::Command::NextAlly); CHECK(said.size()==k,"foe query: overlay resident but no fight HUD, nothing said"); off(); run(2);
      ram[A+0x1114]=0; ram[B+0x1114]=0; }
    ram[0x089D6A10]=0; ram[0x089D4958]=0; off(); ram[C]=0; run(2); }
  // Addendum 65: the battle's pop-up banners. Nine lines behind the handle *(0x089D6A10)+0x7A8,
  // filed into a list at *(0x089D4DC8)+0x69C0: entries of 0x20 from +0x74 (fighter, drawn text,
  // handle at +0x18, line at +0x1C), the number in use at +0x134.
  { const uint32_t L=0x08B87668u, P=0x08BAE9F0u, A=0x09749190u, B=0x09756A00u, H=L+0x7A8u, T=0x096CA750u, G=0x08BA77D0u, LS=G+0x69C0u;
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    const char* names[9]={"Bravery Break!","EX Break!","Assist Break!","EX Revenge!","Assist Lock!","Assist Fully Charged!","Assist Appears!","Assist Charged!","Assist Change!"};
    ram[T]=9; uint32_t offw=0x40;
    for(uint32_t i=0;i<9;i++){ std::vector<uint8_t> v{0x1C,0x00};
      for(const char* c=names[i];*c;c++){ uint32_t g; if(*c==' '){ v.push_back(0x20); continue; }
        if(*c>='A'&&*c<='Z') g=0x60+(*c-'A'); else if(*c>='a'&&*c<='z') g=0x7A+(*c-'a'); else g=0x12D;
        if(g<0x80) v.push_back((uint8_t)g); else { v.push_back((uint8_t)(0x80|(g&0x7F))); v.push_back((uint8_t)(g>>7)); } }
      v.push_back(0); ram[T+2+2*i]=offw; uint32_t a=T+2*offw; ram[a]=(uint32_t)v.size();
      for(size_t j=0;j<v.size();j++) ram[a+2+(uint32_t)j]=v[j]; offw+=(uint32_t)(v.size()+3)/2+1; }
    ram[H]=9; ram[H+4]=T; ram[0x089D6A10]=L; ram[L+0x38]=A; ram[L+0x3C]=B; ram[0x089D4958]=P; ram[P+0x14]=A; ram[0x089D4DC8]=G;
    uint32_t drawn=0x08BF2600u;
    auto ban=[&](int i,uint32_t who,int line){ uint32_t e=LS+0x74u+0x20u*(uint32_t)i; ram[e]=who; ram[e+4]=line>=0?(drawn+=0x10):0u; ram[e+0x18]=H; ram[e+0x1C]=(uint32_t)line; };
    auto used=[&](int n){ ram[LS+0x134]=(uint32_t)n; };
    used(0); on(); hud(1000,100,500,50,133); run(140);
    k=said.size(); ban(0,B,3); used(1); run(1); CHECK(said.size()==k+1 && said.back()=="Foe EX Revenge!","banner: foe's banner names the foe");
    run(20); CHECK(said.size()==k+1,"banner: a banner staying up is not repeated");
    ban(0,B,-1); used(0); run(2); ban(0,A,5); used(1); run(1); CHECK(said.back()=="Assist Fully Charged!","banner: own banner, slot reused");
    k=said.size(); ban(1,A,4); ban(2,B,7); used(3); run(1); CHECK(said.size()==k+1 && said.back()=="Assist Lock! Foe Assist Charged!","banner: two at once go as one line");
    k=said.size(); ban(3,A,6); run(2); CHECK(said.size()==k,"banner: entry past the number in use is silent");
    used(0); run(2); for(int i=0;i<4;i++) ban(i,0,-1);
    k=said.size(); ban(0,0x09700000u,3); used(1); run(2); CHECK(said.size()==k,"banner: credited to neither fighter is silent");
    ban(0,A,9); run(2); CHECK(said.size()==k,"banner: line past the table is silent");
    { uint32_t e=LS+0x74u; ram[e]=A; ram[e+4]=(drawn+=0x10); ram[e+0x18]=H+4; ram[e+0x1C]=3; run(2); CHECK(said.size()==k,"banner: another handle is silent"); }
    ban(0,0,-1); used(0); run(2);
    // Breaks: said who was broken, a second before the stage pool empties, and the pool's own
    // BREAK line then stays quiet for that break.
    k=said.size(); ban(0,B,0); used(1); run(1); CHECK(said.size()==k+1 && said.back()=="You're broken.","banner: foe's Bravery Break says you're broken");
    run(30); ram[C+0x08]=0; ram[C+0xB0]=0; ram[C+0x5C]=183; run(2); CHECK(said.size()==k+1,"banner: pool BREAK after the banner is not said again");
    ban(0,0,-1); used(0); ram[C+0xB0]=133; ram[C+0x08]=40; run(200);
    k=said.size(); ban(0,A,1); used(1); run(1); CHECK(said.size()==k+1 && said.back()=="Foe broken. EX Break!","banner: own EX Break says the foe is broken and the kind");
    ban(0,0,-1); used(0); run(200);
    k=said.size(); ram[C+0x5C]=0; ram[C+0xB0]=0; ram[C+0x08]=173; run(2); CHECK(said.size()==k+1 && said.back()=="Foe broken.","banner: a break with no banner is still said from the pool");
    ram[C+0xB0]=133; ram[C+0x5C]=40; run(2);
    k=said.size(); ban(0,B,2); used(1); run(1); CHECK(said.back()=="You're broken. Foe Assist Break!","banner: foe's Assist Break");
    ban(0,0,-1); used(0); run(200);
    k=said.size(); ram[C+0x08]=0; ram[C+0xB0]=0; ram[C+0x5C]=173; run(2); CHECK(said.size()==k+1 && said.back()=="You're broken.","banner: quiet window has run out, pool BREAK said again");
    ram[C+0xB0]=133; ram[C+0x08]=40; run(2);
    k=said.size(); off(); ban(0,B,3); used(1); run(3); CHECK(said.size()==k,"banner: overlay gone, silent");
    on(); ram[H]=8; run(3); CHECK(said.size()==k,"banner: handle count not 9 is silent");
    ram[H]=9; ram[LS+0x134]=7; run(3); CHECK(said.size()==k,"banner: number in use past six is silent");
    ban(0,0,-1); used(0);
    ram[0x089D6A10]=0; ram[0x089D4958]=0; ram[0x089D4DC8]=0; off(); ram[C]=0; run(2); }
  // Addendum 67: the tutorial's picture pages. Screen at *(0x08B86C64) (class 0x08AFB520), page set
  // at +0x28 (+0x24 loaded, +0x28 showing, +0x30 keys, +0x3C key count, byte +0x44 loaded flag);
  // records of 16 bytes at *(0x089D77FC), count at *(*(0x089D77F8)+8): key, then pictures at +8.
  { const uint32_t S=0x08C40000u, T=0x08C41000u, T2=0x08C42000u, R=0x08C43000u, HD=0x08C44000u;
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    auto starts=[&](const std::string& s,const char* p){ return s.compare(0,strlen(p),p)==0; };
    auto ends=[&](const std::string& s,const char* p){ size_t m=strlen(p); return s.size()>=m && s.compare(s.size()-m,m,p)==0; };
    auto rec=[&](int i,uint32_t key,int p0,int p1,int p2){ uint32_t e=R+16u*(uint32_t)i; ram[e]=key; ram[e+8]=(uint16_t)p0; ram[e+10]=(uint16_t)p1; ram[e+12]=(uint16_t)p2; };
    auto set=[&](uint32_t t,int loaded,int page,uint32_t k0,uint32_t k1,int nk){ ram[t+0x24]=(uint32_t)loaded; ram[t+0x28]=(uint32_t)page; ram[t+0x30]=k0; ram[t+0x34]=k1; ram[t+0x3C]=(uint32_t)nk; ram[t+0x44]=1; };
    ram[0x089D77FC]=R; ram[0x089D77F8]=HD; ram[HD+8]=4;
    rec(0,1,1,2,-1); rec(1,2,5,6,-1); rec(2,3,7,-1,-1); rec(3,4,64,-1,-1);
    ram[0x08B86C64]=S; ram[S]=0x08AFB520u; ram[S+0x28]=T; set(T,2,0,2,0,1);
    on(); k=said.size(); run(1);
    CHECK(said.size()==k+1 && starts(said.back(),"Fill the EX Gauge and enter EX Mode!") && ends(said.back(),"press R and Square to enter EX Mode! Cross for next."),"tutorial: page on show is read, with Cross for next");
    run(20); CHECK(said.size()==k+1,"tutorial: a page staying up is not repeated");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && starts(said.back(),"Fill the EX Gauge"),"tutorial: Where Am I repeats the page");
    ram[T+0x28]=1; run(1); CHECK(said.size()==k+3 && starts(said.back(),"The ultimate technique: EX Burst!"),"tutorial: Cross to the second picture reads it");
    k=said.size(); set(T2,3,1,3,1,2); ram[S+0x28]=T2; run(1); CHECK(said.size()==k+1 && starts(said.back(),"Bravery attacks: use Circle"),"tutorial: pictures gathered across two records in order");
    ram[T2+0x28]=2; run(1); CHECK(said.size()==k+2 && starts(said.back(),"HP attacks: use Square"),"tutorial: third picture of the set");
    k=said.size(); ram[S+0x28]=T; ram[T+0x28]=1; run(1); CHECK(said.size()==k+1 && starts(said.back(),"The ultimate technique"),"tutorial: another page set on show is read");
    k=said.size(); ram[T+0x44]=0; run(3); CHECK(said.size()==k,"tutorial: pictures not loaded yet is silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && !starts(said.back(),"The ultimate"),"tutorial: Where Am I falls through when no page is up");
    ram[T+0x44]=1; run(1); CHECK(said.size()==k+2 && starts(said.back(),"The ultimate technique"),"tutorial: same page coming back is read again");
    k=said.size(); ram[S]=0x08AFB524u; run(3); CHECK(said.size()==k,"tutorial: another screen class is silent");
    ram[S]=0x08AFB520u; set(T,1,1,2,0,1); run(3); CHECK(said.size()==k,"tutorial: page past the pictures loaded is silent");
    ram[T+0x28]=0; ram[T+0x24]=4; run(3); CHECK(said.size()==k,"tutorial: more than three pictures is silent");
    set(T,2,0,9,2,2); run(3); CHECK(said.size()==k,"tutorial: key with no record is silent");
    set(T,1,0,4,0,1); run(3); CHECK(said.size()==k,"tutorial: picture past 63 is silent");
    ram[HD+8]=0; set(T,2,0,2,0,1); run(3); CHECK(said.size()==k,"tutorial: empty record table is silent");
    ram[HD+8]=4; off(); run(3); CHECK(said.size()==k,"tutorial: overlay gone is silent");
    on(); ram[0x08B86C64]=0; run(3); CHECK(said.size()==k,"tutorial: no screen is silent");
    ram[0x089D77FC]=0; ram[0x089D77F8]=0; off(); run(2); }
  // Addendum 68: the fight's end. *(0x08B0CF20) is the end object R: R+0xA4 the result (-1 while
  // fighting, 0x3F/0x40 won, 0x41 lost), byte R+0xA8 1 when you won; R+0xD4 the voice record
  // (key at +0x10), R+0x388C+4 the subtitle's text object. Lines from the table at 0x09B6C2B0.
  { const uint32_t R=0x08C50000u, REC=0x08C58000u, VT=0x09B6C2B0u, D=0x08C60000u;
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    uint32_t next=0x40;
    auto line=[&](int key,const char* s){ uint32_t a=D+next; ram[D+8+4*(uint32_t)key]=next/4; size_t L=strlen(s); ram[a]=(uint32_t)(2*L+2);
      for(size_t i=0;i<L;i++) ram[a+4+2*(uint32_t)i]=(uint8_t)s[i]; ram[a+4+2*(uint32_t)L]=0; next+=(uint32_t)((8+2*L+3)/4*4); };
    ram[VT]=8; ram[VT+4]=D; ram[D]=0x3446464Fu; line(5,"What'd you expect?"); line(6,"How  could\nI lose?");
    auto res=[&](uint32_t code,int won){ ram[R+0xA4]=code; ram[R+0xA8]=(uint32_t)won; };
    auto sub=[&](uint32_t obj,int key){ ram[R+0xD4]=REC; ram[REC+0x10]=(uint32_t)(uint16_t)key; ram[R+0x388C+4]=obj; };
    ram[0x08B0CF20]=R; ram[R]=0x0969C4E0u; res(0xFFFFFFFFu,0); sub(0,5); ram[R+0xD4]=0;
    on(); k=said.size(); run(5); CHECK(said.size()==k,"fight end: fight running is silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back().find("Victory")==std::string::npos,"fight end: Where Am I during the fight says no result");
    k=said.size(); res(0x3F,1); run(1); CHECK(said.size()==k+1 && said.back()=="Victory!","fight end: a win says Victory");
    run(20); CHECK(said.size()==k+1,"fight end: Victory is said once");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Victory!","fight end: Where Am I gives the result before the line");
    k=said.size(); sub(0x08C70000u,5); run(1); CHECK(said.size()==k+1 && said.back()=="What'd you expect?","fight end: the winner's line is read as its subtitle comes up");
    run(20); CHECK(said.size()==k+1,"fight end: the line is read once");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Victory! What'd you expect?","fight end: Where Am I gives the result and the line");
    k=said.size(); ram[R+0x388C+4]=0; run(2); sub(0x08C70000u,6); run(1); CHECK(said.size()==k+1 && said.back()=="How could I lose?","fight end: a new subtitle is read, spaces and line breaks tidied");
    k=said.size(); res(0xFFFFFFFFu,0); sub(0,5); run(2); res(0x41,0); run(1); CHECK(said.size()==k+1 && said.back()=="Defeat.","fight end: a loss says Defeat");
    k=said.size(); res(0xFFFFFFFFu,0); run(2); res(0x40,1); run(1); CHECK(said.size()==k+1 && said.back()=="Victory!","fight end: the other win code says Victory");
    k=said.size(); res(0xFFFFFFFFu,0); run(2); res(0x3F,1); run(1); CHECK(said.size()==k+1 && said.back()=="Victory!","fight end: a second win in a row says Victory again");
    k=said.size(); res(0xFFFFFFFFu,0); run(2); res(0x3F,0); run(3); CHECK(said.size()==k,"fight end: a win code with the lost flag is silent");
    res(0x41,1); run(3); CHECK(said.size()==k,"fight end: a loss code with the won flag is silent");
    res(0x50,1); run(3); CHECK(said.size()==k,"fight end: an unknown code is silent");
    res(0x3F,1); ram[R]=0; run(3); CHECK(said.size()==k,"fight end: end object gone is silent");
    ram[R]=0x0969C4E0u; off(); run(3); CHECK(said.size()==k,"fight end: overlay gone is silent");
    on(); run(3); CHECK(said.size()==k,"fight end: overlay back with the last result still there (the next fight loading) is silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back().find("Victory")==std::string::npos,"fight end: Where Am I while the next fight loads says no result");
    k=said.size(); res(0xFFFFFFFFu,0); run(2); res(0x3F,1); run(1); CHECK(said.size()==k+1 && said.back()=="Victory!","fight end: the next fight's win is said");
    k=said.size(); sub(0x08C71000u,7); run(3); CHECK(said.size()==k,"fight end: a key with no line is silent");
    sub(0x08C72000u,9); run(3); CHECK(said.size()==k,"fight end: a key past the table is silent");
    ram[D]=0; sub(0x08C73000u,5); run(3); CHECK(said.size()==k,"fight end: a table without its FOF4 mark is silent");
    ram[D]=0x3446464Fu; ram[R+0xD4]=0; ram[R+0x388C+4]=0x08C74000u; run(3); CHECK(said.size()==k,"fight end: no voice record is silent");
    ram[0x08B0CF20]=0; ram[VT]=0; ram[VT+4]=0; off(); run(2); }
  // Addendum 69: the line before a fight. *(0x08B11E28) is the line object Y: subtitle at Y+0xA0
  // (+4 text object whose +4 is the length, +0x18 shown), runner *(*(Y+0x90)+0x10) with the
  // command at +4 (opcode 0xD, word 2 the line), records at Y+0x78+16*i (key at +0x10).
  { const uint32_t Y=0x08C80000u, M=0x08C81000u, RN=0x08C82000u, CMD=0x08C83000u, R0=0x08C84000u, R1=0x08C85000u, TX=0x08C86000u, VT=0x09B6C2B0u, D=0x08C90000u;
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    uint32_t next=0x40;
    auto line=[&](int key,const char* s){ uint32_t a=D+next; ram[D+8+4*(uint32_t)key]=next/4; size_t L=strlen(s); ram[a]=(uint32_t)(2*L+2);
      for(size_t i=0;i<L;i++) ram[a+4+2*(uint32_t)i]=(uint8_t)s[i]; ram[a+4+2*(uint32_t)L]=0; next+=(uint32_t)((8+2*L+3)/4*4); };
    ram[VT]=8; ram[VT+4]=D; ram[D]=0x3446464Fu; line(2,"Some things in life you just do."); line(3,"Ready when you are."); line(4,"Same size line here.");
    ram[0x08B11E28]=Y; ram[Y+0x90]=M; ram[M+0x10]=RN; ram[Y+0x78]=R0; ram[Y+0x88]=R1; ram[R0+0x10]=2; ram[R1+0x10]=3;
    auto show=[&](uint32_t tx,int len,int i){ ram[Y+0xA4]=tx; ram[tx+4]=(uint32_t)len; ram[Y+0xB8]=1; if(i>=0){ ram[RN+4]=CMD; ram[CMD]=0xD; ram[CMD+8]=(uint32_t)i; } else ram[RN+4]=0; };
    auto hide=[&](){ ram[Y+0xB8]=0; ram[RN+4]=0; };
    on(); k=said.size(); run(3); CHECK(said.size()==k,"line before a fight: nothing shown is silent");
    show(TX,32,0); run(1); CHECK(said.size()==k+1 && said.back()=="Some things in life you just do.","line before a fight: the line is read as it appears");
    ram[RN+4]=0; run(20); CHECK(said.size()==k+1,"line before a fight: read once while it stays");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()=="Some things in life you just do.","line before a fight: Where Am I repeats it");
    k=said.size(); hide(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()!="Some things in life you just do.","line before a fight: Where Am I moves on once it is gone");
    k=said.size(); show(TX+0x100,19,1); run(1); CHECK(said.size()==k+1 && said.back()=="Ready when you are.","line before a fight: the other fighter's line");
    k=said.size(); hide(); run(2); show(TX,32,-1); run(1); CHECK(said.size()==k+1 && said.back()=="Some things in life you just do.","line before a fight: with no command, the one line of that length is taken");
    k=said.size(); hide(); run(2); ram[R1+0x10]=4; show(TX,20,1); ram[R0+0x10]=4; ram[RN+4]=0; run(3); CHECK(said.size()==k,"line before a fight: two lines of that length and no command is silent");
    ram[R0+0x10]=2; ram[R1+0x10]=3; hide(); run(2); show(TX,25,0); run(3); CHECK(said.size()==k,"line before a fight: length not matching the command's line is silent");
    hide(); run(2); show(TX,32,2); run(3); CHECK(said.size()==k,"line before a fight: a third line is silent");
    hide(); run(2); show(TX,32,0); ram[CMD]=0xB; run(3); CHECK(said.size()==k+1 && said.back()=="Some things in life you just do.","line before a fight: another command falls back to the length");
    k=said.size(); hide(); run(2); show(TX,32,0); ram[Y+0xB8]=2; run(3); CHECK(said.size()==k,"line before a fight: not shown is silent");
    ram[Y+0xB8]=1; ram[Y+0xA4]=0; run(3); CHECK(said.size()==k,"line before a fight: no text object is silent");
    ram[Y+0xA4]=TX; off(); run(3); CHECK(said.size()==k,"line before a fight: overlay gone is silent");
    on(); ram[0x08B11E28]=0; run(3); CHECK(said.size()==k,"line before a fight: no line object is silent");
    ram[VT]=0; ram[VT+4]=0; off(); run(2); }
  // Addendum 70: the Next prompt once a fight has loaded. *(0x08B86C64) is the running loading
  // screen, class 0x08AFB520, phase at +0x5C (3 while Next waits for Cross).
  { const uint32_t O=0x09FFE5C0u;
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    ram[0x08B86C64]=O; ram[O]=0x08AFB520u; ram[O+0x5C]=1;
    on(); k=said.size(); run(3); CHECK(said.size()==k,"next prompt: still loading is silent");
    ram[O+0x5C]=3; run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","next prompt: said when Next comes up");
    run(30); CHECK(said.size()==k+1,"next prompt: said once while it waits");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()=="Loaded. Cross to start.","next prompt: Where Am I repeats it");
    k=said.size(); ram[O+0x5C]=4; run(2); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()!="Loaded. Cross to start.","next prompt: Where Am I moves on after Cross");
    k=said.size(); ram[O+0x5C]=3; run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","next prompt: said again the next time");
    k=said.size(); ram[O+0x5C]=1; run(2); ram[O]=0x08AFB524u; ram[O+0x5C]=3; run(3); CHECK(said.size()==k,"next prompt: another class is silent");
    ram[O]=0x08AFB520u; ram[0x08B86C64]=0; run(3); CHECK(said.size()==k,"next prompt: no loading screen is silent");
    ram[0x0A000000]=0x08AFB520u; ram[0x0A00005C]=3; ram[0x08B86C64]=0x0A000000u; run(3); CHECK(said.size()==k,"next prompt: a pointer outside RAM is silent"); ram[0x0A000000]=0; ram[0x0A00005C]=0;
    ram[0x08B86C64]=O; off(); run(3); CHECK(said.size()==k,"next prompt: overlay gone is silent");
    on(); run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","next prompt: overlay back, said");
    ram[0x08B86C64]=0; ram[O]=0; ram[O+0x5C]=0; off(); run(2); }
  // Addendum 98: the VS screen (loading phase 2, no tutorial page) and Opponent Info (phase 3,
  // L+0x24 its object). Names and stages come from the screen's pak at L+0x88; the battle setup
  // G=0x09AFB8A0 (side x 0x1060) holds each side's enemy key at +0xF3C and the stage at +0x25AC.
  { const uint32_t L=0x09FFE5C0u, R0=0x09FFE6A0u, R1=0x09FFEE18u, P=0x08CC0000u, G=0x09AFB8A0u, NL=0x08AFB6E8u;
    const uint32_t SH=0x08CC4000u, ST=0x08CC4100u, EH=0x08CC5000u, ET=0x08CC5100u, O=0x095D1C50u;
    const uint32_t GD=0x08CC6000u, GC=0x08CC6800u, GN=0x08CC7000u, ID=0x08CC8000u, IC=0x08CC8800u, IN=0x08CC9000u, M0=0x08CCA000u, M1=0x08CCA100u;
    std::vector<uint32_t> keys;
    auto W=[&](uint32_t ad,uint32_t v){ ram[ad]=v; keys.push_back(ad); };
    auto table=[&](uint32_t at,const std::vector<std::u16string>& ls){ uint32_t nl=(uint32_t)ls.size(); W(at,nl); uint32_t off=1+nl;
      for(uint32_t i=0;i<nl;i++){ W(at+2+2*i,off); uint32_t a2=at+2*off; W(a2,2*(uint32_t)(ls[i].size()+1)); for(size_t c=0;c<ls[i].size();c++) W(a2+2+2*(uint32_t)c,ls[i][c]); W(a2+2+2*(uint32_t)ls[i].size(),0); off+=2+(uint32_t)ls[i].size(); } };
    auto u16s=[&](uint32_t at,const std::u16string& s){ for(size_t c=0;c<s.size();c++) W(at+2*(uint32_t)c,s[c]); W(at+2*(uint32_t)s.size(),0); };
    auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
    auto on=[&](){ ram[0x08ABE9F4]=0xAFB3002Cu; ram[0x08ABE9F8]=0x00809825u; };
    auto off=[&](){ ram[0x08ABE9F4]=0; ram[0x08ABE9F8]=0; };
    // The pak: table 1 names, table 3 stages.
    W(P,0x7373656Du); W(P+4,0x6B617020u); W(P+0xA,4); W(P+0x10+8,0x1000); W(P+0x10+24,0x2000);
    table(P+0x1000,{u"Bartz",u"Vaan",u"Fallacious Wanderer",u"Idle Sky Pirate"}); table(P+0x2000,{u"Pandaemonium",u"Old Chaos Shrine"});
    W(NL+8*9,0); W(NL+8*9+4,2); W(NL+8*30,1); W(NL+8*30+4,3); W(NL+8*12,9); W(NL+8*12+4,9);
    W(G,9); W(G+0xF3C,0xFFFF); W(G+0x1060,30); W(G+0x1060+0xF3C,0xFFFF); W(G+0x25AC,21);
    W(0x089D6C10,SH); W(SH,ST); W(ST+4,3); W(ST+8,4); W(ST+8+0x4A,0); W(ST+8+0x5C,21); W(ST+8+0x5C+0x4A,1); W(ST+8+0xB8,22); W(ST+8+0xB8+0x4A,0xFFFF);
    W(0x089D73A8,EH); W(EH,ET); W(ET+4,2); W(ET+8,0x47); W(ET+8+3,1); W(ET+8+0x24,0x4A); W(ET+8+0x24+3,0);
    W(0x08B86C64,L); W(L,0x08AFB520u); W(L+0x5C,2); W(L+0x34,R0); W(L+0x38,R1); W(L+0x88,P); W(L+0x24,0); W(L+0x28,0);
    W(R0,9); W(R0+1,1); W(R1,30); W(R1+1,1);
    const std::string VS="Bartz, level 1, versus Vaan, level 1. Stage: Old Chaos Shrine. Cross for next.";
    k=said.size(); off(); run(3); CHECK(said.size()==k,"vs: overlay gone, silent");
    on(); run(1); CHECK(said.size()==k+1 && said.back()==VS,"vs: the VS screen is read");
    run(5); CHECK(said.size()==k+1,"vs: read once while it stays");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()==VS,"vs: Where Am I repeats it");
    // A tutorial page in this phase: no VS screen (its own reader speaks for it).
    k=said.size(); W(L+0x28,0x08CCB000u); W(0x08CCB044u,1); run(2); a->command(oga::Command::WhereAmI); CHECK(said.empty() || said.back()!=VS,"vs: a tutorial page, not the VS screen");
    k=said.size(); W(0x08CCB044u,0); run(1); CHECK(said.size()==k+1 && said.back()==VS,"vs: a page set with no page up, the VS screen again");
    W(L+0x28,0); run(2);
    // Each part missing.
    struct { uint32_t ad, v; const char* m; } bad[] = {
      {L,0x08AFB524u,"vs: another class, silent"}, {L+0x5C,1,"vs: loading phase, silent"}, {L+0x5C,4,"vs: Cross pressed, silent"},
      {R0,0,"vs: no fighter, silent"}, {R0,35,"vs: fighter past the list, silent"}, {R1,0xFF,"vs: negative fighter, silent"}, {R1+1,0,"vs: level 0, silent"},
      {R1+1,128,"vs: level past 127, silent"}, {L+0x34,R0+2,"vs: unaligned record, silent"}, {L+0x38,0,"vs: no foe record, silent"},
      {NL+8*30,7,"vs: name line past the table, silent"}, {P,0,"vs: not a mess pak, silent"}, {0x08B86C64,0x0A000000u,"vs: screen outside RAM, silent"} };
    for(auto& b: bad){ uint32_t keep=ram[b.ad]; W(L+0x5C,4); run(2); k=said.size(); ram[b.ad]=b.v; if(b.ad!=L+0x5C) ram[L+0x5C]=2; run(2); CHECK(said.size()==k,b.m); ram[b.ad]=keep; ram[L+0x5C]=2; run(1); CHECK(said.size()==k+1 && said.back()==VS,"vs: back once whole"); }
    // The stage: missing, no name, or out of the table.
    auto vsAgain=[&](){ W(L+0x5C,4); run(1); W(L+0x5C,2); k=said.size(); run(1); };
    W(G+0x25AC,22); vsAgain(); CHECK(said.size()==k+1 && said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: a stage with no name");
    W(G+0x25AC,23); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: a stage not in the table");
    W(G+0x25AC,4); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Stage: Pandaemonium. Cross for next.","vs: the first stage");
    W(G+0x25AC,22); W(ST+8+0xB8+0x4A,5); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: a stage line past the table");
    W(ST+4,2000); W(ST+8+0x5C*1000,21); W(ST+8+0x5C*1000+0x4A,1); W(G+0x25AC,21); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: a stage table too long");
    W(ST+4,3); W(SH,0); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: no stage table");
    W(SH,ST); W(0x089D6C10,0); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: no stage holder");
    W(0x089D6C10,SH); W(ST+8+0xB8,0x10016); W(ST+8+0xB8+0x4A,0); W(G+0x25AC,22); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Vaan, level 1. Cross for next.","vs: a stage key is a whole word"); W(ST+8+0xB8,22); W(ST+8+0xB8+0x4A,0xFFFF); W(G+0x25AC,21);
    W(R0+1,12); W(R1+1,100); vsAgain(); CHECK(said.back()=="Bartz, level 12, versus Vaan, level 100. Stage: Old Chaos Shrine. Cross for next.","vs: two- and three-digit levels");
    W(R0+1,1); W(R1+1,1); vsAgain();
    W(R1+1,127); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus ?, level 127. Stage: Old Chaos Shrine. Cross for next.","vs: a level 127 foe has the hidden name (Scenario 000 ultimate foes)");
    W(R1+1,101); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus ?, level 101. Stage: Old Chaos Shrine. Cross for next.","vs: a level past 100 reads the hidden name");
    W(R0+1,127); vsAgain(); CHECK(said.back()=="?, level 127, versus ?, level 101. Stage: Old Chaos Shrine. Cross for next.","vs: the player side at level 127 too");
    W(R0+1,1); W(R1+1,1);
    // A manikin: the side's enemy record has byte 3 clear.
    W(ET+8+0x24,0x1E01004A); W(G+0x1060+0xF3C,0x4A); vsAgain(); CHECK(said.back()=="Bartz, level 1, versus Idle Sky Pirate, level 1. Stage: Old Chaos Shrine. Cross for next.","vs: a manikin foe");
    W(G+0x1060+0xF3C,0x47); vsAgain(); CHECK(said.back()==VS,"vs: an enemy record with byte 3 set, the fighter");
    W(G+0x1060+0xF3C,0x48); vsAgain(); CHECK(said.back()==VS,"vs: an enemy not in the table, the fighter");
    W(G+0x1060+0xF3C,0x4A); W(G+0x1060,12); vsAgain(); CHECK(said.back()==VS,"vs: the setup's fighter not the record's, the fighter");
    W(G+0x1060,30); W(ET+4,5000); W(ET+8+0x24*2500,0x4A); W(ET+8+0x24*2500+3,0); vsAgain(); CHECK(said.back()==VS,"vs: an enemy table too long, the fighter");
    W(ET+4,2); W(G+0xF3C,0x4A); W(G,9); W(G+0x1060+0xF3C,0xFFFF); vsAgain(); CHECK(said.back()=="Fallacious Wanderer, level 1, versus Vaan, level 1. Stage: Old Chaos Shrine. Cross for next.","vs: a manikin on the player's side");
    W(G+0xF3C,0xFFFF);
    k=said.size(); a->detach(); setfp(); a->attach(&h); on(); run(1); CHECK(said.size()==k+1 && said.back()==VS,"vs: read again after attaching");
    // Opponent Info: phase 3 and the object at L+0x24.
    W(O+0x38,O+0x50); W(O+0x3C,O+0xB0); W(O+0x40,O+0x144); W(O+0x44,0); W(O+0x48,1); W(O+0x4C,2); W(O+0xF3C,0); W(O+0xF44,R1);
    W(O+0x50+4,2); W(O+0x50+8,0); W(O+0x50+0x18,0x39); W(O+0x50+0x24,0x65);
    W(O+0xB0+4,1); W(O+0xB0+8,0); W(O+0xB0+0x18,0);
    W(O+0x144+4,1); W(O+0x144+8,0); W(O+0x144+0x18,0x143);
    const int stats[6]={1428,330,95,10,16,10}; for(uint32_t r=0;r<6;r++) W(O+0x3B0+0x14*r,(uint32_t)stats[r]);
    u16s(M0,u"FFXII - Esper Battle"); u16s(M1,u"FFXIII - Blinded by Light"); W(O+0xAC4,M0); W(O+0xAC8,M1); W(O+0xEC4,2); W(O+0xEC8,0);
    W(0x089D740C,GD); W(0x089D7408,GC); W(GC+8,2); W(GD,0x39); W(GD+2,0); W(GD+0x68,0x65); W(GD+0x6A,1);
    table(GN,{u"Buckler",u"Leather Armor"}); W(0x09B4E828,2); W(0x09B4E82C,GN);
    W(0x089D72BC,ID); W(0x089D72B8,IC); W(IC+8,2); W(ID,0); W(ID+2,0); W(ID+0x44,0x143); W(ID+0x46,1);
    table(IN,{u"Power Ring",u"Sky Pirate's Desire"}); W(0x09B49118,2); W(0x09B4911C,IN);
    const std::string OI="Opponent Info. Vaan, level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck 10. Equipment: Buckler, 1 of 2. Battle BGM: FFXII - Esper Battle. Cross to start.";
    k=said.size(); W(L+0x5C,3); run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","oi: no object, the Next prompt");
    W(L+0x24,O); W(L+0x5C,4); run(1); k=said.size(); W(L+0x5C,3); run(1); CHECK(said.size()==k+1 && said.back()==OI,"oi: Opponent Info is read, not the Next prompt");
    run(5); CHECK(said.size()==k+1,"oi: read once while it stays");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()==OI,"oi: Where Am I repeats it");
    k=said.size(); W(O+0x50+8,1); run(1); CHECK(said.size()==k+1 && said.back()=="Leather Armor, 2 of 2.","oi: Down, the next item");
    run(3); CHECK(said.size()==k+1,"oi: the item read once");
    W(O+0xF3C,1); run(1); CHECK(said.size()==k+2 && said.back()=="Accessories: Power Ring, 1 of 1.","oi: R, the Accessories page");
    W(O+0xF3C,2); run(1); CHECK(said.back()=="Battlegen: Sky Pirate's Desire, 1 of 1.","oi: R, the Battlegen page");
    W(O+0x144+4,0); W(O+0xF3C,0); run(1); W(O+0xF3C,2); run(1); CHECK(said.back()=="Battlegen: none.","oi: an empty page");
    W(O+0x144+4,1); W(O+0xF3C,0); run(1); CHECK(said.back()=="Equipment: Leather Armor, 2 of 2.","oi: back to Equipment, its cursor kept");
    k=said.size(); W(O+0xEC8,1); run(1); CHECK(said.size()==k+1 && said.back()=="Battle BGM: FFXIII - Blinded by Light.","oi: Right, the next music");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Opponent Info. Vaan, level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck 10. Equipment: Leather Armor, 2 of 2. Battle BGM: FFXIII - Blinded by Light. Cross to start.","oi: Where Am I with the moves");
    W(O+0xACC,M1); k=said.size(); W(O+0xEC8,2); run(2); CHECK(said.size()==k,"oi: music past the list, silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Opponent Info. Vaan, level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck 10. Equipment: Leather Armor, 2 of 2. Cross to start.","oi: Where Am I without the music");
    W(O+0xEC8,0); W(O+0xEC4,300); k=said.size(); run(2); CHECK(said.size()==k,"oi: too much music, silent");
    W(O+0xEC4,2); run(1); CHECK(said.back()=="Battle BGM: FFXII - Esper Battle.","oi: the music back");
    W(O+0xAC4,0); W(O+0xEC8,1); run(1); k=said.size(); W(O+0xEC8,0); run(2); CHECK(said.size()==k,"oi: music with no name, silent"); W(O+0xAC4,M0);
    W(O+0xAC4,0x0A000000u); W(0x0A000000u,u'X'); W(O+0xEC8,1); run(1); k=said.size(); W(O+0xEC8,0); run(2); CHECK(said.size()==k,"oi: music name outside RAM, silent"); W(O+0xAC4,M0);
    W(M0,0); W(O+0xEC8,1); run(1); k=said.size(); W(O+0xEC8,0); run(2); CHECK(said.size()==k,"oi: an empty music name, silent"); W(M0,u'F');
    W(O+0xEC8,0); run(1);
    W(O+0x50+0x30,0x39); k=said.size(); W(O+0x50+8,2); run(2); CHECK(said.size()==k,"oi: cursor past the list, silent");
    W(O+0x50+8,0); run(1); CHECK(said.back()=="Buckler, 1 of 2.","oi: cursor back");
    W(O+0x50+4,65); W(O+0x50+8,1); k=said.size(); run(2); CHECK(said.size()==k,"oi: a list too long, silent");
    W(O+0x50+4,2); run(1); CHECK(said.back()=="Leather Armor, 2 of 2.","oi: the list back");
    W(O+0x50+0x24,0x66); W(O+0x50+8,0); run(1); k=said.size(); W(O+0x50+8,1); run(2); CHECK(said.size()==k,"oi: an item with no name, silent"); W(O+0x50+0x24,0x65); run(1);
    W(O+0xF3C,1); W(O+0xB0+0x18,0x39); run(1); CHECK(said.back()!="Accessories: Buckler, 1 of 1.","oi: Accessories name items, not gear"); W(O+0xB0+0x18,0); W(O+0xF3C,0); run(2);
    // Addendum 138: a foe with no gear has no Equipment page. The slots shift: Accessories in
    // slot 0, Battlegen in slot 1, slot 2 empty (the Delusory Dragoon on the disc).
    { W(L+0x5C,4); run(1); W(O+0x38,O+0xB0); W(O+0x3C,O+0x144); W(O+0x40,0); W(O+0x44,1); W(O+0x48,2); W(O+0x4C,0); W(O+0xF3C,0);
      k=said.size(); W(L+0x5C,3); run(1);
      CHECK(said.size()==k+1 && said.back()=="Opponent Info. Vaan, level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck 10. Accessories: Power Ring, 1 of 1. Battle BGM: FFXII - Esper Battle. Cross to start.","oi: no gear, opens on Accessories");
      W(O+0xF3C,1); run(1); CHECK(said.back()=="Battlegen: Sky Pirate's Desire, 1 of 1.","oi: no gear, R to Battlegen in slot 1");
      W(O+0xF3C,0); run(1); CHECK(said.back()=="Accessories: Power Ring, 1 of 1.","oi: no gear, back to Accessories");
      W(O+0xF3C,2); k=said.size(); run(1); CHECK(said.back()=="Loaded. Cross to start.","oi: no gear, past the last slot not a page");
      W(O+0xF3C,0); run(1);
      // One page only: Battlegen alone.
      W(L+0x5C,4); run(1); W(O+0x38,O+0x144); W(O+0x3C,0); W(O+0x44,2); W(O+0x48,0); k=said.size(); W(L+0x5C,3); run(1);
      CHECK(said.size()==k+1 && said.back().find("Luck 10. Battlegen: Sky Pirate's Desire, 1 of 1.")!=std::string::npos,"oi: Battlegen alone in slot 0");
      // The slots' checks: each off falls back to the Next prompt.
      struct { uint32_t ad, v; const char* m; } sbad[] = {
        {O+0x44,1,"oi: slot kind not its list's, the Next prompt"}, {O+0x44,3,"oi: slot kind past Battlegen, the Next prompt"},
        {O+0x38,0,"oi: no slot in use, the Next prompt"}, {O+0x40,O+0x144,"oi: a slot in use after an empty one, the Next prompt"} };
      for(auto& b: sbad){ uint32_t keep=ram[b.ad]; W(L+0x5C,4); run(1); k=said.size(); ram[b.ad]=b.v; W(L+0x5C,3); run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.",b.m); ram[b.ad]=keep; }
      // The same kind twice.
      W(L+0x5C,4); run(1); W(O+0x38,O+0xB0); W(O+0x3C,O+0xB0); W(O+0x44,1); W(O+0x48,1); k=said.size(); W(L+0x5C,3); run(1);
      CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","oi: one kind in two slots, the Next prompt");
      // Kinds out of order: Battlegen then Accessories.
      W(L+0x5C,4); run(1); W(O+0x38,O+0x144); W(O+0x3C,O+0xB0); W(O+0x44,2); W(O+0x48,1); k=said.size(); W(L+0x5C,3); run(1);
      CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.","oi: slot kinds out of order, the Next prompt");
      W(L+0x5C,4); run(1); W(O+0x38,O+0x50); W(O+0x3C,O+0xB0); W(O+0x40,O+0x144); W(O+0x44,0); W(O+0x48,1); W(O+0x4C,2); W(O+0xF3C,0); run(1); }
    // Addendum 142: the effect box under the stats. The widget at O+0x678: +4 a handle {count,
    // table} of a "UTF8" table, +12 the item it shows; the item's definition has its line at +4.
    { const uint32_t HE=0x08CCB000u, T8=0x08CCB100u, E=O+0x678;
      // Four lines are laid out but three counted, so the fourth is there to be read past the count.
      auto utf8tab=[&](const std::vector<std::string>& ls){ uint32_t nl=(uint32_t)ls.size(); W(T8,0x38465455u); W(T8+4,nl-1); uint32_t off=4+nl;
        for(uint32_t i=0;i<nl;i++){ W(T8+8+2*i,off); uint32_t a2=T8+2*off, len=(uint32_t)ls[i].size(); W(a2,len+1);
          for(uint32_t c=0;c<len;c++) W(a2+2+c,(uint8_t)ls[i][c]); W(a2+2+len,0); off+=(2+len+1+1)/2; } };
#define U8L(x) std::string(x, sizeof(x) - 1)
      utf8tab({ U8L("\x10\x00" "A\x01\x01\xff" "Defense\x1b\x00-50%"),
                U8L("\x10\x00\x01\x01\x81\xff" "Basic Accessory\x1b\x00\n\x10\x00" "A\x01\x01\xff" "Damage\x1b\x00+3%"),
                U8L("\x1e\x00" "QQ" "Caf\xc3\xa9\xe3\x80\x80" "LUK\x1b\x00+1\xe3\x80\x80"),
                U8L("Hidden") });
#undef U8L
      W(HE,3); W(HE+4,T8); W(ID+4,1); W(ID+0x44+4,0);
      const std::string BG="Battlegen: Sky Pirate's Desire, 1 of 1. Effect: Defense -50%.";
      W(L+0x5C,3); run(1); CHECK(said.back().rfind("Opponent Info. Vaan",0)==0,"oi effect: on Opponent Info");
      W(E+4,HE); W(E+12,0); k=said.size(); W(O+0xF3C,1); run(1);
      CHECK(said.size()==k+1 && said.back()=="Accessories: Power Ring, 1 of 1. Effect: Basic Accessory. Damage +3%.","oi effect: the Accessories page with its effect");
      k=said.size(); W(O+0xF3C,2); run(3); CHECK(said.size()==k,"oi effect: the box behind, waited for");
      W(E+12,0x143); run(1); CHECK(said.size()==k+1 && said.back()==BG,"oi effect: the box caught up, read");
      a->command(oga::Command::WhereAmI); CHECK(said.back().find("Luck 10. "+BG+" Battle BGM")!=std::string::npos,"oi effect: Where Am I with the effect");
      k=said.size(); W(O+0xF3C,1); run(30); CHECK(said.size()==k,"oi effect: waited 30 frames for the box");
      run(1); CHECK(said.size()==k+1 && said.back()=="Accessories: Power Ring, 1 of 1.","oi effect: the box never came, the item without it");
      a->command(oga::Command::WhereAmI); CHECK(said.back().find("Power Ring, 1 of 1. Battle BGM")!=std::string::npos,"oi effect: Where Am I with the box behind, no effect");
      W(E+12,0); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Power Ring, 1 of 1. Effect: Basic Accessory. Damage +3%. Battle BGM")!=std::string::npos,"oi effect: Where Am I once it shows");
      W(ID+4,2); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Power Ring, 1 of 1. Effect: Café LUK +1. Battle BGM")!=std::string::npos,"oi effect: icons skipped, UTF-8 and the wide space read");
      W(ID+4,1);
      // Each check off: the item without its effect.
      uint32_t L1=T8+2*ram[T8+8+2];
      // The header check: line 1 pointed into the header, at the third offset, made to read as "Z".
      struct { uint32_t ad, v, ad2, v2, ad3, v3; const char* m; } ebad[] = {
        {T8,0x38465454u,0,0,0,0,"oi effect: not a UTF8 table, no effect"}, {T8+4,4,0,0,0,0,"oi effect: table count not the handle's, no effect"},
        {ID+4,3,0,0,0,0,"oi effect: line past the count, no effect"}, {ID+4,0xFFFF,0,0,0,0,"oi effect: a negative line, no effect"},
        {T8+8+2,6,T8+12,2,T8+14,'Z',"oi effect: offset inside the header, no effect"}, {L1,0,0,0,0,0,"oi effect: an empty line, no effect"},
        {L1,0x201,0,0,0,0,"oi effect: a line too long, no effect"}, {L1+2+6,0xFF,0,0,0,0,"oi effect: not UTF-8, no effect"},
        {HE+4,0x0A000000u,0,0,0,0,"oi effect: table outside RAM, no effect"}, {E+4,0,0,0,0,0,"oi effect: no handle, no effect"},
        {E+4,0x0A000000u,0x0A000000u,3,0x0A000004u,T8,"oi effect: handle outside RAM, no effect"} };
      for(auto& b: ebad){ uint32_t keep=ram[b.ad], keep2=b.ad2?ram[b.ad2]:0, keep3=b.ad3?ram[b.ad3]:0;
        ram[b.ad]=b.v; if(b.ad2) ram[b.ad2]=b.v2; if(b.ad3) ram[b.ad3]=b.v3; a->command(oga::Command::WhereAmI);
        CHECK(said.back().find("Power Ring, 1 of 1. Battle BGM")!=std::string::npos,b.m); ram[b.ad]=keep; if(b.ad2) ram[b.ad2]=keep2; if(b.ad3) ram[b.ad3]=keep3; }
      W(ID+4,3); W(T8+4,4); W(HE,4); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Effect: Hidden.")!=std::string::npos,"oi effect: the fourth line once counted"); W(ID+4,1); W(T8+4,3); W(HE,3);
      W(L1+2+6,(uint8_t)'B'); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Effect: Basic Accessory. Damage +3%.")!=std::string::npos,"oi effect: all back");
      // No table behind the box: nothing to wait for.
      W(E+4,0); W(E+12,0x99); k=said.size(); W(O+0xF3C,2); run(1); CHECK(said.size()==k+1 && said.back()=="Battlegen: Sky Pirate's Desire, 1 of 1.","oi effect: no table, no wait");
      // Equipment has no effect box.
      W(E+4,HE); W(E+12,0x65); W(ID+0x44,0x65); W(O+0xF3C,0); run(1); CHECK(said.back()=="Equipment: Leather Armor, 2 of 2.","oi effect: none on Equipment, though the box names its number"); W(ID+0x44,0x143);
      W(E+4,0); W(E+12,0); run(1); }
    // The object's checks: each one off falls back to the Next prompt.
    struct { uint32_t ad, v; const char* m; } obad[] = {
      {O+0x38,O+0x54,"oi: first list pointer off, the Next prompt"}, {O+0x3C,0,"oi: second list pointer off, the Next prompt"},
      {O+0x40,O+0x148,"oi: third list pointer off, the Next prompt"}, {O+0xF3C,3,"oi: a fourth page, the Next prompt"}, {L+0x24,O+2,"oi: unaligned object, the Next prompt"} };
    for(auto& b: obad){ uint32_t keep=ram[b.ad]; W(L+0x5C,4); run(1); k=said.size(); ram[b.ad]=b.v; W(L+0x5C,3); run(1); CHECK(said.size()==k+1 && said.back()=="Loaded. Cross to start.",b.m); ram[b.ad]=keep; }
    W(L+0x5C,4); run(1); k=said.size(); W(L+0x5C,3); run(1); CHECK(said.size()==k+1 && said.back()=="Opponent Info. Vaan, level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck 10. Equipment: Leather Armor, 2 of 2. Battle BGM: FFXII - Esper Battle. Cross to start.","oi: whole again");
    // The foe's name out of reach: nothing, and no Next prompt over it.
    W(L+0x5C,4); run(1); k=said.size(); W(O+0xF44,0); W(L+0x5C,3); run(3); CHECK(said.size()==k,"oi: no foe record, silent");
    W(O+0xF44,R1); run(1); CHECK(said.size()==k+1 && said.back().rfind("Opponent Info. Vaan",0)==0,"oi: foe record back, read");
    W(G+0x1060+0xF3C,0x4A); W(L+0x5C,4); run(1); W(L+0x5C,3); run(1); CHECK(said.back().rfind("Opponent Info. Idle Sky Pirate, level 1.",0)==0,"oi: a manikin foe");
    W(G+0x1060+0xF3C,0xFFFF);
    k=said.size(); a->detach(); setfp(); a->attach(&h); on(); run(1); CHECK(said.size()==k+1 && said.back().rfind("Opponent Info. Vaan, level 1.",0)==0,"oi: read again after attaching");
    k=said.size(); W(L+0x5C,4); run(2); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back().rfind("Opponent Info",0)!=0,"oi: after Cross, Where Am I moves on");
    W(L+0x5C,3); off(); k=said.size(); run(2); a->command(oga::Command::WhereAmI); CHECK(said.size()<=k+1 && (said.size()==k || said.back().rfind("Opponent Info",0)!=0),"oi: overlay gone, not read");
    on(); W(L+0x5C,0); run(1);
    for(uint32_t ad: keys) ram.erase(ad);
    off(); run(2); }
  // Addendum 71: story subtitles. S=0x08B8575C: +0x680 count, +0x67C index, +0x524 keys (s16),
  // +0x394 text objects (+4 length without line breaks), +0x5EC sprite, +0x66C table (u16 count,
  // u16 offset in halfwords at 2+2k, there a u16 byte length and UTF-16).
  { const uint32_t S=0x08B8575Cu, B=0x08CA0000u, T0=0x08CB0000u, T1=0x08CB0100u, T2=0x08CB0200u;
    auto str=[&](int key,uint32_t off,const std::u16string& u){ ram[B+2+2*(uint32_t)key]=off; uint32_t ad=B+2*off; ram[ad]=(uint32_t)(2*u.size()+2);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; };
    ram[B]=100; str(5,300,u"Cosmos, the goddess of harmony. \nChaos\u2015god of discord."); str(7,500,u"However...");
    ram[S+0x66C]=B; ram[S+0x680]=2; ram[S+0x67C]=0; ram[S+0x524]=5; ram[S+0x526]=7; ram[S+0x394]=T0; ram[S+0x398]=T1; ram[T0+4]=53; ram[T1+4]=10;
    k=said.size(); run(3); CHECK(said.size()==k,"story subtitle: no sprite yet is silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Story scene.","story scene: Where Am I before the first subtitle names the scene");
    k=said.size();
    ram[S+0x5EC]=0x08CC0000u; run(1); CHECK(said.size()==k+1 && said.back()=="Cosmos, the goddess of harmony. Chaos\u2014god of discord.","story subtitle: read as it comes up, line break and dash tidied");
    run(20); CHECK(said.size()==k+1,"story subtitle: read once while it stays");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+2 && said.back()=="Story scene. Cosmos, the goddess of harmony. Chaos\u2014god of discord.","story scene: Where Am I repeats the subtitle");
    k=said.size()-1;
    ram[S+0x67C]=1; run(1); CHECK(said.size()==k+2 && said.back()=="However...","story subtitle: the next one is read");
    ram[S+0x398]=T2; ram[T2+4]=10; run(1); CHECK(said.size()==k+3 && said.back()=="However...","story subtitle: a new scene's text object is read again");
    k=said.size(); ram[S+0x5EC]=0; run(2); ram[S+0x67C]=0; ram[T0+4]=52; ram[S+0x5EC]=0x08CC0000u; run(3); CHECK(said.size()==k,"story subtitle: a length not matching its text object is silent");
    ram[T0+4]=53; ram[S+0x524]=100; ram[B+2+200]=300; run(3); CHECK(said.size()==k,"story subtitle: a key past the table is silent"); ram[B+2+200]=0;
    ram[S+0x524]=0xFFFF; run(3); CHECK(said.size()==k,"story subtitle: a negative key is silent");
    ram[S+0x524]=5; { std::u16string u=u"Cosmos, the goddess of harmony. \nChaos\u2015god of discord."; ram[B+200]=(uint32_t)(2*u.size()+2); for(size_t i=0;i<u.size();i++) ram[B+202+2*(uint32_t)i]=u[i]; ram[B+202+2*(uint32_t)u.size()]=0; }
    ram[B+2+10]=100; run(3); CHECK(said.size()==k,"story subtitle: an offset inside the table is silent");
    ram[B+2+10]=300; ram[S+0x67C]=2; run(3); CHECK(said.size()==k,"story subtitle: an index past the count is silent");
    ram[S+0x67C]=0; ram[S+0x680]=99; run(3); CHECK(said.size()==k,"story subtitle: too many subtitles is silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Not on the field.","story scene: too many subtitles is no scene"); k=said.size();
    ram[S+0x680]=98; ram[S+0x5EC]=0; a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Story scene.","story scene: the most subtitles is still a scene"); k=said.size(); ram[S+0x5EC]=0x08CC0000u; run(3); k=said.size();
    ram[S+0x680]=2; ram[S+0x66C]=0; run(3); CHECK(said.size()==k,"story subtitle: no table is silent");
    ram[S+0x66C]=B; ram[S+0x394]=0; run(3); CHECK(said.size()==k,"story subtitle: no text object is silent");
    ram[S+0x394]=T0; run(1); CHECK(said.size()==k+1 && said.back().rfind("Cosmos",0)==0,"story subtitle: all good again, read");
    a->detach(); setfp(); a->attach(&h); k=said.size(); run(3); CHECK(said.size()==k,"story subtitle: one already up when attaching is not read");
    ram[S+0x67C]=1; ram[S+0x398]=T1; run(1); CHECK(said.size()==k+1 && said.back()=="However...","story subtitle: after attaching, the next one is read");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Story scene. However...","story scene: Where Am I after attaching");
    ram[S+0x680]=0; ram[S+0x5EC]=0; ram[S+0x66C]=0; run(2);
    k=said.size(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Not on the field.","story scene: once the scene ends, no scene"); }
  // Through the real queue: a setup screen opening while another menu line is speaking, then
  // a quick cursor move, must still deliver the question (the row line keeps it while the
  // arrival line is queued), and later moves speak the row alone.
  { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false; cfg.est_base_ms=300; cfg.est_ms_per_byte=1;
    oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
    h.announce_q=Q; h.now_ms=0;
    auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
    ram[0x096ae20c]=9; ram[0x096aec1c]=2; ram[0x096aea6c]=8; ram[0x096aea78]=1; ram[0x096aea70]=0;
    qsaid.clear(); qrun(1); CHECK(!qsaid.empty() && qsaid.back()=="Create New Data","queue: menu line speaking");
    ram[0x096aec1c]=10; ram[0x096aea78]=2; qrun(1);
    ram[0x096aea70]=1; qrun(1);
    qrun(100);
    auto heardq=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
    CHECK(heardq("What sort of gamer are you? Average"),"queue: question survives a quick move");
    ram[0x096aea70]=2; qrun(100); CHECK(qsaid.back()=="Hardcore","queue: later move speaks the row alone");
    // Same for the Prologus question.
    ram[0x096aec1c]=2; ram[0x096aea78]=1; ram[0x096aea70]=1; qrun(1); qsaid.clear(); ram[0x096aea70]=0; qrun(1);
    ram[0x096aea40]=9; ram[0x096aea44]=1; ram[0x096aea4c]=1; ram[0x096aec1c]=26; qrun(1);
    ram[0x096aea44]=0; qrun(1); qrun(150);
    CHECK(heardq("DISSIDIA Duodecim Prologus FINAL FANTASY save data can also be transferred. Transfer this data as well? Yes"),"queue: transfer question survives a quick move");
    ram[0x096aea44]=1; qrun(100); CHECK(qsaid.back()=="No","queue: transfer later move row alone");
    ram[0x096aea40]=0; ram[0x096aea44]=0; ram[0x096aea4c]=0; ram[0x096aec1c]=0; ram[0x096aea6c]=0; ram[0x096aea78]=0; ram[0x096aea70]=0;
    h.announce_q=nullptr; oga::announce_destroy(Q); }
  // Pause menus (addendum 73): the cursor widget's rows, their labels from the pause table and,
  // in a fight, the highlighted row's help line.
  { const uint32_t PH=0x089d69f0, P=0x09a00000, PT=0x09a01000, HT=0x09a02000, SC=0x08b869a8, BC=0x08b878bc, HH=0x08b87700;
    uint32_t poff=0x40, hoff=0x40;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](const char* t){ std::vector<uint32_t> u; for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    ram[PH]=P; ram[P+0x10]=66; ram[P+0x14]=PT; ram[PT]=40;
    put(PT,poff,32,txt("Skip Cutscene")); put(PT,poff,33,txt("Resume")); put(PT,poff,0,txt("Return to Game")); put(PT,poff,1,txt("Retry")); put(PT,poff,4,txt("Flee"));
    ram[HH]=8; ram[HH+4]=HT; ram[HT]=8;
    put(HT,hoff,0,txt("Close the pause menu."));
    { std::vector<uint32_t> u{0x10,0x41,0x42}; for(uint32_t c: txt("Start over from status at beginning of battle")) u.push_back(c); put(HT,hoff,1,u); }
    auto row=[&](uint32_t co,uint32_t i,int label,int help,uint32_t tobj,uint32_t len){ uint32_t r=co+0x3c+0x44*i; ram[r+0xc]=tobj; ram[tobj+4]=len;
      ram[r+0x18]=(uint32_t)label; ram[r+0x1c]=(uint32_t)help; ram[r+0x30]=co; ram[r+0x38]=i; };
    auto paused=[&](){ return said.size() && said.back().rfind("Paused.",0)==0; };
    row(SC,0,33,-1,0x09a03000,6); row(SC,1,32,-1,0x09a03040,13); ram[SC+0x1c]=2; ram[SC+0x14]=0;
    size_t k=said.size(); a->on_frame(); CHECK(said.size()==k,"pause: not taking input, silent");
    ram[SC+0xc]=1; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Paused. Resume","pause: story menu arrival");
    a->on_frame(); CHECK(said.size()==k+1,"pause: no repeat");
    ram[SC+0x14]=1; a->on_frame(); CHECK(said.size()==k+2 && said.back()=="Skip Cutscene","pause: move reads the row alone");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Paused. Skip Cutscene","pause: query reads the menu");
    // Each guard turns the menu off; putting it back reads it again as an arrival.
    const uint32_t R1=SC+0x3c+0x44;
    struct G { uint32_t at, bad; const char* name; };
    const G guards[]={ {0x09a03040+4,12,"pause: label length mismatch, silent"}, {R1+0x30,0,"pause: row's back pointer wrong, silent"},
      {R1+0x38,0,"pause: row's index wrong, silent"}, {SC+0x1c,8,"pause: too many rows, silent"}, {SC+0x14,2,"pause: cursor past the rows, silent"},
      {SC+0x14,0xffffffffu,"pause: closed, silent"}, {R1+0x18,50,"pause: label out of the table, silent"}, {R1+0xc,0,"pause: no text object, silent"},
      {PH,0,"pause: no pause table, silent"}, {P+0x10,0,"pause: empty table holder, silent"} };
    for(const G& g: guards){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && !paused(),g.name);
      ram[g.at]=keep; a->on_frame(); CHECK(said.back()=="Paused. Skip Cutscene",g.name); }
    // A fight's pause: each row's help line follows it; a colour code in it is skipped and a
    // missing full stop is added; a row with no help reads its label alone.
    ram[SC+0xc]=0; a->on_frame();
    row(BC,0,0,0,0x09a03080,14); row(BC,1,1,1,0x09a030c0,5); ram[BC+0x1c]=2; ram[BC+0x14]=0; ram[BC+0xc]=1;
    k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Paused. Return to Game. Close the pause menu.","pause: fight menu arrival with help");
    ram[BC+0x14]=1; a->on_frame(); CHECK(said.back()=="Retry. Start over from status at beginning of battle.","pause: fight move, colour code skipped, full stop added");
    ram[BC+0x3c+0x44+0x1c]=0xffffffffu; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Paused. Retry","pause: row with no help reads its label");
    a->detach(); setfp(); a->attach(&h); k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Paused. Retry","pause: open menu read after attaching");
    // After a defeat the same widget holds Retry and Flee with no Return to Game (addendum 130):
    // no pause, so its arrival names the choices.
    ram[BC+0xc]=0; a->on_frame();
    row(BC,0,1,1,0x09a030c0,5); row(BC,1,4,-1,0x09a03100,4); ram[BC+0x14]=0; ram[BC+0xc]=1;
    k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Retry or Flee. Retry. Start over from status at beginning of battle.","defeat menu: arrival names its choices, no pause");
    ram[BC+0x14]=1; a->on_frame(); CHECK(said.back()=="Flee","defeat menu: move reads the row alone");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Retry or Flee. Flee","defeat menu: query names the choices");
    row(BC,2,0,0,0x09a03080,14); ram[BC+0x1c]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Retry, Flee or Return to Game. Flee","defeat menu: three choices");
    ram[BC+0x1c]=2; ram[BC+0x14]=0; ram[BC+0x3c+0x44+0x18]=50; a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="Paused. Retry. Start over from status at beginning of battle.","defeat menu: a choice that does not read leaves it a pause");
    ram[BC+0x3c+0x44+0x18]=4; ram[BC+0xc]=0; a->on_frame();
    // The field pause (addendum 79): its own cursor and help table, and Save and Quit's Yes or No
    // box, which asks the pause table's line 0x3E and points back to itself from its three parts.
    { const uint32_t FC=0x08b837d8, FH=0x08b83b00, FT=0x09a02800, FB=0x08b83a44, QT=0x09a03200; uint32_t foff=0x80;
      const std::string ask="Save and return to the Start Menu?", sq="Save and Quit. Save current progress and return to the Start Menu.";
      ram[BC+0xc]=0; a->on_frame(); ram[PT]=66;
      put(PT,poff,0x2d,txt("Return to Game")); put(PT,poff,0x2e,txt("Save and Quit")); put(PT,poff,0x3e,txt(ask.c_str()));
      ram[FH]=0x60; ram[FH+4]=FT; ram[FT]=0x60; put(FT,foff,0x4b,txt("Close the pause menu.")); put(FT,foff,0x4c,txt("Save current progress and return to the Start Menu."));
      row(FC,0,0x2d,0x4b,0x09a03100,14); row(FC,1,0x2e,0x4c,0x09a03140,13); ram[FC+0x1c]=3; ram[FC+0x14]=0; ram[FC+0xc]=1;
      k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Paused. Return to Game. Close the pause menu.","field pause: arrival with its help line");
      ram[FC+0x14]=1; a->on_frame(); CHECK(said.back()==sq,"field pause: Save and Quit with its help line");
      ram[FB+0x28]=FB; ram[FB+0x40]=FB; ram[FB+0x5c]=FB; ram[FB+0x7c]=QT; ram[QT+4]=34; ram[FB+0xc]=0xffffffffu;
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"field box: closed, silent");
      ram[FC+0xc]=0; ram[FB+4]=1; ram[FB+0xc]=1; a->on_frame(); CHECK(said.size()==k+1 && said.back()==ask+" No.","field box: question opens on No");
      a->on_frame(); CHECK(said.size()==k+1,"field box: no repeat");
      ram[FB+0xc]=0; a->on_frame(); CHECK(said.back()=="Yes","field box: Left reads Yes");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Paused. "+ask+" Yes.","field box: query repeats the question");
      ram[FB+0xc]=1; a->on_frame(); CHECK(said.back()=="No","field box: back to No");
      a->detach(); setfp(); a->attach(&h); k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()==ask+" No.","field box: open box read after attaching");
      struct FG { uint32_t at, bad; const char* name; };
      const FG fg[]={ {FB+4,0,"field box: not open, silent"}, {FB+0xc,2,"field box: cursor past No, silent"}, {FB+0x28,0,"field box: a button not its own, silent"},
        {FB+0x40,FB+4,"field box: the other button not its own, silent"}, {FB+0x5c,0,"field box: the question not its own, silent"},
        {FB+0x7c,0,"field box: no question text, silent"}, {QT+4,33,"field box: question length mismatch, silent"}, {PH,0,"field box: no pause table, silent"} };
      for(const FG& g: fg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
        a->command(oga::Command::WhereAmI); CHECK(quiet && said.back().find(ask)==std::string::npos,g.name);
        ram[g.at]=keep; a->on_frame(); CHECK(said.back()==ask+" No.",g.name); }
      ram[FB+4]=0; ram[FB+0xc]=0xffffffffu; ram[FC+0xc]=1; a->on_frame(); CHECK(said.back()=="Paused. "+sq,"field box: No closes back to the pause menu, read as an arrival");
      for(auto it=ram.begin(); it!=ram.end();){ if((it->first>=FC && it->first<FC+0x200) || (it->first>=FB && it->first<FB+0x80) || it->first==FH || it->first==FH+4) it=ram.erase(it); else ++it; }
      a->on_frame(); }
    // A gateway board's pause (addendum 90): built on the board's heap and found from the help bar
    // pointer 0x089D7810; the widget is the bar - 0x258, its Yes or No box the bar - 0x30C. The
    // box's question is the pause table's "?" line of the drawn length: line 42 draws 48 (its line
    // break, colour code and closing control not drawn), line 41 draws 49.
    { const uint32_t HB=0x089d7810, BAR=0x0972be6c, WC=BAR-0x258, BX=BAR-0x30c, BH=0x09a03400, QB=0x09a03700, FX=0x08b87764, QF=0x09a03740, FBAR=0x08b876d4;
      uint32_t boff=0x80;
      const std::string ex="Exit gateway? *KP gained in gateway will be lost.", qs="Save current progress and return to title screen?", fq="Save and return to the Start Menu?";
      auto cat=[&](std::vector<uint32_t> u,const char* t){ for(uint32_t c: txt(t)) u.push_back(c); return u; };
      put(PT,poff,37,txt("Quicksave")); put(PT,poff,38,txt("Exit Gateway")); put(PT,poff,40,txt("Help Manual"));
      put(PT,poff,41,cat(cat(txt("Save current progress and "),"\n"),"return to title screen?"));
      { std::vector<uint32_t> u=cat(txt("Exit gateway?"),"\n"); u.push_back(0x10); u.push_back(0x101); u.push_back(0xff81);
        u=cat(u,"*KP gained in gateway will be lost."); u.push_back(0x1b); put(PT,poff,42,u); }
      ram[BH]=0x50; put(BH,boff,0x46,txt("Close the pause menu.")); put(BH,boff,0x48,txt("Leave the gateway."));
      ram[BAR+0x2c]=0x50; ram[BAR+0x30]=BH; ram[BAR+0x18]=0x089c9d30;
      row(WC,0,0,0x46,0x09a03800,14); row(WC,1,37,0x47,0x09a03840,9); row(WC,2,38,0x48,0x09a03880,12); row(WC,3,40,-1,0x09a038c0,11);
      ram[WC+0x1c]=4; ram[WC+0x14]=0; ram[WC+0xc]=1;
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"board pause: no help bar pointer, silent");
      ram[HB]=BAR; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Paused. Return to Game. Close the pause menu.","board pause: arrival with its help line");
      ram[WC+0x14]=2; a->on_frame(); CHECK(said.back()=="Exit Gateway. Leave the gateway.","board pause: Exit Gateway with its help line");
      ram[WC+0x14]=1; a->on_frame(); CHECK(said.back()=="Quicksave","board pause: a row with no help line reads its label");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Paused. Quicksave","board pause: query reads the menu");
      struct BG { uint32_t at, bad; const char* name; };
      const BG bg[]={ {BAR+0x18,0x089c9d34,"board pause: bar's kind word wrong, silent"}, {HB,BAR+2,"board pause: bar pointer unaligned, silent"},
        {HB,0x08800100,"board pause: bar pointer too low for its widget, silent"} };
      for(const BG& g: bg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
        a->command(oga::Command::WhereAmI); CHECK(quiet && !paused(),g.name);
        ram[g.at]=keep; a->on_frame(); CHECK(said.back()=="Paused. Quicksave",g.name); }
      // A fixed pause's own bar is never taken for a board's: the fight's bar, its widget copied
      // to where a board's would sit, stays silent while the fight's own cursor is shut.
      for(uint32_t o=0; o<0x140; o+=4) if(ram.count(WC+o)) ram[FBAR-0x258+o]=ram[WC+o]==WC?FBAR-0x258:ram[WC+o];
      ram[FBAR+0x18]=0x089c9d30; ram[HB]=FBAR; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && !paused(),"board pause: a fixed pause's bar is not a board's");
      ram[HB]=BAR; a->on_frame(); CHECK(said.back()=="Paused. Quicksave","board pause: back on the board's bar");
      // The box: Exit gateway's question by its drawn length, then Quicksave's.
      ram[BX+0x28]=BX; ram[BX+0x40]=BX; ram[BX+0x5c]=BX; ram[BX+0x7c]=QB; ram[QB+4]=48; ram[BX+0xc]=0xffffffffu;
      ram[WC+0xc]=0; ram[BX+4]=1; ram[BX+0xc]=1; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1 && said.back()==ex+" No.","board box: Exit gateway, its break, colour code and closing control not counted");
      ram[BX+0xc]=0; a->on_frame(); CHECK(said.back()=="Yes","board box: Yes");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Paused. "+ex+" Yes.","board box: query repeats the question");
      ram[BX+4]=0; ram[BX+0xc]=0xffffffffu; ram[WC+0xc]=1; a->on_frame(); CHECK(said.back()=="Paused. Quicksave","board box: closing reads the menu again");
      ram[WC+0xc]=0; ram[QB+4]=49; ram[BX+4]=1; ram[BX+0xc]=1; a->on_frame(); CHECK(said.back()==qs+" No.","board box: Quicksave's question by its length");
      const BG bb[]={ {QB+4,12,"board box: a length only a line without ? has, silent"}, {QB+4,0,"board box: empty question, silent"},
        {QB+4,47,"board box: a length no line has, silent"}, {BX+0x5c,0,"board box: the question not its own, silent"} };
      for(const BG& g: bb){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool q2=said.size()==k;
        a->command(oga::Command::WhereAmI); CHECK(q2 && said.back().find('?')==std::string::npos,g.name);
        ram[g.at]=keep; a->on_frame(); CHECK(said.back()==qs+" No.",g.name); }
      // Another box opening as this one shuts, its cursor the same, reads its own question whole.
      ram[FX+0x28]=FX; ram[FX+0x40]=FX; ram[FX+0x5c]=FX; ram[FX+0x7c]=QF; ram[QF+4]=34; ram[FX+0xc]=1; ram[FX+4]=1;
      ram[BX+4]=0; ram[BX+0xc]=0xffffffffu; a->on_frame(); CHECK(said.back()==fq+" No.","fight box: a new box at the same cursor reads its question");
      ram[FX+4]=0; ram[FX+0xc]=0xffffffffu; ram[HB]=0; a->on_frame();
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HB || (f>=BX && f<BAR+0x40) || (f>=FBAR-0x258 && f<FBAR+0x40) || (f>=FX && f<FX+0x80)) it=ram.erase(it); else ++it; }
      a->on_frame(); }
    for(auto it=ram.begin(); it!=ram.end();){ if(it->first==PH || (it->first>=P && it->first<P+0x4000) || (it->first>=SC && it->first<SC+0x200) || (it->first>=BC && it->first<BC+0x200) || it->first==HH || it->first==HH+4) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"pause: cleared, silent"); }
  // The Help Manual (addendum 80): its block at *(0x08B84B4C), the topic records, the list and
  // page cursors, and the page lines from its "mess pak" (table 9), with bullets and paragraphs.
  { const uint32_t MB=0x08b84b4c, MH=0x08b84b40, B=0x096ccb00, H=0x099fb5c0, P=0x09754a50, TB=P+0x6000, TO=0x08bf04b4;
    uint32_t off=0x40;
    auto put=[&](int m,std::vector<uint32_t> u){ ram[TB+2+2*m]=off; uint32_t ad=TB+2*off; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; off+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=10; ram[P+0x10+8*9]=0x6000; ram[TB]=21;
    put(0,txt({},"World Map")); put(1,txt({0x25c6},"The Basics")); put(2,txt({0x25c6},"Saves"));
    { std::vector<uint32_t> u=txt({},"Controls:\n");
      for(uint32_t ic: {0x2f01u,0x3101u}){ u.push_back(0x3000); u.push_back(0x30fb); u.push_back(0x1e); u.push_back(ic); u=txt(u,ic==0x2f01u?": Attack\n":": Dodge\n"); }
      u=txt(u,"\n"); u.push_back(0x10); u.push_back(0x41); u.push_back(0x42); u=txt(u,"Press it"); u.push_back(0x1b); u=txt(u,", kupo."); put(8,u); }
    { std::vector<uint32_t> u=txt({0x3000,0x2605},"One\n"); u.push_back(0x3000); u.push_back(0x2605); u=txt(u,"Two "); u.push_back(0x2605); u.push_back(0x30fb); put(9,u); }
    put(0xb,txt({},"Saves page."));
    ram[MH]=H; ram[H]=P; ram[B+0xedc]=H; ram[B+0xee0]=9; ram[B+0x10cc]=B+0x10a0; ram[B+0x18]=2;
    ram[B+0x1a+6]=2; ram[B+0x1a+8]=1; ram[B+0x1a+10]=8; ram[B+0x1a+12]=9;
    ram[B+0x36+6]=1; ram[B+0x36+8]=2; ram[B+0x36+10]=0xb;
    ram[B+0xf28]=TO; ram[TO+4]=11; ram[B]=6; ram[B+0x10a4]=0;
    const std::string p1="Controls: Circle: Attack, Cross: Dodge. Press it, kupo.", p2="One, Two \u2605\u30fb";
    size_t k=said.size(); a->on_frame(); CHECK(said.size()==k,"manual: not open, silent");
    ram[MB]=B; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Help Manual, World Map. The Basics, 1 of 2.","manual: list arrival with its header");
    a->on_frame(); CHECK(said.size()==k+1,"manual: no repeat");
    ram[B+0x10a4]=1; a->on_frame(); CHECK(said.back()=="Saves, 2 of 2.","manual: move reads the topic alone");
    ram[B+0x10a4]=0; a->on_frame(); CHECK(said.back()=="The Basics, 1 of 2.","manual: back to the first topic");
    ram[B]=14; ram[B+0x10ec]=0; ram[B+0x10f4]=1; a->on_frame(); CHECK(said.back()=="The Basics, page 1 of 2. "+p1,"manual: page opens with title, page and text (bullets, icons, paragraph)");
    ram[B+0x10ec]=1; a->on_frame(); CHECK(said.back()=="Page 2 of 2. "+p2,"manual: Right turns the page");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Help Manual, World Map. The Basics, page 2 of 2. "+p2,"manual: query reads the open page");
    ram[B]=6; a->on_frame(); CHECK(said.back()=="The Basics, 1 of 2.","manual: Circle back to the list reads the topic");
    ram[B+0x10a4]=1; a->on_frame(); ram[B]=14; ram[B+0x10ec]=0; ram[B+0x10f4]=0; ram[TO+4]=6;
    k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Saves. Saves page.","manual: a one-page topic has no page count");
    a->detach(); setfp(); a->attach(&h); k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Saves. Saves page.","manual: open page read after attaching");
    // Back on the first topic's first page, each guard silences the manual; a frame that fails a
    // check keeps what was said, so putting the word back stays quiet and the query reads it.
    ram[B+0x10a4]=0; ram[B+0x10f4]=1; ram[TO+4]=11; a->on_frame();
    const std::string q1="Help Manual, World Map. The Basics, page 1 of 2. "+p1;
    a->command(oga::Command::WhereAmI); CHECK(said.back()==q1,"manual: query on the first page");
    struct MG { uint32_t at, bad; const char* name; };
    const MG mg[]={ {B+0x10cc,B,"manual: list cursor not its own, silent"}, {MH,H+8,"manual: pak handle not the manual's, silent"},
      {B+0xee0,10,"manual: table out of the pak, silent"}, {P,0,"manual: not a mess pak, silent"}, {B,7,"manual: another state, silent"},
      {B+0x18,0,"manual: no topics, silent"}, {B+0x18,17,"manual: too many topics, silent"}, {B+0x10a4,2,"manual: cursor past the topics, silent"},
      {B+0x1a+6,0,"manual: topic with no pages, silent"}, {B+0x1a+6,10,"manual: too many pages, silent"}, {B+0x10ec,2,"manual: page past the topic, silent"},
      {B+0x10f4,2,"manual: last page not the topic's, silent"}, {TO+4,10,"manual: drawn title length mismatch, silent"}, {B+0xf28,0,"manual: no drawn title, silent"},
      {B+0x1a+8,30,"manual: title out of the table, silent"} };
    for(const MG& g: mg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && said.back().find("Help Manual")==std::string::npos,g.name);
      ram[g.at]=keep; k=said.size(); a->on_frame(); bool still=said.size()==k; a->command(oga::Command::WhereAmI); CHECK(still && said.back()==q1,g.name); }
    // The same on the list, where the topic's own fields are all that is checked. A third topic
    // record is filled in so that only the topic count stops the cursor past it.
    ram[B+0x52+6]=1; ram[B+0x52+8]=2; ram[B+0x52+10]=0xb; ram[B]=6; a->on_frame();
    const std::string q2="Help Manual, World Map. The Basics, 1 of 2.";
    a->command(oga::Command::WhereAmI); CHECK(said.back()==q2,"manual: query on the list");
    const MG ml[]={ {B+0x10a4,2,"manual list: cursor past the topics, silent"}, {B+0x1a+6,0,"manual list: topic with no pages, silent"},
      {B+0x1a+6,10,"manual list: too many pages, silent"}, {B+0x1a+8,30,"manual list: title out of the table, silent"},
      {B+0xf28,0x100,"manual list: the drawn title is not checked"} };
    ram[0x104]=11;
    for(const MG& g: ml){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); bool off=said.back().find("Help Manual")==std::string::npos;
      CHECK(quiet && (g.at==B+0xf28 ? !off : off),g.name);
      ram[g.at]=keep; k=said.size(); a->on_frame(); bool still=said.size()==k; a->command(oga::Command::WhereAmI); CHECK(still && said.back()==q2,g.name); }
    // A drawn title outside memory (whose length word happens to match) stops the page.
    ram[B]=14; a->on_frame(); ram[B+0xf28]=0x100; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.size()==k+1 && said.back().find("Help Manual")==std::string::npos,"manual: drawn title outside memory, silent");
    ram[B+0xf28]=TO; ram.erase(0x104); a->command(oga::Command::WhereAmI); CHECK(said.back()==q1,"manual: drawn title back");
    ram[B]=6; a->on_frame();
    // Closing clears the word; the next opening (a new block) is an arrival again.
    ram[MB]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"manual: closed, silent");
    ram[B]=6; ram[MB]=B; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Help Manual, World Map. The Basics, 1 of 2.","manual: reopening reads the header again");
    for(auto it=ram.begin(); it!=ram.end();){ if(it->first==MB || it->first==MH || it->first==H || (it->first>=B && it->first<B+0x1200) || (it->first>=P && it->first<P+0x7000) || it->first==TO+4) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"manual: cleared, silent"); }
  // Story Mode's screens before a chapter (addendum 94): the menu object through the board's
  // UI holder, its block's state, cursors and chapter lists, the lines from its "mess pak"
  // (table 2, stages table 11), each checked against its slot's drawn length.
  { const uint32_t HD=0x08b41cc0, H0=0x09ae3d2c, OBJ=0x096c8780, BLK=OBJ+0x80, SV=0x09ae422c, PH=0x099fb5c0, P=0x096b5080,
      TB=P+0x2000, TS=P+0x3000, TO=0x08bf0000, R0=0x08a93a32, R1=0x08a93a7a;
    uint32_t off=0x80, offs=0x80;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    auto slot=[&](int s,uint32_t len){ ram[BLK+0x22c+4*s]=TO+0x20*s; ram[TO+0x20*s+4]=len; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13; ram[P+0x10+16]=0x2000; ram[P+0x10+88]=0x3000; ram[TB]=90; ram[TS]=80;
    const char* syn0="In the midst of battle, Cosmos recalls her warriors to Sanctuary.";
    const char* syn1="Cosmos entrusts her warriors with a special \"power\" at Sanctuary.";
    put(TB,off,0,txt({},"The Twelfth Cycle")); put(TB,off,1,txt({},"The Final Battle"));
    put(TB,off,4,txt({},"Prologue - Path to Sanctuary")); put(TB,off,5,txt({},"Chapter 1 - A New Threat"));
    put(TB,off,13,txt({},"Prologue - A Final Hope")); put(TB,off,25,txt({},syn0)); put(TB,off,26,txt({},syn1));
    { std::vector<uint32_t> u=txt({},"Difficulty: "); u.push_back(0x2605); for(int i=0;i<4;i++) u.push_back(0x2606); put(TB,off,34,u); }
    { std::vector<uint32_t> u=txt({},"Play this story?\n"); u.push_back(0x10); u.push_back(0x101); u.push_back(0xff81); u.push_back(0x1e); u.push_back(0x2e01);
      u=txt(u,": Open the Customization menu."); u.push_back(0x1b); put(TB,off,55,u); }
    put(TB,off,56,txt({},"Depart on a journey?")); put(TB,off,57,txt({},"There is a story in progress."));
    put(TB,off,58,txt({},"Continue")); put(TB,off,59,txt({},"Return to story selection menu.")); put(TB,off,60,txt({},"Continue this story?"));
    put(TB,off,62,txt({},"Do you wish to abandon the\ncurrent story in progress?"));
    put(TS,offs,69,txt({},"Ancient Volcano Ring - Gulg"));
    ram[R0]=4; ram[R0+2]=25; ram[R0+4]=55; ram[R0+6]=86; ram[R0+8]=5; ram[R0+10]=26; ram[R0+12]=55; ram[R0+14]=86;
    ram[R1]=13; ram[R1+2]=34; ram[R1+4]=84; ram[R1+6]=55;
    ram[HD]=H0; ram[H0+0x4f8]=OBJ; ram[OBJ+8]=BLK; ram[OBJ+0x20]=SV; ram[BLK+0x228]=PH; ram[PH]=P;
    ram[SV+0x2a]=69; ram[SV+0x2c]=2;
    ram[BLK+0x2b8]=1; ram[BLK+0x2b4]=0; ram[BLK+0x308]=0; ram[BLK+0x30c]=1;
    ram[BLK+0x628]=0; ram[BLK+0x62c]=1; ram[BLK+0x628+0x30]=2; ram[BLK+0x628+0x2cc]=0; ram[BLK+0x628+0x2cc+0x30]=1;
    slot(0,17); slot(1,29); slot(6,8); slot(8,31); slot(2,20); slot(3,52); slot(5,20); slot(4,47); slot(10,28); slot(11,65); slot(13,27);
    const std::string pro=std::string("Prologue - Path to Sanctuary, 1 of 2. ")+syn0;
    const std::string pan="Chapter 1 - A New Threat, Ancient Volcano Ring - Gulg.";
    ram[BLK+0x2ac]=0x69; size_t k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="The Twelfth Cycle","story menu: scenario arrival");
    a->on_frame(); CHECK(said.size()==k+1,"story menu: no repeat");
    ram[BLK+0x2ac]=0x6e; a->on_frame(); CHECK(said.back()=="There is a story in progress. Continue","story menu: progress box with its first row");
    ram[BLK+0x2c4]=1; a->on_frame(); CHECK(said.back()=="Return to story selection menu.","story menu: progress box row alone");
    ram[BLK+0x2c4]=0; ram[BLK+0x2ac]=0x73; slot(10,24); a->on_frame();
    CHECK(said.back()=="Continue this story? "+pan+" Yes","story menu: continue box with the story in progress");
    ram[BLK+0x2c4]=1; a->on_frame(); CHECK(said.back()=="No","story menu: continue box No");
    // The panel is drawn after its box: the box waits for it, then reads without it.
    ram[BLK+0x2c4]=0; slot(13,5); ram[BLK+0x2ac]=0xd7; k=said.size();
    for(int i=0;i<19;i++) a->on_frame();
    CHECK(said.size()==k,"story menu: abandon box waits for its panel");
    slot(13,27); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Do you wish to abandon the current story in progress? "+pan+" Yes","story menu: abandon box once its panel is drawn");
    ram[BLK+0x2ac]=0x73; slot(13,5); k=said.size(); for(int i=0;i<21;i++) a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Continue this story? Yes","story menu: a panel never drawn is left out");
    slot(13,27); slot(10,28); ram[BLK+0x2ac]=0xcd; a->on_frame(); CHECK(said.back()==pro,"story menu: chapter with its place and synopsis");
    ram[BLK+0x2bc]=1; k=said.size(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"story menu: next chapter waits for its title");
    slot(10,24); slot(11,65); a->on_frame(); CHECK(said.back()==std::string("Chapter 1 - A New Threat, 2 of 2. ")+syn1,"story menu: carousel move");
    ram[BLK+0x2bc]=0; slot(10,28); a->on_frame(); CHECK(said.back()==pro,"story menu: carousel back");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==pro,"story menu: query reads the chapter");
    // The blue notice banner over the card screen: block +0x2A8 bits 0x100 and 0x200 together
    // hold "A new tale has been added to Story Mode!" while it is drawn (old save's Epilogue
    // card: flags 0x30A with the banner, 0x01A once it fades, 0x31A on its fade step). The
    // line comes with the card on arrival and once per visit; the play box ignores the bits.
    ram[BLK+0x2a8]=0x30a; ram[BLK+0x2ac]=0xd2; a->on_frame();
    ram[BLK+0x2ac]=0xcd; k=said.size(); a->on_frame();
    const std::string ban=std::string("A new tale has been added to Story Mode! ")+pro;
    CHECK(said.size()==k+1 && said.back()==ban,"story menu: card banner reads the new tale notice");
    a->on_frame(); CHECK(said.size()==k+1,"story menu: banner no repeat");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==ban,"story menu: query reads the banner with the card");
    k=said.size();
    ram[BLK+0x2a8]=0x31a; a->on_frame(); CHECK(said.size()==k,"story menu: banner fade step no repeat");
    ram[BLK+0x2a8]=0x1a; a->on_frame(); CHECK(said.size()==k,"story menu: banner gone silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==pro,"story menu: banner gone, card only");
    ram[BLK+0x2a8]=0x30a; a->on_frame(); CHECK(said.back()==ban,"story menu: banner coming up speaks the card again");
    ram[BLK+0x2a8]=0; ram[BLK+0x2ac]=0xd2; a->on_frame();
    CHECK(said.back()=="Prologue - Path to Sanctuary. Play this story? Triangle: Open the Customization menu. Yes","story menu: play box ignores the banner bits");
    ram[BLK+0x2ac]=0xd2; a->on_frame(); CHECK(said.back()=="Prologue - Path to Sanctuary. Play this story? Triangle: Open the Customization menu. Yes","story menu: play box, its icon counted in the drawn length");
    ram[BLK+0x2c4]=1; a->on_frame(); CHECK(said.back()=="No","story menu: play box No");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Prologue - Path to Sanctuary. Play this story? Triangle: Open the Customization menu. No","story menu: query reads the box");
    a->detach(); setfp(); a->attach(&h); k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back().rfind("Prologue - Path to Sanctuary. Play",0)==0,"story menu: open box read after attaching");
    ram[BLK+0x2c4]=0; ram[BLK+0x2ac]=0x19a; a->on_frame(); CHECK(said.back()=="Depart on a journey? Yes","story menu: depart box");
    // A second scenario: its own carousel, its chapter rows from the second table, stars counted.
    ram[BLK+0x2b8]=2; ram[BLK+0x2b4]=1; ram[BLK+0x2ac]=0x69; k=said.size(); a->on_frame(); CHECK(said.size()==k,"story menu: a name not the drawn length, silent");
    slot(0,16); a->on_frame(); CHECK(said.back()=="The Final Battle, 2 of 2","story menu: second scenario by its drawn length");
    ram[BLK+0x2ac]=0xcd; slot(10,23); slot(11,17); a->on_frame(); CHECK(said.back()=="Prologue - A Final Hope. Difficulty: 1 of 5","story menu: one chapter, its difficulty in stars");
    // Each guard silences the screen.
    struct SG{uint32_t at,bad; const char* name;};
    const SG sg[]={ {OBJ+8,BLK+4,"story menu: block not the object's, silent"}, {BLK+0x2ac,0x70,"story menu: another state, silent"},
      {R1,12,"story menu: the game's chapter table not as measured, silent"}, {BLK+0x2b4,2,"story menu: pick past the scenarios, silent"},
      {BLK+0x30c,4,"story menu: no such scenario, silent"}, {BLK+0x2bc+4,1,"story menu: carousel past the list, silent"},
      {BLK+0x628+0x2cc,12,"story menu: chapter id past the table, silent"}, {TO+0x20*10+4,22,"story menu: drawn title length mismatch, silent"},
      {PH,0,"story menu: no pak, silent"}, {H0+0x4f8,0,"story menu: no menu object, silent"} };
    const std::string q3="Prologue - A Final Hope. Difficulty: 1 of 5";
    for(const SG& g: sg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && said.back()!=q3,g.name);
      ram[g.at]=keep; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()==q3,g.name); }
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HD || f==H0+0x4f8 || (f>=OBJ && f<OBJ+0x1000) || (f>=SV && f<SV+0x100) || f==PH || (f>=P && f<P+0x4000) || (f>=TO && f<TO+0x400) || (f>=R0 && f<R0+0x80)) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"story menu: cleared, silent"); }
  // The chapter card's lead header (addendum 148): the lead character id in the Story Mode
  // block at +0x92C (0x14 bytes a record; scenario 0's nine from 0, the second scenario's from
  // 9), the name from the game's own verified names, and the level from the character record
  // table at *(0x089D712C)+0xF58 (0x778 bytes a record: +0 the id, the current level at
  // +0x773's page * 0xC6 + 0xD5, else the default at +1). A lead whose name was not seen on
  // the disc's chapter cards is left unnamed, not guessed.
  { const uint32_t HD=0x08b41cc0, H0=0x09ae3d2c, OBJ=0x096c8780, BLK=OBJ+0x80, PH=0x099fb5c0, P=0x096b5080,
      TB=P+0x2000, TB10=P+0x4000, TO=0x08bf0000, R0=0x08a93a32, R1=0x08a93a7a, CP=0x089d712c, QB=0x08a864d0;
    uint32_t off=0x80;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    auto slot=[&](int s,uint32_t len){ ram[BLK+0x22c+4*s]=TO+0x20*s; ram[TO+0x20*s+4]=len; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13; ram[P+0x10+16]=0x2000; ram[P+0x10+80]=0x4000; ram[TB]=90; ram[TB10]=64;
    const char* tt="Chapter 3 - Clues"; const char* sy="Laguna ends up within a gateway."; const char* pl="Play this story?";
    const char* t1="Prologue - A Final Hope"; const char* s1="Difficulty: 1 of 5";
    put(TB,off,4,txt({},tt)); put(TB,off,25,txt({},sy)); put(TB,off,55,txt({},pl));
    put(TB,off,13,txt({},t1)); put(TB,off,34,txt({},s1));
    // The game's own character table (0x08A864D0: d at +6, id at +8) names the lead through
    // the story pak's table 10: d 1..22 at 6+d, the 012 cast at 33+d. Id 29 is given no entry.
    auto qb=[&](uint32_t i,int d,int id){ ram[QB+12*i+6]=(uint32_t)d; ram[QB+12*i+8]=(uint32_t)id; };
    qb(0,26,27); qb(1,25,26); qb(2,1,1); qb(3,13,13);
    uint32_t o10=0x80;
    put(TB10,o10,7,txt({},"Warrior of Light")); put(TB10,o10,19,txt({},"Cloud Strife"));
    put(TB10,o10,58,txt({},"Tifa Lockhart")); put(TB10,o10,59,txt({},"Laguna Loire"));
    ram[R0]=4; ram[R0+2]=25; ram[R0+4]=55; ram[R0+6]=86; ram[R1]=13; ram[R1+2]=34; ram[R1+4]=84; ram[R1+6]=55;
    ram[R0+8*3]=4; ram[R0+8*3+2]=25; ram[R0+8*3+4]=55; ram[R0+8*3+6]=86;
    ram[HD]=H0; ram[H0+0x4f8]=OBJ; ram[OBJ+8]=BLK; ram[BLK+0x228]=PH; ram[PH]=P;
    ram[BLK+0x2b8]=1; ram[BLK+0x2b4]=0; ram[BLK+0x308]=0;
    ram[BLK+0x628]=3; ram[BLK+0x628+0x30]=1; ram[BLK+0x2bc]=0; ram[BLK+0x2c4]=0;
    slot(10,(uint32_t)strlen(tt)); slot(11,(uint32_t)strlen(sy)); slot(4,(uint32_t)strlen(pl));
    const uint32_t base=0x08baed38u+0xf58u, rec=base+25*0x778u;
    ram[CP]=0x08baed38u; ram[rec]=27; ram[rec+1]=7; ram[rec+0x773]=0; ram[rec+0xd5]=19;
    ram[BLK+0x92c+3*0x14]=27;
    const std::string head="Chapter 3 - Clues.", lead19="Laguna Loire, Lv 19.", syn="Laguna ends up within a gateway.";
    auto arrive=[&](uint32_t st){ uint32_t other=st==0xcd?0xd2:0xcd; ram[BLK+0x2ac]=other; a->on_frame(); ram[BLK+0x2ac]=st; a->on_frame(); };
    arrive(0xcd); CHECK(said.back()==head+" "+lead19+" "+syn,"lead: chapter card reads its lead and level");
    size_t k=said.size(); a->on_frame(); CHECK(said.size()==k,"lead: no repeat");
    ram[BLK+0x2ac]=0xd2; a->on_frame(); CHECK(said.back()==head+" "+lead19+" Play this story? Yes","lead: play box reads the lead");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==head+" "+lead19+" Play this story? Yes","lead: query repeats it");
    // The default level when the current-level cell is 0 (0x088CBAD0's fallback).
    ram[rec+0xd5]=0; arrive(0xcd);
    CHECK(said.back()==head+" Laguna Loire, Lv 7. "+syn,"lead: default level when the current cell is 0");
    // A page inside the record picks that page's level.
    ram[rec+0x773]=1; ram[rec+0xc6+0xd5]=23; arrive(0xd2);
    CHECK(said.back()==head+" Laguna Loire, Lv 23. Play this story? Yes","lead: a later page's current level");
    // Page too far for the record falls back to the default.
    ram[rec+0x773]=9; ram[rec+1]=7; arrive(0xcd);
    CHECK(said.back()==head+" Laguna Loire, Lv 7. "+syn,"lead: a page outside the record falls back to the default");
    // Guards: no lead sentence, and the screen still reads.
    ram[rec+0x773]=0; ram[rec+0xd5]=19;
    ram[BLK+0x92c+3*0x14]=0; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: no lead id, no lead");
    ram[BLK+0x92c+3*0x14]=99; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: lead id out of range, no lead");
    ram[BLK+0x92c+3*0x14]=27; ram[rec]=0; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: no record for the id, no lead");
    ram[rec]=27; ram[rec+0xd5]=0; ram[rec+1]=0; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: no level, no lead");
    ram[rec+0xd5]=101; ram[rec+1]=101; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: level over 100, no lead");
    ram[rec+0xd5]=19; ram[rec+1]=7; ram[CP]=0; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: no character table, no lead");
    ram[CP]=0x0a000000u; arrive(0xcd); CHECK(said.back()==head+" "+syn,"lead: character table outside RAM, no lead");
    ram[CP]=0x08baed38u;
    // A valid record whose character has no entry in the game's table stays unnamed (id 29).
    ram[rec]=29; ram[rec+0xd5]=1; ram[BLK+0x92c+3*0x14]=29; arrive(0xcd);
    CHECK(said.back()==head+" "+syn,"lead: an unverified name speaks no name");
    ram[rec]=26; ram[rec+0xd5]=7; ram[BLK+0x92c+3*0x14]=26; arrive(0xcd);
    CHECK(said.back()==head+" Tifa Lockhart, Lv 7. "+syn,"lead: Chapter 7's Tifa card");
    ram[rec]=27; ram[rec+0xd5]=19; ram[BLK+0x92c+3*0x14]=27;
    ram[rec]=27; ram[rec+0xd5]=19; ram[BLK+0x92c+3*0x14]=27;
    // Scenario 013 (the second scenario): its lead records start at +0x9 and its leads name
    // from the same table (the prologue card read "Warrior of Light, Lv 100" live).
    ram[BLK+0x2b8]=2; ram[BLK+0x2b4]=1; ram[BLK+0x308+4]=1;
    ram[BLK+0x628+0x2cc]=0; ram[BLK+0x628+0x2cc+0x30]=1; ram[BLK+0x2bc+4]=0;
    slot(10,(uint32_t)strlen(t1)); slot(11,(uint32_t)strlen(s1));
    ram[BLK+0x92c+9*0x14]=1; ram[rec]=1; ram[rec+0xd5]=5; arrive(0xcd);
    CHECK(said.back()==std::string(t1)+". Warrior of Light, Lv 5. "+s1,"lead: second scenario's lead names from the game table");
    ram[BLK+0x92c+9*0x14]=13; ram[rec]=13; ram[rec+0xd5]=8; arrive(0xcd);
    CHECK(said.back()==std::string(t1)+". Cloud Strife, Lv 8. "+s1,"lead: second scenario's chapter 1 lead");
    ram[BLK+0x92c+9*0x14]=29; ram[rec]=29; ram[rec+0xd5]=8; arrive(0x39); arrive(0xcd);
    CHECK(said.back()==std::string(t1)+". "+s1,"lead: second scenario lead with no table entry, no name");
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HD || f==H0+0x4f8 || (f>=OBJ && f<OBJ+0x1000) || f==PH || (f>=P && f<P+0x6000) || (f>=TO && f<TO+0x400) || (f>=R0 && f<R0+0x80) || f==CP || (f>=base && f<base+0x778u*32u) || (f>=QB && f<QB+12u*32u)) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"lead: cleared, silent"); }
  // Story Mode's Epilogue screens (live 2026-12-26, 100% save): the Player Select
  // party-order screen is state 0x131 and the Bonus Line "Play this story?" box that follows
  // it is state 0x136. Player Select's party ids are {id, job} pairs at block+0x3A4C, the
  // cursor at +0x3A78 (0 to 4 the slots, 5 OK), the pick mode at +0x3A80 (mirrored +0x3A98;
  // 5 normal, 4 picking), the picked slot at +0x3AA0. Names come from the story pak's table
  // 10 through the select table at 0x08A864D0 (number d at +6, id at +8); the help is table
  // 10 line 103 with the game's bullet asterisk dropped; levels from the record table.
  { const uint32_t HD=0x08b41cc0, H0=0x09ae3d2c, OBJ=0x096c8780, BLK=OBJ+0x80, PH=0x099fb5c0, P=0x096b5080,
      TB2=P+0x2000, TB10=P+0x4000, TO=0x08bf0000, R0=0x08a93a32, R1=0x08a93a7a, CP=0x089d712c, QB=0x08a864d0;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    auto slot=[&](int s,uint32_t len){ ram[BLK+0x22c+4*s]=TO+0x20*s; ram[TO+0x20*s+4]=len; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13;
    ram[P+0x10+16]=0x2000; ram[P+0x10+80]=0x4000;
    ram[TB2]=90; ram[TB10]=110;
    const char* tt="Chapter 3 - Clues"; const char* sy="Laguna ends up within a gateway."; const char* pl="Play this story?";
    uint32_t o2=0x80, o10=0x80;
    put(TB2,o2,4,txt({},tt)); put(TB2,o2,25,txt({},sy)); put(TB2,o2,55,txt({},pl));
    put(TB10,o10,58,txt({},"Tifa Lockhart")); put(TB10,o10,59,txt({},"Laguna Loire"));
    put(TB10,o10,60,txt({},"Yuna")); put(TB10,o10,61,txt({},"Vaan")); put(TB10,o10,62,txt({},"Lightning"));
    put(TB10,o10,103,txt({},"Cannot change party roster.\n*Party can be repositioned at any time."));
    put(TB10,o10,104,txt({},"Please create a party. Party roster cannot be changed in a gateway."));
    ram[R0]=4; ram[R0+2]=25; ram[R0+4]=55; ram[R0+6]=86; ram[R1]=13; ram[R1+2]=34; ram[R1+4]=84; ram[R1+6]=55;
    ram[R0+8*3]=4; ram[R0+8*3+2]=25; ram[R0+8*3+4]=55; ram[R0+8*3+6]=86;
    ram[HD]=H0; ram[H0+0x4f8]=OBJ; ram[OBJ+8]=BLK; ram[BLK+0x228]=PH; ram[PH]=P;
    ram[BLK+0x2b8]=1; ram[BLK+0x2b4]=0; ram[BLK+0x308]=0;
    ram[BLK+0x628]=3; ram[BLK+0x628+0x30]=1; ram[BLK+0x2bc]=0; ram[BLK+0x2c4]=0;
    slot(10,(uint32_t)strlen(tt)); slot(11,(uint32_t)strlen(sy)); slot(4,(uint32_t)strlen(pl));
    const uint32_t base=0x08baed38u+0xf58u;
    ram[CP]=0x08baed38u;
    auto chr=[&](uint32_t idx,int id,int lv){ uint32_t r=base+idx*0x778u; ram[r]=id; ram[r+1]=lv; ram[r+0x773]=0; ram[r+0xd5]=lv; };
    chr(25,27,19); chr(26,28,14); chr(27,30,21); chr(28,31,25); chr(29,26,7);
    ram[BLK+0x92c+3*0x14]=27;
    const int pids[5]={31,30,27,28,26};
    for(int i=0;i<5;i++){ ram[BLK+0x3A4C+8*i]=pids[i]; ram[BLK+0x3A4C+8*i+4]=0; }
    const int did[5]={29,28,26,27,25};
    for(int i=0;i<5;i++){ ram[QB+12*i+6]=did[i]; ram[QB+12*i+8]=pids[i]; }
    ram[BLK+0x3A78]=5; ram[BLK+0x3A80]=5; ram[BLK+0x3A98]=5; ram[BLK+0x3AA0]=0;
    ram[BLK+0x2ac]=0x131;
    const std::string order="1st Lightning, Lv 25. 2nd Vaan, Lv 21. 3rd Laguna Loire, Lv 19. 4th Yuna, Lv 14. 5th Tifa Lockhart, Lv 7.";
    const std::string help="Cannot change party roster. Party can be repositioned at any time.";
    size_t k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Player Select. "+help+" "+order+" OK.","party: arrival reads the roster and the help");
    a->on_frame(); CHECK(said.size()==k+1,"party: no repeat");
    ram[BLK+0x3A78]=0; a->on_frame(); CHECK(said.back()=="1st Lightning, Lv 25","party: cursor row");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Select. "+help+" "+order+" OK. On 1st Lightning, Lv 25.","party: query reads the screen");
    ram[BLK+0x3A80]=4; ram[BLK+0x3A98]=4; ram[BLK+0x3AA0]=0; a->on_frame();
    CHECK(said.back()=="1st Lightning picked up. Move to a slot and press Cross to swap, Circle to cancel.","party: member picked up");
    ram[BLK+0x3A78]=1; a->on_frame(); CHECK(said.back()=="2nd Vaan, Lv 21. Cross to swap.","party: move while picking");
    ram[BLK+0x3A4C]=30; ram[BLK+0x3A4C+8]=31; ram[BLK+0x3A80]=5; ram[BLK+0x3A98]=5; a->on_frame();
    CHECK(said.back()=="Swapped. 1st Vaan, Lv 21. 2nd Lightning, Lv 25. 3rd Laguna Loire, Lv 19. 4th Yuna, Lv 14. 5th Tifa Lockhart, Lv 7.","party: swap reads the new order");
    ram[BLK+0x3A78]=5; a->on_frame(); CHECK(said.back()=="OK","party: OK row");
    // Guards: a cursor past OK, a mode without its mirror, a zero party id.
    ram[BLK+0x3A78]=6; k=said.size(); a->on_frame(); CHECK(said.size()==k&& (a->command(oga::Command::WhereAmI),said.back()=="Not on the field."),"party: cursor out of range, silent");
    ram[BLK+0x3A78]=5; ram[BLK+0x3A98]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: mode mirror mismatch, silent");
    ram[BLK+0x3A98]=5; ram[BLK+0x3A4C]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: party id 0, silent");
    ram[BLK+0x3A4C]=31; ram[BLK+0x3A4C+8]=30; a->on_frame(); CHECK(said.back()=="Player Select. "+help+" "+order+" OK.","party: recovers after guards");
    // The Bonus Line play box's state 0x136 reads like SM_PLAY.
    ram[BLK+0x2ac]=0x136; ram[BLK+0x2c4]=0; a->on_frame();
    CHECK(said.back()==std::string("Chapter 3 - Clues. Laguna Loire, Lv 19. Play this story? Yes"),"play box 0x136: reads the chapter, lead and Yes");
    ram[BLK+0x2c4]=1; a->on_frame(); CHECK(said.back()=="No","play box 0x136: No");
    // Scenario 000's Player Select (state 0x195, live 2026-12-31 on the 100% save: Cross on the
    // scenario list's "An Untold Tale" row): the party-order screen under scenario pick 2, the
    // phase word 2 (the Epilogue's grid phase) which must NOT send it down party creation, and
    // no help line on screen so none is spoken.
    ram[BLK+0x2b4]=2; ram[BLK+0x2b8]=4; ram[BLK+0x30c]=1; ram[BLK+0x310]=2; ram[BLK+0x314]=3;
    ram[BLK+0x3404]=2; ram[BLK+0x3a78]=0; ram[BLK+0x3a80]=5; ram[BLK+0x3a98]=5; ram[BLK+0x2ac]=0x195;
    k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Player Select. "+order+" OK. On 1st Lightning, Lv 25.","scenario 000 party: order screen read without the help line");
    a->on_frame(); CHECK(said.size()==k+1,"scenario 000 party: no repeat");
    ram[BLK+0x3a78]=5; a->on_frame(); CHECK(said.back()=="OK","scenario 000 party: OK row");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Player Select. "+order+" OK.","scenario 000 party: query reads the screen");
    ram[BLK+0x3a80]=4; ram[BLK+0x3a98]=4; ram[BLK+0x3aa0]=0; ram[BLK+0x3a78]=0; a->on_frame();
    CHECK(said.back()=="1st Lightning picked up. Move to a slot and press Cross to swap, Circle to cancel.","scenario 000 party: member picked up");
    ram[BLK+0x3a80]=5; ram[BLK+0x3a98]=5; ram[BLK+0x3a78]=5; ram[BLK+0x2b4]=0; ram[BLK+0x2b8]=1; ram[BLK+0x30c]=0; ram[BLK+0x310]=0; ram[BLK+0x314]=0;
    // The same phase word on 0x131 does mean party creation: an empty roster reads as the
    // create screen with its own help line.
    ram[BLK+0x2ac]=0x131; for(int i=0;i<5;i++) ram[BLK+0x3a4c+8*i]=0; ram[BLK+0x3a78]=0; k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Player Select. Please create a party. Party roster cannot be changed in a gateway. 1st empty. 2nd empty. 3rd empty. 4th empty. 5th empty. OK. On 1st empty.","party create keyed on the state, not the phase");
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HD || f==H0+0x4f8 || (f>=OBJ && f<OBJ+0x1000) || f==PH || (f>=P && f<P+0x6000) || (f>=TO && f<TO+0x400) || (f>=R0 && f<R0+0x80) || f==CP || (f>=base && f<base+0x778u*32u) || (f>=QB && f<QB+12u*32u)) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"party: cleared, silent"); }
  // Scenario 013 Epilogue party creation (live 2026-12-29): state 0x131 with an empty roster
  // filled from a 2x6 character grid. Phase word block+0x3404: 2 slot list, 3/4 grid; the
  // grid cursor is +0x434C row and +0x4348 column + 2; tiles 0..9 are ids 1,3,...,19; tiles
  // 10 and 11 are "One slot random" and "Reset highlighted slot"; the help is table 10 line
  // 104. The 012 roster-order screen (phase 0, fixed five ids) must still read as before.
  { const uint32_t HD=0x08b41cc0, H0=0x09ae3d2c, OBJ=0x096c8780, BLK=OBJ+0x80, PH=0x099fb5c0, P=0x096b5080,
      TB2=P+0x2000, TB10=P+0x4000, TO=0x08bf0000, R0=0x08a93a32, R1=0x08a93a7a, CP=0x089d712c, QB=0x08a864d0;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13;
    ram[P+0x10+16]=0x2000; ram[P+0x10+80]=0x4000;
    ram[TB2]=90; ram[TB10]=122;
    uint32_t o2=0x80, o10=0x80;
    put(TB10,o10,103,txt({},"Cannot change party roster.\n*Party can be repositioned at any time."));
    put(TB10,o10,104,txt({},"Please create a party.\n*Party roster cannot be changed in a gateway."));
    const char* names[10]={"Warrior of Light","Firion","Onion Knight","Cecil Harvey","Bartz Klauser","Terra Branford","Cloud Strife","Squall Leonhart","Zidane Tribal","Tidus"};
    for(int i=0;i<10;i++) put(TB10,o10,7+i,txt({},names[i]));
    ram[R0]=4; ram[R0+2]=25; ram[R0+4]=55; ram[R0+6]=86; ram[R1]=13; ram[R1+2]=34; ram[R1+4]=84; ram[R1+6]=55;
    ram[HD]=H0; ram[H0+0x4f8]=OBJ; ram[OBJ+8]=BLK; ram[BLK+0x228]=PH; ram[PH]=P;
    ram[BLK+0x2b8]=1; ram[BLK+0x2b4]=0; ram[BLK+0x308]=0;
    ram[BLK+0x628]=3; ram[BLK+0x628+0x30]=1; ram[BLK+0x2bc]=0; ram[BLK+0x2c4]=0;
    const uint32_t base=0x08baed38u+0xf58u;
    ram[CP]=0x08baed38u;
    for(int i=0;i<10;i++){ uint32_t r=base+(uint32_t)i*0x778u; ram[r]=(uint32_t)(2*i+1); ram[r+1]=100; ram[r+0x773]=0; ram[r+0xd5]=100;
      ram[QB+12*i+6]=(uint32_t)(i+1); ram[QB+12*i+8]=(uint32_t)(2*i+1); }
    for(int i=0;i<5;i++){ ram[BLK+0x3A4C+8*i]=0; ram[BLK+0x3A4C+8*i+4]=0; }
    ram[BLK+0x3A78]=0; ram[BLK+0x3A80]=4; ram[BLK+0x3A98]=4; ram[BLK+0x3AA0]=0;   // live on the empty screen: mode 4/4
    ram[BLK+0x3404]=2; ram[BLK+0x434C]=0; ram[BLK+0x4348]=2;
    ram[BLK+0x2ac]=0x131;
    const std::string createHelp="Please create a party. Party roster cannot be changed in a gateway.";
    const std::string emptyOrder="1st empty. 2nd empty. 3rd empty. 4th empty. 5th empty.";
    size_t k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="Player Select. "+createHelp+" "+emptyOrder+" OK. On 1st empty.","party create: arrival reads the empty party and the create help");
    a->on_frame(); CHECK(said.size()==k+1,"party create: no repeat");
    ram[BLK+0x3A78]=1; a->on_frame(); CHECK(said.back()=="2nd empty","party create: slot row when empty");
    ram[BLK+0x3404]=4; ram[BLK+0x3A80]=4; ram[BLK+0x3A98]=4; a->on_frame();
    CHECK(said.back()=="Choosing 2nd: Warrior of Light, Lv 100","party create: grid opens on the held character");
    ram[BLK+0x4348]=3; a->on_frame(); CHECK(said.back()=="Choosing 2nd: Firion, Lv 100","party create: grid cursor moves");
    ram[BLK+0x3A4C+8]=3; ram[BLK+0x3404]=2; ram[BLK+0x3A80]=5; ram[BLK+0x3A98]=5; a->on_frame();
    CHECK(said.back()=="Player Select. "+createHelp+" 1st empty. 2nd Firion, Lv 100. 3rd empty. 4th empty. 5th empty. OK. On 2nd Firion, Lv 100.","party create: assigning a member re-reads the party");
    ram[BLK+0x3A78]=5; a->on_frame(); CHECK(said.back()=="OK","party create: OK row");
    ram[BLK+0x3A78]=2; ram[BLK+0x3404]=3; ram[BLK+0x3A80]=4; ram[BLK+0x3A98]=4; ram[BLK+0x434C]=1; ram[BLK+0x4348]=6; a->on_frame();
    CHECK(said.back()=="Choosing 3rd: One slot random","party create: the random tile uses the game's banner words");
    ram[BLK+0x4348]=7; a->on_frame(); CHECK(said.back()=="Choosing 3rd: Reset highlighted slot","party create: the reset tile uses the game's banner words");
    // Boundary guards on the 013 grid cursor: the second row reads a tile, a row past the
    // grid and a column before or past the tiles all refuse the screen (silent); the slot
    // list reads again once the cursor is back in the slot-list state.
    ram[BLK+0x434C]=1; ram[BLK+0x4348]=2; a->on_frame();
    CHECK(said.back()=="Choosing 3rd: Cloud Strife, Lv 100","party create: second grid row tile");
    ram[BLK+0x434C]=2; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="Not on the field.","party create: grid row out of range, silent");
    ram[BLK+0x434C]=1; ram[BLK+0x4348]=1; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="Not on the field.","party create: grid column before the tiles, silent");
    ram[BLK+0x4348]=8; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="Not on the field.","party create: grid column past the tiles, silent");
    ram[BLK+0x4348]=2; ram[BLK+0x3404]=2; ram[BLK+0x3A80]=5; ram[BLK+0x3A98]=5; ram[BLK+0x3A78]=0;
    a->on_frame(); CHECK(said.back()=="Player Select. "+createHelp+" 1st empty. 2nd Firion, Lv 100. 3rd empty. 4th empty. 5th empty. OK. On 1st empty.","party create: the slot list reads again after the grid guards");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"party create: slot list after the guards no repeat");
    ram[BLK+0x3404]=2; ram[BLK+0x3A80]=5; ram[BLK+0x3A98]=5;
    ram[BLK+0x3404]=5; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Not on the field.","party create: an unknown phase falls back to the fixed-roster rules, silent");
    ram[BLK+0x3404]=2; ram[BLK+0x3A4C]=33; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Not on the field.","party create: party id out of range, silent");
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HD || f==H0+0x4f8 || (f>=OBJ && f<OBJ+0x1000) || f==PH || (f>=P && f<P+0x6000) || (f>=TO && f<TO+0x400) || (f>=R0 && f<R0+0x80) || f==CP || (f>=base && f<base+0x778u*32u) || (f>=QB && f<QB+12u*32u)) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"party create: cleared, silent"); }
  // Story Mode's Report pages (addendum 140): the report showing and its page from the block, the
  // page's line through the object's +0x1C rows (table 4, slot 23), aqua terms (0x1F, a letter,
  // a colour up to 0x1B), the term pointed at, and the "Watch this story?" box from table 3.
  { const uint32_t HD=0x08b41cc0, H0=0x09ae3d2c, OBJ=0x096c8780, BLK=OBJ+0x80, PH=0x099fb5c0, P=0x096b5080,
      T3=P+0x4000, T4=P+0x5000, TO=0x08bf0000, RC=0x096c8b18, RW=0x096c98c0;
    uint32_t o3=0x100, o4=0x100;
    auto put=[&](uint32_t tb,uint32_t& o,int m,std::vector<uint32_t> u){ ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](std::vector<uint32_t> u,const char* t){ for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    // The drawn length as the game counts it: not line breaks, colour codes, their end or a term's letter.
    auto drawn=[](const std::vector<uint32_t>& u){ uint32_t d=0; for(size_t i=0;i<u.size();i++){ uint32_t c=u[i];
      if(c==0x10){ i+=2; continue; } if(c==0x1f){ i++; continue; } if(c=='\n'||c<0x20) continue; d++; } return d; };
    auto slot=[&](int s,uint32_t len){ ram[BLK+0x22c+4*s]=TO+0x20*s; ram[TO+0x20*s+4]=len; };
    auto row=[&](int i,int id,int line){ ram[RW+8*i+2]=(uint32_t)id; ram[RW+8*i+4]=(uint32_t)line; };
    auto col=[](std::vector<uint32_t> u){ u.push_back(0x10); u.push_back(0x8101); u.push_back(0xff81); return u; };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=13; ram[P+0x10+24]=0x4000; ram[P+0x10+32]=0x5000; ram[T3]=150; ram[T4]=110;
    std::vector<uint32_t> title={0x3000,0x10,0x4141,0xff01}; title=txt(title,"World: A"); title.push_back(0x1b); title.push_back('\n');
    title.push_back(0x3000); title.push_back(0x10); title.push_back(0x4141); title.push_back(0xff01); title=txt(title,"Place: Town"); title.push_back(0x1b);
    title.push_back('\n'); title.push_back('\n'); title.push_back(0x3000); title=txt(title,"Memories -01-");
    std::vector<uint32_t> p2={'"',0x1f,'e'}; p2=col(p2); p2=txt(p2,"Great meaning."); p2.push_back(0x1b); p2=txt(p2,"\nAnd more.\"");
    std::vector<uint32_t> p3=txt({},"Lock "); p3.push_back(0x1f); p3.push_back('f'); p3=col(p3); p3=txt(p3,"these\npages"); p3.push_back(0x1b);
    p3=txt(p3," and "); p3.push_back(0x1f); p3.push_back('g'); p3=col(p3); p3=txt(p3,"our duty"); p3.push_back(0x1b); p3=txt(p3," away.");
    std::vector<uint32_t> p4=txt({},"The end."), q1=txt({},"Second report.");
    put(T4,o4,39,title); put(T4,o4,40,p2); put(T4,o4,41,p3); put(T4,o4,42,p4); put(T4,o4,20,q1); put(T4,o4,22,q1);
    put(T3,o3,89,txt({},"Unshared Memories")); put(T3,o3,119,txt({},"Kuja and Cloud.\nTwo warriors talk.")); put(T3,o3,48,txt({},"Watch this story?"));
    // Report 0's pages, with report 1's first page between them: the rows are walked in order.
    ram[OBJ+0x1c]=RC; ram[RC+4]=14; ram[RC+0x70]=RW; row(0,0,39); row(1,1,20); row(2,0,40); row(3,0,41); row(4,0,42); row(5,1,21); row(6,1,22);
    row(7,18,20); row(8,0xffff,20); row(9,2,20); row(10,3,20); row(11,4,20); row(12,5,20); row(13,17,20); ram[BLK+0x32c+36]=1;   // rows the guards alone keep out
    ram[HD]=H0; ram[H0+0x4f8]=OBJ; ram[OBJ+8]=BLK; ram[BLK+0x228]=PH; ram[PH]=P;
    ram[BLK+0x2d0]=0; ram[BLK+0x32c]=0; ram[BLK+0x32e]=1; ram[BLK+0x320]=2; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=4; ram[BLK+0x2c4]=0;
    ram[BLK+0x2e8]=89; ram[BLK+0x2ec]=119; ram[BLK+0x2f0]=48; slot(18,17); slot(19,33); slot(21,17);
    slot(23,drawn(title)); ram[BLK+0x2ac]=0x1f9;
    const std::string pg1="Report 1, page 1 of 4. World: A. Place: Town. Memories -01-";
    size_t k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()==pg1,"reports: the title page, each colour line its own sentence");
    a->on_frame(); CHECK(said.size()==k+1,"reports: no repeat");
    const std::string t2="\"Great meaning. And more.\" Aqua term: Great meaning.";
    ram[BLK+0x2d4]=1; slot(23,drawn(p2)); a->on_frame();
    CHECK(said.size()==k+2 && said.back()=="Page 2 of 4. "+t2,"reports: a page turn reads the page, its term's letter left out");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Report 1, page 2 of 4. "+t2+" Square to highlight it.","reports: query reads the report and the way to its term");
    ram[BLK+0x2d4]=2; slot(23,drawn(p3)); a->on_frame();
    CHECK(said.back()=="Page 3 of 4. Lock these pages and our duty away. Aqua terms: these pages; our duty.","reports: two terms on a page");
    ram[BLK+0x2ac]=0x1fc; a->on_frame(); CHECK(said.back()=="Aqua terms: these pages; our duty. Cross to open.","reports: Square on a page of two terms names both");
    ram[BLK+0x2ac]=0x1f9; ram[BLK+0x2d4]=1; slot(23,drawn(p2)); a->on_frame();
    ram[BLK+0x2ac]=0x1fc; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Great meaning. Cross to open.","reports: Square points at the term");
    const std::string box="Unshared Memories. Kuja and Cloud. Two warriors talk. Watch this story? ";
    ram[BLK+0x2ac]=0x1fe; a->on_frame(); CHECK(said.back()==box+"Yes","reports: Cross on the term offers its story");
    ram[BLK+0x2c4]=1; a->on_frame(); CHECK(said.back()=="No","reports: the box's cursor");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==box+"No","reports: query reads the box");
    ram[BLK+0x2c4]=0; ram[BLK+0x2ac]=0x1f9; a->on_frame(); CHECK(said.back()=="Page 2 of 4. "+t2,"reports: back from the box reads the page without the report");
    ram[BLK+0x2d4]=3; slot(23,8); a->on_frame(); CHECK(said.back()=="Page 4 of 4. The end.","reports: a page with no term");
    ram[BLK+0x2d0]=1; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=2; slot(23,14); a->on_frame();
    CHECK(said.back()=="Report 2, page 1 of 2. Second report.","reports: L or R switches to the next report, read whole");
    // The report list holds 20 ids (live 2026-12-31 on the 100% save, Reports 19 and 20): the
    // nineteenth report (id 18) reads at the last id, and only index 20 is past the list.
    ram[BLK+0x320]=20; ram[BLK+0x2d0]=18; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=3; ram[BLK+0x32c+36]=18; slot(23,14); a->on_frame();
    CHECK(said.back()=="Report 19, page 1 of 3. Second report.","reports: report 19 at the end of the 20-id list reads");
    ram[BLK+0x32c+36]=1; ram[BLK+0x2d0]=1; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=2; a->on_frame();
    CHECK(said.back()=="Report 2, page 1 of 2. Second report.","reports: back to the second report");
    // The list count at block+0x320 (live 2027-01-01): the old save in 012's Chapter 6 holds 6,
    // and clearing report flags 559 and 560 leaves 18; the showing index is bounded by it.
    ram[BLK+0x320]=6; for(int i=0;i<6;i++) ram[BLK+0x32c+2*i]=(uint32_t)i;
    ram[BLK+0x2d0]=5; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=2; slot(23,14); a->on_frame();
    CHECK(said.back()=="Report 6, page 1 of 2. Second report.","reports: the sixth of a 6-report list reads");
    ram[BLK+0x2d0]=6; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: a report past a 6-report list, silent");
    ram[BLK+0x320]=18; for(int i=0;i<18;i++) ram[BLK+0x32c+2*i]=(uint32_t)i; ram[BLK+0x2d0]=17; a->on_frame();
    CHECK(said.back()=="Report 18, page 1 of 2. Second report.","reports: the last of an 18-report list reads");
    ram[BLK+0x2d0]=18; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: a report past an 18-report list, silent");
    ram[BLK+0x320]=1; ram[BLK+0x2d0]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: showing past a 1-report list though the id is valid, silent");
    ram[BLK+0x320]=0; ram[BLK+0x2d0]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: an empty report list, silent");
    ram[BLK+0x320]=21; ram[BLK+0x2d0]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: a report count past 20, silent");
    ram[BLK+0x320]=2; ram[BLK+0x2d0]=1; ram[BLK+0x2d4]=0; ram[BLK+0x2d8]=2; a->on_frame();
    CHECK(said.back()=="Report 2, page 1 of 2. Second report.","reports: back on the two-report list");
    // Each guard silences the page.
    struct RG{uint32_t at,bad; const char* name;};
    const RG rg[]={ {BLK+0x2d4,2,"reports: a page past the count though a row has it, silent"}, {BLK+0x2d8,0,"reports: no pages, silent"},
      {BLK+0x2d8,17,"reports: too many pages, silent"}, {BLK+0x2d0,20,"reports: a report past the ids, silent"},
      {BLK+0x32e,20,"reports: a report id past the reports, silent"}, {BLK+0x32e,0xffff,"reports: a negative report id, silent"},
      {OBJ+0x1c,0x0a100000,"reports: rows record past the heap, silent"}, {RC+4,0,"reports: no rows, silent"}, {RC+0x70,0x0a200000,"reports: rows past the heap, silent"}, {RC+4,257,"reports: too many rows, silent"},
      {RW+8+2,2,"reports: the report's page has no row, silent"}, {TO+0x20*23+4,13,"reports: drawn length mismatch, silent"},
      {P+0x10+24,0x10000000,"reports: no table 3, silent"}, {OBJ+8,BLK+4,"reports: block not the object's, silent"} };
    const std::string r2="Report 2, page 1 of 2. Second report.";
    ram[0x0a100004]=9; ram[0x0a100070]=RW; ram[0x0a20000a]=1; ram[0x0a20000c]=20;   // what the guards alone keep out
    for(const RG& g: rg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && said.back().find("Second report")==std::string::npos,g.name);
      ram[g.at]=keep; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()==r2,g.name); }
    // The box: its cursor past No, or a line not drawn, leaves it unread.
    ram[BLK+0x2d0]=0; ram[BLK+0x2d4]=1; ram[BLK+0x2d8]=4; slot(23,drawn(p2)); ram[BLK+0x2ac]=0x1fe; a->on_frame(); CHECK(said.back()==box+"Yes","reports: the box again");
    const uint32_t bad[][2]={ {BLK+0x2c4,2}, {TO+0x20*18+4,16}, {TO+0x20*19+4,32}, {TO+0x20*21+4,16} };
    for(const auto& g: bad){ uint32_t keep=ram[g[0]]; ram[g[0]]=g[1]; a->command(oga::Command::WhereAmI); CHECK(said.back()!=box+"Yes" && said.back()!=box+"No","reports: a box guard leaves it unread"); ram[g[0]]=keep; }
    // A term whose colour never ends is not one the page draws: the term state is silent.
    { std::vector<uint32_t> u=txt({},"Open "); u.push_back(0x1f); u.push_back('h'); u=col(u); u=txt(u,"forever"); put(T4,o4,43,u); row(4,0,43); }
    ram[BLK+0x2d4]=3; ram[BLK+0x2ac]=0x1fc; k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: an unended term, silent");
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if(f==HD || f==H0+0x4f8 || (f>=OBJ && f<OBJ+0x1000) || f==PH || (f>=P && f<P+0x6000) || (f>=TO && f<TO+0x400) || (f>=RC && f<RC+0x100) || (f>=RW && f<RW+0x100) || f==0x0a100004 || f==0x0a100070 || f==0x0a20000a || f==0x0a20000c) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"reports: cleared, silent"); }
  // Customization menu (addendum 75): the overlay's menu object, its working block in the menu
  // arena, the top list's cursor, the help and labels "mess pak" files and the introduction page.
  { const uint32_t MP=0x08b01cf8, AR=0x08b84b28, M=0x09ae6c40, A=0x0968ca40, B=A+0x80, C=B+0xb84, FW=0x089d726c, F=0x08bcccc0;
    const uint32_t H1=0x099fb5c8, H2=0x099fb5d0, P1=0x096c6e00, P2=0x096df040;
    auto pak=[&](uint32_t p){ ram[p]=0x7373656d; ram[p+4]=0x6b617020; ram[p+0xa]=4; for(uint32_t t=0;t<4;t++){ ram[p+0x10+8*t]=0x100+0x2000*t; ram[p+0x100+0x2000*t]=200; } };
    std::map<uint32_t,uint32_t> offs;
    auto put=[&](uint32_t p,uint32_t t,int m,std::vector<uint32_t> u){ uint32_t tb=p+0x100+0x2000*t; uint32_t& o=offs[tb]; if(!o) o=0x100;
      ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
    auto txt=[](const char* t){ std::vector<uint32_t> u; for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    auto cat=[](std::vector<uint32_t> a,std::vector<uint32_t> b){ a.insert(a.end(),b.begin(),b.end()); return a; };
    pak(P1); pak(P2); ram[H1]=P1; ram[H2]=P2;
    const char* labels[]={"Abilities","Equipment","Accessories","Summons","Assist","Adjust Level","Shop"};
    for(int i=0;i<7;i++) put(P2,3,i,txt(labels[i]));
    put(P1,1,0,txt("Customize attacks and passive abilities.")); put(P1,1,1,txt("Equip weapons and armor."));
    put(P1,1,107,txt("No assist character selected.")); put(P1,1,92,txt("The shop is not open yet."));
    put(P1,2,1,cat({0x25c6},txt("Introduction")));
    put(P1,2,14,cat(cat(cat(cat(cat(txt("Welcome to the "),{0x10,0x8181,0xff01}),txt("Customization Menu")),{0x1b}),
                        cat(cat(txt(".\nWhenever you see "),{0x15,0x2439}),txt(" there, press "))),cat(cat({0x1e,0x2601,0x1e,0x2701},txt(" to open the help manual. Check ")),cat({0x15,0x2311},txt(" now and then.")))));
    ram[AR]=A; ram[MP]=M; ram[M+0x140]=B; ram[B+0xb3c]=5; ram[C+0x20]=0; ram[C+0x24]=6; ram[C+4]=0;
    ram[B+0x89c]=H1; ram[B+0x8a0]=H2; ram[B+0x2e04]=0; for(uint32_t i=0;i<7;i++) ram[B+0xbb0+i]=(i==4||i==6)?0:1;
    ram[FW]=F; ram[F+0xc8]=0;
    const std::string intro="Customization Introduction. Welcome to the Customization Menu. Whenever you see Manual there, press Start to open the help manual. Check New now and then. Circle to close.";
    size_t k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()==intro,"customization: introduction page read with its pictures and Start named");
    a->on_frame(); CHECK(said.size()==k+1,"customization: introduction no repeat");
    a->command(oga::Command::WhereAmI); CHECK(said.back()==intro,"customization: query reads the introduction");
    // The guide's pages (addendum 123): the window at the word 0x08B84B4C, the page showing at
    // +0x10A4, 28-byte records from +0x1A (+0x20 how many texts, +0x22 title, +0x24 first text).
    { const uint32_t GH=0x08b84b4c, GP=0x09701640, GQ=0x09703002;
      put(P1,2,9,cat({0x25c7},txt("Equipping Accessories"))); put(P1,2,24,txt("You got an accessory! Good!"));
      put(P1,2,2,cat({0x25c6},txt("Viewing Your Stats"))); put(P1,2,15,txt("Below is a summary.")); put(P1,2,16,txt("ATK (attack power)"));
      auto rec=[&](uint32_t i,int n,int t,int x){ uint32_t r=GP+28*i; ram[r+0x20]=(uint32_t)n; ram[r+0x22]=(uint32_t)t; ram[r+0x24]=(uint32_t)x; ram[r+0x26]=(uint32_t)x+1; };
      rec(0,1,1,14); rec(1,2,2,15); rec(2,2,99,15); rec(7,1,9,24); rec(8,1,99,24); rec(9,1,9,25);
      ram[GH]=GP; ram[GP+0xedc]=H1; ram[GP+0xee0]=2; ram[GP+0x10a4]=0; ram[GP+0x10ec]=0;
      k=said.size(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"guide: the window on the introduction, no repeat");
      const std::string acc="Customization Equipping Accessories. You got an accessory! Good! Circle to close.";
      ram[GP+0x10a4]=7; a->on_frame(); CHECK(said.size()==k+1 && said.back()==acc,"guide: the next page is read as it comes up");
      a->on_frame(); CHECK(said.size()==k+1,"guide: no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==acc,"guide: query reads the page showing");
      // A page of two texts turns with Left and Right: P+0x10EC is the text showing (addendum 125).
      ram[GP+0x10a4]=1; a->on_frame(); CHECK(said.back()=="Customization Viewing Your Stats, page 1 of 2. Below is a summary. Circle to close.","guide: a page of two texts reads its first");
      ram[GP+0x10ec]=1; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Customization Viewing Your Stats, page 2 of 2. ATK (attack power) Circle to close.","guide: turning the page reads the second text");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization Viewing Your Stats, page 2 of 2. ATK (attack power) Circle to close.","guide: query on a page of two texts");
      ram[GP+0x10ec]=2; a->on_frame(); CHECK(said.back()==intro,"guide: a text past the page's leaves the introduction's lines");
      ram[GP+0x10ec]=0;
      ram[GP+0x10a4]=8; k=said.size(); a->on_frame(); CHECK(said.size()==k,"guide: a page whose title can't be read, silent");
      ram[GP+0x10a4]=2; a->on_frame(); CHECK(said.size()==k,"guide: a page of two texts whose title can't be read, silent");
      ram[GP+0x10a4]=7; a->on_frame(); put(P1,2,25,txt("Another accessory!")); ram[GP+0x10a4]=9; a->on_frame();
      CHECK(said.back()=="Customization Equipping Accessories. Another accessory! Circle to close.","guide: a page with the same title and another text is read");
      // Each guard leaves the window unread, so the fixed introduction lines stand.
      struct GG { uint32_t at, bad; const char* m; } gg[]={ {GP+0xedc,H2,"guide: another file's window"}, {GP+0xee0,3,"guide: another table"},
        {GP+0x10a4,0x96,"guide: a page past the records"}, {GP+0x7*28+0x20,0,"guide: a page with no text"}, {GP+0x7*28+0x20,10,"guide: a page with ten texts"},
        {GH,GQ,"guide: an unaligned window"}, {GH,0,"guide: no window"} };
      // The unaligned window leads on to a good-looking one, so only the alignment check stops it.
      ram[GP+28*0x96+0x20]=1; ram[GP+28*0x96+0x22]=9; ram[GP+28*0x96+0x24]=24;   // a good-looking record past the last
      ram[GQ+0xedc]=H1; ram[GQ+0xee0]=2; ram[GQ+0x10a4]=7; ram[GQ+7*28+0x20]=1; ram[GQ+7*28+0x22]=9; ram[GQ+7*28+0x24]=24;
      for(const GG& g: gg){ ram[GP+0x10a4]=7; a->on_frame(); CHECK(said.back()==acc,g.m); uint32_t keep=ram[g.at]; ram[g.at]=g.bad; a->on_frame(); CHECK(said.back()==intro,g.m); ram[g.at]=keep; }
      ram[GP+0x10a4]=0; a->on_frame(); CHECK(said.back()==intro,"guide: back to the introduction's page");
      ram.erase(GH); for(auto it=ram.begin(); it!=ram.end();){ if(it->first>=GP && it->first<GP+0x3100) it=ram.erase(it); else ++it; } a->on_frame(); }
    ram[F+0xc8]=0x40; a->on_frame(); CHECK(said.back()=="Customization. Abilities. Customize attacks and passive abilities.","customization: closing the introduction reads the list");
    // Start's manual (addendum 125): the guide's window with P+8 2 (the list of topics) or 5 (a
    // page), P+0x14 the heading's line, P+0x18 the topics, the list's cursor at P+0x10A0.
    { const uint32_t GH=0x08b84b4c, MP=0x09701640, MC=MP+0x10a0;
      put(P1,2,0,txt("Customization Menu")); put(P1,2,1,cat({0x25c6},txt("Introduction"))); put(P1,2,2,cat({0x25c6},txt("Viewing Your Stats")));
      put(P1,2,9,cat({0x25c7},txt("Equipping Accessories"))); put(P1,2,24,txt("You got an accessory! Good!"));
      put(P1,2,15,txt("Below is a summary.")); put(P1,2,16,txt("ATK (attack power)"));
      auto rec=[&](uint32_t i,int n,int t,int x){ uint32_t r=MP+28*i; ram[r+0x20]=(uint32_t)n; ram[r+0x22]=(uint32_t)t; ram[r+0x24]=(uint32_t)x; ram[r+0x26]=(uint32_t)x+1; };
      rec(0,1,1,14); rec(1,2,2,15); rec(2,1,9,24);
      ram[MP+0xedc]=H1; ram[MP+0xee0]=2; ram[MP+8]=2; ram[MP+0x14]=0; ram[MP+0x18]=3; ram[MP+0x10ec]=0xfbfbfbfb;
      ram[MC]=0xc; ram[MC+4]=0; ram[MC+0xc]=2; ram[MC+0x20]=0; ram[MC+0x24]=2; ram[GH]=MP;
      k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Manual, Customization Menu. Introduction","manual: opening names the heading and the topic");
      a->on_frame(); CHECK(said.size()==k+1,"manual: no repeat");
      ram[MC+4]=1; a->on_frame(); CHECK(said.back()=="Viewing Your Stats","manual: a move on the list");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Customization Menu: Viewing Your Stats, 2 of 3","manual: query on the list");
      ram[MP+8]=5; ram[MP+0x10ec]=0; a->on_frame(); CHECK(said.back()=="Viewing Your Stats, page 1 of 2. Below is a summary.","manual: a topic's page of two texts");
      ram[MP+0x10ec]=1; a->on_frame(); CHECK(said.back()=="Page 2 of 2. ATK (attack power)","manual: turning the page");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Customization Menu, Viewing Your Stats, page 2 of 2. ATK (attack power)","manual: query on a page");
      ram[MP+8]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Viewing Your Stats","manual: back on the list, the topic alone");
      ram[MC+4]=2; a->on_frame(); ram[MP+8]=5; ram[MP+0x10ec]=0; a->on_frame(); CHECK(said.back()=="Equipping Accessories. You got an accessory! Good!","manual: a page of one text");
      { std::vector<uint32_t> u=cat(cat(cat(txt("One: "),{0x1e,0xd01}),cat(txt(", two: "),{0x1e,0xe01})),cat(cat(txt(", three: "),{0x1e,0xf01}),cat(txt(", any: "),{0x1e,0x1001})));
        u=cat(u,txt(".\nTypes"));
        const uint32_t kinds[]={0x101,0x301,0x401,0x501,0x601,0x701,0x801,0x901,0xa01,0xb01}; const char* w[]={"a","b","c","d","e","f","g","h","i","j"};
        for(int i=0;i<10;i++) u=cat(cat(u,{'\n',0x3000,0x1e,kinds[i]}),txt((std::string(" ")+w[i]).c_str()));
        u=cat(cat(u,{'\n','\n',0x3000,0x1e,0x101}),txt(" k"));   // after a blank line: a new sentence, not an item
        u=cat(cat(u,{'\n',0x15,0x2217}),txt("Basic"));           // a silent picture opening a line is no item
        put(P1,2,30,u); ram[MP+28*2+0x24]=30; a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="Manual, Customization Menu, Equipping Accessories. One: star rank, two: A rank, three: B rank, any: C rank. Types, a, b, c, d, e, f, g, h, i, j. k Basic","manual: the ranks' stars named, the booster kinds' icons silent and their lines a list");
        ram[MP+28*2+0x24]=24; }
      // Addendum 127: the item kinds' pictures, the Summonstone and the combination mark say
      // nothing beside their own words, and the face buttons' diamond is named.
      { std::vector<uint32_t> u=txt("Items\n");
        const uint32_t kinds[]={0x1601,0x1701,0x1801,0x1901}; const char* w[]={"(weapon): attack","(hand): defense","(head): bravery","(body): HP"};
        for(int i=0;i<4;i++) u=cat(cat(u,{'\n',0x3000,0x1e,kinds[i]}),txt(w[i]));
        u=cat(cat(u,txt("\n\nEquip a ")),cat({0x1e,0x1f01},txt("Summonstone.")));
        u=cat(cat(u,{'\n','\n',0x3000,0x1e,0x2201}),txt("Glorious Gold (1/3)"));
        u=cat(cat(cat(u,txt("\n\nPress ")),cat({0x1e,0x8001},txt(" and "))),cat({0x1e,0x201},txt(" to change.")));
        put(P1,2,30,u); ram[MP+28*2+0x24]=30; a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="Manual, Customization Menu, Equipping Accessories. Items. (weapon): attack, (hand): defense, (head): bravery, (body): HP. Equip a Summonstone. Glorious Gold (1/3). Press Cross and face buttons to change.","manual: item kinds, the Summonstone and the combination mark silent, the face buttons named");
        ram[MP+28*2+0x24]=24; }
      ram[MP+8]=2; a->on_frame(); ram[MC+4]=1; a->on_frame(); ram[MP+8]=5; ram[MP+0x10ec]=1; a->on_frame(); CHECK(said.back()=="Viewing Your Stats, page 2 of 2. ATK (attack power)","manual: a page opened on its second text names the topic");
      ram[MC+4]=2; ram[MP+0x10ec]=0; a->on_frame(); CHECK(said.back()=="Equipping Accessories. You got an accessory! Good!","manual: another topic's page with no list between names its topic");
      ram[MC+4]=1; ram[MP+0x10ec]=1; a->on_frame(); CHECK(said.back()=="Viewing Your Stats, page 2 of 2. ATK (attack power)","manual: and back");
      ram[MP+8]=2; a->on_frame();
      { uint32_t keep=ram[MP+0x14]; ram[MP+0x14]=200; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual: Viewing Your Stats, 2 of 3","manual: a heading that can't be read"); ram[MP+0x14]=keep; }
      { ram[B+0xb3c]=9; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Customization Menu: Viewing Your Stats, 2 of 3","manual: over a part too"); ram[B+0xb3c]=5; }
      { ram[F+0xc8]=0; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Customization Viewing Your Stats",0)==0,"manual: not while the introduction's flag is clear"); ram[F+0xc8]=0x40; }
      const std::string list="Customization. Abilities, 1 of 7. Customize attacks and passive abilities.";
      struct MG { uint32_t at, bad; const char* m; } mg[]={ {MP+8,3,"manual: another state"}, {MP+0x18,0,"manual: no topics"}, {MP+0x18,31,"manual: too many topics"},
        {MC,8,"manual: another cursor"}, {MC+0x20,1,"manual: another first row"}, {MC+0x24,3,"manual: the cursor's bounds disagree"}, {MC+4,3,"manual: a row past the last"},
        {MP+0xedc,H2,"manual: another file's window"}, {MP+0xee0,3,"manual: another table"}, {GH,0,"manual: no window"} };
      for(const MG& g: mg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,g.m); ram[g.at]=keep; }
      { ram[MP+0x18]=4; ram[MC+0xc]=3; ram[MC+0x24]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Manual, Customization Menu: Viewing Your Stats, 2 of 4","manual: the cursor's last row is the topics'");
        ram[MP+0x18]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,"manual: a last row that isn't the topics'"); ram[MC+0xc]=2; ram[MC+0x24]=2; }
      { ram[MP+8]=5; ram[MP+0x10ec]=2; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,"manual: a text past the page's"); ram[MP+0x10ec]=0; ram[MP+8]=2; }
      // Topic counts out of range, each with a cursor that agrees with it.
      { ram[MP+0x18]=0; ram[MC+0xc]=0xffffffff; ram[MC+0x24]=0xffffffff; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,"manual: no topics, with a cursor to match");
        ram[MP+0x18]=31; ram[MC+0xc]=30; ram[MC+0x24]=30; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,"manual: 31 topics, with a cursor to match");
        ram[MP+0x18]=3; ram[MC+0xc]=2; ram[MC+0x24]=2; }
      { rec(3,1,1,14); ram[MP+8]=5; ram[MC+4]=3; ram[MP+0x10ec]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()==list,"manual: a page past the topics");
        ram[MC+4]=1; ram[MP+8]=2; }
      ram[MP+8]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Customization. Abilities. Customize attacks and passive abilities.","manual: closing reads the list");
      ram[MP+8]=2; a->on_frame(); CHECK(said.back()=="Manual, Customization Menu. Viewing Your Stats","manual: opening again on the same topic names the heading");
      ram.erase(GH); for(auto it=ram.begin(); it!=ram.end();){ if(it->first>=MP && it->first<MP+0x3100) it=ram.erase(it); else ++it; } a->on_frame(); }
    ram[C+4]=1; ram[B+0x2e04]=1; a->on_frame(); CHECK(said.back()=="Equipment. Equip weapons and armor.","customization: move reads the row and its help");
    ram[C+4]=4; ram[B+0x2e04]=107; a->on_frame(); CHECK(said.back()=="Assist, unavailable. No assist character selected.","customization: greyed row is unavailable");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization. Assist, unavailable, 5 of 7. No assist character selected.","customization: query gives the place in the list");
    // A wrap to the first row whose help line comes a frame late waits for it.
    ram[C+4]=6; ram[B+0x2e04]=92; a->on_frame(); CHECK(said.back()=="Shop, unavailable. The shop is not open yet.","customization: last row");
    ram[C+4]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"customization: new row waits for its help line");
    ram[B+0x2e04]=0; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Abilities. Customize attacks and passive abilities.","customization: row read once its help line comes");
    a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame(); CHECK(said.size()==k+1,"customization: no repeat after the wait");
    // A help line that never changes: the row is read after the wait.
    ram[C+4]=5; ram[B+0x2e04]=0xffff; a->on_frame(); k=said.size(); ram[C+4]=3; a->on_frame(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"customization: same help, still waiting");
    a->on_frame(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"customization: same help, waits six frames");
    a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Summons","customization: row with no help read after the wait");
    ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame();
    // Inside a part (addendum 76): with no part object yet the screen waits 20 frames, then says
    // it isn't read; the query says so; back on the list reads the list again.
    auto frames=[&](int n){ for(int i=0;i<n;i++) a->on_frame(); };
    ram[C+4]=1; ram[B+0x2e04]=1; a->on_frame(); ram[B+0xb3c]=9; k=said.size(); frames(19); CHECK(said.size()==k,"customization part: unknown screen waits");
    a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Equipment. This screen isn't read yet.","customization part: unknown screen named after the wait");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment. This screen isn't read yet.","customization part: query on an unknown screen");
    ram[B+0xb3c]=5; a->on_frame(); CHECK(said.back()=="Customization. Equipment. Equip weapons and armor.","customization: back on the list");
    // Equipment's first list: its object at block+0xC04, the cursor at P+0x2568, the mode word at
    // P+0x255C, one byte a row at P+0xA68C (0 refused), labels from the help file's table 0.
    { const uint32_t PE=0x09713ac0, EC=PE+0x2568, EM=PE+0x255c, EN=PE+0xa68c;
      put(P1,0,0x1b,txt("Equip")); put(P1,0,0x1c,txt("Unequip")); put(P1,0,0x1d,txt("Remove All")); put(P1,0,0x1e,txt("Optimize"));
      put(P1,0,0x31,txt("Remove all equipment?")); put(P1,0,0x32,txt("Optimize equipment?"));
      put(P1,1,0x25,txt("Equip items.")); put(P1,1,0x30,txt("Remove currently equipped items.")); put(P1,1,0x32,txt("Remove all currently equipped items."));
      put(P1,1,0x33,txt("Automatically equip the items with the highest stats."));
      ram[B+0xc04]=PE; ram[EC]=8; ram[EC+4]=0; ram[EC+0x20]=0; ram[EC+0x24]=3; ram[EM]=0x1000; for(uint32_t i=0;i<4;i++) ram[EN+i]=i!=1;
      ram[B+0x980]=0; ram[B+0xbc0]=9; ram[B+0xbc4]=1; ram[B+0xbe0]=0; ram[B+0xbe4]=1;
      ram[B+0xb3c]=9; ram[B+0x2e04]=1; k=said.size(); a->on_frame(); a->on_frame(); CHECK(said.size()==k,"customization part: arrival waits for the part's help line");
      ram[B+0x2e04]=0x25; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Equipment. Equip. Equip items.","customization part: arrival names the part, the row and its help");
      a->on_frame(); CHECK(said.size()==k+1,"customization part: no repeat");
      ram[EM]=0; a->on_frame(); CHECK(said.size()==k+1,"customization part: the first move's flag going is no change");
      ram[EC+4]=1; ram[B+0x2e04]=0x30; a->on_frame(); CHECK(said.back()=="Unequip, unavailable. Remove currently equipped items.","customization part: refused row is unavailable");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment: Unequip, unavailable, 2 of 4. Remove currently equipped items.","customization part: query gives the place");
      ram[EC+4]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"customization part: move waits for the help line");
      ram[B+0x2e04]=0x32; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Remove All. Remove all currently equipped items.","customization part: row read with its own help");
      // Remove All asks Yes or No: the box's text object and its cursor, opening on No.
      ram[EM]=0x800; ram[B+0x980]=0x08bf3f24; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Remove all equipment? No.","customization box: question and No");
      ram[B+0xbc4]=0; a->on_frame(); CHECK(said.back()=="Yes","customization box: move to Yes");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization. Remove all equipment? Yes.","customization box: query repeats the question");
      ram[B+0xbc4]=1; a->on_frame(); CHECK(said.back()=="No","customization box: back to No");
      { uint32_t keep=ram[B+0xbe4]; ram[B+0xbe4]=2; ram[B+0xbc4]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"customization box: wrong bound is not a box (screen not read, waiting)");
        ram[B+0xbe4]=keep; ram[B+0xbc4]=1; a->on_frame(); CHECK(said.back()=="Remove all equipment? No.","customization box: box again"); }
      ram[EM]=0; ram[B+0x980]=0; ram[B+0xbc4]=0; a->on_frame(); CHECK(said.back()=="Remove All. Remove all currently equipped items.","customization box: closing reads the row without the part's name");
      // Optimize's own question; a box from a deeper screen asks plainly.
      ram[EC+4]=3; ram[B+0x2e04]=0x33; a->on_frame(); CHECK(said.back()=="Optimize. Automatically equip the items with the highest stats.","customization part: last row");
      ram[EM]=0x800; ram[B+0x980]=0x08bf3f24; ram[B+0xbc4]=1; a->on_frame(); CHECK(said.back()=="Optimize equipment? No.","customization box: Optimize's question");
      ram[EM]=2; ram[B+0x980]=0; a->on_frame(); ram[EM]=0x802; ram[B+0x980]=0x08bf3f24; a->on_frame(); CHECK(said.back()=="Yes or No? No.","customization box: from a deeper screen, plain question");
      ram[EM]=0; ram[B+0x980]=0; a->on_frame();
      // A deeper screen (the mode word's other bits) waits, then says it isn't read.
      ram[EM]=2; k=said.size(); frames(19); CHECK(said.size()==k,"customization part: deeper screen waits");
      a->on_frame(); CHECK(said.back()=="Equipment. This screen isn't read yet.","customization part: deeper screen not read");
      ram[EM]=0; a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame(); a->on_frame();
      CHECK(said.back()=="Optimize. Automatically equip the items with the highest stats.","customization part: back on the first list");
      // Guards on the part's cursor: each one makes it a screen not read.
      struct PG { uint32_t at, bad; const char* name; };
      const PG pg[]={ {EC,9,"customization part: cursor flags"}, {EC+0x24,4,"customization part: cursor bound"}, {EC+4,4,"customization part: cursor past the rows"},
        {B+0xc04,0,"customization part: no part object"}, {B+0xc04,PE+2,"customization part: unaligned part object"} };
      for(const PG& g: pg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; frames(20); CHECK(said.back()=="Equipment. This screen isn't read yet.",g.name);
        ram[g.at]=keep; frames(8); CHECK(said.back()=="Optimize. Automatically equip the items with the highest stats.",g.name); }
      // Summons: one byte for the whole list.
      const uint32_t SC=PE+0x1934, SG=PE+0x19e3;
      put(P1,0,0x8b,txt("Set reserves")); put(P1,0,0x8c,txt("Clear reserves")); put(P1,1,0x41,txt("Equip Summonstones."));
      ram[B+0xb3c]=5; ram[C+4]=3; ram[B+0x2e04]=0; a->on_frame();
      ram[SC]=8; ram[SC+4]=0; ram[SC+0x20]=0; ram[SC+0x24]=3; ram[PE+0x1928]=0; ram[SG]=0;
      ram[B+0xb3c]=9; ram[B+0x2e04]=0x41; frames(8); CHECK(said.back()=="Summons. Equip, unavailable. Equip Summonstones.","customization summons: list refused as a whole");
      ram[SG]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Summons: Equip, 1 of 4. Equip Summonstones.","customization summons: list on");
      put(P1,1,0x43,txt("Remove currently equipped Summonstones.")); ram[SG+1]=0;
      ram[SC+4]=1; ram[B+0x2e04]=0x43; a->on_frame(); CHECK(said.back()=="Unequip. Remove currently equipped Summonstones.","customization summons: one byte for every row");
      ram[B+0xb3c]=5; ram[C+4]=0; a->on_frame();
      // Equipment's slots and item lists (addendum 117): the slot cursor at P+0x2594, the item
      // cursor at P+0x25C0, a list per slot from P+0x26BC, the pieces worn at block+0xC80+0x9A,
      // the info box's piece at P+0x95CC and its countdown at P+0x95F0, the drawn numbers.
      { const uint32_t ES=PE+0x2594, EI=PE+0x25c0, SH=PE+0x95cc, RD=PE+0x95f0, WN=B+0xc80+0x9a, GD=0x09a99e00, GCN=0x09a99000, GN=0x09b70000;
        auto L=[&](int sl){ return PE+0x26bc+0x15f8*(uint32_t)sl; };
        auto u16s=[&](uint32_t ad,const char* t){ uint32_t i=0; for(;t[i];i++) ram[ad+2*i]=(uint8_t)t[i]; ram[ad+2*i]=0; };
        const char* gn[]={"Broadsword","Kunai","Buckler"}; const uint32_t gid[]={0,0x35,0x39}, gk[]={0,0xb,0xc}; uint32_t o=0x10;
        ram[0x09b4e828]=3; ram[0x09b4e82c]=GN; ram[GN]=3; ram[0x089d740c]=GD; ram[0x089d7408]=GCN; ram[GCN+8]=3;
        for(uint32_t i=0;i<3;i++){ ram[GN+2+2*i]=o; uint32_t ad=GN+2*o; uint32_t len=(uint32_t)strlen(gn[i]); ram[ad]=2*(len+1);
          for(uint32_t c=0;c<len;c++) ram[ad+2+2*c]=(uint8_t)gn[i][c]; ram[ad+2+2*len]=0; o+=len+2;
          uint32_t d=GD+0x68*i; ram[d]=gid[i]; ram[d+2]=i; ram[d+0xd]=gk[i]; ram[d+0xe]=1; }
        put(P1,0,0x57,txt("Equip Level")); put(P1,0,0x63,txt("Sword")); put(P1,0,0x6e,txt("Parrying")); put(P1,0,0x6f,txt("Shield"));
        put(P1,1,0x26,txt("Equip items that mainly raise attack.")); put(P1,1,0x27,txt("Equip items that mainly raise defense."));
        put(P1,1,0x28,txt("Equip items that mainly raise bravery.")); put(P1,1,0x2a,txt("Select an item to equip.")); put(P1,1,0x31,txt("Select something to unequip."));
        auto lst=[&](int sl,std::vector<std::array<uint32_t,3>> e){ for(size_t i=0;i<e.size();i++){ ram[L(sl)+8*(uint32_t)i]=e[i][0]; ram[L(sl)+8*(uint32_t)i+2]=e[i][1]; ram[L(sl)+8*(uint32_t)i+4]=e[i][2]; } ram[L(sl)+8*(uint32_t)e.size()]=0x7fff; };
        lst(0,{{0,1,1}}); lst(1,{{0x39,1,1},{0x35,2,0}}); lst(2,{}); lst(3,{});
        ram[WN]=0; ram[WN+2]=0x39; ram[WN+4]=0xffff; ram[WN+6]=0xffff;
        const char* tot[]={"1061","331","101","15","16","11"};
        for(uint32_t r=0;r<6;r++){ u16s(PE+0xd58+0x180*r,tot[r]); u16s(PE+0xd58+0x180*r+0x80,tot[r]); u16s(PE+0xd58+0x180*r+0x100,"0"); }
        ram[ES]=8; ram[ES+4]=0; ram[ES+0x20]=0; ram[ES+0x24]=3; ram[SH]=0; ram[RD]=0; u16s(PE+0x16d8,"ATK+4 ");
        ram[C+4]=1; ram[B+0x2e04]=1; a->on_frame();
        ram[EC+4]=0; ram[EM]=0; ram[B+0xb3c]=9; ram[B+0x2e04]=0x25; frames(8); CHECK(said.back()=="Equipment. Equip. Equip items.","customization gear: the first list");
        ram[EM]=2; ram[B+0x2e04]=0x26; k=said.size(); frames(4); CHECK(said.size()==k,"customization gear: the slots hold while they are drawn");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Equip. Weapon: Broadsword, new items. Sword, Equip Level 1. ATK+4. Equip items that mainly raise attack.","customization gear: arrival names Equip, the slot, its piece, kind, level and effects");
        // The info box is drawn after the cursor: the row waits for it.
        ram[ES+4]=1; ram[B+0x2e04]=0x27; ram[RD]=2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"customization gear: a move waits for the info box");
        ram[RD]=0; frames(2); CHECK(said.size()==k,"customization gear: the box still shows the old piece");
        ram[SH]=0x39; ram[RD]=1; frames(2); CHECK(said.size()==k,"customization gear: the box's piece is new but its text is still to be drawn");
        ram[RD]=0; u16s(PE+0x16d8,"DEF+3"); a->on_frame(); CHECK(said.size()==k,"customization gear: and waits two frames");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Hand: Buckler, new items. Shield, Equip Level 1. DEF+3. Equip items that mainly raise defense.","customization gear: the slot read once its box is drawn");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Equip: Hand: Buckler, new items, 2 of 4. Shield, Equip Level 1. DEF+3. Equip items that mainly raise defense. Stats: HP 1061, CP 331, Bravery 101, Attack 15, Defense 16, Luck 11","customization gear: query gives the place and the stats");
        ram[ES+4]=2; ram[B+0x2e04]=0x28; ram[SH]=0xffff; a->on_frame(); CHECK(said.back()=="Head: empty. Equip items that mainly raise bravery.","customization gear: an empty slot");
        { uint32_t keep=ram[SH]; ram[ES+4]=0; ram[B+0x2e04]=0x26; k=said.size(); for(int i=0;i<21;i++) a->on_frame();
          CHECK(said.size()==k+1 && said.back()=="Weapon: Broadsword, new items. Sword, Equip Level 1. Equip items that mainly raise attack.","customization gear: a box never drawn leaves the effects out"); ram[SH]=keep; }
        ram[ES+4]=1; ram[B+0x2e04]=0x27; ram[SH]=0x39; a->on_frame(); CHECK(said.back().rfind("Hand: Buckler",0)==0,"customization gear: back on Hand");
        // Cross on a slot: its item list.
        ram[EM]=6; ram[EI]=0xc; ram[EI+4]=0; ram[EI+0xc]=1; ram[EI+0x20]=0; ram[EI+0x24]=1; ram[B+0x2e04]=0x2a; k=said.size(); frames(4); CHECK(said.size()==k,"customization gear: the list holds while it is drawn");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Hand. Select an item to equip. Buckler x1, new, equipped. Shield, Equip Level 1. DEF+3","customization gear: list arrival with the slot, the help, the piece worn");
        ram[EI+4]=1; ram[SH]=0x35; u16s(PE+0xd58+0x180*3+0x80,"17"); u16s(PE+0xd58+0x180*4+0x80,"14"); u16s(PE+0x16d8,"ATK+2 DEF+1"); k=said.size(); frames(6); CHECK(said.size()==k,"customization gear: the help stays, the move waits");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Kunai x2. Attack 15 to 17, Defense 16 to 14. Parrying, Equip Level 1. ATK+2 DEF+1","customization gear: an item with what equipping it changes");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Hand: Kunai x2, 2 of 2. Attack 15 to 17, Defense 16 to 14. Parrying, Equip Level 1. ATK+2 DEF+1","customization gear: query in the list");
        ram[SH]=0x39; u16s(PE+0xd58+0x180*3+0x80,"15"); u16s(PE+0xd58+0x180*4+0x80,"16"); u16s(PE+0x16d8,"DEF+3");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Hand: Buckler x1, new, equipped, 2 of 2. Shield, Equip Level 1. DEF+3","customization gear: the row is the piece the box shows");
        { uint32_t keep=ram[EI+0xc]; ram[EI+0xc]=2; ram[EI+0x24]=2; frames(20); CHECK(said.back()=="Equipment. This screen isn't read yet.","customization gear: a list not the cursor's length is not read");
          ram[EI+0xc]=keep; ram[EI+0x24]=keep; ram[SH]=0x35; frames(14); CHECK(said.back().rfind("Hand. Select an item to equip. Kunai x2",0)==0,"customization gear: read again"); }
        { ram[EI+0x24]=0; frames(20); CHECK(said.back()=="Equipment. This screen isn't read yet.","customization gear: the cursor's bound not its last row is not read");
          ram[EI+0x24]=1; frames(14); CHECK(said.back().rfind("Hand. Select an item to equip. Kunai x2",0)==0,"customization gear: read once more"); }
        // Back on the slots: the slot alone, not Equip again.
        ram[EM]=2; ram[B+0x2e04]=0x27; ram[SH]=0x39; u16s(PE+0x16d8,"DEF+3"); k=said.size(); frames(5); CHECK(said.size()==k+1 && said.back()=="Hand: Buckler, new items. Shield, Equip Level 1. DEF+3. Equip items that mainly raise defense.","customization gear: back from the list reads the slot alone");
        // Unequipping: the row's piece changes under the cursor.
        ram[WN+2]=0xffff; ram[SH]=0xffff; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Hand: empty, new items. Equip items that mainly raise defense.","customization gear: a piece taken off is read");
        a->on_frame(); a->on_frame(); CHECK(said.size()==k+1,"customization gear: no repeat");
        // A slot with nothing to equip.
        ram[ES+4]=2; ram[B+0x2e04]=0x28; a->on_frame(); ram[EM]=6; ram[EI+4]=0; ram[EI+0xc]=0; ram[EI+0x24]=0; ram[B+0x2e04]=0x2a; frames(5);
        CHECK(said.back()=="Head. No items to equip.","customization gear: an empty list");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Head. No items to equip.","customization gear: query on an empty list");
        // Unequip's slots.
        ram[EM]=0; ram[EC+4]=1; ram[EN+1]=1; ram[B+0x2e04]=0x30; frames(8); ram[WN+2]=0x39;
        ram[EM]=2; ram[ES+4]=0; ram[SH]=0; u16s(PE+0x16d8,"ATK+4"); ram[B+0x2e04]=0x31; frames(5);
        CHECK(said.back()=="Unequip. Weapon: Broadsword, new items. Sword, Equip Level 1. ATK+4. Select something to unequip.","customization gear: Unequip's slots");
        a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Customization, Equipment, Unequip: Weapon: Broadsword, new items, 1 of 4.",0)==0,"customization gear: query names Unequip");
        { uint32_t keep=ram[ES]; ram[ES]=9; frames(20); CHECK(said.back()=="Equipment. This screen isn't read yet.","customization gear: slot cursor flags"); ram[ES]=keep; frames(8); }
        { uint32_t keep=ram[L(0)+8]; ram[L(0)+8]=0; frames(20); CHECK(said.back()=="Equipment. This screen isn't read yet.","customization gear: a list with no end is not read"); ram[L(0)+8]=keep; frames(8); }
        lst(0,{{0,1,0}}); ram[ES+4]=1; ram[B+0x2e04]=0x27; ram[SH]=0x39; u16s(PE+0x16d8,"DEF+3"); a->on_frame(); ram[ES+4]=0; ram[B+0x2e04]=0x26; ram[SH]=0; u16s(PE+0x16d8,"ATK+4"); a->on_frame();
        CHECK(said.back()=="Weapon: Broadsword. Sword, Equip Level 1. ATK+4. Equip items that mainly raise attack.","customization gear: nothing new, no tag");
        ram[EM]=0; ram[EC+4]=0; ram[B+0xb3c]=5; ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
      // Accessories' slots and item list (addendum 118): the slot cursor at P+0x1BC4, the item
      // cursor at P+0x1BF0, one list for the three slots at P+0x1CB8 (its count at P+0x1CB4), the
      // accessories worn at block+0xC80+0xA2, the box's accessory at P+0x3638 and its countdown at
      // P+0x365C, the box's text in the game's message buffer at 0x09B48C88, the stats at P+0xC7A.
      { const uint32_t AC=PE+0x1b98, AM=PE+0x1b80, AN=PE+0x46a8, AS=PE+0x1bc4, AI=PE+0x1bf0, AL=PE+0x1cb8, SH=PE+0x3638, RD=PE+0x365c, WN=B+0xc80+0xa2;
        const uint32_t ID=0x09a9a800, ICN=0x09a99100, IN=0x09b71000, TX=0x09b48c88;
        auto u16s=[&](uint32_t ad,const char* t){ uint32_t i=0; for(;t[i];i++) ram[ad+2*i]=(uint8_t)t[i]; ram[ad+2*i]=0; };
        auto box=[&](std::vector<uint32_t> u){ for(size_t i=0;i<u.size();i++) ram[TX+2*(uint32_t)i]=u[i]; ram[TX+2*(uint32_t)u.size()]=0; };
        const char* in[]={"Level 1-9","Reaper's Desire","Dragoon's Desire"}; const uint32_t iid[]={0x6f,0x125,0x131}, icat[]={1,3,3}, irank[]={0,2,2}; uint32_t o=0x10;
        ram[0x09b49118]=3; ram[0x09b4911c]=IN; ram[IN]=3; ram[0x089d72bc]=ID; ram[0x089d72b8]=ICN; ram[ICN+8]=3;
        for(uint32_t i=0;i<3;i++){ ram[IN+2+2*i]=o; uint32_t ad=IN+2*o; uint32_t len=(uint32_t)strlen(in[i]); ram[ad]=2*(len+1);
          for(uint32_t c=0;c<len;c++) ram[ad+2+2*c]=(uint8_t)in[i][c]; ram[ad+2+2*len]=0; o+=len+2;
          uint32_t d=ID+0x44*i; ram[d]=iid[i]; ram[d+2]=i; ram[d+0x12]=icat[i]; ram[d+0x14]=irank[i]; }
        put(P1,0,0x25,txt("Basic")); put(P1,0,0x26,txt("Booster")); put(P1,0,0x27,txt("Special")); put(P1,0,0x28,txt("Trade")); put(P1,0,0x29,txt("Equip Level (descending)")); put(P1,0,0x30,txt("Remove all currently equipped accessories?"));
        put(P1,1,2,txt("Equip accessories to boost stats.")); put(P1,1,0x34,txt("Equip accessories.")); put(P1,1,0x35,txt("Equip something to this slot."));
        put(P1,1,0x36,txt("Select an accessory to equip.")); put(P1,1,0x3f,txt("Select an accessory to remove."));
        auto lst=[&](std::vector<std::array<uint32_t,3>> e){ for(size_t i=0;i<e.size();i++){ ram[AL+8*(uint32_t)i]=e[i][0]; ram[AL+8*(uint32_t)i+2]=e[i][1]; ram[AL+8*(uint32_t)i+4]=e[i][2]; } ram[AL+8*(uint32_t)e.size()]=0x7fff; ram[AL-4]=(uint32_t)e.size(); };
        lst({{0x6f,1,1},{0x125,1,1},{0x131,1,0}}); ram[WN]=0xffff; ram[WN+2]=0xffff; ram[WN+4]=0xffff;
        const char* tot[]={"1061","331","101","11","13","11"};
        for(uint32_t r=0;r<6;r++){ u16s(PE+0xc7a+0x180*r,tot[r]); u16s(PE+0xc7a+0x180*r+0x80,tot[r]); u16s(PE+0xc7a+0x180*r+0x100,"0"); }
        // The buffer still holds another accessory's text: an empty slot leaves it out.
        box(cat(cat(cat({0x1e,0x101,0x10,0x141,0xff41},txt("When your level is 9 or\nunder")),{0x1b,'\n',0x3000,0x3000}),cat(cat(txt("Effect:  "),{0x10,0x101,0xff81}),cat(txt("1.5 times"),{0x1b}))));
        ram[AC]=8; ram[AC+4]=0; ram[AC+0x20]=0; ram[AC+0x24]=2; ram[AM]=0; for(uint32_t i=0;i<3;i++) ram[AN+i]=1;
        for(uint32_t i=3;i<10;i++) ram[WN+2*i]=0xffff;   // ten accessory slots on a stocked save
        ram[AS]=8; ram[AS+4]=0; ram[AS+0x20]=0; ram[AS+0x24]=9; ram[SH]=0xffff; ram[RD]=0;
        ram[C+4]=2; ram[B+0x2e04]=2; a->on_frame();
        ram[B+0xb3c]=9; ram[B+0x2e04]=0x34; frames(8); CHECK(said.back()=="Accessories. Equip. Equip accessories.","customization accessories: the first list");
        ram[AM]=2; ram[B+0x2e04]=0x35; k=said.size(); frames(4); CHECK(said.size()==k,"customization accessories: the slots hold while they are drawn");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Equip. Slot 1: empty. Equip something to this slot.","customization accessories: arrival names Equip and the empty slot, no tag for new items");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Equip: Slot 1: empty, 1 of 10. Equip something to this slot. Stats: HP 1061, CP 331, Bravery 101, Attack 11, Defense 13, Luck 11","customization accessories: query gives the ten slots and the stats");
        // Cross on a slot: the one list, the row's accessory read with its category and the box.
        ram[AM]=6; ram[AI]=0xc; ram[AI+4]=0; ram[AI+0xc]=2; ram[AI+0x20]=0; ram[AI+0x24]=2; ram[SH]=0x6f; ram[B+0x2e04]=0x36; k=said.size(); frames(4); CHECK(said.size()==k,"customization accessories: the list holds while it is drawn");
        a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Slot 1. Select an accessory to equip. Level 1-9 x1, new. Booster, star rank, one at a time. When your level is 9 or under. Effect: 1.5 times","customization accessories: list arrival, the box's codes left out and its Effect line a sentence");
        ram[AI+4]=1; ram[RD]=1; k=said.size(); frames(3); CHECK(said.size()==k,"customization accessories: a move waits for the box");
        ram[SH]=0x125; frames(3); CHECK(said.size()==k,"customization accessories: the box's accessory is new but its text is still to be drawn");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Slot 1: Reaper's Desire x1, new, 2 of 3. Trade, B rank, up to three","customization accessories: the buffer is not read before the box is drawn");
        box(cat(cat({0x10,0x141,0xff01},txt("LUK")),cat({0x1b},txt("+1")))); u16s(PE+0xc7a+0x180*5+0x80,"12"); ram[RD]=0; frames(2);
        CHECK(said.size()==k+2 && said.back()=="Reaper's Desire x1, new. Luck 11 to 12. Trade, B rank, up to three. LUK+1","customization accessories: the row read once the box is drawn, with what equipping it changes");
        // Equipped: back on the slots, the slot alone.
        ram[WN]=0x125; ram[AM]=2; ram[B+0x2e04]=0x35; u16s(PE+0xc7a+0x180*5,"12"); k=said.size(); frames(6);
        CHECK(said.size()==k+1 && said.back()=="Slot 1: Reaper's Desire. Trade, B rank, up to three. LUK+1. Equip something to this slot.","customization accessories: back from the list reads the slot alone");
        ram[AS+4]=1; ram[SH]=0xffff; frames(7); CHECK(said.back()=="Slot 2: empty. Equip something to this slot.","customization accessories: slot 2");
        // The other slots' list marks what another slot wears.
        ram[AM]=6; ram[AI+4]=1; ram[SH]=0x125; ram[B+0x2e04]=0x36; frames(6);
        CHECK(said.back()=="Slot 2. Select an accessory to equip. Reaper's Desire x1, new, in slot 1. Trade, B rank, up to three. LUK+1","customization accessories: worn in another slot");
        ram[AI+4]=0; ram[SH]=0x6f; box(txt("When your level is 9 or under")); frames(8); CHECK(said.back()=="Level 1-9 x1, new. Booster, star rank, one at a time. When your level is 9 or under","customization accessories: a move in the second slot's list");
        // Triangle's sorts (addendum 124): mode 0x206, a cursor 0x60 past the list's, the sort in
        // use 0x48 past it; Cross sorts and leaves the sorts up.
        { const uint32_t SO=AI+0x60, NW=AI+0x48;
          put(P1,0,0x22,txt("Default")); put(P1,0,0x23,txt("Rank (descending)")); put(P1,0,0x24,txt("Rank (ascending)"));
          put(P1,1,0x37,txt("Sort accessories by type.")); put(P1,1,0x38,txt("Sort accessories by rank (descending).")); put(P1,1,0x3d,txt("Sort trade accessories at the top."));
          ram[SO]=8; ram[SO+4]=0; ram[SO+0x20]=0; ram[SO+0x24]=6; ram[NW]=0; ram[AM]=0x206; ram[B+0x2e04]=0x37; k=said.size(); frames(8);
          CHECK(said.size()==k+1 && said.back()=="Sort. Default, current. Sort accessories by type.","customization sorts: arrival names the sort in use");
          ram[SO+4]=1; ram[B+0x2e04]=0x38; frames(4); CHECK(said.back()=="Rank (descending). Sort accessories by rank (descending).","customization sorts: a move");
          k=said.size(); ram[NW]=1; frames(4); CHECK(said.size()==k+1 && said.back()=="Rank (descending), current. Sort accessories by rank (descending).","customization sorts: Cross reads the row as the sort in use");
          k=said.size(); frames(8); CHECK(said.size()==k,"customization sorts: no repeat");
          a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Sort: Rank (descending), current, 2 of 7. Sort accessories by rank (descending).","customization sorts: query");
          ram[SO+4]=6; ram[B+0x2e04]=0x3d; frames(4); CHECK(said.back()=="Trade. Sort trade accessories at the top.","customization sorts: the last row, a category");
          ram[NW]=7; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Sort: Trade, 7 of 7. Sort trade accessories at the top.","customization sorts: a sort in use past the rows is none");
          ram[NW]=6; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Sort: Trade, current, 7 of 7. Sort trade accessories at the top.","customization sorts: the last row in use");
          { ram[SO+0x24]=5; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: six rows are not Accessories' sorts"); ram[SO+0x24]=6; }
          { ram[SO]=9; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: another cursor's flags"); ram[SO]=8; }
          { ram[SO+0x20]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: another first row"); ram[SO+0x20]=0; }
          { ram[SO+4]=7; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: a row past the last"); ram[SO+4]=6; }
          { ram[AM]=0x204; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: not over the item list"); ram[AM]=0x206; }
          { ram[AC+4]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: not from Equip"); ram[AC+4]=0; }
          { ram[AS+0x24]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories. This screen isn't read yet.","customization sorts: the slots must be Accessories'"); ram[AS+0x24]=9; }
          { ram[AI+4]=6; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Sort: Trade, current, 7 of 7. Sort trade accessories at the top.","customization sorts: the item list's own row does not matter"); ram[AI+4]=0; }
          // Closed: the sorted list is read again from its row.
          ram[AM]=6; ram[B+0x2e04]=0x36; frames(8); CHECK(said.back().rfind("Slot 2. Select an accessory to equip. Level 1-9",0)==0,"customization sorts: closing reads the list"); }
        { ram[AL-4]=4; frames(20); CHECK(said.back()=="Accessories. This screen isn't read yet.","customization accessories: a list not its count long is not read");
          ram[AL-4]=3; frames(14); CHECK(said.back().rfind("Slot 2. Select an accessory to equip. Level 1-9",0)==0,"customization accessories: read again"); }
        { ram[AS+0x24]=3; frames(20); CHECK(said.back()=="Accessories. This screen isn't read yet.","customization accessories: four slots is not Accessories");
          ram[AS+0x24]=9; frames(14); CHECK(said.back().rfind("Slot 2. Select an accessory to equip. Level 1-9",0)==0,"customization accessories: read once more"); }
        { uint32_t keep=ram[ID+0x12]; ram[ID+0x12]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Slot 2: Level 1-9 x1, new, 1 of 3. Star rank, one at a time. When your level is 9 or under","customization accessories: no category past Trade"); ram[ID+0x12]=keep; }
        // Its rank (addendum 126): the definition's +0x14, 0 to 3; past C none.
        { const char* rk[]={"Booster, star rank, one at a time","Booster, A rank, up to two","Booster, B rank, up to three","Booster, C rank, no limit","Booster"};
          for(uint32_t r=0;r<5;r++){ ram[ID+0x14]=r; a->command(oga::Command::WhereAmI); CHECK(said.back()==std::string("Customization, Accessories, Slot 2: Level 1-9 x1, new, 1 of 3. ")+rk[r]+". When your level is 9 or under","customization accessories: each rank"); }
          ram[ID+0x14]=0; }
        lst({}); ram[AI+4]=0; ram[AI+0xc]=0; ram[AI+0x24]=0; frames(8); CHECK(said.back()=="Slot 2. No items to equip.","customization accessories: an empty list");
        a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Slot 2. No items to equip.","customization accessories: query on an empty list");
        // Unequip's slots.
        lst({{0x6f,1,1},{0x125,1,1},{0x131,1,0}}); ram[AM]=0; ram[AC+4]=1; ram[B+0x2e04]=0x3e; frames(8);
        ram[AM]=2; ram[AS+4]=0; ram[SH]=0x125; box(cat(cat({0x10,0x141,0xff01},txt("LUK")),cat({0x1b},txt("+1")))); ram[B+0x2e04]=0x3f; frames(6);
        CHECK(said.back()=="Unequip. Slot 1: Reaper's Desire. Trade, B rank, up to three. LUK+1. Select an accessory to remove.","customization accessories: Unequip's slots");
        { ram[SH]=0x6f; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Accessories, Unequip: Slot 1: Reaper's Desire, 1 of 10. Trade, B rank, up to three. Select an accessory to remove. Stats: HP 1061, CP 331, Bravery 101, Attack 11, Defense 13, Luck 12","customization accessories: the box on another accessory is not read for the slot"); ram[SH]=0x125; }
        ram[WN]=0xffff; ram[SH]=0xffff; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Slot 1: empty. Select an accessory to remove.","customization accessories: a removed accessory is read");
        // Equipment's slots after Accessories' at the same row: another screen.
        ram[EM]=2; ram[EC+4]=1; ram[C+4]=1; ram[B+0x2e04]=0x31; frames(8); CHECK(said.back().rfind("Unequip. Weapon:",0)==0,"customization accessories: Equipment's slots are an arrival");
        // Equipment's sorts have five rows, Equip Level and Stats after Default.
        { const uint32_t EI=PE+0x25c0, SO=EI+0x60, NW=EI+0x48;
          put(P1,0,0x2a,txt("Equip Level (ascending)")); put(P1,0,0x2b,txt("Stats (descending)")); put(P1,0,0x2c,txt("Stats (ascending)")); put(P1,1,0x2e,txt("Sort by equipment stats (descending)."));
          ram[EC+4]=0; ram[SO]=8; ram[SO+4]=3; ram[SO+0x20]=0; ram[SO+0x24]=4; ram[NW]=3; ram[EM]=0x206; ram[B+0x2e04]=0x2e; frames(8);
          CHECK(said.back()=="Sort. Stats (descending), current. Sort by equipment stats (descending).","customization sorts: Equipment's");
          ram[SO+4]=1; frames(8); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Sort: Equip Level (descending), 2 of 5. Sort by equipment stats (descending).","customization sorts: Equipment's labels");
          ram[SO+4]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment, Sort: Stats (ascending), 5 of 5. Sort by equipment stats (descending).","customization sorts: Equipment's last row");
          { ram[SO+0x24]=6; ram[SO+4]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Equipment. This screen isn't read yet.","customization sorts: seven rows are not Equipment's sorts"); ram[SO+0x24]=4; }
          ram[EM]=2; ram[EC+4]=1; ram[B+0x2e04]=0x31; frames(8); }
        ram[EM]=0; ram[EC+4]=0; ram[C+4]=2;
        ram[AM]=0; ram[AC+4]=0; ram[B+0xb3c]=5; ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
    }
    // Abilities: the first list, the short list under a row (mode 0x40, cursor at P+0xF60), the
    // icons in its labels spaced from the words, and Remove All's box.
    { const uint32_t PA=0x09742dc0, AC=PA+0xf34, AM=PA+0xf28, SUB=PA+0xf60;
      put(P1,0,0x34,txt("Offensive Abilities")); put(P1,0,0x37,txt("Basic Abilities")); put(P1,0,0x3b,txt("Default")); put(P1,0,0x3c,txt("List"));
      put(P1,0,0x35,cat({0x1e,0x2f01},txt("Bravery Attacks"))); put(P1,0,0x36,cat({0x1e,0x3001},txt("HP Attacks")));
      put(P1,0,0x2e,txt("Disable all currently enabled abilities?"));
      put(P1,1,9,cat(cat(txt("Set abilities to "),{0x1e,0x2f01}),cat(txt(" and "),cat({0x1e,0x3001},txt("."))))); put(P1,1,10,txt("Attacks that take opponents' bravery."));
      put(P1,1,11,txt("Attacks that damage opponents' HP.")); put(P1,1,0x1f,txt("Disable all currently set abilities."));
      ram[B+0xc04]=PA; ram[AC]=8; ram[AC+4]=0; ram[AC+0x20]=0; ram[AC+0x24]=4; ram[AM]=0x1000; ram[SUB]=0x5c5d5a58;
      ram[B+0xb3c]=9; ram[B+0x2e04]=9; frames(8); CHECK(said.back()=="Abilities. Offensive Abilities. Set abilities to Circle and Square.","customization abilities: arrival");
      ram[AM]=0x40; ram[SUB]=8; ram[SUB+4]=0; ram[SUB+0x20]=0; ram[SUB+0x24]=1; ram[B+0x2e04]=10; a->on_frame();
      CHECK(said.back()=="Circle Bravery Attacks. Attacks that take opponents' bravery.","customization abilities: short list, icon spaced from the word");
      ram[SUB+4]=1; ram[B+0x2e04]=11; a->on_frame(); CHECK(said.back()=="Square HP Attacks. Attacks that damage opponents' HP.","customization abilities: short list move");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Offensive Abilities: Square HP Attacks, 2 of 2. Attacks that damage opponents' HP.","customization abilities: query in the short list");
      ram[SUB+0x24]=2; k=said.size(); frames(20); CHECK(said.back()=="Abilities. This screen isn't read yet.","customization abilities: short list with the wrong bound is not read");
      ram[SUB+0x24]=1; ram[AM]=0x40; ram[B+0x2e04]=11; frames(8); CHECK(said.back()=="Square HP Attacks. Attacks that damage opponents' HP.","customization abilities: short list again");
      ram[AM]=0x100; ram[B+0x2e04]=9; frames(8); CHECK(said.back()=="Offensive Abilities. Set abilities to Circle and Square.","customization abilities: folding the short list away reads the first list, the part not named again");
      ram[AM]=0x1000; k=said.size(); frames(8); CHECK(said.size()==k,"customization abilities: folded, no repeat");
      // Inside a part the labels file is another one: the part is still read.
      { uint32_t keep=ram[P2+0xa]; ram[P2+0xa]=2; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities: Offensive Abilities, 1 of 5. Set abilities to Circle and Square.","customization abilities: read with the part's own labels file"); ram[P2+0xa]=keep; }
      ram[AC+4]=3; ram[B+0x2e04]=0x1f; a->on_frame(); CHECK(said.back()=="Remove All. Disable all currently set abilities.","customization abilities: every row on");
      ram[AM]=0x800; ram[B+0x980]=0x08bf3f24; ram[B+0xbc4]=1; a->on_frame(); CHECK(said.back()=="Disable all currently enabled abilities? No.","customization abilities: Remove All's question");
      ram[AM]=0; ram[B+0x980]=0; ram[B+0xb3c]=5; ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
    // Abilities' slots and lists (addendum 77): X is the word at P+0xDB30; each slot row's drawn
    // name is X+0xC1C+12*row, each shown list row's X+0xC94+8*row; the seven lists of entries
    // from X+0x148A, 1200 bytes apart; the abilities' table and their name file.
    { const uint32_t PA=0x09742dc0, X=PA+0x10, AC=PA+0xf34, AM=PA+0xf28, SUB=PA+0xf60, SL=PA+0xf8c, LC=PA+0xfb8;
      const uint32_t NH=0x09b49108, NT=0x09b60000, AT=0x09a707b8, AI=0x09a707a8;
      auto putN=[&](int m,const char* t){ uint32_t& o=offs[NT]; if(!o) o=0x100; std::vector<uint32_t> u=txt(t);
        ram[NT+2+2*m]=o; uint32_t ad=NT+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
        for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
      ram[NH]=20; ram[NH+4]=NT; ram[NT]=20;
      putN(1,"Ground Evasion"); putN(3,"Blitz"); putN(5,"Razor Gale"); putN(6,"Crushing Blow"); putN(7,"Reverse Free Air Dash");
      { std::vector<uint32_t> u=cat(cat(txt("Cure "),{0x11,'P'}),cat(txt("(ground)"),{0x11,'d'})); uint32_t& o=offs[NT];
        ram[NT+2+2*4]=o; uint32_t ad=NT+2*o; ram[ad]=2*(uint32_t)(u.size()+1); for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; }
      // Records, sorted by number: +0 the number, +2 its name, +4 its description.
      const uint32_t rec[][3]={ {0x1f06,3,0}, {0x1f0d,4,0}, {0x1f1c,5,5}, {0x1f22,6,6}, {0x4019,1,7}, {0x4025,7,0} };
      ram[AT-0x10]=0; ram[0x089d7294]=AT; ram[0x089d7290]=AI; ram[AI+8]=6;
      for(uint32_t i=0;i<6;i++){ ram[AT+40*i]=rec[i][0]; ram[AT+40*i+2]=rec[i][1]; ram[AT+40*i+4]=rec[i][2]; }
      auto list=[&](int k,std::vector<std::pair<uint32_t,uint32_t>> e){ uint32_t l=X+0x148a+1200*(uint32_t)k;
        for(size_t i=0;i<e.size();i++){ ram[l+8*(uint32_t)i]=e[i].first; ram[l+8*(uint32_t)i+4]=e[i].second; } ram[l+8*(uint32_t)e.size()]=0x7fff; };
      list(0,{{0x1f06,20},{0x1f0d,20}}); list(1,{}); list(2,{{0x1f1c,30}}); list(3,{{0x1f22,30}}); list(4,{{0x4019,10},{0x4025,20}}); list(5,{}); list(6,{});
      for(uint32_t sl=0;sl<39;sl++) for(uint32_t j=0;j<64;j++) ram[X+128*sl+0x3eba+2*j]=0xff;
      ram[X+128*6+0x3eba]=0; ram[X+128*9+0x3eba]=0; ram[X+128*36+0x3eba]=0;   // Razor Gale, Crushing Blow, Ground Evasion
      ram[X+0x1210]=0; ram[X+0x1214]=0; ram[PA+0xdb30]=X;
      for(uint32_t r=0;r<8;r++){ ram[X+0xc1c+12*r]=0xffff; ram[X+0xc94+8*r]=0xffff; }
      ram[X+0xc1c+12*1]=5; ram[X+0xc1c+12*5]=6;
      put(P2,0,5,txt("[Long] Shockwave from sword.")); put(P2,0,6,txt("[Mid] Slashing charge."));
      put(P2,0,7,cat(cat(txt("On the ground, push "),{0x1e,0x2d01}),cat(txt(" + "),cat({0x1e,0x3101},txt(" to dodge.")))));
      put(P1,0,0x38,txt("Actions")); put(P1,0,0x39,txt("Support")); put(P1,0,0x3a,txt("Extra")); put(P1,0,0x40,txt("Disable")); put(P1,0,0xa8,txt("Commando")); put(P1,0,0xa9,txt("Ravager"));
      put(P1,1,0x13,cat(cat(txt("While on the ground, press "),{0x1e,0x3001}),cat(txt(" with "),cat({0x1e,0x1201},txt(" neutral.")))));
      put(P1,1,0x82,cat(cat(txt("While on the ground, press "),{0x1e,0x3001}),cat(txt(" + "),cat({0x1e,0x1201},txt(" towards foe.")))));
      put(P1,1,0x16,cat(cat(txt("While in midair, press "),{0x1e,0x3001}),cat(txt(" with "),cat({0x1e,0x1201},txt(" neutral.")))));
      put(P1,1,0x1d,txt("Select an ability to enable.")); put(P1,1,0x1e,txt("Select an ability to enable.")); put(P1,1,0x22,txt("View all known abilities.")); put(P1,1,0x1a,txt("Abilities triggered by button presses."));
      put(P1,1,0x1c,txt("Abilities triggered in certain circumstances."));
      ram[B+0xc14]=245; ram[B+0xc18]=330;
      ram[B+0xc04]=PA; ram[AC]=8; ram[AC+4]=0; ram[AC+0x20]=0; ram[AC+0x24]=4; ram[AM]=0x40; ram[SUB]=8; ram[SUB+4]=1; ram[SUB+0x20]=0; ram[SUB+0x24]=1;
      ram[SL]=0xc; ram[SL+4]=1; ram[SL+0xc]=7; ram[SL+0x20]=1; ram[SL+0x24]=7;
      ram[LC]=0xc; ram[LC+4]=0; ram[LC+0xc]=1; ram[LC+0x10]=0; ram[LC+0x20]=0; ram[LC+0x24]=1;
      ram[B+0xb3c]=9; ram[B+0x2e04]=11; frames(8); CHECK(said.back()=="Square HP Attacks. Attacks that damage opponents' HP.","customization slots: on the short list");
      ram[AM]=0x1042; ram[B+0x2e04]=0x13; k=said.size(); frames(4); CHECK(said.size()==k,"customization slots: arrival holds while the slots are drawn");
      a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Square HP Attacks slots, CP 245 of 330. Land abilities. Razor Gale, 30 CP. While on the ground, press Square with analog stick neutral. [Long] Shockwave from sword.","customization slots: arrival names the kind, the CP, the group, the ability, its CP, its button and description");
      ram[AM]=0x42; a->on_frame(); CHECK(said.size()==k+1,"customization slots: the first move's flag going is no change");
      ram[SL+4]=2; ram[B+0x2e04]=0x82; a->on_frame(); CHECK(said.back()=="Empty. While on the ground, press Square + analog stick towards foe.","customization slots: an empty slot");
      ram[SL+4]=5; ram[B+0x2e04]=0x16; a->on_frame(); CHECK(said.back()=="Air abilities. Crushing Blow, 30 CP. While in midair, press Square with analog stick neutral. [Mid] Slashing charge.","customization slots: a new group is named");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Square HP Attacks slots, Air abilities: Crushing Blow, 30 CP, slot 1 of 3. While in midair, press Square with analog stick neutral. [Mid] Slashing charge.","customization slots: query gives the group and the slot");
      ram[SL+4]=1; ram[B+0x2e04]=0x13; a->on_frame(); CHECK(said.back()=="Land abilities. Razor Gale, 30 CP. While on the ground, press Square with analog stick neutral. [Long] Shockwave from sword.","customization slots: back to Land");
      { ram[X+0xc1c+12*1]=9; k=said.size(); ram[SL+4]=2; ram[B+0x2e04]=0x82; a->on_frame(); ram[SL+4]=1; ram[B+0x2e04]=0x13; a->on_frame(); a->command(oga::Command::WhereAmI);
        CHECK(said.back()=="Customization, Abilities. This screen isn't read yet.","customization slots: a name in no list is not read"); ram[X+0xc1c+12*1]=5; }
      // Lightning's paradigms: Triangle shows the next one's slots, named after the slots settle.
      ram[X+0x1214]=1; k=said.size(); frames(4); CHECK(said.size()==k,"customization slots: a new paradigm waits for its slots");
      a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Ravager. Land abilities. Razor Gale, 30 CP. While on the ground, press Square with analog stick neutral. [Long] Shockwave from sword.","customization slots: the new paradigm is named");
      ram[X+0x1214]=0; frames(5); CHECK(said.back().rfind("Commando. ",0)==0,"customization slots: and the next");
      // Guards: the slot cursor's bounds.
      { uint32_t keep=ram[SL+0x24]; ram[SL+0x24]=6; frames(20); CHECK(said.back()=="Abilities. This screen isn't read yet.","customization slots: wrong bound is not read");
        ram[SL+0x24]=keep; frames(14); CHECK(said.back().rfind("Square HP Attacks slots, CP 245 of 330. Land abilities. Razor Gale",0)==0,"customization slots: read again"); }
      { uint32_t keep=ram[PA+0xdb30]; ram[PA+0xdb30]=PA+0x200; frames(20); CHECK(said.back()=="Abilities. This screen isn't read yet.","customization slots: X out of place is not read");
        ram[PA+0xdb30]=keep; frames(8); }
      // Cross on a slot: the list starts with Disable; the ability in that slot is marked.
      ram[AM]=0x46; ram[X+0xc94+8]=5; ram[B+0x2e04]=0x1d; frames(5); CHECK(said.back()=="Select an ability to enable. Disable","customization list: arrival with the help line and Disable");
      ram[LC+4]=1; k=said.size(); frames(6); CHECK(said.size()==k,"customization list: the help line stays, the move waits");
      a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Razor Gale, 30 CP, in this slot. [Long] Shockwave from sword.","customization list: the slot's ability");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Square HP Attacks: Razor Gale, 30 CP, in this slot, 2 of 2. [Long] Shockwave from sword.","customization list: query gives the place");
      // Basic Abilities' lists: enabled entries are marked; an empty list says so.
      ram[AC+4]=1; ram[SUB+4]=0; ram[SUB+0x24]=2; ram[AM]=0x44; ram[LC+4]=0; ram[X+0xc94]=1; ram[X+0xc94+8]=7; ram[B+0x2e04]=0x1e;
      frames(5); CHECK(said.back()=="Select an ability to enable. Ground Evasion, 10 CP, enabled. On the ground, push R + Cross to dodge.","customization list: Actions, an enabled ability, buttons named");
      ram[LC+4]=1; frames(7); CHECK(said.back()=="Reverse Free Air Dash, 20 CP","customization list: not enabled, no description");
      ram[SUB+4]=2; ram[B+0x2e04]=0x1c; frames(5); CHECK(said.back()=="Extra. No abilities to enable.","customization list: an empty list");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Extra. No abilities to enable.","customization list: query on an empty list");
      // List: every ability known, scrolled; the cursor's +0x10 is the first row shown.
      ram[AC+4]=4; ram[AM]=0x04; ram[LC+0xc]=9; ram[LC+0x24]=9; ram[LC+4]=9; ram[LC+0x10]=2; ram[X+0xc94+8*7]=6; ram[X+0xc94+8*6]=4; ram[B+0x2e04]=0x22;
      frames(5); CHECK(said.back()=="View all known abilities. Crushing Blow, 30 CP, equipped. [Mid] Slashing charge.","customization list: List, scrolled, an equipped attack");
      ram[LC+4]=8; frames(7); CHECK(said.back()=="Cure (ground), 20 CP","customization list: a style switch is skipped, an attack in no slot");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, List: Cure (ground), 20 CP, 9 of 10","customization list: query in the List");
      ram[LC+0x10]=0; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities. This screen isn't read yet.","customization list: a row not shown is not read");
      // List's sorts: mode 0x204, the cursor at P+0x11F0, the sort in use at P+0x121C.
      { const uint32_t SO=PA+0x11f0, NW=PA+0x121c;
        put(P1,0,0x1f,txt("AP (descending)")); put(P1,0,0x20,txt("AP (ascending)")); put(P1,0,0x21,txt("Equipped")); put(P1,1,0x4a,txt("Sort the enabled abilities at the top."));
        ram[SO]=8; ram[SO+4]=3; ram[SO+0x20]=0; ram[SO+0x24]=3; ram[NW]=2; ram[AM]=0x204; ram[B+0x2e04]=0x4a; frames(8);
        CHECK(said.back()=="Sort. Equipped. Sort the enabled abilities at the top.","customization sorts: Abilities' List");
        ram[SO+4]=2; frames(8); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Sort: AP (ascending), current, 3 of 4. Sort the enabled abilities at the top.","customization sorts: Abilities' labels and the sort in use");
        ram[SO+4]=1; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Sort: AP (descending), 2 of 4. Sort the enabled abilities at the top.","customization sorts: Abilities' second row");
        { ram[SO+0x24]=4; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities. This screen isn't read yet.","customization sorts: five rows are not Abilities' sorts"); ram[SO+0x24]=3; }
        { ram[AC+4]=3; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities. This screen isn't read yet.","customization sorts: only from List"); ram[AC+4]=4; }
        { ram[NW]=0x04000000; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Abilities, Sort: AP (descending), 2 of 4. Sort the enabled abilities at the top.","customization sorts: Abilities' sort in use out of range"); ram[NW]=2; }
        ram[AM]=0x04; frames(8); }
      ram[AM]=0; ram[B+0xb3c]=5; ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
    ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame();
    // Assist's screen (addendum 119): the row at P+0x5C4, the assist's fighter number at P+0x5B4
    // (as block+0x2BFC), the attacks' 0x18-byte entries from P+0x678 (rows 3 and 4 are entries 4
    // and 5), the name from the world map's message file found on the loaded files' list.
    { const uint32_t PS=0x097f5500, RW=PS+0x5c4, WH=PS+0x5b4, EN=PS+0x678, WP=0x0972c7b0, WS=0x099fb5c0, ST=0x09b48c60, FM=0x089cc020+4*27;
      const uint32_t NT=0x09b60000;
      auto putN=[&](int m,const char* t){ uint32_t& o=offs[NT]; if(!o) o=0x100; std::vector<uint32_t> u=txt(t);
        ram[NT+2+2*m]=o; uint32_t ad=NT+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
        for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
      putN(12,"Machine Gun"); putN(13,"Shotgun"); putN(14,"Satellite Laser"); putN(15,"Ragnarok Blade"); putN(16,"Decoy");
      put(P2,0,150,txt("[Mid] Fire machine gun.")); put(P2,0,151,txt("[Close] Fire shotgun.")); put(P2,0,152,txt("[Long] Fire laser from orbiting\nsatellite."));
      put(P2,0,153,txt("[Mid] Chop with energy blade.")); put(P2,0,154,txt("A decoy."));
      put(P1,1,0x62,txt("Select an assist character to summon in battle.")); put(P1,1,0x6a,txt("Displays assist character information."));
      ram[WP]=0x7373656d; ram[WP+4]=0x6b617020; ram[WP+0xa]=14; for(uint32_t t=0;t<14;t++){ ram[WP+0x10+8*t]=0x100+0x2000*t; ram[WP+0x100+0x2000*t]=t==2?63:10; }
      put(WP,2,47,txt("Laguna")); put(WP,2,46,txt("Kain"));
      ram[WS]=WP; ram[ST]=3; ram[ST+8]=H1; ram[ST+0x10]=H2; ram[ST+0x18]=WS; ram[FM]=47;
      const uint32_t ent[][2]={ {12,150}, {13,151}, {16,154}, {16,154}, {14,152}, {15,153} };
      for(uint32_t i=0;i<6;i++){ ram[EN+0x18*i]=ent[i][0]; ram[EN+0x18*i+0x14]=ent[i][1]; }
      ram[PS+0x850]=PS+4; ram[RW]=0; ram[WH]=27; ram[B+0x2bfc]=27; ram[B+0xc04]=PS;
      ram[C+4]=4; ram[B+0x2e04]=0x62; frames(8); CHECK(said.back()=="Assist, unavailable. Select an assist character to summon in battle.","customization assist: the top list's row");
      ram[B+0xb3c]=9; ram[B+0x2e04]=0xffff; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1 && said.back()=="Assist. Laguna. Displays assist character information.","customization assist: arrival names the part, the assist and the help line");
      frames(3); CHECK(said.size()==k+1,"customization assist: no repeat");
      ram[RW]=1; a->on_frame(); CHECK(said.size()==k+2 && said.back()=="BRV attack: Machine Gun. [Mid] Fire machine gun.","customization assist: a move reads the attack at once, with its box");
      ram[RW]=2; a->on_frame(); CHECK(said.back()=="BRV attack: Shotgun. [Close] Fire shotgun.","customization assist: the second Bravery attack");
      ram[RW]=3; a->on_frame(); CHECK(said.back()=="HP attack: Satellite Laser. [Long] Fire laser from orbiting satellite.","customization assist: row 3 is the fifth entry");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist, HP attack: Satellite Laser, 4 of 5. [Long] Fire laser from orbiting satellite. Displays assist character information.","customization assist: query on an attack");
      ram[RW]=4; a->on_frame(); CHECK(said.back()=="HP attack: Ragnarok Blade. [Mid] Chop with energy blade.","customization assist: row 4 is the sixth entry");
      ram[RW]=0; a->on_frame(); CHECK(said.back()=="Laguna","customization assist: the wrap to the assist's row");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist: Laguna, 1 of 5. Displays assist character information.","customization assist: query on the assist");
      k=said.size(); frames(3); CHECK(said.size()==k,"customization assist: no repeat after the query");
      ram[FM]=46; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist: Kain, 1 of 5. Displays assist character information.","customization assist: the name follows the fighter map"); ram[FM]=47;
      // An attack with no box line is read by name; one with no name is not read.
      ram[RW]=2; ram[EN+0x18+0x14]=199; a->on_frame(); CHECK(said.back()=="BRV attack: Shotgun","customization assist: no box line, the name alone"); ram[EN+0x18+0x14]=151;
      ram[EN+0x18]=0xffffffffu; ram[RW]=1; a->on_frame(); k=said.size(); ram[RW]=2; a->on_frame(); CHECK(said.size()==k,"customization assist: an empty entry is silent");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist. This screen isn't read yet.","customization assist: query on an empty entry"); ram[EN+0x18]=13;
      ram[RW]=0; a->on_frame();
      // The name's guards: with no world file the assist's row isn't read.
      struct NG { uint32_t at, bad; const char* name; };
      const NG ng[]={ {ST,0,"customization assist: no loaded files"}, {ST,9,"customization assist: too many loaded files"}, {ST+0x18,0,"customization assist: no world handle"},
        {WP+0xa,13,"customization assist: a file of 13 tables"}, {WP+0x100+0x2000*2,62,"customization assist: names of 62 lines"}, {WS,0x0972c7b2,"customization assist: misaligned file"} };
      for(const NG& g: ng){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist. This screen isn't read yet.",g.name);
        ram[g.at]=keep; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist: Laguna, 1 of 5. Displays assist character information.",g.name); }
      // The screen's guards: another screen is not Assist's.
      const NG sg[]={ {PS+0x850,PS,"customization assist: work area not P+4"}, {RW,5,"customization assist: row past the five"}, {WH,26,"customization assist: fighter not the block's"},
        {B+0x2bfc,26,"customization assist: block's fighter not the screen's"}, {B+0xc04,PS+0x100,"customization assist: another part object"} };
      for(const NG& g: sg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; frames(20); CHECK(said.back()=="Assist. This screen isn't read yet.",g.name);
        ram[g.at]=keep; a->on_frame(); CHECK(said.back()=="Laguna. Displays assist character information.",g.name); }
      { ram[WH]=0; ram[B+0x2bfc]=0; frames(20); CHECK(said.back()=="Assist. This screen isn't read yet.","customization assist: fighter 0 is no assist");
        ram[WH]=35; ram[B+0x2bfc]=35; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Assist. This screen isn't read yet.","customization assist: fighter past the map");
        ram[WH]=27; ram[B+0x2bfc]=27; a->on_frame(); }
      ram[B+0xb3c]=5; ram[B+0x2e04]=0x62; a->on_frame(); CHECK(said.back()=="Customization. Assist, unavailable. Select an assist character to summon in battle.","customization assist: back on the list");
      for(uint32_t x: {WS,ST,ST+8,ST+0x10,ST+0x18,FM,B+0x2bfc}) ram.erase(x);
      for(auto it=ram.begin(); it!=ram.end();){ if((it->first>=PS && it->first<PS+0x1000) || (it->first>=WP && it->first<WP+0x20000)) it=ram.erase(it); else ++it; }
      ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
    // Adjust Level (addendum 78): block state 7 with the row at block+0xB48; the overlay's task
    // (the word at 0x089D66BC), its arena and work area, the screen object and its data.
    { const uint32_t LT=0x089d66bc, T=0x09ae6450, W=0x096fb4c0, O=0x0970d300, D=0x0970d380;
      put(P1,0,0xb0,txt("Change level settings.")); put(P1,0,0xb1,txt("Change Lv")); put(P1,0,0xb2,txt("Optimize equipment after level adjustment?"));
      put(P1,0,0xad,cat({0x1e,0x3001},txt("Default Level"))); put(P1,1,108,txt("Change a character's level."));
      ram[LT]=T; ram[T+0x138]=A; ram[T+0x13c]=W; ram[W+0x920]=W; ram[W+0x91c]=O; ram[O]=D;
      ram[D+0x1a8]=100; ram[D+0x1cc]=9; ram[D+0x1d0]=0; ram[D+0x1d4]=1; ram[D+0x1d8]=1; ram[D+0x1bc]=1;
      ram[C+4]=5; ram[B+0xb48]=5; ram[B+0xb3c]=7; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1 && said.back()=="Adjust Level. Change Lv 1, current and default level. Change level settings. Square Default Level.","adjust level: arrival reads the level, the help line and Square");
      a->on_frame(); CHECK(said.size()==k+1,"adjust level: no repeat");
      ram[D+0x1d0]=1; a->on_frame(); CHECK(said.back()=="2","adjust level: Right reads the new level");
      ram[D+0x1d0]=2; a->on_frame(); CHECK(said.back()=="3","adjust level: and the next");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Adjust Level: Change Lv 3, of 1 to 10. Current level 1, default level 1.","adjust level: query gives the range, current and default");
      ram[D+0x1d0]=0; a->on_frame(); CHECK(said.back()=="1, current and default level","adjust level: back on the current level, marked");
      ram[D+0x1d8]=3; ram[D+0x1d0]=2; a->on_frame(); CHECK(said.back()=="3, current level","adjust level: current level marked alone");
      ram[D+0x1d0]=0; a->on_frame(); CHECK(said.back()=="1, default level","adjust level: default level marked alone");
      ram[D+0x1d0]=1; a->on_frame(); ram[D+0x1a8]=200; a->on_frame(); CHECK(said.back()=="Optimize equipment after level adjustment? No.","adjust level box: question opens on No");
      ram[D+0x1bc]=0; a->on_frame(); CHECK(said.back()=="Yes","adjust level box: Left reads Yes");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Adjust Level. Optimize equipment after level adjustment? Yes.","adjust level box: query repeats the question");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"adjust level box: no repeat");
      ram[D+0x1bc]=1; ram[D+0x1a8]=100; a->on_frame(); CHECK(said.back()=="Change Lv 2","adjust level: back from the box reads the level without the screen");
      struct LG { uint32_t at, bad; const char* name; };
      const LG lg[]={ {LT,0,"adjust level: no task, not read"}, {T+0x138,A+4,"adjust level: task's arena not the block's, not read"}, {W+0x920,0,"adjust level: work area not marked, not read"},
        {W+0x91c,0x0970d302,"adjust level: object misaligned, not read"}, {D+0x1a8,300,"adjust level: leaving, not read"}, {D+0x1d0,10,"adjust level: level past the range, not read"},
        {D+0x1d4,0,"adjust level: no default level, not read"}, {D+0x1d8,101,"adjust level: current level out of range, not read"}, {B+0xb48,6,"adjust level: another row, not read"} };
      for(const LG& g: lg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
        a->command(oga::Command::WhereAmI); CHECK(quiet && said.back().find("This screen isn't read yet.")!=std::string::npos && said.back().find("Change Lv")==std::string::npos,g.name);
        ram[g.at]=keep; a->on_frame(); }
      { ram[D+0x1a8]=200; ram[D+0x1bc]=2; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Customization, Adjust Level. This screen isn't read yet.","adjust level box: cursor out of range, not read");
        ram[D+0x1bc]=1; a->on_frame(); CHECK(said.back()=="Optimize equipment after level adjustment? No.","adjust level box: read again as an arrival"); ram[D+0x1a8]=100; a->on_frame(); }
      ram[B+0xb48]=6; a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop. This screen isn't read yet.","adjust level: the Shop's screen is named, not read");
      ram[B+0xb48]=5; ram[B+0xb3c]=5; ram[B+0x2e04]=108; a->on_frame(); CHECK(said.back()=="Customization. Adjust Level. Change a character's level.","adjust level: Circle back to the list reads the row as an arrival");
      ram[D+0x1d0]=0; ram[D+0x1d8]=1; ram[B+0xb3c]=7; a->on_frame(); CHECK(said.back()=="Adjust Level. Change Lv 1, current and default level. Change level settings. Square Default Level.","adjust level: opening it again reads it as an arrival");
      ram[B+0xb3c]=5; a->on_frame();
      for(uint32_t x: {LT,T+0x138,T+0x13c,W+0x920,W+0x91c,O}) ram.erase(x);
      for(auto it=ram.begin(); it!=ram.end();){ if(it->first>=D && it->first<D+0x200) it=ram.erase(it); else ++it; } }
    ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame();
    // The Shop (addendum 145): block state 7 on row 6, the shop's object at block+0x2C50, its
    // work area through S+0xC4, the rows shown and the category's stock, the boxes.
    { const uint32_t S=0x09700000, W=0x09710000, GD=0x09720000, GCN=0x09721000, GN=0x09722000, ID=0x09724000, ICN=0x09725000, IN=0x09726000, GA=0x08bbfa00, GB=0x08bbfa28, AT=0x09b48c88;
      auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
      auto names=[&](uint32_t h,uint32_t tb,std::vector<const char*> nm){ ram[h]=(uint32_t)nm.size(); ram[h+4]=tb; ram[tb]=(uint32_t)nm.size(); uint32_t o=0x20;
        for(uint32_t i=0;i<nm.size();i++){ ram[tb+2+2*i]=o; uint32_t ad=tb+2*o, len=(uint32_t)strlen(nm[i]); ram[ad]=2*(len+1);
          for(uint32_t c=0;c<len;c++) ram[ad+2+2*c]=(uint8_t)nm[i][c]; ram[ad+2+2*len]=0; o+=len+2; } };
      names(0x09b4e828,GN,{"Broadsword","Knife"}); ram[0x089d740c]=GD; ram[0x089d7408]=GCN; ram[GCN+8]=2;
      ram[GD]=0; ram[GD+2]=0; ram[GD+0xd]=0; ram[GD+0xe]=1; ram[GD+0x3c]=4;
      ram[GD+0x68]=7; ram[GD+0x6a]=1; ram[GD+0x68+0xd]=1; ram[GD+0x68+0xe]=1; ram[GD+0x68+0x3c]=2; ram[GD+0x68+0x3e]=2; ram[GD+0x68+0x40]=85; ram[GD+0x68+0x42]=0xffec;
      names(0x09b49118,IN,{"Power Ring","Flash's Desire"}); ram[0x089d72bc]=ID; ram[0x089d72b8]=ICN; ram[ICN+8]=2;
      ram[ID]=0; ram[ID+2]=0; ram[ID+0x2c]=0x146; ram[ID+0x2e]=3; ram[ID+0x2f]=1; ram[ID+0x30]=0xffff; ram[ID+0x38]=1; ram[ID+0x44]=0x146; ram[ID+0x46]=1;
      const uint32_t T2=P1+0x100+0x2000*2; std::map<uint32_t,uint32_t> keep2; for(int m: {0,1,9,10,16}) keep2[T2+2+2*m]=ram[T2+2+2*m];   // table 2 holds the introduction too
      for(uint32_t i=0;i<0x200;i++) ram.erase(AT+i);
      ram[P1+0xa]=5; ram[P1+0x10+8*4]=0x100+0x2000*4; ram[P1+0x100+0x2000*4]=200;
      put(P1,2,0,txt("Buy")); put(P1,2,1,txt("Sell")); put(P1,2,9,txt("Will you equip this now?")); put(P1,2,10,txt("Gear equipped.")); put(P1,2,16,txt("Accept this trade?"));
      put(P1,1,150,txt("Purchase items.")); put(P1,1,151,txt("Sell items.")); put(P1,1,152,txt("Select an item to purchase."));
      put(P1,1,153,txt("How many would you like?")); put(P1,1,154,txt("How many would you like to sell?"));
      put(P1,0,0x57,txt("Equip Level")); put(P1,0,0x63,txt("Sword")); put(P1,0,0x64,txt("Dagger"));
      auto rec=[&](int c,uint32_t i,uint32_t id,uint32_t fl,uint32_t price,uint32_t held){ uint32_t r=W+0x3264+0x3e80*(uint32_t)c+0x14*i; ram[r]=id; ram[r+3]=fl; ram[r+4]=price; ram[r+0xc]=held; };
      auto end=[&](int c,uint32_t i){ ram[W+0x3264+0x3e80*(uint32_t)c+0x14*i]=0x7fff; };
      auto shown=[&](std::vector<uint32_t> ids){ for(uint32_t i=0;i<ids.size();i++) ram[W+0xe72+0x12*i]=ids[i]; ram[W+0xe72+0x12*(uint32_t)ids.size()]=0xffff; };
      rec(0,0,0,0,500,1); rec(0,1,7,4,1140,0); end(0,2); rec(4,0,0,8,100,0); end(4,1); end(5,0); shown({0,7});
      ram[S+0xc4]=W+4; ram[S+0xc8]=W+0x404; ram[S+0xcc]=W+0x884;
      ram[S+0x3fc]=8; ram[S+0x400]=0; ram[S+0x408]=1; ram[S+0x454]=12; ram[S+0x458]=0; ram[S+0x460]=1; ram[S+0x464]=0; ram[S+0xb8]=0; ram[S+0x42c]=0;
      ram[GA]=1050; ram[GB]=1050; ram[S+0x3dc]=0;
      ram[B+0x2c50]=S; ram[C+4]=6; ram[B+0xb48]=6; ram[B+0xb3c]=7; ram[B+0x2e04]=150; k=said.size(); run(5);
      CHECK(said.size()==k,"shop: a new screen waits before it is said");
      run(2); CHECK(said.size()==k+1 && said.back()=="Shop. Buy. Purchase items.","shop: arrival on the menu");
      run(10); CHECK(said.size()==k+1,"shop: said once");
      ram[S+0x400]=1; ram[B+0x2e04]=151; run(7); CHECK(said.back()=="Sell. Sell items.","shop: the menu's cursor moves");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop: Sell, 2 of 2. Sell items. 1050 gil.","shop: Where Am I on the menu");
      ram[S+0x400]=0; ram[B+0x2e04]=150; run(7); CHECK(said.back()=="Buy. Purchase items.","shop: back to Buy");
      ram[S+0x3dc]=2; ram[B+0x2e04]=152; run(7);
      CHECK(said.back()=="Buy, Weapons. Broadsword, 500 gil, held 1. Sword, Equip Level 1. ATK +4","shop: Buy opens on the category and the row");
      k=said.size(); ram[S+0x458]=1; run(3); ram[S+0x3dc]=3; run(2); ram[S+0x3dc]=2; run(3); CHECK(said.size()==k,"shop: a state that passes is not said");
      run(4); CHECK(said.size()==k+1 && said.back()=="Knife, 1140 gil, held 0, not enough gil. Dagger, Equip Level 1. HP +85, BRV -20, ATK +2, DEF +2","shop: a row, its stats in the box's order");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop, Buy, Weapons: Knife, 1140 gil, held 0, not enough gil, 2 of 2. Dagger, Equip Level 1. HP +85, BRV -20, ATK +2, DEF +2. 1050 gil. L and R change categories.","shop: Where Am I on the list");
      ram[GA]=2000; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Knife, 1140 gil, held 0, unavailable, 2 of 2.")!=std::string::npos,"shop: refused with gil enough, unavailable");
      ram[GA]=100000000; a->command(oga::Command::WhereAmI); CHECK(said.back().find("held 0, unavailable, 2 of 2.")!=std::string::npos && said.back().find(" gil. L and R")==std::string::npos,"shop: gil out of range, not said");
      ram[GA]=1050; ram[GB]=0; a->command(oga::Command::WhereAmI); CHECK(said.back().find("1050 gil. L and R")!=std::string::npos,"shop: the first copy of gil, as the shop updates it");
      ram[S+0x458]=0; run(7);
      // Buying: the quantity box, the equip question, the note, then the row again.
      const uint32_t Q=S-0x5c; ram[Q]=0; ram[Q+4]=1; ram[Q+8]=2; ram[Q+0xc]=500;
      ram[S+0x3dc]=390; ram[B+0x2e04]=153; run(7); CHECK(said.back()=="Broadsword. How many would you like? 1. Total 500 gil, 550 gil left.","shop: the quantity box");
      ram[Q+4]=2; run(7); CHECK(said.back()=="2. Total 1000 gil, 50 gil left.","shop: a new quantity");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Broadsword. How many would you like? 2. Total 1000 gil, 50 gil left.","shop: Where Am I on the quantity");
      const uint32_t BX=B+0xbc0; ram[BX]=9; ram[BX+4]=0; ram[BX+0xc]=1; ram[GA]=50;
      ram[S+0x3dc]=166; run(7); CHECK(said.back()=="Will you equip this now? Yes.","shop: the equip question");
      ram[BX+4]=1; run(7); CHECK(said.back()=="No","shop: its choice moves");
      ram[BX+4]=0; run(7); CHECK(said.back()=="Yes","shop: back to Yes");
      ram[S+0x3dc]=198; run(7); CHECK(said.back()=="Gear equipped. Cross to close.","shop: the note");
      ram[S+0x3dc]=2; rec(0,0,0,4,500,0x103); run(7); CHECK(said.back()=="Broadsword, 500 gil, held 3, not enough gil. 50 gil.","shop: back on the list, the row and the gil");
      // Selling.
      ram[S+0x3dc]=0; ram[S+0x400]=1; ram[B+0x2e04]=151; run(7); CHECK(said.back()=="Sell. Sell items.","shop: back on the menu, its row");
      rec(0,0,0,4,250,3); ram[S+0x3dc]=2; run(7); CHECK(said.back()=="Sell, Weapons. Broadsword, 250 gil, held 3. Sword, Equip Level 1. ATK +4","shop: Sell's list, no refusal");
      ram[Q+4]=1; ram[Q+8]=3; ram[Q+0xc]=250; ram[S+0x3dc]=390; ram[B+0x2e04]=154; run(7);
      CHECK(said.back()=="Broadsword. How many would you like to sell? 1. Total 250 gil, 300 gil after.","shop: selling counts the gil up");
      ram[S+0x3dc]=2; run(7); CHECK(said.back()=="Broadsword, 250 gil, held 3. 50 gil.","shop: back from selling");
      rec(0,0,0,0xc,250,3); a->command(oga::Command::WhereAmI); CHECK(said.back().find("Broadsword, 250 gil, held 3, 1 of 2.")!=std::string::npos,"shop: Sell has no trades and no refusals");
      // A trade. (An accessory's box text lives in the shared buffer; a gear row now reads it too.)
      { std::vector<uint32_t> u=cat(cat(cat(cat({0x10,0x41,0x42},txt("Basic Accessory")),{0x1b,'\n',0x3000,0x10,0x43,0x44}),txt("Damage")),cat({0x1b},txt("+3%")));
        for(uint32_t i=0;i<u.size();i++) ram[AT+2*i]=u[i]; ram[AT+2*(uint32_t)u.size()]=0; }
      ram[S+0x400]=0; ram[S+0xb8]=4; ram[S+0x42c]=4; ram[S+0x460]=0; shown({0}); ram[GA]=1050; run(7);
      CHECK(said.back()=="Accessories. Power Ring, trade 3 Flash's Desire and 100 gil, held 0. Basic Accessory. Damage +3%","shop: a new category, a trade's row");
      const uint32_t TB=S+0x4c8; ram[TB]=9; ram[TB+4]=1; ram[TB+0xc]=1;
      ram[S+0x3dc]=1410; run(7); CHECK(said.back()=="Accept this trade? Power Ring for 3 Flash's Desire and 100 gil. No.","shop: the trade's question");
      ram[TB+4]=0; run(7); CHECK(said.back()=="Yes","shop: the trade's choice");
      rec(4,0,0,0xc,100,1); ram[GA]=950; ram[S+0x3dc]=2; run(7); CHECK(said.back()=="Power Ring, trade 3 Flash's Desire and 100 gil, held 1, not enough to trade. 950 gil.","shop: traded, not enough for another");
      ram[ID+0x2c]=0xffff; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Power Ring, trade 100 gil, held 1")!=std::string::npos,"shop: a material with no name is left out");
      ram[ID+0x2c]=0x146; ram[ID+0x38]=0; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Power Ring, trade 100 gil, held 1")!=std::string::npos,"shop: no materials, the gil alone");
      ram[ID+0x38]=1;
      // An empty category; and one whose items have no names.
      ram[S+0xb8]=5; ram[S+0x42c]=5; shown({}); run(7); CHECK(said.back()=="Other. No items.","shop: an empty category");
      put(P1,3,0,txt("Extra Slot")); put(P1,3,1,txt("Level Up")); put(P1,4,0,txt("Adds 1 accessory slot")); put(P1,4,1,txt("Adds 1 level"));
      k=said.size(); shown({0}); rec(5,0,1,0,10,1); end(5,1); ram[S+0x460]=0; run(10);
      CHECK(said.size()==k+1 && said.back().find("Extra Slot")!=std::string::npos && said.back().find("sold out")!=std::string::npos,"shop: Other's row with no record is sold out");
      a->command(oga::Command::WhereAmI); CHECK(said.back().find("Other: Extra Slot, sold out, 1 of 1. Adds 1 accessory slot")!=std::string::npos,"shop: Other's name and description from the shop pak");
      shown({1}); rec(5,0,1,0,100,1); k=said.size(); run(10); CHECK(said.size()==k+1 && said.back().find("Level Up")!=std::string::npos && said.back().find("Adds 1 level")!=std::string::npos,"shop: Other's row with a record");
      end(5,0); shown({0,7}); ram[S+0xb8]=0; ram[S+0x42c]=0; ram[S+0x460]=1; ram[S+0x458]=1; rec(0,0,0,0,500,1); run(10);
      a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Customization, Shop, Buy, Weapons: Knife, 1140 gil",0)==0,"shop: back on Weapons");
      k=said.size(); shown({0}); rec(5,0,0,0,10,1); end(5,1); ram[S+0xb8]=5; ram[S+0x42c]=5; ram[S+0x458]=0; ram[S+0x460]=0; run(10); CHECK(said.size()==k+1 && said.back().find("Extra Slot")!=std::string::npos,"shop: Other again");
      end(5,0); shown({0,7}); ram[S+0xb8]=0; ram[S+0x42c]=0; ram[S+0x460]=1; ram[S+0x458]=1; run(10);
      CHECK(said.back().find("Knife")!=std::string::npos,"shop: back from Other, the row as a move");
      k=said.size(); ram[P1+0xa]=2; ram[S+0x3dc]=198; run(10); CHECK(said.size()==k,"shop: a note whose words are missing, silent");
      ram.erase(AT); ram[P1+0xa]=4; ram[S+0x3dc]=2; run(10); CHECK(said.size()==k+1 && said.back()=="Knife, 1140 gil, held 0, not enough gil. Dagger, Equip Level 1. HP +85, BRV -20, ATK +2, DEF +2","shop: back from a box not said, the row as a move");
      // Every check fails closed: silent, and Where Am I names the screen without reading it.
      auto bad=[&](const char* what,uint32_t ad,uint32_t v){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size(); run(10); bool quiet=said.size()==k2;
        a->command(oga::Command::WhereAmI); CHECK(quiet && said.back()=="Customization, Shop. This screen isn't read yet.",what);
        ram[ad]=old; run(10); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Customization, Shop, Buy, Weapons: Knife, 1140 gil",0)==0,"shop: back after a failed check"); };
      bad("shop: no shop object",B+0x2c50,0); bad("shop: shop object misaligned",B+0x2c50,S+2); bad("shop: menu of another tag",S+0x3fc,9); bad("shop: menu of three rows",S+0x408,2);
      bad("shop: menu cursor past its rows",S+0x400,2); bad("shop: a state not known",S+0x3dc,4); bad("shop: work area not linked",S+0xc8,W); bad("shop: work area's other link",S+0xcc,W+0x880);
      bad("shop: work area outside RAM",S+0xc4,0x0a000004); bad("shop: category past the six",S+0xb8,6); bad("shop: the category's copy differs",S+0x42c,1);
      bad("shop: list of another tag",S+0x454,11); bad("shop: cursor past the last row",S+0x458,2); bad("shop: first row shown after the cursor",S+0x464,2);
      bad("shop: cursor past the rows shown",S+0x464,0xfffffff0u); bad("shop: too many rows",S+0x460,800); bad("shop: a shown row not in stock",W+0xe72+0x12,9);
      bad("shop: a price out of range",W+0x3264+0x14+4,1000000); bad("shop: a shown row's id missing from the stock",W+0x3264+0x14,8);
      { size_t k2=said.size(); ram[B+0xb48]=5; run(10); a->command(oga::Command::WhereAmI); CHECK(said.size()==k2+1 && said.back().find("Shop")==std::string::npos,"shop: another row, not the shop"); ram[B+0xb48]=6; run(10); }
      auto badSet=[&](const char* what,std::vector<std::pair<uint32_t,uint32_t>> set,uint32_t from,uint32_t to,uint32_t len){
        std::vector<std::pair<uint32_t,uint32_t>> copy; for(auto& e: ram) if(len && e.first>=from && e.first<from+len) copy.push_back({e.first-from+to,e.second});
        for(auto& c: copy) ram[c.first]=c.second;
        std::vector<std::pair<uint32_t,uint32_t>> old; for(auto& e: set){ old.push_back({e.first,ram.count(e.first)?ram[e.first]:0u}); ram[e.first]=e.second; }
        size_t k2=said.size(); run(10); bool quiet=said.size()==k2; a->command(oga::Command::WhereAmI); CHECK(quiet && said.back()=="Customization, Shop. This screen isn't read yet.",what);
        for(auto it=old.rbegin(); it!=old.rend(); ++it) ram[it->first]=it->second; for(auto& c: copy) ram.erase(c.first);
        run(10); a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("Customization, Shop, Buy, Weapons: Knife, 1140 gil",0)==0,"shop: back after a failed check"); };
      badSet("shop: shop object misaligned, its words in place",{{B+0x2c50,S+0x10002}},S-0x100,S+0x10002-0x100,0x1100);
      badSet("shop: work area outside RAM, linked",{{S+0xc4,0x0a000004},{S+0xc8,0x0a000404},{S+0xcc,0x0a000884}},0,0,0);
      badSet("shop: a seventh category",{{S+0xb8,6},{S+0x42c,6},{W+0x3264+0x3e80*6,7},{W+0x3264+0x3e80*6+4,10},{W+0x3264+0x3e80*6+0x14,0x7fff}},0,0,0);
      badSet("shop: the cursor past the rows shown",{{S+0x460,10},{S+0x458,9}},0,0,0);
bad("shop: another block state",B+0xb3c,9);
      { ram[S+0x458]=0; run(10); ram[Q+4]=1; ram[Q+8]=2; ram[Q+0xc]=500; ram[S+0x3dc]=390; run(10);
        auto badq=[&](const char* what,uint32_t ad,uint32_t v){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size(); run(10); bool quiet=said.size()==k2;
          a->command(oga::Command::WhereAmI); CHECK(quiet && said.back()=="Customization, Shop. This screen isn't read yet.",what); ram[ad]=old; run(10); };
        badq("shop: quantity box of another item",Q,7); badq("shop: no quantity",Q+4,0); badq("shop: quantity past the most",Q+4,3); badq("shop: too many to buy",Q+8,1000);
        badq("shop: quantity box's price differs",Q+0xc,499);
        ram[S+0x3dc]=166; run(10); badq("shop: equip box of another tag",BX,8); badq("shop: equip box of three",BX+0xc,2);
        ram[S+0x3dc]=1410; run(10); badq("shop: trade box of another tag",TB,8); badq("shop: trade box past No",TB+4,2); badq("shop: trade box of three",TB+0xc,2);
        ram[S+0x3dc]=2; shown({}); ram[S+0x458]=0; ram[S+0x460]=1; run(10); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop. This screen isn't read yet.","shop: no row with more rows listed");
        ram[S+0x460]=0; ram[S+0x3dc]=390; run(10); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop. This screen isn't read yet.","shop: a box on an empty category");
        ram[S+0x3dc]=198; run(10); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization, Shop. This screen isn't read yet.","shop: a note on an empty category"); }
      // Leaving: the block's state goes back to the list; coming back is an arrival again.
      ram[S+0x3dc]=0; ram[S+0x400]=0; ram[B+0x2e04]=150; run(10); ram[B+0xb3c]=5; ram[C+4]=6; a->on_frame();
      ram[B+0xb3c]=7; ram[B+0xb48]=6; k=said.size(); run(10); CHECK(said.size()==k+1 && said.back()=="Shop. Buy. Purchase items.","shop: coming back is an arrival");
      ram[B+0xb3c]=5; a->on_frame();
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=S-0x100&&ad<S+0x1000)||(ad>=W&&ad<W+0x20000)||(ad>=GD&&ad<IN+0x1000)||ad==GA||ad==GB||(ad>=AT&&ad<AT+0x200)||ad==B+0x2c50||(ad>=BX&&ad<BX+0x10)||
        ad==0x09b4e828||ad==0x09b4e82c||ad==0x089d740c||ad==0x089d7408||ad==0x09b49118||ad==0x09b4911c||ad==0x089d72bc||ad==0x089d72b8; it=drop?ram.erase(it):std::next(it); }
      for(auto& kv: keep2) ram[kv.first]=kv.second;
      ram[B+0xb48]=0; ram[C+4]=0; ram[B+0x2e04]=0; a->on_frame(); }
    // The field Moogle Shop (addendum 190): ctrl state 13, the customization block idle (state 0)
    // with the shop object at block+0x2C50, the help file's own text (block+0x89C), KP at
    // block+0x2E94, and four categories (Equipment, Accessories, Summonstones, Skills) whose
    // shown rows are name-table lines. Live: Flametongue 60 KP held 3 (Sword, Equip Level 1,
    // ATK +13, Initial Bravery +20%), Grounded 40 KP (accessory box text), Asura 20 KP held 1
    // unavailable (summonstone: help table 6), Round Chain 4 KP (skill: definition record at
    // 0x089D738C holding the id, the name line and the description line; name and description
    // handles at 0x09B4E838/0x09B4E848). Its Help Manual is the block at 0x08B84B4C with the
    // help file's handle, states 7 (topic list) and 15 (page), closed lingering at 5.
    { const uint32_t S=0x09700000, W=0x09710000, FP=0x096f0000, FPH=0x096ff000, CTRL=0x09691000;
      const uint32_t GD=0x09720000, GCN=0x09721000, GN=0x09722000, ID=0x09723000, ICN=0x09724000, IN=0x09725000;
      const uint32_t SM=0x09726000, ST=0x09726100, SN=0x09726200, KR=0x09726300, KN=0x09726400, KD=0x09726500;
      const uint32_t AT=0x09b48c88, MB=0x09729c80, DW=0x0972a000;
      std::map<uint32_t,uint32_t> save; auto keep=[&](uint32_t ad){ if(!save.count(ad)) save[ad]=ram[ad]; };
      for (uint32_t ad : {0x089d83d8u, 0x089d773cu, 0x089d738cu, 0x089d740cu, 0x089d7408u, 0x089d72bcu, 0x089d72b8u,
                          0x09b4e828u, 0x09b49118u, 0x09b4e838u, 0x09b4e848u, 0x08b84b4cu, (uint32_t)(B+0x89c), (uint32_t)(B+0x8a0),
                          (uint32_t)(B+0xb3c), (uint32_t)(B+0xb48), (uint32_t)(B+0x2c50), (uint32_t)(B+0x2e94), (uint32_t)(B+0x2e04),
                          (uint32_t)(B+0xbc0), (uint32_t)(B+0xbc4), (uint32_t)(B+0xbc8), (uint32_t)(B+0xbcc)}) keep(ad);
      auto table=[&](uint32_t h,uint32_t tb,std::vector<const char*> nm){ ram[h]=(uint32_t)nm.size(); ram[h+4]=tb; ram[tb]=(uint32_t)nm.size(); uint32_t o=0x20;
        for(uint32_t i=0;i<nm.size();i++){ ram[tb+2+2*i]=o; uint32_t ad=tb+2*o, len=(uint32_t)strlen(nm[i]); ram[ad]=2*(len+1);
          for(uint32_t c=0;c<len;c++) ram[ad+2+2*c]=(uint8_t)nm[i][c]; ram[ad+2+2*len]=0; o+=len+2; } };
      ram[FPH]=FP;
      ram[FP]=0x7373656d; ram[FP+4]=0x6b617020; ram[FP+0xa]=7; for(uint32_t t=0;t<7;t++){ ram[FP+0x10+8*t]=0x100+0x2000*t; ram[FP+0x100+0x2000*t]=200; }
      put(FP,0,0x57,txt("Equip Level")); put(FP,0,0x63,txt("Sword"));
      put(FP,1,84,txt("Purchase items.")); put(FP,1,85,txt("Select an item to purchase.")); put(FP,1,86,txt("How many would you like?"));
      put(FP,2,0,txt("Buy")); put(FP,2,9,txt("Will you equip this now?")); put(FP,2,10,txt("Gear equipped."));
      put(FP,5,0,txt("Shop")); put(FP,5,1,txt("Buying and Selling Items")); put(FP,5,2,txt("Trading")); put(FP,5,5,txt("Page one text.")); put(FP,5,6,txt("Page two text."));
      put(FP,6,1,txt("Seals summons for a while.")); put(FP,6,2,txt("Second summon text."));
      table(0x09b4e828,GN,{"Flametongue","Icebrand"}); ram[0x089d740c]=GD; ram[0x089d7408]=GCN; ram[GCN+8]=2;
      ram[GD]=0x98; ram[GD+2]=0; ram[GD+0xd]=0; ram[GD+0xe]=1; ram[GD+0x3c]=13;
      ram[GD+0x68]=0x99; ram[GD+0x68+2]=1; ram[GD+0x68+0xd]=0; ram[GD+0x68+0xe]=1; ram[GD+0x68+0x3c]=22;
      table(0x09b49118,IN,{"Grounded"}); ram[0x089d72bc]=ID; ram[0x089d72b8]=ICN; ram[ICN+8]=1; ram[ID]=0x60; ram[ID+2]=0;
      ram[0x089d773c]=SM; ram[SM+0x14]=ST; ram[ST+4]=1; ram[ST+8]=0x1c; ram[ST+8+4]=0; ram[ST+8+6]=1;
      table(SM+0x18,SN,{"Asura"});
      ram[0x089d738c]=KR; ram[KR]=3; ram[KR+0xc]=0x0000; ram[KR+0x10]=4; ram[KR+0x1c]=0x0101;
      table(0x09b4e838,KN,{"Round Chain","Jump Chain"}); table(0x09b4e848,KD,{"Chain desc.","Jump desc."});
      ram[S+0xc4]=W+4; ram[S+0xc8]=W+0x404; ram[S+0xcc]=W+0x884;
      ram[S+0x3fc]=8; ram[S+0x400]=0; ram[S+0x408]=1; ram[S+0x454]=12; ram[S+0x458]=0; ram[S+0x460]=1; ram[S+0x464]=0;
      ram[S+0x3dc]=2; ram[S+0xb8]=0; ram[S+0x42c]=0;
      auto rec=[&](int c,uint32_t i,uint32_t id,uint32_t fl,uint32_t price,uint32_t held){ uint32_t r=W+0x3264+0x3e80*(uint32_t)c+0x14*i; ram[r]=id; ram[r+3]=fl; ram[r+4]=price; ram[r+0xc]=held; };
      auto end=[&](int c,uint32_t i){ ram[W+0x3264+0x3e80*(uint32_t)c+0x14*i]=0x7fff; };
      rec(0,0,0x98,0,25,1); rec(0,1,0x99,0,50,0); end(0,2);
      rec(1,0,0x60,0,15,2); end(1,1);
      rec(2,0,0x1c,4,20,1); end(2,1);
      rec(3,0,3,0,4,0); rec(3,1,4,0,6,0); end(3,2);
      auto shown=[&](std::vector<uint32_t> lines){ for(uint32_t i=0;i<lines.size();i++) ram[W+0xe72+0x12*i]=lines[i]; ram[W+0xe72+0x12*(uint32_t)lines.size()]=0xffff; };
      auto setacc=[&](const char* t){ size_t i=0; for(;t[i];i++) ram[AT+2*i]=(uint8_t)t[i]; ram[AT+2*i]=0; };
      auto setcat=[&](int c, uint32_t rows, std::vector<uint32_t> lines){ ram[S+0xb8]=c; ram[S+0x42c]=c; ram[S+0x460]=rows-1; ram[S+0x458]=0; ram[S+0x464]=0; shown(lines); };
      auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
      shown({0}); setacc("");
      ram[B+0xb3c]=0; ram[B+0xb48]=0x1234; ram[B+0x89c]=FPH; ram[B+0x8a0]=0; ram[B+0x2c50]=S; ram[B+0x2e94]=500; ram[B+0x2e04]=84;
      ram[B+0xbc0]=9; ram[B+0xbc4]=0; ram[B+0xbc8]=0; ram[B+0xbcc]=1;
      ram[0x089d83d8]=CTRL; ram[CTRL+0x68]=13;
      size_t k0=said.size(); run(8);
      CHECK(said.size()==k0+1 && said.back()=="Moogle Shop. Buy, Equipment. Flametongue, 25 KP, held 1. Sword, Equip Level 1. ATK +13","field shop: arrival on the equipment list");
      a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="Moogle Shop, Buy, Equipment: Flametongue, 25 KP, held 1, 1 of 2. Sword, Equip Level 1. ATK +13. 500 KP. L and R change categories.","field shop: Where Am I on the equipment list");
      // L/R: the accessories category (item name table + the box's message buffer).
      setcat(1,1,{0}); setacc("Ground effect.");
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Accessories. Grounded, 15 KP, held 2. Ground effect.","field shop: the accessories category");
      // Summonstones: ResSummon name, stock price and held, flags 4 unavailable, help table 6 text.
      setcat(2,1,{0}); setacc("");
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Summonstones. Asura, 20 KP, held 1, unavailable. Seals summons for a while.","field shop: the summonstones category");
      // Skills: the definition record's name and description lines.
      setcat(3,2,{0});
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Skills. Round Chain, 4 KP, held 0. Chain desc.","field shop: the skills category");
      // Equipment again, with its effect line from the box's text (Initial Bravery +20%).
      setcat(0,2,{0,1}); setacc("Power up.");
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Equipment. Flametongue, 25 KP, held 1. Sword, Equip Level 1. ATK +13. Power up.","field shop: back on the equipment category with the effect line");
      ram[S+0x458]=1;
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Icebrand, 50 KP, held 0. Sword, Equip Level 1. ATK +22. Power up.","field shop: the next row");
      ram[S+0x458]=0; run(10);
      // The quantity box, the equip question and the equipped note (same states as Customization).
      ram[S-0x5c]=0x98; ram[S-0x5c+4]=1; ram[S-0x5c+8]=9; ram[S-0x5c+0xc]=25; ram[B+0x2e04]=86; ram[S+0x3dc]=390;
      k0=said.size(); run(10); CHECK(said.size()==k0+1 && said.back()=="Flametongue. How many would you like? 1. Total 25 KP, 475 KP left.","field shop: the quantity box in KP");
      ram[S+0x3dc]=166; run(10); CHECK(said.back()=="Will you equip this now? Yes.","field shop: the equip question");
      ram[B+0xbc4]=1; run(10); CHECK(said.back()=="No","field shop: the equip question's choice");
      ram[S+0x3dc]=198; run(10); CHECK(said.back()=="Gear equipped. Cross to close.","field shop: the equipped note");
      ram[S+0x3dc]=2; ram[B+0xbc4]=0; run(10); CHECK(said.back()=="Flametongue, 25 KP, held 1. 500 KP.","field shop: back on the list");
      // Refusals: a category past the four, a shown line no stock record has, a menu row past Buy,
      // an unreadable screen (the Sort menu's state 10) named once after the settle.
      ram[S+0xb8]=4; ram[S+0x42c]=4; a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="Moogle Shop. This screen isn't read yet.","field shop: a fifth category is refused");
      setcat(0,2,{7}); a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="Moogle Shop. This screen isn't read yet.","field shop: a shown line with no matching stock row is refused");
      setcat(0,2,{0,1}); ram[S+0x400]=1; a->command(oga::Command::WhereAmI);
      CHECK(said.back()=="Moogle Shop. This screen isn't read yet.","field shop: a menu row past Buy is refused");
      ram[S+0x400]=0; ram[S+0x3dc]=386; k0=said.size(); run(130);
      CHECK(said.size()==k0+1 && said.back()=="Moogle Shop. This screen isn't read yet.","field shop: an unreadable screen is named once after the settle");
      { size_t kq=said.size(); run(30); CHECK(said.size()==kq,"field shop: the refusal is not repeated"); }
      ram[S+0x3dc]=2; run(10);
      // Fail closed on the gates: the block must be idle, the field controller on state 13.
      ram[B+0xb3c]=5; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Moogle Shop")==std::string::npos,"field shop: a busy customization block is not the field shop");
      ram[B+0xb3c]=0; ram[CTRL+0x68]=2; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Moogle Shop")==std::string::npos,"field shop: another controller state is not the field shop");
      ram[CTRL+0x68]=13; ram[B+0x2e94]=100000000; a->command(oga::Command::WhereAmI);
      CHECK(said.back().find(" KP. L and R")==std::string::npos,"field shop: KP out of range, not said");
      ram[B+0x2e94]=500; run(10);
      // Its Help Manual: the block at MAN_BLOCK with the help file's handle, states 7 and 15.
      auto mrec=[&](int i, int pages, int title, int p0, int p1){ uint32_t r=MB+0x1a+0x1c*i; ram[r+6]=pages; ram[r+8]=title; ram[r+10]=p0; ram[r+12]=p1; };
      ram[MB+0x10cc]=MB+0x10a0; ram[MB+0xedc]=FPH; ram[MB+0xee0]=5; ram[MB+0x18]=4; ram[MB+0x10a4]=0;
      mrec(0,2,1,5,6); mrec(1,2,2,5,6); mrec(2,1,2,5,5); mrec(3,1,2,5,5);
      ram[0x08b84b4c]=MB; ram[MB]=1; run(10);
      size_t km=said.size(); ram[MB]=7; run(4);
      CHECK(said.size()==km+1 && said.back()=="Help Manual, Shop. Buying and Selling Items, 1 of 4.","field shop manual: the topic list opens");
      ram[MB+0x10a4]=1; run(2); CHECK(said.back()=="Trading, 2 of 4.","field shop manual: the next topic");
      ram[MB]=15; ram[MB+0x10ec]=0; ram[MB+0x10f4]=1; ram[MB+0x10a4]=1; ram[MB+0xf28]=DW; ram[DW+4]=7;
      run(2); CHECK(said.back()=="Trading, page 1 of 2. Page one text.","field shop manual: a page");
      ram[MB+0x10ec]=1; run(2); CHECK(said.back()=="Page 2 of 2. Page two text.","field shop manual: the second page");
      ram[MB]=5; k0=said.size(); run(40);
      CHECK(said.size()==k0+1 && said.back()=="Moogle Shop. Buy, Equipment. Flametongue, 25 KP, held 1. Sword, Equip Level 1. ATK +13. Power up.","field shop: closing the manual reads the list again");
      // Leaving the shop: silent, no refusal.
      ram[CTRL+0x68]=2; k0=said.size(); run(20); CHECK(said.size()==k0,"field shop: leaving is silent");
      for (uint32_t ad : {0x089d83d8u, 0x089d773cu, 0x089d738cu, 0x089d740cu, 0x089d7408u, 0x089d72bcu, 0x089d72b8u,
                          0x09b4e828u, 0x09b49118u, 0x09b4e838u, 0x09b4e848u, 0x08b84b4cu, (uint32_t)(B+0x89c), (uint32_t)(B+0x8a0),
                          (uint32_t)(B+0xb3c), (uint32_t)(B+0xb48), (uint32_t)(B+0x2c50), (uint32_t)(B+0x2e94), (uint32_t)(B+0x2e04),
                          (uint32_t)(B+0xbc0), (uint32_t)(B+0xbc4), (uint32_t)(B+0xbc8), (uint32_t)(B+0xbcc)}) ram[ad]=save[ad];
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=0x096f0000u&&ad<0x09700000u)||(ad>=CTRL&&ad<CTRL+0x800u)||
        (ad>=0x09700000u&&ad<0x09730000u)||(ad>=AT&&ad<AT+0x200u); it=drop?ram.erase(it):std::next(it); }
      a->on_frame(); }
    // The banners over Customization (addendum 120): block+0xB40 is 4 while they play, the queue
    // at block+0x2D34 (16-bit kind and value), the next entry at +0x2D28, the kinds' 8-byte table
    // at 0x08B015B8 (+4 the labels file's table 3 line, +6 flags), accomplishments by steps.
    { const uint32_t KT=0x08b015b8, Q=B+0x2d34, NX=B+0x2d28, LF=B+0x2d24, TX=B+0x988, AW=0x089d76b4, AT=0x0972f000, LS=0x0972f400;
      const uint32_t IH=0x09b49118, IT=0x09b62000, IDW=0x089d72bc, ICW=0x089d72b8, ID=0x0972f800, IC=0x0972fc00;
      put(P2,3,12,cat(txt("New prizes"),cat({0x1b},txt(" creatable through Battlegen!")))); put(P2,3,15,cat(txt("Obtained "),cat({0x1a,0x1b},txt("."))));
      put(P2,3,17,cat(txt("Obtained "),cat({0x13},cat(txt(" gil"),cat({0x1b},txt(".")))))); put(P2,3,19,cat(txt("New accomplishments"),cat({0x1b},txt(" added!"))));
      put(P2,3,20,cat(txt("Successfully accomplished "),cat({0x13,0x1b},txt("!")))); put(P2,1,5,txt("012 - Prologue"));
      auto putT=[&](uint32_t tb,int m,std::vector<uint32_t> u){ uint32_t& o=offs[tb]; if(!o) o=0x100;
        ram[tb+2+2*m]=o; uint32_t ad=tb+2*o; ram[ad]=2*(uint32_t)(u.size()+1);
        for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; o+=(uint32_t)u.size()+2; };
      ram[IH]=20; ram[IH+4]=IT; ram[IT]=20; putT(IT,7,cat({0x1e,0x101},txt("Level 1-9"))); putT(IT,8,txt("Hi-Potion"));
      ram[IDW]=ID; ram[ICW]=IC; ram[IC+8]=2; ram[ID]=111; ram[ID+2]=7; ram[ID+0x44]=112; ram[ID+0x46]=8;
      const uint32_t kinds[][3]={ {1,12,0}, {2,19,0}, {3,0xffff,2}, {6,15,0}, {8,17,1} };
      for(const auto& kd: kinds){ ram[KT+8*kd[0]+4]=kd[1]; ram[KT+8*kd[0]+6]=kd[2]; }
      ram[AW]=AT; ram[AT+40*2+0x20]=5; ram[B+0xb64]=LS; ram[B+0xb60]=1; ram[LS]=2; ram[LS+1]=5; ram[LS+2]=111;
      const int32_t q[][2]={ {1,-1}, {2,-1}, {3,0}, {6,112}, {8,300} };
      for(uint32_t i=0;i<5;i++){ ram[Q+4*i]=(uint32_t)q[i][0]&0xffff; ram[Q+4*i+2]=(uint32_t)q[i][1]&0xffff; }
      ram[F+0xc8]=0; ram[B+0xb40]=4; ram[NX]=0; ram[LF]=5; ram[TX]=0; k=said.size(); a->on_frame();
      CHECK(said.size()==k,"customization banners: nothing up yet, the introduction under them not claimed");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization.","customization banners: query before the first banner");
      ram[TX]=0x08bf1324; ram[NX]=1; ram[LF]=4; k=said.size(); a->on_frame(); CHECK(said.size()==k+1 && said.back()=="New prizes creatable through Battlegen!","customization banners: the first banner");
      frames(3); CHECK(said.size()==k+1,"customization banners: no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization. New prizes creatable through Battlegen!","customization banners: query reads the banner up");
      ram[NX]=2; ram[LF]=3; a->on_frame(); CHECK(said.back()=="New accomplishments added!","customization banners: the next one");
      k=said.size(); ram[TX]=0; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Customization.","customization banners: between two, none up");
      ram[TX]=0x08bf087c; ram[Q+4*2+2]=1; a->on_frame(); CHECK(said.back()=="Successfully accomplished 012 - Prologue!","customization banners: an accomplishment's name step");
      ram[Q+4*2+2]=2; ram[NX]=3; ram[LF]=2; a->on_frame(); CHECK(said.back()=="Obtained Level 1-9.","customization banners: its reward, the item's icon left out");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization. Obtained Level 1-9.","customization banners: query on the reward");
      ram[NX]=4; ram[LF]=1; a->on_frame(); CHECK(said.back()=="Obtained Hi-Potion.","customization banners: an item by its number");
      ram[NX]=5; ram[LF]=0; a->on_frame(); CHECK(said.back()=="Obtained 300 gil.","customization banners: a number");
      // What can't be read stays quiet: a player icon, a kind past the table, a queue past its end.
      ram[LS+1]=8; ram[Q+4*2+2]=2; ram[NX]=2; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
      CHECK(said.size()==k+1 && said.back()=="Customization.","customization banners: a player icon is not read"); ram[LS+1]=5;
      struct BG { uint32_t at, bad; const char* name; };
      const BG bg[]={ {Q+4*1,11,"customization banners: kind past the table"}, {NX,41,"customization banners: next past the queue"},
        {B+0xb60,0,"customization banners: no accomplishments counted"}, {AW,0,"customization banners: no accomplishments' table"} };
      ram[NX]=3; ram[Q+4*2+2]=1; ram[Q+4*1]=2; a->on_frame();
      for(const BG& g: bg){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; ram[Q+4*2+2]=g.at==Q+4*1?0:1; if(g.at!=NX) ram[NX]=2;
        k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k+1 && said.back()=="Customization.",g.name);
        ram[g.at]=keep; ram[NX]=5; ram[Q+4*2+2]=2; a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.back()=="Customization. Obtained 300 gil.",g.name); }
      // When they end, what was under them is read as an arrival.
      ram[B+0xb40]=0; a->on_frame(); CHECK(said.back()==intro,"customization banners: the introduction after them");
      ram[F+0xc8]=0x40; a->on_frame(); CHECK(said.back()=="Customization. Abilities. Customize attacks and passive abilities.","customization banners: then the list");
      ram[B+0xb40]=4; a->on_frame(); CHECK(said.back()=="Obtained 300 gil.","customization banners: over the list too, the same banner read again");
      ram[B+0xb40]=0; a->on_frame(); CHECK(said.back()=="Customization. Abilities. Customize attacks and passive abilities.","customization banners: the list after them");
      for(uint32_t x: {AW,IH,IH+4,IDW,ICW,NX,LF,TX,B+0xb40,B+0xb60,B+0xb64}) ram.erase(x);
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t f=it->first; if((f>=KT && f<KT+0x60) || (f>=Q && f<Q+0xa0) || (f>=AT && f<0x09730000) || (f>=IT && f<IT+0x1000)) it=ram.erase(it); else ++it; } }
    // Each guard turns the menu off; putting it back reads it again as an arrival.
    auto custom=[&](){ return said.size() && said.back().rfind("Customization",0)==0; };
    struct G { uint32_t at, bad; const char* name; };
    const G guards[]={ {B+0xb3c,0,"customization: closing, silent"}, {AR,0,"customization: no menu arena, silent"},
      {AR,A+4,"customization: block not the arena's, silent"}, {P2+0x6100,5,"customization: too few row labels, silent"}, {MP,0xafb20008u,"customization: overlay word is code, silent"},
      {C+0x24,5,"customization: wrong row bound, silent"}, {C+4,7,"customization: cursor past the rows, silent"},
      {P2,0x12345678,"customization: labels file not a message file, silent"}, {H2,0,"customization: no labels handle, silent"},
      {P2+0xa,3,"customization: labels file too short, silent"} };
    for(const G& g: guards){ uint32_t keep=ram[g.at]; ram[g.at]=g.bad; k=said.size(); a->on_frame(); bool quiet=said.size()==k;
      a->command(oga::Command::WhereAmI); CHECK(quiet && !custom(),g.name);
      ram[g.at]=keep; a->on_frame(); CHECK(said.back()=="Customization. Abilities. Customize attacks and passive abilities.",g.name); }
    { ram[F+0xc8]=0; a->on_frame(); CHECK(said.back()==intro,"customization: flag clear again reads the introduction");
      uint32_t keep=ram[FW]; ram[FW]=0; a->on_frame(); CHECK(said.back()=="Customization. Abilities. Customize attacks and passive abilities.","customization: no flag words reads the list, not the introduction"); ram[FW]=keep; ram[F+0xc8]=0x40; a->on_frame(); }
    for(auto it=ram.begin(); it!=ram.end();){ if(it->first==MP || it->first==AR || it->first==FW || (it->first>=M && it->first<M+0x200) || (it->first>=A && it->first<A+0x4000)
        || (it->first>=P1 && it->first<P1+0x10000) || (it->first>=P2 && it->first<P2+0x10000) || it->first==H1 || it->first==H2 || it->first==F+0xc8 || (it->first>=0x09713ac0 && it->first<0x09713ac0+0xb000) || (it->first>=0x09742dc0 && it->first<0x09742dc0+0xe000) || (it->first>=0x09b49108 && it->first<0x09b49110) || (it->first>=0x09b60000 && it->first<0x09b61000)
        || (it->first>=0x09a70700 && it->first<0x09a70a00) || it->first==0x089d7294 || it->first==0x089d7290) it=ram.erase(it); else ++it; }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"customization: cleared, silent"); }
  // Talk events (the moogle's tutorial after setup): the runner at 0x08b851a0, its script's
  // track 0 commands, the box handles, the menu rows and the UTF-16 message table.
  { const uint32_t VM=0x08b851a0, CTX=VM+0x5bc, S=0x096cd110, TR=0x096cd8ac, H=0x099fb540, TBL=0x096f9ac0;
    std::vector<std::string> before=said; said.clear();
    ram[CTX]=VM; ram[VM+8]=S; ram[S+0x408]=TR; ram[TR]=40; ram[CTX+0x390]=H; ram[H]=0x36; ram[H+4]=TBL; ram[TBL]=8;
    uint32_t off=0x40;
    auto msg=[&](int m,std::vector<uint32_t> u){ ram[TBL+2+2*m]=off; uint32_t a=TBL+2*off; ram[a]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[a+2+2*(uint32_t)i]=u[i]; ram[a+2+2*(uint32_t)u.size()]=0; off+=(uint32_t)u.size()+2; };
    auto txt=[](const char* t){ std::vector<uint32_t> u; for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    msg(0,txt("Welcome to the world of\nDISSIDIA 012 FINAL FANTASY, kupo!"));
    msg(1,txt("First things first... Have you ever\nfought DISSIDIA battles, kupo?"));
    msg(2,txt("I have played before.")); msg(3,txt("This is my first time."));
    { std::vector<uint32_t> u=txt("Remember: Use "); u.push_back(0x1e); u.push_back(0x2f01); for(uint32_t c: txt(" to steal bravery,\nthen use ")) u.push_back(c);
      u.push_back(0x1e); u.push_back(0x3001); for(uint32_t c: txt(" to deal damage, kupo!")) u.push_back(c); msg(4,u); }
    { std::vector<uint32_t> u=txt("Press"); u.push_back(0x1e); u.push_back(0x2a07); for(uint32_t c: txt(" now.")) u.push_back(c); msg(5,u); }
    auto cmd=[&](int i,uint32_t op,int32_t arg){ ram[TR+4+0x20*i]=op; ram[TR+4+0x20*i+8]=(uint32_t)arg; };
    const uint32_t IDX=VM+0x14+0x10, SLOT=CTX+0x684, BOX=CTX+0x5fc, ROWS=CTX+0x6e8;
    cmd(0,0xcd,0); cmd(1,0xcf,0); cmd(2,0x64,0); cmd(3,0xce,0); ram[IDX]=3;
    ram[SLOT]=0; ram[BOX]=0x08bf1f2c; a->on_frame();
    CHECK(said.size()==1 && said.back()=="Welcome to the world of DISSIDIA 012 FINAL FANTASY, kupo!","talk: first box read, line break as a space");
    a->on_frame(); CHECK(said.size()==1,"talk: box no repeat");
    cmd(4,0xcd,1); cmd(5,0xcf,0); cmd(6,0xce,0); ram[IDX]=6; ram[SLOT]=1; ram[BOX+4]=0x08bf1f84; a->on_frame();
    CHECK(said.size()==2 && said.back()=="First things first... Have you ever fought DISSIDIA battles, kupo?","talk: next box read");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="First things first... Have you ever fought DISSIDIA battles, kupo?","talk: query repeats the box");
    // The menu: two 0x46 groups (one per row state) whose 0x47 lines give the rows in order,
    // then 0x48; each row's state word carries its row number and a highlighted byte.
    cmd(7,0x46,0); cmd(8,0x47,2); cmd(9,0x47,3); cmd(10,0x47,-2); cmd(11,0x46,1); cmd(12,0x47,2); cmd(13,0x47,3); cmd(14,0x47,-2);
    cmd(15,0x48,0); cmd(16,0xce,0); ram[ROWS]=0x01010003; ram[ROWS+0x44]=0x00010103;
    size_t k=said.size(); ram[IDX]=16; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="I have played before.","talk: menu arrival reads the highlighted row");
    a->on_frame(); CHECK(said.size()==k+1,"talk: menu no repeat");
    ram[ROWS]=0x00010003; ram[ROWS+0x44]=0x01010103; a->on_frame(); CHECK(said.size()==k+2 && said.back()=="This is my first time.","talk: menu move");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="This is my first time.","talk: query reads the menu row");
    k=said.size(); ram[ROWS]=0x00010003; ram[ROWS+0x44]=0x00010103; a->on_frame(); CHECK(said.size()==k,"talk: no highlighted row, silent");
    // Icons: Circle and Square by their codes; an unknown code reads "button".
    cmd(17,0xcd,4); cmd(18,0xce,0); ram[IDX]=18; ram[SLOT]=0; ram[BOX]=0x08bf20e4; a->on_frame();
    CHECK(said.back()=="Remember: Use Circle to steal bravery, then use Square to deal damage, kupo!","talk: button icons named");
    cmd(19,0xcd,5); cmd(20,0xce,0); ram[IDX]=20; ram[SLOT]=1; ram[BOX+4]=0x08bf213c; a->on_frame();
    CHECK(said.back()=="Press button now.","talk: unknown icon reads button, spaced");
    // A box whose 0xCD is out of reach, or whose line has no offset, says nothing.
    k=said.size(); for(int i=21;i<31;i++) cmd(i,0x64,0); ram[IDX]=31; ram[SLOT]=0; ram[BOX]=0x08bf2194; a->on_frame(); CHECK(said.size()==k,"talk: no 0xCD in reach, silent");
    cmd(31,0xcd,6); cmd(32,0xce,0); ram[IDX]=32; ram[SLOT]=1; ram[BOX+4]=0x08bf21ec; a->on_frame(); CHECK(said.size()==k,"talk: missing line, silent");
    // The event ends: the script pointer is cleared and nothing more is read.
    cmd(33,0xcd,0); cmd(34,0xce,0); ram[IDX]=34; ram[VM+8]=0; ram[SLOT]=0; ram[BOX]=0x08bf2244; a->on_frame(); CHECK(said.size()==k,"talk: event over, silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back()!="Welcome to the world of DISSIDIA 012 FINAL FANTASY, kupo!","talk: event over, query does not read the box");
    ram[VM+8]=S; ram[CTX]=0; k=said.size(); ram[BOX]=0x08bf229c; a->on_frame(); CHECK(said.size()==k,"talk: runner not linked, silent");
    // Narration (addendum 73): 0xD6 shows a line full-screen and 0xD7 takes it down, with
    // only a wait between; it reads once, Where Am I repeats it, and the next one reads.
    ram[SLOT]=0; ram[BOX]=0; ram[TR]=60; ram[TBL]=10;
    msg(6,txt("The divine conflict between\nharmony and discord...")); msg(7,txt("What they cannot know..."));
    cmd(35,0xd6,6); cmd(36,0x01,0); ram[IDX]=37; ram[CTX]=VM; k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="The divine conflict between harmony and discord...","narration: line read");
    a->on_frame(); CHECK(said.size()==k+1,"narration: no repeat");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="The divine conflict between harmony and discord...","narration: query repeats it");
    cmd(37,0xd7,0); cmd(38,0x01,0); ram[IDX]=39; k=said.size(); a->on_frame(); CHECK(said.size()==k,"narration: taken down, silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back()!="The divine conflict between harmony and discord...","narration: taken down, query does not read it");
    cmd(39,0xd6,7); ram[IDX]=40; a->on_frame(); CHECK(said.back()=="What they cannot know...","narration: next line read");
    for(int i=40;i<50;i++) cmd(i,0x01,0); ram[IDX]=50; k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI);
    CHECK(said.size()==k+1 && said.back()!="What they cannot know...","narration: too far back, silent");
    cmd(50,0xd6,20); ram[IDX]=51; k=said.size(); a->on_frame(); CHECK(said.size()==k,"narration: missing line, silent");
    // A chapter's captions over the world map (addendum 146): 0xD9 shows one, a wait for a
    // press, then 0xDA takes it down.
    ram[TBL]=12; msg(8,txt("While retreating after parting ways with\nLightning, Vaan strays from his friends.")); msg(9,txt("He is nearby a lake in the mountains..."));
    cmd(51,0xd9,8); cmd(52,0x01,0); cmd(53,0x09,0); ram[IDX]=54; k=said.size(); a->on_frame();
    CHECK(said.size()==k+1 && said.back()=="While retreating after parting ways with Lightning, Vaan strays from his friends.","map caption: read");
    a->on_frame(); CHECK(said.size()==k+1,"map caption: no repeat");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="While retreating after parting ways with Lightning, Vaan strays from his friends.","map caption: Where Am I repeats it");
    cmd(54,0xda,0); ram[IDX]=55; k=said.size(); a->on_frame(); CHECK(said.size()==k,"map caption: taken down, silent");
    a->command(oga::Command::WhereAmI); CHECK(said.back().find("Vaan strays")==std::string::npos,"map caption: taken down, Where Am I leaves it out");
    cmd(55,0xd9,9); ram[IDX]=56; a->on_frame(); CHECK(said.back()=="He is nearby a lake in the mountains...","map caption: the next one");
    for(int i=35;i<56;i++) cmd(i,0x64,0); ram[TR]=40; ram[TBL]=8; ram[IDX]=34; ram[CTX]=0; ram[BOX]=0x08bf229c; a->on_frame();
    // The field's runner (addendum 74): a heap object the field controller points to at +0x744,
    // laid out like the story runner; its boxes read the same way, with the stick and the
    // two halves of SELECT named.
    { const uint32_t FH=0x089d83d8, FC=0x08b83714, V2=0x09b18e50, C2=V2+0x5bc;
      const uint32_t keepFH=ram[FH], keepFC=ram[FC+0x744];
      ram[TBL]=10;
      { std::vector<uint32_t> u=txt("Use "); u.push_back(0x1e); u.push_back(0x1201); for(uint32_t c: txt(" to move around\nand press ")) u.push_back(c);
        u.push_back(0x1e); u.push_back(0x2401); u.push_back(0x1e); u.push_back(0x2501); for(uint32_t c: txt(" to bring up the map.")) u.push_back(c); msg(8,u); }
      ram[V2+8]=S; ram[C2+0x390]=H; cmd(35,0xcd,8); cmd(36,0xcf,0); cmd(37,0xce,0); ram[V2+0x14+0x10]=37; ram[C2+0x684]=0; ram[C2+0x5fc]=0x08bf5054;
      ram[FH]=FC; ram[FC+0x744]=V2; k=said.size(); a->on_frame(); CHECK(said.size()==k,"field talk: runner not pointing back, silent");
      ram[C2]=V2; a->on_frame();
      CHECK(said.size()==k+1 && said.back()=="Use analog stick to move around and press Select to bring up the map.","field talk: box read, stick and Select named");
      a->on_frame(); CHECK(said.size()==k+1,"field talk: no repeat");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Use analog stick to move around and press Select to bring up the map.","field talk: query repeats the box");
      ram[C2+0x684]=1; ram[C2+0x600]=0x08bf50ac; ram[FH]=0; k=said.size(); a->on_frame(); CHECK(said.size()==k,"field talk: no field controller, silent");
      ram[FH]=FC; ram[V2+8]=0; a->on_frame(); CHECK(said.size()==k,"field talk: event over, silent");
      ram[V2+8]=S; ram[FC+0x744]=V2+2; a->on_frame(); CHECK(said.size()==k,"field talk: unaligned runner, silent");
      ram[FC+0x744]=V2; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Use analog stick to move around and press Select to bring up the map.","field talk: new box handle read");
      // A coloured word (0x10 and its two colour units, 0x11 and its letter) is read as plain
      // text, and an 0xCD whose message is -1 reads the line the runner picked (addendum 82).
      { std::vector<uint32_t> u=txt("Enter the "); u.push_back(0x10); u.push_back(0x8101); u.push_back(0xff81); for(uint32_t c: txt("gateway")) u.push_back(c);
        u.push_back(0x11); u.push_back('d'); for(uint32_t c: txt(" ahead of us.")) u.push_back(c); msg(9,u); }
      msg(10,txt("I'll follow once Laguna and Vaan are through.")); ram[TBL]=12;
      cmd(35,0xcd,9); ram[C2+0x684]=0; ram[C2+0x5fc]=0x08bf5104; k=said.size(); a->on_frame();
      CHECK(said.size()==k+1 && said.back()=="Enter the gateway ahead of us.","field talk: colour codes skipped");
      cmd(35,0xcd,-1); ram[V2+0x16c0]=10; ram[C2+0x5fc]=0x08bf515c; a->on_frame();
      CHECK(said.size()==k+2 && said.back()=="I'll follow once Laguna and Vaan are through.","field talk: runner-picked line read");
      ram[V2+0x16c0]=0xffff; ram[C2+0x5fc]=0x08bf51b4; a->on_frame(); CHECK(said.size()==k+2,"field talk: runner picked none, silent");
      ram[V2+0x16c0]=0x7fff; ram[C2+0x5fc]=0x08bf520c; a->on_frame(); CHECK(said.size()==k+2,"field talk: runner picked a missing line, silent");
      cmd(35,0xcd,0); ram[V2+0x16c0]=10; ram[C2+0x5fc]=0x08bf5264; a->on_frame();
      CHECK(said.size()==k+3 && said.back()=="Welcome to the world of DISSIDIA 012 FINAL FANTASY, kupo!","field talk: message 0 is its own line, not the runner's pick");
      cmd(35,0xcd,8); ram[TBL]=10;
      for(auto it=ram.begin(); it!=ram.end();){ if(it->first>=V2 && it->first<V2+0x1000) it=ram.erase(it); else ++it; }
      ram[FH]=keepFH; ram[FC+0x744]=keepFC; ram[TBL]=8; a->on_frame(); }
    // A gateway board's runner (addendum 84): the controller points at the board at +0x84 and
    // the board at its runner at +0x70; its boxes read like the field's.
    { const uint32_t FH=0x089d83d8, FC=0x08b83714, BD=0x095cd080, V3=0x0973fd90, C3=V3+0x5bc;
      const uint32_t keepFH=ram[FH], keepFB=ram[FC+0x84], keepBT=ram[BD+0x70];
      ram[TBL]=10; msg(8,txt("If we make it through here, we'll be in Sanctuary."));
      ram[V3+8]=S; ram[C3+0x390]=H; cmd(35,0xcd,8); cmd(36,0xcf,0); cmd(37,0xce,0); ram[V3+0x14+0x10]=37; ram[C3+0x684]=0; ram[C3+0x5fc]=0x08bf6000;
      ram[FH]=FC; ram[FC+0x84]=BD; ram[BD+0x70]=V3; k=said.size(); a->on_frame(); CHECK(said.size()==k,"board talk: runner not pointing back, silent");
      ram[C3]=V3; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="If we make it through here, we'll be in Sanctuary.","board talk: box read");
      a->on_frame(); CHECK(said.size()==k+1,"board talk: no repeat");
      // Addendum 139: Where Am I on a live board reads the box waiting for Cross before her disc.
      { const uint32_t keep68=ram[FC+0x68]; ram[FC+0x68]=20;
        for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
        ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;
        ram[0x095cd570+0x40*27]=0x41200000u; ram[0x095cd570+0x40*27+8]=0xC0800000u;
        ram[0x08b82a24]=22; ram[0x095d123c]=0x08b82ae0u; ram[0x095cd410]=0x08b82ae0u; ram[0x095cd41c]=0xFFFFFFFFu;
        for(int i=0;i<45;i++) a->on_frame();
        k=said.size(); a->command(oga::Command::WhereAmI);
        CHECK(said.size()==k+1 && said.back()=="If we make it through here, we'll be in Sanctuary.","board talk: Where Am I reads the box over the board");
        ram[C3]=0; a->command(oga::Command::WhereAmI);
        CHECK(said.size()==k+2 && said.back().rfind("On disc 22",0)==0,"board talk: box gone, Where Am I reads her disc");
        ram[C3]=V3; ram[FC+0x68]=keep68; k=said.size(); }
      ram[C3+0x684]=1; ram[C3+0x600]=0x08bf6058; ram[FC+0x84]=BD+2; ram[BD+2+0x70]=V3; a->on_frame(); CHECK(said.size()==k+1,"board talk: unaligned board, silent"); ram[BD+2+0x70]=0;
      ram[FC+0x84]=BD; ram[BD+0x70]=V3+4; a->on_frame(); CHECK(said.size()==k+1,"board talk: board not pointing at a runner, silent");
      ram[BD+0x70]=V3; ram[FH]=0x10; ram[0x10+0x84]=BD; a->on_frame(); CHECK(said.size()==k+1,"board talk: controller outside RAM, silent"); ram.erase(0x10+0x84);
      ram[FH]=FC; a->on_frame(); CHECK(said.size()==k+2 && said.back()=="If we make it through here, we'll be in Sanctuary.","board talk: new box handle read");
      for(auto it=ram.begin(); it!=ram.end();){ if(it->first>=V3 && it->first<V3+0x1000) it=ram.erase(it); else ++it; }
      ram[FH]=keepFH; ram[FC+0x84]=keepFB; ram[BD+0x70]=keepBT; ram[TBL]=8; a->on_frame(); }
    // Through the real queue at production timing (no done reports, default estimates): a
    // dialogue line waiting behind a long one must still be heard, a box the player skipped
    // past before it spoke is dropped for the newer one, and an answer chosen while its question
    // is still queued carries the question.
    { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false;
      oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* Q=oga::announce_create(sink,cfg);
      h.announce_q=Q; h.now_ms=0;
      auto qrun=[&](int f){ for(int i=0;i<f;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(Q,h.now_ms);} };
      auto heard=[&](const std::string& t){ for(auto&x:qsaid) if(x==t) return true; return false; };
      auto count=[&](const std::string& t){ int c=0; for(auto&x:qsaid) if(x==t) c++; return c; };
      const std::string Q0="Welcome to the world of DISSIDIA 012 FINAL FANTASY, kupo!";
      const std::string Q1="First things first... Have you ever fought DISSIDIA battles, kupo?";
      const std::string R0="I have played before.", R1="This is my first time.";
      const std::string Q4="Remember: Use Circle to steal bravery, then use Square to deal damage, kupo!";
      ram[CTX]=VM; ram[VM+8]=S; ram[TR]=100; ram[ROWS]=0; ram[ROWS+0x44]=0; qrun(300); qsaid.clear();
      auto box=[&](int i,int m,uint32_t slot,uint32_t handle){ cmd(i,0xcd,m); cmd(i+1,0xcf,0); cmd(i+2,0xce,0); ram[IDX]=i+2; ram[SLOT]=slot; ram[BOX+4*slot]=handle; };
      auto menu=[&](int i){ cmd(i,0x46,0); cmd(i+1,0x47,2); cmd(i+2,0x47,3); cmd(i+3,0x47,-2); cmd(i+4,0x46,1); cmd(i+5,0x47,2); cmd(i+6,0x47,3); cmd(i+7,0x47,-2);
        cmd(i+8,0x48,0); cmd(i+9,0xce,0); ram[IDX]=i+9; };
      // The answer arrives while the question is speaking and waits past 1.5 s.
      box(40,1,1,0x08bf3004); qrun(1); CHECK(qsaid.size()==1 && qsaid.back()==Q1,"talk queue: question speaking");
      menu(43); ram[ROWS]=0x01010003; ram[ROWS+0x44]=0x00010103; qrun(1);
      qrun(125); CHECK(qsaid.size()==1,"talk queue: answer waits for the question");
      qrun(300); CHECK(heard(R0),"talk queue: answer heard after a long question");
      ram[ROWS]=0; ram[ROWS+0x44]=0;
      // A box skipped before it spoke gives way to the next; the next is still heard.
      box(60,0,0,0x08bf3060); qrun(1); CHECK(qsaid.back()==Q0,"talk queue: long box speaking");
      box(63,4,1,0x08bf30b8); qrun(30);
      box(66,1,0,0x08bf3110); qrun(500);
      CHECK(!heard(Q4),"talk queue: skipped box dropped");
      CHECK(qsaid.back()==Q1,"talk queue: newer box heard after a long one");
      // The question is still queued when its menu appears and the cursor moves: the answer
      // carries it, and the first answer alone is never read.
      box(70,0,1,0x08bf3168); qrun(1); CHECK(qsaid.back()==Q0,"talk queue: long box speaking again");
      size_t k0=qsaid.size();
      box(73,1,0,0x08bf31c0); qrun(2);
      menu(76); ram[ROWS]=0x01010003; ram[ROWS+0x44]=0x00010103; qrun(2);
      ram[ROWS]=0x00010003; ram[ROWS+0x44]=0x01010103; qrun(500);
      CHECK(qsaid.size()==k0+1 && qsaid.back()==Q1+" "+R1,"talk queue: answer carries the queued question");
      CHECK(count(R0)==1 && !heard(Q1+" "+R0),"talk queue: replaced answer not read");
      ram[ROWS]=0x01010003; ram[ROWS+0x44]=0x00010103; qrun(200); CHECK(qsaid.back()==R0,"talk queue: later move reads the answer alone");
      ram[ROWS]=0; ram[ROWS+0x44]=0;
      h.announce_q=nullptr; oga::announce_destroy(Q); }
    for(auto it=ram.begin(); it!=ram.end();){ if((it->first>=VM && it->first<VM+0x1000) || (it->first>=S && it->first<S+0x2000) || (it->first>=TBL && it->first<TBL+0x400) || it->first==H || it->first==H+4) it=ram.erase(it); else ++it; }
    a->on_frame(); before.insert(before.end(),said.begin(),said.end()); said=before; }
  // Results after a win (addendum 92): the queue's showing record is built into its words.
  { const uint32_t R=0x09aee89c, TPL=0x09698750, Q=0x0960dea0, ITEMS=0x09a82638, ICNT=0x09a82628, INAMES=0x09a8cdc8;
    const uint32_t SKILLS=0x09a707b8, SCNT=0x09a707a8, SNAMES=0x09a78608, FNH=0x09aee8c0, FNT=0x09698fa0, JH=0x09aee8d0, JT=0x096996e0;
    const uint32_t GEAR=0x09a99e00, GCNT=0x09a99df0, GNAMES=0x09aabe5c, SUM=0x08b99000, SUMT=0x09acb7d4, SUMN=0x09ace128;
    auto table=[&](uint32_t at,const std::vector<std::u16string>& ls){ uint32_t nl=(uint32_t)ls.size(); ram[at]=nl; uint32_t off=1+nl;
      for(uint32_t i=0;i<nl;i++){ ram[at+2+2*i]=off; uint32_t a2=at+2*off; ram[a2]=2*(uint32_t)(ls[i].size()+1); for(size_t c=0;c<ls[i].size();c++) ram[a2+2+2*(uint32_t)c]=ls[i][c]; ram[a2+2+2*(uint32_t)ls[i].size()]=0; off+=2+(uint32_t)ls[i].size(); } };
    std::vector<std::u16string> tl(39,u"-");
    tl[3]=u"Learned \x10\x8141\xff81\x19\x1b!"; tl[7]=u"\x10\x8641\xff01\x1a\x13\x13\x1b created!"; tl[8]=u"Received \x10\x8141\xff01\x13\x13 AP\x1b.";
    tl[11]=u"Obtained \x10\x8641\xff01\x13\x13 gil\x1b."; tl[12]=u"Received \x10\x8141\xff81\x13\x13 PP\x1b."; tl[13]=u"Charging \x1d...";
    tl[16]=u"Obtained material for \x1e\x1601: \x10\x8641\xff01\x1a\x1b"; tl[21]=u"Obtained material for \x1e\x1601: \x10\x8641\xff01\x18\x1b";
    tl[28]=u"\xd7"; tl[29]=u"Bonus:"; tl[30]=u"\x13 obtained \x13 EXP."; tl[0]=u"\x10\x8641\xff01Level increased by \x13! (\x13\x2192\x13)";
    tl[1]=u"Basic stats up!"; tl[2]=u"\x10\x8141\xff81" u"Accessory Slots\x1b increased by \x13."; tl[4]=u"Learned \x10\x8141\xff81\x13\x1b abilities!";
    tl[34]=u"\x13 and power of \x13 produced \x10\x8141\xff81\x13\x1b.";
    table(TPL,tl);
    std::vector<std::u16string> items(330,u"?"); items[326]=u"Flash's Desire"; table(INAMES,items);
    table(SNAMES,{u"TEST_00",u"Ground Evasion",u"Midair Evasion"}); table(FNT,{u"Warrior of Light",u"Garland",u"Lightning"}); table(JT,{u"Freelancer",u"Warrior",u"Monk",u"Thief"});
    table(GNAMES,{u"Bronze Sword",u"Iron Sword"}); table(SUMN,{u"Auto Berserk",u"Ifrit"});
    ram[0x089D72BC]=ITEMS; ram[0x089D72B8]=ICNT; ram[ICNT+8]=590; for(uint32_t i=0;i<590;i++){ ram[ITEMS+0x44*i]=i; ram[ITEMS+0x44*i+2]=i; }
    ram[0x09B49118]=601; ram[0x09B4911C]=INAMES;
    ram[0x089D7294]=SKILLS; ram[0x089D7290]=SCNT; ram[SCNT+8]=3; for(uint32_t i=0;i<3;i++){ ram[SKILLS+0x28*i]=256+i; ram[SKILLS+0x28*i+2]=i; }
    ram[0x09B49108]=3; ram[0x09B4910C]=SNAMES;
    ram[0x089D740C]=GEAR; ram[0x089D7408]=GCNT; ram[GCNT+8]=2; ram[GEAR]=0; ram[GEAR+2]=0; ram[GEAR+0x68]=5; ram[GEAR+0x6A]=1;
    ram[0x09B4E828]=2; ram[0x09B4E82C]=GNAMES;
    ram[0x089D773C]=SUM; ram[SUM+0x14]=SUMT; ram[SUMT+4]=1; ram[SUMT+8]=7; ram[SUMT+0xC]=1; ram[SUM+0x18]=2; ram[SUM+0x1C]=SUMN;
    for(uint32_t i=0;i<35;i++) ram[0x089CC020+4*i]=i==0?0xFFFFFFFFu:(i==31?2:0);
    ram[FNH]=3; ram[FNH+4]=FNT; ram[JH]=4; ram[JH+4]=JT;
    auto rec=[&](int i){ return Q+0x24+0x40*(uint32_t)i; };
    auto put=[&](int i,uint32_t state,uint32_t kind,uint32_t v,uint32_t x,uint32_t drawn){ uint32_t r=rec(i); ram[r]=0xdde32f01; ram[r+4]=state; ram[r+0xC]=kind; ram[r+0x10]=v; ram[r+0x14]=x;
      ram[r+0x28]=drawn; ram[r+0x30]=R+0x14; ram[r+0x34]=FNH; ram[r+0x38]=JH; };
    ram[0x089D6854]=R; ram[R+0x14]=39; ram[R+0x18]=TPL;
    size_t k=said.size(); put(0,2,9,326,1,0x08bf2c94); a->on_frame(); CHECK(said.size()==k,"results: no queue yet, silent");
    ram[R+0x68]=Q; a->on_frame(); CHECK(said.back()=="Flash's Desire x1 created!","results: item created with its count");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"results: spoken once");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Flash's Desire x1 created!","results: Where Am I repeats it");
    put(0,0,0xFFFFFFFFu,0,0,0); put(1,2,20,1,0,0x08bf2cec); a->on_frame(); CHECK(said.back()=="Received 1 AP.","results: AP");
    put(1,0,0xFFFFFFFFu,0,0,0); put(2,2,24,14,1,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Obtained Bonus: 14 gil.","results: gil, with the bonus mark");
    put(2,1,24,14,1,0x08bf2c00); put(3,2,25,10,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Received 10 PP.","results: PP, a waiting record skipped");
    put(3,2,25,10,0,0x08bf2cec); a->on_frame(); CHECK(said.back()=="Received 10 PP." && said.size()==k+4+1,"results: a new drawing speaks again");
    put(3,0,0,0,0,0); put(2,0,0,0,0,0); k=said.size(); a->on_frame(); CHECK(said.size()==k,"results: none showing, silent");
    put(4,2,9,326,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Flash's Desire created!","results: no count, no times sign");
    put(4,2,31,31,241,0x08bf2cec); a->on_frame(); CHECK(said.back()=="Lightning obtained 241 EXP.","results: a fighter's EXP");
    put(4,2,23,257,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Learned Ground Evasion!","results: an ability by its number");
    put(4,2,11,326,0,0x08bf2cec); a->on_frame(); CHECK(said.back()=="Obtained material for: Flash's Desire","results: material, its icon left out");
    put(4,2,10,5,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Obtained material for: Iron Sword","results: equipment by its number");
    put(4,2,26,7,0,0x08bf2cec); a->on_frame(); CHECK(said.back()=="Charging Ifrit...","results: a summon by its number");
    put(4,2,2,2,0,0x08bf2c94); ram[rec(4)+0x18]=1; ram[rec(4)+0x14]=3; a->on_frame(); CHECK(said.back()=="Monk and power of Thief produced Warrior.","results: three jobs");
    k=said.size(); put(4,2,9,999,1,0x08bf2cec); a->on_frame(); CHECK(said.size()==k,"results: an unknown item stays silent");
    put(4,2,33,1,1,0x08bf2c94); a->on_frame(); CHECK(said.size()==k,"results: a kind past the table stays silent");
    put(4,2,20,1,0,0x08bf2cec); ram[rec(4)+0x30]=0x09aee8b4; a->on_frame(); CHECK(said.size()==k,"results: a record of another table stays silent");
    ram[0x09aee8f0]=39; ram[0x09aee8f4]=TPL; ram[rec(4)+0x30]=0x09aee8f0; ram[rec(4)+0x28]=0x08bf2d00; a->on_frame(); CHECK(said.size()==k,"results: a record naming a copy of the table stays silent");
    ram[0x09aee8f0]=0; ram[0x09aee8f4]=0;
    ram[rec(4)+0x30]=R+0x14; ram[R+0x14]=38; a->on_frame(); CHECK(said.size()==k,"results: a line table of another size stays silent");
    ram[R+0x14]=39; a->on_frame(); CHECK(said.back()=="Received 1 AP.","results: speaks once the table checks out");
    put(4,2,20,-5,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Received -5 AP.","results: a value read signed");
    // The growth lines in the corner (level ups and the like) beside the banners.
    { const uint32_t C=0x0960d7d0; auto ob=[&](int i){ return C+0x1C+0x44*(uint32_t)i; };
      auto gput=[&](int i,uint32_t line,uint32_t v,uint32_t w,uint32_t drawn){ uint32_t o=ob(i); ram[o]=0x000b0201; ram[o+8]=line; ram[o+0xC]=v; ram[o+0x10]=w;
        ram[o+0x28]=drawn; ram[o+0x38]=R+0x14; ram[o+0x3C]=C+0xC; };
      put(4,0,0,0,0,0); ram[C]=0x1efe0001; for(int i=0;i<9;i++) gput(i,0xFFFFFFFFu,0,0,0);
      k=said.size(); gput(1,0,1,2,0x08bf55d4); a->on_frame(); CHECK(said.size()==k,"growth: no block yet, silent");
      ram[R+0x64]=C; a->on_frame(); CHECK(said.back()=="Level increased by 1! (1 to 2)","growth: level up with the old and new level");
      k=said.size(); a->on_frame(); CHECK(said.size()==k,"growth: spoken once");
      gput(0,1,0,0,0x08bf5630); a->on_frame(); CHECK(said.back()=="Basic stats up!" && said.size()==k+1,"growth: the next line alone");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Level increased by 1! (1 to 2) Basic stats up!","growth: Where Am I in the order they came up");
      put(4,2,20,1,0,0x08bf2c94); a->on_frame(); CHECK(said.back()=="Received 1 AP.","growth: a banner beside them");
      a->command(oga::Command::WhereAmI); CHECK(said.back()=="Received 1 AP. Level increased by 1! (1 to 2) Basic stats up!","growth: Where Am I gives the banner first");
      put(4,0,0,0,0,0);
      gput(2,2,1,0,0x08bf5700); a->on_frame(); CHECK(said.back()=="Accessory Slots increased by 1.","growth: accessory slots");
      gput(3,3,257,0,0x08bf5750); a->on_frame(); CHECK(said.back()=="Learned Ground Evasion!","growth: an ability learned");
      gput(4,4,3,0,0x08bf57a0); a->on_frame(); CHECK(said.back()=="Learned 3 abilities!","growth: abilities learned");
      { size_t k2=said.size(); gput(4,4,3,0,0); a->on_frame(); CHECK(said.size()==k2,"growth: a line taken down stays silent"); }
      gput(5,0,3,5,0x08bf57f0); a->on_frame(); CHECK(said.back()=="Level increased by 2! (3 to 5)","growth: the gain is the difference");
      gput(5,0,3,5,0x08bf5840); a->on_frame(); { size_t k2=said.size(); gput(5,0,3,5,0x08bf5890); a->on_frame(); CHECK(said.back()=="Level increased by 2! (3 to 5)" && said.size()==k2+1,"growth: a new drawing speaks again"); }
      for(int i=0;i<6;i++) gput(i,0xFFFFFFFFu,0,0,0); a->on_frame();
      k=said.size(); gput(6,5,1,0,0x08bf58a0); a->on_frame(); CHECK(said.size()==k,"growth: a line past the five stays silent");
      gput(6,1,0,0,0); a->on_frame(); CHECK(said.size()==k,"growth: not drawn, silent");
      gput(6,1,0,0,0x08bf58e0); ram[ob(6)+0x38]=0x09aee8b4; a->on_frame(); CHECK(said.size()==k,"growth: another line handle, silent");
      ram[ob(6)+0x38]=R+0x14; ram[ob(6)+0x3C]=C+0x10; a->on_frame(); CHECK(said.size()==k,"growth: another block, silent");
      ram[ob(6)+0x3C]=C+0xC; ram[ob(6)]=0x000b0200; a->on_frame(); CHECK(said.size()==k,"growth: an object not in use, silent");
      ram[ob(6)]=0x000b0201; ram[C]=0x1efe0000; a->on_frame(); CHECK(said.size()==k,"growth: a block not in use, silent");
      ram[C]=0x1efe0001; a->on_frame(); CHECK(said.back()=="Basic stats up!" && said.size()==k+1,"growth: speaks once all checks pass");
      gput(6,0xFFFFFFFFu,0,0,0); a->on_frame(); ram[R+0x14]=38; k=said.size(); gput(7,2,2,0,0x08bf5930); a->on_frame(); CHECK(said.size()==k,"growth: a line table of another size, silent");
      ram[R+0x14]=39; a->on_frame(); CHECK(said.size()==k+1 && said.back()=="Accessory Slots increased by 2.","growth: heard once the table checks out");
      // Lines that come up together are all heard through the speech queue.
      for(int i=0;i<9;i++) gput(i,0xFFFFFFFFu,0,0,0); a->on_frame();
      { oga::AnnounceConfig cfg{}; cfg.host_reports_done=false;
        oga::AnnounceSink sink{}; sink.speak=qspk; oga::AnnounceQueue* AQ=oga::announce_create(sink,cfg);
        h.announce_q=AQ; h.now_ms=0; qsaid.clear();
        gput(0,0,4,5,0x08bf6000); gput(1,1,0,0,0x08bf6050); gput(2,2,1,0,0x08bf60a0);
        for(int i=0;i<400;i++){ h.now_ms+=16; a->on_frame(); oga::announce_tick(AQ,h.now_ms); }
        auto qh=[&](const char*t){ for(auto&x:qsaid) if(x==t) return true; return false; };
        CHECK(qh("Level increased by 1! (4 to 5)") && qh("Basic stats up!") && qh("Accessory Slots increased by 1."),"growth: lines up together are all heard");
        h.announce_q=nullptr; oga::announce_destroy(AQ); }
      ram[R+0x64]=0; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Level increased")==std::string::npos,"growth: gone, Where Am I leaves them out");
      for(auto it=ram.begin(); it!=ram.end();){ it=(it->first>=C && it->first<C+0x2A0)?ram.erase(it):std::next(it); } }
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=ad==0x089D6854||ad==0x089D72BC||ad==0x089D72B8||ad==0x089D7294||ad==0x089D7290||ad==0x089D740C||ad==0x089D7408||ad==0x089D773C||(ad>=0x089CC020&&ad<0x089CC0B0)||(ad>=0x09B49108&&ad<0x09B49120)||ad==0x09B4E828||ad==0x09B4E82C||(ad>=Q&&ad<Q+0x2100)||(ad>=R&&ad<R+0x80);
      it=drop?ram.erase(it):std::next(it); }
    a->on_frame(); }
  // Options (start menu > Options; addendum 107): the widget at a fixed address, the overlay's
  // row records and extra entries, the values being edited and the widget's UTF-16 text table.
  { const uint32_t O=0x096B216C, RP=0x089D76D8, HDR=0x09AC48EC, TBL=0x096F27C0, HOLD=0x096F2000, FW=0x08BCCCC0;
    auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
    uint32_t off=0x40; ram[TBL]=50;
    auto msg=[&](int m,std::vector<uint32_t> u){ ram[TBL+2+2*m]=off; uint32_t ad=TBL+2*off; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; off+=(uint32_t)u.size()+2; };
    auto txt=[](const char* t){ std::vector<uint32_t> u; for(;*t;t++) u.push_back((uint8_t)*t); return u; };
    auto cat=[](std::vector<uint32_t> x,std::vector<uint32_t> y){ x.insert(x.end(),y.begin(),y.end()); return x; };
    std::vector<uint32_t> colour={0x10,0x0001,0x0002};
    msg(6,txt("Return all settings\nto their defaults?"));
    msg(20,txt("Battle Style"));
    msg(21,cat(cat(cat(txt("Set method of battling.\n"),colour),txt("Action-style: Freely control\ncharacter\n")),cat(colour,txt("RPG Mode: Control character through a list of commands"))));
    msg(22,txt("Story Mode CPU Strength"));
    { std::vector<uint32_t> u=txt("Set CPU strength in Story Mode with"); u.push_back(0x1e); u.push_back(0x2801); u.push_back(0x1e); u.push_back(0x2901); u.push_back('.'); msg(23,u); }
    msg(24,txt("Battle Voices")); msg(25,txt("Data Install"));
    { std::vector<uint32_t> u=txt("Install data. Select with"); u.push_back(0x1e); u.push_back(0x2a01); u.push_back(0x1e); u.push_back(0x2b01); u.push_back('.'); msg(26,u); }
    msg(27,txt("Battle Tutorials")); msg(28,txt("You may view old battle tutorials."));
    msg(30,txt("Weak")); msg(31,txt("Normal")); msg(32,txt("Strong")); msg(33,txt("Off")); msg(34,txt("On"));
    msg(35,txt("1: Bravery Attacks")); msg(36,txt("2: EX Mode")); msg(37,txt("3: Assists")); msg(38,txt("4: Ground Evasion"));
    msg(40,txt("Action-style")); msg(41,txt("RPG Mode"));
    // The rows: { row, id, kind, listed, label, values, help }.
    auto row=[&](uint32_t i,uint32_t id,uint32_t kind,uint32_t listed,uint32_t label,std::vector<uint32_t> vals,uint32_t help){
      uint32_t r=HDR+8+28*i; ram[r]=i; ram[r+1]=id; ram[r+3]=kind; ram[r+5]=listed; ram[r+8]=label;
      for(uint32_t k=0;k<8;k++) ram[r+0xA+2*k]=k<vals.size()?vals[k]:0xFFFF; ram[r+0x1A]=help; };
    row(0,0,1,1,20,{},21); row(1,2,0xFF,1,22,{30,31,32},23); row(2,3,0xFF,0,24,{33,34},24); row(3,4,4,1,25,{},26); row(4,5,0,1,27,{},28);
    const uint32_t END=HDR+8+28*5;
    auto extra=[&](uint32_t i,uint32_t line,uint32_t flag,uint32_t kind){ uint32_t e=END+8*i; ram[e]=line; ram[e+2]=flag; ram[e+4]=kind; };
    extra(0,35,0x24E,0); extra(1,36,0x24F,0); extra(2,37,0x250,0); extra(3,38,0x251,0); extra(4,40,0xFFFF,1); extra(5,41,0xFFFF,1); extra(6,33,6,4); extra(7,34,6,4);
    ram[HDR+2]=5; ram[HDR+4]=8; ram[RP]=HDR; ram[RP+4]=HDR+8; ram[RP+8]=END;
    ram[0x089D726C]=FW; ram[FW+4*(0x24E>>5)]=(1u<<(0x24E&31))|(1u<<(0x24F&31))|(1u<<(0x251&31));
    auto up=[&](){ ram[O]=8; ram[O+0xC]=3; ram[O+0x18]=5; ram[O+0x2C]=O; ram[O+0x4C]=TBL; ram[O+0x50]=HOLD; ram[HOLD+4]=TBL; ram[O+0x204]=0x089E0AC0; ram[O+0x484]=0x10; };
    const std::string STYLE_HELP="Set method of battling. Action-style: Freely control character. RPG Mode: Control character through a list of commands.";
    k=said.size(); up(); ram[O+4]=0; ram[O+0x208]=0; ram[O+0x20A]=1; a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="Options. Battle Style: Action-style. "+STYLE_HELP,"options: arrival says the row, its value and its help");
    a->on_frame(); CHECK(said.size()==k+1,"options: no repeat");
    ram[O+0x208]=1; a->on_frame(); CHECK(said.back()=="RPG Mode","options: a kind's value moves");
    ram[O+4]=1; a->on_frame(); CHECK(said.back()=="Story Mode CPU Strength: Normal. Set CPU strength in Story Mode with Up Down.","options: a new row with Up and Down icons");
    ram[O+0x20A]=2; a->on_frame(); CHECK(said.back()=="Strong","options: Right says the value alone");
    k=said.size(); ram[O+0x20A]=7; a->on_frame(); CHECK(said.size()==k,"options: a value past the list, silent");
    ram[O+0x20A]=2; a->on_frame(); CHECK(said.back()=="Strong","options: the value again");
    ram[O+4]=2; a->on_frame(); CHECK(said.back()=="Data Install: unavailable. Install data. Select with Left Right.","options: the hidden row is skipped and a grey row is unavailable");
    ram[FW]=1u<<6; a->on_frame(); CHECK(said.back()=="Off","options: its flag set, the value");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Options. Data Install: Off, 3 of 4. Install data. Select with Left Right.","options: Where Am I gives the place");
    ram[O+4]=3; ram[O+0x20D]=0; a->on_frame(); CHECK(said.back()=="Battle Tutorials: 1: Bravery Attacks. You may view old battle tutorials.","options: the tutorials row");
    ram[O+0x20D]=2; a->on_frame(); CHECK(said.back()=="4: Ground Evasion","options: a tutorial whose flag is clear is passed over");
    k=said.size(); ram[O+0x20D]=3; a->on_frame(); CHECK(said.size()==k,"options: a pick past the tutorials on offer, silent");
    ram[O+0x20D]=1; a->on_frame(); CHECK(said.back()=="2: EX Mode","options: tutorial 2");
    // The defaults box.
    const uint32_t B=O-0x2C;
    ram[O+4]=1; a->on_frame(); k=said.size();
    ram[B]=9; ram[B+4]=1; ram[B+0xC]=1; ram[O+0xB0]=0x09A00000; ram[O+0x484]=0x12; a->on_frame();
    CHECK(said.size()==k+1&&said.back()=="Return all settings to their defaults? No.","options: the box with its question");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Return all settings to their defaults? No.","options: Where Am I on the box");
    k=said.size(); ram[B+4]=0; a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Yes","options: the box's choice moves");
    ram[B+4]=1; a->on_frame(); CHECK(said.back()=="No","options: back to No");
    ram[O+0x484]=0x10; ram[O+0xB0]=0; ram[O+0x20A]=1; k=said.size(); run(23); CHECK(said.size()==k,"options: the row waits after the box goes");
    a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Story Mode CPU Strength: Normal.","options: then the row without its help");
    k=said.size(); run(3); CHECK(said.size()==k,"options: the box's widget left behind, silent");
    ram[O+0x484]=0x12; ram[O+0xB0]=0; a->on_frame(); CHECK(said.size()==k,"options: no box node, no box");
    ram[O+0x484]=0x10;
    // Cross on Battle Tutorials: that tutorial's picture pages (addendum 108).
    { const uint32_t TT=0x09AC53E4, TH=0x09AC53D4;
      auto rec=[&](uint32_t i,uint32_t key,uint32_t kind,uint32_t flag,int p0,int p1,int p2){ uint32_t e=TT+16*i; ram[e]=key; ram[e+2]=kind; ram[e+4]=0xFFFF; ram[e+6]=flag; ram[e+8]=(uint16_t)p0; ram[e+10]=(uint16_t)p1; ram[e+12]=(uint16_t)p2; };
      rec(0,0x39,5,0x24E,36,57,58); rec(1,0x47,0,0x24E,1,2,3); rec(2,2,0,0x24F,5,6,-1); rec(3,0x4A,0,0x251,8,-1,-1);
      ram[0x089D77FC]=TT; ram[0x089D77F8]=TH; ram[TH+8]=4;
      const std::string P1="Bravery attacks: use Circle to steal bravery! Pressing Circle will steal your opponent's bravery (attack strength)! Beware! Circle attacks won't take away any HP!";
      const std::string P2="HP attacks: use Square to deal damage! Deal HP damage equivalent to your bravery! Hit with Square!";
      const std::string P3="Boost strength with a Bravery Break! Knock your opponent's bravery to 0 to give yours a boost! Grab bravery with Circle, then deal damage with Square!";
      const std::string P8="Whiz around with Quickmove! Press Triangle when you see a Quickmove indicator! This will send you speeding across the stage!";
      ram[O+4]=3; ram[O+0x20D]=0; a->on_frame();
      k=said.size(); ram[O+0x484]=0x50; ram[O+0x490]=0; ram[O+0x494]=3; a->on_frame();
      CHECK(said.size()==k+1&&said.back()==P1+" Page 1 of 3. Cross for next.","options: a tutorial's first page");
      a->on_frame(); CHECK(said.size()==k+1,"options: the page said once");
      ram[O+0x490]=1; a->on_frame(); CHECK(said.back()==P2+" Page 2 of 3. Cross for next, Circle to go back.","options: the next page, with Circle back");
      ram[O+0x490]=2; a->on_frame(); CHECK(said.back()==P3+" Page 3 of 3. Cross to close, Circle to go back.","options: the last page closes on Cross");
      a->command(oga::Command::WhereAmI); CHECK(said.back()==P3+" Page 3 of 3. Cross to close, Circle to go back.","options: Where Am I on a page");
      ram[O+0x484]=0x10; a->on_frame(); CHECK(said.back()=="Battle Tutorials: 1: Bravery Attacks.","options: closed, the row again");
      ram[O+0x20D]=2; a->on_frame(); ram[O+0x484]=0x50; ram[O+0x490]=0; ram[O+0x494]=1; a->on_frame();
      CHECK(said.back()==P8+" Cross to close.","options: a one-page tutorial");
      ram[O+0x484]=0x10; a->on_frame(); ram[O+0x20D]=1; a->on_frame();
      ram[O+0x484]=0x50; ram[O+0x490]=1; ram[O+0x494]=2; a->on_frame(); CHECK(said.back().rfind("The ultimate technique: EX Burst!",0)==0,"options: tutorial 2's second picture");
      ram[O+0x484]=0x10; a->on_frame(); ram[O+0x20D]=0; a->on_frame();
      // A page that can't be matched to its record stays silent, and Where Am I gives the row.
      auto badPage=[&](const char* what,uint32_t ad,uint32_t v,uint32_t page,uint32_t pages){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size();
        ram[O+0x484]=0x50; ram[O+0x490]=page; ram[O+0x494]=pages; a->on_frame(); bool quiet=said.size()==k2;
        a->command(oga::Command::WhereAmI); bool row=said.back().rfind("Options. Battle Tutorials: 1:",0)==0;
        CHECK(quiet&&row,what); ram[ad]=old; ram[O+0x484]=0x10; a->on_frame(); };
      badPage("options page: count differs from the pictures",TH+8,4,0,2);
      badPage("options page: past the last page",TH+8,4,3,3);
      badPage("options page: a lesson set's record taken too",TT+2,0,0,3);
      badPage("options page: a picture out of range",TT+16+12,64,0,3);
      badPage("options page: no records",TH+8,0,0,3);
      badPage("options page: four pages",TH+8,4,0,4);
      ram[O+0x484]=0x51; ram[O+0x490]=0; ram[O+0x494]=3; k=said.size(); a->on_frame(); CHECK(said.size()==k,"options page: another state, silent");
      ram[O+0x484]=0x10; a->on_frame();
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=TT&&ad<TT+64)||ad==TH+8||ad==0x089D77FC||ad==0x089D77F8||ad==O+0x490||ad==O+0x494;
        it=drop?ram.erase(it):std::next(it); }
      ram[O+4]=1; a->on_frame(); }
    // Data Management's Save and Delete screens (addendum 109): the request block and O + 0x484 0x210.
    { const uint32_t SD=0x08BAEF18u, LIST=0x08BAED38u;
      auto put=[](uint32_t ad,const char*s){ size_t i=0; for(;s[i];i++) ram[ad+i]=(uint8_t)s[i]; ram[ad+i]=0; };
      auto say=[&](oga::Command c){ a->command(c); return said.back(); };
      using C=oga::Command;
      const std::string KEYS=" Up and Down choose a slot, Cross saves there, Circle goes back.";
      const std::string DKEYS=" Up and Down choose a save, Cross deletes it, Circle goes back.";
      const std::string SAVING="Saving. Circle goes back when it's done.", DELETING="Deleting. Circle goes back when it's done.";
      const std::string UNSURE="Not sure which slot is chosen. Up to the top finds it.";
      auto names=[&](){ for(int i=0;i<20;i++){ char b[16]; snprintf(b,sizeof b,"GameData%02d",i); put(LIST+20*i,b); } put(LIST+400,""); };
      auto save=[&](uint32_t focus){ ram[SD]=0x600; put(SD+0x3C,"ULUS10566"); ram[SD+0x30]=5; put(SD+0x4C,"GameData00"); ram[SD+0x1C]=0; ram[SD+0x60]=LIST; ram[SD+0x5C8]=focus; names(); ram[O+0x484]=0x210; };
      auto del=[&](){ ram[SD]=0x600; put(SD+0x3C,"ULUS10566"); ram[SD+0x30]=7; put(SD+0x4C,"GameData*"); ram[SD+0x1C]=0; ram[SD+0x5C8]=0; ram[O+0x484]=0x210; };
      auto close=[&](){ ram[O+0x484]=0x10; a->on_frame(); };
      h.list_saves=lsaves; g_dirs="ULUS10566GameData00\n";
      ram[O+4]=1; a->on_frame();
      k=said.size(); save(0); a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Save. Slot 1 of 20, your save."+KEYS,"save: arrival on the slot named");
      a->on_frame(); CHECK(said.size()==k+1,"save: said once");
      CHECK(say(C::WhereAmI)=="Save. Slot 1 of 20, your save."+KEYS,"save: Where Am I");
      k=said.size(); run(35); a->command(C::MenuNext); CHECK(said.size()==k,"save: Down while it fades, silent");
      a->on_frame(); CHECK(say(C::MenuNext)==UNSURE,"save: Down at the fade's edge, not sure");
      CHECK(say(C::MenuPrev)==UNSURE,"save: Up at the edge, still not sure");
      run(2); CHECK(say(C::MenuPrev)==UNSURE,"save: Up at 39 frames, still the edge");
      run(2); CHECK(say(C::MenuPrev)=="Slot 1 of 20, your save.","save: Up after the edge settles it");
      CHECK(say(C::MenuPrev)=="Slot 1 of 20, your save.","save: Up stops at the first slot");
      CHECK(say(C::MenuNext)=="Slot 2 of 20, empty.","save: Down to an empty slot");
      k=said.size(); a->command(C::MenuLeft); CHECK(said.size()==k,"save: Left on the list, silent");
      a->command(C::OskType);
      CHECK(said.back()==SAVING,"save: an empty slot saves at once");
      CHECK(say(C::WhereAmI)==SAVING,"save: Where Am I while saving");
      k=said.size(); a->command(C::MenuNext); CHECK(said.size()==k,"save: Down while saving, silent");
      close(); CHECK(said.back()=="Saved.","save: closed after a save");
      // The overwrite question.
      g_dirs="ULUS10566GameData00\nULUS10566GameData01\n"; save(0); a->on_frame(); run(42);
      CHECK(say(C::OskType)=="Do you want to overwrite the data? No","save: Cross on a save asks on No");
      CHECK(say(C::MenuRight)=="No","save: Right stays on No");
      CHECK(say(C::MenuLeft)=="Yes","save: Left to Yes");
      CHECK(say(C::WhereAmI)=="Do you want to overwrite the data? Yes","save: Where Am I on the question");
      k=said.size(); a->command(C::MenuNext); CHECK(said.size()==k,"save: Down on the question, silent");
      CHECK(say(C::OskDelete)=="Slot 1 of 20, your save.","save: Circle back to the list");
      CHECK(say(C::OskType)=="Do you want to overwrite the data? No","save: the question opens on No again");
      CHECK(say(C::OskType)=="Slot 1 of 20, your save.","save: Cross on No, back to the list");
      CHECK(say(C::MenuNext)=="Slot 2 of 20, your save.","save: slot 2 has a save now");
      say(C::OskType); say(C::MenuLeft); CHECK(say(C::OskType)==SAVING,"save: Yes saves");
      close(); CHECK(said.back()=="Saved.","save: overwritten");
      // Cross at the fade's edge may or may not be taken.
      save(0); a->on_frame(); run(38); k=said.size(); a->command(C::OskType);
      CHECK(said.size()==k&&say(C::WhereAmI)=="Not sure which screen is up. Circle goes back.","save: Cross at the fade's edge, not sure"); close();
      // The game's own box on top speaks; the screen is said again once the box is gone.
      { const uint32_t MD=0x08B84B54u;
        save(7); a->on_frame(); run(42); CHECK(say(C::OskType)==SAVING,"save: Cross on the first empty slot");
        ram[MD]=0x2C4; ram[MD+0x34]=1; put(MD+0x3C,"Saving."); ram[MD+0x23C]=0x80; ram[MD+0x240]=0; a->on_frame();
        CHECK(said.back()=="Saving.","save: the game's box on top speaks, not Saved.");
        ram[MD+0x240]=1; a->on_frame(); CHECK(said.back()=="Save. Slot 3 of 20, empty."+KEYS,"save: the screen again once the box is gone");
        close(); for(uint32_t i=0;i<0x2C4;i++) ram.erase(MD+i); a->on_frame(); }
      // Circle on the list: the result reads 1 and the game's own box follows; nothing is said.
      save(0); a->on_frame(); run(42); k=said.size(); ram[SD+0x1C]=1; a->on_frame(); close(); CHECK(said.size()==k,"save: Circle on the list, silent");
      // A save the result does not bless says nothing.
      save(0); a->on_frame(); run(42); say(C::MenuNext); say(C::MenuNext); say(C::OskType); k=said.size(); ram[SD+0x1C]=1; a->on_frame(); close();
      CHECK(said.size()==k,"save: closed with another result, not saved");
      // The start rules.
      save(2); a->on_frame(); CHECK(said.back()=="Save. Slot 20 of 20, empty."+KEYS,"save: the last slot"); run(42);
      CHECK(say(C::MenuNext)=="Slot 20 of 20, empty.","save: Down stops at the last slot"); close();
      save(7); a->on_frame(); CHECK(said.back()=="Save. Slot 3 of 20, empty."+KEYS,"save: the first empty slot"); close();
      save(6); a->on_frame(); CHECK(said.back()=="Save. Slot 2 of 20, your save."+KEYS,"save: the last slot with a save"); close();
      save(5); a->on_frame(); CHECK(said.back()=="Save. Slot 1 of 20, your save."+KEYS,"save: the first slot with a save"); close();
      save(8); a->on_frame(); CHECK(said.back()=="Save. Slot 20 of 20, empty."+KEYS,"save: the last empty slot"); close();
      save(0); put(LIST,"GameData05"); put(LIST+20,"GameData06"); put(LIST+40,"GameData00"); put(LIST+60,""); a->on_frame();
      CHECK(said.back()=="Save. Slot 3 of 3, your save."+KEYS,"save: the slot named, wherever it is in the list"); close();
      save(3); a->on_frame(); CHECK(said.back()=="Save. "+UNSURE+KEYS,"save: the latest save is the card's to know"); run(42);
      k=said.size(); a->command(C::OskType); CHECK(said.size()==k,"save: Cross while not sure, silent");
      CHECK(say(C::WhereAmI)=="Not sure which screen is up. Circle goes back.","save: not sure which screen");
      a->command(C::OskDelete); CHECK(say(C::WhereAmI)=="Save. "+UNSURE+KEYS,"save: Circle back to the list, still not sure");
      for(int i=0;i<18;i++) a->command(C::MenuPrev);
      CHECK(said.back()==UNSURE,"save: 18 Ups from anywhere in 20, not sure yet");
      CHECK(say(C::MenuPrev)=="Slot 1 of 20, your save.","save: the 19th Up settles it"); close();
      // A held Up or Down repeats: the cursor is somewhere between where it was and that end.
      h.player_pad=ppad; save(0); a->on_frame(); run(42);
      say(C::MenuNext); g_padHeld=1u<<7; run(27); CHECK(say(C::WhereAmI)=="Save. Slot 2 of 20, your save."+KEYS,"save: held 27 frames, still known");
      a->on_frame(); CHECK(say(C::WhereAmI)=="Save. "+UNSURE+KEYS,"save: held 28 frames, not sure");
      g_padHeld=0; run(2); CHECK(say(C::MenuPrev)==UNSURE,"save: one Up after the hold, not sure");
      for(int i=0;i<17;i++) a->command(C::MenuPrev);
      CHECK(say(C::MenuPrev)=="Slot 1 of 20, your save.","save: Up to the top settles it");
      say(C::MenuNext); g_padHeld=(1u<<6)|(1u<<7); run(42); CHECK(say(C::WhereAmI)=="Save. Slot 2 of 20, your save."+KEYS,"save: both held, no repeat");
      g_padHeld=0; say(C::MenuPrev);
      g_padHeld=1u<<6; run(42); CHECK(say(C::WhereAmI)=="Save. Slot 1 of 20, your save."+KEYS,"save: Up held from the top stays on top");
      g_padHeld=0; h.player_pad=nullptr; close();
      // What can't be known: no host list, a list that can't be read.
      h.list_saves=nullptr; save(0); a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: no host list, no slots");
      run(42); k=said.size(); a->command(C::MenuNext); a->command(C::OskType); CHECK(said.size()==k,"save: no host list, the pad says nothing"); close();
      h.list_saves=lsaves; save(0); ram[SD+0x60]=0x0A000000u; a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: list outside RAM"); close();
      save(0); put(LIST,""); a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: an empty list"); close();
      save(0); put(LIST+20,"Game 01"); a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: a name with a space"); close();
      g_dirs="ULUS10566GameData00"; save(0); a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: a folder not ended"); close();
      g_dirsFull=1; save(0); a->on_frame(); CHECK(said.back()=="Save. Cross saves, Circle goes back.","save: a folder list too long"); close(); g_dirsFull=0;
      g_dirs="ULUS10566GameData00\n";
      // The witness: each piece missing, silent.
      auto off=[&](const char* what,std::function<void()> f){ save(0); f(); size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2;
        a->command(C::WhereAmI); CHECK(quiet&&said.back().rfind("Save.",0)!=0,what); ram[O+0x484]=0x10; for(uint32_t i=0;i<16;i++) ram.erase(SD+0x3C+i); a->on_frame(); };
      off("save: Options state 0x10",[&](){ ram[O+0x484]=0x10; });
      off("save: Options state 0x212",[&](){ ram[O+0x484]=0x212; });
      off("save: other request size",[&](){ ram[SD]=0x5FC; });
      off("save: the other game's code",[&](){ put(SD+0x3C,"ULUS10437"); });
      off("save: answered",[&](){ ram[SD+0x1C]=1; });
      off("save: another slot named",[&](){ put(SD+0x4C,"GameData01"); });
      off("save: list load",[&](){ ram[SD+0x30]=4; });
      off("delete: one name",[&](){ ram[SD+0x30]=7; });
      off("save: sizes",[&](){ ram[SD+0x30]=8; put(SD+0x4C,"GameData*"); });
      off("save: no Options widget",[&](){ ram[O]=9; });
      ram[O]=8;
      // Delete: every folder on the card, in the emulator's order.
      g_dirs="ULUS10566GameData01\nULUS10437GameData00\nULJM05000DATA\nULUS10566GameData00\n";
      k=said.size(); del(); a->on_frame();
      CHECK(said.size()==k+1&&said.back()=="Delete. 1 of 4: another game's save, ULJM05000DATA."+DKEYS,"delete: arrival, sorted");
      run(42);
      CHECK(say(C::MenuNext)=="2 of 4: DISSIDIA FINAL FANTASY save, GameData00.","delete: the first game's save");
      CHECK(say(C::MenuNext)=="3 of 4: your save, slot 1.","delete: this game's save");
      CHECK(say(C::OskType)=="3 of 4: your save, slot 1. This save data will be deleted. Are you sure you want to continue? No","delete: the question names the save");
      CHECK(say(C::MenuLeft)=="Yes","delete: Left to Yes");
      CHECK(say(C::OskType)==DELETING,"delete: Yes deletes");
      k=said.size(); a->command(C::OskDelete); CHECK(said.size()==k&&say(C::WhereAmI)==DELETING,"delete: the folder still there, nothing moves");
      g_dirs="ULUS10566GameData01\nULUS10437GameData00\nULJM05000DATA\n";
      CHECK(say(C::OskDelete)=="3 of 3: your save, slot 2.","delete: gone, the list without it");
      say(C::OskType); say(C::MenuLeft); say(C::OskType); g_dirs="ULUS10437GameData00\nULJM05000DATA\n";
      CHECK(say(C::OskDelete)=="2 of 2: DISSIDIA FINAL FANTASY save, GameData00.","delete: the last one gone, the cursor stays at the end");
      say(C::OskType); CHECK(say(C::OskType)=="2 of 2: DISSIDIA FINAL FANTASY save, GameData00.","delete: Cross on No, back");
      CHECK(say(C::MenuPrev)=="1 of 2: another game's save, ULJM05000DATA.","delete: Up");
      say(C::OskType); say(C::MenuLeft); say(C::OskType); g_dirs="ULUS10437GameData00\n"; say(C::OskDelete);
      say(C::OskType); say(C::MenuLeft); say(C::OskType); g_dirs="";
      CHECK(say(C::OskDelete)=="There is no data. Circle to go back.","delete: none left");
      k=said.size(); a->command(C::MenuNext); a->command(C::OskType); CHECK(said.size()==k,"delete: no data, the pad says nothing");
      close();
      del(); a->on_frame(); CHECK(said.back()=="There is no data. Circle to go back.","delete: no folders at all");
      close();
      g_dirs="ULUS10566SYSTEM\n"; del(); a->on_frame(); CHECK(said.back()=="Delete. 1 of 1: your save, SYSTEM."+DKEYS,"delete: this game's other folder"); close();
      g_dirs="ULUS10566GameData1\n"; del(); a->on_frame(); CHECK(said.back()=="Delete. 1 of 1: your save, GameData1."+DKEYS,"delete: a short slot name"); close();
      g_dirs="ULUS10566GameData001\n"; del(); a->on_frame(); CHECK(said.back()=="Delete. 1 of 1: your save, GameData001."+DKEYS,"delete: a slot name too long"); close();
      g_dirs="ULUS10566\n"; del(); a->on_frame(); CHECK(said.back()=="Delete. 1 of 1: your save, ULUS10566."+DKEYS,"delete: the code alone"); close();
      g_dirs="ULUS10566GameData00"; del(); a->on_frame(); CHECK(said.back()=="Delete. Cross deletes, Circle goes back.","delete: a folder not ended"); close();
      { std::string many; for(int i=0;i<257;i++){ char b[24]; snprintf(b,sizeof b,"F%03d\n",i); many+=b; } g_dirs=many; }
      del(); a->on_frame(); CHECK(said.back()=="Delete. Cross deletes, Circle goes back.","delete: too many folders"); close();
      g_dirs=std::string(40,'A')+"\n"; del(); a->on_frame(); CHECK(said.back()=="Delete. Cross deletes, Circle goes back.","delete: a name too long"); close();
      g_dirs="B\na\nC\n"; del(); ram[SD+0x5C8]=2; a->on_frame(); CHECK(said.back()=="Delete. 3 of 3: another game's save, C."+DKEYS,"delete: the last, names sorted without case"); close();
      del(); ram[SD+0x5C8]=1; a->on_frame(); CHECK(said.back()=="Delete. 1 of 3: another game's save, a."+DKEYS,"delete: the first"); close();
      del(); ram[SD+0x5C8]=5; a->on_frame(); CHECK(said.back()=="Delete. Not sure which save is chosen. Up to the top finds it."+DKEYS,"delete: other start rules, not sure"); close();
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=SD&&ad<SD+0x600)||(ad>=LIST&&ad<LIST+420); it=drop?ram.erase(it):std::next(it); }
      h.list_saves=nullptr; g_dirs=""; ram[O+0x484]=0x10; ram[O+4]=1; a->on_frame(); }
    // The firmware Save list raised after the autosave dialog chain (addendum 154): the same
    // Save screen as Data Management's, but with no Options witness (O + 0x484 reads 0x10).
    // The request at 0x08BAEF18 is mode 5 "GameData00" with focus 0 and reads identically
    // before and after the screen closes, so the witness is the emulator's own active-dialog
    // flag (Host::utility_dialog). The Save screen is read only while that flag is true and
    // the request is a list save, with no message box or keyboard on top.
    { const uint32_t SD=0x08BAEF18u, LIST=0x08BAED38u;
      auto put=[](uint32_t ad,const char*s){ size_t i=0; for(;s[i];i++) ram[ad+i]=(uint8_t)s[i]; ram[ad+i]=0; };
      auto say=[&](oga::Command c){ a->command(c); return said.back(); };
      using C=oga::Command;
      const std::string KEYS=" Up and Down choose a slot, Cross saves there, Circle goes back.";
      const std::string SAVING="Saving. Circle goes back when it's done.";
      auto names=[&](){ for(int i=0;i<16;i++){ char b[16]; snprintf(b,sizeof b,"GameData%02d",i); put(LIST+20*i,b); } put(LIST+320,""); };
      auto save=[&](){ ram[SD]=0x600; put(SD+0x3C,"ULUS10566"); ram[SD+0x30]=5; put(SD+0x4C,"GameData00"); ram[SD+0x1C]=0; ram[SD+0x60]=LIST; ram[SD+0x5C8]=0; names(); ram[O+0x484]=0x10; };
      auto close=[&](){ g_udlg=false; a->on_frame(); };
      h.list_saves=lsaves; g_dirs="ULUS10566GameData00\n"; ram[O+4]=1; a->on_frame();
      k=said.size(); save(); a->on_frame(); CHECK(said.size()==k,"autosave save: no host dialog, silent");
      g_udlg=true; save(); a->on_frame(); CHECK(said.size()==k+1&&said.back()=="Save. Slot 1 of 16, your save."+KEYS,"autosave save: arrives on the slot named");
      a->on_frame(); CHECK(said.size()==k+1,"autosave save: said once");
      CHECK(say(C::WhereAmI)=="Save. Slot 1 of 16, your save."+KEYS,"autosave save: Where Am I");
      k=said.size(); run(35); a->command(C::MenuNext); CHECK(said.size()==k,"autosave save: Down while it fades, silent");
      a->on_frame(); CHECK(say(C::MenuNext)=="Not sure which slot is chosen. Up to the top finds it.","autosave save: Down at the fade's edge, not sure");
      run(4); CHECK(say(C::MenuPrev)=="Slot 1 of 16, your save.","autosave save: Up settles it");
      CHECK(say(C::MenuNext)=="Slot 2 of 16, empty.","autosave save: Down to an empty slot");
      a->command(C::OskType); CHECK(said.back()==SAVING,"autosave save: an empty slot saves at once");
      CHECK(say(C::WhereAmI)==SAVING,"autosave save: Where Am I while saving");
      close(); CHECK(said.back()=="Saved.","autosave save: closed after a save, says Saved.");
      // The stale request stays after the screen closes; with the flag down it says nothing.
      k=said.size(); save(); a->on_frame(); CHECK(said.size()==k,"autosave save: stale request after close, silent");
      a->command(C::WhereAmI); CHECK(said.back().rfind("Save.",0)!=0,"autosave save: query after close does not name the screen");
      // The overwrite question and Cancel.
      g_dirs="ULUS10566GameData00\n"; g_udlg=true; save(); a->on_frame(); run(42);
      CHECK(say(C::OskType)=="Do you want to overwrite the data? No","autosave save: Cross on a save asks on No");
      CHECK(say(C::MenuLeft)=="Yes","autosave save: Left to Yes");
      CHECK(say(C::OskDelete)=="Slot 1 of 16, your save.","autosave save: Circle back to the list");
      k=said.size(); ram[SD+0x1C]=1; close(); CHECK(said.size()==k,"autosave save: Circle on the list, silent");
      // The message box on top speaks; the Save screen is said again once the box is gone.
      { const uint32_t MD=0x08B84B54u;
        g_udlg=true; save(); a->on_frame(); CHECK(said.back().rfind("Save. Slot 1",0)==0,"autosave save: screen up before the box");
        ram[MD]=0x2C4; ram[MD+0x34]=1; put(MD+0x3C,"Proceed to save?"); ram[MD+0x23C]=0x10; ram[MD+0x240]=0; a->on_frame();
        CHECK(said.back()=="Proceed to save? Yes","autosave save: the box on top speaks");
        a->command(C::WhereAmI); CHECK(said.back()=="Proceed to save? Yes","autosave save: Where Am I on the box");
        ram[MD+0x240]=1; a->on_frame(); CHECK(said.back()=="Save. Slot 1 of 16, your save."+KEYS,"autosave save: screen again once the box is gone");
        for(uint32_t i=0;i<0x2C4;i++) ram.erase(MD+i); a->on_frame(); }
      // A keyboard on top suppresses the Save screen even while the request is stale.
      k=said.size(); ram[0x096ae20c]=9; ram[0x096aea6c]=8;   // the keyboard is not under the title
      ram[0x096aec1c]=8; ram[0x096aea70]=0; ram[0x096aec00]=0x096aeecc; ram[0x096aec0c]=0x096aecd0; ram[0x096aec18]=4;
      const char* nm="PPSSPP"; for(int i=0;nm[i];i++) ram[0x096aecd0+2*i]=(uint8_t)nm[i];
      save(); a->on_frame(); CHECK(said.back().rfind("Save.",0)!=0,"autosave save: keyboard on top, no Save line");
      a->command(C::WhereAmI); CHECK(said.back().rfind("Save.",0)!=0,"autosave save: keyboard query, no Save line");
      ram.erase(0x096aec1c); ram.erase(0x096aec00); ram.erase(0x096aec0c); ram.erase(0x096aec18); for(int i=0;i<20;i++) ram.erase(0x096aecd0+2*i); ram.erase(0x096aea70);
      close(); k=said.size(); a->on_frame(); CHECK(said.size()==k,"autosave save: keyboard gone, flag down, silent");
      // Each piece of the request missing, or the host verb absent: silent.
      auto off=[&](const char* what,std::function<void()> f){ g_udlg=true; save(); f(); size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2;
        a->command(C::WhereAmI); CHECK(quiet&&said.back().rfind("Save.",0)!=0,what); g_udlg=false; for(uint32_t i=0;i<16;i++) ram.erase(SD+0x3C+i); a->on_frame(); };
      off("autosave save: other request size",[&](){ ram[SD]=0x5FC; });
      off("autosave save: the other game's code",[&](){ put(SD+0x3C,"ULUS10437"); });
      off("autosave save: answered",[&](){ ram[SD+0x1C]=1; });
      off("autosave save: another slot named",[&](){ put(SD+0x4C,"GameData01"); });
      off("autosave save: list load",[&](){ ram[SD+0x30]=4; });
      off("autosave save: list all delete",[&](){ ram[SD+0x30]=7; put(SD+0x4C,"GameData*"); });
      g_udlg=true; save(); h.utility_dialog=nullptr; k=said.size(); a->on_frame(); CHECK(said.size()==k,"autosave save: no host verb, silent");
      h.utility_dialog=udlg; close();
      // The Options witness still works without the host verb.
      g_udlg=false; save(); ram[O+0x484]=0x210; a->on_frame(); CHECK(said.back()=="Save. Slot 1 of 16, your save."+KEYS,"autosave save: Options witness alone still gates the screen");
      close();
      for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=SD&&ad<SD+0x600)||(ad>=LIST&&ad<LIST+360); it=drop?ram.erase(it):std::next(it); }
      h.list_saves=nullptr; g_dirs=""; ram[O+0x484]=0x10; ram[O+4]=1; a->on_frame(); }
    // Every check fails closed: silent, and Where Am I gives no Options line.
    auto bad=[&](const char* what,uint32_t ad,uint32_t v){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size(); a->on_frame();
      bool quiet=said.size()==k2; a->command(oga::Command::WhereAmI); bool noq=said.size()==k2||said.back().rfind("Options.",0)!=0;
      CHECK(quiet&&noq,what); ram[ad]=old; a->on_frame(); CHECK(said.back().rfind("Options. Story Mode CPU Strength",0)==0,"options: back after a failed check"); };
    bad("options: other tag",O,9); bad("options: no back pointer",O+0x2C,O+4); bad("options: other rows drawn",O+0x18,6);
    bad("options: last row past the rows listed",O+0xC,4); bad("options: cursor past the last row",O+4,4);
    bad("options: table outside RAM",O+0x4C,0x0A000000); bad("options: holder's table differs",HOLD+4,TBL+4); bad("options: values word differs",O+0x204,0);
    bad("options: rows pointer gone",RP,0); bad("options: rows not after the header",RP+4,HDR+12); bad("options: rows end elsewhere",RP+8,END+4);
    bad("options: too many rows",HDR+2,41); bad("options: setting id out of range",HDR+8+28+1,0x20); bad("options: a row out of order",HDR+8+28*4,5);
    // Cleared: silent, and the menus are left alone.
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=(ad>=B&&ad<O+0x500)||(ad>=RP&&ad<RP+12)||(ad>=HDR&&ad<END+64)||(ad>=TBL&&ad<TBL+0x1000)||ad==HOLD+4||ad==0x089D726C||(ad>=FW&&ad<FW+0x100);
      it=drop?ram.erase(it):std::next(it); }
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"options: cleared, silent"); }
  // The PP Catalog (start menu > PP Catalog; addendum 144): the screen task's arena, the catalog
  // file's items, the list's cursor, the Yes or No box, the unlock page and the banner.
  { const uint32_t ST=0x089D6668, S=0x09A00000, X=0x09A10000, O=X+0xB80, F=0x09A20000, H=0x09A30000, P=0x09A40000, FW=0x08BCCCC0;
    auto run=[&](int f){ for(int i=0;i<f;i++) a->on_frame(); };
    ram[P]=0x7373656d; ram[P+4]=0x6b617020; ram[P+0xa]=9; ram[H]=P;
    uint32_t offs[9];
    for(uint32_t t=0;t<9;t++){ ram[P+0x10+8*t]=0x1000*(t+1); ram[P+0x1000*(t+1)]=40; offs[t]=0x40; }
    auto put=[&](uint32_t t,int m,std::vector<uint32_t> u){ uint32_t TB=P+0x1000*(t+1); ram[TB+2+2*m]=offs[t]; uint32_t ad=TB+2*offs[t]; ram[ad]=2*(uint32_t)(u.size()+1);
      for(size_t i=0;i<u.size();i++) ram[ad+2+2*(uint32_t)i]=u[i]; ram[ad+2+2*(uint32_t)u.size()]=0; offs[t]+=(uint32_t)u.size()+2; };
    auto txt=[](const char* t){ std::vector<uint32_t> u; for(;*t;t++) u.push_back(*t=='@'?0x13u:(uint8_t)*t); return u; };
    put(0,5,txt("Use PP to obtain\nthis item?")); put(0,6,txt("New items added to the PP Catalog!")); put(0,7,txt("You can now play as @!"));
    put(0,10,txt("@")); put(0,11,txt("EXP Boost Lv 3")); put(0,12,txt("Phoenix Down")); put(0,13,txt("Preset - Lv 50"));
    put(0,14,txt("Stage")); put(0,15,txt("Song")); put(0,16,txt("Course")); put(0,17,txt("Rules"));
    put(1,0,txt("Order's Sanctuary")); put(2,0,txt("Garland")); put(2,1,txt("The Emperor")); put(2,30,txt("Gilgamesh"));
    put(3,0,txt("Unlocks @ as a playable character.")); put(3,1,txt("Boosts EXP by @%.")); put(3,2,txt("Adds @."));
    put(3,3,txt("Revives once.")); put(3,4,txt("Number @ in the list."));
    put(4,0,txt("Rookie")); put(6,0,txt("Prelude")); put(7,1,txt("[Nemesis] Destroys foes.")); put(8,0,txt("Warrior of Light's course"));
    // The items: cost, name line, description line, limit, grey flag, bought flag, kind, fillers.
    auto item=[&](uint32_t i,int cost,int nl,int dl,int lim,int grey,int flag,int kind,int nk,int nv,int dk,int dv){ uint32_t e=F+0x10+28*i;
      ram[e]=(uint16_t)cost; ram[e+4]=(uint16_t)nl; ram[e+6]=(uint16_t)dl; ram[e+8]=(uint16_t)lim; ram[e+0xA]=0xFFFF; ram[e+0xC]=(uint16_t)grey;
      ram[e+0xE]=(uint16_t)flag; ram[e+0x10]=0xFFFF; ram[e+0x12]=(uint16_t)kind; ram[e+0x14]=(uint16_t)nk; ram[e+0x16]=(uint16_t)nv; ram[e+0x18]=(uint16_t)dk; ram[e+0x1A]=(uint16_t)dv; };
    ram[F]=4; ram[F+2]=3; ram[F+4]=2; ram[F+6]=1; ram[F+8]=1; ram[F+10]=1;
    item(0,30,10,0,-1,-1,701,0,1,0,1,0); item(1,30,10,0,-1,-1,702,0,1,1,1,1); item(2,500,11,1,-1,703,705,0,3,-1,0,30);
    item(3,900,13,4,-1,-1,706,0,3,-1,0,7); item(4,10,12,3,5,-1,704,-1,3,-1,3,-1);
    item(5,40,15,2,-1,-1,707,0,3,-1,7,0); item(6,50,16,2,-1,-1,708,0,3,-1,9,0); item(7,60,17,2,-1,-1,709,0,3,-1,5,0);
    ram[0x089D726C]=FW;
    const int base[5]={0,3,5,6,7};
    auto up=[&](int tab,int row,std::vector<uint32_t> rows){ ram[ST]=S; ram[S+0x138]=X; ram[X+0x884]=F; ram[X+0x88C]=H; ram[X+0x14E8]=tab; ram[X+0x14F8]=0x100;
      ram[X+0x1500]=120; ram[X+0x1504]=101; ram[X+0x14E4]=F+0x10+28*base[tab]; ram[O]=10; ram[O+4]=tab; ram[O+0x2C]=12; ram[O+0x30]=row; ram[O+0x38]=(uint32_t)rows.size()-1;
      for(size_t i=0;i<rows.size();i++) ram[X+0x10E4+4*(uint32_t)i]=rows[i]; };
    auto tab=[&](int t,int row,std::vector<uint32_t> rows){ ram[X+0x14E8]=t; ram[O+4]=t; ram[X+0x14E4]=F+0x10+28*base[t]; ram[O+0x30]=row; ram[O+0x38]=(uint32_t)rows.size()-1;
      for(size_t i=0;i<rows.size();i++) ram[X+0x10E4+4*(uint32_t)i]=rows[i]; };
    auto said1=[&](size_t k0){ return said.size()==k0+1; };
    const std::string GAR="Garland, 30 PP. Unlocks Garland as a playable character.";
    k=said.size(); up(0,0,{0,1,2}); a->on_frame();
    CHECK(said1(k)&&said.back()=="PP Catalog, Characters, 120 PP. "+GAR,"catalog: arrival says the tab, the PP and the row");
    a->on_frame(); CHECK(said1(k),"catalog: said once");
    ram[O+0x30]=1; a->on_frame(); CHECK(said.back()=="The Emperor, 30 PP. Unlocks The Emperor as a playable character.","catalog: a new row with its filled-in description");
    ram[O+0x30]=2; a->on_frame(); CHECK(said.back()=="EXP Boost Lv 3, 500 PP, locked, not enough PP. Boosts EXP by 30%.","catalog: locked, too dear, and a number filler");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="PP Catalog, Characters, 120 PP. EXP Boost Lv 3, 500 PP, locked, not enough PP, 3 of 3. Boosts EXP by 30%. L and R change categories.","catalog: Where Am I");
    ram[FW+4*(703>>5)]=1u<<(703&31); ram[X+0x1500]=600; a->command(oga::Command::WhereAmI);
    CHECK(said.back()=="PP Catalog, Characters, 600 PP. EXP Boost Lv 3, 500 PP, 3 of 3. Boosts EXP by 30%. L and R change categories.","catalog: its flag set and enough PP, plain");
    ram[X+0x1500]=120; ram[FW+4*(703>>5)]=0;
    ram[X+0x10E4+8]=0; a->on_frame(); CHECK(said.back()==GAR,"catalog: a row's item changes, the row is said");
    ram[X+0x10E4+8]=2; a->on_frame();
    tab(1,0,{1,0}); a->on_frame(); CHECK(said.back()=="System. Phoenix Down, 10 PP. Revives once.","catalog: a new tab is named before its row, through the row list");
    ram[FW+4*(704>>5)]=1u<<(704&31); ram[O+0x30]=1; a->on_frame(); CHECK(said.back()=="Preset - Lv 50, 900 PP, not enough PP. Number 7 in the list.","catalog: row 2 of the tab");
    ram[O+0x30]=0; a->on_frame(); CHECK(said.back()=="Phoenix Down, 10 PP. Revives once.","catalog: an item bought again and again never says bought");
    tab(2,0,{0}); a->on_frame(); CHECK(said.back()=="Calendar. Song, 40 PP. Adds Prelude.","catalog: a song filler");
    tab(3,0,{0}); a->on_frame(); CHECK(said.back()=="Icons. Course, 50 PP. Adds Warrior of Light's course.","catalog: a course filler");
    tab(4,0,{0}); a->on_frame(); CHECK(said.back()=="Etc. Rules, 60 PP. Adds Rookie.","catalog: a ruleset filler");
    { uint32_t e=F+0x10+28*7; ram[e+0x18]=2; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Adds Order's Sanctuary.")!=std::string::npos,"catalog: a stage filler");
      ram[e+0x18]=4; a->command(oga::Command::WhereAmI); CHECK(said.back().find("Rules, 60 PP, 1 of 1. Adds. L and R")!=std::string::npos,"catalog: a filler of no known kind is left out"); ram[e+0x18]=5; }
    tab(0,0,{0,1,2}); ram[FW+4*(701>>5)]=1u<<(701&31); a->on_frame();
    CHECK(said.back()=="Characters. Garland, bought. Unlocks Garland as a playable character.","catalog: a bought item");
    ram[FW+4*(701>>5)]=0; ram[0x089D726C]=0; a->command(oga::Command::WhereAmI);
    CHECK(said.back().rfind("PP Catalog, Characters, 120 PP. Garland, 30 PP, 1 of 3.",0)==0,"catalog: flags out of reach, not bought");
    ram[O+0x30]=2; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("PP Catalog, Characters, 120 PP. EXP Boost Lv 3, 500 PP, not enough PP, 3 of 3.",0)==0,"catalog: flags out of reach, not locked");
    ram[O+0x30]=1; ram[0x089D726C]=FW; ram[F+0x10+28+8]=1; ram[FW+4*(702>>5)]=1u<<(702&31); a->command(oga::Command::WhereAmI);
    CHECK(said.back().rfind("PP Catalog, Characters, 120 PP. The Emperor, bought, 2 of 3.",0)==0,"catalog: a limit with a kind still says bought");
    ram[F+0x10+28+8]=0xFFFF; ram[FW+4*(702>>5)]=0; ram[O+0x30]=0; a->on_frame(); a->on_frame();
    ram[0x089D726C]=FW;
    // The box: its question with the choice, then the choice alone; the row once it's gone.
    const uint32_t B=X+0xBD8;
    k=said.size(); ram[X+0x14F8]=0x102; ram[B]=9; ram[B+4]=0; ram[B+0xC]=1; a->on_frame();
    CHECK(said1(k)&&said.back()=="Use PP to obtain this item? Yes.","catalog: the box with its question");
    ram[B+4]=1; a->on_frame(); CHECK(said.back()=="No","catalog: the box's choice moves");
    k=said.size(); a->on_frame(); CHECK(said.size()==k,"catalog: the choice said once");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="Use PP to obtain this item? No.","catalog: Where Am I on the box");
    ram[B+4]=0; a->on_frame(); CHECK(said.back()=="Yes","catalog: back to Yes");
    k=said.size(); ram[X+0x14F8]=0x100; run(12); CHECK(said.size()==k,"catalog: the row waits after the box goes");
    a->on_frame(); CHECK(said1(k)&&said.back()=="Garland, 30 PP. 120 PP.","catalog: then the row and the PP");
    // Yes: the purchase, the unlock page, then the banner with the row.
    ram[X+0x14F8]=0x102; a->on_frame(); ram[FW+4*(701>>5)]=1u<<(701&31); ram[X+0x1500]=90; ram[X+0x14F8]=0x100; k=said.size(); run(5);
    CHECK(said.size()==k,"catalog: between the box and the unlock page, silent");
    ram[X+0x14F8]=0x110; a->on_frame(); CHECK(said1(k)&&said.back()=="You can now play as Garland! Nemesis. Destroys foes. Cross to close.","catalog: the unlock page with the blurb");
    a->on_frame(); CHECK(said1(k),"catalog: the page said once");
    a->command(oga::Command::WhereAmI); CHECK(said.back()=="You can now play as Garland! Nemesis. Destroys foes. Cross to close.","catalog: Where Am I on the page");
    k=said.size(); ram[X+0x14F8]=0x300; run(20); CHECK(said1(k)&&said.back()=="New items added to the PP Catalog! Garland, bought. 90 PP.","catalog: the banner, then the row and the PP");
    ram[X+0x14F8]=0x100; k=said.size(); run(20); CHECK(said.size()==k,"catalog: the banner goes, silent");
    { uint32_t e=F+0x10; ram[e+0x16]=30; ram[X+0x14F8]=0x110; a->on_frame(); CHECK(said.back()=="You can now play as Gilgamesh! Cross to close.","catalog: a character with no blurb");
      ram[X+0x14F8]=0x100; ram[e+0x16]=0; a->on_frame(); a->on_frame(); }
    // A box widget that doesn't check out is no box.
    ram[X+0x14F8]=0x102; ram[B]=8; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("PP Catalog, Characters, 90 PP. Garland, bought, 1 of 3.",0)==0,"catalog: another widget, no box");
    ram[B]=9; ram[B+0xC]=2; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("PP Catalog,",0)==0,"catalog: a box of three, no box");
    ram[B+0xC]=1; ram[B+4]=2; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("PP Catalog,",0)==0,"catalog: a choice past No, no box");
    ram[B+4]=0; ram[X+0x14F8]=0x100; run(14); ram[FW+4*(701>>5)]=0; ram[X+0x1500]=120;
    // A new tab while the row waits after the box: the tab's row, and nothing after it.
    ram[X+0x14F8]=0x102; a->on_frame(); ram[X+0x14F8]=0x100; a->on_frame(); k=said.size(); tab(1,0,{1,0}); a->on_frame();
    CHECK(said1(k)&&said.back()=="System. Phoenix Down, 10 PP. Revives once.","catalog: a new tab after the box");
    run(20); CHECK(said1(k),"catalog: no row waits after a new tab");
    tab(0,0,{0,1,2}); a->on_frame();
    ram[O+0x30]=1; a->on_frame(); ram[O+0x30]=0; a->on_frame(); CHECK(said.back()==GAR,"catalog: back on Garland");
    // Every check fails closed: silent, and Where Am I gives no catalog line.
    auto bad=[&](const char* what,uint32_t ad,uint32_t v){ uint32_t old=ram[ad]; ram[ad]=v; size_t k2=said.size(); a->on_frame();
      bool quiet=said.size()==k2; a->command(oga::Command::WhereAmI); bool noq=said.size()==k2||said.back().find("PP Catalog")==std::string::npos;
      CHECK(quiet&&noq,what); ram[ad]=old; a->on_frame(); CHECK(said.back()=="PP Catalog, Characters, 120 PP. "+GAR,"catalog: back after a failed check"); };
    bad("catalog: no screen task",ST,0); bad("catalog: task unaligned",ST,S+2); bad("catalog: arena outside RAM",S+0x138,0x0A000000);
    bad("catalog: file outside RAM",X+0x884,0x07000000); bad("catalog: list of another tag",O,9); bad("catalog: cursor of another tag",O+0x2C,11);
    bad("catalog: file of another kind",F,5); bad("catalog: not the list",X+0x14F8,0x10); bad("catalog: tab past the five",X+0x14E8,5);
    bad("catalog: the list's tab differs",O+4,1); bad("catalog: a tab with no items",F+2,0); bad("catalog: a tab with too many",F+2,401);
    bad("catalog: first item elsewhere",X+0x14E4,F+0x10+28); bad("catalog: no rows",O+0x38,0xFFFFFFFFu); bad("catalog: more rows than items",O+0x38,3);
    bad("catalog: cursor past the rows",O+0x30,3); bad("catalog: cursor before the first row",O+0x30,0xFFFFFFFFu); bad("catalog: a row's item past the tab",X+0x10E4,3); bad("catalog: no pak",X+0x88C,0);
    bad("catalog: not a mess pak",P,0);
    // Checks that only show with everything else in place.
    auto badSet=[&](const char* what,std::vector<std::pair<uint32_t,uint32_t>> set,uint32_t from,uint32_t to,uint32_t len){
      std::vector<std::pair<uint32_t,uint32_t>> copy; for(auto& e: ram) if(len && e.first>=from && e.first<from+len) copy.push_back({e.first-from+to,e.second});
      for(auto& c: copy) ram[c.first]=c.second;
      std::vector<std::pair<uint32_t,uint32_t>> old; for(auto& e: set){ old.push_back({e.first,ram[e.first]}); ram[e.first]=e.second; }
      size_t k2=said.size(); a->on_frame(); bool quiet=said.size()==k2; a->command(oga::Command::WhereAmI);
      bool noq=said.size()==k2||said.back().find("PP Catalog")==std::string::npos; CHECK(quiet&&noq,what);
      for(auto it=old.rbegin(); it!=old.rend(); ++it) ram[it->first]=it->second; for(auto& c: copy) ram.erase(c.first);
      a->on_frame(); CHECK(said.back()=="PP Catalog, Characters, 120 PP. "+GAR,"catalog: back after a failed check"); };
    badSet("catalog: task outside RAM",{{ST,0x0A000000},{0x0A000138,X}},0,0,0);
    badSet("catalog: task unaligned",{{ST,S+2},{S+2+0x138,X}},0,0,0);
    badSet("catalog: arena outside RAM",{{S+0x138,0x0A010000}},X,0x0A010000,0x1600);
    badSet("catalog: file outside RAM",{{X+0x884,0x0A020000},{X+0x14E4,0x0A020010}},F,0x0A020000,0x200);
    item(8,30,10,0,-1,-1,701,0,1,0,1,0);
    badSet("catalog: a sixth tab",{{X+0x14E8,5},{O+4,5},{F+12,1},{X+0x14E4,F+0x10+28*8},{O+0x38,0},{X+0x10E4,0}},0,0,0);
    badSet("catalog: an empty tab before this one",{{X+0x14E8,1},{O+4,1},{F+2,0},{X+0x14E4,F+0x10},{O+0x38,1}},0,0,0);
    k=said.size(); ram[F+0x10+4]=60; a->on_frame(); CHECK(said.size()==k,"catalog: name line past the table, silent");
    a->command(oga::Command::WhereAmI); CHECK(said.size()==k||said.back().find("PP Catalog")==std::string::npos,"catalog: name line past the table, no Where Am I");
    ram[F+0x10+4]=10; a->command(oga::Command::WhereAmI); CHECK(said.back().rfind("PP Catalog, Characters, 120 PP. Garland, 30 PP, 1 of 3.",0)==0,"catalog: the name back, Where Am I again");
    // Cleared: silent, and the screen is spoken fresh next time.
    for(auto it=ram.begin(); it!=ram.end();){ uint32_t ad=it->first; bool drop=ad==ST||(ad>=S&&ad<S+0x200)||(ad>=X&&ad<X+0x1600)||(ad>=F&&ad<F+0x200)||ad==H||(ad>=P&&ad<P+0xA000)||ad==0x089D726C||(ad>=FW&&ad<FW+0x100);
      it=drop?ram.erase(it):std::next(it); }
    k=said.size(); a->on_frame(); a->command(oga::Command::WhereAmI); CHECK(said.size()==k||said.back().find("PP Catalog")==std::string::npos,"catalog: cleared, silent"); }
  // Scenario 000 "Confessions of the Creator": its first gateway, the Gateway to Departure
  // (live 2026-12-31 on the 100% save). The same 14 disc coordinates as 012's prologue board
  // with a different piece population: entry A (20), no piece on D (23), Emblems named from
  // the game's own text on B, E and I1 (21, 24, 33), Fleeting Flash Lv 39 (Orphan's Cradle)
  // on C (22), Idle Sky Pirate Lv 39 (Sky Fortress Bahamut) on F (25), a three-round Lv 51
  // party on I2 (43), the assist on J (34) named from the game's text (Yuna there), and a
  // live piece with no name reads "piece", never "empty".
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(50,"x"); c2[45]="Yuna"; tab(2,c2); }
    { std::vector<const char*> d4(20,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level";
      d4[15]="Booster Accessory multiplier is quintupled during battle"; d4[17]="Chance of a physical hit dealing critical damage is greatly improved";
      d4[18]="Chance of a magic-based attack dealing critical damage is increased"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[6]="Stigma of Chaos"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,"s000 dep entry"); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g : {1,11,20,21,22,23,24,25,26,27,33,34,43,53}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // A (20) at (-18,-4)
    ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;   // B (21) at (-14,-4), the prologue's entry
    ram[0x095cd570+0x40*27]=0x41200000u; ram[0x095cd570+0x40*27+8]=0xC0800000u;   // H (27) at (10,-4)
    model(0,6,1,1,2,"tbox01",1,1);
    model(1,8,11,3,0,"lock",12,9);
    model(2,11,21,1,2,"gimick_02",17,10);
    model(3,3,22,1,2,"enemy01");
    model(4,11,24,1,2,"gimick_04",18,10);
    model(5,3,25,1,2,"enemy02");
    model(6,7,27,1,2,"step",9,6);
    model(7,11,33,1,2,"gimick_03",15,10);
    model(8,9,34,1,2,"asist",0,45);
    model(9,5,43,1,2,"enemy00");
    model(10,6,53,3,0,"tbox02",1,1);
    for (int i=11;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    enter(20,"On A, the entry disc. Left: nothing. Right: Emblem on B. Up: nothing. Down: nothing.");
    arrive(23,"On D. Left: Fleeting Flash on C. Right: Emblem on E. Up: nothing. Down: Emblem on I1.","s000 dep D: no chest on D, Emblems on E and I1, Fleeting Flash on C");
    arrive(24,"On E. Emblem here. Left: D, empty. Right: Idle Sky Pirate on F. Up: nothing. Down: Yuna on J.","s000 dep E: an Emblem, not the prologue's manikin; Yuna the assist");
    arrive(53,"On I3. Left: nothing. Right: nothing. Up: Fallacious Tree and Phantasmal Harlequin and Imaginary Champion on I2. Down: nothing.","s000 dep I3: the used chest is empty");
    prompt(22,"Fleeting Flash \u2014 Lv 39. Battle stage: Orphan's Cradle. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 dep C prompt");
    prompt(25,"Idle Sky Pirate \u2014 Lv 39. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 dep F prompt");
    prompt(43,"Fallacious Tree and Phantasmal Harlequin and Imaginary Champion \u2014 Lv 51 and Lv 51 and Lv 51. Battle stages: The Rift, Kefka's Tower and Planet's Core. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 dep I2 prompt");
    prompt(34,"Yuna \u2014 Assist Character. Engage / Cancel","s000 dep J prompt");
    prompt(27,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 dep H prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*24u; a->on_frame(); CHECK(said.back()=="Scan: E. Emblem \u2014 Chance of a magic-based attack dealing critical damage is increased.","s000 dep scan E");
    ram[0x095cd41c]=0x08b82a30u+8u*23u; a->on_frame(); CHECK(said.back()=="Scan: D.","s000 dep scan D empty");
    ram[0x095cd41c]=0xFFFFFFFFu;
    // The 012 prologue board (no piece on 21, chest on 23, manikin on 24) is still the
    // prologue's table.
    leave();
    for (int i=0;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    model(0,6,1,1,2,"tbox01",1,1);
    model(3,6,23,1,2,"tbox01",1,1);
    model(4,3,24,1,2,"enemy01");
    model(6,7,27,1,2,"step",9,6);
    model(8,9,34,1,2,"asist",0,45);
    model(10,6,53,3,0,"tbox02",1,1);
    arrive(21,"On B, the entry disc. Left: A, empty. Right: C, empty. Up: T1, empty. Down: nothing.","prologue table still chosen without the 000 signature");
    arrive(24,"On E. Enemy manikin here. Left: chest on D. Right: F, empty. Up: nothing. Down: Kain on J.","prologue table still chosen without the 000 signature");
    leave();
    // A live piece the tables and the game's text cannot name is never called empty: an
    // unknown board with a battle piece on disc 41 reads "piece".
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    ram[0x08b82a30+8*40]=1; ram[0x08b82a30+8*41]=1; ram[0x08b82a30+8*50]=1;
    ram[0x095cd570+0x40*41]=0x40800000u; ram[0x095cd570+0x40*50+8]=0x40800000u;
    model(0,3,41,1,2,"enemy00"); model(1,3,40,1,2,"enemy01");
    for (int i=2;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    enter(40,"On disc 40, the entry disc. Piece here. Left: nothing. Right: piece on disc 41. Up: nothing. Down: disc 50, empty.");
    ram[0x095cd41c]=0x08b82a30u+8u*41u; a->on_frame(); CHECK(said.back()=="Scan: disc 41. Piece.","unnamed live piece: scan says piece");
    arrive(41,"On disc 41. Piece here. Left: piece on disc 40. Right: nothing. Up: nothing. Down: nothing.","unnamed live piece: arrival says piece");
    ram[0x095cd41c]=0xFFFFFFFFu;
    leave();
  }
  // Scenario 000's Gateway of Good and Evil (live 2026-12-31, reached on foot from the first
  // field): 20 discs, entry 32, Stigma 15; seven battles and the live-text Emblems/assist.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(50,"x"); c2[45]="Yuna"; tab(2,c2); }
    { std::vector<const char*> d4(20,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level";
      d4[15]="Booster Accessory multiplier is quintupled during battle"; d4[16]="Breakable accessories will not break after battle";
      d4[18]="Chance of a magic-based attack dealing critical damage is increased"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[6]="Stigma of Chaos"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    auto arrive=[&](int g,const char* want,const char* label){ ram[0x08b82a24]=g; ram[0x095d123c]=0x08b82a30u+8u*g; ram[0x095cd410]=0x08b82a30u+8u*g; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {2,12,13,14,15,21,22,23,24,32,33,34,40,41,42,43,44,45,52,53}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*32]=0xC1200000u; ram[0x095cd570+0x40*32+8]=0;              // entry 32 at (-10,0)
    ram[0x095cd570+0x40*15]=0x40000000u; ram[0x095cd570+0x40*15+8]=0xC1000000u;    // Stigma 15 at (2,-8)
    model(0,3,2,1,2,"enemy06"); model(1,3,12,1,2,"enemy03"); model(2,3,14,1,2,"enemy02");
    model(3,7,15,1,2,"step",9,6); model(4,11,22,1,2,"gimick_03",15,10); model(5,3,23,1,2,"enemy04");
    model(6,9,24,1,2,"asist",0,45); model(7,11,33,1,2,"gimick_02",18,10); model(8,3,41,1,2,"enemy01");
    model(9,11,42,1,2,"gimick_01",16,10); model(10,3,44,1,2,"enemy05"); model(11,6,45,1,2,"tbox01",1,1);
    model(12,3,52,1,2,"enemy00");
    for (int i=13;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    enter(32,"On disc 32, the entry disc. Left: nothing. Right: Emblem on disc 33. Up: Emblem on disc 22. Down: Emblem on disc 42.","s000 gge entry");
    prompt(2,"Transient Witch \u2014 Lv 52. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 2 prompt");
    prompt(12,"Fallacious Tree \u2014 Lv 51. Battle stage: The Rift. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 12 prompt");
    prompt(14,"Counterfeit Youth \u2014 Lv 41. Battle stage: Crystal Tower. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 14 prompt");
    prompt(23,"Fallacious Wanderer \u2014 Lv 42. Battle stage: The Rift. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 23 prompt");
    prompt(41,"Counterfeit Wraith \u2014 Lv 50. Battle stage: World of Darkness. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 41 prompt");
    prompt(44,"Ephemeral Phantom \u2014 Lv 52. Battle stage: Dream's End. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 44 prompt");
    prompt(52,"Imitation Despot \u2014 Lv 50. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 gge 52 prompt");
    prompt(15,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 gge stigma prompt");
    prompt(24,"Yuna \u2014 Assist Character. Engage / Cancel","s000 gge assist prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*42u; a->on_frame(); CHECK(said.back()=="Scan: disc 42. Emblem \u2014 Breakable accessories will not break after battle.","s000 gge scan 42");
    ram[0x095cd41c]=0xFFFFFFFFu;
    arrive(33,"On disc 33. Emblem here. Left: disc 32, the entry disc. Right: disc 34, empty. Up: Fallacious Wanderer on disc 23. Down: disc 43, empty.","s000 gge arrive 33");
    leave();
  }
  // Scenario 000's Beyond the Continent (live 2026-12-31, third gate on the Land of Discord
  // field): 19 discs, entry 30, Stigma 50; six battles, the Potion item, Emblems and Kain.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(50,"x"); c2[45]="Kain"; tab(2,c2); }
    { std::vector<const char*> d4(30,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[3]="Restores HP and EX Gauge to 100%"; d4[9]="Engaging this piece finishes the level";
      d4[23]="Stage bravery is increased at start of battle"; d4[25]="Initial bravery for both fighters is increased at start of battle"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[3]="Potion"; n5[6]="Stigma of Chaos"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto leave=[&](){ ram[0x08b83714+0x68]=2; a->on_frame(); };
    auto enter=[&](int entry,const char* want,const char* label){ ram[0x08b82a24]=entry; ram[0x095d123c]=0x08b82a30u+8u*entry; ram[0x095cd410]=0x08b82a30u+8u*entry; ram[0x095cd41c]=0xFFFFFFFFu;
      ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame(); CHECK(said.back()==want,label); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    leave();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {1,11,21,22,23,24,30,31,32,33,34,35,42,43,44,50,51,52,54}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*30]=0xC1900000u; ram[0x095cd570+0x40*30+8]=0;              // entry 30 at (-18,0)
    ram[0x095cd570+0x40*50]=0xC1900000u; ram[0x095cd570+0x40*50+8]=0x41000000u;    // Stigma 50 at (-18,8)
    model(0,6,1,1,2,"Item00",3,3); model(1,3,11,1,2,"enemy00"); model(2,11,21,1,2,"gimick_01",25,10);
    model(3,3,22,1,2,"enemy02"); model(4,9,33,1,2,"asist",0,45); model(5,3,34,1,2,"enemy05");
    model(6,6,35,1,2,"tbox00",1,1); model(7,11,44,1,2,"gimick_02",23,10); model(8,7,50,1,2,"step",9,6);
    model(9,3,51,1,2,"enemy03"); model(10,3,52,1,2,"enemy01"); model(11,3,54,1,2,"enemy04");
    for (int i=12;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    enter(30,"On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s000 btc entry");
    prompt(11,"Phantasmal Harlequin \u2014 Lv 51. Battle stage: Kefka's Tower. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 11 prompt");
    prompt(22,"Imaginary Champion \u2014 Lv 51. Battle stage: Planet's Core. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 22 prompt");
    prompt(34,"Ephemeral Phantom \u2014 Lv 52. Battle stage: Dream's End. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 34 prompt");
    prompt(52,"Imaginary Soldier \u2014 Lv 43. Battle stage: Planet's Core. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 52 prompt");
    prompt(51,"Capricious Thief \u2014 Lv 43. Battle stage: M.S. Prima Vista. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 51 prompt");
    prompt(54,"Capricious Reaper \u2014 Lv 52. Battle stage: Crystal World. KP chance: Win within 30 seconds. Engage / Cancel","s000 btc 54 prompt");
    prompt(50,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 btc stigma prompt");
    prompt(33,"Kain \u2014 Assist Character. Engage / Cancel","s000 btc assist prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*1u; a->on_frame(); CHECK(said.back()=="Scan: disc 1. Potion \u2014 Restores HP and EX Gauge to 100%.","s000 btc scan potion");
    ram[0x095cd41c]=0x08b82a30u+8u*21u; a->on_frame(); CHECK(said.back()=="Scan: disc 21. Emblem \u2014 Initial bravery for both fighters is increased at start of battle.","s000 btc scan 21");
    ram[0x095cd41c]=0xFFFFFFFFu;
    leave();
  }
  // Scenario 000's Encounters and Treason (live 2026-12-31, key gate 235 on the field past
  // the Land of Discord region gate): 012's 24-disc board without the pieces 012 puts on 30
  // and 34.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(6,"x"); c2[1]="Garland"; tab(2,c2); }
    { std::vector<const char*> d4(20,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level";
      d4[12]="A locked area"; d4[14]="HP is replenished prior to engaging in battle"; d4[15]="Booster Accessory multiplier is quintupled during battle";
      d4[17]="Chance of a physical hit dealing critical damage is greatly improved"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[9]="Locked Area"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {0,11,12,13,14,15,20,21,25,30,31,33,34,35,36,37,40,43,50,51,52,53,63,64}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*53]=0xC0C00000u; ram[0x095cd570+0x40*53+8]=0x41000000u;    // entry 53 at (-6,8)
    model(0,5,15,1,2,"enemy02"); model(1,9,20,1,2,"asist",0,1); model(2,11,25,1,2,"gimick_10",15,10);
    model(3,7,31,1,2,"step",9,6); model(4,11,33,1,2,"gimick_04",14,10); model(5,11,35,1,2,"gimick_02",17,10);
    model(6,3,36,1,2,"enemy03"); model(7,6,37,1,2,"tbox02",1,1); model(8,6,50,1,2,"tbox01",1,1);
    model(9,5,51,1,2,"enemy01"); model(10,11,52,1,2,"gimick_11",17,10); model(11,8,63,1,2,"lock00",12,9);
    model(12,6,64,1,2,"tboxlock",1,1);
    for (int i=13;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back()=="On disc 53, the entry disc. Left: Emblem on disc 52. Right: nothing. Up: disc 43, empty. Down: Locked Area on disc 63.","s000 et entry");
    prompt(15,"Idle Sky Pirate \u2014 Lv 2. Battle stage: World of Darkness. KP chance: Win battle. Engage / Cancel","s000 et 15 prompt");
    prompt(51,"Phantasmal Girl \u2014 Lv 2. Battle stage: Order's Sanctuary. KP chance: Win battle. Engage / Cancel","s000 et 51 prompt");
    prompt(31,"??? \u2014 Engage this piece to find its true form. Engage / Cancel","s000 et 31 prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Scan: disc 30.","s000 et scan 30: no piece where 012's table puts Phantasmal Harlequin");
    ram[0x095cd41c]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Scan: disc 34.","s000 et scan 34: no piece where 012's table puts Fleeting Flash");
    ram[0x095cd41c]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Scan: disc 33. Emblem \u2014 HP is replenished prior to engaging in battle.","s000 et scan 33 emblem");
    ram[0x095cd41c]=0xFFFFFFFFu;
    // 012's board still selects kEncountersDef (a live piece on 30).
    model(13,3,30,1,2,"enemy05"); model(14,3,34,1,2,"enemy01");
    ram[0x08b83714+0x68]=2; a->on_frame();
    ram[0x08b82a24]=53; ram[0x095d123c]=0x08b82a30u+8u*53u; ram[0x095cd410]=0x08b82a30u+8u*53u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    ram[0x095cd41c]=0x08b82a30u+8u*30u; a->on_frame(); CHECK(said.back()=="Scan: disc 30. Phantasmal Harlequin \u2014 Lv 5. Battle stage: Order's Sanctuary.","012 Encounters table still chosen with a live piece on 30");
    ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Scenario 000's Frozen Continent (live 2026-12-31, key gate 214 on the third field):
  // 18 discs, entry 21, Stigma 3, four two-round party battles.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(50,"x"); c2[48]="Yuna"; tab(2,c2); }
    { std::vector<const char*> d4(20,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level";
      d4[15]="Booster Accessory multiplier is quintupled during battle"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[6]="Stigma of Chaos"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); CHECK(said.back()==want,label); };
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {0,2,3,10,11,12,20,21,22,23,24,25,30,31,32,33,41,42}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*21]=0xC1600000u; ram[0x095cd570+0x40*21+8]=0xC0800000u;    // entry 21 at (-14,-4)
    ram[0x095cd570+0x40*3]=0xC0C00000u; ram[0x095cd570+0x40*3+8]=0xC1400000u;      // Stigma 3 at (-6,-12)
    model(0,6,0,1,2,"tbox01",1,1); model(1,5,2,1,2,"enemy02"); model(2,7,3,1,2,"step",9,6);
    model(3,5,10,1,2,"enemy00"); model(4,11,22,1,2,"gimick_01",15,10); model(5,5,24,1,2,"enemy04");
    model(6,6,25,1,2,"tbox03",1,1); model(7,9,32,1,2,"asist",0,48); model(8,5,42,1,2,"enemy03");
    for (int i=9;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=21; ram[0x095d123c]=0x08b82a30u+8u*21u; ram[0x095cd410]=0x08b82a30u+8u*21u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back()=="On disc 21, the entry disc. Left: disc 20, empty. Right: Emblem on disc 22. Up: disc 11, empty. Down: disc 31, empty.","s000 fc entry");
    prompt(2,"Phantasmal Harlequin and Imaginary Champion \u2014 Lv 51 and Lv 51. Battle stages: Kefka's Tower and Planet's Core. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 fc 2 prompt");
    prompt(10,"Imaginary Brawler and Transient Gunner \u2014 Lv 60 and Lv 60. Battle stages: Planet's Core and Ultimecia's Castle. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 fc 10 prompt");
    prompt(24,"Ephemeral Summoner and False Hero \u2014 Lv 60 and Lv 61. Battle stages: Dream's End and Old Chaos Shrine. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 fc 24 prompt");
    prompt(42,"Imitation Despot and Counterfeit Wraith \u2014 Lv 50 and Lv 50. Battle stages: Pandaemonium - Top Floor and World of Darkness. KP chance: BRV Break within 30 seconds. Engage / Cancel","s000 fc 42 prompt");
    prompt(3,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 fc stigma prompt");
    prompt(32,"Yuna \u2014 Assist Character. Engage / Cancel","s000 fc assist prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.back()=="Scan: disc 22. Emblem \u2014 Booster Accessory multiplier is quintupled during battle.","s000 fc scan 22");
    ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Scenario 000's Gateway of Melting Snows (live 2027-01-01, key gate 215 at (259,345) on
  // the third field): 20 discs sharing Chapter 3's kCh3Melting13Def fingerprint, entry 20,
  // Stigma 35; its own piece models (enemy01 on 12, enemy02 on 24, step on 35) are the
  // signature that keeps the Chapter 3 board on its table.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(50,"x"); c2[6]="Cecil"; c2[48]="Yuna"; tab(2,c2); }
    { std::vector<const char*> d4(30,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[3]="Restores HP and EX Gauge to 100%.";
      d4[5]="Revives KO'd allies and restores some HP."; d4[9]="Engaging this piece finishes the level";
      d4[12]="Locked Area"; d4[15]="Booster Accessory multiplier is quintupled during battle";
      d4[16]="Breakable accessories will not break after battle";
      d4[17]="Chance of a physical hit dealing critical damage is greatly improved";
      d4[18]="Chance of a magic-based attack dealing critical damage is increased";
      d4[25]="Initial bravery for both fighters is increased at start of battle"; tab(4,d4); }
    { std::vector<const char*> n5(20,"x"); n5[1]="Treasure Chest"; n5[3]="Potion"; n5[6]="Stigma of Chaos"; n5[9]="Locked Area"; n5[10]="Emblem"; n5[16]="Phoenix Down"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); if(said.back()!=want) printf("GOT %s [%s]\n", label, said.back().c_str()); CHECK(said.back()==want,label); };
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {0,2,4,10,11,12,13,15,20,21,22,23,24,25,32,33,35,40,42,44}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*20]=0xC1900000u; ram[0x095cd570+0x40*20+8]=0xC0800000u;   // entry 20 at (-18,-4)
    ram[0x095cd570+0x40*35]=0x40000000u; ram[0x095cd570+0x40*35+8]=0x00000000u;   // Stigma 35 at (2,0)
    model(0,6,0,1,2,"locktbox",1,1); model(1,6,2,1,2,"tbox01",1,1); model(2,3,4,1,2,"enemy07");
    model(3,8,10,3,0,"lock",12,9); model(4,11,11,1,2,"gimick_08",15,10); model(5,5,12,1,2,"enemy01");
    model(6,9,13,1,2,"asist",0,6); model(7,6,15,1,2,"Item01",5,16); model(8,11,21,1,2,"gimick_07",16,10);
    model(9,11,22,1,2,"gimick_01",15,10); model(10,11,23,1,2,"gimick_04",17,10); model(11,3,24,1,2,"enemy02");
    model(12,11,24,1,2,"gimick_06",18,10); model(13,3,25,1,2,"enemy03"); model(14,3,32,1,2,"enemy09");
    model(15,11,33,1,2,"gimick_03",25,10); model(16,7,35,1,2,"step",9,6); model(17,6,42,1,2,"Item00",3,3);
    model(18,3,44,1,2,"enemy06");
    for (int i=19;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=20; ram[0x095d123c]=0x08b82a30u+8u*20u; ram[0x095cd410]=0x08b82a30u+8u*20u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back()=="On disc 20, the entry disc. Left: nothing. Right: Emblem on disc 21. Up: disc 10, empty. Down: nothing.","s000 mel entry");
    prompt(12,"Delusory Warlock and Fallacious Tree \u2014 Lv 50 and Lv 51. Battle stages: Lunar Subterrane and The Rift. KP chance: Win within 60 seconds. Engage / Cancel","s000 mel 12 prompt");
    prompt(24,"Transient Witch \u2014 Lv 52. Battle stage: Ultimecia's Castle. KP chance: Win within 60 seconds. Engage / Cancel","s000 mel 24 prompt");
    prompt(32,"Counterfeit Youth \u2014 Lv 61. Battle stage: Crystal Tower. KP chance: Win within 60 seconds. Engage / Cancel","s000 mel 32 prompt");
    prompt(35,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 mel stigma prompt");
    prompt(13,"Cecil \u2014 Assist Character. Engage / Cancel","s000 mel assist prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*22u; a->on_frame(); CHECK(said.back()=="Scan: disc 22. Emblem \u2014 Booster Accessory multiplier is quintupled during battle.","s000 mel scan 22");
    ram[0x095cd41c]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Scan: disc 12. Delusory Warlock and Fallacious Tree \u2014 Lv 50 and Lv 51. Battle stages: Lunar Subterrane and The Rift.","s000 mel scan 12");
    ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  // Scenario 000's Land of Discord, Gateway of Artificial Life (live 2027-01-01, field gate
  // key 230 at the arch (-312,-259.5)): 20 discs sharing the kArtLifeDef/kEpi13ArtDef/
  // kCh9Art13Def layout, entry 30, Stigma 36; its signature {12 enemy03, 35 enemy04, 11
  // tbox04} picks it ahead of those three tables. The engagement panels name the hidden
  // Lv 122-127 ultimate foes; the emblems, chest and Jecht assist read live.
  {
    const uint32_t PL0=0x08b82c60u, DF=0x095ce710u, UI=0x09ae3d2cu, BK=0x0972ad50u, HB=0x099fb5c0u, PB=0x09700000u;
    ram[PB]=0x7373656d; ram[PB+4]=0x6b617020; ram[PB+0xa]=14;
    auto tab=[&](uint32_t t,std::vector<const char*> lines){ uint32_t T=PB+0x1000*(t+1); ram[PB+0x10+8*t]=0x1000*(t+1); ram[T]=(uint32_t)lines.size(); uint32_t off=0x40;
      for(size_t m=0;m<lines.size();m++){ ram[T+2+2*(uint32_t)m]=off; uint32_t a2=T+2*off; size_t len=strlen(lines[m]);
        ram[a2]=2*(uint32_t)(len+1); for(size_t i=0;i<len;i++) ram[a2+2+2*(uint32_t)i]=(uint8_t)lines[m][i]; ram[a2+2+2*(uint32_t)len]=0; off+=(uint32_t)len+2; } };
    { std::vector<const char*> c2(60,"x"); c2[49]="Jecht"; tab(2,c2); }
    { std::vector<const char*> d4(20,"x"); d4[0]="Assist Character"; d4[1]="Contains helpful items."; d4[9]="Engaging this piece finishes the level";
      d4[15]="Equipped item effects are disabled during battle"; d4[16]="Bravery at start of battle is set to 0"; tab(4,d4); }
    { std::vector<const char*> n5(12,"x"); n5[1]="Treasure Chest"; n5[6]="Stigma of Chaos"; n5[10]="Emblem"; tab(5,n5); }
    ram[0x08b41cc0]=UI; ram[UI+0xc8]=BK; ram[BK]=HB; ram[HB]=PB;
    auto model=[&](int i,int type,int grid,int st,int live,const char* md,int desc=-1,int name=-1){ uint32_t r=PL0+0x24*i, d=DF+0xf0*i;
      for (uint32_t b=r; b<r+0x24; b++) ram.erase(b);
      for (uint32_t b=d; b<d+0x40; b++) ram.erase(b);
      ram[r+2]=(uint32_t)st; ram[r+4]=(uint32_t)live; ram[r+0x20]=d;
      size_t ml=0; for (; md[ml]; ml++) ram[d+ml]=(uint8_t)md[ml]; ram[d+ml]=0;
      ram[d+0x12]=(uint16_t)type; ram[d+0x18]=(uint16_t)grid; ram[d+0x3a]=(uint32_t)(desc<0?0xffff:desc); ram[d+0x3c]=(uint32_t)(name<0?0xffff:name); };
    auto prompt=[&](int g,const char* want,const char* label){ ram[0x095cd410]=0x08b82a30u+8u*g; a->on_frame(); if(said.back()!=want) printf("GOT %s [%s]\n", label, said.back().c_str()); CHECK(said.back()==want,label); };
    ram[0x08b83714+0x68]=2; a->on_frame();
    for (int g=0;g<70;g++) ram[0x08b82a30+8*g]=0;
    for (int g=0;g<70;g++) { uint32_t b=0x095cd570u+0x40u*(uint32_t)g; ram.erase(b); ram.erase(b+8); }
    for (int g : {0,5,11,12,14,15,22,24,30,31,32,33,34,35,36,43,44,52,53,61}) ram[0x08b82a30+8*g]=1;
    ram[0x095cd570+0x40*30]=0xC1900000u; ram[0x095cd570+0x40*30+8]=0x00000000u;   // entry 30 at (-18,0)
    ram[0x095cd570+0x40*36]=0x40C00000u; ram[0x095cd570+0x40*36+8]=0x00000000u;    // Stigma 36 at (6,0)
    model(0,6,11,1,2,"tbox04",1,1); model(1,3,12,1,2,"enemy03"); model(2,11,14,1,2,"gimick_03",16,10);
    model(3,11,22,1,2,"gimick_05",15,10); model(4,3,24,1,2,"enemy06"); model(5,11,24,1,2,"gimick_02",16,10);
    model(6,11,33,1,2,"gimick_04",15,10); model(7,11,34,1,2,"gimick_01",16,10); model(8,3,35,1,2,"enemy04");
    model(9,7,36,1,2,"step",9,6); model(10,5,43,1,2,"pt1"); model(11,9,44,1,2,"asist",0,49);
    model(12,3,52,1,2,"enemy05"); model(13,6,53,1,2,"tbox01",1,1);
    for (int i=14;i<32;i++) { uint32_t r=PL0+0x24*i; ram[r+2]=1; ram[r+4]=1; ram[r+0x20]=0; }
    ram[0x08b82a24]=30; ram[0x095d123c]=0x08b82a30u+8u*30u; ram[0x095cd410]=0x08b82a30u+8u*30u; ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x84]=0x095cd080u; ram[0x095cd0c0]=6; ram[0x08b83714+0x68]=20; a->on_frame();
    CHECK(said.back()=="On disc 30, the entry disc. Left: nothing. Right: disc 31, empty. Up: nothing. Down: nothing.","s000 art entry");
    prompt(12,"Phantasmal Harlequin \u2014 Lv 127. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec. Engage / Cancel","s000 art 12 prompt");
    prompt(24,"Capricious Thief \u2014 Lv 124. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec. Engage / Cancel","s000 art 24 prompt");
    prompt(35,"Imaginary Champion \u2014 Lv 127. Battle stage: Planet's Core. KP chance: BRV Break within 60 sec. Engage / Cancel","s000 art 35 prompt");
    prompt(43,"Imitation Liegeman and Counterfeit Youth and Delusory Knight and Counterfeit Wraith and Delusory Warlock \u2014 Lv 122 and Lv 122 and Lv 123 and Lv 126 and Lv 126. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec. Engage / Cancel","s000 art 43 prompt");
    prompt(52,"Transient Witch \u2014 Lv 127. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec. Engage / Cancel","s000 art 52 prompt");
    prompt(36,"Stigma of Chaos \u2014 Engaging this piece finishes the level. Engage / Cancel","s000 art stigma prompt");
    prompt(44,"Jecht \u2014 Assist Character. Engage / Cancel","s000 art assist prompt");
    ram[0x095cd41c]=0x08b82a30u+8u*33u; a->on_frame(); CHECK(said.back()=="Scan: disc 33. Emblem \u2014 Equipped item effects are disabled during battle.","s000 art scan 33 emblem");
    ram[0x095cd41c]=0x08b82a30u+8u*34u; a->on_frame(); CHECK(said.back()=="Scan: disc 34. Emblem \u2014 Bravery at start of battle is set to 0.","s000 art scan 34 emblem");
    ram[0x095cd41c]=0x08b82a30u+8u*14u; a->on_frame(); CHECK(said.back()=="Scan: disc 14. Emblem \u2014 Bravery at start of battle is set to 0.","s000 art scan 14 emblem");
    ram[0x095cd41c]=0x08b82a30u+8u*12u; a->on_frame(); CHECK(said.back()=="Scan: disc 12. Phantasmal Harlequin \u2014 Lv 127. Battle stage: Kefka's Tower.","s000 art scan 12");
    ram[0x095cd41c]=0x08b82a30u+8u*43u; a->on_frame(); CHECK(said.back()=="Scan: disc 43. Imitation Liegeman and Counterfeit Youth and Delusory Knight and Counterfeit Wraith and Delusory Warlock \u2014 Lv 122 and Lv 122 and Lv 123 and Lv 126 and Lv 126. Battle stage: Pandaemonium.","s000 art scan 43");
    ram[0x095cd41c]=0xFFFFFFFFu;
    ram[0x08b83714+0x68]=2; a->on_frame();
  }
  printf("dissidia012 adapter: %d passed, %d failed\n",n-fails,fails); return fails?1:0; }
