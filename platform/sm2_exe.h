#pragma once

#include "../src/my_types.h"

// Reads texts and tables out of the user's own Enter Electro program: the
// main program SLES_036.23 and the code module "shell" (shell.bin and
// shell.rel in CD.WAD). Nothing is run, only data is read.
// Addresses are the ones of the PS1 program. The shell module has no fixed
// address, here it sits at SM2_SHELL_BASE.
#define SM2_SHELL_BASE 0x805E0000u

// 1 when both files are there and are the version the addresses fit.
i32 Sm2_ExeReady(void);

// size bytes at a PS1 address, or null when they are outside the program.
const u8* Sm2_ExeData(u32 address, u32 size);
i32 Sm2_ExeWord(u32 address);
i32 Sm2_ExeHalf(u32 address);

// The text at an address. Never null, "" when there is none.
const char* Sm2_ExeText(u32 address);
// The text a pointer at an address points to.
const char* Sm2_ExeTextAt(u32 address);
