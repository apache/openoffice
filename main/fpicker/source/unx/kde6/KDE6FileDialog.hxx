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

#include <vector>

// Plain-data interface between the UNO file picker (Xlib/UNO side)
// and the Qt file dialog (KDE6FileDialog.cxx, the only TU in this
// plugin including Qt/KF headers). This header must not include
// Qt, KF or X11 headers (architecture decision 5 in
// README_KDE6.md).

namespace kde6dialog
{
    enum ControlKind
    {
        KIND_CHECKBOX   = 1,
        KIND_COMBOBOX   = 2,
        KIND_PUSHBUTTON = 3,
        KIND_LABEL      = 4
    };

    struct FilterInfo
    {
        rtl::OUString m_aTitle;   // e.g. "ODF Text Document (.odt)"
        rtl::OUString m_aPattern; // AOO filter expression, ';'-separated
    };

    struct CustomControl
    {
        sal_Int16              m_nId;    // ExtendedFilePickerElementIds
        sal_Int32              m_nKind;  // ControlKind
        rtl::OUString          m_aLabel;
        bool                   m_bChecked;
        bool                   m_bEnabled;
        std::vector<rtl::OUString> m_aItems;       // combobox only
        sal_Int32              m_nSelectedIndex;   // combobox only

        CustomControl()
            : m_nId(0), m_nKind(0), m_bChecked(false), m_bEnabled(true)
            , m_nSelectedIndex(-1)
        {
        }
    };

    struct DialogRequest
    {
        bool                    m_bSaving;
        bool                    m_bMultiSelection;
        rtl::OUString           m_aTitle;
        rtl::OUString           m_aDirectoryUrl; // file URL or empty
        rtl::OUString           m_aDefaultName;  // plain file name or empty
        std::vector<FilterInfo> m_aFilters;      // indexed, order-preserving
        sal_Int32               m_nCurrentFilter; // index or -1
        sal_uInt64              m_nParentWindowId; // X11 window id or 0
        bool                    m_bConfirmOverwrite;
        std::vector<CustomControl> m_aControls;

        void (*m_pSelectionChanged)(void*);
        void (*m_pDirectoryChanged)(void*);
        // (context, control id, new checked state for checkboxes,
        //  new selected index for comboboxes, -1 otherwise)
        void (*m_pControlChanged)(void*, sal_Int16, sal_Bool, sal_Int32);
        void*                   m_pContext;

        DialogRequest()
            : m_bSaving(false), m_bMultiSelection(false)
            , m_nCurrentFilter(-1), m_nParentWindowId(0)
            , m_bConfirmOverwrite(true)
            , m_pSelectionChanged(NULL), m_pDirectoryChanged(NULL)
            , m_pControlChanged(NULL), m_pContext(NULL)
        {
        }
    };

    struct DialogResult
    {
        bool                          m_bAccepted;
        std::vector<rtl::OUString>    m_aSelectedUrls; // encoded file URLs
        rtl::OUString                 m_aCurrentDirectoryUrl;
        sal_Int32                     m_nCurrentFilter; // index or -1
        std::vector<CustomControl>    m_aControls;      // final snapshot

        DialogResult() : m_bAccepted(false), m_nCurrentFilter(-1) {}
    };

    // Show the modal file dialog. Must be called on the QApplication
    // thread with the SolarMutex held (the modal pump installed by
    // KDEXLib keeps the VCL document window repainting meanwhile).
    bool ExecuteDialog(const DialogRequest& rRequest, DialogResult& rResult);

    // Reject the currently running dialog (thread-safe, queued).
    void CancelDialog();
}
