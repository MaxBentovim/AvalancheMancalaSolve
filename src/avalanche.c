/*
 * avalanche.c - exact solver for Avalanche mancala (Kalah with relay sowing and no captures).
 *
 * Rules (defaults):
 *   2 rows of P pits, K seeds per pit, one store per player. A move lifts all seeds from one of
 *   the mover's pits and sows them one per pit counterclockwise, into the mover's own store but
 *   never the opponent's. A sowing of 2P+1 or more seeds drops a seed in the pit it started from.
 *   Last seed in own store: the mover picks again. Last seed in an occupied pit (either side):
 *   lift that pit and keep sowing (relay). Last seed in an empty pit: the turn ends.
 *   No captures. The game ends when a turn ends with either side empty, or when the player due
 *   to move has an empty side; each player then banks the seeds on their own side.
 *
 * Method: endgame tables for every position with at most T seeds on the board (built by forward
 * search, one byte per position, indexed by the combinatorial number system), plus MTD(f)
 * alpha-beta search with a transposition table above them. Values are the net number of seeds
 * the player to move will still gain with perfect play (stores so far are not counted).
 *
 * Usage: avalanche -p P -k K[,K...] [options]
 *   -t T            endgame tables up to T seeds on the board (default 20)
 *   --relay own     relay only when the last seed lands on the mover's own side (default: both)
 *   --end turn      game ends when a turn ends with a side empty (default)
 *   --end mover     game ends only when the player due to move has an empty side
 *   --end immediate game ends the moment either side is empty (Kalah's usual rule)
 *   --skip-origin   a long sowing skips the pit it started from
 *   --tt N          2^N transposition-table entries (default 25)
 *   --hash N        2^N entries in each hash set for --opening and --pie (default 24)
 *   --opening       opening-turn statistics (distinct outcomes, largest bank, invariant checks)
 *   --pie           solve every way the opening turn can end; value under the pie rule
 *   --pv            print one principal variation
 *   --pos "b..."    solve a given position: 2P pit counts, mover's pits first (pit 1 = farthest from
 *                   the mover's store), then the opponent's
 *   --no-solve      with --opening: opening-turn statistics only, without solving the game. The best
 *                   margin among the endings with the largest bank is then a lower bound on the game value
 *   --diff          search reachable positions for disagreement between --end turn and --end immediate
 *                   (needs -t at least the total number of seeds)
 * Output: one RESULT line per seed count, then the value of each first move.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <time.h>

#define MAXNP 12
static int P, NP, K, N, MAXLV;
static int SKIP_ORIGIN = 0, RELAY_OPP = 1, END_RULE = 0; // END_RULE 0 = turn, 1 = mover, 2 = immediate
static uint64_t Cb[100][100];
static int8_t *db;
static uint64_t dbsize;
#define UNK (-128)
#define INPROG (-127)
static uint64_t cycles_found = 0, relay_loops = 0, max_relays_seen = 0;

static void binom(void) {
    for (int n = 0; n < 100; n++) { Cb[n][0] = 1; for (int k = 1; k <= n; k++) Cb[n][k] = Cb[n-1][k-1] + (k < n ? Cb[n-1][k] : 0); }
}
static inline int total(const uint8_t *b) { int s = 0; for (int i = 0; i < NP; i++) s += b[i]; return s; }
static inline uint64_t rank(const uint8_t *b, int n) {
    uint64_t r = Cb[n + NP - 1][NP];  // offset: all states with < n seeds
    int s = 0;
    for (int j = 0; j < NP - 1; j++) { s += b[j]; r += Cb[s + j][j + 1]; }
    return r;
}

// result of one choice
typedef struct { int gain; int same; int looped; uint8_t nb[MAXNP]; } Res;

static inline void apply(const uint8_t *st, int pit, Res *R) {
    int L = NP + 1;
    uint8_t b[MAXNP]; memcpy(b, st, NP);
    int gain = 0, pos = pit, seeds = b[pit], origin = pit; b[pit] = 0;
    uint64_t relays = 0;
    for (;;) {
        while (seeds) {
            pos++; if (pos == L) pos = 0;
            if (SKIP_ORIGIN && pos == origin) continue;
            if (pos == P) gain++; else b[pos < P ? pos : pos - 1]++;
            seeds--;
        }
        if (pos == P) { R->gain = gain; R->same = 1; R->looped = 0; memcpy(R->nb, b, NP); return; }
        int i = pos < P ? pos : pos - 1;
        if (b[i] > 1 && (pos < P || RELAY_OPP)) {
            if (++relays > 100000) { R->gain = gain; R->same = 0; R->looped = 1; memcpy(R->nb, b, NP); return; }
            seeds = b[i]; b[i] = 0; origin = pos; continue;
        }
        if (relays > max_relays_seen) max_relays_seen = relays;
        R->gain = gain; R->same = 0; R->looped = 0;
        memcpy(R->nb, b + P, P); memcpy(R->nb + P, b, P);  // flip to next mover
        return;
    }
}

static inline int terminal(const uint8_t *b, int *val) {
    int m = 0, t = 0;
    for (int i = 0; i < P; i++) m += b[i];
    if (END_RULE == 2) {
        for (int i = P; i < NP; i++) t += b[i];
        if (m && t) return 0;
        *val = m - t; return 1;
    }
    if (m) return 0;
    for (int i = P; i < NP; i++) t += b[i];
    *val = -t; return 1;   // mover can't move; opponent sweeps own side
}
// END_RULE 0 ("either side empty when a turn ends"): after play passes, if the player who just moved
// has an empty side, game ends and the new mover sweeps their side. END_RULE 1: only mover-can't-move.
static inline int pass_end(const uint8_t *nb, int *val) {
    if (END_RULE != 0) return 0;
    int m = 0, t = 0;
    for (int i = P; i < NP; i++) t += nb[i];
    if (t) return 0;
    for (int i = 0; i < P; i++) m += nb[i];
    *val = m; return 1;
}

// ---------- endgame table build ----------
static int solve_db(const uint8_t *b, int n) {
    uint64_t idx = rank(b, n);
    int8_t v = db[idx];
    if (v == INPROG) { cycles_found++; return 0; }  // infinite play: no further gain
    if (v != UNK) return v;
    int tv;
    if (terminal(b, &tv)) { db[idx] = (int8_t)tv; return tv; }
    db[idx] = INPROG;
    int best = -1000;
    for (int m = 0; m < P; m++) {
        if (!b[m]) continue;
        Res R; apply(b, m, &R);
        int val;
        int pv_;
        if (R.looped) { relay_loops++; val = R.gain; }
        else if (!R.same && pass_end(R.nb, &pv_)) val = R.gain - pv_;
        else {
            int sub = solve_db(R.nb, n - R.gain);
            val = R.same ? R.gain + sub : R.gain - sub;
        }
        if (val > best) best = val;
    }
    db[idx] = (int8_t)best;
    return best;
}

static uint8_t gb[MAXNP];
static void gen_level(int pos, int left, int n) {
    if (pos == NP - 1) { gb[pos] = left; solve_db(gb, n); return; }
    for (int x = 0; x <= left; x++) { gb[pos] = x; gen_level(pos + 1, left - x, n); }
}

// ---------- alpha-beta search above tables (transposition table with bounds) ----------
typedef struct { uint64_t k0, k1; int8_t lo, hi; uint8_t used; } TT;
static TT *tt; static uint64_t ttmask; static uint64_t nodes = 0;
static inline void pack(const uint8_t *b, uint64_t *k0, uint64_t *k1) {
    *k0 = 0; *k1 = 0;
    for (int i = 0; i < 6 && i < NP; i++) *k0 |= (uint64_t)b[i] << (8 * i);
    for (int i = 6; i < NP; i++) *k1 |= (uint64_t)b[i] << (8 * (i - 6));
}
static inline uint64_t hsh(uint64_t a, uint64_t c) { uint64_t h = a * 0x9E3779B97F4A7C15ULL ^ (c + 0x632BE59BD9B4E019ULL) * 0xC2B2AE3D27D4EB4FULL; h ^= h >> 29; return h; }

static int ab(const uint8_t *b, int alpha, int beta) {
    int n = total(b);
    if (n <= MAXLV) return db[rank(b, n)];
    int tv; if (terminal(b, &tv)) return tv;
    nodes++;
    uint64_t k0, k1; pack(b, &k0, &k1);
    uint64_t h = hsh(k0, k1) & ttmask;
    TT *e = NULL;
    for (int probe = 0; probe < 4; probe++) {
        TT *x = &tt[(h + probe) & ttmask];
        if (x->used && x->k0 == k0 && x->k1 == k1) { e = x; break; }
    }
    int lo = -100, hi = 100;
    if (e) {
        lo = e->lo; hi = e->hi;
        if (lo >= beta) return lo;
        if (hi <= alpha) return hi;
        if (lo == hi) return lo;
        if (lo > alpha) alpha = lo;
        if (hi < beta) beta = hi;
    }
    // generate & order children: extra turns first, then by gain
    Res Rs[MAXNP]; int ord[MAXNP], cnt = 0;
    for (int m = P - 1; m >= 0; m--) if (b[m]) { apply(b, m, &Rs[cnt]); ord[cnt] = cnt; cnt++; }
    for (int i = 1; i < cnt; i++) { int x = ord[i], j = i; int kx = Rs[x].gain * 2 + Rs[x].same * 100;
        while (j > 0 && Rs[ord[j-1]].gain * 2 + Rs[ord[j-1]].same * 100 < kx) { ord[j] = ord[j-1]; j--; } ord[j] = x; }
    int best = -1000, a0 = alpha;
    for (int i = 0; i < cnt; i++) {
        Res *R = &Rs[ord[i]]; int val;
        int pv_;
        if (R->looped) { relay_loops++; val = R->gain; }
        else if (!R->same && pass_end(R->nb, &pv_)) val = R->gain - pv_;
        else if (R->same) val = R->gain + ab(R->nb, alpha - R->gain, beta - R->gain);
        else val = R->gain - ab(R->nb, R->gain - beta, R->gain - alpha);
        if (val > best) best = val;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    // store bounds. The slot found on entry may have been reused while the moves above were
    // searched: when all four slots of a descendant's probe run are taken, the descendant
    // overwrites one, and that can be this position's slot. Writing through the old pointer
    // would then file these bounds under the descendant's key, so look the key up again.
    // (No descendant can store under this key itself: by Lemma 1 no position recurs.)
    int nlo = lo, nhi = hi;
    if (best <= a0) nhi = best; else if (best >= beta) nlo = best; else { nlo = nhi = best; }
    e = NULL;
    for (int probe = 0; probe < 4; probe++) {
        TT *x = &tt[(h + probe) & ttmask];
        if (x->used && x->k0 == k0 && x->k1 == k1) { e = x; break; }
    }
    if (!e) {
        for (int probe = 0; probe < 4; probe++) { TT *x = &tt[(h + probe) & ttmask]; if (!x->used) { e = x; break; } }
        if (!e) e = &tt[h];   // all four slots taken: overwrite the first
        e->used = 1; e->k0 = k0; e->k1 = k1;
    }
    e->lo = (int8_t)(nlo < -100 ? -100 : nlo); e->hi = (int8_t)(nhi > 100 ? 100 : nhi);
    return best;
}

static int mtdf(const uint8_t *b, int guess) {
    int g = guess, lo = -N - 1, hi = N + 1;
    while (lo < hi) { int beta = (g == lo) ? g + 1 : g; g = ab(b, beta - 1, beta); if (g < beta) hi = g; else lo = g; }
    return g;
}


// ---------- pie rule ----------
// After A's whole opening turn, B may swap seats. A's margin without swap = M; B ends with max(M, -M).
// So A's pie value = -min over openings |M|. Enumerate every distinct way A's opening turn can end.
typedef struct { uint64_t k0, k1; uint8_t used; } HK;
static HK *hs1, *hs2; static uint64_t hmask;
static uint64_t hfill = 0; static int hfull = 0;
static int hins(HK *h, const uint8_t *b) {
    uint64_t k0, k1; pack(b, &k0, &k1); uint64_t i = hsh(k0, k1) & hmask;
    if (hfill > (hmask / 4) * 3) { if (!hfull) fprintf(stderr, "hash set full: raise --hash\n"); hfull = 1; return 0; }
    for (;;) {
        if (!h[i].used) { h[i].used = 1; h[i].k0 = k0; h[i].k1 = k1; hfill++; return 1; }
        if (h[i].k0 == k0 && h[i].k1 == k1) return 0;
        i = (i + 1) & hmask;
    }
}
static uint8_t (*outs)[MAXNP]; static int *outfix; static uint8_t *outmid, *outend; static uint64_t nouts = 0, capouts = 1 << 22, nmid = 0;
static uint8_t cur_mid = 0, cur_end = 0; static int BASE;
static void add_out(const uint8_t *nb, int fixedM) {
    if (nouts == capouts) { capouts *= 2; outs = realloc(outs, capouts * MAXNP); outfix = realloc(outfix, capouts * sizeof(int));
                            outmid = realloc(outmid, capouts); outend = realloc(outend, capouts); }
    memcpy(outs[nouts], nb, NP); outfix[nouts] = fixedM; outmid[nouts] = cur_mid; outend[nouts] = cur_end; nouts++;
}
#define NOFIX 1000
// A turn can end in two ways: a pass, after which apply() turns the board round to the next mover's
// view, or a store landing that leaves the mover's side empty, after which the board keeps the mover's
// view. The same physical board can be reached both ways; its key in the set of endings therefore puts
// the next mover's side first in both cases, so that it is counted once. (Under the mover end rule a
// pass with the first player's side empty leaves the game alive while the store landing ends it, so
// there the two stay apart: bit 7 of the first byte, unused by boards of fewer than 128 seeds, marks
// the store landing.) Found by the review of version 1.1; the board itself keeps its own orientation.
static int new_ending(const uint8_t *b, int same) {
    if (!same) return hins(hs2, b);
    uint8_t key[MAXNP];
    memcpy(key, b + P, P); memcpy(key + P, b, P);
    if (END_RULE == 1) key[0] |= 128;
    return hins(hs2, key);
}
// does the game end at this ending of the opening turn? (after a pass the board is seen by the next mover)
static int ending_finishes(const uint8_t *nb, int same) {
    int x;
    if (same) return terminal(nb, &x);
    return pass_end(nb, &x) || terminal(nb, &x);
}
static void open_dfs(const uint8_t *s) {
    int tv;
    if (terminal(s, &tv)) {          // a store landing left A unable to move: the game is over, no decision here
        if (new_ending(s, 1)) { cur_mid = 1; cur_end = 1; add_out(s, BASE - total(s) + tv); cur_mid = 0; cur_end = 0; }
        return;
    }
    if (!hins(hs1, s)) return;
    nmid++;
    for (int m = 0; m < P; m++) if (s[m]) {
        Res R; apply(s, m, &R);
        if (R.same) { open_dfs(R.nb); continue; }
        if (!new_ending(R.nb, 0)) continue;
        int pe, g2 = BASE - total(R.nb);
        cur_end = (uint8_t)ending_finishes(R.nb, 0);
        if (pass_end(R.nb, &pe)) add_out(R.nb, g2 - pe); else add_out(R.nb, NOFIX);
        cur_end = 0;
    }
}
static int find_path_mid = 0;
static int find_path(const uint8_t *s, const uint8_t *target, int depth, int *seq) {
    for (int m = 0; m < P; m++) if (s[m]) {
        Res R; apply(s, m, &R); seq[depth] = m + 1;
        if (R.same) { if (find_path_mid && memcmp(R.nb, target, NP) == 0) { seq[depth + 1] = 0; return 1; }
                      if (find_path(R.nb, target, depth + 1, seq)) return 1; }
        else if (!find_path_mid && memcmp(R.nb, target, NP) == 0) { seq[depth + 1] = 0; return 1; }
    }
    return 0;
}
static int HASHLOG = 24;
static int pie_best = -1000, pie_range_ok = 1, pie_skipped = 0, pie_value = -1000, pie_alt = -1000;   // for the self-checks in run()
static void pie(const uint8_t *start) {
    pie_best = -1000; pie_range_ok = 1; pie_skipped = 0; pie_value = -1000; pie_alt = -1000;
    hmask = (1ULL << HASHLOG) - 1; hs1 = calloc(hmask + 1, sizeof(HK)); hs2 = calloc(hmask + 1, sizeof(HK));
    hfill = 0; hfull = 0; nouts = 0; nmid = 0; capouts = 1 << 22;
    outs = malloc(capouts * MAXNP); outfix = malloc(capouts * sizeof(int)); outmid = malloc(capouts); outend = malloc(capouts);
    open_dfs(start);
    if (hfull) { printf("PIE: skipped, hash set too small for this board\n"); free(hs1); free(hs2); free(outs); free(outfix); free(outmid); free(outend); pie_skipped = 1; return; }
    printf("PIE: %llu distinct mid-opening positions, %llu distinct ways the opening turn can end\n", (unsigned long long)nmid, (unsigned long long)nouts);
    static int hist[200]; memset(hist, 0, sizeof hist); int maxM = -1000; int64_t mi = -1; int best = 1000; int64_t bi = -1;
    int alt = -1000; int64_t ai = -1; uint64_t nfin = 0; int bestfin = -1000;   // if a finished game cannot be swapped
    for (uint64_t i = 0; i < nouts; i++) {
        int M;
        if (outfix[i] != NOFIX) M = outfix[i];
        else { int g = BASE - total(outs[i]), n = total(outs[i]); int V = (n <= MAXLV) ? db[rank(outs[i], n)] : mtdf(outs[i], 0); M = g - V; }
        if (M < -BASE || M > BASE || ((BASE - M) & 1)) pie_range_ok = 0;
        hist[M + 100]++; if (M > maxM) { maxM = M; mi = i; }
        int Malt = outend[i] ? M : -abs(M);
        if (Malt > alt) { alt = Malt; ai = i; }
        if (outend[i]) { nfin++; if (M > bestfin) bestfin = M; }
        if (abs(M) < best || (abs(M) == best && bi >= 0 && outmid[bi] && !outmid[i])) { best = abs(M); bi = i; }
        if ((i & 4095) == 0) { fprintf(stderr, "pie %llu/%llu\r", (unsigned long long)i, (unsigned long long)nouts); }
    }
    pie_best = maxM; pie_value = -best; pie_alt = alt;
    printf("PIE RESULT: with pie rule, first player's margin = %+d (%s)\n", -best, best == 0 ? "draw" : "second player wins");
    printf("PIE RESULT if no swap is offered once the opening turn has ended the game: first player's margin = %+d (%s); "
           "%llu of the endings finish the game", alt, alt > 0 ? "first player wins" : alt == 0 ? "draw" : "second player wins",
           (unsigned long long)nfin);
    if (nfin) printf(", the best of them with final margin %+d", bestfin);
    printf("\n");
    if (alt > -best) { int sq[256]; find_path_mid = outmid[ai];
        if (find_path(start, outs[ai], 0, sq)) { printf("  game-ending opening that achieves it:"); for (int k = 0; sq[k]; k++) printf(" %d", sq[k]);
            printf("  banks %d, final score %d-%d\n", BASE - total(outs[ai]), (BASE + alt) / 2, (BASE - alt) / 2); } }
    printf("  distribution of A's margin over all %llu opening-turn outcomes (margin:count):", (unsigned long long)nouts);
    for (int m = -100; m < 100; m++) if (hist[m + 100]) printf(" %+d:%d", m, hist[m + 100]);
    printf("\n");
    { int sq[256]; find_path_mid = outmid[mi]; if (find_path(start, outs[mi], 0, sq)) { printf("  BEST TURN for mover (net %+d for rest of game):", maxM); for (int k = 0; sq[k]; k++) printf(" %d", sq[k]); printf("  banks %d\n", BASE - total(outs[mi])); } }
    int seq[256]; find_path_mid = outmid[bi];
    if (find_path(start, outs[bi], 0, seq)) { printf("  a balancing opening turn (pits, 1=farthest from store):"); for (int i = 0; seq[i]; i++) printf(" %d", seq[i]);
        printf("  -> A banks %d, %d seeds left on board%s\n", BASE - total(outs[bi]), total(outs[bi]), outmid[bi] ? " (A's side empties mid-turn; game ends)" : ""); }
    fflush(stdout);
    free(hs1); free(hs2); free(outs); free(outfix); free(outmid); free(outend);
}


// ---------- DIFF mode: shallowest reachable position where end rules 0 and 2 disagree ----------
typedef struct { uint8_t b[MAXNP]; int8_t sA, sB, mover, pit; int parent; } DNode;
static int edge_val(const uint8_t *b, int m, int rule, int8_t *dbr) {
    Res R; apply(b, m, &R);
    int save = END_RULE; END_RULE = rule;
    int pe, val;
    if (!R.same && pass_end(R.nb, &pe)) val = R.gain - pe;
    else { int sub = dbr[rank(R.nb, total(R.nb))]; val = R.same ? R.gain + sub : R.gain - sub; }
    END_RULE = save; return val;
}
static int both_sides(const uint8_t *b) { int m = 0, t = 0; for (int i = 0; i < P; i++) m += b[i]; for (int i = P; i < NP; i++) t += b[i]; return m && t; }
static void diff_mode(void) {
    END_RULE = 0; memset(db, UNK, dbsize); for (int n = 0; n <= MAXLV; n++) gen_level(0, n, n);
    int8_t *db0 = db;
    int8_t *db2 = malloc(dbsize); memset(db2, UNK, dbsize); db = db2;
    END_RULE = 2; for (int n = 0; n <= MAXLV; n++) gen_level(0, n, n);
    hmask = (1ULL << HASHLOG) - 1; hs1 = calloc(hmask + 1, sizeof(HK)); hfill = 0; hfull = 0;
    size_t cap = 1 << 22, qn = 0, qh = 0; DNode *q = malloc(cap * sizeof(DNode));
    for (int i = 0; i < NP; i++) q[0].b[i] = (uint8_t)K;
    q[0].sA = q[0].sB = 0; q[0].mover = 0; q[0].pit = 0; q[0].parent = -1; qn = 1;
    uint64_t found = 0;
    while (qh < qn) {
        DNode *d = &q[qh];
        int n = total(d->b);
        int v0 = db0[rank(d->b, n)], v2 = db2[rank(d->b, n)];
        if (v0 != v2) {
            int idx = (int)qh, path[256], len = 0;
            while (q[idx].parent >= 0) { path[len++] = idx; idx = q[idx].parent; }
            printf("DIFF at depth %d: rule0 (your rule) %+d, rule2 (CMancala) %+d for the mover (%c), stores A %d B %d\n", len, v0, v2, d->mover ? 'B' : 'A', d->sA, d->sB);
            printf("  path (player, our pit 1=farthest from own store, CMancala typed idx):");
            for (int k = len - 1; k >= 0; k--) { DNode *e = &q[path[k]]; int pl = q[e->parent].mover; printf(" %c%d[%d]", pl ? 'B' : 'A', e->pit, pl ? 7 - e->pit : e->pit); }
            printf("\n  mover-relative board:"); for (int i = 0; i < NP; i++) printf(" %d", d->b[i]);
            int smv = d->mover ? d->sB : d->sA, sop = d->mover ? d->sA : d->sB;
            printf("\n  per-move final margins for the mover (our pit 1..6): rule0:");
            for (int m = 0; m < P; m++) { if (d->b[m]) printf(" %+d", edge_val(d->b, m, 0, db0) + smv - sop); else printf(" ."); }
            printf("  rule2:");
            for (int m = 0; m < P; m++) { if (d->b[m]) printf(" %+d", edge_val(d->b, m, 2, db2) + smv - sop); else printf(" ."); }
            printf("\n"); fflush(stdout);
            if (++found >= 3) return;
        }
        for (int m = 0; m < P; m++) if (d->b[m]) {
            Res R; apply(d->b, m, &R);
            if (!both_sides(R.nb)) continue;
            DNode c; memcpy(c.b, R.nb, NP); c.sA = d->sA; c.sB = d->sB;
            if (d->mover == 0) c.sA += R.gain; else c.sB += R.gain;
            c.mover = R.same ? d->mover : 1 - d->mover; c.pit = m + 1; c.parent = (int)qh;
            uint8_t key[MAXNP]; memcpy(key, c.b, NP); key[0] ^= (uint8_t)(c.mover << 7);
            if (!hins(hs1, key)) continue;
            if (qn == cap) { cap *= 2; q = realloc(q, cap * sizeof(DNode)); d = &q[qh]; }
            q[qn++] = c;
        }
        qh++;
    }
    printf("DIFF: no reachable decision point where the rules disagree (%zu positions searched)\n", qn);
}

// ---------- opening-turn statistics (no solving) ----------
// Every distinct way the first player's opening turn can end, the largest bank, and two invariant
// checks: no decision point has two adjacent empty opponent pits, and the opponent's side is never empty.
static uint64_t os_mid = 0, os_end = 0, os_adj = 0, os_oppempty = 0; static int os_maxbank = 0, os_minopp = 1000;
static uint64_t os_nfin = 0; static int os_bestfin = -1000, os_skipped = 0;   // endings that finish the game; hash set full
// endings that bank the most seeds (kept to evaluate their margins afterwards)
#define MAXKEEP 4096
#define KEEPLEN 256
static uint8_t os_keep[MAXKEEP][MAXNP]; static uint8_t os_keepsame[MAXKEEP]; static int os_nkeep = 0; static uint64_t os_nmax = 0;
static uint8_t os_keeppath[MAXKEEP][KEEPLEN]; static int os_keeplen[MAXKEEP];   // the line that reached each kept ending
static int os_path[4096], os_depth = 0;   // moves of the line being explored
static int os_bestmax = -1000;              // best margin among largest-bank endings, for the self-checks
static void keep_max(const uint8_t *nb, int same, int bank) {
    if (bank > os_maxbank) { os_maxbank = bank; os_nkeep = 0; os_nmax = 0; }
    if (bank < os_maxbank) return;
    os_nmax++;
    if (os_nkeep < MAXKEEP) {
        memcpy(os_keep[os_nkeep], nb, NP); os_keepsame[os_nkeep] = (uint8_t)same;
        os_keeplen[os_nkeep] = os_depth;
        for (int i = 0; i < os_depth && i < KEEPLEN; i++) os_keeppath[os_nkeep][i] = (uint8_t)os_path[i];
        os_nkeep++;
    }
}
static int adj_empty_opp(const uint8_t *b, int opp_first) {
    for (int i = 0; i + 1 < P; i++) if (b[opp_first + i] == 0 && b[opp_first + i + 1] == 0) return 1;
    return 0;
}
static int side_sum(const uint8_t *b, int first) { int s = 0; for (int i = 0; i < P; i++) s += b[first + i]; return s; }
static void open_stats_dfs(const uint8_t *s) {
    if (!hins(hs1, s)) return;
    os_mid++;
    if (adj_empty_opp(s, P)) os_adj++;
    if (side_sum(s, P) == 0) os_oppempty++;
    for (int m = 0; m < P; m++) if (s[m]) {
        Res R; apply(s, m, &R);
        int bank = BASE - total(R.nb);
        if (os_depth < 4096) os_path[os_depth] = m + 1;
        os_depth++;
        int tv;
        if (R.same && !terminal(R.nb, &tv)) open_stats_dfs(R.nb);         // extra turn: another decision point
        else if (new_ending(R.nb, R.same)) {                               // a new way for the turn to end
            os_end++;
            if (ending_finishes(R.nb, R.same)) {                           // the opening turn ends the game
                int x = 0, fm;
                if (R.same) { terminal(R.nb, &x); fm = bank + x; }
                else if (pass_end(R.nb, &x)) fm = bank - x;
                else { terminal(R.nb, &x); fm = bank - x; }
                os_nfin++; if (fm > os_bestfin) os_bestfin = fm;
            }
            const int opp_first = R.same ? P : 0;   // after a pass the board is seen from the opponent
            if (adj_empty_opp(R.nb, opp_first)) os_adj++;
            int opp = side_sum(R.nb, opp_first);
            if (opp == 0) os_oppempty++;
            if (opp < os_minopp) os_minopp = opp;
            keep_max(R.nb, R.same, bank);
        }
        os_depth--;
    }
}
static void open_stats(const uint8_t *start) {
    hmask = (1ULL << HASHLOG) - 1; hs1 = calloc(hmask + 1, sizeof(HK)); hs2 = calloc(hmask + 1, sizeof(HK));
    hfill = 0; hfull = 0; os_mid = os_end = os_adj = os_oppempty = 0; os_maxbank = 0; os_minopp = 1000; os_depth = 0;
    os_nkeep = 0; os_nmax = 0; os_nfin = 0; os_bestfin = -1000; os_skipped = 0;
    open_stats_dfs(start);
    int bestmax = -1000, besti = -1;   // best final margin among the endings that bank the most seeds
    os_bestmax = -1000;
    for (int i = 0; i < os_nkeep && !hfull; i++) {
        const uint8_t *nb = os_keep[i]; int M, tv = 0, pe;
        if (os_keepsame[i]) { terminal(nb, &tv); M = os_maxbank + tv; }       // first player's side empty: game over
        else if (pass_end(nb, &pe)) M = os_maxbank - pe;
        else { int n = total(nb); M = os_maxbank - ((n <= MAXLV) ? db[rank(nb, n)] : mtdf(nb, 0)); }
        if (M > bestmax) { bestmax = M; besti = i; }
    }
    os_bestmax = bestmax; os_skipped = hfull;
    if (hfull) printf("OPENING: skipped, hash set too small for this board\n");
    else printf("OPENING: %llu decision points, %llu distinct turn endings; largest bank %d (ceiling N - floor(P/2) = %d); "
                "fewest opponent seeds at turn end %d; points with two adjacent empty opponent pits %llu; with opponent side empty %llu\n",
                (unsigned long long)os_mid, (unsigned long long)os_end, os_maxbank, N - P / 2, os_minopp,
                (unsigned long long)os_adj, (unsigned long long)os_oppempty);
    if (!hfull) {
        printf("  endings with the largest bank: %llu; best final margin among %s: %+d\n", (unsigned long long)os_nmax,
               os_nmax > (uint64_t)os_nkeep ? "the first 4096 of them" : "them", bestmax);
        if (besti >= 0) {
            printf("  largest-bank opening with that margin (%d moves):", os_keeplen[besti]);
            for (int i = 0; i < os_keeplen[besti] && i < KEEPLEN; i++) printf(" %d", os_keeppath[besti][i]);
            printf("%s\n", os_keeplen[besti] > KEEPLEN ? " ..." : "");
        }
        printf("  endings that finish the game: %llu", (unsigned long long)os_nfin);
        if (os_nfin) printf("; the best of them has final margin %+d (score %d-%d)", os_bestfin, (BASE + os_bestfin) / 2, (BASE - os_bestfin) / 2);
        printf("\n");
    }
    free(hs1); free(hs2); fflush(stdout);
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static int childval(const uint8_t *s, Res *R, int guess) {
    (void)s;
    int n = total(R->nb), sub, pv_;
    if (!R->same && pass_end(R->nb, &pv_)) return R->gain - pv_;
    sub = (n <= MAXLV) ? db[rank(R->nb, n)] : mtdf(R->nb, guess);
    return R->same ? R->gain + sub : R->gain - sub;
}
static int pv_done = 0, pv_total = 0, pv_margin = 0;   // final score of the last principal variation
static void print_pv(const uint8_t *start) {
    uint8_t s[MAXNP]; memcpy(s, start, NP);
    int player = 0, store[2] = {0, 0};
    pv_done = 0;
    printf("PV:");
    for (int ply = 0; ply < 400; ply++) {
        int tv; if (terminal(s, &tv)) {
            int mine = 0, theirs = 0;          // each player banks the seeds on their own side
            for (int i = 0; i < P; i++) mine += s[i];
            for (int i = P; i < NP; i++) theirs += s[i];
            store[player] += mine; store[1-player] += theirs;
            printf("\nEND final stores: first=%d second=%d\n", store[0], store[1]);
            pv_done = 1; pv_total = store[0] + store[1]; pv_margin = store[0] - store[1]; return; }
        int n = total(s); int v = (n <= MAXLV) ? db[rank(s, n)] : mtdf(s, 0);
        int bestm = -1; Res best;
        for (int m = P - 1; m >= 0; m--) if (s[m]) { Res R; apply(s, m, &R); if (childval(s, &R, 0) == v) { bestm = m; best = R; break; } }
        printf(" %c%d", player ? 'B' : 'A', bestm + 1);
        store[player] += best.gain;
        memcpy(s, best.nb, NP);
        if (!best.same) { player = 1 - player; printf(" |");
            int pe; if (pass_end(s, &pe)) { store[player] += pe; printf("\nEND final stores: first=%d second=%d\n", store[0], store[1]);
                                            pv_done = 1; pv_total = store[0] + store[1]; pv_margin = store[0] - store[1]; return; } }
    }
}

static int klist[16], nk = 0, do_pv = 0, do_pie = 0, do_open = 0, do_diff = 0, no_solve = 0; static char *posarg = NULL;
static int check_failed = 0;
static void check(int ok, const char *what) { if (!ok) { printf("CHECK FAILED: %s\n", what); check_failed = 1; } }
static int margin_ok(int x, int n) { return x >= -n && x <= n && ((n - x) & 1) == 0; }   // |x| <= n, same parity as n
static const char *end_name(void) { return END_RULE == 2 ? "immediate" : END_RULE ? "mover" : "turn"; }

static void *run(void *arg) {
    (void)arg;
    if (do_diff) { K = klist[0]; N = NP * K; diff_mode(); return NULL; }
    double t0 = now();
    for (int n = 0; n <= MAXLV; n++) gen_level(0, n, n);
    printf("TABLES: P=%d relay=%s end=%s skip_origin=%d: %llu positions with up to %d seeds built in %.1f s; "
           "repeated positions found %llu; looping relay chains %llu; longest relay chain %llu\n",
           P, RELAY_OPP ? "both" : "own", end_name(), SKIP_ORIGIN, (unsigned long long)dbsize, MAXLV, now() - t0,
           (unsigned long long)cycles_found, (unsigned long long)relay_loops, (unsigned long long)max_relays_seen);
    fflush(stdout);
    for (int ki = 0; ki < nk; ki++) {
        K = klist[ki]; N = NP * K;
        uint8_t s[MAXNP]; for (int i = 0; i < NP; i++) s[i] = (uint8_t)K;
        if (posarg) { char *p = posarg; for (int i = 0; i < NP; i++) s[i] = (uint8_t)strtol(p, &p, 10); N = total(s); }
        BASE = total(s);
        double t1 = now(); uint64_t n0 = nodes;
        if (no_solve) {   // opening statistics only; the game value is not computed
            printf("RESULT P=%d K=%d seeds=%d relay=%s end=%s skip_origin=%d: not solved (--no-solve)\n",
                   P, K, BASE, RELAY_OPP ? "both" : "own", end_name(), SKIP_ORIGIN);
            open_stats(s); check(!os_skipped, "the opening statistics were skipped: hash set full (raise --hash)");
            fflush(stdout); continue;
        }
        int v = (BASE <= MAXLV) ? db[rank(s, BASE)] : mtdf(s, 0);
        printf("RESULT P=%d K=%d seeds=%d relay=%s end=%s skip_origin=%d: first-player margin %+d (search nodes %llu, %.1f s)\n",
               P, K, BASE, RELAY_OPP ? "both" : "own", end_name(), SKIP_ORIGIN, v, (unsigned long long)(nodes - n0), now() - t1);
        printf("  first moves (pit 1 = farthest from store; * = extra turn):");
        int best_first = -1000, firsts_ok = 1, failed_before = check_failed;
        for (int m = 0; m < P; m++) {
            if (!s[m]) { printf(" %d:.", m + 1); continue; }
            Res R; apply(s, m, &R); int val = childval(s, &R, v);
            if (val > best_first) best_first = val;
            if (!margin_ok(val, BASE)) firsts_ok = 0;
            printf(" %d:%+d%s", m + 1, val, R.same ? "*" : "");
        }
        printf("\n");
        check(best_first == v, "the value differs from the best first move");
        check(margin_ok(v, BASE) && firsts_ok, "a margin is out of range or has the wrong parity");
        fflush(stdout);
        if (do_open) { open_stats(s); check(!os_skipped, "the opening statistics were skipped: hash set full (raise --hash)");
                       check(os_skipped || (os_bestmax <= v && (!os_nfin || os_bestfin <= v)), "an opening beats the value"); }
        if (do_pv) { print_pv(s); check(pv_done && pv_total == BASE && pv_margin == v, "the principal variation's final score disagrees with the value"); }
        if (do_pie) { pie(s); check(!pie_skipped, "the pie-rule enumeration was skipped: hash set full (raise --hash)");
                      check(pie_skipped || (pie_best == v && pie_range_ok), "the opening-turn endings disagree with the value");
                      check(pie_skipped || (pie_alt <= v && pie_alt >= pie_value), "the value without a swap after the end is out of order"); }
        printf("  checks: %s\n", check_failed == failed_before ? "value equals the best first move; margins in range with the right parity"
                                                                 "; principal variation and openings agree where computed" : "FAILED (see above)");
        fflush(stdout);
        if (posarg) break;
    }
    return NULL;
}

int main(int argc, char **argv) {
    int ttlog = 25; MAXLV = 20; P = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) P = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-k") && i + 1 < argc) { char *p = argv[++i]; while (*p && nk < 16) { klist[nk++] = (int)strtol(p, &p, 10); if (*p == ',') p++; } }
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) MAXLV = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--relay") && i + 1 < argc) RELAY_OPP = strcmp(argv[++i], "own") != 0;
        else if (!strcmp(argv[i], "--end") && i + 1 < argc) { const char *e = argv[++i]; END_RULE = !strcmp(e, "immediate") ? 2 : !strcmp(e, "mover") ? 1 : 0; }
        else if (!strcmp(argv[i], "--skip-origin")) SKIP_ORIGIN = 1;
        else if (!strcmp(argv[i], "--tt") && i + 1 < argc) ttlog = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--hash") && i + 1 < argc) HASHLOG = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--opening")) do_open = 1;
        else if (!strcmp(argv[i], "--pie")) do_pie = 1;
        else if (!strcmp(argv[i], "--pv")) do_pv = 1;
        else if (!strcmp(argv[i], "--diff")) do_diff = 1;
        else if (!strcmp(argv[i], "--no-solve")) no_solve = 1;
        else if (!strcmp(argv[i], "--pos") && i + 1 < argc) posarg = argv[++i];
        else { fprintf(stderr, "unknown or incomplete option: %s (see the header of avalanche.c)\n", argv[i]); return 1; }
    }
    if (P < 1 || P > 6 || nk == 0) { fprintf(stderr, "usage: avalanche -p P -k K[,K...] [options]; P from 1 to 6\n"); return 1; }
    NP = 2 * P;
    int maxN = 0; for (int i = 0; i < nk; i++) if (NP * klist[i] > maxN) maxN = NP * klist[i];
    if (posarg) { maxN = 0; char *p = posarg; for (int i = 0; i < NP; i++) maxN += (int)strtol(p, &p, 10); }
    if (MAXLV > maxN) MAXLV = maxN;
    binom();
    dbsize = Cb[MAXLV + NP][NP];
    db = malloc(dbsize); if (!db) { fprintf(stderr, "out of memory for tables\n"); return 1; }
    memset(db, UNK, dbsize);
    tt = calloc((size_t)1 << ttlog, sizeof(TT)); ttmask = ((uint64_t)1 << ttlog) - 1;
    if (!tt) { fprintf(stderr, "out of memory for transposition table\n"); return 1; }
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, (size_t)1 << 31);
    pthread_t th; pthread_create(&th, &at, run, NULL); pthread_join(th, NULL);
    return check_failed ? 3 : 0;
}
