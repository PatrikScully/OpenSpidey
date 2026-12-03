"""Capture whole PC CScorpion::GetTrapped (0x486DA0).

CBaddy::RunTimer (0x402BE0) runs unchanged. Allocation, the state-switch procedure,
animation, Mem_RecoverPointer, the positional sound, CTrapWebEffect::Burst and the
diagnostic sink are transport. The hook count is the real CGPolyLine::mNumSegs load
at trap+0x44+0x3C.
"""
import argparse
import json
from pathlib import Path
import random
import subprocess
import tempfile


FIELDS = ['state', 'substate', 'counter', 'reaction', 'segments', 'struggle', 'trapPointer', 'trapValidation',
          'trapValid', 'hooks', 'behavior', 'signals', 'field310', 'finished', 'frame', 'clip', 'px', 'py', 'pz',
          'bodyFlags', 'completion', 'allocAccepted', 'elapsed']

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
alignas(4)unsigned char actor[0xC28],web[0x80],line[0x40],block[0x40];
std::vector<std::vector<long long>>events;
int identity(void*p){return p==web?4:p?9:0;}
std::vector<long long>snapshot(){return {at<int>(actor,0x31C),at<int>(actor,0x320),at<int>(actor,0x1F8),(long long)at<unsigned>(actor,0x324),
 at<int>(actor,0xBD4),at<int>(actor,0xBD8),identity(at<void*>(actor,0x104)),(long long)at<unsigned>(actor,0x108),
 (long long)at<unsigned>(actor,0x2A8),(long long)at<unsigned>(actor,0x218),at<int>(actor,0x310),
 at<unsigned char>(actor,0x142),at<short>(actor,0x128),at<unsigned short>(actor,0x12A),
 at<int>(actor,8),at<int>(actor,12),at<int>(actor,16),at<unsigned short>(actor,0x46),(long long)at<unsigned>(actor,0x288)};}
