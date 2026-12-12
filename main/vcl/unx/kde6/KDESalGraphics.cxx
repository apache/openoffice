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

// No precompiled_vcl.hxx in the KDE6 plugin TUs: the PCH pulls in
// X11 and sal headers in an order that conflicts with the strict
// Qt/X11 TU separation (architecture decision 5). Include what is
// needed directly, like KDEXLib.cxx does.
#include "KDESalGraphics.hxx"

#include "KDE6WidgetRender.hxx"

#include <X11/Xlib.h>

#include <cstdlib>
#include <cstring>

namespace
{
    void BuildRequest(kde6render::NativeControlRequest& rRequest,
                      ControlType nType, ControlPart nPart,
                      const Rectangle& rControlRegion,
                      ControlState nControlState,
                      const ImplControlValue& rValue)
    {
        rRequest.mnType = static_cast<sal_Int32>(nType);
        rRequest.mnPart = static_cast<sal_Int32>(nPart);
        rRequest.mnState = static_cast<sal_uInt32>(nControlState);
        rRequest.mnTristate = static_cast<sal_Int32>(rValue.getTristateVal());
        rRequest.mnNumericVal = static_cast<sal_Int32>(rValue.getNumericVal());
        rRequest.mnX = rControlRegion.Left();
        rRequest.mnY = rControlRegion.Top();
        rRequest.mnWidth = rControlRegion.GetWidth();
        rRequest.mnHeight = rControlRegion.GetHeight();
        // Direction is not carried by ImplControlValue (the KDE4
        // plugin ignored it as well); left-to-right for now.
        rRequest.mbRtl = false;

        if (rValue.getType() == CTRL_SCROLLBAR)
        {
            const ScrollbarValue* pSbVal =
                static_cast<const ScrollbarValue*>(&rValue);
            rRequest.mnScrollbarMin = static_cast<sal_Int32>(pSbVal->mnMin);
            rRequest.mnScrollbarMax = static_cast<sal_Int32>(pSbVal->mnMax);
            rRequest.mnScrollbarVisibleSize =
                static_cast<sal_Int32>(pSbVal->mnVisibleSize);
            rRequest.mnScrollbarCur = static_cast<sal_Int32>(pSbVal->mnCur);
            rRequest.mnScrollbarThumbState =
                static_cast<sal_uInt32>(pSbVal->mnThumbState);
        }
        else if (rValue.getType() == CTRL_SLIDER)
        {
            const SliderValue* pSlVal =
                static_cast<const SliderValue*>(&rValue);
            rRequest.mnSliderMin = static_cast<sal_Int32>(pSlVal->mnMin);
            rRequest.mnSliderMax = static_cast<sal_Int32>(pSlVal->mnMax);
            rRequest.mnSliderCur = static_cast<sal_Int32>(pSlVal->mnCur);
        }
        else if (rValue.getType() == CTRL_SPINBUTTONS)
        {
            const SpinbuttonValue* pSpinVal =
                static_cast<const SpinbuttonValue*>(&rValue);
            rRequest.mbHasSpinValues = true;
            rRequest.mnSpinUpperState =
                static_cast<sal_uInt32>(pSpinVal->mnUpperState);
            rRequest.mnSpinLowerState =
                static_cast<sal_uInt32>(pSpinVal->mnLowerState);
            rRequest.mnSpinUpperX = pSpinVal->maUpperRect.Left();
            rRequest.mnSpinUpperY = pSpinVal->maUpperRect.Top();
            rRequest.mnSpinUpperW = pSpinVal->maUpperRect.GetWidth();
            rRequest.mnSpinUpperH = pSpinVal->maUpperRect.GetHeight();
            rRequest.mnSpinLowerX = pSpinVal->maLowerRect.Left();
            rRequest.mnSpinLowerY = pSpinVal->maLowerRect.Top();
            rRequest.mnSpinLowerW = pSpinVal->maLowerRect.GetWidth();
            rRequest.mnSpinLowerH = pSpinVal->maLowerRect.GetHeight();
        }
    }
}

KDESalGraphics::KDESalGraphics() :
    m_aPixmap(0), m_nPixmapWidth(0), m_nPixmapHeight(0),
    m_nPixmapScreen(-1), m_nPixmapDepth(0), m_pPixmapVisual(NULL)
{
}

KDESalGraphics::~KDESalGraphics()
{
    if (m_aPixmap)
        XFreePixmap(GetXDisplay(), m_aPixmap);
}

