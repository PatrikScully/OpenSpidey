"""Capture CDocOc (0x435610) and CSuperDocOck (0x4CCF80) AI frames, state leaves, Hit, arms and command scripts from SpideyPC.exe."""
import argparse
import json
import struct
import subprocess
import tempfile
from pathlib import Path

# (name, offset, size, signed); shared with OckAiTests.cs by index. Offsets past 0x400000 are absolute globals.
COMMON = [
    ('State', 0x31C, 4, 1), ('Substate', 0x320, 4, 1), ('Reg0', 0x222, 2, 1), ('Reg1', 0x224, 2, 1), ('Reg2', 0x226, 2, 1),
    ('Reg3', 0x228, 2, 1), ('AnimSpeed', 0x14C, 4, 1), ('Health', 0xE2, 2, 1), ('MinorRadius', 0xDC, 2, 0),
    ('BodyFlags', 0x46, 2, 0), ('CombatFlags', 0x218, 4, 0), ('ItemFlags', 0x04, 2, 0), ('Signals', 0x44, 2, 0),
    ('ShadowY', 0xBC, 4, 1), ('PosX', 0x08, 4, 1), ('PosY', 0x0C, 4, 1), ('PosZ', 0x10, 4, 1), ('AngX', 0x14, 2, 1),
    ('AngY', 0x16, 2, 1), ('AngZ', 0x18, 2, 1), ('VelX', 0x60, 4, 1), ('VelY', 0x64, 4, 1), ('VelZ', 0x68, 4, 1),
    ('AngVelX', 0x88, 2, 1), ('AngVelY', 0x8A, 2, 1), ('AngVelZ', 0x8C, 2, 1), ('AngAccX', 0x8E, 2, 1), ('AngAccY', 0x90, 2, 1),
    ('AngAccZ', 0x92, 2, 1), ('Animation', 0x12A, 2, 0), ('Frame', 0x128, 2, 1), ('Finished', 0x142, 1, 0),
    ('Elapsed', 0x80, 4, 1), ('Messages', 0x290, 4, 0), ('TrapWeb', 0x104, 4, 0), ('Field21E', 0x21E, 2, 1),
]
DOC = COMMON + [
    ('Field324', 0x324, 4, 1), ('Field328X', 0x328, 4, 1), ('Field328Y', 0x32C, 4, 1), ('Field328Z', 0x330, 4, 1),
    ('CeilingLatch', 0x49C, 1, 0), ('ScriptRunning', 0x49D, 1, 0), ('ScriptClock', 0x4A0, 4, 1), ('ScriptReading', 0x4A4, 1, 0),
    ('ScriptCursor', 0x4A8, 4, 1), ('Field4B0', 0x4B0, 4, 1), ('SkipNode', 0x4B4, 4, 1), ('Field4B8', 0x4B8, 4, 1),
    ('Field4BC', 0x4BC, 4, 1), ('Field4C0', 0x4C0, 4, 1), ('SoundFlags', 0x4C4, 4, 0), ('Field4EC', 0x4EC, 4, 1),
    ('Field4F0', 0x4F0, 4, 0), ('Field4F4', 0x4F4, 4, 1), ('Field4F8', 0x4F8, 4, 1), ('Field518', 0x518, 4, 1),
    ('Mask0', 0x520, 4, 0), ('Mask1', 0x524, 4, 0), ('Mask2', 0x528, 4, 0), ('Mask3', 0x52C, 4, 0),
    ('Hit0', 0x540, 4, 0), ('Hit1', 0x544, 4, 0), ('Hit2', 0x548, 4, 0), ('Hit3', 0x54C, 4, 0),
    ('Stage', 0x550, 4, 1), ('Field554', 0x554, 4, 1), ('Field558', 0x558, 4, 1), ('Field55C', 0x55C, 4, 1),
    ('Field568', 0x568, 4, 1), ('LinkX', 0x50C, 4, 1),
]
SUPER = COMMON + [
    ('TargetX', 0x240, 4, 1), ('TargetY', 0x244, 4, 1), ('TargetZ', 0x248, 4, 1), ('ScriptRunning', 0x338, 1, 0),
    ('ScriptClock', 0x33C, 4, 1), ('ScriptReading', 0x340, 1, 0), ('ScriptCursor', 0x344, 4, 1), ('Field34C', 0x34C, 4, 1),
    ('SkipNode', 0x350, 4, 1), ('Field354', 0x354, 1, 0), ('Field355', 0x355, 1, 0), ('Field358', 0x358, 4, 1),
    ('Field35C', 0x35C, 4, 1), ('Electrified', 0x360, 4, 0), ('SoundFlags', 0x364, 4, 0), ('Field368', 0x368, 4, 1),
    ('Field36C', 0x36C, 4, 1), ('Field370', 0x370, 4, 1), ('Field374', 0x374, 4, 1), ('Field378', 0x378, 4, 1),
    ('Field37C', 0x37C, 4, 1), ('Field39C', 0x39C, 4, 1), ('Mask0', 0x3A4, 4, 0), ('Mask1', 0x3A8, 4, 0),
    ('Mask2', 0x3AC, 4, 0), ('Mask3', 0x3B0, 4, 0), ('Hit0', 0x3C4, 4, 0), ('Hit1', 0x3C8, 4, 0), ('Hit2', 0x3CC, 4, 0),
    ('Hit3', 0x3D0, 4, 0), ('Field3D4', 0x3D4, 4, 1), ('Field3D8', 0x3D8, 4, 1), ('Field3E0', 0x3E0, 4, 1),
    ('Field3EC', 0x3EC, 4, 1), ('Node', 0xDE, 2, 0),
]
TABLES = [DOC, SUPER]
INDEX = [{name: index for index, (name, *_rest) in enumerate(table)} for table in TABLES]
# Per boss: (address, call kind). Kinds: 0 thiscall(void), 'hit', 'track', 'bezier', 'script' (fastcall), 'node'.
FUNCTIONS = [
    [(0x4389A0, 'hit'), (0x4367E0, 0), (0x436890, 0), (0x436980, 0), (0x436AD0, 0), (0x436DD0, 0), (0x437430, 0),
     (0x437870, 0), (0x437EA0, 0), (0x4384E0, 0), (0x4385B0, 0), (0x434F90, 0), (0x435580, 'track'), (0x4353A0, 0),
     (0x438B50, 'bezier'), (0x4347F0, 'script'), (0x434E80, 0), (0x435610, 0), (0x435E40, 0)],
    [(0x4D0860, 'hit'), (0x4CCDF0, 0), (0x4CCC50, 0), (0x4CE0D0, 0), (0x4CE180, 0), (0x4CE3D0, 'node'), (0x4CE970, 0),
     (0x4CF360, 0), (0x4CF720, 0), (0x4CFDB0, 0), (0x4D03E0, 0), (0x4D04C0, 0), (0x4CCD50, 'track'), (0x4D09E0, 'bezier'),
     (0x4CC1F0, 'script'), (0x4CCF80, 0), (0x4CD7A0, 0)],
]
UNWIND = [(0x434550, 0x435390), (0x435390, 0x438E20), (0x4CBF40, 0x4D0E70)]

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <vector>
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
template<class T>T&mem(unsigned a){return *reinterpret_cast<T*>(a);}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void omitUnwind(unsigned start,unsigned end){
 for(unsigned a=start;a+7<=end;a++){auto*p=(unsigned char*)a;
  if(p[0]!=0x64)continue;
  if(p[1]==0xA1&&!*reinterpret_cast<int*>(p+2)){p[0]=0x31;p[1]=0xC0;std::memset(p+2,0x90,4);a+=5;continue;}
  if((p[1]==0x89||p[1]==0x8B)&&(p[2]&0xC7)==0x05&&!*reinterpret_cast<int*>(p+3)){
   int reg=(p[2]>>3)&7;
   if(p[1]==0x8B){p[0]=0x31;p[1]=(unsigned char)(0xC0|reg<<3|reg);std::memset(p+2,0x90,5);}
   else std::memset(p,0x90,7);
   a+=6;}}}
