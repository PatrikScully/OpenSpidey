"""Capture CLizMan::ChasePlayer, AttackPlayer and ShootPlayer from SpideyPC.exe."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

FIELDS = ['mode', 'sub', 'health', 'f218', 'f2A8', 'f340', 'f1F8', 'f310', 'f324', 'f378', 'f230', 'f29C', 'f1F0',
          'f1F4', 'f39C', 'f39D', 'f39E', 'f39F', 'f391', 'f3A1', 'px', 'py', 'pz', 'angX', 'angY', 'angZ', 'vx', 'vy',
          'vz', 'ax', 'ay', 'az', 'lx', 'ly', 'lz', 'avx', 'avy', 'avz', 'aax', 'aay', 'aaz', 'anim', 'frame',
          'finished', 'pending', 'playerX', 'playerY', 'playerZ', 'playerHealth', 'playerUnavailable', 'playerDead',
          'playerAnim', 'playerAction', 'playerDist', 'completion', 'moveFlags', 'word0', 'word1', 'cacheDist',
          'cacheClock', 'attackClock', 'totalTime', 'elapsed', 'ground', 'path0', 'path1', 'path2', 'path3', 'add0',
          'add1', 'add2', 'add3', 'los0', 'los1', 'scan', 'tx', 'ty', 'tz', 'grab', 'hx', 'hy', 'hz', 'global',
          'attackFlag', 'shooter', 'ox', 'oy', 'oz', 'ohealth', 'ostate', 'osub', 'o29C', 'ocombat', 'o390', 'ocache',
          'oclock', 'seed', 'f3AC', 'wx', 'wy', 'wz']
RANDOM = [5, 2, 7, 1, 0, 3, 9, 4, 6, 8, 1, 1, 0, 2, 3, 5]
assert len(FIELDS) == 101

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
alignas(4) unsigned char liz[0x400],other[0x400],player[0x1200],dummy[0x100],arr[0x300];
int*I(void*b,int o){return(int*)((unsigned char*)b+o);} short*S(void*b,int o){return(short*)((unsigned char*)b+o);}
std::vector<std::string> events;std::vector<int> R;
int paths[4],adds[4],loss[2],pathUsed,addUsed,losUsed,used,seed,ground,scan,tx,ty,tz,grab,hx,hy,hz;
void* lv[8];void* pv[8];
void L(const std::string&s){events.push_back(s);}
void TC neutralize(void*self){L("N");*I(self,0x6C)=*I(self,0x70)=*I(self,0x74)=0;*I(self,0x60)=*I(self,0x64)=*I(self,0x68)=0;
 *S(self,136)=*S(self,138)=*S(self,140)=0;*S(self,142)=*S(self,144)=*S(self,146)=0;*I(self,0x27C)=*I(self,0x280)=*I(self,0x284)=0;
 *I(self,0x2A8)&=(int)0xB7FFFFFB;}
void* classNew(unsigned){return dummy;}
void* TC lookAt(void*self,void*owner,void*,int*,int mask,int rate,int tol){L("L"+std::to_string(mask)+","+std::to_string(rate)+","+std::to_string(tol));if(owner)*I(owner,0x288)&=~mask;return self;}
void* TC moveTo(void*self,void*owner,int*data,int mask){L("M"+std::to_string(data[0])+","+std::to_string(data[1])+","+std::to_string(data[2])+","+std::to_string(data[3])+","+std::to_string(data[4])+","+std::to_string(data[5])+","+std::to_string(mask));*I(owner,0x288)&=~mask;return self;}
void* TC monitor(void*self,void*owner,int start,unsigned mask,int frames,unsigned done){L("K"+std::to_string(start)+","+std::to_string(mask)+","+std::to_string(frames)+","+std::to_string(done));*I(owner,0x288)&=~done;return self;}
void TC runAnim(void*self,int anim,int,int){L("A"+std::to_string(anim));*(unsigned short*)((unsigned char*)self+0x12A)=(unsigned short)anim;*S(self,0x128)=0;((unsigned char*)self)[0x142]=0;}
void TC cycle(void*self,int anim,int){L("C"+std::to_string(anim));auto*id=(unsigned short*)((unsigned char*)self+0x12A);if(*id!=(unsigned short)anim){*id=(unsigned short)anim;*S(self,0x128)=0;}((unsigned char*)self)[0x142]=0;}
int rnd(int n){int v=R[(seed+used++)%(int)R.size()];return n>0?v%n:0;}
int sfx(unsigned id,int*pos,int){int x=pos?pos[0]:0,y=pos?pos[1]:0,z=pos?pos[2]:0;L("S"+std::to_string(id)+","+std::to_string(x)+","+std::to_string(y)+","+std::to_string(z));return 1;}
int TC pathCheck(void*,int*from,int*to,int*,int){int r=paths[pathUsed<4?pathUsed:3];if(pathUsed<4)pathUsed++;L("P"+std::to_string(from[0])+","+std::to_string(from[1])+","+std::to_string(from[2])+","+std::to_string(to[0])+","+std::to_string(to[1])+","+std::to_string(to[2])+","+std::to_string(r));return r;}
int TC addPoint(void*,int*p,unsigned lim){int r=adds[addUsed<4?addUsed:3];if(addUsed<4)addUsed++;L("C"+std::to_string(p[0])+","+std::to_string(p[1])+","+std::to_string(p[2])+","+std::to_string(lim)+","+std::to_string(r));return r;}
int lineOfSight(int*,int*,int*,int){int r=loss[losUsed<2?losUsed:1];if(losUsed<2)losUsed++;L("V"+std::to_string(r));return r;}
int groundH(int*,int above,int below,void*){L("g"+std::to_string(above)+":"+std::to_string(below));return ground;}
int TC scanNodes(void*){L("Q"+std::to_string(scan));return scan;}
int* getPos(int*out,int node){L("T"+std::to_string(node)+","+std::to_string(tx)+","+std::to_string(ty)+","+std::to_string(tz));out[0]=tx;out[1]=ty;out[2]=tz;return out;}
void* memNew(unsigned,int,int,void*,bool){return arr;}
void memDelete(void*){}
void TC signal(void*){L("Sig");}
int TC tryGrab(void*,int*contact,int*direction){L("G"+std::to_string(contact[0])+","+std::to_string(contact[1])+","+std::to_string(contact[2])+","+std::to_string(direction[0])+","+std::to_string(direction[1])+","+std::to_string(direction[2]));return grab;}
void hook(int*out,void*,int part){out[0]=hx;out[1]=hy;out[2]=hz;L("Hk"+std::to_string(part)+","+std::to_string(hx)+","+std::to_string(hy)+","+std::to_string(hz));}
void* TC spit(void*,int*pos,short*ang,int speed,int param){L("F"+std::to_string(pos[0])+","+std::to_string(pos[1])+","+std::to_string(pos[2])+","+std::to_string((int)ang[0])+","+std::to_string((int)ang[1])+","+std::to_string((int)ang[2])+","+std::to_string(speed)+","+std::to_string(param));return dummy;}
void TC playerHit(void*,unsigned char*info){L("H"+std::to_string(info[0])+","+std::to_string(*reinterpret_cast<int*>(info+4))+","+std::to_string(*reinterpret_cast<short*>(info+8)));}
void pose(void*actor){for(int i=0;i<3;i++){((unsigned char*)actor)[0x78+i]=1;((unsigned char*)actor)[(0x7E)+i]=1;}}
int ident(void*p){return p==nullptr?0:p==liz?1:p==other?2:3;}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
for(int i=0;i<4096;i++){double a=i*0.001536096911877394;*(short*)(0x610C48+i*4)=(short)(sin(a)*4096);*(short*)(0x610C4A+i*4)=(short)(cos(a)*4096);}
patch(0x4015B0,(void*)nullsub);patch(0x4040E0,(void*)neutralize);patch(0x455390,(void*)classNew);patch(0x401180,(void*)lookAt);
patch(0x4018D0,(void*)moveTo);patch(0x401C40,(void*)monitor);patch(0x460C10,(void*)runAnim);patch(0x460D00,(void*)cycle);
patch(0x4E5DA0,(void*)rnd);patch(0x471EA0,(void*)sfx);patch(0x403310,(void*)pathCheck);patch(0x403350,(void*)pathCheck);
patch(0x4048F0,(void*)addPoint);patch(0x4E67A0,(void*)lineOfSight);patch(0x4E6840,(void*)groundH);patch(0x44F190,(void*)scanNodes);
patch(0x4E3940,(void*)getPos);patch(0x4581A0,(void*)memNew);patch(0x458210,(void*)memDelete);patch(0x403230,(void*)signal);
patch(0x4BE3E0,(void*)tryGrab);patch(0x453D60,(void*)hook);patch(0x451B80,(void*)spit);
lv[5]=(void*)0x404650;pv[3]=(void*)playerHit;*(void**)0x6A9038=player;
strip(0x44BC70,0x44BC70+0x994);strip(0x44CD70,0x44CD70+0x6F8);strip(0x44D610,0x44D610+0x472);strip(0x44AFC0,0x44AFC0+0x23A);
strip(0x44AE80,0x44AE80+0xEB);strip(0x404B60,0x404B60+0xDD);strip(0x44FD40,0x44FD40+0x29A);strip(0x44F2E0,0x44F2E0+0x13F);
strip(0x404650,0x404650+0xAA);strip(0x404510,0x404510+0x133);strip(0x404170,0x404170+0x4E);
int nr;std::cin>>nr;R.resize(nr);for(int&v:R)std::cin>>v;
int f[101];
while(std::cin>>f[0]){for(int i=1;i<101;i++)std::cin>>f[i];
 memset(liz,0,sizeof liz);memset(other,0,sizeof other);memset(player,0,sizeof player);memset(arr,0,sizeof arr);events.clear();
 pathUsed=addUsed=losUsed=used=0;seed=f[96];ground=f[63];scan=f[74];tx=f[75];ty=f[76];tz=f[77];grab=f[78];hx=f[79];hy=f[80];hz=f[81];
 paths[0]=f[64];paths[1]=f[65];paths[2]=f[66];paths[3]=f[67];adds[0]=f[68];adds[1]=f[69];adds[2]=f[70];adds[3]=f[71];loss[0]=f[72];loss[1]=f[73];
 *(void**)liz=lv;*(void**)other=lv;*(void**)player=pv;pose(liz);pose(other);
 *S(liz,0xE2)=f[2];*I(liz,0x31C)=3;*I(liz,0x320)=f[1];*I(liz,0x218)=f[3];*I(liz,0x2A8)=f[4];*I(liz,0x340)=f[5];*I(liz,0x1F8)=f[6];
 *I(liz,0x310)=f[7];*I(liz,0x324)=f[8];*I(liz,0x378)=f[9];*I(liz,0x230)=f[10];*I(liz,0x29C)=f[11];*I(liz,0x1F0)=f[12];*I(liz,0x1F4)=f[13];
 liz[0x39C]=f[14];liz[0x39D]=f[15];liz[0x39E]=f[16];liz[0x39F]=f[17];liz[0x391]=f[18];liz[0x3A1]=f[19];
 *I(liz,8)=f[20];*I(liz,12)=f[21];*I(liz,16)=f[22];*S(liz,0x14)=f[23];*S(liz,0x16)=f[24];*S(liz,0x18)=f[25];
 *I(liz,0x60)=f[26];*I(liz,0x64)=f[27];*I(liz,0x68)=f[28];*I(liz,0x6C)=f[29];*I(liz,0x70)=f[30];*I(liz,0x74)=f[31];
 *I(liz,0x27C)=f[32];*I(liz,0x280)=f[33];*I(liz,0x284)=f[34];*S(liz,136)=f[35];*S(liz,138)=f[36];*S(liz,140)=f[37];*S(liz,142)=f[38];*S(liz,144)=f[39];*S(liz,146)=f[40];
 *(unsigned short*)(liz+0x12A)=f[41];*S(liz,0x128)=f[42];liz[0x142]=f[43]?1:0;*(short*)0x5FBC0C=(short)f[44];
 *I(player,8)=f[45];*I(player,12)=f[46];*I(player,16)=f[47];*S(player,0xE2)=f[48];player[0x57C]=f[49];
 *(unsigned short*)(player+0x46)=f[50]?0x40:0;*(unsigned short*)(player+0x12A)=f[51];*I(player,0xE1C)=f[52];
 *I(liz,0xE4)=f[53];*I(liz,0x288)=f[54];*I(liz,0x2AC)=f[55];*I(liz,0x294)=f[56];*I(liz,0x298)=f[57];*I(liz,0x204)=f[58];*I(liz,0x208)=f[59];
 *(int*)0x5FCCF4=f[60];*(int*)0x6B4CA8=f[61];*I(liz,0x80)=f[62];*S(liz,0x21E)=100;*I(liz,0x3AC)=f[97];
 int slot=f[12];if(slot<0)slot=0;if(slot>8)slot=8;*I(liz,0x1A8+12*slot)=f[98];*I(liz,0x1A8+12*slot+4)=f[99];*I(liz,0x1A8+12*slot+8)=f[100];
 *I(other,8)=f[85];*I(other,12)=f[86];*I(other,16)=f[87];*S(other,0xE2)=f[88];*I(other,0x31C)=f[89];*I(other,0x320)=f[90];
 *I(other,0x29C)=f[91];*I(other,0x2A8)=f[92];other[0x390]=f[93];*I(other,0x204)=f[94];*I(other,0x208)=f[95];*S(other,0x21E)=100;*I(other,0x294)=0x02020201;
 *(void**)0x682C44=f[82]==0?nullptr:f[82]==1?(void*)liz:(void*)other;*(unsigned char*)0x682B6E=(unsigned char)f[83];
 *(void**)0x682C48=f[84]==0?nullptr:f[84]==1?(void*)liz:(void*)other;
 if(f[0]==0)reinterpret_cast<void(TC*)(void*)>(0x44BC70)(liz);
 else if(f[0]==1)reinterpret_cast<void(TC*)(void*)>(0x44CD70)(liz);
 else reinterpret_cast<void(TC*)(void*)>(0x44D610)(liz);
 int* jump=(int*)*I(liz,0x3B4);
 auto at=[&](int index,int axis){return jump?jump[index*3+axis]:0;};
 std::cout<<"{\"s\":["<<*S(liz,0xE2)<<','<<*I(liz,0x31C)<<','<<*I(liz,0x320)<<','<<*I(liz,0x218)<<','<<*I(liz,0x2A8)<<','<<*I(liz,0x340)<<','<<*I(liz,0x1F8)<<','<<*I(liz,0x310)<<','<<*I(liz,0x324)<<','<<*I(liz,0x378)<<','<<*I(liz,0x230)<<','<<*I(liz,0x29C)<<','<<*I(liz,0x1F0)<<','<<*I(liz,0x1F4)
 <<','<<(int)liz[0x39C]<<','<<(int)liz[0x39D]<<','<<(int)liz[0x39E]<<','<<(int)liz[0x39F]<<','<<(int)liz[0x391]<<','<<(int)liz[0x3A1]<<','<<(int)liz[0x3A2]<<','<<(int)liz[0x3A3]<<','<<*I(liz,0x38C)
 <<','<<*I(liz,8)<<','<<*I(liz,12)<<','<<*I(liz,16)<<','<<*S(liz,0x14)<<','<<*S(liz,0x16)<<','<<*S(liz,0x18)
 <<','<<*I(liz,0x60)<<','<<*I(liz,0x64)<<','<<*I(liz,0x68)<<','<<*I(liz,0x6C)<<','<<*I(liz,0x70)<<','<<*I(liz,0x74)<<','<<*I(liz,0x27C)<<','<<*I(liz,0x280)<<','<<*I(liz,0x284)
 <<','<<*S(liz,136)<<','<<*S(liz,138)<<','<<*S(liz,140)<<','<<*S(liz,142)<<','<<*S(liz,144)<<','<<*S(liz,146)
 <<','<<*(unsigned short*)(liz+0x12A)<<','<<*S(liz,0x128)<<','<<(int)liz[0x142]<<','<<*I(liz,0x288)<<','<<*I(liz,0x2AC)<<','<<*I(liz,0x294)<<','<<*I(liz,0x298)
 <<','<<*I(liz,0x204)<<','<<*I(liz,0x208)<<','<<ident(*(void**)0x682C44)<<','<<(int)*(unsigned char*)0x682B6E<<','<<ident(*(void**)0x682C48)
 <<','<<*I(other,0x31C)<<','<<*I(other,0x320)<<','<<(int)other[0x39C]<<','<<(int)other[0x39D]<<','<<*I(other,0x204)<<','<<*I(other,0x208)<<','<<*I(other,0x380)<<','<<*I(other,0x2A8)
 <<','<<*I(liz,0x2FC)<<','<<*I(liz,0x300)<<','<<*I(liz,0x304)<<','<<at(0,0)<<','<<at(0,1)<<','<<at(0,2)<<','<<at(47,0)<<','<<at(47,1)<<','<<at(47,2)<<','<<(int)player[0x564]
 <<"],\"log\":[";
 for(size_t i=0;i<events.size();i++)std::cout<<(i?",":"")<<'"'<<events[i]<<'"';
 std::cout<<"]}"<<std::endl;}
}
'''


def base():
    row = dict.fromkeys(FIELDS, 0)
    row.update(health=40, playerHealth=100, playerAction=1, word0=0x02020201, attackClock=5000, totalTime=10000,
               elapsed=2, f3AC=0, pending=-1, py=20 << 12, playerY=20 << 12, f29C=(20 << 12) - 0x4000,
               ohealth=40, o29C=(20 << 12) - 0x4000, oy=20 << 12)
    return row


def cases():
    rows = []

    def add(mode, **over):
        owner = over.pop('owner', None)
        row = base()
        row.update(mode=mode, **over)
        if owner is not None:
            row['global'] = owner
        rows.append(row)

    far = dict(px=0, playerX=1000 << 12, pz=0, playerZ=0)
    close = dict(px=0, playerX=80 << 12, pz=0, playerZ=0)
    add(0, **far, f324=0, f3AC=0, ground=-1, playerDist=5000)
    add(0, sub=0, f324=700)
    add(0, sub=1, **close)
    add(0, sub=1, **close, py=(20 << 12) + (300 << 12), f3AC=0, ground=-1, playerDist=5000)
    add(0, sub=1, **far, f3AC=100, scan=7, tx=40 << 12, ty=10 << 12, tz=-20 << 12, ground=(10 << 12), seed=0)
    add(0, sub=1, **far, f3AC=0, ground=(20 << 12) + (100 << 12), playerDist=100, path0=0, add0=1, add1=1, add2=1)
    add(0, sub=1, **far, f3AC=0, ground=-1, playerDist=5000, f1F4=0)
    add(0, sub=1, **far, f3AC=0, ground=-1, playerDist=5000, f29C=(20 << 12) + (400 << 12), f1F4=9, f1F0=1)
    add(0, sub=2, px=0, pz=0, py=20 << 12, wx=400 << 12, wy=20 << 12, wz=0)
    add(0, sub=2, px=10 << 12, pz=0, py=20 << 12, wx=10 << 12, wy=20 << 12, wz=0)
    add(0, sub=3, **close, f39C=1, completion=0)
    add(0, sub=3, completion=1, ground=(20 << 12) + (100 << 12), px=0, playerX=400 << 12)
    add(0, sub=3, completion=1, ground=-1, px=0, playerX=400 << 12)
    add(0, sub=3, f1F8=0, px=0, playerX=500 << 12, f39C=1)
    add(0, sub=3, f1F8=7, f378=4, f39C=1, px=0, playerX=200 << 12, playerUnavailable=0, shooter=0)
    add(0, sub=4, f39C=2, **close)
    add(0, sub=4, f39C=1, **close)
    add(0, sub=20, **close)
    add(0, sub=21, completion=2, seed=3, **far)
    add(0, sub=22, **close, f1F8=0)
    add(0, sub=22, **far, f1F8=40, elapsed=2)
    add(0, sub=22, **far, f1F8=0, shooter=1)
    add(0, sub=22, **far, f1F8=0, f39C=1, shooter=0, playerUnavailable=0, seed=4)
    add(0, sub=1, **close, f29C=0, playerY=400 << 12, py=400 << 12)
    add(0, sub=1, px=0, pz=0, playerX=0, playerZ=200 << 12, ox=0, oz=800 << 12, ostate=3, los0=0,
        f39C=0, playerDist=200, owner=2)
    add(0, sub=1, **far, f3AC=0, ground=(20 << 12), playerDist=100, path0=4, add0=1)
    # Attack.
    add(1, sub=0, playerHealth=0)
    add(1, sub=0, playerHealth=40)
    add(1, sub=2, completion=0)
    add(1, sub=2, completion=2, seed=0)
    add(1, sub=2, completion=2, seed=4)
    add(1, sub=3, anim=17, frame=6, pending=-1, f3A1=0)
    add(1, sub=3, anim=17, frame=9, f3A1=1, pending=5, **far)
    add(1, sub=3, anim=17, frame=2, pending=5, f39E=0, **close)
    add(1, sub=4, f39E=2, **close, seed=1)
    add(1, sub=5, f230=5, elapsed=2, f39E=3)
    add(1, sub=5, f230=1, elapsed=2, f39E=3)
    add(1, sub=6, f1F8=1, elapsed=2)
    add(1, sub=6, f1F8=10, elapsed=2, px=0, pz=0, wx=100 << 12, wz=-40 << 12, wy=5 << 12)
    add(1, sub=8, pending=30, grab=0, playerX=0, playerY=20 << 12, playerZ=0, px=0, py=20 << 12, pz=0, angY=0)
    add(1, sub=8, pending=30, grab=1, playerX=0, playerY=20 << 12, playerZ=0, px=0, py=20 << 12, pz=0, angY=0)
    add(1, sub=8, pending=32)
    add(1, sub=9, playerAnim=153)
    add(1, sub=9, anim=31, frame=15, f391=0, playerHealth=40, f218=0x4000, f1F8=0, pending=5, playerAction=1)
    add(1, sub=9, playerHealth=0)
    add(1, sub=10, pending=-1, anim=13)
    add(1, sub=10, pending=5, anim=13)
    # Shoot.
    add(2, sub=0, anim=8)
    add(2, sub=0, anim=5)
    add(2, sub=0, anim=3)
    add(2, sub=1, completion=0)
    add(2, sub=1, completion=2, seed=0, playerY=30 << 12)
    add(2, sub=2, f230=10, elapsed=2)
    add(2, sub=2, f230=1, elapsed=2)
    add(2, sub=3, frame=10, anim=10)
    add(2, sub=3, frame=26, anim=10, hx=12 << 12, hy=21 << 12, hz=-4 << 12, angY=300,
        playerX=40 << 12, playerY=25 << 12, playerZ=-10 << 12)
    add(2, sub=4, pending=-1, f1F8=2)
    add(2, sub=4, pending=5, f1F8=2, los0=1, path0=0, playerDead=0, **far, seed=0)
    add(2, sub=4, pending=5, f1F8=2, los0=1, path0=0, **close, seed=0)
    add(2, sub=4, pending=5, f1F8=1, f3AC=0, seed=2, **far)
    add(2, sub=4, pending=5, f1F8=1, f3AC=100, scan=4, seed=2, tx=8 << 12, ty=4 << 12, tz=8 << 12, ground=9 << 12, **far)
    add(2, sub=6, pending=-1, anim=9)
    add(2, sub=6, pending=5, anim=9)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    rows = cases()
    with tempfile.TemporaryDirectory(prefix='openspidey-lizman-fight-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-O0',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        payload = f'{len(RANDOM)} ' + ' '.join(map(str, RANDOM)) + '\n'
        payload += '\n'.join(' '.join(str(int(row[name])) for name in FIELDS) for row in rows) + '\n'
        result = subprocess.run([str(binary), str(args.original_exe.resolve())], input=payload.encode(),
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if result.returncode != 0:
            raise SystemExit(result.stderr.decode()[-2000:] or f'harness exited {result.returncode}')
    lines = result.stdout.decode().splitlines()
    assert len(lines) == len(rows), (len(lines), len(rows), result.stdout.decode()[-400:], result.stderr.decode()[-400:])
    fixture = dict(fields=FIELDS, random=RANDOM,
                   cases=[dict(input=[int(row[name]) for name in FIELDS], **json.loads(line)) for row, line in zip(rows, lines)])
    path = root / 'modern/OpenSpidey.Tests/Fixtures/lizman-fight.json'
    path.write_text(json.dumps(fixture, separators=(',', ':')) + '\n')
    print(f'Captured {len(rows)} CLizMan fight cases.')


if __name__ == '__main__':
    main()
