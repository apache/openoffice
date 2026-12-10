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


#include "oox/core/fragmenthandler.hxx"

#include "oox/core/xmlfilterbase.hxx"
#include "oox/core/mcealternatecontext.hxx"
#include "oox/token/namespaces.hxx"
#include "oox/token/tokens.hxx"

namespace oox {
namespace core {

// ============================================================================

using namespace ::com::sun::star::io;
using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;

using ::rtl::OUString;

// ============================================================================

const ::rtl::OUString& FragmentHandler::getMarkupCompatNamespace()
{
    static const ::rtl::OUString aNamespace =
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/markup-compatibility/2006" );
    return aNamespace;
}

void FragmentHandler::pushNamespaces(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    ::rtl::OUString aRequires;
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > aMap =
        MceProcessor::extractNamespaceDeclarations( rAttribs, aRequires );
    maNamespaceStack.push_back( aMap );
    // Mirror into the fragment-shared stack so old-style ContextHandler
    // frames (which have no access to this FragmentHandler instance) can
    // resolve ancestor declarations at MCE interception points.
    getBaseData()->maNamespaceStack.push_back( aMap );
}

void FragmentHandler::popNamespaces()
{
    if ( !maNamespaceStack.empty() )
        maNamespaceStack.pop_back();
    if ( getBaseData().get() && !getBaseData()->maNamespaceStack.empty() )
        getBaseData()->maNamespaceStack.pop_back();
}

::rtl::OUString FragmentHandler::resolvePrefix(
    const ::rtl::OUString& rPrefix ) const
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

// ============================================================================

FragmentBaseData::FragmentBaseData( XmlFilterBase& rFilter, const OUString& rFragmentPath, RelationsRef xRelations ) :
    mrFilter( rFilter ),
    maFragmentPath( rFragmentPath ),
    mxRelations( xRelations )
{
}

// ============================================================================

FragmentHandler::FragmentHandler( XmlFilterBase& rFilter, const ::rtl::OUString& rFragmentPath ) :
    FragmentHandler_BASE( FragmentBaseDataRef( new FragmentBaseData( rFilter, rFragmentPath, rFilter.importRelations( rFragmentPath ) ) ) )
{
}

FragmentHandler::FragmentHandler( XmlFilterBase& rFilter, const ::rtl::OUString& rFragmentPath, RelationsRef xRelations ) :
    FragmentHandler_BASE( FragmentBaseDataRef( new FragmentBaseData( rFilter, rFragmentPath, xRelations ) ) )
{
}

FragmentHandler::~FragmentHandler()
{
}

// com.sun.star.xml.sax.XFastDocumentHandler interface --------------------
void FragmentHandler::startDocument()
{
}

void FragmentHandler::endDocument()
{
}

void FragmentHandler::setDocumentLocator( const ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XLocator >& rxLocator )
{
    implSetLocator( rxLocator );
}

// com.sun.star.xml.sax.XFastContextHandler interface ---------------------
void FragmentHandler::startFastElement( ::sal_Int32 Element, const ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    pushNamespaces( rAttribs );
}

void FragmentHandler::startUnknownElement(
    const ::rtl::OUString& /*rNamespace*/,
    const ::rtl::OUString& /*rName*/,
    const ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >& /*rAttribs*/)
{
}

void FragmentHandler::endFastElement( ::sal_Int32 )
{
    popNamespaces();
}

void FragmentHandler::endUnknownElement( const ::rtl::OUString&, const ::rtl::OUString& )
{
}

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
FragmentHandler::createFastChildContext(
    ::sal_Int32 Element,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    // MCE: intercept mc:AlternateContent and delegate to MceAlternateContext
    // for Choice/Fallback selection. The parser supplies namespace-qualified
    // tokens (XmlFilterBase registers NMSP_markupCompat), so compare against
    // the qualified token. All other elements continue to return 0.
    if ( Element == (NMSP_markupCompat | XML_AlternateContent) )
    {
        MceAlternateContext* pMceCtx = new MceAlternateContext(
            getFastContextHandler() );
        pMceCtx->setMarkupCompatNamespaceToken( NMSP_markupCompat );
        // Copy current namespace stack so Requires can resolve ancestor prefixes.
        pMceCtx->initNamespaceStack( maNamespaceStack );
        // Set import-format-specific supported namespaces.
        pMceCtx->setSupportedNamespaces( getSupportedNamespacesForMCE() );
        // Push this AlternateContent's own namespace declarations.
        pMceCtx->pushNamespaces( rAttribs );
        // Use UNO_QUERY from XInterface (first base of WeakImplHelper1 is OWeakObject)
        // to properly initialize the XFastContextHandler reference
        Reference< XInterface > xInt( static_cast< ::cppu::OWeakObject* >( pMceCtx ), UNO_SET_THROW );
        return Reference< XFastContextHandler >( xInt, UNO_QUERY );
    }

    return 0;
}

std::vector< ::rtl::OUString > FragmentHandler::getSupportedNamespacesForMCE() const
{
    // Default: DrawingML only (conservative, matches original behavior)
    std::vector< ::rtl::OUString > aNamespaces;
    aNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/drawingml/2006/main" ) );
    return aNamespaces;
}

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
FragmentHandler::createUnknownChildContext(
    const ::rtl::OUString& /*rNamespace*/,
    const ::rtl::OUString& /*rName*/,
    const ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >& /*rAttribs*/)
{
    return ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >();
}

void FragmentHandler::characters( const ::rtl::OUString& )
{
}

void FragmentHandler::ignorableWhitespace( const ::rtl::OUString& )
{
}

void FragmentHandler::processingInstruction( const ::rtl::OUString&, const ::rtl::OUString& )
{
}

// XML stream handling --------------------------------------------------------

Reference< XInputStream > FragmentHandler::openFragmentStream() const
{
    return getFilter().openInputStream( getFragmentPath() );
}

// binary records ---------------------------------------------------------

const RecordInfo* FragmentHandler::getRecordInfos() const
{
    // default: no support for binary records
    return 0;
}

} // namespace core
} // namespace oox
