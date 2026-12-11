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

// No precompiled_vcl.hxx in the KDE6 plugin TUs, see
// KDESalGraphics.cxx.
#include "KDESalFrame.hxx"

#include "KDE6Settings.hxx"
#include "KDESalGraphics.hxx"
#include "KDEXLib.hxx"

#include <svdata.hxx>
#include <vcl/font.hxx>
#include <vcl/fontmanager.hxx>
#include <vcl/settings.hxx>
#include <unx/pspgraphics.h>

namespace
{
    Color toColor(sal_uInt32 nRGB)
    {
        return Color(static_cast<sal_uInt8>(nRGB >> 16),
                     static_cast<sal_uInt8>(nRGB >> 8),
                     static_cast<sal_uInt8>(nRGB));
    }

    // Build a VCL Font from raw Qt font data (ported from the KDE4
    // plugin's toFont(), with Qt6 weight/stretch scales). The
    // stretch trap: Qt6 reports 0 for "any" stretch, which the old
    // <= ladder would map to UltraCondensed; treat 0 as normal.
    Font toFont(const kde6qt::FontData& rFontData,
                const ::com::sun::star::lang::Locale& rLocale)
    {
        psp::FastPrintFontInfo aInfo;
        aInfo.m_aFamilyName = String(rFontData.m_aFamily);
        aInfo.m_eItalic = rFontData.m_bItalic ? psp::italic::Italic
                                              : psp::italic::Upright;

        // Qt6 weight scale is 100..900 (Thin=100, Normal=400,
        // Bold=700, Black=900), unlike the Qt4 0..99 enum scale the
        // KDE4 ladder compared against.
        const sal_Int32 nWeight = rFontData.m_nWeight;
        if (nWeight <= 150)
            aInfo.m_eWeight = psp::weight::Thin;
        else if (nWeight <= 250)
            aInfo.m_eWeight = psp::weight::UltraLight;
        else if (nWeight <= 325)
            aInfo.m_eWeight = psp::weight::Light;
        else if (nWeight <= 375)
            aInfo.m_eWeight = psp::weight::SemiLight;
        else if (nWeight <= 450)
            aInfo.m_eWeight = psp::weight::Normal;
        else if (nWeight <= 550)
            aInfo.m_eWeight = psp::weight::Medium;
        else if (nWeight <= 650)
            aInfo.m_eWeight = psp::weight::SemiBold;
        else if (nWeight <= 750)
            aInfo.m_eWeight = psp::weight::Bold;
        else if (nWeight <= 850)
            aInfo.m_eWeight = psp::weight::UltraBold;
        else
            aInfo.m_eWeight = psp::weight::Black;

        // Qt6 stretch scale is a percentage (50=UltraCondensed,
        // 100=Unstretched, 200=UltraExpanded); 0 means "any".
        sal_Int32 nStretch = rFontData.m_nStretch == 0 ? 100 : rFontData.m_nStretch;
        if (nStretch <= 50)
            aInfo.m_eWidth = psp::width::UltraCondensed;
        else if (nStretch <= 62)
            aInfo.m_eWidth = psp::width::ExtraCondensed;
        else if (nStretch <= 75)
            aInfo.m_eWidth = psp::width::Condensed;
        else if (nStretch <= 87)
            aInfo.m_eWidth = psp::width::SemiCondensed;
        else if (nStretch <= 100)
            aInfo.m_eWidth = psp::width::Normal;
        else if (nStretch <= 112)
            aInfo.m_eWidth = psp::width::SemiExpanded;
        else if (nStretch <= 125)
            aInfo.m_eWidth = psp::width::Expanded;
        else if (nStretch <= 150)
            aInfo.m_eWidth = psp::width::ExtraExpanded;
        else
            aInfo.m_eWidth = psp::width::UltraExpanded;

        // match font to e.g. resolve "Sans"
        psp::PrintFontManager::get().matchFont(aInfo, rLocale);

        Font aFont(aInfo.m_aFamilyName, Size(0, rFontData.m_nPointSize));
        aFont.SetWeight(PspGraphics::ToFontWeight(aInfo.m_eWeight));
        aFont.SetWidthType(PspGraphics::ToFontWidth(aInfo.m_eWidth));
        aFont.SetItalic(PspGraphics::ToFontItalic(aInfo.m_eItalic));
        return aFont;
    }
}

