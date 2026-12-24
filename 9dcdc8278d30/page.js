// The page around the game: the cartridge file, which stays in this browser
// and is never sent anywhere, and the touch buttons.
const $ = id => document.getElementById(id);
let insertFiles, offered = null, remembered = false;

// The cartridge is kept in the browser's own database, to be asked for once.
function store(mode, act) {
  return new Promise((done, failed) => {
    const open = indexedDB.open("care-bears", 1);
    open.onupgradeneeded = () => open.result.createObjectStore("cartridge");
    open.onerror = () => failed(open.error);
    open.onsuccess = () => {
      const request = act(open.result.transaction("cartridge", mode).objectStore("cartridge"));
      request.onsuccess = () => done(request.result);
      request.onerror = () => failed(request.error);
    };
  });
}

function ask() {
  $("ask").textContent = "The game needs its cartridge: choose or drop your care.bin, or both chip dumps. The file stays on this device.";
  $("choose").hidden = false;
  $("start").hidden = false;
  document.body.classList.remove("playing");
}

async function offer(files) {
  $("message").textContent = "";
  offered = await Promise.all([...files].map(async f => new Uint8Array(await f.arrayBuffer())));
  remembered = false;
  insertFiles(offered);
}

// Browsers let sound start only from within the handler of a touch, click or
// key, and iPhones stop it again when the page was away: so every one of those
// starts it if it is not running.
let sound = null;
const startSound = () => { if (sound && sound.state !== "running") sound.resume().catch(() => {}); };
for (const kind of ["touchend", "pointerup", "click", "keydown"]) addEventListener(kind, startSound, { capture: true, passive: true });

export function soundContext() {
  // As a game or video does: also heard with an iPhone's silent switch on.
  if (navigator.audioSession) navigator.audioSession.type = "playback";
  return sound ??= new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "interactive" });
}

export function chooseCartridge() { $("file").click(); }

export function cartridgeAccepted() {
  $("start").hidden = true;
  document.body.classList.add("playing");
  $("game").focus();
  if (offered && !remembered) store("readwrite", s => s.put(offered, "files")).catch(e => console.warn("not remembered:", e));
}

export function showMessage(text) {
  $("message").textContent = text;
  ask();
}

function touchControls(touch, menu) {
  for (const button of document.querySelectorAll("#touch [data-action]")) {
    const set = on => { button.classList.toggle("on", on); touch(+button.dataset.action, on); };
    button.onpointerdown = e => { button.setPointerCapture(e.pointerId); set(true); };
    button.onpointerup = button.onpointercancel = () => set(false);
  }
  $("menu").onclick = menu;
  const stick = $("stick"), knob = stick.firstElementChild, held = [false, false, false, false];
  const move = (x, y) => {
    knob.style.transform = `translate(${x}px, ${y}px)`;
    const far = Math.hypot(x, y) > 18, [ax, ay] = [Math.abs(x), Math.abs(y)];
    // Eight directions: an axis counts unless the other is much stronger.
    [far && y < 0 && ay > ax * .41, far && y > 0 && ay > ax * .41, far && x < 0 && ax > ay * .41, far && x > 0 && ax > ay * .41]
      .forEach((on, i) => { if (on !== held[i]) touch(i, held[i] = on); });
  };
  const follow = e => {
    const r = stick.getBoundingClientRect();
    const x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2, k = Math.min(1, 54 / (Math.hypot(x, y) || 1));
    move(x * k, y * k);
  };
  stick.onpointerdown = e => { stick.setPointerCapture(e.pointerId); follow(e); };
  stick.onpointermove = e => { if (stick.hasPointerCapture(e.pointerId)) follow(e); };
  stick.onpointerup = stick.onpointercancel = () => move(0, 0);
}

export async function begin(init, insert, touch, menu) {
  insertFiles = insert;
  $("choose").onclick = chooseCartridge;
  $("file").onchange = e => { if (e.target.files.length) offer(e.target.files); e.target.value = ""; };
  addEventListener("dragover", e => e.preventDefault());
  addEventListener("drop", e => { e.preventDefault(); if (e.dataTransfer.files.length) offer(e.dataTransfer.files); });
  addEventListener("contextmenu", e => e.preventDefault());
  touchControls(touch, menu);
  try {
    await init();
  } catch (e) {
    $("ask").textContent = "The game could not be loaded: " + e;
    return;
  }
  const files = await store("readonly", s => s.get("files")).catch(() => null);
  if (files) {
    offered = files;
    remembered = true;
    insert(files);
  } else ask();
}
