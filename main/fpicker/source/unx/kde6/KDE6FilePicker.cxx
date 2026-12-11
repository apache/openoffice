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

#include <com/sun/star/lang/DisposedException.hpp>
#include <com/sun/star/lang/XMultiServiceFactory.hpp>
#include <com/sun/star/ui/dialogs/ControlActions.hpp>
#include <com/sun/star/ui/dialogs/ExecutableDialogResults.hpp>
#include <com/sun/star/ui/dialogs/FilePickerEvent.hpp>
#include <com/sun/star/ui/dialogs/ListboxControlActions.hpp>
#include <com/sun/star/ui/dialogs/TemplateDescription.hpp>
#include <com/sun/star/ui/dialogs/CommonFilePickerElementIds.hpp>
#include <com/sun/star/ui/dialogs/ExtendedFilePickerElementIds.hpp>

#include <svtools/svtools.hrc>

#include <vos/mutex.hxx>

#include <vcl/svapp.hxx>
#include <vcl/sysdata.hxx>
#include <vcl/syswin.hxx>

#include "osl/file.h"

#include <rtl/ustrbuf.hxx>

#include "KDE6FileDialog.hxx"
#include "KDE6FilePicker.hxx"
#include "FPServiceInfo.hxx"

using namespace ::com::sun::star;

using namespace ::com::sun::star::ui::dialogs;
using namespace ::com::sun::star::ui::dialogs::TemplateDescription;

using namespace ::com::sun::star;
using namespace ::com::sun::star::ui::dialogs;
using namespace ::com::sun::star::ui::dialogs::TemplateDescription;
using namespace ::com::sun::star::ui::dialogs::ExtendedFilePickerElementIds;
using namespace ::com::sun::star::ui::dialogs::CommonFilePickerElementIds;
using namespace ::com::sun::star::lang;
using namespace ::com::sun::star::beans;
using namespace ::com::sun::star::uno;

namespace
{
    uno::Sequence<rtl::OUString> SAL_CALL FilePicker_getSupportedServiceNames()
    {
        uno::Sequence<rtl::OUString> aRet(3);
        aRet[0] = rtl::OUString::createFromAscii("com.sun.star.ui.dialogs.FilePicker");
        aRet[1] = rtl::OUString::createFromAscii("com.sun.star.ui.dialogs.SystemFilePicker");
        aRet[2] = rtl::OUString::createFromAscii("com.sun.star.ui.dialogs.KDE6FilePicker");
        return aRet;
    }
}

KDE6FilePicker::KDE6FilePicker(const uno::Reference<lang::XMultiServiceFactory>& xServiceMgr)
    : cppu::WeakComponentImplHelper8<
          XFilterManager,
          XFilterGroupManager,
          XFilePickerControlAccess,
          XFilePickerNotifier,
          lang::XInitialization,
          util::XCancellable,
          lang::XEventListener,
          lang::XServiceInfo>(_helperMutex),
          m_xServiceMgr(xServiceMgr),
          _resMgr(CREATEVERSIONRESMGR(fps_office)),
          m_nTemplateId(-1),
          m_bSaving(false),
          m_bMultiSelection(false),
          m_bHasCurrentFilter(false),
          m_nResultFilterIndex(-1)
{
}

KDE6FilePicker::~KDE6FilePicker()
{
    delete _resMgr;
}

void SAL_CALL KDE6FilePicker::addFilePickerListener(const uno::Reference<XFilePickerListener>& xListener)
{
    ::vos::OGuard aGuard(Application::GetSolarMutex());
    m_xListener = xListener;
}

void SAL_CALL KDE6FilePicker::removeFilePickerListener(const uno::Reference<XFilePickerListener>&)
{
    ::vos::OGuard aGuard(Application::GetSolarMutex());
    m_xListener.clear();
}

void KDE6FilePicker::NotifySelectionChanged()
{
    if (m_xListener.is())
    {
        FilePickerEvent aEvent(
            uno::Reference<XInterface>(static_cast<XFilePicker*>(this)),
            static_cast<sal_Int16>(0));
        m_xListener->fileSelectionChanged(aEvent);
    }
}

void KDE6FilePicker::NotifyDirectoryChanged()
{
    if (m_xListener.is())
    {
        FilePickerEvent aEvent(
            uno::Reference<XInterface>(static_cast<XFilePicker*>(this)),
            static_cast<sal_Int16>(0));
        m_xListener->directoryChanged(aEvent);
    }
}

