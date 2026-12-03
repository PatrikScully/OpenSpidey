"""Capture unpatched PC CChopper::FireMachineGunAtWaypointV (0x426B30).

The original image performs the distance, aim, link walk and lerp. Pulses are
recorded by a cdecl stub over Trig_SendPulseToNode (0x4DFC20); the retail
function returns without writing chopper state for the node kinds used here.
"""
import argparse
import json
import struct
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
template<class T>T& at(void* p, unsigned o){return *reinterpret_cast<T*>(static_cast<unsigned char*>(p)+o);}
static int pulses[64];
static int pulseCount;
extern "C" void __attribute__((cdecl, used)) record_pulse(int node){
  if(pulseCount<64) pulses[pulseCount++]=node & 0xFFFF;
}
static void patch_pulse(){
  unsigned char* site=reinterpret_cast<unsigned char*>(0x4DFC20);
  std::intptr_t rel=reinterpret_cast<std::intptr_t>(record_pulse)-reinterpret_cast<std::intptr_t>(site+5);
  site[0]=0xE9;
  std::memcpy(site+1,&rel,4);
}
int main(int argc, char** argv){
  assert(argc==2);
  original_executable::loadOriginalImage(argv[1]);
  auto* tableSine=reinterpret_cast<short*>(0x610C48);
  for(int i=0;i<4096;i++){
    double angle=i*0.001536096911877394;
    tableSine[i*2]=(short)(std::sin(angle)*4096.0);
    tableSine[i*2+1]=(short)(std::cos(angle)*4096.0);
  }
  patch_pulse();
  int calls=0;
  assert(std::cin>>calls);
  while(calls--){
    int prior[28];
    for(int i=0;i<28;i++) assert(std::cin>>prior[i]);
    int count=0; assert(std::cin>>count && count>=0 && count<=32);
    alignas(16) unsigned char storage[32][512]={};
    void* table[32]={};
    for(int i=0;i<count;i++){
      int offset=0,nbytes=0; std::string hex;
      assert(std::cin>>offset>>nbytes>>hex);
      assert(nbytes>=2 && nbytes<480 && (int)hex.size()==nbytes*2);
      unsigned char* node=storage[i]+(offset&3);
      for(int b=0;b<nbytes;b++){unsigned value=0; std::sscanf(hex.c_str()+b*2,"%2x",&value); node[b]=(unsigned char)value;}
      table[i]=node;
    }
    *reinterpret_cast<int*>(0x6B4670)=count;
    *reinterpret_cast<void**>(0x6B466C)=table;
    alignas(16) unsigned char chopper[0x3D8]={};
    at<int>(chopper,0x60)=prior[7]; at<int>(chopper,0x64)=prior[8]; at<int>(chopper,0x68)=prior[9];
    at<short>(chopper,0x88)=0x1111; at<short>(chopper,0x8A)=(short)prior[10]; at<short>(chopper,0x8C)=0x2222;
    at<short>(chopper,0x220)=0x3333;
    for(int r=0;r<6;r++) at<short>(chopper,0x222+r*2)=(short)prior[11+r];
    at<short>(chopper,0x22E)=0x4444;
    at<int>(chopper,0x31C)=prior[17]; at<int>(chopper,0x320)=prior[18];
    at<int>(chopper,0x330)=prior[0]; at<int>(chopper,0x334)=prior[1]; at<int>(chopper,0x338)=prior[2];
    at<int>(chopper,0x33C)=prior[3]; at<int>(chopper,0x340)=prior[4]; at<int>(chopper,0x344)=prior[5];
    at<int>(chopper,0x348)=prior[6]; at<int>(chopper,0x34C)=0x55555555;
    at<int>(chopper,0x374)=prior[19]; at<int>(chopper,0x384)=prior[20];
    at<int>(chopper,0x3A8)=prior[21]; at<int>(chopper,0x3AC)=prior[22]; at<int>(chopper,0x3B0)=prior[23];
    at<int>(chopper,0x3B8)=prior[24]; at<int>(chopper,0x3BC)=prior[25]; at<int>(chopper,0x3C0)=prior[26];
    at<unsigned char>(chopper,0x3C4)=(unsigned char)prior[27]; at<unsigned char>(chopper,0x3C5)=0xAB;
    pulseCount=0;
    reinterpret_cast<void(__attribute__((thiscall))*)(void*)>(0x426B30)(chopper);
    assert(at<short>(chopper,0x88)==0x1111 && at<short>(chopper,0x8C)==0x2222);
    assert(at<short>(chopper,0x220)==0x3333 && at<short>(chopper,0x22E)==0x4444);
    assert(at<int>(chopper,0x34C)==0x55555555 && at<unsigned char>(chopper,0x3C5)==0xAB);
    int out[28]={
      at<int>(chopper,0x330),at<int>(chopper,0x334),at<int>(chopper,0x338),
      at<int>(chopper,0x33C),at<int>(chopper,0x340),at<int>(chopper,0x344),
      at<int>(chopper,0x348),
      at<int>(chopper,0x60),at<int>(chopper,0x64),at<int>(chopper,0x68),
      (int)at<short>(chopper,0x8A)};
    for(int r=0;r<6;r++) out[11+r]=(int)at<short>(chopper,0x222+r*2);
    out[17]=at<int>(chopper,0x31C); out[18]=at<int>(chopper,0x320);
    out[19]=at<int>(chopper,0x374); out[20]=at<int>(chopper,0x384);
    out[21]=at<int>(chopper,0x3A8); out[22]=at<int>(chopper,0x3AC); out[23]=at<int>(chopper,0x3B0);
    out[24]=at<int>(chopper,0x3B8); out[25]=at<int>(chopper,0x3BC); out[26]=at<int>(chopper,0x3C0);
    out[27]=at<unsigned char>(chopper,0x3C4);
    for(int value: out) std::cout<<value<<' ';
    std::cout<<pulseCount;
    for(int i=0;i<pulseCount;i++) std::cout<<' '<<pulses[i];
    std::cout<<'\n';
  }
}
'''


def pack_node(kind, offset, links, position):
    buf = bytearray(struct.pack('<H', kind))
    if kind in (5, 20, 1002):
        buf += struct.pack('<HH', 0, len(links))
    elif kind in (1, 7):
        buf += struct.pack('<hHH', 0, 0, len(links))
    elif kind not in (500, 501):
        buf += struct.pack('<H', len(links))
    if kind not in (500, 501):
        for link in links:
            buf += struct.pack('<H', link & 0xFFFF)
    while (len(buf) + offset) % 4 != 0:
        buf += b'\x00'
    buf += struct.pack('<iii', *position)
    buf += struct.pack('<hhhH', 0, 0, 0, 0)
    return bytes(buf)


def blank():
    prior = [0] * 28
    prior[6] = 45
    prior[11] = 7
    prior[12] = 8
    prior[13] = 9
    prior[14] = 4
    prior[15] = 5
    prior[16] = 6
    prior[17] = 4
    return prior


def node(kind, offset, links, position):
    raw = pack_node(kind, offset, links, position)
    return {"type": kind, "offset": offset, "data": list(raw)}


def case(name, prior, nodes):
    return {"name": name, "prior": prior, "nodes": nodes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    far = blank()
    far[0:3] = [0, 0, 0]
    far[3:6] = [0, 0, 400 << 12]
    near = blank()
    near[0:6] = [1000, 2000, 3000, 1000, 2000, 3400]
    near[18] = 0
    spin = []
    for name, value in (('spin-zero', 0), ('spin-half', 16), ('spin-at-limit', 32), ('spin-over-limit', 33),
                        ('spin-negative-limit', -32), ('spin-past-negative-limit', -33)):
        prior = blank()
        prior[0:6] = [0, 0, 0, 400 << 12, 0, 0]
        prior[10] = value
        prior[18] = 1
        prior[7:10] = [9, 8, 7]
        spin.append(case(name, prior, [node(3, 100, [], (0, 0, 0))]))
    negative = blank()
    negative[6] = -1
    negative[0:6] = [0, 0, 0, 100 << 12, 0, 0]
    negative[18] = 1
    negative[7:10] = [4, 5, 6]
    stopped = blank()
    stopped[6] = 0
    stopped[18] = 1
    stopped[7:10] = [11, 12, 13]
    no_target = blank()
    no_target[11] = 0
    no_target[18] = 2
    no_target[27] = 1
    empty = blank()
    empty[11] = 0
    empty[18] = 2
    zero_link = blank()
    zero_link[18] = 2
    zero_link[11] = 1
    acquire = blank()
    acquire[11] = 0
    acquire[18] = 2
    acquire[27] = 1
    acquire[24:27] = [3, 4, 5]
    later = blank()
    later[11] = 0
    later[18] = 2
    later[27] = 0
    later[21:24] = [6, 7, 8]
    unarmed = blank()
    unarmed[11] = 0
    unarmed[12] = 1
    unarmed[18] = 3
    unarmed[20] = 2
    unarmed[27] = 0
    unarmed[24:27] = [15, 16, 17]
    steps = []
    for counter, name in ((0, 'lerp-zero'), (1, 'lerp-one'), (2, 'lerp-two'), (3, 'lerp-complete'), (-1, 'lerp-negative')):
        prior = blank()
        prior[18] = 3
        prior[20] = 2
        prior[27] = 1
        prior[11:14] = [0, 1, counter]
        prior[24:27] = [100 << 12, -20 << 12, 5 << 12]
        steps.append(case(name, prior, [
            node(3, 101, [1], (10, -4, 6)),
            node(1002, 102, [], (40, 8, -12)),
        ]))
    unknown = blank()
    unknown[18] = 9
    unknown[19] = 4
    unknown[20] = 2
    unknown[27] = 1
    unknown[7:10] = [1, 2, 3]
    cases = [
        case('approach-far', far, [node(3, 100, [], (0, 0, 0))]),
        case('arrive-on-entry', near, [node(3, 100, [], (0, 0, 0))]),
        *spin,
        case('negative-speed-arrives', negative, [node(3, 100, [], (0, 0, 0))]),
        case('zero-speed-holds', stopped, [node(3, 100, [], (0, 0, 0))]),
        case('no-target', no_target, [
            node(3, 100, [1, 2], (1, 2, 3)),
            node(3, 100, [], (4, 5, 6)),
            node(8, 103, [], (7, 8, 9)),
        ]),
        case('empty-links', empty, [node(3, 100, [], (1, 2, 3))]),
        case('zero-index-target-is-missed', zero_link, [
            node(1002, 100, [], (9, 9, 9)),
            node(3, 100, [0], (1, 1, 1)),
        ]),
        case('acquire-and-lerp', acquire, [
            node(3, 100, [1, 2], (2, 0, -5)),
            node(1002, 103, [], (12, 4, 1)),
            node(3, 100, [], (0, 0, 1)),
        ]),
        case('capture-later-link', later, [
            node(3, 102, [2, 1, 3], (0, 0, 0)),
            node(1002, 100, [], (30, -2, 7)),
            node(3, 100, [], (1, 1, 1)),
            node(8, 101, [], (2, 2, 2)),
        ]),
        case('lerp-already-clear', unarmed, [
            node(3, 100, [], (8, 8, 8)),
            node(1002, 100, [], (9, 9, 9)),
        ]),
        *steps,
        case('unknown-substate', unknown, [node(3, 100, [1], (1, 2, 3)), node(1002, 100, [], (4, 5, 6))]),
    ]
    lines = [str(len(cases))]
    for item in cases:
        lines.append(' '.join(str(part) for part in item['prior']))
        lines.append(str(len(item['nodes'])))
        for entry in item['nodes']:
            raw = bytes(entry['data'])
            lines.append(f"{entry['offset']} {len(raw)} {raw.hex()}")
    with tempfile.TemporaryDirectory(prefix='openspidey-chopper-flight-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-std=c++17', '-O0', '-fwrapv', '-m32', '-fno-pie', '-no-pie',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                          input=(''.join(line + '\n' for line in lines)).encode())
    fixtures = []
    for item, line in zip(cases, output.decode().splitlines(), strict=True):
        parts = [int(part) for part in line.split()]
        pulse_count = parts[28]
        fixtures.append({"name": item["name"], "prior": item["prior"], "nodes": item["nodes"],
                         "expected": parts[:28], "pulses": parts[29:29 + pulse_count]})
        assert len(fixtures[-1]["pulses"]) == pulse_count
    destination = root / 'modern/OpenSpidey.Tests/Fixtures/chopper-machine-gun-flight.json'
    destination.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} PC CChopper::FireMachineGunAtWaypointV cases.')


if __name__ == '__main__':
    main()
