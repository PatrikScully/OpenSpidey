// The page speaks the language of the game. The English text is the key, so a
// text without a translation just stays English.

let texts = null;		// texts.js, only loaded for another language
let column = -1;		// -1 is English
let wanted = 'en';
const codes = ['fr', 'de', 'it', 'es'];		// the columns of texts.js

export function tr(text, values = {}) {
	return (texts?.[text]?.[column] ?? text).replace(/\{(\w+)\}/g, (all, name) => values[name] ?? all);
}

// Everything that index.html says, before the page changes any of it. The
// notices of the owners stay as they are.
const written = [];
const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
while (walker.nextNode()) {
	const node = walker.currentNode, [, before, words, after] = /^(\s*)(.*?)(\s*)$/s.exec(node.data);
	if (words && !node.parentElement.closest('script, blockquote'))
		written.push((name) => { node.data = before + name(words.replace(/\s+/g, ' ')) + after; });
}
for (const attribute of ['aria-label', 'data-hint'])
	for (const element of document.querySelectorAll(`[${attribute}]`)) {
		const words = element.getAttribute(attribute);
		written.push((name) => element.setAttribute(attribute, name(words)));
	}

export async function prepare() {
	texts ??= (await import('./texts.js')).texts;
}

// Without a wait when the texts are there already, see prepare().
export async function use(code) {
	wanted = code;
	if (code !== 'en' && !texts) await prepare();
	column = codes.indexOf(wanted);
	document.documentElement.lang = column < 0 ? 'en' : wanted;
	for (const write of written) write(tr);
}
