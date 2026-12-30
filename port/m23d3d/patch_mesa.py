#!/usr/bin/env python3
"""Prepares mesa-26.0.8 for the M23: freedreno for Windows through shim/. Usage: patch_mesa.py <mesa> <port/m23d3d>. Safe to run again."""
import sys, shutil, pathlib
M, D = map(pathlib.Path, sys.argv[1:3])
def ed(p, *rs):
    f = M / p; t = f.read_text()
    for a, b in rs:
        if b in t: continue
        assert t.count(a) == 1, (p, t.count(a), a)
        t = t.replace(a, b)
    f.write_text(t)
def prepend(p, s):
    f = M / p; t = f.read_text()
    if not t.startswith(s): f.write_text(s + t)
shutil.copytree(D / 'shim', M / 'src/freedreno/m23shim', dirs_exist_ok=True)
ed('src/freedreno/meson.build',
   ("inc_freedreno = include_directories(['.',", "inc_freedreno = include_directories(['.', './m23shim',"),
   ("subdir('fdl')\n\nif system_has_kms_drm\n  subdir('drm')", "subdir('fdl')\n\nif true\n  subdir('drm')"))
ed('src/util/os_mman.h', ("#if DETECT_OS_POSIX\n#  include <sys/mman.h>", "#if DETECT_OS_POSIX || DETECT_OS_WINDOWS\n#  include <sys/mman.h>"),
   ("   static_assert(LARGE_OFF_T % 2147483629 == 721 &&\n                 LARGE_OFF_T % 2147483647 == 1, \"\");", "   /* M23: off_t is 32 bits here and is not used */"),
   ("#define LARGE_OFF_T ((", "#define LARGE_OFF_T_UNUSED (("))

prepend('src/freedreno/common/freedreno_common.h', "#ifdef __cplusplus\n#include <type_traits>\n#endif\n")
prepend('src/freedreno/ir3/ir3_shader.c', '#include "m23_posix.h"\n')
prepend('src/freedreno/ir3/ir3_parser_support.c', '#include <pthread.h>\n')
ed('src/freedreno/ir3/ir3_lexer.l', ('static size_t yy_input(char *buf, size_t max_size)', '#include "m23_posix.h"\nstatic size_t yy_input(char *buf, size_t max_size)'))
ed('src/freedreno/ir3/ir3_disk_cache.c', ("   if (ir3_shader_debug & IR3_DBG_NOCACHE)\n      return;\n\n   const char *renderer", "   return;   /* M23: no build id in a DLL, so no shader cache on disk */\n#if 0\n   const char *renderer"),
   ("   compiler->disk_cache = disk_cache_create(renderer, timestamp, driver_flags);\n}", "   compiler->disk_cache = disk_cache_create(renderer, timestamp, driver_flags);\n#endif\n}"))
ed('src/gallium/auxiliary/renderonly/renderonly.h', ("   handle->handle = scanout->handle;", "   handle->handle = (void *)(uintptr_t)scanout->handle;"))
ed('src/gallium/drivers/freedreno/ir3/ir3_gallium.c', ("unsigned num_threads = sysconf(_SC_NPROCESSORS_ONLN) / 2;", "unsigned num_threads = 4;"))
S = 'src/gallium/drivers/freedreno/freedreno_screen.c'
ed(S, ("      return fd_bo_get_name(bo, &whandle->handle) == 0;", "      return false; /* M23: names are a Linux thing */"), ("whandle->handle = handle;", "whandle->handle = (void *)(uintptr_t)handle;"), ("whandle->handle = fd;", "whandle->handle = (void *)(intptr_t)fd;"),
   ("fd_bo_from_name(screen->dev, whandle->handle)", "fd_bo_from_name(screen->dev, (uint32_t)(uintptr_t)whandle->handle)"), ("fd_bo_from_handle(screen->dev, whandle->handle, 0)", "fd_bo_from_handle(screen->dev, (uint32_t)(uintptr_t)whandle->handle, 0)"),
   ("fd_bo_from_dmabuf(screen->dev, whandle->handle)", "fd_bo_from_dmabuf(screen->dev, (int)(intptr_t)whandle->handle)"))
