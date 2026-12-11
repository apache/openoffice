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

#include <unx/saldisp.hxx>

// Xlib side of the KDE6 plugin. VCL keeps its own Xlib display and
// SalXLib event loop (architecture decision 1); the QApplication
// created through KDE6QtApp.cxx opens a second, independent X
// connection of its own. This translation unit must not include
// Qt/KF6 headers (architecture decision 5).
class KDEXLib : public SalXLib
{
    private:
        bool  m_bStartupDone;
        char** m_pFreeCmdLineArgs;
        char** m_pAppCmdLineArgs;
        int    m_nFakeCmdLineArgs;

        // Invoked from the Qt modal pump (socket notifier/timer)
        // while a Qt modal dialog runs its nested event loop.
        // Drains the VCL X queue via the base SalXLib::Yield only;
        // must not re-enter Qt event processing.
        static void OnXActivity(void* pData);

    public:
        KDEXLib();

        virtual ~KDEXLib();
        virtual void Init();

        // Process Qt events (non-blocking drain), then delegate to
        // the blocking X11 select/timer wait of the base class, so
        // there is no busy-waiting on either side.
        virtual void Yield(bool bWait, bool bHandleAllCurrentEvents);

        void doStartup();
};
