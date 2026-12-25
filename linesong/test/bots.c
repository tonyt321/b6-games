int lst_blind;
/* Play-test robots. They use only the wheel, the button and what the screen shows (with a human delay).
 * skill 0: winds all the time, eases only when the LINE bar is nearly full (never reads the rod)
 * skill 1: follows the coach words, which come once the move has begun
 * skill 2: reads the warning in the rod, 92% right, and knows how hard each lip can be pulled */
#include <math.h>
static u32 bs_ = 7; static double br(void) { bs_ ^= bs_ << 13; bs_ ^= bs_ >> 17; bs_ ^= bs_ << 5; return (bs_ >> 8) / 16777216.0; }
typedef struct { int skill; double r, acc, react; int know, lastmv, lastph; LsPeek h[32]; int hi; double pulse; int style_t; int pressed; double tw; int need; } Bot;
static void bot_init(Bot *b, int s) { memset(b, 0, sizeof *b); b->skill = s; b->react = 0.28; }
static LsPeek P_;
static u32 frame(Bot *b, double r, int press) { double lim = 14.0 / 60 * 1.6; double d = r - b->r; if (d > lim) d = lim; if (d < -lim) d = -lim; b->r += d; b->acc += b->r * 48 / 60; int t = (int)b->acc; b->acc -= t; if (t) ls_wheel(t); u32 k = press && !b->pressed ? LS_CENTER : 0; b->pressed = k != 0; ls_tick_ms(k, 17); while (ls_next_sound()); return k; }
static double fight_r(Bot *b, const LsPeek *o, const LsPeek *cur) {
  (void)cur; double T = o->T, S = o->S, lip = o->lip;
  double goal = b->skill == 0 ? S * 0.92 : S * 0.80; if (b->skill == 2 && lip * 0.92 < goal) goal = lip * 0.92; if (b->skill == 1 && o->sch > 0) goal = T * 0.75 < goal ? T * 0.75 : goal; if (b->skill == 0 && o->sch > 0 && br() < 0.02) b->tw = 0.5;
  if (goal < 1) goal = 1;
  double top = b->skill == 0 ? 1.7 : b->skill == 1 ? 1.7 : 2.0, r = T < goal * 0.6 ? top : T > goal * 1.08 ? 0 : top * (goal * 1.08 - T) / (goal * 0.48);
  if (b->tw > 0) { b->tw -= 0.017; r = 0; }
  if (b->skill == 0) { if (o->loose > 0) r = top; return r; }
  int see = o->ph == 2 && (b->skill == 2 || o->pt > 330); if (b->skill == 2 && o->ph == 1 && o->pt > 160) see = 1;
  if (o->ph != b->lastph || o->mv != b->lastmv) { if (o->ph == 1) b->know = br() < (b->skill == 2 ? 0.92 : 0.85); b->lastph = o->ph; b->lastmv = o->mv; }
  if (!see || !b->know) return r;
  if (o->mv != MV_RUN && o->mv != MV_JUMP && o->mv != MV_CHARGE && T > S * 0.93) return b->skill == 2 && T > S ? -0.3 : 0;
  switch (o->mv) { case MV_RUN: return T > S * 0.85 || T > lip * 0.95 ? -0.5 : 0; case MV_JUMP: return -0.8; case MV_DIVE: return T > S * 0.8 ? 0.5 : 1.4; case MV_SHAKE: return T > lip * 0.9 ? 0 : 0.4; case MV_CHARGE: return 2.1; case MV_ROLL: return 0;
    case MV_SULK: b->pulse += 0.017; if (T > S) return 0; return fmod(b->pulse, 0.8) < 0.4 ? (S < o->lip * 0.8 ? 0.75 : 1.1) : 0; case MV_CIRCLE: return isin(o->an + 64) > 0 ? 0.1 : (T < goal ? 1.5 : 0.7); }
  return r;
}
/* one frame of play in any state; returns 1 when a card shows */
static int bot_step(Bot *b, int lag) {
  lst_peek(&P_); b->h[b->hi & 31] = P_; LsPeek *o = &b->h[(b->hi - lag) & 31]; b->hi++; if (b->hi < lag + 1) o = &P_;
  int press = 0; double r = 0; static int wait; b->style_t++;
  if (P_.scene == SC_CARD) { frame(b, 0, b->style_t % 20 == 0); return 1; }
  if (P_.scene == SC_CALL) { int right = br() < (b->skill == 2 ? 0.8 : b->skill == 1 ? 0.45 : 0.33); int want = 3; for (int i = 0; i < 3; i++) if ((copt[i] == P_.sp) == right) { want = i; break; } if (P_.sel != want) sel = (i16)want; frame(b, 0, b->style_t % 40 == 0); return 1; }
  if (P_.scene != SC_PLAY) { scene = SC_PLAY; }
  switch (P_.ps) {
    case PS_READY: wait++; if (P_.style == ST_FLOAT) r = P_.dep < b->need ? 0.8 : P_.dep > b->need + 6 ? -0.8 : 0; if (P_.style == ST_TROLL && P_.sign != b->need % 3) r = 0.6; press = wait > 45 && fabs(r) < 0.01; if (press) wait = 0; break;
    case PS_CAST: press = P_.power > 800; break;
    case PS_WAIT: { int go = o->stage == 2 && P_.stage == 2; double miss = b->skill == 0 ? 0.004 : 0.0005;
      switch (P_.style) {
        case ST_FLOAT: press = go || (P_.stage == 1 && br() < miss); break;
        case ST_FLY: if (P_.lphase < 100) { int back = P_.lphase & 1; int off = abs(P_.len - P_.tD); if (off < (b->skill ? 110 : 200) && P_.len > 260) press = 1; else if (P_.len > P_.tD) r = 0; else r = back ? -1.2 : 1.2; } else { r = P_.slack > 12 ? -0.7 : 0; if (go) press = o->t > o->bt * 260 + (b->skill ? 60 : -60); } break;
        case ST_BOTTOM: if (P_.dep >= 100) { r = o->slack > 30 ? 0.5 : 0; if (go) r = 1.3; } break;
        case ST_LURE: { int c = P_.stage == 1 && b->skill ? P_.cad : lst_data()->lure[12 + SV.bait[ST_LURE]].cad; if (P_.stage == 0) c = lst_data()->lure[12 + SV.bait[ST_LURE]].cad; r = c == 0 ? 0.55 : c == 1 ? 1.5 : c == 3 ? 0.14 : fmod(b->style_t * 0.017, 0.9) < 0.4 ? 1.4 : 0; press = go; break; }
        case ST_ICE: { int d = P_.stage ? P_.tD - P_.dep : (b->need - P_.dep); if (abs(d) > 7) r = d > 0 ? -0.8 : 0.8; else if (P_.stage == 1 && P_.q < 700) r = b->style_t / 16 & 1 ? 0.6 : -0.6; press = go; break; }
        default: { static const int KN[4] = { 24, 36, 48, 62 }; int want = KN[b->skill ? b->need / 8 % 4 : 1]; r = P_.speed < want - 3 ? 0.5 : P_.speed > want + 3 ? -0.5 : 0; if (P_.stage == 1) r = b->skill ? (o->stage == 1 ? -1.0 : 0) : 0; press = go; } }
      break; }
    case PS_FIGHT: r = fight_r(b, o, &P_); break;
    case PS_NET: press = P_.lphase && o->lphase && o->ps == PS_NET && P_.still >= 0 && br() < 0.3; if (P_.t) ; if (b->skill == 0 && br() < 0.003) press = 1; break;
    case PS_LOST: press = b->style_t % 60 == 0; break; default: break;
  }
  frame(b, r, press); return 0;
}
static int one_fight(int skill, int loc, int sp, int pct, double *secs, int *why, double *reads) {
  Bot b; bot_init(&b, skill); lst_fight(loc, sp, pct, 0); u32 c0 = SV.caught; int n = 0; *why = 0;
  while (n++ < 60 * 400) { bot_step(&b, 17); if (scene == SC_CARD || scene == SC_CALL) { *secs = n / 60.0; *reads = P_.moves ? (double)P_.reads / P_.moves : 0; return 1; } if (ps == PS_LOST) { *why = lostk; *secs = n / 60.0; return 0; } }
  (void)c0; *why = 9; *secs = 400; return 0;
}
static int brand(int n) { return (int)(br() * n); }
/* plays the whole game from nothing: picks waters, buys tackle, chases what is missing */
static int best_owned(int k, int c, int want) { int best = -1, bv = 1 << 30; for (int i = 0; i < CNT[k]; i++) { if (!owned(k, i)) continue; if (k == TK_ROD && GD.rod[i].cls != c) continue; int v = k == TK_ROD ? GD.rod[i].power : k == TK_LINE ? GD.line[i].lb * 16 : GD.reel[i].torque * 100 + GD.reel[i].cap / 10; int d = k == TK_REEL ? -v : absi(v - want); if (k == TK_LINE && v < want * 2 / 3) d += 4000; if (d < bv) bv = d, best = i; } return best < 0 ? 0 : best; }
static void gear_up(int w, int tg) { int c = GD.water[w].cls, pk = 0; for (int i = 0; i < 5; i++) pk = maxi(pk, FI(w * 6 + i)->pull); if (tg >= 0) pk = FI(tg)->pull; SV.load[c][0] = (u8)best_owned(TK_ROD, c, pk * 5 / 4); SV.load[c][1] = (u8)best_owned(TK_REEL, c, 0); SV.load[c][2] = (u8)best_owned(TK_LINE, c, pk * 17 / 10); }
static int top_water(void) { int t = 0; for (int i = 0; i < NWATER; i++) if (!locked(i)) t = i; return t; }
static int shop(void) { /* buys the thing that opens or helps the newest water; returns 1 when something was bought */
  int any = 0; for (int w = 1; w < NWATER; w++) { int l = locked(w); if (!l || kinds() < GD.water[w].kinds) continue; int k = l == 2 ? TK_BOAT : TK_ROD, i = GD.water[w].boat; if (l == 3) for (i = 0; GD.rod[i].cls != GD.water[w].cls; i++); if (price(k, i) <= SV.coin) { buy(k, i); any = 1; } else return any; }
  int t = top_water(), pk = 0, next = 0; for (int i = 0; i < 5; i++) pk = maxi(pk, FI(t * 6 + i)->pull); for (int w = t + 1; w < NWATER && !next; w++) if (locked(w) == 2) next = (int)price(TK_BOAT, GD.water[w].boat);
  for (int k = 0; k < 6; k++) for (int i = 0; i < CNT[k]; i++) { u32 p = price(k, i); if (owned(k, i) || !p || p > SV.coin) continue; int ok = 0;
    if (k == TK_LINE) ok = GD.line[i].lb * 16 <= pk * 3; if (k == TK_REEL) ok = 1; if (k == TK_ROD) ok = GD.rod[i].cls == GD.water[t].cls || has_rod(GD.rod[i].cls); if (k == TK_LURE) ok = i / 4 == GD.water[t].style; if (k == TK_GAD) ok = 1;
    if (ok && (p < SV.coin / 2 || t == NWATER - 1 || (!next && p <= SV.coin))) { buy(k, i); any = 1; } }
  return any; }