alignas(16) unsigned char actor[0x600],player[0xF20],camera[0x400],switches[4][0x200],trap[0x40];
void*playerVtable[8];
std::vector<std::vector<int>>events;
std::deque<int>script;
std::map<void*,unsigned>sizes;
std::vector<unsigned char*>nodes;std::vector<unsigned>nodePointers;
std::vector<short>commands;
int seed,underflow,boss;
int pop(){if(script.empty()){underflow++;return 0;}int v=script.front();script.pop_front();return v;}
void*alloc(unsigned size){void*p=std::calloc(1,size+16);sizes[p]=size;return p;}
void*dcmem(unsigned size,int,int,void*,bool){return alloc(size);}
void memDelete(void*p){if(!p)return;sizes.erase(p);std::free(p);}
void*bitNew(unsigned size){return alloc(size);}
void*classNew(unsigned size){return alloc(size);}
int rnd(int bound){events.push_back({1,bound});int v=bound<=0?0:seed%bound;seed++;return v;}
void __attribute__((thiscall)) runAnim(void*p,int clip,int frame,int){events.push_back({5,clip,frame});at<unsigned short>(p,0x12A)=(unsigned short)clip;at<short>(p,0x128)=(short)frame;at<unsigned char>(p,0x142)=0;}
int sfx(unsigned id,int*pos,int){events.push_back({6,(int)id,pos[0],pos[1],pos[2]});return 0;}
unsigned char xaPos(int bank,int slot,int*pos,int prio){events.push_back({10,bank,slot,prio,pos==(int*)(actor+8)?1:0});return 1;}
unsigned char xa(int bank,int slot,int prio){events.push_back({11,bank,slot,prio});return 1;}
int __attribute__((thiscall)) playerHit(void*,unsigned char*h){events.push_back({14,h[0],at<int>(h,4),at<unsigned short>(h,8),at<int>(h,12),at<int>(h,16),at<int>(h,20)});return 0;}
void __attribute__((thiscall)) cleanUp(void*,int,int){events.push_back({31});}
void __attribute__((thiscall)) camXZ(void*,unsigned short d,unsigned short f){events.push_back({21,d,f});}
void __attribute__((thiscall)) camY(void*,short d,unsigned short f){events.push_back({22,d,f});}
int __attribute__((thiscall)) camMode(void*,int mode){events.push_back({23,mode});return 0;}
void __attribute__((thiscall)) tripod(void*,int a,int b,int c){events.push_back({24,a,b,c});}
void __attribute__((thiscall)) flick(unsigned char*s){int i=0;while(i<4&&s!=switches[i])i++;events.push_back({26,i});
 int&m=at<int>(s,0x100);if(m==1)m=2;else if(m==2)m=1;}
void*recover(void*h){events.push_back({32});return at<int>(h,0)?trap:nullptr;}
void __attribute__((thiscall)) burst(void*){events.push_back({29});}
void __attribute__((thiscall)) die(void*,int){events.push_back({27});}
void pulseNode(int node){events.push_back({28,node});}
void pulse(unsigned short*links){std::vector<int>e={37,links[0]};for(int i=0;i<links[0];i++)e.push_back(links[1+i]);events.push_back(e);}
int ground(int*p,int a,int b,void*){events.push_back({30,p[0],p[1],p[2],a,b});return pop();}
void buildTransform(void*){events.push_back({33});}
void hook(int*out,unsigned char*self,short*h){int part=h[3];int*pos=(int*)(self+8);
 out[0]=pos[0]+part*28672-50000;out[1]=pos[1]+part*part*3000-40000;out[2]=pos[2]+(part%5)*20000-part*1500;}
