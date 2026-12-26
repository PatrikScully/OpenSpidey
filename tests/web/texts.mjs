// Every text of the browser version must be in platform/web/site/texts.js, and
// nothing else. Run it with: node tests/web/texts.mjs
import { readFileSync } from 'node:fs';

const site = new URL('../../platform/web/site/', import.meta.url);
const read = (name) => readFileSync(new URL(name, site), 'utf8');
const { texts } = await import(new URL('texts.js', site));

// index.html as Caddy fills it in, with everything on the server or with nothing
function render(page, all) {
	const out = [true];
	return page.replace(/\{\{-?\s*(.*?)\s*-?\}\}|[^{]+|\{/gs, (part, code) => {
		if (code === undefined) return out.every(Boolean) ? part : '';
		if (/^(if|range)\b/.test(code)) out.push(all);
		else if (code === 'else') out.push(!out.pop());
		else if (code === 'end') out.pop();
		return '';
	});
}

const used = new Set();
const page = read('index.html');
const privacy = /ANALYZATI_PRIVACY = \((.*?)\)\n/s.exec(read('../brand.py'))[1];
const counted = [...privacy.matchAll(/"((?:[^"\\]|\\.)*)"/g)].map(([, text]) => text.replaceAll('\\"', '"')).join('');
for (const version of [page, page.replace('No accounts, no cookies, no tracking.', counted)])
	for (const all of [true, false]) {
		const html = render(version, all);
		used.add(/<title>(.*?)<\/title>/.exec(html)[1]);
		const body = html.slice(html.indexOf('<body>')).replace(/<(script|blockquote)\b.*?<\/\1>/gs, '<br>');
		for (const text of body.replace(/<[^>]*>/g, '\0').split('\0')) used.add(text.trim().replace(/\s+/g, ' '));
		for (const [, text] of body.matchAll(/(?:data-hint|aria-label)="([^"]*)"/g)) used.add(text);
	}
// the names of the languages, from the list in the page
for (const name of ['French', 'German', 'Italian', 'Spanish']) used.add(name);

const app = read('app.js'), games = read('games.js'), settings = read('settings.js');
for (const code of [app, read('save.js'), settings])
	for (const [, text] of code.matchAll(/\btr\('((?:[^'\\]|\\.)*)'/g)) used.add(text);
const problem = /function problem\(\) \{.*?\n\}/s.exec(app)[0];
for (const [, text] of problem.matchAll(/return '([^']+)'/g)) used.add(text);
for (const [, text] of games.matchAll(/(?:title|text|note|loadWith): '([^']*)'/g)) used.add(text);
for (const [, list] of games.matchAll(/answers: (\[\[.*?\]\])/gs))
	for (const [, name, text] of list.matchAll(/'([^']*)', '([^']*)'\]/g)) { used.add(name); used.add(text); }
for (const [, text] of settings.matchAll(/\b(?:flag|choice|volume)\('\w+', (?:'\w+'|null), '([^']*)'/g)) used.add(text);
for (const text of ['Off', 'On', 'Window', 'Fullscreen', 'Automatic']) used.add(text);

// names and keys that are the same in every language
const same = new Set(['WASD', 'A', 'B', 'X', 'Y', 'E', 'F', 'Q', 'F3', 'RT', 'RB', 'LT', 'OK', 'GitHub', 'Enter', 'Zip', 'VSync',
	'OpenSpidey', 'Spider-Man', 'Spider-Man:', 'Enter Electro:', ',', '.', 'Enter Electro', 'spidey-decomp', 'Analyzati', 'Memory Card',
	'English', 'Français', 'Deutsch', 'Italiano', 'Español', 'English texts and voices', 'Textes et voix en français',
	'Deutsche Texte und Stimmen', 'Testi in italiano, voci in inglese', 'Textos en español, voces en inglés']);
const places = (text) => (text.match(/\{\w+\}/g) ?? []).sort().join();
const wrong = [];
for (const text of used)
	if (/[a-z]{2}|[A-Z]{2}/i.test(text) && !same.has(text) && !Object.hasOwn(texts, text)) wrong.push(`not translated: ${text}`);
for (const [text, list] of Object.entries(texts)) {
	if (!used.has(text)) wrong.push(`not used: ${text}`);
	if (list.length !== 4 || list.some((other) => !other || places(other) !== places(text))) wrong.push(`not complete: ${text}`);
	// the letters of archivo.woff2
	if (list.some((other) => /[^\x20-\x7e\xa0-\u017f\u2013\u2019\u2026]/.test(other))) wrong.push(`letter without a picture: ${text}`);
}
console.log(wrong.length ? wrong.join('\n') : `${used.size} texts, all checks passed`);
process.exit(wrong.length ? 1 : 0);
