#include "port_beam_recovery.h"
#include <cstdlib>
static void Check(bool ok) { if (!ok) std::abort(); }
int main() {
 using PortBeamRecovery::Watch;
 Watch w;
 for(int i=0;i<600;i++) Check(!w.Observe(false,1,true,1.f,1.f/60));
 for(int i=0;i<240;i++) Check(!w.Observe(true,1,false,10.f-i*.01f,1.f/60));
 w={}; bool recovered=false;
 for(int i=0;i<360;i++) recovered |= w.Observe(true,1,false,1.f,1.f/60);
 Check(recovered);
 w={}; recovered=false;
 for(int i=0;i<360;i++) recovered |= w.Observe(true,1,true,float(i%60)/60,1.f/60);
 Check(recovered);
 w={};
 for(int i=0;i<240;i++) Check(!w.Observe(true,1,false,0.f,1.f/60));
 for(int i=0;i<1000;i++) Check(!w.Observe(true,1,false,0.f,0.f));
 Check(!w.Observe(false,1,false,0.f,1.f/60));
 for(int i=0;i<240;i++) Check(!w.Observe(true,2,false,0.f,1.f/60));
 w={};
 for(int i=0;i<1000;i++) Check(!w.Observe(true,i/120,false,1.f,1.f/60));
 return 0;
}