KDESalFrame::KDESalFrame(SalFrame* pParent, sal_uLong nState) :
    X11SalFrame(pParent, nState)
{
}

KDESalFrame::KDESalFrame(sal_uLong nStyle, SystemParentData* pParentData) :
    X11SalFrame(NULL, nStyle, pParentData)
{
}

void KDESalFrame::Show(sal_Bool bVisible, sal_Bool bNoActivate)
{
    if (!GetParent() && !(GetStyle() & SAL_FRAME_STYLE_INTRO))
    {
        KDEXLib* pXLib = static_cast<KDEXLib*>(GetDisplay()->GetXLib());
        pXLib->doStartup();
    }

    X11SalFrame::Show(bVisible, bNoActivate);
}

void KDESalFrame::ReleaseGraphics(SalGraphics* pGraphics)
{
    for (int i = 0; i < nMaxGraphics; i++)
    {
        if (m_aGraphics[i].pGraphics == pGraphics)
        {
            m_aGraphics[i].bInUse = false;
            break;
        }
    }
}

void KDESalFrame::updateGraphics(bool bClear)
{
    Drawable aDrawable = bClear ? None : GetWindow();
    for (int i = 0; i < nMaxGraphics; i++)
    {
        if (m_aGraphics[i].bInUse)
            m_aGraphics[i].pGraphics->SetDrawable(aDrawable, GetScreenNumber());
    }
}

KDESalFrame::~KDESalFrame()
{
}

KDESalFrame::GraphicsHolder::~GraphicsHolder()
{
    delete pGraphics;
}

