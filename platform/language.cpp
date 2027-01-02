#include "language.h"
#include "game_id.h"
#include "sm2_picture.h"
#include "sm2_script.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

const i32 LANGUAGES = 4;

struct SLanguageText
{
	const char* english;
	// a sentence can have other line breaks in every language
	u8 line, lines;
	u32 places[LANGUAGES][4];
};

#include "language_table.inc"
#include "language_table_sm2.inc"

struct SLanguage
{
	const char* code;
	const char* name;       // Windows-1252, like the texts of the discs
	const char* program;
	const char* suffix;     // of the pictures
	// voice tables in the program: a start for every 16 tracks, then a length
	// for every track. 0 = English voices
	u32 starts, lengths;
	i32 wide;               // 32 bit numbers, else 16
};

static const SLanguage gLanguages[LANGUAGES] =
{
	{ "fr", "Fran\347ais", "SLES_028.87", "pf", 0x80098C1C, 0x80098D58, 1 },
	{ "de", "Deutsch",     "SLES_028.88", "pg", 0x80098950, 0x800989F0, 0 },
	{ "it", "Italiano",    "SLES_028.89", "pi", 0, 0, 0 },
	{ "es", "Espa\361ol",  "SLES_028.90", "ps", 0, 0, 0 },
};

static const SLanguage gSm2Languages[] =
{
	{ "fr", "Fran\347ais", "SLES_036.24", "pf", 0x800A554C, 0x800A5618, 1 },
	{ "de", "Deutsch",     "SLES_036.25", "pg", 0x800A5378, 0x800A5444, 1 },
};

// Our own translations, for texts that only the PC version or OpenSpidey has
// and for the few places where the disc text does not fit. They win over the
// texts of the disc. UTF-8.
struct SOwnText
{
	const char* english;
	const char* text[LANGUAGES];
};

