// Ends the game in every way it can end, with the mod loaded as a real DLL, and looks at how the process ended and which lines were still written.
//   closing_test            runs everything            closing_test <way> <dll> <tap file>     one ending, in a process of its own
#include <windows.h>
#include <vise.hpp>
#include <cstdio>
#include <fstream>
#include <string>
#include <filesystem>
static vise_host_api_v1 api{};
static int one(const std::string&way,const char*dll,const char*tap){SetEnvironmentVariableA("SMOKE_TAP",tap);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);HMODULE m=LoadLibraryA(dll);if(!m)return 90;
 auto init=(vise_status_t(VISE_CALL*)(const vise_host_api_v1*,vise_plugin_info_v1*))GetProcAddress(m,"vise_plugin_init");auto shut=(void(VISE_CALL*)(const vise_host_api_v1*))GetProcAddress(m,"vise_plugin_shutdown");auto say=(void(*)(int))GetProcAddress(m,"test_lines");if(!init||!shut||!say)return 91;
 api.size=sizeof api;api.abi_major=1;api.abi_minor=1;api.register_tick=[](void*,vise_tick_fn,void*,vise_handle_t*h)->vise_status_t{*h={};*(char*)h=1;return VISE_OK;};api.unregister_tick=[](void*,vise_handle_t)->vise_status_t{return VISE_OK;};api.query_capability=[](void*,vise_str_view_t,int32_t*o)->vise_status_t{*o=0;return VISE_OK;};
 api.resolve_native_name=[](void*,vise_str_view_t,uint64_t*)->vise_status_t{return VISE_ERR_NOT_FOUND;};vise_plugin_info_v1 info{};info.size=sizeof info;if(auto s=init(&api,&info);s!=VISE_OK)return 92;Sleep(300);
 if(way=="again"){for(int i=0;i<3;i++){shut(&api);FreeLibrary(m);m=LoadLibraryA(dll);init=(decltype(init))GetProcAddress(m,"vise_plugin_init");shut=(decltype(shut))GetProcAddress(m,"vise_plugin_shutdown");say=(decltype(say))GetProcAddress(m,"test_lines");info={};info.size=sizeof info;if(init(&api,&info)!=VISE_OK)return 93;}Sleep(300);} // closing within a millisecond of loading cuts off the very first write; that cannot happen in the game
 say(200);
 if(way=="shutdown"){const auto t=GetTickCount64();shut(&api);const auto d=GetTickCount64()-t;FreeLibrary(m);Sleep(400);if(d>1000)return 94;}
 if(way=="unload"){FreeLibrary(m);Sleep(400);}
 if(way=="crash"){Sleep(20);*(volatile int*)nullptr=1;}
 if(way=="killed"){Sleep(20);TerminateProcess(GetCurrentProcess(),7);}
 return 0;}
int main(int ac,char**av){if(ac>3)return one(av[1],av[2],av[3]);char me[MAX_PATH];GetModuleFileNameA(nullptr,me,MAX_PATH);const auto dir=std::filesystem::path(me).parent_path();int bad=0;
 struct{const char*way,*what;DWORD want;}T[]={{"quit","the game is closed, nobody tells the mod",0},{"shutdown","VISE shuts the mod down first",0},{"unload","the mod is unloaded without a word",0},{"again","shut down and loaded again three times, then closed",0},{"crash","the game crashes 20 ms after the last line",0xC0000005},{"killed","the process is killed 20 ms after the last line",7}};
 for(auto&t:T)for(int round=0;round<5;round++){const auto tap=(dir/(std::string("tap_")+t.way+".txt")).string();DeleteFileA(tap.c_str());std::string c="\""+std::string(me)+"\" "+t.way+" \""+(dir/"closing_mod.dll").string()+"\" \""+tap+"\"";STARTUPINFOA si{sizeof si};PROCESS_INFORMATION pi{};if(!CreateProcessA(nullptr,c.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){puts("FAILED to start");return 1;}
  const bool ended=WaitForSingleObject(pi.hProcess,8000)==WAIT_OBJECT_0;DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);if(!ended)TerminateProcess(pi.hProcess,99);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);int n=0,last=0;{std::ifstream f(tap);std::string s;while(std::getline(f,s))if(auto k=s.find("test line ");k!=s.npos){n++;last=atoi(s.c_str()+k+10);}}
  const bool ok=ended&&code==t.want&&n==200&&last==200;if(!ok||round==4)printf("%s %-52s ended %s, code 0x%08lX, %d of 200 last lines written\n",ok?"OK    ":"FAILED",t.what,ended?"by itself":"NOT AT ALL",code,n);bad+=!ok;if(!ok)break;}
 printf(bad?"\n%d FAILED\n":"\nALL GOOD\n",bad);return bad;}
