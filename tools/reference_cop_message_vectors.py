"""Capture CCop::ProcessMessages (0x42F470) with CCop::RunToWhereTheActionIs (0x42EFC0) from SpideyPC.exe."""
import argparse
import json
import random
import subprocess
import tempfile
from pathlib import Path

INPUT = ['code', 'state', 'substate', 'counter', 'combat', 'behavior', 'route', 'alert', 'itemFlags', 'type',
         'x', 'y', 'z', 'pitch', 'yank', 'hasJoints', 'roll1', 'roll3', 'roll7', 'age', 'hasSender', 'senderX',
         'senderZ', 'vx', 'vz', 'copList', 'unavailable', 'playerX', 'playerZ', 'pathMask', 'pathCode', 'hitX',
         'hitZ', 'addMask', 'trap', 'tug', 'laser']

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
std::vector<std::vector<long long>>events;
alignas(4)unsigned char actor[0x400],player[0x600],sender[0x100],message[0x48],trapEffect[8],tugEffect[8];
short joints[16*6];int pathMask,pathCode,pathCalls,addMask,addCalls;Vec hitPoint;
void neutralize(void*){events.push_back({1});}
void sfx(unsigned id,Vec*p,int pitch){events.push_back({2,id&0xFFFF,p->x,p->y,p->z,pitch});}
void*alloc(unsigned n){events.push_back({3,n});return std::calloc(1,n);}
void* __attribute__((thiscall)) stateSwitch(void*proc,void*body,int code){events.push_back({4,body==actor?1:0,code});return proc;}
void*recover(void*handle){return *(void**)handle;}
void __attribute__((thiscall)) burst(void*effect){events.push_back({5,effect==trapEffect?1:effect==tugEffect?2:0});}
char __attribute__((thiscall)) applyPose(void*self,void*pose){bool created=!at<void*>(self,0x188);if(created)at<void*>(self,0x188)=joints;
 events.push_back({6,(long long)(unsigned)pose,created?1:0});return 0;}
int __attribute__((thiscall)) cleanup(void*,int a,int b){events.push_back({7,a,b});return 0;}
int __attribute__((thiscall)) pathCheck(void*self,Vec*a,Vec*b,Vec*out,int clearance){int r=((pathMask>>pathCalls++)&1)?pathCode:0;
 events.push_back({8,a->x,a->y,a->z,b->x,b->y,b->z,out?1:0,out?out->x:0,out?out->z:0,clearance,(at<unsigned>(self,0x2A8)&0x2000)?1:0,r});
 if(out&&r)*out=hitPoint;return r;}