ed('src/gallium/drivers/freedreno/freedreno_resource.c', ("close(handle.handle);", "close((int)(intptr_t)handle.handle);"))
(M / 'src/freedreno/perfcntrs/freedreno_dt.c').write_text('#include "freedreno_dt.h"\n/* M23: no device tree under Windows */\nbool fd_dt_find_freqs(uint32_t *a, uint32_t *b) { return false; }\nvoid *fd_dt_find_io(void) { return 0; }\n')

# the Windows side: m23drm.c instead of libdrm, and freedreno as the first choice of the Direct3D library
shutil.copy(D / 'm23drm.c', M / 'src/freedreno/drm/m23drm.c'); shutil.copy(D / 'm23_fake.c', M / 'src/freedreno/drm/m23_fake.c'); shutil.copy(D.parent / 'm23wddm/umd.h', M / 'src/freedreno/m23shim/m23_umd.h')
ed('src/freedreno/drm/meson.build', ("libfreedreno_drm_flags = []\nlibfreedreno_drm_includes = [\n", "libfreedreno_drm_flags = []\nlibfreedreno_drm_files += files('m23drm.c')\nif host_machine.cpu_family() == 'x86_64'\n  libfreedreno_drm_flags += '-DM23_FAKE'\n  libfreedreno_drm_files += files('m23_fake.c')\nendif\nlibfreedreno_drm_includes = [\n  include_directories('../../../include/winddk'),\n"))
ed('src/gallium/drivers/freedreno/freedreno_screen.c', ('"FD_MESA_DEBUG", fd_debug_options, 0)', '"FD_MESA_DEBUG", fd_debug_options, FD_DBG_SYSMEM | FD_DBG_NOUBWC | FD_DBG_NOLRZ)'))
G = 'src/gallium/targets/d3d10umd/'
ed(G + 'meson.build', ("dep_ws2_32, idep_nir, driver_swrast, idep_mesautil", "dep_ws2_32, idep_nir, driver_swrast, driver_freedreno, idep_mesautil"), ("  include_directories : [\n    inc_include,", "  include_directories : [\n    inc_freedreno, inc_include,"))
ORIG = M / (G + 'd3d10_gdi.c.orig')
if not ORIG.exists(): shutil.copy(M / (G + 'd3d10_gdi.c'), ORIG)
shutil.copy(ORIG, M / (G + 'd3d10_gdi.c'))
ed(G + 'd3d10_gdi.c', ('struct pipe_screen *\nd3d10_create_screen(void)\n{\n', """#include <fcntl.h>
#include <io.h>
#include "util/driconf.h"
#include "util/xmlconfig.h"
#include "pipe/p_screen.h"
int m23_open (void);
void glsl_type_singleton_init_or_ref (void);
struct pipe_screen *fd_screen_create(int fd, const struct pipe_screen_config *config, struct renderonly *ro);
static struct pipe_screen *m23_screen (void)
{
   static const driOptionDescription opt[] = {
#include "gallium/drivers/freedreno/driinfo_freedreno.h"
   };
   static driOptionCache info, cache; static int parsed; struct pipe_screen_config c = { 0 }; int fd; struct pipe_screen *s;
   if (!m23_open () || (fd = _open ("NUL", _O_RDWR)) < 0) return NULL;
   if (!parsed) { glsl_type_singleton_init_or_ref (); driParseOptionInfo (&info, opt, ARRAY_SIZE (opt)); driParseConfigFiles (&cache, &info, 0, "msm", NULL, NULL, NULL, 0, NULL, 0); parsed = 1; }
   c.options = &cache; c.options_info = &info; s = fd_screen_create (fd, &c, NULL); _close (fd);
   return s;
}
struct pipe_screen *
d3d10_create_screen(void)
{
   { struct pipe_screen *s = m23_screen (); if (s) return s; }     /* no card, or one that is not up yet */
#ifdef __aarch64__
   return NULL;          /* on the phone Windows' own software renderer is far better than ours: let the program use that */
#endif
"""))

