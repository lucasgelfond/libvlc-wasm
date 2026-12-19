// Model of overlapping player.open() calls in packages/core/src/player.js
// with the _openGen stale-mount guard + FIFO bridge.c control queue:
//   const openGen = (this._openGen = (this._openGen ?? 0) + 1);
//   const mrl = await this.vlc._mount(source);
//   if (openGen !== this._openGen) { this.vlc._unmount(mrl); return this; }
//   const previous = this._mrls;
//   this._mrls = [mrl];
//   await this._call('open', { s: [mrl, ...] });
//   for (const m of previous) this.vlc._unmount(m);
//   if (openGen !== this._openGen) return this;

// Worker mounts state
let mountedA = false;
let mountedB = false;

// Active media MRL currently opened in VLC C engine ("none" | "A" | "B")
let activeInVlc = "none";

// Strict FIFO queue mirroring bridge.c's single control thread
let openQueue: string[] = [];

// Player state
let openGen = 0;
let lastStarted = "none";
let playerMrls = "none";

// Two concurrent open() calls:
// "idle" | "mounting" | "calling_open" | "unmounting" | "done"
let aState = "idle";
let aGen = 0;
let aPrev = "none";

let bState = "idle";
let bGen = 0;
let bPrev = "none";

// --- Call A: player.open(A) ---

export const aStartMount = () => {
  if (aState !== "idle") return;
  openGen += 1;
  aGen = openGen;
  lastStarted = "A";
  aState = "mounting";
};

export const aFinishMount = () => {
  if (aState !== "mounting") return;
  mountedA = true;
  if (aGen !== openGen) {
    mountedA = false; // dropped stale mount
    aState = "done";
    return;
  }
  aPrev = playerMrls;
  playerMrls = "A";
  openQueue.push("A");
  aState = "calling_open";
};

export const aFinishOpen = () => {
  if (aState !== "calling_open" || openQueue[0] !== "A") return;
  openQueue.shift();
  activeInVlc = "A";
  aState = "unmounting";
};

export const aUnmountPrev = () => {
  if (aState !== "unmounting") return;
  if (aPrev === "A") mountedA = false;
  if (aPrev === "B") mountedB = false;
  aState = "done";
};

// --- Call B: player.open(B) ---

export const bStartMount = () => {
  if (bState !== "idle") return;
  openGen += 1;
  bGen = openGen;
  lastStarted = "B";
  bState = "mounting";
};

export const bFinishMount = () => {
  if (bState !== "mounting") return;
  mountedB = true;
  if (bGen !== openGen) {
    mountedB = false; // dropped stale mount
    bState = "done";
    return;
  }
  bPrev = playerMrls;
  playerMrls = "B";
  openQueue.push("B");
  bState = "calling_open";
};

export const bFinishOpen = () => {
  if (bState !== "calling_open" || openQueue[0] !== "B") return;
  openQueue.shift();
  activeInVlc = "B";
  bState = "unmounting";
};

export const bUnmountPrev = () => {
  if (bState !== "unmounting") return;
  if (bPrev === "A") mountedA = false;
  if (bPrev === "B") mountedB = false;
  bState = "done";
};

// --- Invariants ---

// The MRL currently active in VLC is always still mounted in the worker FS
export const activeMrlStillMounted = () => {
  if (activeInVlc === "A") return mountedA;
  if (activeInVlc === "B") return mountedB;
  return true;
};

// After both calls finish, the active MRL matches player._mrls AND the latest open() wins
export const latestOpenWins = () => {
  if (aState !== "done" || bState !== "done") return true;
  return activeInVlc === playerMrls && activeInVlc === lastStarted;
};

// No stale unreferenced mount leaks once both calls complete
export const noStaleMountLeak = () => {
  if (aState !== "done" || bState !== "done") return true;
  if (activeInVlc === "A") return mountedA && !mountedB;
  if (activeInVlc === "B") return mountedB && !mountedA;
  return !mountedA && !mountedB;
};
