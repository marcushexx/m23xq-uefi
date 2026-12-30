#!/usr/bin/env python3
"""Generates state.h: the command words for one picture of the demo and the list of protected registers. Register addresses and bit positions come from the Linux
kernel's a6xx.xml; the values follow Mesa's Turnip driver (r2d_*, r3d_*, tu6_init_static_regs, Adreno 615/616/618/619 entry)."""
import re, struct, sys
t = open(sys.argv[1] + '/a6xx.xml').read() + open(sys.argv[1] + '/adreno_common.xml').read()
t = re.sub(r'<!--.*?-->', '', t, flags=re.S)
def attr(h, n):
    m = re.search(r'\b%s="([^"]*)"' % n, h); return m and m[1]
def a6(h):
    v = attr(h, 'variants'); return not v or v.startswith('A6XX')
sets = {m[1]: m[2] for m in re.finditer(r'<bitset name="([^"]+)"[^>]*>(.*?)</bitset>', t, re.S)}
def fields(s): return {attr(b, 'name'): b for b in re.findall(r'<bitfield[^>]+>', s) if a6(b)}
regs = {}
def add(name, off, h, body):
    if a6(h) and name not in regs:
        f = fields(body); f.update(fields(sets.get(attr(h, 'type') or '', ''))); regs[name] = (off, f, h)
for m in re.finditer(r'<array offset="(0x[0-9a-f]+)" name="([^"]+)" stride="(\d+)" length="(\d+)"([^>/]*)>(.*?)</array>', t, re.S):
    if a6(m[5]):
        for k in re.finditer(r'<(reg(?:32|64)) offset="([^"]+)" name="([^"]+)"([^>]*?)(?:/>|>(.*?)</\1>)', m[6], re.S):
            for i in range(int(m[4])): add('%s[%d].%s' % (m[2], i, k[3]), int(m[1], 16) + i * int(m[3]) + int(k[2], 0), k[4], k[5] or '')
for m in re.finditer(r'<(reg(?:32|64)) offset="(0x[0-9a-f]+)"([^>]*?)(?:/>|>(.*?)</\1>)', t, re.S):
    if attr(m[3], 'name'): add(attr(m[3], 'name'), int(m[2], 16), m[3], m[4] or '')
def par(v): return 1 - bin(v).count('1') % 2
out = []
def p7(op, *a): out.extend([7 << 28 | len(a) | par(len(a)) << 15 | op << 16 | par(op) << 23, *a])
def W(name, raw=0, **f):
    off, fl, _ = regs[name]; v = raw
    for k, x in f.items():
        b = fl[k.upper()]; lo = int(attr(b, 'pos') or attr(b, 'low')); hi = int(attr(b, 'high') or lo); x >>= int(attr(b, 'shr') or 0)
        assert 0 <= x < 1 << (hi - lo + 1), (name, k); v |= x << lo
    out.extend([4 << 28 | 1 | par(1) << 7 | off << 8 | par(off) << 27, v & 0xFFFFFFFF])
def W64(name, v):
    off = regs[name][0]; out.extend([4 << 28 | 2 | par(2) << 7 | off << 8 | par(off) << 27, v & 0xFFFFFFFF, v >> 32])
def wfi(): p7(0x26)
def event(e, addr=None, val=0): p7(0x46, e) if addr is None else p7(0x46, e, addr, 0, val)
IOVA = 0x60000000; TS = IOVA + 0x35000; SH = IOVA + 0x34000; IMG = IOVA + 0x40000; N = 512; RGBA8 = 0x30
def flush(slot, val):
    event(0x1D, TS + slot, val); wfi(); event(4, TS + slot + 16, val)              # colour cache to memory, then the GPU's shared cache
def fill(x0, y0, x1, y1, rgba):
    W('RB_A2D_PIXEL_CNTL')
    for r in ('RB_A2D_BLT_CNTL', 'GRAS_A2D_BLT_CNTL'): W(r, solid_color=1, color_format=RGBA8, mask=15)
    W('SP_A2D_OUTPUT_INFO', color_format=RGBA8, mask=15)
    for i in range(4): W('RB_A2D_CLEAR_COLOR_DW%d' % i, rgba[i])
    W('RB_A2D_DEST_BUFFER_INFO', color_format=RGBA8); W64('RB_A2D_DEST_BUFFER_BASE', IMG); W('RB_A2D_DEST_BUFFER_PITCH', N * 4 >> 6)
    W('GRAS_A2D_DEST_TL', x=x0, y=y0); W('GRAS_A2D_DEST_BR', x=x1 - 1, y=y1 - 1)
    wfi(); p7(0x2C, 3)                                                              # CP_BLIT, BLIT_OP_SCALE
