// Frostworn Highlight - ring under feet / on mounts and character outline for WoW 3.3.5a (build 12340).
// Loads as version.dll (Wow.exe imports it). Settings come from the FWHL_* Lua globals set by the FrostwornHighlight addon.
// Technique and client addresses follow WarcraftXL / wxl-unit-outline (GPL-3.0, https://github.com/iThorgrim/WarcraftXL).
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General
// Public License version 3 as published by the Free Software Foundation. It is distributed WITHOUT ANY WARRANTY.
// See the file LICENSE. Log: frostworn_outline.log (game folder).
#include <math.h>
#include <windows.h>
#include <d3d9.h>
#include <d3dcommon.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static void logf_(const char* f, ...) {
    static bool first = true; FILE* h = fopen("frostworn_outline.log", first ? "w" : "a"); if (!h) return; first = false;
    fprintf(h, "[%8.3f] ", GetTickCount() / 1000.0); va_list a; va_start(a, f); vfprintf(h, f, a); va_end(a); fputc('\n', h); fclose(h);
}

// ---------- version.dll proxy: SVE funkcije, gole skok-preusmere ----------
extern "C" { void* fwv[17]; }
__asm__(".text\n.globl _t_GetFileVersionInfoA\n_t_GetFileVersionInfoA:\n  jmp *_fwv+0\n");
__asm__(".text\n.globl _t_GetFileVersionInfoByHandle\n_t_GetFileVersionInfoByHandle:\n  jmp *_fwv+4\n");
__asm__(".text\n.globl _t_GetFileVersionInfoExA\n_t_GetFileVersionInfoExA:\n  jmp *_fwv+8\n");
__asm__(".text\n.globl _t_GetFileVersionInfoExW\n_t_GetFileVersionInfoExW:\n  jmp *_fwv+12\n");
__asm__(".text\n.globl _t_GetFileVersionInfoSizeA\n_t_GetFileVersionInfoSizeA:\n  jmp *_fwv+16\n");
__asm__(".text\n.globl _t_GetFileVersionInfoSizeExA\n_t_GetFileVersionInfoSizeExA:\n  jmp *_fwv+20\n");
__asm__(".text\n.globl _t_GetFileVersionInfoSizeExW\n_t_GetFileVersionInfoSizeExW:\n  jmp *_fwv+24\n");
__asm__(".text\n.globl _t_GetFileVersionInfoSizeW\n_t_GetFileVersionInfoSizeW:\n  jmp *_fwv+28\n");
__asm__(".text\n.globl _t_GetFileVersionInfoW\n_t_GetFileVersionInfoW:\n  jmp *_fwv+32\n");
__asm__(".text\n.globl _t_VerFindFileA\n_t_VerFindFileA:\n  jmp *_fwv+36\n");
__asm__(".text\n.globl _t_VerFindFileW\n_t_VerFindFileW:\n  jmp *_fwv+40\n");
__asm__(".text\n.globl _t_VerInstallFileA\n_t_VerInstallFileA:\n  jmp *_fwv+44\n");
__asm__(".text\n.globl _t_VerInstallFileW\n_t_VerInstallFileW:\n  jmp *_fwv+48\n");
__asm__(".text\n.globl _t_VerLanguageNameA\n_t_VerLanguageNameA:\n  jmp *_fwv+52\n");
__asm__(".text\n.globl _t_VerLanguageNameW\n_t_VerLanguageNameW:\n  jmp *_fwv+56\n");
__asm__(".text\n.globl _t_VerQueryValueA\n_t_VerQueryValueA:\n  jmp *_fwv+60\n");
__asm__(".text\n.globl _t_VerQueryValueW\n_t_VerQueryValueW:\n  jmp *_fwv+64\n");
static const char* VN[] = { "GetFileVersionInfoA", "GetFileVersionInfoByHandle", "GetFileVersionInfoExA", "GetFileVersionInfoExW", "GetFileVersionInfoSizeA", "GetFileVersionInfoSizeExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW", "GetFileVersionInfoW", "VerFindFileA", "VerFindFileW", "VerInstallFileA", "VerInstallFileW", "VerLanguageNameA", "VerLanguageNameW", "VerQueryValueA", "VerQueryValueW" };
static void loadVer() {
    char p[MAX_PATH]; GetSystemDirectoryA(p, MAX_PATH); strcat(p, "\\version.dll"); HMODULE m = LoadLibraryA(p);
    for (int i = 0; i < 17; ++i) fwv[i] = m ? (void*)GetProcAddress(m, VN[i]) : 0;
}

// ---------- klijent ----------
static const uintptr_t kGxDevicePtr = 0x00C5DF88, kD3DDeviceField = 0x397C;
static const uintptr_t kDrawTriangleBatch = 0x008203B0, kActivePlayerGuid = 0x004D3790, kGetObjectByGuid = 0x004D4DB0;
static const size_t kCtxModel = 0x60, kModelParent = 0x48, kUnitModel = 0xB4;

