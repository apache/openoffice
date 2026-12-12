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

#include <rtl/string.hxx>
#include <unx/saldisp.hxx>
#include <unx/salgdi.h>

// Xlib side of the KDE6 native-widget rendering: requests are
// flattened into plain data (KDE6WidgetRender.hxx), rendered by the
// Qt side into a premultiplied ARGB32 buffer, then copied here via
// XImage/XPutImage into a scratch pixmap and blitted with
// X11SalGraphics::CopyScreenArea (architecture decision 4). This
// translation unit must not include Qt/KF headers.
class KDESalGraphics : public X11SalGraphics
{
    Pixmap m_aPixmap;
    int    m_nPixmapWidth;
    int    m_nPixmapHeight;
    int    m_nPixmapScreen;
    int    m_nPixmapDepth;
    Visual* m_pPixmapVisual;

public:
    KDESalGraphics();
    virtual ~KDESalGraphics();

    virtual sal_Bool IsNativeControlSupported(ControlType type, ControlPart part);

    virtual sal_Bool hitTestNativeControl(ControlType type, ControlPart part,
                                          const Rectangle& rControlRegion, const Point& aPos,
                                          sal_Bool& rIsInside);

    virtual sal_Bool drawNativeControl(ControlType type, ControlPart part,
                                       const Rectangle& rControlRegion, ControlState nControlState,
                                       const ImplControlValue& aValue,
                                       const rtl::OUString& aCaption);

    virtual sal_Bool drawNativeControlText(ControlType, ControlPart,
                                           const Rectangle&, ControlState,
                                           const ImplControlValue&,
                                           const rtl::OUString&) { return false; }

    virtual sal_Bool getNativeControlRegion(ControlType type, ControlPart part,
                                             const Rectangle& rControlRegion, ControlState nControlState,
                                             const ImplControlValue& aValue,
                                             const rtl::OUString& aCaption,
                                             Rectangle& rNativeBoundingRegion, Rectangle& rNativeContentRegion);
};
