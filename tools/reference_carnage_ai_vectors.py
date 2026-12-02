"""Capture CCarnage::AI (0x41C7F0), its state leaves, Hit, Grab and TugImpulse from SpideyPC.exe with patched callees."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

# (name, buffer, offset, size, signed). Buffers: a actor, p player, c camera, b sonic bubble, g absolute.
# Size 9 marks a pointer slot read as nonzero/zero; size 10 compares the global with the actor's address.
FIELDS = [
    ('State', 'a', 0x31C, 4, 1), ('Substate', 'a', 0x320, 4, 1), ('Field324', 'a', 0x324, 4, 1), ('Field328', 'a', 0x328, 4, 1),
    ('Electrified', 'a', 0x32C, 9, 0), ('Field330', 'a', 0x330, 4, 1), ('Field334X', 'a', 0x334, 4, 1),
    ('Field334Y', 'a', 0x338, 4, 1), ('Field334Z', 'a', 0x33C, 4, 1), ('Field340', 'a', 0x340, 4, 1),
    ('Path', 'a', 0x344, 9, 0), ('Bubble', 'a', 0x348, 4, 1), ('Field350', 'a', 0x350, 4, 1), ('Field354', 'a', 0x354, 4, 1),
    ('Field358', 'a', 0x358, 4, 1), ('Field35C', 'a', 0x35C, 4, 1), ('Field360', 'a', 0x360, 4, 1), ('Field364', 'a', 0x364, 4, 1),
    ('Field36C', 'a', 0x36C, 1, 0), ('Field370X', 'a', 0x370, 4, 1), ('Field370Y', 'a', 0x374, 4, 1), ('Field370Z', 'a', 0x378, 4, 1),
    ('Field1F8', 'a', 0x1F8, 4, 1), ('Field218', 'a', 0x218, 4, 0), ('Field21E', 'a', 0x21E, 2, 1),
    ('Reg0', 'a', 0x222, 2, 1), ('Reg1', 'a', 0x224, 2, 1), ('Reg2', 'a', 0x226, 2, 1), ('Reg3', 'a', 0x228, 2, 1),
    ('Field240X', 'a', 0x240, 4, 1), ('Field240Y', 'a', 0x244, 4, 1), ('Field240Z', 'a', 0x248, 4, 1),
    ('LastHitKind', 'a', 0x318, 4, 1), ('Completion', 'a', 0x288, 4, 0), ('Behavior', 'a', 0x2A8, 4, 0),
    ('BodyFlags', 'a', 0x46, 2, 0), ('InputFlags', 'a', 0x44, 2, 0), ('MinorRadius', 'a', 0xDC, 2, 0),
    ('HiddenParts', 'a', 0x194, 4, 0), ('Health', 'a', 0xE2, 2, 1), ('ItemFlags', 'a', 0x04, 2, 0),
    ('PosX', 'a', 0x08, 4, 1), ('PosY', 'a', 0x0C, 4, 1), ('PosZ', 'a', 0x10, 4, 1),
    ('VelX', 'a', 0x60, 4, 1), ('VelY', 'a', 0x64, 4, 1), ('VelZ', 'a', 0x68, 4, 1),
    ('AngleX', 'a', 0x14, 2, 1), ('AngleY', 'a', 0x16, 2, 1), ('AngleZ', 'a', 0x18, 2, 1),
    ('AngVelX', 'a', 0x88, 2, 1), ('AngVelY', 'a', 0x8A, 2, 1), ('AngVelZ', 'a', 0x8C, 2, 1),
    ('AngAccX', 'a', 0x8E, 2, 1), ('AngAccY', 'a', 0x90, 2, 1), ('AngAccZ', 'a', 0x92, 2, 1),
    ('Animation', 'a', 0x12A, 2, 0), ('Frame', 'a', 0x128, 2, 1), ('Finished', 'a', 0x142, 1, 0), ('Elapsed', 'a', 0x80, 4, 1),
    ('TrapWeb', 'a', 0x104, 4, 0), ('TugWeb', 'a', 0x10C, 4, 0),
    ('CameraSpin', 'c', 0x2A4, 4, 1), ('CameraRadius', 'c', 0x2A8, 4, 1), ('BossRelated', 'g', 0x56E998, 10, 0),
    ('BubbleScale', 'b', 0x28, 2, 1), ('BubbleFlags', 'b', 0x05, 1, 0),
    ('BladePosX', 'd', 0x08, 4, 1), ('BladePosY', 'd', 0x0C, 4, 1), ('BladePosZ', 'd', 0x10, 4, 1),
    ('BladeVelX', 'd', 0x60, 4, 1), ('BladeVelY', 'd', 0x64, 4, 1), ('BladeVelZ', 'd', 0x68, 4, 1),
    ('BladeAngleX', 'd', 0x14, 2, 1), ('BladeAngleY', 'd', 0x16, 2, 1), ('BladeAngleZ', 'd', 0x18, 2, 1),
    ('BladeElapsed', 'd', 0x80, 4, 1), ('BladeStraight', 'd', 0xF8, 1, 0), ('BladeStep', 'd', 0xFC, 4, 1),
    ('BladeSteps', 'd', 0x100, 4, 1), ('BladeDelta', 'd', 0x104, 4, 1),
] + [(f'BladeP{point}{axis}', 'd', 0x108 + 12 * point + 4 * index, 4, 1) for point in range(4) for index, axis in enumerate('XYZ')] + [
    ('TrailDead', 'e', 0x54, 4, 1),
]
INDEX = {name: index for index, (name, *_rest) in enumerate(FIELDS)}
# (address, kind): kind 'hit', 'grab', 'tug' or 0 for a plain thiscall leaf.
FUNCTIONS = [
    (0x41BD50, 'hit'), (0x41C3B0, 'grab'), (0x41F5A0, 'tug'), (0x41C0C0, 0), (0x41C1E0, 0), (0x41C400, 0), (0x41C7F0, 0),
    (0x41CD40, 0), (0x41CFD0, 0), (0x41D470, 0), (0x41D680, 0), (0x41DB20, 0), (0x41E0C0, 0), (0x41E6A0, 0),
    (0x41E960, 0), (0x41EA00, 0), (0x41EEE0, 0), (0x41F320, 0), (0x41F800, 0), (0x41FB30, 0), (0x41FCB0, 0),
    (0x41AE40, 'blade'), (0x41B3A0, 'bladeAi'),
]
# Globals: difficulty, WhatIf, XA idle, XA cooldown, player pos xyz, player vel xyz, collision, health, yaw,
# action, crawl, wall, ceiling, trap web segments.
GLOBALS = ['difficulty', 'whatIf', 'xaIdle', 'xaCooldown', 'px', 'py', 'pz', 'pvx', 'pvy', 'pvz', 'collision', 'playerHealth',
           'playerYaw', 'action', 'crawl', 'wall', 'ceiling', 'trapSegments']

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <vector>
#define TC __attribute__((thiscall))
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
std::map<unsigned,std::vector<unsigned char>>saved;
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;if(!saved.count(a))saved[a]=std::vector<unsigned char>(p,p+5);
 p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
// Linux i386 has no Windows TIB at fs:0; neutralize the SEH frame links of a function body.
void omitUnwind(unsigned start,unsigned end){
 for(unsigned a=start;a+7<=end;a++){auto*p=(unsigned char*)a;
  if(p[0]!=0x64)continue;
  if(p[1]==0xA1&&!*reinterpret_cast<int*>(p+2)){p[0]=0x31;p[1]=0xC0;std::memset(p+2,0x90,4);a+=5;continue;}
  if((p[1]==0x89||p[1]==0x8B)&&(p[2]&0xC7)==0x05&&!*reinterpret_cast<int*>(p+3)){
   int reg=(p[2]>>3)&7;
   if(p[1]==0x8B){p[0]=0x31;p[1]=(unsigned char)(0xC0|reg<<3|reg);std::memset(p+2,0x90,5);}
   else std::memset(p,0x90,7);
   a+=6;}}}
alignas(4) unsigned char blade[0x140],trail[0x80],bladeBits[0x100],actor[0x400],player[0xF20],camera[0x300],bubble[0x100],proc[0x200],elec[0x100],trap[0x80],tug[0x80],line[0x80];
alignas(4) unsigned char messages[4][0x20];
alignas(4) int path[24],tugDir[3],tugPoint[3];
alignas(4) unsigned short nodeKinds[8];
unsigned short*nodeTable[8];
int nodeZero[8];
void*playerVtable[8];void*elecVtable[4];void*bladeVtable[4];
int bladeMode,bladeArgs[6];
std::vector<std::vector<int>>events;
std::deque<int>script;
int seed,underflow,trapSegments;
int pop(){if(script.empty()){underflow++;return 0;}int v=script.front();script.pop_front();return v;}
void ev(std::vector<int>e){events.push_back(e);}
int rnd(int bound){ev({1,bound,seed});int v=bound<=0?0:seed%bound;seed++;return v;}
void*alloc(unsigned size){if(size==248){std::memset(bubble,0,sizeof bubble);std::memset(blade,0,sizeof blade);std::memset(trail,0,sizeof trail);return bubble;}std::memset(proc,0,sizeof proc);return proc;}
void TC bitCtor(void*){ev({25});}
void TC elecDelete(void*,int){ev({26});}
long long makeHandle(void*){return 1;}
void*recover(int*handle){unsigned char*h=(unsigned char*)handle;
 if(h==actor+0x348)return *handle?bubble:nullptr;
 if(h==actor+0x104)return *handle?trap:nullptr;
 if(h==actor+0x10C)return *handle?tug:nullptr;
 return nullptr;}
void TC burst(void*web){ev({33,web==tug?1:0});}
void memDelete(void*){}
void TC bodyCtor(void*self){if(self==bubble)ev({40});}
void TC initItem(void*,const char*){}
int getModel(unsigned,int){return 0;}
void TC attachTo(void*,void*){}
void TC runAnim(void*,int clip,int frame,int){ev({5,clip,frame});at<unsigned short>(actor,0x12A)=(unsigned short)clip;at<short>(actor,0x128)=(short)frame;actor[0x142]=0;}
int sfx(unsigned id,void*,int){ev({6,(int)id});return 5;}
int xa(int bank,int slot,void*,int){ev({10,bank,slot});return 1;}
void TC monitor(void*,void*,int start,int mask,int frames,int completion){ev({11,start,mask,frames,completion});}
void TC stateSwitch(void*,void*,int code){ev({13,code});}
int ground(int*v,int,int,int){ev({16,v[0],v[1],v[2]});return pop();}
int los(int*a,int*b,int,int){ev({35,a[0],a[1],a[2],b[0],b[1],b[2]});return pop();}
int sphere(int*a,int*b,int*out,void*,int,int){ev({18,a[0],a[1],a[2],b[0],b[1],b[2]});int r=pop();
 if(r&&bladeMode){out[0]=pop();out[1]=pop();out[2]=pop();}return r;}
unsigned char TC grabUpdate(void*,int*,short*){ev({19});return (unsigned char)pop();}
void hook(int*out,void*,unsigned char*h){short o=at<short>(h,6);ev({24,o});out[0]=o<<12;out[1]=7<<12;out[2]=-3<<12;}
void TC bladeThrown(void*,int*s,int*t){ev({23,s[0],s[1],s[2],t[0],t[1],t[2]});}
void signal(void*,int node){ev({41,node});}
void pulse(int node){ev({30,node});}
void trigPos(int*out,int node){int z=node<8&&nodeZero[node];out[0]=z?0:1<<12;out[1]=z?0:2<<12;out[2]=z?0:3<<12;}
void TC buildTransform(void*){ev({28});}
void TC shadow(void*self){ev({27,at<int>(self,0x364),at<unsigned short>(self,4)&1});}
void TC cleanMsgs(void*self,int,int){at<void*>(self,0x290)=nullptr;}
void TC cleanProcs(void*,int){}
void TC exitLook(void*){ev({20});}
void TC setMode(void*,int mode){ev({21,mode});}
void TC tripod(void*,int a,int b,int c){ev({22,a,b,c});}
int TC playerHit(void*,unsigned char*h){
 ev({14,h[0],(h[0]&2)?at<int>(h,4):0,at<unsigned short>(h,8),at<int>(h,12),at<int>(h,16),at<int>(h,20)});return 0;}
void initLine(int*info){
 int dx=info[3]-info[0],dy=info[4]-info[1],dz=info[5]-info[2];
 short sdx=(short)(dx>>12),sdy=(short)(dy>>12),sdz=(short)(dz>>12);
 info[16]=0x7FFFFFFF;info[26]=0;
 int horiz2=sdz*sdz+sdx*sdx;
 if(horiz2!=0){int full2=horiz2+sdy*sdy;info[17]=(int)std::sqrt((double)full2);}
 else info[17]=sdy>=0?sdy:-sdy;}
void lineToItem(int*info,int mode){ev({17,info[0],info[1],info[2],info[3],info[4],info[5],mode});
 if(!pop())return;info[26]=1;
 if(!bladeMode){info[16]=pop();return;}
 info[27]=pop();info[28]=pop();info[29]=pop();short*n=(short*)(info+30);n[0]=(short)pop();n[1]=(short)pop();n[2]=(short)pop();}
void*TC trailCtor(void*self,int*,int,int,int,int){ev({50});return self;}
void TC trailSetup(void*,int){}
void*TC flashCtor(void*self,int*,int,int,int,int,int,int,int,int,int,int,int,int,int,int,int,int,int,int){ev({51});return self;}
void TC hitSpark(void*,int*){ev({52});}
void TC wallSplat(void*,int*,short*n){ev({53,n[0],n[1],n[2]});}
int webGround(int*v){ev({54,v[0],v[1],v[2]});return pop();}
void TC bladeSpark(void*,int*,int ground,short*n){ev({55,ground,n[0],n[1],n[2]});}
void TC trailUpdate(void*,int*p){ev({56,p[0],p[1],p[2]});}
void TC bladeDie(void*){ev({57});}
void*allocAny(unsigned size){if(size==88){std::memset(trail,0,sizeof trail);return trail;}
 if(size==72){std::memset(elec,0,sizeof elec);return elec;}std::memset(bladeBits,0,sizeof bladeBits);return bladeBits;}
void diagnostic(int,const char*){}
void numbers(const std::vector<int>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
struct Field{char buffer;unsigned offset,size,sign;};
unsigned char*address(const Field&f){
 switch(f.buffer){case 'p':return player+f.offset;case 'c':return camera+f.offset;case 'b':return bubble+f.offset;
  case 'g':return (unsigned char*)f.offset;case 'd':return blade+f.offset;case 'e':return trail+f.offset;default:return actor+f.offset;}}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 for(int i=0;i<4096;i++){double a=i*0.001536096911877394;
  reinterpret_cast<short*>(0x610C48)[2*i]=(short)(std::sin(a)*4096);reinterpret_cast<short*>(0x610C48)[2*i+1]=(short)(std::cos(a)*4096);}
@UNWIND@
 patch(0x4E5DA0,(void*)&rnd);patch(0x455390,(void*)&alloc);patch(0x4088A0,(void*)&allocAny);patch(0x408B10,(void*)&bitCtor);
 patch(*reinterpret_cast<unsigned*>(0x53B524),(void*)&elecDelete);patch(0x458360,(void*)&makeHandle);patch(0x4583F0,(void*)&recover);
 patch(0x4F8600,(void*)&burst);patch(0x458210,(void*)&memDelete);patch(0x460080,(void*)&bodyCtor);patch(0x460020,(void*)&initItem);
 patch(0x4C93B0,(void*)&getModel);patch(0x460260,(void*)&attachTo);patch(0x460C10,(void*)&runAnim);patch(0x471EA0,(void*)&sfx);
 patch(0x479D30,(void*)&xa);patch(0x401C40,(void*)&monitor);patch(0x401E60,(void*)&stateSwitch);patch(0x4E6840,(void*)&ground);
 patch(0x4E67A0,(void*)&los);patch(0x452C30,(void*)&sphere);patch(0x4BB810,(void*)&grabUpdate);patch(0x453EE0,(void*)&hook);
 patch(0x41AE40,(void*)&bladeThrown);patch(0x4DFFB0,(void*)&signal);patch(0x4DFC20,(void*)&pulse);patch(0x4E3940,(void*)&trigPos);
 patch(0x475F50,(void*)&buildTransform);patch(0x420010,(void*)&shadow);patch(0x403A90,(void*)&cleanMsgs);patch(0x4039D0,(void*)&cleanProcs);
 patch(0x4C3810,(void*)&exitLook);patch(0x4167F0,(void*)&setMode);patch(0x416300,(void*)&tripod);patch(0x4524C0,(void*)&initLine);
 patch(0x4549A0,(void*)&lineToItem);patch(0x4015B0,(void*)&diagnostic);
 patch(0x410F50,(void*)&trailCtor);patch(0x410E80,(void*)&trailSetup);patch(0x43BEE0,(void*)&flashCtor);patch(0x419E60,(void*)&hitSpark);
 patch(0x41A2E0,(void*)&wallSplat);patch(0x4F54A0,(void*)&webGround);patch(0x41AA20,(void*)&bladeSpark);patch(0x410EB0,(void*)&trailUpdate);
 playerVtable[3]=(void*)&playerHit;elecVtable[0]=(void*)&elecDelete;bladeVtable[1]=(void*)&bladeDie;
 const Field fields[]={@FIELDS@};const unsigned count=sizeof fields/sizeof fields[0];
 const unsigned functions[]={@FUNCTIONS@};
 int fn;
 while(std::cin>>fn){
  int hit[8],g[18],messageCount,nodeCount,n;std::cin>>hit[0];for(int i=1;i<8;i++)std::cin>>hit[i];
  for(int&v:tugDir)std::cin>>v;int hasPath;std::cin>>hasPath;for(int&v:bladeArgs)std::cin>>v;for(int&v:g)std::cin>>v;
  std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(camera,0,sizeof camera);
  std::memset(bubble,0,sizeof bubble);std::memset(blade,0,sizeof blade);std::memset(trail,0,sizeof trail);std::memset(trap,0,sizeof trap);std::memset(tug,0,sizeof tug);std::memset(line,0,sizeof line);
  events.clear();script.clear();underflow=0;
  for(int i=0;i<8;i++){path[3*i]=(i*100)<<12;path[3*i+1]=50<<12;path[3*i+2]=(-30*i)<<12;}
  for(unsigned i=0;i<count;i++){int v;std::cin>>v;const Field&f=fields[i];unsigned char*p=address(f);
   if(f.size==9){if(f.offset==0x32C)*reinterpret_cast<void**>(p)=v?elec:nullptr;else if(f.offset==0x344)*reinterpret_cast<void**>(p)=v?path:nullptr;}
   else if(f.size==10)*reinterpret_cast<void**>(p)=v?actor:nullptr;
   else if(f.size==1)*p=(unsigned char)v;else if(f.size==2)*reinterpret_cast<short*>(p)=(short)v;else *reinterpret_cast<int*>(p)=v;}
  at<void**>(elec,0)=elecVtable;at<void**>(blade,0)=bladeVtable;at<void*>(blade,0x138)=trail;bladeMode=fn>=21;
  std::cin>>messageCount;void*next=nullptr;std::vector<int>codes(messageCount);for(int&c:codes)std::cin>>c;
  for(int i=messageCount-1;i>=0;i--){std::memset(messages[i],0,0x20);at<int>(messages[i],0x14)=codes[i];at<void*>(messages[i],8)=next;next=messages[i];}
  at<void*>(actor,0x290)=next;at<void*>(actor,0x28C)=nullptr;
  std::cin>>nodeCount;for(int i=0;i<nodeCount;i++){int kind,zero;std::cin>>kind>>zero;nodeKinds[i]=(unsigned short)kind;nodeZero[i]=zero;nodeTable[i]=&nodeKinds[i];}
  *reinterpret_cast<int*>(0x6B4670)=nodeCount;*reinterpret_cast<unsigned short***>(0x6B466C)=nodeTable;
  std::cin>>n;for(int i=0;i<n;i++){int v;std::cin>>v;script.push_back(v);}
  std::cin>>seed;
  *reinterpret_cast<void**>(0x6A9038)=player;at<void**>(player,0)=playerVtable;*reinterpret_cast<void**>(0x56F3B8)=camera;
  *reinterpret_cast<int*>(0x54D474)=g[0];*reinterpret_cast<unsigned char*>(0x60CFC5)=(unsigned char)g[1];
  *reinterpret_cast<unsigned char*>(0x550D81)=(unsigned char)g[2];*reinterpret_cast<int*>(0x68276C)=g[3];
  at<int>(player,8)=g[4];at<int>(player,12)=g[5];at<int>(player,16)=g[6];at<int>(player,0x60)=g[7];at<int>(player,0x64)=g[8];
  at<int>(player,0x68)=g[9];at<unsigned short>(player,0xE0)=(unsigned short)g[10];at<short>(player,0xE2)=(short)g[11];
  at<short>(player,0x16)=(short)g[12];at<int>(player,0xE1C)=g[13];player[0xAD4]=(unsigned char)g[14];player[0x8E8]=(unsigned char)g[15];
  player[0x8E9]=(unsigned char)g[16];trapSegments=g[17];at<void*>(trap,0x44)=line;at<int>(line,0x3C)=trapSegments;
  unsigned target=functions[fn];int result=0;
  alignas(4) unsigned char info[0x20]={};
  if(fn==0){info[0]=(unsigned char)hit[0];at<int>(info,4)=hit[1];at<unsigned short>(info,8)=(unsigned short)hit[2];
   at<int>(info,12)=hit[3];at<int>(info,16)=hit[4];at<int>(info,20)=hit[5];at<short>(info,24)=(short)hit[6];at<unsigned short>(info,26)=(unsigned short)hit[7];
   result=reinterpret_cast<int(TC*)(void*,void*)>(target)(actor,info);}
  else if(fn==1)result=reinterpret_cast<unsigned char(TC*)(void*,void*)>(target)(actor,player+8);
  else if(fn==21){std::memcpy((void*)target,saved[target].data(),5);
   reinterpret_cast<void(TC*)(void*,void*,void*)>(target)(blade,bladeArgs,bladeArgs+3);patch(target,(void*)&bladeThrown);}
  else if(fn==22)reinterpret_cast<void(TC*)(void*)>(target)(blade);
  else if(fn==2)result=reinterpret_cast<unsigned char(TC*)(void*,void*,void*,void*)>(target)(actor,tugPoint,tugDir,hasPath?path:nullptr);
  else reinterpret_cast<void(TC*)(void*)>(target)(actor);
  std::cout<<"{\"fields\":[";
  for(unsigned i=0;i<count;i++){if(i)std::cout<<',';const Field&f=fields[i];unsigned char*p=address(f);long long v;
   if(f.size==9)v=*reinterpret_cast<void**>(p)?1:0;else if(f.size==10)v=*reinterpret_cast<void**>(p)==actor?1:0;
   else if(f.size==1)v=*p;else if(f.size==2)v=f.sign?(long long)*reinterpret_cast<short*>(p):(long long)*reinterpret_cast<unsigned short*>(p);
   else v=f.sign?(long long)*reinterpret_cast<int*>(p):(long long)*reinterpret_cast<unsigned*>(p);std::cout<<v;}
  std::cout<<"],\"ret\":"<<result<<",\"out\":[";
  if(fn==0)std::cout<<(int)info[0]<<','<<at<int>(info,4)<<','<<at<unsigned short>(info,8)<<','<<at<int>(info,12)<<','<<at<int>(info,16)<<','
   <<at<int>(info,20)<<','<<at<short>(info,24)<<','<<at<unsigned short>(info,26);
  else if(fn==2)std::cout<<tugDir[0]<<','<<tugDir[1]<<','<<tugDir[2];
  std::cout<<"],\"unused\":"<<script.size()<<",\"underflow\":"<<underflow<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}
  std::cout<<"]}\n"<<std::flush;
 }
}
'''

LEAVES = [address for address, _ in FUNCTIONS] + [0x41B280, 0x41AFF0]
FAR, MID, NEAR = (3000 << 12, 0, 0), (900 << 12, 0, 300 << 12), (500 << 12, 0, 100 << 12)


def case(fn, hit=(0,) * 8, tug=(0, 0, 0), path=0, blade=(0,) * 6, messages=(), nodes=(), script=(), seed=0, **values):
    g = dict(difficulty=1, whatIf=0, xaIdle=1, xaCooldown=0, px=0, py=0, pz=0, pvx=0, pvy=0, pvz=0, collision=0,
             playerHealth=100, playerYaw=0, action=0, crawl=0, wall=0, ceiling=0, trapSegments=0)
    player = values.pop('player', None)
    if player is not None:
        g['px'], g['py'], g['pz'] = player
    for name in list(values):
        if name in g:
            g[name] = values.pop(name)
    fields = [0] * len(FIELDS)
    defaults = dict(State=2, Health=3000, MinorRadius=160, Field21E=100, Field35C=1, Field354=0, HiddenParts=0x44000,
                    BodyFlags=0x216, Elapsed=2, PosX=800 << 12, PosZ=-200 << 12, Field358=7)
    defaults.update(values)
    for name, value in defaults.items():
        fields[INDEX[name]] = value
    return dict(fn=fn, hit=list(hit), tug=list(tug), path=path, blade=list(blade), globals=[g[name] for name in GLOBALS], fields=fields,
                messages=list(messages), nodes=[list(node) for node in nodes], script=list(script), seed=seed)


def cases():
    out = []
    add = out.append
    # Hit (0x41BD50): immunity windows, damage by difficulty, death, turn, knock slide, grabbed thump.
    for anim, frame in [(20, 0), (12, 11), (13, 10), (13, 29), (13, 1), (34, 15), (35, 7), (13, 5), (12, 3), (34, 3)]:
        add(case(0, hit=(2, 3, 40, 4096, 0, 0, 0, 0), Animation=anim, Frame=frame))
    add(case(0, hit=(2, 3, 40, 4096, 0, 0, 0, 0), Health=0))
    for difficulty in range(4):
        add(case(0, hit=(0, 3, 400, 0, 0, 0, 0, 0), difficulty=difficulty, Field218=0xFFF))
    add(case(0, hit=(2, 3, 4000, 0, 0, 0, 0, 0)))
    for direction in [(4096, 0, 0), (-4096, 0, 0), (0, 0, 4096), (0, 0, -4096), (2896, 0, 2896)]:
        add(case(0, hit=(8, 3, 10, *direction, 0, 0), AngleY=1024))
    add(case(0, hit=(10, 2, 10, 4096, 0, 0, 0, 0), State=0x2000, script=(0,)))
    add(case(0, hit=(10, 2, 10, 300, 0, 400, 0, 0), script=(0,)))
    add(case(0, hit=(10, 6, 10, 0, 0, -800, 0, 0), script=(1, 500)))
    add(case(0, hit=(10, 6, 10, 0, 0, -800, 0, 0), script=(1, 100)))
    add(case(0, hit=(0x18, 3, 10, 4096, 0, 0, 200, 10), script=(0,)))
    add(case(0, hit=(0x18, 3, 10, 4096, 0, 0, 100, 10), script=(0,)))
    add(case(0, hit=(0x1A, 2, 10, 4096, 0, 0, 0, 0), State=0x2000, script=(0,)))
    # Grab (0x41C3B0)
    for state, health in [(2, 3000), (0x800, 3000), (2, 0), (0x400, 10)]:
        add(case(1, State=state, Health=health))
    # TugImpulse (0x41F5A0)
    add(case(2, tug=(4096 << 2, 300, 0), State=2))
    add(case(2, tug=(400 << 12, 9000, 30 << 12), State=0x100, script=(0,), AngleZ=-12))
    add(case(2, tug=(-900 << 12, 0, 200 << 12), State=0x100, Field350=600, PosX=200 << 12, PosZ=0, script=(1, 300), seed=11))
    add(case(2, tug=(0, 77, 4096 << 3), State=0x100, Field350=600, PosX=0, PosZ=-700 << 12, PosY=-9 << 12, script=(0,), seed=3))
    add(case(2, tug=(0, 0, 4096 << 3), State=0x100, Field350=600, PosX=0, PosZ=-700 << 12, script=(1, 120), seed=95))
    add(case(2, path=1, State=0x100, Behavior=0xFF, AngleZ=33, AngleX=5))
    add(case(2, path=1, State=0x100, Path=1))
    # CheckSlideParams (0x41C0C0)
    for script in [(0,), (1, 300), (1, 200), (1, 256)]:
        add(case(3, Field330=10, Field334X=40 << 12, Field334Z=-8 << 12, script=script))
    # TakeHit (0x41C1E0)
    for flags in [0x40, 0x20, 8, 0x10, 0]:
        add(case(4, State=0x400, Field218=flags, Field330=6, Field334X=4096, TrapWeb=flags & 0x40))
    add(case(4, State=0x400, Substate=1, Field330=1, Field334Z=8192, Animation=32))
    add(case(4, State=0x400, Substate=1, Field330=0, Finished=1, Field35C=4, Field350=600, PosX=100 << 12, PosZ=0))
    add(case(4, State=0x400, Substate=1, Field330=0, Finished=1, Field35C=4, Field350=600, seed=1))
    add(case(4, State=0x400, Substate=1, Field330=0, Finished=1, Field35C=4, Field350=600, whatIf=1, seed=2))
    add(case(4, State=0x400, Substate=1, Field330=0, Finished=1, Field35C=2))
    add(case(4, State=0x400, Substate=2))
    # DoSonicBubbleProcessing (0x41C400)
    add(case(5, Field35C=1, Field354=200))
    add(case(5, Field35C=1, Field354=240))
    add(case(5, Field35C=2, Field354=10, Field350=200, Bubble=1))
    add(case(5, Field35C=2, Field354=30, Field350=580, Bubble=1))
    add(case(5, Field35C=2, Field354=30, Field350=580))
    add(case(5, Field35C=4, Field354=301, Field350=600))
    for collision, health, player in [(2, 100, (100 << 12, 0, 0)), (2, 1, (100 << 12, 0, 0)), (0, 100, (100 << 12, 0, 0)),
                                      (2, 100, (900 << 12, 0, 0))]:
        add(case(5, Field35C=4, Field354=10, Field350=600, collision=collision, playerHealth=health, player=player))
    add(case(5, Field35C=8, Field354=10, Field350=400, Bubble=1, Field36C=1))
    add(case(5, Field35C=8, Field354=29, Field350=20, Bubble=1))
    for difficulty, f360 in [(0, 299), (2, 239), (3, 119), (1, 10)]:
        add(case(5, Field35C=4, Field354=10, Field350=600, PosX=100 << 12, PosZ=0, Field360=f360, difficulty=difficulty))
    add(case(5, Field35C=4, Field354=10, Field350=600, PosX=100 << 12, PosZ=0, Health=3))
    add(case(5, Field35C=4, Field354=10, Field350=600, PosX=100 << 12, PosZ=0, State=0x800))
    add(case(5, Field35C=3))
    # AI (0x41C7F0): messages, dispatch, electrified timer, death pulse.
    add(case(6, State=0x4000, Field340=5, messages=(5, 6, 14, 15, 9), TrapWeb=1, TugWeb=1))
    add(case(6, State=0x80, Substate=1, Field340=1, messages=(5,)))
    add(case(6, State=0x800, messages=(5, 14), TrapWeb=1))
    add(case(6, State=0x2000, Field328=10, script=(1,)))
    add(case(6, State=2, Field328=1, Electrified=1, player=(1200 << 12, 0, 0), Field218=0x100))
    add(case(6, State=2, Field328=3, Electrified=1, player=(1200 << 12, 0, 0), Field218=0x100))
    add(case(6, State=0x800, Substate=0))
    add(case(6, State=0x800, Substate=1, Finished=1, nodes=((0, 0), (2, 1), (1, 0), (1, 1), (1, 1))))
    add(case(6, State=0x800, Substate=1, Finished=1, nodes=((0, 0), (1, 0))))
    add(case(6, State=0x800, Substate=1, nodes=((0, 0), (1, 1))))
    add(case(6, State=0x800, Substate=2))
    add(case(6, State=0x9999, ItemFlags=1))
    for state in [1, 4, 8, 0x10, 0x20, 0x40, 0x100, 0x200, 0x400, 0x1000]:
        add(case(6, State=state, player=MID, script=(0, 0, 0, 0, 0, 0), Field330=5))
    # DoPhysics (0x41CD40)
    for flags, anim in [(1, 7), (1, 16), (1, 2), (2, 0), (4, 0), (0, 0), (3, 7)]:
        add(case(7, Field218=flags, Animation=anim, Field240X=-400 << 12, Field240Z=600 << 12, player=MID, AngleY=300,
                 AngVelY=40, AngAccY=-7, AngVelX=3, AngAccX=2, AngVelZ=9, VelX=100, Elapsed=3))
    add(case(7, Field218=1, Field240X=800 << 12, Field240Z=-200 << 12, AngleY=4000, AngVelY=300))
    # GettingGrabbed (0x41CFD0)
    for whatIf, seed in [(0, 0), (0, 3), (1, 1)]:
        add(case(8, State=0x2000, whatIf=whatIf, seed=seed))
    add(case(8, State=0x2000, Substate=1, Finished=1, playerYaw=1234))
    add(case(8, State=0x2000, Substate=1, Finished=1, action=0x8000000, playerYaw=55))
    add(case(8, State=0x2000, Substate=2, script=(0,), Behavior=0x40))
    add(case(8, State=0x2000, Substate=2, script=(1,), Behavior=0, whatIf=1, seed=5))
    add(case(8, State=0x2000, Substate=2, script=(1,), Behavior=0x40, action=0x4000000, Animation=30))
    add(case(8, State=0x2000, Substate=2, script=(1,), Behavior=0x40, action=0x4000000, Animation=31))
    add(case(8, State=0x2000, Substate=2, script=(1,), Behavior=0x40, Finished=1))
    add(case(8, State=0x2000, Substate=2, script=(1,), Behavior=0x40, Finished=1, action=0x8000000))
    add(case(8, State=0x2000, Substate=3, Completion=0x10, Frame=5, player=(860 << 12, 0, -180 << 12)))
    add(case(8, State=0x2000, Substate=3, Frame=12, Field324=0))
    add(case(8, State=0x2000, Substate=3, Frame=11, HiddenParts=0x44000))
    add(case(8, State=0x2000, Substate=3, Frame=14, Finished=1, AngleY=100, Field324=1))
    # Initialise (0x41D470)
    add(case(9, State=1, Substate=0, script=(-1,)))
    add(case(9, State=1, Substate=0, script=(500 << 12,), InputFlags=3))
    add(case(9, State=1, Substate=1, Finished=1))
    add(case(9, State=1, Substate=1, Finished=1, InputFlags=1))
    add(case(9, State=1, Substate=1, Finished=1, Field218=0x200))
    add(case(9, State=1, Substate=2, InputFlags=1))
    # BurnInBubble (0x41D680)
    add(case(10, State=0x1000, Substate=0, seed=7))
    add(case(10, State=0x1000, Substate=0, Field36C=1, whatIf=1, seed=31))
    add(case(10, State=0x1000, Substate=1, Finished=1, Reg0=1))
    add(case(10, State=0x1000, Substate=1, Finished=1, Reg0=2))
    add(case(10, State=0x1000, Substate=2, Finished=1, Animation=15, player=MID, script=(-1, 0, 300 << 12, 0, 0, 1)))
    add(case(10, State=0x1000, Substate=2, Finished=1, Animation=16))
    add(case(10, State=0x1000, Substate=3, Field240X=820 << 12, Field240Z=-190 << 12, Finished=1))
    add(case(10, State=0x1000, Substate=3, Field240X=-800 << 12))
    for anim, player in [(17, MID), (17, (-800 << 12, 0, 300 << 12)), (22, MID), (24, MID)]:
        add(case(10, State=0x1000, Substate=4, Finished=1, Animation=anim, player=player))
    add(case(10, State=0x1000, Substate=5, Finished=1))
    # SelectAttack (0x41DB20)
    add(case(11, Field35C=4, Field350=900))
    add(case(11, wall=1, Field218=0x101))
    add(case(11, ceiling=1))
    add(case(11, player=(850 << 12, 0, -150 << 12), action=0x800000))
    add(case(11, player=(850 << 12, 0, -150 << 12)))
    add(case(11, player=(600 << 12, 0, -150 << 12), Field35C=2))
    add(case(11, player=(1000 << 12, 0, -200 << 12), Field35C=1))
    add(case(11, player=(500 << 12, 0, 600 << 12), script=(-1,)))
    add(case(11, player=(500 << 12, 0, -900 << 12), script=(400 << 12,), Animation=2))
    add(case(11, player=(500 << 12, 0, 600 << 12), Field218=0x101))
    add(case(11, player=(-200 << 12, 0, 800 << 12), seed=0))
    add(case(11, player=(-200 << 12, 0, 800 << 12), seed=1))
    add(case(11, player=(-200 << 12, 0, 800 << 12), seed=0, Field218=0x100))
    add(case(11, player=(-800 << 12, 0, 200 << 12), script=(0,), Field218=1))
    add(case(11, Substate=1, player=(500 << 12, 0, 600 << 12), Finished=1, script=(0,)))
    add(case(11, Substate=1, player=(850 << 12, 0, -150 << 12)))
    add(case(11, Substate=2, Field240X=810 << 12, Field240Z=-200 << 12))
    add(case(11, Substate=2, Field240X=-810 << 12, Finished=1))
    # AxeHandSlash (0x41E0C0)
    add(case(12, State=4, Substate=0))
    for extra in [dict(player=(900 << 12, 0, -200 << 12)), dict(player=(500 << 12, 0, 500 << 12), script=(0,)),
                  dict(player=(500 << 12, 0, 500 << 12), script=(-1,), Field35C=1), dict(player=(100 << 12, 0, 0), Field35C=2),
                  dict(player=(900 << 12, 0, -200 << 12), Completion=0x10),
                  dict(player=(-800 << 12, 0, 0), Finished=1, script=(0,)),
                  dict(player=(900 << 12, 0, -200 << 12), wall=1, Finished=1),
                  dict(player=(900 << 12, 0, -200 << 12), Frame=9), dict(player=(900 << 12, 0, -200 << 12), Frame=25, Field324=1),
                  dict(player=(900 << 12, 0, -200 << 12), Frame=30, Field324=3, Finished=1, Reg2=1),
                  dict(player=(900 << 12, 0, -200 << 12), Finished=1, Reg2=2),
                  dict(player=(900 << 12, 0, -200 << 12), Finished=1, Reg1=1, Field35C=1),
                  dict(player=(900 << 12, 0, -200 << 12), Finished=1, Reg0=1)]:
        add(case(12, State=4, Substate=1, VelX=8000, VelZ=-301, **extra))
    add(case(12, State=4, Substate=2, Finished=1))
    # DoubleAxeHandSlash (0x41E6A0)
    add(case(13, State=8, seed=4))
    add(case(13, State=8, seed=9, whatIf=1))
    add(case(13, State=8, Substate=1, Completion=0x11, player=MID))
    add(case(13, State=8, Substate=1, Frame=5))
    add(case(13, State=8, Substate=1, Frame=7, Field324=1, Finished=1, Field218=0xF))
    # Laugh (0x41E960)
    add(case(14, State=0x4000, Animation=4))
    add(case(14, State=0x4000, Animation=4, Finished=1))
    add(case(14, State=0x4000, Animation=2))
    add(case(14, State=0x4000, Substate=1, Finished=1, action=0x800000))
    add(case(14, State=0x4000, Substate=1, Finished=1))
    add(case(14, State=0x4000, Substate=1))
    # ThrowBlades (0x41EA00)
    add(case(15, State=0x10, seed=2))
    add(case(15, State=0x10, seed=5, whatIf=1))
    add(case(15, State=0x10, Animation=37, Frame=9))
    add(case(15, State=0x10, Animation=37, Frame=10, player=MID))
    add(case(15, State=0x10, Substate=1, Finished=1))
    add(case(15, State=0x10, Substate=2, Frame=10))
    add(case(15, State=0x10, Substate=3, Frame=25))
    add(case(15, State=0x10, Substate=3, Frame=26))
    add(case(15, State=0x10, Substate=4, Finished=1, action=0x800001))
    add(case(15, State=0x10, Substate=4, Finished=1, player=(850 << 12, 0, -150 << 12)))
    add(case(15, State=0x10, Substate=4, Finished=1, player=(850 << 12, 0, -150 << 12), crawl=1, seed=4))
    add(case(15, State=0x10, Substate=4, Finished=1, player=(-850 << 12, 0, 0), seed=1))
    add(case(15, State=0x10, Substate=5, Finished=1))
    # StretchJumpAdvance (0x41EEE0)
    add(case(16, State=0x20, player=(500 << 12, 0, 600 << 12), script=(0,)))
    add(case(16, State=0x20, Substate=1, player=(850 << 12, 0, -150 << 12)))
    add(case(16, State=0x20, Substate=1, player=(500 << 12, 0, 600 << 12), Reg0=299))
    for extra in [dict(), dict(Finished=1, seed=3), dict(xaIdle=0), dict(xaCooldown=5), dict(whatIf=1, seed=9),
                  dict(VelX=-40000, pvx=50000, player=(700 << 12, 0, 100 << 12)),
                  dict(VelX=-40000, pvx=50000, player=(-400 << 12, 0, 700 << 12), script=(0,))]:
        values = dict(player=(-400 << 12, 0, 700 << 12), script=(-1,))
        values.update(extra)
        add(case(16, State=0x20, Substate=1, Reg0=10, **values))
    add(case(16, State=0x20, Substate=2, Finished=1))
    # StretchJumpFlow (0x41F320)
    add(case(17, State=0x40, seed=6))
    add(case(17, State=0x40, Field218=0x400))
    add(case(17, State=0x40, whatIf=1, seed=1))
    for frame in [8, 9, 20, 38, 39]:
        add(case(17, State=0x40, Substate=1, Frame=frame, Field370X=800 << 12, Field370Z=-200 << 12, Field370Y=-30 << 12,
                 Field240X=-700 << 12, Field240Y=-60 << 12, Field240Z=400 << 12, Field218=3))
    add(case(17, State=0x40, Substate=2, Finished=1, BodyFlags=0x206, MinorRadius=0))
    add(case(17, State=0x40, Substate=2))
    # GetYankedBySpidey (0x41F800)
    add(case(18, State=0x200, Field330=24, Field334X=1 << 14, script=(0,)))
    add(case(18, State=0x200, Substate=1, Field330=1, Field334X=1 << 14, script=(0,), TugWeb=1, Field35C=4, Field350=900))
    add(case(18, State=0x200, Substate=1, Field330=1, Field334X=1 << 14, script=(1,), player=MID))
    add(case(18, State=0x200, Substate=1, Field330=1, Field334X=1 << 14, script=(0,), Field35C=2))
    add(case(18, State=0x200, Substate=1, Path=1, Field330=666, Reg0=2, Finished=1, script=(0,)))
    add(case(18, State=0x200, Substate=1, Path=1, Field330=666, Reg0=6, script=(-30 << 12, 0)))
    add(case(18, State=0x200, Substate=1, Path=1, Field330=666, Reg0=1, Elapsed=7, script=(0,)))
    add(case(18, State=0x200, Substate=2))
    # TugWebTrapped (0x41FB30)
    add(case(19, State=0x100))
    add(case(19, State=0x100, Substate=1, Reg0=59, TugWeb=1, Finished=1))
    add(case(19, State=0x100, Substate=1, Reg0=59))
    add(case(19, State=0x100, Substate=1, Reg0=10, Field218=0x87, TugWeb=1))
    add(case(19, State=0x100, Substate=1, Reg0=10, Field218=0x80))
    add(case(19, State=0x100, Substate=2, Finished=1))
    # GetTrapped (0x41FCB0)
    add(case(20, State=0x80))
    add(case(20, State=0x80, Substate=1, Finished=1))
    add(case(20, State=0x80, Substate=1))
    for extra in [dict(Field1F8=3), dict(Field1F8=1), dict(Field1F8=1, TrapWeb=1, trapSegments=4, Reg3=2),
                  dict(Field1F8=1, TrapWeb=1, trapSegments=4, Reg3=4), dict(Field1F8=2, Animation=10, Finished=1),
                  dict(Field1F8=2, Animation=11)]:
        add(case(20, State=0x80, Substate=2, Animation=extra.pop('Animation', 9), **extra))
    add(case(20, State=0x80, Substate=3, Animation=11, Finished=1))
    add(case(20, State=0x80, Substate=3, Animation=10, TrapWeb=1))
    # CSymbioteBlade ctor (0x41AE40) with GenerateControlPoints (0x41AFF0): every Utils_CalcPerps branch.
    for start, target, seed in [((100 << 12, -50 << 12, 0), (900 << 12, 0, 300 << 12), 0),
                                ((0, 0, 0), (40 << 12, -700 << 12, 30 << 12), 7),
                                ((0, -90 << 12, 0), (60 << 12, -30 << 12, -800 << 12), 1234),
                                ((500 << 12, -120 << 12, 500 << 12), (-300 << 12, 300 << 12, 400 << 12), 99),
                                ((-200 << 12, 0, 0), (-200 << 12, 0, 300 << 12), 5),
                                ((0, 0, 0), (400 << 12, 400 << 12, 400 << 12), 31)]:
        add(case(21, blade=(*start, *target), seed=seed))
    curve = dict(BladeP0X=0, BladeP0Y=-40 << 12, BladeP0Z=0, BladeP1X=100 << 12, BladeP1Y=-80 << 12, BladeP1Z=-20 << 12,
                 BladeP2X=210 << 12, BladeP2Y=-60 << 12, BladeP2Z=50 << 12, BladeP3X=300 << 12, BladeP3Y=0, BladeP3Z=100 << 12,
                 BladeSteps=10, BladeDelta=455, BladeElapsed=2, BladePosX=33 << 12, BladeAngleX=4090, BladeAngleZ=17)
    # CSymbioteBlade_AI (0x41B3A0)
    add(case(22, BladeStep=3, script=(0,), **curve))
    add(case(22, BladeStep=7, script=(0,), **curve))
    add(case(22, BladeStep=8, script=(0,), **curve))
    add(case(22, BladeStep=4, script=(1, 50 << 12, -30 << 12, 9 << 12), player=(60 << 12, 0, 0), seed=17, **curve))
    straight = dict(curve, BladeStraight=1, BladeVelX=20 << 12, BladeVelY=3 << 12, BladeVelZ=-4 << 12, BladePosY=-20 << 12)
    add(case(22, script=(0, 0), **straight))
    add(case(22, script=(0, 1, 70 << 12, -10 << 12, 4 << 12, -4096, 0, 0, -77 << 12), **straight))
    add(case(22, script=(0, 1, 70 << 12, -10 << 12, 4 << 12, 0, -4096, 0, -5 << 12), **straight))
    add(case(22, script=(0, 1, 70 << 12, -10 << 12, 4 << 12, 0, -3547, 2000, 0), **straight))
    add(case(22, script=(1, 7, 8, 9), seed=3, **straight))
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    names = Path.home() / 'Documents/spidey-work/idbs/spideypc_names.txt'
    labels = ('def_', 'jpt_', 'loc_', 'locret_', 'byte_', 'word_', 'dword_', 'off_', 'unk_', 'stru_', 'asc_')
    starts = sorted(int(address, 16) for address, name in
                    (line.split(': ', 1) for line in names.read_text().splitlines() if line[:1].isdigit())
                    if int(address, 16) < 0x530000 and not name.startswith(labels))
    # 0x41E0C0 (AxeHandSlash) has no name in the list; bound it by the next named function.
    starts = sorted(set(starts) | {0x41E0C0})
    unwind = []
    for start in LEAVES:
        end = next(value for value in starts if value > start)
        unwind.append(f' omitUnwind(0x{start:X},0x{end:X});')
    source = (CPP.replace('@UNWIND@', '\n'.join(unwind))
              .replace('@FIELDS@', ','.join(f"{{'{buffer}',0x{offset:X},{size},{signed}}}" for _, buffer, offset, size, signed in FIELDS))
              .replace('@FUNCTIONS@', ','.join(f'0x{address:X}' for address, _ in FUNCTIONS)))
    corpus = cases()
    rows = []
    for c in corpus:
        nodes = [value for node in c['nodes'] for value in node]
        rows.append(' '.join(map(str, [c['fn'], *c['hit'], *c['tug'], c['path'], *c['blade'], *c['globals'], *c['fields'],
                                        len(c['messages']), *c['messages'], len(c['nodes']), *nodes,
                                        len(c['script']), *c['script'], c['seed']])))
    with tempfile.TemporaryDirectory(prefix='openspidey-carnage-ai-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(source)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                         input=('\n'.join(rows) + '\n').encode())
    fixture = [dict(input=c, expected=json.loads(line)) for c, line in zip(corpus, output.decode().splitlines(), strict=True)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/carnage-ai.json'
    out.write_text(json.dumps(dict(fields=[name for name, *_ in FIELDS], globals=GLOBALS, cases=fixture),
                              separators=(',', ':')) + '\n')
    print(f'Captured {len(fixture)} original CCarnage AI cases.')


if __name__ == '__main__':
    main()