static const SOwnText gOwnTexts[] =
{
	// options
	{ "language", { "langue", "Sprache", "lingua", "idioma" } },
	{ "choose the language of the game", { "choisir la langue du jeu", "Sprache des Spiels wählen",
		"scegli la lingua del gioco", "elegir el idioma del juego" } },
	{ "file system", { "sauvegardes", "Spielstände", "salvataggi", "partidas guardadas" } },
	{ "load or save a game", { "charger ou sauvegarder une partie", "Spiel laden oder speichern",
		"carica o salva una partita", "cargar o guardar una partida" } },
	{ "keyboard configuration", { "configuration du clavier", "Tastaturbelegung",
		"configurazione tastiera", "configurar teclado" } },
	{ "joystick configuration", { "configuration de la manette", "Controllerbelegung",
		"configurazione controller", "configurar mando" } },
	{ "display options", { "affichage", "Anzeige", "schermo", "pantalla" } },
	{ "change keyboard configuration", { "modifier les touches du clavier", "Tastaturbelegung ändern",
		"cambia i tasti della tastiera", "cambiar las teclas del teclado" } },
	{ "change display settings", { "modifier l'affichage", "Anzeige-Einstellungen ändern",
		"cambia le impostazioni dello schermo", "cambiar los ajustes de pantalla" } },
	{ "initial settings", { "réglages initiaux", "Grundeinstellungen", "impostazioni iniziali", "ajustes iniciales" } },
	{ "restore default settings", { "réglages par défaut", "Standard wiederherstellen",
		"ripristina predefinite", "restaurar ajustes" } },
	{ "resolution", { "résolution", "Auflösung", "risoluzione", "resolución" } },
	{ "colour depth", { "couleurs", "Farbtiefe", "colori", "colores" } },
	{ "color depth", { "couleurs", "Farbtiefe", "colori", "colores" } },
	{ "brightness", { "luminosité", "Helligkeit", "luminosità", "brillo" } },
	{ "screen size", { "taille de l'écran", "Bildgröße", "dimensioni schermo", "tamaño de pantalla" } },
	{ "software renderer", { "rendu logiciel", "Software-Renderer", "rendering software", "render por software" } },
	// the controls that only the PC version has in its list
	{ "aim", { "viser", "Zielen", "mira", "apuntar" } },
	{ "zipline", { "monter au fil", "Hochziehen", "sali", "trepar" } },
	{ "swing", { "se balancer", "Schwingen", "dondola", "balancearse" } },
	{ "none", { "aucune", "keine", "nessuno", "ninguna" } },
	{ "button", { "bouton", "Taste", "pulsante", "botón" } },
	{ "please insert a normal controller", { "veuillez brancher une manette normale",
		"bitte einen normalen Controller anschließen", "inserisci un controller normale", "conecta un mando normal" } },
	{ "press enter to continue.", { "Appuyez sur Entrée pour continuer.", "Weiter mit der Eingabetaste.",
		"premi Invio per continuare.", "Pulsa Intro para continuar." } },
	{ "press esc key", { "appuyez sur Échap", "Esc-Taste drücken", "premi il tasto Esc", "pulsa la tecla Esc" } },
	// too long for the main menu in Spanish
	{ "High Scores", { "records", "Rekorde", "record", "récords" } },
	// the Spanish disc has "rebeldia" and "salto" here
	{ "default", { "par défaut", "Standard", "predefinito", "por defecto" } },
	{ "adjust", { "régler", "anpassen", "regola", "ajustar" } },

	// with the name of a gamepad button
	{ "press %s to continue.", { "Appuyez sur %s pour continuer.", "Weiter mit %s.",
		"premi %s per continuare.", "Pulsa %s para continuar." } },
	{ "press %s", { "appuyez sur %s", "%s drücken", "premi %s", "pulsa %s" } },
	// the same words as on the touch screen, platform/web/site/texts.js
	{ "touch Jump", { "Saut", "Sprung", "Salto", "Salto" } },
	{ "touch Kick", { "Pied", "Tritt", "Calcio", "Patada" } },
	{ "touch Punch", { "Poing", "Schlag", "Pugno", "Puño" } },
	{ "touch Web", { "Toile", "Netz", "Tela", "Tela" } },
	{ "touch Swing", { "Liane", "Pendel", "Vola", "Volar" } },
	{ "touch Aim", { "Viser", "Ziel", "Mira", "Mira" } },

	// saved games
	{ "save game file", { "fichier de sauvegarde", "Spielstand-Datei", "file di salvataggio", "archivo de partida" } },
	{ "save game file contains", { "la sauvegarde contient", "Der Spielstand enthält",
		"il salvataggio contiene", "la partida contiene" } },
	{ "error reading save game file", { "erreur de lecture de la sauvegarde", "Fehler beim Lesen des Spielstands",
		"errore di lettura del salvataggio", "error al leer la partida" } },
	{ "save file failed !", { "échec de la sauvegarde !", "Speichern fehlgeschlagen!",
		"salvataggio non riuscito!", "¡error al guardar!" } },

	// cheats
	{ "unlimited webbing", { "toile illimitée", "Unbegrenzte Netze", "ragnatele infinite", "telaraña ilimitada" } },
	{ "pulsating head", { "tête palpitante", "Pulsierender Kopf", "testa pulsante", "cabeza palpitante" } },
	{ "Stick Spidey", { "Spidey en bâtons", "Strichmännchen-Spidey", "Spidey stilizzato", "Spidey de palo" } },
	{ "Toon Spidey", { "Spidey en dessin animé", "Zeichentrick-Spidey", "Spidey cartone animato", "Spidey de dibujos" } },
	{ "Cheat Code!: GLANDS", { "Cheat Code!: GLANDS", "Cheat!: GLANDS", "Cheat!: GLANDS", "¡Truco!: GLANDS" } },

	// The PC version uses this line for the coins, the French disc has
	// "d'adversaires en 90 s !".
	{ "possible in 90 seconds!", { "en 90 secondes !", "in 90 Sekunden!", "in 90 secondi!", "en 90 segundos!" } },
	// second lines of messages that need only one line in the other languages
	{ "into Target Swing Mode", { "", "", "", "" } },
	{ "in mid-air to Swing", { "", "", "", "" } },

	// keys, in the messages too
	{ "UP", { "haut", "hoch", "su", "arriba" } },
	{ "DOWN", { "bas", "runter", "giù", "abajo" } },
	{ "LEFT", { "gauche", "links", "sinistra", "izquierda" } },
	{ "RIGHT", { "droite", "rechts", "destra", "derecha" } },
	{ "SPACE", { "espace", "Leertaste", "spazio", "espacio" } },
	{ "RETURN", { "entrée", "Eingabe", "invio", "intro" } },
};