ed(G + 'd3d10.def.in', ('OpenAdapter10_2@4\n', 'OpenAdapter10_2@4\nm23_status@4\n'))
ed(G + 'meson.build', ("  name_prefix: '',\n", "  link_args : ['-l:libwinpthread.a', '-ladvapi32'],\n  name_prefix: '',\n"))
# long is 32 bits on Windows
ed('src/freedreno/drm/freedreno_priv.h', ("((void *)(unsigned long)(x))", "((void *)(uintptr_t)(x))"), ("((uint64_t)(unsigned long)(x))", "((uint64_t)(uintptr_t)(x))"))
# empty vertex buffer slots point at plain memory; the Adreno driver only takes buffers of the card, so give it one with zeros
U = 'src/gallium/frontends/d3d10umd/'
ed(U + 'State.h', ("   struct pipe_vertex_buffer vertex_buffers[PIPE_MAX_ATTRIBS];\n", "   struct pipe_vertex_buffer vertex_buffers[PIPE_MAX_ATTRIBS];\n   struct pipe_resource *m23_zeros;\n"))
ed(U + 'Draw.cpp', ("      cso_set_vertex_buffers(pDevice->cso, PIPE_MAX_ATTRIBS, pDevice->vertex_buffers);\n", """      struct pipe_vertex_buffer vb[PIPE_MAX_ATTRIBS];
      if (!pDevice->m23_zeros) {
         static const float zeros[4] = { 0 };
         pDevice->m23_zeros = pipe_buffer_create_with_data(pDevice->pipe, PIPE_BIND_VERTEX_BUFFER, PIPE_USAGE_DEFAULT, sizeof zeros, zeros);
      }
      memcpy(vb, pDevice->vertex_buffers, sizeof vb);
      for (unsigned i = 0; i < PIPE_MAX_ATTRIBS; i++) {
         if (vb[i].is_user_buffer) {
            vb[i].is_user_buffer = false;
            vb[i].buffer_offset = 0;
            vb[i].buffer.resource = pDevice->m23_zeros;
         }
      }
      cso_set_vertex_buffers(pDevice->cso, PIPE_MAX_ATTRIBS, vb);
"""))
ed(U + 'Device.cpp', ("   pipe->destroy(pipe);", "   pipe_resource_reference(&pDevice->m23_zeros, NULL);\n   pipe->destroy(pipe);"))
# D3D10 leaves the depth test on even without a depth buffer; the Adreno driver expects the frontend to switch it off then
ed(U + 'State.h', ("   struct pipe_resource *m23_zeros;\n", "   struct pipe_resource *m23_zeros;\n   void *m23_dsa, *m23_nodsa, *m23_dsa_bound;   /* wanted, all off, in use */\n"))
ed(U + 'OutputMerger.cpp', ("   pipe->bind_depth_stencil_alpha_state(pipe, state);\n   pipe->set_stencil_ref", "   CastDevice(hDevice)->m23_dsa = state;          /* bound by ResolveState */\n   CastDevice(hDevice)->m23_dsa_bound = NULL;\n   pipe->set_stencil_ref"))
ed(U + 'Draw.cpp', ("   update_velems(pDevice);\n\n   if (pDevice->vbuffers", """   {
      struct pipe_context *pipe = pDevice->pipe;
      if (!pDevice->m23_nodsa) {
         struct pipe_depth_stencil_alpha_state off;
         memset(&off, 0, sizeof off);
         pDevice->m23_nodsa = pipe->create_depth_stencil_alpha_state(pipe, &off);
      }
      void *dsa = pDevice->fb.zsbuf.texture && pDevice->m23_dsa ? pDevice->m23_dsa : pDevice->m23_nodsa;
      if (dsa != pDevice->m23_dsa_bound) {
         pipe->bind_depth_stencil_alpha_state(pipe, dsa);
         pDevice->m23_dsa_bound = dsa;
      }
   }
   update_velems(pDevice);

   if (pDevice->vbuffers"""))
