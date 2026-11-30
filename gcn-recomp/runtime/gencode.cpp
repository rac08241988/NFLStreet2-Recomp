// Code the game writes at run time.
//
// Some games generate PowerPC code into the heap and call it: EA's Tiburon engine (NFL
// Street 2, and the TM material code of its siblings) builds a short routine per model that
// calls the engine's own functions in a row with constants loaded by lis/ori. The
// recompiler never saw that code, so call_indirect finds no function there and comes here,
// and it is interpreted instruction by instruction. Calls out of it (bl, bctrl, blrl) to
// code the recompiler did see run natively, so only the generated glue is interpreted.
//
// The integer, load/store and branch instructions such glue is made of are covered;
// anything else stops with the instruction, so a game that needs more says which.
#include "runtime.h"
#include <cmath>
#include <cstring>

static inline int32_t sx16(uint32_t i) { return (int16_t)i; }

static bool gen_bc_ok(CPU* c, uint32_t bo, uint32_t bi) {
    bool ctr_ok = true;
    if (!(bo & 4)) { c->ctr--; ctr_ok = ((bo & 2) != 0) == (c->ctr == 0); }
    bool cond_ok = (bo & 16) || ((((c->cr[bi >> 2] >> (3 - (bi & 3))) & 1) != 0) == ((bo & 8) != 0));
    return ctr_ok && cond_ok;
}

static inline bool in_ram(uint32_t a) { return a >= 0x80000000u && a < 0x80000000u + RAM_SIZE; }

static void gen_call(CPU* c, uint32_t target, uint32_t ret);