// Same support matrix as the KDE4 plugin (including its unreachable
// tail after the final return, kept for fidelity).
sal_Bool KDESalGraphics::IsNativeControlSupported(ControlType type, ControlPart part)
{
    if (type == CTRL_PUSHBUTTON) return true;

    if (type == CTRL_MENUBAR) return true;

    if (type == CTRL_MENU_POPUP) return true;

    if (type == CTRL_EDITBOX) return true;

    if (type == CTRL_COMBOBOX) return true;

    if (type == CTRL_TOOLBAR) return true;

    if (type == CTRL_CHECKBOX) return true;

    if (type == CTRL_LISTBOX) return true;

    if (type == CTRL_LISTNODE) return true;

    if (type == CTRL_FRAME) return true;

    if (type == CTRL_SCROLLBAR) return true;

    if (type == CTRL_WINDOW_BACKGROUND) return true;

    if (type == CTRL_SPINBOX && (part == PART_ENTIRE_CONTROL || part == HAS_BACKGROUND_TEXTURE)) return true;

    // no spinbuttons for KDE, paint spinbox complete
    //if (type == CTRL_SPINBUTTONS) return true;

    if (type == CTRL_GROUPBOX) return true;

    if (type == CTRL_FIXEDLINE) return true;

    if (type == CTRL_FIXEDBORDER) return true;

    if (type == CTRL_TOOLTIP) return true;

    if (type == CTRL_RADIOBUTTON) return true;

    if (type == CTRL_SLIDER && (part == PART_TRACK_HORZ_AREA || part == PART_TRACK_VERT_AREA))
        return true;

    return false;

    if ((type == CTRL_TAB_ITEM) && (part == PART_ENTIRE_CONTROL)) return true;
    if ((type == CTRL_TAB_PANE) && (part == PART_ENTIRE_CONTROL)) return true;
    // no CTRL_TAB_BODY for KDE
    if ((type == CTRL_PROGRESS) && (part == PART_ENTIRE_CONTROL)) return true;

    return false;
}

sal_Bool KDESalGraphics::hitTestNativeControl(ControlType, ControlPart,
                                              const Rectangle&, const Point&,
                                              sal_Bool&)
{
    return sal_False;
}

