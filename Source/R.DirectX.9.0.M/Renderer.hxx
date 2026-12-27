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

#pragma once

#include "DirectX.hxx"
#include "RendererModule.Export.hxx"

#define CLEAR_DEPTH_VALUE                           (1.0f)
#define DEFAULT_DEVICE_INDEX                        0
#define DEFAULT_FOG_COLOR                           0x00FFFFFF
#define DEFAULT_FOG_END                             (1.0f)
#define DEFAULT_TEXTURE_PALETTE_VALUE               0
#define DEFAULT_VERTEX_MAX_DEPTH                    (65535.0f)
#define DEFAULT_VERTEX_MIN_DEPTH                    (1.0f)
#define ENVIRONMENT_SECTION_NAME                    "DX8"
#define INVALID_TEXTURE_PALETTE_INDEX               U32_MAX
#define INVALID_TEXTURE_PALETTE_VALUE               0xFFFF
#define MAX_ACTIVE_SURFACE_COUNT                    8
#define MAX_ACTIVE_UNKNOWN_COUNT                    10
#define MAX_DEVICE_CAPABILITIES_COUNT               256
#define MAX_ENUMERATE_DEVICE_NAME_COUNT             60 /* ORIGINAL: 10 */
#define MAX_INPUT_FOG_ALPHA_COUNT                   64
#define MAX_OUTPUT_FOG_ALPHA_COUNT                  256
#define MAX_OUTPUT_FOG_ALPHA_VALUE                  255
#define MAX_RENDER_PACKET_COUNT                     10000
#define MAX_RENDERER_DEVICE_DEPTH_FORMAT_COUNT      5
#define MAX_RENDERER_DEVICE_FORMAT_COUNT            2
#define MAX_RENDERER_SAVE_STATE_COUNT               256 /* ORIGINAL: 120 */
#define MAX_TEXTURE_FORMAT_COUNT                    34
#define MAX_TEXTURE_PALETTE_COLOR_COUNT             256
#define MAX_TEXTURE_PALETTE_INDEX_COUNT             512
#define MAX_TEXTURE_STAGE_COUNT                     8
#define MAX_VERTEX_BUFFER_SIZE                      2621400
#define MAX_VERTEX_COUNT                            65535
#define MAX_WINDOW_COUNT                            256
#define MIN_ACTUAL_DEVICE_CAPABILITIES_INDEX        1
#define MIN_SIMULTANEOUS_TEXTURE_COUNT              1
#define MIN_WINDOW_INDEX                            8
#define RENDERER_DEVICE_DEPTH_FORMAT_COUNT          5
#define RENDERER_ADAPTER_FORMAT_CHECK_COUNT         6

#define RENDERER_MAX_ALLOWED_STATE_RANGE_COUNT      6

#define RENDERER_CULL_MODE_CLOCK_WISE               0x00000000
#define RENDERER_CULL_MODE_NONE                     0x00000001
#define RENDERER_CULL_MODE_COUNTER_CLOCK_WISE       0x80000000

#define MAKEPIXELFORMAT(x) (x & 0xFF)

#if !defined(__WATCOMC__) && _MSC_VER <= 1200
inline void LOGERROR(...) { }
inline void LOGWARNING(...) { }
inline void LOGMESSAGE(...) { }
#else
#define LOGERROR(...) Message(RENDERER_MODULE_MESSAGE_SEVERITY_ERROR, __VA_ARGS__)
#define LOGWARNING(...) Message(RENDERER_MODULE_MESSAGE_SEVERITY_WARNING, __VA_ARGS__)
#define LOGMESSAGE(...) Message(RENDERER_MODULE_MESSAGE_SEVERITY_MESSAGE, __VA_ARGS__)
#endif

#if _MSC_VER <= 1200
#define isnan _isnan
#define strncpy_s strncpy
#endif