ed(U + 'Device.cpp', ("   pipe_resource_reference(&pDevice->m23_zeros, NULL);\n", "   pipe_resource_reference(&pDevice->m23_zeros, NULL);\n   pipe->bind_depth_stencil_alpha_state(pipe, NULL);\n   if (pDevice->m23_nodsa)\n      pipe->delete_depth_stencil_alpha_state(pipe, pDevice->m23_nodsa);\n"))
# tgsi_to_nir knows only the old texture instructions, where texture and sampler share one number; Direct3D 10 pairs them freely (SAMPLE*)
ed('src/gallium/frontends/d3d10umd/Debug.cpp', ('__asm("int3");', '__builtin_debugtrap();'))     # x86 only instruction
T = 'src/gallium/auxiliary/nir/tgsi_to_nir.c'
ed(T, ("   nir_alu_type *samp_types;\n", "   nir_alu_type *samp_types;\n   unsigned *samp_targets;\n"),
   ("         c->samp_types[decl->Range.First + i] = type;\n", "         c->samp_types[decl->Range.First + i] = type;\n         c->samp_targets[decl->Range.First + i] = sview->Resource;\n"),
   ("   c->samp_types = rzalloc_array(c, nir_alu_type, c->num_samp_types);\n", "   c->samp_types = rzalloc_array(c, nir_alu_type, c->num_samp_types);\n   c->samp_targets = rzalloc_array(c, unsigned, c->num_samp_types);\n"),
   ("   } else if (tgsi_src->File == TGSI_FILE_SAMPLER ||\n", "   } else if (tgsi_src->File == TGSI_FILE_SAMPLER ||\n              tgsi_src->File == TGSI_FILE_SAMPLER_VIEW ||\n"),
   ("   case TGSI_OPCODE_LOAD:\n   case TGSI_OPCODE_STORE:\n      dst = ttn_mem", "   case TGSI_OPCODE_SAMPLE:\n   case TGSI_OPCODE_SAMPLE_I:\n   case TGSI_OPCODE_SAMPLE_B:\n   case TGSI_OPCODE_SAMPLE_C:\n   case TGSI_OPCODE_SAMPLE_C_LZ:\n   case TGSI_OPCODE_SAMPLE_D:\n   case TGSI_OPCODE_SAMPLE_L:\n   case TGSI_OPCODE_SVIEWINFO:\n      dst = ttn_sample(c, src);\n      break;\n\n   case TGSI_OPCODE_LOAD:\n   case TGSI_OPCODE_STORE:\n      dst = ttn_mem"),
   ("static nir_def *\nttn_txq(struct ttn_compile *c, nir_def **src)\n", """/* SAMPLE*: source 1 is the texture view (its swizzle applies to the result), source 2 the sampler */
static nir_def *
ttn_sample(struct ttn_compile *c, nir_def **src)
{
   nir_builder *b = &c->build;
   struct tgsi_full_instruction *in = &c->token->FullInstruction;
   unsigned op = in->Instruction.Opcode, view = in->Src[1].Register.Index, n = 0;
   struct tgsi_src_register *vr = &in->Src[1].Register;
   nir_tex_instr *t = nir_tex_instr_create(b->shader, 6);

   assert(view < c->num_samp_types);
   get_texture_info(c->samp_targets[view], &t->sampler_dim, &t->is_shadow, &t->is_array);
   t->is_shadow = op == TGSI_OPCODE_SAMPLE_C || op == TGSI_OPCODE_SAMPLE_C_LZ;
   t->is_new_style_shadow = t->is_shadow;
   t->can_speculate = true;
   t->texture_index = view;
   t->dest_type = c->samp_types[view];
   t->coord_components = glsl_get_sampler_dim_coordinate_components(t->sampler_dim) + t->is_array;
   BITSET_SET(b->shader->info.textures_used, view);

   bool ms = t->sampler_dim == GLSL_SAMPLER_DIM_MS, buf = t->sampler_dim == GLSL_SAMPLER_DIM_BUF;
   switch (op) {
   case TGSI_OPCODE_SAMPLE_I: t->op = ms ? nir_texop_txf_ms : nir_texop_txf; break;
   case TGSI_OPCODE_SAMPLE_B: t->op = nir_texop_txb; break;
   case TGSI_OPCODE_SAMPLE_D: t->op = nir_texop_txd; break;
   case TGSI_OPCODE_SAMPLE_L:
   case TGSI_OPCODE_SAMPLE_C_LZ: t->op = nir_texop_txl; break;
   case TGSI_OPCODE_SVIEWINFO: t->op = nir_texop_txs; t->dest_type = nir_type_uint32; t->coord_components = 0; break;
   default: t->op = nir_texop_tex; break;
   }

#define SRC(type, def) do { nir_def *d_ = (def); t->src[n].src_type = (type); \\
      t->src[n] = nir_tex_src_for_ssa((type), nir_trim_vector(b, d_, nir_tex_instr_src_size(t, n))); n++; } while (0)
   if (op == TGSI_OPCODE_SVIEWINFO) {
      if (!ms && !buf)
         SRC(nir_tex_src_lod, ttn_channel(b, src[0], X));
   } else {
      SRC(nir_tex_src_coord, src[0]);
      if (op == TGSI_OPCODE_SAMPLE_I) {
         BITSET_SET(b->shader->info.textures_used_by_txf, view);
#if defined(__x86_64__)
         t->sampler_index = view;   /* PC check only: nir_to_tgsi has one number for texture and sampler; ir3 looks at texture_index */
#endif
         if (ms)
            SRC(nir_tex_src_ms_index, nir_imm_int(b, 0));
         else if (!buf)
            SRC(nir_tex_src_lod, ttn_channel(b, src[0], W));
      } else {
         t->sampler_index = in->Src[2].Register.Index;
         BITSET_SET(b->shader->info.samplers_used, t->sampler_index);
      }
      if (t->is_shadow)
         SRC(nir_tex_src_comparator, ttn_channel(b, src[3], X));
      if (op == TGSI_OPCODE_SAMPLE_C_LZ)
         SRC(nir_tex_src_lod, nir_imm_float(b, 0.0f));
      if (op == TGSI_OPCODE_SAMPLE_L)
         SRC(nir_tex_src_lod, ttn_channel(b, src[3], X));
      if (op == TGSI_OPCODE_SAMPLE_B)
         SRC(nir_tex_src_bias, ttn_channel(b, src[3], X));
      if (op == TGSI_OPCODE_SAMPLE_D) {
         SRC(nir_tex_src_ddx, src[3]);
         SRC(nir_tex_src_ddy, src[4]);
      }
      if (in->Texture.NumOffsets) {
         const struct tgsi_texture_offset *o = &in->TexOffsets[0];
         const unsigned sw[4] = { o->SwizzleX, o->SwizzleY, o->SwizzleZ, o->SwizzleZ };
         SRC(nir_tex_src_offset, nir_swizzle(b, c->imm_defs[o->Index], sw, 4));
      }
   }
#undef SRC
   t->num_srcs = n;
   nir_def_init(&t->instr, &t->def, nir_tex_instr_dest_size(t), 32);
   nir_builder_instr_insert(b, &t->instr);

   nir_def *r = t->def.num_components == 1 && op != TGSI_OPCODE_SVIEWINFO ? nir_replicate(b, &t->def, 4) : nir_pad_vector_imm_int(b, &t->def, 0, 4);
   if (op == TGSI_OPCODE_SVIEWINFO && !ms && !buf) {
      nir_tex_instr *q = nir_tex_instr_create(b->shader, 0);
      q->op = nir_texop_query_levels;
      q->dest_type = nir_type_uint32;
      q->can_speculate = true;
      q->texture_index = view;
      q->sampler_dim = t->sampler_dim;
      q->is_array = t->is_array;
      nir_def_init(&q->instr, &q->def, 1, 32);
      nir_builder_instr_insert(b, &q->instr);
      r = nir_vector_insert_imm(b, r, &q->def, 3);
   }
   const unsigned sw[4] = { vr->SwizzleX, vr->SwizzleY, vr->SwizzleZ, vr->SwizzleW };
   return nir_swizzle(b, r, sw, 4);
}

static nir_def *
ttn_txq(struct ttn_compile *c, nir_def **src)
"""))
# freedreno keeps 32 texture slots per stage (PIPE_MAX_SAMPLERS), the frontend always binds 128
p = M / (U + 'State.h'); t = p.read_text()
if 'M23_VIEWS' not in t: p.write_text(t.replace('struct Device\n{', '#define M23_VIEWS PIPE_MAX_SAMPLERS\nstruct Device\n{', 1))
assert 'M23_VIEWS' in p.read_text()
for f in ('Shader.cpp', 'Device.cpp'):
    p = M / (U + f); t = p.read_text(); p.write_text(t.replace('PIPE_MAX_SHADER_SAMPLER_VIEWS', 'M23_VIEWS'))