// Only for Enter Electro, which has no Italian and Spanish disc.
static const SOwnText gSm2OwnTexts[] =
{
	// the French disc has "Tues" here
	{ "Time", { "Temps", "Zeit" } },
	// two lines of the main menu, both are "Memory card" on the discs
	{ "memory", { "Memory", "Memory" } },
	{ "card", { "Card", "Card" } },
	{ "Hostage Lost", { "Otage perdu", "Geisel verloren" } },
};

#define COUNT_OF(list) static_cast<i32>(sizeof(list) / sizeof((list)[0]))

// What a game has on its discs.
struct SLanguageGame
{
	const SLanguage* languages;
	i32 numLanguages;
	const SOwnText* own;       // on top of gOwnTexts
	i32 numOwn;
	const SLanguageText* texts;
	i32 numTexts;
	const char* const* files;
	i32 numFiles;
	const u8* voices[2];       // the first two languages are dubbed
	i32 numTracks;
};

static const SLanguageGame gGames[2] =
{
	{ gLanguages, COUNT_OF(gLanguages), 0, 0, gLanguageTexts, COUNT_OF(gLanguageTexts),
		gLanguageFiles, COUNT_OF(gLanguageFiles), { gLanguageVoices[0], gLanguageVoices[1] }, 1264 },
	{ gSm2Languages, COUNT_OF(gSm2Languages), gSm2OwnTexts, COUNT_OF(gSm2OwnTexts), gSm2LanguageTexts, COUNT_OF(gSm2LanguageTexts),
		gSm2LanguageFiles, COUNT_OF(gSm2LanguageFiles), { gSm2LanguageVoices[0], gSm2LanguageVoices[1] }, 816 },
};
#define THE_GAME (gGames[PLAT_IS_SM2 ? 1 : 0])

const i32 MAX_TEXTS = 768;
const i32 MAX_FILES = 32;
const i32 MAX_TRACKS = 1264;
const i32 HASH_SIZE = 2048;
const u32 MAX_FILE = 16 << 20;
// the fonts draw 128 characters
const u32 MAX_TEXT = 128;

static i32 gFound[LANGUAGES], gFoundCount;
static i32 gLang = -1;                 // index of gLanguages, -1 = English
static i32 gMaxWidth;
static char* gTexts[MAX_TEXTS];        // own texts first
static i16 gHash[HASH_SIZE];           // number of a text + 1
static u32 gVoiceFirst[MAX_TRACKS], gVoiceEnd[MAX_TRACKS];

// @Bogus
static const char* languageDir(void)
{
	const char* folder = getenv("SPIDEY_LANGUAGE_DIR");
	return folder && folder[0] ? folder : "languages";
}

// @Bogus
static void languagePath(char path[1024], i32 language, const char* name)
{
	snprintf(path, 1024, "%s/%s%s/%s", languageDir(), PLAT_IS_SM2 ? "sm2/" : "", THE_GAME.languages[language].code, name);
}

// The choice of each game.
// @Bogus
static void selectedPath(char path[1024])
{
	snprintf(path, 1024, "%s/%sselected.txt", languageDir(), PLAT_IS_SM2 ? "sm2/" : "");
}

// @Bogus
static u8 lower(char c)
{
	return static_cast<u8>(c >= 'A' && c <= 'Z' ? c + 32 : c);
}

// @Bogus
static i32 sameText(const char* a, const char* b, u32 length)
{
	for (u32 i = 0; i < length; i++)
	{
		if (!b[i] || lower(a[i]) != lower(b[i]))
			return 0;
	}
	return !b[length];
}

// @Bogus
static const SOwnText* ownText(i32 number)
{
	const SLanguageGame* game = &THE_GAME;
	if (number < game->numOwn)
		return &game->own[number];
	number -= game->numOwn;
	return number < COUNT_OF(gOwnTexts) ? &gOwnTexts[number] : 0;
}

// @Bogus
static i32 numOwnTexts(void)
{
	return THE_GAME.numOwn + COUNT_OF(gOwnTexts);
}

// @Bogus
static const char* english(i32 number)
{
	const SOwnText* own = ownText(number);
	return own ? own->english : THE_GAME.texts[number - numOwnTexts()].english;
}

// Place of a text in gHash, or the free place where it belongs.
// @Bogus
static u32 hashPlace(const char* text, u32 length)
{
	u32 hash = 2166136261u;
	for (u32 i = 0; i < length; i++)
		hash = (hash ^ lower(text[i])) * 16777619u;
	hash ^= hash >> 15;
	while (gHash[hash % HASH_SIZE] && !sameText(text, english(gHash[hash % HASH_SIZE] - 1), length))
		hash++;
	return hash % HASH_SIZE;
}

