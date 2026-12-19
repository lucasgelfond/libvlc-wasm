// Model of the lock-free triple-buffer video handoff between:
//   producer: native/webframe.c (Prepare, Display, Close)
//   consumer: packages/core/src/renderer.js (tick claim loop, upload, release)
//
// Shared atomic fields in wv_video_t:
//   front: -1 (none/closed) or buffer index 0..2
//   reading: -1 (idle) or buffer index 0..2 being uploaded
//   seq: monotonic frame counter (bounded here for finite model checking)
//   drawn: last seq drawn by consumer
//   freed: whether Close() has freed the buffer backing memory

const BUF_COUNT = 3;
const MAX_SEQ = 4;

// Shared state
let front = -1;
let reading = -1;
let seq = 0;
let drawn = 0;
let freed = false;

// Producer (single vout thread) PC & locals
// pState: "idle" | "picked" | "close_wait_draw" | "close_wait_read" | "closed"
let pState = "idle";
let pFrontSnap = -1;
let pReadSnap = -1;
let pIdx = -1;
let pWriting = -1; // buffer currently being copied into (-1 = none)

// Consumer (single page RAF thread) PC & locals
// cState: "idle" | "got_front" | "stored_reading" | "uploading"
let cState = "idle";
let cFront = -1;
let cReading = -1; // buffer currently being uploaded (-1 = none)
let cSeqSnap = 0;

// --- Producer actions (native/webframe.c) ---

// Prepare(): read front, then read reading (separate atomic loads in C!)
export const prodReadFront = () => {
  if (pState !== "idle" || seq >= MAX_SEQ) return;
  pFrontSnap = front;
  pState = "prep_read_reading";
};

export const prodPickAndCopy = () => {
  if (pState !== "prep_read_reading") return;
  pReadSnap = reading;
  let idx = 0;
  if (idx === pFrontSnap || idx === pReadSnap) idx = 1;
  if (idx === pFrontSnap || idx === pReadSnap) idx = 2;
  pIdx = idx;
  pWriting = idx;
  pState = "picked";
};

// Display(): finish copying, publish front, bump seq
export const prodDisplay = () => {
  if (pState !== "picked") return;
  pWriting = -1;
  front = pIdx;
  seq += 1;
  pState = "idle";
};

// Close(): wait for draw (bounded timeout), clear front = -1, wait for reading < 0
export const prodStartClose = () => {
  if (pState !== "idle") return;
  pState = "close_wait_draw";
};

export const prodCloseClearFront = () => {
  if (pState !== "close_wait_draw") return;
  // Either drawn caught up or CLOSE_WAIT_MS elapsed
  front = -1;
  pState = "close_wait_read";
};

export const prodCloseFree = () => {
  if (pState !== "close_wait_read") return;
  // webframe.c: if (atomic_load(&v->reading) < 0) free(sys->mem);
  // Otherwise it intentionally leaks rather than freeing memory being read.
  if (reading < 0) {
    freed = true;
    pState = "closed";
  }
};

// Timeout branch in Close(): leaks buffers rather than freeing while reading >= 0
export const prodCloseLeak = () => {
  if (pState !== "close_wait_read") return;
  if (reading >= 0) {
    pState = "closed";
  }
};

// --- Consumer actions (packages/core/src/renderer.js) ---

// tick(): load seq and front
export const consLoadFront = () => {
  if (cState !== "idle") return;
  cSeqSnap = seq;
  if (cSeqSnap === drawn) return;
  const f = front;
  if (f < 0 || f >= BUF_COUNT) return;
  cFront = f;
  cState = "got_front";
};

// tick(): store reading = front
export const consStoreReading = () => {
  if (cState !== "got_front") return;
  reading = cFront;
  cState = "stored_reading";
};

// tick(): re-check front === cFront; if mismatch, retry loop WITHOUT clearing
// reading (finally only runs on exit/return 'idle' when front < 0).
export const consVerifyClaim = () => {
  if (cState !== "stored_reading") return;
  if (front === cFront) {
    cReading = cFront;
    cState = "uploading";
  } else {
    // Loop retries: if front is now < 0, tick() returns 'idle' and finally clears reading.
    if (front < 0 || front >= BUF_COUNT) {
      reading = -1;
      cState = "idle";
    } else {
      cFront = front;
      cState = "got_front";
    }
  }
};

// tick(): finish texture upload, release reading = -1, store drawn = seq
export const consFinishUpload = () => {
  if (cState !== "uploading") return;
  cReading = -1;
  reading = -1;
  drawn = cSeqSnap;
  cState = "idle";
};

// --- Safety invariants ---

// Producer never writes into the buffer the consumer is currently uploading
export const noTornRead = () => {
  return !(pWriting >= 0 && cReading >= 0 && pWriting === cReading);
};

// Consumer never uploads from memory after Close() freed it
export const noUseAfterFree = () => {
  return !(freed && cReading >= 0);
};

// Picked buffer index is always in 0..2
export const validBufferIndex = () => {
  return (pWriting === -1 || (pWriting >= 0 && pWriting < BUF_COUNT)) &&
         (cReading === -1 || (cReading >= 0 && cReading < BUF_COUNT));
};

// Drawn never exceeds seq
export const drawnWithinSeq = () => {
  return drawn <= seq;
};