static int play_all(int skill, int seed, int hours) {
  ls_init((u32)seed); bs_ = (u32)seed * 7919 + 1; SV.opt |= O_CALL; Bot b; bot_init(&b, skill); b.need = 40; int w = 0, lastk = 0, lasttop = 0, shin = 0; double menu = 0; long f = 0; int misses = 0; u32 sp0 = 0;
  lst_goto(0); long maxf = hours * 216000L; int here = 0; int cards = 0, lastps = 0;
  while (f < maxf) { int c = bot_step(&b, 17); f++; here++;
    if (c && scene == SC_PLAY) { cards++; }
    if (kinds() != lastk) { lastk = kinds(); if (lastk % 6 == 0 || lastk > 66) printf("  %3.0f min: %d kinds, $%u, caught %u lost %u\n", f / 3600.0 + menu / 60, lastk, SV.coin, SV.caught, SV.lost); if (lastk == NFISH) break; }
    if (scene == SC_PLAY && ps == PS_READY && lastps != PS_READY) { /* between casts */
      if (shop()) menu += 15; int t = top_water(); if (t != lasttop) { gear_up(t, -1); printf("  %3.0f min: %s opens (%d kinds, caught %u, lost %u, earned $%u)\n", f / 3600.0 + menu / 60, GD.water[t].name, kinds(), SV.caught, SV.lost, SV.earned); lasttop = t; here = 99999; }
      if (here > 60 * 60 * 5) { here = 0; /* every five minutes: where is something missing that fits the hour? */
        int bw = t, bv = -1; for (int i = 0; i <= t; i++) { int c = GD.water[i].cls, pk = 0; if (locked(i)) continue; for (int q = 0; q < 5; q++) pk = maxi(pk, FI(i * 6 + q)->pull); { int bl = 0; for (int q = 0; q < NLINE; q++) if (owned(TK_LINE, q)) bl = maxi(bl, GD.line[q].lb * 16); if (bl < pk * 11 / 10 && i > 0) continue; } int miss = 0; for (int k = 0; k < 6; k++) miss += !SV.f[i * 6 + k].n; int v = miss * 10 + brand(25) + (i == t ? 12 : 0) + i; if (v > bv) bv = v, bw = i; } w = bw;
        menu += 12;
        /* aim for one missing kind: bait, depth, hour */
        int tg = -1; for (int k = 0; k < 6; k++) if (!SV.f[w * 6 + k].n && (tg < 0 || (brand(2) && k < 5))) tg = w * 6 + k; gear_up(w, tg); lst_goto(w); if (tg >= 0) { const Fish *q = FI(tg); int st = GD.water[w].style; for (int i = 0; i < 4; i++) if ((q->lure >> i & 1) && owned(TK_LURE, st * 4 + i)) { SV.bait[st] = (u8)i; if (brand(2)) break; } b.need = st == ST_TROLL ? (q->dlo & 1 ? 0 : q->dlo & 2 ? 1 : 2) + 3 * 0 + q->cad * 8 : (q->dlo + q->dhi) / 2; for (int g = 0; g < (tg % 6 == 5 || FI(tg)->rar == 2 ? 480 : 24) && !((q->time & tod()) && (g >= 24 && tg % 6 < 5 ? 1 : tg % 6 < 5 || ((q->wx >> SV.wx & 1) && absi(water_temp(b.need) - q->temp) <= q->tw)) && (FI(tg)->rar < 2 || (q->wx >> SV.wx & 1))); g++) { clock_on(60); if (g % 6 == 5) menu += 3; } if (st == ST_TROLL) b.need = q->cad * 8 + (b.need % 8) % 3, b.need += (3 - (b.need % 3) + (q->dlo & 1 ? 0 : q->dlo & 2 ? 1 : 2)) % 3; set_palette(); lst_goto(w); } } }
    lastps = ps; }
  for (int i = 0; i < NFISH; i++) shin += SV.f[i].fl & 3 ? 1 : 0; int gear = 0, all = 0; for (int k = 0; k < NTK; k++) for (int i = 0; i < CNT[k]; i++) gear += owned(k, i), all++;
  printf("skill %d: %.1f h, %d/72 kinds, %d shiny kinds, tackle %d/%d, $%u left, earned $%u, caught %u, lost %u, reads %d%%\n", skill, f / 216000.0 + menu / 3600, kinds(), shin, gear, all, SV.coin, SV.earned, SV.caught, SV.lost, (int)(SV.reads * 100 / maxi(1, (int)SV.moves)));
  printf("  missing:"); for (int i = 0; i < NFISH; i++) if (!SV.f[i].n) printf(" %s,", FI(i)->name); printf("\n"); return 0; }