def emit(name):
    global out
    print('static const u32 %s[%d] = {' % (name, len(out)))
    for i in range(0, len(out), 10): print('    ' + ', '.join('0x%08X' % x for x in out[i:i + 10]) + ',')
    print('};'); out = []
print('// Made by gen_state.py, do not edit')
# ---- fill
event(0x19); event(0x18); event(0x31); wfi()
W('RB_CCU_CNTL', color_offset=0x10000); wfi()                                       # colour cache behind the 64 KB depth cache
for r, v in (('PC_MODE_CNTL', 0x1F), ('PC_POWER_CNTL', 0), ('VFD_POWER_CNTL', 0), ('TPL1_DBG_ECO_CNTL', 0x108000), ('GRAS_DBG_ECO_CNTL', 0x880),
    ('SP_CHICKEN_BITS', 0x430), ('SP_DBG_ECO_CNTL', 0), ('HLSQ_DBG_ECO_CNTL', 0x80000), ('VPC_DBG_ECO_CNTL', 0), ('UCHE_UNKNOWN_0E12', 1),
    ('RB_RBP_CNTL', 1), ('RB_DBG_ECO_CNTL', 0x04100000), ('SP_NC_MODE_CNTL_2', 0), ('SP_PERFCTR_SHADER_MASK', 0x3F), ('TPL1_UNKNOWN_B605', 0x44),
    ('HLSQ_UNKNOWN_BE00', 0x80), ('HLSQ_UNKNOWN_BE01', 0)): W(r, v)
