// The settings of the desktop setup (platform/launcher/config.py) with the same
// names. Each one becomes a variable of the game. What a browser does by itself
// is left out: the game folder, and showing the setup at every start.

import { tr } from './language.js';

const flag = (key, env, label, value = true) => ({ key, env, label, value, options: [[false, 'Off'], [true, 'On']], type: 'flag' });
const choice = (key, env, label, value, options) => ({ key, env, label, value, options, type: 'choice' });
const volume = (key, env, label) => ({ key, env, label, value: 100, type: 'volume' });
const same = (list) => list.map((value) => [value, String(value)]);

// a row for one game, shown when index.html has this data attribute
const only = (game, needs, setting) => ({ ...setting, game, needs });

// Does the server have this language, for one game or for the page?
export const speaks = (container, code, game) =>
	(container.dataset[game ? `${game}Languages` : 'languages'] ?? '').split(' ').includes(code);

// the name of a language, with a note when only the page has it
const spoken = (container, code, name, game) =>
	code === 'en' || speaks(container, code, game) ? name : tr('{name} (page only)', { name });

// by the id of the menu entry
export const groups = {
	display: [
		// Only the languages of the discs that the server has. The page uses it too.
		// A game without a disc of that language is in English.
		{ ...choice('language', null, 'Language', 'en', [['en', 'English'], ['fr', 'Français'],
			['de', 'Deutsch'], ['it', 'Italiano'], ['es', 'Español']]), needs: 'languages', offered: 'languages', names: spoken },
		// only when the server has the PlayStation disc, the page gives the game its files
		only('sm1', 'ps1', choice('version', null, 'Version', 'pc', [['pc', 'PC'], ['ps1', 'PlayStation']])),
		// the page does these two, the game only gets the size
		choice('window_mode', null, 'Display mode', 'windowed', [['windowed', 'Window'], ['fullscreen', 'Fullscreen']]),
		choice('resolution', null, 'Resolution', 'auto', [['auto', 'Automatic'], ...same(['640x480', '800x600', '1024x768',
			'1280x720', '1280x960', '1366x768', '1600x900', '1600x1200', '1920x1080', '1920x1200', '1920x1440', '2560x1080', '2560x1440', '2560x1920',
			'3440x1440', '3840x2160'])]),
		choice('msaa', 'SPIDEY_MSAA', 'Antialiasing', 4, [[0, 'Off'], [2, '2x'], [4, '4x'], [8, '8x']]),
		choice('anisotropy', 'SPIDEY_ANISOTROPY', 'Texture filtering', 8, [[1, 'Off'], [2, '2x'], [4, '4x'], [8, '8x'], [16, '16x']]),
		flag('mipmaps', 'SPIDEY_MIPMAPS', 'Smooth distant textures'),
		flag('vsync', 'SPIDEY_VSYNC', 'VSync'),
		flag('fps60', 'SPIDEY_FPS', '60 FPS'),
		flag('widescreen', 'SPIDEY_WIDESCREEN', 'Widescreen'),
		flag('wide_panel', 'SPIDEY_WIDE_PANEL', 'Health panel in the corners'),
	],
	effects: [
		flag('smooth_light', 'SPIDEY_SMOOTH_LIGHT', 'Smooth light'),
		flag('effects', 'SPIDEY_EFFECTS', 'Contact shadows and glow'),
		flag('haze', 'SPIDEY_HAZE', 'Distance haze'),
		flag('soft_smoke', 'SPIDEY_SOFT_SMOKE', 'Soft smoke and fire'),
		flag('shadows', 'SPIDEY_SHADOWS', 'Character shadows'),
		flag('world_shadows', 'SPIDEY_WORLD_SHADOWS', 'Building shadows'),
		flag('lights', 'SPIDEY_LIGHTS', 'Explosions light up the area'),
		flag('reflections', 'SPIDEY_REFLECTIONS', 'Reflections on floors and water'),
	],
	sound: [
		volume('master_volume', 'SPIDEY_MASTER_VOLUME', 'Master volume'),
		volume('music_volume', 'SPIDEY_MUSIC_VOLUME', 'Music and voices'),
		volume('sfx_volume', 'SPIDEY_SFX_VOLUME', 'Sound effects'),
	],
	controls: [
		flag('modern_controls', 'SPIDEY_MODERN_CONTROLS', 'Modern controls'),
		choice('mouse_sensitivity', 'SPIDEY_MOUSE_SENSITIVITY', 'Mouse and touch speed', 3, same([0.5, 1, 2, 3, 4, 5, 7, 10, 15, 20])),
		flag('invert_mouse_y', 'SPIDEY_INVERT_MOUSE_Y', 'Invert vertical mouse look', false),
		flag('skip_movies', 'SPIDEY_SKIP_MOVIES', 'Skip all movies', false),
		// only in Enter Electro, and only when the server has the movie
		only('sm2', 'thor', flag('thor_ending', null, 'Thor ending', false)),
	],
};

