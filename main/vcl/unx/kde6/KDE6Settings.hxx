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
#include <rtl/ustring.hxx>

// Plain-data interface for KDE6 desktop settings (Phase 4):
// fetched on the Qt side (KDE6Settings.cxx, the only TU reading
// QPalette/QFont/KConfig) and applied on the Xlib side
// (KDESalFrame::UpdateSettings). This header must not include
// Qt, KF or X11 headers (architecture decision 5). Colors are
// packed 0xRRGGBB values.

namespace kde6qt
{
    struct FontData
    {
        rtl::OUString m_aFamily;
        sal_Int32     m_nPointSize; // <=0 if unknown
        sal_Int32     m_nWeight;    // raw Qt6 weight (100..900)
        sal_Int32     m_nStretch;   // raw Qt6 stretch percent (0 == any)
        bool          m_bItalic;
        bool          m_bValid;

        FontData()
            : m_nPointSize(0), m_nWeight(0), m_nStretch(0)
            , m_bItalic(false), m_bValid(false)
        {
        }
    };

    struct SettingsData
    {
        // QPalette-derived colors (Active group unless noted)
        sal_uInt32 mnActiveColor;
        sal_uInt32 mnDeactiveColor;
        sal_uInt32 mnActiveTextColor;
        sal_uInt32 mnDeactiveTextColor;
        sal_uInt32 mnForeColor;    // WindowText
        sal_uInt32 mnBackColor;    // Window
        sal_uInt32 mnTextColor;    // Text
        sal_uInt32 mnBaseColor;    // Base
        sal_uInt32 mnButtonTextColor;
        sal_uInt32 mnMidColor;
        sal_uInt32 mnHighlightColor;
        sal_uInt32 mnHighlightedTextColor;

        // QMenuBar-derived colors
        sal_uInt32 mnMenuForeColor;
        sal_uInt32 mnMenuBackColor;
        sal_uInt32 mnMenuHighlightColor;
        sal_uInt32 mnMenuHighlightedTextColor;
        bool       mbHighContrastStyle;

        sal_Int32  mnCursorFlashMs;
        sal_Int32  mnScrollBarSize;

        FontData   m_aAppFont;
        FontData   m_aMenuFont;
        FontData   m_aTitleFont;
        FontData   m_aToolFont;
        bool       mbHasTitleFont;
        bool       mbHasToolFont;

        rtl::OUString m_aIconTheme;
        bool          mbHasIconTheme;

        SettingsData()
            : mnActiveColor(0), mnDeactiveColor(0)
            , mnActiveTextColor(0), mnDeactiveTextColor(0)
            , mnForeColor(0), mnBackColor(0), mnTextColor(0)
            , mnBaseColor(0), mnButtonTextColor(0), mnMidColor(0)
            , mnHighlightColor(0), mnHighlightedTextColor(0)
            , mnMenuForeColor(0), mnMenuBackColor(0)
            , mnMenuHighlightColor(0), mnMenuHighlightedTextColor(0)
            , mbHighContrastStyle(false)
            , mnCursorFlashMs(0), mnScrollBarSize(0)
            , mbHasTitleFont(false), mbHasToolFont(false)
            , mbHasIconTheme(false)
        {
        }
    };

    // Fill rData from the live QApplication palette/fonts and the
    // kdeglobals configuration (KSharedConfig). Returns false if no
    // QApplication exists yet.
    bool FetchSettings(SettingsData& rData);
}
