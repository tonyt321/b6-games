// Native functions the interpreted half of the game may call, in call-number
// order. Both vm.h and vm.c expand this list.
#define VM_CALLS(V) \
  V(__addsf3) V(__subsf3) V(__mulsf3) V(__divsf3) V(__eqsf2) V(__nesf2) V(__ltsf2) V(__lesf2) V(__gtsf2) V(__gesf2) \
  V(__floatsisf) V(__floatunsisf) V(__fixsfsi) V(__fixunssfsi) V(memset) V(memcpy) \
  V(floor_) V(sqrt_) V(minf) V(maxf) V(clampf) V(wrap) V(sin_) V(cos_) V(atan2_) V(exp_) V(log_) V(hyp) V(hash2) V(nz) \
  V(pset) V(hline) V(rectf) V(recto) V(ditherh) V(dot50) V(line) V(ellf) V(circf) V(ello) V(trif) \
  V(text) V(tw) V(texts) V(textc) V(textr) V(canvas) V(vfill) V(blit_rot) V(sky) V(hills)
