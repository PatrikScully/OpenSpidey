"""Capture CTurret::Hit (0x4E4C70) with its CTurretChunk/CTurretBase construction, CTurretChunk::AI (0x4E43A0),
CTurretBase::AI (0x4E4650) with CTurretSteam::Move (0x4E4520), and CSmokeGenerator::Move (0x412AF0) with
CMotionBlur::Move (0x40FC70) from SpideyPC.exe.

The real CBody/CFlatBit/CMotionBlur constructors run; model lookup, list attach, hooks, sounds, CBaddy::Die,
CWibbling3DExplosion construction, M3dZone_LineToItem and Rnd are recorded boundaries. gAnimTable[1] is a fake
six-frame animation.
"""
import argparse
import json
import random
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
struct Vec{int x,y,z;};
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
template<class T>T&mem(unsigned n){return *reinterpret_cast<T*>(n);}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void stripSeh(unsigned from,unsigned to){for(unsigned char*c=(unsigned char*)from;c<(unsigned char*)to;c++){
 if(c[0]==0x64&&c[1]==0xA1&&!*(unsigned*)(c+2)){c[0]=0x31;c[1]=0xC0;std::memset(c+2,0x90,4);}
 else if(c[0]==0x64&&c[1]==0x89&&(c[2]==0x25||c[2]==0x0D||c[2]==0x15)&&!*(unsigned*)(c+3))std::memset(c,0x90,7);}}
std::vector<std::vector<long long>>events;std::vector<void*>allocations;unsigned seed;int frameIndex,hitFrame;
alignas(4)unsigned char turret[0x400];
void event(std::initializer_list<long long>v){events.emplace_back(v);}
int rnd(int bound){seed=seed*1103515245u+12345u;int r=bound?int((seed>>16)&0x7FFF)%bound:0;event({4,bound,r});return r;}
void*alloc(unsigned n){void*p=std::calloc(1,n);allocations.push_back(p);event({8,n});return p;}
void* __attribute__((thiscall)) explosion(void*p,Vec*pos,const char*name,int a3,int a4,int a5,int a6,int a7,int a8,int a9,int a10,int a11){
 event({20,pos->x,pos->y,pos->z,std::strcmp(name,"expgrnd")==0?1:0,a3,a4,a5,a6,a7,a8,a9,a10,a11});return p;}
void hook(Vec*out,void*self,int index){Vec p=at<Vec>(self,8);*out={p.x+index*28672,p.y-index*12288,p.z+index*20480};event({5,index});}
void __attribute__((thiscall)) initItem(void*,const char*name){event({21,std::strcmp(name,"turret")==0?1:0});}
void __attribute__((thiscall)) attach(void*,void*list){event({22,list==(void*)0x56E990?1:0});}
int sfx(unsigned id,Vec*p,int pitch){event({11,id&0xFFFF,p->x,p->y,p->z,pitch});return 1;}
int __attribute__((thiscall)) die(void*,int a){event({23,a});return 0;}
bool bodyDead;void __attribute__((thiscall)) bodyDie(void*){event({24});bodyDead=true;}
void __attribute__((thiscall)) bitDie(void*p){event({25});at<unsigned char>(p,0x37)=1;}
void lineToItem(void*info,int flags){unsigned char*l=(unsigned char*)info;int hit=frameIndex==hitFrame;
 event({1,at<int>(l,0),at<int>(l,4),at<int>(l,8),at<int>(l,12),at<int>(l,16),at<int>(l,20),flags,hit});at<void*>(l,0x68)=hit?(void*)turret:nullptr;}
void diagnostic(int,const char*){}
int animation[1+2*6];
void body(std::vector<long long>&v,void*b){for(unsigned o:{8u,12u,16u,0x60u,0x64u,0x68u,0x6Cu,0x70u,0x74u,0xF8u})v.push_back(at<int>(b,o));
 for(unsigned o:{0x14u,0x16u,0x18u,0x88u,0x8Au,0x8Cu,0x1Au,0x28u,0x2Au,0x2Cu,0x38u,0xDCu})v.push_back(at<short>(b,o));
 v.push_back(at<unsigned short>(b,4));for(unsigned o:{0x78u,0x79u,0x7Au})v.push_back(at<unsigned char>(b,o));}
