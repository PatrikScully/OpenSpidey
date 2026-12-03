"""Capture CSkinGoo name-string construction (0x43A9F0) and Move (0x43AD30) from SpideyPC.exe.

The 19 Super Ock sources stay the bytes at 0x557408; params stay 0x557918. Rnd, the quad
constructor, texture lookup, handle recovery and the dynamic hook are transport boundaries.
Hook outputs are the supplied world positions, so the managed replay can feed the same
vertices into SkinGoo.Advance. The sine table is the runtime fill at 0x610C48.
"""
import argparse
import json
import random
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <vector>
template<class T> T& at(void* p, unsigned n) { return *reinterpret_cast<T*>((unsigned char*)p + n); }
void plant(unsigned a, void* f) {
    auto* p = (unsigned char*)a; p[0] = 0xE9; *reinterpret_cast<int*>(p + 1) = (unsigned)f - a - 5;
}
void neutralizeSeh(unsigned from, unsigned to) {
    for (unsigned char* q = (unsigned char*)from; q < (unsigned char*)to; q++) {
        if (q[0] == 0x64 && q[1] == 0xA1 && !*(int*)(q + 2)) { q[0] = 0x31; q[1] = 0xC0; std::memset(q + 2, 0x90, 4); }
        else if (q[0] == 0x64 && (q[1] == 0x89 || q[1] == 0x8B) && (q[2] & 0xC7) == 0x05 && !*(int*)(q + 3)) std::memset(q, 0x90, 7);
    }
}
std::vector<int> rolls; int rolli;
int rnd(int) { return rolls[rolli++]; }
char texture[40];
void __attribute__((thiscall)) setTexture(void*, char* name) {
    std::memset(texture, 0, sizeof texture);
    if (!name) return;
    for (int i = 0; i < 31 && name[i]; i++) texture[i] = name[i];
}
void __attribute__((thiscall)) quadCtor(unsigned char* self) {
    at<unsigned>(self, 0x64) = 0x1C0001;
    at<unsigned>(self, 0x68) = 0x2030001;
    at<unsigned>(self, 0x6C) = 0x808080;
    at<unsigned>(self, 0x70) = 0;
}
unsigned long long makeHandle(void* p) { return (unsigned)p; }
void* recover(void** handle) { return handle ? *handle : nullptr; }
void __attribute__((thiscall)) die(unsigned char* self) { self[0x37] = 1; }
void diagnostic() {}
struct Vec { int x, y, z; };
std::vector<Vec> worlds; int worldi;
void hook(int* out, void*, unsigned short*) { Vec v = worlds[worldi++]; out[0] = v.x; out[1] = v.y; out[2] = v.z; }
struct Table { int count; unsigned ptrs[32]; };
Table table;
unsigned char blobs[32][0x1C + 40 * 8];
void fillModels() {
    table.count = 32;
    *reinterpret_cast<unsigned*>(0x6B2454) = (unsigned)table.ptrs;
    for (int part = 0; part < 32; part++) {
        unsigned char* model = blobs[part];
        std::memset(model, 0, sizeof blobs[part]);
        *reinterpret_cast<unsigned short*>(model + 2) = 40;
        for (int i = 0; i < 40; i++) {
            short* v = reinterpret_cast<short*>(model + 0x1C + i * 8);
            v[0] = (short)(part * 3 + i);
            v[1] = (short)(i * 5 - 20);
            v[2] = (short)(100 - part);
        }
        table.ptrs[part] = (unsigned)model;
    }
}
void printVec(Vec v) { std::cout << '[' << v.x << ',' << v.y << ',' << v.z << ']'; }
int main(int argc, char** argv) {
    assert(argc == 2);
    original_executable::loadOriginalImage(argv[1]);
    for (int i = 0; i < 4096; i++) {
        reinterpret_cast<short*>(0x610C48)[2 * i] = std::sin(i * 0.001536096911877394) * 4096;
        reinterpret_cast<short*>(0x610C48)[2 * i + 1] = std::cos(i * 0.001536096911877394) * 4096;
    }
    neutralizeSeh(0x43A9F0, 0x43B120);
    fillModels();
    plant(0x4E5DA0, (void*)&rnd);
    plant(0x409280, (void*)&setTexture);
    plant(0x408FA0, (void*)&quadCtor);
    plant(0x458360, (void*)&makeHandle);
    plant(0x4583F0, (void*)&recover);
    plant(0x408930, (void*)&die);
    plant(0x4015B0, (void*)&diagnostic);
    plant(0x453EE0, (void*)&hook);
    int cases; std::cin >> cases;
    while (cases--) {
        unsigned char sources[19 * 68];
        std::memcpy(sources, (void*)0x557408, sizeof sources);
        int spawns; std::cin >> spawns;
        std::cout << "{\"spawns\":[";
        for (int s = 0; s < spawns; s++) {
            if (s) std::cout << ',';
            rolls.clear(); rolli = 0;
            for (int i = 0; i < 8; i++) { int v; std::cin >> v; rolls.push_back(v); }
            int frames; std::cin >> frames;
            std::vector<int> rows(frames * 11);
            for (int& v : rows) std::cin >> v;
            alignas(16) unsigned char super[0x80] = {}, goo[0x100] = {};
            at<unsigned>(super, 4) = (unsigned)rows[0];
            at<unsigned>(super, 0x24) = (unsigned)rows[1];
            at<int>(super, 8) = rows[2]; at<int>(super, 12) = rows[3]; at<int>(super, 16) = rows[4];
            texture[0] = 0;
            reinterpret_cast<void (__attribute__((thiscall)) *)(void*, void*, void*, int, unsigned char*)>(0x43A9F0)(
                goo, super, sources, 19, reinterpret_cast<unsigned char*>(0x557918));
            std::cout << "{\"rolls\":[";
            for (int i = 0; i < 8; i++) { if (i) std::cout << ','; std::cout << rolls[i]; }
            std::cout << "],\"frames\":[";
            for (int f = 0; f < frames; f++) {
                if (f) std::cout << ',';
                int* row = rows.data() + f * 11;
                std::cout << '[' << row[0] << ',' << row[1];
                for (int k = 2; k < 11; k++) std::cout << ',' << row[k];
                std::cout << ']';
            }
            std::cout << "],\"rollsUsed\":" << rolli << ",\"part\":" << at<unsigned short>(goo, 0xAA)
                      << ",\"local\":[" << at<short>(goo, 0xA4) << ',' << at<short>(goo, 0xA6) << ',' << at<short>(goo, 0xA8)
                      << ',' << at<short>(goo, 0xAC) << ',' << at<short>(goo, 0xAE) << ',' << at<short>(goo, 0xB0)
                      << "],\"texture\":\"" << texture << "\",\"step\":[" << at<int>(goo, 0xBC) << ',' << at<int>(goo, 0xC0)
                      << "],\"amp\":" << at<int>(goo, 0xC4) << ",\"vel\":";
            printVec({at<int>(goo, 0xCC), at<int>(goo, 0xD0), at<int>(goo, 0xD4)});
            std::cout << ",\"code\":" << at<unsigned>(goo, 0x64) << ",\"tint\":" << at<unsigned>(goo, 0x6C) << ",\"motion\":[";
            worlds.clear(); worldi = 0;
            for (int f = 0; f < frames; f++) {
                if (f) std::cout << ',';
                int* row = rows.data() + f * 11;
                at<unsigned>(super, 4) = (unsigned)row[0];
                at<unsigned>(super, 0x24) = (unsigned)row[1];
                at<int>(super, 8) = row[2]; at<int>(super, 12) = row[3]; at<int>(super, 16) = row[4];
                if (!goo[0x37]) {
                    worlds.push_back({row[5], row[6], row[7]});
                    worlds.push_back({row[8], row[9], row[10]});
                    reinterpret_cast<void (__attribute__((thiscall)) *)(void*)>(0x43AD30)(goo);
                }
                std::cout << "{\"acc\":[" << at<int>(goo, 0xB4) << ',' << at<int>(goo, 0xB8) << "],\"age\":" << at<short>(goo, 0x0C)
                          << ",\"alive\":" << (goo[0x37] ? 0 : 1) << ",\"code\":" << at<unsigned>(goo, 0x64)
                          << ",\"tint\":" << at<unsigned>(goo, 0x6C) << ",\"corners\":[";
                int n = 0;
                for (unsigned off : {0x10u, 0x3Cu, 0x48u, 0x54u}) {
                    if (n++) std::cout << ',';
                    printVec({at<int>(goo, off), at<int>(goo, off + 4), at<int>(goo, off + 8)});
                }
                std::cout << "]}";
            }
            std::cout << "]}";
        }
        std::cout << "]}\n";
    }
}
'''


def frame(rng, scale):
    return [rng.choice([0, 0x206, 0x800, 0xA06]), rng.randrange(256),
            *[rng.randint(-scale, scale) for _ in range(9)]]


def rolls(rng):
    return [rng.randrange(19), rng.randrange(2), rng.randrange(140), rng.randrange(140), rng.randrange(100),
            rng.randrange(141), rng.randrange(141), rng.randrange(141)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    rng = random.Random(0x43AD30)
    cases = []
    zero = [0, 0, 0, 0, 0, 70, 70, 70]
    cases.append([[zero, 6, *([0] * 66)]])
    death = [3, 1, 0, 10, 0, 70, 70, 70]
    cases.append([[death, 48, *[value for _ in range(48) for value in [0, 0, 1000, -2000, 3000, 5000, 0, -1000, -4000, 800, 200]]]])
    tinted = []
    for index in range(8):
        tinted.extend([0 if index < 2 else 0x800, 0x44 if index >= 2 else 0, 0, 0, 0, 4096, 0, 0, 0, 8192, 0])
    cases.append([[[1, 0, 20, 30, 40, 10, 80, 90], 8, *tinted]])
    flip_a = [0, 0, 0, 0, 0, 0, 0, 0]
    flip_b = [0, 1, 1, 2, 3, 4, 5, 6]
    cases.append([
        [flip_a, 3, *([0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 100] * 3)],
        [flip_b, 3, *([0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 100] * 3)],
    ])
    for _ in range(12):
        count = rng.choice([4, 5, 6])
        scale = rng.choice([5000, 200000, 50000000])
        cases.append([[rolls(rng), count, *[value for _ in range(count) for value in frame(rng, scale)]]])
    for _ in range(6):
        spawns = []
        for _ in range(2):
            count = 3
            spawns.append([rolls(rng), count, *[value for _ in range(count) for value in frame(rng, 100000)]])
        cases.append(spawns)
    lines = [str(len(cases))]
    for case in cases:
        lines.append(str(len(case)))
        for rolls_row, count, *values in case:
            lines.append(' '.join(str(v) for v in [*rolls_row, count, *values]))
    with tempfile.TemporaryDirectory(prefix='openspidey-skingoo-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-fno-pie', '-no-pie', '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        result = subprocess.check_output([str(binary), str(args.original_exe.resolve())], input=('\n'.join(lines) + '\n').encode())
    fixtures = [json.loads(line) for line in result.decode().splitlines()]
    (root / 'modern/OpenSpidey.Tests/Fixtures/superock-skingoo.json').write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    frames = sum(len(spawn['motion']) for case in fixtures for spawn in case['spawns'])
    print(f'Captured {len(fixtures)} original PC SkinGoo cases, {frames} motion frames.')


if __name__ == '__main__':
    main()
