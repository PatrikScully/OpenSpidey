"""Capture CLizMan::Hit, TakeHit, DieLizMan, FlyAcrossRoom and Fall from SpideyPC.exe."""
import argparse
import json
import random
import subprocess
import tempfile
from pathlib import Path

FIELDS = ['mode', 'flags', 'kind', 'damage', 'health', 'state', 'substate', 'f218', 'f2A8', 'f318', 'f374',
          'f340', 'f1F8', 'minor', 'px', 'py', 'pz', 'angX', 'angY', 'angZ', 'vx', 'vy', 'vz', 'dx', 'dy', 'dz',
          'dist', 'frames', 'timer', 'ticks', 'anim', 'frame', 'pending', 'finished', 'playerAnim', 'ground',
          'heightRet', 'path0', 'path1', 'hx', 'hy', 'hz', 'add0', 'add1', 'seed', 'global', 'attackFlag', 'f39C',
          'f39D', 'f310', 'f394', 'bodyFlags', 'itemFlags', 'f398', 'f1F0', 'f1F4', 'completion', 'damp', 'pulse']
RANDOM = [5, 2, 7, 1, 0, 3, 9, 4, 6, 8, 1, 1, 0, 2, 3, 5]

CPP = r'''
#include "original_executable.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#define TC __attribute__((thiscall))
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void strip(unsigned start,unsigned end){auto*p=(unsigned char*)start;for(unsigned i=start;i+7<=end;){unsigned char*b=p+(i-start);
 if(b[0]==0x64&&b[1]==0xA1&&b[2]==0&&b[3]==0&&b[4]==0&&b[5]==0){std::memset(b,0x90,6);i+=6;continue;}
 if(b[0]==0x64&&b[1]==0xA3&&b[2]==0&&b[3]==0&&b[4]==0&&b[5]==0){std::memset(b,0x90,6);i+=6;continue;}
 if(b[0]==0x64&&b[1]==0x89&&(b[2]==0x25||b[2]==0x0D)&&b[3]==0&&b[4]==0&&b[5]==0&&b[6]==0){std::memset(b,0x90,7);i+=7;continue;}
 if(b[0]==0x64&&b[1]==0x8B&&(b[2]==0x05||b[2]==0x0D)&&b[3]==0&&b[4]==0&&b[5]==0&&b[6]==0){std::memset(b,0x90,7);i+=7;continue;}
 i++;}}
void nullsub(){}
alignas(4) unsigned char liz[0x400],player[0x800],other[0x100],dummy[0x100];
int*I(void*b,int o){return(int*)((unsigned char*)b+o);} short*S(void*b,int o){return(short*)((unsigned char*)b+o);}
std::vector<std::string> events;std::vector<int> R;int paths[2],adds[2],pathUsed,addUsed,used,hx,hy,hz,ground,heightRet,seed;
void L(const std::string&s){events.push_back(s);}
void TC warn(void*){L("W");}
void TC neutralize(void*){L("N");}
void* classNew(unsigned){return dummy;}
void* TC message(void*,void*,void*,int code,void*){L("M"+std::to_string(code));return dummy;}
void TC notify(void*,int type){L("B"+std::to_string(type));}
int rnd(int n){int v=R[(seed+used++)%R.size()];return n>0?v%n:0;}
int sfx(unsigned s,int*,int){L("S"+std::to_string(s));return 1;}
void TC runAnim(void*self,int a,int,int){L("A"+std::to_string(a));*(unsigned short*)((unsigned char*)self+0x12A)=(unsigned short)a;}
int TC pathCheck(void*,int* from,int* to,int* hit,int clearance){int r=paths[pathUsed++&1];
 L("P"+std::to_string(from[0])+","+std::to_string(from[1])+","+std::to_string(from[2])+","+std::to_string(to[0])+","+std::to_string(to[1])+","+std::to_string(to[2])+","+std::to_string(clearance)+","+std::to_string(r));
 if(hit&&r){hit[0]=hx;hit[1]=hy;hit[2]=hz;}return r;}
int TC addPoint(void*,int* p,unsigned lim){int r=adds[addUsed++&1];L("C"+std::to_string(p[0])+","+std::to_string(p[1])+","+std::to_string(p[2])+","+std::to_string(lim)+","+std::to_string(r));return r;}
void* TC lookAt(void* self,void*,void* body,int* pos,int,int,int){if(body)L("LB");else L("LP"+std::to_string(pos[0])+","+std::to_string(pos[1])+","+std::to_string(pos[2]));return self;}
void* TC rotY(void* self,void*,int,int,int){L("Y");return self;}
void* TC fallProc(void* self,void* owner,int mask){L("F"+std::to_string(mask));*I(owner,0x288)&=~mask;return self;}
int TC setHeight(void*,int initial,int above,int below){L("H"+std::to_string(initial)+","+std::to_string(above)+","+std::to_string(below)+","+std::to_string(heightRet));return heightRet;}
int groundH(int*,int,int,void*){return ground;}
void TC killShadow(void* self){L("K");*(unsigned short*)((unsigned char*)self+0x46)&=(unsigned short)~8u;}
int TC dieStage(void* self,int stage){L("X"+std::to_string(stage));auto* body=(unsigned short*)((unsigned char*)self+0x46);auto* item=(unsigned short*)((unsigned char*)self+4);
 if(*body&0x40)return 0;auto pulse=[&](){if((*I(self,0x2A8)&0x4000)==0&&(liz[0x211]&1)==0){liz[0x211]|=1;L("U");}};
 if(stage==1){pulse();*item|=0x800;*I(self,0x30)=128;*body=(unsigned short)(*body&~8u);killShadow(self);*item|=0x400;*I(self,0x24)=0x404040;*I(self,0x1F8)=0;return 0;}
 if(stage==2){int prev=*I(self,0x1F8);*I(self,0x1F8)=prev+1;if(prev>=40)return 1;int brightness=(6553*(40-*I(self,0x1F8)))>>12;*I(self,0x24)=brightness|((brightness|(brightness<<8))<<8);return 0;}
 if(stage==0)pulse();*body|=0x40;*item|=1;return 0;}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
for(int i=0;i<4096;i++){double a=i*0.001536096911877394;*(short*)(0x610C48+i*4)=(short)(sin(a)*4096);*(short*)(0x610C4A+i*4)=(short)(cos(a)*4096);}
patch(0x4015B0,(void*)nullsub);patch(0x44D520,(void*)warn);patch(0x4040E0,(void*)neutralize);patch(0x455390,(void*)classNew);
patch(0x458F10,(void*)message);patch(0x4BBC60,(void*)notify);patch(0x4E5DA0,(void*)rnd);patch(0x471EA0,(void*)sfx);
patch(0x460C10,(void*)runAnim);patch(0x403310,(void*)pathCheck);patch(0x4048F0,(void*)addPoint);patch(0x401180,(void*)lookAt);
patch(0x401060,(void*)rotY);patch(0x4015C0,(void*)fallProc);patch(0x4041C0,(void*)setHeight);patch(0x4E6840,(void*)groundH);
patch(0x460570,(void*)killShadow);patch(0x404320,(void*)dieStage);*(void**)0x6A9038=player;
strip(0x44B5B0,0x44B5B0+0x44F);strip(0x44BA00,0x44BA00+0x269);strip(0x44DAA0,0x44DAA0+0x156);strip(0x44DEC0,0x44DEC0+0x3E0);
strip(0x44EAD0,0x44EAD0+0xD8);strip(0x44EBB0,0x44EBB0+0x290);strip(0x44EFA0,0x44EFA0+0x1EF);strip(0x450920,0x450920+0x206);
strip(0x404810,0x404810+0x96);strip(0x403160,0x403160+0xD0);
int nr;std::cin>>nr;R.resize(nr);for(int&v:R)std::cin>>v;
int f[59];
while(std::cin>>f[0]){for(int i=1;i<59;i++)std::cin>>f[i];
 memset(liz,0,sizeof liz);memset(player,0,sizeof player);memset(dummy,0,sizeof dummy);events.clear();pathUsed=addUsed=used=0;seed=f[44];
 paths[0]=f[37];paths[1]=f[38];adds[0]=f[42];adds[1]=f[43];hx=f[39];hy=f[40];hz=f[41];ground=f[35];heightRet=f[36];
 *S(liz,0x38)=317;*S(liz,0xE2)=f[4];*I(liz,0x31C)=f[5];*I(liz,0x320)=f[6];*I(liz,0x218)=f[7];*I(liz,0x2A8)=f[8];
 *I(liz,0x318)=f[9];*I(liz,0x374)=f[10];*I(liz,0x340)=f[11];*I(liz,0x1F8)=f[12];*S(liz,0xDC)=f[13];
 *I(liz,8)=f[14];*I(liz,12)=f[15];*I(liz,16)=f[16];*S(liz,0x14)=f[17];*S(liz,0x16)=f[18];*S(liz,0x18)=f[19];
 *I(liz,0x60)=f[20];*I(liz,0x64)=f[21];*I(liz,0x68)=f[22];liz[0x94]=liz[0x95]=liz[0x96]=1;
 *(int*)0x6B4CA8=f[28];*I(liz,0x80)=f[29];*(unsigned short*)(liz+0x12A)=f[30];*S(liz,0x128)=f[31];*(short*)0x5FBC0C=f[32];liz[0x142]=f[33];
 *(unsigned short*)(player+0x12A)=f[34];*S(liz,0x21E)=100;*I(liz,0x398)=f[53];*I(liz,0x1F0)=f[54];*I(liz,0x1F4)=f[55];
 *I(liz,0x310)=f[49];*I(liz,0x394)=f[50];*(unsigned short*)(liz+0x46)=f[51];*(unsigned short*)(liz+4)=f[52];*I(liz,0x288)=f[56];
 liz[0x78]=liz[0x79]=liz[0x7A]=(unsigned char)f[57];liz[0x39C]=f[47];liz[0x39D]=f[48];liz[0x211]=f[58]?1:0;
 *(void**)0x682C44=f[45]==0?nullptr:f[45]==1?(void*)liz:(void*)other;*(unsigned char*)0x682B6E=(unsigned char)f[46];
 int ret=0;
 if(f[0]==0){unsigned char info[32]={};info[0]=f[1];*I(info,4)=f[2];*S(info,8)=f[3];*I(info,12)=f[23];*I(info,16)=f[24];*I(info,20)=f[25];*S(info,24)=f[26];*(unsigned short*)(info+26)=f[27];
  ret=reinterpret_cast<int(TC*)(void*,void*)>(0x44BA00)(liz,info);}
 else if(f[0]==1)reinterpret_cast<void(TC*)(void*)>(0x44DAA0)(liz);
 else if(f[0]==2)reinterpret_cast<void(TC*)(void*,int)>(0x44EBB0)(liz,0);
 else if(f[0]==3)reinterpret_cast<void(TC*)(void*,int)>(0x44EBB0)(liz,1);
 else if(f[0]==4)reinterpret_cast<void(TC*)(void*)>(0x44DEC0)(liz);
 else reinterpret_cast<void(TC*)(void*)>(0x44EFA0)(liz);
 auto ident=[](void*p){return p==nullptr?0:p==liz?1:2;};
 if(f[0]!=0)ret=0;
 std::cout<<"{\"s\":["<<*S(liz,0xE2)<<','<<*I(liz,0x31C)<<','<<*I(liz,0x320)<<','<<*I(liz,0x218)<<','<<*I(liz,0x2A8)<<','<<*I(liz,0x318)<<','<<*I(liz,0x374)<<','<<*I(liz,0x340)<<','<<*I(liz,0x1F8)<<','<<*S(liz,0xDC)
 <<','<<*I(liz,0x60)<<','<<*I(liz,0x64)<<','<<*I(liz,0x68)<<','<<(int)liz[0x78]<<','<<(int)liz[0x79]<<','<<(int)liz[0x7A]<<','<<*I(liz,0x330)<<','<<*I(liz,0x334)
 <<','<<*I(liz,8)<<','<<*I(liz,12)<<','<<*I(liz,16)<<','<<*S(liz,0x14)<<','<<*S(liz,0x16)<<','<<*S(liz,0x18)<<','<<*I(liz,0x308)<<','<<*I(liz,0x29C)<<','<<*I(liz,0x2A0)
 <<','<<*I(liz,0x310)<<','<<*I(liz,0x394)<<','<<*(unsigned short*)(liz+0x46)<<','<<*(unsigned short*)(liz+4) <<','<<ret<<','<<ident(*(void**)0x682C44)<<','<<(int)*(unsigned char*)0x682B6E
 <<','<<(int)liz[0x39C]<<','<<(int)liz[0x39D]<<','<<*I(liz,0x288)<<','<<*I(liz,0x24)<<','<<*I(liz,0x30)<<','<<*(unsigned short*)(liz+0x12A)
 <<"],\"log\":[";for(size_t i=0;i<events.size();i++)std::cout<<(i?",":"")<<'"'<<events[i]<<'"';std::cout<<"]}"<<std::endl;}
}
'''


