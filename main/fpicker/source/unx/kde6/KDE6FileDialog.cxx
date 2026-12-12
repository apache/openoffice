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

// Qt/KF side of the KDE6 file picker: a QDialog hosting a
// KFileWidget (public KF6 API) plus custom controls. This TU must
// not include X11 headers or precompiled headers (architecture
// decision 5 in README_KDE6.md).

#define QT_NO_KEYWORDS 1
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>

#include <KDirOperator>
#include <KFileFilter>
#include <KFileWidget>

#include "KDE6FileDialog.hxx"

#include <rtl/string.hxx>
#include <rtl/ustring.hxx>

#include <map>

namespace
{
    QDialog* pCurrentDialog = NULL;

    QString toQString(const rtl::OUString& rString)
    {
        return QString::fromUtf16(
            reinterpret_cast<const ushort*>(rString.getStr()),
            static_cast<int>(rString.getLength()));
    }

    rtl::OUString toOUString(const QString& rString)
    {
        return rtl::OUString(
            reinterpret_cast<const sal_Unicode*>(rString.utf16()),
            rString.length());
    }

    rtl::OUString urlToOUString(const QUrl& rUrl)
    {
        const QByteArray aEncoded = rUrl.toEncoded();
        return rtl::OUString(aEncoded.constData(), aEncoded.size(),
                             RTL_TEXTENCODING_UTF8);
    }

    QStringList toQStringList(
        const std::vector<rtl::OUString>& rList)
    {
        QStringList aResult;
        aResult.reserve(static_cast<int>(rList.size()));
        for (size_t i = 0; i < rList.size(); ++i)
            aResult.append(toQString(rList[i]));
        return aResult;
    }
}