// A whole file, or a part of it. There is always a zero behind the data.
// @Bogus
static u8* readFile(const char* path, u32 offset, u32* size)
{
	FILE* file = fopen(path, "rb");
	if (!file)
		return 0;
	u8* data = 0;
	if (!*size && fseek(file, 0, SEEK_END) == 0)
		*size = static_cast<u32>(ftell(file));
	if (*size && *size <= MAX_FILE && fseek(file, offset, SEEK_SET) == 0)
	{
		data = new u8[*size + 1];
		data[*size] = 0;
		if (fread(data, 1, *size, file) != *size)
		{
			delete[] data;
			data = 0;
		}
	}
	fclose(file);
	return data;
}

// @Bogus
static u32 readU32(const u8* p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<u32>(p[3]) << 24);
}

// A file of CD.WAD.
// @Bogus
static u8* archiveFile(i32 language, const char* name, u32* size)
{
	char path[1024];
	languagePath(path, language, "CD.HED");
	u32 length = 0;
	u8* hed = readFile(path, 0, &length);
	if (!hed)
		return 0;
	u8* data = 0;
	for (u32 p = 0; p < length && hed[p] != 0xFF; )
	{
		const char* entry = reinterpret_cast<char*>(hed + p);
		u32 next = (p + static_cast<u32>(strlen(entry)) + 4) & ~3u;
		if (next + 8 > length)
			break;
		if (sameText(name, entry, static_cast<u32>(strlen(name))))
		{
			*size = readU32(hed + next + 4);
			languagePath(path, language, "CD.WAD");
			if (*size)
				data = readFile(path, readU32(hed + next), size);
			break;
		}
		p = next + 8;
	}
	delete[] hed;
	return data;
}

// @Bogus
static char* copyText(const char* text, u32 length)
{
	if (length >= MAX_TEXT)
		length = MAX_TEXT - 1;
	char* copy = new char[length + 1];
	memcpy(copy, text, length);
	copy[length] = 0;
	return copy;
}

// Own texts need no characters above U+00FF.
// @Bogus
static char* fromUtf8(const char* text)
{
	char out[MAX_TEXT];
	u32 n = 0;
	for (; *text && n < MAX_TEXT - 1; text++)
	{
		if ((text[0] & 0xE0) == 0xC0)
		{
			out[n++] = static_cast<char>((static_cast<u8>(text[0]) << 6) | (text[1] & 0x3F));
			text++;
		}
		else
			out[n++] = *text;
	}
	return copyText(out, n);
}

// The translation of one line. When the numbers of lines differ, the English
// layout wins: missing lines stay empty, too many are divided again.
// @Bogus
static char* discText(const SLanguageText* entry, u8** files, const u32* sizes)
{
	const char* lines[4];
	i32 count = 0;
	while (count < 4 && entry->places[gLang][count])
	{
		u32 place = entry->places[gLang][count];
		i32 file = place >> 24;
		if (file >= THE_GAME.numFiles || !files[file] || (place & 0xFFFFFF) >= sizes[file])
			return 0;
		lines[count++] = reinterpret_cast<char*>(files[file] + (place & 0xFFFFFF));
	}
	if (count <= entry->lines)
	{
		const char* line = entry->line < count ? lines[entry->line] : "";
		return copyText(line, static_cast<u32>(strlen(line)));
	}
	char all[4 * MAX_TEXT];
	u32 length = 0;
	for (i32 i = 0; i < count; i++)
		length += snprintf(all + length, MAX_TEXT, i ? " %.120s" : "%.120s", lines[i]);
	u32 start = 0;
	for (i32 line = 0; ; line++)
	{
		u32 end = length;
		if (line < entry->lines - 1)
		{
			end = start + (length - start) / (entry->lines - line);
			while (end < length && all[end] != ' ')
				end++;
		}
		if (line == entry->line)
			return copyText(all + start, end - start);
		start = end < length ? end + 1 : end;
	}
}