def base(rng):
    row = dict.fromkeys(FIELDS, 0)
    row.update(health=40, state=1, minor=0x80, timer=10000, f374=9000, ticks=2, damp=1, f398=0x3C000, bodyFlags=0x216,
               itemFlags=2, px=100 << 12, py=20 << 12, pz=-40 << 12, angY=200, dx=4096, dz=-4096, dist=30, frames=12,
               ground=(20 << 12) + (100 << 12), heightRet=2, path0=0, path1=0, add0=1, add1=1, playerAnim=10,
               pending=0xFFFF, seed=rng.randrange(16))
    return row


def cases(rng):
    rows = []
    def add(mode, **over):
        owner = over.pop('owner', None)
        row = base(rng)
        row.update(mode=mode, **over)
        if 'seed' not in over:
            row['seed'] = rng.randrange(16)
        if owner is not None:
            row['global'] = owner
        rows.append(row)

    for flags, kind, health, state in (
        (0, 0, 40, 1), (4, 0, 40, 1), (6, 1, 40, 2), (6, 21, 40, 1), (6, 3, 40, 1), (6, 3, 1, 1),
        (0x0E, 0, 40, 1), (0x1E, 7, 40, 1), (0x0F, 1, 40, 1), (4, 0, 0, 1), (0x14, 0, 0, 1),
        (0x14, 0, 0, 20), (0x0E, 0, 5, 0), (0x0E, 0, 40, 18), (2, 9, 12, 4), (0x1F, 21, 8, 2)):
        slide = health <= 0 and (flags & 0x10) or health > 0 and kind != 3 and state not in (0, 18) and (flags & 0x18)
        frames = 0 if not slide else rng.choice([8, 12, 16])
        add(0, flags=flags, kind=kind, damage=rng.choice([1, 5, 40]), health=health, state=state, frames=frames,
            dist=rng.choice([10, 40, 90]), path0=0 if not slide else rng.choice([0, 0, 4]),
            f218=rng.choice([0, 0xC00, 0x400]), angY=rng.choice([0, 200, 1800, 3500]),
            dx=rng.choice([4096, -4096, 2000]), dz=rng.choice([0, 4096, -3000]))
    add(0, flags=0x1F, kind=0, health=30, state=1, frames=16, dist=80, path0=2, hx=(100 << 12) + 20000, hy=20 << 12,
        hz=(-40 << 12) + 10000, dx=4096, dz=4096, add0=1, add1=1)
    add(0, flags=0x1F, kind=0, health=4, state=2, frames=20, dist=60, path0=2, hx=(100 << 12) + 5000, hy=20 << 12,
        hz=-40 << 12, dx=4096, dz=0, add0=0, add1=1)
    add(0, flags=0x1F, kind=0, health=0, state=1, frames=16, dist=100, path0=0, playerAnim=106, f218=0, seed=1)
    add(0, flags=0x1F, kind=0, health=0, state=2, frames=12, dist=80, path0=0, playerAnim=113, f218=0x400, seed=0)
    add(0, flags=0x1F, kind=0, health=-2, state=4, frames=18, dist=70, path0=0, playerAnim=284, f218=0x800, seed=3)
    add(0, flags=6, kind=3, health=20, state=1, owner=1, attackFlag=0xFF, f39C=2, f39D=0x0F)
    for sub, kind, pending in ((0, 0, 0xFFFF), (0, 1, 0xFFFF), (1, 0, 0xFFFF), (1, 4, 5), (2, 1, 14), (2, 1, 0xFFFF), (2, 0, 14)):
        add(1, substate=sub, f318=kind, pending=pending, minor=0 if kind == 1 else 0x80, owner=1, f39C=2, f39D=3, attackFlag=0xFF)
    for sub, over in (
        (0, dict(health=0, anim=3)), (0, dict(health=0, anim=14)), (0, dict(health=0, f218=0x80)),
        (0, dict(health=-1, vx=8000, vz=-4000, f1F8=6, ticks=2, heightRet=2)),
        (0, dict(health=0, vx=8000, vz=0, f1F8=1, ticks=2, heightRet=0)), (1, dict(anim=16, finished=1)),
        (1, dict(anim=12, pending=12)), (1, dict(anim=5, finished=0, pending=0xFFFF)), (2, dict(f1F8=10)),
        (2, dict(f1F8=40)), (3, {}), (4, dict(f1F8=3)), (4, dict(f1F8=33)), (5, dict(pending=8)),
        (5, dict(pending=0xFFFF)), (6, dict(f1F8=-4, ticks=2)), (6, dict(f1F8=0, ticks=1))):
        add(2, substate=sub, **over)
    add(3, substate=0, health=0, owner=2, f39C=2, f39D=1, attackFlag=0x0F)
    for sub, over in (
        (0, dict(health=20, vx=1000, vz=1000, f1F8=10, f218=0)), (0, dict(health=20, vx=80000, vz=80000, f1F8=30, f218=0x400)),
        (0, dict(health=20, vx=1000, vz=-1000, f1F8=10, f218=0x800)), (0, dict(health=0, vx=1000, vz=1000, f1F8=8)),
        (0, dict(health=20, f1F8=666, f318=1)), (1, dict(health=20, f1F8=6, ticks=2, vx=100, vz=100, ground=(20 << 12) + (100 << 12))),
        (1, dict(health=20, f1F8=1, ticks=4, f318=1, anim=4, ground=-1)),
        (1, dict(health=20, f1F8=1, ticks=4, f318=2, anim=21, pending=5, heightRet=2)),
        (1, dict(health=20, f1F8=1, ticks=4, f318=0, anim=12, pending=0xFFFF, heightRet=2)),
        (2, dict(pending=14)), (2, dict(pending=0xFFFF)), (3, dict(f1F0=1, pending=5, heightRet=2)),
        (3, dict(f1F0=0, f1F4=0, pending=5, heightRet=2)), (3, dict(pending=5, heightRet=1)),
        (5, dict(pending=9, heightRet=2)), (5, dict(pending=0xFFFF, heightRet=2)),
        (10, dict(health=0, f1F8=5, ticks=2, f218=0x1000, vx=50, vz=50)), (10, dict(health=0, f1F8=1, ticks=3, ground=-1))):
        add(4, substate=sub, **over)
    for sub, over in ((0, dict(f218=0)), (0, dict(f218=2)), (1, dict(f218=0)), (2, dict(completion=4, vy=0x90000)),
                      (2, dict(completion=0, f1F8=4, ticks=2)), (2, dict(completion=0, f1F8=1, ticks=2))):
        add(5, substate=sub, **over)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    rows = cases(random.Random(0x44BA00))
    with tempfile.TemporaryDirectory(prefix='openspidey-lizman-hit-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-O0',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        payload = f'{len(RANDOM)} ' + ' '.join(map(str, RANDOM)) + '\n'
        payload += '\n'.join(' '.join(str(int(row[name])) for name in FIELDS) for row in rows) + '\n'
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=payload.encode())
    lines = result.decode().splitlines()
    assert len(lines) == len(rows), (len(lines), len(rows), result.decode()[-400:])
    fixture = dict(fields=FIELDS, random=RANDOM,
                   cases=[dict(input=[int(row[name]) for name in FIELDS], **json.loads(line)) for row, line in zip(rows, lines)])
    path = root / 'modern/OpenSpidey.Tests/Fixtures/lizman-hit.json'
    path.write_text(json.dumps(fixture, separators=(',', ':')) + '\n')
    print(f'Captured {len(rows)} CLizMan hit cases.')


if __name__ == '__main__':
    main()