// A phone or tablet. This asks for the main pointer only, because a phone with
// a pen also has a fine one.
export const touchOnly = matchMedia('(pointer: coarse)').matches;
// These cost a phone the most, and are hard to see on a small screen.
const light = { msaa: 0, anisotropy: 2, effects: false, world_shadows: false, reflections: false };

const all = Object.values(groups).flat();
export const defaults = () => ({ ...Object.fromEntries(all.map((s) => [s.key, s.value])), ...touchOnly ? light : {} });

// Takes only what fits, a file can come from anywhere.
export function clean(values) {
	const result = defaults();
	for (const s of all) {
		const value = values?.[s.key];
		if (s.type === 'flag' && typeof value === 'boolean') result[s.key] = value;
		if (s.type === 'choice' && s.options.some(([option]) => option === value)) result[s.key] = value;
		if (s.type === 'volume' && Number.isFinite(value)) result[s.key] = Math.round(Math.min(Math.max(value, 0), 100));
	}
	return result;
}

export function environment(values) {
	const result = { SPIDEY_WINDOW_MODE: 'windowed' };
	for (const s of all) if (s.env) result[s.env] = String(Number(values[s.key]));
	result.SPIDEY_FPS = values.fps60 ? '60' : '30';
	// the game makes sm2/media/thor.webm of this
	if (values.thor_ending) result.SPIDEY_THOR_ENDING = 'CINEMAS/THOR.MOV';
	return result;
}

// the options that this server has, the first one is always there
export function offers(s, container, options = s.options) {
	const there = (container.dataset[s.offered] ?? '').split(' ');
	return s.offered ? options.filter(([value], i) => !i || there.includes(value)) : options;
}

function arrow(label, path, step) {
	const button = document.createElement('button');
	button.ariaLabel = label;
	button.innerHTML = `<svg viewBox="0 0 16 18" aria-hidden="true"><path d="${path}"/></svg>`;
	button.onclick = () => step();
	return button;
}

// Builds the rows of one menu entry. They write into values, then changed gets
// the key.
export function show(container, group, values, game, changed = () => {}) {
	const fits = (s) => (!s.game || s.game === game) && (!s.needs || s.needs in container.dataset);
	container.replaceChildren(...(groups[group] ?? []).filter(fits).map((s) => {
		const row = document.createElement('div');
		row.className = 'row';
		row.dataset.key = s.key;
		const label = document.createElement('span');
		label.id = `label-${s.key}`;
		const words = label.textContent = tr(s.label);
		const control = document.createElement('div');
		const text = document.createElement('output');
		if (s.type === 'volume') {
			const input = document.createElement('input');
			Object.assign(input, { type: 'range', name: s.key, min: 0, max: 100, value: values[s.key] });
			input.setAttribute('aria-labelledby', label.id);
			text.textContent = values[s.key];
			input.oninput = () => { text.textContent = values[s.key] = input.valueAsNumber; };
			control.append(input, text);
		} else {
			const options = offers(s, container);
			const step = (by) => {
				const now = Math.max(options.findIndex(([value]) => value === values[s.key]), 0);
				const [value, name] = options[(now + by + options.length) % options.length];
				text.textContent = s.names?.(container, value, name, game) ?? tr(name);
				if (!by) return;
				values[s.key] = value;
				changed(s.key);
			};
			step(0);
			control.append(arrow(tr('{name}, previous', { name: words }), 'M14 1 2 9l12 8z', () => step(-1)), text,
				arrow(tr('{name}, next', { name: words }), 'm2 1 12 8-12 8z', () => step(1)));
		}
		row.append(label, control);
		return row;
	}));
}
