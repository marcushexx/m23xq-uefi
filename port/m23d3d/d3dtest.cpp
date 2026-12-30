#include <string.h>
// Draws one triangle through Windows' own Direct3D 11 runtime at feature level 10.0 and reads it back.
// d3dtest.exe <driver.dll>: uses that file as a software driver; without arguments: the Adreno card, with whatever driver Windows loads for it.
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <stdio.h>
#define N 256
static const char Src[] =
    "struct V { float4 p : SV_Position; float3 c : C; };"
    "V vs (float2 p : P, float3 c : C) { V o; o.p = float4 (p, 0.5, 1); o.c = c; return o; }"
    "float4 ps (V v) : SV_Target { return float4 (v.c, 1); }";
static int Fail (const char *w, HRESULT h) { printf ("%s: %08lx\nM23_D3D_BLAD\n", w, (unsigned long)h); return 1; }
#define C(w, e) do { HRESULT h_ = (e); if (FAILED (h_)) return Fail (w, h_); } while (0)
// texture, depth buffer, index buffer, constants that change per draw, blending; the picture goes to out
static const char Src2[] = "cbuffer C : register(b0) { float4 mv; float4 tint; } Texture2D t : register(t0); SamplerState s : register(s0); struct V { float4 p : SV_Position; float2 u : U; };"
    "V vs (float3 p : P, float2 u : U) { V o; o.p = float4 (p.xy * mv.z + mv.xy, p.z + mv.w, 1); o.u = u; return o; } float4 ps (V v) : SV_Target { return t.Sample (s, v.u) * tint; }";
