// Plays the sound the game mixes. It is a ring of frames in shared memory.
class Ring extends AudioWorkletProcessor {
	constructor({ processorOptions: { memory, samples, frames, read, written } }) {
		super();
		this.samples = new Float32Array(memory, samples, frames * 2);
		this.read = new Int32Array(memory, read, 1);
		this.written = new Int32Array(memory, written, 1);
		this.frames = frames;
	}

	process(_, [[left, right]]) {
		const at = Atomics.load(this.read, 0);
		const count = Math.min(left.length, (Atomics.load(this.written, 0) - at) | 0);
		for (let i = 0; i < count; i++) {
			const from = ((at + i) >>> 0) % this.frames * 2;
			left[i] = this.samples[from];
			right[i] = this.samples[from + 1];
		}
		if (count > 0) Atomics.store(this.read, 0, (at + count) | 0);
		return true;
	}
}
registerProcessor('ring', Ring);
