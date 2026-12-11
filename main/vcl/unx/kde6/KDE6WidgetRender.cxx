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

// This is the second translation unit of the KDE6 plugin including
// Qt/KF headers (besides KDE6QtApp.cxx). It must not include X11
// headers, and deliberately does not include precompiled_vcl.hxx
// (architecture decision 5 in README_KDE6.md). The drawing logic is
// ported from vcl/unx/kde4/KDESalGraphics.cxx: QStyleOptionFrameV2/V3
// becomes QStyleOptionFrame, kapp->style() becomes
// QApplication::style(), and palette/fontMetrics/direction/state are
// set explicitly on every option because there is no source widget.

#define QT_NO_KEYWORDS 1
#include <QApplication>
#include <QFrame>
#include <QImage>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>

#include "KDE6WidgetRender.hxx"

#include <vcl/decoview.hxx>
#include <vcl/salnativewidgets.hxx>

#include <cstdlib>
#include <cstring>

namespace
{
    // Conversion between VCL ControlState and Qt state flags
    // (ported from the KDE4 plugin).
    QStyle::State vclStateValue2StateFlag(sal_uInt32 nControlState,
                                          sal_Int32 nTristate)
    {
        QStyle::State nState =
            ((nControlState & CTRL_STATE_ENABLED) ? QStyle::State_Enabled : QStyle::State_None) |
            ((nControlState & CTRL_STATE_FOCUSED) ? QStyle::State_HasFocus : QStyle::State_None) |
            ((nControlState & CTRL_STATE_PRESSED) ? QStyle::State_Sunken : QStyle::State_None) |
            ((nControlState & CTRL_STATE_SELECTED) ? QStyle::State_Selected : QStyle::State_None) |
            ((nControlState & CTRL_STATE_ROLLOVER) ? QStyle::State_MouseOver : QStyle::State_None);

        switch (nTristate)
        {
            case BUTTONVALUE_ON:    nState |= QStyle::State_On;       break;
            case BUTTONVALUE_OFF:   nState |= QStyle::State_Off;      break;
            case BUTTONVALUE_MIXED: nState |= QStyle::State_NoChange; break;
            default: break;
        }

        return nState;
    }

    void prepareOption(QStyleOption* pOption, const QImage* pImage,
                       QStyle::State nState, bool bRtl)
    {
        pOption->state |= nState;
        pOption->rect = pImage->rect();
        pOption->palette = QApplication::palette();
        pOption->fontMetrics = QApplication::fontMetrics();
        pOption->direction = bRtl ? Qt::RightToLeft : Qt::LeftToRight;
    }

    void draw(QStyle::ControlElement element, QStyleOption* option,
              QImage* image, QStyle::State state, bool bRtl)
    {
        prepareOption(option, image, state, bRtl);
        QPainter painter(image);
        QApplication::style()->drawControl(element, option, &painter);
    }

    void draw(QStyle::PrimitiveElement element, QStyleOption* option,
              QImage* image, QStyle::State state, bool bRtl, int nAdjust = 0)
    {
        prepareOption(option, image, state, bRtl);
        if (nAdjust)
            option->rect.adjust(nAdjust, nAdjust, -nAdjust, -nAdjust);

        QPainter painter(image);
        QApplication::style()->drawPrimitive(element, option, &painter);
    }

    void draw(QStyle::ComplexControl element, QStyleOptionComplex* option,
              QImage* image, QStyle::State state, bool bRtl)
    {
        prepareOption(option, image, state, bRtl);
        QPainter painter(image);
        QApplication::style()->drawComplexControl(element, option, &painter);
    }

    int getFrameWidth()
    {
        static int s_nFrameWidth = -1;
        if (s_nFrameWidth < 0)
        {
            // fill in a default
            s_nFrameWidth = 2;
            QFrame aFrame(NULL);
            aFrame.setFrameRect(QRect(0, 0, 100, 30));
            aFrame.setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
            aFrame.ensurePolished();
            s_nFrameWidth = aFrame.frameWidth();
        }
        return s_nFrameWidth;
    }

