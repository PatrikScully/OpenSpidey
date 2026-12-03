"""Capture CVenom::AdjustWaterModel (0x4F0FB0) from SpideyPC.exe.

Mem_RecoverPointer (0x4583F0), Mem_MakeHandle (0x458360) and Spool_GetModel (0x4C93B0)
are stubbed. The list walk, the region-byte and zero-extended model compare, the
handle store and the wrapping `base - 18 * field_338` write run in the original
function. Bodies are linked from the head at 0x60DAAC; gObjFileRegion is the byte
at 0x6B3824.
"""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
extern "C" {
int make_count;
void* made_ptr;
__attribute__((naked)) void make_handle() {
    __asm__(
        "movl 4(%esp), %eax\n\t"
        "movl %eax, made_ptr\n\t"
        "incl make_count\n\t"
        "movl $0xA11CE, %edx\n\t"
        "ret\n\t");
}
}
int spool_count, recover_count, seen_region, spool_model, stale;
unsigned seen_checksum;
extern "C" int spool(unsigned checksum, unsigned region) {
    spool_count++; seen_checksum = checksum; seen_region = (int)region; return spool_model;
}
extern "C" void* recover(unsigned* handle) {
    recover_count++;
    unsigned ptr = handle[0];
    if (stale) { handle[0] = 0; return nullptr; }
    return (void*)ptr;
}
void patch(unsigned address, void* fn) {
    auto* p = (unsigned char*)address;
    p[0] = 0xE9;
    *reinterpret_cast<int*>(p + 1) = (int)((unsigned)fn - address - 5);
}
void poke(void* base, unsigned offset, const void* value, unsigned size) {
    std::memcpy((unsigned char*)base + offset, value, size);
}
void fail(const char* why) { std::cerr << why << '\n'; std::exit(1); }
alignas(4) unsigned char venom[0x350];
alignas(4) unsigned char bodies[8][0x40];
std::vector<int> run(int staleFlag, int recovered, int level, int baseY, int region, int model,
    const std::vector<int>& triples) {
    if (triples.size() % 3 != 0 || triples.size() / 3 > 8) fail("body record");
    int count = (int)triples.size() / 3;
    if (recovered >= count) fail("recovered index");
    std::memset(venom, 0, sizeof venom);
    std::memset(bodies, 0, sizeof bodies);
    make_count = spool_count = recover_count = 0; made_ptr = nullptr; stale = staleFlag; spool_model = model;
    *reinterpret_cast<unsigned char*>(0x6B3824) = (unsigned char)region;
    for (int i = 0; i < count; i++) {
        unsigned short stored = (unsigned short)triples[i * 3 + 1];
        int y = triples[i * 3 + 2];
        bodies[i][0x1F] = (unsigned char)triples[i * 3];
        poke(bodies[i], 0x1A, &stored, 2);
        poke(bodies[i], 0x0C, &y, 4);
        void* next = i + 1 < count ? (void*)bodies[i + 1] : nullptr;
        poke(bodies[i], 0x20, &next, 4);
    }
    void* head = count ? (void*)bodies[0] : nullptr;
    poke((void*)0x60DAAC, 0, &head, 4);
    poke(venom, 0x338, &level, 4);
    poke(venom, 0x348, &baseY, 4);
    unsigned handleLow = 0, handleHigh = 0;
    if (staleFlag || recovered >= 0) {
        handleLow = (unsigned)bodies[recovered];
        handleHigh = 0x1111;
    }
    poke(venom, 0x340, &handleLow, 4);
    poke(venom, 0x344, &handleHigh, 4);
    std::vector<int> before;
    for (int i = 0; i < count; i++) before.push_back(*reinterpret_cast<int*>(bodies[i] + 0x0C));
    using Fn = void (__attribute__((thiscall)) *)(void*);
    ((Fn)0x4F0FB0)(venom);
    if (*reinterpret_cast<int*>(venom + 0x338) != level) fail("field_338 changed");
    if (recover_count != 1) fail("recover count");
    unsigned outLow = *reinterpret_cast<unsigned*>(venom + 0x340);
    unsigned outHigh = *reinterpret_cast<unsigned*>(venom + 0x344);
    int index = -1;
    for (int i = 0; i < count; i++) if (outLow == (unsigned)bodies[i]) index = i;
    if (outLow != 0 && index < 0) fail("handle left the case");
    bool live = staleFlag == 0 && recovered >= 0;
    if (live) {
        if (spool_count || make_count || index != recovered || outHigh != 0x1111) fail("live handle searched");
    } else if (index >= 0) {
        if (spool_count != 1 || seen_checksum != 0x26D2DBB7u || seen_region != (region & 0xFF)) fail("spool args");
        if (make_count != 1 || made_ptr != bodies[index] || outHigh != 0xA11CE) fail("make handle");
    } else {
        if (spool_count != 1 || seen_checksum != 0x26D2DBB7u || seen_region != (region & 0xFF) || make_count) fail("miss");
        if (outLow != 0 || outHigh != (staleFlag ? 0x1111u : 0u)) fail("miss handle");
        if (*reinterpret_cast<int*>(venom + 0x348) != baseY) fail("miss base");
    }
    int outBase = *reinterpret_cast<int*>(venom + 0x348);
    if (index >= 0) {
        unsigned expectBase = (unsigned)(live ? baseY : before[index]);
        unsigned expectY = expectBase - 18u * (unsigned)level;
        if ((unsigned)outBase != expectBase || *reinterpret_cast<unsigned*>(bodies[index] + 0x0C) != expectY) fail("height");
        for (int i = 0; i < count; i++)
            if (i != index && *reinterpret_cast<int*>(bodies[i] + 0x0C) != before[i]) fail("neighbor");
    }
    std::vector<int> out{index >= 0 ? 1 : 0, index, outBase};
    for (int i = 0; i < count; i++) out.push_back(*reinterpret_cast<int*>(bodies[i] + 0x0C));
    return out;
}
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    original_executable::loadOriginalImage(argv[1]);
    patch(0x458360, (void*)make_handle);
    patch(0x4583F0, (void*)recover);
    patch(0x4C93B0, (void*)spool);
    while (true) {
        int staleFlag, recovered, level, baseY, region, model, count;
        if (!(std::cin >> staleFlag >> recovered >> level >> baseY >> region >> model >> count)) break;
        std::vector<int> triples(count * 3);
        for (int& value : triples) if (!(std::cin >> value)) return 1;
        if ((staleFlag != 0 && recovered < 0) || recovered < -1) fail("stale input");
        auto out = run(staleFlag, recovered, level, baseY, region, model, triples);
        for (unsigned i = 0; i < out.size(); i++) { if (i) std::cout << ' '; std::cout << out[i]; }
        std::cout << '\n';
    }
    std::vector<int> hit{3, 4, 1000};
    auto live = run(0, -1, 3, 0, 3, 4, hit);
    auto dead = run(1, 0, 3, 0, 3, 4, hit);
    if (live != dead) fail("stale handle did not search");
    std::vector<int> miss{3, 1, 100};
    auto missed = run(0, -1, 3, 9, 3, 4, miss);
    auto staleMiss = run(1, 0, 3, 9, 3, 4, miss);
    if (missed != staleMiss) fail("stale miss diverged");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-exe', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = [
        (-1, 5, 9, 3, 4, []),
        (-1, 5, 9, 3, 4, [(3, 1, 100), (3, 8, 50)]),
        (-1, 5, 9, 3, 4, [(1, 4, 100)]),
        (-1, 3, 0, 3, 4, [(3, 4, 1000)]),
        (-1, 3, 0, 3, 4, [(3, 4, 1000), (3, 4, 2000)]),
        (-1, 0, 0, 3, 4, [(3, 1, 10), (9, 4, 20), (3, 4, 30)]),
        (-1, 0xE000, 0, 2, 7, [(2, 7, 500000)]),
        (-1, 233472, 0, 2, 7, [(2, 7, 0)]),
        (-1, -2, 0, 2, 7, [(2, 7, 100)]),
        (-1, 0x10000000, 0, 2, 7, [(2, 7, 1000)]),
        (-1, -2147483648, 0, 2, 7, [(2, 7, 40)]),
        (0, 2, 1000, 3, 4, [(3, 4, 50), (3, 4, 77)]),
        (1, 1, 80, 3, 4, [(3, 4, 10), (3, 4, 11)]),
        (-1, 6, 0, 3, 65541, [(3, 5, 80)]),
        (-1, 1, 0, 3, 65535, [(3, 65535, 90)]),
        (-1, 1, 0, 3, 65536, [(3, 0, 90)]),
        (-1, 0, 0, 255, 1, [(255, 1, 64)]),
        (-1, 4, 0, 1, 0, [(1, 0, 15), (1, 0, 16)]),
        (-1, 1, 0, 1, 2, [(1, 2, 18)]),
        (0, 0, 400, 1, 2, [(1, 2, 999)]),
    ]
    lines = []
    for recovered, level, base, region, model, bodies in cases:
        parts = [0, recovered, level, base, region, model, len(bodies)]
        for body in bodies:
            parts.extend(body)
        lines.append(' '.join(str(part) for part in parts))
    with tempfile.TemporaryDirectory(prefix='openspidey-venom-water-') as folder:
        cpp, binary = Path(folder) / 'reference.cpp', Path(folder) / 'reference'
        cpp.write_text(CPP)
        subprocess.run(['g++', '-std=c++17', '-O0', '-fwrapv', '-fno-stack-protector', '-m32', '-fno-pie', '-no-pie',
                        '-I', str(root / 'src'), '-I', str(root / 'tests/runtime'), str(cpp), '-o', str(binary)], check=True)
        output = subprocess.check_output([str(binary), str(args.original_exe.resolve())],
                                          input=(''.join(line + '\n' for line in lines)).encode())
    fixtures = []
    for case, line in zip(cases, output.decode().splitlines(), strict=True):
        recovered, level, base, region, model, bodies = case
        fixtures.append({
            'recovered': recovered, 'level': level, 'base': base, 'region': region, 'model': model,
            'bodies': [list(body) for body in bodies], 'expected': [int(part) for part in line.split()]})
    destination = root / 'modern/OpenSpidey.Tests/Fixtures/venom-water.json'
    destination.write_text(json.dumps(fixtures, separators=(',', ':')) + '\n')
    print(f'Captured {len(fixtures)} PC CVenom::AdjustWaterModel cases.')


if __name__ == '__main__':
    main()