// @Bogus
static void readVoices(const u8* program, u32 size)
{
	memset(gVoiceEnd, 0, sizeof(gVoiceEnd));
	const SLanguage* language = &THE_GAME.languages[gLang];
	const i32 tracks = THE_GAME.numTracks;
	if (!language->starts || size < 0x800)
		return;
	u32 base = readU32(program + 0x18) - 0x800;
	u32 starts = language->starts - base, lengths = language->lengths - base;
	i32 width = language->wide ? 4 : 2;
	if (starts >= size || lengths >= size || size - lengths < static_cast<u32>(tracks * width))
		return;
	for (i32 track = 0; track < tracks; track++)
	{
		if (!(THE_GAME.voices[gLang][track >> 3] & (1 << (track & 7))))
			continue;
		const u8* start = program + starts + (track / 16) * width;
		const u8* length = program + lengths + track * width;
		i32 blocks = static_cast<i16>(length[0] | (length[1] << 8));
		if (blocks <= 0)
			continue;
		gVoiceFirst[track] = (start[0] | (start[1] << 8)) * 16;
		gVoiceEnd[track] = gVoiceFirst[track] + blocks * 16;
	}
}

// @Bogus
static void loadLanguage(i32 language)
{
	const SLanguageGame* game = &THE_GAME;
	const i32 numOwn = numOwnTexts();
	const i32 numTexts = numOwn + game->numTexts;
	for (i32 i = 0; i < numTexts; i++)
	{
		delete[] gTexts[i];
		gTexts[i] = 0;
	}
	memset(gVoiceEnd, 0, sizeof(gVoiceEnd));
	gLang = language;
	if (language < 0)
		return;
	if (!gHash[hashPlace(english(0), static_cast<u32>(strlen(english(0))))])
	{
		for (i32 i = 0; i < numTexts; i++)
		{
			i16* place = &gHash[hashPlace(english(i), static_cast<u32>(strlen(english(i))))];
			if (!*place)
				*place = static_cast<i16>(i + 1);
		}
	}
	u8* files[MAX_FILES];
	u32 sizes[MAX_FILES];
	char path[1024];
	languagePath(path, language, game->languages[language].program);
	sizes[0] = 0;
	files[0] = readFile(path, 0, &sizes[0]);
	for (i32 i = 1; i < game->numFiles; i++)
		files[i] = archiveFile(language, game->files[i], &sizes[i]);
	for (i32 i = 0; i < numOwn; i++)
		gTexts[i] = fromUtf8(ownText(i)->text[language]);
	i32 missing = 0;
	for (i32 i = 0; i < game->numTexts; i++)
	{
		gTexts[numOwn + i] = discText(&game->texts[i], files, sizes);
		missing += !gTexts[numOwn + i];
	}
	if (files[0])
		readVoices(files[0], sizes[0]);
	for (i32 i = 0; i < game->numFiles; i++)
		delete[] files[i];
	printf("Language: %s, %d texts missing\n", game->languages[language].code, missing);
}

// @Bogus
static void languageStart(void)
{
	static i32 ready;
	if (ready)
		return;
	ready = 1;
	char path[1024];
	for (i32 i = 0; i < THE_GAME.numLanguages; i++)
	{
		languagePath(path, i, THE_GAME.languages[i].program);
		FILE* file = fopen(path, "rb");
		if (!file)
			continue;
		fclose(file);
		gFound[gFoundCount++] = i;
	}
	char code[8] = "";
	const char* wanted = getenv("SPIDEY_LANGUAGE");
	if (!wanted || !wanted[0])
	{
		selectedPath(path);
		FILE* file = fopen(path, "r");
		if (file)
		{
			if (fscanf(file, "%7s", code) != 1)
				code[0] = 0;
			fclose(file);
		}
		wanted = code;
	}
	for (i32 i = 0; i < gFoundCount; i++)
	{
		if (!strcmp(THE_GAME.languages[gFound[i]].code, wanted))
			loadLanguage(gFound[i]);
	}
}

// @Bogus
i32 Lang_Count(void)
{
	languageStart();
	return gFoundCount + 1;
}

// @Bogus
const char* Lang_Name(i32 number)
{
	return number > 0 && number < Lang_Count() ? THE_GAME.languages[gFound[number - 1]].name : "English";
}

// @Bogus
i32 Lang_Current(void)
{
	languageStart();
	for (i32 i = 0; i < gFoundCount; i++)
	{
		if (gFound[i] == gLang)
			return i + 1;
	}
	return 0;
}

