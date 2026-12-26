// The two games of this page. The second one is only there when the server has
// its files, then index.html has the picker.
//
// questions: what the page asks before a new game. needs is the name of the data
// attribute that index.html has when the server has the files for it. With
// offered, only the answers in that attribute are there.

const shared = ['SpideyPC.exe', 'media.pkr', 'texture.dat'];

export const games = {
	sm1: {
		link: 'spider-man',
		name: 'Spider-Man',
		save: 'save/SPIDRMAN.DAT',
		loadWith: 'Options, then File System',
		download: 'openspidey',
		hero: 'spider-man.webp',
		emblem: 'spider.svg',
		files: shared,
		environment: {},
		// The program of each PlayStation disc with another language.
		languages: { fr: 'SLES_028.87', de: 'SLES_028.88', it: 'SLES_028.89', es: 'SLES_028.90' },
		// The characters and movies of the PlayStation disc, when the player wants them.
		playstation: { files: ['ps1/CD.HED'], environment: { SPIDEY_PS1_DIR: '/ps1' } },
		questions: [{
			needs: 'sm1Languages',
			offered: 'sm1Languages',
			setting: 'language',
			title: 'Choose your language',
			text: 'Which language do you want to play in?',
			answers: [['en', 'English', 'English texts and voices'],
				['fr', 'Français', 'Textes et voix en français'],
				['de', 'Deutsch', 'Deutsche Texte und Stimmen'],
				['it', 'Italiano', 'Testi in italiano, voci in inglese'],
				['es', 'Español', 'Textos en español, voces en inglés']],
			note: 'The page uses it too. Your save keeps the answer. You can change it under Graphics.',
		}, {
			needs: 'ps1',
			setting: 'version',
			title: 'Choose your version',
			text: 'Which characters and cutscenes do you want to see? The levels, menus and sounds are the same in both.',
			answers: [['pc', 'PC version', 'The characters and cutscenes of the PC game'],
				['ps1', 'PlayStation version', 'The characters, costumes and cutscenes of the PlayStation game']],
			note: 'Your save keeps the answer and works in both. You can change it under Graphics.',
		}],
	},
	sm2: {
		link: 'enter-electro',
		name: 'Enter Electro',
		save: 'save/SPIDRMN2.DAT',
		loadWith: 'Memory Card',
		download: 'openspidey-enter-electro',
		hero: 'enter-electro.webp',
		emblem: 'electro.svg',
		// it uses tables and shared files of the first game
		files: [...shared, 'sm2/SLES_036.23', 'sm2/CD.HED'],
		environment: { SPIDEY_GAME: 'sm2' },
		languages: { fr: 'SLES_036.24', de: 'SLES_036.25' },
		questions: [{
			needs: 'sm2Languages',
			offered: 'sm2Languages',
			setting: 'language',
			title: 'Choose your language',
			text: 'Which language do you want to play in?',
			answers: [['en', 'English', 'English texts and voices'],
				['fr', 'Français', 'Textes et voix en français'],
				['de', 'Deutsch', 'Deutsche Texte und Stimmen']],
			note: 'The page uses it too. Your save keeps the answer. You can change it under Graphics.',
		}, {
			needs: 'thor',
			setting: 'thor_ending',
			movie: true,
			title: 'Choose your ending',
			text: 'In 2001 a scene with Thor was cut from the end of this game. It was lost for 24 years. Do you want to see it after the last fight, before the normal ending?',
			answers: [[false, 'Normal ending', 'As on the disc'], [true, 'With the Thor scene', 'Then the normal ending']],
			note: 'Your save keeps the answer. You can change it under Controls.',
		}],
	},
};

export const picker = document.getElementById('pick');

// The game in the address, or '' for the picker.
export function fromAddress() {
	if (!picker) return 'sm1';
	const link = new URLSearchParams(location.search).get('game');
	return Object.keys(games).find((id) => games[id].link === link) ?? '';
}

export function address(id) {
	const url = new URL(location.href);
	if (id) url.searchParams.set('game', games[id].link);
	else url.searchParams.delete('game');
	url.hash = '';
	return url;
}
