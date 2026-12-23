#pragma once

#include "../src/my_types.h"

class CBaddy;
class CPlatform;
struct SCommandPoint;

// The commands Enter Electro added to the level scripts (.trg command lists,
// 224 to 248, 306 and 307) and to the object scripts (0x41xx to 0x47xx).
// Addresses are from the PS1 program SLES-03623.

// Steps over the arguments of a new trigger command. args points behind the
// command word. Null when the command is not one of the new ones.
u16* Sm2_SkipTriggerCommand(u32 command, u16* args);

// Runs a new trigger command and returns the next one, null as above.
// point is the command point of the node, or null.
u16* Sm2_RunTriggerCommand(u32 command, u16* args, i32 node, SCommandPoint* point);

// SendKill with mode 2: a flash, then the object is gone.
void Sm2_KillWithFlash(class CBody* body);

// The message text with the names of the keys in place of the names of the
// PS1 buttons. Returns a static buffer.
char* Sm2_KeyNamesInText(const char* text);

// New object script commands. The result of ExecuteCommand, or -1 when the
// command is not new.
i32 Sm2_RunBaddyCommand(CBaddy* baddy, u16 command);
i32 Sm2_RunPlatformCommand(CPlatform* platform, u16 command);

// The web type of CPlayer +0x618: 0 or 1 normal and fire, 2 taser, 3 ice.
void Sm2_SetSpecialWeb(i32 type);
i32 Sm2_GetSpecialWeb(void);

// Script variables of an object: its death pulse goes only to the linked node
// that is farthest from the player or nearest to him (0x80065E14).
enum { SM2_PULSE_FARTHEST = 0x2400, SM2_PULSE_NEAREST = 0x2401 };
void Sm2_PulseOneLink(const u16* links, i32 kind);
