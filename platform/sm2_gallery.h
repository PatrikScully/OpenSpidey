#pragma once

#include "../src/my_types.h"

// The screens behind "gallery" and "special" of Enter Electro.
void Sm2_CharacterViewer(void);
void Sm2_MovieViewer(void);
void Sm2_ComicViewer(void);
void Sm2_HeadlineViewer(void);
void Sm2_StoryboardViewer(void);
void Sm2_PortfolioViewer(void);
void Sm2_CostumeViewer(void);
void Sm2_CreateSpider(void);
// course 0 to 6 of the challenges
void Sm2_ShowRecord(i32 course);

// Does what cheat n of the table at 0x800B3330 does.
void Sm2_Cheat(i32 n);
// 1 after the "all levels" cheat (0x800C21C4)
i32 Sm2_AllLevelsCheat(void);