namespace kde6dialog
{

bool ExecuteDialog(const DialogRequest& rRequest, DialogResult& rResult)
{
    if (!QCoreApplication::instance())
        return false;

    QDialog aDialog;
    aDialog.setWindowTitle(toQString(rRequest.m_aTitle));

    KFileWidget* pFileWidget = new KFileWidget(
        QUrl(toQString(rRequest.m_aDirectoryUrl)), &aDialog);
    pFileWidget->setMode(rRequest.m_bMultiSelection
        ? (KFile::Files | KFile::LocalOnly)
        : (KFile::File | KFile::LocalOnly));
    pFileWidget->setOperationMode(rRequest.m_bSaving
        ? KFileWidget::Saving : KFileWidget::Opening);
    pFileWidget->setConfirmOverwrite(rRequest.m_bConfirmOverwrite);

    if (!rRequest.m_aDefaultName.getLength())
    {
        // (nothing to preselect)
    }
    else
    {
        const QUrl aDefaultUrl = pFileWidget->baseUrl().resolved(
            QUrl(toQString(rRequest.m_aDefaultName)));
        pFileWidget->setSelectedUrl(aDefaultUrl);
    }

    if (!rRequest.m_aFilters.empty())
    {
        QList<KFileFilter> aFilters;
        for (size_t i = 0; i < rRequest.m_aFilters.size(); ++i)
        {
            const QStringList aPatterns =
                toQString(rRequest.m_aFilters[i].m_aPattern).split(
                    QLatin1Char(';'), Qt::SkipEmptyParts);
            QStringList aTrimmed;
            for (int j = 0; j < aPatterns.size(); ++j)
            {
                const QString aPattern = aPatterns[j].trimmed();
                if (!aPattern.isEmpty())
                    aTrimmed.append(aPattern);
            }
            aFilters.append(KFileFilter(
                toQString(rRequest.m_aFilters[i].m_aTitle),
                aTrimmed, QStringList()));
        }
        KFileFilter aActive;
        if (rRequest.m_nCurrentFilter >= 0 &&
            rRequest.m_nCurrentFilter < aFilters.size())
            aActive = aFilters.at(rRequest.m_nCurrentFilter);
        pFileWidget->setFilters(aFilters, aActive);
    }

    // Custom controls (checkboxes, listboxes, buttons, labels),
    // addressed by their ExtendedFilePickerElementIds.
    std::map<sal_Int16, QWidget*> aWidgets;
    QWidget* pExtra = new QWidget(&aDialog);
    QGridLayout* pExtraLayout = new QGridLayout(pExtra);
    int nRow = 0;
    for (size_t i = 0; i < rRequest.m_aControls.size(); ++i)
    {
        const CustomControl& rControl = rRequest.m_aControls[i];
        QWidget* pWidget = NULL;

        if (rControl.m_nKind == KIND_CHECKBOX)
        {
            QCheckBox* pBox = new QCheckBox(toQString(rControl.m_aLabel), pExtra);
            pBox->setChecked(rControl.m_bChecked);
            pBox->setEnabled(rControl.m_bEnabled);
            const sal_Int16 nId = rControl.m_nId;
            QObject::connect(pBox, &QCheckBox::toggled,
                [pThis = &rRequest, nId](bool bChecked) {
                    if (pThis->m_pControlChanged)
                        pThis->m_pControlChanged(pThis->m_pContext, nId,
                                                 bChecked ? sal_True : sal_False, -1);
                });
            pWidget = pBox;
            pExtraLayout->addWidget(pWidget, nRow, 0, 1, 2);
        }
        else if (rControl.m_nKind == KIND_COMBOBOX)
        {
            if (!rControl.m_aLabel.getLength())
            {
                // label-only row handled by KIND_LABEL entries; a
                // combobox without label still gets its combo box
            }
            else
            {
                QLabel* pLabel = new QLabel(toQString(rControl.m_aLabel), pExtra);
                pExtraLayout->addWidget(pLabel, nRow, 0);
            }
            QComboBox* pCombo = new QComboBox(pExtra);
            pCombo->addItems(toQStringList(rControl.m_aItems));
            if (rControl.m_nSelectedIndex >= 0)
                pCombo->setCurrentIndex(rControl.m_nSelectedIndex);
            pCombo->setEnabled(rControl.m_bEnabled);
            const sal_Int16 nId = rControl.m_nId;
            QObject::connect(pCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                [pThis = &rRequest, nId](int nIndex) {
                    if (pThis->m_pControlChanged)
                        pThis->m_pControlChanged(pThis->m_pContext, nId,
                                                 sal_False, nIndex);
                });
            pWidget = pCombo;
            pExtraLayout->addWidget(pWidget, nRow, 1);
        }
        else if (rControl.m_nKind == KIND_PUSHBUTTON)
        {
            QPushButton* pButton = new QPushButton(toQString(rControl.m_aLabel), pExtra);
            pButton->setEnabled(rControl.m_bEnabled);
            const sal_Int16 nId = rControl.m_nId;
            QObject::connect(pButton, &QPushButton::clicked,
                [pThis = &rRequest, nId]() {
                    if (pThis->m_pControlChanged)
                        pThis->m_pControlChanged(pThis->m_pContext, nId,
                                                 sal_False, -1);
                });
            pWidget = pButton;
            pExtraLayout->addWidget(pWidget, nRow, 0, 1, 2);
        }
        else if (rControl.m_nKind == KIND_LABEL)
        {
            QLabel* pLabel = new QLabel(toQString(rControl.m_aLabel), pExtra);
            pWidget = pLabel;
            pExtraLayout->addWidget(pWidget, nRow, 0, 1, 2);
        }

        if (pWidget)
        {
            aWidgets[rControl.m_nId] = pWidget;
            ++nRow;
        }
    }
    pFileWidget->setCustomWidget(pExtra);

    QVBoxLayout* pMainLayout = new QVBoxLayout(&aDialog);
    pMainLayout->addWidget(pFileWidget);

    QDialogButtonBox* pButtons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &aDialog);
    pMainLayout->addWidget(pButtons);
    // Acceptance must go through KFileWidget::slotOk(), which
    // validates the selection (and asks for overwrite confirmation
    // in Saving mode) and only then emits accepted() - possibly
    // asynchronously. Connecting the button box directly to
    // QDialog::accept would bypass that validation. Double-clicking
    // a file likewise goes through slotOk(); directory
    // double-clicks navigate inside the widget and never reach here.
    // Cancelling needs no validation, so it rejects directly.
    QObject::connect(pButtons, &QDialogButtonBox::accepted,
                     pFileWidget, &KFileWidget::slotOk);
    QObject::connect(pFileWidget, &KFileWidget::accepted,
                     &aDialog, &QDialog::accept);
    QObject::connect(pButtons, &QDialogButtonBox::rejected,
                     &aDialog, &QDialog::reject);
    QObject::connect(pFileWidget, &KFileWidget::fileSelected,
                     pFileWidget, &KFileWidget::slotOk);