static void* g_selfModel = 0;
static void* g_selfRoot = 0;   // na monturi: model montura (roditelj jahaca), inace isto sto g_selfModel
static void* g_ctx = 0;
static bool g_on = true, g_stamped = false;
// debug brojaci (ispisuju se na 5 s)
static unsigned c_frames = 0, c_batch = 0, c_self = 0, c_stamp = 0, c_blend = 0, c_rtfail = 0;
static DWORD g_base = 0, g_size = 0;
static LONG WINAPI veh(EXCEPTION_POINTERS* e) {
    static int n = 0; DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    DWORD ip = e->ContextRecord->Eip;
    if (n++ < 12) logf_("IZUZETAK %08lX na eip=%08lX%s adresa=%08lX", code, ip, (ip - g_base < g_size) ? " (NAS DLL)" : "",
        e->ExceptionRecord->NumberParameters > 1 ? (DWORD)e->ExceptionRecord->ExceptionInformation[1] : 0);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void* selfModel() {
    unsigned long long guid = ((unsigned long long(__cdecl*)())kActivePlayerGuid)();
    if (!guid) return 0;
    // (guid, typeMask, file, line)
    void* obj = ((void*(__cdecl*)(unsigned long long, unsigned, const char*, int))kGetObjectByGuid)(guid, 0x10, "fw", 0);
    return obj ? *(void**)((char*)obj + kUnitModel) : 0;
}
static void* rootOf(void* m) {   // najvisi roditelj (montura kad je lik uzjahao)
    for (int i = 0; m && i < 8; ++i) {
        void* p = *(void**)((char*)m + kModelParent);
        if (!p) break;
        m = p;
    }
    return m;
}
static bool isSelf(void* model) {   // telo ili bilo sta zakaceno na njega (oruzje, ramena, kaciga) ili na njegovu monturu
    for (int i = 0; model && i < 8; ++i, model = *(void**)((char*)model + kModelParent))
        if (model == g_selfModel || (g_selfRoot && model == g_selfRoot)) return true;
    return false;
}

typedef void(__fastcall* BatchFn)(void*, void*);
static BatchFn g_origBatch = 0;
static void __fastcall hkBatch(void* ctx, void* edx) { void* prev = g_ctx; g_ctx = ctx; ++c_batch; g_origBatch(ctx, edx); g_ctx = prev; }

// ---------- D3D ----------
typedef HRESULT(WINAPI* CompileFn)(LPCVOID, SIZE_T, LPCSTR, const void*, void*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
static IDirect3DPixelShader9 *psFill = 0, *psCut = 0, *psEdge = 0;
static IDirect3DTexture9* maskTex = 0; static IDirect3DSurface9* maskSurf = 0; static UINT W = 0, H = 0;

static IDirect3DPixelShader9* compile(IDirect3DDevice9* d, const char* src) {
    static CompileFn fn = 0;
    if (!fn) { HMODULE m = LoadLibraryA("d3dcompiler_47.dll"); if (!m) m = LoadLibraryA("d3dcompiler_43.dll"); if (m) fn = (CompileFn)GetProcAddress(m, "D3DCompile"); }
    if (!fn) { logf_("nema d3dcompiler"); return 0; }
    ID3DBlob *code = 0, *err = 0; IDirect3DPixelShader9* ps = 0;
    if (SUCCEEDED(fn(src, strlen(src), 0, 0, 0, "main", "ps_2_0", 0, 0, &code, &err)) && code)
        d->CreatePixelShader((const DWORD*)code->GetBufferPointer(), &ps);
    else logf_("shader greska: %s", err ? (const char*)err->GetBufferPointer() : "?");
    if (code) code->Release(); if (err) err->Release();
    return ps;
}
static const char* HLSL_FILL = "float4 main(float2 uv:TEXCOORD0):COLOR0{ return float4(1.0,0.84,0.08,1.0); }";
static const char* HLSL_CUT = "sampler2D s0:register(s0); float4 main(float2 uv:TEXCOORD0):COLOR0{ clip(tex2D(s0,uv).a-0.5); return float4(1.0,0.84,0.08,1.0); }";
static const char* HLSL_EDGE =
    "sampler2D m:register(s0); float4 px:register(c0); float4 col:register(c1);"
    "float4 main(float2 uv:TEXCOORD0):COLOR0{ float2 o=px.xy*px.z; float2 h=o*0.5; float a=0;"
    " a+=tex2D(m,uv+float2(o.x,0)).a; a+=tex2D(m,uv-float2(o.x,0)).a; a+=tex2D(m,uv+float2(0,o.y)).a; a+=tex2D(m,uv-float2(0,o.y)).a;"
    " a+=tex2D(m,uv+o*0.71).a; a+=tex2D(m,uv-o*0.71).a; a+=tex2D(m,uv+float2(o.x,-o.y)*0.71).a; a+=tex2D(m,uv+float2(-o.x,o.y)*0.71).a;"
    " a+=tex2D(m,uv+float2(h.x,0)).a; a+=tex2D(m,uv-float2(h.x,0)).a; a+=tex2D(m,uv+float2(0,h.y)).a; a+=tex2D(m,uv-float2(0,h.y)).a;"
    " float e=saturate(a*0.2)*(1.0-tex2D(m,uv).a); clip(e-0.02); return float4(col.rgb,saturate(e*1.4)); }";

// ---------- prsten: DLL ga sam crta na kvadratu naseg efekta ----------
static IDirect3DPixelShader9* psRing = 0; static IDirect3DPixelShader9* psRingM = 0;
static D3DMATRIX g_proj3d, g_view3d; static bool g_projOK = false;   // 3D projekcija i pogled uhvaceni dok igra crta svet
static bool g_mringDone = false;   // prsten na monti: jednom po frejmu, pre prvog dela monte
static float m_mult = 1.0f; static float m_z = 1.0f, m_lift = 0.12f;   // dijagnostika: FWHL_MZ (dubinski test), FWHL_MLIFT (visina)   // prsten na monti: mnozilac velicine (FWHL_MMULT)
static float o_rgb[3] = { 1.0f, 0.84f, 0.08f }, o_th = 2.0f, r_rgb[3] = { 1.0f, 0.84f, 0.08f }, r_size = 0.50f, r_th = 0.032f;
static int r_on = 1, r_type = 1; static unsigned c_ring = 0;
static bool luaNum(void* L, const char* name, float lo, float hi, float* out) {
    ((void(__cdecl*)(void*, const char*))0x0084E350)(L, name);          // lua_pushstring
    ((void(__cdecl*)(void*, int))0x0084E600)(L, -10002);                // lua_rawget(globals)
    bool ok = ((int(__cdecl*)(void*, int))0x0084DEB0)(L, -1) == 3;      // lua_type == number
    if (ok) { double v = ((double(__cdecl*)(void*, int))0x0084E030)(L, -1); if (v >= lo && v <= hi) *out = (float)v; }
    ((void(__cdecl*)(void*, int))0x0084DBF0)(L, -2);                    // lua_settop: pop
    return ok;
}
static void readAddon() {
    void* L = ((void*(__cdecl*)())0x00817DB0)(); if (!L) return;       // FrameScript_GetContext
    float v;
    v = g_on ? 1.f : 0.f; if (luaNum(L, "FWHL_OON", 0, 1, &v)) g_on = v > 0.5f;
    luaNum(L, "FWHL_OR", 0, 1, &o_rgb[0]); luaNum(L, "FWHL_OG", 0, 1, &o_rgb[1]); luaNum(L, "FWHL_OB", 0, 1, &o_rgb[2]);
    luaNum(L, "FWHL_OTH", 0.5f, 5, &o_th);
    v = r_on; if (luaNum(L, "FWHL_RON", 0, 1, &v)) r_on = v > 0.5f;
    luaNum(L, "FWHL_RR", 0, 1, &r_rgb[0]); luaNum(L, "FWHL_RG", 0, 1, &r_rgb[1]); luaNum(L, "FWHL_RB", 0, 1, &r_rgb[2]);
    luaNum(L, "FWHL_RSIZE", 0.3f, 0.84f, &r_size); luaNum(L, "FWHL_RTH", 0.008f, 0.09f, &r_th);
    v = (float)r_type; if (luaNum(L, "FWHL_RTYPE", 1, 4, &v)) r_type = (int)v;
    luaNum(L, "FWHL_MMULT", 0.4f, 6.0f, &m_mult); luaNum(L, "FWHL_MZ", 0, 1, &m_z); luaNum(L, "FWHL_MLIFT", -50, 50, &m_lift);
}
static const char* HLSL_RING =
    "float4 px:register(c0); float4 col:register(c1);"
    "float4 main(float2 uv:TEXCOORD0):COLOR0{ float2 p=(uv-0.5)*2.0; float l=max(length(p),0.0001);"
    " float k=(p.x>0)?saturate(1.0-abs(p.y)/(l*0.41)):0.0; float R=px.x*(1.0+px.z*k*sqrt(k)); float d=R-l; float w=px.y;"
    " float core=saturate((w-abs(d))*2.0/w); core=max(core, px.w*saturate((w*0.7-abs(d-w*3.2))*2.0/w));"
    " float glow=saturate(1.0-d/(w*5.0))*step(0.0,d)*0.4; float a=max(core,glow);"
    " clip(a-0.02); return float4(saturate(col.rgb+core*0.15), a); }";
static const char* HLSL_RINGM =
    "sampler2D ms:register(s0); float4 px:register(c0); float4 col:register(c1);"
    "float4 main(float2 uv:TEXCOORD0, float3 cl:TEXCOORD1):COLOR0{ float2 p=(uv-0.5)*2.0; float l=max(length(p),0.0001);"
    " float k=(p.x>0)?saturate(1.0-abs(p.y)/(l*0.41)):0.0; float R=px.x*(1.0+px.z*k*sqrt(k)); float d=R-l; float w=px.y;"
    " float core=saturate((w-abs(d))*2.0/w); core=max(core, px.w*saturate((w*0.7-abs(d-w*3.2))*2.0/w));"
    " float glow=saturate(1.0-d/(w*5.0))*step(0.0,d)*0.4; float a=max(core,glow);"
    " float2 su=float2(cl.x/cl.z*0.5+0.5, 0.5-cl.y/cl.z*0.5); a*=1.0-tex2D(ms,su).a;"
    " clip(a-0.02); return float4(saturate(col.rgb+core*0.15), a); }";
static bool readable(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mi; if (!p || !VirtualQuery(p, &mi, sizeof mi)) return false;
    return mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && (const char*)p + n <= (const char*)mi.BaseAddress + mi.RegionSize;
}
static bool isRingModel(void* model) {   // instanca -> deljeni model (+0x2C) -> M2 zaglavlje (+0x150) -> ime
    if (!readable((char*)model + 0x2C, 4)) return false;
    char* shared = *(char**)((char*)model + 0x2C); if (!readable(shared + 0x150, 4)) return false;
    char* hd = *(char**)(shared + 0x150); if (!readable(hd, 0x10) || memcmp(hd, "MD20", 4)) return false;
    char* nm = *(char**)(hd + 0x0C); if (!readable(nm, 8)) nm = hd + *(unsigned*)(hd + 0x0C); if (!readable(nm, 24)) return false;
    static char* seen[64]; static int ns = 0; int i = 0; while (i < ns && seen[i] != hd) ++i;
    if (i == ns && ns < 64 && !strncmp(nm, "HarmUndead", 10)) { seen[ns++] = hd; logf_("prsten prepoznat: %.40s", nm); }
    return !strncmp(nm, "HarmUndeadAura_Base", 19);
}

static void releaseMask() { if (maskSurf) maskSurf->Release(); if (maskTex) maskTex->Release(); maskSurf = 0; maskTex = 0; g_stamped = false; }
static bool resources(IDirect3DDevice9* d) {
    if (!psFill) psFill = compile(d, HLSL_FILL);
    if (!psCut) psCut = compile(d, HLSL_CUT);
    if (!psEdge) psEdge = compile(d, HLSL_EDGE);
    if (!psRing) psRing = compile(d, HLSL_RING);
    if (!psRingM) psRingM = compile(d, HLSL_RINGM);
    if (!maskSurf) {
        IDirect3DSurface9* bb = 0; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) return false;
        D3DSURFACE_DESC sd; bb->GetDesc(&sd); bb->Release(); W = sd.Width; H = sd.Height;
        if (FAILED(d->CreateTexture(W, H, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &maskTex, 0))) return false;
        maskTex->GetSurfaceLevel(0, &maskSurf);
    }
    return psFill && psCut && psEdge && maskSurf;
}

typedef HRESULT(WINAPI* DipFn)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT(WINAPI* EndSceneFn)(IDirect3DDevice9*);
typedef HRESULT(WINAPI* ResetFn)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
static DipFn oDip = 0; static EndSceneFn oEnd = 0; static ResetFn oReset = 0;

// prsten = crtanje sa nasom teksturom 256x8 (odnos 32:1 ostaje i kad igra smanji kvalitet tekstura)
static bool isRingTex(IDirect3DDevice9* d) {
    IDirect3DBaseTexture9* bt = 0; if (FAILED(d->GetTexture(0, &bt)) || !bt) return false;
    bool hit = false;
    if (bt->GetType() == D3DRTYPE_TEXTURE) {
        D3DSURFACE_DESC sd;
        if (SUCCEEDED(((IDirect3DTexture9*)bt)->GetLevelDesc(0, &sd))) hit = sd.Height >= 2 && sd.Width == sd.Height * 32;
    }
    bt->Release();
    if (hit) { static int n = 0; if (!n++) logf_("prsten prepoznat po teksturi"); }
    return hit;
}

static void grabProj(IDirect3DDevice9* d) {   // 3D projekcija i pogled: hvataju se dok igra crta svet (na kraju sveta je ekranska)
    static unsigned n = 0; if (++n & 31) return;
    D3DMATRIX pj; d->GetTransform(D3DTS_PROJECTION, &pj);
    if (pj._44 == 0.0f && fabsf(pj._34) > 0.5f) {
        g_proj3d = pj; d->GetTransform(D3DTS_VIEW, &g_view3d);
        if (!g_projOK) logf_("3D projekcija uhvacena: p11=%.3f p22=%.3f p33=%.3f p34=%.1f view11=%.3f", pj._11, pj._22, pj._33, pj._34, g_view3d._11);
        g_projOK = true;
    }
}
static void mountRing(IDirect3DDevice9* d);
static HRESULT WINAPI hkDip(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc) {
    grabProj(d);
    if (psRing && isRingTex(d)) {
        {
            if (!r_on) return D3D_OK;
            ++c_ring;
            IDirect3DPixelShader9* old = 0; DWORD ab, sb, db, at; float keep[8];
            d->GetPixelShader(&old); d->GetPixelShaderConstantF(0, keep, 2);
            d->GetRenderState(D3DRS_ALPHABLENDENABLE, &ab); d->GetRenderState(D3DRS_SRCBLEND, &sb);
            d->GetRenderState(D3DRS_DESTBLEND, &db); d->GetRenderState(D3DRS_ALPHATESTENABLE, &at);
            float c[8] = { r_size, r_th, (r_type == 1 || r_type == 4) ? 0.19f : 0.0f, (r_type >= 3) ? 1.0f : 0.0f, r_rgb[0], r_rgb[1], r_rgb[2], 1 };
            d->SetPixelShader(psRing); d->SetPixelShaderConstantF(0, c, 2);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA); d->SetRenderState(D3DRS_ALPHATESTENABLE, 0);
            HRESULT rr = oDip(d, t, bv, mi, nv, si, pc);
            d->SetPixelShader(old); d->SetPixelShaderConstantF(0, keep, 2);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, ab); d->SetRenderState(D3DRS_SRCBLEND, sb);
            d->SetRenderState(D3DRS_DESTBLEND, db); d->SetRenderState(D3DRS_ALPHATESTENABLE, at);
            if (old) old->Release();
            return rr;
        }
    }
    HRESULT r = oDip(d, t, bv, mi, nv, si, pc);
    bool mountMask = r_on && g_selfRoot && g_selfRoot != g_selfModel;   // maska siluete treba i za prsten na monti
    if ((!g_on && !mountMask) || !g_ctx || !g_selfModel || !maskSurf || !psFill) return r;
    if (!isSelf(*(void**)((char*)g_ctx + kCtxModel))) return r;
    ++c_self;
    DWORD ab = 0; d->GetRenderState(D3DRS_ALPHABLENDENABLE, &ab);
    if (ab) { ++c_blend; return r; }                      // cestice i sjajevi ne ulaze u siluetu
    DWORD at = 0, ref = 0, ze = 0, cw = 0; IDirect3DSurface9 *rt = 0, *ds = 0; IDirect3DPixelShader9* ps = 0; D3DVIEWPORT9 vp;
    d->GetRenderState(D3DRS_ALPHATESTENABLE, &at); d->GetRenderState(D3DRS_ALPHAREF, &ref);
    d->GetRenderState(D3DRS_ZENABLE, &ze); d->GetRenderState(D3DRS_COLORWRITEENABLE, &cw);
    d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&ds); d->GetPixelShader(&ps); d->GetViewport(&vp);
    HRESULT h1 = d->SetRenderTarget(0, maskSurf); d->SetDepthStencilSurface(0); d->SetViewport(&vp);
    if (FAILED(h1) && c_rtfail++ == 0) logf_("SetRenderTarget nije uspeo hr=%08lX", (long)h1);
    if (!g_stamped) { d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1.0f, 0); g_stamped = true; }
    d->SetRenderState(D3DRS_ZENABLE, 0); d->SetRenderState(D3DRS_ALPHATESTENABLE, 0); d->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    d->SetPixelShader((at && ref >= 8) ? psCut : psFill);
    HRESULT h2 = oDip(d, t, bv, mi, nv, si, pc); if (SUCCEEDED(h2)) ++c_stamp; else if (c_rtfail++ < 3) logf_("crtanje u masku nije uspelo hr=%08lX", (long)h2);
    d->SetRenderTarget(0, rt); d->SetDepthStencilSurface(ds); d->SetViewport(&vp); d->SetPixelShader(ps);
    d->SetRenderState(D3DRS_ALPHATESTENABLE, at); d->SetRenderState(D3DRS_ZENABLE, ze); d->SetRenderState(D3DRS_COLORWRITEENABLE, cw);
    if (rt) rt->Release(); if (ds) ds->Release(); if (ps) ps->Release();
    return r;
}
static void edgePass(IDirect3DDevice9* d) {
    IDirect3DStateBlock9* sb = 0; if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &sb))) return;
    struct V { float x, y, z, w, u, v; } q[4] = {
        { -0.5f, -0.5f, 0, 1, 0, 0 }, { W - 0.5f, -0.5f, 0, 1, 1, 0 }, { -0.5f, H - 0.5f, 0, 1, 0, 1 }, { W - 0.5f, H - 0.5f, 0, 1, 1, 1 } };
    d->SetRenderState(D3DRS_ZENABLE, 0); d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); d->SetRenderState(D3DRS_ALPHATESTENABLE, 0);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA); d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    d->SetRenderState(D3DRS_SCISSORTESTENABLE, 0); d->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    d->SetVertexShader(0); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1); d->SetTexture(0, maskTex); d->SetPixelShader(psEdge);
    d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    float c[8] = { 1.0f / W, 1.0f / H, o_th, 0, o_rgb[0], o_rgb[1], o_rgb[2], 1 }; d->SetPixelShaderConstantF(0, c, 2);
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(V));
    sb->Apply(); sb->Release();
}
static void writeMem(void* at, const void* src, size_t n) {
    DWORD old; VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old); memcpy(at, src, n); VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
}
// ---------- prsten na monti: igra ne crta nas efekat kad je lik uzjahao (efekat zavrsi unutar monte), pa ga crtamo sami ----------
struct RV { float x, y, z, u, v, cx, cy, cw; };
static IDirect3DStateBlock9* g_sb = 0; static unsigned c_mring = 0;
// --- kosti monte: prsten je vezan za stopala (najnize kosti u mirnom polozaju), prati animaciju ---
static bool inv4(const float* m, float* o) {       // opsta inverzija 4x4 (Gauss-Jordan, double)
    double a[4][8]; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { a[i][j] = m[i * 4 + j]; a[i][4 + j] = (i == j); }
    for (int c = 0; c < 4; c++) {
        int p = c; for (int r = c + 1; r < 4; r++) if (fabs(a[r][c]) > fabs(a[p][c])) p = r;
        if (fabs(a[p][c]) < 1e-9) return false;
        if (p != c) for (int j = 0; j < 8; j++) { double t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t; }
        double d = a[c][c]; for (int j = 0; j < 8; j++) a[c][j] /= d;
        for (int r = 0; r < 4; r++) if (r != c) { double f = a[r][c]; if (f != 0) for (int j = 0; j < 8; j++) a[r][j] -= f * a[c][j]; }
    }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o[i * 4 + j] = (float)a[i][4 + j];
    return true;
}
struct FootSet { void* hd = 0; int n = 0; int idx[12]; };
static FootSet g_feet;
static void pickFeet(char* hd) {                   // do 12 kostiju sa najnizim pivotom (noge/kandze), bez korena
    g_feet.hd = hd; g_feet.n = 0;
    unsigned nb = *(unsigned*)(hd + 0x2C); char* ba = *(char**)(hd + 0x30);
    if (!nb || nb > 600 || !readable(ba, nb * 0x58)) return;
    float minz = 1e9f, maxz = -1e9f;
    for (unsigned i = 0; i < nb; i++) { float z = *(float*)(ba + i * 0x58 + 0x4C + 8); if (z < minz) minz = z; if (z > maxz) maxz = z; }
    float lim = minz + 0.18f * (maxz - minz > 0.5f ? (maxz - minz) : 0.5f);
    for (unsigned i = 0; i < nb && g_feet.n < 12; i++) { float z = *(float*)(ba + i * 0x58 + 0x4C + 8); if (z <= lim) g_feet.idx[g_feet.n++] = (int)i; }
}
// trenutni polozaj stopala u prostoru modela: teziste x,y i najnize z
static bool footPos(char* inst, char* hd, const D3DMATRIX& viewRoot, float* ox, float* oy, float* oz) {
    if (g_feet.hd != hd) pickFeet(hd);
    if (!g_feet.n) return false;
    unsigned nb = *(unsigned*)(hd + 0x2C); char* ba = *(char**)(hd + 0x30);
    char* pal = *(char**)(inst + 0x98); if (!pal || !readable(pal, nb * 0x40)) return false;
    float iv[16]; if (!inv4((const float*)&viewRoot, iv)) return false;
    float sx = 0, sy = 0, mz = 1e9f; int c = 0;
    for (int k = 0; k < g_feet.n; k++) {
        int b = g_feet.idx[k]; const float* P = (const float*)(pal + b * 0x40); const float* pv = (const float*)(ba + b * 0x58 + 0x4C);
        float v[3]; for (int j = 0; j < 3; j++) v[j] = pv[0] * P[j] + pv[1] * P[4 + j] + pv[2] * P[8 + j] + P[12 + j];   // pivot * paleta = pogled
        float m[3]; for (int j = 0; j < 3; j++) m[j] = v[0] * iv[j] + v[1] * iv[4 + j] + v[2] * iv[8 + j] + iv[12 + j];  // pogled -> prostor modela
        if (m[0] != m[0] || fabsf(m[0]) > 200 || fabsf(m[1]) > 200 || fabsf(m[2]) > 200) continue;
        sx += m[0]; sy += m[1]; if (m[2] < mz) mz = m[2]; c++;
    }
    if (!c) return false;
    // centar prstena = sredina tela (prosek svih kostiju), visina = najnize stopalo
    float ax = 0, ay = 0; int an = 0;
    for (unsigned b = 0; b < nb; b++) {
        const float* P = (const float*)(pal + b * 0x40); const float* pv = (const float*)(ba + b * 0x58 + 0x4C);
        float v[3]; for (int j = 0; j < 3; j++) v[j] = pv[0] * P[j] + pv[1] * P[4 + j] + pv[2] * P[8 + j] + P[12 + j];
        float m0 = v[0] * iv[0] + v[1] * iv[4] + v[2] * iv[8] + iv[12], m1 = v[0] * iv[1] + v[1] * iv[5] + v[2] * iv[9] + iv[13];
        if (m0 != m0 || m1 != m1 || fabsf(m0) > 200 || fabsf(m1) > 200) continue;
        ax += m0; ay += m1; an++;
    }
    if (an) { *ox = ax / an; *oy = ay / an; } else { *ox = sx / c; *oy = sy / c; }
    *oz = mz; return true;
}
static void mountRing(IDirect3DDevice9* d) {
    if (!r_on || !psRingM) return;
    void* me = selfModel(); if (!me) return;
    void* root = rootOf(me); if (!root || root == me) return;          // ne jase
    char* inst = (char*)root;
    if (!readable(inst + 0xB4, 64) || !readable(inst + 0x2C, 4)) return;
    char* shared = *(char**)(inst + 0x2C); if (!readable(shared + 0x150, 4)) return;
    char* hd = *(char**)(shared + 0x150); if (!readable(hd, 0xC0) || memcmp(hd, "MD20", 4)) return;
    float rad = *(float*)(hd + 0xB8); if (!(rad > 0.3f && rad < 80.f)) rad = 2.0f;
    // telo monte: DUZINA modela (granicna kutija, x = napred) - krila idu u sirinu pa se ne racunaju; za velike modele (vrat+rep) raste sporije
    float* bb = (float*)(hd + 0xA0); float* cb = (float*)(hd + 0xBC);
    float len = bb[3] - bb[0], wid = bb[4] - bb[1], cx = (bb[0] + bb[3]) * 0.5f, cy = 0, h;
    if (len > 0.4f && len < 80.f) {
        float eff = len <= 3.0f ? len : 3.0f + (len - 3.0f) * 0.25f;
        h = 0.92f * eff * m_mult;   // 0.92 = 1.15 * 0.8 (vlasnik: 0.8 je prava velicina)
    } else { float eff = rad <= 3.0f ? rad : 3.0f + (rad - 3.0f) * 0.5f; h = eff * 1.15f * m_mult; cx = 0; }
    static void* seenHd[16]; static int nseen = 0; { int k = 0; while (k < nseen && seenHd[k] != hd) ++k; if (k == nseen && nseen < 16) { seenHd[nseen++] = hd; logf_("monta: sfera=%.2f duzina=%.2f sirina=%.2f visina=%.2f kolizija=%.2fx%.2f centar_x=%.2f -> h=%.2f", rad, len, wid, bb[5] - bb[2], cb[3] - cb[0], cb[4] - cb[1], cx, h); } }
    if (!g_projOK || !readable(inst + 0xF4, 64)) return;
    D3DMATRIX world; memcpy(&world, inst + 0xF4, 64);   // placement * pogled (kOffInstViewRoot)
    if (!g_sb && FAILED(d->CreateStateBlock(D3DSBT_ALL, &g_sb))) return;
    static int logged = 0;
    if (logged++ < 3) logf_("prsten na monti: r=%.2f h=%.2f viewRoot[41..43]=%.1f %.1f %.1f", rad, h, world._41, world._42, world._43);
    g_sb->Capture();
    float z = m_lift; float fx, fy, fz;
    if (footPos(inst, hd, world, &fx, &fy, &fz)) {
        cx = fx; cy = fy; z = fz + m_lift;
        static int fl = 0; if (fl++ < 3) logf_("stopala: n=%d centar=%.2f,%.2f najnize_z=%.2f", g_feet.n, fx, fy, fz);
    }
    RV q[4] = { { cx - h, cy - h, z, 0, 0, 0, 0, 1 }, { cx + h, cy - h, z, 1, 0, 0, 0, 1 }, { cx - h, cy + h, z, 0, 1, 0, 0, 1 }, { cx + h, cy + h, z, 1, 1, 0, 0, 1 } };
    { const float* Wm = (const float*)&world; const float* Vm = (const float*)&g_view3d; const float* Pm = (const float*)&g_proj3d;
      for (int i = 0; i < 4; i++) {
        float a[4] = { q[i].x, q[i].y, q[i].z, 1 }, b[4], c2[4], e[4];
        for (int j = 0; j < 4; j++) b[j] = a[0] * Wm[j] + a[1] * Wm[4 + j] + a[2] * Wm[8 + j] + a[3] * Wm[12 + j];
        for (int j = 0; j < 4; j++) c2[j] = b[0] * Vm[j] + b[1] * Vm[4 + j] + b[2] * Vm[8 + j] + b[3] * Vm[12 + j];
        for (int j = 0; j < 4; j++) e[j] = c2[0] * Pm[j] + c2[1] * Pm[4 + j] + c2[2] * Pm[8 + j] + c2[3] * Pm[12 + j];
        q[i].cx = e[0]; q[i].cy = e[1]; q[i].cw = (e[3] > 1e-4f || e[3] < -1e-4f) ? e[3] : 1e-4f; } }
    float c[8] = { r_size, r_th, (r_type == 1 || r_type == 4) ? 0.19f : 0.0f, (r_type >= 3) ? 1.0f : 0.0f, r_rgb[0], r_rgb[1], r_rgb[2], 1 };
    d->SetVertexShader(0); d->SetFVF(D3DFVF_XYZ | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE2(0) | D3DFVF_TEXCOORDSIZE3(1)); d->SetTexture(0, maskTex);
    d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    D3DMATRIX curP, curV; d->GetTransform(D3DTS_PROJECTION, &curP); d->GetTransform(D3DTS_VIEW, &curV);
    bool curOK = (curP._44 == 0.0f && fabsf(curP._34) > 0.5f);   // perspektiva = ono sto igra koristi za montu
    { static int pl = 0; if (pl++ < 3) logf_("projekcija monta=%d: p11=%.3f p22=%.3f p33=%.4f p43=%.4f | uhvacena p11=%.3f p22=%.3f p33=%.4f p43=%.4f", (int)curOK, curP._11, curP._22, curP._33, curP._43, g_proj3d._11, g_proj3d._22, g_proj3d._33, g_proj3d._43); }
    d->SetTransform(D3DTS_WORLD, &world); d->SetTransform(D3DTS_VIEW, curOK ? &curV : &g_view3d); d->SetTransform(D3DTS_PROJECTION, curOK ? &curP : &g_proj3d);
    d->SetPixelShader(psRingM); d->SetPixelShaderConstantF(0, c, 2);
    d->SetRenderState(D3DRS_ZENABLE, 0); d->SetRenderState(D3DRS_ZWRITEENABLE, 0); d->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); d->SetRenderState(D3DRS_LIGHTING, 0); d->SetRenderState(D3DRS_FOGENABLE, 0);
    d->SetRenderState(D3DRS_ALPHATESTENABLE, 0); d->SetRenderState(D3DRS_STENCILENABLE, 0); d->SetRenderState(D3DRS_SCISSORTESTENABLE, 0);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA); d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    d->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    HRESULT hr = d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(RV));
    if (SUCCEEDED(hr)) ++c_mring;
    static int hl = 0; if (hl++ < 4) logf_("prsten na monti: crtanje hr=%08lX z=%.0f lift=%.2f psRing=%p", (unsigned long)hr, m_z, m_lift, (void*)psRing);
    g_sb->Apply();
}

