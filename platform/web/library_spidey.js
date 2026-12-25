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

  spidey_play__deps: ['$spideyTell'],
  spidey_play: (what, number, file, volume, left, right) =>
    spideyTell({ type: UTF8ToString(what), a: number, file: UTF8ToString(file), c: volume, left, right }),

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

  $spideyIdle: null,

  spidey_present__deps: ['$GL', '$spideyTell', '$spideyIdle', '$callUserCallback'],
  spidey_present__async: true,
  spidey_present: () => Asyncify.handleSleep((wakeUp) => {
    // The canvas of a worker shows nothing before the worker is idle. The page
    // can show a bitmap at once.
    const bitmap = GL.currentContext.GLctx.canvas.transferToImageBitmap();
    spideyTell({ type: 'picture', bitmap }, [bitmap]);
    // Go back to the event loop once per picture. Chrome frees the memory of
    // the shown pictures only there. Without this the game takes hundreds of
    // megabytes more every second, and a phone gets very slow.
    spideyIdle ??= new MessageChannel();
    spideyIdle.port1.onmessage = () => callUserCallback(wakeUp);
    spideyIdle.port2.postMessage(0);
  }),

  // ---------------------------------------------------------- game files

  // data.pkr and CD.WAD are too big for the memory of the game. They stay on
  // the disk of the player, FileReaderSync reads parts without waiting.
  $spideyData: [],

  $spideyDownload__deps: ['$spideyTell'],
  $spideyDownload: async (url, prefix, version, part, parts) => {
    const name = prefix + version;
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
    let file = null, handle = null, pieces = [], done = 0, shown = 0;
    try {
      // files of older versions
      for await (const key of directory.keys())
        if (key.startsWith(prefix)) await directory.removeEntry(key).catch(() => {});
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
          pieces = [await (await handle.getFile()).slice(0, done).arrayBuffer()];
          file = null;
          handle = null;
          pieces.push(value);
        }
      } else {
        pieces.push(value);
      }
      done += value.length;
      if (done - shown > 1 << 20) {
        shown = done;
        spideyTell({ type: 'progress', done, total, part, parts });
      }
    }
    if (total && done !== total) {
      file?.close();
      throw new Error('the download stopped early');
    }
    if (!file) return new Blob(pieces);
    file.flush();
    file.close();
    await directory.getFileHandle(name + '.ready', { create: true });
    return handle.getFile();
  },

  spidey_prepare_files__deps: ['$spideyData', '$spideyDownload', '$spideyTell', '$callUserCallback'],
  // archive: 1 Enter Electro, 2 the PlayStation version of the first game
  spidey_prepare_files: (archive, ready) => {
    {{{ runtimeKeepalivePush() }}}
    const wanted = [{ folder: 'assets/', file: 'data.pkr', prefix: 'data-' }];
    if (archive === 1) wanted.push({ folder: 'assets/sm2/', file: 'CD.WAD', prefix: 'wad-' });
    if (archive === 2) wanted.push({ folder: 'assets/ps1/', file: 'CD.WAD', prefix: 'ps1-' });
    const load = async () => {
      for (const [i, { folder, file, prefix }] of wanted.entries()) {
        const version = await fetch(folder + 'version.txt', { cache: 'no-cache' });
        if (!version.ok) throw new Error(`${folder}version.txt: ${version.status}`);
        const text = (await version.text()).trim();
        // only one tab downloads, the others wait and use the same file
        const download = () => spideyDownload(folder + file, prefix, text, i + 1, wanted.length);
        const blob = navigator.locks ? await navigator.locks.request('game-files', download) : await download();
        spideyData[i] = { blob, blocks: new Map() };
      }
    };
    load().then(() => {
      {{{ runtimeKeepalivePop() }}}
      callUserCallback(() => {{{ makeDynCall('v', 'ready') }}}());
    }, (error) => spideyTell({ type: 'failed', text: String(error?.message || error) }));
  },

  spidey_register_backend__deps: ['$wasmFS$backends', '$spideyData'],
  spidey_register_backend: (backend, which) => {
    const BLOCK = 1 << 18, KEPT = 64;
    const block = (index) => {
      const { blob, blocks } = spideyData[which];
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
      getSize: () => spideyData[which].blob.size,
      setSize: () => -1,
      write: () => -1,
      read: (file, buffer, length, offset) => {
        length = Math.min(length, spideyData[which].blob.size - offset);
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
