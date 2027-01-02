// Language module against a made up disc folder, no game files needed:
//   g++ -m32 -w -DSPIDEY_STANDALONE tests/platform/language.cpp -o language && ./language
#include "../../platform/language.cpp"

#include <sys/stat.h>
#include <sys/wait.h>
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
	for (i32 i = 0; i < COUNT_OF(gLanguageTexts); i++)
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

// Its discs are in the folder sm2. A process plays one game, so this runs in
// its own.
static void testEnterElectro(const char* folder)
{
	fflush(stdout);
	i32 child = fork();
	if (child)
	{
		i32 result = 1;
		waitpid(child, &result, 0);
		CHECK(result == 0);
		return;
	}
	gGame = PLAT_GAME_SM2;
	gFailed = 0;
	gLang = -1;
	memset(gTexts, 0, sizeof(gTexts));
	memset(gHash, 0, sizeof(gHash));
	gFoundCount = 0;
	CHECK(COUNT_OF(gSm2OwnTexts) + COUNT_OF(gOwnTexts) + COUNT_OF(gSm2LanguageTexts) <= MAX_TEXTS);
	CHECK(COUNT_OF(gOwnTexts) + COUNT_OF(gLanguageTexts) <= MAX_TEXTS && COUNT_OF(gLanguageFiles) <= MAX_FILES);

	memset(gProgram + 0x20, 0, sizeof(gProgram) - 0x20);
	for (i32 i = 0; i < COUNT_OF(gSm2LanguageTexts); i++)
	{
		u32 place = gSm2LanguageTexts[i].places[1][0];
		if (!strcmp(gSm2LanguageTexts[i].english, "Thugs defeated:") && place >> 24 == 2)
			strcpy(reinterpret_cast<char*>(gArchive + (place & 0xFFFFFF)), "Ganoven: xxx");
		if (!strcmp(gSm2LanguageTexts[i].english, "Total points:") && place >> 24 == 2)
			strcpy(reinterpret_cast<char*>(gArchive + (place & 0xFFFFFF)), "Punkte:  xxx");
		if (!strcmp(gSm2LanguageTexts[i].english, "game over"))
			strcpy(reinterpret_cast<char*>(gProgram + place), "Ende");
	}
	const u32 starts = 0x800A5378 - 0x80010000 + 0x800, lengths = 0x800A5444 - 0x80010000 + 0x800;
	i32 track = -1;
	for (i32 i = 815; i >= 0; i--)
	{
		if (gSm2LanguageVoices[1][i >> 3] & (1 << (i & 7)))
			track = i;
	}
	const i32 start = 5, length = 2;
	memcpy(gProgram + starts + track / 16 * 4, &start, 4);
	memcpy(gProgram + lengths + track * 4, &length, 4);
	CHECK(!mkdir("sm2", 0755) && !mkdir("sm2/de", 0755) && !mkdir("sm2/de/HEADLINE", 0755));
	putFile("sm2/de/SLES_036.25", gProgram, sizeof(gProgram));
	putFile("sm2/de/HEADLINE/HL_E2M1.STR", "x", 1);
	putFile("sm2/de/CD.WAD", gArchive, sizeof(gArchive));
	static const u8 hed[] = "training.bin\0\0\0\0\0\0\0\0\0\0\1\0\xFF";
	putFile("sm2/de/CD.HED", hed, sizeof(hed) - 1);

	// the languages are found once, at the start
	for (i32 i = 0; i < THE_GAME.numLanguages; i++)
	{
		char path[1024];
		languagePath(path, i, THE_GAME.languages[i].program);
		if (!access(path, R_OK))
			gFound[gFoundCount++] = i;
	}
	const char* const hint[3] = { "Use it", "Dr\xFC\xFFke \xA4\xFF f\xFC\xFF" "fmal \xDC\xFF" "er gr\xFC\xFF" "en", "Appuie" };
	CHECK(Lang_Count() == 2 && Lang_Current() == 0 && !Lang_Suffix());
	SAME(Lang_ScriptText(hint), "Use it");
	SAME(Lang_MovieFile("HEADLINE/HL_E2M1.STR"), "HEADLINE/HL_E2M1.STR");
	CHECK(Lang_Glyph(73, 0xC2) == -1);

	Lang_Select(1);
	SAME(Lang_Name(1), "Deutsch");
	SAME(Lang_Suffix(), "pg");
	SAME(Lang_Text("GAME OVER"), "Ende");
	SAME(Lang_Text("card"), "Card");
	SAME(Lang_Text("Hostage Lost"), "Geisel verloren");
	SAME(Lang_Text("language"), "Sprache");
	SAME(Lang_Text("Thugs defeated: 012"), "Ganoven: 012");
	SAME(Lang_Text("Total points: -005"), "Punkte: -005");
	// letters that the disc lost, but not the space behind a button
	SAME(Lang_ScriptText(hint), "Dr\xFC" "cke \xA4\xFF f\xFC" "nfmal \xDC" "ber gr\xFC" "nen");
	CHECK(strstr(Lang_MovieFile("HEADLINE/HL_E2M1.STR"), "/sm2/de/HEADLINE/HL_E2M1.STR") != 0);
	SAME(Lang_MovieFile("CINEMAS/E1M0.STR"), "CINEMAS/E1M0.STR");
	CHECK(Lang_Glyph(73, 0xC2) == 0x2F);
	char path[1024];
	u32 first, end;
	i32 offset;
	CHECK(Lang_Voice(track, path, &first, &end) && first == 80 && end == 112 && strstr(path, "/sm2/de/COMPILED.XA"));
	CHECK(!Lang_MovieSound("L1M1.bik", path, &offset));
	snprintf(path, sizeof(path), "%s/sm2/selected.txt", folder);
	CHECK(!access(path, R_OK));
	fflush(stdout);
	_exit(gFailed != 0);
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
	SAME(Lang_Text("press %s to continue."), "Appuyez sur %s pour continuer.");
	SAME(Lang_Text("touch Jump"), "Saut");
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
	const i32 numOwn = numOwnTexts();
	for (i32 i = 0; i < numOwn + COUNT_OF(gLanguageTexts); i++)
	{
		if (i < numOwn || gLanguageTexts[i - numOwn].places[0][0] >> 24 == 0)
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

	testEnterElectro(folder);

	char command[64];
	snprintf(command, sizeof(command), "rm -r %s", folder);
	CHECK(!system(command));
	printf(gFailed ? "%d checks failed\n" : "language: all checks passed\n", gFailed);
	return gFailed != 0;
}
