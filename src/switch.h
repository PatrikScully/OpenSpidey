#pragma once

#ifndef SWITCH_H
#define SWITCH_H

#include "export.h"
#include "ob.h"

class CSwitch : public CBody
{
	public:
		EXPORT CSwitch(i16 *,i32);
		EXPORT void SwitchInactive(void);
		EXPORT CVector* GetAutoAimTargetPointer(void);
		EXPORT void SwitchOff(void);
		EXPORT void SignalAttachedItems(void);
		EXPORT void SwitchOn(void);
		EXPORT void Flick(void);
		EXPORT void PulseLFA1Node(i32);

		EXPORT virtual ~CSwitch(void);
		EXPORT virtual void AI(void);

		PADDING(4);

		u32 field_F8;
		u16 field_FC;

		PADDING(2);

		i32 field_100;

		CItem* field_104;
		CItem* field_108;

		CVector field_10C;
		CVector field_118;
		u8 field_124;

#ifdef SPIDEY_STANDALONE
		// Enter Electro has more switch types, they only differ in these
		// bits (PS1 0x8005FC04): 1 stays on, 2 not by hand, 4 not by webs,
		// 8 not by impact webs, 0x10 not by the web pull. Always 0 in the
		// first game. SWITCH_MODE_FROM_DATA: the mode is the first word of
		// the switch data (type 432).
		u8 mMode;

		CSwitch(i16*, i32, i32 mode);
		void Init(i16*, i32);
		i32 CanFlick(void);
		i32 CanSelect(i32 aimed);
		void SetState(i32);

		PADDING(0x128-0x125-1);
#else
		PADDING(0x128-0x124-1);
#endif
};

#ifdef SPIDEY_STANDALONE
const i32 SWITCH_MODE_FROM_DATA = -1;
#endif

void validate_CSwitch(void);
EXPORT CSwitch* Switch_GetCSwitchObjectFromItem(CItem *);
EXPORT void Switch_SetVisible(bool, CItem*);
EXPORT void Switch_SetSwitchFaceFlags(CItem *);
void patch_switch(void);
#endif
