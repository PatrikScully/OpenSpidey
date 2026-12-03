"""Capture unpatched PC CChopper::FireMachineGunAtWaypoint (0x425B20).

Trig_GetPosition runs in the original image. The harness only supplies the node
table (NumNodes 0x6B4670, G_OFFSETLIST 0x6B466C) and reads the stores at
field_33C, realRegisterArr, field_31C and dumbAssPad.
"""
import argparse
import json
import struct
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
template<class T>T& at(void* p, unsigned o){return *reinterpret_cast<T*>(static_cast<unsigned char*>(p)+o);}
int main(int argc, char** argv){
  assert(argc==2);
  original_executable::loadOriginalImage(argv[1]);
  int waypoint, px, py, pz, r0, r1, r2, state, sub, source, nbytes;
  unsigned count;
  std::string hex;
  while(std::cin>>waypoint>>count>>px>>py>>pz>>r0>>r1>>r2>>state>>sub>>source>>nbytes>>hex){
    assert(waypoint>=0 && waypoint<4 && nbytes>=2 && nbytes<512 && (int)hex.size()==nbytes*2);
    alignas(16) unsigned char storage[1024]={};
    unsigned char* node=storage+32+(source&3);
    for(int i=0;i<nbytes;i++){unsigned value=0;std::sscanf(hex.c_str()+i*2,"%2x",&value);node[i]=(unsigned char)value;}
    void* table[4]={};
    table[waypoint]=node;
    *reinterpret_cast<int*>(0x6B4670)=waypoint+1;
    *reinterpret_cast<void**>(0x6B466C)=table;
    alignas(4) unsigned char chopper[0x3D8]={};
    at<int>(chopper,0x33C)=px; at<int>(chopper,0x340)=py; at<int>(chopper,0x344)=pz;
    at<short>(chopper,0x220)=0x1111;
    at<short>(chopper,0x222)=(short)r0; at<short>(chopper,0x224)=(short)r1; at<short>(chopper,0x226)=(short)r2;
    at<short>(chopper,0x228)=0x3333; at<short>(chopper,0x22A)=0x4444; at<short>(chopper,0x22C)=0x5555;
    at<int>(chopper,0x31C)=state; at<int>(chopper,0x320)=sub; at<int>(chopper,0x348)=0x22222222;
    reinterpret_cast<void(__attribute__((thiscall))*)(void*,int,unsigned)>(0x425B20)(chopper,waypoint,count);
    assert(at<short>(chopper,0x220)==0x1111 && at<short>(chopper,0x228)==0x3333 && at<short>(chopper,0x22A)==0x4444
      && at<short>(chopper,0x22C)==0x5555 && at<int>(chopper,0x348)==0x22222222);
    std::cout<<at<int>(chopper,0x33C)<<' '<<at<int>(chopper,0x340)<<' '<<at<int>(chopper,0x344)<<' '
      <<(int)at<short>(chopper,0x222)<<' '<<(int)at<short>(chopper,0x224)<<' '<<(int)at<short>(chopper,0x226)<<' '
      <<at<int>(chopper,0x31C)<<' '<<at<int>(chopper,0x320)<<'\n';
  }
}
'''


def build(kind, source_offset, link_count, position):
    buf = bytearray(struct.pack('<H', kind))
    if kind in (1, 7):
        buf += struct.pack('<hHH', 203, 0, link_count)
    elif kind in (5, 20, 1002):
        buf += struct.pack('<HH', 0, link_count)
    elif kind not in (500, 501):
        buf += struct.pack('<H', link_count)
    if kind not in (500, 501):
        for index in range(link_count):
            buf += struct.pack('<H', index)
    if kind in (1, 7):
        buf += bytes((1, 2, 4, 255))
    while (len(buf) + source_offset) % 4 != 0:
        buf += b'\x00'
    buf += struct.pack('<iii', *position)
    buf += struct.pack('<hhhH', -1024, 2048, -32768, 0x4100)
    return bytes(buf)


def case(kind, offset, links, position, count, prior, waypoint=0, dummies=0, raw=None):
    node = raw if raw is not None else build(kind, offset, links, position)
    nodes = [{"type": 4, "offset": 0, "data": [4, 0]} for _ in range(dummies)]
    nodes.append({"type": kind, "offset": offset, "data": list(node)})
    return {"waypoint": waypoint, "count": count, "prior": prior, "nodes": nodes, "target": node, "offset": offset}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    prior = [1, 2, 3, 9, 8, 7, 2, 6]
    kept = [111, 222, 333, 9, -999, 7, 1, 9]
    cases = [
        case(3, 100, 0, (10, -20, 30), 7, prior),
        case(3, 102, 1, (-5, 0, 9), 0x8000, [50, 60, 70, 9, 8, 7, 2, 6]),
        case(1002, 100, 2, (1, 2, 3), 0x1ABCD, prior),
        case(1, 101, 0, (100, -1, -100), 65535, prior),
        case(500, 104, 0, (0, 0, 0), 0, [111, 222, 333, 4, 5, 6, 3, 1]),
        case(4, 100, 0, (0, 0, 0), 4, kept, raw=bytes((4, 0, 0, 0))),
        case(20, 103, 0, (8, 9, 10), 1, [1, 2, 3, 9, -999, 7, 2, 6], waypoint=2, dummies=2),
        case(1000, 100, 0, (-4096, 4095, 1), 0xFFFFFFFF, prior),
        case(7, 102, 2, (4, 5, 6), 32767, prior),
        case(501, 101, 0, (-1, 2, -3), 0x10000, prior),
    ]
    lines = []
    for item in cases:
        target = bytes(item["target"])
        prior_values = item["prior"]
        lines.append(" ".join(str(part) for part in [
            item["waypoint"], item["count"], *prior_values, item["offset"], len(target), target.hex()]))
    with tempfile.TemporaryDirectory(prefix='openspidey-chopper-gun-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-std=c++17', '-O0', '-fwrapv', '-m32', '-fno-pie', '-no-pie',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                          input=(''.join(line + '\n' for line in lines)).encode())
    fixtures = []
    for item, line in zip(cases, output.decode().splitlines(), strict=True):
        expected = [int(part) for part in line.split()]
        fixtures.append({"waypoint": item["waypoint"], "count": item["count"], "prior": item["prior"],
                         "nodes": item["nodes"], "expected": expected})
    destination = root / 'modern/OpenSpidey.Tests/Fixtures/chopper-machine-gun.json'
    destination.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} PC CChopper::FireMachineGunAtWaypoint cases.')


if __name__ == '__main__':
    main()
