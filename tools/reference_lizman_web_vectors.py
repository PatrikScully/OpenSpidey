"""Capture CLizMan web reactions from SpideyPC.exe.

GetTrapped (0x44DC00), GetYankedBySpidey (0x44E550), GetWhipped (0x44E2D0),
TugImpulse (0x44B4F0) and the web cases of ProcessMessages (0x450640).
"""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

FIELDS = ['mode', 'state', 'sub', 'health', 'f218', 'f2A8', 'f1F8', 'f33C', 'f37C', 'f378', 'f340', 'f310', 'f394',
          'f39C', 'f39D', 'f1F0', 'f1F4', 'px', 'py', 'pz', 'angX', 'angY', 'angZ', 'vx', 'vy', 'vz', 'ax', 'ay', 'az',
          'damp', 'elapsed', 'anim', 'frame', 'pending', 'ground', 'trapStrands', 'tugStrands', 'player', 'playerType',
          'pathCode', 'addOk', 'hitX', 'hitY', 'hitZ', 'throwStep', 'throwY', 'oldThrow', 'givePath', 'msgCode', 'msgAge',
          'itemFlags', 'hasJoints', 'joint5', 'joint8', 'owner', 'attackFlag', 'dx', 'dy', 'dz']
assert len(FIELDS) == 59

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>
#define TC __attribute__((thiscall))
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void stripSeh(unsigned from,unsigned to){for(unsigned char*c=(unsigned char*)from;c+7<(unsigned char*)to;c++){
 if(c[0]==0x64&&c[1]==0xA1&&!*(unsigned*)(c+2)){c[0]=0x31;c[1]=0xC0;std::memset(c+2,0x90,4);}
 else if(c[0]==0x64&&c[1]==0x89&&(c[2]==0x25||c[2]==0x0D||c[2]==0x15)&&!*(unsigned*)(c+3))std::memset(c,0x90,7);
 else if(c[0]==0x64&&c[1]==0xA3&&!*(unsigned*)(c+2))std::memset(c,0x90,6);}}
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
void nullsub(){}
int TC cleanup(void*,int,int){return 0;}
alignas(4) unsigned char liz[0x400],other[0x100],player[0x200],message[0x80],dummy[0x80],trapObj[80],tugObj[80],innerT[80],innerG[80];
short joints[19*6];
int points[8][3];
void* playerVt[8];
std::vector<std::vector<int>> events;
int pathCode,addOk,hitX,hitY,hitZ,ground,used,playerOn;
int seq[8]={1,0,1,0,1,0,1,0};
void L(std::initializer_list<int> row){events.emplace_back(row);}
int rnd(int n){int v=seq[used++&7];return n>0?v%n:0;}
int sfx(unsigned id,int*pos,int){L({2,(int)id,pos?pos[0]:0,pos?pos[1]:0,pos?pos[2]:0});return 1;}
void* classNew(unsigned){return dummy;}
void* TC stateSwitch(void*,void*,int code){L({4,code});return dummy;}
void* recover(void**handle){return handle?*handle:nullptr;}
void TC burst(void*effect){L({5,effect==trapObj?1:effect==tugObj?2:0});}
char TC applyPose(void*self,void*){bool created=!at<void*>(self,0x188);if(created){std::memset(joints,0,sizeof joints);at<void*>(self,0x188)=joints;}L({6,created?1:0});return 0;}
void TC neutralize(void*self){L({1});at<int>(self,0x60)=at<int>(self,0x64)=at<int>(self,0x68)=0;at<int>(self,0x6C)=at<int>(self,0x70)=at<int>(self,0x74)=0;
 at<short>(self,0x88)=at<short>(self,0x8A)=at<short>(self,0x8C)=0;at<short>(self,0x8E)=at<short>(self,0x90)=at<short>(self,0x92)=0;
 at<int>(self,0x27C)=at<int>(self,0x280)=at<int>(self,0x284)=0;at<int>(self,0x2A8)&=(int)0xB7FFFFFB;}
