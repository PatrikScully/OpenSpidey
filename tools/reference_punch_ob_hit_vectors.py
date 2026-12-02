"""Capture CPunchOb::Hit (0x4A74F0) and Simby_SplattyExplosion (0x4A6D50) from SpideyPC.exe.

Hit runs the original body, including GetVecFromMagDir, the Q12 shift and CBaddy::Die(0).
The explosion, link lookup and pulse are transport boundaries so the fixture records the
direction, particle count and the two death latches. Explosion cases then run the real
burst with Rand, Web_GetGroundY, the glow and drop constructors replaced; the cone uses
the original vector helpers and the planted heading table.
"""
import argparse
import json
import random
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
struct Vec { int x, y, z; };
template<class T> T& at(void* p, unsigned n) { return *reinterpret_cast<T*>((unsigned char*)p + n); }
template<class T> T& mem(unsigned n) { return *reinterpret_cast<T*>(n); }
struct Saved { unsigned a; unsigned char b[5]; };
std::vector<Saved> saved;
void hook(unsigned a, void* f) {
    Saved s{a}; std::memcpy(s.b, (void*)a, 5); saved.push_back(s);
    auto* p = (unsigned char*)a; p[0] = 0xE9; *reinterpret_cast<int*>(p + 1) = (unsigned)f - a - 5;
}
void unhookAll() { for (auto it = saved.rbegin(); it != saved.rend(); ++it) std::memcpy((void*)it->a, it->b, 5); saved.clear(); }
void neutralizeSeh(unsigned from, unsigned to) {
    for (unsigned char* q = (unsigned char*)from; q + 7 < (unsigned char*)to; q++) {
        if (q[0] == 0x64 && q[1] == 0xA1 && !*(int*)(q + 2)) { q[0] = 0x31; q[1] = 0xC0; std::memset(q + 2, 0x90, 4); }
        else if (q[0] == 0x64 && (q[1] == 0x89 || q[1] == 0x8B) && (q[2] & 0xC7) == 0x05 && !*(int*)(q + 3)) std::memset(q, 0x90, 7);
    }
}
void diagnostic() {}
short links[4] = {1, 2, 3, 4};
unsigned lastNode;
std::vector<int> pulses;
int exploded, exCount;
Vec exPos, exDir;
short* getLinks(unsigned node) { lastNode = node; return links; }
void sendPulse(short* p) { pulses.push_back(p == links ? (int)lastNode : -999); }
void explosion(Vec* pos, Vec* dir, int count) { exploded = 1; exPos = *pos; exDir = *dir; exCount = count; }
std::vector<int> randQ;
unsigned randI;
std::vector<std::vector<long long>> events;
void ev(std::initializer_list<long long> values) { events.emplace_back(values); }
int rnd(int bound) { int v = randQ[randI++ % randQ.size()]; return bound ? (int)((unsigned)v % (unsigned)bound) : 0; }
int groundY, itemFlags, itemVel, hasItem;
alignas(16) unsigned char item[0x80];
int groundFn(Vec* p) {
    int used = hasItem && (itemFlags & 0x100) ? itemVel : 0;
    ev({2, p->x, p->y, p->z, groundY, used});
    if (!hasItem) mem<void*>(0x5FBEA0) = nullptr;
    else { mem<void*>(0x5FBEA0) = item; at<unsigned short>(item, 4) = (unsigned short)itemFlags; at<int>(item, 100) = itemVel; }
    return groundY;
}
void* bitNew(int size) { return std::calloc(1, size ? size + 16 : 16); }
std::vector<void*> glows;
void* __attribute__((thiscall)) glow(void* self, Vec* p, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9,
    int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, int a18, int a19) {
    ev({7, p->x, p->y, p->z, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19});
    glows.push_back(self); return self;
}
void* __attribute__((thiscall)) dropCtor(void* self, Vec* p, Vec* v, int g, int vy) {
    ev({10, p->x, p->y, p->z, v->x, v->y, v->z, g, vy});
    return self;
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    original_executable::loadOriginalImage(argv[1]);
    for (int i = 0; i < 4096; i++) {
        reinterpret_cast<short*>(0x610C48)[2 * i] = std::sin(i * 0.001536096911877394) * 4096;
        reinterpret_cast<short*>(0x610C48)[2 * i + 1] = std::cos(i * 0.001536096911877394) * 4096;
    }
    neutralizeSeh(0x4A6D50, 0x4A7050);
    neutralizeSeh(0x4A74F0, 0x4A75E0);
    int hits = 0;
    std::cin >> hits;
    hook(0x4A6D50, (void*)&explosion); hook(0x4E3880, (void*)&getLinks); hook(0x4DFD30, (void*)&sendPulse); hook(0x4015B0, (void*)&diagnostic);
    for (int n = 0; n < hits; n++) {
        int health, flags, kind, damage, px, py, pz, ax, ay, az, body, itemFlagsIn, combat, node, punch, baddy;
        std::cin >> health >> flags >> kind >> damage >> px >> py >> pz >> ax >> ay >> az >> body >> itemFlagsIn >> combat >> node >> punch >> baddy;
        alignas(16) unsigned char obj[0x400] = {}, info[32] = {};
        at<short>(obj, 0xE2) = (short)health; at<int>(obj, 8) = px; at<int>(obj, 12) = py; at<int>(obj, 16) = pz;
        at<short>(obj, 0x14) = (short)ax; at<short>(obj, 0x16) = (short)ay; at<short>(obj, 0x18) = (short)az;
        at<unsigned short>(obj, 0x46) = (unsigned short)body; at<unsigned short>(obj, 4) = (unsigned short)itemFlagsIn;
        at<unsigned>(obj, 0x2A8) = (unsigned)combat; at<unsigned short>(obj, 0xDE) = (unsigned short)node;
        obj[0x328] = (unsigned char)punch; obj[0x211] = (unsigned char)baddy;
        info[0] = (unsigned char)flags; at<int>(info, 4) = kind; at<unsigned short>(info, 8) = (unsigned short)damage;
        exploded = 0; exCount = 0; exPos = {}; exDir = {}; pulses.clear();
        int ret = reinterpret_cast<int(__attribute__((thiscall))*)(void*, void*)>(0x4A74F0)(obj, info);
        std::cout << '[' << ret << ',' << at<short>(obj, 0xE2) << ',' << at<unsigned short>(info, 8) << ','
            << at<unsigned short>(obj, 0x46) << ',' << at<unsigned short>(obj, 4) << ',' << (int)obj[0x328] << ','
            << (int)obj[0x211] << ',' << exploded << ',' << exPos.x << ',' << exPos.y << ',' << exPos.z << ','
            << exDir.x << ',' << exDir.y << ',' << exDir.z << ',' << exCount << ',' << (int)pulses.size();
        for (int pulse : pulses) std::cout << ',' << pulse;
        std::cout << "]\n";
    }
    unhookAll();
    int bursts = 0;
    std::cin >> bursts;
    hook(0x4E5DA0, (void*)&rnd); hook(0x4F54A0, (void*)&groundFn); hook(0x4088A0, (void*)&bitNew);
    hook(0x43BEE0, (void*)&glow); hook(0x4A57E0, (void*)&dropCtor); hook(0x4015B0, (void*)&diagnostic);
    for (int n = 0; n < bursts; n++) {
        int px, py, pz, dx, dy, dz, count, gy, itemOn, flags, vel, nrand;
        std::cin >> px >> py >> pz >> dx >> dy >> dz >> count >> gy >> itemOn >> flags >> vel >> nrand;
        randQ.resize(nrand); for (int i = 0; i < nrand; i++) std::cin >> randQ[i];
        randI = 0; glows.clear(); events.clear(); groundY = gy; hasItem = itemOn; itemFlags = flags; itemVel = vel;
        std::memset(item, 0, sizeof item);
        Vec pos{px, py, pz}, dir{dx, dy, dz};
        reinterpret_cast<void(*)(Vec*, Vec*, int)>(0x4A6D50)(&pos, &dir, count);
        for (void* g : glows) ev({8, at<short>(g, 84)});
        std::cout << '[';
        for (unsigned i = 0; i < events.size(); i++) {
            if (i) std::cout << ',';
            std::cout << '[';
            for (unsigned j = 0; j < events[i].size(); j++) std::cout << (j ? "," : "") << events[i][j];
            std::cout << ']';
        }
        std::cout << "]\n";
    }
    return 0;
}
'''


def hit(health, flags, kind, damage, pos=(100 << 12, -20 << 12, 30 << 12), ang=(0, 0, 0),
         body=0x216, item=2, combat=2, node=42, punch=0, baddy=0):
    return [health, flags, kind, damage, *pos, *ang, body, item, combat, node, punch, baddy]


def hits():
    pos = (100 << 12, -20 << 12, 30 << 12)
    rows = [
        hit(0, 4, 7, 10), hit(-1, 0xFF, 7, 1), hit(-32768, 4, 0, 1),
        hit(20, 0, 7, 5), hit(20, 1, 0, 5), hit(20, 2, 0, 5), hit(20, 2, 6, 5),
        hit(20, 2, 7, 5), hit(20, 2, 8, 5), hit(20, 3, 7, 1), hit(1, 2, 7, 0),
        hit(20, 4, 0, 0), hit(20, 4, 0, 7), hit(20, 5, 0, 1), hit(20, 6, 0, 5),
        hit(20, 6, 6, 5), hit(40, 4, 0, 39), hit(32767, 4, 0, 1),
        hit(10, 4, 0, 65535), hit(5, 4, 0, 32768),
        hit(20, 4, 0, 20), hit(20, 4, 0, 21), hit(1, 4, 0, 1), hit(40, 4, 0, 40),
        hit(20, 14, 7, 3), hit(20, 6, 7, 1), hit(20, 0xFF, 7, 1), hit(8, 4, 0, 100),
        hit(12, 4, 0, 12, punch=1), hit(12, 4, 0, 12, baddy=1), hit(12, 4, 0, 12, punch=1, baddy=1),
        hit(12, 4, 0, 12, node=0xFFFF), hit(12, 4, 0, 12, node=0), hit(12, 4, 0, 12, combat=0x4002),
        hit(12, 4, 0, 12, body=0x216 | 0x40, item=0x8000), hit(9, 4, 0, 9, item=0x8000),
        hit(15, 4, 0, 15, pos=(1, -2, 3), ang=(1024, 2048, 0)),
        hit(4, 4, 0, 1, pos=(-4096, 8192, 12), ang=(0, 1024, 7)),
    ]
    angles = [(0, 0, 0), (1024, 0, 0), (0, 1024, 0), (2048, 0, 0), (0, 2048, 0), (3072, 3072, 0), (-1, -1, 0),
              (4095, 4095, 0), (4096, -4096, 0), (100, -200, 50), (7, 13, -4), (2000, 1000, 3), (-2048, 512, 9),
              (1, 2, 3), (3000, -3000, 100)]
    rows.extend(hit(30, 4, 0, 1, ang=angle) for angle in angles)
    rng = random.Random(412)
    for _ in range(8):
        rows.append(hit(rng.randint(2, 80), 4, rng.choice([0, 7]), rng.randint(0, 40),
                        pos=tuple(rng.randint(-50, 50) << 12 for _ in range(3)),
                        ang=(rng.randint(-4096, 4096), rng.randint(-4096, 4096), rng.randint(-4096, 4096))))
    return rows


def bursts():
    rng = random.Random(0x4A6D50)
    queue = [rng.randint(-100000, 100000) for _ in range(96)]

    def row(pos, direction, count, ground, has_item, flags, vel):
        return [*pos, *direction, count, ground, has_item, flags, vel, len(queue), *queue]

    return [
        row((0, 0, 0), (0, -4096, 0), 0, -100, 0, 0, 0),
        row((10, 20, 30), (1, 2, 3), -3, 50, 1, 0x100, 99),
        row((5, 6, 7), (0, 0, 0), 1, 0, 0, 0, 0),
        row((1000, -2000, 3000), (100, -200, 300), 8, 1000, 1, 0x100, -50),
        row((8, 9, 10), (4096, 0, -4096), 16, -5000, 1, 0, 77),
        row((1, 1, 1), (0, 4096, 0), 3, 12, 0, 0, 0),
        row((-4, 5, -6), (-100000, 200000, -50), 2, 1, 1, 0x100, 123456),
        row((4096, 0, -4096), (7, -13, 90), 4, -1, 1, 0x101, -1),
    ]


def emit(rows):
    return "\n".join(" ".join(str(int(part)) for part in row) for row in rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original-exe", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    hit_rows, burst_rows = hits(), bursts()
    if any(len(row) != 16 for row in hit_rows):
        raise SystemExit("every Hit case needs 16 fields")
    text = f"{len(hit_rows)}\n{emit(hit_rows)}\n{len(burst_rows)}\n{emit(burst_rows)}\n"
    with tempfile.TemporaryDirectory(prefix="openspidey-punch-ob-hit-") as folder:
        cpp, binary = Path(folder) / "reference.cpp", Path(folder) / "reference"
        cpp.write_text(CPP)
        subprocess.run(["g++", "-m32", "-std=c++17", "-O0", "-fno-pie", "-no-pie", "-fwrapv",
                        "-I", str(root / "src"), "-I", str(root / "tests/runtime"),
                        str(cpp), "-o", str(binary)], check=True)
        completed = subprocess.run([str(binary), str(args.original_exe)], input=text,
                                    text=True, capture_output=True, check=False)
        if completed.returncode != 0:
            raise SystemExit(completed.stderr or completed.stdout or f"oracle exited {completed.returncode}")
    lines = [line for line in completed.stdout.splitlines() if line.strip()]
    if len(lines) != len(hit_rows) + len(burst_rows):
        raise SystemExit(f"expected {len(hit_rows) + len(burst_rows)} rows, got {len(lines)}\n{completed.stdout[-2000:]}")
    fixture = {
        "hits": [{"input": row, "result": json.loads(line)} for row, line in zip(hit_rows, lines[:len(hit_rows)])],
        "bursts": [{"input": row, "events": json.loads(line)} for row, line in zip(burst_rows, lines[len(hit_rows):])],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(fixture) + "\n")
    print(f"wrote {len(hit_rows)} hit cases and {len(burst_rows)} explosion cases to {args.output}")


if __name__ == "__main__":
    main()
