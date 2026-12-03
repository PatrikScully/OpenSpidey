"""Capture CreateSonicBubbleVertexWobbler (0x41B9B0) against the L8A5_O sonic-bubble vertices.

The leaf calls CVertexWobble (0x43B7C0) with model Spool_GetModel(0xE9DD4877), indices 0..36,
and arguments 20, 15, 300, 300. Move is 0x43BB30. There is no Display override.
"""
import argparse
import json
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

CHECKSUM = 0xE9DD4877
CPP = r'''
#include "original_executable.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
struct SModelHead{unsigned short Flags,NumVertices,NumNormals,NumFaces;char header[20];};
static_assert(sizeof(SModelHead)==28);
unsigned rng;int Rnd(int n){rng=rng*1664525u+1013904223u;return n?(int)(rng%unsigned(n)):0;}
void diagnostic(int,const char*){}
void*alloc(unsigned bytes,int,int,int,int){return std::calloc(1,bytes);}
void release(void*p){std::free(p);}
struct Handle{void*p;unsigned id;};
void*recover(Handle*h){return h&&h->p?h->p:nullptr;}
void* __attribute__((thiscall)) nonRendered(void*p){
 auto*b=(unsigned char*)p;std::memset(b,0,0x3C);b[0x34]=b[0x35]=b[0x36]=1;return p;}
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<unsigned*>(p+1)=(unsigned)f-a-5;}
void fillSin(){for(int i=0;i<4096;i++){double a=i*0.001536096911877394;reinterpret_cast<short*>(0x610C48)[2*i]=sin(a)*4096;reinterpret_cast<short*>(0x610C48)[2*i+1]=cos(a)*4096;}}
void __attribute__((naked)) makeHandle(){asm volatile("movl 4(%esp),%eax; movl $0xABCDEF01,%edx; ret");}
void setupRegion(unsigned char*model){
 alignas(4) static unsigned char region[68]={};
 alignas(4) static struct{unsigned count;unsigned char*ptrs[1];}table{};
 table.count=1;table.ptrs[0]=model;unsigned char**models=table.ptrs;
 std::memset(region,0,sizeof region);region[0xA]=1;
 *reinterpret_cast<void**>(region+0x14)=models;
 *reinterpret_cast<void**>(region+0x18)=(void*)0x12345678;
 std::memcpy(reinterpret_cast<void*>(0x6B2440),region,68);
}
void printEntries(unsigned char*bit){
 int n=*reinterpret_cast<int*>(bit+0x50);auto*e=*reinterpret_cast<unsigned char**>(bit+0x54);
 std::cout<<'['<<*(short*)(bit+0x58)<<','<<*(short*)(bit+0x5A)<<','<<*(short*)(bit+0x5C)<<','<<n<<",[";
 for(int i=0;i<n;i++){unsigned char*p=e+22*i;if(i)std::cout<<',';
  std::cout<<'['<<*(short*)p<<','<<*(short*)(p+2)<<','<<*(short*)(p+4)<<','<<*(short*)(p+6)<<','<<*(short*)(p+8)<<','<<*(short*)(p+10)<<','
   <<int(p[12])<<','<<*(short*)(p+14)<<','<<*(unsigned short*)(p+16)<<','<<*(short*)(p+18)<<','<<*(short*)(p+20)<<']';}
 std::cout<<"]]";}
void printVerts(unsigned char*m){int n=*(unsigned short*)(m+2);std::cout<<'[';for(int i=0;i<n;i++){if(i)std::cout<<',';short*v=(short*)(m+28+i*8);std::cout<<'['<<v[0]<<','<<v[1]<<','<<v[2]<<']';}std::cout<<']';}
int main(int argc,char**argv){assert(argc==2);original_executable::loadOriginalImage(argv[1]);fillSin();
patch(0x408B10,(void*)&nonRendered);patch(0x4581A0,(void*)&alloc);patch(0x458210,(void*)&release);
patch(0x458360,(void*)&makeHandle);patch(0x4583F0,(void*)&recover);patch(0x4E5DA0,(void*)&Rnd);patch(0x4015B0,(void*)&diagnostic);
for(unsigned char*c=(unsigned char*)0x43B7C0;c<(unsigned char*)0x43BC40;c++){
 if(c[0]==0x64&&c[1]==0xa1&&!*(unsigned*)(c+2)){c[0]=0x31;c[1]=0xc0;std::memset(c+2,0x90,4);}
 if(c[0]==0x64&&c[1]==0x89&&!*(unsigned*)(c+3))std::memset(c,0x90,7);}
*reinterpret_cast<void**>(0x56EAD8)=nullptr;*reinterpret_cast<unsigned*>(0x56EB48)=0;
int n,seed,frames;while(std::cin>>n>>seed>>frames){
 std::vector<int> coords(n*3);for(int i=0;i<n*3;i++)std::cin>>coords[i];
 auto*model=new unsigned char[28+n*8]();*(unsigned short*)(model+2)=(unsigned short)n;
 for(int i=0;i<n;i++){short*v=(short*)(model+28+i*8);v[0]=coords[i*3];v[1]=coords[i*3+1];v[2]=coords[i*3+2];}
 setupRegion(model);rng=seed;unsigned char indices[37];for(int i=0;i<37;i++)indices[i]=(unsigned char)i;
 alignas(4) unsigned char bit[0x60]={};
 reinterpret_cast<void*(__attribute__((thiscall))*)(void*,unsigned,unsigned,unsigned,unsigned char*,int,int,int,int)>(0x43B7C0)
  (bit,0,0,37,indices,20,15,300,300);
 std::cout<<'[';printEntries(bit);std::cout<<',';printVerts(model);std::cout<<",[";
 int safe=1;auto*e=*reinterpret_cast<unsigned char**>(bit+0x54);for(int i=0;i<37;i++)if(*(short*)(e+22*i+14)==0)safe=0;
 if(safe)for(int f=0;f<frames;f++){if(f)std::cout<<',';reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x43BB30)(bit);printVerts(model);}
 std::cout<<"]]\n";release(*reinterpret_cast<void**>(bit+0x54));delete[] model;}
}
'''


