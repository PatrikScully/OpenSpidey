"""Capture actual PC CCarnage footprint math and the every-frame subtractive quad stores."""
import argparse
import json
import math
import random
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <iostream>
struct Vec{int x,y,z;};struct Hook{short x,y,z;unsigned short part;};
Vec hooks[4];int count;
void hook(Vec*out,void*,Hook*h){int index=h->part==3?0:h->part==6?1:h->part==17?2:h->part==13?3:-1;assert(index>=0);*out=hooks[index];count++;}
void patch(unsigned a,void*t){auto*p=(unsigned char*)a;p[0]=0xe9;*(unsigned*)(p+1)=(unsigned)t-a-5;}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);
// Disable Windows SEH bookkeeping only; footprint, GTE and quad stores stay original.
std::memset((void*)0x420010,0x90,6);*(unsigned short*)0x420010=0xc031;std::memset((void*)0x42001E,0x90,7);
std::memset((void*)0x42035D,0x90,7);std::memset((void*)0x42038C,0x90,7);
patch(0x453EE0,(void*)&hook);
int ground;while(std::cin>>ground){alignas(4) unsigned char b[0x400]={},quad[0x100]={};int x;
*(int*)(b+0x364)=ground;*(short*)(quad+0x38)=99;*(void**)(b+0x368)=quad;
for(int axis=0;axis<3;axis++){std::cin>>x;*(int*)(b+8+axis*4)=x;}
for(int i=0;i<9;i++){std::cin>>x;*(short*)(b+0x164+i*2)=x;}
for(auto&h:hooks)std::cin>>h.x>>h.y>>h.z;count=0;
reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x420010)(b);
std::cout<<'['<<count<<','<<*(short*)(quad+0x38)<<','<<*(unsigned*)(quad+0x64)<<','<<*(unsigned*)(quad+0x6C)<<",[";
int n=0;for(int offset:{0x10,0x3c,0x48,0x54}){if(n++)std::cout<<',';auto v=*(Vec*)(quad+offset);std::cout<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}std::cout<<"]]\n";}
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    rng = random.Random(0x420010)
    cases = [[123, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 0, 4096, *([0] * 12)]]
    cases.append([160 << 12, 1000, -2000, 3000, 4096, 0, 0, 0, 4096, 0, 0, 0, 4096,
                  1000, 0, 3000, 1000 + (200 << 12), 0, 3000, 1000, 0, 3000, 1000, 0, 3000])
    for angle in [0, 512, 1024, 2048, 4095]:
        turn = angle * 0.001536096911877394
        sine, cosine = int(math.sin(turn) * 4096), int(math.cos(turn) * 4096)
        for limit in [0, 32, 80, 1024]:
            position = [12345, -67890, 34567]
            matrix = [cosine, 0, sine, 0, 4096, 0, -sine, 0, cosine]
            hooks = [[position[0] + rng.randint(-limit, limit) * 4096, position[1] + rng.randint(-limit, limit) * 4096,
                      position[2] + rng.randint(-limit, limit) * 4096] for _ in range(4)]
            # Ground -1 is the original delete path, not a corner. Keep the quad alive.
            cases.append([rng.choice([0, 160, 655360, -409600]), *position, *matrix, *[value for hook in hooks for value in hook]])
    for _ in range(80):
        position = [rng.randint(-2147483647, 2147483647) for _ in range(3)]
        matrix = [rng.randint(-4096, 4096) for _ in range(9)]
        hooks = [rng.randint(-2147483647, 2147483647) for _ in range(12)]
        ground = rng.randint(-2147483647, 2147483647)
        if ground == -1:
            ground = 0
        cases.append([ground, *position, *matrix, *hooks])
    with tempfile.TemporaryDirectory(prefix='openspidey-carnage-shadow-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                          input=('\n'.join(' '.join(map(str, row)) for row in cases) + '\n').encode())
    fixtures = [dict(input=row, expected=json.loads(line)) for row, line in zip(cases, result.decode().splitlines(), strict=True)]
    (root / 'modern/OpenSpidey.Tests/Fixtures/carnage-shadow.json').write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} original PC 0x420010 footprint cases.')


if __name__ == '__main__':
    main()
