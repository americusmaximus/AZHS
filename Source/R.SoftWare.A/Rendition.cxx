/*
Copyright (c) 2026 Americus Maximus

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
#include "Renderer.hxx"
#include "RendererValues.hxx"

#include <math.h>

using namespace Renderer;
using namespace RendererModuleValues;

#define RENDERER_PALETTE_READ_OFFSET    (RENDERER_MAX_PALETTE_INDEX * RENDERER_PALETTE_COLOR_COUNT * sizeof(u32))   /* 0x3C00 */

#define ADJUSTPIXELUP(X)    (s32)roundf(X + 0.5f)
#define ADJUSTPIXELDOWN(X)  (s32)roundf(X - 0.5f)

#define VALUE_103_079_215_104 (f64)+1.0307921510400000E+0011
#define VALUE_206_158_430_208 (f64)+2.0615843020800000E+0011

#define CALCULATE_WITH_103_079_215_104(RESULT, X)               \
    DrawTriangleValue = ((f64)(X) + VALUE_103_079_215_104);     \
    RESULT = ((s32*)&DrawTriangleValue)[0];

#define CALCULATE_WITH_103_079_215_104_UP(RESULT, X)            \
    DrawTriangleValue = ((f64)(X) + VALUE_103_079_215_104);     \
    RESULT = (((s32*)&DrawTriangleValue)[0] + 0xFFFF) >> 16;

#define CALCULATE_WITH_103_079_215_104_DOWN(RESULT, X)          \
    DrawTriangleValue = ((f64)(X) + VALUE_103_079_215_104);     \
    RESULT = (((s32*)&DrawTriangleValue)[0] - 1) >> 16;

#define CALCULATE_WITH_206_158_430_208(RESULT, X)               \
    DrawTriangleValue = ((f64)(X) + VALUE_206_158_430_208);     \
    RESULT = ((u32*)&DrawTriangleValue)[0];

namespace RendererModule
{
    DrawTriangleStructure DrawTriangleParams;

    // 0x600012a2
    void DrawHorizontalLineTextureBlend4(u16* pixels, u32 count, u32 u, u32 v)
    {
        for (u32 x = 0; x <= count; x++)
        {
            u32 indx = ((State.Textures.Selected.ModifierV & v) + u) >> 15;

            u += State.Textures.U;
            v += State.Textures.V;

            pixels[x] = State.Textures.Selected.Pixels[indx];
        }
    }

    // 0x60001b53
    void DrawHorizontalLineTextureVertexColorGradient2(u16* surface, u32 color, u32 count, u32 u, u32 v)
    {
        u += State.Textures.U;
        v += State.Textures.V;

        for (u32 x = 0; x <= count; x++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u32 t = *(u8*)((addr)State.Textures.Selected.Pixels + ((m1 + m2) >> 15));
            u32 p = (color >> 12) & 0x0F00;
            u32 pixel = *(u32*)((addr)State.Textures.Selected.Pixels - 0x4000 + (t + p) * sizeof(u32));

            if (pixel != 0x0000) { surface[x] = (u16)pixel; }

            u += State.Textures.U;
            v += State.Textures.V;

            color += VertexColorIncrement;
        }
    }

    // 0x60001f1f
    void DrawHorizontalLineTextureVertexColorGradient1(u16* surface, u32 color, u32 count, u32 u, u32 v)
    {
        u += State.Textures.U;
        v += State.Textures.V;

        for (u32 x = 0; x <= count; x++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u32 t = *(u8*)((addr)State.Textures.Selected.Pixels + ((m1 + m2) >> 15));
            u32 p = (color >> 12) & 0x0F00;
            u32 pixel = *(u16*)((addr)State.Textures.Selected.Pixels - 0x4000 + (t + p) * sizeof(u32));

            if (pixel != 0x0000) { surface[x] = (u16)pixel; }

            u += State.Textures.U;
            v += State.Textures.V;

            color += VertexColorIncrement;
        }
    }