namespace Renderer
{
    struct RendererTexture
    {
        DWORD Handle;                   // 0x0
        u32 Width;                      // 0x4
        u32 Height;                     // 0x8
        u32 PixelFormat;                // 0xC
        u32 Options;                    // 0x10
        u32 MipMapCount;                // 0x14
        u32 Stage;                      // 0x18
        RendererTexture* Previous;      // 0x1C
        u32 PixelSize;                  // 0x20
        D3DFORMAT TextureFormat;        // 0x24
        u32 MemoryType;                 // 0x28
        BOOL Is16Bit;                   // 0x2C
        IDirect3DTexture9* Texture;     // 0x30
        u32 Palette;                    // 0x34
        u32 Colors;                     // 0x38

#ifdef SUPPORT_PALETTE_TEXTURES
        BOOL IsPalette;
        u32 PixelCount;
        PALETTEENTRY PaletteEntries[MAX_TEXTURE_PALETTE_COLOR_COUNT];
        u8* PalettePixels;
        u32* Pixels;
#endif
    };
}

namespace RendererModule
{
    extern u32 DAT_6001eedc; // 0x6001eedc
    extern u32 DAT_6001eee0; // 0x6001eee0

    struct RendererStateRange
    {
        u32 Min, Max;
    };

    typedef enum RendererDeviceFormatSize
    {
        RendererDeviceFormatSizeBits = 0,
        RendererDeviceFormatSizeBytes = 1
    } RendererDeviceFormatSize;

    struct TextureStageState
    {
        u32 Values[MAX_TEXTURE_STAGE_COUNT];
    };

    struct RendererPacket
    {
        D3DPRIMITIVETYPE Type;
        u32 PrimitiveCount, VertexCount;
    };

    struct TextureStage
    {
        u32 Unk01; // TODO
        u32 Unk02; // TODO
        u32 Unk03; // TODO
        u32 Unk04; // TODO
        u32 Unk05; // TODO
        u32 Unk06; // TODO
        u32 Unk07; // TODO
        u32 Unk08; // TODO
        u32 Unk09; // TODO
        u32 Unk10; // TODO
        u32 Unk11; // TODO
        u32 Unk12; // TODO
    };

    struct RendererModuleWindow
    {
        IDirect3DTexture9* Texture;
        IDirect3DSurface9* Stencil;
        Renderer::RendererTexture Details;
    };

    struct RendererModuleState
    {
        struct
        {
            BOOL IsInit;                                    // 0x6001ed64

            IDirect3D9* Instance;                           // 0x6001ed24
            IDirect3DDevice9* Device;                       // 0x6001ed28

            struct
            {
                D3DFORMAT Back;                             // 0x6001ed70
            } Formats;

            struct
            {
                D3DGAMMARAMP Gamma;                         // 0x600209a0
            } State;

            struct
            {
                u32 Width;                                  // 0x6001eec8
                u32 Height;                                 // 0x6001eecc
                u32 Bits;                                   // 0x6001eed0

                IDirect3DSurface9* Surfaces[MAX_ACTIVE_SURFACE_COUNT];  // 0x6001ed2c
            } Surfaces;
        } DX;

        struct
        {
            u32 MaxPrimitiveCount;                          // 0x6001dab8

            struct
            {
                u32 Triangles;                              // 0x6001dac8
                u32 Quads;                                  // 0x6001dacc
                u32 Lines;                                  // 0x6001dad0
                u32 Strips;                                 // 0x6001dad4
                u32 Fans;                                   // 0x6001dad8
                u32 Points;                                 // 0x6001dadc
            } Counters;

            struct
            {
                u32 Count;                                  // 0x6001dab4

                RendererPacket Packets[MAX_RENDER_PACKET_COUNT];        // 0x60021000
            } Packets;

            struct
            {
                IDirect3DVertexBuffer9* Buffer;             // 0x6001dabc
                u32 Index;                                  // 0x6001dac0
                u32 Count;                                  // 0x6001dac4
            } Vertexes;
        } Data;

        struct
        {
            u32 Index;                                      // 0x6001ed60

            BOOL IsInit;                                    // 0x6001ed6c

