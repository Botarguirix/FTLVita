// Page logic: file pickers, runs the converter worker, offers the PAK for download.
import { makeZip } from "./zip.js";
const $ = (id) => document.getElementById(id);
const dat = $("dat"), exe = $("exe"), go = $("go"), status = $("status"), bar = $("bar"), log = $("log");
let worker = null, busy = false, urls = [];

function setStatus(text, cls) {
  status.textContent = text;
  status.className = "status" + (cls ? " " + cls : "");
}

function refresh() {
  go.disabled = busy || !dat.files.length || !exe.files.length;
}
dat.addEventListener("change", refresh);
exe.addEventListener("change", refresh);

// XMB art the EBOOT gets when these can be fetched (Steam store header for the icon, the FTL wiki's
// title art for the background); otherwise the converter uses the title screen from ftl.dat.
const XMB_ART = {
  // This exact version: the plain header.jpg now carries a "Now in 9 languages!" banner.
  icon: "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/212680/f21426ac9ad51338fa33becce88984758e07c38b/header.jpg?t=1748969356",
  background: "https://static.wikia.nocookie.net/ftl/images/c/c6/FTL.png/revision/latest?path-prefix=ru",
};

// Fetches an image and re-encodes it as PNG (the browser decodes JPEG / WebP, so Pillow needn't).
async function fetchPng(url) {
  try {
    const ctl = new AbortController();
    const timer = setTimeout(() => ctl.abort(), 15000);
    const r = await fetch(url, { mode: "cors", signal: ctl.signal });
    clearTimeout(timer);
    if (!r.ok) return null;
    const bm = await createImageBitmap(await r.blob());
    const c = new OffscreenCanvas(bm.width, bm.height);
    c.getContext("2d").drawImage(bm, 0, 0);
    return await c.convertToBlob({ type: "image/png" });
  } catch (_) {
    return null;
  }
}

// Quick sanity checks before spending minutes on a conversion.
async function checkInputs(d, e, eb) {
  const magic = new Uint8Array(await d.slice(0, 4).arrayBuffer());
  if (String.fromCharCode(...magic) !== "PKG\n") {
    return `"${d.name}" is not FTL's ftl.dat (FTL 1.6.x is needed; older versions stored data differently).`;
  }
  if (e.size < 1 << 20) return `"${e.name}" is too small to be the game executable.`;
  if (eb) {
    const m = new Uint8Array(await eb.slice(0, 4).arrayBuffer());
    if (m[0] !== 0 || String.fromCharCode(m[1], m[2], m[3]) !== "PBP") return `"${eb.name}" is not an EBOOT.PBP.`;
  }
  return null;
}

// Progress lines from tools/convert.py: "  images 250/3100", "  audio 25/170".
const PHASES = { images: [0.02, 0.6], audio: [0.6, 0.97] };
function onLog(text) {
  log.textContent += text + "\n";
  const m = /^\s*(images|audio) (\d+)\/(\d+)/.exec(text);
  if (m) {
    const [a, b] = PHASES[m[1]];
    bar.value = a + (b - a) * (+m[2] / +m[3]);
    setStatus(`Converting ${m[1]}: ${m[2]} / ${m[3]}`);
  }
}

// The latest release's EBOOT.PBP, copied next to this page by the Pages deploy (eboot.json: {tag}).
// Used when none is picked; without it the page still makes the PAK.
async function fetchReleaseEboot() {
  try {
    const r = await fetch("EBOOT.PBP", { cache: "no-cache" });
    if (!r.ok) return null;
    const b = await r.blob();
    const head = new Uint8Array(await b.slice(0, 4).arrayBuffer());
    if (head[0] !== 0 || String.fromCharCode(head[1], head[2], head[3]) !== "PBP") return null;
    return new File([b], "EBOOT.PBP");
  } catch (_) {
    return null;
  }
}
fetch("eboot.json", { cache: "no-cache" }).then((r) => r.ok ? r.json() : null).then((j) => {
  if (j && j.tag) $("ebootver").textContent = ` (${j.tag})`;
}).catch(() => {});