void event(int kind,std::initializer_list<long long>args={}){std::vector<long long>v={kind};v.insert(v.end(),args);auto s=snapshot();v.insert(v.end(),s.begin(),s.end());events.push_back(std::move(v));}
void*allocate(unsigned n){if(!input[allocAccepted]){event(2,{n});return nullptr;}return block;}
void*__attribute__((thiscall))stateSwitch(void*p,void*baddy,int code){assert(p==block&&baddy==actor);event(4,{code});return p;}
void __attribute__((thiscall))cycle(void*p,int clip,int direction){assert(p==actor);event(6,{clip,(signed char)direction});}
void __attribute__((thiscall))run(void*p,int clip,int from,int to){assert(p==actor);event(5,{clip,from,to});}
void*recover(void*handle){assert(handle==actor+0x104);event(11);if(!input[trapValid]){at<void*>(handle,0)=nullptr;return nullptr;}return at<void*>(handle,0);}
void sound(unsigned code,int*position,int pitch){assert(position==(int*)(actor+8));event(7,{code,pitch});}
void __attribute__((thiscall))burst(void*p){event(12,{identity(p)});}
void diagnostic(int condition,const char*message){if((condition&255)!=0)return;assert(!std::strcmp(message,"Unknown substate!"));event(25,{1});}
void numbers(const std::vector<long long>&v){std::cout<<'[';for(unsigned i=0;i<v.size();i++){if(i)std::cout<<',';std::cout<<v[i];}std::cout<<']';}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
 patch(0x455390,(void*)&allocate);patch(0x401E60,(void*)&stateSwitch);patch(0x460D00,(void*)&cycle);patch(0x460C10,(void*)&run);
 patch(0x4583F0,(void*)&recover);patch(0x471EA0,(void*)&sound);patch(0x4F8600,(void*)&burst);patch(0x4015B0,(void*)&diagnostic);
 stripSeh(0x486DA0,0x487087);
 while(std::cin>>input[0]){for(int i=1;i<FieldCount;i++)std::cin>>input[i];
  std::memset(actor,0,sizeof(actor));std::memset(web,0,sizeof(web));std::memset(line,0,sizeof(line));events.clear();
  at<void*>(web,0x44)=line;at<int>(line,0x3C)=(int)input[hooks];
  at<int>(actor,0x31C)=(int)input[state];at<int>(actor,0x320)=(int)input[substate];at<int>(actor,0x1F8)=(int)input[counter];
  at<unsigned>(actor,0x324)=(unsigned)input[reaction];at<int>(actor,0xBD4)=(int)input[segments];at<int>(actor,0xBD8)=(int)input[struggle];
  at<void*>(actor,0x104)=input[trapPointer]?web:nullptr;at<unsigned>(actor,0x108)=(unsigned)input[trapValidation];
  at<unsigned>(actor,0x2A8)=(unsigned)input[behavior];at<unsigned>(actor,0x218)=(unsigned)input[signals];at<int>(actor,0x310)=(int)input[field310];
  at<unsigned char>(actor,0x142)=(unsigned char)input[finished];at<short>(actor,0x128)=(short)input[frame];at<unsigned short>(actor,0x12A)=(unsigned short)input[clip];
  at<int>(actor,8)=(int)input[px];at<int>(actor,12)=(int)input[py];at<int>(actor,16)=(int)input[pz];
  at<unsigned short>(actor,0x46)=(unsigned short)input[bodyFlags];at<unsigned>(actor,0x288)=(unsigned)input[completion];at<int>(actor,0x80)=(int)input[elapsed];
  reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x486DA0)(actor);
  std::cout<<"{\"snapshot\":";numbers(snapshot());std::cout<<",\"events\":[";
  for(unsigned i=0;i<events.size();i++){if(i)std::cout<<',';numbers(events[i]);}std::cout<<"]}\n";
 }
}
'''

S = 1 << 12


def wrap(value):
    value &= 0xFFFFFFFF
    return value - 0x100000000 if value >= 0x80000000 else value


def growth(delta):
    return wrap(wrap(delta) * 8000) >> 12


def run_timer(timer, elapsed):
    result = wrap(wrap(timer) - wrap(elapsed))
    return 0 if result < 0 else result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = []

    def add(**changes):
        values = dict.fromkeys(FIELDS, 0)
        values.update(state=10, reaction=0x55, trapValidation=0x1234, trapValid=1, trapPointer=1, hooks=4,
                      behavior=0xF2022005, signals=0x1100, field310=77, finished=0, frame=0, clip=12,
                      px=-1735 * S, py=-31 * S, pz=443 * S, bodyFlags=0x216, completion=0xFFFFFFFF,
                      allocAccepted=1, elapsed=2, segments=0, struggle=0, counter=5, substate=0)
        values.update(changes)
        cases.append(dict(input=values))

    for alloc in (0, 1):
        for state in (10, 11):
            for segments, struggle, counter in ((0, 0, 0), (9, 40, 2147483647), (-1, -5, 3)):
                add(substate=0, allocAccepted=alloc, state=state, segments=segments, struggle=struggle, counter=counter)
    for finished in (0, 1, 255):
        for counter in (2, 5, 2147483647, -2147483648):
            for struggle in (-1, 0, 1, 2147483647):
                for pointer, valid in ((0, 0), (0, 1), (1, 0), (1, 1)):
                    for state in (10, 11):
                        add(substate=1, finished=finished, counter=counter, struggle=struggle,
                            trapPointer=pointer, trapValid=valid, state=state, hooks=9, segments=3)
    hook_pairs = [(0, 0), (0, 1), (0, 2), (5, 5), (5, 6), (5, 4), (5, 0), (5, 80), (0, -1), (-3, 10),
                  (80, 80), (80, 81), (0, 0x100000), (10, 0), (2147483647, 2147483647), (2147483647, 2147483646),
                  (1, -2147483648)]
    for finished in (0, 1):
        for counter in (1, 0, -1, -100, -2147483647):
            for struggle in (-2, 0, 1, 8):
                for state in (10, 11):
                    for pointer, valid in ((0, 0), (0, 1), (1, 0)):
                        add(substate=1, finished=finished, counter=counter, struggle=struggle, state=state,
                            trapPointer=pointer, trapValid=valid)
                    for segments, hooks in hook_pairs:
                        add(substate=1, finished=finished, counter=counter, struggle=struggle, state=state,
                            trapPointer=1, trapValid=1, segments=segments, hooks=hooks)
    timer_pairs = [(5, 2), (5, 5), (5, 6), (0, 0), (0, 1), (1, 0), (1, 1), (-1, 0), (-5, -3), (-5, -6),
                   (2147483647, -1), (-2147483648, 0), (-2147483648, -1), (100, -50), (2, 2147483647), (0, -2147483648)]
    for struggle, elapsed in timer_pairs:
        for clip in (0, 12, 13, 65535):
            for frame in (-1, 0, 9, 10, -32768, 32767):
                for reaction in (0, 0x55, 0xFFFFFFFE):
                    add(substate=2, struggle=struggle, elapsed=elapsed, clip=clip, frame=frame, reaction=reaction, state=11)
    for finished in (0, 1, 2, 255):
        for reaction in (0, 0x55, 0xFFFFFFFD, 0xFFFFFFFF):
            for state in (10, 11):
                add(substate=3, finished=finished, reaction=reaction, state=state)
    for frame in (-32768, -1, 0, 9, 10, 11, 32767):
        for pointer, valid in ((0, 0), (0, 1), (1, 0), (1, 1)):
            for reaction in (0, 0x55, 0x100, 0xFFFFFF00):
                for state in (10, 11):
                    add(substate=4, frame=frame, trapPointer=pointer, trapValid=valid, reaction=reaction, state=state,
                        trapValidation=0xABCDEF01)
    for finished in (0, 1, 2, 255):
        for state in (10, 11, 2, 0):
            add(substate=5, finished=finished, state=state)
    for substate in (-1, 6, 7, 8, 100, 2147483647, -2147483648):
        add(substate=substate, segments=3, struggle=4, counter=9, reaction=0x55, state=11)
    rng = random.Random(0x486DA0)
    for _ in range(400):
        add(substate=rng.choice([-1, 0, 1, 2, 3, 4, 5, 6, 7, 100, 2147483647, -2147483648]),
            state=rng.choice([10, 11, 2, 0, 21]),
            counter=rng.choice([0, 1, 2, 5, -1, -100, 2147483647, -2147483648, rng.randint(-50, 80)]),
            reaction=rng.choice([0, 0x55, 0x100, 0xFFFFFF00, 0xFFFFFFFE, 0xFFFFFFFF, rng.randrange(2**32)]),
            segments=rng.choice([0, 1, 5, 80, -3, 0x100000, 2147483647, -2147483648]),
            struggle=rng.choice([-5, -1, 0, 1, 5, 8, 100, 2147483647, -2147483648]),
            trapPointer=rng.randrange(2), trapValid=rng.randrange(2),
            trapValidation=rng.choice([0, 0x1234, 0xFFFFFFFF]),
            hooks=rng.choice([0, 1, 4, 5, 6, 80, 81, -1, 0x100000, -2147483648, 2147483647]),
            finished=rng.choice([0, 1, 2, 255]), frame=rng.choice([-32768, -1, 0, 9, 10, 11, 32767]),
            clip=rng.choice([0, 12, 13, 255, 65535]),
            allocAccepted=rng.randrange(2), elapsed=rng.choice([0, 1, 2, 5, 6, -1, -3, 100, 2147483647, -2147483648]),
            behavior=rng.randrange(2**32), signals=rng.randrange(2**32), field310=rng.choice([0, 77, -1]),
            px=rng.randint(-3000 * S, 3000 * S), py=rng.randint(-3000 * S, 3000 * S), pz=rng.randint(-3000 * S, 3000 * S))

    rows = [[case['input'][name] for name in FIELDS] for case in cases]
    with tempfile.TemporaryDirectory(prefix='openspidey-scorpion-trapped-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(HARNESS.replace('GENERATED_FIELDS', ', '.join(FIELDS)))
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        lines = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                        input=('\n'.join(' '.join(map(str, row)) for row in rows) + '\n').encode()).decode().splitlines()
    if len(lines) != len(cases):
        raise SystemExit(f'Harness returned {len(lines)} rows for {len(cases)} cases.')
    for case, line in zip(cases, lines, strict=True):
        case['expected'] = json.loads(line)
    check(cases)
    (root / 'modern/OpenSpidey.Tests/Fixtures/scorpion-get-trapped.json').write_text(json.dumps(cases, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} whole PC GetTrapped calls.')


def check(cases):
    def find(**wanted):
        for case in cases:
            if all(case['input'][key] == value for key, value in wanted.items()):
                return case
        raise SystemExit(f'missing case {wanted}')

    def require(condition, message):
        if not condition:
            raise SystemExit(message)

    armed = find(substate=0, allocAccepted=1, state=10, segments=9, struggle=40, counter=2147483647)
    events = armed['expected']['events']
    require(events[0][0] == 4 and events[0][1] == 14 and events[0][3] == 0 and events[0][6] == 9,
            'State-switch message 14 is armed before the latch is cleared.')
    require(events[1][0] == 6 and events[1][1] == 12 and events[1][2] == 1 and events[1][4] == 0,
            'The trapped cycle follows the state-switch message and still sees the old substate.')
    snap = armed['expected']['snapshot']
    require(len(snap) == 19 and snap[0] == 10 and snap[1] == 1 and snap[2] == 5 and snap[3] == 0x55 and snap[4] == 0 and snap[5] == 0,
            'Substate 0 zeroes the latch and struggle, sets the five-tick poll and leaves the reaction alone.')
    rejected = find(substate=0, allocAccepted=0, state=10, segments=0, struggle=0, counter=0)
    require(rejected['expected']['events'][0][0] == 2 and rejected['expected']['events'][0][1] == 40
            and rejected['expected']['events'][1][0] == 6, 'A rejected 40-byte allocation still cycles clip 12.')
    waiting = find(substate=1, finished=0, counter=5, struggle=0, trapPointer=1, trapValid=1, state=10, hooks=9, segments=3)
    require(waiting['expected']['events'] == [] and waiting['expected']['snapshot'][1] == 1
            and waiting['expected']['snapshot'][2] == 4 and waiting['expected']['snapshot'][3] == 0x57,
            'A live poll countdown only sets the trapped reaction bit and steps the countdown.')
    restart = find(substate=1, finished=1, counter=-2147483648, struggle=1, trapPointer=0, trapValid=0, state=10, hooks=9, segments=3)
    cycle = restart['expected']['events'][0]
    require(cycle[0] == 6 and cycle[5] == -2147483648 and cycle[6] == 0x55 and len(restart['expected']['events']) == 1
            and restart['expected']['snapshot'][2] == 2147483647 and restart['expected']['snapshot'][5] == 0,
            'A finished clip cycles before the wrapped poll countdown, which does not sample the web.')
    grown = find(substate=1, finished=0, counter=1, struggle=8, state=10, trapPointer=1, trapValid=1, segments=5, hooks=6)
    require(grown['expected']['events'][0][0] == 11 and grown['expected']['snapshot'][1] == 1
            and grown['expected']['snapshot'][2] == 5 and grown['expected']['snapshot'][4] == 6
            and grown['expected']['snapshot'][5] == wrap(7 + growth(1)),
            'A changed hook count refreshes the five-tick poll and adds the 8000/4096 struggle delay.')
    steady = find(substate=1, finished=0, counter=0, struggle=0, state=10, trapPointer=1, trapValid=1, segments=5, hooks=5)
    require(steady['expected']['snapshot'][1] == 2 and steady['expected']['snapshot'][4] == 5 and steady['expected']['snapshot'][6] == 4,
            'A stable hook count advances without clearing the trap web.')
    missing = find(substate=1, finished=0, counter=0, struggle=0, state=10, trapPointer=1, trapValid=0, segments=0, hooks=4)
    require(missing['expected']['events'][0][0] == 11 and missing['expected']['events'][0][7] == 4
            and missing['expected']['snapshot'][1] == 2 and missing['expected']['snapshot'][6] == 0
            and missing['expected']['snapshot'][7] == 0x1234,
            'A stale trap handle is cleared by recovery and the hang still advances.')
    held = find(substate=2, struggle=5, elapsed=2, clip=12, frame=9, reaction=0x55, state=11)
    require(held['expected']['events'] == [] and held['expected']['snapshot'][1] == 2 and held['expected']['snapshot'][5] == 3,
            'RunTimer keeps a positive struggle delay in substate 2.')
    released = find(substate=2, struggle=5, elapsed=5, clip=12, frame=9, reaction=0, state=11)
    run = released['expected']['events'][0]
    require(run[0] == 5 and run[1] == 12 and run[2] == 9 and run[3] == -1 and run[5] == 2 and run[7] == 2 and run[9] == 0
            and released['expected']['snapshot'][1] == 3 and released['expected']['snapshot'][5] == 0,
            'An expired struggle resumes clip 12 from the current frame when that clip is already playing.')
    other_clip = find(substate=2, struggle=0, elapsed=0, clip=13, frame=10, reaction=0x55, state=11)
    require(other_clip['expected']['events'][0][2] == 0, 'A different clip restarts the break animation at frame 0.')
    burst = find(substate=4, frame=10, trapPointer=1, trapValid=1, reaction=0x55, state=10, trapValidation=0xABCDEF01)
    kinds = [event[0] for event in burst['expected']['events']]
    require(kinds == [11, 7, 12] and burst['expected']['events'][1][1] == 0x80C6 and burst['expected']['events'][2][1] == 4
            and burst['expected']['events'][2][8] == 4 and burst['expected']['snapshot'][0] == 11
            and burst['expected']['snapshot'][1] == 5 and burst['expected']['snapshot'][6] == 0
            and burst['expected']['snapshot'][7] == 0xABCDEF01,
            'Frame 10 plays 0x80C6, bursts the trap web, then enters state 11 with the pointer cleared.')
    early = find(substate=4, frame=9, trapPointer=1, trapValid=1, reaction=0x100, state=10, trapValidation=0xABCDEF01)
    require(early['expected']['events'] == [] and early['expected']['snapshot'][0] == 10 and early['expected']['snapshot'][3] == 0x102
            and early['expected']['snapshot'][6] == 4, 'Frame 9 only sets the trapped reaction bit.')
    done = find(substate=5, finished=1, state=11)
    require(done['expected']['events'] == [] and done['expected']['snapshot'][0] == 2 and done['expected']['snapshot'][1] == 0,
            'A finished break clip returns the scorpion to idle.')
    unknown = find(substate=-1, segments=3, struggle=4, counter=9, reaction=0x55, state=11)
    require(unknown['expected']['events'][0][0] == 25 and unknown['expected']['events'][0][1] == 1
            and unknown['expected']['snapshot'][1] == -1 and unknown['expected']['snapshot'][4] == 3,
            'An unknown substate reports the diagnostic and leaves the hang state untouched.')
    overflow = find(substate=2, struggle=2147483647, elapsed=-1, clip=0, frame=0, reaction=0, state=11)
    require(overflow['expected']['snapshot'][5] == run_timer(2147483647, -1) == 0 and overflow['expected']['snapshot'][1] == 3,
            'RunTimer clamps the wrapped negative result of INT_MAX - -1.')


if __name__ == '__main__':
    main()