            u32 SubType;                                    // 0x6001eec4

            D3DPRESENT_PARAMETERS Presentation;             // 0x60020fa0

            RendererModuleDeviceCapabilities8 Capabilities; // 0x600201c0
        } Device;

        struct
        {
            u32 Count;                                      // 0x6001ed5c

            struct
            {
                char Names[MAX_ENUMERATE_DEVICE_NAME_COUNT][MAX_RENDERER_MODULE_DEVICE_LONG_NAME_LENGTH]; // 0x6001e9e8
            } Enumeration;
        } Devices;

        struct
        {
            RENDERERMODULELOGLAMBDA Log;                                // 0x6001c108

            RENDERERMODULETOGGLERENDERERLAMBDA ToggleRenderer;          // 0x6001ede0
            RENDERERMODULETOGGLERENDERERWAITLAMBDA ToggleRendererWait;  // 0x6001ede4
            void* ToggleRendererWaitContext;                            // 0x6001ede8

            RENDERERMODULESELECTSTATELAMBDA SelectState;                // 0x6001eef8
            RENDERERMODULEALLOCATEMEMORYLAMBDA AllocateMemory;          // 0x6001eefc
            RENDERERMODULERELEASEMEMORYLAMBDA ReleaseMemory;            // 0x6001ef00

            RendererModuleLambdaContainer Lambdas;                      // 0x60020fe0
        } Lambdas;

        struct
        {
            BOOL IsActive;                                  // 0x6001da80

            IDirect3DSurface9* Surface;                     // 0x6001da8c

            RendererModuleWindowLock State;                 // 0x6001da68
        } Lock;

        struct
        {
            HANDLE Device;                                  // 0x6001ed58

            HANDLE Surface;                                 // 0x6001ed68
        } Mutexes;

        struct
        {
            TextureStageState States[MAX_RENDERER_SAVE_STATE_COUNT];    // 0x6001dae8
        } Renderer;

        struct
        {
            BOOL IsActive;                                  // 0x6001da7c
        } Scene;

        struct
        {
            BOOL IsWindowMode;                              // 0x6001ed50

            BOOL IsFogStateActive;                          // 0x6001edd0
            BOOL IsFogActive;                               // 0x6001edd4
            f32 FogStart;                                   // 0x6001edd8
            f32 FogDensity;                                 // 0x6001eddc

            u32 Cull;                                       // 0x6001ef04
        } Settings;

        struct
        {
            BOOL Illegal;                                   // 0x6001edec

            Renderer::RendererTexture* Current;             // 0x6001ef14

            D3DFORMAT Formats[MAX_TEXTURE_FORMAT_COUNT];    // 0x6001efa0

            TextureStage Stages[MAX_TEXTURE_STAGE_COUNT];   // 0x60020040
        } Textures;

        struct
        {
            s32 X0;                                         // 0x6001da9c
            s32 Y0;                                         // 0x6001daa0
            s32 X1;                                         // 0x6001daa4
            s32 Y1;                                         // 0x6001daa8
        } ViewPort;

        struct
        {
            BOOL IsWindow;                                  // 0x6001da84
            BOOL IsStencil;                                 // 0x6001da88
            IDirect3DSurface9* Surface;                     // 0x6001da90
            IDirect3DSurface9* Stencil;                     // 0x6001da94
            u32 Index;                                      // 0x6001da98

            u32 Count;                                      // 0x6001dab0

            struct
            {
                HWND HWND;                                  // 0x6001eed8
            } Parent;

            HWND HWND;                                      // 0x6001ed4c
        } Window;

        RendererModuleWindow Windows[MAX_WINDOW_COUNT];                 // 0x6003e4c0
    };

    extern RendererModuleState State;

    void Message(const u32 severity, const char* format, ...);