void flat(std::vector<long long>&v,void*b){for(unsigned o:{0x10u,0x14u,0x18u,0x1Cu,0x20u,0x24u})v.push_back(at<int>(b,o));v.push_back(at<unsigned>(b,0x40));
 for(unsigned o:{0x54u,0x56u,0x58u,0x0Cu,0x38u,0x3Cu,0x3Eu})v.push_back(at<short>(b,o));for(unsigned o:{0x51u,0x52u,0x53u})v.push_back(at<signed char>(b,o));
 v.push_back(at<unsigned>(b,0x60));v.push_back(at<int*>(b,0x4C)-animation);}
void out(std::vector<long long>v){std::cout<<"{\"s\":[";for(size_t i=0;i<v.size();i++)std::cout<<(i?",":"")<<v[i];std::cout<<"],\"e\":[";
 for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t k=0;k<events[i].size();k++)std::cout<<(k?",":"")<<events[i][k];std::cout<<']';}
 std::cout<<"]}";events.clear();}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 stripSeh(0x4E41F0,0x4E5200);stripSeh(0x412A30,0x412C00);stripSeh(0x40FA80,0x40FC70);
 for(int i=0;i<4096;i++){mem<short>(0x610C48+i*4)=short(__builtin_sin(i*0.001536096911877394)*4096.0);mem<short>(0x610C4A+i*4)=short(__builtin_cos(i*0.001536096911877394)*4096.0);}
 animation[0]=6;mem<int*>(0x56EA64+4)=animation+1;
 patch(0x4E5DA0,(void*)&rnd);patch(0x455390,(void*)&alloc);patch(0x4088A0,(void*)&alloc);patch(0x43CEA0,(void*)&explosion);
 patch(0x453D60,(void*)&hook);patch(0x460020,(void*)&initItem);patch(0x460260,(void*)&attach);patch(0x471EA0,(void*)&sfx);
 patch(0x404320,(void*)&die);patch(0x4606F0,(void*)&bodyDie);patch(0x408930,(void*)&bitDie);patch(0x4549A0,(void*)&lineToItem);
 patch(0x4015B0,(void*)&diagnostic);
 char mode;while(std::cin>>mode){events.clear();allocations.clear();std::cin>>seed;std::cout<<'[';
  if(mode=='H'){int health,flags,damage,x,y,z,ax,ay,az;std::cin>>health>>flags>>damage>>x>>y>>z>>ax>>ay>>az;std::memset(turret,0,sizeof turret);
   at<short>(turret,0xE2)=health;at<Vec>(turret,8)={x,y,z};at<short>(turret,0x14)=ax;at<short>(turret,0x16)=ay;at<short>(turret,0x18)=az;
   alignas(4)unsigned char info[0x20]={};info[0]=flags;at<short>(info,8)=damage;
   int r=reinterpret_cast<int(__attribute__((thiscall))*)(void*,void*)>(0x4E4C70)(turret,info);
   std::vector<long long>v={r,at<short>(turret,0xE2),(long long)allocations.size()};
   std::vector<void*>bodies;for(void*p:allocations)if(*(void**)p==(void*)0x53C618||*(void**)p==(void*)0x53C634)bodies.push_back(p);
   for(void*b:bodies){v.push_back(*(void**)b==(void*)0x53C618?1:2);body(v,b);}
   out(v);}
  else if(mode=='C'){int frames,x,y,z,vx,vz;std::cin>>frames>>x>>y>>z>>vx>>vz>>hitFrame;Vec p{x,y,z},a{0,0,0},vel{vx,-1,vz};bodyDead=false;
   void*chunk=std::calloc(1,252);reinterpret_cast<void*(__attribute__((thiscall))*)(void*,Vec*,void*,Vec*)>(0x4E41F0)(chunk,&p,&a,&vel);
   std::vector<long long>v;body(v,chunk);out(v);
   for(int f=0;f<frames;f++){int elapsed;std::cin>>elapsed;frameIndex=f;at<int>(chunk,0x80)=elapsed;
    if(!bodyDead)reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x4E43A0)(chunk);std::vector<long long>w;body(w,chunk);std::cout<<',';out(w);}}
  else if(mode=='B'){int frames,x,y,z;std::cin>>frames>>x>>y>>z;void*base=std::calloc(1,252);at<Vec>(base,8)={x,y,z};
   std::vector<void*>steam;bool first=true;
   for(int f=0;f<frames;f++){int elapsed;std::cin>>elapsed;at<int>(base,0x80)=elapsed;size_t before=allocations.size();
    for(void*s:steam)if(!at<unsigned char>(s,0x37)){reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x4E4520)(s);std::vector<long long>w;flat(w,s);
     std::cout<<(first?"":",");first=false;out(w);}
    reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x4E4650)(base);std::vector<long long>v={at<int>(base,0xF8)};
    for(size_t i=before;i<allocations.size();i++){steam.push_back(allocations[i]);v.push_back(1);flat(v,allocations[i]);}
    std::cout<<(first?"":",");first=false;out(v);}}
  else if(mode=='G'){int frames,x,y,z;std::cin>>frames>>x>>y>>z;Vec p{x,y,z};void*gen=std::calloc(1,0x60);
   reinterpret_cast<void*(__attribute__((thiscall))*)(void*,Vec*,int,int,char,char,char,int,int,int,int)>(0x412A30)(gen,&p,1,2,(char)128,0,0,5,20,1000,700);
   at<short>(gen,0x38)=0;std::vector<void*>puffs;bool first=true;
   for(int f=0;f<frames;f++){size_t before=allocations.size();
    for(void*s:puffs)if(!at<unsigned char>(s,0x37)){reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x40FC70)(s);std::vector<long long>w;flat(w,s);
     w.push_back(at<unsigned char>(s,0x37));std::cout<<(first?"":",");first=false;out(w);}
    if(!at<unsigned char>(gen,0x37))reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x412AF0)(gen);std::vector<long long>v={at<short>(gen,0x0C)};
    for(size_t i=before;i<allocations.size();i++){puffs.push_back(allocations[i]);v.push_back(1);flat(v,allocations[i]);}
    std::cout<<(first?"":",");first=false;out(v);}}
  std::cout<<"]\n";}
 return 0;}
