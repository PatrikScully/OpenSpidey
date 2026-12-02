"""Capture CElectroLine::Move player Hit (0x439B50) from SpideyPC.exe.

CElectro::Move and M3dColij_LineToSphere are stubbed so each case controls the
chord and the collision result. The cross product and the SHitInfo stores run
in the original function.
"""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cstring>
#include <iostream>
#define TC __attribute__((thiscall))
void patch(unsigned a,void*f){auto*p=(unsigned char*)a;p[0]=0xE9;*reinterpret_cast<int*>(p+1)=(unsigned)f-a-5;}
struct Point { int x,y,z,ox,oy,oz,w; };
alignas(4) unsigned char obj[0x80], player[0x20];
Point pts[13];
void* vt[4];
int ribbonCalls, collisions, collideResult, hit, flags, kind, damageOut, dx, dy, dz;
void TC ribbon(void*){ribbonCalls++;}
int collide(int,int,int,int,int,int){collisions++;return collideResult;}
int TC onHit(void*, unsigned char* info){
  hit=1; flags=info[0]; kind=*(int*)(info+4); damageOut=*(unsigned short*)(info+8);
  dx=*(int*)(info+12); dy=*(int*)(info+16); dz=*(int*)(info+20); return 1;}
int main(int argc,char**argv){
  assert(argc==2); original_executable::loadOriginalImage(argv[1]);
  patch(0x439670,(void*)ribbon); patch(0x452C30,(void*)collide);
  vt[3]=(void*)onHit; *(void**)player=vt;
  int in[16];
  while(std::cin>>in[0]){for(int i=1;i<16;i++){if(!(std::cin>>in[i]))return 1;}
    int damage=in[0], present=in[1], faces=in[3];
    assert(faces>=1 && faces<=12);
    std::memset(obj,0,sizeof obj); std::memset(pts,0,sizeof pts); std::memset(player+4,0,(sizeof player)-4);
    *(void**)(obj+0x44)=pts; *(unsigned short*)(obj+0x3C)=(unsigned short)faces;
    *(unsigned short*)(obj+0x68)=(unsigned short)damage;
    *(int*)(obj+0x58)=in[13]; *(int*)(obj+0x5C)=in[14]; *(int*)(obj+0x60)=in[15];
    pts[0].x=in[4]; pts[0].y=in[5]; pts[0].z=in[6];
    pts[faces].x=in[7]; pts[faces].y=in[8]; pts[faces].z=in[9];
    *(void**)0x6A9038 = present ? player : nullptr;
    *(int*)(player+8)=in[10]; *(int*)(player+12)=in[11]; *(int*)(player+16)=in[12];
    ribbonCalls=collisions=collideResult=hit=flags=kind=damageOut=dx=dy=dz=0; collideResult=in[2];
    ((void(TC*)(void*))0x439B50)(obj);
    std::cout<<ribbonCalls<<' '<<collisions<<' '<<hit<<' '<<flags<<' '<<kind<<' '<<damageOut<<' '<<dx<<' '<<dy<<' '<<dz<<'\n';
  }
}
'''


def shift(x, y, z):
    return (x << 12, y << 12, z << 12)


def case(damage, player, collide, faces, start, end, pos, knock):
    return {"damage": damage, "player": player, "collide": collide, "faces": faces,
            "start": list(start), "end": list(end), "pos": list(pos), "knock": list(knock)}


def cases():
    chord = (shift(0, 0, 0), shift(2, 0, 0))
    knock = (100, -20, 7)
    yield case(0, 1, 1, 1, *chord, shift(0, 0, 1), knock)
    yield case(15, 0, 1, 1, *chord, shift(0, 0, 1), knock)
    yield case(15, 1, 0, 1, *chord, shift(0, 0, 1), knock)
    yield case(15, 1, 1, 1, *chord, shift(1, 0, 1), knock)
    yield case(15, 1, 1, 1, *chord, shift(1, 0, -1), knock)
    yield case(15, 1, 1, 1, *chord, shift(1, 5, 0), knock)
    yield case(15, 1, 1, 12, shift(-508, -259, -502), shift(506, -259, -503), shift(0, -259, 0), (0, 0, 0))
    yield case(15, 1, 1, 1, shift(0, 0, 0), shift(0, 0, 100000), shift(100000, 0, 0), (3, -5, 9))
    yield case(1, 1, 1, 1, *chord, shift(0, 0, -1), (-2147483648, 1, -1))
    yield case(8, 1, 1, 4, shift(5000, -20, 30), shift(-100, 40, -80), shift(0, 10, 0), (12, 0, -4096))
    yield case(65535, 1, 1, 1, shift(-1, 0, 0), shift(1, 0, 2), shift(0, 0, 1), (1, 2, 3))
    yield case(15, 1, 1, 1, shift(10, 20, 30), shift(11, 20, 30), shift(10, 20, 30), (50, 60, 70))
    yield case(15, 1, 1, 2, shift(0, 0, 0), shift(0, 0, 5), shift(1, -1, 1), (-8, 9, 10))
    yield case(15, 1, 1, 3, shift(-4, 2, 7), shift(6, -3, 1), shift(2, 9, -5), (4096, -4096, 12))
    yield case(4, 1, 1, 1, shift(0, 0, 0), shift(-3, 1, 2), shift(8, -6, 4), (0, 0, 0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original-exe", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    specs = list(cases())
    lines = []
    for spec in specs:
        values = [spec["damage"], spec["player"], spec["collide"], spec["faces"], *spec["start"], *spec["end"],
                  *spec["pos"], *spec["knock"]]
        lines.append(" ".join(str(value) for value in values))
    with tempfile.TemporaryDirectory(prefix="openspidey-electro-line-") as folder:
        cpp, binary = Path(folder) / "reference.cpp", Path(folder) / "reference"
        cpp.write_text(CPP)
        subprocess.run(["g++", "-m32", "-std=c++17", "-fno-pie", "-no-pie", "-fwrapv", "-I", str(root / "src"),
                        "-I", str(root / "tests/runtime"), str(cpp), "-o", str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=("\n".join(lines) + "\n").encode())
    outputs = result.decode().splitlines()
    assert len(outputs) == len(specs)
    keys = ["ribbon", "collisions", "hit", "flags", "kind", "hitDamage", "dx", "dy", "dz"]
    fixtures = []
    for spec, line in zip(specs, outputs):
        values = [int(part) for part in line.split()]
        assert len(values) == len(keys)
        fixtures.append(spec | dict(zip(keys, values)) | {"dir": values[6:]})
    out = root / "modern/OpenSpidey.Tests/Fixtures/electro-line-hit.json"
    out.write_text(json.dumps(fixtures, separators=(",", ":")) + "\n")
    print(f"Captured {len(fixtures)} CElectroLine::Move hit cases.")


if __name__ == "__main__":
    main()
