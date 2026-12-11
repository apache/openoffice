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

// Plain interface between the Xlib-side KDE6 plugin translation units
// and the Qt/KF6 translation unit (KDE6QtApp.cxx).
//
// This header must not include Qt, KF or X11 headers: the two sides
// exchange plain types only (architecture decision 5 in
// README_KDE6.md). All functions must be called from the thread that
// created the QApplication.

namespace kde6qt
{
    // Create the QApplication (forcing the xcb platform and disabling
    // Qt high-DPI scaling for this process only; both environment
    // variables are restored afterwards so child processes do not
    // inherit them). Returns false if an application already exists.
    bool CreateApplication(int argc, char** argv);

    // Destroy the QApplication and the modal-pump helpers.
    void DestroyApplication();

    // Process pending Qt events without blocking.
    void ProcessEvents();

    // While a Qt modal dialog runs its own nested event loop, drive
    // the VCL X11 loop from here: invoke callback whenever the VCL
    // display becomes readable or a short timer expires.
    void InstallModalPump(int nFd, void (*callback)(void*), void* context);

    // Notify the desktop that the application has started
    // (KStartupInfo, once per process).
    void AppStarted();
}