    BOOL AcquireRendererDeviceCapabilities(void);
    BOOL AcquireRendererDeviceDepthWindowFormat(u32* width, u32* height, u32* bits, D3DFORMAT* format);
    BOOL AcquireRendererDeviceScreenDepthFormat(u32* bits, D3DFORMAT* result);
    BOOL AcquireRendererDeviceScreenDepthFormatDetails(const u32 device, const D3DFORMAT adapter, const D3DFORMAT target, D3DFORMAT* result);
    BOOL AreRenderPacketsComplete(const D3DPRIMITIVETYPE type, const u32 count);
    BOOL AttemptRenderPackets(void);
    BOOL BeginRendererScene(void);
    BOOL RestoreRendererSurfaces(void);
    BOOL SelectRendererMaterial(const u32 color);
    BOOL SelectRendererSamplerState(const u32 stage, const D3DSAMPLERSTATETYPE type, const DWORD value);
    BOOL SelectRendererState(const D3DRENDERSTATETYPE type, const DWORD value);
    BOOL SelectRendererTextureStage(const u32 stage, const D3DTEXTURESTAGESTATETYPE type, const DWORD value);
    BOOL UpdateRendererTexture(Renderer::RendererTexture* tex, const u32* pixels, const u32* palette);
    BOOL UpdateRendererTexturePalette(Renderer::RendererTexture* tex, const u32* palette);
    D3DFORMAT AcquireRendererTextureFormat(const u32 format);
    HRESULT InitializeRendererTexture(Renderer::RendererTexture* tex);
    inline u32 AcquireNormal(const f32x3* a, const f32x3* b, const f32x3* c) { const s32 value = (s32)((b->X - a->X) * (c->Y - a->Y) - (c->X - a->X) * (b->Y - a->Y)); return *(u32*)&value; }
    Renderer::RendererTexture* AllocateRendererTexture(const u32 size);
    Renderer::RendererTexture* AllocateRendererTexture(void);
    s32 AcquireRendererStateIndex(const u32 state);
    s32 AcquireSettingsValue(const s32 value, const char* section, const char* name);
    u32 AcquireRendererDeviceCount(void);
    u32 AcquireRendererDeviceFormat(const D3DFORMAT format);
    u32 AcquireRendererDeviceFormatSize(const D3DFORMAT format, const RendererDeviceFormatSize size);
    u32 AcquireTexturePaletteIndex(void);
    u32 ClearRendererViewPort(const s32 x0, const s32 y0, const s32 x1, const s32 y1, const BOOL window);
    u32 DisposeRendererTexture(Renderer::RendererTexture* tex);
    u32 SelectBasicRendererState(const u32 state, void* value);
    u32 SelectRendererTransforms(const f32 zNear, const f32 zFar);
    u32 STDCALLAPI InitializeRendererDeviceExecute(const void*, const HWND hwnd, const u32 msg, const u32 wp, const u32 lp, HRESULT* result);
    u32 STDCALLAPI InitializeRendererDeviceSurfacesExecute(const void*, const HWND hwnd, const u32 msg, const u32 wp, const u32 lp, HRESULT* result);
    u32 ToggleRenderer(void);
    void AcquireRendererDeviceFormats(void);
    void AcquireRendererDeviceMemorySize(void);
    void AcquireRendererModuleDescriptor(RendererModuleDescriptor* desc, const char* section);
    void AcquireRendererTextureFormats(const D3DFORMAT format);
    void InitializeRendererModuleState(const u32 mode, const u32 pending, const u32 depth, const char* section);
    void InitializeRendererState(void);
    void InitializeRendererStates(void);
    void InitializeRenderState55(void);
    void InitializeTexturePaletteValues(void);
    void InitializeViewPort(void);
    void ReleaseRendererModule(void);
    void ReleaseRendererObjects(void);
    void ReleaseRendererWindows(void);
    void ReleaseTexturePaletteIndex(u32 indx);
    void RenderPackets(void);
    void RenderScene(void);
    void SelectObjectReferenceCount(IUnknown* object, const u32 count);
    void SelectRendererFogAlphas(const u8* input, u8* output);
    void SelectRendererStateValue(const u32 state, void* value);
    void UpdateVertex(Renderer::RTLVX* vertex);
}
