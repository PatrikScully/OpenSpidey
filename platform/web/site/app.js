import * as language from './language.js';
import { tr } from './language.js';
import * as saves from './save.js';
import * as settings from './settings.js';
import * as touch from './touch.js';
import { games, picker, fromAddress, address } from './games.js';

const { touchOnly } = settings;

const $ = (id) => document.getElementById(id);
const stage = $('stage'), canvas = $('picture'), movie = $('movie');

// The same numbers as platform/web/web.h.
const WIDTH = 0, HEIGHT = 1, SHOWN = 2, REFRESH = 3, FULLSCREEN = 4, FOCUS = 5, MOUSE_X = 6, MOUSE_Y = 7,
	MOUSE_BUTTONS = 8, MOVIE_DONE = 9, VOICE_DONE = 10, PAD = 11, PAD_BUTTONS = 12, PAD_AXES = 13,
	EVENT_COUNT = 19, AUDIO_READ = 20, AUDIO_WRITTEN = 21, MOVIE_FAILED = 22, KEYS = 64, EVENTS = 576, AUDIO = 1024,
	EVENTS_KEPT = 64, AUDIO_FRAMES = 8192, STATE_SIZE = AUDIO + AUDIO_FRAMES * 2;
const EVENT_KEY = 1, EVENT_FOCUS = 2, EVENT_PAD = 3;

let state = null;		// Int32Array on the memory of the game
let module = null;
// Each game has its own save and settings. fresh: it saved after the last download,
// asked: no question before the start any more
const slots = Object.fromEntries(Object.keys(games).map((id) => [id, { settings: settings.defaults(), files: {}, fresh: false, asked: false }]));
let game = '';			// sm1 or sm2, nothing while the picker is open
let save = slots.sm1;
let sound = null;		// AudioContext
let running = false;

function set(index, value) {
	if (!state) return;
	Atomics.store(state, index, value);
	Atomics.notify(state, index);
}

function send(type, a = 0, b = 0, c = 0) {
	if (!state) return;
	const count = Atomics.load(state, EVENT_COUNT);
	const at = EVENTS + (count >>> 0) % EVENTS_KEPT * 4;
	[type, a, b, c].forEach((value, i) => Atomics.store(state, at + i, value));
	Atomics.store(state, EVENT_COUNT, count + 1);
}

// ------------------------------------------------------------- start page

function say(text) {
	$('status').textContent = text;
}

// the open game first
const unsaved = () => [game, ...Object.keys(games)].filter((id) => slots[id]?.fresh);
const reminder = () => {
	const [first] = unsaved();
	if (!first) return '';
	return first === game ? tr('You have a new save. Download it before you close this page.')
		: tr('You have a new save in {game}. Download it before you close this page.', { game: games[first].name });
};

const menu = [...document.querySelectorAll('#home button')];
let marked = menu[0];
// so the pictures are there when an entry is marked
const icons = menu.slice(1).map(({ id }) => Object.assign(new Image(), { fetchPriority: 'low', src: `icon-${id}.webp` }));
const title = document.title;	// in English
let screen = '';		// the open menu entry, nothing on the main menu

// The leg of the entry lights up. The pictures are for the right side.
function mark(button) {
	marked = button;
	const at = menu.indexOf(button), row = at % 4;
	menu.forEach((other) => other.classList.toggle('on', other === button));
	$('lit').src = row === 0 || row === 3 ? 'leg-top.svg' : 'leg-mid.svg';
	$('lit').style.scale = `${at < 4 ? -1 : 1} ${row < 2 ? 1 : -1}`;
	const play = button.id === 'play';
	$('hero').toggleAttribute('hidden', !play);
	$('icon').toggleAttribute('hidden', play);
	if (!play) $('icon').src = `icon-${button.id}.webp`;
	$('hint').textContent = button.dataset.hint;
}

// the keys can be opened from the controls too, then Back goes there
let fromControls = false;

function open(name) {
	const last = screen;
	fromControls = false;
	screen = name;
	$('home').hidden = name !== '' || !game;
	if (picker) {
		picker.hidden = name !== '' || game !== '';
		$('current').hidden = name !== '' || !game;
	}
	$('screen').hidden = name === '';
	$('hint').hidden = $('home').hidden;
	$('start').classList.toggle('sub', name !== '');
	const has = name in settings.groups;
	showSettings();
	$('settings').hidden = $('reset').hidden = !has;
	const keys = name === 'keys';
	$('more').hidden = name !== 'controls';
	$('keys-list').hidden = !keys || touchOnly;
	$('touch-list').hidden = !keys || !touchOnly;
	showLayout();
	$('save').hidden = name !== 'upload';
	$('legal').hidden = name !== 'about';
	$('fresh').hidden = name !== 'fresh';
	document.querySelector('footer').hidden = name !== '';
	$('progress').hidden = name !== 'play';
	$('buttons').hidden = name === 'play';
	if (name) {
		showTitle();
		$('title').focus();
		scrollTo(0, 0);
	} else (last === 'about' ? $('about') : game ? marked : card).focus({ preventScroll: true });
	showSave();
}

