"""Capture CMysterio::AI (0x45EF10), its leaves and CSoftSpot from SpideyPC.exe with patched callees."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

# (name, offset, size, signed). Shared with MysterioAiTests.cs by index.
FIELDS = [
    ('State', 0x31C, 4, 1), ('Substate', 0x320, 4, 1), ('Field328', 0x328, 4, 1), ('Pool', 0x358, 4, 1),
    ('Field35C', 0x35C, 4, 1), ('Mask', 0x370, 4, 1), ('AttackDelay', 0x374, 4, 1), ('Level', 0x378, 4, 1),
    ('HookX', 0x37C, 4, 1), ('HookY', 0x380, 4, 1), ('HookZ', 0x384, 4, 1), ('HookClock', 0x388, 4, 1),
    ('Summon', 0x38C, 4, 1), ('Field390', 0x390, 4, 1), ('LaserTimer', 0x394, 4, 1), ('XaIdle', 0x398, 4, 1),
    ('XaCooldown', 0x39C, 4, 1), ('XaResponse', 0x3A0, 4, 1), ('XaKind', 0x3A4, 4, 1), ('DeathNode', 0x3A8, 4, 1),
    ('Eye0', 0x3AC, 4, 1), ('Eye1', 0x3B0, 4, 1), ('Eye2', 0x3B4, 4, 1), ('LaserSound', 0x3B8, 4, 1),
    ('GrabTaunt', 0x3BC, 4, 1), ('TauntAlt', 0x3C0, 4, 1), ('DeathStartY', 0x3C4, 4, 1), ('SavedFlags', 0x3C8, 4, 1),
    ('Field1F8', 0x1F8, 4, 1), ('Flags218', 0x218, 4, 0), ('Completion', 0x288, 4, 0), ('DeathGround', 0x308, 4, 1),
    ('Health', 0xE2, 2, 1), ('Input', 0x44, 2, 0), ('ItemFlags', 0x04, 2, 0), ('Animation', 0x12A, 2, 0),
    ('Frame', 0x128, 2, 1), ('Finished', 0x142, 1, 0), ('Elapsed', 0x80, 4, 1), ('PosX', 0x08, 4, 1),
    ('PosY', 0x0C, 4, 1), ('PosZ', 0x10, 4, 1), ('AngX', 0x14, 2, 1), ('AngY', 0x16, 2, 1), ('AngZ', 0x18, 2, 1),
    ('ScaleX', 0x28, 2, 1), ('ScaleY', 0x2A, 2, 1), ('ScaleZ', 0x2C, 2, 1), ('Node', 0xDE, 2, 0),
]
SPOT_FIELDS = [
    ('Health', 0xE2, 2, 1), ('Index', 0x324, 4, 1), ('BodyFlags', 0x46, 2, 0), ('DC', 0xDC, 2, 1),
    ('ItemFlags', 0x04, 2, 0), ('PulseStep', 0x328, 4, 1), ('Pulse', 0x32C, 4, 1), ('F194', 0x194, 4, 1),
    ('Behavior', 0x2A8, 4, 0), ('Colour', 0x24, 4, 0), ('Elapsed', 0x80, 4, 1), ('Node', 0xDE, 2, 0),
    ('PosX', 0x08, 4, 1), ('PosY', 0x0C, 4, 1), ('PosZ', 0x10, 4, 1), ('AngX', 0x14, 2, 1), ('AngY', 0x16, 2, 1),
    ('AngZ', 0x18, 2, 1),
]
INDEX = {name: index for index, (name, *_rest) in enumerate(FIELDS)}
SPOT_INDEX = {name: index for index, (name, *_rest) in enumerate(SPOT_FIELDS)}
FUNCTIONS = [0x45EF10, 0x45E450, 0x45E8A0, 0x45D630, 0x45CFF0, 0x45DDE0, 0x45D8E0, 0x45D200, 0x45E700, 0x45DB60,
             0x45E2A0, 0x45CDA0, 0x45CF10, 0x45F940, 0x45FC10, 0x45F700, 0x45B5E0, 0x45C910]
NAMES = ['AI', 'CheckOnSpideyLevel', 'PlayXAPlease', 'KickAttack', 'StompAttack', 'GrabAttack', 'SwipeAttack',
         'FireBoobies', 'DieMyst', 'SnapSpideyToHand', 'ThrowSpidey', 'MonitorAttack', 'RotateToOptimalAttackAngle',
         'SoftSpotHit', 'SoftSpotAI', 'SoftSpotConstruct', 'LaserSetPos', 'Construct']

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <vector>
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
std::map<unsigned,std::vector<unsigned char>>saved;
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;if(!saved.count(a))saved[a]=std::vector<unsigned char>(p,p+5);
 p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void unpatch(unsigned a){std::memcpy((void*)a,saved[a].data(),5);}
void omitUnwind(unsigned start,unsigned end){
 for(unsigned a=start;a+7<=end;a++){auto*p=(unsigned char*)a;
  if(p[0]!=0x64)continue;
  if(p[1]==0xA1&&!*reinterpret_cast<int*>(p+2)){p[0]=0x31;p[1]=0xC0;std::memset(p+2,0x90,4);a+=5;continue;}
  if((p[1]==0x89||p[1]==0x8B)&&(p[2]&0xC7)==0x05&&!*reinterpret_cast<int*>(p+3)){
   int reg=(p[2]>>3)&7;
   if(p[1]==0x8B){p[0]=0x31;p[1]=(unsigned char)(0xC0|reg<<3|reg);std::memset(p+2,0x90,5);}
   else std::memset(p,0x90,7);
   a+=6;}}}
const unsigned THROWN=0x45E3B0,PLAYER_AI=0x1234;
alignas(16) unsigned char actor[0x400],player[0xF20],camera[0x300],glow[0xC0],circle[2][0x100],foot[2][0x40];
alignas(16) unsigned char laser[0x80],ribbon[2][0x48],ribbonPoints[2][3*36];
alignas(16) unsigned char spots[16][0x340],proc[0x40],messages[8][0x20],arena[0x4000];
unsigned arenaUsed;int spotUsed;
void*playerVtable[8];void*glowVtable[4];void*procVtable[4];
std::vector<std::vector<int>>events;
std::deque<int>script;
int seed,underflow;
int pop(){if(script.empty()){underflow++;return 0;}int v=script.front();script.pop_front();return v;}
void*bump(unsigned size){void*p=arena+arenaUsed;arenaUsed+=(size+15)&~15u;std::memset(p,0,size);return p;}
int rnd(int bound){events.push_back({1,bound,seed});int v=bound<=0?0:seed%bound;seed++;return v;}
unsigned char xaPlay(int bank,int track,int priority){events.push_back({2,bank,track,priority});return (unsigned char)pop();}
void __attribute__((thiscall)) attachXa(void*self,int bank,int track){events.push_back({3,self==player?1:0,bank,track});}
unsigned char __attribute__((thiscall)) canTalk(void*){events.push_back({4});return (unsigned char)pop();}
void anim(int clip,int frame){at<unsigned short>(actor,0x12A)=(unsigned short)clip;at<short>(actor,0x128)=(short)frame;actor[0x142]=0;}
void __attribute__((thiscall)) runAnim(void*,int clip,int frame,int){events.push_back({5,clip,frame});anim(clip,frame);}
void __attribute__((thiscall)) cycleAnim(void*,int clip,int){events.push_back({6,clip});at<unsigned short>(actor,0x12A)=(unsigned short)clip;actor[0x142]=0;}
void __attribute__((thiscall)) neutralize(void*){events.push_back({7});}
void*__attribute__((thiscall)) lookAt(void*self,void*,void*body,void*,int mask,int rate,int tol){events.push_back({8,mask,rate,tol,body==player?1:0});return self;}
void*__attribute__((thiscall)) lookYaw(void*self,void*,int yaw,int mask,int rate,int tol){events.push_back({9,yaw,mask,rate,tol});return self;}
void*__attribute__((thiscall)) stateSwitch(void*self,void*,int code){events.push_back({10,code});return self;}
void hookPosition(int*out,unsigned char*super,short*hook){
 int part=(unsigned short)hook[3];events.push_back({11,part,hook[0],hook[1],hook[2]});
 out[0]=at<int>(super,8)+hook[0]*16+part*7;out[1]=at<int>(super,12)+hook[1]*16+part*5;out[2]=at<int>(super,16)+hook[2]*16+part*3;}
int partAngles(void*,int part,short*out,void*){events.push_back({12,part});out[0]=(short)(part*100+7);out[1]=(short)(part*200+11);out[2]=(short)(part*300+13);return 0;}
void stomp(int*p){events.push_back({13,p[0],p[1],p[2]});}
int sfxPos(unsigned id,int*p,int){events.push_back({14,(int)id,p[0],p[1],p[2]});return 77;}
int sfx(unsigned id,int volume,int){events.push_back({15,(int)id,(short)volume});return 55;}
void sfxStop(unsigned handle){events.push_back({16,(int)handle});}
int __attribute__((thiscall)) playerHit(void*,unsigned char*h){
 events.push_back({17,h[0],at<int>(h,4),at<unsigned short>(h,8),at<int>(h,12),at<int>(h,16),at<int>(h,20)});return 0;}
void __attribute__((thiscall)) shake(void*self,int*p,int kind){events.push_back({18,self==camera?1:0,p[0],p[1],p[2],kind});}
unsigned short actuatorTime(int c,int a){events.push_back({19,c,a});return (unsigned short)pop();}
void actuatorOn(int c,int d,int a,int s){events.push_back({20,c,d,a,s});}
bool laserCase;
void*objectCollision(int*s,int*e,int*out,void*list,void*,int scale){
 events.push_back({21,s[0],s[1],s[2],e[0],e[1],e[2],scale,list==player?1:0});if(!pop())return nullptr;
 if(laserCase){out[0]=pop();out[1]=pop();out[2]=pop();}return player;}
void initLine(void*){}
void lineToItem(unsigned char*info,int mode){
 events.push_back({43,at<int>(info,0),at<int>(info,4),at<int>(info,8),at<int>(info,12),at<int>(info,16),at<int>(info,20),mode});
 if(pop()){at<void*>(info,0x68)=info;at<int>(info,0x6C)=pop();at<int>(info,0x70)=pop();at<int>(info,0x74)=pop();
  at<short>(info,0x78)=(short)pop();at<short>(info,0x7A)=(short)pop();at<short>(info,0x7C)=(short)pop();}else at<void*>(info,0x68)=nullptr;}
void flash(int*p,int size,int steep,int r,int g,int b,unsigned char kind){events.push_back({44,p[0],p[1],p[2],size,steep,r,g,b,kind});}
void*__attribute__((fastcall)) spark(void*self,int,int*p,short*normal){events.push_back({45,p[0],p[1],p[2],normal[0],normal[1],normal[2]});return self;}
int ground(int*p,int a,int b,void*){events.push_back({22,p[0],p[1],p[2],a,b});return pop();}
short linkStorage[64];
short*linksPointer(int node){linkStorage[0]=(short)node;return linkStorage;}
void sendPulse(unsigned short*p){events.push_back({23,(short)p[0]});}
void xaVolume(int v){events.push_back({24,v});}
void __attribute__((thiscall)) singleAnim(void*self,int a,int f,int){events.push_back({25,self==player?1:0,a,f});}
void __attribute__((thiscall)) priorToVenom(void*self,int x,int y,int z){events.push_back({26,self==player?1:0,x,y,z});}
void __attribute__((thiscall)) physics(void*,int mode){events.push_back({27,mode});}
void buildTransform(void*super){events.push_back({28,super==actor?0:1});}
void __attribute__((thiscall)) procExecute(void*){events.push_back({29});}
void __attribute__((thiscall)) cleanProcs(void*,int){events.push_back({30});}
void __attribute__((thiscall)) cleanMessages(void*self,int,int){at<void*>(self,0x290)=nullptr;}
int __attribute__((thiscall)) setMode(void*,int mode){events.push_back({32,mode});return 1;}
void __attribute__((thiscall)) tripod(void*,int a,int b,int c){events.push_back({33,a,b,c});}
void __attribute__((thiscall)) setRgb(void*self,unsigned char r,unsigned char g,unsigned char b){events.push_back({34,self==glow?1:0,r,g,b});}
void*__attribute__((thiscall)) fakeSpot(unsigned char*self,void*owner,short health,short node,int index){
 events.push_back({35,health,(unsigned short)node,index});at<short>(self,0xE2)=health;at<unsigned short>(self,0xDE)=(unsigned short)node;
 at<int>(self,0x324)=index;at<void*>(self,0x330)=owner;return self;}
void*__attribute__((thiscall)) laserCtor(void*self){events.push_back({36});return self;}
int __attribute__((thiscall)) laserSetPos(void*self,int*p,short*a){
 events.push_back({37,at<int>(self,96),at<int>(self,76),p[0],p[1],p[2],a[0],a[1],a[2]});return pop();}
void*classNew(unsigned size){if(size==824){if(spotUsed>=16)return nullptr;void*p=spots[spotUsed++];std::memset(p,0,0x340);return p;}return bump(size);}
void*bitNew(unsigned size){return bump(size);}
void*__attribute__((thiscall)) nonRendered(void*self){return self;}
void*__attribute__((thiscall)) smoke(void*self,void*,int,int,int,int,int,int,int,int,int){events.push_back({38});return self;}
void __attribute__((thiscall)) die(void*self,int){events.push_back({39,self==actor?0:1});}
unsigned long long makeHandle(void*p){return (unsigned)p;}
void*recover(void**h){return *h;}
void __attribute__((thiscall)) glowDelete(void*self,int){events.push_back({42,self==glow?1:0});}
void diagnostic(...){}
// CMysterio(i16*, i32) (0x45C910) collaborators that the Core constructor leaves to the scene: no events.
void*__attribute__((thiscall)) squirtRead(void*,void*data){return data;}
void __attribute__((thiscall)) squirtApply(void*,void*){}
void __attribute__((thiscall)) quietInitItem(void*,const char*){}
void*__attribute__((thiscall)) glowCtor(void*,void*){*reinterpret_cast<void**>(glow)=glowVtable;at<int>(glow,0x44)=8;return glow;}
void healthBar(void*,int){}
int modelChecksum(unsigned,int){return 0;}
int linkInfo(int,int*out,int max){int n=pop();for(int i=0;i<n;i++){int node=pop(),type=pop();
 if(i<max){out[4*i]=node;out[4*i+1]=1002;out[4*i+2]=type;out[4*i+3]=0;}}return n<max?n:max;}
alignas(16) unsigned char modelEntry[0x40];void*modelPointer=modelEntry;short squirt[8];
void __attribute__((thiscall)) initItem(void*,const char*name){events.push_back({40,name[4]=='e'?1:0});}
void __attribute__((thiscall)) attachTo(void*,void*){}
void __attribute__((thiscall)) baddyCtor(void*){}
void numbers(const std::vector<int>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
struct Field{unsigned offset,size,sign;};
void write(unsigned char*base,const Field&f,int v){unsigned char*p=base+f.offset;
 if(f.size==1)*p=(unsigned char)v;else if(f.size==2)*reinterpret_cast<short*>(p)=(short)v;else *reinterpret_cast<int*>(p)=v;}
long long read(unsigned char*base,const Field&f){unsigned char*p=base+f.offset;
 return f.size==1?(long long)*p:f.size==2?(f.sign?(long long)*reinterpret_cast<short*>(p):(long long)*reinterpret_cast<unsigned short*>(p))
  :(f.sign?(long long)*reinterpret_cast<int*>(p):(long long)*reinterpret_cast<unsigned*>(p));}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 for(int i=0;i<4096;i++){double a=i*0.001536096911877394;
  reinterpret_cast<short*>(0x610C48)[2*i]=(short)(std::sin(a)*4096);reinterpret_cast<short*>(0x610C48)[2*i+1]=(short)(std::cos(a)*4096);}
@UNWIND@
 patch(0x4E5DA0,(void*)&rnd);patch(0x479EE0,(void*)&xaPlay);patch(0x4603D0,(void*)&attachXa);patch(0x4B9730,(void*)&canTalk);
 patch(0x460C10,(void*)&runAnim);patch(0x460D00,(void*)&cycleAnim);patch(0x4040E0,(void*)&neutralize);patch(0x401180,(void*)&lookAt);
 patch(0x4012F0,(void*)&lookYaw);patch(0x401E60,(void*)&stateSwitch);patch(0x453EE0,(void*)&hookPosition);patch(0x454040,(void*)&partAngles);
 patch(0x45BAE0,(void*)&stomp);patch(0x471EA0,(void*)&sfxPos);patch(0x471C50,(void*)&sfx);patch(0x4723D0,(void*)&sfxStop);
 patch(0x416880,(void*)&shake);patch(0x4794A0,(void*)&actuatorTime);patch(0x4794D0,(void*)&actuatorOn);patch(0x452C30,(void*)&objectCollision);
 patch(0x4E6840,(void*)&ground);patch(0x4E3880,(void*)&linksPointer);patch(0x4DFD30,(void*)&sendPulse);patch(0x4798A0,(void*)&xaVolume);
 patch(0x4C9130,(void*)&singleAnim);patch(0x4B9420,(void*)&priorToVenom);patch(0x404C50,(void*)&physics);patch(0x475F50,(void*)&buildTransform);
 patch(0x4039D0,(void*)&cleanProcs);patch(0x403A90,(void*)&cleanMessages);patch(0x4167F0,(void*)&setMode);patch(0x416300,(void*)&tripod);
 patch(0x40C630,(void*)&setRgb);patch(0x45F700,(void*)&fakeSpot);patch(0x45B3E0,(void*)&laserCtor);patch(0x45B5E0,(void*)&laserSetPos);
 patch(0x455390,(void*)&classNew);patch(0x4088A0,(void*)&bitNew);patch(0x408B10,(void*)&nonRendered);patch(0x412A30,(void*)&smoke);
 patch(0x404320,(void*)&die);patch(0x458360,(void*)&makeHandle);patch(0x4583F0,(void*)&recover);patch(0x4015B0,(void*)&diagnostic);
 patch(0x460020,(void*)&initItem);patch(0x460260,(void*)&attachTo);patch(0x460280,(void*)&attachTo);patch(0x402C00,(void*)&baddyCtor);
 patch(0x4524C0,(void*)&initLine);patch(0x4549A0,(void*)&lineToItem);patch(0x43B410,(void*)&flash);patch(0x45B0E0,(void*)&spark);
 playerVtable[3]=(void*)&playerHit;glowVtable[0]=(void*)&glowDelete;procVtable[1]=(void*)&procExecute;
 const Field fields[]={@FIELDS@};const unsigned count=sizeof fields/sizeof fields[0];
 const Field spotFields[]={@SPOT_FIELDS@};const unsigned spotCount=sizeof spotFields/sizeof spotFields[0];
 const unsigned functions[]={@FUNCTIONS@};
 int fn;
 while(std::cin>>fn){
  int args[4];for(int&a:args)std::cin>>a;
  int clock,difficulty,vibration,whatIf,second;std::cin>>clock>>difficulty>>vibration>>whatIf>>second;
  int px,py,pz,health,radius,action,flags,aiReplaced;std::cin>>px>>py>>pz>>health>>radius>>action>>flags>>aiReplaced;
  std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(camera,0,sizeof camera);
  std::memset(glow,0,sizeof glow);std::memset(circle,0,sizeof circle);std::memset(foot,0,sizeof foot);std::memset(spots,0,sizeof spots);
  std::memset(messages,0,sizeof messages);std::memset(proc,0,sizeof proc);
  events.clear();script.clear();underflow=0;arenaUsed=0;spotUsed=11;
  for(unsigned i=0;i<count;i++){int v;std::cin>>v;write(actor,fields[i],v);}
  int glowPresent,feetPresent,procPresent,circleField[2][2];std::cin>>glowPresent>>feetPresent>>procPresent;
  for(auto&c:circleField)for(int&v:c)std::cin>>v;
  int messageCount;std::cin>>messageCount;void*previous=nullptr;
  for(int i=messageCount-1;i>=0;i--){int code;std::cin>>code;at<int>(messages[i],20)=code;at<void*>(messages[i],8)=previous;previous=messages[i];}
  for(int i=0;i<messageCount;i++){}
  int spotMessageCount;std::cin>>spotMessageCount;std::vector<int>spotMessages(spotMessageCount);for(int&v:spotMessages)std::cin>>v;
  for(int slot=0;slot<11;slot++){int present;std::cin>>present;
   for(unsigned i=0;i<spotCount;i++){int v;std::cin>>v;write(spots[slot],spotFields[i],v);}
   *reinterpret_cast<unsigned*>(spots[slot])=0x53BB88;at<void*>(spots[slot],0x330)=actor;
   at<void*>(actor,0x32C+4*slot)=present?spots[slot]:nullptr;}
  int n;std::cin>>n;for(int i=0;i<n;i++){int v;std::cin>>v;script.push_back(v);}
  std::cin>>seed;
  if(messageCount)at<void*>(actor,0x290)=messages[0];
  if(procPresent){*reinterpret_cast<void**>(proc)=procVtable;at<void*>(actor,0x28C)=proc;}
  if(glowPresent){*reinterpret_cast<void**>(glow)=glowVtable;at<int>(glow,0x44)=8;at<void*>(actor,0x324)=glow;
   if(whatIf)at<void*>(glow,0xB8)=circle[0];
   else{at<void*>(glow,0xB0)=circle[0];at<void*>(glow,0xB4)=circle[1];}
   for(int c=0;c<2;c++){at<int>(circle[c],136)=circleField[c][0];at<int>(circle[c],140)=circleField[c][1];at<int>(circle[c],248)=circleField[c][1];}}
  if(feetPresent){at<void*>(actor,0x360)=foot[0];at<void*>(actor,0x368)=foot[1];}
  *reinterpret_cast<void**>(0x6A9038)=player;at<void**>(player,0)=playerVtable;
  *reinterpret_cast<void**>(0x56F3B8)=camera;*reinterpret_cast<void**>(0x56E998)=nullptr;
  *reinterpret_cast<int*>(0x5FCCF4)=clock;*reinterpret_cast<int*>(0x54D474)=difficulty;*reinterpret_cast<unsigned char*>(0x6828D3)=(unsigned char)vibration;
  *reinterpret_cast<int*>(0x60D880)=second;std::memset((void*)0x60D980,0,16);
  at<int>(player,8)=px;at<int>(player,12)=py;at<int>(player,16)=pz;at<short>(player,0xE2)=(short)health;at<unsigned short>(player,0xDC)=(unsigned short)radius;
  at<int>(player,0xE1C)=action;at<int>(player,0x194)=flags;at<int>(player,0xC6C)=px+1;at<int>(player,0xC70)=py+2;at<int>(player,0xC74)=pz+3;
  at<unsigned>(player,0x554)=aiReplaced?THROWN:PLAYER_AI;at<unsigned>(actor,0x3CC)=aiReplaced?PLAYER_AI:0;
  std::memset(laser,0,sizeof laser);std::memset(ribbon,0,sizeof ribbon);std::memset(ribbonPoints,0,sizeof ribbonPoints);
  laserCase=fn==16;
  unsigned target=functions[fn];int result=0;unsigned char*subject=spots[args[0]&15];
  if(fn==10)reinterpret_cast<void(__attribute__((thiscall))*)(void*,int)>(target)(actor,args[0]);
  else if(fn==9)result=reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(target)(actor);
  else if(fn==11){short table[6]={(short)args[1],0,(short)args[2],0,(short)args[3],0};
   result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,int,short*,int)>(target)(actor,args[0],table,75+args[0]);}
  else if(fn==12)reinterpret_cast<void(__attribute__((thiscall))*)(void*,int,int)>(target)(actor,args[0],args[1]);
  else if(fn==13){alignas(4) unsigned char info[0x20]={};info[0]=(unsigned char)args[1];at<int>(info,4)=args[3];at<unsigned short>(info,8)=(unsigned short)args[2];
   result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,void*)>(target)(subject,info);}
  else if(fn==14){void*prev=nullptr;for(int i=spotMessageCount-1;i>=0;i--){at<int>(messages[4+i],20)=spotMessages[i];at<void*>(messages[4+i],8)=prev;prev=messages[4+i];}
   if(spotMessageCount)at<void*>(subject,0x290)=messages[4];
   reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(target)(subject);}
  else if(fn==15){unpatch(0x45F700);subject=spots[15];std::memset(subject,0,0x340);
   reinterpret_cast<void*(__attribute__((thiscall))*)(void*,void*,int,int,int)>(target)(subject,actor,args[1],args[2],args[0]);
   patch(0x45F700,(void*)&fakeSpot);}
  else if(fn==16){unpatch(0x45B5E0);
   for(int r=0;r<2;r++){at<int>(ribbon[r],64)=3;at<void*>(ribbon[r],68)=ribbonPoints[r];at<void*>(laser,60+4*r)=ribbon[r];}
   at<int>(laser,76)=args[2];at<int>(laser,96)=1;laser[80]=(unsigned char)args[3];at<int>(laser,84)=11;at<int>(laser,88)=22;at<int>(laser,92)=33;
   short angles[3]={(short)args[0],(short)args[1],5};
   result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,void*,short*)>(target)(laser,actor+8,angles);
   patch(0x45B5E0,(void*)&laserSetPos);}
  else if(fn==17){spotUsed=0;subject=spots[15];*reinterpret_cast<void**>(0x6B2454)=&modelPointer;
   patch(0x460330,(void*)&squirtRead);patch(0x4603A0,(void*)&squirtApply);patch(0x460020,(void*)&quietInitItem);
   patch(0x45AAA0,(void*)&glowCtor);patch(0x463610,(void*)&healthBar);patch(0x4C93B0,(void*)&modelChecksum);patch(0x4DFE70,(void*)&linkInfo);
   reinterpret_cast<void*(__attribute__((thiscall))*)(void*,void*,int)>(target)(actor,squirt,at<unsigned short>(actor,0xDE));
   unpatch(0x460330);unpatch(0x4603A0);patch(0x460020,(void*)&initItem);unpatch(0x45AAA0);unpatch(0x463610);unpatch(0x4C93B0);unpatch(0x4DFE70);}
  else reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(target)(actor);
  std::cout<<"{\"laser\":["<<(int)laser[68]<<','<<(int)laser[80]<<','<<at<int>(laser,84)<<','<<at<int>(laser,88)<<','<<at<int>(laser,92);
  for(int r=0;r<2;r++)for(int i=0;i<3;i++)std::cout<<','<<at<int>(ribbonPoints[r],36*i)<<','<<at<int>(ribbonPoints[r],36*i+4)<<','<<at<int>(ribbonPoints[r],36*i+8);
  for(int i=0;i<3;i++)std::cout<<','<<at<unsigned>(ribbonPoints[1],36*i+12);
  std::cout<<"],\"fields\":[";
  for(unsigned i=0;i<count;i++){if(i)std::cout<<',';std::cout<<read(actor,fields[i]);}
  std::cout<<"],\"spots\":[";
  for(int slot=0;slot<11;slot++){if(slot)std::cout<<',';unsigned char*p=at<unsigned char*>(actor,0x32C+4*slot);
   std::cout<<'[';if(p){std::cout<<1;for(unsigned i=0;i<spotCount;i++)std::cout<<','<<read(p,spotFields[i]);}else std::cout<<0;std::cout<<']';}
  std::cout<<"],\"subject\":[";for(unsigned i=0;i<spotCount;i++){if(i)std::cout<<',';std::cout<<read(subject,spotFields[i]);}
  unsigned ai=at<unsigned>(player,0x554);
  std::cout<<"],\"player\":["<<at<int>(player,8)<<','<<at<int>(player,12)<<','<<at<int>(player,16)<<','<<at<int>(player,0x194)<<','
   <<(ai==THROWN?1:ai==PLAYER_AI?2:ai==0?0:-1)<<','<<at<int>(player,0xE1C)<<','<<(at<unsigned>(actor,0x3CC)?1:0);
  for(int i=0;i<9;i++)std::cout<<','<<at<short>(player,0x164+2*i);
  std::cout<<"],\"globals\":["<<at<int>(camera,0x2A4)<<','<<(*reinterpret_cast<void**>(0x56E998)==actor?1:0)<<','<<*reinterpret_cast<int*>(0x60D880)
   <<','<<(*reinterpret_cast<void**>(0x60D980)?1:0)<<','<<(*reinterpret_cast<void**>(0x60D988)?1:0)<<','<<(at<void*>(actor,0x324)?1:0)<<"],\"glow\":[";
  for(int i=0;i<3;i++)std::cout<<at<int>(glow,16+4*i)<<',';std::cout<<at<int>(glow,0xA4);
  for(int i=0;i<16;i++)std::cout<<','<<at<int>(glow,0x5C+4*i);
  for(int c=0;c<2;c++)std::cout<<','<<at<int>(circle[c],136)<<','<<at<int>(circle[c],140)<<','<<at<int>(circle[c],248);
  std::cout<<"],\"feet\":[";
  for(int f=0;f<2;f++){if(f)std::cout<<',';std::cout<<at<int>(foot[f],8)<<','<<at<int>(foot[f],12)<<','<<at<int>(foot[f],16)<<','
   <<at<short>(foot[f],20)<<','<<at<short>(foot[f],22)<<','<<at<short>(foot[f],24);}
  std::cout<<"],\"ret\":"<<result<<",\"unused\":"<<script.size()<<",\"underflow\":"<<underflow<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}
  std::cout<<"]}\n";
 }
}
'''

LEAVES = FUNCTIONS + [0x45E3B0]


def spot(present=1, **fields):
    values = [0] * len(SPOT_FIELDS)
    values[SPOT_INDEX['BodyFlags']] = 0x216
    values[SPOT_INDEX['Elapsed']] = 2
    values[SPOT_INDEX['DC']] = 150
    for name, value in fields.items():
        values[SPOT_INDEX[name]] = value
    return [present, *values]


def case(fn, args=(0, 0, 0, 0), clock=0x100, difficulty=1, vibration=0, what_if=0, second=0,
         player=(0, 0, 0), player_health=100, radius=40, action=0, player_flags=0x55, ai_replaced=0,
         glow=1, feet=1, proc=0, circles=((50, 0), (60, 1)), messages=(), spot_messages=(), spots=None,
         script=(), seed=0, **fields):
    values = [0] * len(FIELDS)
    values[INDEX['Health']] = 10000
    values[INDEX['Elapsed']] = 2
    values[INDEX['Level']] = 2
    values[INDEX['AttackDelay']] = 10
    values[INDEX['XaIdle']] = 1200
    values[INDEX['PosX']] = 1000 << 12
    values[INDEX['PosY']] = -500 << 12
    values[INDEX['PosZ']] = 2000 << 12
    values[INDEX['ScaleX']] = values[INDEX['ScaleY']] = values[INDEX['ScaleZ']] = 4096
    values[INDEX['Node']] = 14
    for name, value in fields.items():
        values[INDEX[name]] = value
    slots = spots if spots is not None else {}
    spot_rows = []
    for slot in range(11):
        spot_rows.append(slots.get(slot, spot(0)))
    return dict(fn=fn, args=list(args), globals=[clock, difficulty, vibration, what_if, second],
                player=[*player, player_health, radius, action, player_flags, ai_replaced], fields=values,
                world=[glow, feet, proc, *[v for c in circles for v in c]], messages=list(messages),
                spotMessages=list(spot_messages), spots=spot_rows, script=list(script), seed=seed)


def first_phase():
    return {slot: spot(Health=100, Index=slot, Node=66 + slot) for slot in range(8)}


def eyes(both=True):
    result = {8: spot(Health=130, Index=8, Node=93), 10: spot(Health=130, Index=10, Node=106, DC=0, BodyFlags=0x206)}
    if both:
        result[9] = spot(Health=130, Index=9, Node=94)
    return result


def cases():
    near = (1000 << 12, -500 << 12, 2100 << 12)
    low = (1000 << 12, -400 << 12, 2300 << 12)
    band1 = (1200 << 12, -1000 << 12, 2300 << 12)
    band2 = (1200 << 12, -1500 << 12, 2300 << 12)
    band3 = (900 << 12, -2100 << 12, 1500 << 12)
    result = []
    add = result.append
    # CheckOnSpideyLevel (0x45E450)
    for player, level, delay, f390, state, flags, difficulty in [
        (low, 2, 10, 0, 1, 0, 1), (band1, 2, 10, 0, 1, 0, 0), (band2, 2, 0, 0, 1, 2, 2), (band3, 2, 10, 0, 1, 0, 3),
        (band3, 3, 1, 0, 1, 0, 1), (band3, 3, 1, 0, 2, 0, 1), (low, 0, 0, 0, 1, 2, 1), (band1, 1, 0, 0, 1, 2, 1),
        (band2, 2, 0, 0, 1, 2, 1), (band3, 3, 0, 0, 1, 2, 1), (band3, 3, 0, 0, 1, 0x10, 1), (band3, 3, 0, 0, 1, 0x14, 1),
        (low, 0, 5, 30, 1, 0, 1), (low, 0, 5, 1, 1, 0, 1), (band3, 3, 0, 0, 7, 2, 1), (band3, 3, 0, 0, 1, 0x12, 1),
    ]:
        add(case(1, player=player, Level=level, AttackDelay=delay, Field390=f390, State=state, Flags218=flags,
                 difficulty=difficulty, spots={**first_phase(), **eyes()}))
    add(case(1, player=band3, Level=3, Flags218=2, State=1, spots=eyes(False) | {8: spot(0)}))
    add(case(1, player=band3, Level=3, Flags218=2, State=1, spots={9: spot(Health=130, Index=9)}))
    # PlayXAPlease (0x45E8A0)
    for fields, script, seed in [
        (dict(XaResponse=10), (), 0), (dict(XaResponse=2), (1, 1), 0), (dict(XaResponse=2), (1, 1), 1),
        (dict(XaResponse=2), (0,), 0), (dict(XaResponse=2, XaKind=1, State=4), (1,), 0),
        (dict(XaResponse=2, XaKind=1, State=4), (1,), 1), (dict(XaResponse=2, XaKind=1, State=3), (), 0),
        (dict(XaResponse=2, XaKind=7), (), 0), (dict(Mask=0x1FFF), (), 0), (dict(XaIdle=10), (), 0),
        (dict(XaIdle=2, XaCooldown=5), (), 0), (dict(XaIdle=2, State=1), (1, 1), 0),
        (dict(XaIdle=2, State=2), (1, 1), 0), (dict(XaIdle=2, State=1), (0,), 0),
    ]:
        add(case(2, script=script, seed=seed, **fields))
    for seed in range(13):
        for extra in (dict(), dict(Level=0, Field35C=5), dict(Mask=0x1000)):
            add(case(2, XaIdle=2, State=1, script=(1, 1, 1), seed=seed, **extra))
    add(case(2, XaIdle=2, State=1, script=(1, 0), seed=12))
    add(case(2, XaIdle=2, State=1, Mask=13, script=(1, 1), seed=3))
    # Leaves with their substates.
    for fn, state, sub, extra in [
        (3, 2, 0, {}), (3, 2, 0, dict(seed=1)), (3, 2, 1, dict(Frame=30)), (3, 2, 1, dict(Frame=36, Field1F8=14)),
        (3, 2, 2, dict(Frame=41, Field1F8=17, player=near)), (3, 2, 2, dict(Frame=41, Field1F8=17, player=near, action=2)),
        (3, 2, 2, dict(Frame=41, Field1F8=17, player=near, XaCooldown=3, Finished=1)),
        (3, 2, 2, dict(Frame=41, Field1F8=17, player=band3)), (3, 2, 2, dict(Frame=41, Flags218=8, Finished=1)),
        (3, 2, 3, dict(Finished=1)), (3, 2, 5, {}),
        (4, 3, 0, {}), (4, 3, 0, dict(seed=1)), (4, 3, 1, dict(Frame=30)), (4, 3, 1, dict(Frame=41, Animation=7, Level=0)),
        (4, 3, 1, dict(Frame=41, Animation=6, Level=0, action=4)), (4, 3, 1, dict(Frame=41, Animation=6, Level=1, Finished=1)),
        (4, 3, 2, dict(Finished=1)), (4, 3, 3, {}),
        (6, 5, 0, {}), (6, 5, 0, dict(seed=1)), (6, 5, 1, dict(Frame=30)), (6, 5, 1, dict(Frame=44, HookClock=0xFF, Field1F8=8)),
        (6, 5, 1, dict(Frame=44, HookClock=0xFF, Field1F8=8, script=(1,))),
        (6, 5, 1, dict(Frame=49, HookClock=0x50, Field1F8=5)), (6, 5, 2, dict(Frame=48, Field1F8=5, Finished=1)),
        (6, 5, 2, dict(Frame=48, Field1F8=5, Flags218=8)), (6, 5, 4, {}),
        (8, 9, 0, dict(script=(-3000 << 12,))), (8, 9, 0, dict(glow=0, script=(-3000 << 12,))), (8, 9, 1, {}),
        (8, 9, 1, dict(Finished=1)), (8, 9, 2, dict(DeathStartY=-500 << 12, DeathGround=-100 << 12)),
        (8, 9, 2, dict(DeathStartY=-500 << 12, DeathGround=-100 << 12, ScaleX=320, ScaleY=320, ScaleZ=320, clock=0x111)),
        (8, 9, 3, dict(Finished=1, DeathNode=120)), (8, 9, 3, {}), (8, 9, 4, {}), (8, 9, 6, {}),
    ]:
        args = dict(extra)
        add(case(fn, State=state, Substate=sub, **args))
    for clock in (0x100, 0x123, 0x2FF):
        add(case(8, State=9, Substate=2, clock=clock, DeathStartY=-700 << 12, DeathGround=-50 << 12, ScaleX=3000, ScaleZ=2000))
    # FireBoobies (0x45D200)
    for sub, extra in [
        (0, dict(LaserSound=9)), (0, dict(seed=1)), (1, {}), (1, dict(Completion=1, Field1F8=-1)),
        (1, dict(Completion=1, Field1F8=1, LaserSound=4)), (2, dict(LaserTimer=5)), (2, dict(LaserTimer=1, player=band3)),
        (2, dict(LaserTimer=1, player=(5000 << 12, -2100 << 12, 1500 << 12))), (2, dict(LaserTimer=3, Completion=1)),
        (2, dict(LaserTimer=3, Level=2)), (2, dict(LaserTimer=3, Level=3, script=(0, 0))),
        (2, dict(LaserTimer=3, Level=3, script=(1,))), (2, dict(LaserTimer=3, Level=3, script=(0, 1))), (3, {}),
    ]:
        for difficulty in ((0, 1, 2, 3) if sub == 1 else (1,)):
            add(case(7, State=6, Substate=sub, difficulty=difficulty, spots={**eyes()}, **extra))
    add(case(7, State=6, Substate=1, Completion=1, Field1F8=1, spots={8: spot(Health=130, Index=8)}))
    add(case(7, State=6, Substate=2, LaserTimer=3, Level=3, spots={9: spot(Health=130, Index=9)}, script=(0,)))
    add(case(7, State=6, Substate=2, LaserTimer=3, Level=3, spots={}))
    # GrabAttack (0x45DDE0)
    for sub, extra in [
        (0, {}), (1, dict(Frame=10)), (1, dict(Frame=25, player_health=0)), (1, dict(Frame=25, HookClock=0x50)),
        (1, dict(Frame=80, HookClock=0x50)), (1, dict(Frame=25, HookClock=0xFF, script=(1,), XaCooldown=4)),
        (1, dict(Frame=25, HookClock=0xFF, script=(1,), XaCooldown=4, Finished=1)),
        (2, dict(Finished=1)), (2, {}), (3, dict(Finished=1)), (12, dict(Finished=1)), (4, {}),
        (5, dict(player=band3)), (5, dict(player=band3, Finished=1)), (6, dict(Finished=1)), (7, dict(Finished=1)),
        (8, dict(Finished=1)), (8, dict(Field1F8=1)), (9, dict(Frame=20, player=band3)), (9, dict(Frame=26, player=band3)),
        (10, dict(Frame=45, player=band3, ai_replaced=1, SavedFlags=0x77)), (10, dict(Frame=30, player=band3, Field1F8=1)),
        (11, dict(action=4)), (11, dict(action=3, Finished=1)),
    ]:
        add(case(5, State=4, Substate=sub, **extra))
    for seed in range(3):
        for alternate, taunt in ((0, 0), (1, 0), (1, seed), (0, seed)):
            for script in ((1, 1), (1, 0)):
                add(case(5, State=4, Substate=1, Frame=25, HookClock=0xFF, TauntAlt=alternate, GrabTaunt=taunt,
                         script=script, seed=seed))
    # SnapSpideyToHand, ThrowSpidey, MonitorAttack, Rotate
    for f1f8, player in ((0, band3), (1, band3), (0, (1000 << 12, -500 << 12, 2000 << 12))):
        add(case(9, Field1F8=f1f8, player=player))
    for argument in (0, 1):
        add(case(10, args=(argument, 0, 0, 0), ai_replaced=1, SavedFlags=0x1234, player=band3))
    for args, clock_field, script in [((5, 600, 0, 0), 0x50, ()), ((5, 600, 0, 0), 0xFF, (1,)), ((8, 0, 300, 800), 0xFF, (0,)),
                                      ((14, 0, 2600, -3000), 0xFF, (1,))]:
        add(case(11, args=args, HookClock=clock_field, HookX=5, HookY=6, HookZ=7, script=script))
    for args, player in [((-270, 40, 0, 0), band1), ((270, 40, 0, 0), band2), ((185, 50, 0, 0), (-3000 << 12, 0, -9000 << 12)),
                         ((-2000, 5, 0, 0), (4000 << 12, 0, 2000 << 12))]:
        for angle in (0, 1500, 3500):
            add(case(12, args=args, player=player, AngY=angle))
    # CSoftSpot Hit / AI / constructor
    for index, health, damage, flags, f218, others in [
        (0, 100, 30, 4, 0, ()), (0, 100, 60, 4, 0, ()), (0, 40, 60, 4, 0, ()), (2, 100, 30, 2, 0, ()),
        (8, 130, 30, 4, 4, (9, 10)), (8, 20, 30, 4, 4, (9, 10)), (8, 20, 30, 4, 4, ()), (10, 20, 30, 4, 4, (8,)),
        (10, 20, 30, 4, 4, ()), (7, 101, 1, 4, 0, ()), (9, 1, 200, 4, 0, ()),
    ]:
        slots = {index: spot(Health=health, Index=index)}
        for other in others:
            slots[other] = spot(Health=130, Index=other)
        add(case(13, args=(index, flags, damage, 3), Flags218=f218, Pool=500, spots=slots))
    for index, step, pulse, health, messages, seed in [
        (0, 5, 100, 100, (), 0), (0, 5, 128, 100, (), 0), (1, -5, 22, 80, (), 0), (1, -5, 18, 40, (), 1),
        (3, -4, 25, 100, (5,), 0), (7, 3, 50, 100, (2, 5), 0), (8, 0, 0, 130, (5, 5), 0), (2, 0, 0, 50, (1,), 0),
    ]:
        add(case(14, args=(index, 0, 0, 0), spots={index: spot(Health=health, Index=index, PulseStep=step, Pulse=pulse)},
                 spot_messages=messages, seed=seed))
    for index, difficulty in ((0, 1), (5, 0), (6, 2), (8, 1), (10, 1), (10, 0)):
        add(case(15, args=(index, 100 + index, 66 + index, 0), difficulty=difficulty, seed=index))
    # CMysterioLaser::SetPos (0x45B5E0)
    far = (9000 << 12, 9000 << 12, 9000 << 12)
    for angles, damage, spark, script, clock in [
        ((0, 0), 20, 0, (0, 0), 0x100), ((300, 1024), 20, 0, (0, 0), 0x100), ((-400, 2900), 33, 1, (0, 0), 0x100),
        ((0, 0), 20, 0, (1, 1100 << 12, -500 << 12, 1500 << 12, 100, -4090, 50, 0), 0x100),
        ((0, 0), 20, 1, (1, 1100 << 12, -500 << 12, 1500 << 12, 100, -3000, 50, 0), 0x100),
        ((100, 300), 20, 0, (0, 1, 1020 << 12, -510 << 12, 1900 << 12), 0x101),
        ((100, 300), 25, 1, (1, 1100 << 12, -500 << 12, 1500 << 12, 1, 2, 3, 1, 1050 << 12, -505 << 12, 1800 << 12), 0x100),
    ]:
        add(case(16, args=(*angles, damage, spark), clock=clock, script=script))
    # AI (0x45EF10)
    for fields, kw in [
        (dict(State=0), {}), (dict(State=0, Flags218=1), {}), (dict(State=1), {}), (dict(State=1, Substate=1, Finished=1), {}),
        (dict(State=1, Substate=2), {}), (dict(State=7), {}), (dict(State=7, Substate=1, Frame=60), {}),
        (dict(State=7, Substate=1, Frame=50), {}), (dict(State=7, Substate=2, Finished=1), {}), (dict(State=7, Substate=3), {}),
        (dict(State=8, Substate=1, Finished=1), {}), (dict(State=8, Substate=2), {}), (dict(State=12), {}),
        (dict(State=1, Input=1, Eye0=93, Eye1=0, Eye2=106), dict(spots=first_phase())),
        (dict(State=1, Input=1, Eye0=93, Eye1=94, Eye2=106, Flags218=1), dict(ai_replaced=1, player=band3)),
        (dict(State=1, Flags218=0x41), dict(ai_replaced=1)), (dict(State=1, Flags218=0x40), {}),
        (dict(State=1, Summon=1), {}), (dict(State=1, Summon=1, Flags218=4), {}),
        (dict(State=1, XaCooldown=3, Field328=1, Field35C=1), dict(messages=(17, 3), LaserSound=5)),
        (dict(State=9, LaserSound=5), dict(messages=(17, 12))), (dict(State=9, LaserSound=5), dict(messages=(10, 17))),
        (dict(State=1), dict(proc=1)),
        (dict(State=1), dict(spots=eyes())), (dict(State=1), dict(spots={10: eyes()[10]}, script=(1, 1))),
        (dict(State=1), dict(spots={10: eyes()[10]}, script=(1, 0))),
        (dict(State=1, XaCooldown=5), dict(spots={10: eyes()[10]})),
        (dict(State=1), dict(spots={10: spot(Health=130, Index=10, DC=150)})),
        (dict(State=1), dict(spots={10: eyes()[10]}, glow=0, script=(0,))),
        (dict(State=1), dict(spots={10: eyes()[10]}, what_if=1, circles=((0, 0), (0, 0)), script=(0,))),
        (dict(State=1), dict(spots={**first_phase(), **eyes()}, feet=0)),
        (dict(State=1, AttackDelay=1), dict(player=band1)), (dict(State=1, AttackDelay=0, Flags218=2), dict(player=band2)),
    ]:
        add(case(0, **{**fields, **kw}))
    for state in range(2, 10):
        add(case(0, State=state, Substate=0, script=(-3000 << 12,), spots=eyes()))
    # CMysterio(i16*, i32) (0x45C910): Trig_GetLinkInfoList scripted as (count, node, type...).
    for links, seed in [
        ([], 0), ([(70, 1), (71, 2), (72, 3), (73, 4), (74, 5), (75, 6), (76, 7), (77, 8)], 3),
        ([(80, 0), (81, 12), (82, 1), (83, 9), (84, 10), (85, 11), (86, 3)], 5),
        ([(90, 2), (91, -3), (92, 12), (93, 0), (94, 11)], 7),
        ([(95, 12), (96, 12), (97, 9)], 1),
    ]:
        add(case(17, script=(len(links), *[v for link in links for v in link]), seed=seed))
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    names = Path.home() / 'Documents/spidey-work/idbs/spideypc_names.txt'
    labels = ('def_', 'jpt_', 'loc_', 'locret_', 'byte_', 'word_', 'dword_', 'off_', 'unk_', 'stru_', 'asc_', 'a')
    starts = sorted(int(address, 16) for address, name in
                    (line.split(': ', 1) for line in names.read_text().splitlines() if line[:1].isdigit())
                    if int(address, 16) < 0x530000 and not name.startswith(labels))
    unwind = []
    for start in LEAVES:
        end = next(value for value in starts if value > start)
        unwind.append(f' omitUnwind(0x{start:X},0x{end:X});')
    source = (CPP.replace('@UNWIND@', '\n'.join(unwind))
              .replace('@FIELDS@', ','.join(f'{{0x{offset:X},{size},{signed}}}' for _, offset, size, signed in FIELDS))
              .replace('@SPOT_FIELDS@', ','.join(f'{{0x{offset:X},{size},{signed}}}' for _, offset, size, signed in SPOT_FIELDS))
              .replace('@FUNCTIONS@', ','.join(f'0x{address:X}' for address in FUNCTIONS)))
    corpus = cases()
    rows = []
    for c in corpus:
        row = [c['fn'], *c['args'], *c['globals'], *c['player'], *c['fields'], *c['world'], len(c['messages']), *c['messages'],
               len(c['spotMessages']), *c['spotMessages']]
        for spot_row in c['spots']:
            row.extend(spot_row)
        row.extend([len(c['script']), *c['script'], c['seed']])
        rows.append(' '.join(map(str, row)))
    with tempfile.TemporaryDirectory(prefix='openspidey-mysterio-ai-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(source)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                         input=('\n'.join(rows) + '\n').encode())
    fixture = [dict(input=c, expected=json.loads(line)) for c, line in zip(corpus, output.decode().splitlines(), strict=True)]
    image = args.original_exe.read_bytes()
    pe = int.from_bytes(image[0x3C:0x40], 'little')
    sections = pe + 24 + int.from_bytes(image[pe + 20:pe + 22], 'little')
    table = None
    for index in range(int.from_bytes(image[pe + 6:pe + 8], 'little')):
        section = sections + index * 40
        address = 0x400000 + int.from_bytes(image[section + 12:section + 16], 'little')
        size = int.from_bytes(image[section + 16:section + 20], 'little')
        raw = int.from_bytes(image[section + 20:section + 24], 'little')
        if address <= 0x54DEE0 and 0x54E0EC <= address + size:
            table = list(image[raw + 0x54DEE0 - address:raw + 0x54E0EC - address])
    out = root / 'modern/OpenSpidey.Tests/Fixtures/mysterio-ai.json'
    out.write_text(json.dumps(dict(names=NAMES, fields=[name for name, *_ in FIELDS], spotFields=[name for name, *_ in SPOT_FIELDS], table=table,
                                   cases=fixture), separators=(',', ':')) + '\n')
    print(f'Captured {len(fixture)} original CMysterio/CSoftSpot cases.')


if __name__ == '__main__':
    main()