// ivica se crta na granici svet -> interfejs, da ne prelazi preko menija i mape
typedef void(__cdecl* WorldFn)(void*);
static WorldFn g_origWorld = 0;
static void __cdecl hkWorld(void* wf) {
    g_origWorld(wf);
    char* gx = *(char**)kGxDevicePtr; IDirect3DDevice9* d = gx ? *(IDirect3DDevice9**)(gx + kD3DDeviceField) : 0;
    if (d && g_stamped && maskSurf) {
        if (g_on && psEdge) edgePass(d);
        if (r_on && g_selfRoot && g_selfRoot != g_selfModel) mountRing(d);   // na kraju sveta, bez dubinskog testa; telo monte maskirano
        g_stamped = false;
    }
}
// prsten na monti se crta na kraju prolaza sa scenom (0x4F8EA0), dok je dubinski bafer sveta jos vazeci
typedef void(__fastcall* SceneFn)(void*, void*);
static SceneFn g_origScene = 0;
static void __fastcall hkScene(void* wf, void* edx) { g_mringDone = false; g_origScene(wf, edx); }
static bool hookScene() {
    static const unsigned char expect[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x34 };
    unsigned char* f = (unsigned char*)0x004F8EA0;
    if (memcmp(f, expect, 6)) { logf_("scena: neocekivan pocetak - prsten na monti iskljucen"); return false; }
    unsigned char* tr = (unsigned char*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, f, 6); tr[6] = 0xE9; *(int32_t*)(tr + 7) = (int32_t)((f + 6) - (tr + 11));
    g_origScene = (SceneFn)tr;
    unsigned char jmp[6] = { 0xE9, 0, 0, 0, 0, 0x90 }; *(int32_t*)(jmp + 1) = (int32_t)((unsigned char*)&hkScene - (f + 5));
    writeMem(f, jmp, 6);
    return true;
}
static bool hookWorld() {
    static const unsigned char expect[] = { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00 };
    unsigned char* f = (unsigned char*)0x004FAF90;
    if (memcmp(f, expect, 9)) { logf_("world: neocekivan pocetak - ivica ostaje na kraju frejma"); return false; }
    unsigned char* tr = (unsigned char*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, f, 9); tr[9] = 0xE9; *(int32_t*)(tr + 10) = (int32_t)((f + 9) - (tr + 14));
    g_origWorld = (WorldFn)tr;
    unsigned char jmp[9]; memset(jmp, 0x90, 9); jmp[0] = 0xE9; *(int32_t*)(jmp + 1) = (int32_t)((unsigned char*)&hkWorld - (f + 5));
    writeMem(f, jmp, 9);
    return true;
}
static HRESULT WINAPI hkEndScene(IDirect3DDevice9* d) {
    static unsigned tick = 0; if (++tick % 6 == 0) readAddon();
    if (resources(d)) {
        if (g_on && g_stamped && !g_origWorld) { edgePass(d); g_stamped = false; }
        g_selfModel = selfModel();
        { void* r = g_selfModel ? rootOf(g_selfModel) : 0; if (r != g_selfRoot) logf_("koren modela: %p (lik %p)%s", r, g_selfModel, (r && r != g_selfModel) ? " - MONTURA" : ""); g_selfRoot = r; }
    }
    g_stamped = false;
    ++c_frames; static DWORD last = 0; DWORD t = GetTickCount();
    if (t - last > 30000) {
        logf_("prsten=%u mring=%u", c_ring, c_mring); c_ring = 0; c_mring = 0;
        logf_("on=%d frame=%u batch=%u lik=%u ucrtano=%u providno=%u greske=%u model=%p maska=%ux%u",
              g_on, c_frames, c_batch, c_self, c_stamp, c_blend, c_rtfail, g_selfModel, W, H);
        c_frames = c_batch = c_self = c_stamp = c_blend = 0; last = t;
    }
    return oEnd(d);
}
static HRESULT WINAPI hkReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) { if (g_sb) { g_sb->Release(); g_sb = 0; } releaseMask(); return oReset(d, p); }