'''


def lines():
    rng = random.Random(0x4E4C70)
    for _ in range(30):
        yield 'H', [rng.randint(1, 1 << 30), rng.choice([10, 5, 1, 0, -3]), rng.choice([4, 0, 6, 0x24]), rng.choice([1, 5, 10, 30]),
                    *(rng.randint(-400, 400) * 4096 for _ in range(3)), rng.randint(0, 4095), rng.randint(0, 4095), rng.randint(0, 4095)]
    for _ in range(12):
        frames = 70
        yield 'C', [rng.randint(1, 1 << 30), frames, *(rng.randint(-400, 400) * 4096 for _ in range(3)),
                    rng.randint(-3, 3), rng.randint(-3, 3), rng.choice([-1, 0, 5, 20, 45])] + \
            [rng.choice([1, 2, 2, 3, 4]) for _ in range(frames)]
    for _ in range(4):
        frames = 200
        yield 'B', [rng.randint(1, 1 << 30), frames, *(rng.randint(-400, 400) * 4096 for _ in range(3))] + \
            [rng.choice([1, 2, 2, 3]) for _ in range(frames)]
    for _ in range(6):
        yield 'G', [rng.randint(1, 1 << 30), 20, *(rng.randint(-400, 400) * 4096 for _ in range(3))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = list(lines())
    text = '\n'.join(mode + ' ' + ' '.join(str(v) for v in values) for mode, values in cases) + '\n'
    with tempfile.TemporaryDirectory(prefix='openspidey-turret-debris-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=text.encode())
    outputs = result.decode().splitlines()
    assert len(outputs) == len(cases)
    fixtures = [dict(mode=mode, input=values, expected=json.loads(line)) for (mode, values), line in zip(cases, outputs)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/turret-debris.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} turret debris cases.')


if __name__ == '__main__':
    main()