# PC check only (M23_RT=1): the processor draws shaders that went through tgsi_to_nir first, so its picture tells whether that translation is right
ed('src/gallium/drivers/softpipe/sp_state_shader.c', ('#include "nir/nir_to_tgsi.h"\n', '#include "nir/nir_to_tgsi.h"\n#if defined(__x86_64__)\n#include <stdlib.h>\n#include "nir/tgsi_to_nir.h"\nvoid glsl_type_singleton_init_or_ref(void);\n#endif\n'),
   ("      shader->tokens = tgsi_dup_tokens(templ->tokens);\n   }\n", "      shader->tokens = tgsi_dup_tokens(templ->tokens);\n#if defined(__x86_64__)\n      if (getenv(\"M23_RT\")) {\n         glsl_type_singleton_init_or_ref();\n         shader->tokens = nir_to_tgsi(tgsi_to_nir(templ->tokens, pipe->screen, false), pipe->screen);\n      }\n#endif\n   }\n"))
# in OpenGL constant buffer 0 is copied into the commands; in Direct3D it is a buffer like the others and must be sent again when its memory changes
ed('src/gallium/drivers/freedreno/freedreno_resource.c', ("         for (unsigned i = 1; i < num_ubos; i++) {\n            if (cb->cb[i].buffer == prsc) {", "         for (unsigned i = 0; i < num_ubos; i++) {\n            if (cb->cb[i].buffer == prsc) {"))
# showing a picture in a window: read it back and hand it to GDI, for every driver (the screen belongs to another card, so the Adreno cannot scan out)
ed(G + 'd3d10_gdi.c', ("struct pipe_screen *\nd3d10_create_screen(void)\n{\n   { struct pipe_screen", """#include "pipe/p_context.h"
#include "pipe/p_state.h"
#include "util/format/u_format.h"
#include "util/u_inlines.h"
#include <stdio.h>
#include <stdlib.h>
/* The card's memory is not cached by the processor: every read goes to RAM and one core waits for each. Wide loads and four threads at once hide most of that. */
#ifdef __aarch64__
#include <arm_neon.h>
#endif
struct m23_part { const uint8_t *src; uint8_t *dst; size_t sstride, dstride; unsigned w, y0, y1; int swap; };
static void m23_rows (const struct m23_part *p)
{
   for (unsigned y = p->y0; y < p->y1; y++) {
      const uint32_t *restrict s = (const uint32_t *)(p->src + y * p->sstride); uint32_t *restrict d = (uint32_t *)(p->dst + y * p->dstride); unsigned x = 0;
#ifdef __aarch64__
      static const uint8_t order[16] = { 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15 }; const uint8x16_t o = vld1q_u8 (order);
      for (; x + 16 <= p->w; x += 16) {
         uint8x16x4_t v = vld1q_u8_x4 ((const uint8_t *)(s + x));
         if (p->swap) for (int i = 0; i < 4; i++) v.val[i] = vqtbl1q_u8 (v.val[i], o);
         vst1q_u8_x4 ((uint8_t *)(d + x), v);
      }
#endif
      for (; x < p->w; x++) { uint32_t v = s[x]; d[x] = p->swap ? (v & 0xFF00FF00) | ((v & 0xFF) << 16) | ((v >> 16) & 0xFF) : v; }   /* the order GDI likes best */
   }
}
static VOID CALLBACK m23_part_cb (PTP_CALLBACK_INSTANCE i, PVOID p, PTP_WORK w) { (void)i; (void)w; m23_rows (p); }
static void m23_copy (uint8_t *dst, size_t dstride, const uint8_t *src, size_t sstride, unsigned w, unsigned h, int swap)
{
   struct m23_part p[4]; PTP_WORK k[4] = { 0 }; int i;
   for (i = 0; i < 4; i++) { p[i] = (struct m23_part){ src, dst, sstride, dstride, w, h * i / 4, h * (i + 1) / 4, swap }; if (i && (k[i] = CreateThreadpoolWork (m23_part_cb, &p[i], NULL))) SubmitThreadpoolWork (k[i]); }
   m23_rows (&p[0]);
   for (i = 1; i < 4; i++) if (k[i]) { WaitForThreadpoolWorkCallbacks (k[i], FALSE); CloseThreadpoolWork (k[i]); } else m23_rows (&p[i]);
}
static unsigned Shown, Refused; static LONGLONG WaitT, CopyT, GdiT;
static LONGLONG m23_now (void) { LARGE_INTEGER t; QueryPerformanceCounter (&t); return t.QuadPart; }
/* { pictures shown, refused, and in microseconds per picture: waiting for the GPU, copying, GDI } */
void m23_show_status (unsigned o[5]);
void m23_show_status (unsigned o[5])
{
   LARGE_INTEGER f; unsigned n = Shown ? Shown : 1; QueryPerformanceFrequency (&f);
   o[0] = Shown; o[1] = Refused; o[2] = (unsigned)(WaitT * 1000000 / f.QuadPart / n); o[3] = (unsigned)(CopyT * 1000000 / f.QuadPart / n); o[4] = (unsigned)(GdiT * 1000000 / f.QuadPart / n);
}
long m23_show (struct pipe_context *pipe, struct pipe_resource *res, void *ctx);
long m23_show (struct pipe_context *pipe, struct pipe_resource *res, void *ctx)
{
   static CRITICAL_SECTION cs; static LONG made; static void *buf; static size_t size;
   struct { BITMAPINFOHEADER h; DWORD unused; } bi; int swap; struct pipe_transfer *tr; struct pipe_box box; const uint8_t *map; HWND wnd; HDC dc; RECT rc; size_t need, row; LONGLONG t0, t1, t2; int ok;
   wnd = ctx ? ((D3DKMT_PRESENT *)ctx)->hWindow : NULL;
   if (getenv ("M23_LOG") && !Shown && !Refused) fprintf (stderr, "m23show: okno %p format %s %ux%u\\n", (void *)wnd, util_format_name (res->format), res->width0, res->height0);
   if (!wnd || !IsWindow (wnd)) {
      if (getenv ("M23_LOG") && !Refused && ctx) { for (int i = 0; i < 24; i++) fprintf (stderr, "%08x ", ((unsigned *)ctx)[i]); fputs ("\\n", stderr); }
      Refused++; return S_OK;
   }
   memset (&bi, 0, sizeof bi);
   switch (res->format) {
   case PIPE_FORMAT_R8G8B8A8_UNORM: case PIPE_FORMAT_R8G8B8X8_UNORM: case PIPE_FORMAT_R8G8B8A8_SRGB: case PIPE_FORMAT_R8G8B8X8_SRGB: swap = 1; break;
   case PIPE_FORMAT_B8G8R8A8_UNORM: case PIPE_FORMAT_B8G8R8X8_UNORM: case PIPE_FORMAT_B8G8R8A8_SRGB: case PIPE_FORMAT_B8G8R8X8_SRGB: swap = 0; break;
   default: Refused++; return DXGI_ERROR_UNSUPPORTED;
   }
   if (InterlockedCompareExchange (&made, 1, 0) == 0) { InitializeCriticalSection (&cs); made = 2; }
   while (made != 2) Sleep (0);
   t0 = m23_now ();
   u_box_2d (0, 0, res->width0, res->height0, &box);
   map = pipe->texture_map (pipe, res, 0, PIPE_MAP_READ, &box, &tr);
   if (!map) { Refused++; return E_FAIL; }
   t1 = m23_now ();
   EnterCriticalSection (&cs);
   row = (size_t)res->width0 * 4; need = row * res->height0;
   if (need > size) { free (buf); buf = malloc (need); size = buf ? need : 0; }
   if (buf) m23_copy (buf, row, map, tr->stride, res->width0, res->height0, swap);
   pipe->texture_unmap (pipe, tr);
   t2 = m23_now ();
   ok = 0;
   if (buf && GetClientRect (wnd, &rc) && (dc = GetDC (wnd))) {
      bi.h.biSize = sizeof bi.h; bi.h.biWidth = res->width0; bi.h.biHeight = -(LONG)res->height0; bi.h.biPlanes = 1; bi.h.biBitCount = 32; bi.h.biCompression = BI_RGB;
      if (rc.right == (LONG)res->width0 && rc.bottom == (LONG)res->height0) ok = SetDIBitsToDevice (dc, 0, 0, rc.right, rc.bottom, 0, 0, 0, res->height0, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS) > 0;
      else ok = StretchDIBits (dc, 0, 0, rc.right, rc.bottom, 0, 0, res->width0, res->height0, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY) > 0;
      ReleaseDC (wnd, dc);
   }
   LeaveCriticalSection (&cs);
   if (ok) { Shown++; WaitT += t1 - t0; CopyT += t2 - t1; GdiT += m23_now () - t2; } else Refused++;
   return S_OK;
}
struct pipe_screen *
d3d10_create_screen(void)
{
   { struct pipe_screen"""))
