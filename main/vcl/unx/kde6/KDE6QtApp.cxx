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

// This is the only translation unit of the KDE6 plugin that includes
// Qt/KF6 headers. It must not include X11 headers (and the Xlib
// translation units must not include Qt/KF6 headers), see
// architecture decision 5 in README_KDE6.md. For the same reason this
// file deliberately does not include precompiled_vcl.hxx.

#define QT_NO_KEYWORDS 1
#include <QApplication>
#include <QEventLoop>
#include <QSocketNotifier>
#include <QTimer>

#include <KAboutData>
#include <KStartupInfo>

#include "KDE6QtApp.hxx"

#include <rtl/bootstrap.hxx>
#include <rtl/ustring.hxx>

#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
    struct Impl
    {
        QApplication*    m_pApp;
        QSocketNotifier* m_pNotifier;
        QTimer*          m_pTimer;
        void           (*m_pCallback)(void*);
        void*            m_pContext;

        Impl()
            : m_pApp(NULL)
            , m_pNotifier(NULL)
            , m_pTimer(NULL)
            , m_pCallback(NULL)
            , m_pContext(NULL)
        {
        }
    };

    Impl* pImpl = NULL;

    // Restores an environment variable to its previous value (or
    // removes it if it was unset) when going out of scope.
    struct EnvRestore
    {
        const char*  m_pName;
        std::string  m_aValue;
        bool         m_bHadValue;

        explicit EnvRestore(const char* pName)
            : m_pName(pName), m_bHadValue(false)
        {
            const char* pValue = getenv(pName);
            if (pValue)
            {
                m_bHadValue = true;
                m_aValue = pValue;
            }
        }

        ~EnvRestore()
        {
            if (m_bHadValue)
                setenv(m_pName, m_aValue.c_str(), 1);
            else
                unsetenv(m_pName);
        }
    };
}

namespace kde6qt
{

bool CreateApplication(int argc, char** argv)
{
    if (pImpl && pImpl->m_pApp)
        return false;

    // Architecture decisions 2+3: force the xcb platform (WSLg
    // provides XWayland) and disable Qt high-DPI scaling so Qt and
    // VCL metrics agree. Both are restored right after constructing
    // the QApplication so child processes do not inherit them.
    EnvRestore aPlatformRestore("QT_QPA_PLATFORM");
    EnvRestore aHiDpiRestore("QT_ENABLE_HIGHDPI_SCALING");
    setenv("QT_QPA_PLATFORM", "xcb", 1);
    setenv("QT_ENABLE_HIGHDPI_SCALING", "0", 1);

    // Version from the build (bootstraprc ProductKey, e.g.
    // "OpenOffice 5.1.0"), not a literal.
    rtl::OUString aVersion;
    rtl::Bootstrap::get(
        rtl::OUString(RTL_CONSTASCII_USTRINGPARAM("ProductKey")), aVersion);
    const sal_Int32 nSpace = aVersion.lastIndexOf(sal_Unicode(' '));
    if (nSpace >= 0)
        aVersion = aVersion.copy(nSpace + 1);
    rtl::OString aVersion8 =
        rtl::OUStringToOString(aVersion, RTL_TEXTENCODING_UTF8);
    QByteArray aVersionBytes = aVersion8.getLength()
        ? QByteArray(aVersion8.getStr(), aVersion8.getLength())
        : QByteArray("unknown");

    KAboutData aAbout;
    aAbout.setComponentName(QStringLiteral("OpenOffice"));
    aAbout.setDisplayName(QStringLiteral("Apache OpenOffice"));
    aAbout.setVersion(aVersionBytes);
    aAbout.setShortDescription(
        QStringLiteral("Apache OpenOffice with KDE6 native widget support."));
    aAbout.setOrganizationDomain(QByteArray("openoffice.apache.org"));
    KAboutData::setApplicationData(aAbout);

    pImpl = new Impl();
    pImpl->m_pApp = new QApplication(argc, argv);
    pImpl->m_pApp->setQuitOnLastWindowClosed(false);
    // KF6 has no KApplication anymore and Qt6 exposes no public
    // session-management toggle; Qt session management stays at its
    // default (only active when an X11 session manager is present).

    return true;
}

void DestroyApplication()
{
    if (pImpl)
    {
        delete pImpl->m_pApp; // also deletes notifier and timer children
        delete pImpl;
        pImpl = NULL;
    }
}

void ProcessEvents()
{
    if (pImpl && pImpl->m_pApp)
        QCoreApplication::processEvents(QEventLoop::AllEvents);
}

void InstallModalPump(int nFd, void (*callback)(void*), void* context)
{
    if (!pImpl || !pImpl->m_pApp || !callback || nFd < 0)
        return;

    pImpl->m_pCallback = callback;
    pImpl->m_pContext = context;

    // Level-triggered: fires repeatedly until the callback drains
    // the VCL display queue (SalXLib::Yield), which stops further
    // notifications until new X traffic arrives.
    pImpl->m_pNotifier = new QSocketNotifier(nFd, QSocketNotifier::Read, pImpl->m_pApp);
    QObject::connect(pImpl->m_pNotifier, &QSocketNotifier::activated,
        [pImpl](int) { pImpl->m_pCallback(pImpl->m_pContext); });

    // Periodic wakeup so VCL timers also fire while a Qt modal loop
    // is running (no X traffic needed for timers to expire). 10 ms
    // matches VCL timer granularity well enough; a 1 ms interval
    // was measured to be unnecessary churn during modal dialogs.
    // Note the timer only fires while a Qt event loop is actually
    // running (modal exec or the brief ProcessEvents drain in
    // Yield); it cannot wake the VCL select, so it costs nothing
    // in the normal idle loop (measured: 0 voluntary context
    // switches over 10 s idle).
    pImpl->m_pTimer = new QTimer(pImpl->m_pApp);
    pImpl->m_pTimer->setInterval(10);
    QObject::connect(pImpl->m_pTimer, &QTimer::timeout,
        [pImpl]() { pImpl->m_pCallback(pImpl->m_pContext); });
    pImpl->m_pTimer->start();
}

void AppStarted()
{
    KStartupInfo::appStarted();
}

} // namespace kde6qt