void KDE6FilePicker::NotifyControlChanged(sal_Int16 nControlId)
{
    if (m_xListener.is())
    {
        FilePickerEvent aEvent(
            uno::Reference<XInterface>(static_cast<XFilePicker*>(this)),
            nControlId);
        m_xListener->controlStateChanged(aEvent);
    }
}

void KDE6FilePicker::SelectionChangedCallback(void* pContext)
{
    static_cast<KDE6FilePicker*>(pContext)->NotifySelectionChanged();
}

void KDE6FilePicker::DirectoryChangedCallback(void* pContext)
{
    static_cast<KDE6FilePicker*>(pContext)->NotifyDirectoryChanged();
}

void KDE6FilePicker::ControlChangedCallback(void* pContext, sal_Int16 nControlId,
                                            sal_Bool bChecked, sal_Int32 nSelectedIndex)
{
    KDE6FilePicker* pPicker = static_cast<KDE6FilePicker*>(pContext);
    std::map<sal_Int16, ControlState>::iterator aIt =
        pPicker->m_aControls.find(nControlId);
    if (aIt != pPicker->m_aControls.end())
    {
        if (aIt->second.m_nKind == kde6dialog::KIND_CHECKBOX)
            aIt->second.m_bChecked = (bChecked != sal_False);
        else if (aIt->second.m_nKind == kde6dialog::KIND_COMBOBOX)
            aIt->second.m_nSelectedIndex = nSelectedIndex;
    }
    pPicker->NotifyControlChanged(nControlId);
}

void SAL_CALL KDE6FilePicker::setTitle(const rtl::OUString& rTitle)
{
    m_aTitle = rTitle;
}

sal_Int16 SAL_CALL KDE6FilePicker::execute()
{
    kde6dialog::DialogRequest aRequest;
    aRequest.m_bSaving = m_bSaving;
    aRequest.m_bMultiSelection = m_bMultiSelection;
    aRequest.m_aTitle = m_aTitle;
    aRequest.m_aDirectoryUrl = m_aDisplayDirectory;
    aRequest.m_aDefaultName = m_aDefaultName;
    aRequest.m_bConfirmOverwrite = true;

    for (size_t i = 0; i < m_aFilters.size(); ++i)
    {
        kde6dialog::FilterInfo aInfo;
        aInfo.m_aTitle = m_aFilters[i].m_aTitle;
        aInfo.m_aPattern = m_aFilters[i].m_aPattern;
        aRequest.m_aFilters.push_back(aInfo);
    }
    aRequest.m_nCurrentFilter = -1;
    if (m_bHasCurrentFilter)
    {
        for (size_t i = 0; i < m_aFilters.size(); ++i)
        {
            if (m_aFilters[i].m_aTitle.equals(m_aCurrentFilter))
            {
                aRequest.m_nCurrentFilter = static_cast<sal_Int32>(i);
                break;
            }
        }
    }
    if (aRequest.m_nCurrentFilter < 0 && !m_aFilters.empty())
        aRequest.m_nCurrentFilter = 0;

    // Parent window for transient parenting (Qt side)
    Window* pParentWin = Application::GetDefDialogParent();
    if (pParentWin)
    {
        const SystemEnvData* pSysData =
            static_cast<SystemWindow*>(pParentWin)->GetSystemData();
        if (pSysData)
            aRequest.m_nParentWindowId =
                static_cast<sal_uInt64>(pSysData->aWindow);
    }

    for (std::map<sal_Int16, ControlState>::const_iterator aIt =
             m_aControls.begin(); aIt != m_aControls.end(); ++aIt)
    {
        kde6dialog::CustomControl aControl;
        aControl.m_nId = aIt->first;
        aControl.m_nKind = aIt->second.m_nKind;
        aControl.m_aLabel = aIt->second.m_aLabel;
        aControl.m_bChecked = aIt->second.m_bChecked;
        aControl.m_bEnabled = aIt->second.m_bEnabled;
        aControl.m_aItems = aIt->second.m_aItems;
        aControl.m_nSelectedIndex = aIt->second.m_nSelectedIndex;
        aRequest.m_aControls.push_back(aControl);
    }

    aRequest.m_pSelectionChanged = &KDE6FilePicker::SelectionChangedCallback;
    aRequest.m_pDirectoryChanged = &KDE6FilePicker::DirectoryChangedCallback;
    aRequest.m_pControlChanged = &KDE6FilePicker::ControlChangedCallback;
    aRequest.m_pContext = this;

    kde6dialog::DialogResult aResult;
    const bool bShown = kde6dialog::ExecuteDialog(aRequest, aResult);
    if (!bShown || !aResult.m_bAccepted)
        return ExecutableDialogResults::CANCEL;

    m_aSelectedUrls = aResult.m_aSelectedUrls;
    m_aResultDirectoryUrl = aResult.m_aCurrentDirectoryUrl;
    m_nResultFilterIndex = aResult.m_nCurrentFilter;
    if (m_nResultFilterIndex >= 0 &&
        static_cast<size_t>(m_nResultFilterIndex) < m_aFilters.size())
    {
        m_aCurrentFilter =
            m_aFilters[static_cast<size_t>(m_nResultFilterIndex)].m_aTitle;
        m_bHasCurrentFilter = true;
    }
    for (size_t i = 0; i < aResult.m_aControls.size(); ++i)
    {
        std::map<sal_Int16, ControlState>::iterator aIt =
            m_aControls.find(aResult.m_aControls[i].m_nId);
        if (aIt != m_aControls.end())
        {
            aIt->second.m_bChecked = aResult.m_aControls[i].m_bChecked;
            aIt->second.m_nSelectedIndex =
                aResult.m_aControls[i].m_nSelectedIndex;
        }
    }

    return ExecutableDialogResults::OK;
}