    void drawFrame(QStyle::PrimitiveElement element, QImage* image,
                   QStyle::State state, bool bRtl)
    {
        QStyleOptionFrame option;
        option.frameShape = QFrame::StyledPanel;
        option.state = QStyle::State_Sunken;

        draw(element, &option, image, state, bRtl);
    }
}

namespace kde6render
{

bool RenderNativeControl(const NativeControlRequest& rRequest,
                         RenderResult& rResult)
{
    if (!QCoreApplication::instance())
        return false;

    const ControlType nType = static_cast<ControlType>(rRequest.mnType);
    const ControlPart nPart = static_cast<ControlPart>(rRequest.mnPart);
    const QStyle::State nState =
        vclStateValue2StateFlag(rRequest.mnState, rRequest.mnTristate);
    const bool bRtl = rRequest.mbRtl;
    const int nWidth = rRequest.mnWidth;
    const int nHeight = rRequest.mnHeight;

    // Direct CTRL_SPINBUTTONS is not implemented (as in KDE4); spin
    // boxes arrive as CTRL_SPINBOX.
    if (nType == CTRL_SPINBUTTONS)
        return false;
    if (nWidth <= 0 || nHeight <= 0)
        return false;

    QImage aImage(nWidth, nHeight, QImage::Format_ARGB32_Premultiplied);
    aImage.fill(QApplication::palette().color(QPalette::Window).rgb());

    bool bReturnVal = true;

    if (nType == CTRL_PUSHBUTTON)
    {
        QStyleOptionButton option;
        draw(QStyle::CE_PushButton, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_MENUBAR)
    {
        if (nPart == PART_MENU_ITEM)
        {
            QStyleOptionMenuItem option;
            draw(QStyle::CE_MenuBarItem, &option, &aImage, nState, bRtl);
        }
        else if (nPart == PART_ENTIRE_CONTROL)
        {
        }
        else
        {
            bReturnVal = false;
        }
    }
    else if (nType == CTRL_MENU_POPUP)
    {
        if (nPart == PART_MENU_ITEM)
        {
            QStyleOptionMenuItem option;
            draw(QStyle::CE_MenuItem, &option, &aImage, nState, bRtl);
        }
        else if (nPart == PART_MENU_ITEM_CHECK_MARK && (rRequest.mnState & CTRL_STATE_PRESSED))
        {
            QStyleOptionButton option;
            draw(QStyle::PE_IndicatorMenuCheckMark, &option, &aImage, nState, bRtl);
        }
        else if (nPart == PART_MENU_ITEM_RADIO_MARK && (rRequest.mnState & CTRL_STATE_PRESSED))
        {
            QStyleOptionButton option;
            draw(QStyle::PE_IndicatorRadioButton, &option, &aImage, nState, bRtl);
        }
        else
        {
            QStyleOptionFrame option;
            option.frameShape = QFrame::StyledPanel;
            draw(QStyle::PE_FrameMenu, &option, &aImage, nState, bRtl);
        }
    }
    else if ((nType == CTRL_TOOLBAR) && (nPart == PART_BUTTON))
    {
        QStyleOptionToolButton option;

        option.arrowType = Qt::NoArrow;
        option.subControls = QStyle::SC_ToolButton;

        option.state = nState;
        option.state |= QStyle::State_Raised | QStyle::State_Enabled | QStyle::State_AutoRaise;

        draw(QStyle::CC_ToolButton, &option, &aImage, nState, bRtl);
    }
    else if ((nType == CTRL_TOOLBAR) && (nPart == PART_ENTIRE_CONTROL))
    {
        QStyleOptionToolBar option;

        option.rect = QRect(0, 0, nWidth, nHeight);
        option.state = nState;

        draw(QStyle::CE_ToolBar, &option, &aImage, nState, bRtl);
    }
    else if ((nType == CTRL_TOOLBAR) && (nPart == PART_THUMB_VERT))
    {
        QStyleOption option;
        option.state = QStyle::State_Horizontal;

        draw(QStyle::PE_IndicatorToolBarHandle, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_EDITBOX)
    {
        QStyleOptionFrame option;
        draw(QStyle::PE_PanelLineEdit, &option, &aImage, nState, bRtl, 2);
        draw(QStyle::PE_FrameLineEdit, &option, &aImage, nState, bRtl, 0);
    }
    else if (nType == CTRL_COMBOBOX)
    {
        QStyleOptionComboBox option;
        option.editable = true;

        draw(QStyle::CC_ComboBox, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_LISTBOX)
    {
        if (nPart == PART_WINDOW)
        {
            drawFrame(QStyle::PE_Frame, &aImage, nState, bRtl);
        }
        else
        {
            QStyleOptionComboBox option;
            if (nPart == PART_SUB_EDIT)
            {
                draw(QStyle::CE_ComboBoxLabel, &option, &aImage, nState, bRtl);
            }
            else
            {
                draw(QStyle::CC_ComboBox, &option, &aImage, nState, bRtl);
            }
        }
    }
    else if (nType == CTRL_LISTNODE)
    {
        QStyleOption option;
        option.state = QStyle::State_Item | QStyle::State_Children;

        if (rRequest.mnState & CTRL_STATE_PRESSED)
            option.state |= QStyle::State_Open;

        draw(QStyle::PE_IndicatorBranch, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_CHECKBOX)
    {
        QStyleOptionButton option;
        draw(QStyle::CE_CheckBox, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_SCROLLBAR)
    {
        if ((nPart == PART_DRAW_BACKGROUND_VERT) || (nPart == PART_DRAW_BACKGROUND_HORZ))
        {
            QStyleOptionSlider option;

            //if the scroll bar is active (aka not degenerate...allow for hover events
            if (rRequest.mnScrollbarVisibleSize < rRequest.mnScrollbarMax)
                option.state = QStyle::State_MouseOver;

            //horizontal or vertical
            if (nPart == PART_DRAW_BACKGROUND_VERT)
                option.orientation = Qt::Vertical;
            else
                option.state |= QStyle::State_Horizontal;

            //setup parameters from the OO values
            option.minimum = rRequest.mnScrollbarMin;
            option.maximum = rRequest.mnScrollbarMax - rRequest.mnScrollbarVisibleSize;
            option.sliderValue = rRequest.mnScrollbarCur;
            option.sliderPosition = rRequest.mnScrollbarCur;
            option.pageStep = rRequest.mnScrollbarVisibleSize;

            //setup the active control...always the slider
            if (rRequest.mnScrollbarThumbState & CTRL_STATE_ROLLOVER)
                option.activeSubControls = QStyle::SC_ScrollBarSlider;

            draw(QStyle::CC_ScrollBar, &option, &aImage, nState, bRtl);
        }
        else
        {
            bReturnVal = false;
        }
    }
    else if (nType == CTRL_SPINBOX)
    {
        QStyleOptionSpinBox option;

        // determine active control
        if (rRequest.mbHasSpinValues)
        {
            if ((rRequest.mnSpinUpperState & CTRL_STATE_PRESSED))
                option.activeSubControls |= QStyle::SC_SpinBoxUp;
            if ((rRequest.mnSpinLowerState & CTRL_STATE_PRESSED))
                option.activeSubControls |= QStyle::SC_SpinBoxDown;
        }

        draw(QStyle::CC_SpinBox, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_GROUPBOX)
    {
        QStyleOptionGroupBox option;
        draw(QStyle::CC_GroupBox, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_RADIOBUTTON)
    {
        QStyleOptionButton option;
        draw(QStyle::CE_RadioButton, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_TOOLTIP)
    {
        QStyleOption option;
        draw(QStyle::PE_PanelTipLabel, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_FRAME)
    {
        drawFrame(QStyle::PE_Frame, &aImage, nState, bRtl);
        // Border-only clipping for frames is done on the Xlib side
        // (KDESalGraphics), using GetFrameWidth() below.
    }
    else if (nType == CTRL_FIXEDBORDER)
    {
        drawFrame(QStyle::PE_FrameWindow, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_WINDOW_BACKGROUND)
    {
        aImage.fill(QApplication::palette().color(QPalette::Window).rgb());
    }
    else if (nType == CTRL_FIXEDLINE)
    {
        QStyleOptionMenuItem option;
        option.menuItemType = QStyleOptionMenuItem::Separator;
        option.state |= QStyle::State_Item;

        draw(QStyle::CE_MenuItem, &option, &aImage, nState, bRtl);
    }
    else if (nType == CTRL_SLIDER && (nPart == PART_TRACK_HORZ_AREA || nPart == PART_TRACK_VERT_AREA))
    {
        QStyleOptionSlider option;

        option.rect = QRect(0, 0, nWidth, nHeight);
        option.state = nState;
        option.maximum     = rRequest.mnSliderMax;
        option.minimum     = rRequest.mnSliderMin;
        option.sliderPosition = option.sliderValue = rRequest.mnSliderCur;
        option.orientation = (nPart == PART_TRACK_HORZ_AREA) ? Qt::Horizontal : Qt::Vertical;

        draw(QStyle::CC_Slider, &option, &aImage, nState, bRtl);
    }
    else
    {
        bReturnVal = false;
    }

    if (!bReturnVal)
        return false;

    const size_t nStride = static_cast<size_t>(nWidth) * 4;
    unsigned char* pPixels =
        static_cast<unsigned char*>(malloc(nStride * static_cast<size_t>(nHeight)));
    if (!pPixels)
        return false;

    const unsigned char* pSrc = aImage.bits();
    const int nSrcStride = aImage.bytesPerLine();
    for (int y = 0; y < nHeight; ++y)
        memcpy(pPixels + y * nStride, pSrc + y * nSrcStride, nStride);

    rResult.mnWidth = nWidth;
    rResult.mnHeight = nHeight;
    rResult.mpPixels = pPixels;
    return true;
}

bool GetNativeControlRegion(const NativeControlRequest& rRequest,
                            NativeControlRegion& rResult)
{
    if (!QCoreApplication::instance())
        return false;

    const ControlType nType = static_cast<ControlType>(rRequest.mnType);
    const ControlPart nPart = static_cast<ControlPart>(rRequest.mnPart);
    const QStyle::State nState =
        vclStateValue2StateFlag(rRequest.mnState, rRequest.mnTristate);
    QStyle* pStyle = QApplication::style();

    bool bRetVal = false;

    QRect aBoundingRect(rRequest.mnX, rRequest.mnY,
                        rRequest.mnWidth, rRequest.mnHeight);
    QRect aContentRect = aBoundingRect;
    QStyleOptionComplex aStyleOption;

    switch (nType)
    {
        // Metrics of the push button
        case CTRL_PUSHBUTTON:
            if (nPart == PART_ENTIRE_CONTROL)
            {
                aStyleOption.state = nState;

                if (rRequest.mnState & CTRL_STATE_DEFAULT)
                {
                    int size = pStyle->pixelMetric(
                        QStyle::PM_ButtonDefaultIndicator, &aStyleOption);

                    aBoundingRect.adjust(-size, -size, size, size);

                    bRetVal = true;
                }
            }
            break;
        case CTRL_EDITBOX:
        {
            int nFontHeight    = QApplication::fontMetrics().height();
            int nLayoutTop     = pStyle->pixelMetric(QStyle::PM_LayoutTopMargin);
            int nLayoutBottom  = pStyle->pixelMetric(QStyle::PM_LayoutBottomMargin);
            int nLayoutLeft    = pStyle->pixelMetric(QStyle::PM_LayoutLeftMargin);
            int nLayoutRight   = pStyle->pixelMetric(QStyle::PM_LayoutRightMargin);

            int nMinHeight = (nFontHeight + nLayoutTop + nLayoutBottom);
            if (aBoundingRect.height() < nMinHeight)
            {
                int delta = nMinHeight - aBoundingRect.height();
                aBoundingRect.adjust(0, 0, 0, delta);
            }
            aContentRect = aBoundingRect;
            aContentRect.adjust(-nLayoutLeft + 1, -nLayoutTop + 1, nLayoutRight - 1, nLayoutBottom - 1);
            bRetVal = true;

            break;
        }
        case CTRL_CHECKBOX:
            if (nPart == PART_ENTIRE_CONTROL)
            {
                aStyleOption.state = nState;

                aContentRect.setWidth(pStyle->pixelMetric(
                    QStyle::PM_IndicatorWidth, &aStyleOption));
                aContentRect.setHeight(pStyle->pixelMetric(
                    QStyle::PM_IndicatorHeight, &aStyleOption));

                aContentRect.adjust(0, 0,
                    2 * pStyle->pixelMetric(
                        QStyle::PM_FocusFrameHMargin, &aStyleOption),
                    2 * pStyle->pixelMetric(
                        QStyle::PM_FocusFrameVMargin, &aStyleOption)
                    );

                aBoundingRect = aContentRect;

                bRetVal = true;

                break;
            }
        case CTRL_COMBOBOX:
        case CTRL_LISTBOX:
        {
            QStyleOptionComboBox aCbo;

            aCbo.rect = QRect(0, 0, aContentRect.width(), aContentRect.height());
            aCbo.state = nState;

            switch (nPart)
            {
                case PART_ENTIRE_CONTROL:
                {
                    int size = pStyle->pixelMetric(QStyle::PM_ComboBoxFrameWidth) - 2;

                    // find out the minimum size that should be used
                    // assume contents is a text line
                    int nHeight = QApplication::fontMetrics().height();
                    QSize aContentSize(aContentRect.width(), nHeight);
                    QSize aMinSize = pStyle->
                        sizeFromContents(QStyle::CT_ComboBox, &aCbo, aContentSize);
                    if (aMinSize.height() > aContentRect.height())
                        aContentRect.adjust(0, 0, 0, aMinSize.height() - aContentRect.height());
                    aBoundingRect = aContentRect;
                    // FIXME: why this difference between comboboxes and listboxes ?
                    // because a combobox has a sub edit and that is positioned
                    // inside the outer bordered control ?
                    if (nType == CTRL_COMBOBOX)
                        aContentRect.adjust(-size, -size, size, size);
                    bRetVal = true;
                    break;
                }
                case PART_BUTTON_DOWN:
                    //the entire control can be used as the "down" button
                    bRetVal = true;
                    break;
                case PART_SUB_EDIT:
                    aContentRect = pStyle->subControlRect(
                        QStyle::CC_ComboBox, &aCbo, QStyle::SC_ComboBoxEditField);

                    aContentRect.translate(aBoundingRect.left(), aBoundingRect.top());

                    bRetVal = true;
                    break;
                case PART_WINDOW:
                    bRetVal = true;
                    break;
            }
            break;
        }
        case CTRL_SPINBOX:
        {
            QStyleOptionSpinBox aSbo;

            aSbo.rect = QRect(0, 0, aContentRect.width(), aContentRect.height());
            aSbo.state = nState;

            switch (nPart)
            {
                case PART_BUTTON_UP:
                    aContentRect = pStyle->subControlRect(
                        QStyle::CC_SpinBox, &aSbo, QStyle::SC_SpinBoxUp);
                    aContentRect.translate(aBoundingRect.left(), aBoundingRect.top());
                    bRetVal = true;
                    aBoundingRect = QRect();
                    break;

                case PART_BUTTON_DOWN:
                    aContentRect = pStyle->subControlRect(
                        QStyle::CC_SpinBox, &aSbo, QStyle::SC_SpinBoxDown);
                    bRetVal = true;
                    aContentRect.translate(aBoundingRect.left(), aBoundingRect.top());
                    aBoundingRect = QRect();
                    break;

                case PART_SUB_EDIT:
                    aContentRect = pStyle->subControlRect(
                        QStyle::CC_SpinBox, &aSbo, QStyle::SC_SpinBoxEditField);
                    bRetVal = true;
                    aContentRect.translate(aBoundingRect.left(), aBoundingRect.top());
                    break;
                default:
                    bRetVal = true;
            }
            break;
        }
        case CTRL_MENU_POPUP:
            //just limit the widget of the menu items
            //OO isn't very flexible in all regards with the menu
            //so we do the best we can
            if (nPart == PART_MENU_ITEM_CHECK_MARK)
            {
                aContentRect.setWidth(aContentRect.height());
                bRetVal = true;
            }
            else if (nPart == PART_MENU_ITEM_RADIO_MARK)
            {
                aContentRect.setWidth(aContentRect.height());
                bRetVal = true;
            }
            break;
        case CTRL_FRAME:
        {
            if (nPart == PART_BORDER)
            {
                int nFrameWidth = getFrameWidth();
                long nStyle = rRequest.mnNumericVal;
                if (nStyle & FRAME_DRAW_NODRAW)
                {
                    aContentRect.adjust(nFrameWidth, nFrameWidth, -nFrameWidth, -nFrameWidth);
                }
                bRetVal = true;
            }
            break;
        }
        case CTRL_RADIOBUTTON:
        {
            const int h = pStyle->pixelMetric(QStyle::PM_ExclusiveIndicatorHeight);
            const int w = pStyle->pixelMetric(QStyle::PM_ExclusiveIndicatorWidth);

            aContentRect = QRect(aBoundingRect.left(), aBoundingRect.top(), w, h);
            aContentRect.adjust(0, 0,
                2 * pStyle->pixelMetric(
                    QStyle::PM_FocusFrameHMargin, &aStyleOption),
                2 * pStyle->pixelMetric(
                    QStyle::PM_FocusFrameVMargin, &aStyleOption)
                );
            aBoundingRect = aContentRect;

            bRetVal = true;
            break;
        }
        case CTRL_SLIDER:
        {
            const int w = pStyle->pixelMetric(QStyle::PM_SliderLength);
            if (nPart == PART_THUMB_HORZ)
            {
                aContentRect = QRect(aBoundingRect.left(), aBoundingRect.top(), w, aBoundingRect.height());
                aBoundingRect = aContentRect;
                bRetVal = true;
            }
            else if (nPart == PART_THUMB_VERT)
            {
                aContentRect = QRect(aBoundingRect.left(), aBoundingRect.top(), aBoundingRect.width(), w);
                aBoundingRect = aContentRect;
                bRetVal = true;
            }
            break;
        }
        default:
            break;
    }

    if (bRetVal)
    {
        rResult.mbValid = true;
        rResult.mnBoundX = aBoundingRect.x();
        rResult.mnBoundY = aBoundingRect.y();
        rResult.mnBoundW = aBoundingRect.width();
        rResult.mnBoundH = aBoundingRect.height();
        rResult.mnContentX = aContentRect.x();
        rResult.mnContentY = aContentRect.y();
        rResult.mnContentW = aContentRect.width();
        rResult.mnContentH = aContentRect.height();
    }

    return bRetVal;
}

int GetFrameWidth()
{
    return getFrameWidth();
}

void FreePixels(unsigned char* pPixels)
{
    free(pPixels);
}

} // namespace kde6render
