// What the Windows desktop (dwm, XAML) asks of a graphics library, call by call, checked against Microsoft's software renderer.
// usage: d3ddesk library.dll | warp | adreno (through Windows, like any program)
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <d3d11_1.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 256
static IDXGIAdapter1 *Card; static int Bad, Soft; static unsigned char Px[2][8][N * N * 4]; static HRESULT Hr[2][64]; static const char *Nm[64]; static int K[2];
static HRESULT T (int w, const char *n, HRESULT h) { Nm[K[w]] = n; Hr[w][K[w]++] = h; return h; }
static void Run (int w, HMODULE sw)
{
    static const D3D_FEATURE_LEVEL l[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0, D3D_FEATURE_LEVEL_9_3 }; D3D_FEATURE_LEVEL g = (D3D_FEATURE_LEVEL)0;
    ID3D11Device *d = 0; ID3D11DeviceContext *c = 0; IDXGIDevice *xd = 0; ID2D1Factory1 *f = 0; ID2D1Device *dd = 0; ID2D1DeviceContext *dc = 0; IDWriteFactory *wf = 0; IDWriteTextFormat *tf = 0; int i;
    HRESULT h = D3D11CreateDevice (w ? Card : 0, w && Card ? D3D_DRIVER_TYPE_UNKNOWN : sw ? D3D_DRIVER_TYPE_SOFTWARE : D3D_DRIVER_TYPE_WARP, sw, D3D11_CREATE_DEVICE_BGRA_SUPPORT, sw || (w && Card) ? l : l + 3, sw || (w && Card) ? 5 : 1, D3D11_SDK_VERSION, &d, &g, &c);
    if (FAILED (T (w, "urzadzenie z BGRA", h))) return;
    printf ("%s: poziom %x\n", w ? "nasza" : "wzorzec", g);
    static const struct { DXGI_FORMAT f; const char *n; } F[] = { { DXGI_FORMAT_B8G8R8A8_UNORM, "format BGRA" }, { DXGI_FORMAT_B8G8R8X8_UNORM, "format BGRX" }, { DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, "format BGRA sRGB" }, { DXGI_FORMAT_A8_UNORM, "format A8" }, { DXGI_FORMAT_R8_UNORM, "format R8" }, { DXGI_FORMAT_R8G8_UNORM, "format RG8" }, { DXGI_FORMAT_R16G16B16A16_FLOAT, "format RGBA16F" }, { DXGI_FORMAT_R10G10B10A2_UNORM, "format RGB10A2" } };
    for (i = 0; i < 8; i++)
    {
        D3D11_TEXTURE2D_DESC t = { 64, 64, 1, 1, F[i].f, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0 }; ID3D11Texture2D *x = 0; ID3D11RenderTargetView *r = 0; ID3D11ShaderResourceView *s = 0;
        h = d->CreateTexture2D (&t, 0, &x); if (SUCCEEDED (h)) h = d->CreateRenderTargetView (x, 0, &r); if (SUCCEEDED (h)) h = d->CreateShaderResourceView (x, 0, &s); T (w, F[i].n, h);
        if (s) s->Release (); if (r) r->Release (); if (x) x->Release ();
    }
    static const struct { UINT m; const char *n; } M[] = { { D3D11_RESOURCE_MISC_SHARED, "wspolny obraz" }, { D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX, "wspolny obraz z kluczem" }, { D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX | D3D11_RESOURCE_MISC_SHARED_NTHANDLE, "wspolny obraz NT" }, { D3D11_RESOURCE_MISC_GDI_COMPATIBLE, "obraz zgodny z GDI" } };
    for (i = 0; i < 4; i++) { D3D11_TEXTURE2D_DESC t = { 64, 64, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, M[i].m }; ID3D11Texture2D *x = 0; T (w, M[i].n, d->CreateTexture2D (&t, 0, &x)); if (x) x->Release (); }
    if (!Soft)      // the way a window reaches the desktop program: one device draws, another one opens the same picture. A software library cannot do this at all
    {
        D3D11_TEXTURE2D_DESC t = { 64, 64, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, D3D11_RESOURCE_MISC_SHARED }, s = t; ID3D11Texture2D *x = 0, *y = 0, *z = 0; ID3D11RenderTargetView *r = 0; IDXGIResource *rs = 0; HANDLE a = 0; ID3D11Device *e = 0; ID3D11DeviceContext *ec = 0; unsigned got = 0;
        const float red[4] = { 1, 0, 0, 1 }; h = d->CreateTexture2D (&t, 0, &x); if (SUCCEEDED (h)) h = d->CreateRenderTargetView (x, 0, &r); if (SUCCEEDED (h)) { c->ClearRenderTargetView (r, red); c->Flush (); h = x->QueryInterface (__uuidof (IDXGIResource), (void **)&rs); } if (SUCCEEDED (h)) h = rs->GetSharedHandle (&a); T (w, "wspolny: uchwyt", h);
        if (SUCCEEDED (h)) h = D3D11CreateDevice (w ? Card : 0, w && Card ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_WARP, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, l + 3, 1, D3D11_SDK_VERSION, &e, 0, &ec); T (w, "wspolny: drugie urzadzenie", h);
        if (SUCCEEDED (h)) h = e->OpenSharedResource (a, __uuidof (ID3D11Texture2D), (void **)&y); T (w, "wspolny: otwarcie", h);
        if (SUCCEEDED (h)) { s.Usage = D3D11_USAGE_STAGING; s.BindFlags = 0; s.MiscFlags = 0; s.CPUAccessFlags = D3D11_CPU_ACCESS_READ; h = e->CreateTexture2D (&s, 0, &z); } if (SUCCEEDED (h)) { D3D11_MAPPED_SUBRESOURCE m; ec->CopyResource (z, y); h = ec->Map (z, 0, D3D11_MAP_READ, 0, &m); if (SUCCEEDED (h)) { got = *(unsigned *)m.pData; ec->Unmap (z, 0); if (got != 0xFFFF0000) h = E_FAIL; } } T (w, "wspolny: te same piksele", h);
    }
    { D3D11_QUERY_DESC q = { D3D11_QUERY_EVENT, 0 }; ID3D11Query *x = 0; T (w, "zapytanie o koniec pracy", d->CreateQuery (&q, &x)); if (x) { BOOL b = 0; int n = 0; c->End (x); while ((h = c->GetData (x, &b, sizeof b, 0)) == S_FALSE && n++ < 2000) Sleep (1); T (w, "odpowiedz o koncu pracy", h); x->Release (); } else T (w, "odpowiedz o koncu pracy", E_FAIL); }
    T (w, "DXGI", d->QueryInterface (__uuidof (IDXGIDevice), (void **)&xd)); if (!xd) return;
    T (w, "fabryka D2D", D2D1CreateFactory (D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof (ID2D1Factory1), 0, (void **)&f)); if (!f) return;
    if (FAILED (T (w, "D2D na tej karcie", f->CreateDevice (xd, &dd)))) return;
    if (FAILED (T (w, "D2D kontekst", dd->CreateDeviceContext (D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc)))) return;
    T (w, "DirectWrite", DWriteCreateFactory (DWRITE_FACTORY_TYPE_SHARED, __uuidof (IDWriteFactory), (IUnknown **)&wf)); if (wf) wf->CreateTextFormat (L"Segoe UI", 0, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 22, L"pl", &tf);
    D3D11_TEXTURE2D_DESC t = { N, N, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0 }, u = t; ID3D11Texture2D *x = 0, *y = 0; IDXGISurface *su = 0; ID2D1Bitmap1 *b = 0; ID2D1SolidColorBrush *br = 0;
    u.Usage = D3D11_USAGE_STAGING; u.BindFlags = 0; u.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d->CreateTexture2D (&t, 0, &x); d->CreateTexture2D (&u, 0, &y); if (!x || !y) { T (w, "obraz testu", E_FAIL); return; }
    x->QueryInterface (__uuidof (IDXGISurface), (void **)&su);
    D2D1_BITMAP_PROPERTIES1 bp = { { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }, 96, 96, D2D1_BITMAP_OPTIONS_TARGET, 0 };
    if (FAILED (T (w, "D2D obraz docelowy", dc->CreateBitmapFromDxgiSurface (su, &bp, &b)))) return;
    dc->SetTarget (b); D2D1_COLOR_F k0 = { 0.1f, 0.2f, 0.3f, 1 }, k1 = { 1, 0.5f, 0.1f, 0.6f }, k2 = { 1, 1, 1, 1 }; dc->CreateSolidColorBrush (&k1, 0, &br);
    static const char *const S[7] = { "rysunek: tlo", "rysunek: prostokaty", "rysunek: okragle rogi", "rysunek: gradient", "rysunek: obraz skalowany", "rysunek: tekst", "rysunek: rozmycie" };
    for (i = 0; i < 7; i++)
    {
        D2D1_RECT_F r = { 20, 30, 200, 180 }; D2D1_MATRIX_3X2_F id = { 1, 0, 0, 1, 0, 0 }; dc->BeginDraw (); dc->SetTransform (&id); dc->Clear (&k0); br->SetColor (&k1);
        if (i == 1) { dc->FillRectangle (&r, br); D2D1_RECT_F q = { 100.5f, 90.25f, 240, 250 }; dc->FillRectangle (&q, br); dc->DrawRectangle (&r, br, 3, 0); }
        if (i == 2) { D2D1_ROUNDED_RECT q = { r, 24, 24 }; dc->FillRoundedRectangle (&q, br); D2D1_ELLIPSE e = { { 160, 170 }, 60, 40 }; dc->FillEllipse (&e, br); }
        if (i == 3) { D2D1_GRADIENT_STOP gs[3] = { { 0, k1 }, { 0.5f, k2 }, { 1, k0 } }; ID2D1GradientStopCollection *gc = 0; ID2D1LinearGradientBrush *lb = 0; D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lp = { { 20, 30 }, { 200, 180 } };
            static_cast<ID2D1RenderTarget *> (dc)->CreateGradientStopCollection (gs, 3, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &gc); if (gc) dc->CreateLinearGradientBrush (&lp, 0, gc, &lb); if (lb) { dc->FillRectangle (&r, lb); lb->Release (); } if (gc) gc->Release (); }
        if (i == 4 || i == 6)
        {
            static unsigned p[64 * 64]; for (int j = 0; j < 4096; j++) p[j] = 0xFF000000 | ((j % 64) * 4) << 16 | (j / 64 * 4) << 8 | ((j / 8 ^ j / 512) & 1 ? 255 : 0); D2D1_SIZE_U z = { 64, 64 }; D2D1_BITMAP_PROPERTIES1 q = { bp.pixelFormat, 96, 96, D2D1_BITMAP_OPTIONS_NONE, 0 }; ID2D1Bitmap1 *m = 0; dc->CreateBitmap (z, p, 256, &q, &m);
            if (m && i == 4) dc->DrawBitmap (m, &r, 0.8f, D2D1_INTERPOLATION_MODE_LINEAR, 0, 0);
            if (m && i == 6) { ID2D1Effect *e = 0; dc->CreateEffect (CLSID_D2D1GaussianBlur, &e); if (e) { float sd = 5; e->SetInput (0, m); e->SetValue (D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, D2D1_PROPERTY_TYPE_FLOAT, (const BYTE *)&sd, 4); D2D1_POINT_2F o = { 80, 80 }; ID2D1Image *im = 0; e->GetOutput (&im); dc->DrawImage (im, &o, 0, D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_OVER); if (im) im->Release (); e->Release (); } else Bad = 1; }
            if (m) m->Release ();
        }
        if (i == 5 && tf) { br->SetColor (&k2); dc->SetTextAntialiasMode (D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); D2D1_RECT_F a = { 10, 10, 250, 250 }; dc->DrawText (L"Ustawienia Zażółć gęślą jaźń 0123456789 Galaxy M23", 50, tf, &a, br, D2D1_DRAW_TEXT_OPTIONS_NONE, DWRITE_MEASURING_MODE_NATURAL); }
        h = dc->EndDraw (0, 0); T (w, S[i], h);
        c->CopyResource (y, x); D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED (c->Map (y, 0, D3D11_MAP_READ, 0, &m))) { for (int j = 0; j < N; j++) memcpy (Px[w][i] + j * N * 4, (char *)m.pData + j * m.RowPitch, N * 4); c->Unmap (y, 0); }
    }
    T (w, "karta nadal dziala", d->GetDeviceRemovedReason ());
}
int main (int n, char **v)
{
    HMODULE m = 0; int i, j, k; setvbuf (stdout, 0, _IONBF, 0); if (n > 1 && !strcmp (v[1], "adreno"))
    {
        IDXGIFactory1 *f = 0; IDXGIAdapter1 *a; DXGI_ADAPTER_DESC1 q; CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void **)&f); for (i = 0; f && !Card && f->EnumAdapters1 (i, &a) == S_OK; i++) { a->GetDesc1 (&q); if (wcsstr (q.Description, L"Adreno")) Card = a; else a->Release (); }
        if (!Card) { puts ("nie ma karty Adreno\nM23_DESK_BLAD"); return 1; }
    }
    else if (n > 1 && strcmp (v[1], "warp") && !(m = LoadLibraryA (v[1]))) { puts ("brak biblioteki"); return 1; }
    Soft = m != 0; Run (0, 0); Run (1, m);
    for (i = 0; i < K[0]; i++) { int no = i >= K[1]; HRESULT a = Hr[0][i], b = no ? 0 : Hr[1][i]; if (no || (SUCCEEDED (a) && FAILED (b))) { printf ("BRAK %-28s %08lx\n", Nm[i], (long)b); Bad = 1; } else printf ("ok   %-28s %08lx (wzorzec %08lx)\n", Nm[i], (long)b, (long)a); }
    for (i = 0; i < 7; i++) { int c = 0, mx = 0; for (j = 0; j < N * N; j++) { int e = 0; for (k = 0; k < 4; k++) { int q = abs (Px[0][i][j * 4 + k] - Px[1][i][j * 4 + k]); if (q > e) e = q; } if (e > 3) c++; if (e > mx) mx = e; } printf ("obraz %d: rozne piksele %d, najwieksza roznica %d\n", i, c, mx); if (c > N * N / 100) Bad = 1; }
    if (getenv ("M23_BMP")) { FILE *o = fopen (getenv ("M23_BMP"), "wb"); for (j = 0; o && j < N; j++) for (i = 0; i < 2; i++) { static const int s[2] = { 5, 2 }; fwrite (Px[0][s[i]] + j * N * 4, 4, N, o); fwrite (Px[1][s[i]] + j * N * 4, 4, N, o); } if (o) fclose (o); }
    puts (Bad ? "M23_DESK_BLAD" : "M23_DESK_OK"); return Bad;
}