void KDESalFrame::UpdateSettings(AllSettings& rSettings)
{
    kde6qt::SettingsData aData;
    if (!kde6qt::FetchSettings(aData))
    {
        X11SalFrame::UpdateSettings(rSettings);
        return;
    }

    StyleSettings style(rSettings.GetStyleSettings());
    bool bSetTitleFont = false;

    style.SetActiveColor(toColor(aData.mnActiveColor));
    style.SetDeactiveColor(toColor(aData.mnDeactiveColor));
    style.SetActiveColor2(toColor(aData.mnActiveColor));
    style.SetDeactiveColor2(toColor(aData.mnDeactiveColor));
    style.SetActiveTextColor(toColor(aData.mnActiveTextColor));
    style.SetDeactiveTextColor(toColor(aData.mnDeactiveTextColor));

    if (aData.mbHasIconTheme)
    {
        rtl::OUString aTheme = aData.m_aIconTheme;
        // AOO ships no Breeze iconset; map it to the default style
        // instead of passing the name through blindly (unmatched
        // names are ignored by SetPreferredSymbolsStyleName anyway).
        if (aTheme.toAsciiLowerCase().indexOf(
                rtl::OUString::createFromAscii("breeze")) >= 0)
            aTheme = rtl::OUString::createFromAscii("default");
        style.SetPreferredSymbolsStyleName(aTheme);
    }
    if (aData.mbHasToolFont)
        style.SetToolFont(toFont(aData.m_aToolFont, rSettings.GetUILocale()));

    const Color aFore = toColor(aData.mnForeColor);
    const Color aBack = toColor(aData.mnBackColor);
    const Color aText = toColor(aData.mnTextColor);
    const Color aBase = toColor(aData.mnBaseColor);
    const Color aButn = toColor(aData.mnButtonTextColor);
    const Color aMid  = toColor(aData.mnMidColor);
    const Color aHigh = toColor(aData.mnHighlightColor);

    // Foreground
    style.SetRadioCheckTextColor(aFore);
    style.SetLabelTextColor(aFore);
    style.SetInfoTextColor(aFore);
    style.SetDialogTextColor(aFore);
    style.SetGroupTextColor(aFore);

    // Text
    style.SetFieldTextColor(aText);
    style.SetFieldRolloverTextColor(aText);
    style.SetWindowTextColor(aText);
    style.SetHelpTextColor(aText);

    // Base
    style.SetFieldColor(aBase);
    style.SetHelpColor(aBase);
    style.SetWindowColor(aBase);
    style.SetActiveTabColor(aBase);

    // Buttons
    style.SetButtonTextColor(aButn);
    style.SetButtonRolloverTextColor(aButn);

    // Disable color
    style.SetDisableColor(aMid);

    // Workspace
    style.SetWorkspaceColor(aMid);

    // Background
    style.Set3DColors(aBack);
    style.SetFaceColor(aBack);
    style.SetInactiveTabColor(aBack);
    style.SetDialogColor(aBack);

    if (aBack == COL_LIGHTGRAY)
        style.SetCheckedColor(Color(0xCC, 0xCC, 0xCC));
    else
    {
        Color aColor2 = style.GetLightColor();
        style.SetCheckedColor(Color(
            static_cast<sal_uInt8>((static_cast<sal_uInt16>(aBack.GetRed()) +
                                    static_cast<sal_uInt16>(aColor2.GetRed())) / 2),
            static_cast<sal_uInt8>((static_cast<sal_uInt16>(aBack.GetGreen()) +
                                    static_cast<sal_uInt16>(aColor2.GetGreen())) / 2),
            static_cast<sal_uInt8>((static_cast<sal_uInt16>(aBack.GetBlue()) +
                                    static_cast<sal_uInt16>(aColor2.GetBlue())) / 2)));
    }

    // Selection
    style.SetHighlightColor(aHigh);
    style.SetHighlightTextColor(toColor(aData.mnHighlightedTextColor));

    // Font
    Font aFont = toFont(aData.m_aAppFont, rSettings.GetUILocale());

    style.SetAppFont(aFont);
    style.SetHelpFont(aFont);

    if (aData.mbHasTitleFont)
    {
        style.SetTitleFont(toFont(aData.m_aTitleFont, rSettings.GetUILocale()));
        bSetTitleFont = true;
    }

    if (!bSetTitleFont)
        style.SetTitleFont(aFont);

    style.SetFloatTitleFont(aFont);
    style.SetMenuFont(aFont); // will be changed according to pMenuBar
    //style.SetToolFont( aFont ); //already set above
    style.SetLabelFont(aFont);
    style.SetInfoFont(aFont);
    style.SetRadioCheckFont(aFont);
    style.SetPushButtonFont(aFont);
    style.SetFieldFont(aFont);
    style.SetIconFont(aFont);
    style.SetGroupFont(aFont);

    const sal_Int32 nFlashTime = aData.mnCursorFlashMs;
    style.SetCursorBlinkTime(nFlashTime != 0 ? nFlashTime / 2 : STYLE_CURSOR_NOBLINKTIME);

    // Menu
    style.SetSkipDisabledInMenus(sal_True);

    const Color aMenuFore = toColor(aData.mnMenuForeColor);
    const Color aMenuBack = toColor(aData.mnMenuBackColor);

    style.SetMenuTextColor(aMenuFore);
    style.SetMenuBarTextColor(aMenuFore);
    style.SetMenuColor(aMenuBack);
    style.SetMenuBarColor(aMenuBack);
    style.SetMenuHighlightColor(toColor(aData.mnMenuHighlightColor));
    style.SetMenuHighlightTextColor(aMenuFore);

    // set special menubar highlight text color
    if (aData.mbHighContrastStyle)
        ImplGetSVData()->maNWFData.maMenuBarHighlightTextColor =
            toColor(aData.mnMenuHighlightedTextColor);
    else
        ImplGetSVData()->maNWFData.maMenuBarHighlightTextColor = aMenuFore;

    // Menu font
    style.SetMenuFont(toFont(aData.m_aMenuFont, rSettings.GetUILocale()));

    // Scroll bar size
    style.SetScrollBarSize(aData.mnScrollBarSize);

    rSettings.SetStyleSettings(style);
}

SalGraphics* KDESalFrame::GetGraphics()
{
    if (GetWindow())
    {
        for (int i = 0; i < nMaxGraphics; i++)
        {
            if (!m_aGraphics[i].bInUse)
            {
                m_aGraphics[i].bInUse = true;
                if (!m_aGraphics[i].pGraphics)
                {
                    m_aGraphics[i].pGraphics = new KDESalGraphics();
                    m_aGraphics[i].pGraphics->Init(this, GetWindow(), GetScreenNumber());
                }
                return m_aGraphics[i].pGraphics;
            }
        }
    }

    return NULL;
}
