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


#include <iostream>
#include <boost/shared_ptr.hpp>
#ifdef DEBUG_CONTEXT_HANDLER
#include "ooxmlLoggers.hxx"
#endif
#ifdef DEBUG_PROTOCOL
#include <resourcemodel/Protocol.hxx>
#endif
#include "OOXMLFastDocumentHandler.hxx"
#include "OOXMLFastContextHandler.hxx"
#include "OOXMLFastTokens.hxx"
#include "OOXMLFactory.hxx"

#include <oox/core/mcealternatecontext.hxx>
#include <oox/token/tokens.hxx>

namespace writerfilter {
namespace ooxml
{
using namespace ::com::sun::star;
using namespace ::std;


OOXMLFastDocumentHandler::OOXMLFastDocumentHandler(
    uno::Reference< uno::XComponentContext > const & context,
    Stream* pStream,
    OOXMLDocument* pDocument )
    : m_xContext(context)
    , mpStream( pStream )
#ifdef DEBUG_ELEMENT
    , mpTmpStream()
#endif
    , mpDocument( pDocument )
    , mpContextHandler()
{
#ifdef DEBUG_PROTOCOL
    if ( pStream )
    {
        mpTmpStream.reset( new StreamProtocol( pStream, debug_logger ) );
        mpStream = mpTmpStream.get();
    }
#endif
}

// ::com::sun::star::xml::sax::XFastContextHandler:
void SAL_CALL OOXMLFastDocumentHandler::startFastElement
(::sal_Int32 /*Element*/, const uno::Reference< xml::sax::XFastAttributeList > & Attribs)
{
    pushNamespaces( Attribs );
}

void SAL_CALL OOXMLFastDocumentHandler::startUnknownElement
(const ::rtl::OUString & /*Namespace*/, const ::rtl::OUString & /*Name*/,
 const uno::Reference< xml::sax::XFastAttributeList > & /*Attribs*/)
{
}

void SAL_CALL OOXMLFastDocumentHandler::endFastElement(::sal_Int32 /*Element*/)
{
    popNamespaces();
}

void SAL_CALL OOXMLFastDocumentHandler::endUnknownElement
(const ::rtl::OUString & /*Namespace*/, const ::rtl::OUString &  /*Name*/)
{
}

void OOXMLFastDocumentHandler::pushNamespaces(
    const uno::Reference< xml::sax::XFastAttributeList > & rAttribs )
{
    ::rtl::OUString aRequires;
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > aMap =
        oox::core::MceProcessor::extractNamespaceDeclarations( rAttribs, aRequires );
    maNamespaceStack.push_back( aMap );
}

void OOXMLFastDocumentHandler::popNamespaces()
{
    if ( !maNamespaceStack.empty() )
        maNamespaceStack.pop_back();
}

::rtl::OUString OOXMLFastDocumentHandler::resolvePrefix( const ::rtl::OUString & rPrefix ) const
{
    // Search from top of stack (most local) to bottom (most global).
    for ( auto it = maNamespaceStack.rbegin(); it != maNamespaceStack.rend(); ++it )
    {
        for ( const auto& rPair : *it )
        {
            if ( rPair.first == rPrefix )
                return rPair.second;
        }
    }
    return ::rtl::OUString(); // Empty = unresolved
}

std::vector< ::rtl::OUString > OOXMLFastDocumentHandler::getSupportedNamespacesForMCE() const
{
    // WordprocessingML (Writer) namespace
    std::vector< ::rtl::OUString > aNamespaces;
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/wordprocessingml/2006/main" ) );
    return aNamespaces;
}

OOXMLFastContextHandler::Pointer_t
OOXMLFastDocumentHandler::getContextHandler() const
{
    if (mpContextHandler == OOXMLFastContextHandler::Pointer_t())
    {
        mpContextHandler.reset(
            new OOXMLFastContextHandler(m_xContext) );
        mpContextHandler->setStream(mpStream);
        mpContextHandler->setDocument(mpDocument);
        mpContextHandler->setForwardEvents(true);
    }

    return mpContextHandler;
}

uno::Reference< xml::sax::XFastContextHandler > SAL_CALL
OOXMLFastDocumentHandler::createFastChildContext
(::sal_Int32 Element,
 const uno::Reference< xml::sax::XFastAttributeList > & rAttribs)
{

    if ( mpStream == 0 && mpDocument == 0 )
    {
        // document handler has been created as unknown child - see <OOXMLFastDocumentHandler::createUnknownChildContext(..)>
        // --> do not provide a child context
        return NULL;
    }

    // Phase 1 MCE: intercept mc:AlternateContent and delegate to MceAlternateContext
    // for Choice/Fallback selection.
    if ( Element == oox::XML_AlternateContent )
    {
        // Diagnostic: Writer handler entry point for AlternateContent
        if (oox::core::MceAlternateContext::isDiagnosticsEnabledPublic())
        {
            std::fprintf(stderr, "[MCE-TRACE] Writer handler createFastChildContext(AlternateContent): handler=%p, parentContext=%p, diagsEnabled=%d\n",
                static_cast<void*>(this),
                static_cast<void*>(getContextHandler().get()),
                1);
            std::fflush(stderr);
        }

        OOXMLFastContextHandler::Pointer_t pCtxHandler = getContextHandler();
        if ( pCtxHandler.get() )
        {
            uno::Reference< xml::sax::XFastContextHandler > xDelegate(
                new OOXMLFastContextHandler( *pCtxHandler.get() ) );
            oox::core::MceAlternateContext* pMceCtx = new oox::core::MceAlternateContext( xDelegate );
            // Copy current namespace stack so Requires can resolve ancestor prefixes.
            pMceCtx->initNamespaceStack( maNamespaceStack );
            // Set import-format-specific supported namespaces.
            pMceCtx->setSupportedNamespaces( getSupportedNamespacesForMCE() );
            // Push this AlternateContent's own namespace declarations.
            pMceCtx->pushNamespaces( rAttribs );
            return uno::Reference< xml::sax::XFastContextHandler >(
                pMceCtx );
        }
    }

    return OOXMLFactory::getInstance()->createFastChildContextFromStart(getContextHandler().get(), Element);
}

uno::Reference< xml::sax::XFastContextHandler > SAL_CALL
OOXMLFastDocumentHandler::createUnknownChildContext
(const ::rtl::OUString & /*Namespace*/,
 const ::rtl::OUString & /*Name*/,
 const uno::Reference< xml::sax::XFastAttributeList > & /*Attribs*/)
{
    return uno::Reference< xml::sax::XFastContextHandler >
        ( new OOXMLFastDocumentHandler( m_xContext, 0, 0 ) );
}

void SAL_CALL OOXMLFastDocumentHandler::characters(const ::rtl::OUString & /*aChars*/)
{
}

// ::com::sun::star::xml::sax::XFastDocumentHandler:
void SAL_CALL OOXMLFastDocumentHandler::startDocument()
{
}

void SAL_CALL OOXMLFastDocumentHandler::endDocument()
{
}

void SAL_CALL OOXMLFastDocumentHandler::setDocumentLocator
(const uno::Reference< xml::sax::XLocator > & /*xLocator*/)
{
}

void OOXMLFastDocumentHandler::setIsSubstream( bool bSubstream )
{
    if ( mpStream != 0 && mpDocument != 0 )
    {
        getContextHandler( )->getParserState( )->setInSectionGroup( bSubstream );
    }
}

}}

