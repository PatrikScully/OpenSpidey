// One file with the save of the game, its own settings (keys and volumes) and
// the settings of the page. The browser and the server keep nothing, the
// player downloads this file and uploads it the next time.

import * as settings from './settings.js';

const FORMAT = 'openspidey-save';
const GAME = 'save/SPIDRMAN.DAT';
const FILES = [GAME, 'Spidey.cfg'];
const MOST = 1 << 18;

const encode = (data) => {
	let text = '';
	for (const byte of data) text += String.fromCharCode(byte);
	return btoa(text);
};
const decode = (text) => Uint8Array.from(atob(text), (c) => c.charCodeAt(0));

export const isGame = (path) => path === GAME;

export function pack(save) {
	const files = {};
	for (const path of FILES) if (save.files[path]) files[path] = encode(save.files[path]);
	return new Blob([JSON.stringify({ format: FORMAT, version: 1, settings: save.settings, files }, null, '\t')],
		{ type: 'application/json' });
}

const checkGame = (data) => {
	// the game writes it in blocks of 512 bytes
	if (!data.length || data.length % 512 || data.length > MOST) throw new Error('The save in this file is damaged.');
	return data;
};

export async function unpack(file, current) {
	if (file.size > MOST * 4) throw new Error('This file is too big for a save.');
	// a save of the desktop version has no settings, keep the ones on the page
	if (/\.dat$/i.test(file.name))
		return { settings: current, files: { [GAME]: checkGame(new Uint8Array(await file.arrayBuffer())) } };
	let content;
	try {
		content = JSON.parse(await file.text());
	} catch {
		throw new Error('This is not an OpenSpidey save.');
	}
	if (content?.format !== FORMAT) throw new Error('This is not an OpenSpidey save.');
	if (content.version !== 1) throw new Error('This save is from a newer version of OpenSpidey.');
	const files = {};
	for (const path of FILES) {
		const data = content.files?.[path];
		if (data === undefined) continue;
		try {
			files[path] = decode(data);
		} catch {
			throw new Error('The save in this file is damaged.');
		}
		if (path === GAME) checkGame(files[path]);
		else if (files[path].length > MOST) throw new Error('The save in this file is damaged.');
	}
	return { settings: settings.clean(content.settings), files };
}
