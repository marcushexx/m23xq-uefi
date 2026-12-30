// A turning textured cube in a window, through Direct3D 11 at feature level 10.0. d3dwin.exe [driver.dll] [seconds]; without a dll: the Adreno card.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
static int Fail (const char *w, HRESULT h) { printf ("%s: %08lx\nM23_OKNO_BLAD\n", w, (unsigned long)h); fflush (stdout); return 1; }
#define C(w, x) do { HRESULT h_ = (x); if (FAILED (h_)) return Fail (w, h_); } while (0)
static const char Src[] = "cbuffer C : register(b0) { row_major float4x4 m; } Texture2D t : register(t0); SamplerState s : register(s0); struct V { float4 p : SV_Position; float2 u : U; float l : L; };"
    "V vs (float3 p : P, float2 u : U, float l : L) { V o; o.p = mul (float4 (p, 1), m); o.u = u; o.l = l; return o; } float4 ps (V v) : SV_Target { return float4 (t.Sample (s, v.u).rgb * v.l, 1); }";
static bool Quit;
static LRESULT CALLBACK Proc (HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) { Quit = true; return 0; } if (m == WM_ERASEBKGND) return 1; if (m == WM_PAINT) { ValidateRect (w, 0); return 0; } return DefWindowProcA (w, m, a, b); }
int main (int n, char **v)
{
    HMODULE sw = 0; int sec = 10, plain = 0; IDXGIAdapter1 *ad = 0; WNDCLASSA wc = {}; RECT r, wa; MSG msg; int N, k, i;
    for (i = 1; i < n; i++) if (!strcmp (v[i], "zwykly")) plain = 1; else if (atoi (v[i])) sec = atoi (v[i]); else if (!(sw = LoadLibraryA (v[i]))) return Fail ("biblioteka", HRESULT_FROM_WIN32 (GetLastError ()));
    SetProcessDPIAware ();
    // "zwykly": like an ordinary program, take whatever card Windows offers first
    if (plain) { IDXGIFactory1 *f; IDXGIAdapter1 *a; C ("dxgi", CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void **)&f)); for (i = 0; f->EnumAdapters1 (i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1 (&d); printf ("karta %d: %ls, flagi %x\n", i, d.Description, d.Flags); } fflush (stdout); }
    else if (!sw) { IDXGIFactory1 *f; IDXGIAdapter1 *a; C ("dxgi", CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void **)&f)); for (i = 0; f->EnumAdapters1 (i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1 (&d); if (wcsstr (d.Description, L"Adreno")) { ad = a; break; } } if (!ad) return Fail ("nie ma karty Adreno", 0); }
    SystemParametersInfoA (SPI_GETWORKAREA, 0, &wa, 0); N = (int)(0.8 * (wa.right - wa.left < wa.bottom - wa.top ? wa.right - wa.left : wa.bottom - wa.top)); if (N > 800) N = 800;
    wc.lpfnWndProc = Proc; wc.lpszClassName = "M23D3D"; wc.hCursor = LoadCursor (0, IDC_ARROW); RegisterClassA (&wc); r = { 0, 0, N, N }; AdjustWindowRect (&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 0);
    HWND w = CreateWindowA ("M23D3D", "Direct3D na M23", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, wa.left + 20, wa.top + 20, r.right - r.left, r.bottom - r.top, 0, 0, 0, 0); if (!w) return Fail ("okno", HRESULT_FROM_WIN32 (GetLastError ()));
    DXGI_SWAP_CHAIN_DESC sc = {}; sc.BufferDesc.Width = sc.BufferDesc.Height = N; sc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sc.SampleDesc.Count = 1; sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sc.BufferCount = 1; sc.OutputWindow = w; sc.Windowed = TRUE;
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_10_0, got; ID3D11Device *d; ID3D11DeviceContext *c; IDXGISwapChain *s;
    C ("urzadzenie", D3D11CreateDevice (ad, sw ? D3D_DRIVER_TYPE_SOFTWARE : plain ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_UNKNOWN, sw, 0, &want, 1, D3D11_SDK_VERSION, &d, &got, &c));
    { IDXGIDevice *x; IDXGIAdapter *a; IDXGIFactory *f; C ("dxgi 1", d->QueryInterface (__uuidof (IDXGIDevice), (void **)&x)); C ("dxgi 2", x->GetAdapter (&a)); DXGI_ADAPTER_DESC ds; a->GetDesc (&ds); printf ("wybrana karta: %ls\n", ds.Description); if (plain) printf ("%s\n", wcsstr (ds.Description, L"Adreno") ? "M23_WYBOR_ADRENO" : "M23_WYBOR_INNA_KARTA"); C ("dxgi 3", a->GetParent (__uuidof (IDXGIFactory), (void **)&f)); C ("lancuch obrazow", f->CreateSwapChain (d, &sc, &s)); }
    ID3D11Texture2D *bb, *zt, *tx; ID3D11RenderTargetView *rv; ID3D11DepthStencilView *zv; ID3D11ShaderResourceView *tv; ID3D11SamplerState *ss; ID3D11Buffer *vb, *cb; ID3DBlob *bv, *bp, *e; ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11InputLayout *il;
    C ("obraz", s->GetBuffer (0, __uuidof (ID3D11Texture2D), (void **)&bb)); C ("widok", d->CreateRenderTargetView (bb, 0, &rv));
    D3D11_TEXTURE2D_DESC t = { (UINT)N, (UINT)N, 1, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, 0 }; C ("glebia", d->CreateTexture2D (&t, 0, &zt)); C ("widok glebi", d->CreateDepthStencilView (zt, 0, &zv));
    static unsigned tex[64 * 64]; for (i = 0; i < 64 * 64; i++) tex[i] = 0xFF000000u | ((i % 64 / 8 + i / 64 / 8) % 2 ? 0x30A0FFu : 0xFFFFFFu);
    t.Width = t.Height = 64; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd = { tex, 256, 0 }; C ("tekstura", d->CreateTexture2D (&t, &sd, &tx)); C ("widok tekstury", d->CreateShaderResourceView (tx, 0, &tv));
    D3D11_SAMPLER_DESC sm = {}; sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sm.MaxLOD = D3D11_FLOAT32_MAX; sm.MaxAnisotropy = 1; sm.ComparisonFunc = D3D11_COMPARISON_NEVER; C ("probnik", d->CreateSamplerState (&sm, &ss));
    static float q[36][6]; static const int o[6] = { 0, 1, 2, 0, 2, 3 }; for (k = 0; k < 6; k++) for (i = 0; i < 6; i++) { int ax = k / 2, cr = o[i]; float a = cr == 1 || cr == 2 ? 1.f : -1.f, b = cr >= 2 ? 1.f : -1.f, *p = q[k * 6 + i]; p[ax] = k & 1 ? 1.f : -1.f; p[(ax + 1) % 3] = a; p[(ax + 2) % 3] = b; p[3] = (a + 1) / 2; p[4] = (b + 1) / 2; p[5] = .5f + .1f * k; }
    D3D11_BUFFER_DESC bd = { sizeof q, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 }; sd.pSysMem = q; C ("wierzcholki", d->CreateBuffer (&bd, &sd, &vb)); bd.ByteWidth = 64; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; C ("stale", d->CreateBuffer (&bd, 0, &cb));
    C ("shader v", D3DCompile (Src, sizeof Src - 1, 0, 0, 0, "vs", "vs_4_0", 0, 0, &bv, &e)); C ("shader p", D3DCompile (Src, sizeof Src - 1, 0, 0, 0, "ps", "ps_4_0", 0, 0, &bp, &e)); C ("vs", d->CreateVertexShader (bv->GetBufferPointer (), bv->GetBufferSize (), 0, &vs)); C ("ps", d->CreatePixelShader (bp->GetBufferPointer (), bp->GetBufferSize (), 0, &ps));
    D3D11_INPUT_ELEMENT_DESC ie[] = { { "P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "U", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "L", 0, DXGI_FORMAT_R32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 } }; C ("uklad", d->CreateInputLayout (ie, 3, bv->GetBufferPointer (), bv->GetBufferSize (), &il));
    D3D11_RASTERIZER_DESC rs = {}; ID3D11RasterizerState *rz; rs.FillMode = D3D11_FILL_SOLID; rs.CullMode = D3D11_CULL_NONE; rs.DepthClipEnable = TRUE; C ("rasteryzator", d->CreateRasterizerState (&rs, &rz));
    LARGE_INTEGER f, a, b; QueryPerformanceFrequency (&f); QueryPerformanceCounter (&a); int fr = 0, good = 0, looked = 0; double el = 0, last = 0; const float bg[4] = { .1f, .2f, .3f, 1 }; UINT st = 24, of = 0; D3D11_VIEWPORT vp = { 0, 0, (float)N, (float)N, 0, 1 }; COLORREF c0 = 0, c1 = 0;
    while (!Quit && el < sec)
    {
        while (PeekMessageA (&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage (&msg); DispatchMessageA (&msg); }
        float A = (float)el, B = (float)el * .7f, ca = cosf (A), sa = sinf (A), cc = cosf (B), sb = sinf (B), z0 = 1, z1 = 10, F = 1.8f, Q = z1 / (z1 - z0), D = 4.5f, R[3][3] = { { ca, sa * sb, -sa * cc }, { 0, cc, sb }, { sa, -ca * sb, ca * cc } }, M[4][4] = {};
        for (i = 0; i < 3; i++) { M[i][0] = R[i][0] * F; M[i][1] = R[i][1] * F; M[i][2] = R[i][2] * Q; M[i][3] = R[i][2]; } M[3][2] = D * Q - z0 * Q; M[3][3] = D;
        D3D11_MAPPED_SUBRESOURCE m; C ("mapowanie", c->Map (cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); memcpy (m.pData, M, 64); c->Unmap (cb, 0);
        c->OMSetRenderTargets (1, &rv, zv); c->ClearRenderTargetView (rv, bg); c->ClearDepthStencilView (zv, D3D11_CLEAR_DEPTH, 1, 0); c->RSSetViewports (1, &vp); c->RSSetState (rz); c->IASetInputLayout (il); c->IASetVertexBuffers (0, 1, &vb, &st, &of); c->IASetPrimitiveTopology (D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->VSSetShader (vs, 0, 0); c->PSSetShader (ps, 0, 0); c->VSSetConstantBuffers (0, 1, &cb); c->PSSetShaderResources (0, 1, &tv); c->PSSetSamplers (0, 1, &ss); c->Draw (36, 0);
        C ("pokazanie", s->Present (0, 0)); fr++;
        QueryPerformanceCounter (&b); el = (double)(b.QuadPart - a.QuadPart) / f.QuadPart;
        if (el - last > .5) { last = el; char x[80]; snprintf (x, sizeof x, "Direct3D na M23: %.1f klatek/s", fr / el); SetWindowTextA (w, x); HDC h = GetDC (w); c0 = GetPixel (h, 5, 5); c1 = GetPixel (h, N / 2, N / 2); ReleaseDC (w, h); looked++; good += abs (GetRValue (c0) - 26) < 4 && abs (GetGValue (c0) - 51) < 4 && abs (GetBValue (c0) - 77) < 4 && c1 != c0; }
    }
    if (const char *fn = getenv ("M23_BMP"))
    {
        HDC h = GetDC (w), x = CreateCompatibleDC (h); BITMAPINFO bi = {}; bi.bmiHeader = { sizeof bi.bmiHeader, N, N, 1, 32, BI_RGB }; void *p; HBITMAP bm = CreateDIBSection (h, &bi, 0, &p, 0, 0); SelectObject (x, bm); BitBlt (x, 0, 0, N, N, h, 0, 0, SRCCOPY); GdiFlush ();
        BITMAPFILEHEADER fh = { 0x4D42, (DWORD)(54 + N * N * 4), 0, 0, 54 }; if (FILE *o = fopen (fn, "wb")) { fwrite (&fh, 14, 1, o); fwrite (&bi.bmiHeader, 40, 1, o); fwrite (p, 4, N * N, o); fclose (o); }
    }
    HMODULE lib = sw ? sw : GetModuleHandleA ("m23d3d.dll"); void (*q1) (unsigned *) = lib ? (void (*) (unsigned *))GetProcAddress (lib, "m23_status") : 0, (*q2) (unsigned *) = lib ? (void (*) (unsigned *))GetProcAddress (lib, "m23_show_status") : 0; unsigned g[4] = {}, h[5] = {}; if (q1) q1 (g); if (q2) q2 (h);
    printf ("rysuje %s, okno %dx%d, klatki %d, klatek_na_s %.1f\nprace GPU %u, skonczone %u%s\npokazane %u, odrzucone %u, na klatke w us: GPU %u kopia %u okno %u\nobraz w oknie dobry %d z %d (rog %06lx srodek %06lx)\n%s\n", g[0] ? "Adreno 619" : "procesor", N, N, fr, fr / el, g[1], g[2], g[3] ? ", GPU ZAWIESZONE" : "", h[0], h[1], h[2], h[3], h[4], good, looked, (unsigned long)c0, (unsigned long)c1, good && good >= looked - 1 ? "M23_OKNO_OK" : "M23_OKNO_ZLE");
    return !(good && good >= looked - 1);
}
