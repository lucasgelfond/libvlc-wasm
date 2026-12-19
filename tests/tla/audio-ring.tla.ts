// Model of the SPSC audio ring buffer + flush protocol between:
//   producer: native/webaudio.c (Start, Play/ring_write, Flush, Stop, Drain/DrainPoll)
//   consumer: packages/core/src/audio-worklet.js (process, flushGen/flushPos jump, consume)
//
// Small capacity (CAP = 3) for exhaustive state-space checking.

const CAP = 3;
const MAX_POS = 5; // bound monotonic write index for finite state space
const MAX_FLUSH = 2; // bound flush generation counter for finite state space

// Shared ring state (wv_ring_t)
let write = 0;
let read = 0;
let flushGen = 0;
let flushPos = 0;
let active = 0;

// Producer (single aout thread) state
let pStarted = false;
let pDraining = false;
let pDrainedReported = false;
let pFlushPosSnap = -1; // non-empty while between flush_pos store and flush_gen++

// Consumer (single AudioWorklet thread) state
let cFlushGen = 0;
let cState = "idle"; // "idle" | "jump_read" | "reading"
let cReadSnap = 0;
let cTake = 0;

// --- Producer actions (native/webaudio.c) ---

export const prodStart = () => {
  if (active === 1) return;
  pStarted = false;
  pDraining = false;
  pDrainedReported = false;
  active = 1;
};

// ring_write() chunk write (1 sample at a time; space = cap - (write - read))
export const prodWriteSample = () => {
  if (active !== 1 || pFlushPosSnap >= 0 || write >= MAX_POS) return;
  const used = write - read;
  if (used >= CAP) return; // blocks / drops when full
  write += 1;
  pStarted = true;
  pDrainedReported = false;
};

// Flush() step 1: atomic_store(&r->flush_pos, atomic_load(&r->write))
export const prodFlushStorePos = () => {
  if (active !== 1 || pFlushPosSnap >= 0 || flushGen >= MAX_FLUSH) return;
  pFlushPosSnap = write;
  flushPos = pFlushPosSnap;
};

// Flush() step 2: atomic_fetch_add(&r->flush_gen, 1); clear started/draining
export const prodFlushBumpGen = () => {
  if (pFlushPosSnap < 0) return;
  flushGen += 1;
  pFlushPosSnap = -1;
  pStarted = false;
  pDraining = false;
  pDrainedReported = false;
};

export const prodDrain = () => {
  if (active !== 1 || pDraining || pFlushPosSnap >= 0) return;
  pDraining = true;
  pDrainedReported = false;
};

export const prodDrainPoll = () => {
  if (!pDraining) return;
  // DrainPoll checks ring_used(r) == 0 (i.e. write - read == 0)
  if (write - read === 0) {
    pDraining = false;
    pDrainedReported = true;
  }
};

export const prodStop = () => {
  if (active !== 1 || pFlushPosSnap >= 0 || flushGen >= MAX_FLUSH) return;
  flushPos = write;
  flushGen += 1;
  pStarted = false;
  pDraining = false;
  pDrainedReported = false;
  active = 0;
};

// --- Consumer actions (packages/core/src/audio-worklet.js) ---

// process(): check flushGen !== cFlushGen
export const consCheckFlush = () => {
  if (cState !== "idle" || active !== 1) return;
  if (flushGen !== cFlushGen) {
    cFlushGen = flushGen;
    cState = "jump_read";
  }
};

// process(): Atomics.store(hdr, R.READ, Atomics.load(hdr, R.FLUSH_POS))
export const consJumpRead = () => {
  if (cState !== "jump_read") return;
  read = flushPos;
  cState = "idle";
};

// process(): read `avail = write - read`, clamp n <= frames (1 here)
export const consBeginRead = () => {
  if (cState !== "idle" || active !== 1) return;
  if (flushGen !== cFlushGen) return; // handled by consCheckFlush first
  cReadSnap = read;
  const avail = write - cReadSnap;
  if (avail <= 0) return;
  cTake = 1;
  cState = "reading";
};

// process(): Atomics.store(hdr, R.READ, read + n)
export const consFinishRead = () => {
  if (cState !== "reading") return;
  read = cReadSnap + cTake;
  cTake = 0;
  cState = "idle";
};

// --- Safety invariants ---

// Consumer never advances read past write (no uint32 underflow of avail/used)
export const readNeverExceedsWrite = () => {
  return read <= write;
};

// Used sample count is always within [0, CAP]
export const usedWithinCapacity = () => {
  const used = write - read;
  return used >= 0 && used <= CAP;
};

// Drain is never falsely reported while unread samples remain (unless stopped/flushed)
export const drainOnlyWhenEmpty = () => {
  return !(pDrainedReported && active === 1 && !pStarted && (write - read) > 0);
};