int __attribute__((thiscall)) addPoint(void*,Vec*v,int arg){int r=(addMask>>addCalls++)&1;events.push_back({9,v->x,v->y,v->z,arg,r});return r;}
void __attribute__((thiscall)) laserDelete(void*,int a){events.push_back({10,a});}
int main(int argc,char**argv){
assert(argc==2);original_executable::loadOriginalImage(argv[1]);
stripSeh(0x42F470,0x42FA10);
patch(0x4040E0,(void*)&neutralize);patch(0x471EA0,(void*)&sfx);patch(0x455390,(void*)&alloc);patch(0x401E60,(void*)&stateSwitch);
patch(0x4583F0,(void*)&recover);patch(0x4F8600,(void*)&burst);patch(0x460E80,(void*)&applyPose);patch(0x403A90,(void*)&cleanup);
patch(0x403310,(void*)&pathCheck);patch(0x4048F0,(void*)&addPoint);
void*laserTable[1]={(void*)&laserDelete};void*laser[1]={laserTable};
int v[NFIELDS];
while(true){for(int i=0;i<NFIELDS;i++)if(!(std::cin>>v[i]))return 0;
 std::memset(actor,0,sizeof actor);std::memset(player,0,sizeof player);std::memset(sender,0,sizeof sender);std::memset(message,0,sizeof message);
 std::memset(joints,0,sizeof joints);events.clear();pathCalls=addCalls=0;
 int k=0;int code=v[k++];at<int>(actor,0x31C)=v[k++];at<int>(actor,0x320)=v[k++];at<int>(actor,0x1F8)=v[k++];at<unsigned>(actor,0x218)=v[k++];
 at<unsigned>(actor,0x2A8)=v[k++];at<unsigned>(actor,0x2F0)=v[k++];at<int>(actor,0x324)=v[k++];at<unsigned short>(actor,4)=v[k++];at<short>(actor,0x38)=v[k++];
 at<Vec>(actor,8)={v[k],v[k+1],v[k+2]};k+=3;at<short>(actor,0x14)=v[k++];at<int>(actor,0x33C)=v[k++];bool hasJoints=v[k++];
 joints[6+2]=v[k++];joints[18+2]=v[k++];joints[42+2]=v[k++];if(hasJoints)at<void*>(actor,0x188)=joints;
 at<int>(message,0x40)=v[k++];bool hasSender=v[k++];at<Vec>(sender,8)={v[k],-12288,v[k+1]};k+=2;
 if(hasSender)at<void*>(message,0x18)=sender;at<Vec>(message,0x28)={v[k],-4096,v[k+1]};k+=2;
 mem<void*>(0x682C40)=v[k++]?(void*)actor:(void*)sender;at<unsigned char>(player,0x57C)=v[k++];at<Vec>(player,8)={v[k],-8192,v[k+1]};k+=2;
 mem<void*>(0x6A9038)=player;pathMask=v[k++];pathCode=v[k++];hitPoint={v[k],777,v[k+1]};k+=2;addMask=v[k++];
 at<void*>(actor,0x104)=v[k++]?(void*)trapEffect:nullptr;at<void*>(actor,0x10C)=v[k++]?(void*)tugEffect:nullptr;
 at<void*>(actor,0x380)=v[k++]?(void*)laser:nullptr;assert(k==NFIELDS);
 at<int>(message,0x14)=code;at<void*>(actor,0x290)=message;
 reinterpret_cast<int(__attribute__((thiscall))*)(void*)>(0x42F470)(actor);
 Vec p=at<Vec>(actor,8);void*j=at<void*>(actor,0x188);
 std::cout<<"{\"out\":["<<at<int>(actor,0x31C)<<','<<at<int>(actor,0x320)<<','<<at<int>(actor,0x1F8)<<','<<at<unsigned>(actor,0x218)<<','
 <<at<unsigned>(actor,0x2A8)<<','<<at<unsigned>(actor,0x2F0)<<','<<at<int>(actor,0x324)<<','<<at<unsigned short>(actor,4)<<','
 <<p.x<<','<<p.y<<','<<p.z<<','<<at<short>(actor,0x14)<<','<<at<int>(actor,0x33C)<<','<<(j?1:0)<<','<<joints[8]<<','<<joints[20]<<','<<joints[44]<<','
 <<at<int>(message,0x40)<<','<<at<int>(message,0x10)<<','<<(mem<void*>(0x682C40)==actor?1:mem<void*>(0x682C40)?2:0)<<"],\"events\":[";
 for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t e=0;e<events[i].size();e++)std::cout<<(e?",":"")<<events[i][e];std::cout<<']';}
 std::cout<<"]}\n";}
}
'''


def rows():
    rng = random.Random(0x42F470)
    plan = [(code, 18) for code in [5, 6, 7, 10, 12, 14, 15, 17, 19, 20, 3, 13]] + [(7, 40), (10, 40)]
    for code, count in plan:
        focused = count == 40
        for repeat in range(count):
            x, z = rng.randint(-200, 200) * 4096, rng.randint(-200, 200) * 4096
            state = rng.choice([1, 2]) if focused else rng.choice([1, 2, 14, 18, 19, 26, 9, 5])
            near = focused or rng.random() < 0.7
            def around(base):
                return base + rng.randint(-3000, 3000) * 4096 // 10 if near else base + rng.choice([-1, 1]) * 4096 * 5000
            yield dict(code=code, state=state, substate=rng.choice([0, 1, 2, 3, 4]), counter=rng.randint(0, 50),
                       combat=rng.choice([0, 0x40, 0x20, 0x60, 0x4100]), behavior=rng.choice([0, 0x2000, 0x10000008, 0x10002000]),
                       route=rng.choice([0, 2, 0x10]), alert=rng.randint(0, 600), itemFlags=rng.choice([0x482, 0x486, 0x2]),
                       type=rng.choice([306, 320]), x=x, y=-4096 * 30, z=z, pitch=rng.choice([0, 0, 300, -200]),
                       yank=rng.randint(0, 40), hasJoints=rng.randint(0, 1), roll1=rng.choice([0, 1, 2, 3, 700, -9]),
                       roll3=rng.randint(-2000, 2000), roll7=rng.randint(-2000, 2000), age=rng.choice([0, 1, 3, 4, 7, 8, 9]),
                       hasSender=1 if focused else rng.randint(0, 1), senderX=around(x), senderZ=around(z), vx=around(x), vz=around(z),
                       copList=rng.randint(0, 1), unavailable=rng.choice([0, 0, 1]), playerX=around(x), playerZ=around(z),
                       pathMask=rng.randint(0, 3), pathCode=rng.choice([2, 2, 4, 1]),
                       hitX=x + rng.choice([0, 50, 300000, -900000]), hitZ=z + rng.choice([0, 40, 260000, -700000]),
                       addMask=rng.choice([7, 7, 5, 3, 1]) if focused else rng.randint(0, 7), trap=rng.randint(0, 1), tug=rng.randint(0, 1), laser=rng.randint(0, 1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = list(rows())
    with tempfile.TemporaryDirectory(prefix='openspidey-cop-messages-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP.replace('NFIELDS', str(len(INPUT))))
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        text = '\n'.join(' '.join(str(case[name]) for name in INPUT) for case in cases) + '\n'
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=text.encode())
    fixtures = [dict(input=[case[name] for name in INPUT], **json.loads(line))
                for case, line in zip(cases, result.decode().splitlines())]
    assert len(fixtures) == len(cases)
    out = root / 'modern/OpenSpidey.Tests/Fixtures/cop-messages.json'
    out.write_text(json.dumps(dict(fields=INPUT, cases=fixtures), separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} CCop::ProcessMessages cases.')


if __name__ == '__main__':
    main()
