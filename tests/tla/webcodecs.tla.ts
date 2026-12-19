// Model of the async WebCodecs decoder bridge + fallback protocol:
//   C side:  native/webcodecs.c (Open, Decode/verify/drain, Flush, wv_wc_*)
//   JS side: packages/core/src/engine.js (webCodecsHost: open, verify, decode, drain, reset, close)
//
// Models:
//   - generation counter (gen) invalidating stale frames across Flush/reset
//   - queued frames capped at MAX_QUEUED (2 here) and inflight capped at MAX_INFLIGHT (2)
//   - C calling close() -> JS waiting for pending/chain before wv_wc_free(sys)
//   - wv_wc_push() dropping when queued == MAX_QUEUED WITHOUT decrementing inflight!

const MAX_QUEUED = 2;
const MAX_INFLIGHT = 2;
const MAX_GEN = 2;

// C decoder_sys_t state
let cPhase = "opening"; // "opening" | "verifying" | "ready" | "fallback" | "closed"
let cGen = 0;
let cQueued = 0;
let cInflight = 0;
let cFailed = false;
let cFreed = false;
let cOpenResult = 0; // 0 pending, 1 ok, -1 fail
let cNeedKey = true;

// JS webCodecsHost state
let jsClosing = false;
let jsPendingOpen = true; // initial open() task in flight
let jsPendingVerify = false;
let jsPendingDecode = 0; // packets sent by C not yet processed by JS output
let jsGen = 0;
let jsCallbacksAfterFree = false;

let pendingGens: number[] = []; // FIFO queue of gen values for in-flight packets

// --- C/JS Open + Verify + Fallback ---

export const jsFinishOpenOk = () => {
  if (!jsPendingOpen) return;
  jsPendingOpen = false;
  if (!jsClosing) {
    if (cFreed) { jsCallbacksAfterFree = true; return; }
    cOpenResult = 1;
  }
};

export const jsFinishOpenFail = () => {
  if (!jsPendingOpen) return;
  jsPendingOpen = false;
  if (!jsClosing) {
    if (cFreed) { jsCallbacksAfterFree = true; return; }
    cOpenResult = -1;
  }
};

export const cHandleOpenOk = () => {
  if (cPhase !== "opening" || cOpenResult !== 1) return;
  cPhase = "verifying";
  cOpenResult = 0;
  jsPendingVerify = true;
};

export const cHandleOpenFail = () => {
  if (cPhase !== "opening" || cOpenResult !== -1) return;
  cPhase = "fallback";
  jsClosing = true;
};

export const jsFinishVerifyOk = () => {
  if (!jsPendingVerify) return;
  jsPendingVerify = false;
  if (!jsClosing) {
    if (cFreed) { jsCallbacksAfterFree = true; return; }
    cOpenResult = 1;
  }
};

export const jsFinishVerifyFail = () => {
  if (!jsPendingVerify) return;
  jsPendingVerify = false;
  if (!jsClosing) {
    if (cFreed) { jsCallbacksAfterFree = true; return; }
    cOpenResult = -1;
  }
};

export const cHandleVerifyOk = () => {
  if (cPhase !== "verifying" || cOpenResult !== 1) return;
  cPhase = "ready";
};

export const cHandleVerifyFail = () => {
  if (cPhase !== "verifying" || cOpenResult !== -1) return;
  cPhase = "fallback";
  jsClosing = true;
};

// --- Decode / Push / Flush / Error ---

export const cSubmitPacket = () => {
  if (cPhase !== "ready" || cFailed) return;
  if (cInflight > MAX_INFLIGHT && cQueued === 0) return; // backpressure wait
  if (cInflight >= 3) return; // keep finite state space
  cNeedKey = false;
  cInflight += 1;
  jsPendingDecode += 1;
  pendingGens.push(cGen);
};

// JS decodes a frame and invokes wv_wc_push(sys, gen, ...)
export const jsPushFrame = () => {
  if (pendingGens.length === 0) return;
  const g = pendingGens.shift()!;
  jsPendingDecode = pendingGens.length;
  if (jsClosing) return;
  if (cFreed) { jsCallbacksAfterFree = true; return; }
  // Mirrors native/webcodecs.c wv_wc_push():
  if (g !== cGen || cQueued === MAX_QUEUED) {
    // Dropped without decrementing cInflight!
    return;
  }
  cQueued += 1;
  if (cInflight > 0) cInflight -= 1;
};

export const cOutputReady = () => {
  if (cQueued <= 0) return;
  cQueued = 0;
};

export const cFlush = () => {
  if (cPhase !== "ready" || cGen >= MAX_GEN) return;
  cGen += 1;
  cQueued = 0;
  cInflight = 0;
  cNeedKey = true;
  jsGen = cGen;
};

export const jsError = () => {
  if (jsClosing || (cPhase !== "ready" && cPhase !== "verifying")) return;
  if (cFreed) { jsCallbacksAfterFree = true; return; }
  cFailed = true;
};

export const cReloadOnFail = () => {
  if (cPhase !== "ready" || !cFailed) return;
  cPhase = "fallback";
  jsClosing = true;
};

// --- Close + deferred wv_wc_free ---

export const cRequestClose = () => {
  if (cPhase === "closed") return;
  cPhase = "closed";
  jsClosing = true;
};

// JS close() waits for all pending/chain promises before calling wv_wc_free(sys)
export const jsFreeSys = () => {
  if (!jsClosing || cFreed) return;
  if (jsPendingOpen || jsPendingVerify || jsPendingDecode > 0) return;
  cFreed = true;
};

// --- Invariants ---

// No JS callback ever touches freed C decoder_sys_t memory
export const noUseAfterFree = () => !jsCallbacksAfterFree;

// cQueued never exceeds MAX_QUEUED
export const queueBounded = () => cQueued >= 0 && cQueued <= MAX_QUEUED;

// cInflight never goes negative
export const inflightNonNegative = () => cInflight >= 0;

// CHECK: If all JS decodes settle (jsPendingDecode === 0) and queue is empty,
// can cInflight leak > 0 because wv_wc_push dropped when queued == MAX_QUEUED?
export const noLeakedInflightOnFullQueue = () => {
  if (cPhase !== "ready" || jsPendingDecode > 0) return true;
  return cInflight === 0;
};
