"""68000 speed: the game's RAM macros (V16 / V8 / V32 / S32) are volatile, and GCC's m68k back end cannot fold a
volatile access into an instruction (every one becomes lea + move through a register), nor keep a value in a register. This pass takes
the preprocessed main.c (gcc -E -P) and, inside the listed gameplay functions only, makes an access plain when its address is game
state that no interrupt handler touches. It stays volatile when the address expression holds
  - a hardware address ($A00000-$FEFFFF: VDP, 32X registers), or
  - an offset in SHARED below, as $FFxxxx or as agb + $xxxx: what the V-int and what it calls read or write (found from the compiled
    V-int: every RAM constant in vint_c, dma_vram, load_col, with room around the table bases), wait flags, test areas.
Functions not listed keep every access volatile (screens, menus, HUD, set-up, the V-int itself, anything that waits).
Usage: python3 -I nvpass.py IN.i OUT.c [--report]"""
import re, sys

SHARED = [(0x0000, 0x003F), (0x0150, 0x01FF), (0x04E0, 0x04FF), (0x0CCA, 0x0CCD), (0x0CD8, 0x0CDF), (0x0CF6, 0x0CFF),
          (0x0D10, 0x0D3F), (0x0D74, 0x0D7F), (0x0F00, 0x0F01), (0x4160, 0x418F), (0x41E4, 0x41EF), (0x4400, 0x51FF),
          (0x5400, 0x5FFF), (0x7C00, 0x7FFF), (0x8F00, 0x9FFF), (0xA000, 0xFFFF)]
NV = """diffd vlev aip rnd pick_frame spawn_bullet en_setvel fx_spawn fx_step fx_begin fx_free fx_alloc en_fire en_fire0 en_req
en_setstate en_shootfb en_chance_shot en_rvert en_walkreq en_idleset en_ai en_next_state gnd en_move en_hl en_h88 en_set88 en_air
en_tick en_hit en_spawn ob_spawn ob_explode ob_impact en_blast ob_hit_enemies ob_hit_player1 ob_tick pk_row pk_top pk_spawn pk_drop
w_add w_find pk_collect pk_tick w_step w_stepb w_fire w_spawn kd_per_frame kd_stagger kd_throw kd_flight_tick kd_frame kd_locked
kd_safe kd_pose mv_top mv_wall mv_firewall boss_start boss_closein boss_landed boss_lying sc_ok player_step world_step
dl_img dl_top sh_push dl_player arm_tick fire_hold cur_arm
heli_first heli_pup heli_pdown heli_boom heli_turn heli_attack heli17 heli_tick heli_draw
sq_put snd_free snd_desc snd_play snd_lplay snd_stop snd_vol snd_freq snd_wfire snd_obspawn snd_obstop snd_obboom snd_evoice
p2_to p_alive p2_multi p2_both p2_alldead p2_camera p2_deathanim dlt_put en_tickd pk_tickd fx_stepd p2_entick p2_entick0 p2_obhit
p2_obhit0 p2_bulkill p2_ebul p2_ffbul p2_worldtail p2_worldtail0 p2_atexit p2_draw game_step""".split()


def close(s, i):
    """index after the bracket that closes the one at s[i]"""
    o = s[i]; c = {'(': ')', '{': '}'}[o]; d = 0
    while True:
        ch = s[i]
        if ch == '"' or ch == "'":
            j = i + 1
            while s[j] != ch: j += 2 if s[j] == '\\' else 1
            i = j
        elif ch == o: d += 1
        elif ch == c:
            d -= 1
            if d == 0: return i + 1
        i += 1


def shared(off): return any(a <= off <= b for a, b in SHARED)


def plain_ok(e):
    """may the access at address expression e be non-volatile?  (ok, kind)"""
    lits = [int(x.rstrip('uUlL'), 0) for x in re.findall(r'\b(0[xX][0-9a-fA-F]+[uUlL]*|\d+[uUlL]*)\b', e)]
    if any(0xA00000 <= v <= 0xFEFFFF for v in lits): return False, 'hardware'
    ram = [v - 0xFF0000 for v in lits if 0xFF0000 <= v <= 0xFFFFFF]
    ag = [int(x, 16) for x in re.findall(r'agb \+ 0x([0-9A-Fa-f]{4})\)', e)]
    if any(shared(o) for o in ram + ag): return False, 'shared'
    if not ram and not ag: return True, 'pointer'
    return True, 'game'


def main():
    s = open(sys.argv[1]).read(); rep = '--report' in sys.argv
    acc = re.compile(r'\(\*\(volatile (u16|u8|u32|long)\*\)\(')
    out = []; pos = 0; stat = {}; ptr = set(); done = set()
    for m in re.finditer(r'(?m)^(?:static |inline |__inline__ |const )*[A-Za-z_]\w*[ \*]+(\w+)\s*\(([^;{}]*)\)\s*\{', s):
        name = m.group(1)
        if name not in NV or m.start() < pos: continue
        b0 = m.end() - 1; b1 = close(s, b0); body = s[b0:b1]; nb = []; p = 0
        for a in acc.finditer(body):
            if a.start() < p: continue
            e1 = close(body, a.end() - 1); expr = body[a.end():e1 - 1]
            ok, kind = plain_ok(expr); stat[kind] = stat.get(kind, 0) + 1
            if kind == 'pointer': ptr.add((name, expr))
            if ok:                                         # an access inside the address expression is a later match of its own
                nb.append(body[p:a.start()]); nb.append('(*(%s*)(' % a.group(1)); p = a.end()
        nb.append(body[p:])
        body = ''.join(nb)
        out.append(s[pos:b0]); out.append(body); pos = b1; done.add(name)
    out.append(s[pos:])
    open(sys.argv[2], 'w').write(''.join(out))
    miss = [n for n in NV if n not in done]
    print('nvpass: functions', len(done), 'accesses', stat, 'not found:', ' '.join(miss))
    if rep:
        for n, e in sorted(ptr): print('  pointer', n, ':', e[:100])


if __name__ == '__main__':
    main()
