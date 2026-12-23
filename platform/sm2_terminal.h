#pragma once

#include "../src/my_types.h"

struct Texture;

// The computer terminals of Enter Electro (code module "terminal", type 420).
// While one is active it covers the whole screen and takes the buttons.
class CSm2Terminal
{
	public:
		CSm2Terminal(i32 node);
		virtual ~CSm2Terminal(void);

		// both once per frame while it is active
		void Update(void);
		void Display(void);
		// for SPIDEY_SCRIPT: the button to press now to solve it, 0 for none
		virtual i32 Hint(void) const { return 0; }

	protected:
		// when the player starts to use it
		virtual void Open(void) {}
		virtual void Input(void) = 0;
		virtual void Draw(void) = 0;

		void SendPulse(void) const;
		void Close(void);

		i32 mNode;
		i32 mStarted;
		// how far the windows are open, in percent
		i32 mOpen;
		// 1 until all buttons of the last action are up again
		i32 mHeld;
};

// Makes the terminal of the current level, one per level.
void Sm2_CreateTerminal(const i16* pData, i32 node);
void Sm2_DeleteTerminal(void);

i32 Sm2_TerminalIsActive(void);
// Object script command 0x4719. Does nothing without a terminal.
void Sm2_SetTerminalActive(i32 active);

// Draws the used part of a texture on the screen of 512 by 240 dots. The PC
// functions for that show the whole texture, with the empty rows that it gets
// to be 16 or 32 high.
void Sm2_DrawPicture(f32 z, i32 x, i32 y, i32 w, i32 h, const Texture* texture);

void Sm2_UpdateTerminal(void);
void Sm2_DisplayTerminal(void);
i32 Sm2_TerminalHint(void);