    // Listener notifications (selection / directory / control state).
    // KFileWidget has no directoryChanged signal; derive it from
    // baseUrl() changes observed on selection/highlight events.
    QByteArray aLastDir = pFileWidget->baseUrl().toEncoded();
    QObject::connect(pFileWidget, &KFileWidget::selectionChanged,
        [pThis = &rRequest, pFileWidget, aLastDir]() mutable {
            const QByteArray aDir = pFileWidget->baseUrl().toEncoded();
            if (aDir != aLastDir)
            {
                aLastDir = aDir;
                if (pThis->m_pDirectoryChanged)
                    pThis->m_pDirectoryChanged(pThis->m_pContext);
            }
            if (pThis->m_pSelectionChanged)
                pThis->m_pSelectionChanged(pThis->m_pContext);
        });
    QObject::connect(pFileWidget, &KFileWidget::fileHighlighted,
        [pThis = &rRequest, pFileWidget, aLastDir]() mutable {
            const QByteArray aDir = pFileWidget->baseUrl().toEncoded();
            if (aDir != aLastDir)
            {
                aLastDir = aDir;
                if (pThis->m_pDirectoryChanged)
                    pThis->m_pDirectoryChanged(pThis->m_pContext);
            }
            if (pThis->m_pSelectionChanged)
                pThis->m_pSelectionChanged(pThis->m_pContext);
        });

    QWindow* pTransientParent = NULL;
    if (rRequest.m_nParentWindowId)
    {
        // QWidget::create() is protected; show() creates the native
        // handle synchronously enough for transient parenting
        // before exec() enters the modal loop.
        aDialog.show();
        QWindow* pHandle = aDialog.windowHandle();
        if (pHandle)
        {
            pTransientParent = QWindow::fromWinId(
                static_cast<WId>(rRequest.m_nParentWindowId));
            pHandle->setTransientParent(pTransientParent);
        }
    }

    pCurrentDialog = &aDialog;
    const int nExecResult = aDialog.exec();
    pCurrentDialog = NULL;

    delete pTransientParent;

    rResult.m_bAccepted = (nExecResult == QDialog::Accepted);

    const QList<QUrl> aUrls = pFileWidget->selectedUrls();
    rResult.m_aSelectedUrls.reserve(aUrls.size());
    for (int i = 0; i < aUrls.size(); ++i)
        rResult.m_aSelectedUrls.push_back(urlToOUString(aUrls.at(i)));

    rResult.m_aCurrentDirectoryUrl = urlToOUString(pFileWidget->baseUrl());

    rResult.m_nCurrentFilter = -1;
    if (!rRequest.m_aFilters.empty())
    {
        const QString aCurrentName = pFileWidget->currentFilter().label();
        for (size_t i = 0; i < rRequest.m_aFilters.size(); ++i)
        {
            if (toQString(rRequest.m_aFilters[i].m_aTitle) == aCurrentName)
            {
                rResult.m_nCurrentFilter = static_cast<sal_Int32>(i);
                break;
            }
        }
    }

    rResult.m_aControls = rRequest.m_aControls;
    for (size_t i = 0; i < rResult.m_aControls.size(); ++i)
    {
        CustomControl& rControl = rResult.m_aControls[i];
        QWidget* pWidget = aWidgets.count(rControl.m_nId)
            ? aWidgets[rControl.m_nId] : NULL;
        if (!pWidget)
            continue;
        if (rControl.m_nKind == KIND_CHECKBOX)
        {
            QCheckBox* pBox = qobject_cast<QCheckBox*>(pWidget);
            if (pBox)
                rControl.m_bChecked = pBox->isChecked();
        }
        else if (rControl.m_nKind == KIND_COMBOBOX)
        {
            QComboBox* pCombo = qobject_cast<QComboBox*>(pWidget);
            if (pCombo)
                rControl.m_nSelectedIndex = pCombo->currentIndex();
        }
    }

    return true;
}

void CancelDialog()
{
    if (pCurrentDialog)
        QMetaObject::invokeMethod(pCurrentDialog, "reject",
                                  Qt::QueuedConnection);
}

} // namespace kde6dialog
