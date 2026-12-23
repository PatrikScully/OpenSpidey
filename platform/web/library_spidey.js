// The JavaScript side of the web backend. All of this runs in the worker of
// the game. site/app.js is the page.
addToLibrary({
  $spideyTell__deps: ['$CMD_CALL_HANDLER'],
  $spideyTell: (message, transfer) => {
    // Calls Module.spideyMessage on the page. This works although the game
    // never goes back to the event loop.
    postMessage({ cmd: CMD_CALL_HANDLER, handler: 'spideyMessage', args: [message] }, transfer || []);
  },

  spidey_tell__deps: ['$spideyTell'],
  spidey_tell: (what, a, b, c) => spideyTell({ type: UTF8ToString(what), a, b, c }),

  spidey_save__deps: ['$spideyTell'],
  spidey_save: (path, data, size) => {
    // slice makes a copy that is not shared memory
    spideyTell({ type: 'save', path: UTF8ToString(path), data: HEAPU8.slice(data, data + size) });
  },

  // ------------------------------------------------------------- picture

  spidey_gl_create__deps: ['$GL'],
  spidey_gl_create: (width, height) => {
    const handle = GL.createContext(new OffscreenCanvas(width, height), {
      majorVersion: 2, minorVersion: 0, alpha: false, depth: false, stencil: false, antialias: false,
      powerPreference: 'high-performance', enableExtensionsByDefault: true,
    });
    return handle && GL.makeContextCurrent(handle) ? 1 : 0;
  },

  spidey_gl_resize__deps: ['$GL'],
  spidey_gl_resize: (width, height) => {
    const canvas = GL.currentContext.GLctx.canvas;
    canvas.width = width;
    canvas.height = height;
  },

  spidey_gl_extension__deps: ['$GL'],
  spidey_gl_extension: (name) => GL.currentContext.GLctx.getExtension(UTF8ToString(name)) ? 1 : 0,

  spidey_present__deps: ['$GL', '$spideyTell'],
  spidey_present: () => {
    // The canvas of a worker shows nothing before the worker is idle, and the
    // game never is. The page can show a bitmap at once.
    const bitmap = GL.currentContext.GLctx.canvas.transferToImageBitmap();
    spideyTell({ type: 'picture', bitmap }, [bitmap]);
  },

  // ---------------------------------------------------------- game files

  // data.pkr is too big for the memory of the game. It stays on the disk of
  // the player, FileReaderSync reads parts of it without waiting.
  $spideyData: { blob: null, blocks: null },

  $spideyDownload__deps: ['$spideyTell'],
  $spideyDownload: async (url, name) => {
    let directory;
    try {
      directory = await navigator.storage.getDirectory();
      const old = await directory.getFileHandle(name + '.ready').then(() => directory.getFileHandle(name));
      return await old.getFile();
    } catch (e) {
      // not there yet, or this browser has no such storage
    }
    const response = await fetch(url);
    if (!response.ok) throw new Error(`${url}: ${response.status}`);
    const total = Number(response.headers.get('Content-Length')) || 0;
    let file = null, handle = null, parts = [], done = 0, shown = 0;
    try {
      // files of older versions
      for await (const key of directory.keys())
        if (key.startsWith('data-')) await directory.removeEntry(key).catch(() => {});
      handle = await directory.getFileHandle(name, { create: true });
      file = await handle.createSyncAccessHandle();
      file.truncate(0);
    } catch (e) {
      file = null;
    }
    const reader = response.body.getReader();
    for (;;) {
      const { value, done: end } = await reader.read();
      if (end) break;
      if (file) {
        try {
          if (file.write(value, { at: done }) !== value.length) throw new Error('short write');
        } catch (e) {
          // the disk is full, keep the rest in memory
          file.flush();
          file.close();
          parts = [await (await handle.getFile()).slice(0, done).arrayBuffer()];
          file = null;
          handle = null;
          parts.push(value);
        }
      } else {
        parts.push(value);
      }
      done += value.length;
      if (done - shown > 1 << 20) {
        shown = done;
        spideyTell({ type: 'progress', done, total });
      }
    }
    if (total && done !== total) {
      file?.close();
      throw new Error('the download stopped early');
    }
    if (!file) return new Blob(parts);
    file.flush();
    file.close();
    await directory.getFileHandle(name + '.ready', { create: true });
    return handle.getFile();
  },

  spidey_prepare_files__deps: ['$spideyData', '$spideyDownload', '$spideyTell', '$callUserCallback'],
  spidey_prepare_files: (ready) => {
    {{{ runtimeKeepalivePush() }}}
    const load = async () => {
      const version = await fetch('assets/version.txt', { cache: 'no-cache' });
      if (!version.ok) throw new Error(`assets/version.txt: ${version.status}`);
      const name = 'data-' + (await version.text()).trim();
      // only one tab downloads, the others wait and use the same file
      const download = () => spideyDownload('assets/data.pkr', name);
      spideyData.blob = navigator.locks ? await navigator.locks.request('game-files', download) : await download();
      spideyData.blocks = new Map();
    };
    load().then(() => {
      {{{ runtimeKeepalivePop() }}}
      callUserCallback(() => {{{ makeDynCall('vi', 'ready') }}}(spideyData.blob.size));
    }, (error) => spideyTell({ type: 'failed', text: String(error?.message || error) }));
  },

  spidey_register_backend__deps: ['$wasmFS$backends', '$spideyData'],
  spidey_register_backend: (backend) => {
    const BLOCK = 1 << 18, KEPT = 64;
    const block = (index) => {
      const { blob, blocks } = spideyData;
      let data = blocks.get(index);
      if (data) blocks.delete(index);  // put it back as the newest one
      else {
        data = new Uint8Array(new FileReaderSync().readAsArrayBuffer(blob.slice(index * BLOCK, (index + 1) * BLOCK)));
        if (blocks.size >= KEPT) blocks.delete(blocks.keys().next().value);
      }
      blocks.set(index, data);
      return data;
    };
    wasmFS$backends[backend] = {
      allocFile: () => {},
      freeFile: () => {},
      getSize: () => spideyData.blob.size,
      setSize: () => -1,
      write: () => -1,
      read: (file, buffer, length, offset) => {
        length = Math.min(length, spideyData.blob.size - offset);
        let done = 0;
        while (done < length) {
          const at = offset + done, data = block(Math.floor(at / BLOCK)), start = at % BLOCK;
          const part = data.subarray(start, start + length - done);
          HEAPU8.set(part, buffer + done);
          done += part.length;
        }
        return Math.max(done, 0);
      },
    };
  },
});
