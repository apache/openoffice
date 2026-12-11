/**************************************************************
 *
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 *
 *************************************************************/

#pragma once

#include <sal/types.h>

// Plain-data interface between the Xlib-side KDESalGraphics and the
// Qt-side widget renderer (KDE6WidgetRender.cxx), architecture
// decision 5 in README_KDE6.md: this header must not include Qt, KF
// or X11 headers. Enum/flag values are the salnativewidget ones
// (ControlType/ControlPart/ControlState/ButtonValue), transported as
// plain integers.

namespace kde6render
{
    struct NativeControlRequest
    {
        sal_Int32  mnType;       // ControlType
        sal_Int32  mnPart;       // ControlPart
        sal_uInt32 mnState;      // ControlState flags
        sal_Int32  mnTristate;   // ButtonValue from ImplControlValue
        sal_Int32  mnX;          // control region, frame coordinates
        sal_Int32  mnY;
        sal_Int32  mnWidth;
        sal_Int32  mnHeight;
        bool       mbRtl;        // text direction

        // ScrollbarValue (valid when mnType == CTRL_SCROLLBAR)
        sal_Int32  mnScrollbarMin;
        sal_Int32  mnScrollbarMax;
        sal_Int32  mnScrollbarVisibleSize;
        sal_Int32  mnScrollbarCur;
        sal_uInt32 mnScrollbarThumbState;

        // SliderValue (valid when mnType == CTRL_SLIDER)
        sal_Int32  mnSliderMin;
        sal_Int32  mnSliderMax;
        sal_Int32  mnSliderCur;

        // SpinbuttonValue (valid when mbHasSpinValues)
        bool       mbHasSpinValues;
        sal_uInt32 mnSpinUpperState;
        sal_uInt32 mnSpinLowerState;
        sal_Int32  mnSpinUpperX;
        sal_Int32  mnSpinUpperY;
        sal_Int32  mnSpinUpperW;
        sal_Int32  mnSpinUpperH;
        sal_Int32  mnSpinLowerX;
        sal_Int32  mnSpinLowerY;
        sal_Int32  mnSpinLowerW;
        sal_Int32  mnSpinLowerH;

        // ImplControlValue::getNumericVal() (e.g. FRAME_DRAW_* style
        // for CTRL_FRAME region queries)
        sal_Int32  mnNumericVal;

        NativeControlRequest()
            : mnType(0), mnPart(0), mnState(0), mnTristate(0)
            , mnX(0), mnY(0), mnWidth(0), mnHeight(0), mbRtl(false)
            , mnScrollbarMin(0), mnScrollbarMax(0)
            , mnScrollbarVisibleSize(0), mnScrollbarCur(0)
            , mnScrollbarThumbState(0)
            , mnSliderMin(0), mnSliderMax(0), mnSliderCur(0)
            , mbHasSpinValues(false)
            , mnSpinUpperState(0), mnSpinLowerState(0)
            , mnSpinUpperX(0), mnSpinUpperY(0)
            , mnSpinUpperW(0), mnSpinUpperH(0)
            , mnSpinLowerX(0), mnSpinLowerY(0)
            , mnSpinLowerW(0), mnSpinLowerH(0)
            , mnNumericVal(0)
        {
        }
    };

    struct NativeControlRegion
    {
        bool      mbValid;
        sal_Int32 mnBoundX;
        sal_Int32 mnBoundY;
        sal_Int32 mnBoundW;
        sal_Int32 mnBoundH;
        sal_Int32 mnContentX;
        sal_Int32 mnContentY;
        sal_Int32 mnContentW;
        sal_Int32 mnContentH;

        NativeControlRegion()
            : mbValid(false)
            , mnBoundX(0), mnBoundY(0), mnBoundW(0), mnBoundH(0)
            , mnContentX(0), mnContentY(0), mnContentW(0), mnContentH(0)
        {
        }
    };

    struct RenderResult
    {
        sal_Int32      mnWidth;
        sal_Int32      mnHeight;
        unsigned char* mpPixels; // malloc'd, see RenderNativeControl

        RenderResult() : mnWidth(0), mnHeight(0), mpPixels(NULL) {}
    };

    // Render the native control described by rRequest with the Qt
    // style into an off-screen image. On success rResult receives a
    // tightly packed buffer of premultiplied 32-bit ARGB pixels
    // (4 bytes per pixel, row stride == width * 4, suitable for
    // direct use as XImage data at depth 32); release it with
    // FreePixels(). Returns false for unsupported type/part
    // combinations (same matrix as the KDE4 plugin).
    bool RenderNativeControl(const NativeControlRequest& rRequest,
                             RenderResult& rResult);

    bool GetNativeControlRegion(const NativeControlRequest& rRequest,
                                NativeControlRegion& rResult);

    // Pixel metric used by the Xlib side for frame-border clipping.
    int GetFrameWidth();

    void FreePixels(unsigned char* pPixels);
}
