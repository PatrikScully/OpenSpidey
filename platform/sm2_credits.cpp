#include "sm2_credits.h"
#include "language.h"

#include <cstdio>
#include <cstring>

#include "../src/bit.h"
#include "../src/dcfileio.h"
#include "../src/mem.h"
#include "../src/mess.h"
#include "../src/ps2redbook.h"
#include "../src/pshell.h"

const i32 MAX_LINES = 500;
const i32 LINE_STEP = 15;
const i32 SCREEN_BOTTOM = 276;

struct SCreditLine
{
	u8 mRgb[3];
	char mText[40];
};

class CSm2Credits : public CSpecialDisplay
{
	public:
		CSm2Credits(void);
		virtual ~CSm2Credits(void);
		virtual void Move(void);
		virtual void Display(void);

		SCreditLine mLines[MAX_LINES];
		i32 mNumLines;
		i32 mTop;
		i32 mScroll;
		i32 mLastTime;
};

// @Ok
static const char* skipBlanks(const char* p)
{
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',')
		p++;
	return p;
}

// @Ok
// 0x80420078. A line may start with its colour, "(r, g, b)", and "#" ends
// the text.
CSm2Credits::CSm2Credits(void)
{
	this->mNumLines = 0;
	this->mTop = 0;
	this->mScroll = 0;
	this->mLastTime = G_TIMER_RELATED;
	Redbook_XAStop();

	u32 length = 0;
	u8* translated = Lang_File("credits.txt", &length);
	i32 size = translated ? static_cast<i32>(length) : FileIO_Open("credits.txt");
	if (size <= 0)
		return;
	char* text = static_cast<char*>(Mem_NewTop(size + 1));
	if (translated)
		memcpy(text, translated, size);
	else
	{
		FileIO_Load(text);
		FileIO_Sync();
	}
	delete[] translated;
	text[size] = 0;

	u8 rgb[3] = { 0x80, 0x80, 0x80 };
	const char* p = text;
	while (*p && *p != '#' && this->mNumLines < MAX_LINES)
	{
		if (*p == '(')
		{
			p++;
			for (i32 i = 0; i < 3; i++)
			{
				p = skipBlanks(p);
				i32 value = 0;
				while (*p >= '0' && *p <= '9')
					value = value * 10 + *p++ - '0';
				rgb[i] = static_cast<u8>(value);
			}
			p = skipBlanks(p);
			if (*p)
				p++;
		}
		SCreditLine* line = &this->mLines[this->mNumLines++];
		memcpy(line->mRgb, rgb, sizeof(rgb));
		u32 length = 0;
		while (*p && *p != '\r')
		{
			if (length + 1 < sizeof(line->mText))
				line->mText[length++] = *p;
			p++;
		}
		line->mText[length] = 0;
		for (i32 skip = 0; skip < 2 && *p; skip++)
			p++;
	}
	Mem_Delete(text);
	Redbook_XAPlay(0x31, 0xF, 0xFA);
}

// @Ok
CSm2Credits::~CSm2Credits(void)
{
	Mess_DeleteAll();
}

// @Ok
// 0x804204EC. The PS1 game moves 0x1333 per frame of two ticks (a guess, it
// makes the text as long as the music).
void CSm2Credits::Move(void)
{
	i32 now = G_TIMER_RELATED;
	this->mScroll -= (now - this->mLastTime) * 0x1333 / 2;
	this->mLastTime = now;
	while (this->mScroll < -LINE_STEP * 0x1000 && this->mTop < this->mNumLines)
	{
		this->mScroll += LINE_STEP * 0x1000;
		this->mTop++;
	}
}

// @Ok
// 0x80420550
void CSm2Credits::Display(void)
{
	PShell_DefaultText();
	Mess_SetTextJustify(1);
	i32 y = this->mScroll >> 12;
	for (i32 i = this->mTop; i < this->mNumLines && y < SCREEN_BOTTOM; i++, y += LINE_STEP)
	{
		const SCreditLine* line = &this->mLines[i];
		if (!line->mText[0])
			continue;
		Mess_SetRGB(line->mRgb[0], line->mRgb[1], line->mRgb[2], 0);
		Mess_SetRGBBottom(line->mRgb[0], line->mRgb[1], line->mRgb[2]);
		Mess_DrawText(40, y, line->mText, 0, 0x1000);
	}
}

// @Ok
void Sm2_StartCredits(void)
{
	new CSm2Credits();
}
