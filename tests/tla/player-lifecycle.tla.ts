// Model of overlapping player.open() calls in packages/core/src/player.js:
//   const mrl = await this.vlc._mount(source);
//   const previous = this._mrls;
//   this._mrls = [mrl];
//   await this._call('open', { s: [mrl, ...] });
//   for (const m of previous) this.vlc._unmount(m);
//
// Models two concurrent open() calls (A and B) on the same Player instance,
// plus worker.js mount tracking (mounted set vs active MRL VLC is playing).

// Worker mounts state
let mountedA = false;
let mountedB = false;

// Active media MRL currently opened in VLC C engine ("none" | "A" | "B")
let activeInVlc = "none";

// Strict FIFO queue mirroring bridge.c's single control thread
let openQueue: string[] = [];

// Player._mrls (single string here: "none" | "A" | "B")
let playerMrls = "none";

// Two concurrent open() calls:
// "idle" | "mounting" | "calling_open" | "unmounting" | "done"
let aState = "idle";
let aPrev = "none";

let bState = "idle";
let bPrev = "none";

// --- Call A: player.open(A) ---

export const aStartMount = () => {
  if (aState !== "idle") return;
  aState = "mounting";
};

export const aFinishMount = () => {
  if (aState !== "mounting") return;
  mountedA = true;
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
  bState = "mounting";
};

export const bFinishMount = () => {
  if (bState !== "mounting") return;
  mountedB = true;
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

// The MRL currently active in VLC should still be mounted in the worker FS!
export const activeMrlStillMounted = () => {
  if (activeInVlc === "A") return mountedA;
  if (activeInVlc === "B") return mountedB;
  return true;
};

// After both calls finish, the active MRL matches player._mrls
export const activeMatchesPlayerMrls = () => {
  if (aState !== "done" || bState !== "done") return true;
  return activeInVlc === playerMrls;
};
