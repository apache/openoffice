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

// Qt/KF side of the Phase 4 settings fetch. Like KDE6QtApp.cxx and
// KDE6WidgetRender.cxx this TU must not include X11 headers or
// precompiled_vcl.hxx (architecture decision 5).

#define QT_NO_KEYWORDS 1
#include <QApplication>
#include <QFont>
#include <QMenuBar>
#include <QPalette>
#include <QStyle>

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>

#include "KDE6Settings.hxx"

#include <rtl/string.hxx>
#include <rtl/ustring.hxx>

namespace
{
    sal_uInt32 PackColor(const QColor& rColor)
    {
        return (static_cast<sal_uInt32>(rColor.red()) << 16) |
               (static_cast<sal_uInt32>(rColor.green()) << 8) |
               static_cast<sal_uInt32>(rColor.blue());
    }

    sal_uInt32 PaletteColor(const QPalette& rPalette,
                            QPalette::ColorGroup eGroup,
                            QPalette::ColorRole eRole)
    {
        return PackColor(rPalette.color(eGroup, eRole));
    }

    void FillFont(const QFont& rFont, kde6qt::FontData& rData)
    {
        const QString aFamily = rFont.family();
        const QByteArray aFamilyUtf8 = aFamily.toUtf8();
        rData.m_aFamily = rtl::OUString(
            aFamilyUtf8.constData(), aFamilyUtf8.size(),
            RTL_TEXTENCODING_UTF8);
        rData.m_nPointSize = rFont.pointSize();
        if (rData.m_nPointSize <= 0)
            rData.m_nPointSize = rFont.pixelSize();
        rData.m_nWeight = rFont.weight();
        rData.m_nStretch = rFont.stretch();
        rData.m_bItalic = rFont.italic();
        rData.m_bValid = true;
    }
}

namespace kde6qt
{

bool FetchSettings(SettingsData& rData)
{
    QApplication* pApp = qApp;
    if (!pApp)
        return false;

    const QPalette aPalette = pApp->palette();

    rData.mnActiveColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Window);
    rData.mnDeactiveColor =
        PaletteColor(aPalette, QPalette::Inactive, QPalette::Window);
    rData.mnActiveTextColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::WindowText);
    rData.mnDeactiveTextColor =
        PaletteColor(aPalette, QPalette::Inactive, QPalette::WindowText);

    rData.mnForeColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::WindowText);
    rData.mnBackColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Window);
    rData.mnTextColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Text);
    rData.mnBaseColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Base);
    rData.mnButtonTextColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::ButtonText);
    rData.mnMidColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Mid);
    rData.mnHighlightColor =
        PaletteColor(aPalette, QPalette::Active, QPalette::Highlight);
    rData.mnHighlightedTextColor =
        PackColor(aPalette.color(QPalette::HighlightedText));

    rData.mnCursorFlashMs = QApplication::cursorFlashTime();
    rData.mnScrollBarSize =
        pApp->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    rData.mbHighContrastStyle =
        pApp->style()->inherits("HighContrastStyle");

    FillFont(pApp->font(), rData.m_aAppFont);

    // Menu palette/font come from a QMenuBar widget, whose palette
    // and font the style customizes (KDE4 used KMenuBar here).
    {
        QMenuBar aMenuBar;
        const QPalette aMenuPalette = aMenuBar.palette();
        rData.mnMenuForeColor =
            PackColor(aMenuPalette.color(QPalette::ButtonText));
        rData.mnMenuBackColor =
            PackColor(aMenuPalette.color(QPalette::Button));
        rData.mnMenuHighlightColor =
            PackColor(aMenuPalette.color(QPalette::Highlight));
        rData.mnMenuHighlightedTextColor =
            PackColor(aMenuPalette.color(QPalette::HighlightedText));
        FillFont(aMenuBar.font(), rData.m_aMenuFont);
    }

    // Title font (WM group) and toolbar font/icon theme (Icons
    // group) from kdeglobals. All keys are optional: Plasma 6 no
    // longer writes every KDE4-era key (notably toolbarFont), hence
    // the hasKey() guards with app-font fallbacks on the caller side.
    KSharedConfigPtr xConfig = KSharedConfig::openConfig(
        QStringLiteral("kdeglobals"));
    if (xConfig.data())
    {
        KConfigGroup aWmGroup(xConfig, "WM");
        if (aWmGroup.hasKey(QStringLiteral("titleFont")))
        {
            FillFont(aWmGroup.readEntry(QStringLiteral("titleFont"), QFont()),
                     rData.m_aTitleFont);
            rData.mbHasTitleFont = rData.m_aTitleFont.m_bValid;
        }

        KConfigGroup aIconsGroup(xConfig, "Icons");
        if (aIconsGroup.hasKey(QStringLiteral("toolbarFont")))
        {
            FillFont(aIconsGroup.readEntry(QStringLiteral("toolbarFont"), QFont()),
                     rData.m_aToolFont);
            rData.mbHasToolFont = rData.m_aToolFont.m_bValid;
        }
        if (aIconsGroup.hasKey(QStringLiteral("Theme")))
        {
            const QString aTheme =
                aIconsGroup.readEntryUntranslated(QStringLiteral("Theme"), QString());
            const QByteArray aThemeUtf8 = aTheme.toUtf8();
            rData.m_aIconTheme = rtl::OUString(
                aThemeUtf8.constData(), aThemeUtf8.size(),
                RTL_TEXTENCODING_UTF8);
            rData.mbHasIconTheme = !aTheme.isEmpty();
        }
    }

    return true;
}

} // namespace kde6qt
