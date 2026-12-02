"""Capture CBaddy::Die (0x404320) and its inlined SendDeathPulse from SpideyPC.exe."""
import argparse
import itertools
import json
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cassert>
#include <iostream>
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
static int linksNode=-1,pulses=0,shadowDeletes=0,shadowArg=0;
static short links[3]={2,7,9};
short* __attribute__((cdecl)) getLinks(int node){linksNode=node;return links;}
void __attribute__((cdecl)) sendPulse(short* p){assert(p==links);pulses++;}
void __attribute__((thiscall)) deleteShadow(void*,int a){shadowDeletes++;shadowArg=a;}
int main(int argc,char**argv){
assert(argc==2);original_executable::loadOriginalImage(argv[1]);
patch(0x4E3880,(void*)&getLinks);patch(0x4DFD30,(void*)&sendPulse);
void* vtable[1]={(void*)&deleteShadow};void* shadow[1]={vtable};
int stage,body,item,behavior,sent,node,fade,tint,trn,hasShadow;
while(std::cin>>stage>>body>>item>>behavior>>sent>>node>>fade>>tint>>trn>>hasShadow){
alignas(4) unsigned char b[0x400]={};linksNode=-1;pulses=0;shadowDeletes=0;shadowArg=0;
*(unsigned short*)(b+0x46)=body;*(unsigned short*)(b+4)=item;*(unsigned*)(b+0x2a8)=behavior;b[0x211]=sent;
*(unsigned short*)(b+0xde)=node;*(int*)(b+0x1f8)=fade;*(unsigned*)(b+0x24)=tint;*(int*)(b+0x30)=trn;
*(void**)(b+0xcc)=hasShadow?(void*)shadow:nullptr;
int result=reinterpret_cast<int(__attribute__((thiscall))*)(void*,int)>(0x404320)(b,stage);
std::cout<<'['<<result<<','<<*(unsigned short*)(b+0x46)<<','<<*(unsigned short*)(b+4)<<','<<int(b[0x211])<<','
<<*(int*)(b+0x1f8)<<','<<*(unsigned*)(b+0x24)<<','<<*(int*)(b+0x30)<<','<<pulses<<','<<linksNode<<','
<<shadowDeletes<<','<<shadowArg<<','<<(*(void**)(b+0xcc)!=nullptr)<<"]\n";}
return 0;}
'''


def rows():
    for stage, dead, suppress, sent, node in itertools.product([0, 1, 3], [0, 1], [0, 1], [0, 1], [17, 0xFFFF]):
        body = 0x216 | (0x40 if dead else 0)
        behavior = 0x10 | (0x4000 if suppress else 0)
        yield [stage, body, 0x482, behavior, sent, node, 9, 0x808080, 0, 1]
    for fade in [0, 1, 5, 38, 39, 40, 41, 0x7FFFFFFF]:
        yield [2, 0x216, 0xC82, 0, 1, 17, fade, 0x404040, 128, 0]
    yield [2, 0x256, 0xC82, 0, 1, 17, 3, 0x404040, 128, 0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = list(rows())
    with tempfile.TemporaryDirectory(prefix='openspidey-baddy-death-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-fwrapv', '-I', str(root / 'src'),
                        '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        text = '\n'.join(' '.join(str(value) for value in case) for case in cases) + '\n'
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=text.encode())
    fixtures = [dict(input=case, expected=json.loads(line)) for case, line in zip(cases, result.decode().splitlines())]
    assert len(fixtures) == len(cases)
    out = root / 'modern/OpenSpidey.Tests/Fixtures/baddy-death.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} CBaddy::Die cases.')


if __name__ == '__main__':
    main()
