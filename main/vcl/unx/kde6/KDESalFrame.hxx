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
#include <unx/salframe.h>

// Xlib side of the KDE6 plugin frames. Event handling is inherited
// from the gen X11SalFrame (the KDE4 plugin's Qt event-filter bridge
// does not exist in this design); only the graphics pool returning
// KDESalGraphics and the startup notification are KDE-specific.
// UpdateSettings applies the Qt/KF settings fetched by
// KDE6Settings.cxx (Phase 4).
class KDESalFrame : public X11SalFrame
{
    private:
        static const int nMaxGraphics = 2;

        struct GraphicsHolder
        {
            X11SalGraphics* pGraphics;
            bool bInUse;

            GraphicsHolder() : pGraphics(0), bInUse(false) {}
            ~GraphicsHolder();
        };

        GraphicsHolder m_aGraphics[nMaxGraphics];

    public:
        KDESalFrame(SalFrame* pParent, sal_uLong nStyle);
        KDESalFrame(sal_uLong nStyle, SystemParentData* pParentData);
        virtual ~KDESalFrame();

        virtual SalGraphics* GetGraphics();
        virtual void ReleaseGraphics(SalGraphics* pGraphics);
        virtual void updateGraphics(bool bClear);
        virtual void Show(sal_Bool bVisible, sal_Bool bNoActivate);
        virtual void UpdateSettings(AllSettings& rSettings);
};
