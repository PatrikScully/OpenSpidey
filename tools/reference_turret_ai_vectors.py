"""Capture multi-frame CTurret::AI (0x4E49F0) with ProcessPattern, CalculateBurstCharacteristics and PointAtTarget.

Rnd, world/ground queries, hooks, pose, sound, the CTurretLaser object and SetPos are transport boundaries whose
calls are recorded. Utils_CalcAim, Utils_TurnTowards, Utils_CalcPerps, VectorNormal and the CVector/CSVector
operators run as original code.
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
alignas(4)unsigned char actor[0x400],player[0x600];short joints[12];
std::vector<std::vector<long long>>events;unsigned seed;int frameGround,sounds;
void event(std::initializer_list<long long>v){events.emplace_back(v);}
int __attribute__((thiscall)) cleanup(void*self,int a,int b){event({1,a,b});at<void*>(self,0x290)=nullptr;return 0;}
void __attribute__((thiscall)) runAnim(void*,int a,int b,int c){event({2,a,b,c});}
int ground(Vec*p,int a,int b,void*support){event({3,p->x,p->y,p->z,a,b,support?1:0});return frameGround;}
int rnd(int bound){seed=seed*1103515245u+12345u;int r=int((seed>>16)&0x7FFF)%bound;event({4,bound,r});return r;}
void hook(Vec*out,void*self,int index){short*j=at<short*>(self,0x188);int jx=j?j[6]:0,jy=j?j[7]:0;Vec p=at<Vec>(self,8);
 *out={p.x+index*28672+jx*16,p.y-index*12288+jy*8,p.z+index*20480+jx};event({5,index});}
void build(void*){event({6});}
char __attribute__((thiscall)) applyPose(void*self,void*pose){bool created=!at<void*>(self,0x188);if(created)at<void*>(self,0x188)=joints;
 assert(pose==(void*)0x559870);event({7,created?1:0});return 0;}
void*alloc(unsigned n){event({8,n});return std::calloc(1,n);}
void __attribute__((thiscall)) laserDelete(void*p,int a){event({10,a});std::free(p);}
void*laserTable[1]={(void*)&laserDelete};
void* __attribute__((thiscall)) laserCtor(void*p){event({9});*(void**)p=laserTable;return p;}
unsigned long long makeHandle(void*p){return (0x77ull<<32)|(unsigned)p;}
void*recover(void*handle){return *(void**)handle;}
int sfx(unsigned id,Vec*p,int pitch){event({11,id&0xFFFF,p->x,p->y,p->z,pitch});return 0x5000+(++sounds);}
void sfxStop(int h){event({12,h});}
int __attribute__((thiscall)) setPos(void*,Vec*start,short*angles){event({13,start->x,start->y,start->z,angles[0],angles[1],angles[2]});return 0;}
void diagnostic(int condition,const char*){assert(condition&0xFF);}
void vec(std::vector<long long>&v,unsigned o){for(int i=0;i<3;i++)v.push_back(at<int>(actor,o+i*4));}
void ang(std::vector<long long>&v,unsigned o){for(int i=0;i<3;i++)v.push_back(at<short>(actor,o+i*2));}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 stripSeh(0x4E49F0,0x4E4C70);
 for(int i=0;i<4096;i++){mem<short>(0x610C48+i*4)=short(__builtin_sin(i*0.001536096911877394)*4096.0);mem<short>(0x610C4A+i*4)=short(__builtin_cos(i*0.001536096911877394)*4096.0);}
 patch(0x403A90,(void*)&cleanup);patch(0x460C10,(void*)&runAnim);patch(0x4E6840,(void*)&ground);patch(0x4E5DA0,(void*)&rnd);
 patch(0x453D60,(void*)&hook);patch(0x475F50,(void*)&build);patch(0x460E80,(void*)&applyPose);patch(0x4088A0,(void*)&alloc);
 patch(0x4E3BD0,(void*)&laserCtor);patch(0x458360,(void*)&makeHandle);patch(0x4583F0,(void*)&recover);patch(0x471EA0,(void*)&sfx);
 patch(0x4723D0,(void*)&sfxStop);patch(0x4E3DF0,(void*)&setPos);patch(0x4015B0,(void*)&diagnostic);
 int frames;while(std::cin>>frames){int x,y,z,yaw,damp,item;std::cin>>seed>>x>>y>>z>>yaw>>damp>>item;
  std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(joints,0,sizeof joints);sounds=0;
  at<Vec>(actor,8)={x,y,z};at<short>(actor,0x16)=yaw;at<unsigned char>(actor,0x94)=damp;at<unsigned char>(actor,0x95)=damp+1;at<unsigned char>(actor,0x96)=damp;
  at<unsigned short>(actor,4)=item;at<unsigned>(actor,0x2A8)=0x10200;
  std::cout<<'[';
  for(int f=0;f<frames;f++){int elapsed,distance,present,px,py,pz,dead,unavailable,input,messages,clear4;
   std::cin>>elapsed>>distance>>present>>px>>py>>pz>>dead>>unavailable>>frameGround>>input>>messages>>clear4;
   events.clear();at<int>(actor,0x80)=elapsed;at<unsigned>(actor,0xE4)=distance;
   at<Vec>(player,8)={px,py,pz};at<unsigned short>(player,0x46)=dead?0x40:0;at<unsigned char>(player,0x57C)=unavailable;
   mem<void*>(0x6A9038)=present?(void*)player:nullptr;
   if(input)at<unsigned short>(actor,0x44)|=1;if(messages)at<void*>(actor,0x290)=player;if(clear4)at<unsigned short>(actor,4)&=~4;
   reinterpret_cast<char(__attribute__((thiscall))*)(void*)>(0x4E49F0)(actor);
   std::vector<long long>v;v.push_back(at<unsigned short>(actor,0x44));v.push_back(at<unsigned char>(actor,0x210));v.push_back(at<unsigned short>(actor,0x214));
   v.push_back(at<unsigned char>(actor,0x20D));v.push_back(at<unsigned short>(actor,4));vec(v,8);v.push_back(at<unsigned>(actor,0x218));
   v.push_back(at<int>(actor,0x31C));v.push_back(at<int>(actor,0x320));v.push_back(at<short>(actor,0x222));v.push_back(at<short>(actor,0x224));
   vec(v,0x324);vec(v,0x330);v.push_back(at<unsigned char>(actor,0x33C));v.push_back(at<int>(actor,0x340));vec(v,0x344);
   v.push_back(at<void*>(actor,0x378)==player?1:at<void*>(actor,0x378)?2:0);ang(v,0x35C);ang(v,0x362);ang(v,0x368);
   short*j=at<short*>(actor,0x188);v.push_back(j?j[6]:-99999);v.push_back(j?j[7]:-99999);v.push_back(at<void*>(actor,0x370)?1:0);
   std::cout<<(f?",":"")<<"{\"s\":[";for(size_t i=0;i<v.size();i++)std::cout<<(i?",":"")<<v[i];std::cout<<"],\"e\":[";
   for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t k=0;k<events[i].size();k++)std::cout<<(k?",":"")<<events[i][k];std::cout<<']';}
   std::cout<<"]}";}
  std::cout<<"]\n";}
 return 0;}
'''


def sequences():
    rng = random.Random(0x4E49F0)
    for index in range(8):
        x, y, z = rng.randint(-300, 300) * 4096, -600 * 4096, rng.randint(-300, 300) * 4096
        start = dict(seed=rng.randint(1, 1 << 30), x=x, y=y, z=z, yaw=rng.randint(0, 4095), damp=rng.choice([1, 2, 3]),
                     item=rng.choice([2, 0x482]))
        frames = []
        px, py, pz = x + rng.randint(-1500, 1500) * 4096, y + 2600 * 4096 // 10, z + rng.randint(-1500, 1500) * 4096
        for frame in range(260):
            px += rng.randint(-20, 20) * 4096
            pz += rng.randint(-20, 20) * 4096
            mode = rng.random()
            frames.append(dict(elapsed=rng.choice([2, 2, 2, 1, 3, 4]), distance=rng.choice([2000, 3000, 4499]) if mode > 0.008 else 4500,
                               present=0 if (index == 3 and 40 <= frame < 60) else 1, px=px, py=py, pz=pz,
                               dead=1 if (index == 4 and frame % 50 < 10) else 0, unavailable=1 if mode < 0.003 else 0,
                               ground=rng.choice([-1, y + 77 * 4096]) if frame < 3 else 123, input=1 if rng.random() < 0.05 else 0,
                               messages=1 if rng.random() < 0.05 else 0, clear4=1 if (index == 5 and frame in (30, 140)) else 0))
        yield start, frames


START = ['seed', 'x', 'y', 'z', 'yaw', 'damp', 'item']
FRAME = ['elapsed', 'distance', 'present', 'px', 'py', 'pz', 'dead', 'unavailable', 'ground', 'input', 'messages', 'clear4']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = list(sequences())
    lines = []
    for start, frames in cases:
        lines.append(' '.join([str(len(frames))] + [str(start[k]) for k in START]))
        lines.extend(' '.join(str(frame[k]) for k in FRAME) for frame in frames)
    with tempfile.TemporaryDirectory(prefix='openspidey-turret-ai-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=('\n'.join(lines) + '\n').encode())
    outputs = result.decode().splitlines()
    assert len(outputs) == len(cases)
    fixtures = [dict(start=[start[k] for k in START], frames=[[frame[k] for k in FRAME] for frame in frames], expected=json.loads(line))
                for (start, frames), line in zip(cases, outputs)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/turret-ai.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} CTurret::AI sequences, {sum(len(f) for _, f in cases)} frames.')


if __name__ == '__main__':
    main()