sal_Bool KDESalGraphics::drawNativeControl(ControlType type, ControlPart part,
                                           const Rectangle& rControlRegion, ControlState nControlState,
                                           const ImplControlValue& value,
                                           const rtl::OUString&)
{
    // put not implemented types here
    if (type == CTRL_SPINBUTTONS)
    {
        return false;
    }

    kde6render::NativeControlRequest aRequest;
    BuildRequest(aRequest, type, part, rControlRegion, nControlState, value);

    if (type == CTRL_SPINBOX && part == PART_ALL_BUTTONS)
    {
        aRequest.mnType = static_cast<sal_Int32>(CTRL_SPINBUTTONS);
        Rectangle aButtonRect(aRequest.mnSpinUpperX, aRequest.mnSpinUpperY,
                              aRequest.mnSpinUpperX + aRequest.mnSpinUpperW - 1,
                              aRequest.mnSpinUpperY + aRequest.mnSpinUpperH - 1);
        Rectangle aLowerRect(aRequest.mnSpinLowerX, aRequest.mnSpinLowerY,
                             aRequest.mnSpinLowerX + aRequest.mnSpinLowerW - 1,
                             aRequest.mnSpinLowerY + aRequest.mnSpinLowerH - 1);
        aButtonRect.Union(aLowerRect);
        aRequest.mnX = aButtonRect.Left();
        aRequest.mnY = aButtonRect.Top();
        aRequest.mnWidth = aButtonRect.GetWidth();
        aRequest.mnHeight = aButtonRect.GetHeight();
    }

    kde6render::RenderResult aResult;
    if (!kde6render::RenderNativeControl(aRequest, aResult) ||
        !aResult.mpPixels || aResult.mnWidth <= 0 || aResult.mnHeight <= 0)
    {
        kde6render::FreePixels(aResult.mpPixels);
        return false;
    }

    GC gc = GetFontGC();
    if (!gc)
    {
        kde6render::FreePixels(aResult.mpPixels);
        return false;
    }

    const int nWidth = aResult.mnWidth;
    const int nHeight = aResult.mnHeight;
    const int nDepth = GetVisual().GetDepth();
    Display* pDisplay = GetXDisplay();

    // Cache identity includes screen, depth and visual: a pixmap
    // created for an incompatible screen/visual must never be
    // reused (a KDESalGraphics is normally bound to one frame and
    // screen for life, but do not rely on that implicitly).
    const int nScreen = GetScreenNumber();
    Visual* pVisual = GetVisual().GetVisual();
    if (m_aPixmap && (m_nPixmapWidth != nWidth || m_nPixmapHeight != nHeight ||
                      m_nPixmapScreen != nScreen || m_nPixmapDepth != nDepth ||
                      m_pPixmapVisual != pVisual))
    {
        XFreePixmap(pDisplay, m_aPixmap);
        m_aPixmap = 0;
        m_nPixmapWidth = 0;
        m_nPixmapHeight = 0;
        m_nPixmapScreen = -1;
        m_nPixmapDepth = 0;
        m_pPixmapVisual = NULL;
    }
    if (!m_aPixmap)
    {
        m_aPixmap = XCreatePixmap(pDisplay, GetDrawable(),
                                  static_cast<unsigned int>(nWidth),
                                  static_cast<unsigned int>(nHeight),
                                  static_cast<unsigned int>(nDepth));
        m_nPixmapWidth = nWidth;
        m_nPixmapHeight = nHeight;
        m_nPixmapScreen = nScreen;
        m_nPixmapDepth = nDepth;
        m_pPixmapVisual = pVisual;
    }

    if (nDepth != 24 && nDepth != 32)
    {
        kde6render::FreePixels(aResult.mpPixels);
        return false;
    }

    // Always hand Xlib 32 bits per pixel of data, also for depth-24
    // pixmaps: XCreateImage/XPutImage accept 32bpp image data for a
    // depth-24 drawable (the server applies the visual masks), and
    // empirically a packed 24bpp layout corrupts every pixel after
    // the first scanline position (see the XImage format audit in
    // README_KDE6.md). The buffer is tightly packed ARGB32
    // premultiplied (4 bytes per pixel, no stride padding), which
    // matches the LSBFirst XImage byte order used below.
    XImage* pImage = XCreateImage(pDisplay, GetVisual().GetVisual(),
                                  static_cast<unsigned int>(nDepth), ZPixmap, 0,
                                  reinterpret_cast<char*>(aResult.mpPixels),
                                  static_cast<unsigned int>(nWidth),
                                  static_cast<unsigned int>(nHeight),
                                  32, nWidth * 4);
    if (!pImage)
    {
        kde6render::FreePixels(aResult.mpPixels);
        return false;
    }
    pImage->byte_order = XImageByteOrder(pDisplay);

    XPutImage(pDisplay, m_aPixmap, gc, pImage, 0, 0, 0, 0,
              static_cast<unsigned int>(nWidth),
              static_cast<unsigned int>(nHeight));

    // The pixel buffer is ours; keep XDestroyImage from freeing it.
    pImage->data = NULL;
    XDestroyImage(pImage);
    kde6render::FreePixels(aResult.mpPixels);

    // For CTRL_FRAME, draw just the border (see KDE4 plugin,
    // issue 107945): clip away the interior when copying.
    XLIB_Region pTempClipRegion = 0;
    if (type == CTRL_FRAME)
    {
        const int nFrameWidth = kde6render::GetFrameWidth();
        pTempClipRegion = XCreateRegion();
        XRectangle xRect;
        xRect.x = static_cast<short>(aRequest.mnX);
        xRect.y = static_cast<short>(aRequest.mnY);
        xRect.width = static_cast<unsigned short>(aRequest.mnWidth);
        xRect.height = static_cast<unsigned short>(aRequest.mnHeight);
        XUnionRectWithRegion(&xRect, pTempClipRegion, pTempClipRegion);
        xRect.x += static_cast<short>(nFrameWidth);
        xRect.y += static_cast<short>(nFrameWidth);

        // do not crash for too small widgets (issue 112102)
        if (xRect.width > 2 * nFrameWidth && xRect.height > 2 * nFrameWidth)
        {
            xRect.width -= static_cast<unsigned short>(2 * nFrameWidth);
            xRect.height -= static_cast<unsigned short>(2 * nFrameWidth);

            XLIB_Region pSubtract = XCreateRegion();
            XUnionRectWithRegion(&xRect, pSubtract, pSubtract);
            XSubtractRegion(pTempClipRegion, pSubtract, pTempClipRegion);
            XDestroyRegion(pSubtract);
        }
    }

    if (pTempClipRegion)
    {
        if (mpClipRegion)
            XIntersectRegion(pTempClipRegion, mpClipRegion, pTempClipRegion);
        XSetRegion(pDisplay, gc, pTempClipRegion);
    }

    X11SalGraphics::CopyScreenArea(pDisplay,
        m_aPixmap, GetScreenNumber(), nDepth,
        GetDrawable(), GetScreenNumber(), nDepth,
        gc, 0, 0,
        static_cast<unsigned int>(nWidth),
        static_cast<unsigned int>(nHeight),
        aRequest.mnX, aRequest.mnY);

    if (pTempClipRegion)
    {
        if (mpClipRegion)
            XSetRegion(pDisplay, gc, mpClipRegion);
        else
            XSetClipMask(pDisplay, gc, None);
    }

    if (pTempClipRegion)
        XDestroyRegion(pTempClipRegion);

    return true;
}

sal_Bool KDESalGraphics::getNativeControlRegion(ControlType type, ControlPart part,
                                                const Rectangle& rControlRegion, ControlState nControlState,
                                                const ImplControlValue& value,
                                                const rtl::OUString&,
                                                Rectangle& rNativeBoundingRegion,
                                                Rectangle& rNativeContentRegion)
{
    kde6render::NativeControlRequest aRequest;
    BuildRequest(aRequest, type, part, rControlRegion, nControlState, value);

    kde6render::NativeControlRegion aResult;
    if (!kde6render::GetNativeControlRegion(aRequest, aResult))
        return false;

    rNativeBoundingRegion = Rectangle(
        Point(aResult.mnBoundX, aResult.mnBoundY),
        Size(aResult.mnBoundW, aResult.mnBoundH));
    rNativeContentRegion = Rectangle(
        Point(aResult.mnContentX, aResult.mnContentY),
        Size(aResult.mnContentW, aResult.mnContentH));
    return true;
}
