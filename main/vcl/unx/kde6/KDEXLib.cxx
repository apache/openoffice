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

#include <vos/process.hxx>

#include "KDE6QtApp.hxx"
#include "KDEXLib.hxx"

#include <unx/saldata.hxx>

#include <osl/thread.h>
#include <rtl/string.hxx>
#include <rtl/ustring.hxx>
#include <vcl/svapp.hxx>
#include <vos/mutex.hxx>

#if OSL_DEBUG_LEVEL > 1
#include <stdio.h>
#endif

// Event-loop / locking model (architecture decision 5, audit
// Phase 2):
//
// * All Qt GUI calls happen on the thread that created the
//   QApplication, which is the VCL main thread. No Qt object is
//   touched from any other thread (KDE6QtApp/KDE6WidgetRender/
//   KDE6FileDialog are only ever entered from here or from the
//   picker execute() on the same thread).
// * The SolarMutex is held by the caller while Yield() runs
//   (standard VCL Yield protocol). Our Yield() first drains Qt
//   events via ProcessEvents() - callbacks fired there may call
//   back into VCL and expect the mutex held, which it is - then
//   delegates to the base SalXLib::Yield(), which releases the
//   yield mutex around its select. Blocking therefore happens in
//   exactly one place (the base select) with no busy-waiting.
// * While a Qt modal dialog runs its own nested loop, the
//   QSocketNotifier/QTimer pump installed by InstallModalPump
//   re-enters only the base Yield (OnXActivity, under a recursive
//   OGuard) to drain X11 events and fire VCL timers. The pump
//   timer cannot wake the VCL select (its fd is not in the yield
//   table), so it is inert in the normal idle loop (measured:
//   zero voluntary context switches over 10 s idle) and only
//   drives VCL work while a Qt loop is actually running.
// * Known residual risks, accepted without redesign (no failure
//   reproduced in testing): a flood of Qt events could delay X
//   event handling inside one Yield iteration (ProcessEvents
//   drains until empty); deeply nested Qt modal loops recurse
//   the pump callback correspondingly. Dialog code must not
//   release the SolarMutex around the nested loop in this design
//   (unlike SolarMutexReleaser-based integrations), because the
//   pump callback's Yield expects it held (recursive acquire
//   makes the guard in OnXActivity safe either way).

KDEXLib::KDEXLib() :
    SalXLib(), m_bStartupDone(false), m_pFreeCmdLineArgs(0),
    m_pAppCmdLineArgs(0), m_nFakeCmdLineArgs(0)
{
}

KDEXLib::~KDEXLib()
{
    kde6qt::DestroyApplication();

    // free the faked cmdline arguments no longer needed by QApplication
    for (int i = 0; i < m_nFakeCmdLineArgs; i++)
    {
        free(m_pFreeCmdLineArgs[i]);
    }

    delete [] m_pFreeCmdLineArgs;
    delete [] m_pAppCmdLineArgs;
}

void KDEXLib::Init()
{
    // Build a minimal argv for the QApplication, passing through a
    // -display argument if present (as the KDE4 plugin did). The
    // storage must outlive the QApplication, which only keeps a
    // pointer to the vector, hence the duplicate copy for freeing.
    m_nFakeCmdLineArgs = 1;
    int nIdx;
    vos::OExtCommandLine aCommandLine;
    int nParams = aCommandLine.getCommandArgCount();
    rtl::OUString aParam, aBin;
    rtl::OString aDisplay;

    for (nIdx = 0; nIdx < nParams; ++nIdx)
    {
        aCommandLine.getCommandArg(nIdx, aParam);
        if (!m_pFreeCmdLineArgs && aParam.equalsAscii("-display") && nIdx + 1 < nParams)
        {
            aCommandLine.getCommandArg(nIdx + 1, aParam);
            aDisplay = rtl::OUStringToOString(aParam, osl_getThreadTextEncoding());

            m_nFakeCmdLineArgs = 3;
            m_pFreeCmdLineArgs = new char*[m_nFakeCmdLineArgs];
            m_pFreeCmdLineArgs[1] = strdup("-display");
            m_pFreeCmdLineArgs[2] = strdup(aDisplay.getStr());
        }
    }
    if (!m_pFreeCmdLineArgs)
        m_pFreeCmdLineArgs = new char*[m_nFakeCmdLineArgs];

    osl_getExecutableFile(&aParam.pData);
    osl_getSystemPathFromFileURL(aParam.pData, &aBin.pData);
    rtl::OString aExec = rtl::OUStringToOString(aBin, osl_getThreadTextEncoding());
    m_pFreeCmdLineArgs[0] = strdup(aExec.getStr());

    m_pAppCmdLineArgs = new char*[m_nFakeCmdLineArgs];
    for (int i = 0; i < m_nFakeCmdLineArgs; i++)
        m_pAppCmdLineArgs[i] = m_pFreeCmdLineArgs[i];

    kde6qt::CreateApplication(m_nFakeCmdLineArgs, m_pAppCmdLineArgs);

    // Reuse the gen plugin's display/input-method/keyboard-extension
    // setup instead of duplicating it (the KDE4 plugin duplicated it
    // for Qt's shared display; Qt6 no longer shares one).
    SalXLib::Init();

    Display* pDisp = static_cast<SalX11Display*>(GetX11SalData()->GetDisplay())->GetDisplay();
    kde6qt::InstallModalPump(ConnectionNumber(pDisp), &KDEXLib::OnXActivity, this);
}

void KDEXLib::Yield(bool bWait, bool bHandleAllCurrentEvents)
{
    kde6qt::ProcessEvents();
    SalXLib::Yield(bWait, bHandleAllCurrentEvents);
}

void KDEXLib::OnXActivity(void* pData)
{
    // The SolarMutex may or may not already be held by an outer
    // frame (execute() holds it throughout the modal loop); the
    // osl mutex is recursive, so acquiring unconditionally is safe.
    ::vos::OGuard aGuard(Application::GetSolarMutex());
    static_cast<KDEXLib*>(pData)->SalXLib::Yield(false, false);
}

void KDEXLib::doStartup()
{
    if (!m_bStartupDone)
    {
        kde6qt::AppStarted();
        m_bStartupDone = true;
#if OSL_DEBUG_LEVEL > 1
        fprintf(stderr, "called KStartupInfo::appStarted()\n");
#endif
    }
}

/* vim: set noet sw=4 ts=4: */
