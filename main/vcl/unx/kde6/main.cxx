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

// No precompiled_vcl.hxx here on purpose: this TU includes a Qt
// header (qglobal.h only, which pulls in no X11 headers) next to the
// Xlib-side plugin headers, see architecture decision 5.
#define QT_NO_KEYWORDS 1
#include <QtCore/qglobal.h>

#include "KDE6Data.hxx"
#include "KDESalInstance.hxx"

#include "vclpluginapi.h"

#include <rtl/string.hxx>
#include <unx/saldata.hxx>

#if OSL_DEBUG_LEVEL > 1
#include <stdio.h>
#endif

// entry point for the KDE6 VCL plugin
extern "C" {
    VCLPLUG_KDE6_PUBLIC SalInstance* create_SalInstance(oslModule)
    {
        /* #i92121# workaround deadlocks in the X11 implementation
        */
        static const char* pNoXInitThreads = getenv("SAL_NO_XInitTHREADS");
        /* #i90094#
           from now on we know that an X connection will be
           established, so protect X against itself
        */
        if (!(pNoXInitThreads && *pNoXInitThreads))
            XInitThreads();

        // Qt 6 is required (KF6 needs a Qt 6 runtime anyway)
        if (QT_VERSION_MAJOR != 6)
        {
#if OSL_DEBUG_LEVEL > 1
            fprintf(stderr, "unsuitable qt version %d.%d.%d\n",
                    QT_VERSION_MAJOR, QT_VERSION_MINOR, QT_VERSION_PATCH);
#endif
            return NULL;
        }

        KDESalInstance* pInstance = new KDESalInstance(new SalYieldMutex());
#if OSL_DEBUG_LEVEL > 1
        fprintf(stderr, "created KDESalInstance 0x%p\n",
                static_cast<void*>(pInstance));
#endif

        // initialize SalData
        KDE6Data* salData = new KDE6Data();
        SetSalData(salData);
        salData->m_pInstance = pInstance;
        salData->Init();
        salData->initNWF();

        return pInstance;
    }
}

/* vim: set noet sw=4 ts=4: */
