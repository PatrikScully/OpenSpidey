// The two games of this page. The second one is only there when the server has
// its files, then index.html has the picker.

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
	},
};

// The first game has two versions when the server has its PlayStation disc. The
// saves fit both.
export const versions = document.getElementById('version-pick');
export const playstation = {
	files: ['ps1/CD.HED'],
	environment: { SPIDEY_PS1_DIR: '/ps1' },
};

export const isPlaystation = () => !!versions && new URLSearchParams(location.search).get('version') === 'playstation';

export function setVersion(ps1) {
	const url = new URL(location.href);
	if (ps1) url.searchParams.set('version', 'playstation');
	else url.searchParams.delete('version');
	history.replaceState(null, '', url);
}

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
	if (id !== 'sm1') url.searchParams.delete('version');
	url.hash = '';
	return url;
}
