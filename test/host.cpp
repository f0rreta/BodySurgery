// Anfitriao de teste: um VISE, um vise-menu e um jogo a fingir. Carrega o .asi verdadeiro.
#include <vise.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#define CHECK(c) do{ ++total; if(!(c)){ ++bad; printf("FALHOU l.%d: %s\n",__LINE__,#c);} }while(0)
#include "../src/bones.inc"
int total=0,bad=0; static int ROWS_N=0;
static uint8_t* img; static uint8_t mem[65536];
struct Dof{uint32_t id,type;uint16_t pad,slot;}; static Dof dofs[900]; static float frame[900]; static std::map<uint32_t,int> at; static int writes=0;
static uint32_t who=0xD058819F; static bool loading=false; static vise_tick_fn tickfn; static std::string lastlog;
static uintptr_t from_id(uint32_t id){ return id==77?(uintptr_t)mem:0; }
static void set_param(uintptr_t s,uint32_t id,float v){ if(s!=(uintptr_t)mem+0x4000){++bad;puts("store errado");} if(!at.count(id)){++bad;puts("id errado");return;} frame[dofs[at[id]].slot]=v; ++writes; }
static float& val(uint32_t id){ return frame[dofs[at[id]].slot]; }
template<class T> void wr(size_t o,T v){ memcpy(mem+o,&v,sizeof v); }
static uint8_t* page(uint32_t rva){ return (uint8_t*)VirtualAlloc(img+rva,64,MEM_COMMIT,PAGE_EXECUTE_READWRITE),img+rva; }
static void movjmp(uint8_t*&p,void*f){ *p++=0x48;*p++=0xb8;memcpy(p,&f,8);p+=8;*p++=0xff;*p++=0xe0; }
static void VISE_CALL hlog(void*,vise_log_level_t,vise_str_view_t m){ lastlog.assign(m.data,m.len); printf("  log: %s\n",lastlog.c_str()); }
static vise_status_t VISE_CALL regtick(void*,vise_tick_fn f,void*,vise_handle_t*h){ tickfn=f; h->id=1; return VISE_OK; }
static vise_status_t VISE_CALL unreg(void*,vise_handle_t){ tickfn=0; return VISE_OK; }
static int natives=0; static float wet=-1; static int cleared=0;
static uint32_t jo(const char*s){uint32_t h=0;for(;*s;++s){h+=(uint8_t)*s;h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;return h+(h<<15);}
constexpr int NBONE=2+sizeof BONES/sizeof*BONES+2; static uint32_t bid[NBONE]; static int16_t par[NBONE]; alignas(16) static uint8_t sk[2][0x200]; alignas(16) static uint8_t part[0x80]; alignas(16) static float bufs[2][(2*NBONE+1)*12+NBONE];
static int cur=0; static int updates=0; static bool move=false; static float phase=0;
static int16_t* lay(int k){return (int16_t*)(bufs[k]+(2*NBONE+1)*12);} static float* loc(int k,int b){return bufs[k]+lay(k)[b]*12;} static float* glo(int k,int b){return bufs[k]+(NBONE+1+lay(k)[b])*12;}
static int bn(const char*n){uint32_t h=jo(n);for(int i=0;i<NBONE;++i)if(bid[i]==h)return i;return -1;}
static void qr(const float*q,const float*v,float*o){float t[3]={2*(q[1]*v[2]-q[2]*v[1]),2*(q[2]*v[0]-q[0]*v[2]),2*(q[0]*v[1]-q[1]*v[0])};o[0]=v[0]+q[3]*t[0]+q[1]*t[2]-q[2]*t[1];o[1]=v[1]+q[3]*t[1]+q[2]*t[0]-q[0]*t[2];o[2]=v[2]+q[3]*t[2]+q[0]*t[1]-q[1]*t[0];}
static void c_update(uintptr_t o){ ++updates; int k=o==(uintptr_t)sk[1]; for(int b=0;b<NBONE;++b){ float*l=loc(k,b),*g=glo(k,b); if(par[b]<0){memcpy(g,l,48);continue;} float*p=glo(k,par[b]); float v[3]={l[4]*p[8],l[5]*p[9],l[6]*p[10]},t[3]; qr(p,v,t); for(int a=0;a<3;++a)g[4+a]=p[4+a]+t[a]; memcpy(g,b==1?l:p,16); g[8]=l[8]*p[8];g[9]=l[9]*p[9];g[10]=l[10]*p[10]; } }
static void anim(int k,int b){ float*l=loc(k,b); l[0]=l[1]=l[2]=0;l[3]=1; l[4]=.1f;l[5]=.03f+.0001f*b;l[6]=.04f; if(!b){l[4]=0;l[5]=move?.15f*sinf(phase):0;l[6]=1;} if(b==1){l[2]=l[3]=.70710678f;} }
static uint64_t c_pose(uintptr_t o,void*,void*){ int k=o==(uintptr_t)sk[1]; for(int b=0;b<NBONE;++b) if(b<2||!strstr(b-2<(int)(sizeof BONES/sizeof*BONES)?BONES[b-2].name:"x","bm_")) anim(k,b); c_update(o); return 0x1234; }
static bool c_bone(uintptr_t,uint32_t id,int*out){ for(int i=0;i<NBONE;++i)if(bid[i]==id){*out=i;return true;} return false; }
static void layout(int k,int shift){ for(int b=0;b<NBONE;++b)lay(k)[b]=(b+shift)%NBONE; for(int b=0;b<NBONE;++b){anim(k,b);float*l=loc(k,b);l[8]=l[9]=l[10]=1;} c_update((uintptr_t)sk[k]); }
typedef uint64_t(*PF)(uintptr_t,void*,void*); static PF detour=0; static int hooks=0; static bool refuse=false;
static uint64_t pose(int k){ PF f=detour?detour:(PF)(img+0x04DA5740); return f((uintptr_t)sk[k],bufs,bufs); } static double sum=0; static int steps=0;
static vise_status_t VISE_CALL native(void*,uint64_t h,vise_native_ctx_v1*c){ ++natives; if(h==0x8F175D3406300A44ull){float f;memcpy(&f,&c->args[2],4);wet=f;CHECK(c->arg_count==3&&c->args[0]==11&&c->args[1]==22);c->return_count=0;return VISE_OK;} if(h==0x255BC181638DF889ull){++cleared;CHECK(c->arg_count==2);return VISE_OK;} if(h==0x6471F11FF69D8A77ull){c->return_count=2;c->returns[0]=11;c->returns[1]=22;return VISE_OK;} c->return_count=1; c->returns[0]= h==0x6BB683FC651CCE47ull?who: h==0x6F9A64F38E2B40A7ull?loading:0; return VISE_OK; }
static vise_status_t VISE_CALL image(void*,vise_target_image_info_v1*i){ i->base_address=(uint64_t)img; i->image_size=184995840; return VISE_OK; }
static vise_status_t VISE_CALL cap(void*,vise_str_view_t,int32_t*o){*o=1;return VISE_OK;}
static vise_status_t VISE_CALL reghook(void*,const vise_hook_desc_v1*d,vise_handle_t*h){ if(refuse)return VISE_ERR_NOT_SUPPORTED; CHECK(d->size==sizeof*d&&!memcmp(img+d->target_rva,d->expected,d->expected_len)&&!detour); *d->original=(void*)(img+d->target_rva); detour=(PF)d->detour; h->id=9; ++hooks; return VISE_OK; }
static void run(int ms){ DWORD t=GetTickCount(); while(GetTickCount()-t<(DWORD)ms){ if(tickfn){LARGE_INTEGER x,y,q;QueryPerformanceCounter(&x);tickfn(0,.005);QueryPerformanceCounter(&y);QueryPerformanceFrequency(&q);double u=(y.QuadPart-x.QuadPart)*1e6/q.QuadPart;if(u>1.5){sum+=u;++steps;}}  phase+=.12f; pose(cur); Sleep(5);} }
typedef void* (*F)(const char*); typedef void(*V)(const char*,float); typedef void(*A)(const char*); typedef float(*G)(const char*); typedef int(*C)();
static bool near_(float a,float b){return fabsf(a-b)<1e-3f;}
int main(int, char** av){
  SetConsoleOutputCP(65001);
  img=(uint8_t*)VirtualAlloc(0,184995840,MEM_RESERVE,PAGE_NOACCESS);
  static const uint8_t A1[]={0x48,0x83,0xec,0x28,0xe8,0x17,0,0,0,0x48,0x85,0xc0,0x74,0x09,0x48,0x8b,0xc0,0x48,0x83,0xc4,0x28,0xc3,0x90,0x48,0x83,0xc4,0x28,0xc3};
  uint8_t*p=page(0x04D9FA40); memcpy(p,A1,sizeof A1); p+=0x20; movjmp(p,(void*)from_id);
  static const uint8_t B1[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x58, 0x48,0x83,0xc4,0x58,0x5b,0x5d,0x5f,0x5e,0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f};
  p=page(0x04F95310); memcpy(p,B1,sizeof B1); p+=sizeof B1; movjmp(p,(void*)set_param);
  *page(0x0ABC3B18)=2; *page(0x099A9FE8)=3; *page(0x0A95DF30)=4;
  auto stub=[&](uint32_t rva,std::initializer_list<uint8_t> b,void*f){ uint8_t*p=page(rva); for(uint8_t x:b)*p++=x; movjmp(p,f); };
  stub(0x04DA5740,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x28,1,0,0,0x48,0x81,0xc4,0x28,1,0,0,0x5b,0x5d,0x5f,0x5e,0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f},(void*)c_pose);
  stub(0x04DA4DB0,{0x56,0x57,0x48,0x83,0xec,0x28,0x8b,0x81,0xd4,1,0,0,0x85,0xc0,0x7e,0x4a,0x48,0x83,0xc4,0x28,0x5f,0x5e},(void*)c_update);
  stub(0x000746E0,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x38,0x48,0x83,0xc4,0x38,0x5b,0x5d,0x5f,0x5e,0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f},(void*)c_bone);
  static int* curp=&cur; stub(0x00100000,{},(void*)+[](uintptr_t)->uintptr_t{return (uintptr_t)sk[*curp];});
  uint8_t* vt=page(0x00200000); page(0x00200000+0xA8); *(uintptr_t*)(vt+0xA8)=(uintptr_t)img+0x00100000;
  bid[0]=1;bid[1]=2;par[0]=-1;par[1]=0; for(int i=2;i<NBONE;++i){par[i]=1;bid[i]=i-2<(int)(sizeof BONES/sizeof*BONES)?jo(BONES[i-2].name):jo(i==NBONE-2?"sec_l_full_breast":"sec_r_full_breast");}
  *(uintptr_t*)(part+0x40)=(uintptr_t)par; for(int k=0;k<2;++k){ *(uintptr_t*)sk[k]=(uintptr_t)bufs[k]; *(uintptr_t*)(sk[k]+0x18)=(uintptr_t)part; *(int*)(sk[k]+0x1D0)=NBONE; *(int*)(sk[k]+0x1D4)=NBONE; *(int*)(sk[k]+0x1D8)=NBONE; layout(k,k*7); }
  uintptr_t m=(uintptr_t)mem; *(uintptr_t*)page(0x0AB56E38)=m+0x8000;
  wr(0x8000,(uintptr_t)img+0x00200000); auto gsize=[&](float v){ for(size_t o:{size_t(0x8040),size_t(0x9160)}){ wr(o+28,v-1.f); wr(o+44,v-1.f);} }; auto size=[&](size_t o=0x8040){ float v; memcpy(&v,mem+o+28,4); return v+1.f; }; wr(0x8028,m+0x9000); gsize(.942f); wr(0x8000+0x20,(uintptr_t)0x111111); wr(0x8000+0x9C,(uint32_t)77);
  memset(mem+0x18,0x1E,0x80); mem[0x18+12+2]=5; wr(0xA0+40,m+0x1000); wr(0x1008,m+0x2000);
  memset(mem+0x2018,0x1E,0x80); mem[0x2018+18]=1; wr(0x20A8,m+0x3000); wr(0x3018,m+0x3800); mem[0x3800+0xC0+4]=2; wr(0x3800+0x10+16,m+0x4000);
  static const uint32_t ids[]={0x722b3991,0xe79422cf,0xefc858c0,0x74a5940e,0xb65f7951,0x1d70bfc2,0x4c92b04a,0xb3925c52,0xfbc18785,0x47164eb7,0x7e5f130b,0x49c5ac98,0x0978bf99,0x596b89f1,0xb0c81e7f,0x9ffec641,0x334633c1,0xefc4dbff,0x6d8264ca,0xfb039566,0x525a6395,0x7636ca63,0xc8a41369,0x5a7029e5,0x083e8443,0x860a629a,0x2267feeb,0x798aa11f,0xf8ca1901,0x33c4e1ea,0xfc1aaed3,0x3f088cd7,0x97d111cf,0xab82da7b,0x9e37dc2e,0x37657a6b,0xc0fd5915,0xa981e727,0xa064c82b,0x9b89a2b0,0xf9bc636e,0x12b6dd5f,0x377b0101,0x48f90678,0x8a7d0c78,0xb2efcb7f,0xb3e7142f,0x36c800c8,0xf9dc7b4c,0xc7717edf,0xa1aede2a,0x6c83d62b,0xa64a2b22,0xee16a69c,0x5a502ae2};
  int n=0; for(;n<560;++n) dofs[n]={0x10000u+n,0x2DEEFADDu,0,(uint16_t)n}; for(uint32_t id:ids){ dofs[n]={id,0x2DEEFADDu,0,(uint16_t)n}; at[id]=n++; }
  wr(0x4020,(uintptr_t)dofs); wr(0x4050,(uint32_t)n); wr(0x4068,(uintptr_t)frame);
  auto game=[&](bool jason){ for(uint32_t id:ids) val(id)=0; val(0x2267feeb)=jason?.7f:.4f; val(0x12b6dd5f)=.1f; val(0x6c83d62b)=.2f; };
  game(false); frame[7]=9.f;
  HMODULE menu=LoadLibraryA("vise-menu.asi"); CHECK(menu);
  auto set=(V)GetProcAddress(menu,"t_set"); auto press=(A)GetProcAddress(menu,"t_press"); auto get=(G)GetProcAddress(menu,"t_get"); auto count=(C)GetProcAddress(menu,"t_count"); auto text=(const char*(*)(const char*))GetProcAddress(menu,"t_text");
  vise_host_api_v1 h{}; h.size=sizeof h; h.abi_major=1; h.abi_minor=10; h.log=hlog; h.register_tick=regtick; h.unregister_tick=unreg; h.invoke_native=native; h.target_image=image; h.query_capability=cap; h.register_hook=reghook;
  HMODULE mod; auto start=[&]{ mod=LoadLibraryA(av[1]); if(!mod){printf("LoadLibrary %lu\n",GetLastError());exit(1);} vise_plugin_info_v1 i{}; CHECK(((vise_plugin_entry_fn)(void*)GetProcAddress(mod,"vise_plugin_init"))(&h,&i)==VISE_OK); CHECK(i.abi_minor<=10&&i.size==sizeof i); };
  auto stop=[&]{ detour=0; ((vise_plugin_shutdown_fn)(void*)GetProcAddress(mod,"vise_plugin_shutdown"))(&h); FreeLibrary(mod); };
  auto photo=[&](float butt){ return near_(val(0xf9bc636e),.37f+.10f)&&near_(val(0x12b6dd5f),.1f)&&near_(val(0x377b0101),.35f)&&near_(val(0x8a7d0c78),.28f)&&near_(val(0xb3e7142f),.32f)&&near_(val(0x0978bf99),.48f)&&near_(val(0x2267feeb),butt)&&near_(val(0xb65f7951),.25f); };
  puts("1. ini das fotos aplicado ao arrancar"); start(); run(300); CHECK(writes==0); run(900); CHECK(photo(.6f)); CHECK(writes<=20); ROWS_N=count(); printf("  linhas: %d\n",ROWS_N); CHECK(near_(get("Hips fat"),.48f)); CHECK(hooks==0); CHECK(GetFileAttributesA("BodySurgery.ini")!=INVALID_FILE_ATTRIBUTES); printf("  estado: %s\n",text("Status"));
  puts("2. em repouso nao escreve nada"); int w=writes,nn=natives; run(1000); CHECK(writes==w); printf("  natives por segundo: %d\n",natives-nn); CHECK(natives-nn<=36);
  run(8000); sum=0; steps=0; run(2000); double idle=sum/steps; puts("3. mexer sem Aplicar nao muda o corpo"); set("Butt size",.5f); run(300); CHECK(near_(val(0x5a502ae2),0)); CHECK(strstr(text("Status"),"1 change to apply")); press("Apply"); run(200); CHECK(near_(val(0x5a502ae2),.5f)); CHECK(strstr(text("Status"),"applied"));
  puts("4. negativo usa a entrada menos; limites"); set("Breast size",-.4f); set("Hip width",1.5f); press("Apply"); run(200); CHECK(near_(val(0x377b0101),0)&&near_(val(0x48f90678),.4f)); CHECK(near_(val(0x6c83d62b),1.5f));
  puts("5. cancelar"); set("Breast height",-1.f); press("Discard changes"); run(200); CHECK(near_(get("Breast height"),.47f)); CHECK(near_(val(0xf9bc636e),.47f));
  puts("6. o jogo repoe o corpo (mudar de roupa)"); set("Breast size",.35f); set("Hip width",0); set("Butt size",0); press("Apply"); run(200); CHECK(near_(val(0x6c83d62b),.2f)); game(false); run(250); CHECK(photo(.6f));
  puts("7. gordura geral soma-se"); set("Body fat (all parts together)",.1f); press("Apply"); run(200); CHECK(near_(val(0x0978bf99),.58f)&&near_(val(0xefc858c0),.1f)&&near_(val(0x377b0101),.35f)); set("Body fat (all parts together)",0); press("Apply"); run(200); CHECK(near_(val(0xefc858c0),0));
  puts("8. ligar/desligar"); press("Enabled"); run(300); CHECK(near_(val(0x2267feeb),.4f)&&near_(val(0x0978bf99),0)); press("Enabled"); run(300); CHECK(photo(.6f));
  puts("9. hot-reload nao soma duas vezes"); stop(); start(); run(1200); CHECK(photo(.6f)); CHECK(count()==ROWS_N);
  puts("10. troca para Jason no mesmo ped, com restos da Lucia"); who=0x072B3FF4; run(1200); CHECK(near_(val(0x0978bf99),0)&&near_(val(0x377b0101),0)); CHECK(near_(get("Hips fat"),0)); game(true); run(400); set("Butt muscle",.1f); press("Apply"); run(300); CHECK(near_(val(0x2267feeb),.8f));
  puts("11. de volta a Lucia"); who=0xD058819F; game(false); run(1200); CHECK(photo(.6f)); CHECK(near_(get("Hips fat"),.48f));
  puts("12. ecra de carregamento: nao toca"); loading=true; run(200); w=writes; game(false); run(800); CHECK(writes==w); loading=false; run(1200); CHECK(photo(.6f));
  puts("13. base que chega tarde"); loading=true; run(200); for(uint32_t id:ids) val(id)=0; loading=false; run(900); game(false); run(600); CHECK(photo(.6f));
  puts("14. o jogo anima um controlo: o mod desiste"); w=writes; { DWORD t=GetTickCount(); while(GetTickCount()-t<13000){ val(0x377b0101)=.05f+.1f*sinf(GetTickCount()*.01f); run(15);} } printf("  escritas: %d\n",writes-w); w=writes; for(int i=0;i<20;++i){ val(0x377b0101)=.05f; run(20);} CHECK(writes==w); CHECK(near_(val(0x0978bf99),.48f)); printf("  estado: %s\n",text("Status"));
  auto sec=[&](int k){ ((void(*)(const char*,int))GetProcAddress(menu,"t_list"))("Section",k); run(150); }; auto vis=(int(*)(const char*))GetProcAddress(menu,"t_visible"); auto shown=(C)GetProcAddress(menu,"t_shown");
  val(0x377b0101)=0; puts("A. seccoes"); sec(0); CHECK(vis("Waist")&&!vis("Hips fat")&&vis("Bone proportions")); sec(3); CHECK(!vis("Waist")&&vis("Hips fat")&&!vis("Motion")); for(int k=0;k<9;++k){sec(k);printf("  %d:%d",k,shown());} puts("");
  puts("B. regionais e partes novas"); set("Thighs fat",.2f); set("Regional fat",.5f); set("Regional muscle",-.4f); set("Cleavage",-.3f); set("Belly roundness",.6f); press("Apply"); run(200); CHECK(near_(val(0x525a6395),.2f+.95f*.5f)); CHECK(near_(val(0x722b3991),.375f)); CHECK(near_(val(0x083e8443),-.36f)); CHECK(near_(val(0x2267feeb),.4f+.2f-.3f)); CHECK(near_(val(0xc7717edf),.3f)&&near_(val(0xf9dc7b4c),0)); CHECK(near_(val(0xa1aede2a),.6f));
  puts("C. Return to Defaults so nesta seccao, e so com Apply"); sec(4); press("Return to Defaults (this section)"); run(150); CHECK(near_(get("Thighs fat"),0)&&near_(get("Cleavage"),-.3f)); CHECK(near_(val(0x525a6395),.675f)); set("Regional fat",0); set("Regional muscle",0); press("Apply"); run(200); CHECK(near_(val(0x525a6395),0));
  puts("D. Surprise me"); sec(2); press("Surprise me (this section)"); run(150); CHECK(near_(get("Thighs fat"),0)); CHECK(fabsf(get("Belly fat"))+fabsf(get("Belly muscle"))+fabsf(get("Love handles"))>0); for(const char*l:{"Belly fat","Belly muscle","Belly roundness","Love handles"})CHECK(fabsf(get(l))<=.4001f); press("Discard changes"); run(150); CHECK(near_(get("Belly roundness"),.6f));
  puts("E. altura"); CHECK(near_(size(),.942f)); set("Height and build",1.05f); press("Apply"); run(200); CHECK(near_(size(),1.05f)&&near_(size(0x9160),1.05f)); gsize(.942f); run(30); CHECK(near_(size(),1.05f)); press("Enabled"); run(250); CHECK(near_(size(),.942f)); press("Enabled"); run(250); CHECK(near_(size(),1.05f)); stop(); start(); run(1200); set("Height and build",.942f); press("Apply"); run(250); CHECK(near_(size(),.942f)&&near_(size(0x9160),.942f));
  puts("F. pele molhada"); set("Wet skin",80); press("Apply"); run(300); CHECK(near_(wet,.8f)); set("Wet skin",0); press("Apply"); run(300); CHECK(cleared==1); wet=-1; run(700); CHECK(wet==-1&&cleared==1);
  auto L=[&](const char*n){return loc(cur,bn(n));}; auto base=[&](const char*n){return .03f+.0001f*bn(n);};
  puts("G. proporcoes: escala sem acumular"); CHECK(hooks==0); set("Waist",120); set("Left thigh",80); press("Apply"); run(400); CHECK(hooks==1); for(int i=0;i<2000;++i)pose(cur); CHECK(near_(L("bm_stomach")[9],1.2f)&&near_(L("bm_stomach")[10],1.2f)&&near_(L("bm_stomach")[8],1)); CHECK(near_(L("bm_l_thigh")[9],.8f)&&near_(L("bm_r_thigh")[9],1)); { float b=base("gm_u01_c_spine0_cb"),len=sqrtf(b*b+.0016f); CHECK(fabsf(L("gm_u01_c_spine0_cb")[5]-(b+b/len*.006f))<1e-5f); } CHECK(pose(cur)==0x1234);
  puts("H. roupa e bracos"); set("Clothes at the hips",2.f); set("Arm length",3.f); set("Shoulder width (each side)",1.f); press("Apply"); run(300); { float b=base("gm_l01_c_pelvis_cb"),len=sqrtf(b*b+.0016f); CHECK(fabsf(L("gm_l01_c_pelvis_cb")[5]-(b+b/len*.02f))<1e-5f); b=base("skel_l_forearm"); len=sqrtf(.01f+b*b+.0016f); CHECK(fabsf(L("skel_l_forearm")[4]-.1f*(1+.015f/len))<1e-5f); b=base("skel_l_upperarm"); len=sqrtf(.01f+b*b+.0016f); CHECK(fabsf(L("skel_l_upperarm")[4]-.1f*(1+.01f/len))<1e-5f); }
  puts("I. o jogo troca a ordem dos ossos (outra roupa) e o esqueleto"); { std::vector<float> keep(bufs[0],bufs[0]+sizeof bufs[0]/4); } layout(0,31); run(300); CHECK(near_(L("bm_stomach")[9],1.2f)&&near_(L("bm_r_thigh")[9],1)); cur=1; run(1400); CHECK(near_(L("bm_stomach")[9],1.2f)); cur=0; run(1400); CHECK(near_(L("bm_stomach")[9],1.2f));
  puts("J. hot-reload nao acumula escala"); stop(); CHECK(near_(L("bm_stomach")[9],1)); start(); run(1300); CHECK(near_(L("bm_stomach")[9],1.2f));
  puts("K. movimento"); set("Breast bounce",100); set("Butt bounce",100); set("Butt height",10); press("Apply"); run(1500); { float*l=L("sec_l_full_breast"); CHECK(fabsf(l[5]-base("sec_l_full_breast"))<2e-4f); float*g=glo(cur,bn("bm_l_butt")); CHECK(near_(g[6],1+.04f+.04f+.01f)); } move=true; float peak=0,gp=0; for(int i=0;i<250;++i){ run(8); float dx=L("sec_l_full_breast")[4]-.1f,dy=L("sec_l_full_breast")[5]-base("sec_l_full_breast"); float d=sqrtf(dx*dx+dy*dy); if(d>peak)peak=d; float q=L("gm_bra_l_strap01_c")[4]-.1f; if(fabsf(q)>gp)gp=fabsf(q); } printf("  balanco maximo %.1f mm, roupa %.1f mm\n",peak*1000,gp*1000); CHECK(peak>.002f&&peak<=.0501f&&gp>.001f); move=false; run(3000); CHECK(fabsf(L("sec_l_full_breast")[5]-base("sec_l_full_breast"))<1e-3f);
  { LARGE_INTEGER a,b,f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); for(int i=0;i<20000;++i)pose(cur); QueryPerformanceCounter(&b); double w=(b.QuadPart-a.QuadPart)*1e6/f.QuadPart/20000; QueryPerformanceCounter(&a); for(int i=0;i<20000;++i)((PF)(img+0x04DA5740))((uintptr_t)sk[cur],bufs,bufs); QueryPerformanceCounter(&b); printf("  custo na pose, tudo ligado: %.1f us\n",w-(b.QuadPart-a.QuadPart)*1e6/f.QuadPart/20000); }
  puts("L. duas threads: poses sem parar enquanto se aplica"); { static volatile bool go=true; HANDLE th=CreateThread(0,0,+[](void*)->DWORD{ while(go)pose(cur); return 0; },0,0,0); for(int i=0;i<40;++i){ set("Waist",(float)(80+i)); press("Apply"); for(int q=0;q<8;++q){tickfn(0,.01);Sleep(3);} } go=false; WaitForSingleObject(th,INFINITE); CloseHandle(th); run(300); CHECK(near_(L("bm_stomach")[9],1.19f)); }
  puts("M. largar tudo"); press("Reset everything"); run(400); CHECK(near_(L("bm_stomach")[9],1)&&near_(L("bm_l_thigh")[9],1)); pose(cur); CHECK(near_(L("skel_l_forearm")[4],.1f)); updates=0; pose(cur); CHECK(updates==1);
  puts("N. outro mod ja usa a pose"); stop(); refuse=true; start(); run(1200); set("Waist",120); set("Hips fat",.2f); press("Apply"); run(300); CHECK(near_(val(0x0978bf99),.2f)); CHECK(strstr(text("Status"),"except fit and motion")); printf("  estado: %s\n",text("Status")); refuse=false; press("Reset everything"); run(200);
  puts("15. repor tudo"); val(0x377b0101)=0; press("Reset everything"); run(300); CHECK(near_(val(0x2267feeb),.4f)&&near_(val(0x0978bf99),0)&&near_(val(0x12b6dd5f),.1f)); CHECK(frame[7]==9.f);
  puts("16. Modmee carregado: para"); HMODULE mm=LoadLibraryA("modmee.asi"); CHECK(mm); set("Hips fat",.3f); press("Apply"); run(300); CHECK(near_(val(0x0978bf99),0)); CHECK(strstr(text("Status"),"modmee")); FreeLibrary(mm); mm=LoadLibraryA("corpo_leve.asi"); CHECK(mm); run(200); CHECK(strstr(text("Status"),"corpo_leve")); FreeLibrary(mm);
  puts("17. ped invalido"); *(uintptr_t*)(img+0x0AB56E38)=0xdead0000; w=writes; run(900); CHECK(writes==w); stop();
  puts("18. outro codigo de jogo"); img[0x04F95310]=0x90; start(); w=writes; run(500); CHECK(writes==w); stop(); CHECK(count()==0);
  LARGE_INTEGER a,b,f; img[0x04F95310]=0x41; *(uintptr_t*)(img+0x0AB56E38)=m+0x8000; start(); run(1200); QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); for(int i=0;i<100000;++i) tickfn(0,.001); QueryPerformanceCounter(&b); printf("custo medio por tick: %.3f us\n",(b.QuadPart-a.QuadPart)*1e6/f.QuadPart/100000); stop();
  printf("leitura completa em repouso, no Wine: %.0f us (%d)\n",idle,steps);
  printf("%d verificacoes, %d falhas\n",total,bad); return bad!=0; }
