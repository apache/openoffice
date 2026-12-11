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

#include <cppuhelper/compbase8.hxx>

#include <com/sun/star/lang/XInitialization.hpp>
#include <com/sun/star/lang/XServiceInfo.hpp>
#include <com/sun/star/ui/dialogs/XFilePickerNotifier.hpp>
#include <com/sun/star/ui/dialogs/XFilterManager.hpp>
#include <com/sun/star/ui/dialogs/XFilterGroupManager.hpp>
#include <com/sun/star/ui/dialogs/XFilePickerControlAccess.hpp>
#include <com/sun/star/util/XCancellable.hpp>

#include <osl/mutex.hxx>
#include <rtl/ustring.hxx>

#include <map>
#include <vector>

class ResMgr;

// UNO side of the KDE6 file picker. Dialog state is kept as plain
// data here and handed to the Qt dialog (KDE6FileDialog.cxx) per
// execute() call through a plain-data request - no Qt objects are
// held across calls (unlike the KDE4 picker, which owned a live
// KFileDialog from construction time).
class KDE6FilePicker :
    public cppu::WeakComponentImplHelper8<
        ::com::sun::star::ui::dialogs::XFilterManager,
        ::com::sun::star::ui::dialogs::XFilterGroupManager,
        ::com::sun::star::ui::dialogs::XFilePickerControlAccess,
        ::com::sun::star::ui::dialogs::XFilePickerNotifier,
        ::com::sun::star::lang::XInitialization,
        ::com::sun::star::util::XCancellable,
        ::com::sun::star::lang::XEventListener,
        ::com::sun::star::lang::XServiceInfo >
{
protected:
    ::com::sun::star::uno::Reference< ::com::sun::star::lang::XMultiServiceFactory > m_xServiceMgr;

    ::com::sun::star::uno::Reference< ::com::sun::star::ui::dialogs::XFilePickerListener > m_xListener;

    ResMgr* _resMgr;

    osl::Mutex _helperMutex;

    sal_Int16 m_nTemplateId;
    bool m_bSaving;
    bool m_bMultiSelection;

    rtl::OUString m_aTitle;
    rtl::OUString m_aDefaultName;
    rtl::OUString m_aDisplayDirectory; // file URL

    struct FilterEntry
    {
        rtl::OUString m_aTitle;
        rtl::OUString m_aPattern;
    };
    // Ordered filter list (index-addressed; the KDE4 plugin keyed
    // filters by pattern in a hash, losing duplicates with the same
    // extension).
    std::vector<FilterEntry> m_aFilters;
    rtl::OUString m_aCurrentFilter;
    bool m_bHasCurrentFilter;

    struct ControlState
    {
        sal_Int32 m_nKind; // kde6dialog::ControlKind
        rtl::OUString m_aLabel;
        bool m_bChecked;
        bool m_bEnabled;
        std::vector<rtl::OUString> m_aItems;
        sal_Int32 m_nSelectedIndex;

        ControlState()
            : m_nKind(0), m_bChecked(false), m_bEnabled(true)
            , m_nSelectedIndex(-1)
        {
        }
    };
    std::map<sal_Int16, ControlState> m_aControls;

    // Result of the last execute(): encoded file URLs as returned
    // by the dialog, plus the selected filter index.
    std::vector<rtl::OUString> m_aSelectedUrls;
    sal_Int32 m_nResultFilterIndex;
    rtl::OUString m_aResultDirectoryUrl;

    // Listener notifications (invoked from dialog callbacks)
    void NotifySelectionChanged();
    void NotifyDirectoryChanged();
    void NotifyControlChanged(sal_Int16 nControlId);

    static void SelectionChangedCallback(void* pContext);
    static void DirectoryChangedCallback(void* pContext);
    static void ControlChangedCallback(void* pContext, sal_Int16 nControlId,
                                       sal_Bool bChecked, sal_Int32 nSelectedIndex);

public:
    KDE6FilePicker( const ::com::sun::star::uno::Reference< ::com::sun::star::lang::XMultiServiceFactory >& xServiceMgr );
    virtual ~KDE6FilePicker();

    // XFilePickerNotifier
    virtual void SAL_CALL addFilePickerListener( const ::com::sun::star::uno::Reference< ::com::sun::star::ui::dialogs::XFilePickerListener >& xListener );
    virtual void SAL_CALL removeFilePickerListener( const ::com::sun::star::uno::Reference< ::com::sun::star::ui::dialogs::XFilePickerListener >& xListener );

    // XExecutableDialog functions
    virtual void SAL_CALL setTitle( const ::rtl::OUString &rTitle );
    virtual sal_Int16 SAL_CALL execute();

    // XFilePicker functions
    virtual void SAL_CALL setMultiSelectionMode( sal_Bool bMode );
    virtual void SAL_CALL setDefaultName( const ::rtl::OUString &rName );
    virtual void SAL_CALL setDisplayDirectory( const ::rtl::OUString &rDirectory );
    virtual ::rtl::OUString SAL_CALL getDisplayDirectory();
    virtual ::com::sun::star::uno::Sequence< ::rtl::OUString > SAL_CALL getFiles();

    // XFilterManager functions
    virtual void SAL_CALL appendFilter( const ::rtl::OUString &rTitle, const ::rtl::OUString &rFilter );
    virtual void SAL_CALL setCurrentFilter( const ::rtl::OUString &rTitle );
    virtual ::rtl::OUString SAL_CALL getCurrentFilter();

    // XFilterGroupManager functions
    virtual void SAL_CALL appendFilterGroup( const ::rtl::OUString &rGroupTitle, const ::com::sun::star::uno::Sequence< ::com::sun::star::beans::StringPair > &rFilters );

    // XFilePickerControlAccess functions
    virtual void SAL_CALL setValue( sal_Int16 nControlId, sal_Int16 nControlAction, const ::com::sun::star::uno::Any &rValue );
    virtual ::com::sun::star::uno::Any SAL_CALL getValue( sal_Int16 nControlId, sal_Int16 nControlAction );
    virtual void SAL_CALL enableControl( sal_Int16 nControlId, sal_Bool bEnable );
    virtual void SAL_CALL setLabel( sal_Int16 nControlId, const ::rtl::OUString &rLabel );
    virtual ::rtl::OUString SAL_CALL getLabel( sal_Int16 nControlId );

    // XInitialization
    virtual void SAL_CALL initialize( const ::com::sun::star::uno::Sequence< ::com::sun::star::uno::Any > &rArguments );

    // XCancellable
    virtual void SAL_CALL cancel( );

    // XEventListener
    virtual void SAL_CALL disposing( const ::com::sun::star::lang::EventObject &rEvent );

    // XServiceInfo
    virtual ::rtl::OUString SAL_CALL getImplementationName();
    virtual sal_Bool SAL_CALL supportsService( const ::rtl::OUString &rServiceName );
    virtual ::com::sun::star::uno::Sequence< ::rtl::OUString > SAL_CALL getSupportedServiceNames();

private:
    // prevent copy and assignment
    KDE6FilePicker( const KDE6FilePicker& );
    KDE6FilePicker& operator=( const KDE6FilePicker& );

    // create the plain-data state entry for a custom control
    void addCustomControl(sal_Int16 controlId);
};
