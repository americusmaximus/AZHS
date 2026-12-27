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
#include "RendererValues.hxx"

using namespace Renderer;
using namespace RendererModule;

namespace RendererModuleValues
{
    u32 RendererShadeMode = RENDERER_MODULE_SHADE_GOURAUD;
    u32 RendererClearColor = GRAPCHICS_COLOR_WHITE;

    BOOL RendererToggleState = TRUE;

    BOOL IsRendererInit = TRUE;
    u32 RendererVertexSize = sizeof(RTLVX);
    u32 RendererCurrentShader = D3DFVF_TEX1 | D3DFVF_SPECULAR | D3DFVF_DIFFUSE | D3DFVF_XYZRHW;
    f32 RendererClearDepth = CLEAR_DEPTH_VALUE;
    u32 RendererFogState = RENDERER_MODULE_FOG_ACTIVE_LINEAR;
    u32 RendererFogColor = DEFAULT_FOG_COLOR;
    f32 RendererFogEnd = DEFAULT_FOG_END;
    f32 RendererMinVertexDepth = DEFAULT_VERTEX_MIN_DEPTH;
    f32 RendererMaxVertexDepth = DEFAULT_VERTEX_MAX_DEPTH;
    D3DCMPFUNC RendererDepthFunction = D3DCMP_LESSEQUAL;
    D3DCMPFUNC RendererAlphaFunction = D3DCMP_GREATER;
    u32 VertexStreamStride = sizeof(RTLVX);
    u32 MaxRendererSimultaneousTextures = MIN_SIMULTANEOUS_TEXTURE_COUNT;
    u32 RendererVersion = RENDERER_MODULE_VERSION_115;

    u32 RendererIndexSize = RENDERER_MODULE_INDEX_SIZE_4;

    u8 RendererFogAlphas[MAX_OUTPUT_FOG_ALPHA_COUNT];

    RendererModuleDescriptor2 ModuleDescriptor;
    RendererModuleDescriptorDeviceCapabilities ModuleDescriptorDeviceCapabilities[MAX_DEVICE_CAPABILITIES_COUNT];

    s32 RendererTextureFormatStates[MAX_TEXTURE_FORMAT_COUNT];

    s32 UnknownArray06[MAX_ACTIVE_UNKNOWN_COUNT] =
    {
        0, 0, 0, 0, 4, 0, 0, 0, 0, 0
    }; // TODO

    RendererStateRange ActiveRendererStates[RENDERER_MAX_ALLOWED_STATE_RANGE_COUNT] =
    {
        { 0, 74 }, { 100, 110 }, { 200, 215 }, { 300, 315 }, { 400, 415 }, { 700, 715 }
    };

    u32 PixelFormatSizes[MAX_TEXTURE_FORMAT_COUNT] =
    {
        0, 1, 1, 2, 2, 3, 4, 2, 1, 2, 2, 2, 8, 16, 16, 0, 0, 0, 0, 2, 3, 0, 0, 2, 4, 2, 4, 2, 4, 4, 0, 0, 0, 0
    }; // Size in Bytes

    BOOL IsTexturePaletteValuesRequireInitialization = TRUE;

    u32 TexturePaletteIndexes[MAX_TEXTURE_PALETTE_INDEX_COUNT];
    u32 TexturePaletteValues[MAX_TEXTURE_PALETTE_INDEX_COUNT];
}
