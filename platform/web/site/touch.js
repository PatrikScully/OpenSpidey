// Touch controls. They are a gamepad for the game: pad() has the same numbers
// as a real one. The left side is a stick, the buttons are on the right, and a
// finger on the free part of the right side turns the camera.

const SHORTEST = 110;		// ms, a slow phone may only draw 10 pictures per second
const LOOK = 1.6;			// camera speed next to the one of a mouse

// hooks: look(x, y) in pixels, pause(), menu(), used() for every new touch
export function create(root, hooks) {
	const stick = root.querySelector('.stick'), knob = stick.firstElementChild;
	const buttons = [...root.querySelectorAll('[data-button], [data-axis]')];
	const fingers = new Map();		// pointerId to what it holds
	const held = new Map();			// button element to the time it went down
	let move = [0, 0];

	function hold(button) {
		held.set(button, performance.now());
		button.classList.add('held');
	}

	function lift(button) {
		const start = held.get(button);
		if (start === undefined) return;
		const left = SHORTEST - (performance.now() - start);
		if (left > 0) {
			setTimeout(() => { if (held.get(button) === start) lift(button); }, left);
			return;
		}
		held.delete(button);
		button.classList.remove('held');
	}

	function steer(finger, event) {
		const reach = stick.offsetWidth * .38;
		let x = (event.clientX - finger.x) / reach, y = (event.clientY - finger.y) / reach;
		const length = Math.hypot(x, y);
		if (length > 1) {
			x /= length;
			y /= length;
		}
		move = [x, y];
		knob.style.translate = `${x * reach}px ${y * reach}px`;
	}

	function centre() {
		move = [0, 0];
		knob.style.translate = stick.style.left = stick.style.top = '';
		stick.classList.remove('held');
	}

	root.addEventListener('pointerdown', (event) => {
		hooks.used();
		const button = event.target.closest('button');
		if (button) {
			if (button.dataset.call) hooks[button.dataset.call]();
			// one thumb cannot hold this and press another button
			else if ('toggle' in button.dataset) {
				if (held.has(button)) lift(button);
				else hold(button);
			} else {
				hold(button);
				fingers.set(event.pointerId, { kind: 'button', button });
			}
			return;
		}
		const box = root.getBoundingClientRect();
		const x = event.clientX - box.left, y = event.clientY - box.top;
		if (x > box.width * .45) {
			fingers.set(event.pointerId, { kind: 'look', x: event.clientX, y: event.clientY });
			return;
		}
		if ([...fingers.values()].some((finger) => finger.kind === 'stick')) return;
		// the stick comes to the thumb, but stays in the picture
		const half = stick.offsetWidth / 2;
		const left = Math.max(half, x), top = Math.min(Math.max(half, y), box.height - half);
		stick.style.left = `${left}px`;
		stick.style.top = `${top}px`;
		stick.classList.add('held');
		const finger = { kind: 'stick', x: box.left + left, y: box.top + top };
		fingers.set(event.pointerId, finger);
		steer(finger, event);
	});

	root.addEventListener('pointermove', (event) => {
		const finger = fingers.get(event.pointerId);
		if (finger?.kind === 'stick') steer(finger, event);
		if (finger?.kind !== 'look') return;
		hooks.look((event.clientX - finger.x) * LOOK, (event.clientY - finger.y) * LOOK);
		finger.x = event.clientX;
		finger.y = event.clientY;
	});

	function up(event) {
		const finger = fingers.get(event.pointerId);
		if (!finger) return;
		fingers.delete(event.pointerId);
		if (finger.kind === 'stick') centre();
		// a second finger may still be on the same button
		if (finger.kind === 'button' && ![...fingers.values()].some((other) => other.button === finger.button))
			lift(finger.button);
	}
	root.addEventListener('pointerup', up);
	root.addEventListener('pointercancel', up);
	// no zoom, no text selection and no mouse events made from touches
	root.addEventListener('touchstart', (event) => event.preventDefault(), { passive: false });
	root.addEventListener('contextmenu', (event) => event.preventDefault());

	return {
		release() {
			fingers.clear();
			held.clear();
			buttons.forEach((button) => button.classList.remove('held'));
			centre();
		},
		// bits by SDL_GamepadButton, six axes by SDL_GamepadAxis from -1 to 1
		pad() {
			let bits = 0;
			const axes = [...move, 0, 0, 0, 0];
			for (const { dataset } of held.keys()) {
				if (dataset.button) bits |= 1 << dataset.button;
				else axes[dataset.axis] = 1;
			}
			return { bits, axes };
		},
	};
}
