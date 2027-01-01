// Stereo ring-buffer AudioWorkletProcessor for streaming Blood Wasm32 mixer output.
const RING_FRAMES = 16384;
const RING_MASK = RING_FRAMES - 1;
const LOW_WATER_FRAMES = 1024;
const clampPcm = (v) => (Number.isFinite(v) ? (v > 1 ? 1 : v < -1 ? -1 : v) : 0);

class FletchAudioProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.left = new Float32Array(RING_FRAMES);
    this.right = new Float32Array(RING_FRAMES);
    this.readPos = 0;
    this.writePos = 0;
    this.queued = 0;
    this.droppedFrames = 0;
    this.needPending = false;
    this.stopped = false;
    this.recycleQueue = [];
    this.port.onmessage = (ev) => {
      const msg = ev.data;
      if (!msg || typeof msg !== "object") return;
      if (msg.type === "stop") {
        this.readPos = 0;
        this.writePos = 0;
        this.queued = 0;
        this.needPending = false;
        this.stopped = true;
        this.left = null;
        this.right = null;
        this.recycleQueue.length = 0;
        this.port.onmessage = null;
        try { this.port.close(); } catch {}
        return;
      }
      if (msg.type === "clear") {
        this.readPos = 0;
        this.writePos = 0;
        this.queued = 0;
        this.droppedFrames = 0;
        this.needPending = false;
        return;
      }
      if (msg.type === "nack") {
        this.needPending = false;
        return;
      }
      if (msg.type === "push" && !this.stopped && this.left && this.right) {
        const l = msg.left;
        const r = msg.right;
        if (!(l instanceof Float32Array) || !(r instanceof Float32Array)) {
          this.needPending = false;
          return;
        }
        const req = Math.min(l.length | 0, r.length | 0);
        if (req <= 0) { this.needPending = false; return; }
        const space = RING_FRAMES - this.queued;
        const count = Math.min(req, space);
        const droppedNow = req - count;
        if (droppedNow > 0) {
          this.droppedFrames += droppedNow;
        }
        if (count > 0) {
          let wp = this.writePos;
          for (let i = 0; i < count; i++) {
            this.left[wp] = clampPcm(l[i]);
            this.right[wp] = clampPcm(r[i]);
            wp = (wp + 1) & RING_MASK;
          }
          this.writePos = wp;
          this.queued += count;
        }
        this.needPending = false;
        if (
          msg.recycle === true &&
          l.buffer !== r.buffer &&
          l.byteOffset === 0 &&
          r.byteOffset === 0 &&
          l.byteLength === l.buffer.byteLength &&
          r.byteLength === r.buffer.byteLength &&
          this.recycleQueue.length < 8
        ) {
          this.recycleQueue.push([l, r]);
        }
        if (msg.ack || droppedNow > 0) {
          this.port.postMessage({ type: "ack", queued: this.queued, dropped: this.droppedFrames });
        }
      }
    };
  }

  process(_inputs, outputs) {
    if (this.stopped || !this.left || !this.right) return false;
    const out = outputs[0];
    if (!out || out.length === 0) return true;
    const outL = out[0];
    const outR = out.length > 1 ? out[1] : null;
    const n = outL.length;
    const take = Math.min(n, this.queued);
    if (take > 0) {
      const first = Math.min(take, RING_FRAMES - this.readPos);
      for (let i = 0; i < first; i++) {
        const lv = clampPcm(this.left[this.readPos + i]);
        const rv = clampPcm(this.right[this.readPos + i]);
        if (outR) { outL[i] = lv; outR[i] = rv; }
        else outL[i] = 0.5 * (lv + rv);
      }
      const second = take - first;
      if (second > 0) {
        for (let i = 0; i < second; i++) {
          const lv = clampPcm(this.left[i]);
          const rv = clampPcm(this.right[i]);
          if (outR) { outL[first + i] = lv; outR[first + i] = rv; }
          else outL[first + i] = 0.5 * (lv + rv);
        }
      }
      this.readPos = (this.readPos + take) & RING_MASK;
      this.queued -= take;
    }
    if (take < n) {
      outL.fill(0, take);
      if (outR) outR.fill(0, take);
    }
    if (this.queued < LOW_WATER_FRAMES && !this.needPending) {
      this.needPending = true;
      if (this.recycleQueue.length > 0) {
        const recycle = this.recycleQueue.splice(0);
        const xfer = [];
        for (let i = 0; i < recycle.length; i++) {
          xfer.push(recycle[i][0].buffer, recycle[i][1].buffer);
        }
        this.port.postMessage({ type: "need", queued: this.queued, recycle }, xfer);
      } else {
        this.port.postMessage({ type: "need", queued: this.queued });
      }
    }
    return true;
  }
}

registerProcessor("fletch-audio-processor", FletchAudioProcessor);
