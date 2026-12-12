// The XMB hover music encoder for the converter's Python side: atracdenc (LGPL-2.1, built with
// Emscripten by tools/native/at3/build.sh) registered as the Python module ftl_at3, encode(wav bytes)
// -> ATRAC3 RIFF bytes (tools/pbp_art.py). One fresh encoder instance per conversion (it exits after
// one run). Returns false if the encoder can't be loaded: the EBOOT then gets no music.
export async function registerAt3(py, moduleUrl) {
  let inst;
  try {
    const { default: AtracDEnc } = await import(moduleUrl);
    inst = await AtracDEnc({ print: () => {}, printErr: () => {} });
  } catch (e) {
    return false;
  }
  // A new instance per conversion: drop the one Python imported last time (it has exited).
  py.runPython("import sys; sys.modules.pop('ftl_at3', None)");
  py.registerJsModule("ftl_at3", {
    encode(wav) {
      let data;
      if (wav && wav.getBuffer) {
        const b = wav.getBuffer("u8");
        data = b.data.slice();
        b.release();
      } else {
        data = wav;
      }
      inst.FS.writeFile("/in.wav", data);
      let rc;
      try {
        rc = inst.callMain(["-e", "atrac3", "--container", "riff", "-i", "/in.wav", "-o", "/out.at3"]);
      } catch (e) {
        rc = e && typeof e.status === "number" ? e.status : -1;
      }
      if (rc !== 0) throw new Error(`atracdenc failed (${rc})`);
      return inst.FS.readFile("/out.at3");
    },
  });
  return true;
}