// ---------- kacenje ----------
static bool hookBatch() {
    static const unsigned char expect[] = { 0x55, 0x8B, 0xEC };
    unsigned char* f = (unsigned char*)kDrawTriangleBatch;
    if (memcmp(f, expect, 3)) { logf_("batch: neocekivan pocetak %02X %02X %02X - ne kacim", f[0], f[1], f[2]); return false; }
    // prolog bez relativnih adresa, moze da se premesti
    const int n = 6;   // push ebp; mov ebp,esp; sub esp,10h (provereno objdump-om)
    unsigned char* tr = (unsigned char*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(tr, f, n); tr[n] = 0xE9; *(int32_t*)(tr + n + 1) = (int32_t)((f + n) - (tr + n + 5));
    g_origBatch = (BatchFn)tr;
    unsigned char jmp[16]; memset(jmp, 0x90, sizeof jmp); jmp[0] = 0xE9; *(int32_t*)(jmp + 1) = (int32_t)((unsigned char*)&hkBatch - (f + 5));
    writeMem(f, jmp, n);
    return true;
}
static void swapSlot(void** vt, int slot, void* hook, void** orig) { *orig = vt[slot]; writeMem(&vt[slot], &hook, sizeof(void*)); }
static DWORD WINAPI init(LPVOID) {
    logf_("=== start, debug ===");
    IDirect3DDevice9* d = 0;
    for (int i = 0; i < 600 && !d; ++i) {
        Sleep(200);
        char* gx = *(char**)kGxDevicePtr; if (gx) d = *(IDirect3DDevice9**)(gx + kD3DDeviceField);
    }
    if (!d) { logf_("nema D3D uredjaja"); return 0; }
    Sleep(2000);
    logf_("D3D uredjaj %p", d);
    if (!hookBatch()) return 0;
    logf_("batch hook ok");
    if (hookWorld()) logf_("world hook ok");
    if (hookScene()) logf_("scene hook ok");
    void** vt = *(void***)d;
    swapSlot(vt, 82, (void*)&hkDip, (void**)&oDip);
    swapSlot(vt, 42, (void*)&hkEndScene, (void**)&oEnd);
    swapSlot(vt, 16, (void*)&hkReset, (void**)&oReset);
    logf_("Frostworn Highlight ready");
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); loadVer(); g_base = (DWORD)h; g_size = 0x40000; AddVectoredExceptionHandler(0, veh); CreateThread(0, 0, init, 0, 0, 0); }
    return TRUE;
}