// Shows the menu of one game, or the picker.
let card = picker?.querySelector('a');
for (const link of picker?.querySelectorAll('a') ?? []) {
	const picture = link.querySelector('img'), plain = () => {
		picture.onerror = null;
		picture.src = games[link.dataset.pick].emblem;
	};
	picture.onerror = plain;
	// it may have failed before this script ran
	if (picture.complete && !picture.naturalWidth) plain();
}
function choose(id) {
	game = id;
	document.body.dataset.game = id;
	if (id) {
		save = slots[id];
		// it may have failed before this script ran
		$('hero').onerror = emblem;
		$('hero').className = games[id].hero === games[id].emblem ? 'emblem' : '';
		if ($('hero').getAttribute('src') !== games[id].hero) $('hero').src = games[id].hero;
		else if ($('hero').complete && !$('hero').naturalWidth) emblem();
		mark(menu[0]);
	}
	if (!picker) return;
	$('current').hidden = !id;
	const cards = [...picker.querySelectorAll('a')];
	card = cards.find((other) => other.dataset.pick === id) ?? card;
	$('current').querySelector('strong').textContent = games[id]?.name ?? '';
	showTitle();
}

function showTitle() {
	document.title = picker && game ? `${games[game].name} | OpenSpidey` : tr(title);
	if (screen) $('title').textContent = screen === 'fresh' ? tr(asking.title) : $(screen).textContent;
}

function showSettings() {
	settings.show($('settings'), screen, save.settings, game, (key) => {
		if (key === 'language') speak(save.settings.language);
	});
}

// The page and the game have one language, also in the other game and its save.
// Without the disc on the server both stay English.
async function speak(code) {
	for (const slot of Object.values(slots)) slot.settings.language = code;
	const there = settings.speaks($('settings'), code);
	await language.use(there ? code : 'en').catch((error) => console.warn(error));
	// the rows are new, the arrow with the focus too
	const button = document.activeElement.closest('#settings button');
	const at = button && [...$('settings').querySelectorAll('button')].indexOf(button);
	showSettings();
	if (button) $('settings').querySelectorAll('button')[at].focus();
	showTitle();
	showSave();
	$('hint').textContent = marked.dataset.hint;
}

