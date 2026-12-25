/* desktop test access, included at the end of ls.c with -DLS_TEST */
typedef struct { int scene, ps, style, stage, t, sp, mv, ph, pt, pd, T, S, lip, H, st, D, X, slack, dep, tD, len, lphase, still, lacc, energy, q, bt, power, sign, speed, an, pm, sch, lostk, reads, moves, cad, ideal, loose, pct, it, sel; int tx, ty, ex, ey, sag, hum, tw, boil; u32 coin, clock, caught, lost, secs; } LsPeek;
void lst_peek(LsPeek *p) {
  const Fish *f = FI(F.sp); memset(p, 0, sizeof *p); p->scene = scene; p->ps = ps; p->style = WT->style; p->stage = F.stage; p->t = L.t - F.x; p->sp = F.sp; p->mv = F.mv; p->ph = F.ph; p->pt = F.pt; p->pd = F.pd; p->T = F.T; p->S = F.S * (100 - F.fr) / 100; p->lip = F.lip; p->H = F.H; p->st = F.st;
  p->D = vd(); p->X = F.X_; p->slack = L.slack; p->dep = L.dep; p->tD = L.tD; p->len = L.len; p->lphase = L.phase; p->still = L.still; p->lacc = L.acc; p->energy = L.energy; p->q = F.q; p->bt = f->bt; p->power = L.power; p->sign = L.sign; p->speed = L.speed; p->an = F.an; p->pm = F.pm; p->sch = F.sch; p->lostk = lostk; p->reads = F.reads; p->moves = F.moves; p->cad = f->cad; p->loose = F.loose; p->pct = F.pct; p->it = F.it; p->sel = sel;
  p->tx = C.tx; p->ty = C.ty; p->ex = C.ex; p->ey = C.ey; p->sag = C.sag; p->hum = C.hum; p->tw = C.tw; p->boil = C.boil; p->coin = SV.coin; p->clock = SV.clock; p->caught = SV.caught; p->lost = SV.lost; p->secs = SV.secs;
}
void lst_fight(int loc, int sp, int pct, int D) { /* put one fish on the line */
  SV.loc = (u8)loc; arrive(); scene = SC_PLAY; ready(); F.sp = sp; F.pct = pct; F.it = 0; setd(D ? D : WT->far * 95); L.X = 0; hook(100);
}
void lst_goto(int loc) { SV.loc = (u8)loc; arrive(); scene = SC_PLAY; L.dep = 0; L.X = 0; ready(); }
void lst_gear(int loc, int r, int re, int li) { int c = GD.water[loc].cls; SV.load[c][0] = (u8)r; SV.load[c][1] = (u8)re; SV.load[c][2] = (u8)li; }
void lst_scene(int s, int se) { shown = -1; scene = (u8)s; sel = (i16)se; }
void lst_force(int mv, int ph, int pt) { F.mv = mv; F.ph = ph; F.pt = pt; F.pd = 2000; }
void lst_sky(int wx, int min) { SV.wx = (u8)wx; SV.clock = (u32)min; set_palette(); }
void lst_dep(int d) { L.dep = d; } void lst_sign(int s) { L.sign = s; }
void lst_shiny(int i) { F.it = i; }
Save *lst_save(void) { return &SV; }
const Data *lst_data(void) { return &GD_; }
int lst_locked(int w) { return locked(w); }
int lst_owned(int k, int i) { return owned(k, i); } u32 lst_price(int k, int i) { return price(k, i); } void lst_buy(int k, int i) { buy(k, i); }
int lst_kinds(void) { return kinds(); } int lst_weight(int sp, int d) { return weight(sp, d); } int lst_temp(int d) { return water_temp(d); }
void lst_rest(int m) { while (m > 0) { clock_on(m > 60 ? 60 : m); m -= 60; } set_palette(); }
void lst_bait(int s, int b) { SV.bait[s] = (u8)b; }
void lst_tone_off(void) {}
