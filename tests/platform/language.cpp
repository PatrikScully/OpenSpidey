// Language module against a made up disc folder, no game files needed:
//   g++ -m32 -w -DSPIDEY_STANDALONE tests/platform/language.cpp -o language && ./language
#include "../../platform/language.cpp"

#include <sys/stat.h>
#include <unistd.h>

static i32 gFailed, gGame = PLAT_GAME_SM1, gPictureSize;
i32 Plat_GameId(void) { return gGame; }
void Sm2_PictureReplace(i32, const u8*, u32 size) { gPictureSize = size; }
char* Sm2_KeyNamesInText(const char* text) { return const_cast<char*>(text); }

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); gFailed++; } } while (0)
#define SAME(a, b) CHECK(!strcmp(a, b))

static u8 gProgram[0x100000], gArchive[0x20000];
const u32 TRAINING = 16;    // place of training.bin in the archive

static void putText(const char* english, i32 language, i32 line, const char* text)
{
	for (i32 i = 0; i < DISC_TEXTS; i++)
	{
		if (strcmp(gLanguageTexts[i].english, english))
			continue;
		u32 place = gLanguageTexts[i].places[language][line];
		u8* file = place >> 24 ? gArchive + TRAINING : gProgram;
		CHECK(place && (place >> 24 == 0 || !strcmp(gLanguageFiles[place >> 24], "training.bin")));
		strcpy(reinterpret_cast<char*>(file + (place & 0xFFFFFF)), text);
		return;
	}
	CHECK(!"text is in the table");
}

static void putFile(const char* name, const void* data, u32 size)
{
	FILE* file = fopen(name, "wb");
	fwrite(data, 1, size, file);
	fclose(file);
}

