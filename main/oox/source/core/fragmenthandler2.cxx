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



#include "oox/core/fragmenthandler2.hxx"

namespace oox {
namespace core {

// ============================================================================

using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;

using ::rtl::OUString;

// ============================================================================

FragmentHandler2::FragmentHandler2( XmlFilterBase& rFilter, const OUString& rFragmentPath, bool bEnableTrimSpace ) :
    FragmentHandler( rFilter, rFragmentPath ),
    ContextHandler2Helper( bEnableTrimSpace )
{
}

FragmentHandler2::~FragmentHandler2()
{
}

// com.sun.star.xml.sax.XFastDocumentHandler interface --------------------

void SAL_CALL FragmentHandler2::startDocument()
{
    initializeImport();
}

void SAL_CALL FragmentHandler2::endDocument()
{
    finalizeImport();
}

// com.sun.star.xml.sax.XFastContextHandler interface -------------------------

Reference< XFastContextHandler > SAL_CALL FragmentHandler2::createFastChildContext(
        sal_Int32 nElement, const Reference< XFastAttributeList >& rxAttribs )
{
    // First, try MCE interception from base class (FragmentHandler).
    // This handles mc:AlternateContent and delegates to MceAlternateContext.
    Reference< XFastContextHandler > xMce = FragmentHandler::createFastChildContext( nElement, rxAttribs );
    if ( xMce.is() )
        return xMce;

    // Fallback: normal FragmentHandler2 context creation via onCreateContext.
    return implCreateChildContext( nElement, rxAttribs );
}

void SAL_CALL FragmentHandler2::startFastElement(
        sal_Int32 nElement, const Reference< XFastAttributeList >& rxAttribs )
{
    // Call base class to maintain namespace stack for MCE prefix resolution.
    FragmentHandler::startFastElement( nElement, rxAttribs );
    implStartElement( nElement, rxAttribs );
}

void SAL_CALL FragmentHandler2::characters( const OUString& rChars )
{
    implCharacters( rChars );
}

void SAL_CALL FragmentHandler2::endFastElement( sal_Int32 nElement )
{
    // Call base class to maintain namespace stack for MCE prefix resolution.
    FragmentHandler::endFastElement( nElement );
    implEndElement( nElement );
}

// oox.core.ContextHandler interface ------------------------------------------

ContextHandlerRef FragmentHandler2::createRecordContext( sal_Int32 nRecId, SequenceInputStream& rStrm )
{
    return implCreateRecordContext( nRecId, rStrm );
}

void FragmentHandler2::startRecord( sal_Int32 nRecId, SequenceInputStream& rStrm )
{
    implStartRecord( nRecId, rStrm );
}

void FragmentHandler2::endRecord( sal_Int32 nRecId )
{
    implEndRecord( nRecId );
}

// oox.core.ContextHandler2Helper interface -----------------------------------

ContextHandlerRef FragmentHandler2::onCreateContext( sal_Int32, const AttributeList& )
{
    return 0;
}

void FragmentHandler2::onStartElement( const AttributeList& )
{
}

void FragmentHandler2::onCharacters( const OUString& )
{
}

void FragmentHandler2::onEndElement()
{
}

ContextHandlerRef FragmentHandler2::onCreateRecordContext( sal_Int32, SequenceInputStream& )
{
    return 0;
}

void FragmentHandler2::onStartRecord( SequenceInputStream& )
{
}

void FragmentHandler2::onEndRecord()
{
}

// oox.core.FragmentHandler2 interface ----------------------------------------

void FragmentHandler2::initializeImport()
{
}

void FragmentHandler2::finalizeImport()
{
}

std::vector< ::rtl::OUString > FragmentHandler2::getSupportedNamespacesForMCE() const
{
    // SpreadsheetML (Calc) and DrawingML namespaces. DrawingML parts in
    // Calc (drawings) are handled by drawingml fragment handlers, but
    // AlternateContent wrapping drawing content can appear in Calc
    // fragments routed here, so accept both.
    std::vector< ::rtl::OUString > aNamespaces;
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ) );
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/drawingml/2006/main" ) );
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "urn:schemas-microsoft-com:vml" ) );
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "urn:schemas-microsoft-com:office:office" ) );
    return aNamespaces;
}

// ============================================================================

} // namespace core
} // namespace oox
