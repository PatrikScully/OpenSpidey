"""Capture CCop::TugImpulse (0x429710), GetLaunched (0x4295D0) and WallHitCheck (0x4292C0) from SpideyPC.exe."""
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
#include <iostream>
#include <vector>
struct Vec{int x,y,z;};
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
// The new CAIProc_LookAt EH frame reads fs:0, which Linux i386 does not map.
void stripSeh(unsigned from,unsigned to){for(unsigned char*c=(unsigned char*)from;c<(unsigned char*)to;c++){
 if(c[0]==0x64&&c[1]==0xA1&&!*(unsigned*)(c+2)){c[0]=0x31;c[1]=0xC0;for(int i=2;i<6;i++)c[i]=0x90;}
 else if(c[0]==0x64&&c[1]==0x89&&(c[2]==0x25||c[2]==0x0D||c[2]==0x15)&&!*(unsigned*)(c+3))for(int i=0;i<7;i++)c[i]=0x90;}}
std::vector<std::vector<long long>>events;int pathCode,addMask,addCalls;Vec hitPoint;
alignas(4)unsigned char actor[0x400];Vec oldPoints[8],newPoints[8];
int __attribute__((thiscall)) pathCheck(void*self,Vec*a,Vec*b,Vec*out,int clearance){
 events.push_back({1,a->x,a->y,a->z,b->x,b->y,b->z,out?1:0,clearance,(at<unsigned>(self,0x2A8)&0x2000)?1:0,pathCode});
 if(out)*out=hitPoint;return pathCode;}
int __attribute__((thiscall)) addPoint(void*,Vec*v,int arg){int r=(addMask>>addCalls++)&1;events.push_back({2,v->x,v->y,v->z,arg,r});return r;}
void __attribute__((thiscall)) neutralize(void*){events.push_back({3});}
void* alloc(unsigned n){events.push_back({4,n});return std::calloc(1,n);}
void* __attribute__((thiscall)) lookAt(void*proc,void*body,int target,Vec*point,int mask,int rate,int tolerance){
 events.push_back({5,body==actor?1:0,target,point->x,point->y,point->z,mask,rate,tolerance});return proc;}
void release(void*p){events.push_back({6,p==oldPoints?1:p==newPoints?2:0});}
int main(int argc,char**argv){
assert(argc==2);original_executable::loadOriginalImage(argv[1]);
stripSeh(0x4295D0,0x429710);patch(0x403310,(void*)&pathCheck);patch(0x4048F0,(void*)&addPoint);patch(0x4040E0,(void*)&neutralize);
patch(0x455390,(void*)&alloc);patch(0x401180,(void*)&lookAt);patch(0x458210,(void*)&release);
int x,y,z,dx,dy,dz,hasPath,hadPoints,clearance,health,state,substate;unsigned combat,behavior;int counter,hx,hz;
while(std::cin>>x>>y>>z>>dx>>dy>>dz>>hasPath>>hadPoints>>clearance>>health>>combat>>behavior>>state>>substate>>counter>>pathCode>>hx>>hz>>addMask){
 for(auto&b:actor)b=0;events.clear();addCalls=0;hitPoint={hx,123456,hz};
 at<Vec>(actor,8)={x,y,z};at<short>(actor,0x21E)=clearance;at<short>(actor,0xE2)=health;at<unsigned>(actor,0x218)=combat;
 at<unsigned>(actor,0x2A8)=behavior;at<int>(actor,0x31C)=state;at<int>(actor,0x320)=substate;at<int>(actor,0x1F8)=counter;
 at<Vec>(actor,0x60)={-7,-8,-9};at<void*>(actor,0x384)=hadPoints?oldPoints:nullptr;Vec direction{dx,dy,dz};
 int result=reinterpret_cast<unsigned char(__attribute__((thiscall))*)(void*,Vec*,Vec*,Vec*)>(0x429710)(actor,nullptr,&direction,hasPath?newPoints:nullptr);
 void*points=at<void*>(actor,0x384);
 std::cout<<"{\"out\":["<<result<<','<<at<int>(actor,0x31C)<<','<<at<int>(actor,0x320)<<','<<at<unsigned>(actor,0x218)<<','
 <<at<unsigned>(actor,0x2A8)<<','<<at<short>(actor,0xE2)<<','<<at<int>(actor,0x1F8)<<','<<at<Vec>(actor,0x60).x<<','
 <<at<Vec>(actor,0x60).y<<','<<at<Vec>(actor,0x60).z<<','<<(points==newPoints?2:points==oldPoints?1:0)<<"],\"events\":[";
 for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t j=0;j<events[i].size();j++)std::cout<<(j?",":"")<<events[i][j];std::cout<<']';}
 std::cout<<"]}\n";}
return 0;}
'''


def rows():
    rng = random.Random(0x429710)
    base = [409600, -819200, 1228800]
    yield base + [4096, 0, 0, 1, 1, 100, 200, 0x10, 0x10, 2, 3, 7, 0, 0, 0, 3]
    yield base + [4096, 0, 0, 1, 0, 100, 200, 0, 0, 2, 3, 7, 0, 0, 0, 3]
    for code in [0, 1, 2, 3, 4]:
        for health in [200, 50, 0, -5]:
            for add in [0, 1, 3]:
                dx, dz = rng.choice([(4096, 0), (0, -4096), (2896, 2896), (-1500, 3800), (12000, -700)])
                hx = base[0] + dx * rng.randint(1, 120)
                hz = base[2] + dz * rng.randint(1, 120)
                behavior = rng.choice([0, 0x10, 0x2008, 0x10000018, 0x1012])
                combat = rng.choice([0, 0x500, 0x4100, 0x10200])
                yield base + [dx, 77, dz, 0, rng.randint(0, 1), rng.choice([60, 100, 120]), health, combat, behavior,
                              rng.randint(0, 20), rng.randint(0, 5), rng.randint(-3, 9), code, hx, hz, add]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = list(rows())
    with tempfile.TemporaryDirectory(prefix='openspidey-cop-tug-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        text = '\n'.join(' '.join(str(value) for value in case) for case in cases) + '\n'
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=text.encode())
    fixtures = [dict(input=case, **json.loads(line)) for case, line in zip(cases, result.decode().splitlines())]
    assert len(fixtures) == len(cases)
    out = root / 'modern/OpenSpidey.Tests/Fixtures/cop-web-tug.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} CCop::TugImpulse cases.')


if __name__ == '__main__':
    main()