// @Bogus
void Lang_Select(i32 number)
{
	if (number < 0 || number >= Lang_Count())
		return;
	if (number != Lang_Current())
		loadLanguage(number ? gFound[number - 1] : -1);
	char path[1024];
	selectedPath(path);
	FILE* file = fopen(path, "w");
	if (!file)
	{
		fprintf(stderr, "Language: cannot save the choice in %s\n", path);
		return;
	}
	fprintf(file, "%s\n", gLang < 0 ? "en" : THE_GAME.languages[gLang].code);
	fclose(file);
}

// Number of a text that has a translation, or -1.
// @Bogus
static i32 findText(const char* text, u32 length)
{
	i32 number = gHash[hashPlace(text, length)] - 1;
	return number >= 0 && gTexts[number] ? number : -1;
}

// @Bogus
static void traceText(const char* text)
{
	static i32 trace = -1;
	static u32 seen[512];
	static i32 count;
	if (trace < 0)
		trace = getenv("SPIDEY_TRACE_LANGUAGE") != 0;
	if (!trace)
		return;
	u32 hash = 5381, letters = 0;
	for (const char* p = text; *p; p++)
	{
		hash = hash * 33 + static_cast<u8>(*p);
		letters += lower(*p) >= 'a' && lower(*p) <= 'z';
	}
	if (letters < 2)
		return;
	for (i32 i = 0; i < Lang_Count(); i++)
	{
		if (!strcmp(text, Lang_Name(i)))
			return;
	}
	for (i32 i = 0; i < count; i++)
	{
		if (seen[i] == hash)
			return;
	}
	if (count < 512)
		seen[count++] = hash;
	printf("LANGUAGE not translated: \"%s\"\n", text);
}

// @Bogus
const char* Lang_Text(const char* text)
{
	languageStart();
	if (gLang < 0 || !text || !text[0])
		return text;
	u32 length = static_cast<u32>(strlen(text));
	i32 number = findText(text, length);
	if (number >= 0)
		return gTexts[number];

	// "Score: 00120", "button 3", "Total points: -005"
	u32 head = length;
	while (head && ((text[head - 1] >= '0' && text[head - 1] <= '9') || text[head - 1] == ' '))
		head--;
	if (head > 1 && head < length && text[head - 1] == '-' && text[head - 2] == ' ')
		head -= 2;
	number = head && head < length ? findText(text, head) : -1;
	if (number < 0)
	{
		traceText(text);
		return text;
	}
	static char buffers[8][MAX_TEXT];
	static i32 next;
	char* out = buffers[next];
	next = (next + 1) & 7;
	// the text of the disc can have its own number behind the colon
	const char* colon = strchr(gTexts[number], ':');
	i32 keep = static_cast<i32>(colon ? colon + 1 - gTexts[number] : strlen(gTexts[number]));
	snprintf(out, MAX_TEXT, "%.*s%s", keep, gTexts[number], text + head);
	return out;
}

// @Bogus
const char* Lang_Message(const char* text)
{
	languageStart();
	if (gLang < 0)
		return 0;
	i32 number = findText(text, static_cast<u32>(strlen(text)));
	if (number < 0)
	{
		traceText(text);
		return 0;
	}
	return Sm2_KeyNamesInText(gTexts[number]);
}

// @Bogus
i32 Lang_Glyph(i32 glyphs, u8 c)
{
	// All fonts have the accents in this order, but not at the numbers that
	// the game expects.
	static const char order[] = "\302\304\301\300\312\313\311\310\316\317\315\314\324\326\323\322\333\334\332\331\337\321\307\214\277\241";
	if (PLAT_IS_SM2 && gLang < 0)
		return -1;
	const i32 title = glyphs == 54;
	if (c < 0x80)
	{
		// the title font has only two signs
		if (!title || gLang < 0 || (lower(c) >= 'a' && lower(c) <= 'z'))
			return -1;
		return c == '-' ? 26 : c == '!' ? 27 : LANG_GLYPH_BLANK;
	}
	if (c >= 0xE0 && c <= 0xFE)
		c -= 0x20;
	else if (c == 0x9C)
		c = 0x8C;
	const char* place = strchr(order, static_cast<char>(c));
	i32 first = title ? 28 : glyphs == 73 ? 0x2F : glyphs == 69 || glyphs == 70 ? 0x2B : -1;
	if (!place || first < 0)
		return -1;
	return first + static_cast<i32>(place - order);
}

// @Bogus
void Lang_SetMaxWidth(i32 width)
{
	gMaxWidth = width;
}

// @Bogus
i32 Lang_FitScale(i32 width, i32 scale)
{
	const i32 max = gMaxWidth ? gMaxWidth : 496;
	if (gLang < 0 || width <= max)
		return scale;
	return scale * max / width;
}

