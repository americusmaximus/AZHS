/*
Copyright (c) 2023 - 2026 Americus Maximus

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "Graphics.Basic.hxx"
#include "Mathematics.Basic.hxx"
#include "Renderer.hxx"
#include "RendererValues.hxx"

#include <math.h>
#include <stdio.h>

#define EULER_EXPONENT 2.7182818285f

#define MAX_MESSAGE_BUFFER_LENGTH 512

#define MAX_SETTINGS_BUFFER_LENGTH 80

#define D3DENUM_NO_WHQL_LEVEL       0

using namespace Mathematics;
using namespace Renderer;
using namespace RendererModuleValues;

namespace RendererModule
{
    u32 DAT_6001eedc; // TODO
    u32 DAT_6001eee0; // TODO

    RendererModuleState State;

    // 0x600014a0
    void InitializeViewPort(void)
    {
        State.ViewPort.X0 = 0;
        State.ViewPort.Y0 = 0;
        State.ViewPort.X1 = 0;
        State.ViewPort.Y1 = 0;
    }

    // 0x600018d0
    void ReleaseRendererWindows(void)
    {
        for (u32 x = MIN_WINDOW_INDEX; x < State.Window.Count + MIN_WINDOW_INDEX; x++)
        {
            DestroyGameWindow(x);
        }

        State.Window.Count = 0;
    }

    // 0x60001910
    void SelectObjectReferenceCount(IUnknown* object, const u32 count)
    {
        if (object == NULL) { return; }

        u32 actual = object->AddRef() - 1;

        object->Release();

        if (actual != count)
        {
            while (actual < count) { actual = object->AddRef(); }
            while (count < actual) { actual = object->Release(); }
        }
    }

    BOOL SelectRendererSamplerState(const u32 stage, const D3DSAMPLERSTATETYPE type, const DWORD value)
    {
        BeginRendererScene();
        RenderPackets();

        return State.DX.Device->SetSamplerState(stage, type, value) == D3D_OK;
    }

    // 0x60001b10
    BOOL SelectRendererTextureStage(const u32 stage, const D3DTEXTURESTAGESTATETYPE type, const DWORD value)
    {
        BeginRendererScene();
        RenderPackets();

        return State.DX.Device->SetTextureStageState(stage, type, value) == D3D_OK;
    }

    // 0x60001b40
    BOOL SelectRendererState(const D3DRENDERSTATETYPE type, const DWORD value)
    {
        BeginRendererScene();
        RenderPackets();

        return State.DX.Device->SetRenderState(type, value) == D3D_OK;
    }

    // 0x60001b70
    u32 ToggleRenderer(void)
    {
        if (State.DX.Device->TestCooperativeLevel() == D3D_OK)
        {
            State.DX.Device->Present(NULL, NULL, State.Window.HWND, NULL);

            return RENDERER_MODULE_SUCCESS;
        }
        else
        {
            if (RendererToggleState)
            {
                if (State.Lambdas.ToggleRenderer != NULL) { State.Lambdas.ToggleRenderer(FALSE); }

                RendererToggleState = FALSE;
            }

            while (TRUE)
            {
                if (State.DX.Device->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
                {
                    ReleaseRendererObjects();

                    if (State.DX.Device->Reset(&State.Device.Presentation) == D3D_OK)
                    {
                        if (State.Lambdas.ToggleRenderer != NULL) { State.Lambdas.ToggleRenderer(TRUE); }

                        RendererToggleState = TRUE;

                        return RENDERER_MODULE_SUCCESS;
                    }
                }

                if (State.Lambdas.ToggleRendererWait != NULL) { State.Lambdas.ToggleRendererWait(State.Lambdas.ToggleRendererWaitContext); }

                Sleep(10);
            }
        }
    }

    // 0x60001c40
    BOOL SelectRendererMaterial(const u32 color)
    {
        D3DMATERIAL9 material;
        ZeroMemory(&material, sizeof(D3DMATERIAL9));

        RendererClearColor = color;

        const f32 red = RGBA_GETRED(color) / 255.0f;
        const f32 green = RGBA_GETGREEN(color) / 255.0f;
        const f32 blue = RGBA_GETBLUE(color) / 255.0f;

        material.Diffuse.r = red;
        material.Diffuse.g = green;
        material.Diffuse.b = blue;

        material.Ambient.r = red;
        material.Ambient.g = green;
        material.Ambient.b = blue;

        State.DX.Device->SetMaterial(&material);

        return TRUE;
    }

    // 0x60001d00
    u32 ClearRendererViewPort(const s32 x0, const s32 y0, const s32 x1, const s32 y1, const BOOL window)
    {
        DWORD options = (window == FALSE); // D3DCLEAR_TARGET

        if (State.Device.Capabilities.IsDepthAvailable && State.DX.Surfaces.Bits != 0)
        {
            DWORD state = D3DZB_FALSE;

            State.DX.Device->GetRenderState(D3DRS_ZENABLE, &state);

            if (state != D3DZB_FALSE) { options = options | D3DCLEAR_ZBUFFER; }
        }

        if (State.Device.Capabilities.IsStencilBufferAvailable) { options = options | D3DCLEAR_STENCIL; }

        D3DRECT rect;

        if (x1 == 0)
        {
            rect.x1 = 0;
            rect.y1 = 0;
            rect.x2 = State.DX.Surfaces.Width;
            rect.y2 = State.DX.Surfaces.Height;
        }
        else
        {
            rect.x1 = x0;
            rect.x2 = x0 + x1;
            rect.y1 = y0;
            rect.y2 = y0 + y1;
        }

        return State.DX.Device->Clear(1, &rect, options, RendererClearColor, RendererClearDepth, 0) == D3D_OK;
    }

    // 0x60001dd0
    void InitializeVertexBuffer(void)
    {
        if (State.DX.Device->CreateVertexBuffer(MAX_VERTEX_BUFFER_SIZE,
            D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DFVF_NONE,
            D3DPOOL_DEFAULT, &State.Data.Vertexes.Buffer, NULL) == D3D_OK)
        {
            ZeroMemory(State.Data.Packets.Packets,
                MAX_RENDER_PACKET_COUNT * sizeof(RendererPacket));

            State.Data.Packets.Count = 0;
            State.Data.Vertexes.Index = 0;
            State.Data.Vertexes.Count = 0;
        }
    }

    // 0x60001e10
    BOOL AreRenderPacketsComplete(const D3DPRIMITIVETYPE type, const u32 count)
    {
        BOOL list = FALSE, result = FALSE;

        if (State.Data.Packets.Count != 0)
        {
            if (State.Data.Packets.Packets[State.Data.Packets.Count - 1].Type == type)
            {
                switch (type)
                {
                case D3DPT_POINTLIST:
                case D3DPT_LINELIST:
                case D3DPT_TRIANGLELIST: { list = TRUE; break; }
                case D3DPT_LINESTRIP:
                case D3DPT_TRIANGLESTRIP:
                case D3DPT_TRIANGLEFAN:
                {
                    if (State.Data.Packets.Count + 1 >= MAX_RENDER_PACKET_COUNT) { result = TRUE; } break; }
                }
            }
            else if (State.Data.Packets.Count + 1 >= MAX_RENDER_PACKET_COUNT) { result = TRUE; }
        }

        if (MAX_VERTEX_COUNT < State.Data.Vertexes.Count + count) { result = TRUE; }
        if (MAX_VERTEX_COUNT < State.Data.Vertexes.Index + count) { return TRUE; }

        if (!result)
        {
            u32 items = list
                ? State.Data.Packets.Packets[State.Data.Packets.Count].PrimitiveCount : 0;

            switch (type)
            {
            case D3DPT_LINELIST: { items = items + (count / 2); break; }
            case D3DPT_LINESTRIP: { items = (items - 1) + count; break; }
            case D3DPT_TRIANGLELIST: { items = items + (count / 3);  break; }
            case D3DPT_POINTLIST: { items = items + count; break; }
            case D3DPT_TRIANGLESTRIP:
            case D3DPT_TRIANGLEFAN: { items = (items - 2) + count; break; }
            }

            if (State.Data.MaxPrimitiveCount < items) { return TRUE; }
        }

        return result;
    }

    // 0x60001f20
    void RenderPackets(void)
    {
        BeginRendererScene();

        State.DX.Device->SetFVF(RendererCurrentShader);
        State.DX.Device->SetStreamSource(0, State.Data.Vertexes.Buffer, 0, RendererVertexSize);

        for (u32 x = 0; x < State.Data.Packets.Count; x++)
        {
            const RendererPacket* packet = &State.Data.Packets.Packets[x];

            State.DX.Device->DrawPrimitive(packet->Type, State.Data.Vertexes.Index, packet->PrimitiveCount);

            State.Data.Vertexes.Index += packet->VertexCount;
        }

        State.Data.Packets.Count = 0;
    }

    // 0x60001fd0
    void RenderScene(void)
    {
        RenderPackets();

        State.Data.Packets.Count = 0;
        State.Data.Vertexes.Index = 0;
        State.Data.Vertexes.Count = 0;
    }

    // 0x60001ff0
    void UpdateVertex(RTLVX* vertex)
    {
        if (vertex == NULL) { return; }

        if (RendererShadeMode == RENDERER_MODULE_SHADE_FLAT)
        {
            vertex->Color = GRAPCHICS_COLOR_WHITE;

            return;
        }

        if (State.Settings.IsFogStateActive)
        {
            f32 alpha = 0.0f;
            const f32 value = RendererMinVertexDepth == RendererMaxVertexDepth
                ? vertex->RHW
                : ((1.0f / vertex->RHW - RendererMinVertexDepth)
                    / (RendererMaxVertexDepth - RendererMinVertexDepth));

            if (State.Settings.IsFogActive)
            {
                alpha = RendererFogAlphas[(u32)(value * 255.0f)] * (1.0f / 255.0f);
            }
            else
            {
                switch (RendererFogState)
                {
                case RENDERER_MODULE_FOG_ACTIVE_LINEAR:
                {
                    alpha = 1.0f;
                    if (State.Settings.FogStart != RendererFogEnd && State.Settings.FogStart <= value)
                    {
                        alpha = value <= RendererFogEnd
                            ? ((RendererFogEnd - value) / (RendererFogEnd - State.Settings.FogStart))
                            : 0.0f;
                    }

                    break;
                }
                case RENDERER_MODULE_FOG_ACTIVE_EXP:
                {
                    alpha = 1.0f / powf(EULER_EXPONENT, value * State.Settings.FogDensity);

                    break;
                }
                case RENDERER_MODULE_FOG_ACTIVE_EXP2:
                {
                    alpha = 1.0f / powf(powf(EULER_EXPONENT, value * State.Settings.FogDensity), 2.0f);

                    break;
                }
                default: { return; }
                }
            }

            const s32 fr = (s32)((RendererFogColor >> 16) & 0xFF);
            const s32 fg = (s32)((RendererFogColor >> 8) & 0xFF);
            const s32 fb = (s32)((RendererFogColor >> 0) & 0xFF);

            const u32 va = (vertex->Color >> 24) & 0xFF;
            const s32 vr = (s32)((vertex->Color >> 16) & 0xFF);
            const s32 vg = (s32)((vertex->Color >> 8) & 0xFF);
            const s32 vb = (s32)((vertex->Color >> 0) & 0xFF);

            const u32 rr = (u32)(((s32)(alpha * (f32)(vr - fr)) + fr) & 0xFF);
            const u32 rg = (u32)(((s32)(alpha * (f32)(vg - fg)) + fg) & 0xFF);
            const u32 rb = (u32)(((s32)(alpha * (f32)(vb - fb)) + fb) & 0xFF);

            vertex->Color = (va << 24) | (rr << 16) | (rg << 8) | rb;
        }
    }

    // 0x60002200
    BOOL BeginRendererScene(void)
    {
        if (State.Scene.IsActive) { return TRUE; }

        if (State.DX.Device != NULL)
        {
            if (State.Lock.IsActive) { UnlockGameWindow(NULL); }

            State.Scene.IsActive = State.DX.Device->BeginScene() == D3D_OK;
        }

        return State.Scene.IsActive;
    }

    // 0x60002250
    BOOL AttemptRenderPackets(void)
    {
        if (!State.Scene.IsActive) { return FALSE; }

        if (State.DX.Device != NULL)
        {
            RenderPackets();

            State.Scene.IsActive = State.DX.Device->EndScene() != D3D_OK;
        }

        return State.Scene.IsActive;
    }

    // 0x60002f30
    BOOL RestoreRendererSurfaces(void)
    {
        for (u32 x = 0; x < 5; x++)
        {
            const HRESULT result = State.DX.Device->TestCooperativeLevel();

            if (result == D3DERR_DEVICENOTRESET || result == D3D_OK) { return TRUE; }

            Sleep(100);
        }

        return FALSE;
    }

    // 0x60003170
    s32 AcquireRendererStateIndex(const u32 state)
    {
        s32 indx = 0, sum = 0;

        while (state < ActiveRendererStates[indx].Min || ActiveRendererStates[indx].Max < state)
        {
            sum += ActiveRendererStates[indx].Max - ActiveRendererStates[indx].Min;

            if (++indx >= RENDERER_MAX_ALLOWED_STATE_RANGE_COUNT) { return -1; }
        }

        return state + sum - ActiveRendererStates[indx].Min;
    }

    // 0x600031c0
    void SelectRendererStateValue(const u32 state, void* value)
    {
        const u32 actual = state & RENDERER_MODULE_SELECT_STATE_MASK;
        const u32 stage = MAKETEXTURESTAGEVALUE(state);

        const s32 indx = AcquireRendererStateIndex(actual);

        if (indx >= 0) { State.Renderer.States[indx].Values[stage] = (u32)value; }

        if (State.Lambdas.SelectState != NULL) { State.Lambdas.SelectState(actual, value); }
    }

    // 0x60003270
    void InitializeRendererStates(void)
    {
        ZeroMemory(State.Renderer.States,
            MAX_RENDERER_SAVE_STATE_COUNT * sizeof(TextureStageState));
    }

    // 0x60003ab0
    u32 STDCALLAPI InitializeRendererDeviceSurfacesExecute(const void*, const HWND hwnd, const u32 msg, const u32 wp, const u32 lp, HRESULT* result)
    {
        if (State.Lock.IsActive) { UnlockGameWindow(NULL); }

        AttemptRenderPackets();
        ReleaseRendererWindows();
        ResetTextures();

        if (State.DX.Device != NULL)
        {
            ReleaseRendererObjects();

            while (State.DX.Device->Release()) { }

            State.DX.Device = NULL;
        }

        if (State.DX.Instance != NULL)
        {
            while (State.DX.Instance->Release()) { }

            State.DX.Instance = NULL;
        }

        State.Scene.IsActive = FALSE;

        State.DX.Surfaces.Surfaces[2] = NULL; // TODO
        State.DX.Surfaces.Surfaces[3] = NULL; // TODO

        IsRendererInit = FALSE;
        State.Device.Index = DEFAULT_DEVICE_INDEX;
        State.Lambdas.Log = NULL;
        State.Window.HWND = NULL;

        if (result != NULL)
        {
            SetEvent(State.Mutexes.Surface);

            *result = RENDERER_MODULE_SUCCESS;
        }

        return RENDERER_MODULE_SUCCESS;
    }

    // 0x60003b80
    u32 STDCALLAPI InitializeRendererDeviceExecute(const void*, const HWND hwnd, const u32 msg, const u32 wp, const u32 lp, HRESULT* result)
    {
        u32 bits = 0, width = 0, height = 0;

        const RendererModuleDescriptorDeviceCapabilities* caps =
            &ModuleDescriptor.Capabilities.Capabilities[wp];

        if (caps->IsActive)
        {
            width = caps->Width;
            height = caps->Height;
            bits = caps->Bits;
        }
        else
        {
            width = GRAPHICS_RESOLUTION_640;
            height = GRAPHICS_RESOLUTION_480;
            bits = GRAPHICS_BITS_PER_PIXEL_16;
        }

        D3DFORMAT format = D3DFMT_UNKNOWN;
        HWND window = NULL;
        BOOL windowed = FALSE;

        if (!State.Settings.IsWindowMode) { window = State.Window.HWND; }
        else
        {
            windowed = AcquireRendererDeviceDepthWindowFormat(&width, &height, &bits, &format);

            if (windowed) { window = hwnd; }
        }

        if (!windowed)
        {
            if (!AcquireRendererDeviceScreenDepthFormat(&bits, &format))
            {
                if (result != NULL)
                {
                    SetEvent(State.Mutexes.Device);

                    *result = RENDERER_MODULE_FAILURE;
                }

                return RENDERER_MODULE_FAILURE;
            }
        }

        ZeroMemory(&State.Device.Presentation, sizeof(D3DPRESENT_PARAMETERS));

        State.Device.Presentation.EnableAutoDepthStencil = (State.DX.Surfaces.Bits != 0);
        State.Device.Presentation.hDeviceWindow = window;
        State.Device.Presentation.SwapEffect = D3DSWAPEFFECT_FLIP;
        State.Device.Presentation.MultiSampleType = D3DMULTISAMPLE_NONE;
        State.Device.Presentation.AutoDepthStencilFormat = format;
        State.Device.Presentation.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
        State.Device.Presentation.BackBufferWidth = width;
        State.Device.Presentation.BackBufferHeight = height;

        if (bits == GRAPHICS_BITS_PER_PIXEL_16) { State.Device.Presentation.BackBufferFormat = D3DFMT_R5G6B5; }
        else if (bits == GRAPHICS_BITS_PER_PIXEL_32) { State.Device.Presentation.BackBufferFormat = D3DFMT_X8R8G8B8; }

        State.Device.Presentation.BackBufferCount = lp - 1;
        State.Device.Presentation.Windowed = windowed;

        if (!IsRendererInit)
        {
            if (State.Scene.IsActive)
            {
                ToggleGameWindow();
                SyncGameWindow(RENDERER_MODULE_SYNC_NORMAL);
            }

            ResetTextures();
            ReleaseRendererWindows();
            ReleaseRendererObjects();
            AttemptRenderPackets();
        }

        HRESULT code = D3D_OK;

        while (TRUE)
        {
            code = D3D_OK;
            State.Device.Presentation.BackBufferWidth = width;
            State.Device.Presentation.BackBufferHeight = height;

            code = IsRendererInit
                ? State.DX.Instance->CreateDevice(State.Device.Index,
                    D3DDEVTYPE_HAL, window,
                    D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
                    &State.Device.Presentation, &State.DX.Device)
                : State.DX.Device->Reset(&State.Device.Presentation);

            if (code == D3D_OK || code == D3DERR_OUTOFVIDEOMEMORY) { break; }

            switch (width)
            {
            case GRAPHICS_RESOLUTION_2048: { width = GRAPHICS_RESOLUTION_1600; height = GRAPHICS_RESOLUTION_1200; break; }
            case GRAPHICS_RESOLUTION_1600: { width = GRAPHICS_RESOLUTION_1280; height = GRAPHICS_RESOLUTION_1024; break; }
            case GRAPHICS_RESOLUTION_1280: { width = GRAPHICS_RESOLUTION_1024; height = GRAPHICS_RESOLUTION_768; break; }
            case GRAPHICS_RESOLUTION_1024: { width = GRAPHICS_RESOLUTION_800; height = GRAPHICS_RESOLUTION_600; break; }
            case GRAPHICS_RESOLUTION_800: { width = GRAPHICS_RESOLUTION_640; height = GRAPHICS_RESOLUTION_480; break; }
            }
        }

        u32 exit = RENDERER_MODULE_FAILURE;

        if (code == D3D_OK)
        {
            for (u32 x = 0; x < MAX_DEVICE_CAPABILITIES_COUNT; x++)
            {
                if (ModuleDescriptor.Capabilities.Capabilities[x].Width != 0)
                {
                    ModuleDescriptor.Capabilities.Capabilities[x].Unk03 =
                        State.Device.Presentation.BackBufferCount + 1;
                    ModuleDescriptor.Capabilities.Capabilities[x].Unk04 =
                        State.Device.Presentation.BackBufferCount + 1;

                    if (State.Device.Presentation.EnableAutoDepthStencil)
                    {
                        ModuleDescriptor.Capabilities.Capabilities[x].Unk03++;
                    }
                }
            }

            {
                D3DVIEWPORT9 vp;
                ZeroMemory(&vp, sizeof(D3DVIEWPORT9));

                vp.Width = width;
                vp.Height = height;
                vp.MinZ = 0.0f;
                vp.MaxZ = 1.0f;

                State.DX.Device->SetViewport(&vp);
            }

            BeginRendererScene();

            State.DX.Device->GetBackBuffer(0, 0,
                D3DBACKBUFFER_TYPE_MONO, &State.DX.Surfaces.Surfaces[2]); // TODO

            State.DX.Surfaces.Surfaces[2]->Release(); // TODO

            State.Window.Index = 2;
            State.Window.Surface = State.DX.Surfaces.Surfaces[2]; // TODO

            State.DX.Surfaces.Surfaces[3] = NULL; // TODO
            State.Window.Stencil = NULL;

            State.Device.Capabilities.IsDepthAvailable = FALSE;

            if (State.Device.Presentation.EnableAutoDepthStencil)
            {
                State.Device.Capabilities.IsDepthAvailable = TRUE;

                State.DX.Device->GetDepthStencilSurface(&State.DX.Surfaces.Surfaces[3]); // TODO
                State.DX.Surfaces.Surfaces[3]->Release(); // TODO
            }

            State.DX.Surfaces.Width = width;
            State.DX.Surfaces.Height = height;

            State.Window.Stencil = State.DX.Surfaces.Surfaces[3]; // TODO

            if (State.DX.Formats.Back != State.Device.Presentation.BackBufferFormat)
            {
                AcquireRendererTextureFormats(State.Device.Presentation.BackBufferFormat);
            }

            State.DX.Formats.Back = State.Device.Presentation.BackBufferFormat;

            if (IsRendererInit)
            {
                AcquireRendererDeviceCapabilities();

                State.DX.Device->GetGammaRamp(0, &State.DX.State.Gamma);

                InitializeViewPort();

                if (State.Device.Presentation.EnableAutoDepthStencil && State.DX.Surfaces.Bits != 0)
                {
                    State.Device.Capabilities.IsDepthAvailable = TRUE;

                    if (format == D3DFMT_D15S1 || format == D3DFMT_D24S8 || format == D3DFMT_D24X4S4)
                    {
                        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_FUNCTION, (void*)RENDERER_MODULE_STENCIL_FUNCTION_ALWAYS);
                        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_FAIL_STATE, (void*)RENDERER_MODULE_STENCIL_FAIL_ZERO);
                        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_DEPTH_FAIL_STATE, (void*)RENDERER_MODULE_STENCIL_DEPTH_FAIL_ZERO);
                        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_PASS_STATE, (void*)RENDERER_MODULE_STENCIL_PASS_ZERO);
                        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_STATE, (void*)RENDERER_MODULE_STENCIL_INACTIVE);
                    }
                }

                IsRendererInit = FALSE;
            }

            AcquireRendererDeviceMemorySize();

            if (State.Data.Vertexes.Buffer == NULL) { InitializeVertexBuffer(); }

            exit = RENDERER_MODULE_SUCCESS;
        }

        if (result != NULL)
        {
            SetEvent(State.Mutexes.Device);

            *result = exit;
        }

        return exit;
    }

    // 0x60004010
    BOOL AcquireRendererDeviceDepthWindowFormat(u32* width, u32* height, u32* bits, D3DFORMAT* format)
    {
        u32 target_width = *width;
        u32 target_height = *height;

        HDC hdc = GetDC(NULL);
        const u32 screen_width = GetDeviceCaps(hdc, HORZRES);
        const u32 screen_height = GetDeviceCaps(hdc, VERTRES);
        const u32 screen_bits = GetDeviceCaps(hdc, BITSPIXEL);

        if (screen_bits != GRAPHICS_BITS_PER_PIXEL_16 && screen_bits != GRAPHICS_BITS_PER_PIXEL_32) { return FALSE; }

        if (screen_width < GRAPHICS_RESOLUTION_640) { return FALSE; }

        if (screen_width < target_width) { target_width = screen_width; }
        if (screen_height < target_height) { target_height = screen_height; }

        D3DFORMAT adapter = D3DFMT_UNKNOWN, target = D3DFMT_UNKNOWN;

        if (screen_bits == GRAPHICS_BITS_PER_PIXEL_16) { adapter = D3DFMT_R5G6B5; target = D3DFMT_R5G6B5; }
        else if (screen_bits == GRAPHICS_BITS_PER_PIXEL_32) { adapter = D3DFMT_X8R8G8B8; target = D3DFMT_X8R8G8B8; }

        if (State.DX.Instance->CheckDeviceFormat(State.Device.Index, D3DDEVTYPE_HAL,
            adapter, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE, target) == D3D_OK)
        {
            if (State.DX.Instance->CheckDeviceType(State.Device.Index, D3DDEVTYPE_HAL, adapter, target, TRUE) != D3D_OK) { return FALSE; }
        }

        if (!AcquireRendererDeviceScreenDepthFormatDetails(State.Device.Index, adapter, target, format)) { return FALSE; }

        *width = target_width;
        *height = target_height;
        *bits = screen_bits;

        return TRUE;
    }

    // 0x60004140
    BOOL AcquireRendererDeviceScreenDepthFormat(u32* bits, D3DFORMAT* result)
    {
        const D3DFORMAT x16[MAX_RENDERER_DEVICE_FORMAT_COUNT] = { D3DFMT_R5G6B5, D3DFMT_X8R8G8B8 };
        const D3DFORMAT x32[MAX_RENDERER_DEVICE_FORMAT_COUNT] = { D3DFMT_X8R8G8B8, D3DFMT_R5G6B5 };

        if (State.DX.Instance != NULL)
        {
            const D3DFORMAT* formats = (*bits == GRAPHICS_BITS_PER_PIXEL_32) ? x32 : x16;

            for (u32 x = 0; x < MAX_RENDERER_DEVICE_FORMAT_COUNT; x++)
            {
                if (State.DX.Instance->CheckDeviceType(State.Device.Index,
                    D3DDEVTYPE_HAL, formats[x], formats[x], FALSE) == D3D_OK)
                {
                    if (State.DX.Instance->CheckDeviceFormat(State.Device.Index,
                        D3DDEVTYPE_HAL, formats[x], D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE, formats[x]) == D3D_OK)
                    {
                        if (AcquireRendererDeviceScreenDepthFormatDetails(State.Device.Index, formats[x], formats[x], result))
                        {
                            *bits = formats[x] == D3DFMT_R5G6B5
                                ? GRAPHICS_BITS_PER_PIXEL_16
                                : GRAPHICS_BITS_PER_PIXEL_32;

                            return TRUE;
                        }
                    }
                }
            }
        }

        return FALSE;
    }

    // 0x60004210
    void AcquireRendererDeviceMemorySize(void)
    {
        ModuleDescriptor.MemoryType = RENDERER_MODULE_TEXTURE_LOCATION_SYSTEM_MEMORY;
        ModuleDescriptor.MemorySize = State.DX.Device->GetAvailableTextureMem();

        if (MIN_SIMULTANEOUS_TEXTURE_COUNT < MaxRendererSimultaneousTextures)
        {
            ModuleDescriptor.MemorySize /= MaxRendererSimultaneousTextures;
        }
    }

    // 0x60004250
    void ReleaseRendererObjects(void)
    {
        if (State.DX.Surfaces.Surfaces[3] != NULL) // TODO
        {
            State.DX.Surfaces.Surfaces[3]->Release(); // TODO
            State.DX.Surfaces.Surfaces[3] = NULL; // TODO
        }

        if (State.DX.Surfaces.Surfaces[2] != NULL) // TODO
        {
            State.DX.Surfaces.Surfaces[2]->Release(); // TODO
            State.DX.Surfaces.Surfaces[2] = NULL; // TODO
        }

        for (s32 x = (MAX_ACTIVE_SURFACE_COUNT - 1); x >= 0; x--)
        {
            if (State.DX.Surfaces.Surfaces[x] != NULL)
            {
                State.DX.Surfaces.Surfaces[x]->Release();
                State.DX.Surfaces.Surfaces[x] = NULL;
            }
        }

        if (State.Data.Vertexes.Buffer != NULL)
        {
            while (State.Data.Vertexes.Buffer->Release()) { }

            State.Data.Vertexes.Buffer = NULL;
        }
    }

    // 0x600042e0
    void ReleaseRendererModule(void)
    {
        RestoreGameWindow();
    }

    // 0x600042f0
    u32 AcquireRendererDeviceCount(void)
    {
        State.Devices.Count = State.DX.Instance->GetAdapterCount();

        if (State.Devices.Count == 0) { return State.Devices.Count; }

        const static D3DFORMAT formats[MAX_RENDERER_DEVICE_FORMAT_COUNT] = { D3DFMT_R5G6B5, D3DFMT_X1R5G5B5 };

        u32 count = 0;
        for (u32 x = 0; x < State.Devices.Count; x++)
        {
            BOOL found = FALSE;

            for (u32 xx = 0; xx < MAX_RENDERER_DEVICE_FORMAT_COUNT; xx++)
            {
                if (State.DX.Instance->CheckDeviceType(x, D3DDEVTYPE_HAL, formats[xx], formats[xx], FALSE) == D3D_OK) { found = TRUE; break; }
            }

            if (found)
            {
                D3DADAPTER_IDENTIFIER9 identifier;
                ZeroMemory(&identifier, sizeof(D3DADAPTER_IDENTIFIER9));

                State.DX.Instance->GetAdapterIdentifier(x, D3DENUM_NO_WHQL_LEVEL, &identifier);

                strncpy_s(State.Devices.Enumeration.Names[count++],
                    identifier.Description, MAX_RENDERER_MODULE_DEVICE_LONG_NAME_LENGTH);
            }
        }

        State.Devices.Count = count;

        return State.Devices.Count;
    }

    // 0x600043e0
    BOOL AcquireRendererDeviceScreenDepthFormatDetails(const u32 device, const D3DFORMAT adapter, const D3DFORMAT target, D3DFORMAT* result)
    {
        const D3DFORMAT x16[MAX_RENDERER_DEVICE_DEPTH_FORMAT_COUNT] =
        { D3DFMT_D16, D3DFMT_D32, D3DFMT_D24S8, D3DFMT_D24X8, D3DFMT_D24X4S4 };
        const D3DFORMAT x32[MAX_RENDERER_DEVICE_DEPTH_FORMAT_COUNT] =
        { D3DFMT_D32, D3DFMT_D24S8, D3DFMT_D24X8, D3DFMT_D24X4S4, D3DFMT_D16 };

        const D3DFORMAT* formats = NULL;

        switch (State.DX.Surfaces.Bits)
        {
        case GRAPHICS_BITS_PER_PIXEL_16: { formats = x16; break; }
        case GRAPHICS_BITS_PER_PIXEL_32: { formats = x32; break; }
        default: { return TRUE; }
        }

        for (u32 x = 0; x < MAX_RENDERER_DEVICE_DEPTH_FORMAT_COUNT; x++)
        {
            if (State.DX.Instance->CheckDeviceFormat(device, D3DDEVTYPE_HAL, adapter, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, formats[x]) == D3D_OK)
            {
                if (State.DX.Instance->CheckDepthStencilMatch(device, D3DDEVTYPE_HAL, adapter, target, formats[x]) == D3D_OK)
                {
                    switch (formats[x])
                    {
                    case D3DFMT_D32:
                    case D3DFMT_D24S8:
                    case D3DFMT_D24X8:
                    case D3DFMT_D24X4S4: { State.DX.Surfaces.Bits = GRAPHICS_BITS_PER_PIXEL_32; break; }
                    case D3DFMT_D15S1: { State.DX.Surfaces.Bits = GRAPHICS_BITS_PER_PIXEL_16; State.Device.Capabilities.IsStencilBufferAvailable = TRUE; break; }
                    case D3DFMT_D16: { State.DX.Surfaces.Bits = GRAPHICS_BITS_PER_PIXEL_16; break; }
                    }

                    *result = formats[x];

                    return TRUE;
                }
            }
        }

        *result = D3DFMT_UNKNOWN;

        return FALSE;
    }

    // 0x60004550
    void AcquireRendererDeviceFormats(void)
    {
        ModuleDescriptor.Capabilities.Capabilities = ModuleDescriptorDeviceCapabilities;
        ZeroMemory(ModuleDescriptor.Capabilities.Capabilities,
            MAX_DEVICE_CAPABILITIES_COUNT * sizeof(RendererModuleDescriptorDeviceCapabilities));

        u32 count = MIN_ACTUAL_DEVICE_CAPABILITIES_INDEX;
        const D3DFORMAT formats[RENDERER_ADAPTER_FORMAT_CHECK_COUNT] =
        { D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_X1R5G5B5, D3DFMT_R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8 };

        for (u32 x = 0; x < RENDERER_ADAPTER_FORMAT_CHECK_COUNT; x++)
        {
            const u32 modes = State.DX.Instance->GetAdapterModeCount(State.Device.Index, formats[x]);
            for (u32 xx = 0; xx < modes; xx++)
            {
                D3DDISPLAYMODE mode;
                ZeroMemory(&mode, sizeof(D3DDISPLAYMODE));

                State.DX.Instance->EnumAdapterModes(State.Device.Index, formats[x], xx, &mode);

                const u32 format = AcquireRendererDeviceFormat(mode.Format);
                const u32 bits = AcquireRendererDeviceFormatSize(mode.Format, RendererDeviceFormatSizeBits);

                if (format != RENDERER_PIXEL_FORMAT_NONE && bits != 0
                    && mode.Width >= GRAPHICS_RESOLUTION_640 && mode.Height >= GRAPHICS_RESOLUTION_480)
                {
                    if (mode.Width == GRAPHICS_RESOLUTION_640
                        && mode.Height == GRAPHICS_RESOLUTION_480
                        && bits == GRAPHICS_BITS_PER_PIXEL_16)
                    {
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Width = mode.Width;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Height = mode.Height;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Bits = bits;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Format = format;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].IsActive = TRUE;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Unk03 = 3;
                        ModuleDescriptor.Capabilities.Capabilities[RENDERER_RESOLUTION_MODE_640_480_16].Unk04 = 2;
                    }
                    else if (count < MAX_DEVICE_CAPABILITIES_COUNT)
                    {
                        ModuleDescriptor.Capabilities.Capabilities[count].Width = mode.Width;
                        ModuleDescriptor.Capabilities.Capabilities[count].Height = mode.Height;
                        ModuleDescriptor.Capabilities.Capabilities[count].Bits = bits;
                        ModuleDescriptor.Capabilities.Capabilities[count].Format = format;
                        ModuleDescriptor.Capabilities.Capabilities[count].IsActive = TRUE;
                        ModuleDescriptor.Capabilities.Capabilities[count].Unk03 = 3;
                        ModuleDescriptor.Capabilities.Capabilities[count].Unk04 = 2;

                        count++;
                    }
                }
            }
        }

        ModuleDescriptor.Capabilities.Count = count;
    }

    // 0x60004800
    void InitializeRendererState(void)
    {
        if (State.Device.SubType != 21) { SelectRendererTransforms(1.0f, 65535.0f); }

        State.DX.Device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        State.DX.Device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        State.DX.Device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        State.DX.Device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        State.DX.Device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        State.DX.Device->SetRenderState(D3DRS_ALPHAREF, 0);

        if (!State.Device.Capabilities.IsDepthAvailable || State.DX.Surfaces.Bits == 0)
        {
            State.DX.Device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
            State.DX.Device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            State.DX.Device->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
        }
        else
        {
            State.DX.Device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
            State.DX.Device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
            State.DX.Device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        }

        State.DX.Device->SetSamplerState(RENDERER_TEXTURE_STAGE_0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        State.DX.Device->SetSamplerState(RENDERER_TEXTURE_STAGE_0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);

        if (!State.Device.Capabilities.IsModulateBlending)
        {
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        }
        else
        {
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            State.DX.Device->SetTextureStageState(RENDERER_TEXTURE_STAGE_0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        }

        State.DX.Device->SetSamplerState(RENDERER_TEXTURE_STAGE_0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        State.DX.Device->SetSamplerState(RENDERER_TEXTURE_STAGE_0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

        State.DX.Device->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
        State.DX.Device->SetRenderState(D3DRS_CLIPPING, 0);
        State.DX.Device->SetRenderState(D3DRS_LIGHTING, 0);

        {
            const char* value = getenv(RENDERER_MODULE_WIRE_FRAME_DX8_ENVIRONMENT_PROPERTY_NAME);

            State.DX.Device->SetRenderState(D3DRS_FILLMODE,
                (value == NULL || atoi(value) == 0) ? D3DFILL_SOLID : D3DFILL_WIREFRAME);
        }

        State.DX.Device->SetRenderState(D3DRS_DITHERENABLE, FALSE); // ORIGINAL: TRUE
        State.DX.Device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
        State.DX.Device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        State.DX.Device->SetRenderState(D3DRS_FOGCOLOR, 0x00ffffff);
        State.DX.Device->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
        State.DX.Device->SetRenderState(D3DRS_FOGVERTEXMODE, 0);

        {
            const f32 value = 0.0f;
            State.DX.Device->SetRenderState(D3DRS_FOGSTART, *(DWORD*)(&value));
        }

        {
            const f32 value = 1.0f; // ORIGINAL: 0x00000001
            State.DX.Device->SetRenderState(D3DRS_FOGEND, *(DWORD*)(&value));
        }

        State.DX.Device->SetRenderState(D3DRS_TEXTUREFACTOR, GRAPCHICS_COLOR_WHITE);

        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_FILTER_STATE, (void*)RENDERER_MODULE_TEXTURE_FILTER_LENEAR);
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_MIP_FILTER_STATE, (void*)RENDERER_MODULE_TEXTURE_MIP_FILTER_POINT);
    }

    // 0x60004b80
    u32 SelectRendererTransforms(const f32 zNear, const f32 zFar)
    {
        if ((zFar <= zNear) != (zFar == zNear)) { return TRUE; }

        D3DMATRIX world;

        world._11 = 1.0f;
        world._12 = 0.0f;
        world._13 = 0.0f;
        world._14 = 0.0f;

        world._21 = 0.0f;
        world._22 = 1.0f;
        world._23 = 0.0f;
        world._24 = 0.0f;

        world._31 = 0.0f;
        world._32 = 0.0f;
        world._33 = 1.0f;
        world._34 = 0.0f;

        world._41 = 0.0f;
        world._42 = 0.0f;
        world._43 = 0.0f;
        world._44 = 1.0f;

        D3DMATRIX view;

        view._11 = 1.0f;
        view._12 = 0.0f;
        view._13 = 0.0f;
        view._14 = 0.0f;

        view._21 = 0.0f;
        view._22 = 1.0f;
        view._23 = 0.0f;
        view._24 = 0.0f;

        view._31 = 0.0f;
        view._32 = 0.0f;
        view._33 = 1.0f;
        view._34 = 0.0f;

        view._41 = 0.0f;
        view._42 = 0.0f;
        view._43 = 0.0f;
        view._44 = 1.0f;

        D3DMATRIX projection;

        projection._11 = 1.0f;
        projection._12 = 0.0f;
        projection._13 = 0.0f;
        projection._14 = 0.0f;

        projection._21 = 0.0f;
        projection._22 = 1.0f;
        projection._23 = 0.0f;
        projection._24 = 0.0f;

        projection._31 = 0.0f;
        projection._32 = 0.0f;
        projection._33 = 1.0f;
        projection._34 = 0.0f;

        projection._41 = 0.0f;
        projection._42 = 0.0f;
        projection._43 = 0.0f;
        projection._44 = 1.0f;

        HRESULT result = State.DX.Device->SetTransform(D3DTS_WORLD, &world);

        if (result == D3D_OK)
        {
            result = State.DX.Device->SetTransform(D3DTS_VIEW, &view);

            if (result == D3D_OK)
            {
                projection._44 = zNear;
                projection._34 = 1.0f;
                projection._33 = zNear / (zFar - zNear) + 1.0f;
                projection._43 = 0.0f;

                result = State.DX.Device->SetTransform(D3DTS_PROJECTION, &projection);
            }
        }

        return result;
    }

    // 0x60004df0
    void AcquireRendererTextureFormats(const D3DFORMAT format)
    {
        for (u32 x = 0; x < MAX_TEXTURE_FORMAT_COUNT; x++)
        {
            State.Textures.Formats[x] = AcquireRendererTextureFormat(x);
        };

        for (u32 xx = 0; xx < MAX_TEXTURE_FORMAT_COUNT; xx++)
        {
            if (State.Textures.Formats[xx] != D3DFMT_UNKNOWN)
            {
#ifdef SUPPORT_PALETTE_TEXTURES
                if (State.Textures.Formats[xx] == D3DFMT_P8) { continue; }
#endif

                if (State.DX.Instance->CheckDeviceFormat(0, D3DDEVTYPE_HAL,
                    format, D3DUSAGE_NONE, D3DRTYPE_TEXTURE, State.Textures.Formats[xx]) != D3D_OK)
                {
                    State.Textures.Formats[xx] = D3DFMT_UNKNOWN;
                }
            }
        }

        for (u32 xxx = 0; xxx < MAX_TEXTURE_FORMAT_COUNT; xxx++)
        {
            RendererTextureFormatStates[xxx] = State.Textures.Formats[xxx] != D3DFMT_UNKNOWN;
        }
    }

    // 0x60005080
    D3DFORMAT AcquireRendererTextureFormat(const u32 format)
    {
        switch (format)
        {
        case RENDERER_PIXEL_FORMAT_P8: { return D3DFMT_P8; }
        case RENDERER_PIXEL_FORMAT_R5G5B5: { return D3DFMT_A1R5G5B5; }
        case RENDERER_PIXEL_FORMAT_R5G6B5: { return D3DFMT_R5G6B5; }
        case RENDERER_PIXEL_FORMAT_R8G8B8: { return D3DFMT_R8G8B8; }
        case RENDERER_PIXEL_FORMAT_A8R8G8B8: { return D3DFMT_A8R8G8B8; }
        case RENDERER_PIXEL_FORMAT_R4G4B4: { return D3DFMT_A4R4G4B4; }
        case RENDERER_PIXEL_FORMAT_A4L4: { return D3DFMT_A4L4; }
        case RENDERER_PIXEL_FORMAT_A8P8: { return D3DFMT_A8P8; }
        case RENDERER_PIXEL_FORMAT_YUV2: { return D3DFMT_YUY2; }
        case RENDERER_PIXEL_FORMAT_A1R5G5B5: { return D3DFMT_X1R5G5B5; }
        case RENDERER_PIXEL_FORMAT_DXT1: { return D3DFMT_DXT1; }
        case RENDERER_PIXEL_FORMAT_DXT3: { return D3DFMT_DXT3; }
        case RENDERER_PIXEL_FORMAT_DXT5: { return D3DFMT_DXT5; }
        case RENDERER_PIXEL_FORMAT_V8U8: { return D3DFMT_V8U8; }
        case RENDERER_PIXEL_FORMAT_BUMPDUDV_1: { return D3DFMT_L6V5U5; }
        case RENDERER_PIXEL_FORMAT_A8: { return D3DFMT_A8; }
        case RENDERER_PIXEL_FORMAT_L8: { return D3DFMT_L8; }
        case RENDERER_PIXEL_FORMAT_A8L8: { return D3DFMT_A8L8; }
        case RENDERER_PIXEL_FORMAT_D16: { return D3DFMT_D16; }
        case RENDERER_PIXEL_FORMAT_D24S8: { return D3DFMT_D24S8; }
        case RENDERER_PIXEL_FORMAT_D16L: { return D3DFMT_D16_LOCKABLE; }
        case RENDERER_PIXEL_FORMAT_D32: { return D3DFMT_D32; }
        case RENDERER_PIXEL_FORMAT_D15S1: { return D3DFMT_D15S1; }
        case RENDERER_PIXEL_FORMAT_D24X8: { return D3DFMT_D24X8; }
        case RENDERER_PIXEL_FORMAT_D24X4S4: { return D3DFMT_D24X4S4; }
        }

        return D3DFMT_UNKNOWN;
    }

    // 0x600051c0
    u32 AcquireRendererDeviceFormat(const D3DFORMAT format)
    {
        switch (format)
        {
        case D3DFMT_UNKNOWN:
        case D3DFMT_UNKNOWN_1:
        case D3DFMT_UNKNOWN_2:
        case D3DFMT_UNKNOWN_3:
        case D3DFMT_UNKNOWN_4:
        case D3DFMT_UNKNOWN_5:
        case D3DFMT_UNKNOWN_6:
        case D3DFMT_UNKNOWN_7:
        case D3DFMT_UNKNOWN_8:
        case D3DFMT_UNKNOWN_9:
        case D3DFMT_UNKNOWN_10:
        case D3DFMT_UNKNOWN_11:
        case D3DFMT_UNKNOWN_12:
        case D3DFMT_UNKNOWN_13:
        case D3DFMT_UNKNOWN_14:
        case D3DFMT_UNKNOWN_15:
        case D3DFMT_UNKNOWN_16:
        case D3DFMT_UNKNOWN_17:
        case D3DFMT_UNKNOWN_18:
        case D3DFMT_UNKNOWN_19:
        case D3DFMT_UNKNOWN_42:
        case D3DFMT_UNKNOWN_43:
        case D3DFMT_UNKNOWN_44:
        case D3DFMT_UNKNOWN_45:
        case D3DFMT_UNKNOWN_46:
        case D3DFMT_UNKNOWN_47:
        case D3DFMT_UNKNOWN_48:
        case D3DFMT_UNKNOWN_49:
        case D3DFMT_L8: { return RENDERER_PIXEL_FORMAT_L8; }
        case D3DFMT_R8G8B8: { return RENDERER_PIXEL_FORMAT_R8G8B8; }
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8: { return RENDERER_PIXEL_FORMAT_A8R8G8B8; }
        case D3DFMT_R5G6B5: { return RENDERER_PIXEL_FORMAT_R5G6B5; }
        case D3DFMT_X1R5G5B5: { return RENDERER_PIXEL_FORMAT_A1R5G5B5; }
        case D3DFMT_A1R5G5B5: { return RENDERER_PIXEL_FORMAT_R5G5B5; }
        case D3DFMT_A4R4G4B4: { return RENDERER_PIXEL_FORMAT_R4G4B4; }
        case D3DFMT_A8: { return RENDERER_PIXEL_FORMAT_A8; }
        case D3DFMT_A8P8: { return RENDERER_PIXEL_FORMAT_A8P8; }
        case D3DFMT_P8: { return RENDERER_PIXEL_FORMAT_P8; }
        case D3DFMT_A8L8: { return RENDERER_PIXEL_FORMAT_A8L8; }
        case D3DFMT_A4L4: { return RENDERER_PIXEL_FORMAT_A4L4; }
        case D3DFMT_V8U8: { return RENDERER_PIXEL_FORMAT_V8U8; }
        case D3DFMT_L6V5U5: { return RENDERER_PIXEL_FORMAT_BUMPDUDV_1; }
        case D3DFMT_D16_LOCKABLE: { return RENDERER_PIXEL_FORMAT_D16L; }
        case D3DFMT_D32: { return RENDERER_PIXEL_FORMAT_D32; }
        case D3DFMT_D15S1: { return RENDERER_PIXEL_FORMAT_D15S1; }
        case D3DFMT_UNKNOWN_74:
        case D3DFMT_D24S8: { return RENDERER_PIXEL_FORMAT_D24S8; }
        case D3DFMT_D24X8: { return RENDERER_PIXEL_FORMAT_D24X8; }
        case D3DFMT_D24X4S4: { return RENDERER_PIXEL_FORMAT_D24X4S4; }
        case D3DFMT_D16: { return RENDERER_PIXEL_FORMAT_D16; }
        case D3DFMT_DXT1: { return RENDERER_PIXEL_FORMAT_DXT1; }
        case D3DFMT_YUY2: { return RENDERER_PIXEL_FORMAT_YUV2; }
        case D3DFMT_DXT3: { return RENDERER_PIXEL_FORMAT_DXT3; }
        case D3DFMT_DXT5: { return RENDERER_PIXEL_FORMAT_DXT5; }
        }

        return RENDERER_PIXEL_FORMAT_NONE;
    }

    // 0x60005350
    u32 AcquireRendererDeviceFormatSize(const D3DFORMAT format, const RendererDeviceFormatSize size)
    {
        u32 bits = 0, bytes = 0;

        switch (format)
        {
        case D3DFMT_UNKNOWN:
        case D3DFMT_UNKNOWN_1:
        case D3DFMT_UNKNOWN_2:
        case D3DFMT_UNKNOWN_3:
        case D3DFMT_UNKNOWN_4:
        case D3DFMT_UNKNOWN_5:
        case D3DFMT_UNKNOWN_6:
        case D3DFMT_UNKNOWN_7:
        case D3DFMT_UNKNOWN_8:
        case D3DFMT_UNKNOWN_9:
        case D3DFMT_UNKNOWN_10:
        case D3DFMT_UNKNOWN_11:
        case D3DFMT_UNKNOWN_12:
        case D3DFMT_UNKNOWN_13:
        case D3DFMT_UNKNOWN_14:
        case D3DFMT_UNKNOWN_15:
        case D3DFMT_UNKNOWN_16:
        case D3DFMT_UNKNOWN_17:
        case D3DFMT_UNKNOWN_18:
        case D3DFMT_UNKNOWN_19:
        case D3DFMT_A8:
        case D3DFMT_P8:
        case D3DFMT_UNKNOWN_42:
        case D3DFMT_UNKNOWN_43:
        case D3DFMT_UNKNOWN_44:
        case D3DFMT_UNKNOWN_45:
        case D3DFMT_UNKNOWN_46:
        case D3DFMT_UNKNOWN_47:
        case D3DFMT_UNKNOWN_48:
        case D3DFMT_UNKNOWN_49:
        case D3DFMT_L8:
        case D3DFMT_A4L4: { bits = GRAPHICS_BITS_PER_PIXEL_8; bytes = 1; break; }
        case D3DFMT_R8G8B8: { bits = GRAPHICS_BITS_PER_PIXEL_24; bytes = 3; break; }
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
        case D3DFMT_D32:
        case D3DFMT_UNKNOWN_74:
        case D3DFMT_D24S8:
        case D3DFMT_D24X8:
        case D3DFMT_D24X4S4: { bits = GRAPHICS_BITS_PER_PIXEL_32; bytes = 4; break; }
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
        case D3DFMT_A4R4G4B4:
        case D3DFMT_A8P8:
        case D3DFMT_A8L8:
        case D3DFMT_V8U8:
        case D3DFMT_L6V5U5:
        case D3DFMT_D16_LOCKABLE:
        case D3DFMT_D15S1:
        case D3DFMT_D16: { bits = GRAPHICS_BITS_PER_PIXEL_16; bytes = 2; break; }
        case D3DFMT_DXT1: { bits = GRAPHICS_BITS_PER_PIXEL_8; bytes = 4; break; }
        case D3DFMT_DXT3:
        case D3DFMT_DXT5: { bits = GRAPHICS_BITS_PER_PIXEL_16; bytes = 8; break; }
        }

        return size == RendererDeviceFormatSizeBits ? bits : bytes;
    }

    // 0x600076f0
    void SelectRendererFogAlphas(const u8* input, u8* output)
    {
        if (input == NULL || output == NULL) { return; }

        for (u32 x = 0; x < MAX_INPUT_FOG_ALPHA_COUNT; x++)
        {
            u8 current = input[x];
            u8 next = input[Clamp<u32>(x + 1, 0, MAX_INPUT_FOG_ALPHA_COUNT - 1)];

            output[x * 4 + 0] = current;
            output[x * 4 + 1] = (u8)((s32)current + (s32)(0.33f * (next - current)));
            output[x * 4 + 2] = (u8)((s32)current + (s32)(0.67f * (next - current)));
            output[x * 4 + 3] = next;
        }
    }

    // 0x60007af0
    RendererTexture* AllocateRendererTexture(void)
    {
        return AllocateRendererTexture(sizeof(RendererTexture));
    }

    // 0x60007b00
    BOOL UpdateRendererTexture(RendererTexture* tex, const u32* pixels, const u32* palette)
    {
        if (tex == NULL) { return FALSE; }
        if (pixels == NULL && palette == NULL) { return FALSE; }

#ifdef SUPPORT_PALETTE_TEXTURES
        if (tex->IsPalette)
        {
            BOOL update = FALSE;
            if (palette != NULL)
            {
                update = TRUE;
                for (u32 x = 0; x < MAX_TEXTURE_PALETTE_COLOR_COUNT; x++)
                {
                    tex->PaletteEntries[x].peRed = (u8)RGBA_GETRED(palette[x]);
                    tex->PaletteEntries[x].peGreen = (u8)RGBA_GETGREEN(palette[x]);
                    tex->PaletteEntries[x].peBlue = (u8)RGBA_GETBLUE(palette[x]);
                    tex->PaletteEntries[x].peFlags = (u8)RGBA_GETALPHA(palette[x]);
                }
            }

            if (pixels != NULL)
            {
                update = TRUE;
                CopyMemory(tex->PalettePixels, pixels, tex->PixelCount);
            }

            if (update)
            {
                for (u32 x = 0; x < tex->PixelCount; x++)
                {
                    const u32 indx = tex->PalettePixels[x];
                    if (indx == (MAX_TEXTURE_PALETTE_COLOR_COUNT - 1))
                    {
                        tex->Pixels[x] = 0x00000000;
                    }
                    else
                    {
                        const u32 a = tex->PaletteEntries[indx].peFlags;
                        const u32 r = tex->PaletteEntries[indx].peRed;
                        const u32 g = tex->PaletteEntries[indx].peGreen;
                        const u32 b = tex->PaletteEntries[indx].peBlue;

                        tex->Pixels[x] = (a << 24) | (r << 16) | (g << 8) | b;
                    }
                }
            }
        }

        u32* pix = tex->IsPalette ? tex->Pixels : (u32*)pixels;
#else

        if (palette != NULL) { if (!UpdateRendererTexturePalette(tex, palette)) { return FALSE; } }

        if (pixels == NULL) { return TRUE; }

        u32* pix = (u32*)pixels;

#endif

        if (tex->PixelFormat == RENDERER_PIXEL_FORMAT_DXT1
            || tex->PixelFormat == RENDERER_PIXEL_FORMAT_DXT3)
        {
            const u8 v0 = *(u8*)((addr)pix + (addr)0);
            const u8 v1 = *(u8*)((addr)pix + (addr)1);

            if ((v0 == 24 && v1 == 251) || (v0 == 26 && v1 == 251)) // TODO
            {
                pix = (u32*)((addr)pix + RENDERER_MODULE_TEXTURE_DXT_FORMAT_OFFSET);
            }
        }

        for (u32 x = 0; x <= tex->MipMapCount; x++)
        {
            IDirect3DSurface9* surface = NULL;
            tex->Texture->GetSurfaceLevel(x, &surface);

            D3DSURFACE_DESC desc;
            ZeroMemory(&desc, sizeof(D3DSURFACE_DESC));

            surface->GetDesc(&desc);

            D3DLOCKED_RECT lock;
            ZeroMemory(&lock, sizeof(D3DLOCKED_RECT));

            surface->LockRect(&lock, NULL, D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY);
            surface->UnlockRect();

            RECT rect;
            ZeroMemory(&rect, sizeof(RECT));

            rect.right = desc.Width;
            rect.bottom = desc.Height;

            if (D3DXLoadSurfaceFromMemory(surface,
                NULL, &rect, pix, tex->TextureFormat, lock.Pitch,
                NULL, &rect, D3DX_FILTER_NONE, GRAPCHICS_COLOR_BLACK) != D3D_OK)
            {
                surface->Release();

                return FALSE;
            }

            surface->Release();

            pix = (u32*)((addr)pix + (addr)(lock.Pitch * desc.Height));
        }

        return TRUE;
    }

    // 0x60007e60
    HRESULT InitializeRendererTexture(RendererTexture* tex)
    {
        const HRESULT result = State.DX.Device->CreateTexture(tex->Width, tex->Height,
            tex->MipMapCount + 1, D3DUSAGE_NONE, tex->TextureFormat, D3DPOOL_MANAGED, &tex->Texture, NULL);

        if (result == D3D_OK) { tex->MemoryType = RENDERER_MODULE_TEXTURE_LOCATION_NON_LOCAL_VIDEO_MEMORY; }

        return result;
    }

    // 0x60007ea0
    s32 AcquireSettingsValue(const s32 value, const char* section, const char* name)
    {
        char buffer[MAX_SETTINGS_BUFFER_LENGTH];

        sprintf(buffer, "%s_%s", section, name);

        const char* tv = getenv(buffer);

        if (tv == NULL)
        {
            sprintf(buffer, "THRASH_%s", name);

            const char* ttv = getenv(buffer);

            return ttv == NULL ? value : atoi(ttv);
        }

        return atoi(tv);
    }

    // 0x60007f10
    void AcquireRendererModuleDescriptor(RendererModuleDescriptor* desc, const char* section)
    {
        desc->Signature = AcquireSettingsValue(desc->Signature, section, "signature");
        desc->Version = AcquireSettingsValue(desc->Version, section, "version");

        {
            const u32 caps = desc->Caps;

            const u32 lw = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_LINE_WIDTH) >> 0, section, "linewidth");
            const u32 ts = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_TEXTURE_SQUARE) >> 1, section, "texturesquare");
            const u32 twp2 = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_TEXTURE_WIDTH_POW2) >> 2, section, "texturewidthpowerof2");
            const u32 thp2 = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_TEXTURE_HEIGHT_POW2) >> 3, section, "textureheightpowerof2");
            const u32 soft = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_SOFTWARE) >> 4, section, "software");
            const u32 win = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_WINDOWED) >> 5, section, "windowed");
            const u32 gc = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_GLOBAL_CUT) >> 6, section, "globalclut");
            const u32 tn2p = AcquireSettingsValue((caps & RENDERER_MODULE_CAPS_TRILINEAR_PASS) >> 7, section, "trilinear2pass");

            desc->Caps = ((lw & 1) << 0) | ((ts & 1) << 1) | ((twp2 & 1) << 2) | ((thp2 & 1) << 3)
                | ((soft & 1) << 4) | ((win & 1) << 5) | ((gc & 1) << 6) | ((tn2p & 1) << 7);
        }

        desc->MinimumTextureWidth = AcquireSettingsValue(desc->MinimumTextureWidth, section, "texturewidthmin");
        desc->MaximumTextureWidth = AcquireSettingsValue(desc->MaximumTextureWidth, section, "texturewidthmax");
        desc->MultipleTextureWidth = AcquireSettingsValue(desc->MultipleTextureWidth, section, "texturewidthmultiple");
        desc->MinimumTextureHeight = AcquireSettingsValue(desc->MinimumTextureHeight, section, "textureheightmin");
        desc->MaximumTextureHeight = AcquireSettingsValue(desc->MaximumTextureHeight, section, "textureheightmax");
        desc->MultipleTextureHeight = AcquireSettingsValue(desc->MultipleTextureHeight, section, "textureheightmultiple");
        desc->ClipAlign = AcquireSettingsValue(desc->ClipAlign, section, "clipalign");
        desc->MaximumSimultaneousTextures = AcquireSettingsValue(desc->MaximumSimultaneousTextures, section, "numstages");
        desc->SubType = AcquireSettingsValue(desc->SubType, section, "subtype");
        desc->MemorySize = AcquireSettingsValue(desc->MemorySize, section, "textureramsize");
        desc->MemoryType = AcquireSettingsValue(desc->MemoryType, section, "textureramtype");
        desc->DXV = AcquireSettingsValue(desc->DXV, section, "dxversion");
    }

    // 0x60008140
    BOOL AcquireRendererDeviceCapabilities(void)
    {
        D3DCAPS9 caps;
        ZeroMemory(&caps, sizeof(D3DCAPS9));

        ZeroMemory(&State.Device.Capabilities, sizeof(RendererModuleDeviceCapabilities8));

        if (State.DX.Device->GetDeviceCaps(&caps) != D3D_OK) { return FALSE; }

        if (caps.DevCaps & D3DDEVCAPS_HWRASTERIZATION) { State.Device.Capabilities.IsAccelerated = TRUE; }

        State.Data.MaxPrimitiveCount = caps.MaxPrimitiveCount;

        MaxRendererSimultaneousTextures = MIN_SIMULTANEOUS_TEXTURE_COUNT;

        if ((caps.DevCaps & D3DDEVCAPS_SEPARATETEXTUREMEMORIES) && MIN_SIMULTANEOUS_TEXTURE_COUNT < caps.MaxSimultaneousTextures)
        {
            MaxRendererSimultaneousTextures = caps.MaxSimultaneousTextures;
        }

        State.Device.Capabilities.MaximumSimultaneousTextures = caps.MaxSimultaneousTextures;
        State.Device.Capabilities.MaxTextureRepeat = (f32)caps.MaxTextureRepeat;
        State.Device.Capabilities.MinTextureWidth = 1;
        State.Device.Capabilities.MinTextureHeight = 1;
        State.Device.Capabilities.MaxTextureWidth = caps.MaxTextureWidth;
        State.Device.Capabilities.MaxTextureHeight = caps.MaxTextureHeight;

        if (caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY) { State.Device.Capabilities.IsSquareOnlyTextures = TRUE; }

        State.Device.Capabilities.MultipleTextureWidth = 1;
        State.Device.Capabilities.MultipleTextureHeight = 1;

        if (caps.TextureCaps & D3DPTEXTURECAPS_POW2)
        {
            State.Device.Capabilities.IsPowerOfTwoTexturesWidth = TRUE;
            State.Device.Capabilities.IsPowerOfTwoTexturesHeight = TRUE;
        }

        if (caps.TextureAddressCaps & D3DPTADDRESSCAPS_INDEPENDENTUV) { State.Device.Capabilities.IsTextureIndependentUVs = TRUE; }

        State.Device.Capabilities.IsGreenAllowSixBits = TRUE;

        if (caps.RasterCaps & D3DPRASTERCAPS_ANISOTROPY)
        {
            State.Device.Capabilities.IsAnisotropyAvailable = TRUE;
            State.Device.Capabilities.MaxAnisotropy = caps.MaxAnisotropy;
        }

        if (caps.RasterCaps & D3DPRASTERCAPS_MIPMAPLODBIAS) { State.Device.Capabilities.IsMipMapBiasAvailable = TRUE; }

        if (caps.RasterCaps & D3DPRASTERCAPS_WBUFFER) { State.Device.Capabilities.IsWBufferAvailable = TRUE; }

        if (caps.RasterCaps & D3DPRASTERCAPS_WFOG) { State.Device.Capabilities.IsWFogAvailable = TRUE; }
        if (caps.RasterCaps & D3DPRASTERCAPS_DITHER) { State.Device.Capabilities.IsDitherAvailable = TRUE; }

        State.Device.Capabilities.IsPerspectiveTextures = (caps.TextureCaps & D3DPTEXTURECAPS_PERSPECTIVE) != 0;
        State.Device.Capabilities.IsAlphaTextures = (caps.TextureCaps & D3DPTEXTURECAPS_ALPHA) != 0;
        State.Device.Capabilities.IsAlphaBlending = (caps.ShadeCaps & D3DPSHADECAPS_ALPHAGOURAUDBLEND) != 0;
        State.Device.Capabilities.IsSpecularBlending = (caps.ShadeCaps & D3DPSHADECAPS_SPECULARGOURAUDRGB) != 0;

        if (State.Device.Capabilities.IsSpecularBlending) { State.Device.Capabilities.IsSpecularGouraudBlending = 1; }

        State.Device.Capabilities.IsModulateBlending = TRUE;

        if (!(caps.SrcBlendCaps & D3DPBLENDCAPS_SRCALPHA))
        {
            State.Device.Capabilities.IsSourceAlphaBlending = TRUE;

            if (!(caps.DestBlendCaps & D3DPBLENDCAPS_ONE)) { State.Device.Capabilities.IsSourceAlphaBlending = FALSE; }
        }

        State.Device.Capabilities.IsColorBlending = (caps.ShadeCaps & D3DPSHADECAPS_COLORGOURAUDRGB) != 0;

        if (!State.Device.Capabilities.IsColorBlending) { State.Device.Capabilities.IsSourceAlphaBlending = FALSE; }

        if (isnan(caps.GuardBandLeft) == (caps.GuardBandLeft == 0.0f))
        {
            State.Device.Capabilities.GuardBandLeft = caps.GuardBandLeft;
            State.Device.Capabilities.GuardBandRight = caps.GuardBandRight;
            State.Device.Capabilities.GuardBandTop = caps.GuardBandTop;
            State.Device.Capabilities.GuardBandBottom = caps.GuardBandBottom;
        }

        State.Device.Capabilities.Unk29 = 0; // TODO
        State.Device.Capabilities.Unk32 = 1; // TODO
        State.Device.Capabilities.IsAlphaProperBlending = State.Device.Capabilities.IsAlphaBlending;

        State.Device.SubType = 0; // TODO

        State.Device.Capabilities.IsWindowModeAvailable = TRUE;
        if (caps.Caps2 & D3DCAPS2_FULLSCREENGAMMA) { State.Device.Capabilities.IsGammaAvailable = TRUE; }

        if (caps.TextureFilterCaps & D3DPTFILTERCAPS_MIPFLINEAR) { State.Device.Capabilities.IsInterpolationAvailable = TRUE; }

        if (caps.MaxSimultaneousTextures != 0)
        {
            const BOOL op1 = (caps.TextureOpCaps & (D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_SELECTARG1)) != 0;
            const BOOL op2 = (caps.TextureOpCaps & (D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_DISABLE)) != 0;
            const BOOL op3 = (caps.TextureOpCaps & (D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE)) != 0;

            for (u32 x = 0; x < State.Device.Capabilities.MaximumSimultaneousTextures; x++)
            {
                State.Textures.Stages[x].Unk11 = op1; // TODO
                State.Textures.Stages[x].Unk12 = op2; // TODO
                State.Textures.Stages[x].Unk10 = op3; // TODO
            }
        }

        return TRUE;
    }

    // 0x600087c0
    RendererTexture* AllocateRendererTexture(const u32 size)
    {
        return State.Lambdas.AllocateMemory != NULL
            ? (RendererTexture*)State.Lambdas.AllocateMemory(size)
            : (RendererTexture*)malloc(size);
    }

    // 0x600087e0
    u32 DisposeRendererTexture(RendererTexture* tex)
    {
#ifdef SUPPORT_PALETTE_TEXTURES
        if (tex->IsPalette)
        {
            if (tex->Pixels != NULL) { free(tex->Pixels); }
            if (tex->PalettePixels != NULL) { free(tex->PalettePixels); }
        }
#endif

        if (State.Lambdas.ReleaseMemory != NULL) { return State.Lambdas.ReleaseMemory(tex); }

        free(tex);

        return RENDERER_MODULE_SUCCESS;
    }

    // 0x60008810
    u32 SelectBasicRendererState(const u32 state, void* value)
    {
        switch (state)
        {
        case RENDERER_MODULE_STATE_SELECT_CULL_STATE:
        {
            switch ((u32)value)
            {
            case RENDERER_MODULE_CULL_NONE:
            {
                State.Settings.Cull = RENDERER_CULL_MODE_NONE;

                SelectRendererStateValue(state, (void*)RENDERER_MODULE_CULL_NONE);

                return RENDERER_MODULE_SUCCESS;
            }
            case RENDERER_MODULE_CULL_COUNTER_CLOCK_WISE:
            {
                State.Settings.Cull = RENDERER_CULL_MODE_COUNTER_CLOCK_WISE;

                SelectRendererStateValue(state, (void*)RENDERER_MODULE_CULL_COUNTER_CLOCK_WISE);

                return RENDERER_MODULE_FAILURE;
            }
            case RENDERER_MODULE_CULL_CLOCK_WISE:
            {
                State.Settings.Cull = RENDERER_CULL_MODE_CLOCK_WISE;

                SelectRendererStateValue(state, (void*)RENDERER_MODULE_CULL_CLOCK_WISE);

                return RENDERER_MODULE_FAILURE;
            }
            }

            return RENDERER_MODULE_FAILURE;
        }
        case RENDERER_MODULE_STATE_SELECT_WINDOW_MODE_STATE:
        case RENDERER_MODULE_STATE_SELECT_EXECUTE_LAMBDA:
        case RENDERER_MODULE_STATE_SELECT_LOCK_WINDOW_LAMBDA:
        case RENDERER_MODULE_STATE_SELECT_LINE_VERTEX_SIZE:
        case RENDERER_MODULE_STATE_SELECT_DISPLAY_STATE:
        case RENDERER_MODULE_STATE_SELECT_GAME_WINDOW_INDEX:
        case RENDERER_MODULE_STATE_SELECT_SHAMELESS_PLUG_STATE:
        case RENDERER_MODULE_STATE_SELECT_LOG_STATE: { break; }
        case RENDERER_MODULE_STATE_SELECT_LAMBDAS:
        {
            const RendererModuleLambdaContainer* lambdas = (RendererModuleLambdaContainer*)value;

            State.Lambdas.Log = lambdas == NULL ? NULL : lambdas->Log;

            break;
        }
        case RENDERER_MODULE_STATE_SELECT_WINDOW: { State.Window.Parent.HWND = (HWND)value; break; }
        case RENDERER_MODULE_STATE_SELECT_LOG_LAMBDA: { State.Lambdas.Log = (RENDERERMODULELOGLAMBDA)value; break; }
        case RENDERER_MODULE_STATE_SELECT_VERSION: { RendererVersion = (u32)value; break; }
        case RENDERER_MODULE_STATE_SELECT_MEMORY_ALLOCATE_LAMBDA: { State.Lambdas.AllocateMemory = (RENDERERMODULEALLOCATEMEMORYLAMBDA)value; break; }
        case RENDERER_MODULE_STATE_SELECT_MEMORY_RELEASE_LAMBDA: { State.Lambdas.ReleaseMemory = (RENDERERMODULERELEASEMEMORYLAMBDA)value; break; }
        case RENDERER_MODULE_STATE_SELECT_SELECT_STATE_LAMBDA: { State.Lambdas.SelectState = (RENDERERMODULESELECTSTATELAMBDA)value; break; }
        case RENDERER_MODULE_STATE_55: { DAT_6001eedc = (u32)value; break; }
        case RENDERER_MODULE_STATE_62: { DAT_6001eee0 = (u32)value; break; }
        case RENDERER_MODULE_STATE_INDEX_SIZE:
        {
            switch ((u32)value)
            {
            case RENDERER_MODULE_INDEX_SIZE_1: { RendererIndexSize = RENDERER_MODULE_INDEX_SIZE_1; break; }
            case RENDERER_MODULE_INDEX_SIZE_2: { RendererIndexSize = RENDERER_MODULE_INDEX_SIZE_2; break; }
            case RENDERER_MODULE_INDEX_SIZE_4: { RendererIndexSize = RENDERER_MODULE_INDEX_SIZE_4; break; }
            case RENDERER_MODULE_INDEX_SIZE_8: { RendererIndexSize = RENDERER_MODULE_INDEX_SIZE_8; break; }
            default: { return RENDERER_MODULE_FAILURE; }
            }

            break;
        }
        default: { return RENDERER_MODULE_FAILURE; }
        }

        SelectRendererStateValue(state, value);

        return RENDERER_MODULE_SUCCESS;
    }

    // 0x60008bc0
    void InitializeRendererModuleState(const u32 mode, const u32 pending, const u32 depth, const char* section)
    {
        SelectState(RENDERER_MODULE_STATE_SELECT_HINT_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_HINT_INACTIVE, section, "HINT"));
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE, NULL);
        SelectState(RENDERER_MODULE_STATE_SELECT_CULL_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_CULL_COUNTER_CLOCK_WISE, section, "CULL"));
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_FILTER_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_TEXTURE_FILTER_LENEAR, section, "FILTER"));
        SelectState(RENDERER_MODULE_STATE_SELECT_SHADE_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_SHADE_GOURAUD, section, "SHADE"));
        SelectState(RENDERER_MODULE_STATE_SELECT_ALPHA_BLEND_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_ALPHA_BLEND_ACTIVE, section, "TRANSPARENCY"));
        SelectState(RENDERER_MODULE_STATE_SELECT_ALPHA_TEST_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_ALPHA_TEST_16, section, "ALPHATEST"));
        SelectState(RENDERER_MODULE_STATE_SELCT_ALPHA_FUNCTION,
            (void*)AcquireSettingsValue(RENDERER_MODULE_ALPHA_FUNCTION_GREATER, section, "ALPHACMP"));
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_MIP_FILTER_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_TEXTURE_MIP_FILTER_POINT, section, "MIPMAP"));
        SelectState(RENDERER_MODULE_STATE_SELECT_MATERIAL,
            (void*)AcquireSettingsValue(0x00000000, section, "BACKGROUNDCOLOUR"));
        SelectState(RENDERER_MODULE_STATE_SELECT_CHROMATIC_COLOR,
            (void*)AcquireSettingsValue(0x00000000, section, "CHROMACOLOUR"));
        SelectState(RENDERER_MODULE_STATE_SELECT_DITHER_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_DITHER_INACTIVE, section, "DITHER")); // ORIGINAL: ACTIVE
        SelectState(RENDERER_MODULE_STATE_SELECT_FOG_ALPHAS, NULL);
        SelectState(RENDERER_MODULE_STATE_SELECT_FOG_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_FOG_INACTIVE, section, "FOGMODE"));

        {
            const f32 value = 0.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_FOG_DENSITY,
                (void*)AcquireSettingsValue((s32)(*(s32*)&value), section, "FOGDENSITY"));
        }

        {
            const f32 value = 0.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_FOG_START,
                (void*)AcquireSettingsValue((s32)(*(s32*)&value), section, "STATE_FOGZNEAR"));
        }

        {
            const f32 value = 1.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_FOG_END,
                (void*)AcquireSettingsValue((s32)(*(s32*)&value), section, "FOGZFAR"));
        }

        SelectState(RENDERER_MODULE_STATE_SELECT_FOG_COLOR,
            (void*)AcquireSettingsValue(GRAPCHICS_COLOR_WHITE, section, "FOGCOLOUR"));

        SelectState(RENDERER_MODULE_STATE_INDEX_SIZE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_INDEX_SIZE_4, section, "INDEXSIZE"));

        SelectState(RENDERER_MODULE_STATE_SELECT_BLEND_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_ALPHA_BLEND_SOURCE_INVERSE_SOURCE, section, "ALPHA"));
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_ADDRESS_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_TEXTURE_ADDRESS_CLAMP, section, "TEXTURECLAMP"));

        {
            const f32 value = 1.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_GAMMA_CONTROL_STATE, (void*)(u32)(*(u32*)&value));
        }

        {
            const LONG value = 0;

            // NOTE: Change of type from f32 to a signed integer.

            SelectState(RENDERER_MODULE_STATE_SELECT_DEPTH_BIAS_STATE,
                (void*)AcquireSettingsValue(value, section, "DEPTHBIAS"));
        }

        {
            const f32 value = 0.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_MIP_MAP_LOD_BIAS_STATE, (void*)(u32)(*(u32*)&value));
        }

        SelectState(RENDERER_MODULE_STATE_SELECT_VERTEX_TYPE, (void*)RENDERER_MODULE_VERTEX_TYPE_RTLVX);
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE_STAGE_BLEND_STATE, (void*)RENDERER_MODULE_TEXTURE_STAGE_BLEND_NORMAL);
        SelectState(MAKETEXTURESTAGEMASK(RENDERER_TEXTURE_STAGE_1) | RENDERER_MODULE_STATE_SELECT_TEXTURE_STAGE_BLEND_STATE, (void*)RENDERER_MODULE_TEXTURE_STAGE_BLEND_DISABLE);
        SelectState(RENDERER_MODULE_STATE_SELECT_BACK_BUFFER_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_BACK_BUFFER_ACTIVE, section, "BACKBUFFERTYPE"));
        SelectState(RENDERER_MODULE_STATE_SELECT_FLAT_FANS_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_STATE_FLAT_FANS_ACTIVE, section, "FLATFANS"));
        SelectState(RENDERER_MODULE_STATE_SELECT_LINE_WIDTH, (void*)AcquireSettingsValue(1, section, "LINEWIDTH"));
        SelectState(RENDERER_MODULE_STATE_SELECT_STENCIL_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_STENCIL_INACTIVE, section, "STENCILBUFFER"));
        SelectState(RENDERER_MODULE_STATE_SELECT_DISPLAY_STATE, (void*)AcquireSettingsValue(mode, section, "DISPLAYMODE"));
        SelectState(RENDERER_MODULE_STATE_SELECT_LINE_DOUBLE_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_LINE_DOUBLE_INACTIVE, section, "LINEDOUBLE"));
        SelectState(RENDERER_MODULE_STATE_SELECT_GAME_WINDOW_INDEX, (void*)0); // TODO

        {
            const f32 value = 1.0f;
            SelectState(RENDERER_MODULE_STATE_SELECT_CLEAR_DEPTH_STATE, (void*)(u32)(*(u32*)&value));
        }

        SelectState(RENDERER_MODULE_STATE_SELECT_TOGGLE_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_TOGGLE_VERTICAL_SYNC, section, "FLIPRATE"));
        SelectState(RENDERER_MODULE_STATE_SELECT_SHAMELESS_PLUG_STATE,
            (void*)AcquireSettingsValue(0, section, "SHAMELESSPLUG")); // TODO

        {
            const u32 value = AcquireSettingsValue(depth < 0, section, "DEPTHBUFFER");
            const u32 result = SelectState(RENDERER_MODULE_STATE_SELECT_DEPTH_STATE, (void*)value);

            if (result == RENDERER_MODULE_FAILURE && value == RENDERER_MODULE_DEPTH_ACTIVE)
            {
                SelectState(RENDERER_MODULE_STATE_SELECT_DEPTH_STATE, (void*)RENDERER_MODULE_DEPTH_ACTIVE_W);
            }
        }

        SelectState(RENDERER_MODULE_STATE_SELCT_DEPTH_FUNCTION,
            (void*)AcquireSettingsValue(RENDERER_MODULE_DEPTH_FUNCTION_LESS_EQUAL, section, "DEPTHCMP"));
        SelectState(RENDERER_MODULE_STATE_SELECT_LOG_STATE,
            (void*)AcquireSettingsValue(RENDERER_MODULE_LOG_ACTIVE, section, "LOG"));
    }

    // 0x60008f90
    // 0x60009030
    // NOTE: Originally there are 3 different methods for error, warning, and info (which is never being called).
    void Message(const u32 severity, const char* format, ...)
    {
        char buffer[MAX_MESSAGE_BUFFER_LENGTH];

        va_list args;
        va_start(args, format);
        vsnprintf_s(buffer, MAX_MESSAGE_BUFFER_LENGTH, format, args);
        va_end(args);

        if (severity == RENDERER_MODULE_MESSAGE_SEVERITY_ERROR)
        {
            if (State.Lambdas.Log != NULL) { State.Lambdas.Log(severity, buffer); }
            else { MessageBoxA(NULL, buffer, "Abort Message", MB_SETFOREGROUND | MB_SYSTEMMODAL | MB_ICONERROR | MB_OKCANCEL); }
        }
    }

    // 0x600090d0
    void InitializeRenderState55(void)
    {
        SelectBasicRendererState(RENDERER_MODULE_STATE_55, (void*)(DAT_6001eedc + 1));
        SelectState(RENDERER_MODULE_STATE_SELECT_TEXTURE, NULL);
    }

    // 0x60009140
    BOOL UpdateRendererTexturePalette(RendererTexture* tex, const u32* palette)
    {
        if (tex == NULL || palette == NULL) { return FALSE; }
        if (RendererTextureFormatStates[RENDERER_PIXEL_FORMAT_P8] != 1) { return FALSE; } // TODO
        if (tex->Options != RENDERER_TEXTURE_OPTIONS_PALETTE) { return FALSE; }

        if (tex->Palette != INVALID_TEXTURE_PALETTE_VALUE)
        {
            PALETTEENTRY entries[MAX_TEXTURE_PALETTE_COLOR_COUNT];
            for (u32 x = 0; x < MAX_TEXTURE_PALETTE_COLOR_COUNT; x++)
            {
                entries[x].peRed = (u8)RGBA_GETRED(palette[x]);
                entries[x].peGreen = (u8)RGBA_GETGREEN(palette[x]);
                entries[x].peBlue = (u8)RGBA_GETBLUE(palette[x]);
                entries[x].peFlags = (u8)RGBA_GETALPHA(palette[x]);
            }

            if (State.DX.Device->SetPaletteEntries(tex->Palette, entries) != D3D_OK) { return FALSE; }

            return State.DX.Device->SetCurrentTexturePalette(tex->Palette) == D3D_OK;
        }

        return FALSE;
    }

    // 0x60009210
    void InitializeTexturePaletteValues(void)
    {
        u32 count = 1, value = 16384;
        u32* values = TexturePaletteValues;

        for (u32 x = 9; x != 0; x--)
        {
            if (count != 0)
            {
                u32* destination = values;
                for (u32 xx = count; xx != 0; xx--)
                {
                    *destination++ = value;
                }

                values += count;
            }

            count <<= 1;
            value >>= 1;
        }

        for (u32 xx = 0; xx < MAX_TEXTURE_PALETTE_INDEX_COUNT; xx++)
        {
            TexturePaletteIndexes[xx] = INVALID_TEXTURE_PALETTE_INDEX;
        }
    }

    // 0x60009250
    void ReleaseTexturePaletteIndex(u32 indx)
    {
        u32 count = 1, value = 16384;

        for (u32 x = 9; x != 0; x--)
        {
            TexturePaletteValues[count + (indx / value - 1)]++;

            count <<= 1;
            value >>= 1;
        }

        TexturePaletteIndexes[indx / value] |= 1 << (indx & 0x1F);
    }

    // 0x600092b0
    u32 AcquireTexturePaletteIndex(void)
    {
        if (IsTexturePaletteValuesRequireInitialization)
        {
            InitializeTexturePaletteValues();
            IsTexturePaletteValuesRequireInitialization = FALSE;
        }

        if (TexturePaletteValues[0] == 0) { return INVALID_TEXTURE_PALETTE_INDEX; }

        u32 bits = 1, i = 0, indx = 1, iteration = 9, value = 0;

        while (TRUE)
        {
            i = indx + value - 1;

            for (u32 x = value; x < indx; x++, i++)
            {
                if (TexturePaletteValues[i] != 0)
                {
                    TexturePaletteValues[i]--;

                    value = x * 2;

                    break;
                }
            }

            indx <<= 1;
            iteration--;

            if (iteration == 0)
            {
                if (TexturePaletteIndexes[value] == 0) { value++; }

                for (indx = 0; indx < 32; indx++)
                {
                    if ((bits & TexturePaletteIndexes[value]) != 0)
                    {
                        TexturePaletteIndexes[value] = ~bits & TexturePaletteIndexes[value];

                        return value * 32 + indx;
                    }

                    bits <<= 1;
                } while (indx < 32);

                return value * 32 + indx;
            }
        }
    }
}
