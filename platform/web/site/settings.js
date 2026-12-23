// The settings of the desktop setup (platform/launcher/config.py) with the same
// names. Each one becomes a variable of the game. What a browser does by itself
// is left out: the game folder, and showing the setup at every start.

const flag = (key, env, label, value = true) => ({ key, env, label, value, type: 'flag' });
const choice = (key, env, label, value, options) => ({ key, env, label, value, options, type: 'choice' });
const volume = (key, env, label) => ({ key, env, label, value: 100, type: 'volume' });
const same = (list) => list.map((value) => [value, String(value)]);

export const groups = [
	['Display', [
		// the page does these two, the game only gets the size
		choice('window_mode', null, 'Display mode', 'windowed', [['windowed', 'Browser window'], ['fullscreen', 'Fullscreen']]),
		choice('resolution', null, 'Resolution', 'auto', [['auto', 'Automatic'], ...same(['640x480', '800x600', '1024x768',
			'1280x720', '1280x960', '1366x768', '1600x900', '1600x1200', '1920x1080', '1920x1200', '1920x1440', '2560x1080', '2560x1440', '2560x1920',
			'3440x1440', '3840x2160'])]),
		choice('msaa', 'SPIDEY_MSAA', 'Antialiasing', 4, [[0, 'Off'], [2, '2x'], [4, '4x'], [8, '8x']]),
		choice('anisotropy', 'SPIDEY_ANISOTROPY', 'Texture filtering', 8, [[1, 'Off'], [2, '2x'], [4, '4x'], [8, '8x'], [16, '16x']]),
		flag('mipmaps', 'SPIDEY_MIPMAPS', 'Smooth distant textures'),
		flag('vsync', 'SPIDEY_VSYNC', 'VSync (reduce screen tearing)'),
		flag('fps60', 'SPIDEY_FPS', '60 pictures per second (turn off on a slow computer)'),
		flag('widescreen', 'SPIDEY_WIDESCREEN', 'Widescreen (see more at the sides on a wide display)'),
		flag('wide_panel', 'SPIDEY_WIDE_PANEL', 'Health panel in the corners of a wide display'),
	]],
	['Light and effects', [
		flag('smooth_light', 'SPIDEY_SMOOTH_LIGHT', 'Smooth light on walls and characters'),
		flag('effects', 'SPIDEY_EFFECTS', 'Extra lighting (contact shadows and glow)'),
		flag('haze', 'SPIDEY_HAZE', 'Distance haze and smoother sky'),
		flag('soft_smoke', 'SPIDEY_SOFT_SMOKE', 'Soft smoke and fire'),
		flag('shadows', 'SPIDEY_SHADOWS', 'Character shadows (replace the round shadow)'),
		flag('world_shadows', 'SPIDEY_WORLD_SHADOWS', 'Building shadows outdoors'),
		flag('lights', 'SPIDEY_LIGHTS', 'Fire, explosions and energy light up the area'),
		flag('reflections', 'SPIDEY_REFLECTIONS', 'Reflections on shiny floors and water'),
	]],
	['Sound', [
		volume('master_volume', 'SPIDEY_MASTER_VOLUME', 'Master volume'),
		volume('music_volume', 'SPIDEY_MUSIC_VOLUME', 'Music and voices'),
		volume('sfx_volume', 'SPIDEY_SFX_VOLUME', 'Sound effects'),
	]],
	['Controls', [
		flag('modern_controls', 'SPIDEY_MODERN_CONTROLS', 'Modern controls (WASD and mouse look)'),
		choice('mouse_sensitivity', 'SPIDEY_MOUSE_SENSITIVITY', 'Mouse sensitivity', 3, same([0.5, 1, 2, 3, 4, 5, 7, 10, 15, 20])),
		flag('invert_mouse_y', 'SPIDEY_INVERT_MOUSE_Y', 'Invert vertical mouse look', false),
		flag('skip_movies', 'SPIDEY_SKIP_MOVIES', 'Skip all movies', false),
	]],
];

const all = groups.flatMap(([, list]) => list);
export const defaults = () => Object.fromEntries(all.map((s) => [s.key, s.value]));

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
	return result;
}

// Builds the form. change gets called after every edit.
export function show(container, values, change) {
	container.replaceChildren(...groups.map(([title, list]) => {
		const group = document.createElement('fieldset');
		const legend = document.createElement('legend');
		legend.textContent = title;
		group.append(legend, ...list.map((s) => {
			const label = document.createElement('label');
			label.className = s.type;
			const input = document.createElement(s.type === 'choice' ? 'select' : 'input');
			input.name = s.key;
			const text = document.createElement('span');
			text.textContent = s.label;
			if (s.type === 'flag') {
				input.type = 'checkbox';
				input.checked = values[s.key];
				input.onchange = () => { values[s.key] = input.checked; change(); };
				label.append(input, text);
			} else if (s.type === 'choice') {
				input.append(...s.options.map(([value, name]) => new Option(name, value, false, value === values[s.key])));
				input.onchange = () => { values[s.key] = s.options[input.selectedIndex][0]; change(); };
				label.append(text, input);
			} else {
				Object.assign(input, { type: 'range', min: 0, max: 100, value: values[s.key] });
				const number = document.createElement('output');
				number.textContent = values[s.key];
				input.oninput = () => { number.textContent = values[s.key] = input.valueAsNumber; change(); };
				label.append(text, input, number);
			}
			return label;
		}));
		return group;
	}));
}