static int Scene (ID3D11Device *d, ID3D11DeviceContext *c, unsigned char *out)
{
    ID3D11Texture2D *rt, *rb, *zt, *tx; ID3D11RenderTargetView *v; ID3D11DepthStencilView *z; ID3D11ShaderResourceView *sv; ID3D11SamplerState *ss; ID3D11Buffer *vb, *ib, *cb; ID3D11BlendState *bs; ID3DBlob *bv, *bp, *e; ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11InputLayout *il;
    D3D11_TEXTURE2D_DESC t = { N, N, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0 }; static unsigned tex[64 * 64]; int i, y; D3D11_MAPPED_SUBRESOURCE m;
    C ("s2 obraz", d->CreateTexture2D (&t, 0, &rt)); C ("s2 widok", d->CreateRenderTargetView (rt, 0, &v)); t.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; t.BindFlags = D3D11_BIND_DEPTH_STENCIL; C ("s2 glebia", d->CreateTexture2D (&t, 0, &zt)); C ("s2 widok glebi", d->CreateDepthStencilView (zt, 0, &z));
    t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; C ("s2 odczyt", d->CreateTexture2D (&t, 0, &rb));
    for (i = 0; i < 64 * 64; i++) tex[i] = 0xFF000000u | (i % 64 / 8 + i / 64 / 8) % 2 * 0xE0E0E0u | (i % 64) * 0x000100u;
    t.Width = t.Height = 64; t.Usage = D3D11_USAGE_DEFAULT; t.BindFlags = D3D11_BIND_SHADER_RESOURCE; t.CPUAccessFlags = 0; D3D11_SUBRESOURCE_DATA sd = { tex, 256, 0 }; C ("s2 tekstura", d->CreateTexture2D (&t, &sd, &tx)); C ("s2 widok tekstury", d->CreateShaderResourceView (tx, 0, &sv));
    D3D11_SAMPLER_DESC sm = {}; sm.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sm.MaxLOD = D3D11_FLOAT32_MAX; sm.MaxAnisotropy = 1; sm.ComparisonFunc = D3D11_COMPARISON_NEVER; C ("s2 probnik", d->CreateSamplerState (&sm, &ss));
    static const float q[] = { -.5f, -.5f, 0, 0, 1,  -.5f, .5f, 0, 0, 0,  .5f, .5f, 0, 1, 0,  .5f, -.5f, 0, 1, 1 }; static const unsigned short ix[] = { 0, 1, 2, 0, 2, 3 };
    D3D11_BUFFER_DESC bd = { sizeof q, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 }; sd.pSysMem = q; C ("s2 wierzcholki", d->CreateBuffer (&bd, &sd, &vb)); bd.ByteWidth = sizeof ix; bd.BindFlags = D3D11_BIND_INDEX_BUFFER; sd.pSysMem = ix; C ("s2 indeksy", d->CreateBuffer (&bd, &sd, &ib));
    bd.ByteWidth = 32; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; C ("s2 stale", d->CreateBuffer (&bd, 0, &cb));
    D3D11_BLEND_DESC bl = {}; bl.RenderTarget[0] = { 1, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_ZERO, D3D11_BLEND_OP_ADD, 15 }; C ("s2 mieszanie", d->CreateBlendState (&bl, &bs));
    C ("s2 shader v", D3DCompile (Src2, sizeof Src2 - 1, 0, 0, 0, "vs", "vs_4_0", 0, 0, &bv, &e)); C ("s2 shader p", D3DCompile (Src2, sizeof Src2 - 1, 0, 0, 0, "ps", "ps_4_0", 0, 0, &bp, &e));
    C ("s2 vs", d->CreateVertexShader (bv->GetBufferPointer (), bv->GetBufferSize (), 0, &vs)); C ("s2 ps", d->CreatePixelShader (bp->GetBufferPointer (), bp->GetBufferSize (), 0, &ps));
    D3D11_INPUT_ELEMENT_DESC ie[] = { { "P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "U", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 } }; C ("s2 uklad", d->CreateInputLayout (ie, 2, bv->GetBufferPointer (), bv->GetBufferSize (), &il));
    const float bg[4] = { .1f, .2f, .3f, 1 }; UINT st = 20, of = 0; D3D11_VIEWPORT vp = { 0, 0, N, N, 0, 1 };
    c->ClearRenderTargetView (v, bg); c->ClearDepthStencilView (z, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0); c->OMSetRenderTargets (1, &v, z); c->OMSetBlendState (bs, 0, ~0u); c->RSSetViewports (1, &vp); c->IASetInputLayout (il); c->IASetVertexBuffers (0, 1, &vb, &st, &of); c->IASetIndexBuffer (ib, DXGI_FORMAT_R16_UINT, 0);
    c->IASetPrimitiveTopology (D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader (vs, 0, 0); c->PSSetShader (ps, 0, 0); c->VSSetConstantBuffers (0, 1, &cb); c->PSSetConstantBuffers (0, 1, &cb); c->PSSetShaderResources (0, 1, &sv); c->PSSetSamplers (0, 1, &ss);
    static const float k[4][8] = { { -.25f, .25f, 1, .5f, 1, .5f, .5f, 1 }, { .25f, -.25f, 1, .7f, .5f, 1, .5f, 1 }, { 0, 0, .5f, .2f, .5f, .5f, 1, 1 }, { .5f, .5f, .8f, .1f, 1, 1, 0, .5f } };   // second is behind the first, last is half transparent
    // the third one changes its constants the other way: UpdateSubresource on an ordinary buffer, after a draw that used the old ones
    ID3D11Buffer *c2; bd.Usage = D3D11_USAGE_DEFAULT; bd.CPUAccessFlags = 0; sd.pSysMem = k[1]; C ("s2 stale 2", d->CreateBuffer (&bd, &sd, &c2));
    for (i = 0; i < 4; i++)
    {
        ID3D11Buffer *u = i == 1 || i == 2 ? c2 : cb; c->VSSetConstantBuffers (0, 1, &u); c->PSSetConstantBuffers (0, 1, &u);
        if (i == 2) c->UpdateSubresource (c2, 0, 0, k[2], 0, 0); else if (i != 1) { C ("s2 mapowanie stalych", c->Map (cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); memcpy (m.pData, k[i], 32); c->Unmap (cb, 0); }
        c->DrawIndexed (6, 0, 0);
    }
    { static const float w[8] = { -.8f, -.8f, .2f, .3f, 1, 1, 1, 1 }, w2[8] = { .8f, -.8f, .2f, .3f, 1, 0, 1, 1 }; const float *ww[2] = { w, w2 };       // same buffer stays bound, only its contents change
      for (i = 0; i < 2; i++) { C ("s2 mapowanie stalych", c->Map (cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); memcpy (m.pData, ww[i], 32); c->Unmap (cb, 0); c->DrawIndexed (6, 0, 0); } }
    c->CopyResource (rb, rt); C ("s2 mapowanie", c->Map (rb, 0, D3D11_MAP_READ, 0, &m)); for (y = 0; y < N; y++) memcpy (out + y * N * 4, (char *)m.pData + y * m.RowPitch, N * 4); c->Unmap (rb, 0); c->ClearState (); c->Flush ();
    return 0;
}
static int Scenes (ID3D11Device *d, ID3D11DeviceContext *c)       // against Microsoft's own software renderer
{
    static unsigned char a[N * N * 4], b[N * N * 4]; D3D_FEATURE_LEVEL w = D3D_FEATURE_LEVEL_10_0, g; ID3D11Device *e; ID3D11DeviceContext *f; int i, bad = 0, first = -1;
    if (Scene (d, c, a)) return 1; C ("wzorzec", D3D11CreateDevice (0, D3D_DRIVER_TYPE_WARP, 0, 0, &w, 1, D3D11_SDK_VERSION, &e, &g, &f)); if (Scene (e, f, b)) return 1;
    for (i = 0; i < N * N; i++) if (abs (a[4 * i] - b[4 * i]) > 3 || abs (a[4 * i + 1] - b[4 * i + 1]) > 3 || abs (a[4 * i + 2] - b[4 * i + 2]) > 3) { if (!bad++) first = i; }
    printf ("scena 2: rozne piksele %d z %d", bad, N * N); if (bad) printf (", pierwszy x=%d y=%d jest %02x%02x%02x ma byc %02x%02x%02x", first % N, first / N, a[4 * first], a[4 * first + 1], a[4 * first + 2], b[4 * first], b[4 * first + 1], b[4 * first + 2]);
    puts (""); return bad > N * N / 200;       // edges may differ by a pixel
}
static int Run (IDXGIAdapter *ad, HMODULE sw)
{
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_10_0, got; ID3D11Device *d; ID3D11DeviceContext *c;
    C ("urzadzenie", D3D11CreateDevice (ad, sw ? D3D_DRIVER_TYPE_SOFTWARE : D3D_DRIVER_TYPE_UNKNOWN, sw, 0, &want, 1, D3D11_SDK_VERSION, &d, &got, &c));
    printf ("poziom funkcji %x\n", got);
    D3D11_TEXTURE2D_DESC t = { N, N, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0 }; ID3D11Texture2D *rt, *rb; ID3D11RenderTargetView *v;
    C ("obraz", d->CreateTexture2D (&t, 0, &rt)); C ("widok", d->CreateRenderTargetView (rt, 0, &v));
    t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; C ("odczyt", d->CreateTexture2D (&t, 0, &rb));
    ID3DBlob *bv, *bp, *e; C ("shader v", D3DCompile (Src, sizeof Src - 1, 0, 0, 0, "vs", "vs_4_0", 0, 0, &bv, &e)); C ("shader p", D3DCompile (Src, sizeof Src - 1, 0, 0, 0, "ps", "ps_4_0", 0, 0, &bp, &e));
    ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11InputLayout *il; ID3D11Buffer *vb;
    C ("vs", d->CreateVertexShader (bv->GetBufferPointer (), bv->GetBufferSize (), 0, &vs)); C ("ps", d->CreatePixelShader (bp->GetBufferPointer (), bp->GetBufferSize (), 0, &ps));
    D3D11_INPUT_ELEMENT_DESC ie[] = { { "P", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "C", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
    C ("uklad", d->CreateInputLayout (ie, 2, bv->GetBufferPointer (), bv->GetBufferSize (), &il));
    // lower left half of the picture: red at the bottom left, green at the top left, blue at the bottom right
    static const float vx[] = { -1, -1, 1, 0, 0,  -1, 1, 0, 1, 0,  1, -1, 0, 0, 1 };
    D3D11_BUFFER_DESC bd = { sizeof vx, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 }; D3D11_SUBRESOURCE_DATA sd = { vx, 0, 0 }; C ("wierzcholki", d->CreateBuffer (&bd, &sd, &vb));
    const float bg[4] = { 0, 0, 0.2f, 1 }; UINT st = 20, of = 0; D3D11_VIEWPORT vp = { 0, 0, N, N, 0, 1 }; LARGE_INTEGER f, a, b; QueryPerformanceFrequency (&f);
    D3D11_MAPPED_SUBRESOURCE m; int k, x, y, bad = 0;
    QueryPerformanceCounter (&a);
    for (k = 0; k < 50; k++)
    {
        c->ClearRenderTargetView (v, bg); c->OMSetRenderTargets (1, &v, 0); c->RSSetViewports (1, &vp); c->IASetInputLayout (il); c->IASetVertexBuffers (0, 1, &vb, &st, &of);
        c->IASetPrimitiveTopology (D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader (vs, 0, 0); c->PSSetShader (ps, 0, 0); c->Draw (3, 0); c->CopyResource (rb, rt);
        C ("mapowanie", c->Map (rb, 0, D3D11_MAP_READ, 0, &m)); if (k < 49) c->Unmap (rb, 0);
    }
    QueryPerformanceCounter (&b);
    for (y = 0; y < N; y++) for (x = 0; x < N; x++)
    {
        const unsigned char *p = (const unsigned char *)m.pData + y * m.RowPitch + 4 * x; int in = x < y, edge = x - y >= -1 && x - y <= 1;
        float g = 1 - (y + .5f) / N, bl = (x + .5f) / N, r = 1 - g - bl; int w[3] = { in ? (int)(r * 255 + .5f) : 0, in ? (int)(g * 255 + .5f) : 0, in ? (int)(bl * 255 + .5f) : 51 }, i;
        if (!edge) for (i = 0; i < 3; i++) if (abs (p[i] - w[i]) > 2) { bad++; break; }
    }
    c->Unmap (rb, 0);
    int two = Scenes (d, c);
    HMODULE lib = sw ? sw : GetModuleHandleA ("m23d3d.dll"); void (*status) (unsigned *) = lib ? (void (*) (unsigned *))GetProcAddress (lib, "m23_status") : 0; unsigned o[4] = {};
    if (status) status (o);
    printf ("rysuje %s, prace GPU %u, skonczone %u%s\n", o[0] ? "Adreno 619" : "procesor", o[1], o[2], o[3] ? ", GPU ZAWIESZONE" : "");
    printf ("zle_piksele %d, 50 obrazkow w %d ms\n%s\n", bad, (int)((b.QuadPart - a.QuadPart) * 1000 / f.QuadPart), bad || two ? "M23_D3D_ZLE" : "M23_D3D_OK");
    return bad || two;
}
static LONG CALLBACK Crash (EXCEPTION_POINTERS *e)      // says where, as module+offset, and walks the stack
{
    if ((e->ExceptionRecord->ExceptionCode >> 28) != 0xC && e->ExceptionRecord->ExceptionCode != 0x80000003) return EXCEPTION_CONTINUE_SEARCH;
    void *s[24]; int n = CaptureStackBackTrace (0, 24, s, 0); s[0] = e->ExceptionRecord->ExceptionAddress; printf ("CRASH %x:", (unsigned)e->ExceptionRecord->ExceptionCode);
    for (int i = 0; i < n; i++) { HMODULE m = 0; char f[MAX_PATH] = "?"; GetModuleHandleExA (6, (LPCSTR)s[i], &m); if (m) GetModuleFileNameA (m, f, sizeof f); const char *b = strrchr (f, '\\'); printf (" %s+%llx", b ? b + 1 : f, (unsigned long long)((char *)s[i] - (char *)m)); }
    printf ("\nM23_D3D_BLAD\n"); fflush (stdout); ExitProcess (3);
}
int main (int n, char **v)
{
    AddVectoredExceptionHandler (1, Crash);
    if (n > 1) { HMODULE m = LoadLibraryA (v[1]); if (!m) return Fail ("biblioteka", HRESULT_FROM_WIN32 (GetLastError ())); return Run (0, m); }
    IDXGIFactory1 *f; IDXGIAdapter1 *a; int r = 0, seen = 0; C ("dxgi", CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void **)&f));
    for (UINT i = 0; f->EnumAdapters1 (i, &a) != DXGI_ERROR_NOT_FOUND; i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1 (&d); printf ("== %ls\n", d.Description); fflush (stdout); if (wcsstr (d.Description, L"Adreno")) { seen = 1; r |= Run (a, 0); } }
    if (!seen) { puts ("Direct3D nie widzi karty Adreno\nM23_D3D_BLAD"); return 1; }
    return r;
}
