"""Capture whole PC CScorpion::Gloat (0x487740).

Neutralize and RunTimer run unchanged. Sound, animation, target selection and the
diagnostic are transport; the retail diagnostic itself is an empty stub.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


FIELDS = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'signals', 'slide', 'gloat',
          'clip', 'frame', 'finished', 'idle', 'elapsed', 'px', 'py', 'pz']

HARNESS = r'''
#include "original_executable.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <vector>
template<class T>T&at(void*p,unsigned n){return *reinterpret_cast<T*>((unsigned char*)p+n);}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
void stripSeh(unsigned from,unsigned to){for(auto*p=(unsigned char*)from;p<(unsigned char*)to;p++){
 if(!std::memcmp(p,"\x64\xA1\0\0\0\0",6)){std::memcpy(p,"\x31\xC0\x90\x90\x90\x90",6);p+=5;}
 else if(p[0]==0x64&&p[1]==0x89&&(p[2]==0x25||p[2]==0x0D)&&!std::memcmp(p+3,"\0\0\0\0",4)){std::memset(p,0x90,7);p+=6;}}}
enum Field{GENERATED_FIELDS,FieldCount};long long input[FieldCount];
alignas(4)unsigned char actor[0xC28];
std::vector<std::vector<long long>>events;
std::vector<long long>snapshot(){return {at<int>(actor,0x31C),at<int>(actor,0x320),(long long)at<unsigned>(actor,0x288),
 (long long)at<unsigned>(actor,0x2A8),at<int>(actor,0x60),at<int>(actor,0x64),at<int>(actor,0x68),(long long)at<unsigned>(actor,0x218),
 at<int>(actor,0x1F8),at<int>(actor,0xC18),at<unsigned short>(actor,0x12A),at<short>(actor,0x128),at<unsigned char>(actor,0x142),
 at<int>(actor,8),at<int>(actor,12),at<int>(actor,16)};}
void event(int kind,std::initializer_list<long long>args={}){std::vector<long long>v={kind};v.insert(v.end(),args);auto s=snapshot();v.insert(v.end(),s.begin(),s.end());events.push_back(std::move(v));}
void diagnostic(int condition,const char*message){if((condition&255)!=0)return;event(25,{!std::strcmp(message,"Unknown substate!")?1:99});}
void sound(unsigned code,int*pos,int pitch){event(7,{code,pitch,pos[0],pos[1],pos[2]});}
void __attribute__((thiscall))run(void*p,int clip,int from,int to){event(5,{clip,from,to});at<unsigned short>(p,0x12A)=(unsigned short)clip;at<short>(p,0x128)=(short)from;at<unsigned char>(p,0x142)=0;}
void __attribute__((thiscall))cycle(void*p,int clip,int direction){event(6,{clip,(signed char)direction});
 if(at<unsigned short>(p,0x12A)!=(unsigned short)clip){at<unsigned short>(p,0x12A)=(unsigned short)clip;at<short>(p,0x128)=0;}at<unsigned char>(p,0x142)=0;}
void __attribute__((thiscall))determine(void*){event(26);}
void numbers(const std::vector<long long>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 patch(0x4015B0,(void*)&diagnostic);patch(0x471EA0,(void*)&sound);patch(0x460C10,(void*)&run);patch(0x460D00,(void*)&cycle);patch(0x488140,(void*)&determine);
 stripSeh(0x404000,0x404200);
 while(std::cin>>input[0]){for(int i=1;i<FieldCount;i++)std::cin>>input[i];events.clear();std::memset(actor,0,sizeof actor);
  at<int>(actor,0x31C)=(int)input[state];at<int>(actor,0x320)=(int)input[substate];at<unsigned>(actor,0x288)=(unsigned)input[completion];
  at<unsigned>(actor,0x2A8)=(unsigned)input[behavior];at<int>(actor,0x60)=(int)input[vx];at<int>(actor,0x64)=(int)input[vy];at<int>(actor,0x68)=(int)input[vz];
  at<unsigned>(actor,0x218)=(unsigned)input[signals];at<int>(actor,0x1F8)=(int)input[slide];at<int>(actor,0xC18)=(int)input[gloat];
  at<unsigned short>(actor,0x12A)=(unsigned short)input[clip];at<short>(actor,0x128)=(short)input[frame];at<unsigned char>(actor,0x142)=(unsigned char)input[finished];
  at<unsigned>(actor,0x298)=(unsigned)input[idle];at<int>(actor,0x80)=(int)input[elapsed];
  at<int>(actor,8)=(int)input[px];at<int>(actor,12)=(int)input[py];at<int>(actor,16)=(int)input[pz];
  reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x487740)(actor);
  std::cout<<"{\"snapshot\":";numbers(snapshot());std::cout<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}std::cout<<"]}\n";
 }
}
'''

SNAP = ['state', 'substate', 'completion', 'behavior', 'vx', 'vy', 'vz', 'signals', 'slide', 'gloat',
        'clip', 'frame', 'finished', 'px', 'py', 'pz']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = []

    def add(**changes):
        values = dict.fromkeys(FIELDS, 0)
        values.update(state=18, completion=0x11111111, behavior=0xFFFFFFFF, vx=5, vy=6, vz=7, slide=77, gloat=500,
                      clip=4, frame=9, idle=0x102, elapsed=3, px=100, py=200, pz=300)
        values.update(changes)
        cases.append(dict(input=values))

    for substate in (-1, 4, 5, 100, 2147483647, -2147483648):
        add(substate=substate, signals=7)
    add(substate=0, signals=0)
    add(substate=0, signals=0x1000)
    add(substate=0, signals=0x1001, px=11, py=-22, pz=33)
    add(substate=0, signals=0x0FFF)
    add(substate=0, signals=0xFFFFFFFF, behavior=0x48000004, finished=1, clip=99, frame=-3)
    add(substate=1, signals=0)
    add(substate=1, signals=0x1000, behavior=0x01000001, vx=-8, vy=0, vz=4, slide=-5)
    add(substate=2, finished=0, slide=0, elapsed=1, clip=9, frame=4)
    add(substate=2, finished=0, slide=0, elapsed=0, clip=9, frame=4)
    add(substate=2, finished=0, slide=0, elapsed=-1, clip=9, frame=4)
    add(substate=2, finished=0, slide=5, elapsed=3)
    add(substate=2, finished=0, slide=5, elapsed=5)
    add(substate=2, finished=0, slide=1, elapsed=2)
    add(substate=2, finished=0, slide=-2147483648, elapsed=1)
    add(substate=2, finished=0, slide=8, elapsed=0, clip=3, frame=1)
    add(substate=2, finished=1, slide=10, elapsed=3, clip=4, idle=2)
    add(substate=2, finished=1, slide=0, elapsed=1, clip=4, frame=9, idle=2)
    add(substate=2, finished=1, slide=0, elapsed=1, clip=2, frame=9, idle=2)
    add(substate=2, finished=1, slide=0, elapsed=1, clip=4, frame=-1, idle=7)
    add(substate=2, finished=1, slide=0, elapsed=1, clip=4, frame=-32768, idle=0)
    add(substate=2, finished=1, slide=0, elapsed=1, clip=65535, frame=32767, idle=255)
    add(substate=2, finished=2, slide=0, elapsed=1, clip=4, frame=-5, idle=4)
    add(substate=2, finished=1, slide=8, elapsed=8, clip=6, frame=3, idle=6)
    add(substate=2, finished=1, slide=4, elapsed=-2, clip=1, idle=0x1FF)
    add(substate=3, finished=0, gloat=0)
    add(substate=3, finished=0, gloat=500)
    add(substate=3, finished=1, gloat=0, clip=9, idle=2)
    add(substate=3, finished=1, gloat=1, idle=2, clip=9)
    add(substate=3, finished=1, gloat=-1, idle=0, clip=9)
    add(substate=3, finished=1, gloat=500, idle=0x1FF, clip=255)
    add(substate=3, finished=2, gloat=2147483647, idle=8, clip=3, frame=6)
    add(substate=3, finished=1, gloat=-2147483648, idle=0x102, clip=4)
    rows = [[case['input'][name] for name in FIELDS] for case in cases]
    with tempfile.TemporaryDirectory(prefix='openspidey-scorpion-gloat-') as folder:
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
    (root / 'modern/OpenSpidey.Tests/Fixtures/scorpion-gloat.json').write_text(json.dumps(cases, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} whole PC Gloat calls.')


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
            and value(unknown, 'vx') == 5 and value(unknown, 'behavior') == 0xFFFFFFFF, 'An unknown substate only reports the diagnostic.')
    opening = find(substate=0, signals=0)
    sound, taunt = opening['expected']['events']
    require(kinds(opening) == [7, 5] and sound[1] == 0x80A7 and sound[2] == 0 and sound[3:6] == [100, 200, 300]
            and sound[6 + SNAP.index('substate')] == 0 and sound[6 + SNAP.index('vx')] == 5
            and taunt[1:4] == [14, 0, -1] and taunt[4 + SNAP.index('substate')] == 1 and taunt[4 + SNAP.index('vx')] == 0
            and taunt[4 + SNAP.index('slide')] == 0 and value(opening, 'substate') == 2 and value(opening, 'clip') == 14
            and value(opening, 'frame') == 0 and value(opening, 'finished') == 0 and value(opening, 'behavior') == 0xB7FFFFFB
            and value(opening, 'completion') == 0x11111111, 'Substate 0 plays the taunt unless signal 0x1000 is set, and falls through.')
    quiet = find(substate=0, signals=0x1000)
    require(kinds(quiet) == [5] and value(quiet, 'substate') == 2 and value(quiet, 'signals') == 0x1000
            and value(quiet, 'vx') == 0, 'Signal 0x1000 suppresses only the opening sound.')
    held = find(substate=2, finished=1, slide=10, elapsed=3, clip=4, idle=2)
    require(kinds(held) == [6] and held['expected']['events'][0][1:3] == [2, 1] and value(held, 'substate') == 2
            and value(held, 'slide') == 7 and value(held, 'clip') == 2 and value(held, 'frame') == 0
            and value(held, 'vx') == 5, 'A live hold cycles the idle clip and leaves the timer running.')
    release = find(substate=2, finished=1, slide=0, elapsed=1, clip=4, frame=9, idle=2)
    require(kinds(release) == [6, 5] and release['expected']['events'][1][1:4] == [2, 0, -1]
            and value(release, 'substate') == 3 and value(release, 'clip') == 2,
            'A spent hold replays the clip CycleAnim left behind.')
    same = find(substate=2, finished=1, slide=0, elapsed=1, clip=2, frame=9, idle=2)
    require(kinds(same) == [6, 5] and same['expected']['events'][1][1:4] == [2, 9, -1] and value(same, 'frame') == 9,
            'CycleAnim keeps the frame when the idle clip is already current.')
    wrapped = find(substate=2, finished=0, slide=-2147483648, elapsed=1)
    require(kinds(wrapped) == [] and value(wrapped, 'slide') == 2147483647 and value(wrapped, 'substate') == 2,
            'RunTimer keeps a wrapped positive result.')
    leaving = find(substate=3, finished=1, gloat=0, clip=9, idle=2)
    require(kinds(leaving) == [26] and leaving['expected']['events'][0][1 + SNAP.index('state')] == 18
            and value(leaving, 'state') == 2 and value(leaving, 'substate') == 0 and value(leaving, 'clip') == 9,
            'A finished pose with a clear gloat timer selects a target and returns to idle.')
    looping = find(substate=3, finished=1, gloat=500, idle=0x1FF, clip=255)
    require(kinds(looping) == [5] and looping['expected']['events'][0][1:4] == [255, 0, -1]
            and value(looping, 'state') == 18 and value(looping, 'substate') == 3 and value(looping, 'clip') == 255,
            'A nonzero gloat timer replays the idle byte and stays in the pose.')


if __name__ == '__main__':
    main()