go.addEventListener("click", async () => {
  const d = dat.files[0], e = exe.files[0];
  let eb = $("eboot").files[0] || null;
  const problem = await checkInputs(d, e, eb);
  if (problem) {
    setStatus(problem, "err");
    return;
  }
  busy = true;
  refresh();
  setStatus("Starting...");
  urls.forEach(URL.revokeObjectURL);
  urls = [];
  $("result").hidden = true;
  log.textContent = "";
  bar.hidden = false;
  bar.value = 0;
  const t0 = performance.now();
  worker = worker || new Worker("worker.js", { type: "module" });
  worker.onmessage = (ev) => {
    const m = ev.data;
    if (m.type === "log") onLog(m.text);
    else if (m.type === "stage") setStatus(m.text);
    else if (m.type === "error") finish(`Failed: ${m.text}`, "err");
    else if (m.type === "done") onDone(m, d, e);
  };
  async function onDone(m, d, e) {
    {
      const secs = Math.round((performance.now() - t0) / 1000);
      if (m.pak) {
        const u = URL.createObjectURL(m.pak);
        urls.push(u);
        $("dl").href = u;
        $("dl").textContent = `Download FTLPSP.PAK (${(m.pak.size / 1048576).toFixed(1)} MB)`;
        $("result").hidden = false;
      }
      $("dleboot").hidden = !m.eboot;
      if (m.eboot) {
        const u = URL.createObjectURL(m.eboot);
        urls.push(u);
        $("dleboot").href = u;
      }
      if (m.report) {
        const u = URL.createObjectURL(m.report);
        urls.push(u);
        $("dlrep").href = u;
      }
      $("dlrep").hidden = !m.report;
      $("dlzip").hidden = true;
      if (m.pak) {
        // Everything for the memory stick in one download: PSP/GAME/FTLPSP/ with the EBOOT (if one was
        // picked), the PAK and the very game executable the PAK was made from, under its own name.
        setStatus("Packing the zip...");
        try {
          const dir = "PSP/GAME/FTLPSP/";
          const files = [];
          if (m.eboot) files.push({ name: dir + "EBOOT.PBP", data: m.eboot });
          files.push({ name: dir + "FTLPSP.PAK", data: m.pak }, { name: dir + e.name, data: e });
          const zip = await makeZip(files);
          const u = URL.createObjectURL(zip);
          urls.push(u);
          $("dlzip").href = u;
          $("dlzip").textContent = `Download FTLPSP.zip (${(zip.size / 1048576).toFixed(1)} MB)`;
          $("dlzip").hidden = false;
        } catch (err) {
          onLog(`zip: ${err && err.message || err}`);
        }
      }
      if (m.rc === 0) finish(`Done in ${secs} s.`, "ok");
      else if (m.pak) finish(`Done in ${secs} s, with errors (see the log). The PAK may be incomplete.`, "warn");
      else finish("Conversion failed, see the log.", "err");
      bar.value = 1;
    }
  }
  worker.onerror = (ev) => finish(`Worker error: ${ev.message || ev}`, "err");
  let art = {};
  if (!eb) {
    setStatus("Fetching the latest EBOOT.PBP...");
    eb = await fetchReleaseEboot();
    if (!eb) onLog("No release EBOOT.PBP on this site: making the PAK only.");
  }
  if (eb) {
    setStatus("Fetching the XMB art...");
    const [icon, background] = await Promise.all([fetchPng(XMB_ART.icon), fetchPng(XMB_ART.background)]);
    art = { icon, background };
  }
  worker.postMessage({ cmd: "convert", dat: d, exe: e, eboot: eb, art, rate: +$("rate").value, music: $("music").checked });
});

function finish(text, cls) {
  setStatus(text, cls);
  if (cls === "err") {
    bar.hidden = true;
    // A crashed Python (e.g. out of memory) can't be reused: start a fresh worker next time.
    if (worker) worker.terminate();
    worker = null;
  }
  busy = false;
  refresh();
}
