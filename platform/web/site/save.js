// One file with the save of the game, its own settings (keys and volumes) and
// the settings of the page. The browser and the server keep nothing, the
// player downloads this file and uploads it the next time. Each game has its
// own file. A file without a game in it is from the first one.

import { tr } from './language.js';
import * as settings from './settings.js';
import { games } from './games.js';

const FORMAT = 'openspidey-save';
const CONFIG = 'Spidey.cfg';
const MOST = 1 << 18;

const encode = (data) => {
	let text = '';
	for (const byte of data) text += String.fromCharCode(byte);
	return btoa(text);
};
const decode = (text) => Uint8Array.from(atob(text), (c) => c.charCodeAt(0));

export function pack(game, save) {
	const files = {};
	for (const path of [games[game].save, CONFIG]) if (save.files[path]) files[path] = encode(save.files[path]);
	return new Blob([JSON.stringify({ format: FORMAT, version: 1, game, settings: save.settings, files }, null, '\t')],
		{ type: 'application/json' });
}

const checkGame = (data) => {
	// the game writes it in blocks of 512 bytes
	if (!data.length || data.length % 512 || data.length > MOST) throw new Error(tr('The save in this file is damaged.'));
	return data;
};

// slots has what the page holds for each game. Returns the game of the file,
// with its settings and files.
export async function unpack(file, slots) {
	if (file.size > MOST * 4) throw new Error(tr('This file is too big for a save.'));
	// a save of the desktop version has no settings, keep the ones on the page
	if (/\.dat$/i.test(file.name)) {
		const data = checkGame(new Uint8Array(await file.arrayBuffer()));
		// the title in the head of the save is the name of its file
		const head = String.fromCharCode(...data.subarray(0, 512));
		const game = head.includes('SPIDRMN2') ? 'sm2' : 'sm1';
		return { game, settings: slots[game].settings, files: { [games[game].save]: data } };
	}
	let content;
	try {
		content = JSON.parse(await file.text());
	} catch {
		throw new Error(tr('This is not an OpenSpidey save.'));
	}
	if (content?.format !== FORMAT) throw new Error(tr('This is not an OpenSpidey save.'));
	if (content.version !== 1) throw new Error(tr('This save is from a newer version of OpenSpidey.'));
	const game = content.game ?? 'sm1';
	if (!Object.hasOwn(games, game)) throw new Error(tr('This save is from a newer version of OpenSpidey.'));
	const files = {};
	for (const path of [games[game].save, CONFIG]) {
		const data = content.files?.[path];
		if (data === undefined) continue;
		try {
			files[path] = decode(data);
		} catch {
			throw new Error(tr('The save in this file is damaged.'));
		}
		if (path !== CONFIG) checkGame(files[path]);
		else if (files[path].length > MOST) throw new Error(tr('The save in this file is damaged.'));
	}
	// an old save has no language, then the page keeps its own
	return { game, settings: settings.clean({ language: slots[game].settings.language, ...content.settings }), files };
}
