"""Capture whole PC CScorpion::AttackEnvironmentalObject (0x485D90) and its strike helpers.

Neutralize, aim, distance and the vector helpers run unchanged. Allocation, animation,
speech, line of sight, tail collision, the player reaction and the body virtuals are transport.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


FIELDS = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'signals', 'reaction', 'field310', 'slide',
          'attackIndex', 'kind', 'distance', 'distClock', 'attackClock', 'quip', 'quipSuppression', 'envSuppression',
          'playerUpdates', 'px', 'py', 'pz', 'angleY', 'clip', 'frame', 'finished', 'movement', 'clearance', 'push',
          'elapsed', 'playerX', 'playerY', 'playerZ', 'playerFlags', 'jonahX', 'jonahY', 'jonahZ', 'jonahFlags',
          'jonahHealth', 'jonahSignals', 'hasJonah', 'cachedJonah', 'hiding', 'held', 'targetId', 'targetValidation',
          'envCount', 'envX', 'envY', 'envZ', 'envFlags', 'env2X', 'env2Y', 'env2Z', 'env2Flags',
          'trailX', 'trailY', 'trailZ', 'nodeX', 'nodeY', 'nodeZ', 'los', 'collide', 'collideX', 'collideY', 'collideZ',
          'collidePart', 'lineItem', 'alloc', 'speechOk', 'rand0', 'rand1', 'rand2', 'rand3',
          's0', 's0s', 's1', 's1s', 's2', 's2s', 's3', 's3s', 's4', 's4s', 'obsX', 'obsY', 'obsZ', 'wayX', 'wayY', 'wayZ']

HARNESS = r'''
#include "original_executable.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <vector>
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
template<class T>T&mem(unsigned a){return *reinterpret_cast<T*>(a);}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void stripSeh(unsigned from,unsigned to){for(auto*p=(unsigned char*)from;p<(unsigned char*)to;p++){
 if(!std::memcmp(p,"\x64\xA1\0\0\0\0",6)){std::memcpy(p,"\x31\xC0\x90\x90\x90\x90",6);p+=5;}
 else if(p[0]==0x64&&p[1]==0x89&&(p[2]==0x25||p[2]==0x0D)&&!std::memcmp(p+3,"\0\0\0\0",4)){std::memset(p,0x90,7);p+=6;}}}
enum Field{GENERATED_FIELDS,FieldCount};long long input[FieldCount];
alignas(4)unsigned char actor[0xC28],player[0xF20],jonah[0x400],env[0x100],env2[0x100],block[0x80];
void*vt[8];
std::vector<std::vector<long long>>events;
int rolls;
int identity(void*p){if(p==player)return 1;if(p==jonah)return 2;if(p==env)return 3;if(p==env2)return 4;if(p==actor)return 5;return p?9:0;}
void*bodyFor(int id){if(id==1)return player;if(id==2)return jonah;if(id==3)return env;if(id==4)return env2;return nullptr;}
std::vector<long long>snapshot(){void*current=at<void*>(actor,0xBF0);
 std::vector<long long>v={at<int>(actor,0x31C),at<int>(actor,0x320),(long long)at<unsigned>(actor,0x288),(long long)at<unsigned>(actor,0x2A8),
  at<int>(actor,0x60),at<int>(actor,0x64),at<int>(actor,0x68),(long long)at<unsigned>(actor,0x218),(long long)at<unsigned>(actor,0x324),
  at<int>(actor,0x310),at<int>(actor,0x1F8),at<int>(actor,0x3A4),at<int>(actor,0xBF8),at<int>(actor,0x204),at<int>(actor,0x208),
  at<int>(actor,0xBE8),at<int>(actor,0xC20),at<int>(actor,0xC14),at<int>(actor,0xC10),
  at<int>(actor,0x33C),at<int>(actor,0x340),at<int>(actor,0x344),at<int>(actor,0x348),at<int>(actor,0x34C),at<int>(actor,0x350),
  at<unsigned short>(actor,0x12A),at<short>(actor,0x128),at<unsigned char>(actor,0x142),at<short>(actor,0x16),
  identity(current),(long long)at<unsigned>(actor,0xBF4),identity(at<void*>(actor,0xBEC)),(long long)at<unsigned>(jonah,0x218)};
 for(int i=0;i<5;i++){void*slot=at<void*>(actor,0x3B0+12*i);
  v.push_back(identity(slot));v.push_back(at<unsigned>(actor,0x3B4+12*i));v.push_back(at<int>(actor,0x3B8+12*i));}
 v.push_back(at<int>(actor,8));v.push_back(at<int>(actor,12));v.push_back(at<int>(actor,16));return v;}
void event(int kind,std::initializer_list<long long>args={}){std::vector<long long>v={kind};v.insert(v.end(),args);auto s=snapshot();v.insert(v.end(),s.begin(),s.end());events.push_back(std::move(v));}
void diagnostic(int condition,const char*message){if((condition&255)!=0)return;
 int id=!std::strcmp(message,"Unknown substate!")?1:!std::strcmp(message,"No target mode!")?10:
  !std::strcmp(message,"Just how in the name of Jeezus did zis happen?")?11:!std::strcmp(message,"Unknown object type in MonitorTail( ).")?12:99;
 event(25,{id});}
int rnd(int bound){int slot=rolls++;int result=slot<4?(int)input[rand0+slot]:0;event(1,{bound,result});return result;}
unsigned char speech(int bank,int slot,int*pos,int priority){event(8,{bank,slot,pos[0],pos[1],pos[2],priority});return (unsigned char)input[speechOk];}
void __attribute__((thiscall))attach(void*,int bank,int slot){event(9,{bank,slot});}
void sound(unsigned code,int*pos,int pitch){event(7,{code,pitch,pos[0],pos[1],pos[2]});}
void __attribute__((thiscall))run(void*p,int clip,int from,int){event(5,{clip,from,-1});at<unsigned short>(p,0x12A)=(unsigned short)clip;at<short>(p,0x128)=(short)from;at<unsigned char>(p,0x142)=0;}
void __attribute__((thiscall))cycle(void*p,int clip,int direction){event(6,{clip,(signed char)direction});
 if(at<unsigned short>(p,0x12A)!=(unsigned short)clip){at<unsigned short>(p,0x12A)=(unsigned short)clip;at<short>(p,0x128)=0;}at<unsigned char>(p,0x142)=0;}
void __attribute__((thiscall))appropriate(void*){event(13);}
void*allocate(unsigned n){if(!input[alloc]){event(2,{(long long)n});return nullptr;}return block;}
void*__attribute__((thiscall))yawLook(void*self,void*,int yaw,int mask,int rate,int tolerance){event(31,{yaw,mask,rate,tolerance});return self;}
void*__attribute__((thiscall))lookAt(void*self,void*,void*body,int*point,int mask,int rate,int tolerance){event(3,{identity(body),point?1:0,mask,rate,tolerance});return self;}
void*__attribute__((thiscall))monitor(void*self,void*,int start,int hook,int count,int mask){event(32,{start,hook,count,mask});return self;}
int lineOfSight(int*from,int*to,int*hit,int flags){event(27,{from[0],from[1],from[2],to[0],to[1],to[2],hit?1:0,flags});return (int)input[los];}
int tailCollide(void*body,int*from,int*to,short*outHit,int scale){event(41,{identity(body),from[0],from[1],from[2],to[0],to[1],to[2],scale});
 if(!input[collide])return 0;outHit[0]=(short)input[collideX];outHit[1]=(short)input[collideY];outHit[2]=(short)input[collideZ];
 reinterpret_cast<unsigned char*>(outHit)[6]=(unsigned char)input[collidePart];return 1;}
void lineStrike(void*body,int*line){event(43,{identity(body),line[0],line[1],line[2],line[3],line[4],line[5],input[lineItem]});
 *reinterpret_cast<void**>((unsigned char*)line+0x68)=bodyFor((int)input[lineItem]);}
unsigned long long makeHandle(void*p){event(30,{identity(p)});return p?((unsigned long long)0x9999<<32)|(unsigned)p:0;}
void*recover(void*handle){void*p=*reinterpret_cast<void**>(handle);event(11,{identity(p)});return p;}
void __attribute__((thiscall))determine(void*){event(26);}
void __attribute__((thiscall))knock(void*self,int*pos,int mode){event(45,{identity(self),pos[0],pos[1],pos[2],mode});}
void __attribute__((thiscall))hitBody(void*self,unsigned char*info){int part=info[0]==15?info[1]:0;
 event(47,{identity(self),info[0],part,at<int>(info,4),at<unsigned short>(info,8),at<int>(info,12),at<int>(info,16),at<int>(info,20)});}
void __attribute__((thiscall))destroyBody(void*self){event(48,{identity(self)});}
int reloc(const char*,int slot,void**arg,void*){event(46,{slot,identity(arg?*arg:nullptr)});return 0;}
void __attribute__((thiscall))shift3(void*,void*){}
void normalize(void*,void*){}
void numbers(const std::vector<long long>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 patch(0x4015B0,(void*)&diagnostic);patch(0x4E5DA0,(void*)&rnd);patch(0x479D30,(void*)&speech);patch(0x4603D0,(void*)&attach);
 patch(0x471EA0,(void*)&sound);patch(0x460C10,(void*)&run);patch(0x460D00,(void*)&cycle);patch(0x404B60,(void*)&appropriate);
 patch(0x455390,(void*)&allocate);patch(0x4012F0,(void*)&yawLook);patch(0x401180,(void*)&lookAt);patch(0x401C40,(void*)&monitor);
 patch(0x4E67A0,(void*)&lineOfSight);patch(0x4F7AE0,(void*)&tailCollide);patch(0x4529C0,(void*)&lineStrike);patch(0x458360,(void*)&makeHandle);
 patch(0x4583F0,(void*)&recover);patch(0x488140,(void*)&determine);patch(0x4C6E10,(void*)&knock);patch(0x47D470,(void*)&reloc);
 patch(0x4E7650,(void*)&shift3);patch(0x470430,(void*)&normalize);
 stripSeh(0x404000,0x404200);stripSeh(0x485400,0x486700);stripSeh(0x4E6100,0x4E7800);
 vt[3]=(void*)&hitBody;vt[5]=(void*)&destroyBody;
 while(std::cin>>input[0]){for(int i=1;i<FieldCount;i++)std::cin>>input[i];rolls=0;events.clear();
  std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(jonah,0,sizeof jonah);std::memset(env,0,sizeof env);std::memset(env2,0,sizeof env2);
  at<void*>(player,0)=vt;at<void*>(jonah,0)=vt;at<void*>(env,0)=vt;at<void*>(env2,0)=vt;
  at<int>(player,8)=(int)input[playerX];at<int>(player,12)=(int)input[playerY];at<int>(player,16)=(int)input[playerZ];
  at<unsigned short>(player,4)=(unsigned short)input[playerFlags];at<unsigned short>(player,56)=50;
  at<int>(jonah,8)=(int)input[jonahX];at<int>(jonah,12)=(int)input[jonahY];at<int>(jonah,16)=(int)input[jonahZ];
  at<unsigned short>(jonah,4)=(unsigned short)input[jonahFlags];at<unsigned short>(jonah,56)=316;at<short>(jonah,0xE2)=(short)input[jonahHealth];
  at<unsigned>(jonah,0x218)=(unsigned)input[jonahSignals];if(input[hiding])at<void*>(jonah,0x364)=env;
  at<int>(env,8)=(int)input[envX];at<int>(env,12)=(int)input[envY];at<int>(env,16)=(int)input[envZ];
  at<unsigned short>(env,4)=(unsigned short)input[envFlags];at<unsigned short>(env,56)=401;
  at<int>(env2,8)=(int)input[env2X];at<int>(env2,12)=(int)input[env2Y];at<int>(env2,16)=(int)input[env2Z];
  at<unsigned short>(env2,4)=(unsigned short)input[env2Flags];at<unsigned short>(env2,56)=401;
  if(input[envCount]>1)at<void*>(env,0x20)=env2;
  if(input[held])at<void*>(player,0xE48)=env;
  mem<void*>(0x6A9038)=player;mem<void*>(0x56E990)=input[hasJonah]?jonah:nullptr;mem<void*>(0x60DAAC)=input[envCount]?env:nullptr;
  mem<int>(0x5FCCF4)=(int)input[attackClock];
  for(int i=0;i<6;i++){mem<int>(0x6A73F8+12*i)=(int)input[trailX]+i*4096;mem<int>(0x6A73FC+12*i)=(int)input[trailY];mem<int>(0x6A7400+12*i)=(int)input[trailZ];
   at<int>(actor,0x4BC+12*(2+4*i))=(int)input[nodeX]+i*4096;at<int>(actor,0x4C0+12*(2+4*i))=(int)input[nodeY];at<int>(actor,0x4C4+12*(2+4*i))=(int)input[nodeZ];}
  at<int>(actor,0x31C)=(int)input[state];at<int>(actor,0x320)=(int)input[substate];at<unsigned>(actor,0x288)=(unsigned)input[completion];
  at<unsigned>(actor,0x2A8)=(unsigned)input[behavior];at<int>(actor,0x60)=(int)input[vx];at<int>(actor,0x64)=(int)input[vy];at<int>(actor,0x68)=(int)input[vz];
  at<short>(actor,0x16)=(short)input[angleY];at<unsigned short>(actor,0x12A)=(unsigned short)input[clip];at<short>(actor,0x128)=(short)input[frame];
  at<unsigned char>(actor,0x142)=(unsigned char)input[finished];at<unsigned>(actor,0x294)=(unsigned)input[movement];at<short>(actor,0x21E)=(short)input[clearance];
  at<int>(actor,0x1FC)=(int)input[push];at<int>(actor,0x80)=(int)input[elapsed];at<int>(actor,8)=(int)input[px];at<int>(actor,12)=(int)input[py];at<int>(actor,16)=(int)input[pz];
  at<unsigned>(actor,0x218)=(unsigned)input[signals];at<unsigned>(actor,0x324)=(unsigned)input[reaction];at<int>(actor,0x310)=(int)input[field310];
  at<int>(actor,0x1F8)=(int)input[slide];at<int>(actor,0x3A4)=(int)input[attackIndex];at<int>(actor,0xBF8)=(int)input[kind];
  at<int>(actor,0x204)=(int)input[distance];at<int>(actor,0x208)=(int)input[distClock];at<int>(actor,0xC20)=(int)input[quipSuppression];
  at<int>(actor,0xC10)=(int)input[playerUpdates];at<int>(actor,0xBE8)=(int)input[quip];at<int>(actor,0xC14)=(int)input[envSuppression];
  at<void*>(actor,0xBEC)=input[cachedJonah]?jonah:nullptr;at<void*>(actor,0xBF0)=bodyFor((int)input[targetId]);at<unsigned>(actor,0xBF4)=(unsigned)input[targetValidation];
  at<int>(actor,0x33C)=(int)input[obsX];at<int>(actor,0x340)=(int)input[obsY];at<int>(actor,0x344)=(int)input[obsZ];
  at<int>(actor,0x348)=(int)input[wayX];at<int>(actor,0x34C)=(int)input[wayY];at<int>(actor,0x350)=(int)input[wayZ];
  for(int i=0;i<5;i++){int id=(int)input[s0+2*i];at<void*>(actor,0x3B0+12*i)=bodyFor(id);at<unsigned>(actor,0x3B4+12*i)=id?0x1111u:0;at<int>(actor,0x3B8+12*i)=(int)input[s0s+2*i];}
  void*target=bodyFor((int)input[targetId]);if(!target)target=player;
  reinterpret_cast<void(__attribute__((thiscall))*)(void*,void*)>(0x485D90)(actor,target);
  std::cout<<"{\"snapshot\":";numbers(snapshot());std::cout<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}std::cout<<"]}\n";
 }
}
'''

SNAP = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'signals', 'reaction', 'field310', 'slide', 'attackIndex', 'kind',
        'distance', 'distClock', 'quip', 'quipSuppression', 'envSuppression', 'playerUpdates',
        'obsX', 'obsY', 'obsZ', 'wayX', 'wayY', 'wayZ', 'clip', 'frame', 'finished', 'angleY',
        'target', 'targetValidation', 'jonah', 'jonahSignals',
        's0', 's0v', 's0s', 's1', 's1v', 's1s', 's2', 's2v', 's2s', 's3', 's3v', 's3s', 's4', 's4v', 's4s',
        'px', 'py', 'pz']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = []
    scale = 1 << 12

    def add(**changes):
        values = dict.fromkeys(FIELDS, 0)
        values.update(state=5, behavior=0xFFFFFFFF, vx=5, vy=6, vz=7, push=64, clearance=100, playerFlags=2, jonahFlags=2,
                      envFlags=2, env2Flags=2, speechOk=1, alloc=1, los=1, targetValidation=0x1234, attackClock=10, elapsed=3,
                      playerX=400 * scale, targetId=1, kind=2, envX=1000 * scale, env2X=-1000 * scale,
                      trailX=1000, trailY=2000, trailZ=3000, nodeX=-1000, nodeY=-2000, nodeZ=-3000,
                      collideX=8, collideY=-4, collideZ=12, collidePart=6)
        values.update(changes)
        cases.append(dict(input=values))

    for substate in (-1, 9, 13, 14, 16, 100, 2147483647, -2147483648):
        add(substate=substate, signals=7, reaction=9, field310=4, slide=8)
    add(substate=0, kind=0, targetId=3, playerX=400 * scale, px=0)
    add(substate=0, kind=2, playerX=10 * scale, targetId=1)
    add(substate=0, kind=2, playerX=10 * scale, targetId=1, distance=400, distClock=10)
    add(substate=0, kind=3, targetId=3, envX=50 * scale, px=0, py=8, pz=0)
    add(substate=0, kind=3, targetId=3, envX=400 * scale, pz=0, signals=0x20, hasJonah=1, cachedJonah=0, rand0=1, rand1=0, quip=13)
    add(substate=0, kind=3, targetId=3, envX=400 * scale, signals=0x20, hasJonah=1, rand0=0, speechOk=1)
    add(substate=0, kind=3, targetId=3, envX=400 * scale, signals=0x20, cachedJonah=1, rand0=1, rand1=2, quip=15, speechOk=0)
    add(substate=0, kind=3, targetId=3, envX=400 * scale, signals=0x22, cachedJonah=1, rand0=1, rand1=1)
    add(substate=0, kind=1, targetId=2, jonahX=400 * scale, hasJonah=1, px=0)
    add(substate=0, kind=2, playerX=-400 * scale, targetId=1, px=0)
    add(substate=0, kind=2, playerX=0, playerZ=400 * scale, targetId=1, px=0)
    add(substate=0, kind=3, targetId=3, envX=0, envZ=400 * scale, px=0, alloc=0, los=0)
    add(substate=0, kind=3, targetId=3, envCount=1, envX=20 * scale, envZ=400 * scale, px=0, los=1, signals=0)
    add(substate=0, kind=3, targetId=3, envCount=2, envX=20 * scale, env2X=30 * scale, envZ=400 * scale, px=0, los=0)
    add(substate=0, kind=1, targetId=2, jonahX=0, jonahZ=400 * scale, hasJonah=1, px=0, signals=0)
    add(substate=1, attackIndex=0, signals=2)
    add(substate=1, attackIndex=0, signals=0, rand0=0)
    add(substate=1, attackIndex=2, signals=1, rand0=2)
    add(substate=2, attackIndex=0, frame=20, finished=0, s0=1, s0s=0, s1s=666, los=1, collide=1, cachedJonah=1)
    add(substate=2, attackIndex=0, frame=20, finished=1, s0=1, s0s=0, s1s=666, los=1, collide=0)
    add(substate=2, attackIndex=0, frame=20, finished=0, s0=2, s0s=0, s1s=666, los=1, collide=1, jonahFlags=2, cachedJonah=1, hasJonah=1)
    add(substate=2, attackIndex=0, frame=10, finished=1, s0=1, s0s=0, s1s=666)
    add(substate=2, attackIndex=0, frame=20, finished=0, s0s=666)
    add(substate=2, attackIndex=1, frame=28, finished=0, s0=3, s0s=0, s1s=666, envFlags=0, los=1, lineItem=3, envX=0, envZ=0)
    add(substate=2, attackIndex=1, frame=17, finished=0, s0=3, s0s=0, s1s=666, envFlags=0, lineItem=1, envX=0)
    add(substate=2, attackIndex=1, frame=17, finished=0, s0=4, s0s=0, s1s=666, env2Flags=0, lineItem=0)
    add(substate=2, attackIndex=2, clip=27, finished=0)
    add(substate=2, attackIndex=2, clip=27, finished=1, s0=1, s0s=0, s1s=666)
    add(substate=2, attackIndex=2, clip=29, frame=4, finished=1, s0=1, s0s=0, s1s=666)
    add(substate=2, attackIndex=2, clip=29, frame=5, finished=0, s0=1, s0s=0, s1s=666, los=1, nodeX=400 * scale, nodeY=0, nodeZ=0, playerX=400 * scale)
    add(substate=2, attackIndex=2, clip=29, frame=5, finished=0, s0=2, s0s=0, s1s=666, los=1, jonahHealth=0, jonahFlags=2, cachedJonah=1,
        nodeX=0, nodeY=0, nodeZ=0, jonahX=0, jonahY=0, jonahZ=0, px=0, py=0, pz=0)
    add(substate=2, attackIndex=2, clip=29, frame=5, finished=0, kind=3, s0=3, s0s=0, s1s=666, los=1, envFlags=0, held=0,
        nodeX=0, envX=0, envY=100, envZ=0, clearance=80)
    add(substate=2, attackIndex=2, clip=29, frame=5, finished=0, kind=3, s0=3, s0s=0, s1s=666, los=1, envFlags=0, held=1,
        nodeX=0, envX=0, envY=0, envZ=0)
    add(substate=2, attackIndex=2, clip=29, frame=5, finished=0, kind=3, s0=3, s0s=0, s1s=666, los=1, envFlags=0, hiding=1, cachedJonah=1,
        nodeX=0, envX=0, targetId=3, targetValidation=0x1234)
    add(substate=3, finished=0)
    add(substate=3, finished=1, kind=2)
    for completion in (0, 2, 3):
        add(substate=4, completion=completion, attackIndex=0 if completion != 3 else 2, rand0=1)
    add(substate=5, finished=0, clip=12, frame=3)
    add(substate=5, finished=1)
    add(substate=6, clip=4, movement=0, slide=90, elapsed=3, finished=0)
    add(substate=6, clip=9, movement=9 << 16, slide=4, elapsed=9, finished=1)
    add(substate=7, clip=27, finished=1, slide=10, elapsed=3, frame=6)
    add(substate=7, clip=27, finished=1, slide=2, elapsed=3, frame=6)
    add(substate=7, clip=4, finished=1, slide=1, elapsed=1)
    add(substate=8, finished=0, attackIndex=1, clip=6)
    add(substate=8, finished=1, attackIndex=2, clip=29)
    add(substate=10, alloc=1)
    add(substate=10, alloc=0)
    add(substate=11, completion=0, attackIndex=0)
    add(substate=11, completion=2, distance=300, distClock=10, playerX=10 * scale)
    add(substate=11, completion=2, distance=100, distClock=0, playerX=10 * scale, alloc=0)
    add(substate=11, completion=2, playerX=400 * scale, distClock=0)
    add(substate=12, completion=0, finished=0, reaction=0)
    add(substate=12, completion=0x20, finished=1, s0s=666, cachedJonah=1, playerUpdates=9, push=70)
    add(substate=12, completion=0, finished=1)
    add(substate=15, finished=0, playerX=11 * scale, playerY=22 * scale, playerZ=-33 * scale, px=4 * scale)
    add(substate=15, finished=1, playerX=11 * scale, playerY=22 * scale, playerZ=-33 * scale, px=4 * scale, py=5 * scale, pz=6 * scale)
    rows = [[case['input'][name] for name in FIELDS] for case in cases]
    with tempfile.TemporaryDirectory(prefix='openspidey-scorpion-environment-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(HARNESS.replace('GENERATED_FIELDS', ', '.join(FIELDS)))
        compiled = subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                                    '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], capture_output=True, text=True)
        if compiled.returncode != 0:
            raise SystemExit(compiled.stderr[-4000:])
        payload = ('\n'.join(' '.join(map(str, row)) for row in rows) + '\n').encode()
        ran = subprocess.run([str(binary), str(args.original_exe.resolve())], input=payload, capture_output=True)
        if ran.returncode != 0:
            raise SystemExit(ran.stderr.decode(errors='replace')[-4000:] or f'harness exit {ran.returncode}')
        lines = ran.stdout.decode().splitlines()
    if len(lines) != len(cases):
        raise SystemExit(f'Harness returned {len(lines)} rows for {len(cases)} cases.')
    for case, line in zip(cases, lines, strict=True):
        case['expected'] = json.loads(line)
    check(cases)
    (root / 'modern/OpenSpidey.Tests/Fixtures/scorpion-attack-environmental-object.json').write_text(
        json.dumps(cases, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} whole PC AttackEnvironmentalObject calls.')


def check(cases):
    def find(**wanted):
        matches = [case for case in cases if all(case['input'][key] == value for key, value in wanted.items())]
        if len(matches) != 1:
            raise SystemExit(f'expected one case for {wanted}, found {len(matches)}')
        return matches[0]

    def require(condition, message):
        if not condition:
            raise SystemExit(message)

    def value(case, name):
        return case['expected']['snapshot'][SNAP.index(name)]

    def kinds(case):
        return [event[0] for event in case['expected']['events']]

    unknown = find(substate=-1, signals=7)
    require(kinds(unknown) == [25] and unknown['expected']['events'][0][1] == 1 and value(unknown, 'substate') == -1
            and value(unknown, 'signals') == 7, 'An unknown substate only reports the diagnostic.')
    near = find(substate=0, kind=2, playerX=10 * 4096, distance=0)
    require(value(near, 'substate') == 10 and value(near, 'behavior') == 0xB7FFFFFB and value(near, 'vx') == 0,
            'A nearby player leaves the opening swing for the melee substate.')
    close = find(substate=0, kind=3, envX=50 * 4096)
    require(value(close, 'state') == 20 and value(close, 'substate') == 0 and value(close, 'obsX') == 50 * 4096,
            'A close environmental target hands off to obstacle avoidance.')
    swing = find(substate=0, kind=2, playerX=-400 * 4096)
    require(5 in kinds(swing) and 31 in kinds(swing) and value(swing, 'attackIndex') == 1,
            'A target on -X selects the second swing row and looks toward it.')


if __name__ == '__main__':
    main()
