"""Capture CSimpleTexturedRibbon against SpideyPC.exe.

The original constructor (0x40A460), SetNumFaces (0x40A5B0), SetTexture (0x40A6D0), SetOpaque (0x40A6B0),
SetRGB (0x40A920), SetWidth (0x40A970), SetWidthi (0x40A9B0) and destructor (0x40A510) run on zeroed
objects. DCMem_New and Mem_Delete are calloc/free. Display (0x40AA00) is not invoked: it is the
special-display projector, and these cases cover the spine the projector reads.
"""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

CPP = r'''
#include "original_executable.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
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
void* memNew(unsigned size, int, int, int, int) { return std::calloc(1, size ? size : 1); }
void memDelete(void* p) { std::free(p); }
void assertNoop(int, const char*) {}
struct Tex { unsigned char u0, v0; unsigned short clut; unsigned char u1, v1; unsigned short page;
    unsigned char u2, v2, u3, v3; unsigned texwin; };
static_assert(offsetof(Tex, texwin) == 12, "Texture::TexWin");
using Ctor = void* (__attribute__((thiscall)) *)(void*, int);
using SetTex = void (__attribute__((thiscall)) *)(void*, Tex*);
using SetOp = void (__attribute__((thiscall)) *)(void*);
using SetRgb = void (__attribute__((thiscall)) *)(void*, unsigned char, unsigned char, unsigned char);
using SetW = void (__attribute__((thiscall)) *)(void*, unsigned short);
using SetWi = void (__attribute__((thiscall)) *)(void*, int, unsigned short);
using Dtor = void (__attribute__((thiscall)) *)(void*);
Ctor construct; SetTex setTexture; SetOp setOpaque; SetRgb setRgb; SetW setWidth; SetWi setWidthi; Dtor destroy;
struct Rib { unsigned char* obj; bool alive; };
std::vector<Rib> ribbons;
void*& listHead() { return *reinterpret_cast<void**>(0x56EB34); }
int& listCount() { return *reinterpret_cast<int*>(0x56EB48); }
int indexOf(void* p) {
    if (!p) return -1;
    for (unsigned i = 0; i < ribbons.size(); i++) if (ribbons[i].obj == p) return (int)i;
    std::cerr << "ribbon pointer is not in this case\n"; std::exit(1);
}
void resetList() { listHead() = nullptr; listCount() = 0; ribbons.clear(); }
std::string snapshot() {
    std::ostringstream out;
    out << "{\"head\":" << indexOf(listHead()) << ",\"bits\":" << listCount() << ",\"ribbons\":[";
    for (unsigned i = 0; i < ribbons.size(); i++) {
        if (i) out << ',';
        if (!ribbons[i].alive) { out << "{\"alive\":0}"; continue; }
        unsigned char* p = ribbons[i].obj;
        int faces = at<unsigned short>(p, 0x3C);
        out << "{\"alive\":1,\"faces\":" << faces << ",\"display\":" << at<unsigned short>(p, 0x3E);
        out << ",\"protected\":" << (int)p[0x3A];
        out << ",\"friction\":[" << (int)p[0x34] << ',' << (int)p[0x35] << ',' << (int)p[0x36] << ']';
        out << ",\"prev\":" << indexOf(at<void*>(p, 4)) << ",\"next\":" << indexOf(at<void*>(p, 8));
        unsigned char* tex = at<unsigned char*>(p, 0x40);
        unsigned char* pts = at<unsigned char*>(p, 0x44);
        unsigned* colours = at<unsigned*>(p, 0x48);
        out << ",\"faces_data\":[";
        for (int f = 0; f < faces; f++) {
            unsigned char* t = tex + f * 32;
            if (f) out << ',';
            out << "{\"code\":" << *(unsigned short*)t << ",\"param\":" << *(unsigned short*)(t + 2) << ",\"corners\":[";
            for (int b = 0; b < 8; b++) out << (b ? "," : "") << (int)t[4 + b];
            out << "],\"pad\":[" << *(unsigned short*)(t + 12) << ',' << *(unsigned short*)(t + 14) << ']';
            out << ",\"uv\":[" << (int)t[16] << ',' << (int)t[17] << ',' << *(unsigned short*)(t + 18)
                << ',' << (int)t[20] << ',' << (int)t[21] << ',' << *(unsigned short*)(t + 22)
                << ',' << (int)t[24] << ',' << (int)t[25] << ',' << (int)t[26] << ',' << (int)t[27]
                << ',' << *(unsigned*)(t + 28) << "]}";
        }
        out << "],\"colours\":[";
        for (int n = 0; n < faces + 1; n++) out << (n ? "," : "") << colours[n];
        out << "],\"widths\":[";
        for (int n = 0; n < faces + 1; n++) out << (n ? "," : "") << *(unsigned*)(pts + n * 28 + 24);
        out << "],\"points\":[";
        for (int n = 0; n < faces + 1; n++) {
            unsigned char* s = pts + n * 28;
            if (n) out << ',';
            out << '[' << *(int*)s << ',' << *(int*)(s + 4) << ',' << *(int*)(s + 8) << ']';
        }
        out << "]}";
    }
    out << "]}";
    return out.str();
}
std::string stepJson(const std::vector<long long>& args, const std::string& op) {
    std::ostringstream out;
    out << "[\"" << op << '"';
    for (long long value : args) out << ',' << value;
    out << ']';
    return out.str();
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    original_executable::loadOriginalImage(argv[1]);
    neutralizeSeh(0x40A3D0, 0x40AA00);
    plant(0x4581A0, (void*)&memNew); plant(0x458210, (void*)&memDelete); plant(0x4015B0, (void*)&assertNoop);
    construct = (Ctor)0x40A460; setTexture = (SetTex)0x40A6D0; setOpaque = (SetOp)0x40A6B0;
    setRgb = (SetRgb)0x40A920; setWidth = (SetW)0x40A970; setWidthi = (SetWi)0x40A9B0; destroy = (Dtor)0x40A510;
    std::cout << "{\"cases\":[";
    bool firstCase = true;
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string op; ss >> op;
        if (op == "case") {
            if (!ribbons.empty()) { std::cerr << "case started before the previous one ended\n"; return 1; }
            resetList();
            if (!firstCase) std::cout << ',';
            firstCase = false;
            std::cout << "{\"steps\":[";
            bool firstStep = true;
            std::vector<std::string> checks;
            while (std::getline(std::cin, line)) {
                if (line.empty()) continue;
                std::stringstream step(line);
                step >> op;
                std::vector<long long> args; long long value; while (step >> value) args.push_back(value);
                if (op == "end") break;
                if (!firstStep) std::cout << ',';
                firstStep = false;
                std::cout << stepJson(args, op);
                auto need = [&](unsigned n) { if (args.size() != n) { std::cerr << "bad " << op << "\n"; std::exit(1); } };
                auto rib = [&](int id) -> Rib& {
                    if (id < 0 || id >= (int)ribbons.size() || !ribbons[id].alive) { std::cerr << "bad ribbon\n"; std::exit(1); }
                    return ribbons[id];
                };
                if (op == "new") { need(1); auto* obj = (unsigned char*)std::calloc(1, 0x4C); construct(obj, (int)args[0]); ribbons.push_back({obj, true}); }
                else if (op == "protect") { need(1); rib((int)args[0]).obj[0x3A] = 1; }
                else if (op == "texture") { need(12); Tex tex{(unsigned char)args[1], (unsigned char)args[2], (unsigned short)args[3],
                    (unsigned char)args[4], (unsigned char)args[5], (unsigned short)args[6], (unsigned char)args[7],
                    (unsigned char)args[8], (unsigned char)args[9], (unsigned char)args[10], (unsigned)args[11]};
                    setTexture(rib((int)args[0]).obj, &tex); }
                else if (op == "opaque") { need(1); setOpaque(rib((int)args[0]).obj); }
                else if (op == "rgb") { need(4); setRgb(rib((int)args[0]).obj, (unsigned char)args[1], (unsigned char)args[2], (unsigned char)args[3]); }
                else if (op == "width") { need(2); setWidth(rib((int)args[0]).obj, (unsigned short)args[1]); }
                else if (op == "widthi") { need(3); setWidthi(rib((int)args[0]).obj, (int)args[1], (unsigned short)args[2]); }
                else if (op == "point") { need(5); int* s = (int*)(at<unsigned char*>(rib((int)args[0]).obj, 0x44) + args[1] * 28);
                    s[0] = (int)args[2]; s[1] = (int)args[3]; s[2] = (int)args[4]; }
                else if (op == "pointy") { need(3); *(int*)(at<unsigned char*>(rib((int)args[0]).obj, 0x44) + args[1] * 28 + 4) = (int)args[2]; }
                else if (op == "delete") { need(1); Rib& item = rib((int)args[0]); destroy(item.obj); item.alive = false; }
                else if (op == "check") { need(0); checks.push_back(snapshot()); }
                else { std::cerr << "unknown " << op << "\n"; return 1; }
            }
            std::cout << "],\"checks\":[";
            for (unsigned i = 0; i < checks.size(); i++) std::cout << (i ? "," : "") << checks[i];
            std::cout << "]}";
            for (Rib& item : ribbons) if (item.alive) destroy(item.obj);
            if (listHead() || listCount()) { std::cerr << "display list leaked\n"; return 1; }
            for (Rib& item : ribbons) std::free(item.obj);
            ribbons.clear();
        }
    }
    std::cout << "]}\n";
}
'''