void*__attribute__((thiscall)) ribbon(unsigned char*self,int){at<void*>(self,0x44)=alloc(19*28);return self;}
void __attribute__((thiscall)) nop1(void*,void*){}
void __attribute__((thiscall)) nop0(void*){}
void __attribute__((thiscall)) nopRgb(void*,int,int,int){}
void*texture(const char*){return nullptr;}
void*__attribute__((thiscall)) bodyCtor(void*self){return self;}
void __attribute__((thiscall)) initItem(void*,int){}
unsigned getModel(unsigned checksum,int){return checksum;}
void*__attribute__((thiscall)) bitCtor(void*self){return self;}
long long makeHandle(void*){events.push_back({40});return 0x1234;}
void __attribute__((thiscall)) shadow(void*){events.push_back({41});}
void diagnostic(int,const char*){}
void numbers(const std::vector<int>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
struct Field{unsigned offset,size,sign;};
unsigned char*address(const Field&f){return f.offset>=0x400000?(unsigned char*)f.offset:actor+f.offset;}
int readInt(){int v;std::cin>>v;return v;}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 for(int i=0;i<4096;i++){double a=i*0.001536096911877394;
  reinterpret_cast<short*>(0x610C48)[2*i]=(short)(std::sin(a)*4096);reinterpret_cast<short*>(0x610C48)[2*i+1]=(short)(std::cos(a)*4096);}
@UNWIND@
 patch(0x4E5DA0,(void*)&rnd);patch(0x460C10,(void*)&runAnim);patch(0x471EA0,(void*)&sfx);patch(0x479D30,(void*)&xaPos);patch(0x479EE0,(void*)&xa);
 patch(0x403A90,(void*)&cleanUp);patch(0x4179F0,(void*)&camXZ);patch(0x417A70,(void*)&camY);patch(0x4167F0,(void*)&camMode);patch(0x416300,(void*)&tripod);
 patch(0x4D1870,(void*)&flick);patch(0x4583F0,(void*)&recover);patch(0x4F8600,(void*)&burst);patch(0x404320,(void*)&die);patch(0x4DFC20,(void*)&pulseNode);
 patch(0x4DFD30,(void*)&pulse);patch(0x4E6840,(void*)&ground);patch(0x475F50,(void*)&buildTransform);patch(0x453EE0,(void*)&hook);
 patch(0x4581A0,(void*)&dcmem);patch(0x458210,(void*)&memDelete);patch(0x4088A0,(void*)&bitNew);patch(0x455390,(void*)&classNew);
 patch(0x40A460,(void*)&ribbon);patch(0x40A6D0,(void*)&nop1);patch(0x40A6B0,(void*)&nop0);patch(0x40A920,(void*)&nopRgb);patch(0x4C94B0,(void*)&texture);
 patch(0x460080,(void*)&bodyCtor);patch(0x460020,(void*)&initItem);patch(0x4C93B0,(void*)&getModel);patch(0x408B10,(void*)&bitCtor);
 patch(0x458360,(void*)&makeHandle);patch(0x4D0BA0,(void*)&shadow);patch(0x4015B0,(void*)&diagnostic);
 playerVtable[3]=(void*)&playerHit;
 const Field doc[]={@DOC@};const Field sup[]={@SUPER@};
 const unsigned docFunctions[]={@DOCFN@};const unsigned superFunctions[]={@SUPERFN@};
 const unsigned ribbonsAt[]={0x580,0x404},clawsAt[]={0x570,0x3F4},buffersAt[]={0x530,0x3B4},blocksAt[]={0x4AC,0x348},cursorAt[]={0x4A8,0x344};
 int fn;
 while(std::cin>>boss>>fn){
  const Field*fields=boss?sup:doc;unsigned count=boss?sizeof sup/sizeof sup[0]:sizeof doc/sizeof doc[0];
  int arg[16];for(int&v:arg)v=readInt();
  int difficulty=readInt(),fastForward=readInt(),speechBusy=readInt(),cameraPresent=readInt(),px=readInt(),py=readInt(),pz=readInt(),
   pHealth=readInt(),synth=readInt(),suppress=readInt(),ceiling=readInt(),crawl=readInt(),pRadius=readInt(),pFlags=readInt();
  std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(camera,0,sizeof camera);std::memset(trap,0,sizeof trap);
  for(auto&s:switches)std::memset(s,0,sizeof s);
  events.clear();script.clear();underflow=0;
  for(unsigned i=0;i<count;i++){int v=readInt();unsigned char*p=address(fields[i]);
   if(fields[i].size==1)*p=(unsigned char)v;else if(fields[i].size==2)*reinterpret_cast<short*>(p)=(short)v;else *reinterpret_cast<int*>(p)=v;}
  int switchCount=readInt();
  mem<void*>(0x56E994)=nullptr;
  for(int i=0;i<switchCount;i++)at<int>(switches[i],0x100)=readInt();
  for(int i=switchCount-1;i>=0;i--){at<unsigned short>(switches[i],0x38)=407;
   at<void*>(switches[i],0x20)=mem<void*>(0x56E994);mem<void*>(0x56E994)=switches[i];}
  if(!boss)for(int i=0;i<switchCount&&i<4;i++)at<void*>(actor,0x4FC+4*i)=switches[i];
  if(!boss&&readInt())for(int i=0;i<4;i++)at<void*>(actor,0x4FC+4*i)=nullptr;
  for(int i=0;i<90;i++){int v=readInt();if(!boss)at<int>(actor,0x334+4*i)=v;}
  int words=readInt();commands.assign(words+8,(short)0xFF);for(int i=0;i<words;i++)commands[i]=(short)readInt();
  at<void*>(actor,cursorAt[boss])=(void*)(commands.data()+at<int>(actor,cursorAt[boss])/2);
  for(auto*n:nodes)std::free(n);nodes.clear();nodePointers.clear();
  int nodeCount=readInt();
  for(int i=0;i<nodeCount;i++){int bytes=readInt();auto*n=(unsigned char*)aligned_alloc(16,(bytes+31)&~15);std::memset(n,0,(bytes+31)&~15);
   for(int b=0;b<bytes;b++)n[b]=(unsigned char)readInt();nodes.push_back(n);nodePointers.push_back((unsigned)n);}
  mem<unsigned*>(0x6B466C)=nodePointers.data();mem<int>(0x6B4670)=nodeCount;
  int blockCount=readInt();int*previous=nullptr;
  for(int i=0;i<blockCount;i++){int type=readInt(),length=readInt();int*b=(int*)alloc(4*length);b[0]=type;b[1]=length;
   for(int k=2;k<length-1;k++)b[k]=readInt();b[length-1]=0;if(previous)previous[previous[1]-1]=(int)b;else at<int*>(actor,blocksAt[boss])=b;previous=b;}
  for(int arm=0;arm<4;arm++){int n=readInt();if(n<0)continue;int*b=(int*)alloc(12*n);for(int k=0;k<3*n;k++)b[k]=readInt();at<int*>(actor,buffersAt[boss]+4*arm)=b;}
  if(readInt())for(int arm=0;arm<4;arm++){auto*r=(unsigned char*)alloc(76);ribbon(r,18);at<void*>(actor,ribbonsAt[boss]+4*arm)=r;
   for(int k=0;k<19;k++)for(int c=0;c<3;c++)at<int>(at<void*>(r,0x44),28*k+4*c)=readInt();}
  int pops=readInt();for(int i=0;i<pops;i++)script.push_back(readInt());
  seed=readInt();
  *reinterpret_cast<void**>(0x6A9038)=player;at<void**>(player,0)=playerVtable;
  *reinterpret_cast<void**>(0x56F3B8)=cameraPresent?camera:nullptr;*reinterpret_cast<void**>(0x56E998)=nullptr;
  mem<int>(0x54D474)=difficulty;mem<unsigned char>(0x60CFC4)=(unsigned char)fastForward;mem<unsigned char>(0x682770)=(unsigned char)speechBusy;
  at<int>(player,8)=px;at<int>(player,12)=py;at<int>(player,16)=pz;at<short>(player,0xE2)=(short)pHealth;player[0x1AC]=(unsigned char)synth;
  at<int>(player,0xE18)=suppress;player[0x8E9]=(unsigned char)ceiling;player[0xAD4]=(unsigned char)crawl;
  at<unsigned short>(player,0xDC)=(unsigned short)pRadius;at<unsigned short>(player,0x46)=(unsigned short)pFlags;
  unsigned target=boss?superFunctions[fn]:docFunctions[fn];int result=0;std::vector<int>bezier;
  int kind=@KINDS@;
  if(kind==1){alignas(4) unsigned char info[0x20]={};info[0]=(unsigned char)arg[0];at<int>(info,4)=arg[1];at<unsigned short>(info,8)=(unsigned short)arg[2];
   at<int>(info,12)=arg[3];at<int>(info,16)=arg[4];at<int>(info,20)=arg[5];
   result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,void*)>(target)(actor,info);}
  else if(kind==2)reinterpret_cast<void(__attribute__((thiscall))*)(void*,unsigned,unsigned,int)>(target)(actor,arg[0],arg[1],arg[2]);
  else if(kind==3){int control[12];for(int i=0;i<12;i++)control[i]=arg[i];std::vector<int>out(7*arg[12],0x55555555);
   reinterpret_cast<void(__attribute__((thiscall))*)(void*,int*,int,int*)>(target)(actor,control,arg[12],out.data());
   for(int i=0;i<arg[12];i++)for(int c=0;c<3;c++)bezier.push_back(out[7*i+c]);}
  else if(kind==4)reinterpret_cast<void(__attribute__((fastcall))*)(void*,int)>(target)(actor,0x7777);
  else if(kind==5)reinterpret_cast<void(__attribute__((thiscall))*)(void*,int,int)>(target)(actor,arg[0],0);
  else reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(target)(actor);
  std::cout<<"{\"fields\":[";
  for(unsigned i=0;i<count;i++){if(i)std::cout<<',';unsigned char*p=address(fields[i]);long long v;
   if(fields[i].offset==cursorAt[boss])v=(long long)((short*)at<void*>(actor,cursorAt[boss])-commands.data())*2;
   else if(boss&&fields[i].offset==0x360)v=at<int>(actor,0x360)?1:0;
   else v=fields[i].size==1?(long long)*p:fields[i].size==2?(fields[i].sign?(long long)*reinterpret_cast<short*>(p):(long long)*reinterpret_cast<unsigned short*>(p))
    :(fields[i].sign?(long long)*reinterpret_cast<int*>(p):(long long)*reinterpret_cast<unsigned*>(p));std::cout<<v;}
  std::vector<int>history;if(!boss)for(int i=0;i<90;i++)history.push_back(at<int>(actor,0x334+4*i));
  std::vector<int>blocks;for(int*b=at<int*>(actor,blocksAt[boss]);b;b=(int*)b[b[1]-1]){blocks.push_back(b[0]);blocks.push_back(b[1]);for(int k=2;k<b[1]-1;k++)blocks.push_back(b[k]);}
  std::vector<int>buffers;for(int arm=0;arm<4;arm++){int*b=at<int*>(actor,buffersAt[boss]+4*arm);if(!b){buffers.push_back(-1);continue;}
   int n=sizes[b]/12;buffers.push_back(n);for(int k=0;k<3*n;k++)buffers.push_back(b[k]);}
  std::vector<int>arms;for(int arm=0;arm<4;arm++){auto*r=at<unsigned char*>(actor,ribbonsAt[boss]+4*arm);if(!r)continue;
   for(int k=0;k<19;k++)for(int c=0;c<3;c++)arms.push_back(at<int>(at<void*>(r,0x44),28*k+4*c));}
  std::vector<int>claws;for(int arm=0;arm<4;arm++){auto*c=at<unsigned char*>(actor,clawsAt[boss]+4*arm);if(!c)continue;
   for(int k=0;k<3;k++)claws.push_back(at<int>(c,8+4*k));for(int k=0;k<3;k++)claws.push_back(at<short>(c,0x14+2*k));}
  std::vector<int>switchStates;for(int i=0;i<switchCount;i++)switchStates.push_back(at<int>(switches[i],0x100));
  std::cout<<"],\"ret\":"<<result<<",\"unused\":"<<script.size()<<",\"underflow\":"<<underflow<<",\"history\":";numbers(history);
  std::cout<<",\"blocks\":";numbers(blocks);std::cout<<",\"buffers\":";numbers(buffers);std::cout<<",\"arms\":";numbers(arms);
  std::cout<<",\"claws\":";numbers(claws);std::cout<<",\"bezier\":";numbers(bezier);std::cout<<",\"switches\":";numbers(switchStates);
  std::cout<<",\"camera\":["<<at<int>(camera,0x2A4)<<','<<at<int>(camera,0x2A8)<<','<<(*reinterpret_cast<void**>(0x56E998)==actor?1:0)<<"],\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}
  std::cout<<"]}\n";
  for(int arm=0;arm<4;arm++){at<void*>(actor,ribbonsAt[boss]+4*arm)=nullptr;at<void*>(actor,clawsAt[boss]+4*arm)=nullptr;}
 }
}
'''

KIND = {0: 0, 'hit': 1, 'track': 2, 'bezier': 3, 'script': 4, 'node': 5}


def node_1002(subtype, links, position, value=0):
    data = bytearray(struct.pack('<HhH', 1002, subtype, len(links)) + b''.join(struct.pack('<H', link) for link in links))
    offset = (9 + 2 * len(links)) & ~3
    data += bytes(offset + 24 - len(data))
    struct.pack_into('<3i', data, offset, *position)
    struct.pack_into('<H', data, offset + 18, value)
    return bytes(data)


def node_object(links, position, actor_type=403):
    data = bytearray(struct.pack('<HhHH', 1, actor_type, 0, len(links)) + b''.join(struct.pack('<H', link) for link in links))
    data += bytes([1, 0xFF])
    offset = (len(data) - 1 + 4) & ~3
    data += bytes(offset + 24 - len(data))
    struct.pack_into('<3i', data, offset, *position)
    return bytes(data)


def commands(*items):
    words = []
    for time, opcode, *operands in items:
        words += [time & 0xFFFF, opcode, *[value & 0xFFFF for value in operands]]
    return [word - 0x10000 if word >= 0x8000 else word for word in words]


def case(boss, fn, arg=(), difficulty=1, fast_forward=0, speech_busy=0, camera=1, player=(400 << 12, 0, 300 << 12),
         player_health=100, synth=0, suppress=0, ceiling=0, crawl=0, player_radius=60, player_flags=0, switches=(),
         clear_switch_slots=0, history=None, script=(), nodes=(), blocks=(), buffers=(None,) * 4, ribbons=None, pops=(),
         seed=0, **fields):
    table = TABLES[boss]
    values = [0] * len(table)
    defaults = dict(BodyFlags=0x216, Health=600 if boss == 0 else 500, AnimSpeed=0x10000, Elapsed=2, Field21E=100,
                    ItemFlags=0x482)
    if boss == 0:
        defaults.update(Field324=25, Field554=4, Field4EC=1, Field518=455)
    else:
        defaults.update(Field36C=1024, Field370=0x10000, Field374=0x10000, Field3D8=4, Field39C=455, Electrified=1, Node=1)
    defaults.update(fields)
    for name, value in defaults.items():
        values[INDEX[boss][name]] = value
    args = list(arg) + [0] * (16 - len(arg))
    return dict(boss=boss, fn=fn, arg=args,
                globals=[difficulty, fast_forward, speech_busy, camera, *player, player_health, synth, suppress, ceiling, crawl,
                         player_radius, player_flags],
                fields=values, switches=list(switches), clear_switch_slots=clear_switch_slots,
                history=list(history or [0] * 90), script=list(script), nodes=[list(node) for node in nodes],
                blocks=[list(block) for block in blocks],
                buffers=[None if buffer is None else list(buffer) for buffer in buffers],
                ribbons=None if ribbons is None else list(ribbons), pops=list(pops), seed=seed)


def ribbon_points(base, step):
    return [base[c] + step[c] * point * (arm + 1) for arm in range(4) for point in range(19) for c in range(3)]


def doc_cases():
    add = []
    near = (180 << 12, 0, 150 << 12)
    far = (900 << 12, 0, 900 << 12)
    # Hit (0x4389A0)
    for flags, damage, state, sub, radius, health, dx, dz in [
        (8, 50, 0x400, 1, 100, 600, 4096, 0), (8, 50, 0x400, 1, 100, 600, -4096, 0), (8, 50, 0x1000, 0, 100, 600, 0, 4096),
        (8, 50, 0x1000, 0, 100, 600, 0, -4096), (8, 50, 0x2000, 0, 100, 600, 4096, 0), (0, 50, 0x400, 1, 100, 600, 0, 0),
        (8, 700, 0x400, 1, 100, 600, 0, 0), (8, 50, 2, 0, 100, 600, 0, 0), (8, 50, 0x400, 1, 0, 600, 0, 0),
        (8, 50, 0x400, 1, 100, -1, 0, 0), (8, 600, 0x2000, 1, 100, 600, 0, 0), (8, 30, 0x400, 1, 100, 600, 2896, 2896),
    ]:
        add.append(case(0, 0, (flags, 0, damage, dx, 0, dz), State=state, Substate=sub, MinorRadius=radius, Health=health,
                        AngY=1024, PosX=50 << 12, PosZ=60 << 12))
    # TakeHit (0x4367E0)
    for sub, combat, finished, web in [(0, 0, 0, 0), (0, 0x10, 0, 1), (0, 0x20, 0, 0), (0, 0x40, 0, 0), (1, 0, 0, 0), (1, 0, 1, 0),
                                       (2, 0, 1, 0)]:
        add.append(case(0, 1, State=0x2000, Substate=sub, CombatFlags=combat, Finished=finished, TrapWeb=web))
    # PlayIdleOrGloatAnim (0x436890)
    for combat, f554, health, f55c, ph in [(0, 4, 600, 0, 100), (0, 4, 300, 0, 100), (0, 4, 100, 0, 100), (0, 4, 600, 601, 100),
                                           (0, 4, 300, 601, 100), (0, 4, 600, 0, 0), (0, 0, 600, 0, 100), (8, 4, 600, 0, 100)]:
        add.append(case(0, 2, CombatFlags=combat, Field554=f554, Health=health, Field55C=f55c, player_health=ph))
    # Initialise (0x436980)
    for pops, health in [((900 << 12,), 600), ((-1,), 350), ((5 << 12,), 150)]:
        add.append(case(0, 3, State=1, switches=(1, 1, 1, 1), clear_switch_slots=1, pops=pops, Health=health, PosY=77 << 12, seed=3))
    # SelectAttack (0x436AD0)
    for extra, seed in [
        (dict(Substate=0), 0), (dict(Substate=0), 7), (dict(Substate=0, Field554=0), 0), (dict(Substate=1, Reg0=30), 0),
        (dict(Substate=1, Reg0=2), 0), (dict(Substate=1, Reg0=2, Health=300), 0), (dict(Substate=1, Reg0=2, Health=100), 0),
        (dict(Substate=1, Reg0=1, Finished=1), 0), (dict(Substate=1, Reg0=1, Finished=1, Field55C=700), 0),
        (dict(Substate=1, Reg0=40, CombatFlags=8), 0), (dict(Substate=0, CombatFlags=8, Field554=0), 0),
        (dict(Field558=30), 0), (dict(Field558=30, Finished=1), 0), (dict(Field558=60), 0), (dict(Field558=60, Health=500), 0),
        (dict(Substate=2), 0), (dict(Substate=1, Reg0=0), 0),
    ]:
        add.append(case(0, 4, State=2, seed=seed, **extra))
    add.append(case(0, 4, State=2, Substate=0, difficulty=0, seed=5))
    # Attack leaves 8/32/128/512, Hang and ZeroArm.
    hits = dict(Hit0=0, Hit1=0, Hit2=0, Hit3=0)
    for fn, state, extras in [
        (5, 8, [dict(Substate=0), dict(Substate=1, Reg0=36, Reg2=999, Frame=3), dict(Substate=1, Reg0=36, Reg2=5, Frame=6),
                dict(Substate=1, Reg0=37, Reg2=5, Frame=6), dict(Substate=1, Reg0=39, Reg2=5, Frame=6),
                dict(Substate=1, Animation=36, Finished=1, Reg0=36, Reg2=999), dict(Substate=1, Animation=37, Finished=1, Reg2=999),
                dict(Substate=1, Animation=39, Finished=1, Reg2=999), dict(Substate=1, Animation=36, Finished=1, Reg3=1, Reg2=999),
                dict(Substate=1, Animation=37, Finished=1, Field55C=601, Reg2=999), dict(Substate=1, Hit2=8, Reg2=999),
                dict(Substate=2), dict(Substate=2, Finished=1, Mask0=0x7E000), dict(Substate=3), dict(Field324=20), dict(Field324=29)]),
        (6, 32, [dict(Substate=0), dict(Substate=1, Reg1=30, Frame=20), dict(Substate=1, Reg1=30, Frame=30, CombatFlags=3),
                 dict(Substate=2, Reg2=52, Frame=51), dict(Substate=2, Reg2=52, Frame=52), dict(Substate=2, Reg2=0, Hit1=4),
                 dict(Substate=2, Finished=1, CombatFlags=0x82), dict(Substate=3)]),
        (7, 128, [dict(Substate=0), dict(Substate=1, Reg0=2, Reg1=5, Frame=5), dict(Substate=1, Reg1=5, Frame=4),
                  dict(Substate=2, Reg0=1, Reg2=99, Hit1=1), dict(Substate=2, Reg0=1, Reg2=99, Hit0=1),
                  dict(Substate=2, Reg0=0, Reg2=10, Frame=10), dict(Substate=2, Reg0=1, Reg2=10, Frame=10),
                  dict(Substate=2, Reg0=2, Reg2=10, Frame=10), dict(Substate=2, Reg0=3, Reg2=10, Frame=10),
                  dict(Substate=2, Animation=11, Finished=1, Reg2=99), dict(Substate=2, Animation=12, Finished=1, Reg2=99),
                  dict(Substate=2, Animation=13, Finished=1, Reg2=99), dict(Substate=2, Animation=12, Finished=1, Reg2=99, Reg3=1),
                  dict(Substate=2, Animation=13, Finished=1, Reg2=99, Field55C=181), dict(Substate=3, Finished=1), dict(Substate=4)]),
        (8, 512, [dict(Substate=0), dict(Substate=1, Reg0=3, Reg1=7, Frame=7), dict(Substate=2, Reg0=0, Reg2=10, Frame=10),
                  dict(Substate=2, Reg0=1, Reg2=10, Frame=10), dict(Substate=2, Reg0=2, Reg2=10, Frame=10),
                  dict(Substate=2, Reg0=3, Reg2=10, Frame=10), dict(Substate=2, Animation=16, Finished=1, Reg2=99),
                  dict(Substate=2, Animation=17, Finished=1, Reg2=99), dict(Substate=2, Animation=18, Finished=1, Reg2=99),
                  dict(Substate=2, Animation=18, Finished=1, Reg2=99, CombatFlags=8), dict(Substate=2, Reg0=2, Hit2=2, Reg2=99),
                  dict(Substate=3, Finished=1)]),
        (9, 1024, [dict(Substate=0), dict(Substate=0, Finished=1, Animation=23), dict(Substate=0, Finished=1, Animation=5),
                   dict(Substate=1, Field4B8=5), dict(Substate=1, TrapWeb=1), dict(Substate=1), dict(Substate=1, Finished=1, Animation=32)]),
        (10, 0x800, [dict(Substate=0), dict(Substate=1, Frame=15), dict(Substate=1, Frame=16), dict(Substate=2, Hit3=1),
                     dict(Substate=2, Finished=1, Animation=24), dict(Substate=2, Finished=1, Animation=25, Health=500),
                     dict(Substate=2, Finished=1, Animation=25, Health=100), dict(Substate=3), dict(Substate=3, Finished=1),
                     dict(Substate=4)]),
    ]:
        for index, extra in enumerate(extras):
            for player_position in ((near, far) if fn in (5, 7, 8) and extra.get('Finished') else (near,)):
                values = dict(hits)
                values.update(extra)
                add.append(case(0, fn, State=state, player=player_position, seed=index, PosX=20 << 12, PosZ=10 << 12, **values))
    # PlaySounds (0x434F90)
    for animation, frames in [(10, (0, 4, 50, 54)), (11, (8,)), (12, (-1, 0, 4, 8, 14, 22)), (13, (14,)), (16, (4,)),
                              (17, (0, 8, 16, 24)), (18, (24,)), (36, (4, 64)), (37, (4, 34, 54, 84)), (39, (84,)), (5, (90,))]:
        for frame in frames:
            for flags in (0, 1, 3, 7):
                add.append(case(0, 11, Animation=animation, Frame=frame, SoundFlags=flags, seed=frame + flags))
    # TrackArm (0x435580)
    for arm, count, mask, buffers in [(0, 6, 0x7E000, (None,) * 4), (2, 0, 0, ([], None, [1, 2, 3], None)),
                                      (3, 1, 0x40000, (None, None, None, [4, 5, 6]))]:
        add.append(case(0, 12, (arm, count, mask), buffers=buffers, Mask2=0x10000))
    # DoArmCollision (0x4353A0)
    ribbon = ribbon_points((100 << 12, 20 << 12, 80 << 12), (6 << 12, 1 << 12, 3 << 12))
    for masks, buffers, player, radius, flags in [
        ((0x80000000 | 0x7E000, 0, 0, 0), ([0] * 18, None, None, None), (120 << 12, 0, 90 << 12), 60, 0),
        ((0x7E000, 0x40000, 0, 0x70000), ([(150 + k) << 12 for k in range(18)], [50 << 12, 40 << 12, 60 << 12], None,
                                           [(100 + 7 * k) << 12 for k in range(9)]), (160 << 12, 30 << 12, 130 << 12), 60, 0),
        ((0x7E000, 0, 0, 0), ([(150 + k) << 12 for k in range(18)], None, None, None), (160 << 12, 30 << 12, 130 << 12), 60, 0x40),
        ((0x7C000, 0x7C000, 0x7C000, 0x7C000), ([3 << 12] * 15, [700 << 12] * 15, [-300 << 12] * 15, [(500 + k) << 12 for k in range(15)]),
         (500 << 12, 100 << 12, 300 << 12), 30, 0),
        ((0, 0, 0, 0), (None,) * 4, (0, 0, 0), 60, 0),
    ]:
        add.append(case(0, 13, Mask0=masks[0], Mask1=masks[1], Mask2=masks[2], Mask3=masks[3], Hit0=5, Hit1=6,
                        buffers=buffers, ribbons=ribbon, player=player, player_radius=radius, player_flags=flags,
                        PosX=10 << 12, PosY=5 << 12, PosZ=-20 << 12))
    # Bezier (0x438B50)
    for control, count, step in [((0, 0, 0, 10, 20, 30, 40, 50, 60, 70, 80, 90), 10, 455),
                                 ((-50, 7, 3, 12, -90, 40, 300, 2, -8, -5, -5, -5), 10, 455),
                                 ((1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12), 2, 455), ((5, 5, 5, -5, -5, -5, 9, 9, 9, 0, 0, 0), 6, 819)]:
        add.append(case(0, 14, (*control, count), Field518=step, PosX=1234567, PosY=-7654321, PosZ=999))
    # Command script (0x4347F0)
    pos = (1000, 50, -2000)
    trig = [node_1002(0, [], (0, 0, 0)), node_1002(1, [2], pos), node_1002(2, [], (1100, 60, -1500)),
            node_object([1], (300, 10, 400))]
    scripts = [
        (commands((0, 6, 1, 50), (0, 255)), dict(), ()),
        (commands((0, 1, 1), (0, 4, 38, 13, 300), (5, 8, 9, 20), (0, 16, 3), (0, 15, 7), (0, 255)), dict(), (700 << 12,)),
        (commands((-1, 6, 4, 3), (3, 255)), dict(ScriptClock=1), ()),
        (commands((0, 15, 7)), dict(Animation=7, Finished=0), ()),
        (commands((0, 15, 7)), dict(Animation=7, Finished=1), ()),
        (commands((0, 99), (0, 255)), dict(), ()),
    ]
    for words, extra, pops in scripts:
        add.append(case(0, 15, ScriptReading=1, ScriptRunning=1, script=words, nodes=trig, pops=pops, **extra))
    for blocks, extra in [
        ([(6, 5, 3, 1), (8, 5, 44, 10), (15, 3)], dict(Animation=3)), ([(6, 5, 3, 1), (8, 5, 44, 1)], dict(Animation=4, Elapsed=2)),
        ([(15, 3)], dict(Signals=3)), ([(15, 3)], dict(Finished=1, Animation=12)), ([(6, 5, 9, 40)], dict(Finished=1, Animation=9)),
    ]:
        add.append(case(0, 15, ScriptRunning=1, script=commands((0, 255)), nodes=trig, blocks=blocks, **extra))
    add.append(case(0, 15, ScriptRunning=1, ScriptReading=1, SkipNode=1, fast_forward=1, script=commands((0, 255)), nodes=trig,
                    blocks=[(6, 5, 3, 9)]))
    add.append(case(0, 15, ScriptRunning=1, ScriptReading=1, SkipNode=0, fast_forward=1, script=commands((0, 255)), nodes=trig))
    # Intro (0x434E80)
    add.append(case(0, 16, State=0x10000, Substate=0, script=commands((0, 6, 1, 50), (0, 255)), nodes=trig))
    add.append(case(0, 16, State=0x10000, Substate=1, ScriptRunning=0, script=commands((0, 255)), nodes=trig))
    add.append(case(0, 16, State=0x10000, Substate=1, ScriptRunning=1, blocks=[(6, 5, 1, 0)], script=commands((0, 255)), nodes=trig))
    add.append(case(0, 16, State=0x10000, Substate=2, script=commands((0, 255)), nodes=trig))
    # AI frames (0x435610) with every real leaf, BuildArms and DoArmCollision.
    history = [((k % 7) * 9000 + k * 4096, k * 300, -k * 5000) for k in range(30)]
    history = [value for vector in history for value in vector]
    dying_nodes = [node_1002(0, [], (5, 5, 5)), node_object([], (0, 0, 0)), node_object([], (1, 1, 1)), node_object([], (0, 0, 0))]
    frames = [
        dict(State=0x8000, Finished=1), dict(State=0x8000), dict(State=0x1000, Frame=11), dict(State=0x1000, Frame=39, Substate=1),
        dict(State=0x1000, Frame=39, Substate=1, Finished=1, Health=40), dict(State=0x1000, Frame=11, Health=30),
        dict(State=0x4000), dict(State=0x4000, Finished=1, CombatFlags=1), dict(State=0x4000, Substate=1, Reg0=3),
        dict(State=0x4000, Substate=1, Reg0=1), dict(State=0x4000, Substate=1, Reg0=1, speech_busy=1),
        dict(State=0x4000, Substate=1, Reg0=1, nodes=dying_nodes), dict(State=0x4000, Substate=2), dict(State=4),
        dict(State=2, CombatFlags=2), dict(State=2, CombatFlags=2, Field324=3, AngY=4000), dict(State=2, CombatFlags=1),
        dict(State=2, CombatFlags=5, Field328X=99 << 12, Field328Z=-99 << 12), dict(State=2, Field4BC=1, Field4B8=1),
        dict(State=2, Field4BC=9, Field4B8=9), dict(State=2, ceiling=1), dict(State=2, ceiling=1, CeilingLatch=1),
        dict(State=2, CeilingLatch=1), dict(State=2, CeilingLatch=1, synth=1), dict(State=2, ceiling=1, camera=0),
        dict(State=2, crawl=1, Field4C0=58), dict(State=2, crawl=1), dict(State=2, Field4C0=7), dict(State=2, Messages=1),
        dict(State=1, switches=(1, 1, 1, 1), clear_switch_slots=1, pops=(10 << 12,)),
        dict(State=0x10000, script=commands((0, 6, 1, 50), (0, 255)), nodes=dying_nodes),
        dict(State=0x400, Substate=1, Field4B8=0, Mask0=0x7E000, buffers=([(150 + k) << 12 for k in range(18)], None, None, None)),
        dict(State=0x800, Substate=2, Mask0=0x8007E000, buffers=([0] * 18, None, None, None)),
    ]
    for index, frame in enumerate(frames):
        frame = dict(frame)
        frame.setdefault('switches', (1, 1, 1, 1))
        frame.setdefault('history', history)
        frame.setdefault('AngY', 700)
        add.append(case(0, 17, seed=index, PosX=30 << 12, PosY=-10 << 12, PosZ=40 << 12, **frame))
    for f4ec, f4f0, f4f4, f4f8, f554, states, seed in [
        (1, 0x1E0, 0, 0, 4, (1, 1, 1, 1), 0), (1, 0x1E0, 1, 0, 4, (1, 2, 1, 2), 0), (1, 0x100, 0, 0, 0, (1, 1, 1, 1), 0),
        (2, 0, 2, 0, 4, (1, 1, 1, 1), 1), (2, 0, 2, 0, 4, (1, 1, 2, 1), 1), (2, 0, 3, 7, 4, (1, 1, 1, 1), 2),
        (2, 0, 0, 14, 1, (1, 1, 1, 1), 4), (2, 0, 1, 1, 2, (2, 1, 2, 2), 9), (2, 0, 3, 0, 4, (2, 2, 2, 1), 13),
    ]:
        add.append(case(0, 17, State=0x8000, Field4EC=f4ec, Field4F0=f4f0, Field4F4=f4f4, Field4F8=f4f8, Field554=f554,
                        switches=states, seed=seed, history=history))
    # BuildArms (0x435E40)
    for position, angle in [((0, 0, 0), 0), ((123 << 12, -45 << 12, 77 << 12), 900), ((-5000, 70000, 3), 3000)]:
        add.append(case(0, 18, PosX=position[0], PosY=position[1], PosZ=position[2], AngY=angle))
    return add


def super_cases():
    add = []
    near = (180 << 12, 0, 150 << 12)
    far = (900 << 12, 0, 900 << 12)
    # Hit (0x4D0860)
    for flags, damage, state, radius, health, dx, dz in [
        (8, 50, 1024, 100, 500, 4096, 0), (8, 50, 1024, 100, 500, -4096, 0), (8, 50, 1024, 100, 500, 0, -4096),
        (0, 50, 1024, 100, 500, 0, 0), (8, 600, 1024, 100, 500, 0, 0), (8, 50, 2, 100, 500, 0, 0), (8, 50, 1024, 0, 500, 0, 0),
        (8, 50, 1024, 100, -1, 0, 0), (8, 30, 1024, 100, 500, 2896, -2896),
    ]:
        add.append(case(1, 0, (flags, 0, damage, dx, 0, dz), State=state, MinorRadius=radius, Health=health, AngY=3000,
                        CombatFlags=0xFF))
    # DoPhysics (0x4CCDF0)
    for extra in [dict(), dict(ScriptRunning=1, AngVelY=40, AngAccY=8), dict(CombatFlags=0x100, TargetX=500 << 12, TargetZ=200 << 12),
                  dict(CombatFlags=0x100, TargetX=-500 << 12, TargetZ=200 << 12, AngY=100, Field374=0x20000),
                  dict(CombatFlags=0x100, TargetX=5 << 12, TargetZ=-900 << 12, AngY=2048, AngVelY=70),
                  dict(CombatFlags=0x100, TargetX=1, Elapsed=3, AngVelX=9, AngAccX=-3, VelX=5000), dict(AngVelX=5, AngAccX=1, VelZ=-77, Elapsed=0)]:
        values = dict(PosX=10 << 12, PosY=-3 << 12, PosZ=20 << 12)
        values.update(extra)
        add.append(case(1, 1, **values))
    # PlaySounds (0x4CCC50)
    for animation, frames in [(1, (-1, 0, 20)), (4, (0,)), (6, (19, 20)), (2, (40,))]:
        for frame in frames:
            for flags in (0, 1, 3):
                add.append(case(1, 2, Animation=animation, Frame=frame, SoundFlags=flags, seed=frame + flags))
    # PlayIdleOrGloatAnim (0x4CE0D0)
    for combat, f3d8, f3e0, f3d4, ph in [(0, 4, 0, 0, 100), (0, 4, 601, 0, 100), (0, 4, 601, 1, 100), (0, 4, 0, 0, 0),
                                         (0, 0, 0, 0, 100), (0x10, 4, 0, 0, 100)]:
        add.append(case(1, 3, CombatFlags=combat, Field3D8=f3d8, Field3E0=f3e0, Field3D4=f3d4, player_health=ph))
    # GetNextTargetNode (0x4CE180) / CreateExplosion (0x4CE3D0)
    trig = [node_1002(0, [1, 2, 3, 4, 5, 6, 7, 8, 9], (0, 0, 0)), node_1002(512, [], (1, 2, 3), 77),
            node_1002(256, [], (4, 5, 6)), node_1002(64, [], (300, 10, -200)), node_1002(4, [10, 11], (7, 8, 9)),
            node_1002(8, [], (1, 1, 1), 900), node_1002(16, [], (2, 2, 2), 3), node_1002(32, [], (3, 3, 3), 2500),
            node_1002(1, [], (100, 20, 300)), node_1002(2, [], (-100, 20, -300)), node_1002(0, [], (0, 0, 0)), node_1002(0, [], (9, 9, 9))]
    trig2 = [node_1002(0, [1, 2], (0, 0, 0)), node_1002(2, [], (-100, 20, -300)), node_1002(1, [], (100, 20, 300))]
    for nodes, pops, extra in [(trig, (), dict()), (trig2, (500 << 12,), dict()), (trig2, (-1,), dict()),
                               ([node_1002(0, [1], (0, 0, 0)), node_object([], (5, 5, 5))], (), dict())]:
        add.append(case(1, 4, Field368=0, nodes=nodes, pops=pops, AngY=1000, PosX=10 << 12, **extra))
    for node, angle in [(3, 0), (3, 2048), (1, 1024), (2, 3072)]:
        add.append(case(1, 5, (node,), nodes=trig, AngY=angle, State=2, Substate=1, CombatFlags=0x101, VelX=99))
    # Attack leaves 8/32/128/512, Hang and 2048.
    for fn, state, extras in [
        (6, 8, [dict(Substate=0), dict(Substate=1, Reg0=36, Reg2=5, Frame=6), dict(Substate=1, Reg0=37, Reg2=5, Frame=6),
                dict(Substate=1, Reg0=39, Reg2=5, Frame=6), dict(Substate=1, Reg0=38, Reg2=5, Frame=6),
                dict(Substate=1, Animation=36, Finished=1, Reg2=999), dict(Substate=1, Animation=37, Finished=1, Reg2=999),
                dict(Substate=1, Animation=39, Finished=1, Reg2=999, CombatFlags=0x10), dict(Substate=2, Finished=1),
                dict(Substate=3)]),
        (7, 32, [dict(Substate=0), dict(Substate=1, Reg1=28, Frame=28), dict(Substate=2, Reg2=40, Frame=40),
                 dict(Substate=2, Reg2=0, Hit0=1), dict(Substate=2, Finished=1)]),
        (8, 128, [dict(Substate=0), dict(Substate=1, Reg0=1, Reg1=7, Frame=7), dict(Substate=2, Reg0=0, Reg2=10, Frame=10),
                  dict(Substate=2, Reg0=1, Reg2=10, Frame=10), dict(Substate=2, Reg0=2, Reg2=10, Frame=10),
                  dict(Substate=2, Reg0=3, Reg2=10, Frame=10), dict(Substate=2, Animation=11, Finished=1, Reg2=99),
                  dict(Substate=2, Animation=12, Finished=1, Reg2=99), dict(Substate=2, Animation=13, Finished=1, Reg2=99),
                  dict(Substate=3, Finished=1)]),
        (9, 512, [dict(Substate=0), dict(Substate=1, Reg0=2, Reg1=7, Frame=7), dict(Substate=2, Reg0=3, Reg2=10, Frame=10),
                  dict(Substate=2, Animation=16, Finished=1, Reg2=99), dict(Substate=2, Animation=17, Finished=1, Reg2=99),
                  dict(Substate=2, Animation=18, Finished=1, Reg2=99, Field3E0=601), dict(Substate=3, Finished=1)]),
        (10, 1024, [dict(Substate=0), dict(Substate=1, Reg0=9), dict(Substate=1, Reg0=2), dict(Substate=2)]),
        (11, 2048, [dict(Substate=0), dict(Substate=1, Frame=16), dict(Substate=2, Hit2=1), dict(Substate=2, Finished=1, Animation=24),
                    dict(Substate=2, Finished=1, Animation=25), dict(Substate=2, Finished=1, Animation=25, Field3D4=1),
                    dict(Substate=3, Finished=1)]),
    ]:
        for index, extra in enumerate(extras):
            for player_position in ((near, far) if fn in (6, 8, 9) and extra.get('Finished') else (near,)):
                add.append(case(1, fn, State=state, player=player_position, seed=index, PosX=20 << 12, PosZ=10 << 12, **extra))
    # TrackArm (0x4CCD50) and Bezier (0x4D09E0)
    add.append(case(1, 12, (1, 6, 0x7E000)))
    add.append(case(1, 12, (2, 0, 0), buffers=(None, None, [1, 2, 3], None)))
    for control, count, step in [((0, 0, 0, 10, 20, 30, 40, 50, 60, 70, 80, 90), 10, 455), ((-9, 8, 7, 6, -5, 4, 3, 2, -1, 0, 1, 2), 10, 300)]:
        add.append(case(1, 13, (*control, count), Field39C=step, PosX=4444, PosY=-55555, PosZ=666666))
    # Command script (0x4CC1F0) with move commands 2 and 5.
    trig3 = [node_1002(0, [], (0, 0, 0)), node_1002(0, [2], (1000, 50, -2000)), node_1002(0, [], (1200, 60, -1500)),
             node_1002(0, [], (10, 0, 30))]
    for words, blocks, extra, pops in [
        (commands((0, 6, 10, 690), (0, 255)), [], dict(), ()),
        (commands((0, 6, 1, 5), (0, 2, 3), (0, 255)), [], dict(), ()),
        (commands((0, 5, 2, 9), (0, 255)), [], dict(), ()),
        (commands((0, 1, 1), (0, 16, 2), (0, 8, 3, 4), (0, 15, 2)), [], dict(), (100 << 12,)),
        (commands((0, 255)), [(2, 5, 1000 << 12, -2000 << 12)], dict(ScriptReading=0), ()),
        (commands((0, 255)), [(2, 5, 40 << 12, 60 << 12)], dict(ScriptReading=0), ()),
        (commands((0, 255)), [(5, 7, 1000 << 12, 50 << 12, -2000 << 12, 3)], dict(ScriptReading=0), ()),
        (commands((0, 255)), [(5, 7, 40 << 12, 0, 60 << 12, 3)], dict(ScriptReading=0), ()),
    ]:
        add.append(case(1, 14, ScriptReading=extra.get('ScriptReading', 1), ScriptRunning=1, script=words, nodes=trig3, blocks=blocks,
                        pops=pops, PosX=10 << 12, PosZ=30 << 12, AngY=500))
    add.append(case(1, 14, ScriptReading=1, ScriptRunning=1, SkipNode=1, fast_forward=1, script=commands((0, 255)), nodes=trig3,
                    blocks=[(2, 5, 0, 0)], PosY=7 << 12))
    # AI frames (0x4CCF80) with every real leaf and BuildArms.
    frames = [
        dict(State=1, Node=33), dict(State=0x10000, script=commands((0, 6, 10, 690), (0, 255)), nodes=trig3),
        dict(State=0x10000, Substate=1, ScriptRunning=0, nodes=trig3), dict(State=0x10000, Substate=3, nodes=trig3),
        dict(State=2, Substate=0, Field368=0, nodes=trig2, pops=(1 << 12, 50 << 12)),
        dict(State=2, Substate=0, Field368=0, nodes=trig2, Field354=1, pops=(1 << 12, 50 << 12)),
        dict(State=2, Substate=1, Finished=1, TargetX=9000 << 12, pops=(1 << 12,)),
        dict(State=2, Substate=1, Finished=1, Field355=1, TargetX=9000 << 12, pops=(1 << 12,)),
        dict(State=2, Substate=1, Finished=1, Field354=1, Field355=1, TargetX=9000 << 12, pops=(1 << 12,)),
        dict(State=2, Substate=1, Field368=0, nodes=trig2, TargetX=30 << 12, TargetZ=40 << 12, pops=(1 << 12, 2 << 12)),
        dict(State=2, Substate=1, Field358=0, player=(30 << 12, 0, -900 << 12), Field35C=170, AngY=2048, TargetX=9000 << 12, pops=(0,)),
        dict(State=2, Substate=1, Field358=1, nodes=trig2, player=(30 << 12, 0, 900 << 12), Field35C=179, TargetX=9000 << 12, pops=(0,)),
        dict(State=2, Substate=1, Field358=1, nodes=trig2, player=(30 << 12, 0, 900 << 12), Field35C=179, difficulty=2, TargetX=9000 << 12, pops=(0,)),
        dict(State=2, Substate=1, Field358=1, nodes=trig2, player=(30 << 12, 0, 900 << 12), difficulty=3, TargetX=9000 << 12, pops=(0,)),
        dict(State=4, pops=(0,)), dict(State=4096, Finished=1, pops=(0,)), dict(State=0x2000, Substate=0, Field354=1, pops=(0,)),
        dict(State=0x2000, Substate=0, pops=(0,)), dict(State=0x2000, Substate=1, Finished=1, pops=(0,)),
        dict(State=0x4000, pops=(0,)), dict(State=0x4000, Finished=1, pops=(0,)), dict(State=0x4000, Substate=1, Reg0=1, pops=(0,)),
        dict(State=0x4000, Substate=1, Reg0=3, pops=(0,)), dict(State=0x8000, Finished=1, pops=(0,)),
        dict(State=1024, Electrified=0, Messages=1, pops=(0,)), dict(State=7, pops=(0,)),
        dict(State=4, Field36C=10, Field374=0x10000, pops=(0,)), dict(State=4, Field36C=10, Field374=0x24000, pops=(0,)),
        dict(State=4, Field374=0x30000, pops=(0,)), dict(State=4, Field374=0x8000, pops=(0,)),
    ]
    for index, frame in enumerate(frames):
        frame = dict(frame)
        frame.setdefault('player', (300 << 12, 0, 200 << 12))
        frame.setdefault('PosX', 30 << 12)
        add.append(case(1, 15, seed=index, PosY=-10 << 12, PosZ=40 << 12, **frame))
    # BuildArms (0x4CD7A0)
    for position in [(0, 0, 0), (123 << 12, -45 << 12, 77 << 12)]:
        add.append(case(1, 16, PosX=position[0], PosY=position[1], PosZ=position[2]))
    return add


def row(c):
    values = [c['boss'], c['fn'], *c['arg'], *c['globals'], *c['fields'], len(c['switches']), *c['switches']]
    if c['boss'] == 0:
        values.append(c['clear_switch_slots'])
    values += c['history'] + [len(c['script']), *c['script'], len(c['nodes'])]
    for node in c['nodes']:
        values += [len(node), *node]
    values.append(len(c['blocks']))
    for block in c['blocks']:
        values += list(block)
    for buffer in c['buffers']:
        values += [-1] if buffer is None else [len(buffer) // 3, *buffer]
    values += [0] if c['ribbons'] is None else [1, *c['ribbons']]
    values += [len(c['pops']), *c['pops'], c['seed']]
    return ' '.join(str(((value + 0x80000000) & 0xFFFFFFFF) - 0x80000000) for value in values)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    kinds = '{' + ','.join(str(KIND[kind]) for _, kind in FUNCTIONS[0]) + '}'
    source = (CPP.replace('@UNWIND@', '\n'.join(f' omitUnwind(0x{start:X},0x{end:X});' for start, end in UNWIND))
              .replace('@DOC@', ','.join(f'{{0x{offset:X},{size},{signed}}}' for _, offset, size, signed in DOC))
              .replace('@SUPER@', ','.join(f'{{0x{offset:X},{size},{signed}}}' for _, offset, size, signed in SUPER))
              .replace('@DOCFN@', ','.join(f'0x{address:X}' for address, _ in FUNCTIONS[0]))
              .replace('@SUPERFN@', ','.join(f'0x{address:X}' for address, _ in FUNCTIONS[1]))
              .replace('@KINDS@', '(boss?std::vector<int>{' + ','.join(str(KIND[kind]) for _, kind in FUNCTIONS[1]) +
                       '}:std::vector<int>' + kinds + ')[fn]'))
    corpus = doc_cases() + super_cases()
    with tempfile.TemporaryDirectory(prefix='openspidey-ock-ai-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(source)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        rows = '\n'.join(row(c) for c in corpus) + '\n'
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=rows.encode())
    fixture = [dict(input=c, expected=json.loads(line)) for c, line in zip(corpus, output.decode().splitlines(), strict=True)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/ock-ai.json'
    out.write_text(json.dumps(dict(fields=[[name for name, *_ in table] for table in TABLES], cases=fixture),
                              separators=(',', ':')) + '\n')
    print(f'Captured {len(fixture)} original CDocOc/CSuperDocOck AI cases.')


if __name__ == '__main__':
    main()