// @Bogus
u8* Lang_File(const char* name, u32* size)
{
	languageStart();
	return gLang < 0 ? 0 : archiveFile(gLang, name, size);
}

// @Bogus
const char* Lang_Suffix(void)
{
	languageStart();
	return gLang < 0 ? 0 : THE_GAME.languages[gLang].suffix;
}

// The PlayStation font lost the letter behind some German umlauts of the
// scripts, there is 0xFF instead.
// @Bogus
static char lostLetter(const char* rest)
{
	switch (lower(rest[0]))
	{
		case 'k': return rest[0] == 'K' ? 'C' : 'c';     // druecken, Glueckwunsch
		case 'f': return 'n';                            // fuenf
		case 'r': return 'h';                            // beruehre
		case 'e': return lower(rest[1]) == 'r' ? 'b' : 'n';   // ueber, gruenen
		default:  return 0;
	}
}

// @Bogus
const char* Lang_ScriptText(const char* const texts[3])
{
	languageStart();
	if (gLang < 0)
		return texts[0];
	const i32 german = !strcmp(THE_GAME.languages[gLang].code, "de");
	const char* text = texts[german ? 1 : 2];
	static char out[MAX_TEXT];
	u32 n = 0;
	for (; *text && n < MAX_TEXT - 1; text++)
	{
		out[n] = *text;
		if (german && n && *reinterpret_cast<const u8*>(text) == 0xFF && lower(out[n - 1] & 0xDF) == 0xDC)
		{
			char lost = lostLetter(text + 1);
			if (lost)
				out[n] = lost;
		}
		n++;
	}
	out[n] = 0;
	return out;
}

// @Bogus
const char* Lang_MovieFile(const char* name)
{
	languageStart();
	if (gLang < 0)
		return name;
	static char path[1024];
	languagePath(path, gLang, name);
#ifndef __EMSCRIPTEN__   // there the page plays it, the game has no file
	FILE* file = fopen(path, "rb");
	if (!file)
		return name;
	fclose(file);
#endif
	return path;
}

// @Bogus
void Lang_Picture(const char* bmpName, i32 texture)
{
	languageStart();
	if (PLAT_IS_SM2 || gLang < 0 || texture < 0)
		return;
	const char* start = bmpName;
	for (const char* p = bmpName; *p; p++)
	{
		if (*p == '\\' || *p == '/')
			start = p + 1;
	}
	i32 length = static_cast<i32>(strcspn(start, "."));
	if (!strncmp(start, "LegalPC", 7))
		length = 5;
	i32 title = length == 5 && lower(start[0]) == 't';
	char name[64];
	snprintf(name, sizeof(name), "%.*s%s.%s", length < 32 ? length : 32, start,
		THE_GAME.languages[gLang].suffix, title ? "bmr" : "rle");
	u32 size = 0;
	u8* data = archiveFile(gLang, name, &size);
	if (data)
		Sm2_PictureReplace(texture, data, size);
	delete[] data;
}

// @Bogus
i32 Lang_Voice(i32 track, char path[1024], u32* first, u32* end)
{
	languageStart();
	if (gLang < 0 || track < 0 || track >= MAX_TRACKS || !gVoiceEnd[track])
		return 0;
	languagePath(path, gLang, "COMPILED.XA");
	*first = gVoiceFirst[track];
	*end = gVoiceEnd[track];
	return 1;
}

// @Bogus
i32 Lang_MovieSound(const char* bikName, char path[1024], i32* offset)
{
	languageStart();
	if (PLAT_IS_SM2 || gLang < 0 || !THE_GAME.languages[gLang].starts || strlen(bikName) != 8 || lower(bikName[0]) != 'l' || lower(bikName[2]) != 'm')
		return 0;
	char name[32];
	snprintf(name, sizeof(name), "CINEMAS/L%cM%c.STR", bikName[1], bikName[3]);
	languagePath(path, gLang, name);
#ifndef __EMSCRIPTEN__   // there the page plays it, the game has no file
	FILE* file = fopen(path, "rb");
	if (!file)
		return 0;
	fclose(file);
#endif
	// The pictures of both versions start together, only the PC intro leaves
	// out the first second. The sound of the discs starts one frame late.
	*offset = bikName[1] == '1' && bikName[3] == '1' ? 1100 : 33;
	return 1;
}
