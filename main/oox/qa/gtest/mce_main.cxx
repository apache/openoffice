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


#include "gtest/gtest.h"

#include <cppuhelper/bootstrap.hxx>
#include <rtl/bootstrap.hxx>
#include <com/sun/star/uno/XComponentContext.hpp>
#include <com/sun/star/lang/XMultiComponentFactory.hpp>
#include <com/sun/star/container/XHierarchicalNameAccess.hpp>
#include <com/sun/star/container/XSet.hpp>
#include <com/sun/star/registry/XSimpleRegistry.hpp>
#include <iostream>

int main(int argc, char **argv)
{
    // Set UNO_TYPES to find the type library
    ::rtl::OUString typesRdb = ::rtl::OUString::createFromAscii("file:///home/pedro/projects/aoo/main/solver/510/unxlngx6.pro/bin/types.rdb");
    ::rtl::Bootstrap::set( ::rtl::OUString::createFromAscii("UNO_TYPES"), typesRdb );

    // Verify the setting
    ::rtl::OUString verify;
    ::rtl::Bootstrap bootstrap;
    bootstrap.getFrom( ::rtl::OUString::createFromAscii("UNO_TYPES"), verify );
    std::cerr << "UNO_TYPES from bootstrap: " << ::rtl::OUStringToOString(verify, RTL_TEXTENCODING_UTF8).getStr() << std::endl;

    // Initialize UNO component context
    ::com::sun::star::uno::Reference< ::com::sun::star::uno::XComponentContext > xContext = ::cppu::defaultBootstrap_InitialComponentContext();
    
    // Verify service manager
    ::com::sun::star::uno::Reference< ::com::sun::star::lang::XMultiComponentFactory > xSMgr;
    try {
        xSMgr = xContext->getServiceManager();
        std::cerr << "Service manager: " << (xSMgr.is() ? "OK" : "NULL") << std::endl;
    } catch (...) {
        std::cerr << "Exception getting service manager" << std::endl;
    }

    // Initialize TypeDescriptionManager with types.rdb
    try {
        // Get TypeDescriptionManager
        ::com::sun::star::uno::Reference< ::com::sun::star::container::XHierarchicalNameAccess > xTDMgr(
            xContext->getValueByName(
                ::rtl::OUString(RTL_CONSTASCII_USTRINGPARAM(
                    "/singletons/com.sun.star.reflection.theTypeDescriptionManager"))),
            ::com::sun::star::uno::UNO_QUERY_THROW);

        ::com::sun::star::uno::Reference< ::com::sun::star::container::XSet > xSet(xTDMgr, ::com::sun::star::uno::UNO_QUERY_THROW);

        // Create and open types registry
        ::com::sun::star::uno::Reference< ::com::sun::star::registry::XSimpleRegistry > xReg(
            xSMgr->createInstanceWithContext(
                ::rtl::OUString(RTL_CONSTASCII_USTRINGPARAM(
                    "com.sun.star.registry.SimpleRegistry")),
                xContext), ::com::sun::star::uno::UNO_QUERY_THROW);
        xReg->open(typesRdb, sal_True /* read-only */, sal_False /* !create */);
        std::cerr << "Types registry opened: " << (xReg->isValid() ? "OK" : "FAILED") << std::endl;

        // Create TypeDescriptionProvider
        ::com::sun::star::uno::Any arg(::com::sun::star::uno::makeAny(xReg));
        ::com::sun::star::uno::Reference< ::com::sun::star::container::XHierarchicalNameAccess > xTDprov(
            xSMgr->createInstanceWithArgumentsAndContext(
                ::rtl::OUString(RTL_CONSTASCII_USTRINGPARAM(
                    "com.sun.star.comp.stoc.RegistryTypeDescriptionProvider")),
                ::com::sun::star::uno::Sequence< ::com::sun::star::uno::Any >(&arg, 1), xContext),
            ::com::sun::star::uno::UNO_QUERY_THROW);

        // Register provider with TypeDescriptionManager
        xSet->insert(::com::sun::star::uno::makeAny(xTDprov));
        std::cerr << "TypeDescriptionProvider registered: OK" << std::endl;

    } catch (const ::com::sun::star::uno::Exception& e) {
        std::cerr << "Exception initializing TypeDescriptionManager: " 
                  << ::rtl::OUStringToOString(e.Message, RTL_TEXTENCODING_UTF8).getStr() << std::endl;
    } catch (...) {
        std::cerr << "Unknown exception initializing TypeDescriptionManager" << std::endl;
    }

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}