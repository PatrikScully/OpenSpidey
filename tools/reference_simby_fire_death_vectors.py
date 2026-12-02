"""Capture CSimbyFireDeath (0x4A3640 / 0x4A38F0 / 0x4A3860) against SpideyPC.exe.

The original constructor, Move and destructor run on a synthetic SPSXRegion part table.
Rnd, M3dUtils_GetDynamicHookPosition, the ember and melt-splat constructors, CBaddy::Die
and the allocators are transport boundaries. Hook positions are (x<<12 + part*4096, y<<12, z<<12)
so the C# replay can use the same function. The ember constructor consumes the six CEmber
rolls and the melt splat consumes Rnd(50) then Rnd(4096); neither renders.
"""
import argparse
import json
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
template<class T> T& at(void* p, unsigned n) { return *reinterpret_cast<T*>((unsigned char*)p + n); }
struct Saved { unsigned a; unsigned char b[5]; };
std::vector<Saved> saved;
void plant(unsigned a, void* f) {
    Saved s{a}; std::memcpy(s.b, (void*)a, 5); saved.push_back(s);
    auto* p = (unsigned char*)a; p[0] = 0xE9; *reinterpret_cast<int*>(p + 1) = (unsigned)f - a - 5;
}
void neutralizeSeh(unsigned from, unsigned to) {
    for (unsigned char* q = (unsigned char*)from; q < (unsigned char*)to; q++) {
        if (q[0] == 0x64 && q[1] == 0xA1 && !*(int*)(q + 2)) { q[0] = 0x31; q[1] = 0xC0; std::memset(q + 2, 0x90, 4); }
        else if (q[0] == 0x64 && (q[1] == 0x89 || q[1] == 0x8B) && (q[2] & 0xC7) == 0x05 && !*(int*)(q + 3)) std::memset(q, 0x90, 7);
    }
}
struct Rng { int value, mul, inc; } rng;
int next(int bound) {
    int value = rng.inc + rng.value * rng.mul;
    int multiplier = (value >> 4) + (value ^ rng.mul);
    int result = (bound * (int)(unsigned short)value) >> 16;
    int increment = rng.inc + (value >> 3) - 0x10101010;
    rng = {value, multiplier, increment};
    return result;
}
int rnd(int bound) { return next(bound); }
void hookPosition(int* out, unsigned char*, unsigned short* hook) {
    int part = (short)hook[3];
    out[0] = ((int)(short)hook[0] << 12) + part * 4096;
    out[1] = (int)(short)hook[1] << 12;
    out[2] = (int)(short)hook[2] << 12;
}
std::vector<std::vector<int>> events;
void* lastSym = nullptr;
void* bitNew(int size) { void* p = std::calloc(1, size ? size : 1); if (size == 0x1A8) lastSym = p; return p; }
void* memNew(unsigned size, int, int, int, int) { return std::calloc(1, size ? size : 1); }
unsigned long long makeHandle(void* p) { return (unsigned)p; }
void* recover(void** handle) { return handle ? *handle : nullptr; }
void memDelete(void* p) { std::free(p); }
void __attribute__((thiscall)) nonRendered(void*) {}
void __attribute__((thiscall)) superCtor(void*) {}
void __attribute__((thiscall)) initItem(void*, const char*) {}
void __attribute__((thiscall)) attachTo(void*, void*) {}
void __attribute__((thiscall)) baseDtor(void*) {}
void __attribute__((thiscall)) ember(void*, int* pos, int scale) {
    next(10); next(4096); next(4096); next(200); next(5); next(5);
    events.push_back({2, pos[0], pos[1], pos[2], scale});
}
void __attribute__((thiscall)) melt(void*, int* pos) {
    int target = next(50) + 70, roll = next(4096);
    events.push_back({3, pos[0], pos[1], pos[2], target, roll});
}
void __attribute__((thiscall)) baddyDie(unsigned char* self, int) {
    unsigned short body = *reinterpret_cast<unsigned short*>(self + 0x46);
    if (body & 0x40) return;
    if ((*reinterpret_cast<unsigned*>(self + 0x2A8) & 0x4000) == 0) events.push_back({4});
    *reinterpret_cast<unsigned short*>(self + 0x46) = body | 0x40;
    *reinterpret_cast<unsigned short*>(self + 4) = *reinterpret_cast<unsigned short*>(self + 4) | 1;
}
void __attribute__((thiscall)) bitDie(unsigned char* self) { self[0x37] = 1; }
int partCount;
std::vector<int> readSamples(unsigned char* bit) {
    std::vector<int> values;
    int* sample = at<int*>(bit, 0x44);
    if (!sample) return values;
    for (int i = 0; i < partCount; i++) { values.push_back(sample[i * 3]); values.push_back(sample[i * 3 + 1]); values.push_back(sample[i * 3 + 2]); }
    return values;
}
void writeSamples(std::ostream& out, const std::vector<int>& values) {
    out << '[';
    for (int i = 0; i < (int)values.size(); i += 3) {
        if (i) out << ',';
        out << '[' << values[i] << ',' << values[i + 1] << ',' << values[i + 2] << ']';
    }
    out << ']';
}
void writeSimby(std::ostream& out, unsigned char* simby) {
    out << "\"position\":[" << at<int>(simby, 8) << ',' << at<int>(simby, 0xC) << ',' << at<int>(simby, 0x10) << ']';
    out << ",\"rgb\":" << (int)at<unsigned>(simby, 0x24);
    out << ",\"item\":" << at<unsigned short>(simby, 4);
    out << ",\"behavior\":" << at<unsigned>(simby, 0x218);
    out << ",\"extra\":" << at<unsigned>(simby, 0x12C);
    out << ",\"field156\":" << (int)(short)at<unsigned short>(simby, 0x156);
    out << ",\"body\":" << at<unsigned short>(simby, 0x46);
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    original_executable::loadOriginalImage(argv[1]);
    for (int i = 0; i < 4096; i++) {
        reinterpret_cast<short*>(0x610C48)[2 * i] = std::sin(i * 0.001536096911877394) * 4096;
        reinterpret_cast<short*>(0x610C48)[2 * i + 1] = std::cos(i * 0.001536096911877394) * 4096;
    }
    neutralizeSeh(0x4A3640, 0x4A3B50);
    plant(0x408B10, (void*)&nonRendered); plant(0x458360, (void*)&makeHandle); plant(0x4581A0, (void*)&memNew);
    plant(0x4583F0, (void*)&recover); plant(0x4E5DA0, (void*)&rnd); plant(0x453EE0, (void*)&hookPosition);
    plant(0x4088A0, (void*)&bitNew); plant(0x455390, (void*)&bitNew); plant(0x4A28C0, (void*)&ember);
    plant(0x4A32E0, (void*)&melt); plant(0x404320, (void*)&baddyDie); plant(0x408930, (void*)&bitDie);
    plant(0x460720, (void*)&superCtor); plant(0x460020, (void*)&initItem); plant(0x460260, (void*)&attachTo);
    plant(0x458210, (void*)&memDelete); plant(0x410180, (void*)&baseDtor);
    std::cin >> partCount;
    std::vector<std::vector<unsigned char>> models(partCount);
    std::vector<void*> pointers(partCount);
    std::vector<std::vector<int>> partVerts(partCount);
    for (int part = 0; part < partCount; part++) {
        int count; std::cin >> count;
        models[part].assign(0x1C + count * 8, 0);
        *reinterpret_cast<unsigned short*>(models[part].data() + 2) = (unsigned short)count;
        for (int v = 0; v < count; v++) {
            int x, y, z; std::cin >> x >> y >> z;
            short* slot = reinterpret_cast<short*>(models[part].data() + 0x1C + v * 8);
            slot[0] = (short)x; slot[1] = (short)y; slot[2] = (short)z;
            partVerts[part].insert(partVerts[part].end(), {x, y, z});
        }
        pointers[part] = models[part].data();
    }
    int cases; std::cin >> cases;
    std::cout << "{\"parts\":[";
    for (int part = 0; part < partCount; part++) {
        if (part) std::cout << ',';
        writeSamples(std::cout, partVerts[part]);
    }
    std::cout << "],\"cases\":[";
    auto construct = reinterpret_cast<void* (__attribute__((thiscall))*)(void*, void*)>(0x4A3640);
    auto move = reinterpret_cast<void (__attribute__((thiscall))*)(void*)>(0x4A38F0);
    auto destroy = reinterpret_cast<void (__attribute__((thiscall))*)(void*)>(0x4A3860);
    for (int index = 0; index < cases; index++) {
        int seed, x, y, z, item, behavior, extra, body, combat, region, drop;
        std::cin >> seed >> x >> y >> z >> item >> behavior >> extra >> body >> combat >> region >> drop;
        rng = {seed, (int)0x12B9B0A1, (int)0x0AA2FB3F};
        *reinterpret_cast<void**>(0x6B2454 + region * 68) = pointers.data();
        *reinterpret_cast<unsigned short*>(0x6B2478 + region * 68) = (unsigned short)partCount;
        auto* simby = (unsigned char*)std::calloc(1, 0x480);
        at<unsigned short>(simby, 4) = (unsigned short)item;
        at<int>(simby, 8) = x; at<int>(simby, 0xC) = y; at<int>(simby, 0x10) = z;
        simby[0x1F] = (unsigned char)region;
        at<unsigned short>(simby, 0x38) = 324;
        at<unsigned short>(simby, 0x46) = (unsigned short)body;
        at<unsigned>(simby, 0x12C) = (unsigned)extra;
        at<unsigned>(simby, 0x218) = (unsigned)behavior;
        at<unsigned>(simby, 0x2A8) = (unsigned)combat;
        auto* bit = (unsigned char*)std::calloc(1, 0x80);
        lastSym = nullptr; events.clear();
        construct(bit, simby);
        if (!lastSym) { std::cerr << "symburn was not allocated\n"; return 1; }
        if (index) std::cout << ',';
        std::cout << "{\"seed\":" << seed << ",\"drop\":" << drop << ",\"combat\":" << combat;
        std::cout << ",\"symburn\":[" << at<int>(lastSym, 8) << ',' << at<int>(lastSym, 12) << ',' << at<int>(lastSym, 16) << ']';
        std::cout << ",\"ctor\":{"; writeSimby(std::cout, simby); std::cout << ",\"samples\":"; writeSamples(std::cout, readSamples(bit)); std::cout << '}';
        if (drop) { at<void*>(bit, 0x3C) = nullptr; at<void*>(bit, 0x40) = nullptr; }
        std::cout << ",\"frames\":[";
        bool died = false;
        for (int frame = 0; frame < 160; frame++) {
            events.clear();
            move(bit);
            int dead = bit[0x37] ? 1 : 0;
            auto samples = readSamples(bit);
            if (dead) destroy(bit);
            if (frame) std::cout << ',';
            std::cout << "{\"age\":" << (int)(short)at<unsigned short>(bit, 0xC) << ",\"phase\":" << at<int>(bit, 0x48);
            std::cout << ",\"dead\":" << dead << ','; writeSimby(std::cout, simby);
            int pulses = 0; std::cout << ",\"embers\":["; bool first = true;
            for (auto& ev : events) if (ev[0] == 2) { std::cout << (first ? "" : ",") << '[' << ev[1] << ',' << ev[2] << ',' << ev[3] << ',' << ev[4] << ']'; first = false; }
            std::cout << "],\"splats\":["; first = true;
            for (auto& ev : events) if (ev[0] == 3) { std::cout << (first ? "" : ",") << '[' << ev[1] << ',' << ev[2] << ',' << ev[3] << ',' << ev[4] << ',' << ev[5] << ']'; first = false; }
            for (auto& ev : events) if (ev[0] == 4) pulses++;
            std::cout << "],\"pulsed\":" << pulses << ",\"samples\":"; writeSamples(std::cout, samples); std::cout << '}';
            if (dead) { died = true; break; }
        }
        std::cout << "]}";
        if (!died) { std::cerr << "case " << index << " did not finish\n"; return 1; }
        std::free(simby);
    }
    std::cout << "]}\n";
}
'''


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    unit = 4096
    parts = [
        [(0, 50, 0), (10, 200, -4), (-3, 100, 8)],
        [(20, -10, 5), (0, 90, 0)],
    ]
    cases = [
        (0x4A3640, 1000 * unit, 0, -500 * unit, 0x12, 0x21, 0x11, 0x216, 0, 2, 0),
        (1, 0, -50 * unit, 0, 2, 0, 0, 0x216, 0, 2, 0),
        (99, 0, 30000 * unit, 0, 2, 4, 1, 0x216, 0, 2, 0),
        (7, 64 * unit, 10 * unit, -8 * unit, 2, 0, 0, 0x216, 0x4000, 2, 0),
        (11, 0, 40000 * unit, 0, 2, 0, 0, 0x216, 0, 2, 0),
        (3, 0, 20 * unit, 0, 0x12, 0x21, 0x11, 0x216, 0, 2, 1),
    ]
    lines = [str(len(parts))]
    for part in parts:
        lines.append(str(len(part)))
        lines.extend(f'{x} {y} {z}' for x, y, z in part)
    lines.append(str(len(cases)))
    lines.extend(' '.join(str(value) for value in case) for case in cases)
    with tempfile.TemporaryDirectory(prefix='openspidey-simby-fire-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-m32', '-std=c++17', '-O0', '-fno-pie', '-no-pie', '-fwrapv',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'),
                        str(cpp), '-o', str(binary)], check=True)
        completed = subprocess.run([str(binary), str(args.original_exe)], input='\n'.join(lines) + '\n',
                                    text=True, capture_output=True, check=False)
        if completed.returncode != 0:
            raise SystemExit(completed.stderr or completed.stdout or f'oracle exited {completed.returncode}')
    fixture = json.loads(completed.stdout)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(fixture, indent=2) + '\n')
    frames = sum(len(case['frames']) for case in fixture['cases'])
    print(f'wrote {len(fixture["cases"])} cases, {frames} frames to {args.output}')


if __name__ == '__main__':
    main()
