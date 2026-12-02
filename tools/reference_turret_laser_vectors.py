"""Capture CTurretLaser construction (0x4E3BD0) and SetPos (0x4E3DF0) from SpideyPC.exe.

The SHitInfo part byte is uninitialised stack in the original and is not recorded.

M3dZone_LineToItem, M3dColij_LineToSphere, Rnd, the struck body's Hit and new CSmokeGenerator are recorded boundaries.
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
std::vector<std::vector<long long>>events;unsigned seed;int worldHit,sphereHit,normalY;Vec worldPos,spherePos;
alignas(4)unsigned char player[0x400];
void event(std::initializer_list<long long>v){events.emplace_back(v);}
int rnd(int bound){seed=seed*1103515245u+12345u;int r=int((seed>>16)&0x7FFF)%bound;event({4,bound,r});return r;}
void* __attribute__((thiscall)) bitCtor(void*p){return p;}
void* __attribute__((thiscall)) specialCtor(void*p){return p;}
void*alloc(unsigned n){return std::calloc(1,n);}
void*memNew(unsigned n,int,int,int,int){return std::calloc(1,n);}
void lineToItem(void*info,int flags){unsigned char*l=(unsigned char*)info;event({1,at<int>(l,0),at<int>(l,4),at<int>(l,8),at<int>(l,12),at<int>(l,16),at<int>(l,20),flags,worldHit});
 at<void*>(l,0x68)=worldHit?(void*)player:nullptr;if(worldHit){at<Vec>(l,0x6C)=worldPos;at<short>(l,0x7A)=normalY;}}
void*sphere(Vec*a,Vec*b,Vec*out,void*list,void*exclude,int scale){event({2,a->x,a->y,a->z,b->x,b->y,b->z,list==player?1:0,exclude?1:0,scale,sphereHit});
 if(sphereHit){*out=spherePos;return player;}return nullptr;}
void __attribute__((thiscall)) playerHit(void*,unsigned char*info){event({3,info[0],*(int*)(info+4),*(short*)(info+8),*(int*)(info+12),*(int*)(info+16),*(int*)(info+20)});}
void*playerTable[8]={0,0,0,(void*)&playerHit,0,0,0,0};
void* __attribute__((thiscall)) smoke(void*p,Vec*pos,int a3,int a4,char a5,char a6,char a7,int a8,int a9,int a10,int a11){
 event({5,pos->x,pos->y,pos->z,a3,a4,(unsigned char)a5,(unsigned char)a6,(unsigned char)a7,a8,a9,a10,a11});return p;}
void diagnostic(int condition,const char*){assert(condition&0xFF);}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 stripSeh(0x4E3BD0,0x4E41F0);stripSeh(0x4F16C0,0x4F1830);
 for(int i=0;i<4096;i++){mem<short>(0x610C48+i*4)=short(__builtin_sin(i*0.001536096911877394)*4096.0);mem<short>(0x610C4A+i*4)=short(__builtin_cos(i*0.001536096911877394)*4096.0);}
 patch(0x4E5DA0,(void*)&rnd);patch(0x408B10,(void*)&bitCtor);patch(0x408A10,(void*)&specialCtor);patch(0x4088A0,(void*)&alloc);patch(0x4581A0,(void*)&memNew);
 patch(0x4549A0,(void*)&lineToItem);patch(0x452C30,(void*)&sphere);patch(0x412A30,(void*)&smoke);patch(0x4015B0,(void*)&diagnostic);
 *(void**)player=playerTable;mem<void*>(0x6A9038)=player;
 int calls;while(std::cin>>calls>>seed){events.clear();
  alignas(4)unsigned char laser[100]={};reinterpret_cast<void*(__attribute__((thiscall))*)(void*)>(0x4E3BD0)(laser);
  std::cout<<'[';
  for(int c=0;c<calls;c++){Vec start;short angles[3];unsigned timer;std::cin>>start.x>>start.y>>start.z>>angles[0]>>angles[1]>>angles[2]>>worldHit>>worldPos.x>>worldPos.y>>worldPos.z>>normalY
   >>sphereHit>>spherePos.x>>spherePos.y>>spherePos.z>>timer;mem<unsigned>(0x6B4CA8)=timer;at<unsigned char>(laser,0x44)=0;
   if(c)events.clear();
   int result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,Vec*,short*)>(0x4E3DF0)(laser,&start,angles);
   unsigned char*outer=at<unsigned char*>(laser,0x3C),*inner=at<unsigned char*>(laser,0x40);int count=at<int>(outer,64);
   std::cout<<(c?",":"")<<"{\"r\":"<<result<<",\"u\":"<<int(at<unsigned char>(laser,0x44))<<",\"last\":"<<at<unsigned>(laser,0x50)<<",\"smooth\":"<<int(at<unsigned char>(laser,0x54))
    <<",\"prev\":["<<at<int>(laser,0x58)<<','<<at<int>(laser,0x5C)<<','<<at<int>(laser,0x60)<<"],\"damage\":"<<at<short>(laser,0x4C)<<",\"count\":"<<count<<",\"outer\":[";
   for(int i=0;i<count;i++){unsigned char*p=at<unsigned char*>(outer,68)+36*i;std::cout<<(i?",":"")<<at<int>(p,0)<<','<<at<int>(p,4)<<','<<at<int>(p,8)<<','<<at<unsigned>(p,12)<<','<<at<short>(p,16);}
   std::cout<<"],\"inner\":[";
   for(int i=0;i<count;i++){unsigned char*p=at<unsigned char*>(inner,68)+36*i;std::cout<<(i?",":"")<<at<int>(p,0)<<','<<at<int>(p,4)<<','<<at<int>(p,8)<<','<<at<unsigned>(p,12)<<','<<at<short>(p,16);}
   std::cout<<"],\"e\":[";
   for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t k=0;k<events[i].size();k++)std::cout<<(k?",":"")<<events[i][k];std::cout<<']';}
   std::cout<<"]}";}
  std::cout<<"]\n";}
 return 0;}
'''

FIELDS = ['x', 'y', 'z', 'ax', 'ay', 'az', 'world', 'wx', 'wy', 'wz', 'normalY', 'sphere', 'sx', 'sy', 'sz', 'timer']


def cases():
    rng = random.Random(0x4E3DF0)
    for index in range(60):
        seed = rng.randint(1, 1 << 30)
        calls = []
        timer = rng.randint(0, 1000)
        for call in range(4):
            x, y, z = (rng.randint(-500, 500) * 4096 for _ in range(3))
            ax, ay = rng.randint(-600, 600) & 0xFFF, rng.randint(0, 4095)
            world = rng.random() < 0.6
            sphere = rng.random() < 0.35
            timer += rng.choice([2, 60, 121, 200])
            calls.append(dict(x=x, y=y, z=z, ax=ax, ay=ay, az=rng.randint(0, 30), world=int(world),
                              wx=x + rng.randint(-3000, 3000) * 4096, wy=y + rng.randint(-3000, 3000) * 4096, wz=z + rng.randint(-3000, 3000) * 4096,
                              normalY=rng.choice([-4096, -100, 0, 300, 4096]), sphere=int(sphere),
                              sx=x + rng.randint(-2000, 2000) * 4096, sy=y + rng.randint(-200, 200) * 4096, sz=z + rng.randint(-2000, 2000) * 4096,
                              timer=timer & 0xFFFFFFFF))
        yield seed, calls


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    data = list(cases())
    lines = []
    for seed, calls in data:
        lines.append(f'{len(calls)} {seed}')
        lines.extend(' '.join(str(call[k]) for k in FIELDS) for call in calls)
    with tempfile.TemporaryDirectory(prefix='openspidey-turret-laser-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=('\n'.join(lines) + '\n').encode())
    outputs = result.decode().splitlines()
    assert len(outputs) == len(data)
    fixtures = [dict(seed=seed, calls=[[call[k] for k in FIELDS] for call in calls], expected=json.loads(line))
                for (seed, calls), line in zip(data, outputs)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/turret-laser.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} CTurretLaser cases.')


if __name__ == '__main__':
    main()
