#include <vise_menu_ext.h>
#include <windows.h>
#include <map>
#include <string>
struct R{int k=0;std::string label,text;float v=0;int on=0; int vis=1;void*u=0;void*fn=0;}; static std::map<uint64_t,R> rows; static uint64_t nx=1;
static uint64_t add(int k,const char*l,uint64_t*o){ rows[nx].k=k; rows[nx].label=l; return *o=nx++; }
static R& by(const char*l){ for(auto&[h,r]:rows) if(r.label==l) return r; static R z; return z; }
#define C VISE_CALL
static vise_status_t C sub(const char*,const char*,const char*,uint64_t*o){*o=9999;return VISE_OK;} static vise_status_t C unsub(uint64_t){rows.clear();return VISE_OK;}
static vise_status_t C act(const char*,const char*l,const char*,vise_menu_action_fn f,void*u,uint64_t*o){auto h=add(1,l,o);rows[h].fn=(void*)f;rows[h].u=u;return VISE_OK;}
static vise_status_t C tog(const char*,const char*l,const char*,int32_t i,vise_menu_toggle_fn f,void*u,uint64_t*o){auto h=add(2,l,o);rows[h].fn=(void*)f;rows[h].u=u;rows[h].on=i;return VISE_OK;}
static vise_status_t C flt(const char*,const char*l,const char*,float i,float lo,float hi,float,vise_menu_float_fn f,void*u,uint64_t*o){if(!(lo<=i&&i<=hi))return VISE_ERR_INVALID_ARG;auto h=add(3,l,o);rows[h].fn=(void*)f;rows[h].u=u;rows[h].v=i;return VISE_OK;}
static vise_status_t C hdr(const char*,const char*l,uint64_t*o){add(4,l,o);return VISE_OK;} static vise_status_t C info(const char*,const char*l,const char*t,uint64_t*o){rows[add(5,l,o)].text=t;return VISE_OK;}
static vise_status_t C sf(uint64_t h,float v){rows.at(h).v=v;return VISE_OK;} static vise_status_t C st(uint64_t h,const char*t){rows.at(h).text=t;return VISE_OK;}
static vise_status_t C sv(uint64_t h,int32_t v){rows.at(h).vis=v;return VISE_OK;} static vise_status_t C lst(const char*,const char*l,const char*,const char*const*o2,uint32_t n,int32_t i,vise_menu_int_fn f,void*u,uint64_t*o){if(n>64||!o2[n-1]||i<0)return VISE_ERR_INVALID_ARG;auto h=add(6,l,o);rows[h].fn=(void*)f;rows[h].u=u;return VISE_OK;}
static vise_menu_ext_v1 T{};
extern "C" { __declspec(dllexport) const vise_menu_ext_v1* C vise_menu_get_ext_v1(){T.size=sizeof T+16;T.abi_major=1;T.abi_minor=3;T.register_submenu=sub;T.unregister_submenu=unsub;T.register_action=act;T.register_toggle=tog;T.register_float=flt;T.register_header=hdr;T.register_info=info;T.set_float=sf;T.set_info_text=st;T.set_visible=sv;T.register_list=lst;return &T;}
__declspec(dllexport) void t_set(const char*l,float v){R&r=by(l);r.v=v;((vise_menu_float_fn)r.fn)(r.u,v);}
__declspec(dllexport) void t_press(const char*l){R&r=by(l);if(r.k==2)((vise_menu_toggle_fn)r.fn)(r.u,r.on=!r.on);else((vise_menu_action_fn)r.fn)(r.u);}
__declspec(dllexport) float t_get(const char*l){return by(l).v;} __declspec(dllexport) int t_count(){return (int)rows.size();} __declspec(dllexport) const char* t_text(const char*l){return by(l).text.c_str();}
__declspec(dllexport) void t_list(const char*l,int v){R&r=by(l);((vise_menu_int_fn)r.fn)(r.u,v);} __declspec(dllexport) int t_visible(const char*l){return by(l).vis;} __declspec(dllexport) int t_shown(){int n=0;for(auto&[h,r]:rows)n+=r.vis;return n;} }