function go(id) {
	if (id === game) return;
	history.pushState(null, '', address(id));
	choose(id);
	say(tr(why) || reminder());
	open('');
	scrollTo(0, 0);
}
if (picker) {
	picker.addEventListener('click', (event) => {
		const link = event.target.closest('a');
		// a new tab is a normal link
		if (!link || event.button || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
		event.preventDefault();
		go(link.dataset.pick);
	});
	$('change').onclick = () => go('');
}
addEventListener('popstate', () => {
	if (running) {
		// the back button of a phone, it must not end the game at once
		guardBack();
		// Opera goes back when the mouse moves left with the right button down.
		// That is a player who shoots webs. Opera also keeps the mouseup.
		const shooting = document.pointerLockElement === canvas || performance.now() - lastRight < 1000;
		set(MOUSE_BUTTONS, 0);
		if (!shooting) $('bar-leave').click();
		return;
	}
	const id = fromAddress();
	if (id === game || !picker) return;
	choose(id);
	say(tr(why) || reminder());
	open('');
});

// One more step in the history while the game runs, so that going back stays
// on this page.
function guardBack() {
	if (!history.state?.playing) history.pushState({ playing: true }, '', picker ? address(game) : location.href);
}

// the keys are different without modern controls
function showLayout() {
	$('keys-list').classList.toggle('old', !save.settings.modern_controls);
}

function showSave() {
	const there = games[game]?.save in save.files;
	$('save-info').textContent = there ? tr('Your save is ready. Choose Continue in the game to go on. For another slot, choose {menu}.', { menu: tr(games[game].loadWith) })
		: tr('No save loaded. The game starts from the beginning.');
}

for (const button of menu) {
	button.onmouseenter = button.onfocus = () => mark(button);
	if (!['play', 'download'].includes(button.id)) button.onclick = () => {
		say('');
		open(button.id);
	};
}
$('about').onclick = () => open('about');
$('show-keys').onclick = () => {
	open('keys');
	fromControls = true;
};
$('back').onclick = () => {
	if (fromControls) {
		open('controls');
		$('show-keys').focus();
		return;
	}
	say(tr(why) || reminder());
	open('');
};
// Without the picture of the game.
function emblem() {
	$('hero').onerror = null;
	$('hero').className = 'emblem';
	$('hero').src = games[game].emblem;
}

// The menu also works with the arrow keys and Escape, like the one of the game.
addEventListener('keydown', (event) => {
	if (running || $('start').hidden || event.altKey || event.ctrlKey || event.metaKey) return;
	if (screen) {
		if (event.key === 'Escape' && !$('buttons').hidden) $('back').click();
		return;
	}
	if (document.activeElement.closest('footer, #info')) return;
	if (!game) {
		const cards = [...picker.querySelectorAll('a')], step = { ArrowUp: -1, ArrowLeft: -1, ArrowDown: 1, ArrowRight: 1 }[event.key];
		if (!step) return;
		event.preventDefault();
		// the first key only shows where you are
		const now = cards.indexOf(document.activeElement);
		cards[now < 0 ? 0 : (now + step + cards.length) % cards.length].focus();
		return;
	}
	if (event.key === 'Escape' && picker) return go('');
	const at = menu.indexOf(marked), side = at & 4, row = at & 3;
	const to = { ArrowUp: side | (row + 3 & 3), ArrowDown: side | (row + 1 & 3), ArrowLeft: row, ArrowRight: 4 | row }[event.key];
	if (to === undefined) return;
	event.preventDefault();
	menu[to].focus();
});

function download() {
	const link = document.createElement('a');
	link.href = URL.createObjectURL(saves.pack(game, save));
	link.download = `${games[game].download}-${new Date().toISOString().slice(0, 10)}.json`;
	link.click();
	setTimeout(() => URL.revokeObjectURL(link.href), 10000);
	save.fresh = false;
	if (!running) say(tr('Saved to your downloads. Upload it the next time you play.'));
}
$('download').onclick = $('bar-download').onclick = download;

$('choose').onclick = () => {
	$('file').value = '';
	$('file').click();
};
$('file').onchange = async () => {
	const file = $('file').files[0];
	if (!file) return;
	try {
		const { game: id, ...content } = await saves.unpack(file, slots);
		if (id !== game && !picker) throw new Error(tr('This save is from {game}. This server does not have that game.', { game: games[id].name }));
		if (slots[id].fresh && !confirm(tr('Your new save is not downloaded yet. Replace it?'))) return;
		Object.assign(slots[id], content, { fresh: false, asked: true });
		await speak(content.settings.language);
		const other = id !== game;
		if (other) {
			history.pushState(null, '', address(id));
			choose(id);
			open('upload');
		}
		say(other ? tr('Loaded {file}. It is from {game}, so that game is open now.', { file: file.name, game: games[id].name })
			: tr('Loaded {file}.', { file: file.name }));
	} catch (error) {
		say(error.message);
	}
	showSave();
};
$('reset').onclick = () => {
	const values = settings.defaults();
	// the language is a choice of the player, not a way the game works
	for (const { key } of settings.groups[screen]) if (key !== 'language') save.settings[key] = values[key];
	showSettings();
	showLayout();
};

function progress(part) {
	document.querySelector('#progress div div').style.width = `${part * 100}%`;
}

// What stops the game from running here, or nothing.
function problem() {
	if (!isSecureContext)
		return 'The browser only runs the game over HTTPS or on localhost. Ask the owner of this server to turn on HTTPS.';
	if (!crossOriginIsolated)
		return 'The server does not send the headers the game needs (COOP and COEP).';
	if (typeof OffscreenCanvas === 'undefined' || !new OffscreenCanvas(1, 1).getContext('webgl2'))
		return 'This browser has no WebGL 2 for workers. Try a current Chrome, Edge or Firefox, with hardware acceleration on.';
	return '';
}

const why = problem();
const screenTurns = typeof window.screen.orientation?.lock === 'function';

// The questions before a new game: the language, the version of the first one and
// the ending of the second one. The answers are normal settings.
function questions() {
	if (save.asked || games[game].save in save.files) return [];
	const defaults = settings.defaults();
	return games[game].questions.filter(({ needs, setting, movie }) => needs in $('settings').dataset
		&& save.settings[setting] === defaults[setting] && !(movie && save.settings.skip_movies));
}

let asking = null;		// the open question

function ask([question, ...others]) {
	asking = question;
	say('');
	open('fresh');
	$('fresh-text').textContent = tr(question.text);
	$('fresh-note').textContent = tr(question.note);
	const answers = [...settings.offers(question, $('settings'), question.answers)];
	if (question.setting === 'language') {
		// so the answer changes the page at once, and Play still has its click
		language.prepare().catch(() => {});
		// the language of the browser comes first
		const own = navigator.languages.map((tag) => tag.slice(0, 2)).find((code) => answers.some(([value]) => value === code));
		answers.sort(([a], [b]) => (b === own) - (a === own));
	}
	$('fresh-answers').replaceChildren(...answers.map(([value, name, text]) => {
		const button = document.createElement('button'), more = document.createElement('small');
		button.className = 'primary';
		if (question.setting === 'language') button.lang = value;
		more.textContent = tr(text);
		button.append(tr(name), more);
		button.onclick = async () => {
			save.settings[question.setting] = value;
			const spoken = question.setting === 'language' && speak(value);
			if (others.length) {
				await spoken;
				return ask(others);
			}
			save.asked = true;
			$('play').click();
		};
		return button;
	}));
	$('fresh-answers').firstChild.focus();
}

$('play').onclick = () => {
	if (why || running) return say(tr(why));
	const first = questions();
	if (first.length) return ask(first);
	open('play');
	progress(0);
	say(tr('Starting the game'));
	// these need the click, later they would stay silent
	movie.load();
	sound = new AudioContext({ sampleRate: 44100, latencyHint: 'interactive' });
	sound.resume();
	createVoice();
	// Android can also turn the picture. An iPad cannot, and there a finger
	// that moves down would leave fullscreen.
	if (save.settings.window_mode === 'fullscreen' || touchOnly && screenTurns) fullscreen(true);
	start().catch((error) => stop(error.message));
};

// Back to the start page. The save stays in the memory of the page.
function stop(text) {
	running = false;
	// The game sleeps in its own thread. A new start gets new memory.
	module?.PThread.terminateAllThreads();
	module = state = null;
	pictures.splice(0).forEach((picture) => picture.close());
	pressed.clear();
	useTouch(false);
	movie.hidden = true;
	for (const media of [movie, voice].filter(Boolean)) {
		media.removeAttribute('src');
		media.load();
	}
	sound?.close();
	sound = null;
	release();
	if (document.fullscreenElement) document.exitFullscreen();
	stage.hidden = true;
	if (history.state?.playing) history.back();
	$('loading').hidden = false;
	$('notice').hidden = true;
	$('start').hidden = false;
	open('');
	say(`${text} ${reminder()}`.trim());
}
$('bar-leave').onclick = () => {
	if (confirm(tr('Leave the game? Progress after the last save is lost.'))) stop('');
};
$('bar-fullscreen').onclick = () => fullscreen(!document.fullscreenElement);
// the iPhone has no fullscreen for pages
$('bar-fullscreen').hidden = !document.documentElement.requestFullscreen;

function fullscreen(on) {
	// the whole page, the stage may still be hidden
	if (on) document.documentElement.requestFullscreen?.().then(() => {
		if (touchOnly && screenTurns) window.screen.orientation.lock('landscape').catch(() => {});
		return navigator.keyboard?.lock?.(['Escape']);
	}).catch(() => {});
	else if (document.fullscreenElement) document.exitFullscreen();
}

// ------------------------------------------------------------------ game

async function load(name) {
	const response = await fetch(`assets/${name}`);
	if (!response.ok) throw new Error(tr('The server has no {file} ({status}).', { file: name, status: response.status }));
	return new Uint8Array(await response.arrayBuffer());
}

const loaded = {};		// the small files, by name

async function start() {
	guardBack();
	const { files, environment: own, playstation, languages = {} } = games[game], there = $('settings').dataset;
	const extra = { ...own };
	// the folder in the game of each file
	const places = Object.fromEntries(files.map((name) => [name, '']));
	if (playstation && 'ps1' in there && save.settings.version === 'ps1') {
		for (const name of playstation.files) places[name] = 'ps1';
		Object.assign(extra, playstation.environment);
	}
	const { language } = save.settings;
	if (language in languages && settings.speaks($('settings'), language, game)) {
		// the same folders on the server and in the game
		const folder = game === 'sm2' ? `sm2/${language}` : language;
		for (const name of [languages[language], 'CD.HED', 'CD.WAD']) places[`lang/${folder}/${name}`] = `languages/${folder}`;
		Object.assign(extra, { SPIDEY_LANGUAGE: language, SPIDEY_LANGUAGE_DIR: '/languages' });
	}
	await Promise.all(Object.keys(places).map(async (name) => { loaded[name] ??= await load(name); }));
	running = true;
	const environment = { ...settings.environment(save.settings), ...extra };
	// ?SPIDEY_NAME=value in the address, the test aids of the desktop version
	for (const [name, value] of new URLSearchParams(location.search))
		if (name.startsWith('SPIDEY_')) environment[name] = value;
	module = await createOpenSpidey({
		preRun: [(m) => {
			Object.assign(m.ENV, environment);
			for (const [name, folder] of Object.entries(places)) {
				if (folder) m.FS.createPath('/', folder, true, true);
				m.FS.createDataFile(`/${folder}`, name.split('/').pop(), loaded[name], true, true);
			}
			m.FS.createPath('/', 'save', true, true);
			for (const [path, data] of Object.entries(save.files)) {
				const parts = path.split('/'), name = parts.pop();
				m.FS.createDataFile('/' + parts.join('/'), name, data, true, true);
			}
		}],
		print: (text) => console.log(text),
		printErr: (text) => console.warn(text),
		onAbort: (what) => { if (running) stop(tr('The game stopped: {error}', { error: what })); },
		spideyMessage: receive,
	});
	state = new Int32Array(module.HEAP32.buffer, module._spidey_state(), STATE_SIZE);
	set(REFRESH, 60000);
	set(FOCUS, document.hasFocus() ? 1 : 0);
	set(FULLSCREEN, document.fullscreenElement ? 1 : 0);
	moved = [0, 0];
	resize();
	requestAnimationFrame(frame);
}

// a crash in the thread of the game
addEventListener('error', (event) => {
	if (running && module) stop(tr('The game crashed: {error}. You can still download your last save.', { error: event.message }));
});

const handlers = {
	ended: ({ a }) => stop(a ? tr('The game stopped with error {error}.', { error: a }) : tr('Thank you for playing.')),
	progress({ done, total, part, parts }) {
		const mb = (bytes) => Math.round(bytes / 1048576);
		const values = { part, parts, done: mb(done), total: mb(total) };
		say(total && parts > 1 ? tr('Getting the game, only this once: file {part} of {parts}, {done} of {total} MB', values)
			: total ? tr('Getting the game, only this once: {done} of {total} MB', values) : tr('Getting the game: {done} MB', values));
		progress(total ? done / total : 1);
	},
	failed: ({ text }) => stop(tr('Cannot load the game: {error}', { error: text })),
	started() {
		$('start').hidden = true;
		stage.hidden = false;
		resize();
		document.activeElement?.blur();
		useTouch(touchOnly);
		if (touchOnly) notice(innerHeight > innerWidth ? tr('Tap Jump for Enter. Turn your phone sideways for a bigger picture.') : tr('Tap Jump for Enter.'));
		// a page cannot turn them off
		else if (navigator.userAgent.includes('OPR/') && save.settings.modern_controls)
			notice(tr('Opera has its own mouse gestures on the right button. Turn them off in the settings of Opera, or they can close the game.'));
	},
	picture({ bitmap }) {
		// more than two waiting means the page was busy, skip the oldest
		pictures.push(bitmap);
		if (pictures.length > 2) {
			pictures.shift().close();
			shown();
		}
	},
	save({ path, data }) {
		save.files[path] = data;
		if (path !== games[game].save) return;
		save.fresh = true;
		notice(byTouch ? tr('Game saved. To keep it, tap the three dots at the top and choose Download save.')
			: tr('Game saved. To keep it, press Escape and choose Download save at the top.'));
	},
	mouse: ({ a }) => {
		wantMouse = a !== 0;
		if (!wantMouse) release();
	},
	fullscreen: ({ a }) => fullscreen(a !== 0),
	rumble: ({ a, c }) => {
		const motor = navigator.getGamepads()[padIndex]?.vibrationActuator;
		if (!motor) return;
		if (a) motor.playEffect('dual-rumble', { duration: 5000, strongMagnitude: c, weakMagnitude: c }).catch(() => {});
		else motor.reset().catch(() => {});
	},
	audio: startSound,
	movie: ({ a, file, c }) => {
		movie.src = `assets/${file}`;
		movie.dataset.number = a;
		movie.volume = c;
		movie.hidden = false;
		movie.play().catch((error) => endMovie(a, error));
	},
	'movie stop': ({ a }) => {
		if (Number(movie.dataset.number) !== a) return;
		movie.hidden = true;
		movie.removeAttribute('src');
		movie.load();
	},
	'movie volume': ({ c }) => { movie.volume = Math.min(c, 1); },
	voice: ({ a, file, c, left, right }) => {
		voice.src = `assets/${file}`;
		voice.dataset.number = a;
		sides = [left, right];
		voiceVolume(c);
		voice.play().catch((error) => endVoice(a, error));
	},
	'voice stop': () => voice.pause(),
	'voice pause': ({ a, b }) => {
		if (b) voice.pause();
		else voice.play().catch((error) => endVoice(a, error));
	},
	'voice volume': ({ c }) => voiceVolume(c),
};

function receive(message) {
	if (running) handlers[message.type]?.(message);
}

let noticeTimer = 0;
function notice(text) {
	$('notice').textContent = text;
	$('notice').hidden = false;
	clearTimeout(noticeTimer);
	noticeTimer = setTimeout(() => { $('notice').hidden = true; }, 8000);
}

// --------------------------------------------------------------- picture

const pictures = [];
const screen2d = canvas.getContext('bitmaprenderer', { alpha: false });
const times = [];

function shown() {
	if (!state) return;
	Atomics.add(state, SHOWN, 1);
	Atomics.notify(state, SHOWN);
}

function frame(now) {
	if (!running || !state) return;
	requestAnimationFrame(frame);
	const picture = pictures.shift();
	if (picture) {
		$('loading').hidden = true;
		// the page keeps the proportions of these two
		if (canvas.width !== picture.width || canvas.height !== picture.height) {
			canvas.width = picture.width;
			canvas.height = picture.height;
		}
		screen2d.transferFromImageBitmap(picture);
		shown();
	}
	pollPad();
	times.push(now);
	if (times.length > 90) {
		const steps = times.slice(1).map((t, i) => t - times[i]).sort((a, b) => a - b);
		set(REFRESH, Math.round(1000 / steps[steps.length >> 1]) * 1000);
		times.length = 0;
	}
}

function resize() {
	if (!state || stage.hidden) return;
	if (save.settings.resolution !== 'auto') {
		const [width, height] = save.settings.resolution.split('x').map(Number);
		set(WIDTH, width);
		set(HEIGHT, height);
		return;
	}
	// More than 1440 lines only cost time. A phone has as many on a small
	// screen, there 720 look the same.
	const lines = touchOnly ? 720 / Math.min(stage.clientWidth, stage.clientHeight) : 1440 / stage.clientHeight;
	const ratio = Math.min(devicePixelRatio, lines);
	set(WIDTH, Math.max(320, Math.round(stage.clientWidth * ratio)));
	set(HEIGHT, Math.max(240, Math.round(stage.clientHeight * ratio)));
}
addEventListener('resize', resize);

// ----------------------------------------------------------------- sound

let voice = null;
let sides = [1, 1];		// volume left and right
let gains = null;		// only Enter Electro has voices from the side

// Every start makes a new one, because it stays with its AudioContext.
function createVoice() {
	const own = voice = new Audio();
	own.onended = own.onerror = () => { if (voice === own) endVoice(Number(own.dataset.number), own.error); };
	voice.load();
	gains = null;
	if (game !== 'sm2') return;
	const source = sound.createMediaElementSource(voice), both = sound.createChannelMerger(2);
	gains = [0, 1].map((side) => {
		const gain = sound.createGain();
		source.connect(gain).connect(both, 0, side);
		return gain;
	});
	both.connect(sound.destination);
}

function voiceVolume(volume) {
	if (gains) gains.forEach((gain, side) => { gain.gain.value = volume * sides[side]; });
	else voice.volume = Math.min(volume, 1);
}

async function startSound() {
	if (!sound) return;
	try {
		await sound.audioWorklet.addModule('audio.js');
		const place = (index) => state.byteOffset + index * 4;
		new AudioWorkletNode(sound, 'ring', {
			numberOfInputs: 0, outputChannelCount: [2],
			processorOptions: {
				memory: state.buffer, samples: place(AUDIO), frames: AUDIO_FRAMES,
				read: place(AUDIO_READ), written: place(AUDIO_WRITTEN),
			},
		}).connect(sound.destination);
	} catch (error) {
		console.warn('no sound', error);
	}
}

function endMovie(number, error) {
	if (error && error.name !== 'AbortError') console.warn('movie', error);
	if (Number(movie.dataset.number) !== number) return;
	if (error) set(MOVIE_FAILED, number);
	set(MOVIE_DONE, number);
}

function endVoice(number, error) {
	// a pause while it loads is not the end
	if (error?.name === 'AbortError') return;
	if (error) console.warn('voice', error);
	if (Number(voice.dataset.number) === number) set(VOICE_DONE, number);
}
movie.onended = movie.onerror = () => { if (movie.src) endMovie(Number(movie.dataset.number), movie.error); };

// ----------------------------------------------------------------- input

// KeyboardEvent.code to SDL_Scancode
const codes = {
	Enter: 40, Escape: 41, Backspace: 42, Tab: 43, Space: 44, Minus: 45, Equal: 46, BracketLeft: 47, BracketRight: 48,
	Backslash: 49, Semicolon: 51, Quote: 52, Backquote: 53, Comma: 54, Period: 55, Slash: 56, CapsLock: 57,
	F1: 58, F2: 59, F3: 60, ScrollLock: 71, Insert: 73, Home: 74, PageUp: 75, Delete: 76, End: 77, PageDown: 78,
	ArrowRight: 79, ArrowLeft: 80, ArrowDown: 81, ArrowUp: 82, NumLock: 83, NumpadDivide: 84, NumpadMultiply: 85,
	NumpadSubtract: 86, NumpadAdd: 87, NumpadEnter: 88, Numpad0: 98, NumpadDecimal: 99,
	ControlLeft: 224, ShiftLeft: 225, AltLeft: 226, ControlRight: 228, ShiftRight: 229, AltRight: 230,
};
for (let i = 0; i < 26; i++) codes[`Key${String.fromCharCode(65 + i)}`] = 4 + i;
for (let i = 1; i < 10; i++) {
	codes[`Digit${i}`] = 29 + i;
	codes[`Numpad${i}`] = 88 + i;
}
codes.Digit0 = 39;

const pressed = new Map();
let lastEscape = 0;

function press(code, repeat, alt) {
	if (!repeat) pressed.set(code, performance.now());
	set(KEYS + code, 1);
	send(EVENT_KEY, code, 1, (repeat ? 1 : 0) | (alt ? 2 : 0));
}

function lift(code) {
	const start = pressed.get(code);
	if (start === undefined) return;
	// The game looks 30 times per second. A short tap has to last long enough.
	const left = 50 - (performance.now() - start);
	if (left > 0) {
		setTimeout(() => { if (pressed.get(code) === start) lift(code); }, left);
		return;
	}
	pressed.delete(code);
	set(KEYS + code, 0);
	send(EVENT_KEY, code, 0);
}

function tap(code) {
	press(code, false, false);
	lift(code);
}

addEventListener('keydown', (event) => {
	const code = codes[event.code];
	if (!running || stage.hidden || !code || event.metaKey) return;
	useTouch(false);
	event.preventDefault();
	if (event.code === 'Escape') lastEscape = performance.now();
	press(code, event.repeat, event.altKey);
});
addEventListener('keyup', (event) => {
	const code = codes[event.code];
	if (running && code) lift(code);
});

let wantMouse = true;
let releasing = false;
let lastRight = -Infinity;		// when the right button was last down

function release() {
	if (document.pointerLockElement !== canvas) return;
	releasing = true;
	document.exitPointerLock();
}

canvas.addEventListener('mousedown', (event) => {
	event.preventDefault();
	if (document.pointerLockElement === canvas) mouseButtons(event);
	else if (wantMouse && !byTouch) canvas.requestPointerLock?.()?.catch?.(() => {});
});
addEventListener('mouseup', mouseButtons);
// also over a movie and the buttons at the top
stage.addEventListener('contextmenu', (event) => event.preventDefault());

function mouseButtons(event) {
	// the browser has left 1, right 2, middle 4
	const locked = document.pointerLockElement === canvas, b = event.buttons;
	if (b & 2 || event.button === 2) lastRight = performance.now();
	set(MOUSE_BUTTONS, locked ? (b & 1) | (b & 4) >> 1 | (b & 2) << 1 : 0);
}

let moved = [0, 0];
addEventListener('mousemove', (event) => {
	if (event.buttons & 2) lastRight = performance.now();
	if (document.pointerLockElement === canvas) look(event.movementX, event.movementY);
});
function look(x, y) {
	moved[0] += x * 16;
	moved[1] += y * 16;
	set(MOUSE_X, Math.round(moved[0]) | 0);
	set(MOUSE_Y, Math.round(moved[1]) | 0);
}

// The touch controls are there from the first touch until somebody uses a key
// or a controller.
let byTouch = false;
const fingers = touch.create($('touch'), {
	look,
	pause: () => tap(codes.Escape),
	menu() {
		if (stage.classList.contains('pointer')) stage.classList.remove('pointer');
		else showBar();
	},
	used: () => focus(1),
});
function useTouch(on) {
	if (byTouch === on) return;
	byTouch = on;
	fingers.release();
	$('touch').hidden = !on;
}
stage.addEventListener('pointerdown', (event) => { if (running && event.pointerType === 'touch') useTouch(true); });
// a phone stops the sound for a call or another app, only a touch brings it back
stage.addEventListener('pointerup', () => { if (sound && sound.state !== 'running') sound.resume().catch(() => {}); });

// the buttons at the top, while the mouse is free and moves
let barTimer = 0;
function showBar() {
	stage.classList.add('pointer');
	clearTimeout(barTimer);
	barTimer = setTimeout(() => stage.classList.remove('pointer'), 4000);
}
stage.addEventListener('mousemove', () => { if (!byTouch && document.pointerLockElement !== canvas) showBar(); });

document.addEventListener('pointerlockchange', () => {
	if (document.pointerLockElement === canvas) stage.classList.remove('pointer');
	else if (running) showBar();
	if (document.pointerLockElement === canvas) return;
	set(MOUSE_BUTTONS, 0);
	// The browser takes the Escape key to give the mouse back, so the game
	// does not see it. Pass it on.
	if (running && !releasing && document.hasFocus())
		setTimeout(() => { if (performance.now() - lastEscape > 300) tap(codes.Escape); }, 50);
	releasing = false;
});

document.addEventListener('fullscreenchange', () => set(FULLSCREEN, document.fullscreenElement ? 1 : 0));

function focus(on) {
	if (!running) return;
	if (!on) {
		[...pressed.keys()].forEach(lift);
		fingers.release();
	}
	if (state && Atomics.load(state, FOCUS) === on) return;
	set(FOCUS, on);
	send(EVENT_FOCUS, on);
}
addEventListener('blur', () => focus(0));
addEventListener('focus', () => focus(1));
document.addEventListener('visibilitychange', () => { if (document.hidden) focus(0); });

// Ctrl+W is close to the keys of the game.
addEventListener('beforeunload', (event) => { if (running || unsaved().length) event.preventDefault(); });

let padIndex = -1;
// button of the standard gamepad to SDL_GamepadButton, the triggers are axes
const padButtons = [0, 1, 2, 3, 9, 10, -1, -1, 4, 6, 7, 8, 11, 12, 13, 14, 5];

// EWebPad in web.h, for the names of the buttons. Browsers write the maker as
// 054c or 54c, or only the name.
function padKind(id) {
	if (/\b0?54c\b|dualshock|dualsense|playstation/i.test(id)) {
		if (/\b0?268\b|(playstation|dualshock).?3/i.test(id)) return 7;
		return /\b0?(5c4|9cc|ba0)\b|dualshock/i.test(id) ? 6 : 3;
	}
	// Safari has no numbers, and its first button is the one with the A
	if (/(nintendo|joy-?con|pro controller).* extended gamepad$/i.test(id)) return 5;
	if (/\b0?57e\b|nintendo|joy-?con|switch pro/i.test(id)) return 4;
	return 2;
}

function pollPad() {
	if (!state) return;
	const pad = navigator.getGamepads().find((p) => p?.connected && p.mapping === 'standard');
	if (pad && (pad.buttons.some((b) => b.pressed) || pad.axes.some((value) => Math.abs(value) > .5))) useTouch(false);
	const there = byTouch ? 1 : pad ? padKind(pad.id) : 0;
	if (Atomics.load(state, PAD) !== there) {
		set(PAD, there);
		send(EVENT_PAD, there);
	}
	padIndex = pad ? pad.index : -1;
	if (byTouch || !pad) {
		const { bits, axes } = fingers.pad();
		setPad(bits, axes);
		return;
	}
	let bits = 0;
	padButtons.forEach((to, i) => { if (to >= 0 && pad.buttons[i]?.pressed) bits |= 1 << to; });
	setPad(bits, [...pad.axes.slice(0, 4), pad.buttons[6]?.value ?? 0, pad.buttons[7]?.value ?? 0]);
}

function setPad(bits, axes) {
	set(PAD_BUTTONS, bits);
	axes.forEach((value, i) => set(PAD_AXES + i, Math.round(value * 32767)));
}

// ----------------------------------------------------------------- begin

choose(fromAddress());
showSave();
say(tr(why));