ed(U + 'DxgiFns.cpp', ("HRESULT APIENTRY\n_Present(", 'extern "C" long m23_show (struct pipe_context *pipe, struct pipe_resource *res, void *ctx);\nHRESULT APIENTRY\n_Present('),
   ("""   device->pipe->screen->flush_frontbuffer(device->pipe->screen, device->pipe, 
      pSrcResource->resource, 0, 0, pPresentData->pDXGIContext, 0, NULL);

   return S_OK;""", "   return m23_show(device->pipe, pSrcResource->resource, pPresentData->pDXGIContext);"),
   ("_Blt(DXGI_DDI_ARG_BLT *Blt)\n{\n   LOG_UNSUPPORTED_ENTRYPOINT();\n", """_Blt(DXGI_DDI_ARG_BLT *Blt)
{
   LOG_ENTRYPOINT();

   struct pipe_context *pipe = CastDevice(Blt->hDevice)->pipe;
   struct pipe_resource *src = CastPipeResource(Blt->hSrcResource), *dst = CastPipeResource(Blt->hDstResource);
   if (!src || !dst)
      return E_INVALIDARG;
   struct pipe_blit_info b;
   memset(&b, 0, sizeof b);
   b.src.resource = src;
   b.src.format = src->format;
   b.src.level = Blt->SrcSubresource % (src->last_level + 1);
   u_box_3d(0, 0, Blt->SrcSubresource / (src->last_level + 1), u_minify(src->width0, b.src.level), u_minify(src->height0, b.src.level), 1, &b.src.box);
   b.dst.resource = dst;
   b.dst.format = dst->format;
   b.dst.level = Blt->DstSubresource % (dst->last_level + 1);
   u_box_3d(Blt->DstLeft, Blt->DstTop, Blt->DstSubresource / (dst->last_level + 1), Blt->DstRight - Blt->DstLeft, Blt->DstBottom - Blt->DstTop, 1, &b.dst.box);
   b.mask = PIPE_MASK_RGBA;
   b.filter = b.src.box.width == b.dst.box.width && b.src.box.height == b.dst.box.height ? PIPE_TEX_FILTER_NEAREST : PIPE_TEX_FILTER_LINEAR;
   pipe->blit(pipe, &b);
"""))
ed(G + 'd3d10.def.in', ('m23_status@4\n', 'm23_status@4\nm23_show_status@4\n'))
# no memory left on the card: say so, instead of failing later in the middle of a drawing
# The card's memory (half of it per program) is taken when a device is made, not when a program only looks at the card.
ed(U + 'Device.cpp', ("   Device *pDevice = CastDevice(pCreateData->hDrvDevice);\n   memset", "   if (!m23_ready())\n      return E_OUTOFMEMORY;\n   if (!pAdapter->screen)\n      pAdapter->screen = d3d10_create_screen();\n   if (!pAdapter->screen)\n      return E_OUTOFMEMORY;\n\n   Device *pDevice = CastDevice(pCreateData->hDrvDevice);\n   memset"), ('#include "State.h"\n', '#include "State.h"\nextern "C" int m23_ready(void);\nextern "C" struct pipe_screen *d3d10_create_screen(void);\n'))
ed(U + 'Adapter.cpp', ("""   pAdaptor->screen = d3d10_create_screen();
   if (!pAdaptor->screen) {
""", """#ifdef __aarch64__
   if (!m23_allowed() || !m23_open()) {      /* not a program the user chose, or no card: Windows' own software renderer is far better than ours */
#else
   if (!m23_allowed()) {
#endif
"""), ("   screen->destroy(screen);\n", "   if (screen)\n      screen->destroy(screen);\n"), ('#include "State.h"\n', '#include "State.h"\nextern "C" int m23_open(void);\nextern "C" int m23_allowed(void);\n'))