void TC runAnim(void*self,int anim,int,int){L({7,anim});at<unsigned short>(self,0x12A)=(unsigned short)anim;at<short>(self,0x128)=0;}
int TC pathCheck(void*,int*from,int*to,int*hit,int){L({13,from[0],from[1],from[2],to[0],to[1],to[2],pathCode});if(hit&&pathCode){hit[0]=hitX;hit[1]=hitY;hit[2]=hitZ;}return pathCode;}
int TC addPoint(void*,int*p,unsigned lim){L({14,p[0],p[1],p[2],(int)lim,addOk});return addOk;}
int groundH(int*,int above,int below,void*){L({10,above,below,ground});return ground;}
void TC killShadow(void*){L({15});}
void* TC struck(void*,int,int){return playerOn?player:nullptr;}
void TC hitPlayer(void*,unsigned char*info){L({9,info[0],*(int*)(info+4)});}
void* TC lookAt(void*,void*,void*,int*point,int mask,int rate,int tol){L({11,point[0],point[1],point[2],mask,rate,tol});return dummy;}
void memDelete(void*){L({12});}
void fillSin(){for(int i=0;i<4096;i++){double a=i*0.001536096911877394;*(short*)(0x610C48+i*4)=(short)(sin(a)*4096);*(short*)(0x610C4A+i*4)=(short)(cos(a)*4096);}}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);fillSin();
*(int*)0x60D9E0=111;*(int*)0x60D9E4=222;*(int*)0x60D9E8=0;*(void**)0x6A9038=player;*(void**)0x56E990=nullptr;
stripSeh(0x44D520,0x44DC00);stripSeh(0x44DC00,0x44DEC0);stripSeh(0x44E2D0,0x44E550);stripSeh(0x44E550,0x44EBB0);stripSeh(0x450640,0x450920);
stripSeh(0x44B200,0x44BA00);stripSeh(0x404810,0x4048F0);stripSeh(0x450920,0x450920+0x206);
patch(0x4015B0,(void*)nullsub);patch(0x4E5DA0,(void*)rnd);patch(0x471EA0,(void*)sfx);patch(0x455390,(void*)classNew);
patch(0x401E60,(void*)stateSwitch);patch(0x4583F0,(void*)recover);patch(0x4F8600,(void*)burst);patch(0x460E80,(void*)applyPose);
patch(0x4040E0,(void*)neutralize);patch(0x460C10,(void*)runAnim);patch(0x403310,(void*)pathCheck);patch(0x403350,(void*)pathCheck);
patch(0x4048F0,(void*)addPoint);patch(0x4E6840,(void*)groundH);patch(0x460570,(void*)killShadow);patch(0x404AE0,(void*)struck);
patch(0x401180,(void*)lookAt);patch(0x458210,(void*)memDelete);patch(0x403A90,(void*)cleanup);
int f[59];
while(std::cin>>f[0]){for(int i=1;i<59;i++)std::cin>>f[i];
 std::memset(liz,0,sizeof liz);std::memset(other,0,sizeof other);std::memset(player,0,sizeof player);std::memset(message,0,sizeof message);
 std::memset(joints,0,sizeof joints);std::memset(trapObj,0,sizeof trapObj);std::memset(tugObj,0,sizeof tugObj);events.clear();used=0;
 int k=0;int mode=f[k++];at<int>(liz,0x31C)=f[k++];at<int>(liz,0x320)=f[k++];at<short>(liz,0xE2)=(short)f[k++];at<int>(liz,0x218)=f[k++];
 at<int>(liz,0x2A8)=f[k++];at<int>(liz,0x1F8)=f[k++];at<int>(liz,0x33C)=f[k++];at<int>(liz,0x37C)=f[k++];at<int>(liz,0x378)=f[k++];
 at<int>(liz,0x340)=f[k++];at<int>(liz,0x310)=f[k++];at<int>(liz,0x394)=f[k++];liz[0x39C]=(unsigned char)f[k++];liz[0x39D]=(unsigned char)f[k++];
 at<int>(liz,0x1F0)=f[k++];at<int>(liz,0x1F4)=f[k++];
 at<int>(liz,8)=f[k++];at<int>(liz,12)=f[k++];at<int>(liz,16)=f[k++];at<short>(liz,0x14)=(short)f[k++];at<short>(liz,0x16)=(short)f[k++];at<short>(liz,0x18)=(short)f[k++];
 at<int>(liz,0x60)=f[k++];at<int>(liz,0x64)=f[k++];at<int>(liz,0x68)=f[k++];at<int>(liz,0x6C)=f[k++];at<int>(liz,0x70)=f[k++];at<int>(liz,0x74)=f[k++];
 liz[0x78]=liz[0x79]=liz[0x7A]=(unsigned char)f[k++];at<int>(liz,0x80)=f[k++];at<unsigned short>(liz,0x12A)=(unsigned short)f[k++];at<short>(liz,0x128)=(short)f[k++];
 *(short*)0x5FBC0C=(short)f[k++];ground=f[k++];int trapStrands=f[k++];int tugStrands=f[k++];playerOn=f[k++];at<unsigned short>(player,0x38)=(unsigned short)f[k++];
 pathCode=f[k++];addOk=f[k++];hitX=f[k++];hitY=f[k++];hitZ=f[k++];int throwStep=f[k++];int throwY=f[k++];int oldThrow=f[k++];int givePath=f[k++];
 int msgCode=f[k++];at<int>(message,0x40)=f[k++];at<unsigned short>(liz,4)=(unsigned short)f[k++];int hasJoints=f[k++];
 joints[32]=(short)f[k++];joints[50]=(short)f[k++];int global=f[k++];*(unsigned char*)0x682B6E=(unsigned char)f[k++];
 int dx=f[k++],dy=f[k++],dz=f[k++];assert(k==59);
 at<short>(liz,0x21E)=100;at<int>(liz,0x398)=0x3C000;liz[0x94]=liz[0x95]=liz[0x96]=1;
 *(void**)(trapObj+68)=innerT;*(void**)(tugObj+68)=innerG;*(int*)(innerT+60)=trapStrands;*(int*)(innerG+60)=tugStrands;
 *(void**)(liz+0x104)=trapStrands>=0?(void*)trapObj:nullptr;*(void**)(liz+0x10C)=tugStrands>=0?(void*)tugObj:nullptr;
 for(int i=0;i<8;i++){points[i][0]=i*throwStep;points[i][1]=throwY;points[i][2]=0;}
 void* stored=mode==2?(void*)points:oldThrow?(void*)dummy:nullptr;
 *(void**)(liz+0x388)=stored;if(hasJoints)at<void*>(liz,0x188)=joints;
 *(void**)0x682C44=global==0?nullptr:global==1?(void*)liz:(void*)other;
 playerVt[3]=(void*)hitPlayer;*(void**)player=playerVt;
 int ret=0;
 if(mode==0)reinterpret_cast<int(TC*)(void*)>(0x44DC00)(liz);
 else if(mode==1)reinterpret_cast<int(TC*)(void*)>(0x44E550)(liz);
 else if(mode==2)reinterpret_cast<int(TC*)(void*)>(0x44E2D0)(liz);
 else if(mode==3){at<int>(message,0x14)=msgCode;*(void**)(liz+0x290)=message;reinterpret_cast<int(TC*)(void*)>(0x450640)(liz);}
 else{int dir[3]={dx,dy,dz};ret=(unsigned char)reinterpret_cast<char(TC*)(void*,int,int*,void*)>(0x44B4F0)(liz,0,dir,givePath?(void*)points:nullptr);}
 void* after=*(void**)(liz+0x388);
 int throwKind=after==nullptr?0:after==dummy?1:after==points?2:-1;
 void* who=*(void**)0x682C44;int globalId=who==nullptr?0:who==liz?1:2;
 void* pose=at<void*>(liz,0x188);
 int j5=pose?joints[32]:0,j8=pose?joints[50]:0;
 std::cout<<"{\"out\":["<<at<short>(liz,0xE2)<<','<<at<int>(liz,0x31C)<<','<<at<int>(liz,0x320)<<','<<at<int>(liz,0x218)<<','<<at<int>(liz,0x2A8)
  <<','<<at<int>(liz,0x1F8)<<','<<at<int>(liz,0x33C)<<','<<at<int>(liz,0x37C)<<','<<at<int>(liz,0x378)<<','<<at<int>(liz,0x340)<<','<<at<int>(liz,0x310)<<','<<at<int>(liz,0x394)
  <<','<<at<int>(liz,8)<<','<<at<int>(liz,12)<<','<<at<int>(liz,16)<<','<<at<short>(liz,0x14)<<','<<at<int>(liz,0x60)<<','<<at<int>(liz,0x64)<<','<<at<int>(liz,0x68)
  <<','<<(int)liz[0x78]<<','<<at<unsigned short>(liz,0x12A)<<','<<at<unsigned short>(liz,4)<<','<<j5<<','<<j8<<','
  <<(mode==3?at<int>(message,0x10):0)<<','<<(mode==3?at<int>(message,0x40):0)<<','<<(int)*(unsigned char*)0x682B6E<<','<<globalId<<','<<ret<<','<<at<int>(liz,0x308)
  <<','<<throwKind<<','<<(int)liz[0x39C]<<','<<(int)liz[0x39D]<<"],\"events\":[";
 for(size_t i=0;i<events.size();i++){std::cout<<(i?",":"")<<'[';for(size_t e=0;e<events[i].size();e++)std::cout<<(e?",":"")<<events[i][e];std::cout<<']';}
 std::cout<<"]}\n";}
}
'''


def base():
    row = dict.fromkeys(FIELDS, 0)
    row.update(health=40, damp=1, elapsed=1, pending=-1, addOk=1, ground=100 << 12, trapStrands=-1, tugStrands=-1,
               throwStep=1000, throwY=50, playerType=50, dx=100)
    return row


def cases():
    rows = []

    def add(**over):
        row = base()
        row.update(over)
        rows.append(row)

    # GetTrapped.
    add(mode=0, state=14, owner=1, f39C=2, f39D=1, attackFlag=0xFF)
    add(mode=0, state=14, owner=2, f39C=2, f39D=1, attackFlag=0xFF)
    add(mode=0, state=14, sub=1, pending=-1)
    add(mode=0, state=14, sub=1, pending=18)
    add(mode=0, state=14, sub=2, f1F8=3, f37C=9, elapsed=4, trapStrands=2, f378=2)
    add(mode=0, state=14, sub=2, f1F8=1, trapStrands=5, f378=0)
    add(mode=0, state=14, sub=2, f1F8=1, trapStrands=5, f378=5)
    add(mode=0, state=14, sub=2, f1F8=1, trapStrands=-1, f378=0)
    add(mode=0, state=14, sub=3, f37C=10, elapsed=3, trapStrands=4)
    add(mode=0, state=14, sub=3, f37C=2, elapsed=3, trapStrands=4)
    add(mode=0, state=14, sub=3, f37C=0, elapsed=1, trapStrands=-1)
    # GetYanked.
    add(mode=1, state=10, health=40, f1F8=0, f218=0x20)
    add(mode=1, state=10, health=0, f1F8=10)
    add(mode=1, state=10, health=40, f1F8=666)
    add(mode=1, state=10, sub=1, f1F8=0, py=0, ground=100 << 12)
    add(mode=1, state=10, sub=1, f1F8=5, player=0, f33C=0, elapsed=5, py=1000, angX=0)
    add(mode=1, state=10, sub=1, f1F8=5, player=1, playerType=50, py=1000)
    add(mode=1, state=10, sub=1, f1F8=5, player=1, playerType=17, py=1000)
    add(mode=1, state=10, sub=1, f1F8=0, ground=-1, f218=2, f33C=10, py=1000, angX=80)
    add(mode=1, state=10, sub=2, pending=-1)
    add(mode=1, state=10, sub=2, pending=5)
    add(mode=1, state=10, sub=3, pending=5, f1F0=1)
    add(mode=1, state=10, sub=3, pending=5, f1F0=0, f1F4=0)
    add(mode=1, state=10, sub=9, health=0, player=0, f1F8=666)
    add(mode=1, state=10, sub=10, health=40, player=1, playerType=50, f1F8=3, py=0)
    add(mode=1, state=10, sub=10, health=0, player=0, f1F8=0, ground=100 << 12)
    add(mode=1, state=10, sub=10, health=40, player=0, f1F8=0, ground=-1, f218=2)
    add(mode=1, state=10, sub=1, f1F8=8, f33C=30, elapsed=15, f218=0, py=0)
    add(mode=1, state=10, sub=1, f1F8=8, f33C=10, elapsed=4, f218=0x20, py=0, angX=-80)
    add(mode=1, state=11, sub=2, pending=5, f33C=6, py=500, angX=48)
    # GetWhipped.
    add(mode=2, state=12, sub=0, pathCode=0, addOk=1, px=9, py=9, pz=9)
    add(mode=2, state=12, sub=1, pathCode=2, addOk=1, ground=100 << 12)
    add(mode=2, state=12, sub=1, pathCode=0, addOk=0, ground=100 << 12)
    add(mode=2, state=12, sub=1, f1F8=7, pathCode=0, addOk=1, ground=100 << 12)
    add(mode=2, state=12, sub=1, pathCode=2, ground=-1, f218=0)
    add(mode=2, state=12, sub=1, pathCode=2, ground=2_000_000, py=0)
    add(mode=2, state=12, sub=1, pathCode=2, ground=(100 << 12) + 1000, py=0)
    add(mode=2, state=12, sub=2)
    add(mode=2, state=12, sub=3, pending=-1)
    add(mode=2, state=12, sub=3, pending=1)
    add(mode=2, state=12, sub=4, py=0, f1F8=0)
    add(mode=2, state=12, sub=4, py=(100 << 12), ground=100 << 12)
    # TugImpulse. givePath selects the throw-point argument; oldThrow is the previous allocation.
    add(mode=4, state=3, health=80, pathCode=0, addOk=1, givePath=0, px=0, py=200, pz=300, dx=100)
    add(mode=4, state=3, health=40, pathCode=4, givePath=0)
    add(mode=4, state=3, health=40, pathCode=2, addOk=1, hitX=500, hitZ=0, dx=100, dy=0, dz=0, px=0, py=0, pz=0)
    add(mode=4, state=3, health=40, pathCode=0, addOk=0, givePath=0)
    add(mode=4, state=3, health=90, givePath=1, oldThrow=1)
    add(mode=4, state=3, health=90, givePath=1, oldThrow=0)
    # ProcessMessages web cases.
    add(mode=3, state=3, msgCode=6)
    add(mode=3, state=15, msgCode=6)
    add(mode=3, state=3, msgCode=0xE, f218=0, trapStrands=3)
    add(mode=3, state=3, msgCode=0xE, f218=0x40, trapStrands=3)
    add(mode=3, state=3, msgCode=0xF, tugStrands=2)
    add(mode=3, state=10, msgCode=0xF, tugStrands=2)
    add(mode=3, state=10, msgCode=0x13, f33C=5, f218=0x20, angX=40, py=1000)
    add(mode=3, state=10, msgCode=0x13, f33C=5, f218=0x20, angX=0, py=1000)
    add(mode=3, state=3, msgCode=0x14, msgAge=0, hasJoints=1, joint5=1000, joint8=400, itemFlags=0)
    add(mode=3, state=3, msgCode=0x14, msgAge=3, hasJoints=1, joint5=1000, joint8=400)
    add(mode=3, state=3, msgCode=0x14, msgAge=4, hasJoints=1, joint5=1000, joint8=400)
    add(mode=3, state=3, msgCode=0x14, msgAge=7, hasJoints=1, joint5=800, joint8=-200)
    add(mode=3, state=3, msgCode=0x14, msgAge=8, hasJoints=1, joint5=1000, joint8=400, itemFlags=4)
    add(mode=3, state=20, msgCode=0x14, msgAge=2, hasJoints=1, joint5=1000, joint8=400, itemFlags=4)
    add(mode=3, state=3, msgCode=0x14, msgAge=0, hasJoints=0, joint5=1000, joint8=400)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    rows = cases()
    with tempfile.TemporaryDirectory(prefix='openspidey-lizman-web-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-O0',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        payload = '\n'.join(' '.join(str(int(row[name])) for name in FIELDS) for row in rows) + '\n'
        completed = subprocess.run([str(binary), str(args.original_exe)], input=payload, text=True,
                                   capture_output=True, check=True)
    captured = [json.loads(line) for line in completed.stdout.splitlines() if line.startswith('{')]
    if len(captured) != len(rows):
        raise SystemExit(f'expected {len(rows)} rows, got {len(captured)}\n{completed.stderr}')
    document = {
        'fields': FIELDS,
        'random': [1, 0, 1, 0, 1, 0, 1, 0],
        'cases': [{'input': [int(row[name]) for name in FIELDS], 'out': item['out'], 'events': item['events']}
                  for row, item in zip(rows, captured)]
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(document))
    print(f'wrote {len(rows)} cases to {args.output}')


if __name__ == '__main__':
    main()