wfi()
fill(0, 0, N, N, (16, 24, 64, 255))
flush(0x20, 0x4C4C4957); emit('FILL')
# ---- triangles
def tri(ps, vtx, stamp, name):
    event(0x19); event(0x18); event(0x31); wfi()
    p7(0x65, 1); p7(0x1D, 0); p7(0x64, 1)                                               # direct rendering, no binning
    W('SP_GFX_USIZE'); W('TPL1_PS_ROTATION_CNTL'); W('HLSQ_SHARED_CONSTS'); W('SP_UNKNOWN_A9A8'); W('SP_MODE_CNTL', constant_demotion_enable=1, isammode=2)
    W('VFD_MODE_CNTL', vertex=1, instance=1); W('RB_MODE_CNTL', 0x10); W('GRAS_MODE_CNTL', 2)
    for r in ('RB_UNKNOWN_8818', 'RB_UNKNOWN_8819', 'RB_UNKNOWN_881A', 'RB_UNKNOWN_881B', 'RB_UNKNOWN_881C', 'RB_UNKNOWN_881D', 'RB_UNKNOWN_881E', 'RB_UNKNOWN_88F0',
        'VPC_REPLACE_MODE_CNTL', 'VPC_ROTATION_CNTL', 'TPL1_PS_SWIZZLE_CNTL', 'GRAS_SC_SCREEN_SCISSOR_CNTL', 'GRAS_SU_CONSERVATIVE_RAS_CNTL', 'PC_DGEN_SU_CONSERVATIVE_RAS_CNTL',
        'VPC_UNKNOWN_9210', 'VPC_UNKNOWN_9211', 'VPC_LB_MODE_CNTL', 'PC_CONTEXT_SWITCH_GFX_PREEMPTION_MODE', 'VFD_RENDER_MODE', 'RB_ALPHA_TEST_CNTL'): W(r)
    W('VPC_SO_OVERRIDE', disable=1); W('TPL1_MODE_CNTL', isammode=2, nearestmipsnap=1, destdatatypeoverride=1)
    W('GRAS_SC_WINDOW_SCISSOR_TL'); W('GRAS_SC_WINDOW_SCISSOR_BR', x=N - 1, y=N - 1)
    for r in ('RB_WINDOW_OFFSET', 'TPL1_WINDOW_OFFSET', 'SP_WINDOW_OFFSET'): W(r)
    W('GRAS_SC_BIN_CNTL', buffers_location=3); W('RB_CNTL', buffers_location=3); W('RB_RENDER_CNTL', ccusinglecachelinesize=2)
    W('SP_UPDATE_CNTL', vs_state=1, hs_state=1, ds_state=1, gs_state=1, fs_state=1, gfx_uav=1, gfx_shared_const=1, cs_bindless=31, gfx_bindless=31)
    for s in ('VS', 'PS'): W('SP_%s_CONST_CONFIG' % s, constlen=8, enabled=1); W('SP_%s_CONFIG' % s, enabled=1)
    for s in ('HS', 'DS', 'GS'): W('SP_%s_CONST_CONFIG' % s); W('SP_%s_CONFIG' % s)
    W('SP_VS_CNTL_0', fullregfootprint=1, mergedregs=1); W('SP_PS_CNTL_0', fullregfootprint=1, inoutregoverlap=1, mergedregs=1)
    for s, a in (('VS', SH), ('PS', ps)):
        W('SP_%s_INSTR_SIZE' % s, 1); W('SP_%s_PROGRAM_COUNTER_OFFSET' % s); W64('SP_%s_BASE' % s, a)
        W('SP_%s_PVT_MEM_PARAM' % s); W64('SP_%s_PVT_MEM_BASE' % s, 0); W('SP_%s_PVT_MEM_SIZE' % s); W('SP_%s_PVT_MEM_STACK_OFFSET' % s)
    W('PC_CNTL'); W('VPC_SO_CNTL')
    for i in range(8): W('VPC_VARYING_INTERP_MODE[%d].MODE' % i); W('VPC_VARYING_REPLACE_MODE[%d].MODE' % i)
    W('SP_VS_OUTPUT[0].REG', a_regid=0, a_compmask=15); W('SP_VS_VPC_DEST[0].REG'); W('SP_VS_OUTPUT_CNTL', out=1)
    W('VPC_VS_CNTL', stride_in_vpc=4, positionloc=0, psizeloc=255); W('PC_VS_CNTL', stride_in_vpc=4)
    for r in ('VPC_VS_CLIP_CULL_CNTL', 'VPC_VS_CLIP_CULL_CNTL_V2'): W(r, clip_dist_03_loc=255, clip_dist_47_loc=255)
    for r in ('VPC_VS_SIV_CNTL', 'VPC_VS_SIV_CNTL_V2'): W(r, layerloc=255, viewloc=255)
    W('GRAS_CL_VS_CLIP_CULL_DISTANCE'); W('GRAS_SU_VS_SIV_CNTL')
    for r in ('PC_STEREO_RENDERING_CNTL', 'VFD_STEREO_RENDERING_CNTL'): W(r, disablemultipos=1, views=1)
    W('VFD_CNTL_0', fetch_cnt=1, decode_cnt=1)
    for i, v in ((1, 0xFCFCFCFC), (2, 0xFCFC), (3, 0xFCFCFCFC), (4, 0xFC), (5, 0xFCFC), (6, 0)): W('VFD_CNTL_%d' % i, v)
    W64('VFD_VERTEX_BUFFER[0].BASE', vtx); W('VFD_VERTEX_BUFFER[0].SIZE', 48); W('VFD_VERTEX_BUFFER[0].STRIDE', 16)
    W('VFD_FETCH_INSTR[0].INSTR', idx=0, format=0x82, unk30=1, float=1); W('VFD_FETCH_INSTR[0].STEP_RATE', 1); W('VFD_DEST_CNTL[0].INSTR', writemask=15, regid=0)
    W('VFD_INDEX_OFFSET'); W('VFD_INSTANCE_START_OFFSET')
    W('PC_PS_CNTL'); W('SP_PS_INITIAL_TEX_LOAD_CNTL', ij_write_disable=1); W('SP_LB_PARAM_LIMIT', primallocthreshold=7)
    for i, v in ((0, 0xFCFCFCFC), (1, 0xFCFCFCFC), (2, 0xFCFCFCFC), (3, 0xFCFC)): W('SP_REG_PROG_ID_%d' % i, v)
    for r in ('SP_PS_WAVE_CNTL', 'GRAS_CL_INTERP_CNTL', 'RB_INTERP_CNTL', 'RB_PS_INPUT_CNTL', 'RB_PS_SAMPLEFREQ_CNTL', 'GRAS_LRZ_PS_INPUT_CNTL', 'GRAS_LRZ_PS_SAMPLEFREQ_CNTL'): W(r)
    for i in range(4): W('VPC_VARYING_LM_TRANSFER_CNTL[%d].DISABLE' % i, 0xFFFFFFFF)
    W('VPC_PS_CNTL', primidloc=255, viewidloc=255)
    W('SP_PS_OUTPUT_CNTL', depth_regid=252, sampmask_regid=252, stencilref_regid=252); W('SP_PS_OUTPUT[0].REG'); W('SP_PS_OUTPUT_MASK', rt0=15); W('RB_PS_OUTPUT_CNTL'); W('RB_PS_OUTPUT_MASK', rt0=15)
    W('GRAS_CL_CNTL', clip_disable=1, vp_clip_code_ignore=1, vp_xform_disable=1, persp_division_disable=1); W('GRAS_SU_CNTL')
    W('VPC_RAST_CNTL', mode=3); W('PC_DGEN_RAST_CNTL', mode=3); W('VPC_RAST_STREAM_CNTL'); W('PC_RAST_STREAM_CNTL')
    for r in ('GRAS_SC_VIEWPORT_SCISSOR', 'GRAS_SC_SCREEN_SCISSOR'): W(r + '[0].TL'); W(r + '[0].BR', x=0x7FFF, y=0x7FFF)
    for r in ('TPL1', 'GRAS_SC', 'RB'): W(r + '_RAS_MSAA_CNTL'); W(r + '_DEST_MSAA_CNTL', msaa_disable=1)
    for r in ('GRAS_SC_MSAA_SAMPLE_POS_CNTL', 'RB_MSAA_SAMPLE_POS_CNTL', 'TPL1_MSAA_SAMPLE_POS_CNTL'): W(r)
    W('SP_PS_MRT_CNTL', mrt=1); W('RB_PS_MRT_CNTL', mrt=1); W('SP_BLEND_CNTL'); W('RB_BLEND_CNTL', sample_mask=0xFFFF)
    for r in ('RB_DEPTH_PLANE_CNTL', 'RB_DEPTH_CNTL', 'GRAS_SU_DEPTH_CNTL', 'GRAS_SU_DEPTH_PLANE_CNTL', 'RB_STENCIL_CNTL', 'GRAS_SU_STENCIL_CNTL', 'RB_STENCIL_MASK', 'RB_STENCIL_WRITE_MASK',
        'RB_STENCIL_REF_CNTL', 'RB_SRGB_CNTL', 'SP_SRGB_CNTL', 'GRAS_LRZ_CNTL', 'RB_LRZ_CNTL', 'RB_DITHER_CNTL', 'RB_DEPTH_BUFFER_INFO', 'RB_STENCIL_BUFFER_INFO'): W(r)
    W('GRAS_SC_CNTL', ccusinglecachelinesize=2); W('RB_SAMPLE_COUNTER_CNTL', disable=1)
    W('SP_PS_MRT[0].REG', color_format=RGBA8); W('RB_MRT[0].CONTROL', component_enable=15); W('RB_MRT[0].BLEND_CONTROL')
    W('RB_MRT[0].BUF_INFO', color_format=RGBA8); W('RB_MRT[0].PITCH', N * 4 >> 6); W('RB_MRT[0].ARRAY_PITCH', N * N * 4 >> 6); W64('RB_MRT[0].BASE', IMG); W('RB_MRT[0].BASE_GMEM')
    p7(0x38, 4 | 2 << 6, 1, 3)                                                          # CP_DRAW_INDX_OFFSET: triangle list, 3 vertices
    flush(0x40, stamp); emit(name)
tri(SH + 0x100, SH + 0x300, 0x4A4F5254, 'TRI1'); tri(SH + 0x200, SH + 0x340, 0x4A4F5255, 'TRI2')
f = lambda x: struct.unpack('<I', struct.pack('<f', x))[0]
out = [0, 0x03000000]; emit('VS')                                                   # end (the position is already in r0)
for name, rgba in (('PS1', (0.0, 1.0, 0.0, 1.0)), ('PS2', (1.0, 128 / 255, 0.0, 1.0))):
    for i, c in enumerate(rgba): out += [f(c), 0x20444000 | i]                      # mov.f32f32 r0.[xyzw], (constant)
    out += [0, 0, 0, 0x03000000]; emit(name)
k = open(sys.argv[2]).read(); k = k[k.index('a630_protect_regs[]'):]; k = k[:k.index('};')]
for kind, r, n in re.findall(r'A6XX_PROTECT_(RDONLY|NORDWR)\((\w+), (\w+)\)', k): out.append((kind == 'NORDWR') << 31 | (int(n, 16) & 0x3FFF) << 18 | int(r, 16))
assert len(out) == 32; emit('PROTECT')
