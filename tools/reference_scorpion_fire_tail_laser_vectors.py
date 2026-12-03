"""Capture whole PC CScorpion::FireTailLaser (0x487230) and its aim helper 0x487100.

Neutralize, GetVecFromMagDir and the CVector math run unchanged. Allocation, LookAt,
animation, speech, the ground query, the tail hook, the zone line, object collision,
the player hit, handle traffic and the beam updater are transport. The real rcossin
layout is cos at 0x610C48 and sin at 0x610C4A.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


FIELDS = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'sweep', 'baseX', 'baseY', 'baseZ',
          'stepX', 'stepY', 'stepZ', 'updates', 'kind', 'angleY', 'finished', 'crawling', 'groundY',
          'playerX', 'playerY', 'playerZ', 'px', 'py', 'pz', 'hookX', 'hookY', 'hookZ', 'lineItem', 'lineX', 'lineY',
          'lineZ', 'hitsPlayer', 'cachedJonah', 'hasJonah', 'targetPointer', 'targetValidation', 'laserPointer',
          'laserValid', 'laserValidation', 'laserAlloc', 'lookAlloc', 'roll', 'quip', 'beamLife',
          'c0', 'c1', 'c2', 'c3', 'c4', 'c5', 'c6', 'c7', 'c8', 'c9', 'c10', 'c11']

HARNESS = r'''
#include "original_executable.h"
#include <cassert>
#include <cmath>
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
alignas(4)unsigned char actor[0xC28],player[0xF20],jonah[0x80],middle[0x80],effect[0x80],block[0x40];
void*playerVt[8];
std::vector<std::vector<long long>>events;
int identity(void*p){if(p==player)return 1;if(p==jonah)return 2;if(p==actor)return 5;if(p==effect)return 6;return p?9:0;}
std::vector<long long>snapshot(){void*beam=at<void*>(actor,0x3F0);bool live=beam==effect;
 std::vector<long long>v={at<int>(actor,0x31C),at<int>(actor,0x320),(long long)at<unsigned>(actor,0x288),(long long)at<unsigned>(actor,0x2A8),
  at<int>(actor,0x60),at<int>(actor,0x64),at<int>(actor,0x68),at<int>(actor,0x388),at<int>(actor,0x38C),at<int>(actor,0x390),at<int>(actor,0x394),
  at<int>(actor,0x398),at<int>(actor,0x39C),at<int>(actor,0x3A0),at<int>(actor,0xC10),at<int>(actor,0xBF8),identity(at<void*>(actor,0xBEC)),
  identity(at<void*>(actor,0xBF0)),(long long)at<unsigned>(actor,0xBF4),identity(beam),(long long)at<unsigned>(actor,0x3F4),live?at<int>(effect,0x60):0};
 for(int i=0;i<12;i++)v.push_back(live?at<unsigned char>(effect,0x4C+i):0);return v;}
void event(int kind,std::initializer_list<long long>args={}){std::vector<long long>v={kind};v.insert(v.end(),args);auto s=snapshot();v.insert(v.end(),s.begin(),s.end());events.push_back(std::move(v));}
void*allocateLook(unsigned n){if(!input[lookAlloc]){event(2,{n});return nullptr;}return block;}
void*__attribute__((thiscall))lookAt(void*,void*baddy,void*body,int*point,int mask,int rate,int tolerance){assert(baddy==actor);event(3,{identity(body),point?1:0,0,0,0,mask,rate,tolerance});return block;}
void __attribute__((thiscall))run(void*p,int clip,int from,int to){assert(p==actor);event(5,{clip,from,to});}
int rnd(int bound){event(1,{bound,input[roll]});return (int)input[roll];}
unsigned char speech(int bank,int slot,int*pos,int priority){assert(pos==(int*)(actor+8));event(8,{bank,slot,priority});return 1;}
void __attribute__((thiscall))cycle(void*p,int clip,int direction){assert(p==actor);event(6,{clip,(signed char)direction});}
int ground(int*pos,int above,int below,int flags){event(40,{pos[0],pos[1],pos[2],above,below,flags});return (int)input[groundY];}
void hookPos(int*out,void*body,short*ang){assert(body==actor&&ang[0]==0&&ang[1]==0&&ang[2]==0&&ang[3]==23);event(41);out[0]=(int)input[hookX];out[1]=(int)input[hookY];out[2]=(int)input[hookZ];}
void lineToItem(int*line,int mode){assert(mode==1);event(29,{line[0],line[1],line[2],line[3],line[4],line[5]});
 void*item=input[lineItem]==1?player:input[lineItem]==2?jonah:input[lineItem]==5?actor:nullptr;
 *reinterpret_cast<void**>((unsigned char*)line+0x68)=item;at<int>(line,0x6C)=(int)input[lineX];at<int>(line,0x70)=(int)input[lineY];at<int>(line,0x74)=(int)input[lineZ];}
void*collide(int*start,int*end,void*body,void*ignore){assert(body==player&&ignore==nullptr);event(43,{start[0],start[1],start[2],end[0],end[1],end[2]});return input[hitsPlayer]?player:nullptr;}
void __attribute__((thiscall))hit(void*self,unsigned char*info){assert(self==player);event(44,{info[0],at<int>(info,4),at<unsigned short>(info,8),at<int>(info,12),at<int>(info,16),at<int>(info,20)});}
unsigned long long makeHandle(void*p){event(30,{identity(p)});return p?((unsigned long long)0x9999<<32)|(unsigned)p:0;}
void*recover(void*handle){assert(handle==actor+0x3F0);event(11);if(!input[laserValid]){at<void*>(handle,0)=nullptr;return nullptr;}return at<void*>(handle,0);}
void*allocateLaser(unsigned n){if(!input[laserAlloc]){event(2,{n});return nullptr;}std::memset(effect,0,sizeof effect);return effect;}
void __attribute__((thiscall))beamCtor(void*self){assert(self==effect);event(39);}
void sound(unsigned code,int*pos,int pitch){assert(pos==(int*)(actor+8));event(7,{code,pitch});}
void __attribute__((thiscall))update(void*self,int*from,int*to,int flag){event(42,{identity(self),from[0],from[1],from[2],to[0],to[1],to[2],flag});}
void diagnostic(int condition,const char*){if((condition&255)==0)event(25,{1});}
void numbers(const std::vector<long long>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 for(int i=0;i<4096;i++){mem<short>(0x610C48+4*i)=(short)(std::cos(i*0.001536096911877394)*4096);mem<short>(0x610C4A+4*i)=(short)(std::sin(i*0.001536096911877394)*4096);}
 playerVt[3]=(void*)&hit;
 patch(0x455390,(void*)&allocateLook);patch(0x401180,(void*)&lookAt);patch(0x460C10,(void*)&run);patch(0x4E5DA0,(void*)&rnd);patch(0x479D30,(void*)&speech);
 patch(0x460D00,(void*)&cycle);patch(0x4E6840,(void*)&ground);patch(0x453EE0,(void*)&hookPos);patch(0x4549A0,(void*)&lineToItem);patch(0x4E6470,(void*)&collide);
 patch(0x458360,(void*)&makeHandle);patch(0x4583F0,(void*)&recover);patch(0x4088A0,(void*)&allocateLaser);patch(0x408B10,(void*)&beamCtor);
 patch(0x471EA0,(void*)&sound);patch(0x48A350,(void*)&update);patch(0x4015B0,(void*)&diagnostic);
 stripSeh(0x487100,0x487730);
 while(std::cin>>input[0]){for(int i=1;i<FieldCount;i++)std::cin>>input[i];
  std::memset(actor,0,sizeof(actor));std::memset(player,0,sizeof(player));std::memset(jonah,0,sizeof(jonah));std::memset(middle,0,sizeof(middle));std::memset(effect,0,sizeof(effect));events.clear();
  at<void*>(player,0)=playerVt;at<int>(player,8)=(int)input[playerX];at<int>(player,12)=(int)input[playerY];at<int>(player,16)=(int)input[playerZ];at<unsigned char>(player,0xAD4)=(unsigned char)input[crawling];
  at<unsigned short>(jonah,0x38)=316;at<unsigned short>(middle,0x38)=304;at<void*>(middle,0x20)=jonah;
  mem<void*>(0x6A9038)=player;mem<void*>(0x56E990)=input[hasJonah]?middle:nullptr;
  at<int>(actor,0x31C)=(int)input[state];at<int>(actor,0x320)=(int)input[substate];at<unsigned>(actor,0x288)=(unsigned)input[completion];at<unsigned>(actor,0x2A8)=(unsigned)input[behavior];
  at<int>(actor,0x60)=(int)input[vx];at<int>(actor,0x64)=(int)input[vy];at<int>(actor,0x68)=(int)input[vz];at<short>(actor,0x16)=(short)input[angleY];at<unsigned char>(actor,0x142)=(unsigned char)input[finished];
  at<int>(actor,8)=(int)input[px];at<int>(actor,12)=(int)input[py];at<int>(actor,16)=(int)input[pz];
  at<int>(actor,0x388)=(int)input[sweep];at<int>(actor,0x38C)=(int)input[baseX];at<int>(actor,0x390)=(int)input[baseY];at<int>(actor,0x394)=(int)input[baseZ];
  at<int>(actor,0x398)=(int)input[stepX];at<int>(actor,0x39C)=(int)input[stepY];at<int>(actor,0x3A0)=(int)input[stepZ];
  at<int>(actor,0xC10)=(int)input[updates];at<int>(actor,0xBF8)=(int)input[kind];at<int>(actor,0xC20)=(int)input[quip];
  at<void*>(actor,0xBEC)=input[cachedJonah]?jonah:nullptr;at<void*>(actor,0xBF0)=input[targetPointer]?jonah:nullptr;at<unsigned>(actor,0xBF4)=(unsigned)input[targetValidation];
  if(input[laserPointer]){at<void*>(actor,0x3F0)=effect;at<int>(effect,0x60)=(int)input[beamLife];for(int i=0;i<12;i++)at<unsigned char>(effect,0x4C+i)=(unsigned char)input[c0+i];}
  at<unsigned>(actor,0x3F4)=(unsigned)input[laserValidation];
  reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x487230)(actor);
  std::cout<<"{\"snapshot\":";numbers(snapshot());std::cout<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}std::cout<<"]}\n";
 }
}
'''

S = 1 << 12
SNAP = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'sweep', 'baseX', 'baseY', 'baseZ', 'stepX', 'stepY', 'stepZ',
        'updates', 'kind', 'jonah', 'target', 'targetValidation', 'laser', 'laserValidation', 'life',
        'c0', 'c1', 'c2', 'c3', 'c4', 'c5', 'c6', 'c7', 'c8', 'c9', 'c10', 'c11']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = []

    def add(**changes):
        values = dict.fromkeys(FIELDS, 0)
        values.update(state=6, completion=0, behavior=0xFFFFFFFF, vx=5, vy=6, vz=7, updates=9, kind=4, angleY=300,
                      playerX=-1000 * S, playerY=-31 * S, playerZ=900 * S, px=-1735 * S, py=-31 * S, pz=443 * S,
                      hookX=-1735 * S, hookY=-20 * S, hookZ=443 * S, lineX=123456, lineY=-654321, lineZ=111111,
                      groundY=-1, targetValidation=0x1234, laserValidation=0x55AA, laserValid=1, laserAlloc=1, lookAlloc=1,
                      beamLife=7, baseX=-1000 * S, baseY=-31 * S - 819200, baseZ=900 * S, stepY=27306)
        for index in range(12):
            values[f'c{index}'] = index + 1
        values.update(changes)
        cases.append(dict(input=values))

    for substate in (-1, 4, 5, 6, 100, 2147483647, -2147483648):
        add(substate=substate, sweep=3, quip=5, roll=1)
    for look in (0, 1):
        add(substate=0, lookAlloc=look)
        add(substate=0, lookAlloc=look, state=2, behavior=0x48000004, vx=-1, vy=0, vz=8)
    for completion in (0, 1, 2, 3, 0x102, 0xFFFFFFFF):
        for roll in (0, 1, 2):
            for quip in (0, 5):
                add(substate=1, completion=completion, roll=roll, quip=quip)
    for finished in (0, 1, 255):
        for crawling in (0, 1):
            for ground in (-1, 0, 100, 2147483647, -100):
                for yaw in (0, 300, 1000, -900, 32767, -32768):
                    add(substate=2, finished=finished, crawling=crawling, groundY=ground, angleY=yaw)
    for sweep in (61, 62, 100, 2147483647):
        add(substate=3, sweep=sweep)
    beams = ((0, 1, 1), (0, 1, 0), (1, 1, 0), (1, 0, 1), (1, 0, 0))
    jonahs = ((0, 0), (0, 1), (1, 0))
    for sweep in (-1, 0, 1, 30, 60):
        for line in (0, 1, 2, 5):
            for hits in (0, 1):
                for cached, present in jonahs:
                    for pointer, valid, alloc in beams:
                        add(substate=3, sweep=sweep, lineItem=line, hitsPlayer=hits, cachedJonah=cached, hasJonah=present,
                            laserPointer=pointer, laserValid=valid, laserAlloc=alloc)
    for sweep, step in ((0, (100, -50, 7)), (60, (100, -50, 7)), (1, (0, 0, 30))):
        for hits in (0, 1):
            for line in (0, 1):
                add(substate=3, sweep=sweep, baseX=1000 * S, baseY=2000 * S, baseZ=3000 * S, stepX=step[0], stepY=step[1], stepZ=step[2],
                    hitsPlayer=hits, lineItem=line, playerX=500 * S, playerY=10 * S, playerZ=-200 * S, hookX=0, hookY=0, hookZ=0)
    rows = [[case['input'][name] for name in FIELDS] for case in cases]
    with tempfile.TemporaryDirectory(prefix='openspidey-scorpion-laser-') as folder:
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
    (root / 'modern/OpenSpidey.Tests/Fixtures/scorpion-fire-tail-laser.json').write_text(json.dumps(cases, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} whole PC FireTailLaser calls.')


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

    silent = find(substate=-1, sweep=3)
    require(silent['expected']['events'] == [] and value(silent, 'substate') == -1 and value(silent, 'sweep') == 3,
            'An unknown substate returns without a diagnostic.')
    armed = find(substate=0, lookAlloc=1, state=6, behavior=0xFFFFFFFF)
    look = armed['expected']['events'][0]
    require(kinds(armed) == [3] and look[1:9] == [1, 0, 0, 0, 0, 2, 50, 170] and look[13:16] == [0, 0, 0]
            and look[12] == 0xB7FFFFFB and value(armed, 'substate') == 1,
            'Substate 0 neutralizes, then looks at the player with mask 2, rate 50 and tolerance 170.')
    rejected = find(substate=0, lookAlloc=0, state=6, behavior=0xFFFFFFFF)
    require(kinds(rejected) == [2] and rejected['expected']['events'][0][1] == 64 and value(rejected, 'substate') == 1,
            'A rejected 64-byte LookAt allocation still advances the substate.')
    waiting = find(substate=1, completion=1, roll=0, quip=0)
    require(waiting['expected']['events'] == [] and value(waiting, 'completion') == 1 and value(waiting, 'substate') == 1,
            'Substate 1 waits until completion bit 2 is set.')
    spoken = find(substate=1, completion=2, roll=0, quip=0)
    require(kinds(spoken) == [5, 1, 8] and spoken['expected']['events'][0][1:4] == [16, 0, -1]
            and spoken['expected']['events'][1][1:3] == [3, 0] and spoken['expected']['events'][2][1:4] == [14, 0, 0]
            and value(spoken, 'completion') == 0 and value(spoken, 'substate') == 2,
            'Substate 1 clears bit 2, runs clip 16 and speaks bank 14 only for roll 0 with no suppression.')
    quiet = find(substate=1, completion=2, roll=1, quip=0)
    held = find(substate=1, completion=2, roll=0, quip=5)
    require(kinds(quiet) == [5, 1] and kinds(held) == [5, 1], 'A nonzero roll or a live quip suppression skips the speech.')
    high = find(substate=1, completion=0x102, roll=0, quip=0)
    require(value(high, 'completion') == 0x100, 'Clearing completion bit 2 preserves the higher bits.')
    idle = find(substate=2, finished=0, crawling=0, groundY=100, angleY=0)
    require(idle['expected']['events'] == [] and value(idle, 'substate') == 2, 'Substate 2 waits for the animation to finish.')
    aimed = find(substate=2, finished=1, crawling=0, groundY=100, angleY=0)
    other = find(substate=2, finished=1, crawling=0, groundY=100, angleY=1000)
    ground = aimed['expected']['events'][1]
    require(kinds(aimed) == [6, 40] and aimed['expected']['events'][0][1:3] == [17, 1]
            and ground[1:7] == [-1000 * S, -31 * S, 900 * S, 300, 300, 0]
            and value(aimed, 'sweep') == 0 and value(aimed, 'baseX') == -1000 * S and value(aimed, 'baseZ') == 900 * S
            and value(aimed, 'baseY') == 100 - 819200 and value(aimed, 'stepX') == 0 and value(aimed, 'stepZ') == 0
            and value(aimed, 'stepY') == 27306 and value(aimed, 'substate') == 3
            and [value(aimed, name) for name in ('baseX', 'baseY', 'baseZ', 'stepX', 'stepY', 'stepZ')]
            == [value(other, name) for name in ('baseX', 'baseY', 'baseZ', 'stepX', 'stepY', 'stepZ')],
            'The finished aim plants 200 units under the ground Y and steps that offset by 30; yaw does not move it.')
    crawling = find(substate=2, finished=1, crawling=1, groundY=100, angleY=0)
    require(kinds(crawling) == [6] and value(crawling, 'baseY') == -31 * S - 819200,
            'A crawling player keeps the captured Y and skips the ground query.')
    expired = find(substate=3, sweep=61)
    wrapped = find(substate=3, sweep=2147483647)
    require(expired['expected']['events'] == [] and value(expired, 'state') == 2 and value(expired, 'substate') == 0
            and value(expired, 'sweep') == 62 and value(wrapped, 'sweep') == -2147483648,
            'A consumed counter above 60 leaves for state 2 without firing, and the increment wraps.')
    fired = find(substate=3, sweep=0, lineItem=0, hitsPlayer=0, cachedJonah=0, hasJonah=0, laserPointer=0, laserValid=1, laserAlloc=1,
                 baseX=-1000 * S)
    require(kinds(fired) == [41, 29, 43, 11, 39, 30, 7, 42] and fired['expected']['events'][5][1] == 6
            and fired['expected']['events'][6][1:3] == [0x80B8, 0] and fired['expected']['events'][7][1] == 6
            and fired['expected']['events'][7][8] == 0 and value(fired, 'state') == 6 and value(fired, 'sweep') == 1
            and value(fired, 'life') == 380 and [value(fired, f'c{i}') for i in range(12)] == [128, 128, 0, 255, 255, 128, 128, 128, 0, 255, 255, 255],
            'The first sweep frame creates the beam, plays 0x80B8 and updates it with the tint bytes.')
    struck = find(substate=3, sweep=0, lineItem=1, hitsPlayer=0, cachedJonah=0, hasJonah=0, laserPointer=0, laserValid=1, laserAlloc=1,
                  baseX=-1000 * S)
    require(struck['expected']['events'][2][4:7] == [123456, -654321, 111111] and struck['expected']['events'][-1][5:8] == [123456, -654321, 111111]
            and struck['expected']['events'][-1][8] == 1 and value(struck, 'state') == 6,
            'A player line hit rewrites the beam end and does not by itself leave the attack.')
    damaged = find(substate=3, sweep=0, lineItem=0, hitsPlayer=1, cachedJonah=0, hasJonah=1, laserPointer=1, laserValid=1, laserAlloc=0,
                   baseX=-1000 * S)
    damage_events = damaged['expected']['events']
    require(kinds(damaged) == [41, 29, 43, 44, 30, 11, 42] and damage_events[3][1:7] == [6, 15, 20, 0, 0, 0]
            and damage_events[3][1 + 6 + SNAP.index('updates')] == 9 and damage_events[4][1] == 2
            and damage_events[4][2 + SNAP.index('jonah')] == 2 and damage_events[4][2 + SNAP.index('kind')] == 4
            and damage_events[4][2 + SNAP.index('state')] == 6 and damage_events[5][1 + SNAP.index('state')] == 2
            and damage_events[5][1 + SNAP.index('kind')] == 1 and damage_events[5][1 + SNAP.index('updates')] == 0
            and value(damaged, 'target') == 2 and value(damaged, 'targetValidation') == 0x9999 and value(damaged, 'life') == 7
            and 7 not in kinds(damaged),
            'A collision damages the player, retargets Jonah and keeps a recovered beam.')
    missing = find(substate=3, sweep=0, lineItem=0, hitsPlayer=1, cachedJonah=0, hasJonah=0, laserPointer=0, laserValid=1, laserAlloc=0,
                   baseX=-1000 * S)
    handles = [event for event in missing['expected']['events'] if event[0] == 30]
    require(len(handles) == 1 and handles[0][1] == 0 and value(missing, 'state') == 2 and value(missing, 'kind') == 4
            and value(missing, 'jonah') == 0,
            'A hit with no Jonah still leaves for state 2 and the only new handle is the rejected beam.')
    kept = find(substate=3, sweep=0, lineItem=0, hitsPlayer=0, cachedJonah=0, hasJonah=0, laserPointer=1, laserValid=1, laserAlloc=0,
                baseX=-1000 * S)
    require(7 not in kinds(kept) and 39 not in kinds(kept) and value(kept, 'life') == 7 and value(kept, 'c0') == 1
            and value(kept, 'laserValidation') == 0x55AA,
            'A valid beam is updated in place and is not recreated.')
    failed = find(substate=3, sweep=0, lineItem=0, hitsPlayer=0, cachedJonah=0, hasJonah=0, laserPointer=0, laserValid=1, laserAlloc=0,
                  baseX=-1000 * S)
    require(kinds(failed).count(2) == 1 and failed['expected']['events'][kinds(failed).index(2)][1] == 100
            and value(failed, 'laser') == 0 and value(failed, 'laserValidation') == 0 and value(failed, 'life') == 0
            and failed['expected']['events'][-1][1] == 0 and 7 in kinds(failed),
            'A rejected 100-byte beam still stores a zero handle, plays the sound and updates a null effect.')


if __name__ == '__main__':
    main()
