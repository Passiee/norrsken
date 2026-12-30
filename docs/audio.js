/* Plays the blocks of samples that the YM2149 code in the game produces 50 times per second. */
class YM extends AudioWorkletProcessor {
  constructor() {
    super();
    this.size = 16384; this.buf = new Float32Array(this.size); this.r = this.w = 0; this.last = 0; this.playing = false;
    this.port.onmessage = e => {
      const max = sampleRate * .15;             /* never lag more than 0.15 s behind the picture */
      if (this.w - this.r > max) this.r = this.w - Math.floor(sampleRate * .05);
      for (const v of e.data) this.buf[this.w++ % this.size] = v;
    };
  }
  process(_, out) {
    const o = out[0][0], n = o.length;
    if (!this.playing && this.w - this.r > sampleRate * .045) this.playing = true;
    for (let i = 0; i < n; i++) {
      if (this.playing && this.r < this.w) this.last = this.buf[this.r++ % this.size];
      else { this.playing = false; this.last *= .995; }
      o[i] = this.last;
    }
    return true;
  }
}
registerProcessor('ym', YM);