int main()
{
	char folder[] = "/tmp/language-test-XXXXXX";
	CHECK(mkdtemp(folder) && !chdir(folder) && !mkdir("fr", 0755) && !mkdir("fr/CINEMAS", 0755));

	const u32 base = 0x80010000;
	memcpy(gProgram + 0x18, &base, 4);
	putText("game over", 0, 0, "Partie terminee");
	putText("Score:", 0, 0, "Score :   ");
	// two PC lines, one on this disc
	putText("train your survival skills. try to", 0, 0, "erste");
	putText("train your survival skills. try to", 0, 1, "zweite");
	// a voice track
	const u32 starts = gLanguages[0].starts - base + 0x800, lengths = gLanguages[0].lengths - base + 0x800;
	const i32 start = 7, length = 3, none = -1;
	memcpy(gProgram + starts + 2 * 4, &start, 4);        // group 2
	memcpy(gProgram + lengths + 33 * 4, &length, 4);     // track 33
	memcpy(gProgram + lengths + 34 * 4, &none, 4);
	putFile("fr/SLES_028.87", gProgram, sizeof(gProgram));
	putFile("fr/CINEMAS/L1M1.STR", "x", 1);
	memcpy(gArchive, "junkbiospicture", 15);
	putFile("fr/CD.WAD", gArchive, sizeof(gArchive));
	static const u8 hed[] = "charbio.dat\0\4\0\0\0\4\0\0\0" "TITLEPF.BMR\0\10\0\0\0\7\0\0\0"
		"training.bin\0\0\0\0\20\0\0\0\0\0\1\0\xFF";
	putFile("fr/CD.HED", hed, sizeof(hed) - 1);
	setenv("SPIDEY_LANGUAGE_DIR", folder, 1);
	unsetenv("SPIDEY_LANGUAGE");

	// English until a language is chosen
	CHECK(Lang_Count() == 2 && Lang_Current() == 0);
	SAME(Lang_Name(0), "English");
	SAME(Lang_Text("game over"), "game over");
	CHECK(!Lang_Message("game over"));
	CHECK(Lang_FitScale(900, 4096) == 4096);
	u32 size = 0, first, end;
	i32 offset;
	char path[1024];
	CHECK(!Lang_File("charbio.dat", &size) && !Lang_Voice(33, path, &first, &end) && !Lang_MovieSound("L1M1.bik", path, &offset));

	Lang_Select(1);
	CHECK(Lang_Current() == 1);
	char code[8] = "";
	FILE* saved = fopen("selected.txt", "r");
	CHECK(saved && fscanf(saved, "%7s", code) == 1);
	fclose(saved);
	SAME(code, "fr");

	SAME(Lang_Text("game over"), "Partie terminee");
	SAME(Lang_Text("GAME Over"), "Partie terminee");
	SAME(Lang_Text("game overs"), "game overs");
	SAME(Lang_Text(""), "");
	SAME(Lang_Text("Score: 00120"), "Score : 00120");
	SAME(Lang_Text("button 3"), "bouton 3");
	SAME(Lang_Text("button 12x"), "button 12x");
	SAME(Lang_Text("display options"), "affichage");
	SAME(Lang_Text("resolution"), "r\351solution");
	SAME(Lang_Text("train your survival skills. try to"), "erste");
	SAME(Lang_Text("dodge and avoid your opponents for"), "zweite");
	SAME(Lang_Text("as long as you can!"), "");
	SAME(Lang_Message("in mid-air to Swing"), "");

	CHECK(Lang_FitScale(400, 4096) == 4096 && Lang_FitScale(992, 4096) == 2048);
	Lang_SetMaxWidth(200);
	CHECK(Lang_FitScale(400, 4096) == 2048);
	Lang_SetMaxWidth(0);

	// first accent, small letters, last accent, signs of the title font
	CHECK(Lang_Glyph(73, 0xC2) == 0x2F && Lang_Glyph(70, 0xE2) == 0x2B && Lang_Glyph(69, 0xA1) == 0x44);
	CHECK(Lang_Glyph(54, 0xC4) == 29 && Lang_Glyph(54, '-') == 26 && Lang_Glyph(54, '\'') == LANG_GLYPH_BLANK);
	CHECK(Lang_Glyph(54, 'a') == -1 && Lang_Glyph(73, '\'') == -1 && Lang_Glyph(73, 0xA5) == -1);

	u8* data = Lang_File("CHARBIO.DAT", &size);
	CHECK(data && size == 4 && !memcmp(data, "bios", 4));
	delete[] data;
	CHECK(!Lang_File("charbio.da", &size) && !Lang_File("charbio.dat2", &size));
	Lang_Picture("data\\title.bmp", 1);
	CHECK(gPictureSize == 7);
	gPictureSize = 0;
	Lang_Picture("l1cov.bmp", 1);
	CHECK(!gPictureSize);

	CHECK(Lang_Voice(33, path, &first, &end) && first == 7 * 16 && end == 10 * 16);
	CHECK(!Lang_Voice(34, path, &first, &end) && !Lang_Voice(-1, path, &first, &end) && !Lang_Voice(1264, path, &first, &end));
	CHECK(Lang_MovieSound("L1M1.bik", path, &offset) && offset == 1100 && strstr(path, "/fr/CINEMAS/L1M1.STR"));
	CHECK(!Lang_MovieSound("L1M2.bik", path, &offset) && !Lang_MovieSound("ATVILOGO.bik", path, &offset));

	// every text of the program can be found
	for (i32 i = 0; i < TEXTS; i++)
	{
		if (i < OWN_TEXTS || gLanguageTexts[i - OWN_TEXTS].places[0][0] >> 24 == 0)
			CHECK(findText(english(i), strlen(english(i))) >= 0 && strlen(gTexts[i]) < MAX_TEXT);
	}

	// a cut off file must not be read behind its end
	putFile("fr/SLES_028.87", gProgram, 0x900);
	Lang_Select(0);
	SAME(Lang_Text("game over"), "game over");
	Lang_Select(1);
	SAME(Lang_Text("game over"), "game over");
	SAME(Lang_Text("display options"), "affichage");
	CHECK(!Lang_Voice(33, path, &first, &end));

	char command[64];
	snprintf(command, sizeof(command), "rm -r %s", folder);
	CHECK(!system(command));
	printf(gFailed ? "%d checks failed\n" : "language: all checks passed\n", gFailed);
	return gFailed != 0;
}