static int bots(int n, char **a) {
  const char *m = n > 1 ? a[1] : "fight"; lst_blind = 1; ls_init(3); SV.clock = 600; SV.wx = 0;
  if (!strcmp(m, "play")) return play_all(atoi(a[2]), n > 3 ? atoi(a[3]) : 3, n > 4 ? atoi(a[4]) : 8);
  if (!strcmp(m, "bites")) { for (int w = 0; w < NWATER; w++) for (int k = 0; k < 3; k++) { Bot b; bot_init(&b, k); fresh(); SV.clock = 420; SV.own[0] = 0xffff; b.need = 40; lst_goto(w); lst_gear(w, GD.water[w].cls * 4 + 3, 7, 10); int hooks = 0, spit = 0, last = PS_READY, t = 0; for (int i = 0; i < 60 * 600; i++) { bot_step(&b, 17); if (ps == PS_FIGHT) { hooks++; t += F.H; ready(); } if (i % 1200 == 0) b.need = brand(100); } printf("%s skill%d: %.1f s per hook, set %d%%\n", GD.water[w].name, k, 600.0 / maxi(1, hooks), t * 100 / 25600 / maxi(1, hooks)); } return 0; }
  if (!strcmp(m, "wait")) { int w = atoi(a[2]); Bot b; bot_init(&b, 2); b.need = 40; SV.own[0] = 0xffff; lst_goto(w); for (int i = 0; i < 60 * atoi(a[3]); i++) { bot_step(&b, 17); if (i % 15 == 0) printf("%5.1f scene%d ps%d stage%d dep%d D%d r%.2f(%.2f) mean%d var%d cad%d want%d en%d q%d tD%d still%d t%d spawn%d\n", i / 60.0, scene, ps, F.stage, L.dep, P_.D, Rs / 256.0, b.r, L.mean / 16, L.var / 16, L.speed, FI(F.sp)->cad, L.energy, F.q, L.tD, L.still, L.t, L.spawn); } return 0; }
  if (!strcmp(m, "legends")) { /* the best fitting tackle for each legend, in the right weather */
    SV.own[0] = 0xffff; SV.own[1] = 255; SV.own[2] = 0xfff; SV.own[3] = 0xffffff; for (int i = 5; i < NFISH; i += 6) { const Fish *f = FI(i); int w = i / 6; gear_up(w, i); int c = GD.water[w].cls, wx = 0; while (!(f->wx >> wx & 1)) wx++; int h = f->time & 8 ? 22 : f->time & 4 ? 18 : f->time & 1 ? 6 : 12; int bait = 3; while (!(f->lure >> bait & 1)) bait--; printf("%-16s %s, %s, %s:", f->name, rod()->name, reel()->name, lin()->name); SV.loc = w;
      for (int s = 0; s < 3; s++) { int win = 0; double t = 0; for (int k = 0; k < 40; k++) { double sec, rd; int y; SV.wx = 0; SV.loc = w; if (one_fight(s, w, i, 20 + k, &sec, &y, &rd)) win++, t += sec; } printf("  %3d%% %3.0fs", win * 100 / 40, win ? t / win : 0); }
      /* how often it comes */ SV.bait[GD.water[w].style] = bait; SV.loc = w; int best = 0; for (int day = 0; day < 12; day++) { SV.clock = day * 1440 + h * 60; SV.wx = wx; int d = (f->dlo + f->dhi) / 2; L.sign = f->dlo & 1 ? 0 : f->dlo & 2 ? 1 : 2; int tot = 0; for (int q = 0; q < 6; q++) tot += weight(w * 6 + q, d); int pc = weight(i, d) * 100 / tot; best = maxi(best, pc); printf(day ? ",%d" : "   share by day %%: %d", pc); } printf("\n"); SV.clock = 600; SV.wx = 0; } return 0; }
  if (!strcmp(m, "csv")) { /* what the eye can see, frame by frame */
    lst_blind = 0; for (int w = 0; w < NWATER; w++) { static const u8 G[4] = { 3, 6, 11, 15 }; lst_gear(w, G[GD.water[w].cls], 7, w < 3 ? 3 : w < 8 ? 7 : 11); for (int i = 0; i < 6; i++) for (int k = 0; k < 8; k++) { Bot b; bot_init(&b, 2); SV.wx = 0; lst_fight(w, w * 6 + i, 30 + k * 6, 0); for (int f = 0; f < 60 * 25 && ps == PS_FIGHT; f++) { int mv = F.mv, ph = F.ph; bot_step(&b, 17); if (f % 2 == 0) printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", w * 6 + i, k, f, mv, ph, C.tx, C.ty, C.ex, C.ey, C.sag, C.hum + C.tw * 8, C.boil); } } } return 0; }
  if (!strcmp(m, "waits")) { /* pictures of each way of getting a bite */
    lst_blind = 0; strcpy(dir, a[2]); SV.own[0] = 0xffff; SV.own[4] = 1; int LO[7] = { 0, 1, 5, 3, 4, 10, 8 }; for (int q = 0; q < 7; q++) { int w = LO[q]; Bot b; bot_init(&b, 2); b.need = 40; SV.wx = 0; SV.clock = 600; lst_goto(w); int got = 0; for (int i = 0; i < 60 * 90 && got < 7; i++) { bot_step(&b, 17); char nm[40]; int k = ps == PS_CAST ? 1 : ps == PS_WAIT ? (F.stage == 2 ? 4 : F.stage == 1 ? 3 : 2) : 0; if (ps == PS_WAIT && WT->style == ST_FLY && L.phase < 100) k = 1; if (k > got && (k < 3 || L.t - F.x > 90) && (k != 1 || b.style_t % 23 == 0)) { got = k; sprintf(nm, "50w%d_%d", q, k); shot(nm); } if (k == 4 || ps == PS_FIGHT) break; } } return 0; }
  if (!strcmp(m, "trace")) { int sp = atoi(a[2]), w = sp / 6; lst_gear(w, atoi(a[3]), atoi(a[4]), atoi(a[5])); Bot b; bot_init(&b, 2); SV.loc = w; lst_fight(w, sp, 60, 0); for (int i = 0; i < 60 * 60 && ps == PS_FIGHT; i++) { bot_step(&b, 17); if (i % 12 == 0) printf("%5.1f mv%d ph%d pt%d r%.1f T%d S%d lip%d H%d st%d D%d loose%d sl%d\n", i / 60.0, F.mv, F.ph, F.pt, Rs / 256.0, F.T, P_.S, F.lip, F.H * 100 / 25600, F.st * 100 / 65536, P_.D, F.loose, F.sl); } printf("end ps%d lost%d\n", ps, lostk); return 0; }
  if (!strcmp(m, "fight")) { /* rows: fish; gear that suits the water */
    static const u8 G[NWATER][3] = { {0,0,0},{4,0,1},{2,2,3},{2,2,3},{9,2,3},{12,2,4},{2,3,6},{6,3,6},{13,3,8},{11,4,8},{14,5,10},{14,7,10} };
    int only = n > 2 ? atoi(a[2]) : -1, per = n > 3 ? atoi(a[3]) : 30; double tot[3] = { 0 }, cnt = 0;
    printf("%-17s S/P lip |  bars only          |  coach              |  reads the rod\n", "");
    for (int w = 0; w < NWATER; w++) { if (only >= 0 && w != only) continue; SV.loc = (u8)w; lst_gear(w, G[w][0], G[w][1], G[w][2]);
      for (int i = 0; i < 6; i++) { int sp = w * 6 + i; const Fish *f = FI(sp); printf("%-17s %.1f %3d |", f->name, GD.line[G[w][2]].lb * 16.0 / f->pull, f->lip);
        for (int s = 0; s < 3; s++) { int win = 0, why[10] = { 0 }; double t = 0, rd = 0; for (int k = 0; k < per; k++) { double sec, r = 0; int y; SV.wx = 0; msgt = 0; int ok = one_fight(s, w, sp, 20 + k * 60 / per, &sec, &y, &r); win += ok; if (ok) t += sec, rd += r; else why[y]++; }
          printf(" %3d%% %5.1fs r%2.0f %d/%d/%d/%d |", win * 100 / per, win ? t / win : 0, win ? rd * 100 / win : 0, why[1], why[2], why[3], why[4] + why[9]); tot[s] += win * 100.0 / per; }
        cnt++; printf("\n"); } }
    printf("average: %.0f%% %.0f%% %.0f%%  (columns: landed, seconds, reads %%, lost by snap/tear/slack/other)\n", tot[0] / cnt, tot[1] / cnt, tot[2] / cnt); return 0; }
  return 1;
}