TEXTURE = (11, 22, 0x1234, 33, 44, 0x5678, 55, 66, 77, 88, 0x9ABCDEF0)


def texture(ribbon):
    return ("texture", ribbon, *TEXTURE)


def script():
    slink = [
        ("new", 6), ("protect", 0), texture(0), ("opaque", 0), ("rgb", 0, 106, 17, 152), ("width", 0, 10), ("check",),
        ("widthi", 0, 0, 30), ("widthi", 0, 6, 1), ("widthi", 0, 3, 0x1ABCD),
        ("point", 0, 2, 4096, -8192, 12288), ("pointy", 0, 2, 1000), ("check",),
        ("delete", 0), ("check",),
    ]
    climb_points = [("point", 0, i, 1000 + i, -2000, 3000) for i in range(10)]
    climb = [
        ("new", 9), ("protect", 0), texture(0), ("opaque", 0), ("rgb", 0, 106, 17, 152), ("width", 0, 30), ("check",),
        *climb_points, ("pointy", 0, 0, -500000), ("pointy", 0, 9, 42), ("widthi", 0, 8, 17), ("widthi", 0, 9, 1),
        ("check",),
    ]
    negative = [("new", 2), ("width", 0, -1), ("check",), ("widthi", 0, 1, 7), ("check",)]
    return [
        [("new", 6), ("check",), ("delete", 0), ("check",)],
        [("new", 9), ("check",)],
        [("new", 1), ("width", 0, 65535), ("rgb", 0, 1, 2, 3), ("check",)],
        slink,
        climb,
        [("new", 6), ("new", 9), ("check",), ("delete", 0), ("check",), ("delete", 1), ("check",)],
        [("new", 6), ("new", 4), ("check",), ("delete", 1), ("check",), ("delete", 0), ("check",)],
        negative,
    ]