    // 0x60006990
    void DrawHorizontalLineTextureBlendColorMask7(u16* start, const u16* end, u32 u, u32 v, u32 y0, u32 du, u32 dv, u32 y1)
    {
        for (; start <= end; start++, y0 += y1)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u32 indx = y0 >> 20;

            if (indx == 15)
            {
                *start = tex;
            }
            else if (indx == 0)
            {
                *start = 0;
            }
            else
            {
                *start = ((tex >> 1) & State.Renderer.Colors.Unknown1[indx])
                    + ((tex >> 2) & State.Renderer.Colors.Unknown3[indx])
                    + ((tex >> 3) & State.Renderer.Colors.Unknown2[indx])
                    + ((tex >> 4) & State.Renderer.Colors.Unknown4[indx]);
            }
        }
    }

    // 0x60006a80
    void DrawTriangleTextureBlendColorMask7Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 local_1c = (f32)(vTop->Color & 0xFF);
        f32 fVar15 = (f32)(vMid->Color & 0xFF);
        f32 fVar13 = (f32)(vBottom->Color & 0xFF);
        f32 fVar2 = (fVar13 - local_1c) * invHeightTotal;
        f32 fVar16 = (fVar15 - local_1c) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((fVar2 * dyTopMid + local_1c) - fVar15) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            local_1c += yOffsetFromTop * fVar2;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                local_1c += fVar2;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                local_1c += fVar2;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            local_1c += yOffsetFromTop * fVar16;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                local_1c += fVar16;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            f32 fVar1 = (fVar13 - fVar15) * invDyBottomMid;
            local_1c = dyFromMid * fVar1 + fVar15;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                local_1c += fVar1;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60007780
    void DrawTriangleTextureBlendColorMask7Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 local_1c = (f32)(vTop->Color & 0xFF);
        f32 fVar15 = (f32)(vMid->Color & 0xFF);
        f32 fVar13 = (f32)(vBottom->Color & 0xFF);
        f32 fVar2 = (fVar13 - local_1c) * invHeightTotal;
        f32 fVar16 = (fVar15 - local_1c) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((fVar2 * dyTopMid + local_1c) - fVar15) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            local_1c += yOffsetFromTop * fVar2;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                local_1c += fVar2;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                local_1c += fVar2;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            local_1c += yOffsetFromTop * fVar16;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                local_1c += fVar16;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            f32 fVar1 = (fVar13 - fVar15) * invDyBottomMid;
            local_1c = dyFromMid * fVar1 + fVar15;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 baseVertexColor, local_1c);

                DrawHorizontalLineTextureBlendColorMask7((u16*)ls, (u16*)le,
                    x0, y0, baseVertexColor, State.Textures.U, State.Textures.V, VertexColorIncrement);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                local_1c += fVar1;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60008550
    void DrawHorizontalLineTextureBlend3(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            *start = ((*start >> 2) & (u16)State.Renderer.Colors.Unknown3[4])
                + ((tex >> 1) & (u16)State.Renderer.Colors.Unknown1[8])
                + ((tex >> 2) & (u16)State.Renderer.Colors.Unknown3[4]);
        }
    }

    // 0x600085f0
    void DrawTriangleTextureBlend3Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60009050
    void DrawTriangleTextureBlend3Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60009ab0
    void DrawHorizontalLineTextureBlend2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u16 tex = (State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 1) & (u16)State.Renderer.Colors.Unknown1[8];

            *start = tex + ((*start >> 1) & (u16)State.Renderer.Colors.Unknown1[8]);
        }
    }

    // 0x60009b30
    void DrawTriangleTextureBlend2Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000a590
    void DrawTriangleTextureBlend2Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000aff0
    void DrawHorizontalLineTextureBlend1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            const u16 tex =
                (u16)((State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 2)
                    & (u16)State.Renderer.Colors.Unknown3[4]);

            *start = tex
                + (u16)((*start >> 1) & (u16)State.Renderer.Colors.Unknown1[8])
                + (u16)((*start >> 2) & (u16)State.Renderer.Colors.Unknown3[4]);
        }
    }

    // 0x6000b080
    void DrawTriangleTextureBlend1Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000bae0
    void DrawTriangleTextureBlend1Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlend1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000c540
    void DrawHorizontalLineTextureBlendTransparentBlack4(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u += du;
            v += dv;

            if (tex != 0x0000) { *start = tex; }
        }
    }

    // 0x6000c5a0
    void DrawTriangleTextureBlendTransparentBlack4Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000d000
    void DrawTriangleTextureBlendTransparentBlack4Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack4((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000da60
    void DrawHorizontalLineTextureBlendTransparentBlack3(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u += du;
            v += dv;

            if (tex != 0x0000)
            {
                *start = ((tex >> 1) & (u16)State.Renderer.Colors.Unknown1[8])
                    + ((tex >> 2) & (u16)State.Renderer.Colors.Unknown3[4])
                    + ((*start >> 2) & (u16)State.Renderer.Colors.Unknown3[4]);
            }
        }
    }

    // 0x6000db10
    void DrawTriangleTextureBlendTransparentBlack3Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000e570
    void DrawTriangleTextureBlendTransparentBlack3Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack3((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000efd0
    void DrawHorizontalLineTextureBlendTransparentBlack2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u += du;
            v += dv;

            if (tex != 0x0000)
            {
                *start = ((tex >> 1) & (u16)State.Renderer.Colors.Unknown1[8])
                    + ((*start >> 1) & (u16)State.Renderer.Colors.Unknown1[8]);
            }
        }
    }

    // 0x6000f060
    void DrawTriangleTextureBlendTransparentBlack2Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6000fac0
    void DrawTriangleTextureBlendTransparentBlack2Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60010520
    void DrawHorizontalLineTextureBlendTransparentBlack1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u16 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u += du;
            v += dv;

            if (tex != 0x0000)
            {
                *start = ((tex >> 2) & (u16)State.Renderer.Colors.Unknown3[4])
                    + ((*start >> 1) & (u16)State.Renderer.Colors.Unknown1[8])
                    + ((*start >> 2) & (u16)State.Renderer.Colors.Unknown3[4]);
            }
        }
    }

    // 0x600105c0
    void DrawTriangleTextureBlendTransparentBlack1Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60011020
    void DrawTriangleTextureBlendTransparentBlack1Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendTransparentBlack1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60012fe0
    void DrawHorizontalLinePaletteTextureVersion1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u8 tex = ((u8*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

            *start = *(u16*)((addr)State.Textures.Selected.Palette + RENDERER_PALETTE_READ_OFFSET + tex * sizeof(u32));
        }
    }

    // 0x60013040
    void DrawTrianglePaletteTextureVersion1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60013aa0
    void DrawTrianglePaletteTextureVersion2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60017070
    void DrawHorizontalLinePaletteTextureNoLastIndexVersion1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u8 tex = ((u8*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

            u += du;
            v += dv;

            if (tex != 0xFF)
            {
                *start = *(u16*)((addr)State.Textures.Selected.Palette + RENDERER_PALETTE_READ_OFFSET + tex * sizeof(u32));
            }
        }
    }

    // 0x600170e0
    void DrawTrianglePaletteTextureNoLastIndexVersion1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60017b40
    void DrawTrianglePaletteTextureNoLastIndexVersion2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLinePaletteTextureNoLastIndexVersion1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001b120
    void DrawTriangleTextureVertexColorGradient3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------
        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 topColor = (f32)(vTop->Color & 0xFF);
        f32 bottomColor = (f32)(vBottom->Color & 0xFF);
        f32 topBottomColorStep = (bottomColor - topColor) * invHeightTotal;

        f32 midColor = (f32)(vMid->Color & 0xFF);
        f32 topMidColorStep = (midColor - topColor) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((topBottomColorStep * dyTopMid + topColor) - midColor) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            du_dy *= State.Textures.Selected.WidthAsFloat;
            dv_dy *= State.Textures.Selected.WidthSquaredAsFloat;

            f32 currentColor = yOffsetFromTop * topBottomColorStep + topColor;
            f32 currentU = yOffsetFromTop * du_dy + vTop->UV.X * State.Textures.Selected.WidthAsFloat;
            f32 currentV = yOffsetFromTop * dv_dy + vTop->UV.Y * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortUpper);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_dy + uAtMid * State.Textures.Selected.WidthAsFloat;
            currentV = dyFromMid * dv_dy + vAtMid * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortLower);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentColor = yOffsetFromTop * topMidColorStep + (f32)(vTop->Color & 0xFF);

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortUpper) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dx_step;
                currentV += dv_dx_step;

                currentColor += topMidColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 bottomMidColor = (bottomColor - midColor) * invDyBottomMid;

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            currentColor = dyFromMid * bottomMidColor + midColor;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortLower) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_lower_step;
                currentV += dv_lower_step;

                currentColor += bottomMidColor;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001bdb0
    void DrawTriangleTextureVertexColorGradient4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------
        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 topColor = (f32)(vTop->Color & 0xFF);
        f32 bottomColor = (f32)(vBottom->Color & 0xFF);
        f32 topBottomColorStep = (bottomColor - topColor) * invHeightTotal;

        f32 midColor = (f32)(vMid->Color & 0xFF);
        f32 topMidColorStep = (midColor - topColor) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((topBottomColorStep * dyTopMid + topColor) - midColor) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            du_dy *= State.Textures.Selected.WidthAsFloat;
            dv_dy *= State.Textures.Selected.WidthSquaredAsFloat;

            f32 currentColor = yOffsetFromTop * topBottomColorStep + topColor;
            f32 currentU = yOffsetFromTop * du_dy + vTop->UV.X * State.Textures.Selected.WidthAsFloat;
            f32 currentV = yOffsetFromTop * dv_dy + vTop->UV.Y * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortUpper);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_dy + uAtMid * State.Textures.Selected.WidthAsFloat;
            currentV = dyFromMid * dv_dy + vAtMid * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortLower);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentColor = yOffsetFromTop * topMidColorStep + (f32)(vTop->Color & 0xFF);

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortUpper) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dx_step;
                currentV += dv_dx_step;

                currentColor += topMidColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 bottomMidColor = (bottomColor - midColor) * invDyBottomMid;

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            currentColor = dyFromMid * bottomMidColor + midColor;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortLower) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient2(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_lower_step;
                currentV += dv_lower_step;

                currentColor += bottomMidColor;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001cb40
    void DrawTriangleTextureVertexColorGradient1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------
        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 topColor = (f32)(vTop->Color & 0xFF);
        f32 bottomColor = (f32)(vBottom->Color & 0xFF);
        f32 topBottomColorStep = (bottomColor - topColor) * invHeightTotal;

        f32 midColor = (f32)(vMid->Color & 0xFF);
        f32 topMidColorStep = (midColor - topColor) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((topBottomColorStep * dyTopMid + topColor) - midColor) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            du_dy *= State.Textures.Selected.WidthAsFloat;
            dv_dy *= State.Textures.Selected.WidthSquaredAsFloat;

            f32 currentColor = yOffsetFromTop * topBottomColorStep + topColor;
            f32 currentU = yOffsetFromTop * du_dy + vTop->UV.X * State.Textures.Selected.WidthAsFloat;
            f32 currentV = yOffsetFromTop * dv_dy + vTop->UV.Y * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortUpper);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_dy + uAtMid * State.Textures.Selected.WidthAsFloat;
            currentV = dyFromMid * dv_dy + vAtMid * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortLower);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentColor = yOffsetFromTop * topMidColorStep + (f32)(vTop->Color & 0xFF);

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortUpper) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dx_step;
                currentV += dv_dx_step;

                currentColor += topMidColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 bottomMidColor = (bottomColor - midColor) * invDyBottomMid;

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            currentColor = dyFromMid * bottomMidColor + midColor;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortLower) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_lower_step;
                currentV += dv_lower_step;

                currentColor += bottomMidColor;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001d7d0
    void DrawTriangleTextureVertexColorGradient2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------
        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        f32 topColor = (f32)(vTop->Color & 0xFF);
        f32 bottomColor = (f32)(vBottom->Color & 0xFF);
        f32 topBottomColorStep = (bottomColor - topColor) * invHeightTotal;

        f32 midColor = (f32)(vMid->Color & 0xFF);
        f32 topMidColorStep = (midColor - topColor) * invDyTopMid;

        CALCULATE_WITH_103_079_215_104(VertexColorIncrement, ((topBottomColorStep * dyTopMid + topColor) - midColor) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            du_dy *= State.Textures.Selected.WidthAsFloat;
            dv_dy *= State.Textures.Selected.WidthSquaredAsFloat;

            f32 currentColor = yOffsetFromTop * topBottomColorStep + topColor;
            f32 currentU = yOffsetFromTop * du_dy + vTop->UV.X * State.Textures.Selected.WidthAsFloat;
            f32 currentV = yOffsetFromTop * dv_dy + vTop->UV.Y * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortUpper);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_dy + uAtMid * State.Textures.Selected.WidthAsFloat;
            currentV = dyFromMid * dv_dy + vAtMid * State.Textures.Selected.WidthSquaredAsFloat;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xShortLower);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xLong) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xLong) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_dy;
                currentV += dv_dy;

                currentColor += topBottomColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentColor = yOffsetFromTop * topMidColorStep + (f32)(vTop->Color & 0xFF);

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortUpper) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortUpper) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;

                currentU += du_dx_step;
                currentV += dv_dx_step;

                currentColor += topMidColorStep;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 bottomMidColor = (bottomColor - midColor) * invDyBottomMid;

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            currentColor = dyFromMid * bottomMidColor + midColor;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 start, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 end, xLong);

                if (start < State.ViewPort.X0) { start = State.ViewPort.X0; }
                if (State.ViewPort.X1 < end) { end = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)start - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)start - xShortLower) * tex_v + currentV));

                CALCULATE_WITH_103_079_215_104(u32 cc, (((f32)start - xShortLower) * invDeltaX + currentColor));

                u16* pixels = (u16*)(surface + start * sizeof(u16));

                if (start <= end) { DrawHorizontalLineTextureVertexColorGradient1(pixels, cc, (u32)(end - start), x0, y0); }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;

                currentU += du_lower_step;
                currentV += dv_lower_step;

                currentColor += bottomMidColor;
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001e560
    void DrawHorizontalLineTextureBlendColorMask5(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            // This function is being used with 32-bit textures (format 7).

            u32 pix = ((u32*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

            u32 indx = pix >> 16;

            if (indx != 15)
            {
                if (indx == 0)
                {
                    *start = (u16)pix;
                }
                else
                {
                    *start = (u16)pix
                        + ((*start >> 1) & (u16)State.Renderer.Colors.Unknown1[indx])
                        + ((*start >> 2) & (u16)State.Renderer.Colors.Unknown3[indx])
                        + ((*start >> 3) & (u16)State.Renderer.Colors.Unknown2[indx])
                        + ((*start >> 4) & (u16)State.Renderer.Colors.Unknown4[indx]);
                }
            }
        }
    }

    // 0x6001e650
    void DrawTriangleTextureBlendColorMask5Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------


        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001f0b0
    void DrawTriangleTextureBlendColorMask5Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------


        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask5((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6001fb10
    void DrawHorizontalLineTextureBlendColorMask6(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            // This function is being used with 32-bit textures (format 7).

            u32 tex = State.Textures.Selected.Pixels[2 * ((m1 + m2) >> 15)];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x6001fbf0
    void DrawTriangleTextureBlendColorMask6Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60020650
    void DrawTriangleTextureBlendColorMask6Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask6((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600210b0
    void DrawHorizontalLineTextureBlendColorMask4Version1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x60021190
    void DrawTriangleTextureBlendColorMask4Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60021bf0
    void DrawTriangleTextureBlendColorMask4Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60022650
    void DrawHorizontalLineTextureBlendColorMask3Version1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = ((State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 1) & State.Renderer.Colors.Unknown1[8])
                + ((State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 2) & State.Renderer.Colors.Unknown3[4]);

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x60022750
    void DrawTriangleTextureBlendColorMask3Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600231b0
    void DrawTriangleTextureBlendColorMask3Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60023c10
    void DrawHorizontalLineTextureBlendColorMask2Version1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 1 & State.Renderer.Colors.Unknown1[8];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x60023d00
    void DrawTriangleTextureBlendColorMask2Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60024760
    void DrawTriangleTextureBlendColorMask2Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600251c0
    void DrawHorizontalLineTextureBlendColorMask1Version1(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 2 & State.Renderer.Colors.Unknown3[4];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x600252b0
    void DrawTriangleTextureBlendColorMask1Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60025d10
    void DrawTriangleTextureBlendColorMask1Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version1((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60026770
    void DrawHorizontalLineTextureBlendColorMask4Version2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x60026860
    void DrawTriangleTextureBlendColorMask4Version3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600272c0
    void DrawTriangleTextureBlendColorMask4Version4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask4Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60027d20
    void DrawHorizontalLineTextureBlendColorMask3Version2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = ((State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 1) & State.Renderer.Colors.Unknown1[8])
                + ((State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 2) & State.Renderer.Colors.Unknown3[4]);

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }
    
    // 0x60027e20
    void DrawTriangleTextureBlendColorMask3Version3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60028880
    void DrawTriangleTextureBlendColorMask3Version4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask3Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600292e0
    void DrawHorizontalLineTextureBlendColorMask2Version2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 1 & State.Renderer.Colors.Unknown1[8];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x600293d0
    void DrawTriangleTextureBlendColorMask2Version3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60029e30
    void DrawTriangleTextureBlendColorMask2Version4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask2Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002a890
    void DrawHorizontalLineTextureBlendColorMask1Version2(u16* start, const u16* end, u32 u, u32 v, u32 du, u32 dv)
    {
        for (; start <= end; start++)
        {
            u16 pix = *start;

            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += du;
            v += dv;

            u32 tex = State.Textures.Selected.Pixels[(m1 + m2) >> 15] >> 2 & State.Renderer.Colors.Unknown3[4];

            u32 r = (tex & RedRendererColorMask) + (pix & RedRendererColorMask);

            if (RedRendererColorMask < r) { r = RedRendererColorMask; }

            u32 g = (tex & GreenRendererColorMask) + (pix & GreenRendererColorMask);

            if (GreenRendererColorMask < g) { g = GreenRendererColorMask; }

            u32 b = (tex & BlueRendererColorMask) + (pix & BlueRendererColorMask);

            if (BlueRendererColorMask < b) { b = BlueRendererColorMask; }

            *start = (u16)r | (u16)g | (u16)b;
        }
    }

    // 0x6002a980
    void DrawTriangleTextureBlendColorMask1Version3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));


                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002b3e0
    void DrawTriangleTextureBlendColorMask1Version4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));


                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                // Draw horizontal pixel span with properly interpolated UVs
                const addr ls = surface + spanStartX * sizeof(u16);
                const addr le = surface + spanEndX * sizeof(u16);

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                DrawHorizontalLineTextureBlendColorMask1Version2((u16*)ls, (u16*)le, x0, y0, State.Textures.U, State.Textures.V);

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002be40
    void DrawTriangleTextureBlend4Version1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002c830
    void DrawTriangleTextureBlend4Version2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLineTextureBlend4((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002d2c0
    void DrawHorizontalLinePaletteTextureVersion2(u16* pixels, u32 count, u32 u, u32 v)
    {
        for (u32 x = 0; x < count; x++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += State.Textures.U;
            v += State.Textures.V;

            u8 tex = ((u8*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

            pixels[x] = *(u16*)((addr)State.Textures.Selected.Palette + RENDERER_PALETTE_READ_OFFSET + tex * sizeof(u32));
        }
    }

    // 0x6002d320
    void DrawTrianglePaletteTextureVersion3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002dd80
    void DrawTrianglePaletteTextureVersion4(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002e860
    void DrawHorizontalLinePaletteTextureNoLastIndexVersion2(u16* pixels, u32 count, u32 u, u32 v)
    {
        for (u32 x = 0; x < count; x++)
        {
            u32 m1 = State.Textures.Selected.ModifierU & u;
            u32 m2 = State.Textures.Selected.ModifierV & v;

            u += State.Textures.U;
            v += State.Textures.V;

            u8 tex = ((u8*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

            if (tex != 0xFF)
            {
                *pixels = *(u16*)((addr)State.Textures.Selected.Palette + RENDERER_PALETTE_READ_OFFSET + tex * sizeof(u32));
            }
        }
    }

    // 0x6002e8d0
    void DrawTrianglePaletteTextureNoLastIndexVersion3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);
        f32 xShortUpper = yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X;
        f32 xLong = yOffsetFromTop * dxdyLong + vTop->XYZ.X;

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        f32 tex_u = (uAtMid - vMid->UV.X) * invDeltaX * texWidth;
        f32 tex_v = (vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq;

        CALCULATE_WITH_206_158_430_208(State.Textures.U, tex_u);
        CALCULATE_WITH_206_158_430_208(State.Textures.V, tex_v);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            f32 scaledDuDy = du_dy * texWidth;
            f32 scaledDvDy = dv_dy * texWidthSq;
            f32 currentU = yOffsetFromTop * scaledDuDy + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * scaledDvDy + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortUpper);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureNoLastIndexVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                // Step edge interpolators and texture coordinates
                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * scaledDuDy + uAtMid * texWidth;
            currentV = dyFromMid * scaledDvDy + vAtMid * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xLong);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xShortLower);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xLong) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xLong) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureNoLastIndexVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid * texWidth;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid * texWidthSq;

            f32 currentU = yOffsetFromTop * du_dx_step + vTop->UV.X * texWidth;
            f32 currentV = yOffsetFromTop * dv_dx_step + vTop->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortUpper);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortUpper) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortUpper) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureNoLastIndexVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortUpper += dxdyShortUpper;
                xLong += dxdyLong;
                currentU += du_dx_step;
                currentV += dv_dx_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid * texWidth;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid * texWidthSq;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            f32 xShortLower = dyFromMid * dxdyShortLower + vMid->XYZ.X;

            currentU = dyFromMid * du_lower_step + vMid->UV.X * texWidth;
            currentV = dyFromMid * dv_lower_step + vMid->UV.Y * texWidthSq;

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                CALCULATE_WITH_103_079_215_104_UP(s32 spanStartX, xShortLower);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 spanEndX, xLong);

                // X Viewport Clipping
                if (spanStartX < State.ViewPort.X0) { spanStartX = State.ViewPort.X0; }
                if (State.ViewPort.X1 < spanEndX) { spanEndX = State.ViewPort.X1; }

                //CALCULATE_WITH_206_158_430_208(u32 x0, currentU);
                //CALCULATE_WITH_206_158_430_208(u32 y0, currentV);

                CALCULATE_WITH_206_158_430_208(u32 x0, (((f32)spanStartX - xShortLower) * tex_u + currentU));
                CALCULATE_WITH_206_158_430_208(u32 y0, (((f32)spanStartX - xShortLower) * tex_v + currentV));

                if (spanStartX < spanEndX)
                {
                    DrawHorizontalLinePaletteTextureNoLastIndexVersion2((u16*)(surface + spanStartX * sizeof(u16)), (s32)(spanEndX - spanStartX), x0, y0);
                }

                xShortLower += dxdyShortLower;
                xLong += dxdyLong;
                currentU += du_lower_step;
                currentV += dv_lower_step;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x6002fe10
    void DrawTriangleNone(RTLVX* a, RTLVX* b, RTLVX* c) {}

    // 0x6002fe20
    void DrawHorizontalLineCurrentVertexColor(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = VertexColor;
        }
    }

    // 0x6002fe50
    void DrawTriangleVertexColor(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        RTLVX* begin = a;
        RTLVX* end = a;

        // -------------------------------------------------------------
        // STEP 1: Vertex Preprocessing / Color Setup
        // -------------------------------------------------------------

        CalculateVertexColor((s32)a->XYZ.X, (s32)b->XYZ.X, a->Color);

        // -------------------------------------------------------------
        // STEP 2: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // We want: 
        //   - 'begin' = Top vertex (smallest Y)
        //   - 'end'   = Middle vertex
        //   - 'c'     = Bottom vertex (largest Y)
        // -------------------------------------------------------------

        if (b->XYZ.Y < begin->XYZ.Y)
        {
            end = b;
            b = begin;
            State.Vertexes.Start = begin;
        }

        begin = end;

        if (c->XYZ.Y < end->XYZ.Y)
        {
            begin = c;
            State.Vertexes.Start = end;
            c = end;
        }

        end = b;

        if (c->XYZ.Y < b->XYZ.Y)
        {
            end = c;
            State.Vertexes.Start = b;
            c = b;
        }

        // -------------------------------------------------------------
        // STEP 3: Compute Edge Slopes (dx/dy)
        // longEdgeSlope = Long edge slope (from Top vertex 'begin' to Bottom vertex 'c')
        // shortEdgeSlope = Upper short edge slope (from Top vertex 'begin' to Middle vertex 'end')
        // -------------------------------------------------------------

        f32 upperHeight = end->XYZ.Y - begin->XYZ.Y;
        f32 longEdgeSlope = (c->XYZ.X - begin->XYZ.X) * (1.0f / (c->XYZ.Y - begin->XYZ.Y));
        f32 shortEdgeSlope = (1.0f / upperHeight) * (end->XYZ.X - begin->XYZ.X);

        // -------------------------------------------------------------
        // STEP 4: Y-Viewport Clipping & Scanline Range Setup
        // Convert float Y coordinates to integer scanline boundaries (y0 to y1)
        // -------------------------------------------------------------

        s32 y0 = ADJUSTPIXELUP(begin->XYZ.Y);
        s32 y1 = ADJUSTPIXELDOWN(end->XYZ.Y);

        if (end->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

        // Clamp scanlines to viewport bounds
        if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

        // Initialize initial X span positions for the top-to-middle phase
        f32 yOffsetFromTop = (f32)y0 - begin->XYZ.Y;
        f32 upperShortEdgeX = yOffsetFromTop * shortEdgeSlope + begin->XYZ.X; // Upper short edge X
        f32 longEdgeX = yOffsetFromTop * longEdgeSlope + begin->XYZ.X; // Long edge X

        // Calculate initial surface frame buffer pointer offset for row y0
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * y0;

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Top Half Rasterization (Top to Middle Vertex)
        // Checks triangle orientation (left-facing vs right-facing edge)
        // -------------------------------------------------------------

        if (longEdgeSlope * upperHeight + begin->XYZ.X <= end->XYZ.X)
        {
            // --- Sub-case A: Long edge is on the left ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, upperShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineCurrentVertexColor((u16*)ls, (u16*)le);

                // Step edge interpolators down by one scanline
                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- Transition to Phase 2: Middle to Bottom Vertex ---
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X); // New lower short edge slope (b -> c)
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Bottom Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, lowerShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineCurrentVertexColor((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Long edge is on the right (mirror logic) ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, upperShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineCurrentVertexColor((u16*)ls, (u16*)le);

                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // Transition to lower half for right-side long edge
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X);
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, lowerShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineCurrentVertexColor((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60030360
    void DrawHorizontalLineUnknown2(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = ((u16)State.Renderer.Colors.Unknown1[8] & (u16)(*start >> 1)) + State.Renderer.Colors.UnknownValue1;
        }
    }

    // 0x600303b0
    void DrawTriangleUnknownMask2(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        RTLVX* begin = a;
        RTLVX* end = a;

        // -------------------------------------------------------------
        // STEP 1: Vertex Preprocessing / Color Setup
        // -------------------------------------------------------------

        CalculateVertexColor((s32)a->XYZ.X, (s32)b->XYZ.X, a->Color);

        // -------------------------------------------------------------
        // STEP 2: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // We want: 
        //   - 'begin' = Top vertex (smallest Y)
        //   - 'end'   = Middle vertex
        //   - 'c'     = Bottom vertex (largest Y)
        // -------------------------------------------------------------

        if (b->XYZ.Y < begin->XYZ.Y)
        {
            end = b;
            b = begin;
            State.Vertexes.Start = begin;
        }

        begin = end;

        if (c->XYZ.Y < end->XYZ.Y)
        {
            begin = c;
            State.Vertexes.Start = end;
            c = end;
        }

        end = b;

        if (c->XYZ.Y < b->XYZ.Y)
        {
            end = c;
            State.Vertexes.Start = b;
            c = b;
        }

        // -------------------------------------------------------------
        // STEP 3: Compute Edge Slopes (dx/dy)
        // longEdgeSlope = Long edge slope (from Top vertex 'begin' to Bottom vertex 'c')
        // shortEdgeSlope = Upper short edge slope (from Top vertex 'begin' to Middle vertex 'end')
        // -------------------------------------------------------------

        f32 upperHeight = end->XYZ.Y - begin->XYZ.Y;
        f32 longEdgeSlope = (c->XYZ.X - begin->XYZ.X) * (1.0f / (c->XYZ.Y - begin->XYZ.Y));
        f32 shortEdgeSlope = (1.0f / upperHeight) * (end->XYZ.X - begin->XYZ.X);

        // -------------------------------------------------------------
        // STEP 4: Y-Viewport Clipping & Scanline Range Setup
        // Convert float Y coordinates to integer scanline boundaries (y0 to y1)
        // -------------------------------------------------------------

        s32 y0 = ADJUSTPIXELUP(begin->XYZ.Y);
        s32 y1 = ADJUSTPIXELDOWN(end->XYZ.Y);

        if (end->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

        // Clamp scanlines to viewport bounds
        if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

        // Initialize initial X span positions for the top-to-middle phase
        f32 yOffsetFromTop = (f32)y0 - begin->XYZ.Y;
        f32 upperShortEdgeX = yOffsetFromTop * shortEdgeSlope + begin->XYZ.X; // Upper short edge X
        f32 longEdgeX = yOffsetFromTop * longEdgeSlope + begin->XYZ.X; // Long edge X

        // Calculate initial surface frame buffer pointer offset for row y0
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * y0;

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Top Half Rasterization (Top to Middle Vertex)
        // Checks triangle orientation (left-facing vs right-facing edge)
        // -------------------------------------------------------------

        if (longEdgeSlope * upperHeight + begin->XYZ.X <= end->XYZ.X)
        {
            // --- Sub-case A: Long edge is on the left ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, upperShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown2((u16*)ls, (u16*)le);

                // Step edge interpolators down by one scanline
                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- Transition to Phase 2: Middle to Bottom Vertex ---
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X); // New lower short edge slope (b -> c)
            y0 = (s32)(end->XYZ.Y + 0.5f);
            y1 = (s32)(c->XYZ.Y - 0.5f);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Bottom Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, lowerShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown2((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Long edge is on the right (mirror logic) ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, upperShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown2((u16*)ls, (u16*)le);

                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // Transition to lower half for right-side long edge
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X);
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, lowerShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown2((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600308c0
    void DrawHorizontalLineUnknown3(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = ((u16)(*start >> 2) & (u16)State.Renderer.Colors.Unknown3[4]) +
                ((u16)(*start >> 1) & (u16)State.Renderer.Colors.Unknown1[8]) + State.Renderer.Colors.UnknownValue2;
        }
    }

    // 0x60030910
    void DrawTriangleUnknownMask3(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        RTLVX* begin = a;
        RTLVX* end = a;

        // -------------------------------------------------------------
        // STEP 1: Vertex Preprocessing / Color Setup
        // -------------------------------------------------------------

        CalculateVertexColor((s32)a->XYZ.X, (s32)b->XYZ.X, a->Color);

        // -------------------------------------------------------------
        // STEP 2: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // We want: 
        //   - 'begin' = Top vertex (smallest Y)
        //   - 'end'   = Middle vertex
        //   - 'c'     = Bottom vertex (largest Y)
        // -------------------------------------------------------------

        if (b->XYZ.Y < begin->XYZ.Y)
        {
            end = b;
            b = begin;
            State.Vertexes.Start = begin;
        }

        begin = end;

        if (c->XYZ.Y < end->XYZ.Y)
        {
            begin = c;
            State.Vertexes.Start = end;
            c = end;
        }

        end = b;

        if (c->XYZ.Y < b->XYZ.Y)
        {
            end = c;
            State.Vertexes.Start = b;
            c = b;
        }

        // -------------------------------------------------------------
        // STEP 3: Compute Edge Slopes (dx/dy)
        // longEdgeSlope = Long edge slope (from Top vertex 'begin' to Bottom vertex 'c')
        // shortEdgeSlope = Upper short edge slope (from Top vertex 'begin' to Middle vertex 'end')
        // -------------------------------------------------------------

        f32 upperHeight = end->XYZ.Y - begin->XYZ.Y;
        f32 longEdgeSlope = (c->XYZ.X - begin->XYZ.X) * (1.0f / (c->XYZ.Y - begin->XYZ.Y));
        f32 shortEdgeSlope = (1.0f / upperHeight) * (end->XYZ.X - begin->XYZ.X);

        // -------------------------------------------------------------
        // STEP 4: Y-Viewport Clipping & Scanline Range Setup
        // Convert float Y coordinates to integer scanline boundaries (y0 to y1)
        // -------------------------------------------------------------

        s32 y0 = ADJUSTPIXELUP(begin->XYZ.Y);
        s32 y1 = ADJUSTPIXELDOWN(end->XYZ.Y);

        if (end->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

        // Clamp scanlines to viewport bounds
        if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

        // Initialize initial X span positions for the top-to-middle phase
        f32 yOffsetFromTop = (f32)y0 - begin->XYZ.Y;
        f32 upperShortEdgeX = yOffsetFromTop * shortEdgeSlope + begin->XYZ.X; // Upper short edge X
        f32 longEdgeX = yOffsetFromTop * longEdgeSlope + begin->XYZ.X; // Long edge X

        // Calculate initial surface frame buffer pointer offset for row y0
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * y0;

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Top Half Rasterization (Top to Middle Vertex)
        // Checks triangle orientation (left-facing vs right-facing edge)
        // -------------------------------------------------------------

        if (longEdgeSlope * upperHeight + begin->XYZ.X <= end->XYZ.X)
        {
            // --- Sub-case A: Long edge is on the left ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, upperShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown3((u16*)ls, (u16*)le);

                // Step edge interpolators down by one scanline
                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- Transition to Phase 2: Middle to Bottom Vertex ---
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X); // New lower short edge slope (b -> c)
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Bottom Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, lowerShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown3((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Long edge is on the right (mirror logic) ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, upperShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown3((u16*)ls, (u16*)le);

                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // Transition to lower half for right-side long edge
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X);
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, lowerShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown3((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60030e20
    void DrawHorizontalLineUnknown1(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = ((u16)State.Renderer.Colors.Unknown3[4] & (u16)(*start >> 2)) + State.Renderer.Colors.UnknownValue3;
        }
    }

    // 0x60030e70
    void DrawTriangleUnknownMask1(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        RTLVX* begin = a;
        RTLVX* end = a;

        // -------------------------------------------------------------
        // STEP 1: Vertex Preprocessing / Color Setup
        // -------------------------------------------------------------

        CalculateVertexColor((s32)a->XYZ.X, (s32)b->XYZ.X, a->Color);

        // -------------------------------------------------------------
        // STEP 2: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // We want: 
        //   - 'begin' = Top vertex (smallest Y)
        //   - 'end'   = Middle vertex
        //   - 'c'     = Bottom vertex (largest Y)
        // -------------------------------------------------------------

        if (b->XYZ.Y < begin->XYZ.Y)
        {
            end = b;
            b = begin;
            State.Vertexes.Start = begin;
        }

        begin = end;

        if (c->XYZ.Y < end->XYZ.Y)
        {
            begin = c;
            State.Vertexes.Start = end;
            c = end;
        }

        end = b;

        if (c->XYZ.Y < b->XYZ.Y)
        {
            end = c;
            State.Vertexes.Start = b;
            c = b;
        }

        // -------------------------------------------------------------
        // STEP 3: Compute Edge Slopes (dx/dy)
        // longEdgeSlope = Long edge slope (from Top vertex 'begin' to Bottom vertex 'c')
        // shortEdgeSlope = Upper short edge slope (from Top vertex 'begin' to Middle vertex 'end')
        // -------------------------------------------------------------

        f32 upperHeight = end->XYZ.Y - begin->XYZ.Y;
        f32 longEdgeSlope = (c->XYZ.X - begin->XYZ.X) * (1.0f / (c->XYZ.Y - begin->XYZ.Y));
        f32 shortEdgeSlope = (1.0f / upperHeight) * (end->XYZ.X - begin->XYZ.X);

        // -------------------------------------------------------------
        // STEP 4: Y-Viewport Clipping & Scanline Range Setup
        // Convert float Y coordinates to integer scanline boundaries (y0 to y1)
        // -------------------------------------------------------------

        s32 y0 = ADJUSTPIXELUP(begin->XYZ.Y);
        s32 y1 = ADJUSTPIXELDOWN(end->XYZ.Y);

        if (end->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

        // Clamp scanlines to viewport bounds
        if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

        // Initialize initial X span positions for the top-to-middle phase
        f32 yOffsetFromTop = (f32)y0 - begin->XYZ.Y;
        f32 upperShortEdgeX = yOffsetFromTop * shortEdgeSlope + begin->XYZ.X; // Upper short edge X
        f32 longEdgeX = yOffsetFromTop * longEdgeSlope + begin->XYZ.X; // Long edge X

        // Calculate initial surface frame buffer pointer offset for row y0
        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * y0;

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Top Half Rasterization (Top to Middle Vertex)
        // Checks triangle orientation (left-facing vs right-facing edge)
        // -------------------------------------------------------------

        if (longEdgeSlope * upperHeight + begin->XYZ.X <= end->XYZ.X)
        {
            // --- Sub-case A: Long edge is on the left ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, upperShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown1((u16*)ls, (u16*)le);

                // Step edge interpolators down by one scanline
                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- Transition to Phase 2: Middle to Bottom Vertex ---
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X); // New lower short edge slope (b -> c)
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Bottom Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, longEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, lowerShortEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown1((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Long edge is on the right (mirror logic) ---
            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, upperShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown1((u16*)ls, (u16*)le);

                upperShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // Transition to lower half for right-side long edge
            shortEdgeSlope = (1.0f / (c->XYZ.Y - end->XYZ.Y)) * (c->XYZ.X - end->XYZ.X);
            y0 = ADJUSTPIXELUP(end->XYZ.Y);
            y1 = ADJUSTPIXELDOWN(c->XYZ.Y);

            if (c->XYZ.Y - (f32)y1 == 0.0f) { y1--; }

            if (y0 < State.ViewPort.Y0) { y0 = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < y1) { y1 = State.ViewPort.Y1; }

            f32 lowerShortEdgeX = ((f32)y0 - end->XYZ.Y) * shortEdgeSlope + end->XYZ.X;

            for (; y0 <= y1; y0++)
            {
                // Apply subpixel adjustments and fixed-point conversion for span bounds
                CALCULATE_WITH_103_079_215_104_UP(s32 x0, lowerShortEdgeX);
                CALCULATE_WITH_103_079_215_104_DOWN(s32 x1, longEdgeX);

                // Horizontal viewport clipping (X0 to X1)
                if (x0 < State.ViewPort.X0) { x0 = State.ViewPort.X0; }
                if (State.ViewPort.X1 < x1) { x1 = State.ViewPort.X1; }

                // Draw the horizontal span across the framebuffer surface
                const addr ls = surface + x0 * sizeof(u16);
                const addr le = surface + x1 * sizeof(u16);
                DrawHorizontalLineUnknown1((u16*)ls, (u16*)le);

                lowerShortEdgeX += shortEdgeSlope;
                longEdgeX += longEdgeSlope;

                // Advance surface pointer by 1 row stride
                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60031b00
    void DrawHorizontalLineVertexColor15Bit(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = (u16)(((State.Draw.Colors.Red >> 9) & 0x7C00)
                | ((State.Draw.Colors.Green >> 14) & 0x3E0)
                | ((State.Draw.Colors.Blue >> 19) & 0x1F));

            State.Draw.Colors.Red += State.Draw.Colors.Delta.Red;
            State.Draw.Colors.Green += State.Draw.Colors.Delta.Green;
            State.Draw.Colors.Blue += State.Draw.Colors.Delta.Blue;
        }
    }

    // 0x60031b90
    void DrawHorizontalLineVertexColor16Bit(u16* start, const u16* end)
    {
        for (; start <= end; start++)
        {
            *start = (u16)(((State.Draw.Colors.Red >> 8) & 0xF800)
                | ((State.Draw.Colors.Green >> 13) & 0x7E0)
                | ((State.Draw.Colors.Blue >> 19) & 0x1F));

            State.Draw.Colors.Red += State.Draw.Colors.Delta.Red;
            State.Draw.Colors.Green += State.Draw.Colors.Delta.Green;
            State.Draw.Colors.Blue += State.Draw.Colors.Delta.Blue;
        }
    }

    // 0x60031c20
    void DrawTriangleVertexColor15Bit(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 invDyMidBottom = 1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y);

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        s32 dxdyShortUpperMulti = (s32)(dxdyShortUpper * 65536.0f);
        s32 dxdyLongMulti = (s32)(dxdyLong * 65536.0f);

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;

        s32 xShortUpperMulti = (s32)((yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X) * 65536.0f);
        s32 xLongMulti = (s32)((yOffsetFromTop * dxdyLong + vTop->XYZ.X) * 65536.0f);

        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);

        f32 topRed = (f32)(vTop->Color & 0x00FF0000);
        f32 midRed = (f32)(vMid->Color & 0x00FF0000);
        f32 bottomRed = (f32)(vBottom->Color & 0x00FF0000);

        f32 midTopDeltaRed = (midRed - topRed) * invDyTopMid;
        f32 bottomTopDeltaRed = (bottomRed - topRed) * invHeightTotal;
        f32 bottomMidDeltaRed = (bottomRed - midRed) * invDyMidBottom;

        s32 redDeltaColor = (s32)(((bottomTopDeltaRed * dyTopMid + topRed) - midRed) * invDeltaX);

        f32 topGreen = (f32)((vTop->Color & 0x0000FF00) << 8);
        f32 midGreen = (f32)((vMid->Color & 0x0000FF00) << 8);
        f32 bottomGreen = (f32)((vBottom->Color & 0x0000FF00) << 8);

        f32 midTopDeltaGreen = (midGreen - topGreen) * invDyTopMid;
        f32 bottomTopDeltaGreen = (bottomGreen - topGreen) * invHeightTotal;
        f32 bottomMidDeltaGreen = (bottomGreen - midGreen) * invDyMidBottom;

        s32 greenDeltaColor = (s32)(((bottomTopDeltaGreen * dyTopMid + topGreen) - midGreen) * invDeltaX);

        f32 topBlue = (f32)((vTop->Color & 0x000000FF) << 16);
        f32 midBlue = (f32)((vMid->Color & 0x000000FF) << 16);
        f32 bottomBlue = (f32)((vBottom->Color & 0x000000FF) << 16);

        f32 midTopDeltaBlue = (midBlue - topBlue) * invDyTopMid;
        f32 bottomTopDeltaBlue = (bottomBlue - topBlue) * invHeightTotal;
        f32 bottomMidDeltaBlue = (bottomBlue - midBlue) * invDyMidBottom;

        s32 blueDeltaColor = (s32)(((bottomTopDeltaBlue * dyTopMid + topBlue) - midBlue) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5 and STEP 6
        // -------------------------------------------------------------

        if (vMid->XYZ.X < xLongAtMid)
        {
            s32 currentRed = (s32)(yOffsetFromTop * midTopDeltaRed + topRed);
            s32 currentGreen = (s32)(yOffsetFromTop * midTopDeltaGreen + topGreen);
            s32 currentBlue = (s32)(yOffsetFromTop * midTopDeltaBlue + topBlue);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xShortUpperMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor15Bit(start, end);

                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(midTopDeltaRed);
                currentGreen += (s32)(midTopDeltaGreen);
                currentBlue += (s32)(midTopDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            f32 scanLineStep = (vBottom->XYZ.X - vMid->XYZ.X) * (1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y));
            f32 scanLineDelta = scanLineStep * 65536.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;

            scanlineMidY = (s32)((dyFromMid * scanLineStep + vMid->XYZ.X) * 65536.0f);

            currentRed = (s32)(dyFromMid * bottomMidDeltaRed + midRed);
            currentGreen = (s32)(dyFromMid * bottomMidDeltaGreen + midGreen);
            currentBlue = (s32)(dyFromMid * bottomMidDeltaBlue + midBlue);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                u16* start = (u16*)(surface + ((scanlineMidY + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor15Bit(start, end);

                scanlineMidY += (s32)scanLineDelta;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomMidDeltaRed);
                currentGreen += (s32)(bottomMidDeltaGreen);
                currentBlue += (s32)(bottomMidDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            s32 currentRed = (s32)(yOffsetFromTop * bottomTopDeltaRed + topRed);
            s32 currentGreen = (s32)(yOffsetFromTop * bottomTopDeltaGreen + topGreen);
            s32 currentBlue = (s32)(yOffsetFromTop * bottomTopDeltaBlue + topBlue);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xShortUpperMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor15Bit(start, end);

                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomTopDeltaRed);
                currentGreen += (s32)(bottomTopDeltaGreen);
                currentBlue += (s32)(bottomTopDeltaBlue);

                surface = surface + State.Renderer.Settings.Width * 2;
            }

            f32 scanLineStep = (vBottom->XYZ.X - vMid->XYZ.X) * (1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y));
            f32 scanLineDelta = scanLineStep * 65536.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            scanlineMidY = (s32)((((f32)scanlineY - vMid->XYZ.Y) * scanLineStep + vMid->XYZ.X) * 65536.0f);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((scanlineMidY - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor15Bit(start, end);

                scanlineMidY += (s32)(scanLineDelta);
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomTopDeltaRed);
                currentGreen += (s32)(bottomTopDeltaGreen);
                currentBlue += (s32)(bottomTopDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60032900
    void DrawTriangleVertexColor16Bit(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 invDyMidBottom = 1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y);

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        s32 dxdyShortUpperMulti = (s32)(dxdyShortUpper * 65536.0f);
        s32 dxdyLongMulti = (s32)(dxdyLong * 65536.0f);

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;

        s32 xShortUpperMulti = (s32)((yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X) * 65536.0f);
        s32 xLongMulti = (s32)((yOffsetFromTop * dxdyLong + vTop->XYZ.X) * 65536.0f);

        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);

        f32 topRed = (f32)(vTop->Color & 0x00FF0000);
        f32 midRed = (f32)(vMid->Color & 0x00FF0000);
        f32 bottomRed = (f32)(vBottom->Color & 0x00FF0000);

        f32 midTopDeltaRed = (midRed - topRed) * invDyTopMid;
        f32 bottomTopDeltaRed = (bottomRed - topRed) * invHeightTotal;
        f32 bottomMidDeltaRed = (bottomRed - midRed) * invDyMidBottom;

        s32 redDeltaColor = (s32)(((bottomTopDeltaRed * dyTopMid + topRed) - midRed) * invDeltaX);

        f32 topGreen = (f32)((vTop->Color & 0x0000FF00) << 8);
        f32 midGreen = (f32)((vMid->Color & 0x0000FF00) << 8);
        f32 bottomGreen = (f32)((vBottom->Color & 0x0000FF00) << 8);

        f32 midTopDeltaGreen = (midGreen - topGreen) * invDyTopMid;
        f32 bottomTopDeltaGreen = (bottomGreen - topGreen) * invHeightTotal;
        f32 bottomMidDeltaGreen = (bottomGreen - midGreen) * invDyMidBottom;

        s32 greenDeltaColor = (s32)(((bottomTopDeltaGreen * dyTopMid + topGreen) - midGreen) * invDeltaX);

        f32 topBlue = (f32)((vTop->Color & 0x000000FF) << 16);
        f32 midBlue = (f32)((vMid->Color & 0x000000FF) << 16);
        f32 bottomBlue = (f32)((vBottom->Color & 0x000000FF) << 16);

        f32 midTopDeltaBlue = (midBlue - topBlue) * invDyTopMid;
        f32 bottomTopDeltaBlue = (bottomBlue - topBlue) * invHeightTotal;
        f32 bottomMidDeltaBlue = (bottomBlue - midBlue) * invDyMidBottom;

        s32 blueDeltaColor = (s32)(((bottomTopDeltaBlue * dyTopMid + topBlue) - midBlue) * invDeltaX);

        // -------------------------------------------------------------
        // STEP 5 and STEP 6
        // -------------------------------------------------------------

        if (vMid->XYZ.X < xLongAtMid)
        {
            s32 currentRed = (s32)(yOffsetFromTop * midTopDeltaRed + topRed);
            s32 currentGreen = (s32)(yOffsetFromTop * midTopDeltaGreen + topGreen);
            s32 currentBlue = (s32)(yOffsetFromTop * midTopDeltaBlue + topBlue);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xShortUpperMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor16Bit(start, end);

                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(midTopDeltaRed);
                currentGreen += (s32)(midTopDeltaGreen);
                currentBlue += (s32)(midTopDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            f32 scanLineStep = (vBottom->XYZ.X - vMid->XYZ.X) * (1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y));
            f32 scanLineDelta = scanLineStep * 65536.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;

            scanlineMidY = (s32)((dyFromMid * scanLineStep + vMid->XYZ.X) * 65536.0f);

            currentRed = (s32)(dyFromMid * bottomMidDeltaRed + midRed);
            currentGreen = (s32)(dyFromMid * bottomMidDeltaGreen + midGreen);
            currentBlue = (s32)(dyFromMid * bottomMidDeltaBlue + midBlue);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                u16* start = (u16*)(surface + ((scanlineMidY + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor16Bit(start, end);

                scanlineMidY += (s32)scanLineDelta;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomMidDeltaRed);
                currentGreen += (s32)(bottomMidDeltaGreen);
                currentBlue += (s32)(bottomMidDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            s32 currentRed = (s32)(yOffsetFromTop * bottomTopDeltaRed + topRed);
            s32 currentGreen = (s32)(yOffsetFromTop * bottomTopDeltaGreen + topGreen);
            s32 currentBlue = (s32)(yOffsetFromTop * bottomTopDeltaBlue + topBlue);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((xShortUpperMulti - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor16Bit(start, end);

                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomTopDeltaRed);
                currentGreen += (s32)(bottomTopDeltaGreen);
                currentBlue += (s32)(bottomTopDeltaBlue);

                surface = surface + State.Renderer.Settings.Width * 2;
            }

            f32 scanLineStep = (vBottom->XYZ.X - vMid->XYZ.X) * (1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y));
            f32 scanLineDelta = scanLineStep * 65536.0f;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            scanlineMidY = (s32)((((f32)scanlineY - vMid->XYZ.Y) * scanLineStep + vMid->XYZ.X) * 65536.0f);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                State.Draw.Colors.Delta.Red = redDeltaColor;
                State.Draw.Colors.Delta.Green = greenDeltaColor;
                State.Draw.Colors.Delta.Blue = blueDeltaColor;

                State.Draw.Colors.Red = currentRed;
                State.Draw.Colors.Green = currentGreen;
                State.Draw.Colors.Blue = currentBlue;

                u16* start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                u16* end = (u16*)(surface + ((scanlineMidY - 1) >> 16) * sizeof(u16));

                DrawHorizontalLineVertexColor16Bit(start, end);

                scanlineMidY += (s32)(scanLineDelta);
                xLongMulti += dxdyLongMulti;

                currentRed += (s32)(bottomTopDeltaRed);
                currentGreen += (s32)(bottomTopDeltaGreen);
                currentBlue += (s32)(bottomTopDeltaBlue);

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x600335a0
    void CalculateQuadColor(u32 color, u32 fallback)
    {
        const u32 calc = CalculateColor(color, fallback);

        if (calc != State.Quad.Color)
        {
            State.Quad.Color = calc;

            State.Quad.Colors[0] = 0x00;
            State.Quad.Colors[1] = (u16)State.Renderer.Colors.Unknown1[8] & ((calc & 0xFFFF) >> 1);
            State.Quad.Colors[2] = State.Quad.Colors[1];

            State.Quad.Colors[3] = State.Quad.Colors[1];
            State.Quad.Colors[4] = State.Quad.Colors[1];
            State.Quad.Colors[5] = State.Quad.Colors[1];

            State.Quad.Colors[6] = State.Quad.Colors[1];
            State.Quad.Colors[7] = State.Quad.Colors[1];
            State.Quad.Colors[8] = State.Quad.Colors[1];

            State.Quad.Colors[9] =
                ((u16)State.Renderer.Colors.Unknown3[4] & ((calc & 0xFFFF) >> 2)) + State.Quad.Colors[1];
            State.Quad.Colors[10] = State.Quad.Colors[9];
            State.Quad.Colors[11] = State.Quad.Colors[9];

            State.Quad.Colors[12] = calc;
            State.Quad.Colors[13] = calc;
            State.Quad.Colors[14] = calc;
            State.Quad.Colors[15] = calc;
        }
    }

    // 0x60033650
    void DrawQuadColorMask2(RTLVX* a, RTLVX* b, RTLVX* c, RTLVX* d)
    {
        CalculateQuadColor(a->Color, b->Color);

        /* 1. Order/select reference vertices by Y and X */

        RTLVX* v0 = c;
        RTLVX* vTop = a;
        if (c->XYZ.Y < a->XYZ.Y)
        {
            v0 = a; vTop = c;
            State.Vertexes.Start = a;
        }

        RTLVX* v1 = b;
        if (d->XYZ.Y < b->XYZ.Y)
        {
            v1 = d; d = b;
            State.Vertexes.Start = b;
        }

        RTLVX* vRight = v1;
        RTLVX* vOrigin = vTop;
        if (v1->XYZ.X < vTop->XYZ.X)
        {
            vRight = vTop; vOrigin = v1;
            State.Vertexes.Start = vTop;
        }

        vTop = v0;
        if (d->XYZ.X < v0->XYZ.X)
        {
            vTop = d;
            State.Vertexes.Start = v0;
        }

        /* 2. Compute Y and X spans and 15-bit fixed-point (32768.0) UV step deltas. */

        f32 h = vTop->XYZ.Y - vOrigin->XYZ.Y;
        if (1.0f <= h)
        {
            f32 w = vRight->XYZ.X - vOrigin->XYZ.X;
            if (1.0f <= w)
            {
                s32 uStep = (s32)(((vRight->UV.X - vOrigin->UV.X) / w)
                    * State.Textures.Selected.WidthAsFloat * 32768.0f);
                s32 vStep = (s32)(((vTop->UV.Y - vOrigin->UV.Y) / h)
                    * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                /* 3. Initialize starting fixed-point V coordinate. */
                s32 vFixed = (s32)(vOrigin->UV.Y * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                addr surface = (addr)State.Renderer.Surface.Surface
                    + RendererSurfaceStride * (s32)vOrigin->XYZ.Y + (s32)vOrigin->XYZ.X * sizeof(u16);

                s32 height = (s32)h - 1;
                s32 width = (s32)w - 1;

                /* 4. Outer scanline loop over vertical span. */
                for (s32 y = 0; y < height; y++, vFixed += vStep)
                {
                    u16* pixels = (u16*)surface;
                    s32 uFixed = (s32)(vOrigin->UV.X * State.Textures.Selected.WidthAsFloat * 32768.0f);

                    /* 5. Inner horizontal pixel loop across current scanline. */
                    for (s32 x = 0; x < width; x++, uFixed += uStep, pixels++)
                    {
                        u32 m1 = State.Textures.Selected.ModifierU & uFixed;
                        u32 m2 = State.Textures.Selected.ModifierV & vFixed;

                        // This function is being used with 32-bit textures (format 7).

                        u16 indx = State.Textures.Selected.Pixels[(m1 + m2) >> 15];

                        if (indx != 0)
                        {
                            *pixels = State.Quad.Colors[(u32)((u8)indx & 0xFFFFFF1F) >> 1];
                        }
                    }

                    surface += RendererSurfaceStride;
                }
            }
        }
    }

    // 0x60033850
    void DrawQuadColorMask3(RTLVX* a, RTLVX* b, RTLVX* c, RTLVX* d)
    {
        /* 1. Verify all 4 vertices fall within horizontal viewport bounds [X0, X1]
                and vertical viewport bounds [Y0, Y1] before rasterizing. */

        f32 x0 = (f32)State.ViewPort.X0;
        f32 x1 = (f32)State.ViewPort.X1;
        f32 y0 = (f32)State.ViewPort.Y0;
        f32 y1 = (f32)State.ViewPort.Y1;

        if (x0 <= a->XYZ.X && a->XYZ.X <= x1
            && x0 <= b->XYZ.X && b->XYZ.X <= x1
            && x0 <= c->XYZ.X && c->XYZ.X <= x1
            && x0 <= d->XYZ.X && d->XYZ.X <= x1
            && y0 <= a->XYZ.Y && a->XYZ.Y <= y1
            && y0 <= b->XYZ.Y && b->XYZ.Y <= y1
            && y0 <= c->XYZ.Y && c->XYZ.Y <= y1
            && y0 <= d->XYZ.Y && d->XYZ.Y <= y1)
        {
            /* 2. Order/select reference vertices by Y and X */

            RTLVX* v0 = c;
            RTLVX* vTop = a;
            if (c->XYZ.Y < a->XYZ.Y)
            {
                v0 = a; vTop = c;
                State.Vertexes.Start = a;
            }

            RTLVX* v1 = b;
            if (d->XYZ.Y < b->XYZ.Y) {
                v1 = d; d = b;
                State.Vertexes.Start = b;
            }

            RTLVX* vRight = v1;
            RTLVX* vOrigin = vTop;
            if (v1->XYZ.X < vTop->XYZ.X)
            {
                vRight = vTop; vOrigin = v1;
                State.Vertexes.Start = vTop;
            }

            vTop = v0;
            if (d->XYZ.X < v0->XYZ.X)
            {
                vTop = d;
                State.Vertexes.Start = v0;
            }

            /* 3. Compute Y and X spans and 15-bit fixed-point (32768.0) UV step deltas. */

            f32 h = vTop->XYZ.Y - vOrigin->XYZ.Y;

            if (1.0f <= h)
            {
                f32 w = vRight->XYZ.X - vOrigin->XYZ.X;

                if (1.0f <= w)
                {
                    s32 uStep = (s32)(((vRight->UV.X - vOrigin->UV.X) / w)
                        * State.Textures.Selected.WidthAsFloat * 32768.0f);
                    s32 vStep = (s32)(((vTop->UV.Y - vOrigin->UV.Y) / h)
                        * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                    /* 4. Initialize starting fixed-point V coordinate. */
                    s32 vFixed = (s32)(vOrigin->UV.Y * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                    addr surface = (addr)State.Renderer.Surface.Surface
                        + RendererSurfaceStride * (s32)vOrigin->XYZ.Y + (s32)vOrigin->XYZ.X * sizeof(u16);

                    u32 color = a->Color;

                    s32 height = (s32)h - 1;
                    s32 width = (s32)w - 1;

                    /* 5. Outer scanline loop over vertical span. */
                    for (s32 y = 0; y < height; y++, vFixed += vStep)
                    {
                        u16* pixels = (u16*)surface;
                        s32 uFixed = (s32)(vOrigin->UV.X * State.Textures.Selected.WidthAsFloat * 32768.0f);

                        /* 6. Inner horizontal pixel loop across current scanline. */
                        for (s32 x = 0; x < width; x++, uFixed += uStep, pixels++)
                        {
                            u32 m1 = State.Textures.Selected.ModifierU & uFixed;
                            u32 m2 = State.Textures.Selected.ModifierV & vFixed;

                            // This function is being used with 32-bit textures (format 7).

                            u32 texel = ((u32*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

                            u32 indx = texel >> 16;

                            if (indx != 15)
                            {
                                texel = texel & 0x1F;
                                u16 tex =
                                    (((texel * (color >> 16 & 0xFF)) >> 8) << (RedColorBitsOffset & 0x1F))
                                    | (((texel * (color >> 8 & 0xFF)) >> 8) << (GreenColorBitsSize & 0x1F))
                                    | (texel * (color & 0xFF) >> 8);

                                if (indx == 0)
                                {
                                    *pixels = tex;
                                }
                                else
                                {
                                    u16 pix = pixels[0];
                                    *pixels = tex
                                        + (pix >> 1 & (u16)State.Renderer.Colors.Unknown1[indx])
                                        + (pix >> 2 & (u16)State.Renderer.Colors.Unknown3[indx])
                                        + (pix >> 3 & (u16)State.Renderer.Colors.Unknown2[indx])
                                        + (pix >> 4 & (u16)State.Renderer.Colors.Unknown4[indx]);
                                }
                            }
                        }

                        surface += RendererSurfaceStride;
                    }
                }
            }
        }
    }

    // 0x60033c40
    void DrawQuadColorMask1(RTLVX* a, RTLVX* b, RTLVX* c, RTLVX* d)
    {
        /* 1. Verify all 4 vertices fall within horizontal viewport bounds [X0, X1]
            and vertical viewport bounds [Y0, Y1] before rasterizing. */

        f32 x0 = (f32)State.ViewPort.X0;
        f32 x1 = (f32)State.ViewPort.X1;
        f32 y0 = (f32)State.ViewPort.Y0;
        f32 y1 = (f32)State.ViewPort.Y1;

        if (x0 <= a->XYZ.X && a->XYZ.X <= x1
            && x0 <= b->XYZ.X && b->XYZ.X <= x1
            && x0 <= c->XYZ.X && c->XYZ.X <= x1
            && x0 <= d->XYZ.X && d->XYZ.X <= x1
            && y0 <= a->XYZ.Y && a->XYZ.Y <= y1
            && y0 <= b->XYZ.Y && b->XYZ.Y <= y1
            && y0 <= c->XYZ.Y && c->XYZ.Y <= y1
            && y0 <= d->XYZ.Y && d->XYZ.Y <= y1)
        {
            /* 2. Order/select reference vertices by Y and X */

            RTLVX* v0 = c;
            RTLVX* vTop = a;
            if (c->XYZ.Y < a->XYZ.Y)
            {
                v0 = a; vTop = c;
                State.Vertexes.Start = a;
            }

            RTLVX* v1 = b;
            if (d->XYZ.Y < b->XYZ.Y) {
                v1 = d; d = b;
                State.Vertexes.Start = b;
            }

            RTLVX* vRight = v1;
            RTLVX* vOrigin = vTop;
            if (v1->XYZ.X < vTop->XYZ.X)
            {
                vRight = vTop; vOrigin = v1;
                State.Vertexes.Start = vTop;
            }

            vTop = v0;
            if (d->XYZ.X < v0->XYZ.X)
            {
                vTop = d;
                State.Vertexes.Start = v0;
            }

            /* 3. Compute Y and X spans and 15-bit fixed-point (32768.0) UV step deltas. */

            f32 h = vTop->XYZ.Y - vOrigin->XYZ.Y;

            if (1.0f <= h)
            {
                f32 w = vRight->XYZ.X - vOrigin->XYZ.X;

                if (1.0f <= w)
                {
                    s32 uStep = (s32)(((vRight->UV.X - vOrigin->UV.X) / w)
                        * State.Textures.Selected.WidthAsFloat * 32768.0f);
                    s32 vStep = (s32)(((vTop->UV.Y - vOrigin->UV.Y) / h)
                        * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                    /* 4. Initialize starting fixed-point V coordinate. */
                    s32 vFixed = (s32)(vOrigin->UV.Y * State.Textures.Selected.WidthSquaredAsFloat * 32768.0f);

                    addr surface = (addr)State.Renderer.Surface.Surface
                        + RendererSurfaceStride * (s32)vOrigin->XYZ.Y + (s32)vOrigin->XYZ.X * sizeof(u16);

                    s32 height = (s32)h - 1;
                    s32 width = (s32)w - 1;

                    /* 5. Outer scanline loop over vertical span. */
                    for (s32 y = 0; y < height; y++, vFixed += vStep)
                    {
                        u16* pixels = (u16*)surface;
                        s32 uFixed = (s32)(vOrigin->UV.X * State.Textures.Selected.WidthAsFloat * 32768.0f);

                        /* 6. Inner horizontal pixel loop across current scanline. */
                        for (s32 x = 0; x < width; x++, uFixed += uStep, pixels++)
                        {
                            u32 m1 = State.Textures.Selected.ModifierU & uFixed;
                            u32 m2 = State.Textures.Selected.ModifierV & vFixed;

                            // This function is being used with 32-bit textures (format 7).

                            u32 texel = ((u32*)State.Textures.Selected.Pixels)[(m1 + m2) >> 15];

                            u32 indx = texel >> 16;

                            if (indx != 15)
                            {
                                if (indx == 0)
                                {
                                    *pixels = (u16)texel;
                                }
                                else
                                {
                                    u16 pix = ((u16*)surface)[0];
                                    *pixels = (u16)texel
                                        + (pix >> 1 & (u16)State.Renderer.Colors.Unknown1[indx])
                                        + (pix >> 2 & (u16)State.Renderer.Colors.Unknown3[indx])
                                        + (pix >> 3 & (u16)State.Renderer.Colors.Unknown2[indx])
                                        + (pix >> 4 & (u16)State.Renderer.Colors.Unknown4[indx]);
                                }
                            }
                        }

                        surface += RendererSurfaceStride;
                    }
                }
            }
        }
    }

    // 0x60033fe0
    void SetRendererDrawHorizontalLineDefaultFunction(DrawHorizontalLineParametrizedFunction lambda)
    {
        DrawHorizontalLineLambda = lambda;
    }

    // 0x60033ff0
    void DrawHorizontalLineTextureDefault(DrawTriangleStructure* params)
    {
        u16* start = params->Start;
        u16* end = params->End;

        u32 currentU = params->CurrentU;
        u32 currentV = params->CurrentV;
        const u32 stepU = params->StepU;
        const u32 stepV = params->StepV;

        const u32 modifier = params->Modifier;
        const u16* pixels = params->Pixels;

        for (; start <= end; start++)
        {
            currentU += stepU;
            currentV += stepV;
            *start = pixels[((currentV & modifier) + currentU) >> 15];
        }
    }

    void CallDrawHorizontalLineTextureLambda(DrawTriangleStructure* params)
    {
        // NOTE. This is a hack. The game can pass arbitrary function pointer with WATCOM calling convention.
        // I decided to suport it, for now, but it seems like the default handler is doing it's job just fine.
#if WIN64
#error "This function is not implemented for x64."
#else

#if defined(__WATCOMC__)
        DrawHorizontalLineLambda(params);
#else
        __asm
        {
            push eax;
            push ebx;
            push ecx;
            push edx;
            push edi;

            mov eax, params;
            call DrawHorizontalLineLambda;

            pop edi;
            pop edx;
            pop ecx;
            pop ebx;
            pop eax;
        }
#endif
#endif
    }

    // 0x60034050
    void DrawTriangleTextureDefault(RTLVX* a, RTLVX* b, RTLVX* c)
    {
        // Local vertex pointers for sorting (Top, Mid, Bottom)
        RTLVX* vTop = a;
        RTLVX* vMid = b;
        RTLVX* vBottom = c;

        // -------------------------------------------------------------
        // STEP 1: Sort Vertices Vertically by Y-Coordinate (Ascending)
        // -------------------------------------------------------------

        if (vMid->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vMid; vMid = temp;
        }

        if (vBottom->XYZ.Y < vTop->XYZ.Y)
        {
            State.Vertexes.Start = vTop;
            RTLVX* temp = vTop; vTop = vBottom; vBottom = temp;
        }

        if (vBottom->XYZ.Y < vMid->XYZ.Y)
        {
            State.Vertexes.Start = vMid;
            RTLVX* temp = vMid; vMid = vBottom; vBottom = temp;
        }

        if (vTop->UV.Y < State.Textures.Selected.WidthRatio1) { vTop->UV.Y = State.Textures.Selected.WidthRatio1; }
        if (vMid->UV.Y < State.Textures.Selected.WidthRatio1) { vMid->UV.Y = State.Textures.Selected.WidthRatio1; }
        if (vBottom->UV.Y < State.Textures.Selected.WidthRatio1) { vBottom->UV.Y = State.Textures.Selected.WidthRatio1; }

        if (vTop->UV.X < State.Textures.Selected.WidthRatio1) { vTop->UV.X = State.Textures.Selected.WidthRatio1; }
        if (vMid->UV.X < State.Textures.Selected.WidthRatio1) { vMid->UV.X = State.Textures.Selected.WidthRatio1; }
        if (vBottom->UV.X < State.Textures.Selected.WidthRatio1) { vBottom->UV.X = State.Textures.Selected.WidthRatio1; }

        // -------------------------------------------------------------
        // STEP 2: Compute Edge Slopes and Total Heights
        // -------------------------------------------------------------

        f32 totalHeight = vBottom->XYZ.Y - vTop->XYZ.Y;
        f32 invHeightTotal = 1.0f / totalHeight;

        f32 dyTopMid = vMid->XYZ.Y - vTop->XYZ.Y;
        f32 invDyTopMid = 1.0f / dyTopMid;

        f32 invDyMidBottom = 1.0f / (vBottom->XYZ.Y - vMid->XYZ.Y);

        f32 dxdyLong = (vBottom->XYZ.X - vTop->XYZ.X) * invHeightTotal;
        f32 dxdyShortUpper = (vMid->XYZ.X - vTop->XYZ.X) * invDyTopMid;
        f32 xLongAtMid = dxdyLong * dyTopMid + vTop->XYZ.X;

        s32 dxdyShortUpperMulti = (s32)(dxdyShortUpper * 65536.0f);
        s32 dxdyLongMulti = (s32)(dxdyLong * 65536.0f);

        // -------------------------------------------------------------
        // STEP 3: Y-Viewport Clipping & Scanline Range Setup
        // -------------------------------------------------------------

        s32 scanlineY = ADJUSTPIXELUP(vTop->XYZ.Y);
        s32 scanlineMidY = ADJUSTPIXELDOWN(vMid->XYZ.Y);

        if (vMid->XYZ.Y - (f32)scanlineMidY == 0.0f) { scanlineMidY--; }

        if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
        if (State.ViewPort.Y1 < scanlineMidY) { scanlineMidY = State.ViewPort.Y1; }

        f32 yOffsetFromTop = (f32)scanlineY - vTop->XYZ.Y;

        s32 xShortUpperMulti = (s32)((yOffsetFromTop * dxdyShortUpper + vTop->XYZ.X) * 65536.0f);
        s32 xLongMulti = (s32)((yOffsetFromTop * dxdyLong + vTop->XYZ.X) * 65536.0f);

        addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * scanlineY;

        // -------------------------------------------------------------
        // STEP 4: Texture UV Gradients Setup
        // -------------------------------------------------------------

        f32 du_dy = (vBottom->UV.X - vTop->UV.X) * invHeightTotal;
        f32 dv_dy = (vBottom->UV.Y - vTop->UV.Y) * invHeightTotal;

        f32 uAtMid = du_dy * dyTopMid + vTop->UV.X;
        f32 vAtMid = dv_dy * dyTopMid + vTop->UV.Y;

        f32 invDeltaX = 1.0f / (xLongAtMid - vMid->XYZ.X);

        const f32 texWidth = State.Textures.Selected.WidthAsFloat;
        const f32 texWidthSq = State.Textures.Selected.WidthSquaredAsFloat;

        // Precompute texture gradient constants for span drawer
        s32 step_u = (s32)((uAtMid - vMid->UV.X) * invDeltaX * texWidth * 32768.0f);
        s32 step_v = (s32)((vAtMid - vMid->UV.Y) * invDeltaX * texWidthSq * 32768.0f);

        // -------------------------------------------------------------
        // STEP 5: PHASE 1 - Upper Half Rasterization (Top to Middle)
        // -------------------------------------------------------------

        if (xLongAtMid <= vMid->XYZ.X)
        {
            s32 scaledDuDy = (s32)(du_dy * texWidth * 32768.0f);
            s32 scaledDvDy = (s32)(dv_dy * texWidthSq * 32768.0f);
            s32 currentU = (s32)(yOffsetFromTop * du_dy + vTop->UV.X * texWidth * 32768.0f);
            s32 currentV = (s32)(yOffsetFromTop * dv_dy + vTop->UV.Y * texWidthSq * 32768.0f);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                DrawTriangleParams.Start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                DrawTriangleParams.End = (u16*)(surface + ((xShortUpperMulti - 1) >> 16) * sizeof(u16));

                DrawTriangleParams.Pixels = State.Textures.Selected.Pixels;
                DrawTriangleParams.Palette = State.Textures.Selected.Palette;
                DrawTriangleParams.Modifier = State.Textures.Selected.ModifierV;

                DrawTriangleParams.CurrentU = currentU;
                DrawTriangleParams.CurrentV = currentV;

                DrawTriangleParams.StepU = step_u;
                DrawTriangleParams.StepV = step_v;

                DrawHorizontalLineLambda == DrawHorizontalLineTextureDefault
                    ? DrawHorizontalLineLambda(&DrawTriangleParams)
                    : CallDrawHorizontalLineTextureLambda(&DrawTriangleParams);

                // Step edge interpolators and texture coordinates
                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // -------------------------------------------------------------
            // STEP 6: PHASE 2 - Lower Half Rasterization (Middle to Bottom)
            // -------------------------------------------------------------

            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 dxdyShortLower = (dyBottomMid != 0.0f) ? (vBottom->XYZ.X - vMid->XYZ.X) / dyBottomMid : 0.0f;
            s32 dxdyShortLowerMulti = (s32)(dxdyShortLower * 65536.0f);

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }

            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            s32 xShortLowerMulti = (s32)((dyFromMid * dxdyShortLower + vMid->XYZ.X) * 65536.0f);

            scaledDuDy = (s32)(du_dy * texWidth * 32768.0f);
            scaledDvDy = (s32)(dv_dy * texWidthSq * 32768.0f);
            currentU = (s32)((dyFromMid * du_dy + uAtMid) * texWidth * 32768.0f);
            currentV = (s32)((dyFromMid * dv_dy + vAtMid) * texWidthSq * 32768.0f);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                DrawTriangleParams.Start = (u16*)(surface + ((xLongMulti + 0xFFFF) >> 16) * sizeof(u16));
                DrawTriangleParams.End = (u16*)(surface + ((xShortLowerMulti - 1) >> 16) * sizeof(u16));

                DrawTriangleParams.Pixels = State.Textures.Selected.Pixels;
                DrawTriangleParams.Palette = State.Textures.Selected.Palette;
                DrawTriangleParams.Modifier = State.Textures.Selected.ModifierV;

                DrawTriangleParams.CurrentU = currentU;
                DrawTriangleParams.CurrentV = currentV;

                DrawTriangleParams.StepU = step_u;
                DrawTriangleParams.StepV = step_v;

                DrawHorizontalLineLambda == DrawHorizontalLineTextureDefault
                    ? DrawHorizontalLineLambda(&DrawTriangleParams)
                    : CallDrawHorizontalLineTextureLambda(&DrawTriangleParams);

                // Step edge interpolators and texture coordinates
                xShortLowerMulti += dxdyShortLowerMulti;
                xLongMulti += dxdyLongMulti;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
        else
        {
            // --- Sub-case B: Short edge on left, Long edge on right (Alternate Orientation) ---
            f32 du_dx_step = (vMid->UV.X - vTop->UV.X) * invDyTopMid;
            f32 dv_dx_step = (vMid->UV.Y - vTop->UV.Y) * invDyTopMid;

            s32 scaledDuDy = (s32)(du_dx_step * texWidth * 32768.0f);
            s32 scaledDvDy = (s32)(dv_dx_step * texWidthSq * 32768.0f);

            s32 currentU = (s32)((yOffsetFromTop * du_dx_step + vTop->UV.X) * texWidth * 32768.0f);
            s32 currentV = (s32)((yOffsetFromTop * dv_dx_step + vTop->UV.Y) * texWidthSq * 32768.0f);

            for (; scanlineY <= scanlineMidY; scanlineY++)
            {
                DrawTriangleParams.Start = (u16*)(surface + ((xShortUpperMulti + 0xFFFF) >> 16) * sizeof(u16));
                DrawTriangleParams.End = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawTriangleParams.Pixels = State.Textures.Selected.Pixels;
                DrawTriangleParams.Palette = State.Textures.Selected.Palette;
                DrawTriangleParams.Modifier = State.Textures.Selected.ModifierV;

                DrawTriangleParams.CurrentU = currentU;
                DrawTriangleParams.CurrentV = currentV;

                DrawTriangleParams.StepU = step_u;
                DrawTriangleParams.StepV = step_v;

                DrawHorizontalLineLambda == DrawHorizontalLineTextureDefault
                    ? DrawHorizontalLineLambda(&DrawTriangleParams)
                    : CallDrawHorizontalLineTextureLambda(&DrawTriangleParams);

                // Step edge interpolators and texture coordinates
                xShortUpperMulti += dxdyShortUpperMulti;
                xLongMulti += dxdyLongMulti;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }

            // --- PHASE 2 (Sub-case B): Middle to Bottom ---
            f32 dyBottomMid = vBottom->XYZ.Y - vMid->XYZ.Y;
            f32 invDyBottomMid = (dyBottomMid != 0.0f) ? (1.0f / dyBottomMid) : 0.0f;
            f32 dxdyShortLower = (vBottom->XYZ.X - vMid->XYZ.X) * invDyBottomMid;

            s32 dxdyShortLowerMulti = (s32)(dxdyShortLower * 65536.0f);

            f32 du_lower_step = (vBottom->UV.X - vMid->UV.X) * invDyBottomMid;
            f32 dv_lower_step = (vBottom->UV.Y - vMid->UV.Y) * invDyBottomMid;

            scanlineY = ADJUSTPIXELUP(vMid->XYZ.Y);
            s32 scanlineBottomY = ADJUSTPIXELDOWN(vBottom->XYZ.Y);

            if (vBottom->XYZ.Y - (f32)scanlineBottomY == 0.0f) { scanlineBottomY--; }
            if (scanlineY < State.ViewPort.Y0) { scanlineY = State.ViewPort.Y0; }
            if (State.ViewPort.Y1 < scanlineBottomY) { scanlineBottomY = State.ViewPort.Y1; }

            f32 dyFromMid = (f32)scanlineY - vMid->XYZ.Y;
            s32 xShortLowerMulti = (s32)((dyFromMid * dxdyShortLower + vMid->XYZ.X) * 65536.0f);

            scaledDuDy = (s32)(du_lower_step * texWidth * 32768.0f);
            scaledDvDy = (s32)(dv_lower_step * texWidthSq * 32768.0f);

            currentU = (s32)((dyFromMid * du_lower_step + vMid->UV.X) * texWidth * 32768.0f);
            currentV = (s32)((dyFromMid * dv_lower_step + vMid->UV.Y) * texWidthSq * 32768.0f);

            for (; scanlineY <= scanlineBottomY; scanlineY++)
            {
                DrawTriangleParams.Start = (u16*)(surface + ((xShortLowerMulti + 0xFFFF) >> 16) * sizeof(u16));
                DrawTriangleParams.End = (u16*)(surface + ((xLongMulti - 1) >> 16) * sizeof(u16));

                DrawTriangleParams.Pixels = State.Textures.Selected.Pixels;
                DrawTriangleParams.Palette = State.Textures.Selected.Palette;
                DrawTriangleParams.Modifier = State.Textures.Selected.ModifierV;

                DrawTriangleParams.CurrentU = currentU;
                DrawTriangleParams.CurrentV = currentV;

                DrawTriangleParams.StepU = step_u;
                DrawTriangleParams.StepV = step_v;

                DrawHorizontalLineLambda == DrawHorizontalLineTextureDefault
                    ? DrawHorizontalLineLambda(&DrawTriangleParams)
                    : CallDrawHorizontalLineTextureLambda(&DrawTriangleParams);

                // Step edge interpolators and texture coordinates
                xShortLowerMulti += dxdyShortLowerMulti;
                xLongMulti += dxdyLongMulti;
                currentU += scaledDuDy;
                currentV += scaledDvDy;

                surface += State.Renderer.Settings.Width * sizeof(u16);
            }
        }
    }

    // 0x60034c20
    void DrawQuadViewPortTexture(RTLVX* vertex)
    {
        s32 x0 = (s32)(vertex->XYZ.X);
        s32 y0 = (s32)(vertex->XYZ.Y);

        s32 sx = x0 < State.ViewPort.X0 ? State.ViewPort.X0 : x0;
        s32 sy = y0 < State.ViewPort.Y0 ? State.ViewPort.Y0 : y0;

        s32 tsx = State.Textures.Selected.Width + x0;

        if (State.ViewPort.X1 + 1 < (s32)State.Textures.Selected.Width + x0)
        {
            tsx = State.ViewPort.X1 + 1;
        }

        s32 tsy = State.ViewPort.Y1 + 1;

        if ((s32)State.Textures.Selected.Width + y0 <= State.ViewPort.Y1 + 1)
        {
            tsy = State.Textures.Selected.Width + y0;
        }

        if (sx < (State.ViewPort.X1 + 1) && sy < (State.ViewPort.Y1 + 1)
            && State.ViewPort.X0 <= tsx && State.ViewPort.Y0 <= tsy)
        {
            s32 dx = tsx - sx;
            s32 tlx = (s32)State.Textures.Selected.Width - dx;

            addr texture = (addr)State.Textures.Selected.Pixels
                + (State.Textures.Selected.Width * (sy - y0) + (sx - x0)) * sizeof(u16);
            addr surface = (addr)State.Renderer.Surface.Surface + RendererSurfaceStride * sy + sx * sizeof(u16);

            s32 heigth = tsy - sy;
            s32 width = dx / sizeof(u16);

            for (s32 y = 0; y < heigth; y++, texture += tlx * 2)
            {
                u32* pixels = (u32*)surface;
                u32* texels = (u32*)texture;

                if (dx != 0)
                {
                    for (s32 x = 0; x < width; x++, pixels++, texels++)
                    {
                        u32 tex = texels[0];
                        if (tex != 0x00)
                        {
                            if ((tex & 0xFFFF0000) == 0)
                            {
                                *(u16*)pixels = (u16)tex;
                            }
                            else
                            {
                                if ((tex & 0xFFFF) != 0)
                                {
                                    *pixels = tex;
                                }
                                else
                                {
                                    *(u16*)((addr)pixels + sizeof(u16)) = (u16)(tex >> 16);
                                }
                            }
                        }
                    }

                    texture += dx * 2;
                    surface += dx * 2;
                }

                if ((dx & 1) != 0)
                {
                    if (*(u16*)texture != 0x00)
                    {
                        *(u16*)surface = *(u16*)texture;
                    }

                    surface += 2 * sizeof(u16);
                    texture += 2 * sizeof(u16);
                }

                surface += 4 * ((s32)RendererSurfaceStride / 2 - dx) / 2;
            }
        }
    }

    // 0x60034df0
    void DrawQuadVertexColor(RTLVX* a, RTLVX* b, RTLVX* c, RTLVX* d)
    {
        s32 x0 = (s32)a->XYZ.X;
        s32 y0 = (s32)a->XYZ.Y;
        s32 w = (s32)(c->XYZ.X - a->XYZ.X);
        s32 h = (s32)(c->XYZ.Y - a->XYZ.Y);

        if (w >= 0 && h >= 0 && x0 <= State.ViewPort.X1 && y0 <= State.ViewPort.Y1)
        {
            s32 x1 = w + x0;
            s32 y1 = h + y0;

            if (State.ViewPort.X0 <= x1 && State.ViewPort.Y0 <= y1)
            {
                s32 width = w;

                if (x0 < State.ViewPort.X0)
                {
                    x0 = 0;
                    width = x1;
                }

                s32 height = h;

                if (y0 < State.ViewPort.Y0)
                {
                    height = h + y0;
                    y0 = 0;
                }

                if (State.ViewPort.X1 < x0 + width)
                {
                    width = width - ((x0 + width) - State.ViewPort.X1);
                }

                if (State.ViewPort.Y1 < height + y0)
                {
                    height = height - ((height + y0) - State.ViewPort.Y1);
                }

                addr surface = (addr)State.Renderer.Surface.Surface
                    + x0 * sizeof(u16) + RendererSurfaceStride * y0;

                u32 ar = a->Color & 0x00FF0000;
                u32 ag = a->Color & 0x0000FF00;
                u32 ab = a->Color & 0x000000FF;

                u32 agm = ag * 0x100;
                u32 abm = ab * 0x10000;

                u32 br = b->Color & 0x00FF0000;
                u32 bg = b->Color & 0x0000FF00;
                u32 bb = b->Color & 0x000000FF;

                s32 bgm = bg * 0x100;
                u32 bbm = bb * 0x10000;

                u32 cr = c->Color & 0x00FF0000;
                u32 cg = c->Color & 0x0000FF00;
                u32 cb = c->Color & 0x000000FF;

                u32 cgm = cg * 0x100;
                u32 cbm = cb * 0x10000;

                u32 dr = d->Color & 0x00FF0000;
                u32 dg = d->Color & 0x0000FF00;
                u32 db = d->Color & 0x000000FF;

                u32 dgm = dg * 0x100;
                u32 dbm = db * 0x10000;

                s32 delta_ad_red = (d->Color & 0x00FF0000) - ar;
                s32 delta_cb_red = (c->Color & 0x00FF0000) - br;

                for (s32 y = 0; y < height; y++, surface += RendererSurfaceStride)
                {
                    u16* pixels = (u16*)surface;

                    u32 current_red = ar;
                    u32 current_green_modifier = agm;
                    u32 current_blue_modifier = abm;

                    for (s32 x = 0; x < width; x++, pixels++)
                    {
                        u16 red = 0, green = 0;
                        if (State.DX.Surfaces.Bits == GRAPHICS_BITS_PER_PIXEL_16)
                        {
                            red = (u16)((current_red >> 19) << 11);
                            green = (u16)((current_green_modifier >> 19) << 6);
                        }
                        else
                        {
                            red = (u16)((current_red >> 19) << 10);
                            green = (u16)((current_green_modifier >> 19) << 5);
                        }

                        *pixels = red | green | (u16)(current_blue_modifier >> 19);

                        current_red += (s32)(br - ar) / w;
                        current_green_modifier += (s32)(bgm - agm) / w;
                        current_blue_modifier += (s32)(bbm - abm) / w;
                    }

                    ar += delta_ad_red / h;

                    agm += (s32)(dgm - ag * 0x100) / h;
                    abm += (s32)(dbm - ab * 0x10000) / h;

                    br += delta_cb_red / h;

                    bgm += (s32)(cgm - bg * 0x100) / h;
                    bbm += (s32)(cbm - bb * 0x10000) / h;
                }
            }
        }
    }

    // 0x60035190
    void DrawQuadTextureDiagonal(RTLVX* a, RTLVX* c)
    {
        addr texture = (addr)State.Textures.Selected.Pixels;

        s32 x0 = (s32)(a->XYZ.X);
        s32 y0 = (s32)(a->XYZ.Y);
        s32 w = (s32)(c->XYZ.X) - x0;
        s32 h = (s32)(c->XYZ.Y) - y0;

        if ((w & 1) != 0)
        {
            w = w + 1;
        }

        if ((h & 1) != 0)
        {
            h = h + 1;
        }

        if (w > 0 && h > 0
            && x0 <= State.ViewPort.X1
            && y0 <= State.ViewPort.Y1
            && State.ViewPort.X0 <= (x0 + w)
            && State.ViewPort.Y0 <= (y0 + h))
        {
            s32 uStep = (s32)((State.Textures.Selected.Width * (c->UV.X - a->UV.X) / (f32)w) * 65535.0f);
            s32 vStep = (s32)((State.Textures.Selected.Height * (c->UV.Y - a->UV.Y) / (f32)h) * 65535.0f);

            if (x0 < State.ViewPort.X0)
            {
                w += x0;
                x0 = 0;
            }

            if (y0 < State.ViewPort.Y0)
            {
                h += y0;
                y0 = 0;
            }

            if (State.ViewPort.X1 + 1 < (w + x0))
            {
                w = w - ((w + x0) - State.ViewPort.X1);
            }

            if (State.ViewPort.Y1 + 1 < (h + y0))
            {
                h = h - ((h + y0) - State.ViewPort.Y1);
            }

            s32 modifier = 0;
            addr surface = (addr)State.Renderer.Surface.Surface
                + RendererSurfaceStride * y0 + x0 * sizeof(u16);

            for (s32 y = 0; y < h; y++, surface += RendererSurfaceStride)
            {
                s32 u = 0;
                u16* pixels = (u16*)surface;

                for (s32 x = 0; x < w / 2; x++, pixels += 2)
                {
                    s32 cu = u + uStep;
                    u16 tex = *(u16*)(texture + (u >> 16) * sizeof(u16));

                    u = cu + uStep;
                    u16 pix = *(u16*)(texture + (cu >> 16) * sizeof(u16));

                    if (pix == 0x00)
                    {
                        if (tex != 0x00)
                        {
                            pixels[0] = tex;
                        }
                    }
                    else if (tex == 0x00)
                    {
                        pixels[1] = pix;
                    }
                    else
                    {
                        *(u32*)pixels = (((u32)pix) << 16) | (u32)tex;
                    }
                }

                s32 md = (modifier + vStep) >> 16;
                modifier += vStep - md * 0x10000;

                texture += State.Textures.Selected.Width * md * sizeof(u16);
            }
        }
    }
}
