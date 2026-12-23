#pragma once

#include "../src/my_types.h"

class CVector;
class CSVector;
class CSuper;
class CTrapWebEffect;
class CKnottedWeb;

// The web types of Enter Electro (the module specweb.rel). The number is the
// one in CPlayer::field_5E8, 0 is the normal web.
enum ESm2Web
{
	SM2_WEB_FIRE = 1,
	SM2_WEB_TASER,
	SM2_WEB_ICE
};

// Functions 0, 3 and 6: the shot that flies.
void Sm2_FireSpecialWeb(i32 type, const CVector* hand, const CSVector* angles, i32 damage);
// Functions 1, 4 and 7: the small effect at the fists.
void Sm2_SpecialWebSparkle(i32 type, const CVector* pos);
// Functions 5 and 8: the web around an enemy. 0 for the other types, they use
// the class of the first game.
CTrapWebEffect* Sm2_NewTrapWeb(CSuper* body, i32 slot, i32 type);
// The virtual functions of the PS1 trap webs. 1 when the web did the work.
i32 Sm2_TrapWebAddStrand(CTrapWebEffect* web);
i32 Sm2_TrapWebBurst(CTrapWebEffect* web);
// Function 9: the dart that flies to a point.
void Sm2_FireTaserDart(const CVector* from, const CVector* to);
// Colour, sound and spark of a drawn web line (0x80028374).
void Sm2_StyleWebLine(CKnottedWeb* line, i32 type);
// 0x80040990: message 10 to every enemy that can hear it.
void Sm2_AlertBaddies(const CVector* pos, u32 radius);