def emit(cases):
    lines = []
    for case in cases:
        lines.append("case")
        for step in case:
            lines.append(" ".join(str(part) for part in step))
        lines.append("end")
    return "\n".join(lines) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original-exe", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    cases = script()
    with tempfile.TemporaryDirectory(prefix="openspidey-simby-ribbon-") as folder:
        cpp, binary = Path(folder) / "reference.cpp", Path(folder) / "reference"
        cpp.write_text(CPP)
        subprocess.run(["g++", "-m32", "-std=c++17", "-O0", "-fno-pie", "-no-pie", "-fwrapv",
                        "-I", str(root / "src"), "-I", str(root / "tests/runtime"),
                        str(cpp), "-o", str(binary)], check=True)
        completed = subprocess.run([str(binary), str(args.original_exe)], input=emit(cases),
                                    text=True, capture_output=True, check=False)
        if completed.returncode != 0:
            raise SystemExit(completed.stderr or completed.stdout or f"oracle exited {completed.returncode}")
    fixture = json.loads(completed.stdout)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(fixture, indent=2) + "\n")
    checks = sum(len(case["checks"]) for case in fixture["cases"])
    print(f"wrote {len(fixture['cases'])} cases, {checks} checks to {args.output}")


if __name__ == "__main__":
    main()