def u32(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


def u16(data, offset):
    return struct.unpack_from('<H', data, offset)[0]


def i16(data, offset):
    return struct.unpack_from('<h', data, offset)[0]


def read_name(data, offset):
    raw = data[offset:offset + 32]
    end = raw.find(b'\0')
    return raw[:end if end >= 0 else 32].decode('ascii')


def read_pkr(path, entry):
    data = path.read_bytes()
    if u32(data, 0) != 0x33524B50:
        raise SystemExit(f'{path} is not a PKR3 archive.')
    directory = u32(data, 4)
    directory_count = u32(data, directory + 4)
    file_count = u32(data, directory + 8)
    cursor = directory + 12
    directories = []
    for _ in range(directory_count):
        name = read_name(data, cursor)
        first, count = u32(data, cursor + 32), u32(data, cursor + 36)
        directories.append((name, first, count))
        cursor += 40
    files = []
    for _ in range(file_count):
        name = read_name(data, cursor)
        checksum, compression, offset, decoded, stored = struct.unpack_from('<IiIII', data, cursor + 32)
        files.append((name, compression, offset, decoded, stored))
        cursor += 52
    wanted = entry.replace('\\', '/').lower()
    for directory_name, first, count in directories:
        for index in range(first, first + count):
            name, compression, offset, decoded, stored = files[index]
            full = '/'.join(part for part in f'{directory_name}/{name}'.replace('\\', '/').split('/') if part).lower()
            if full != wanted:
                continue
            blob = data[offset:offset + stored]
            if compression == -2:
                return blob
            if compression == 2:
                return zlib.decompress(blob)
            raise SystemExit(f'Unsupported PKR compression {compression} for {entry}.')
    raise SystemExit(f'{entry} is not in {path}.')


def sonic_bubble_vertices(psx):
    version = u32(psx, 0)
    if version not in (0x20003, 0x20004, 0x20006):
        raise SystemExit(f'Unsupported PSX version {version:X}.')
    instances = u32(psx, 8)
    table = 12 + instances * 36
    model_count = u32(psx, table)
    offsets = [u32(psx, table + 4 + index * 4) for index in range(model_count)]
    packet = u32(psx, 4)
    while u32(psx, packet) != 0xFFFFFFFF:
        packet += 8 + u32(psx, packet + 4)
    checksums = [u32(psx, packet + 4 + index * 4) for index in range(model_count)]
    try:
        index = checksums.index(CHECKSUM)
    except ValueError:
        raise SystemExit(f'Model {CHECKSUM:08X} is not in the object library.') from None
    offset = offsets[index]
    count = u16(psx, offset + 2)
    if count < 37:
        raise SystemExit(f'Sonic bubble model has {count} vertices; the wobbler indexes 0..36.')
    vertices = []
    for vertex in range(count):
        at = offset + 28 + vertex * 8
        vertices.append((i16(psx, at), i16(psx, at + 2), i16(psx, at + 4)))
    return vertices


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    parser.add_argument('--archive', type=Path)
    args = parser.parse_args()
    archive = args.archive or args.original_exe.resolve().parent / 'data.pkr'
    vertices = sonic_bubble_vertices(read_pkr(archive, 'data/L8A5_O.psx'))
    flat = [component for vertex in vertices for component in vertex]
    seeds = [0, 1, 7, 99, 12345, 0x00ABCDEF]
    cases = [dict(mode='B', input=[len(vertices), seed, 4, *flat]) for seed in seeds]
    rows = [' '.join(map(str, case['input'])) for case in cases]
    root = Path(__file__).resolve().parent.parent
    with tempfile.TemporaryDirectory(prefix='openspidey-sonic-bubble-wobble-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-O0', '-fwrapv', '-fno-pie', '-no-pie',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)],
                       check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                         input=('\n'.join(rows) + '\n').encode())
    fixtures = [dict(**case, expected=json.loads(row))
                for case, row in zip(cases, result.decode().splitlines(), strict=True)]
    out = root / 'modern/OpenSpidey.Tests/Fixtures/carnage-sonic-bubble-wobble.json'
    out.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(cases)} sonic-bubble CVertexWobble cases from {len(vertices)} L8A5_O vertices.')


if __name__ == '__main__':
    main()