void SAL_CALL KDE6FilePicker::setMultiSelectionMode(sal_Bool bMode)
{
    m_bMultiSelection = (bMode != sal_False);
}

void SAL_CALL KDE6FilePicker::setDefaultName(const rtl::OUString& rName)
{
    m_aDefaultName = rName;
}

void SAL_CALL KDE6FilePicker::setDisplayDirectory(const rtl::OUString& rDirectory)
{
    m_aDisplayDirectory = rDirectory;
}

rtl::OUString SAL_CALL KDE6FilePicker::getDisplayDirectory()
{
    if (m_aResultDirectoryUrl.getLength())
        return m_aResultDirectoryUrl;
    return m_aDisplayDirectory;
}

uno::Sequence<rtl::OUString> SAL_CALL KDE6FilePicker::getFiles()
{
    uno::Sequence<rtl::OUString> aSeq;
    if (m_aSelectedUrls.empty())
        return aSeq;

    // Convert the encoded file URLs from the dialog to system paths
    std::vector<rtl::OUString> aPaths;
    for (size_t i = 0; i < m_aSelectedUrls.size(); ++i)
    {
        rtl::OUString aPath;
        osl_getSystemPathFromFileURL(m_aSelectedUrls[i].pData, &aPath.pData);
        aPaths.push_back(aPath);
    }

    // check if we need to add an extension
    rtl::OUString aExtension;
    if (m_bSaving)
    {
        std::map<sal_Int16, ControlState>::const_iterator aIt =
            m_aControls.find(
                ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
        if (aIt != m_aControls.end() && aIt->second.m_bChecked &&
            m_bHasCurrentFilter)
        {
            // pattern of the current filter, e.g. "*.odt"
            for (size_t i = 0; i < m_aFilters.size(); ++i)
            {
                if (m_aFilters[i].m_aTitle.equals(m_aCurrentFilter))
                {
                    rtl::OUString aPattern = m_aFilters[i].m_aPattern;
                    const sal_Int32 nSep = aPattern.indexOf(';');
                    if (nSep >= 0)
                        aPattern = aPattern.copy(0, nSep);
                    // strip '*' wildcards, e.g. "*.odt" -> ".odt"
                    rtl::OUStringBuffer aExtBuf;
                    for (sal_Int32 n = 0; n < aPattern.getLength(); ++n)
                    {
                        if (aPattern[n] != '*')
                            aExtBuf.append(aPattern[n]);
                    }
                    aExtension = aExtBuf.makeStringAndClear();
                    break;
                }
            }
        }
    }

    // Workaround for the double click selection bug (as in the KDE4
    // plugin): the dialog may also return the directory itself.
    const sal_Int32 nLastSlash = aPaths[0].lastIndexOf('/') ;
    const rtl::OUString aDir = nLastSlash >= 0
        ? aPaths[0].copy(0, nLastSlash) : rtl::OUString();

    std::vector<rtl::OUString> aFiles;
    const bool bSingleFile = (aPaths.size() == 1);
    if (!bSingleFile)
        aFiles.push_back(aDir);

    for (size_t i = 0; i < aPaths.size(); ++i)
    {
        // if the path is not the base directory (see above kde bug)
        if ((aDir + rtl::OUString::createFromAscii("/")) != aPaths[i])
        {
            rtl::OUString aFile;
            if (bSingleFile)
            {
                aFile = aPaths[i];
            }
            else
            {
                const sal_Int32 nSlash = aPaths[i].lastIndexOf('/');
                aFile = nSlash >= 0
                    ? aPaths[i].copy(nSlash + 1) : aPaths[i];
            }

            //prevent extension append if we already have one
            const bool bHasExtension = aExtension.getLength() &&
                aFile.getLength() >= aExtension.getLength() &&
                aFile.copy(aFile.getLength() - aExtension.getLength())
                    .equals(aExtension);
            if (!bHasExtension)
                aFile += aExtension;
            aFiles.push_back(aFile);
        }
    }

    aSeq.realloc(static_cast<sal_uInt32>(aFiles.size()));
    for (size_t i = 0; i < aFiles.size(); ++i)
    {
        rtl::OUString aURL;
        osl_getFileURLFromSystemPath(aFiles[i].pData, &aURL.pData);
        aSeq[static_cast<sal_Int32>(i)] = aURL;
    }
    return aSeq;
}

void SAL_CALL KDE6FilePicker::appendFilter(const rtl::OUString& rTitle,
                                            const rtl::OUString& rFilter)
{
    FilterEntry aEntry;
    aEntry.m_aTitle = rTitle;
    aEntry.m_aPattern = rFilter;
    m_aFilters.push_back(aEntry);
}

void SAL_CALL KDE6FilePicker::setCurrentFilter(const rtl::OUString& rTitle)
{
    m_aCurrentFilter = rTitle;
    m_bHasCurrentFilter = true;
}

rtl::OUString SAL_CALL KDE6FilePicker::getCurrentFilter()
{
    if (m_bHasCurrentFilter)
        return m_aCurrentFilter;
    if (!m_aFilters.empty())
        return m_aFilters[0].m_aTitle;
    return rtl::OUString();
}

void SAL_CALL KDE6FilePicker::appendFilterGroup(
    const rtl::OUString&, const uno::Sequence<beans::StringPair>& rFilters)
{
    const sal_uInt32 nLength = static_cast<sal_uInt32>(rFilters.getLength());
    for (sal_uInt32 i = 0; i < nLength; ++i)
    {
        FilterEntry aEntry;
        aEntry.m_aTitle = rFilters[i].First;
        aEntry.m_aPattern = rFilters[i].Second;
        m_aFilters.push_back(aEntry);
    }
}

void SAL_CALL KDE6FilePicker::setValue(sal_Int16 nControlId, sal_Int16 nControlAction,
                                       const uno::Any& rValue)
{
    std::map<sal_Int16, ControlState>::iterator aIt =
        m_aControls.find(nControlId);
    if (aIt == m_aControls.end())
        return;

    ControlState& rState = aIt->second;
    if (rState.m_nKind == kde6dialog::KIND_CHECKBOX)
    {
        sal_Bool bChecked = sal_False;
        rValue >>= bChecked;
        rState.m_bChecked = (bChecked != sal_False);
    }
    else if (rState.m_nKind == kde6dialog::KIND_COMBOBOX)
    {
        if (nControlAction == ControlActions::DELETE_ITEMS)
        {
            rState.m_aItems.clear();
            rState.m_nSelectedIndex = -1;
        }
        else if (nControlAction == ControlActions::ADD_ITEMS)
        {
            uno::Sequence<rtl::OUString> aItems;
            if (rValue >>= aItems)
            {
                for (sal_Int32 i = 0; i < aItems.getLength(); ++i)
                    rState.m_aItems.push_back(aItems[i]);
            }
        }
        else if (nControlAction == ControlActions::SET_SELECT_ITEM)
        {
            sal_Int32 nIndex = -1;
            rValue >>= nIndex;
            rState.m_nSelectedIndex = nIndex;
        }
    }
}

uno::Any SAL_CALL KDE6FilePicker::getValue(sal_Int16 nControlId, sal_Int16 nControlAction)
{
    uno::Any aRes(sal_False);

    std::map<sal_Int16, ControlState>::const_iterator aIt =
        m_aControls.find(nControlId);
    if (aIt == m_aControls.end())
        return aRes;

    const ControlState& rState = aIt->second;
    if (rState.m_nKind == kde6dialog::KIND_CHECKBOX)
    {
        aRes <<= static_cast<sal_Bool>(rState.m_bChecked);
    }
    else if (rState.m_nKind == kde6dialog::KIND_COMBOBOX)
    {
        if (nControlAction == ControlActions::GET_ITEMS)
        {
            uno::Sequence<rtl::OUString> aItems(
                static_cast<sal_uInt32>(rState.m_aItems.size()));
            for (size_t i = 0; i < rState.m_aItems.size(); ++i)
                aItems[static_cast<sal_Int32>(i)] = rState.m_aItems[i];
            aRes <<= aItems;
        }
        else if (nControlAction == ControlActions::GET_SELECTED_ITEM)
        {
            rtl::OUString aSelected;
            if (rState.m_nSelectedIndex >= 0 &&
                static_cast<size_t>(rState.m_nSelectedIndex) <
                    rState.m_aItems.size())
                aSelected =
                    rState.m_aItems[static_cast<size_t>(rState.m_nSelectedIndex)];
            aRes <<= aSelected;
        }
        else if (nControlAction == ControlActions::GET_SELECTED_ITEM_INDEX)
        {
            aRes <<= rState.m_nSelectedIndex;
        }
    }

    return aRes;
}

void SAL_CALL KDE6FilePicker::enableControl(sal_Int16 nControlId, sal_Bool bEnable)
{
    std::map<sal_Int16, ControlState>::iterator aIt =
        m_aControls.find(nControlId);
    if (aIt != m_aControls.end())
        aIt->second.m_bEnabled = (bEnable != sal_False);
}

void SAL_CALL KDE6FilePicker::setLabel(sal_Int16 nControlId,
                                       const rtl::OUString& rLabel)
{
    std::map<sal_Int16, ControlState>::iterator aIt =
        m_aControls.find(nControlId);
    if (aIt != m_aControls.end())
        aIt->second.m_aLabel = rLabel;
}

rtl::OUString SAL_CALL KDE6FilePicker::getLabel(sal_Int16 nControlId)
{
    std::map<sal_Int16, ControlState>::const_iterator aIt =
        m_aControls.find(nControlId);
    if (aIt != m_aControls.end())
        return aIt->second.m_aLabel;
    return rtl::OUString();
}

void KDE6FilePicker::addCustomControl(sal_Int16 nControlId)
{
    ControlState aState;
    sal_Int32 nResId = -1;

    switch (nControlId)
    {
        case ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_AUTO_EXTENSION;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_PASSWORD:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_PASSWORD;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_FILTEROPTIONS:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_FILTER_OPTIONS;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_READONLY:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_READONLY;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_LINK:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_INSERT_AS_LINK;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_PREVIEW:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_SHOW_PREVIEW;
            break;
        case ExtendedFilePickerElementIds::CHECKBOX_SELECTION:
            aState.m_nKind = kde6dialog::KIND_CHECKBOX;
            nResId = STR_SVT_FILEPICKER_SELECTION;
            break;
        case ExtendedFilePickerElementIds::PUSHBUTTON_PLAY:
            aState.m_nKind = kde6dialog::KIND_PUSHBUTTON;
            nResId = STR_SVT_FILEPICKER_PLAY;
            break;
        case ExtendedFilePickerElementIds::LISTBOX_VERSION:
            aState.m_nKind = kde6dialog::KIND_COMBOBOX;
            nResId = STR_SVT_FILEPICKER_VERSION;
            break;
        case ExtendedFilePickerElementIds::LISTBOX_TEMPLATE:
            aState.m_nKind = kde6dialog::KIND_COMBOBOX;
            nResId = STR_SVT_FILEPICKER_TEMPLATES;
            break;
        case ExtendedFilePickerElementIds::LISTBOX_IMAGE_TEMPLATE:
            aState.m_nKind = kde6dialog::KIND_COMBOBOX;
            nResId = STR_SVT_FILEPICKER_IMAGE_TEMPLATE;
            break;
        case ExtendedFilePickerElementIds::LISTBOX_VERSION_LABEL:
        case ExtendedFilePickerElementIds::LISTBOX_TEMPLATE_LABEL:
        case ExtendedFilePickerElementIds::LISTBOX_IMAGE_TEMPLATE_LABEL:
        case ExtendedFilePickerElementIds::LISTBOX_FILTER_SELECTOR:
            aState.m_nKind = kde6dialog::KIND_LABEL;
            break;
        default:
            return;
    }

    if (_resMgr && nResId != -1)
    {
        rtl::OUString aLabel = String(ResId(nResId, *_resMgr));
        aState.m_aLabel = aLabel.replace('~', '&');
    }

    m_aControls[nControlId] = aState;
}

void SAL_CALL KDE6FilePicker::initialize(const uno::Sequence<uno::Any>& rArguments)
{
    m_aFilters.clear();
    m_aCurrentFilter = rtl::OUString();
    m_bHasCurrentFilter = false;
    m_aControls.clear();
    m_aSelectedUrls.clear();
    m_nResultFilterIndex = -1;
    m_aResultDirectoryUrl = rtl::OUString();

    if (rArguments.getLength() == 0)
    {
        throw lang::IllegalArgumentException(
                rtl::OUString::createFromAscii("no arguments"),
                static_cast<XFilePicker*>(this), 1);
    }

    uno::Any aArg = rArguments[0];
    if ((aArg.getValueType() != ::getCppuType((sal_Int16*)0)) &&
        (aArg.getValueType() != ::getCppuType((sal_Int8*)0)))
    {
        throw lang::IllegalArgumentException(
                rtl::OUString::createFromAscii("invalid argument type"),
                static_cast<XFilePicker*>(this), 1);
    }

    sal_Int16 nTemplateId = -1;
    aArg >>= nTemplateId;
    m_nTemplateId = nTemplateId;

    //default is opening
    m_bSaving = false;

    switch (nTemplateId)
    {
        case FILEOPEN_SIMPLE:
            break;

        case FILESAVE_SIMPLE:
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            break;

        case FILESAVE_AUTOEXTENSION:
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            break;

        case FILESAVE_AUTOEXTENSION_PASSWORD:
        {
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_PASSWORD);
            break;
        }
        case FILESAVE_AUTOEXTENSION_PASSWORD_FILTEROPTIONS:
        {
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_PASSWORD);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_FILTEROPTIONS);
            break;
        }
        case FILESAVE_AUTOEXTENSION_SELECTION:
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_SELECTION);
            break;

        case FILESAVE_AUTOEXTENSION_TEMPLATE:
            m_bSaving = true;
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_AUTOEXTENSION);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_TEMPLATE_LABEL);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_TEMPLATE);
            break;

        case FILEOPEN_LINK_PREVIEW_IMAGE_TEMPLATE:
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_LINK);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_PREVIEW);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_IMAGE_TEMPLATE_LABEL);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_IMAGE_TEMPLATE);
            break;

        case FILEOPEN_PLAY:
            addCustomControl(ExtendedFilePickerElementIds::PUSHBUTTON_PLAY);
            break;

        case FILEOPEN_READONLY_VERSION:
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_READONLY);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_VERSION_LABEL);
            addCustomControl(ExtendedFilePickerElementIds::LISTBOX_VERSION);
            break;

        case FILEOPEN_LINK_PREVIEW:
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_LINK);
            addCustomControl(ExtendedFilePickerElementIds::CHECKBOX_PREVIEW);
            break;

        default:
            throw lang::IllegalArgumentException(
                    rtl::OUString::createFromAscii("Unknown template"),
                    static_cast<XFilePicker*>(this),
                    1);
    }
}

void SAL_CALL KDE6FilePicker::cancel()
{
    kde6dialog::CancelDialog();
}

void SAL_CALL KDE6FilePicker::disposing(const lang::EventObject& rEvent)
{
    uno::Reference<XFilePickerListener> xFilePickerListener(rEvent.Source, uno::UNO_QUERY);

    if (xFilePickerListener.is())
    {
        removeFilePickerListener(xFilePickerListener);
    }
}

rtl::OUString SAL_CALL KDE6FilePicker::getImplementationName()
{
    return rtl::OUString::createFromAscii(FILE_PICKER_IMPL_NAME);
}

sal_Bool SAL_CALL KDE6FilePicker::supportsService(const rtl::OUString& rServiceName)
{
    uno::Sequence<rtl::OUString> aSupportedServicesNames =
        FilePicker_getSupportedServiceNames();

    for (sal_Int32 n = aSupportedServicesNames.getLength(); n--;)
    {
        if (aSupportedServicesNames[n].compareTo(rServiceName) == 0)
            return sal_True;
    }

    return sal_False;
}

uno::Sequence<rtl::OUString> SAL_CALL KDE6FilePicker::getSupportedServiceNames()
{
    return FilePicker_getSupportedServiceNames();
}
