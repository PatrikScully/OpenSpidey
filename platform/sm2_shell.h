#pragma once

#include "../src/my_types.h"

class CMenu;

// The menus slide in until this is 0x180 (gShellMenuEase in shell.cpp).
#define G_MENU_EASE (*reinterpret_cast<i32*>(0x005512EC))

// The front end of Enter Electro (code module "shell" of the PS1 program).
// Screens that are the same in both games (difficulty, level select, load,
// save, options) are the ones in src/shell.cpp.

// Shell_DoShell (0x805F1EE8). flags[0]: back from a training level.
void Sm2_DoShell(const i32* flags);

// The company picture of the start (0x800776D4)
void Sm2_BootPicture(void);

// A line of text until a button (0x80079FB8)
void Sm2_ShowMessage(const char* text);
// The menu after e1m1 (0x8007B858). 1 = the player wants to train first.
i32 Sm2_FirstLevelMenu(void);

// The lines at the end of the pause menu (from 0x80019810).
void Sm2_PauseMenu(CMenu* menu);
// The level status for the marked line when the player leaves the level, or
// 0 when it is another line.
i32 Sm2_PauseMenuExit(CMenu* menu);
// Back to the training menus from a level or after e1m1
void Sm2_LeaveForTraining(i32 challenge);

// ------------------------------- shared by the screens (sm2_shell, _gallery)

// One frame: Begin, draw, Input, react, End.
i32 Sm2Shell_Begin(void);
// Mouse pointer, end of the picture, reads the controls.
void Sm2Shell_Input(void);
void Sm2Shell_End(i32 vblanks);
void Sm2Shell_Sync(void);

void Sm2Shell_Title(i32 x, const char* title);
void Sm2Shell_EaseTitle(i32* x);
i32 Sm2Shell_Back(void);
// Enter, the accept button, or a click on the marked line.
i32 Sm2Shell_Picked(CMenu* menu);
void Sm2Shell_CloseMenu(CMenu* menu);

struct SSm2ListLine
{
	const char* name;
	i32 off;              // is not in the list
	i32 locked;           // red, only makes a sound
	const char* hint[2];
	i32 hintY[2];
};
// A menu in the middle of the screen. Returns the line, -1 = back.
i32 Sm2Shell_List(const char* title, const SSm2ListLine* lines, i32 count, i32 line);

// A model that turns in a menu, shown by the camera of the menus.
void Sm2Shell_ResetCamera(void);
class CItem;
void Sm2Shell_RenderItem(CItem* item);