// Runs from pc until a blr to `exit_lr`, the caller's return address.
static void gen_run(CPU* c, uint32_t pc, uint32_t exit_lr) {
    static uint32_t s_logged;
    if (s_logged++ < 4) LOG(LOG_CPU, "interpreting generated code at %08X", pc);
    for (uint64_t steps = 0;; steps++) {
        if (steps > 50000000ull) fatal("generated code at %08X: no return after 50M instructions", pc);
        const uint32_t i = LD32(pc), op = i >> 26;
        const uint32_t d = (i >> 21) & 31, a = (i >> 16) & 31, b = (i >> 11) & 31;
        uint32_t next = pc + 4;
        auto ra0 = [&]() { return a ? c->r[a] : 0u; };
        switch (op) {
        case 7: c->r[d] = (uint32_t)((int32_t)c->r[a] * sx16(i)); break;                       // mulli
        case 8: { uint32_t v = (uint32_t)sx16(i); c->xer_ca = v >= c->r[a]; c->r[d] = v - c->r[a]; break; }  // subfic
        case 10: c->cr[(i >> 23) & 7] = CMPU(c->r[a], i & 0xFFFF); break;                      // cmpli
        case 11: c->cr[(i >> 23) & 7] = CMPS((int32_t)c->r[a], sx16(i)); break;                // cmpi
        case 12: case 13: { uint32_t x = c->r[a], r = x + (uint32_t)sx16(i); c->xer_ca = r < x; c->r[d] = r;
                            if (op == 13) c->cr[0] = CMPS((int32_t)r, 0); break; }            // addic(.)
        case 14: c->r[d] = ra0() + (uint32_t)sx16(i); break;                                     // addi
        case 15: c->r[d] = ra0() + (i << 16); break;                                             // addis
        case 16: {                                                                               // bc
            if (gen_bc_ok(c, d, a)) {
                uint32_t t = (i & 2) ? (uint32_t)(int32_t)(int16_t)(i & 0xFFFC) : pc + (uint32_t)(int32_t)(int16_t)(i & 0xFFFC);
                if (i & 1) { gen_call(c, t, next); break; }
                next = t;
            }
            break;
        }
        case 18: {                                                                               // b
            int32_t off = ((int32_t)(i << 6)) >> 6;
            uint32_t t = (i & 2) ? (uint32_t)(off & ~3) : pc + (uint32_t)(off & ~3);
            if (i & 1) { gen_call(c, t, next); break; }
            if (recomp_is_function(t)) { call_indirect(c, t); return; }  // tail call
            next = t;
            break;
        }
        case 19: {
            uint32_t xo = (i >> 1) & 0x3FF;
            if (xo == 16 || xo == 528) {                                                         // bclr, bcctr
                if (!gen_bc_ok(c, d, a)) break;
                uint32_t t = (xo == 16 ? c->lr : c->ctr) & ~3u;
                if (i & 1) { gen_call(c, t, next); break; }
                if (xo == 16 && t == exit_lr) return;
                if (recomp_is_function(t)) { call_indirect(c, t); return; }
                next = t;
            } else if (xo == 150 || xo == 0) {                                                  // isync, mcrf-ish no-op
            } else if (xo == 193 || xo == 289 || xo == 449 || xo == 417 || xo == 225 || xo == 257 || xo == 129 || xo == 33) {
                uint32_t ba = (i >> 16) & 31, bb = (i >> 11) & 31;
                bool x = ((c->cr[ba >> 2] >> (3 - (ba & 3))) & 1), y = ((c->cr[bb >> 2] >> (3 - (bb & 3))) & 1), r = false;
                switch (xo) { case 193: r = x ^ y; break; case 289: r = !(x ^ y); break; case 449: r = x | y; break;
                              case 417: r = x | !y; break; case 225: r = !(x && y); break; case 257: r = x && y; break;
                              case 129: r = x && !y; break; case 33: r = !(x || y); break; }
                SET_CRB(d, r);
            } else fatal("generated code at %08X: unsupported instruction %08X", pc, i);
            break;
        }
        case 20: { uint32_t sh = b, mb = (i >> 6) & 31, me = (i >> 1) & 31;                     // rlwimi
                   uint32_t m = (mb <= me) ? ((0xFFFFFFFFu >> mb) & (0xFFFFFFFFu << (31 - me))) : ((0xFFFFFFFFu >> mb) | (0xFFFFFFFFu << (31 - me)));
                   c->r[a] = (ROTL(c->r[d], sh) & m) | (c->r[a] & ~m); if (i & 1) c->cr[0] = CMPS((int32_t)c->r[a], 0); break; }
        case 21: { uint32_t sh = b, mb = (i >> 6) & 31, me = (i >> 1) & 31;                     // rlwinm
                   uint32_t m = (mb <= me) ? ((0xFFFFFFFFu >> mb) & (0xFFFFFFFFu << (31 - me))) : ((0xFFFFFFFFu >> mb) | (0xFFFFFFFFu << (31 - me)));
                   c->r[a] = ROTL(c->r[d], sh) & m; if (i & 1) c->cr[0] = CMPS((int32_t)c->r[a], 0); break; }
        case 24: c->r[a] = c->r[d] | (i & 0xFFFF); break;
        case 25: c->r[a] = c->r[d] | (i << 16); break;
        case 26: c->r[a] = c->r[d] ^ (i & 0xFFFF); break;
        case 27: c->r[a] = c->r[d] ^ (i << 16); break;
        case 28: c->r[a] = c->r[d] & (i & 0xFFFF); c->cr[0] = CMPS((int32_t)c->r[a], 0); break;
        case 29: c->r[a] = c->r[d] & (i << 16); c->cr[0] = CMPS((int32_t)c->r[a], 0); break;
        case 31: {
            uint32_t xo = (i >> 1) & 0x3FF, spr = ((i >> 16) & 31) | (((i >> 11) & 31) << 5);
            uint32_t rb = c->r[b], rs = c->r[d];
            bool rc = i & 1, setcr = true;
            switch (xo) {
            case 0: c->cr[(i >> 23) & 7] = CMPS((int32_t)c->r[a], (int32_t)rb); setcr = false; break;
            case 32: c->cr[(i >> 23) & 7] = CMPU(c->r[a], rb); setcr = false; break;
            case 266: c->r[d] = c->r[a] + rb; break;
            case 40: c->r[d] = rb - c->r[a]; break;
            case 104: c->r[d] = (uint32_t)(-(int32_t)c->r[a]); break;
            case 235: c->r[d] = (uint32_t)((int32_t)c->r[a] * (int32_t)rb); break;
            case 491: c->r[d] = rb ? (uint32_t)((int32_t)c->r[a] / (int32_t)rb) : 0; break;
            case 459: c->r[d] = rb ? c->r[a] / rb : 0; break;
            case 444: c->r[a] = rs | rb; break;
            case 28: c->r[a] = rs & rb; break;
            case 60: c->r[a] = rs & ~rb; break;
            case 124: c->r[a] = ~(rs | rb); break;
            case 316: c->r[a] = rs ^ rb; break;
            case 24: c->r[a] = (rb & 32) ? 0 : rs << (rb & 31); break;
            case 536: c->r[a] = (rb & 32) ? 0 : rs >> (rb & 31); break;
            case 824: { uint32_t sh = b; int32_t v = (int32_t)rs; c->xer_ca = v < 0 && sh && (rs & ((1u << sh) - 1)); c->r[a] = (uint32_t)(v >> sh); break; }
            case 922: c->r[a] = (uint32_t)(int32_t)(int16_t)rs; break;
            case 954: c->r[a] = (uint32_t)(int32_t)(int8_t)rs; break;
            case 19: c->r[d] = GET_CR(); setcr = false; break;
            case 144: { uint32_t fxm = (i >> 12) & 0xFF; for (int f = 0; f < 8; f++) if (fxm & (0x80 >> f)) c->cr[f] = (rs >> (28 - 4 * f)) & 15; setcr = false; break; }
            case 339: c->r[d] = spr == 8 ? c->lr : spr == 9 ? c->ctr : spr == 1 ? GET_XER() : hle_mfspr(c, spr); setcr = false; break;
            case 467: if (spr == 8) c->lr = rs; else if (spr == 9) c->ctr = rs; else if (spr == 1) { SET_XER(rs); } else hle_mtspr(c, spr, rs); setcr = false; break;
            case 23: c->r[d] = LD32(ra0() + rb); setcr = false; break;
            case 151: ST32(ra0() + rb, rs); setcr = false; break;
            case 87: c->r[d] = LD8(ra0() + rb); setcr = false; break;
            case 215: ST8(ra0() + rb, rs); setcr = false; break;
            case 279: c->r[d] = LD16(ra0() + rb); setcr = false; break;
            case 407: ST16(ra0() + rb, rs); setcr = false; break;
            case 54: case 86: case 246: case 278: case 470: case 598: case 854: case 982: case 1014: setcr = false; break;  // cache ops, sync
            default: fatal("generated code at %08X: unsupported op 31 instruction %08X", pc, i);
            }
            if (rc && setcr) {
                uint32_t res = (xo == 266 || xo == 40 || xo == 104 || xo == 235 || xo == 491 || xo == 459) ? c->r[d] : c->r[a];
                c->cr[0] = CMPS((int32_t)res, 0);
            }
            break;
        }
        case 32: c->r[d] = LD32(ra0() + (uint32_t)sx16(i)); break;
        case 33: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); c->r[d] = LD32(ea); c->r[a] = ea; break; }
        case 34: c->r[d] = LD8(ra0() + (uint32_t)sx16(i)); break;
        case 35: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); c->r[d] = LD8(ea); c->r[a] = ea; break; }
        case 36: ST32(ra0() + (uint32_t)sx16(i), c->r[d]); break;
        case 37: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); ST32(ea, c->r[d]); c->r[a] = ea; break; }
        case 38: ST8(ra0() + (uint32_t)sx16(i), c->r[d]); break;
        case 39: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); ST8(ea, c->r[d]); c->r[a] = ea; break; }
        case 40: c->r[d] = LD16(ra0() + (uint32_t)sx16(i)); break;
        case 41: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); c->r[d] = LD16(ea); c->r[a] = ea; break; }
        case 42: c->r[d] = (uint32_t)(int32_t)(int16_t)LD16(ra0() + (uint32_t)sx16(i)); break;
        case 44: ST16(ra0() + (uint32_t)sx16(i), c->r[d]); break;
        case 45: { uint32_t ea = c->r[a] + (uint32_t)sx16(i); ST16(ea, c->r[d]); c->r[a] = ea; break; }
        case 46: { uint32_t ea = ra0() + (uint32_t)sx16(i); for (uint32_t r = d; r < 32; r++, ea += 4) c->r[r] = LD32(ea); break; }
        case 47: { uint32_t ea = ra0() + (uint32_t)sx16(i); for (uint32_t r = d; r < 32; r++, ea += 4) ST32(ea, c->r[r]); break; }
        case 48: c->f[d].d = LDF32(ra0() + (uint32_t)sx16(i)); c->ps1[d] = c->f[d].d; break;
        case 50: c->f[d].u = LD64(ra0() + (uint32_t)sx16(i)); break;
        case 52: STF32(ra0() + (uint32_t)sx16(i), c->f[d].d); break;
        case 54: ST64(ra0() + (uint32_t)sx16(i), c->f[d].u); break;
        case 63: {
            uint32_t xo = (i >> 1) & 0x3FF;
            if (xo == 72) { c->f[d] = c->f[b]; break; }                                          // fmr
            fatal("generated code at %08X: unsupported FP instruction %08X", pc, i);
        }
        default: fatal("generated code at %08X: unsupported instruction %08X", pc, i);
        }
        pc = next;
    }
}

static void gen_call(CPU* c, uint32_t target, uint32_t ret) {
    c->lr = ret;
    if (recomp_is_function(target) || !in_ram(target)) call_indirect(c, target);
    else gen_run(c, target, ret);
}

// From call_indirect: true when addr is generated code, which has then been run.
extern "C" bool gencode_call(CPU* c, uint32_t addr) {
    if ((addr & 3) || !in_ram(addr)) return false;
    // A routine in the heap that starts like code: stwu r1 or mflr r0 or a plain branch.
    const uint32_t first = LD32(addr);
    const uint32_t op = first >> 26;
    if (!(op == 37 || first == 0x7C0802A6u || op == 18 || op == 14 || op == 15 || op == 32 || op == 36 || op == 31)) return false;
    gen_run(c, addr, c->lr);
    return true;
}
