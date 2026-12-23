#pragma once

#include "../src/shell.h"
#include "../src/bit.h"

const i32 SM2_MAX_ARCS = 32;

// The model that stands in the menus of Enter Electro (CDummy, constructor
// 0x805E34C0, AI 0x805E3D30). The buttons, tracks and voices are the ones of
// the first game, the extra parts of the characters are new.
class CSm2Dummy : public CDummy
{
	public:
		// tracks are PS1 addresses of animation lists, 0 = none
		CSm2Dummy(const char* name, i32 type, i32 y, i32 anim,
			const u32* tracks, i32 voice);
		virtual ~CSm2Dummy(void) OVERRIDE;
		virtual void AI(void) OVERRIDE;

		// Draws the model, everything around it and the effects.
		void Render(void);
		// The costume was loaded again.
		void ModelLoaded(void);

	private:
		void moveArcs(void);

		u16 mTracks[5][32];
		SLight mLight;
		CBody* mParts[3];
		CWibbly* mArcs[SM2_MAX_ARCS];
		CGlow* mGlows[2];
};
